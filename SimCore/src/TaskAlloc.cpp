// Arbeitsteilung (Paket B): Reize je Zone nachführen. Erklärung siehe TaskAlloc.h.
#include <algorithm>
#include <vector>
#include "antsim/TaskAlloc.h"
#include "antsim/AntBio.h"
#include "antsim/AntJobs.h"
#include "antsim/Nutrition.h"
#include "antsim/Foraging.h"

#include "antsim/Habitat.h"
#include "antsim/AntOrders.h"

namespace AntSim
{
    byte TaskRules::Doing(const Ant& a, const AntTask& tk, const AntOrder* order, const ForagerMind* mind, const NativeArray<ForageSource>& sources, byte foodRole)
    {
        if (order != nullptr)
            switch (order->kind)
            {
                case OrderKind::Tend: case OrderKind::Beetle: return Task::Aphids;
                case OrderKind::WasteCarry: return Task::Haul;
                case OrderKind::Guard: return Task::Guard;
                case OrderKind::BroodClean:
                case OrderKind::QueenCare: return Task::BroodCare;
                default: break;
            }
        if (a.state == AntState::Carry || a.state == AntState::CorpseCarry) return Task::Haul;
        if (a.state == AntState::BroodCarry) return Task::BroodMove;
        if (a.state == AntState::Forage && mind != nullptr)
        {
            if (mind->want == ForageSource::Water) return Task::Water;
            if (mind->source >= 0 && mind->source < sources.Length() && sources[mind->source].plant != 0) return Task::Aphids;
        }
        if (foodRole == FoodRole::Groomer) return Task::Groom;
        return tk.task;
    }

    void TaskZoneJob::Execute()
    {
        int nz = zones.Count();
        const int T = Task::Count;
        // Bedarf je Zone und Aufgabe (0..1) und Summe der Effizienzen der Arbeitenden
        NativeArray<float> need(nz * T);
        NativeArray<float> work(nz * T);
        NativeArray<int> antsIn(nz);
        std::fill_n(huddle.data, huddle.Length(), 0);
        for (int t = 0; t < taskCount.Length(); t++) taskCount[t] = 0;

        int pk = math::clamp(pupaChamber, 0, chambers.Length() - 1);
        for (int b = 0; b < brood.Length(); b++)
        {
            Brood br = brood[b];
            if (br.stage == Brood::None || br.carrier > 0) continue;
            int z = zones.Index(br.cell);
            stimOn[z] = 1;
            br.care += dt;
            brood[b] = br;
            need[z * T + Task::BroodCare] += s.broodNeed * math::saturate(br.care / math::max(1.0f, s.broodCareTime));
            if (br.stage == Brood::Larva) 
            {
                // Hungrige Larven betteln, satte nicht (Doc: Hungerstand der Larven in Reichweite)
                float f = b < larvaFood.Length() ? larvaFood[b] : 0.4f;
                need[z * T + Task::FeedLarvae] += s.larvaNeed * math::saturate((s.larvaBeg - f) / math::max(0.01f, s.larvaBeg));
            }
            if (br.stage == Brood::Pupa)
            {
                if (br.age >= 0.9f * p.pupaSeconds) need[z * T + Task::HatchHelp] += 0.5f;
            }
            // Wärme oder Feuchte passt am Platz nicht (die passende Kammer wählt NestFieldJob)
            if (TaskRules::BroodMisplaced(br, larvaWarm, p, chambers, shapes, pk)) need[z * T + Task::BroodMove] += 0.25f;
        }
        // Leichen und Abfall vergibt Paket K als Auftrag, den Aushub tragen die Gräberinnen: Haul hat keinen eigenen Bedarf,
        // wird aber gezählt (TaskRules::Doing).
        if (queenFed.IsCreated())
        {
            bool eats = food.Length() > 0 && ants[0].state == AntState::Queen && food[0].role == FoodRole::Receiver;
            queenFed[0] = eats ? 0.0f : queenFed[0] + dt;
        }

        int alive = 0;
        for (int i = 0; i < ants.Length(); i++)
        {
            Ant a = ants[i];
            if (a.state == AntState::Unborn || !grid.InBounds(a.cell)) continue;
            int z = zones.Index(a.cell);
            stimOn[z] = 1;
            if (a.state == AntState::Queen)
            { 
                // Zeit seit ihrer letzten Fütterung
                need[z * T + Task::QueenCare] = queenFed.IsCreated() ? 0.4f + 0.6f * math::saturate(queenFed[0] / math::max(1.0f, s.queenCareSeconds)) : 1.0f;
                continue;
            }
            alive++;
            // Enge = Begegnungen: nur wache Tiere zählen (Schlafende im Haufen laufen niemandem über den Weg)
            // Wer draußen vor dem vollen Nest wartet, macht es drinnen nicht enger
            bool waitsOut = a.state == AntState::Rest && AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell);
            if (!(i < tasks.Length() && tasks[i].asleep != 0) && !waitsOut) antsIn[z] = antsIn[z] + 1;
            if (foodOn != 0 && i < food.Length() && cropCapacity > 0.0f)
            {
                float sz = a.size > 0.0f ? a.size : 1.0f;
                // Futter weitergeben: heimgekehrte Sammlerinnen mit vollem Kropf rufen Abnehmerinnen (im Nest, nicht draußen)
                bool home = i < tasks.Length() && tasks[i].outT < 60.0f * s.relayMinutes * math::max(1.0f, lapse) &&
                            !AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell);
                if (home && food[i].crop >= 0.6f * cropCapacity * sz * sz * sz) need[z * T + Task::FoodRelay] += 1.0f;
            }
            AntTask tk = i < tasks.Length() ? tasks[i] : AntTask{};
            // Ruhegruppe: alle Ruhenden ohne Aufgabe zählen als Nachbarin (Depickère: jede Nachbarin in Fühlerreichweite)
            if (a.state == AntState::Rest && tk.task == Task::Rest) { int h = crowdGrid.Index(a.cell); huddle[h] = huddle[h] + 1; }
            if (tk.asleep == 1) taskCount[Task::Asleep]++;
            byte doing = TaskRules::Doing(a, tk, i < orders.Length() ? &orders[i] : nullptr, i < minds.Length() ? &minds[i] : nullptr, sources, i < food.Length() ? food[i].role : FoodRole::None);
            taskCount[doing]++;
            if (tk.task != Task::Rest)
            {
                // Gräberinnen/Bauende zählen dort, wo sie angefangen haben (ihre Grabstelle), nicht unterwegs
                bool site = tk.task == Task::Dig || tk.task == Task::Haul || tk.task == Task::Build;
                int zz = TaskRules::ColonyTask(tk.task) ? 0 : (site && tk.zone < nz ? (int)tk.zone : z);
                work[zz * T + tk.task] += TaskRules::Efficiency(s, seed, i, tk.task);
            }
        }

        // Wie voll sind die Ruheplätze? Halt geben nur Boden, Wand und Decke, darüber höchstens eine zweite Lage Tiere.
        if (restLoad.IsCreated() && s.restRoom > 0.0f)
        {
            const int C = CrowdGrid::Cell;
            std::fill_n(restLoad.data, restLoad.Length(), 0.0f);
            std::vector<int3> blocks; // belegte 4-mm-Blöcke, jeder einmal
            for (int i = 0; i < ants.Length(); i++)
            {
                const Ant& a = ants[i];
                if ((a.state != AntState::Rest && a.state != AntState::Queen) || !grid.InBounds(a.cell)) continue;
                int k = crowdGrid.Index(a.cell);
                if (restLoad[k] == 0.0f) blocks.push_back(a.cell / C);
                restLoad[k] = restLoad[k] + (a.state == AntState::Queen ? 4.0f : 1.0f); // die Königin braucht mehr Platz
            }
            int waiting = 0;
            if (waitMap.IsCreated()) std::fill_n(waitMap.data, waitMap.Length(), 0);
            for (int i = 1; i < ants.Length(); i++)
            {
                const int3 at = ants[i].cell;
                // Auch wer ohne Aufgabe schon auf dem Heimweg ist, will hinein: Zählt sie nicht mit, laufen alle zugleich auf wenige freie Plätze los
                const bool idle = ants[i].state == AntState::Explore && i < tasks.Length() && tasks[i].task == Task::Rest;
                if ((ants[i].state != AntState::Rest && !idle) || !grid.InBounds(at) || !AntUtil::AtSurface(grid, heightMap, initialHeight, at)) continue;
                waiting++;
                if (idle || !waitMap.IsCreated()) continue;
                for (int dz = -C; dz <= C; dz += C)
                for (int dx = -C; dx <= C; dx += C)
                {
                    const int3 q((at.x + dx) / C * C, at.y, (at.z + dz) / C * C);
                    if (at.x + dx >= 0 && at.z + dz >= 0 && grid.InBounds(q)) waitMap[grid.Column(q)] = waitMap[grid.Column(q)] + 1;
                }
            }
            stats[AntStat::RestWaiting] = waiting;
            const float tight = TaskRules::Tight(s, waiting, (int)ants.Length()), room = s.restRoom * tight, airRoom = s.restAir * tight;
            // Plätze je belegtem Block zählen (jeder für sich, darum auf alle Kerne verteilt)
            auto places = [&](int begin, int end) {
                const int sx = grid.size.x, sxy = grid.size.x * grid.size.y;
                for (int bi = begin; bi < end; bi++)
                {
                    const int3 lo = blocks[(size_t)bi] * C;
                    int k = crowdGrid.Index(lo);
                    int spots = 0, air = 0;
                    bool chamber = false;
                    // Block mit allen Nachbarn sicher im Raster (ohne Schlauch): AntUtil::Holds ohne Rand-Prüfungen, gleiches Ergebnis
                    const bool inner = !grid.Connected() && grid.Clear(lo + int3(1, 1, 1), 3);
                    for (int dz = 0; dz < C; dz++)
                    for (int dy = 0; dy < C; dy++)
                    for (int dx = 0; dx < C; dx++)
                    {
                        int3 q = lo + int3(dx, dy, dz);
                        if (!inner && !grid.InBounds(q)) continue;
                        const int qi = grid.Index(q);
                        if (cells[qi] != CellType::Air) continue;
                        air++;
                        if (distRest[qi] == 0 || distBrood[qi] == 0) chamber = true;
                        if (inner)
                        {
                            const byte* m = cells.data + qi;
                            if (m[1] != CellType::Air || m[-1] != CellType::Air || m[sx] != CellType::Air || m[-sx] != CellType::Air ||
                                m[sxy] != CellType::Air || m[-sxy] != CellType::Air) spots++;
                        }
                        else if (AntUtil::Holds(grid, cells, q)) spots++;
                    }
                    float mm = grid.cell * 10.0f;
                    restLoad[k] = restLoad[k] / TaskRules::RestPlaces(room * (chamber ? 1.0f : s.restRoomTunnel), airRoom, spots, air, mm);
                }
            };
            if (Jobs::Parallel && blocks.size() >= 64) Jobs::ParallelFor((int)blocks.size(), 16, places);
            else places(0, (int)blocks.size());
        }

        // Plätze der ruhenden Sammlerinnen, damit sie sich in kleinen Gruppen zusammensetzen (Depickère 2004)
        if (foragerRest.IsCreated())
        {
            int n = 0, room = foragerRest.Length() - 1;
            for (int i = 1; i < ants.Length() && i < tasks.Length() && n < room; i++)
            {
                const Ant& a = ants[i];
                if (a.state != AntState::Rest || tasks[i].task != Task::Rest || !TaskRules::RestsAsForager(s, tasks[i]) ||
                    !grid.InBounds(a.cell) || AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) continue;
                foragerRest[++n] = int4(a.cell.x, a.cell.y, a.cell.z, 0);
            }
            // Gruppen (Abstand bis 3 Zellen, Kette) und ihre Größe in w
            std::vector<int> group((size_t)n + 1, 0), stack;
            for (int u = 1; u <= n; u++)
            {
                if (group[u] != 0) continue;
                group[u] = u; stack.assign(1, u);
                for (size_t h = 0; h < stack.size(); h++)
                {
                    int4 p = foragerRest[stack[h]];
                    for (int v = 1; v <= n; v++)
                    {
                        if (group[v] != 0) continue;
                        int4 q = foragerRest[v];
                        int x = p.x - q.x, y = p.y - q.y, z = p.z - q.z;
                        if (x * x + y * y + z * z > 9) continue;
                        group[v] = u; stack.push_back(v);
                    }
                }
                for (int v : stack) { int4 p = foragerRest[v]; p.w = (int)stack.size(); foragerRest[v] = p; }
            }
            foragerRest[0] = int4(n, 0, 0, 0);
        }

        // Graben: Bedarf aus Enge (Begegnungen) und frischen Grabstellen, nur solange das Nest Platz braucht.
        // Bauen: frisch abgelegte Krümel draußen.
        stimOn[0] = 1;
        for (int z = 0; z < nz; z++)
        {
            // Ruhige Zone (niemand da, kein Reiz, nichts frisch gegraben): Bedarf und Reiz bleiben 0
            if (stimOn[z] == 0 && zoneDig[z] == 0.0f && zoneBuild[z] == 0.0f) continue;
            stimOn[z] = 1;
            // Gedränge ruft wenige, frische Grabstellen (Grabduft) rufen weitere: das Graben schaukelt sich auf
            // Enge wächst mit der Zahl der Tiere in der Zone (Begegnungen je Zeit), nicht gekappt bei einer Handvoll:
            // so gräbt eine wachsende Kolonie laufend nach (etwa 1 von 10 im Gedränge)
            float dig = grid.Zone((float)zones.CenterX(z)) == 2 ? digDemand2 : digDemand;
            float crowdNeed = math::min(antsIn[z] / s.crowdPerNeed, s.crowdNeedMax) * dig;
            float fresh = math::saturate(zoneDig[z] / math::max(0.1f, s.digFreshLoads));
            need[z * T + Task::Dig] = (1.0f - s.digFreshShare) * crowdNeed + s.digFreshShare * math::saturate(4.0f * dig) * fresh;
            need[z * T + Task::Build] = math::saturate(zoneBuild[z] / 10.0f);
        }

        // Kolonie-Aufgaben (Zone 0): Bedarf so bemessen, dass im Gleichgewicht etwa der gewünschte Anteil arbeitet
        // (Gleichgewicht: stimGrow · Bedarf = stimWork · Summe Effizienz).
        float nCol = (float)math::max(1, alive);
        float gw = s.stimWork / math::max(1e-6f, s.stimGrow);
        float exciteN = excite / (excite + 5.0f); // Heimkehrten (Zähler) → 0..1
        float extraF = colonyNeed.IsCreated() && colonyNeed.Length() > Task::Forage ? colonyNeed[Task::Forage] : 0.0f;
        need[Task::Forage] = gw * nCol * (s.forageShare + s.forageHunger * hunger + 0.1f * exciteN + extraF);
        need[Task::Scout] = gw * nCol * (s.scoutShare * (1.0f + 2.0f * hunger));
        if (colonyNeed.IsCreated())
        {
            if (colonyNeed.Length() > Task::Aphids) need[Task::Aphids] = gw * nCol * colonyNeed[Task::Aphids];
            if (colonyNeed.Length() > Task::Water) need[Task::Water] = gw * nCol * colonyNeed[Task::Water];
        }

        for (int z = 0; z < nz; z++)
        {
        if (stimOn[z] == 0) continue;
        bool any = false;
        for (int t = 1; t < T; t++)
        {
            int k = z * T + t;
            if (need[k] <= 0.0f && stim[k] == 0.0f) continue; // bliebe 0
            float sNow = stim[k] + (s.stimGrow * need[k] - s.stimWork * work[k]) * dt;
            if (t == Task::FoodRelay) sNow = need[k]; // Kontakt mit der Vollen: wirkt sofort, bleibt nicht (sie läuft in Sekunden vorbei)
            if (t == Task::BroodMove) sNow = need[k]; // liegt vor ihr: wirkt sofort
            // Ohne Bedarf verfliegt der Reiz (kein Gedächtnis für alte Aufgaben)
            if (need[k] <= 0.0f) sNow -= s.stimGrow * dt;
            stim[k] = math::clamp(sNow, 0.0f, 1.0f);
            any |= stim[k] != 0.0f;
        }
        stimOn[z] = any ? 1 : 0;
        }
        for (int z = 0; z < nz; z++) { zoneDig[z] = zoneDig[z] * digFade; zoneBuild[z] = zoneBuild[z] * buildFade; }
        int awake = 0;
        for (int i = 1; i < ants.Length() && i < tasks.Length(); i++)
            if (ants[i].state == AntState::Rest && tasks[i].asleep == 0) awake++;
        if (stats.IsCreated()) stats[AntStat::Awake] = awake;
        need.Dispose(); work.Dispose(); antsIn.Dispose();
    }
}

namespace AntSim
{
    // ======================================================================== Entscheidung je Ameise (Teil von AntDecideJob)

    void AntDecideJob::ChooseTask(Ant& a, int i, bool callow)
    {
        if (!tasks.IsCreated() || i >= tasks.Length()) return;
        AntTask tk = tasks[i];
        tk.since += dt;
        tk.outT = a.state == AntState::Forage ? 0.0f : math::min(tk.outT + dt * lapse, 1e9f);
        // Rückkehr: Sammlerinnen und Gräberinnen, die wieder ruhen, haben ihre Aufgabe beendet
        bool outsideJob = tk.task == Task::Dig || tk.task == Task::Haul || tk.task == Task::Build || TaskRules::ColonyTask(tk.task);
        if (a.state == AntState::Rest && outsideJob) { tk.task = Task::Rest; tk.since = 0.0f; }
        if (a.state != AntState::Rest) tk.asleep = 0;
        // Innendienst-Aufgaben gelten nur, solange sie im Nest ruhend/pflegend unterwegs ist
        // (wer gerade Brut trägt, behält die Aufgabe Umtragen und holt danach das nächste Stück)
        bool hauling = tk.task == Task::BroodMove && a.state == AntState::BroodCarry;
        if (a.state != AntState::Rest && !hauling && !outsideJob && tk.task != Task::Rest && TaskRules::Mine(tk.task)) { tk.task = Task::Rest; tk.since = 0.0f; }

        int every = math::max(1, (int)math::round(ts.checkSeconds / math::max(1e-4f, dt)));
        if ((tick + i) % every != 0) { tasks[i] = tk; return; }
        float checkSec = every * dt;

        // Alter der Rolle (jüngste 25 % = Ammen, auch wenn alle Tiere alt sind), sonst Kolonietage
        float ageD = roleAge != 0 ? TaskRules::RoleDays(p, a.age) : bio.IsCreated() && i < bio.Length() ? bio[i].ageDays : a.age / 40.0f;
        int ci = grid.Index(a.cell);
        int z = zones.Index(a.cell);
        const int T = Task::Count;

        // Vorrang (Doc): Flucht/Alarm macht Paket K vor diesem Aufruf; dann eigener Hunger oder Durst, dann Kälte (unter
        // coldCluster keine Aufgaben, die Ameisen sammeln sich zur Traube in der Tiefe), erst dann Aufgaben.
        float3 cool;
        bool hot = IsHot(a.cell, cool); // Flucht vor Hitze (AntJobs, Decide) geht allem vor
        if (hot || (forage.on != 0 && i < forage.minds.Length() && forage.minds[i].called != 0)) tk.asleep = 0; // eine Finderin rüttelt sie wach
        bool cold = IsCold(a.cell) || hot;
        float fill = CropFill(i, a);
        bool hungry = foodOn != 0 && i < food.Length() &&
                      (NutritionJob::Hunger(food[i]) > ts.hungerStop || (bio.IsCreated() && i < bio.Length() && bio[i].water < ts.thirstStop));
        if ((cold || hungry) && tk.task != Task::Rest && TaskRules::Mine(tk.task) && !TaskRules::ColonyTask(tk.task))
        {
            tk.task = Task::Rest; tk.since = 0.0f;
            if (a.state == AntState::Explore) a.state = AntState::Rest;
        }

        const bool lazy = TaskRules::DiligenceRank(seed, i) < lazyShare;
        const float dil = TaskRules::Diligence(ts, seed, i);
        // Wachheit: Fleißige schlafen kürzer und bleiben länger wach, im Dunkeln alle umgekehrt, in ungewohnter Umgebung sind alle munterer
        // In einer großen Ruhegruppe bleiben Faule liegen, aus einer kleinen ziehen sie weiter wie alle: sonst zerfällt der Haufen
        const bool settled = lazy && huddle.IsCreated() && huddle[crowdGrid.Index(a.cell)] > 6;
        const float lively = (settled ? ts.lazyAwake : 1.0f) * dil * math::lerp(ts.nightWake, 1.0f, forage.light) * (1.0f + ts.unrestWake * forage.unrest);
        // Aufhören: feste Rate, oder sofort, wenn der Reiz am Ort weg ist
        if (tk.task != Task::Rest && TaskRules::Mine(tk.task))
        {
            float S = taskStim[(TaskRules::ColonyTask(tk.task) ? 0 : z) * T + tk.task];
            bool here = !TaskRules::ColonyTask(tk.task) && a.state == AntState::Rest; // Innendienst-Aufgabe am Ort
            // Abnehmerin mit Futter trägt es zur Brut, auch wenn die Volle weg ist; zum Larvenfüttern braucht es Futter
            if (tk.task == Task::FoodRelay && fill >= ts.relayEmpty && distBrood[ci] != 0 && distBrood[ci] != Far) S = 1.0f;
            if (tk.task == Task::FeedLarvae && !HasFood(i, fill)) S = 0.0f;
            // Umtragen: solange am alten Platz noch Brut liegt, geht sie zurück, auch wenn hier (in der neuen Kammer) nichts falsch liegt
            if (tk.task == Task::BroodMove && strays != 0 && distStray[ci] != Far) S = 1.0f;
            // Durst (Paket C): wer gräbt und durstig ist, hört auf, sobald sie nichts trägt, und geht trinken
            bool thirsty = forage.on != 0 && forage.s.seekWater && bio.IsCreated() && bio[i].water < forage.s.thirst && a.state == AntState::Explore;
            if (thirsty || a.rng.NextFloat() < 1.0f - math::exp(-ts.stopRate * (tk.task == Task::Dig || TaskRules::ColonyTask(tk.task) ? 1.0f : 1.0f / dil) * checkSec) || (here && S <= 0.001f))
            {
                tk.task = Task::Rest; tk.since = 0.0f;
                if (a.state == AntState::Explore) a.state = AntState::Rest;
            }
        }
        // Durst draußen (Paket C): wer ohne Aufgabe draußen herumläuft (Heimweg nach dem Ablegen oder nach einer
        // erfolglosen Suche) und durstig wird, geht zur Wasserschale statt draußen zu vertrocknen
        if (forage.on != 0 && forage.s.seekWater && bio.IsCreated() && bio[i].water < forage.s.thirst && tk.task == Task::Rest &&
            (a.state == AntState::Explore || a.state == AntState::Rest) && AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell))
        {
            forage.Begin(a, i);
            tk.task = Task::Scout; tk.since = 0.0f;
        }

        // Bauen (Khuong 2016): Den Reiz (frische Krümel) spürt man nur draußen. Eine Gräberin, die gerade abgelegt hat, prüft ihn dort.
        if (!cold && tk.task == Task::Dig && a.state == AntState::Explore && AtSurface(a.cell))
        {
            float S = taskStim[z * T + Task::Build];
            if (S > 0.0f && a.rng.NextFloat() < 1.0f - math::exp(-ts.buildEager * ts.startRate * checkSec * TaskRules::StartChance(S, TaskRules::Threshold(ts, seed, i, Task::Build, ageD, a.size), ts.steepness)))
            { tk.task = Task::Build; tk.since = 0.0f; tk.zone = (ushort)math::min(z, 65535); }
        }

        if (a.state == AntState::Rest && tk.task == Task::Rest)
        {
            int n = huddle.IsCreated() ? math::max(0, huddle[crowdGrid.Index(a.cell)] - 1) : 0;
            bool forager = ageD >= ts.foragerDays;       // darf draußen arbeiten (Alter)
            bool restForager = TaskRules::RestsAsForager(ts, tk); // ruht wie eine Sammlerin
            if (tk.asleep != 0)
            {
                // Ruhegruppe verlassen: je mehr Nachbarinnen, desto seltener (Depickère 2004)
                // Innendienst: kleine Gruppen lösen sich leicht auf, große halten. So bleibt am Ende ein Haufen übrig
                const float hold = restForager ? 0.5f * (float)math::min(n, 10) : ts.groupHold * (float)(math::min(n, 15) * math::min(n, 15));
                float leave = (restForager ? ts.leaveForager : ts.leaveInner) / (1.0f + hold);
                if (AtWall(a.cell)) leave /= math::max(1.0f, ts.sleepWall);
                leave *= lively;
                if (a.rng.NextFloat() < leave * checkSec) { tk.asleep = 0; tk.since = 0.0f; } // wach: eine Weile umsehen, Aufgaben prüfen
                else
                {
                    // In der Ruhezeit wechseln kurze Nickerchen und stilles Sitzen. Der Zufall kommt aus Nummer und Zeit statt aus
                    // a.rng: So ändert der Schlaf nur Haltung und Zählung, nicht wer wann aufsteht
                    float span = tk.asleep == 1 ? ts.napSeconds * (AtWall(a.cell) ? math::max(1.0f, ts.sleepWall) : 1.0f) : ts.napGap;
                    float roll = (float)(math::hash(uint3((uint)i, (uint)tick, seed ^ 0x4E41u)) >> 8) / 16777216.0f;
                    if (roll < checkSec / math::max(checkSec, span)) tk.asleep = tk.asleep == 1 ? 2 : 1;
                }
            }
            else if (!callow && !cold)
            {
                // Aufgaben in zufälliger Reihenfolge prüfen; nur Reize, die hier messbar sind
                int start = a.rng.NextInt(1, T);
                // Vor dem überfüllten Nest warten: Drinnen sind genug zum Graben, wer draußen sitzt, drängt nicht auch noch hinein.
                // Der Platz draußen macht sie auch nicht zur Sammlerin.
                bool queued = 2 * restOver > restPlaces && WaitsOutside(a, i, a.cell);
                bool atDoor = distOut[ci] <= 25 && !queued;
                const bool holdsPrey = i < protein.Length() && protein[i] >= PreyPiece;
                const int3 door = queued ? doors.Near(grid, a.cell) : a.cell;
                const int doorZone = queued ? zones.Index(math::clamp(door, int3(0, 0, 0), grid.size - 1)) : z, deepZone = queued ? zones.Index(math::clamp(door - int3(0, TaskZones::Cell, 0), int3(0, 0, 0), grid.size - 1)) : z;
                for (int k = 0; k < T - 1; k++)
                {
                    int t = 1 + (start - 1 + k) % (T - 1);
                    if (!TaskRules::Mine(t) || hungry) continue; // hungrig: nur Futtersuche (unten) und Betteln (Ernährung)
                    if (t == Task::FoodRelay && fill >= ts.relayEmpty) continue; // Wunschvolumen schon im Kropf
                    if (t == Task::FeedLarvae && !HasFood(i, fill)) continue;
                    if (t == Task::Dig && queued && digRoom * ts.digShareMax <= ts.digShareMax - ts.waitDig) continue;
                    if ((t == Task::Dig || t == Task::Haul || t == Task::Build) && holdsPrey) continue; // die Kiefer sind voll: erst die Beute abgeben
                    if (t == Task::BroodMove && restForager) continue; // Brut tragen Junge und Mittlere, nicht die Sammlerinnen
                    bool colonyT = TaskRules::ColonyTask(t);
                    // Sammeln/Kundschaften spürt nur, wer nah am Ausgang ist oder schon draußen war (Sammlerin)
                    if (colonyT && !(forager || atDoor)) continue;
                    float S = taskStim[(colonyT ? 0 : z) * T + t];
                    if (t == Task::Dig && queued) S = math::max(S, math::max(taskStim[doorZone * T + t], taskStim[deepZone * T + t])); // sie gräbt nicht hier, sondern am Eingang mit
                    float rate = t == Task::Dig ? ts.digStartRate * math::pow(digBook, ts.digBookStart) : t == Task::FoodRelay ? ts.relayRate : ts.startRate;
                    // Kundschaften/Sammeln mit Paket I: dessen eigene Regel (Hunger, Durst, Eiweiß, Kropf) entscheidet, siehe unten
                    if (forage.on != 0 && (t == Task::Scout || t == Task::Forage)) continue;
                    // Jede hat ihr eigenes Maß, wann das Nest groß genug ist (Doc: Stopp bei 50–80 mm³ je Ameise)
                    if (t == Task::Dig && 1.0f - Demand(a.cell) >= TaskRules::DigSatisfied(ts, seed, i)) continue;
                    if (S <= 0.0f) continue;
                    float th = TaskRules::Threshold(ts, seed, i, t, ageD, a.size);
                    if (!colonyT) th *= HomeFactor(i, a.cell); // Raumtreue: lieber in der eigenen Zone
                    // Startrate je s × S^n/(S^n+θ^n): so bleibt die Antwort langsam genug für ein Gleichgewicht
                    float chance = 1.0f - math::exp(-rate * checkSec * TaskRules::StartChance(S, th, ts.steepness));
                    // Im Zeitraffer fangen je Prüfung höchstens so viele an, wie noch fehlen (sonst graben auf einen Schlag alle)
                    if (t == Task::Dig && digBook > 1.0f) chance = math::min(chance, ts.digShareMax * digRoom);
                    if (t == Task::Dig) chance *= TaskRules::DigAge(ts, ageD) * TaskRules::LazyRate(ts, seed, i, lazyShare, 0.0f);
                    else if (lazy && t != Task::FoodRelay) chance *= ts.lazyWork;
                    if (a.rng.NextFloat() >= chance) continue;
                    tk.task = (byte)t; tk.since = 0.0f; tk.zone = (ushort)math::min(z, 65535);
                    if (t == Task::Dig || t == Task::Haul || t == Task::Build) a.state = AntState::Explore;
                    else if (colonyT)
                    {
                        a.state = AntState::Forage;
                        a.carryTime = 0.0f;
                        a.foodTrip = 0;
                    }
                    break;
                }
                if (tk.task == Task::Rest && forage.on != 0 && (forager || atDoor || forage.minds[i].called != 0 || (forage.s.seekWater && bio[i].water < 0.6f * forage.s.thirst)) && ForageStart(a, i, checkSec))
                {
                    tk.task = (byte)(a.foodKnown != 0 ? Task::Forage : Task::Scout);
                    tk.since = 0.0f;
                }
                // Ungewohnte Umgebung: ohne Aufgabe umherlaufen (endet wie jedes ziellose Laufen mit idleStop). Wer in einer Gruppe sitzt,
                // bleibt: Auch frisch umgesetzte Tiere bilden Ruhehaufen (Depickère 2004)
                if (tk.task == Task::Rest && forage.unrest > 0.01f && n < 2 && a.state == AntState::Rest && !queued && a.rng.NextFloat() < ts.unrestWalk * forage.unrest * checkSec) a.state = AntState::Explore;
                // nichts zu tun: einschlafen, lieber dort, wo schon andere schlafen, und in der eigenen Zone
                if (tk.task == Task::Rest && tk.since >= ts.minAwake * lively && a.rng.NextFloat() < ts.sleepRate * (ts.sleepAlone + (float)math::min(n, 20)) * checkSec / HomeFactor(i, a.cell)) tk.asleep = 1;
            }
            else if (cold && !hot && distBrood[ci] <= 15 && a.rng.NextFloat() < ts.sleepRate * (ts.sleepAlone + (float)math::min(n, 20)) * checkSec) tk.asleep = 1;
        }
        tasks[i] = tk;
    }

    float AntDecideJob::HomeFactor(int i, int3 cell) const
    {
        if (ts.homeDays <= 0.0f || !bio.IsCreated() || i >= bio.Length() || math::all(bio[i].home == int3(0, 0, 0))) return 1.0f;
        float d = math::length(float3(cell - bio[i].home)) / math::max(1.0f, ts.homeRadius);
        return 1.0f + ts.homeTask * math::clamp(d - 1.0f, -1.0f, 1.0f); // Mitte 1 − homeTask, Rand 1, ab zwei Radien 1 + homeTask
    }

    bool AntDecideJob::IsHot(int3 cell, float3& cool) const
    {
        cool = float3::zero();
        if (ts.fleeHeat <= 0.0f || habitat == nullptr) return false;
        const float t = habitat->GroundTemperature(cell);
        if (t <= ts.fleeHeat) return false;
        const int H = Habitat::HeatCell;
        const float3 g = float3(habitat->GroundTemperature(cell + int3(H, 0, 0)) - habitat->GroundTemperature(cell - int3(H, 0, 0)),
                                habitat->GroundTemperature(cell + int3(0, H, 0)) - habitat->GroundTemperature(cell - int3(0, H, 0)),
                                habitat->GroundTemperature(cell + int3(0, 0, H)) - habitat->GroundTemperature(cell - int3(0, 0, H)));
        const float len = math::length(g);
        if (len < 0.1f) return false; // kein spürbares Gefälle auf 2 cm
        cool = g * (-(0.3f + 0.7f * math::saturate((t - ts.fleeHeat) / 3.0f)) / len);
        return true;
    }

    /// Unter coldCluster am Ort der Ameise (Wärmefeld der Umgebung, ohne sie die alte Jahresformel)?
    bool AntDecideJob::IsCold(int3 cell) const
    {
        float t = habitat != nullptr ? habitat->GroundTemperature(cell) : AntUtil::Temperature(p, (float)(initialHeight[grid.Column(cell)] - cell.y), time);
        return t < ts.coldCluster;
    }

    /// Sitzt sie an Wand, Glas oder Decke (nicht nur auf dem Boden)?
    bool AntDecideJob::AtWall(int3 c)
    {
        return !IsAirCell(c + int3(1, 0, 0)) || !IsAirCell(c - int3(1, 0, 0)) || !IsAirCell(c + int3(0, 0, 1)) || !IsAirCell(c - int3(0, 0, 1)) || !IsAirCell(c + int3(0, 1, 0));
    }

    /// Die Königin schläft in kurzen Nickerchen (Cassill 2009). Nur Zustand für die Darstellung: Füttern und Legen laufen weiter.
    void AntDecideJob::QueenSleep(Ant& a, int i, bool moving)
    {
        if (tasksOn == 0 || i >= tasks.Length()) return;
        AntTask tk = tasks[i];
        tk.since += dt;
        if (moving) { if (tk.asleep != 0) { tk.asleep = 0; tk.since = 0.0f; } }
        else if (a.rng.NextFloat() < dt / math::max(1.0f, tk.asleep != 0 ? ts.queenSleep : ts.queenAwake)) { tk.asleep ^= 1; tk.since = 0.0f; }
        tasks[i] = tk;
    }

    /// Hat sie etwas für die Larven (Kropf oder Beute)?
    bool AntDecideJob::HasFood(int i, float fill) const
    {
        // Larven brauchen Eiweiß: mit fester Umgebung füttert nur, wer Beute hat
        if (foodOn != 0 && habitat != nullptr && i < protein.Length()) return protein[i] > 0.0f;
        return foodOn == 0 || fill > 0.05f || (i < protein.Length() && protein[i] > 0.0f);
    }

    bool AntDecideJob::ForageStart(Ant& a, int i, float checkSec)
    {
        ForageView fv = forage; // flache Kopie (gleiche Arrays): nur die Zeitspanne ist die der Prüfung
        fv.dt = checkSec * (forage.minds.IsCreated() ? TaskRules::ForageZeal(ts, seed, i, workers, forage.minds[i].hungerSeen) : 1.0f);
        return fv.Start(a, i, a.age < p.nurseAge);
    }

    NativeArray<ushort> AntDecideJob::TaskField(const Ant& a, int i, NativeArray<ushort> fallback, int ci, bool& homeOverride)
    {
        homeOverride = false;
        AntTask tk = tasks[i];
        if (tk.asleep != 0) { homeOverride = true; return fallback; } // schläft: bleibt liegen
        // Kälte: alle ziehen zur Traube um Königin und Brut in die tiefste Kammer
        if (IsCold(a.cell))
            return distBrood[ci] == Far && doors.second.y >= 0 && grid.Zone((float)a.cell.x) == 2 ? distOut : distBrood; // Zweignest: erst hinaus, dann heim
        switch (tk.task)
        {
            case Task::QueenCare:
                return distBrood;
            case Task::BroodCare:
            case Task::FeedLarvae:
                return larvaWarm != 0 && distPupa[ci] <= 3 ? distPupa : distBrood; // bleibt bei der Brut, bei der sie angefangen hat
            case Task::BroodMove:
                // nach dem Ablegen zurück zur nächsten Brut am falschen Platz (sie pendelt, bis alles umgezogen ist)
                if (strays != 0 && distStray[ci] != Far && distStray[ci] > 2) return distStray;
                homeOverride = true; // schon dort: BroodJob gibt ihr das nächste Stück
                return fallback;
            case Task::HatchHelp:
                return distPupa;
            case Task::FoodRelay:
                // Futter abnehmen: bei der vollen Heimkehrerin stehen bleiben, dann das Futter zur Brut weitertragen
                if (AtSurface(a.cell)) return fallback; // nicht hinausgehen: zurück ins Nest
                if (CropFill(i, a) >= ts.relayEmpty) return distBrood;
                homeOverride = true;
                return fallback;
            case Task::Rest:
                // Innendienst ruht an einem Ort, bei Brut und Königin (ein Haufen statt Brut-, Puppen- und Ruhekammer);
                // Sammlerinnen ruhen in der Ruhekammer nahe dem Ausgang (mehrere kleine Gruppen)
                if (ts.restAtBrood && !TaskRules::RestsAsForager(ts, tk) && distBrood[ci] != Far) return distBrood;
                return fallback;
            default:
                return fallback;
        }
    }
}
