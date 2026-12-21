// Wasserquellen und Nasszonen im Boden. Beschreibung siehe SoilWater.h.
#include "antsim/SoilWater.h"

namespace AntSim
{
    // ------------------------------------------------------------------ WaterSourceJob
    void WaterSourceJob::Execute()
    {
        for (int b = 0; b < sourceBrick.Length(); b++)
        {
            if (sourceBrick[b] == 0) continue;
            int3 lo = SoilUtil::WetCoord(grid, b) * SoilUtil::WetBrick;
            int3 hi = math::min(lo + SoilUtil::WetBrick, grid.size);
            bool changed = false;
            for (int z = lo.z; z < hi.z; z++)
            for (int y = lo.y; y < hi.y; y++)
            for (int x = lo.x; x < hi.x; x++)
            {
                int i = grid.Index(x, y, z);
                if (source[i] == 0) continue;
                byte t = cells[i];
                if (t != CellType::Soil && t != CellType::Loose) continue;
                float level = source[i] * (1.0f / 255.0f);
                if (moisture[i] < level)
                {
                    moisture[i] = level;
                    changed = true;
                }
            }
            if (changed)
            {
                if (chunkResult[b] < 2) chunkResult[b] = 2;
                chunkDirty[grid.ChunkOf(lo)] = 1;
            }
            // Brick bleibt im Feuchte-Schritt, solange er Quellen hat (MoistureWetJob nimmt Ergebnis >= 2 mit)
            else if (chunkResult[b] < 2) chunkResult[b] = 2;
        }
    }

    // ------------------------------------------------------------------ WetBlockJob
    void WetBlockJob::Execute(int chunk)
    {
        if (chunkResult[chunk] < 2) return; // Feuchte dort unverändert
        int3 brickLo = SoilUtil::WetCoord(grid, chunk) * SoilUtil::WetBrick;
        constexpr int per = SoilUtil::WetBrick / SoilWater::ZoneBlock;
        for (int bz = 0; bz < per; bz++)
        for (int by = 0; by < per; by++)
        for (int bx = 0; bx < per; bx++)
        {
            int3 lo = brickLo + int3(bx, by, bz) * SoilWater::ZoneBlock;
            if (lo.x >= grid.size.x || lo.y >= grid.size.y || lo.z >= grid.size.z) continue;
            int3 hi = math::min(lo + SoilWater::ZoneBlock, grid.size);
            byte sat = 0;
            for (int z = lo.z; z < hi.z && sat == 0; z++)
            for (int y = lo.y; y < hi.y && sat == 0; y++)
            for (int x = lo.x; x < hi.x; x++)
            {
                int i = grid.Index(x, y, z);
                byte t = cells[i];
                if ((t == CellType::Soil || t == CellType::Loose) && moisture[i] >= saturated) { sat = 1; break; }
            }
            int zi = SoilWater::ZoneIndex(grid, lo / SoilWater::ZoneBlock);
            if (satBlock[zi] != sat)
            {
                satBlock[zi] = sat;
                satChanged[chunk] = 1;
            }
        }
    }

    // ------------------------------------------------------------------ WetZoneJob
    void WetZoneJob::Execute()
    {
        bool any = false;
        for (int i = 0; i < satChanged.Length(); i++)
            if (satChanged[i] != 0) { any = true; satChanged[i] = 0; }
        if (!any) return;

        int3 n = SoilWater::ZoneBlocks(grid);
        for (int i = 0; i < wetZone.Length(); i++) wetZone[i] = 0;
        // Abstand in Blöcken; +1 Block, weil die gesättigte Zelle irgendwo im Block liegen kann.
        int r = (distance + SoilWater::ZoneBlock - 1) / SoilWater::ZoneBlock;
        int rr = r * r + 1;
        int count = 0;
        for (int z = 0; z < n.z; z++)
        for (int y = 0; y < n.y; y++)
        for (int x = 0; x < n.x; x++)
        {
            if (satBlock[x + n.x * (y + n.y * z)] == 0) continue;
            for (int dz = -r; dz <= r; dz++)
            for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++)
            {
                if (dx * dx + dy * dy + dz * dz > rr) continue;
                int3 b = int3(x + dx, y + dy, z + dz);
                if (b.x < 0 || b.y < 0 || b.z < 0 || b.x >= n.x || b.y >= n.y || b.z >= n.z) continue;
                int bi = b.x + n.x * (b.y + n.y * b.z);
                if (wetZone[bi] == 0) { wetZone[bi] = 1; count++; }
            }
        }
        if (zoneCount.IsCreated()) zoneCount[0] = count;
    }
}
