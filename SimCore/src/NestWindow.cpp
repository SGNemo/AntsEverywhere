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
                           const NativeArray<ushort>& distOut, int side, float steep, float amount)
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
                const float back = r < 0.5f ? 1.0f + free : b > 0 ? 0.8f * free + 0.5f * r : b == 0 ? 0.5f * free + 0.5f * r : 0.4f * r;
                float& l = lid[(size_t)uu + (size_t)yy * U];
                l = std::min(l, d + back);
            }
        }
        if (NestColumns == 0) return;

        // Trichter: größte Tiefe, die um steep je Zelle Abstand abnimmt (zwei Durchläufe statt jeder mit jedem)
        const float s1 = steep, s2 = steep * 1.41421356f;
        auto pull = [&](int u, int y, int du, int dy, float s)
        {
            const int a = u + du, b = y + dy;
            if (a < 0 || b < 0 || a >= U || b >= Y) return;
            float& c = cone[(size_t)u + (size_t)y * U];
            c = std::max(c, cone[(size_t)a + (size_t)b * U] - s);
        };
        for (int y = 0; y < Y; y++)
        for (int u = 0; u < U; u++) { pull(u, y, -1, 0, s1); pull(u, y, 0, -1, s1); pull(u, y, -1, -1, s2); pull(u, y, 1, -1, s2); }
        for (int y = Y - 1; y >= 0; y--)
        for (int u = U - 1; u >= 0; u--) { pull(u, y, 1, 0, s1); pull(u, y, 0, 1, s1); pull(u, y, 1, 1, s2); pull(u, y, -1, 1, s2); }
        for (size_t i = 0; i < n; i++) depth[i] = std::min(std::max(0.0f, cone[i]), lid[i]);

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
                    // Bruchkante statt Treppenstufen: weiches Rauschen in zwei Größen und je Zelle ein Zufallsrest
                    const float r = 5.0f * (Soft(u / 9.0f, y / 9.0f) - 0.5f) + 2.6f * (Soft(u / 3.5f + 50.0f, y / 3.5f) - 0.5f) + (Dice(u, y) - 0.5f);
                    e = std::min(std::max(0.0f, e + r * std::min(1.0f, e / 12.0f)), std::max(e, lid[i]));
                }
            }
            Open[i] = (short)std::min(T, (int)(e * std::min(1.0f, amount) + 0.5f));
        }
    }

    void NestWindow::MarkChanged(const NestWindow& o, const GridInfo& g, NativeArray<byte> dirty) const
    {
        const bool all = o.Side != Side || o.U != U || o.Y != Y || o.Open.size() != Open.size();
        const bool across = Side == 0 || Side == 2;
        constexpr int CS = GridInfo::ChunkSize, M = 2;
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
            if (now != was) mark(Side, u, y, std::min(T - 1, std::min(now, was)), std::min(T - 1, std::max(now, was)));
        }
        if (!all || o.Open.empty()) return;
        const int oT = o.Side == 0 || o.Side == 2 ? g.size.z : g.size.x;
        for (int y = 0; y < o.Y && y < g.size.y; y++)
        for (int u = 0; u < o.U; u++)
            if (const int was = o.Open[(size_t)u + (size_t)y * o.U]) mark(o.Side, u, y, 0, std::min(oT - 1, was));
    }
}
