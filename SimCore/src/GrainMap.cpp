// Höhenkarte der Kieskörner und Erdkrümel (nur Bild): Ameisen klettern darüber statt hindurch. Beschreibung siehe SoilSdf.h.
#include "antsim/SoilSdf.h"
#include "antsim/SoilSystem.h"

namespace AntSim
{
    namespace
    {
        constexpr float None = -1e6f; // hier liegt kein Korn
    }

    void GrainMap::Set(const std::vector<GroundGrain>& list, const SoilSystem& soil)
    {
        grains = list;
        size = soil.Grid.size;
        tx = (size.x + Tile - 1) / Tile; tz = (size.z + Tile - 1) / Tile;
        next = 0;
        at.assign((size_t)(tx * tz), {});
        top.assign(grains.empty() ? 0 : (size_t)(4 * size.x * size.z), None);
        soft = top;
        ground.assign(grains.empty() ? 0 : (size_t)(size.x * size.z), 0);
        if (grains.empty()) return;
        const GridInfo& g = soil.Grid;
        for (int i = 0; i < (int)grains.size(); i++)
        {
            const float3 q = (grains[(size_t)i].center - g.origin) / g.cell;
            const float r = math::max(grains[(size_t)i].half, grains[(size_t)i].flat) / g.cell + 2.0f; // Rand: die geglättete Karte reicht weiter
            const int x0 = math::clamp((int)((q.x - r) / Tile), 0, tx - 1), x1 = math::clamp((int)((q.x + r) / Tile), 0, tx - 1);
            const int z0 = math::clamp((int)((q.z - r) / Tile), 0, tz - 1), z1 = math::clamp((int)((q.z + r) / Tile), 0, tz - 1);
            for (int z = z0; z <= z1; z++)
                for (int x = x0; x <= x1; x++) at[(size_t)(x + tx * z)].push_back(i);
        }
        for (int t = 0; t < tx * tz; t++) Build(soil, t);
    }

    void GrainMap::Update(const SoilSystem& soil)
    {
        if (grains.empty() || math::any(soil.Grid.size != size)) return;
        // je Bild vier Kacheln nachsehen, höchstens eine neu rechnen
        for (int k = 0; k < 4; k++)
        {
            const int t = next;
            next = (next + 1) % (tx * tz);
            if (at[(size_t)t].empty()) continue;
            bool changed = false;
            for (int i : at[(size_t)t])
            {
                const int c = grains[(size_t)i].column;
                if (ground[(size_t)c] != soil.HeightMap[c]) { changed = true; break; }
            }
            if (!changed) continue;
            // Körner am Rand liegen in mehreren Kacheln: alle, die von diesen Säulen abhängen
            const int cx = t % tx, cz = t / tx;
            for (int z = math::max(0, cz - 1); z <= math::min(tz - 1, cz + 1); z++)
                for (int x = math::max(0, cx - 1); x <= math::min(tx - 1, cx + 1); x++) Build(soil, x + tx * z);
            return;
        }
    }

    void GrainMap::Build(const SoilSystem& soil, int tile)
    {
        const GridInfo& g = soil.Grid;
        const int W = 2 * size.x, D = 2 * size.z;
        const int x0 = 2 * Tile * (tile % tx), z0 = 2 * Tile * (tile / tx);
        const int x1 = math::min(W, x0 + 2 * Tile), z1 = math::min(D, z0 + 2 * Tile);
        for (int z = z0 / 2; z < z1 / 2; z++)
            for (int x = x0 / 2; x < x1 / 2; x++) ground[(size_t)(x + size.x * z)] = soil.HeightMap[x + size.x * z];
        // mit Rand rechnen, damit die Glättung über Kacheln hinweg passt
        const int Pad = 2, w = x1 - x0 + 2 * Pad, d = z1 - z0 + 2 * Pad;
        tmp.assign((size_t)(w * d), None);
        for (int i : at[(size_t)tile])
        {
            const GroundGrain& q = grains[(size_t)i];
            // wie im Bild: sinkt mit dem Boden, verschwindet unter Aushub
            float dy = g.origin.y + (float)(soil.HeightMap[q.column] + 1) * g.cell - q.ground;
            if (dy > q.bury || dy < -8.0f * g.cell) continue;
            dy = math::min(dy, 0.0f);
            const float3 o = (q.center + float3(0, dy, 0) - g.origin) / g.cell;
            const float b = q.half / g.cell, a = q.flat / g.cell, r = math::max(a, b);
            const float ib = 1.0f / (b * b), e = 1.0f / (a * a) - ib;
            const float A = ib + e * q.up.y * q.up.y;
            for (int z = math::max(0, (int)(2.0f * (o.z - r)) - z0 + Pad); z <= math::min(d - 1, (int)(2.0f * (o.z + r)) - z0 + Pad); z++)
                for (int x = math::max(0, (int)(2.0f * (o.x - r)) - x0 + Pad); x <= math::min(w - 1, (int)(2.0f * (o.x + r)) - x0 + Pad); x++)
                {
                    const float rx = 0.5f * ((float)(x + x0 - Pad) + 0.5f) - o.x, rz = 0.5f * ((float)(z + z0 - Pad) + 0.5f) - o.z;
                    const float s = rx * q.up.x + rz * q.up.z;
                    const float B = e * s * q.up.y, C = ib * (rx * rx + rz * rz) + e * s * s - 1.0f, root = B * B - A * C;
                    if (root < 0.0f) continue;
                    float& h = tmp[(size_t)(x + w * z)];
                    h = math::max(h, o.y + (math::sqrt(root) - B) / A);
                }
        }
        auto Floor = [&](int x, int z) // sichtbarer Boden (Zellen) unter einem Kartenpunkt
        {
            const int cx = math::clamp(x / 2, 0, size.x - 1), cz = math::clamp(z / 2, 0, size.z - 1);
            return (float)soil.HeightMap[cx + size.x * cz] + 0.5f;
        };
        for (int z = z0; z < z1; z++)
            for (int x = x0; x < x1; x++)
            {
                const int k = x - x0 + Pad + w * (z - z0 + Pad);
                const float floor = Floor(x, z);
                top[(size_t)(x + W * z)] = tmp[(size_t)k] > None ? math::max(tmp[(size_t)k], floor) : None;
                // Rumpf: schmale Lücken zwischen Körnern überbrücken, Kanten runden
                float sum = 0.0f; int hit = 0;
                for (int dz = -Pad; dz <= Pad; dz++)
                    for (int dx = -Pad; dx <= Pad; dx++)
                    {
                        const float h = tmp[(size_t)(k + dx + w * dz)];
                        if (h > None) hit++;
                        sum += math::max(h, floor);
                    }
                const float mean = sum / (float)((2 * Pad + 1) * (2 * Pad + 1));
                soft[(size_t)(x + W * z)] = hit == 0 ? None : math::max(mean, tmp[(size_t)k] - 0.3f);
            }
    }

    bool GrainMap::Distance(float3 u, bool body, float& d, float3& normal) const
    {
        const float fx = 2.0f * u.x - 0.5f, fz = 2.0f * u.z - 0.5f;
        const int x = (int)fx, z = (int)fz, W = 2 * size.x;
        if (fx < 0.0f || fz < 0.0f || x >= W - 1 || z >= 2 * size.z - 1) return false;
        const float* p = (body ? soft.data() : top.data()) + x + W * z;
        float h[4] = { p[0], p[1], p[W], p[W + 1] };
        const float most = math::max(math::max(h[0], h[1]), math::max(h[2], h[3]));
        if (most <= None) return false;
        const int cx = (int)u.x, cz = (int)u.z;
        const float floor = (float)ground[(size_t)(cx + size.x * cz)] + 0.5f;
        if (u.y > most + 2.5f || u.y < floor - 1.0f) return false; // weit darüber, oder im Gang darunter
        for (float& v : h) v = math::max(v, floor);
        const float tx1 = fx - (float)x, tz1 = fz - (float)z;
        const float a = h[0] + (h[1] - h[0]) * tx1, b = h[2] + (h[3] - h[2]) * tx1;
        const float gx = 2.0f * ((h[1] - h[0]) + ((h[3] - h[2]) - (h[1] - h[0])) * tz1), gz = 2.0f * (b - a);
        const float inv = 1.0f / math::sqrt(1.0f + gx * gx + gz * gz);
        normal = float3(-gx * inv, inv, -gz * inv);
        d = (u.y - (a + (b - a) * tz1)) * inv;
        return true;
    }
}
