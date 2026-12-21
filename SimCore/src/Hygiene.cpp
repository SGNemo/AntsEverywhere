#include "antsim/Hygiene.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    void Hygiene::Init(SimWorld& w) { }

    void Hygiene::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!w.Ants.Settings->hygiene.hygieneOn) return;
    }

    void Hygiene::Dispose() { }
}
