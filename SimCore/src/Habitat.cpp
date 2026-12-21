#include "antsim/Habitat.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    void Habitat::Init(SimWorld& w) { Items = NativeArray<HabitatItem>(MaxItems); for (int i = 0; i < MaxItems; i++) Items[i] = HabitatItem(); }

    void Habitat::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!w.Ants.Settings->habitat.habitatOn) return;
    }

    float Habitat::TemperatureAt(const SimWorld& w, int3 cell) const
    {
        const GridInfo& g = w.Soil.Grid;
        if (!g.InBounds(cell)) return w.Ants.TemperatureAt(0.0f);
        float depth = (float)math::max(0, w.Soil.InitialHeight[g.Column(cell)] - cell.y) * g.cell * 10.0f;
        return w.Ants.TemperatureAt(depth);
    }

    void Habitat::Dispose() { if (Items.IsCreated()) Items.Dispose(); }
}
