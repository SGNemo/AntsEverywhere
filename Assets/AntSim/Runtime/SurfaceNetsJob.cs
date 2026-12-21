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
    /// Damit die 1-mm-Zellen nicht als Treppenstufen sichtbar sind, wird die Lage jedes Punkts aus einer
    /// leicht weichgezeichneten Dichte berechnet (Mittel über die 3×3×3 Nachbarn). Welche Zellen fest
    /// sind, ändert sich dadurch nicht – nur die Oberfläche wird runder, wie eine echte Sandwand.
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
        /// <summary>Je Ecke: x = Feuchte, y = Anteil loser Krümel – weich gemittelt (UV-Kanal 1, für den Sand-Shader).</summary>
        public NativeArray<float2> wetness;
        public NativeArray<int> indices;
        public NativeArray<int> vertexMap; // Hilfsspeicher, (ChunkSize + 2)^3
        public NativeArray<float> density; // Hilfsspeicher, (ChunkSize + 3)^3
        // [0] = Anzahl Vertices, [1..6] = Start je Submesh, [7..12] = Anzahl Indizes je Submesh
        public NativeArray<int> counts;

        int3 pLo, pHi, cubeLo, mapSize;

        public static int MaxDensity => (GridInfo.ChunkSize + 3) * (GridInfo.ChunkSize + 3) * (GridInfo.ChunkSize + 3);
        public static int MaxVertices => (GridInfo.ChunkSize + 2) * (GridInfo.ChunkSize + 2) * (GridInfo.ChunkSize + 2);
        public static int MaxIndices => 3 * (GridInfo.ChunkSize + 1) * (GridInfo.ChunkSize + 1) * (GridInfo.ChunkSize + 1) * 6;

        bool Solid(int3 p)
        {
            if (!grid.InBounds(p)) return false;
            if (cells[grid.Index(p)] == CellType.Air) return false;
            return !cut.IsCut(p, grid.size);
        }

        /// <summary>Fest oder nicht, ohne Schnitt; außerhalb: Glas wie die nächste Zelle, oben Luft.</summary>
        float Raw(int3 p)
        {
            if (p.y >= grid.size.y) return 0f;
            p = math.clamp(p, int3.zero, grid.size - 1);
            return cells[grid.Index(p)] == CellType.Air ? 0f : 1f;
        }

        /// <summary>
        /// Dichte an einem Gitterpunkt: fest = 0,5..1, leer = 0..0,5 (Oberfläche liegt bei 0,5).
        /// Der weiche Anteil kommt aus den Nachbarn (Mitte 1, Seiten 1/2, Kanten 1/4, Ecken 1/8).
        /// </summary>
        float Density(int3 p)
        {
            bool outside = !grid.InBounds(p) && p.y < grid.size.y;
            if (outside || (grid.InBounds(p) && cut.IsCut(p, grid.size))) return 0f; // Glas und Schnitt bleiben eben
            float sum = 0f;
            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int k = math.abs(dx) + math.abs(dy) + math.abs(dz);
                float w = k == 0 ? 1f : k == 1 ? 0.5f : k == 2 ? 0.25f : 0.125f;
                sum += w * Raw(p + new int3(dx, dy, dz));
            }
            float blur = sum / 8f;
            return Solid(p) ? 0.5f + 0.5f * blur : 0.5f * blur;
        }

        int DensityIndex(int3 p)
        {
            int3 l = p - cubeLo;
            int3 ds = mapSize + 1;
            return l.x + ds.x * (l.y + ds.y * l.z);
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

            // ---- Pass 0: weiche Dichte an allen Eckpunkten ----
            for (int z = cubeLo.z; z <= pHi.z; z++)
            for (int y = cubeLo.y; y <= pHi.y; y++)
            for (int x = cubeLo.x; x <= pHi.x; x++)
            {
                int3 q = new int3(x, y, z);
                density[DensityIndex(q)] = Density(q);
            }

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
                var f = new float4x2();
                for (int k = 0; k < 8; k++)
                {
                    int3 o = new int3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
                    float d = density[DensityIndex(q + o)];
                    if (k < 4) f.c0[k] = d; else f.c1[k - 4] = d;
                    if (d > 0.5f) mask |= 1 << k;
                }
                if (mask == 0 || mask == 255) continue;

                // Schnittpunkte der Dichte 0,5 auf den Kanten mit Wechsel mitteln
                float3 sum = float3.zero;
                int n = 0;
                float3 grad = float3.zero;
                for (int k = 0; k < 8; k++)
                {
                    float3 o = new float3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
                    grad += F(f, k) * (o * 2f - 1f);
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
                    float f0 = F(f, k0), f1 = F(f, k1);
                    float tEdge = math.clamp((0.5f - f0) / (f1 - f0), 0.02f, 0.98f);
                    sum += math.lerp((float3)c0, (float3)c1, tEdge);
                    n++;
                }

                float3 local = sum / n;                       // 0..1 innerhalb des Würfels

                // An Glas und Schnittfläche liegt der Sand platt an: Punkte genau in die Ebene legen und die
                // Normale nur aus fest/leer bestimmen. Sonst zeichnen sich die weichgerechneten Nachbarn als
                // Buckel auf der Scheibe ab, und Gang-Ränder an der Scheibe werden zu schrägen Streifen.
                int wallAxes = WallAxes(q);
                if (wallAxes != 0)
                {
                    grad = float3.zero;
                    for (int k = 0; k < 8; k++)
                    {
                        float3 o = new float3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
                        grad += ((mask >> k) & 1) * (o * 2f - 1f);
                    }
                    for (int a = 0; a < 3; a++)
                        if ((wallAxes & (1 << a)) != 0) local[a] = 0.5f;
                }
                float3 pos = grid.origin + ((float3)q + local + 0.5f) * grid.cell;
                float3 nrm = math.normalizesafe(-grad, new float3(0, 1, 0));

                vertices[vcount] = pos;
                normals[vcount] = nrm;
                float3 an = math.abs(nrm);
                float2 uv = an.y >= an.x && an.y >= an.z ? pos.xz : an.x >= an.z ? pos.zy : pos.xy;
                uvs[vcount] = uv / textureTile;
                wetness[vcount] = Wetness(q);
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
                    if (!sp)
                    {
                        // Außenseite zeigt in -axis: Reihenfolge umdrehen
                        int tmp = i10; i10 = i01; i01 = tmp;
                    }
                    // Das Viereck entlang der Diagonale teilen, bei der beide Dreiecke nach außen zeigen
                    // (durch die weiche Oberfläche ist das Viereck oft leicht geknickt).
                    float3 outward = float3.zero;
                    outward[axis] = sp ? 1f : -1f;
                    float3 v00 = vertices[i00], v10 = vertices[i10], v11 = vertices[i11], v01 = vertices[i01];
                    float splitA = math.min(math.dot(math.cross(v10 - v00, v11 - v00), outward),
                                            math.dot(math.cross(v11 - v00, v01 - v00), outward));
                    float splitB = math.min(math.dot(math.cross(v10 - v00, v01 - v00), outward),
                                            math.dot(math.cross(v11 - v10, v01 - v10), outward));
                    if (splitA >= splitB)
                    {
                        indices[idx] = i00; indices[idx + 1] = i10; indices[idx + 2] = i11;
                        indices[idx + 3] = i00; indices[idx + 4] = i11; indices[idx + 5] = i01;
                    }
                    else
                    {
                        indices[idx] = i00; indices[idx + 1] = i10; indices[idx + 2] = i01;
                        indices[idx + 3] = i10; indices[idx + 4] = i11; indices[idx + 5] = i01;
                    }
                    Add(ref cursor, sm, 6);
                }
            }

            counts[0] = vcount;
        }

        /// <summary>Glas oder ausgeblendet (Schnitt): hier ist kein sichtbarer Sand.</summary>
        bool Wall(int3 p) => grid.IsGlass(p) || (grid.InBounds(p) && cut.IsCut(p, grid.size));

        /// <summary>
        /// Achsen (Bit 0 = x, 1 = y, 2 = z), entlang derer der Würfel q genau an einer Wand liegt:
        /// die eine Würfelseite ganz Glas/Schnitt, die andere ganz frei.
        /// </summary>
        int WallAxes(int3 q)
        {
            int wm = 0;
            for (int k = 0; k < 8; k++)
                if (Wall(q + new int3(k & 1, (k >> 1) & 1, (k >> 2) & 1))) wm |= 1 << k;
            if (wm == 0) return 0;
            int result = 0;
            // Ecken mit o[a] = 0 bzw. 1: x 0x55/0xAA, y 0x33/0xCC, z 0x0F/0xF0
            if (IsSide(wm, 0x55, 0xAA)) result |= 1;
            if (IsSide(wm, 0x33, 0xCC)) result |= 2;
            if (IsSide(wm, 0x0F, 0xF0)) result |= 4;
            return result;
        }

        /// <summary>Eine Seite ganz Wand, die andere ganz frei (an Terrarium-Ecken mehrere Achsen zugleich).</summary>
        static bool IsSide(int wm, int lo, int hi) => ((wm & lo) == lo && (wm & hi) != hi) || ((wm & hi) == hi && (wm & lo) != lo);

        /// <summary>Die vier Würfel um die Kante müssen im Bereich dieses Chunks liegen.</summary>
        bool InQuadRange(int3 p, int axis)
        {
            // Würfel p-u-v ... p brauchen p-u >= cubeLo und p-v >= cubeLo (immer erfüllt, da p >= pLo = cubeLo+1).
            // Kanten, die nur aus Luft außerhalb bestehen, gibt es nicht; also immer gültig.
            return true;
        }

        /// <summary>
        /// Feuchte und Anteil loser Krümel um den Würfel q (Ecken q..q+1), weich gemittelt über 4×4×4 Zellen
        /// (innere 2×2×2 doppelt): so gehen nasse und trockene Stellen fließend ineinander über statt in Stufen.
        /// </summary>
        float2 Wetness(int3 q)
        {
            float wSum = 0f, mSum = 0f, lSum = 0f;
            for (int dz = -1; dz <= 2; dz++)
            for (int dy = -1; dy <= 2; dy++)
            for (int dx = -1; dx <= 2; dx++)
            {
                int3 c = q + new int3(dx, dy, dz);
                if (!grid.InBounds(c)) continue;
                int i = grid.Index(c);
                byte t = cells[i];
                if (t == CellType.Air) continue;
                bool inner = dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1 && dz >= 0 && dz <= 1;
                float w = inner ? 2f : 1f;
                wSum += w;
                mSum += w * moisture[i];
                if (t == CellType.Loose) lSum += w;
            }
            return wSum > 0f ? new float2(mSum / wSum, lSum / wSum) : new float2(0.45f, 0f);
        }

        int Bucket(int3 p)
        {
            int i = grid.Index(p);
            return SoilUtil.MoistureBucket(cells[i], moisture[i]);
        }

        static float F(float4x2 f, int k) => k < 4 ? f.c0[k] : f.c1[k - 4];

        static int Get(int4x2 m, int s) => s < 4 ? m.c0[s] : m.c1[s - 4];

        static void Add(ref int4x2 m, int s, int value)
        {
            if (s < 4) m.c0[s] += value;
            else m.c1[s - 4] += value;
        }
    }
}
