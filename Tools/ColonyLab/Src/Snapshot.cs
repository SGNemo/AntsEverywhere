using System;
using System.Collections.Generic;
using AntSim;
using Unity.Mathematics;

namespace ColonyLab
{
    /// <summary>
    /// Momentaufnahme der Welt, unabhängig von der Simulationsklasse. Alles, was ColonyLab auswertet oder zeichnet,
    /// liest nur hieraus. Für eine neue Simulationsklasse genügt ein weiterer From(...)-Adapter.
    /// </summary>
    public sealed class Snapshot
    {
        public int SX, SY, SZ;
        public float CellMm;
        public byte[] Cells;        // CellType je Zelle, Index x + SX*(y + SY*z)
        public int[] H0;            // ursprüngliche Geländehöhe je Spalte (x + SX*z)
        public int[] HeightMap;     // aktuelle oberste feste Zelle je Spalte
        public float[] DigPher, TrailPher, BuildPher;
        public List<(int x, int y, int z, byte state)> Ants = new();
        public List<float3> Chambers = new();
        public double Seconds;
        public uint Seed;
        public int3 Entrance;
        public float NestProgress;
        public int ActiveAnts, TotalAnts;
        public Dictionary<string, long> Counters = new();
        public ulong Hash;

        public int Index(int x, int y, int z) => x + SX * (y + SY * z);
        public bool In(int x, int y, int z) => (uint)x < (uint)SX && (uint)y < (uint)SY && (uint)z < (uint)SZ;
        public byte Cell(int x, int y, int z) => Cells[Index(x, y, z)];
        /// <summary>Gegrabener Raum: Luft unterhalb der ursprünglichen Oberfläche (oberste 2 mm zählen nicht, wie NestVolumeJob).</summary>
        public bool Nest(int x, int y, int z) => Cells[Index(x, y, z)] == CellType.Air && y < H0[x + SX * z] - 2;

        public static Snapshot From(HeadlessSim s)
        {
            var g = s.Grid;
            var snap = new Snapshot
            {
                SX = g.size.x, SY = g.size.y, SZ = g.size.z, CellMm = g.cell * 10f,
                Cells = s.cells.ToArray(), H0 = s.initialHeight.ToArray(), HeightMap = s.heightMap.ToArray(),
                DigPher = s.digPher.ToArray(), TrailPher = s.trailPher.ToArray(), BuildPher = s.buildPher.ToArray(),
                Seconds = s.SimulatedSeconds, Seed = s.RandomSeedUsed, Entrance = s.nestEntrance,
                NestProgress = s.NestProgress, ActiveAnts = s.ActiveAnts, TotalAnts = s.ants.Length,
                Hash = s.StateHash(),
            };
            for (int i = 0; i < s.ants.Length; i++)
            {
                var a = s.ants[i];
                if (a.state == AntState.Unborn) continue;
                snap.Ants.Add((a.cell.x, a.cell.y, a.cell.z, a.state));
            }
            int nch = math.min(s.stats[Stat.Chambers], s.chambers.Length);
            for (int i = 0; i < nch; i++) snap.Chambers.Add(s.chambers[i].xyz);
            snap.Counters["dug"] = s.stats[Stat.Dug];
            snap.Counters["dropped"] = s.stats[Stat.Dropped];
            snap.Counters["collapses"] = s.stats[Stat.Collapses];
            snap.Counters["falls"] = s.stats[Stat.Falls];
            snap.Counters["chambers"] = s.stats[Stat.Chambers];
            return snap;
        }
    }
}
