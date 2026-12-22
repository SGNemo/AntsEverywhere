// Thread-Pool für ScheduleParallel. Feste Anzahl Worker, Arbeit in Teilbereichen (Batches).
#include "antsim/Native.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#define ANTSIM_PAUSE() _mm_pause()
#else
#define ANTSIM_PAUSE() std::this_thread::yield()
#endif

namespace AntSim
{
namespace Jobs
{
    bool Parallel = true;
    bool Profile = false;
    int SpinMicros = 50;

    namespace
    {
        /// Kurz aktiv warten (höchstens SpinMicros), bis ready() wahr wird. Ein Sim-Tick startet viele kleine
        /// Parallel-Jobs direkt nacheinander; schlafende Worker aufzuwecken kostet je Job 10–50 µs, oft mehr als
        /// der Job selbst. Wahr = ready() wurde beim Warten wahr.
        template <typename F>
        bool Spin(F ready)
        {
            if (SpinMicros <= 0) return ready();
            auto end = std::chrono::steady_clock::now() + std::chrono::microseconds(SpinMicros);
            for (int k = 0;; k++)
            {
                if (ready()) return true;
                ANTSIM_PAUSE();
                if ((k & 63) == 63 && std::chrono::steady_clock::now() >= end) return ready();
            }
        }
    }

    static std::mutex timeLock;
    static std::map<std::string, std::pair<double, long long>> times;

    void AddTime(const char* name, double ms)
    {
        std::lock_guard<std::mutex> g(timeLock);
        auto& t = times[name];
        t.first += ms;
        t.second++;
    }

    const std::map<std::string, std::pair<double, long long>>& Times() { return times; }

    double NowMs()
    {
        using namespace std::chrono;
        static const auto start = steady_clock::now();
        return duration<double, std::milli>(steady_clock::now() - start).count();
    }

    namespace
    {
        struct Pool
        {
            std::vector<std::thread> workers;
            std::mutex m;
            std::condition_variable cv, done;
            const std::function<void(int, int)>* body = nullptr;
            int n = 0, batch = 0, batches = 0;
            std::atomic<int> next{0};
            std::atomic<int> busy{0};
            std::atomic<long long> generation{0};
            bool quit = false;

            void Start()
            {
                unsigned hc = std::thread::hardware_concurrency();
                int count = hc > 1 ? (int)hc - 1 : 0;
                for (int i = 0; i < count; i++)
                    workers.emplace_back([this] { Loop(); });
            }

            void Work()
            {
                for (;;)
                {
                    int b = next.fetch_add(1);
                    if (b >= batches) break;
                    int begin = b * batch, end = begin + batch < n ? begin + batch : n;
                    (*body)(begin, end);
                }
            }

            void Loop()
            {
                long long seen = 0;
                for (;;)
                {
                    Spin([&] { return generation.load() != seen; }); // nächster Job kommt meist gleich
                    {
                        std::unique_lock<std::mutex> lk(m);
                        cv.wait(lk, [&] { return quit || generation != seen; });
                        if (quit) return;
                        seen = generation;
                        busy++;
                    }
                    Work();
                    {
                        std::lock_guard<std::mutex> lk(m);
                        if (--busy == 0) done.notify_all();
                    }
                }
            }

            void Run(int count, int b, const std::function<void(int, int)>& f)
            {
                if (workers.empty() && !quit) Start();
                {
                    // Ein spät aufgewachter Worker kann noch im vorigen Auftrag stecken (der ist fertig, er holt sich nur
                    // eine leere Nummer). Erst wenn keiner mehr drin ist, darf der neue beginnen: sonst hält er seine alte
                    // Nummer für eine gültige des neuen Auftrags, und dieser Teil wird doppelt gerechnet.
                    std::unique_lock<std::mutex> lk(m);
                    done.wait(lk, [&] { return busy.load() == 0; });
                    body = &f; n = count; batch = b; batches = (count + b - 1) / b;
                    next.store(0);
                    generation++;
                }
                cv.notify_all();
                Work();
                Spin([&] { return busy.load() == 0 && next.load() >= batches; });
                std::unique_lock<std::mutex> lk(m);
                done.wait(lk, [&] { return busy.load() == 0 && next.load() >= batches; });
                body = nullptr;
            }

            ~Pool() { Stop(); }

            void Stop()
            {
                {
                    std::lock_guard<std::mutex> lk(m);
                    quit = true;
                }
                cv.notify_all();
                for (auto& t : workers) t.join();
                workers.clear();
                quit = false;
            }
        };

        Pool& GetPool() { static Pool p; return p; }
        std::mutex runLock; // nur ein ParallelFor gleichzeitig
    }

    void ParallelFor(int n, int batch, const std::function<void(int, int)>& body)
    {
        std::lock_guard<std::mutex> g(runLock);
        GetPool().Run(n, batch, body);
    }

    void Shutdown()
    {
        std::lock_guard<std::mutex> g(runLock);
        GetPool().Stop();
    }
}
}
