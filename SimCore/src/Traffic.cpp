#include "antsim/Traffic.h"

namespace AntSim
{
    void TrafficCountJob::Execute()
    {
        // Nur die Felder vom letzten Mal abziehen statt das ganze Raster zu leeren (wenige tausend Ameisen, 0,5 Mio. Felder)
        for (int i = 0; i < ants.Length(); i++)
        {
            int k = at[i];
            if (k >= 0 && count[k] > 0) count[k] = (byte)(count[k] - 1);
            at[i] = -1;
        }
        for (int i = 0; i < ants.Length(); i++)
        {
            const Ant& a = ants[i];
            // Ruhende (auch die Wartenden hinter dem Eingang im hungrigen Nest) rücken zur Seite: sie zählen nicht als Verkehr,
            // sonst kommt bei 200 hungrigen Tieren niemand mehr hinein (Heimkehrende warteten bis zu 24 min draußen)
            if (a.state == AntState::Unborn || a.state == AntState::Rest || a.state == AntState::Queen) continue;
            int k = tg.Index(a.cell);
            if (count[k] < 255) { count[k] = (byte)(count[k] + 1); at[i] = k; }
            if (seen.IsCreated() && math::any(a.cell != a.prev)) seen[k * TrafficFlow::Dirs + TrafficFlow::Dir(float2(a.heading.x, a.heading.z))] = now;
        }
    }

    bool TrafficPush::Oncoming(const TrafficFlow& f, const TrafficGrid& tg, int3 n, float3 dir, bool forager)
    {
        int k = tg.Index(n) * TrafficFlow::Dirs, back = TrafficFlow::Dir(float2(-dir.x, -dir.z));
        for (int o = -1; o <= 1; o++)
            if (f.now - f.seen[k + ((back + o) & (TrafficFlow::Dirs - 1))] < (forager ? f.hold : f.holdNest)) return true;
        return false;
    }

    float TrafficPush::Chance(const TrafficParams& t, const GridInfo& g, const NativeArray<byte>& cells, int3 n, float3 dir)
    {
        if (t.push <= 0.0f) return 0.0f;
        float2 d = math::normalizesafe(float2(dir.x, dir.z));
        if (math::lengthsq(d) < 0.25f) return 0.0f; // senkrecht (Schacht): kein Ast zum Ausweichen
        // Breite quer zur Laufrichtung: freie Zellen links und rechts von n, bis höchstens 12 mm
        float2 side = float2(-d.y, d.x);
        int width = 1;
        for (int s = -1; s <= 1; s += 2)
            for (int k = 1; k <= 6; k++)
            {
                int3 q = n + int3((int)math::round(side.x * k * s), 0, (int)math::round(side.y * k * s));
                if (!g.InBounds(q) || cells[g.Index(q)] != CellType::Air) break;
                width++;
            }
        return t.push * math::min(1.0f, t.pushWidth * t.pushWidth / (float)(width * width));
    }
}
