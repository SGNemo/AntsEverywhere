// Thread-Pool für ScheduleParallel. Feste Anzahl Worker, Arbeit in Teilbereichen (Batches).
#include "antsim/Native.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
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
        /// Ein Auftrag = ein Zettel je Faden mit der Auftragsnummer (obere 32 Bit) und dem nächsten Teil seines Abschnitts (untere
        /// 32 Bit). Jeder Faden rechnet zuerst seinen eigenen Abschnitt und hilft danach bei den anderen. So bleiben dieselben
        /// Ameisen von Job zu Job meist auf demselben Kern, der ihre Daten noch hat; sie jedes Mal bei einem anderen Kern zu
        /// holen kostet mehr als das Rechnen. Einen Teil nimmt, wer den Zettel in einem Schritt hochzählt; das gelingt nur, solange
        /// der Auftrag noch derselbe ist. Der Auftrag ist fertig, wenn alle Teile gerechnet sind. Wer zu spät aufwacht oder vom
        /// System gerade angehalten ist, ohne einen Teil zu haben, hält niemanden auf. Ohne Sperre, außer zum Schlafen und Wecken.
        struct Pool
        {
            struct alignas(64) Slot { std::atomic<uint64_t> ticket{Closed}; };
            static constexpr uint64_t Closed = 0xFFFFFFFFu; // kein Teil mehr zu haben
            static constexpr int MaxThreads = 64;
            static uint32_t Number(uint64_t t) { return (uint32_t)(t >> 32); }

            std::vector<std::thread> workers;
            std::mutex m;
            std::condition_variable cv, done;
            std::atomic<const std::function<void(int, int)>*> body{nullptr};
            std::atomic<int> n{0}, batch{0}, batches{0};
            Slot slots[MaxThreads];         // 0 = der Auftraggeber, dann die Worker
            std::atomic<uint32_t> current{0}; // Nummer des laufenden Auftrags
            std::atomic<int> finished{0};   // gerechnete Teile des laufenden Auftrags
            std::atomic<int> sleepers{0};   // Worker, die schlafen oder gleich schlafen
            std::atomic<bool> waiting{false}; // der Auftraggeber schläft
            std::atomic<bool> quit{false};
            int wanted = 0; // SetWorkers, 0 = Prozessor-Fäden minus 1
            int threads = 1; // Worker + Auftraggeber
            bool started = false;

            void Start()
            {
                unsigned hc = std::thread::hardware_concurrency();
                int count = wanted > 0 ? wanted : hc > 1 ? (int)hc - 1 : 0;
                if (count > MaxThreads - 1) count = MaxThreads - 1;
                started = true;
                threads = count + 1;
                const uint32_t now = current.load();
                for (int i = 0; i < count; i++)
                    workers.emplace_back([this, now, i] { Loop(now, i + 1); });
            }

            void Work(uint32_t number, int self)
            {
                const int all = threads;
                for (int k = 0; k < all; k++) Share(number, (self + k) % all);
            }

            /// Teile aus dem Abschnitt eines Fadens rechnen, bis keiner mehr da ist.
            void Share(uint32_t number, int owner)
            {
                std::atomic<uint64_t>& ticket = slots[owner].ticket;
                uint64_t t = ticket.load();
                for (;;)
                {
                    if (Number(t) != number || (t & Closed) == Closed) return;
                    // Erst lesen, dann nehmen: gelingt das Nehmen, gehören die Werte sicher zu diesem Auftrag, denn vor dem
                    // Ändern schließt Run die alten Zettel
                    const std::function<void(int, int)>* f = body.load();
                    const int count = n.load(), size = batch.load(), all = batches.load();
                    const int b = (int)(t & Closed);
                    if (b >= First(all, owner + 1)) return;
                    if (!ticket.compare_exchange_weak(t, t + 1)) continue;
                    const int begin = b * size, end = begin + size < count ? begin + size : count;
                    (*f)(begin, end);
                    if (finished.fetch_add(1) + 1 == all && waiting.load())
                    {
                        { std::lock_guard<std::mutex> lk(m); }
                        done.notify_all();
                    }
                    t = ticket.load();
                }
            }

            /// Erster Teil im Abschnitt dieses Fadens.
            int First(int all, int owner) const { return (int)((long long)all * owner / threads); }

            void Loop(uint32_t seen, int self)
            {
                auto news = [&] { return quit.load() || current.load() != seen; };
                for (;;)
                {
                    if (!Spin(news)) // nächster Job kommt meist gleich
                    {
                        std::unique_lock<std::mutex> lk(m);
                        sleepers++;
                        cv.wait(lk, news);
                        sleepers--;
                    }
                    if (quit.load()) return;
                    seen = current.load();
                    Work(seen, self);
                }
            }

            void Run(int count, int b, const std::function<void(int, int)>& f)
            {
                if (!started) Start();
                const uint32_t number = current.load() + 1;
                const int all = (count + b - 1) / b;
                for (int k = 0; k < threads; k++) slots[k].ticket.store(((uint64_t)(number - 1) << 32) | Closed);
                body.store(&f); n.store(count); batch.store(b); batches.store(all);
                finished.store(0);
                for (int k = 0; k < threads; k++) slots[k].ticket.store(((uint64_t)number << 32) | (uint32_t)First(all, k));
                current.store(number);
                if (sleepers.load() > 0)
                {
                    { std::lock_guard<std::mutex> lk(m); }
                    cv.notify_all();
                }
                Work(number, 0);
                auto ready = [&] { return finished.load() >= all; };
                if (!Spin(ready))
                {
                    std::unique_lock<std::mutex> lk(m);
                    waiting.store(true);
                    done.wait(lk, ready);
                    waiting.store(false);
                }
            }

            ~Pool() { Stop(); }

            void Stop()
            {
                {
                    std::lock_guard<std::mutex> lk(m);
                    quit.store(true);
                }
                cv.notify_all();
                for (auto& t : workers) t.join();
                workers.clear();
                quit.store(false);
                started = false;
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

    void ParallelBeside(int n, int batch, const std::function<void(int, int)>& body, const Tasks& beside)
    {
        const int extra = (int)beside.size();
        if (extra == 0) { ParallelFor(n, batch, body); return; }
        // Die Aufträge zuerst (sie dauern am längsten), dann die Pakete
        ParallelFor(extra + (n + batch - 1) / batch, 1, [&](int begin, int end) {
            for (int k = begin; k < end; k++)
            {
                if (k < extra) { beside[(size_t)k](); continue; }
                const int from = (k - extra) * batch;
                body(from, from + batch < n ? from + batch : n);
            }
        });
    }

    void SetWorkers(int count)
    {
        static std::atomic<int> current{0};
        count = count > 0 ? count : 0;
        if (current.load() == count) return; // ohne Sperre: der Spiel-Thread fragt jedes Bild
        std::lock_guard<std::mutex> g(runLock);
        current.store(count);
        Pool& p = GetPool();
        p.Stop(); // startet beim nächsten Auftrag mit der neuen Zahl
        p.wanted = count;
    }

    void Shutdown()
    {
        std::lock_guard<std::mutex> g(runLock);
        GetPool().Stop();
    }
}
}
