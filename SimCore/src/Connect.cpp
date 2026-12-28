// Zweites Terrarium mit Schlauch: ein gemeinsames Raster für beide Gläser. Beim Anstecken wird es nach rechts breiter,
// die Lücke zwischen den Gläsern gilt überall als Glas (GridInfo::InBounds), das Schlauchinnere als begehbar und draußen.
// Darum gelten Sandphysik, Duft, Wege und Aufgaben drüben ohne eigene Regeln, und es bleibt eine Kolonie.
#include "antsim/SimWorld.h"
#include "antsim/Regrid.h"

namespace AntSim
{
    void SoilSystem::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid c = AntSim::Regrid::Blocks(from, to, 1), k = AntSim::Regrid::Columns(from, to);
        AntSim::Regrid zone = AntSim::Regrid::Blocks(from, to, SoilWater::ZoneBlock), brick = AntSim::Regrid::Blocks(from, to, SoilUtil::WetBrick);
        AntSim::Regrid chunk = AntSim::Regrid::Blocks(from, to, GridInfo::ChunkSize);
        c.Move(Cells); c.Move(Moisture); c.Move(Fill); c.Move(WaterSource); c.Move(moistureTmp);
        k.Move(columnDirty); k.Move(HeightMap); k.Move(InitialHeight); k.Move(StartSurface);
        zone.Move(WetZone); zone.Move(SatBlock);
        brick.Move(sourceBrick); brick.Move(satChanged); brick.Move(chunkWet); brick.Move(chunkResult);
        for (int i = 0; i < chunkWet.Length(); i++) if (chunkWet[i] != 0) chunkWet[i] = 1; // Vorgerechnetes verwerfen
        chunk.Move(ChunkDirty); chunk.Move(ChunkActive); chunk.Move(ChunkLayers); chunk.Move(chunkAirLayers);
        Grid = to;
    }

    void AntSystem::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid c = AntSim::Regrid::Blocks(from, to, 1), k = AntSim::Regrid::Columns(from, to);
        AntSim::Regrid crowd = AntSim::Regrid::Blocks(from, to, AntSim::CrowdGrid::Cell), zone = AntSim::Regrid::Blocks(from, to, TaskZones::Cell);
        c.Move(DigPher); c.Move(TrailPher); c.Move(BuildPher); c.Move(ExitMark);
        PherBlocks.Dispose(); PherBlocks = NativeArray<byte>(to.CellCount() / PherBlock + 1); std::memset(PherBlocks.data, 1, PherBlocks.Length()); // zählt beim nächsten Verfliegen neu
        c.Move(DistOut, (ushort)Far); c.Move(DistRest, (ushort)Far); c.Move(DistBrood, (ushort)Far); c.Move(DistPupa, (ushort)Far); c.Move(DistStray, (ushort)Far); c.Move(DistFree, (ushort)Far);
        int qn = math::max(1024, to.CellCount());
        NativeArray<int>* queues[6] = {&queueOut, &queueRest, &queueBrood, &queuePupa, &queueStray, &queueFree};
        for (int k6 = 0; k6 < 6; k6++)
        {
            int s = k6 < 5 ? k6 : 6; // Platz 5 zählt nur die Brut
            NativeArray<int> q(qn);
            for (int i = 0; i < queueLen[s]; i++) q[i] = c.Index((*queues[k6])[i]);
            queues[k6]->Dispose();
            *queues[k6] = q;
        }
        if (tipRequest[0] >= 0) tipRequest[0] = c.Index(tipRequest[0]);
        crowd.Move(Crowd); crowd.Move(Huddle); crowd.Move(RestLoad);
        CrowdTouchedFor = nullptr; // beim nächsten Zählen ganz neu
        k.Move(FoodTrail); k.Move(WaitMap);
        // Reize: je Zone nebeneinander alle Aufgaben
        NativeArray<float> stim(zone.Count() * Task::Count);
        for (int i = 0; i < TaskStim.Length(); i++) stim[zone.Index(i / Task::Count) * Task::Count + i % Task::Count] = TaskStim[i];
        TaskStim.Dispose(); TaskStim = stim;
        zone.Move(StimOn);
        zone.Move(ZoneDig); zone.Move(ZoneBuild);
        CrowdGrid = AntSim::CrowdGrid::Create(to);
        Zones = TaskZones::Create(to);
        grid = to;
    }

    void Foraging::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid k = AntSim::Regrid::Columns(from, to), crowd = AntSim::Regrid::Blocks(from, to, CrowdGrid::Cell);
        k.Move(Smell); k.Move(Home); k.Move(smellFast); k.Move(smellSlow); k.Move(rawFast); k.Move(rawSlow);
        crowd.Move(cellHunger); crowd.Move(cellCount); crowd.Move(cellProtein);
        blocksX = to.size.x / 4 + 1;
        blockCount.Dispose();
        blockCount = NativeArray<int>(blocksX * (to.size.z / 4 + 1));
        for (int i = 0; i < Minds.Length(); i++) Minds[i].block = -1; // Track zählt neu
    }

    void Hygiene::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid c = AntSim::Regrid::Blocks(from, to, 1);
        c.Move(DistToilet, (ushort)AntSystem::Far);
        c.Numbers(toiletQueue);
    }

    void Alarm::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid c = AntSim::Regrid::Blocks(from, to, 1), crowd = AntSim::Regrid::Blocks(from, to, CrowdGrid::Cell);
        c.Move(DistSafe, (ushort)AntSystem::Far);
        c.Numbers(safeQueue);
        crowd.Move(Scent); crowd.Move(Acid);
        size_t n = (size_t)crowd.Count();
        flow.assign(n, 0.0f); open.assign(n, 0.0f);
        for (auto& l : link) l.assign(n, 0.0f);
        if (!scentOn) lo = crowd.to;
    }

    void ColonyYear::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid c = AntSim::Regrid::Blocks(from, to, 1);
        c.Move(DistStrewn, (ushort)AntSystem::Far);
        c.Numbers(strewnQueue);
    }

    void Habitat::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid::Columns(from, to).Move(Liquid);
        if (StreamEdge.IsCreated()) AntSim::Regrid::Columns(from, to).Move(StreamEdge, 99.0f);
        LadybirdBody.init = 0; // der Ursprung in cm hat sich verschoben
        Grid = to; // Wärmegitter bleibt: rechts davon gilt die Temperatur der rechten Seite (Raum)
        if (HasStream() && DecoBodies.size() > Deco.size()) FillFall(DecoBodies.back().center);
    }

    void Habitat::AddSugar(int x, int z)
    {
        if (!On || Item(HabitatItem::SugarWater2).kind != HabitatItem::None) return;
        HabitatItem it;
        it.kind = HabitatItem::SugarWater2;
        it.endless = endless;
        it.pos = float3((float)x, (float)soilRef->InitialHeight[x + Grid.size.x * z], (float)z);
        it.capacity = it.amount = Settings->sugarVolume;
        it.molar = Settings->sugarMolar;
        Item(HabitatItem::SugarWater2) = it;
        beyondSugar = true;
        BuildDish(soilRef, HabitatItem::SugarWater2, 3.0f, 2);
    }

    NestDoors AntSystem::Doors() const
    {
        NestDoors d;
        d.main = NestEntrance;
        d.second = SecondEntrance;
        if (SecondEntrance.y >= 0) d.settle = TemperatureAt(30.0f) < Settings->tasks.coldCluster + 6.0f ? 0.0f : Settings->connect.connectSettle;
        return d;
    }

    bool AntSystem::DigSecondNest(SoilSystem* soil, int x)
    {
        int free = -1;
        for (int k = 1; k < Chambers.Length() && free < 0; k++) if (Chambers[k].w <= 0.0f) free = k;
        if (free < 0) return false;
        int z = 1;
        if (grid.Round())
        {
            float2 at = grid.OnRim((float)x, 1.0f, 1.5f);
            x = (int)math::round(at.x); z = (int)math::round(at.y);
        }
        int top = grid.size.y - 1;
        while (top > 0 && soil->IsAir(int3(x, top, z))) top--;
        int depth = math::min(30, top - 8);
        if (depth < 10) return false;
        // wie die Gründungskammer (DigFoundingChamber), nur kleiner: von hier gräbt die Kolonie selbst weiter
        float4 center = float4((float)x, (float)(top - depth), (float)z, 1.0f + 2.0f + ChamberUtil::GlassW(grid, (float)x, (float)z));
        float4 shape = float4(p.chamberRadiusMax, p.chamberHeight + 0.5f, 6.0f, 0.5f);
        Chambers[free] = center; ChamberShape[free] = shape; ChamberInfo[free] = float4(0.0f, 0.0f, 0.0f, 0.0f);
        Stats[AntStat::Chambers] = Stats[AntStat::Chambers] + 1;
        int3 lo, hi;
        ChamberUtil::Bounds(grid, center, shape, lo, hi);
        for (int cz = lo.z; cz <= hi.z; cz++)
        for (int cy = lo.y; cy <= hi.y; cy++)
        for (int cx = lo.x; cx <= hi.x; cx++)
            if (ChamberUtil::Inside(int3(cx, cy, cz), center, shape)) soil->Carve(int3(cx, cy, cz));
        for (int cy = (int)center.y; cy <= top; cy++)
        for (int cz = z - 1; cz <= z + 1; cz++)
        for (int cx = x - 1; cx <= x + 1; cx++) soil->Carve(int3(cx, cy, cz));
        for (int cz = z - 1; cz <= z + 3; cz++)
        for (int cx = x - 3; cx <= x + 3; cx++)
        {
            DigPher[grid.Index(cx, (int)center.y, cz)] = 2.0f;
            PherBlocks[grid.Index(cx, (int)center.y, cz) / PherBlock] = 1;
        }
        SecondEntrance = int3(x, top + 1, z);
        return true;
    }

    void SimWorld::ScheduleSettlers()
    {
        constexpr int Every = 10;
        if (Tick % Every != 3) return;
        const ConnectSettings& s = Ants.Settings->connect;
        const GridInfo& g = Soil.Grid;
        const float dt = Every * TickSeconds;
        const int3 door = Ants.SecondEntrance;
        const int n = Ants.Ants.Length();
        const bool cold = Ants.Doors().settle <= 0.0f;
        int home = 0, there = 0, moving = 0;
        for (int i = 1; i < n; i++)
        {
            Ant& a = Ants.Ants[i];
            if (a.state == AntState::Unborn || a.state == AntState::Queen) continue;
            home++;
            const int zone = g.Zone((float)a.cell.x);
            const bool outside = AntUtil::AtSurface(g, Soil.HeightMap, Soil.InitialHeight, a.cell);
            if (zone == 2) Ants.SecondFound = true;
            if (cold && zone == 2 && Ants.Orders[i].kind == OrderKind::None && a.state == AntState::Rest)
            {
                // Herbst: heim zur Königin, solange sie noch gut laufen können
                AntOrder back;
                back.kind = OrderKind::Settle; back.walk = OrderWalk::Field; back.field = OrderField::Out; back.item = 1; back.target = Ants.NestEntrance;
                back.wait = (float)(i % 120);
                Ants.Orders[i] = back;
            }
            AntOrder& o = Ants.Orders[i];
            if (o.kind != OrderKind::Settle) { there += zone == 2 && !outside; continue; }
            const bool homeward = o.item == 1;
            const int goal = homeward ? 0 : 2;
            if (zone == goal && !outside) // angekommen: ab jetzt lebt sie hier
            {
                o = AntOrder(); a.state = AntState::Rest; there += goal == 2;
                continue;
            }
            there += zone == 2 && !outside;
            if ((cold && !homeward) || o.time > 1800.0f) { o = AntOrder(); a.state = AntState::Explore; continue; }
            moving += !homeward;
            // am Eingang des Ziels: hinunter ins Nest
            o.field = zone == goal && math::length(float2((a.cell - o.target).xz())) < 6.0f ? OrderField::Rest : OrderField::Out;
        }
        Ants.SecondAnts = there;
        if (Tick % 1200 == 3) // Volumen drüben (wie NestVolumeJob)
        {
            int v = 0;
            for (int z = 0; z < g.size.z; z++)
            {
                const int* ih = &Soil.InitialHeight.data[g.size.x * z];
                int top = 0;
                for (int x = g.gapHi; x < g.size.x; x++) top = math::max(top, ih[x] - 2);
                for (int y = 0; y < top; y++)
                {
                    const byte* row = &Soil.Cells.data[g.Index(0, y, z)];
                    for (int x = g.gapHi; x < g.size.x; x++) v += row[x] == CellType::Air && y < ih[x] - 2;
                }
            }
            Ants.SecondVolume = v;
        }
        Ants.settleWait -= dt;
        if (!Ants.SecondFound || cold || Ants.settleWait > 0.0f || (float)(there + moving) >= s.connectShare * (float)home) return;
        Ants.settleWait = s.connectEvery;
        // Wen trifft es: eine Ruhende aus dem Hauptnest, die den Ausgang kennt (keine Jungtiere). Zufall aus Seed und Tick.
        Random rng(math::hash(uint2(Seed ^ 0x5e771eu, (uint)Tick)) | 1u);
        for (int t = 0; t < 40; t++)
        {
            int i = rng.NextInt(1, n);
            Ant& a = Ants.Ants[i];
            if (a.state != AntState::Rest || a.age < Ants.p.nurseAge || g.Zone((float)a.cell.x) != 0 || Ants.Orders[i].kind != OrderKind::None) continue;
            if (Ants.DistOut[g.Index(a.cell)] == OrderPath::Far) continue;
            AntOrder o;
            o.kind = OrderKind::Settle; o.walk = OrderWalk::Field; o.field = OrderField::Out; o.target = door;
            Ants.Orders[i] = o;
            break;
        }
    }

    int SimWorld::AntsBeyond() const
    {
        const GridInfo& g = Soil.Grid;
        int n = 0;
        if (g.Connected())
            for (int i = 0; i < Ants.Ants.Length(); i++) n += Ants.Ants[i].state != AntState::Unborn && Ants.Ants[i].cell.x >= g.gapLo;
        return n;
    }

    bool SimWorld::AttachTerrarium()
    {
        if (!Initialized || Soil.Grid.Connected()) return false;
        const ConnectSettings& s = Ants.Settings->connect;
        const GridInfo from = Soil.Grid;
        // Lücke und Breite auf 8 gerundet, damit Wärme-, Feuchte- und Zählblöcke nicht über die Scheiben reichen
        int gapLo = from.size.x, gapHi = (gapLo + math::max(8, s.connectGap) + 7) / 8 * 8;
        int width = from.Round() ? gapLo : math::max(40, (s.connectSizeX + 7) / 8 * 8); // rund: gleicher Zylinder noch einmal
        int r = math::clamp(s.connectTube, 3, 10);
        int cz = math::clamp((int)math::round(s.connectZ * (float)(from.size.z - 1)), r + 2, from.size.z - 3 - r);
        if (from.Round()) cz = from.size.z / 2; // rund: dort, wo der Zylinder den Rasterrand berührt

        // Der Schlauch sitzt 1 mm über dem höchsten Sand an der Öffnung (auch über einem aufgeschütteten Hügel)
        Soil.UpdateHeightMapNow();
        int ground = 0;
        for (int z = cz - r; z <= cz + r; z++)
        for (int x = gapLo - (from.Round() ? GridInfo::TubeReach : 3); x < gapLo; x++)
            if (from.ColumnFree(x, z)) ground = math::max(ground, Soil.HeightMap[x + from.size.x * z] + 1);
        int floorY = ground + 1;
        if (floorY + 2 * r + 2 >= from.size.y) return false;

        GridInfo to = GridInfo::Create(gapHi + width, from.size.y, from.size.z, from.cell);
        to.origin = from.origin; // das erste Terrarium bleibt, wo es ist
        to.gapLo = gapLo; to.gapHi = gapHi;
        to.roundR = from.roundR; to.roundD2 = from.roundD2;
        to.tubeR = r; to.tubeY = floorY + r; to.tubeZ = cz;

        Soil.Regrid(from, to);
        Ants.Regrid(from, to);
        Foraging.Regrid(from, to);
        Hygiene.Regrid(from, to);
        Alarm.Regrid(from, to);
        Year.Regrid(from, to);
        Habitat.Regrid(from, to);
        SettledDay = Clock.day; // neue Umgebung: wieder unruhig
        Motion.DisposeTraffic(); // wird beim nächsten Tick neu gezählt
        // Schon hier neu anlegen: Wer genau jetzt speichert, bekäme sonst einen Stand, der nach dem Laden etwas anders weiterläuft
        if (Motion.Nearby.IsCreated()) Motion.PrepareCounts(&Ants, &Soil);

        // Feuchte drüben wie im ersten Terrarium: Mittel der Bodenzellen über die Tiefe, je Spalte x und Höhe
        const int H = to.size.y;
        std::vector<float> wet((size_t)gapLo * H, 0.0f);
        for (int x = 0; x < gapLo; x++)
        {
            float last = math::saturate(Soil.Settings->startMoisture);
            for (int y = 0; y < H; y++)
            {
                float sum = 0.0f; int n = 0;
                for (int z = 0; z < to.size.z; z++)
                {
                    int i = to.Index(x, y, z);
                    if (Soil.Cells[i] == CellType::Soil) { sum += Soil.Moisture[i]; n++; }
                }
                if (n > 0) last = sum / (float)n;
                wet[(size_t)y * gapLo + x] = last;
            }
        }

        for (int z = 0; z < to.size.z; z++)
        for (int x = from.Round() ? gapLo - GridInfo::TubeReach : gapLo; x < to.size.x; x++)
        {
            int col = x + to.size.x * z;
            if (x < gapLo && !to.InReach(x, z)) continue; // rund: im ersten Glas nur das Stück Schlauch durch die Wölbung
            if (x < gapHi || (to.Round() && !to.InRound(x, z)))
            {
                for (int y = 0; y < H; y++)
                {
                    int i = to.Index(x, y, z);
                    bool inside = to.InTube(int3(x, y, z));
                    Soil.Cells[i] = inside ? CellType::Air : CellType::Solid;
                    Soil.Fill[i] = inside ? (byte)0 : (byte)CellFill::Full;
                }
                Soil.InitialHeight[col] = to.ColumnFree(x, z) ? floorY : H;
                continue;
            }
            // sanft gewelltes Gelände wie im ersten, zur Öffnung hin auf Höhe des Schlauchs
            float n = 0.5f * noise::cnoise(float2((float)x * 0.025f + 3.1f, (float)z * 0.025f + 7.3f));
            float h = (float)Soil.Settings->soilHeight + n * 10.0f;
            float away = math::length(float2((float)(x - gapHi), (float)math::max(0, math::abs(z - cz) - r)));
            h = math::lerp((float)(floorY - 1), h, math::smoothstep(4.0f, 40.0f, away));
            int top = math::clamp((int)math::round(h), 1, H - 20);
            int mx = math::min(gapLo - 1, (x - gapHi) * gapLo / width);
            for (int y = 0; y < top; y++)
            {
                int i = to.Index(x, y, z);
                Soil.Cells[i] = CellType::Soil;
                Soil.Fill[i] = CellFill::Full;
                Soil.Moisture[i] = wet[(size_t)y * gapLo + mx];
            }
            Soil.InitialHeight[col] = top;
            Soil.StartSurface[col] = math::clamp(h, 1.0f, (float)(H - 20));
            Soil.SoilTop = math::max(Soil.SoilTop, top);
        }
        const HabitatSettings& hs = Ants.Settings->habitat;
        if (Habitat.On && s.connectSugar) 
        {
            float2 at = to.PlaceXZ(2.0f / 3.0f, hs.sugarZ, true);
            if (to.Round()) Habitat.AddSugar((int)at.x, (int)at.y);
            else Habitat.AddSugar(gapHi + width * 2 / 3, (int)(hs.sugarZ * (float)(to.size.z - 1)));
        }
        if (Habitat.On && hs.wetLevel > 0.0f) // feuchte Seite wie im ersten: rechts unten
        {
            const HabitatItem& w = Habitat.Item(HabitatItem::WetSide);
            float half = 0.11f * (float)width, mid = (float)gapHi + hs.wetX * (float)(width - 1);
Habitat::WetSource(&Soil, hs, (int)(mid - half), (int)(mid + half), (int)(w.pos.z - w.half.z), (int)(w.pos.z + w.half.z));
        }
        if (s.connectNest) Ants.DigSecondNest(&Soil, gapHi + width / 3);
        for (int i = 0; i < Soil.satChanged.Length(); i++) Soil.satChanged[i] = 1;
        Soil.MarkAllDirty();
        Soil.UpdateHeightMapNow();
        Soil.MarkAllDirty(); // die Höhenkarte hat columnDirty gelöscht, Zeichnen und Feuchte sollen alles neu ansehen
        return true;
    }
}
