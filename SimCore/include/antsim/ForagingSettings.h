// Futtersuche: Duftspuren, Heimbereichs-Marke, Gedächtnis, Rekrutierung (Paket I).
// Teil von AntSettings (siehe dort). Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct ForagingSettings
    {
        bool foragingOn = false;    // neue Futtersuche an (Paket I schaltet sie ein, wenn sie fertig ist)
    };
}
