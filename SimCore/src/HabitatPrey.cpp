// Lebende Futterinsekten und die Plätze der Blattläuse (Teil von Habitat).
//
// Futterinsekten: flugunfähige Fruchtfliegen (Standard), Mehlwurm und kleine Grille (Halter-Knopf). Sie laufen in
// kurzen Strecken, ruhen und putzen sich, nachts sitzen sie meist. Kommt eine Ameise nah, laufen oder springen sie weg.
// Eine Sammlerin versucht zuzupacken (Grab), hält fest (Hold, jeden Tick) und mit genug Ameisen-Sekunden ist das Tier
// tot. Eine Fliege trägt sie ganz heim, Größeres wird an Ort und Stelle zerlegt. Danach kommt ein neues Tier nach.
// Tempo und Sprungweite sind an Drosophila und Grillen angelehnt; Fang- und Fluchtchancen sind Annahmen.
#include "antsim/GroundCover.h"
#include "antsim/Habitat.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    namespace
    {
        struct PreyLook // je PreyKind
        {
            float mg;        // Trockenmasse
            float speed;     // Zellen/s = mm/s
            float life;      // Ameisen-Sekunden bis tot
            float need;      // so viele Ameisen halten es sicher
            float slip;      // Chance je s, sich loszureißen (eine allein)
            float grab;      // Chance je Fangversuch
            float startle;   // Chance je Blick (0,2 s), vor einer nahen Ameise zu springen
            float hop, rise; // Sprung: Zellen/s nach vorn und nach oben
            float half;      // halbe Länge (Zellen)
        };
        const PreyLook Looks[3] = {
            { 0.28f, 8.0f, 8.0f, 2.0f, 0.05f, 0.35f, 0.05f, 95.0f, 80.0f, 1.2f },
            { 8.0f, 2.2f, 90.0f, 4.0f, 0.06f, 0.9f, 0.0f, 0.0f, 0.0f, 6.0f },
            { 15.0f, 11.0f, 110.0f, 6.0f, 0.08f, 0.35f, 0.12f, 130.0f, 150.0f, 4.0f } };
        const PreyLook& LookOf(const Prey& p) { return Looks[math::clamp(p.kind, 0, 2)]; }
        /// 1 = frisch, 0 = fast tot: Bisse und Ameisensäure machen Beute Stück für Stück langsamer und schwächer (Annahme)
        float Vigor(const Prey& p) { return math::saturate(p.life / LookOf(p).life); }
        constexpr float Gravity = 981.0f; // Zellen/s²
        float Wrap(float a)
        {
            while (a > math::PI_F) a -= 2.0f * math::PI_F;
            while (a < -math::PI_F) a += 2.0f * math::PI_F;
            return a;
        }
        float3 Dir(float yaw) { return float3(math::sin(yaw), 0.0f, math::cos(yaw)); }
        int Near(float v) { return (int)math::floor(v + 0.5f); }
    }

    float Habitat::PreyVigor(const Prey& p) { return Vigor(p); }

    // ---- Boden für die Insekten --------------------------------------------------------------------------------------

    /// Höhe der Bodenoberfläche, zwischen den Säulen gemittelt.
    float Habitat::PreyGround(float x, float z) const
    {
        const NativeArray<int>& hm = soilRef->HeightMap.IsCreated() ? soilRef->HeightMap : soilRef->InitialHeight;
        int x0 = (int)math::floor(x), z0 = (int)math::floor(z);
        float fx = x - (float)x0, fz = z - (float)z0, sum = 0.0f, w = 0.0f;
        for (int k = 0; k < 4; k++)
        {
            int cx = x0 + (k & 1), cz = z0 + (k >> 1);
            if (!Grid.ColumnFree(cx, cz)) continue;
            float g = ((k & 1) ? fx : 1.0f - fx) * ((k >> 1) ? fz : 1.0f - fz) + 1e-4f;
            sum += g * (float)hm[cx + Grid.size.x * cz]; w += g;
        }
        return w > 0.0f ? sum / w : 0.0f;
    }

    /// Darf ein Insekt, das auf Höhe fromY steht, hierhin treten? Nicht ans Glas, nicht ins Wasser, nicht in den Nesteingang.
    bool Habitat::PreyMay(float x, float z, float fromY) const
    {
        int cx = Near(x), cz = Near(z);
        for (int dz = -2; dz <= 2; dz += 2) for (int dx = -2; dx <= 2; dx += 2) if (!Grid.ColumnFree(cx + dx, cz + dz)) return false;
        int col = cx + Grid.size.x * cz;
        if (Grid.InGap(cx) || (Liquid.Length() > col && Liquid[col] != 0)) return false;
        const HabitatItem& stem = Item(HabitatItem::Plant);
        if (stem.kind != HabitatItem::None && math::length(float2(x - stem.pos.x, z - stem.pos.z)) < 4.0f) return false;
        const NativeArray<int>& hm = soilRef->HeightMap.IsCreated() ? soilRef->HeightMap : soilRef->InitialHeight;
        float h = (float)hm[col];
        if (h < (float)soilRef->InitialHeight[col] - 3.0f || h > (float)Grid.size.y - 6.0f) return false;
        return fromY < 0.0f || math::abs(h - fromY) <= 6.0f;
    }

    /// Liegt hier Kies (nur Bild)? Seine Körner sind so groß wie eine Fliege, sie verschwände dazwischen.
    bool Habitat::PreyGravel(float x, float z) const
    {
        if (!Settings->decoOn || Settings->biotope || (Grid.Connected() && x >= (float)Grid.gapLo)) return false;
        const float2 f = Grid.FracXZ(x, z);
        return GroundCover::GravelAt(f.x, f.y) > 0.35f;
    }

    /// Höchste Stufe (Zellen) im Umkreis r: so tief steckte das Tier in einem Stein, wenn es sich dreht.
    float Habitat::PreyWall(float x, float z, float r) const
    {
        const float here = PreyGround(x, z);
        float top = 0.0f;
        for (int k = 0; k < 8; k++)
        {
            const float3 d = Dir(0.25f * math::PI_F * (float)k);
            top = math::max(top, PreyGround(x + d.x * r, z + d.z * r) - here);
        }
        return top;
    }

    /// Guter Platz zum Hinsetzen oder Landen: kein Kies, kein Stein im Umkreis des Körpers.
    bool Habitat::PreyClear(float x, float z, float half) const
    {
        return PreyMay(x, z, -1.0f) && !PreyGravel(x, z) && PreyWall(x, z, math::min(half, 4.0f) + 0.7f) < 2.2f;
    }

    /// Ist der Schritt frei? Fliegen halten ringsum Abstand von steilen Kanten, große Tiere (Mehlwurm, Grille) schauen in
    /// voller Breite nach vorn; alle meiden Kies und weichen einander aus. Heraus darf jedes immer.
    bool Habitat::PreyPath(int i, float3 d, float step) const
    {
        const Prey& p = PreyItems[i];
        const PreyLook& k = LookOf(p);
        const float x = p.pos.x + d.x * step, z = p.pos.z + d.z * step;
        if (!PreyMay(x, z, p.pos.y) || !PreyMay(x + d.x * k.half, z + d.z * k.half, p.pos.y)) return false;
        if (PreyGravel(x + d.x * k.half, z + d.z * k.half) && !PreyGravel(p.pos.x, p.pos.z)) return false;
        if (k.half <= 2.0f)
        {
            const float wall = PreyWall(x, z, k.half + 0.7f);
            if (wall > 1.6f && wall > PreyWall(p.pos.x, p.pos.z, k.half + 0.7f)) return false;
        }
        else
        {
            // Steile Kante vor dem Kopf (Stein, Rinde): nicht hinein, sondern daran entlang
            const float here = PreyGround(p.pos.x + d.x * (k.half - 1.0f), p.pos.z + d.z * (k.half - 1.0f));
            for (float s : { -1.2f, 0.0f, 1.2f })
                if (PreyGround(x + d.x * (k.half + 0.6f) + d.z * s, z + d.z * (k.half + 0.6f) - d.x * s) > here + 2.2f) return false;
        }
        for (int j = 0; j < PreyItems.Length(); j++)
        {
            const Prey& q = PreyItems[j];
            if (j == i || q.mg <= 0.0f || q.state == PreyState::Air) continue;
            // Abstand des Kopfes zur Längsachse des anderen; weggehen ist immer erlaubt
            const float3 a = Dir(q.yaw);
            auto gap = [&](float hx, float hz)
            {
                float rx = hx - q.pos.x, rz = hz - q.pos.z, half = LookOf(q).half * 0.8f;
                float along = math::clamp(rx * a.x + rz * a.z, -half, half);
                return math::length(float2(rx - a.x * along, rz - a.z * along));
            };
            const float now = gap(p.pos.x + d.x * k.half, p.pos.z + d.z * k.half), then = gap(x + d.x * k.half, z + d.z * k.half);
            if (then < 1.6f && then < now) return false;
        }
        return true;
    }

    // ---- Kommen und Gehen --------------------------------------------------------------------------------------------

    void Habitat::NewPrey(Prey& p, int kind, bool drop, bool atPlate)
    {
        p = Prey();
        p.kind = kind;
        const PreyLook& look = LookOf(p);
        p.mg = p.full = look.mg; p.life = look.life;
        const HabitatItem& plate = Item(HabitatItem::Protein);
        float x = plate.pos.x, z = plate.pos.z;
        for (int k = 0; k < 60; k++)
        {
            float tx, tz;
            if (atPlate) { float a = rng.NextFloat(0.0f, 2.0f * math::PI_F), r = (3.0f + 0.25f * (float)k) * math::sqrt(rng.NextFloat()); tx = plate.pos.x + r * math::cos(a); tz = plate.pos.z + r * math::sin(a); }
            else
            {
                float w = (float)(Grid.Connected() ? Grid.gapLo : Grid.size.x); // immer ins erste Terrarium
                tx = rng.NextFloat(3.0f, w - 4.0f); tz = rng.NextFloat(3.0f, (float)Grid.size.z - 4.0f);
            }
            if (k < 50 ? !PreyClear(tx, tz, look.half) : !PreyMay(tx, tz, -1.0f)) continue;
            bool taken = false; // nicht auf ein anderes Tier fallen lassen
            for (int j = 0; j < PreyItems.Length() && k < 40; j++)
            {
                const Prey& q = PreyItems[j];
                if (&q != &p && q.mg > 0.0f && math::length(float2(tx - q.pos.x, tz - q.pos.z)) < 0.8f * (look.half + LookOf(q).half) + 1.0f) taken = true;
            }
            if (taken) continue;
            x = tx; z = tz;
            break;
        }
        float ground = PreyGround(x, z);
        p.yaw = p.goalYaw = rng.NextFloat(-math::PI_F, math::PI_F);
        p.pos = float3(x, ground, z);
        if (drop)
        {
            // Der Halter gibt sie von oben hinein; Fliegen flattern dabei und fallen langsamer
            p.pos.y = math::min((float)Grid.size.y - 2.0f, ground + 70.0f);
            p.vel = float3(0.0f, -20.0f, 0.0f);
            p.state = PreyState::Air;
        }
        else { p.state = PreyState::Walk; p.timer = rng.NextFloat(0.5f, 4.0f); }
        p.cell = int3(Near(p.pos.x), (int)p.pos.y, Near(p.pos.z));
        for (int i = 0; i < PreyItems.Length(); i++) if (&PreyItems[i] == &p) Insects[i].init = 0;
    }

    void Habitat::KillPrey(Prey& p)
    {
        p.state = PreyState::Dead;
        p.ageDays = 0.0f; p.life = 0.0f; p.vel = float3::zero();
        p.holders = p.grip = 0;
    }

    bool Habitat::Hop(Prey& p, float yaw)
    {
        const PreyLook& look = LookOf(p);
        if (look.hop <= 0.0f || rng.NextFloat() > Vigor(p)) return false; // müde Beine springen seltener
        float far = look.hop * 2.0f * look.rise / Gravity;
        for (int k = 0; k < 6; k++)
        {
            float a = yaw + rng.NextFloat(-0.5f, 0.5f) * (1.0f + (float)k), s = 0.6f + 0.6f * rng.NextFloat();
            float3 d = Dir(a);
            if (!PreyClear(p.pos.x + d.x * far * s, p.pos.z + d.z * far * s, look.half)) continue;
            p.vel = float3(d.x * look.hop * s, look.rise, d.z * look.hop * s);
            p.yaw = p.goalYaw = Wrap(a);
            p.state = PreyState::Air;
            return true;
        }
        return false;
    }

    // ---- Laufen (jeder Tick) -----------------------------------------------------------------------------------------

    void Habitat::MovePrey(SimWorld& w, float dt)
    {
        constexpr int Look = 4; // alle 0,2 s: Ist eine Ameise nah?
        const bool look = w.Tick % Look == 0;
        float nearest[MaxPrey]; float2 from[MaxPrey];
        if (look)
        {
            int idx[MaxPrey], n = 0;
            for (int i = 0; i < PreyItems.Length(); i++)
            {
                nearest[i] = 1e9f; from[i] = float2(0.0f, 0.0f);
                byte st = PreyItems[i].state;
                if (PreyItems[i].mg > 0.0f && (st == PreyState::Walk || st == PreyState::Rest || st == PreyState::Groom)) idx[n++] = i;
            }
            const NativeArray<Ant>& ants = w.Ants.Ants;
            for (int a = 0; n > 0 && a < ants.Length(); a++)
            {
                const Ant& q = ants[a];
                if (q.state == AntState::Unborn) continue;
                for (int k = 0; k < n; k++)
                {
                    const Prey& p = PreyItems[idx[k]];
                    int dx = q.cell.x - p.cell.x, dz = q.cell.z - p.cell.z, dy = q.cell.y - p.cell.y;
                    if (dx > 6 || dx < -6 || dz > 6 || dz < -6 || dy > 4 || dy < -4) continue;
                    float d = math::max(0.0f, math::length(float2((float)dx, (float)dz)) - LookOf(p).half);
                    if (d < nearest[idx[k]]) { nearest[idx[k]] = d; from[idx[k]] = float2((float)dx, (float)dz); }
                }
            }
        }
        const float day = LampOn();
        const HabitatItem& plate = Item(HabitatItem::Protein);
        float sum = 0.0f;
        for (int i = 0; i < PreyItems.Length(); i++)
        {
            Prey& p = PreyItems[i];
            if (p.mg <= 0.0f) continue;
            sum += p.mg;
            const PreyLook& k = LookOf(p);
            p.holders = p.grip; p.grip = 0;
            float ground = PreyGround(p.pos.x, p.pos.z);
            if (p.state == PreyState::Dead)
            {
                p.pos.y = math::lerp(p.pos.y, ground, math::min(1.0f, 8.0f * dt));
                p.cell = int3(Near(p.pos.x), (int)math::round(ground), Near(p.pos.z));
                continue;
            }
            // Kalte Insekten sind träge, unter 8 °C sitzen sie still
            const float warm = math::clamp((GroundTemperature(p.cell) - 8.0f) / 16.0f, 0.0f, 1.3f);
            if (p.state == PreyState::Held)
            {
                p.loose = p.holders > 0 ? 0.0f : p.loose + dt;
                // Große Beute stirbt erst, wenn mehrere sie an Beinen und Fühlern strecken; eine allein richtet wenig aus
                const float pull = p.kind == PreyKind::FruitFly ? 1.0f : math::min(1.0f, (float)p.holders / math::max(1.0f, Settings->preyTeam));
                float harm = (float)p.holders * pull * pull;
                if (p.kind == PreyKind::Cricket)
                {
                    harm /= math::max(0.1f, Settings->preyTough);
                    if (Settings->preyFight > 0.0f) harm = math::min(harm, LookOf(p).life / (60.0f * Settings->preyFight)); // auch viele brauchen Minuten: so lange sieht man sie kämpfen
                }
                p.life -= harm * dt;
                bool free = p.loose > 0.4f;
                if (p.holders > 0 && rng.NextFloat() < dt * k.slip * Vigor(p) * warm * math::max(0.0f, 1.0f - (float)(p.holders - 1) / k.need)) { free = true; Stats[HabitatStat::PreyEscapes]++; }
                if (p.life <= 0.0f) { KillPrey(p); Stats[HabitatStat::PreyKills]++; }
                else if (free)
                {
                    p.loose = 0.0f; p.away = 3.0f;
                    if (!Hop(p, p.yaw)) { p.state = PreyState::Walk; p.timer = 3.0f; }
                }
                p.pos.y = math::lerp(p.pos.y, ground, math::min(1.0f, 8.0f * dt));
            }
            else if (p.state == PreyState::Air)
            {
                float fall = p.kind == PreyKind::FruitFly && p.pos.y > ground + 12.0f ? -90.0f : -400.0f; // Flattern bremst
                p.vel.y = math::max(p.vel.y - Gravity * dt, fall);
                float3 to = p.pos + p.vel * dt;
                // An einem Stein, der höher ist als der Flug, prallt es ab und fällt davor hinunter
                if (PreyMay(to.x, to.z, -1.0f) && PreyGround(to.x + 0.02f * p.vel.x, to.z + 0.02f * p.vel.z) < math::max(ground, p.pos.y) + 1.5f) { p.pos.x = to.x; p.pos.z = to.z; }
                else p.vel.x = p.vel.z = 0.0f;
                p.pos.y = to.y;
                ground = PreyGround(p.pos.x, p.pos.z);
                if (p.vel.y <= 0.0f && p.pos.y <= ground)
                {
                    p.pos.y = ground; p.vel = float3::zero();
                    p.state = p.away > 0.0f ? PreyState::Walk : PreyState::Rest;
                    p.timer = rng.NextFloat(0.4f, 2.0f);
                }
            }
            else
            {
                p.timer -= dt; p.away = math::max(0.0f, p.away - dt);
                if (look && nearest[i] < 5.0f)
                {
                    float away = math::atan2(-from[i].x, -from[i].y);
                    if (nearest[i] < 2.5f && rng.NextFloat() < k.startle * Vigor(p) * warm && Hop(p, away)) { p.away = 1.5f; continue; }
                    if (rng.NextFloat() < 0.25f)
                    {
                        p.goalYaw = Wrap(away + rng.NextFloat(-0.6f, 0.6f));
                        if (p.state != PreyState::Walk) { p.state = PreyState::Walk; p.timer = 1.0f; }
                        p.away = 1.0f;
                    }
                }
                if (p.timer <= 0.0f)
                {
                    // Abwechselnd laufen, sitzen und putzen; nachts sitzen sie lange
                    float slow = (1.0f + 7.0f * (1.0f - day)) / math::max(0.1f, warm);
                    if (p.state == PreyState::Walk && p.kind != PreyKind::Mealworm)
                    {
                        bool groom = p.kind == PreyKind::FruitFly && rng.NextFloat() < 0.4f;
                        p.state = groom ? PreyState::Groom : PreyState::Rest;
                        p.timer = groom ? rng.NextFloat(2.0f, 8.0f) : slow * rng.NextFloat(0.8f, 6.0f);
                    }
                    else
                    {
                        p.state = p.kind == PreyKind::Mealworm && rng.NextFloat() < 0.25f ? PreyState::Rest : PreyState::Walk;
                        p.timer = rng.NextFloat(1.2f, 6.0f);
                        // Zuckerwasser und Futterplatz locken Fliegen an, sonst laufen sie irgendwohin
                        float2 to(0.0f, 0.0f);
                        if (p.kind != PreyKind::Mealworm && rng.NextFloat() < 0.15f)
                        {
                            const HabitatItem& it = rng.NextFloat() < 0.6f ? Item(HabitatItem::SugarWater) : plate;
                            to = float2(it.pos.x - p.pos.x, it.pos.z - p.pos.z);
                            if (math::length(to) < 14.0f) to = float2(0.0f, 0.0f);
                        }
                        p.goalYaw = to.x != 0.0f || to.y != 0.0f ? math::atan2(to.x, to.y) : Wrap(p.yaw + rng.NextFloat(-1.8f, 1.8f));
                    }
                }
                if (p.state == PreyState::Walk && warm > 0.0f)
                {
                    if (rng.NextFloat() < 1.2f * dt) p.goalYaw = Wrap(p.goalYaw + rng.NextFloat(-0.9f, 0.9f));
                    float turn = (p.kind == PreyKind::Mealworm ? 0.5f : 6.0f) * dt; // Mehlwurm: Bogen von gut 4 mm, enger kann er nicht
                    p.yaw = Wrap(p.yaw + math::clamp(Wrap(p.goalYaw - p.yaw), -turn, turn));
                    float3 d = Dir(p.yaw);
                    float step = k.speed * (0.25f + 0.75f * Vigor(p)) * warm * (p.away > 0.0f ? 1.8f : 1.0f) * dt;
                    // Kopf voraus prüfen, damit Vorderkörper und Beine nicht im Hindernis stecken
                    if (PreyPath(i, d, step))
                    {
                        float next = PreyGround(p.pos.x + d.x * step, p.pos.z + d.z * step);
                        float steep = math::abs(next - ground) / math::max(1e-4f, step);
                        step /= math::sqrt(1.0f + steep * steep); // bergauf zählt der Weg auf der Fläche
                        p.pos.x += d.x * step; p.pos.z += d.z * step;
                        ground = PreyGround(p.pos.x, p.pos.z);
                    }
                    else p.goalYaw = Wrap(p.yaw + (((i + (int)(w.Tick / 200)) & 1) ? 1.4f : -1.4f) + rng.NextFloat(-0.4f, 0.4f));
                }
                p.pos.y = math::lerp(p.pos.y, ground, math::min(1.0f, 12.0f * dt));
            }
            p.cell = int3(Near(p.pos.x), (int)math::round(p.state == PreyState::Air ? p.pos.y : ground), Near(p.pos.z));
        }
        Item(HabitatItem::Protein).amount = sum;
    }

    // ---- Fangen ------------------------------------------------------------------------------------------------------

    bool Habitat::Grab(int i, Random& r)
    {
        if (i < 0 || i >= PreyItems.Length() || PreyItems[i].mg <= 0.0f) return false;
        Prey& p = PreyItems[i];
        if (p.state == PreyState::Dead) return true;
        if (p.state == PreyState::Air) return false;
        const PreyLook& k = LookOf(p);
        if (p.kind == PreyKind::Cricket && p.state == PreyState::Held && p.holders >= 10) return false; // an Beinen und Fühlern ist kein Platz mehr, sonst stecken sie im Leib der Grille (Annahme)
        // Schon gepackt: leicht dazuzukommen. Satte Kolonie: meist beißen sie nur kurz zu und lassen das Tier laufen.
        float chance = p.state == PreyState::Held ? 0.9f : math::lerp(0.9f, k.grab, Vigor(p)) * (PreyWanted < 0.05f && p.kind == PreyKind::FruitFly ? 0.15f : 1.0f);
        if (p.state != PreyState::Held) Stats[HabitatStat::PreyTries]++;
        if (r.NextFloat() >= chance)
        {
            if (p.state != PreyState::Held) { p.away = 2.0f; if (p.state != PreyState::Walk) { p.state = PreyState::Walk; p.timer = 1.5f; } }
            return false;
        }
        p.state = PreyState::Held; p.loose = 0.0f; p.grip++;
        return true;
    }

    int Habitat::Hold(int i)
    {
        if (i < 0 || i >= PreyItems.Length() || PreyItems[i].mg <= 0.0f) return 0;
        Prey& p = PreyItems[i];
        if (p.state == PreyState::Dead) return 2;
        if (p.state != PreyState::Held) return 0;
        p.grip++;
        return 1;
    }

    // ---- Bild --------------------------------------------------------------------------------------------------------

    void Habitat::PoseInsects(const SoilSdf& sdf, float dt)
    {
        if (!On) return;
        InsectTime = AntMotion::ShowTime(insectClock, dt);
        PoseBeetle(dt);
        const float c = Grid.cell;
        for (int i = 0; i < PreyItems.Length(); i++)
        {
            const Prey& p = PreyItems[i];
            InsectBody& b = Insects[i];
            if (p.mg <= 0.0f) { b.init = 0; continue; }
            float3 to = Grid.origin + float3(p.pos.x + 0.5f, p.pos.y + 1.0f, p.pos.z + 0.5f) * c; // pos.y = oberste volle Zelle, gestanden wird darauf
            float3 up(0, 1, 0);
            if (p.state != PreyState::Air && sdf.IsCreated())
            {
                // Sim-Höhe ist die der Zellen; das Bild steht auf der sichtbaren Oberfläche
                auto Snap = [&](float3 q, float3& nrm)
                {
                    nrm = float3(0, 1, 0);
                    for (int k = 0; k < 8; k++)
                    {
                        float d = sdf.Distance(q, nrm);
                        if (math::abs(d) > 1.5f * c) q.y -= (d > 0.0f ? 0.7f : -0.7f) * c; // außerhalb des Bandes ist das Feld flach: senkrecht heran
                        else q -= nrm * d;
                    }
                    return q;
                };
                float3 n0, n1, n2;
                const float3 q = Snap(to, n0);
                if (math::length(q - to) < 3.0f * c) { to = q; up = math::normalizesafe(n0 + float3(0.0f, 0.15f, 0.0f), up); }
                if (p.kind != PreyKind::Mealworm)
                {
                    // Vorder- und Hinterfüße stehen auch auf: Körper entlang der Verbindung, nicht nach einem einzigen Punkt
                    const float3 reach = Dir(p.yaw) * (LookOf(p).half * 0.75f * c);
                    const float3 front = Snap(to + reach, n1), back = Snap(to - reach, n2);
                    if (math::length(front - to - reach) < 3.0f * c && math::length(back - to + reach) < 3.0f * c)
                    {
                        const float3 axis = math::normalizesafe(front - back, Dir(p.yaw)), mid = (front + back) * 0.5f;
                        const float3 side = n0 + n1 + n2 + float3(0.0f, 0.3f, 0.0f);
                        up = math::normalizesafe(side - axis * math::dot(side, axis), up);
                        to = mid + up * math::max(0.0f, math::dot(to - mid, up)); // über einer Kuppe hebt die Mitte den Körper an
                    }
                }
            }
            float3 fwd = Dir(p.yaw);
            bool jump = b.init == 0 || math::length(to - b.feet) > 3.0f;
            float f = jump ? 1.0f : 1.0f - math::exp(-dt / 0.05f), ft = jump ? 1.0f : 1.0f - math::exp(-dt / 0.09f);
            float3 old = b.feet;
            b.feet = jump ? to : math::lerp(b.feet, to, f);
            b.up = jump ? up : math::normalizesafe(math::lerp(b.up, up, ft), up);
            float3 dir = jump ? fwd : math::lerp(b.fwd, fwd, ft);
            b.fwd = math::normalizesafe(dir - b.up * math::dot(dir, b.up), math::normalizesafe(math::cross(b.up, float3(1, 0, 0)), float3(0, 0, 1)));
            float way = jump ? 0.0f : math::length(b.feet - old);
            if (p.state == PreyState::Walk) b.walked += way;
            b.speed = dt > 1e-5f ? math::lerp(b.speed, way / dt, ft) : b.speed;
            if (p.kind == PreyKind::Mealworm)
            {
                // Solange er fällt (das Bild hinkt der Sim etwas nach): gestreckt, sonst liegt er danach als Knäuel da
                const bool rigid = jump || p.state == PreyState::Air || math::length(to - b.feet) > 1.5f * c;
                const float link = 2.0f * LookOf(p).half * c * 0.92f / (float)(InsectBody::Spine - 1);
                for (int k = 0; k < InsectBody::Spine; k++)
                {
                    float3 q;
                    if (k == 0) q = b.feet + b.fwd * (LookOf(p).half * 0.92f * c);
                    else if (rigid) q = b.spine[k - 1] - b.fwd * link;
                    else
                    {
                        // Jeder Ring folgt dem vor ihm, der Abstand entlang des Bodens bleibt gleich
                        float3 back = b.spine[k] - b.spine[k - 1];
                        back -= b.up * (math::dot(back, b.up) * 0.5f);
                        if (math::length(back) < 0.3f * link) back = -b.fwd;
                        back = math::normalizesafe(back, -b.fwd);
                        // Der Panzer lässt sich nur begrenzt biegen: höchstens gut 30° von Glied zu Glied
                        const float3 prev = k == 1 ? -b.fwd : math::normalizesafe(b.spine[k - 1] - b.spine[k - 2], -b.fwd);
                        const float bend = math::dot(back, prev);
                        if (bend < 0.85f) back = math::normalizesafe(prev * 0.85f + math::normalizesafe(back - prev * bend, b.up) * 0.527f, prev);
                        q = b.spine[k - 1] + back * link;
                    }
                    float3 nrm(0, 1, 0);
                    if (!(rigid && !jump) && sdf.IsCreated())
                        for (int e = 0; e < 3; e++)
                        {
                            float d = sdf.Distance(q, nrm);
                            if (math::abs(d) > 1.5f * c) q.y -= (d > 0.0f ? 0.7f : -0.7f) * c; else q -= nrm * math::clamp(d, -c, c);
                        }
                    b.spine[k] = q;
                }
            }
            b.dead = p.state == PreyState::Dead ? (jump ? 1.0f : math::min(1.0f, b.dead + 2.0f * dt)) : 0.0f;
            b.init = 1;
        }
    }

    // ---- Blattläuse: Plätze am Stängel -------------------------------------------------------------------------------

    namespace
    {
        constexpr float SeatR = 1.9f;            // Körpermitte vor der Achse (Zellen; Stängel 1,5)
        constexpr float SeatLo = 3.5f, SeatHi = 21.0f; // darüber wird der Stängel dünner
    }

    /// Zelle und Richtung aus dem Sitzplatz.
    void Habitat::SeatAphid(Aphid& a) const
    {
        static const int ox[8] = { 2, 1, 0, -1, -2, -1, 0, 1 }, oz[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };
        const HabitatItem& it = Item(HabitatItem::Plant);
        a.ang = Wrap(a.ang);
        a.h = math::clamp(a.h, SeatLo, math::min(SeatHi, 2.0f * it.half.y - 2.0f));
        int k = Near(a.ang / (0.25f * math::PI_F)) & 7;
        a.cell = int3((int)it.pos.x + ox[k], (int)(it.pos.y + a.h), (int)it.pos.z + oz[k]);
        a.normal = AphidDir(a);
    }

    void Habitat::SpreadAphids(float dt)
    {
        for (int i = 0; i < Aphids.Length(); i++)
        {
            Aphid& a = Aphids[i];
            if (a.alive == 0) continue;
            a.va = a.vh = 0.0f;
            // Ab und zu zieht eine den Rüssel heraus und sucht sich einen neuen Platz (etwa alle 15 min, Annahme)
            if (dt > 0.0f && a.walk <= 0.0f && rng.NextFloat() < dt / 900.0f)
            {
                a.goalAng = Wrap(a.ang + rng.NextFloat(-1.6f, 1.6f)); a.goalH = a.h + rng.NextFloat(-4.0f, 4.0f);
                a.walk = 14.0f;
            }
            if (a.walk > 0.0f)
            {
                a.walk = math::max(0.0f, a.walk - dt);
                float dx = SeatR * Wrap(a.goalAng - a.ang), dy = a.goalH - a.h, l = math::sqrt(dx * dx + dy * dy);
                if (l < 0.3f) a.walk = 0.0f;
                else
                {
                    a.va = 0.5f * dx / l; a.vh = 0.5f * dy / l;
                    a.turn = a.turn + 0.4f * Wrap(math::atan2(dx, -dy) - a.turn);
                }
            }
            // Unter dem Marienkäfer weichen sie zur Seite (die Laus, die er frisst, hält er fest)
            if (Ladybird.OnPlant() && i != Ladybird.prey)
            {
                float dx = SeatR * Wrap(a.ang - Ladybird.ang), dy = a.h - Ladybird.h;
                if (math::abs(dy) < Beetle::Half + 0.5f && math::abs(dx) < 3.2f) a.va += dx < 0.0f ? -0.8f : 0.8f;
            }
            if (Ladybird.state == BeetleState::Eat && i == Ladybird.prey) { a.va = a.vh = a.walk = 0.0f; continue; }
            // Nachbarinnen rücken auseinander, bis die Körper nebeneinander passen (0,76 Längen breit, längs mehr)
            float la = a.Length();
            for (int j = 0; j < Aphids.Length(); j++)
            {
                const Aphid& b = Aphids[j];
                if (j == i || b.alive == 0) continue;
                float dy = 0.75f * (a.h - b.h);
                if (dy > 1.6f || dy < -1.6f) continue;
                float dx = SeatR * Wrap(a.ang - b.ang), need = 0.38f * (la + b.Length()), q = dx * dx + dy * dy;
                if (q >= need * need) continue;
                float l = math::sqrt(q);
                if (l < 1e-3f) { dx = i < j ? 1e-3f : -1e-3f; l = 1e-3f; }
                float push = math::min(0.12f, 0.5f * (need - l));
                a.va += push * dx / l; a.vh += push * dy / l;
            }
        }
    }

    void Habitat::MoveAphids(float dt)
    {
        for (int i = 0; i < Aphids.Length(); i++)
        {
            Aphid& a = Aphids[i];
            if (a.alive == 0 || (a.va == 0.0f && a.vh == 0.0f)) continue;
            a.ang += a.va * dt / SeatR; a.h += a.vh * dt;
            SeatAphid(a);
        }
    }
}
