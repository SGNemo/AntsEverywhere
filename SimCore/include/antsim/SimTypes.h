// Portiert aus Assets/AntSim/Runtime/SimTypes.cs (bitgleich, siehe SimCore/PORTING.md).
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    /// Was in einer Bodenzelle (Voxel) liegt.
    struct CellType
    {
        static constexpr byte Air = 0;   // leer (Luft, Gang, Kammer)
        static constexpr byte Soil = 1;  // gewachsener, verdichteter Boden
        static constexpr byte Loose = 2; // lose Körner (abgelegt oder nachgerutscht)
        /// Fester Gegenstand im oder auf dem Boden (Schale, Pflanzenstängel, Stein): nicht grabbar, fällt nicht,
        /// trägt Sand, hält kein Wasser, ist für Ameisen begehbar, gehört aber nicht zum Sand-Mesh.
        static constexpr byte Solid = 3;
    };

    /// Füllstand einer Zelle in Ladungen (Vierteln): Eine Ameise trägt etwa ¼ Zelle (Krümel ≈ 0,24 mm³).
    struct CellFill
    {
        static constexpr byte Full = 4;
    };

    /// So viele Zellen (im Array hintereinander) teilen sich eine Marke „hier liegt Duft“ (AntSystem::PherBlocks).
    static constexpr int PherBlock = 512;

    /// Größe und Lage des Voxel-Gitters. Gitter-Koordinate (x,y,z), y zeigt nach oben.
    struct GridInfo
    {
        static constexpr int ChunkSize = 32;

        int3 size;
        float cell = 0.0f;
        float3 origin;   // Weltposition der Ecke (0,0,0)
        int3 chunks;     // Anzahl Chunks pro Achse

        // Zweites Terrarium (Connect.h): Das Raster geht dann nach rechts (+X) weiter. Die Spalten gapLo..gapHi-1 sind die
        // Lücke zwischen den Gläsern; sie gelten überall als Glas, nur das Innere des Schlauchs ist begehbar.
        static constexpr int NoGap = 0x7FFFFFFF;
        int gapLo = NoGap, gapHi = NoGap;
        int tubeY = 0, tubeZ = 0, tubeR = 0; // Mitte und Innenradius des Schlauchs (Zellen)

        bool Connected() const { return gapLo != NoGap; }
        bool InGap(int x) const { return x >= gapLo && x < gapHi; }
        /// Innenraum des Schlauchs (Zellen in der Lücke)?
        bool InTube(int3 p) const
        {
            if (!InGap(p.x)) return false;
            int dy = p.y - tubeY, dz = p.z - tubeZ;
            return dy * dy + dz * dz <= tubeR * tubeR + tubeR;
        }
        /// Spalte (x, z) im Raster und nicht im Glas zwischen den Terrarien (Schlauch zählt als frei)?
        bool ColumnFree(int x, int z) const
        {
            if (x < 0 || z < 0 || x >= size.x || z >= size.z) return false;
            return !InGap(x) || (z >= tubeZ - tubeR && z <= tubeZ + tubeR);
        }
        /// 0 = erstes Terrarium, 1 = Schlauch, 2 = zweites Terrarium.
        int Zone(float x) const { return x < (float)gapLo ? 0 : x < (float)gapHi ? 1 : 2; }
        /// Seitenwände (x) des Terrariums, in oder an dem x liegt: Zellen WallLo..WallHi-1.
        int WallLo(int x) const { return Connected() && x >= (gapLo + gapHi) / 2 ? gapHi : 0; }
        int WallHi(int x) const { return Connected() && x < (gapLo + gapHi) / 2 ? gapLo : size.x; }
        /// Wohin muss man von `from` aus zuerst, um nach `to` zu kommen? Im selben Terrarium direkt, sonst zum Schlauch.
        float3 Toward(int3 from, float3 to) const
        {
            if (!Connected()) return to;
            int a = Zone((float)from.x), b = Zone(to.x);
            if (a == b) return to;
            bool right = b > a;
            float x = right ? (a == 0 && b >= 1 ? (float)gapLo + 2.0f : (float)gapHi + 2.0f)
                            : (a == 2 ? (float)gapHi - 3.0f : (float)gapLo - 3.0f);
            return float3(x, (float)tubeY, (float)tubeZ);
        }

        static GridInfo Create(int sx, int sy, int sz, float cell)
        {
            GridInfo g;
            g.size = int3(sx, sy, sz);
            g.cell = cell;
            g.origin = float3(-sx * cell * 0.5f, 0.0f, -sz * cell * 0.5f);
            g.chunks = (g.size + ChunkSize - 1) / ChunkSize;
            return g;
        }

        int CellCount() const { return size.x * size.y * size.z; }
        int ColumnCount() const { return size.x * size.z; }
        int ChunkCount() const { return chunks.x * chunks.y * chunks.z; }

        int Index(int3 p) const { return p.x + size.x * (p.y + size.y * p.z); }
        int Index(int x, int y, int z) const { return x + size.x * (y + size.y * z); }
        int Column(int3 p) const { return p.x + size.x * p.z; }

        int3 Coord(int index) const
        {
            int x = index % size.x;
            int t = index / size.x;
            int y = t % size.y;
            int z = t / size.y;
            return int3(x, y, z);
        }

        bool InBounds(int3 p) const
        {
            return p.x >= 0 && p.y >= 0 && p.z >= 0 && p.x < size.x && p.y < size.y && p.z < size.z &&
                   (p.x < gapLo || p.x >= gapHi || InTube(p));
        }

        float3 Center(int3 p) const { return origin + (float3(p) + 0.5f) * cell; }

        int3 WorldToCell(float3 w) const { return int3(math::floor((w - origin) / cell)); }

        int ChunkIndex(int3 c) const { return c.x + chunks.x * (c.y + chunks.y * c.z); }
        int ChunkOf(int3 p) const { return ChunkIndex(p / ChunkSize); }

        /// Außerhalb des Gitters: Seiten und Boden sind Glas (fest), oben ist offen.
        bool IsGlass(int3 p) const { return !InBounds(p) && p.y < size.y; }
    };

    /// Schnittansicht: blendet von der Kameraseite her eine Schicht des Erdblocks aus.
    struct CutInfo
    {
        int side = 0;   // 0 = Kamera vorne (-Z), 1 = links (-X), 2 = hinten (+Z), 3 = rechts (+X), 4 = oben
        int depth = 0;  // so viele Zellen werden ausgeblendet (0 = aus)
        int topY = 0;   // für den Schnitt von oben: Höhe der Erdoberfläche (Zelle)

        bool IsCut(int3 p, int3 size) const
        {
            if (depth <= 0) return false;
            switch (side)
            {
                case 0: return p.z < depth;
                case 1: return p.x < depth;
                case 2: return p.z > size.z - 1 - depth;
                case 3: return p.x > size.x - 1 - depth;
                default: return p.y >= topY - depth; // waagerechter Schnitt: alles oberhalb wird ausgeblendet
            }
        }
    };
}
