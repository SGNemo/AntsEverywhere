#include "antsim/ColonyYear.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    void ColonyYear::Init(SimWorld& w) { }

    void ColonyYear::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!w.Ants.Settings->year.yearOn) return;
    }

    void ColonyYear::Dispose() { }
}
