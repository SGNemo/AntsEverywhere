// Königin, Brut nach Wärmesumme, Jahreslauf, Sterblichkeit, Vorspulen (Paket J).
// Gehört zu SimWorld: Init einmal, ScheduleTick jeden Tick (Reihenfolge siehe SimWorld::ScheduleTicks).
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/YearSettings.h"

namespace AntSim
{
    class SimWorld;

    class ANTSIM_API ColonyYear
    {
    public:
        void Init(SimWorld& w);
        void ScheduleTick(SimWorld& w, float tickSeconds);
        void Dispose();
    };
}
