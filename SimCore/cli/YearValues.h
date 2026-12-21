// Messwerte von "antsim jahr" (cli/year.cpp) für "antsim abnahme": Name, Ist-Wert und Soll-Bereich.
#pragma once
#include <string>
#include <vector>
#include "antsim/YearSettings.h"

struct YearValue
{
    std::string name;
    double value = 0, lo = 0, hi = 0;
};

/// Ist gesetzt, sammelt YearCommand jede Zeile zusätzlich hier.
extern std::vector<YearValue>* YearSink;
int YearCommand(const AntSim::YearSettings& s, int seeds, int years);
