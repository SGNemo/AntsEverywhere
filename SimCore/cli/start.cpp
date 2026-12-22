// antsim start: Gründung im Reagenzglas (Spielstart). Zeigt den Verlauf und prüft, dass genau diese Kolonie ins Terrarium kommt.
#include <algorithm>
#include <cstdio>
#include <vector>
#include "antsim/FoundingTube.h"
#include "antsim/SimWorld.h"
using namespace AntSim;

int StartCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed)
{
    int fails = 0;
    auto Check = [&](const char* name, bool ok) { if (!ok) fails++; std::printf("%-58s %s\n", name, ok ? "ok" : "DANEBEN"); };
    FoundingTube t; t.Init(ants.year, seed, ants.antCount);
    std::printf("Tag  Eier Larven Puppen Arbeiterinnen\n");
    float first = -1, ready = -1;
    for (int d = 0; d < 120 && t.QueenAlive() && ready < 0; d++)
    {
        if (d % 7 == 0) std::printf("%3d  %4d %6d %6d %13d\n", d, t.Colony.Count(Brood::Egg), t.Colony.Count(Brood::Larva), t.Colony.Count(Brood::Pupa), t.Workers());
        for (int k = 0; k < 24; k++) t.Advance(1.0f / 24.0f); // wie im Spiel in kleinen Stücken
        if (first < 0 && t.Workers() > 0) first = t.Days;
        if (t.Ready()) ready = t.Days;
    }
    std::printf("erste Arbeiterin nach %.2f Tagen, zehn nach %.2f, Königin %s\n", first, ready, t.QueenAlive() ? "lebt" : "tot");
    std::vector<int> ids;
    for (const auto& b : t.Colony.Brood) ids.push_back(b.id);
    for (const auto& w : t.Colony.Workers) ids.push_back(w.id);
    std::sort(ids.begin(), ids.end());
    Check("jedes Tier hat eine eigene Nummer", std::adjacent_find(ids.begin(), ids.end()) == ids.end() && (ids.empty() || ids[0] > 0));
    t.Apply(ants.year);
    SimWorld w; w.Init(&soil, &ants, seed, &motion);
    auto& s = w.Ants.Stats;
    std::printf("Terrarium: %d Eier, %d Larven, %d Puppen, %d Arbeiterinnen, Tag %.2f\n", s[AntStat::Eggs], s[AntStat::Larvae], s[AntStat::Pupae], s[AntStat::Hatched], w.Year.AbsoluteDay(w));
    Check("Arbeiterinnen wie im Glas", s[AntStat::Hatched] == t.Workers());
    Check("Brut wie im Glas", s[AntStat::Eggs] == t.Colony.Count(Brood::Egg) && s[AntStat::Larvae] == t.Colony.Count(Brood::Larva) && s[AntStat::Pupae] == t.Colony.Count(Brood::Pupa));
    Check("Kalender läuft weiter", math::abs((float)w.Year.AbsoluteDay(w) - t.Colony.Day) < 0.01f);
    Check("Königin wie im Glas", w.Year.QueenAlive() == t.QueenAlive());
    double day0 = w.Clock.day;
    w.Step(72000);
    std::printf("eine Stunde später (%.1f Kolonietage): %d Arbeiterinnen, Königin %s\n", w.Clock.day - day0, s[AntStat::Hatched], w.Year.QueenAlive() ? "lebt" : "tot");
    if (t.QueenAlive()) Check("Kolonie lebt eine Stunde später", w.Year.QueenAlive() && s[AntStat::Hatched] > 0);
    return fails ? 3 : 0;
}
