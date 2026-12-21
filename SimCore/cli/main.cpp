// antsim: Kommandozeilen-Werkzeug für den C++-Kern (ohne Engine).
//   antsim trace [--small] [--seed N] [--ticks T] [--every K] [--set name=wert]...
//        Prüfsumme jedes Zustands-Arrays alle K Ticks – gleiche Ausgabe wie "colonylab trace" (C#).
//   antsim run [--small] [--seed N] [--hours H] [--set name=wert]... [--profile] [--serial]
//        Simuliert H Stunden und gibt Tempo und Endprüfsumme (wie ColonyLab "Prüfsumme") aus.
//   antsim params   alle einstellbaren Werte mit Standard
#include "antsim/SimWorld.h"
#include "antsim/SettingsTable.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <algorithm>

using namespace AntSim;

namespace AntSim { namespace Jobs { const std::map<std::string, std::pair<double, long long>>& Times(); } }

namespace
{
    struct Options
    {
        bool small = false, profile = false, serial = false;
        uint seed = 1;
        long long ticks = 1000, every = 100;
        double hours = 1.0;
        std::vector<std::pair<std::string, std::string>> sets;
    };

    bool Parse(int argc, char** argv, int start, Options& o)
    {
        for (int i = start; i < argc; i++)
        {
            std::string a = argv[i];
            auto next = [&]() -> const char* {
                if (i + 1 >= argc) { std::fprintf(stderr, "%s braucht einen Wert\n", a.c_str()); std::exit(2); }
                return argv[++i];
            };
            if (a == "--small" || a == "--quick") o.small = true;
            else if (a == "--profile") o.profile = true;
            else if (a == "--serial") o.serial = true;
            else if (a == "--seed") o.seed = (uint)std::strtoul(next(), nullptr, 10);
            else if (a == "--ticks") o.ticks = std::atoll(next());
            else if (a == "--every") o.every = std::atoll(next());
            else if (a == "--hours") o.hours = std::atof(next());
            else if (a == "--minutes") o.hours = std::atof(next()) / 60.0;
            else if (a == "--ants") o.sets.push_back({"antCount", next()});
            else if (a == "--set")
            {
                std::string kv = next();
                size_t eq = kv.find('=');
                if (eq == std::string::npos) { std::fprintf(stderr, "--set erwartet name=wert\n"); return false; }
                o.sets.push_back({kv.substr(0, eq), kv.substr(eq + 1)});
            }
            else { std::fprintf(stderr, "Unbekannte Option %s\n", a.c_str()); return false; }
        }
        return true;
    }

    struct Settings
    {
        SoilSettings soil;
        AntSettings ants;
        MotionSettings motion;
    };

    bool MakeSettings(const Options& o, Settings& s)
    {
        if (o.small) { s.soil.sizeX = 100; s.soil.sizeY = 120; s.soil.sizeZ = 60; s.soil.soilHeight = 80; }
        for (auto& kv : o.sets)
        {
            std::string err;
            if (!ApplySetting(s.soil, s.ants, s.motion, kv.first, kv.second, err))
            {
                std::fprintf(stderr, "%s\n", err.c_str());
                return false;
            }
        }
        return true;
    }

    template <typename T>
    unsigned long long HashArray(const NativeArray<T>& a)
    {
        if (!a.IsCreated()) return 0;
        unsigned long long h = 1469598103934665603ULL;
        const unsigned char* b = (const unsigned char*)a.data;
        size_t n = sizeof(T) * (size_t)a.length;
        for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ULL; }
        h ^= (unsigned long long)a.length; h *= 1099511628211ULL;
        return h;
    }

    void PrintTrace(SimWorld& w)
    {
        long long t = w.Tick;
#define T(part, obj, field) std::printf("%lld %s.%s %016llX\n", t, part, #field, HashArray(obj.field))
        T("Soil", w.Soil, Cells); T("Soil", w.Soil, Moisture); T("Soil", w.Soil, HeightMap); T("Soil", w.Soil, InitialHeight);
        T("Soil", w.Soil, ChunkDirty); T("Soil", w.Soil, ChunkActive); T("Soil", w.Soil, ChunkLayers); T("Soil", w.Soil, Stats);
        T("Ants", w.Ants, Ants); T("Ants", w.Ants, BroodItems); T("Ants", w.Ants, DigPher); T("Ants", w.Ants, TrailPher);
        T("Ants", w.Ants, BuildPher); T("Ants", w.Ants, Chambers); T("Ants", w.Ants, ChamberShape); T("Ants", w.Ants, ChamberInfo);
        T("Ants", w.Ants, DistOut); T("Ants", w.Ants, DistRest); T("Ants", w.Ants, DistBrood); T("Ants", w.Ants, DistPupa);
        T("Ants", w.Ants, ExitMark); T("Ants", w.Ants, Crowd); T("Ants", w.Ants, Stats); T("Ants", w.Ants, GaitSpeed);
        T("Ants", w.Ants, FoodTrail); T("Ants", w.Ants, Recruit); T("Ants", w.Ants, Food); T("Ants", w.Ants, FoodSources);
        T("Motion", w.Motion, Gait); T("Motion", w.Motion, Speed); T("Motion", w.Motion, Bodies);
        T("Food", w.Motion.Food, Food); T("Food", w.Motion.Food, LarvaFood); T("Food", w.Motion.Food, Sources); T("Food", w.Motion.Food, Stats);
#undef T
    }

    /// Wie ColonyLab Snapshot.StateHash: Boden-Zellen + Zelle/Zustand jeder Ameise.
    unsigned long long StateHash(SimWorld& w)
    {
        unsigned long long h = 1469598103934665603ULL;
        auto& c = w.Soil.Cells;
        for (int i = 0; i < c.Length(); i++) { h ^= c[i]; h *= 1099511628211ULL; }
        GridInfo g = w.Soil.Grid;
        for (int i = 0; i < w.Ants.Ants.Length(); i++)
        {
            const Ant& a = w.Ants.Ants[i];
            h ^= (unsigned long long)(uint)g.Index(a.cell); h *= 1099511628211ULL;
            h ^= a.state; h *= 1099511628211ULL;
        }
        return h;
    }

    int Trace(const Options& o)
    {
        Settings s;
        if (!MakeSettings(o, s)) return 2;
        SimWorld w;
        w.Init(&s.soil, &s.ants, o.seed, &s.motion);
        PrintTrace(w);
        for (long long t = 0; t < o.ticks; t += o.every)
        {
            w.Step((int)(o.every < o.ticks - t ? o.every : o.ticks - t));
            PrintTrace(w);
        }
        return 0;
    }

    int Run(const Options& o)
    {
        Settings s;
        if (!MakeSettings(o, s)) return 2;
        Jobs::Profile = o.profile;
        SimWorld w;
        double t0 = Jobs::NowMs();
        w.Init(&s.soil, &s.ants, o.seed, &s.motion);
        long long total = (long long)(o.hours * 3600.0 / SimWorld::TickSeconds + 0.5);
        const int chunk = 20; // wie ColonyLab: in 1-Sekunden-Häppchen (Grab-Stopp wird dazwischen nachgeführt)
        long long next = 0;
        for (long long done = 0; done < total;)
        {
            int n = (int)(chunk < total - done ? chunk : total - done);
            w.Step(n);
            done += n;
            if (done >= next)
            {
                std::fprintf(stderr, "  %6.2f h  (%.1f s)\n", w.SimulatedSeconds() / 3600.0, (Jobs::NowMs() - t0) / 1000.0);
                next += (long long)(600.0 / SimWorld::TickSeconds);
            }
        }
        double secs = (Jobs::NowMs() - t0) / 1000.0;
        std::printf("Simuliert %.2f h in %.1f s (Seed %u)\n", w.SimulatedSeconds() / 3600.0, secs, o.seed);
        std::printf("Prüfsumme %016llX\n", StateHash(w));
        if (o.profile)
        {
            std::vector<std::pair<double, std::string>> v;
            for (auto& kv : Jobs::Times()) v.push_back({kv.second.first, kv.first});
            std::sort(v.rbegin(), v.rend());
            for (auto& e : v) std::printf("  %-22s %8.2f s\n", e.second.c_str(), e.first / 1000.0);
        }
        return 0;
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "antsim trace|run|params [Optionen]  (siehe SimCore/README.md)\n");
        return 2;
    }
    std::string cmd = argv[1];
    Options o;
    if (cmd == "params") { Settings s; ListSettings(s.soil, s.ants, s.motion); return 0; }
    if (!Parse(argc, argv, 2, o)) return 2;
    Jobs::Parallel = !o.serial;
    int rc = 2;
    if (cmd == "trace") rc = Trace(o);
    else if (cmd == "run") rc = Run(o);
    else std::fprintf(stderr, "Unbekannter Befehl %s\n", cmd.c_str());
    Jobs::Shutdown();
    return rc;
}
