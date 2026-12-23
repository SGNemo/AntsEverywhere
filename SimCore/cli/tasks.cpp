// antsim aufgaben [--seed N] [--hours H] [--set ...]
// Aufgabenwahl nachmessen: Zeitanteil je Aufgabe (alle Tiere und je Rolle), Hunger der Larven neben der Aufgabe
// "Larven füttern", Abnehmerinnen am Eingang, Brut in Wärme und Feuchte, Verhalten bei Kälte.
// Kälteprobe: --set startWorkers=80 --set roomTemp=6 --set heatTemp=6 (Boden überall 6 °C).
#include <algorithm>
#include <cstdio>
#include <vector>
#include "antsim/SimWorld.h"
#include "antsim/Nutrition.h"

using namespace AntSim;

int TasksCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours)
{
    static const char* Names[] = {"ruhen", "koenigin", "brut", "larven_fuettern", "brut_umtragen", "schlupfhilfe", "futter_abnehmen", "putzen",
                                  "graben", "aushub_tote", "bauen", "wache", "kundschaften", "sammeln", "laeuse", "wasser"};
    static const char* Roles[] = {"Ammen", "Innendienst", "Sammlerinnen"};
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    double all[17] = {}, role[3][17] = {}, n = 0, roleN[3] = {}, chosen[3] = {}, queenAsleep = 0, queenN = 0;
    double larvaSum = 0, larvaN = 0, larvaHungry = 0, outside = 0, coldBusy = 0, coldN = 0, coldOut = 0, broodT[4] = {}, broodN[4] = {}, hungryDig = 0, hotN = 0, veryHot = 0, hotArea = 0, areaN = 0, warmest = 0;
    double still = 0, naps = 0;
    std::vector<byte> napping;
    long long ticks = (long long)(hours * 3600.0 / w.TickSeconds), step = 20;
    w.Step(1); // legt die Felder der Bewegungsschicht an
    int feeds0 = w.Motion.Food.Stats[FoodStat::LarvaFeeds];
    for (long long t = 0; t < ticks; t += step)
    {
        w.Step((int)step);
        const AntParams& p = w.Ants.p;
        const GridInfo& g = w.Soil.Grid;
        queenN++; queenAsleep += w.Ants.TaskState[0].asleep;
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn || !g.InBounds(a.cell)) continue;
            const AntTask& tk = w.Ants.TaskState[i];
            int r = a.age < p.nurseAge ? 0 : a.age < p.foragerAge ? 1 : 2;
            n++; roleN[r]++;
            byte doing = TaskRules::Doing(a, tk, i < w.Ants.Orders.Length() ? &w.Ants.Orders[i] : nullptr, i < w.Foraging.Minds.Length() ? &w.Foraging.Minds[i] : nullptr, w.Foraging.Sources, w.Motion.Food.Food[i].role);
            all[doing]++; role[r][doing]++; chosen[r] += tk.task == Task::Dig;
            if (tk.asleep == 1) { all[16]++; role[r][16]++; }
            still += tk.asleep == 2;
            if ((int)napping.size() <= i) napping.resize(i + 1, 0);
            naps += tk.asleep == 1 && napping[i] != 1;
            napping[i] = tk.asleep;
            bool out = AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell);
            outside += out;
            hotN += w.Habitat.TemperatureAt(w, a.cell) > 35.0f; veryHot += w.Habitat.TemperatureAt(w, a.cell) > 38.0f;
            if (tk.task == Task::Dig && NutritionJob::Hunger(w.Motion.Food.Food[i]) > ants.tasks.hungerStop) hungryDig++;
            if (w.Habitat.TemperatureAt(w, a.cell) < ants.tasks.coldCluster)
            {
                coldN++;
                coldOut += out;
                if (tk.task != Task::Rest) coldBusy++;
            }
        }
        if (t % (step * 30) != 0) continue;
        for (int x = 5; x < g.size.x; x += 10)
        for (int z = 5; z < g.size.z; z += 10)
        {
            const float here = w.Habitat.TemperatureAt(w, int3(x, w.Soil.HeightMap[g.Column(int3(x, 0, z))] + 1, z));
            areaN++; hotArea += here > 35.0f; warmest = std::max(warmest, (double)here);
        }
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
        {
            const Brood& br = w.Ants.BroodItems[b];
            if (br.stage == Brood::None || !g.InBounds(br.cell)) continue;
            broodN[br.stage & 3]++; broodT[br.stage & 3] += w.Habitat.TemperatureAt(w, br.cell);
            if (br.stage != Brood::Larva) continue;
            float f = w.Motion.Food.LarvaFood[b];
            larvaN++; larvaSum += f; larvaHungry += f < 0.6f;
        }
    }
    auto pc = [](double a, double b) { return b > 0 ? 100.0 * a / b : 0.0; };
    std::printf("Seed %u, %.2f h = %.1f Kolonietage, %d Arbeiterinnen am Ende, Nest %.0f mm3\n", seed, hours, w.Clock.day, w.Ants.ActiveAnts() - 1, (double)w.Ants.Stats[AntStat::NestVolume]);
    std::printf("%-16s %8s %8s %11s %12s\n", "Anteil %", "alle", Roles[0], Roles[1], Roles[2]);
    for (int t = 0; t < 17; t++)
        std::printf("%-16s %8.2f %8.2f %11.2f %12.2f\n", t < 16 ? Names[t] : "(schlafen)", pc(all[t], n), pc(role[0][t], roleN[0]), pc(role[1][t], roleN[1]), pc(role[2][t], roleN[2]));
    std::printf("Larven: satt im Mittel %.2f, hungrig (<0,6) %.1f %%, Fuetterungen %d\n", larvaN > 0 ? larvaSum / larvaN : 0.0, pc(larvaHungry, larvaN), w.Motion.Food.Stats[FoodStat::LarvaFeeds] - feeds0);
    std::printf("Brut: Temperatur Eier %.1f, Larven %.1f, Puppen %.1f C\n", broodN[1] ? broodT[1] / broodN[1] : 0, broodN[2] ? broodT[2] / broodN[2] : 0, broodN[3] ? broodT[3] / broodN[3] : 0);
    std::printf("Graben samt Aushub tragen (gewaehlte Aufgabe): Ammen %.1f %%, Sammlerinnen %.1f %%\n", pc(chosen[0], roleN[0]), pc(chosen[2], roleN[2]));
    std::printf("Koenigin: %d Fuetterungen, Lauswache %d Schichten\n", w.Motion.Food.Stats[FoodStat::QueenFeeds], w.Habitat.Stats[HabitatStat::GuardShifts]);
    std::printf("Arbeiterinnen: Nickerchen %.0f je Tag zu %.0f s, zusammen %.1f h; still dazwischen %.1f %%\n",
                n > 0 ? naps / n * 86400.0 / (step * w.TickSeconds) : 0.0, naps > 0 ? all[16] * step * w.TickSeconds / naps : 0.0, 24.0 * all[16] / n, pc(still, n));
    std::printf("Koenigin schlaeft %.1f %%; Brut umgetragen %d; Larven warm %d; Brutkammer trocken %.2f, Wasserladungen %d; Luftfeuchte Koenigin %.2f\n", pc(queenAsleep, queenN),
                w.Ants.Stats[AntStat::BroodMoved], w.Ants.Stats[AntStat::LarvaWarm], w.Foraging.BroodDry, w.Foraging.Stats[ForageStat::WaterLoads], w.Habitat.HumidityAt(w, w.Ants.Ants[0].cell, false));
    std::printf("draussen %.2f %%, grabend trotz Hunger %.2f %%\n", pc(outside, n), pc(hungryDig, n));
    std::printf("Kaelte (Boden am Ort < %.0f C): %.1f %% der Tierzeit, davon mit Aufgabe %.1f %%, draussen %.1f %%\n", ants.tasks.coldCluster, pc(coldN, n), pc(coldBusy, coldN), pc(coldOut, coldN));
    std::printf("Hitze (> 35 C): %.1f %% der Bodenflaeche (waermste Stelle %.1f C), dort %.2f %% der Tierzeit draussen (> 38 C: %.2f %%), Tote durch Klima %d\n", pc(hotArea, areaN), warmest, pc(hotN, outside), pc(veryHot, outside), w.Year.DeadClimate);
    return 0;
}
