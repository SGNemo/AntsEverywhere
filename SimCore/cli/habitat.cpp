// antsim habitat: prüft die feste Umgebung (Lage, Klima, Läuse, Vorräte, Halter-Eingriffe) ohne Ameisen-Simulation.
#include "antsim/SimWorld.h"
#include <cmath>
#include <cstdio>

using namespace AntSim;

namespace
{
    int fails = 0;
    void Check(bool ok, const char* what, double got)
    {
        std::printf("  %s %s: %.3f\n", ok ? "ok    " : "FEHLER", what, got);
        if (!ok) fails++;
    }
    /// Umgebung allein weiterlaufen lassen (Z = Zeitraffer).
    void Run(SimWorld& w, double seconds, float z, bool visit = false)
    {
        ColonySettings c; c.timeLapse = z;
        long long n = (long long)(seconds / SimWorld::TickSeconds);
        for (long long i = 0; i < n; i++)
        {
            w.Tick++;
            w.Clock.Advance(c, SimWorld::TickSeconds);
            w.Habitat.ScheduleTick(w, SimWorld::TickSeconds);
            if (visit && w.Tick % 1200 == 0) w.Habitat.TapAphid(0, 0.0f);
        }
    }
}

int HabitatCheck(SoilSettings& soil, AntSettings& ants, MotionSettings& motion, uint seed)
{
    ants.habitat.beetlePerDay = 0.0f; // hier zählt nur das Wachstum der Läuse, den Käfer prüft antsim kaefer
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    Habitat& h = w.Habitat;
    if (!h.On) { std::printf("habitatOn ist aus\n"); return 1; }
    GridInfo g = w.Soil.Grid;
    int badFill = 0;
    for (int i = 0; i < g.CellCount(); i++) badFill += (w.Soil.Cells[i] == CellType::Air) != (w.Soil.Fill[i] == 0);
    Check(badFill == 0, "Füllstand passt zu den Zellen, Fehler", badFill);
    static const char* names[] = { "", "Zuckerwasser", "Eiweiß", "Wasser", "Läusepflanze", "Lampe", "feuchte Seite", "Abfallecke" };
    std::printf("Terrarium %d x %d x %d Zellen, Nest x=%d z=%d Tiefe %d\n", g.size.x, g.size.y, g.size.z, h.Nest.x, h.Nest.z, h.Nest.y);
    for (int k = 1; k <= 7; k++)
    {
        const HabitatItem& it = h.Item(k);
        std::printf("  %-14s pos (%.0f, %.0f, %.0f) halb (%.1f, %.1f, %.1f) Vorrat %.2f/%.2f molar %.2f Reichweite %.1f, %.0f mm vom Nest\n", names[k],
                    it.pos.x, it.pos.y, it.pos.z, it.half.x, it.half.y, it.half.z, it.amount, it.capacity, it.molar, it.reach,
                    math::length(float2(it.pos.x - h.Nest.x, it.pos.z - h.Nest.z)));
    }
    std::printf("Karte von oben (. Boden, o Rand/Teller/Stängel, ~ Flüssigkeit, N Nest, L Lampe, f feucht, m Abfall), vorne = unten\n");
    for (int z = g.size.z - 2; z >= 0; z -= 4)
    {
        for (int x = 0; x < g.size.x; x += 2)
        {
            char c = '.';
            for (int k = 5; k <= 7; k++) if (std::fabs(h.Item(k).pos.x - x) < 1.5f && std::fabs(h.Item(k).pos.z - z) < 2.5f) c = k == 5 ? 'L' : k == 6 ? 'f' : 'm';
            for (int dz = 0; dz < 4; dz++) for (int dx = 0; dx < 2; dx++)
            {
                int xx = math::min(x + dx, g.size.x - 1), zz = math::min(z + dz, g.size.z - 1), col = xx + g.size.x * zz;
                if (h.Liquid[col] != 0) c = '~';
                else if (c != '~' && w.Soil.Cells[g.Index(xx, math::max(0, w.Soil.InitialHeight[col] - 1), zz)] == CellType::Solid) c = 'o';
                if (xx == h.Nest.x && zz == h.Nest.z) c = 'N';
            }
            std::putchar(c);
        }
        std::putchar('\n');
    }

    std::printf("Tagesgang (Z = 100): Uhrzeit, Licht, Raum, Lampe %%, Oberfläche warm/Nest/feucht, Nest 35 und 70 mm tief, warm 35 mm tief | 50 mm tief bei x = 30, 60, 90, 120 mm\n");
    int top = (int)h.HeatGround;
    int3 lamp = int3(h.Item(HabitatItem::Lamp).pos), nest = int3(h.Nest.x, 0, 8), wet = int3(h.Item(HabitatItem::WetSide).pos);
    auto T = [&](int3 c, int depth) { return h.GroundTemperature(int3(c.x, top - depth, c.z)); };
    double sum = 0, lo = 99, hi = 0, warmHi = 0; int n = 0;
    for (int i = 0; i < 24; i++)
    {
        float a = T(nest, 35);
        sum += a; n++; lo = std::fmin(lo, a); hi = std::fmax(hi, a); warmHi = std::fmax(warmHi, T(lamp, 0));
        if (i % 3 == 0) std::printf("  %5.1f h  %.2f  %.1f  %3.0f  %.1f / %.1f / %.1f   %.1f  %.1f   %.1f | %.1f %.1f %.1f %.1f\n", h.DayClock, h.LampOn(), h.RoomTemperature(), 100 * h.LampPower, T(lamp, 0), T(nest, 0), T(wet, 0), a, T(nest, 70), T(lamp, 35),
                                    T(int3(30, 0, 20), 50), T(int3(60, 0, 20), 50), T(int3(90, 0, 20), 50), T(int3(120, 0, 20), 50));
        Run(w, 36, 100);
    }
    Check(sum / n >= 24.0 && sum / n <= 26.0 && hi <= 28.0, "Nest in 35 mm Tiefe, Tagesmittel 24 bis 26 °C", sum / n);
    Check(warmHi > 26.5 && warmHi < 29.0, "Wärmeseite am Tag um 28 °C", warmHi);
    Check(lo >= 20.0, "Nest nie unter 20 °C (Eiablage)", lo);

    std::printf("Läuse\n");
    int a0 = h.AphidCount();
    h.Keeper(KeeperAction::Endless, 0);
    for (int i = 20; i < h.Aphids.Length(); i++) if (h.Aphids[i].alive) h.EatAphid(i);
    int s0 = h.AphidCount();
    Run(w, 7 * 864, 100, true);
    Check(h.AphidCount() > 1.5 * s0 && h.AphidCount() <= 2 * s0 + 1, "20 Läuse nach 7 Tagen Pflege (Soll bis 40, Platz begrenzt)", h.AphidCount());
    int before = h.AphidCount();
    h.Care = 0;
    Run(w, 3 * 864, 100);
    Check(std::fabs(h.AphidCount() / (double)before - 0.73) < 0.06, "ohne Schutz nach 3 Tagen (Soll 0,73)", h.AphidCount() / (double)before);
    h.Keeper(KeeperAction::Aphids, 1);
    {
        // Ertrag: eine erwachsene Laus ständig melken, einen Kolonietag bei Z = 1 gerechnet auf 2 h
        int k = 0; h.Aphids[k].ageDays = 10; h.TapAphid(k, 9);
        double got = 0;
        for (int i = 0; i < 12; i++) { Run(w, 600, 1); got += h.TapAphid(k, 9); }
        float warm = math::saturate((h.RoomTemperature() - 8.0f) / 12.0f);
        Check(std::fabs(got * 12 / warm - 3.0) < 0.2, "Honigtau je Laus und Tag (Soll 3 µl)", got * 12 / warm);
    }

    std::printf("Vorräte gehen nie aus\n");
    h.Keeper(KeeperAction::Endless, 1); h.Keeper(KeeperAction::Sugar, 0); h.Keeper(KeeperAction::Insect, 0); h.Keeper(KeeperAction::Water, 0);
    float minS = 1e9f, minW = 1e9f, minP = 1e9f; double drunk = 0, prey = 0; int minA = 1000;
    for (int i = 0; i < 3600; i++) // 1 h: jede Sekunde 1 µl weg, alle 20 s eine Fliege, jede Sekunde eine Laus fressen
    {
        Run(w, 1, 100);
        drunk += h.Drink(HabitatItem::SugarWater, 1.0f); h.Drink(HabitatItem::Water, 2.0f);
        if (i % 20 == 0) for (int p = 0; p < h.PreyItems.Length(); p++) // die Tiere laufen frei herum: irgendeins nehmen
            if (h.PreyItems[p].mg > 0) { prey += h.TakePrey(p, 1.0f); break; }
        h.EatAphid(i % h.Aphids.Length());
        minS = math::min(minS, h.Item(1).amount); minW = math::min(minW, h.Item(3).amount); minP = math::min(minP, h.Item(2).amount);
        minA = math::min(minA, h.AphidCount());
    }
    Check(minS > 0, "Zuckerwasser, kleinster Stand µl", minS);
    Check(minW > 0, "Wasser, kleinster Stand µl", minW);
    Check(minP >= 0 && prey > 20, "Eiweiß abgeholt mg", prey);
    Check(minA >= ants.habitat.aphidMin, "Läuse, kleinster Bestand", minA);

    std::printf("Eingriffe des Halters\n");
    {
        // Hingelegte Beute bleibt liegen, bis sie schimmelt; eigene Reste räumt der Nachschub nach 2 Tagen weg
        h.Keeper(KeeperAction::Endless, 1); h.Keeper(KeeperAction::Insect, 2);
        int k = -1; for (int i = 0; i < h.PreyItems.Length(); i++) if (h.PreyItems[i].placed) k = i;
        Check(k >= 0, "Grille hingelegt, Platz", k);
        if (k >= 0)
        {
            h.PreyItems[k].state = PreyState::Dead; h.PreyItems[k].ageDays = 2.5f;
            Run(w, 60, 1);
            Check(h.PreyItems[k].placed && h.PreyItems[k].mg > 0 && h.PreyItems[k].kind == PreyKind::Cricket, "tote Grille nach 2,5 Tagen noch da, mg", h.PreyItems[k].mg);
            h.PreyItems[k].mg = 0.0f; h.PreyItems[k].placed = 0;
        }
    }
    h.Keeper(KeeperAction::Sugar, -1);
    Run(w, 60, 100);
    Check(h.Item(1).amount == 0, "Zucker weggenommen bleibt weg", h.Item(1).amount);
    h.Keeper(KeeperAction::Endless, 1);
    h.Keeper(KeeperAction::Disturb, 1); Check(h.Vibration == 1, "Klopfen", h.Vibration);
    Run(w, 60, 1); Check(h.Vibration < 0.02, "Klopfen klingt ab (60 s)", h.Vibration);
    {
        Random r(7u); int plain = 0, sugar = 0;
        for (int i = 0; i < 2000000; i++) { plain += h.WantsToEat(r, false); sugar += h.WantsToEat(r, true); }
        Check(plain > 0 && std::fabs(sugar / (double)plain / ants.habitat.aphidEatSugar - 1.0) < 0.3, "Läuse fressen je Betasten neben Zuckerwasser, Faktor", sugar / (double)plain);
    }
    h.Keeper(KeeperAction::Heat, 40); Run(w, 3 * 864, 100);
    double hot = 0; for (int i = 0; i < 24; i++) { Run(w, 36, 100); hot = std::fmax(hot, T(lamp, 0)); }
    Check(hot > 38, "Heizen auf 40 °C, Oberfläche höchstens", hot);
    h.Keeper(KeeperAction::Heat, ants.habitat.heatTemp);
    h.Keeper(KeeperAction::Winter, 90);
    if (ants.year.yearOn) // der Kalender des Jahreslaufs führt: Knopf stellt ihn auf Oktober, dann vorspulen
    {
        Run(w, 1, 100);
        Check(h.WinterLeft == 0, "Winter-Knopf an den Jahreslauf abgegeben, Resttage", h.WinterLeft);
        w.Year.FastForward(w, 40);
        Check(T(nest, 70) <= 9 && T(nest, 70) >= 5, "Winterruhe nach Kalender: 70 mm tief °C", T(nest, 70));
        w.Year.FastForward(w, 170);
        Check(!h.IsWinter() && T(nest, 35) > 20, "im Frühjahr wieder warm °C", T(nest, 35));
        h.Keeper(KeeperAction::Winter, 90); Run(w, 1, 100); w.Year.FastForward(w, 40);
        double cold = T(nest, 70);
        h.Keeper(KeeperAction::Winter, 0); Run(w, 1, 100); w.Year.FastForward(w, 14);
        Check(cold < 12 && !h.IsWinter() && T(nest, 35) > 20, "Halter beendet den Winter: nach 14 Tagen warm °C", T(nest, 35));
    }
    else
    {
        h.Skip(40);
        Check(T(nest, 70) <= 9 && T(nest, 70) >= 5, "Winterruhe: 70 mm tief °C", T(nest, 70));
        h.Skip(100);
        Check(!h.IsWinter() && T(nest, 35) > 20, "danach wieder warm °C", T(nest, 35));
    }

    Jobs::Profile = false;
    double t0 = Jobs::NowMs(); Run(w, 600, 100); double t1 = Jobs::NowMs();
    std::printf("Rechenzeit: %.2f ms je 600 s Verhalten (12000 Ticks)\n", t1 - t0);
    std::printf(fails ? "%d FEHLER\n" : "Alles in Ordnung\n", fails);
    return fails ? 1 : 0;
}
