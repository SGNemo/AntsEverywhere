// Automatisch erzeugt von tools/gen_settings.py
#pragma once
#include <string>
#include "antsim/SoilSettings.h"
#include "antsim/AntSettings.h"
#include "antsim/MotionSettings.h"

bool ApplySetting(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion, const std::string& k, const std::string& v, std::string& err);
void ListSettings(AntSim::SoilSettings& soil, AntSim::AntSettings& ants, AntSim::MotionSettings& motion);
