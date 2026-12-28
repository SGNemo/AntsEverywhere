// Port von Assets/AntSim/Runtime/AntJobs.cs Zeile 1–989 (AntDecideJob, AntApplyJob). Zeile für Zeile wie in C#.
#include "antsim/AntJobs.h"
#include "antsim/Nutrition.h"
#include "antsim/AntBio.h"
#include "antsim/Hygiene.h"
#include "antsim/Habitat.h"

namespace AntSim
{
    // ======================================================================== AntDecideJob

    // Richtungen zu den 26 Nachbarn, Länge 1 (Index wie die Schleife dz, dy, dx von -1 bis 1)
    static const struct DirTable
    {
        float3 v[27];
        DirTable()
        {
            for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
                v[(dz + 1) * 9 + (dy + 1) * 3 + dx + 1] = dx == 0 && dy == 0 && dz == 0 ? float3(0.0f, 0.0f, 0.0f) : math::normalize(float3(int3(dx, dy, dz)));
        }
        const float3& operator[](int k) const { return v[k]; }
    } Dirs26;

    void AntDecideJob::Execute(int i)
    {
        Ant a = ants[i];
        AntIntent intent;
        intent.action = AntIntent::None;
        intent.target = -1;
        intent.moved = 0;

        if (a.state == AntState::Unborn)
        {
            intents[i] = intent; // noch nicht geschlüpft
            if (tasks.IsCreated() && i < tasks.Length()) tasks[i] = AntTask{}; // die Nächste auf diesem Platz erbt keine Rolle
            return;
        }
        if (orders.IsCreated() && orders[i].walk != OrderWalk::None)
        {
            a.age += dt;
            walker.Step(a, orders[i], a.state == AntState::Queen ? 1.0f : gait[i]);
            ants[i] = a;
            intents[i] = intent;
            return;
        }
        if (a.state == AntState::Queen)
        {
            // Die Königin bleibt in der Brutkammer. Ist die Brutkammer umgezogen (tiefer), läuft sie langsam hinterher.
            int qi = grid.Index(a.cell);
            bool moving = distBrood[qi] != 0 && distBrood[qi] != Far;
            QueenSleep(a, i, moving);
            if (moving)
            {
                a.progress += p.antSpeed * a.pace * dt / (math::max(a.stepLength, 0.1f) * grid.cell);
                if (a.progress >= 1.0f)
                {
                    a.progress = 0.0f;
                    Arrive(a, intent, true, false);
                }
            }
            ants[i] = a;
            intents[i] = intent;
            return;
        }
        a.age += dt;
        if (a.state == AntState::Carry || a.state == AntState::Forage || a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry)
            // Riecht es im Nest nach Pilz, bleiben Sammlerinnen länger draußen (Stroeymeyt 2018)
            a.carryTime += a.state == AntState::Forage && hygiene != nullptr && i < sick.Length() ? dt / (1.0f + hygiene->sickOut * sick[i]) : dt;
        bool nurse = a.age < p.nurseAge;
        bool callow = a.age < p.callowAge; // frisch geschlüpft: noch hell und weich, bleibt bei der Brut

        // Arbeitsteilung (Reizschwelle): Reiz = Platzbedarf der Kolonie. Ruhende fangen mit
        // Wahrscheinlichkeit S² / (S² + Schwelle²) an zu graben, Gräberinnen hören mit fester Rate wieder auf.
        if (tasksOn != 0) ChooseTask(a, i, callow); // Arbeitsteilung über örtliche Reize (TaskAlloc.cpp)
        else if (a.state == AntState::Rest && !callow)
        {
            float th = nurse ? p.nurseThreshold : a.threshold;
            float s2 = digDemand * digDemand;
            if (s2 > 0.0f && a.rng.NextFloat() < p.workRate * dt * s2 / (s2 + th * th))
                a.state = AntState::Explore;
            // Futtersuche: Ältere gehen suchen (mehr, wenn die Kolonie hungert), heimgekehrte Sammlerinnen
            // regen weitere zum Mitgehen an, wer eine Futterstelle kennt, geht wieder hin.
            else if (StartForaging(a, i, nurse))
            {
                a.state = AntState::Forage;
                a.carryTime = 0.0f;
                a.foodTrip = 0;
            }
        }
        if (a.state == AntState::Forage) Forage(a, i);
        // Zurück von draußen: sobald sie wieder im Nest ist, ruht sie (und verteilt dort ihren Kropf).
        if (a.state == AntState::Forage && Returning(a) && !AtSurface(a.cell))
        {
            a.state = AntState::Rest;
            if (a.foodTrip == 1) a.foodTrip = 2; // AntApplyJob zählt die Heimkehr (Rekrutierung)
        }
        if (a.state == AntState::Rest && distOut[grid.Index(a.cell)] == Far && distRest[grid.Index(a.cell)] == Far &&
            !AtSurface(a.cell) && a.rng.NextFloat() < (tasksOn != 0 ? ts.trappedRate : 0.2f) * dt)
            a.state = AntState::Explore; // eingeschlossen: freigraben statt ausruhen
        else if (a.state == AntState::Rest && AtSurface(a.cell) && a.rng.NextFloat() < 0.5f * dt && !WaitsOutside(a, i, a.cell) &&
                 !(tasksOn != 0 && distBrood[grid.Index(a.cell)] != Far && IsCold(a.cell))) // Kälte: geradewegs zur Traube
            a.state = AntState::Explore; // draußen wird nicht geruht: zurück ins Nest, notfalls den Eingang freiräumen
        else if (a.state == AntState::Explore && (tasksOn == 0 || tasks[i].task == Task::Rest))
        {
            float stop = Demand(a.cell) <= 0.0f ? 20.0f * p.stopRate : p.stopRate;
            // Mit Aufgabenwahl: wer keine Grab-Aufgabe hat (nach dem Ablegen, nach dem Hereinkommen), geht bald ruhen –
            // außer sie ist eingeschlossen und muss sich freigraben
            int ei = grid.Index(a.cell);
            if (tasksOn != 0) stop = math::max(stop, ts.idleStop * ((distOut[ei] == Far && distRest[ei] == Far) ? 0.2f : 1.0f));
            // Draußen vor dem vollen Nest setzt sie sich bald hin, statt weiter umherzulaufen
            if (tasksOn != 0 && WaitsOutside(a, i, a.cell)) stop = math::max(stop, 1.0f);
            if (a.rng.NextFloat() < stop * dt) a.state = AntState::Rest;
        }

        // Überfüllter Ruheplatz: Wer an der Reihe ist auszuweichen (wie in Move), steht dafür auch aus einer langen Pause auf
        if (tasksOn != 0 && ts.restRoom > 0.0f && restLoad.IsCreated() && a.state == AntState::Rest && tasks[i].moves == 0 && tasks[i].task == Task::Rest &&
            a.age >= p.callowAge && (InDoorway(a.cell) || Spills(i, restLoad[crowdGrid.Index(a.cell)])) && !AtSurface(a.cell) && !IsCold(a.cell))
        { AntTask tk = tasks[i]; tk.moves = 1; tasks[i] = tk; a.stepLength = math::min(a.stepLength, 1.5f); }

        a.progress += p.antSpeed * a.pace * gait[i] * (forage.on != 0 ? forage.Speed(i, a) : 1.0f) * dt / (math::max(a.stepLength, 0.1f) * grid.cell);
        // Schnelle Ameisen schaffen mehrere Zellen pro Takt (draußen laufen Lasius bis ca. 4 cm/s).
        for (int step = 0; step < 3 && a.progress >= 1.0f; step++)
        {
            float prevLen = math::max(a.stepLength, 0.1f);
            float left = a.progress - 1.0f;
            Arrive(a, intent, nurse, callow, CropFill(i, a) >= 0.7f || (i < protein.Length() && protein[i] >= 0.04f), i); // auch mit Beute zur Brut
            if (intent.action != AntIntent::None) { a.progress = 0.0f; break; }
            a.progress = left * prevLen / math::max(a.stepLength, 0.1f);
        }
        if (a.progress >= 1.0f) a.progress = 0.99f;
        ants[i] = a;
        intents[i] = intent;
    }

    /// So voll darf ihr Ruheplatz sein, ohne dass sie dafür aufsteht. Ist das ganze Nest zu eng, rückt niemand mehr umher: es gibt nichts Besseres.
    float AntDecideJob::Squeeze() const { return restOver > restPlaces ? 2.0f * ts.restSqueeze : ts.restSqueeze; }

    /// Sitzt sie gerade eine lange Ruhe ab? Jede steht zu ihrer eigenen Zeit für restStir auf.
    /// Ist in der Brutkammer kein Ruheplatz für Ameise i? Passen nicht alle hinein, sind es immer dieselben, die woanders ruhen
    /// (jede hat ihren festen Rang), sonst drängen alle hinein und wieder hinaus.
    bool AntDecideJob::BroodFull(int i) const
    {
        if (broodRest >= 90) return true;
        return broodPlaces > 0 && (float)(math::hash(uint2((uint)math::max(0, i), 0xB40Du)) % 1000u) >= 1000.0f * ts.broodSeats * (float)broodPlaces / math::max(1.0f, workers);
    }

    bool AntDecideJob::Still(int i, float up) const
    {
        if (ts.restStill <= 0.0f || i < 0) return false;
        const float at = time / ts.restStill + (float)(math::hash(uint2((uint)i, 0x571Fu)) % 1000u) / 1000.0f;
        return (at - math::floor(at)) * ts.restStill >= up * ts.restStir;
    }

    /// Weicht Ameise i von einem Platz mit dieser Belegung aus? Nur der Überschuss geht, je Ameise für 10 s gleich entschieden.
    bool AntDecideJob::Spills(int i, float load) const
    {
        if (load <= Squeeze() && Still(i)) return false;
        return load > 1.3f && (float)(math::hash(uint2((uint)i ^ 0x9111u, (uint)(time / 10.0f))) % 1000u) < 1000.0f * (1.0f - 1.3f / load);
    }

    /// Sitzt sie im Nest so dicht am Ausgang, dass sie anderen den Weg versperrt?
    bool AntDecideJob::InDoorway(int3 c) const { const int d = distOut[grid.Index(c)]; return ts.restDoor > 0 && d != Far && d < ts.restDoor; }

    /// So viele warten draußen im Umkreis von 12 × 12 mm um diese Zelle.
    int AntDecideJob::Waiting(int3 c) const
    {
        if (!waitMap.IsCreated() || ts.waitSpace <= 0) return 0;
        const int C = CrowdGrid::Cell;
        c = math::clamp(c, int3(0, 0, 0), grid.size - 1);
        return waitMap[grid.Column(int3(c.x / C * C, c.y, c.z / C * C))];
    }

    bool AntDecideJob::WaitsOutside(const Ant& a, int i, int3 c)
    {
        if (tasksOn == 0 || ts.restRoom <= 0.0f || !restLoad.IsCreated() || i < 0 || (a.state != AntState::Rest && a.state != AntState::Explore) || tasks[i].task != Task::Rest || a.age < p.callowAge ||
            restWaiting <= math::min(restPlaces - restOver, ts.waitEnter > 0 ? ts.waitEnter : 1 << 30) || restWaiting <= 0 || !AtSurface(c) || IsCold(c)) return false;
        float enter = math::max(0.0f, math::min((float)(restPlaces - restOver), ts.waitEnter > 0 ? (float)ts.waitEnter : 1e9f)) / (float)restWaiting; // auch bei viel Platz nur so viele zugleich, wie durchs Loch passen
        return (float)(math::hash(uint2((uint)i ^ 0x0a17u, (uint)(time / 30.0f))) % 1000u) >= 1000.0f * enter;
    }

    /// Näher als 2 cm an einer Futterstelle: dort sitzt keine Müßige den Trinkenden im Weg.
    bool AntDecideJob::ByFood(int3 c) const
    {
        if (forage.on == 0) return false;
        for (int k = 0; k < forage.sources.Length(); k++)
            if (forage.sources[k].amount > 0.0f && math::length((forage.sources[k].pos - float3(c)).xz()) < 20.0f) return true;
        return false;
    }

    /// Enger Durchgang draußen: links und rechts steigt es binnen 6 mm wandhoch an.
    bool AntDecideJob::InPassage(int3 c) const
    {
        auto wall = [&](int dx, int dz) {
            for (int k = 1; k <= 6; k++)
            {
                int3 q = int3(c.x + dx * k, c.y, c.z + dz * k);
                if (!grid.InBounds(q) || heightMap[grid.Column(q)] > c.y + 3) return true;
            }
            return false;
        };
        return (wall(1, 0) && wall(-1, 0)) || (wall(0, 1) && wall(0, -1));
    }

    float AntDecideJob::CropFill(int i, const Ant& a)
    {
        if (foodOn == 0 || i >= food.Length()) return 0.0f;
        float sz = a.size > 0.0f ? a.size : 1.0f;
        return food[i].crop / math::max(1e-4f, cropCapacity * sz * sz * sz);
    }

    bool AntDecideJob::StartForaging(Ant& a, int i, bool nurse)
    {
        if (forage.on != 0) return forage.Start(a, i, nurse);
        if (nurse) return false;
        if (foodOn == 0) return a.age >= p.foragerAge && a.rng.NextFloat() < p.forageRate * dt;
        if (CropFill(i, a) > 0.4f) return false; // hat noch Futter zum Verteilen
        float hunger = recruit[1], excite = recruit[0];
        float rate;
        if (a.age >= p.foragerAge) rate = p.forageRate * (0.5f + p.hungerForage * hunger) + p.recruitRate * excite;
        // Innendienst: bei Hunger suchen auch Jüngere (junge Kolonie ohne alte Sammlerinnen), Heimkehrerinnen rekrutieren sie
        else rate = p.forageRate * hunger * hunger + p.recruitRate * excite * hunger;
        if (a.foodKnown != 0) rate += p.fidelityRate * (0.25f + hunger);
        return a.rng.NextFloat() < rate * dt;
    }

    void AntDecideJob::Forage(Ant& a, int i)
    {
        if (forage.on != 0) { forage.Update(a, i); return; }
        if (foodOn == 0) return;
        if (!AtSurface(a.cell)) return;
        if (a.foodTrip == 0 && CropFill(i, a) >= 0.6f) a.foodTrip = 1;
        if (i < food.Length() && food[i].role == FoodRole::Drink && foodSources.Length() > 0)
        {
            a.foodMem = int3(foodSources[0].xyz());
            a.foodKnown = 1;
        }
        else if (a.foodKnown != 0 && a.foodTrip == 0)
        {
            int3 d = math::abs(a.cell - a.foodMem);
            bool empty = foodSources.Length() == 0 || foodSources[0].w <= 0.01f || math::any(int2(foodSources[0].xz()) != a.foodMem.xz());
            if (d.x + d.z <= 3 && empty) a.foodKnown = 0; // nichts mehr da: vergessen, weiter suchen
        }
    }

    bool AntDecideJob::Returning(const Ant& a)
    {
        if (forage.on != 0) return forage.Returning(a);
        return a.foodTrip == 1 || a.carryTime >= p.forageTime * (a.foodKnown != 0 ? 2.0f : 1.0f);
    }

    bool AntDecideJob::HungryLarva(int3 c, int3& at) const
    {
        int best = 26 * 26; // weiter weg liegt sie in einer anderen Kammer
        for (int k = 0; k < hungryCount; k++)
        {
            int3 d = hungryLarvae[k] - c;
            int q = d.x * d.x + d.y * d.y + d.z * d.z;
            if (q < best) { best = q; at = hungryLarvae[k]; }
        }
        return best < 26 * 26;
    }

    void AntDecideJob::Arrive(Ant& a, AntIntent& intent, bool nurse, bool callow, bool feeder, int self)
    {
        // Angekommen in a.cell.
        intent.moved = 1;
        a.prev = a.cell;
        a.stepLength = 1.0f;

        int3 c = a.cell;
        int ci = grid.Index(c);

        // Ohne jeden Halt mitten in der Luft (Start in der Kammermitte, Boden weggegraben): Sie fällt auf den Boden darunter
        int faces, panes;
        Contacts(c, faces, panes);
        if (faces + panes == 0)
        {
            while (a.cell.y > 0 && cells[grid.Index(a.cell + int3(0, -1, 0))] == CellType::Air) a.cell.y--;
            return;
        }

        // Nekrophorese: Wer an einer Leiche vorbeikommt, die schon "nach Tod riecht", hebt sie auf (Jungtiere nicht).
        if (corpseCount > 0 && !callow && (a.state == AntState::Rest || a.state == AntState::Explore ||
                                           (a.state == AntState::Forage && a.foodTrip == 0)))
        {
            int k = FindCorpse(a, c, self);
            if (k >= 0)
            {
                intent.action = AntIntent::PickCorpse;
                intent.target = k;
                a.stepLength = 2.0f;
                return;
            }
        }

        // Mit Aufgabenwahl gräbt nur, wer eine Grab-/Schutt-/Bau-Aufgabe hat – oder eingeschlossen ist
        bool mayDig = a.state == AntState::Explore || a.state == AntState::Rest;
        if (mayDig && tasksOn != 0 && self >= 0 && self < tasks.Length())
        {
            byte tk = tasks[self].task;
            bool trapped = distOut[ci] == Far && distRest[ci] == Far && !AtSurface(c);
            mayDig = a.state == AntState::Explore && (tk == Task::Dig || tk == Task::Haul || tk == Task::Build || trapped);
        }
        if (mayDig)
        {
            int digTarget = ChooseDigTarget(a, c, ci, a.state == AntState::Explore);
            if (digTarget >= 0)
            {
                intent.action = AntIntent::Dig;
                intent.target = digTarget;
                // Graben kostet Zeit. Kleine Ameisen (wenig Tragkraft) brauchen für dieselbe Erde länger, große geht es schneller.
                // Lockern und Pressen dauert 10–30 s je Ladung (Studien-Doc), Schrittlänge = Zeit × Tempo / Zellgröße.
                // Feuchte: mittlere gräbt sich am leichtesten, trockene rieselt (langsamer), sehr nasse klebt (Doc, Pielström 2014)
                float wm = moisture.IsCreated() ? moisture[digTarget] : 0.3f;
                float wetF = 1.0f + p.digDryCost * math::saturate((0.2f - wm) / 0.2f) + p.digWetCost * math::saturate((wm - 0.5f) / 0.3f);
                a.stepLength = p.digSeconds / math::clamp(digBook, 1.0f, 4.0f) * wetF * math::sqrt(8.0f / math::max(1, a.capacity)) * p.antSpeed * a.pace / grid.cell;
                return;
            }
        }
        else if (a.state == AntState::BroodCarry)
        {
            // Puppe in der Puppenkammer auf den Boden legen (oder nach langer Suche irgendwo im Nest)
            bool floor = c.y == 0 || cells[grid.Index(c + int3(0, -1, 0))] != CellType::Air;
            if (floor && (BroodField(a)[ci] == 0 || (a.carryTime > BroodCarryMax && !AtSurface(c))))
            {
                intent.action = AntIntent::DropBrood;
                intent.target = ci;
                a.stepLength = 2.0f;
                return;
            }
        }
        else if (a.state == AntState::Forage || a.state == AntState::Queen) { }
        else if (a.state == AntState::CorpseCarry)
        {
            int drop = ShouldDropCorpse(a, c);
            if (drop != 0)
            {
                intent.action = AntIntent::DropCorpse;
                intent.target = drop == 2 ? AntIntent::HalfWay : ci;
                a.stepLength = 2.0f;
                return;
            }
        }
        // Nur wer wirklich trägt: sonst legen Suchende ohne Grab-Aufgabe draußen Körner ab, die es nie gab
        else if (a.state == AntState::Carry && ShouldDrop(a, c, ci))
        {
            intent.action = AntIntent::Drop;
            intent.target = ci;
            a.stepLength = 1.5f;
            return;
        }

        int mode = a.state == AntState::Carry ? ModeCarry : a.state == AntState::Rest || a.state == AntState::Queen ? ModeRest :
                   a.state == AntState::Forage ? ModeForage : a.state == AntState::BroodCarry ? ModeBrood :
                   a.state == AntState::CorpseCarry ? ModeCorpse : ModeWork;
        bool returning = mode == ModeForage && Returning(a);
        float3 toCool = float3::zero(); // Hitze: zuerst ins Kühle, alles andere wartet
        const bool flee = tasksOn != 0 && self >= 0 && a.state != AntState::Queen && IsHot(c, toCool);
        // Voller Kropf: das Futter ist bei der Brut angekommen. Im satten Nest sind fast alle voll, dann gelten hier wieder die Ruhe-Regeln.
        if (feeder && mode == ModeRest && a.state == AntState::Rest && tasksOn != 0 && self >= 0 && ts.restAtBrood &&
            (TaskRules::RestsAsForager(ts, tasks[self]) ? tasks[self].outT >= ts.foragerDeliver * lapse : distBrood[ci] == 0)) feeder = false;
        // Ist die Brutkammer voll, sitzen dort genug Volle: der übrige Innendienst ruht anderswo, statt mit vollem Kropf immer wieder zurückzudrängen.
        // Auch sonst eilt es ihr nur in den ersten Minuten jeder Ruhephase, danach bleibt sie sitzen
        if (feeder && (BroodFull(self) || Still(self, 9.0f)) && mode == ModeRest && a.state == AntState::Rest && tasksOn != 0 && self >= 0 && ts.restRoom > 0.0f && ts.restAtBrood &&
            tasks[self].task == Task::Rest && !TaskRules::RestsAsForager(ts, tasks[self]) && !(hungryCount > 0 && self < protein.Length() && protein[self] >= 0.005f)) feeder = false;
        // Wer Brut vom alten Platz nachholt, lässt sich vom vollen Kropf nicht zur Königin zurückziehen (im satten Nest sind fast alle voll)
        bool fetcher = strays != 0 && tasksOn != 0 && self >= 0 && a.state == AntState::Rest && !callow && distStray[ci] != Far &&
                       (tasks[self].task == Task::BroodMove || (tasks[self].task == Task::Rest && !TaskRules::RestsAsForager(ts, tasks[self]) &&
                        (math::asuint(a.threshold) >> 3) % 100u < (uint)(100.0f * ts.fetchShare) && a.age < p.foragerAge));
        if (fetcher && !(self < protein.Length() && protein[self] >= 0.005f)) feeder = false;
        // Ammen verteilen sich auf Brutkammer (Königin, Eier, Larven) und Puppenkammer
        NativeArray<ushort> field = mode == ModeCarry || mode == ModeForage || mode == ModeCorpse ? distOut : mode == ModeBrood ? BroodField(a) :
                                    nurse ? ((math::asuint(a.threshold) & 1u) == 0 || a.state == AntState::Queen ? distBrood : distPupa) :
                                    // Innendienst mit vollem Kropf bringt das Futter zu Ammen, Larven und Königin (Bewegungs-Thread)
                                    mode == ModeRest && feeder ? (larvaWarm != 0 && (math::asuint(a.threshold) & 1u) != 0 ? distPupa : distBrood) : distRest;
        // Schlaf/Wach-Rhythmus: Ruhende sind nur einen Teil der Zeit wirklich inaktiv (echte Kolonien: 30–50 %).
        // Wache laufen Rundgänge zwischen Brut- und Ruhekammern (Innendienst) oder umsorgen die Brut (Ammen).
        bool useTasks = tasksOn != 0 && self >= 0 && a.state == AntState::Rest;
        bool awake = mode == ModeRest && a.state == AntState::Rest && !callow && !feeder &&
                     (useTasks ? tasks[self].asleep == 0
                               : AntUtil::Awake(a.threshold, time, p.sleepBout, nurse ? p.nurseAwake : p.awakeShare));
        bool taskHome = false;
        if (useTasks && !callow && !feeder) field = TaskField(a, self, field, ci, taskHome);
        else if (awake && !nurse)
        {
            uint k = (uint)((time + (float)(math::asuint(a.threshold) % 977u)) / (2.0f * math::max(1.0f, p.sleepBout)));
            field = k % 3u == 0u ? distBrood : k % 3u == 1u ? distPupa : distRest;
        }
        // Nach einem Umzug der Königin liegen Eier und Larven noch in der alten Kammer: ein Teil des Innendiensts läuft dorthin
        // zurück und trägt sie nach (BroodMove), wer Beute hat, füttert die Larven solange dort
        bool toStray = fetcher && awake && tasks[self].task == Task::Rest && !IsCold(c);
        toStray = toStray || (strays == 1 && useTasks && feeder && hungryCount > 0 && distStray[ci] != Far && (math::asuint(a.threshold) & 1u) != 0);
        if (toStray) field = distStray;
        // Hungriges Nest: Ruhende rücken aus der Tiefe zum Eingang vor und warten dort (Mailleux 2011)
        if (!flee && forage.on != 0 && self >= 0 && mode == ModeRest && a.state == AntState::Rest && !nurse && !feeder && !toStray)
        {
            bool cold = IsCold(a.cell); // Wintertraube geht vor
            int wait = cold ? 0 : forage.WaitDistance(self, a);
            if (wait > 0 && distOut[ci] != Far)
            {
                // Sie wartet an ihrer Stelle, nicht im Loch selbst: Wer von draußen kommt, geht erst so weit hinein, und wo es voll ist,
                // rückt sie ein Stück tiefer. Sonst verstopfen die Wartenden den Eingang.
                const int at = distOut[ci];
                const bool free = ts.restRoom <= 0.0f || !restLoad.IsCreated() || restLoad[crowdGrid.Index(c)] <= 1.0f;
                if (at >= math::max(ts.foragerDoor, wait - 6) && at <= wait + 12 && free && !AtSurface(c)) { a.stepLength = p.restPause; return; }
                field = at <= wait && !AtSurface(c) && distRest[ci] != Far ? distRest : distOut;
                awake = true;
            }
        }
        // Ruhende Sammlerinnen bilden mehrere kleine Haufen (Depickère 2004): Ist die Gruppe, bei der sie steht, schon groß, läuft sie
        // weiter Richtung Eingang (oder zurück, je Ameise und Minute verschieden), bis sie eine kleine Gruppe oder einen freien Platz findet.
        bool foragerSits = false;
        bool foragerRests = !flee && ts.foragerGroup > 0 && foragerRest.IsCreated() && useTasks && !callow && !feeder && !toStray && distOut[ci] != Far &&
                            tasks[self].task == Task::Rest && TaskRules::RestsAsForager(ts, tasks[self]) && !AtSurface(c) && !IsCold(c);
        if (foragerRests && awake)
        {
            float near = 1e9f;
            int size = 0, own = 1;
            for (int k = 1; k <= foragerRest[0].x; k++)
            {
                int4 q = foragerRest[k];
                float3 d = float3((float)(q.x - c.x), (float)(q.y - c.y), (float)(q.z - c.z));
                float far = math::length(d);
                if (own > 0 && q.w <= 1 && far < 1.5f) { own = 0; continue; } // sie selbst, allein
                if (far < near) { near = far; size = q.w; }
            }
            bool room = distOut[ci] >= ts.foragerDoor; // den Eingang frei halten
            if (near <= 3.0f) foragerSits = room && size <= ts.foragerGroup;
            else foragerSits = room && near > ts.foragerGap && distRest[ci] <= 40;
            bool outward = math::hash(uint2((uint)self ^ 0x5eedu, (uint)(time / 120.0f))) % 2u == 0u && room;
            if (!foragerSits) field = outward ? distOut : distRest;
        }
        // Volle Ruheplätze: Wer auf anderen liegen müsste, weicht an den Rand oder in die nächste Kammer aus.
        // Nur der Überschuss geht, je Ameise für 10 s gleich entschieden.
        bool spill = false, parked = false, away = false; // away: ruht woanders, der Haufen um die Königin zieht sie nicht zurück
        // Brutkammer voll: Wer noch nicht dort ist, stellt sich nicht im Gang an, sondern ruht in der nächsten Kammer mit Platz
        if (!flee && ts.restRoom > 0.0f && useTasks && BroodFull(self) && !callow && !feeder && !toStray && !foragerRests && mode == ModeRest && tasks[self].task == Task::Rest &&
            !AtSurface(c) && !IsCold(c) && field.data == distBrood.data && distBrood[ci] > 0 && distFree[ci] != Far)
        {
            field = distFree;
            foragerSits = false;
            away = true;
        }
        if (!flee && ts.restRoom > 0.0f && restLoad.IsCreated() && useTasks && !callow && !toStray && a.state == AntState::Rest && mode == ModeRest &&
            (tasks[self].task == Task::Rest || tasks[self].task == Task::FoodRelay) && !AtSurface(c) && !IsCold(c))
        {
            float load = restLoad[crowdGrid.Index(c)];
            if (InDoorway(c)) spill = true; // der Weg hinaus bleibt frei
            else if (load > 1.3f) // etwas Spiel, sonst zerfällt der Haufen, sobald jemand vorbeiläuft
                spill = Spills(self, load) || (tasks[self].moves != 0 && distFree[ci] != Far && !(load <= Squeeze() && Still(self)));
            else if (tasks[self].moves != 0 && tasks[self].task == Task::Rest && distFree[ci] != 0 && distFree[ci] != Far)
                spill = true; // unterwegs zu einem freien Platz: geht bis dorthin, statt auf halbem Weg umzukehren
            else if (load <= 1.0f && tasks[self].task == Task::Rest && field[ci] != 0 && field[ci] != Far && (field[ci] <= 6 || distFree[ci] == Far))
            {
                // Hier ist Platz, der nächste Schritt zum Ziel aber voll: hier sitzen bleiben
                for (int k = 0; k < 27 && !parked; k++)
                {
                    int3 d = int3(k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1), n = c + d;
                    if (!grid.InBounds(n) || field[grid.Index(n)] >= field[ci]) continue;
                    parked = crowdGrid.Index(n) != crowdGrid.Index(c) && restLoad[crowdGrid.Index(n)] >= 1.0f;
                }
            }
            if (spill)
            {
                awake = true;
                foragerSits = false;
                // Reichen die freien Plätze im Nest nicht für alle, geht der Rest hinaus und wartet dort, bis genug gegraben ist
                bool leave = restOver > restPlaces && math::hash(uint2((uint)self ^ 0x0077u, (uint)(time / 30.0f))) % 1000u >= (uint)(1000.0f * (float)restPlaces / (float)restOver);
                field = distFree[ci] != Far && !leave ? distFree : distOut;
            }
        }
        bool waits = !flee && a.state == AntState::Rest && WaitsOutside(a, self, c);
        bool passage = false; // steht wartend in einem engen Durchgang
        if (waits)
        {
            passage = InPassage(c);
            // Sitzen hier zu viele, geht ein Teil von ihnen weiter (für 20 s gleich entschieden), nicht alle zugleich
            const int near = Waiting(c);
            const bool roomy = near <= ts.waitSpace || ts.waitSpace <= 0 || (int)(math::hash(uint2((uint)self ^ 0x0e01u, (uint)(time / 20.0f + a.threshold * 7.0f))) % (uint)near) < ts.waitSpace;
            if (!passage && !ByFood(c) && (forage.on == 0 || forage.SmellAt(float3(c)) <= ts.waitTrail) && restLoad[crowdGrid.Index(c)] <= 1.0f && roomy && math::length(float2((c - doors.Near(grid, c)).xz())) >= math::max((float)ts.foragerDoor, 20.0f)) { a.stepLength = p.restPause; return; } // dicht am Eingang bleibt der Boden frei
            awake = true;
        }
        int dHere = field[ci];
        bool home = mode == ModeRest && ((dHere == 0 && !awake) || taskHome || foragerSits); // ruht (schläft) schon in ihrer Kammer
        if (waits) spill = true;
        if (spill || flee) home = false;
        if (useTasks) { const byte m = spill && !waits || away && dHere != 0 && dHere != Far ? 1 : 0; if (tasks[self].moves != m) { AntTask tk = tasks[self]; tk.moves = m; tasks[self] = tk; } }
        // Die Königin bleibt frei: Nur wer sie pflegt, steht dicht an ihr. Alle anderen Ruhenden sitzen als Kreis um sie herum, nicht auf und über ihr
        // Ein kleiner, langsam wechselnder Teil derer in ihrer Nähe ist ihr Hofstaat: er geht zu ihr, beleckt sie und wird dann abgelöst
        // Nur in ihrer Kammer: Durch Erde hindurch oder von der Oberfläche aus zählt sie nicht (sonst schöbe sie dort die Tiere am Eingang herum)
        float queenFar = 1e9f;
        if (ts.queenRoom > 0.0f && mode == ModeRest && useTasks && self > 0 && queenCell.y >= 0 && math::length(float3(c - queenCell)) < 2.3f * ts.queenRoom && !AtSurface(c))
        {
            queenFar = math::length(float3(c - queenCell));
            const int3 d = queenCell - c;
            const int n = math::cmax(math::abs(d));
            for (int k = 1; k < n; k++)
                if (cells[grid.Index(c + int3(math::round(float3(d) * ((float)k / (float)n))))] != CellType::Air) { queenFar = 1e9f; break; }
        }
        const bool courtier = ts.queenRoom > 0.0f && mode == ModeRest && useTasks && awake && self > 0 && !flee && !spill && !waits && !callow && !feeder && tasks[self].task == Task::Rest && queenFar < 2.0f * ts.queenRoom && c.y <= queenCell.y + 2 &&
            math::hash(uint2((uint)self ^ 0x0c07u, (uint)((time + 7.0f * (float)(self % 86)) / 600.0f))) % 1000u < (uint)(1000.0f * ts.queenCourt);
        const bool onQueen = !courtier && ts.queenRoom > 0.0f && mode == ModeRest && useTasks && self > 0 && !flee && !spill && !waits && !callow && tasks[self].task != Task::QueenCare && (queenFar < 0.6f * ts.queenRoom || !Still(self, 9.0f)) && (queenFar < ts.queenRoom || (queenFar < 1e8f && c.y > queenCell.y && (float)(c.y - queenCell.y) < 2.0f * ts.queenRoom && math::length(float2((c - queenCell).xz())) < ts.queenRoom)); // auch nicht an der Decke über ihr
        if (onQueen) { awake = true; home = false; }
        // Das Eingangsloch ist keine Kammer, auch wenn es dort offen ist: Dort bleibt niemand sitzen, sonst steckt der Eingang voller Müßiger
        const bool inDoor = distOut[ci] < ts.foragerDoor && !AtSurface(c);
        if (parked && !home && !onQueen && !inDoor)
        {
            // Hier sitzt sie gut: schläft ein wie im Haufen (sonst zählte sie weiter als Gedränge und triebe das Graben an)
            if (!awake || tasks[self].since >= ts.minAwake) { AntTask tk = tasks[self]; if (tk.asleep == 0) { tk.asleep = 1; tk.since = 0.0f; tasks[self] = tk; } }
            a.stepLength = p.restPause;
            return;
        }
        // Lange Ruhe: Wer an seinem Ruheplatz angekommen ist, bleibt dort sitzen, wach oder schlafend, statt ständig ein Stück weiterzurücken
        // Der Innendienst sitzt im Haufen um die Königin: Wache, die in der Brutkammer abseits sitzen, rücken erst dorthin
        // (höchstens neun Minuten je Ruhephase, sonst wandert sie ohne Ende, wenn sie nicht hinkommt)
        const bool nearer = !BroodFull(self) && awake && !Still(self, 9.0f);
        const bool apart = heapR > 0.0f && nearer && dHere == 0 && useTasks && !TaskRules::RestsAsForager(ts, tasks[self]) && math::length(float3(heapAt - c)) > heapR;
        if (mode == ModeRest && useTasks && !onQueen && !inDoor && !courtier && !apart && !flee && !spill && !waits && !callow && !feeder && !toStray && tasks[self].task == Task::Rest && !AtSurface(c) && !IsCold(c) &&
            (dHere == 0 || foragerSits || home || (!nearer && (distFree[ci] == 0 || distRest[ci] == 0 || distBrood[ci] == 0 || Openness(c, 2, p.glassOpenness) > 40.0f))) && Still(self)) // in irgendeiner Kammer, nicht im Gang
        {
            a.stepLength = p.restPause;
            return;
        }
        // Der Ruhehaufen des Innendiensts liegt um die Königin: wer in der Brutkammer abseits steht, rückt dorthin
        float3 toHeap = float3::zero();
        bool offHeap = false;
        if (heapR > 0.0f && !onQueen && mode == ModeRest && useTasks && awake && !spill && !away && !callow && !feeder && !toStray && tasks[self].task == Task::Rest && dHere == 0 &&
            !TaskRules::RestsAsForager(ts, tasks[self]))
        {
            float3 v = float3(heapAt) - float3(c);
            float far = math::length(v);
            if (far > heapR && far < 60.0f) { offHeap = true; toHeap = v / far; }
        }
        if (onQueen) { const float3 v = float3(c) - float3(queenCell); offHeap = true; toHeap = math::normalizesafe(v); }
        // Wer Beute hat, geht in der Brutkammer zur nächsten hungrigen Larve statt in den Ruhehaufen. Dort füttert sie (Nutrition).
        int3 larva;
        bool toLarva = false;
        if (!flee && hungryCount > 0 && mode == ModeRest && a.state == AntState::Rest && useTasks && self < protein.Length() && protein[self] >= 0.005f &&
            (distBrood[ci] <= 5 || (strays == 1 && distStray[ci] <= 5)) && HungryLarva(c, larva))
        {
            float3 v = float3(larva) - float3(c);
            float far = math::length(v);
            if (far <= 1.8f) { a.stepLength = p.restPause; return; }
            offHeap = true; toHeap = v / far; home = false; awake = true; toLarva = true;
        }
        // Brutpflege: zum nächsten Stück, das schon länger niemand beleckt hat. Dort leckt sie es (Nutrition), dann das nächste.
        if (!flee && !toLarva && mode == ModeRest && useTasks && awake && tasks[self].task == Task::BroodCare && !AtSurface(c))
        {
            int at = -1;
            float bestScore = 26.0f; // weiter weg liegt es in einer anderen Kammer
            for (int b = 0; b < brood.Length(); b++)
            {
                const Brood& o = brood[b];
                if (o.stage == Brood::None || o.carrier != 0 || o.care <= 20.0f) continue;
                const float score = math::length(float3(o.cell - c)) + 10.0f * (1.0f - math::saturate(o.care / math::max(1.0f, ts.broodCareTime)));
                if (score < bestScore) { bestScore = score; at = b; }
            }
            if (at >= 0)
            {
                const float3 v = float3(brood[at].cell) - float3(c);
                const float far = math::length(v);
                if (far <= 1.8f) { a.stepLength = 1.0f; return; }
                offHeap = true; toHeap = v / far; home = false; toLarva = true;
            }
        }
        // Königinnenpflege: ganz zu ihr hin, nicht nur in ihre Kammer. Neben ihr bleibt sie stehen und beleckt sie (Nutrition)
        if (!flee && !toLarva && mode == ModeRest && useTasks && awake && (courtier || tasks[self].task == Task::QueenCare) && !AtSurface(c) && queenCell.y >= 0)
        {
            const float3 v = float3(queenCell) - float3(c);
            const float far = math::length(v);
            // Sie steht neben ihr, nicht auf ihr und nicht über ihr: Wer dort gelandet ist, geht seitlich herunter
            const float side = math::length(v.xz());
            const bool above = ts.queenRoom > 0.0f && ((side < 3.0f && c.y >= queenCell.y) || (side < 6.0f && c.y > queenCell.y + 1));
            if (far <= (ts.queenRoom > 0.0f ? 4.5f : 3.5f) && !above) { a.stepLength = 1.0f; return; }
            if (above) { const float ang = 6.2832f * (float)(math::hash(uint2((uint)self, 0x51deu)) % 64u) / 64.0f; offHeap = true; toHeap = side > 0.5f ? float3(-v.x / side, -0.5f, -v.z / side) : float3(math::cos(ang), -0.5f, math::sin(ang)); home = false; toLarva = true; }
            else if (far < 26.0f) { offHeap = true; toHeap = v / far; home = false; toLarva = true; }
        }
        // Wache Innendienst-Ameisen ohne Aufgabe bleiben meist im Ruhehaufen sitzen (putzen sich, betasten Nachbarinnen)
        if (mode == ModeRest && useTasks && awake && !inDoor && !flee && !home && !spill && !offHeap && !foragerRests && tasks[self].task == Task::Rest && huddle.IsCreated() &&
            huddle[crowdGrid.Index(c)] >= (TaskRules::RestsAsForager(ts, tasks[self]) ? ts.huddleStayForager : ts.huddleStay) &&
            (!ts.restAtBrood || dHere == 0 || dHere == Far) && // ein Haufen anderswo soll sich nicht festsetzen: erst zur Brut gehen
            math::hash(uint2((uint)self, (uint)(time / 60.0f))) % 10u < 8u)
            home = true;
        // Ruhegruppen: wache Ruhende rücken zu schlafenden Nestgenossinnen (Innendienst stark, Sammlerinnen schwach)
        float huddlePull = 0.0f;
        if (useTasks && awake && !spill && !foragerRests && tasks[self].task == Task::Rest && huddle.IsCreated())
        {
            float ageD = bio.IsCreated() && self < bio.Length() ? bio[self].ageDays : a.age / 40.0f;
            huddlePull = TaskRules::RestsAsForager(ts, tasks[self]) ? ts.huddleForager : ts.huddleInner;
        }

        // Raumtreue: wache Ruhende rücken in ihrer Kammer zur eigenen Heimatzone zurück
        float3 toHome = float3::zero();
        if (useTasks && awake && !spill && !away && !toLarva && tasks[self].task == Task::Rest && dHere == 0 && ts.homeDays > 0.0f && bio.IsCreated() && self < bio.Length() &&
            math::any(bio[self].home != int3(0, 0, 0)))
        {
            float3 v = float3(bio[self].home) - float3(c);
            float far = math::length(v);
            if (far > ts.homeRadius && far < 60.0f) toHome = v * (ts.homeRest / far);
        }

        // Nächste Zelle wählen (gewichtete Zufallswahl unter den 26 Nachbarn).
        float total = 0.0f;
        int3 best = c;
        float3 bestDir = a.heading;
        float bestJam = 1.0f;
        bool onTrail = trailPher[ci] > 0.05f;
        bool atSurface = AtSurface(c);
        // Gegenverkehr: Kandidaten merken, um nach einem Zusammenstoß unter den übrigen neu zu wählen
        bool pushOn = tp.on != 0 && tp.push > 0.0f && flow.IsCreated() && self >= 0 && !home;
        int3 candCell[26]; float3 candDir[26]; float candW[26]; float candJam[26];
        int candN = 0;
        // Heimweg: Ameisen merken sich, wo der Nesteingang liegt (Wegintegration) und laufen draußen dorthin zurück.
        float3 door = grid.Toward(c, float3(doors.Home(grid, c, a.threshold)));
        if (atSurface && habitat != nullptr) door = habitat->AroundStream(c, door);
        float3 toNest = math::normalizesafe(door - float3(c));
        // Stau am Eingang: Wer leer heimkommt, bleibt mit Abstand stehen, bis dort Platz ist (jede an ihrer eigenen Entfernung)
        if (mode == ModeWork && a.state == AntState::Explore && atSurface && tasksOn != 0 && self >= 0 && ts.doorQueue > 0 && !flee && tasks[self].task != Task::Build)
        {
            const int jam = doors.second.y >= 0 && grid.Zone((float)c.x) == 2 ? doorJam.y : doorJam.x;
            const float far = math::length((door - float3(c)).xz());
            const float hold = 16.0f + 30.0f * (float)(math::hash(uint2((uint)self ^ 0x0d00u, (uint)(time / 300.0f))) % 1000u) / 1000.0f;
            const bool turn = (float)(math::hash(uint2((uint)self ^ 0x0d01u, (uint)(time / 15.0f + a.threshold * 7.0f))) % 1000u) >= 1000.0f * (float)jam / (float)ts.doorQueue; // für 15 s gleich entschieden
            if (!turn && far >= 14.0f && far <= hold) { a.stepLength = 3.0f; return; }
        }
        // Aushub: erst zügig auf die Seite, auf der dieses Nest ablegt (ShouldDrop), dort sucht sie sich eine Stelle.
        float3 toDump = float3::zero();
        float dumpPull = 0.0f;
        if (mode == ModeCarry && atSurface && p.dumpStraight > 0.0f)
        {
            const int3 d0 = doors.Near(grid, c);
            const float u = 2.0f * (float)(math::hash(uint2((uint)self ^ 0x0d11u, (uint)(time / 600.0f))) % 1000u) / 1000.0f - 1.0f;
            const float ang = AntUtil::DumpAngle(d0) + 2.6f * u * math::sqrt(math::abs(u)); // die meisten zur Ablageseite, einige rundherum: so wird es ein Wall statt eines Haufens
            float3 aim = float3(d0) + 1.6f * p.entranceClear * float3(math::cos(ang), 0.0f, math::sin(ang));
            aim.x = math::clamp(aim.x, 8.0f, (float)grid.size.x - 9.0f); aim.z = math::clamp(aim.z, 8.0f, (float)grid.size.z - 9.0f);
            float3 v = aim - float3(c); v.y = 0.0f;
            const float far = math::length(v), reach = 0.4f * p.entranceClear;
            const bool other = math::length((float3(c) - float3(d0)).xz()) > 2.5f * p.entranceClear; // aus einem anderen Eingang gekommen: Sie legt gleich dort ab, so bekommt jeder Eingang seinen eigenen Wall
            if (!other && far > reach && math::length((aim - float3(d0)).xz()) > p.entranceClear) { toDump = v / far; dumpPull = p.dumpStraight * math::saturate((far - reach) / reach); }
        }
        // Leiche hinaustragen: draußen zum Abfallhaufen, gibt es noch keinen, weg vom Eingang.
        bool hasMidden = mode == ModeCorpse && midden.IsCreated() && midden[0].w > 0.0f &&
                         math::length((midden[0].xyz() - float3(doors.Near(grid, c))).xz()) >= p.middenMinDist; // zu nah am Eingang darf sie nicht ablegen
        float3 toMidden = hasMidden ? math::normalizesafe(grid.Toward(c, midden[0].xyz()) - float3(c)) : float3::zero();
        bool farEnough = math::length(float2((c - doors.Near(grid, c)).xz())) >= p.middenMinDist;
        // Futtersuche: Ziel ist die gemerkte Futterstelle, sonst das Futter, wenn sie es schon riecht.
        float3 toFood = float3::zero();
        float foodPull = 0.0f;
        bool nearFood = false;
        float trailHere = 0.0f;
        float3 foodPos = float3::zero();
        if (mode == ModeForage && atSurface && forage.on != 0 && self >= 0)
        {
            forage.Steer(a, self, c, returning, nearFood, foodPos);
            returning = Returning(a);
            toFood = forage.minds[self].dir;
            foodPull = forage.minds[self].pull;
        }
        else if (mode == ModeForage && atSurface && foodOn != 0)
        {
            trailHere = foodTrail[grid.Column(c)];
            bool hasSource = foodSources.Length() > 0 && foodSources[0].w > 0.01f;
            float3 src = hasSource ? foodSources[0].xyz() : float3::zero();
            if (!returning && a.foodKnown != 0)
            {
                toFood = math::normalizesafe(float3(a.foodMem - c));
                foodPull = p.memoryFollow;
            }
            if (!returning && hasSource)
            {
                float dist = math::length((src - float3(c)).xz());
                if (dist < p.foodSmell)
                {
                    toFood = math::normalizesafe(src - float3(c));
                    foodPull = math::max(foodPull, 3.0f * (1.0f - dist / p.foodSmell) + 1.0f);
                    nearFood = dist <= foodReach;
                }
            }
        }

        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            if (dx == 0 && dy == 0 && dz == 0) continue;
            int3 d = int3(dx, dy, dz);
            int3 n = c + d;
            if (!grid.InBounds(n)) continue;
            int ni = grid.Index(n);
            if (cells[ni] != CellType::Air) continue;
            if (home && field[ni] != 0) continue; // in der Kammer bleiben (früh prüfen, spart die Suche rundherum)
            if (Habitat::Blocked(liquid, grid.Column(n), n.y)) continue; // nicht auf die Flüssigkeit in den Schalen
            if (Habitat::InFall(fall, grid.Column(n), n.y) && !Habitat::InFall(fall, grid.Column(c), c.y)) continue; // wer schon im Wasserfall steckt, darf hinaus

            int soilFaces, glassFaces;
            Contacts(n, soilFaces, glassFaces);
            if (soilFaces + glassFaces == 0) continue; // Ameisen fliegen nicht
            // Draußen nicht an der Scheibe hoch: in der Natur-Ansicht gibt es kein Glas, dort hingen die Tiere frei in der Luft. Wer schon daran sitzt, klettert hinab
            if (soilFaces == 0 && dy >= 0 && !grid.TubeColumn(n.x, n.z) && AtSurface(n)) continue;
            float open = Openness(n, 1, 1.0f);
            if (open < p.minClearance) continue; // zu eng für den Ameisenkörper (an der Scheibe darf sie anliegen)

            float3 dir = Dirs26[(dz + 1) * 9 + (dy + 1) * 3 + dx + 1];
            float e = 0.0f; // Exponenten erst sammeln, dann einmal exp (die teuerste Rechnung in dieser Schleife)
            float w = soilFaces > 0 ? 1.0f : p.glassWalk;
            // Verkehr: draußen lieber an einer Wand entlang (Dussutour 2005: einzeln 66 % an der Wand)
            if (tp.on != 0 && atSurface && tp.wall > 1.0f && TrafficParams::AtWall(grid, cells, n)) w *= tp.wall;
            e += (home ? 0.3f : atSurface ? p.surfacePersistence : p.persistence) * math::dot(dir, a.heading);

            // Bekannter Weg (raus, zur Kammer, zur Brut): Ameisen kennen ihr Nest und nehmen meist den kürzesten Weg.
            int dn = field[ni];
            bool known = mode != ModeWork && !returning && dHere != Far && dn != Far;
            if (home)
            {
                if (dn != 0) continue; // in der Kammer bleiben
            }
            else if (known && !atSurface && !flee)
            {
                e += -p.navigate * math::clamp(dn - dHere, -3, 3);
            }

            if (mode == ModeCarry)
            {
                if (!atSurface)
                {
                    // im Nest: nach oben und der Spur nach raus (wenn der Weg noch nicht bekannt ist)
                    if (!known) { e += p.upBias * dy; w *= 1.0f + p.trailFollow * trailPher[ni]; }
                }
                else
                {
                    // draußen: auf dem Boden bleiben, nicht die Scheibe hochklettern
                    if (dy > 0) w *= 0.25f;
                    if (soilFaces == 0) w *= 0.2f;
                    // Bauduft: zu Stellen, wo frisch abgelegt wurde (so entstehen Hügel statt verstreuter Körner)
                    w *= 1.0f + p.buildFollow * buildPher[ni];
                    if (dumpPull > 0.0f) e += dumpPull * math::dot(dir, toDump);
                }
            }
            else if (mode == ModeCorpse)
            {
                if (!atSurface)
                {
                    if (!known) { e += p.upBias * dy; w *= 1.0f + p.trailFollow * trailPher[ni]; }
                }
                else
                {
                    if (dy > 0) w *= 0.25f;
                    if (soilFaces == 0) w *= 0.2f;
                    if (hasMidden) e += 2.0f * math::dot(dir, toMidden);
                    else if (!farEnough) e += 1.5f * math::dot(dir, -toNest);
                }
            }
            else if (mode == ModeForage)
            {
                if (atSurface)
                {
                    // draußen umherlaufen, auf dem Boden bleiben; satt oder nach forageTime zurück zum Eingang
                    if (dy > 0 && !(forage.on != 0 && foodPull > 0.0f && toFood.y > 0.3f)) w *= 0.3f; // außer am Stängel zu den Läusen
                    if (soilFaces == 0 && !grid.TubeColumn(n.x, n.z)) w *= 0.15f; // im Schlauch gibt es nur Glas
                    if (returning) e += 3.0f * p.homeBias * math::dot(dir, toNest);
                    if (forage.on != 0)
                    {
                        if (foodPull > 0.0f) e += foodPull * math::dot(dir, toFood);
                        if (nearFood && math::length((float3(n) - foodPos).xz()) > math::length((float3(c) - foodPos).xz()) + 0.5f) w *= 0.05f; // am Tropfen bleiben, bis sie trinkt
                    }
                    else if (foodOn != 0)
                    {
                        float ft = foodTrail[grid.Column(n)];
                        if (returning) w *= 1.0f + 0.5f * p.foodTrailFollow * ft; // heim meist auf der eigenen Spur
                        else
                        {
                            // Rekrutierte folgen der Spur vom Nest weg zum Futter
                            w *= 1.0f + p.foodTrailFollow * ft;
                            if (trailHere > 0.05f && foodPull == 0.0f) e += 1.5f * math::dot(dir, -toNest);
                            if (foodPull > 0.0f) e += foodPull * math::dot(dir, toFood);
                            if (nearFood && math::length((float3(n) - foodSources[0].xyz()).xz()) > foodReach) w *= 0.05f; // am Tropfen bleiben, bis sie trinkt
                        }
                    }
                }
                else if (returning) e += -0.5f * dy;
            }
            else if (mode == ModeRest || mode == ModeBrood)
            {
                if (waits && passage) e += 2.0f * p.homeBias * math::dot(dir, toNest); // nicht im Durchgang warten: zurück auf den freien Platz
                else if (waits)
                {
                    // Nest voll: vor dem Eingang verteilen. Weg vom Loch nur bis zu ihrer eigenen Entfernung, sonst reihen sich alle am Rand auf; dazu dorthin, wo weniger warten
                    const float far = math::length((door - float3(c)).xz());
                    const float own = ts.waitSpace > 0 ? 24.0f + 90.0f * math::sqrt((float)(math::hash(uint2((uint)self ^ 0x0e02u, seed)) % 1000u) / 1000.0f) : 1e9f;
                    e -= 2.0f * p.homeBias * math::clamp((own - far) / 10.0f, -1.0f, 1.0f) * math::dot(dir, toNest) + math::min(2.0f, restLoad[crowdGrid.Index(math::clamp(c + d * 4, int3(0, 0, 0), grid.size - 1))]);
                    if (ts.waitSpace > 0) e -= 1.5f * math::min(3.0f, (float)Waiting(int3(float3(c) + dir * 9.0f)) / (float)ts.waitSpace);
                }
                else if (atSurface) e += 2.0f * p.homeBias * math::dot(dir, toNest); // nach Hause
                else if (!known) e += -0.5f * dy;                                 // Weg unbekannt: nicht absteigen
                if (waits)
                {
                    // Neben die Spur setzen, nicht darauf, und nicht in einen engen Durchgang hinein
                    if (forage.on != 0 && !passage) { float t = forage.SmellAt(float3(c) + dir * 5.0f); e -= 3.0f * t / (t + ts.waitTrail); }
                    if (!passage && InPassage(math::clamp(c + d * 3, int3(0, 0, 0), grid.size - 1))) w *= 0.05f;
                }
                if (offHeap) e += ts.heapPull * math::dot(dir, toHeap);
                e += math::dot(dir, toHome);
                // Wo schon viel zu viele sind, drängt keine Ruhende mehr hinein
                if (ts.restRoom > 0.0f && restLoad.IsCreated())
                {
                    float there = restLoad[crowdGrid.Index(n)];
                    if (!spill && there > 2.0f && there > restLoad[crowdGrid.Index(c)]) w *= 0.02f; // wer hinausdrängt, muss durch
                }
                if (spill && !waits)
                {
                    int3 far = math::clamp(c + d * 4, int3(0, 0, 0), grid.size - 1);
                    e -= 2.0f * math::min(2.0f, restLoad[crowdGrid.Index(far)]);
                }
                if (huddlePull > 0.0f)
                {
                    // Schlafende riechen/ertasten: Nachbarzelle und etwa 4 mm voraus
                    int3 far = math::clamp(c + d * 4, int3(0, 0, 0), grid.size - 1);
                    int h = math::max(huddle[crowdGrid.Index(n)], huddle[crowdGrid.Index(far)]);
                    e += huddlePull * 0.4f * (float)math::min(h, 10);
                }
            }
            else
            {
                // Gräberin. Riechen mit den Fühlern: Duft direkt vor den Füßen und etwa 3 mm voraus
                float trailSmell = trailPher[ni] + 0.5f * SmellAhead(n, d, trailPher);
                float digSmell = digPher[ni] + 0.5f * SmellAhead(n, d, digPher);
                // Heimweg draußen: Sie weiß, wo der Eingang liegt, der Duft anderer Gräberinnen lenkt sie erst kurz davor
                const bool homing = atSurface && p.homeStraight > 0.0f && !(tasksOn != 0 && self >= 0 && tasks[self].task == Task::Build);
                if (!homing || math::length((door - float3(c)).xz()) < 6.0f) w *= 1.0f + p.trailFollow * trailSmell + p.digFollow * digSmell;
                bool building = atSurface && tasksOn != 0 && self >= 0 && tasks[self].task == Task::Build;
                if (building) w *= 1.0f + p.buildFollow * buildPher[ni]; // Bauende bleiben draußen, wo es frisch nach Bauduft riecht
                else if (atSurface) e += math::max(p.homeBias, p.homeStraight) * math::dot(dir, toNest); // zurück zum Eingang
                else
                {
                    e += (digPher[ci] > 5.5f ? p.downBias : -p.downBias) * dy; // im Nest leicht nach unten, in einem begonnenen Aufstieg hinauf
                    // Gedränge meiden: Wo schon viele arbeiten, gehen Neue lieber woanders hin
                    w /= 1.0f + p.crowdAvoid * crowd[crowdGrid.Index(n)];
                }
                if (onTrail) e += -0.5f * p.downBias * dy;
            }

            if (flee) e += ts.fleePull * math::dot(dir, toCool);

            // Verkehr: volle Gangstücke meiden (an Gabeln den freien Ast nehmen)
            float jam = 1.0f;
            if (tp.on != 0)
            {
                int tk = trafficGrid.Index(n);
                jam = TrafficParams::Weight(tp, open, (int)traffic[tk] - (tk == trafficGrid.Index(c) ? 1 : 0));
                w *= jam;
            }

            w *= math::exp(e);
            total += w;
            if (pushOn) { candCell[candN] = n; candDir[candN] = dir; candW[candN] = w; candJam[candN] = jam; candN++; }
            if (a.rng.NextFloat() * total < w)
            {
                best = n;
                bestDir = dir;
                bestJam = jam;
            }
        }

        // Gegenverkehr (Dussutour 2004): Stößt sie im nächsten Feld auf eine Entgegenkommende, wird sie oft zur Seite gedrängt,
        // an einer Gabel in den anderen Ast. Nur nach vorn ausweichen (Umkehren ergibt im Paper keinen symmetrischen Verkehr).
        if (pushOn && total > 0.0f && trafficGrid.Index(best) != trafficGrid.Index(c) && TrafficPush::Oncoming(flow, trafficGrid, best, bestDir, a.state == AntState::Forage) &&
            a.rng.NextFloat() < TrafficPush::Chance(tp, grid, cells, best, bestDir))
        {
            int blocked = trafficGrid.Index(best);
            float3 fwd = math::normalizesafe(float3(bestDir.x, 0.0f, bestDir.z));
            float alt = 0.0f;
            int pick = -1;
            for (int k = 0; k < candN; k++)
            {
                if (trafficGrid.Index(candCell[k]) == blocked || trafficGrid.Index(candCell[k]) == trafficGrid.Index(c)) continue;
                if (math::dot(math::normalizesafe(float3(candDir[k].x, 0.0f, candDir[k].z)), fwd) < 0.3f) continue; // vorwärts, nicht zurück
                if (TrafficPush::Oncoming(flow, trafficGrid, candCell[k], candDir[k], a.state == AntState::Forage)) continue;
                alt += candW[k];
                if (a.rng.NextFloat() * alt < candW[k]) pick = k;
            }
            if (pick >= 0)
            {
                best = candCell[pick]; bestDir = candDir[pick]; bestJam = candJam[pick];
                // Sammlerin: die Richtung des neuen Asts eine Weile halten, sonst zieht die Spur sie gleich zurück
                if (mode == ModeForage && forage.on != 0 && self < forage.minds.Length())
                {
                    ForagerMind& m = forage.minds[self];
                    float3 d = math::normalizesafe(float3(bestDir.x, 0.0f, bestDir.z));
                    if (math::lengthsq(d) > 0.25f) { m.dir = d; m.commit = math::max(m.commit, 8); m.forkCool = math::max(m.forkCool, 40); }
                }
            }
            else if (mode == ModeForage && forage.on != 0 && self < forage.minds.Length())
            {
                // Hier ist kein Platz zum Ausweichen: Liegt die Gabel noch vor ihr, wählt sie dort den anderen Ast (ForageView::FollowTrail)
                forage.minds[self].pushed = 15;
                forage.minds[self].commit = 0;
            }
        }

        // Verkehr: Ist das gewählte Stück voll, wartet sie oft lieber, bis es frei wird
        if (total > 0.0f && bestJam < 1.0f && !home && !spill && a.rng.NextFloat() < tp.wait * (1.0f - bestJam)) return;

        if (total > 0.0f)
        {
            a.cell = best;
            a.stepLength = math::length(float3(best - c)) * (home ? p.restPause : 1.0f);
            float3 h = math::lerp(a.heading, bestDir, 0.35f) + a.rng.NextFloat3Direction() * 0.15f;
            a.heading = math::normalizesafe(h, bestDir);
        }
        else
        {
            // Eingeklemmt oder Ruhepause: kurz warten, AntApplyJob befreit sie notfalls.
            a.heading = a.rng.NextFloat3Direction();
            if (home) a.stepLength = p.restPause;
        }
    }

    /// Reife Leiche (liegt, niemand trägt sie) bis 2 mm neben der Ameise? Aufheben mit Chance ∝ Ölsäure-Geruch.
    int AntDecideJob::FindCorpse(Ant& a, int3 c, int self)
    {
        for (int k = 0; k < corpses.Length(); k++)
        {
            const Corpse& co = corpses[k];
            if (co.state != Corpse::Lying || co.carrier != 0) continue;
            int3 d = math::abs(co.cell - c);
            if (math::cmax(d) > 2) continue;
            float days = co.age / math::max(1.0f, p.corpseRipe); // mit Hygiene: corpseRipe = 1 Kolonietag
            if (hygiene != nullptr && hygiene->hygieneOn)
            {
                bool ill = days > hygiene->moldDaysMax || co.spores > 0.3f; // verpilzt riecht sie sofort
                if (!ill && !Hygiene::CorpseNoticed(*hygiene, co, k, days)) continue;
                if (co.last == self && self > 0 && co.age - co.laid < 60.0f) continue; // eben erst abgelegt
                // Viele berühren sie, wenige tragen: feste Neigung je Tier
                float chance = p.corpsePick * (ill ? hygiene->corpseSick : 1.0f) * (Hygiene::CarriesDead(*hygiene, a) ? 1.0f : hygiene->corpseOthers);
                return a.rng.NextFloat() < chance ? k : -1;
            }
            return a.rng.NextFloat() < p.corpsePick * math::saturate(days) ? k : -1;
        }
        return -1;
    }

    /// Leiche ablegen: draußen weit genug vom Eingang, am liebsten auf dem Abfallhaufen; notfalls irgendwo.
    int AntDecideJob::ShouldDropCorpse(Ant& a, int3 c)
    {
        bool floor = c.y == 0 || cells[grid.Index(c + int3(0, -1, 0))] != CellType::Air;
        if (!floor) return 0;
        bool atSurface = AtSurface(c);
        float dist = math::length(float2((c - doors.Near(grid, c)).xz()));
        // In Etappen: unterwegs ablegen, nicht bei der Brut und nicht im Eingang
        if (hygiene != nullptr && hygiene->hygieneOn && a.carryTime > 0.5f && (atSurface ? dist > 4.0f && dist < p.middenMinDist : distBrood[grid.Index(c)] != 0 && distOut[grid.Index(c)] > 4 && distOut[grid.Index(c)] != Far) &&
            a.rng.NextFloat() < hygiene->corpseLay * (atSurface ? 0.1f : 1.0f)) return 2; // draußen kommt selten eine zweite vorbei, zwischen den Krumen des Walls noch seltener
        if (!atSurface)
        {
            // Kein Weg hinaus (oder ewig gesucht): im Nest liegen lassen
            bool stuck = distOut[grid.Index(c)] == Far && a.carryTime > p.trappedDrop;
            return (stuck || a.carryTime > 3.0f * p.maxCarryTime) && a.rng.NextFloat() < 0.2f ? 1 : 0;
        }
        if (a.carryTime > p.maxCarryTime) return a.rng.NextFloat() < 0.2f ? 1 : 0;
        if (dist < p.middenMinDist) return 0;
        float prob = p.middenDrop;
        if (midden.IsCreated() && midden[0].w > 0.0f && math::length((float3(c) - midden[0].xyz()).xz()) < 8.0f)
            prob *= 1.0f + p.middenBoost;
        return a.rng.NextFloat() < prob ? 1 : 0;
    }

    bool AntDecideJob::AtSurface(int3 c) { return AntUtil::AtSurface(grid, heightMap, initialHeight, c); }

    NativeArray<ushort> AntDecideJob::BroodField(const Ant& a)
    {
        return a.broodItem >= 0 && a.broodItem < brood.Length() && !TaskRules::Follows(brood[a.broodItem], larvaWarm != 0, p) ? distBrood : distPupa;
    }

    float AntDecideJob::Openness(int3 c, int r, float glassWeight)
    {
        // Schneller Weg: Würfel ganz im Raster. Dann zählt jede Luftzelle genau 1 (ganze Zahlen, in float exakt),
        // also gleiches Ergebnis wie die Schleife unten.
        if (grid.Clear(c, r))
        {
            const int sx = grid.size.x, sxy = grid.size.x * grid.size.y, w = 2 * r + 1;
            const byte* base = cells.data + grid.Index(c.x - r, c.y - r, c.z - r);
            int count = 0;
            for (int dz = 0; dz < w; dz++)
            for (int dy = 0; dy < w; dy++)
            {
                const byte* row = base + dz * sxy + dy * sx;
                for (int dx = 0; dx < w; dx++) count += row[dx] == CellType::Air ? 1 : 0;
            }
            if (cells[grid.Index(c)] == CellType::Air) count--; // die Mitte zählt nicht
            return (float)count;
        }
        float n = 0;
        for (int dz = -r; dz <= r; dz++)
        for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
        {
            if (dx == 0 && dy == 0 && dz == 0) continue;
            int3 q = c + int3(dx, dy, dz);
            if (grid.InBounds(q))
            {
                if (cells[grid.Index(q)] == CellType::Air) n++;
            }
            else if (q.y >= grid.size.y)
            {
                n++;
            }
            else if (q.y >= 0)
            {
                n += glassWeight;
            }
        }
        return n;
    }

    float AntDecideJob::SmellAhead(int3 n, int3 d, const NativeArray<float>& field)
    {
        int3 q = n + d * 3;
        if (!grid.InBounds(q)) return 0.0f;
        return field[grid.Index(q)];
    }

    bool AntDecideJob::HasAirFace(int3 q)
    {
        return IsAirCell(q + int3(1, 0, 0)) || IsAirCell(q + int3(-1, 0, 0)) ||
               IsAirCell(q + int3(0, 1, 0)) || IsAirCell(q + int3(0, -1, 0)) ||
               IsAirCell(q + int3(0, 0, 1)) || IsAirCell(q + int3(0, 0, -1));
    }

    bool AntDecideJob::IsAirIn(int3 q) { return grid.InBounds(q) && cells[grid.Index(q)] == CellType::Air; }

    bool AntDecideJob::IsAirCell(int3 q) { return grid.InBounds(q) ? cells[grid.Index(q)] == CellType::Air : q.y >= 0; }

    void AntDecideJob::Contacts(int3 n, int& soilFaces, int& glassFaces)
    {
        soilFaces = 0;
        glassFaces = 0;
        // Schneller Weg: alle sechs Nachbarn sicher im Raster (ohne Schlauch), gleiches Ergebnis wie unten
        if (!grid.Connected() && grid.Clear(n, 1))
        {
            const int sx = grid.size.x, sxy = grid.size.x * grid.size.y;
            const byte* q = cells.data + grid.Index(n);
            soilFaces = (q[1] != CellType::Air) + (q[-1] != CellType::Air) + (q[sx] != CellType::Air) +
                        (q[-sx] != CellType::Air) + (q[sxy] != CellType::Air) + (q[-sxy] != CellType::Air);
            return;
        }
        Count(n + int3(1, 0, 0), soilFaces, glassFaces);
        Count(n + int3(-1, 0, 0), soilFaces, glassFaces);
        Count(n + int3(0, 1, 0), soilFaces, glassFaces);
        Count(n + int3(0, -1, 0), soilFaces, glassFaces);
        Count(n + int3(0, 0, 1), soilFaces, glassFaces);
        Count(n + int3(0, 0, -1), soilFaces, glassFaces);
    }

    void AntDecideJob::Count(int3 q, int& soil, int& glass)
    {
        if (grid.InBounds(q))
        {
            if (cells[grid.Index(q)] != CellType::Air) soil++;
        }
        else if (grid.IsGlass(q))
        {
            glass++;
        }
    }

    float AntDecideJob::DigMoistureFactor(float m)
    {
        // trocken: hart und bröselig; mittel: ideal; nass: Matsch
        float wet = math::smoothstep(0.05f, 0.3f, m);
        float mud = math::smoothstep(0.75f, 0.95f, m);
        return 0.1f + 0.9f * wet * (1.0f - 0.7f * mud);
    }

    int AntDecideJob::GlassDist(int3 q)
    {
        return grid.WallDist(q.x, q.z);
    }

    int AntDecideJob::ChooseDigTarget(Ant& a, int3 c, int ci, bool worker)
    {
        bool outside = AtSurface(c);
        bool tunnels = worker && Demand(c) > 0.0f;

        int4 nearChambers = int4(-1, -1, -1, -1);
        int nearCount = 0;
        for (int k = 0; k < chambers.Length() && nearCount < 4; k++)
        {
            float4 ch = chambers[k];
            if (ch.w <= 0.0f) continue;
            float4 sh = shapes[k];
            if (grid.Round()) sh.x = sh.z = math::max(sh.x, sh.z); // Kammern liegen dort in jeder Richtung
            float3 d = math::abs(float3(c) - ch.xyz());
            if (d.x <= sh.x + 2.0f && d.y <= sh.y + 2.0f && d.z <= sh.z + 2.0f) nearChambers[nearCount++] = k;
        }
        if (!worker && nearCount == 0) return -1;

        // Gedränge (Toffin et al. 2009): Wo viele arbeiten, gräbt jede einzelne weniger.
        // Im Zeitraffer drängt sich vor Ort die Arbeit vieler Stunden: dann zählt das Gedränge nur mit der Wurzel daraus.
        int crowdCount = (int)math::ceil((float)crowd[crowdGrid.Index(c)] / math::sqrt(math::clamp(digBook, 1.0f, 4.0f)));
        float crowdFactor = 1.0f / (1.0f + p.crowding * math::max(0, crowdCount - 1));
        // Höchstens eine Gräberin je 2 mm Wand: Ist die Zone voll, wird hier kein Gang gegraben; wer auf den Stau trifft,
        // kehrt oft um, statt zu warten (Aguilar 2018).
        bool jammed = worker && crowdCount > p.maxDiggers && !outside;
        if (jammed && digPher[ci] > 0.05f && a.rng.NextFloat() < p.jamTurn) a.heading = -a.heading;
        float stepSec = grid.cell / math::max(1e-4f, p.antSpeed * a.pace); // Zeit für einen Schritt (Raten je s → je Schritt)
        bool nearGlass = GlassDist(c) <= 2;

        float total = 0.0f, chamberTotal = 0.0f, exitTotal = 0.0f;
        int chosen = -1, chamberChosen = -1, exitChosen = -1;

        // Erst in die Tiefe: solange das Nest flach ist, wächst vor allem das tiefste Gang-Ende (García Ibarra 2023).
        float front = 1.0f, atTip = 1.0f; // atTip: 1 = am tiefsten Ende, 0 = weit darüber (dort laufen Seitengänge flach)
        if (p.deepFocus > 0.0f && deepen > 0.0f && !outside)
        {
            float above = (float)(maxDepth - (initialHeight[grid.Column(c)] - c.y)) * grid.cell * 10.0f - 5.0f;
            atTip = math::exp(-math::max(0.0f, above - 5.0f) / 10.0f);
            front = math::max(p.sideFocus, math::exp(-p.deepFocus * math::saturate(6.0f * deepen) * math::max(0.0f, above) / 10.0f));
        }

        const float chamberWait = p.deepFirst * math::saturate(6.0f * deepen); // Kammern warten, bis der Schacht tiefer ist

        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            if (dx == 0 && dy == 0 && dz == 0) continue;

            int3 n = c + int3(dx, dy, dz);
            if (!grid.InBounds(n)) continue;
            int ni = grid.Index(n);
            byte t = cells[ni];
            if (t == CellType::Air || t == CellType::Solid) continue; // feste Gegenstände sind nicht grabbar
            if (SoilWater::InWetZone(grid, wetZone, n)) continue;     // nicht in nassen Boden graben (Doc: 12 mm davor Stopp)
            // Draußen wird nicht gegraben (sonst entsteht ein Krater). Ausnahme: ein zugerutschter Eingang,
            // dort liegen lose Körner und es riecht nach Grabduft.
            if (outside && worker && t == CellType::Loose && HasAirFace(n) &&
                math::lengthsq(float2(n.xz() - doors.Near(grid, c).xz())) > p.entranceClear * p.entranceClear)
            {
                // Bauen draußen (Khuong 2016): lose Krümel werden mit Rate khPick / n aufgehoben – einzelne eher,
                // aus dichten Haufen kaum. Zusammen mit dem Ablegen (steigt mit n) entstehen Haufen, Wälle und Pfeiler.
                int nLoose = LooseAround(n);
                float w = 1.0f - math::exp(-p.khPick / (float)math::max(1, nLoose) * stepSec);
                chamberTotal += w;
                if (a.rng.NextFloat() * chamberTotal < w) chamberChosen = ni;
                continue;
            }
            if (outside && (t == CellType::Soil ||
                (digPher[ni] + digPher[ci] < 0.1f && math::lengthsq(float2(n.xz() - doors.Near(grid, c).xz())) > p.entranceClear * p.entranceClear))) continue;
            // nur Körner, die frei liegen (mindestens eine offene Seite) – man gräbt von der Wand aus
            if (!HasAirFace(n)) continue;
            float moist = DigMoistureFactor(moisture[ni]);

            if (worker && exitMark[ni] != 0)
            {
                const bool rising = p.galleryUp > 0.0f && AntUtil::DirFromIndex((exitMark[ni] & 31) - 1).y > 0; // ein begonnener Aufstieg wird auch durch die trockene Deckschicht fertig
                float w = p.exitDig * (rising ? 1.0f : moist) * a.eagerness;
                exitTotal += w;
                if (a.rng.NextFloat() * exitTotal < w) exitChosen = ni;
                continue;
            }
            if (worker && !outside && t == CellType::Loose)
            {
                // Aufräumen: lose Körner im Nest (nachgerutschter Sand) werden bevorzugt hinausgetragen,
                // so bleiben Gänge und der Eingang offen.
                float w = p.clearDig * moist * a.eagerness;
                chamberTotal += w;
                if (a.rng.NextFloat() * chamberTotal < w) chamberChosen = ni;
                continue;
            }
            if (nearCount > 0 && InChamber(n, nearChambers, nearCount))
            {
                float w = p.chamberDig * moist * (dy > 0 ? 0.6f : 1.0f) * (worker ? a.eagerness : 0.3f) * (1.0f - chamberWait);
                chamberTotal += w;
                if (a.rng.NextFloat() * chamberTotal < w) chamberChosen = ni;
                continue;
            }
            if (!tunnels || outside || jammed) continue;

            float3 dir = math::normalize(float3((float)dx, (float)dy, (float)dz));
            float facing = math::dot(dir, a.heading);
            if (facing < 0.4f) continue; // nur was vor dem Kopf liegt, nicht seitlich oder hinten
            if (WetAhead(n, int3(dx, dy, dz))) continue; // nicht in nasse Erde graben, schon 12 mm davor aufhören
            // Grabduft (Khuong 2016): gegraben wird fast nur dort, wo kürzlich schon gegraben wurde (Gang-Spitzen).
            // Alte Gangwände riechen nicht mehr, dort entsteht nur selten ein neuer Seitengang.
            // Solange das Nest noch nicht tief ist, entstehen kaum Seitengänge: erst runter, dann in die Breite.
            float localPher = p.branchChance * (dir.y < -0.3f ? 1.0f + p.deepBranch * deepen : 1.0f - 0.8f * deepen) + p.digPheromoneBoost * math::min(5.0f, math::max(digPher[ci], digPher[ni]));
            float prob = p.digChance * front * a.eagerness * localPher * moist * crowdFactor * Demand(c);
            prob *= math::exp(p.forwardDig * facing); // genau vor dem Kopf am liebsten
            // Neigung: echte Gänge laufen meist schräg nach unten, selten senkrecht, fast nie nach oben.
            float sl = dir.y - math::lerp(p.slope, p.deepSlope, p.sideFocus > 0.0f ? deepen * atTip : deepen);
            prob *= math::exp(-sl * sl / p.slopeWidth);
            // Waagerecht wächst das Nest über die vorgezeichneten Galerien, freies Graben zur Seite würde daraus einen Schwamm machen
            // Nach unten geht es frei nur im jungen Nest und am tiefsten Ende
            if (p.galleryGo > 0.0f && (dir.y > -0.5f || (float)maxDepth > p.galleryFrom || (!outside && maxDepth - (initialHeight[grid.Column(c)] - c.y) > 10))) prob *= p.galleryCalm;
            // Dicht neben einem anderen Gang entsteht selten ein zweiter Schacht (sonst wächst das tiefste Ende zu einem Knäuel zusammen)
            else if (p.galleryGo > 0.0f && p.shaftApart < 1.0f)
                for (int o = 0; o < 4; o++) if (IsAirIn(n + int3(o == 0 ? 5 : o == 1 ? -5 : 0, -1, o == 2 ? 5 : o == 3 ? -5 : 0))) prob *= p.shaftApart;
            // Junges Nest: oben bleibt es bei einem Schacht, neue Gänge entstehen erst weiter unten
            if ((float)maxDepth < 2.5f * p.chamberLow && initialHeight[grid.Column(n)] - n.y < math::min(p.chamberLow, (float)maxDepth - 10.0f) && distBrood[ci] > 12) prob *= p.shaftHold;
            // Schacht tief genug für jetzt: Am tiefsten Ende geht es kaum weiter, erst sind die Kammern dran
            if (p.shaftHold < 1.0f && deepen <= 0.0f && initialHeight[grid.Column(n)] - n.y >= maxDepth - 8) prob *= p.shaftHold;
            // Angefangene Kammern: Wer graben will, baut sie erst fertig, statt anderswo neue Gänge zu beginnen
            else prob *= math::lerp(1.0f, p.branchHold, roomWork * (1.0f - chamberWait));
            if (dy < 0 && n.y < p.bottomMargin) prob *= 0.05f; // nicht bis auf den Glasboden
            if (t == CellType::Loose) prob *= 1.5f;
            // Nicht in einen anderen Gang durchbrechen: Liegt kurz dahinter schon Hohlraum, wird selten weitergegraben
            // (sonst wird aus vielen Gängen ein Netz/Schwamm).
            int3 d1 = int3(dx, dy, dz);
            if (IsAirIn(n + d1 * 2) || IsAirIn(n + d1 * 3)) prob *= p.mergeAvoid;
            // Ameisen halten sich gern an Wänden (Thigmotaxis): nahe der Scheibe wird lieber gegraben,
            // und wer an der Scheibe gräbt, bleibt an ihr (deshalb sieht man die Gänge von außen).
            int gd = GlassDist(n);
            prob *= 1.0f + p.wallBoost * math::exp(-gd / 3.0f);
            if (nearGlass) prob *= gd <= 2 ? p.glassStick : 1.0f / p.glassStick;

            total += prob;
            if (a.rng.NextFloat() * total < prob) chosen = ni;
        }

        float roll = a.rng.NextFloat();
        if (exitChosen >= 0 && roll < math::min(exitTotal, 0.9f)) return exitChosen;
        if (chamberChosen >= 0 && roll < math::min(chamberTotal, 0.9f)) return chamberChosen;
        if (chosen < 0) return -1;

        // Würfel 7 × 7 × 7 mm um die Ameise: Gang-Ende (eng) ~ 0,13, gerader Gang ~ 0,18,
        // breiter Schacht oder Kammer ~ 0,5 und mehr. Steile Kurve: vorne am Gang-Ende wird ein
        // Vielfaches gegraben, in weiten Räumen kaum – so bleiben Gänge etwa ameisenbreit.
        const float MaxTip = 60.0f;
        float open = Openness(c, 3, p.glassOpenness) / 342.0f;
        float tip = math::min(MaxTip, math::exp(p.tipSharpness * (TunnelWidthTarget(a, c) - open)));
        return a.rng.NextFloat() < math::min(total * tip, 0.9f) ? chosen : -1;
    }

    int AntDecideJob::LooseAround(int3 q)
    {
        int n = 0;
        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            if (dx == 0 && dy == 0 && dz == 0) continue;
            int3 r = q + int3(dx, dy, dz);
            if (!grid.InBounds(r)) continue;
            int ri = grid.Index(r);
            // Khuong zählt Krümel, eine volle Zelle sind vier Ladungen
            const bool pressed = p.pressBuild > 0.0f && cells[ri] == CellType::Soil && r.y >= initialHeight[grid.Column(r)]; // festgedrückter Bau
            if (cells[ri] == CellType::Loose || pressed) n += p.quarterLoads != 0 && fill.IsCreated() ? math::max(1, (int)fill[ri]) : 1;
        }
        return math::min(n, p.khMaxLoads);
    }

    bool AntDecideJob::WetAhead(int3 n, int3 d)
    {
        // Feuchte an der Grabstelle und in Grabrichtung bis wetStopDist voraus (in 4-mm-Schritten)
        int reach = (int)p.wetStopDist;
        for (int k = 0; k <= reach; k += 4)
        {
            int3 q = n + d * k;
            if (!grid.InBounds(q)) break;
            if (moisture[grid.Index(q)] >= p.wetStop) return true;
        }
        return false;
    }

    float AntDecideJob::TunnelWidthTarget(const Ant& a, int3 c)
    {
        float sz = a.size > 0.0f ? a.size : 1.0f;
        // Abschnitte von ca. 1 cm: feste Abweichung je Ort (gleiche Nest-Nummer = gleiche Gänge)
        uint h = math::hash(c / 10);
        float local = ((float)(h & 1023u) / 1023.0f - 0.5f) * 2.0f;
        return p.tunnelWidth + p.tunnelSizeWidth * (sz - 1.0f) + p.tunnelWidthSpread * local;
    }

    bool AntDecideJob::InChamber(int3 q, int4 nearK, int count)
    {
        for (int k = 0; k < count; k++)
            if (ChamberUtil::Inside(q, chambers[nearK[k]], shapes[nearK[k]])) return true;
        return false;
    }

    bool AntDecideJob::ShouldDrop(Ant& a, int3 c, int ci)
    {
        bool belowSolid = c.y == 0 || cells[grid.Index(c + int3(0, -1, 0))] != CellType::Air;
        if (c.y >= grid.size.y - 1) return false;
        // Dach und seitlicher Anbau (Khuong 2016): ab Körperlänge über dem Boden klebt sie feuchte Krümel seitlich an,
        // wo sie an zwei Seiten Halt haben (so hält das Bodensystem sie fest). Sonst nur auf festem Grund.
        bool roof = false;
        if (!belowSolid)
        {
            if (p.roofHeight <= 0.0f || a.carriedMoisture <= stickMoisture || !AtSurface(c)) return false;
            int h = math::max(1, (int)math::round(p.roofHeight / (grid.cell * 10.0f)));
            for (int k = 1; k < h; k++) if (!IsAirIn(c + int3(0, -k, 0))) return false;
            int side = 0;
            for (int f = 0; f < 4; f++)
            {
                int3 q = c + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 0, 1) : int3(0, 0, -1));
                if (grid.InBounds(q) && cells[grid.Index(q)] != CellType::Air) side++;
            }
            if (side < (p.pressBuild > 0.0f && buildPher[ci] >= p.pressBuild ? 1 : 2)) return false;
            roof = true;
        }

        float prob;
        bool atSurface = AtSurface(c);
        // Notlösung, wenn eine Trägerin ewig nicht hinausfindet. Im Nest erst sehr spät,
        // damit Gänge und Schacht nicht mit losem Sand zulaufen.
        // Eingeschlossen (kein Weg nach draußen bekannt): Korn hier ablegen und freigraben statt ewig festzustecken.
        bool trapped = !atSurface && distOut[ci] == Far && a.carryTime > p.trappedDrop;
        if (trapped || (atSurface ? a.carryTime > p.maxCarryTime : a.carryTime > 3.0f * p.maxCarryTime))
        {
            prob = 0.2f;
        }
        else
        {
            if (!atSurface)
            {
                a.surfaceSteps = 0;
                return Backfill(a, c, ci);
            }
            a.surfaceSteps++;
            if (a.surfaceSteps < p.minSurfaceSteps) return false; // erst ein Stück vom Eingang weg tragen
            // nicht direkt neben dem Eingang ablegen, sonst rutscht der Hügel in den Schacht (Lasius bauen einen Ringwall)
            float2 fromEntrance = float2(c.xz() - doors.Near(grid, c).xz());
            float farAway = math::smoothstep(p.entranceClear, 2.0f * p.entranceClear, math::length(fromEntrance));
            // Aushub liegt meist ungleichmäßig, eher auf einer Seite (Richtung fest je Nest)
            float dumpAng = AntUtil::DumpAngle(doors.Near(grid, c));
            float side = math::dot(math::normalizesafe(fromEntrance), float2(math::cos(dumpAng), math::sin(dumpAng)));
            farAway *= math::saturate((1.0f + p.dumpSide * side) / (1.0f + p.dumpSide));
            if (farAway <= 0.0f || a.rng.NextFloat() > farAway) return false;

            // Nur auf festem, fast ebenem Grund ablegen – nicht an einer Lochkante, sonst rieselt das Korn zurück.
            int holes = 0;
            for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int3 q = c + int3(dx, -1, dz);
                if (grid.InBounds(q) && cells[grid.Index(q)] == CellType::Air) holes++;
            }
            const bool press = p.pressBuild > 0.0f && a.carriedMoisture > stickMoisture && buildPher[ci] >= p.pressBuild; // drückt den Krümel fest: hält auch auf einer schmalen Säule
            if (holes > 2 && !roof && !press) return false;

            // Khuong 2016: Ablegen je s = 0,025 + 0,11 · n (n = lose Krümel ringsum), frischer Bauduft verstärkt es.
            int looseNear = LooseAround(c);
            float rate = (p.khDrop0 + p.khDropN * (float)looseNear) * (1.0f + p.buildBoost * buildPher[ci])
                         / (1.0f + p.entranceAvoid * digPher[ci]);
            float stepSec = grid.cell / math::max(1e-4f, p.antSpeed * a.pace);
            prob = 1.0f - math::exp(-rate * stepSec);
        }

        return a.rng.NextFloat() < prob && !(atSurface && (NearLiquid(c) || KeepClear(c)));
    }

    /// Auch die anderen Eingänge bleiben frei, ebenso Schalen und Steine: im Umkreis von 7 mm wird nichts abgelegt.
    bool AntDecideJob::KeepClear(int3 c) const
    {
        static const int2 Ring[16] = { int2(3, 0), int2(2, 2), int2(0, 3), int2(-2, 2), int2(-3, 0), int2(-2, -2), int2(0, -3), int2(2, -2),
                                       int2(7, 0), int2(5, 5), int2(0, 7), int2(-5, 5), int2(-7, 0), int2(-5, -5), int2(0, -7), int2(5, -5) };
        for (const int2& r : Ring)
        {
            const int3 q = c + int3(r.x, 0, r.y);
            if (!grid.InBounds(q)) continue;
            const int H = heightMap[grid.Column(q)];
            if (H < initialHeight[grid.Column(q)] - 2 || (H > 0 && cells[grid.Index(int3(q.x, H - 1, q.z))] == CellType::Solid)) return true;
        }
        return false;
    }

    /// Weniger als 10 mm bis zum Wasser: dort trägt das Ufer keinen Aushub. Der Haufen bräche an der Wasserkante als senkrechte Wand ab.
    bool AntDecideJob::NearLiquid(int3 c)
    {
        if (!liquid.IsCreated() || liquid.Length() == 0) return false;
        for (int dz = -10; dz <= 10; dz += 2)
        for (int dx = -10; dx <= 10; dx += 2)
            if (dx * dx + dz * dz <= 100 && grid.InBounds(c + int3(dx, 0, dz)) && liquid[grid.Column(c + int3(dx, 0, dz))] != 0) return true;
        return false;
    }

    bool AntDecideJob::Backfill(Ant& a, int3 c, int ci)
    {
        // Wiederverfüllen (García Ibarra 2023: ca. 2 % des Nests, oben 1–7 cm): Aushub landet manchmal in einem
        // verlassenen Gang-Ende oben im Nest statt draußen. Nur in Sackgassen ohne frischen Grabduft und außerhalb
        // von Kammern, damit kein Weg versperrt wird.
        if (p.backfillChance <= 0.0f || digPher[ci] > 0.05f || distOut[ci] == Far) return false;
        float depth = (float)(initialHeight[grid.Column(c)] - c.y);
        if (depth < 10.0f || depth > p.backfillDepth) return false;
        int open = 0;
        for (int k = 0; k < 6; k++)
        {
            int3 d = k == 0 ? int3(1, 0, 0) : k == 1 ? int3(-1, 0, 0) : k == 2 ? int3(0, 1, 0) : k == 3 ? int3(0, -1, 0) : k == 4 ? int3(0, 0, 1) : int3(0, 0, -1);
            if (IsAirIn(c + d)) open++;
        }
        if (open > 2) return false; // kein Gang-Ende
        if (Openness(c, 2, p.glassOpenness) > 40.0f) return false;
        for (int k = 0; k < chambers.Length(); k++)
            if (chambers[k].w > 0.0f && ChamberUtil::Inside(c, chambers[k], shapes[k])) return false;
        return a.rng.NextFloat() < p.backfillChance;
    }

    // ======================================================================== AntApplyJob

    bool AntApplyJob::InAnyChamber(int3 q)
    {
        for (int k = 0; k < chambers.Length(); k++)
            if (ChamberUtil::Inside(q, chambers[k], shapes[k])) return true;
        return false;
    }

    void AntApplyJob::MaybePlanChamber(int3 dug, Random& rng, bool atTip)
    {
        int resting = math::max(1, stats[AntStat::Resting]);
        float need = 1.0f + 8.0f * math::saturate(stats[AntStat::Homeless] / (float)resting);
        int depth = initialHeight[grid.Column(dug)] - dug.y;
        // Kammern eher in der Tiefe (dort liegt bei echten Nestern der meiste Hohlraum)
        float depthFrac = math::saturate(depth / math::max(1.0f, 0.8f * initialHeight[grid.Column(dug)]));
        if (!atTip && rng.NextFloat() >= p.chamberChance * need * (0.4f + 1.2f * depthFrac) * (1.0f - p.deepFirst * math::saturate(6.0f * deepen))) return;
        if (depth < p.chamberMinDepth || (depth < p.chamberLow && stats[AntStat::MaxDepth] < 2.5f * p.chamberLow)) return;
        if (dug.y < p.bottomMargin * 0.5f + p.chamberHeight + 1) return;
        if (p.chamberAside < 1.0f && math::length(float2((dug - doors.Near(grid, dug)).xz())) < 15.0f && rng.NextFloat() >= p.chamberAside) return;
        int free = -1, have = 0;
        float next = math::FLOAT_MAX; // so weit ist die Wand der nächsten Kammer weg
        for (int k = 0; k < chambers.Length(); k++)
        {
            float4 ch = chambers[k];
            if (ch.w <= 0.0f) { if (free < 0) free = k; continue; }
            if ((float)++have >= p.chamberMax) return;
            float3 d = float3(dug) - ch.xyz();
            d.y *= 2.0f; // übereinander brauchen Kammern weniger Abstand als nebeneinander
            // Neben der großen Hauptkammer bleibt eine Wand stehen, sonst wird aus mehreren Kammern eine Halle, deren Decke herunterbricht
            const float half = math::max(shapes[k].x, shapes[k].z);
            if (math::length(d) < math::max(p.chamberSpacing, p.chamberMain > 0.0f && half >= 0.9f * p.chamberMain ? half + 9.0f : 0.0f)) return;
            next = math::min(next, math::length(d) - half);
        }
        if (free < 0) return;
        bool main = p.chamberMain > 0.0f && have >= 2 && next >= p.chamberMain + 2.0f; // steht das Netz, bekommt jedes Nest eine große Hauptkammer
        for (int k = 0; main && k < chambers.Length(); k++)
            main = chambers[k].w <= 0.0f || math::max(shapes[k].x, shapes[k].z) < 0.9f * p.chamberMain;

        // Jede Kammer anders: meist mittelgroß, manchmal groß, tiefer etwas kleiner; verschieden hoch (4–8 mm)
        // und meist länglich (echte Kammern: bauchig bis langgezogen, García Ibarra 2023, Lasius neoniger).
        float u = rng.NextFloat();
        float r = math::lerp(p.chamberRadiusMin, p.chamberRadiusMax, u * u);
        if (rng.NextFloat() < 0.2f) r *= 1.5f;
        float soil = math::max(1.0f, (float)initialHeight[grid.Column(dug)]);
        r *= ChamberUtil::DepthScale(depth / soil);
        if (main) r = math::max(r, p.chamberMain);
        else if (p.chamberMain > 0.0f) r = math::min(r, math::max(p.chamberRadiusMin, next - 2.0f)); // keine Kammer frisst sich in die nächste
        // Höhe 4,4–7,6 mm (CT-Scans): größere Kammern sind auch dicker
        float halfH = math::clamp(p.chamberHeight * (0.55f + 0.05f * r) * rng.NextFloat(0.85f, 1.15f), 2.8f, 4.2f);
        float3 center = float3(dug);
        float4 shape;
        bool glass = false;
        // Liegt die Grabstelle schon fast am Glas, wird die Kammer direkt ans Glas gelegt (dann sieht man sie).
        int gx = math::min(dug.x - grid.WallLo(dug.x), grid.WallHi(dug.x) - 1 - dug.x), gz = math::min(dug.z, grid.size.z - 1 - dug.z);
        if (grid.Round() && grid.WallDist(dug.x, dug.z) <= 3)
        {
            glass = true;
            float2 at = grid.OnRim((float)dug.x, (float)dug.z, 1.5f);
            center.x = at.x; center.z = at.y;
            shape = float4(r * rng.NextFloat(1.0f, 1.4f), halfH, r * 0.7f, p.chamberStart);
        }
        else if (!grid.Round() && math::min(gx, gz) <= 3)
        {
            glass = true;
            if (gz <= gx)
            {
                center.z = dug.z < grid.size.z / 2 ? 1.0f : grid.size.z - 2.0f;
                shape = float4(r * rng.NextFloat(1.0f, 1.4f), halfH, r * 0.7f, p.chamberStart);
            }
            else
            {
                center.x = dug.x < (grid.WallLo(dug.x) + grid.WallHi(dug.x)) / 2 ? grid.WallLo(dug.x) + 1.0f : grid.WallHi(dug.x) - 2.0f;
                shape = float4(r * 0.7f, halfH, r * rng.NextFloat(1.0f, 1.4f), p.chamberStart);
            }
        }
        else
        {
            // C# wertet die Argumente von links nach rechts aus: erst x, dann z
            float sx = r * rng.NextFloat(1.0f, 1.4f);
            float sz = r * rng.NextFloat(0.65f, 0.95f);
            if (p.chamberMain > 0.0f) { sx = math::min(sx, 1.25f * p.chamberMain); sz = math::min(sz, 0.65f * p.chamberMain); } // große Kammern sind lang, aber schmal: so trägt die Decke
            shape = float4(sx, halfH, sz, p.chamberStart);
            // Kammern liegen neben dem Gang, er läuft an ihrem Rand vorbei (Tschinkel 2004)
            {
                float sn, cs;
                math::sincos(rng.NextFloat(0.0f, 2.0f * math::PI_F), sn, cs);
                center.x += cs * p.chamberSide * sz; center.z += sn * p.chamberSide * sz;
            }
        }
        if (!grid.Round()) center.x = math::clamp(center.x, grid.WallLo(dug.x) + 1.0f, grid.WallHi(dug.x) - 2.0f);
        if (!grid.Round()) center.z = math::clamp(center.z, 1.0f, grid.size.z - 2.0f);
        // Kammer am Ende eines Gangs: meist nur ein weiterer Ausgang (sie liegt am Ende, nicht unterwegs)
        int exits;
        if (atTip) exits = rng.NextFloat() < 0.4f ? 1 : 0;
        else
        {
            int e1 = rng.NextFloat() < 0.5f ? 1 : 0;
            int e2 = rng.NextFloat() < 0.2f ? 1 : 0;
            exits = 1 + e1 + e2;
        }
        chambers[free] = float4(center, 1.0f + exits + (glass ? ChamberUtil::GlassW(grid, center.x, center.z) : 0.0f));
        shapes[free] = shape;
        if (atTip) stats[AntStat::TipChambers] = stats[AntStat::TipChambers] + 1;
    }

    void AntDecideNoteJob::Execute(int i)
    {
        decide.Execute(i);
        const Ant& a = decide.ants[i];
        AntNote note;
        if (a.state != AntState::Unborn)
        {
            const AntIntent& it = decide.intents[i];
            note.flags = AntNote::Alive;
            if (foodOn != 0 && a.state != AntState::Queen)
            {
                note.reserve = decide.food[i].reserve;
                note.flags |= AntNote::Fed;
                if (a.state == AntState::Forage && a.age < foragerAge) note.flags |= AntNote::Recruit;
                if (a.foodKnown != 0) note.flags |= AntNote::Knows;
            }
            const bool trail = it.moved == 1 && (a.state == AntState::Carry || (forageOn == 0 && a.state == AntState::Forage && a.foodTrip == 1));
            if (it.action != AntIntent::None || a.foodTrip == 2 || trail || a.state == AntState::CorpseCarry || a.state == AntState::BroodCarry || !soil.IsAir(a.cell))
                note.flags |= AntNote::Work;
        }
        notes[i] = note;
    }

    /// Seitengang weitertreiben: 3 × 3 mm weit, alle 7 mm ein Stück anders gerichtet, manchmal gegabelt (Leckie 2025: 57 % der
    /// Ganglänge flacher als 15 Grad, alle 1 bis 1,5 cm eine Kreuzung, Querschnitt im Mittel gut 9 mm²). Im Zeitraffer schafft eine
    /// Handlung ein ganzes Stück, in Echtzeit nur die eine Zelle. Gibt zurück, wie viele Viertel-Ladungen zusätzlich wegkamen.
    int AntApplyJob::DriveGallery(int3 at, int3 dir, int rem, byte mark, Random& rng)
    {
        int got = 0, cells = 1;
        int most = book >= 2.0f ? (int)math::max(p.tunnelBook, 25.0f) : 1;
        if (book >= 2.0f && dir.y > 0 && initialHeight[grid.Column(at)] - at.y >= 0) most = 45; // ein Aufstieg geht zügig ins Freie
        for (int step = 0; step < 16; step++)
        {
            // Querschnitt: die acht Zellen ringsum. In Echtzeit werden sie nur vorgezeichnet, sonst passt keine Ameise durch.
            const int3 u = dir.x != 0 && dir.z != 0 ? int3(dir.x, 0, -dir.z) : dir.x != 0 ? int3(0, 0, 1) : int3(1, 0, 0);
            // Schräg liegt die nächste Zelle nur über Eck: ohne die zwei Zellen dazwischen hat sie keine freie Fläche, und der Gang bliebe stecken.
            const bool skew = dir.x != 0 && dir.z != 0;
            const bool bulge = p.galleryWander > 0.0f && dir.y <= 0 && (math::hash(uint3((uint)(at.x / 6), (uint)(at.y / 6), (uint)(at.z / 6))) % 100u) < 12u; // manche Stücke sind weiter
            for (int h = skew ? -2 : 0; h < (bulge ? 14 : 9); h++)
            {
                const int iy = 1 - math::max(h, 0) / 3, iu = math::max(h, 0) % 3 - 1;
                const int3 q = h >= 9 ? at + (h == 9 ? u * 2 : h == 10 ? u * -2 : h == 11 ? int3(0, 2, 0) : h == 12 ? u * 2 + int3(0, -1, 0) : u * -2 + int3(0, -1, 0)) : h == -2 ? at + int3(dir.x, dir.y, 0) : h == -1 ? at + int3(0, dir.y, dir.z) : at + u * iu + int3(0, iy, 0);
                if (h >= 0 && iu != 0 && iy == 1 && dir.y <= 0 && p.galleryWander > 0.0f && rng.NextFloat() < 0.6f) continue; // gewölbte Decke
                if ((h >= 0 && iu == 0 && iy == 0) || !grid.InBounds(q) || (float)q.y <= p.bottomMargin) continue;
                const int k = grid.Index(q);
                const bool rise = dir.y > 0 && book >= 2.0f; // der Aufstieg nimmt auch lose Krümel und schon vorgezeichnete Zellen mit
                if ((soil.cells[k] != CellType::Soil && !(rise && soil.cells[k] == CellType::Loose)) || (exitMark[k] != 0 && !rise) || (dir.y <= 0 && q.y >= initialHeight[grid.Column(q)] - 6) || SoilWater::InWetZone(grid, wetZone, q)) continue;
                if (cells < most || rise) { exitMark[k] = 0; float m; int n = 0; while (n < 4 && got < 240 && soil.TakeLoad(k, m)) { got++; n++; } if (n > 0) cells++; }
                else exitMark[k] = (byte)(mark & 31);
            }
            if (dir.y > 0) // ein neuer Eingang geht bis an die Oberfläche, dabei windet er sich leicht
            {
                rem = 7;
                if (rng.NextFloat() < 0.12f)
                {
                    const int t = rng.NextFloat() < 0.5f ? 1 : -1;
                    dir = int3(-dir.z * t, 1, dir.x * t); // schräg über Eck bliebe der Aufstieg zu eng zum Hineinkommen
                }
            }
            if (rem <= 1) // Marken ohne Rest sind nur der Querschnitt
            {
                if (digDemand <= p.exitDemand || rng.NextFloat() >= p.galleryGo) { MaybePlanChamber(at, rng, true); return got; } // hier endet der Gang, oft in einer Kammer
                if (rng.NextFloat() < p.galleryRoom) MaybePlanChamber(at, rng, true);
                rem = p.galleryWander > 0.0f ? rng.NextInt(3, 8) : 7;
                const int3 before = dir;
                // Drei Richtungen zur Wahl. Am liebsten dorthin, wo weit und breit noch kein Gang ist, und eher vom Schacht weg:
                // so entstehen lange Galerien mit Erde dazwischen statt eines Schwamms.
                const float2 from = float2((at - doors.Near(grid, at)).xz());
                int3 best = before, second = before;
                float top = -1.0f, next2 = -1.0f;
                const bool shaft = deepen > 0.0f && initialHeight[grid.Column(at)] - at.y >= stats[AntStat::MaxDepth] - 12; // der Schacht am tiefsten Ende windet sich um die Nestmitte, statt schräg davonzulaufen
                for (int turn = -1; turn <= 1; turn++)
                {
                    const int3 o = Bend(before, turn, rng, shaft ? p.galleryDeep : p.galleryDown);
                    const int room = AntUtil::FreeSoil(grid, soil.cells, wetZone, initialHeight, at, o, shaft ? 3 : (int)p.galleryGap); // der Schacht darf dichter an anderen Gängen vorbei, sonst bliebe er an ihnen hängen
                    const float out = math::dot(math::normalizesafe(from), math::normalizesafe(float2((float)o.x, (float)o.z)));
                    const float score = (float)room + p.galleryOut * out * (shaft && p.shaftReach > 0.0f ? math::max(-2.0f, 1.0f - math::length(from) / p.shaftReach) : 1.0f - math::length(from) / p.galleryReach) + rng.NextFloat(0.0f, 5.0f);
                    if (room < 6) continue;
                    if (score > top) { next2 = top; second = best; top = score; best = o; }
                    else if (score > next2) { next2 = score; second = o; }
                }
                if (top < 0.0f && rng.NextFloat() >= p.galleryLoop) { MaybePlanChamber(at, rng, true); return got; } // ringsum schon Gänge: hier ist Schluss
                dir = best;
                if (next2 >= 0.0f && rng.NextFloat() < p.galleryFork) // Gabelung: ein zweiter Gang zur anderen Seite
                {
                    const int3 q = at + second * 2;
                    if (grid.InBounds(q) && soil.cells[grid.Index(q)] == CellType::Soil && exitMark[grid.Index(q)] == 0) exitMark[grid.Index(q)] = (byte)((AntUtil::DirIndex(second) + 1) | (6 << 5));
                }
            }
            // Von Hand gegraben, nicht gebohrt: Der Gang weicht immer wieder um eine Zelle zur Seite oder in der Höhe aus
            int3 next = at + dir;
            if (p.galleryWander > 0.0f && dir.y <= 0)
            {
                const float w = rng.NextFloat();
                if (w < p.galleryWander) next += u * (w < 0.5f * p.galleryWander ? 1 : -1);
                else if (dir.y == 0 && w < 1.5f * p.galleryWander) next.y += w < 1.2f * p.galleryWander ? 1 : -1;
                if (grid.InBounds(next) && next.y >= initialHeight[grid.Column(next)] - 6) next = at + dir;
            }
            else if (p.galleryWander > 0.0f && book >= 2.0f && dir.y > 0) // auch der Aufstieg: mal flacher, mal steiler, mal ein Stück zur Seite
            {
                const float w = rng.NextFloat();
                if (w < p.galleryWander) next += u * (w < 0.5f * p.galleryWander ? 1 : -1);
                else if (w < 1.7f * p.galleryWander) next = at + int3(dir.x, 0, dir.z);
                else if (w < 2.2f * p.galleryWander) next = at + int3(0, 1, 0);
            }
            if (!grid.InBounds(next) || (float)next.y <= p.bottomMargin || SoilWater::InWetZone(grid, wetZone, next)) return got;
            if (dir.y > 0 && next.y >= heightMap[grid.Column(next)]) { Scent(at, dir, 0.0f); return got; } // offen, die Baustelle ist fertig
            const int nx = grid.Index(next);
            // Gleich dahinter liegt schon ein Gang: meist aufhören, manchmal durchbrechen (Ringe)
            if (dir.y <= 0 && (soil.IsAir(next + dir * 2) || soil.IsAir(next + dir * 3)) && rng.NextFloat() >= p.galleryLoop) return got;
            rem--;
            const byte go = (byte)((AntUtil::DirIndex(dir) + 1) | (math::clamp(rem, 1, 7) << 5));
            if (soil.IsAir(next)) { at = next; if (cells >= most && dir.y <= 0) return got; continue; } // ein Aufstieg darf nicht ohne neue Marke enden
            if (cells >= most) Scent(at, dir, dir.y > 0 ? 12.0f : deepen > 0.0f && initialHeight[grid.Column(at)] - at.y >= stats[AntStat::MaxDepth] - 12 ? 14.0f : 5.0f); // riecht stark und weit, damit der Aufstieg nicht liegen bleibt
            const bool earth = soil.cells[nx] == CellType::Soil || (dir.y > 0 && soil.cells[nx] == CellType::Loose);
            if (cells >= most || !earth) { if (earth) exitMark[nx] = go; return got; }
            float m; int n = 0;
            while (n < 4 && soil.TakeLoad(nx, m)) { got++; n++; }
            if (!soil.IsAir(next)) { exitMark[nx] = go; return got; }
            exitMark[nx] = 0; cells++;
            digPher[nx] = math::max(digPher[nx], math::min(digPher[nx] + p.digDeposit, 5.0f)); pherBlock[nx / PherBlock] = 1;
            at = next; mark = go;
        }
        return got;
    }

    bool AntApplyJob::Untouched(int3 q, int3 d, int length) const
    {
        for (int k = 2; k <= length; k++)
        {
            const int3 c = q + d * k;
            if (!grid.InBounds(c)) return k > 5; // am Glas ist Schluss
            const int w = k < 4 ? 1 : 3;
            for (int o = 0; o < 5; o++)
                if (soil.IsAir(c + (o == 0 ? int3(0, 0, 0) : o == 1 ? int3(0, w, 0) : o == 2 ? int3(0, -w, 0) : o == 3 ? int3(-d.z * w, 0, d.x * w) : int3(d.z * w, 0, -d.x * w)))) return false;
        }
        return true;
    }

    int AntApplyJob::Shoulder(int3 c) const
    {
        int n = 0;
        for (int k = 0; k < 9; k++)
        {
            const int3 q = c + int3(k % 3 - 1, 0, k / 3 - 1);
            if (k != 4 && (!grid.InBounds(q) || heightMap[grid.Column(q)] >= c.y - 1)) n++;
        }
        return n;
    }

    void AntApplyJob::Scent(int3 at, int3 dir, float strength)
    {
        for (int back = 0; back < 24; back++)
        {
            const int3 c = at - dir * back;
            if (!grid.InBounds(c) || !soil.IsAir(c)) break;
            const int k = grid.Index(c);
            digPher[k] = strength > 0.0f ? math::max(digPher[k], strength - 0.3f * (float)back) : math::min(digPher[k], 1.0f);
            pherBlock[k / PherBlock] = 1;
        }
    }

    int3 AntApplyJob::Bend(int3 dir, int turn, Random& rng, float down) const
    {
        // Um 45 Grad drehen (oder weiter geradeaus), meist waagerecht, sonst schräg nach unten
        int3 d = dir;
        if (turn != 0 && rng.NextFloat() < 0.7f)
        {
            const float c = 0.7071f, sx = (float)dir.x * c - (float)dir.z * c * turn, sz = (float)dir.x * c * turn + (float)dir.z * c;
            d = int3(math::clamp((int)math::round(sx * 1.2f), -1, 1), 0, math::clamp((int)math::round(sz * 1.2f), -1, 1)); // höchstens eine Zelle weit: Sonst springt der Gang und lässt Erde zwischen zwei Scheiben stehen
            if (d.x == 0 && d.z == 0) d = dir;
        }
        d.y = rng.NextFloat() < down ? -1 : 0;
        return d;
    }

    void AntApplyJob::Execute()
    {
        float excite = recruit[0] * math::exp(-dt / math::max(1.0f, p.recruitTime));
        float hungerSum = 0.0f;
        int fed = 0, hungry = 0, recruits = 0, know = 0;
        float hunger = recruit[1];
        if (tipRequest[0] >= 0)
        {
            Random trng = Random(math::hash(int2((int)tick, tipRequest[0])) | 1u);
            MaybePlanChamber(grid.Coord(tipRequest[0]), trng, true);
            tipRequest[0] = -1;
        }
        if (tick % 100 == 0 && forageOn == 0) // Futterspur verfliegt
        {
            float f = math::pow(0.5f, 100.0f * dt / math::max(1.0f, p.foodTrailHalfLife));
            for (int k = 0; k < foodTrail.Length(); k++)
            {
                float v = foodTrail[k];
                if (v != 0.0f) foodTrail[k] = v * f < 0.01f ? 0.0f : v * f;
            }
        }
        bool filled = false; // hat in diesem Tick schon jemand abgelegt? Dann kann eine verschüttet sein, die beim Notieren noch frei stand
        for (int i = 0; i < ants.Length(); i++)
        {
            if (notes != nullptr)
            {
                const AntNote note = notes[i];
                if ((note.flags & AntNote::Alive) == 0) continue;
                if ((note.flags & AntNote::Work) == 0 && !(filled && !soil.IsAir(ants[i].cell)))
                {
                    if ((note.flags & AntNote::Fed) == 0) continue;
                    hungerSum += 1.0f - note.reserve; fed++;
                    if (note.reserve < 0.25f) hungry++;
                    if ((note.flags & AntNote::Recruit) != 0) recruits++;
                    if ((note.flags & AntNote::Knows) != 0) know++;
                    continue;
                }
            }
            Ant a = ants[i];
            if (a.state == AntState::Unborn) continue;
            AntIntent it = intents[i];

            if (foodOn != 0 && a.state != AntState::Queen)
            {
                float r = food[i].reserve;
                hungerSum += 1.0f - r; fed++;
                if (r < 0.25f) hungry++;
                if (a.state == AntState::Forage && a.age < p.foragerAge) recruits++;
                if (a.foodKnown != 0) know++;
            }
            // Heimgekehrte Sammlerin mit vollem Kropf: regt im Nest weitere zur Futtersuche an
            if (a.foodTrip == 2)
            {
                a.foodTrip = 0;
                excite += 1.0f;
                stats[AntStat::FoodTrips] = stats[AntStat::FoodTrips] + 1;
            }
            // Auf dem Heimweg mit vollem Kropf legt sie eine Duftspur (mehr, wenn die Kolonie hungert)
            if (forageOn == 0 && it.moved == 1 && a.state == AntState::Forage && a.foodTrip == 1 &&
                AntUtil::AtSurface(grid, heightMap, initialHeight, a.prev))
            {
                int col = grid.Column(a.prev);
                foodTrail[col] = math::min(foodTrail[col] + p.foodTrailDeposit * (0.5f + hunger), 5.0f);
            }

            if (it.action == AntIntent::Dig)
            {
                byte mark = exitMark[it.target];
                int3 dugCell = grid.Coord(it.target);
                bool chamberCell = mark == 0 && InAnyChamber(dugCell);
                const bool firm = soil.cells[it.target] == CellType::Soil; // Wer nur nachgerutschte Krümel wegräumt, gräbt nicht weiter in den Boden
                float grainMoisture = 0.0f;
                bool useLoads = p.quarterLoads != 0 && soil.fill.IsCreated() && i < carryLoads.Length();
                int got = 0;
                if (useLoads)
                {
                    // Viertel-Ladungen: normale Arbeiterin 1, große 2 (Sandphysik: Zelle bleibt Wand, bis sie leer ist)
                    int want = a.capacity >= p.bigLoadCapacity ? 2 : 1;
                    // Zeitraffer: eine Handlung zählt book-fach (Doc: Ladungen Z-fach verbuchen), Rest per Zufall
                    float bw = (float)want * math::max(1.0f, book);
                    want = (int)bw;
                    if (a.rng.NextFloat() < bw - (float)want) want++;
                    want = math::min(want, 250);
                    float mSum = 0.0f, m = 0.0f;
                    while (got < want && soil.TakeLoad(it.target, m)) { mSum += m; got++; }
                    // Im Zeitraffer steht eine Handlung für viele Ladungen: beim Ausbau einer Kammer schält sie auch die Zellen daneben ab.
                    // Im Gang nicht, dort würde er zu weit. Nur am tiefsten Ende nimmt sie die Zelle darunter mit, solange das Nest zu flach ist.
                    const bool emptied = got == 4; // die ganze Zelle ist weg
                    if (chamberCell && emptied && book >= 2.0f && soil.IsAir(dugCell))
                    {
                        // Von der gegrabenen Zelle aus nach außen, so bleibt alles, was wegkommt, zusammenhängend und erreichbar
                        int3 open[48];
                        const int most = math::min((int)p.chamberBook, 48);
                        int cells = 1;
                        open[0] = dugCell;
                        for (int o = 0; o < cells && cells < most; o++) for (int f = 0; f < 6 && cells < most; f++)
                        {
                            const int3 q = open[o] + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 0, 1) : f == 3 ? int3(0, 0, -1) : f == 4 ? int3(0, -1, 0) : int3(0, 1, 0));
                            if (!grid.InBounds(q) || soil.cells[grid.Index(q)] != CellType::Soil || exitMark[grid.Index(q)] != 0 || !InAnyChamber(q)) continue;
                            int n = 0;
                            while (n < 4 && soil.TakeLoad(grid.Index(q), m)) { mSum += m; got++; n++; }
                            if (n > 0) open[cells++] = q;
                        }
                    }
                    // Im Gang treibt sie im Zeitraffer das ganze Gang-Ende voran statt nur eine Zelle: mit, was neben der gegrabenen Zelle liegt
                    // und hinter sich schon Gang hat. So bleibt der Querschnitt, wie er ist, und der Gang wird nicht zum Spalt.
                    if (!chamberCell && firm && mark == 0 && emptied && book >= 2.0f && p.tunnelBook > 1.0f && soil.IsAir(dugCell))
                    {
                        const int3 d = dugCell - a.cell, ad = int3(std::abs(d.x), std::abs(d.y), std::abs(d.z));
                        const int axis = ad.y >= ad.x && ad.y >= ad.z ? 1 : ad.x >= ad.z ? 0 : 2;
                        const int3 fwd = axis == 0 ? int3(d.x > 0 ? 1 : -1, 0, 0) : axis == 1 ? int3(0, d.y > 0 ? 1 : -1, 0) : int3(0, 0, d.z > 0 ? 1 : -1);
                        const int3 u = axis == 0 ? int3(0, 1, 0) : int3(1, 0, 0), v = axis == 2 ? int3(0, 1, 0) : int3(0, 0, 1);
                        const int most = (int)math::round(math::lerp(1.0f, p.tunnelBook, math::saturate((book - 1.0f) / 3.0f)));
                        int cells = 1;
                        int3 mid = dugCell;
                        for (int step = 0; step < 6 && cells < most; step++)
                        {
                            for (int ring = step == 0 ? 1 : 0; ring <= 2 && cells < most; ring++) // erst die Mitte, dann die vier direkten Nachbarn, dann die Ecken
                                for (int iu = -1; iu <= 1; iu++) for (int iv = -1; iv <= 1; iv++)
                                {
                                    if (cells >= most || std::abs(iu) + std::abs(iv) != ring) continue;
                                    const int3 q = mid + u * iu + v * iv, behind = q - fwd, ahead = q + fwd * 2;
                                    if (!grid.InBounds(q) || !grid.InBounds(behind) || !grid.InBounds(ahead) || (float)q.y <= p.bottomMargin) continue;
                                    const int k = grid.Index(q);
                                    if (soil.cells[k] != CellType::Soil || exitMark[k] != 0 || !soil.IsAir(behind) || soil.IsAir(ahead) || q.y >= initialHeight[grid.Column(q)] - 1) continue;
                                    int n = 0;
                                    while (n < 4 && soil.TakeLoad(k, m)) { mSum += m; got++; n++; }
                                    if (n > 0) cells++;
                                }
                            // Erst muss das Gang-Ende breit genug sein: sonst wächst ein 1 mm enger Spalt nach unten, in den keine Ameise passt,
                            // und die Kolonie gräbt nie wieder weiter
                            int wide = 0;
                            for (int iu = -1; iu <= 1; iu++) for (int iv = -1; iv <= 1; iv++) wide += soil.IsAir(mid + u * iu + v * iv) ? 1 : 0;
                            if (wide < 5) break;
                            mid += d; // in derselben schrägen Richtung weiter
                            if (!grid.InBounds(mid) || InAnyChamber(mid)) break;
                        }
                    }
                    // Nachgerutschte Krümel: im Zeitraffer räumt sie das Häufchen weg, nicht nur einen Krümel
                    if (mark == 0 && !firm && book >= 2.0f && soil.IsAir(dugCell))
                        for (int dz = -2; dz <= 2; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -2; dx <= 2; dx++)
                        {
                            const int3 q = dugCell + int3(dx, dy, dz);
                            if (!grid.InBounds(q) || soil.cells[grid.Index(q)] != CellType::Loose || q.y >= initialHeight[grid.Column(q)]) continue;
                            for (int n = 0; n < 4 && got < 100 && soil.TakeLoad(grid.Index(q), m); n++) { mSum += m; got++; }
                        }
                    // Der vorgezeichnete Querschnitt eines Gangs: im Zeitraffer nimmt sie auch die Zellen daneben mit
                    if (mark != 0 && (mark >> 5) == 0 && emptied && book >= 2.0f && soil.IsAir(dugCell))
                    {
                        int3 open[24];
                        int cells = 1;
                        open[0] = dugCell;
                        for (int o = 0; o < cells && cells < 24; o++) for (int f = 0; f < 6 && cells < 24; f++)
                        {
                            const int3 q = open[o] + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 0, 1) : f == 3 ? int3(0, 0, -1) : f == 4 ? int3(0, -1, 0) : int3(0, 1, 0));
                            if (!grid.InBounds(q)) continue;
                            const int k = grid.Index(q);
                            if (exitMark[k] == 0 || (exitMark[k] >> 5) != 0 || soil.cells[k] != CellType::Soil) continue;
                            int n = 0;
                            while (n < 4 && soil.TakeLoad(k, m)) { mSum += m; got++; n++; }
                            if (soil.IsAir(q)) exitMark[k] = 0;
                            if (n > 0) open[cells++] = q;
                        }
                    }
                    if (!chamberCell && firm && emptied && book >= 2.0f && deepen > 0.0f && soil.IsAir(dugCell) && a.rng.NextFloat() < p.shaftBook &&
                        initialHeight[grid.Column(dugCell)] - dugCell.y >= stats[AntStat::MaxDepth] - 3 && (float)dugCell.y > p.bottomMargin)
                    {
                        const int q = grid.Index(dugCell + int3(0, -1, 0));
                        if (soil.cells[q] == CellType::Soil && exitMark[q] == 0) for (int n = 0; n < 4 && soil.TakeLoad(q, m); n++) { mSum += m; got++; }
                    }
                    if (got > 0) grainMoisture = mSum / (float)got;
                }
                if (useLoads ? got > 0 : soil.TakeGrain(it.target, grainMoisture))
                {
                    if (useLoads) carryLoads[i] = (byte)got;
                    a.carriedMoisture = grainMoisture;
                    a.state = AntState::Carry;
                    a.surfaceSteps = 0;
                    a.carryTime = 0.0f;
                    a.grains++;
                    stats[AntStat::Dug] = stats[AntStat::Dug] + 1;
                    if (zoneDig.IsCreated()) { int z = zones.Index(dugCell); zoneDig[z] = zoneDig[z] + 1.0f; }
                    int ci = grid.Index(a.cell);
                    digPher[it.target] = math::max(digPher[it.target], math::min(digPher[it.target] + p.digDeposit, 5.0f));
                    digPher[ci] = math::max(digPher[ci], math::min(digPher[ci] + 0.5f * p.digDeposit, 5.0f));
                    pherBlock[it.target / PherBlock] = 1; pherBlock[ci / PherBlock] = 1;
                    // Viertel-Ladungen: solange die Zelle noch nicht leer ist, bleibt sie vorgezeichnet (sonst rückte die Marke
                    // hinter eine noch feste Zelle, und niemand käme mehr heran)
                    if (mark != 0 && !soil.IsAir(dugCell)) { }
                    else if (mark != 0)
                    {
                        // Vorgezeichneten Ausgang ein Stück weiterführen
                        exitMark[it.target] = 0;
                        int rem = mark >> 5;
                        int3 dir = AntUtil::DirFromIndex((mark & 31) - 1);
                        // Ausgänge nach oben (neuer Nesteingang) werden bis an die Oberfläche vorgezeichnet
                        bool up = dir.y > 0 && dugCell.y < initialHeight[grid.Column(dugCell)] - 1;
                        if (p.galleryGo > 0.0f && rem > 0 && (dir.y <= 0 || p.galleryUp > 0.0f) && !chamberCell && (dir.y >= 0 || deepen <= 0.25f || (float)stats[AntStat::MaxDepth] > p.galleryFrom))
                            carryLoads[i] = (byte)math::min(250, (int)carryLoads[i] + DriveGallery(dugCell, dir, rem, mark, a.rng));
                        else if (rem > 0 || up)
                        {
                            int3 next = dugCell + dir;
                            if (grid.InBounds(next))
                            {
                                int nx = grid.Index(next);
                                if (!soil.IsAir(next)) exitMark[nx] = (byte)((mark & 31) | ((up ? rem : rem - 1) << 5));
                                // Schräg nach unten hat die nächste Zelle oft noch keine freie Fläche, und in ein 1 mm enges Loch
                                // passt keine Ameise: der Schacht bliebe stecken. Darum 2 bis 3 mm breit vorzeichnen (die
                                // Zellen daneben ohne Fortsetzung).
                                if (!up && dir.y < 0 && deepen > 0.25f)
                                {
                                    const int ox = dir.x != 0 ? -dir.x : (dugCell.y & 1) != 0 ? 1 : -1, oz = dir.z != 0 ? -dir.z : 1;
                                    for (int h = 0; h < 4; h++)
                                    {
                                        const int3 side = next + int3((h & 1) != 0 ? ox : 0, 0, (h & 2) != 0 ? oz : 0);
                                        if (grid.InBounds(side) && soil.cells[grid.Index(side)] == CellType::Soil && exitMark[grid.Index(side)] == 0)
                                            exitMark[grid.Index(side)] = (byte)(mark & 31);
                                    }
                                }
                            }
                        }
                    }
                    else if (!chamberCell && firm)
                    {
                        MaybePlanChamber(dugCell, a.rng, false);
                        // Ab und zu zweigt am Schacht eine Galerie ab: erst nur eine Marke an der Wand, den Rest treiben die Gräberinnen
                        if (p.galleryGo > 0.0f && digDemand > p.exitDemand && a.rng.NextFloat() < p.galleryStart * math::min(1.0f, 0.25f * math::max(1.0f, book)) * (p.galleryHigh > 0.0f ? math::exp(-math::max(0.0f, (float)(initialHeight[grid.Column(dugCell)] - dugCell.y) - p.nicheMinDepth) / p.galleryHigh) : 1.0f) && initialHeight[grid.Column(dugCell)] - dugCell.y >= (int)p.nicheMinDepth)
                        {
                            const int f = a.rng.NextInt(0, 8);
                            const int3 d = int3(f == 0 || f == 1 || f == 7 ? 1 : f >= 3 && f <= 5 ? -1 : 0, 0, f >= 1 && f <= 3 ? 1 : f >= 5 ? -1 : 0);
                            int3 q = dugCell;
                            for (int k = 0; k < 5 && soil.IsAir(q); k++) q += d;
                            if (grid.InBounds(q) && soil.cells[grid.Index(q)] == CellType::Soil && exitMark[grid.Index(q)] == 0 && soil.IsAir(q - d) && AntUtil::FreeSoil(grid, soil.cells, wetZone, initialHeight, q - d, d, (int)p.galleryGap) >= 16)
                            {
                                exitMark[grid.Index(q)] = (byte)((AntUtil::DirIndex(d) + 1) | (6 << 5));
                                const int w = grid.Index(q - d);
                                digPher[w] = math::max(digPher[w], 3.0f); pherBlock[w / PherBlock] = 1;
                            }
                        }
                    }
                }
                else if (mark != 0) exitMark[it.target] = 0;
            }
            else if (it.action == AntIntent::Drop)
            {
                filled = true;
                int3 up = a.cell + int3(0, 1, 0);
                bool canStepUp = soil.IsAir(up);
                // Kein Platz über ihr? Dann zur Seite ausweichen.
                for (int f = 0; f < 4 && !canStepUp; f++)
                {
                    int3 side = a.cell + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 0, 1) : int3(0, 0, -1));
                    if (soil.IsAir(side)) { up = side; canStepUp = true; }
                }
                bool placed = false;
                if (canStepUp && p.quarterLoads != 0 && soil.fill.IsCreated() && i < carryLoads.Length() && carryLoads[i] > 0)
                {
                    int left = carryLoads[i];
                    // Feuchte Krümel an einer frischen Baustelle draußen (Bauduft) drückt sie fest an: so entstehen steile
                    // Pfeiler und Dächer (Khuong 2016). Eine angefangene Zelle darunter wird zuerst voll.
                    if (p.pressBuild > 0.0f && a.carriedMoisture > stickMoisture && buildPher[it.target] >= p.pressBuild &&
                        AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell) && a.cell.y >= initialHeight[grid.Column(a.cell)] &&
                        a.cell.y < initialHeight[grid.Column(a.cell)] + (int)math::round(2.0f * p.roofHeight / (grid.cell * 10.0f)) && Shoulder(a.cell) >= p.pressShoulder) // höher wird nichts angedrückt, sonst wachsen Türme
                    {
                        const int3 below = a.cell + int3(0, -1, 0);
                        if (below.y >= initialHeight[grid.Column(below)])
                            while (left > 0 && !soil.IsAir(below) && soil.PressLoad(grid.Index(below), a.carriedMoisture)) left--;
                        while (left > 0 && soil.PressLoad(it.target, a.carriedMoisture)) left--;
                    }
                    while (left > 0 && soil.PlaceLoad(it.target, a.carriedMoisture)) left--;
                    placed = left == 0;
                    carryLoads[i] = (byte)left;
                }
                else if (canStepUp) placed = soil.PlaceGrain(it.target, a.carriedMoisture);
                if (placed)
                {
                    a.state = AntState::Explore;
                    a.carryTime = 0.0f;
                    stats[AntStat::Dropped] = stats[AntStat::Dropped] + 1;
                    if (zoneBuild.IsCreated() && AntUtil::AtSurface(grid, heightMap, initialHeight, up))
                    { int z = zones.Index(up); zoneBuild[z] = zoneBuild[z] + 1.0f; }
                    a.prev = up;
                    a.cell = up;
                    a.progress = 0.0f;
                    // Bauduft an der Ablagestelle (Luftzellen rund um das neue Korn)
                    for (int k = 0; k < 5; k++)
                    {
                        int3 q = up + (k == 0 ? int3::zero() : k == 1 ? int3(1, 0, 0) : k == 2 ? int3(-1, 0, 0) : k == 3 ? int3(0, 0, 1) : int3(0, 0, -1));
                        if (!grid.InBounds(q)) continue;
                        int qi = grid.Index(q);
                        buildPher[qi] = math::min(buildPher[qi] + p.buildDeposit, 5.0f);
                        pherBlock[qi / PherBlock] = 1;
                    }
                }
            }

            else if (it.action == AntIntent::DropBrood)
            {
                if (a.broodItem >= 0 && a.broodItem < brood.Length())
                {
                    Brood b = brood[a.broodItem];
                    b.cell = a.cell;
                    b.carrier = 0;
                    brood[a.broodItem] = b;
                    stats[AntStat::BroodMoved] = stats[AntStat::BroodMoved] + 1;
                }
                a.broodItem = -1;
                a.state = AntState::Rest;
                a.carryTime = 0.0f;
            }
            else if (it.action == AntIntent::PickCorpse)
            {
                int k = it.target;
                if (corpses.IsCreated() && k >= 0 && k < corpses.Length() && corpses[k].state == Corpse::Lying && corpses[k].carrier == 0)
                {
                    Corpse co = corpses[k];
                    co.carrier = i;
                    co.moves++;
                    co.cell = a.cell;
                    corpses[k] = co;
                    a.state = AntState::CorpseCarry;
                    a.broodItem = k;
                    a.carryTime = 0.0f;
                    a.surfaceSteps = 0;
                }
            }
            else if (it.action == AntIntent::DropCorpse)
            {
                int k = a.broodItem;
                if (corpses.IsCreated() && k >= 0 && k < corpses.Length())
                {
                    Corpse co = corpses[k];
                    co.cell = a.cell;
                    co.carrier = 0;
                    co.last = i;
                    co.laid = co.age;
                    if (it.target != AntIntent::HalfWay && AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell))
                    {
                        co.state = Corpse::Midden;
                        co.age = 0.0f; // ab jetzt zerfällt sie auf dem Haufen
                        stats[AntStat::CorpsesOut] = stats[AntStat::CorpsesOut] + 1;
                    }
                    corpses[k] = co;
                }
                a.broodItem = -1;
                a.state = AntState::Rest;
                a.carryTime = 0.0f;
            }

            // Trägerinnen legen eine Duftspur vom Nest bis zur Ablagestelle. Andere folgen ihr zurück zum Eingang.
            if (it.moved == 1 && a.state == AntState::Carry)
            {
                int pi = grid.Index(a.prev);
                float amount = AntUtil::AtSurface(grid, heightMap, initialHeight, a.prev) ? 0.5f * p.trailDeposit : p.trailDeposit;
                trailPher[pi] = math::min(trailPher[pi] + amount, 5.0f);
                pherBlock[pi / PherBlock] = 1;
            }

            // Verschüttet? Nach oben ausgraben.
            if (!soil.IsAir(a.cell))
            {
                int3 q = a.cell;
                while (q.y < grid.size.y - 1 && !soil.IsAir(q)) q.y++;
                a.cell = q;
                a.prev = q;
                a.progress = 0.0f;
            }

            // Getragene Leiche ist dort, wo die Trägerin ist.
            if (a.state == AntState::CorpseCarry && corpses.IsCreated() && a.broodItem >= 0 && a.broodItem < corpses.Length())
            {
                Corpse co = corpses[a.broodItem];
                co.cell = a.cell;
                corpses[a.broodItem] = co;
            }

            // Getragene Brut ist dort, wo die Amme ist.
            if (a.state == AntState::BroodCarry && a.broodItem >= 0 && a.broodItem < brood.Length())
            {
                Brood b = brood[a.broodItem];
                b.cell = a.cell;
                brood[a.broodItem] = b;
            }

            ants[i] = a;
        }
        recruit[0] = excite;
        recruit[1] = fed > 0 ? hungerSum / fed : 0.0f;
        stats[AntStat::Hungry] = hungry;
        stats[AntStat::Satiety] = fed > 0 ? (int)math::round(100.0f * (1.0f - hungerSum / fed)) : 100;
        stats[AntStat::Recruits] = recruits;
        stats[AntStat::KnowFood] = know;
    }
}
