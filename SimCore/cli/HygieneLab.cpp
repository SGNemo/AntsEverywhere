// antsim hygiene / antsim alarm: Messläufe zu Hygiene und Alarm (Paket K).
#include "antsim/SimWorld.h"
#include "antsim/SettingsTable.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

using namespace AntSim;

namespace
{
    struct Lab
    {
        SoilSettings soil;
        AntSettings ants;
        MotionSettings motion;
        SimWorld w;
        double hours = 4.0;
        uint seed = 1;
        bool small = false;
        std::vector<std::pair<std::string, std::string>> sets;

        bool Parse(int argc, char** argv)
        {
            for (int i = 2; i < argc; i++)
            {
                std::string a = argv[i];
                bool more = i + 1 < argc;
                if (a == "--small") small = true;
                else if (a == "--hours" && more) hours = std::atof(argv[++i]);
                else if (a == "--seed" && more) seed = (uint)std::atoi(argv[++i]);
                else if (a == "--set" && more)
                {
                    std::string kv = argv[++i], err;
                    size_t e = kv.find('=');
                    if (e == std::string::npos || !ApplySetting(soil, ants, motion, kv.substr(0, e), kv.substr(e + 1), err)) { std::fprintf(stderr, "%s\n", err.c_str()); return false; }
                }
                else { std::fprintf(stderr, "Unbekannt: %s\n", a.c_str()); return false; }
            }
            return true;
        }
        void Run(double seconds) { int n = (int)std::lround(seconds / SimWorld::TickSeconds); while (n > 0) { int k = std::min(n, 20); w.Step(k); n -= k; } }
    };

    struct Seen { bool on = false; double born = 0.0; float size = 0.0f; };
}

/// Lange laufen lassen: Toiletten, Anteil hinausgetragener Toter je Alter, Abfall, Sporen.
int HygieneMain(int argc, char** argv)
{
    Lab l;
    if (!l.Parse(argc, argv)) return 2;
    SimWorld& w = l.w;
    w.Init(&l.soil, &l.ants, l.seed, &l.motion);
    std::vector<Seen> seen((size_t)w.Ants.Corpses.Length());
    std::vector<double> outAfter; // Tage bis hinaus
    int stillIn6 = 0;
    std::printf("Stunde  Tag    Tiere  Toiletten Besuche  Abfall innen/Haufen/raus  Tote innen/Haufen  schimmelnd  Sporen mittel/max  geputzt selbst/andere  Kontakte\n");
    int steps = (int)(l.hours * 60.0);
    for (int m = 1; m <= steps; m++)
    {
        l.Run(60.0);
        double day = w.Clock.day;
        for (size_t k = 0; k < seen.size(); k++)
        {
            const Corpse& c = w.Ants.Corpses[(int)k];
            Seen& s = seen[k];
            if (s.on && (c.state != Corpse::Lying || c.size != s.size))
            {
                if (c.state == Corpse::Midden && c.size == s.size) outAfter.push_back(day - s.born);
                s.on = false;
            }
            if (!s.on && c.state == Corpse::Lying) { s.on = true; s.born = day - c.age * w.Clock.timeLapse / 86400.0; s.size = c.size; }
        }
        if (m % std::max(1, steps / 8) != 0) continue;
        auto h = [&](int i) { return w.Hygiene.Stats[i]; };
        std::printf("%5.2f  %5.1f  %5d  %5d %8d      %4d/%4d/%4d            %3d/%3d         %4d       %.3f/%.3f        %6d/%5d     %7d\n", m / 60.0, day, w.Ants.ActiveAnts(),
            h(HygieneStat::Toilets), h(HygieneStat::ToiletVisits), h(HygieneStat::WasteInside), h(HygieneStat::WasteMidden), h(HygieneStat::WasteOut),
            w.Ants.Stats[AntStat::Corpses], w.Ants.Stats[AntStat::MiddenCorpses], h(HygieneStat::Moldy), h(HygieneStat::SporePermille) / 1000.0, h(HygieneStat::SporeMaxPermille) / 1000.0,
            h(HygieneStat::SelfGrooms), h(HygieneStat::SocialGrooms), h(HygieneStat::Contacts));
        std::fflush(stdout);
    }
    std::printf("\nToiletten (Ecke = 3 und mehr Wände, abseits von Abfall und Brut):\n");
    for (int t = 0; t < w.Hygiene.Toilets.Length(); t++)
    {
        const Toilet& q = w.Hygiene.Toilets[t];
        if (q.uses == 0) continue;
        int chamber = -1;
        for (int k = 0; k < w.Ants.Chambers.Length(); k++) if (ChamberUtil::Inside(q.cell, w.Ants.Chambers[k], w.Ants.ChamberShape[k])) { chamber = k; break; }
        int things = 0;
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++) if (w.Ants.BroodItems[b].stage != Brood::None && math::cmax(math::abs(w.Ants.BroodItems[b].cell - q.cell)) <= 2) things++;
        for (int b = 0; b < w.Hygiene.Waste.Length(); b++) if (w.Hygiene.Waste[b].kind != WasteItem::None && math::cmax(math::abs(w.Hygiene.Waste[b].cell - q.cell)) <= 2) things++;
        std::printf("  %d: Zelle %d,%d,%d  Kammer %d  Wände %d  Besuche %d  anderes daneben %d\n", t, q.cell.x, q.cell.y, q.cell.z, chamber, q.walls, q.uses, things);
    }
    for (const Seen& s : seen) if (s.on && w.Clock.day - s.born > 6.0) stillIn6++;
    int early = 0, by6 = 0;
    for (double d : outAfter) { if (d <= 0.25) early++; if (d <= 6.0) by6++; }
    int all = (int)outAfter.size() + stillIn6;
    std::printf("Tote: %d bewertet, bis 0,25 Tage draußen %.0f %%, bis 6 Tage draußen %.0f %% (Soll 80 %%)\n", all, all ? 100.0 * early / all : 0.0, all ? 100.0 * by6 / all : 0.0);
    std::printf("Gestorben an Sporen %d, kranke Brut vernichtet %d, von der Brut ferngehalten %d\n", w.Hygiene.Stats[HygieneStat::SporeDeaths], w.Hygiene.Stats[HygieneStat::BroodKilled], w.Hygiene.Stats[HygieneStat::KeptOut]);

    // Abnahmetest 1: Leichen gleicher Größe im Nest, wie viele sind nach welcher Zeit draußen?
    {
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
        double d0 = w.Clock.day;
        std::printf("Versuch Tote: %d Leichen im Nest\n", (int)mine.size());
        for (double d : {0.05, 0.25, 1.0, 3.0, 6.0})
        {
            while (w.Clock.day < d0 + d) l.Run(5.0);
            int out = 0;
            for (int k : mine) if (w.Ants.Corpses[k].state != Corpse::Lying) out++;
            std::printf("  nach %.2f Tagen: %d weg (%.0f %%)\n", d, out, mine.empty() ? 0.0 : 100.0 * out / mine.size());
            std::fflush(stdout);
        }
    }
    // Abnahmetest 2: zehn Sammlerinnen (die ältesten) tragen viele Sporen
    {
        std::vector<int> ill;
        for (int n = 0; n < 10; n++)
        {
            int best = -1;
            for (int i = 1; i < w.Ants.Ants.Length(); i++)
                if (w.Ants.Ants[i].state != AntState::Unborn && w.Bio[i].spores < 0.5f && (best < 0 || w.Bio[i].ageDays > w.Bio[best].ageDays)) best = i;
            if (best < 0) break;
            w.Hygiene.Contaminate(w, best, 0.8f); ill.push_back(best);
        }
        double d0 = w.Clock.day;
        int dead0 = w.Hygiene.Stats[HygieneStat::SporeDeaths];
        std::printf("Versuch Sporen: %d alte Tiere mit Last 0,8\n", (int)ill.size());
        for (double d : {0.02, 0.1, 0.25, 0.5, 1.0, 2.0, 4.0})
        {
            while (w.Clock.day < d0 + d) l.Run(2.0);
            double s = 0; for (int i : ill) s += w.Bio[i].spores;
            double young = 0, old = 0; int ny = 0, no = 0;
            for (int i = 1; i < w.Ants.Ants.Length(); i++)
            {
                if (w.Ants.Ants[i].state == AntState::Unborn) continue;
                if (w.Bio[i].ageDays < 20.0f) { young += w.Bio[i].spores; ny++; } else { old += w.Bio[i].spores; no++; }
            }
            std::printf("  nach %.2f Tagen: Befallene im Mittel %.3f, junge %.3f, ältere %.3f, Königin %.3f, gestorben %d, von der Brut ferngehalten %d\n", d, ill.empty() ? 0.0 : s / ill.size(),
                ny ? young / ny : 0.0, no ? old / no : 0.0, w.Bio[0].spores, w.Hygiene.Stats[HygieneStat::SporeDeaths] - dead0, w.Hygiene.Stats[HygieneStat::KeptOut]);
            std::fflush(stdout);
        }
    }
    return 0;
}

/// Drei Versuche nach einer Vorlaufzeit: einzelner Duftstoß, Störung mit Flucht, fremde Ameisen.
int AlarmMain(int argc, char** argv)
{
    Lab l;
    l.hours = 1.0;
    if (!l.Parse(argc, argv)) return 2;
    SimWorld& w = l.w;
    w.Init(&l.soil, &l.ants, l.seed, &l.motion);
    l.Run(l.hours * 3600.0);
    const char* names[] = {"-", "Toilette", "Abfall", "Meiden", "Alarm", "Flucht", "Betasten", "Drohen", "Kampf", "Wache", "Brut tragen", "Brut holen", "Königin", "Brut putzen", "Umzug", "Läuse bewachen", "Käfer", "Sterbende", "Brut tiefer", "Abstand", "zur Leiche"};
    auto line = [&](double t) {
        std::map<int, int> kinds;
        for (int i = 0; i < w.Ants.Orders.Length(); i++) if (w.Ants.Orders[i].kind) kinds[w.Ants.Orders[i].kind]++;
        double v = 0; int n = 0;
        for (int i = 1; i < w.Bio.Length(); i++) if (w.Bio[i].excite > 0.3f && w.Ants.Ants[i].state != AntState::Unborn) { v += w.Motion.Speed[i] * w.Ants.Ants[i].pace * w.Ants.p.antSpeed * 10.0; n++; }
        // Reichweite: weiteste Zelle, in der eine Ameise noch reagieren würde
        std::printf("  %5.0f s: erregt %3d, geben Duft %3d, Tempo %4.1f mm/s, Fremde %d |", t, w.Alarm.Stats[AlarmStat::Excited], w.Alarm.Stats[AlarmStat::Emitting], n ? v / n : 0.0, w.Alarm.Stats[AlarmStat::Intruders]);
        for (auto& kv : kinds) std::printf(" %s %d", names[kv.first], kv.second);
        std::printf("\n");
        std::fflush(stdout);
    };
    std::printf("Seed %u, nach %.2f h: %d Arbeiterinnen, Brut %d\n", l.seed, l.hours, w.Ants.ActiveAnts(), w.Ants.Stats[AntStat::Eggs] + w.Ants.Stats[AntStat::Larvae] + w.Ants.Stats[AntStat::Pupae]);

    // Reichweite des Dufts: weiteste Zelle, in der eine Ameise noch merklich erregt würde
    for (int emitters : {1, 5, 20})
    {
        int3 at = w.Ants.NestEntrance + int3(20, 0, 15);
        while (at.y < w.Soil.Grid.size.y - 1 && !w.Soil.IsAir(at)) at.y++;
        while (at.y > 1 && w.Soil.IsAir(at + int3(0, -1, 0))) at.y--;
        std::printf("Duft von %d Ameisen, 30 s lang: Reichweite", emitters);
        for (int k = 0; k < w.Alarm.Scent.Length(); k++) w.Alarm.Scent[k] = 0.0f;
        int sec = 0;
        for (int upto : {5, 30, 60, 120, 180, 300, 480})
        {
            for (; sec < upto; sec++) { if (sec < 30) w.Alarm.Emit(w.Alarm.Scent, w, at, (float)emitters); for (int i = 0; i < w.Bio.Length(); i++) w.Bio[i].excite = 0.0f; l.Run(1.0); }
            float far = 0.0f;
            const CrowdGrid& cg = w.Ants.CrowdGrid;
            for (int z = 0; z < cg.size.z; z++) for (int y = 0; y < cg.size.y; y++) for (int x = 0; x < cg.size.x; x++)
            {
                float c = w.Alarm.Scent[x + cg.size.x * (y + cg.size.y * z)];
                if (c / (c + l.ants.alarm.scentHalf) >= l.ants.alarm.exciteAct) far = math::max(far, math::length(float3(int3(x, y, z) * 4 + 2) - float3(at)) / 10.0f);
            }
            std::printf("  %d s %.1f cm", upto, far);
        }
        std::printf("\n");
    }
    for (int k = 0; k < w.Alarm.Scent.Length(); k++) w.Alarm.Scent[k] = 0.0f;

    std::printf("Versuch 1: Störung von außen (Stärke 1)\n");
    w.Alarm.Disturb(w, 1.0f);
    double t = 0;
    for (double step : {5.0, 10.0, 15.0, 30.0, 60.0, 60.0, 120.0, 120.0, 180.0, 300.0, 600.0}) { l.Run(step); t += step; line(t); }
    int in0 = 0, all = 0;
    for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
        if (w.Ants.BroodItems[b].stage != Brood::None) { all++; if (ChamberUtil::Inside(w.Ants.BroodItems[b].cell, w.Ants.Chambers[0], w.Ants.ChamberShape[0])) in0++; }
    std::printf("  in die Tiefe getragen: %d Stück, danach wieder in der Brutkammer: %d von %d\n", w.Alarm.Stats[AlarmStat::BroodEvacuated], in0, all);

    std::printf("Versuch 2: drei Fremde am Eingang\n");
    w.Alarm.AddIntruders(w, 3, w.Ants.NestEntrance + int3(6, 0, 2));
    t = 0;
    for (double step : {10.0, 20.0, 30.0, 60.0, 60.0, 120.0, 300.0, 600.0, 600.0}) { l.Run(step); t += step; line(t); }
    auto s = [&](int i) { return w.Alarm.Stats[i]; };
    std::printf("  betastet %d, erkannt %d, Angriffe %d, Rückzüge %d, Fremde tot %d, eigene tot %d\n", s(AlarmStat::Inspected), s(AlarmStat::Recognized), s(AlarmStat::Attacks), s(AlarmStat::Retreats), s(AlarmStat::IntrudersKilled), s(AlarmStat::WorkersKilled));
    w.Alarm.RemoveIntruders();
    return 0;
}

/// Krankheit mit künstlich hoher Last: 1. Sterberisiko, 2. kranke Brut, 3. Abschottung (Kontakte Sammlerin – Amme).
int SporeMain(int argc, char** argv)
{
    Lab l;
    l.hours = 0.25;
    if (!l.Parse(argc, argv)) return 2;
    SimWorld& w = l.w;
    w.Init(&l.soil, &l.ants, l.seed, &l.motion);
    l.Run(l.hours * 3600.0);
    int n = w.Ants.Ants.Length();
    auto alive = [&](int i) { return w.Ants.Ants[i].state != AntState::Unborn; };

    // 1. Jede zweite Ameise wird dauernd auf Last 1 gehalten, die andere Hälfte auf 0. Soll: (1 + 10 × Last) = 11-mal so viele Tote. (--small lässt ihn weg)
    if (!l.small)
    {
        std::vector<byte> live((size_t)n, 0);
        for (int i = 1; i < n; i++) live[i] = alive(i) ? 1 : 0;
        double dayAnts[2] = {0, 0}, d0 = w.Clock.day; int dead[2] = {0, 0};
        double old = w.Clock.day;
        while (w.Clock.day < d0 + 9.0 && w.Clock.day - d0 >= 0.0)
        {
            for (int i = 1; i < n; i++) if (alive(i)) w.Bio[i].spores = i % 2 ? 1.0f : 0.0f;
            l.Run(1.0);
            double dt = w.Clock.day - old; old = w.Clock.day;
            for (int i = 1; i < n; i++)
            {
                if (!live[i]) continue;
                if (!alive(i)) { dead[i % 2]++; live[i] = 0; } else dayAnts[i % 2] += dt;
            }
        }
        double r1 = dead[1] / std::max(1e-9, dayAnts[1]), r0 = dead[0] / std::max(1e-9, dayAnts[0]);
        std::printf("Sterben, 9 Tage: mit Last 1 %d Tote (%.4f je Tier und Tag), ohne %d (%.4f); Verhältnis %.1f (Soll 11)\n", dead[1], r1, dead[0], r0, r0 > 0 ? r1 / r0 : 0.0);
        std::printf("  davon an Sporen laut Zähler %d\n", w.Hygiene.Stats[HygieneStat::SporeDeaths]);
    }
    for (int i = 0; i < n; i++) w.Bio[i].spores = 0.0f;

    // 2. Brut: 10 Stücke mit Last 0,9 (unheilbar), 10 mit 0,3
    {
        std::vector<int> hi, mid;
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
        {
            if (w.Ants.BroodItems[b].stage == Brood::None) continue;
            if (hi.size() < 10) { hi.push_back(b); w.Hygiene.BroodSpores[b] = 0.9f; }
            else if (mid.size() < 10) { mid.push_back(b); w.Hygiene.BroodSpores[b] = 0.3f; }
        }
        int k0 = w.Hygiene.Stats[HygieneStat::BroodKilled], c0 = w.Hygiene.Stats[HygieneStat::BroodCleaned], o0 = w.Hygiene.Stats[HygieneStat::WasteOut];
        double d0 = w.Clock.day;
        std::printf("Brut: %d Stück mit Last 0,9, %d mit 0,3\n", (int)hi.size(), (int)mid.size());
        double t = 0;
        for (double step : {60.0, 240.0, 600.0})
        {
            l.Run(step); t += step;
            double m = 0; int c = 0;
            for (int b : mid) if (w.Ants.BroodItems[b].stage != Brood::None) { m += w.Hygiene.BroodSpores[b]; c++; }
            std::printf("  nach %.0f s (%.2f Tage): vernichtet %d, geputzt %d-mal, mittlere Last der leichten Fälle %.3f, Abfall hinausgetragen %d\n", t, w.Clock.day - d0,
                w.Hygiene.Stats[HygieneStat::BroodKilled] - k0, w.Hygiene.Stats[HygieneStat::BroodCleaned] - c0, c ? m / c : 0.0, w.Hygiene.Stats[HygieneStat::WasteOut] - o0);
        }
    }

    // 3. Abschottung: je 15 Minuten ohne, mit und wieder ohne belastete Sammlerinnen (jede zweite wird auf 0,8 gehalten)
    for (int round = 0; round < 3; round++)
    {
        int phase = round == 1; // ohne, mit, ohne
        for (int i = 0; i < n; i++) w.Bio[i].spores = 0.0f;
        int c0 = w.Hygiene.Stats[HygieneStat::Contacts], m0 = w.Hygiene.Stats[HygieneStat::MixedContacts], f0 = w.Hygiene.Stats[HygieneStat::ForagerContacts], k0 = w.Hygiene.Stats[HygieneStat::KeptOut];
        double inRoom = 0, all = 0; double young = 0; int ny = 0; double age = 0;
        for (int s = 0; s < 900; s++)
        {
            for (int i = 1; i < n; i++)
            {
                if (!alive(i)) continue;
                if (phase == 1 && w.Ants.Ants[i].foodKnown != 0 && i % 2 == 0) w.Bio[i].spores = 0.8f;
                if (w.Ants.Ants[i].foodKnown != 0)
                {
                    all++; age += w.Bio[i].ageDays;
                    if (w.Ants.DistBrood[w.Soil.Grid.Index(w.Ants.Ants[i].cell)] == 0) inRoom++;
                }
                else if (s == 899 && w.Ants.DistBrood[w.Soil.Grid.Index(w.Ants.Ants[i].cell)] == 0) { young += w.Bio[i].spores; ny++; }
            }
            l.Run(1.0);
        }
        int c = w.Hygiene.Stats[HygieneStat::Contacts] - c0, m = w.Hygiene.Stats[HygieneStat::MixedContacts] - m0, f = w.Hygiene.Stats[HygieneStat::ForagerContacts] - f0;
        std::printf("Abschottung, %s: Sammlerinnen im Mittel %.0f (Alter %.0f Tage), davon in der Brutkammer %.1f %%; Begegnungen %d, davon Sammlerin–Innendienst %d, Sammlerin–Sammlerin %d (unter sich %.0f %%); weggeschickt %d; Last der Ammen %.3f, Königin %.3f\n",
            phase ? "mit Sporen" : "ohne Sporen", all / 900.0, all ? age / all : 0.0, all ? 100.0 * inRoom / all : 0.0, c, m, f, m + f ? 100.0 * f / (m + f) : 0.0,
            w.Hygiene.Stats[HygieneStat::KeptOut] - k0, ny ? young / ny : 0.0, w.Bio[0].spores);
        std::fflush(stdout);
    }
    return 0;
}

/// (--small: ohne Klopfen, zum Vergleich) Kleine Kolonie unter Dauerstörung: räumt das Nest und kommt zurück. Danach: Licht im Dunkeln.
int DisturbMain(int argc, char** argv)
{
    Lab l;
    l.hours = 0.1;
    if (!l.Parse(argc, argv)) return 2;
    SimWorld& w = l.w;
    w.Init(&l.soil, &l.ants, l.seed, &l.motion);
    l.Run(l.hours * 3600.0);
    auto line = [&](const char* what, double t) {
        int out = 0, live = 0, bOut = 0, bAll = 0, car = 0;
        auto surf = [&](int3 c) { return AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, c); };
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state != AntState::Unborn) { live++; if (surf(w.Ants.Ants[i].cell)) out++; }
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++) if (w.Ants.BroodItems[b].stage != Brood::None) { bAll++; if (w.Ants.BroodItems[b].carrier) car++; else if (surf(w.Ants.BroodItems[b].cell)) bOut++; }
        std::printf("  %-14s %5.0f s: Arbeiterinnen draußen %d von %d, Brut draußen %d von %d (getragen %d), Königin %s, erregt %d, Stress %.2f\n", what, t, out, live, bOut, bAll, car,
            surf(w.Ants.Ants[0].cell) ? "draußen" : "im Nest", w.Alarm.Stats[AlarmStat::Excited], w.Habitat.Stress);
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state != AntState::Unborn && w.Bio[i].water < 0.25f) { int3 c = w.Ants.Ants[i].cell; std::printf("      durstig %d: Wasser %.2f Zustand %d Auftrag %d/%.0f s Zelle %d,%d,%d Suche %d/%d\n", i, w.Bio[i].water, (int)w.Ants.Ants[i].state, (int)w.Ants.Orders[i].kind, w.Ants.Orders[i].time, c.x, c.y, c.z, (int)w.Foraging.Minds[i].want, (int)w.Foraging.Minds[i].knowsWater); }
        std::fflush(stdout);
    };
    line("vorher", 0);
    double t = 0;
    for (int k = 0; k < 7; k++) { if (!l.small) w.Habitat.Keeper(KeeperAction::Disturb, 1.0f); l.Run(40.0); t += 40; }
    int safeSeen = w.Alarm.Stats[AlarmStat::SafeChamber];
    line("7-mal geklopft", t);
    for (double step : {120.0, 300.0, 300.0, 300.0, 300.0, 600.0, 900.0}) { l.Run(step); t += step; line("", t); }
    std::printf("  Tiefe Kammer %d, Kammern %d. Nest geräumt %d-mal, Brut hinaus %d, wieder heim %d\n", safeSeen, w.Ants.Stats[AntStat::Chambers], w.Alarm.Stats[AlarmStat::NestsLeft], w.Alarm.Stats[AlarmStat::BroodEvacuated], w.Alarm.Stats[AlarmStat::BroodReturned]);
    std::printf("  Tote: Alter %d, Klima %d, Hunger %d, Durst %d\n", w.Year.DeadAge, w.Year.DeadClimate, w.Year.DeadHunger, w.Year.DeadThirst);
    w.Habitat.Keeper(KeeperAction::Light, (float)HabitatLight::Off); l.Run(60.0);
    line("dunkel", 60);
    w.Habitat.Keeper(KeeperAction::Light, (float)HabitatLight::On); l.Run(5.0);
    line("Licht an", 5);
    return 0;
}

/// antsim pflege [--teil 1..4]: Putzdauer, Tote in Etappen, Sterbende, verpilzte Kolonie und Körperzittern (150 Arbeiterinnen, ohne Wachstum).
int CareMain(int argc, char** argv)
{
    int part = 0; // 0 = alle; einzeln lassen sie sich nebeneinander rechnen
    std::vector<char*> rest;
    for (int i = 0; i < argc; i++)
    {
        if (std::string(argv[i]) == "--teil" && i + 1 < argc) part = std::atoi(argv[++i]);
        else rest.push_back(argv[i]);
    }
    argc = (int)rest.size(); argv = rest.data();
    auto want = [&](int p) { return part == 0 || part == p; };
    std::setvbuf(stdout, nullptr, _IOLBF, 1 << 12);
    auto open = [&](Lab& l) {
        std::string err;
        ApplySetting(l.soil, l.ants, l.motion, "colonyGrows", "false", err);
        ApplySetting(l.soil, l.ants, l.motion, "antCount", "150", err);
        ApplySetting(l.soil, l.ants, l.motion, "startWorkers", "150", err);
        if (!l.Parse(argc, argv)) return false;
        l.w.Init(&l.soil, &l.ants, l.seed, &l.motion);
        l.Run(1080.0);
        return true;
    };
    auto top = [](const SimWorld& w, int3 c) { return AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, c); };
    auto alive = [](const SimWorld& w) { int n = 0; for (int i = 1; i < w.Ants.Ants.Length(); i++) n += w.Ants.Ants[i].state != AntState::Unborn; return n; };
    if (want(1))
    {
        Lab l;
        if (!open(l)) return 2;
        SimWorld& w = l.w;
        // 1. Gegenseitiges Putzen, 1 Stunde
        int g0 = w.Hygiene.Stats[HygieneStat::SocialGrooms], l0 = w.Hygiene.Stats[HygieneStat::LongGrooms];
        long long t0 = w.Motion.Food.Stats[FoodStat::GroomTicks];
        l.Run(3600.0);
        int g = w.Hygiene.Stats[HygieneStat::SocialGrooms] - g0, lg = w.Hygiene.Stats[HygieneStat::LongGrooms] - l0;
        double sec = (w.Motion.Food.Stats[FoodStat::GroomTicks] - t0) * SimWorld::TickSeconds;
        std::printf("Putzen: %d Vorgänge in 1 h, im Mittel %.0f s, %.1f %% über 2 min (Soll 10 %%), Zeitanteil der Putzenden %.2f %%\n", g, g ? sec / g : 0.0, g ? 100.0 * lg / g : 0.0, 100.0 * sec / 3600.0 / std::max(1, alive(w)));
    }
    if (want(2))
    {
        Lab l;
        if (!open(l)) return 2;
        SimWorld& w = l.w;
        // 2. Tote: je 10 gewöhnliche (2 Tage alt) und 10 verpilzte in den Kammern
        struct Dead { int k; bool ill; double out; int moves; };
        std::vector<Dead> dead;
        for (int i = 1; i < w.Ants.Ants.Length() && dead.size() < 20; i++)
        {
            if (w.Ants.Ants[i].state != AntState::Rest || top(w, w.Ants.Ants[i].cell)) continue;
            for (int k = 0; k < w.Ants.Corpses.Length(); k++)
            {
                if (w.Ants.Corpses[k].state != Corpse::None) continue;
                Corpse c{};
                bool ill = dead.size() % 2 == 1;
                c.cell = w.Ants.Ants[i].cell; c.state = Corpse::Lying; c.size = 1.0f; c.age = 2.0f * 864.0f; c.spores = ill ? 1.0f : 0.0f;
                w.Ants.Corpses[k] = c;
                dead.push_back({k, ill, -1.0, 0});
                break;
            }
        }
        std::vector<int> carried((size_t)w.Ants.Ants.Length(), 0);
        std::vector<int> was(dead.size(), 0);
        for (double t = 0; t < 7200.0; t += 1.0)
        {
            l.Run(1.0);
            for (size_t d = 0; d < dead.size(); d++)
            {
                if (dead[d].out >= 0.0) continue;
                const Corpse& c = w.Ants.Corpses[dead[d].k];
                if (c.carrier > 0 && c.moves != was[d]) { carried[(size_t)c.carrier]++; was[d] = c.moves; }
                if (c.state == Corpse::Midden) { dead[d].out = t; dead[d].moves = c.moves; }
            }
        }
        double tm[2] = {0, 0}, mv[2] = {0, 0}; int n[2] = {0, 0};
        for (const Dead& d : dead) if (d.out >= 0.0) { n[d.ill]++; tm[d.ill] += d.out; mv[d.ill] += d.moves; }
        int who = 0; for (int c : carried) who += c > 0;
        for (int k = 0; k < 2; k++)
            std::printf("Tote %s: %d von 10 auf dem Haufen, im Mittel nach %.1f min, %.1f Etappen\n", k ? "verpilzt" : "normal", n[k], n[k] ? tm[k] / n[k] / 60.0 : 0.0, n[k] ? mv[k] / n[k] : 0.0);
        std::printf("  Trägerinnen: %d von %d (%.0f %%), Soll M. rubra: 4,6 Etappen, 50 gegen 16 min, 10 %% der Tiere\n", who, alive(w), 100.0 * who / std::max(1, alive(w)));
    }
    if (want(3))
    {
        Lab l;
        if (!open(l)) return 2;
        SimWorld& w = l.w;
        // 3. Sterbende: 40 Tiere im Nest. Wer nicht losgeht (dyingStay, kein Weg), stirbt an Ort und Stelle und zählt als drinnen
        int f0 = w.Hygiene.Stats[HygieneStat::Faded], o0 = w.Hygiene.Stats[HygieneStat::FadedOutside], sent = 0, stay = 0;
        for (int i = 1; i < w.Ants.Ants.Length() && sent + stay < 40; i++)
        {
            if (w.Ants.Ants[i].state != AntState::Rest || top(w, w.Ants.Ants[i].cell)) continue;
            if (w.Year.Fade(w, i, (sent + stay) % 2 ? 6 : 1)) sent++;
            else stay++;
        }
        l.Run(6.0 * 864.0);
        int f = w.Hygiene.Stats[HygieneStat::Faded] - f0, o = w.Hygiene.Stats[HygieneStat::FadedOutside] - o0;
        std::printf("Sterbende: %d losgeschickt, %d blieben; %d der Losgeschickten gestorben, davon %d draußen. Von allen draußen %.0f %% (Soll 70–92 %%)\n",
                    sent, stay, f, o, f + stay ? 100.0 * o / (f + stay) : 0.0);
    }
    // 4. Jede zehnte Arbeiterin (Sammlerinnen zuerst) trägt Sporen, gegen die gleiche Kolonie ohne
    for (int ill = 0; ill < 2 && want(4); ill++)
    {
        Lab l;
        if (!open(l)) return 2;
        SimWorld& w = l.w;
        std::vector<int> old;
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state != AntState::Unborn) old.push_back(i);
        std::sort(old.begin(), old.end(), [&](int a, int b) { return w.Bio[a].ageDays > w.Bio[b].ageDays; });
        size_t tenth = old.size() / 10, third = old.size() * 3 / 10;
        if (ill) for (size_t k = 0; k < tenth; k++) w.Hygiene.Contaminate(w, old[k], 0.8f);
        int s0 = w.Alarm.Stats[AlarmStat::Shakes], p0 = w.Alarm.Stats[AlarmStat::ShakesPassed], b0 = w.Hygiene.Stats[HygieneStat::BroodDeepened];
        double outT = 0, outU = 0, way = 0, low = 0, sick = 0; long nT = 0, nU = 0, nb = 0; int m = 0;
        for (double t = 0; t < 2.0 * 864.0; t += 2.0)
        {
            l.Run(2.0);
            m++; sick += w.Hygiene.Stats[HygieneStat::SickPermille] / 1000.0;
            for (size_t k = 0; k < third; k++)
            {
                const Ant& a = w.Ants.Ants[old[k]];
                if (a.state == AntState::Unborn) continue;
                (k < tenth ? nT : nU)++; if (top(w, a.cell)) (k < tenth ? outT : outU) += 1.0;
            }
            for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
            {
                const Brood& q = w.Ants.BroodItems[b];
                if (q.stage == Brood::None || top(w, q.cell)) continue;
                int d = w.Ants.DistOut[w.Soil.Grid.Index(q.cell)];
                if (d == AntSystem::Far) continue;
                way += d; low += w.Soil.InitialHeight[w.Soil.Grid.Column(q.cell)] - q.cell.y; nb++;
            }
        }
        std::printf("%s: Zeit draußen belastete %.1f %%, übrige Sammlerinnen %.1f %%; Brut %.1f Zellen tief, Weg zum Ausgang %.1f; umgelegt %d; Krankheit gerochen %.2f; Zittern %d, davon übernommen %d\n",
            ill ? "Verpilzt " : "Kontrolle", 100.0 * outT / std::max(1L, nT), 100.0 * outU / std::max(1L, nU), nb ? low / nb : 0.0, nb ? way / nb : 0.0,
            w.Hygiene.Stats[HygieneStat::BroodDeepened] - b0, sick / std::max(1, m), w.Alarm.Stats[AlarmStat::Shakes] - s0, w.Alarm.Stats[AlarmStat::ShakesPassed] - p0);
    }
    return 0;
}
