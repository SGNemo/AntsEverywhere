// Automatisch erzeugt von tools/gen_settings.py
#pragma once
#include <string>
#include <vector>
#include "antsim/Api.h"
#include "antsim/SoilSettings.h"
#include "antsim/AntSettings.h"
#include "antsim/MotionSettings.h"

ANTSIM_API bool ApplySetting(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion, const std::string& k, const std::string& v, std::string& err);
ANTSIM_API void ListSettings(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion);
/// Wert als Text (gleiche Schlüssel wie ApplySetting: soil./ants./motion./food.name oder kurz). false = unbekannt.
ANTSIM_API bool GetSetting(const AntSim::SoilSettings& soil, const AntSim::AntSettings& ants, const AntSim::MotionSettings& motion, const std::string& k, std::string& out, std::string& err);
/// Alle Schlüssel mit Bereich, z. B. "soil.sizeX".
ANTSIM_API std::vector<std::string> SettingNames();
/// Alle Werte als Text, eine Zeile je Wert (wie antsim params).
ANTSIM_API std::string ListSettingsText(const AntSim::SoilSettings& soil, const AntSim::AntSettings& ants, const AntSim::MotionSettings& motion);
