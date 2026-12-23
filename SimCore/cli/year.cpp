// antsim jahr: Kolonie-Bilanz (ohne Bewegung) und die Messwerte aus dem Studien-Doc, die sie betreffen.
#include <cstdio>
#include <cmath>
#include <vector>
#include "antsim/Native.h"
#include "antsim/ColonyYear.h"
using namespace AntSim;

// antsim abnahme liest die Werte mit (Name, Wert, Soll-Bereich), statt sie neu zu messen.
#include "YearValues.h"
std::vector<YearValue>* YearSink = nullptr;

namespace
{
    int fails = 0;
    void Row(const char* name, double v, double lo, double hi)
    {
        bool ok = v >= lo && v <= hi;
        if (!ok) fails++;
        if (YearSink) YearSink->push_back({name, v, lo, hi});
        std::printf("%-46s %9.1f   Soll %.0f..%.0f   %s\n", name, v, lo, hi, ok ? "ok" : "DANEBEN");
    }
    float BroodDays(const YearSettings& s, float T)
    {
        float d = 0;
        for (byte st = 1; st <= 3; st++) { float r = YearRules::DevPerDay(s, st, T); if (r <= 0) return -1; d += 1.0f / r; }
        return d;
    }
    void Stats(const std::vector<double>& v, double& m, double& sd)
    {
        m = 0; sd = 0;
        for (double x : v) m += x;
        m /= v.size();
        for (double x : v) sd += (x - m) * (x - m);
        sd = std::sqrt(sd / v.size());
    }
    /// Arbeiterinnen gleichen Alters bei fester Temperatur; liefert Überlebende in %.
    double Survive(const YearSettings& s, float T, float swing, float days, int n, bool& queen, uint seed)
    {
        ColonyBalance c; c.Found(s, seed);
        c.Clock.founding = 0; c.UseCalendar = false; c.Temp = T; c.TempDay = swing; c.Clock.meanTemp = T;
        c.Clock.waveCount = 1; // keine neue Brut
        for (int i = 0; i < n; i++) { ColonyBalance::Worker w; w.age = 30; c.Workers.push_back(w); }
        c.Advance(days);
        queen = !c.Clock.queenDead;
        return 100.0 * c.Workers.size() / n;
    }

    /// Königin verliert alle Arbeiterinnen: sie zieht selbst wieder Brut auf (Le Lay 2026).
    void AloneRows(const YearSettings& s)
    {
        int back = 0;
        for (uint k = 1; k <= 40; k++)
        {
            ColonyBalance c; c.Found(s, k); c.UseCalendar = false; c.Temp = 25;
            c.Advance(60);
            c.Clock.queenDead = 0;
            c.Workers.clear(); c.Brood.clear();
            c.Advance(55);
            back += !c.Workers.empty();
        }
        Row("Königin ohne Arbeiterinnen zieht neue auf (%)", back * 2.5, 60, 100);
        double dorm[2] = {0, 0};
        for (int t = 0; t < 2; t++)
        {
            ColonyBalance c; c.Found(s, 7); c.UseCalendar = false; c.Temp = t ? 20.5f : 25.0f; c.Clock.meanTemp = c.Temp; c.Clock.founding = 0;
            c.Workers.resize(1000);
            for (int b = 0; b < 500; b++) { ColonyBalance::Item x; x.stage = Brood::Larva; c.Brood.push_back(x); }
            c.Clock.waveCount = 1; c.Clock.waveDay = 1;
            c.Advance(8);
            int n = 0, d = 0;
            for (const ColonyBalance::Item& x : c.Brood) if (x.stage == Brood::Larva) { n++; d += x.bio.dormant; }
            dorm[t] = n ? 100.0 * d / n : 0;
        }
        Row("Larven in Ruhe nach 8 Tagen bei 20,5 °C (%)", dorm[1], 15, 60);
        Row("  dasselbe bei 25 °C (%)", dorm[0], 0, 1);
    }
}

int YearCommand(const YearSettings& s, int seeds, int years)
{
    std::printf("Kolonie-Bilanz: %d Nester, %d Jahre\n", seeds, years);
    Row("Ei bis Arbeiterin bei 25 °C (Tage)", BroodDays(s, 25), 36, 38);
    Row("Ei bis Arbeiterin bei 20 °C (Tage)", BroodDays(s, 20), 73, 75);
    Row("Ei bis Arbeiterin bei 15 °C (-1 = nie)", BroodDays(s, 15), -1, -1);

    std::vector<double> first, brood17, l1, e1;
    std::vector<std::vector<double>> byYear((size_t)years + 1);
    int queens = 0; double flownG = 0, flownM = 0;
    struct Nest { double first = -1, brood17 = 0, larvae = 0, eggs = 0, life = 0, gynes = 0, males = 0; bool queen = false; std::vector<double> w; };
    std::vector<Nest> nests((size_t)seeds);
    Jobs::ParallelFor(seeds, 1, [&](int from, int to) {
        for (int k = from; k < to; k++)
        {
            Nest& n = nests[(size_t)k];
            ColonyBalance c; c.Found(s, (uint)k + 1);
            c.Advance(17); n.brood17 = (double)c.Brood.size();
            for (int d = 0; d < 120 && n.first < 0; d++) { c.Advance(1); if (!c.Workers.empty()) n.first = c.Day - 200; }
            for (int y = 1; y <= years; y++)
            {
                c.AdvanceToDay(365.0f * y + 80); // 21. März, noch vor dem ersten Ei
                n.w.push_back((double)c.Workers.size());
                if (y == 1) { n.larvae = c.Count(Brood::Larva); n.eggs = c.Count(Brood::Egg) + c.Count(Brood::Pupa); }
            }
            n.life = c.MeanLife(); n.queen = !c.Clock.queenDead; n.gynes = c.FlownGynes; n.males = c.FlownMales;
        }
    });
    for (const Nest& n : nests)
    {
        brood17.push_back(n.brood17); l1.push_back(n.larvae); e1.push_back(n.eggs);
        if (n.first >= 0) first.push_back(n.first);
        for (int y = 1; y <= years; y++) byYear[(size_t)y].push_back(n.w[(size_t)y - 1]);
        queens += n.queen ? 1 : 0; flownG += n.gynes; flownM += n.males;
    }
    double m, sd;
    Stats(brood17, m, sd); Row("Eier und Larven nach 17 Tagen", m, 30, 65);
    if (!first.empty()) { Stats(first, m, sd); Row("erste Arbeiterin (Tag nach dem Flug, 25 °C)", m, 37, 50); }
    for (int y = 1; y <= years; y++)
    {
        Stats(byYear[(size_t)y], m, sd);
        if (y == 1) Row("Arbeiterinnen nach dem 1. Winter", m, 10, 26);
        else if (y == 2) Row("Arbeiterinnen nach dem 2. Winter", m, 171, 329);
        else std::printf("%-43s %d. %9.0f\n", "Arbeiterinnen nach Winter", y, m);
        std::printf("%46s ± %.0f\n", "", sd);
    }
    Stats(l1, m, sd); Row("Larven nach dem 1. Winter", m, 13, 46);
    Stats(e1, m, sd); Row("Eier und Puppen nach dem 1. Winter", m, 0, 1);
    // Zwei Gründerinnen: nach den ersten Arbeiterinnen bleibt eine, meist die fruchtbarere (Teggers 2021)
    {
        YearSettings two = s; two.founders = 2;
        std::vector<int> r((size_t)400, -1);
        Jobs::ParallelFor(400, 1, [&](int from, int to) {
            for (int k = from; k < to; k++)
            {
                ColonyBalance c; c.Found(two, (uint)k + 1);
                float best = std::fmax(c.Fertility, c.Others.Q[0].fertility);
                c.Advance(90);
                if (!c.Clock.queenDead) r[(size_t)k] = c.Others.Count() > 0 ? 2 : c.Fertility == best ? 1 : 0;
            }
        });
        int n = 0, good = 0, both = 0;
        for (int x : r) { if (x < 0) continue; n++; good += x == 1; both += x == 2; }
        Row("zwei Gründerinnen: fruchtbarere überlebt (%)", 100.0 * good / n, 69, 81);
        Row("zwei Gründerinnen: nach 90 Tagen noch beide (%)", 100.0 * both / n, 0, 3);
    }
    // Tod der Königin: nur noch Männchen, die Kolonie stirbt aus
    {
        ColonyBalance c; c.Found(s, 5);
        c.AdvanceToDay(2.0f * 365.0f + 80.0f);
        c.Clock.queenDead = 1;
        int born = c.Born; size_t brood = c.Brood.size();
        c.Advance(120);
        int males = c.Males + c.FlownMales, late = c.Born - born;
        c.Advance(3.0f * 365.0f);
        Row("ohne Königin: Männchen nach 120 Tagen", males, 1, 500);
        Row("ohne Königin: neue Arbeiterinnen (nur alte Brut)", late, 0, (double)brood);
        Row("ohne Königin: Arbeiterinnen nach gut 3 Jahren", (double)c.Workers.size(), 0, 0);
    }
    std::printf("Königinnen am Leben: %d von %d; je Nest ausgeflogen: %.0f Jungköniginnen, %.0f Männchen\n", queens, seeds, flownG / seeds, flownM / seeds);

    // Lebensdauer: Kohorte bei 25 °C ohne neue Brut
    {
        ColonyBalance c; c.Found(s, 99); c.Clock.founding = 0; c.Clock.queenDead = 1; c.UseCalendar = false; c.Temp = 25; c.Clock.meanTemp = 25;
        for (int i = 0; i < 4000; i++) c.Workers.push_back(ColonyBalance::Worker());
        c.Advance(1500);
        double good = c.MeanLife();
        Row("Lebensdauer im Mittel (Tage)", good, 309, 434);
        c.Found(s, 98); c.Clock.founding = 0; c.Clock.queenDead = 1; c.UseCalendar = false; c.Temp = 25; c.Clock.meanTemp = 25;
        c.DietFactor = YearRules::DietFactor(s, 5.0f);
        for (int i = 0; i < 4000; i++) c.Workers.push_back(ColonyBalance::Worker());
        c.Advance(1500);
        Row("Lebensdauer bei Eiweiß:Zucker 5:1 (% von gut)", 100.0 * c.MeanLife() / good, 8, 25);
        c.Found(s, 97); c.Clock.founding = 0; c.Clock.queenDead = 1; c.UseCalendar = false; c.Temp = 25; c.Clock.meanTemp = 25;
        for (int i = 0; i < 4000; i++) c.Workers.push_back(ColonyBalance::Worker());
        c.DietFactor = YearRules::DietFactor(s, 5.0f); c.Advance(1);
        c.DietFactor = 1.0f; c.Advance(1499);
        Row("Lebensdauer nach nur einem Tag 5:1 (% von gut)", 100.0 * c.MeanLife() / good, 60, 80);
    }
    bool q; int qs = 0; double sum = 0;
    for (int k = 1; k <= 200; k++) { sum += Survive(s, 32.5f, 2.5f, 14, 100, q, (uint)k); qs += q; }
    Row("Tote nach 2 Wochen 35/30 °C (%)", 100 - sum / 200, 25, 35);
    Row("  Königinnen davon tot (%)", 100.0 - qs / 2.0, 20, 38);
    Row("Tote nach 1 h bei 40 °C (%)", 100.0 * (1 - std::exp(-YearRules::ShockDeathPerHour(40, false))), 17, 21);
    Row("Tote nach 1 h bei 35 °C (%)", 100.0 * (1 - std::exp(-YearRules::ShockDeathPerHour(35, false))), 0, 0);
    // Hunger: 1000 Tiere ohne Zucker
    {
        double days[2] = {0, 0};
        for (int f = 0; f < 2; f++)
        {
            ColonyBalance c; c.Found(s, 5); c.Clock.founding = 0; c.Clock.queenDead = 1; c.UseCalendar = false; c.Temp = 25; c.Clock.meanTemp = 25; c.Sugar = 0;
            for (int i = 0; i < 1000; i++) { ColonyBalance::Worker w; w.forager = f == 1; w.age = f == 1 ? 30.f : -200.f; c.Workers.push_back(w); }
            while (c.Workers.size() > 500 && days[f] < 400) { c.Advance(1); days[f] += 1; }
        }
        Row("Hungertod Sammlerin, Median (Tage)", days[1], 9, 12);
        Row("Hungertod Innendienst, Median (Tage)", days[0], 90, 130);
    }
    // Jahresuhr: gleichbleibend 25 °C, dann 90 Tage Kälte
    {
        ColonyBalance c; c.Found(s, 3); c.UseCalendar = false; c.Temp = 25;
        c.Clock.queenAge = 400; c.Clock.founding = 0; c.Clock.waveCount = 1; c.Clock.waveDay = 0;
        for (int i = 0; i < 200; i++) c.Workers.push_back(ColonyBalance::Worker());
        int stop = -1, prev = 0, peakDay = 0, peakEggs = 0;
        for (int d = 1; d <= 135; d++)
        {
            c.Advance(1);
            if (c.Count(Brood::Egg) > peakEggs) { peakEggs = c.Count(Brood::Egg); peakDay = d; }
            if (c.EggsLaid > prev) { prev = c.EggsLaid; stop = d; }
        }
        Row("Gipfel der Eizahl (Tag im Schub)", peakDay, 20, 40);
        Row("letztes Ei des Schubs (Tag)", stop, 90, 135);
        c.Temp = 5; c.Advance(95); c.Temp = 26;
        int before = c.EggsLaid, d = 0;
        while (c.EggsLaid == before && d < 60) { c.Advance(1); d++; }
        Row("neue Eier nach 3 Monaten Kälte (Tage)", d, 7, 14);
    }
    AloneRows(s);
    std::printf(fails ? "%d Werte daneben\n" : "alle Werte im Soll\n", fails);
    return fails ? 3 : 0;
}

#include "antsim/SimWorld.h"

/// Eine Zeile zum Stand der laufenden Kolonie (antsim run mit year.yearOn).
void YearStatus(SimWorld& w)
{
    if (!w.Year.On) return;
    const NativeArray<int>& s = w.Ants.Stats;
    static const char* season[4] = {"Winter", "Frühling", "Sommer", "Herbst"};
    int sex = 0, dorm = 0; float food = 0; int larvae = 0;
    for (int k = 0; k < ColonyYear::MaxSexuals; k++) sex += w.Year.Sexuals[k].state != 0 && w.Year.Sexuals[k].state < Sexual::Founder;
    for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
    {
        if (w.Ants.BroodItems[b].stage != Brood::Larva) continue;
        larvae++; dorm += w.Year.Brood[b].dormant; food += w.Motion.Food.LarvaFood[b];
    }
    float stock = 0.0f; int near = 0;
    for (int i = 1; i < w.Ants.Ants.Length(); i++)
    {
        if (w.Ants.Ants[i].state == AntState::Unborn) continue;
        if (w.Motion.Food.Protein.Length() > i) stock += w.Motion.Food.Protein[i];
        if (math::cmax(math::abs(w.Ants.Ants[i].cell - w.Ants.Ants[0].cell)) <= 8) near++;
    }
    std::printf("        Tag %.0f (%s, %.1f °C), Schub-Tag %.0f x %.1f | %d Arb., %d Eier, %d Larven (%d ruhen, Futter %.2f), %d Puppen, %d geflügelt (%d ausgeflogen) | gelegt %d, geschlüpft %d, tot %d (Alter %d, Klima %d, Hunger %d, Durst %d) Königin %s Eiweiß %.2f, bei Arbeiterinnen %.2f mg, Hofstaat %d | Nest %d mm³ (vorgespult %d raus, %d abgelegt), %d Kammern, Mitgründerinnen %d\n",
        w.Clock.day, season[w.Year.Season(w)], w.Year.Clock.meanTemp, w.Year.Clock.waveDay, w.Year.Clock.strength,
        s[AntStat::Hatched], s[AntStat::Eggs], larvae, dorm, larvae ? food / larvae : 0.0f, s[AntStat::Pupae], sex, w.Year.FlownGynes + w.Year.FlownMales,
        w.Year.EggsLaid, s[AntStat::Born], s[AntStat::Died], w.Year.DeadAge, w.Year.DeadClimate, w.Year.DeadHunger, w.Year.DeadThirst,
        w.Year.QueenAlive() ? "lebt" : "tot", w.Motion.Food.ProteinLevel(0, true), stock, near, s[AntStat::NestVolume], w.Year.NestDug, w.Year.NestPlaced, s[AntStat::Chambers], w.Year.Others.Count());
}

/// antsim jahr --tochter: Mutterkolonie bis zum Schwarmflug, dann gründet eine Jungkönigin ein zweites Terrarium.
int YearDaughter(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed)
{
    ants.antCount = 200; ants.year.startStage = 2; ants.colony.timeLapse = 1000;
    SimWorld w; w.Init(&soil, &ants, seed, &motion);
    for (int y = 0; y < 6 && w.Year.Daughters.empty(); y++) w.Year.FastForward(w, 365.0f);
    Row("Jungköniginnen für ein zweites Terrarium", (double)w.Year.Daughters.size(), 1, ColonyYear::MaxDaughters);
    AntSettings other;
    if (!w.Year.DaughterSettings(ants, 0, other)) { std::printf("keine Jungkönigin ausgeflogen\n"); return 3; }
    int before = w.Ants.Stats[AntStat::Hatched];
    const Daughter d = w.Year.Daughters[0];
    std::printf("Mutter: %d Arbeiterinnen, Fruchtbarkeit %.2f. Tochter: Nest %u, Fruchtbarkeit %.2f, Flug an Tag %.0f\n", before, w.Year.Fertility, d.seed, d.fertility, d.flightDay);
    SimWorld t; t.Init(&soil, &other, d.seed, &motion);
    Row("  Tochter: Arbeiterinnen beim Start", t.Ants.Stats[AntStat::Hatched], 0, 0);
    Row("  Tochter: Starttag im Jahr", t.Year.DayOfYear(t), 181, 243);
    double first = -1, start = t.Clock.day;
    for (int k = 0; k < 600 && first < 0; k++) { t.Step(200); if (t.Ants.Stats[AntStat::Hatched] > 0) first = t.Clock.day - start; }
    Row("  Tochter: erste Arbeiterin nach (Tage)", first, 37, 60);
    Row("  Mutter: Königin lebt, Kolonie unverändert", w.Year.QueenAlive() && w.Ants.Stats[AntStat::Hatched] == before, 1, 1);
    std::printf(fails ? "%d Werte daneben\n" : "alle Werte im Soll\n", fails);
    return fails ? 3 : 0;
}

/// antsim jahr --live: Regeln, die nur in der laufenden Welt wirken (Starre, Wintertraube, Rollen).
int YearLive(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed)
{
    ants.year.skipWinter = false;
    ants.colony.timeLapse = 1000;
    {
        ants.year.startSkipDays = 0;
        SimWorld w; w.Init(&soil, &ants, seed, &motion);
        w.Step(2400);
        int nurse = 0, old = 0, n = 0;
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn) continue;
            n++; nurse += a.age < ants.nurseAge; old += a.age >= ants.foragerAge;
        }
        Row("Ammen im Frühling, nur alte Tiere (%)", 100.0 * nurse / n, 20, 45);
        Row("Sammlerinnen-Alter (%)", 100.0 * old / n, 25, 80);
    }
    {
        // Alle Arbeiterinnen weg: die Königin pflegt nach 12 Stunden selbst, bis die ersten neuen Arbeiterinnen da sind
        SimWorld w; w.Init(&soil, &ants, seed, &motion);
        w.Step(2400);
        for (int left = 1; left > 0; w.Step(ColonyYear::Every))
        {
            left = 0;
            for (int i = 1; i < w.Ants.Ants.Length(); i++) left += w.Ants.Ants[i].state != AntState::Unborn && !w.Year.Kill(w, i, false);
        }
        double gone = w.Clock.day, start = -1, first = -1, end = -1;
        int visits = 0; byte stage = 0;
        while (w.Clock.day < gone + 30.0 && end < 0)
        {
            w.Step(ColonyYear::Every);
            const AntOrder& o = w.Ants.Orders[0];
            byte now = o.kind == OrderKind::QueenCare ? o.stage : (byte)0;
            visits += now == 3 && stage != 3; stage = now;
            if (start < 0 && w.Year.Clock.founding) start = w.Clock.day;
            if (first < 0 && w.Ants.Stats[AntStat::Hatched] > 0) first = w.Clock.day;
            if (first >= 0 && !w.Year.Clock.founding) end = w.Clock.day;
        }
        Row("ohne Arbeiterinnen: Königin pflegt nach (Stunden)", start < 0 ? -1 : 24.0 * (start - gone), 0, 24);
        Row("  geputzte Brutstücke bis zur ersten Arbeiterin", visits, 5, 1000);
        Row("  erste neue Arbeiterin nach (Tage)", first < 0 ? -1 : first - gone, 5, 30);
        Row("  Königin hört danach auf nach (Stunden)", end < 0 ? -1 : 24.0 * (end - first), 0, 24);
    }
    // Winter: 5. November, Kolonie in der Traube
    ants.year.startSkipDays = 225; ants.colony.timeLapse = 100;
    SimWorld w; w.Init(&soil, &ants, seed, &motion);
    auto near = [&](int& n) { int k = 0; n = 0;
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn) continue;
            n++; k += w.Ants.DistBrood[w.Soil.Grid.Index(a.cell)] <= 15;
        }
        return n ? 100.0 * k / n : 0; };
    int n; w.Step(200); double before = near(n);
    w.Step(36000);
    double after = near(n);
    int out = 0;
    for (int i = 1; i < w.Ants.Ants.Length(); i++) out += w.Ants.Ants[i].state == AntState::Forage;
    std::printf("Winterruhe: %d Arbeiterinnen, Tag %.0f, Mittel %.1f °C, vorher %.0f %% bei der Königin\n", n, w.Year.DayOfYear(w), w.Year.Clock.meanTemp, before);
    Row("Winterruhe: in der Traube (%)", after, 80, 100);
    Row("Winterruhe: draußen", out, 0, 0);
    // Kältestarre: Wärmefeld ausschalten, Grundwert unter die Grenze
    ants.year.winterTemp = -5.0f;
    ants.habitat.habitatOn = false;
    SimWorld c; c.Init(&soil, &ants, seed, &motion);
    c.Step(4000);
    int stiff = 0, moved = 0, all = 0; std::vector<int3> at;
    for (int i = 1; i < c.Ants.Ants.Length(); i++) at.push_back(c.Ants.Ants[i].cell);
    c.Step(400);
    for (int i = 1; i < c.Ants.Ants.Length(); i++)
    {
        if (c.Ants.Ants[i].state == AntState::Unborn) continue;
        all++; stiff += c.Year.Torpid[i] > 0; moved += math::cmax(math::abs(c.Ants.Ants[i].cell - at[(size_t)i - 1])) > 0;
    }
    std::printf("Kälte: %d Arbeiterinnen, Mittel %.1f °C\n", all, c.Year.Clock.meanTemp);
    Row("Kältestarre unter -3,7 °C (%)", all ? 100.0 * stiff / all : 0, 99, 100);
    Row("  davon bewegt", moved, 0, 0);
    // Hitzestarre: Grenze zum Testen unter die Zimmertemperatur legen, danach wieder normal
    ants.year.winterTemp = 7.0f; ants.habitat.habitatOn = true; ants.year.startSkipDays = 0; ants.year.heatStupor = 15.0f;
    SimWorld h; h.Init(&soil, &ants, seed, &motion);
    h.Step(6000);
    auto stiffNow = [&]() { int k = 0; for (int i = 1; i < h.Ants.Ants.Length(); i++) k += h.Ants.Ants[i].state != AntState::Unborn && h.Year.Torpid[i] > 0; return k; };
    Row("Hitzestarre: starre Arbeiterinnen", stiffNow(), 15, 25);
    ants.year.heatStupor = 42.0f;
    h.Step(8000); Row("  nach 6,7 min Abkühlung noch starr", stiffNow(), 15, 25);
    h.Step(6000); Row("  nach 11,7 min noch starr", stiffNow(), 0, 0);
    std::printf(fails ? "%d Werte daneben\n" : "alle Werte im Soll\n", fails);
    return fails ? 3 : 0;
}
