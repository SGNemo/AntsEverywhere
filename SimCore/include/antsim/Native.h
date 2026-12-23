// NativeArray und Jobs wie in Unity, aber ohne Unity.
//  - NativeArray<T> ist (wie in C#) ein kleiner Werttyp: Kopien zeigen auf DASSELBE Speicherstück.
//    Anlegen mit NativeArray<T>(n) bzw. Allocate(n), freigeben mit Dispose(). Neuer Speicher ist genullt.
//  - Jobs laufen sofort (synchron). ScheduleParallel verteilt über alle Kerne; das Ergebnis bleibt gleich,
//    weil ein Parallel-Job je Index nur seinen eigenen Eintrag schreiben darf (Unity-Regel).
#pragma once
#include "antsim/Api.h"
#include <map>
#include <string>
#include <utility>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <vector>
#include <functional>

namespace AntSim
{
    template <typename T>
    struct NativeArray
    {
        T* data = nullptr;
        int length = 0;

        NativeArray() = default;
        explicit NativeArray(int n) { Allocate(n); }

        void Allocate(int n)
        {
            length = n;
            data = n > 0 ? (T*)std::calloc((size_t)n, sizeof(T)) : nullptr;
        }
        /// Wie new NativeArray<T>(source, Allocator.Persistent): eigene Kopie.
        static NativeArray<T> CopyOf(const T* src, int n)
        {
            NativeArray<T> a(n);
            if (n > 0) std::memcpy(a.data, src, sizeof(T) * (size_t)n);
            return a;
        }
        static NativeArray<T> CopyOf(const std::vector<T>& v) { return CopyOf(v.data(), (int)v.size()); }

        int Length() const { return length; }
        bool IsCreated() const { return data != nullptr; }
        T& operator[](int i) const { return data[i]; }
        void Dispose()
        {
            std::free(data);
            data = nullptr;
            length = 0;
        }
        void CopyFrom(const NativeArray<T>& src) { std::memcpy(data, src.data, sizeof(T) * (size_t)length); }
        void CopyFrom(const T* src) { std::memcpy(data, src, sizeof(T) * (size_t)length); }
        void Clear() { if (data) std::memset(data, 0, sizeof(T) * (size_t)length); }
        std::vector<T> ToArray() const { return std::vector<T>(data, data + length); }
    };

    namespace Jobs
    {
        /// Wahr = Parallel-Jobs über alle CPU-Kerne verteilen (Ergebnis identisch).
        extern ANTSIM_API bool Parallel;
        /// Zeitmessung je Job-Name (colonylab --profile).
        extern ANTSIM_API bool Profile;
        /// Wie lange Worker nach einem Parallel-Job aktiv auf den nächsten warten, bevor sie schlafen (µs, 0 = sofort schlafen).
        extern ANTSIM_API int SpinMicros;
        /// So viele Worker (zusätzlich zum rufenden Faden) hat der Pool. 0 = so viele wie Prozessor-Fäden minus 1. Mehr als
        /// gerade frei sind bremst stark: die wartenden Worker nehmen dem rechnenden Faden Zeit weg (4 Kerne mit 11 Workern:
        /// 1,65× langsamer). Im Spiel laufen Bild, Zeichnen und Ton mit, darum setzt AAntTerrarium weniger.
        ANTSIM_API void SetWorkers(int count);
        ANTSIM_API void AddTime(const char* name, double ms);
        ANTSIM_API double NowMs();
        /// Führt body(begin, end) für Teilbereiche von [0, n) aus, verteilt auf einen festen Thread-Pool.
        ANTSIM_API void ParallelFor(int n, int batch, const std::function<void(int, int)>& body);
        /// Kleine Aufträge, die je auf einem Kern laufen.
        using Tasks = std::vector<std::function<void()>>;
        /// Wie ParallelFor, dazu laufen die Aufträge aus beside auf den anderen Kernen mit, statt vorher oder nachher einzeln auf
        /// einem. Sie dürfen nichts lesen, was body schreibt, und umgekehrt. Fertig, wenn alles fertig ist.
        ANTSIM_API void ParallelBeside(int n, int batch, const std::function<void(int, int)>& body, const Tasks& beside);
        /// Thread-Pool beenden (am Programmende, optional).
        ANTSIM_API void Shutdown();
        /// Gemessene Zeiten je Job-Name: (Millisekunden gesamt, Anzahl).
        ANTSIM_API const std::map<std::string, std::pair<double, long long>>& Times();
    }

    /// Wie job.Schedule() / job.Run() bei IJob: sofort ausführen. Wie in C# wird eine KOPIE des Jobs
    /// ausgeführt (Änderungen an Feldern des Job-Structs selbst kommen nicht zurück, nur die in NativeArrays).
    template <typename J>
    inline void Schedule(J job, const char* name = nullptr)
    {
        if (!Jobs::Profile || !name) { job.Execute(); return; }
        double t0 = Jobs::NowMs();
        job.Execute();
        Jobs::AddTime(name, Jobs::NowMs() - t0);
    }

    /// Wie job.Schedule(length, batch) bei IJobParallelFor: Execute(i) für alle i (über Kerne verteilt).
    template <typename J>
    inline void ScheduleParallel(const J& job, int length, int batch = 64, const char* name = nullptr, const Jobs::Tasks& beside = {})
    {
        double t0 = (Jobs::Profile && name) ? Jobs::NowMs() : 0.0;
        if (!Jobs::Parallel || length < 256)
        {
            for (const auto& task : beside) task();
            J j = job;
            for (int i = 0; i < length; i++) j.Execute(i);
        }
        else
        {
            int b = batch < 64 ? 64 : batch;
            Jobs::ParallelBeside(length, b, [&job](int begin, int end) {
                J j = job; // jede Teilmenge bekommt ihre eigene Kopie (wie Unity-Worker)
                for (int i = begin; i < end; i++) j.Execute(i);
            }, beside);
        }
        if (Jobs::Profile && name) Jobs::AddTime(name, Jobs::NowMs() - t0);
    }
}
