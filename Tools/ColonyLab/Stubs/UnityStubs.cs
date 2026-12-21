// Minimale Nachbildung der Unity-Typen, die die Simulations-Jobs brauchen, damit sie ohne Unity
// in einem normalen .NET-Programm laufen. Jobs werden sofort (synchron) ausgeführt.
// Nur für ColonyLab – im Unity-Projekt werden diese Dateien nicht verwendet.
using System;
using System.Threading.Tasks;

namespace Unity.Burst
{
    [AttributeUsage(AttributeTargets.Struct | AttributeTargets.Class | AttributeTargets.Method)]
    public sealed class BurstCompileAttribute : Attribute
    {
        public BurstCompileAttribute() { }
        public bool FloatMode { get; set; }
        public bool CompileSynchronously { get; set; }
    }
}

namespace Unity.Collections
{
    public enum Allocator { Invalid, None, Temp, TempJob, Persistent }
    public enum NativeArrayOptions { UninitializedMemory, ClearMemory }

    [AttributeUsage(AttributeTargets.Field | AttributeTargets.Parameter)] public sealed class ReadOnlyAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field)] public sealed class WriteOnlyAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field)] public sealed class NativeDisableParallelForRestrictionAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field)] public sealed class NativeDisableContainerSafetyRestrictionAttribute : Attribute { }

    /// <summary>Wie Unitys NativeArray: ein Werttyp, dessen Kopien dasselbe Array teilen.</summary>
    public struct NativeArray<T> : IDisposable where T : struct
    {
        internal T[] data;

        public NativeArray(int length, Allocator allocator, NativeArrayOptions options = NativeArrayOptions.ClearMemory)
        {
            data = new T[length];
        }

        public NativeArray(T[] source, Allocator allocator)
        {
            data = (T[])source.Clone();
        }

        public int Length => data?.Length ?? 0;
        public bool IsCreated => data != null;

        // Ohne Bereichsprüfung wie Burst im Release (schneller); Fehler fallen im Debug-Build auf.
        public T this[int index]
        {
#if DEBUG
            get => data[index];
            set => data[index] = value;
#else
            [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
            get => System.Runtime.CompilerServices.Unsafe.Add(ref System.Runtime.InteropServices.MemoryMarshal.GetArrayDataReference(data), index);
            [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.AggressiveInlining)]
            set => System.Runtime.CompilerServices.Unsafe.Add(ref System.Runtime.InteropServices.MemoryMarshal.GetArrayDataReference(data), index) = value;
#endif
        }

        public T[] Raw => data;
        public void Dispose() { data = null; }
        public T[] ToArray() => (T[])data.Clone();
        public void CopyFrom(T[] src) => Array.Copy(src, data, data.Length);
        public void CopyFrom(NativeArray<T> src) => Array.Copy(src.data, data, data.Length);
    }
}

namespace Unity.Jobs
{
    public struct JobHandle
    {
        public void Complete() { }
        public static void CompleteAll(Unity.Collections.NativeArray<JobHandle> handles) { }
        public static JobHandle CombineDependencies(JobHandle a, JobHandle b) => default;
    }

    /// <summary>Optionale Zeitmessung je Job-Typ (ColonyLab --profile).</summary>
    public static class JobProfiler
    {
        public static bool Enabled;
        public static readonly System.Collections.Concurrent.ConcurrentDictionary<string, (double ms, long calls)> Times = new();
        static readonly System.Diagnostics.Stopwatch clock = System.Diagnostics.Stopwatch.StartNew();
        public static double Now => clock.Elapsed.TotalMilliseconds;
        public static void Add(string name, double ms) => Times.AddOrUpdate(name, (ms, 1), (_, v) => (v.ms + ms, v.calls + 1));
    }

    public interface IJob { void Execute(); }
    public interface IJobParallelFor { void Execute(int index); }

    public static class IJobExtensions
    {
        public static JobHandle Schedule<T>(this T job, JobHandle dependsOn = default) where T : struct, IJob
        {
            if (!JobProfiler.Enabled) { job.Execute(); return default; }
            double t0 = JobProfiler.Now;
            job.Execute();
            JobProfiler.Add(typeof(T).Name, JobProfiler.Now - t0);
            return default;
        }
        public static void Run<T>(this T job) where T : struct, IJob => job.Execute();
    }

    public static class IJobParallelForExtensions
    {
        /// <summary>
        /// Wahr = über alle CPU-Kerne verteilen (wie in Unity). Ergebnis bleibt gleich, weil Unity-Jobs
        /// pro Index nur ihren eigenen Eintrag schreiben dürfen.
        /// </summary>
        public static bool Parallel = true;

        public static JobHandle Schedule<T>(this T job, int arrayLength, int innerloopBatchCount, JobHandle dependsOn = default)
            where T : struct, IJobParallelFor
        {
            if (!JobProfiler.Enabled) { Run(job, arrayLength, innerloopBatchCount); return default; }
            double t0 = JobProfiler.Now;
            Run(job, arrayLength, innerloopBatchCount);
            JobProfiler.Add(typeof(T).Name, JobProfiler.Now - t0);
            return default;
        }

        public static void Run<T>(this T job, int arrayLength, int innerloopBatchCount = 64) where T : struct, IJobParallelFor
        {
            if (!Parallel || arrayLength < 256)
            {
                for (int i = 0; i < arrayLength; i++) job.Execute(i);
                return;
            }
            int batch = Math.Max(innerloopBatchCount, 64);
            int batches = (arrayLength + batch - 1) / batch;
            System.Threading.Tasks.Parallel.For(0, batches, b =>
            {
                int end = Math.Min(arrayLength, (b + 1) * batch);
                for (int i = b * batch; i < end; i++) job.Execute(i);
            });
        }
    }
}

namespace UnityEngine
{
    [AttributeUsage(AttributeTargets.Field)] public sealed class RangeAttribute : Attribute { public RangeAttribute(float min, float max) { } }
    [AttributeUsage(AttributeTargets.Field, AllowMultiple = true)] public sealed class HeaderAttribute : Attribute { public HeaderAttribute(string h) { } }
    [AttributeUsage(AttributeTargets.Field)] public sealed class TooltipAttribute : Attribute { public TooltipAttribute(string t) { } }
    [AttributeUsage(AttributeTargets.Field)] public sealed class SerializeFieldAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field)] public sealed class HideInInspectorAttribute : Attribute { }
    [AttributeUsage(AttributeTargets.Field)] public sealed class MinAttribute : Attribute { public MinAttribute(float m) { } }
}

namespace Unity.IL2CPP.CompilerServices
{
    public enum Option { NullChecks = 1, ArrayBoundsChecks = 2, DivideByZeroChecks = 3 }
    [AttributeUsage(AttributeTargets.All, AllowMultiple = true)]
    public sealed class Il2CppSetOptionAttribute : Attribute { public Il2CppSetOptionAttribute(Option o, object v) { } }
}
