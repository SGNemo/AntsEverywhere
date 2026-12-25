// Kennzahlen der Kolonie als Liste (Name, Wert) für ColonyLab (über antsim_metrics), Abnahme und eine HUD-Anzeige.
// Gruppen im Namen vor dem Punkt: kolonie, alter, vorrat, umgebung, duft, rekrutierung, brut, tier.
// Module (Habitat, Foraging, Year, Hygiene, Alarm) dürfen hier eigene Zeilen anhängen: nur lesen, nichts ändern.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "antsim/Api.h"

namespace AntSim
{
    class SimWorld;
    using MetricList = std::vector<std::pair<std::string, double>>;
    /// Alle Kennzahlen des jetzigen Zustands.
    ANTSIM_API void ColonyMetrics(const SimWorld& w, MetricList& out);
    /// Gleiche Liste als Text, eine Zeile "name=wert" je Kennzahl.
    ANTSIM_API std::string ColonyMetricsText(const SimWorld& w);
    /// Wer arbeitet draußen? Die `top` Ameisen mit den meisten Sammelgängen, je Zeile Nummer, Gänge, Alter und was sie gerade tut (UTF-8).
    ANTSIM_API std::string ForagerListText(const SimWorld& w, int top = 20);
}
