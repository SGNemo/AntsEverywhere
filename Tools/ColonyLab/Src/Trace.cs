using System;
using System.Collections.Generic;
using System.Globalization;
using System.Reflection;
using System.Runtime.InteropServices;
using AntSim;
using Unity.Collections;

namespace ColonyLab
{
    /// <summary>
    /// "colonylab trace": Prüfsumme JEDES Zustands-Arrays (Boden, Ameisen, Bewegung, Futter) alle K Ticks.
    /// Dient dem Vergleich mit dem C++-Kern (SimCore, antsim trace): gleiche Ausgabe Zeile für Zeile = gleiche Simulation.
    /// Aufruf: colonylab trace --seed 1 --ticks 2000 --every 100 [--small] [--set name=wert]
    /// </summary>
    static class Trace
    {
        static readonly CultureInfo C = CultureInfo.InvariantCulture;

        public static int Run(string[] args)
        {
            int ticks = 1000, every = 100;
            var rest = new List<string>();
            for (int i = 0; i < args.Length; i++)
            {
                if (args[i] == "--ticks") ticks = int.Parse(args[++i], C);
                else if (args[i] == "--every") every = int.Parse(args[++i], C);
                else rest.Add(args[i]);
            }
            var o = Program.Parse(rest.ToArray());
            var (soil, ants, motion) = Program.MakeSettings(o);
            using var w = new SimWorld();
            w.Init(soil, ants, o.Seeds[0], motion);
            Print(w);
            for (int t = 0; t < ticks; t += every)
            {
                w.Step(Math.Min(every, ticks - t));
                Print(w);
            }
            return 0;
        }

        static void Print(SimWorld w)
        {
            foreach (var (name, h) in Hashes(w))
                Console.WriteLine($"{w.Tick} {name} {h:X16}");
        }

        /// <summary>Alle öffentlichen NativeArray-Felder der Teilsysteme, in Deklarations-Reihenfolge.</summary>
        public static IEnumerable<(string, ulong)> Hashes(SimWorld w)
        {
            var parts = new (string, object)[] { ("Soil", w.Soil), ("Ants", w.Ants), ("Motion", w.Motion), ("Food", w.Motion.Food) };
            foreach (var (pn, obj) in parts)
            {
                if (obj == null) continue;
                foreach (var f in obj.GetType().GetFields(BindingFlags.Public | BindingFlags.Instance))
                {
                    var ft = f.FieldType;
                    if (!ft.IsGenericType || ft.GetGenericTypeDefinition() != typeof(NativeArray<>)) continue;
                    var m = typeof(Trace).GetMethod(nameof(HashArray), BindingFlags.NonPublic | BindingFlags.Static).MakeGenericMethod(ft.GetGenericArguments()[0]);
                    yield return ($"{pn}.{f.Name}", (ulong)m.Invoke(null, new[] { f.GetValue(obj) }));
                }
            }
        }

        static ulong HashArray<T>(NativeArray<T> a) where T : struct
        {
            ulong h = 1469598103934665603UL;
            if (!a.IsCreated) return 0;
            var bytes = MemoryMarshal.AsBytes(a.Raw.AsSpan());
            for (int i = 0; i < bytes.Length; i++) { h ^= bytes[i]; h *= 1099511628211UL; }
            h ^= (ulong)a.Length; h *= 1099511628211UL;
            return h;
        }
    }
}
