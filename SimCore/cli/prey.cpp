// antsim beute [--seed N] [--minutes M] [--set ...]
// Futtertiere, wie man sie sieht: Stecken sie in Boden, Steinen, Rinde oder ineinander, laufen sie noch,
// liegt der Mehlwurm nach dem Hineinlegen gestreckt? Ab und zu legt der Halter Mehlwurm und Grille nach.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "antsim/SimWorld.h"

using namespace AntSim;

int PreyCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours)
{
    static const char* Names[] = {"Fliege", "Mehlwurm", "Grille"};
    static const float Half[] = {0.11f, 0.50f, 0.34f}, Radius[] = {0.045f, 0.072f, 0.07f}; // cm
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    w.Step(1);
    Habitat& h = w.Habitat;
    double n[3] = {}, hit[3] = {}, deep[3] = {}, way[3] = {}, walkS[3] = {}, pairs = 0, pairHit = 0;
    double gravel[3] = {}, wall[3] = {};
    float wormMin = 1e9f; int landed = 0;
    float3 last[Habitat::MaxPrey]; float air[Habitat::MaxPrey] = {}; int lastKind[Habitat::MaxPrey];
    for (int& k : lastKind) k = -1;
    const float dt = 0.05f;
    const long long ticks = (long long)(hours * 3600.0 / w.TickSeconds);
    for (long long t = 0; t < ticks; t++)
    {
        if (t % 6000 == 100) { h.Keeper(KeeperAction::Insect, 1); h.Keeper(KeeperAction::Insect, 2); }
        w.Step(1);
        w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil);
        float3 a[Habitat::MaxPrey], b[Habitat::MaxPrey]; float r[Habitat::MaxPrey]; bool ok[Habitat::MaxPrey] = {};
        for (int i = 0; i < h.PreyItems.Length(); i++)
        {
            const Prey& p = h.PreyItems[i]; const InsectBody& q = h.Insects[i];
            if (p.mg <= 0.0f || q.init == 0) { lastKind[i] = -1; continue; }
            if (p.state == PreyState::Air) { air[i] = 0.0f; lastKind[i] = -1; continue; }
            air[i] += dt;
            if (p.kind == PreyKind::Mealworm && air[i] > 0.29f && air[i] < 0.36f)
            {
                landed++; wormMin = std::min(wormMin, math::length(q.spine[0] - q.spine[InsectBody::Spine - 1]));
            }
            if (lastKind[i] == p.kind && p.state == PreyState::Walk) { way[p.kind] += math::length(q.feet - last[i]); walkS[p.kind] += dt; }
            last[i] = q.feet; lastKind[i] = p.kind;
            r[i] = Radius[p.kind];
            a[i] = p.kind == PreyKind::Mealworm ? q.spine[0] : q.feet + q.fwd * Half[p.kind];
            b[i] = p.kind == PreyKind::Mealworm ? q.spine[InsectBody::Spine - 1] : q.feet - q.fwd * Half[p.kind];
            a[i] += q.up * (r[i] * 1.2f); b[i] += q.up * (r[i] * 1.2f);
            ok[i] = air[i] > 0.5f;
            if (!ok[i] || t % 10 != 0) continue;
            float worst = 0.0f;
            for (int k = 0; k <= 4; k++)
            {
                float3 nrm, at = p.kind == PreyKind::Mealworm ? q.spine[std::min(k, InsectBody::Spine - 1)] + q.up * (r[i] * 1.2f) : math::lerp(a[i], b[i], 0.25f * (float)k);
                worst = std::max(worst, -w.Motion.Sdf.Distance(at, nrm));
            }
            gravel[p.kind] += h.PreyGravel(p.pos.x, p.pos.z);
            wall[p.kind] += h.PreyWall(p.pos.x, p.pos.z, 1.9f) > 2.2f;
            n[p.kind]++; if (worst > 0.0f) { hit[p.kind]++; deep[p.kind] = std::max(deep[p.kind], (double)worst); }
        }
        if (t % 10 != 0) continue;
        for (int i = 0; i < h.PreyItems.Length(); i++)
            for (int j = i + 1; j < h.PreyItems.Length(); j++)
            {
                if (!ok[i] || !ok[j]) continue;
                float gap = 1e9f;
                for (int u = 0; u <= 8; u++) for (int v = 0; v <= 8; v++)
                    gap = std::min(gap, math::length(math::lerp(a[i], b[i], 0.125f * (float)u) - math::lerp(a[j], b[j], 0.125f * (float)v)));
                if (gap < 1.0f) { pairs++; pairHit += gap < 0.8f * (r[i] + r[j]); }
            }
    }
    for (int k = 0; k < 3; k++)
        std::printf("%-9s %6.0f Proben, Körperachse im Boden/Stein/Rinde %5.2f %% (tiefste %.2f mm), Lauftempo %.1f mm/s\n", Names[k], n[k], n[k] > 0 ? 100.0 * hit[k] / n[k] : 0.0, 10.0 * deep[k], walkS[k] > 0 ? 10.0 * way[k] / walkS[k] : 0.0);
    for (int k = 0; k < 3; k++)
        std::printf("%-9s im Kies %5.2f %%, dicht an einer steilen Kante %5.2f %%\n", Names[k], n[k] > 0 ? 100.0 * gravel[k] / n[k] : 0.0, n[k] > 0 ? 100.0 * wall[k] / n[k] : 0.0);
    std::printf("Tiere ineinander: %.2f %% von %.0f nahen Paaren (< 1 cm)\n", pairs > 0 ? 100.0 * pairHit / pairs : 0.0, pairs);
    std::printf("Mehlwurm 0,3 s nach der Landung: kürzeste Länge Kopf-Ende %.1f mm (gestreckt 11,0), %d Proben\n", landed ? 10.0 * wormMin : 0.0, landed);
    w.Dispose();
    return 0;
}
