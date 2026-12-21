// Hygiene und Krankheit: Toiletten, Tote, Schimmel, Sporen (Paket K).
// Teil von AntSettings (siehe dort). Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct HygieneSettings
    {
        bool hygieneOn = false;     // Hygiene an (Paket K schaltet sie ein, wenn sie fertig ist)
    };
}
