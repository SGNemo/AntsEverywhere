// Abstandsfeld passend zur sichtbaren Sand-Oberfläche. Beschreibung siehe SoilSdf.h.
#include "antsim/SoilSdf.h"
#include "antsim/SoilSystem.h"
#include <cstring>

namespace AntSim
{
    void SoilSdf::Init(const SoilSystem& soil)
    {
        Dispose();
        grid = soil.Grid;
        int n = grid.CellCount();
        dens = NativeArray<byte>(n);
        copy = NativeArray<byte>(n);
        for (int i = 0; i < n; i++) copy[i] = soil.Cells[i];
        Recompute(copy, int3::zero(), grid.size, tmpA, tmpB);
    }

    void SoilSdf::Dispose()
    {
        if (dens.IsCreated()) dens.Dispose();
        if (copy.IsCreated()) copy.Dispose();
        decos.clear(); decoAt.clear(); decoVersion = -1;
    }

    void SoilSdf::SetDecos(const std::vector<DecoBody>& list, int version)
    {
        if (version == decoVersion) return;
        decoVersion = version;
        decos = list;
        decoAt.assign(decos.empty() ? 0 : (size_t)(grid.size.x * grid.size.z), 0);
        std::vector<float> best(decoAt.size(), 1e9f);
        for (size_t k = 0; k < decos.size() && k < 255; k++)
        {
            const DecoField& f = *decos[k].field;
            const int cx = (int)decos[k].center.x, cz = (int)decos[k].center.z;
            for (int z = math::max(0, cz + f.z0); z < math::min(grid.size.z, cz + f.z0 + f.nz); z++)
                for (int x = math::max(0, cx + f.x0); x < math::min(grid.size.x, cx + f.x0 + f.nx); x++)
                {
                    // Überlappen sich zwei Kästen, zählt das Teil, das in dieser Säule näher am Boden liegt
                    const size_t c = (size_t)(x + grid.size.x * z);
                    float d = 1e8f; float3 nq;
                    if (!decos[k].Distance(float3((float)x + 0.5f, decos[k].center.y + 0.5f, (float)z + 0.5f), d, nq)) d = 1e8f;
                    if (d < best[c]) { best[c] = d; decoAt[c] = (byte)(k + 1); }
                }
        }
    }

    bool DecoBody::Distance(float3 u, float& d, float3& normal) const
    {
        const DecoField& f = *field;
        float3 q = u - center;
        q.y -= slope.x * q.x + slope.y * q.z;
        q = q - float3((float)f.x0, (float)f.y0, (float)f.z0);
        const float3 fl = math::floor(q);
        const int3 i = int3(fl);
        if (i.x < 0 || i.y < 0 || i.z < 0 || i.x >= f.nx - 1 || i.y >= f.ny - 1 || i.z >= f.nz - 1) return false;
        const float3 t = q - fl;
        const signed char* p = f.dist + i.x + f.nx * (i.z + f.nz * i.y);
        const int Z = f.nx, Y = f.nx * f.nz;
        const float a00 = (float)p[0], a10 = (float)p[1], a01 = (float)p[Z], a11 = (float)p[Z + 1];
        const float b00 = (float)p[Y], b10 = (float)p[Y + 1], b01 = (float)p[Y + Z], b11 = (float)p[Y + Z + 1];
        const float a0 = a00 + (a10 - a00) * t.x, a1 = a01 + (a11 - a01) * t.x, b0 = b00 + (b10 - b00) * t.x, b1 = b01 + (b11 - b01) * t.x;
        const float a = a0 + (a1 - a0) * t.z, b = b0 + (b1 - b0) * t.z;
        const float v = a + (b - a) * t.y;
        if (v >= 99.0f) return false;
        d = v * 0.025f;
        const float ga = (a10 - a00) + ((a11 - a01) - (a10 - a00)) * t.z, gb = (b10 - b00) + ((b11 - b01) - (b10 - b00)) * t.z;
        float3 g = float3(ga + (gb - ga) * t.y, b - a, (a1 - a0) + ((b1 - b0) - (a1 - a0)) * t.y);
        g.x -= slope.x * g.y; g.z -= slope.y * g.y;
        normal = math::normalizesafe(g, float3(0, 1, 0));
        return true;
    }

    void SoilSdf::Update(const SoilSystem& soil)
    {
        if (!dens.IsCreated() || math::any(soil.Grid.size != grid.size)) { Init(soil); return; }
        updatedChunks = 0;
        // Raster in 4-KB-Blöcken vergleichen (schnell, verpasst nichts; die Aktiv-/Dirty-Flags des
        // Bodens gehören anderen und werden zwischendurch gelöscht). Geänderte Zellen je Chunk als Kasten merken.
        int chunks = grid.ChunkCount();
        boxLo.assign((size_t)chunks, int3(1 << 30, 1 << 30, 1 << 30));
        boxHi.assign((size_t)chunks, int3(-1, -1, -1));
        const byte* live = &soil.Cells[0];
        byte* mine = &copy[0];
        int n = grid.CellCount();
        const int Block = 4096;
        bool any = false;
        // je Bild ein Achtel (reihum): höchstens 8 Bilder Verzug
        roundRobin = (roundRobin + 1) & 7;
        int from = (int)((long long)n * roundRobin / 8), to = (int)((long long)n * (roundRobin + 1) / 8);
        for (int at = from; at < to; at += Block)
        {
            int len = math::min(Block, to - at);
            if (std::memcmp(live + at, mine + at, (size_t)len) == 0) continue;
            for (int k = at; k < at + len; k++)
            {
                if (live[k] == mine[k]) continue;
                mine[k] = live[k];
                int x = k % grid.size.x, t = k / grid.size.x;
                int3 q = int3(x, t % grid.size.y, t / grid.size.y);
                int ci = grid.ChunkOf(q);
                boxLo[(size_t)ci] = math::min(boxLo[(size_t)ci], q);
                boxHi[(size_t)ci] = math::max(boxHi[(size_t)ci], q);
                any = true;
            }
        }
        if (!any) return;
        for (int ci = 0; ci < chunks; ci++)
        {
            if (boxHi[(size_t)ci].x < 0) continue;
            // Weichzeichnung reicht 1 Zelle weit: Nachbarn mitrechnen
            Recompute(copy, math::max(boxLo[(size_t)ci] - 1, int3::zero()), math::min(boxHi[(size_t)ci] + 2, grid.size), tmpA, tmpB);
            updatedChunks++;
        }
    }

    void SoilSdf::Recompute(const NativeArray<byte>& cells, int3 lo, int3 hi, std::vector<float>& a, std::vector<float>& b)
    {
        // Region lo..hi (ohne hi) plus 1 Zelle Rand für die Weichzeichnung
        int3 elo = lo - 1, ehi = hi + 1;
        int3 es = ehi - elo;
        size_t total = (size_t)es.x * es.y * es.z;
        a.resize(total);
        b.resize(total);
        auto E = [&](int x, int y, int z) { return (size_t)((x - elo.x) + es.x * ((y - elo.y) + es.y * (z - elo.z))); };
        // Raw wie SurfaceNetsJob::Raw: über dem Block Luft, sonst am Rand fortgesetzt (Glas)
        for (int z = elo.z; z < ehi.z; z++)
        for (int y = elo.y; y < ehi.y; y++)
        for (int x = elo.x; x < ehi.x; x++)
        {
            float v = 0.0f;
            if (y < grid.size.y)
            {
                int3 q = math::clamp(int3(x, y, z), int3::zero(), grid.size - 1);
                if (grid.Round()) q = grid.PullIn(q);
                if (grid.InGap(q.x) && !grid.InTube(q)) q.x = math::clamp(q.x, grid.WallLo(q.x), grid.WallHi(q.x) - 1);
                v = cells[grid.Index(q)] == CellType::Air ? 0.0f : 1.0f;
            }
            a[E(x, y, z)] = v;
        }
        // Gewichte 1 / ½ / ¼ / ⅛ = Produkt je Achse (1 oder ½): drei 1-D-Durchläufe [½ 1 ½]
        for (int z = elo.z; z < ehi.z; z++)
        for (int y = elo.y; y < ehi.y; y++)
        for (int x = elo.x + 1; x < ehi.x - 1; x++)
            b[E(x, y, z)] = 0.5f * a[E(x - 1, y, z)] + a[E(x, y, z)] + 0.5f * a[E(x + 1, y, z)];
        for (int z = elo.z; z < ehi.z; z++)
        for (int y = elo.y + 1; y < ehi.y - 1; y++)
        for (int x = elo.x + 1; x < ehi.x - 1; x++)
            a[E(x, y, z)] = 0.5f * b[E(x, y - 1, z)] + b[E(x, y, z)] + 0.5f * b[E(x, y + 1, z)];
        for (int z = elo.z + 1; z < ehi.z - 1; z++)
        for (int y = elo.y + 1; y < ehi.y - 1; y++)
        for (int x = elo.x + 1; x < ehi.x - 1; x++)
            b[E(x, y, z)] = 0.5f * a[E(x, y, z - 1)] + a[E(x, y, z)] + 0.5f * a[E(x, y, z + 1)];
        for (int z = lo.z; z < hi.z; z++)
        for (int y = lo.y; y < hi.y; y++)
        for (int x = lo.x; x < hi.x; x++)
        {
            int idx = grid.Index(x, y, z);
            float blur = b[E(x, y, z)] / 8.0f;
            float d = cells[idx] != CellType::Air ? 0.5f + 0.5f * blur : 0.5f * blur;
            dens[idx] = (byte)math::clamp((int)(d * 255.0f + 0.5f), 0, 255);
        }
    }

    float SoilSdf::Density(float3 p, float3& grad) const
    {
        float3 u = (p - grid.origin) / grid.cell - 0.5f;
        float3 fl = math::floor(u);
        int3 i0 = int3(fl);
        float3 f = u - fl;
        float c[8];
        for (int k = 0; k < 8; k++)
        {
            int3 q = i0 + int3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
            if (q.y >= grid.size.y) { c[k] = 0.0f; continue; }
            q = math::clamp(q, int3::zero(), grid.size - 1);
            if (grid.Round()) q = grid.PullIn(q);
            c[k] = dens[grid.Index(q)] * (1.0f / 255.0f);
        }
        float x0 = c[0] + (c[1] - c[0]) * f.x, x1 = c[2] + (c[3] - c[2]) * f.x;
        float x2 = c[4] + (c[5] - c[4]) * f.x, x3 = c[6] + (c[7] - c[6]) * f.x;
        float y0 = x0 + (x1 - x0) * f.y, y1 = x2 + (x3 - x2) * f.y;
        float rho = y0 + (y1 - y0) * f.z;
        // Gradient der trilinearen Funktion (je Zelle)
        float dx0 = (c[1] - c[0]) + ((c[3] - c[2]) - (c[1] - c[0])) * f.y;
        float dx1 = (c[5] - c[4]) + ((c[7] - c[6]) - (c[5] - c[4])) * f.y;
        float gx = dx0 + (dx1 - dx0) * f.z;
        float gy = (x1 - x0) + ((x3 - x2) - (x1 - x0)) * f.z;
        float gz = y1 - y0;
        grad = float3(gx, gy, gz);
        return rho;
    }

    float SolidShape::Distance(float3 u, float3& normal) const
    {
        const float d = Ring(u, normal);
        if (skirt <= 0.0f) return d;
        // Schulter des Steins: Höhe je Abstand von der Achse, gemessen an SM_Schale_* (Tools/Deko/backen.py). Ohne sie
        // stehen Trinkende bis 0,9 mm tief im gezeichneten Stein, Hüften und Fühlerschaft sind dann verdeckt (PC-Runde 23).
        const float2 rel = float2(u.x, u.z) - center;
        const float r = math::length(rel), t = (r - outer) / skirt;
        if (t <= 0.0f || t > 1.3f) return d;
        const float slope = -(0.6f + 0.8f * t) / skirt, flat = 1.0f / math::sqrt(1.0f + slope * slope);
        const float shoulder = (u.y - (top - t * (0.6f + 0.4f * t))) * flat;
        if (shoulder >= d) return d;
        normal = float3(-slope * rel.x / r, 1.0f, -slope * rel.y / r) * flat;
        return shoulder;
    }

    float SolidShape::Ring(float3 u, float3& normal) const
    {
        const float round = 0.3f;
        float2 rel = float2(u.x, u.z) - center;
        float r = math::length(rel);
        float dx = r - outer, sx = 1.0f;
        if (inner > 0.0f && inner - r > dx) { dx = inner - r; sx = -1.0f; }
        float dy = u.y - top, sy = 1.0f;
        if (bottom - u.y > dy) { dy = bottom - u.y; sy = -1.0f; }
        dx += round; dy += round;
        float ox = math::max(dx, 0.0f), oy = math::max(dy, 0.0f);
        float out = math::sqrt(ox * ox + oy * oy);
        float nx = 0.0f, ny = 0.0f;
        if (out > 1e-5f) { nx = ox / out; ny = oy / out; }
        else if (dx > dy) nx = 1.0f;
        else ny = 1.0f;
        float2 axis = r > 1e-5f ? rel / r : float2(1.0f, 0.0f);
        normal = float3(axis.x * nx * sx, ny * sy, axis.y * nx * sx);
        return out + math::min(math::max(dx, dy), 0.0f) - round;
    }

    bool SoilSdf::NearDish(float3 p) const
    {
        const float x = (p.x - grid.origin.x) / grid.cell, z = (p.z - grid.origin.z) / grid.cell;
        for (const SolidShape& q : shapes)
        {
            const float dx = x - q.center.x, dz = z - q.center.y, most = q.inner + 5.0f;
            if (q.inner > 0.0f && dx * dx + dz * dz < most * most) return true;
        }
        return false;
    }

    float3 SoilSdf::KeepDry(float3 p, float margin) const
    {
        const float c = grid.cell;
        const float3 u = (p - grid.origin) / c;
        for (const SolidShape& q : shapes)
        {
            if (q.inner <= 0.0f || u.y > q.top + 3.0f || u.y < q.bottom) continue;
            const float2 rel = float2(u.x, u.z) - q.center;
            const float least = q.inner * WetEdge + margin / c, r2 = math::dot(rel, rel);
            if (r2 >= least * least) continue;
            const float r = math::sqrt(r2);
            const float2 axis = r > 1e-4f ? rel / r : float2(1.0f, 0.0f);
            p.x += axis.x * (least - r) * c;
            p.z += axis.y * (least - r) * c;
        }
        return p;
    }

    float3 SoilSdf::AlongEdge(float3 p, float3 push, float margin) const
    {
        const float c = grid.cell;
        const float3 u = (p - grid.origin) / c;
        for (const SolidShape& q : shapes)
        {
            if (q.inner <= 0.0f || u.y > q.top + 3.0f || u.y < q.bottom) continue;
            const float2 rel = float2(u.x, u.z) - q.center;
            const float r = math::length(rel), least = q.inner * WetEdge + margin / c;
            if (r < 1e-4f || r > least + 1.0f) continue;
            const float2 axis = rel / r;
            const float in = -(push.x * axis.x + push.z * axis.y), over = in - math::max(0.0f, r - least) * c;
            if (over <= 0.0f) continue;
            const float2 side(-axis.y, axis.x);
            const float turn = push.x * side.x + push.z * side.y < 0.0f ? -over : over;
            push.x += axis.x * over + side.x * turn;
            push.z += axis.y * over + side.y * turn;
        }
        return push;
    }

    float SoilSdf::Distance(float3 p, float3& normal, bool body) const
    {
        float c = grid.cell;
        float3 g;
        float rho = Density(p, g);
        float gl = math::length(g);
        float d;
        if (gl < 0.04f)
        {
            // weit weg von der Fläche: in der Luft "frei", im Sand "drin"
            normal = float3(0, 1, 0);
            d = rho < 0.5f ? 2.5f * c : -1.0f * c;
        }
        else
        {
            normal = -g / gl;
            d = math::clamp((0.5f - rho) / gl * c, -2.5f * c, 2.5f * c);
        }
        if (!shapes.empty())
        {
            float3 u = (p - grid.origin) / c;
            for (const SolidShape& q : shapes)
            {
                float far2 = q.outer + math::max(2.5f, 1.3f * q.skirt);
                float2 rel = float2(u.x, u.z) - q.center;
                if (math::dot(rel, rel) > far2 * far2 || u.y > q.top + 2.5f || u.y < q.bottom - 2.5f) continue;
                float3 nq;
                float dq = q.Distance(u, nq) * c;
                if (dq < d) { d = dq; normal = nq; }
            }
        }
        if (!decoAt.empty())
        {
            const float3 u = (p - grid.origin) / c;
            const int x = (int)u.x, z = (int)u.z;
            if (u.x >= 0.0f && u.z >= 0.0f && x < grid.size.x && z < grid.size.z)
                if (const int k = decoAt[(size_t)(x + grid.size.x * z)])
                {
                    float dq; float3 nq;
                    if (decos[(size_t)(k - 1)].Distance(u, dq, nq) && dq * c < d) { d = dq * c; normal = nq; }
                }
        }
        if (!grainMap.Empty())
        {
            float dq; float3 nq;
            if (grainMap.Distance((p - grid.origin) / c, body, dq, nq) && dq * c < d) { d = dq * c; normal = nq; }
        }
        // Glasscheiben (Seiten und Boden; oben offen)
        float3 lo = grid.origin, hi = grid.origin + float3(grid.size) * c;
        float w;
        if (grid.Round())
        {
            // Glaszylinder: Abstand zur gewölbten Wand; angesteckt ist sie an der Schlauchöffnung offen
            float2 at = float2(p.x - lo.x, p.z - lo.z) / c - 0.5f;
            float2 axis = grid.Axis(at.x), rel = at - axis;
            float len = math::length(rel);
            w = (grid.roundR - len) * c;
            float3 in = len > 1e-4f ? float3(-rel.x / len, 0.0f, -rel.y / len) : float3(1, 0, 0);
            if (grid.Connected())
            {
                float2 t = float2((p.y - lo.y) / c, at.y + 0.5f) - float2((float)grid.tubeY + 0.5f, (float)grid.tubeZ + 0.5f);
                float tl = math::length(t), r = (float)grid.tubeR + 0.5f;
                bool facing = axis.x < (float)grid.gapLo ? rel.x > 0.0f : rel.x < 0.0f; // zur Seite des Schlauchs hin
                if (tl < r && facing)
                {
                    if (w > 0.0f) w = 1e9f; // vor der Öffnung
                    else { w = (r - tl) * c; in = tl > 1e-5f ? float3(0.0f, -t.x / tl, -t.y / tl) : float3(0, 1, 0); }
                }
            }
            if (w < d) { d = w; normal = in; }
            w = p.y - lo.y; if (w < d) { d = w; normal = float3(0, 1, 0); }
            return d;
        }
        if (grid.Connected())
        {
            // Zwei Gläser mit Schlauch: es zählen die Wände des Terrariums, in dem p liegt, im Schlauch seine runde Wand
            float gx = (p.x - grid.origin.x) / c, r = ((float)grid.tubeR + 0.5f) * c;
            float2 rel = float2(p.y - grid.origin.y, p.z - grid.origin.z) - float2((float)grid.tubeY + 0.5f, (float)grid.tubeZ + 0.5f) * c;
            float len = math::length(rel);
            bool open = len < r; // vor oder in der Öffnung
            int zone = grid.Zone(gx);
            if (zone == 1 && open)
            {
                w = r - len;
                if (w < d) { d = w; normal = len > 1e-5f ? float3(0.0f, -rel.x / len, -rel.y / len) : float3(0, 1, 0); }
                return d;
            }
            if (gx < 0.5f * (float)(grid.gapLo + grid.gapHi)) { hi.x = open ? hi.x : grid.origin.x + (float)grid.gapLo * c; }
            else lo.x = open ? lo.x : grid.origin.x + (float)grid.gapHi * c;
        }
        w = p.x - lo.x; if (w < d) { d = w; normal = float3(1, 0, 0); }
        w = hi.x - p.x; if (w < d) { d = w; normal = float3(-1, 0, 0); }
        w = p.z - lo.z; if (w < d) { d = w; normal = float3(0, 0, 1); }
        w = hi.z - p.z; if (w < d) { d = w; normal = float3(0, 0, -1); }
        w = p.y - lo.y; if (w < d) { d = w; normal = float3(0, 1, 0); }
        return d;
    }
}
