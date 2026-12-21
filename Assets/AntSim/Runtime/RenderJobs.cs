using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;
using UnityEngine;

namespace AntSim
{
    /// <summary>Berechnet für jede sichtbare Ameise ihre Lage (Matrix) fürs GPU-Instancing.</summary>
    [BurstCompile]
    public struct AntMatrixJob : IJob
    {
        public GridInfo grid;
        public CutInfo cut;
        public float antScale;

        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<Brood> brood;
        [ReadOnly] public NativeArray<byte> cells;

        public NativeArray<Matrix4x4> antMatrices;
        public NativeArray<Matrix4x4> grainMatrices;
        public NativeArray<Matrix4x4> broodMatrices;
        public NativeArray<int> counts; // [0] Ameisen, [1] Körner, [2] Brut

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
                if (a.state == AntState.Unborn) continue;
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

                float size = a.size > 0f ? a.size : 1f; // Königin ist größer
                if (na < antMatrices.Length)
                    antMatrices[na++] = float4x4.TRS(feet, rot, new float3(antScale * size));

                if (a.state == AntState.Carry && ng < grainMatrices.Length)
                {
                    // Krümel aus vielen Sandkörnern zwischen den Mandibeln. Große Ameisen tragen mehr:
                    // Volumen ∝ Körpergröße³ (Kantenlänge ∝ Größe), echter Krümel ≈ 0,77 mm.
                    // Jede Ameise hält ihren Krümel etwas anders gedreht.
                    float3 gp = feet + math.mul(rot, new float3(0f, 0.08f, 0.27f)) * (antScale * size);
                    uint h = math.hash(new int2(i, 0x5A17));
                    float3 euler = new float3(h & 1023u, (h >> 10) & 1023u, (h >> 20) & 1023u) * (2f * math.PI / 1024f);
                    quaternion crumbRot = math.mul(rot, quaternion.EulerXYZ(euler));
                    grainMatrices[ng++] = float4x4.TRS(gp, crumbRot, new float3(grid.cell * 0.9f * size));
                }
            }
            // Brut: Eier klein, Larven mittel, Puppen (Kokons) groß und länglich, alle hell
            int nb = 0;
            for (int b = 0; b < brood.Length && nb < broodMatrices.Length; b++)
            {
                Brood br = brood[b];
                if (br.stage == Brood.None) continue;
                if (cut.IsCut(br.cell, grid.size)) continue;
                float s = br.stage == Brood.Egg ? 0.35f : br.stage == Brood.Larva ? 0.7f : 1f;
                float3 scale = grid.cell * new float3(s, s * 0.8f, s * (br.stage == Brood.Pupa ? 2.2f : 1.3f));
                float3 pos = grid.Center(br.cell) - new float3(0f, grid.cell * 0.5f - scale.y * 0.5f, 0f);
                broodMatrices[nb++] = float4x4.TRS(pos, quaternion.RotateY(b * 2.39996f), scale);
            }
            counts[0] = na;
            counts[1] = ng;
            counts[2] = nb;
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
        public NativeArray<Matrix4x4> trailMatrices;
        public NativeArray<Matrix4x4> digMatrices;
        public NativeArray<int> counts; // [0] Spur, [1] Grab-Duft, [2] Futterspur
        /// <summary>Futterspur je Spalte (auf der Oberfläche), grün gezeichnet.</summary>
        [ReadOnly] public NativeArray<float> foodTrail;
        [ReadOnly] public NativeArray<int> heightMap;
        public NativeArray<Matrix4x4> foodMatrices;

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
            int nf = 0;
            for (int col = 0; col < foodTrail.Length && nf < foodMatrices.Length; col++)
            {
                float f = foodTrail[col];
                if (f < 0.05f) continue;
                int3 p = new int3(col % grid.size.x, math.clamp(heightMap[col], 0, grid.size.y - 1), col / grid.size.x);
                float s = grid.cell * math.clamp(0.25f + 0.2f * f, 0.25f, 0.8f);
                foodMatrices[nf++] = float4x4.TRS(grid.Center(p), quaternion.identity, new float3(s));
            }
            counts[2] = nf;
        }
    }
}
