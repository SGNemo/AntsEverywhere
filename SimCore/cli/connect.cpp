// antsim schlauch [--small] [--seed N] [--hours H] [--winter] [--set ...]
// --winter: danach Winterruhe im schnellen Kalender (1000x, ohne Vorspulen): alle ziehen heim zur Königin.
// Steckt nach 10 simulierten Minuten das zweite Terrarium an und prüft: erstes Terrarium unverändert, kein Tier verloren,
// Ameisen laufen hinüber und kommen heim, kein Sand im Schlauch.
#include <cstdio>
#include <vector>
#include "antsim/SimWorld.h"

using namespace AntSim;

int ConnectCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours, bool winter)
{
    int fails = 0;
    auto check = [&](const char* name, bool ok, double value) { std::printf("  %-58s %10.1f  %s\n", name, value, ok ? "ok" : "FEHLT"); fails += !ok; };
    ants.connect.connectAtStart = false;
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    w.Step(12000);

    const GridInfo old = w.Soil.Grid;
    std::vector<byte> cells = w.Soil.Cells.ToArray();
    std::vector<float> wet = w.Soil.Moisture.ToArray();
    std::vector<ushort> out = w.Ants.DistOut.ToArray();
    float3 at = old.Center(w.Ants.Ants[1].cell);
    double t0 = Jobs::NowMs();
    bool ok = w.AttachTerrarium();
    double ms = Jobs::NowMs() - t0;
    const GridInfo g = w.Soil.Grid;
    check("angesteckt (ms)", ok, ms);
    if (!ok) return 3;
    long long diff = 0;
    for (size_t i = 0; i < cells.size(); i++)
    {
        int3 oc = old.Coord((int)i);
        if (!old.InBounds(oc)) continue; // rundes Glas: dort beginnt der Schlauch
        int k = g.Index(oc);
        diff += w.Soil.Cells[k] != cells[i] || w.Soil.Moisture[k] != wet[i] || w.Ants.DistOut[k] != out[i];
    }
    check("geänderte Zellen im ersten Terrarium", diff == 0, (double)diff);
    check("Ameise 1 bleibt am selben Ort (cm Abstand)", math::length(g.Center(w.Ants.Ants[1].cell) - at) < 1e-4f, math::length(g.Center(w.Ants.Ants[1].cell) - at));
    std::printf("Raster %d x %d x %d, Schlauch x %d..%d, Mitte y %d z %d, Radius %d\n", g.size.x, g.size.y, g.size.z, g.gapLo, g.gapHi, g.tubeY, g.tubeZ, g.tubeR);

    int n = w.Ants.Ants.Length();
    std::vector<byte> been((size_t)n, 0), zone((size_t)n, 0);
    std::vector<double> since((size_t)n, 0);
    auto dug = [&]()
    {
        int v = 0;
        for (int z = 0; z < g.size.z; z++)
        for (int x = g.gapHi; x < g.size.x; x++)
            for (int y = 0; y < w.Soil.InitialHeight[x + g.size.x * z] - 2; y++) v += w.Soil.Cells[g.Index(x, y, z)] == CellType::Air;
        return v;
    };
    const int air0 = dug();
    // Sandbilanz in Viertel-Ladungen: Boden plus was getragen wird. Gezählte Grabungen und Ablagen dazu.
    auto sandAll = [&]()
    {
        long long v = 0;
        for (int i = 0; i < w.Soil.Cells.Length(); i++) if (w.Soil.Cells[i] == CellType::Soil || w.Soil.Cells[i] == CellType::Loose) v += w.Soil.Fill[i];
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state == AntState::Carry) v += w.Ants.CarryLoads[i];
        return v + (w.Habitat.On ? w.Habitat.Stats[HabitatStat::SandWiped] : 0); // aus den Schalen gewischte Körner fehlen mit Absicht
    };
    const long long sand0 = sandAll();
    const int dug0 = w.Ants.Stats[AntStat::Dug], put0 = w.Ants.Stats[AntStat::Dropped];
    int crossed = 0, home = 0, back = 0, bad = 0, most = 0;
    double first = -1, longest = 0;
    long long total = (long long)(hours * 3600.0 / SimWorld::TickSeconds);
    t0 = Jobs::NowMs();
    for (long long done = 0; done < total; done += 20)
    {
        w.Step(20);
        double now = (double)done * SimWorld::TickSeconds;
        for (int i = 1; i < n; i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn) { zone[i] = 0; been[i] = 0; continue; }
            if (!g.InBounds(a.cell) || w.Soil.Cells[g.Index(a.cell)] == CellType::Solid) bad++;
            byte z = (byte)g.Zone((float)a.cell.x);
            if (z == 2 && zone[i] != 2 && been[i] != 1) { crossed++; been[i] = 1; since[i] = now; if (first < 0) first = now; }
            if (z == 0 && been[i] == 1) { back++; been[i] = 2; longest = math::max((float)longest, (float)(now - since[i])); }
            if (been[i] == 2 && !AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell)) { home++; been[i] = 0; }
            if (z != 1) zone[i] = z;
        }
        most = math::max(most, w.AntsBeyond());
        if (done % 12000 == 0)
            std::printf("  %5.0f min: %d drüben oder im Schlauch, %d hinüber, %d zurück, %d daheim, %d Schalenbesuche drüben, %d eingeschlossen\n", now / 60.0, w.AntsBeyond(), crossed, back, home,
                        w.Habitat.On ? w.Habitat.Stats[HabitatStat::Sugar2Visits] : 0, w.Ants.Stats[AntStat::Trapped]);
    }
    double secs = (Jobs::NowMs() - t0) / 1000.0;
    int sand = 0;
    for (int z = 0; z < g.size.z; z++)
    for (int y = 0; y < g.size.y; y++)
    for (int x = g.gapLo; x < g.gapHi; x++)
        if (g.InTube(int3(x, y, z)) && w.Soil.Cells[g.Index(x, y, z)] != CellType::Air) sand++;
    int nest2 = 0, rooms2 = 0;
    for (int i = 1; i < n; i++)
    {
        const Ant& a = w.Ants.Ants[i];
        nest2 += a.state != AntState::Unborn && a.cell.x >= g.gapHi && !AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell);
    }
    for (int k = 0; k < w.Ants.Chambers.Length(); k++) rooms2 += w.Ants.Chambers[k].w > 0.0f && w.Ants.Chambers[k].x >= (float)g.gapHi;
    std::printf("  Zweignest: %d Ameisen, %d Kammern; eingeschlossen gesamt %d\n", nest2, rooms2, w.Ants.Stats[AntStat::Trapped]);
    int air2 = dug() - air0;
    for (int i = 1, shown = 0; i < n && shown < 12; i++)
    {
        if (been[i] == 0) continue;
        const Ant& a = w.Ants.Ants[i];
        std::printf("  noch unterwegs: Ameise %d Zustand %d bei (%d, %d, %d), Zone %d, Heimweg %d, unterwegs %.0f s\n", i, (int)a.state, a.cell.x, a.cell.y, a.cell.z,
                    g.Zone((float)a.cell.x), (int)a.foodTrip, a.carryTime);
        shown++;
    }
    check("erste Ameise drüben nach (min)", first >= 0, first / 60.0);
    check("Wege hinüber", crossed > 0, crossed);
    check("davon zurück im ersten Terrarium (%)", crossed > 0 && (back >= crossed / 4 || crossed < 4), crossed ? 100.0 * back / crossed : 0);
    check("wieder im Nest", home > 0, home);
    check("Ameisen in Glas oder außerhalb", bad == 0, bad);
    int carrying = 0;
    for (int i = 1; i < n; i++) carrying += w.Ants.Ants[i].state == AntState::Carry;
    std::printf("  Sand: gegraben %d, abgelegt %d (vorher %d, %d), %d tragen gerade\n", w.Ants.Stats[AntStat::Dug], w.Ants.Stats[AntStat::Dropped], dug0, put0, carrying);
    const long long more = sandAll() - sand0;
    check("Sand dazugekommen (Viertel-Ladungen)", more == 0, (double)more);
    check("Sandzellen im Schlauch", sand == 0, sand);
    std::printf("  höchstens zugleich drüben %d, längster Ausflug %.0f min, gegraben drüben %d mm³, Königin %s, %d Arbeiterinnen, %.1f s Rechenzeit\n",
                most, longest / 60.0, air2, w.Year.QueenAlive() ? "lebt" : "tot", w.Ants.Stats[AntStat::Hatched], secs);
    if (winter)
    {
        const int before = w.AntsBeyond();
        ants.year.skipWinter = false;
        ants.colony.timeLapse = 1000.0f;
        w.Year.StartWinter(w);
        int left = before, inside = 0;
        for (int m = 0; m < 180; m++)
        {
            w.Step((int)(60.0 / SimWorld::TickSeconds));
            left = w.AntsBeyond();
            if (m % 10 == 9)
                std::printf("  Winter %3d min: %.1f °C kühler, %.1f °C in 3 cm, %d drüben, davon im Zweignest %d\n", m + 1, -w.Year.TempOffset, w.Ants.TemperatureAt(30.0f), left, w.Ants.SecondAnts);
            if (w.Year.Hibernating && ++inside > 40) break;
        }
        check("Winter: noch im zweiten Terrarium", left <= before / 10 + 1, left);
    }
    std::printf(fails ? "%d Prüfungen nicht bestanden\n" : "alles in Ordnung\n", fails);
    return fails ? 3 : 0;
}
