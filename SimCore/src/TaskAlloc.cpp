// Arbeitsteilung (Paket B): Reize je Zone nachführen. Erklärung siehe TaskAlloc.h.
#include "antsim/TaskAlloc.h"
#include "antsim/AntBio.h"
#include "antsim/AntJobs.h"
#include "antsim/Nutrition.h"
#include "antsim/Foraging.h"

namespace AntSim
{
    void TaskZoneJob::Execute()
    {
        int nz = zones.Count();
        const int T = Task::Count;
        // Bedarf je Zone und Aufgabe (0..1) und Summe der Effizienzen der Arbeitenden
        NativeArray<float> need(nz * T);
        NativeArray<float> work(nz * T);
        NativeArray<int> antsIn(nz);
        for (int k = 0; k < huddle.Length(); k++) huddle[k] = 0;
        for (int t = 0; t < taskCount.Length(); t++) taskCount[t] = 0;

        int pk = math::clamp(pupaChamber, 0, chambers.Length() - 1);
        float4 pupaCh = chambers[pk], pupaSh = shapes[pk];
        for (int b = 0; b < brood.Length(); b++)
        {
            Brood br = brood[b];
            if (br.stage == Brood::None || br.carrier > 0) continue;
            int z = zones.Index(br.cell);
            stimOn[z] = 1;
            need[z * T + Task::BroodCare] += 0.1f;
            if (br.stage == Brood::Larva) need[z * T + Task::FeedLarvae] += 0.125f;
            if (br.stage == Brood::Pupa)
            {
                if (br.age >= 0.9f * p.pupaSeconds) need[z * T + Task::HatchHelp] += 0.5f;
                if (pupaCh.w > 0.0f && !ChamberUtil::Inside(br.cell, pupaCh, pupaSh)) need[z * T + Task::BroodMove] += 0.25f;
            }
        }
        // Leichen trägt Paket K hinaus (Abfall); Schutt im Nest räumen die Gräberinnen mit. Haul bleibt ohne eigenen Bedarf.

        int alive = 0;
        for (int i = 0; i < ants.Length(); i++)
        {
            Ant a = ants[i];
            if (a.state == AntState::Unborn || !grid.InBounds(a.cell)) continue;
            int z = zones.Index(a.cell);
            stimOn[z] = 1;
            if (a.state == AntState::Queen) { need[z * T + Task::QueenCare] = 1.0f; continue; }
            alive++;
            // Enge = Begegnungen: nur wache Tiere zählen (Schlafende im Haufen laufen niemandem über den Weg)
            if (!(i < tasks.Length() && tasks[i].asleep != 0)) antsIn[z] = antsIn[z] + 1;
            if (foodOn != 0 && i < food.Length() && cropCapacity > 0.0f)
            {
                float sz = a.size > 0.0f ? a.size : 1.0f;
                // Futter weitergeben: nur heimkehrende Sammlerinnen mit vollem Kropf rufen Abnehmerinnen
                bool returning = a.state == AntState::Forage || (i < tasks.Length() && TaskRules::ColonyTask(tasks[i].task));
                if (returning && food[i].crop >= 0.6f * cropCapacity * sz * sz * sz) need[z * T + Task::FoodRelay] += 0.34f;
            }
            AntTask tk = i < tasks.Length() ? tasks[i] : AntTask{};
            // Ruhegruppe: alle Ruhenden ohne Aufgabe zählen als Nachbarin (Depickère: jede Nachbarin in Fühlerreichweite)
            if (a.state == AntState::Rest && tk.task == Task::Rest) { int h = crowdGrid.Index(a.cell); huddle[h] = huddle[h] + 1; }
            if (tk.asleep != 0) taskCount[Task::Asleep]++;
            taskCount[tk.task]++;
            if (tk.task != Task::Rest)
            {
                // Gräberinnen/Bauende zählen dort, wo sie angefangen haben (ihre Grabstelle), nicht unterwegs
                bool site = tk.task == Task::Dig || tk.task == Task::Haul || tk.task == Task::Build;
                int zz = TaskRules::ColonyTask(tk.task) ? 0 : (site && tk.zone < nz ? (int)tk.zone : z);
                work[zz * T + tk.task] += TaskRules::Efficiency(s, seed, i, tk.task);
            }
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
        if (a.state != AntState::Rest && !outsideJob && tk.task != Task::Rest && TaskRules::Mine(tk.task)) { tk.task = Task::Rest; tk.since = 0.0f; }

        int every = math::max(1, (int)math::round(ts.checkSeconds / math::max(1e-4f, dt)));
        if ((tick + i) % every != 0) { tasks[i] = tk; return; }
        float checkSec = every * dt;

        float ageD = bio.IsCreated() && i < bio.Length() ? bio[i].ageDays : a.age / 40.0f;
        int ci = grid.Index(a.cell);
        int z = zones.Index(a.cell);
        const int T = Task::Count;

        // Aufhören: feste Rate, oder sofort, wenn der Reiz am Ort weg ist
        if (tk.task != Task::Rest && TaskRules::Mine(tk.task))
        {
            float S = taskStim[(TaskRules::ColonyTask(tk.task) ? 0 : z) * T + tk.task];
            bool here = !TaskRules::ColonyTask(tk.task) && a.state == AntState::Rest; // Innendienst-Aufgabe am Ort
            // Durst (Paket C): wer gräbt und durstig ist, hört auf, sobald sie nichts trägt, und geht trinken
            bool thirsty = forage.on != 0 && forage.s.seekWater && bio.IsCreated() && bio[i].water < forage.s.thirst && a.state == AntState::Explore;
            if (thirsty || a.rng.NextFloat() < 1.0f - math::exp(-ts.stopRate * checkSec) || (here && S <= 0.001f))
            {
                tk.task = Task::Rest; tk.since = 0.0f;
                if (a.state == AntState::Explore) a.state = AntState::Rest;
            }
        }

        // Bauen (Khuong 2016): Den Reiz (frische Krümel) spürt man nur draußen. Eine Gräberin, die gerade abgelegt hat, prüft ihn dort.
        if (tk.task == Task::Dig && a.state == AntState::Explore && AtSurface(a.cell))
        {
            float S = taskStim[z * T + Task::Build];
            if (S > 0.0f && a.rng.NextFloat() < 1.0f - math::exp(-ts.startRate * checkSec * TaskRules::StartChance(S, TaskRules::Threshold(ts, seed, i, Task::Build, ageD, a.size), ts.steepness)))
            { tk.task = Task::Build; tk.since = 0.0f; tk.zone = (ushort)math::min(z, 65535); }
        }

        // Vorrang (Doc): Flucht/Alarm macht Paket K vor diesem Aufruf; eigener Hunger/Durst Paket C.
        // Kälte: unter coldCluster keine Aufgaben, die Ameisen sammeln sich zur Traube in der Tiefe.
        float depth = (float)(initialHeight[grid.Column(a.cell)] - a.cell.y);
        bool cold = AntUtil::Temperature(p, depth, time) < ts.coldCluster;

        if (a.state == AntState::Rest && tk.task == Task::Rest)
        {
            int n = huddle.IsCreated() ? math::max(0, huddle[crowdGrid.Index(a.cell)] - 1) : 0;
            bool forager = ageD >= ts.foragerDays;       // darf draußen arbeiten (Alter)
            bool restForager = TaskRules::RestsAsForager(ts, tk); // ruht wie eine Sammlerin
            if (tk.asleep != 0)
            {
                // Ruhegruppe verlassen: je mehr Nachbarinnen, desto seltener (Depickère 2004)
                float leave = (restForager ? ts.leaveForager : ts.leaveInner) / (1.0f + 0.5f * (float)math::min(n, 10));
                if (a.rng.NextFloat() < leave * checkSec) { tk.asleep = 0; tk.since = 0.0f; } // wach: eine Weile umsehen, Aufgaben prüfen
            }
            else if (!callow && !cold)
            {
                // Aufgaben in zufälliger Reihenfolge prüfen; nur Reize, die hier messbar sind
                int start = a.rng.NextInt(1, T);
                for (int k = 0; k < T - 1; k++)
                {
                    int t = 1 + (start - 1 + k) % (T - 1);
                    if (!TaskRules::Mine(t)) continue;
                    bool colonyT = TaskRules::ColonyTask(t);
                    // Sammeln/Kundschaften spürt nur, wer nah am Ausgang ist oder schon draußen war (Sammlerin)
                    if (colonyT && !(forager || distOut[ci] <= 25)) continue;
                    float S = taskStim[(colonyT ? 0 : z) * T + t];
                    float rate = t == Task::Dig ? ts.digStartRate * math::pow(digBook, ts.digBookStart) : ts.startRate;
                    // Kundschaften/Sammeln mit Paket I: dessen eigene Regel (Hunger, Durst, Eiweiß, Kropf) entscheidet, siehe unten
                    if (forage.on != 0 && (t == Task::Scout || t == Task::Forage)) continue;
                    // Jede hat ihr eigenes Maß, wann das Nest groß genug ist (Doc: Stopp bei 50–80 mm³ je Ameise)
                    if (t == Task::Dig && 1.0f - Demand(a.cell) >= TaskRules::DigSatisfied(ts, seed, i)) continue;
                    if (S <= 0.0f) continue;
                    float th = TaskRules::Threshold(ts, seed, i, t, ageD, a.size);
                    // Startrate je s × S^n/(S^n+θ^n): so bleibt die Antwort langsam genug für ein Gleichgewicht
                    float chance = 1.0f - math::exp(-rate * checkSec * TaskRules::StartChance(S, th, ts.steepness));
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
                if (tk.task == Task::Rest && forage.on != 0 && (forager || distOut[ci] <= 25 || (forage.s.seekWater && bio[i].water < 0.6f * forage.s.thirst)) && ForageStart(a, i, checkSec))
                {
                    tk.task = (byte)(a.foodKnown != 0 ? Task::Forage : Task::Scout);
                    tk.since = 0.0f;
                }
                // nichts zu tun: einschlafen, lieber dort, wo schon andere schlafen
                if (tk.task == Task::Rest && tk.since >= ts.minAwake && a.rng.NextFloat() < ts.sleepRate * (ts.sleepAlone + (float)math::min(n, 20)) * checkSec) tk.asleep = 1;
            }
            else if (cold && distBrood[ci] <= 15 && a.rng.NextFloat() < ts.sleepRate * (ts.sleepAlone + (float)math::min(n, 20)) * checkSec) tk.asleep = 1;
        }
        tasks[i] = tk;
    }

    bool AntDecideJob::ForageStart(Ant& a, int i, float checkSec)
    {
        ForageView fv = forage; // flache Kopie (gleiche Arrays): nur die Zeitspanne ist die der Prüfung
        fv.dt = checkSec;
        return fv.Start(a, i, a.age < p.nurseAge);
    }

    NativeArray<ushort> AntDecideJob::TaskField(const Ant& a, int i, NativeArray<ushort> fallback, int ci, bool& homeOverride)
    {
        homeOverride = false;
        AntTask tk = tasks[i];
        if (tk.asleep != 0) { homeOverride = true; return fallback; } // schläft: bleibt liegen
        // Kälte: alle ziehen zur Traube um Königin und Brut in die tiefste Kammer
        if (AntUtil::Temperature(p, (float)(initialHeight[grid.Column(a.cell)] - a.cell.y), time) < ts.coldCluster)
            return distBrood[ci] == Far && doors.second.y >= 0 && grid.Zone((float)a.cell.x) == 2 ? distOut : distBrood; // Zweignest: erst hinaus, dann heim
        switch (tk.task)
        {
            case Task::QueenCare:
            case Task::BroodCare:
            case Task::FeedLarvae:
                return distBrood;
            case Task::BroodMove:
            case Task::HatchHelp:
                return distPupa;
            case Task::FoodRelay:
                // Futter abnehmen: nahe am Eingang warten, aber im Nest
                if (AtSurface(a.cell)) return fallback; // nicht hinausgehen: zurück ins Nest
                if (distOut[ci] != Far && distOut[ci] <= 6) homeOverride = true;
                return distOut;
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
