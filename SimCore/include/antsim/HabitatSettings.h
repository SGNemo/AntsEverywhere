// Feste Umgebung: Futter, Wasser, Blattlauspflanze, Wärme (Paket H).
// Teil von AntSettings (siehe dort). Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct HabitatSettings
    {
        bool habitatOn = false;     // feste Umgebung an (Paket H schaltet sie ein, wenn sie fertig ist)
    };
}
