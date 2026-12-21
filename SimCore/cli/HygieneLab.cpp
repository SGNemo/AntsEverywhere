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
    const char* names[] = {"-", "Toilette", "Abfall", "Meiden", "Alarm", "Flucht", "Betasten", "Drohen", "Kampf", "Wache", "Brut tragen", "Brut holen", "Königin"};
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
