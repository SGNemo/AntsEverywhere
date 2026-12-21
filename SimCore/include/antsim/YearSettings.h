// Königin, Brut nach Wärmesumme, Jahreslauf, Sterblichkeit (Paket J).
// Teil von AntSettings (siehe dort). Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct YearSettings
    {
        bool yearOn = false;        // neuer Lebenslauf an (Paket J schaltet ihn ein, wenn er fertig ist)
    };
}
