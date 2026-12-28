// Portiert aus Assets/AntSim/Runtime/AntMotion.cs (bitgleich, siehe SimCore/PORTING.md).
#include "antsim/AntMotion.h"
#include "antsim/AntSystem.h"
#include "antsim/SoilSystem.h"
#include "antsim/AntJobs.h"
#include "antsim/AntNestJobs.h"
#include "antsim/SimWorld.h"
#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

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
        p.tempSpeed = (byte)(s->tempSpeed ? 1 : 0);
        p.tempQ10 = math::max(1.0f, s->tempQ10);
        p.tempRef = s->tempRef;
        p.tempMin = s->tempMin;
        p.tempMax = math::max(s->tempMin, s->tempMax);
        p.wallSpeed = math::clamp(s->wallSpeed, 0.1f, 1.0f);
        p.slopeSpeed = math::clamp(s->slopeSpeed, 0.1f, 1.0f);
        p.tapTime = math::max(0.0f, s->tapTime);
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

    float MotionParams::TempFactor(const MotionParams& m, float t)
    {
        t = math::clamp(t, m.tempMin, m.tempMax);
        return math::pow(m.tempQ10, (t - m.tempRef) / 10.0f);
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
            g.mode = role == FoodRole::Drink ? GaitMode::Drink : role == FoodRole::FeedLarva || role == FoodRole::PupaFluid || role == FoodRole::LickBrood ? GaitMode::Tend
                   : role == FoodRole::Groomer || role == FoodRole::Groomed || role == FoodRole::LickQueen ? GaitMode::Allogroom : GaitMode::Share;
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
        // Muss sie aus einem überfüllten Ruheplatz weg, läuft sie zügig, statt wie eine Ruhende alle paar Schritte lange stehen zu bleiben
        const bool moves = rest && world != nullptr && i < world->Ants.TaskState.Length() && world->Ants.TaskState[i].moves != 0;
        // Eine Amme bei der Brutpflege geht zügig von Stück zu Stück
        if (rest && !moves && world != nullptr && i < world->Ants.TaskState.Length() && world->Ants.TaskState[i].task == Task::BroodCare && world->Ants.TaskState[i].asleep == 0) rest = false;
        if (moves) { rest = false; if (g.mode == GaitMode::Stop) g.timer = math::min(g.timer, 2.0f); }
        bool outside = AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell);
        bool onTrail = trailPher[grid.Index(a.cell)] > 0.05f;
        // Suchen draußen ohne Spur: oft kurz anhalten und tasten (Melophorus: alle ~1,7 s für ~0,4 s)
        g.onTrail = (byte)(onTrail ? 1 : 0);
        bool searching = !carry && !rest && !onTrail && (outside || a.state == AntState::Forage);

        float bout = m.walkBout, pause = m.stopTime, pauseSigma = 1.1f; // wenige lange Pausen: Mittel 1,3 s bei Median 0,7 s
        if (carry) bout *= m.carryFocus;
        if (rest) { bout /= m.restSlow; pause = m.restPause; pauseSigma = 1.5f; } // Ruhende: lange Pausen mit langem Schwanz
        if (searching) { bout = math::min(bout, 1.7f); pause = math::min(pause, 0.4f); }

        // Hat sie eben noch geruht und jetzt etwas vor, endet die lange Ruhepause (sonst stand sie bis zu Minuten mit der Larve im Kiefer)
        // Sammlerinnen machen sich weiter nach und nach auf den Weg, sonst drängen sie sich am Ausgang (Test 17)
        if (!rest && a.state != AntState::Forage && g.dozed != 0 && g.mode == GaitMode::Stop) g.timer = math::min(g.timer, m.stopTime);
        g.dozed = rest ? 1 : 0;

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
        if (g.mode == GaitMode::Walk && !carry && !moves && m.meetRate > 0.0f)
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
        // Wärme: Ameisen sind wechselwarm, das Tempo steigt um tempQ10 je +10 °C (Studien-Dokument)
        if (m.tempSpeed != 0 && world != nullptr && v > 0.0f)
            v *= MotionParams::TempFactor(m, world->Habitat.TemperatureAt(*world, a.cell));
        // Steigung, Wand und Decke bremsen (Encounter.h, Slope)
        if (v > 0.0f && cells.Length() > 0) v *= Slope::Factor(grid, cells, heightMap, a.cell, outside, m.slopeSpeed, m.wallSpeed);
        // Begegnung auf der Straße: beide stehen kurz, danach läuft sie wieder an
        g.tap = (byte)(tap != nullptr && tap[i] > 0.0f && g.mode == GaitMode::Walk ? 1 : 0);
        if (g.tap != 0) { v = 0.0f; g.ramp = 0.0f; }

        if (world != nullptr && world->Year.On && i < world->Year.Torpid.Length() && world->Year.Torpid[i] > 0.0f) v = 0.0f; // Kälte- oder Hitzestarre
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

    float SoilField::Distance(float3 p, float3& normal, bool body) const
    {
        if (sdf != nullptr && sdf->IsCreated()) return sdf->Distance(p, normal, body);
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
        const Ant& a = ants[i];
        // Weit von der Kamera reicht jedes zweite Bild (abwechselnd, dafür doppelt so lang)
        const bool rare = halfRate != 0 && prev[i].init != 0 && a.state != AntState::Unborn && math::distancesq(prev[i].thorax, focus.xyz()) > focus.w * focus.w;
        if (rare && (((uint)i + step) & 1u) != 0) { bodies[i] = prev[i]; return; }
        const float dt = rare ? 2.0f * frameDt : frameDt;
        AntBody b = prev[i];
        if (a.state == AntState::Unborn)
        {
            b.init = 0;
            bodies[i] = b;
            return;
        }
        BodyLifeJob::Remove(b);
        AntGait g = gait[i];
        GridInfo grid = field.grid;
        float s = a.size > 0.0f ? a.size : 1.0f;
        b.scale = s;
        b.frame++;
        float ride = AntShape::Ride * s;
        float dHT = AntShape::HeadToThorax * s, dTG = AntShape::ThoraxToGaster * s;

        // Logische Lage: zwischen prev und cell (die Brust soll dort sein)
        float t = math::saturate(a.progress);
        const float3 raw = math::lerp(grid.Center(a.prev), grid.Center(a.cell), t);
        float3 logical = raw;
        if (b.init != 0)
        {
            // Zwischen zwei Takten gleiten: sonst springt der Körper alle 0,05 s ein Stück und steht dazwischen
            if (math::distancesq(raw, b.logB) > 1e-10f) { b.logA = b.logPrev; b.logB = raw; b.logT = 0.0f; }
            b.logT += dt;
            logical = math::lerp(b.logA, b.logB, math::saturate(b.logT / Tick));
        }
        float3 moveDir = (float3)(a.cell - a.prev);
        if (math::lengthsq(moveDir) < 1e-4f) moveDir = a.heading;
        moveDir = math::normalizesafe(moveDir, float3(0, 0, 1));

        // Neu aufstellen: beim ersten Mal und wenn der Körper weit weg ist (Zeitraffer, Sprung)
        if (b.init == 0 || math::distance(b.thorax, raw) > 0.6f * s + 0.3f)
        {
            logical = b.logA = b.logB = raw;
            b.logT = Tick;
            b.pace = float3::zero();
            float3 n0;
            field.Distance(logical, n0, true);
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
            b.act = fd.role == FoodRole::LickBrood ? FoodRole::FeedLarva : fd.role == FoodRole::LickQueen ? FoodRole::Groomer : fd.role; // gleiche Haltung: Kopf an der Brut
            b.hungry = (byte)(fd.reserve < begThreshold && a.state != AntState::Queen ? 1 : 0);
            int pj = fd.partner;
            switch (fd.role)
            {
                case FoodRole::Donor:
                case FoodRole::Receiver:
                    if (pj >= 0 && pj < prev.Length() && prev[pj].init != 0) target = prev[pj].head; else b.act = FoodRole::None;
                    break;
                case FoodRole::Groomer:
                case FoodRole::LickQueen:
                    // leckt die Nachbarin Stelle für Stelle ab: mal vorn, mal hinten, mal links, mal rechts, ohne festes Muster
                    // (Putzen kann Minuten dauern, ein fester Takt fiele auf)
                    if (pj >= 0 && pj < prev.Length() && prev[pj].init != 0)
                    {
                        const AntBody& q = prev[pj];
                        const uint gk = (uint)i * 64u;
                        const float3 across = math::normalizesafe(math::cross(q.up, q.head - q.gaster), float3(1, 0, 0));
                        target = math::lerp(q.head, q.gaster, math::saturate(0.45f + 0.8f * AntLife::Drift(time * 0.16f, gk + 20u)))
                               + across * (0.04f * s * AntLife::Drift(time * 0.23f, gk + 21u));
                    }
                    else b.act = FoodRole::None;
                    break;
                case FoodRole::LickBrood:
                case FoodRole::FeedLarva:
                    if (pj >= 0 && pj < brood.Length()) target = grid.Center(brood[pj].cell) - float3(0, 0.3f * grid.cell, 0); else b.act = FoodRole::None;
                    break;
                case FoodRole::Drink:
                    if (habitat != nullptr && habitat->On)
                    {
                        if (!habitat->DrinkPoint(pj, a.cell, logical, b.thorax, target)) b.act = FoodRole::None;
                        else if (rimSlot.Length() > i && rimSlot[i].w > 0.0f) { target.x = rimSlot[i].x; target.z = rimSlot[i].z; }
                    }
                    else if (sources.Length() > 0)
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
        if (g.tap != 0 && mate != nullptr && mate[i] >= 0 && mate[i] < prev.Length() && prev[mate[i]].init != 0)
        {
            b.contact = prev[mate[i]].head;
            b.contactDist = math::distance(b.head, b.contact);
        }
        bool court = false; // sitzt bei der Königin und sieht sie an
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
                // Kopf an Kopf bzw. Mund auf der Haut: eigener Kopf plus der Körper der Partnerin (die Königin ist fast doppelt so groß)
                const bool pair = b.act == FoodRole::Groomer || b.act == FoodRole::Donor || b.act == FoodRole::Receiver;
                const int pj = food[i].partner;
                const float so = pair && prev[pj].scale > 0.0f ? prev[pj].scale : s;
                float reach = dHT + (pair ? 0.04f * s + (b.act == FoodRole::Groomer ? 0.045f : 0.04f) * so : 0.06f * s);
                float3 np = b.thorax + dir * math::clamp(d - reach, -0.3f * dt, 0.3f * dt);
                if (b.act == FoodRole::Drink && rimSlot.Length() > i && rimSlot[i].w > 0.0f)
                {
                    // zum eigenen Platz: Körper steht strahlenförmig zum Tropfen, sonst liegt der Hinterleib quer über der Nachbarin
                    const float ang = rimSlot[i].y;
                    const float3 outward(math::cos(ang), 0.0f, math::sin(ang));
                    heading = RotateToward(heading, -outward, 2.5f * dt);
                    float3 go = target + outward * reach - b.thorax;
                    go -= up * math::dot(go, up);
                    const float way = math::length(go);
                    np = b.thorax + go * (math::min(1.0f, 0.6f * dt / math::max(way, 1e-4f)) * math::saturate((way - 0.02f) / 0.04f)); // fast da: stehen bleiben
                    if (math::distance(np, logical) < 0.7f * s) b.thorax = np; // deutlich näher als "Neu aufstellen" oben, sonst springt sie beim Weggehen
                }
                else if (math::distance(np, logical) < 0.35f * s) b.thorax = np;
            }
            b.contact = target;
        }
        else if ((!walking || g.tap != 0) && i != 0 && (g.mode == GaitMode::Meet || g.tap != 0 || b.meetT > 0.0f) && b.act == FoodRole::None && b.contactDist < 0.45f * s)
        {
            // Begegnung im Stehen: Sie wendet sich der anderen zu und geht so nah heran, dass die Fühler ihren Kopf erreichen
            float3 to = b.contact - b.thorax;
            to -= up * math::dot(to, up);
            const float3 aim = math::normalizesafe(to, heading);
            heading = RotateToward(heading, aim, 6.0f * dt);
            const float gap = b.contactDist - 0.17f * s;
            if (gap > 0.02f * s && math::dot(heading, aim) > 0.5f)
            {
                const float3 np = b.thorax + aim * math::min(0.5f * gap, 0.8f * dt);
                if (math::distance(np, logical) < 0.35f * s) b.thorax = np;
            }
        }
        else if (!walking && i != 0 && a.state == AntState::Rest && b.act == FoodRole::None && prev.Length() > 0 && prev[0].init != 0 && ants[0].state == AntState::Queen)
        {
            // Hofstaat: Wer dicht bei der Königin sitzt, dreht sich ihr langsam zu (Kopf zu ihrem Leib, nicht zu ihrer Mitte)
            float3 along;
            const AntBody& q = prev[0];
            const float3 axis = q.gaster - q.head;
            const float t = math::saturate(math::dot(b.thorax - q.head, axis) / math::max(1e-4f, math::dot(axis, axis)));
            along = q.head + axis * t - b.thorax;
            along -= up * math::dot(along, up);
            const float d = math::length(along);
            court = d > 0.05f && d < 1.2f;
            // Im Gedränge versperren Nachbarinnen die Drehung: Maßstab ist der ganze Leib, und sie weicht dabei etwas zurück, bis sie Platz hat
            const float faces = math::dot(math::normalizesafe(b.head - b.gaster, heading), along / math::max(1e-4f, d));
            if (court && math::min(faces, math::dot(heading, along / d)) < 0.85f)
            {
                heading = RotateToward(heading, along / d, 4.0f * dt);
                const float3 np = b.thorax - along / d * (0.15f * dt);
                if (faces < 0.5f && d < 0.5f && math::distance(np, logical) < 0.3f * s) b.thorax = np;
            }
        }

        // ---- Brust verfolgt das Ziel mit begrenzter Drehrate ---------------------------------------
        float3 toAim = aim - b.thorax;
        toAim -= up * math::dot(toAim, up) * 0.7f; // vorwiegend in der Lauffläche
        float dist = math::length(toAim);
        float3 pace = float3::zero(); // gewollte Geschwindigkeit
        if (!social && (walking || dist > (court ? 0.5f : 0.12f) * s))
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
            pace = heading * v * along + want * v * (1.0f - along) * 0.3f;
        }
        // Masse: Tempo und Richtung ändern sich weich, auch beim Anhalten (rollt etwa 0,1 s aus)
        b.pace = math::lerp(b.pace, pace, 1.0f - math::exp(-20.0f * dt));
        if (!social) b.thorax += b.pace * dt;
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
        else if ((g.mode == GaitMode::Meet || g.tap != 0 || b.meetT > 0.0f) && b.contactDist < 0.5f)
        {
            float3 toC = b.contact - b.thorax;
            neckTarget = math::atan2(math::dot(toC, side), math::dot(toC, heading));
        }
        else if (walking) neckTarget = 0.12f * Smooth(i, time * 1.3f);
        neckTarget = math::clamp(neckTarget, -NeckLimit, NeckLimit);
        b.neck = math::lerp(b.neck, neckTarget, 1.0f - math::exp(-(g.tap != 0 || g.mode == GaitMode::Meet || b.meetT > 0.0f ? 14.0f : 5.0f) * dt));
        float pitch = g.mode == GaitMode::Groom ? -0.35f : carry ? 0.2f : 0.05f;
        if (b.act == FoodRole::Drink || b.act == FoodRole::FeedLarva) pitch = -0.4f;      // Kopf zum Tropfen / zur Larve gesenkt
        else if (b.act == FoodRole::Receiver) pitch = 0.12f;                              // Bettlerin hebt den Kopf leicht
        else if (b.act == FoodRole::Groomer)
        {
            // Lecken: kleine Kopfstöße in Schüben, dazwischen ruhig
            const uint gk = (uint)i * 64u;
            const float lick = math::saturate(0.3f + 1.4f * AntLife::Drift(time * 0.35f, gk + 22u));
            pitch = -0.15f + 0.07f * lick * math::sin(time * 13.0f + 2.0f * AntLife::Drift(time * 0.6f, gk + 23u)) + 0.08f * AntLife::Drift(time * 0.4f, gk + 24u);
        }
        else if (b.act == FoodRole::Groomed) pitch = -0.2f + 0.1f * AntLife::Drift(time * 0.2f, (uint)i * 64u + 25u);                               // wird geputzt: Kopf gesenkt, hält still
        else if (b.hungry != 0 && !walking) pitch += 0.12f;                              // Hungrige heben den Kopf (Betteln)
        float3 headDir = math::normalizesafe(heading * math::cos(b.neck) + side * math::sin(b.neck), heading);
        headDir = math::normalizesafe(headDir * math::cos(pitch) + up * math::sin(pitch), headDir);
        const float3 headWas = math::normalizesafe(b.head - oldThorax, headDir);
        b.head = b.thorax + headDir * dHT;

        // ---- Hinterleib: am Stielchen, höchstens 25° abgeknickt ------------------------------------------
        const float3 gasterWas = math::normalizesafe(b.gaster - oldThorax, -heading);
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
        b.thorax = Surface(b.thorax, ride, nT, distT, dt);
        // Das Feld reicht nur etwa 1 mm weit. Steht ihre Zelle eine Stufe über der sichtbaren Fläche, schwebte sie dort:
        // unter den Füßen nachsehen und absinken (im Haufen nicht, da liegt sie auf anderen)
        if (distT >= 2.4f * field.grid.cell && b.contactDist > 0.3f * s)
        {
            float3 nb;
            const float under = field.Distance(b.thorax - b.up * field.grid.cell, nb, true);
            if (under < 2.0f * field.grid.cell) b.thorax -= b.up * math::min(math::max(0.0f, under + field.grid.cell - ride), 15.0f * dt * field.grid.cell);
        }
        b.head = Surface(b.head, ride * 1.3f, nH, unusedH, dt, true); // vorne leicht angehoben (Formica ~20°)
        // Der Kopf wird jedes Bild neu aus der Laufrichtung gesetzt: seine Richtung läuft weich nach
        b.head = b.thorax + math::normalizesafe(math::lerp(headWas, math::normalizesafe(b.head - b.thorax, headDir), 1.0f - math::exp(-20.0f * dt)), headDir) * dHT;
        b.gaster = Surface(b.gaster, ride * 1.05f, nG, unusedG, dt, true);
        b.gaster = b.thorax + math::normalizesafe(math::lerp(gasterWas, math::normalizesafe(b.gaster - b.thorax, -dirG), 1.0f - math::exp(-20.0f * dt)), -dirG) * dTG;
        BodyParts::Unfold(b, 0.5f);
        b.clearance = distT;

        // ---- Nachbarinnen wegschieben (Kopf, Brust, Hinterleib gegen alle drei der anderen) ---------------
        if (contactOnly == 0) b.contactDist = 1.0f;
        if (m.bodyPush > 0.0f && contactOnly == 0)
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
        if (g.tap != 0) b.meetT = math::max(b.meetT, 0.1f);
        if (b.meetT < -2.0f && b.contactDist < 0.15f * s && b.contactFacing < -0.3f && Hash01(i * 977 + (int)(time * 2.0f)) < 0.5f)
            b.meetT = 0.5f + Hash01(i * 31 + (int)time) * 1.0f;
        // Wer wach daneben steht, erwidert das Betasten
        if (b.meetT < -3.0f && !walking && b.awake > 0.5f && g.mode != GaitMode::Groom && b.act == FoodRole::None && b.contactDist < 0.24f * s && Hash01(i * 613 + (int)(time * 2.0f)) < 0.3f)
            b.meetT = 0.6f + Hash01(i * 37 + (int)time) * 1.2f;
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

    float3 BodyStepJob::Surface(float3 p, float ride, float3& n, float& dist, float dt, bool hard)
    {
        dist = field.Distance(p, n, true);
        float cell = field.grid.cell;
        // weich einfedern (Beine federn Unebenheiten ab), aber nie tiefer als der Körper dick ist
        const float soft = hard ? 1.0f : 1.0f - math::exp(-SurfaceRate * dt);
        if (dist < ride)
        {
            const float deep = math::max(0.0f, 0.75f * ride - dist);
            p += n * (deep + (ride - dist - deep) * soft); // aus dem Boden
        }
        else if (dist < 2.4f * cell)
            p -= n * math::min((dist - ride) * soft, hard ? 0.5f * cell : 15.0f * dt * cell); // an die Oberfläche (Ameisen haften)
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
    // Körper-Kollision (Positions-Physik wie im Video: Punkte, Abstandsregeln, Abstandsfeld, Nachbarraster)
    // =====================================================================

    void BodyParts::Unfold(AntBody& b, float share)
    {
        const float lH = math::distance(b.head, b.thorax), lG = math::distance(b.gaster, b.thorax);
        const float3 h = math::normalizesafe(b.head - b.thorax, b.heading), t = math::normalizesafe(b.thorax - b.gaster, b.heading);
        const float bend = math::acos(math::clamp(math::dot(h, t), -1.0f, 1.0f));
        if (math::isnan(bend) || bend <= MaxBend) return;
        const float turn = 0.5f * (bend - MaxBend) * share; // jede Hälfte dreht gleich weit
        b.head = b.thorax + BodyStepJob::RotateToward(h, t, turn) * lH;
        b.gaster = b.thorax - BodyStepJob::RotateToward(t, h, turn) * lG;
    }

    void BodyParts::Of(const AntBody& b, bool queen, BodyPart out[3])
    {
        // Maße aus den Meshes der Darstellung (Breite/Höhe gemittelt), siehe AntPose.cpp
        float s = b.scale > 0.0f ? b.scale : 1.0f;
        float3 fwdG = math::normalizesafe(b.thorax - b.gaster, math::normalizesafe(b.head - b.thorax, float3(0, 0, 1)));
        float fill = math::saturate(b.fill);
        float sw = 1.0f + 0.3f * fill, sl = 1.0f + 0.12f * fill;
        const float3 fwdH = math::normalizesafe(b.head - b.thorax, fwdG);
        const float hh = HeadHalf * s;
        out[0].a = b.head + fwdH * hh; out[0].b = b.head - fwdH * hh; out[0].r = 0.044f * s;
        float tr = (queen ? 0.048f : 0.033f) * s, th = (queen ? 0.040f : 0.032f) * s;
        out[1].a = b.thorax + fwdG * th; out[1].b = b.thorax - fwdG * th; out[1].r = tr;
        // Der gezeichnete Hinterleib sitzt dichter an der Brust als der Körperpunkt b.gaster; der der Königin dehnt sich nicht mit dem Kropf
        float gr = queen ? 0.066f * s : 0.054f * s * sw;
        float gh = math::max(0.0f, queen ? 0.103f * s - gr : 0.079f * s * sl - gr);
        float3 gc = b.thorax - fwdG * (GasterAt(queen) * s + (queen ? 0.0f : 0.168f * s * (sl - 1.0f) * 0.5f));
        out[2].a = gc + fwdG * gh; out[2].b = gc - fwdG * gh; out[2].r = gr;
    }

    float BodyParts::SegmentDistance(float3 a0, float3 a1, float3 b0, float3 b1, float3& pa, float3& pb)
    {
        // nächste Punkte zweier Strecken (Ericson, Real-Time Collision Detection 5.1.9); Kugeln (Punkt statt Strecke)
        // gehen den kurzen Weg
        float3 d1 = a1 - a0, d2 = b1 - b0;
        bool pointA = d1.x == 0.0f && d1.y == 0.0f && d1.z == 0.0f, pointB = d2.x == 0.0f && d2.y == 0.0f && d2.z == 0.0f;
        if (pointA && pointB) { pa = a0; pb = b0; return math::distance(pa, pb); }
        if (pointB)
        {
            float l = math::dot(d1, d1);
            pa = a0 + d1 * (l > 1e-10f ? math::saturate(math::dot(b0 - a0, d1) / l) : 0.0f);
            pb = b0;
            return math::distance(pa, pb);
        }
        if (pointA)
        {
            float l = math::dot(d2, d2);
            pb = b0 + d2 * (l > 1e-10f ? math::saturate(math::dot(a0 - b0, d2) / l) : 0.0f);
            pa = a0;
            return math::distance(pa, pb);
        }
        float3 r = a0 - b0;
        float aa = math::dot(d1, d1), ee = math::dot(d2, d2), ff = math::dot(d2, r);
        float sP = 0.0f, tP = 0.0f;
        const float eps = 1e-10f;
        if (aa <= eps && ee <= eps) { sP = 0.0f; tP = 0.0f; }
        else if (aa <= eps) { sP = 0.0f; tP = math::saturate(ff / ee); }
        else
        {
            float cc = math::dot(d1, r);
            if (ee <= eps) { tP = 0.0f; sP = math::saturate(-cc / aa); }
            else
            {
                float bb = math::dot(d1, d2);
                float den = aa * ee - bb * bb;
                sP = den > eps ? math::saturate((bb * ff - cc * ee) / den) : 0.0f;
                tP = (bb * sP + ff) / ee;
                if (tP < 0.0f) { tP = 0.0f; sP = math::saturate(-cc / aa); }
                else if (tP > 1.0f) { tP = 1.0f; sP = math::saturate((bb - cc) / aa); }
            }
        }
        pa = a0 + d1 * sP;
        pb = b0 + d2 * tP;
        return math::distance(pa, pb);
    }

    float3 PartHashJob::BroodPos(const GridInfo& g, int3 cell, int k, byte stage)
    {
        // Häufchen-Spirale je Zelle (AntPose ruft genau diese Funktion): Abstand nach Stadium, höchstens 3 Lagen
        uint key = (uint)g.Index(cell);
        uint h = key * 0x27D4EB2Du ^ (3u * 0x165667B1u + 0x9E3779B9u);
        h ^= h >> 15; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
        float ang = k * 2.39996f + (h & 0xFFFFFFu) / 16777216.0f * 6.283f;
        float spread = stage == Brood::Egg ? 0.13f : stage == Brood::Larva ? 0.22f : 0.30f;
        float rad = g.cell * spread * math::sqrt((float)k);
        float layer = (float)math::min(2, k / 19) * g.cell * (stage == Brood::Egg ? 0.08f : 0.2f);
        return g.Center(cell) + float3(math::cos(ang) * rad, -g.cell * 0.5f + layer, math::sin(ang) * rad);
    }

    float PartHashJob::BroodRadius(const Brood& br, float larvaSeconds)
    {
        if (br.stage == Brood::Egg) return 0.022f;
        if (br.stage == Brood::Larva) return (0.06f + 0.24f * math::saturate(br.age / math::max(larvaSeconds, 1.0f))) * 0.3f;
        if (br.stage == Brood::Pupa) return 0.075f;
        return 0.0f;
    }

    void PartHashJob::Execute()
    {
        int n = bodies.Length();
        int nb = brood.Length();
        if (partsOnly != 0)
        {
            // nur die Formen nachführen (Raster und Nachbarlisten bleiben vom ersten Durchlauf)
            for (int q = 0, count = only != nullptr ? (int)only->size() : n; q < count; q++)
            {
                const int i = only != nullptr ? (*only)[(size_t)q] : q;
                if (partA[i * 3].w <= 0.0f) continue;
                BodyPart p[3];
                BodyParts::Of(bodies[i], ants[i].state == AntState::Queen, p);
                for (int k = 0; k < 3; k++)
                {
                    partA[i * 3 + k] = float4(p[k].a, p[k].r);
                    partB[i * 3 + k] = float4(p[k].b, partB[i * 3 + k].w);
                }
            }
            return;
        }
        // Brut: liegende Stücke je Zelle in Index-Reihenfolge durchzählen (wie die Darstellung)
        std::vector<int2> own;
        std::vector<int2>& ord = order != nullptr ? *order : own;
        ord.clear();
        std::vector<float4> old((size_t)broodSphere.Length());
        for (int q = 0; q < broodSphere.Length(); q++) old[(size_t)q] = broodSphere[q];
        const bool shaped = broodShape != nullptr && broodShapeKey != nullptr && (int)broodShape->size() == nb * BroodBalls && (int)broodShapeKey->size() == nb;
        for (int bi = 0; bi < nb; bi++)
        {
            for (int q = 0; q < BroodBalls; q++) broodSphere[bi * BroodBalls + q] = float4::zero();
            const Brood& br = brood[bi];
            if (br.stage == Brood::None) continue;
            if (br.carrier > 0 && br.carrier < ants.Length() && ants[br.carrier].state == AntState::BroodCarry && ants[br.carrier].broodItem == bi)
                continue;
            if (!grid.InBounds(br.cell)) continue;
            ord.push_back(int2(grid.Index(br.cell), bi));
        }
        std::sort(ord.begin(), ord.end(), [](const int2& x, const int2& y) { return x.x != y.x ? x.x < y.x : x.y < y.y; });
        for (size_t q = 0, k = 0; q < ord.size(); q++)
        {
            k = q > 0 && ord[q].x == ord[q - 1].x ? k + 1 : 0;
            const Brood& br = brood[ord[q].y];
            float r = BroodRadius(br, larvaSeconds);
            float3 c = BroodPos(grid, br.cell, (int)k, br.stage) + float3(0.0f, r * 0.9f, 0.0f);
            const int bi = ord[q].y;
            if (shaped && (*broodShapeKey)[(size_t)bi] == ord[q].x * 4 + (int)br.stage)
                for (int s = 0; s < BroodBalls; s++) broodSphere[bi * BroodBalls + s] = (*broodShape)[(size_t)(bi * BroodBalls + s)];
            else broodSphere[bi * BroodBalls] = float4(c, r);
        }

        for (int k = 0; k < start.Length(); k++) start[k] = 0;
        big[0] = 0;
        for (int i = 0; i < n; i++)
        {
            bool valid = ants[i].state != AntState::Unborn && bodies[i].init != 0;
            BodyPart p[3];
            if (valid) BodyParts::Of(bodies[i], ants[i].state == AntState::Queen, p);
            for (int k = 0; k < 3; k++)
            {
                partA[i * 3 + k] = valid ? float4(p[k].a, p[k].r) : float4::zero();
                partB[i * 3 + k] = valid ? float4(p[k].b, 1.0f) : float4::zero();
                if (!valid) continue;
                if (p[k].r + 0.5f * math::distance(p[k].a, p[k].b) > BigReach) { partB[i * 3 + k].w = 2.0f; big[1 + big[0]++] = i * 3 + k; }
                else start[Key(p[k].Mid(), mask) + 1]++;
            }
        }
        for (int bi = 0; bi < broodSphere.Length(); bi++)
            if (broodSphere[bi].w > 0.0f) start[Key(broodSphere[bi].xyz(), mask) + 1]++;
        // Wer sich seit seiner letzten Nachbarsuche weit bewegt hat (oder neu ist), steht in seiner Zelle vorn: Er selbst sucht
        // neu, die Stillstehenden ringsum sehen nur diese Einträge an und ergänzen ihre gemerkte Liste
        std::vector<byte> moved((size_t)(n * 3 + broodSphere.Length()), 1);
        if (candAt.IsCreated())
        {
            float lim = 0.25f * BodyCollideJob::CandMargin * BodyCollideJob::CandMargin;
            for (int i = 0; i < n; i++)
            {
                if (partA[i * 3].w <= 0.0f) continue;
                bool far = false; // die Ameise sucht für alle drei Teile neu, also gelten auch alle drei als bewegt
                for (int id = i * 3; id < i * 3 + 3; id++)
                    far = far || candAt[id].w <= 0.0f || math::distancesq(candAt[id].xyz(), (partA[id].xyz() + partB[id].xyz()) * 0.5f) >= lim;
                for (int id = i * 3; id < i * 3 + 3; id++) moved[(size_t)id] = far ? 1 : 0;
            }
            // verrückte oder neue Brut
            for (int q = 0; q < broodSphere.Length(); q++)
                moved[(size_t)(n * 3 + q)] = old[(size_t)q].w <= 0.0f || math::distancesq(old[(size_t)q].xyz(), broodSphere[q].xyz()) > 1e-8f ? 1 : 0;
        }
        if (cellMoved.IsCreated()) cellMoved.Clear();
        for (int k = 1; k < start.Length(); k++) start[k] += start[k - 1];
        for (int pass = 1; pass >= 0; pass--)
        {
            for (int id = 0; id < n * 3; id++)
            {
                if (partA[id].w <= 0.0f || partB[id].w > 1.5f || moved[(size_t)id] != pass) continue;
                int key = Key((partA[id].xyz() + partB[id].xyz()) * 0.5f, mask);
                items[start[key]++] = id;
                if (pass == 1 && cellMoved.IsCreated()) cellMoved[key]++;
            }
            for (int bi = 0; bi < broodSphere.Length(); bi++)
            {
                if (broodSphere[bi].w <= 0.0f || moved[(size_t)(n * 3 + bi)] != pass) continue;
                int key = Key(broodSphere[bi].xyz(), mask);
                items[start[key]++] = n * 3 + bi;
                if (pass == 1 && cellMoved.IsCreated()) cellMoved[key]++;
            }
        }
        for (int k = start.Length() - 1; k > 0; k--) start[k] = start[k - 1];
        start[0] = 0;
        // Hüllkugeln in Raster-Reihenfolge ablegen: die Nachbarsuche liest dann zusammenhängenden Speicher
        int total = start[start.Length() - 1];
        for (int it = 0; it < total; it++)
        {
            int id = items[it];
            if (id < n * 3)
            {
                float3 a = partA[id].xyz(), b = partB[id].xyz();
                sortedMid[it] = float4((a + b) * 0.5f, partA[id].w + 0.5f * math::distance(a, b));
            }
            else sortedMid[it] = broodSphere[id - n * 3];
        }
    }

    float3 BodyCollideJob::SoilPush(const BodyPart& p, float3& n) const
    {
        float3 best = float3::zero();
        float worst = 0.0f;
        int samples = math::distancesq(p.a, p.b) > 1e-8f ? 3 : 1;
        n = float3(0, 1, 0);
        for (int k = 0; k < samples; k++)
        {
            float3 q = k == 0 ? p.Mid() : k == 1 ? p.a : p.b;
            float3 nq;
            float d = field.Distance(q, nq, true);
            if (k == 0) n = nq;
            float pen = p.r - d;
            if (pen > worst) { worst = pen; best = nq * pen; }
        }
        return best;
    }

    void BodyCollideJob::StayDry(AntBody& b, const SoilSdf* sdf)
    {
        if (sdf == nullptr || !sdf->NearDish(b.thorax)) return;
        const float s = b.scale > 0.0f ? b.scale : 1.0f;
        const float3 by = sdf->KeepDry(b.thorax, 0.06f * s) - b.thorax;
        b.thorax += by;
        b.head = sdf->KeepDry(b.head + by, 0.02f * s); // nur der Mund reicht an den Tropfen
        b.gaster = sdf->KeepDry(b.gaster + by, 0.06f * s);
    }

    void BodySettleJob::Execute(int i)
    {
        const Ant& a = ants[i];
        AntBody& b = bodies[i]; // ohne Kopie: der Körper ist groß, die meisten Tiere brauchen hier nichts
        const AntBody& was = prev[i];
        if (a.state == AntState::Unborn || b.init == 0 || was.init == 0) return;
        if (focus.w > 0.0f && math::distancesq(b.thorax, focus.xyz()) > focus.w * focus.w) return;
        if (unseen != nullptr && unseen[i] != 0) return;
        struct { float3 head, thorax, gaster; } o = { was.head, was.thorax, was.gaster };
        if (was.swayed != 0) { o.head -= was.swayH; o.thorax -= was.swayT; o.gaster -= was.swayG; }
        float3 step = b.thorax - o.thorax;
        if (math::lengthsq(step) > Jump * Jump) return;
        if (math::lengthsq(step) + math::distancesq(b.head, o.head) + math::distancesq(b.gaster, o.gaster) < 1e-10f) return;
        float s = b.scale > 0.0f ? b.scale : 1.0f;
        bool moves = (gait[i].mode == GaitMode::Walk && gait[i].speed > 0.01f) || (b.act != FoodRole::None && b.act != FoodRole::Groomed);
        if (moves && b.contactDist > Crowd * s) return; // freier Lauf bleibt, wie er ist
        float f = 1.0f - math::exp(-(moves ? RateMoving : Rate) * dt);
        // Wer läuft oder an die Partnerin heranrückt, kommt voran wie gewollt; nur zur Seite, hoch und zurück geht es träge
        float3 ahead = moves ? b.heading * math::max(0.0f, math::dot(step, b.heading)) : float3::zero();
        const float3 cH = b.head, cT = b.thorax, cG = b.gaster; // aus der Kollision: steckt nirgends
        b.thorax = o.thorax + ahead + (step - ahead) * f;
        float3 h1 = math::normalizesafe(b.head - (o.thorax + step), b.heading), h0 = math::normalizesafe(o.head - o.thorax, h1);
        float3 g1 = math::normalizesafe(b.gaster - (o.thorax + step), -b.heading), g0 = math::normalizesafe(o.gaster - o.thorax, g1);
        // Die Länge federt mit: Wer eingeklemmt sitzt, den drückt der Sand etwas zusammen. Streckte er sich jedes Bild ganz,
        // schöbe der Sand ihn jedes Bild woandershin zurück.
        const float dHT = AntShape::HeadToThorax * s, dTG = AntShape::ThoraxToGaster * s;
        const float lH = math::lerp(math::min(dHT, math::distance(o.head, o.thorax)), dHT, f);
        const float lG = math::lerp(math::min(dTG, math::distance(o.gaster, o.thorax)), dTG, f);
        b.head = b.thorax + math::normalizesafe(math::lerp(h0, h1, f), h1) * lH;
        b.gaster = b.thorax + math::normalizesafe(math::lerp(g0, g1, f), g1) * lG;

        // Nie im Sand stehen bleiben (wie am Ende der Kollision); kaum verschoben: nichts zu prüfen
        if (math::max(math::distancesq(b.thorax, cT), math::max(math::distancesq(b.head, cH), math::distancesq(b.gaster, cG))) < Near * Near) return;
        bool queen = a.state == AntState::Queen;
        BodyCollideJob soil;
        soil.field = field;
        BodyPart P[3];
        float3 n;
        BodyParts::Of(b, queen, P);
        b.thorax += soil.SoilPush(P[1], n);
        BodyParts::Of(b, queen, P);
        b.head += soil.SoilPush(P[0], n);
        b.gaster += soil.SoilPush(P[2], n) * (AntShape::ThoraxToGaster / BodyParts::GasterAt(queen));
        BodyCollideJob::StayDry(b, field.sdf);
    }

    void BodyCollideJob::Execute(int i)
    {
        AntBody b = src[i];
        const Ant& a = ants[i];
        if (a.state == AntState::Unborn || b.init == 0) for (int k = 0; k < 3; k++) candAt[i * 3 + k] = float4::zero();
        bool outside = (focus.w > 0.0f && math::distancesq(b.thorax, focus.xyz()) > focus.w * focus.w) || (unseen != nullptr && unseen[i] != 0);
        if (outside && collect != 0 && a.state != AntState::Unborn && b.init != 0)
        {
            // weit von der Kamera: nur aus Sand/Glas holen (billig), keine Nachbarn
            bool q = a.state == AntState::Queen;
            BodyPart P0[3];
            float3 n0;
            BodyParts::Of(b, q, P0);
            b.thorax += SoilPush(P0[1], n0);
            BodyParts::Of(b, q, P0);
            b.head += SoilPush(P0[0], n0);
            float lever = AntShape::ThoraxToGaster / BodyParts::GasterAt(q);
            b.gaster += SoilPush(P0[2], n0) * lever;
            StayDry(b, field.sdf);
            for (int k = 0; k < 3; k++) candAt[i * 3 + k] = float4::zero();
            if (b.act == FoodRole::None) b.contactDist = 1.0f;
            dst[i] = b;
            activeOut[i] = 0;
            return;
        }
        if (a.state == AntState::Unborn || b.init == 0 || outside || (activeIn.IsCreated() && activeIn[i] == 0))
        {
            // ab dem 2. Durchlauf nur noch, wer im letzten etwas berührt hat (die anderen stehen schon frei)
            dst[i] = b;
            activeOut[i] = 0;
            return;
        }
        bool queen = a.state == AntState::Queen;
        float s = b.scale > 0.0f ? b.scale : 1.0f;
        float dHT = AntShape::HeadToThorax * s, dTG = AntShape::ThoraxToGaster * s;
        // Der gezeichnete Hinterleib sitzt nicht genau am Körperpunkt (Hebel)
        float gLever = AntShape::ThoraxToGaster / BodyParts::GasterAt(queen);
        int nAnts = src.Length();
        int myPartner = food.Length() > i ? food[i].partner : -1;
        bool touching = food.Length() > i && b.act != FoodRole::None && b.act != FoodRole::FeedLarva && b.act != FoodRole::Drink;

        BodyPart P[3];
        BodyParts::Of(b, queen, P);
        float3 push[3] = { float3::zero(), float3::zero(), float3::zero() };
        float3 pushAnt[3] = { float3::zero(), float3::zero(), float3::zero() }; // nur der Anteil von anderen Ameisen
        float most[3] = { 0.0f, 0.0f, 0.0f };
        float myReach[3];
        for (int k = 0; k < 3; k++) myReach[k] = P[k].r + 0.5f * math::distance(P[k].a, P[k].b);
        // Teil k gegen Form id (Anfang qa, Ende qb, Radius qr); Mitten-Abstand ist schon grob geprüft
        // Fühler-Kontakt: nächster fremder Kopf (Fühler reichen ~2 mm, die Nachbarliste des Kopfes deckt das ab)
        float bestHead = 1.0f;
        int bestJ = -1;
        auto test = [&](int k, int id, float3 qa, float3 qb, float qr)
        {
            float w = 1.0f; // Brut gibt nicht nach: die Ameise steigt darüber
            float allow = 0.0f;
            if (id < nAnts * 3)
            {
                int j = id / 3, pk = id - j * 3;
                if (j == i) return;
                if (k == 0 && pk == 0)
                {
                    float dh = math::distance(P[0].Mid(), (qa + qb) * 0.5f);
                    if (dh < bestHead) { bestHead = dh; bestJ = j; }
                }
                // Füttern/Putzen: Kopf an Kopf bzw. Kopf an Körper ist gewollt, aber nur auf der Oberfläche
                if ((k == 0 || pk == 0) && touching && (myPartner == j || (food.Length() > j && food[j].partner == i))) allow = (0.012f + ((k == 0) + (pk == 0)) * BodyParts::HeadHalf) * s;
                w = soft;
            }
            float3 pa, pb;
            float d = BodyParts::SegmentDistance(P[k].a, P[k].b, qa, qb, pa, pb);
            float ov = P[k].r + qr - d - allow;
            if (ov <= 0.0f) return;
            // genau übereinander: deterministisch zur Seite (nach Index)
            float3 dir = d > 1e-6f ? (pa - pb) / d : math::normalizesafe(math::cross(b.up, b.heading), float3(1, 0, 0)) * (id > i * 3 ? 1.0f : -1.0f);
            if (id >= nAnts * 3)
            {
                // Kugeln eines Brutstücks überlappen sich: nur herausschieben, was die anderen noch nicht geschafft haben
                ov -= math::max(0.0f, math::dot(push[k] - pushAnt[k], dir));
                if (ov <= 0.0f) return;
            }
            push[k] += dir * ov * w;
            most[k] = math::max(most[k], ov * w);
            if (id < nAnts * 3) pushAnt[k] += dir * ov * w;
        };
        const float C = PartHashJob::CellSize;
        auto shape = [&](int id, float3& qa, float3& qb, float& qr)
        {
            if (id < nAnts * 3) { qa = partA[id].xyz(); qb = partB[id].xyz(); qr = partA[id].w; }
            else { float4 bs = broodSphere[id - nAnts * 3]; qa = bs.xyz(); qb = qa; qr = bs.w; }
        };
        float3 mids[3];
        float3 lo3 = float3(1e9f, 1e9f, 1e9f), hi3 = float3(-1e9f, -1e9f, -1e9f);
        for (int k = 0; k < 3; k++)
        {
            mids[k] = P[k].Mid();
            float range = myReach[k] + PartHashJob::BigReach + CandMargin;
            lo3 = math::min(lo3, mids[k] - range);
            hi3 = math::max(hi3, mids[k] + range);
        }
        int3 lo = int3(math::floor(lo3 / C)), hi = int3(math::floor(hi3 / C));
        // Im ersten Durchlauf die Listen auffrischen. Hat sich die Ameise seit ihrer letzten Suche kaum bewegt, bleibt ihre Liste und
        // es kommen nur Nachbarn dazu, die sich weit bewegt haben (im Pulk stehen die meisten still). Sonst sucht sie alles neu.
        // Die Suche geht einmal über den Kasten aller drei Teile: jede Zelle und jeder Eintrag nur einmal. Liegen im Pulk mehr als
        // CandMax Teile in Reichweite, bleiben die nächsten auf der Liste.
        float3 qa, qb;
        float qr = 0.0f;
        if (collect != 0)
        {
            bool keep = cellMoved.IsCreated();
            for (int k = 0; k < 3 && keep; k++)
            {
                float4 at = candAt[i * 3 + k];
                keep = at.w > 0.0f && math::distancesq(at.xyz(), mids[k]) < 0.25f * CandMargin * CandMargin;
            }
            struct Near { float rank; int id; }; // Abstand der Mitten im Verhältnis zur Reichweite (im Quadrat), Form
            constexpr int Room = CandMax * 4;     // so viele sammeln, dann auf die nächsten CandMax kürzen
            const auto nearer = [](const Near& x, const Near& y) { return x.rank != y.rank ? x.rank < y.rank : x.id < y.id; };
            Near found[3][Room];
            int cnt[3] = { 0, 0, 0 };
            float worst[3] = { 1.0f, 1.0f, 1.0f }; // weiter weg kommt nicht mehr auf die Liste
            auto shorten = [&](int k)
            {
                std::nth_element(found[k], found[k] + (CandMax - 1), found[k] + cnt[k], nearer);
                cnt[k] = CandMax;
                worst[k] = found[k][CandMax - 1].rank;
            };
            if (keep)
                for (int k = 0; k < 3; k++)
                {
                    // wer inzwischen weggegangen ist, macht seinen Platz frei
                    const int slot = (i * 3 + k) * CandMax;
                    for (int q = 0, had = candCount[i * 3 + k]; q < had; q++)
                    {
                        const int id = cand[slot + q];
                        shape(id, qa, qb, qr);
                        const float reach = myReach[k] + CandMargin + qr + 0.5f * math::distance(qa, qb);
                        const float dq = math::distancesq((qa + qb) * 0.5f, mids[k]);
                        if (qr > 0.0f && dq < reach * reach) found[k][cnt[k]++] = Near{ dq / (reach * reach), id };
                    }
                    if (cnt[k] == CandMax) shorten(k);
                }
            for (int cz = lo.z; cz <= hi.z; cz++)
            for (int cy = lo.y; cy <= hi.y; cy++)
            for (int cx = lo.x; cx <= hi.x; cx++)
            {
                int3 cc = int3(cx, cy, cz);
                // Ecken des Kastens, die kein Teil erreicht, gleich auslassen
                const float3 cellMid = (float3(cc) + 0.5f) * C;
                bool inReach = false;
                for (int k = 0; k < 3; k++)
                {
                    const float3 gap = math::max(math::abs(cellMid - mids[k]) - 0.5f * C, float3::zero());
                    const float range = myReach[k] + PartHashJob::BigReach + CandMargin;
                    inReach |= math::dot(gap, gap) < range * range;
                }
                if (!inReach) continue;
                int key = BodyHash::Key(cc, mask);
                for (int it = start[key], end = keep ? it + cellMoved[key] : start[key + 1]; it < end; it++)
                {
                    float4 H = sortedMid[it];
                    float3 hm = H.xyz();
                    float dq[3], rq[3];
                    bool nearAny = false;
                    for (int k = 0; k < 3; k++)
                    {
                        const float reach = myReach[k] + H.w + CandMargin;
                        rq[k] = reach * reach;
                        dq[k] = math::distancesq(hm, mids[k]);
                        nearAny |= dq[k] < rq[k] * worst[k];
                    }
                    if (!nearAny) continue;
                    // nur in der echten Rasterzelle zählen (Hash-Kollision sonst doppelt)
                    if (math::any(int3(math::floor(hm / C)) != cc)) continue;
                    int id = items[it];
                    if (id < nAnts * 3 && id / 3 == i) continue;
                    for (int k = 0; k < 3; k++)
                    {
                        if (dq[k] >= rq[k] * worst[k]) continue;
                        if (keep)
                        {
                            bool listed = false; // steht schon auf der Liste
                            const int slot = (i * 3 + k) * CandMax;
                            for (int q = 0; q < candCount[i * 3 + k] && !listed; q++) listed = cand[slot + q] == id;
                            if (listed) continue;
                        }
                        found[k][cnt[k]++] = Near{ dq[k] / rq[k], id };
                        if (cnt[k] == Room) shorten(k);
                    }
                }
            }
            for (int k = 0; k < 3; k++)
            {
                if (cnt[k] > CandMax) shorten(k);
                for (int q = 0; q < cnt[k]; q++) cand[(i * 3 + k) * CandMax + q] = found[k][q].id;
            }
            for (int k = 0; k < 3; k++)
            {
                candCount[i * 3 + k] = cnt[k];
                if (!keep) candAt[i * 3 + k] = float4(mids[k], 1.0f);
            }
        }
        for (int k = 0; k < 3; k++)
        {
            int slot = (i * 3 + k) * CandMax;
            int cnt = candCount[i * 3 + k];
            for (int q = 0; q < cnt; q++)
            {
                int id = cand[slot + q];
                shape(id, qa, qb, qr);
                float reach = myReach[k] + qr + 0.5f * math::distance(qa, qb);
                if (math::distancesq((qa + qb) * 0.5f, mids[k]) >= reach * reach) continue;
                test(k, id, qa, qb, qr);
            }
        }
        // große Teile (Königin) stehen nicht im Raster, sondern in einer kurzen Liste
        for (int k = 0; k < 3; k++)
            for (int q = 0; q < big[0]; q++)
            {
                int id = big[1 + q];
                shape(id, qa, qb, qr);
                test(k, id, qa, qb, qr);
            }

        // Im Gedränge zieht jede Nachbarin einzeln: Die Summe schösse über das Ziel hinaus und das Tier spränge Bild für Bild
        // hin und her. Deshalb höchstens so weit wie die tiefste einzelne Überlappung.
        for (int k = 0; k < 3; k++)
        {
            float len = math::length(push[k]);
            if (len > most[k] && len > 1e-6f) { float f = most[k] / len; push[k] *= f; pushAnt[k] *= f; }
            // Volle Liste = Pulk, in dem kein Platz zum Ausweichen ist: sanfter schieben, sonst zittert er nur
            if (candCount[i * 3 + k] >= CandMax) { push[k] *= 0.35f; pushAnt[k] *= 0.35f; }
        }

        // Nicht in den Boden schieben lassen, dann ganz aus Sand und Glas
        float3 oldHeadDir = math::normalizesafe(b.head - b.thorax, b.heading);
        const bool dish = field.sdf != nullptr && field.sdf->NearDish(b.thorax);
        for (int k = 0; k < 3; k++)
        {
            BodyPart q = P[k];
            float3 n;
            float dn = field.Distance(q.Mid(), n, true);
            // Höchstens stackLayer über dem Boden: Wer schon so hoch liegt, wird von anderen nicht weiter nach oben geschoben,
            // nur zur Seite (sonst stapeln sich bei 2000 Tieren Türme am Eingang).
            float up = math::dot(pushAnt[k], n);
            if (up > 0.0f && dn > q.r + stackLayer * s) push[k] -= n * up;
            // dasselbe senkrecht (im Gang ist die nächste Fläche oft die Wand): liegt eine Körperhöhe unter ihr noch Luft, nicht höher
            float upY = push[k].y;
            float3 n2;
            if (upY > 0.0f && pushAnt[k].y > 0.0f && field.Distance(q.Mid() - float3(0.0f, q.r + stackLayer * s, 0.0f), n2, true) > q.r)
                push[k].y -= math::min(upY, pushAnt[k].y);
            float into = math::dot(push[k], n);
            if (into < 0.0f && dn < q.r + field.grid.cell) push[k] -= n * into;
            if (dish) push[k] = field.sdf->AlongEdge(q.Mid(), push[k], (k == 0 ? 0.02f : 0.06f) * s);
            q.a += push[k]; q.b += push[k];
            push[k] += SoilPush(q, n);
        }
        b.head += push[0];
        b.thorax += push[1];
        b.gaster += push[2] * gLever;

        // Schub längs der Achse nimmt die Brust zur Hälfte mit: Mit ihr als festem Anker ginge er ganz verloren und
        // Hinterleib an Hinterleib bliebe ineinander stecken
        {
            const float3 aH = math::normalizesafe(b.head - b.thorax, b.heading), aG = math::normalizesafe(b.gaster - b.thorax, -b.heading);
            b.thorax += (aG * (math::distance(b.gaster, b.thorax) - dTG) + aH * (math::distance(b.head, b.thorax) - dHT)) * 0.5f;
        }
        // Abstandsregeln wie bei der Kette: Brust ist der Anker
        b.head = b.thorax + math::normalizesafe(b.head - b.thorax, b.heading) * dHT;
        b.gaster = b.thorax + math::normalizesafe(b.gaster - b.thorax, -b.heading) * dTG;
        BodyParts::Unfold(b, 0.5f);

        if (last != 0)
        {
            // Zum Schluss: was jetzt noch im Sand steckt, wird ganz herausgeholt (Kette darf minimal nachgeben)
            BodyParts::Of(b, queen, P);
            float3 n;
            b.thorax += SoilPush(P[1], n);
            BodyParts::Of(b, queen, P);
            b.head += SoilPush(P[0], n);
            b.gaster += SoilPush(P[2], n) * gLever;
            StayDry(b, field.sdf);
        }

        if (collect != 0 && b.act == FoodRole::None)
        {
            // Beim Antippen zählt die Partnerin, auch wenn sie noch weiter weg steht als die Nachbarliste reicht
            const int with = mate != nullptr ? mate[i] : -1;
            if (with >= 0 && with < nAnts && src[with].init != 0) { bestJ = with; bestHead = math::distance(b.head, src[with].head); }
            b.contactDist = bestHead;
            if (bestJ >= 0) { b.contact = src[bestJ].head; b.contactFacing = math::dot(b.heading, src[bestJ].heading); }
        }
        activeOut[i] = (byte)(math::lengthsq(push[0]) + math::lengthsq(push[1]) + math::lengthsq(push[2]) > 1e-10f ? 1 : 0);

        // Laufrichtung folgt halb der Drehung, die die Kollision dem Kopf gegeben hat (weicht aus statt hineinzudrücken)
        float3 newHeadDir = math::normalizesafe(b.head - b.thorax, oldHeadDir);
        float3 hd = b.heading + (newHeadDir - oldHeadDir) * 0.5f;
        hd -= b.up * math::dot(hd, b.up);
        b.heading = math::normalizesafe(hd, b.heading);
        dst[i] = b;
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
        Taps = Encounters();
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
        // Zählen, wer wo steht: braucht nur die Ameisen, die sich bis AntDecideJob nicht mehr bewegen. Läuft neben dem
        // Stoffwechsel auf den anderen Kernen
        CrowdCountJob meet;
        {
            const bool fresh = PrepareCounts(colony, soil);
            meet.crowdGrid = colony->CrowdGrid; meet.ants = colony->Ants; meet.crowd = Nearby; meet.touched = NearbyTouched; meet.fullClear = fresh; meet.all = true;
        }
        Jobs::Tasks beside;
        beside.push_back([&meet] { CrowdCountJob j = meet; j.Execute(); });
        // Verkehr: Belegung der Gänge für die Wegwahl in AntDecideJob
        TrafficCountJob tj;
        if (Settings->traffic)
        {
            tj.tg = TrafficGrid;
            tj.ants = colony->Ants;
            tj.count = Traffic;
            tj.at = trafficAt;
            tj.seen = trafficSeen;
            tj.now = ++trafficNow;
            beside.push_back([&tj] { TrafficCountJob j = tj; j.Execute(); });
        }
        if (mp.enabled != 0) beside.push_back([this, colony] { Taps.Collect(colony->Ants, Gait); }); // Gang und Ameisen ändert der Stoffwechsel nicht
        Food.ScheduleTick(dt, Gait, colony, soil, beside);
        GaitTickJob job;
        job.m = mp;
        job.dt = dt;
        job.grid = soil->Grid;
        job.crowdGrid = colony->CrowdGrid;
        job.ants = colony->Ants;
        job.crowd = Nearby;
        job.heightMap = soil->HeightMap;
        job.initialHeight = soil->InitialHeight;
        job.trailPher = colony->TrailPher;
        job.food = Food.Food;
        job.starveSlow = Food.Settings != nullptr && Food.Settings->enabled ? math::saturate(Food.Settings->starveSlow) : 0.0f;
        job.world = colony->World;
        job.cells = soil->Cells;
        if (mp.enabled != 0)
        {
            const double t0 = Jobs::Profile ? Jobs::NowMs() : 0.0;
            Taps.Tick(dt, mp.tapTime, soil->Grid, colony->CrowdGrid, colony->Ants, Food.Food, soil->Cells, soil->HeightMap, soil->InitialHeight, seed);
            if (Jobs::Profile) Jobs::AddTime("Encounters", Jobs::NowMs() - t0);
            job.tap = Taps.Hold.data();
        }
        job.gait = Gait;
        job.speed = Speed;
        Jobs::Tasks track;
        if (colony->World != nullptr) track.push_back([colony] { colony->World->Foraging.Collect(*colony->World); }); // liest nur Ameisen und Gedächtnis
        ScheduleParallel(job, Gait.Length(), 64, "GaitTickJob", track);
    }

    TrafficParams AntMotion::TrafficP() const
    {
        TrafficParams t;
        t.on = (byte)(Settings != nullptr && Settings->traffic && Traffic.IsCreated() ? 1 : 0);
        if (Settings == nullptr) return t;
        t.laneAir = math::max(0.5f, Settings->laneAir);
        t.avoid = math::max(0.0f, Settings->trafficAvoid);
        t.wait = math::saturate(Settings->trafficWait);
        t.wall = math::max(1.0f, Settings->trafficWall);
        t.push = math::saturate(Settings->trafficPush);
        t.pushWidth = math::max(1.0f, Settings->trafficPushWidth);
        return t;
    }

    TrafficFlow AntMotion::Flow() const
    {
        TrafficFlow f;
        f.seen = trafficSeen; f.now = trafficNow;
        if (Settings != nullptr)
        {
            f.hold = math::max(1, (int)math::round(Settings->trafficPushTime / SimWorld::TickSeconds));
            f.holdNest = math::max(1, (int)math::round(Settings->trafficPushNest / SimWorld::TickSeconds));
        }
        return f;
    }

    bool AntMotion::PrepareCounts(const AntSystem* colony, const SoilSystem* soil)
    {
        const bool fresh = !Nearby.IsCreated() || Nearby.Length() != colony->CrowdGrid.Count();
        if (fresh)
        {
            if (Nearby.IsCreated()) { Nearby.Dispose(); NearbyTouched.Dispose(); }
            Nearby = NativeArray<int>(colony->CrowdGrid.Count());
            NearbyTouched = NativeArray<int>(colony->Ants.Length());
        }
        if (Settings->traffic && !Traffic.IsCreated())
        {
            TrafficGrid.Init(soil->Grid);
            Traffic = NativeArray<byte>(TrafficGrid.Count());
            for (int k = 0; k < Traffic.Length(); k++) Traffic[k] = 0;
            trafficAt = NativeArray<int>(colony->Ants.Length());
            for (int k = 0; k < trafficAt.Length(); k++) trafficAt[k] = -1;
            trafficSeen = NativeArray<int>(TrafficGrid.Count() * TrafficFlow::Dirs);
            for (int k = 0; k < trafficSeen.Length(); k++) trafficSeen[k] = -1000000;
            trafficNow = 0;
        }
        return fresh;
    }

    void AntMotion::DisposeTraffic()
    {
        if (Traffic.IsCreated()) Traffic.Dispose();
        if (trafficAt.IsCreated()) trafficAt.Dispose();
        if (trafficSeen.IsCreated()) trafficSeen.Dispose();
    }

    void AntMotion::FocusNearest(const AntSystem& colony, float3 camera, int count, float least, float seconds, bool closed)
    {
        CollideFocus = camera;
        std::vector<float> away;
        const int n = Bodies.IsCreated() ? math::min(Bodies.Length(), colony.Ants.Length()) : 0;
        Unseen.clear();
        if (closed && n > 0 && colony.World != nullptr && colony.World->Soil.HeightMap.IsCreated())
        {
            const GridInfo& g = colony.World->Soil.Grid;
            const NativeArray<int>& top = colony.World->Soil.HeightMap;
            const int roof = math::max(1, (int)math::ceil(0.4f / g.cell)), side = (int)math::ceil(1.5f / g.cell);
            Unseen.assign((size_t)n, 0);
            for (int i = 0; i < n; i++)
            {
                const float3 at = Bodies[i].thorax;
                if (math::distancesq(at, camera) < 3.0f * 3.0f) continue;
                const int3 c = g.WorldToCell(at);
                if (!g.InBounds(c) || top[g.Column(c)] - c.y < roof) continue;
                // nah an der Scheibe sieht man in die Gänge hinein (auch im runden Glas und am Spalt zum zweiten Terrarium)
                if (g.InBounds(c + int3(side, 0, 0)) && g.InBounds(c - int3(side, 0, 0)) && g.InBounds(c + int3(0, 0, side)) && g.InBounds(c - int3(0, 0, side)))
                    Unseen[(size_t)i] = 1;
            }
        }
        away.reserve((size_t)n);
        for (int i = 0; i < n; i++)
            if (colony.Ants[i].state != AntState::Unborn && Bodies[i].init != 0 && (Unseen.empty() || Unseen[(size_t)i] == 0)) away.push_back(math::distance(Bodies[i].thorax, camera));
        float want = least;
        if (!away.empty() && count > 0)
        {
            const size_t k = (size_t)math::min(count, (int)away.size()) - 1;
            std::nth_element(away.begin(), away.begin() + (std::ptrdiff_t)k, away.end());
            want = math::max(least, away[k] + 0.1f);
        }
        CollideRadius = want >= CollideRadius ? want : math::max(want, CollideRadius * math::exp(-0.3f * math::max(0.0f, seconds)));
        // Die nächsten Tiere sieht man genau: Sie bekommen zusätzliche Durchläufe, bis Haufen wirklich getrennt sind
        want = 0.0f;
        if (!away.empty() && !Hurry)
        {
            const size_t k = (size_t)math::min(NearCount, (int)away.size()) - 1;
            std::nth_element(away.begin(), away.begin() + (std::ptrdiff_t)k, away.end());
            want = math::min(away[k], NearReach);
        }
        NearRadius = want >= NearRadius ? want : math::max(want, NearRadius * math::exp(-0.3f * math::max(0.0f, seconds)));
    }

    void AntMotion::AssignRim(const AntSystem* colony)
    {
        const int n = colony->Ants.Length();
        if (rimSlot.Length() != n) { if (rimSlot.IsCreated()) rimSlot.Dispose(); rimSlot = NativeArray<float4>(n); rimUsed.clear(); }
        for (int i : rimUsed) rimSlot[i] = float4::zero();
        rimUsed.clear();
        if (colony->World == nullptr || !colony->World->Habitat.On || Food.Food.Length() != n) return;
        const Habitat& h = colony->World->Habitat;
        struct Seat { float ang; int ant; };
        static thread_local std::vector<Seat> seats[2];
        for (auto& q : seats) q.clear();
        const int kinds[2] = { HabitatItem::SugarWater, HabitatItem::SugarWater2 };
        float3 mid[2];
        for (int k = 0; k < 2; k++) mid[k] = h.Grid.Center(int3(h.Item(kinds[k]).pos));
        for (int i = 0; i < n; i++)
        {
            if (Food.Food[i].role != FoodRole::Drink || bodiesPrev[i].init == 0) continue;
            for (int k = 0; k < 2; k++)
                if (Food.Food[i].partner == kinds[k])
                    seats[k].push_back({ std::atan2(bodiesPrev[i].thorax.z - mid[k].z, bodiesPrev[i].thorax.x - mid[k].x), i });
        }
        for (int k = 0; k < 2; k++)
        {
            auto& q = seats[k];
            const int m = (int)q.size();
            const float r = h.Item(kinds[k]).inner * SoilSdf::WetEdge * h.Grid.cell;
            if (m == 0 || r <= 0.0f) continue;
            std::sort(q.begin(), q.end(), [](const Seat& a, const Seat& b) { return a.ang < b.ang || (a.ang == b.ang && a.ant < b.ant); });
            // Nachbarinnen auseinanderschieben, bis jede genug Platz hat (oder alle gleich viel)
            const float full = 2.0f * math::PI_F, gap = math::min(RimWidth / r, 0.98f * full / (float)m);
            for (int round = 0; round < 40 && m > 1; round++)
            {
                float worst = 0.0f;
                for (int a = 0; a < m; a++)
                {
                    const int b = a + 1 < m ? a + 1 : 0;
                    const float miss = gap - (q[(size_t)b].ang + (b == 0 ? full : 0.0f) - q[(size_t)a].ang);
                    if (miss <= 0.0f) continue;
                    q[(size_t)a].ang -= 0.5f * miss;
                    q[(size_t)b].ang += 0.5f * miss;
                    worst = math::max(worst, miss);
                }
                if (worst < 0.01f) break;
            }
            for (const Seat& a : q)
            {
                rimSlot[a.ant] = float4(mid[k].x + math::cos(a.ang) * r, a.ang, mid[k].z + math::sin(a.ang) * r, 1.0f);
                rimUsed.push_back(a.ant);
            }
        }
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
        bodyTime = ShowTime(bodyClock, dt);
        LastDt = dt;
        // Abstandsfeld der sichtbaren Oberfläche nachführen (nur geänderte Chunks)
        if (UseSdf)
        {
            double t0 = Jobs::Profile ? Jobs::NowMs() : 0.0;
            Sdf.Update(*soil);
            Sdf.grainMap.Update(*soil);
            if (UseShapes && colony->World != nullptr) colony->World->Habitat.Shapes(Sdf.shapes);
            else Sdf.shapes.clear();
            if (UseShapes && colony->World != nullptr) Sdf.SetDecos(colony->World->Habitat.DecoBodies, colony->World->Habitat.DecoVersion);
            if (colony->World != nullptr) colony->World->Habitat.PoseInsects(Sdf, dt);
            if (Jobs::Profile) Jobs::AddTime("BodySdfUpdate", Jobs::NowMs() - t0);
        }
        // Körper des letzten Frames sichern (Jacobi-Schritt: alle lesen den alten Stand)
        std::swap(bodiesPrev, Bodies);

        BodyHashJob hj;
        hj.mask = hashMask;
        hj.bodies = bodiesPrev;
        hj.ants = colony->Ants;
        hj.start = hashStart;
        hj.items = hashItems;
        Schedule(hj, "BodyHashJob");

        AssignRim(colony);
        BodyStepJob job;
        job.rimSlot = rimSlot;
        job.m = mp;
        job.frameDt = dt;
        job.focus = float4(CollideFocus, math::max(0.0f, CollideRadius));
        job.step = bodyStep++;
        job.halfRate = (byte)(job.focus.w > 0.0f && dt < 1.0f / 70.0f ? 1 : 0); // bei wenig Bildern je s sähe man es
        job.time = bodyTime;
        job.mask = hashMask;
        job.field.grid = soil->Grid;
        job.field.cells = soil->Cells;
        job.field.sdf = UseSdf ? &Sdf : nullptr;
        job.ants = colony->Ants;
        job.gait = Gait;
        job.prev = bodiesPrev;
        job.hashStart = hashStart;
        job.hashItems = hashItems;
        job.food = Food.Food;
        job.brood = colony->BroodItems;
        job.sources = Food.Sources;
        job.habitat = colony->World != nullptr ? &colony->World->Habitat : nullptr;
        job.cropCapacity = Food.Settings != nullptr ? Food.RefVolume() : 0.6f;
        job.begThreshold = Food.Settings != nullptr && Food.Settings->enabled ? Food.Settings->begThreshold : -1.0f;
        job.bodies = Bodies;
        job.mate = (int)Taps.Mate.size() == n ? Taps.Mate.data() : nullptr;
        job.contactOnly = Settings->collideIterations > 0 ? 1 : 0; // Wegschieben macht dann die Kollision
        ScheduleParallel(job, n, 32, "BodyStepJob");

        // ---- Körper-Kollision: Kapseln gegen Kapseln, Brut und Sand/Glas, mehrere Durchläufe -------------
        int iters = Settings->collideIterations;
        if (iters <= 0) return;
        // Kleine Kolonien: mehr Durchläufe, sie trennen Haufen besser und kosten bei wenigen Tieren kaum Zeit
        const int alive = colony->ActiveAnts();
        if (Hurry) iters = 1;
        if (iters > 1 && alive > 0) iters += math::clamp(1800 / alive - 1, 0, 5);
        int nb = colony->BroodItems.Length();
        int parts = n * 3 + nb * PartHashJob::BroodBalls;
        if (!bodiesTmp.IsCreated() || bodiesTmp.Length() != n)
        {
            if (bodiesTmp.IsCreated()) bodiesTmp.Dispose();
            if (partActiveA.IsCreated()) partActiveA.Dispose();
            if (partActiveB.IsCreated()) partActiveB.Dispose();
            bodiesTmp = NativeArray<AntBody>(n);
            partActiveA = NativeArray<byte>(n);
            partActiveB = NativeArray<byte>(n);
        }
        if (!partA.IsCreated() || partA.Length() != n * 3)
        {
            if (partA.IsCreated()) partA.Dispose();
            if (partB.IsCreated()) partB.Dispose();
            if (partBig.IsCreated()) partBig.Dispose();
            partA = NativeArray<float4>(n * 3);
            partB = NativeArray<float4>(n * 3);
            partBig = NativeArray<int>(n * 3 + 1);
            if (partCand.IsCreated()) partCand.Dispose();
            if (partCandCount.IsCreated()) partCandCount.Dispose();
            partCand = NativeArray<int>(n * 3 * BodyCollideJob::CandMax);
            partCandCount = NativeArray<int>(n * 3);
            if (partCandAt.IsCreated()) partCandAt.Dispose();
            partCandAt = NativeArray<float4>(n * 3);
        }
        if (!broodSphere.IsCreated() || broodSphere.Length() != math::max(nb * PartHashJob::BroodBalls, 1))
        {
            if (broodSphere.IsCreated()) broodSphere.Dispose();
            broodSphere = NativeArray<float4>(math::max(nb * PartHashJob::BroodBalls, 1));
            for (int q = 0; q < partCandAt.Length(); q++) partCandAt[q] = float4::zero(); // gemerkte Nachbarn zeigen auf alte Brut-Nummern
        }
        if (!partItems.IsCreated() || partItems.Length() < parts)
        {
            if (partItems.IsCreated()) partItems.Dispose();
            if (partStart.IsCreated()) partStart.Dispose();
            int size = 1;
            while (size < parts * 2) size <<= 1;
            partMask = size - 1;
            partStart = NativeArray<int>(size + 2);
            partItems = NativeArray<int>(math::max(parts, 1));
            if (partCellMoved.IsCreated()) partCellMoved.Dispose();
            partCellMoved = NativeArray<int>(size);
            for (int q = 0; q < partCandAt.Length(); q++) partCandAt[q] = float4::zero(); // neue Tabelle: alle neu suchen
            if (partSorted.IsCreated()) partSorted.Dispose();
            partSorted = NativeArray<float4>(math::max(parts, 1));
        }
        float soft = math::saturate(Settings->collideSoft);
        const int near = !Hurry && iters > 1 && CollideRadius > 0.0f && NearRadius > 0.0f ? math::max(0, NearIterations - iters) : 0;
        nearAnts.clear();
        if (near > 0)
        {
            const float reach = math::min(NearRadius, CollideRadius);
            for (int i = 0; i < n; i++)
                if (colony->Ants[i].state != AntState::Unborn && Bodies[i].init != 0 && math::distancesq(Bodies[i].thorax, CollideFocus) <= reach * reach) nearAnts.push_back(i);
        }
        for (int it = 0; it < iters + near; it++)
        {
            // Zusätzliche Durchläufe fassen nur die nahen Tiere an: Beide Puffer müssen dafür bei allen anderen schon gleich sein
            const bool extra = it >= iters;
            if (extra && nearAnts.empty()) break;
            if (it == iters) bodiesTmp.CopyFrom(Bodies);
            PartHashJob ph;
            ph.mask = partMask;
            ph.grid = soil->Grid;
            ph.larvaSeconds = colony->Settings != nullptr ? colony->Settings->larvaSeconds : 60.0f;
            ph.bodies = Bodies;
            ph.ants = colony->Ants;
            ph.brood = colony->BroodItems;
            ph.broodSphere = broodSphere;
            ph.broodShape = &BroodShape;
            ph.broodShapeKey = &BroodShapeKey;
            ph.partA = partA;
            ph.partB = partB;
            ph.start = partStart;
            ph.items = partItems;
            ph.big = partBig;
            ph.sortedMid = partSorted;
            ph.order = &broodOrder;
            ph.partsOnly = it > 0 ? 1 : 0;
            ph.only = it > iters ? &nearAnts : nullptr; // nur sie haben sich seit dem letzten Durchlauf bewegt
            ph.candAt = partCandAt;
            ph.cellMoved = partCellMoved;
            Schedule(ph, "PartHashJob");

            BodyCollideJob cj;
            cj.mask = partMask;
            cj.last = it == iters - 1 || it == iters + near - 1 ? 1 : 0;
            cj.soft = soft;
            cj.field = job.field;
            cj.ants = colony->Ants;
            cj.food = Food.Food;
            cj.src = Bodies;
            cj.broodSphere = broodSphere;
            cj.partA = partA;
            cj.partB = partB;
            cj.start = partStart;
            cj.items = partItems;
            cj.big = partBig;
            cj.sortedMid = partSorted;
            cj.collect = it == 0 ? 1 : 0;
            cj.cand = partCand;
            cj.candCount = partCandCount;
            cj.candAt = partCandAt;
            cj.cellMoved = partCellMoved;
            cj.focus = float4(CollideFocus, extra ? 0.0f : math::max(0.0f, CollideRadius));
            cj.unseen = (int)Unseen.size() == n ? Unseen.data() : nullptr;
            cj.mate = job.mate;
            cj.dst = bodiesTmp;
            if (it > 0) cj.activeIn = it % 2 == 1 ? partActiveA : partActiveB;
            cj.activeOut = it % 2 == 0 ? partActiveA : partActiveB;
            if (extra)
            {
                // eigene kleine Portionen: ScheduleParallel rechnet unter 256 Einträgen auf einem Kern
                const double t0 = Jobs::Profile ? Jobs::NowMs() : 0.0;
                const std::vector<int>& list = nearAnts;
                Jobs::ParallelFor((int)list.size(), 16, [&cj, &list](int begin, int end) {
                    BodyCollideJob j = cj;
                    for (int k = begin; k < end; k++) j.Execute(list[(size_t)k]);
                });
                if (Jobs::Profile) Jobs::AddTime("BodyCollideJob (nah)", Jobs::NowMs() - t0);
            }
            else ScheduleParallel(cj, n, 32, it == 0 ? "BodyCollideJob (suchen)" : "BodyCollideJob");
            std::swap(Bodies, bodiesTmp);
        }

        BodySettleJob sj;
        sj.dt = dt;
        sj.focus = float4(CollideFocus, math::max(0.0f, CollideRadius));
        sj.field = job.field;
        sj.ants = colony->Ants;
        sj.gait = Gait;
        sj.prev = bodiesPrev;
        sj.bodies = Bodies;
        sj.unseen = (int)Unseen.size() == n ? Unseen.data() : nullptr;
        ScheduleParallel(sj, n, 64, "BodySettleJob");

        BodyLifeJob life;
        life.dt = dt;
        life.focus = sj.focus;
        life.time = bodyTime;
        life.ants = colony->Ants;
        life.tasks = colony->TaskState;
        life.bodies = Bodies;
        ScheduleParallel(life, n, 64, "BodyLifeJob");
    }

    void AntMotion::Dispose()
    {
        if (Gait.IsCreated()) Gait.Dispose();
        if (Speed.IsCreated()) Speed.Dispose();
        if (rimSlot.IsCreated()) rimSlot.Dispose();
        rimUsed.clear();
        if (Nearby.IsCreated()) { Nearby.Dispose(); NearbyTouched.Dispose(); }
        DisposeTraffic();
        if (Bodies.IsCreated()) Bodies.Dispose();
        if (bodiesPrev.IsCreated()) bodiesPrev.Dispose();
        if (hashStart.IsCreated()) hashStart.Dispose();
        if (hashItems.IsCreated()) hashItems.Dispose();
        if (bodiesTmp.IsCreated()) bodiesTmp.Dispose();
        if (partActiveA.IsCreated()) partActiveA.Dispose();
        if (partActiveB.IsCreated()) partActiveB.Dispose();
        if (broodSphere.IsCreated()) broodSphere.Dispose();
        if (partA.IsCreated()) partA.Dispose();
        if (partB.IsCreated()) partB.Dispose();
        if (partBig.IsCreated()) partBig.Dispose();
        if (partCand.IsCreated()) partCand.Dispose();
        if (partCandCount.IsCreated()) partCandCount.Dispose();
        if (partCandAt.IsCreated()) partCandAt.Dispose();
        if (partCellMoved.IsCreated()) partCellMoved.Dispose();
        if (partStart.IsCreated()) partStart.Dispose();
        if (partItems.IsCreated()) partItems.Dispose();
        if (partSorted.IsCreated()) partSorted.Dispose();
        Sdf.Dispose();
        Food.Dispose();
        bodyTime = 0.0f; bodyClock = 0.0;
    }

    void AntMotion::RefreshParams() { if (Settings) mp = MotionParams::From(Settings); Food.RefreshParams(); }
}
