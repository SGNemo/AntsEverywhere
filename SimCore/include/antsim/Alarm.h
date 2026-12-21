// Alarmduft, Flucht mit Brut, Erkennen und Abwehren von Fremden (Paket K).
// Gehört zu SimWorld: Init einmal, ScheduleTick jeden Tick (Reihenfolge siehe SimWorld::ScheduleTicks).
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AlarmSettings.h"

namespace AntSim
{
    class SimWorld;

    class ANTSIM_API Alarm
    {
    public:
        void Init(SimWorld& w);
        void ScheduleTick(SimWorld& w, float tickSeconds);
        void Dispose();
    };
}
