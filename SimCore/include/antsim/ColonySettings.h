// Zeitmodell mit zwei Uhren: Verhalten läuft in Sekunden, die Kolonie (Alter, Brut, Verbrauch, Jahr) in Tagen.
// Teil von AntSettings (siehe dort). Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct ColonySettings
    {
        float timeLapse = 100.0f;   // Z: so viel schneller als das Verhalten vergeht die Koloniezeit (1 = Echtzeit, bis 1000)
        float bookFrom = 50.0f;     // ab diesem Z zählt jede Handlung (Schluck, Ladung) mehrfach: Faktor Z / bookFrom
        float startWorkerAgeMin = 60.0f;  // Alter der Arbeiterinnen beim Start in Tagen (nach dem 1. Winter)
        float startWorkerAgeMax = 150.0f;
    };
}
