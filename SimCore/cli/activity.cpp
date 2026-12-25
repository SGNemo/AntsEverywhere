// antsim aktiv [--seed N] [--hours H] [--set ...]
// Wer ist wie aktiv, und wann? Drei Messungen in einem Lauf (Zeitraffer 100: 1 h = 4,2 Kolonietage):
//  - Verlauf nach dem Einsetzen: bewegte Tiere je Vierteltag und je Kolonietag (Oh 2026: klingt in 2 bis 3 Tagen ab)
//  - Tag gegen Nacht ab Tag 3 (deutlicher mit --set timeLapse=10, dann ist eine Nacht 72 min lang): bewegt, Strecke, draußen (Sartoris 2025: tagsüber alles etwas höher)
//  - Fleiß: Rangkorrelation der Aktivität erste gegen zweite Hälfte, Anteil der aktivsten 20 % an den Futtergaben
//    (Planckaert 2019: über 60 %), Anteil fast nie aktiver Tiere
// `antsim aktiv-futter`: 90 min Echtzeit nach einer Hungerzeit, wie im Versuch von Planckaert (Verteilung der Futtergaben).
// `antsim aktiv-weg` entfernt nach der halben Zeit die aktivsten 10 % (Charbonneau 2017: nach einer Woche ersetzt).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include "antsim/SimWorld.h"
#include "antsim/Nutrition.h"

using namespace AntSim;

namespace
{
    struct Tally
    {
        double n = 0, moving = 0, out = 0, busy = 0, dist = 0;
        void Add(bool m, bool o, bool b, double d) { n++; moving += m; out += o; busy += b; dist += d; }
    };
    double Pc(double a, double b) { return b > 0 ? 100.0 * a / b : 0.0; }

    std::vector<double> Ranks(const std::vector<double>& v)
    {
        std::vector<int> o(v.size());
        for (size_t i = 0; i < o.size(); i++) o[i] = (int)i;
        std::sort(o.begin(), o.end(), [&](int a, int b) { return v[(size_t)a] < v[(size_t)b]; });
        std::vector<double> r(v.size());
        for (size_t i = 0; i < o.size();)
        {
            size_t j = i;
            while (j + 1 < o.size() && v[(size_t)o[j + 1]] == v[(size_t)o[i]]) j++;
            for (size_t k = i; k <= j; k++) r[(size_t)o[k]] = 0.5 * (double)(i + j);
            i = j + 1;
        }
        return r;
    }

    double Spearman(const std::vector<double>& a, const std::vector<double>& b)
    {
        if (a.size() < 3) return 0.0;
        std::vector<double> x = Ranks(a), y = Ranks(b);
        double mx = 0, my = 0, sxy = 0, sxx = 0, syy = 0;
        for (size_t i = 0; i < x.size(); i++) { mx += x[i]; my += y[i]; }
        mx /= (double)x.size(); my /= (double)x.size();
        for (size_t i = 0; i < x.size(); i++) { sxy += (x[i] - mx) * (y[i] - my); sxx += (x[i] - mx) * (x[i] - mx); syy += (y[i] - my) * (y[i] - my); }
        return sxx > 0 && syy > 0 ? sxy / std::sqrt(sxx * syy) : 0.0;
    }
}

int ActivityCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours, int mode)
{
    const bool remove = mode == 1, feast = mode == 2;
    if (feast) { ants.colony.timeLapse = 1.0f; ants.colonyGrows = false; hours = 1.5; }
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    w.Step(1); // legt die Felder der Bewegungsschicht an
    const int N = w.Ants.Ants.Length();
    if (feast) // vier Tage gehungert (wie MakeHungry in Abnahme.cpp)
        for (int i = 1; i < N; i++)
        {
            w.Motion.Food.Food[i].crop = 0.0f; w.Motion.Food.Food[i].reserve = 0.3f;
            w.Foraging.Minds[i].hungerSeen = 0.8f; w.Bio[i].fat *= 0.5f;
        }
    const long long ticks = (long long)(hours * 3600.0 / w.TickSeconds), step = 10;
    const double sec = (double)step * w.TickSeconds;
    const double from = std::min(3.0, hours / 24.0 * (double)ants.colony.timeLapse / 3.0); // Tag/Nacht erst nach dem Einleben
    std::vector<Tally> quarter, days;
    Tally light[2];
    std::vector<double> care[2], act[2], seen[2], gives((size_t)N);
    std::vector<byte> wasDonor((size_t)N);
    for (int h = 0; h < 2; h++) { act[h].assign((size_t)N, 0.0); care[h].assign((size_t)N, 0.0); seen[h].assign((size_t)N, 0.0); }
    int removed = 0, givesHome = 0, givesNest = 0; // Futtergaben von Heimkehrenden und von Ruhenden
    std::vector<float> trips0((size_t)N);
    for (int i = 1; i < N; i++) trips0[(size_t)i] = w.Bio[i].trips;
    for (long long t = 0; t < ticks; t += step)
    {
        w.Step((int)step);
        const GridInfo& g = w.Soil.Grid;
        const int h = 2 * t < ticks ? 0 : 1;
        const size_t q = (size_t)(w.Clock.day * 4.0), d = (size_t)w.Clock.day;
        if (quarter.size() <= q) quarter.resize(q + 1);
        if (days.size() <= d) days.resize(d + 1);
        const float lamp = w.Habitat.LampOn();
        if (remove && h == 1 && removed == 0)
        {
            std::vector<int> o;
            for (int i = 1; i < N; i++) if (w.Ants.Ants[i].state != AntState::Unborn && seen[0][(size_t)i] > 0) o.push_back(i);
            std::sort(o.begin(), o.end(), [&](int a, int b) { return act[0][(size_t)a] / seen[0][(size_t)a] > act[0][(size_t)b] / seen[0][(size_t)b]; });
            const int want = std::max(1, (int)o.size() / 10);
            for (size_t k = 0; k < o.size() && removed < want; k++) removed += w.Year.Kill(w, o[k], false) ? 1 : 0;
        }
        for (int i = 1; i < N; i++)
        {
            const Ant& a = w.Ants.Ants[i];
            const byte role = w.Motion.Food.Food[i].role;
            const bool donor = role == FoodRole::Donor || role == FoodRole::FeedLarva;
            if (donor && !wasDonor[(size_t)i] && role == FoodRole::Donor) { gives[(size_t)i]++; (a.state == AntState::Forage ? givesHome : givesNest)++; }
            wasDonor[(size_t)i] = donor;
            if (a.state == AntState::Unborn || !g.InBounds(a.cell)) continue;
            const AntTask& tk = w.Ants.TaskState[i];
            const bool moving = w.Motion.Speed[i] > 0.05f && tk.asleep == 0;
            const bool out = AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell);
            const bool busy = tk.task != Task::Rest || a.state != AntState::Rest;
            const double dist = moving ? (double)w.Motion.Speed[i] * sec : 0.0;
            quarter[q].Add(moving, out, busy, dist);
            days[d].Add(moving, out, busy, dist);
            if (w.Clock.day >= from && (lamp <= 0.0f || lamp >= 1.0f)) light[lamp > 0.5f ? 1 : 0].Add(moving, out, busy, dist);
            seen[h][(size_t)i]++;
            act[h][(size_t)i] += busy;
            care[h][(size_t)i] += tk.task >= Task::QueenCare && tk.task <= Task::Groom;
        }
    }
    std::printf("Seed %u, %.1f Kolonietage, %d Arbeiterinnen am Ende\n", seed, w.Clock.day, w.Ants.ActiveAnts() - 1);
    std::printf("Verlauf nach dem Einsetzen (bewegt / mit Aufgabe / draussen in %%):\n");
    for (size_t k = 0; k < quarter.size() && k < 4; k++)
        std::printf("  Tag %.2f: %5.1f %5.1f %5.1f\n", 0.25 * (double)k, Pc(quarter[k].moving, quarter[k].n), Pc(quarter[k].busy, quarter[k].n), Pc(quarter[k].out, quarter[k].n));
    for (size_t k = 0; k < days.size(); k++)
        std::printf("  Tag %2zu ganz: %5.1f %5.1f %5.1f\n", k + 1, Pc(days[k].moving, days[k].n), Pc(days[k].busy, days[k].n), Pc(days[k].out, days[k].n));
    const Tally &D = light[1], &L = light[0];
    auto ratio = [](double a, double an, double b, double bn) { return an > 0 && bn > 0 && b > 0 ? a / an / (b / bn) : 0.0; };
    std::printf("Tag/Nacht ab Tag %.0f: bewegt %.1f/%.1f %% = %.2f, Aufgabe %.1f/%.1f %% = %.2f, Strecke %.2f, draussen %.1f/%.1f %% = %.2f\n",
                from, Pc(D.moving, D.n), Pc(L.moving, L.n), ratio(D.moving, D.n, L.moving, L.n), Pc(D.busy, D.n), Pc(L.busy, L.n), ratio(D.busy, D.n, L.busy, L.n),
                ratio(D.dist, D.n, L.dist, L.n), Pc(D.out, D.n), Pc(L.out, L.n), ratio(D.out, D.n, L.out, L.n));
    std::vector<double> a0, a1, c0, c1, g;
    double sum = 0, lazy = 0;
    for (int i = 1; i < N; i++)
    {
        const size_t k = (size_t)i;
        if (seen[0][k] < 0.5 * (double)(ticks / step) * 0.5 || seen[1][k] < 0.5 * (double)(ticks / step) * 0.5) continue; // beide Hälften überwiegend erlebt
        a0.push_back(act[0][k] / seen[0][k]); a1.push_back(act[1][k] / seen[1][k]);
        c0.push_back(care[0][k] / seen[0][k]); c1.push_back(care[1][k] / seen[1][k]);
        g.push_back(gives[k]); sum += gives[k];
        lazy += (act[0][k] + act[1][k]) / (seen[0][k] + seen[1][k]) < 0.05;
    }
    std::vector<double> cs;
    double cAll = 0, cTop = 0;
    for (size_t k = 0; k < c0.size(); k++) { cs.push_back(c0[k] + c1[k]); cAll += cs.back(); }
    std::sort(cs.rbegin(), cs.rend());
    for (size_t k = 0; k < cs.size() / 5; k++) cTop += cs[k];
    std::printf("Innendienst: %.1f %% der Zeit im Mittel, die 20 %% mit der meisten Pflege leisten %.0f %% davon\n", c0.empty() ? 0.0 : 50.0 * cAll / (double)c0.size(), Pc(cTop, cAll));
    std::vector<double> gs = g;
    std::sort(gs.rbegin(), gs.rend());
    double top = 0;
    for (size_t k = 0; k < gs.size() / 5; k++) top += gs[k];
    std::printf("Fleiss (%zu Tiere): Rangkorrelation 1. gegen 2. Haelfte %.2f (nur Innendienst %.2f), Fleissigste 20 %% geben %.0f %% von %.0f Futtergaben, unter 5 %% der Zeit beschaeftigt: %.0f %%\n",
                a0.size(), Spearman(a0, a1), Spearman(c0, c1), Pc(top, sum), sum, Pc(lazy, (double)a0.size()));
    std::vector<double> tr;
    double trAll = 0, trTop = 0;
    for (int i = 1; i < N; i++)
        if (w.Ants.Ants[i].state != AntState::Unborn) { tr.push_back(std::max(0.0f, w.Bio[i].trips - trips0[(size_t)i])); trAll += tr.back(); }
    std::sort(tr.rbegin(), tr.rend());
    for (size_t k = 0; k < tr.size() / 5; k++) trTop += tr[k];
    std::printf("Futtergaben: %d von Heimkehrenden, %d von Ruhenden; Sammelgaenge %.0f, davon %.0f %% durch die fleissigsten 20 %%\n", givesHome, givesNest, trAll, Pc(trTop, trAll));
    if (remove) std::printf("Nach Tag %.1f die %d Aktivsten entfernt\n", w.Clock.day * 0.5, removed);
    return 0;
}
