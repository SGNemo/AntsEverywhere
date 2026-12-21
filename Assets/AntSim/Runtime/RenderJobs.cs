using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Baut das Mesh für einen 16×16×16-Chunk des Erdblocks: nur sichtbare Außenflächen der Körner.
    /// 6 Teil-Meshes (Submeshes) für verschiedene Feuchte-Stufen und lose Körner, jeweils mit eigener Farbe.
    /// </summary>
    [BurstCompile]
    public struct ChunkMeshJob : IJob
    {
        public const int Submeshes = 6;

        public GridInfo grid;
        public CutInfo cut;
        public int3 chunk;
        public int maxFaces;
        public float textureTile; // cm pro Textur-Wiederholung

        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<float> moisture;

        public NativeArray<float3> vertices;
        public NativeArray<float3> normals;
        public NativeArray<float2> uvs;
        public NativeArray<int> indices;
        // [0] = Anzahl Vertices, [1..6] = Start je Submesh, [7..12] = Anzahl Indizes je Submesh
        public NativeArray<int> counts;

        bool Visible(int3 p)
        {
            if (!grid.InBounds(p)) return false;
            if (cells[grid.Index(p)] == CellType.Air) return false;
            return !cut.IsCut(p, grid.size);
        }

        static int3 Dir(int f)
        {
            switch (f)
            {
                case 0: return new int3(1, 0, 0);
                case 1: return new int3(-1, 0, 0);
                case 2: return new int3(0, 1, 0);
                case 3: return new int3(0, -1, 0);
                case 4: return new int3(0, 0, 1);
                default: return new int3(0, 0, -1);
            }
        }

        public void Execute()
        {
            const int S = GridInfo.ChunkSize;
            int3 lo = chunk * S;
            int3 hi = math.min(lo + S, grid.size);

            // Pass 1: Flächen je Submesh zählen.
            var faceCount = new int4x2();
            int total = 0;
            for (int z = lo.z; z < hi.z; z++)
            for (int y = lo.y; y < hi.y; y++)
            for (int x = lo.x; x < hi.x; x++)
            {
                int3 p = new int3(x, y, z);
                if (!Visible(p)) continue;
                int i = grid.Index(p);
                int sm = SoilUtil.MoistureBucket(cells[i], moisture[i]);
                for (int f = 0; f < 6; f++)
                {
                    if (Visible(p + Dir(f))) continue;
                    if (total >= maxFaces) break;
                    Add(ref faceCount, sm, 1);
                    total++;
                }
            }

            int start = 0;
            var cursor = new int4x2();
            for (int s = 0; s < Submeshes; s++)
            {
                counts[1 + s] = start;
                counts[7 + s] = Get(faceCount, s) * 6;
                Add(ref cursor, s, start);
                start += Get(faceCount, s) * 6;
            }

            // Pass 2: Vertices und Indizes schreiben.
            int v = 0;
            int written = 0;
            float half = grid.cell * 0.5f;
            for (int z = lo.z; z < hi.z; z++)
            for (int y = lo.y; y < hi.y; y++)
            for (int x = lo.x; x < hi.x; x++)
            {
                int3 p = new int3(x, y, z);
                if (!Visible(p)) continue;
                int i = grid.Index(p);
                int sm = SoilUtil.MoistureBucket(cells[i], moisture[i]);
                float3 c = grid.Center(p);

                for (int f = 0; f < 6; f++)
                {
                    int3 d = Dir(f);
                    if (Visible(p + d)) continue;
                    if (written >= maxFaces) break;
                    written++;

                    float3 n = d;
                    float3 b = math.abs(d.y) == 1 ? new float3(0, 0, 1) : new float3(0, 1, 0);
                    float3 a = math.cross(n, b); // so ist cross(b, a) = n → im Uhrzeigersinn von außen (Unity)

                    float3 fc = c + n * half;
                    float3 v0 = fc + (-a - b) * half;
                    float3 v1 = fc + (-a + b) * half;
                    float3 v2 = fc + (a + b) * half;
                    float3 v3 = fc + (a - b) * half;

                    vertices[v] = v0; vertices[v + 1] = v1; vertices[v + 2] = v2; vertices[v + 3] = v3;
                    normals[v] = n; normals[v + 1] = n; normals[v + 2] = n; normals[v + 3] = n;
                    uvs[v] = UV(v0, a, b); uvs[v + 1] = UV(v1, a, b); uvs[v + 2] = UV(v2, a, b); uvs[v + 3] = UV(v3, a, b);

                    int idx = Get(cursor, sm);
                    indices[idx] = v; indices[idx + 1] = v + 1; indices[idx + 2] = v + 2;
                    indices[idx + 3] = v; indices[idx + 4] = v + 2; indices[idx + 5] = v + 3;
                    Add(ref cursor, sm, 6);
                    v += 4;
                }
            }

            counts[0] = v;
        }

        float2 UV(float3 w, float3 a, float3 b) => new float2(math.dot(w, a), math.dot(w, b)) / textureTile;

        static int Get(int4x2 m, int s) => s < 4 ? m.c0[s] : m.c1[s - 4];

        static void Add(ref int4x2 m, int s, int value)
        {
            if (s < 4) m.c0[s] += value;
            else m.c1[s - 4] += value;
        }
    }

    /// <summary>Berechnet für jede sichtbare Ameise ihre Lage (Matrix) fürs GPU-Instancing.</summary>
    [BurstCompile]
    public struct AntMatrixJob : IJob
    {
        public GridInfo grid;
        public CutInfo cut;
        public float antScale;

        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<byte> cells;

        public NativeArray<float4x4> antMatrices;
        public NativeArray<float4x4> grainMatrices;
        public NativeArray<int> counts; // [0] Ameisen, [1] Körner

        bool Solid(int3 q)
        {
            if (!grid.InBounds(q)) return grid.IsGlass(q);
            return cells[grid.Index(q)] != CellType.Air;
        }

        float3 SurfaceUp(int3 c)
        {
            float3 up = float3.zero;
            if (Solid(c + new int3(0, -1, 0))) up += new float3(0, 1, 0);
            if (Solid(c + new int3(0, 1, 0))) up += new float3(0, -1, 0);
            if (Solid(c + new int3(1, 0, 0))) up += new float3(-1, 0, 0);
            if (Solid(c + new int3(-1, 0, 0))) up += new float3(1, 0, 0);
            if (Solid(c + new int3(0, 0, 1))) up += new float3(0, 0, -1);
            if (Solid(c + new int3(0, 0, -1))) up += new float3(0, 0, 1);
            return math.normalizesafe(up, new float3(0, 1, 0));
        }

        public void Execute()
        {
            int na = 0, ng = 0;
            for (int i = 0; i < ants.Length; i++)
            {
                Ant a = ants[i];
                if (cut.IsCut(a.cell, grid.size) || cut.IsCut(a.prev, grid.size)) continue;

                float t = math.saturate(a.progress);
                float3 pos = math.lerp(grid.Center(a.prev), grid.Center(a.cell), t);
                float3 up = math.normalizesafe(math.lerp(SurfaceUp(a.prev), SurfaceUp(a.cell), t), new float3(0, 1, 0));

                float3 fwd = (float3)(a.cell - a.prev);
                if (math.lengthsq(fwd) < 1e-4f) fwd = a.heading;
                fwd -= up * math.dot(fwd, up);
                if (math.lengthsq(fwd) < 1e-4f) fwd = math.cross(up, new float3(1, 0, 0));
                if (math.lengthsq(fwd) < 1e-4f) fwd = math.cross(up, new float3(0, 0, 1));
                fwd = math.normalize(fwd);

                quaternion rot = quaternion.LookRotationSafe(fwd, up);
                float3 feet = pos - up * (grid.cell * 0.5f);

                if (na < antMatrices.Length)
                    antMatrices[na++] = float4x4.TRS(feet, rot, new float3(antScale));

                if (a.state == AntState.Carry && ng < grainMatrices.Length)
                {
                    float3 gp = feet + math.mul(rot, new float3(0f, 0.08f, 0.27f)) * antScale;
                    grainMatrices[ng++] = float4x4.TRS(gp, rot, new float3(grid.cell * 0.6f));
                }
            }
            counts[0] = na;
            counts[1] = ng;
        }
    }

    /// <summary>Sammelt Zellen mit Duftstoff für die Duftspuren-Ansicht (kleine Würfel, Größe = Stärke).</summary>
    [BurstCompile]
    public struct PheromoneViewJob : IJob
    {
        public GridInfo grid;
        public CutInfo cut;
        [ReadOnly] public NativeArray<float> digPher;
        [ReadOnly] public NativeArray<float> trailPher;
        public NativeArray<float4x4> trailMatrices;
        public NativeArray<float4x4> digMatrices;
        public NativeArray<int> counts; // [0] Spur, [1] Grab-Duft

        public void Execute()
        {
            int nt = 0, nd = 0;
            for (int i = 0; i < digPher.Length; i++)
            {
                float t = trailPher[i];
                float d = digPher[i];
                if (t < 0.05f && d < 0.05f) continue;
                int3 p = grid.Coord(i);
                if (cut.IsCut(p, grid.size)) continue;
                float3 c = grid.Center(p);

                if (t >= 0.05f && nt < trailMatrices.Length)
                {
                    float s = grid.cell * math.clamp(0.2f + 0.25f * t, 0.2f, 0.8f);
                    trailMatrices[nt++] = float4x4.TRS(c, quaternion.identity, new float3(s));
                }
                if (d >= 0.05f && nd < digMatrices.Length)
                {
                    float s = grid.cell * math.clamp(0.25f + 0.3f * d, 0.25f, 0.9f);
                    digMatrices[nd++] = float4x4.TRS(c, quaternion.identity, new float3(s));
                }
            }
            counts[0] = nt;
            counts[1] = nd;
        }
    }
}
