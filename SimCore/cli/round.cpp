// antsim rund [--seed N] [--hours H] [--set ...]
// Rundes Glas: rechnet eine Kolonie im Zylinder und prüft, dass nichts durch die Wölbung geht, der Sand erhalten bleibt
// und das gezeichnete Mesh glatt am Glas anliegt. Bild rund_seedN.ppm: links die abgerollte Glaswand (Mitte = vorne),
// rechts der Blick von oben. Mit --set roundGlass=0 dieselben Kennzahlen fürs eckige Glas (ohne Bild).
#include <cstdio>
#include <vector>
#include "antsim/SimWorld.h"
#include "antsim/SurfaceNetsJob.h"

using namespace AntSim;

namespace
{
    struct Pic
    {
        int w, h;
        std::vector<unsigned char> px;
        Pic(int w_, int h_) : w(w_), h(h_), px((size_t)w_ * h_ * 3, 12) {}
        void Set(int x, int y, int r, int g, int b)
        {
            if (x < 0 || y < 0 || x >= w || y >= h) return;
            unsigned char* p = &px[((size_t)y * w + x) * 3];
            p[0] = (unsigned char)r; p[1] = (unsigned char)g; p[2] = (unsigned char)b;
        }
        void Save(const char* name) const
        {
            FILE* f = std::fopen(name, "wb");
            if (!f) return;
            std::fprintf(f, "P6\n%d %d\n255\n", w, h);
            std::fwrite(px.data(), 1, px.size(), f);
            std::fclose(f);
        }
    };

    void Color(Pic& p, int x, int y, const SimWorld& w, int i)
    {
        byte t = w.Soil.Cells[i];
        float m = w.Soil.Moisture[i], dark = 1.0f - 0.5f * m;
        if (t == CellType::Air) p.Set(x, y, 28, 24, 22);
        else if (t == CellType::Solid) p.Set(x, y, 90, 110, 130);
        else if (t == CellType::Loose) p.Set(x, y, (int)(235 * dark), (int)(200 * dark), (int)(140 * dark));
        else p.Set(x, y, (int)(190 * dark), (int)(140 * dark), (int)(90 * dark));
    }

    void Picture(const SimWorld& w, uint seed)
    {
        const GridInfo& g = w.Soil.Grid;
        int around = (int)(2.0f * math::PI_F * g.roundR), H = g.size.y;
        Pic p((around + 10 + g.size.x) * 2, H * 2);
        auto big = [&](int x, int y, auto&& set) { for (int k = 0; k < 4; k++) set(2 * x + (k & 1), 2 * y + (k >> 1)); };
        auto column = [&](int a) { float ang = ((float)a / (float)around - 0.5f) * 2.0f * math::PI_F; return g.PullIn(int3(math::round(float3(g.Axis(0).x + math::sin(ang) * g.roundR, 0.0f, g.Axis(0).y - math::cos(ang) * g.roundR)))); };
        for (int a = 0; a < around; a++)
        {
            int3 c = column(a);
            for (int y = 0; y < H; y++)
            {
                if (w.Soil.Cells[g.Index(c.x, y, c.z)] == CellType::Air && y >= w.Soil.InitialHeight[g.Column(c)]) continue;
                big(a, H - 1 - y, [&](int x, int yy) { Color(p, x, yy, w, g.Index(c.x, y, c.z)); });
            }
        }
        for (int z = 0; z < g.size.z; z++)
        for (int x = 0; x < g.size.x; x++)
        {
            if (!g.ColumnFree(x, z)) continue;
            int y = w.Soil.HeightMap[x + g.size.x * z];
            if (y >= 0) big(around + 10 + x, H - 3 - z, [&](int px, int py) { Color(p, px, py, w, g.Index(x, y, z)); });
        }
        for (int i = 0; i < w.Ants.Ants.Length(); i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn) continue;
            if (g.WallDist(a.cell.x, a.cell.z) <= 3)
            {
                float2 o = g.Outward((float)a.cell.x, (float)a.cell.z);
                int u = (int)((math::atan2(o.x, -o.y) / (2.0f * math::PI_F) + 0.5f) * (float)around);
                for (int d = -1; d <= 1; d++) big(u + d, H - 1 - a.cell.y, [&](int x, int y) { p.Set(x, y, i == 0 ? 255 : 240, 60, i == 0 ? 220 : 40); });
            }
            if (a.cell.y > w.Soil.HeightMap[g.Column(a.cell)]) big(around + 10 + a.cell.x, H - 3 - a.cell.z, [&](int x, int y) { p.Set(x, y, 240, 60, 40); });
        }
        char name[64];
        std::snprintf(name, sizeof name, "rund_seed%u.ppm", seed);
        p.Save(name);
        std::printf("Bild: %s\n", name);
    }
}

int RoundCommand(SoilSettings soil, AntSettings ants, MotionSettings motion, uint seed, double hours)
{
    int fails = 0;
    auto check = [&](const char* name, bool ok, double value) { std::printf("  %-58s %10.3f  %s\n", name, value, ok ? "ok" : "FEHLT"); fails += !ok; };
    SimWorld w;
    w.Init(&soil, &ants, seed, &motion);
    const GridInfo g = w.Soil.Grid;
    int columns = 0;
    for (int z = 0; z < g.size.z; z++) for (int x = 0; x < g.size.x; x++) columns += g.ColumnFree(x, z);
    std::printf("Raster %d x %d x %d, Innenradius %.1f Zellen, Grundfläche %.1f cm² (eckig %.1f)\n", g.size.x, g.size.y, g.size.z, g.roundR,
                columns * g.cell * g.cell, soil.sizeX * soil.sizeZ * g.cell * g.cell);
    check("Grundfläche wie eckig (Verhältnis)", math::abs(columns / (float)(soil.sizeX * soil.sizeZ) - 1.0f) < 0.01f, columns / (double)(soil.sizeX * soil.sizeZ));

    auto sand = [&]()
    {
        long long v = 0;
        for (int i = 0; i < w.Soil.Cells.Length(); i++) if (w.Soil.Cells[i] == CellType::Soil || w.Soil.Cells[i] == CellType::Loose) v += w.Soil.Fill[i];
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state == AntState::Carry) v += w.Ants.CarryLoads[i];
        return v + (w.Habitat.On ? w.Habitat.Stats[HabitatStat::SandWiped] : 0); // aus den Schalen gewischte Körner fehlen mit Absicht
    };
    const long long sand0 = sand();
    const uint64_t solid0 = [&] { uint64_t n = 0; for (int i = 0; i < w.Soil.Cells.Length(); i++) n += w.Soil.Cells[i] == CellType::Solid; return n; }();
    double t0 = Jobs::NowMs();
    int outside = 0;
    float bodyOut = -9.0f;
    for (long long t = 0, end = (long long)(hours * 72000.0); t < end; t += 200)
    {
        w.Step(200);
        for (int i = 0; i < w.Ants.Ants.Length(); i++)
            if (w.Ants.Ants[i].state != AntState::Unborn && !g.InBounds(w.Ants.Ants[i].cell)) outside++;
    }
    double ms = Jobs::NowMs() - t0;
    // Körper wie im Spiel zeichnen: Rumpfmitte muss im Glas bleiben
    for (int f = 0; f < 60; f++) { if (f % 3 == 0) w.Step(1); w.Motion.ScheduleBodies(1.0f / 60.0f, &w.Ants, &w.Soil); }
    const NativeArray<AntBody>& bodies = w.Motion.Bodies;
    for (int i = 0; i < bodies.Length(); i++)
    {
        if (w.Ants.Ants[i].state == AntState::Unborn) continue;
        float2 at = float2(bodies[i].thorax.x - g.origin.x, bodies[i].thorax.z - g.origin.z) / g.cell - 0.5f;
        float over = g.Round() ? math::length(at - g.Axis(at.x)) - g.roundR
                               : math::max(math::max(-0.5f - at.x, at.x - g.size.x + 0.5f), math::max(-0.5f - at.y, at.y - g.size.z + 0.5f));
        bodyOut = math::max(bodyOut, over);
    }

    int bad = 0, nest = 0, glass = 0;
    uint64_t solid1 = 0;
    for (int z = 0; z < g.size.z; z++)
    for (int x = 0; x < g.size.x; x++)
    {
        bool open = g.ColumnFree(x, z);
        for (int y = 0; y < g.size.y; y++)
        {
            byte t = w.Soil.Cells[g.Index(x, y, z)];
            solid1 += t == CellType::Solid;
            if (!open) { bad += t != CellType::Solid; continue; }
            if (t != CellType::Air || y >= w.Soil.InitialHeight[x + g.size.x * z] - 2) continue;
            nest++;
            glass += g.WallDist(x, z) <= 1;
        }
    }
    check("Ameisen außerhalb des Glases", outside == 0, outside);
    check("Körpermitte ragt ins Glas (Zellen)", bodyOut < 0.1f, bodyOut);
    check("veränderte Zellen außerhalb des Glases", bad == 0, bad);
    check("Sand dazugekommen (Viertel-Ladungen)", sand() == sand0, (double)(sand() - sand0));

    if (g.Round())
    {
        SurfaceNetsJob job;
        job.grid = g; job.textureTile = 4.0f; job.cells = w.Soil.Cells; job.moisture = w.Soil.Moisture; job.fill = w.Soil.Fill; job.startSurface = w.Soil.StartSurface;
        const int V = SurfaceNetsJob::MaxVertices();
        job.vertices = NativeArray<float3>(V); job.normals = NativeArray<float3>(V); job.uvs = NativeArray<float2>(V); job.wetness = NativeArray<float2>(V);
        job.indices = NativeArray<int>(SurfaceNetsJob::MaxIndices()); job.vertexMap = NativeArray<int>(V);
        job.density = NativeArray<float>(SurfaceNetsJob::MaxDensity()); job.counts = NativeArray<int>(13);
        float over = 0.0f; long long verts = 0, onGlass = 0, wallTris = 0, turned = 0;
        for (int c = 0; c < g.ChunkCount(); c++)
        {
            job.chunk = int3(c % g.chunks.x, c / g.chunks.x % g.chunks.y, c / (g.chunks.x * g.chunks.y));
            job.Execute();
            auto rad = [&](int i) { float2 at = float2(job.vertices[i].x - g.origin.x, job.vertices[i].z - g.origin.z) / g.cell - 0.5f; return math::length(at - g.Axis(at.x)); };
            for (int i = 0; i < job.counts[0]; i++) { float r = rad(i); over = math::max(over, r - g.roundR); onGlass += math::abs(r - g.roundR) < 0.01f; verts++; }
            for (int s = 0; s < SurfaceNetsJob::Submeshes; s++)
                for (int k = job.counts[1 + s]; k < job.counts[1 + s] + job.counts[7 + s]; k += 3)
                {
                    int a = job.indices[k], b = job.indices[k + 1], d = job.indices[k + 2];
                    if (math::abs(rad(a) - g.roundR) > 0.01f || math::abs(rad(b) - g.roundR) > 0.01f || math::abs(rad(d) - g.roundR) > 0.01f) continue;
                    float3 n = math::cross(job.vertices[b] - job.vertices[a], job.vertices[d] - job.vertices[a]);
                    float side = math::dot(n, job.vertices[a] - float3(0.0f, job.vertices[a].y, 0.0f));
                    wallTris++; turned += side < -1e-7f;
                }
        }
        std::printf("  Mesh: %lld Ecken, %lld am Glas, %lld Dreiecke an der Wölbung\n", verts, onGlass, wallTris);
        check("Mesh ragt über das Glas (Zellen)", over < 0.02f, over);
        check("Dreiecke an der Wölbung falsch herum (Anteil)", turned < wallTris / 200 || turned > wallTris - wallTris / 200, wallTris ? turned / (double)wallTris : 0.0);
    }
    std::printf("  Nest %d mm³, davon direkt am Glas %.0f %%, %d Kammern, %.1f s Rechenzeit für %.1f h\n", nest, nest ? 100.0 * glass / nest : 0.0, w.Ants.Stats[AntStat::Chambers], ms / 1000.0, hours);
    if (g.Round() && !g.Connected()) Picture(w, seed);
    std::puts(fails ? "FEHLER" : "alles in Ordnung");
    return fails ? 3 : 0;
}
