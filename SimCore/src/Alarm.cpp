#include "antsim/Alarm.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    void Alarm::Init(SimWorld& w) { }

    void Alarm::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!w.Ants.Settings->alarm.alarmOn) return;
    }

    void Alarm::Dispose() { }
}
