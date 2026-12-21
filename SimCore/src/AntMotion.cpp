// Portiert aus Assets/AntSim/Runtime/AntMotion.cs (bitgleich, siehe SimCore/PORTING.md).
#include "antsim/AntMotion.h"
#include "antsim/AntSystem.h"
#include "antsim/SoilSystem.h"
#include "antsim/AntJobs.h"
#include <utility>

namespace AntSim
{
    // =====================================================================
    // Gang (wirkt auf die Simulation)
    // =====================================================================

    MotionParams MotionParams::From(const MotionSettings* s)
    {
        MotionParams p;
        p.enabled = (byte)(s->enabled ? 1 : 0);
        p.keepThroughput = (byte)(s->keepThroughput ? 1 : 0);
        p.walkBout = math::max(0.05f, s->walkBout);
        p.stopTime = math::max(0.0f, s->stopTime);
        p.groomShare = math::saturate(s->groomShare);
        p.groomTime = math::max(0.0f, s->groomTime);
        p.meetRate = math::max(0.0f, s->meetRate);
        p.meetTime = math::max(0.0f, s->meetTime);
        p.carryFocus = math::max(0.1f, s->carryFocus);
        p.restSlow = math::max(1.0f, s->restSlow);
        p.speedJitter = math::max(0.0f, s->speedJitter);
        p.rampTime = math::max(0.01f, s->rampTime);
        p.surfaceSpeed = math::max(0.1f, s->surfaceSpeed);
        p.nestSpeed = math::max(0.1f, s->nestSpeed);
        p.maxBoost = math::max(1.0f, s->maxBoost);
        p.restPause = math::max(0.0f, s->restPause);
        p.meander = s->meander;
        p.meanderWave = math::max(0.05f, s->meanderWave);
        p.wander = s->wander;
        p.follow = math::max(0.5f, s->follow);
        p.strideBodyLengths = math::max(0.1f, s->strideBodyLengths);
        p.antennaHz = s->antennaHz;
        p.antennaSearchHz = s->antennaSearchHz;
        p.bodyPush = s->bodyPush;
        p.maxStepHz = math::max(2.0f, s->maxStepHz);
        return p;
    }

    float MotionParams::Stride(const MotionParams& m, float speed, float scale)
    {
        // Schrittfrequenz f = 19 Hz · (v / 30 mm/s)^0,55 (L. niger 19 Hz), Schrittlänge = v / f.
        // Über maxStepHz wird die Frequenz gedeckelt (sonst flimmern die Beine), der Schritt wird länger.
        float bl = AntShape::Length * scale;
        float v = math::max(speed, 0.05f);
        float f = math::clamp(19.0f * math::pow(v / 3.0f, 0.55f), 2.0f, m.maxStepHz);
        return math::clamp(v / f, 0.12f * bl, 1.1f * bl);
    }

    void GaitTickJob::Execute(int i)
    {
        Ant a = ants[i];
        AntGait g = gait[i];
        if (m.enabled == 0)
        {
            g.mode = GaitMode::Walk;
            g.speed = 1.0f;
            gait[i] = g;
            speed[i] = 1.0f;
            return;
        }
        // Füttern, Trinken, Putzen einer Nestgenossin: steht still, solange es dauert (Nutrition)
        byte role = food.Length() > i ? food[i].role : FoodRole::None;
        if (role != FoodRole::None)
        {
            g.mode = role == FoodRole::Drink ? GaitMode::Drink : role == FoodRole::FeedLarva ? GaitMode::Tend
                   : role == FoodRole::Groomer || role == FoodRole::Groomed ? GaitMode::Allogroom : GaitMode::Share;
            g.timer = 0.0f; // danach neu entscheiden (Laufphase)
            g.ramp = 0.0f;
            g.speed = 0.0f;
            gait[i] = g;
            speed[i] = 0.0f;
            return;
        }
        if (g.mode >= GaitMode::Share) { g.mode = GaitMode::Stop; g.timer = 0.3f; } // nach dem Kontakt kurz orientieren
        if (a.state == AntState::Unborn || a.state == AntState::Queen)
        {
            // Königin: steht (AntDecideJob bewegt sie nicht), putzt sich aber ab und zu
            g.mode = a.state == AntState::Queen && g.timer > 0.0f && g.groomSide != 0 ? GaitMode::Groom : GaitMode::Still;
            g.timer -= dt;
            if (a.state == AntState::Queen && g.timer <= 0.0f)
            {
                bool groom = g.rng.NextFloat() < 0.3f;
                g.groomSide = groom ? (g.rng.NextBool() ? 1 : -1) : 0;
                g.timer = LogNormal(g.rng, groom ? m.groomTime : 6.0f, 0.8f);
            }
            g.speed = 0.0f;
            gait[i] = g;
            speed[i] = 0.0f;
            return;
        }

        bool carry = a.state == AntState::Carry || a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry;
        bool rest = a.state == AntState::Rest;
        bool outside = AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell);
        bool onTrail = trailPher[grid.Index(a.cell)] > 0.05f;
        // Suchen draußen ohne Spur: oft kurz anhalten und tasten (Melophorus: alle ~1,7 s für ~0,4 s)
        g.onTrail = (byte)(onTrail ? 1 : 0);
        bool searching = !carry && !rest && !onTrail && (outside || a.state == AntState::Forage);

        float bout = m.walkBout, pause = m.stopTime, pauseSigma = 0.8f;
        if (carry) bout *= m.carryFocus;
        if (rest) { bout /= m.restSlow; pause = m.restPause; pauseSigma = 1.5f; } // Ruhende: lange Pausen mit langem Schwanz
        if (searching) { bout = math::min(bout, 1.7f); pause = math::min(pause, 0.4f); }

        g.timer -= dt;
        if (g.timer <= 0.0f)
        {
            if (g.mode == GaitMode::Walk)
            {
                if (!carry && g.rng.NextFloat() < m.groomShare * (rest ? 2.0f : 1.0f))
                {
                    g.mode = GaitMode::Groom;
                    g.timer = LogNormal(g.rng, m.groomTime, 0.6f);
                    g.groomSide = g.rng.NextBool() ? 1 : -1;
                }
                else
                {
                    g.mode = GaitMode::Stop;
                    g.timer = LogNormal(g.rng, pause, pauseSigma);
                }
            }
            else
            {
                g.mode = GaitMode::Walk;
                g.timer = LogNormal(g.rng, bout, 0.9f);
                g.ramp = 0.0f;
            }
        }

        // Begegnung: je mehr Nestgenossinnen nah sind, desto eher ein kurzer Fühler-Kontakt (nicht beim Tragen).
        if (g.mode == GaitMode::Walk && !carry && m.meetRate > 0.0f)
        {
            int n = crowd[crowdGrid.Index(a.cell)] - 1;
            if (n > 0 && g.rng.NextFloat() < m.meetRate * n * dt)
            {
                g.mode = GaitMode::Meet;
                g.timer = LogNormal(g.rng, m.meetTime, 0.7f);
            }
        }

        // Tempo: langsam schwankend (OU-Prozess, Zeitkonstante 1 s) und mit kurzem Anlaufen
        float theta = 1.0f;
        float nrm = Normal(g.rng);
        g.jitter += -theta * g.jitter * dt + m.speedJitter * math::sqrt(2.0f * theta * dt) * nrm;
        g.jitter = math::clamp(g.jitter, -0.6f, 0.8f);

        // Kurzes Zögern beim Laufen: alle 1–3 s für 0,1–0,3 s langsamer (tastendes Laufen statt Fließband)
        g.hesitate -= dt;
        float hes = 1.0f;
        if (g.hesitate > 0.0f) hes = 0.35f;
        else if (g.rng.NextFloat() < dt / 2.0f) g.hesitate = g.rng.NextFloat(0.1f, 0.3f);

        float v = 0.0f;
        if (g.mode == GaitMode::Walk)
        {
            g.ramp = math::min(1.0f, g.ramp + dt / m.rampTime);
            v = (1.0f + g.jitter) * (0.3f + 0.7f * g.ramp) * hes;
        }
        // Durchsatz halten: gleitender Mittelwert des Tempos (ca. 2 min). Wer gerade viel steht, läuft danach
        // etwas schneller (höchstens maxBoost), sodass im Mittel ähnlich viele Schritte entstehen wie ohne Pausen.
        float k = math::min(1.0f, dt / 120.0f);
        g.mean = g.mean <= 0.0f ? 1.0f : math::lerp(g.mean, v, k);
        float boost = m.keepThroughput != 0 && !rest ? math::min(m.maxBoost, 1.0f / math::max(g.mean, 0.2f)) : 1.0f;
        // Ort: draußen viel schneller als im engen Gang; Lasten bremsen, Brut wird vorsichtig getragen
        float place = outside && !rest ? m.surfaceSpeed * (carry ? 0.7f : 1.0f) : m.nestSpeed;
        if (a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry) place *= 0.7f;
        // Hunger: unter 20 % Vorrat werden Ameisen träger
        float starve = food.Length() > i ? 1.0f - starveSlow * math::saturate((0.2f - food[i].reserve) / 0.2f) : 1.0f;
        v *= boost * place * starve;

        g.speed = v;
        gait[i] = g;
        speed[i] = v;
    }

    float GaitTickJob::LogNormal(Random& rng, float median, float sigma)
    {
        if (median <= 0.0f) return 0.0f;
        return median * math::exp(sigma * Normal(rng));
    }

    float GaitTickJob::Normal(Random& rng)
    {
        float u1 = math::max(1e-6f, rng.NextFloat());
        float u2 = rng.NextFloat();
        return math::sqrt(-2.0f * math::log(u1)) * math::cos(6.2831853f * u2);
    }

    // =====================================================================
    // Körper (nur Darstellung)
    // =====================================================================

    float SoilField::Distance(float3 p, float3& normal) const
    {
        float c = grid.cell;
        float3 local = (p - grid.origin) / c;
        int3 b = int3(math::floor(local));
        float best = 2.5f;
        float3 bestN = float3(0, 1, 0);
        float3 accum = float3::zero();
        for (int dz = -2; dz <= 2; dz++)
        for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
        {
            int3 q = b + int3(dx, dy, dz);
            if (!Solid(q)) continue;
            float3 lo = q;
            float3 closest = math::clamp(local, lo, lo + 1.0f);
            float3 d = local - closest;
            float len = math::length(d);
            if (len < 2.5f)
            {
                // Richtung: gewichtetes Mittel aller nahen Flächen (glatter als nur die nächste)
                float w = 1.0f / (0.15f + len * len);
                accum += (len > 1e-4f ? d / len : float3::zero()) * w;
            }
            if (len < best)
            {
                best = len;
                bestN = len > 1e-4f ? d / len : bestN;
            }
        }
        if (best < 1e-4f)
        {
            // Punkt steckt in fester Zelle: nach außen zur freien Seite
            normal = math::normalizesafe(accum, float3(0, 1, 0));
            return -0.1f * c;
        }
        normal = math::normalizesafe(accum, bestN);
        return best * c;
    }

    void BodyHashJob::Execute()
    {
        for (int k = 0; k < start.Length(); k++) start[k] = 0;
        for (int i = 0; i < bodies.Length(); i++)
        {
            if (ants[i].state == AntState::Unborn || bodies[i].init == 0) continue;
            start[BodyHash::Key(bodies[i].thorax, mask) + 1]++;
        }
        for (int k = 1; k < start.Length(); k++) start[k] += start[k - 1];
        // items füllen: start[k] als Schreibzeiger, danach zurückschieben
        for (int i = 0; i < bodies.Length(); i++)
        {
            if (ants[i].state == AntState::Unborn || bodies[i].init == 0) continue;
            int key = BodyHash::Key(bodies[i].thorax, mask);
            int slot = start[key]++;
            items[slot] = i;
        }
        for (int k = start.Length() - 1; k > 0; k--) start[k] = start[k - 1];
        start[0] = 0;
    }

    void BodyStepJob::Execute(int i)
    {
        Ant a = ants[i];
        AntBody b = prev[i];
        if (a.state == AntState::Unborn)
        {
            b.init = 0;
            bodies[i] = b;
            return;
        }
        AntGait g = gait[i];
        GridInfo grid = field.grid;
        float s = a.size > 0.0f ? a.size : 1.0f;
        b.scale = s;
        b.frame++;
        float ride = AntShape::Ride * s;
        float dHT = AntShape::HeadToThorax * s, dTG = AntShape::ThoraxToGaster * s;

        // Logische Lage: zwischen prev und cell (die Brust soll dort sein)
        float t = math::saturate(a.progress);
        float3 logical = math::lerp(grid.Center(a.prev), grid.Center(a.cell), t);
        float3 moveDir = (float3)(a.cell - a.prev);
        if (math::lengthsq(moveDir) < 1e-4f) moveDir = a.heading;
        moveDir = math::normalizesafe(moveDir, float3(0, 0, 1));

        // Neu aufstellen: beim ersten Mal und wenn der Körper weit weg ist (Zeitraffer, Sprung)
        if (b.init == 0 || math::distance(b.thorax, logical) > 0.6f * s + 0.3f)
        {
            float3 n0;
            field.Distance(logical, n0);
            b.up = n0;
            float3 fwd0 = math::normalizesafe(moveDir - n0 * math::dot(moveDir, n0), math::cross(n0, float3(1, 0, 0)));
            b.thorax = logical;
            b.heading = fwd0;
            b.head = b.thorax + fwd0 * dHT;
            b.gaster = b.thorax - fwd0 * dTG;
            b.logPrev = logical;
            b.antennaPhase = Hash01(i) * 6.28f;
            b.travel = Hash01(i * 7 + 3) * 10.0f;
            b.contactDist = 1.0f;
            b.init = 1;
        }

        float3 up = b.up;
        bool walking = g.mode == GaitMode::Walk && g.speed > 0.01f;
        bool carry = a.state == AntState::Carry || a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry;

        // Tempo der logischen Lage (geglättet): so schnell soll der Körper laufen
        float vLog = math::distance(logical, b.logPrev) / math::max(dt, 1e-4f);
        b.logPrev = logical;
        b.vLog = math::lerp(b.vLog, vLog, 1.0f - math::exp(-6.0f * dt));

        float3 heading = math::normalizesafe(b.heading - up * math::dot(b.heading, up), math::normalizesafe(b.head - b.thorax, moveDir));
        float3 side = math::normalizesafe(math::cross(up, heading), float3(1, 0, 0));
        float3 oldThorax = b.thorax;

        // ---- Seitliches Abweichen (OU, echter Zufall je Frame) und Schlängeln ----------------------
        float room = math::saturate((b.clearance - 0.06f) / 0.15f);
        if (walking)
        {
            float k = 1.2f; // Zeitkonstante ~0,8 s
            b.lateral += -k * b.lateral * dt + m.wander * room * math::sqrt(2.0f * k * dt) * Gauss(i, b.frame);
        }
        float amp = m.meander * (0.25f + 0.75f * room) * (carry ? 0.5f : 1.0f);
        float wave = math::sin(b.travel / m.meanderWave * 6.2832f + Hash01(i) * 6.28f);
        float3 aim = logical + side * (amp * wave + b.lateral);

        // ---- Kontakt-Handlung: Ziel ist der Kopf der Partnerin, die Larve oder der Honigtropfen --------
        b.act = FoodRole::None;
        float3 target = float3::zero();
        if (food.Length() > i)
        {
            AntFood fd = food[i];
            b.fill = math::saturate(fd.crop / (math::max(0.01f, cropCapacity) * s * s * s));
            b.act = fd.role;
            b.hungry = (byte)(fd.reserve < begThreshold && a.state != AntState::Queen ? 1 : 0);
            int pj = fd.partner;
            switch (fd.role)
            {
                case FoodRole::Donor:
                case FoodRole::Receiver:
                    if (pj >= 0 && pj < prev.Length() && prev[pj].init != 0) target = prev[pj].head; else b.act = FoodRole::None;
                    break;
                case FoodRole::Groomer:
                    // putzt die Nachbarin langsam von vorne nach hinten ab
                    if (pj >= 0 && pj < prev.Length() && prev[pj].init != 0)
                        target = math::lerp(prev[pj].head, prev[pj].gaster, 0.5f + 0.5f * math::sin(time * 0.5f + Hash01(i) * 6.0f));
                    else b.act = FoodRole::None;
                    break;
                case FoodRole::FeedLarva:
                    if (pj >= 0 && pj < brood.Length()) target = grid.Center(brood[pj].cell) - float3(0, 0.3f * grid.cell, 0); else b.act = FoodRole::None;
                    break;
                case FoodRole::Drink:
                    if (sources.Length() > 0)
                    {
                        // jede am eigenen Platz am Rand des Tropfens (nicht alle in der Mitte)
                        float rr = math::pow(3.0f * math::max(0.0f, sources[0].w) / (2.0f * math::PI_F), 1.0f / 3.0f) * 0.1f * 0.9f;
                        float ang = Hash01(i * 17 + 3) * 6.2832f;
                        target = grid.Center(int3(sources[0].xyz())) - float3(0, 0.4f * grid.cell, 0) + float3(math::cos(ang), 0.0f, math::sin(ang)) * rr;
                    }
                    else b.act = FoodRole::None;
                    break;
            }
        }
        bool social = b.act != FoodRole::None && b.act != FoodRole::Groomed;
        if (social)
        {
            // zum Ziel drehen und langsam heranrücken, bis der Kopf es berührt (höchstens 3,5 mm vom Platz weg)
            float3 to = target - b.thorax;
            to -= up * math::dot(to, up);
            float d = math::length(to);
            if (d > 1e-4f)
            {
                float3 dir = to / d;
                heading = RotateToward(heading, dir, 2.5f * dt);
                float reach = dHT + (b.act == FoodRole::Groomer ? 0.05f : b.act == FoodRole::Donor || b.act == FoodRole::Receiver ? 0.08f : 0.06f) * s;
                float3 np = b.thorax + dir * math::clamp(d - reach, -0.3f * dt, 0.3f * dt);
                if (math::distance(np, logical) < 0.35f * s) b.thorax = np;
            }
            b.contact = target;
        }

        // ---- Brust verfolgt das Ziel mit begrenzter Drehrate ---------------------------------------
        float3 toAim = aim - b.thorax;
        toAim -= up * math::dot(toAim, up) * 0.7f; // vorwiegend in der Lauffläche
        float dist = math::length(toAim);
        if (!social && (walking || dist > 0.12f * s))
        {
            float3 want = dist > 1e-5f ? toAim / dist : heading;
            // Drehrate: normal ~5 rad/s, schneller wenn der Körper weit hinter dem Ziel ist
            float omega = 3.0f + 25.0f * math::saturate((dist - 0.08f * s) / (0.25f * s));
            heading = RotateToward(heading, want, omega * dt);
            // Tempo: wie die logische Lage, plus Aufholen, wenn der Abstand wächst
            float lag = 0.04f * s;
            float v = b.vLog * math::clamp(1.0f + (dist - lag) / (2.0f * lag), 0.0f, 3.0f) + math::max(0.0f, dist - 3.0f * lag) * 4.0f;
            v = math::min(v, dist / math::max(dt, 1e-4f));
            // nicht seitwärts schieben: Bewegung entlang der Körperachse, Rest nur langsam
            float along = math::max(0.0f, math::dot(want, heading));
            b.thorax += heading * v * dt * along + want * v * dt * (1.0f - along) * 0.3f;
        }
        b.heading = heading;

        // ---- Hals: Kopf schwenkt im Stopp und bei Begegnungen, nicht der ganze Körper -------------------
        float neckTarget = 0.0f;
        b.stopT = walking ? 0.0f : b.stopT + dt;
        bool resting = a.state == AntState::Rest || a.state == AntState::Queen;
        if (g.mode == GaitMode::Stop && (!resting || b.stopT < 1.0f)) neckTarget = 0.5f * math::sin(time * 1.7f + Hash01(i * 13) * 6.28f);
        else if (!walking && resting)
        {
            // Ruhende sitzen fast reglos, selten ein kurzes Zucken des Kopfes
            float tw = math::frac(time / (5.0f + 10.0f * Hash01(i * 3)) + Hash01(i));
            neckTarget = tw < 0.04f ? 0.25f * (Hash01(i + (int)time) - 0.5f) : 0.03f * Smooth(i, time * 0.3f);
        }
        else if (social)
        {
            float3 toC = target - b.thorax;
            neckTarget = math::atan2(math::dot(toC, side), math::dot(toC, heading));
        }
        else if ((g.mode == GaitMode::Meet || b.meetT > 0.0f) && b.contactDist < 0.5f)
        {
            float3 toC = b.contact - b.thorax;
            neckTarget = math::atan2(math::dot(toC, side), math::dot(toC, heading));
        }
        else if (walking) neckTarget = 0.12f * Smooth(i, time * 1.3f);
        neckTarget = math::clamp(neckTarget, -NeckLimit, NeckLimit);
        b.neck = math::lerp(b.neck, neckTarget, 1.0f - math::exp(-5.0f * dt));
        float pitch = g.mode == GaitMode::Groom ? -0.35f : carry ? 0.2f : 0.05f;
        if (b.act == FoodRole::Drink || b.act == FoodRole::FeedLarva) pitch = -0.4f;      // Kopf zum Tropfen / zur Larve gesenkt
        else if (b.act == FoodRole::Receiver) pitch = 0.12f;                              // Bettlerin hebt den Kopf leicht
        else if (b.act == FoodRole::Groomer) pitch = -0.15f;
        else if (b.act == FoodRole::Groomed) pitch = -0.2f;                               // wird geputzt: Kopf gesenkt, hält still
        else if (b.hungry != 0 && !walking) pitch += 0.12f;                              // Hungrige heben den Kopf (Betteln)
        float3 headDir = math::normalizesafe(heading * math::cos(b.neck) + side * math::sin(b.neck), heading);
        headDir = math::normalizesafe(headDir * math::cos(pitch) + up * math::sin(pitch), headDir);
        b.head = b.thorax + headDir * dHT;

        // ---- Hinterleib: am Stielchen, höchstens 25° abgeknickt ------------------------------------------
        float3 dirG = math::normalizesafe(b.thorax - b.gaster, heading);
        float cosA = math::dot(dirG, heading);
        if (cosA < math::cos(PetioleLimit))
        {
            float3 perp = math::normalizesafe(dirG - heading * cosA, side);
            dirG = heading * math::cos(PetioleLimit) + perp * math::sin(PetioleLimit);
        }
        b.gaster = b.thorax - dirG * dTG;

        // ---- Boden: rausschieben und an die Oberfläche ziehen (Haften) -----------------------------------
        float3 nT, nH, nG;
        float distT, unusedH, unusedG;
        b.thorax = Surface(b.thorax, ride, nT, distT);
        b.head = Surface(b.head, ride * 1.3f, nH, unusedH);       // vorne leicht angehoben (Formica ~20°)
        b.gaster = Surface(b.gaster, ride * 1.05f, nG, unusedG);
        b.clearance = distT;

        // ---- Nachbarinnen wegschieben (Kopf, Brust, Hinterleib gegen alle drei der anderen) ---------------
        b.contactDist = 1.0f;
        if (m.bodyPush > 0.0f)
        {
            float3 pushH = float3::zero(), pushT = float3::zero(), pushG = float3::zero();
            int3 c0 = int3(math::floor(b.thorax / BodyHash::CellSize));
            for (int nb = 0; nb < 27; nb++)
            {
                int3 off = int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
                int key = BodyHash::Key(c0 + off, mask);
                for (int k = hashStart[key]; k < hashStart[key + 1]; k++)
                {
                    int j = hashItems[k];
                    if (j == i) continue;
                    // Partnerin beim Füttern oder Putzen (in beide Richtungen): Köpfe dürfen sich berühren
                    bool partner = food.Length() > j && b.act != FoodRole::None && b.act != FoodRole::FeedLarva && b.act != FoodRole::Drink
                                   && (food[i].partner == j || food[j].partner == i);
                    AntBody o = prev[j];
                    // nur in ihrer echten Rasterzelle zählen (sonst bei Hash-Kollision doppelt)
                    if (math::any(int3(math::floor(o.thorax / BodyHash::CellSize)) != c0 + off)) continue;
                    if (math::distancesq(o.thorax, b.thorax) > 0.36f) continue; // weiter als 6 mm: egal
                    float so = o.scale > 0.0f ? o.scale : 1.0f;
                    if (!partner) Push(b.head, 0.04f * s, o, so, pushH);
                    Push(b.thorax, 0.035f * s, o, so, pushT);
                    Push(b.gaster, 0.055f * s, o, so, pushG);
                    float dh = math::distance(b.head, o.head);
                    if (dh < b.contactDist) { b.contactDist = dh; b.contact = o.head; b.contactFacing = math::dot(b.heading, o.heading); }
                }
            }
            float f = m.bodyPush * 0.5f;
            b.head += NoInto(pushH, nH) * f;
            b.thorax += NoInto(pushT, nT) * f;
            b.gaster += NoInto(pushG, nG) * f;
        }

        // ---- Fühler-Kontakt: kommen sich zwei Köpfe entgegen, betrillern sich beide kurz (beide sehen sich) ----
        b.meetT -= dt;
        if (b.meetT < -2.0f && b.contactDist < 0.15f * s && b.contactFacing < -0.3f && Hash01(i * 977 + (int)(time * 2.0f)) < 0.5f)
            b.meetT = 0.5f + Hash01(i * 31 + (int)time) * 1.0f;
        if (social) { b.contact = target; b.contactDist = math::distance(b.head, target); b.meetT = 0.0f; }

        // ---- Oben: Boden unter dem Körper, aber träge und mit leichtem Zug zur Schwerkraft ---------------
        float3 upT = math::normalizesafe(nT * 2.0f + nG + nH * 0.5f + b.up * 2.0f + float3(0, 0.7f, 0), up);
        b.up = math::normalizesafe(math::lerp(b.up, upT, 1.0f - math::exp(-8.0f * dt)), upT);

        // ---- Weg und Gang-Phase (aus der Bewegung der Brust) ---------------------------------------------
        float3 dT = b.thorax - oldThorax;
        float moved = math::dot(dT, heading);
        float3 axisNow = math::normalizesafe(b.thorax - b.gaster, heading); // ohne Hals: Kopfschwenken treibt die Beine nicht
        float yaw = math::acos(math::clamp(math::dot(axisNow, b.axisPrev), -1.0f, 1.0f));
        if (math::isnan(yaw) || yaw < 0.3f * dt) yaw = 0.0f; // Zittern unter 0,3 rad/s treibt keine Schritte
        b.axisPrev = axisNow;
        b.speed = math::lerp(b.speed, math::abs(moved) / math::max(dt, 1e-4f), 1.0f - math::exp(-8.0f * dt));
        float stride = MotionParams::Stride(m, b.speed, s);
        float stepDist = math::abs(moved) + yaw * AntShape::LegReach * s;
        b.travel += math::abs(moved);
        b.gaitPhase = math::frac(b.gaitPhase + stepDist / stride);

        // Fühler-Zufall: je Fühler Gier- und Nick-Abweichung als OU-Prozess (Zeitkonstante ~0,15 s)
        float ka = 7.0f;
        float sa = math::sqrt(2.0f * ka * dt);
        b.antennaNoise += -ka * b.antennaNoise * dt + sa * float4(Gauss(i * 4, b.frame), Gauss(i * 4 + 1, b.frame), Gauss(i * 4 + 2, b.frame), Gauss(i * 4 + 3, b.frame));
        float hz = walking ? m.antennaHz : g.mode == GaitMode::Groom ? 1.5f : m.antennaSearchHz;
        b.antennaPhase = math::frac(b.antennaPhase + hz * dt);

        bodies[i] = b;
    }

    void BodyStepJob::Push(float3 p, float r, const AntBody& o, float so, float3& push)
    {
        Add(p, r, o.head, 0.04f * so, push);
        Add(p, r, o.thorax, 0.035f * so, push);
        Add(p, r, o.gaster, 0.055f * so, push);
    }

    void BodyStepJob::Add(float3 p, float r, float3 q, float rq, float3& push)
    {
        float3 d = p - q;
        float len = math::length(d);
        float minD = r + rq;
        if (len < minD && len > 1e-5f) push += d / len * (minD - len);
    }

    float3 BodyStepJob::NoInto(float3 push, float3 n)
    {
        float into = math::dot(push, n);
        return into < 0.0f ? push - n * into : push;
    }

    float3 BodyStepJob::RotateToward(float3 from, float3 to, float maxAngle)
    {
        float c = math::clamp(math::dot(from, to), -1.0f, 1.0f);
        float ang = math::acos(c);
        if (ang <= maxAngle || ang < 1e-4f) return to;
        float3 perp = math::normalizesafe(to - from * c, math::cross(from, float3(0, 1, 0)));
        return math::normalizesafe(from * math::cos(maxAngle) + perp * math::sin(maxAngle), to);
    }

    float3 BodyStepJob::Surface(float3 p, float ride, float3& n, float& dist)
    {
        dist = field.Distance(p, n);
        float cell = field.grid.cell;
        if (dist < ride)
            p += n * (ride - dist);                 // aus dem Boden
        else if (dist < 2.4f * cell)
            p -= n * math::min(dist - ride, 0.5f * cell); // an die Oberfläche (Ameisen haften)
        return p;
    }

    float BodyStepJob::Hash01(int i)
    {
        uint h = (uint)i * 2654435761u;
        h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        return (h & 0xFFFFFF) / 16777216.0f;
    }

    float BodyStepJob::Gauss(int i, uint frame)
    {
        uint h = math::hash(uint2((uint)i, frame));
        float u1 = (h & 0xFFFF) / 65536.0f, u2 = (h >> 16) / 65536.0f;
        return (u1 + u2 - 1.0f) * 2.449f; // Summe zweier Gleichverteilungen, Streuung 1
    }

    float BodyStepJob::Smooth(int i, float t)
    {
        float p = Hash01(i * 31 + 5) * 100.0f;
        return 0.6f * math::sin(t * 2.31f + p) + 0.4f * math::sin(t * 5.17f + p * 1.7f);
    }

    // =====================================================================
    // AntMotion
    // =====================================================================

    void AntMotion::Init(MotionSettings* s, int antCount, uint seed)
    {
        Dispose();
        if (s != nullptr) { ownSettings.reset(); Settings = s; }
        else { ownSettings = std::make_shared<MotionSettings>(); Settings = ownSettings.get(); }
        mp = MotionParams::From(Settings);
        this->seed = seed;
        Gait = NativeArray<AntGait>(antCount);
        Speed = NativeArray<float>(antCount);
        for (int i = 0; i < antCount; i++)
        {
            Random rng(((uint)(i * 104729 + 7) ^ (seed * 0x9E3779B9u)) | 1u);
            // C#-Objektinitialisierer: timer zieht zuerst aus rng, danach wird der (weitergezählte) rng gespeichert
            AntGait g;
            g.mode = GaitMode::Walk;
            g.timer = rng.NextFloat(0.0f, Settings->walkBout);
            g.ramp = 1.0f;
            g.speed = 1.0f;
            g.mean = 1.0f;
            g.rng = rng;
            Gait[i] = g;
            Speed[i] = 1.0f;
        }
    }

    void AntMotion::ScheduleTick(float dt, AntSystem* colony, SoilSystem* soil)
    {
        if (!Food.Food.IsCreated())
            Food.Init(&Settings->food, colony->Ants.Length(), colony->BroodItems.Length(), colony->CrowdGrid, seed);
        Food.ScheduleTick(dt, Gait, colony, soil);
        GaitTickJob job;
        job.m = mp;
        job.dt = dt;
        job.grid = soil->Grid;
        job.crowdGrid = colony->CrowdGrid;
        job.ants = colony->Ants;
        job.crowd = colony->Crowd;
        job.heightMap = soil->HeightMap;
        job.initialHeight = soil->InitialHeight;
        job.trailPher = colony->TrailPher;
        job.food = Food.Food;
        job.starveSlow = Food.Settings != nullptr && Food.Settings->enabled ? math::saturate(Food.Settings->starveSlow) : 0.0f;
        job.gait = Gait;
        job.speed = Speed;
        ScheduleParallel(job, Gait.Length(), 64, "GaitTickJob");
    }

    void AntMotion::ScheduleBodies(float dt, AntSystem* colony, SoilSystem* soil)
    {
        int n = Gait.Length();
        if (!Food.Food.IsCreated())
            Food.Init(&Settings->food, colony->Ants.Length(), colony->BroodItems.Length(), colony->CrowdGrid, seed);
        if (!Bodies.IsCreated())
        {
            Bodies = NativeArray<AntBody>(n);
            bodiesPrev = NativeArray<AntBody>(n);
            int size = 1;
            while (size < n * 2) size <<= 1;
            hashMask = size - 1;
            hashStart = NativeArray<int>(size + 2);
            hashItems = NativeArray<int>(n);
        }
        dt = math::clamp(dt, 0.0f, 0.1f);
        bodyTime += dt;
        LastDt = dt;
        // Körper des letzten Frames sichern (Jacobi-Schritt: alle lesen den alten Stand)
        std::swap(bodiesPrev, Bodies);

        BodyHashJob hj;
        hj.mask = hashMask;
        hj.bodies = bodiesPrev;
        hj.ants = colony->Ants;
        hj.start = hashStart;
        hj.items = hashItems;
        Schedule(hj, "BodyHashJob");

        BodyStepJob job;
        job.m = mp;
        job.dt = dt;
        job.time = bodyTime;
        job.mask = hashMask;
        job.field.grid = soil->Grid;
        job.field.cells = soil->Cells;
        job.ants = colony->Ants;
        job.gait = Gait;
        job.prev = bodiesPrev;
        job.hashStart = hashStart;
        job.hashItems = hashItems;
        job.food = Food.Food;
        job.brood = colony->BroodItems;
        job.sources = Food.Sources;
        job.cropCapacity = Food.Settings != nullptr ? Food.Settings->cropCapacity : 0.6f;
        job.begThreshold = Food.Settings != nullptr && Food.Settings->enabled ? Food.Settings->begThreshold : -1.0f;
        job.bodies = Bodies;
        ScheduleParallel(job, n, 32, "BodyStepJob");
    }

    void AntMotion::Dispose()
    {
        if (Gait.IsCreated()) Gait.Dispose();
        if (Speed.IsCreated()) Speed.Dispose();
        if (Bodies.IsCreated()) Bodies.Dispose();
        if (bodiesPrev.IsCreated()) bodiesPrev.Dispose();
        if (hashStart.IsCreated()) hashStart.Dispose();
        if (hashItems.IsCreated()) hashItems.Dispose();
        Food.Dispose();
        bodyTime = 0.0f;
    }

    void AntMotion::RefreshParams() { if (Settings) mp = MotionParams::From(Settings); Food.RefreshParams(); }
}
