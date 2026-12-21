// Messwerte von "antsim forage --test" (cli/forage.cpp) für "antsim abnahme": Name, Ist-Wert und Soll-Bereich.
#pragma once
#include <string>
#include <utility>
#include <vector>

struct ForageValue
{
    std::string name;
    double value = 0, lo = 0, hi = 0;
};

/// Ist gesetzt, sammelt Row in forage.cpp jede Zeile zusätzlich hier.
extern std::vector<ForageValue>* ForageSink;
int ForageTestWith(const std::vector<std::pair<std::string, std::string>>& sets);
