// Wasserquellen und Nasszonen im Boden. Beschreibung siehe SoilWater.h.
#include "antsim/SoilWater.h"
#include "antsim/SoilSystem.h"
#include <vector>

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
                // Fester Pegel (wie ein geregelter Wassertank): Überschuss aus Gießen oder von oben fließt ab,
                // sonst stiege das Grundwasser unten im Block über Tage immer weiter.
                if (moisture[i] != level)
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

    // ------------------------------------------------------------------ Eingeschwungener Start
    void SoilSystem::SettleMoisture()
    {
        if (!Settings || !hasSources || Settings->evaporation <= 0.0f) return;
        GridInfo g = Grid;
        const SoilSettings& p = *Settings;
        int nx = g.size.x, H = math::clamp(p.soilHeight, 2, g.size.y);
        // Quellen auf die x-y-Ebene legen (höchster Sollwert über alle z)
        std::vector<float> fix((size_t)nx * H, -1.0f);
        for (int z = 0; z < g.size.z; z++)
        for (int y = 0; y < H; y++)
        for (int x = 0; x < nx; x++)
        {
            byte v = WaterSource[g.Index(x, y, z)];
            if (v == 0) continue;
            float& f = fix[(size_t)y * nx + x];
            f = math::max(f, v / 255.0f);
        }

        // Gleichgewicht der MoistureJob-Gleichung (Ausgleich, Versickern über fieldCapacity, Verdunstung oben),
        // Gauß-Seidel mit Über-Relaxation, grob → fein (8, 4, 2, 1 mm): jede Stufe startet mit der gröberen Lösung.
        std::vector<float> m, coarse;
        int cw = 0;
        for (int h = 8; h >= 1; h /= 2)
        {
            int lw = (nx + h - 1) / h, lh = (H + h - 1) / h;
            std::vector<float> lf((size_t)lw * lh, -1.0f);
            for (int y = 0; y < H; y++)
            for (int x = 0; x < nx; x++)
            {
                float f = fix[(size_t)y * nx + x];
                float& t = lf[(size_t)(y / h) * lw + x / h];
                t = math::max(t, f);
            }
            m.assign((size_t)lw * lh, math::saturate(p.startMoisture));
            if (!coarse.empty())
                for (int y = 0; y < lh; y++)
                for (int x = 0; x < lw; x++) m[(size_t)y * lw + x] = coarse[(size_t)(y / 2) * cw + x / 2];
            for (size_t k = 0; k < m.size(); k++) if (lf[k] >= 0.0f) m[k] = lf[k];
            // Je Zellgröße h: Ausgleich D/h², Versickern G/h, Verdunstung e/h
            const float D = p.diffusion / (float)(h * h), G = p.gravityFlow / (float)h, fc = p.fieldCapacity;
            const float e = p.evaporation / (float)h, w = 1.8f;
            for (int sweep = 0; sweep < 6000; sweep++)
            {
                float maxDelta = 0.0f;
                for (int y = 0; y < lh; y++)
                for (int x = 0; x < lw; x++)
                {
                    size_t k = (size_t)y * lw + x;
                    if (lf[k] >= 0.0f) continue;
                    float mk = m[k], num = 0.0f, den = 0.0f;
                    if (x > 0) { num += D * m[k - 1]; den += D; }
                    if (x < lw - 1) { num += D * m[k + 1]; den += D; }
                    if (y > 0)
                    {
                        num += D * m[k - lw]; den += D;
                        if (mk > fc) { float a = G * (1.0f - m[k - lw]); num += a * fc; den += a; } // nach unten abgeben
                    }
                    if (y < lh - 1)
                    {
                        float mu = m[k + lw];
                        num += D * mu; den += D;
                        if (mu > fc) { float b = G * (mu - fc); num += b; den += b; } // von oben nachsickern
                    }
                    else den += e; // Oberfläche verdunstet
                    float nm = math::saturate(mk + w * (num / den - mk));
                    maxDelta = math::max(maxDelta, math::abs(nm - mk));
                    m[k] = nm;
                }
                if (maxDelta < 1e-6f) break;
            }
            coarse = m; cw = lw;
        }

        // Auf den Block übertragen: die obersten 10 mm nach Tiefe unter der Oberfläche (Hügel und Mulden), darunter nach Höhe
        for (int z = 0; z < g.size.z; z++)
        for (int x = 0; x < nx; x++)
        {
            int h = math::max(2, InitialHeight[g.Column(int3(x, 0, z))]);
            for (int y = 0; y < h; y++)
            {
                int i = g.Index(x, y, z);
                byte t = Cells[i];
                if (t == CellType::Air || t == CellType::Solid) continue;
                int d = h - 1 - y; // Tiefe unter der Oberfläche
                int yy = d < 10 ? H - 1 - d : math::min(y, H - 11);
                float v = m[(size_t)yy * nx + x];
                if (WaterSource[i] != 0) v = math::max(v, WaterSource[i] / 255.0f);
                Moisture[i] = v;
            }
        }
        for (int i = 0; i < chunkWet.Length(); i++) chunkWet[i] = 1;
        MarkAllDirty();
    }
}

