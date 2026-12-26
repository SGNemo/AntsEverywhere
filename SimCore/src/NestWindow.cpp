#include "antsim/NestWindow.h"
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
                           const NativeArray<ushort>& distOut, int side, float steep, float amount, const std::vector<float>* relief)
    {
        Side = side;
        const bool across = side == 0 || side == 2;
        U = across ? g.size.x : g.size.z;
        Y = g.size.y;
        const int T = across ? g.size.z : g.size.x;
        Lowest = Y; NestColumns = 0;
        const size_t n = (size_t)U * Y;
        Open.assign(n, 0);
        if (amount <= 0.0f || side > 3) return;

        // Vorderste Nestzelle je Spalte und wie weit es dahinter frei ist. DistOut: nur Luft, die mit draußen verbunden ist.
        std::vector<float> depth(n, 0.0f), lid(n, 1e9f), cone(n, -1e9f);
        std::vector<char> nest(n, 0);
        auto isNest = [&](int3 p)
        {
            const int i = g.Index(p);
            return cells[i] == CellType::Air && distOut[i] < 60000 && p.y < initialHeight[p.x + g.size.x * p.z] - 1;
        };
        for (int y = 0; y < Y; y++)
        for (int u = 0; u < U; u++)
        {
            int d = 0;
            while (d < T && !isNest(CellAt(side, g.size, u, y, d))) d++;
            if (d == T) continue;
            int e = d;
            while (e < T && isNest(CellAt(side, g.size, u, y, e))) e++;
            const float free = std::min(8.0f, 0.5f * (e - d));
            const size_t i = (size_t)u + (size_t)y * U;
            nest[i] = 1; NestColumns++; Lowest = std::min(Lowest, y);
            cone[i] = d + 0.7f * free + 3.0f * steep;
            for (int b = -5; b <= 5; b++)
            for (int a = -5; a <= 5; a++)
            {
                const int uu = u + a, yy = y + b;
                const float r = std::sqrt((float)(a * a + b * b));
                if (uu < 0 || yy < 0 || uu >= U || yy >= Y || r > 5.0f) continue;
                // Der Boden bleibt als Kante stehen, Decke und Seiten weichen weiter zurück: so sieht man hinein
                const float back = r < 0.5f ? 1.0f + free : b > 0 ? 1.0f * free + 0.35f * r : b == 0 ? 0.5f * free + 0.5f * r : 0.4f * r;
                float& l = lid[(size_t)uu + (size_t)yy * U];
                l = std::min(l, d + back);
            }
        }
        if (NestColumns == 0) return;
        // Liegt das Nest tief in der Erde, würde der Trichter mit 45° fast die ganze Scheibe aufreißen: dann steiler
        float deepest = 0.0f;
        for (size_t i = 0; i < n; i++) deepest = std::max(deepest, cone[i]);
        const float wall = std::min(std::max(steep, deepest / 48.0f), 2.4f);

        // Trichter: größte Tiefe, die um steep je Zelle Abstand abnimmt. Zwei Durchläufe, die sich die Quellspalte merken
        // und den geraden Abstand zu ihr nehmen: sonst wird der Rand ein Vieleck. Verzogen gemessen, damit er ausfranst.
        std::vector<int> from(n, -1);
        std::vector<float> wu(n), wy(n);
        for (int y = 0; y < Y; y++)
        for (int u = 0; u < U; u++)
        {
            const size_t i = (size_t)u + (size_t)y * U;
            wu[i] = u + 16.0f * (Soft(u / 21.0f + 9.0f, y / 21.0f) - 0.5f) + 7.0f * (Soft(u / 8.0f, y / 8.0f + 40.0f) - 0.5f);
            wy[i] = y + 16.0f * (Soft(u / 21.0f, y / 21.0f + 70.0f) - 0.5f) + 7.0f * (Soft(u / 8.0f + 60.0f, y / 8.0f) - 0.5f);
            if (nest[i]) from[i] = (int)i;
        }
        const std::vector<float> source = cone;
        auto pull = [&](int u, int y, int du, int dy)
        {
            const int a = u + du, b = y + dy;
            if (a < 0 || b < 0 || a >= U || b >= Y) return;
            const int f = from[(size_t)a + (size_t)b * U];
            if (f < 0) return;
            const size_t i = (size_t)u + (size_t)y * U;
            float x = wu[i] - wu[(size_t)f], z = wy[i] - wy[(size_t)f];
            if (z < 0.0f) z *= 1.5f;        // nach unten kürzer: dort ist nichts mehr zu sehen
            const float v = source[(size_t)f] - wall * std::sqrt(x * x + z * z);
            if (v > cone[i]) { cone[i] = v; from[i] = f; }
        };
        for (int y = 0; y < Y; y++)
        {
            for (int u = 0; u < U; u++) { pull(u, y, -1, 0); pull(u, y, 0, -1); pull(u, y, -1, -1); pull(u, y, 1, -1); }
            for (int u = U - 1; u >= 0; u--) pull(u, y, 1, 0);
        }
        for (int y = Y - 1; y >= 0; y--)
        {
            for (int u = U - 1; u >= 0; u--) { pull(u, y, 1, 0); pull(u, y, 0, 1); pull(u, y, 1, 1); pull(u, y, -1, 1); }
            for (int u = 0; u < U; u++) pull(u, y, -1, 0);
        }
        // Grube statt Trichter: Wer ein Nest freilegt, sticht davor eine Wand ab. Rings um das Nest liegt darum eine Fläche in der
        // Tiefe seiner vorderen Räume, die zur Kamera zeigt; dahinter liegende Räume bekommen flache Nischen. Vom Trichter sah man
        // fast nur schräge Wände, auf denen die Erde wie gebürstetes Fell wirkte (PC-Runde 23).
        {
            constexpr float Soften = 9.0f;                 // weiches Minimum: vordere Räume zählen mehr (Zellen)
            const int R = 40;                              // so weit wirkt eine Nestspalte auf die Tiefe der Wand
            std::vector<float> sum(n, 0.0f), weight(n, 0.0f), tmp(n);
            for (size_t i = 0; i < n; i++) if (nest[i]) { weight[i] = 1.0f; sum[i] = std::exp(-(source[i] - 0.5f * deepest) / Soften); }
            auto blur = [&](std::vector<float>& v)
            {
                // zweimal Kasten je Richtung = weiche Glocke
                for (int pass = 0; pass < 2; pass++)
                {
                    const int r = R / 2;
                    for (int y = 0; y < Y; y++)
                    {
                        const float* q = v.data() + (size_t)y * U; double s = 0.0;
                        for (int u = 0; u < std::min(U, r); u++) s += q[u];
                        for (int u = 0; u < U; u++) { if (u + r < U) s += q[u + r]; if (u - r - 1 >= 0) s -= q[u - r - 1]; tmp[(size_t)u + (size_t)y * U] = (float)std::max(s, 0.0); }
                    }
                    for (int u = 0; u < U; u++)
                    {
                        double s = 0.0;
                        for (int y = 0; y < std::min(Y, r); y++) s += tmp[(size_t)u + (size_t)y * U];
                        for (int y = 0; y < Y; y++) { if (y + r < Y) s += tmp[(size_t)u + (size_t)(y + r) * U]; if (y - r - 1 >= 0) s -= tmp[(size_t)u + (size_t)(y - r - 1) * U]; v[(size_t)u + (size_t)y * U] = (float)std::max(s, 0.0); }
                    }
                }
            };
            blur(sum); blur(weight);
            // Abstand zur nächsten Nestspalte, verzogen gemessen: der Rand der Grube ist unregelmäßig
            std::vector<int> near(n, -1);
            std::vector<float> gone(n, 1e9f);
            for (size_t i = 0; i < n; i++) if (nest[i]) { near[i] = (int)i; gone[i] = 0.0f; }
            auto step = [&](int u, int y, int du, int dy)
            {
                const int a = u + du, b = y + dy;
                if (a < 0 || b < 0 || a >= U || b >= Y) return;
                const int f = near[(size_t)a + (size_t)b * U];
                if (f < 0) return;
                const size_t i = (size_t)u + (size_t)y * U;
                const float x = wu[i] - wu[(size_t)f], z = wy[i] - wy[(size_t)f], v = std::sqrt(x * x + z * z);
                if (v < gone[i]) { gone[i] = v; near[i] = f; }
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
            // Nach oben läuft die Wand schräg aus: Unterhöhlt bliebe von der Erde darüber nur eine dünne Haut mit Löchern
            std::vector<float> under(n, 0.0f);
            const int D = (int)deepest + 1;
            for (int u = 0; u < U; u++)
            {
                float allowed = 1e9f;                      // höchstes y, das bis zur Tiefe d weggelassen werden darf
                int top = Y - 1;
                for (int d = 0; d <= D; d++)
                {
                    const int3 q = CellAt(side, g.size, u, 0, d);
                    if (!g.InBounds(q)) break;
                    allowed = std::min(allowed, (float)initialHeight[q.x + g.size.x * q.z] - 5.0f - 0.75f * d);
                    for (; top >= 0 && top > allowed; top--) under[(size_t)u + (size_t)top * U] = (float)d;
                }
                for (; top >= 0; top--) under[(size_t)u + (size_t)top * U] = (float)D;
            }
            for (size_t i = 0; i < n; i++)
            {
                if (near[i] < 0) continue;
                const float mean = weight[i] > 0.5f && sum[i] > 1e-12f ? 0.5f * deepest - Soften * std::log(sum[i] / weight[i]) : source[(size_t)near[i]];
                // Vor den Seitenscheiben läuft sie früh und wellig aus, sonst steht dort eine gerade Kante
                const int u = (int)(i % U), y = (int)(i / U);
                const float brim = 1.5f * (std::min(u, U - 1 - u) - 6.0f - 26.0f * Soft(u / 40.0f + 60.0f, y / 24.0f + 5.0f) - 7.0f * Soft(u / 9.0f + 30.0f, y / 9.0f));
                const float pit = std::min(std::min(mean, deepest) - 3.0f * std::max(0.0f, gone[i] - 16.0f - 18.0f * Soft(i % U / 26.0f + 20.0f, i / U / 26.0f + 11.0f)), std::min(under[i], brim));
                if (pit > cone[i]) { cone[i] = pit; from[i] = near[i]; }
                if (!nest[i]) cone[i] = std::min(cone[i], std::max(0.0f, brim) + 4.0f * std::max(0.0f, 24.0f - gone[i]));
            }
        }
        for (size_t i = 0; i < n; i++) depth[i] = std::min(std::max(0.0f, cone[i]), lid[i]);

        // Höhe der Erde an der Scheibe, geglättet: ihre ganzen Zellen ergaben unter der Grassode senkrechte Rillen (PC-Runde 22)
        std::vector<float> rim(U);
        for (int u = 0; u < U; u++)
        {
            float sum = 0.0f, weight = 0.0f;
            for (int a = std::max(0, u - 9); a <= std::min(U - 1, u + 9); a++)
            {
                const int3 front = CellAt(side, g.size, a, 0, 0);
                const float q = 10.0f - std::abs((float)(a - u));
                sum += q * initialHeight[front.x + g.size.x * front.z]; weight += q;
            }
            rim[u] = sum / weight;
        }

        for (int y = 0; y < Y; y++)
        for (int u = 0; u < U; u++)
        {
            const size_t i = (size_t)u + (size_t)y * U;
            float e = depth[i];
            if (!nest[i])
            {
                float sum = 0.0f; int k = 0;
                for (int b = std::max(0, y - 2); b <= std::min(Y - 1, y + 2); b++)
                for (int a = std::max(0, u - 2); a <= std::min(U - 1, u + 2); a++) { sum += depth[(size_t)a + (size_t)b * U]; k++; }
                e = sum / k;
                if (e >= 0.5f)
                {
                    // Bruchfläche aus Brocken und Krümeln, die verschieden weit vorstehen: verdeckt auch die Stufen der Zellen.
                    // Am Rand laufen sie flach aus, dicht am Nest (lid) stehen sie kaum vor, damit die Kammer frei bleibt.
                    const float x = wu[i], z = wy[i];
                    const float r = 6.0f * Clod(x, z, 12.0f, 3) + 3.5f * Clod(x, z, 5.5f, 17) + 2.0f * Clod((float)u, (float)y, 2.6f, 29) + 0.8f * Dice(u, y) - 5.0f;
                    const float weight = (lid[i] < 1e8f ? 0.4f : 1.0f) * std::min(1.0f, e / 14.0f);
                    const bool scan = relief && relief->size() == n;
                    // Mit dem Scan kommen Steine, Klumpen und Risse aus ihm, das Rauschen raut nur noch auf
                    const float out = scan ? (*relief)[i] + 0.3f * std::max(r, -2.5f) : std::max(r, -2.5f);
                    e = std::min(std::max(0.0f, e - out * weight), std::max(e, lid[i])); // Fugen höchstens 2,5 Zellen tief
                }
            }
            // Grassode: dicht unter der Oberfläche bleibt die Erde vorn stehen (etwa 5 bis 9 mm, unten ausgefranst),
            // sonst schweben die Halme an der Scheibe über der Öffnung. Darunter weicht die Fläche schräg zurück.
            // Das Ausfransen gilt nur der Kante: weiter innen vergeht es, sonst zieht es sich als senkrechte Rillen in die Tiefe.
            auto edge = [](float in, float rough, float mean, float fade) { return in - mean - (rough - mean) * std::exp(-std::max(in, 0.0f) / fade); };
            const float below = edge(rim[u] - y - 3.5f, 4.0f * Soft(u / 9.0f + 200.0f, y / 14.0f) + 3.0f * Soft(u / 3.1f + 300.0f, y / 3.1f), 3.5f, 6.0f);
            e = std::min(e, std::max(0.0f, below) * (2.4f + 1.6f * Soft(u / 23.0f + 250.0f, y / 12.0f)) - (5.0f * Clod((float)u, (float)y, 6.5f, 41) + 2.5f * Clod((float)u, (float)y, 2.9f, 53)) * math::clamp(below / 6.0f, 0.0f, 1.0f));
            e = std::max(e, 0.0f);
            // Auch links und rechts bleibt ein Streifen stehen: sonst reicht die Öffnung bis ins Seitenglas und man sieht hindurch
            const float beside = edge(std::min(u, U - 1 - u) - 2.0f, 11.0f * Soft(u / 9.0f + 400.0f, y / 13.0f) + 3.0f * Soft(u / 3.1f + 500.0f, y / 3.1f), 7.0f, 16.0f);
            // Nur dicht vor Kammern darf er tiefer weichen, damit er keine verdeckt
            const float away = from[i] < 0 ? 1e3f : (source[(size_t)from[i]] - cone[i]) / wall;
            e = std::min(e, std::max(0.0f, beside) * (1.3f + 0.35f * std::max(0.0f, 14.0f - away)));
            Open[i] = (short)std::min(std::min(T, 500) * CutInfo::OpenUnit, (int)(e * std::min(1.0f, amount) * CutInfo::OpenUnit + 0.5f));
        }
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
