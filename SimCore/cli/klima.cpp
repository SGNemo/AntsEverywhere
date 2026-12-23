// antsim klima [--seed N] [--hours H] [--set ...]
// Wärme und Feuchte im Nest nachmessen: Spanne der fertigen Kammern je Tageszeit, wo Eier, Larven und Puppen liegen,
// Tagesgang und Umzüge der Brut. Gezählt wird ab der Hälfte der Laufzeit (vorher gibt es kaum fertige Kammern).
#include <cstdio>
#include <vector>
#include <algorithm>
#include "antsim/SimWorld.h"

using namespace AntSim;

int ClimateCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours)
{
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    long long ticks = (long long)(hours * 3600.0 / w.TickSeconds), step = 1200;
    struct Bin { double n = 0, lo = 0, hi = 0, best = 0, t[4] = {}, d[4] = {}, c[4] = {}, rh[4] = {}, lamp = 0; } bins[8];
    double dryOld[2] = {}, chambers = 0, wet[2] = {9, -9}, spread = 0, spreadMax = 0, samples = 0, warmPk = 0, larvaWarm = 0;
    int pkMoves = 0, lastPk = -1, moved0 = 0;
    for (long long t = 0; t < ticks; t += step)
    {
        w.Step((int)step);
        if (t < ticks / 2) { moved0 = w.Ants.Stats[AntStat::BroodMoved]; lastPk = w.Ants.Stats[AntStat::PupaChamber]; continue; }
        const GridInfo& g = w.Soil.Grid;
        Bin& b = bins[math::clamp((int)(w.Clock.DayPhase() * 8.0f), 0, 7)];
        float lo = 99, hi = -99, best = -99;
        for (int k = 0; k < w.Ants.Chambers.Length(); k++)
        {
            float4 ch = w.Ants.Chambers[k], inf = w.Ants.ChamberInfo[k];
            if (ch.w <= 0.0f || inf.y < 0.85f * inf.x || w.Ants.ChamberShape[k].w < 0.6f) continue;
            int3 c = int3(ch.xyz());
            float q = w.Habitat.GroundTemperature(c), rh = w.Habitat.HumidityAt(w, c, false);
            lo = math::min(lo, q); hi = math::max(hi, q); if (q <= 28.0f) best = math::max(best, q);
            chambers++; dryOld[0] += w.Soil.Humidity(c); dryOld[1] += rh;
            wet[0] = std::min(wet[0], (double)rh); wet[1] = std::max(wet[1], (double)rh);
        }
        if (hi < lo) continue;
        b.n++; b.lo += lo; b.hi += hi; b.best += best; b.lamp += w.Habitat.LampPower;
        samples++; spread += hi - lo; spreadMax = std::max(spreadMax, (double)(hi - lo));
        int pk = w.Ants.Stats[AntStat::PupaChamber];
        if (pk != lastPk) pkMoves++;
        lastPk = pk; warmPk += pk > 0; larvaWarm += w.Ants.Stats[AntStat::LarvaWarm];
        for (int i = 0; i < w.Ants.BroodItems.Length(); i++)
        {
            const Brood& br = w.Ants.BroodItems[i];
            if (br.stage == Brood::None || !g.InBounds(br.cell)) continue;
            int s = br.stage & 3;
            b.c[s]++; b.t[s] += w.Habitat.TemperatureAt(w, br.cell); b.rh[s] += w.Habitat.HumidityAt(w, br.cell, false);
            b.d[s] += w.Soil.InitialHeight[g.Column(br.cell)] - br.cell.y;
        }
    }
    std::printf("Seed %u, %.1f h = %.1f Kolonietage, %d Arbeiterinnen\n", seed, hours, w.Clock.day, w.Ants.ActiveAnts() - 1);
    std::printf("Uhr  Lampe | Kammern kalt..warm  beste<=28 | Eier  Larven Puppen C | Eier Larven Puppen mm tief\n");
    double sum[4] = {}, cnt[4] = {}, rh[4] = {}, tmin[4] = {99, 99, 99, 99}, tmax[4] = {-99, -99, -99, -99}, bestSum = 0;
    for (int i = 0; i < 8; i++)
    {
        const Bin& b = bins[i];
        if (b.n == 0) continue;
        bestSum += b.best / b.n / 8.0;
        auto T = [&](int s) { return b.c[s] > 0 ? b.t[s] / b.c[s] : 0.0; };
        auto D = [&](int s) { return b.c[s] > 0 ? b.d[s] / b.c[s] : 0.0; };
        for (int s = 1; s < 4; s++) if (b.c[s] > 0) { sum[s] += b.t[s]; rh[s] += b.rh[s]; cnt[s] += b.c[s]; tmin[s] = std::min(tmin[s], T(s)); tmax[s] = std::max(tmax[s], T(s)); }
        std::printf("%02d   %.2f  | %5.1f..%5.1f       %5.1f    | %5.1f %5.1f %5.1f    | %4.0f %4.0f %4.0f\n", (6 + 3 * i) % 24, b.lamp / b.n, b.lo / b.n, b.hi / b.n, b.best / b.n, T(1), T(2), T(3), D(1), D(2), D(3));
    }
    auto M = [&](const double* v, int s) { return cnt[s] > 0 ? v[s] / cnt[s] : 0.0; };
    std::printf("Mittel: Eier %.2f, Larven %.2f, Puppen %.2f C, waermste Kammer bis 28: %.2f; Tagesgang Puppen %.1f..%.1f C\n", M(sum, 1), M(sum, 2), M(sum, 3), bestSum, tmin[3], tmax[3]);
    std::printf("Feuchte: Kammermitte alt %.2f, mit Wandsuche %.2f (Kammern %.2f..%.2f); Eier %.2f, Larven %.2f, Puppen %.2f\n", dryOld[0] / std::max(1.0, chambers), dryOld[1] / std::max(1.0, chambers), wet[0], wet[1], M(rh, 1), M(rh, 2), M(rh, 3));
    std::printf("Kammern %.1f, Spanne im Mittel %.2f C, groesste %.2f; Puppenkammer gesetzt %.0f %%, Wechsel %d, Larven warm %.0f %%, Brut getragen %d\n", chambers / std::max(1.0, samples), spread / std::max(1.0, samples), spreadMax,
                100 * warmPk / std::max(1.0, samples), pkMoves, 100 * larvaWarm / std::max(1.0, samples), w.Ants.Stats[AntStat::BroodMoved] - moved0);
    // Langsamer Zeitraffer: Im schnellen dauert ein Tag nur wenige Minuten, dann kommt das Umtragen nicht hinterher.
    // Zwei Tage bei Z = 10 (nach einem Tag Eingewöhnung): Tiefe der Puppen- und Larvenplätze je Tageszeit.
    {
        ants.colony.timeLapse = 10.0f;
        const long long day = (long long)(8640.0 / w.TickSeconds), dt = 600;
        struct Row { double n = 0, d[4] = {}, q[4] = {}, c[4] = {}, pd = 0, in = 0, lo = 0, hi = 0; } rows[8];
        int moves = 0, last = w.Ants.Stats[AntStat::PupaChamber], since = 0; double busy = 0, tn = 0;
        for (long long t = 0; t < 3 * day; t += dt)
        {
            w.Step((int)dt);
            const GridInfo& g = w.Soil.Grid;
            int pk = w.Ants.Stats[AntStat::PupaChamber];
            if (pk != last && t >= day) moves++;
            last = pk;
            if (t < day) { since = w.Ants.Stats[AntStat::BroodMoved]; continue; }
            Row& r = rows[math::clamp((int)(w.Clock.DayPhase() * 8.0f), 0, 7)];
            float lo = 99, hi = -99;
            for (int k = 0; k < w.Ants.Chambers.Length(); k++)
            {
                float4 inf = w.Ants.ChamberInfo[k];
                if (w.Ants.Chambers[k].w <= 0.0f || inf.y < 0.85f * inf.x) continue;
                float q = w.Habitat.GroundTemperature(int3(w.Ants.Chambers[k].xyz())); lo = math::min(lo, q); hi = math::max(hi, q);
            }
            int3 pc = int3(w.Ants.Chambers[pk].xyz());
            r.n++; r.pd += w.Soil.InitialHeight[g.Column(pc)] - pc.y; r.lo += lo; r.hi += hi;
            for (int i = 0; i < w.Ants.BroodItems.Length(); i++)
            {
                const Brood& br = w.Ants.BroodItems[i];
                if (br.stage == Brood::None || !g.InBounds(br.cell)) continue;
                int s = br.stage & 3;
                r.c[s]++; r.q[s] += w.Habitat.TemperatureAt(w, br.cell); r.d[s] += w.Soil.InitialHeight[g.Column(br.cell)] - br.cell.y;
                if (s == Brood::Pupa) r.in += ChamberUtil::Inside(br.cell, w.Ants.Chambers[pk], w.Ants.ChamberShape[pk]);
            }
            for (int i = 1; i < w.Ants.Ants.Length(); i++) busy += w.Ants.Ants[i].state == AntState::BroodCarry;
            tn++;
        }
        std::printf("Zeitraffer 10, zwei Tage: Uhr  Kammern C  | Ziel mm, Puppen dort %% | Eier Larven Puppen mm tief | Puppen C\n");
        for (int i = 0; i < 8; i++)
        {
            const Row& r = rows[i];
            auto A = [&](const double* v, int s) { return r.c[s] > 0 ? v[s] / r.c[s] : 0.0; };
            if (r.n > 0) std::printf("   %02d  %.1f..%.1f | %3.0f  %3.0f | %3.0f %3.0f %3.0f | %.1f\n", (6 + 3 * i) % 24, r.lo / r.n, r.hi / r.n, r.pd / r.n, r.c[3] > 0 ? 100 * r.in / r.c[3] : 0.0, A(r.d, 1), A(r.d, 2), A(r.d, 3), A(r.q, 3));
        }
        std::printf("   Wechsel der Puppenkammer %d, Brut getragen %d, im Mittel %.1f Traegerinnen\n", moves, w.Ants.Stats[AntStat::BroodMoved] - since, busy / std::max(1.0, tn));
        ants.colony.timeLapse = 100.0f;
    }
    // Alle Kammern einzeln: Tiefe (mm), Ausbaustufe, gegraben von geplant (mm³), Belegung, Wärme jetzt
    std::printf("Kammer  tief  Stufe  gegraben/geplant  belegt  Waerme  (0 = Koenigin, P = Puppen)\n");
    for (int k = 0; k < w.Ants.Chambers.Length(); k++)
    {
        float4 ch = w.Ants.Chambers[k], inf = w.Ants.ChamberInfo[k];
        if (ch.w <= 0.0f) continue;
        int3 c = int3(ch.xyz());
        std::printf("  %2d%s  %5.0f  %.2f  %5.0f/%-5.0f  %5.0f  %.1f\n", k, k == w.Ants.Stats[AntStat::PupaChamber] ? "P" : " ", (float)w.Soil.InitialHeight[w.Soil.Grid.Column(c)] - ch.y,
                    w.Ants.ChamberShape[k].w, inf.y, inf.x, inf.z, w.Habitat.GroundTemperature(c));
    }
    // Profil im Boden unter der Lampe, in der Mitte und auf der feuchten Seite
    const GridInfo& g = w.Soil.Grid;
    std::printf("Boden jetzt (Uhr %.1f): Tiefe mm  Lampe  Mitte  feuchte Seite\n", w.Habitat.DayClock);
    for (int d : {2, 10, 20, 35, 50, 70, 90, 110, 140, 170, 190})
    {
        auto at = [&](float fx, float fz) { int x = (int)(fx * g.size.x), z = (int)(fz * g.size.z); return w.Habitat.GroundTemperature(int3(x, w.Soil.InitialHeight[g.Column(int3(x, 0, z))] - d, z)); };
        std::printf("   %3d  %.1f  %.1f  %.1f\n", d, at(ants.habitat.lampX, ants.habitat.lampZ), at(0.6f, 0.4f), at(ants.habitat.wetX, ants.habitat.wetZ));
    }
    // Versuch Befeuchten: die Puppenkammer trocknet aus (gerade noch ohne zu bröckeln), um eine andere Kammer ist es nass. Folgt die Brut?
    // (Vergleich ohne Feuchte-Wirkung: --set broodDry=0)
    int from = w.Ants.Stats[AntStat::PupaChamber], to = -1;
    for (int k = 1; k < w.Ants.Chambers.Length(); k++)
    {
        float4 inf = w.Ants.ChamberInfo[k];
        if (k == from || w.Ants.Chambers[k].w <= 0.0f || inf.y < 0.85f * inf.x || w.Ants.ChamberShape[k].w < 0.6f) continue;
        if (to < 0 || inf.y > w.Ants.ChamberInfo[to].y) to = k;
    }
    if (to < 0) { std::printf("Befeuchten: keine zweite fertige Kammer\n"); return 0; }
    auto soak = [&](int k, float level)
    {
        int3 c = int3(w.Ants.Chambers[k].xyz());
        for (int z = c.z - 14; z <= c.z + 14; z++) for (int y = c.y - 10; y <= c.y + 10; y++) for (int x = c.x - 14; x <= c.x + 14; x++)
        {
            int3 q(x, y, z);
            if (!g.InBounds(q)) continue;
            byte t = w.Soil.Cells[g.Index(q)];
            if (t == CellType::Soil || t == CellType::Loose) w.Soil.Moisture[g.Index(q)] = level;
        }
    };
    auto inPlace = [&](int k) // Anteil der Puppen in Kammer k
    {
        int n = 0, in = 0;
        for (int i = 0; i < w.Ants.BroodItems.Length(); i++)
        {
            const Brood& br = w.Ants.BroodItems[i];
            if (br.stage != Brood::Pupa) continue;
            n++; in += ChamberUtil::Inside(br.cell, w.Ants.Chambers[k], w.Ants.ChamberShape[k]);
        }
        return n > 0 ? 100.0 * in / n : 0.0;
    };
    if (from > 0) soak(from, 0.17f);
    soak(to, 0.5f);
    double before = inPlace(to);
    std::printf("Befeuchten: Kammer %d trocken (Luft %.2f), Kammer %d nass (%.2f)\n", from, w.Habitat.HumidityAt(w, int3(w.Ants.Chambers[math::max(0, from)].xyz()), false),
                to, w.Habitat.HumidityAt(w, int3(w.Ants.Chambers[to].xyz()), false));
    std::printf("   min  Puppenkammer  in der nassen %%  in der trockenen %%  getragen\n   %3d  %12d  %15.0f  %18.0f\n", 0, from, before, inPlace(math::max(0, from)));
    moved0 = w.Ants.Stats[AntStat::BroodMoved];
    for (int i = 1; i <= 60; i++)
    {
        w.Step(1200); soak(to, 0.5f); if (from > 0) soak(from, 0.17f);
        if (i % 10 == 0) std::printf("   %3d  %12d  %15.0f  %18.0f  %8d\n", i, w.Ants.Stats[AntStat::PupaChamber], inPlace(to), inPlace(math::max(0, from)), w.Ants.Stats[AntStat::BroodMoved] - moved0);
    }
    return 0;
}
