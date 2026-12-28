// Port von Assets/AntSim/Runtime/AntJobs.cs ab Zeile 990 (BroodJob, NestFieldJob, CrowdCountJob, NestVolumeJob,
// PheromoneDecayJob). Bitgleich zu C#: gleiche Reihenfolge, gleiche Literale, Zufallszahlen einzeln gezogen.
#include "antsim/AntNestJobs.h"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <vector>
#include "antsim/AntJobs.h"
#include "antsim/AntSystem.h"
#include "antsim/Habitat.h"
#include "antsim/TaskAlloc.h"

namespace AntSim
{
    // ======================================================================== BroodJob

    void BroodJob::Execute()
    {
        // Brut ist ein eigener Vorrat (nicht mehr an Arbeiterinnen-Plätze gebunden). Eine Puppe schlüpft in den
        // nächsten freien Arbeiterinnen-Platz; ist die Kolonie voll, wartet sie.
        int workers = ants.Length() - 1;
        int maxBrood = brood.Length();
        int died = stats[AntStat::Died], born = stats[AntStat::Born];

        if (grows && !yearOn)
        {
            // Arbeiterinnen leben nicht ewig (Zeitraffer). Stirbt eine, wird ihr Platz für neue Brut frei:
            // so gibt es in einer großen Kolonie immer Brut, Jungtiere und Ammen.
            for (int i = 1; i <= workers; i++)
            {
                Ant a = ants[i];
                if (a.state != AntState::Rest && a.state != AntState::Explore && a.state != AntState::Forage) continue;
                uint h = math::hash(uint2((uint)i, math::asuint(a.threshold))); // fest je Ameise
                // Lebensdauer breit gestreut (Sterberisiko fast altersunabhängig, wie bei echten Arbeiterinnen):
                // sonst stirbt eine ganze Kohorte, die gemeinsam geschlüpft ist, auf einmal.
                float u = ((float)(h % 100000u) + 0.5f) / 100000.0f;
                float life = p.workerLifespan * (1.0f - p.lifeSpread + p.lifeSpread * -math::log(u));
                if (a.age < life) continue;
                AddCorpse(a); // sie bleibt als Leiche liegen, ihr Brutplatz ist trotzdem frei
                a.state = AntState::Unborn;
                a.broodItem = -1;
                ants[i] = a;
                died++;
            }

            // Die Königin legt höchstens alle hatchSeconds ein Ei, solange die Brut unter broodRatio × Arbeiterinnen liegt
            // (im Sommer hat eine Lasius-Kolonie etwa so viel Brut wie Arbeiterinnen).
            int64_t per = math::max((int64_t)1, ticksPerEgg);
            int64_t due = tick / per - math::max((int64_t)0, tick - 20) / per;
            if (tick == 0) due = 0;
            int broodNow = stats[AntStat::Eggs] + stats[AntStat::Larvae] + stats[AntStat::Pupae];
            int cap = math::max(p.broodMin, (int)(p.broodRatio * (float)stats[AntStat::Hatched]));

            Ant queen = ants[0];
            for (int b = 0; b < maxBrood && due > 0 && broodNow < cap; b++)
            {
                if (brood[b].stage != Brood::None) continue;
                Random rng((seed * 747796405u + (uint)b * 2891336453u + (uint)tick * 97u) | 1u);
                Brood nb{};
                nb.cell = BroodCell(queen.cell, rng, 0.0f, 2.5f); // Eier: dichtes Paket bei der Königin
                nb.stage = Brood::Egg;
                nb.age = 0.0f;
                nb.worker = 0;
                brood[b] = nb;
                due--;
                broodNow++;
            }
        }

        // Volle Kolonie (Spiel-Grenze antCount): Eier und Larven entwickeln sich langsamer (echte Kolonien regeln
        // das über das Füttern), so bleibt gemischte Brut da, statt dass sich hunderte fertige Puppen stauen.
        int freeNow = workers - stats[AntStat::Hatched];
        float devFull = math::saturate(((float)freeNow + 0.05f * (float)workers) / math::max(1.0f, 0.2f * (float)workers));
        // Larven verpuppen sich nur, solange nicht schon mehr Puppen warten, als bald Plätze frei werden
        // (sonst liegt bei voller Kolonie fast nur noch ein Puppenberg da; echte Larven warten auch, z. B. über den Winter).
        int pupaBudget = freeNow + p.broodMin - stats[AntStat::Pupae]; // so viele dürfen sich jetzt noch verpuppen
        int eggs = 0, larvae = 0, pupae = 0;
        int pk = math::clamp(stats[AntStat::PupaChamber], 0, chambers.Length() - 1);
        Random moveRng((seed ^ (uint)(tick * (int64_t)0x9E3779B1LL)) | 1u);
        for (int b = 0; b < maxBrood; b++)
        {
            Brood br = brood[b];
            if (br.stage == Brood::None) continue;
            // Getragen? Trägt die Amme sie noch (oder hat sie sie schon abgelegt)?
            if (br.carrier > 0)
            {
                Ant c = ants[br.carrier];
                if (c.state == AntState::BroodCarry && c.broodItem == b) { }
                // Eier kleben als Päckchen zusammen: sie liegen mit dem getragenen Ei in den Kiefern
                else if (c.state == AntState::BroodCarry && br.stage == Brood::Egg && c.broodItem >= 0 && c.broodItem < maxBrood &&
                         brood[c.broodItem].stage == Brood::Egg) br.cell = c.cell;
                else br.carrier = 0;
            }
            // Brut umlagern: Puppen in die Puppenkammer, Eier und Larven zur Königin in die Brutkammer
            // (zieht die Brutkammer um, wandert die Brut mit).
            else if (!hold && moveRng.NextFloat() < p.broodMoveRate * dt &&
                     TaskRules::BroodMisplaced(br, stats[AntStat::LarvaWarm] != 0, p, chambers, shapes, pk))
            {
                int carrier = FindNurse(br.cell);
                if (carrier > 0)
                {
                    Ant c = ants[carrier];
                    c.state = AntState::BroodCarry;
                    c.broodItem = b;
                    c.carryTime = 0.0f;
                    ants[carrier] = c;
                    br.carrier = carrier;
                    br.cell = c.cell;
                    if (br.stage == Brood::Egg)
                    {
                        int pack = 0;
                        for (int k = 0; k < maxBrood && pack < 9; k++) // bis zu 10 Eier je Päckchen (Annahme)
                        {
                            Brood e = brood[k];
                            if (k == b || e.stage != Brood::Egg || e.carrier > 0 || math::cmax(math::abs(e.cell - br.cell)) > 6) continue;
                            if (ChamberUtil::Inside(e.cell, chambers[0], shapes[0])) continue;
                            e.carrier = carrier; e.cell = c.cell; brood[k] = e; pack++;
                        }
                    }
                }
            }
            if (yearOn) // Entwicklung und Schlupf rechnet ColonyYear
            {
                if (br.stage == Brood::Egg) eggs++;
                else if (br.stage == Brood::Larva) larvae++;
                else pupae++;
                brood[b] = br;
                continue;
            }
            br.age += br.stage == Brood::Pupa ? dt : dt * devFull;
            float dur = br.stage == Brood::Egg ? p.eggSeconds : br.stage == Brood::Larva ? p.larvaSeconds : p.pupaSeconds;
            bool pupate = pupaBudget > 0;
            if (br.stage == Brood::Larva && !pupate && br.age >= dur) br.age = dur;
            int slot = 0;
            if (br.age >= dur && br.stage == Brood::Pupa)
            {
                // freier Arbeiterinnen-Platz? sonst wartet die Puppe (Kolonie voll)
                for (int i = 1; i <= workers && slot == 0; i++)
                    if (ants[i].state == AntState::Unborn) slot = i;
                if (slot == 0) br.age = dur;
            }
            if (br.age >= dur && (br.stage != Brood::Pupa || slot > 0) && (br.stage != Brood::Larva || pupate))
            {
                if (br.stage == Brood::Larva) pupaBudget--;
                br.age = 0.0f;
                br.stage++;
                br.worker = slot;
                // Larven liegen locker im Ring um das Eipaket (Brut nach Stadium sortiert, Franks & Sendova-Franks 1992)
                if (br.stage == Brood::Larva && br.carrier == 0)
                {
                    Random lrng((seed * 2246822519u + (uint)b * 3266489917u + (uint)tick * 668265263u) | 1u);
                    br.cell = BroodCell(ants[0].cell, lrng, 2.5f, 6.5f);
                }
                if (br.stage > Brood::Pupa)
                {
                    // Eine neue Arbeiterin schlüpft aus der Puppe (wird sie gerade getragen, ist die Amme frei)
                    if (br.carrier > 0)
                    {
                        Ant c = ants[br.carrier];
                        c.state = AntState::Rest;
                        c.broodItem = -1;
                        ants[br.carrier] = c;
                        br.carrier = 0;
                    }
                    Ant a = ants[br.worker];
                    a.cell = a.prev = br.cell;
                    a.state = AntState::Rest;
                    a.progress = 0.0f;
                    a.age = 0.0f;
                    a.carryTime = 0.0f;
                    a.broodItem = -1;
                    a.foodKnown = 0;
                    a.foodTrip = 0;
                    born++;
                    // Nanitics nur ganz am Anfang; spätere Arbeiterinnen sind normal groß (mit Streuung)
                    if (born > p.naniticWorkers && a.size < 0.9f)
                    {
                        Random srng(((uint)br.worker * 2246822519u ^ (uint)born) | 1u);
                        float r1 = srng.NextFloat(-1.0f, 1.0f);
                        float r2 = srng.NextFloat(-1.0f, 1.0f);
                        a.size = 1.0f + p.sizeSpread * (r1 + r2);
                        a.capacity = math::clamp((int)math::round((float)p.baseCapacity * a.size * a.size * a.size), 1, 4 * p.baseCapacity);
                    }
                    ants[br.worker] = a;
                    br.stage = Brood::None;
                }
            }
            if (br.stage == Brood::Egg) eggs++;
            else if (br.stage == Brood::Larva) larvae++;
            else if (br.stage == Brood::Pupa) pupae++;
            brood[b] = br;
        }
        UpdateCorpses();
        int alive = 0;
        for (int i = 1; i <= workers; i++) if (ants[i].state != AntState::Unborn) alive++;
        stats[AntStat::Hatched] = alive;
        stats[AntStat::Born] = born;
        stats[AntStat::Died] = died;
        stats[AntStat::Eggs] = eggs;
        stats[AntStat::Larvae] = larvae;
        stats[AntStat::Pupae] = pupae;
    }

    void BroodJob::AddCorpse(const Ant& a)
    {
        if (!corpses.IsCreated()) return;
        for (int k = 0; k < corpses.Length(); k++)
        {
            if (corpses[k].state != Corpse::None) continue;
            Corpse c{};
            c.cell = a.cell;
            c.state = Corpse::Lying;
            c.age = 0.0f;
            c.size = a.size > 0.0f ? a.size : 1.0f;
            c.carrier = 0;
            corpses[k] = c;
            return;
        }
    }

    void BroodJob::UpdateCorpses()
    {
        if (!corpses.IsCreated()) return;
        int lying = 0, onMidden = 0;
        float3 sum = float3::zero();
        for (int k = 0; k < corpses.Length(); k++)
        {
            Corpse c = corpses[k];
            if (c.state == Corpse::None) continue;
            c.age += dt;
            // Getragen? Trägt die Ameise sie noch?
            if (c.carrier > 0)
            {
                const Ant& t = ants[c.carrier];
                if (t.state != AntState::CorpseCarry || t.broodItem != k) c.carrier = 0;
            }
            if (c.state == Corpse::Midden && c.age > p.corpseDecay) c.state = Corpse::None; // zerfallen
            if (c.state == Corpse::Lying) lying++;
            else if (c.state == Corpse::Midden) { onMidden++; sum += float3(c.cell); }
            corpses[k] = c;
        }
        float4 m = midden[0];
        if (onMidden > 0) m = float4(sum / (float)onMidden, (float)onMidden);
        else m = pile;
        midden[0] = m;
        stats[AntStat::Corpses] = lying;
        stats[AntStat::MiddenCorpses] = onMidden;
    }

    int BroodJob::FindNurse(int3 at)
    {
        int old = 0;
        for (int i = 1; i < ants.Length(); i++)
        {
            Ant a = ants[i];
            // Ammen tragen die Brut; Innendienst hilft mit, Sammlerinnen nur, wenn sonst niemand da ist
            if (a.state != AntState::Rest || a.age < p.callowAge || a.broodItem >= 0) continue;
            int3 d = math::abs(a.cell - at);
            if (math::cmax(d) > 6) continue;
            if (tasks.Length() > i) { if (tasks[i].task == Task::BroodMove) return i; continue; } // wer die Aufgabe gewählt hat
            if (a.age < p.foragerAge) return i;
            if (old == 0) old = i;
        }
        return old;
    }

    int3 BroodJob::BroodCell(int3 near, Random& rng, float rMin, float rMax)
    {
        float4 ch = chambers[0];
        float4 sh = shapes[0];
        for (int tries = 0; tries < 40; tries++)
        {
            int rx = rng.NextInt(-6, 7);
            int ry = rng.NextInt(-1, 2);
            int rz = rng.NextInt(-3, 4);
            float r = math::length(float2((float)rx, (float)rz));
            // nach und nach lockerer, falls der Ring keinen Platz hat
            float grow = (float)tries * 0.15f;
            if (r < rMin - grow || r > rMax + grow) continue;
            int3 c = near + int3(rx, ry, rz);
            if (!grid.InBounds(c) || cells[grid.Index(c)] != CellType::Air) continue;
            if (!ChamberUtil::Inside(c, ch, sh)) continue;
            while (c.y > 0 && cells[grid.Index(c + int3(0, -1, 0))] == CellType::Air) c.y--;
            return c;
        }
        return near;
    }

    // ======================================================================== NestFieldJob

    bool NestFieldJob::Air(int3 q) { return grid.InBounds(q) && cells[grid.Index(q)] == CellType::Air; }
    bool NestFieldJob::Inside(int3 q) { return Air(q) && !AntUtil::AtSurface(grid, heightMap, initialHeight, q); }

    int NestFieldJob::ChamberOf(int3 q)
    {
        for (int k = 0; k < chambers.Length(); k++)
            if (ChamberUtil::Inside(q, chambers[k], shapes[k])) return k;
        return -1;
    }

    bool NestFieldJob::Passable(int3 c)
    {
        if (passable == nullptr) return FitsThrough(c);
        // Mehrere Breitensuchen fragen dieselben Zellen: jede wird je Durchgang nur einmal angesehen (die Felder rechnen nebeneinander).
        std::atomic_ref<byte> known(passable->cell[(size_t)grid.Index(c)]);
        const byte k = known.load(std::memory_order_relaxed);
        if ((k & 254) == passable->round) return (k & 1) != 0;
        const bool fits = FitsThrough(c);
        known.store((byte)(passable->round | (fits ? 1 : 0)), std::memory_order_relaxed);
        return fits;
    }

    bool NestFieldJob::FitsThrough(int3 c)
    {
        // Festhalten: irgendeine feste Nachbarzelle (auch schräg), weil die Breitensuche nur in 6 Richtungen geht,
        // Ameisen aber auch schräg laufen (an gewölbten Wänden gibt es sonst Lücken im Weg).
        bool contact = false;
        float open = 0.0f;
        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            if (dx == 0 && dy == 0 && dz == 0) continue;
            int3 q = c + int3(dx, dy, dz);
            if (grid.InBounds(q))
            {
                if (cells[grid.Index(q)] == CellType::Air) open++;
                else contact = true;
            }
            else if (q.y >= grid.size.y) open++;
            else { if (q.y >= 0) open++; contact = true; } // Glas: man kann daran laufen
            if (contact && open >= (float)p.minClearance) return true;
        }
        return false;
    }

    void NestFieldJob::Execute()
    {
        Random rng((seed ^ (uint)(tick * (int64_t)2654435761LL)) | 1u);

        // 1. Kammern vermessen: Platz, gegraben, gebraucht (ruhende Ameisen, Königin, Brut)
        int planned = 0;
        for (int k = 0; k < chambers.Length(); k++) planned += chambers[k].w > 0.0f;
        for (int k = 0; k < chambers.Length(); k++)
        {
            float4 ch = chambers[k];
            float4 inf = info[k];
            if (ch.w <= 0.0f) { info[k] = float4::zero(); continue; }
            // Viele Kammern: je Durchgang wird nur ein Drittel neu vermessen (alle 15 s), das Zählen ist sonst der teuerste Teil hier
            if (planned > 12 && inf.x >= 1.0f && (k + tick / 100) % 3 != 0) { info[k].z = 0.0f; continue; }
            int3 lo, hi;
            ChamberUtil::Bounds(grid, ch, shapes[k], lo, hi);
            int mask = 0, dug = 0;
            for (int z = lo.z; z <= hi.z; z++)
            for (int y = lo.y; y <= hi.y; y++)
            for (int x = lo.x; x <= hi.x; x++)
            {
                int3 q(x, y, z);
                if (grid.Round() && !grid.InRound(x, z)) continue; // Glas zählt nicht zur geplanten Kammer
                if (!ChamberUtil::Inside(q, ch, shapes[k])) continue;
                mask++;
                if (cells[grid.Index(q)] == CellType::Air) dug++;
            }
            info[k] = float4((float)mask, (float)dug, 0.0f, inf.w);
        }
        int resting = 0, homeless = 0, digging = 0, carrying = 0, nurses = 0;
        int callows = 0, nestWorkers = 0, foragers = 0, outside = 0, awake = 0;
        for (int i = 0; i < ants.Length(); i++)
        {
            Ant a = ants[i];
            if (a.state == AntState::Unborn) continue;
            if (i > 0)
            {
                // Altersstufen: Jungtier → Amme → Innendienst → Außendienst
                if (a.age < p.callowAge) callows++;
                else if (a.age < p.nurseAge) nurses++;
                else if (a.age < p.foragerAge) nestWorkers++;
                else foragers++;
                if (grid.InBounds(a.cell) && AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) outside++;
            }
            if (a.state == AntState::Explore) { digging++; continue; }
            if (a.state == AntState::Carry) { carrying++; continue; }
            if (a.state != AntState::Rest && a.state != AntState::Queen) continue;
            bool up = false;
            if (a.state == AntState::Rest)
            {
                resting++;
                up = a.age >= p.callowAge && tasksOn == 0 &&
                     AntUtil::Awake(a.threshold, time, p.sleepBout, a.age < p.nurseAge ? p.nurseAwake : p.awakeShare);
                if (up) awake++;
            }
            int k = ChamberOf(a.cell);
            // wach auf Rundgang im Gang zählt nicht als heimatlos (sie schläft später wieder in einer Kammer)
            if (k < 0) { if (a.state == AntState::Rest && !up) homeless++; continue; }
            float4 inf = info[k];
            inf.z += a.state == AntState::Queen ? p.queenVolume : a.age < p.nurseAge ? p.nurseVolume : p.restVolume;
            info[k] = inf;
        }
        for (int b = 0; b < brood.Length(); b++)
        {
            if (brood[b].stage == Brood::None) continue;
            int k = ChamberOf(brood[b].cell);
            if (k < 0) continue;
            float4 inf = info[k];
            inf.z += p.broodVolume;
            info[k] = inf;
        }
        stats[AntStat::Resting] = resting;
        if (tasksOn == 0) stats[AntStat::Awake] = awake;
        stats[AntStat::Homeless] = homeless;
        stats[AntStat::Digging] = digging;
        stats[AntStat::Carrying] = carrying;
        stats[AntStat::Nurses] = nurses;
        stats[AntStat::Callows] = callows;
        stats[AntStat::NestWorkers] = nestWorkers;
        stats[AntStat::Foragers] = foragers;
        stats[AntStat::Outside] = outside;

        // 2. Wachsen und Ausgänge: Ist eine Kammer fast fertig gegraben und trotzdem eng, wird sie größer geplant.
        //    Ist sie fertig ausgebaut, bekommt sie ihre Ausgänge (dort geht das Nest weiter).
        // Freie und wachsende Kammern je Terrarium: ins andere führt kein Weg durch die Erde
        bool anyFreeAt[3] = {false, false, false}, anyGrowableAt[3] = {false, false, false};
        auto side = [&](float4 ch) { return grid.Zone(ch.x); };
        auto floorOf = [&](int k) { return (float)initialHeight[grid.Column(int3(chambers[k].xyz()))] - chambers[k].y + shapes[k].y; };
        // Die tiefste ausgebaute Kammer: von ihr aus geht der Schacht weiter (Kammern reihen sich an einem Schacht auf, Tschinkel 2004)
        int last = 0, built = 0;
        for (int k = 0; k < chambers.Length(); k++) built += chambers[k].w > 0.0f && info[k].x >= 1.0f && info[k].y >= 0.6f * info[k].x;
        stats[AntStat::Chambers] = math::max(1, built); // gezählt werden nur ausgebaute Kammern, nicht die eben erst begonnenen
        for (int k = 1; k < chambers.Length(); k++)
            if (chambers[k].w > 0.0f && info[k].x >= 1.0f && info[k].y >= 0.7f * info[k].x && floorOf(k) > floorOf(last)) last = k;
        for (int k = 0; k < chambers.Length(); k++)
        {
            float4 ch = chambers[k];
            if (ch.w <= 0.0f) continue;
            float4 sh = shapes[k];
            float4 inf = info[k];
            bool done = inf.y >= 0.85f * inf.x;
            if (done && inf.z > 0.8f * inf.y && sh.w < 1.0f)
            {
                sh.w = math::min(1.0f, sh.w + 0.1f);
                shapes[k] = sh;
            }
            if (sh.w < 1.0f) anyGrowableAt[side(ch)] = true;
            if (k > 0 && inf.y > 0.0f && inf.z + p.restVolume <= inf.y) anyFreeAt[side(ch)] = true;
            int planned = (int)ch.w - 1;
            // Junges, flaches Nest: Aus der Gründungskammer geht sofort ein Schacht nach unten weiter, erst danach wird in die Breite gebaut
            const bool begun = (float)stats[AntStat::MaxDepth] > floorOf(k) + 6.0f / (grid.cell * 10.0f);
            if (((k == 0 && (deepen > 0.25f || inf.w < 1.0f)) || (k == last && !begun && deepen > 0.1f)) && p.deepFirst > 0.0f && digDemand > p.exitDemand)
            {
                int marks = 0;
                // Wenige Gräberinnen finden die Stelle oft nicht gleich: bis der Schacht begonnen ist, riecht sie immer wieder frisch
                if (!begun)
                {
                    int3 lo, hi;
                    ChamberUtil::Bounds(grid, ch, sh, lo, hi);
                    lo = math::max(lo - 2, int3(0, 0, 0)); hi = math::min(hi + 2, grid.size - 1);
                    float3 mid = float3(0.0f, 0.0f, 0.0f);
                    for (int z = lo.z; z <= hi.z; z++) for (int y = lo.y; y <= hi.y; y++) for (int x = lo.x; x <= hi.x; x++)
                    {
                        int q = grid.Index(x, y, z);
                        if (exitMark[q] == 0) continue;
                        if (cells[q] == CellType::Air) { exitMark[q] = 0; continue; } // längst offen, sonst suchen alle Gräberinnen an einer Stelle, an der nichts zu graben ist
                        if (!Reachable(int3(x, y, z))) continue;
                        digPher[q] = math::max(digPher[q], 3.0f);
                        pherBlock[q / PherBlock] = 1;
                        mid += float3((float)x, (float)y, (float)z); marks++;
                    }
                    // Der Duft reicht in die Kammer hinein und wird zur Mündung hin stärker, so finden die Gräberinnen hin
                    constexpr float Reach = 9.0f;
                    if (marks > 0) mid = mid / (float)marks;
                    for (int z = lo.z; marks > 0 && z <= hi.z; z++) for (int y = lo.y; y <= hi.y; y++) for (int x = lo.x; x <= hi.x; x++)
                    {
                        const int q = grid.Index(x, y, z);
                        if (cells[q] != CellType::Air) continue;
                        const float smell = 3.0f * (1.0f - math::length(float3((float)x, (float)y, (float)z) - mid) / Reach);
                        if (smell <= digPher[q]) continue;
                        digPher[q] = smell;
                        pherBlock[q / PherBlock] = 1;
                    }
                }
                if ((inf.w < 1.0f || (!begun && marks == 0)) && MakeExit(k, ch, sh, rng, true)) { inf.w += 1.0f; info[k] = inf; }
                continue;
            }
            // Neue Ausgänge nur, solange das Nest noch deutlich wachsen soll: kurz vor dem Grab-Stopp begonnene
            // Gänge würden sonst als blinde Stummel enden.
            if (done && sh.w >= 0.75f && inf.w < (float)planned && digDemand > p.exitDemand)
            {
                if (MakeExit(k, ch, sh, rng)) inf.w += 1.0f;
                else inf.w += 0.25f; // kein Platz für einen Ausgang: später nochmal, irgendwann aufgeben
                info[k] = inf;
            }
        }

        // Puppenkammer: fertige Kammer mit Platz (nicht die Brutkammer der Königin), deren Wärme den Puppen am besten
        // passt. Tagsüber wärmt die Lampe die oberen Kammern, nachts ist es unten wärmer: die Ammen tragen die Puppen
        // hin und her (wie echte Lasius, die Puppen in der Sonne unter Steine legen). Gewechselt wird nur, wenn eine
        // Kammer deutlich besser passt.
        int pk = stats[AntStat::PupaChamber];
        if (pk < 0 || pk >= chambers.Length() || chambers[pk].w <= 0.0f) pk = 0;
        int bestK = -1;
        float bestMiss = math::FLOAT_MAX, curMiss = math::FLOAT_MAX;
        int pupae = 0;
        for (int b = 0; b < brood.Length(); b++) pupae += brood[b].stage == Brood::Pupa;
        for (int k = 1; k < chambers.Length(); k++)
        {
            float4 ch = chambers[k];
            if (ch.w <= 0.0f || side(ch) != side(chambers[0])) continue; // nicht ins Zweignest
            float4 inf = info[k];
            // Auch eine kleine Kammer zählt: Wird sie eng, bauen die Ammen sie aus (Stufe 0,5 bis 1). Ausgebaut muss die Brut hineinpassen.
            bool done = inf.y >= 0.85f * inf.x && inf.x > 0.0f;
            bool room = inf.z + math::max(4, pupae) * p.broodVolume <= inf.x / (shapes[k].w * shapes[k].w) || k == pk;
            float depth = (float)initialHeight[grid.Column(int3(ch.xyz()))] - ch.y;
            // die jetzige bleibt im Vergleich, auch wenn sie gerade voll ist oder erweitert wird: sonst springt die Wahl hin und her
            if (((!done || !room) && k != pk) || depth < p.chamberMinDepth) continue;
            // gleich warm: lieber die tiefere (sicherer, feuchter)
            float miss = math::abs((habitat != nullptr ? habitat->GroundTemperature(int3(ch.xyz())) : AntUtil::Temperature(p, depth, time)) - p.pupaTemp) - 0.002f * depth;
            if (habitat != nullptr) miss += habitat->BroodDryness(int3(ch.xyz()), true); // nicht ins Trockene
            if (k == pk) curMiss = miss;
            if (miss < bestMiss) { bestMiss = miss; bestK = k; }
        }
        if (bestK > 0 && bestK != pk && (pk == 0 || bestMiss < curMiss - p.tempSwitch)) pk = bestK;
        // Umzug der Brutkammer: Wächst die Kolonie, zieht die Königin in eine deutlich tiefere, fertige Kammer mit
        // genug Platz. Die Kammer-Daten werden getauscht (Brutkammer ist immer Kammer 0).
        if (stats[AntStat::Hatched] >= p.queenMoveWorkers)
        {
            float d0 = (float)initialHeight[grid.Column(int3(chambers[0].xyz()))] - chambers[0].y;
            int best = -1;
            float bestD = d0 + p.queenMoveDepth;
            for (int k = 1; k < chambers.Length(); k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0.0f || k == pk || side(ch) != side(chambers[0])) continue;
                float4 inf = info[k];
                bool done = inf.y >= 0.85f * inf.x && shapes[k].w >= 0.6f;
                float depth = (float)initialHeight[grid.Column(int3(ch.xyz()))] - ch.y;
                if (!done || inf.z + p.queenVolume + 20.0f * p.broodVolume > inf.y || depth < bestD) continue;
                bestD = depth; best = k;
            }
            if (best > 0)
            {
                float4 t = chambers[0]; chambers[0] = chambers[best]; chambers[best] = t;
                t = shapes[0]; shapes[0] = shapes[best]; shapes[best] = t;
                t = info[0]; info[0] = info[best]; info[best] = t;
                stats[AntStat::QueenMoves] = stats[AntStat::QueenMoves] + 1;
            }
        }
        stats[AntStat::PupaChamber] = pk;
        // Wärme zieht zuerst die Puppen; ist die Brutkammer deutlich schlechter (zu kalt, zu trocken), folgen die Larven, wenn dort Platz ist.
        // Eier bleiben bei der Königin.
        int warm = 0;
        if (pk > 0 && habitat != nullptr)
        {
            auto miss = [&](int k) { int3 c = int3(chambers[k].xyz()); return math::abs(habitat->GroundTemperature(c) - p.pupaTemp) + habitat->BroodDryness(c); };
            bool now = stats[AntStat::LarvaWarm] != 0;
            float gain = miss(0) - miss(pk);
            int grown = 0;
            for (int b = 0; b < brood.Length(); b++) grown += brood[b].stage == Brood::Larva && TaskRules::Follows(brood[b], true, p);
            bool room = now || info[pk].z + grown * p.broodVolume <= info[pk].y;
            warm = room && gain > (now ? 1.0f : 2.0f) * p.larvaSwitch ? 1 : 0;
        }
        stats[AntStat::LarvaWarm] = warm;

        // 3. Weg-Wissen erneuern (Breitensuche durch die Gänge)
        //    Die vier Suchen schreiben in getrennte Felder und lesen nur: parallel, Ergebnis identisch.
        //    Vorher die Ausgänge suchen: Zeilen parallel, danach in fester Reihenfolge übernommen.
        std::vector<std::vector<int>> exits(grid.size.z);
        auto scan = [&](int z0, int z1)
        {
            for (int z = z0; z < z1; z++)
            for (int x = 0; x < grid.size.x; x++)
            {
                int col = x + grid.size.x * z;
                int ih = initialHeight[col];
                int top = math::max(ih, heightMap[col]) + 1; // auch durch einen Erdhügel hindurch
                for (int y = math::max(0, ih - 3); y <= math::min(grid.size.y - 1, top); y++)
                {
                    int3 q(x, y, z);
                    if (!Air(q) || !AntUtil::AtSurface(grid, heightMap, initialHeight, q)) continue;
                    if (Inside(q + int3(0, -1, 0)) || Inside(q + int3(1, 0, 0)) || Inside(q + int3(-1, 0, 0)) ||
                        Inside(q + int3(0, 0, 1)) || Inside(q + int3(0, 0, -1)))
                    {
                        exits[z].push_back(grid.Index(q));
                    }
                }
            }
        };
        if (Jobs::Parallel) Jobs::ParallelFor(grid.size.z, 8, scan);
        else scan(0, grid.size.z);
        auto field = [&](int which)
        {
            if (which == 0)
            {
                //    raus: von allen Ausgängen nach innen
                Reset(distOut, queueOut, 0);
                int n = 0;
                for (const std::vector<int>& row : exits)
                    for (int qi : row)
                        if (distOut[qi] != 0 && n < queueOut.Length()) { distOut[qi] = 0; queueOut[n++] = qi; }
                queueLen[0] = Bfs(distOut, queueOut, n);
                FindAbandonedTip(queueLen[0]);
                FindNiche(queueLen[0]);
                StartGalleries(queueLen[0]);
            }
            else if (which == 1)
            {
                //    zur Kammer: Quellen sind Kammern mit freiem Platz (ohne Brutkammer). Gibt es keine,
                //    gehen Ruhende in Kammern, die noch wachsen können, und zuletzt in irgendeine.
                Reset(distRest, queueRest, 1);
                int n = 0;
                bool hasHome = false; // im Terrarium der Königin gibt es eine Ruhekammer
                for (int k = 1; k < chambers.Length(); k++)
                {
                    float4 ch = chambers[k];
                    if (ch.w <= 0.0f) continue;
                    float4 inf = info[k];
                    bool free = inf.y > 0.0f && inf.z + p.restVolume <= inf.y;
                    bool anyFree = anyFreeAt[side(ch)], anyGrowable = anyGrowableAt[side(ch)];
                    bool use = anyFree ? free : anyGrowable ? shapes[k].w < 1.0f || inf.y < 0.85f * inf.x : true;
                    if (use) { n = Seed(k, distRest, queueRest, n); hasHome = hasHome || side(ch) == side(chambers[0]); }
                }
                if (n == 0 || !hasHome) n = Seed(0, distRest, queueRest, n);
                queueLen[1] = Bfs(distRest, queueRest, n);
            }
            else if (which == 2)
            {
                //    zur Brutkammer (Königin, Eier, Larven; die Hälfte der Ammen)
                Reset(distBrood, queueBrood, 2);
                int n = Seed(0, distBrood, queueBrood, 0);
                queueLen[2] = Bfs(distBrood, queueBrood, n);
            }
            else if (which == 4)
            {
                //    zu Brut, die noch am alten Platz liegt (Umzug der Königin, Wechsel der Puppenkammer): von dort holen Ammen sie nach.
                //    Puppen in der Brutkammer zählen nicht: dort sind immer Ammen, die sie selbst sehen.
                Reset(distStray, queueStray, 4);
                int n = 0, young = 0;
                for (int b = 0; b < brood.Length(); b++)
                {
                    const Brood& br = brood[b];
                    if (br.stage == Brood::None || br.carrier != 0 || !grid.InBounds(br.cell)) continue;
                    if (!TaskRules::BroodMisplaced(br, warm != 0, p, chambers, shapes, pk) || !Air(br.cell)) continue;
                    if (br.stage == Brood::Pupa && ChamberUtil::Inside(br.cell, chambers[0], shapes[0])) continue;
                    young += br.stage != Brood::Pupa;
                    int qi = grid.Index(br.cell);
                    if (distStray[qi] == 0 || n >= queueStray.Length()) continue;
                    distStray[qi] = 0;
                    queueStray[n++] = qi;
                }
                queueLen[4] = n > 0 ? Bfs(distStray, queueStray, n) : 0;
                queueLen[5] = young;
            }
            else
            {
                //    zur Puppenkammer (Ammen, die eine Puppe tragen)
                Reset(distPupa, queuePupa, 3);
                int n = Seed(pk, distPupa, queuePupa, 0);
                queueLen[3] = Bfs(distPupa, queuePupa, n);
            }
        };
        if (Jobs::Parallel) Jobs::ParallelFor(5, 1, [&](int b, int e) { for (int w = b; w < e; w++) field(w); });
        else for (int w = 0; w < 5; w++) field(w);
        FreePlaces();
        if (p.plugSmell > 0.0f) OpenPlugs(queueLen[0]);

        // Eingeschlossene Ameisen zählen (im Nest, aber kein Weg nach draußen)
        int trappedAnts = 0;
        for (int i = 1; i < ants.Length(); i++)
        {
            Ant a = ants[i];
            if (a.state == AntState::Unborn) continue;
            if (!grid.InBounds(a.cell) || AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) continue;
            if (distOut[grid.Index(a.cell)] == AntSystem::Far) trappedAnts++;
        }
        stats[AntStat::Trapped] = trappedAnts;
    }

    /// Verschüttete Gänge wieder öffnen: Liegt hinter losen Körnern ein abgeschnittenes Stück Nest, riecht es davor nach Graben,
    /// und die Gräberinnen räumen den Pfropf weg. Echte Ameisen graben verschüttete Nestgenossinnen genauso aus.
    void NestFieldJob::OpenPlugs(int count)
    {
        constexpr int Reach = 6, Pocket = 150; // so dick darf der Pfropf sein, so viele mm³ muss das Stück dahinter haben
        std::vector<int3> spots;
        std::vector<int> pocket;
        auto lost = [&](int3 q) { return grid.InBounds(q) && q.y < initialHeight[grid.Column(q)] - 3 && cells[grid.Index(q)] == CellType::Air && distOut[grid.Index(q)] == AntSystem::Far; };
        for (int n = 0; n < count && spots.size() < 8; n++)
        {
            const int3 c = grid.Coord(queueOut[n]);
            if (c.y >= initialHeight[grid.Column(c)] - 3) continue;
            bool loose = false;
            for (int f = 0; f < 6 && !loose; f++)
            {
                const int3 q = c + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 0, 1) : f == 3 ? int3(0, 0, -1) : f == 4 ? int3(0, -1, 0) : int3(0, 1, 0));
                loose = grid.InBounds(q) && cells[grid.Index(q)] == CellType::Loose;
            }
            if (!loose) continue;
            bool known = false; // ein Pfropf, eine Stelle
            for (const int3& s : spots) known = known || math::lengthsq(float3(s - c)) < 100.0f;
            if (known) continue;
            bool found = false;
            for (int dz = -Reach; dz <= Reach && !found; dz++) for (int dy = -Reach; dy <= Reach && !found; dy++) for (int dx = -Reach; dx <= Reach && !found; dx++)
            {
                const int3 q = c + int3(dx, dy, dz);
                if (!lost(q) || !FitsThrough(q)) continue; // mitten in großen Kammern kommt auch niemand hin
                pocket.assign(1, grid.Index(q));
                bool open = false;
                for (size_t o = 0; o < pocket.size() && pocket.size() < (size_t)Pocket && !open; o++) for (int f = 0; f < 6; f++)
                {
                    const int3 r = grid.Coord(pocket[o]) + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 0, 1) : f == 3 ? int3(0, 0, -1) : f == 4 ? int3(0, -1, 0) : int3(0, 1, 0));
                    if (!grid.InBounds(r) || cells[grid.Index(r)] != CellType::Air) continue;
                    if (distOut[grid.Index(r)] != AntSystem::Far) { open = true; break; } // hängt schon am offenen Nest
                    if (lost(r) && std::find(pocket.begin(), pocket.end(), grid.Index(r)) == pocket.end()) pocket.push_back(grid.Index(r));
                }
                if (open) break;
                found = pocket.size() >= (size_t)Pocket;
                if (!found) break; // nur eine kleine Blase
            }
            if (found) spots.push_back(c);
        }
        for (const int3& s : spots)
            for (int dz = -8; dz <= 8; dz++) for (int dy = -8; dy <= 8; dy++) for (int dx = -8; dx <= 8; dx++)
            {
                const int3 q = s + int3(dx, dy, dz);
                if (!grid.InBounds(q) || cells[grid.Index(q)] != CellType::Air || distOut[grid.Index(q)] == AntSystem::Far) continue;
                const int k = grid.Index(q);
                const float smell = p.plugSmell * (1.0f - math::length(float3((float)dx, (float)dy, (float)dz)) / 9.0f);
                if (smell <= digPher[k]) continue;
                digPher[k] = smell;
                pherBlock[k / PherBlock] = 1;
            }
    }

    /// Kommt eine Ameise an diese Erdzelle heran?
    bool NestFieldJob::Reachable(int3 q)
    {
        for (int g = 0; g < 27; g++)
        {
            const int3 o = q + int3(g % 3 - 1, g / 3 % 3 - 1, g / 9 - 1);
            if (grid.InBounds(o) && cells[grid.Index(o)] == CellType::Air && distOut[grid.Index(o)] != AntSystem::Far && FitsThrough(o)) return true;
        }
        return false;
    }

    void NestFieldJob::FindAbandonedTip(int count)
    {
        if (tipRequest[0] >= 0 || p.tipChamberChance <= 0.0f) return;
        Random rng(math::hash(uint2((uint)tick, seed)) | 1u);
        if (rng.NextFloat() >= p.tipChamberChance) return;
        int best = -1, bestD = 0;
        for (int k = 0; k < count; k++)
        {
            int qi = queueOut[k];
            int d = distOut[qi];
            if (d < 8 || d <= bestD || digPher[qi] > 0.25f) continue; // ca. 40 min niemand mehr gegraben
            int3 q = grid.Coord(qi);
            // Gang-Ende: kein Nachbar liegt weiter vom Ausgang weg
            bool tip = true;
            for (int f = 0; f < 6 && tip; f++)
            {
                int3 r = q + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 1, 0) :
                              f == 3 ? int3(0, -1, 0) : f == 4 ? int3(0, 0, 1) : int3(0, 0, -1));
                if (!grid.InBounds(r)) continue;
                ushort dr = distOut[grid.Index(r)];
                if (dr != AntSystem::Far && dr > d) tip = false;
            }
            if (!tip) continue;
            int depth = initialHeight[grid.Column(q)] - q.y;
            if ((float)depth < p.chamberMinDepth || (float)q.y < p.bottomMargin * 0.5f + p.chamberHeight + 1.0f) continue;
            bool farFromChambers = true;
            for (int c = 0; c < chambers.Length() && farFromChambers; c++)
            {
                float4 ch = chambers[c];
                if (ch.w <= 0.0f) continue;
                float3 dd = (float3)q - ch.xyz();
                dd.y *= 2.0f;
                if (math::length(dd) < p.chamberSpacing) farFromChambers = false;
            }
            if (!farFromChambers) continue;
            best = qi; bestD = d;
        }
        tipRequest[0] = best;
    }

    /// Kammern beginnen als Nischen am Schacht, übereinander in Abständen (Tschinkel 2004): Fehlt auf einer Höhe eine Kammer,
    /// entsteht dort eine, wo schon ein Gang vorbeiführt. So liegen Kammern von flach bis tief und die Brut kann der Wärme folgen.
    void NestFieldJob::FindNiche(int count)
    {
        if (tipRequest[0] >= 0 || count <= 0 || p.nicheChance <= 0.0f || digDemand <= 0.05f) return;
        Random rng(math::hash(uint2((uint)tick, seed ^ 0x71c4eu)) | 1u);
        if (rng.NextFloat() >= p.nicheChance) return;
        if ((float)stats[AntStat::MaxDepth] < p.nicheFrom * (float)initialHeight[grid.Column(grid.Coord(queueOut[0]))]) return;
        const float from = (float)stats[AntStat::MaxDepth] < 2.5f * p.chamberLow ? math::max(p.chamberLow, p.nicheMinDepth) : p.nicheMinDepth;
        float bestGap = p.chamberGap;
        int best = -1;
        for (int t = 0; t < 64; t++)
        {
            int qi = queueOut[rng.NextInt(0, count)];
            int3 q = grid.Coord(qi);
            float depth = (float)(initialHeight[grid.Column(q)] - q.y);
            if (distOut[qi] < 8 || depth < from || (float)q.y < p.bottomMargin * 0.5f + p.chamberHeight + 1.0f) continue;
            float gap = math::FLOAT_MAX;
            bool far = true;
            for (int k = 0; k < chambers.Length() && far; k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0.0f || grid.Zone(ch.x) != grid.Zone((float)q.x)) continue;
                if (p.chamberReach <= 0.0f || math::length(float2((float)q.x - ch.x, (float)q.z - ch.z)) < p.chamberReach)
                    gap = math::min(gap, math::abs((float)initialHeight[grid.Column(int3(ch.xyz()))] - ch.y - depth));
                float3 dd = (float3)q - ch.xyz();
                dd.y *= 2.0f;
                far = math::length(dd) >= p.chamberSpacing;
            }
            if (!far || gap <= bestGap) continue;
            bestGap = gap; best = qi;
        }
        tipRequest[0] = best;
    }

    /// Seitengänge beginnen an der Wand von Gängen und Kammern, vor allem weit oben (Toffin 2009: Knospen, aus denen Gänge werden). Es sind immer
    /// so viele zugleich offen, wie Gräberinnen da sind.
    /// Enge Nebeneingänge weiten: Der Aufstieg kommt nur als Spalt von 1 x 3 mm ans Licht, durch den sich kaum eine Ameise zwängt.
    /// Ringsum wird vorgezeichnet, die Gräberinnen räumen es nach und nach weg.
    void NestFieldJob::WidenDoors(const std::vector<int3>& doors)
    {
        const int r = (int)math::ceil(p.entranceWide) + 1;
        for (const int3& door : doors)
        {
            // Mitte und Größe der Öffnung, so weit der Himmel hineinscheint
            int open = 0, sx = 0, sz = 0;
            for (int dz = -4; dz <= 4; dz++) for (int dx = -4; dx <= 4; dx++)
            {
                const int3 o = door + int3(dx, 0, dz);
                if (!grid.InBounds(o) || heightMap[grid.Column(o)] >= initialHeight[grid.Column(o)] - 2) continue;
                open++; sx += o.x; sz += o.z;
            }
            if ((float)open >= 0.8f * 3.1416f * p.entranceWide * p.entranceWide) continue; // weit genug
            bool busy = false; // das Vorgezeichnete erst wegräumen, sonst wandert die Mitte und das Loch wird zum Krater
            for (int dz = -5; dz <= 5 && !busy; dz++) for (int dx = -5; dx <= 5 && !busy; dx++) for (int dy = 0; dy <= 4 && !busy; dy++)
            {
                const int3 o = int3(door.x + dx, initialHeight[grid.Column(door)] - dy, door.z + dz);
                busy = grid.InBounds(o) && cells[grid.Index(o)] == CellType::Soil && exitMark[grid.Index(o)] == (byte)(AntUtil::DirIndex(int3(0, 1, 0)) + 1);
            }
            if (busy) { digPher[grid.Index(door)] = math::max(digPher[grid.Index(door)], 6.0f); pherBlock[grid.Index(door) / PherBlock] = 1; continue; }
            const int3 mid = open > 0 ? int3((sx + open / 2) / open, door.y, (sz + open / 2) / open) : door;
            for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++)
            {
                const int3 o = mid + int3(dx, 0, dz);
                if ((float)(dx * dx + dz * dz) > p.entranceWide * p.entranceWide || !grid.InBounds(o)) continue;
                const int H = initialHeight[grid.Column(o)];
                for (int y = math::min(grid.size.y, H) - 1; y >= math::max(1, H - 4); y--)
                {
                    const int k = grid.Index(int3(o.x, y, o.z));
                    if (cells[k] == CellType::Soil && exitMark[k] == 0 && !SoilWater::InWetZone(grid, wetZone, int3(o.x, y, o.z))) exitMark[k] = (byte)(AntUtil::DirIndex(int3(0, 1, 0)) + 1);
                }
            }
            digPher[grid.Index(door)] = math::max(digPher[grid.Index(door)], 6.0f);
            pherBlock[grid.Index(door) / PherBlock] = 1;
        }
    }

    void NestFieldJob::StartGalleries(int count)
    {
        if (p.galleryGo <= 0.0f || p.galleryOpen <= 0.0f || count <= 0 || digDemand <= 0.0f || (float)stats[AntStat::MaxDepth] < p.galleryFrom) return;
        int open = 0;
        bool deep = false; // ist am tiefsten Ende gerade ein Gang offen?
        std::vector<int3> risers; // so viele Gänge steigen gerade zu neuen Eingängen auf, je einer im Umkreis von 10 mm
        std::vector<int3> doors; // offene Eingänge, je einer im Umkreis von 8 mm
        std::vector<std::vector<int>> levels; // Nestzellen je 10 mm Tiefe
        for (int k = 0; k < count; k++)
        {
            const int3 q = grid.Coord(queueOut[k]);
            const int depth = initialHeight[grid.Column(q)] - q.y;
            if (distOut[queueOut[k]] >= 8 && (float)depth >= p.nicheMinDepth && (float)q.y >= p.bottomMargin + 3.0f)
            {
                const size_t l = (size_t)(depth / 10);
                if (levels.size() <= l) levels.resize(l + 1);
                levels[l].push_back(queueOut[k]);
            }
            if (depth == 3)
            {
                bool known = false;
                for (const int3& o : doors) known |= math::lengthsq(float2((q - o).xz())) < 64.0f;
                if (!known) doors.push_back(q);
            }
            for (int f = 0; f < 6; f++)
            {
                const int3 r = q + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 1, 0) : f == 3 ? int3(0, -1, 0) : f == 4 ? int3(0, 0, 1) : int3(0, 0, -1));
                if (grid.InBounds(r) && (exitMark[grid.Index(r)] >> 5) != 0) {
                    const int ri = grid.Index(r);
                    if (cells[ri] == CellType::Air) { exitMark[ri] = (byte)(exitMark[ri] & 31); continue; } // längst offen
                    const int climb = AntUtil::DirFromIndex((exitMark[ri] & 31) - 1).y;
                    const bool shaft = climb < 0 && !deep && deepen > 0.0f && depth >= stats[AntStat::MaxDepth] - 15;
                    if (climb > 0 || shaft) // ein begonnener Aufstieg riecht weiter, bis er offen ist, ebenso der Schacht am tiefsten Ende
                    {
                        deep |= shaft;
                        int3 c = q;
                        for (int back = 0; back < 24; back++) // eine Duftspur den Aufstieg hinunter bis ins Nest
                        {
                            const int ci = grid.Index(c);
                            digPher[ci] = math::max(digPher[ci], 12.0f - 0.25f * (float)back);
                            pherBlock[ci / PherBlock] = 1;
                            int3 to = c;
                            for (int g = 0; g < 27; g++)
                            {
                                const int3 o = c + int3(g % 3 - 1, g / 3 % 3 - 1, g / 9 - 1);
                                if (grid.InBounds(o) && distOut[grid.Index(o)] < distOut[grid.Index(to)]) to = o;
                            }
                            if (math::all(to == c)) break;
                            c = to;
                        }
                        // Die Spitze ist zu eng geworden (nachgerutscht): Ein Stück weiter unten, wo eine Ameise noch hinkommt, setzen sie neu an
                        if (!Passable(q) && Random(math::hash(uint3((uint)tick, seed, (uint)ri)) | 1u).NextFloat() < 0.05f)
                        {
                            const int3 up = AntUtil::DirFromIndex((exitMark[ri] & 31) - 1);
                            const byte mark = (byte)((exitMark[ri] & 31) | (6 << 5));
                            exitMark[ri] = 0;
                            bool again = false;
                            c = q;
                            for (int back = 0; back < 24 && !Passable(c); back++)
                            {
                                int3 to = c;
                                for (int g = 0; g < 27; g++)
                                {
                                    const int3 o = c + int3(g % 3 - 1, g / 3 % 3 - 1, g / 9 - 1);
                                    if (grid.InBounds(o) && distOut[grid.Index(o)] < distOut[grid.Index(to)]) to = o;
                                }
                                if (math::all(to == c)) break;
                                c = to;
                            }
                            for (int g = 0; g < 4 && !again && Passable(c); g++)
                            {
                                const int3 w = c + (g == 0 ? int3(up.x, 0, up.z) : g == 1 ? int3(up.z, 0, up.x) : g == 2 ? int3(-up.z, 0, -up.x) : int3(0, up.y, 0));
                                if (!grid.InBounds(w) || cells[grid.Index(w)] != CellType::Soil) continue;
                                exitMark[grid.Index(w)] = mark; again = true;
                            }
                            if (!again) { if (climb <= 0) deep = false; continue; }
                        }
                    }
                    if (climb > 0)
                    {
                        bool known = false;
                        for (const int3& o : risers) known |= math::lengthsq(float2((q - o).xz())) < 100.0f;
                        if (!known) risers.push_back(q);
                    }
                    open++; break; }
            }
        }
        // Ein kleines Nest hat nur wenige Gang-Enden, das Graben kommt erst mit dem Nest in Schwung (Rasse und Deneubourg 2001: logistisches Wachstum)
        const int want = (int)math::ceil(math::min(1.0f + p.galleryOpen, 1.0f + (float)count / math::max(1.0f, p.galleryNest)));
        Random rng(math::hash(uint2((uint)tick, seed ^ 0x9a11u)) | 1u);
        // In jeder Tiefe beginnen Gänge, nach unten hin seltener, unabhängig davon, wie viel dort schon gegraben ist
        float sum = 0.0f;
        for (size_t l = 0; l < levels.size(); l++) if (!levels[l].empty()) sum += math::exp(-(float)l * 10.0f / math::max(1.0f, p.galleryHigh));
        if (sum <= 0.0f) return;
        // Weitere Eingänge kommen nach und nach dazu (Leckie 2025, 200 Tiere: 3 bis 4 nach einem Tag, 8 nach sieben): ein flacher Gang steigt schräg auf
        const int entrances = (int)math::min(8.0f, 1.0f + p.galleryUp);
        if (p.entranceWide > 0.0f) WidenDoors(doors);
        if (entrancesMissing != nullptr) *entrancesMissing = math::max(0, entrances - (int)doors.size());
        // Fehlen mehrere, steigen zwei zugleich auf: sonst hält ein steckengebliebener Aufstieg alle weiteren tagelang auf
        bool started = false;
        for (int t = 0; t < 60 && !started && (int)risers.size() < math::min(2, entrances - (int)doors.size()); t++)
        {
            const std::vector<int>& from = levels[(size_t)rng.NextInt(0, math::min((int)levels.size(), 1 + (int)(p.entranceDepth / 10.0f)))];
            if (from.empty()) continue;
            const int3 q = grid.Coord(from[(size_t)rng.NextInt(0, (int)from.size())]);
            const int f = rng.NextInt(0, 4);
            const int3 d = int3(f == 0 ? 1 : f == 1 ? -1 : 0, 1, f == 2 ? 1 : f == 3 ? -1 : 0), w = q + int3(d.x, 0, d.z);
            if (!grid.InBounds(w) || cells[grid.Index(w)] != CellType::Soil || exitMark[grid.Index(w)] != 0 || !Passable(q)) continue;
            int3 c = w;
            bool fine = true;
            while (fine && c.y < initialHeight[grid.Column(c)] - 1)
            {
                c = c + d;
                fine = grid.InBounds(c) && grid.WallDist(c.x, c.z) >= 6 && cells[grid.Index(c)] == CellType::Soil && !SoilWater::InWetZone(grid, wetZone, c);
            }
            if (!fine || heightMap[grid.Column(c)] > initialHeight[grid.Column(c)] + 10) continue; // dort liegt etwas im Weg, durch eine Lage Krümel kommt sie
            for (const int3& o : doors) fine &= math::length(float2((c - o).xz())) >= p.entranceApart;
            for (const int3& o : risers) fine &= math::length(float2((c - o).xz())) >= p.entranceApart;
            if (!fine) continue;
            exitMark[grid.Index(w)] = (byte)((AntUtil::DirIndex(d) + 1) | (7 << 5));
            digPher[grid.Index(q)] = math::max(digPher[grid.Index(q)], 12.0f);
            pherBlock[grid.Index(q) / PherBlock] = 1;
            started = true;
        }
        if (digDemand <= p.galleryDemand) return; // fast fertig: nur noch Eingänge
        for (int t = 0; t < 200 && (open < want || (!deep && deepen > 0.0f)); t++)
        {
            const bool down = !deep && deepen > 0.0f; // das Nest soll noch tiefer werden: am tiefsten Ende geht es schräg hinab
            size_t l = levels.size() - 1;
            if (down && t >= 60) l -= (size_t)rng.NextInt(0, math::min((int)levels.size(), 3)); // ganz unten ist es zu eng (ein Spalt, nachgerutscht): etwas weiter oben neu ansetzen
            if (!down)
            {
                float pick = rng.NextFloat() * sum;
                for (l = 0; l + 1 < levels.size(); l++)
                {
                    if (levels[l].empty()) continue;
                    pick -= math::exp(-(float)l * 10.0f / math::max(1.0f, p.galleryHigh));
                    if (pick <= 0.0f) break;
                }
            }
            if (levels[l].empty()) continue;
            const int qi = levels[l][(size_t)rng.NextInt(0, (int)levels[l].size())];
            const int3 q = grid.Coord(qi);
            const int f = rng.NextInt(0, 8);
            const int3 d = int3(f == 0 || f == 1 || f == 7 ? 1 : f >= 3 && f <= 5 ? -1 : 0, down ? -1 : 0, f >= 1 && f <= 3 ? 1 : f >= 5 ? -1 : 0);
            // Die erste Zelle braucht eine freie Fläche: schräg beginnt der Gang mit der Zelle dazwischen
            const int3 w = d.x != 0 ? q + int3(d.x, 0, 0) : q + int3(0, 0, d.z), n = w + (d.x != 0 && d.z != 0 ? int3(0, 0, d.z) : int3(d.x, 0, d.z));
            if (!grid.InBounds(w) || !grid.InBounds(n) || cells[grid.Index(w)] != CellType::Soil || cells[grid.Index(n)] != CellType::Soil || exitMark[grid.Index(w)] != 0) continue;
            if (!Passable(q)) continue; // hierher muss eine Ameise passen, sonst bliebe der Anfang liegen
            if (AntUtil::FreeSoil(grid, cells, NativeArray<byte>(), initialHeight, q, d, down ? 3 : (int)p.galleryGap) < (down ? 8 : 12)) continue;
            deep |= down;
            exitMark[grid.Index(w)] = (byte)((AntUtil::DirIndex(d) + 1) | (6 << 5));
            digPher[qi] = math::max(digPher[qi], down ? 14.0f : 5.0f);
            pherBlock[qi / PherBlock] = 1;
            open++;
        }
    }

    void NestFieldJob::Reset(NativeArray<ushort> dist, NativeArray<int> queue, int slot)
    {
        int len = queueLen[slot];
        for (int i = 0; i < len; i++) dist[queue[i]] = AntSystem::Far;
        queueLen[slot] = 0;
    }

    void NestFieldJob::FreePlaces()
    {
        Reset(distFree, queueFree, 6);
        if (!restLoad.IsCreated()) return;
        std::vector<int> seats;
        // Zählen: freie Plätze und Überschuss, dazu die Belegung der Brutkammer.
        float mm = grid.cell * 10.0f, room = 0.0f, chamberRoom = 0.0f, over = 0.0f, broodLoad = 0.0f, broodPlaces = 0.0f;
        auto seat = [&](int qi, int3 q) { return (int)distOut[qi] >= freeDoor && !AntUtil::AtSurface(grid, heightMap, initialHeight, q) && AntUtil::Holds(grid, cells, q); };
        auto inChamber = [&](int qi) { return distRest[qi] == 0 || distBrood[qi] == 0; };
        // Freie Plätze je grobem Block (16 mm): in ein paar einzelne Plätze neben dem Haufen passen nicht alle, die ausweichen
        const int3 wide = grid.size / 16 + 1;
        std::vector<float> wideRoom((size_t)(wide.x * wide.y * wide.z), 0.0f);
        auto wideOf = [&](int3 q) { return (size_t)(q.x / 16 + wide.x * (q.y / 16 + wide.y * (q.z / 16))); };
        float most = 0.0f;
        std::vector<int> air((size_t)restLoad.Length(), 0), spots((size_t)restLoad.Length(), 0); // je 4-mm-Block: Luft und Plätze mit Halt
        for (int i = 0; i < queueLen[0]; i++)
        {
            int qi = queueOut[i];
            int3 q = grid.Coord(qi);
            air[(size_t)crowdGrid.Index(q)]++;
            if (!seat(qi, q)) continue;
            spots[(size_t)crowdGrid.Index(q)]++;
            seats.push_back(qi);
        }
        for (int qi : seats)
        {
            const int k = crowdGrid.Index(grid.Coord(qi));
            const int n = spots[(size_t)k];
            float load = restLoad[k], places = TaskRules::RestPlaces(restRoom * (inChamber(qi) ? 1.0f : restRoomTunnel), restAir, n, air[(size_t)k], mm) / (float)n;
            if (load < 1.0f) { float& r = wideRoom[wideOf(grid.Coord(qi))]; r += (1.0f - load) * places; most = math::max(most, r); }
            if (load < 1.0f) { room += (1.0f - load) * places; if (inChamber(qi)) chamberRoom += (1.0f - load) * places; }
            else over += (load - 1.0f) * places;
            if (distBrood[qi] == 0) { broodLoad += load * places; broodPlaces += places; }
        }
        // Ziele: Plätze mit Halt (Boden, Wand, Decke), wo noch Luft ist. In Gängen nur, wenn die Kammern voll sind.
        bool tunnels = chamberRoom < math::max(5.0f, over);
        const float need = math::min(0.5f * most, 0.5f * over);
        int n = 0;
        for (int qi : seats)
        {
            int3 q = grid.Coord(qi);
            if (wideRoom[wideOf(q)] < need) continue;
            if (n >= queueFree.Length()) break;
            if ((!tunnels && !inChamber(qi)) || restLoad[crowdGrid.Index(q)] > 0.8f || !Passable(q)) continue;
            distFree[qi] = 0;
            queueFree[n++] = qi;
        }
        stats[AntStat::BroodRestFull] = broodPlaces > 0.0f ? (int)(100.0f * broodLoad / broodPlaces) : 0;
        stats[AntStat::BroodRestPlaces] = (int)broodPlaces;
        queueLen[6] = n > 0 ? Bfs(distFree, queueFree, n) : 0;
        stats[AntStat::RestPlaces] = (int)room;
        stats[AntStat::RestOver] = (int)over;
    }

    int NestFieldJob::Seed(int k, NativeArray<ushort> dist, NativeArray<int> queue, int n)
    {
        float4 ch = chambers[k];
        float4 sh = shapes[k];
        int3 lo, hi;
        ChamberUtil::Bounds(grid, ch, sh, lo, hi);
        for (int z = lo.z; z <= hi.z; z++)
        for (int y = lo.y; y <= hi.y; y++)
        for (int x = lo.x; x <= hi.x; x++)
        {
            int3 q(x, y, z);
            if (!Air(q) || !ChamberUtil::Inside(q, ch, sh)) continue;
            int qi = grid.Index(q);
            if (dist[qi] == 0 || n >= queue.Length()) continue;
            dist[qi] = 0;
            queue[n++] = qi;
        }
        return n;
    }

    int NestFieldJob::Bfs(NativeArray<ushort> dist, NativeArray<int> queue, int n)
    {
        // Ameisen laufen in alle 26 Richtungen, also muss auch der Weg schräge Schritte kennen (sonst gelten Tiere hinter einer
        // schrägen Engstelle als eingeschlossen). Ein schräger Schritt kostet so viel wie der Umweg über die Achsen (2 oder 3):
        // Entfernungen bleiben Zellen entlang der Achsen, Diagonalen zählen nur, wo es keinen geraden Weg gibt.
        // Buckets nach Entfernung (Dial); queue sammelt jede erreichte Zelle genau einmal.
        std::vector<int> bucket[4];
        for (int k = 0; k < n; k++) bucket[0].push_back(queue[k]);
        size_t open = bucket[0].size();
        for (int dq = 0; open > 0 && dq < AntSystem::Far - 3; dq++)
        {
            std::vector<int>& now = bucket[dq & 3];
            for (size_t h = 0; h < now.size(); h++)
            {
                int qi = now[h];
                if (dist[qi] != dq) continue; // inzwischen näher erreicht
                int3 q = grid.Coord(qi);
                // Zu enge Stellen bekommen eine Entfernung, aber kein Weg führt durch sie hindurch.
                if (dq > 0 && !Passable(q)) continue;
                for (int dz = -1; dz <= 1; dz++)
                for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    int cost = math::abs(dx) + math::abs(dy) + math::abs(dz);
                    if (cost == 0) continue;
                    int3 r = q + int3(dx, dy, dz);
                    if (!Inside(r)) continue;
                    int ri = grid.Index(r), d = dq + cost;
                    if (dist[ri] <= d) continue;
                    if (dist[ri] == AntSystem::Far)
                    {
                        if (n >= queue.Length()) continue;
                        queue[n++] = ri;
                    }
                    dist[ri] = (ushort)d;
                    bucket[d & 3].push_back(ri);
                    open++;
                }
            }
            open -= now.size();
            now.clear();
        }
        return n;
    }

    bool NestFieldJob::MakeExit(int k, float4 ch, float4 sh, Random& rng, bool shaft)
    {
        bool frontBack = ch.z <= 2.0f || ch.z >= (float)(grid.size.z - 3);
        bool leftRight = ch.x <= grid.WallLo((int)ch.x) + 2.0f || ch.x >= (float)(grid.WallHi((int)ch.x) - 3);
        // Flache Kammern bekommen manchmal einen Ausgang nach oben: ein weiterer Nesteingang
        // (echte Lasius-Nester haben mehrere Eingänge, das entlastet den Hauptschacht).
        int depth = initialHeight[grid.Column(int3(ch.xyz()))] - (int)ch.y;
        bool upExit = k > 0 && (float)depth <= p.entranceDepth && rng.NextFloat() < p.entranceChance;
        for (int tries = 0; tries < 8; tries++)
        {
            int sx = rng.NextFloat() < 0.5f ? -1 : 1;
            int dy = shaft ? -1 : upExit && tries < 4 ? 1 : rng.NextFloat() < 0.6f ? -1 : 0;
            int3 d;
            // An der Scheibe gehen Ausgänge meist am Glas entlang, aber oft auch weg vom Glas in den Erdblock
            // (echte Nester liegen nur zum kleinen Teil an einer Scheibe).
            bool inward = rng.NextFloat() < 0.4f;
            int inZ = ch.z <= 2.0f ? 1 : -1, inX = ch.x <= 2.0f ? 1 : -1;
            if (frontBack)
            {
                int dx0 = inward && rng.NextFloat() < 0.5f ? 0 : sx;
                d = int3(dx0, dy, inward ? inZ : 0);
            }
            else if (leftRight)
            {
                int dz0 = inward && rng.NextFloat() < 0.5f ? 0 : sx;
                d = int3(inward ? inX : 0, dy, dz0);
            }
            else
            {
                int rx = rng.NextInt(-1, 2);
                int rz = rng.NextInt(-1, 2);
                d = int3(rx, dy, rz);
            }
            float2 out = float2(0.0f, 0.0f);
            if (grid.Round())
            {
                // Rundes Glas: am Glas entlang oder schräg bzw. gerade nach innen, auf die acht Richtungen gerundet
                bool atRim = grid.WallDist((int)ch.x, (int)ch.z) <= 2;
                if (atRim)
                {
                    out = grid.Outward(ch.x, ch.z);
                    float2 dir = float2(-out.y, out.x) * (float)sx;
                    if (inward) dir = rng.NextFloat() < 0.5f ? -out : math::normalize(dir - out);
                    d.x = (int)math::round(dir.x * 1.3f); d.z = (int)math::round(dir.y * 1.3f);
                }
                else { d.x = rng.NextInt(-1, 2); d.z = rng.NextInt(-1, 2); }
            }
            if (d.x == 0 && d.z == 0) d.x = sx;
            // Unterhalb der Kammer nicht zu nah an den Boden
            if (d.y < 0 && ch.y - sh.y < p.bottomMargin + 4.0f) d.y = 0;

            // Vom Rand der Kammer aus: erste Erdzelle in Richtung d (auf Bodenhöhe der Kammer)
            float3 pos = ch.xyz() + float3(0.0f, shaft ? 0.0f : -sh.y * 0.4f, 0.0f);
            if (!grid.Round() && frontBack) pos.z = ch.z <= 2.0f ? 1.0f : (float)grid.size.z - 2.0f;
            if (!grid.Round() && leftRight) pos.x = ch.x <= grid.WallLo((int)ch.x) + 2.0f ? grid.WallLo((int)ch.x) + 1.0f : (float)grid.WallHi((int)ch.x) - 2.0f;
            int3 q = int3(math::round(pos));
            int3 last = q;
            bool found = false;
            for (int s = 0; s < 40; s++)
            {
                q += d;
                if (grid.Round() && q.y >= 0 && q.y < grid.size.y) q = grid.PullIn(math::clamp(q, int3::zero(), grid.size - 1)); // der Rundung folgen
                if (!grid.InBounds(q)) break;
                if (cells[grid.Index(q)] != CellType::Air && (shaft ? grid.InBounds(last) && cells[grid.Index(last)] == CellType::Air : !ChamberUtil::Inside(q, ch, sh))) { found = true; break; }
                last = q;
            }
            if (!found) continue;
            if (shaft)
            {
                // Der Schacht führt den Eingang nach unten weiter: am Kammerboden unter der Stelle, an der man von draußen hereinkommt.
                // Weiter hinten in der Kammer kommen die Gräberinnen kaum vorbei.
                int3 lo, hi;
                ChamberUtil::Bounds(grid, ch, sh, lo, hi);
                ushort near = OrderPath::Far;
                for (int z = lo.z; z <= hi.z; z++) for (int y = lo.y; y <= hi.y; y++) for (int x = lo.x; x <= hi.x; x++)
                {
                    const int3 c = int3(x, y, z);
                    const int ci = grid.Index(c);
                    if (cells[ci] != CellType::Air || distOut[ci] >= near || !ChamberUtil::Inside(c, ch, sh)) continue;
                    near = distOut[ci]; last = c;
                }
                if (near == OrderPath::Far) return false; // Weg nach draußen noch nicht bekannt: später nochmal
                while (last.y > 1 && cells[grid.Index(last + int3(0, -1, 0))] == CellType::Air) last.y--;
                if (last.y > 0) q = last + int3(0, -1, 0);
            }
            int qi = grid.Index(q);
            if (exitMark[qi] != 0) continue;
            int len = math::clamp(p.exitLength, 1, 7);
            exitMark[qi] = (byte)((AntUtil::DirIndex(d) + 1) | ((len - 1) << 5));
            if (shaft) // Mündung 4 bis 5 mm breit: eine einzelne Zelle finden die Gräberinnen im Gedränge oft stundenlang nicht
                for (int oz = -2; oz <= 2; oz++)
                for (int ox = -2; ox <= 2; ox++)
                {
                    int3 m = q + int3(ox, 0, oz);
                    if (ox * ox + oz * oz > 5 || !grid.InBounds(m) || !grid.InBounds(m + int3(0, 1, 0))) continue;
                    if (cells[grid.Index(m)] == CellType::Air) m.y--;                                        // der Boden ist gewölbt
                    else if (cells[grid.Index(m + int3(0, 1, 0))] != CellType::Air) m.y++;
                    if (!grid.InBounds(m) || !grid.InBounds(m + int3(0, 1, 0)) || cells[grid.Index(m)] != CellType::Soil ||
                        cells[grid.Index(m + int3(0, 1, 0))] != CellType::Air) continue;
                    const int mi = grid.Index(m), up = grid.Index(m + int3(0, 1, 0));
                    if (exitMark[mi] == 0) exitMark[mi] = (byte)(AntUtil::DirIndex(d) + 1);
                    digPher[up] = math::max(digPher[up], 3.0f);
                    pherBlock[up / PherBlock] = 1;
                }
            if (grid.InBounds(last))
            {
                digPher[grid.Index(last)] = math::max(digPher[grid.Index(last)], 3.0f);
                pherBlock[grid.Index(last) / PherBlock] = 1;
            }
            return true;
        }
        return false;
    }

    // ======================================================================== CrowdCountJob

    void CrowdCountJob::Execute()
    {
        int n = ants.Length();
        bool track = touched.IsCreated() && touched.Length() == n;
        if (fullClear || !track) crowd.Clear();
        else
            for (int i = 0; i < n; i++)
            {
                int k = touched[i];
                if (k >= 0) crowd[k] = 0;
            }
        for (int i = 0; i < n; i++)
        {
            byte s = ants[i].state;
            if (all ? s == AntState::Unborn : s != AntState::Explore && s != AntState::Carry) { if (track) touched[i] = -1; continue; }
            int k = crowdGrid.Index(ants[i].cell);
            crowd[k] = crowd[k] + 1;
            if (track) touched[i] = k;
        }
    }

    // ======================================================================== NestVolumeJob

    void NestVolumeJob::Execute()
    {
        int volume = 0, maxDepth = 0;
        const int sx = grid.size.x, sy = grid.size.y;
        const byte* c = cells.data;
        // je Säule nur bis zur ursprünglichen Höhe laufen (darüber zählt nichts); die obersten 2 mm zählen
        // nicht (Unebenheiten der Oberfläche). Gleiches Ergebnis wie die volle Schleife über alle Zellen.
        // Zeilenweise (so liegt es im Speicher), volle Erde wird je 8 Zellen auf einmal übersprungen.
        // Mit zwei Gläsern jedes Stück für sich, sonst bestimmt die hohe Säule in der Lücke die Grenze für alle.
        const int cuts[4] = {0, grid.Connected() ? grid.gapLo : sx, grid.Connected() ? grid.gapHi : sx, sx};
        std::mutex m; // Summe und Maximum: Reihenfolge egal
        auto part = [&](int z0, int z1)
        {
            int vol = 0, deep = 0;
            for (int z = z0; z < z1; z++)
            for (int k = 0; k < 3; k++)
            {
                const int x0 = cuts[k], x1 = cuts[k + 1];
                const int* ih = &initialHeight.data[sx * z];
                int top = 0;
                for (int x = x0; x < x1; x++) top = math::max(top, ih[x] - 2);
                top = math::min(top, sy);
                for (int y = 0; y < top; y++)
                {
                    const byte* row = c + (size_t)sx * (y + (size_t)sy * z);
                    for (int x = x0; x < x1;)
                    {
                        if (x + 8 <= x1 && !SoilUtil::AnyAir8(row + x)) { x += 8; continue; }
                        for (int e = math::min(x + 8, x1); x < e; x++)
                        {
                            if (row[x] != CellType::Air || y >= ih[x] - 2) continue;
                            vol++;
                            deep = math::max(deep, ih[x] - y);
                        }
                    }
                }
            }
            std::lock_guard<std::mutex> lock(m);
            volume += vol;
            maxDepth = math::max(maxDepth, deep);
        };
        if (Jobs::Parallel) Jobs::ParallelFor(grid.size.z, 8, part);
        else part(0, grid.size.z);
        stats[AntStat::NestVolume] = volume;
        stats[AntStat::MaxDepth] = maxDepth;
    }

    // ======================================================================== PheromoneDecayJob

    void PheromoneDecayJob::Execute(int k)
    {
        if (block[k] == 0) return;
        bool any = false;
        for (int i = k * PherBlock, e = math::min(i + PherBlock, digPher.Length()); i < e; i++)
        {
            float d = digPher[i] * digFactor;
            float t = trailPher[i] * trailFactor;
            float b = buildPher[i] * buildFactor;
            digPher[i] = d = d < 0.001f ? 0.0f : d;
            trailPher[i] = t = t < 0.001f ? 0.0f : t;
            buildPher[i] = b = b < 0.001f ? 0.0f : b;
            any |= (d != 0.0f) | (t != 0.0f) | (b != 0.0f);
        }
        block[k] = any ? 1 : 0;
    }
}
