#include "antsim/NestWindow.h"
#include "antsim/Habitat.h"
#include <algorithm>
#include <cmath>

namespace AntSim
{
    namespace
    {
        float Dice(int a, int b)
        {
            uint h = (uint)a * 374761393u + (uint)b * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
        }

        /// Weiches Rauschen 0..1.
        float Soft(float a, float b)
        {
            const int i = (int)std::floor(a), j = (int)std::floor(b);
            float fx = a - i, fy = b - j;
            fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
            return (Dice(i, j) * (1 - fx) + Dice(i + 1, j) * fx) * (1 - fy) + (Dice(i, j + 1) * (1 - fx) + Dice(i + 1, j + 1) * fx) * fy;
        }

        /// Erdbrocken der Größe s (Zellen): Höhe 0..1 der gewölbten Oberfläche des nächsten Brockens. Ohne Raster, denn jeder
        /// Brocken liegt zufällig und ist verschieden groß; in den Fugen fällt sie auf 0.
        float Clod(float x, float y, float s, int salt)
        {
            const float a = x / s, b = y / s;
            const int i0 = (int)std::floor(a), j0 = (int)std::floor(b);
            float best = 0.0f;
            for (int j = j0 - 1; j <= j0 + 1; j++)
            for (int i = i0 - 1; i <= i0 + 1; i++)
            {
                const float dx = a - (i + Dice(i + salt, j)), dy = b - (j + Dice(i, j + salt + 77));
                const float r = 0.55f + 0.5f * Dice(i + 31, j + salt), q = 1.0f - (dx * dx + dy * dy) / (r * r);
                if (q > 0.0f) best = std::max(best, std::sqrt(q) * (0.5f + 0.5f * Dice(i - salt, j + 5)));
            }
            return best;
        }

        int3 CellAt(int side, int3 size, int u, int y, int d)
        {
            switch (side)
            {
                case 0: return int3(u, y, d);
                case 1: return int3(d, y, u);
                case 2: return int3(u, y, size.z - 1 - d);
                default: return int3(size.x - 1 - d, y, u);
            }
        }
    }

    void NestWindow::Build(const GridInfo& g, const NativeArray<byte>& cells, const NativeArray<int>& initialHeight,
                           const NativeArray<ushort>& distOut, int side, float steep, float amount, const std::vector<float>* relief, const int3* heart, const std::vector<char>* keep, const std::vector<int3>* brood)
    {
        Side = side;
        const bool across = side == 0 || side == 2;
        U = across ? g.size.x : g.size.z;
        Y = g.size.y;
        const int T = across ? g.size.z : g.size.x;
        Lowest = Y; NestColumns = 0; Rooms.clear(); Young.clear();
        const size_t n = (size_t)U * Y;
        Open.assign(n, 0);
        if (amount <= 0.0f || side > 3) return;

        // Wie ein Forscher, der ein Nest freilegt: davor eine Grube, deren hintere Wand mitten durch die Kammern geht. Über jeder Kammer
        // weicht die Wand bis hinter ihre Mitte zurück, ihr Boden bleibt als Absatz stehen, so sieht man von schräg oben auf Tiere und
        // Brut. Gänge bestimmen die Wand nicht: was davor liegt, ist abgestochen, was dahinter liegt, bleibt zu, und wo sie durchgehen,
        // ist ein Loch. Vorher hielt jede Nestzelle ihre eigene Erde fest, Gänge standen dann als Röhren frei in einer Höhle.
        const auto depthOf = [&](int3 q) { return side == 0 ? q.z : side == 1 ? q.x : side == 2 ? T - 1 - q.z : T - 1 - q.x; };
        const auto upOf = [&](int3 q) { return across ? q.x : q.z; };
        std::vector<int3> cave;
        std::vector<char> wide((size_t)g.CellCount(), 0);   // Abstand zur Wand in der Ebene (1..9), 0 = kein Nest
        std::vector<char> column(n, 0);
        for (int y = 0; y < Y; y++)
        for (int z = 0; z < g.size.z; z++)
        for (int x = 0; x < g.size.x; x++)
        {
            const int3 q(x, y, z);
            const int i = g.Index(q);
            if (cells[i] != CellType::Air || distOut[i] >= 60000 || y >= initialHeight[x + g.size.x * z] - 1) continue;
            wide[(size_t)i] = 9;
            cave.push_back(q);
            char& c = column[(size_t)upOf(q) + (size_t)y * U];
            if (!c) { c = 1; NestColumns++; Lowest = std::min(Lowest, y); }
        }
        if (cave.empty()) return;
        const auto wideAt = [&](int x, int y, int z) { const int3 q(x, y, z); return g.InBounds(q) ? (int)wide[(size_t)g.Index(q)] : 0; };
        const auto shrink = [&](int3 q, int s)
        {
            const int w = std::min(std::min(wideAt(q.x + s, q.y, q.z), wideAt(q.x, q.y, q.z + s)), std::min(wideAt(q.x + s, q.y, q.z + s), wideAt(q.x - s, q.y, q.z + s))) + 1;
            char& own = wide[(size_t)g.Index(q)];
            own = (char)std::min((int)own, w);
        };
        for (size_t k = 0; k < cave.size(); k++) shrink(cave[k], -1);
        for (size_t k = cave.size(); k-- > 0;) shrink(cave[k], 1);

        // Kammern: zusammenhängende Stellen, die breiter sind als ein Gang (3 Zellen), samt ihrem Rand
        struct Cell { int u, y, d; };
        std::vector<std::vector<Cell>> found;
        {
            std::vector<char> seen((size_t)g.CellCount(), 0);
            std::vector<int3> list;
            const int3 six[6] = { int3(1, 0, 0), int3(-1, 0, 0), int3(0, 0, 1), int3(0, 0, -1), int3(0, 1, 0), int3(0, -1, 0) };
            for (int core = 4; core >= 1 && found.empty(); core--)
                for (const int3& start : cave)
                {
                    if (wide[(size_t)g.Index(start)] < core || seen[(size_t)g.Index(start)]) continue;
                    list.assign(1, start); seen[(size_t)g.Index(start)] = 1;
                    for (size_t k = 0; k < list.size(); k++)
                        for (const int3& s : six)
                        {
                            const int3 q = list[k] + s;
                            if (!g.InBounds(q) || seen[(size_t)g.Index(q)] || wide[(size_t)g.Index(q)] < core) continue;
                            seen[(size_t)g.Index(q)] = 1; list.push_back(q);
                        }
                    size_t from = 0;
                    for (int ring = 1; ring < core + 1; ring++)
                    {
                        const size_t to = list.size();
                        for (size_t k = from; k < to; k++)
                            for (int s = 0; s < 4; s++)
                            {
                                const int3 q = list[k] + six[s];
                                if (!g.InBounds(q) || seen[(size_t)g.Index(q)] || !wide[(size_t)g.Index(q)]) continue;
                                seen[(size_t)g.Index(q)] = 1; list.push_back(q);
                            }
                        from = to;
                    }
                    if (list.size() < 60 && core > 1) continue;
                    found.emplace_back();
                    for (const int3& q : list) found.back().push_back({ upOf(q), q.y, depthOf(q) });
                }
        }
        std::vector<float> depth(n, 0.0f), gone(n, 1e9f), wu(n), wy(n);
        std::vector<char> nest(n, 0), lip(n, 0);
        // Verzogene Koordinaten: Ränder der Grube fransen aus
        for (int y = 0; y < Y; y++)
        for (int u = 0; u < U; u++)
        {
            const size_t i = (size_t)u + (size_t)y * U;
            wu[i] = u + 16.0f * (Soft(u / 21.0f + 9.0f, y / 21.0f) - 0.5f) + 7.0f * (Soft(u / 8.0f, y / 8.0f + 40.0f) - 0.5f);
            wy[i] = y + 16.0f * (Soft(u / 21.0f, y / 21.0f + 70.0f) - 0.5f) + 7.0f * (Soft(u / 8.0f + 60.0f, y / 8.0f) - 0.5f);
        }
        // Bis zu dieser Tiefe darf eine Spalte offen sein: Unter Bach, Pflanze und Schalen (keep) bleibt die Erde stehen
        std::vector<float> limit(n, (float)T);
        if (keep && keep->size() == (size_t)g.size.x * (size_t)g.size.z)
        {
            std::vector<float> stop((size_t)U, 1e9f);
            std::vector<int> ground((size_t)U, Y);
            for (int u = 0; u < U; u++)
                for (int d = 0; d < T; d++)
                {
                    const int3 q = CellAt(side, g.size, u, 0, d);
                    const size_t c = (size_t)q.x + (size_t)g.size.x * (size_t)q.z;
                    if (!(*keep)[c]) continue;
                    stop[(size_t)u] = d - 3.0f; ground[(size_t)u] = initialHeight[(int)c];
                    break;
                }
            for (int pass = 0; pass < 2; pass++)
                for (int k = 1; k < U; k++)
                {
                    const size_t i = (size_t)(pass ? U - 1 - k : k), o = pass ? i + 1 : i - 1;
                    if (stop[o] + 1.5f < stop[i]) { stop[i] = stop[o] + 1.5f; ground[i] = ground[o]; }
                }
            for (int u = 0; u < U; u++)
                if (stop[(size_t)u] < T)
                    for (int y = 0; y < Y; y++) limit[(size_t)u + (size_t)y * U] = std::max(0.0f, stop[(size_t)u] + (1.5f + 1.6f * Soft(u / 7.0f + 130.0f, y / 7.0f + 6.0f))
                        * std::max(0.0f, ground[(size_t)u] - 5.0f - 9.0f * Soft(u / 6.0f + 77.0f, y / 9.0f + 140.0f) - y)); // Unterkante wellig statt gerade
        }

        struct Choice { Room room; float weight = 0.0f, front = 0.0f; size_t id = 0; };
        std::vector<Choice> all;
        for (size_t k = 0; k < found.size(); k++)
        {
            std::vector<Cell>& c = found[k];
            Choice h; h.id = k;
            h.room.u0 = U; h.room.y0 = Y; h.room.u1 = h.room.y1 = 0;
            std::vector<int> ds; ds.reserve(c.size());
            float near = 1e9f;
            for (const Cell& q : c)
            {
                h.room.u0 = std::min(h.room.u0, q.u); h.room.u1 = std::max(h.room.u1, q.u);
                h.room.y0 = std::min(h.room.y0, q.y); h.room.y1 = std::max(h.room.y1, q.y);
                ds.push_back(q.d);
                if (heart) near = std::min(near, std::sqrt((float)((q.u - upOf(*heart)) * (q.u - upOf(*heart)) + (q.y - heart->y) * (q.y - heart->y) + (q.d - depthOf(*heart)) * (q.d - depthOf(*heart)))));
            }
            std::sort(ds.begin(), ds.end());
            const float front = (float)ds[ds.size() / 12], back = (float)ds[ds.size() - 1 - ds.size() / 12];
            const float cut = std::min(std::max(front + 2.0f, std::min(front + 0.75f * (back - front), back - 2.0f)), limit[(size_t)((h.room.u0 + h.room.u1) / 2) + (size_t)h.room.y1 * U]);
            if (cut < front + 1.0f) continue;
            // Ragt darüber stehen gebliebene Erde (unter einer Schale, dem Bach) vor, sieht man von schräg oben nicht hinein
            bool covered = false;
            for (int y = h.room.y1 + 1; y < Y && !covered; y++) covered = limit[(size_t)((h.room.u0 + h.room.u1) / 2) + (size_t)y * U] < cut - 1.2f * (y - h.room.y1);
            if (covered) continue;
            h.room.depth = cut; h.front = front;
            h.weight = std::sqrt((float)c.size()) * (near < 6.0f ? 20.0f : 1.0f); // die Kammer der Königin zuerst
            int young = 0;
            if (brood) for (const int3& b : *brood)
            {
                const int u = upOf(b), d = depthOf(b);
                young += u >= h.room.u0 - 1 && u <= h.room.u1 + 1 && b.y >= h.room.y0 - 1 && b.y <= h.room.y1 + 3 && d >= ds.front() - 1 && d <= ds.back() + 1;
            }
            h.weight *= 1.0f + 0.4f * std::min(young, 20);
            all.push_back(h);
        }
        std::sort(all.begin(), all.end(), [](const Choice& a, const Choice& b) { return a.weight > b.weight; });
        // Was sich gegenseitig verdeckt, geht nicht zugleich: die größere Kammer gewinnt
        std::vector<Choice> shown;
        for (const Choice& h : all)
        {
            bool clash = false;
            for (const Choice& o : shown)
            {
                const int over = std::min(h.room.u1, o.room.u1) - std::max(h.room.u0, o.room.u0);
                if (over < -12) continue;
                if (h.room.y0 <= o.room.y1 + 1 && o.room.y0 <= h.room.y1 + 1) { if (over > 5 || std::abs(h.room.depth - o.room.depth) > 9.0f - 1.2f * std::min(over, 0)) clash = true; continue; }
                const Choice& up = h.room.y0 > o.room.y1 ? h : o;
                const Choice& low = h.room.y0 > o.room.y1 ? o : h;
                // Über der Kammer der Königin (die erste) darf nichts vorstehen, sonst sieht man sie nicht
                const float shade = &low == &shown[0] ? 0.8f : 1.3f;
                if (up.front < low.room.depth - shade * (up.room.y0 - low.room.y1) - 2.0f) clash = true;
            }
            if (!clash) shown.push_back(h);
            if (shown.size() >= 16) break;
        }
        if (shown.empty()) return;
        Rooms.clear();
        for (const Choice& h : shown) Rooms.push_back(h.room);

        // Je Kammer Abstand jeder Spalte zu ihr; daraus die Wand
        std::vector<float> wallSum(n, 0.0f), wallWeight(n, 0.0f), least(n, 0.0f), most(n, 1e9f), off(n), close(n, 1e9f), ground(n, 1e9f);
        std::vector<int> near(n);
        for (const Choice& h : shown)
        {
            std::fill(off.begin(), off.end(), 1e9f); std::fill(near.begin(), near.end(), -1);
            std::vector<int> floor((size_t)U, Y), roof((size_t)U, 0), edge((size_t)U, T);
            for (const Cell& q : found[h.id])
            {
                const size_t i = (size_t)q.u + (size_t)q.y * U;
                off[i] = 0.0f; near[i] = (int)i; nest[i] = 1;
                floor[(size_t)q.u] = std::min(floor[(size_t)q.u], q.y);
                roof[(size_t)q.u] = std::max(roof[(size_t)q.u], q.y);
            }
            for (const Cell& q : found[h.id]) if (q.y <= floor[(size_t)q.u] + 1) edge[(size_t)q.u] = std::min(edge[(size_t)q.u], q.d);
            auto step = [&](int u, int y, int du, int dy)
            {
                const int a = u + du, b = y + dy;
                if (a < 0 || b < 0 || a >= U || b >= Y) return;
                const int f = near[(size_t)a + (size_t)b * U];
                if (f < 0) return;
                const size_t i = (size_t)u + (size_t)y * U;
                const float x = (float)(u - f % U), z = (float)(y - f / U), v = std::sqrt(x * x + z * z);
                if (v < off[i]) { off[i] = v; near[i] = f; }
            };
            for (int y = 0; y < Y; y++)
            {
                for (int u = 0; u < U; u++) { step(u, y, -1, 0); step(u, y, 0, -1); step(u, y, -1, -1); step(u, y, 1, -1); }
                for (int u = U - 1; u >= 0; u--) step(u, y, 1, 0);
            }
            for (int y = Y - 1; y >= 0; y--)
            {
                for (int u = U - 1; u >= 0; u--) { step(u, y, 1, 0); step(u, y, 0, 1); step(u, y, 1, 1); step(u, y, -1, 1); }
                for (int u = 0; u < U; u++) step(u, y, -1, 0);
            }
            // Auch wo der Boden zur Seite oder nach vorn ansteigt, bleibt er unter jeder Stelle der Kammer stehen: Sonst schwebt, wer darauf steht
            for (const Cell& q : found[h.id])
                if (q.y > 0 && cells[g.Index(CellAt(side, g.size, q.u, q.y - 1, q.d))] != CellType::Air)
                    ground[(size_t)q.u + (size_t)(q.y - 1) * U] = std::min(ground[(size_t)q.u + (size_t)(q.y - 1) * U], q.d - 1.5f);
            for (int y = 0; y < Y; y++)
            for (int u = 0; u < U; u++)
            {
                const size_t i = (size_t)u + (size_t)y * U;
                const int f = near[i], fu = f % U;
                const float w = h.weight / (off[i] * off[i] + 30.0f);
                wallSum[i] += w * h.room.depth; wallWeight[i] += w;
                const int drop = floor[(size_t)fu] - y;     // so weit unter dem Boden der Kammer
                // Neben der Kammer bleiben ihre Seitenwände stehen: Sonst war sie nur eine flache Stelle im Boden statt eines Raums
                if (drop <= 0 && off[i] > 0.0f && u != fu && y <= roof[(size_t)fu]) most[i] = std::min(most[i], edge[(size_t)fu] + 1.0f + 0.8f * std::max(0.0f, off[i] - 5.0f));
                else if (drop <= 0) least[i] = std::max(least[i], h.room.depth - 0.9f * std::max(0.0f, off[i] - 2.0f));
                else
                {
                    // Der Boden bleibt ganz stehen, darunter darf die Wand schräg zurückweichen
                    most[i] = std::min(most[i], edge[(size_t)fu] + 0.5f + 0.9f * std::max(0.0f, off[i] - 3.0f));
                    if (off[i] < 5.0f) lip[i] = 1;
                }
                close[i] = std::min(close[i], off[i]);
                const float x = wu[i] - wu[(size_t)f], z = wy[i] - wy[(size_t)f];
                gone[i] = std::min(gone[i], off[i] > 0.0f ? std::sqrt(x * x + z * z) : 0.0f);
            }
        }
        // Königin und Brut sitzen oft am Rand der Kammer oder in der Mündung eines Gangs: auch dort bleibt der Boden unter ihnen stehen
        const auto hold = [&](int3 q, int reach)
        {
            const int u = upOf(q), d = depthOf(q);
            bool in = false;
            for (const Room& r : Rooms) in |= u >= r.u0 - 6 && u <= r.u1 + 6 && q.y >= r.y0 - 3 && q.y <= r.y1 + 6;
            if (!in) return;
            Young.push_back(q);
            for (int a = std::max(0, u - reach); a <= std::min(U - 1, u + reach); a++)
                for (int e = std::max(0, d - (int)(2.0f * reach * std::sqrt(1.0f - (float)((a - u) * (a - u)) / ((reach + 1) * (reach + 1))) + 0.5f)); e <= d; e++) // ihr Körper ragt nach vorn über die Zelle hinaus, der Boden darf Stufen haben
                    for (int k = -1; k < 9; k++)
                    {
                        const int y = q.y - k;
                        if (y < 0 || y + 1 >= Y || cells[g.Index(CellAt(side, g.size, a, y, e))] == CellType::Air) continue;
                        if (cells[g.Index(CellAt(side, g.size, a, y + 1, e))] != CellType::Air) break; // Wand daneben, kein Boden
                        ground[(size_t)a + (size_t)y * U] = std::min(ground[(size_t)a + (size_t)y * U], e - 1.5f - (reach > 2 ? 3.5f * Soft(a / 4.0f + 80.0f, y / 5.0f + 15.0f) : 0.0f)); // Kante wellig statt gerade
                        break;
                    }
        };
        if (heart && g.InBounds(*heart)) hold(*heart, 4); // Königin zuerst in der Liste
        if (brood) for (const int3& b : *brood) if (g.InBounds(b)) hold(b, 1);
        // Der seitliche Versatz (CutInfo::OpenAt) holt die Öffnung bis zu 4 Spalten von nebenan
        {
            const std::vector<float> own = ground;
            for (int y = 0; y < Y; y++)
                for (int u = 0; u < U; u++)
                    for (int a = std::max(0, u - 4); a <= std::min(U - 1, u + 4); a++)
                        ground[(size_t)u + (size_t)y * U] = std::min(ground[(size_t)u + (size_t)y * U], own[(size_t)a + (size_t)y * U] + 1.1f * std::abs(a - u));
        }
        // Unter jedem stehen gebliebenen Boden bleibt Erde wie eine Böschung: Sonst wich die Wand gleich darunter zurück, und der Boden
        // hing als dünne Platte in der Luft
        for (int y = Y - 1; y > 0; y--)
            for (int u = 0; u < U; u++)
            {
                const size_t i = (size_t)u + (size_t)(y - 1) * U;
                if (nest[i]) continue;
                for (int a = std::max(0, u - 1); a <= std::min(U - 1, u + 1); a++) // breiter werdend wie ein Schuttkegel, ungleichmäßig steil
                    ground[i] = std::min(ground[i], ground[(size_t)a + (size_t)y * U] + (a == u ? 0.6f + 0.6f * Soft(u / 7.0f + 15.0f, y / 7.0f + 48.0f) : 1.2f + 1.1f * Dice(u, y + 900)));
            }
        // Nach oben wird die Grube breiter: Aushub und Erde daneben hingen sonst über die Kammern und nahmen ihnen das Licht
        int highest = 0, lowest = Y;
        for (const Choice& h : shown) { highest = std::max(highest, h.room.y1); lowest = std::min(lowest, h.room.y0); }
        for (size_t i = 0; i < n; i++)
        {
            const int u = (int)(i % U), y = (int)(i / U);
            // Vor den Seitenscheiben läuft sie früh und wellig aus, sonst steht dort eine gerade Kante
            const float brim = 1.5f * (std::min(u, U - 1 - u) - 6.0f - 26.0f * Soft(u / 40.0f + 60.0f, y / 24.0f + 5.0f) - 7.0f * Soft(u / 9.0f + 30.0f, y / 9.0f));
            float e = std::min(std::max(wallSum[i] / wallWeight[i], least[i]), most[i]);
            e = std::min(e - 2.3f * steep * std::max(0.0f, gone[i] - 14.0f - 18.0f * Soft(u / 26.0f + 20.0f, y / 26.0f + 11.0f) - 0.8f * std::max(0.0f, y - highest - 4.0f)), limit[i]);
            e = std::min(e, ground[i]);
            depth[i] = std::max(0.0f, std::min(e, std::max(0.0f, brim) + 4.0f * std::max(0.0f, 24.0f + 0.8f * std::max(0.0f, y - highest - 4.0f) - gone[i])));
        }

        for (int y = 0; y < Y; y++)
        for (int u = 0; u < U; u++)
        {
            const size_t i = (size_t)u + (size_t)y * U;
            float e = depth[i];
            if (!nest[i])
            {
                // Zwischen zwei Kammern, neben und unter einem Boden springt die Tiefe entlang gerader Linien. Weiter weg von den Kammern
                // wird darum stärker geglättet und die Stelle verschoben: Aus dem geraden Absatz wird ein unregelmäßiger Hang
                const float far = math::clamp((close[i] - 3.0f) / 7.0f, 0.0f, 1.0f);
                const int spread = 2 + (int)(3.0f * far + 0.5f);
                const int cu = u + (int)std::lround(5.0f * far * (Soft(u / 9.0f + 210.0f, y / 9.0f + 9.0f) - 0.5f)), cy = y + (int)std::lround(5.0f * far * (Soft(u / 9.0f + 33.0f, y / 9.0f + 270.0f) - 0.5f));
                float sum = 0.0f; int k = 0;
                for (int b = std::max(0, cy - spread); b <= std::min(Y - 1, cy + spread); b++)
                for (int a = std::max(0, cu - spread); a <= std::min(U - 1, cu + spread); a++) { sum += depth[(size_t)a + (size_t)b * U]; k++; }
                e = k > 0 ? std::min(sum / k, std::min(limit[i] + 1.5f, ground[i])) : depth[i];
                if (e >= 0.5f)
                {
                    // Bruchfläche aus Brocken und Krümeln, die verschieden weit vorstehen: verdeckt auch die Stufen der Zellen.
                    // Am Rand laufen sie flach aus, dicht an den Kammern stehen sie kaum vor, damit man hineinsieht.
                    const float x = wu[i], z = wy[i];
                    const float r = 6.0f * Clod(x, z, 12.0f, 3) + 3.5f * Clod(x, z, 5.5f, 17) + 2.0f * Clod((float)u, (float)y, 2.6f, 29) + 0.8f * Dice(u, y) - 5.0f;
                    const float weight = (lip[i] ? 0.35f : 1.0f) * std::min(1.0f, e / 14.0f) * math::clamp((close[i] - 1.0f) / 16.0f, 0.12f, 1.0f);
                    const bool scan = relief && relief->size() == n;
                    // Mit dem Scan kommen Steine, Klumpen und Risse aus ihm, das Rauschen raut nur noch auf
                    const float out = scan ? (*relief)[i] + 0.3f * std::max(r, -2.5f) : std::max(r, -2.5f);
                    e = std::min(std::max(0.0f, e - out * weight), std::min(e + 2.5f, ground[i])); // Fugen höchstens 2,5 Zellen tief
                }
            }
            auto edge = [](float in, float rough, float mean, float fade) { return in - mean - (rough - mean) * std::exp(-std::max(in, 0.0f) / fade); };
            // Auch links und rechts bleibt ein Streifen stehen: sonst reicht die Öffnung bis ins Seitenglas und man sieht hindurch
            const float beside = edge(std::min(u, U - 1 - u) - 2.0f, 11.0f * Soft(u / 9.0f + 400.0f, y / 13.0f) + 3.0f * Soft(u / 3.1f + 500.0f, y / 3.1f), 7.0f, 16.0f);
            // Nur dicht vor Kammern darf er tiefer weichen, damit er keine verdeckt
            e = std::min(e, std::max(0.0f, beside) * (1.3f + 0.35f * std::max(0.0f, 14.0f - gone[i])));
            // Beim Öffnen wird von oben nach unten abgetragen, wie beim Graben: Wich überall zugleich alles ein Stück zurück, riss der Boden
            // in Streifen auf. Beim Schließen füllt es sich von unten.
            float part = std::min(1.0f, amount);
            if (part < 1.0f)
            {
                const float down = math::clamp((highest + 24.0f - y) / std::max(1.0f, highest + 24.0f - lowest), 0.0f, 1.0f) + 0.16f * (Soft(wu[i] / 11.0f + 90.0f, wy[i] / 11.0f + 33.0f) - 0.5f);
                part = math::clamp((part * 1.5f - 0.08f - down) / 0.34f, 0.0f, 1.0f);
            }
            Open[i] = (short)std::min(std::min(T, 500) * CutInfo::OpenUnit, (int)(e * part * CutInfo::OpenUnit + 0.5f));
        }
    }

    NestView NestWindow::Look(const GridInfo& g, const NativeArray<byte>& cells, const NativeArray<int>& initialHeight, int from) const
    {
        NestView v;
        if (Rooms.empty()) return v;
        const auto at = [&](float u, float y, float d)
        {
            const float X = (float)g.size.x, Z = (float)g.size.z;
            return g.origin + (Side == 0 ? float3(u, y, d) : Side == 1 ? float3(d, y, u) : Side == 2 ? float3(u, y, Z - d) : float3(X - d, y, u)) * g.cell;
        };
        // Kammern, die wichtigste (Königin) zuerst: an sie heran und mit so vielen Nachbarn, dass jede Ameise noch gut zu sehen ist
        const auto add = [&](float3 lo, float3 hi, bool must)
        {
            if (v.any) { lo = math::min(lo, v.lo); hi = math::max(hi, v.hi); }
            if (!must && (std::max(hi.x - lo.x, hi.z - lo.z) > 5.5f || hi.y - lo.y > 3.2f)) return false;
            v.lo = lo; v.hi = hi; v.any = true;
            return true;
        };
        std::vector<Room> in;
        for (const Room& r : Rooms)
        {
            const float3 a = at((float)r.u0, (float)r.y0, r.depth - 6.0f), b = at((float)r.u1 + 1, (float)r.y1 + 1, r.depth + 6.0f);
            if (add(math::min(a, b), math::max(a, b), !v.any)) in.push_back(r);
        }
        for (const int3& c : Young) { const float3 p = g.Center(c); add(p - 0.4f, p + 0.4f, false); }

        // So flach wie möglich, aber so steil, dass zwischen Kamera und Kammern keine Erde steht
        CutInfo cut; Apply(cut);
        const auto shut = [&](float3 p)
        {
            const int3 c = g.WorldToCell(p);
            return g.InBounds(c) && cells[g.Index(c)] != CellType::Air && !cut.IsCut(c, g.size);
        };
        // Über unberührtem Boden wachsen Gras und Laub: Flach darüber hinweg sah man von rechts nur Halme (PC-Lauf 26c). Was der
        // Kamera näher ist, schneidet ihre Nahgrenze weg.
        const auto grass = [&](float3 p)
        {
            const int3 c = g.WorldToCell(p);
            if (c.x < 0 || c.z < 0 || c.x >= g.size.x || c.z >= g.size.z) return false;
            const int top = initialHeight[c.x + g.size.x * c.z];
            return p.y < g.origin.y + top * g.cell + 1.8f && !cut.IsCut(int3(c.x, std::max(0, std::min(top, g.size.y) - 2), c.z), g.size);
        };
        std::vector<float3> eyes;
        for (size_t k = 0; k < in.size(); k++)
            for (int i = 0; i < (k == 0 ? 9 : 4); i++)   // die erste Kammer zählt mehr
            {
                const Room& r = in[k];
                float3 p = at(r.u0 + (r.u1 + 1 - r.u0) * (0.15f + 0.7f * (float)i / (k == 0 ? 8 : 3)), (float)r.y0 + 1.5f, r.depth - 2.0f);
                for (int h = 0; h < 8 && shut(p); h++) p.y += g.cell;
                eyes.push_back(p);
            }
        const float3 out = from == 0 ? float3(0, 0, -1) : from == 1 ? float3(-1, 0, 0) : from == 2 ? float3(0, 0, 1) : float3(1, 0, 0);
        // Seite 0 > 1 > 2 > 3 herum: -z, -x, +z, +x
        const float3 next = from == 0 ? float3(-1, 0, 0) : from == 1 ? float3(0, 0, 1) : from == 2 ? float3(1, 0, 0) : float3(0, 0, -1);
        float best = -1.0f;
        for (const float turn : { 0.0f, 20.0f, -20.0f, 40.0f, -40.0f, 55.0f, -55.0f })
            for (float down = 36.0f; down <= 66.0f; down += 6.0f)
            {
                const float a = down * 0.0174533f, q = turn * 0.0174533f;
                const float3 ray = (out * std::cos(q) + next * std::sin(q)) * std::cos(a) + float3(0, std::sin(a), 0);
                float free = 0.0f;
                for (const float3& p : eyes)
                {
                    bool open = true; float green = 0.0f;
                    for (float t = 0.15f; t < 14.0f && open; t += 0.08f)
                    {
                        const float3 q = p + ray * t;
                        open = !shut(q);
                        if (t < 6.5f && grass(q)) green += 0.08f;
                    }
                    if (open) free += 1.0f - 0.7f * std::min(1.0f, green / 2.5f);
                }
                const float seen = free / (float)eyes.size(), score = seen - 0.004f * (down - 36.0f) - 0.003f * std::abs(turn);
                if (score > best) { best = score; v.down = down; v.turn = turn; v.seen = seen; }
            }
        return v;
    }

    int NestWindow::BestSide(const GridInfo& g, const NativeArray<byte>& cells, const NativeArray<int>& initialHeight, const NativeArray<ushort>& distOut,
                             int from, const int3* heart, const std::vector<char>* keep, const std::vector<int3>* brood, NestView& view)
    {
        int side = from; float best = -1.0f;
        for (int k = 0; k < 4; k++)
        {
            const int s = (from + k) % 4;
            NestWindow w;
            w.Build(g, cells, initialHeight, distOut, s, 1.3f, 1.0f, nullptr, heart, keep, brood);
            const NestView v = w.Look(g, cells, initialHeight, from);
            const float score = v.any ? v.seen - 0.004f * (v.down - 36.0f) - 0.003f * std::abs(v.turn) + (k == 0 ? 0.2f : 0.0f) : -0.5f;
            if (score > best) { best = score; side = s; view = v; }
            if (k == 0 && v.any && v.seen > 0.7f && v.down < 62.0f) break;
        }
        return side;
    }

    std::vector<char> NestKeep(const Habitat& h, const GridInfo& g)
    {
        std::vector<char> keep((size_t)g.size.x * (size_t)g.size.z, 0);
        if (!h.On) return keep;
        for (int z = 0; z < g.size.z; z++)
        for (int x = 0; x < g.size.x; x++)
        {
            const int c = x + g.size.x * z;
            if (h.HasStream() && h.StreamEdge[c] < 5.0f) keep[(size_t)c] = 1;
            for (int k = 0; k < h.Items.Length(); k++)
            {
                const HabitatItem& it = h.Items[k];
                if (it.kind != HabitatItem::SugarWater && it.kind != HabitatItem::SugarWater2 && it.kind != HabitatItem::Water && it.kind != HabitatItem::Plant) continue;
                const float dx = x + 0.5f - it.pos.x, dz = z + 0.5f - it.pos.z, r = std::max(it.half.x, it.half.z) + 4.0f;
                if (dx * dx + dz * dz < r * r) keep[(size_t)c] = 1;
            }
        }
        return keep;
    }

    float RoomWall(const GridInfo& g, const NativeArray<byte>& cells, const NativeArray<int>& initialHeight, float3 p, float3 n)
    {
        // Mehrere Proben vor der Fläche: an der Bruchkante läuft es über rund zwei Zellen aus
        const float3 side = math::normalizesafe(math::cross(n, math::abs(n.y) < 0.8f ? float3(0, 1, 0) : float3(1, 0, 0)), float3(1, 0, 0)), other = math::cross(n, side);
        float sum = 0.0f;
        for (int k = 0; k < 5; k++)
        {
            const float3 off = k == 0 ? n * 0.8f : n * 1.3f + (k < 3 ? side : other) * (k & 1 ? 1.2f : -1.2f);
            const int3 q = g.WorldToCell(p + off * g.cell);
            if (g.InBounds(q) && cells[g.Index(q)] == CellType::Air && q.y < initialHeight[q.x + g.size.x * q.z] - 1) sum += 0.2f;
        }
        // Auch der Rand der Bruchfläche um einen Raum: trocken und hell stand er am PC als weiße Linie um die Kammer
        for (int k = 0; k < 4 && sum < 1.0f; k++)
        {
            const int3 q = g.WorldToCell(p + ((k < 2 ? side : other) * (k & 1 ? 2.0f : -2.0f) - n * 0.7f) * g.cell);
            if (g.InBounds(q) && cells[g.Index(q)] == CellType::Air && q.y < initialHeight[q.x + g.size.x * q.z] - 1) sum += 0.45f;
        }
        return math::min(sum, 1.0f);
    }

    void NestWindow::MarkChanged(const NestWindow& o, const GridInfo& g, NativeArray<byte> dirty) const
    {
        const bool all = o.Side != Side || o.U != U || o.Y != Y || o.Open.size() != Open.size();
        const bool across = Side == 0 || Side == 2;
        constexpr int CS = GridInfo::ChunkSize, M = 6; // Rand für Glättung und seitlichen Versatz (CutInfo::OpenAt)
        auto mark = [&](int side, int u, int y, int d0, int d1)
        {
            const int3 a = CellAt(side, g.size, u, y, d0), b = CellAt(side, g.size, u, y, d1);
            const int3 lo = math::max(math::min(a, b) - M, int3::zero()), hi = math::min(math::max(a, b) + M, g.size - 1);
            for (int z = lo.z / CS; z <= hi.z / CS; z++)
            for (int k = lo.y / CS; k <= hi.y / CS; k++)
            for (int x = lo.x / CS; x <= hi.x / CS; x++) dirty[x + g.chunks.x * (k + g.chunks.y * z)] = 1;
        };
        const int T = across ? g.size.z : g.size.x;
        for (int y = 0; y < Y; y++)
        for (int u = 0; u < U; u++)
        {
            const size_t i = (size_t)u + (size_t)y * U;
            const int now = Open.empty() ? 0 : Open[i], was = all ? 0 : o.Open[i];
            if (now != was) mark(Side, u, y, std::min(T - 1, std::min(now, was) / CutInfo::OpenUnit), std::min(T - 1, std::max(now, was) / CutInfo::OpenUnit));
        }
        if (!all || o.Open.empty()) return;
        const int oT = o.Side == 0 || o.Side == 2 ? g.size.z : g.size.x;
        for (int y = 0; y < o.Y && y < g.size.y; y++)
        for (int u = 0; u < o.U; u++)
            if (const int was = o.Open[(size_t)u + (size_t)y * o.U]) mark(o.Side, u, y, 0, std::min(oT - 1, was / CutInfo::OpenUnit));
    }
}
