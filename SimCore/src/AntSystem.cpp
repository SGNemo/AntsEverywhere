// Port von Assets/AntSim/Runtime/AntSystem.cs. Zeile für Zeile wie in C# (siehe SimCore/PORTING.md).
#include "antsim/AntSystem.h"
#include "antsim/AntJobs.h"
#include "antsim/AntNestJobs.h"
#include "antsim/Nutrition.h"
#include "antsim/SimWorld.h"
#include "antsim/AntBio.h"

namespace AntSim
{
    void AntSystem::Init(AntSettings* s, SoilSystem* soil, uint seed)
    {
        Dispose();
        Settings = s;
        this->seed = seed;
        p = AntParams::From(s);
        grid = soil->Grid;
        soilTop = math::max(1, soil->SoilTop);
        Deepen = 1.0f;
        GridInfo g = grid;
        DigPher = NativeArray<float>(g.CellCount());
        PherBlocks = NativeArray<byte>(g.CellCount() / PherBlock + 1); std::memset(PherBlocks.data, 1, PherBlocks.Length()); // zählt beim ersten Verfliegen
        TrailPher = NativeArray<float>(g.CellCount());
        BuildPher = NativeArray<float>(g.CellCount());
        DistOut = NewDist(g.CellCount());
        DistRest = NewDist(g.CellCount());
        DistBrood = NewDist(g.CellCount());
        DistPupa = NewDist(g.CellCount());
        DistStray = NewDist(g.CellCount());
        DistFree = NewDist(g.CellCount());
        ExitMark = NativeArray<byte>(g.CellCount());
        int qn = math::max(1024, g.CellCount());
        queueOut = NativeArray<int>(qn);
        queueRest = NativeArray<int>(qn);
        queueBrood = NativeArray<int>(qn);
        queuePupa = NativeArray<int>(qn);
        queueStray = NativeArray<int>(qn);
        queueFree = NativeArray<int>(qn);
        queueLen = NativeArray<int>(7); // 5 Schlangen, dann Zahl der Eier und Larven unter der verstreuten Brut, dann die Schlange der freien Ruheplätze
        CrowdGrid = AntSim::CrowdGrid::Create(g);
        Crowd = NativeArray<int>(CrowdGrid.Count());
        Chambers = NativeArray<float4>(MaxChambers);
        ChamberShape = NativeArray<float4>(MaxChambers);
        ChamberInfo = NativeArray<float4>(MaxChambers);
        Stats = NativeArray<int>(AntStat::Count);
        FoodTrail = NativeArray<float>(g.ColumnCount());
        Recruit = NativeArray<float>(2);
        Corpses = NativeArray<Corpse>(MaxCorpses);
        Zones = TaskZones::Create(g);
        TaskStim = NativeArray<float>(Zones.Count() * Task::Count);
        StimOn = NativeArray<byte>(Zones.Count());
        Huddle = NativeArray<int>(CrowdGrid.Count());
        ForagerRest = NativeArray<int4>(257);
        RestLoad = NativeArray<float>(CrowdGrid.Count());
        WaitMap = NativeArray<int>(g.ColumnCount());
        TaskCount = NativeArray<int>(Task::CountWithSleep);
        ZoneDig = NativeArray<float>(Zones.Count());
        ZoneBuild = NativeArray<float>(Zones.Count());
        TaskNeed = NativeArray<float>(Task::Count);
        QueenFed = NativeArray<float>(1);
        Midden = NativeArray<float4>(1);
        tipRequest = NativeArray<int>(1);
        tipRequest[0] = -1;
        noFood = NativeArray<AntFood>(1);
        noSources = NativeArray<float4>(0);
        DigDemand = 1.0f;
        SecondEntrance = int3(0, -1, 0);
        SecondAnts = SecondVolume = 0; SecondDemand = settleWait = 0.0f; SecondFound = false;

        DigFoundingChamber(soil);
        SpawnAnts(soil, math::max(1, s->antCount));
    }

    NativeArray<ushort> AntSystem::NewDist(int n)
    {
        NativeArray<ushort> a(n);
        for (int i = 0; i < n; i++) a[i] = Far;
        return a;
    }

    /// Gründungskammer: Wie bei einer echten Lasius-Kolonie hat die Königin einen kurzen Schacht mit einer
    /// kleinen Kammer gegraben, einige Zentimeter tief. Wo genau, hängt von der Nest-Nummer ab: irgendwo im Erdblock
    /// (meist im vorderen oder hinteren Drittel), bei etwa jedem dritten Nest direkt an einer Scheibe – meist vorne,
    /// manchmal hinten, links oder rechts. Mit Nestlage "Vorne" (Standard) beginnt es immer an oder bis 2 cm hinter
    /// der vorderen Scheibe. Die Kammer ist noch klein (Ausbaustufe 0,5) und wächst, sobald die Kolonie mehr Platz braucht.
    void AntSystem::DigFoundingChamber(SoilSystem* soil)
    {
        GridInfo g = grid;
        Random placeRng = Random((seed * 1664525u + 1013904223u) | 1u);
        int cx = (int)(g.size.x * placeRng.NextFloat(0.15f, 0.85f));
        int cz;
        int wall = -1; // -1 = im Block, 0 vorne, 1 hinten, 2 links, 3 rechts
        if (placeRng.NextFloat() < Settings->foundAtGlass)
        {
            float w = placeRng.NextFloat();
            wall = w < 0.5f ? 0 : w < 0.7f ? 1 : w < 0.85f ? 2 : 3;
        }
        float inner = placeRng.NextFloat(6.0f, math::max(7.0f, math::min(45.0f, g.size.z * 0.4f)));
        bool fromBack = placeRng.NextFloat() < 0.3f;
        if (Settings->nestStart == NestStart::Vorne)
        {
            // Nestlage "vorne": direkt an der Frontscheibe oder höchstens 2 cm dahinter, so sieht man das Nest von vorne
            wall = wall >= 0 ? 0 : -1;
            inner = placeRng.NextFloat(5.0f, math::max(6.0f, math::min(20.0f, g.size.z * 0.3f)));
            fromBack = false;
        }
        cz = wall == 0 ? 1 : wall == 1 ? g.size.z - 2 :
             wall >= 2 ? (int)placeRng.NextFloat(g.size.z * 0.2f, g.size.z * 0.8f) :
             fromBack ? g.size.z - 1 - (int)inner : (int)inner;
        if (wall == 2) cx = 1;
        if (wall == 3) cx = g.size.x - 2;
        bool atGlass = wall >= 0;
        if (FixedNest) // feste Umgebung: Nestlage gesetzt
        {
            cx = NestAt.x; cz = NestAt.z;
            atGlass = g.Round() ? g.WallDist(cx, cz) <= 3 : cz <= 2;
            wall = atGlass ? 0 : -1;
        }
        if (g.Round())
        {
            // gleiche Lage wie im eckigen Glas, auf den Kreis übertragen; an der Scheibe folgt die Kammer der Rundung
            float2 at = FixedNest ? float2((float)cx, (float)cz) : g.PlaceXZ((float)cx / (float)(g.size.x - 1), (float)cz / (float)(g.size.z - 1));
            if (atGlass) { at = g.OnRim(at.x, at.y, 1.5f); wall = 0; }
            cx = (int)math::round(at.x); cz = (int)math::round(at.y);
        }
        int top = g.size.y - 1;
        while (top > 0 && soil->IsAir(int3(cx, top, cz))) top--;
        int depth = math::min((int)placeRng.NextFloat(25.0f, 40.0f), top - 6);
        if (FixedNest) depth = math::clamp(NestAt.y, 10, math::max(10, top - 6));
        const int hollowMm = Settings->habitat.startHollow;
        const bool hollow = FixedNest && !atGlass && hollowMm > 0; // kein fertiger Schacht, nur eine Höhlung dicht unter der Oberfläche
        if (hollow) depth = math::clamp((int)math::round(((float)hollowMm + placeRng.NextFloat(-1.5f, 1.5f)) / (g.cell * 10.0f)), 8, math::max(8, top - 6));
        float rLong = p.chamberRadiusMax + 2.0f;
        float4 shape = wall == 0 || wall == 1 ? float4(rLong, p.chamberHeight + 0.5f, 7.0f, 0.5f)
                     : wall >= 2 ? float4(7.0f, p.chamberHeight + 0.5f, rLong, 0.5f)
                     : hollow ? float4(0.75f * p.chamberRadiusMax * placeRng.NextFloat(0.85f, 1.15f), 0.85f * p.chamberHeight, 0.6f * p.chamberRadiusMax * placeRng.NextFloat(0.85f, 1.15f), 0.75f)
                     : float4(0.8f * p.chamberRadiusMax, p.chamberHeight + 0.2f, 0.65f * p.chamberRadiusMax, 0.7f);
        // Der Gang kommt seitlich in die Kammer, nicht mitten durchs Dach, und läuft leicht geschwungen (kein gerades Bohrloch).
        // Mitte der Kammer: so weit neben dem Eingang, dass der Gang an ihrem Rand ankommt.
        float ang = wall == 0 || wall == 1 ? (placeRng.NextFloat() < 0.5f ? 0.0f : math::PI_F)
                  : wall >= 2 ? (placeRng.NextFloat() < 0.5f ? 0.5f : 1.5f) * math::PI_F : placeRng.NextFloat(0.0f, 2.0f * math::PI_F);
        float sn, cs;
        math::sincos(ang, sn, cs);
        const float bow = placeRng.NextFloat(2.0f, 4.0f) * (placeRng.NextFloat() < 0.5f ? -1.0f : 1.0f), turn = placeRng.NextFloat(0.8f, 1.3f);
        const float side = hollow ? placeRng.NextFloat(7.0f, 10.0f) : placeRng.NextFloat(5.0f, 9.0f);
        float2 mid = float2((float)cx + cs * side, (float)cz + sn * side);
        if (g.Round())
        {
            const int3 in = g.PullIn(int3((int)math::round(mid.x), 0, (int)math::round(mid.y)));
            mid = atGlass ? g.OnRim((float)in.x, (float)in.z, 1.5f) : float2((float)in.x, (float)in.z);
        }
        else mid = float2(math::clamp(mid.x, 1.0f, (float)g.size.x - 2.0f), math::clamp(mid.y, 1.0f, (float)g.size.z - 2.0f));
        // 3 geplante Ausgänge (Lasius: 2–4 Gänge ab der Gründungskammer)
        float4 center = float4(math::round(mid.x), (float)(top - depth), math::round(mid.y), 1.0f + 3.0f + (atGlass ? ChamberUtil::GlassW(g, mid.x, mid.y) : 0.0f));
        Chambers[0] = center;
        ChamberShape[0] = shape;
        Stats[AntStat::Chambers] = 1;

        int3 lo, hi;
        ChamberUtil::Bounds(g, center, shape, lo, hi);
        for (int z = lo.z; z <= hi.z; z++)
        for (int y = lo.y; y <= hi.y; y++)
        for (int x = lo.x; x <= hi.x; x++)
            if (ChamberUtil::Inside(int3(x, y, z), center, shape)) soil->Carve(int3(x, y, z));
        // Gang (3 × 3 mm) von der Kammer bis nach oben (an einer Scheibe direkt am Glas)
        for (int y = (int)center.y; y <= top; y++)
        {
            const float t = (float)(y - (int)center.y) / (float)math::max(1, top - (int)center.y);           // 0 = Kammer, 1 = Eingang
            const float in = 0.7f * (1.0f - math::smoothstep(0.0f, hollow ? 0.65f : 1.0f, t));                                  // Anteil des Wegs zur Kammermitte
            const float wave = bow * math::sin(math::PI_F * turn * t) * math::smoothstep(0.0f, 0.25f, 1.0f - t);
            float px = math::lerp((float)cx, center.x, in) - (atGlass ? 0.0f : sn * wave) + (wall == 0 || wall == 1 ? wave : 0.0f);
            float pz = math::lerp((float)cz, center.z, in) + (atGlass ? 0.0f : cs * wave) + (wall >= 2 ? wave : 0.0f);
            int x1 = math::clamp((int)math::round(px) + 1, 2, g.size.x - 1), z1 = math::clamp((int)math::round(pz) + 1, 2, g.size.z - 1);
            for (int z = z1 - 2; z <= z1; z++)
            for (int x = x1 - 2; x <= x1; x++)
                if (g.ColumnFree(x, z)) soil->Carve(int3(x, y, z));
            // Höhlung: unregelmäßige Wände und eine etwas weitere Mündung statt eines sauber gebohrten Lochs
            if (hollow)
                for (int dz = -2; dz <= 2; dz++)
                for (int dx = -2; dx <= 2; dx++)
                {
                    const int x = x1 - 1 + dx, z = z1 - 1 + dz;
                    if (dx * dx + dz * dz > 5 || !g.InBounds(int3(x, y, z)) || !g.ColumnFree(x, z)) continue;
                    if ((math::hash(int3(x + (int)(seed & 1023u), y / 2, z)) & 7u) < (y >= top - 1 ? 5u : 2u)) soil->Carve(int3(x, y, z));
                }
        }
        if (hollow)
        {
            // Junge Königinnen graben nach dem Regen in feuchter Erde: feuchte Wände halten, trockene Krümel rieselten gleich zu
            const int3 a = math::max(math::min(lo, int3(cx, lo.y, cz)) - 4, int3(0, 1, 0)), b = math::min(math::max(hi, int3(cx, top, cz)) + 4, g.size - 1);
            for (int z = a.z; z <= b.z; z++) for (int y = a.y; y <= b.y; y++) for (int x = a.x; x <= b.x; x++)
            {
                const int q = g.Index(x, y, z);
                if (soil->Cells[q] != CellType::Soil) continue;
                bool wall = false;
                for (int f = 0; f < 27 && !wall; f++) wall = soil->IsAir(int3(x, y, z) + 2 * int3(f % 3 - 1, math::min(0, f / 3 % 3 - 1), f / 9 - 1)) && y < top;
                if (wall) soil->Moisture[q] = math::max(soil->Moisture[q], 0.45f);
            }
        }
        {
            const int x1 = math::clamp((int)center.x + 1, 2, g.size.x - 1), z1 = math::clamp((int)center.z + 1, 2, g.size.z - 1);
            for (int z = math::max(0, z1 - 4); z <= math::min(g.size.z - 1, z1 + 2); z++)
            for (int x = math::max(0, x1 - 4); x <= math::min(g.size.x - 1, x1 + 2); x++)
                if (g.ColumnFree(x, z)) DigPher[g.Index(x, (int)center.y, z)] = 2.0f;
        }
        NestEntrance = int3(cx, top + 1, cz);
    }

    /// Mit fester Umgebung gilt die Koloniezeit (eine Tageszeit für alle), sonst wie früher dayLength.
    float AntSystem::DayPhase() const
    {
        return World != nullptr && World->Habitat.On ? World->Clock.DayPhase() : AntUtil::DayPhase(p, SimTime);
    }

    /// Erdtemperatur in depthMm Tiefe; mit fester Umgebung aus dem Wärmefeld am Nest.
    float AntSystem::TemperatureAt(float depthMm) const
    {
        if (World == nullptr || !World->Habitat.On) return AntUtil::Temperature(p, depthMm, SimTime);
        const AntSim::Habitat& h = World->Habitat;
        return h.GroundTemperature(int3(h.Nest.x, (int)(h.HeatGround - depthMm / (grid.cell * 10.0f)), h.Nest.z));
    }

    int3 AntSystem::FloorCell(SoilSystem* soil, Random& rng)
    {
        float4 ch = Chambers[0];
        float4 sh = ChamberShape[0];
        for (int tries = 0; tries < 60; tries++)
        {
            // C# wertet die Argumente von links nach rechts aus: erst x, dann z
            int rx = rng.NextInt(-(int)(sh.x * sh.w), (int)(sh.x * sh.w) + 1);
            int rz = rng.NextInt(0, 4);
            int3 c = int3((int)ch.x + rx, (int)ch.y, (int)ch.z + rz);
            if (grid.Round()) // überall in der Kammer, sie kann beliebig gedreht sein
            {
                c = int3((int)ch.x + rx, (int)ch.y, (int)ch.z + rng.NextInt(-(int)(sh.x * sh.w), (int)(sh.x * sh.w) + 1));
                if (!ChamberUtil::Inside(c, ch, sh)) continue;
            }
            if (!soil->IsAir(c)) continue;
            while (c.y > 0 && soil->IsAir(c + int3(0, -1, 0))) c.y--;
            return c;
        }
        return int3((int)ch.x, (int)ch.y, (int)ch.z + 1);
    }

    void AntSystem::SpawnAnts(SoilSystem* soil, int count)
    {
        GridInfo g = grid;
        AntSettings* s = Settings;
        Ants = NativeArray<Ant>(count + 1);
        intents = NativeArray<AntIntent>(count + 1);
        TaskState = NativeArray<AntTask>(count + 1);
        for (int i = 0; i < TaskState.Length(); i++) TaskState[i] = AntTask{}; // nicht 0: sonst gälten alle anfangs als eben heimgekehrte Sammlerinnen
        if (CarryLoads.IsCreated()) CarryLoads.Dispose();
        CarryLoads = NativeArray<byte>(count + 1);
        Orders = NativeArray<AntOrder>(count + 1);
        BroodItems = NativeArray<Brood>(count);
        Random rng = Random(seed | 1u);
        bool grows = s->colonyGrows;
        int startActive = grows ? math::clamp(s->startWorkers, 1, count) : count;
        Stats[AntStat::Hatched] = startActive;
        Stats[AntStat::Born] = startActive;

        Stats[AntStat::LarvaWarm] = 0;
        Stats[AntStat::PupaChamber] = 0; // Puppen liegen anfangs bei der Königin

        // Die Königin
        int3 qc = FloorCell(soil, rng);
        {
            Ant q;
            q.cell = qc; q.prev = qc; q.stepLength = 1.0f; q.heading = float3(1.0f, 0.0f, 0.0f); q.state = AntState::Queen;
            q.rng = Random((seed * 2654435761u) | 1u); q.eagerness = 0.0f; q.pace = 0.5f; q.size = 1.8f;
            q.threshold = 100.0f; q.capacity = 0; q.broodItem = -1;
            Ants[0] = q;
        }

        for (int i = 1; i <= count; i++)
        {
            int x = rng.NextInt(2, g.size.x - 2);
            int z = rng.NextInt(2, g.size.z - 2);
            if (g.Round()) { int3 q = g.PullIn(int3(x, 0, z)); x = q.x; z = q.z; }
            int y = 0;
            while (y < g.size.y - 1 && !soil->IsAir(int3(x, y, z))) y++;
            int3 c = grows ? FloorCell(soil, rng) : int3(x, y, z);
            // In die flache Höhlung passt keine ganze Kolonie: die Übrigen sitzen um den Eingang herum und fangen an zu graben
            if (grows && i > 25 && i <= startActive && Chambers[0].y > (float)NestEntrance.y - 25.0f && FixedNest && s->habitat.startHollow > 0)
            {
                const float around = rng.NextFloat(0.0f, 2.0f * math::PI_F), far = rng.NextFloat(5.0f, 25.0f);
                const int ox = math::clamp(NestEntrance.x + (int)(far * math::cos(around)), 2, g.size.x - 3), oz = math::clamp(NestEntrance.z + (int)(far * math::sin(around)), 2, g.size.z - 3);
                int oy = 0;
                while (oy < g.size.y - 1 && !soil->IsAir(int3(ox, oy, oz))) oy++;
                bool open = g.ColumnFree(ox, oz);
                for (int up = oy; up < math::min(oy + 6, g.size.y); up++) open = open && soil->IsAir(int3(ox, up, oz));
                if (open) c = int3(ox, oy, oz);
            }
            float ang = rng.NextFloat(0.0f, math::PI_F * 2.0f);
            bool active = i <= startActive;
            // Körpergröße: Die ersten Arbeiterinnen (Nanitics) zieht die Königin allein und ohne Futter von außen auf,
            // sie sind deutlich kleiner. Danach streut die Größe (Lasius niger: ca. 3,5–5 mm).
            float size;
            if (i <= s->naniticWorkers)
                size = s->naniticSize * (1.0f + 0.05f * rng.NextFloat(-1.0f, 1.0f));
            else
            {
                float r1 = rng.NextFloat(-1.0f, 1.0f); // C#: links zuerst
                float r2 = rng.NextFloat(-1.0f, 1.0f);
                size = 1.0f + s->sizeSpread * (r1 + r2);
            }
            // Tragkraft wächst mit dem Körpergewicht (∝ Größe³): große Arbeiterinnen tragen mehr Erde.
            int capacity = math::clamp((int)math::round(s->baseCapacity * size * size * size), 1, 4 * s->baseCapacity);
            // Felder in der Reihenfolge des C#-Objekt-Initialisierers (wegen der Zufallszahlen)
            Ant a;
            a.cell = c;
            a.prev = c;
            a.progress = rng.NextFloat();
            a.stepLength = 1.0f;
            a.heading = float3(math::cos(ang), 0.0f, math::sin(ang));
            a.state = active ? (grows ? AntState::Rest : AntState::Explore) : AntState::Unborn;
            a.rng = Random(((uint)(i * 7919 + 17) ^ (seed * 2654435761u)) | 1u);
            a.eagerness = 1.0f + s->traitSpread * rng.NextFloat(-1.0f, 1.0f);
            // längere Beine, etwas schneller
            a.pace = (1.0f + 0.5f * s->traitSpread * rng.NextFloat(-1.0f, 1.0f)) * (0.6f + 0.4f * size);
            a.threshold = rng.NextFloat(s->thresholdMin, s->thresholdMax);
            // Die ersten Arbeiterinnen (Nanitics) machen von Anfang an alles, auch graben.
            a.age = active ? s->nurseAge * rng.NextFloat(1.0f, 2.0f) : 0.0f;
            a.size = size;
            a.capacity = capacity;
            a.broodItem = -1;
            Ants[i] = a;
        }

        // Gründungskolonie hat schon Brut: Eipaket bei der Königin, Larven im Ring darum, Puppen etwas weiter weg
        // (nach Stadium sortiert), Alter gestaffelt, damit nicht alles gleichzeitig schlüpft.
        if (grows)
        {
            Random brng((seed * 1103515245u + 12345u) | 1u);
            int nStart = math::min(s->startBrood, BroodItems.Length());
            for (int b = 0; b < nStart; b++)
            {
                byte stage = b % 3 == 0 ? Brood::Egg : b % 3 == 1 ? Brood::Larva : Brood::Pupa;
                float rMax = stage == Brood::Egg ? 2.0f : stage == Brood::Larva ? 5.0f : 7.0f;
                int3 c = qc;
                for (int t = 0; t < 30; t++)
                {
                    int3 q = qc + int3(brng.NextInt(-(int)rMax, (int)rMax + 1), 0, brng.NextInt(-(int)rMax, (int)rMax + 1));
                    if (!g.InBounds(q) || !soil->IsAir(q)) continue;
                    if (!ChamberUtil::Inside(q, Chambers[0], ChamberShape[0])) continue;
                    while (q.y > 0 && soil->IsAir(q + int3(0, -1, 0))) q.y--;
                    c = q;
                    break;
                }
                float dur = stage == Brood::Egg ? s->eggSeconds : stage == Brood::Larva ? s->larvaSeconds : s->pupaSeconds;
                Brood br{};
                br.cell = c;
                br.stage = stage;
                br.age = dur * brng.NextFloat(0.0f, 0.9f);
                BroodItems[b] = br;
            }
        }
    }

    void AntSystem::ScheduleTick(int64_t tick, float tickSeconds, SoilSystem* soil)
    {
        // Viele Tiere treiben erst den Schacht: sonst graben sie an vielen Gängen zugleich und holen kaum Futter
        p.galleryReach = Settings->galleryReach * (1.0f - 0.8f * Settings->nestVaries * Nature(0)); // tiefe Nester bleiben schmaler, flache werden breiter
        p.galleryFrom = math::lerp(Settings->galleryFrom, math::max(Settings->galleryFrom, Settings->galleryFromCrowd), math::saturate(((float)ActiveAnts() - 400.0f) / 600.0f));
        GridInfo g = grid;
        AntSettings* s = Settings;
        bool foodOn = FoodOn && Food.IsCreated() && Food.Length() == Ants.Length();
        SimTime = (float)((double)tick * tickSeconds);

        if (tick % 200 == 0) // Nestgröße messen (für den Grab-Stopp)
        {
            NestVolumeJob j;
            j.grid = g; j.cells = soil->Cells; j.initialHeight = soil->InitialHeight; j.stats = Stats;
            Schedule(j, "NestVolumeJob");
        }

        if (tick % 20 == 0)
        {
            BroodJob j;
            j.grid = g; j.p = p; j.tick = tick; j.dt = 20 * tickSeconds; j.seed = seed; j.grows = s->colonyGrows;
            j.startWorkers = s->startWorkers; j.yearOn = s->year.yearOn;
            j.ticksPerEgg = (int64_t)math::max(1.0f, s->hatchSeconds / tickSeconds);
            j.cells = soil->Cells; j.chambers = Chambers; j.shapes = ChamberShape;
            j.ants = Ants; j.brood = BroodItems; j.stats = Stats;
            if (s->tasks.tasksOn) j.tasks = TaskState;
            j.hold = World != nullptr && World->Alarm.Evacuating();
            j.pile = World != nullptr ? World->Hygiene.Pile : float4(0.0f, 0.0f, 0.0f, 0.0f);
            j.corpses = Corpses; j.midden = Midden; j.heightMap = soil->HeightMap; j.initialHeight = soil->InitialHeight;
            Schedule(j, "BroodJob");
        }

        if (tick % 100 == 1) // Wege und Kammern alle 5 simulierten Sekunden neu bewerten
        {
            NestFieldJob j;
            j.habitat = World != nullptr && World->Habitat.On ? &World->Habitat : nullptr;
            j.grid = g; j.p = p; j.tick = tick; j.time = (float)((double)tick * tickSeconds); j.seed = seed; j.digDemand = DigDemand; j.entrancesMissing = &EntrancesMissing; if (!passMemo) passMemo = std::make_shared<PassMemo>(); passMemo->Next((size_t)soil->Cells.Length()); j.passable = passMemo.get(); j.wetZone = soil->WetZone; j.p.galleryUp = s->galleryUp * (1.0f + s->nestDoorsVary * Nature(2)) * math::sqrt(math::max(0.0f, World != nullptr ? (float)World->Clock.day : 0.0f) * math::sqrt((float)ActiveAnts() / 200.0f)); j.p.galleryOpen = 1.0f + ActiveAnts() / math::max(1.0f, math::lerp(math::min(8.0f, s->galleryCrew), s->galleryCrew, math::saturate(((float)ActiveAnts() - 60.0f) / 90.0f))); j.p.chamberLow *= math::saturate(2.0f - (float)ActiveAnts() / 400.0f); j.p.deepFirst = DeepFirst(); j.p.deepFocus = math::lerp(Settings->deepFocus, math::max(Settings->deepFocus, Settings->lateFocus), LatePhase()); j.p.deepSlope = math::lerp(Settings->deepSlope, Settings->lateSlope, LatePhase());
            j.tasksOn = (byte)(s->tasks.tasksOn ? 1 : 0);
            j.cells = soil->Cells; j.heightMap = soil->HeightMap; j.initialHeight = soil->InitialHeight;
            j.ants = Ants; j.brood = BroodItems; j.chambers = Chambers; j.shapes = ChamberShape; j.info = ChamberInfo;
            j.distOut = DistOut; j.distRest = DistRest; j.distBrood = DistBrood; j.distPupa = DistPupa; j.exitMark = ExitMark; j.digPher = DigPher; j.pherBlock = PherBlocks;
            j.queueOut = queueOut; j.queueRest = queueRest; j.queueBrood = queueBrood; j.queuePupa = queuePupa; j.queueStray = queueStray; j.distStray = DistStray; j.queueLen = queueLen; j.stats = Stats;
            j.tipRequest = tipRequest;
            j.distFree = DistFree; j.queueFree = queueFree; j.crowdGrid = CrowdGrid; j.freeDoor = math::max(s->tasks.foragerDoor, RestDoor());
            if (s->tasks.tasksOn && s->tasks.restRoom > 0.0f) j.restLoad = RestLoad;
            j.deepen = Deepen; { const float tight = TaskRules::Tight(s->tasks, Stats[AntStat::RestWaiting], ActiveAnts()); j.restRoom = s->tasks.restRoom * tight; j.restAir = s->tasks.restAir * tight; } j.restRoomTunnel = s->tasks.restRoomTunnel;
            // Riecht es im Nest nach Pilz, lohnt sich der Umzug in eine tiefere Kammer eher (Stroeymeyt 2018: Brut tiefer)
            if (World != nullptr && World->Hygiene.Stats.IsCreated()) j.p.queenMoveDepth *= 1.0f - 0.75f * math::saturate(World->Hygiene.Stats[HygieneStat::SickPermille] / 200.0f);
            Schedule(j, "NestFieldJob");
        }

        bool tasksOn = s->tasks.tasksOn;
        if (tasksOn && tick % 20 == 0) // Arbeitsteilung: Reize je Zone nachführen (1× je s)
        {
            TaskZoneJob j;
            j.grid = g; j.p = p; j.s = s->tasks; j.zones = Zones; j.crowdGrid = CrowdGrid; j.seed = seed;
            j.dt = 20 * tickSeconds; j.digDemand = DigDemand; j.digDemand2 = SecondDemand; j.hunger = Recruit[1]; j.excite = Recruit[0];
            j.pupaChamber = Stats[AntStat::PupaChamber]; j.larvaWarm = Stats[AntStat::LarvaWarm] != 0; j.foodOn = (byte)(foodOn ? 1 : 0); j.cropCapacity = CropCapacity;
            j.ants = Ants; j.tasks = TaskState; j.bio = World != nullptr ? World->Bio : NativeArray<AntBio>();
            j.brood = BroodItems; j.corpses = Corpses; j.food = foodOn ? Food : noFood;
            j.chambers = Chambers; j.shapes = ChamberShape; j.heightMap = soil->HeightMap; j.initialHeight = soil->InitialHeight;
            j.zoneDig = ZoneDig; j.zoneBuild = ZoneBuild; j.colonyNeed = TaskNeed; j.stim = TaskStim; j.stimOn = StimOn; j.huddle = Huddle; j.foragerRest = ForagerRest;
            j.restLoad = RestLoad; j.waitMap = WaitMap; j.cells = soil->Cells; j.distRest = DistRest; j.distBrood = DistBrood;
            j.taskCount = TaskCount; j.stats = Stats;
            j.queenFed = QueenFed; j.orders = Orders;
            if (World != nullptr)
            {
                j.lapse = math::max(1.0f, World->Clock.timeLapse);
                if (foodOn) j.larvaFood = World->Motion.Food.LarvaFood;
                if (s->foraging.foragingOn) { j.minds = World->Foraging.Minds; j.sources = World->Foraging.Sources; }
            }
            j.digFade = math::exp(-j.dt / math::max(1.0f, s->digHalfLife));
            j.buildFade = math::exp(-j.dt / BuildLife());
            Schedule(j, "TaskZoneJob");
        }

        {
            CrowdCountJob j;
            j.crowdGrid = CrowdGrid; j.ants = Ants; j.crowd = Crowd;
            if (!CrowdTouched.IsCreated() || CrowdTouched.Length() != Ants.Length() || CrowdTouchedFor != Crowd.data)
            {
                if (CrowdTouched.IsCreated()) CrowdTouched.Dispose();
                CrowdTouched = NativeArray<int>(Ants.Length());
                CrowdTouchedFor = Crowd.data;
                j.fullClear = true;
            }
            else j.fullClear = false;
            j.touched = CrowdTouched;
            Schedule(j, "CrowdCountJob");
        }

        {
            AntDecideJob j;
            j.grid = g; j.p = p; j.dt = tickSeconds; j.time = (float)((double)tick * tickSeconds); j.doors = Doors(); j.p.chamberLow *= math::saturate(2.0f - (float)ActiveAnts() / 400.0f); j.p.deepFirst = DeepFirst(); j.p.deepFocus = math::lerp(Settings->deepFocus, math::max(Settings->deepFocus, Settings->lateFocus), LatePhase()); j.p.deepSlope = math::lerp(Settings->deepSlope, Settings->lateSlope, LatePhase());
            // An einem Schacht-Ende haben nur wenige Platz. Stehen mehr an, graben sie auch an anderen Stellen, sonst bremst der Schacht große Gruppen.
            if (s->deepCrowd > 0.0f && TaskCount.IsCreated())
            {
                const float book = World != nullptr ? math::clamp(World->Clock.timeLapse / math::max(1.0f, s->tasks.digBookFrom), 1.0f, 4.0f) : 1.0f;
                j.p.deepFocus *= math::exp(-(float)TaskCount[Task::Dig] / (s->deepCrowd * book * math::sqrt(book)));
            }
            j.digDemand = DigDemand; j.digDemand2 = SecondDemand; j.deepen = Deepen; j.roomWork = RoomWork(); j.brood = BroodItems; j.crowdGrid = CrowdGrid; j.crowd = Crowd; j.chambers = Chambers; j.shapes = ChamberShape;
            j.cells = soil->Cells; j.moisture = soil->Moisture; j.wetZone = soil->WetZone; j.digPher = DigPher; j.trailPher = TrailPher; j.buildPher = BuildPher;
            j.distOut = DistOut; j.distRest = DistRest; j.distBrood = DistBrood; j.distPupa = DistPupa; j.exitMark = ExitMark;
            j.heightMap = soil->HeightMap; j.initialHeight = soil->InitialHeight; j.ants = Ants; j.intents = intents;
            j.gait = GaitSpeed;
            j.orders = Orders; j.walker = Walker(tickSeconds); j.hygiene = &s->hygiene;
            if (World != nullptr && World->Habitat.On)
            {
                j.liquid = World->Habitat.Liquid; j.fall = World->Habitat.Fall;
                j.habitat = &World->Habitat;
                j.foodReach = World->Habitat.Item(HabitatItem::SugarWater).reach;
            }
            j.traffic = Traffic; j.trafficGrid = TrafficGrid; j.tp = TrafficP; j.flow = TrafficF;
            if (foodOn && World != nullptr && World->Motion.Food.Settings != nullptr && World->Motion.Food.Settings->bioOn) 
            {
                j.protein = World->Motion.Food.Protein;
                // Hungrige Larven duften (betteln): Zellen für die Trägerinnen von Beute, zweimal je Sekunde neu
                const NativeArray<float>& lf = World->Motion.Food.LarvaFood;
                if (tick % 10 == 0)
                {
                    hungryLarvae.clear();
                    for (int b = 0; b < BroodItems.Length() && b < lf.Length(); b++)
                        if (BroodItems[b].stage == Brood::Larva && BroodItems[b].carrier == 0 && lf[b] < 0.5f) hungryLarvae.push_back(BroodItems[b].cell);
                }
                if (s->tasks.doorQueue > 0)
                {
                    const NestDoors dd = Doors();
                    for (int i = 0; i < Ants.Length(); i++)
                    {
                        const Ant& o = Ants[i];
                        if (o.state == AntState::Unborn || o.state == AntState::Rest || o.state == AntState::Queen) continue;
                        const int3 d1 = o.cell - dd.main, d2 = o.cell - dd.second;
                        if (d1.x * d1.x + d1.z * d1.z < 64 && AntUtil::AtSurface(g, soil->HeightMap, soil->InitialHeight, o.cell)) j.doorJam.x++;
                        else if (dd.second.y >= 0 && d2.x * d2.x + d2.z * d2.z < 64 && AntUtil::AtSurface(g, soil->HeightMap, soil->InitialHeight, o.cell)) j.doorJam.y++;
                    }
                }
                if (Ants.Length() > 0 && Ants[0].state == AntState::Queen) j.queenCell = Ants[0].cell;
                j.hungryLarvae = hungryLarvae.data(); j.hungryCount = (int)hungryLarvae.size();
            }
            j.food = foodOn ? Food : noFood; j.foodSources = foodOn ? FoodSources : noSources; j.foodTrail = FoodTrail; j.recruit = Recruit;
            j.foodOn = (byte)(foodOn ? 1 : 0); j.cropCapacity = CropCapacity;
            if (foodOn && World != nullptr) j.forage = World->Foraging.View(*World, tickSeconds);
            j.corpses = Corpses; j.midden = Midden; j.corpseCount = Stats[AntStat::Corpses];
            if (World != nullptr) j.sick = World->Hygiene.Sick;
            j.tasksOn = (byte)(tasksOn ? 1 : 0); j.ts = s->tasks; j.ts.restDoor = RestDoor();
            j.workers = (float)ActiveAnts() - 1.0f; j.lazyShare = TaskRules::LazyShare(s->tasks, j.workers);
            j.heapAt = Ants[0].cell;
            j.maxDepth = Stats[AntStat::MaxDepth];
            j.heapR = tasksOn && s->tasks.restAtBrood && s->tasks.heapPull > 0.0f ? math::max(2.0f, s->tasks.heapSpace * math::sqrt((float)ActiveAnts()) / (g.cell * 10.0f)) : 0.0f;
            j.fill = soil->Fill; if (soil->Settings != nullptr) j.stickMoisture = soil->Settings->looseStickMoisture;
            j.lapse = World != nullptr ? math::max(1.0f, World->Clock.timeLapse) : 1.0f;
            j.larvaWarm = (byte)Stats[AntStat::LarvaWarm]; j.distStray = DistStray; j.distFree = DistFree; j.broodRest = Stats[AntStat::BroodRestFull]; j.broodPlaces = Stats[AntStat::BroodRestPlaces]; j.restPlaces = Stats[AntStat::RestPlaces]; j.restOver = Stats[AntStat::RestOver]; j.restWaiting = Stats[AntStat::RestWaiting]; j.strays = (byte)(queueLen[4] <= 0 ? 0 : queueLen[5] > 0 ? 1 : 2);
            j.roleAge = (byte)(World != nullptr && s->year.yearOn ? 1 : 0);
            j.digBook = World != nullptr ? math::max(1.0f, World->Clock.timeLapse / math::max(1.0f, s->tasks.digBookFrom)) : 1.0f; j.seed = seed; j.tick = tick; j.zones = Zones;
            // Je höher das Tempo, desto mehr schafft eine Gräberin je Gang: Dann reichen weniger, sonst fehlen sie bei der Futtersuche (Wachstum, Test 9)
            j.ts.digShareMax = math::max(math::min(s->tasks.digShareFast, s->tasks.digShareMax), s->tasks.digShareMax * math::min(1.0f, math::pow(4.0f / j.digBook, 0.3f)));
            // Durch ein Loch passt nur ein Trupp: Mehr Gräberinnen stauen sich dort, ohne dass das Nest schneller wächst (Aguilar 2018: wenige arbeiten, die übrigen halten den Weg frei)
            if (s->tasks.digCrew > 0) j.ts.digShareMax = math::min(j.ts.digShareMax, (float)s->tasks.digCrew * (Doors().second.y >= 0 ? 2.0f : 1.0f) / math::max(1.0f, (float)ActiveAnts()));
            if (j.digBook > 1.0f && TaskCount.IsCreated())
                j.digRoom = math::saturate(1.0f - (float)(TaskCount[Task::Dig] + TaskCount[Task::Haul] + TaskCount[Task::Build]) / math::max(1.0f, j.ts.digShareMax * (float)ActiveAnts()));
            j.tasks = TaskState; j.taskStim = TaskStim; j.huddle = Huddle; j.restLoad = RestLoad; j.waitMap = WaitMap; j.foragerRest = ForagerRest; j.bio = World != nullptr ? World->Bio : NativeArray<AntBio>();
            AntDecideNoteJob nj;
            nj.decide = j; nj.soil = soil->Edit(); nj.foragerAge = p.foragerAge; nj.foodOn = (byte)(foodOn ? 1 : 0);
            nj.forageOn = (byte)(foodOn && World != nullptr && World->Ants.Settings->foraging.foragingOn ? 1 : 0);
            notes.resize((size_t)Ants.Length());
            nj.notes = notes.data();
            ScheduleParallel(nj, Ants.Length(), 64, "AntDecideJob");
        }

        {
            AntApplyJob j;
            j.grid = g; j.p = p; j.soil = soil->Edit(); j.p.chamberLow *= math::saturate(2.0f - (float)ActiveAnts() / 400.0f); j.p.deepFirst = DeepFirst(); j.p.deepFocus = math::lerp(Settings->deepFocus, math::max(Settings->deepFocus, Settings->lateFocus), LatePhase()); j.p.deepSlope = math::lerp(Settings->deepSlope, Settings->lateSlope, LatePhase()); // viele Tiere brauchen auch oben Platz: ab 400 lockert sich die Regel, ab 800 gilt sie nicht
            if (soil->Settings != nullptr) j.stickMoisture = soil->Settings->looseStickMoisture; j.ants = Ants; j.intents = intents; j.notes = notes.data();
            j.digPher = DigPher; j.trailPher = TrailPher; j.buildPher = BuildPher; j.pherBlock = PherBlocks; j.exitMark = ExitMark;
            j.stats = Stats; j.heightMap = soil->HeightMap; j.initialHeight = soil->InitialHeight;
            j.chambers = Chambers; j.shapes = ChamberShape; j.brood = BroodItems;
            j.forageOn = (byte)(foodOn && World != nullptr && World->Ants.Settings->foraging.foragingOn ? 1 : 0);
            j.dt = tickSeconds; j.tick = tick; j.foodOn = (byte)(foodOn ? 1 : 0); j.food = foodOn ? Food : noFood; j.foodTrail = FoodTrail; j.recruit = Recruit;
            j.p.galleryReach = math::max(5.0f, s->galleryReach * math::pow((float)math::max(1, ActiveAnts()) / 150.0f, 0.33f));
            j.doors = Doors(); j.p.chamberMax = s->chamberCrew > 0.0f ? 2.0f + ActiveAnts() / s->chamberCrew : 1.0e6f;
            j.wetZone = soil->WetZone; j.tipRequest = tipRequest; j.deepen = Deepen; j.digDemand = DigDemand;
            j.corpses = Corpses;
            j.zones = Zones; j.zoneDig = ZoneDig; j.zoneBuild = ZoneBuild; j.carryLoads = CarryLoads;
            // Graben: Zeitraffer-Verbuchung mit eigener Schwelle (Doc: Ladungen Z-fach; hier Z / digBookFrom, höchstens eine Zelle je Handlung)
            j.book = World != nullptr ? math::max(1.0f, World->Clock.timeLapse / math::max(1.0f, s->tasks.digBookFrom)) : 1.0f;
            Schedule(j, "AntApplyJob");
        }

        if (tick % 100 == 0) // Duftstoffe verfliegen (alle 5 simulierten Sekunden)
        {
            float sec = 100 * tickSeconds;
            PheromoneDecayJob j;
            j.digFactor = math::pow(0.5f, sec / math::max(1.0f, s->digHalfLife));
            j.trailFactor = math::pow(0.5f, sec / math::max(1.0f, s->trailHalfLife));
            j.buildFactor = math::exp(-sec / BuildLife());
            j.digPher = DigPher; j.trailPher = TrailPher; j.buildPher = BuildPher; j.block = PherBlocks;
            ScheduleParallel(j, PherBlocks.Length(), 64, "PheromoneDecayJob");
        }
    }

    /// Lebensdauer des Bauduftes (s): warme, trockene Luft verkürzt sie (Doc: Feuchte und Wärme verändern sie; Formel ist Annahme).
    /// Bei 25 °C und 50 % Feuchte gilt der Grundwert. Bauduft liegt draußen, darum zählt die Luft am Eingang.
    float AntSystem::BuildLife() const
    {
        float life = math::max(1.0f, Settings->buildLifetime);
        if (World == nullptr || !World->Habitat.On || Settings->buildHeat <= 0.0f) return life;
        float t = World->Habitat.TemperatureAt(*World, NestEntrance);
        life *= math::pow(Settings->buildHeat, (25.0f - math::clamp(t, 0.0f, 45.0f)) / 10.0f) * (0.75f + 0.5f * math::saturate(Settings->habitat.airHumidity));
        return math::max(60.0f, life);
    }

    /// Nach den Ticks (Jobs fertig): Grab-Stopp nachführen (Toffin et al. 2009). Die Kolonie gräbt Gänge, bis das
    /// Nest etwa nestVolumePerAnt mm³ pro Ameise groß ist. Kurz davor wird das Graben langsamer (S-Kurve).
    float AntSystem::DeepFirst() const
    {
        // Sehr viele Tiere in einem noch flachen Nest: Der Ausbau aller Kammern zugleich zöge zu viele von den Futterstraßen ab
        // (Verkehrsversuch mit 1500 Tieren). Sie graben deshalb erst einen Schacht, danach Kammern wie alle anderen (Annahme).
        if (Settings->deepFirst <= 0.0f) return 0.0f;
        const float crowd = math::saturate((ActiveAnts() - 1000) / 400.0f);
        const float flat = math::saturate((Settings->deepFirstUntil + 10.0f - Stats[AntStat::MaxDepth] * grid.cell * 10.0f) / 10.0f);
        const float base = math::lerp(Settings->deepFirst, math::max(Settings->lateFirst, Settings->deepFirst), LatePhase());
        return math::lerp(base, math::max(Settings->deepFirstCrowd, base), crowd * flat);
    }

    float AntSystem::LatePhase() const
    {
        // Der Anfang (verzweigt, Kammern dicht unter der Oberfläche) ist gebaut: Ab jetzt zieht es die Gräberinnen deutlich stärker nach unten.
        if (Settings->depthLate <= 0.0f) return 0.0f;
        // Große Kolonien graben ohnehin an vielen Stellen und tief genug, dort gingen sonst zu viele Kammern verloren: ab 1000 Tieren aus
        const float small = 1.0f - math::saturate((ActiveAnts() - 400) / 600.0f);
        return small * math::saturate((LateRatio() - 1.0f) / 0.2f);
    }

    float AntSystem::LateRatio() const
    {
        const float mm = grid.cell * 10.0f;
        const float cm3 = (float)Stats[AntStat::NestVolume] * mm * mm * mm / 1000.0f;
        return cm3 / math::max(2.0f, Settings->depthLateFrom * ActiveAnts() / 1000.0f);
    }

    float AntSystem::NestAge() const
    {
        const float day = World != nullptr ? (float)World->Clock.day : 0.0f;
        // S-Kurve: am ersten Tag nur das Nötigste, bis etwa Tag 4 das meiste, danach langsam weiter (Leckie 2025, Rasse und Deneubourg 2001)
        const float d = day / 3.0f;
        return 1.0f + (Settings->nestWeek - 1.0f) * (1.0f - math::exp(-d * d)) + Settings->nestAgeGrow * math::log(math::max(1.0f, day / 7.0f));
    }

    /// Eigenart der Kolonie, −1 bis 1, für dieselbe Kolonie immer gleich
    float AntSystem::Nature(uint which) const { return -1.0f + 2.0f * (float)(math::hash(uint2(seed, 0x51a7u + which)) % 10007u) / 10006.0f; }

    float AntSystem::NestNature() const
    {
        const float day = World != nullptr ? (float)World->Clock.day : 0.0f;
        return 1.0f + Settings->nestSizeVaries * Nature(1) * math::smoothstep(1.0f, 3.0f, day);
    }

    float AntSystem::RoomWork() const
    {
        int open = 0;
        for (int k = 0; k < Chambers.Length(); k++)
            if (Chambers[k].w > 0.0f && ChamberInfo[k].x >= 1.0f && ChamberInfo[k].y < 0.7f * ChamberInfo[k].x) open++;
        return math::saturate(open * Settings->roomCrew / (float)math::max(1, ActiveAnts()));
    }

    void AntSystem::AfterTicks()
    {
        int volume = Stats[AntStat::NestVolume];
        if (volume <= 0) return; // noch nicht gemessen
        float gain = Settings->tasks.tasksOn ? Settings->tasks.digDemandGain : 4.0f;
        if (SecondEntrance.y < 0)
        {
            const float full = volume / NestTarget();
            DigDemand = math::saturate((1.0f - full) * gain);
            if (EntrancesMissing > 0) DigDemand = math::max(DigDemand, Settings->entranceDemand * math::saturate((1.06f - full) / 0.06f)); // ein Aufstieg kostet kaum Platz
        }
        else
        {
            // Zwei Nester: jedes braucht Platz für seine Bewohnerinnen
            float share = math::min(0.9f, (float)SecondAnts / (float)math::max(1, ActiveAnts()));
            DigDemand = math::saturate((1.0f - (float)(volume - SecondVolume) / (NestTarget() * (1.0f - share))) * gain);
            SecondDemand = SecondAnts > 0 ? math::saturate((1.0f - (float)SecondVolume / math::max(1.0f, NestTarget() * share)) * gain) : 0.0f;
        }
        // Wie tief das Nest gerade werden soll: mit der Zahl der Arbeiterinnen, höchstens ein fester Anteil der Erdhöhe. So wachsen
        // Schacht und Kammern zusammen, und ein kleines Nest ist ein kleines Nest (Tschinkel 2004), kein langes Bohrloch.
        const float mm = grid.cell * 10.0f;
        float want = Settings->targetDepth * soilTop;
        if (Settings->depthPerSize > 0.0f)
            want = math::min(want, Settings->depthPerSize * math::pow((float)math::max(1, ActiveAnts()) / 150.0f, Settings->depthPower) / mm);
        // Schacht und Kammern wachsen im Wechsel: Der Schacht läuft der tiefsten ausgebauten Kammer nur ein Stück voraus, dann wird erst
        // dort eine Kammer gebaut. So hat das Nest in jedem Alter Kammern in Abständen (Tschinkel 2004). Findet sich dort kein Platz
        // für eine Kammer, geht es trotzdem weiter, sobald genug Hohlraum da ist.
        if (Settings->depthLead > 0.0f)
        {
            float low = 0.0f;
            const float deepNature = 1.0f + Settings->nestVaries * Nature(0) * LatePhase(); // der Anfang bleibt bei allen gleich
            const float lead = Settings->depthLead * math::pow(math::saturate((float)math::max(1, ActiveAnts()) / 150.0f), 0.25f) // wenige Tiere: kürzere Abstände, sonst nur Schacht
                * (1.0f + math::saturate((ActiveAnts() - 400) / 400.0f)); // sehr viele graben an mehreren Stellen zugleich (Annahme)
            for (int k = 0; k < Chambers.Length(); k++)
            {
                const float4 ch = Chambers[k];
                if (ch.w <= 0.0f || ChamberInfo[k].x < 1.0f || ChamberInfo[k].y < 0.7f * ChamberInfo[k].x) continue;
                const int3 c = int3((int)ch.x, (int)ch.y, (int)ch.z);
                low = math::max(low, (float)((World != nullptr ? World->Soil.InitialHeight[grid.Column(c)] : soilTop) - c.y));
            }
            want = math::min(want, math::max(low + (lead + Settings->depthLate * LatePhase()) * deepNature / mm, Settings->depthPerVolume * math::pow((float)volume * mm * mm * mm / 1000.0f, 0.65f) * deepNature / mm));
        }
        Deepen = math::saturate(1.0f - Stats[AntStat::MaxDepth] / math::max(1.0f, want));
    }

    void AntSystem::Dispose()
    {
        if (Ants.IsCreated()) Ants.Dispose();
        if (BroodItems.IsCreated()) BroodItems.Dispose();
        if (intents.IsCreated()) intents.Dispose();
        if (Orders.IsCreated()) Orders.Dispose();
        if (DigPher.IsCreated()) DigPher.Dispose();
        if (PherBlocks.IsCreated()) PherBlocks.Dispose();
        if (TrailPher.IsCreated()) TrailPher.Dispose();
        if (BuildPher.IsCreated()) BuildPher.Dispose();
        if (DistOut.IsCreated()) DistOut.Dispose();
        if (DistRest.IsCreated()) DistRest.Dispose();
        if (DistBrood.IsCreated()) DistBrood.Dispose();
        if (DistPupa.IsCreated()) DistPupa.Dispose();
        if (DistStray.IsCreated()) DistStray.Dispose();
        if (DistFree.IsCreated()) DistFree.Dispose();
        if (ExitMark.IsCreated()) ExitMark.Dispose();
        if (queueOut.IsCreated()) queueOut.Dispose();
        if (queueRest.IsCreated()) queueRest.Dispose();
        if (queueBrood.IsCreated()) queueBrood.Dispose();
        if (queuePupa.IsCreated()) queuePupa.Dispose();
        if (queueStray.IsCreated()) queueStray.Dispose();
        if (queueFree.IsCreated()) queueFree.Dispose();
        if (queueLen.IsCreated()) queueLen.Dispose();
        if (Chambers.IsCreated()) Chambers.Dispose();
        if (ChamberShape.IsCreated()) ChamberShape.Dispose();
        if (ChamberInfo.IsCreated()) ChamberInfo.Dispose();
        if (Crowd.IsCreated()) Crowd.Dispose();
        if (CrowdTouched.IsCreated()) CrowdTouched.Dispose();
        CrowdTouchedFor = nullptr;
        if (Stats.IsCreated()) Stats.Dispose();
        if (FoodTrail.IsCreated()) FoodTrail.Dispose();
        if (Recruit.IsCreated()) Recruit.Dispose();
        if (Corpses.IsCreated()) Corpses.Dispose();
        if (TaskState.IsCreated()) TaskState.Dispose();
        if (CarryLoads.IsCreated()) CarryLoads.Dispose();
        if (TaskStim.IsCreated()) TaskStim.Dispose();
        if (StimOn.IsCreated()) StimOn.Dispose();
        if (Huddle.IsCreated()) Huddle.Dispose();
        if (ForagerRest.IsCreated()) ForagerRest.Dispose();
        if (RestLoad.IsCreated()) RestLoad.Dispose();
        if (WaitMap.IsCreated()) WaitMap.Dispose();
        if (TaskCount.IsCreated()) TaskCount.Dispose();
        if (ZoneDig.IsCreated()) ZoneDig.Dispose();
        if (ZoneBuild.IsCreated()) ZoneBuild.Dispose();
        if (TaskNeed.IsCreated()) TaskNeed.Dispose();
        if (QueenFed.IsCreated()) QueenFed.Dispose();
        if (Midden.IsCreated()) Midden.Dispose();
        if (tipRequest.IsCreated()) tipRequest.Dispose();
        if (noFood.IsCreated()) noFood.Dispose();
        if (noSources.IsCreated()) noSources.Dispose();
    }

    OrderWalker AntSystem::Walker(float dt) const
    {
        OrderWalker w;
        w.grid = grid; w.p = p; w.dt = dt; w.scentGrid = CrowdGrid;
        if (World == nullptr) return w;
        w.cells = World->Soil.Cells; w.heightMap = World->Soil.HeightMap; w.initialHeight = World->Soil.InitialHeight;
        w.scent = World->Alarm.Scent;
        if (World->Habitat.On) { w.liquid = World->Habitat.Liquid; w.fall = World->Habitat.Fall; }
        w.fields[OrderField::Out] = DistOut; w.fields[OrderField::Rest] = DistRest; w.fields[OrderField::BroodRoom] = DistBrood;
        w.fields[OrderField::Toilet] = World->Hygiene.DistToilet; w.fields[OrderField::Safe] = World->Alarm.DistSafe;
        w.fields[OrderField::Strewn] = World->Year.DistStrewn;
        return w;
    }

    void AntSystem::RefreshParams() { if (Settings) p = AntParams::From(Settings); }
}
