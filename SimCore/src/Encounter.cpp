#include "antsim/Encounter.h"
#include "antsim/AntJobs.h"
#include "antsim/AntMotion.h"

namespace AntSim
{
    namespace
    {
        bool Free(const GridInfo& g, const NativeArray<byte>& cells, int3 q) { return g.InBounds(q) && cells[g.Index(q)] == CellType::Air; }

        int Span(const GridInfo& g, const NativeArray<byte>& cells, int3 c, float3 side)
        {
            int n = 1;
            for (int s = -1; s <= 1; s += 2)
                for (int k = 1; k <= Encounters::WideCells; k++)
                {
                    if (!Free(g, cells, c + int3((int)math::round(side.x * k * s), (int)math::round(side.y * k * s), (int)math::round(side.z * k * s)))) break;
                    n++;
                }
            return n;
        }
    }

    float Encounters::Chance(float mm) { return math::lerp(0.68f, 0.36f, math::saturate((mm - 3.0f) / 7.0f)); }

    int Encounters::Width(const GridInfo& g, const NativeArray<byte>& cells, int3 c, float3 dir)
    {
        const float3 flat = math::normalizesafe(float3(dir.x, 0.0f, dir.z));
        if (math::lengthsq(flat) < 0.25f || math::abs(dir.y) > 0.8f) return math::min(Span(g, cells, c, float3(1, 0, 0)), Span(g, cells, c, float3(0, 0, 1)));
        return Span(g, cells, c, float3(-flat.z, 0.0f, flat.x));
    }

    void Encounters::Collect(const NativeArray<Ant>& ants, const NativeArray<AntGait>& gait)
    {
        moving.clear();
        for (int i = 0; i < ants.Length(); i++)
        {
            if (gait[i].mode != GaitMode::Walk) continue;
            const byte state = ants[i].state;
            if (state != AntState::Unborn && state != AntState::Queen && state != AntState::Rest) moving.push_back(i);
        }
    }

    void Encounters::Tick(float dt, float hold, const GridInfo& grid, const CrowdGrid& cg, const NativeArray<Ant>& ants,
                          const NativeArray<AntFood>& food, const NativeArray<byte>& cells, const NativeArray<int>& heightMap, const NativeArray<int>& initialHeight, uint seed)
    {
        const int n = ants.Length();
        if ((int)Hold.size() != n)
        {
            Hold.assign((size_t)n, 0.0f);
            Last none;
            for (int k = 0; k < Slots; k++) { none.who[k] = -1; none.at[k] = -1e9; }
            last.assign((size_t)n, none);
        }
        if ((int)Mate.size() != n) Mate.assign((size_t)n, -1);
        if ((int)head.size() != cg.Count()) { head.assign((size_t)cg.Count(), -1); busy.assign((size_t)cg.Count() / 64 + 1, 0); used.clear(); }
        next.resize((size_t)n, -1); // wird je Tick neu gefüllt
        now += (double)dt;
        tick++;
        for (int i = 0; i < n; i++)
        {
            Hold[(size_t)i] = math::max(0.0f, Hold[(size_t)i] - dt);
            if (Hold[(size_t)i] <= 0.0f) Mate[(size_t)i] = -1;
        }
        if (hold <= 0.0f) return;

        // Nur wer gerade läuft und nicht ruht
        for (int k : used) { head[(size_t)k] = -1; busy[(size_t)k / 64] = 0; }
        used.clear();
        walkers.clear();
        for (int i : moving)
        {
            if (Hold[(size_t)i] > 0.0f) continue;
            const Ant& a = ants[i];
            walkers.push_back(i);
            if (food.Length() > i && food[i].role != FoodRole::None) continue;
            const int k = cg.Index(a.cell);
            if (head[(size_t)k] < 0) { used.push_back(k); busy[(size_t)k / 64] |= uint64_t(1) << (k % 64); }
            next[(size_t)i] = head[(size_t)k];
            head[(size_t)k] = i;
        }
        auto know = [&](int i, int j) {
            for (int k = 0; k < Slots; k++) if (last[(size_t)i].who[k] == j && now - last[(size_t)i].at[k] < Forget) { last[(size_t)i].at[k] = now; return true; }
            return false;
        };
        auto note = [&](int i, int j) {
            int o = 0;
            for (int k = 1; k < Slots; k++) if (last[(size_t)i].at[k] < last[(size_t)i].at[o]) o = k;
            last[(size_t)i].who[o] = j; last[(size_t)i].at[o] = now;
        };
        for (int i : walkers)
        {
            if (Hold[(size_t)i] > 0.0f) continue;
            const Ant& a = ants[i];
            const float3 da = math::normalizesafe(a.heading);
            const int3 q0 = a.cell / CrowdGrid::Cell;
            const int3 lo = math::max(q0 - 1, int3::zero()), hi = math::min(q0 + 1, cg.size - 1);
            for (int qz = lo.z; qz <= hi.z; qz++)
            for (int qy = lo.y; qy <= hi.y; qy++)
            for (int qx = lo.x; qx <= hi.x && Hold[(size_t)i] <= 0.0f; qx++)
            {
                const int field = qx + cg.size.x * (qy + cg.size.y * qz);
                if ((busy[(size_t)field / 64] >> (field % 64) & 1) == 0) continue;
                // Jedes Paar einmal; die Liste je Feld läuft von der höchsten Nummer abwärts
                for (int j = head[(size_t)field]; j > i; j = next[(size_t)j])
                {
                    if (Hold[(size_t)j] > 0.0f) continue;
                    const Ant& b = ants[j];
                    const float3 to = (float3)(b.cell - a.cell);
                    const float d2 = math::lengthsq(to);
                    if (d2 < 0.5f || d2 > (float)(Reach * Reach)) continue;
                    const float3 db = math::normalizesafe(b.heading), dir = math::normalizesafe(to);
                    if (math::dot(da, db) > -0.5f || math::dot(da, dir) < 0.5f || math::dot(db, dir) > -0.5f) continue;
                    const bool known = know(i, j);
                    if (know(j, i) || known) continue;
                    const int w = Width(grid, cells, a.cell, da);
                    if (w > 2 * WideCells && !AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) continue; // Kammer, keine Straße
                    note(i, j);
                    note(j, i);
                    const float mm = w * grid.cell * 10.0f;
                    Random r((seed * 2654435761u ^ (uint)i * 73856093u ^ (uint)j * 19349663u ^ tick * 83492791u) | 1u);
                    r.NextUInt();
                    const bool touch = r.NextFloat() < Chance(mm);
                    const int kind = mm <= 3.0f ? 0 : mm >= 10.0f ? 1 : -1;
                    if (kind >= 0) { Met[kind]++; Touched[kind] += touch ? 1 : 0; }
                    if (!touch) continue;
                    const float t = hold * r.NextFloat(0.6f, 1.4f);
                    Hold[(size_t)i] = t;
                    Hold[(size_t)j] = t;
                    Mate[(size_t)i] = j;
                    Mate[(size_t)j] = i;
                    break;
                }
            }
        }
    }

    float Slope::Factor(const GridInfo& g, const NativeArray<byte>& cells, const NativeArray<int>& heightMap, int3 c, bool outside, float steep, float wall)
    {
        if (!Free(g, cells, c + int3(0, -1, 0)))
        {
            // Auf dem Boden: Hangneigung aus den Höhen, nur im Freien
            if (!outside) return 1.0f;
            auto h = [&](int dx, int dz) {
                int3 q = c + int3(dx, 0, dz);
                q.x = math::clamp(q.x, 0, g.size.x - 1);
                q.z = math::clamp(q.z, 0, g.size.z - 1);
                const int y = heightMap[g.Column(q)];
                return (float)(math::abs(y - c.y) > 4 ? c.y : y); // Gangöffnung, Stein oder Glas ist kein Hang
            };
            const float gx = (h(2, 0) - h(-2, 0)) / 4.0f, gz = (h(0, 2) - h(0, -2)) / 4.0f;
            const float angle = math::atan2(math::sqrt(gx * gx + gz * gz), 1.0f);
            return math::lerp(1.0f, steep, math::saturate(angle / 1.0471976f));
        }
        // An Wand oder Decke: hält sie sich im Freien nur an einer Seite, gilt die Steigung. Im Nest und im engen Gang stützt sie
        // sich gegenüber ab (Annahme), sonst sänken Aushub und Futterfluss
        if (!outside) return wall;
        static const int3 dirs[4] = { int3(1, 0, 0), int3(-1, 0, 0), int3(0, 0, 1), int3(0, 0, -1) };
        for (const int3& d : dirs)
        {
            if (Free(g, cells, c + d)) continue;
            for (int k = 1; k <= 4; k++) if (!Free(g, cells, c - d * k)) return wall;
            return math::min(wall, steep);
        }
        return wall;
    }
}
