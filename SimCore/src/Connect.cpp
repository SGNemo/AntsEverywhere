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
        k.Move(columnDirty); k.Move(HeightMap); k.Move(InitialHeight);
        zone.Move(WetZone); zone.Move(SatBlock);
        brick.Move(sourceBrick); brick.Move(satChanged); brick.Move(chunkWet); brick.Move(chunkResult);
        chunk.Move(ChunkDirty); chunk.Move(ChunkActive); chunk.Move(ChunkLayers); chunk.Move(chunkAirLayers);
        Grid = to;
    }

    void AntSystem::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid c = AntSim::Regrid::Blocks(from, to, 1), k = AntSim::Regrid::Columns(from, to);
        AntSim::Regrid crowd = AntSim::Regrid::Blocks(from, to, AntSim::CrowdGrid::Cell), zone = AntSim::Regrid::Blocks(from, to, TaskZones::Cell);
        c.Move(DigPher); c.Move(TrailPher); c.Move(BuildPher); c.Move(ExitMark);
        c.Move(DistOut, (ushort)Far); c.Move(DistRest, (ushort)Far); c.Move(DistBrood, (ushort)Far); c.Move(DistPupa, (ushort)Far);
        int qn = math::max(1024, to.size.x * to.size.z * math::min(to.size.y, 160));
        NativeArray<int>* queues[4] = {&queueOut, &queueRest, &queueBrood, &queuePupa};
        for (int s = 0; s < 4; s++)
        {
            NativeArray<int> q(qn);
            for (int i = 0; i < queueLen[s]; i++) q[i] = c.Index((*queues[s])[i]);
            queues[s]->Dispose();
            *queues[s] = q;
        }
        if (tipRequest[0] >= 0) tipRequest[0] = c.Index(tipRequest[0]);
        crowd.Move(Crowd); crowd.Move(Huddle);
        CrowdTouchedFor = nullptr; // beim nächsten Zählen ganz neu
        k.Move(FoodTrail);
        // Reize: je Zone nebeneinander alle Aufgaben
        NativeArray<float> stim(zone.Count() * Task::Count);
        for (int i = 0; i < TaskStim.Length(); i++) stim[zone.Index(i / Task::Count) * Task::Count + i % Task::Count] = TaskStim[i];
        TaskStim.Dispose(); TaskStim = stim;
        zone.Move(ZoneDig); zone.Move(ZoneBuild);
        CrowdGrid = AntSim::CrowdGrid::Create(to);
        Zones = TaskZones::Create(to);
        grid = to;
    }

    void Foraging::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid k = AntSim::Regrid::Columns(from, to), crowd = AntSim::Regrid::Blocks(from, to, CrowdGrid::Cell);
        k.Move(Smell); k.Move(Home); k.Move(smellFast); k.Move(smellSlow); k.Move(rawFast); k.Move(rawSlow);
        crowd.Move(cellHunger); crowd.Move(cellCount);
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

    void Habitat::Regrid(const GridInfo& from, const GridInfo& to)
    {
        AntSim::Regrid::Columns(from, to).Move(Liquid);
        Grid = to; // Wärmegitter bleibt: rechts davon gilt die Temperatur der rechten Seite (Raum)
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
        int width = math::max(40, (s.connectSizeX + 7) / 8 * 8);
        int r = math::clamp(s.connectTube, 3, 10);
        int cz = math::clamp((int)math::round(s.connectZ * (float)(from.size.z - 1)), r + 2, from.size.z - 3 - r);

        // Der Schlauch sitzt 1 mm über dem höchsten Sand an der Öffnung (auch über einem aufgeschütteten Hügel)
        Soil.UpdateHeightMapNow();
        int ground = 0;
        for (int z = cz - r; z <= cz + r; z++)
        for (int x = gapLo - 3; x < gapLo; x++) ground = math::max(ground, Soil.HeightMap[x + from.size.x * z] + 1);
        int floorY = ground + 1;
        if (floorY + 2 * r + 2 >= from.size.y) return false;

        GridInfo to = GridInfo::Create(gapHi + width, from.size.y, from.size.z, from.cell);
        to.origin = from.origin; // das erste Terrarium bleibt, wo es ist
        to.gapLo = gapLo; to.gapHi = gapHi;
        to.tubeR = r; to.tubeY = floorY + r; to.tubeZ = cz;

        Soil.Regrid(from, to);
        Ants.Regrid(from, to);
        Foraging.Regrid(from, to);
        Hygiene.Regrid(from, to);
        Alarm.Regrid(from, to);
        Habitat.Regrid(from, to);
        if (Motion.Traffic.IsCreated()) { Motion.Traffic.Dispose(); Motion.trafficAt.Dispose(); } // wird beim nächsten Tick neu gezählt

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
        for (int x = gapLo; x < to.size.x; x++)
        {
            int col = x + to.size.x * z;
            if (x < gapHi)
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
            Soil.SoilTop = math::max(Soil.SoilTop, top);
        }
        const HabitatSettings& hs = Ants.Settings->habitat;
        if (Habitat.On && s.connectSugar) Habitat.AddSugar(gapHi + width * 2 / 3, (int)(hs.sugarZ * (float)(to.size.z - 1)));
        if (Habitat.On && hs.wetLevel > 0.0f) // feuchte Seite wie im ersten: rechts unten
        {
            const HabitatItem& w = Habitat.Item(HabitatItem::WetSide);
            float half = 0.11f * (float)width, mid = (float)gapHi + hs.wetX * (float)(width - 1);
            Soil.SetWaterSource(int3((int)(mid - half), 5, (int)(w.pos.z - w.half.z)), int3((int)(mid + half), 25, (int)(w.pos.z + w.half.z)), hs.wetLevel);
        }
        for (int i = 0; i < Soil.satChanged.Length(); i++) Soil.satChanged[i] = 1;
        Soil.MarkAllDirty();
        Soil.UpdateHeightMapNow();
        Soil.MarkAllDirty(); // die Höhenkarte hat columnDirty gelöscht, Zeichnen und Feuchte sollen alles neu ansehen
        return true;
    }
}
