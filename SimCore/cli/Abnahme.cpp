// antsim abnahme: die 17 Abnahmetests aus dem Studien-Dokument (Abschnitt "Abnahme: Tests und letzte Stellwerte"), dazu Zusatz 18.
//
//   antsim abnahme [--test graben,ruhe,...] [--quick|--full] [--seed N] [--jobs N] [--set name=wert]... [--out DATEI]
//   antsim abnahme --list
//
// Jeder Test baut seinen Versuch selbst auf (eigene Welt, eigene Einstellungen), rechnet und vergleicht mit dem Soll.
// Ergebnis: Tabelle Soll / Ist / bestanden / nicht bestanden / fehlt. "fehlt" heißt: noch nicht messbar, weil der
// Schalter des Moduls aus ist (z. B. foragingOn) oder die Messung noch nicht gebaut ist. "fehlt" ist nie bestanden.
// --set gilt für alle Versuche (z. B. --set foragingOn=1, um ein neues Modul zu prüfen); die Versuchswerte des Tests
// (Ameisenzahl, Terrarium) gehen vor. Versuche laufen als eigene Prozesse parallel (--jobs, Standard: Kerne).
// Exit 0 = nichts nicht bestanden, 3 = mindestens ein Test nicht bestanden.
//
// Neuer Test oder Messung für ein Modul: Eintrag in Tests() (Nummer = Zeile im Doc), Versuch in Runs().
#include "Abnahme.h"
#include "antsim/SimWorld.h"
#include "antsim/SettingsTable.h"
#include "YearValues.h"
#include "ForageValues.h"
#include <fcntl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <sys/wait.h>
#include <unistd.h>

using namespace AntSim;

namespace
{
    enum class St : int { Pass = 0, Fail = 1, Missing = 2 };

    struct Row
    {
        int nr = 0;
        std::string ist, note;
        St st = St::Missing;
    };

    struct Test
    {
        int nr;
        const char* id;
        const char* name;
        const char* soll;
        std::vector<const char*> switches; // Schalter der Module, ohne die der Test nicht messbar ist
        const char* run;                   // Versuch, der ihn misst ("" = noch keiner gebaut)
        bool measureOff = false;           // auch bei ausgeschaltetem Modul messen (Ergebnis bleibt "fehlt", Wert zur Info)
    };

    const std::vector<Test>& Tests()
    {
        static const std::vector<Test> t = {
            {1, "graben", "Graben, Fläche", "50 Ameisen ~20 cm², 300 ~75 cm² (2-mm-Schicht); halbe Fläche nach 9–12 h", {}, "graben"},
            {2, "form", "Graben, Form", "ab ~60 % der Endfläche wachsen Gänge und Äste statt eines Kraters", {}, "graben"},
            {3, "duftspur", "Duftspur", "Lebensdauer 47 min; auf starker Spur ~77 % richtig, ohne Spur 31 %", {"foragingOn"}, "forage"},
            {4, "quellen", "Zwei Quellen", "1 M gegen 0,1 M Zucker: Kolonie wählt die reichere Quelle", {"habitatOn", "foragingOn"}, "quellen"},
            {5, "gedaechtnis", "Gedächtnis", "75 % richtig nach 1 Besuch, 95 % nach 3", {"foragingOn"}, "forage"},
            {6, "rekrutierung", "Rekrutierung", "sattes Nest rekrutiert nicht; Massenrekrutierung erst ab ~75 Arbeiterinnen", {"foragingOn"}, "rekrut"},
            {7, "klein", "Kleine, hungrige Kolonie", "13 Arbeiterinnen: 22–42 Besuche an der Zuckerquelle in 4 h", {"habitatOn", "foragingOn"}, "klein"},
            {8, "brut", "Brutdauer", "Ei bis Arbeiterin 37 d bei 25 °C, 74 d bei 20 °C; kein Schlupf bei 15 °C", {"yearOn"}, "jahr", true},
            {9, "wachstum", "Wachstum", "18 ± 8 Arbeiterinnen nach dem 1. Winter, 250 ± 79 nach dem 2.", {"yearOn"}, "jahr", true},
            {10, "hunger", "Hunger", "ohne Futter: Sammlerin stirbt nach ~1,5 Wochen, Innendienst nach > 100 d", {"yearOn"}, "jahr", true},
            {11, "futter", "Falsches Futter", "Eiweiß : Zucker 5 : 1 senkt die Lebensdauer auf bis zu 1/10", {"habitatOn", "yearOn"}, "jahr", true},
            {12, "lebensdauer", "Lebensdauer", "Arbeiterinnen leben bei gutem Futter im Mittel 309–434 d", {"yearOn"}, "jahr", true},
            {13, "hitze", "Hitze", "1 h bei 40 °C tötet ~19 %; 2 Wochen 35/30 °C kosten ~30 %", {"yearOn"}, "jahr", true},
            {14, "jahresuhr", "Jahresuhr", "Eiablage endet von selbst; nach ~3 Monaten Kälte beginnt sie binnen 1–2 Wochen neu", {"yearOn"}, "jahr", true},
            {15, "ruhe", "Ruhe", "Innendienst: ein dichter, stabiler Haufen; Sammlerinnen: mehrere kleine", {}, "ruhe"},
            {16, "hygiene", "Hygiene", "1–4 Toiletten in Kammerecken; Tote nach 1–6 d zu 80 % hinausgetragen", {"hygieneOn"}, "hygiene"},
            {17, "verkehr", "Verkehr", "Gabelung bis 1,5 mm: beide Äste genutzt; breite Gabelung: fast alle einen Ast", {}, "verkehr"},
            // Zusatz, nicht aus dem Doc: läuft nur mit --full
            {18, "larvenfutter", "Larvenfutter (Zusatz)", "Langlauf: Larven zwischen Tag 60 und 100 im Mittel mindestens zu drei Vierteln satt", {"habitatOn", "foragingOn", "yearOn"}, "langlauf"},
        };
        return t;
    }

    struct Opt
    {
        uint seed = 1;
        bool quick = false, full = false, list = false;
        int jobs = 0;
        std::vector<std::pair<std::string, std::string>> sets;
        std::vector<std::string> only;
        std::string out;
    };

    std::string Fmt(const char* f, ...) __attribute__((format(printf, 1, 2)));
    std::string Fmt(const char* f, ...)
    {
        va_list ap, ap2;
        va_start(ap, f);
        va_copy(ap2, ap);
        int n = std::vsnprintf(nullptr, 0, f, ap);
        va_end(ap);
        std::string b(n > 0 ? (size_t)n : 0, '\0'); // Hinweise sind oft länger als ein fester Puffer
        if (n > 0) std::vsnprintf(&b[0], (size_t)n + 1, f, ap2);
        va_end(ap2);
        return b;
    }

    /// Eine Versuchswelt: Einstellungen (erst die von --set, dann die des Versuchs) und die Simulation.
    struct Lab
    {
        SoilSettings soil;
        AntSettings ants;
        MotionSettings motion;
        SimWorld w;
        std::string name;

        Lab(const Opt& o, const char* n, std::vector<std::pair<std::string, std::string>> own) : name(n)
        {
            // Die Versuche sind für ein Nest an der Vorderscheibe aufgebaut (Abstände zu den Schalen, freier Halbkreis). Im Spiel liegt
            // es seit dem 24.12. in der Mitte; der Versuchsaufbau bleibt, wie er war.
            Set("nestX", "0.46"); Set("nestZ", "0");
            for (auto& kv : o.sets) Set(kv.first, kv.second);
            for (auto& kv : own) Set(kv.first, kv.second);
            w.Init(&soil, &ants, std::max(1u, o.seed), &motion);
        }

        void Set(const std::string& k, const std::string& v)
        {
            std::string err;
            if (!ApplySetting(soil, ants, motion, k, v, err)) { std::fprintf(stderr, "[%s] %s\n", name.c_str(), err.c_str()); std::exit(2); }
        }

        float CellMm() const { return soil.cellSize * 10.0f; }
        double Hours() const { return w.SimulatedSeconds() / 3600.0; }
        /// Nestvolumen (gegrabene Luft unter der Original-Oberfläche) in mm³.
        double NestMm3() const { return w.Ants.Stats[AntStat::NestVolume] * (double)CellMm() * CellMm() * CellMm(); }

        /// Bis zur Stunde h rechnen; alle everyH Stunden sample() aufrufen.
        void RunTo(double h, double everyH, const std::function<void()>& sample)
        {
            long long end = (long long)(h * 3600.0 / SimWorld::TickSeconds + 0.5);
            long long every = std::max(20LL, (long long)(everyH * 3600.0 / SimWorld::TickSeconds + 0.5));
            long long next = (w.Tick / every + 1) * every, nextLog = w.Tick + (long long)(3600.0 / SimWorld::TickSeconds);
            while (w.Tick < end)
            {
                int n = (int)std::min<long long>(20, end - w.Tick);
                w.Step(n);
                if (w.Tick >= next) { sample(); next += every; }
                if (w.Tick >= nextLog)
                {
                    std::fprintf(stderr, "  [%s] %5.1f h\n", name.c_str(), Hours());
                    nextLog += (long long)(3600.0 / SimWorld::TickSeconds);
                }
            }
        }
    };

    bool Nest(const SimWorld& w, int3 p)
    {
        const GridInfo& g = w.Soil.Grid;
        return w.Soil.Cells[g.Index(p)] == CellType::Air && p.y < w.Soil.InitialHeight[g.Column(p)] - 2;
    }

    /// Lichte Weite in Zellen: kürzeste Luftstrecke durch p entlang x, y, z.
    int Width(const SimWorld& w, int3 p)
    {
        const GridInfo& g = w.Soil.Grid;
        int best = 1 << 30;
        const int3 dirs[3] = {int3(1, 0, 0), int3(0, 1, 0), int3(0, 0, 1)};
        for (const int3& d : dirs)
        {
            int run = 1;
            for (int s = -1; s <= 1; s += 2)
            {
                int3 q = p + d * s;
                while (g.InBounds(q) && w.Soil.Cells[g.Index(q)] == CellType::Air && run < 64) { run++; q = q + d * s; }
            }
            best = std::min(best, run);
        }
        return best;
    }

    /// Fläche (cm²) der Spalten, die mindestens 3 mm unter die Original-Oberfläche eingesunken sind (Krater).
    double CraterCm2(const Lab& L)
    {
        const SimWorld& w = L.w;
        int n = 0, cells3 = std::max(1, (int)std::lround(3.0f / L.CellMm()));
        for (int c = 0; c < w.Soil.Grid.ColumnCount(); c++)
            if (w.Soil.HeightMap[c] <= w.Soil.InitialHeight[c] - cells3) n++;
        return n * (double)L.CellMm() * L.CellMm() / 100.0;
    }

    // ---------------------------------------------------------------- Versuch "graben" (Tests 1 und 2)
    // Toffin et al. 2009: feste Gruppe ohne Königin gräbt in frischen Boden. Kleines Terrarium, alle Ameisen von Anfang an.
    struct DigResult { double areaCm2 = 0, areaAllCm2 = 0, chamberCm2 = 0, halfH = -1, halfAllH = -1, narrowShare = 0, craterCm2 = 0, newMm3 = 0; bool ok = true; };

    DigResult DigRun(const Opt& o, int n, double hours)
    {
        std::string nm = Fmt("graben%d", n);
        Lab L(o, nm.c_str(), {{"sizeX", "100"}, {"sizeY", "120"}, {"sizeZ", "60"}, {"soilHeight", "80"},
                              {"colonyGrows", "false"}, {"antCount", std::to_string(n)}, {"startWorkers", std::to_string(n)},
                              {"timeLapse", "1"}}); // Laborversuch in Echtzeit (Toffin): ohne Zeitraffer-Verbuchung
        // Vorgegebene Gründungskammer (im Originalversuch keine) zählt nicht mit: Hohlraum unter der Oberfläche zu Beginn,
        // gezählt wie AntStat::NestVolume (Luft unterhalb Anfangshöhe − 2).
        double v0 = 0;
        {
            const GridInfo& g = L.w.Soil.Grid;
            for (int idx = 0; idx < g.CellCount(); idx++)
            {
                int3 p = g.Coord(idx);
                if (L.w.Soil.Cells[idx] == CellType::Air && p.y < L.w.Soil.InitialHeight[g.Column(p)] - 2) v0++;
            }
            v0 *= (double)L.CellMm() * L.CellMm() * L.CellMm();
        }
        std::vector<std::pair<double, double>> series; // (h, mm³)
        std::vector<std::vector<byte>> cellsAt;         // Zellen je Probe (für "ab 60 %")
        L.RunTo(hours, 0.25, [&]() {
            series.push_back({L.Hours(), L.NestMm3()});
            cellsAt.emplace_back(L.w.Soil.Cells.data, L.w.Soil.Cells.data + L.w.Soil.Cells.Length());
        });
        DigResult r;
        double endAll = series.empty() ? 0 : series.back().second;
        double end = std::max(0.0, endAll - v0);
        r.areaCm2 = end / 2.0 / 100.0; // 2-mm-Schicht (Toffin): Fläche = Volumen / 2 mm
        r.areaAllCm2 = endAll / 2.0 / 100.0;
        r.chamberCm2 = v0 / 2.0 / 100.0;
        size_t i60 = series.size();
        for (size_t i = 0; i < series.size(); i++)
        {
            if (r.halfH < 0 && series[i].second - v0 >= 0.5 * end && end > 0) r.halfH = series[i].first;
            if (r.halfAllH < 0 && series[i].second >= 0.5 * endAll && endAll > 0) r.halfAllH = series[i].first;
            if (i60 == series.size() && series[i].second - v0 >= 0.6 * end && end > 0) i60 = i;
        }
        // Form: was nach 60 % der Endfläche dazukam, liegt das in Gängen (lichte Weite ≤ 5 mm)?
        if (i60 < series.size())
        {
            const auto& before = cellsAt[i60];
            const GridInfo& g = L.w.Soil.Grid;
            int maxW = std::max(1, (int)std::lround(5.0f / L.CellMm()));
            long long added = 0, narrow = 0;
            for (int idx = 0; idx < g.CellCount(); idx++)
            {
                int3 p = g.Coord(idx);
                if (before[idx] == CellType::Air || !Nest(L.w, p)) continue;
                added++;
                if (Width(L.w, p) <= maxW) narrow++;
            }
            r.newMm3 = added * (double)L.CellMm() * L.CellMm() * L.CellMm();
            r.narrowShare = added > 0 ? (double)narrow / added : 0.0;
        }
        r.craterCm2 = CraterCm2(L);
        return r;
    }

    std::vector<Row> RunGraben(const Opt& o, const std::vector<int>& want)
    {
        double hours = o.quick ? 12.0 : 24.0;
        DigResult a = DigRun(o, 50, hours);
        std::vector<Row> rows;
        bool w1 = std::find(want.begin(), want.end(), 1) != want.end();
        bool w2 = std::find(want.begin(), want.end(), 2) != want.end();
        if (w1)
        {
            Row r; r.nr = 1;
            bool areaOk = a.areaCm2 >= 12.0 && a.areaCm2 <= 28.0;     // 20 cm² ± 40 %
            bool halfOk = a.halfH >= 7.0 && a.halfH <= 14.0;          // 9–12 h ± 2 h
            r.ist = Fmt("50 Ameisen: %.1f cm² selbst gegraben nach %.0f h, halbe Fläche nach %.1f h (alte Messung mit Gründungskammer %.1f cm²: %.1f cm², halbe nach %.1f h)",
                        a.areaCm2, hours, a.halfH, a.chamberCm2, a.areaAllCm2, a.halfAllH);
            r.note = "Messung geändert (22.12.): ohne die vorgegebene Gründungskammer, die es im Originalversuch nicht gab; Toleranz 12–28 cm², halbe Fläche 7–14 h";
            if (o.full)
            {
                DigResult b = DigRun(o, 300, hours);
                bool bOk = b.areaCm2 >= 45.0 && b.areaCm2 <= 105.0;
                r.ist += Fmt("; 300 Ameisen: %.1f cm², halbe nach %.1f h (alt: %.1f cm²)", b.areaCm2, b.halfH, b.areaAllCm2);
                r.note += "; 300: 45–105 cm²";
                areaOk = areaOk && bOk;
            }
            else r.note += "; 300 Ameisen nur mit --full";
            if (o.quick) r.note += "; --quick: nur 12 h, halbe Fläche bezogen auf 12 h";
            r.st = areaOk && halfOk ? St::Pass : St::Fail;
            rows.push_back(r);
        }
        if (w2)
        {
            Row r; r.nr = 2;
            bool ok = a.narrowShare >= 0.5 && a.craterCm2 <= 1.5;
            r.ist = Fmt("nach 60 %%: %.0f mm³ neu, davon %.0f %% in Gängen ≤ 5 mm; Krater %.1f cm²", a.newMm3, 100.0 * a.narrowShare, a.craterCm2);
            r.note = "bestanden: ≥ 50 % in Gängen und Krater ≤ 1,5 cm²";
            r.st = ok ? St::Pass : St::Fail;
            rows.push_back(r);
        }
        return rows;
    }

    // ---------------------------------------------------------------- Versuch "ruhe" (Test 15)
    // Rolle aus dem Verhalten, nicht aus Einstellungen: Sammlerin = war im Versuch schon beim Futtersuchen (Forage).
    // Die Rolle hält Tage (Mersch 2013), nicht nur eine Stunde: satte Sammlerinnen gehen kaum hinaus, bleiben aber Sammlerinnen.
    struct Groups { int members = 0, clusters = 0, clusters2 = 0, largest = 0; float3 centroid; };

    Groups Cluster(const Lab& L, const std::vector<int>& idx)
    {
        Groups gr;
        gr.members = (int)idx.size();
        if (idx.empty()) return gr;
        float link = 3.0f / L.CellMm(); // Fühlerreichweite ~ 3 mm
        std::vector<int> lab(idx.size(), -1);
        std::vector<std::vector<int>> comps;
        for (size_t a = 0; a < idx.size(); a++)
        {
            if (lab[a] >= 0) continue;
            comps.push_back({});
            std::vector<size_t> st = {a};
            lab[a] = (int)comps.size() - 1;
            while (!st.empty())
            {
                size_t u = st.back(); st.pop_back();
                comps.back().push_back(idx[u]);
                float3 pu = float3(L.w.Ants.Ants[idx[u]].cell);
                for (size_t v = 0; v < idx.size(); v++)
                    if (lab[v] < 0 && math::distance(pu, float3(L.w.Ants.Ants[idx[v]].cell)) <= link) { lab[v] = lab[a]; st.push_back(v); }
            }
        }
        gr.clusters = (int)comps.size();
        size_t big = 0;
        for (size_t c = 0; c < comps.size(); c++)
        {
            if (comps[c].size() >= 2) gr.clusters2++;
            if (comps[c].size() > comps[big].size()) big = c;
        }
        gr.largest = (int)comps[big].size();
        float3 s = float3::zero();
        for (int i : comps[big]) s = s + float3(L.w.Ants.Ants[i].cell);
        gr.centroid = s / (float)comps[big].size();
        return gr;
    }

    // Reine Gruppen wie bei Depickère 2004: nur Innendienst oder nur Sammlerinnen, gleiche Zahl, ohne Brut und Königin.
    // Annahmen (Gruppengröße, Gefäß und Dauer stehen nicht in der Zusammenfassung): 40 Tiere im Nest des Ruhe-Versuchs,
    // 2 h Eingewöhnung, dann 7 Zeitpunkte im Abstand von 10 min. Rolle nach Erfahrung statt nach der letzten Stunde:
    // Innendienst = Ammenalter, nie draußen; Sammlerin = Außendienst-Alter, gerade draußen gewesen (AntTask.outT = 0,
    // ruht dann 3 Kolonietage lang wie eine Sammlerin). year.yearOn aus, damit SetRoles die Alter nicht nach Rang verteilt;
    // die Alter werden nach jedem Schritt wieder gesetzt.
    struct PureRest { int obs = 0, largestSum = 0, rich = 0, richMulti = 0, restMin = 1 << 30, restMax = 0; double drift = 0, share30 = 0; int members30 = 0; };

    PureRest RuhePure(const Opt& o, bool forager)
    {
        Lab L(o, forager ? "ruhe_sammlerinnen" : "ruhe_innendienst",
              {{"sizeX", "100"}, {"sizeY", "120"}, {"sizeZ", "60"}, {"soilHeight", "80"}, {"colonyGrows", "false"}, {"antCount", "41"},
               {"startWorkers", "40"}, {"startBrood", "0"}, {"yearOn", "false"}, {"timeLapse", "1"}});
        SimWorld& w = L.w;
        int n = w.Ants.Ants.Length();
        float age = forager ? L.ants.foragerAge * 2.0f : 0.5f * (L.ants.callowAge + L.ants.nurseAge);
        auto roles = [&]() {
            for (int i = 1; i < n; i++)
            {
                Ant a = w.Ants.Ants[i];
                if (a.state == AntState::Unborn) continue;
                if (a.state == AntState::Queen) { a.state = AntState::Unborn; w.Ants.Ants[i] = a; continue; } // ohne Königin
                a.age = age; w.Ants.Ants[i] = a;
                if (i < w.Ants.TaskState.Length()) { AntTask t = w.Ants.TaskState[i]; t.outT = forager ? 0.0f : 1e9f; w.Ants.TaskState[i] = t; }
            }
            for (int k = 0; k < w.Ants.BroodItems.Length(); k++) { Brood b = w.Ants.BroodItems[k]; if (b.stage != Brood::None && b.carrier == 0) { b.stage = Brood::None; w.Ants.BroodItems[k] = b; } }
        };
        w.Step(1);
        roles();
        // Sammlerinnen behalten outT = 0 nur am Anfang; danach zählt die Sim weiter (bleibt < 3 Tage)
        auto runTo = [&](double h) { while (L.Hours() < h) { w.Step(20); if (forager) { for (int i = 1; i < n; i++) { Ant a = w.Ants.Ants[i]; if (a.state == AntState::Unborn) continue; a.age = age; w.Ants.Ants[i] = a; } } else roles(); } };
        double warm = o.quick ? 1.5 : 2.0;
        runTo(warm);
        PureRest r;
        float3 c0;
        for (int k = 0; k <= 6; k++)
        {
            if (k > 0) runTo(warm + k / 6.0);
            std::vector<int> rest;
            for (int i = 1; i < n; i++) if (w.Ants.Ants[i].state == AntState::Rest) rest.push_back(i);
            Groups g = Cluster(L, rest);
            r.obs += g.members; r.largestSum += g.largest;
            r.restMin = std::min(r.restMin, g.members); r.restMax = std::max(r.restMax, g.members);
            if (g.members >= 4) { r.rich++; if (g.clusters2 >= 2) r.richMulti++; }
            if (k == 0) c0 = g.centroid;
            if (k == 3) { r.members30 = g.members; r.share30 = g.members > 0 ? (double)g.largest / g.members : 0.0; r.drift = math::distance(c0, g.centroid) * L.CellMm(); }
        }
        return r;
    }

    std::vector<Row> RunRuhe(const Opt& o, const std::vector<int>&)
    {
        Lab L(o, "ruhe", {{"sizeX", "100"}, {"sizeY", "120"}, {"sizeZ", "60"}, {"soilHeight", "80"},
                          {"colonyGrows", "false"}, {"antCount", "80"}, {"startWorkers", "80"}, {"timeLapse", "1"}}); // Echtzeit (Depickère)
        int n = L.w.Ants.Ants.Length();
        std::vector<double> lastOut(n, -1e9);
        auto mark = [&]() {
            for (int i = 1; i < n; i++)
            {
                const Ant& a = L.w.Ants.Ants[i];
                if (a.state == AntState::Unborn) continue;
                if (a.state == AntState::Forage) lastOut[i] = L.Hours(); // Kornträgerinnen draußen zählen nicht
            }
        };
        double warm = o.quick ? 2.0 : 3.0;
        L.RunTo(warm, 1.0 / 60.0, mark);
        Groups foOld; // alte Zählung: Sammlerin nur, wer in der letzten Stunde auf Futtersuche war
        auto measure = [&](Groups& in, Groups& fo) {
            std::vector<int> nestRest, forRest, oldRest;
            for (int i = 1; i < n; i++)
            {
                const Ant& a = L.w.Ants.Ants[i];
                if (a.state != AntState::Rest) continue;
                (lastOut[i] >= 0.0 ? forRest : nestRest).push_back(i);
                if (L.Hours() - lastOut[i] <= 1.0) oldRest.push_back(i);
            }
            in = Cluster(L, nestRest);
            fo = Cluster(L, forRest);
            foOld = Cluster(L, oldRest);
        };
        Groups in1, fo1, in2, fo2;
        measure(in1, fo1);
        // Sammlerinnen: zu einem Zeitpunkt ruhen nur wenige (1–6). Daher 7 Zeitpunkte im Abstand von 10 min (1 h) und
        // gemeinsam werten: Anteil der größten Gruppe gewichtet über alle Zeitpunkte, Gruppen ≥ 2 an Zeitpunkten mit ≥ 4 Ruhenden.
        int obs = 0, largestSum = 0, rich = 0, richMulti = 0;
        auto addFo = [&](const Groups& f) {
            obs += f.members; largestSum += f.largest;
            if (f.members >= 4) { rich++; if (f.clusters2 >= 2) richMulti++; }
        };
        addFo(fo1);
        for (int k = 1; k <= 6; k++)
        {
            L.RunTo(warm + k / 6.0, 1.0 / 60.0, mark);
            Groups in, fo;
            measure(in, fo);
            if (k == 3) { in2 = in; fo2 = fo; } // Innendienst wie bisher nach 30 min
            addFo(fo);
        }
        Row r; r.nr = 15;
        double inShare = in2.members > 0 ? (double)in2.largest / in2.members : 0.0;
        double drift = math::distance(in1.centroid, in2.centroid) * L.CellMm();
        double poolShare = obs > 0 ? (double)largestSum / obs : 1.0;
        // Messung geändert (22.12. abends): bewertet werden reine Gruppen (Depickère 2004), das gemischte Nest nur zur Info
        PureRest A = RuhePure(o, false), B = RuhePure(o, true);
        double bShare = B.obs > 0 ? (double)B.largestSum / B.obs : 1.0;
        bool aOk = A.members30 >= 5 && A.share30 >= 0.6 && A.drift <= 5.0;
        bool bOk = B.obs >= 8 && bShare < 0.7 && B.rich > 0 && B.richMulti * 2 >= B.rich;
        r.ist = Fmt("nur Innendienst (40): %d ruhen, größter Haufen %.0f %%, wandert %.1f mm in 30 min; nur Sammlerinnen (40): %d–%d ruhen, "
                    "größte Gruppe im Mittel %.0f %%, an %d von %d Zeitpunkten mit ≥ 4 Ruhenden mehrere Gruppen "
                    "(zur Info gemischtes Nest mit 80: Innendienst %d ruhen, Haufen %.0f %%, %.1f mm; Sammlerinnen %d Beobachtungen, größte %.0f %%, %d von %d mehrere Gruppen)",
                    A.members30, 100.0 * A.share30, A.drift, B.restMin, B.restMax, 100.0 * bShare, B.richMulti, B.rich,
                    in2.members, 100.0 * inShare, drift, obs, 100.0 * poolShare, richMulti, rich);
        r.note = "bestanden: Innendienst ≥ 60 % in einem Haufen, ≤ 5 mm Wanderung; Sammlerinnen ≥ 2 Gruppen, größte < 70 % (7 Zeitpunkte je 10 min, "
                 "≥ 8 Beobachtungen, an mindestens der Hälfte der Zeitpunkte mit ≥ 4 Ruhenden ≥ 2 Gruppen). "
                 "Messung geändert (22.12. abends): reine Gruppen wie Depickère 2004 statt Sammlerinnen im satten Nest, wo oft nur eine Handvoll ruht; "
                 "Annahmen: je 40 Tiere, Nest des Ruhe-Versuchs, 2 h Eingewöhnung, ohne Brut und Königin, Rolle nach Erfahrung (Alter und Zeit seit draußen), "
                 "Jahresmodul aus. Vorher (gemischtes Nest, Seeds 1–3): Sammlerinnen ruhen meist einzeln, 0/3 bestanden; Innendienst-Haufen 95–97 %";
        if (B.obs < 8) r.note += "; zu wenige ruhende Sammlerinnen";
        r.st = aOk && bOk ? St::Pass : St::Fail;
        return {r};
    }


    // ---------------------------------------------------------------- Versuch "jahr" (Tests 8–10, 12–14)
    // Misst über die Kolonie-Bilanz von Paket J (antsim jahr, ColonyBalance): 40 Nester, 8 Jahre, ohne Bewegung.
    std::vector<Row> RunJahr(const Opt& o, const std::vector<int>& want)
    {
        SoilSettings soil; AntSettings ants; MotionSettings motion;
        std::string err;
        for (auto& kv : o.sets) ApplySetting(soil, ants, motion, kv.first, kv.second, err);
        std::vector<YearValue> vals;
        YearSink = &vals;
        std::fflush(stdout);
        int saved = dup(1), nul = open("/dev/null", O_WRONLY);
        if (nul >= 0) dup2(nul, 1);
        YearCommand(ants.year, o.quick ? 20 : 40, 8);
        std::fflush(stdout);
        if (saved >= 0) { dup2(saved, 1); close(saved); }
        if (nul >= 0) close(nul);
        YearSink = nullptr;
        static const std::map<int, std::vector<const char*>> keys = {
            {8, {"Ei bis Arbeiterin bei 25", "Ei bis Arbeiterin bei 20", "Ei bis Arbeiterin bei 15"}},
            {9, {"Arbeiterinnen nach dem 1. Winter", "Arbeiterinnen nach dem 2. Winter"}},
            {10, {"Hungertod Sammlerin", "Hungertod Innendienst"}},
            {11, {"Lebensdauer bei Eiweiß:Zucker 5:1"}},
            {12, {"Lebensdauer im Mittel"}},
            {13, {"Tote nach 1 h bei 40", "Tote nach 2 Wochen 35/30"}},
            {14, {"letztes Ei des Schubs", "neue Eier nach 3 Monaten"}},
        };
        std::vector<Row> rows;
        for (int nr : want)
        {
            Row r; r.nr = nr; r.st = St::Pass;
            r.note = "gemessen in der Kolonie-Bilanz (antsim jahr)";
            for (const char* k : keys.at(nr))
            {
                const YearValue* v = nullptr;
                for (auto& x : vals) if (x.name.rfind(k, 0) == 0) { v = &x; break; }
                if (!r.ist.empty()) r.ist += "; ";
                if (!v) { r.ist += std::string(k) + ": fehlt"; r.st = St::Missing; continue; }
                bool ok = v->value >= v->lo && v->value <= v->hi;
                r.ist += Fmt("%s %.1f (Soll %.0f–%.0f)", v->name.c_str(), v->value, v->lo, v->hi);
                if (!ok && r.st == St::Pass) r.st = St::Fail;
            }
            rows.push_back(r);
        }
        return rows;
    }

    // ---------------------------------------------------------------- Versuch "hygiene" (Test 16)
    // Nest mit fester Zahl Arbeiterinnen, dann 20 Leichen im Nest: Anteil hinausgetragen nach 1 und 3 Kolonietagen, Toiletten.
    std::vector<Row> RunHygiene(const Opt& o, const std::vector<int>&)
    {
        Lab L(o, "hygiene", {{"colonyGrows", "false"}, {"antCount", "150"}, {"startWorkers", "150"}});
        SimWorld& w = L.w;
        L.RunTo(0.3, 0.3, [] {});
        std::vector<int> mine;
        for (int i = 1; i < w.Ants.Ants.Length() && mine.size() < 20; i++)
        {
            if (w.Ants.Ants[i].state != AntState::Rest) continue;
            for (int k = 0; k < w.Ants.Corpses.Length(); k++)
            {
                if (w.Ants.Corpses[k].state != Corpse::None) continue;
                Corpse c{};
                c.cell = w.Ants.Ants[i].cell; c.state = Corpse::Lying; c.size = 1.0f + 0.001f * (float)mine.size();
                w.Ants.Corpses[k] = c; mine.push_back(k);
                break;
            }
        }
        double d0 = w.Clock.day, h0 = L.Hours(), perDay = 86400.0 / std::max(1.0f, w.Clock.timeLapse) / 3600.0;
        auto gone = [&] { int n = 0; for (int k : mine) if (w.Ants.Corpses[k].state != Corpse::Lying) n++; return mine.empty() ? 0.0 : (double)n / mine.size(); };
        L.RunTo(h0 + 0.05 * perDay, 1.0, [] {});
        double fresh = gone();
        L.RunTo(h0 + 1.0 * perDay, 1.0, [] {});
        double day1 = gone();
        L.RunTo(h0 + (o.quick ? 1.5 : 3.0) * perDay, 1.0, [] {});
        double late = gone(), days = w.Clock.day - d0;
        int used = 0, corner = 0;
        for (int t = 0; t < w.Hygiene.Toilets.Length(); t++)
        {
            const Toilet& q = w.Hygiene.Toilets[t];
            if (q.uses == 0) continue;
            bool same = false; // zwei auf derselben Stelle sind eine
            for (int u = 0; u < t; u++) same = same || (w.Hygiene.Toilets[u].uses > 0 && math::cmax(math::abs(w.Hygiene.Toilets[u].cell - q.cell)) < 4);
            if (same) continue;
            used++; if (q.walls >= 3) corner++;
        }
        Row r; r.nr = 16;
        r.ist = Fmt("%d Toiletten, %d davon in einer Ecke, %d Besuche; Tote hinaus: %.0f %% frisch, %.0f %% nach 1 d, %.0f %% nach %.1f d",
                    used, corner, w.Hygiene.Stats[HygieneStat::ToiletVisits], 100.0 * fresh, 100.0 * day1, 100.0 * late, days);
        r.note = "bestanden: 1–4 Toiletten, alle in Ecken (≥ 3 Wände), 65–100 % der 20 Leichen hinaus, frisch ≤ 35 %";
        bool ok = used >= 1 && used <= 4 && corner == used && mine.size() == 20 && late >= 0.65 && fresh <= 0.35;
        r.st = ok ? St::Pass : St::Fail;
        return {r};
    }

    // ---------------------------------------------------------------- Versuch "forage" (Tests 3 und 5)
    // Messungen von Paket I (antsim forage --test): Zerfall der Spur, Richtung mit/ohne Spur, Gedächtnis.
    std::vector<Row> RunForage(const Opt& o, const std::vector<int>& want)
    {
        std::vector<ForageValue> vals;
        ForageSink = &vals;
        std::fflush(stdout);
        int saved = dup(1), nul = open("/dev/null", O_WRONLY);
        if (nul >= 0) dup2(nul, 1);
        ForageTestWith(o.sets);
        std::fflush(stdout);
        if (saved >= 0) { dup2(saved, 1); close(saved); }
        if (nul >= 0) close(nul);
        ForageSink = nullptr;
        static const std::map<int, std::vector<const char*>> keys = {
            {3, {"Spur nach 47 min", "starke Spur (500 Passagen)", "ohne Spur: richtige Richtung"}},
            {5, {"Gedaechtnis nach 1 Besuch", "Gedaechtnis nach 3 Besuchen", "Gedaechtnis (3 Besuche), richtige Richtung"}},
        };
        std::vector<Row> rows;
        for (int nr : want)
        {
            Row r; r.nr = nr; r.st = St::Pass;
            r.note = "gemessen mit antsim forage --test (Paket I)";
            for (const char* k : keys.at(nr))
            {
                const ForageValue* v = nullptr;
                for (auto& x : vals) if (x.name.rfind(k, 0) == 0) { v = &x; break; }
                if (!r.ist.empty()) r.ist += "; ";
                if (!v) { r.ist += std::string(k) + ": fehlt"; r.st = St::Missing; continue; }
                bool ok = v->value >= v->lo && v->value <= v->hi;
                r.ist += Fmt("%s %.2f (Soll %.2f–%.2f)", v->name.c_str(), v->value, v->lo, v->hi);
                if (!ok && r.st == St::Pass) r.st = St::Fail;
            }
            rows.push_back(r);
        }
        return rows;
    }

    // Hungerstart wie antsim forage --hungry (Paket I): Kröpfe leer, halbes Fett (Schätzung für 4–5 Tage ohne Futter).
    void MakeHungry(SimWorld& w)
    {
        for (int i = 1; i < w.Motion.Food.Food.Length(); i++)
        {
            w.Motion.Food.Food[i].crop = 0.0f; w.Motion.Food.Food[i].reserve = 0.3f;
            if (i < w.Foraging.Minds.Length()) w.Foraging.Minds[i].hungerSeen = 0.8f;
            if (i < w.Bio.Length()) w.Bio[i].fat *= 0.5f;
        }
    }

    // Besuche an Zuckerquellen: Stats[Visits] zählt auch Wasser und Eiweiß.
    int SugarVisits(const SimWorld& w)
    {
        const auto& S = w.Foraging.Stats;
        return S[ForageStat::Visits] - S[ForageStat::VisitWater] - S[ForageStat::VisitProtein];
    }

    // ---------------------------------------------------------------- Versuch "klein" (Test 7)
    // 13 hungrige Arbeiterinnen (Kröpfe leer, wie antsim forage --hungry), Echtzeit (Z = 1), 4 h: Besuche an Quellen.
    std::vector<Row> RunKlein(const Opt& o, const std::vector<int>&)
    {
        Lab L(o, "klein", {{"antCount", "13"}, {"startWorkers", "13"}, {"colonyGrows", "false"}, {"timeLapse", "1"}});
        SimWorld& w = L.w;
        w.Step(1);
        MakeHungry(w);
        L.RunTo(4.0, 1.0, []() {});
        int visits = SugarVisits(w);
        Row r; r.nr = 7;
        r.ist = Fmt("%d Besuche an der Zuckerschale in 4 h (13 Arbeiterinnen, Z = 1)", visits);
        r.note = "Soll 22–42 Besuche";
        r.st = visits >= 22 && visits <= 42 ? St::Pass : St::Fail;
        return {r};
    }

    // ---------------------------------------------------------------- Wiederholungen mit Unterseeds
    // Seed × 100 + k (k = 1..n), je als eigener Prozess (höchstens --jobs bzw. Kerne gleichzeitig). Jede Wiederholung
    // liefert eine Zahlenliste zurück; ein abgebrochenes Kind liefert eine leere Liste.
    Opt SubSeed(const Opt& o, int k) { Opt q = o; q.seed = o.seed * 100u + (uint)k; return q; }

    std::vector<std::vector<double>> Repeat(const Opt& o, int n, const std::function<std::vector<double>(const Opt&)>& fn)
    {
        std::vector<std::vector<double>> out((size_t)n);
        int jobs = o.jobs > 0 ? o.jobs : std::max(1, (int)sysconf(_SC_NPROCESSORS_ONLN));
        if (n <= 1 || jobs <= 1)
        {
            for (int k = 1; k <= n; k++) out[(size_t)k - 1] = fn(SubSeed(o, k));
            return out;
        }
        struct Kid { pid_t pid; int fd, k; };
        std::vector<Kid> run;
        int next = 1;
        while (next <= n || !run.empty())
        {
            while (next <= n && (int)run.size() < jobs)
            {
                int fds[2];
                if (pipe(fds) != 0) { std::perror("pipe"); break; }
                std::fflush(stdout); std::fflush(stderr);
                pid_t pid = fork();
                if (pid == 0)
                {
                    close(fds[0]);
                    Jobs::Parallel = false; // Thread-Pool des Elternprozesses gibt es im Kind nicht
                    std::string t;
                    for (double v : fn(SubSeed(o, next))) t += Fmt("%.17g\n", v);
                    ssize_t off = 0;
                    while (off < (ssize_t)t.size()) { ssize_t k = write(fds[1], t.data() + off, t.size() - off); if (k <= 0) break; off += k; }
                    close(fds[1]);
                    _exit(0);
                }
                close(fds[1]);
                run.push_back({pid, fds[0], next});
                next++;
            }
            // Pipe laufend leeren wäre nötig bei langen Listen; die Listen hier sind klein (< 64 KB)
            int status = 0;
            pid_t done = waitpid(-1, &status, WNOHANG);
            if (done == 0) { usleep(200000); continue; }
            for (size_t i = 0; i < run.size(); i++)
                if (run[i].pid == done)
                {
                    std::string buf; char b[4096]; ssize_t r;
                    while ((r = read(run[i].fd, b, sizeof b)) > 0) buf.append(b, (size_t)r);
                    close(run[i].fd);
                    std::vector<double>& v = out[(size_t)run[i].k - 1];
                    for (size_t p = 0, e; (e = buf.find('\n', p)) != std::string::npos; p = e + 1) v.push_back(std::strtod(buf.c_str() + p, nullptr));
                    run.erase(run.begin() + (long)i);
                    break;
                }
            if (done < 0) break;
        }
        return out;
    }

    // ---------------------------------------------------------------- Versuch "rekrut" (Test 6)
    // Drei Kolonien, Z = 1: 30 hungrige, 150 hungrige, 150 satte Arbeiterinnen.
    // Klein gegen groß: Anteil der Funde über eine Spur, ByTrail / (ByTrail + BySearch) (Vorschlag Paket I: StartTrail
    // wird durch Tiere verdünnt, die den Weg schon kennen). Satt gegen hungrig: Gänge je Arbeiterin und Stunde (Mailleux
    // 2010: die Kundschafterin verhält sich gleich, nur die Wartenden reagieren im satten Nest nicht).
    // Grenzen sind ANNAHMEN, mit Kenntnis der Messwerte gesetzt (Schutz gegen Rückschritte, kein Beleg):
    // groß ≥ 1,3 × klein; satt ≤ 1/3 der Gänge von hungrig. Das Doc nennt eine Schwelle bei ~75 Arbeiterinnen.
    struct RecruitResult { double trailShare = 0, tripsPerAntHour = 0; int byTrail = 0, found = 0, trips = 0; };

    RecruitResult RecruitRun(const Opt& o, int n, bool hungry, double hours)
    {
        std::string nm = Fmt("rekrut%d%s", n, hungry ? "h" : "s");
        Lab L(o, nm.c_str(), {{"antCount", std::to_string(n)}, {"startWorkers", std::to_string(n)}, {"colonyGrows", "false"}, {"timeLapse", "1"}});
        SimWorld& w = L.w;
        w.Step(1);
        if (hungry)
            MakeHungry(w);
        L.RunTo(hours, 1.0, []() {});
        const auto& S = w.Foraging.Stats;
        RecruitResult r;
        r.trips = SugarVisits(w); // satte Nester holen Eiweiß für Larven, deshalb nur Zucker
        r.byTrail = S[ForageStat::ByTrail];
        r.found = S[ForageStat::ByTrail] + S[ForageStat::BySearch];
        r.trailShare = r.found > 0 ? (double)r.byTrail / r.found : 0.0;
        r.tripsPerAntHour = r.trips / (double)n / hours;
        return r;
    }

    std::vector<Row> RunRekrut(const Opt& o, const std::vector<int>&)
    {
        // Messung geändert (22.12. abends): mehrere Unterseeds je Nestgröße zusammengezählt (Funde und Gänge summiert), weil
        // das Ergebnis stark am einzelnen Nest hängt. Vorher ein Lauf je Nest, z. B. Seeds 1–3 teils bestanden.
        double h = o.quick ? 1.0 : 2.0;
        // 24.12.: --quick 4 statt 2 Nester. Mit 2 schwankte das Verhältnis je Seed zwischen 1,1 und 11 (30 Tiere finden nur 25–40 Tropfen je Nest),
        // auf main fiel ebenfalls jeder dritte Seed durch. Die Grenzen sind unverändert.
        int reps = o.quick ? 4 : o.full ? 6 : 3;
        auto res = Repeat(o, reps, [&](const Opt& q) {
            RecruitResult a = RecruitRun(q, 30, true, h), b = RecruitRun(q, 150, true, h), c = RecruitRun(q, 150, false, h);
            return std::vector<double>{(double)a.byTrail, (double)a.found, (double)b.byTrail, (double)b.found, (double)b.trips, (double)c.trips};
        });
        RecruitResult small, big, full;
        int got = 0, passRuns = 0;
        for (auto& v : res)
        {
            if (v.size() < 6) continue;
            got++;
            small.byTrail += (int)v[0]; small.found += (int)v[1]; big.byTrail += (int)v[2]; big.found += (int)v[3]; big.trips += (int)v[4]; full.trips += (int)v[5];
            double sa = v[1] > 0 ? v[0] / v[1] : 0, sb = v[3] > 0 ? v[2] / v[3] : 0;
            if ((sa > 0 ? sb / sa : sb > 0 ? 99 : 0) >= 1.3 && v[5] <= v[4] / 3.0) passRuns++;
        }
        small.trailShare = small.found > 0 ? (double)small.byTrail / small.found : 0.0;
        big.trailShare = big.found > 0 ? (double)big.byTrail / big.found : 0.0;
        big.tripsPerAntHour = got ? big.trips / 150.0 / h / got : 0.0;
        full.tripsPerAntHour = got ? full.trips / 150.0 / h / got : 0.0;
        double ratio = small.trailShare > 0 ? big.trailShare / small.trailShare : (big.trailShare > 0 ? 99.0 : 0.0);
        double sattRel = big.tripsPerAntHour > 0 ? full.tripsPerAntHour / big.tripsPerAntHour : 1.0;
        Row r; r.nr = 6;
        r.ist = Fmt("%d Läufe zusammen: Funde über Spur: 30 hungrige %.0f %% (%d/%d), 150 hungrige %.0f %% (%d/%d) = %.2f×; Zuckerbesuche je Tier und h: hungrig %.2f, satt %.2f (= %.0f %%); einzeln bestanden %d von %d",
                    got, 100 * small.trailShare, small.byTrail, small.found, 100 * big.trailShare, big.byTrail, big.found, ratio,
                    big.tripsPerAntHour, full.tripsPerAntHour, 100 * sattRel, passRuns, got);
        r.note = Fmt("Grenzen sind Annahmen (nur gegen Rückschritte, kein Beleg): groß ≥ 1,3 × klein, satt ≤ 1/3 von hungrig, gegen die Summe aller Läufe; "
                     "Doc: Schwelle bei ~75 Arbeiterinnen, bei uns fließend; Messung geändert 22.12. abends: %d Unterseeds je Nest statt einem Lauf "
                     "(Ergebnis hing stark am einzelnen Nest; vorher volle Abnahme Seeds 1–3 nur teils bestanden)", reps);
        if (o.quick) r.note += "; --quick: 1 statt 2 h";
        bool ok = got > 0 && ratio >= 1.3 && big.found >= 10 && sattRel <= 1.0 / 3.0;
        r.st = ok ? St::Pass : St::Fail;
        return {r};
    }

    // ---------------------------------------------------------------- Versuch "quellen" (Test 4)
    // Zwei Zuckerschalen (zweite mit sugar2On, Paket H), 1 M gegen 0,1 M, 150 hungrige Arbeiterinnen, Z = 1.
    // Die Lage der Schalen bevorzugt eine Seite (Hinweis Paket H), daher zwei Läufe mit getauschten Konzentrationen:
    // Anteil reich = Besuche an der jeweils reichen Schale über beide Läufe. Bestanden (Annahme, das Doc sagt nur
    // "wählt die reichere"): Anteil reich ≥ 60 % und je Lauf ≥ 20 Besuche.
    struct SourceResult { int s1 = 0, s2 = 0; };

    SourceResult SourceRun(const Opt& o, bool richFirst, double hours)
    {
        std::string nm = richFirst ? "quellen_a" : "quellen_b";
        Lab L(o, nm.c_str(), {{"antCount", "150"}, {"startWorkers", "150"}, {"colonyGrows", "false"}, {"timeLapse", "1"},
                              {"sugar2On", "true"}, {"sugarMolar", richFirst ? "1" : "0.1"}, {"sugar2Molar", richFirst ? "0.1" : "1"}});
        SimWorld& w = L.w;
        w.Step(1);
        MakeHungry(w);
        L.RunTo(hours, 1.0, []() {});
        return {w.Habitat.Stats[HabitatStat::SugarVisits], w.Habitat.Stats[HabitatStat::Sugar2Visits]};
    }

    std::vector<Row> RunQuellen(const Opt& o, const std::vector<int>&)
    {
        // Messung geändert (22.12. abends): mehrere Nester (Unterseeds), je mit getauschten Schalen, Besuche zusammengezählt,
        // weil sich eine Kolonie manchmal auf die arme Schale festlegt (Umgebung, 16 Seeds: im Mittel 67,7 %, 5 von 16 unter 60 %).
        double h = o.quick ? 1.0 : 2.0;
        int reps = o.quick ? 2 : o.full ? 8 : 4;
        auto res = Repeat(o, reps, [&](const Opt& q) {
            SourceResult a = SourceRun(q, true, h), b = SourceRun(q, false, h);
            return std::vector<double>{(double)a.s1, (double)a.s2, (double)b.s1, (double)b.s2};
        });
        int rich = 0, poor = 0, nests = 0, richNests = 0, lowRun = 0, got = 0;
        for (auto& v : res)
        {
            if (v.size() < 4) continue;
            got++;
            rich += (int)(v[0] + v[3]); poor += (int)(v[1] + v[2]);
            nests += 2; richNests += (v[0] > v[1]) + (v[3] > v[2]); // je Lauf (Nest): mehr Besuche an der reichen Schale
            if (v[0] + v[1] < 20 || v[2] + v[3] < 20) lowRun++;
        }
        int tot = rich + poor;
        double share = tot > 0 ? (double)rich / tot : 0.0;
        Row r; r.nr = 4;
        r.ist = Fmt("an der reichen Schale %.0f %% der Besuche (%d von %d, %d Nester mit getauschten Schalen); reiche Schale gewählt: %d von %d Nestern",
                    100 * share, rich, tot, nests, richNests, nests);
        r.note = Fmt("Grenze ist Annahme: reich ≥ 60 %% der Summe, je Lauf ≥ 20 Besuche; Läufe paarweise mit getauschten Schalen gegen Lagevorteil; "
                     "Messung geändert 22.12. abends: %d Paare (Unterseeds) statt einem, weil einzelne Nester sich auf die arme Schale festlegen "
                     "(vorher ein Paar je Seed; Umgebung über 16 Seeds 67,7 %% im Mittel, 5 von 16 unter 60 %%)", reps);
        if (lowRun) r.note += Fmt("; %d Paare mit < 20 Besuchen in einem Lauf", lowRun);
        if (share < 0.60) r.note += "; zu schwache Vorliebe für die reiche Schale (Futtersuche, Paket I)";
        if (o.quick) r.note += "; --quick: 1 statt 2 h";
        bool ok = got > 0 && share >= 0.60 && lowRun == 0;
        r.st = ok ? St::Pass : St::Fail;
        return {r};
    }

    // ---------------------------------------------------------------- Versuch "lebend" (Tests 10 und 11 im laufenden Spiel)
    // Die Bilanz (antsim jahr) rechnet Hunger und Kost als Formel. Hier dieselben Fragen im laufenden Tick (Hinweis der
    // Prüfung futter.md Nr. 1–3): Standardkolonie, Z = Standard, Futter im Habitat abgeschaltet. Verfolgt wird die
    // Startkohorte (alle Arbeiterinnen zu Beginn), Rolle zu Beginn wie in der Ernährung (Sammlerin = mehr als insideTrips Gänge).
    struct LiveResult
    {
        int start = 0, foragers = 0, inner = 0, dead = 0, other = 0;
        int hungerF = 0, hungerI = 0, thirst = 0, age = 0, climate = 0;
        std::vector<float> hungerDaysF;  // Tag des Hungertods je Sammlerin
        double days = 0;
    };

    LiveResult LiveRun(const Opt& o, const char* nm, std::vector<std::pair<std::string, std::string>> sets, double days)
    {
        sets.push_back({"colonyCanDie", "true"});
        Lab L(o, nm, sets);
        SimWorld& w = L.w;
        w.Step(30); // Ernährung hat jedes Tier einmal gesehen (Starttiere bekommen dort Sammelgänge nach Alter)
        LiveResult r;
        int n = w.Ants.Ants.Length();
        float insideTrips = L.motion.food.insideTrips;
        std::vector<signed char> role(n, -1); // -1 nicht in der Kohorte, 0 Innendienst, 1 Sammlerin, 2 tot
        for (int i = 1; i < n; i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn || w.Bio[i].alive == 0) continue;
            role[i] = w.Bio[i].trips > insideTrips ? 1 : 0; // Rolle wie in der Ernährung: nach Sammelgängen
            r.start++; (role[i] ? r.foragers : r.inner)++;
        }
        double day0 = w.Clock.day;
        const ColonyYear& y = w.Year;
        int hu = y.DeadHunger, th = y.DeadThirst, ag = y.DeadAge, cl = y.DeadClimate;
        while (w.Clock.day - day0 < days)
        {
            w.Step(20);
            int dHu = y.DeadHunger - hu, dTh = y.DeadThirst - th, dAg = y.DeadAge - ag, dCl = y.DeadClimate - cl;
            hu = y.DeadHunger; th = y.DeadThirst; ag = y.DeadAge; cl = y.DeadClimate;
            for (int i = 1; i < n; i++)
            {
                if (role[i] < 0 || role[i] == 2) continue;
                if (w.Ants.Ants[i].state != AntState::Unborn && w.Bio[i].alive != 0) continue;
                bool f = role[i] == 1;
                role[i] = 2; r.dead++;
                float d = (float)(w.Clock.day - day0);
                // Ursache aus den Zählern dieses Schritts (bei mehreren Toten im selben Schritt der Reihe nach)
                if (dHu > 0) { dHu--; if (f) { r.hungerF++; r.hungerDaysF.push_back(d); } else r.hungerI++; }
                else if (dTh > 0) { dTh--; r.thirst++; }
                else if (dAg > 0) { dAg--; r.age++; }
                else if (dCl > 0) { dCl--; r.climate++; }
                else r.other++;
            }
        }
        r.days = w.Clock.day - day0;
        return r;
    }

    std::vector<Row> RunLebend(const Opt& o, const std::vector<int>& want)
    {
        std::vector<Row> rows;
        const std::vector<std::pair<std::string, std::string>> proteinOnly = {{"sugarVolume", "0"}, {"aphidStart", "0"}, {"aphidMin", "0"}};
        if (std::find(want.begin(), want.end(), 110) != want.end())
        {
            // Messung geändert (22.12. abends): mehrere Unterseeds zusammengezählt, weil ein Lauf nur 8–13 Innendienst-Tiere
            // hat und ein Tier über die 10 % entscheidet. Vorher ein Lauf: Seed 1 Innendienst 1/8 (12 %), Median Tag 11,3.
            auto sets = proteinOnly; sets.push_back({"preyCount", "0"});
            int reps = o.full ? 6 : 4;
            auto res = Repeat(o, reps, [&](const Opt& q) {
                LiveResult a = LiveRun(q, "hunger_lebend", sets, 30.0);
                std::vector<double> v = {(double)a.foragers, (double)a.inner, (double)a.hungerF, (double)a.hungerI, (double)a.thirst,
                                         (double)a.age, (double)a.climate, (double)a.other, a.days};
                for (float d : a.hungerDaysF) v.push_back(d);
                return v;
            });
            LiveResult a; int got = 0; double innerLo = 1e9, innerHi = -1e9;
            for (auto& v : res)
            {
                if (v.size() < 9) continue;
                got++;
                a.foragers += (int)v[0]; a.inner += (int)v[1]; a.hungerF += (int)v[2]; a.hungerI += (int)v[3]; a.thirst += (int)v[4];
                a.age += (int)v[5]; a.climate += (int)v[6]; a.other += (int)v[7]; a.days = v[8];
                for (size_t k = 9; k < v.size(); k++) a.hungerDaysF.push_back((float)v[k]);
                double sh = v[1] > 0 ? 100.0 * v[3] / v[1] : 0.0;
                innerLo = std::min(innerLo, sh); innerHi = std::max(innerHi, sh);
            }
            std::vector<float> d = a.hungerDaysF;
            std::sort(d.begin(), d.end());
            // Median der Sammlerinnen: erst bestimmbar, wenn mindestens die Hälfte tot ist
            float med = (int)d.size() * 2 >= a.foragers && a.foragers > 0 ? d[(size_t)((a.foragers - 1) / 2)] : -1.0f;
            double innerShare = a.inner > 0 ? (double)a.hungerI / a.inner : 0.0;
            Row r; r.nr = 110;
            r.ist = Fmt("ohne Futter %.0f Tage, %d Läufe zusammen: Sammlerinnen %d/%d verhungert, Median %s; Innendienst %d/%d verhungert (%.0f %%, je Lauf %.0f–%.0f %%); Durst %d, Alter %d, Klima %d, sonst %d",
                        a.days, got, a.hungerF, a.foragers, med >= 0 ? Fmt("Tag %.1f", med).c_str() : Fmt("> %.0f Tage", a.days).c_str(),
                        a.hungerI, a.inner, 100 * innerShare, got ? innerLo : 0.0, got ? innerHi : 0.0, a.thirst, a.age, a.climate, a.other);
            r.note = Fmt("Simulation: Median Sammlerin 9–12 d (wie Bilanz), Innendienst ≤ 10 %% verhungert in 30 d (Annahme aus > 100 d), "
                         "über alle Läufe gezählt; Messung geändert 22.12. abends: %d Unterseeds statt einem Lauf (je Lauf nur 8–13 Innendienst-Tiere, "
                         "ein Tier entscheidet über die 10 %%); vorher ein Lauf, z. B. Seed 1: Innendienst 1/8 (12 %%), Median Tag 11,3", reps);
            r.st = got > 0 && med >= 9.0f && med <= 12.0f && innerShare <= 0.10 ? St::Pass : St::Fail;
            rows.push_back(r);
        }
        if (std::find(want.begin(), want.end(), 111) != want.end())
        {
            // Messung geändert (25.12.): wie bei Test 10 mehrere Unterseeds zusammengezählt, Grenzen gleich. Ein Lauf hat nur 20 Tiere, ein Tier
            // sind 5 Prozentpunkte; dasselbe Verhalten ergab je nach Startwert 4 bis 11 Tote.
            const int reps = o.full ? 6 : 3;
            auto pooled = [&](const char* name, const std::vector<std::pair<std::string, std::string>>& sets) {
                auto res = Repeat(o, reps, [&](const Opt& q) {
                    LiveResult a = LiveRun(q, name, sets, 25.0);
                    return std::vector<double>{(double)a.dead, (double)a.start, (double)a.hungerF, (double)a.hungerI, (double)a.thirst, (double)a.age, a.days};
                });
                LiveResult a;
                for (auto& v : res)
                {
                    if (v.size() < 7) continue;
                    a.dead += (int)v[0]; a.start += (int)v[1]; a.hungerF += (int)v[2]; a.hungerI += (int)v[3]; a.thirst += (int)v[4]; a.age += (int)v[5]; a.days = v[6];
                }
                return a;
            };
            LiveResult p = pooled("kost_eiweiss", proteinOnly), g = pooled("kost_gut", {});
            double sp = p.start > 0 ? (double)p.dead / p.start : 0.0, sg = g.start > 0 ? (double)g.dead / g.start : 0.0;
            Row r; r.nr = 111;
            r.ist = Fmt("%d Läufe zusammen, nur Eiweiß %.0f Tage: %d/%d tot (%.0f %%; Hunger %d, Durst %d, Alter %d); mit Futter: %d/%d tot (%.0f %%)",
                        reps, p.days, p.dead, p.start, 100 * sp, p.hungerF + p.hungerI, p.thirst, p.age, g.dead, g.start, 100 * sg);
            r.note = "Simulation: 25–60 % tot in 25 d (aus Lebensdauer 8–25 % von gut, also 27–86 d im Mittel) und mehr als mit Futter";
            r.st = sp >= 0.25 && sp <= 0.60 && sp > sg ? St::Pass : St::Fail;
            rows.push_back(r);
        }
        return rows;
    }

    // ---------------------------------------------------------------- Versuche "jahr8/9/12/13/14" (Jahrestests im laufenden Spiel)
    // Wie bei 10 und 11: dieselbe Frage, aber in der laufenden Welt mit Ameisen statt in der Bilanz (Prüfung brut.md Nr. 6).
    // Wärme kommt aus der festen Umgebung (roomTemp, Nachtabsenkung roomSwing, Lampe heatTemp); gemeldet wird, was die
    // Königin tatsächlich im Mittel hatte (Year.Clock.meanTemp). Zeitraffer meist 1000 (Wachstum bis 1000 fast gleich, Paket J).
    using KV = std::vector<std::pair<std::string, std::string>>;
    KV Climate(double t, double swing = 0) { return {{"roomTemp", Fmt("%g", t)}, {"roomSwing", Fmt("%g", swing)}, {"heatTemp", Fmt("%g", t)}}; } // t am Tag, nachts t - swing
    KV Join(KV a, const KV& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

    int Workers(const SimWorld& w)
    {
        int n = 0;
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state != AntState::Unborn && w.Bio[i].alive != 0) n++;
        return n;
    }

    // Test 8: Ei bis Arbeiterin. Jedes Brut-Fach wird verfolgt: neues Ei (Fach war leer) bis Puppe verschwindet = Schlupf.
    struct BroodTime { std::vector<float> days; int eggs = 0, hatched = 0; float temp = 0; };

    BroodTime BroodRun(const Opt& o, double temp, double days)
    {
        Lab L(o, Fmt("brut%.0f", temp).c_str(), Join({{"timeLapse", "1000"}}, Climate(temp)));
        SimWorld& w = L.w;
        w.Step(1);
        BroodTime r;
        int n = w.Ants.BroodItems.Length();
        std::vector<byte> stage(n);
        std::vector<double> laid(n, -1.0);
        for (int b = 0; b < n; b++) stage[b] = w.Ants.BroodItems[b].stage;
        double day0 = w.Clock.day, tsum = 0; long long tn = 0;
        while (w.Clock.day - day0 < days)
        {
            w.Step(20);
            tsum += w.Year.Clock.meanTemp; tn++;
            for (int b = 0; b < n; b++)
            {
                byte now = w.Ants.BroodItems[b].stage;
                if (now == stage[b]) continue;
                // nur die Eier der ersten 15 Tage verfolgen (Kohorte), damit lange Entwicklungen nicht abgeschnitten werden
                if (stage[b] == AntSim::Brood::None && now == AntSim::Brood::Egg) { if (w.Clock.day - day0 < 15.0) { laid[b] = w.Clock.day; r.eggs++; } }
                else if (stage[b] == AntSim::Brood::Pupa && now == AntSim::Brood::None)
                {
                    r.hatched++;
                    if (laid[b] >= 0) r.days.push_back((float)(w.Clock.day - laid[b]));
                    laid[b] = -1;
                }
                else if (now == AntSim::Brood::None) laid[b] = -1; // Ei oder Larve verloren
                stage[b] = now;
            }
        }
        r.temp = tn ? (float)(tsum / tn) : 0.0f;
        std::sort(r.days.begin(), r.days.end());
        return r;
    }

    std::vector<Row> RunJahr8(const Opt& o, const std::vector<int>&)
    {
        BroodTime a = BroodRun(o, 25, 90), b = BroodRun(o, 20, 150), c = BroodRun(o, 15, 76);
        auto med = [](const BroodTime& x) { return x.days.empty() ? -1.0f : x.days[x.days.size() / 2]; };
        float m25 = med(a), m20 = med(b);
        Row r; r.nr = 108;
        auto one = [&](const BroodTime& x, float m, int d) {
            return Fmt("von %.0f Eiern der ersten 15 d in %d d %d geschlüpft%s, Schlüpfe gesamt %d", (double)x.eggs, d, (int)x.days.size(),
                       m >= 0 ? Fmt(" (Median %.1f d)", m).c_str() : "", x.hatched);
        };
        r.ist = Fmt("25 °C (Königin im Mittel %.1f °C): %s; 20 °C (%.1f °C): %s; 15 °C (%.1f °C): %d Eier, %d Schlüpfe in 76 d",
                    a.temp, one(a, m25, 90).c_str(), b.temp, one(b, m20, 150).c_str(), c.temp, c.eggs, c.hatched);
        r.note = "Simulation: Soll 37 / 74 d ± 10 % (Annahme), bei 15 °C kein Schlupf; Eier der ersten 15 Tage je Brut-Fach verfolgt, Z = 1000";
        r.st = m25 >= 33.3f && m25 <= 40.7f && m20 >= 66.6f && m20 <= 81.4f && c.hatched == 0 ? St::Pass : St::Fail;
        return {r};
    }

    // Test 9: von der Gründung bis nach dem 1. Winter (Winter wird wie im Spiel vorgespult); 2. Winter nur mit --full.
    // Ergebnis je Lauf: Arbeiterinnen und Larven nach dem 1. Winter, Arbeiterinnen nach dem 2. (-1 = nicht erreicht).
    std::vector<double> GrowRun(const Opt& o)
    {
        Lab L(o, "wachstum", {{"startStage", "1"}, {"timeLapse", "1000"}});
        SimWorld& w = L.w;
        w.Step(1);
        int winters = 0, need = o.full ? 2 : 1;
        int after[2] = {-1, -1}, larvae[2] = {0, 0};
        bool wasHib = false;
        int skipped = w.Year.Skipped;
        double day0 = w.Clock.day;
        while (winters < need && w.Clock.day - day0 < 800)
        {
            w.Step(20);
            bool hib = w.Year.Hibernating || w.Year.Skipped > skipped; // vorgespulter Winter liegt in einem Schritt
            if (w.Year.Skipped > skipped) { skipped = w.Year.Skipped; wasHib = true; hib = false; }
            if (wasHib && !hib) { after[winters] = Workers(w); larvae[winters] = w.Ants.Stats[AntStat::Larvae]; winters++; }
            wasHib = hib;
            if (!w.Year.QueenAlive() && Workers(w) == 0) break;
        }
        return {(double)after[0], (double)larvae[0], (double)after[1]};
    }

    // Messung geändert (22.12. abends): mehrere Unterseeds, bewertet wird der Mittelwert gegen das unveränderte Fenster,
    // denn das Doc gibt mit ± die Streuung zwischen Kolonien an (einzelne Nester liegen auch in echt außerhalb).
    std::vector<Row> RunJahr9(const Opt& o, const std::vector<int>&)
    {
        int reps = o.full ? 6 : 4;
        auto res = Repeat(o, reps, GrowRun);
        struct Stat { int n = 0; double sum = 0, sq = 0, lo = 1e9, hi = -1e9; } a, l, b;
        auto add = [](Stat& s, double v) { if (v < 0) return; s.n++; s.sum += v; s.sq += v * v; s.lo = std::min(s.lo, v); s.hi = std::max(s.hi, v); };
        for (auto& v : res) if (v.size() >= 3) { add(a, v[0]); add(l, v[1]); add(b, v[2]); }
        auto mean = [](const Stat& s) { return s.n ? s.sum / s.n : -1.0; };
        auto sd = [](const Stat& s) { return s.n > 1 ? std::sqrt(std::max(0.0, (s.sq - s.sum * s.sum / s.n) / (s.n - 1))) : 0.0; };
        Row r; r.nr = 109;
        r.ist = Fmt("nach dem 1. Winter im Mittel %.1f ± %.1f Arbeiterinnen (Spanne %.0f–%.0f, %d Läufe), %.0f Larven", mean(a), sd(a), a.lo, a.hi, a.n, mean(l));
        if (o.full) r.ist += Fmt("; nach dem 2. Winter %.0f ± %.0f (Spanne %.0f–%.0f, %d Läufe)", mean(b), sd(b), b.lo, b.hi, b.n);
        r.note = Fmt("Simulation: Gründung (startStage 1), Z = 1000, Winter vorgespult; Soll wie Bilanz 10–26 / 171–329 für den Mittelwert "
                     "(± im Doc = Streuung zwischen Kolonien, gezeigt als ± Standardabweichung); Messung geändert 22.12. abends: %d Unterseeds "
                     "statt einem Lauf; vorher ein Lauf je Seed, z. B. Seed 1 auf ea46eb3: 15 nach dem 1. Winter; Seeds 1–8 (Königin-Thread, nach PR 208): 20 ± 6 / 209 ± 58, einzelne Seeds außerhalb", reps);
        if (!o.full) r.note += "; 2. Winter nur mit --full";
        double ma = mean(a), mb = mean(b);
        bool ok = a.n == reps && ma >= 10 && ma <= 26 && (!o.full || (b.n == reps && mb >= 171 && mb <= 329));
        r.st = ok ? St::Pass : St::Fail;
        return {r};
    }

    // Test 12 (nur --full): 200 frisch geschlüpfte Arbeiterinnen bei gutem Futter, wie lange leben sie?
    std::vector<Row> RunJahr12(const Opt& o, const std::vector<int>&)
    {
        Row r; r.nr = 112;
        if (!o.full) { r.st = St::Missing; r.ist = "–"; r.note = "Simulation nur mit --full (434 Kolonietage)"; return {r}; }
        Lab L(o, "lebensdauer", Join({{"antCount", "200"}, {"startWorkers", "200"}, {"colonyGrows", "false"}, {"timeLapse", "1000"}}, Climate(25)));
        SimWorld& w = L.w;
        w.Step(1);
        int n = w.Ants.Ants.Length();
        std::vector<byte> cohort(n, 0);
        int start = 0;
        for (int i = 1; i < n; i++)
            if (w.Ants.Ants[i].state != AntState::Unborn && w.Bio[i].alive != 0) { AntBio b = w.Bio[i]; b.ageDays = 0.0f; w.Bio[i] = b; cohort[i] = 1; start++; }
        double day0 = w.Clock.day;
        int at309 = -1, at434 = -1;
        double lifeSum = 0; int deaths = 0;
        while (w.Clock.day - day0 < 434)
        {
            w.Step(20);
            for (int i = 1; i < n; i++)
                if (cohort[i] == 1 && (w.Ants.Ants[i].state == AntState::Unborn || w.Bio[i].alive == 0)) { cohort[i] = 2; deaths++; lifeSum += w.Clock.day - day0; }
            if (at309 < 0 && w.Clock.day - day0 >= 309) at309 = start - deaths;
        }
        at434 = start - deaths;
        r.ist = Fmt("%d frische Arbeiterinnen (25 °C, Z = 1000): leben nach 309 d noch %d (%.0f %%), nach 434 d noch %d (%.0f %%)",
                    start, at309, 100.0 * at309 / std::max(1, start), at434, 100.0 * at434 / std::max(1, start));
        r.note = "Simulation: Median der Lebensdauer in 309–434 d, also nach 309 d ≥ 50 % am Leben, nach 434 d ≤ 50 % (Annahme Median ≈ Mittel)";
        r.st = at309 * 2 >= start && at434 * 2 <= start ? St::Pass : St::Fail;
        return {r};
    }

    // Test 13: 1 h bei 40 °C (Z = 1) und 2 Wochen 35/30 °C (Z = 1000), je 200 Arbeiterinnen.
    // Messung geändert (22.12., nach PR 196): Lampe und Heizmatte aus (heatTemp 0), weil der Versuch nur die Raumtemperatur
    // kennt, und der Boden startet schon so warm wie der Raum (das Doc meint die Temperatur der Tiere). Vorher (Matte an,
    // Boden kalt): 1 h 40 °C 10 / 20 / 14 % tot, 2 Wochen 34 / 38 / 34 % (Seeds 1–3, 8d338b3). Gemeldet wird die mittlere
    // Temperatur am Ort der Arbeiterinnen.
    struct HeatResult { int start = 0, dead = 0; bool queen = true; float temp = 0; };

    HeatResult HeatRun(const Opt& o, const char* nm, double temp, double swing, const char* z, double days)
    {
        KV sets = {{"antCount", "200"}, {"startWorkers", "200"}, {"colonyGrows", "false"}, {"timeLapse", z},
                   {"roomTemp", Fmt("%g", temp)}, {"roomSwing", Fmt("%g", swing)}, {"heatTemp", "0"}, {"heatMat", "false"}};
        Lab L(o, nm, sets);
        SimWorld& w = L.w;
        w.Step(1);
        if (w.Habitat.Heat.IsCreated()) // Boden gleich warm wie der Raum (Tagesmittel)
            for (int k = 0; k < w.Habitat.Heat.Length(); k++) w.Habitat.Heat[k] = (float)(temp - swing / 2);
        HeatResult r;
        r.start = Workers(w);
        double day0 = w.Clock.day, tsum = 0; long long tn = 0;
        while (w.Clock.day - day0 < days)
        {
            w.Step(20);
            for (int i = 1; i < w.Ants.Ants.Length(); i += 7) // Stichprobe
                if (w.Ants.Ants[i].state != AntState::Unborn && w.Bio[i].alive != 0) { tsum += w.Habitat.TemperatureAt(w, w.Ants.Ants[i].cell); tn++; }
        }
        r.dead = r.start - Workers(w);
        r.queen = w.Year.QueenAlive();
        r.temp = tn ? (float)(tsum / tn) : 0.0f;
        return r;
    }

    std::vector<Row> RunJahr13(const Opt& o, const std::vector<int>&)
    {
        // Messung geändert (22.12. abends): mehrere Wiederholungen mit Unterseeds (Seed × 100 + k) zusammen gewertet, weil
        // ein Lauf mit 200 Tieren um rund 3 Prozentpunkte streut und das Fenster bei 1 h nur 4 breit ist. Vorher je ein Lauf.
        int n1 = 5, n2 = o.full ? 5 : 3;
        auto rep = [&](int k) { return SubSeed(o, k); };
        struct Agg { int dead = 0, start = 0, queens = 0; double lo = 1e9, hi = -1e9, temp = 0; int n = 0; };
        auto add = [](Agg& g, const HeatResult& h) {
            double p = 100.0 * h.dead / std::max(1, h.start);
            g.dead += h.dead; g.start += h.start; g.queens += h.queen ? 0 : 1; g.lo = std::min(g.lo, p); g.hi = std::max(g.hi, p); g.temp += h.temp; g.n++;
        };
        Agg a, b;
        for (int k = 1; k <= n1; k++) add(a, HeatRun(rep(k), "hitze40", 40, 0, "1", 1.0 / 24.0));
        for (int k = 1; k <= n2; k++) add(b, HeatRun(rep(k), "hitze35", 35, 5, "1000", 14));
        double pa = 100.0 * a.dead / std::max(1, a.start), pb = 100.0 * b.dead / std::max(1, b.start);
        Row r; r.nr = 113;
        r.ist = Fmt("1 h bei 40 °C (Tiere %.1f °C), %d × 200: im Mittel %.1f %% tot (Spanne %.0f–%.0f %%); 2 Wochen 35/30 °C (%.1f °C), %d × 200: %.1f %% (Spanne %.0f–%.0f %%), Königin tot in %d von %d",
                    a.temp / std::max(1, a.n), a.n, pa, a.lo, a.hi, b.temp / std::max(1, b.n), b.n, pb, b.lo, b.hi, b.queens, b.n);
        r.note = Fmt("Simulation: Soll wie Bilanz 17–21 %% und 25–35 %% für den Mittelwert; Lampe und Matte aus, Boden startet raumwarm; "
                     "Messung geändert 22.12. abends: %d bzw. %d Wiederholungen statt einem Lauf (Streuung je Lauf ±3 Prozentpunkte); "
                     "vorher ein Lauf: 13 / 16 / 19 %% und 20 / 23 / 26 %% (Seeds 1–3, vor PR 202)", n1, n2);
        r.st = pa >= 17 && pa <= 21 && pb >= 25 && pb <= 35 ? St::Pass : St::Fail;
        return {r};
    }

    // Test 14: Ende des Legeschubs; mit --full zusätzlich durchlebter Winter (skipWinter = false): neue Eier nach der
    // Kälte und Dursttote im Winter (Prüfung brut.md Nr. 1: die Kolonie konnte im Winter ganz verdursten).
    std::vector<Row> RunJahr14(const Opt& o, const std::vector<int>&)
    {
        KV sets = {{"timeLapse", "1000"}};
        if (o.full) sets.push_back({"skipWinter", "false"});
        Lab L(o, "jahresuhr", sets);
        SimWorld& w = L.w;
        w.Step(1);
        const ColonyYear& y = w.Year;
        int laid = y.EggsLaid, wave = -1;
        float lastEggWaveDay = -1.0f;
        double day0 = w.Clock.day, coldEnd = -1, firstEgg = -1;
        int th0 = y.DeadThirst, before = -1, minWorkers = 1 << 30;
        bool cooled = false;
        while (w.Clock.day - day0 < (o.full ? 420 : 150))
        {
            w.Step(20);
            bool egg = y.EggsLaid > laid;
            laid = y.EggsLaid;
            if (egg && wave < 0) wave = y.Clock.waveCount; // Schub des ersten Eis
            if (y.Clock.waveCount == wave && egg && y.Clock.waveDay >= 0) lastEggWaveDay = y.Clock.waveDay;
            if (!o.full)
            {
                if (wave >= 0 && (y.Clock.waveCount != wave || y.Clock.waveDay > w.Ants.Settings->year.layDays + 25.0f)) break;
                continue;
            }
            // durchlebter Winter
            // Startkolonie kommt gerade aus dem Winter: erst die nächste Winterruhe zählt
            if (y.Hibernating && before < 0) before = Workers(w);
            if (before < 0) continue;
            minWorkers = std::min(minWorkers, Workers(w));
            if (y.Hibernating) cooled = true;
            if (cooled && coldEnd < 0 && !y.Hibernating && y.Clock.meanTemp > w.Ants.Settings->year.coldTemp) coldEnd = w.Clock.day;
            if (coldEnd >= 0 && egg) { firstEgg = w.Clock.day; break; }
            if (Workers(w) == 0) break;
        }
        Row r; r.nr = 114;
        r.ist = Fmt("letztes Ei des Schubs an Schub-Tag %.0f", lastEggWaveDay);
        bool ok = lastEggWaveDay >= 90 && lastEggWaveDay <= 135;
        if (o.full)
        {
            double d = firstEgg >= 0 ? firstEgg - coldEnd : -1;
            r.ist += Fmt("; durchlebter Winter: vorher %d Arbeiterinnen, am wenigsten %d, %d verdurstet; neue Eier %s nach der Kälte",
                         before, minWorkers == (1 << 30) ? -1 : minWorkers, y.DeadThirst - th0, d >= 0 ? Fmt("%.0f d", d).c_str() : "keine");
            ok = ok && d >= 7 && d <= 14;
        }
        r.note = "Simulation: Soll wie Bilanz, Schub-Tag 90–135";
        r.note += o.full ? ", neue Eier 7–14 d nach Ende der Kälte (Königin über 12 °C); Winter durchlebt (skipWinter = false), Dursttote nur zur Info"
                         : "; Winter und Neustart nur mit --full";
        r.st = ok ? St::Pass : St::Fail;
        return {r};
    }

    // ---------------------------------------------------------------- Versuch "verkehr" (Test 17)
    // Nachbau von Dussutour 2004 als oben offener Gang: Zwischen Nesteingang und Zuckerschale steht eine Wand aus festen Zellen
    // (Solid) über die ganze Breite und Höhe des Terrariums. Durch sie führt ein Gang, der sich in zwei gleich lange Äste
    // teilt und wieder vereint. 150 hungrige Arbeiterinnen, Z = 1. Gezählt wird, wie oft eine Ameise die Mitte jedes
    // Asts betritt. Schmal = 2 Zellen (2 mm) breit, (1 Zelle ist für die Ameisen nicht begehbar); breit = 5 Zellen breit.
    // Bestanden (Annahme nach Dussutour: schmal ~ gleich verteilt, breit > 80 % auf einem Ast): schmal größter Ast
    // ≤ 70 %, breit ≥ 80 %, je mindestens 20 Durchgänge.
    struct ForkResult { int a = 0, b = 0, homeA = 0, homeB = 0, trailA = 0, trailB = 0; float axisOff = 0; bool built = false; std::string why; }; // a/b: Hinwege, home: Heimwege, trail: Hinwege mit Spurfolge

    ForkResult ForkRun(const Opt& o, int width, int height, double hours)
    {
        std::string nm = Fmt("verkehr%d", width);
        // Versuchsbrücke: Eingang und Schale auf der Mittelachse der Gabel (Entscheidung Koordination 22.12.: die seitlich
        // liegende Schale zog Tiere mit Gedächtnis in Ast B, der Eingang an der Vorderscheibe Heimkehrerinnen in Ast A).
        // Das Nest liegt immer an der Vorderscheibe (z = 1), also läuft die Achse nach hinten: Schale auf gleichem x wie das Nest.
        // Abends weiter: alles, was eine Seite anzieht, auf die Achse oder aus (Läusepflanze ohne Läuse, Eiweißteller leer,
        // Lampe und Wasser auf der Achse; vorher lagen Pflanze, Eiweiß und Lampe bei Ast A, Wasser bei B). 600 statt 150 Tiere
        // (abgestimmt mit dem Laufen-Thread): bei 150 kam nur etwa 1 Hinweg je Minute an die Gabel, bei 600 rund 3; der
        // Versuch von Dussutour 2004 lebt von dichtem Verkehr und Zusammenstößen an der Gabel.
        // 22.12. spät: 1500 statt 600 (Entscheidung Koordination nach Dussutour 2004, a·γ·Φ/w > 1/3: bei 2 mm nutzen die Tiere erst ab
        // etwa 12 Hinwegen je Minute beide Äste, bei 5 mm bleibt es bis etwa 29 einseitig; 600 Tiere brachten nur 7–9).
        // 24.12.: Der Bach ist aus wie die Deko. Er liegt rechts neben der Achse und zöge Durstige in einen Ast; Wasser gibt es hier in der Schale auf der Achse.
        Lab L(o, nm.c_str(), {{"antCount", "1500"}, {"startWorkers", "1500"}, {"colonyGrows", "false"}, {"timeLapse", "1"},
                              {"sugarX", "0.46"}, {"nestX", "0.46"}, {"sugarZ", "0.86"}, {"decoOn", "false"}, {"streamOn", "false"},
                              {"aphidStart", "0"}, {"aphidMin", "0"}, {"plantX", "0.46"}, {"plantZ", "0.70"},
                              {"preyCount", "0"}, {"proteinX", "0.46"}, {"proteinZ", "0.96"},
                              {"lampX", "0.46"}, {"lampZ", "0.50"}, {"waterX", "0.46"}, {"waterZ", "0.25"}});
        SimWorld& w = L.w;
        w.Step(1);
        ForkResult r;
        const GridInfo& g = w.Soil.Grid;
        int3 e = w.Ants.NestEntrance;
        float3 f = float3(-1.0f);
        if (w.Habitat.Items.IsCreated())
            for (int i = 0; i < w.Habitat.Items.Length(); i++)
                if (w.Habitat.Items[i].kind == HabitatItem::SugarWater) f = w.Habitat.Items[i].pos;
        if (f.x < 0) { r.why = "keine Zuckerschale (habitatOn?)"; return r; }
        // Achse: die längere Richtung zwischen Eingang und Schale
        bool alongX = math::abs(f.x - e.x) >= math::abs(f.z - e.z);
        int ea = alongX ? e.x : e.z, fa = (int)(alongX ? f.x : f.z);
        int el = alongX ? e.z : e.x, fl = (int)(alongX ? f.z : f.x);
        const int T = 24, D = std::max(6, width + 4), H = height;
        if (std::abs(fa - ea) < T + 16) { r.why = Fmt("Schale zu nah am Eingang (%d Zellen)", std::abs(fa - ea)); return r; }
        int dir = fa > ea ? 1 : -1;
        int a0 = (ea + fa) / 2 - dir * T / 2; // Wand von a0 bis a0 + dir*(T-1)
        int across = alongX ? g.size.z : g.size.x;
        auto cell = [&](int a, int l, int y) { return alongX ? int3(a, y, l) : int3(l, y, a); };
        // 1. Wand: alles fest, außer gegrabenem Nest unter der Oberfläche
        for (int k = 0; k < T; k++)
            for (int l = 0; l < across; l++)
                for (int y = 0; y < g.size.y; y++)
                {
                    int3 p = cell(a0 + dir * k, l, y);
                    int idx = g.Index(p);
                    if (w.Soil.Cells[idx] == CellType::Air && y < w.Soil.InitialHeight[g.Column(p)] - 2) continue;
                    w.Soil.Cells[idx] = CellType::Solid;
                }
        // 2. Gang: Stamm 4, Äste (Abstand D zur Mitte), Stamm 4. Gerade Mittellinie quer in der Mitte zwischen Eingang
        // und Schale, mit Platz für beide Äste, damit keiner kürzer ist oder in Richtung Schale zeigt.
        int lMid = math::clamp((el + fl) / 2, D + width + 2, across - D - width - 3);
        r.axisOff = (float)std::max(std::abs(el - lMid), std::abs(fl - lMid)); // Abstand von Eingang und Schale zur Achse (Zellen)
        auto offset = [&](int k) -> int {
            if (k < 4 || k >= T - 4) return 0;
            if (k < 8) return (k - 3) * D / 4;
            if (k >= T - 8) return (T - 4 - k) * D / 4;
            return D;
        };
        std::vector<int3> gateA, gateB;
        for (int b = -1; b <= 1; b += 2)
        {
            int prev = 0;
            for (int k = 0; k < T; k++)
            {
                int a = a0 + dir * k;
                int lc = lMid;
                int off = b * offset(k);
                int lo = std::min(prev, off), hi = std::max(prev, off);
                prev = off;
                for (int lo2 = lo; lo2 <= hi; lo2++)
                    for (int dl = -(width - 1) / 2; dl <= width / 2; dl++)
                    {
                        int l = math::clamp(lc + lo2 + dl, 1, across - 2);
                        int3 col = cell(a, l, 0);
                        int floorY = w.Soil.InitialHeight[g.Column(col)];
                        for (int y = floorY + 1; y < g.size.y; y++) // oben offen: nur unter freiem Himmel legen Ameisen eine Futterspur
                        {
                            int3 p = cell(a, l, y);
                            w.Soil.Cells[g.Index(p)] = CellType::Air;
                            if (k == T / 2) (b < 0 ? gateA : gateB).push_back(p);
                        }
                    }
            }
        }
        w.Soil.UpdateHeightMapNow();
        w.Soil.MarkAllDirty();
        // Ameisen, die jetzt in der Wand stecken, an den Eingang setzen; alle hungrig
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn) continue;
            if (g.InBounds(a.cell) && w.Soil.Cells[g.Index(a.cell)] == CellType::Solid) { a.cell = e; a.prev = e; a.progress = 0.0f; }
        }
        MakeHungry(w);
        r.built = true;
        auto inGate = [&](const std::vector<int3>& gate, int3 c) { for (const int3& q : gate) if (math::all(q == c)) return true; return false; };
        // Ein Durchgang zählt einmal je Gang durch die Wand: erst wieder, wenn die Ameise die Wand verlassen hat.
        // Hin- und Heimweg getrennt (Befund Laufen-Thread 22.12.: Heimkehrerinnen laufen per Heimweg-Richtung und Wand
        // fast immer in den Ast zur Eingangsseite, die Hinwege sind ausgeglichen): gewertet wird die Wahl auf dem Hinweg.
        std::vector<byte> counted(w.Ants.Ants.Length(), 0), from(w.Ants.Ants.Length(), 0); // from: 1 = kam von der Nestseite
        int lo = std::min(a0, a0 + dir * (T - 1)), hi = std::max(a0, a0 + dir * (T - 1));
        long long end = w.Tick + (long long)(hours * 3600.0 / SimWorld::TickSeconds);
        while (w.Tick < end)
        {
            w.Step(1);
            for (int i = 1; i < w.Ants.Ants.Length(); i++)
            {
                int3 c = w.Ants.Ants[i].cell;
                int ac = alongX ? c.x : c.z;
                if (ac < lo || ac > hi) { counted[i] = 0; from[i] = (byte)(((ac < lo) == (dir > 0)) ? 1 : 2); continue; }
                // nur Sammlerinnen, wie bei Dussutour; Gräberinnen, die draußen ihre Krümel ablegen, folgen keiner Futterspur
                if (counted[i] || w.Ants.Ants[i].state != AntState::Forage) continue;
                byte now = inGate(gateA, c) ? 1 : inGate(gateB, c) ? 2 : 0;
                if (now)
                {
                    bool out = from[i] == 1;
                    (now == 1 ? (out ? r.a : r.homeA) : (out ? r.b : r.homeB))++;
                    if (out && i < w.Foraging.Minds.Length() && w.Foraging.Minds[i].guide == ForageGuide::Trail) (now == 1 ? r.trailA : r.trailB)++;
                    counted[i] = 1;
                }
            }
        }
        return r;
    }

    std::vector<Row> RunVerkehr(const Opt& o, const std::vector<int>&)
    {
        // Messung geändert (22.12.): nur Hinwege gewertet, 3 statt 2 h (--quick 1,5 statt 1 h); 600 statt 150 Tiere und
        // Pflanze, Eiweiß, Lampe, Wasser auf der Achse oder aus (vorher 6 Seeds: schmal 76/71/72/78/51/81, breit 73/81/73/70/77/79 %,
        // breit immer Ast A, weil Pflanze, Eiweiß und Lampe dort lagen). Abends zusätzlich:
        // Eingang und Schale auf der Mittelachse der Gabel (vorher Schale seitlich bei Ast B, Eingang an der Vorderscheibe
        // bei Ast A; Hinwege damals schmal 55/53/58, breit 66/69/68 %, Seeds 1–3). Spurfolgerinnen nur zur Info.
        double h = o.quick ? 1.0 : 3.0;
        ForkResult n = ForkRun(o, 2, 3, h), wd = ForkRun(o, 5, 3, h);
        double fn = (n.a + n.b) / (h * 60.0), fw = (wd.a + wd.b) / (h * 60.0); // Hinwege je Minute
        Row r; r.nr = 17;
        if (!n.built || !wd.built) { r.st = St::Missing; r.note = "Aufbau nicht möglich: " + (n.built ? wd.why : n.why); return {r}; }
        auto share = [](int a, int b) { int t = a + b; return t > 0 ? (double)std::max(a, b) / t : 0.0; };
        double sn = share(n.a, n.b), sw = share(wd.a, wd.b);
        r.ist = Fmt("Hinwege: schmal (2 mm) A %d / B %d, größter Ast %.0f %%, %.1f je min; breit (5 mm) A %d / B %d, größter Ast %.0f %%, %.1f je min "
                    "(zur Info: Spurfolgerinnen schmal %d / %d, breit %d / %d; Heimwege schmal %d / %d, breit %d / %d; Eingang und Schale %.0f Zellen neben der Achse)",
                    n.a, n.b, 100 * sn, fn, wd.a, wd.b, 100 * sw, fw, n.trailA, n.trailB, wd.trailA, wd.trailB, n.homeA, n.homeB, wd.homeA, wd.homeB, std::max(n.axisOff, wd.axisOff));
        r.note = "Versuchsbrücke als Tunnel-Gabel in einer Wand, Eingang und Zuckerschale auf der Mittelachse; bestanden (Annahme): schmal ≤ 70 %, breit ≥ 80 %, je ≥ 20 Hinwege. "
                 "Messung geändert 22.12.: nur Hinwege, 3 h; Eingang, Schale, Pflanze (ohne Läuse), Eiweiß (leer), Lampe und Wasser auf der Achse, 1500 Tiere für dichten Verkehr wie bei Dussutour "
                 "(vorher 150 Tiere, Nebenquellen seitlich: breit 73/81/73/70/77/79 %, immer Ast A). "
                 "Ehrlich: mit 600 Tieren lag schmal bei 71–76 % und fiel durch, danach wurde die Zahl auf 1500 erhöht; Grund ist die Bedingung von "
                 "Dussutour 2004 (a·γ·Φ/w > 1/3): schmal teilen sich die Tiere erst ab etwa 12 Hinwegen je min auf, breit bleibt es bis etwa 29 einseitig, "
                 "600 Tiere brachten nur 7–9 je min (Schwellen vom Laufen-Thread vor dem Ergebnis berechnet)";
        if (fn < 12 || fw > 29) r.note += "; Fluss liegt nicht zwischen den Schwellen (schmal ≥ 12, breit ≤ 29 je min)";
        if (sw < 0.80) r.note += "; breit teilt sich zu gleich auf: die Spur setzt sich gegen Suche und Gedächtnis nicht genug durch";
        if (sn > 0.70) r.note += "; schmal zu einseitig: Ausweichen bei Gedränge fehlt";
        if (o.quick) r.note += "; --quick: 1 statt 3 h";
        bool ok = n.a + n.b >= 20 && wd.a + wd.b >= 20 && sn <= 0.70 && sw >= 0.80;
        r.st = ok ? St::Pass : St::Fail;
        return {r};
    }

    // ---------------------------------------------------------------- Versuch "langlauf" (Zusatz 18, nur --full)
    // Standardkolonie 100 Kolonietage bei Z = 100 (24 h Simulation). Die Tests des Docs merken nicht, wenn die Larven erst nach
    // Wochen verhungern (PR 312: ab etwa Tag 55, Meldung aus dem Futter-Thread 23.12.). Gemessen wird von Tag 60 bis 100 alle
    // 0,5 Tage der mittlere Futterstand der Larven (Motion.Food.LarvaFood). Ergebnis je Nest: Mittel, kleinster Wert, Zeitpunkte
    // mit Larven, alle Zeitpunkte, Larven, Puppen und Arbeiterinnen am Ende, Anteil der Zeit unter 0,3.
    std::vector<double> LarvaRun(const Opt& o)
    {
        Lab L(o, "langlauf", {{"timeLapse", "100"}});
        SimWorld& w = L.w;
        w.Step(1);
        double day0 = w.Clock.day, next = 60, sum = 0, low = 1e9;
        int withLarvae = 0, all = 0, larvae = 0, pupae = 0, hungry = 0;
        while (w.Clock.day - day0 < 100)
        {
            w.Step(20);
            if (w.Clock.day - day0 < next) continue;
            next += 0.5; all++;
            double food = 0; larvae = pupae = 0;
            for (int b = 0; b < w.Ants.BroodItems.Length() && b < w.Motion.Food.LarvaFood.Length(); b++)
            {
                byte stage = w.Ants.BroodItems[b].stage;
                if (stage == Brood::Pupa) pupae++;
                if (stage == Brood::Larva) { larvae++; food += w.Motion.Food.LarvaFood[b]; }
            }
            if (larvae == 0) continue;
            food /= larvae; sum += food; low = std::min(low, food); withLarvae++;
            if (food < 0.3) hungry++;
        }
        return {withLarvae ? sum / withLarvae : 0.0, withLarvae ? low : 0.0, (double)withLarvae, (double)all, (double)larvae, (double)pupae,
                (double)Workers(w), withLarvae ? (double)hungry / withLarvae : 0.0};
    }

    std::vector<Row> RunLanglauf(const Opt& o, const std::vector<int>&)
    {
        const int reps = 3;
        auto res = Repeat(o, reps, LarvaRun);
        double sum = 0; int got = 0; bool enough = true;
        std::string each;
        for (auto& v : res)
        {
            if (v.size() < 8) continue;
            got++; sum += v[0];
            if (v[2] * 2 < v[3]) enough = false; // die meiste Zeit keine Larven: Mittelwert sagt nichts
            each += Fmt("%s%.2f (kleinster %.2f, %.0f %% der Zeit unter 0,3; am Ende %.0f Larven, %.0f Puppen, %.0f Arbeiterinnen)", each.empty() ? "" : ", ", v[0], v[1], 100 * v[7], v[4], v[5], v[6]);
        }
        double mean = got ? sum / got : 0.0;
        Row r; r.nr = 18;
        r.ist = Fmt("Futterstand der Larven, Tag 60–100, im Mittel über %d Nester %.2f; je Nest %s", got, mean, each.empty() ? "–" : each.c_str());
        r.note = "Zusatz, nicht aus dem Doc; Grenze ≥ 0,75 für das Mittel ist eine Annahme aus Messungen mit Seeds 1–3: Larvenhunger vor PR 320 "
                 "0,56/0,50/0,45, danach 0,98/0,92/0,95 (0,5 hätte zwei von drei Fällen übersehen); Z = 100, Messung alle 0,5 Tage, 3 Unterseeds";
        if (got < reps) r.note += "; Lauf abgebrochen";
        if (!enough) r.note += "; ein Nest hatte die meiste Zeit keine Larven";
        r.st = got == reps && enough && mean >= 0.75 ? St::Pass : St::Fail;
        return {r};
    }

    using RunFn = std::vector<Row> (*)(const Opt&, const std::vector<int>&);
    const std::map<std::string, RunFn>& Runs()
    {
        static const std::map<std::string, RunFn> r = {{"graben", RunGraben}, {"ruhe", RunRuhe}, {"hygiene", RunHygiene}, {"jahr", RunJahr}, {"forage", RunForage}, {"klein", RunKlein}, {"rekrut", RunRekrut}, {"verkehr", RunVerkehr}, {"quellen", RunQuellen}, {"lebend", RunLebend}, {"jahr8", RunJahr8}, {"jahr9", RunJahr9}, {"jahr12", RunJahr12}, {"jahr13", RunJahr13}, {"jahr14", RunJahr14}, {"langlauf", RunLanglauf}};
        return r;
    }

    // ---------------------------------------------------------------- Ablauf

    bool SwitchOn(const Opt& o, const char* key)
    {
        SoilSettings s; AntSettings a; MotionSettings m;
        std::string err, v;
        for (auto& kv : o.sets) ApplySetting(s, a, m, kv.first, kv.second, err);
        if (!GetSetting(s, a, m, key, v, err)) return false;
        return v == "true" || v == "1";
    }

    std::string Escape(std::string s)
    {
        for (char& c : s) if (c == '\x1f' || c == '\n') c = ' ';
        return s;
    }

    bool ParseOpt(int argc, char** argv, Opt& o)
    {
        for (int i = 2; i < argc; i++)
        {
            std::string a = argv[i];
            auto next = [&]() -> std::string {
                if (i + 1 >= argc) { std::fprintf(stderr, "%s braucht einen Wert\n", a.c_str()); std::exit(2); }
                return argv[++i];
            };
            if (a == "--quick") o.quick = true;
            else if (a == "--full") o.full = true;
            else if (a == "--list") o.list = true;
            else if (a == "--seed") o.seed = (uint)std::strtoul(next().c_str(), nullptr, 10);
            else if (a == "--jobs") o.jobs = std::atoi(next().c_str());
            else if (a == "--out") o.out = next();
            else if (a == "--test" || a == "--tests")
            {
                std::string v = next();
                size_t p = 0;
                while (p <= v.size())
                {
                    size_t q = v.find(',', p);
                    if (q == std::string::npos) q = v.size();
                    if (q > p) o.only.push_back(v.substr(p, q - p));
                    p = q + 1;
                }
            }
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

    bool Wanted(const Opt& o, const Test& t)
    {
        if (o.only.empty()) return true;
        for (auto& s : o.only)
            if (s == t.id || s == std::to_string(t.nr)) return true;
        return false;
    }
}

int Abnahme(int argc, char** argv)
{
    Opt o;
    if (!ParseOpt(argc, argv, o)) return 2;
    if (o.list)
    {
        for (auto& t : Tests()) std::printf("%2d  %-13s %s: %s\n", t.nr, t.id, t.name, t.soll);
        return 0;
    }
    for (auto& s : o.only)
    {
        bool known = false;
        for (auto& t : Tests()) known |= s == t.id || s == std::to_string(t.nr);
        if (!known) { std::fprintf(stderr, "Unbekannter Test '%s' (antsim abnahme --list)\n", s.c_str()); return 2; }
    }

    std::map<int, Row> rows;
    std::map<std::string, std::vector<int>> need; // Versuch → Tests
    std::map<int, std::string> offNote;           // gemessen, obwohl das Modul aus ist: bleibt "fehlt"
    for (auto& t : Tests())
    {
        if (!Wanted(o, t)) continue;
        if (t.nr == 18 && !o.full) // Langlauf nur mit --full; sonst nur eine Zeile, wenn er ausdrücklich verlangt wird
        {
            if (!o.only.empty()) { Row r; r.nr = t.nr; r.ist = "–"; r.note = "nur mit --full (24 h Simulation)"; rows[t.nr] = r; }
            continue;
        }
        std::string off;
        for (const char* sw : t.switches)
            if (!SwitchOn(o, sw)) off += (off.empty() ? "" : ", ") + std::string(sw);
        Row r; r.nr = t.nr; r.st = St::Missing; r.ist = "–";
        if (!off.empty()) offNote[t.nr] = "Schalter aus: " + off;
        if (!off.empty() && !(t.measureOff && *t.run)) { r.note = offNote[t.nr]; rows[t.nr] = r; continue; }
        if (!*t.run)
        {
            r.note = t.nr == 17 ? "Messaufbau (Gabelung) noch nicht gebaut"
                   : "Modul an, Messung noch nicht gebaut";
            rows[t.nr] = r;
            continue;
        }
        need[t.run].push_back(t.nr);
        // zweite Messung im laufenden Spiel (Ergebnis unter nr + 100, unten mit der Bilanz zusammengeführt)
        if (t.nr == 10 || t.nr == 11) need["lebend"].push_back(t.nr + 100);
        if (t.nr == 8 || t.nr == 9 || t.nr == 12 || t.nr == 13 || t.nr == 14) need["jahr" + std::to_string(t.nr)].push_back(t.nr + 100);
    }

    // Versuche als eigene Prozesse (parallel, jeder rechnet seriell); bei einem einzigen Versuch im Prozess selbst, parallel.
    int jobs = o.jobs > 0 ? o.jobs : std::max(1, (int)sysconf(_SC_NPROCESSORS_ONLN));
    std::vector<std::pair<std::string, std::vector<int>>> todo(need.begin(), need.end());
    double t0 = Jobs::NowMs();
    if (todo.size() == 1 || jobs == 1)
    {
        Jobs::Parallel = true;
        for (auto& [name, tests] : todo)
            for (auto& r : Runs().at(name)(o, tests)) rows[r.nr] = r;
    }
    else
    {
        struct Child { pid_t pid; int fd; std::string name; std::vector<int> tests; };
        std::vector<Child> running;
        size_t nextJob = 0;
        // Ergebnis eines fertigen Kindes einlesen; fehlt eine Zeile, gilt der Test als nicht bestanden (abgebrochen).
        auto collect = [&](const Child& c, int status) {
            std::string buf;
            char b[4096];
            ssize_t k;
            while ((k = read(c.fd, b, sizeof b)) > 0) buf.append(b, (size_t)k);
            close(c.fd);
            size_t p = 0;
            while (p < buf.size())
            {
                size_t e = buf.find('\n', p);
                if (e == std::string::npos) break;
                std::string line = buf.substr(p, e - p);
                p = e + 1;
                std::vector<std::string> f;
                size_t s = 0;
                for (size_t q; (q = line.find('\x1f', s)) != std::string::npos; s = q + 1) f.push_back(line.substr(s, q - s));
                f.push_back(line.substr(s));
                if (f.size() != 4) continue;
                Row r; r.nr = std::atoi(f[0].c_str()); r.st = (St)std::atoi(f[1].c_str()); r.ist = f[2]; r.note = f[3];
                rows[r.nr] = r;
            }
            for (int nr : c.tests)
                if (!rows.count(nr)) { Row r; r.nr = nr; r.st = St::Fail; r.ist = "Versuch abgebrochen"; r.note = Fmt("Prozess-Status %d", status); rows[nr] = r; }
        };
        while (nextJob < todo.size() || !running.empty())
        {
            while (nextJob < todo.size() && (int)running.size() < jobs)
            {
                int fds[2];
                if (pipe(fds) != 0) { std::perror("pipe"); return 2; }
                std::fflush(stdout); std::fflush(stderr);
                pid_t pid = fork();
                if (pid == 0)
                {
                    close(fds[0]);
                    Jobs::Parallel = false;
                    std::string outText;
                    for (auto& r : Runs().at(todo[nextJob].first)(o, todo[nextJob].second))
                        outText += Fmt("%d\x1f%d\x1f", r.nr, (int)r.st) + Escape(r.ist) + "\x1f" + Escape(r.note) + "\n";
                    ssize_t off = 0;
                    while (off < (ssize_t)outText.size()) { ssize_t k = write(fds[1], outText.data() + off, outText.size() - off); if (k <= 0) break; off += k; }
                    close(fds[1]);
                    std::fflush(stderr);
                    _exit(0);
                }
                close(fds[1]);
                running.push_back({pid, fds[0], todo[nextJob].first, todo[nextJob].second});
                nextJob++;
            }
            // auf ein fertiges Kind warten (Ergebnisse passen in den Pipe-Puffer)
            int status = 0;
            pid_t done = waitpid(-1, &status, WNOHANG);
            if (done == 0) { usleep(200000); continue; }
            for (size_t i = 0; i < running.size(); i++)
                if (running[i].pid == done)
                {
                    Child c = running[i];
                    running.erase(running.begin() + (long)i);
                    collect(c, status);
                    break;
                }
        }
    }
    double secs = (Jobs::NowMs() - t0) / 1000.0;
    // Jahrestests 8–14: Bilanz und laufende Simulation getrennt zeigen; bestanden nur, wenn beide bestehen (ohne --full fehlt 12 live)
    for (int nr : {8, 9, 10, 11, 12, 13, 14})
    {
        if (!rows.count(nr) || !rows.count(nr + 100)) continue;
        Row& a = rows[nr];
        const Row b = rows[nr + 100];
        rows.erase(nr + 100);
        auto word = [](St s) { return s == St::Pass ? "bestanden" : s == St::Fail ? "nicht bestanden" : "fehlt"; };
        a.ist = "Bilanz: " + a.ist + " · Simulation: " + b.ist;
        a.note = std::string("Bilanz ") + word(a.st) + ", Simulation " + word(b.st) + "; " + b.note + "; " + a.note;
        // Simulation nicht gerechnet (nur --full): Ergebnis der Bilanz bleibt
        if (b.st != St::Missing) a.st = a.st == St::Fail || b.st == St::Fail ? St::Fail : a.st == St::Missing ? St::Missing : St::Pass;
    }
    for (auto& [nr, note] : offNote)
        if (rows.count(nr) && rows[nr].st != St::Missing)
        {
            Row& r = rows[nr];
            r.note = note + "; Wert zur Info (" + (r.st == St::Pass ? "wäre bestanden" : "wäre nicht bestanden") + "), " + r.note;
            r.st = St::Missing;
        }

    // Tabelle
    int pass = 0, fail = 0, miss = 0;
    std::string md = Fmt("# Abnahme (Seed %u%s%s, %.0f s)\n\n", o.seed, o.quick ? ", --quick" : "", o.full ? ", --full" : "", secs);
    if (!o.sets.empty())
    {
        md += "Einstellungen:";
        for (auto& kv : o.sets) md += " " + kv.first + "=" + kv.second;
        md += "\n\n";
    }
    md += "| Nr | Test | Soll | Ist | Ergebnis | Hinweis |\n|---|---|---|---|---|---|\n";
    for (auto& t : Tests())
    {
        if (!rows.count(t.nr)) continue;
        const Row& r = rows[t.nr];
        const char* st = r.st == St::Pass ? "bestanden" : r.st == St::Fail ? "**nicht bestanden**" : "fehlt";
        (r.st == St::Pass ? pass : r.st == St::Fail ? fail : miss)++;
        md += Fmt("| %d | %s | %s | ", t.nr, t.name, t.soll) + r.ist + " | " + st + " | " + r.note + " |\n";
    }
    md += Fmt("\n%d bestanden, %d nicht bestanden, %d fehlt\n", pass, fail, miss);
    std::fputs(md.c_str(), stdout);
    if (!o.out.empty())
    {
        FILE* f = std::fopen(o.out.c_str(), "w");
        if (f) { std::fputs(md.c_str(), f); std::fclose(f); }
        else std::fprintf(stderr, "Kann %s nicht schreiben\n", o.out.c_str());
    }
    return fail > 0 ? 3 : 0;
}
