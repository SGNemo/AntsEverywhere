using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Baut die sichtbare Sandoberfläche eines Chunks als glattes Mesh ("Surface Nets"):
    /// statt Würfelflächen entsteht eine zusammenhängende, abgerundete Oberfläche mit weichen Normalen.
    /// 6 Teil-Meshes (Submeshes) für Feuchte-Stufen und lose Körner, jeweils mit eigener Farbe.
    /// </summary>
    [BurstCompile]
    public struct SurfaceNetsJob : IJob
    {
        public const int Submeshes = 6;

        public GridInfo grid;
        public CutInfo cut;
        public int3 chunk;
        public float textureTile; // cm pro Textur-Wiederholung

        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<float> moisture;

        public NativeArray<float3> vertices;
        public NativeArray<float3> normals;
        public NativeArray<float2> uvs;
        public NativeArray<int> indices;
        public NativeArray<int> vertexMap; // Hilfsspeicher, (ChunkSize + 2)^3
        // [0] = Anzahl Vertices, [1..6] = Start je Submesh, [7..12] = Anzahl Indizes je Submesh
        public NativeArray<int> counts;

        int3 pLo, pHi, cubeLo, mapSize;

        public static int MaxVertices => (GridInfo.ChunkSize + 2) * (GridInfo.ChunkSize + 2) * (GridInfo.ChunkSize + 2);
        public static int MaxIndices => 3 * (GridInfo.ChunkSize + 1) * (GridInfo.ChunkSize + 1) * (GridInfo.ChunkSize + 1) * 6;

        bool Solid(int3 p)
        {
            if (!grid.InBounds(p)) return false;
            if (cells[grid.Index(p)] == CellType.Air) return false;
            return !cut.IsCut(p, grid.size);
        }

        int MapIndex(int3 cube)
        {
            int3 l = cube - cubeLo;
            return l.x + mapSize.x * (l.y + mapSize.y * l.z);
        }

        public void Execute()
        {
            const int S = GridInfo.ChunkSize;
            int3 lo = chunk * S;
            pHi = math.min(lo + S, grid.size);
            // Der erste Chunk jeder Achse besitzt auch die Kante zur Glasscheibe (Sample -1).
            pLo = new int3(lo.x == 0 ? -1 : lo.x, lo.y == 0 ? -1 : lo.y, lo.z == 0 ? -1 : lo.z);
            cubeLo = pLo - 1;
            mapSize = pHi - cubeLo; // Würfel cubeLo .. pHi-1

            // ---- Pass 1: Vertex je Würfel mit Vorzeichenwechsel ----
            int vcount = 0;
            for (int z = cubeLo.z; z < pHi.z; z++)
            for (int y = cubeLo.y; y < pHi.y; y++)
            for (int x = cubeLo.x; x < pHi.x; x++)
            {
                int3 q = new int3(x, y, z);
                int mi = MapIndex(q);
                vertexMap[mi] = -1;

                int mask = 0;
                for (int k = 0; k < 8; k++)
                {
                    int3 o = new int3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
                    if (Solid(q + o)) mask |= 1 << k;
                }
                if (mask == 0 || mask == 255) continue;

                // Mittelpunkt der Kanten mit Wechsel mitteln
                float3 sum = float3.zero;
                int n = 0;
                float3 grad = float3.zero;
                for (int k = 0; k < 8; k++)
                {
                    float3 o = new float3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
                    float v = ((mask >> k) & 1) != 0 ? 1f : 0f;
                    grad += v * (o * 2f - 1f);
                }
                for (int e = 0; e < 12; e++)
                {
                    int axis = e >> 2;
                    int a = e & 3;
                    int3 c0 = axis == 0 ? new int3(0, a & 1, a >> 1) : axis == 1 ? new int3(a & 1, 0, a >> 1) : new int3(a & 1, a >> 1, 0);
                    int3 c1 = c0;
                    c1[axis] = 1;
                    int k0 = c0.x | (c0.y << 1) | (c0.z << 2);
                    int k1 = c1.x | (c1.y << 1) | (c1.z << 2);
                    if (((mask >> k0) & 1) == ((mask >> k1) & 1)) continue;
                    sum += ((float3)c0 + (float3)c1) * 0.5f;
                    n++;
                }

                float3 local = sum / n;                       // 0..1 innerhalb des Würfels
                float3 pos = grid.origin + ((float3)q + local + 0.5f) * grid.cell;
                float3 nrm = math.normalizesafe(-grad, new float3(0, 1, 0));

                vertices[vcount] = pos;
                normals[vcount] = nrm;
                float3 an = math.abs(nrm);
                float2 uv = an.y >= an.x && an.y >= an.z ? pos.xz : an.x >= an.z ? pos.zy : pos.xy;
                uvs[vcount] = uv / textureTile;
                vertexMap[mi] = vcount;
                vcount++;
            }

            // ---- Pass 2: Vierecke je Kante zwischen fest und leer zählen ----
            var quadCount = new int4x2();
            for (int z = pLo.z; z < pHi.z; z++)
            for (int y = pLo.y; y < pHi.y; y++)
            for (int x = pLo.x; x < pHi.x; x++)
            {
                int3 p = new int3(x, y, z);
                bool sp = Solid(p);
                for (int axis = 0; axis < 3; axis++)
                {
                    int3 q = p;
                    q[axis] += 1;
                    if (!InQuadRange(p, axis)) continue;
                    bool sq = Solid(q);
                    if (sp == sq) continue;
                    Add(ref quadCount, Bucket(sp ? p : q), 1);
                }
            }

            int start = 0;
            var cursor = new int4x2();
            for (int s = 0; s < Submeshes; s++)
            {
                counts[1 + s] = start;
                counts[7 + s] = Get(quadCount, s) * 6;
                Add(ref cursor, s, start);
                start += Get(quadCount, s) * 6;
            }

            // ---- Pass 3: Indizes schreiben ----
            for (int z = pLo.z; z < pHi.z; z++)
            for (int y = pLo.y; y < pHi.y; y++)
            for (int x = pLo.x; x < pHi.x; x++)
            {
                int3 p = new int3(x, y, z);
                bool sp = Solid(p);
                for (int axis = 0; axis < 3; axis++)
                {
                    int3 q = p;
                    q[axis] += 1;
                    if (!InQuadRange(p, axis)) continue;
                    bool sq = Solid(q);
                    if (sp == sq) continue;

                    int3 u = int3.zero, v = int3.zero;
                    u[(axis + 1) % 3] = 1;
                    v[(axis + 2) % 3] = 1;
                    int i00 = vertexMap[MapIndex(p - u - v)];
                    int i10 = vertexMap[MapIndex(p - v)];
                    int i11 = vertexMap[MapIndex(p)];
                    int i01 = vertexMap[MapIndex(p - u)];

                    int sm = Bucket(sp ? p : q);
                    int idx = Get(cursor, sm);
                    if (sp)
                    {
                        // Außenseite zeigt in +axis
                        indices[idx] = i00; indices[idx + 1] = i10; indices[idx + 2] = i11;
                        indices[idx + 3] = i00; indices[idx + 4] = i11; indices[idx + 5] = i01;
                    }
                    else
                    {
                        indices[idx] = i00; indices[idx + 1] = i11; indices[idx + 2] = i10;
                        indices[idx + 3] = i00; indices[idx + 4] = i01; indices[idx + 5] = i11;
                    }
                    Add(ref cursor, sm, 6);
                }
            }

            counts[0] = vcount;
        }

        /// <summary>Die vier Würfel um die Kante müssen im Bereich dieses Chunks liegen.</summary>
        bool InQuadRange(int3 p, int axis)
        {
            // Würfel p-u-v ... p brauchen p-u >= cubeLo und p-v >= cubeLo (immer erfüllt, da p >= pLo = cubeLo+1).
            // Kanten, die nur aus Luft außerhalb bestehen, gibt es nicht; also immer gültig.
            return true;
        }

        int Bucket(int3 p)
        {
            int i = grid.Index(p);
            return SoilUtil.MoistureBucket(cells[i], moisture[i]);
        }

        static int Get(int4x2 m, int s) => s < 4 ? m.c0[s] : m.c1[s - 4];

        static void Add(ref int4x2 m, int s, int value)
        {
            if (s < 4) m.c0[s] += value;
            else m.c1[s - 4] += value;
        }
    }
}
