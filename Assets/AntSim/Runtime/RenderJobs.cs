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
        [ReadOnly] public NativeArray<byte> cells;

        public NativeArray<Matrix4x4> antMatrices;
        public NativeArray<Matrix4x4> grainMatrices;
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
        public NativeArray<Matrix4x4> trailMatrices;
        public NativeArray<Matrix4x4> digMatrices;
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
