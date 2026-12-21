using System;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using AntSim;
using Unity.Collections;

namespace ColonyLab
{
    /// <summary>
    /// Lässt den C++-Kern (SimCore, libantsimc) rechnen und kopiert dessen Zustand in eine C#-SimWorld,
    /// damit Auswertung, Bilder und Befunde von ColonyLab unverändert weiterlaufen ("--engine cpp").
    /// Die Speicherlayouts sind gleich (C++ ist bitgleich zu C#, geprüft mit SimCore/compare.sh).
    /// </summary>
    sealed class CppEngine : IDisposable
    {
        const string Lib = "antsimc";
        [DllImport(Lib)] static extern IntPtr antsim_create();
        [DllImport(Lib)] static extern void antsim_destroy(IntPtr h);
        [DllImport(Lib)] static extern void antsim_parallel(int on);
        [DllImport(Lib)] static extern int antsim_set(IntPtr h, [MarshalAs(UnmanagedType.LPUTF8Str)] string k, [MarshalAs(UnmanagedType.LPUTF8Str)] string v);
        [DllImport(Lib)] static extern void antsim_init(IntPtr h, uint seed);
        [DllImport(Lib)] static extern void antsim_step(IntPtr h, int ticks);
        [DllImport(Lib)] static extern long antsim_tick(IntPtr h);
        [DllImport(Lib)] static extern int antsim_array(IntPtr h, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, out IntPtr ptr, out int length, out int elemSize);

        static bool resolverSet;
        IntPtr h;

        /// <summary>Lädt libantsimc aus SimCore/build (baut colonylab.sh bei --engine cpp mit).</summary>
        public static void SetupLibrary(string toolDir)
        {
            if (resolverSet) return;
            resolverSet = true;
            string dir = Path.GetFullPath(Path.Combine(toolDir, "..", "..", "SimCore", "build"));
            NativeLibrary.SetDllImportResolver(typeof(CppEngine).Assembly, (name, asm, path) =>
            {
                if (name != Lib) return IntPtr.Zero;
                foreach (var f in new[] { "libantsimc.so", "libantsimc.dylib", "antsimc.dll" })
                {
                    string p = Path.Combine(dir, f);
                    if (File.Exists(p)) return NativeLibrary.Load(p);
                }
                throw new DllNotFoundException($"libantsimc nicht gefunden in {dir} (cmake -S SimCore -B SimCore/build && cmake --build SimCore/build)");
            });
        }

        public CppEngine(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed)
        {
            antsim_parallel(Unity.Jobs.IJobParallelForExtensions.Parallel ? 1 : 0);
            h = antsim_create();
            Apply(soil, "soil."); Apply(ants, "ants."); Apply(motion, "motion."); Apply(motion.food, "food.");
            antsim_init(h, seed);
        }

        void Apply(object settings, string prefix)
        {
            foreach (var f in settings.GetType().GetFields(BindingFlags.Public | BindingFlags.Instance))
            {
                object v = f.GetValue(settings);
                string s = v switch
                {
                    bool b => b ? "true" : "false",
                    Enum e => Convert.ToInt32(e).ToString(CultureInfo.InvariantCulture),
                    float x => x.ToString("R", CultureInfo.InvariantCulture),
                    IConvertible c => c.ToString(CultureInfo.InvariantCulture),
                    _ => null,
                };
                if (s == null) continue; // z. B. motion.food (eigenes Objekt)
                if (antsim_set(h, prefix + f.Name, s) == 0)
                    throw new InvalidOperationException($"C++-Kern kennt die Einstellung '{f.Name}' nicht");
            }
        }

        public void Step(int ticks) => antsim_step(h, ticks);
        public long Tick => antsim_tick(h);

        /// <summary>Kopiert den kompletten Zustand (alle Arrays wie in "colonylab trace") in die C#-Welt.</summary>
        public void CopyInto(SimWorld w)
        {
            var parts = new (string, object)[] { ("Soil", w.Soil), ("Ants", w.Ants), ("Motion", w.Motion), ("Food", w.Motion.Food) };
            foreach (var (pn, obj) in parts)
            {
                foreach (var f in obj.GetType().GetFields(BindingFlags.Public | BindingFlags.Instance))
                {
                    var ft = f.FieldType;
                    if (!ft.IsGenericType || ft.GetGenericTypeDefinition() != typeof(NativeArray<>)) continue;
                    var m = typeof(CppEngine).GetMethod(nameof(CopyArray), BindingFlags.NonPublic | BindingFlags.Instance).MakeGenericMethod(ft.GetGenericArguments()[0]);
                    object arr = f.GetValue(obj);
                    arr = m.Invoke(this, new[] { $"{pn}.{f.Name}", arr });
                    f.SetValue(obj, arr);
                }
            }
            // Ants.Food zeigt in C# auf dasselbe Array wie Motion.Food.Food
            w.Ants.Food = w.Motion.Food.Food;
            w.Ants.FoodSources = w.Motion.Food.Sources;
            w.Ants.GaitSpeed = w.Motion.Speed;
            typeof(SimWorld).GetProperty(nameof(SimWorld.Tick)).SetValue(w, Tick);
        }

        NativeArray<T> CopyArray<T>(string name, NativeArray<T> dst) where T : struct
        {
            if (antsim_array(h, name, out IntPtr p, out int len, out int size) == 0)
                throw new InvalidOperationException($"C++-Kern kennt das Array '{name}' nicht");
            int csSize = System.Runtime.CompilerServices.Unsafe.SizeOf<T>();
            if (size != csSize) throw new InvalidOperationException($"{name}: Elementgröße C++ {size} ≠ C# {csSize}");
            if (!dst.IsCreated || dst.Length != len) dst = new NativeArray<T>(len, Allocator.Persistent);
            if (len > 0)
            {
                var bytes = MemoryMarshal.AsBytes(dst.Raw.AsSpan());
                unsafe { new ReadOnlySpan<byte>((void*)p, len * size).CopyTo(bytes); }
            }
            return dst;
        }

        public void Dispose()
        {
            if (h != IntPtr.Zero) antsim_destroy(h);
            h = IntPtr.Zero;
        }
    }
}
