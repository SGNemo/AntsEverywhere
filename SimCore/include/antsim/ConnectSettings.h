// Zweites Terrarium mit Schlauch (Connect.cpp). Teil von AntSettings. Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct ConnectSettings
    {
        bool connectAtStart = false; // zweites Terrarium schon beim Start angesteckt (für Tests)
        int connectSizeX = 200;      // Breite des zweiten Terrariums (Zellen), Höhe und Tiefe wie das erste
        int connectGap = 48;         // Länge des Schlauchs = Abstand der Gläser (Zellen, wird auf Vielfache von 8 gerundet)
        int connectTube = 5;         // Innenradius des Schlauchs (Zellen), 5 = 11 mm weit
        float connectZ = 0.5f;       // Lage des Schlauchs in der Tiefe (0 = Frontscheibe, 1 = Rückseite)
        bool connectSugar = true;    // im zweiten Terrarium steht eine Schale Zuckerwasser
    };
}
