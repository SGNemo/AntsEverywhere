// Nest beim Vorspulen mitwachsen lassen (siehe NestGrowth.h).
#include "antsim/NestGrowth.h"
#include "antsim/SimWorld.h"
#include "antsim/AntJobs.h"
#include "antsim/AntNestJobs.h"
#include <vector>

namespace AntSim
{
    int NestGrowth::Volume(const SimWorld& w)
    {
        // wie NestVolumeJob: Luft unter der ursprünglichen Oberfläche, die obersten 2 mm zählen nicht
        const GridInfo& g = w.Soil.Grid;
        int n = 0;
        for (int z = 0; z < g.size.z; z++)
        for (int x = 0; x < g.size.x; x++)
        {
            int top = math::min(w.Soil.InitialHeight[x + g.size.x * z] - 2, g.size.y);
            for (int y = 0; y < top; y++) if (w.Soil.Cells[g.Index(x, y, z)] == CellType::Air) n++;
        }
        return n;
    }

    bool NestGrowth::CanDig(const SimWorld& w, int3 q)
    {
        const GridInfo& g = w.Soil.Grid;
        if (!g.InBounds(q) || q.y < 3) return false;
        if (q.y > w.Soil.InitialHeight[g.Column(q)] - 3) return false;            // Decke unter der Oberfläche bleibt
        byte t = w.Soil.Cells[g.Index(q)];
        return t != CellType::Solid && !w.Soil.InWetZone(q);
    }

    bool NestGrowth::Take(SimWorld& w, int3 q)
    {
        if (!CanDig(w, q)) return false;
        const GridInfo& g = w.Soil.Grid;
        int i = g.Index(q);
        if (w.Soil.Cells[i] == CellType::Air) return false;
        float m = 0.0f;
        SoilEdit e = w.Soil.Edit();
        if (!e.TakeGrain(i, m)) return false;
        Dug++;
        return true;
    }

    bool NestGrowth::Spoil(SimWorld& w, float moisture, Random& rng)
    {
        // Aushub: Ring um den Eingang, 20 bis 55 mm entfernt; das Korn rollt, bis es flacher als 45° liegt
        const GridInfo& g = w.Soil.Grid;
        int3 e = w.Ants.NestEntrance;
        SoilEdit edit = w.Soil.Edit();
        for (int tries = 0; tries < 80; tries++)
        {
            float ang = rng.NextFloat(0.0f, 2.0f * math::PI_F);
            float u = 0.5f * (rng.NextFloat() + rng.NextFloat());
            // ungleichmäßig: bevorzugte Richtungen je Nest, sonst entstünde ein glatter Kringel
            float lob = 0.55f + 0.25f * math::sin(2.0f * ang + spoilPhase) + 0.2f * math::sin(3.0f * ang + 2.3f * spoilPhase);
            if (rng.NextFloat() > 0.15f + 0.85f * lob) continue;
            float r = 20.0f + (35.0f + (float)tries) * u, sn, cs;
            math::sincos(ang, sn, cs);
            int x = e.x + (int)math::round(cs * r), z = e.z + (int)math::round(sn * r);
            if (x < 1 || z < 1 || x >= g.size.x - 1 || z >= g.size.z - 1 || g.InGap(x)) continue;
            auto top = [&](int cx, int cz) // unterste freie Zelle über dem Boden, -1 = Gegenstand oder kein Platz
            {
                int y = g.size.y - 1;
                if (w.Soil.Cells[g.Index(cx, y, cz)] != CellType::Air) return -1;
                while (y > 0 && w.Soil.Cells[g.Index(cx, y - 1, cz)] == CellType::Air) y--;
                if (y == 0 || y >= g.size.y - 2 || w.Soil.Cells[g.Index(cx, y - 1, cz)] == CellType::Solid) return -1;
                return y;
            };
            int y = top(x, z);
            if (y < 0) continue;
            for (int roll = 0; roll < 30; roll++)
            {
                int bx = x, bz = z, by = y;
                for (int d = 0; d < 4; d++)
                {
                    int nx = x + (d == 0 ? 1 : d == 1 ? -1 : 0), nz = z + (d == 2 ? 1 : d == 3 ? -1 : 0);
                    if (nx < 1 || nz < 1 || nx >= g.size.x - 1 || nz >= g.size.z - 1 || g.InGap(nx)) continue;
                    int ny = top(nx, nz);
                    if (ny >= 0 && ny < y - 1 && ny < by) { bx = nx; bz = nz; by = ny; }
                }
                if (by == y) break;
                x = bx; z = bz; y = by;
            }
            // nicht in einen Schacht oder dicht an den Eingang
            if (y < w.Soil.InitialHeight[x + g.size.x * z] - 3 || math::length(float2((float)(x - e.x), (float)(z - e.z))) < 14.0f) continue;
            if (edit.PlaceGrain(g.Index(x, y, z), moisture)) { Placed++; return true; }
        }
        return false;
    }

    int NestGrowth::DigRoom(SimWorld& w, int k)
    {
        const GridInfo& g = w.Soil.Grid;
        int3 lo, hi;
        float4 ch = w.Ants.Chambers[k], sh = w.Ants.ChamberShape[k];
        ChamberUtil::Bounds(g, ch, sh, lo, hi);
        int n = 0;
        for (int z = lo.z; z <= hi.z; z++)
        for (int y = lo.y; y <= hi.y; y++)
        for (int x = lo.x; x <= hi.x; x++)
            if (ChamberUtil::Inside(int3(x, y, z), ch, sh) && Take(w, int3(x, y, z))) n++;
        return n;
    }

    bool NestGrowth::DigTunnel(SimWorld& w, int3 from, int3 to, Random& rng)
    {
        // geschwungener Gang, rund 3 mm weit. Erst prüfen, ob der ganze Weg grabbar ist (Glas, Gegenstände, Nasszone),
        // sonst entstünde eine abgeschnittene Kammer; je Versuch ein flacherer Bogen.
        const GridInfo& g = w.Soil.Grid;
        float3 a = float3(from), b = float3(to), d = b - a;
        float len = math::length(d);
        float3 side = math::normalizesafe(float3(-d.z, 0.0f, d.x));
        int steps = math::max(1, (int)(len * 2.0f));
        const bool alongGlass = g.Round() && g.WallDist(from.x, from.z) <= 3 && g.WallDist(to.x, to.z) <= 3;
        for (int attempt = 0; attempt < 6; attempt++)
        {
            float flat = 1.0f - 0.2f * (float)attempt;
            float bend = rng.NextFloat(-0.18f, 0.18f) * len * flat, wave = rng.NextFloat(-1.5f, 1.5f) * flat;
            for (int pass = 0; pass < 2; pass++) // 0 = prüfen, 1 = graben
            {
                bool clear = true;
                for (int s = 0; s <= steps && clear; s++)
                {
                    float t = (float)s / (float)steps;
                    float3 p = a + d * t + side * (bend * math::sin(math::PI_F * t) + wave * math::sin(3.0f * math::PI_F * t));
                    if (alongGlass) { float2 o = g.OnRim(p.x, p.z, 1.5f); p.x = o.x; p.z = o.y; }
                    int3 c = int3(math::round(p));
                    if (pass == 0)
                    {
                        clear = CanDig(w, c) || (g.InBounds(c) && w.Soil.Cells[g.Index(c)] == CellType::Air);
                        continue;
                    }
                    for (int dz = -1; dz <= 1; dz++)
                    for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                        if (dx * dx + dy * dy + dz * dz <= 2) Take(w, c + int3(dx, dy, dz));
                }
                if (!clear) break;
                if (pass == 1) return true;
            }
        }
        return false;
    }

    int3 NestGrowth::FloorIn(const SimWorld& w, int k, Random& rng)
    {
        const GridInfo& g = w.Soil.Grid;
        float4 ch = w.Ants.Chambers[k], sh = w.Ants.ChamberShape[k];
        int3 lo, hi;
        ChamberUtil::Bounds(g, ch, sh, lo, hi);
        for (int t = 0; t < 60; t++)
        {
            int x = rng.NextInt(lo.x, hi.x + 1);
            int y = rng.NextInt(lo.y, hi.y + 1);
            int z = rng.NextInt(lo.z, hi.z + 1);
            int3 q = int3(x, y, z);
            if (!ChamberUtil::Inside(q, ch, sh) || w.Soil.Cells[g.Index(q)] != CellType::Air) continue;
            while (q.y > 0 && w.Soil.Cells[g.Index(q + int3(0, -1, 0))] == CellType::Air) q.y--;
            return q;
        }
        return w.Ants.Ants[0].cell;
    }

    void NestGrowth::Grow(SimWorld& w, int workers, Random& rng)
    {
        Dug = Placed = Rooms = 0;
        spoilPhase = 6.283f * (float)(math::hash(uint2(w.Seed, 0x5a11u)) & 1023u) / 1023.0f;
        const AntSettings& s = *w.Ants.Settings;
        const GridInfo& g = w.Soil.Grid;
        const AntParams& p = w.Ants.p; // Längen in Zellen
        float mm = g.cell * 10.0f;
        int have = Volume(w);
        // So groß wie ein selbst gegrabenes Nest: kleine Kolonien erreichen rund zwei Drittel ihres Ziels, große fast alles (gemessen, 24 h)
        int want = (int)(math::min(0.67f * s.nestVolumePerAnt, 0.98f * AntSystem::NestPerAnt(s, workers)) * (float)workers * math::pow(mm, -3.0f));
        // nie mehr als ein Achtel der Erde aushöhlen
        long soilCells = 0;
        for (int c = 0; c < w.Soil.InitialHeight.Length(); c++) if (!g.Round() || g.ColumnFree(c % g.size.x, c / g.size.x)) soilCells += w.Soil.InitialHeight[c];
        want = math::min(want, (int)(soilCells / 8));
        if (want - have < 150) return;

        int fails = 0;
        while (have + Dug < want && fails < 400)
        {
            // Zuerst die Kammern, die es schon gibt, zu Ende bauen
            bool grew = false;
            for (int k = 0; k < w.Ants.Chambers.Length() && have + Dug < want; k++)
            {
                if (w.Ants.Chambers[k].w <= 0.0f || w.Ants.ChamberShape[k].w >= 0.8f) continue;
                float4 sh = w.Ants.ChamberShape[k]; sh.w = rng.NextFloat(0.8f, 1.0f); w.Ants.ChamberShape[k] = sh;
                if (DigRoom(w, k) > 0) grew = true;
            }
            if (grew) continue;

            int free = -1;
            std::vector<int> from;
            for (int k = 0; k < w.Ants.Chambers.Length(); k++)
            {
                if (w.Ants.Chambers[k].w > 0.0f) from.push_back(k); else if (free < 0) free = k;
            }
            if (free < 0 || from.empty()) break;
            int src = from[(size_t)rng.NextInt(0, (int)from.size())];
            int3 a = FloorIn(w, src, rng);
            float soil = math::max(1.0f, (float)w.Soil.InitialHeight[g.Column(a)]);
            float deep = ((float)w.Soil.InitialHeight[g.Column(a)] - (float)a.y) / soil;
            // Erst in die Tiefe, dann in die Breite (wie AntDecideJob mit Deepen)
            float ang = rng.NextFloat(0.0f, 2.0f * math::PI_F), sn, cs;
            math::sincos(ang, sn, cs);
            float len = rng.NextFloat(24.0f, 48.0f) / mm;
            float drop = deep < s.targetDepth ? rng.NextFloat(0.2f, 0.9f) : rng.NextFloat() < 0.3f ? rng.NextFloat(-0.9f, -0.4f) : rng.NextFloat(-0.4f, 0.2f); // auch wieder hinauf: Kammern in allen Tiefen
            float flat = math::sqrt(math::max(0.05f, 1.0f - drop * drop));
            float3 c = float3(a) + float3(cs * flat, -drop, sn * flat) * len;
            // Rundes Glas: Ein Teil der Kammern entsteht an der Rundung, die Gänge folgen ihr (Wandlauf wie beim Graben)
            if (g.Round() && rng.NextFloat() < s.roundNestAtGlass)
            {
                float2 out = g.Outward((float)a.x, (float)a.z);
                float at = math::atan2(out.y, out.x) + (rng.NextFloat() < 0.5f ? -1.0f : 1.0f) * len * flat / g.roundR;
                if (g.WallDist(a.x, a.z) > 3) at = math::atan2(out.y, out.x) + rng.NextFloat(-0.25f, 0.25f); // von innen erst einmal zum Glas
                float2 rim = g.Axis((float)a.x) + float2(math::cos(at), math::sin(at)) * (g.roundR - 1.5f);
                if (math::length(rim - float2((float)a.x, (float)a.z)) <= 1.3f * len) { c.x = rim.x; c.z = rim.y; }
            }

            float u = rng.NextFloat();
            float r = math::lerp(p.chamberRadiusMin, p.chamberRadiusMax, u * u);
            if (rng.NextFloat() < 0.2f) r *= 1.4f;
            r *= ChamberUtil::DepthScale(((float)w.Soil.InitialHeight[g.Column(a)] - c.y) / soil);
            float halfH = math::clamp(p.chamberHeight * (0.55f + 0.05f * r) * rng.NextFloat(0.85f, 1.15f), 2.2f, 3.9f);
            float lx = rng.NextFloat(1.0f, 1.4f), lz = rng.NextFloat(0.65f, 0.95f);
            float4 shape = float4(r * lx, halfH, r * lz, rng.NextFloat(0.8f, 1.0f));
            bool glass = false;
            // Nah an der Scheibe: Kammer direkt ans Glas legen (dann sieht man sie)
            float gz = math::min(c.z, (float)g.size.z - 1.0f - c.z), gx = math::min(c.x - (float)g.WallLo((int)c.x), (float)g.WallHi((int)c.x) - 1.0f - c.x);
            if (g.Round())
            {
                float gr = g.roundR - math::length(float2(c.x, c.z) - g.Axis(c.x));
                if (gr <= 7.0f && gr > -8.0f)
                {
                    glass = true;
                    float2 at = g.OnRim(c.x, c.z, 1.5f);
                    c.x = at.x; c.z = at.y; shape.x = r * lx; shape.z = r * 0.7f;
                }
            }
            else if (math::min(gx, gz) <= 7.0f && math::min(gx, gz) > -8.0f)
            {
                glass = true;
                if (gz <= gx) { c.z = c.z < 0.5f * (float)g.size.z ? 1.0f : (float)g.size.z - 2.0f; shape.x = r * lx; shape.z = r * 0.7f; }
                else { int wl = g.WallLo((int)c.x), wh = g.WallHi((int)c.x); c.x = c.x < 0.5f * (float)(wl + wh) ? (float)wl + 1.0f : (float)wh - 2.0f; shape.x = r * 0.7f; shape.z = r * lx; }
            }
            int3 ci = int3(math::round(c));
            bool ok = g.InBounds(ci) && ci.y >= (int)(p.bottomMargin * 0.5f + p.chamberHeight + 1.0f) &&
                      (float)(w.Soil.InitialHeight[g.Column(ci)] - ci.y) >= p.chamberMinDepth && CanDig(w, ci);
            for (size_t q = 0; ok && q < from.size(); q++)
            {
                float3 d = c - w.Ants.Chambers[from[q]].xyz();
                d.y *= 2.0f;
                if (math::length(d) < p.chamberSpacing) ok = false;
            }
            if (!ok) { fails++; continue; }
            if (!DigTunnel(w, a, ci, rng)) { fails++; continue; }
            fails = 0;
            w.Ants.Chambers[free] = float4(float3(ci), 2.0f + (glass ? ChamberUtil::GlassW(g, (float)ci.x, (float)ci.z) : 0.0f));
            w.Ants.ChamberShape[free] = shape;
            w.Ants.ChamberInfo[free] = float4(0.0f, 0.0f, 0.0f, 1.0f); // Ausgang ist mit dem Gang schon da
            w.Ants.Stats[AntStat::Chambers]++;
            Rooms++;
            DigRoom(w, free);
        }

        // Der Aushub kommt nach draußen
        for (int k = 0; k < Dug; k++) if (!Spoil(w, 0.05f, rng)) break;
        w.Ants.Stats[AntStat::NestVolume] = Volume(w);
        w.Ants.Stats[AntStat::Dug] += Dug;
        w.Ants.Stats[AntStat::Dropped] += Placed;
    }
}
