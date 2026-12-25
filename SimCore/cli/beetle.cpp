// antsim kaefer [--seed N] [--hours H Vorlauf] [--set ...]
// Marienkäfer an der Läusepflanze: 25 Käfer nacheinander, je höchstens 10 min beobachtet wie bei Novgorodova 2005
// (25 von 25 angegriffen), Dauer des Angriffs (Völkl 1995: 47 ± 30 s), Läuse mit und ohne Ameisen, Untergrenze bei endlos.
#include <cmath>
#include <cstdio>
#include <vector>
#include "antsim/SimWorld.h"

using namespace AntSim;

namespace
{
    int bad = 0;
    void Check(bool ok, const char* what, double got) { std::printf("  %s %s: %.2f\n", ok ? "ok    " : "FEHLER", what, got); bad += !ok; }
    /// Nur die Umgebung rechnen, die Ameisen stehen still im Nest (care: die Läuse gelten als gepflegt).
    void Alone(SimWorld& w, double seconds, float z, bool care = false)
    {
        ColonySettings c; c.timeLapse = z;
        for (long long i = 0, n = (long long)(seconds / SimWorld::TickSeconds); i < n; i++) { w.Tick++; w.Clock.Advance(c, SimWorld::TickSeconds); w.Habitat.ScheduleTick(w, SimWorld::TickSeconds); if (care && w.Tick % 1200 == 0) w.Habitat.TapAphid((int)(w.Tick / 1200 % w.Habitat.Aphids.Length()), 0.0f); }
    }
}

int BeetleCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours)
{
    constexpr int N = 25;
    const float rate = ants.habitat.beetlePerDay;
    ants.habitat.beetlePerDay = 0.0f; // nur die gerufenen
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    Habitat& h = w.Habitat;
    if (!h.On) { std::printf("habitatOn ist aus\n"); return 1; }
    int seen = 0, guarded = 0;
    for (long long t = 0, n = (long long)(hours * 3600.0 / SimWorld::TickSeconds); t < n; t += 100)
    {
        w.Step((int)(n - t < 100 ? n - t : 100));
        if (t > n / 2) { seen++; guarded += h.Stats[HabitatStat::Guards] > 0; }
    }
    const int start = h.AphidCount(), workers = w.Ants.ActiveAnts();
    int least = start, attacked = 0, gone = 0, landed = 0, ate = 0;
    double contact = 0, contact2 = 0, firstSum = 0, firstMax = 0, stageBite = 0, stageAcid = 0, inside = 0, near1 = 0;
    float jump = 0.0f, lowest = 1e9f, highest = 0.0f;
    std::vector<int> fresh;
    for (int k = 0; k < N; k++)
    {
        while (h.Ladybird.There()) w.Step(20);
        const int hit0 = h.Stats[HabitatStat::BeetleAttacked], ate0 = h.Stats[HabitatStat::BeetleAte], v0 = h.Stats[HabitatStat::BeetleVisits];
        h.Keeper(KeeperAction::Beetle, 1);
        double land = -1, first = -1; float hold = 0; bool full = true;
        float3 last = h.Ladybird.pos; byte lastState = BeetleState::FlyIn;
        for (int t = 0; t < 600 * 20; t++)
        {
            w.Step(1);
            const Beetle& b = h.Ladybird;
            if (!b.There()) { full = false; break; }
            const double s = t * SimWorld::TickSeconds;
            if (b.OnPlant())
            {
                if (land < 0) land = s;
                lowest = math::min(lowest, b.h); highest = math::max(highest, b.h);
                jump = math::max(jump, math::length(b.pos - last));
                if (b.attackers > 0 && first < 0) first = s;
                hold = b.contact;
                if (t % 4 == 0)
                    for (int i = 1; i < w.Ants.Ants.Length(); i++)
                    {
                        const Ant& a = w.Ants.Ants[i];
                        if (a.state == AntState::Unborn) continue;
                        float3 to = float3(a.cell) - (b.pos + b.up);
                        if (math::length(to) < 6.0f)
                        {
                            float along = math::clamp(math::dot(to, b.fwd), -2.4f, 2.4f);
                            near1++; inside += math::length(to - b.fwd * along) < 2.0f;
                        }
                        if (w.Ants.Orders[i].kind == OrderKind::Beetle) { stageBite += w.Ants.Orders[i].stage == 1; stageAcid += w.Ants.Orders[i].stage == 2; }
                    }
            }
            last = b.pos; lastState = b.state;
        }
        landed += h.Stats[HabitatStat::BeetleVisits] - v0;
        ate += h.Stats[HabitatStat::BeetleAte] - ate0;
        if (h.Stats[HabitatStat::BeetleAttacked] > hit0)
        {
            attacked++; contact += hold; contact2 += hold * hold;
            firstSum += first - land; firstMax = std::fmax(firstMax, first - land);
        }
        if (h.Stats[HabitatStat::BeetleAttacked] == hit0) std::printf("  Käfer %d nicht angegriffen: gelandet %d, noch da %d, Zustand %d, Höhe %.1f, gefressen %d, Wachen %d, Uhrzeit %.1f\n", k + 1, land >= 0, full, h.Ladybird.state, h.Ladybird.h, h.Stats[HabitatStat::BeetleAte] - ate0, h.Stats[HabitatStat::Guards], h.DayClock);
        gone += !full;
        if (full) h.Keeper(KeeperAction::Beetle, 0);
        least = math::min(least, h.AphidCount());
    }
    const double mean = contact / std::fmax(1, attacked), dev = std::sqrt(std::fmax(0.0, contact2 / std::fmax(1, attacked) - mean * mean));
    std::printf("Startwert %u, %d Arbeiterinnen, %d Läuse, Voreinstellung %.2f Besuche je Kolonietag\nMit Ameisen, %d Käfer je höchstens 10 min\n", seed, workers, start, rate, N);
    std::printf("         Läuse bewacht in %.0f %% der zweiten Hälfte des Vorlaufs (geschützte Lauskolonien über 95 %%, Novgorodova 2015)\n", 100.0 * guarded / math::max(1, seen));
    Check(landed == N, "gelandet", landed);
    Check(attacked >= 24, "angegriffen (Studie 25 von 25)", attacked);
    std::printf("         erster Biss nach %.0f s im Mittel, spätestens %.0f s; %d sind von selbst wieder weg\n", firstSum / std::fmax(1, attacked), firstMax, gone);
    Check(mean > 30 && mean < 64, "Angriff je Käfer in s (Studie 47 ± 30)", mean);
    std::printf("         Streuung %.0f s, Beißen %.0f %%, Säure %.0f %%\n", dev, 100 * stageBite / std::fmax(1, stageBite + stageAcid), 100 * stageAcid / std::fmax(1, stageBite + stageAcid));
    Check(jump < 1.0f, "größter Schritt am Stängel je Tick (Zellen)", jump);
    std::printf("         am Stängel zwischen %.1f und %.1f mm Höhe, Ameisenmitte im Käfer %.1f %% der nahen Proben\n", lowest, highest, 100 * inside / std::fmax(1, near1));
    Check(least >= ants.habitat.aphidMin, "Läuse, kleinster Bestand mit Ameisen", least);
    std::printf("         gefressen %.2f je Käfer, Bestand %d -> %d\n", ate / (double)N, start, h.AphidCount());
    const double withAnts = ate / (double)N;

    std::printf("Ohne Ameisen, %d Käfer\n", N);
    for (int pass = 0; pass < 2; pass++)
    {
        AntSettings as = ants; as.habitat.endless = pass == 1;
        SimWorld u;
        u.Init(&soil, &as, seed, &motion);
        const int a0 = u.Habitat.AphidCount(); int low = a0;
        for (int k = 0; k < N; k++)
        {
            u.Habitat.Keeper(KeeperAction::Beetle, 1);
            for (int t = 0; t < 600; t += 10) { Alone(u, 10, 1); low = math::min(low, u.Habitat.AphidCount()); }
            u.Habitat.Keeper(KeeperAction::Beetle, 0); Alone(u, 20, 1);
        }
        if (pass == 0) { Check(u.Habitat.AphidCount() < a0 / 2, "Vorräte endlich: Läuse danach", u.Habitat.AphidCount());
                         Check(u.Habitat.Stats[HabitatStat::BeetleAte] / (double)N > 2.0 * withAnts, "gefressen je Käfer", u.Habitat.Stats[HabitatStat::BeetleAte] / (double)N); }
        else Check(low >= as.habitat.aphidMin, "Vorräte endlos: kleinster Bestand", low);
    }
    {
        // Wie oft kommt er von selbst? 60 Kolonietage bei Zeitraffer 100, und mit Schalter aus nie
        for (int pass = 0; pass < 2; pass++)
        {
            AntSettings as = ants; as.habitat.beetlePerDay = rate; as.habitat.beetleOn = pass == 0;
            SimWorld u; u.Init(&soil, &as, seed, &motion);
            Alone(u, 60 * 864.0, 100, true);
            int v = u.Habitat.Stats[HabitatStat::BeetleVisits];
            if (pass == 0) Check(rate <= 0.0f || (v >= 3 && v <= 25), "Besuche in 60 Kolonietagen", v);
            else Check(v == 0, "beetleOn = 0: Besuche", v);
        }
    }
    std::printf("%s\n", bad ? "FEHLER" : "Alles in Ordnung");
    return bad ? 1 : 0;
}
