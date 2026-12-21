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
        [DllImport(Lib)] static extern void antsim_bodies(IntPtr h, float dt);
        [DllImport(Lib)] static extern void antsim_rig(IntPtr h, int detail);
        [DllImport(Lib)] static extern long antsim_tick(IntPtr h);
        [DllImport(Lib)] static extern int antsim_array(IntPtr h, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, out IntPtr ptr, out int length, out int elemSize);

        static bool resolverSet;
        IntPtr h;
        readonly uint seed;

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
            this.seed = seed;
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
        /// <summary>Körper einen Bildschritt weiter (wie sim.Motion.ScheduleBodies).</summary>
        public void Bodies(float dt) => antsim_bodies(h, dt);
        /// <summary>Rig rechnen (detail = Detailstufe für alle, -1 = unverändert) und in rig kopieren.</summary>
        public void Rig(AntRigSystem rig, int detail = 1)
        {
            antsim_rig(h, detail);
            rig.Legs = CopyArray("Rig.Legs", rig.Legs);
            rig.Joints = CopyArray("Rig.Joints", rig.Joints);
            rig.Detail = CopyArray("Rig.Detail", rig.Detail);
        }
        /// <summary>Nur Bewegungszustand kopieren (nach Bodies, ohne Sim-Tick): Motion-Arrays.</summary>
        public void CopyMotionInto(SimWorld w) => CopyInto(w, motionOnly: true);

        /// <summary>Kopiert den kompletten Zustand (alle Arrays wie in "colonylab trace") in die C#-Welt.</summary>
        public void CopyInto(SimWorld w, bool motionOnly = false)
        {
            var parts = motionOnly ? new (string, object)[] { ("Motion", w.Motion) }
                                   : new (string, object)[] { ("Soil", w.Soil), ("Ants", w.Ants), ("Motion", w.Motion), ("Food", w.Motion.Food) };
            // Ernährung wird in C# erst beim ersten eigenen Tick eingerichtet: Einstellungen nachtragen
            if (!motionOnly && w.Motion.Food.Settings == null && w.Motion.Settings != null && antsim_array(h, "Food.Food", out _, out int nFood, out _) != 0 && nFood > 0)
                w.Motion.Food.Init(w.Motion.Settings.food, w.Ants.Ants.Length, w.Ants.BroodItems.Length, w.Ants.CrowdGrid, seed);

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

namespace ColonyLab
{
    /// <summary>
    /// Rechnet entweder mit dem C++-Kern (Standard) oder mit dem eingefrorenen C#-Kern und hält die
    /// C#-SimWorld für Auswertung/Bilder aktuell. Für export und motion.
    /// </summary>
    sealed class EngineRunner : IDisposable
    {
        public readonly SimWorld Sim;
        readonly CppEngine cpp;
        public bool UsesCpp => cpp != null;

        public EngineRunner(string engine, AntSim.SoilSettings soil, AntSim.AntSettings ants, AntSim.MotionSettings motion, uint seed)
        {
            Sim = new SimWorld();
            Sim.Init(soil, ants, seed, motion);
            if (engine == "cpp")
            {
                CppEngine.SetupLibrary(Program.ToolDir());
                cpp = new CppEngine(soil, ants, motion, seed);
                cpp.CopyInto(Sim);
            }
        }

        /// <summary>ticks Sim-Schritte; copy = danach den Zustand in Sim übernehmen (sonst später Sync()).</summary>
        public void Step(int ticks, bool copy = true)
        {
            if (cpp == null) { Sim.Step(ticks); return; }
            cpp.Step(ticks);
            if (copy) cpp.CopyInto(Sim);
        }

        public void Sync() => cpp?.CopyInto(Sim);

        /// <summary>Körper einen Bildschritt weiter.</summary>
        public void Bodies(float dt)
        {
            if (cpp == null) { Sim.Motion.ScheduleBodies(dt, Sim.Ants, Sim.Soil).Complete(); return; }
            cpp.Bodies(dt);
            cpp.CopyMotionInto(Sim);
        }

        /// <summary>Beine/Gelenke für alle Ameisen in voller Detailstufe.</summary>
        public void Rig(AntRigSystem rig)
        {
            if (cpp == null) { rig.Schedule(Sim.Motion, Sim.Ants, Sim.Soil).Complete(); return; }
            cpp.Rig(rig, 1);
        }

        public void Dispose() { cpp?.Dispose(); Sim.Dispose(); }
    }
}
