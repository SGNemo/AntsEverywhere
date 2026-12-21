using System;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>Was in einer Bodenzelle (Voxel) liegt.</summary>
    public static class CellType
    {
        public const byte Air = 0;   // leer (Luft, Gang, Kammer)
        public const byte Soil = 1;  // gewachsener, verdichteter Boden
        public const byte Loose = 2; // lose Körner (abgelegt oder nachgerutscht)
    }

    /// <summary>Größe und Lage des Voxel-Gitters. Gitter-Koordinate (x,y,z), y zeigt nach oben.</summary>
    public struct GridInfo
    {
        public const int ChunkSize = 32;

        public int3 size;
        public float cell;
        public float3 origin;   // Weltposition der Ecke (0,0,0)
        public int3 chunks;     // Anzahl Chunks pro Achse

        public static GridInfo Create(int sx, int sy, int sz, float cell)
        {
            var g = new GridInfo
            {
                size = new int3(sx, sy, sz),
                cell = cell,
                origin = new float3(-sx * cell * 0.5f, 0f, -sz * cell * 0.5f),
            };
            g.chunks = (g.size + ChunkSize - 1) / ChunkSize;
            return g;
        }

        public int CellCount => size.x * size.y * size.z;
        public int ColumnCount => size.x * size.z;
        public int ChunkCount => chunks.x * chunks.y * chunks.z;

        public int Index(int3 p) => p.x + size.x * (p.y + size.y * p.z);
        public int Index(int x, int y, int z) => x + size.x * (y + size.y * z);
        public int Column(int3 p) => p.x + size.x * p.z;

        public int3 Coord(int index)
        {
            int x = index % size.x;
            int t = index / size.x;
            int y = t % size.y;
            int z = t / size.y;
            return new int3(x, y, z);
        }

        public bool InBounds(int3 p) =>
            p.x >= 0 && p.y >= 0 && p.z >= 0 && p.x < size.x && p.y < size.y && p.z < size.z;

        public float3 Center(int3 p) => origin + ((float3)p + 0.5f) * cell;

        public int3 WorldToCell(float3 w) => (int3)math.floor((w - origin) / cell);

        public int ChunkIndex(int3 c) => c.x + chunks.x * (c.y + chunks.y * c.z);
        public int ChunkOf(int3 p) => ChunkIndex(p / ChunkSize);

        /// <summary>Außerhalb des Gitters: Seiten und Boden sind Glas (fest), oben ist offen.</summary>
        public bool IsGlass(int3 p) => !InBounds(p) && p.y < size.y;
    }

    /// <summary>Schnittansicht: blendet von der Kameraseite her eine Schicht des Erdblocks aus.</summary>
    [Serializable]
    public struct CutInfo
    {
        public int side;   // 0 = Kamera vorne (-Z), 1 = links (-X), 2 = hinten (+Z), 3 = rechts (+X), 4 = oben
        public int depth;  // so viele Zellen werden ausgeblendet (0 = aus)
        public int topY;   // für den Schnitt von oben: Höhe der Erdoberfläche (Zelle)

        public bool IsCut(int3 p, int3 size)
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
    }
}
