// Automatisch erzeugt von tools/gen_settings.py
#pragma once
#include <string>
#include "antsim/Api.h"
#include "antsim/SoilSettings.h"
#include "antsim/AntSettings.h"
#include "antsim/MotionSettings.h"

ANTSIM_API bool ApplySetting(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion, const std::string& k, const std::string& v, std::string& err);
ANTSIM_API void ListSettings(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion);
