// antsim dauerlauf: rechnet eine Kolonie über viele Kolonietage (Vorgabe ein Jahr) und sucht Abstürze und Spielstandfehler.
// Zwei gleiche Welten laufen nebeneinander: A ohne Unterbrechung, B wird alle paar Tage gespeichert und aus der Datei neu
// geladen. Beide müssen das ganze Jahr bitgleich bleiben. Dazu jeden Kolonietag: Zustand in sich stimmig, keine ungültigen
// Zahlen, kein Sand verschwindet, Rechenzeit und Größe des Spielstands wachsen nicht davon.
#include "antsim/SaveGame.h"
#include "antsim/SimWorld.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace AntSim;

namespace
{
    struct Colony { SoilSettings soil; AntSettings ants; MotionSettings motion; SimWorld w; };

    double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

    /// Alles, was nicht zusammenpasst ("" = in Ordnung).
    std::string Trouble(SimWorld& w)
    {
        std::string out;
        int more = 0;
        auto add = [&](const std::string& t) { if (more++ < 6) out += (out.empty() ? "" : "; ") + t; };
        const GridInfo& g = w.Soil.Grid;
        const int n = w.Ants.Ants.Length(), nb = w.Ants.BroodItems.Length();
        if (w.Bio.Length() != n || w.Motion.Gait.Length() != n || w.Ants.Food.Length() != n || w.Ants.CarryLoads.Length() != n) { add("Feldlängen passen nicht"); return out; }
        std::vector<int> carrier((size_t)math::max(1, nb), -1);
        int workers = 0;
        for (int i = 0; i < n; i++)
        {
            const Ant& a = w.Ants.Ants[i];
            const std::string who = "Ameise " + std::to_string(i);
            if (a.state > AntState::CorpseCarry) add(who + " mit Zustand " + std::to_string(a.state));
            if (a.state == AntState::Unborn) continue;
            if (i > 0) workers++;
            if ((a.state == AntState::Queen) != (i == 0)) add(who + ": Königin auf falschem Platz");
            if (!g.InBounds(a.cell)) { add(who + " außerhalb"); continue; }
            if (w.Soil.Cells[g.Index(a.cell)] == CellType::Solid) add(who + " in Glas oder Stein");
            if (w.Bio[i].alive == 0) add(who + " lebt ohne Körperzustand");
            if (w.Bio[i].fat < -1e-3f || w.Bio[i].water < -1e-3f || w.Ants.Food[i].crop < -1e-3f) add(who + " mit negativem Vorrat");
            if (a.state == AntState::BroodCarry)
            {
                if (a.broodItem < 0 || a.broodItem >= nb) add(who + " trägt Brut " + std::to_string(a.broodItem));
                else if (w.Ants.BroodItems[a.broodItem].stage == Brood::None) add(who + " trägt leere Brut " + std::to_string(a.broodItem));
                else if (carrier[(size_t)a.broodItem] >= 0) add("Brut " + std::to_string(a.broodItem) + " wird von zwei getragen");
                else carrier[(size_t)a.broodItem] = i;
            }
        }
        int eggs[4] = {};
        for (int i = 0; i < nb; i++)
        {
            const Brood& b = w.Ants.BroodItems[i];
            if (b.stage == Brood::None) continue;
            if (!g.InBounds(b.cell)) add("Brut " + std::to_string(i) + " außerhalb");
            eggs[b.stage & 3]++;
        }
        const NativeArray<int>& s = w.Ants.Stats;
        for (int i = 0; i < s.Length(); i++) if (s[i] < 0) add("Zähler " + std::to_string(i) + " negativ: " + std::to_string(s[i]));
        if (std::abs(s[AntStat::Hatched] - workers) > 5) add("Zähler Arbeiterinnen " + std::to_string(s[AntStat::Hatched]) + ", gezählt " + std::to_string(workers));
        return more > 6 ? out + " und " + std::to_string(more - 6) + " weitere" : out;
    }

    /// Sand in Viertel-Ladungen: Boden und was getragen wird, dazu was absichtlich aus den Schalen gewischt wurde.
    long long Sand(SimWorld& w)
    {
        long long v = 0;
        for (int i = 0; i < w.Soil.Cells.Length(); i++) if (w.Soil.Cells[i] == CellType::Soil || w.Soil.Cells[i] == CellType::Loose) v += w.Soil.Fill[i];
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state == AntState::Carry) v += w.Ants.CarryLoads[i];
        return v + (w.Habitat.On ? w.Habitat.Stats[HabitatStat::SandWiped] : 0);
    }
}

int LongCommand(const SoilSettings& soil, const AntSettings& ants, const MotionSettings& motion, uint seed, double days, double every, double attach, const std::string& out)
{
    auto a = std::make_unique<Colony>(), b = std::make_unique<Colony>();
    for (Colony* c : {a.get(), b.get()})
    {
        c->soil = soil; c->ants = ants; c->motion = motion;
        c->w.Init(&c->soil, &c->ants, seed, &c->motion);
    }
    Random r((seed * 0x9E3779B1u) | 1u);
    const double start = a->w.Clock.day;
    double nextSave = start + every, nextDay = start + 1.0;
    long long sand = Sand(a->w);
    int faults = 0, loads = 0, most = 0;
    auto fault = [&](const std::string& t) { faults++; if (faults <= 60) std::printf("FEHLER Tag %.2f (Tick %lld): %s\n", a->w.Clock.day, a->w.Tick, t.c_str()); std::fflush(stdout); };
    SaveSnapshot x, y;
    double worked = 0.0;
    long long ticks = 0;
    std::string lastTrouble;
    size_t fileSize = 0;
    while (a->w.Clock.day - start < days)
    {
        const double before = a->w.Clock.day;
        const int n = r.NextInt(300, 1500); // krumme Längen: Speichern trifft jede Stelle der Aufgaben, die nur alle n Ticks laufen
        double t = Now();
        a->w.Step(n);
        worked += Now() - t; ticks += n;
        b->w.Step(n);
        const double day = a->w.Clock.day;
        if (attach >= 0.0 && day - start >= attach)
        {
            attach = -1.0;
            const bool ok = a->w.AttachTerrarium(), ok2 = b->w.AttachTerrarium();
            std::printf("Tag %.1f: zweites Terrarium %s\n", day, ok && ok2 ? "angesteckt" : "ging nicht");
            sand = Sand(a->w);
        }
        const bool skipped = day - before > 2.0 * n * a->w.Clock.dayStep + 0.01; // Winter vorgespult
        if (skipped) { std::printf("Tag %.1f: %.0f Tage vorgespult\n", day, day - before); sand = Sand(a->w); }
        if (day < nextDay && !skipped) continue;
        nextDay = day + 1.0;

        a->w.Motion.ScheduleBodies(0.1f, &a->w.Ants, &a->w.Soil); b->w.Motion.ScheduleBodies(0.1f, &b->w.Ants, &b->w.Soil);
        const std::string bad = Trouble(a->w);
        if (!bad.empty() && bad != lastTrouble) fault(bad);
        lastTrouble = bad;
        x.Capture(a->w); y.Capture(b->w);
        const std::string nan = x.Invalid();
        if (!nan.empty()) fault("ungültige Zahlen: " + nan);
        const long long now = Sand(a->w);
        if (now != sand) { fault("Sand " + std::to_string(now - sand) + " Viertel-Ladungen"); sand = now; }
        const std::string diff = x.Difference(y);
        if (!diff.empty()) fault("mit und ohne Laden verschieden (nach " + std::to_string(loads) + "-mal Laden): " + diff);
        most = math::max(most, a->w.Ants.Stats[AntStat::Hatched]);

        if (day >= nextSave || skipped || !diff.empty())
        {
            nextSave = day + every;
            const std::vector<byte> d = (diff.empty() ? y : x).Pack();
            if (!out.empty()) { std::ofstream f(out, std::ios::binary); f.write((const char*)d.data(), (std::streamsize)d.size()); }
            auto c = std::make_unique<Colony>();
            std::string note;
            const int e = SaveGame::Load(d.data(), d.size(), c->w, &c->soil, &c->ants, &c->motion, &note);
            if (e != SaveError::None) { fault("Laden gibt " + std::to_string(e)); return 3; }
            if (!note.empty()) fault("Laden meldet: " + note);
            y.Capture(c->w);
            const std::string first = x.Difference(y);
            if (!first.empty()) fault("gleich nach dem Laden verschieden: " + first);
            b = std::move(c); loads++; fileSize = d.size();
            const NativeArray<int>& s = a->w.Ants.Stats;
            std::printf("Tag %6.1f: %4d Arb., Eier %d Larven %d Puppen %d, Königin %s, gestorben %d, Datei %.1f MB, %.2f ms/Tick\n", day, s[AntStat::Hatched],
                        s[AntStat::Eggs], s[AntStat::Larvae], s[AntStat::Pupae], a->w.Year.QueenAlive() ? "lebt" : "TOT", s[AntStat::Died], fileSize / 1e6, worked * 1000.0 / (double)(ticks > 0 ? ticks : 1));
            std::fflush(stdout);
            worked = 0.0; ticks = 0;
        }
    }
    std::printf("%s Nest %u: %.0f Tage, %d-mal gespeichert und geladen, höchstens %d Arbeiterinnen, %d Fehler\n", faults ? "FEHLER" : "OK    ", seed, a->w.Clock.day - start, loads, most, faults);
    return faults ? 3 : 0;
}
