// Portiert aus Assets/AntSim/Runtime/SoilSystem.cs (bitgleich, siehe SimCore/PORTING.md).
#include "antsim/SoilSystem.h"

namespace AntSim
{
    // ------------------------------------------------------------------ SoilEdit
    bool SoilEdit::TakeGrain(int index, float& grainMoisture)
    {
        if (cells[index] == CellType::Air || cells[index] == CellType::Solid)
        {
            grainMoisture = 0.0f;
            return false;
        }
        grainMoisture = moisture[index];
        cells[index] = CellType::Air;
        moisture[index] = 0.0f;
        if (fill.IsCreated()) fill[index] = 0;
        int3 q = grid.Coord(index);
        SoilUtil::MarkChanged(grid, q, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
        LoosenCrumbs(q);
        return true;
    }

    bool SoilEdit::PlaceGrain(int index, float m)
    {
        if (cells[index] != CellType::Air) return false;
        cells[index] = CellType::Loose;
        moisture[index] = m;
        if (fill.IsCreated()) fill[index] = CellFill::Full;
        SoilUtil::MarkChanged(grid, grid.Coord(index), chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
        return true;
    }

    bool SoilEdit::TakeLoad(int index, float& loadMoisture)
    {
        byte t = cells[index];
        if (t == CellType::Air || t == CellType::Solid)
        {
            loadMoisture = 0.0f;
            return false;
        }
        int f = fill.IsCreated() ? fill[index] : CellFill::Full;
        if (f <= 1) return TakeGrain(index, loadMoisture); // letzte Ladung: Zelle wird leer
        loadMoisture = moisture[index];
        fill[index] = (byte)(f - 1);
        SoilUtil::MarkChanged(grid, grid.Coord(index), chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
        return true;
    }

    bool SoilEdit::PlaceLoad(int index, float m)
    {
        if (!fill.IsCreated()) return PlaceGrain(index, m);
        int3 q = grid.Coord(index);
        if (grid.InGap(q.x) || (grid.Round() && !grid.InRound(q.x, q.z))) return false; // im Schlauch bleibt kein Sand liegen
        int target = index;
        int3 below = q + int3(0, -1, 0);
        if (grid.InBounds(below))
        {
            int bi = grid.Index(below);
            if (cells[bi] == CellType::Loose && fill[bi] < CellFill::Full) target = bi;
        }
        byte t = cells[target];
        if (t == CellType::Air)
        {
            cells[target] = CellType::Loose;
            moisture[target] = m;
            fill[target] = 1;
        }
        else if (t == CellType::Loose && fill[target] < CellFill::Full)
        {
            int f = fill[target];
            moisture[target] = (moisture[target] * f + m) / (float)(f + 1);
            fill[target] = (byte)(f + 1);
        }
        else return false;
        SoilUtil::MarkChanged(grid, grid.Coord(target), chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
        return true;
    }

    bool SoilEdit::PressLoad(int index, float m)
    {
        const byte t = cells[index];
        const int f = t == CellType::Air ? 0 : fill.IsCreated() ? (int)fill[index] : (int)CellFill::Full;
        if (t == CellType::Solid || f >= CellFill::Full || !fill.IsCreated()) return false;
        moisture[index] = (moisture[index] * (float)f + m) / (float)(f + 1);
        cells[index] = CellType::Soil;
        fill[index] = (byte)(f + 1);
        SoilUtil::MarkChanged(grid, grid.Coord(index), chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
        return true;
    }

    void SoilEdit::LoosenCrumbs(int3 dug)
    {
        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            int3 q = dug + int3(dx, dy, dz);
            if (!grid.InBounds(q)) continue;
            int qi = grid.Index(q);
            if (cells[qi] != CellType::Soil) continue;
            if (CrumbUtil::AirFaces(grid, cells, q) >= 5)
            {
                cells[qi] = CellType::Loose;
                SoilUtil::MarkChanged(grid, q, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
            }
        }
    }

    // ------------------------------------------------------------------ SoilSystem
    void SoilSystem::Init(SoilSettings* s, uint seed)
    {
        Dispose();
        Settings = s;
        this->seed = seed;
        p = SoilParams::From(*s);
        Grid = s->roundGlass ? GridInfo::CreateRound(s->sizeX, s->sizeY, s->sizeZ, s->cellSize)
                             : GridInfo::Create(s->sizeX, s->sizeY, s->sizeZ, s->cellSize);
        GridInfo g = Grid;
        Cells = NativeArray<byte>(g.CellCount());
        Moisture = NativeArray<float>(g.CellCount());
        Fill = NativeArray<byte>(g.CellCount());
        WaterSource = NativeArray<byte>(g.CellCount());
        WetZone = NativeArray<byte>(SoilWater::ZoneCount(g));
        SatBlock = NativeArray<byte>(SoilWater::ZoneCount(g));
        sourceBrick = NativeArray<byte>(SoilUtil::WetBrickCount(g));
        satChanged = NativeArray<byte>(SoilUtil::WetBrickCount(g));
        wetZoneCount = NativeArray<int>(1);
        hasSources = false;
        moistureTmp = NativeArray<float>(g.CellCount());
        ChunkDirty = NativeArray<byte>(g.ChunkCount());
        ChunkActive = NativeArray<byte>(g.ChunkCount());
        ChunkLayers = NativeArray<uint>(g.ChunkCount());
        chunkWet = NativeArray<byte>(SoilUtil::WetBrickCount(g));
        chunkResult = NativeArray<byte>(SoilUtil::WetBrickCount(g));
        columnDirty = NativeArray<byte>(g.ColumnCount());
        chunkAirLayers = NativeArray<uint>(g.ChunkCount());
        HeightMap = NativeArray<int>(g.ColumnCount());
        InitialHeight = NativeArray<int>(g.ColumnCount());
        StartSurface = NativeArray<float>(g.ColumnCount());
        Stats = NativeArray<int>(SoilStat::Count);
        statSum = NativeArray<double>(MoistureStatsJob::Parts * 2);
        statPart = -1;
        Generate();
        UpdateHeightMapNow();
        MarkAllDirty();
    }

    /// Natürliches Gelände: ein flacher Hügel hinten links, ein kleiner hinten rechts, dazwischen eine Senke, dazu
    /// feine Unebenheiten. An der Frontscheibe (Nest) bleibt es flach. fx, fz = Anteil 0..1, Ergebnis in Zellen.
    static float Hill(float height, float fx, float fz, int x, int z)
    {
        if (height <= 0.0f) return 0.0f;
        float t = math::saturate((fz - 0.22f) / 0.6f);
        t = t * t * (3.0f - 2.0f * t);
        float a = (fx - 0.24f) / 0.27f, b = (fx - 0.70f) / 0.16f;
        float broad = math::exp(-a * a) + 0.5f * math::exp(-b * b) - 0.12f;
        float fine = noise::cnoise(float2(x * 0.085f + 11.7f, z * 0.085f + 2.9f));
        return height * (broad * t + 0.09f * fine * (0.35f + 0.65f * t));
    }

    void SoilSystem::Generate()
    {
        GridInfo g = Grid;
        SoilSettings* s = Settings;
        SoilTop = 0;
        for (int z = 0; z < g.size.z; z++)
        for (int x = 0; x < g.size.x; x++)
        {
            // sanft gewelltes Gelände (±5 mm)
            float n = 0.5f * noise::cnoise(float2(x * 0.025f + 3.1f, z * 0.025f + 7.3f));
            n += 0.1f * Hill(s->hillHeight, (float)x / (float)(g.size.x - 1), (float)z / (float)(g.size.z - 1), x, z);
            int h = math::clamp(s->soilHeight + (int)math::round(n * 10.0f), 1, g.size.y - 20);
            StartSurface[x + g.size.x * z] = math::clamp((float)s->soilHeight + n * 10.0f, 1.0f, (float)(g.size.y - 20));
            float m = math::saturate(s->startMoisture); // überall gleich feucht
            if (!g.ColumnFree(x, z)) // rundes Glas: außerhalb des Zylinders
            {
                for (int y = 0; y < g.size.y; y++) { int i = g.Index(x, y, z); Cells[i] = CellType::Solid; Fill[i] = CellFill::Full; }
                InitialHeight[x + g.size.x * z] = h;
                continue;
            }
            for (int y = 0; y < h; y++)
            {
                int i = g.Index(x, y, z);
                Cells[i] = CellType::Soil;
                Fill[i] = CellFill::Full;
                Moisture[i] = m;
            }
            InitialHeight[x + g.size.x * z] = h;
            SoilTop = math::max(SoilTop, h);
        }
    }

    void SoilSystem::ScheduleHeightMap(bool all)
    {
        GridInfo g = Grid;
        HeightMapJob job;
        job.grid = g; job.all = all; job.cells = Cells; job.columnDirty = columnDirty; job.heightMap = HeightMap;
        job.initialHeight = InitialHeight; job.shelter = Shelter;
        ScheduleParallel(job, g.ColumnCount(), 256, "HeightMapJob");
    }

    void SoilSystem::ScheduleTick(int64_t tick, float tickSeconds)
    {
        GridInfo g = Grid;
        {
            GrainPhysicsJob job;
            job.grid = g; job.p = p;
            // C#: new Random((seed ^ (uint)(tick * 2654435761L)) | 1u) – long-Multiplikation, untere 32 Bit
            job.rng = Random((seed ^ (uint)(int64_t)((uint64_t)tick * (uint64_t)2654435761LL)) | 1u);
            job.fullSweep = tick % GrainPhysicsJob::SweepTicks == 0; job.activeTicks = ActiveTicks;
            job.cells = Cells; job.moisture = Moisture; job.chunkDirty = ChunkDirty; job.chunkActive = ChunkActive;
            job.chunkLayers = ChunkLayers; job.stats = Stats;
            job.chunkWet = chunkWet; job.columnDirty = columnDirty; job.chunkAirLayers = chunkAirLayers;
            job.fill = Fill;
            Schedule(job, "GrainPhysicsJob");
        }

        // Feuchte alle 5 simulierten Sekunden, nur Bricks, in denen sie sich bewegt oder etwas gegraben/abgelegt wurde.
        // Damit nicht alles in einem Tick anfällt, rechnen die Ticks dazwischen reihum vor (MoistureJob::Prepare).
        MoistureJob mj;
        mj.grid = g; mj.p = p; mj.seconds = 100 * tickSeconds;
        mj.cells = Cells; mj.moistureIn = Moisture; mj.initialHeight = InitialHeight; mj.chunkWet = chunkWet;
        mj.moistureOut = moistureTmp; mj.chunkResult = chunkResult; mj.chunkDirty = ChunkDirty;
        constexpr int PrepareEvery = 6, Slices = 16;
        const int phase = (int)(tick % 100);
        if (phase > 0 && phase % PrepareEvery == 0 && phase / PrepareEvery <= Slices)
        {
            struct Slice
            {
                MoistureJob job;
                int first, count;
                void Execute(int k) { if (first + k < count) job.Prepare(first + k); }
            };
            const int count = chunkResult.Length(), per = (count + Slices - 1) / Slices; // am Stück: Nachbarn liegen im Cache
            ScheduleParallel(Slice{mj, (phase / PrepareEvery - 1) * per, count}, per, 64, "MoisturePrepare");
        }

        if (phase == 0)
        {
            ScheduleParallel(mj, chunkResult.Length(), 16, "MoistureJob");

            CopyChunksJob cj;
            cj.grid = g; cj.chunkResult = chunkResult; cj.src = moistureTmp; cj.dst = Moisture;
            ScheduleParallel(cj, chunkResult.Length(), 16, "CopyChunksJob");

            if (hasSources)
            {
                WaterSourceJob sj;
                sj.grid = g; sj.cells = Cells; sj.moisture = Moisture; sj.source = WaterSource; sj.sourceBrick = sourceBrick;
                sj.chunkResult = chunkResult; sj.chunkDirty = ChunkDirty;
                ScheduleParallel(sj, sourceBrick.Length(), 64, "WaterSourceJob");
            }

            MoistureWetJob wj;
            wj.grid = g; wj.chunkResult = chunkResult; wj.chunkWet = chunkWet; wj.chunkAirLayers = chunkAirLayers;
            Schedule(wj, "MoistureWetJob");

            // Nasszonen: gesättigte 4-mm-Blöcke und ihre Umgebung (nur bei Änderungen neu)
            WetBlockJob bj;
            bj.grid = g; bj.saturated = Settings ? Settings->saturatedMoisture : 0.9f;
            bj.cells = Cells; bj.moisture = Moisture; bj.chunkResult = chunkResult; bj.satBlock = SatBlock; bj.satChanged = satChanged;
            ScheduleParallel(bj, chunkResult.Length(), 16, "WetBlockJob");

            WetZoneJob zj;
            zj.grid = g; zj.distance = Settings ? Settings->noDigDistance : 12;
            zj.satBlock = SatBlock; zj.satChanged = satChanged; zj.wetZone = WetZone; zj.zoneCount = wetZoneCount;
            Schedule(zj, "WetZoneJob");
        }
    }

    void SoilSystem::Carve(int3 c)
    {
        GridInfo g = Grid;
        if (!g.InBounds(c)) return;
        int i = g.Index(c);
        Cells[i] = CellType::Air;
        Fill[i] = 0;
        Moisture[i] = 0.0f;
        SoilUtil::MarkChanged(g, c, ChunkDirty, ChunkActive, ChunkLayers, chunkWet, columnDirty, ActiveTicks);
    }

    void SoilSystem::Moisten(int3 c, float add)
    {
        GridInfo g = Grid;
        if (!g.InBounds(c)) return;
        int i = g.Index(c);
        if (Cells[i] != CellType::Soil && Cells[i] != CellType::Loose) return;
        Moisture[i] = math::saturate(Moisture[i] + add);
        SoilUtil::MarkChanged(g, c, ChunkDirty, ChunkActive, ChunkLayers, chunkWet, columnDirty, ActiveTicks);
    }

    void SoilSystem::SetSolid(int3 c, bool solid)
    {
        GridInfo g = Grid;
        if (!g.InBounds(c)) return;
        int i = g.Index(c);
        byte want = solid ? CellType::Solid : CellType::Air;
        if (Cells[i] == want) return;
        if (!solid && Cells[i] != CellType::Solid) return; // nur feste Gegenstände entfernen, keinen Sand
        Cells[i] = want;
        Fill[i] = solid ? CellFill::Full : 0;
        Moisture[i] = 0.0f;
        SoilUtil::MarkChanged(g, c, ChunkDirty, ChunkActive, ChunkLayers, chunkWet, columnDirty, ActiveTicks);
    }

    void SoilSystem::SetSolidBox(int3 lo, int3 hi, bool solid)
    {
        lo = math::max(lo, int3::zero());
        hi = math::min(hi, Grid.size - 1);
        for (int z = lo.z; z <= hi.z; z++)
        for (int y = lo.y; y <= hi.y; y++)
        for (int x = lo.x; x <= hi.x; x++)
            SetSolid(int3(x, y, z), solid);
    }

    void SoilSystem::SetWaterSource(int3 lo, int3 hi, float level)
    {
        GridInfo g = Grid;
        lo = math::max(lo, int3::zero());
        hi = math::min(hi, g.size - 1);
        byte v = level <= 0.0f ? (byte)0 : (byte)math::clamp((int)math::round(level * 255.0f), 1, 255);
        for (int z = lo.z; z <= hi.z; z++)
        for (int y = lo.y; y <= hi.y; y++)
        for (int x = lo.x; x <= hi.x; x++)
        {
            if (g.Round() && !g.InRound(x, z)) continue;
            int i = g.Index(x, y, z);
            WaterSource[i] = v;
            SoilUtil::MarkWet(g, int3(x, y, z), chunkWet);
        }
        // Brick-Merker neu aufbauen
        for (int b = 0; b < sourceBrick.Length(); b++) sourceBrick[b] = 0;
        hasSources = false;
        for (int i = 0; i < WaterSource.Length(); i++)
        {
            if (WaterSource[i] == 0) continue;
            int3 c = g.Coord(i);
            sourceBrick[SoilUtil::WetIndex(g, c / SoilUtil::WetBrick)] = 1;
            hasSources = true;
        }
    }

    void SoilSystem::SetupWetSide(int side, int width, float level)
    {
        GridInfo g = Grid;
        int3 lo = int3::zero(), hi = g.size - 1;
        width = math::max(width, 1);
        switch (side)
        {
            case 0: hi.z = width - 1; break;
            case 1: hi.x = width - 1; break;
            case 2: lo.z = g.size.z - width; break;
            default: lo.x = g.size.x - width; break;
        }
        SetWaterSource(lo, hi, level);
    }

    void SoilSystem::MarkAllDirty()
    {
        for (int i = 0; i < ChunkDirty.Length(); i++)
        {
            ChunkDirty[i] = 1;
            ChunkLayers[i] = ~0u;
        }
        for (int i = 0; i < chunkWet.Length(); i++) chunkWet[i] = 1;
        for (int i = 0; i < columnDirty.Length(); i++) columnDirty[i] = 1;
    }

    float SoilSystem::AverageMoisture()
    {
        MoistureStatsJob job;
        job.cells = Cells; job.moisture = Moisture; job.result = statSum;
        const bool first = statPart < 0;
        for (int k = 0; k < (first ? MoistureStatsJob::Parts : 1); k++)
        {
            statPart = (statPart + 1) % MoistureStatsJob::Parts;
            job.part = statPart;
            Schedule(job, "MoistureStatsJob");
        }
        double sum = 0.0, count = 0.0;
        for (int k = 0; k < MoistureStatsJob::Parts; k++) { sum += statSum[k * 2]; count += statSum[k * 2 + 1]; }
        return count > 0.0 ? (float)(sum / count) : 0.0f;
    }

    void SoilSystem::WaterAt(int cx, int cz, int radius, float amount)
    {
        GridInfo g = Grid;
        for (int z = cz - radius; z <= cz + radius; z++)
        for (int x = cx - radius; x <= cx + radius; x++)
        {
            if (!g.ColumnFree(x, z)) continue;
            float r = math::length(float2((float)(x - cx), (float)(z - cz))) / radius;
            if (r > 1.0f) continue;
            float add = amount * (1.0f - r * r);
            int y = g.size.y - 1;
            while (y >= 0 && Cells[g.Index(x, y, z)] == CellType::Air) y--;
            for (int k = 0; k < 8 && y - k >= 0; k++)
            {
                int i = g.Index(x, y - k, z);
                if (Cells[i] == CellType::Air || Cells[i] == CellType::Solid) continue;
                Moisture[i] = math::saturate(Moisture[i] + add * (1.0f - k * 0.1f));
                SoilUtil::MarkChanged(g, int3(x, y - k, z), ChunkDirty, ChunkActive, ChunkLayers, chunkWet, columnDirty, ActiveTicks);
            }
        }
    }

    void SoilSystem::DryOut()
    {
        for (int i = 0; i < Moisture.Length(); i++) Moisture[i] *= 0.25f;
        for (int i = 0; i < ChunkDirty.Length(); i++)
        {
            ChunkDirty[i] = 1;
            ChunkActive[i] = 60;
            ChunkLayers[i] = ~0u;
        }
        for (int i = 0; i < chunkWet.Length(); i++) chunkWet[i] = 1;
    }

    void SoilSystem::Dispose()
    {
        if (Cells.IsCreated()) Cells.Dispose();
        if (Fill.IsCreated()) Fill.Dispose();
        if (WaterSource.IsCreated()) WaterSource.Dispose();
        if (WetZone.IsCreated()) WetZone.Dispose();
        if (SatBlock.IsCreated()) SatBlock.Dispose();
        if (sourceBrick.IsCreated()) sourceBrick.Dispose();
        if (satChanged.IsCreated()) satChanged.Dispose();
        if (wetZoneCount.IsCreated()) wetZoneCount.Dispose();
        if (Moisture.IsCreated()) Moisture.Dispose();
        if (moistureTmp.IsCreated()) moistureTmp.Dispose();
        if (chunkWet.IsCreated()) chunkWet.Dispose();
        if (chunkResult.IsCreated()) chunkResult.Dispose();
        if (columnDirty.IsCreated()) columnDirty.Dispose();
        if (chunkAirLayers.IsCreated()) chunkAirLayers.Dispose();
        if (ChunkDirty.IsCreated()) ChunkDirty.Dispose();
        if (ChunkActive.IsCreated()) ChunkActive.Dispose();
        if (ChunkLayers.IsCreated()) ChunkLayers.Dispose();
        if (HeightMap.IsCreated()) HeightMap.Dispose();
        if (InitialHeight.IsCreated()) InitialHeight.Dispose();
        if (StartSurface.IsCreated()) StartSurface.Dispose();
        if (Stats.IsCreated()) Stats.Dispose();
        if (statSum.IsCreated()) statSum.Dispose();
    }

    void SoilSystem::RefreshParams() { if (Settings) p = SoilParams::From(*Settings); }
}
