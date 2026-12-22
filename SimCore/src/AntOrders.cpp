#include "antsim/AntOrders.h"
#include "antsim/AntJobs.h"
#include "antsim/Habitat.h"

namespace AntSim
{
    bool OrderWalker::AtSurface(int3 c) const { return AntUtil::AtSurface(grid, heightMap, initialHeight, c); }

    bool OrderWalker::Standable(int3 q, bool& floor) const
    {
        floor = false;
        bool hold = false;
        int open = 0;
        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            if (dx == 0 && dy == 0 && dz == 0) continue;
            int3 r = q + int3(dx, dy, dz);
            bool face = math::abs(dx) + math::abs(dy) + math::abs(dz) == 1;
            if (grid.InBounds(r))
            {
                if (cells[grid.Index(r)] == CellType::Air) open++;
                else if (face) { hold = true; floor = true; }
            }
            else if (r.y >= grid.size.y) open++;
            else { if (r.y >= 0) open++; if (face) hold = true; }
        }
        return hold && open >= p.minClearance;
    }

    bool OrderWalker::Reach(int3 a, int3 b, int range) const
    {
        int3 d = b - a;
        int steps = math::cmax(math::abs(d));
        if (steps > range) return false;
        for (int k = 1; k < steps; k++)
        {
            int3 q = a + int3(math::round(float3(d) * ((float)k / (float)steps)));
            if (!Air(q)) return false;
        }
        return true;
    }

    void OrderWalker::Step(Ant& a, AntOrder& o, float speed) const
    {
        o.time += dt;
        if (o.wait > 0.0f) { o.wait -= dt; return; }
        if (o.walk == OrderWalk::Stay) return;
        a.progress += p.antSpeed * a.pace * speed * dt / (math::max(a.stepLength, 0.1f) * grid.cell);
        for (int s = 0; s < 3 && a.progress >= 1.0f; s++)
        {
            float prev = math::max(a.stepLength, 0.1f), left = a.progress - 1.0f;
            Next(a, o);
            a.progress = left * prev / math::max(a.stepLength, 0.1f);
        }
        if (a.progress >= 1.0f) a.progress = 0.99f;
    }

    void OrderWalker::Next(Ant& a, const AntOrder& o) const
    {
        int3 c = a.cell;
        a.prev = c;
        a.stepLength = 1.0f;
        bool atSurface = AtSurface(c);
        const NativeArray<ushort>* field = o.walk == OrderWalk::Field && fields[o.field].IsCreated() ? &fields[o.field] : nullptr;
        ushort here = field ? (*field)[grid.Index(c)] : OrderPath::Far;
        float3 to = math::normalizesafe(grid.Toward(c, float3(o.target)) - float3(c));
        bool pull = o.walk == OrderWalk::Point || (field && atSurface);
        bool smell = (o.walk == OrderWalk::ScentUp || o.walk == OrderWalk::ScentDown) && scent.IsCreated();
        float cHere = smell ? scent[scentGrid.Index(c)] : 0.0f;

        float total = 0.0f;
        int3 best = c;
        float3 bestDir = a.heading;
        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            if (dx == 0 && dy == 0 && dz == 0) continue;
            int3 d(dx, dy, dz);
            int3 n = c + d;
            if (!Air(n) || Habitat::Blocked(liquid, grid.Column(n), n.y)) continue;
            bool floor;
            if (!Standable(n, floor)) continue;
            float3 dir = math::normalize(float3(d));
            float w = (floor ? 1.0f : p.glassWalk) * math::exp((atSurface ? p.surfacePersistence : p.persistence) * math::dot(dir, a.heading));
            if (atSurface)
            {
                if (dy > 0) w *= 0.3f; // draußen auf dem Boden bleiben
                if (!floor && !grid.TubeColumn(n.x, n.z)) w *= 0.15f;
            }
            if (field)
            {
                ushort dn = (*field)[grid.Index(n)];
                if (here != OrderPath::Far && dn != OrderPath::Far) w *= math::exp(-2.5f * (float)math::clamp((int)dn - (int)here, -3, 3));
                else if (dn != OrderPath::Far) w *= 20.0f;         // hier beginnt der bekannte Weg
                else if (here != OrderPath::Far) w *= 0.05f;       // nicht vom Weg abkommen
                else if (!atSurface) w *= math::exp(-0.5f * dy);
            }
            if (pull) w *= math::exp(2.5f * math::dot(dir, to));
            if (o.walk == OrderWalk::Away) w *= math::exp(-2.0f * math::dot(dir, to));
            if (smell)
            {
                // Unterschied des Dufts eine Fühlerlänge voraus
                int3 ahead = math::clamp(n + d * 2, int3(0, 0, 0), grid.size - 1);
                float cn = scent[scentGrid.Index(ahead)];
                float diff = (cn - cHere) / (cn + cHere + 1e-5f);
                w *= math::exp((o.walk == OrderWalk::ScentUp ? 6.0f : -6.0f) * diff);
            }
            total += w;
            if (a.rng.NextFloat() * total < w) { best = n; bestDir = dir; }
        }
        if (total <= 0.0f) { a.heading = a.rng.NextFloat3Direction(); return; }
        a.cell = best;
        a.stepLength = math::length(float3(best - c));
        float3 h = math::lerp(a.heading, bestDir, 0.35f) + a.rng.NextFloat3Direction() * 0.15f;
        a.heading = math::normalizesafe(h, bestDir);
    }

    int OrderPath::Build(const OrderWalker& w, const std::vector<int>& sources, NativeArray<ushort>& dist, std::vector<int>& queue, bool outside)
    {
        for (int qi : queue) dist[qi] = Far;
        queue.clear();
        for (int s : sources)
            if (dist[s] != 0) { dist[s] = 0; queue.push_back(s); }
        static const int3 Dirs[6] = {int3(1, 0, 0), int3(-1, 0, 0), int3(0, 1, 0), int3(0, -1, 0), int3(0, 0, 1), int3(0, 0, -1)};
        for (size_t head = 0; head < queue.size(); head++)
        {
            int qi = queue[head];
            int3 q = w.grid.Coord(qi);
            int d = dist[qi] + 1;
            if (d >= Far) continue;
            if (d > 1)
            {
                // Zu enge Stellen bekommen eine Entfernung, aber kein Weg führt hindurch (wie NestFieldJob::Passable).
                int open = 0;
                bool hold = false;
                for (int k = 0; k < 27; k++)
                {
                    if (k == 13) continue;
                    int3 r = q + int3(k % 3 - 1, (k / 3) % 3 - 1, k / 9 - 1);
                    if (w.grid.InBounds(r)) { if (w.cells[w.grid.Index(r)] == CellType::Air) open++; else hold = true; }
                    else { if (r.y >= 0) open++; if (r.y < w.grid.size.y) hold = true; }
                }
                if (!hold || open < w.p.minClearance) continue;
            }
            for (int f = 0; f < 6; f++)
            {
                int3 r = q + Dirs[f];
                if (!w.Air(r)) continue;
                int ri = w.grid.Index(r);
                if (dist[ri] != Far || (!outside && w.AtSurface(r))) continue;
                if (outside && Habitat::Blocked(w.liquid, w.grid.Column(r), r.y)) continue;
                dist[ri] = (ushort)d;
                queue.push_back(ri);
            }
        }
        return (int)queue.size();
    }

    void AntGrid::Build(const CrowdGrid& g, const NativeArray<Ant>& ants)
    {
        grid = g;
        start.assign((size_t)g.Count() + 1, 0);
        items.resize((size_t)ants.Length());
        for (int i = 0; i < ants.Length(); i++)
            if (ants[i].state != AntState::Unborn) start[(size_t)g.Index(ants[i].cell) + 1]++;
        for (size_t k = 1; k < start.size(); k++) start[k] += start[k - 1];
        std::vector<int>& at = fill;
        at.assign(start.begin(), start.end() - 1);
        for (int i = 0; i < ants.Length(); i++)
            if (ants[i].state != AntState::Unborn) items[(size_t)at[(size_t)g.Index(ants[i].cell)]++] = i;
    }
}
