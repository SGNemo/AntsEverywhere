// antsim: Kommandozeilen-Werkzeug für den C++-Kern (ohne Engine).
//   antsim trace [--small] [--seed N] [--ticks T] [--every K] [--set name=wert]...
//        Prüfsumme jedes Zustands-Arrays alle K Ticks – gleiche Ausgabe wie "colonylab trace" (C#).
//   antsim run [--small] [--seed N] [--hours H] [--set name=wert]... [--profile] [--serial]
//        Simuliert H Stunden und gibt Tempo und Endprüfsumme (wie ColonyLab "Prüfsumme") aus.
//   antsim bodies [--small] [--seed N] [--minutes M] [--frames F] [--fps R] [--speed X] [--focus R] [--old] [--set ...]
//        Rechnet M Minuten vor, dann F Körper-Frames (R Bilder/s, X-fach Zeitraffer) und misst, wie weit die
//        gezeichneten Körper in Sand/Glas, in Brut und ineinander stecken, und die Rechenzeit je Frame.
//        --old = Vergleich mit dem alten Stand (Kasten-Abstand, keine Kapsel-Kollision).
//   antsim hygiene|alarm|sporen|stoerung|pflege [--hours H] [--seed N] [--set name=wert]...
//        Messläufe zu Hygiene (Toiletten, Tote, Abfall, Sporen) und Alarm (Störung, Fremde).
//   antsim schlauch [--small] [--seed N] [--hours H] [--winter] [--set ...]   zweites Terrarium mit Schlauch: anstecken, hin und zurück
//   antsim habitat [--small] [--set ...]   prüft die feste Umgebung: Karte, Tagesgang, Läuse, Vorräte, Eingriffe
//   antsim verkehr [--seed N] [--hours H] [--set ...]
//        Verkehr im Gang und Tempo nach Wärme: Anteil der Ameisen im Nest, die in einem überfüllten Gangstück stehen,
//        mittlere Belegung je Kapazität, Tempo-Faktor nach Temperatur (Vergleich: --set motion.traffic=0).
//   antsim ernaehrung [--seed N] [--hours H] [--old] [--set ...]
//        Energiebilanz je Tier (Studien-Dokument): Verbrauch J/Kolonietag je Rolle, Fett, Wasser, Kropf, Eiweiß,
//        Larven-Futterstand, Trinken/Melken/Beute. --old = Hungerprobe: Halter nimmt Zucker, Beute und Läuse weg.
//   antsim gleich [--seed N] [--hours H] [--serial] [--set ...]
//        Reproduzierbarkeit: zwei Welten mit gleichem Seed im Gleichschritt; meldet den ersten Zeitpunkt, an dem sich
//        Zustands-Felder unterscheiden, und welche. --serial: die zweite Welt rechnet ohne Parallelität.
//   antsim aufgaben [--seed N] [--hours H] [--set ...]
//   antsim aktiv | aktiv-weg | aktiv-futter [--seed N] [--hours H] [--set ...]   (Verlauf, Tag/Nacht, Fleiß je Tier; cli/activity.cpp)
//        Aufgabenwahl: Zeitanteil je Aufgabe und Rolle, Larvenhunger, Kälteverhalten (cli/tasks.cpp).
//   antsim klima [--seed N] [--hours H] [--set ...]
//        Wärme und Feuchte: Spanne der Kammern je Tageszeit, Lage der Brut, Umzüge, Bodenprofil (cli/klima.cpp).
//   antsim kaefer [--seed N] [--hours H]   Marienkäfer an den Läusen: 25 nacheinander, angegriffen? wie lange? Läuse mit und ohne Ameisen (cli/beetle.cpp)
//   antsim bach [--seed N] [--hours H]     Bach mit Wasserfall (streamOn): Karte, Gefälle, Trinken am Ufer, Treiben, Nest trocken (cli/bach.cpp)
//   antsim beute [--seed N] [--minutes M]   Futtertiere: Stecken sie im Boden oder ineinander, liegt der Mehlwurm gestreckt? (cli/prey.cpp)
//   antsim belastung [--runden N] [--seed N] [--set ...]                              (Dauertest gegen Abstürze)
//   antsim spielstand [--small] [--seed N] [--hours H] [--out DATEI] [--set ...]
//        Speichert nach H Stunden, lädt in eine frische Welt und prüft, dass beide bitgleich weiterlaufen.
//        --datei DATEI: lädt einen (älteren) Spielstand und rechnet H Stunden weiter (cli/spielstand.cpp)
//   antsim params   alle einstellbaren Werte mit Standard
#include "antsim/SimWorld.h"
#include "antsim/Habitat.h"
#include "antsim/SettingsTable.h"
#include "antsim/AntRig.h"
#include "antsim/SoilSdf.h"
#include "Abnahme.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <algorithm>

using namespace AntSim;

void YearStatus(AntSim::SimWorld& w); // cli/year.cpp
int HabitatCheck(SoilSettings& soil, AntSettings& ants, MotionSettings& motion, uint seed); // habitat.cpp


namespace
{
    struct Options
    {
        bool small = false, profile = false, serial = false, old = false, noShapes = false, live = false, daughter = false, winter = false;
        int frames = 600;
        int rounds = 4; // antsim belastung: gespielte Kolonien
        double focus = 0.0;
        double fps = 60.0, speed = 1.0;
        uint seed = 1;
        long long ticks = 1000, every = 100;
        double hours = 1.0;
        double days = 365.0, saveDays = 5.0, attachDay = -1.0; // antsim dauerlauf
        std::string file, out;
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
            else if (a == "--old") o.old = true;
            else if (a == "--noshapes") o.noShapes = true;
            else if (a == "--live") o.live = true;
            else if (a == "--tochter") o.daughter = true;
            else if (a == "--winter") o.winter = true;
            else if (a == "--frames") o.frames = std::atoi(next());
            else if (a == "--focus") o.focus = std::atof(next());
            else if (a == "--runden") o.rounds = std::max(1, std::atoi(next()));
            else if (a == "--fps") o.fps = std::atof(next());
            else if (a == "--speed") o.speed = std::atof(next());
            else if (a == "--seed") o.seed = (uint)std::strtoul(next(), nullptr, 10);
            else if (a == "--ticks") o.ticks = std::atoll(next());
            else if (a == "--every") o.every = std::atoll(next());
            else if (a == "--hours") o.hours = std::atof(next());
            else if (a == "--tage") o.days = std::atof(next());
            else if (a == "--speichern") o.saveDays = std::atof(next());
            else if (a == "--anstecken") o.attachDay = std::atof(next());
            else if (a == "--minutes") o.hours = std::atof(next()) / 60.0;
            else if (a == "--datei") o.file = next();
            else if (a == "--out") o.out = next();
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

    /// Zwei Welten mit gleichem Seed im Gleichschritt: erster Unterschied in den Zustands-Feldern (alle 10 s geprüft).
    int Gleich(const Options& o)
    {
        Settings s1, s2;
        if (!MakeSettings(o, s1) || !MakeSettings(o, s2)) return 2;
        SimWorld A, B;
        A.Init(&s1.soil, &s1.ants, o.seed, &s1.motion);
        B.Init(&s2.soil, &s2.ants, o.seed, &s2.motion);
        long long total = (long long)(o.hours * 3600.0 / SimWorld::TickSeconds + 0.5);
        const bool parallel = true; // erste Welt immer parallel (wie im Spiel)
        std::string diff;
        auto cmp = [&](const char* name, const void* a, const void* b, size_t bytes, size_t elem) {
            if (std::memcmp(a, b, bytes) == 0) return;
            const char* x = (const char*)a; const char* y = (const char*)b;
            size_t i = 0; while (i < bytes && x[i] == y[i]) i++;
            char buf[96]; std::snprintf(buf, sizeof buf, " %s[%zu]", name, i / elem); diff += buf;
        };
#define GLEICH_ARR(n, a, b) if (a.IsCreated() && b.IsCreated() && a.Length() == b.Length()) cmp(n, a.data, b.data, sizeof(a[0]) * (size_t)a.Length(), sizeof(a[0]))
        for (long long done = 0; done < total;)
        {
            int n = (int)(20 < total - done ? 20 : total - done);
            Jobs::Parallel = parallel; A.Step(n);
            Jobs::Parallel = parallel && !o.serial; B.Step(n);
            Jobs::Parallel = parallel;
            done += n;
            if (done % 200 != 0 && done < total) continue;
            diff.clear();
            GLEICH_ARR("Soil.Cells", A.Soil.Cells, B.Soil.Cells); GLEICH_ARR("Soil.Moisture", A.Soil.Moisture, B.Soil.Moisture);
            GLEICH_ARR("Soil.Fill", A.Soil.Fill, B.Soil.Fill);
            for (int i = 0; i < A.Ants.Ants.Length(); i++)
            {
                const Ant& x = A.Ants.Ants[i]; const Ant& y = B.Ants.Ants[i];
                if (std::memcmp(&x.cell, &y.cell, sizeof x.cell) || x.state != y.state || std::memcmp(&x.progress, &y.progress, 4) ||
                    std::memcmp(&x.heading, &y.heading, sizeof x.heading) || std::memcmp(&x.age, &y.age, 4))
                { diff += " Ants[" + std::to_string(i) + "]"; break; }
            }
            GLEICH_ARR("DigPher", A.Ants.DigPher, B.Ants.DigPher); GLEICH_ARR("TrailPher", A.Ants.TrailPher, B.Ants.TrailPher);
            GLEICH_ARR("BuildPher", A.Ants.BuildPher, B.Ants.BuildPher); GLEICH_ARR("PherBlocks", A.Ants.PherBlocks, B.Ants.PherBlocks);
            GLEICH_ARR("Chambers", A.Ants.Chambers, B.Ants.Chambers); GLEICH_ARR("DistOut", A.Ants.DistOut, B.Ants.DistOut);
            GLEICH_ARR("DistRest", A.Ants.DistRest, B.Ants.DistRest); GLEICH_ARR("DistBrood", A.Ants.DistBrood, B.Ants.DistBrood);
            GLEICH_ARR("ExitMark", A.Ants.ExitMark, B.Ants.ExitMark); GLEICH_ARR("Crowd", A.Ants.Crowd, B.Ants.Crowd);
            GLEICH_ARR("FoodTrail", A.Ants.FoodTrail, B.Ants.FoodTrail); GLEICH_ARR("Recruit", A.Ants.Recruit, B.Ants.Recruit);
            GLEICH_ARR("TaskStim", A.Ants.TaskStim, B.Ants.TaskStim); GLEICH_ARR("Stats", A.Ants.Stats, B.Ants.Stats);
            GLEICH_ARR("CarryLoads", A.Ants.CarryLoads, B.Ants.CarryLoads); GLEICH_ARR("Huddle", A.Ants.Huddle, B.Ants.Huddle);
            GLEICH_ARR("GaitSpeed", A.Ants.GaitSpeed, B.Ants.GaitSpeed);
            if (!diff.empty())
            {
                std::printf("Erster Unterschied bei Tick %lld (%.3f h):%s\n", done, done * SimWorld::TickSeconds / 3600.0, diff.c_str());
                return 1;
            }
            if (done % 72000 == 0) { std::fprintf(stderr, "  gleich bis %.1f h\n", done * SimWorld::TickSeconds / 3600.0); }
        }
#undef GLEICH_ARR
        std::printf("Gleich über %.2f h (Seed %u%s)\n", o.hours, o.seed, o.serial ? ", zweite Welt ohne Parallelität" : "");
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
        // Eingeschlossene (kein Weg nach draußen): Anteil über die Zeit und längste Dauer je Ameise
        double buildShare = 0, digShare = 0; int depth7 = 0;
        double trapSum = 0, trapMax = 0, trapN = 0, trapLong = 0, waitSum = 0, outSum = 0, overSum = 0, placeSum = 0;
        std::vector<double> trapFor(w.Ants.Ants.Length(), 0.0);
        for (long long done = 0; done < total;)
        {
            int n = (int)(chunk < total - done ? chunk : total - done);
            w.Step(n);
            done += n;
            int inTrap = 0;
            for (int i = 1; i < w.Ants.Ants.Length() && i < (int)trapFor.size(); i++)
            {
                const Ant& a = w.Ants.Ants[i];
                bool t = a.state != AntState::Unborn && w.Soil.Grid.InBounds(a.cell) && w.Ants.DistOut[w.Soil.Grid.Index(a.cell)] == AntSystem::Far &&
                         !AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell);
                trapFor[i] = t ? trapFor[i] + n * SimWorld::TickSeconds : 0.0;
                trapLong = std::max(trapLong, trapFor[i]);
                if (trapFor[i] > 60.0) inTrap++;
            }
            if (w.Ants.TaskCount.IsCreated())
            {
                int alive = 0;
                for (int t = 0; t < Task::Count; t++) alive += w.Ants.TaskCount[t];
                buildShare += alive > 0 ? (double)w.Ants.TaskCount[Task::Build] / alive : 0.0;
                digShare += alive > 0 ? (double)(w.Ants.TaskCount[Task::Dig] + w.Ants.TaskCount[Task::Haul]) / alive : 0.0;
            }
            double day = w.Clock.day;
            if (day <= 7.0) depth7 = w.Ants.Stats[AntStat::MaxDepth];
            waitSum += w.Ants.Stats[AntStat::RestWaiting]; outSum += w.Ants.Stats[AntStat::Outside]; overSum += w.Ants.Stats[AntStat::RestOver]; placeSum += w.Ants.Stats[AntStat::RestPlaces];
            trapSum += inTrap; trapN++; trapMax = std::max(trapMax, (double)inTrap);
            if (done >= next)
            {
                std::fprintf(stderr, "  %6.2f h  (%.1f s)\n", w.SimulatedSeconds() / 3600.0, (Jobs::NowMs() - t0) / 1000.0);
                YearStatus(w);
                next += (long long)(600.0 / SimWorld::TickSeconds);
            }
        }
        double secs = (Jobs::NowMs() - t0) / 1000.0;
        std::printf("Simuliert %.2f h in %.1f s (Seed %u)\n", w.SimulatedSeconds() / 3600.0, secs, o.seed);
        float cellMm = w.Soil.Grid.cell * 10.0f;
        std::printf("Nesttiefe: %.0f mm nach 7 Tagen, %.0f mm am Ende; Nest %.0f mm³; Aufgabe Graben %.2f %%, Bauen %.2f %% der Tiere\n", depth7 * cellMm, w.Ants.Stats[AntStat::MaxDepth] * cellMm,
                    w.Ants.Stats[AntStat::NestVolume] * cellMm * cellMm * cellMm, trapN > 0 ? 100.0 * digShare / trapN : 0.0, trapN > 0 ? 100.0 * buildShare / trapN : 0.0);
        {
            // Nesteingänge: getrennte Schächte, die 5 mm unter der alten Oberfläche mit dem Nest verbunden sind (Weg hinaus bekannt)
            const GridInfo& g = w.Soil.Grid;
            std::vector<int> seen((size_t)(g.size.x * g.size.z), 0), stack;
            auto open = [&](int x, int z)
            {
                if (x < 0 || z < 0 || x >= g.size.x || z >= g.size.z) return false;
                int y = w.Soil.InitialHeight[x + z * g.size.x] - (int)std::lround(5.0f / cellMm);
                int c = y >= 0 && y < g.size.y ? g.Index(int3(x, y, z)) : -1;
                return c >= 0 && w.Soil.Cells[c] == CellType::Air && w.Ants.DistOut[c] != AntSystem::Far;
            };
            // Nest je 10 mm Tiefe: Hohlraum in mm³
            std::vector<int> deep(40, 0);
            for (int i = 0; i < w.Ants.DistOut.Length(); i++)
            {
                if (w.Ants.DistOut[i] == AntSystem::Far || w.Soil.Cells[i] != CellType::Air) continue;
                int3 q = g.Coord(i);
                int d = w.Soil.InitialHeight[q.x + q.z * g.size.x] - 1 - q.y;
                if (d >= 0) deep[(size_t)std::min(39, (int)(d * cellMm / 10.0f))]++;
            }
            while (deep.size() > 1 && deep.back() == 0) deep.pop_back();
            std::printf("Hohlraum je 10 mm Tiefe (mm³):");
            for (int v : deep) std::printf(" %.0f", v * cellMm * cellMm * cellMm);
            std::printf("\n");
            int doors = 0;
            for (int z = 0; z < g.size.z; z++)
            for (int x = 0; x < g.size.x; x++)
            {
                if (seen[(size_t)(x + z * g.size.x)] || !open(x, z)) continue;
                int cells = 0;
                stack.assign(1, x + z * g.size.x); seen[(size_t)stack[0]] = 1;
                while (!stack.empty())
                {
                    int k = stack.back(); stack.pop_back(); cells++;
                    for (int d = 0; d < 9; d++)
                    {
                        int nx = k % g.size.x + d % 3 - 1, nz = k / g.size.x + d / 3 - 1;
                        if (!open(nx, nz) || seen[(size_t)(nx + nz * g.size.x)]) continue;
                        seen[(size_t)(nx + nz * g.size.x)] = 1; stack.push_back(nx + nz * g.size.x);
                    }
                }
                if (cells >= 2) doors++;
            }
            std::printf("Schächte 5 mm unter der Oberfläche: %d\n", doors);
        }
        {
            // Bauten über der alten Oberfläche: Dächer (Erde mit Luft darunter) und Säulen (frei stehend, ab Körperlänge 4 mm hoch)
            const GridInfo& g = w.Soil.Grid;
            auto solid = [&](int x, int y, int z) { return x >= 0 && z >= 0 && x < g.size.x && z < g.size.z && y >= 0 && y < g.size.y && w.Soil.Cells[g.Index(int3(x, y, z))] != CellType::Air; };
            int up = (int)std::lround(4.0f / cellMm), built = 0, roofs = 0, tops = 0, high = 0;
            std::vector<int2> pillars;
            for (int z = 0; z < g.size.z; z++)
            for (int x = 0; x < g.size.x; x++)
            {
                int h0 = w.Soil.InitialHeight[x + z * g.size.x];
                bool covered = false;
                for (int y = h0; y < g.size.y; y++)
                {
                    if (!solid(x, y, z)) continue;
                    built++; high = std::max(high, y + 1 - h0);
                    if (y > h0 && !solid(x, y - 1, z)) { roofs++; covered = true; }
                }
                tops += covered;
                // Säule: in 4 mm Höhe Erde, im Umkreis von 3 mm aber höchstens ein Viertel der Zellen
                if (!solid(x, h0 + up - 1, z)) continue;
                int near = 0, all = 0, r = (int)std::lround(3.0f / cellMm);
                for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) { if (dx * dx + dz * dz > r * r) continue; all++; near += solid(x + dx, h0 + up - 1, z + dz); }
                bool own = near * 4 <= all;
                for (const int2& q : pillars) if (std::abs(q.x - x) + std::abs(q.y - z) <= 2 * r) own = false;
                if (own) pillars.push_back(int2(x, z));
            }
            double gap = 0.0;
            for (size_t i = 0; i < pillars.size(); i++)
            {
                double best = 1e9;
                for (size_t k = 0; k < pillars.size(); k++) if (k != i) best = std::min(best, std::hypot((double)(pillars[i].x - pillars[k].x), (double)(pillars[i].y - pillars[k].y)));
                gap += pillars.size() > 1 ? best * cellMm / (double)pillars.size() : 0.0;
            }
            std::printf("Bauten über der Oberfläche: %d Zellen, bis %.0f mm hoch, %d Dachzellen über %d Spalten, %d Säulen (Abstand im Mittel %.0f mm)\n", built, high * cellMm, roofs, tops, (int)pillars.size(), gap);
        }
        if (trapN > 0)
            std::printf("Ruheplätze im Mittel: %.0f frei, %.0f Ruhende ohne Platz, davon warten %.0f draußen; draußen sind insgesamt %.0f\n",
                        placeSum / trapN, overSum / trapN, waitSum / trapN, outSum / trapN);
        {
            const auto& fs = w.Foraging.Stats;
            std::printf("Futtergänge: %d begonnen (%d nach Spur, %d nach Gedächtnis, %d suchend), Besuche: %d Zucker, %d Pflanze, %d Eiweiß, %d Wasser; %d ohne Fund\n", fs[ForageStat::Trips],
                        fs[ForageStat::StartTrail], fs[ForageStat::StartMemory], fs[ForageStat::StartSearch],
                        fs[ForageStat::Visits] - fs[ForageStat::VisitWater] - fs[ForageStat::VisitProtein] - fs[ForageStat::VisitPlant], fs[ForageStat::VisitPlant],
                        fs[ForageStat::VisitProtein], fs[ForageStat::VisitWater], fs[ForageStat::Failed]);
        }
        std::printf("Eingeschlossen (über 1 min ohne Weg hinaus): im Mittel %.1f, höchstens %.0f, am Ende %d, längste Dauer %.0f min\n",
                    trapN > 0 ? trapSum / trapN : 0.0, trapMax, w.Ants.Stats[AntStat::Trapped], trapLong / 60.0);
        if (w.Habitat.On)
        {
            const auto& hs = w.Habitat.Stats;
            std::printf("Umgebung: %d Entnahmen, %d Trinkvorgänge, %d Läuse, %d betastet, %d Beutestücke, %d Körner weggewischt\n", hs[HabitatStat::Drinks],
                        w.Motion.Food.Stats[FoodStat::Drinks], w.Habitat.AphidCount(), hs[HabitatStat::Taps], hs[HabitatStat::PreyCuts], hs[HabitatStat::GrainsWiped]);
            std::printf("Erdmantel am Stängel: %.0f %% fertig, untere 5 mm %.0f %%\n", 100.0f * w.Habitat.MantleShare(w.Soil, false), 100.0f * w.Habitat.MantleShare(w.Soil, true));
            std::printf("Jagd: %d Fangversuche, %d losgerissen, %d getötet, %d neu gekommen; Eiweißhunger zuletzt %.2f\n", hs[HabitatStat::PreyTries], hs[HabitatStat::PreyEscapes], hs[HabitatStat::PreyKills], hs[HabitatStat::Refills], w.Habitat.PreyWanted);
            double wet = 0; float dry = 1; int nw = 0;
            for (int i = 1; i < w.Bio.Length(); i++)
                if (w.Ants.Ants[i].state != AntState::Unborn) { wet += w.Bio[i].water; dry = math::min(dry, w.Bio[i].water); nw++; }
            std::printf("Besuche: Zuckerschale %d, zweite %d, Wasserschale %d; Läuse gefressen %d, Wachen an den Läusen %d; Wasserstand Mittel %.2f, kleinster %.2f\n",
                        hs[HabitatStat::SugarVisits], hs[HabitatStat::Sugar2Visits], hs[HabitatStat::WaterVisits], hs[HabitatStat::AphidsEaten],
                        hs[HabitatStat::GuardShifts], nw > 0 ? wet / nw : 0.0, dry);
        }
        if (w.Habitat.On)
        {
            const auto& hs = w.Habitat.Stats;
            if (w.Year.LarvaeEaten > 0) std::printf("Ausgehungerte Larven gefressen: %d\n", w.Year.LarvaeEaten);
            std::printf("Marienkäfer: %d gelandet, %d angegriffen (%d s gebissen), %d Läuse gefressen\n", hs[HabitatStat::BeetleVisits], hs[HabitatStat::BeetleAttacked], hs[HabitatStat::BeetleContact], hs[HabitatStat::BeetleAte]);
        }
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

    /// Verkehr im Gang: wie voll sind die Gangstücke, in denen Ameisen im Nest stehen (Kapazität wie in Traffic.h).
    int Verkehr(const Options& o)
    {
        Settings s;
        if (!MakeSettings(o, s)) return 2;
        SimWorld w;
        w.Init(&s.soil, &s.ants, o.seed, &s.motion);
        TrafficGrid tg;
        tg.Init(w.Soil.Grid);
        std::vector<int> cnt(tg.Count(), 0);
        long long total = (long long)(o.hours * 3600.0 / SimWorld::TickSeconds + 0.5);
        long long every = (long long)(60.0 / SimWorld::TickSeconds);
        double outside = 0, atWall = 0, vIn = 0, vOut = 0; int vInN = 0, vOutN = 0;
        double vSlope[5] = {}; int vSlopeN[5] = {}; // Tempo je Neigung: 0–10, 10–30, 30–50, über 50°, senkrecht im engen Gang
        double samples = 0, over = 0, ratio = 0, tunnel = 0, tf = 0, tfN = 0, tMin = 1e9, tMax = -1e9;
        const GridInfo& g = w.Soil.Grid;
        TrafficParams tp;
        tp.laneAir = s.motion.laneAir;
        MotionParams mp = MotionParams::From(&s.motion);
        // Draußen ohne Aufgabe (Heimweg nach dem Ablegen, nach erfolgloser Suche): Dauer je Ausflug, in 1-s-Schritten
        std::vector<float> idleT(w.Ants.Ants.Length(), 0.0f);
        std::vector<float> idleDone;
        int idleOpenLong = 0;
        auto idleOut = [&](int i) {
            const Ant& a = w.Ants.Ants[i];
            if (a.state != AntState::Explore && a.state != AntState::Rest) return false;
            if (w.Ants.TaskState.Length() > i && w.Ants.TaskState[i].task != Task::Rest) return false;
            return AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell);
        };
        for (long long done = 0; done < total; done += every)
        {
            for (long long k = 0; k < std::min(every, total - done); k += 20)
            {
                w.Step((int)std::min<long long>(20, std::min(every, total - done) - k));
                float dts = 20.0f * (float)SimWorld::TickSeconds;
                for (int i = 0; i < (int)idleT.size(); i++)
                {
                    if (idleOut(i)) idleT[i] += dts;
                    else if (idleT[i] > 0.0f) { idleDone.push_back(idleT[i]); idleT[i] = 0.0f; }
                }
            }
            std::fill(cnt.begin(), cnt.end(), 0);
            const NativeArray<Ant>& ants = w.Ants.Ants;
            for (int i = 0; i < ants.Length(); i++) if (ants[i].state != AntState::Unborn) cnt[tg.Index(ants[i].cell)]++;
            for (int i = 0; i < ants.Length(); i++)
            {
                const Ant& a = ants[i];
                if (a.state == AntState::Unborn || a.state == AntState::Queen) continue;
                float t = w.Habitat.TemperatureAt(w, a.cell);
                tf += MotionParams::TempFactor(mp, t); tfN++;
                tMin = std::min(tMin, (double)t); tMax = std::max(tMax, (double)t);
                if (a.state == AntState::Rest) continue;
                bool outNow = a.cell.y >= w.Soil.HeightMap[g.Column(a.cell)] - 1;
                if (w.Motion.Speed.Length() > i && w.Motion.Speed[i] > 0.05f) // Lauftempo (laufende Tiere, ohne Sammel-Faktor)
                {
                    double v = 10.0 * s.ants.antSpeed * a.pace * w.Motion.Speed[i];
                    if (outNow) { vOut += v; vOutN++; } else { vIn += v; vInN++; }
                    if (AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell))
                    {
                        // Faktor von 1 (eben) bis 0 (ab 60°); 2 = abgestützt im engen Gang
                        float f = Slope::Factor(g, w.Soil.Cells, w.Soil.HeightMap, a.cell, true, 0.0f, 2.0f);
                        int k = f > 1.0f ? 4 : f > 0.834f ? 0 : f > 0.5f ? 1 : f > 0.167f ? 2 : 3;
                        vSlope[k] += v; vSlopeN[k]++;
                    }
                }
                if (outNow)
                {
                    outside++;
                    if (TrafficParams::AtWall(g, w.Soil.Cells, a.cell)) atWall++;
                    continue; // draußen
                }
                int open = 0;
                for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
                {
                    int3 n = a.cell + int3(dx, dy, dz);
                    if ((dx | dy | dz) == 0) continue;
                    if (g.InBounds(n) ? w.Soil.Cells[g.Index(n)] == CellType::Air : n.y >= 0) open++;
                }
                float cap = std::max(1.0f, (open + 1.0f) / std::max(0.5f, tp.laneAir));
                int occ = cnt[tg.Index(a.cell)];
                samples++;
                if (open < 24) tunnel++;
                if (occ > cap + 0.01f) over++;
                ratio += occ / cap;
            }
        }
        std::printf("Verkehr %.2f h, Seed %u, traffic=%d\n", w.SimulatedSeconds() / 3600.0, o.seed, s.motion.traffic ? 1 : 0);
        std::printf("  Ameisen-Proben im Nest (laufend): %.0f, davon im engen Gang %.0f %%\n", samples, 100.0 * tunnel / std::max(1.0, samples));
        std::printf("  in überfülltem Gangstück: %.1f %%   mittlere Belegung/Kapazität: %.2f\n", 100.0 * over / std::max(1.0, samples), ratio / std::max(1.0, samples));
        std::printf("  draußen an einer Wand: %.0f %% von %.0f Proben (Doc: einzeln 66 %%)\n", 100.0 * atWall / std::max(1.0, outside), outside);
        std::printf("  Temperatur %.1f–%.1f °C, mittlerer Tempo-Faktor %.2f\n", tMin, tMax, tf / std::max(1.0, tfN));
        for (float t : idleT) if (t > 600.0f) idleOpenLong++;
        std::sort(idleDone.begin(), idleDone.end());
        auto q = [&](double f) { return idleDone.empty() ? 0.0 : (double)idleDone[(size_t)(f * (idleDone.size() - 1))]; };
        int over5 = 0; double sumT = 0; for (float t : idleDone) { if (t > 300.0f) over5++; sumT += t; }
        std::printf("  draußen ohne Aufgabe: %zu Ausflüge, Median %.0f s, 90 %% %.0f s, längster %.0f s, über 5 min %d (Zeitanteil %.0f %%), am Ende noch über 10 min draußen %d\n",
                    idleDone.size(), q(0.5), q(0.9), q(1.0), over5, 100.0 * [&]{ double l = 0; for (float t : idleDone) if (t > 300.0f) l += t; return sumT > 0 ? l / sumT : 0.0; }(), idleOpenLong);
        std::printf("  Lauftempo im Gang %.1f mm/s (%d Proben, Doc ruhig 7–8), draußen %.1f mm/s (%d Proben)\n", vIn / std::max(1, vInN), vInN, vOut / std::max(1, vOutN), vOutN);
        std::printf("  Tempo draußen je Neigung (mm/s, Proben): 0–10° %.1f (%d), 10–30° %.1f (%d), 30–50° %.1f (%d), über 50° %.1f (%d), eng abgestützt %.1f (%d)\n",
                    vSlope[0] / std::max(1, vSlopeN[0]), vSlopeN[0], vSlope[1] / std::max(1, vSlopeN[1]), vSlopeN[1], vSlope[2] / std::max(1, vSlopeN[2]), vSlopeN[2],
                    vSlope[3] / std::max(1, vSlopeN[3]), vSlopeN[3], vSlope[4] / std::max(1, vSlopeN[4]), vSlopeN[4]);
        const Encounters& tap = w.Motion.Taps;
        for (int k = 0; k < 2; k++)
            std::printf("  Begegnungen %s: %lld, davon mit Kontakt %.0f %% (Doc %d %%)\n", k ? "ab 10 mm Breite" : "bis 3 mm Breite", tap.Met[k], 100.0 * tap.Touched[k] / std::max(1LL, tap.Met[k]), k ? 36 : 68);
        std::printf("Prüfsumme %016llX\n", StateHash(w));
        return 0;
    }

    /// Energiebilanz je Tier: Mittelwerte je Rolle, Verbrauch, Futterwege. --old = Hungerprobe (kein Futter).
    int Ernaehrung(const Options& o)
    {
        Settings s;
        if (!MakeSettings(o, s)) return 2;
        SimWorld w;
        w.Init(&s.soil, &s.ants, o.seed, &s.motion);
        bool hunger = o.old;
        if (hunger)
        {
            w.Habitat.Keeper(KeeperAction::Endless, 0.0f);
            w.Habitat.Keeper(KeeperAction::Sugar, -1.0f);
            w.Habitat.Keeper(KeeperAction::Insect, -1.0f);
            w.Habitat.Keeper(KeeperAction::Aphids, 0.0f);
        }
        long long total = (long long)(o.hours * 3600.0 / SimWorld::TickSeconds + 0.5);
        long long every = (long long)(300.0 / SimWorld::TickSeconds);
        const FoodSettings& fs = s.motion.food;
        auto energy = [&](int i) {
            const AntFood& f = w.Motion.Food.Food[i];
            float m = w.Motion.Food.CropMolar.Length() > i ? w.Motion.Food.CropMolar[i] : 1.0f;
            return (double)w.Bio[i].fat + (double)f.crop * fs.sugarEnergy * m * w.Clock.book;
        };
        w.Step(1); // legt die Ernährung an
        int n = w.Ants.Ants.Length();
        std::vector<double> e0(n, 0.0);
        std::vector<int> st0(n, -1);
        double pupaTotal = 0;
        double day0 = w.Clock.day;
        for (int i = 0; i < n; i++) e0[i] = energy(i);
        std::printf("Ernährung, Seed %u, Z = %.0f, book = %.1f, %s\n", o.seed, s.ants.colony.timeLapse, w.Clock.book, hunger ? "Hungerprobe (kein Zucker, keine Beute, keine Läuse)" : "Futter reichlich");
        std::printf("%7s %6s | %5s %5s %5s | %5s %5s %5s %5s | %5s %5s %5s | %6s %6s | %5s %4s %4s\n", "h", "Tage", "nInn", "nSam", "Lar",
                    "FettI", "FettS", "Wass", "rF", "Kropf", "Sätt", "Eiw", "LarvF", "Trink", "Diät", "tHu", "tDu");
        for (long long done = 0; done < total; done += every)
        {
            if (hunger) w.Habitat.Keeper(KeeperAction::Water, 1.0f); // Hungerprobe: Wasser bleibt voll (Studien-Dokument: nur Futter fehlt)
            w.Step((int)std::min(every, total - done));
            double sum[2] = {0, 0}, fat[2] = {0, 0}, hum = 0, pupaSips = 0, water = 0, crop = 0, res = 0, prot = 0; int cnt[2] = {0, 0}, all = 0;
            for (int i = 0; i < n; i++)
            {
                const Ant& a = w.Ants.Ants[i];
                if (a.state == AntState::Unborn || a.state == AntState::Queen) continue;
                int r = a.state == AntState::Forage || w.Bio[i].trips > 0.0f ? 1 : 0;
                cnt[r]++; fat[r] += w.Bio[i].fat; all++;
                if (r == 0) hum += w.Habitat.HumidityAt(w, a.cell, false);
                if (w.Motion.Food.Food[i].role == FoodRole::PupaFluid) pupaSips++;
                water += w.Bio[i].water; crop += w.Motion.Food.Food[i].crop; res += w.Motion.Food.Food[i].reserve;
                prot += w.Motion.Food.Protein.Length() > i ? w.Motion.Food.Protein[i] : 0.0f;
            }
            double lf = 0; int nl = 0;
            for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
                if (w.Ants.BroodItems[b].stage == Brood::Larva) { lf += w.Motion.Food.LarvaFood[b]; nl++; }
            std::printf("%7.2f %6.2f | %5d %5d %5d | %5.2f %5.2f %5.2f %5.2f | %5.2f %5.2f %5.3f | %6.2f %6d | %5.2f %4d %4d\n", w.SimulatedSeconds() / 3600.0, w.Clock.day - day0,
                        cnt[0], cnt[1], nl, cnt[0] ? fat[0] / cnt[0] : 0.0, cnt[1] ? fat[1] / cnt[1] : 0.0, all ? water / all : 0.0, cnt[0] ? hum / cnt[0] : 0.0,
                        all ? crop / all : 0.0, all ? res / all : 0.0, all ? prot / all : 0.0, nl ? lf / nl : 0.0, w.Motion.Food.Stats[FoodStat::Drinks], w.Year.DietRatio, w.Year.DeadHunger, w.Year.DeadThirst);
            (void)sum;
            pupaTotal += pupaSips;
            if (std::getenv("ANTSIM_OUTSTATES"))
            {
                int st[8] = {0}, task[32] = {0};
                for (int i = 0; i < n; i++)
                {
                    const Ant& a = w.Ants.Ants[i];
                    if (a.state == AntState::Unborn || a.state == AntState::Queen || !AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell)) continue;
                    st[a.state & 7]++;
                    if (w.Ants.TaskState.Length() > i) task[w.Ants.TaskState[i].task & 31]++;
                }
                static std::vector<int> streak; streak.resize(n, 0);
                int longE = 0, maxS = 0;
                for (int i = 0; i < n; i++)
                {
                    const Ant& a = w.Ants.Ants[i];
                    bool e = a.state == AntState::Explore && AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell);
                    streak[i] = e ? streak[i] + 1 : 0;
                    if (streak[i] >= 2) longE++;
                    maxS = std::max(maxS, streak[i]);
                }
                std::printf("        E draußen seit >=2 Proben: %d (längste %d Proben à 5 min)\n", longE, maxS);
                std::printf("        draußen nach Zustand E%d C%d R%d F%d B%d L%d | Aufgabe", st[0], st[1], st[3], st[5], st[6], st[7]);
                for (int t = 0; t < 32; t++) if (task[t]) std::printf(" %d:%d", t, task[t]);
                std::printf("\n");
            }
        }
        // Verbrauch je Tier und Kolonietag (nur in der Hungerprobe eindeutig: kein Zufluss)
        double days = std::max(1e-6, w.Clock.day - day0);
        double use[2] = {0, 0}; int un[2] = {0, 0};
        for (int i = 0; i < n; i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn || a.state == AntState::Queen) continue;
            int r = a.state == AntState::Forage || w.Bio[i].trips > 0.0f ? 1 : 0;
            use[r] += (e0[i] - energy(i)) / days; un[r]++;
        }
        std::printf("Energie-Abnahme je Tier und Kolonietag: Innendienst %.2f J, Sammlerinnen %.2f J  (Doc: 0,4 / 0,65 J)\n",
                    un[0] ? use[0] / un[0] : 0.0, un[1] ? use[1] / un[1] : 0.0);
        std::printf("Habitat: Entnahmen %d, Läuse betastet %d, gefressen %d, Beute geholt %d\n", w.Habitat.Stats[HabitatStat::Drinks],
                    w.Habitat.Stats[HabitatStat::Taps], w.Habitat.Stats[HabitatStat::AphidsEaten], w.Habitat.Stats[HabitatStat::PreyCuts]);
        std::printf("Ammen an Puppen-Flüssigkeit (Summe der Stichproben): %.0f\n", pupaTotal);
        {
            const NativeArray<int>& st = w.Motion.Food.Stats;
            double d = std::max(1e-6, w.Clock.day - day0), bk = w.Clock.book;
            std::printf("Eiweiß je Kolonietag (mg, gebucht ×%.1f): ins Nest %.2f, an Larven %.2f (%d Fütterungen), an Königin %.2f, aus Puppen %.2f; im Nest jetzt %.2f mg bei Arbeiterinnen\n",
                        bk, st[FoodStat::ProteinIn] / 1000.0 * bk / d, st[FoodStat::ProteinLarva] / 1000.0 * bk / d, st[FoodStat::LarvaFeeds],
                        st[FoodStat::ProteinQueen] / 1000.0 * bk / d, st[FoodStat::ProteinPupa] / 1000.0 * bk / d,
                        [&]{ double t = 0; for (int i = 1; i < n; i++) if (w.Ants.Ants[i].state != AntState::Unborn) t += w.Motion.Food.Protein[i]; return t; }());
        }
        std::printf("Teilen %d, Larven gefüttert %d, Königin gefüttert %d\n", w.Motion.Food.Stats[FoodStat::Shares], w.Motion.Food.Stats[FoodStat::LarvaFeeds], w.Motion.Food.Stats[FoodStat::QueenFeeds]);
        std::printf("Prüfsumme %016llX\n", StateHash(w));
        return 0;
    }

    /// Eindringtiefen der gezeichneten Körper (cm) in einem Frame.
    struct Clip
    {
        int ants = 0, antHit = 0, soilHit = 0, broodHit = 0;
        double antSum = 0, soilSum = 0, broodSum = 0;
        float antMax = 0, soilMax = 0, broodMax = 0;
        int nearItem = 0, itemHit = 0; double itemSum = 0; float itemMax = 0;
        int nearDeco = 0, decoHit = 0; double decoSum = 0, decoGap = 0; float decoMax = 0;
    };

    void Measure(SimWorld& w, const SoilSdf& exact, Clip& c)
    {
        const float tol = 0.01f; // 0,1 mm: weniger sieht man nicht
        int n = w.Motion.Bodies.Length();
        std::vector<BodyPart> parts((size_t)n * 3);
        std::vector<int> valid((size_t)n, 0);
        for (int i = 0; i < n; i++)
        {
            const AntBody& b = w.Motion.Bodies[i];
            if (w.Ants.Ants[i].state == AntState::Unborn || b.init == 0) continue;
            valid[i] = 1;
            BodyParts::Of(b, w.Ants.Ants[i].state == AntState::Queen, &parts[(size_t)i * 3]);
        }
        // Brut wie gezeichnet
        int nb = w.Ants.BroodItems.Length();
        PartHashJob ph;
        ph.grid = w.Soil.Grid;
        ph.larvaSeconds = w.Ants.Settings->larvaSeconds;
        ph.bodies = w.Motion.Bodies; ph.ants = w.Ants.Ants; ph.brood = w.Ants.BroodItems;
        const int balls = nb * PartHashJob::BroodBalls; // je Stück mehrere Kugeln
        ph.broodSphere = NativeArray<float4>(std::max(balls, 1));
        ph.partA = NativeArray<float4>(n * 3); ph.partB = NativeArray<float4>(n * 3);
        int size = 1; while (size < 2 * (n * 3 + balls)) size <<= 1;
        ph.mask = size - 1;
        ph.start = NativeArray<int>(size + 2); ph.items = NativeArray<int>(n * 3 + balls + 1); ph.big = NativeArray<int>(n * 3 + 1); ph.sortedMid = NativeArray<float4>(n * 3 + balls + 1);
        ph.Execute();
        SoilField f; f.grid = w.Soil.Grid; f.cells = w.Soil.Cells; f.sdf = &exact;
        for (int i = 0; i < n; i++)
        {
            if (!valid[i]) continue;
            c.ants++;
            float worstA = 0, worstS = 0, worstB = 0;
            int partner = w.Motion.Food.Food.Length() > i ? w.Motion.Food.Food[i].partner : -1;
            for (int k = 0; k < 3; k++)
            {
                const BodyPart& p = parts[(size_t)i * 3 + k];
                for (int s = 0; s < 3; s++)
                {
                    float3 q = s == 0 ? p.Mid() : s == 1 ? p.a : p.b;
                    float3 nn;
                    worstS = std::max(worstS, p.r - f.Distance(q, nn));
                }
                for (int j = 0; j < n; j++)
                {
                    if (j == i || !valid[j]) continue;
                    if (math::distancesq(w.Motion.Bodies[j].thorax, w.Motion.Bodies[i].thorax) > 1.0f) continue;
                    bool pair = partner == j || (w.Motion.Food.Food.Length() > j && w.Motion.Food.Food[j].partner == i);
                    for (int l = 0; l < 3; l++)
                    {
                        if (pair && (k == 0 || l == 0)) continue;
                        const BodyPart& q = parts[(size_t)j * 3 + l];
                        float3 pa, pb;
                        float d = BodyParts::SegmentDistance(p.a, p.b, q.a, q.b, pa, pb);
                        worstA = std::max(worstA, p.r + q.r - d);
                    }
                }
                for (int bi = 0; bi < balls; bi++)
                {
                    float4 bs = ph.broodSphere[bi];
                    if (bs.w <= 0) continue;
                    float3 pa, pb;
                    float d = BodyParts::SegmentDistance(p.a, p.b, bs.xyz(), bs.xyz(), pa, pb);
                    worstB = std::max(worstB, p.r + bs.w - d);
                }
            }
            if (worstA > tol) { c.antHit++; c.antSum += worstA; } c.antMax = std::max(c.antMax, worstA);
            if (worstS > tol) { c.soilHit++; c.soilSum += worstS; } c.soilMax = std::max(c.soilMax, worstS);
            if (worstB > tol) { c.broodHit++; c.broodSum += worstB; } c.broodMax = std::max(c.broodMax, worstB);
        }
        // Teller, Schalen, Stängel in gezeichneter Form
        std::vector<SolidShape> shapes;
        w.Habitat.Shapes(shapes);
        const GridInfo& gi = w.Soil.Grid;
        for (int i = 0; i < n; i++)
        {
            if (!valid[i]) continue;
            float deep = 0; bool close = false;
            float decoDeep = -9.0f; bool onDeco = false; // Steine, Rinde, Zweige: größte Eindringtiefe, negativ = Luft darunter
            for (int k = 0; k < 3; k++)
                for (int t = 0; t <= 4; t++)
                {
                    const BodyPart& q = parts[(size_t)i * 3 + k];
                    float3 u = (math::lerp(q.a, q.b, 0.25f * t) - gi.origin) / gi.cell, nq;
                    for (const SolidShape& s : shapes)
                    {
                        float d = s.Distance(u, nq) * gi.cell;
                        if (d < 0.2f) close = true;
                        deep = std::max(deep, q.r - d);
                    }
                    for (const DecoBody& b : w.Habitat.DecoBodies)
                    {
                        float d;
                        if (!b.Distance(u, d, nq)) continue;
                        if (d * gi.cell < 0.1f) onDeco = true;
                        decoDeep = std::max(decoDeep, q.r - d * gi.cell);
                    }
                }
            if (onDeco)
            {
                c.nearDeco++;
                if (decoDeep > tol) { c.decoHit++; c.decoSum += decoDeep; }
                c.decoGap += std::max(0.0f, -decoDeep);
                c.decoMax = std::max(c.decoMax, decoDeep);
            }
            if (!close) continue;
            c.nearItem++;
            if (deep > tol) { c.itemHit++; c.itemSum += deep; }
            c.itemMax = std::max(c.itemMax, deep);
        }
        ph.broodSphere.Dispose(); ph.partA.Dispose(); ph.partB.Dispose(); ph.start.Dispose(); ph.items.Dispose(); ph.big.Dispose(); ph.sortedMid.Dispose();
    }

    int Bodies(const Options& o)
    {
        Settings s;
        if (!MakeSettings(o, s)) return 2;
        if (o.old) s.motion.collideIterations = 0;
        SimWorld w;
        w.Init(&s.soil, &s.ants, o.seed, &s.motion);
        w.Motion.UseSdf = !o.old;
        w.Motion.UseShapes = !o.noShapes;
        // --focus R: Kollision nur im Umkreis R (cm) um die Nest-Mitte unter der Oberfläche (wie eine nahe Kamera)
        {
            GridInfo g = w.Soil.Grid;
            w.Motion.CollideFocus = g.Center(int3(g.size.x / 2, w.Soil.SoilTop > 0 ? w.Soil.SoilTop - 10 : g.size.y / 2, 2));
            w.Motion.CollideRadius = (float)o.focus;
        }
        long long warm = (long long)(o.hours * 3600.0 / SimWorld::TickSeconds + 0.5);
        for (long long done = 0; done < warm;) { int k = (int)std::min<long long>(20, warm - done); w.Step(k); done += k; }
        Jobs::Profile = o.profile;
        AntRigSystem rig;
        double dtFrame = 1.0 / o.fps, simAcc = 0, msBodies = 0, msRig = 0, msMax = 0;
        Clip c;
        SoilSdf exact;
        int samples = 0;
        long long sdfChunks = 0;
        for (int fr = 0; fr < o.frames; fr++)
        {
            simAcc += dtFrame * o.speed;
            int ticks = (int)(simAcc / SimWorld::TickSeconds);
            if (ticks > 0) { w.Step(ticks); simAcc -= ticks * SimWorld::TickSeconds; }
            double t0 = Jobs::NowMs();
            w.Motion.ScheduleBodies((float)(dtFrame * o.speed), &w.Ants, &w.Soil);
            double t1 = Jobs::NowMs();
            rig.Ensure(w.Ants.Ants.Length());
            for (int i = 0; i < rig.Detail.Length(); i++) rig.Detail[i] = 1;
            rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
            double t2 = Jobs::NowMs();
            if (fr >= 30) sdfChunks += w.Motion.Sdf.updatedChunks;
            if (fr >= 30) { msBodies += t1 - t0; msRig += t2 - t1; msMax = std::max(msMax, t1 - t0); }
            if (fr >= 30 && fr % 30 == 0)
            {
                exact.Init(w.Soil); // genau die jetzige Oberfläche
                Measure(w, exact, c);
                samples++;
            }
        }
        int measured = std::max(1, o.frames - 30);
        int na = std::max(1, c.ants);
        std::printf("Körper %s, Seed %u, %d Ameisen im Mittel, %d Stichproben\n", o.old ? "ALT" : "NEU", o.seed, c.ants / std::max(1, samples), samples);
        std::printf("  in anderer Ameise:  %5.1f %% (mittel %.2f mm, max %.2f mm)\n", 100.0 * c.antHit / na, c.antHit ? 10.0 * c.antSum / c.antHit : 0.0, 10.0 * c.antMax);
        std::printf("  im Sand/Glas:       %5.1f %% (mittel %.2f mm, max %.2f mm)\n", 100.0 * c.soilHit / na, c.soilHit ? 10.0 * c.soilSum / c.soilHit : 0.0, 10.0 * c.soilMax);
        std::printf("  in Brut:            %5.1f %% (mittel %.2f mm, max %.2f mm)\n", 100.0 * c.broodHit / na, c.broodHit ? 10.0 * c.broodSum / c.broodHit : 0.0, 10.0 * c.broodMax);
        std::printf("  in Teller/Schale/Stängel: %d von %d nahen (mittel %.2f mm, max %.2f mm)\n", c.itemHit, c.nearItem, c.itemHit ? 10.0 * c.itemSum / c.itemHit : 0.0, 10.0 * c.itemMax);
        std::printf("  in Stein/Rinde/Zweig: %d von %d nahen (mittel %.2f mm, max %.2f mm), Luft darunter im Mittel %.2f mm\n", c.decoHit, c.nearDeco, c.decoHit ? 10.0 * c.decoSum / c.decoHit : 0.0, 10.0 * c.decoMax, c.nearDeco ? 10.0 * c.decoGap / c.nearDeco : 0.0);
        std::printf("  Zeit je Frame: Körper %.2f ms (max %.2f), Beine/Fühler (alle) %.2f ms\n", msBodies / measured, msMax, msRig / measured);
        if (o.profile) std::printf("  Abstandsfeld: %.2f Chunks je Frame neu (von %d)\n", (double)sdfChunks / measured, w.Soil.Grid.ChunkCount());
        if (o.profile)
            for (auto& kv : Jobs::Times())
                if (kv.first.find("Body") != std::string::npos || kv.first.find("Part") != std::string::npos || kv.first.find("Rig") != std::string::npos)
                    std::printf("  %-22s %8.3f ms je Aufruf\n", kv.first.c_str(), kv.second.first / std::max(1LL, kv.second.second));
        exact.Dispose();
        rig.Dispose();
        return 0;
    }
}

int HygieneMain(int argc, char** argv); // cli/HygieneLab.cpp
int AlarmMain(int argc, char** argv);
int SporeMain(int argc, char** argv);
int DisturbMain(int argc, char** argv);
int CareMain(int argc, char** argv);
int ForageMain(int argc, char** argv, int start); // cli/forage.cpp
int YearCommand(const AntSim::YearSettings& s, int seeds, int years); // cli/year.cpp
int ConnectCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours, bool winter);
int RoundCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours); // cli/round.cpp
int PreyCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours); // cli/prey.cpp
int BeetleCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours); // cli/beetle.cpp
int StreamCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours); // cli/bach.cpp
int TasksCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours); // cli/tasks.cpp
int ActivityCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours, int mode); // cli/activity.cpp
int ClimateCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours); // cli/klima.cpp
int YearDaughter(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed);
int YearLive(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed);
int FlowCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed, double hours); // cli/fluss.cpp
int SaveCommand(const AntSim::SoilSettings& soil, const AntSim::AntSettings& ants, const AntSim::MotionSettings& motion, uint seed, double hours, const std::string& file, const std::string& out); // cli/spielstand.cpp
int StressCommand(const AntSim::SoilSettings& soil, const AntSim::AntSettings& ants, const AntSim::MotionSettings& motion, uint seed, int rounds); // cli/belastung.cpp
int LongCommand(const AntSim::SoilSettings& soil, const AntSim::AntSettings& ants, const AntSim::MotionSettings& motion, uint seed, double days, double every, double attach, const std::string& out); // cli/dauerlauf.cpp
int StartCommand(AntSim::SoilSettings soil, AntSim::AntSettings ants, AntSim::MotionSettings motion, uint seed); // cli/start.cpp

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "antsim trace|run|bodies|forage|habitat|beute|kaefer|bach|jahr|start|spielstand|belastung|dauerlauf|abnahme|params [Optionen]  (siehe SimCore/README.md)\n");
        return 2;
    }
    std::string cmd = argv[1];
    Options o;
    if (cmd == "params") { Settings s; ListSettings(s.soil, s.ants, s.motion); return 0; }
    if (cmd == "pflege") { int r = CareMain(argc, argv); Jobs::Shutdown(); return r; }
    if (cmd == "hygiene" || cmd == "alarm" || cmd == "sporen" || cmd == "stoerung") { int r = cmd == "alarm" ? AlarmMain(argc, argv) : cmd == "sporen" ? SporeMain(argc, argv) : cmd == "stoerung" ? DisturbMain(argc, argv) : HygieneMain(argc, argv); Jobs::Shutdown(); return r; }
    if (cmd == "forage") return ForageMain(argc, argv, 2);
    if (cmd == "abnahme") { int r = Abnahme(argc, argv); Jobs::Shutdown(); return r; }
    if (!Parse(argc, argv, 2, o)) return 2;
    Jobs::Parallel = !o.serial;
    int rc = 2;
    if (cmd == "trace") rc = Trace(o);
    else if (cmd == "run") rc = Run(o);
    else if (cmd == "gleich") rc = Gleich(o);
    else if (cmd == "bodies") rc = Bodies(o);
    else if (cmd == "fluss") { Settings s; rc = !MakeSettings(o, s) ? 2 : FlowCommand(s.soil, s.ants, s.motion, o.seed, o.hours); }
    else if (cmd == "habitat") { Settings s; if (MakeSettings(o, s)) rc = HabitatCheck(s.soil, s.ants, s.motion, o.seed); }
    else if (cmd == "verkehr") rc = Verkehr(o);
    else if (cmd == "ernaehrung") rc = Ernaehrung(o);
    else if (cmd == "schlauch") { Settings s; rc = !MakeSettings(o, s) ? 2 : ConnectCommand(s.soil, s.ants, s.motion, o.seed, o.hours, o.winter); }
    else if (cmd == "kaefer") { Settings s; rc = !MakeSettings(o, s) ? 2 : BeetleCommand(s.soil, s.ants, s.motion, o.seed, o.hours); }
    else if (cmd == "bach") { Settings s; rc = !MakeSettings(o, s) ? 2 : StreamCommand(s.soil, s.ants, s.motion, o.seed, o.hours); }
    else if (cmd == "beute") { Settings s; rc = !MakeSettings(o, s) ? 2 : PreyCommand(s.soil, s.ants, s.motion, o.seed, o.hours); }
    else if (cmd == "aufgaben") { Settings s; rc = !MakeSettings(o, s) ? 2 : TasksCommand(s.soil, s.ants, s.motion, o.seed, o.hours); }
    else if (cmd == "aktiv" || cmd == "aktiv-weg" || cmd == "aktiv-futter") { Settings s; rc = !MakeSettings(o, s) ? 2 : ActivityCommand(s.soil, s.ants, s.motion, o.seed, o.hours, cmd == "aktiv-weg" ? 1 : cmd == "aktiv-futter" ? 2 : 0); }
    else if (cmd == "klima") { Settings s; rc = !MakeSettings(o, s) ? 2 : ClimateCommand(s.soil, s.ants, s.motion, o.seed, o.hours); }
    else if (cmd == "rund") { Settings s; s.soil.roundGlass = true; rc = !MakeSettings(o, s) ? 2 : RoundCommand(s.soil, s.ants, s.motion, o.seed, o.hours); }
    else if (cmd == "spielstand") { Settings s; rc = !MakeSettings(o, s) ? 2 : SaveCommand(s.soil, s.ants, s.motion, o.seed, o.hours, o.file, o.out); }
    else if (cmd == "belastung") { Settings s; rc = !MakeSettings(o, s) ? 2 : StressCommand(s.soil, s.ants, s.motion, o.seed, o.rounds); }
    else if (cmd == "dauerlauf") { Settings s; rc = !MakeSettings(o, s) ? 2 : LongCommand(s.soil, s.ants, s.motion, o.seed, o.days, o.saveDays, o.attachDay, o.out); }
    else if (cmd == "start") { Settings s; rc = !MakeSettings(o, s) ? 2 : StartCommand(s.soil, s.ants, s.motion, o.seed); }
    else if (cmd == "jahr") { Settings s; rc = !MakeSettings(o, s) ? 2 : o.daughter ? YearDaughter(s.soil, s.ants, s.motion, o.seed) : o.live ? YearLive(s.soil, s.ants, s.motion, o.seed) : YearCommand(s.ants.year, 40, 8); }
    else std::fprintf(stderr, "Unbekannter Befehl %s\n", cmd.c_str());
    Jobs::Shutdown();
    return rc;
}
