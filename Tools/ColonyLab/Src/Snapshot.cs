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
    public struct AntInfo
    {
        public int x, y, z;
        public byte state;
        public float age, size;
    }

    public struct BroodInfo
    {
        public int x, y, z;
        public byte stage; // 1 Ei, 2 Larve, 3 Puppe
    }

    public sealed class Snapshot
    {
        public int SX, SY, SZ;
        public float CellMm;
        public byte[] Cells;        // CellType je Zelle, Index x + SX*(y + SY*z)
        public int[] H0;            // ursprüngliche Geländehöhe je Spalte (x + SX*z)
        public int[] HeightMap;     // aktuelle oberste feste Zelle je Spalte
        public float[] DigPher, TrailPher, BuildPher;
        public List<AntInfo> Ants = new();
        public List<BroodInfo> Brood = new();
        /// <summary>Altersgrenzen (s) aus AntSettings, falls vorhanden: Jungtier / Amme / Innendienst, darüber Außendienst.</summary>
        public float CallowAge = 120, NurseAge = 600, ForagerAge = 1800;
        /// <summary>Namen der Ameisen-Zustände aus AntState (Zahl → Name), automatisch auch für neue Zustände.</summary>
        public Dictionary<byte, string> StateNames = new();
        public List<float3> Chambers = new();
        public double Seconds;
        public uint Seed;
        public int3 Entrance;
        public float NestProgress;
        public int ActiveAnts, TotalAnts;
        public Dictionary<string, long> Counters = new();
        public ulong Hash;
        /// <summary>Futterspur je Oberflächen-Spalte (x + SX*z), null = keine.</summary>
        public float[] FoodTrail;
        /// <summary>Kennzahlen aus SimCore (ColonyMetrics): Vorräte, Duft, Brut, Kolonie-Uhr. Leer bei --engine cs.</summary>
        public List<(string k, double v)> Extra = new();

        public int Index(int x, int y, int z) => x + SX * (y + SY * z);
        public bool In(int x, int y, int z) => (uint)x < (uint)SX && (uint)y < (uint)SY && (uint)z < (uint)SZ;
        public byte Cell(int x, int y, int z) => Cells[Index(x, y, z)];
        /// <summary>Gegrabener Raum: Luft unterhalb der ursprünglichen Oberfläche (oberste 2 mm zählen nicht, wie NestVolumeJob).</summary>
        public bool Nest(int x, int y, int z) => Cells[Index(x, y, z)] == CellType.Air && y < H0[x + SX * z] - 2;

        public static Snapshot From(SimWorld w)
        {
            var soil = w.Soil;
            var ants = w.Ants;
            var g = soil.Grid;
            var snap = new Snapshot
            {
                SX = g.size.x, SY = g.size.y, SZ = g.size.z, CellMm = g.cell * 10f,
                Cells = soil.Cells.ToArray(), H0 = soil.InitialHeight.ToArray(), HeightMap = soil.HeightMap.ToArray(),
                DigPher = ants.DigPher.ToArray(), TrailPher = ants.TrailPher.ToArray(), BuildPher = ants.BuildPher.ToArray(),
                Seconds = w.SimulatedSeconds, Seed = w.Seed, Entrance = ants.NestEntrance,
                NestProgress = ants.NestProgress, ActiveAnts = ants.ActiveAnts, TotalAnts = ants.Ants.Length,
                Hash = StateHash(w),
            };
            for (int i = 0; i < ants.Ants.Length; i++)
            {
                var a = ants.Ants[i];
                if (a.state == AntState.Unborn) continue;
                snap.Ants.Add(new AntInfo { x = a.cell.x, y = a.cell.y, z = a.cell.z, state = a.state, age = a.age, size = a.size <= 0 ? 1f : a.size });
            }
            if (ants.BroodItems.IsCreated)
                for (int i = 0; i < ants.BroodItems.Length; i++)
                {
                    var b = ants.BroodItems[i];
                    if (b.stage == AntSim.Brood.None) continue;
                    snap.Brood.Add(new BroodInfo { x = b.cell.x, y = b.cell.y, z = b.cell.z, stage = b.stage });
                }
            foreach (var f in typeof(AntState).GetFields())
                if (f.FieldType == typeof(byte)) snap.StateNames[(byte)f.GetValue(null)] = f.Name;
            float Setting(string name, float def)
            {
                var f = typeof(AntSettings).GetField(name);
                return f != null && f.FieldType == typeof(float) ? (float)f.GetValue(ants.Settings) : def;
            }
            snap.CallowAge = Setting("callowAge", 120f);
            snap.NurseAge = Setting("nurseAge", 600f);
            snap.ForagerAge = Setting("foragerAge", 1800f);
            int nch = math.min(ants.Stats[AntStat.Chambers], ants.Chambers.Length);
            for (int i = 0; i < nch; i++) snap.Chambers.Add(ants.Chambers[i].xyz);
            // alle AntStat-Zähler übernehmen (neue Zähler erscheinen automatisch), Name in Kleinbuchstaben
            foreach (var f in typeof(AntStat).GetFields())
            {
                if (f.Name == "Count" || f.FieldType != typeof(int)) continue;
                int idx = (int)f.GetValue(null);
                if (idx >= 0 && idx < ants.Stats.Length) snap.Counters[f.Name.ToLowerInvariant()] = ants.Stats[idx];
            }
            string[] taskNames = { "ruhe", "koenigin", "brut", "fuettern", "brut_tragen", "schluepfen", "futter_weiter", "putzen",
                                   "graben", "schutt", "bauen", "wache", "spaeher", "sammler", "laeuse", "wasser", "schlafend" };
            if (ants.TaskCount.IsCreated)
                for (int t = 0; t < taskNames.Length && t < ants.TaskCount.Length; t++) snap.Counters["t_" + taskNames[t]] = ants.TaskCount[t];
            snap.Counters["collapses"] = soil.Stats[SoilStat.Collapses];
            snap.Counters["falls"] = soil.Stats[SoilStat.Falls];
            if (ants.FoodTrail.IsCreated) snap.FoodTrail = (float[])ants.FoodTrail.Raw.Clone();
            return snap;
        }

        /// <summary>Prüfsumme über Boden + Ameisen: gleicher Seed + gleiche Werte ⇒ gleiche Summe.</summary>
        public static ulong StateHash(SimWorld w)
        {
            ulong h = 1469598103934665603UL;
            var c = w.Soil.Cells.Raw;
            for (int i = 0; i < c.Length; i++) { h ^= c[i]; h *= 1099511628211UL; }
            var g = w.Soil.Grid;
            for (int i = 0; i < w.Ants.Ants.Length; i++)
            {
                var a = w.Ants.Ants[i];
                h ^= (ulong)(uint)g.Index(a.cell); h *= 1099511628211UL;
                h ^= a.state; h *= 1099511628211UL;
            }
            return h;
        }
    }
}
