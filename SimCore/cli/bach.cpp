// antsim bach [--seed N] [--hours H] [--set ...]
// Der Bach rechts (streamOn): Karte, Gefälle, Ufer, Trinken, Ameisen im Wasser, Nest trocken.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "antsim/SimWorld.h"

using namespace AntSim;

namespace
{
    int bad = 0;
    void Check(bool ok, const char* what, double got) { std::printf("  %s %s: %.2f\n", ok ? "ok    " : "FEHLER", what, got); bad += !ok; }
}

int StreamCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours)
{
    ants.habitat.streamOn = true;
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    Habitat& h = w.Habitat;
    if (!h.On || !h.HasStream()) { std::printf("kein Bach (habitatOn aus, rundes Glas oder anderes Maß)\n"); return 1; }
    const GridInfo g = h.Grid;
    const int sx = g.size.x;

    std::printf("Karte (~ Wasser, ^ Fels, Ziffer = Höhe über dem Tümpel in 2 mm, hinten oben, je 2 mm):\n");
    const float low = h.Stream.back().pos.y;
    for (int z = g.size.z - 1; z >= 0; z -= 3)
    {
        for (int x = 90; x < sx; x += 1)
        {
            const int c = x + sx * z;
            const int y = w.Soil.HeightMap[c] + 1;
            const bool rock = w.Soil.Cells[g.Index(x, math::max(0, y - 1), z)] == CellType::Solid;
            std::putchar(h.Liquid[c] != 0 ? '~' : rock ? '^' : (char)('0' + math::clamp((int)((float)y - low) / 2, 0, 9)));
        }
        std::putchar('\n');
    }
    std::printf("Trinkstelle %d|%d|%d, Lauf %.0f mm\n", (int)h.Item(HabitatItem::Water).pos.x, (int)h.Item(HabitatItem::Water).pos.y, (int)h.Item(HabitatItem::Water).pos.z, h.Stream.back().way);

    std::printf("Bett\n");
    float up = 0.0f; int water = 0, open = 0, steep = 0, shore = 0;
    for (size_t i = 1; i < h.Stream.size(); i++) up = math::max(up, h.Stream[i].pos.y - h.Stream[i - 1].pos.y);
    for (int z = 0; z < g.size.z; z++)
        for (int x = 0; x < sx; x++)
        {
            const int c = x + sx * z;
            if (h.Liquid[c] != 0 && h.StreamEdge[c] < 0.0f)
            {
                water++;
                for (int y = h.Liquid[c] - 3; y < h.Liquid[c]; y++) open += w.Soil.Cells[g.Index(x, y, z)] != CellType::Solid;
            }
            if (h.InReach(HabitatItem::Water, int3(x, w.Soil.HeightMap[c] + 1, z)))
            {
                shore++;
                float d; float2 along;
                const float over = (float)(w.Soil.HeightMap[c] + 1) - h.Stream[h.StreamNear((float)x, (float)z, d, along)].pos.y;
                const bool rock = w.Soil.Cells[g.Index(x, w.Soil.HeightMap[c], z)] == CellType::Solid;
                if (!rock && math::abs(over) > 2.0f) { steep++; if (steep < 4) std::printf("    %d|%d: %.1f\n", x, z, over); }
            }
        }
    Check(up <= 0.0f, "Wasser läuft nirgends bergauf (Zellen)", up);
    Check(h.Stream.front().pos.y - low > 1.0f, "Gefälle vom Becken zum Tümpel (mm)", h.Stream.front().pos.y - low);
    Check(water > 700, "Wasserfläche (mm²)", water);
    Check(open == 0, "Löcher im Bett", open);
    Check(shore > 150, "Uferzellen zum Trinken", shore);
    Check(steep == 0, "... davon mehr als 2 mm über dem Wasser", steep);

    std::printf("Treiben: 60 Ameisen am ganzen Ufer hineingesetzt\n");
    w.Step(20);
    std::vector<int3> spots;
    for (int c = 0; c < g.ColumnCount() && (int)spots.size() < 4000; c++)
        if (h.InReach(HabitatItem::Water, int3(c % sx, w.Soil.HeightMap[c] + 1, c / sx))) spots.push_back(int3(c % sx, w.Soil.HeightMap[c] + 1, c / sx));
    std::vector<int> who;
    for (int i = 1; i < w.Ants.Ants.Length() && who.size() < 60; i++)
    {
        Ant& a = w.Ants.Ants[i];
        if (a.state == AntState::Unborn || a.state == AntState::Queen || a.state == AntState::Carry || a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry) continue;
        a.cell = a.prev = spots[((size_t)i * 37) % spots.size()];
        if (h.Swim(w, i)) who.push_back(i);
    }
    double sum = 0, longest = 0, far = 0; int jumps = 0, sunk = 0;
    std::vector<double> landed(who.size(), -1.0);
    std::vector<int3> from(who.size());
    for (size_t k = 0; k < who.size(); k++) from[k] = w.Ants.Ants[who[k]].cell;
    std::vector<int3> last = from;
    for (int t = 0; t < 180 * 20; t++)
    {
        w.Step(1);
        for (size_t k = 0; k < who.size(); k++)
        {
            if (landed[k] >= 0) continue;
            const Ant& a = w.Ants.Ants[who[k]];
            jumps += math::cmax(math::abs(a.cell - last[k])) > 3; last[k] = a.cell;
            const int c = g.Column(a.cell);
            sunk += w.Soil.Cells[g.Index(a.cell)] != CellType::Air;
            if (h.Liquid[c] == 0) { landed[k] = t * SimWorld::TickSeconds; sum += landed[k]; longest = math::max(longest, landed[k]); far = math::max(far, (double)math::length(float3(a.cell - from[k]))); }
        }
    }
    int home = 0; for (double l : landed) home += l >= 0;
    Check((int)who.size() >= 40, "hineingesetzt", (double)who.size());
    Check(home == (int)who.size(), "wieder an Land", home);
    if (home < (int)who.size()) for (size_t k = 0; k < who.size(); k++) if (landed[k] < 0) { const Ant& a = w.Ants.Ants[who[k]]; std::printf("    Nr. %d hängt bei %d|%d|%d, Rand %.1f, Auftrag %d\n", who[k], a.cell.x, a.cell.y, a.cell.z, h.StreamEdge[g.Column(a.cell)], w.Ants.Orders[who[k]].kind); }
    std::printf("  im Mittel %.1f s, längstens %.1f s, am weitesten %.0f mm getrieben\n", sum / math::max(1, home), longest, far);
    Check(jumps == 0, "Sprünge", jumps);
    Check(sunk == 0, "in fester Erde", sunk);

    std::printf("Hineingefallen: auf jede 7. Wasserzelle eine Ameise gesetzt, ohne Bescheid zu geben\n");
    int stuck = 0, dropped = 0;
    std::vector<int> wet;
    for (int c = 0, k = 0; c < g.ColumnCount(); c++)
        if (h.Liquid[c] != 0 && h.StreamEdge[c] < 0.0f && h.Liquid[c] <= (int)math::ceil(h.Stream.front().pos.y) + 2 && k++ % 7 == 0) wet.push_back(c);
    std::vector<int> put;
    for (int i = 1; i < w.Ants.Ants.Length() && put.size() < wet.size(); i++)
    {
        Ant& a = w.Ants.Ants[i];
        if (a.state == AntState::Unborn || a.state == AntState::Queen) continue;
        const int c = wet[put.size()];
        const int3 at(c % sx, h.Liquid[c], c / sx);
        if (w.Soil.Cells[g.Index(at)] != CellType::Air) { wet.erase(wet.begin() + (long)put.size()); i--; continue; }
        a.cell = a.prev = at; a.progress = 0.0f; put.push_back(i); dropped++;
    }
    w.Step(60 * 20);
    // Wer erst eben am Ufer abgerutscht ist, treibt zu Recht noch
    auto fresh = [&](int i) { for (const auto& q : h.Swimmers) if (q.ant == i) return !q.ashore && q.time < 30.0f; return false; };
    for (int i : put) { const int3 c = w.Ants.Ants[i].cell; if (Habitat::Blocked(h.Liquid, g.Column(c), c.y) && !fresh(i)) { if (stuck++ < 5) std::printf("    Nr. %d hängt bei %d|%d|%d, Rand %.1f\n", i, c.x, c.y, c.z, h.StreamEdge[g.Column(c)]); } }
    Check(dropped > 100, "hineingefallen", dropped);
    Check(stuck == 0, "... nach 1 min noch im Wasser", stuck);

    std::printf("Alltag: %.1f h\n", hours);
    const int swims0 = h.Stats[HabitatStat::Swims];
    int onWater = 0, soaked = 0, inFall = 0;
    for (long long n = 0, all = (long long)(hours * 3600.0 / SimWorld::TickSeconds / 20.0); n < all; n++)
    {
        w.Step(20);
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn || w.Ants.Orders[i].kind == OrderKind::Swim) continue;
            onWater += Habitat::Blocked(h.Liquid, g.Column(a.cell), a.cell.y);
            inFall += Habitat::InFall(h.Fall, g.Column(a.cell), a.cell.y);
        }
    }
    const SoilSystem& s = w.Soil;
    for (int i = 0; i < s.Cells.Length(); i++) soaked += s.Cells[i] == CellType::Air && s.Moisture[i] > 1.0f;
    Check(onWater == 0, "Ameisen auf dem Wasser, die nicht schwimmen", onWater);
    Check(inFall == 0, "Ameisen im Wasserfall", inFall);
    Check(soaked == 0, "Wasser in Gängen", soaked);
    // Aushub am Ufer: Wo das Wasser keine Erde trägt, bricht ein Haufen als senkrechte Wand ab
    int heap = 0, tallest = 0;
    for (int c = 0; c < g.ColumnCount(); c++)
    {
        if (h.StreamEdge[c] < 0.0f || h.StreamEdge[c] > 6.0f || h.Liquid[c] != 0) continue;
        const int rise = s.HeightMap[c] - s.InitialHeight[c];
        tallest = math::max(tallest, rise);
        if (rise > 2 && ++heap < 4) std::printf("    %d|%d: %d mm Aushub, %.1f mm vom Wasser\n", c % g.size.x, c / g.size.x, rise, h.StreamEdge[c]);
    }
    Check(heap == 0, "Uferzellen mit mehr als 2 mm Aushub", heap);
    // Die andere Seite ist zu Fuß vom Nest getrennt: Dort darf sich niemand sammeln
    int across = 0;
    for (int i = 1; i < w.Ants.Ants.Length(); i++) { const Ant& a = w.Ants.Ants[i]; across += a.state != AntState::Unborn && h.AcrossStream(g.Column(a.cell)) && a.cell.y >= s.HeightMap[g.Column(a.cell)]; }
    const int most = 5 + w.Ants.Ants.Length() / 25;
    Check(across <= most, "Ameisen auf der falschen Bachseite", across);
    std::printf("  höchster Aushub am Ufer %d mm\n", tallest);
    std::printf("  %d-mal getrunken, %d hineingerutscht, %d wieder an Land, %d gerade im Wasser\n", h.Stats[HabitatStat::WaterVisits], h.Stats[HabitatStat::Swims] - swims0, h.Stats[HabitatStat::SwamAshore], (int)h.Swimmers.size());

    std::printf(bad == 0 ? "Bach: alles ok\n" : "Bach: %d Punkte falsch\n", bad);
    return bad == 0 ? 0 : 1;
}
