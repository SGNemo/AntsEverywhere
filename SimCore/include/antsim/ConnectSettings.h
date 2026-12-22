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
        bool connectNest = true;     // drüben ist ein Zweignest vorgebohrt (kurzer Schacht mit kleiner Kammer an der Frontscheibe)
        float connectSettle = 0.6f;  // Anteil der Tiere, die drüben ins Zweignest ziehen statt heimzulaufen (Annahme)
        float connectShare = 0.3f;   // so viele der Arbeiterinnen wohnen mit der Zeit im Zweignest (Annahme)
        float connectEvery = 15.0f;  // s zwischen zwei Umzüglerinnen, sobald eine Kundschafterin drüben war (Annahme)
        bool connectSugar = true;    // im zweiten Terrarium steht eine Schale Zuckerwasser
    };
}
