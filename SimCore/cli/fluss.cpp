// antsim fluss --hours H --seed N: Wie flüssig sehen die Ameisen aus? Misst nur die Körper-Schicht (Darstellung), 60 Bilder je s:
//   Rucke   = Sprung der Bewegung von einem Bild zum nächsten (zweite Differenz über 0,3 mm), je Ameise und Sekunde
//   zurück  = Weg, den die Brust gegen ihre eigene letzte Bewegung macht (Zittern), mm je Ameise und Sekunde
//   starr   = Anteil der Sekunden, in denen eine stehende Ameise Körper / Fühler praktisch nicht bewegt (unter 0,05 mm)
//   Vielfalt = Streuung zwischen den Ameisen (Fühler-Ausschlag, Schrittlänge), 0 = alle gleich
#include "antsim/SimWorld.h"
#include "antsim/AntRig.h"
#include <algorithm>
#include <cstdio>
#include <vector>

using namespace AntSim;

int FlowCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours)
{
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    long long warm = (long long)(hours * 3600.0 / SimWorld::TickSeconds + 0.5);
    for (long long done = 0; done < warm;) { int k = (int)std::min<long long>(200, warm - done); w.Step(k); done += k; }

    const int Fps = 60, Seconds = 20, Settle = 60, N = w.Ants.Ants.Length();
    enum { Thorax, Head, Gaster, Tip, FootP, Kinds };
    static const char* names[Kinds] = { "Brust", "Kopf", "Hinterleib", "Fühlerspitze", "Fuß" };
    const int Points = 3 + 2 + 6;
    auto kindOf = [](int p) { return p < 3 ? p : p < 5 ? (int)Tip : (int)FootP; };
    std::vector<float3> p1(N * Points), p2(N * Points), lo(N * 5), hi(N * 5);
    std::vector<int> seen(N, 0);
    std::vector<char> walked(N, 0);
    std::vector<double> back(N, 0.0), tipPath(N, 0.0);
    std::vector<int> tipFrames(N, 0);
    double rucks[2][Kinds] = {}, antSec[2] = {}, backSum[2] = {}, worst[2][Kinds] = {};
    long long stillSec = 0, stiffBody = 0, stiffTip = 0;
    AntRigSystem rig;
    double simAcc = 0;
    for (int fr = 0; fr < Settle + Fps * Seconds; fr++)
    {
        simAcc += 1.0 / Fps;
        int ticks = (int)(simAcc / SimWorld::TickSeconds + 1e-6);
        if (ticks > 0) { w.Step(ticks); simAcc -= ticks * SimWorld::TickSeconds; }
        w.Motion.ScheduleBodies(1.0f / Fps, &w.Ants, &w.Soil);
        rig.Ensure(N);
        for (int i = 0; i < N; i++) rig.Detail[i] = 1;
        rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
        if (fr < Settle) continue;
        const int sec = (fr - Settle) % Fps;
        for (int i = 0; i < N; i++)
        {
            const AntBody& b = w.Motion.Bodies[i];
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn || b.init == 0) { seen[i] = 0; continue; }
            const AntGait& g = w.Motion.Gait[i];
            const bool walk = g.mode == GaitMode::Walk && g.speed > 0.01f;
            float3 now[Points];
            const float3* j = &rig.Joints[i * RigLayout::JointsPerAnt];
            now[0] = b.thorax; now[1] = b.head - b.thorax; now[2] = b.gaster - b.thorax;
            for (int sd = 0; sd < 2; sd++) now[3 + sd] = j[RigLayout::Legs * 3 + sd * 3 + 2] - b.head;
            for (int k = 0; k < 6; k++) now[5 + k] = j[k * 3 + 2];
            // weit versetzt (Zeitsprung, neu aufgestellt): von vorn zählen
            if (seen[i] > 0 && math::distance(now[0], p1[i * Points]) > 0.3f) seen[i] = 0;
            if (seen[i] >= 2)
            {
                antSec[walk] += 1.0 / Fps;
                for (int p = 0; p < Points; p++)
                {
                    const float3 d1 = now[p] - p1[i * Points + p], d0 = p1[i * Points + p] - p2[i * Points + p];
                    const float jump = math::length(d1 - d0);
                    if (jump > 0.03f) rucks[walk][kindOf(p)] += 1.0;
                    worst[walk][kindOf(p)] = std::max(worst[walk][kindOf(p)], (double)jump);
                    if (p == 0 && math::dot(d1, d0) < 0.0f) { backSum[walk] += math::length(d1); back[i] += math::length(d1); }
                    if (p == 3) { tipPath[i] += math::length(d1); tipFrames[i]++; }
                }
            }
            if (sec == 0 || seen[i] == 0) { walked[i] = seen[i] == 0 && sec != 0; for (int p = 0; p < 5; p++) lo[i * 5 + p] = hi[i * 5 + p] = now[p]; }
            walked[i] = (char)(walked[i] || walk);
            for (int p = 0; p < 5; p++) { lo[i * 5 + p] = math::min(lo[i * 5 + p], now[p]); hi[i * 5 + p] = math::max(hi[i * 5 + p], now[p]); }
            if (sec == Fps - 1 && !walked[i])
            {
                auto range = [&](int p) { return math::length(hi[i * 5 + p] - lo[i * 5 + p]); };
                stillSec++;
                if (std::max(range(0), std::max(range(1), range(2))) < 0.005f) stiffBody++;
                if (std::max(range(3), range(4)) < 0.005f) stiffTip++;
            }
            for (int p = 0; p < Points; p++) { p2[i * Points + p] = p1[i * Points + p]; p1[i * Points + p] = now[p]; }
            seen[i]++;
        }
    }
    std::printf("Fluss, Seed %u: %d s mit %d Bildern je s\n", seed, Seconds, Fps);
    for (int k = 1; k >= 0; k--)
    {
        const double t = std::max(1e-6, antSec[k]);
        std::printf("  %-7s (%.0f Ameisen-Sekunden) Rucke je s:", k ? "laufend" : "stehend", antSec[k]);
        for (int p = 0; p < Kinds; p++) std::printf(" %s %.2f (max %.2f mm)", names[p], rucks[k][p] / t, 10.0 * worst[k][p]);
        std::printf("; zurück %.3f mm/s\n", 10.0 * backSum[k] / t);
    }
    std::printf("  stehende Sekunden %lld, davon starr: Körper %.0f %%, Fühler %.0f %%\n", stillSec, 100.0 * stiffBody / std::max(1LL, stillSec), 100.0 * stiffTip / std::max(1LL, stillSec));
    double mean = 0, var = 0; int n = 0;
    for (int i = 1; i < N; i++) if (tipFrames[i] > Fps * 5) { mean += tipPath[i] / tipFrames[i]; n++; }
    mean /= std::max(1, n);
    for (int i = 1; i < N; i++) if (tipFrames[i] > Fps * 5) { double d = tipPath[i] / tipFrames[i] - mean; var += d * d; }
    std::printf("  Fühler: im Mittel %.1f mm/s, Streuung zwischen den Tieren %.0f %%\n", mean * Fps * 10.0, 100.0 * std::sqrt(var / std::max(1, n)) / std::max(1e-9, mean));
    std::vector<int> order;
    for (int i = 0; i < N; i++) if (back[i] > 0.0) order.push_back(i);
    std::sort(order.begin(), order.end(), [&](int x, int y) { return back[x] > back[y]; });
    for (int k = 0; k < (int)order.size() && k < 5; k++)
    {
        const int i = order[k];
        const int3 c = w.Ants.Ants[i].cell;
        std::printf("  am meisten zurück: Ameise %d, %.2f mm, Zustand %d, Zelle %d,%d,%d, %.1f cm von der Königin\n", i, 10.0 * back[i], (int)w.Ants.Ants[i].state, c.x, c.y, c.z, math::distance(w.Motion.Bodies[i].thorax, w.Motion.Bodies[0].thorax));
    }
    rig.Dispose();
    return 0;
}
