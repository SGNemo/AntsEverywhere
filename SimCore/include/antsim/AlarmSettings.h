// Alarmduft, Flucht, Fremde (Paket K).
// Teil von AntSettings (siehe dort). Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct AlarmSettings
    {
        bool alarmOn = false;       // Alarm an (Paket K schaltet ihn ein, wenn er fertig ist)
    };
}
