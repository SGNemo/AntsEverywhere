using System.Collections.Generic;
using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;
using UnityEngine;

namespace AntSim
{
    /// <summary>
    /// Wählt aus, welche Ameisen mit Beinen und Fühlern gezeichnet werden: die nächsten an der Kamera, höchstens
    /// maxDetailed, und nur innerhalb von detailDistance. Alle anderen bekommen das einfache Ameisen-Mesh
    /// (bewegt sich trotzdem mit dem weichen Körper).
    /// </summary>
    [BurstCompile]
    public struct RigDetailJob : IJob
    {
        public float3 camera;
        public float maxDistance;
        public int maxDetailed;
        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<AntBody> bodies;
        public NativeArray<byte> detail;

        public void Execute()
        {
            // Entfernungsschwelle so senken, dass höchstens maxDetailed Ameisen drin sind (Zählen in 16 Ringen)
            var ring = new NativeArray<int>(16, Allocator.Temp);
            float d2max = maxDistance * maxDistance;
            for (int i = 0; i < ants.Length; i++)
            {
                if (ants[i].state == AntState.Unborn || bodies[i].init == 0) continue;
                float d2 = math.distancesq(bodies[i].thorax, camera);
                if (d2 > d2max) continue;
                ring[math.min(15, (int)(math.sqrt(d2 / d2max) * 16f))]++;
            }
            int limitRing = 16, sum = 0;
            for (int r = 0; r < 16; r++)
            {
                sum += ring[r];
                if (sum > maxDetailed) { limitRing = r; break; }
            }
            float limit = maxDistance * limitRing / 16f;
            float l2 = limit * limit;
            for (int i = 0; i < ants.Length; i++)
            {
                bool on = ants[i].state != AntState.Unborn && bodies[i].init != 0 && math.distancesq(bodies[i].thorax, camera) <= l2;
                detail[i] = (byte)(on ? 1 : 0);
            }
            ring.Dispose();
        }
    }

    /// <summary>
    /// Matrizen fürs Instancing aus Körper und Gelenkpunkten: nahe Ameisen aus Einzelteilen (Kopf, Brust, Stielchen,
    /// Hinterleib als Ovale, Beine/Fühler/Mandibeln als Stäbe), ferne als ein Mesh. Dazu der getragene Krümel.
    /// </summary>
    [BurstCompile]
    public struct RigMatrixJob : IJob
    {
        public GridInfo grid;
        public CutInfo cut;
        public float time;
        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<AntBody> bodies;
        [ReadOnly] public NativeArray<AntGait> gait;
        [ReadOnly] public NativeArray<float3> joints;
        [ReadOnly] public NativeArray<byte> detail;
        public NativeArray<Matrix4x4> simple;   // einfaches Ameisen-Mesh
        public NativeArray<Matrix4x4> parts;    // Ovale (Blob-Mesh)
        public NativeArray<Matrix4x4> rods;     // Stäbe (Rod-Mesh)
        public NativeArray<Matrix4x4> grains;   // Krümel
        public NativeArray<int> counts;         // [0] simple, [1] parts, [2] rods, [3] grains, [4..6] wie 0..2 für Jungtiere
        public float callowAge;                 // so jung = noch hell (frisch geschlüpft)
        public NativeArray<Matrix4x4> simpleC, partsC, rodsC; // Jungtiere (heller gezeichnet)

        public void Execute()
        {
            int ng = 0;
            int ns0 = 0, np0 = 0, nr0 = 0, ns1 = 0, np1 = 0, nr1 = 0;
            for (int i = 0; i < ants.Length; i++)
            {
                Ant a = ants[i];
                AntBody b = bodies[i];
                if (a.state == AntState.Unborn || b.init == 0) continue;
                int3 c = grid.WorldToCell(b.thorax);
                if (cut.IsCut(c, grid.size)) continue;
                float s = b.scale > 0f ? b.scale : 1f;
                bool callow = a.state != AntState.Queen && a.age < callowAge;
                var simpleA = callow ? simpleC : simple;
                var partsA = callow ? partsC : parts;
                var rodsA = callow ? rodsC : rods;
                int ns = callow ? ns1 : ns0, np = callow ? np1 : np0, nr = callow ? nr1 : nr0;

                float3 up = b.up;
                float3 axis = math.normalizesafe(b.head - b.gaster, new float3(0, 0, 1));
                float3 fwdT = math.normalizesafe(b.head - b.thorax, axis);
                float3 fwdG = math.normalizesafe(b.thorax - b.gaster, axis);
                // Hinterleib: in Ruhe etwas abgesenkt, beim Laufen waagrecht
                quaternion rotHead = quaternion.LookRotationSafe(fwdT, up);
                quaternion rotThorax = quaternion.LookRotationSafe(fwdG, up); // Brust dreht nicht mit dem Kopf
                quaternion rotGaster = quaternion.LookRotationSafe(fwdG, up);

                if (detail[i] != 0 && np + 4 <= partsA.Length && nr + 18 <= rodsA.Length)
                {
                    // voller Kropf dehnt den Hinterleib (helle Häute zwischen den Platten werden sichtbar)
                    float sw = 1f + 0.3f * b.fill, sl = 1f + 0.12f * b.fill;
                    partsA[np++] = float4x4.TRS(b.gaster - fwdG * 0.19f * s * (sl - 1f) * 0.5f, rotGaster, new float3(0.12f * sw, 0.105f * sw, 0.19f * sl) * s);
                    partsA[np++] = float4x4.TRS(math.lerp(b.thorax, b.gaster, 0.42f) + up * 0.008f * s, rotGaster, new float3(0.03f, 0.05f, 0.03f) * s);
                    partsA[np++] = float4x4.TRS(b.thorax + up * 0.006f * s, rotThorax, new float3(0.06f, 0.065f, 0.15f) * s);
                    partsA[np++] = float4x4.TRS(b.head, rotHead, new float3(0.09f, 0.075f, 0.095f) * s);

                    int jb = i * RigLayout.JointsPerAnt;
                    for (int k = 0; k < RigLayout.Legs; k++)
                    {
                        float3 hip = joints[jb + k * 3], knee = joints[jb + k * 3 + 1], foot = joints[jb + k * 3 + 2];
                        rodsA[nr++] = Rod(hip, knee, 0.016f * s, up);
                        rodsA[nr++] = Rod(knee, foot, 0.011f * s, up);
                    }
                    for (int sd = 0; sd < 2; sd++)
                    {
                        int ab = jb + RigLayout.Legs * 3 + sd * 3;
                        rodsA[nr++] = Rod(joints[ab], joints[ab + 1], 0.010f * s, up);
                        rodsA[nr++] = Rod(joints[ab + 1], joints[ab + 2], 0.011f * s, up); // Geißel zur Spitze leicht keulig
                    }
                    // Mandibeln: zwei kurze Zangen vorne am Kopf, öffnen sich leicht beim Tasten/Begegnen
                    float3 side = math.normalizesafe(math.cross(up, fwdT), new float3(1, 0, 0));
                    float open = gait[i].mode == GaitMode.Meet || b.meetT > 0f ? 0.6f : (a.state == AntState.Carry || a.state == AntState.BroodCarry) ? 0.45f : 0.25f; // beim Tragen um die Last gespreizt
                    // Füttern: Geberin öffnet weit, Bettlerin halb; Trinken und Larvenfüttern offen
                    if (b.act == FoodRole.Donor) open = 0.85f;
                    else if (b.act == FoodRole.Receiver || b.act == FoodRole.Drink || b.act == FoodRole.FeedLarva) open = 0.55f;
                    for (int sd = -1; sd <= 1; sd += 2)
                    {
                        float3 root = b.head + fwdT * 0.04f * s + side * sd * 0.022f * s - up * 0.012f * s;
                        float3 dir = math.normalizesafe(fwdT - side * sd * open, fwdT);
                        rodsA[nr++] = Rod(root, root + dir * 0.04f * s, 0.012f * s, up);
                    }
                }
                else if (ns < simpleA.Length)
                {
                    // Einfaches Mesh: Ursprung zwischen Brust und Hinterleib, Füße auf y = 0
                    float3 origin = b.thorax - fwdG * 0.04f * s - up * AntShape.Ride * s;
                    simpleA[ns++] = float4x4.TRS(origin, quaternion.LookRotationSafe(axis, up), new float3(s));
                }

                if (callow) { ns1 = ns; np1 = np; nr1 = nr; } else { ns0 = ns; np0 = np; nr0 = nr; }

                if ((a.state == AntState.Carry) && ng < grains.Length)
                {
                    // Krümel zwischen den Mandibeln (Größe wie im Sandphysik-Teil: Zelle × 0,9 × Körpergröße)
                    float3 gp = b.head + fwdT * 0.075f * s - up * 0.005f * s;
                    uint h = math.hash(new int2(i, 0x5A17));
                    float3 euler = new float3(h & 1023u, (h >> 10) & 1023u, (h >> 20) & 1023u) * (2f * math.PI / 1024f);
                    grains[ng++] = float4x4.TRS(gp, math.mul(rotHead, quaternion.EulerXYZ(euler)), new float3(grid.cell * 0.9f * s));
                }
            }
            counts[0] = ns0; counts[1] = np0; counts[2] = nr0; counts[3] = ng;
            counts[4] = ns1; counts[5] = np1; counts[6] = nr1;
        }

        /// <summary>Stab von a nach b (Rod-Mesh: Länge 1 entlang +Z ab 0, Dicke 1).</summary>
        static Matrix4x4 Rod(float3 a, float3 b, float thick, float3 up)
        {
            float3 d = b - a;
            float len = math.length(d);
            float3 dir = len > 1e-6f ? d / len : new float3(0, 0, 1);
            float3 u = math.abs(math.dot(dir, up)) > 0.95f ? math.cross(dir, new float3(1, 0, 0)) : up;
            return float4x4.TRS(a, quaternion.LookRotationSafe(dir, u), new float3(thick, thick, math.max(len, 1e-4f)));
        }
    }

    /// <summary>Meshes für die Einzelteile.</summary>
    public static class RigMeshes
    {
        /// <summary>Stab: sechseckiges Prisma mit Radius 0,5, von z = 0 bis z = 1, mit abgerundeten Enden (kurze Spitzen).</summary>
        public static Mesh Rod()
        {
            const int Sides = 6;
            var v = new List<Vector3>();
            var n = new List<Vector3>();
            var t = new List<int>();
            for (int ring = 0; ring < 2; ring++)
            for (int k = 0; k <= Sides; k++)
            {
                float a = k * Mathf.PI * 2f / Sides;
                var dir = new Vector3(Mathf.Cos(a), Mathf.Sin(a), 0f);
                v.Add(dir * 0.5f + new Vector3(0, 0, ring));
                n.Add(dir);
            }
            for (int k = 0; k < Sides; k++)
            {
                int a0 = k, a1 = k + 1, b0 = k + Sides + 1, b1 = k + Sides + 2;
                t.Add(a0); t.Add(b0); t.Add(a1);
                t.Add(a1); t.Add(b0); t.Add(b1);
            }
            // Enden: kleine Kegel, damit Gelenke rund wirken
            for (int end = 0; end < 2; end++)
            {
                int tip = v.Count;
                v.Add(new Vector3(0, 0, end == 0 ? -0.05f : 1.05f));
                n.Add(new Vector3(0, 0, end == 0 ? -1 : 1));
                int ringStart = v.Count;
                for (int k = 0; k <= Sides; k++)
                {
                    float a = k * Mathf.PI * 2f / Sides;
                    var dir = new Vector3(Mathf.Cos(a), Mathf.Sin(a), 0f);
                    v.Add(dir * 0.5f + new Vector3(0, 0, end));
                    n.Add((dir + new Vector3(0, 0, end == 0 ? -1 : 1)).normalized);
                }
                for (int k = 0; k < Sides; k++)
                {
                    if (end == 0) { t.Add(tip); t.Add(ringStart + k + 1); t.Add(ringStart + k); }
                    else { t.Add(tip); t.Add(ringStart + k); t.Add(ringStart + k + 1); }
                }
            }
            // beidseitig: jede Fläche auch andersherum, damit die Drehrichtung egal ist
            int tc = t.Count;
            for (int k = 0; k < tc; k += 3) { t.Add(t[k]); t.Add(t[k + 2]); t.Add(t[k + 1]); }
            var mesh = new Mesh { name = "AntSim Rod" };
            mesh.SetVertices(v);
            mesh.SetNormals(n);
            mesh.SetTriangles(t, 0);
            mesh.RecalculateBounds();
            return mesh;
        }
    }
}
