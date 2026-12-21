#include "antsim/Foraging.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    void Foraging::Init(SimWorld& w) { }

    void Foraging::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!w.Ants.Settings->foraging.foragingOn) return;
    }

    void Foraging::Dispose() { }
}
