// Automatisch erzeugt von tools/gen_settings.py – nicht von Hand ändern.
#include "antsim/SettingsTable.h"
#include <cstdio>
#include <cstdlib>

using namespace AntSim;

namespace {
bool B(const std::string& v) { return v == "1" || v == "true" || v == "ja" || v == "True"; }
NestStart NS(const std::string& v) { return (v == "1" || v == "Zufaellig" || v == "zufaellig") ? NestStart::Zufaellig : NestStart::Vorne; }
}

bool ApplySetting(SoilSettings& soil, AntSettings& ants, MotionSettings& motion, const std::string& k, const std::string& v, std::string& err)
{
    if (k == "soil.cellSize") { soil.cellSize = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.sizeX") { soil.sizeX = std::atoi(v.c_str()); return true; }
    if (k == "soil.sizeY") { soil.sizeY = std::atoi(v.c_str()); return true; }
    if (k == "soil.sizeZ") { soil.sizeZ = std::atoi(v.c_str()); return true; }
    if (k == "soil.soilHeight") { soil.soilHeight = std::atoi(v.c_str()); return true; }
    if (k == "soil.startMoisture") { soil.startMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.collapseRate") { soil.collapseRate = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.supportNeeded") { soil.supportNeeded = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.looseStickMoisture") { soil.looseStickMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.crumbleMoisture") { soil.crumbleMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.slideMoisture") { soil.slideMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.mudMoisture") { soil.mudMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.slideRate") { soil.slideRate = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.archStrength") { soil.archStrength = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.archExponent") { soil.archExponent = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.diffusion") { soil.diffusion = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.gravityFlow") { soil.gravityFlow = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.fieldCapacity") { soil.fieldCapacity = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.evaporation") { soil.evaporation = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.looseDrying") { soil.looseDrying = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.looseContact") { soil.looseContact = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.antCount") { ants.antCount = std::atoi(v.c_str()); return true; }
    if (k == "ants.traitSpread") { ants.traitSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.colonyGrows") { ants.colonyGrows = B(v); return true; }
    if (k == "ants.startWorkers") { ants.startWorkers = std::atoi(v.c_str()); return true; }
    if (k == "ants.nestStart") { ants.nestStart = NS(v); return true; }
    if (k == "ants.foundAtGlass") { ants.foundAtGlass = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.hatchSeconds") { ants.hatchSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.antSpeed") { ants.antSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.eggSeconds") { ants.eggSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.larvaSeconds") { ants.larvaSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.pupaSeconds") { ants.pupaSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.broodVolume") { ants.broodVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.queenVolume") { ants.queenVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nurseVolume") { ants.nurseVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nurseAge") { ants.nurseAge = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.workRate") { ants.workRate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.stopRate") { ants.stopRate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.thresholdMin") { ants.thresholdMin = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.thresholdMax") { ants.thresholdMax = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nurseThreshold") { ants.nurseThreshold = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.callowAge") { ants.callowAge = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.foragerAge") { ants.foragerAge = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.forageRate") { ants.forageRate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.forageTime") { ants.forageTime = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.workerLifespan") { ants.workerLifespan = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.lifeSpread") { ants.lifeSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.hungerForage") { ants.hungerForage = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.recruitRate") { ants.recruitRate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.recruitTime") { ants.recruitTime = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.fidelityRate") { ants.fidelityRate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.memoryFollow") { ants.memoryFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.foodSmell") { ants.foodSmell = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.foodTrailDeposit") { ants.foodTrailDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.foodTrailFollow") { ants.foodTrailFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.foodTrailHalfLife") { ants.foodTrailHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.naniticWorkers") { ants.naniticWorkers = std::atoi(v.c_str()); return true; }
    if (k == "ants.naniticSize") { ants.naniticSize = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.sizeSpread") { ants.sizeSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.baseCapacity") { ants.baseCapacity = std::atoi(v.c_str()); return true; }
    if (k == "ants.broodMoveRate") { ants.broodMoveRate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.queenMoveWorkers") { ants.queenMoveWorkers = std::atoi(v.c_str()); return true; }
    if (k == "ants.queenMoveDepth") { ants.queenMoveDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.pupaChamberSwitch") { ants.pupaChamberSwitch = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digDuration") { ants.digDuration = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digChance") { ants.digChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digPheromoneBoost") { ants.digPheromoneBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.branchChance") { ants.branchChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tipSharpness") { ants.tipSharpness = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tunnelWidth") { ants.tunnelWidth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tunnelSizeWidth") { ants.tunnelSizeWidth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tunnelWidthSpread") { ants.tunnelWidthSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.slope") { ants.slope = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.slopeWidth") { ants.slopeWidth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.mergeAvoid") { ants.mergeAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.glassStick") { ants.glassStick = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.bottomMargin") { ants.bottomMargin = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.targetDepth") { ants.targetDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.deepSlope") { ants.deepSlope = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberRadiusMin") { ants.chamberRadiusMin = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberRadiusMax") { ants.chamberRadiusMax = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberHeight") { ants.chamberHeight = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberSpacing") { ants.chamberSpacing = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberMinDepth") { ants.chamberMinDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberChance") { ants.chamberChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tipChamberChance") { ants.tipChamberChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberDig") { ants.chamberDig = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.restVolume") { ants.restVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.exitDig") { ants.exitDig = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.exitDemand") { ants.exitDemand = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.entranceDepth") { ants.entranceDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.entranceChance") { ants.entranceChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.exitLength") { ants.exitLength = std::atoi(v.c_str()); return true; }
    if (k == "ants.glassOpenness") { ants.glassOpenness = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.forwardDig") { ants.forwardDig = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.wallBoost") { ants.wallBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.dropChance") { ants.dropChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.moundBoost") { ants.moundBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.dumpSide") { ants.dumpSide = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.entranceAvoid") { ants.entranceAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.entranceClear") { ants.entranceClear = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.clearDig") { ants.clearDig = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.maxCarryTime") { ants.maxCarryTime = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.trappedDrop") { ants.trappedDrop = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.minSurfaceSteps") { ants.minSurfaceSteps = std::atoi(v.c_str()); return true; }
    if (k == "ants.persistence") { ants.persistence = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.surfacePersistence") { ants.surfacePersistence = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.upBias") { ants.upBias = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.homeBias") { ants.homeBias = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.downBias") { ants.downBias = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.navigate") { ants.navigate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.restPause") { ants.restPause = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.trailFollow") { ants.trailFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digFollow") { ants.digFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.minClearance") { ants.minClearance = std::atoi(v.c_str()); return true; }
    if (k == "ants.glassWalk") { ants.glassWalk = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestVolumePerAnt") { ants.nestVolumePerAnt = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.crowdAvoid") { ants.crowdAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.crowding") { ants.crowding = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.trailDeposit") { ants.trailDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digDeposit") { ants.digDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.trailHalfLife") { ants.trailHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digHalfLife") { ants.digHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.buildDeposit") { ants.buildDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.buildLifetime") { ants.buildLifetime = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.buildBoost") { ants.buildBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.buildFollow") { ants.buildFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.enabled") { motion.enabled = B(v); return true; }
    if (k == "motion.walkBout") { motion.walkBout = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.stopTime") { motion.stopTime = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.groomShare") { motion.groomShare = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.groomTime") { motion.groomTime = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.meetRate") { motion.meetRate = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.meetTime") { motion.meetTime = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.carryFocus") { motion.carryFocus = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.restSlow") { motion.restSlow = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.restPause") { motion.restPause = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.speedJitter") { motion.speedJitter = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.rampTime") { motion.rampTime = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.surfaceSpeed") { motion.surfaceSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.nestSpeed") { motion.nestSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.maxBoost") { motion.maxBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.keepThroughput") { motion.keepThroughput = B(v); return true; }
    if (k == "motion.meander") { motion.meander = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.meanderWave") { motion.meanderWave = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.wander") { motion.wander = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.follow") { motion.follow = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.strideBodyLengths") { motion.strideBodyLengths = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.maxStepHz") { motion.maxStepHz = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.antennaHz") { motion.antennaHz = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.antennaSearchHz") { motion.antennaSearchHz = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.bodyPush") { motion.bodyPush = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.detailDistance") { motion.detailDistance = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.maxDetailed") { motion.maxDetailed = std::atoi(v.c_str()); return true; }
    if (k == "food.enabled") { motion.food.enabled = B(v); return true; }
    if (k == "food.cropCapacity") { motion.food.cropCapacity = (float)std::atof(v.c_str()); return true; }
    if (k == "food.drinkRate") { motion.food.drinkRate = (float)std::atof(v.c_str()); return true; }
    if (k == "food.shareRate") { motion.food.shareRate = (float)std::atof(v.c_str()); return true; }
    if (k == "food.minShareTime") { motion.food.minShareTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.hungerTime") { motion.food.hungerTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.queenHungerTime") { motion.food.queenHungerTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.digestRate") { motion.food.digestRate = (float)std::atof(v.c_str()); return true; }
    if (k == "food.ownNeed") { motion.food.ownNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "food.begThreshold") { motion.food.begThreshold = (float)std::atof(v.c_str()); return true; }
    if (k == "food.solicitRate") { motion.food.solicitRate = (float)std::atof(v.c_str()); return true; }
    if (k == "food.giveFed") { motion.food.giveFed = (float)std::atof(v.c_str()); return true; }
    if (k == "food.giveStarved") { motion.food.giveStarved = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaHungerTime") { motion.food.larvaHungerTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaMeal") { motion.food.larvaMeal = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaNeed") { motion.food.larvaNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaFeedTime") { motion.food.larvaFeedTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaFeedRate") { motion.food.larvaFeedRate = (float)std::atof(v.c_str()); return true; }
    if (k == "food.starveSlow") { motion.food.starveSlow = (float)std::atof(v.c_str()); return true; }
    if (k == "food.sourceX") { motion.food.sourceX = (float)std::atof(v.c_str()); return true; }
    if (k == "food.sourceZ") { motion.food.sourceZ = (float)std::atof(v.c_str()); return true; }
    if (k == "food.sourceVolume") { motion.food.sourceVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "food.refillTime") { motion.food.refillTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.sourceRadius") { motion.food.sourceRadius = (float)std::atof(v.c_str()); return true; }
    if (k == "food.allogroomRate") { motion.food.allogroomRate = (float)std::atof(v.c_str()); return true; }
    if (k == "food.allogroomTime") { motion.food.allogroomTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.contactCells") { motion.food.contactCells = (float)std::atof(v.c_str()); return true; }
    if (k == "cellSize") { soil.cellSize = (float)std::atof(v.c_str()); return true; }
    if (k == "sizeX") { soil.sizeX = std::atoi(v.c_str()); return true; }
    if (k == "sizeY") { soil.sizeY = std::atoi(v.c_str()); return true; }
    if (k == "sizeZ") { soil.sizeZ = std::atoi(v.c_str()); return true; }
    if (k == "soilHeight") { soil.soilHeight = std::atoi(v.c_str()); return true; }
    if (k == "startMoisture") { soil.startMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "collapseRate") { soil.collapseRate = (float)std::atof(v.c_str()); return true; }
    if (k == "supportNeeded") { soil.supportNeeded = (float)std::atof(v.c_str()); return true; }
    if (k == "looseStickMoisture") { soil.looseStickMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "crumbleMoisture") { soil.crumbleMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "slideMoisture") { soil.slideMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "mudMoisture") { soil.mudMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "slideRate") { soil.slideRate = (float)std::atof(v.c_str()); return true; }
    if (k == "archStrength") { soil.archStrength = (float)std::atof(v.c_str()); return true; }
    if (k == "archExponent") { soil.archExponent = (float)std::atof(v.c_str()); return true; }
    if (k == "diffusion") { soil.diffusion = (float)std::atof(v.c_str()); return true; }
    if (k == "gravityFlow") { soil.gravityFlow = (float)std::atof(v.c_str()); return true; }
    if (k == "fieldCapacity") { soil.fieldCapacity = (float)std::atof(v.c_str()); return true; }
    if (k == "evaporation") { soil.evaporation = (float)std::atof(v.c_str()); return true; }
    if (k == "looseDrying") { soil.looseDrying = (float)std::atof(v.c_str()); return true; }
    if (k == "looseContact") { soil.looseContact = (float)std::atof(v.c_str()); return true; }
    if (k == "antCount") { ants.antCount = std::atoi(v.c_str()); return true; }
    if (k == "traitSpread") { ants.traitSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "colonyGrows") { ants.colonyGrows = B(v); return true; }
    if (k == "startWorkers") { ants.startWorkers = std::atoi(v.c_str()); return true; }
    if (k == "nestStart") { ants.nestStart = NS(v); return true; }
    if (k == "foundAtGlass") { ants.foundAtGlass = (float)std::atof(v.c_str()); return true; }
    if (k == "hatchSeconds") { ants.hatchSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "antSpeed") { ants.antSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "eggSeconds") { ants.eggSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaSeconds") { ants.larvaSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaSeconds") { ants.pupaSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "broodVolume") { ants.broodVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "queenVolume") { ants.queenVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "nurseVolume") { ants.nurseVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "nurseAge") { ants.nurseAge = (float)std::atof(v.c_str()); return true; }
    if (k == "workRate") { ants.workRate = (float)std::atof(v.c_str()); return true; }
    if (k == "stopRate") { ants.stopRate = (float)std::atof(v.c_str()); return true; }
    if (k == "thresholdMin") { ants.thresholdMin = (float)std::atof(v.c_str()); return true; }
    if (k == "thresholdMax") { ants.thresholdMax = (float)std::atof(v.c_str()); return true; }
    if (k == "nurseThreshold") { ants.nurseThreshold = (float)std::atof(v.c_str()); return true; }
    if (k == "callowAge") { ants.callowAge = (float)std::atof(v.c_str()); return true; }
    if (k == "foragerAge") { ants.foragerAge = (float)std::atof(v.c_str()); return true; }
    if (k == "forageRate") { ants.forageRate = (float)std::atof(v.c_str()); return true; }
    if (k == "forageTime") { ants.forageTime = (float)std::atof(v.c_str()); return true; }
    if (k == "workerLifespan") { ants.workerLifespan = (float)std::atof(v.c_str()); return true; }
    if (k == "lifeSpread") { ants.lifeSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "hungerForage") { ants.hungerForage = (float)std::atof(v.c_str()); return true; }
    if (k == "recruitRate") { ants.recruitRate = (float)std::atof(v.c_str()); return true; }
    if (k == "recruitTime") { ants.recruitTime = (float)std::atof(v.c_str()); return true; }
    if (k == "fidelityRate") { ants.fidelityRate = (float)std::atof(v.c_str()); return true; }
    if (k == "memoryFollow") { ants.memoryFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "foodSmell") { ants.foodSmell = (float)std::atof(v.c_str()); return true; }
    if (k == "foodTrailDeposit") { ants.foodTrailDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "foodTrailFollow") { ants.foodTrailFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "foodTrailHalfLife") { ants.foodTrailHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "naniticWorkers") { ants.naniticWorkers = std::atoi(v.c_str()); return true; }
    if (k == "naniticSize") { ants.naniticSize = (float)std::atof(v.c_str()); return true; }
    if (k == "sizeSpread") { ants.sizeSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "baseCapacity") { ants.baseCapacity = std::atoi(v.c_str()); return true; }
    if (k == "broodMoveRate") { ants.broodMoveRate = (float)std::atof(v.c_str()); return true; }
    if (k == "queenMoveWorkers") { ants.queenMoveWorkers = std::atoi(v.c_str()); return true; }
    if (k == "queenMoveDepth") { ants.queenMoveDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaChamberSwitch") { ants.pupaChamberSwitch = (float)std::atof(v.c_str()); return true; }
    if (k == "digDuration") { ants.digDuration = (float)std::atof(v.c_str()); return true; }
    if (k == "digChance") { ants.digChance = (float)std::atof(v.c_str()); return true; }
    if (k == "digPheromoneBoost") { ants.digPheromoneBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "branchChance") { ants.branchChance = (float)std::atof(v.c_str()); return true; }
    if (k == "tipSharpness") { ants.tipSharpness = (float)std::atof(v.c_str()); return true; }
    if (k == "tunnelWidth") { ants.tunnelWidth = (float)std::atof(v.c_str()); return true; }
    if (k == "tunnelSizeWidth") { ants.tunnelSizeWidth = (float)std::atof(v.c_str()); return true; }
    if (k == "tunnelWidthSpread") { ants.tunnelWidthSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "slope") { ants.slope = (float)std::atof(v.c_str()); return true; }
    if (k == "slopeWidth") { ants.slopeWidth = (float)std::atof(v.c_str()); return true; }
    if (k == "mergeAvoid") { ants.mergeAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "glassStick") { ants.glassStick = (float)std::atof(v.c_str()); return true; }
    if (k == "bottomMargin") { ants.bottomMargin = (float)std::atof(v.c_str()); return true; }
    if (k == "targetDepth") { ants.targetDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "deepSlope") { ants.deepSlope = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberRadiusMin") { ants.chamberRadiusMin = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberRadiusMax") { ants.chamberRadiusMax = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberHeight") { ants.chamberHeight = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberSpacing") { ants.chamberSpacing = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberMinDepth") { ants.chamberMinDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberChance") { ants.chamberChance = (float)std::atof(v.c_str()); return true; }
    if (k == "tipChamberChance") { ants.tipChamberChance = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberDig") { ants.chamberDig = (float)std::atof(v.c_str()); return true; }
    if (k == "restVolume") { ants.restVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "exitDig") { ants.exitDig = (float)std::atof(v.c_str()); return true; }
    if (k == "exitDemand") { ants.exitDemand = (float)std::atof(v.c_str()); return true; }
    if (k == "entranceDepth") { ants.entranceDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "entranceChance") { ants.entranceChance = (float)std::atof(v.c_str()); return true; }
    if (k == "exitLength") { ants.exitLength = std::atoi(v.c_str()); return true; }
    if (k == "glassOpenness") { ants.glassOpenness = (float)std::atof(v.c_str()); return true; }
    if (k == "forwardDig") { ants.forwardDig = (float)std::atof(v.c_str()); return true; }
    if (k == "wallBoost") { ants.wallBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "dropChance") { ants.dropChance = (float)std::atof(v.c_str()); return true; }
    if (k == "moundBoost") { ants.moundBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "dumpSide") { ants.dumpSide = (float)std::atof(v.c_str()); return true; }
    if (k == "entranceAvoid") { ants.entranceAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "entranceClear") { ants.entranceClear = (float)std::atof(v.c_str()); return true; }
    if (k == "clearDig") { ants.clearDig = (float)std::atof(v.c_str()); return true; }
    if (k == "maxCarryTime") { ants.maxCarryTime = (float)std::atof(v.c_str()); return true; }
    if (k == "trappedDrop") { ants.trappedDrop = (float)std::atof(v.c_str()); return true; }
    if (k == "minSurfaceSteps") { ants.minSurfaceSteps = std::atoi(v.c_str()); return true; }
    if (k == "persistence") { ants.persistence = (float)std::atof(v.c_str()); return true; }
    if (k == "surfacePersistence") { ants.surfacePersistence = (float)std::atof(v.c_str()); return true; }
    if (k == "upBias") { ants.upBias = (float)std::atof(v.c_str()); return true; }
    if (k == "homeBias") { ants.homeBias = (float)std::atof(v.c_str()); return true; }
    if (k == "downBias") { ants.downBias = (float)std::atof(v.c_str()); return true; }
    if (k == "navigate") { ants.navigate = (float)std::atof(v.c_str()); return true; }
    if (k == "restPause") { ants.restPause = (float)std::atof(v.c_str()); return true; }
    if (k == "trailFollow") { ants.trailFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "digFollow") { ants.digFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "minClearance") { ants.minClearance = std::atoi(v.c_str()); return true; }
    if (k == "glassWalk") { ants.glassWalk = (float)std::atof(v.c_str()); return true; }
    if (k == "nestVolumePerAnt") { ants.nestVolumePerAnt = (float)std::atof(v.c_str()); return true; }
    if (k == "crowdAvoid") { ants.crowdAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "crowding") { ants.crowding = (float)std::atof(v.c_str()); return true; }
    if (k == "trailDeposit") { ants.trailDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "digDeposit") { ants.digDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "trailHalfLife") { ants.trailHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "digHalfLife") { ants.digHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "buildDeposit") { ants.buildDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "buildLifetime") { ants.buildLifetime = (float)std::atof(v.c_str()); return true; }
    if (k == "buildBoost") { ants.buildBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "buildFollow") { ants.buildFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "enabled") { motion.enabled = B(v); return true; }
    if (k == "walkBout") { motion.walkBout = (float)std::atof(v.c_str()); return true; }
    if (k == "stopTime") { motion.stopTime = (float)std::atof(v.c_str()); return true; }
    if (k == "groomShare") { motion.groomShare = (float)std::atof(v.c_str()); return true; }
    if (k == "groomTime") { motion.groomTime = (float)std::atof(v.c_str()); return true; }
    if (k == "meetRate") { motion.meetRate = (float)std::atof(v.c_str()); return true; }
    if (k == "meetTime") { motion.meetTime = (float)std::atof(v.c_str()); return true; }
    if (k == "carryFocus") { motion.carryFocus = (float)std::atof(v.c_str()); return true; }
    if (k == "restSlow") { motion.restSlow = (float)std::atof(v.c_str()); return true; }
    if (k == "speedJitter") { motion.speedJitter = (float)std::atof(v.c_str()); return true; }
    if (k == "rampTime") { motion.rampTime = (float)std::atof(v.c_str()); return true; }
    if (k == "surfaceSpeed") { motion.surfaceSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "nestSpeed") { motion.nestSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "maxBoost") { motion.maxBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "keepThroughput") { motion.keepThroughput = B(v); return true; }
    if (k == "meander") { motion.meander = (float)std::atof(v.c_str()); return true; }
    if (k == "meanderWave") { motion.meanderWave = (float)std::atof(v.c_str()); return true; }
    if (k == "wander") { motion.wander = (float)std::atof(v.c_str()); return true; }
    if (k == "follow") { motion.follow = (float)std::atof(v.c_str()); return true; }
    if (k == "strideBodyLengths") { motion.strideBodyLengths = (float)std::atof(v.c_str()); return true; }
    if (k == "maxStepHz") { motion.maxStepHz = (float)std::atof(v.c_str()); return true; }
    if (k == "antennaHz") { motion.antennaHz = (float)std::atof(v.c_str()); return true; }
    if (k == "antennaSearchHz") { motion.antennaSearchHz = (float)std::atof(v.c_str()); return true; }
    if (k == "bodyPush") { motion.bodyPush = (float)std::atof(v.c_str()); return true; }
    if (k == "detailDistance") { motion.detailDistance = (float)std::atof(v.c_str()); return true; }
    if (k == "maxDetailed") { motion.maxDetailed = std::atoi(v.c_str()); return true; }
    if (k == "cropCapacity") { motion.food.cropCapacity = (float)std::atof(v.c_str()); return true; }
    if (k == "drinkRate") { motion.food.drinkRate = (float)std::atof(v.c_str()); return true; }
    if (k == "shareRate") { motion.food.shareRate = (float)std::atof(v.c_str()); return true; }
    if (k == "minShareTime") { motion.food.minShareTime = (float)std::atof(v.c_str()); return true; }
    if (k == "hungerTime") { motion.food.hungerTime = (float)std::atof(v.c_str()); return true; }
    if (k == "queenHungerTime") { motion.food.queenHungerTime = (float)std::atof(v.c_str()); return true; }
    if (k == "digestRate") { motion.food.digestRate = (float)std::atof(v.c_str()); return true; }
    if (k == "ownNeed") { motion.food.ownNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "begThreshold") { motion.food.begThreshold = (float)std::atof(v.c_str()); return true; }
    if (k == "solicitRate") { motion.food.solicitRate = (float)std::atof(v.c_str()); return true; }
    if (k == "giveFed") { motion.food.giveFed = (float)std::atof(v.c_str()); return true; }
    if (k == "giveStarved") { motion.food.giveStarved = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaHungerTime") { motion.food.larvaHungerTime = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaMeal") { motion.food.larvaMeal = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaNeed") { motion.food.larvaNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaFeedTime") { motion.food.larvaFeedTime = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaFeedRate") { motion.food.larvaFeedRate = (float)std::atof(v.c_str()); return true; }
    if (k == "starveSlow") { motion.food.starveSlow = (float)std::atof(v.c_str()); return true; }
    if (k == "sourceX") { motion.food.sourceX = (float)std::atof(v.c_str()); return true; }
    if (k == "sourceZ") { motion.food.sourceZ = (float)std::atof(v.c_str()); return true; }
    if (k == "sourceVolume") { motion.food.sourceVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "refillTime") { motion.food.refillTime = (float)std::atof(v.c_str()); return true; }
    if (k == "sourceRadius") { motion.food.sourceRadius = (float)std::atof(v.c_str()); return true; }
    if (k == "allogroomRate") { motion.food.allogroomRate = (float)std::atof(v.c_str()); return true; }
    if (k == "allogroomTime") { motion.food.allogroomTime = (float)std::atof(v.c_str()); return true; }
    if (k == "contactCells") { motion.food.contactCells = (float)std::atof(v.c_str()); return true; }
    err = "Unbekannter Wert '" + k + "' (siehe antsim params)";
    return false;
}

void ListSettings(SoilSettings& soil, AntSettings& ants, MotionSettings& motion)
{
    std::printf("# SoilSettings\n");
    std::printf("cellSize = " "%g" "\n", (double)soil.cellSize);
    std::printf("sizeX = " "%d" "\n", soil.sizeX);
    std::printf("sizeY = " "%d" "\n", soil.sizeY);
    std::printf("sizeZ = " "%d" "\n", soil.sizeZ);
    std::printf("soilHeight = " "%d" "\n", soil.soilHeight);
    std::printf("startMoisture = " "%g" "\n", (double)soil.startMoisture);
    std::printf("collapseRate = " "%g" "\n", (double)soil.collapseRate);
    std::printf("supportNeeded = " "%g" "\n", (double)soil.supportNeeded);
    std::printf("looseStickMoisture = " "%g" "\n", (double)soil.looseStickMoisture);
    std::printf("crumbleMoisture = " "%g" "\n", (double)soil.crumbleMoisture);
    std::printf("slideMoisture = " "%g" "\n", (double)soil.slideMoisture);
    std::printf("mudMoisture = " "%g" "\n", (double)soil.mudMoisture);
    std::printf("slideRate = " "%g" "\n", (double)soil.slideRate);
    std::printf("archStrength = " "%g" "\n", (double)soil.archStrength);
    std::printf("archExponent = " "%g" "\n", (double)soil.archExponent);
    std::printf("diffusion = " "%g" "\n", (double)soil.diffusion);
    std::printf("gravityFlow = " "%g" "\n", (double)soil.gravityFlow);
    std::printf("fieldCapacity = " "%g" "\n", (double)soil.fieldCapacity);
    std::printf("evaporation = " "%g" "\n", (double)soil.evaporation);
    std::printf("looseDrying = " "%g" "\n", (double)soil.looseDrying);
    std::printf("looseContact = " "%g" "\n", (double)soil.looseContact);
    std::printf("# AntSettings\n");
    std::printf("antCount = " "%d" "\n", ants.antCount);
    std::printf("traitSpread = " "%g" "\n", (double)ants.traitSpread);
    std::printf("colonyGrows = " "%s" "\n", ants.colonyGrows ? "true" : "false");
    std::printf("startWorkers = " "%d" "\n", ants.startWorkers);
    std::printf("nestStart = " "%d" "\n", (int)ants.nestStart);
    std::printf("foundAtGlass = " "%g" "\n", (double)ants.foundAtGlass);
    std::printf("hatchSeconds = " "%g" "\n", (double)ants.hatchSeconds);
    std::printf("antSpeed = " "%g" "\n", (double)ants.antSpeed);
    std::printf("eggSeconds = " "%g" "\n", (double)ants.eggSeconds);
    std::printf("larvaSeconds = " "%g" "\n", (double)ants.larvaSeconds);
    std::printf("pupaSeconds = " "%g" "\n", (double)ants.pupaSeconds);
    std::printf("broodVolume = " "%g" "\n", (double)ants.broodVolume);
    std::printf("queenVolume = " "%g" "\n", (double)ants.queenVolume);
    std::printf("nurseVolume = " "%g" "\n", (double)ants.nurseVolume);
    std::printf("nurseAge = " "%g" "\n", (double)ants.nurseAge);
    std::printf("workRate = " "%g" "\n", (double)ants.workRate);
    std::printf("stopRate = " "%g" "\n", (double)ants.stopRate);
    std::printf("thresholdMin = " "%g" "\n", (double)ants.thresholdMin);
    std::printf("thresholdMax = " "%g" "\n", (double)ants.thresholdMax);
    std::printf("nurseThreshold = " "%g" "\n", (double)ants.nurseThreshold);
    std::printf("callowAge = " "%g" "\n", (double)ants.callowAge);
    std::printf("foragerAge = " "%g" "\n", (double)ants.foragerAge);
    std::printf("forageRate = " "%g" "\n", (double)ants.forageRate);
    std::printf("forageTime = " "%g" "\n", (double)ants.forageTime);
    std::printf("workerLifespan = " "%g" "\n", (double)ants.workerLifespan);
    std::printf("lifeSpread = " "%g" "\n", (double)ants.lifeSpread);
    std::printf("hungerForage = " "%g" "\n", (double)ants.hungerForage);
    std::printf("recruitRate = " "%g" "\n", (double)ants.recruitRate);
    std::printf("recruitTime = " "%g" "\n", (double)ants.recruitTime);
    std::printf("fidelityRate = " "%g" "\n", (double)ants.fidelityRate);
    std::printf("memoryFollow = " "%g" "\n", (double)ants.memoryFollow);
    std::printf("foodSmell = " "%g" "\n", (double)ants.foodSmell);
    std::printf("foodTrailDeposit = " "%g" "\n", (double)ants.foodTrailDeposit);
    std::printf("foodTrailFollow = " "%g" "\n", (double)ants.foodTrailFollow);
    std::printf("foodTrailHalfLife = " "%g" "\n", (double)ants.foodTrailHalfLife);
    std::printf("naniticWorkers = " "%d" "\n", ants.naniticWorkers);
    std::printf("naniticSize = " "%g" "\n", (double)ants.naniticSize);
    std::printf("sizeSpread = " "%g" "\n", (double)ants.sizeSpread);
    std::printf("baseCapacity = " "%d" "\n", ants.baseCapacity);
    std::printf("broodMoveRate = " "%g" "\n", (double)ants.broodMoveRate);
    std::printf("queenMoveWorkers = " "%d" "\n", ants.queenMoveWorkers);
    std::printf("queenMoveDepth = " "%g" "\n", (double)ants.queenMoveDepth);
    std::printf("pupaChamberSwitch = " "%g" "\n", (double)ants.pupaChamberSwitch);
    std::printf("digDuration = " "%g" "\n", (double)ants.digDuration);
    std::printf("digChance = " "%g" "\n", (double)ants.digChance);
    std::printf("digPheromoneBoost = " "%g" "\n", (double)ants.digPheromoneBoost);
    std::printf("branchChance = " "%g" "\n", (double)ants.branchChance);
    std::printf("tipSharpness = " "%g" "\n", (double)ants.tipSharpness);
    std::printf("tunnelWidth = " "%g" "\n", (double)ants.tunnelWidth);
    std::printf("tunnelSizeWidth = " "%g" "\n", (double)ants.tunnelSizeWidth);
    std::printf("tunnelWidthSpread = " "%g" "\n", (double)ants.tunnelWidthSpread);
    std::printf("slope = " "%g" "\n", (double)ants.slope);
    std::printf("slopeWidth = " "%g" "\n", (double)ants.slopeWidth);
    std::printf("mergeAvoid = " "%g" "\n", (double)ants.mergeAvoid);
    std::printf("glassStick = " "%g" "\n", (double)ants.glassStick);
    std::printf("bottomMargin = " "%g" "\n", (double)ants.bottomMargin);
    std::printf("targetDepth = " "%g" "\n", (double)ants.targetDepth);
    std::printf("deepSlope = " "%g" "\n", (double)ants.deepSlope);
    std::printf("chamberRadiusMin = " "%g" "\n", (double)ants.chamberRadiusMin);
    std::printf("chamberRadiusMax = " "%g" "\n", (double)ants.chamberRadiusMax);
    std::printf("chamberHeight = " "%g" "\n", (double)ants.chamberHeight);
    std::printf("chamberSpacing = " "%g" "\n", (double)ants.chamberSpacing);
    std::printf("chamberMinDepth = " "%g" "\n", (double)ants.chamberMinDepth);
    std::printf("chamberChance = " "%g" "\n", (double)ants.chamberChance);
    std::printf("tipChamberChance = " "%g" "\n", (double)ants.tipChamberChance);
    std::printf("chamberDig = " "%g" "\n", (double)ants.chamberDig);
    std::printf("restVolume = " "%g" "\n", (double)ants.restVolume);
    std::printf("exitDig = " "%g" "\n", (double)ants.exitDig);
    std::printf("exitDemand = " "%g" "\n", (double)ants.exitDemand);
    std::printf("entranceDepth = " "%g" "\n", (double)ants.entranceDepth);
    std::printf("entranceChance = " "%g" "\n", (double)ants.entranceChance);
    std::printf("exitLength = " "%d" "\n", ants.exitLength);
    std::printf("glassOpenness = " "%g" "\n", (double)ants.glassOpenness);
    std::printf("forwardDig = " "%g" "\n", (double)ants.forwardDig);
    std::printf("wallBoost = " "%g" "\n", (double)ants.wallBoost);
    std::printf("dropChance = " "%g" "\n", (double)ants.dropChance);
    std::printf("moundBoost = " "%g" "\n", (double)ants.moundBoost);
    std::printf("dumpSide = " "%g" "\n", (double)ants.dumpSide);
    std::printf("entranceAvoid = " "%g" "\n", (double)ants.entranceAvoid);
    std::printf("entranceClear = " "%g" "\n", (double)ants.entranceClear);
    std::printf("clearDig = " "%g" "\n", (double)ants.clearDig);
    std::printf("maxCarryTime = " "%g" "\n", (double)ants.maxCarryTime);
    std::printf("trappedDrop = " "%g" "\n", (double)ants.trappedDrop);
    std::printf("minSurfaceSteps = " "%d" "\n", ants.minSurfaceSteps);
    std::printf("persistence = " "%g" "\n", (double)ants.persistence);
    std::printf("surfacePersistence = " "%g" "\n", (double)ants.surfacePersistence);
    std::printf("upBias = " "%g" "\n", (double)ants.upBias);
    std::printf("homeBias = " "%g" "\n", (double)ants.homeBias);
    std::printf("downBias = " "%g" "\n", (double)ants.downBias);
    std::printf("navigate = " "%g" "\n", (double)ants.navigate);
    std::printf("restPause = " "%g" "\n", (double)ants.restPause);
    std::printf("trailFollow = " "%g" "\n", (double)ants.trailFollow);
    std::printf("digFollow = " "%g" "\n", (double)ants.digFollow);
    std::printf("minClearance = " "%d" "\n", ants.minClearance);
    std::printf("glassWalk = " "%g" "\n", (double)ants.glassWalk);
    std::printf("nestVolumePerAnt = " "%g" "\n", (double)ants.nestVolumePerAnt);
    std::printf("crowdAvoid = " "%g" "\n", (double)ants.crowdAvoid);
    std::printf("crowding = " "%g" "\n", (double)ants.crowding);
    std::printf("trailDeposit = " "%g" "\n", (double)ants.trailDeposit);
    std::printf("digDeposit = " "%g" "\n", (double)ants.digDeposit);
    std::printf("trailHalfLife = " "%g" "\n", (double)ants.trailHalfLife);
    std::printf("digHalfLife = " "%g" "\n", (double)ants.digHalfLife);
    std::printf("buildDeposit = " "%g" "\n", (double)ants.buildDeposit);
    std::printf("buildLifetime = " "%g" "\n", (double)ants.buildLifetime);
    std::printf("buildBoost = " "%g" "\n", (double)ants.buildBoost);
    std::printf("buildFollow = " "%g" "\n", (double)ants.buildFollow);
    std::printf("# MotionSettings\n");
    std::printf("enabled = " "%s" "\n", motion.enabled ? "true" : "false");
    std::printf("walkBout = " "%g" "\n", (double)motion.walkBout);
    std::printf("stopTime = " "%g" "\n", (double)motion.stopTime);
    std::printf("groomShare = " "%g" "\n", (double)motion.groomShare);
    std::printf("groomTime = " "%g" "\n", (double)motion.groomTime);
    std::printf("meetRate = " "%g" "\n", (double)motion.meetRate);
    std::printf("meetTime = " "%g" "\n", (double)motion.meetTime);
    std::printf("carryFocus = " "%g" "\n", (double)motion.carryFocus);
    std::printf("restSlow = " "%g" "\n", (double)motion.restSlow);
    std::printf("speedJitter = " "%g" "\n", (double)motion.speedJitter);
    std::printf("rampTime = " "%g" "\n", (double)motion.rampTime);
    std::printf("surfaceSpeed = " "%g" "\n", (double)motion.surfaceSpeed);
    std::printf("nestSpeed = " "%g" "\n", (double)motion.nestSpeed);
    std::printf("maxBoost = " "%g" "\n", (double)motion.maxBoost);
    std::printf("keepThroughput = " "%s" "\n", motion.keepThroughput ? "true" : "false");
    std::printf("meander = " "%g" "\n", (double)motion.meander);
    std::printf("meanderWave = " "%g" "\n", (double)motion.meanderWave);
    std::printf("wander = " "%g" "\n", (double)motion.wander);
    std::printf("follow = " "%g" "\n", (double)motion.follow);
    std::printf("strideBodyLengths = " "%g" "\n", (double)motion.strideBodyLengths);
    std::printf("maxStepHz = " "%g" "\n", (double)motion.maxStepHz);
    std::printf("antennaHz = " "%g" "\n", (double)motion.antennaHz);
    std::printf("antennaSearchHz = " "%g" "\n", (double)motion.antennaSearchHz);
    std::printf("bodyPush = " "%g" "\n", (double)motion.bodyPush);
    std::printf("detailDistance = " "%g" "\n", (double)motion.detailDistance);
    std::printf("maxDetailed = " "%d" "\n", motion.maxDetailed);
    std::printf("# FoodSettings\n");
    std::printf("cropCapacity = " "%g" "\n", (double)motion.food.cropCapacity);
    std::printf("drinkRate = " "%g" "\n", (double)motion.food.drinkRate);
    std::printf("shareRate = " "%g" "\n", (double)motion.food.shareRate);
    std::printf("minShareTime = " "%g" "\n", (double)motion.food.minShareTime);
    std::printf("hungerTime = " "%g" "\n", (double)motion.food.hungerTime);
    std::printf("queenHungerTime = " "%g" "\n", (double)motion.food.queenHungerTime);
    std::printf("digestRate = " "%g" "\n", (double)motion.food.digestRate);
    std::printf("ownNeed = " "%g" "\n", (double)motion.food.ownNeed);
    std::printf("begThreshold = " "%g" "\n", (double)motion.food.begThreshold);
    std::printf("solicitRate = " "%g" "\n", (double)motion.food.solicitRate);
    std::printf("giveFed = " "%g" "\n", (double)motion.food.giveFed);
    std::printf("giveStarved = " "%g" "\n", (double)motion.food.giveStarved);
    std::printf("larvaHungerTime = " "%g" "\n", (double)motion.food.larvaHungerTime);
    std::printf("larvaMeal = " "%g" "\n", (double)motion.food.larvaMeal);
    std::printf("larvaNeed = " "%g" "\n", (double)motion.food.larvaNeed);
    std::printf("larvaFeedTime = " "%g" "\n", (double)motion.food.larvaFeedTime);
    std::printf("larvaFeedRate = " "%g" "\n", (double)motion.food.larvaFeedRate);
    std::printf("starveSlow = " "%g" "\n", (double)motion.food.starveSlow);
    std::printf("sourceX = " "%g" "\n", (double)motion.food.sourceX);
    std::printf("sourceZ = " "%g" "\n", (double)motion.food.sourceZ);
    std::printf("sourceVolume = " "%g" "\n", (double)motion.food.sourceVolume);
    std::printf("refillTime = " "%g" "\n", (double)motion.food.refillTime);
    std::printf("sourceRadius = " "%g" "\n", (double)motion.food.sourceRadius);
    std::printf("allogroomRate = " "%g" "\n", (double)motion.food.allogroomRate);
    std::printf("allogroomTime = " "%g" "\n", (double)motion.food.allogroomTime);
    std::printf("contactCells = " "%g" "\n", (double)motion.food.contactCells);
}
