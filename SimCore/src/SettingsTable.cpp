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
    if (k == "soil.roundGlass") { soil.roundGlass = B(v); return true; }
    if (k == "soil.startMoisture") { soil.startMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.hillHeight") { soil.hillHeight = (float)std::atof(v.c_str()); return true; }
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
    if (k == "soil.saturatedMoisture") { soil.saturatedMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "soil.noDigDistance") { soil.noDigDistance = std::atoi(v.c_str()); return true; }
    if (k == "soil.saturationWater") { soil.saturationWater = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.antCount") { ants.antCount = std::atoi(v.c_str()); return true; }
    if (k == "ants.traitSpread") { ants.traitSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.colonyGrows") { ants.colonyGrows = B(v); return true; }
    if (k == "ants.startWorkers") { ants.startWorkers = std::atoi(v.c_str()); return true; }
    if (k == "ants.nestStart") { ants.nestStart = NS(v); return true; }
    if (k == "ants.roundNestAtGlass") { ants.roundNestAtGlass = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.foundAtGlass") { ants.foundAtGlass = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.hatchSeconds") { ants.hatchSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.broodRatio") { ants.broodRatio = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.broodMin") { ants.broodMin = std::atoi(v.c_str()); return true; }
    if (k == "ants.startBrood") { ants.startBrood = std::atoi(v.c_str()); return true; }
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
    if (k == "ants.sleepBout") { ants.sleepBout = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.awakeShare") { ants.awakeShare = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nurseAwake") { ants.nurseAwake = (float)std::atof(v.c_str()); return true; }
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
    if (k == "ants.dayLength") { ants.dayLength = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tempMean") { ants.tempMean = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tempSwing") { ants.tempSwing = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tempDepth") { ants.tempDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.pupaTemp") { ants.pupaTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tempSwitch") { ants.tempSwitch = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.larvaGrown") { ants.larvaGrown = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.larvaSwitch") { ants.larvaSwitch = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digDuration") { ants.digDuration = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digSeconds") { ants.digSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.khDrop0") { ants.khDrop0 = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.khDropN") { ants.khDropN = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.khMaxLoads") { ants.khMaxLoads = std::atoi(v.c_str()); return true; }
    if (k == "ants.pressShoulder") { ants.pressShoulder = std::atoi(v.c_str()); return true; }
    if (k == "ants.pressBuild") { ants.pressBuild = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.roofHeight") { ants.roofHeight = std::atoi(v.c_str()); return true; }
    if (k == "ants.khPick") { ants.khPick = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.maxDiggers") { ants.maxDiggers = std::atoi(v.c_str()); return true; }
    if (k == "ants.jamTurn") { ants.jamTurn = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.wetStop") { ants.wetStop = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.wetStopDist") { ants.wetStopDist = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.backfillChance") { ants.backfillChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.backfillDepth") { ants.backfillDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digDryCost") { ants.digDryCost = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digWetCost") { ants.digWetCost = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.quarterLoads") { ants.quarterLoads = B(v); return true; }
    if (k == "ants.bigLoadCapacity") { ants.bigLoadCapacity = std::atoi(v.c_str()); return true; }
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
    if (k == "ants.deepBranch") { ants.deepBranch = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.targetDepth") { ants.targetDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.depthPerSize") { ants.depthPerSize = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.depthPower") { ants.depthPower = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.depthLead") { ants.depthLead = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.depthPerVolume") { ants.depthPerVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.depthLate") { ants.depthLate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.depthLateFrom") { ants.depthLateFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.lateFocus") { ants.lateFocus = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.lateFirst") { ants.lateFirst = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.lateSlope") { ants.lateSlope = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.deepFirst") { ants.deepFirst = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.deepFirstCrowd") { ants.deepFirstCrowd = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.deepFirstUntil") { ants.deepFirstUntil = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.deepFocus") { ants.deepFocus = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.sideFocus") { ants.sideFocus = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryGo") { ants.galleryGo = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryStart") { ants.galleryStart = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryFrom") { ants.galleryFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryFromCrowd") { ants.galleryFromCrowd = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryDeep") { ants.galleryDeep = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryCrew") { ants.galleryCrew = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryWander") { ants.galleryWander = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryGap") { ants.galleryGap = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryOut") { ants.galleryOut = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestVaries") { ants.nestVaries = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryDemand") { ants.galleryDemand = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryReach") { ants.galleryReach = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.shaftReach") { ants.shaftReach = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryHigh") { ants.galleryHigh = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberCrew") { ants.chamberCrew = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberAside") { ants.chamberAside = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryCalm") { ants.galleryCalm = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryRoom") { ants.galleryRoom = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.shaftApart") { ants.shaftApart = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryFork") { ants.galleryFork = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryDown") { ants.galleryDown = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryNest") { ants.galleryNest = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryLoop") { ants.galleryLoop = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.galleryUp") { ants.galleryUp = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.entranceDemand") { ants.entranceDemand = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.entranceApart") { ants.entranceApart = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.deepCrowd") { ants.deepCrowd = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.deepSlope") { ants.deepSlope = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestSizeVaries") { ants.nestSizeVaries = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestDoorsVary") { ants.nestDoorsVary = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberRadiusMin") { ants.chamberRadiusMin = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberRadiusMax") { ants.chamberRadiusMax = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberMain") { ants.chamberMain = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberHeight") { ants.chamberHeight = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.shaftBook") { ants.shaftBook = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.shaftHold") { ants.shaftHold = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.branchHold") { ants.branchHold = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.roomCrew") { ants.roomCrew = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberStart") { ants.chamberStart = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberSide") { ants.chamberSide = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberSpacing") { ants.chamberSpacing = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberLow") { ants.chamberLow = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberMinDepth") { ants.chamberMinDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberChance") { ants.chamberChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.corpseRipe") { ants.corpseRipe = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.corpsePick") { ants.corpsePick = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.middenMinDist") { ants.middenMinDist = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.middenDrop") { ants.middenDrop = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.middenBoost") { ants.middenBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.corpseDecay") { ants.corpseDecay = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.tipChamberChance") { ants.tipChamberChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nicheChance") { ants.nicheChance = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberGap") { ants.chamberGap = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberReach") { ants.chamberReach = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nicheMinDepth") { ants.nicheMinDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nicheFrom") { ants.nicheFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberDig") { ants.chamberDig = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.chamberBook") { ants.chamberBook = std::atoi(v.c_str()); return true; }
    if (k == "ants.tunnelBook") { ants.tunnelBook = (float)std::atof(v.c_str()); return true; }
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
    if (k == "ants.entranceWide") { ants.entranceWide = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.clearDig") { ants.clearDig = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.plugSmell") { ants.plugSmell = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.maxCarryTime") { ants.maxCarryTime = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.trappedDrop") { ants.trappedDrop = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.minSurfaceSteps") { ants.minSurfaceSteps = std::atoi(v.c_str()); return true; }
    if (k == "ants.persistence") { ants.persistence = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.surfacePersistence") { ants.surfacePersistence = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.upBias") { ants.upBias = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.homeBias") { ants.homeBias = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.homeStraight") { ants.homeStraight = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.dumpStraight") { ants.dumpStraight = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.downBias") { ants.downBias = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.navigate") { ants.navigate = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.restPause") { ants.restPause = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.trailFollow") { ants.trailFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digFollow") { ants.digFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.minClearance") { ants.minClearance = std::atoi(v.c_str()); return true; }
    if (k == "ants.glassWalk") { ants.glassWalk = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestVolumePerAnt") { ants.nestVolumePerAnt = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestVolumeFade") { ants.nestVolumeFade = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestWeek") { ants.nestWeek = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestAgeGrow") { ants.nestAgeGrow = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.nestVolumeMin") { ants.nestVolumeMin = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.crowdAvoid") { ants.crowdAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.crowding") { ants.crowding = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.trailDeposit") { ants.trailDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digDeposit") { ants.digDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.trailHalfLife") { ants.trailHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.digHalfLife") { ants.digHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.buildDeposit") { ants.buildDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.buildLifetime") { ants.buildLifetime = (float)std::atof(v.c_str()); return true; }
    if (k == "ants.buildHeat") { ants.buildHeat = (float)std::atof(v.c_str()); return true; }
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
    if (k == "motion.tempSpeed") { motion.tempSpeed = B(v); return true; }
    if (k == "motion.tempQ10") { motion.tempQ10 = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.tempRef") { motion.tempRef = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.tempMin") { motion.tempMin = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.tempMax") { motion.tempMax = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.wallSpeed") { motion.wallSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.slopeSpeed") { motion.slopeSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.tapTime") { motion.tapTime = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.traffic") { motion.traffic = B(v); return true; }
    if (k == "motion.laneAir") { motion.laneAir = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.trafficAvoid") { motion.trafficAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.trafficWall") { motion.trafficWall = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.trafficWait") { motion.trafficWait = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.trafficPush") { motion.trafficPush = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.trafficPushWidth") { motion.trafficPushWidth = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.trafficPushTime") { motion.trafficPushTime = (float)std::atof(v.c_str()); return true; }
    if (k == "motion.trafficPushNest") { motion.trafficPushNest = (float)std::atof(v.c_str()); return true; }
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
    if (k == "motion.collideIterations") { motion.collideIterations = std::atoi(v.c_str()); return true; }
    if (k == "motion.collideSoft") { motion.collideSoft = (float)std::atof(v.c_str()); return true; }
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
    if (k == "food.giveSpread") { motion.food.giveSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "food.begFed") { motion.food.begFed = (float)std::atof(v.c_str()); return true; }
    if (k == "food.giveEase") { motion.food.giveEase = (float)std::atof(v.c_str()); return true; }
    if (k == "food.giveKeep") { motion.food.giveKeep = (float)std::atof(v.c_str()); return true; }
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
    if (k == "food.allogroomSpread") { motion.food.allogroomSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "food.allogroomMax") { motion.food.allogroomMax = (float)std::atof(v.c_str()); return true; }
    if (k == "food.contactCells") { motion.food.contactCells = (float)std::atof(v.c_str()); return true; }
    if (k == "food.bioOn") { motion.food.bioOn = B(v); return true; }
    if (k == "food.cropMax") { motion.food.cropMax = (float)std::atof(v.c_str()); return true; }
    if (k == "food.refVolume") { motion.food.refVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "food.sugarEnergy") { motion.food.sugarEnergy = (float)std::atof(v.c_str()); return true; }
    if (k == "food.restPower") { motion.food.restPower = (float)std::atof(v.c_str()); return true; }
    if (k == "food.walkFactor") { motion.food.walkFactor = (float)std::atof(v.c_str()); return true; }
    if (k == "food.walkDuty") { motion.food.walkDuty = (float)std::atof(v.c_str()); return true; }
    if (k == "food.metabQ10") { motion.food.metabQ10 = (float)std::atof(v.c_str()); return true; }
    if (k == "food.emptyThrottle") { motion.food.emptyThrottle = (float)std::atof(v.c_str()); return true; }
    if (k == "food.fatInside") { motion.food.fatInside = (float)std::atof(v.c_str()); return true; }
    if (k == "food.fatForager") { motion.food.fatForager = (float)std::atof(v.c_str()); return true; }
    if (k == "food.fatShed") { motion.food.fatShed = (float)std::atof(v.c_str()); return true; }
    if (k == "food.fatOldAge") { motion.food.fatOldAge = (float)std::atof(v.c_str()); return true; }
    if (k == "food.proteinEnergy") { motion.food.proteinEnergy = (float)std::atof(v.c_str()); return true; }
    if (k == "food.waterQ10") { motion.food.waterQ10 = (float)std::atof(v.c_str()); return true; }
    if (k == "food.soilWetHum") { motion.food.soilWetHum = (float)std::atof(v.c_str()); return true; }
    if (k == "food.soilDrink") { motion.food.soilDrink = (float)std::atof(v.c_str()); return true; }
    if (k == "food.soilDrinkTo") { motion.food.soilDrinkTo = (float)std::atof(v.c_str()); return true; }
    if (k == "food.insideTrips") { motion.food.insideTrips = (float)std::atof(v.c_str()); return true; }
    if (k == "food.waterLoad") { motion.food.waterLoad = (float)std::atof(v.c_str()); return true; }
    if (k == "food.fatGain") { motion.food.fatGain = (float)std::atof(v.c_str()); return true; }
    if (k == "food.dryDays") { motion.food.dryDays = (float)std::atof(v.c_str()); return true; }
    if (k == "food.nestDays") { motion.food.nestDays = (float)std::atof(v.c_str()); return true; }
    if (k == "food.airDry") { motion.food.airDry = (float)std::atof(v.c_str()); return true; }
    if (k == "food.airHumid") { motion.food.airHumid = (float)std::atof(v.c_str()); return true; }
    if (k == "food.waterPerUl") { motion.food.waterPerUl = (float)std::atof(v.c_str()); return true; }
    if (k == "food.cropDrink") { motion.food.cropDrink = (float)std::atof(v.c_str()); return true; }
    if (k == "food.preyLoad") { motion.food.preyLoad = (float)std::atof(v.c_str()); return true; }
    if (k == "food.preyTime") { motion.food.preyTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.preyChew") { motion.food.preyChew = (float)std::atof(v.c_str()); return true; }
    if (k == "food.bigPreyTime") { motion.food.bigPreyTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.tapTime") { motion.food.tapTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaDays") { motion.food.larvaDays = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaProtein") { motion.food.larvaProtein = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaBite") { motion.food.larvaBite = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaSugarShare") { motion.food.larvaSugarShare = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaSip") { motion.food.larvaSip = (float)std::atof(v.c_str()); return true; }
    if (k == "food.queenLickRate") { motion.food.queenLickRate = (float)std::atof(v.c_str()); return true; }
    if (k == "food.lickTime") { motion.food.lickTime = (float)std::atof(v.c_str()); return true; }
    if (k == "food.larvaFeedBio") { motion.food.larvaFeedBio = (float)std::atof(v.c_str()); return true; }
    if (k == "food.queenProteinFull") { motion.food.queenProteinFull = (float)std::atof(v.c_str()); return true; }
    if (k == "food.queenFoundingUse") { motion.food.queenFoundingUse = (float)std::atof(v.c_str()); return true; }
    if (k == "food.queenProteinUse") { motion.food.queenProteinUse = (float)std::atof(v.c_str()); return true; }
    if (k == "food.pupaFluidFrom") { motion.food.pupaFluidFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "food.pupaFluid") { motion.food.pupaFluid = (float)std::atof(v.c_str()); return true; }
    if (k == "food.pupaFluidProtein") { motion.food.pupaFluidProtein = (float)std::atof(v.c_str()); return true; }
    if (k == "food.pupaFluidRate") { motion.food.pupaFluidRate = (float)std::atof(v.c_str()); return true; }
    if (k == "colony.timeLapse") { ants.colony.timeLapse = (float)std::atof(v.c_str()); return true; }
    if (k == "colony.bookFrom") { ants.colony.bookFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "colony.startWorkerAgeMin") { ants.colony.startWorkerAgeMin = (float)std::atof(v.c_str()); return true; }
    if (k == "colony.startWorkerAgeMax") { ants.colony.startWorkerAgeMax = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.habitatOn") { ants.habitat.habitatOn = B(v); return true; }
    if (k == "habitat.decoOn") { ants.habitat.decoOn = B(v); return true; }
    if (k == "habitat.streamOn") { ants.habitat.streamOn = B(v); return true; }
    if (k == "habitat.streamSlip") { ants.habitat.streamSlip = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.streamPaddle") { ants.habitat.streamPaddle = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.streamHome") { ants.habitat.streamHome = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.biotope") { ants.habitat.biotope = B(v); return true; }
    if (k == "habitat.endless") { ants.habitat.endless = B(v); return true; }
    if (k == "habitat.nestX") { ants.habitat.nestX = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.nestZ") { ants.habitat.nestZ = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.nestDepth") { ants.habitat.nestDepth = std::atoi(v.c_str()); return true; }
    if (k == "habitat.startHollow") { ants.habitat.startHollow = std::atoi(v.c_str()); return true; }
    if (k == "habitat.sugarX") { ants.habitat.sugarX = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.sugarZ") { ants.habitat.sugarZ = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.proteinX") { ants.habitat.proteinX = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.proteinZ") { ants.habitat.proteinZ = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.waterX") { ants.habitat.waterX = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.waterZ") { ants.habitat.waterZ = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.plantX") { ants.habitat.plantX = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.plantZ") { ants.habitat.plantZ = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.lampX") { ants.habitat.lampX = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.lampZ") { ants.habitat.lampZ = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.wetX") { ants.habitat.wetX = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.wetZ") { ants.habitat.wetZ = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.wetLevel") { ants.habitat.wetLevel = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.wetDepth") { ants.habitat.wetDepth = std::atoi(v.c_str()); return true; }
    if (k == "habitat.wetUpper") { ants.habitat.wetUpper = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.middenX") { ants.habitat.middenX = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.middenZ") { ants.habitat.middenZ = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.treatTime") { ants.habitat.treatTime = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.treatEvery") { ants.habitat.treatEvery = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.treatMolar") { ants.habitat.treatMolar = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.sugarMolar") { ants.habitat.sugarMolar = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.sugarVolume") { ants.habitat.sugarVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.waterVolume") { ants.habitat.waterVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.preyCount") { ants.habitat.preyCount = std::atoi(v.c_str()); return true; }
    if (k == "habitat.preyTeam") { ants.habitat.preyTeam = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.preyTough") { ants.habitat.preyTough = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.preyFight") { ants.habitat.preyFight = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.preyWeak") { ants.habitat.preyWeak = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.sugar2On") { ants.habitat.sugar2On = B(v); return true; }
    if (k == "habitat.sugar2X") { ants.habitat.sugar2X = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.sugar2Z") { ants.habitat.sugar2Z = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.sugar2Molar") { ants.habitat.sugar2Molar = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.lightHours") { ants.habitat.lightHours = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.roomTemp") { ants.habitat.roomTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.roomSwing") { ants.habitat.roomSwing = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.heatTemp") { ants.habitat.heatTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.heatMat") { ants.habitat.heatMat = B(v); return true; }
    if (k == "habitat.matContact") { ants.habitat.matContact = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.matBottom") { ants.habitat.matBottom = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.matTop") { ants.habitat.matTop = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.lampRadius") { ants.habitat.lampRadius = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.airHumidity") { ants.habitat.airHumidity = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.pupaDryFrom") { ants.habitat.pupaDryFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.broodDry") { ants.habitat.broodDry = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidStart") { ants.habitat.aphidStart = std::atoi(v.c_str()); return true; }
    if (k == "habitat.aphidMax") { ants.habitat.aphidMax = std::atoi(v.c_str()); return true; }
    if (k == "habitat.aphidMin") { ants.habitat.aphidMin = std::atoi(v.c_str()); return true; }
    if (k == "habitat.honeydewPerDay") { ants.habitat.honeydewPerDay = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.honeydewDrop") { ants.habitat.honeydewDrop = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.honeydewMolar") { ants.habitat.honeydewMolar = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidDoubling") { ants.habitat.aphidDoubling = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidLoss") { ants.habitat.aphidLoss = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidCareTime") { ants.habitat.aphidCareTime = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidEat") { ants.habitat.aphidEat = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidEatSugar") { ants.habitat.aphidEatSugar = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidLarvaBrake") { ants.habitat.aphidLarvaBrake = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidGuards") { ants.habitat.aphidGuards = std::atoi(v.c_str()); return true; }
    if (k == "habitat.aphidGuardTime") { ants.habitat.aphidGuardTime = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.aphidLoyal") { ants.habitat.aphidLoyal = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.mantleOn") { ants.habitat.mantleOn = B(v); return true; }
    if (k == "habitat.mantleHeight") { ants.habitat.mantleHeight = std::atoi(v.c_str()); return true; }
    if (k == "habitat.mantleRadius") { ants.habitat.mantleRadius = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.mantleRate") { ants.habitat.mantleRate = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.beetleOn") { ants.habitat.beetleOn = B(v); return true; }
    if (k == "habitat.beetlePerDay") { ants.habitat.beetlePerDay = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.beetleGap") { ants.habitat.beetleGap = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.beetleStay") { ants.habitat.beetleStay = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.beetleEatTime") { ants.habitat.beetleEatTime = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.beetleAttack") { ants.habitat.beetleAttack = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.beetleBout") { ants.habitat.beetleBout = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.beetleBoutDev") { ants.habitat.beetleBoutDev = (float)std::atof(v.c_str()); return true; }
    if (k == "habitat.beetleAttackers") { ants.habitat.beetleAttackers = std::atoi(v.c_str()); return true; }
    if (k == "habitat.aphidProtein") { ants.habitat.aphidProtein = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.foragingOn") { ants.foraging.foragingOn = B(v); return true; }
    if (k == "foraging.trailLife") { ants.foraging.trailLife = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.trailLongLife") { ants.foraging.trailLongLife = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.trailLongShare") { ants.foraging.trailLongShare = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.trailHeat") { ants.foraging.trailHeat = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.trailDry") { ants.foraging.trailDry = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.forkK") { ants.foraging.forkK = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.trailHalf") { ants.foraging.trailHalf = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.noticeTrail") { ants.foraging.noticeTrail = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.searchFollow") { ants.foraging.searchFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.naiveCap") { ants.foraging.naiveCap = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.trailFollow") { ants.foraging.trailFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.strongFollow") { ants.foraging.strongFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.trailStrong") { ants.foraging.trailStrong = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.exciteFollow") { ants.foraging.exciteFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.exciteHalf") { ants.foraging.exciteHalf = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.uTurn") { ants.foraging.uTurn = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.trailPull") { ants.foraging.trailPull = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.memory1") { ants.foraging.memory1 = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.memory3") { ants.foraging.memory3 = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.returnPoor") { ants.foraging.returnPoor = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.followDark") { ants.foraging.followDark = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.avoidBusy") { ants.foraging.avoidBusy = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.learnDark") { ants.foraging.learnDark = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.homeSpeed") { ants.foraging.homeSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.turnAway") { ants.foraging.turnAway = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.turnBack") { ants.foraging.turnBack = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.memorySpeed") { ants.foraging.memorySpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layChance") { ants.foraging.layChance = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.spurn") { ants.foraging.spurn = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layPoor") { ants.foraging.layPoor = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layProtein") { ants.foraging.layProtein = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layOnTrail") { ants.foraging.layOnTrail = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layRepeat") { ants.foraging.layRepeat = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layRecruited") { ants.foraging.layRecruited = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layWeaker") { ants.foraging.layWeaker = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layDark") { ants.foraging.layDark = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.crowdHalf") { ants.foraging.crowdHalf = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.homeSaturation") { ants.foraging.homeSaturation = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.seekWater") { ants.foraging.seekWater = B(v); return true; }
    if (k == "foraging.layProteinNeed") { ants.foraging.layProteinNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.leanFat") { ants.foraging.leanFat = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.leanDays") { ants.foraging.leanDays = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.seekProtein") { ants.foraging.seekProtein = B(v); return true; }
    if (k == "foraging.seekAphids") { ants.foraging.seekAphids = B(v); return true; }
    if (k == "foraging.fetchWater") { ants.foraging.fetchWater = B(v); return true; }
    if (k == "foraging.broodHumid") { ants.foraging.broodHumid = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.broodWater") { ants.foraging.broodWater = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.thirst") { ants.foraging.thirst = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.proteinShare") { ants.foraging.proteinShare = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.kindLoyal") { ants.foraging.kindLoyal = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.proteinStock") { ants.foraging.proteinStock = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.proteinMemory") { ants.foraging.proteinMemory = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.bigPrey") { ants.foraging.bigPrey = B(v); return true; }
    if (k == "foraging.callPrey") { ants.foraging.callPrey = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.aphidWait") { ants.foraging.aphidWait = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.openSpeed") { ants.foraging.openSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.searchPull") { ants.foraging.searchPull = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.callGroup") { ants.foraging.callGroup = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.callRange") { ants.foraging.callRange = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.layBigPrey") { ants.foraging.layBigPrey = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.callCrowd") { ants.foraging.callCrowd = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.treatGroup") { ants.foraging.treatGroup = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.treatShare") { ants.foraging.treatShare = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.vainHunt") { ants.foraging.vainHunt = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.proteinRefuse") { ants.foraging.proteinRefuse = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.startRate") { ants.foraging.startRate = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.goAgain") { ants.foraging.goAgain = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.knownSated") { ants.foraging.knownSated = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.knownRate") { ants.foraging.knownRate = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.noviceTrips") { ants.foraging.noviceTrips = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.noviceRate") { ants.foraging.noviceRate = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.noviceQuota") { ants.foraging.noviceQuota = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.noviceStill") { ants.foraging.noviceStill = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.exciteTime") { ants.foraging.exciteTime = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.exciteRange") { ants.foraging.exciteRange = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.waitHunger") { ants.foraging.waitHunger = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.nightStart") { ants.foraging.nightStart = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.unrestScout") { ants.foraging.unrestScout = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.unrestSearch") { ants.foraging.unrestSearch = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.scoutTime") { ants.foraging.scoutTime = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.smellFood") { ants.foraging.smellFood = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.sensePrey") { ants.foraging.sensePrey = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.detourAfter") { ants.foraging.detourAfter = std::atoi(v.c_str()); return true; }
    if (k == "foraging.detourSteps") { ants.foraging.detourSteps = std::atoi(v.c_str()); return true; }
    if (k == "foraging.smellWater") { ants.foraging.smellWater = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.tubeSense") { ants.foraging.tubeSense = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.tubeCurious") { ants.foraging.tubeCurious = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.coldStop") { ants.foraging.coldStop = (float)std::atof(v.c_str()); return true; }
    if (k == "foraging.hotStop") { ants.foraging.hotStop = (float)std::atof(v.c_str()); return true; }
    if (k == "year.yearOn") { ants.year.yearOn = B(v); return true; }
    if (k == "year.startStage") { ants.year.startStage = std::atoi(v.c_str()); return true; }
    if (k == "year.startSkipDays") { ants.year.startSkipDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.tubeDays") { ants.year.tubeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.startLarvae") { ants.year.startLarvae = std::atoi(v.c_str()); return true; }
    if (k == "year.founders") { ants.year.founders = std::atoi(v.c_str()); return true; }
    if (k == "year.nestGrows") { ants.year.nestGrows = B(v); return true; }
    if (k == "year.colonyCanDie") { ants.year.colonyCanDie = B(v); return true; }
    if (k == "year.devZero") { ants.year.devZero = (float)std::atof(v.c_str()); return true; }
    if (k == "year.devMax") { ants.year.devMax = (float)std::atof(v.c_str()); return true; }
    if (k == "year.eggDegreeDays") { ants.year.eggDegreeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.larvaDegreeDays") { ants.year.larvaDegreeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.pupaDegreeDays") { ants.year.pupaDegreeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.broodSurvival") { ants.year.broodSurvival = (float)std::atof(v.c_str()); return true; }
    if (k == "year.larvaePerWorker") { ants.year.larvaePerWorker = (float)std::atof(v.c_str()); return true; }
    if (k == "year.layBase") { ants.year.layBase = (float)std::atof(v.c_str()); return true; }
    if (k == "year.layPer100") { ants.year.layPer100 = (float)std::atof(v.c_str()); return true; }
    if (k == "year.layMax") { ants.year.layMax = (float)std::atof(v.c_str()); return true; }
    if (k == "year.layRampYears") { ants.year.layRampYears = (float)std::atof(v.c_str()); return true; }
    if (k == "year.layMinTemp") { ants.year.layMinTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "year.foundingBrood") { ants.year.foundingBrood = (float)std::atof(v.c_str()); return true; }
    if (k == "year.foundingLay") { ants.year.foundingLay = (float)std::atof(v.c_str()); return true; }
    if (k == "year.firstEggDays") { ants.year.firstEggDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.queenReserve") { ants.year.queenReserve = (float)std::atof(v.c_str()); return true; }
    if (k == "year.reserveSpread") { ants.year.reserveSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "year.naniticCost") { ants.year.naniticCost = (float)std::atof(v.c_str()); return true; }
    if (k == "year.starvedEaten") { ants.year.starvedEaten = (float)std::atof(v.c_str()); return true; }
    if (k == "year.starvedMean") { ants.year.starvedMean = (float)std::atof(v.c_str()); return true; }
    if (k == "year.starvedDays") { ants.year.starvedDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.eggMeal") { ants.year.eggMeal = (float)std::atof(v.c_str()); return true; }
    if (k == "year.aloneReserve") { ants.year.aloneReserve = (float)std::atof(v.c_str()); return true; }
    if (k == "year.aloneRefill") { ants.year.aloneRefill = (float)std::atof(v.c_str()); return true; }
    if (k == "year.aloneAfter") { ants.year.aloneAfter = (float)std::atof(v.c_str()); return true; }
    if (k == "year.dietDeath") { ants.year.dietDeath = (float)std::atof(v.c_str()); return true; }
    if (k == "year.dietStrain") { ants.year.dietStrain = (float)std::atof(v.c_str()); return true; }
    if (k == "year.dietStrainMax") { ants.year.dietStrainMax = (float)std::atof(v.c_str()); return true; }
    if (k == "year.normalWorkers") { ants.year.normalWorkers = (float)std::atof(v.c_str()); return true; }
    if (k == "year.rivalWin") { ants.year.rivalWin = (float)std::atof(v.c_str()); return true; }
    if (k == "year.rivalDays") { ants.year.rivalDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.orphanDays") { ants.year.orphanDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.orphanLay") { ants.year.orphanLay = (float)std::atof(v.c_str()); return true; }
    if (k == "year.founderFertility") { ants.year.founderFertility = (float)std::atof(v.c_str()); return true; }
    if (k == "year.founderDay") { ants.year.founderDay = (float)std::atof(v.c_str()); return true; }
    if (k == "year.waveDays") { ants.year.waveDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.layDays") { ants.year.layDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.wavePeak") { ants.year.wavePeak = (float)std::atof(v.c_str()); return true; }
    if (k == "year.pupateDays") { ants.year.pupateDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.coolDormancy") { ants.year.coolDormancy = (float)std::atof(v.c_str()); return true; }
    if (k == "year.noColdStrength") { ants.year.noColdStrength = (float)std::atof(v.c_str()); return true; }
    if (k == "year.coldTemp") { ants.year.coldTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "year.coldDays") { ants.year.coldDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.wakeDays") { ants.year.wakeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.winter") { ants.year.winter = B(v); return true; }
    if (k == "year.skipWinter") { ants.year.skipWinter = B(v); return true; }
    if (k == "year.summerTemp") { ants.year.summerTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "year.winterTemp") { ants.year.winterTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "year.warmDay") { ants.year.warmDay = (float)std::atof(v.c_str()); return true; }
    if (k == "year.coolDay") { ants.year.coolDay = (float)std::atof(v.c_str()); return true; }
    if (k == "year.dieIndoor") { ants.year.dieIndoor = (float)std::atof(v.c_str()); return true; }
    if (k == "year.dieForager") { ants.year.dieForager = (float)std::atof(v.c_str()); return true; }
    if (k == "year.oldAge") { ants.year.oldAge = (float)std::atof(v.c_str()); return true; }
    if (k == "year.oldDouble") { ants.year.oldDouble = (float)std::atof(v.c_str()); return true; }
    if (k == "year.coldStupor") { ants.year.coldStupor = (float)std::atof(v.c_str()); return true; }
    if (k == "year.coldStuporWinter") { ants.year.coldStuporWinter = (float)std::atof(v.c_str()); return true; }
    if (k == "year.heatStupor") { ants.year.heatStupor = (float)std::atof(v.c_str()); return true; }
    if (k == "year.heatRecover") { ants.year.heatRecover = (float)std::atof(v.c_str()); return true; }
    if (k == "year.queenLife") { ants.year.queenLife = (float)std::atof(v.c_str()); return true; }
    if (k == "year.sexualWorkers") { ants.year.sexualWorkers = std::atoi(v.c_str()); return true; }
    if (k == "year.sexualFill") { ants.year.sexualFill = (float)std::atof(v.c_str()); return true; }
    if (k == "year.sexualYears") { ants.year.sexualYears = (float)std::atof(v.c_str()); return true; }
    if (k == "year.sexualShare") { ants.year.sexualShare = (float)std::atof(v.c_str()); return true; }
    if (k == "year.maleDay") { ants.year.maleDay = (float)std::atof(v.c_str()); return true; }
    if (k == "year.gyneDays") { ants.year.gyneDays = (float)std::atof(v.c_str()); return true; }
    if (k == "year.flightTemp") { ants.year.flightTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "year.flightWind") { ants.year.flightWind = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.hygieneOn") { ants.hygiene.hygieneOn = B(v); return true; }
    if (k == "hygiene.toiletMax") { ants.hygiene.toiletMax = std::atoi(v.c_str()); return true; }
    if (k == "hygiene.toiletSpacing") { ants.hygiene.toiletSpacing = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.toiletLeave") { ants.hygiene.toiletLeave = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.gutMeal") { ants.hygiene.gutMeal = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.toiletPause") { ants.hygiene.toiletPause = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpseFresh") { ants.hygiene.corpseFresh = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpseOld") { ants.hygiene.corpseOld = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpsePickStep") { ants.hygiene.corpsePickStep = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpseCarriers") { ants.hygiene.corpseCarriers = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpseOthers") { ants.hygiene.corpseOthers = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpseSeek") { ants.hygiene.corpseSeek = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpseLay") { ants.hygiene.corpseLay = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpseSick") { ants.hygiene.corpseSick = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.corpseDecayDays") { ants.hygiene.corpseDecayDays = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.scrapPerFeed") { ants.hygiene.scrapPerFeed = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.wastePick") { ants.hygiene.wastePick = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.wasteMinAge") { ants.hygiene.wasteMinAge = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.wasteDecayDays") { ants.hygiene.wasteDecayDays = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.moldDaysMin") { ants.hygiene.moldDaysMin = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.moldDaysMax") { ants.hygiene.moldDaysMax = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.moldMoisture") { ants.hygiene.moldMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sporeOutside") { ants.hygiene.sporeOutside = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sporeSource") { ants.hygiene.sporeSource = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sporeShare") { ants.hygiene.sporeShare = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.acidGuard") { ants.hygiene.acidGuard = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.groomClean") { ants.hygiene.groomClean = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.groomUnit") { ants.hygiene.groomUnit = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.groomUrge") { ants.hygiene.groomUrge = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sporeDeath") { ants.hygiene.sporeDeath = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.keepOut") { ants.hygiene.keepOut = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.avoidMixed") { ants.hygiene.avoidMixed = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.broodClean") { ants.hygiene.broodClean = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.broodKill") { ants.hygiene.broodKill = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.dyingLeave") { ants.hygiene.dyingLeave = B(v); return true; }
    if (k == "hygiene.dyingStay") { ants.hygiene.dyingStay = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.dyingDays") { ants.hygiene.dyingDays = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sickSmell") { ants.hygiene.sickSmell = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sickDays") { ants.hygiene.sickDays = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sickLoad") { ants.hygiene.sickLoad = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sickOut") { ants.hygiene.sickOut = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sickLinger") { ants.hygiene.sickLinger = (float)std::atof(v.c_str()); return true; }
    if (k == "hygiene.sickDeep") { ants.hygiene.sickDeep = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.alarmOn") { ants.alarm.alarmOn = B(v); return true; }
    if (k == "alarm.scentLife") { ants.alarm.scentLife = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.scentSpread") { ants.alarm.scentSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.scentHalf") { ants.alarm.scentHalf = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.emit") { ants.alarm.emit = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.exciteRise") { ants.alarm.exciteRise = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.exciteFade") { ants.alarm.exciteFade = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.adaptTime") { ants.alarm.adaptTime = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.exciteAct") { ants.alarm.exciteAct = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.alarmPaceMin") { ants.alarm.alarmPaceMin = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.alarmPaceMax") { ants.alarm.alarmPaceMax = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.alarmPaceOut") { ants.alarm.alarmPaceOut = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.shakeTime") { ants.alarm.shakeTime = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.shakeRate") { ants.alarm.shakeRate = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.shakeSpore") { ants.alarm.shakeSpore = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.shakePass") { ants.alarm.shakePass = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.shakeExcite") { ants.alarm.shakeExcite = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.shakeRest") { ants.alarm.shakeRest = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.recognize") { ants.alarm.recognize = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.boldColony") { ants.alarm.boldColony = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.scentBold") { ants.alarm.scentBold = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.queenCalm") { ants.alarm.queenCalm = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.aphidGuard") { ants.alarm.aphidGuard = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.biteIntruder") { ants.alarm.biteIntruder = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.biteBack") { ants.alarm.biteBack = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.acidEmit") { ants.alarm.acidEmit = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.guardTime") { ants.alarm.guardTime = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.guardNear") { ants.alarm.guardNear = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.guardFar") { ants.alarm.guardFar = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.guardColony") { ants.alarm.guardColony = std::atoi(v.c_str()); return true; }
    if (k == "alarm.intrudersPerDay") { ants.alarm.intrudersPerDay = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.disturbTime") { ants.alarm.disturbTime = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.knockDepth") { ants.alarm.knockDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.lightDepth") { ants.alarm.lightDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.lightShock") { ants.alarm.lightShock = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.leaveStress") { ants.alarm.leaveStress = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.campTime") { ants.alarm.campTime = (float)std::atof(v.c_str()); return true; }
    if (k == "alarm.evacTime") { ants.alarm.evacTime = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.tasksOn") { ants.tasks.tasksOn = B(v); return true; }
    if (k == "tasks.steepness") { ants.tasks.steepness = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.thresholdBase") { ants.tasks.thresholdBase = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.spread") { ants.tasks.spread = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.diligence") { ants.tasks.diligence = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.lazyShare") { ants.tasks.lazyShare = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.lazyWork") { ants.tasks.lazyWork = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.lazyAwake") { ants.tasks.lazyAwake = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.forageZeal") { ants.tasks.forageZeal = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.lazyFrom") { ants.tasks.lazyFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.lazyFull") { ants.tasks.lazyFull = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.nightWake") { ants.tasks.nightWake = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.unrestDays") { ants.tasks.unrestDays = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.unrestWake") { ants.tasks.unrestWake = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.unrestWalk") { ants.tasks.unrestWalk = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.checkSeconds") { ants.tasks.checkSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.startRate") { ants.tasks.startRate = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.colonySpread") { ants.tasks.colonySpread = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digStartRate") { ants.tasks.digStartRate = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digDemandGain") { ants.tasks.digDemandGain = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digStopMin") { ants.tasks.digStopMin = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digAge") { ants.tasks.digAge = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digFreshShare") { ants.tasks.digFreshShare = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digBookFrom") { ants.tasks.digBookFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digBookStart") { ants.tasks.digBookStart = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digShareMax") { ants.tasks.digShareMax = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digCrew") { ants.tasks.digCrew = std::atoi(v.c_str()); return true; }
    if (k == "tasks.buildEager") { ants.tasks.buildEager = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digShareFast") { ants.tasks.digShareFast = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.crowdPerNeed") { ants.tasks.crowdPerNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.crowdNeedMax") { ants.tasks.crowdNeedMax = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.digFreshLoads") { ants.tasks.digFreshLoads = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.trappedRate") { ants.tasks.trappedRate = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.idleStop") { ants.tasks.idleStop = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.stopRate") { ants.tasks.stopRate = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.stimGrow") { ants.tasks.stimGrow = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.stimWork") { ants.tasks.stimWork = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.ageFull") { ants.tasks.ageFull = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.sizeEffect") { ants.tasks.sizeEffect = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.hungerStop") { ants.tasks.hungerStop = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.thirstStop") { ants.tasks.thirstStop = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.broodNeed") { ants.tasks.broodNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.broodCareTime") { ants.tasks.broodCareTime = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.larvaBeg") { ants.tasks.larvaBeg = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.larvaNeed") { ants.tasks.larvaNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.queenCareSeconds") { ants.tasks.queenCareSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.relayRate") { ants.tasks.relayRate = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.relayMinutes") { ants.tasks.relayMinutes = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.relayEmpty") { ants.tasks.relayEmpty = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.coldCluster") { ants.tasks.coldCluster = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.fleeHeat") { ants.tasks.fleeHeat = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.fleePull") { ants.tasks.fleePull = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.forageShare") { ants.tasks.forageShare = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.forageHunger") { ants.tasks.forageHunger = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.scoutShare") { ants.tasks.scoutShare = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.leaveInner") { ants.tasks.leaveInner = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.groupHold") { ants.tasks.groupHold = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.leaveForager") { ants.tasks.leaveForager = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.napSeconds") { ants.tasks.napSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.napGap") { ants.tasks.napGap = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.sleepRate") { ants.tasks.sleepRate = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.minAwake") { ants.tasks.minAwake = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.queenSleep") { ants.tasks.queenSleep = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.queenAwake") { ants.tasks.queenAwake = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.sleepWall") { ants.tasks.sleepWall = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.sleepAlone") { ants.tasks.sleepAlone = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.huddleInner") { ants.tasks.huddleInner = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.huddleForager") { ants.tasks.huddleForager = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.foragerGroup") { ants.tasks.foragerGroup = std::atoi(v.c_str()); return true; }
    if (k == "tasks.foragerGap") { ants.tasks.foragerGap = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.doorQueue") { ants.tasks.doorQueue = std::atoi(v.c_str()); return true; }
    if (k == "tasks.foragerDoor") { ants.tasks.foragerDoor = std::atoi(v.c_str()); return true; }
    if (k == "tasks.restDoor") { ants.tasks.restDoor = std::atoi(v.c_str()); return true; }
    if (k == "tasks.restRoom") { ants.tasks.restRoom = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.restStill") { ants.tasks.restStill = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.restStir") { ants.tasks.restStir = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.restSqueeze") { ants.tasks.restSqueeze = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.restAir") { ants.tasks.restAir = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.restAirTight") { ants.tasks.restAirTight = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.waitDig") { ants.tasks.waitDig = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.broodSeats") { ants.tasks.broodSeats = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.restRoomTunnel") { ants.tasks.restRoomTunnel = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.waitEnter") { ants.tasks.waitEnter = std::atoi(v.c_str()); return true; }
    if (k == "tasks.waitSpace") { ants.tasks.waitSpace = std::atoi(v.c_str()); return true; }
    if (k == "tasks.waitTrail") { ants.tasks.waitTrail = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.restAtBrood") { ants.tasks.restAtBrood = B(v); return true; }
    if (k == "tasks.heapPull") { ants.tasks.heapPull = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.heapSpace") { ants.tasks.heapSpace = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.queenRoom") { ants.tasks.queenRoom = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.queenCourt") { ants.tasks.queenCourt = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.huddleStay") { ants.tasks.huddleStay = std::atoi(v.c_str()); return true; }
    if (k == "tasks.huddleStayForager") { ants.tasks.huddleStayForager = std::atoi(v.c_str()); return true; }
    if (k == "tasks.foragerMemory") { ants.tasks.foragerMemory = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.foragerDays") { ants.tasks.foragerDays = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.fetchShare") { ants.tasks.fetchShare = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.homeDays") { ants.tasks.homeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.homeRadius") { ants.tasks.homeRadius = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.homeRest") { ants.tasks.homeRest = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.homeTask") { ants.tasks.homeTask = (float)std::atof(v.c_str()); return true; }
    if (k == "tasks.foragerDeliver") { ants.tasks.foragerDeliver = (float)std::atof(v.c_str()); return true; }
    if (k == "connect.connectAtStart") { ants.connect.connectAtStart = B(v); return true; }
    if (k == "connect.connectSizeX") { ants.connect.connectSizeX = std::atoi(v.c_str()); return true; }
    if (k == "connect.connectGap") { ants.connect.connectGap = std::atoi(v.c_str()); return true; }
    if (k == "connect.connectTube") { ants.connect.connectTube = std::atoi(v.c_str()); return true; }
    if (k == "connect.connectZ") { ants.connect.connectZ = (float)std::atof(v.c_str()); return true; }
    if (k == "connect.connectNest") { ants.connect.connectNest = B(v); return true; }
    if (k == "connect.connectSettle") { ants.connect.connectSettle = (float)std::atof(v.c_str()); return true; }
    if (k == "connect.connectShare") { ants.connect.connectShare = (float)std::atof(v.c_str()); return true; }
    if (k == "connect.connectEvery") { ants.connect.connectEvery = (float)std::atof(v.c_str()); return true; }
    if (k == "connect.connectSugar") { ants.connect.connectSugar = B(v); return true; }
    if (k == "cellSize") { soil.cellSize = (float)std::atof(v.c_str()); return true; }
    if (k == "sizeX") { soil.sizeX = std::atoi(v.c_str()); return true; }
    if (k == "sizeY") { soil.sizeY = std::atoi(v.c_str()); return true; }
    if (k == "sizeZ") { soil.sizeZ = std::atoi(v.c_str()); return true; }
    if (k == "soilHeight") { soil.soilHeight = std::atoi(v.c_str()); return true; }
    if (k == "roundGlass") { soil.roundGlass = B(v); return true; }
    if (k == "startMoisture") { soil.startMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "hillHeight") { soil.hillHeight = (float)std::atof(v.c_str()); return true; }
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
    if (k == "saturatedMoisture") { soil.saturatedMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "noDigDistance") { soil.noDigDistance = std::atoi(v.c_str()); return true; }
    if (k == "saturationWater") { soil.saturationWater = (float)std::atof(v.c_str()); return true; }
    if (k == "antCount") { ants.antCount = std::atoi(v.c_str()); return true; }
    if (k == "traitSpread") { ants.traitSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "colonyGrows") { ants.colonyGrows = B(v); return true; }
    if (k == "startWorkers") { ants.startWorkers = std::atoi(v.c_str()); return true; }
    if (k == "nestStart") { ants.nestStart = NS(v); return true; }
    if (k == "roundNestAtGlass") { ants.roundNestAtGlass = (float)std::atof(v.c_str()); return true; }
    if (k == "foundAtGlass") { ants.foundAtGlass = (float)std::atof(v.c_str()); return true; }
    if (k == "hatchSeconds") { ants.hatchSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "broodRatio") { ants.broodRatio = (float)std::atof(v.c_str()); return true; }
    if (k == "broodMin") { ants.broodMin = std::atoi(v.c_str()); return true; }
    if (k == "startBrood") { ants.startBrood = std::atoi(v.c_str()); return true; }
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
    if (k == "sleepBout") { ants.sleepBout = (float)std::atof(v.c_str()); return true; }
    if (k == "awakeShare") { ants.awakeShare = (float)std::atof(v.c_str()); return true; }
    if (k == "nurseAwake") { ants.nurseAwake = (float)std::atof(v.c_str()); return true; }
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
    if (k == "dayLength") { ants.dayLength = (float)std::atof(v.c_str()); return true; }
    if (k == "tempMean") { ants.tempMean = (float)std::atof(v.c_str()); return true; }
    if (k == "tempSwing") { ants.tempSwing = (float)std::atof(v.c_str()); return true; }
    if (k == "tempDepth") { ants.tempDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaTemp") { ants.pupaTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "tempSwitch") { ants.tempSwitch = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaGrown") { ants.larvaGrown = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaSwitch") { ants.larvaSwitch = (float)std::atof(v.c_str()); return true; }
    if (k == "digDuration") { ants.digDuration = (float)std::atof(v.c_str()); return true; }
    if (k == "digSeconds") { ants.digSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "khDrop0") { ants.khDrop0 = (float)std::atof(v.c_str()); return true; }
    if (k == "khDropN") { ants.khDropN = (float)std::atof(v.c_str()); return true; }
    if (k == "khMaxLoads") { ants.khMaxLoads = std::atoi(v.c_str()); return true; }
    if (k == "pressShoulder") { ants.pressShoulder = std::atoi(v.c_str()); return true; }
    if (k == "pressBuild") { ants.pressBuild = (float)std::atof(v.c_str()); return true; }
    if (k == "roofHeight") { ants.roofHeight = std::atoi(v.c_str()); return true; }
    if (k == "khPick") { ants.khPick = (float)std::atof(v.c_str()); return true; }
    if (k == "maxDiggers") { ants.maxDiggers = std::atoi(v.c_str()); return true; }
    if (k == "jamTurn") { ants.jamTurn = (float)std::atof(v.c_str()); return true; }
    if (k == "wetStop") { ants.wetStop = (float)std::atof(v.c_str()); return true; }
    if (k == "wetStopDist") { ants.wetStopDist = (float)std::atof(v.c_str()); return true; }
    if (k == "backfillChance") { ants.backfillChance = (float)std::atof(v.c_str()); return true; }
    if (k == "backfillDepth") { ants.backfillDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "digDryCost") { ants.digDryCost = (float)std::atof(v.c_str()); return true; }
    if (k == "digWetCost") { ants.digWetCost = (float)std::atof(v.c_str()); return true; }
    if (k == "quarterLoads") { ants.quarterLoads = B(v); return true; }
    if (k == "bigLoadCapacity") { ants.bigLoadCapacity = std::atoi(v.c_str()); return true; }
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
    if (k == "deepBranch") { ants.deepBranch = (float)std::atof(v.c_str()); return true; }
    if (k == "targetDepth") { ants.targetDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "depthPerSize") { ants.depthPerSize = (float)std::atof(v.c_str()); return true; }
    if (k == "depthPower") { ants.depthPower = (float)std::atof(v.c_str()); return true; }
    if (k == "depthLead") { ants.depthLead = (float)std::atof(v.c_str()); return true; }
    if (k == "depthPerVolume") { ants.depthPerVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "depthLate") { ants.depthLate = (float)std::atof(v.c_str()); return true; }
    if (k == "depthLateFrom") { ants.depthLateFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "lateFocus") { ants.lateFocus = (float)std::atof(v.c_str()); return true; }
    if (k == "lateFirst") { ants.lateFirst = (float)std::atof(v.c_str()); return true; }
    if (k == "lateSlope") { ants.lateSlope = (float)std::atof(v.c_str()); return true; }
    if (k == "deepFirst") { ants.deepFirst = (float)std::atof(v.c_str()); return true; }
    if (k == "deepFirstCrowd") { ants.deepFirstCrowd = (float)std::atof(v.c_str()); return true; }
    if (k == "deepFirstUntil") { ants.deepFirstUntil = (float)std::atof(v.c_str()); return true; }
    if (k == "deepFocus") { ants.deepFocus = (float)std::atof(v.c_str()); return true; }
    if (k == "sideFocus") { ants.sideFocus = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryGo") { ants.galleryGo = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryStart") { ants.galleryStart = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryFrom") { ants.galleryFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryFromCrowd") { ants.galleryFromCrowd = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryDeep") { ants.galleryDeep = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryCrew") { ants.galleryCrew = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryWander") { ants.galleryWander = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryGap") { ants.galleryGap = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryOut") { ants.galleryOut = (float)std::atof(v.c_str()); return true; }
    if (k == "nestVaries") { ants.nestVaries = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryDemand") { ants.galleryDemand = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryReach") { ants.galleryReach = (float)std::atof(v.c_str()); return true; }
    if (k == "shaftReach") { ants.shaftReach = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryHigh") { ants.galleryHigh = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberCrew") { ants.chamberCrew = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberAside") { ants.chamberAside = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryCalm") { ants.galleryCalm = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryRoom") { ants.galleryRoom = (float)std::atof(v.c_str()); return true; }
    if (k == "shaftApart") { ants.shaftApart = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryFork") { ants.galleryFork = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryDown") { ants.galleryDown = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryNest") { ants.galleryNest = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryLoop") { ants.galleryLoop = (float)std::atof(v.c_str()); return true; }
    if (k == "galleryUp") { ants.galleryUp = (float)std::atof(v.c_str()); return true; }
    if (k == "entranceDemand") { ants.entranceDemand = (float)std::atof(v.c_str()); return true; }
    if (k == "entranceApart") { ants.entranceApart = (float)std::atof(v.c_str()); return true; }
    if (k == "deepCrowd") { ants.deepCrowd = (float)std::atof(v.c_str()); return true; }
    if (k == "deepSlope") { ants.deepSlope = (float)std::atof(v.c_str()); return true; }
    if (k == "nestSizeVaries") { ants.nestSizeVaries = (float)std::atof(v.c_str()); return true; }
    if (k == "nestDoorsVary") { ants.nestDoorsVary = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberRadiusMin") { ants.chamberRadiusMin = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberRadiusMax") { ants.chamberRadiusMax = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberMain") { ants.chamberMain = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberHeight") { ants.chamberHeight = (float)std::atof(v.c_str()); return true; }
    if (k == "shaftBook") { ants.shaftBook = (float)std::atof(v.c_str()); return true; }
    if (k == "shaftHold") { ants.shaftHold = (float)std::atof(v.c_str()); return true; }
    if (k == "branchHold") { ants.branchHold = (float)std::atof(v.c_str()); return true; }
    if (k == "roomCrew") { ants.roomCrew = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberStart") { ants.chamberStart = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberSide") { ants.chamberSide = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberSpacing") { ants.chamberSpacing = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberLow") { ants.chamberLow = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberMinDepth") { ants.chamberMinDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberChance") { ants.chamberChance = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseRipe") { ants.corpseRipe = (float)std::atof(v.c_str()); return true; }
    if (k == "corpsePick") { ants.corpsePick = (float)std::atof(v.c_str()); return true; }
    if (k == "middenMinDist") { ants.middenMinDist = (float)std::atof(v.c_str()); return true; }
    if (k == "middenDrop") { ants.middenDrop = (float)std::atof(v.c_str()); return true; }
    if (k == "middenBoost") { ants.middenBoost = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseDecay") { ants.corpseDecay = (float)std::atof(v.c_str()); return true; }
    if (k == "tipChamberChance") { ants.tipChamberChance = (float)std::atof(v.c_str()); return true; }
    if (k == "nicheChance") { ants.nicheChance = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberGap") { ants.chamberGap = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberReach") { ants.chamberReach = (float)std::atof(v.c_str()); return true; }
    if (k == "nicheMinDepth") { ants.nicheMinDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "nicheFrom") { ants.nicheFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberDig") { ants.chamberDig = (float)std::atof(v.c_str()); return true; }
    if (k == "chamberBook") { ants.chamberBook = std::atoi(v.c_str()); return true; }
    if (k == "tunnelBook") { ants.tunnelBook = (float)std::atof(v.c_str()); return true; }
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
    if (k == "entranceWide") { ants.entranceWide = (float)std::atof(v.c_str()); return true; }
    if (k == "clearDig") { ants.clearDig = (float)std::atof(v.c_str()); return true; }
    if (k == "plugSmell") { ants.plugSmell = (float)std::atof(v.c_str()); return true; }
    if (k == "maxCarryTime") { ants.maxCarryTime = (float)std::atof(v.c_str()); return true; }
    if (k == "trappedDrop") { ants.trappedDrop = (float)std::atof(v.c_str()); return true; }
    if (k == "minSurfaceSteps") { ants.minSurfaceSteps = std::atoi(v.c_str()); return true; }
    if (k == "persistence") { ants.persistence = (float)std::atof(v.c_str()); return true; }
    if (k == "surfacePersistence") { ants.surfacePersistence = (float)std::atof(v.c_str()); return true; }
    if (k == "upBias") { ants.upBias = (float)std::atof(v.c_str()); return true; }
    if (k == "homeBias") { ants.homeBias = (float)std::atof(v.c_str()); return true; }
    if (k == "homeStraight") { ants.homeStraight = (float)std::atof(v.c_str()); return true; }
    if (k == "dumpStraight") { ants.dumpStraight = (float)std::atof(v.c_str()); return true; }
    if (k == "downBias") { ants.downBias = (float)std::atof(v.c_str()); return true; }
    if (k == "navigate") { ants.navigate = (float)std::atof(v.c_str()); return true; }
    if (k == "restPause") { ants.restPause = (float)std::atof(v.c_str()); return true; }
    if (k == "trailFollow") { ants.trailFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "digFollow") { ants.digFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "minClearance") { ants.minClearance = std::atoi(v.c_str()); return true; }
    if (k == "glassWalk") { ants.glassWalk = (float)std::atof(v.c_str()); return true; }
    if (k == "nestVolumePerAnt") { ants.nestVolumePerAnt = (float)std::atof(v.c_str()); return true; }
    if (k == "nestVolumeFade") { ants.nestVolumeFade = (float)std::atof(v.c_str()); return true; }
    if (k == "nestWeek") { ants.nestWeek = (float)std::atof(v.c_str()); return true; }
    if (k == "nestAgeGrow") { ants.nestAgeGrow = (float)std::atof(v.c_str()); return true; }
    if (k == "nestVolumeMin") { ants.nestVolumeMin = (float)std::atof(v.c_str()); return true; }
    if (k == "crowdAvoid") { ants.crowdAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "crowding") { ants.crowding = (float)std::atof(v.c_str()); return true; }
    if (k == "trailDeposit") { ants.trailDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "digDeposit") { ants.digDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "trailHalfLife") { ants.trailHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "digHalfLife") { ants.digHalfLife = (float)std::atof(v.c_str()); return true; }
    if (k == "buildDeposit") { ants.buildDeposit = (float)std::atof(v.c_str()); return true; }
    if (k == "buildLifetime") { ants.buildLifetime = (float)std::atof(v.c_str()); return true; }
    if (k == "buildHeat") { ants.buildHeat = (float)std::atof(v.c_str()); return true; }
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
    if (k == "tempSpeed") { motion.tempSpeed = B(v); return true; }
    if (k == "tempQ10") { motion.tempQ10 = (float)std::atof(v.c_str()); return true; }
    if (k == "tempRef") { motion.tempRef = (float)std::atof(v.c_str()); return true; }
    if (k == "tempMin") { motion.tempMin = (float)std::atof(v.c_str()); return true; }
    if (k == "tempMax") { motion.tempMax = (float)std::atof(v.c_str()); return true; }
    if (k == "wallSpeed") { motion.wallSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "slopeSpeed") { motion.slopeSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "tapTime") { motion.tapTime = (float)std::atof(v.c_str()); return true; }
    if (k == "traffic") { motion.traffic = B(v); return true; }
    if (k == "laneAir") { motion.laneAir = (float)std::atof(v.c_str()); return true; }
    if (k == "trafficAvoid") { motion.trafficAvoid = (float)std::atof(v.c_str()); return true; }
    if (k == "trafficWall") { motion.trafficWall = (float)std::atof(v.c_str()); return true; }
    if (k == "trafficWait") { motion.trafficWait = (float)std::atof(v.c_str()); return true; }
    if (k == "trafficPush") { motion.trafficPush = (float)std::atof(v.c_str()); return true; }
    if (k == "trafficPushWidth") { motion.trafficPushWidth = (float)std::atof(v.c_str()); return true; }
    if (k == "trafficPushTime") { motion.trafficPushTime = (float)std::atof(v.c_str()); return true; }
    if (k == "trafficPushNest") { motion.trafficPushNest = (float)std::atof(v.c_str()); return true; }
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
    if (k == "collideIterations") { motion.collideIterations = std::atoi(v.c_str()); return true; }
    if (k == "collideSoft") { motion.collideSoft = (float)std::atof(v.c_str()); return true; }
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
    if (k == "giveSpread") { motion.food.giveSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "begFed") { motion.food.begFed = (float)std::atof(v.c_str()); return true; }
    if (k == "giveEase") { motion.food.giveEase = (float)std::atof(v.c_str()); return true; }
    if (k == "giveKeep") { motion.food.giveKeep = (float)std::atof(v.c_str()); return true; }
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
    if (k == "allogroomSpread") { motion.food.allogroomSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "allogroomMax") { motion.food.allogroomMax = (float)std::atof(v.c_str()); return true; }
    if (k == "contactCells") { motion.food.contactCells = (float)std::atof(v.c_str()); return true; }
    if (k == "bioOn") { motion.food.bioOn = B(v); return true; }
    if (k == "cropMax") { motion.food.cropMax = (float)std::atof(v.c_str()); return true; }
    if (k == "refVolume") { motion.food.refVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "sugarEnergy") { motion.food.sugarEnergy = (float)std::atof(v.c_str()); return true; }
    if (k == "restPower") { motion.food.restPower = (float)std::atof(v.c_str()); return true; }
    if (k == "walkFactor") { motion.food.walkFactor = (float)std::atof(v.c_str()); return true; }
    if (k == "walkDuty") { motion.food.walkDuty = (float)std::atof(v.c_str()); return true; }
    if (k == "metabQ10") { motion.food.metabQ10 = (float)std::atof(v.c_str()); return true; }
    if (k == "emptyThrottle") { motion.food.emptyThrottle = (float)std::atof(v.c_str()); return true; }
    if (k == "fatInside") { motion.food.fatInside = (float)std::atof(v.c_str()); return true; }
    if (k == "fatForager") { motion.food.fatForager = (float)std::atof(v.c_str()); return true; }
    if (k == "fatShed") { motion.food.fatShed = (float)std::atof(v.c_str()); return true; }
    if (k == "fatOldAge") { motion.food.fatOldAge = (float)std::atof(v.c_str()); return true; }
    if (k == "proteinEnergy") { motion.food.proteinEnergy = (float)std::atof(v.c_str()); return true; }
    if (k == "waterQ10") { motion.food.waterQ10 = (float)std::atof(v.c_str()); return true; }
    if (k == "soilWetHum") { motion.food.soilWetHum = (float)std::atof(v.c_str()); return true; }
    if (k == "soilDrink") { motion.food.soilDrink = (float)std::atof(v.c_str()); return true; }
    if (k == "soilDrinkTo") { motion.food.soilDrinkTo = (float)std::atof(v.c_str()); return true; }
    if (k == "insideTrips") { motion.food.insideTrips = (float)std::atof(v.c_str()); return true; }
    if (k == "waterLoad") { motion.food.waterLoad = (float)std::atof(v.c_str()); return true; }
    if (k == "fatGain") { motion.food.fatGain = (float)std::atof(v.c_str()); return true; }
    if (k == "dryDays") { motion.food.dryDays = (float)std::atof(v.c_str()); return true; }
    if (k == "nestDays") { motion.food.nestDays = (float)std::atof(v.c_str()); return true; }
    if (k == "airDry") { motion.food.airDry = (float)std::atof(v.c_str()); return true; }
    if (k == "airHumid") { motion.food.airHumid = (float)std::atof(v.c_str()); return true; }
    if (k == "waterPerUl") { motion.food.waterPerUl = (float)std::atof(v.c_str()); return true; }
    if (k == "cropDrink") { motion.food.cropDrink = (float)std::atof(v.c_str()); return true; }
    if (k == "preyLoad") { motion.food.preyLoad = (float)std::atof(v.c_str()); return true; }
    if (k == "preyTime") { motion.food.preyTime = (float)std::atof(v.c_str()); return true; }
    if (k == "preyChew") { motion.food.preyChew = (float)std::atof(v.c_str()); return true; }
    if (k == "bigPreyTime") { motion.food.bigPreyTime = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaDays") { motion.food.larvaDays = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaProtein") { motion.food.larvaProtein = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaBite") { motion.food.larvaBite = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaSugarShare") { motion.food.larvaSugarShare = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaSip") { motion.food.larvaSip = (float)std::atof(v.c_str()); return true; }
    if (k == "queenLickRate") { motion.food.queenLickRate = (float)std::atof(v.c_str()); return true; }
    if (k == "lickTime") { motion.food.lickTime = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaFeedBio") { motion.food.larvaFeedBio = (float)std::atof(v.c_str()); return true; }
    if (k == "queenProteinFull") { motion.food.queenProteinFull = (float)std::atof(v.c_str()); return true; }
    if (k == "queenFoundingUse") { motion.food.queenFoundingUse = (float)std::atof(v.c_str()); return true; }
    if (k == "queenProteinUse") { motion.food.queenProteinUse = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaFluidFrom") { motion.food.pupaFluidFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaFluid") { motion.food.pupaFluid = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaFluidProtein") { motion.food.pupaFluidProtein = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaFluidRate") { motion.food.pupaFluidRate = (float)std::atof(v.c_str()); return true; }
    if (k == "timeLapse") { ants.colony.timeLapse = (float)std::atof(v.c_str()); return true; }
    if (k == "bookFrom") { ants.colony.bookFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "startWorkerAgeMin") { ants.colony.startWorkerAgeMin = (float)std::atof(v.c_str()); return true; }
    if (k == "startWorkerAgeMax") { ants.colony.startWorkerAgeMax = (float)std::atof(v.c_str()); return true; }
    if (k == "habitatOn") { ants.habitat.habitatOn = B(v); return true; }
    if (k == "decoOn") { ants.habitat.decoOn = B(v); return true; }
    if (k == "streamOn") { ants.habitat.streamOn = B(v); return true; }
    if (k == "streamSlip") { ants.habitat.streamSlip = (float)std::atof(v.c_str()); return true; }
    if (k == "streamPaddle") { ants.habitat.streamPaddle = (float)std::atof(v.c_str()); return true; }
    if (k == "streamHome") { ants.habitat.streamHome = (float)std::atof(v.c_str()); return true; }
    if (k == "biotope") { ants.habitat.biotope = B(v); return true; }
    if (k == "endless") { ants.habitat.endless = B(v); return true; }
    if (k == "nestX") { ants.habitat.nestX = (float)std::atof(v.c_str()); return true; }
    if (k == "nestZ") { ants.habitat.nestZ = (float)std::atof(v.c_str()); return true; }
    if (k == "nestDepth") { ants.habitat.nestDepth = std::atoi(v.c_str()); return true; }
    if (k == "startHollow") { ants.habitat.startHollow = std::atoi(v.c_str()); return true; }
    if (k == "sugarX") { ants.habitat.sugarX = (float)std::atof(v.c_str()); return true; }
    if (k == "sugarZ") { ants.habitat.sugarZ = (float)std::atof(v.c_str()); return true; }
    if (k == "proteinX") { ants.habitat.proteinX = (float)std::atof(v.c_str()); return true; }
    if (k == "proteinZ") { ants.habitat.proteinZ = (float)std::atof(v.c_str()); return true; }
    if (k == "waterX") { ants.habitat.waterX = (float)std::atof(v.c_str()); return true; }
    if (k == "waterZ") { ants.habitat.waterZ = (float)std::atof(v.c_str()); return true; }
    if (k == "plantX") { ants.habitat.plantX = (float)std::atof(v.c_str()); return true; }
    if (k == "plantZ") { ants.habitat.plantZ = (float)std::atof(v.c_str()); return true; }
    if (k == "lampX") { ants.habitat.lampX = (float)std::atof(v.c_str()); return true; }
    if (k == "lampZ") { ants.habitat.lampZ = (float)std::atof(v.c_str()); return true; }
    if (k == "wetX") { ants.habitat.wetX = (float)std::atof(v.c_str()); return true; }
    if (k == "wetZ") { ants.habitat.wetZ = (float)std::atof(v.c_str()); return true; }
    if (k == "wetLevel") { ants.habitat.wetLevel = (float)std::atof(v.c_str()); return true; }
    if (k == "wetDepth") { ants.habitat.wetDepth = std::atoi(v.c_str()); return true; }
    if (k == "wetUpper") { ants.habitat.wetUpper = (float)std::atof(v.c_str()); return true; }
    if (k == "middenX") { ants.habitat.middenX = (float)std::atof(v.c_str()); return true; }
    if (k == "middenZ") { ants.habitat.middenZ = (float)std::atof(v.c_str()); return true; }
    if (k == "treatTime") { ants.habitat.treatTime = (float)std::atof(v.c_str()); return true; }
    if (k == "treatEvery") { ants.habitat.treatEvery = (float)std::atof(v.c_str()); return true; }
    if (k == "treatMolar") { ants.habitat.treatMolar = (float)std::atof(v.c_str()); return true; }
    if (k == "sugarMolar") { ants.habitat.sugarMolar = (float)std::atof(v.c_str()); return true; }
    if (k == "sugarVolume") { ants.habitat.sugarVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "waterVolume") { ants.habitat.waterVolume = (float)std::atof(v.c_str()); return true; }
    if (k == "preyCount") { ants.habitat.preyCount = std::atoi(v.c_str()); return true; }
    if (k == "preyTeam") { ants.habitat.preyTeam = (float)std::atof(v.c_str()); return true; }
    if (k == "preyTough") { ants.habitat.preyTough = (float)std::atof(v.c_str()); return true; }
    if (k == "preyFight") { ants.habitat.preyFight = (float)std::atof(v.c_str()); return true; }
    if (k == "preyWeak") { ants.habitat.preyWeak = (float)std::atof(v.c_str()); return true; }
    if (k == "sugar2On") { ants.habitat.sugar2On = B(v); return true; }
    if (k == "sugar2X") { ants.habitat.sugar2X = (float)std::atof(v.c_str()); return true; }
    if (k == "sugar2Z") { ants.habitat.sugar2Z = (float)std::atof(v.c_str()); return true; }
    if (k == "sugar2Molar") { ants.habitat.sugar2Molar = (float)std::atof(v.c_str()); return true; }
    if (k == "lightHours") { ants.habitat.lightHours = (float)std::atof(v.c_str()); return true; }
    if (k == "roomTemp") { ants.habitat.roomTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "roomSwing") { ants.habitat.roomSwing = (float)std::atof(v.c_str()); return true; }
    if (k == "heatTemp") { ants.habitat.heatTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "heatMat") { ants.habitat.heatMat = B(v); return true; }
    if (k == "matContact") { ants.habitat.matContact = (float)std::atof(v.c_str()); return true; }
    if (k == "matBottom") { ants.habitat.matBottom = (float)std::atof(v.c_str()); return true; }
    if (k == "matTop") { ants.habitat.matTop = (float)std::atof(v.c_str()); return true; }
    if (k == "lampRadius") { ants.habitat.lampRadius = (float)std::atof(v.c_str()); return true; }
    if (k == "airHumidity") { ants.habitat.airHumidity = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaDryFrom") { ants.habitat.pupaDryFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "broodDry") { ants.habitat.broodDry = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidStart") { ants.habitat.aphidStart = std::atoi(v.c_str()); return true; }
    if (k == "aphidMax") { ants.habitat.aphidMax = std::atoi(v.c_str()); return true; }
    if (k == "aphidMin") { ants.habitat.aphidMin = std::atoi(v.c_str()); return true; }
    if (k == "honeydewPerDay") { ants.habitat.honeydewPerDay = (float)std::atof(v.c_str()); return true; }
    if (k == "honeydewDrop") { ants.habitat.honeydewDrop = (float)std::atof(v.c_str()); return true; }
    if (k == "honeydewMolar") { ants.habitat.honeydewMolar = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidDoubling") { ants.habitat.aphidDoubling = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidLoss") { ants.habitat.aphidLoss = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidCareTime") { ants.habitat.aphidCareTime = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidEat") { ants.habitat.aphidEat = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidEatSugar") { ants.habitat.aphidEatSugar = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidLarvaBrake") { ants.habitat.aphidLarvaBrake = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidGuards") { ants.habitat.aphidGuards = std::atoi(v.c_str()); return true; }
    if (k == "aphidGuardTime") { ants.habitat.aphidGuardTime = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidLoyal") { ants.habitat.aphidLoyal = (float)std::atof(v.c_str()); return true; }
    if (k == "mantleOn") { ants.habitat.mantleOn = B(v); return true; }
    if (k == "mantleHeight") { ants.habitat.mantleHeight = std::atoi(v.c_str()); return true; }
    if (k == "mantleRadius") { ants.habitat.mantleRadius = (float)std::atof(v.c_str()); return true; }
    if (k == "mantleRate") { ants.habitat.mantleRate = (float)std::atof(v.c_str()); return true; }
    if (k == "beetleOn") { ants.habitat.beetleOn = B(v); return true; }
    if (k == "beetlePerDay") { ants.habitat.beetlePerDay = (float)std::atof(v.c_str()); return true; }
    if (k == "beetleGap") { ants.habitat.beetleGap = (float)std::atof(v.c_str()); return true; }
    if (k == "beetleStay") { ants.habitat.beetleStay = (float)std::atof(v.c_str()); return true; }
    if (k == "beetleEatTime") { ants.habitat.beetleEatTime = (float)std::atof(v.c_str()); return true; }
    if (k == "beetleAttack") { ants.habitat.beetleAttack = (float)std::atof(v.c_str()); return true; }
    if (k == "beetleBout") { ants.habitat.beetleBout = (float)std::atof(v.c_str()); return true; }
    if (k == "beetleBoutDev") { ants.habitat.beetleBoutDev = (float)std::atof(v.c_str()); return true; }
    if (k == "beetleAttackers") { ants.habitat.beetleAttackers = std::atoi(v.c_str()); return true; }
    if (k == "aphidProtein") { ants.habitat.aphidProtein = (float)std::atof(v.c_str()); return true; }
    if (k == "foragingOn") { ants.foraging.foragingOn = B(v); return true; }
    if (k == "trailLife") { ants.foraging.trailLife = (float)std::atof(v.c_str()); return true; }
    if (k == "trailLongLife") { ants.foraging.trailLongLife = (float)std::atof(v.c_str()); return true; }
    if (k == "trailLongShare") { ants.foraging.trailLongShare = (float)std::atof(v.c_str()); return true; }
    if (k == "trailHeat") { ants.foraging.trailHeat = (float)std::atof(v.c_str()); return true; }
    if (k == "trailDry") { ants.foraging.trailDry = (float)std::atof(v.c_str()); return true; }
    if (k == "forkK") { ants.foraging.forkK = (float)std::atof(v.c_str()); return true; }
    if (k == "trailHalf") { ants.foraging.trailHalf = (float)std::atof(v.c_str()); return true; }
    if (k == "noticeTrail") { ants.foraging.noticeTrail = (float)std::atof(v.c_str()); return true; }
    if (k == "searchFollow") { ants.foraging.searchFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "naiveCap") { ants.foraging.naiveCap = (float)std::atof(v.c_str()); return true; }
    if (k == "strongFollow") { ants.foraging.strongFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "trailStrong") { ants.foraging.trailStrong = (float)std::atof(v.c_str()); return true; }
    if (k == "exciteFollow") { ants.foraging.exciteFollow = (float)std::atof(v.c_str()); return true; }
    if (k == "exciteHalf") { ants.foraging.exciteHalf = (float)std::atof(v.c_str()); return true; }
    if (k == "uTurn") { ants.foraging.uTurn = (float)std::atof(v.c_str()); return true; }
    if (k == "trailPull") { ants.foraging.trailPull = (float)std::atof(v.c_str()); return true; }
    if (k == "memory1") { ants.foraging.memory1 = (float)std::atof(v.c_str()); return true; }
    if (k == "memory3") { ants.foraging.memory3 = (float)std::atof(v.c_str()); return true; }
    if (k == "returnPoor") { ants.foraging.returnPoor = (float)std::atof(v.c_str()); return true; }
    if (k == "followDark") { ants.foraging.followDark = (float)std::atof(v.c_str()); return true; }
    if (k == "avoidBusy") { ants.foraging.avoidBusy = (float)std::atof(v.c_str()); return true; }
    if (k == "learnDark") { ants.foraging.learnDark = (float)std::atof(v.c_str()); return true; }
    if (k == "homeSpeed") { ants.foraging.homeSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "turnAway") { ants.foraging.turnAway = (float)std::atof(v.c_str()); return true; }
    if (k == "turnBack") { ants.foraging.turnBack = (float)std::atof(v.c_str()); return true; }
    if (k == "memorySpeed") { ants.foraging.memorySpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "layChance") { ants.foraging.layChance = (float)std::atof(v.c_str()); return true; }
    if (k == "spurn") { ants.foraging.spurn = (float)std::atof(v.c_str()); return true; }
    if (k == "layPoor") { ants.foraging.layPoor = (float)std::atof(v.c_str()); return true; }
    if (k == "layProtein") { ants.foraging.layProtein = (float)std::atof(v.c_str()); return true; }
    if (k == "layOnTrail") { ants.foraging.layOnTrail = (float)std::atof(v.c_str()); return true; }
    if (k == "layRepeat") { ants.foraging.layRepeat = (float)std::atof(v.c_str()); return true; }
    if (k == "layRecruited") { ants.foraging.layRecruited = (float)std::atof(v.c_str()); return true; }
    if (k == "layWeaker") { ants.foraging.layWeaker = (float)std::atof(v.c_str()); return true; }
    if (k == "layDark") { ants.foraging.layDark = (float)std::atof(v.c_str()); return true; }
    if (k == "crowdHalf") { ants.foraging.crowdHalf = (float)std::atof(v.c_str()); return true; }
    if (k == "homeSaturation") { ants.foraging.homeSaturation = (float)std::atof(v.c_str()); return true; }
    if (k == "seekWater") { ants.foraging.seekWater = B(v); return true; }
    if (k == "layProteinNeed") { ants.foraging.layProteinNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "leanFat") { ants.foraging.leanFat = (float)std::atof(v.c_str()); return true; }
    if (k == "leanDays") { ants.foraging.leanDays = (float)std::atof(v.c_str()); return true; }
    if (k == "seekProtein") { ants.foraging.seekProtein = B(v); return true; }
    if (k == "seekAphids") { ants.foraging.seekAphids = B(v); return true; }
    if (k == "fetchWater") { ants.foraging.fetchWater = B(v); return true; }
    if (k == "broodHumid") { ants.foraging.broodHumid = (float)std::atof(v.c_str()); return true; }
    if (k == "broodWater") { ants.foraging.broodWater = (float)std::atof(v.c_str()); return true; }
    if (k == "thirst") { ants.foraging.thirst = (float)std::atof(v.c_str()); return true; }
    if (k == "proteinShare") { ants.foraging.proteinShare = (float)std::atof(v.c_str()); return true; }
    if (k == "kindLoyal") { ants.foraging.kindLoyal = (float)std::atof(v.c_str()); return true; }
    if (k == "proteinStock") { ants.foraging.proteinStock = (float)std::atof(v.c_str()); return true; }
    if (k == "proteinMemory") { ants.foraging.proteinMemory = (float)std::atof(v.c_str()); return true; }
    if (k == "bigPrey") { ants.foraging.bigPrey = B(v); return true; }
    if (k == "callPrey") { ants.foraging.callPrey = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidWait") { ants.foraging.aphidWait = (float)std::atof(v.c_str()); return true; }
    if (k == "openSpeed") { ants.foraging.openSpeed = (float)std::atof(v.c_str()); return true; }
    if (k == "searchPull") { ants.foraging.searchPull = (float)std::atof(v.c_str()); return true; }
    if (k == "callGroup") { ants.foraging.callGroup = (float)std::atof(v.c_str()); return true; }
    if (k == "callRange") { ants.foraging.callRange = (float)std::atof(v.c_str()); return true; }
    if (k == "layBigPrey") { ants.foraging.layBigPrey = (float)std::atof(v.c_str()); return true; }
    if (k == "callCrowd") { ants.foraging.callCrowd = (float)std::atof(v.c_str()); return true; }
    if (k == "treatGroup") { ants.foraging.treatGroup = (float)std::atof(v.c_str()); return true; }
    if (k == "treatShare") { ants.foraging.treatShare = (float)std::atof(v.c_str()); return true; }
    if (k == "vainHunt") { ants.foraging.vainHunt = (float)std::atof(v.c_str()); return true; }
    if (k == "proteinRefuse") { ants.foraging.proteinRefuse = (float)std::atof(v.c_str()); return true; }
    if (k == "startRate") { ants.foraging.startRate = (float)std::atof(v.c_str()); return true; }
    if (k == "goAgain") { ants.foraging.goAgain = (float)std::atof(v.c_str()); return true; }
    if (k == "knownSated") { ants.foraging.knownSated = (float)std::atof(v.c_str()); return true; }
    if (k == "knownRate") { ants.foraging.knownRate = (float)std::atof(v.c_str()); return true; }
    if (k == "noviceTrips") { ants.foraging.noviceTrips = (float)std::atof(v.c_str()); return true; }
    if (k == "noviceRate") { ants.foraging.noviceRate = (float)std::atof(v.c_str()); return true; }
    if (k == "noviceQuota") { ants.foraging.noviceQuota = (float)std::atof(v.c_str()); return true; }
    if (k == "noviceStill") { ants.foraging.noviceStill = (float)std::atof(v.c_str()); return true; }
    if (k == "exciteTime") { ants.foraging.exciteTime = (float)std::atof(v.c_str()); return true; }
    if (k == "exciteRange") { ants.foraging.exciteRange = (float)std::atof(v.c_str()); return true; }
    if (k == "waitHunger") { ants.foraging.waitHunger = (float)std::atof(v.c_str()); return true; }
    if (k == "nightStart") { ants.foraging.nightStart = (float)std::atof(v.c_str()); return true; }
    if (k == "unrestScout") { ants.foraging.unrestScout = (float)std::atof(v.c_str()); return true; }
    if (k == "unrestSearch") { ants.foraging.unrestSearch = (float)std::atof(v.c_str()); return true; }
    if (k == "scoutTime") { ants.foraging.scoutTime = (float)std::atof(v.c_str()); return true; }
    if (k == "smellFood") { ants.foraging.smellFood = (float)std::atof(v.c_str()); return true; }
    if (k == "sensePrey") { ants.foraging.sensePrey = (float)std::atof(v.c_str()); return true; }
    if (k == "detourAfter") { ants.foraging.detourAfter = std::atoi(v.c_str()); return true; }
    if (k == "detourSteps") { ants.foraging.detourSteps = std::atoi(v.c_str()); return true; }
    if (k == "smellWater") { ants.foraging.smellWater = (float)std::atof(v.c_str()); return true; }
    if (k == "tubeSense") { ants.foraging.tubeSense = (float)std::atof(v.c_str()); return true; }
    if (k == "tubeCurious") { ants.foraging.tubeCurious = (float)std::atof(v.c_str()); return true; }
    if (k == "coldStop") { ants.foraging.coldStop = (float)std::atof(v.c_str()); return true; }
    if (k == "hotStop") { ants.foraging.hotStop = (float)std::atof(v.c_str()); return true; }
    if (k == "yearOn") { ants.year.yearOn = B(v); return true; }
    if (k == "startStage") { ants.year.startStage = std::atoi(v.c_str()); return true; }
    if (k == "startSkipDays") { ants.year.startSkipDays = (float)std::atof(v.c_str()); return true; }
    if (k == "tubeDays") { ants.year.tubeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "startLarvae") { ants.year.startLarvae = std::atoi(v.c_str()); return true; }
    if (k == "founders") { ants.year.founders = std::atoi(v.c_str()); return true; }
    if (k == "nestGrows") { ants.year.nestGrows = B(v); return true; }
    if (k == "colonyCanDie") { ants.year.colonyCanDie = B(v); return true; }
    if (k == "devZero") { ants.year.devZero = (float)std::atof(v.c_str()); return true; }
    if (k == "devMax") { ants.year.devMax = (float)std::atof(v.c_str()); return true; }
    if (k == "eggDegreeDays") { ants.year.eggDegreeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaDegreeDays") { ants.year.larvaDegreeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "pupaDegreeDays") { ants.year.pupaDegreeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "broodSurvival") { ants.year.broodSurvival = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaePerWorker") { ants.year.larvaePerWorker = (float)std::atof(v.c_str()); return true; }
    if (k == "layBase") { ants.year.layBase = (float)std::atof(v.c_str()); return true; }
    if (k == "layPer100") { ants.year.layPer100 = (float)std::atof(v.c_str()); return true; }
    if (k == "layMax") { ants.year.layMax = (float)std::atof(v.c_str()); return true; }
    if (k == "layRampYears") { ants.year.layRampYears = (float)std::atof(v.c_str()); return true; }
    if (k == "layMinTemp") { ants.year.layMinTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "foundingBrood") { ants.year.foundingBrood = (float)std::atof(v.c_str()); return true; }
    if (k == "foundingLay") { ants.year.foundingLay = (float)std::atof(v.c_str()); return true; }
    if (k == "firstEggDays") { ants.year.firstEggDays = (float)std::atof(v.c_str()); return true; }
    if (k == "queenReserve") { ants.year.queenReserve = (float)std::atof(v.c_str()); return true; }
    if (k == "reserveSpread") { ants.year.reserveSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "naniticCost") { ants.year.naniticCost = (float)std::atof(v.c_str()); return true; }
    if (k == "starvedEaten") { ants.year.starvedEaten = (float)std::atof(v.c_str()); return true; }
    if (k == "starvedMean") { ants.year.starvedMean = (float)std::atof(v.c_str()); return true; }
    if (k == "starvedDays") { ants.year.starvedDays = (float)std::atof(v.c_str()); return true; }
    if (k == "eggMeal") { ants.year.eggMeal = (float)std::atof(v.c_str()); return true; }
    if (k == "aloneReserve") { ants.year.aloneReserve = (float)std::atof(v.c_str()); return true; }
    if (k == "aloneRefill") { ants.year.aloneRefill = (float)std::atof(v.c_str()); return true; }
    if (k == "aloneAfter") { ants.year.aloneAfter = (float)std::atof(v.c_str()); return true; }
    if (k == "dietDeath") { ants.year.dietDeath = (float)std::atof(v.c_str()); return true; }
    if (k == "dietStrain") { ants.year.dietStrain = (float)std::atof(v.c_str()); return true; }
    if (k == "dietStrainMax") { ants.year.dietStrainMax = (float)std::atof(v.c_str()); return true; }
    if (k == "normalWorkers") { ants.year.normalWorkers = (float)std::atof(v.c_str()); return true; }
    if (k == "rivalWin") { ants.year.rivalWin = (float)std::atof(v.c_str()); return true; }
    if (k == "rivalDays") { ants.year.rivalDays = (float)std::atof(v.c_str()); return true; }
    if (k == "orphanDays") { ants.year.orphanDays = (float)std::atof(v.c_str()); return true; }
    if (k == "orphanLay") { ants.year.orphanLay = (float)std::atof(v.c_str()); return true; }
    if (k == "founderFertility") { ants.year.founderFertility = (float)std::atof(v.c_str()); return true; }
    if (k == "founderDay") { ants.year.founderDay = (float)std::atof(v.c_str()); return true; }
    if (k == "waveDays") { ants.year.waveDays = (float)std::atof(v.c_str()); return true; }
    if (k == "layDays") { ants.year.layDays = (float)std::atof(v.c_str()); return true; }
    if (k == "wavePeak") { ants.year.wavePeak = (float)std::atof(v.c_str()); return true; }
    if (k == "pupateDays") { ants.year.pupateDays = (float)std::atof(v.c_str()); return true; }
    if (k == "coolDormancy") { ants.year.coolDormancy = (float)std::atof(v.c_str()); return true; }
    if (k == "noColdStrength") { ants.year.noColdStrength = (float)std::atof(v.c_str()); return true; }
    if (k == "coldTemp") { ants.year.coldTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "coldDays") { ants.year.coldDays = (float)std::atof(v.c_str()); return true; }
    if (k == "wakeDays") { ants.year.wakeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "winter") { ants.year.winter = B(v); return true; }
    if (k == "skipWinter") { ants.year.skipWinter = B(v); return true; }
    if (k == "summerTemp") { ants.year.summerTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "winterTemp") { ants.year.winterTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "warmDay") { ants.year.warmDay = (float)std::atof(v.c_str()); return true; }
    if (k == "coolDay") { ants.year.coolDay = (float)std::atof(v.c_str()); return true; }
    if (k == "dieIndoor") { ants.year.dieIndoor = (float)std::atof(v.c_str()); return true; }
    if (k == "dieForager") { ants.year.dieForager = (float)std::atof(v.c_str()); return true; }
    if (k == "oldAge") { ants.year.oldAge = (float)std::atof(v.c_str()); return true; }
    if (k == "oldDouble") { ants.year.oldDouble = (float)std::atof(v.c_str()); return true; }
    if (k == "coldStupor") { ants.year.coldStupor = (float)std::atof(v.c_str()); return true; }
    if (k == "coldStuporWinter") { ants.year.coldStuporWinter = (float)std::atof(v.c_str()); return true; }
    if (k == "heatStupor") { ants.year.heatStupor = (float)std::atof(v.c_str()); return true; }
    if (k == "heatRecover") { ants.year.heatRecover = (float)std::atof(v.c_str()); return true; }
    if (k == "queenLife") { ants.year.queenLife = (float)std::atof(v.c_str()); return true; }
    if (k == "sexualWorkers") { ants.year.sexualWorkers = std::atoi(v.c_str()); return true; }
    if (k == "sexualFill") { ants.year.sexualFill = (float)std::atof(v.c_str()); return true; }
    if (k == "sexualYears") { ants.year.sexualYears = (float)std::atof(v.c_str()); return true; }
    if (k == "sexualShare") { ants.year.sexualShare = (float)std::atof(v.c_str()); return true; }
    if (k == "maleDay") { ants.year.maleDay = (float)std::atof(v.c_str()); return true; }
    if (k == "gyneDays") { ants.year.gyneDays = (float)std::atof(v.c_str()); return true; }
    if (k == "flightTemp") { ants.year.flightTemp = (float)std::atof(v.c_str()); return true; }
    if (k == "flightWind") { ants.year.flightWind = (float)std::atof(v.c_str()); return true; }
    if (k == "hygieneOn") { ants.hygiene.hygieneOn = B(v); return true; }
    if (k == "toiletMax") { ants.hygiene.toiletMax = std::atoi(v.c_str()); return true; }
    if (k == "toiletSpacing") { ants.hygiene.toiletSpacing = (float)std::atof(v.c_str()); return true; }
    if (k == "toiletLeave") { ants.hygiene.toiletLeave = (float)std::atof(v.c_str()); return true; }
    if (k == "gutMeal") { ants.hygiene.gutMeal = (float)std::atof(v.c_str()); return true; }
    if (k == "toiletPause") { ants.hygiene.toiletPause = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseFresh") { ants.hygiene.corpseFresh = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseOld") { ants.hygiene.corpseOld = (float)std::atof(v.c_str()); return true; }
    if (k == "corpsePickStep") { ants.hygiene.corpsePickStep = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseCarriers") { ants.hygiene.corpseCarriers = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseOthers") { ants.hygiene.corpseOthers = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseSeek") { ants.hygiene.corpseSeek = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseLay") { ants.hygiene.corpseLay = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseSick") { ants.hygiene.corpseSick = (float)std::atof(v.c_str()); return true; }
    if (k == "corpseDecayDays") { ants.hygiene.corpseDecayDays = (float)std::atof(v.c_str()); return true; }
    if (k == "scrapPerFeed") { ants.hygiene.scrapPerFeed = (float)std::atof(v.c_str()); return true; }
    if (k == "wastePick") { ants.hygiene.wastePick = (float)std::atof(v.c_str()); return true; }
    if (k == "wasteMinAge") { ants.hygiene.wasteMinAge = (float)std::atof(v.c_str()); return true; }
    if (k == "wasteDecayDays") { ants.hygiene.wasteDecayDays = (float)std::atof(v.c_str()); return true; }
    if (k == "moldDaysMin") { ants.hygiene.moldDaysMin = (float)std::atof(v.c_str()); return true; }
    if (k == "moldDaysMax") { ants.hygiene.moldDaysMax = (float)std::atof(v.c_str()); return true; }
    if (k == "moldMoisture") { ants.hygiene.moldMoisture = (float)std::atof(v.c_str()); return true; }
    if (k == "sporeOutside") { ants.hygiene.sporeOutside = (float)std::atof(v.c_str()); return true; }
    if (k == "sporeSource") { ants.hygiene.sporeSource = (float)std::atof(v.c_str()); return true; }
    if (k == "sporeShare") { ants.hygiene.sporeShare = (float)std::atof(v.c_str()); return true; }
    if (k == "acidGuard") { ants.hygiene.acidGuard = (float)std::atof(v.c_str()); return true; }
    if (k == "groomClean") { ants.hygiene.groomClean = (float)std::atof(v.c_str()); return true; }
    if (k == "groomUnit") { ants.hygiene.groomUnit = (float)std::atof(v.c_str()); return true; }
    if (k == "groomUrge") { ants.hygiene.groomUrge = (float)std::atof(v.c_str()); return true; }
    if (k == "sporeDeath") { ants.hygiene.sporeDeath = (float)std::atof(v.c_str()); return true; }
    if (k == "keepOut") { ants.hygiene.keepOut = (float)std::atof(v.c_str()); return true; }
    if (k == "avoidMixed") { ants.hygiene.avoidMixed = (float)std::atof(v.c_str()); return true; }
    if (k == "broodClean") { ants.hygiene.broodClean = (float)std::atof(v.c_str()); return true; }
    if (k == "broodKill") { ants.hygiene.broodKill = (float)std::atof(v.c_str()); return true; }
    if (k == "dyingLeave") { ants.hygiene.dyingLeave = B(v); return true; }
    if (k == "dyingStay") { ants.hygiene.dyingStay = (float)std::atof(v.c_str()); return true; }
    if (k == "dyingDays") { ants.hygiene.dyingDays = (float)std::atof(v.c_str()); return true; }
    if (k == "sickSmell") { ants.hygiene.sickSmell = (float)std::atof(v.c_str()); return true; }
    if (k == "sickDays") { ants.hygiene.sickDays = (float)std::atof(v.c_str()); return true; }
    if (k == "sickLoad") { ants.hygiene.sickLoad = (float)std::atof(v.c_str()); return true; }
    if (k == "sickOut") { ants.hygiene.sickOut = (float)std::atof(v.c_str()); return true; }
    if (k == "sickLinger") { ants.hygiene.sickLinger = (float)std::atof(v.c_str()); return true; }
    if (k == "sickDeep") { ants.hygiene.sickDeep = (float)std::atof(v.c_str()); return true; }
    if (k == "alarmOn") { ants.alarm.alarmOn = B(v); return true; }
    if (k == "scentLife") { ants.alarm.scentLife = (float)std::atof(v.c_str()); return true; }
    if (k == "scentSpread") { ants.alarm.scentSpread = (float)std::atof(v.c_str()); return true; }
    if (k == "scentHalf") { ants.alarm.scentHalf = (float)std::atof(v.c_str()); return true; }
    if (k == "emit") { ants.alarm.emit = (float)std::atof(v.c_str()); return true; }
    if (k == "exciteRise") { ants.alarm.exciteRise = (float)std::atof(v.c_str()); return true; }
    if (k == "exciteFade") { ants.alarm.exciteFade = (float)std::atof(v.c_str()); return true; }
    if (k == "adaptTime") { ants.alarm.adaptTime = (float)std::atof(v.c_str()); return true; }
    if (k == "exciteAct") { ants.alarm.exciteAct = (float)std::atof(v.c_str()); return true; }
    if (k == "alarmPaceMin") { ants.alarm.alarmPaceMin = (float)std::atof(v.c_str()); return true; }
    if (k == "alarmPaceMax") { ants.alarm.alarmPaceMax = (float)std::atof(v.c_str()); return true; }
    if (k == "alarmPaceOut") { ants.alarm.alarmPaceOut = (float)std::atof(v.c_str()); return true; }
    if (k == "shakeTime") { ants.alarm.shakeTime = (float)std::atof(v.c_str()); return true; }
    if (k == "shakeRate") { ants.alarm.shakeRate = (float)std::atof(v.c_str()); return true; }
    if (k == "shakeSpore") { ants.alarm.shakeSpore = (float)std::atof(v.c_str()); return true; }
    if (k == "shakePass") { ants.alarm.shakePass = (float)std::atof(v.c_str()); return true; }
    if (k == "shakeExcite") { ants.alarm.shakeExcite = (float)std::atof(v.c_str()); return true; }
    if (k == "shakeRest") { ants.alarm.shakeRest = (float)std::atof(v.c_str()); return true; }
    if (k == "recognize") { ants.alarm.recognize = (float)std::atof(v.c_str()); return true; }
    if (k == "boldColony") { ants.alarm.boldColony = (float)std::atof(v.c_str()); return true; }
    if (k == "scentBold") { ants.alarm.scentBold = (float)std::atof(v.c_str()); return true; }
    if (k == "queenCalm") { ants.alarm.queenCalm = (float)std::atof(v.c_str()); return true; }
    if (k == "aphidGuard") { ants.alarm.aphidGuard = (float)std::atof(v.c_str()); return true; }
    if (k == "biteIntruder") { ants.alarm.biteIntruder = (float)std::atof(v.c_str()); return true; }
    if (k == "biteBack") { ants.alarm.biteBack = (float)std::atof(v.c_str()); return true; }
    if (k == "acidEmit") { ants.alarm.acidEmit = (float)std::atof(v.c_str()); return true; }
    if (k == "guardTime") { ants.alarm.guardTime = (float)std::atof(v.c_str()); return true; }
    if (k == "guardNear") { ants.alarm.guardNear = (float)std::atof(v.c_str()); return true; }
    if (k == "guardFar") { ants.alarm.guardFar = (float)std::atof(v.c_str()); return true; }
    if (k == "guardColony") { ants.alarm.guardColony = std::atoi(v.c_str()); return true; }
    if (k == "intrudersPerDay") { ants.alarm.intrudersPerDay = (float)std::atof(v.c_str()); return true; }
    if (k == "disturbTime") { ants.alarm.disturbTime = (float)std::atof(v.c_str()); return true; }
    if (k == "knockDepth") { ants.alarm.knockDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "lightDepth") { ants.alarm.lightDepth = (float)std::atof(v.c_str()); return true; }
    if (k == "lightShock") { ants.alarm.lightShock = (float)std::atof(v.c_str()); return true; }
    if (k == "leaveStress") { ants.alarm.leaveStress = (float)std::atof(v.c_str()); return true; }
    if (k == "campTime") { ants.alarm.campTime = (float)std::atof(v.c_str()); return true; }
    if (k == "evacTime") { ants.alarm.evacTime = (float)std::atof(v.c_str()); return true; }
    if (k == "tasksOn") { ants.tasks.tasksOn = B(v); return true; }
    if (k == "steepness") { ants.tasks.steepness = (float)std::atof(v.c_str()); return true; }
    if (k == "thresholdBase") { ants.tasks.thresholdBase = (float)std::atof(v.c_str()); return true; }
    if (k == "spread") { ants.tasks.spread = (float)std::atof(v.c_str()); return true; }
    if (k == "diligence") { ants.tasks.diligence = (float)std::atof(v.c_str()); return true; }
    if (k == "lazyShare") { ants.tasks.lazyShare = (float)std::atof(v.c_str()); return true; }
    if (k == "lazyWork") { ants.tasks.lazyWork = (float)std::atof(v.c_str()); return true; }
    if (k == "lazyAwake") { ants.tasks.lazyAwake = (float)std::atof(v.c_str()); return true; }
    if (k == "forageZeal") { ants.tasks.forageZeal = (float)std::atof(v.c_str()); return true; }
    if (k == "lazyFrom") { ants.tasks.lazyFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "lazyFull") { ants.tasks.lazyFull = (float)std::atof(v.c_str()); return true; }
    if (k == "nightWake") { ants.tasks.nightWake = (float)std::atof(v.c_str()); return true; }
    if (k == "unrestDays") { ants.tasks.unrestDays = (float)std::atof(v.c_str()); return true; }
    if (k == "unrestWake") { ants.tasks.unrestWake = (float)std::atof(v.c_str()); return true; }
    if (k == "unrestWalk") { ants.tasks.unrestWalk = (float)std::atof(v.c_str()); return true; }
    if (k == "checkSeconds") { ants.tasks.checkSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "colonySpread") { ants.tasks.colonySpread = (float)std::atof(v.c_str()); return true; }
    if (k == "digStartRate") { ants.tasks.digStartRate = (float)std::atof(v.c_str()); return true; }
    if (k == "digDemandGain") { ants.tasks.digDemandGain = (float)std::atof(v.c_str()); return true; }
    if (k == "digStopMin") { ants.tasks.digStopMin = (float)std::atof(v.c_str()); return true; }
    if (k == "digAge") { ants.tasks.digAge = (float)std::atof(v.c_str()); return true; }
    if (k == "digFreshShare") { ants.tasks.digFreshShare = (float)std::atof(v.c_str()); return true; }
    if (k == "digBookFrom") { ants.tasks.digBookFrom = (float)std::atof(v.c_str()); return true; }
    if (k == "digBookStart") { ants.tasks.digBookStart = (float)std::atof(v.c_str()); return true; }
    if (k == "digShareMax") { ants.tasks.digShareMax = (float)std::atof(v.c_str()); return true; }
    if (k == "digCrew") { ants.tasks.digCrew = std::atoi(v.c_str()); return true; }
    if (k == "buildEager") { ants.tasks.buildEager = (float)std::atof(v.c_str()); return true; }
    if (k == "digShareFast") { ants.tasks.digShareFast = (float)std::atof(v.c_str()); return true; }
    if (k == "crowdPerNeed") { ants.tasks.crowdPerNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "crowdNeedMax") { ants.tasks.crowdNeedMax = (float)std::atof(v.c_str()); return true; }
    if (k == "digFreshLoads") { ants.tasks.digFreshLoads = (float)std::atof(v.c_str()); return true; }
    if (k == "trappedRate") { ants.tasks.trappedRate = (float)std::atof(v.c_str()); return true; }
    if (k == "idleStop") { ants.tasks.idleStop = (float)std::atof(v.c_str()); return true; }
    if (k == "stimGrow") { ants.tasks.stimGrow = (float)std::atof(v.c_str()); return true; }
    if (k == "stimWork") { ants.tasks.stimWork = (float)std::atof(v.c_str()); return true; }
    if (k == "ageFull") { ants.tasks.ageFull = (float)std::atof(v.c_str()); return true; }
    if (k == "sizeEffect") { ants.tasks.sizeEffect = (float)std::atof(v.c_str()); return true; }
    if (k == "hungerStop") { ants.tasks.hungerStop = (float)std::atof(v.c_str()); return true; }
    if (k == "thirstStop") { ants.tasks.thirstStop = (float)std::atof(v.c_str()); return true; }
    if (k == "broodNeed") { ants.tasks.broodNeed = (float)std::atof(v.c_str()); return true; }
    if (k == "broodCareTime") { ants.tasks.broodCareTime = (float)std::atof(v.c_str()); return true; }
    if (k == "larvaBeg") { ants.tasks.larvaBeg = (float)std::atof(v.c_str()); return true; }
    if (k == "queenCareSeconds") { ants.tasks.queenCareSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "relayRate") { ants.tasks.relayRate = (float)std::atof(v.c_str()); return true; }
    if (k == "relayMinutes") { ants.tasks.relayMinutes = (float)std::atof(v.c_str()); return true; }
    if (k == "relayEmpty") { ants.tasks.relayEmpty = (float)std::atof(v.c_str()); return true; }
    if (k == "coldCluster") { ants.tasks.coldCluster = (float)std::atof(v.c_str()); return true; }
    if (k == "fleeHeat") { ants.tasks.fleeHeat = (float)std::atof(v.c_str()); return true; }
    if (k == "fleePull") { ants.tasks.fleePull = (float)std::atof(v.c_str()); return true; }
    if (k == "forageShare") { ants.tasks.forageShare = (float)std::atof(v.c_str()); return true; }
    if (k == "forageHunger") { ants.tasks.forageHunger = (float)std::atof(v.c_str()); return true; }
    if (k == "scoutShare") { ants.tasks.scoutShare = (float)std::atof(v.c_str()); return true; }
    if (k == "leaveInner") { ants.tasks.leaveInner = (float)std::atof(v.c_str()); return true; }
    if (k == "groupHold") { ants.tasks.groupHold = (float)std::atof(v.c_str()); return true; }
    if (k == "leaveForager") { ants.tasks.leaveForager = (float)std::atof(v.c_str()); return true; }
    if (k == "napSeconds") { ants.tasks.napSeconds = (float)std::atof(v.c_str()); return true; }
    if (k == "napGap") { ants.tasks.napGap = (float)std::atof(v.c_str()); return true; }
    if (k == "sleepRate") { ants.tasks.sleepRate = (float)std::atof(v.c_str()); return true; }
    if (k == "minAwake") { ants.tasks.minAwake = (float)std::atof(v.c_str()); return true; }
    if (k == "queenSleep") { ants.tasks.queenSleep = (float)std::atof(v.c_str()); return true; }
    if (k == "queenAwake") { ants.tasks.queenAwake = (float)std::atof(v.c_str()); return true; }
    if (k == "sleepWall") { ants.tasks.sleepWall = (float)std::atof(v.c_str()); return true; }
    if (k == "sleepAlone") { ants.tasks.sleepAlone = (float)std::atof(v.c_str()); return true; }
    if (k == "huddleInner") { ants.tasks.huddleInner = (float)std::atof(v.c_str()); return true; }
    if (k == "huddleForager") { ants.tasks.huddleForager = (float)std::atof(v.c_str()); return true; }
    if (k == "foragerGroup") { ants.tasks.foragerGroup = std::atoi(v.c_str()); return true; }
    if (k == "foragerGap") { ants.tasks.foragerGap = (float)std::atof(v.c_str()); return true; }
    if (k == "doorQueue") { ants.tasks.doorQueue = std::atoi(v.c_str()); return true; }
    if (k == "foragerDoor") { ants.tasks.foragerDoor = std::atoi(v.c_str()); return true; }
    if (k == "restDoor") { ants.tasks.restDoor = std::atoi(v.c_str()); return true; }
    if (k == "restRoom") { ants.tasks.restRoom = (float)std::atof(v.c_str()); return true; }
    if (k == "restStill") { ants.tasks.restStill = (float)std::atof(v.c_str()); return true; }
    if (k == "restStir") { ants.tasks.restStir = (float)std::atof(v.c_str()); return true; }
    if (k == "restSqueeze") { ants.tasks.restSqueeze = (float)std::atof(v.c_str()); return true; }
    if (k == "restAir") { ants.tasks.restAir = (float)std::atof(v.c_str()); return true; }
    if (k == "restAirTight") { ants.tasks.restAirTight = (float)std::atof(v.c_str()); return true; }
    if (k == "waitDig") { ants.tasks.waitDig = (float)std::atof(v.c_str()); return true; }
    if (k == "broodSeats") { ants.tasks.broodSeats = (float)std::atof(v.c_str()); return true; }
    if (k == "restRoomTunnel") { ants.tasks.restRoomTunnel = (float)std::atof(v.c_str()); return true; }
    if (k == "waitEnter") { ants.tasks.waitEnter = std::atoi(v.c_str()); return true; }
    if (k == "waitSpace") { ants.tasks.waitSpace = std::atoi(v.c_str()); return true; }
    if (k == "waitTrail") { ants.tasks.waitTrail = (float)std::atof(v.c_str()); return true; }
    if (k == "restAtBrood") { ants.tasks.restAtBrood = B(v); return true; }
    if (k == "heapPull") { ants.tasks.heapPull = (float)std::atof(v.c_str()); return true; }
    if (k == "heapSpace") { ants.tasks.heapSpace = (float)std::atof(v.c_str()); return true; }
    if (k == "queenRoom") { ants.tasks.queenRoom = (float)std::atof(v.c_str()); return true; }
    if (k == "queenCourt") { ants.tasks.queenCourt = (float)std::atof(v.c_str()); return true; }
    if (k == "huddleStay") { ants.tasks.huddleStay = std::atoi(v.c_str()); return true; }
    if (k == "huddleStayForager") { ants.tasks.huddleStayForager = std::atoi(v.c_str()); return true; }
    if (k == "foragerMemory") { ants.tasks.foragerMemory = (float)std::atof(v.c_str()); return true; }
    if (k == "foragerDays") { ants.tasks.foragerDays = (float)std::atof(v.c_str()); return true; }
    if (k == "fetchShare") { ants.tasks.fetchShare = (float)std::atof(v.c_str()); return true; }
    if (k == "homeDays") { ants.tasks.homeDays = (float)std::atof(v.c_str()); return true; }
    if (k == "homeRadius") { ants.tasks.homeRadius = (float)std::atof(v.c_str()); return true; }
    if (k == "homeRest") { ants.tasks.homeRest = (float)std::atof(v.c_str()); return true; }
    if (k == "homeTask") { ants.tasks.homeTask = (float)std::atof(v.c_str()); return true; }
    if (k == "foragerDeliver") { ants.tasks.foragerDeliver = (float)std::atof(v.c_str()); return true; }
    if (k == "connectAtStart") { ants.connect.connectAtStart = B(v); return true; }
    if (k == "connectSizeX") { ants.connect.connectSizeX = std::atoi(v.c_str()); return true; }
    if (k == "connectGap") { ants.connect.connectGap = std::atoi(v.c_str()); return true; }
    if (k == "connectTube") { ants.connect.connectTube = std::atoi(v.c_str()); return true; }
    if (k == "connectZ") { ants.connect.connectZ = (float)std::atof(v.c_str()); return true; }
    if (k == "connectNest") { ants.connect.connectNest = B(v); return true; }
    if (k == "connectSettle") { ants.connect.connectSettle = (float)std::atof(v.c_str()); return true; }
    if (k == "connectShare") { ants.connect.connectShare = (float)std::atof(v.c_str()); return true; }
    if (k == "connectEvery") { ants.connect.connectEvery = (float)std::atof(v.c_str()); return true; }
    if (k == "connectSugar") { ants.connect.connectSugar = B(v); return true; }
    err = "Unbekannter Wert '" + k + "' (siehe antsim params)";
    return false;
}

bool GetSetting(const SoilSettings& soil, const AntSettings& ants, const MotionSettings& motion, const std::string& k, std::string& out, std::string& err)
{
    char b[64];
    if (k == "soil.cellSize") { std::snprintf(b, sizeof b, "%g", (double)soil.cellSize); out = b; return true; }
    if (k == "soil.sizeX") { std::snprintf(b, sizeof b, "%d", soil.sizeX); out = b; return true; }
    if (k == "soil.sizeY") { std::snprintf(b, sizeof b, "%d", soil.sizeY); out = b; return true; }
    if (k == "soil.sizeZ") { std::snprintf(b, sizeof b, "%d", soil.sizeZ); out = b; return true; }
    if (k == "soil.soilHeight") { std::snprintf(b, sizeof b, "%d", soil.soilHeight); out = b; return true; }
    if (k == "soil.roundGlass") { std::snprintf(b, sizeof b, "%s", soil.roundGlass ? "true" : "false"); out = b; return true; }
    if (k == "soil.startMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.startMoisture); out = b; return true; }
    if (k == "soil.hillHeight") { std::snprintf(b, sizeof b, "%g", (double)soil.hillHeight); out = b; return true; }
    if (k == "soil.collapseRate") { std::snprintf(b, sizeof b, "%g", (double)soil.collapseRate); out = b; return true; }
    if (k == "soil.supportNeeded") { std::snprintf(b, sizeof b, "%g", (double)soil.supportNeeded); out = b; return true; }
    if (k == "soil.looseStickMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.looseStickMoisture); out = b; return true; }
    if (k == "soil.crumbleMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.crumbleMoisture); out = b; return true; }
    if (k == "soil.slideMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.slideMoisture); out = b; return true; }
    if (k == "soil.mudMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.mudMoisture); out = b; return true; }
    if (k == "soil.slideRate") { std::snprintf(b, sizeof b, "%g", (double)soil.slideRate); out = b; return true; }
    if (k == "soil.archStrength") { std::snprintf(b, sizeof b, "%g", (double)soil.archStrength); out = b; return true; }
    if (k == "soil.archExponent") { std::snprintf(b, sizeof b, "%g", (double)soil.archExponent); out = b; return true; }
    if (k == "soil.diffusion") { std::snprintf(b, sizeof b, "%g", (double)soil.diffusion); out = b; return true; }
    if (k == "soil.gravityFlow") { std::snprintf(b, sizeof b, "%g", (double)soil.gravityFlow); out = b; return true; }
    if (k == "soil.fieldCapacity") { std::snprintf(b, sizeof b, "%g", (double)soil.fieldCapacity); out = b; return true; }
    if (k == "soil.evaporation") { std::snprintf(b, sizeof b, "%g", (double)soil.evaporation); out = b; return true; }
    if (k == "soil.looseDrying") { std::snprintf(b, sizeof b, "%g", (double)soil.looseDrying); out = b; return true; }
    if (k == "soil.looseContact") { std::snprintf(b, sizeof b, "%g", (double)soil.looseContact); out = b; return true; }
    if (k == "soil.saturatedMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.saturatedMoisture); out = b; return true; }
    if (k == "soil.noDigDistance") { std::snprintf(b, sizeof b, "%d", soil.noDigDistance); out = b; return true; }
    if (k == "soil.saturationWater") { std::snprintf(b, sizeof b, "%g", (double)soil.saturationWater); out = b; return true; }
    if (k == "ants.antCount") { std::snprintf(b, sizeof b, "%d", ants.antCount); out = b; return true; }
    if (k == "ants.traitSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.traitSpread); out = b; return true; }
    if (k == "ants.colonyGrows") { std::snprintf(b, sizeof b, "%s", ants.colonyGrows ? "true" : "false"); out = b; return true; }
    if (k == "ants.startWorkers") { std::snprintf(b, sizeof b, "%d", ants.startWorkers); out = b; return true; }
    if (k == "ants.nestStart") { std::snprintf(b, sizeof b, "%d", (int)ants.nestStart); out = b; return true; }
    if (k == "ants.roundNestAtGlass") { std::snprintf(b, sizeof b, "%g", (double)ants.roundNestAtGlass); out = b; return true; }
    if (k == "ants.foundAtGlass") { std::snprintf(b, sizeof b, "%g", (double)ants.foundAtGlass); out = b; return true; }
    if (k == "ants.hatchSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.hatchSeconds); out = b; return true; }
    if (k == "ants.broodRatio") { std::snprintf(b, sizeof b, "%g", (double)ants.broodRatio); out = b; return true; }
    if (k == "ants.broodMin") { std::snprintf(b, sizeof b, "%d", ants.broodMin); out = b; return true; }
    if (k == "ants.startBrood") { std::snprintf(b, sizeof b, "%d", ants.startBrood); out = b; return true; }
    if (k == "ants.antSpeed") { std::snprintf(b, sizeof b, "%g", (double)ants.antSpeed); out = b; return true; }
    if (k == "ants.eggSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.eggSeconds); out = b; return true; }
    if (k == "ants.larvaSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.larvaSeconds); out = b; return true; }
    if (k == "ants.pupaSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.pupaSeconds); out = b; return true; }
    if (k == "ants.broodVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.broodVolume); out = b; return true; }
    if (k == "ants.queenVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.queenVolume); out = b; return true; }
    if (k == "ants.nurseVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.nurseVolume); out = b; return true; }
    if (k == "ants.nurseAge") { std::snprintf(b, sizeof b, "%g", (double)ants.nurseAge); out = b; return true; }
    if (k == "ants.workRate") { std::snprintf(b, sizeof b, "%g", (double)ants.workRate); out = b; return true; }
    if (k == "ants.stopRate") { std::snprintf(b, sizeof b, "%g", (double)ants.stopRate); out = b; return true; }
    if (k == "ants.thresholdMin") { std::snprintf(b, sizeof b, "%g", (double)ants.thresholdMin); out = b; return true; }
    if (k == "ants.thresholdMax") { std::snprintf(b, sizeof b, "%g", (double)ants.thresholdMax); out = b; return true; }
    if (k == "ants.nurseThreshold") { std::snprintf(b, sizeof b, "%g", (double)ants.nurseThreshold); out = b; return true; }
    if (k == "ants.callowAge") { std::snprintf(b, sizeof b, "%g", (double)ants.callowAge); out = b; return true; }
    if (k == "ants.foragerAge") { std::snprintf(b, sizeof b, "%g", (double)ants.foragerAge); out = b; return true; }
    if (k == "ants.forageRate") { std::snprintf(b, sizeof b, "%g", (double)ants.forageRate); out = b; return true; }
    if (k == "ants.sleepBout") { std::snprintf(b, sizeof b, "%g", (double)ants.sleepBout); out = b; return true; }
    if (k == "ants.awakeShare") { std::snprintf(b, sizeof b, "%g", (double)ants.awakeShare); out = b; return true; }
    if (k == "ants.nurseAwake") { std::snprintf(b, sizeof b, "%g", (double)ants.nurseAwake); out = b; return true; }
    if (k == "ants.forageTime") { std::snprintf(b, sizeof b, "%g", (double)ants.forageTime); out = b; return true; }
    if (k == "ants.workerLifespan") { std::snprintf(b, sizeof b, "%g", (double)ants.workerLifespan); out = b; return true; }
    if (k == "ants.lifeSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.lifeSpread); out = b; return true; }
    if (k == "ants.hungerForage") { std::snprintf(b, sizeof b, "%g", (double)ants.hungerForage); out = b; return true; }
    if (k == "ants.recruitRate") { std::snprintf(b, sizeof b, "%g", (double)ants.recruitRate); out = b; return true; }
    if (k == "ants.recruitTime") { std::snprintf(b, sizeof b, "%g", (double)ants.recruitTime); out = b; return true; }
    if (k == "ants.fidelityRate") { std::snprintf(b, sizeof b, "%g", (double)ants.fidelityRate); out = b; return true; }
    if (k == "ants.memoryFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.memoryFollow); out = b; return true; }
    if (k == "ants.foodSmell") { std::snprintf(b, sizeof b, "%g", (double)ants.foodSmell); out = b; return true; }
    if (k == "ants.foodTrailDeposit") { std::snprintf(b, sizeof b, "%g", (double)ants.foodTrailDeposit); out = b; return true; }
    if (k == "ants.foodTrailFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foodTrailFollow); out = b; return true; }
    if (k == "ants.foodTrailHalfLife") { std::snprintf(b, sizeof b, "%g", (double)ants.foodTrailHalfLife); out = b; return true; }
    if (k == "ants.naniticWorkers") { std::snprintf(b, sizeof b, "%d", ants.naniticWorkers); out = b; return true; }
    if (k == "ants.naniticSize") { std::snprintf(b, sizeof b, "%g", (double)ants.naniticSize); out = b; return true; }
    if (k == "ants.sizeSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.sizeSpread); out = b; return true; }
    if (k == "ants.baseCapacity") { std::snprintf(b, sizeof b, "%d", ants.baseCapacity); out = b; return true; }
    if (k == "ants.broodMoveRate") { std::snprintf(b, sizeof b, "%g", (double)ants.broodMoveRate); out = b; return true; }
    if (k == "ants.queenMoveWorkers") { std::snprintf(b, sizeof b, "%d", ants.queenMoveWorkers); out = b; return true; }
    if (k == "ants.queenMoveDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.queenMoveDepth); out = b; return true; }
    if (k == "ants.pupaChamberSwitch") { std::snprintf(b, sizeof b, "%g", (double)ants.pupaChamberSwitch); out = b; return true; }
    if (k == "ants.dayLength") { std::snprintf(b, sizeof b, "%g", (double)ants.dayLength); out = b; return true; }
    if (k == "ants.tempMean") { std::snprintf(b, sizeof b, "%g", (double)ants.tempMean); out = b; return true; }
    if (k == "ants.tempSwing") { std::snprintf(b, sizeof b, "%g", (double)ants.tempSwing); out = b; return true; }
    if (k == "ants.tempDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.tempDepth); out = b; return true; }
    if (k == "ants.pupaTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.pupaTemp); out = b; return true; }
    if (k == "ants.tempSwitch") { std::snprintf(b, sizeof b, "%g", (double)ants.tempSwitch); out = b; return true; }
    if (k == "ants.larvaGrown") { std::snprintf(b, sizeof b, "%g", (double)ants.larvaGrown); out = b; return true; }
    if (k == "ants.larvaSwitch") { std::snprintf(b, sizeof b, "%g", (double)ants.larvaSwitch); out = b; return true; }
    if (k == "ants.digDuration") { std::snprintf(b, sizeof b, "%g", (double)ants.digDuration); out = b; return true; }
    if (k == "ants.digSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.digSeconds); out = b; return true; }
    if (k == "ants.khDrop0") { std::snprintf(b, sizeof b, "%g", (double)ants.khDrop0); out = b; return true; }
    if (k == "ants.khDropN") { std::snprintf(b, sizeof b, "%g", (double)ants.khDropN); out = b; return true; }
    if (k == "ants.khMaxLoads") { std::snprintf(b, sizeof b, "%d", ants.khMaxLoads); out = b; return true; }
    if (k == "ants.pressShoulder") { std::snprintf(b, sizeof b, "%d", ants.pressShoulder); out = b; return true; }
    if (k == "ants.pressBuild") { std::snprintf(b, sizeof b, "%g", (double)ants.pressBuild); out = b; return true; }
    if (k == "ants.roofHeight") { std::snprintf(b, sizeof b, "%d", ants.roofHeight); out = b; return true; }
    if (k == "ants.khPick") { std::snprintf(b, sizeof b, "%g", (double)ants.khPick); out = b; return true; }
    if (k == "ants.maxDiggers") { std::snprintf(b, sizeof b, "%d", ants.maxDiggers); out = b; return true; }
    if (k == "ants.jamTurn") { std::snprintf(b, sizeof b, "%g", (double)ants.jamTurn); out = b; return true; }
    if (k == "ants.wetStop") { std::snprintf(b, sizeof b, "%g", (double)ants.wetStop); out = b; return true; }
    if (k == "ants.wetStopDist") { std::snprintf(b, sizeof b, "%g", (double)ants.wetStopDist); out = b; return true; }
    if (k == "ants.backfillChance") { std::snprintf(b, sizeof b, "%g", (double)ants.backfillChance); out = b; return true; }
    if (k == "ants.backfillDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.backfillDepth); out = b; return true; }
    if (k == "ants.digDryCost") { std::snprintf(b, sizeof b, "%g", (double)ants.digDryCost); out = b; return true; }
    if (k == "ants.digWetCost") { std::snprintf(b, sizeof b, "%g", (double)ants.digWetCost); out = b; return true; }
    if (k == "ants.quarterLoads") { std::snprintf(b, sizeof b, "%s", ants.quarterLoads ? "true" : "false"); out = b; return true; }
    if (k == "ants.bigLoadCapacity") { std::snprintf(b, sizeof b, "%d", ants.bigLoadCapacity); out = b; return true; }
    if (k == "ants.digChance") { std::snprintf(b, sizeof b, "%g", (double)ants.digChance); out = b; return true; }
    if (k == "ants.digPheromoneBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.digPheromoneBoost); out = b; return true; }
    if (k == "ants.branchChance") { std::snprintf(b, sizeof b, "%g", (double)ants.branchChance); out = b; return true; }
    if (k == "ants.tipSharpness") { std::snprintf(b, sizeof b, "%g", (double)ants.tipSharpness); out = b; return true; }
    if (k == "ants.tunnelWidth") { std::snprintf(b, sizeof b, "%g", (double)ants.tunnelWidth); out = b; return true; }
    if (k == "ants.tunnelSizeWidth") { std::snprintf(b, sizeof b, "%g", (double)ants.tunnelSizeWidth); out = b; return true; }
    if (k == "ants.tunnelWidthSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.tunnelWidthSpread); out = b; return true; }
    if (k == "ants.slope") { std::snprintf(b, sizeof b, "%g", (double)ants.slope); out = b; return true; }
    if (k == "ants.slopeWidth") { std::snprintf(b, sizeof b, "%g", (double)ants.slopeWidth); out = b; return true; }
    if (k == "ants.mergeAvoid") { std::snprintf(b, sizeof b, "%g", (double)ants.mergeAvoid); out = b; return true; }
    if (k == "ants.glassStick") { std::snprintf(b, sizeof b, "%g", (double)ants.glassStick); out = b; return true; }
    if (k == "ants.bottomMargin") { std::snprintf(b, sizeof b, "%g", (double)ants.bottomMargin); out = b; return true; }
    if (k == "ants.deepBranch") { std::snprintf(b, sizeof b, "%g", (double)ants.deepBranch); out = b; return true; }
    if (k == "ants.targetDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.targetDepth); out = b; return true; }
    if (k == "ants.depthPerSize") { std::snprintf(b, sizeof b, "%g", (double)ants.depthPerSize); out = b; return true; }
    if (k == "ants.depthPower") { std::snprintf(b, sizeof b, "%g", (double)ants.depthPower); out = b; return true; }
    if (k == "ants.depthLead") { std::snprintf(b, sizeof b, "%g", (double)ants.depthLead); out = b; return true; }
    if (k == "ants.depthPerVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.depthPerVolume); out = b; return true; }
    if (k == "ants.depthLate") { std::snprintf(b, sizeof b, "%g", (double)ants.depthLate); out = b; return true; }
    if (k == "ants.depthLateFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.depthLateFrom); out = b; return true; }
    if (k == "ants.lateFocus") { std::snprintf(b, sizeof b, "%g", (double)ants.lateFocus); out = b; return true; }
    if (k == "ants.lateFirst") { std::snprintf(b, sizeof b, "%g", (double)ants.lateFirst); out = b; return true; }
    if (k == "ants.lateSlope") { std::snprintf(b, sizeof b, "%g", (double)ants.lateSlope); out = b; return true; }
    if (k == "ants.deepFirst") { std::snprintf(b, sizeof b, "%g", (double)ants.deepFirst); out = b; return true; }
    if (k == "ants.deepFirstCrowd") { std::snprintf(b, sizeof b, "%g", (double)ants.deepFirstCrowd); out = b; return true; }
    if (k == "ants.deepFirstUntil") { std::snprintf(b, sizeof b, "%g", (double)ants.deepFirstUntil); out = b; return true; }
    if (k == "ants.deepFocus") { std::snprintf(b, sizeof b, "%g", (double)ants.deepFocus); out = b; return true; }
    if (k == "ants.sideFocus") { std::snprintf(b, sizeof b, "%g", (double)ants.sideFocus); out = b; return true; }
    if (k == "ants.galleryGo") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryGo); out = b; return true; }
    if (k == "ants.galleryStart") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryStart); out = b; return true; }
    if (k == "ants.galleryFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryFrom); out = b; return true; }
    if (k == "ants.galleryFromCrowd") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryFromCrowd); out = b; return true; }
    if (k == "ants.galleryDeep") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryDeep); out = b; return true; }
    if (k == "ants.galleryCrew") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryCrew); out = b; return true; }
    if (k == "ants.galleryWander") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryWander); out = b; return true; }
    if (k == "ants.galleryGap") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryGap); out = b; return true; }
    if (k == "ants.galleryOut") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryOut); out = b; return true; }
    if (k == "ants.nestVaries") { std::snprintf(b, sizeof b, "%g", (double)ants.nestVaries); out = b; return true; }
    if (k == "ants.galleryDemand") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryDemand); out = b; return true; }
    if (k == "ants.galleryReach") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryReach); out = b; return true; }
    if (k == "ants.shaftReach") { std::snprintf(b, sizeof b, "%g", (double)ants.shaftReach); out = b; return true; }
    if (k == "ants.galleryHigh") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryHigh); out = b; return true; }
    if (k == "ants.chamberCrew") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberCrew); out = b; return true; }
    if (k == "ants.chamberAside") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberAside); out = b; return true; }
    if (k == "ants.galleryCalm") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryCalm); out = b; return true; }
    if (k == "ants.galleryRoom") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryRoom); out = b; return true; }
    if (k == "ants.shaftApart") { std::snprintf(b, sizeof b, "%g", (double)ants.shaftApart); out = b; return true; }
    if (k == "ants.galleryFork") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryFork); out = b; return true; }
    if (k == "ants.galleryDown") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryDown); out = b; return true; }
    if (k == "ants.galleryNest") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryNest); out = b; return true; }
    if (k == "ants.galleryLoop") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryLoop); out = b; return true; }
    if (k == "ants.galleryUp") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryUp); out = b; return true; }
    if (k == "ants.entranceDemand") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceDemand); out = b; return true; }
    if (k == "ants.entranceApart") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceApart); out = b; return true; }
    if (k == "ants.deepCrowd") { std::snprintf(b, sizeof b, "%g", (double)ants.deepCrowd); out = b; return true; }
    if (k == "ants.deepSlope") { std::snprintf(b, sizeof b, "%g", (double)ants.deepSlope); out = b; return true; }
    if (k == "ants.nestSizeVaries") { std::snprintf(b, sizeof b, "%g", (double)ants.nestSizeVaries); out = b; return true; }
    if (k == "ants.nestDoorsVary") { std::snprintf(b, sizeof b, "%g", (double)ants.nestDoorsVary); out = b; return true; }
    if (k == "ants.chamberRadiusMin") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberRadiusMin); out = b; return true; }
    if (k == "ants.chamberRadiusMax") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberRadiusMax); out = b; return true; }
    if (k == "ants.chamberMain") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberMain); out = b; return true; }
    if (k == "ants.chamberHeight") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberHeight); out = b; return true; }
    if (k == "ants.shaftBook") { std::snprintf(b, sizeof b, "%g", (double)ants.shaftBook); out = b; return true; }
    if (k == "ants.shaftHold") { std::snprintf(b, sizeof b, "%g", (double)ants.shaftHold); out = b; return true; }
    if (k == "ants.branchHold") { std::snprintf(b, sizeof b, "%g", (double)ants.branchHold); out = b; return true; }
    if (k == "ants.roomCrew") { std::snprintf(b, sizeof b, "%g", (double)ants.roomCrew); out = b; return true; }
    if (k == "ants.chamberStart") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberStart); out = b; return true; }
    if (k == "ants.chamberSide") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberSide); out = b; return true; }
    if (k == "ants.chamberSpacing") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberSpacing); out = b; return true; }
    if (k == "ants.chamberLow") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberLow); out = b; return true; }
    if (k == "ants.chamberMinDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberMinDepth); out = b; return true; }
    if (k == "ants.chamberChance") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberChance); out = b; return true; }
    if (k == "ants.corpseRipe") { std::snprintf(b, sizeof b, "%g", (double)ants.corpseRipe); out = b; return true; }
    if (k == "ants.corpsePick") { std::snprintf(b, sizeof b, "%g", (double)ants.corpsePick); out = b; return true; }
    if (k == "ants.middenMinDist") { std::snprintf(b, sizeof b, "%g", (double)ants.middenMinDist); out = b; return true; }
    if (k == "ants.middenDrop") { std::snprintf(b, sizeof b, "%g", (double)ants.middenDrop); out = b; return true; }
    if (k == "ants.middenBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.middenBoost); out = b; return true; }
    if (k == "ants.corpseDecay") { std::snprintf(b, sizeof b, "%g", (double)ants.corpseDecay); out = b; return true; }
    if (k == "ants.tipChamberChance") { std::snprintf(b, sizeof b, "%g", (double)ants.tipChamberChance); out = b; return true; }
    if (k == "ants.nicheChance") { std::snprintf(b, sizeof b, "%g", (double)ants.nicheChance); out = b; return true; }
    if (k == "ants.chamberGap") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberGap); out = b; return true; }
    if (k == "ants.chamberReach") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberReach); out = b; return true; }
    if (k == "ants.nicheMinDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.nicheMinDepth); out = b; return true; }
    if (k == "ants.nicheFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.nicheFrom); out = b; return true; }
    if (k == "ants.chamberDig") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberDig); out = b; return true; }
    if (k == "ants.chamberBook") { std::snprintf(b, sizeof b, "%d", ants.chamberBook); out = b; return true; }
    if (k == "ants.tunnelBook") { std::snprintf(b, sizeof b, "%g", (double)ants.tunnelBook); out = b; return true; }
    if (k == "ants.restVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.restVolume); out = b; return true; }
    if (k == "ants.exitDig") { std::snprintf(b, sizeof b, "%g", (double)ants.exitDig); out = b; return true; }
    if (k == "ants.exitDemand") { std::snprintf(b, sizeof b, "%g", (double)ants.exitDemand); out = b; return true; }
    if (k == "ants.entranceDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceDepth); out = b; return true; }
    if (k == "ants.entranceChance") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceChance); out = b; return true; }
    if (k == "ants.exitLength") { std::snprintf(b, sizeof b, "%d", ants.exitLength); out = b; return true; }
    if (k == "ants.glassOpenness") { std::snprintf(b, sizeof b, "%g", (double)ants.glassOpenness); out = b; return true; }
    if (k == "ants.forwardDig") { std::snprintf(b, sizeof b, "%g", (double)ants.forwardDig); out = b; return true; }
    if (k == "ants.wallBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.wallBoost); out = b; return true; }
    if (k == "ants.dropChance") { std::snprintf(b, sizeof b, "%g", (double)ants.dropChance); out = b; return true; }
    if (k == "ants.moundBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.moundBoost); out = b; return true; }
    if (k == "ants.dumpSide") { std::snprintf(b, sizeof b, "%g", (double)ants.dumpSide); out = b; return true; }
    if (k == "ants.entranceAvoid") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceAvoid); out = b; return true; }
    if (k == "ants.entranceClear") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceClear); out = b; return true; }
    if (k == "ants.entranceWide") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceWide); out = b; return true; }
    if (k == "ants.clearDig") { std::snprintf(b, sizeof b, "%g", (double)ants.clearDig); out = b; return true; }
    if (k == "ants.plugSmell") { std::snprintf(b, sizeof b, "%g", (double)ants.plugSmell); out = b; return true; }
    if (k == "ants.maxCarryTime") { std::snprintf(b, sizeof b, "%g", (double)ants.maxCarryTime); out = b; return true; }
    if (k == "ants.trappedDrop") { std::snprintf(b, sizeof b, "%g", (double)ants.trappedDrop); out = b; return true; }
    if (k == "ants.minSurfaceSteps") { std::snprintf(b, sizeof b, "%d", ants.minSurfaceSteps); out = b; return true; }
    if (k == "ants.persistence") { std::snprintf(b, sizeof b, "%g", (double)ants.persistence); out = b; return true; }
    if (k == "ants.surfacePersistence") { std::snprintf(b, sizeof b, "%g", (double)ants.surfacePersistence); out = b; return true; }
    if (k == "ants.upBias") { std::snprintf(b, sizeof b, "%g", (double)ants.upBias); out = b; return true; }
    if (k == "ants.homeBias") { std::snprintf(b, sizeof b, "%g", (double)ants.homeBias); out = b; return true; }
    if (k == "ants.homeStraight") { std::snprintf(b, sizeof b, "%g", (double)ants.homeStraight); out = b; return true; }
    if (k == "ants.dumpStraight") { std::snprintf(b, sizeof b, "%g", (double)ants.dumpStraight); out = b; return true; }
    if (k == "ants.downBias") { std::snprintf(b, sizeof b, "%g", (double)ants.downBias); out = b; return true; }
    if (k == "ants.navigate") { std::snprintf(b, sizeof b, "%g", (double)ants.navigate); out = b; return true; }
    if (k == "ants.restPause") { std::snprintf(b, sizeof b, "%g", (double)ants.restPause); out = b; return true; }
    if (k == "ants.trailFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.trailFollow); out = b; return true; }
    if (k == "ants.digFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.digFollow); out = b; return true; }
    if (k == "ants.minClearance") { std::snprintf(b, sizeof b, "%d", ants.minClearance); out = b; return true; }
    if (k == "ants.glassWalk") { std::snprintf(b, sizeof b, "%g", (double)ants.glassWalk); out = b; return true; }
    if (k == "ants.nestVolumePerAnt") { std::snprintf(b, sizeof b, "%g", (double)ants.nestVolumePerAnt); out = b; return true; }
    if (k == "ants.nestVolumeFade") { std::snprintf(b, sizeof b, "%g", (double)ants.nestVolumeFade); out = b; return true; }
    if (k == "ants.nestWeek") { std::snprintf(b, sizeof b, "%g", (double)ants.nestWeek); out = b; return true; }
    if (k == "ants.nestAgeGrow") { std::snprintf(b, sizeof b, "%g", (double)ants.nestAgeGrow); out = b; return true; }
    if (k == "ants.nestVolumeMin") { std::snprintf(b, sizeof b, "%g", (double)ants.nestVolumeMin); out = b; return true; }
    if (k == "ants.crowdAvoid") { std::snprintf(b, sizeof b, "%g", (double)ants.crowdAvoid); out = b; return true; }
    if (k == "ants.crowding") { std::snprintf(b, sizeof b, "%g", (double)ants.crowding); out = b; return true; }
    if (k == "ants.trailDeposit") { std::snprintf(b, sizeof b, "%g", (double)ants.trailDeposit); out = b; return true; }
    if (k == "ants.digDeposit") { std::snprintf(b, sizeof b, "%g", (double)ants.digDeposit); out = b; return true; }
    if (k == "ants.trailHalfLife") { std::snprintf(b, sizeof b, "%g", (double)ants.trailHalfLife); out = b; return true; }
    if (k == "ants.digHalfLife") { std::snprintf(b, sizeof b, "%g", (double)ants.digHalfLife); out = b; return true; }
    if (k == "ants.buildDeposit") { std::snprintf(b, sizeof b, "%g", (double)ants.buildDeposit); out = b; return true; }
    if (k == "ants.buildLifetime") { std::snprintf(b, sizeof b, "%g", (double)ants.buildLifetime); out = b; return true; }
    if (k == "ants.buildHeat") { std::snprintf(b, sizeof b, "%g", (double)ants.buildHeat); out = b; return true; }
    if (k == "ants.buildBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.buildBoost); out = b; return true; }
    if (k == "ants.buildFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.buildFollow); out = b; return true; }
    if (k == "motion.enabled") { std::snprintf(b, sizeof b, "%s", motion.enabled ? "true" : "false"); out = b; return true; }
    if (k == "motion.walkBout") { std::snprintf(b, sizeof b, "%g", (double)motion.walkBout); out = b; return true; }
    if (k == "motion.stopTime") { std::snprintf(b, sizeof b, "%g", (double)motion.stopTime); out = b; return true; }
    if (k == "motion.groomShare") { std::snprintf(b, sizeof b, "%g", (double)motion.groomShare); out = b; return true; }
    if (k == "motion.groomTime") { std::snprintf(b, sizeof b, "%g", (double)motion.groomTime); out = b; return true; }
    if (k == "motion.meetRate") { std::snprintf(b, sizeof b, "%g", (double)motion.meetRate); out = b; return true; }
    if (k == "motion.meetTime") { std::snprintf(b, sizeof b, "%g", (double)motion.meetTime); out = b; return true; }
    if (k == "motion.carryFocus") { std::snprintf(b, sizeof b, "%g", (double)motion.carryFocus); out = b; return true; }
    if (k == "motion.restSlow") { std::snprintf(b, sizeof b, "%g", (double)motion.restSlow); out = b; return true; }
    if (k == "motion.restPause") { std::snprintf(b, sizeof b, "%g", (double)motion.restPause); out = b; return true; }
    if (k == "motion.speedJitter") { std::snprintf(b, sizeof b, "%g", (double)motion.speedJitter); out = b; return true; }
    if (k == "motion.rampTime") { std::snprintf(b, sizeof b, "%g", (double)motion.rampTime); out = b; return true; }
    if (k == "motion.surfaceSpeed") { std::snprintf(b, sizeof b, "%g", (double)motion.surfaceSpeed); out = b; return true; }
    if (k == "motion.nestSpeed") { std::snprintf(b, sizeof b, "%g", (double)motion.nestSpeed); out = b; return true; }
    if (k == "motion.maxBoost") { std::snprintf(b, sizeof b, "%g", (double)motion.maxBoost); out = b; return true; }
    if (k == "motion.keepThroughput") { std::snprintf(b, sizeof b, "%s", motion.keepThroughput ? "true" : "false"); out = b; return true; }
    if (k == "motion.tempSpeed") { std::snprintf(b, sizeof b, "%s", motion.tempSpeed ? "true" : "false"); out = b; return true; }
    if (k == "motion.tempQ10") { std::snprintf(b, sizeof b, "%g", (double)motion.tempQ10); out = b; return true; }
    if (k == "motion.tempRef") { std::snprintf(b, sizeof b, "%g", (double)motion.tempRef); out = b; return true; }
    if (k == "motion.tempMin") { std::snprintf(b, sizeof b, "%g", (double)motion.tempMin); out = b; return true; }
    if (k == "motion.tempMax") { std::snprintf(b, sizeof b, "%g", (double)motion.tempMax); out = b; return true; }
    if (k == "motion.wallSpeed") { std::snprintf(b, sizeof b, "%g", (double)motion.wallSpeed); out = b; return true; }
    if (k == "motion.slopeSpeed") { std::snprintf(b, sizeof b, "%g", (double)motion.slopeSpeed); out = b; return true; }
    if (k == "motion.tapTime") { std::snprintf(b, sizeof b, "%g", (double)motion.tapTime); out = b; return true; }
    if (k == "motion.traffic") { std::snprintf(b, sizeof b, "%s", motion.traffic ? "true" : "false"); out = b; return true; }
    if (k == "motion.laneAir") { std::snprintf(b, sizeof b, "%g", (double)motion.laneAir); out = b; return true; }
    if (k == "motion.trafficAvoid") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficAvoid); out = b; return true; }
    if (k == "motion.trafficWall") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficWall); out = b; return true; }
    if (k == "motion.trafficWait") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficWait); out = b; return true; }
    if (k == "motion.trafficPush") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficPush); out = b; return true; }
    if (k == "motion.trafficPushWidth") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficPushWidth); out = b; return true; }
    if (k == "motion.trafficPushTime") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficPushTime); out = b; return true; }
    if (k == "motion.trafficPushNest") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficPushNest); out = b; return true; }
    if (k == "motion.meander") { std::snprintf(b, sizeof b, "%g", (double)motion.meander); out = b; return true; }
    if (k == "motion.meanderWave") { std::snprintf(b, sizeof b, "%g", (double)motion.meanderWave); out = b; return true; }
    if (k == "motion.wander") { std::snprintf(b, sizeof b, "%g", (double)motion.wander); out = b; return true; }
    if (k == "motion.follow") { std::snprintf(b, sizeof b, "%g", (double)motion.follow); out = b; return true; }
    if (k == "motion.strideBodyLengths") { std::snprintf(b, sizeof b, "%g", (double)motion.strideBodyLengths); out = b; return true; }
    if (k == "motion.maxStepHz") { std::snprintf(b, sizeof b, "%g", (double)motion.maxStepHz); out = b; return true; }
    if (k == "motion.antennaHz") { std::snprintf(b, sizeof b, "%g", (double)motion.antennaHz); out = b; return true; }
    if (k == "motion.antennaSearchHz") { std::snprintf(b, sizeof b, "%g", (double)motion.antennaSearchHz); out = b; return true; }
    if (k == "motion.bodyPush") { std::snprintf(b, sizeof b, "%g", (double)motion.bodyPush); out = b; return true; }
    if (k == "motion.detailDistance") { std::snprintf(b, sizeof b, "%g", (double)motion.detailDistance); out = b; return true; }
    if (k == "motion.maxDetailed") { std::snprintf(b, sizeof b, "%d", motion.maxDetailed); out = b; return true; }
    if (k == "motion.collideIterations") { std::snprintf(b, sizeof b, "%d", motion.collideIterations); out = b; return true; }
    if (k == "motion.collideSoft") { std::snprintf(b, sizeof b, "%g", (double)motion.collideSoft); out = b; return true; }
    if (k == "food.enabled") { std::snprintf(b, sizeof b, "%s", motion.food.enabled ? "true" : "false"); out = b; return true; }
    if (k == "food.cropCapacity") { std::snprintf(b, sizeof b, "%g", (double)motion.food.cropCapacity); out = b; return true; }
    if (k == "food.drinkRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.drinkRate); out = b; return true; }
    if (k == "food.shareRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.shareRate); out = b; return true; }
    if (k == "food.minShareTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.minShareTime); out = b; return true; }
    if (k == "food.hungerTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.hungerTime); out = b; return true; }
    if (k == "food.queenHungerTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenHungerTime); out = b; return true; }
    if (k == "food.digestRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.digestRate); out = b; return true; }
    if (k == "food.ownNeed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.ownNeed); out = b; return true; }
    if (k == "food.begThreshold") { std::snprintf(b, sizeof b, "%g", (double)motion.food.begThreshold); out = b; return true; }
    if (k == "food.solicitRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.solicitRate); out = b; return true; }
    if (k == "food.giveFed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveFed); out = b; return true; }
    if (k == "food.giveSpread") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveSpread); out = b; return true; }
    if (k == "food.begFed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.begFed); out = b; return true; }
    if (k == "food.giveEase") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveEase); out = b; return true; }
    if (k == "food.giveKeep") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveKeep); out = b; return true; }
    if (k == "food.giveStarved") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveStarved); out = b; return true; }
    if (k == "food.larvaHungerTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaHungerTime); out = b; return true; }
    if (k == "food.larvaMeal") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaMeal); out = b; return true; }
    if (k == "food.larvaNeed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaNeed); out = b; return true; }
    if (k == "food.larvaFeedTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaFeedTime); out = b; return true; }
    if (k == "food.larvaFeedRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaFeedRate); out = b; return true; }
    if (k == "food.starveSlow") { std::snprintf(b, sizeof b, "%g", (double)motion.food.starveSlow); out = b; return true; }
    if (k == "food.sourceX") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sourceX); out = b; return true; }
    if (k == "food.sourceZ") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sourceZ); out = b; return true; }
    if (k == "food.sourceVolume") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sourceVolume); out = b; return true; }
    if (k == "food.refillTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.refillTime); out = b; return true; }
    if (k == "food.sourceRadius") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sourceRadius); out = b; return true; }
    if (k == "food.allogroomRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.allogroomRate); out = b; return true; }
    if (k == "food.allogroomTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.allogroomTime); out = b; return true; }
    if (k == "food.allogroomSpread") { std::snprintf(b, sizeof b, "%g", (double)motion.food.allogroomSpread); out = b; return true; }
    if (k == "food.allogroomMax") { std::snprintf(b, sizeof b, "%g", (double)motion.food.allogroomMax); out = b; return true; }
    if (k == "food.contactCells") { std::snprintf(b, sizeof b, "%g", (double)motion.food.contactCells); out = b; return true; }
    if (k == "food.bioOn") { std::snprintf(b, sizeof b, "%s", motion.food.bioOn ? "true" : "false"); out = b; return true; }
    if (k == "food.cropMax") { std::snprintf(b, sizeof b, "%g", (double)motion.food.cropMax); out = b; return true; }
    if (k == "food.refVolume") { std::snprintf(b, sizeof b, "%g", (double)motion.food.refVolume); out = b; return true; }
    if (k == "food.sugarEnergy") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sugarEnergy); out = b; return true; }
    if (k == "food.restPower") { std::snprintf(b, sizeof b, "%g", (double)motion.food.restPower); out = b; return true; }
    if (k == "food.walkFactor") { std::snprintf(b, sizeof b, "%g", (double)motion.food.walkFactor); out = b; return true; }
    if (k == "food.walkDuty") { std::snprintf(b, sizeof b, "%g", (double)motion.food.walkDuty); out = b; return true; }
    if (k == "food.metabQ10") { std::snprintf(b, sizeof b, "%g", (double)motion.food.metabQ10); out = b; return true; }
    if (k == "food.emptyThrottle") { std::snprintf(b, sizeof b, "%g", (double)motion.food.emptyThrottle); out = b; return true; }
    if (k == "food.fatInside") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatInside); out = b; return true; }
    if (k == "food.fatForager") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatForager); out = b; return true; }
    if (k == "food.fatShed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatShed); out = b; return true; }
    if (k == "food.fatOldAge") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatOldAge); out = b; return true; }
    if (k == "food.proteinEnergy") { std::snprintf(b, sizeof b, "%g", (double)motion.food.proteinEnergy); out = b; return true; }
    if (k == "food.waterQ10") { std::snprintf(b, sizeof b, "%g", (double)motion.food.waterQ10); out = b; return true; }
    if (k == "food.soilWetHum") { std::snprintf(b, sizeof b, "%g", (double)motion.food.soilWetHum); out = b; return true; }
    if (k == "food.soilDrink") { std::snprintf(b, sizeof b, "%g", (double)motion.food.soilDrink); out = b; return true; }
    if (k == "food.soilDrinkTo") { std::snprintf(b, sizeof b, "%g", (double)motion.food.soilDrinkTo); out = b; return true; }
    if (k == "food.insideTrips") { std::snprintf(b, sizeof b, "%g", (double)motion.food.insideTrips); out = b; return true; }
    if (k == "food.waterLoad") { std::snprintf(b, sizeof b, "%g", (double)motion.food.waterLoad); out = b; return true; }
    if (k == "food.fatGain") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatGain); out = b; return true; }
    if (k == "food.dryDays") { std::snprintf(b, sizeof b, "%g", (double)motion.food.dryDays); out = b; return true; }
    if (k == "food.nestDays") { std::snprintf(b, sizeof b, "%g", (double)motion.food.nestDays); out = b; return true; }
    if (k == "food.airDry") { std::snprintf(b, sizeof b, "%g", (double)motion.food.airDry); out = b; return true; }
    if (k == "food.airHumid") { std::snprintf(b, sizeof b, "%g", (double)motion.food.airHumid); out = b; return true; }
    if (k == "food.waterPerUl") { std::snprintf(b, sizeof b, "%g", (double)motion.food.waterPerUl); out = b; return true; }
    if (k == "food.cropDrink") { std::snprintf(b, sizeof b, "%g", (double)motion.food.cropDrink); out = b; return true; }
    if (k == "food.preyLoad") { std::snprintf(b, sizeof b, "%g", (double)motion.food.preyLoad); out = b; return true; }
    if (k == "food.preyTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.preyTime); out = b; return true; }
    if (k == "food.preyChew") { std::snprintf(b, sizeof b, "%g", (double)motion.food.preyChew); out = b; return true; }
    if (k == "food.bigPreyTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.bigPreyTime); out = b; return true; }
    if (k == "food.tapTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.tapTime); out = b; return true; }
    if (k == "food.larvaDays") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaDays); out = b; return true; }
    if (k == "food.larvaProtein") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaProtein); out = b; return true; }
    if (k == "food.larvaBite") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaBite); out = b; return true; }
    if (k == "food.larvaSugarShare") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaSugarShare); out = b; return true; }
    if (k == "food.larvaSip") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaSip); out = b; return true; }
    if (k == "food.queenLickRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenLickRate); out = b; return true; }
    if (k == "food.lickTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.lickTime); out = b; return true; }
    if (k == "food.larvaFeedBio") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaFeedBio); out = b; return true; }
    if (k == "food.queenProteinFull") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenProteinFull); out = b; return true; }
    if (k == "food.queenFoundingUse") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenFoundingUse); out = b; return true; }
    if (k == "food.queenProteinUse") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenProteinUse); out = b; return true; }
    if (k == "food.pupaFluidFrom") { std::snprintf(b, sizeof b, "%g", (double)motion.food.pupaFluidFrom); out = b; return true; }
    if (k == "food.pupaFluid") { std::snprintf(b, sizeof b, "%g", (double)motion.food.pupaFluid); out = b; return true; }
    if (k == "food.pupaFluidProtein") { std::snprintf(b, sizeof b, "%g", (double)motion.food.pupaFluidProtein); out = b; return true; }
    if (k == "food.pupaFluidRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.pupaFluidRate); out = b; return true; }
    if (k == "colony.timeLapse") { std::snprintf(b, sizeof b, "%g", (double)ants.colony.timeLapse); out = b; return true; }
    if (k == "colony.bookFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.colony.bookFrom); out = b; return true; }
    if (k == "colony.startWorkerAgeMin") { std::snprintf(b, sizeof b, "%g", (double)ants.colony.startWorkerAgeMin); out = b; return true; }
    if (k == "colony.startWorkerAgeMax") { std::snprintf(b, sizeof b, "%g", (double)ants.colony.startWorkerAgeMax); out = b; return true; }
    if (k == "habitat.habitatOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.habitatOn ? "true" : "false"); out = b; return true; }
    if (k == "habitat.decoOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.decoOn ? "true" : "false"); out = b; return true; }
    if (k == "habitat.streamOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.streamOn ? "true" : "false"); out = b; return true; }
    if (k == "habitat.streamSlip") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.streamSlip); out = b; return true; }
    if (k == "habitat.streamPaddle") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.streamPaddle); out = b; return true; }
    if (k == "habitat.streamHome") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.streamHome); out = b; return true; }
    if (k == "habitat.biotope") { std::snprintf(b, sizeof b, "%s", ants.habitat.biotope ? "true" : "false"); out = b; return true; }
    if (k == "habitat.endless") { std::snprintf(b, sizeof b, "%s", ants.habitat.endless ? "true" : "false"); out = b; return true; }
    if (k == "habitat.nestX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.nestX); out = b; return true; }
    if (k == "habitat.nestZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.nestZ); out = b; return true; }
    if (k == "habitat.nestDepth") { std::snprintf(b, sizeof b, "%d", ants.habitat.nestDepth); out = b; return true; }
    if (k == "habitat.startHollow") { std::snprintf(b, sizeof b, "%d", ants.habitat.startHollow); out = b; return true; }
    if (k == "habitat.sugarX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugarX); out = b; return true; }
    if (k == "habitat.sugarZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugarZ); out = b; return true; }
    if (k == "habitat.proteinX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.proteinX); out = b; return true; }
    if (k == "habitat.proteinZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.proteinZ); out = b; return true; }
    if (k == "habitat.waterX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.waterX); out = b; return true; }
    if (k == "habitat.waterZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.waterZ); out = b; return true; }
    if (k == "habitat.plantX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.plantX); out = b; return true; }
    if (k == "habitat.plantZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.plantZ); out = b; return true; }
    if (k == "habitat.lampX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.lampX); out = b; return true; }
    if (k == "habitat.lampZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.lampZ); out = b; return true; }
    if (k == "habitat.wetX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.wetX); out = b; return true; }
    if (k == "habitat.wetZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.wetZ); out = b; return true; }
    if (k == "habitat.wetLevel") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.wetLevel); out = b; return true; }
    if (k == "habitat.wetDepth") { std::snprintf(b, sizeof b, "%d", ants.habitat.wetDepth); out = b; return true; }
    if (k == "habitat.wetUpper") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.wetUpper); out = b; return true; }
    if (k == "habitat.middenX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.middenX); out = b; return true; }
    if (k == "habitat.middenZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.middenZ); out = b; return true; }
    if (k == "habitat.treatTime") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.treatTime); out = b; return true; }
    if (k == "habitat.treatEvery") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.treatEvery); out = b; return true; }
    if (k == "habitat.treatMolar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.treatMolar); out = b; return true; }
    if (k == "habitat.sugarMolar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugarMolar); out = b; return true; }
    if (k == "habitat.sugarVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugarVolume); out = b; return true; }
    if (k == "habitat.waterVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.waterVolume); out = b; return true; }
    if (k == "habitat.preyCount") { std::snprintf(b, sizeof b, "%d", ants.habitat.preyCount); out = b; return true; }
    if (k == "habitat.preyTeam") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.preyTeam); out = b; return true; }
    if (k == "habitat.preyTough") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.preyTough); out = b; return true; }
    if (k == "habitat.preyFight") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.preyFight); out = b; return true; }
    if (k == "habitat.preyWeak") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.preyWeak); out = b; return true; }
    if (k == "habitat.sugar2On") { std::snprintf(b, sizeof b, "%s", ants.habitat.sugar2On ? "true" : "false"); out = b; return true; }
    if (k == "habitat.sugar2X") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugar2X); out = b; return true; }
    if (k == "habitat.sugar2Z") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugar2Z); out = b; return true; }
    if (k == "habitat.sugar2Molar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugar2Molar); out = b; return true; }
    if (k == "habitat.lightHours") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.lightHours); out = b; return true; }
    if (k == "habitat.roomTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.roomTemp); out = b; return true; }
    if (k == "habitat.roomSwing") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.roomSwing); out = b; return true; }
    if (k == "habitat.heatTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.heatTemp); out = b; return true; }
    if (k == "habitat.heatMat") { std::snprintf(b, sizeof b, "%s", ants.habitat.heatMat ? "true" : "false"); out = b; return true; }
    if (k == "habitat.matContact") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.matContact); out = b; return true; }
    if (k == "habitat.matBottom") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.matBottom); out = b; return true; }
    if (k == "habitat.matTop") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.matTop); out = b; return true; }
    if (k == "habitat.lampRadius") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.lampRadius); out = b; return true; }
    if (k == "habitat.airHumidity") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.airHumidity); out = b; return true; }
    if (k == "habitat.pupaDryFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.pupaDryFrom); out = b; return true; }
    if (k == "habitat.broodDry") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.broodDry); out = b; return true; }
    if (k == "habitat.aphidStart") { std::snprintf(b, sizeof b, "%d", ants.habitat.aphidStart); out = b; return true; }
    if (k == "habitat.aphidMax") { std::snprintf(b, sizeof b, "%d", ants.habitat.aphidMax); out = b; return true; }
    if (k == "habitat.aphidMin") { std::snprintf(b, sizeof b, "%d", ants.habitat.aphidMin); out = b; return true; }
    if (k == "habitat.honeydewPerDay") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.honeydewPerDay); out = b; return true; }
    if (k == "habitat.honeydewDrop") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.honeydewDrop); out = b; return true; }
    if (k == "habitat.honeydewMolar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.honeydewMolar); out = b; return true; }
    if (k == "habitat.aphidDoubling") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidDoubling); out = b; return true; }
    if (k == "habitat.aphidLoss") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidLoss); out = b; return true; }
    if (k == "habitat.aphidCareTime") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidCareTime); out = b; return true; }
    if (k == "habitat.aphidEat") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidEat); out = b; return true; }
    if (k == "habitat.aphidEatSugar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidEatSugar); out = b; return true; }
    if (k == "habitat.aphidLarvaBrake") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidLarvaBrake); out = b; return true; }
    if (k == "habitat.aphidGuards") { std::snprintf(b, sizeof b, "%d", ants.habitat.aphidGuards); out = b; return true; }
    if (k == "habitat.aphidGuardTime") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidGuardTime); out = b; return true; }
    if (k == "habitat.aphidLoyal") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidLoyal); out = b; return true; }
    if (k == "habitat.mantleOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.mantleOn ? "true" : "false"); out = b; return true; }
    if (k == "habitat.mantleHeight") { std::snprintf(b, sizeof b, "%d", ants.habitat.mantleHeight); out = b; return true; }
    if (k == "habitat.mantleRadius") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.mantleRadius); out = b; return true; }
    if (k == "habitat.mantleRate") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.mantleRate); out = b; return true; }
    if (k == "habitat.beetleOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.beetleOn ? "true" : "false"); out = b; return true; }
    if (k == "habitat.beetlePerDay") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetlePerDay); out = b; return true; }
    if (k == "habitat.beetleGap") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleGap); out = b; return true; }
    if (k == "habitat.beetleStay") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleStay); out = b; return true; }
    if (k == "habitat.beetleEatTime") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleEatTime); out = b; return true; }
    if (k == "habitat.beetleAttack") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleAttack); out = b; return true; }
    if (k == "habitat.beetleBout") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleBout); out = b; return true; }
    if (k == "habitat.beetleBoutDev") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleBoutDev); out = b; return true; }
    if (k == "habitat.beetleAttackers") { std::snprintf(b, sizeof b, "%d", ants.habitat.beetleAttackers); out = b; return true; }
    if (k == "habitat.aphidProtein") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidProtein); out = b; return true; }
    if (k == "foraging.foragingOn") { std::snprintf(b, sizeof b, "%s", ants.foraging.foragingOn ? "true" : "false"); out = b; return true; }
    if (k == "foraging.trailLife") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailLife); out = b; return true; }
    if (k == "foraging.trailLongLife") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailLongLife); out = b; return true; }
    if (k == "foraging.trailLongShare") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailLongShare); out = b; return true; }
    if (k == "foraging.trailHeat") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailHeat); out = b; return true; }
    if (k == "foraging.trailDry") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailDry); out = b; return true; }
    if (k == "foraging.forkK") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.forkK); out = b; return true; }
    if (k == "foraging.trailHalf") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailHalf); out = b; return true; }
    if (k == "foraging.noticeTrail") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noticeTrail); out = b; return true; }
    if (k == "foraging.searchFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.searchFollow); out = b; return true; }
    if (k == "foraging.naiveCap") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.naiveCap); out = b; return true; }
    if (k == "foraging.trailFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailFollow); out = b; return true; }
    if (k == "foraging.strongFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.strongFollow); out = b; return true; }
    if (k == "foraging.trailStrong") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailStrong); out = b; return true; }
    if (k == "foraging.exciteFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.exciteFollow); out = b; return true; }
    if (k == "foraging.exciteHalf") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.exciteHalf); out = b; return true; }
    if (k == "foraging.uTurn") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.uTurn); out = b; return true; }
    if (k == "foraging.trailPull") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailPull); out = b; return true; }
    if (k == "foraging.memory1") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.memory1); out = b; return true; }
    if (k == "foraging.memory3") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.memory3); out = b; return true; }
    if (k == "foraging.returnPoor") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.returnPoor); out = b; return true; }
    if (k == "foraging.followDark") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.followDark); out = b; return true; }
    if (k == "foraging.avoidBusy") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.avoidBusy); out = b; return true; }
    if (k == "foraging.learnDark") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.learnDark); out = b; return true; }
    if (k == "foraging.homeSpeed") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.homeSpeed); out = b; return true; }
    if (k == "foraging.turnAway") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.turnAway); out = b; return true; }
    if (k == "foraging.turnBack") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.turnBack); out = b; return true; }
    if (k == "foraging.memorySpeed") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.memorySpeed); out = b; return true; }
    if (k == "foraging.layChance") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layChance); out = b; return true; }
    if (k == "foraging.spurn") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.spurn); out = b; return true; }
    if (k == "foraging.layPoor") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layPoor); out = b; return true; }
    if (k == "foraging.layProtein") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layProtein); out = b; return true; }
    if (k == "foraging.layOnTrail") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layOnTrail); out = b; return true; }
    if (k == "foraging.layRepeat") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layRepeat); out = b; return true; }
    if (k == "foraging.layRecruited") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layRecruited); out = b; return true; }
    if (k == "foraging.layWeaker") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layWeaker); out = b; return true; }
    if (k == "foraging.layDark") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layDark); out = b; return true; }
    if (k == "foraging.crowdHalf") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.crowdHalf); out = b; return true; }
    if (k == "foraging.homeSaturation") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.homeSaturation); out = b; return true; }
    if (k == "foraging.seekWater") { std::snprintf(b, sizeof b, "%s", ants.foraging.seekWater ? "true" : "false"); out = b; return true; }
    if (k == "foraging.layProteinNeed") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layProteinNeed); out = b; return true; }
    if (k == "foraging.leanFat") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.leanFat); out = b; return true; }
    if (k == "foraging.leanDays") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.leanDays); out = b; return true; }
    if (k == "foraging.seekProtein") { std::snprintf(b, sizeof b, "%s", ants.foraging.seekProtein ? "true" : "false"); out = b; return true; }
    if (k == "foraging.seekAphids") { std::snprintf(b, sizeof b, "%s", ants.foraging.seekAphids ? "true" : "false"); out = b; return true; }
    if (k == "foraging.fetchWater") { std::snprintf(b, sizeof b, "%s", ants.foraging.fetchWater ? "true" : "false"); out = b; return true; }
    if (k == "foraging.broodHumid") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.broodHumid); out = b; return true; }
    if (k == "foraging.broodWater") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.broodWater); out = b; return true; }
    if (k == "foraging.thirst") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.thirst); out = b; return true; }
    if (k == "foraging.proteinShare") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.proteinShare); out = b; return true; }
    if (k == "foraging.kindLoyal") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.kindLoyal); out = b; return true; }
    if (k == "foraging.proteinStock") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.proteinStock); out = b; return true; }
    if (k == "foraging.proteinMemory") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.proteinMemory); out = b; return true; }
    if (k == "foraging.bigPrey") { std::snprintf(b, sizeof b, "%s", ants.foraging.bigPrey ? "true" : "false"); out = b; return true; }
    if (k == "foraging.callPrey") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.callPrey); out = b; return true; }
    if (k == "foraging.aphidWait") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.aphidWait); out = b; return true; }
    if (k == "foraging.openSpeed") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.openSpeed); out = b; return true; }
    if (k == "foraging.searchPull") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.searchPull); out = b; return true; }
    if (k == "foraging.callGroup") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.callGroup); out = b; return true; }
    if (k == "foraging.callRange") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.callRange); out = b; return true; }
    if (k == "foraging.layBigPrey") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layBigPrey); out = b; return true; }
    if (k == "foraging.callCrowd") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.callCrowd); out = b; return true; }
    if (k == "foraging.treatGroup") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.treatGroup); out = b; return true; }
    if (k == "foraging.treatShare") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.treatShare); out = b; return true; }
    if (k == "foraging.vainHunt") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.vainHunt); out = b; return true; }
    if (k == "foraging.proteinRefuse") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.proteinRefuse); out = b; return true; }
    if (k == "foraging.startRate") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.startRate); out = b; return true; }
    if (k == "foraging.goAgain") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.goAgain); out = b; return true; }
    if (k == "foraging.knownSated") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.knownSated); out = b; return true; }
    if (k == "foraging.knownRate") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.knownRate); out = b; return true; }
    if (k == "foraging.noviceTrips") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noviceTrips); out = b; return true; }
    if (k == "foraging.noviceRate") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noviceRate); out = b; return true; }
    if (k == "foraging.noviceQuota") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noviceQuota); out = b; return true; }
    if (k == "foraging.noviceStill") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noviceStill); out = b; return true; }
    if (k == "foraging.exciteTime") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.exciteTime); out = b; return true; }
    if (k == "foraging.exciteRange") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.exciteRange); out = b; return true; }
    if (k == "foraging.waitHunger") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.waitHunger); out = b; return true; }
    if (k == "foraging.nightStart") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.nightStart); out = b; return true; }
    if (k == "foraging.unrestScout") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.unrestScout); out = b; return true; }
    if (k == "foraging.unrestSearch") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.unrestSearch); out = b; return true; }
    if (k == "foraging.scoutTime") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.scoutTime); out = b; return true; }
    if (k == "foraging.smellFood") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.smellFood); out = b; return true; }
    if (k == "foraging.sensePrey") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.sensePrey); out = b; return true; }
    if (k == "foraging.detourAfter") { std::snprintf(b, sizeof b, "%d", ants.foraging.detourAfter); out = b; return true; }
    if (k == "foraging.detourSteps") { std::snprintf(b, sizeof b, "%d", ants.foraging.detourSteps); out = b; return true; }
    if (k == "foraging.smellWater") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.smellWater); out = b; return true; }
    if (k == "foraging.tubeSense") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.tubeSense); out = b; return true; }
    if (k == "foraging.tubeCurious") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.tubeCurious); out = b; return true; }
    if (k == "foraging.coldStop") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.coldStop); out = b; return true; }
    if (k == "foraging.hotStop") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.hotStop); out = b; return true; }
    if (k == "year.yearOn") { std::snprintf(b, sizeof b, "%s", ants.year.yearOn ? "true" : "false"); out = b; return true; }
    if (k == "year.startStage") { std::snprintf(b, sizeof b, "%d", ants.year.startStage); out = b; return true; }
    if (k == "year.startSkipDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.startSkipDays); out = b; return true; }
    if (k == "year.tubeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.tubeDays); out = b; return true; }
    if (k == "year.startLarvae") { std::snprintf(b, sizeof b, "%d", ants.year.startLarvae); out = b; return true; }
    if (k == "year.founders") { std::snprintf(b, sizeof b, "%d", ants.year.founders); out = b; return true; }
    if (k == "year.nestGrows") { std::snprintf(b, sizeof b, "%s", ants.year.nestGrows ? "true" : "false"); out = b; return true; }
    if (k == "year.colonyCanDie") { std::snprintf(b, sizeof b, "%s", ants.year.colonyCanDie ? "true" : "false"); out = b; return true; }
    if (k == "year.devZero") { std::snprintf(b, sizeof b, "%g", (double)ants.year.devZero); out = b; return true; }
    if (k == "year.devMax") { std::snprintf(b, sizeof b, "%g", (double)ants.year.devMax); out = b; return true; }
    if (k == "year.eggDegreeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.eggDegreeDays); out = b; return true; }
    if (k == "year.larvaDegreeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.larvaDegreeDays); out = b; return true; }
    if (k == "year.pupaDegreeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.pupaDegreeDays); out = b; return true; }
    if (k == "year.broodSurvival") { std::snprintf(b, sizeof b, "%g", (double)ants.year.broodSurvival); out = b; return true; }
    if (k == "year.larvaePerWorker") { std::snprintf(b, sizeof b, "%g", (double)ants.year.larvaePerWorker); out = b; return true; }
    if (k == "year.layBase") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layBase); out = b; return true; }
    if (k == "year.layPer100") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layPer100); out = b; return true; }
    if (k == "year.layMax") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layMax); out = b; return true; }
    if (k == "year.layRampYears") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layRampYears); out = b; return true; }
    if (k == "year.layMinTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layMinTemp); out = b; return true; }
    if (k == "year.foundingBrood") { std::snprintf(b, sizeof b, "%g", (double)ants.year.foundingBrood); out = b; return true; }
    if (k == "year.foundingLay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.foundingLay); out = b; return true; }
    if (k == "year.firstEggDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.firstEggDays); out = b; return true; }
    if (k == "year.queenReserve") { std::snprintf(b, sizeof b, "%g", (double)ants.year.queenReserve); out = b; return true; }
    if (k == "year.reserveSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.year.reserveSpread); out = b; return true; }
    if (k == "year.naniticCost") { std::snprintf(b, sizeof b, "%g", (double)ants.year.naniticCost); out = b; return true; }
    if (k == "year.starvedEaten") { std::snprintf(b, sizeof b, "%g", (double)ants.year.starvedEaten); out = b; return true; }
    if (k == "year.starvedMean") { std::snprintf(b, sizeof b, "%g", (double)ants.year.starvedMean); out = b; return true; }
    if (k == "year.starvedDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.starvedDays); out = b; return true; }
    if (k == "year.eggMeal") { std::snprintf(b, sizeof b, "%g", (double)ants.year.eggMeal); out = b; return true; }
    if (k == "year.aloneReserve") { std::snprintf(b, sizeof b, "%g", (double)ants.year.aloneReserve); out = b; return true; }
    if (k == "year.aloneRefill") { std::snprintf(b, sizeof b, "%g", (double)ants.year.aloneRefill); out = b; return true; }
    if (k == "year.aloneAfter") { std::snprintf(b, sizeof b, "%g", (double)ants.year.aloneAfter); out = b; return true; }
    if (k == "year.dietDeath") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dietDeath); out = b; return true; }
    if (k == "year.dietStrain") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dietStrain); out = b; return true; }
    if (k == "year.dietStrainMax") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dietStrainMax); out = b; return true; }
    if (k == "year.normalWorkers") { std::snprintf(b, sizeof b, "%g", (double)ants.year.normalWorkers); out = b; return true; }
    if (k == "year.rivalWin") { std::snprintf(b, sizeof b, "%g", (double)ants.year.rivalWin); out = b; return true; }
    if (k == "year.rivalDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.rivalDays); out = b; return true; }
    if (k == "year.orphanDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.orphanDays); out = b; return true; }
    if (k == "year.orphanLay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.orphanLay); out = b; return true; }
    if (k == "year.founderFertility") { std::snprintf(b, sizeof b, "%g", (double)ants.year.founderFertility); out = b; return true; }
    if (k == "year.founderDay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.founderDay); out = b; return true; }
    if (k == "year.waveDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.waveDays); out = b; return true; }
    if (k == "year.layDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layDays); out = b; return true; }
    if (k == "year.wavePeak") { std::snprintf(b, sizeof b, "%g", (double)ants.year.wavePeak); out = b; return true; }
    if (k == "year.pupateDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.pupateDays); out = b; return true; }
    if (k == "year.coolDormancy") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coolDormancy); out = b; return true; }
    if (k == "year.noColdStrength") { std::snprintf(b, sizeof b, "%g", (double)ants.year.noColdStrength); out = b; return true; }
    if (k == "year.coldTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coldTemp); out = b; return true; }
    if (k == "year.coldDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coldDays); out = b; return true; }
    if (k == "year.wakeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.wakeDays); out = b; return true; }
    if (k == "year.winter") { std::snprintf(b, sizeof b, "%s", ants.year.winter ? "true" : "false"); out = b; return true; }
    if (k == "year.skipWinter") { std::snprintf(b, sizeof b, "%s", ants.year.skipWinter ? "true" : "false"); out = b; return true; }
    if (k == "year.summerTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.summerTemp); out = b; return true; }
    if (k == "year.winterTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.winterTemp); out = b; return true; }
    if (k == "year.warmDay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.warmDay); out = b; return true; }
    if (k == "year.coolDay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coolDay); out = b; return true; }
    if (k == "year.dieIndoor") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dieIndoor); out = b; return true; }
    if (k == "year.dieForager") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dieForager); out = b; return true; }
    if (k == "year.oldAge") { std::snprintf(b, sizeof b, "%g", (double)ants.year.oldAge); out = b; return true; }
    if (k == "year.oldDouble") { std::snprintf(b, sizeof b, "%g", (double)ants.year.oldDouble); out = b; return true; }
    if (k == "year.coldStupor") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coldStupor); out = b; return true; }
    if (k == "year.coldStuporWinter") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coldStuporWinter); out = b; return true; }
    if (k == "year.heatStupor") { std::snprintf(b, sizeof b, "%g", (double)ants.year.heatStupor); out = b; return true; }
    if (k == "year.heatRecover") { std::snprintf(b, sizeof b, "%g", (double)ants.year.heatRecover); out = b; return true; }
    if (k == "year.queenLife") { std::snprintf(b, sizeof b, "%g", (double)ants.year.queenLife); out = b; return true; }
    if (k == "year.sexualWorkers") { std::snprintf(b, sizeof b, "%d", ants.year.sexualWorkers); out = b; return true; }
    if (k == "year.sexualFill") { std::snprintf(b, sizeof b, "%g", (double)ants.year.sexualFill); out = b; return true; }
    if (k == "year.sexualYears") { std::snprintf(b, sizeof b, "%g", (double)ants.year.sexualYears); out = b; return true; }
    if (k == "year.sexualShare") { std::snprintf(b, sizeof b, "%g", (double)ants.year.sexualShare); out = b; return true; }
    if (k == "year.maleDay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.maleDay); out = b; return true; }
    if (k == "year.gyneDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.gyneDays); out = b; return true; }
    if (k == "year.flightTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.flightTemp); out = b; return true; }
    if (k == "year.flightWind") { std::snprintf(b, sizeof b, "%g", (double)ants.year.flightWind); out = b; return true; }
    if (k == "hygiene.hygieneOn") { std::snprintf(b, sizeof b, "%s", ants.hygiene.hygieneOn ? "true" : "false"); out = b; return true; }
    if (k == "hygiene.toiletMax") { std::snprintf(b, sizeof b, "%d", ants.hygiene.toiletMax); out = b; return true; }
    if (k == "hygiene.toiletSpacing") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.toiletSpacing); out = b; return true; }
    if (k == "hygiene.toiletLeave") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.toiletLeave); out = b; return true; }
    if (k == "hygiene.gutMeal") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.gutMeal); out = b; return true; }
    if (k == "hygiene.toiletPause") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.toiletPause); out = b; return true; }
    if (k == "hygiene.corpseFresh") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseFresh); out = b; return true; }
    if (k == "hygiene.corpseOld") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseOld); out = b; return true; }
    if (k == "hygiene.corpsePickStep") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpsePickStep); out = b; return true; }
    if (k == "hygiene.corpseCarriers") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseCarriers); out = b; return true; }
    if (k == "hygiene.corpseOthers") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseOthers); out = b; return true; }
    if (k == "hygiene.corpseSeek") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseSeek); out = b; return true; }
    if (k == "hygiene.corpseLay") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseLay); out = b; return true; }
    if (k == "hygiene.corpseSick") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseSick); out = b; return true; }
    if (k == "hygiene.corpseDecayDays") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseDecayDays); out = b; return true; }
    if (k == "hygiene.scrapPerFeed") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.scrapPerFeed); out = b; return true; }
    if (k == "hygiene.wastePick") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.wastePick); out = b; return true; }
    if (k == "hygiene.wasteMinAge") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.wasteMinAge); out = b; return true; }
    if (k == "hygiene.wasteDecayDays") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.wasteDecayDays); out = b; return true; }
    if (k == "hygiene.moldDaysMin") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.moldDaysMin); out = b; return true; }
    if (k == "hygiene.moldDaysMax") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.moldDaysMax); out = b; return true; }
    if (k == "hygiene.moldMoisture") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.moldMoisture); out = b; return true; }
    if (k == "hygiene.sporeOutside") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sporeOutside); out = b; return true; }
    if (k == "hygiene.sporeSource") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sporeSource); out = b; return true; }
    if (k == "hygiene.sporeShare") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sporeShare); out = b; return true; }
    if (k == "hygiene.acidGuard") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.acidGuard); out = b; return true; }
    if (k == "hygiene.groomClean") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.groomClean); out = b; return true; }
    if (k == "hygiene.groomUnit") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.groomUnit); out = b; return true; }
    if (k == "hygiene.groomUrge") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.groomUrge); out = b; return true; }
    if (k == "hygiene.sporeDeath") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sporeDeath); out = b; return true; }
    if (k == "hygiene.keepOut") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.keepOut); out = b; return true; }
    if (k == "hygiene.avoidMixed") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.avoidMixed); out = b; return true; }
    if (k == "hygiene.broodClean") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.broodClean); out = b; return true; }
    if (k == "hygiene.broodKill") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.broodKill); out = b; return true; }
    if (k == "hygiene.dyingLeave") { std::snprintf(b, sizeof b, "%s", ants.hygiene.dyingLeave ? "true" : "false"); out = b; return true; }
    if (k == "hygiene.dyingStay") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.dyingStay); out = b; return true; }
    if (k == "hygiene.dyingDays") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.dyingDays); out = b; return true; }
    if (k == "hygiene.sickSmell") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickSmell); out = b; return true; }
    if (k == "hygiene.sickDays") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickDays); out = b; return true; }
    if (k == "hygiene.sickLoad") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickLoad); out = b; return true; }
    if (k == "hygiene.sickOut") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickOut); out = b; return true; }
    if (k == "hygiene.sickLinger") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickLinger); out = b; return true; }
    if (k == "hygiene.sickDeep") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickDeep); out = b; return true; }
    if (k == "alarm.alarmOn") { std::snprintf(b, sizeof b, "%s", ants.alarm.alarmOn ? "true" : "false"); out = b; return true; }
    if (k == "alarm.scentLife") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.scentLife); out = b; return true; }
    if (k == "alarm.scentSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.scentSpread); out = b; return true; }
    if (k == "alarm.scentHalf") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.scentHalf); out = b; return true; }
    if (k == "alarm.emit") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.emit); out = b; return true; }
    if (k == "alarm.exciteRise") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.exciteRise); out = b; return true; }
    if (k == "alarm.exciteFade") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.exciteFade); out = b; return true; }
    if (k == "alarm.adaptTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.adaptTime); out = b; return true; }
    if (k == "alarm.exciteAct") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.exciteAct); out = b; return true; }
    if (k == "alarm.alarmPaceMin") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.alarmPaceMin); out = b; return true; }
    if (k == "alarm.alarmPaceMax") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.alarmPaceMax); out = b; return true; }
    if (k == "alarm.alarmPaceOut") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.alarmPaceOut); out = b; return true; }
    if (k == "alarm.shakeTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeTime); out = b; return true; }
    if (k == "alarm.shakeRate") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeRate); out = b; return true; }
    if (k == "alarm.shakeSpore") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeSpore); out = b; return true; }
    if (k == "alarm.shakePass") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakePass); out = b; return true; }
    if (k == "alarm.shakeExcite") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeExcite); out = b; return true; }
    if (k == "alarm.shakeRest") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeRest); out = b; return true; }
    if (k == "alarm.recognize") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.recognize); out = b; return true; }
    if (k == "alarm.boldColony") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.boldColony); out = b; return true; }
    if (k == "alarm.scentBold") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.scentBold); out = b; return true; }
    if (k == "alarm.queenCalm") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.queenCalm); out = b; return true; }
    if (k == "alarm.aphidGuard") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.aphidGuard); out = b; return true; }
    if (k == "alarm.biteIntruder") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.biteIntruder); out = b; return true; }
    if (k == "alarm.biteBack") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.biteBack); out = b; return true; }
    if (k == "alarm.acidEmit") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.acidEmit); out = b; return true; }
    if (k == "alarm.guardTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.guardTime); out = b; return true; }
    if (k == "alarm.guardNear") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.guardNear); out = b; return true; }
    if (k == "alarm.guardFar") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.guardFar); out = b; return true; }
    if (k == "alarm.guardColony") { std::snprintf(b, sizeof b, "%d", ants.alarm.guardColony); out = b; return true; }
    if (k == "alarm.intrudersPerDay") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.intrudersPerDay); out = b; return true; }
    if (k == "alarm.disturbTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.disturbTime); out = b; return true; }
    if (k == "alarm.knockDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.knockDepth); out = b; return true; }
    if (k == "alarm.lightDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.lightDepth); out = b; return true; }
    if (k == "alarm.lightShock") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.lightShock); out = b; return true; }
    if (k == "alarm.leaveStress") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.leaveStress); out = b; return true; }
    if (k == "alarm.campTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.campTime); out = b; return true; }
    if (k == "alarm.evacTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.evacTime); out = b; return true; }
    if (k == "tasks.tasksOn") { std::snprintf(b, sizeof b, "%s", ants.tasks.tasksOn ? "true" : "false"); out = b; return true; }
    if (k == "tasks.steepness") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.steepness); out = b; return true; }
    if (k == "tasks.thresholdBase") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.thresholdBase); out = b; return true; }
    if (k == "tasks.spread") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.spread); out = b; return true; }
    if (k == "tasks.diligence") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.diligence); out = b; return true; }
    if (k == "tasks.lazyShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyShare); out = b; return true; }
    if (k == "tasks.lazyWork") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyWork); out = b; return true; }
    if (k == "tasks.lazyAwake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyAwake); out = b; return true; }
    if (k == "tasks.forageZeal") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.forageZeal); out = b; return true; }
    if (k == "tasks.lazyFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyFrom); out = b; return true; }
    if (k == "tasks.lazyFull") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyFull); out = b; return true; }
    if (k == "tasks.nightWake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.nightWake); out = b; return true; }
    if (k == "tasks.unrestDays") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.unrestDays); out = b; return true; }
    if (k == "tasks.unrestWake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.unrestWake); out = b; return true; }
    if (k == "tasks.unrestWalk") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.unrestWalk); out = b; return true; }
    if (k == "tasks.checkSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.checkSeconds); out = b; return true; }
    if (k == "tasks.startRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.startRate); out = b; return true; }
    if (k == "tasks.colonySpread") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.colonySpread); out = b; return true; }
    if (k == "tasks.digStartRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digStartRate); out = b; return true; }
    if (k == "tasks.digDemandGain") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digDemandGain); out = b; return true; }
    if (k == "tasks.digStopMin") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digStopMin); out = b; return true; }
    if (k == "tasks.digAge") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digAge); out = b; return true; }
    if (k == "tasks.digFreshShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digFreshShare); out = b; return true; }
    if (k == "tasks.digBookFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digBookFrom); out = b; return true; }
    if (k == "tasks.digBookStart") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digBookStart); out = b; return true; }
    if (k == "tasks.digShareMax") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digShareMax); out = b; return true; }
    if (k == "tasks.digCrew") { std::snprintf(b, sizeof b, "%d", ants.tasks.digCrew); out = b; return true; }
    if (k == "tasks.buildEager") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.buildEager); out = b; return true; }
    if (k == "tasks.digShareFast") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digShareFast); out = b; return true; }
    if (k == "tasks.crowdPerNeed") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.crowdPerNeed); out = b; return true; }
    if (k == "tasks.crowdNeedMax") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.crowdNeedMax); out = b; return true; }
    if (k == "tasks.digFreshLoads") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digFreshLoads); out = b; return true; }
    if (k == "tasks.trappedRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.trappedRate); out = b; return true; }
    if (k == "tasks.idleStop") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.idleStop); out = b; return true; }
    if (k == "tasks.stopRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.stopRate); out = b; return true; }
    if (k == "tasks.stimGrow") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.stimGrow); out = b; return true; }
    if (k == "tasks.stimWork") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.stimWork); out = b; return true; }
    if (k == "tasks.ageFull") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.ageFull); out = b; return true; }
    if (k == "tasks.sizeEffect") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.sizeEffect); out = b; return true; }
    if (k == "tasks.hungerStop") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.hungerStop); out = b; return true; }
    if (k == "tasks.thirstStop") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.thirstStop); out = b; return true; }
    if (k == "tasks.broodNeed") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.broodNeed); out = b; return true; }
    if (k == "tasks.broodCareTime") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.broodCareTime); out = b; return true; }
    if (k == "tasks.larvaBeg") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.larvaBeg); out = b; return true; }
    if (k == "tasks.larvaNeed") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.larvaNeed); out = b; return true; }
    if (k == "tasks.queenCareSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenCareSeconds); out = b; return true; }
    if (k == "tasks.relayRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.relayRate); out = b; return true; }
    if (k == "tasks.relayMinutes") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.relayMinutes); out = b; return true; }
    if (k == "tasks.relayEmpty") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.relayEmpty); out = b; return true; }
    if (k == "tasks.coldCluster") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.coldCluster); out = b; return true; }
    if (k == "tasks.fleeHeat") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.fleeHeat); out = b; return true; }
    if (k == "tasks.fleePull") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.fleePull); out = b; return true; }
    if (k == "tasks.forageShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.forageShare); out = b; return true; }
    if (k == "tasks.forageHunger") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.forageHunger); out = b; return true; }
    if (k == "tasks.scoutShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.scoutShare); out = b; return true; }
    if (k == "tasks.leaveInner") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.leaveInner); out = b; return true; }
    if (k == "tasks.groupHold") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.groupHold); out = b; return true; }
    if (k == "tasks.leaveForager") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.leaveForager); out = b; return true; }
    if (k == "tasks.napSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.napSeconds); out = b; return true; }
    if (k == "tasks.napGap") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.napGap); out = b; return true; }
    if (k == "tasks.sleepRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.sleepRate); out = b; return true; }
    if (k == "tasks.minAwake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.minAwake); out = b; return true; }
    if (k == "tasks.queenSleep") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenSleep); out = b; return true; }
    if (k == "tasks.queenAwake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenAwake); out = b; return true; }
    if (k == "tasks.sleepWall") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.sleepWall); out = b; return true; }
    if (k == "tasks.sleepAlone") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.sleepAlone); out = b; return true; }
    if (k == "tasks.huddleInner") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.huddleInner); out = b; return true; }
    if (k == "tasks.huddleForager") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.huddleForager); out = b; return true; }
    if (k == "tasks.foragerGroup") { std::snprintf(b, sizeof b, "%d", ants.tasks.foragerGroup); out = b; return true; }
    if (k == "tasks.foragerGap") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.foragerGap); out = b; return true; }
    if (k == "tasks.doorQueue") { std::snprintf(b, sizeof b, "%d", ants.tasks.doorQueue); out = b; return true; }
    if (k == "tasks.foragerDoor") { std::snprintf(b, sizeof b, "%d", ants.tasks.foragerDoor); out = b; return true; }
    if (k == "tasks.restDoor") { std::snprintf(b, sizeof b, "%d", ants.tasks.restDoor); out = b; return true; }
    if (k == "tasks.restRoom") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restRoom); out = b; return true; }
    if (k == "tasks.restStill") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restStill); out = b; return true; }
    if (k == "tasks.restStir") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restStir); out = b; return true; }
    if (k == "tasks.restSqueeze") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restSqueeze); out = b; return true; }
    if (k == "tasks.restAir") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restAir); out = b; return true; }
    if (k == "tasks.restAirTight") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restAirTight); out = b; return true; }
    if (k == "tasks.waitDig") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.waitDig); out = b; return true; }
    if (k == "tasks.broodSeats") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.broodSeats); out = b; return true; }
    if (k == "tasks.restRoomTunnel") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restRoomTunnel); out = b; return true; }
    if (k == "tasks.waitEnter") { std::snprintf(b, sizeof b, "%d", ants.tasks.waitEnter); out = b; return true; }
    if (k == "tasks.waitSpace") { std::snprintf(b, sizeof b, "%d", ants.tasks.waitSpace); out = b; return true; }
    if (k == "tasks.waitTrail") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.waitTrail); out = b; return true; }
    if (k == "tasks.restAtBrood") { std::snprintf(b, sizeof b, "%s", ants.tasks.restAtBrood ? "true" : "false"); out = b; return true; }
    if (k == "tasks.heapPull") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.heapPull); out = b; return true; }
    if (k == "tasks.heapSpace") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.heapSpace); out = b; return true; }
    if (k == "tasks.queenRoom") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenRoom); out = b; return true; }
    if (k == "tasks.queenCourt") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenCourt); out = b; return true; }
    if (k == "tasks.huddleStay") { std::snprintf(b, sizeof b, "%d", ants.tasks.huddleStay); out = b; return true; }
    if (k == "tasks.huddleStayForager") { std::snprintf(b, sizeof b, "%d", ants.tasks.huddleStayForager); out = b; return true; }
    if (k == "tasks.foragerMemory") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.foragerMemory); out = b; return true; }
    if (k == "tasks.foragerDays") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.foragerDays); out = b; return true; }
    if (k == "tasks.fetchShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.fetchShare); out = b; return true; }
    if (k == "tasks.homeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.homeDays); out = b; return true; }
    if (k == "tasks.homeRadius") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.homeRadius); out = b; return true; }
    if (k == "tasks.homeRest") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.homeRest); out = b; return true; }
    if (k == "tasks.homeTask") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.homeTask); out = b; return true; }
    if (k == "tasks.foragerDeliver") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.foragerDeliver); out = b; return true; }
    if (k == "connect.connectAtStart") { std::snprintf(b, sizeof b, "%s", ants.connect.connectAtStart ? "true" : "false"); out = b; return true; }
    if (k == "connect.connectSizeX") { std::snprintf(b, sizeof b, "%d", ants.connect.connectSizeX); out = b; return true; }
    if (k == "connect.connectGap") { std::snprintf(b, sizeof b, "%d", ants.connect.connectGap); out = b; return true; }
    if (k == "connect.connectTube") { std::snprintf(b, sizeof b, "%d", ants.connect.connectTube); out = b; return true; }
    if (k == "connect.connectZ") { std::snprintf(b, sizeof b, "%g", (double)ants.connect.connectZ); out = b; return true; }
    if (k == "connect.connectNest") { std::snprintf(b, sizeof b, "%s", ants.connect.connectNest ? "true" : "false"); out = b; return true; }
    if (k == "connect.connectSettle") { std::snprintf(b, sizeof b, "%g", (double)ants.connect.connectSettle); out = b; return true; }
    if (k == "connect.connectShare") { std::snprintf(b, sizeof b, "%g", (double)ants.connect.connectShare); out = b; return true; }
    if (k == "connect.connectEvery") { std::snprintf(b, sizeof b, "%g", (double)ants.connect.connectEvery); out = b; return true; }
    if (k == "connect.connectSugar") { std::snprintf(b, sizeof b, "%s", ants.connect.connectSugar ? "true" : "false"); out = b; return true; }
    if (k == "cellSize") { std::snprintf(b, sizeof b, "%g", (double)soil.cellSize); out = b; return true; }
    if (k == "sizeX") { std::snprintf(b, sizeof b, "%d", soil.sizeX); out = b; return true; }
    if (k == "sizeY") { std::snprintf(b, sizeof b, "%d", soil.sizeY); out = b; return true; }
    if (k == "sizeZ") { std::snprintf(b, sizeof b, "%d", soil.sizeZ); out = b; return true; }
    if (k == "soilHeight") { std::snprintf(b, sizeof b, "%d", soil.soilHeight); out = b; return true; }
    if (k == "roundGlass") { std::snprintf(b, sizeof b, "%s", soil.roundGlass ? "true" : "false"); out = b; return true; }
    if (k == "startMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.startMoisture); out = b; return true; }
    if (k == "hillHeight") { std::snprintf(b, sizeof b, "%g", (double)soil.hillHeight); out = b; return true; }
    if (k == "collapseRate") { std::snprintf(b, sizeof b, "%g", (double)soil.collapseRate); out = b; return true; }
    if (k == "supportNeeded") { std::snprintf(b, sizeof b, "%g", (double)soil.supportNeeded); out = b; return true; }
    if (k == "looseStickMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.looseStickMoisture); out = b; return true; }
    if (k == "crumbleMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.crumbleMoisture); out = b; return true; }
    if (k == "slideMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.slideMoisture); out = b; return true; }
    if (k == "mudMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.mudMoisture); out = b; return true; }
    if (k == "slideRate") { std::snprintf(b, sizeof b, "%g", (double)soil.slideRate); out = b; return true; }
    if (k == "archStrength") { std::snprintf(b, sizeof b, "%g", (double)soil.archStrength); out = b; return true; }
    if (k == "archExponent") { std::snprintf(b, sizeof b, "%g", (double)soil.archExponent); out = b; return true; }
    if (k == "diffusion") { std::snprintf(b, sizeof b, "%g", (double)soil.diffusion); out = b; return true; }
    if (k == "gravityFlow") { std::snprintf(b, sizeof b, "%g", (double)soil.gravityFlow); out = b; return true; }
    if (k == "fieldCapacity") { std::snprintf(b, sizeof b, "%g", (double)soil.fieldCapacity); out = b; return true; }
    if (k == "evaporation") { std::snprintf(b, sizeof b, "%g", (double)soil.evaporation); out = b; return true; }
    if (k == "looseDrying") { std::snprintf(b, sizeof b, "%g", (double)soil.looseDrying); out = b; return true; }
    if (k == "looseContact") { std::snprintf(b, sizeof b, "%g", (double)soil.looseContact); out = b; return true; }
    if (k == "saturatedMoisture") { std::snprintf(b, sizeof b, "%g", (double)soil.saturatedMoisture); out = b; return true; }
    if (k == "noDigDistance") { std::snprintf(b, sizeof b, "%d", soil.noDigDistance); out = b; return true; }
    if (k == "saturationWater") { std::snprintf(b, sizeof b, "%g", (double)soil.saturationWater); out = b; return true; }
    if (k == "antCount") { std::snprintf(b, sizeof b, "%d", ants.antCount); out = b; return true; }
    if (k == "traitSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.traitSpread); out = b; return true; }
    if (k == "colonyGrows") { std::snprintf(b, sizeof b, "%s", ants.colonyGrows ? "true" : "false"); out = b; return true; }
    if (k == "startWorkers") { std::snprintf(b, sizeof b, "%d", ants.startWorkers); out = b; return true; }
    if (k == "nestStart") { std::snprintf(b, sizeof b, "%d", (int)ants.nestStart); out = b; return true; }
    if (k == "roundNestAtGlass") { std::snprintf(b, sizeof b, "%g", (double)ants.roundNestAtGlass); out = b; return true; }
    if (k == "foundAtGlass") { std::snprintf(b, sizeof b, "%g", (double)ants.foundAtGlass); out = b; return true; }
    if (k == "hatchSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.hatchSeconds); out = b; return true; }
    if (k == "broodRatio") { std::snprintf(b, sizeof b, "%g", (double)ants.broodRatio); out = b; return true; }
    if (k == "broodMin") { std::snprintf(b, sizeof b, "%d", ants.broodMin); out = b; return true; }
    if (k == "startBrood") { std::snprintf(b, sizeof b, "%d", ants.startBrood); out = b; return true; }
    if (k == "antSpeed") { std::snprintf(b, sizeof b, "%g", (double)ants.antSpeed); out = b; return true; }
    if (k == "eggSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.eggSeconds); out = b; return true; }
    if (k == "larvaSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.larvaSeconds); out = b; return true; }
    if (k == "pupaSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.pupaSeconds); out = b; return true; }
    if (k == "broodVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.broodVolume); out = b; return true; }
    if (k == "queenVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.queenVolume); out = b; return true; }
    if (k == "nurseVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.nurseVolume); out = b; return true; }
    if (k == "nurseAge") { std::snprintf(b, sizeof b, "%g", (double)ants.nurseAge); out = b; return true; }
    if (k == "workRate") { std::snprintf(b, sizeof b, "%g", (double)ants.workRate); out = b; return true; }
    if (k == "stopRate") { std::snprintf(b, sizeof b, "%g", (double)ants.stopRate); out = b; return true; }
    if (k == "thresholdMin") { std::snprintf(b, sizeof b, "%g", (double)ants.thresholdMin); out = b; return true; }
    if (k == "thresholdMax") { std::snprintf(b, sizeof b, "%g", (double)ants.thresholdMax); out = b; return true; }
    if (k == "nurseThreshold") { std::snprintf(b, sizeof b, "%g", (double)ants.nurseThreshold); out = b; return true; }
    if (k == "callowAge") { std::snprintf(b, sizeof b, "%g", (double)ants.callowAge); out = b; return true; }
    if (k == "foragerAge") { std::snprintf(b, sizeof b, "%g", (double)ants.foragerAge); out = b; return true; }
    if (k == "forageRate") { std::snprintf(b, sizeof b, "%g", (double)ants.forageRate); out = b; return true; }
    if (k == "sleepBout") { std::snprintf(b, sizeof b, "%g", (double)ants.sleepBout); out = b; return true; }
    if (k == "awakeShare") { std::snprintf(b, sizeof b, "%g", (double)ants.awakeShare); out = b; return true; }
    if (k == "nurseAwake") { std::snprintf(b, sizeof b, "%g", (double)ants.nurseAwake); out = b; return true; }
    if (k == "forageTime") { std::snprintf(b, sizeof b, "%g", (double)ants.forageTime); out = b; return true; }
    if (k == "workerLifespan") { std::snprintf(b, sizeof b, "%g", (double)ants.workerLifespan); out = b; return true; }
    if (k == "lifeSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.lifeSpread); out = b; return true; }
    if (k == "hungerForage") { std::snprintf(b, sizeof b, "%g", (double)ants.hungerForage); out = b; return true; }
    if (k == "recruitRate") { std::snprintf(b, sizeof b, "%g", (double)ants.recruitRate); out = b; return true; }
    if (k == "recruitTime") { std::snprintf(b, sizeof b, "%g", (double)ants.recruitTime); out = b; return true; }
    if (k == "fidelityRate") { std::snprintf(b, sizeof b, "%g", (double)ants.fidelityRate); out = b; return true; }
    if (k == "memoryFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.memoryFollow); out = b; return true; }
    if (k == "foodSmell") { std::snprintf(b, sizeof b, "%g", (double)ants.foodSmell); out = b; return true; }
    if (k == "foodTrailDeposit") { std::snprintf(b, sizeof b, "%g", (double)ants.foodTrailDeposit); out = b; return true; }
    if (k == "foodTrailFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foodTrailFollow); out = b; return true; }
    if (k == "foodTrailHalfLife") { std::snprintf(b, sizeof b, "%g", (double)ants.foodTrailHalfLife); out = b; return true; }
    if (k == "naniticWorkers") { std::snprintf(b, sizeof b, "%d", ants.naniticWorkers); out = b; return true; }
    if (k == "naniticSize") { std::snprintf(b, sizeof b, "%g", (double)ants.naniticSize); out = b; return true; }
    if (k == "sizeSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.sizeSpread); out = b; return true; }
    if (k == "baseCapacity") { std::snprintf(b, sizeof b, "%d", ants.baseCapacity); out = b; return true; }
    if (k == "broodMoveRate") { std::snprintf(b, sizeof b, "%g", (double)ants.broodMoveRate); out = b; return true; }
    if (k == "queenMoveWorkers") { std::snprintf(b, sizeof b, "%d", ants.queenMoveWorkers); out = b; return true; }
    if (k == "queenMoveDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.queenMoveDepth); out = b; return true; }
    if (k == "pupaChamberSwitch") { std::snprintf(b, sizeof b, "%g", (double)ants.pupaChamberSwitch); out = b; return true; }
    if (k == "dayLength") { std::snprintf(b, sizeof b, "%g", (double)ants.dayLength); out = b; return true; }
    if (k == "tempMean") { std::snprintf(b, sizeof b, "%g", (double)ants.tempMean); out = b; return true; }
    if (k == "tempSwing") { std::snprintf(b, sizeof b, "%g", (double)ants.tempSwing); out = b; return true; }
    if (k == "tempDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.tempDepth); out = b; return true; }
    if (k == "pupaTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.pupaTemp); out = b; return true; }
    if (k == "tempSwitch") { std::snprintf(b, sizeof b, "%g", (double)ants.tempSwitch); out = b; return true; }
    if (k == "larvaGrown") { std::snprintf(b, sizeof b, "%g", (double)ants.larvaGrown); out = b; return true; }
    if (k == "larvaSwitch") { std::snprintf(b, sizeof b, "%g", (double)ants.larvaSwitch); out = b; return true; }
    if (k == "digDuration") { std::snprintf(b, sizeof b, "%g", (double)ants.digDuration); out = b; return true; }
    if (k == "digSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.digSeconds); out = b; return true; }
    if (k == "khDrop0") { std::snprintf(b, sizeof b, "%g", (double)ants.khDrop0); out = b; return true; }
    if (k == "khDropN") { std::snprintf(b, sizeof b, "%g", (double)ants.khDropN); out = b; return true; }
    if (k == "khMaxLoads") { std::snprintf(b, sizeof b, "%d", ants.khMaxLoads); out = b; return true; }
    if (k == "pressShoulder") { std::snprintf(b, sizeof b, "%d", ants.pressShoulder); out = b; return true; }
    if (k == "pressBuild") { std::snprintf(b, sizeof b, "%g", (double)ants.pressBuild); out = b; return true; }
    if (k == "roofHeight") { std::snprintf(b, sizeof b, "%d", ants.roofHeight); out = b; return true; }
    if (k == "khPick") { std::snprintf(b, sizeof b, "%g", (double)ants.khPick); out = b; return true; }
    if (k == "maxDiggers") { std::snprintf(b, sizeof b, "%d", ants.maxDiggers); out = b; return true; }
    if (k == "jamTurn") { std::snprintf(b, sizeof b, "%g", (double)ants.jamTurn); out = b; return true; }
    if (k == "wetStop") { std::snprintf(b, sizeof b, "%g", (double)ants.wetStop); out = b; return true; }
    if (k == "wetStopDist") { std::snprintf(b, sizeof b, "%g", (double)ants.wetStopDist); out = b; return true; }
    if (k == "backfillChance") { std::snprintf(b, sizeof b, "%g", (double)ants.backfillChance); out = b; return true; }
    if (k == "backfillDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.backfillDepth); out = b; return true; }
    if (k == "digDryCost") { std::snprintf(b, sizeof b, "%g", (double)ants.digDryCost); out = b; return true; }
    if (k == "digWetCost") { std::snprintf(b, sizeof b, "%g", (double)ants.digWetCost); out = b; return true; }
    if (k == "quarterLoads") { std::snprintf(b, sizeof b, "%s", ants.quarterLoads ? "true" : "false"); out = b; return true; }
    if (k == "bigLoadCapacity") { std::snprintf(b, sizeof b, "%d", ants.bigLoadCapacity); out = b; return true; }
    if (k == "digChance") { std::snprintf(b, sizeof b, "%g", (double)ants.digChance); out = b; return true; }
    if (k == "digPheromoneBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.digPheromoneBoost); out = b; return true; }
    if (k == "branchChance") { std::snprintf(b, sizeof b, "%g", (double)ants.branchChance); out = b; return true; }
    if (k == "tipSharpness") { std::snprintf(b, sizeof b, "%g", (double)ants.tipSharpness); out = b; return true; }
    if (k == "tunnelWidth") { std::snprintf(b, sizeof b, "%g", (double)ants.tunnelWidth); out = b; return true; }
    if (k == "tunnelSizeWidth") { std::snprintf(b, sizeof b, "%g", (double)ants.tunnelSizeWidth); out = b; return true; }
    if (k == "tunnelWidthSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.tunnelWidthSpread); out = b; return true; }
    if (k == "slope") { std::snprintf(b, sizeof b, "%g", (double)ants.slope); out = b; return true; }
    if (k == "slopeWidth") { std::snprintf(b, sizeof b, "%g", (double)ants.slopeWidth); out = b; return true; }
    if (k == "mergeAvoid") { std::snprintf(b, sizeof b, "%g", (double)ants.mergeAvoid); out = b; return true; }
    if (k == "glassStick") { std::snprintf(b, sizeof b, "%g", (double)ants.glassStick); out = b; return true; }
    if (k == "bottomMargin") { std::snprintf(b, sizeof b, "%g", (double)ants.bottomMargin); out = b; return true; }
    if (k == "deepBranch") { std::snprintf(b, sizeof b, "%g", (double)ants.deepBranch); out = b; return true; }
    if (k == "targetDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.targetDepth); out = b; return true; }
    if (k == "depthPerSize") { std::snprintf(b, sizeof b, "%g", (double)ants.depthPerSize); out = b; return true; }
    if (k == "depthPower") { std::snprintf(b, sizeof b, "%g", (double)ants.depthPower); out = b; return true; }
    if (k == "depthLead") { std::snprintf(b, sizeof b, "%g", (double)ants.depthLead); out = b; return true; }
    if (k == "depthPerVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.depthPerVolume); out = b; return true; }
    if (k == "depthLate") { std::snprintf(b, sizeof b, "%g", (double)ants.depthLate); out = b; return true; }
    if (k == "depthLateFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.depthLateFrom); out = b; return true; }
    if (k == "lateFocus") { std::snprintf(b, sizeof b, "%g", (double)ants.lateFocus); out = b; return true; }
    if (k == "lateFirst") { std::snprintf(b, sizeof b, "%g", (double)ants.lateFirst); out = b; return true; }
    if (k == "lateSlope") { std::snprintf(b, sizeof b, "%g", (double)ants.lateSlope); out = b; return true; }
    if (k == "deepFirst") { std::snprintf(b, sizeof b, "%g", (double)ants.deepFirst); out = b; return true; }
    if (k == "deepFirstCrowd") { std::snprintf(b, sizeof b, "%g", (double)ants.deepFirstCrowd); out = b; return true; }
    if (k == "deepFirstUntil") { std::snprintf(b, sizeof b, "%g", (double)ants.deepFirstUntil); out = b; return true; }
    if (k == "deepFocus") { std::snprintf(b, sizeof b, "%g", (double)ants.deepFocus); out = b; return true; }
    if (k == "sideFocus") { std::snprintf(b, sizeof b, "%g", (double)ants.sideFocus); out = b; return true; }
    if (k == "galleryGo") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryGo); out = b; return true; }
    if (k == "galleryStart") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryStart); out = b; return true; }
    if (k == "galleryFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryFrom); out = b; return true; }
    if (k == "galleryFromCrowd") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryFromCrowd); out = b; return true; }
    if (k == "galleryDeep") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryDeep); out = b; return true; }
    if (k == "galleryCrew") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryCrew); out = b; return true; }
    if (k == "galleryWander") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryWander); out = b; return true; }
    if (k == "galleryGap") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryGap); out = b; return true; }
    if (k == "galleryOut") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryOut); out = b; return true; }
    if (k == "nestVaries") { std::snprintf(b, sizeof b, "%g", (double)ants.nestVaries); out = b; return true; }
    if (k == "galleryDemand") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryDemand); out = b; return true; }
    if (k == "galleryReach") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryReach); out = b; return true; }
    if (k == "shaftReach") { std::snprintf(b, sizeof b, "%g", (double)ants.shaftReach); out = b; return true; }
    if (k == "galleryHigh") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryHigh); out = b; return true; }
    if (k == "chamberCrew") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberCrew); out = b; return true; }
    if (k == "chamberAside") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberAside); out = b; return true; }
    if (k == "galleryCalm") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryCalm); out = b; return true; }
    if (k == "galleryRoom") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryRoom); out = b; return true; }
    if (k == "shaftApart") { std::snprintf(b, sizeof b, "%g", (double)ants.shaftApart); out = b; return true; }
    if (k == "galleryFork") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryFork); out = b; return true; }
    if (k == "galleryDown") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryDown); out = b; return true; }
    if (k == "galleryNest") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryNest); out = b; return true; }
    if (k == "galleryLoop") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryLoop); out = b; return true; }
    if (k == "galleryUp") { std::snprintf(b, sizeof b, "%g", (double)ants.galleryUp); out = b; return true; }
    if (k == "entranceDemand") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceDemand); out = b; return true; }
    if (k == "entranceApart") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceApart); out = b; return true; }
    if (k == "deepCrowd") { std::snprintf(b, sizeof b, "%g", (double)ants.deepCrowd); out = b; return true; }
    if (k == "deepSlope") { std::snprintf(b, sizeof b, "%g", (double)ants.deepSlope); out = b; return true; }
    if (k == "nestSizeVaries") { std::snprintf(b, sizeof b, "%g", (double)ants.nestSizeVaries); out = b; return true; }
    if (k == "nestDoorsVary") { std::snprintf(b, sizeof b, "%g", (double)ants.nestDoorsVary); out = b; return true; }
    if (k == "chamberRadiusMin") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberRadiusMin); out = b; return true; }
    if (k == "chamberRadiusMax") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberRadiusMax); out = b; return true; }
    if (k == "chamberMain") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberMain); out = b; return true; }
    if (k == "chamberHeight") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberHeight); out = b; return true; }
    if (k == "shaftBook") { std::snprintf(b, sizeof b, "%g", (double)ants.shaftBook); out = b; return true; }
    if (k == "shaftHold") { std::snprintf(b, sizeof b, "%g", (double)ants.shaftHold); out = b; return true; }
    if (k == "branchHold") { std::snprintf(b, sizeof b, "%g", (double)ants.branchHold); out = b; return true; }
    if (k == "roomCrew") { std::snprintf(b, sizeof b, "%g", (double)ants.roomCrew); out = b; return true; }
    if (k == "chamberStart") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberStart); out = b; return true; }
    if (k == "chamberSide") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberSide); out = b; return true; }
    if (k == "chamberSpacing") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberSpacing); out = b; return true; }
    if (k == "chamberLow") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberLow); out = b; return true; }
    if (k == "chamberMinDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberMinDepth); out = b; return true; }
    if (k == "chamberChance") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberChance); out = b; return true; }
    if (k == "corpseRipe") { std::snprintf(b, sizeof b, "%g", (double)ants.corpseRipe); out = b; return true; }
    if (k == "corpsePick") { std::snprintf(b, sizeof b, "%g", (double)ants.corpsePick); out = b; return true; }
    if (k == "middenMinDist") { std::snprintf(b, sizeof b, "%g", (double)ants.middenMinDist); out = b; return true; }
    if (k == "middenDrop") { std::snprintf(b, sizeof b, "%g", (double)ants.middenDrop); out = b; return true; }
    if (k == "middenBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.middenBoost); out = b; return true; }
    if (k == "corpseDecay") { std::snprintf(b, sizeof b, "%g", (double)ants.corpseDecay); out = b; return true; }
    if (k == "tipChamberChance") { std::snprintf(b, sizeof b, "%g", (double)ants.tipChamberChance); out = b; return true; }
    if (k == "nicheChance") { std::snprintf(b, sizeof b, "%g", (double)ants.nicheChance); out = b; return true; }
    if (k == "chamberGap") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberGap); out = b; return true; }
    if (k == "chamberReach") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberReach); out = b; return true; }
    if (k == "nicheMinDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.nicheMinDepth); out = b; return true; }
    if (k == "nicheFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.nicheFrom); out = b; return true; }
    if (k == "chamberDig") { std::snprintf(b, sizeof b, "%g", (double)ants.chamberDig); out = b; return true; }
    if (k == "chamberBook") { std::snprintf(b, sizeof b, "%d", ants.chamberBook); out = b; return true; }
    if (k == "tunnelBook") { std::snprintf(b, sizeof b, "%g", (double)ants.tunnelBook); out = b; return true; }
    if (k == "restVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.restVolume); out = b; return true; }
    if (k == "exitDig") { std::snprintf(b, sizeof b, "%g", (double)ants.exitDig); out = b; return true; }
    if (k == "exitDemand") { std::snprintf(b, sizeof b, "%g", (double)ants.exitDemand); out = b; return true; }
    if (k == "entranceDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceDepth); out = b; return true; }
    if (k == "entranceChance") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceChance); out = b; return true; }
    if (k == "exitLength") { std::snprintf(b, sizeof b, "%d", ants.exitLength); out = b; return true; }
    if (k == "glassOpenness") { std::snprintf(b, sizeof b, "%g", (double)ants.glassOpenness); out = b; return true; }
    if (k == "forwardDig") { std::snprintf(b, sizeof b, "%g", (double)ants.forwardDig); out = b; return true; }
    if (k == "wallBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.wallBoost); out = b; return true; }
    if (k == "dropChance") { std::snprintf(b, sizeof b, "%g", (double)ants.dropChance); out = b; return true; }
    if (k == "moundBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.moundBoost); out = b; return true; }
    if (k == "dumpSide") { std::snprintf(b, sizeof b, "%g", (double)ants.dumpSide); out = b; return true; }
    if (k == "entranceAvoid") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceAvoid); out = b; return true; }
    if (k == "entranceClear") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceClear); out = b; return true; }
    if (k == "entranceWide") { std::snprintf(b, sizeof b, "%g", (double)ants.entranceWide); out = b; return true; }
    if (k == "clearDig") { std::snprintf(b, sizeof b, "%g", (double)ants.clearDig); out = b; return true; }
    if (k == "plugSmell") { std::snprintf(b, sizeof b, "%g", (double)ants.plugSmell); out = b; return true; }
    if (k == "maxCarryTime") { std::snprintf(b, sizeof b, "%g", (double)ants.maxCarryTime); out = b; return true; }
    if (k == "trappedDrop") { std::snprintf(b, sizeof b, "%g", (double)ants.trappedDrop); out = b; return true; }
    if (k == "minSurfaceSteps") { std::snprintf(b, sizeof b, "%d", ants.minSurfaceSteps); out = b; return true; }
    if (k == "persistence") { std::snprintf(b, sizeof b, "%g", (double)ants.persistence); out = b; return true; }
    if (k == "surfacePersistence") { std::snprintf(b, sizeof b, "%g", (double)ants.surfacePersistence); out = b; return true; }
    if (k == "upBias") { std::snprintf(b, sizeof b, "%g", (double)ants.upBias); out = b; return true; }
    if (k == "homeBias") { std::snprintf(b, sizeof b, "%g", (double)ants.homeBias); out = b; return true; }
    if (k == "homeStraight") { std::snprintf(b, sizeof b, "%g", (double)ants.homeStraight); out = b; return true; }
    if (k == "dumpStraight") { std::snprintf(b, sizeof b, "%g", (double)ants.dumpStraight); out = b; return true; }
    if (k == "downBias") { std::snprintf(b, sizeof b, "%g", (double)ants.downBias); out = b; return true; }
    if (k == "navigate") { std::snprintf(b, sizeof b, "%g", (double)ants.navigate); out = b; return true; }
    if (k == "restPause") { std::snprintf(b, sizeof b, "%g", (double)ants.restPause); out = b; return true; }
    if (k == "trailFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.trailFollow); out = b; return true; }
    if (k == "digFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.digFollow); out = b; return true; }
    if (k == "minClearance") { std::snprintf(b, sizeof b, "%d", ants.minClearance); out = b; return true; }
    if (k == "glassWalk") { std::snprintf(b, sizeof b, "%g", (double)ants.glassWalk); out = b; return true; }
    if (k == "nestVolumePerAnt") { std::snprintf(b, sizeof b, "%g", (double)ants.nestVolumePerAnt); out = b; return true; }
    if (k == "nestVolumeFade") { std::snprintf(b, sizeof b, "%g", (double)ants.nestVolumeFade); out = b; return true; }
    if (k == "nestWeek") { std::snprintf(b, sizeof b, "%g", (double)ants.nestWeek); out = b; return true; }
    if (k == "nestAgeGrow") { std::snprintf(b, sizeof b, "%g", (double)ants.nestAgeGrow); out = b; return true; }
    if (k == "nestVolumeMin") { std::snprintf(b, sizeof b, "%g", (double)ants.nestVolumeMin); out = b; return true; }
    if (k == "crowdAvoid") { std::snprintf(b, sizeof b, "%g", (double)ants.crowdAvoid); out = b; return true; }
    if (k == "crowding") { std::snprintf(b, sizeof b, "%g", (double)ants.crowding); out = b; return true; }
    if (k == "trailDeposit") { std::snprintf(b, sizeof b, "%g", (double)ants.trailDeposit); out = b; return true; }
    if (k == "digDeposit") { std::snprintf(b, sizeof b, "%g", (double)ants.digDeposit); out = b; return true; }
    if (k == "trailHalfLife") { std::snprintf(b, sizeof b, "%g", (double)ants.trailHalfLife); out = b; return true; }
    if (k == "digHalfLife") { std::snprintf(b, sizeof b, "%g", (double)ants.digHalfLife); out = b; return true; }
    if (k == "buildDeposit") { std::snprintf(b, sizeof b, "%g", (double)ants.buildDeposit); out = b; return true; }
    if (k == "buildLifetime") { std::snprintf(b, sizeof b, "%g", (double)ants.buildLifetime); out = b; return true; }
    if (k == "buildHeat") { std::snprintf(b, sizeof b, "%g", (double)ants.buildHeat); out = b; return true; }
    if (k == "buildBoost") { std::snprintf(b, sizeof b, "%g", (double)ants.buildBoost); out = b; return true; }
    if (k == "buildFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.buildFollow); out = b; return true; }
    if (k == "enabled") { std::snprintf(b, sizeof b, "%s", motion.enabled ? "true" : "false"); out = b; return true; }
    if (k == "walkBout") { std::snprintf(b, sizeof b, "%g", (double)motion.walkBout); out = b; return true; }
    if (k == "stopTime") { std::snprintf(b, sizeof b, "%g", (double)motion.stopTime); out = b; return true; }
    if (k == "groomShare") { std::snprintf(b, sizeof b, "%g", (double)motion.groomShare); out = b; return true; }
    if (k == "groomTime") { std::snprintf(b, sizeof b, "%g", (double)motion.groomTime); out = b; return true; }
    if (k == "meetRate") { std::snprintf(b, sizeof b, "%g", (double)motion.meetRate); out = b; return true; }
    if (k == "meetTime") { std::snprintf(b, sizeof b, "%g", (double)motion.meetTime); out = b; return true; }
    if (k == "carryFocus") { std::snprintf(b, sizeof b, "%g", (double)motion.carryFocus); out = b; return true; }
    if (k == "restSlow") { std::snprintf(b, sizeof b, "%g", (double)motion.restSlow); out = b; return true; }
    if (k == "speedJitter") { std::snprintf(b, sizeof b, "%g", (double)motion.speedJitter); out = b; return true; }
    if (k == "rampTime") { std::snprintf(b, sizeof b, "%g", (double)motion.rampTime); out = b; return true; }
    if (k == "surfaceSpeed") { std::snprintf(b, sizeof b, "%g", (double)motion.surfaceSpeed); out = b; return true; }
    if (k == "nestSpeed") { std::snprintf(b, sizeof b, "%g", (double)motion.nestSpeed); out = b; return true; }
    if (k == "maxBoost") { std::snprintf(b, sizeof b, "%g", (double)motion.maxBoost); out = b; return true; }
    if (k == "keepThroughput") { std::snprintf(b, sizeof b, "%s", motion.keepThroughput ? "true" : "false"); out = b; return true; }
    if (k == "tempSpeed") { std::snprintf(b, sizeof b, "%s", motion.tempSpeed ? "true" : "false"); out = b; return true; }
    if (k == "tempQ10") { std::snprintf(b, sizeof b, "%g", (double)motion.tempQ10); out = b; return true; }
    if (k == "tempRef") { std::snprintf(b, sizeof b, "%g", (double)motion.tempRef); out = b; return true; }
    if (k == "tempMin") { std::snprintf(b, sizeof b, "%g", (double)motion.tempMin); out = b; return true; }
    if (k == "tempMax") { std::snprintf(b, sizeof b, "%g", (double)motion.tempMax); out = b; return true; }
    if (k == "wallSpeed") { std::snprintf(b, sizeof b, "%g", (double)motion.wallSpeed); out = b; return true; }
    if (k == "slopeSpeed") { std::snprintf(b, sizeof b, "%g", (double)motion.slopeSpeed); out = b; return true; }
    if (k == "tapTime") { std::snprintf(b, sizeof b, "%g", (double)motion.tapTime); out = b; return true; }
    if (k == "traffic") { std::snprintf(b, sizeof b, "%s", motion.traffic ? "true" : "false"); out = b; return true; }
    if (k == "laneAir") { std::snprintf(b, sizeof b, "%g", (double)motion.laneAir); out = b; return true; }
    if (k == "trafficAvoid") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficAvoid); out = b; return true; }
    if (k == "trafficWall") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficWall); out = b; return true; }
    if (k == "trafficWait") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficWait); out = b; return true; }
    if (k == "trafficPush") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficPush); out = b; return true; }
    if (k == "trafficPushWidth") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficPushWidth); out = b; return true; }
    if (k == "trafficPushTime") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficPushTime); out = b; return true; }
    if (k == "trafficPushNest") { std::snprintf(b, sizeof b, "%g", (double)motion.trafficPushNest); out = b; return true; }
    if (k == "meander") { std::snprintf(b, sizeof b, "%g", (double)motion.meander); out = b; return true; }
    if (k == "meanderWave") { std::snprintf(b, sizeof b, "%g", (double)motion.meanderWave); out = b; return true; }
    if (k == "wander") { std::snprintf(b, sizeof b, "%g", (double)motion.wander); out = b; return true; }
    if (k == "follow") { std::snprintf(b, sizeof b, "%g", (double)motion.follow); out = b; return true; }
    if (k == "strideBodyLengths") { std::snprintf(b, sizeof b, "%g", (double)motion.strideBodyLengths); out = b; return true; }
    if (k == "maxStepHz") { std::snprintf(b, sizeof b, "%g", (double)motion.maxStepHz); out = b; return true; }
    if (k == "antennaHz") { std::snprintf(b, sizeof b, "%g", (double)motion.antennaHz); out = b; return true; }
    if (k == "antennaSearchHz") { std::snprintf(b, sizeof b, "%g", (double)motion.antennaSearchHz); out = b; return true; }
    if (k == "bodyPush") { std::snprintf(b, sizeof b, "%g", (double)motion.bodyPush); out = b; return true; }
    if (k == "detailDistance") { std::snprintf(b, sizeof b, "%g", (double)motion.detailDistance); out = b; return true; }
    if (k == "maxDetailed") { std::snprintf(b, sizeof b, "%d", motion.maxDetailed); out = b; return true; }
    if (k == "collideIterations") { std::snprintf(b, sizeof b, "%d", motion.collideIterations); out = b; return true; }
    if (k == "collideSoft") { std::snprintf(b, sizeof b, "%g", (double)motion.collideSoft); out = b; return true; }
    if (k == "cropCapacity") { std::snprintf(b, sizeof b, "%g", (double)motion.food.cropCapacity); out = b; return true; }
    if (k == "drinkRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.drinkRate); out = b; return true; }
    if (k == "shareRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.shareRate); out = b; return true; }
    if (k == "minShareTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.minShareTime); out = b; return true; }
    if (k == "hungerTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.hungerTime); out = b; return true; }
    if (k == "queenHungerTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenHungerTime); out = b; return true; }
    if (k == "digestRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.digestRate); out = b; return true; }
    if (k == "ownNeed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.ownNeed); out = b; return true; }
    if (k == "begThreshold") { std::snprintf(b, sizeof b, "%g", (double)motion.food.begThreshold); out = b; return true; }
    if (k == "solicitRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.solicitRate); out = b; return true; }
    if (k == "giveFed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveFed); out = b; return true; }
    if (k == "giveSpread") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveSpread); out = b; return true; }
    if (k == "begFed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.begFed); out = b; return true; }
    if (k == "giveEase") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveEase); out = b; return true; }
    if (k == "giveKeep") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveKeep); out = b; return true; }
    if (k == "giveStarved") { std::snprintf(b, sizeof b, "%g", (double)motion.food.giveStarved); out = b; return true; }
    if (k == "larvaHungerTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaHungerTime); out = b; return true; }
    if (k == "larvaMeal") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaMeal); out = b; return true; }
    if (k == "larvaNeed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaNeed); out = b; return true; }
    if (k == "larvaFeedTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaFeedTime); out = b; return true; }
    if (k == "larvaFeedRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaFeedRate); out = b; return true; }
    if (k == "starveSlow") { std::snprintf(b, sizeof b, "%g", (double)motion.food.starveSlow); out = b; return true; }
    if (k == "sourceX") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sourceX); out = b; return true; }
    if (k == "sourceZ") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sourceZ); out = b; return true; }
    if (k == "sourceVolume") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sourceVolume); out = b; return true; }
    if (k == "refillTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.refillTime); out = b; return true; }
    if (k == "sourceRadius") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sourceRadius); out = b; return true; }
    if (k == "allogroomRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.allogroomRate); out = b; return true; }
    if (k == "allogroomTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.allogroomTime); out = b; return true; }
    if (k == "allogroomSpread") { std::snprintf(b, sizeof b, "%g", (double)motion.food.allogroomSpread); out = b; return true; }
    if (k == "allogroomMax") { std::snprintf(b, sizeof b, "%g", (double)motion.food.allogroomMax); out = b; return true; }
    if (k == "contactCells") { std::snprintf(b, sizeof b, "%g", (double)motion.food.contactCells); out = b; return true; }
    if (k == "bioOn") { std::snprintf(b, sizeof b, "%s", motion.food.bioOn ? "true" : "false"); out = b; return true; }
    if (k == "cropMax") { std::snprintf(b, sizeof b, "%g", (double)motion.food.cropMax); out = b; return true; }
    if (k == "refVolume") { std::snprintf(b, sizeof b, "%g", (double)motion.food.refVolume); out = b; return true; }
    if (k == "sugarEnergy") { std::snprintf(b, sizeof b, "%g", (double)motion.food.sugarEnergy); out = b; return true; }
    if (k == "restPower") { std::snprintf(b, sizeof b, "%g", (double)motion.food.restPower); out = b; return true; }
    if (k == "walkFactor") { std::snprintf(b, sizeof b, "%g", (double)motion.food.walkFactor); out = b; return true; }
    if (k == "walkDuty") { std::snprintf(b, sizeof b, "%g", (double)motion.food.walkDuty); out = b; return true; }
    if (k == "metabQ10") { std::snprintf(b, sizeof b, "%g", (double)motion.food.metabQ10); out = b; return true; }
    if (k == "emptyThrottle") { std::snprintf(b, sizeof b, "%g", (double)motion.food.emptyThrottle); out = b; return true; }
    if (k == "fatInside") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatInside); out = b; return true; }
    if (k == "fatForager") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatForager); out = b; return true; }
    if (k == "fatShed") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatShed); out = b; return true; }
    if (k == "fatOldAge") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatOldAge); out = b; return true; }
    if (k == "proteinEnergy") { std::snprintf(b, sizeof b, "%g", (double)motion.food.proteinEnergy); out = b; return true; }
    if (k == "waterQ10") { std::snprintf(b, sizeof b, "%g", (double)motion.food.waterQ10); out = b; return true; }
    if (k == "soilWetHum") { std::snprintf(b, sizeof b, "%g", (double)motion.food.soilWetHum); out = b; return true; }
    if (k == "soilDrink") { std::snprintf(b, sizeof b, "%g", (double)motion.food.soilDrink); out = b; return true; }
    if (k == "soilDrinkTo") { std::snprintf(b, sizeof b, "%g", (double)motion.food.soilDrinkTo); out = b; return true; }
    if (k == "insideTrips") { std::snprintf(b, sizeof b, "%g", (double)motion.food.insideTrips); out = b; return true; }
    if (k == "waterLoad") { std::snprintf(b, sizeof b, "%g", (double)motion.food.waterLoad); out = b; return true; }
    if (k == "fatGain") { std::snprintf(b, sizeof b, "%g", (double)motion.food.fatGain); out = b; return true; }
    if (k == "dryDays") { std::snprintf(b, sizeof b, "%g", (double)motion.food.dryDays); out = b; return true; }
    if (k == "nestDays") { std::snprintf(b, sizeof b, "%g", (double)motion.food.nestDays); out = b; return true; }
    if (k == "airDry") { std::snprintf(b, sizeof b, "%g", (double)motion.food.airDry); out = b; return true; }
    if (k == "airHumid") { std::snprintf(b, sizeof b, "%g", (double)motion.food.airHumid); out = b; return true; }
    if (k == "waterPerUl") { std::snprintf(b, sizeof b, "%g", (double)motion.food.waterPerUl); out = b; return true; }
    if (k == "cropDrink") { std::snprintf(b, sizeof b, "%g", (double)motion.food.cropDrink); out = b; return true; }
    if (k == "preyLoad") { std::snprintf(b, sizeof b, "%g", (double)motion.food.preyLoad); out = b; return true; }
    if (k == "preyTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.preyTime); out = b; return true; }
    if (k == "preyChew") { std::snprintf(b, sizeof b, "%g", (double)motion.food.preyChew); out = b; return true; }
    if (k == "bigPreyTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.bigPreyTime); out = b; return true; }
    if (k == "larvaDays") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaDays); out = b; return true; }
    if (k == "larvaProtein") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaProtein); out = b; return true; }
    if (k == "larvaBite") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaBite); out = b; return true; }
    if (k == "larvaSugarShare") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaSugarShare); out = b; return true; }
    if (k == "larvaSip") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaSip); out = b; return true; }
    if (k == "queenLickRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenLickRate); out = b; return true; }
    if (k == "lickTime") { std::snprintf(b, sizeof b, "%g", (double)motion.food.lickTime); out = b; return true; }
    if (k == "larvaFeedBio") { std::snprintf(b, sizeof b, "%g", (double)motion.food.larvaFeedBio); out = b; return true; }
    if (k == "queenProteinFull") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenProteinFull); out = b; return true; }
    if (k == "queenFoundingUse") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenFoundingUse); out = b; return true; }
    if (k == "queenProteinUse") { std::snprintf(b, sizeof b, "%g", (double)motion.food.queenProteinUse); out = b; return true; }
    if (k == "pupaFluidFrom") { std::snprintf(b, sizeof b, "%g", (double)motion.food.pupaFluidFrom); out = b; return true; }
    if (k == "pupaFluid") { std::snprintf(b, sizeof b, "%g", (double)motion.food.pupaFluid); out = b; return true; }
    if (k == "pupaFluidProtein") { std::snprintf(b, sizeof b, "%g", (double)motion.food.pupaFluidProtein); out = b; return true; }
    if (k == "pupaFluidRate") { std::snprintf(b, sizeof b, "%g", (double)motion.food.pupaFluidRate); out = b; return true; }
    if (k == "timeLapse") { std::snprintf(b, sizeof b, "%g", (double)ants.colony.timeLapse); out = b; return true; }
    if (k == "bookFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.colony.bookFrom); out = b; return true; }
    if (k == "startWorkerAgeMin") { std::snprintf(b, sizeof b, "%g", (double)ants.colony.startWorkerAgeMin); out = b; return true; }
    if (k == "startWorkerAgeMax") { std::snprintf(b, sizeof b, "%g", (double)ants.colony.startWorkerAgeMax); out = b; return true; }
    if (k == "habitatOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.habitatOn ? "true" : "false"); out = b; return true; }
    if (k == "decoOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.decoOn ? "true" : "false"); out = b; return true; }
    if (k == "streamOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.streamOn ? "true" : "false"); out = b; return true; }
    if (k == "streamSlip") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.streamSlip); out = b; return true; }
    if (k == "streamPaddle") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.streamPaddle); out = b; return true; }
    if (k == "streamHome") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.streamHome); out = b; return true; }
    if (k == "biotope") { std::snprintf(b, sizeof b, "%s", ants.habitat.biotope ? "true" : "false"); out = b; return true; }
    if (k == "endless") { std::snprintf(b, sizeof b, "%s", ants.habitat.endless ? "true" : "false"); out = b; return true; }
    if (k == "nestX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.nestX); out = b; return true; }
    if (k == "nestZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.nestZ); out = b; return true; }
    if (k == "nestDepth") { std::snprintf(b, sizeof b, "%d", ants.habitat.nestDepth); out = b; return true; }
    if (k == "startHollow") { std::snprintf(b, sizeof b, "%d", ants.habitat.startHollow); out = b; return true; }
    if (k == "sugarX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugarX); out = b; return true; }
    if (k == "sugarZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugarZ); out = b; return true; }
    if (k == "proteinX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.proteinX); out = b; return true; }
    if (k == "proteinZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.proteinZ); out = b; return true; }
    if (k == "waterX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.waterX); out = b; return true; }
    if (k == "waterZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.waterZ); out = b; return true; }
    if (k == "plantX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.plantX); out = b; return true; }
    if (k == "plantZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.plantZ); out = b; return true; }
    if (k == "lampX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.lampX); out = b; return true; }
    if (k == "lampZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.lampZ); out = b; return true; }
    if (k == "wetX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.wetX); out = b; return true; }
    if (k == "wetZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.wetZ); out = b; return true; }
    if (k == "wetLevel") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.wetLevel); out = b; return true; }
    if (k == "wetDepth") { std::snprintf(b, sizeof b, "%d", ants.habitat.wetDepth); out = b; return true; }
    if (k == "wetUpper") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.wetUpper); out = b; return true; }
    if (k == "middenX") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.middenX); out = b; return true; }
    if (k == "middenZ") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.middenZ); out = b; return true; }
    if (k == "treatTime") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.treatTime); out = b; return true; }
    if (k == "treatEvery") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.treatEvery); out = b; return true; }
    if (k == "treatMolar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.treatMolar); out = b; return true; }
    if (k == "sugarMolar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugarMolar); out = b; return true; }
    if (k == "sugarVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugarVolume); out = b; return true; }
    if (k == "waterVolume") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.waterVolume); out = b; return true; }
    if (k == "preyCount") { std::snprintf(b, sizeof b, "%d", ants.habitat.preyCount); out = b; return true; }
    if (k == "preyTeam") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.preyTeam); out = b; return true; }
    if (k == "preyTough") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.preyTough); out = b; return true; }
    if (k == "preyFight") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.preyFight); out = b; return true; }
    if (k == "preyWeak") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.preyWeak); out = b; return true; }
    if (k == "sugar2On") { std::snprintf(b, sizeof b, "%s", ants.habitat.sugar2On ? "true" : "false"); out = b; return true; }
    if (k == "sugar2X") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugar2X); out = b; return true; }
    if (k == "sugar2Z") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugar2Z); out = b; return true; }
    if (k == "sugar2Molar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.sugar2Molar); out = b; return true; }
    if (k == "lightHours") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.lightHours); out = b; return true; }
    if (k == "roomTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.roomTemp); out = b; return true; }
    if (k == "roomSwing") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.roomSwing); out = b; return true; }
    if (k == "heatTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.heatTemp); out = b; return true; }
    if (k == "heatMat") { std::snprintf(b, sizeof b, "%s", ants.habitat.heatMat ? "true" : "false"); out = b; return true; }
    if (k == "matContact") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.matContact); out = b; return true; }
    if (k == "matBottom") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.matBottom); out = b; return true; }
    if (k == "matTop") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.matTop); out = b; return true; }
    if (k == "lampRadius") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.lampRadius); out = b; return true; }
    if (k == "airHumidity") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.airHumidity); out = b; return true; }
    if (k == "pupaDryFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.pupaDryFrom); out = b; return true; }
    if (k == "broodDry") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.broodDry); out = b; return true; }
    if (k == "aphidStart") { std::snprintf(b, sizeof b, "%d", ants.habitat.aphidStart); out = b; return true; }
    if (k == "aphidMax") { std::snprintf(b, sizeof b, "%d", ants.habitat.aphidMax); out = b; return true; }
    if (k == "aphidMin") { std::snprintf(b, sizeof b, "%d", ants.habitat.aphidMin); out = b; return true; }
    if (k == "honeydewPerDay") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.honeydewPerDay); out = b; return true; }
    if (k == "honeydewDrop") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.honeydewDrop); out = b; return true; }
    if (k == "honeydewMolar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.honeydewMolar); out = b; return true; }
    if (k == "aphidDoubling") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidDoubling); out = b; return true; }
    if (k == "aphidLoss") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidLoss); out = b; return true; }
    if (k == "aphidCareTime") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidCareTime); out = b; return true; }
    if (k == "aphidEat") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidEat); out = b; return true; }
    if (k == "aphidEatSugar") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidEatSugar); out = b; return true; }
    if (k == "aphidLarvaBrake") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidLarvaBrake); out = b; return true; }
    if (k == "aphidGuards") { std::snprintf(b, sizeof b, "%d", ants.habitat.aphidGuards); out = b; return true; }
    if (k == "aphidGuardTime") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidGuardTime); out = b; return true; }
    if (k == "aphidLoyal") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidLoyal); out = b; return true; }
    if (k == "mantleOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.mantleOn ? "true" : "false"); out = b; return true; }
    if (k == "mantleHeight") { std::snprintf(b, sizeof b, "%d", ants.habitat.mantleHeight); out = b; return true; }
    if (k == "mantleRadius") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.mantleRadius); out = b; return true; }
    if (k == "mantleRate") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.mantleRate); out = b; return true; }
    if (k == "beetleOn") { std::snprintf(b, sizeof b, "%s", ants.habitat.beetleOn ? "true" : "false"); out = b; return true; }
    if (k == "beetlePerDay") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetlePerDay); out = b; return true; }
    if (k == "beetleGap") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleGap); out = b; return true; }
    if (k == "beetleStay") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleStay); out = b; return true; }
    if (k == "beetleEatTime") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleEatTime); out = b; return true; }
    if (k == "beetleAttack") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleAttack); out = b; return true; }
    if (k == "beetleBout") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleBout); out = b; return true; }
    if (k == "beetleBoutDev") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.beetleBoutDev); out = b; return true; }
    if (k == "beetleAttackers") { std::snprintf(b, sizeof b, "%d", ants.habitat.beetleAttackers); out = b; return true; }
    if (k == "aphidProtein") { std::snprintf(b, sizeof b, "%g", (double)ants.habitat.aphidProtein); out = b; return true; }
    if (k == "foragingOn") { std::snprintf(b, sizeof b, "%s", ants.foraging.foragingOn ? "true" : "false"); out = b; return true; }
    if (k == "trailLife") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailLife); out = b; return true; }
    if (k == "trailLongLife") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailLongLife); out = b; return true; }
    if (k == "trailLongShare") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailLongShare); out = b; return true; }
    if (k == "trailHeat") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailHeat); out = b; return true; }
    if (k == "trailDry") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailDry); out = b; return true; }
    if (k == "forkK") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.forkK); out = b; return true; }
    if (k == "trailHalf") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailHalf); out = b; return true; }
    if (k == "noticeTrail") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noticeTrail); out = b; return true; }
    if (k == "searchFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.searchFollow); out = b; return true; }
    if (k == "naiveCap") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.naiveCap); out = b; return true; }
    if (k == "strongFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.strongFollow); out = b; return true; }
    if (k == "trailStrong") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailStrong); out = b; return true; }
    if (k == "exciteFollow") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.exciteFollow); out = b; return true; }
    if (k == "exciteHalf") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.exciteHalf); out = b; return true; }
    if (k == "uTurn") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.uTurn); out = b; return true; }
    if (k == "trailPull") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.trailPull); out = b; return true; }
    if (k == "memory1") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.memory1); out = b; return true; }
    if (k == "memory3") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.memory3); out = b; return true; }
    if (k == "returnPoor") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.returnPoor); out = b; return true; }
    if (k == "followDark") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.followDark); out = b; return true; }
    if (k == "avoidBusy") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.avoidBusy); out = b; return true; }
    if (k == "learnDark") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.learnDark); out = b; return true; }
    if (k == "homeSpeed") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.homeSpeed); out = b; return true; }
    if (k == "turnAway") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.turnAway); out = b; return true; }
    if (k == "turnBack") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.turnBack); out = b; return true; }
    if (k == "memorySpeed") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.memorySpeed); out = b; return true; }
    if (k == "layChance") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layChance); out = b; return true; }
    if (k == "spurn") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.spurn); out = b; return true; }
    if (k == "layPoor") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layPoor); out = b; return true; }
    if (k == "layProtein") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layProtein); out = b; return true; }
    if (k == "layOnTrail") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layOnTrail); out = b; return true; }
    if (k == "layRepeat") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layRepeat); out = b; return true; }
    if (k == "layRecruited") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layRecruited); out = b; return true; }
    if (k == "layWeaker") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layWeaker); out = b; return true; }
    if (k == "layDark") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layDark); out = b; return true; }
    if (k == "crowdHalf") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.crowdHalf); out = b; return true; }
    if (k == "homeSaturation") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.homeSaturation); out = b; return true; }
    if (k == "seekWater") { std::snprintf(b, sizeof b, "%s", ants.foraging.seekWater ? "true" : "false"); out = b; return true; }
    if (k == "layProteinNeed") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layProteinNeed); out = b; return true; }
    if (k == "leanFat") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.leanFat); out = b; return true; }
    if (k == "leanDays") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.leanDays); out = b; return true; }
    if (k == "seekProtein") { std::snprintf(b, sizeof b, "%s", ants.foraging.seekProtein ? "true" : "false"); out = b; return true; }
    if (k == "seekAphids") { std::snprintf(b, sizeof b, "%s", ants.foraging.seekAphids ? "true" : "false"); out = b; return true; }
    if (k == "fetchWater") { std::snprintf(b, sizeof b, "%s", ants.foraging.fetchWater ? "true" : "false"); out = b; return true; }
    if (k == "broodHumid") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.broodHumid); out = b; return true; }
    if (k == "broodWater") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.broodWater); out = b; return true; }
    if (k == "thirst") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.thirst); out = b; return true; }
    if (k == "proteinShare") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.proteinShare); out = b; return true; }
    if (k == "kindLoyal") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.kindLoyal); out = b; return true; }
    if (k == "proteinStock") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.proteinStock); out = b; return true; }
    if (k == "proteinMemory") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.proteinMemory); out = b; return true; }
    if (k == "bigPrey") { std::snprintf(b, sizeof b, "%s", ants.foraging.bigPrey ? "true" : "false"); out = b; return true; }
    if (k == "callPrey") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.callPrey); out = b; return true; }
    if (k == "aphidWait") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.aphidWait); out = b; return true; }
    if (k == "openSpeed") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.openSpeed); out = b; return true; }
    if (k == "searchPull") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.searchPull); out = b; return true; }
    if (k == "callGroup") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.callGroup); out = b; return true; }
    if (k == "callRange") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.callRange); out = b; return true; }
    if (k == "layBigPrey") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.layBigPrey); out = b; return true; }
    if (k == "callCrowd") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.callCrowd); out = b; return true; }
    if (k == "treatGroup") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.treatGroup); out = b; return true; }
    if (k == "treatShare") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.treatShare); out = b; return true; }
    if (k == "vainHunt") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.vainHunt); out = b; return true; }
    if (k == "proteinRefuse") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.proteinRefuse); out = b; return true; }
    if (k == "startRate") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.startRate); out = b; return true; }
    if (k == "goAgain") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.goAgain); out = b; return true; }
    if (k == "knownSated") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.knownSated); out = b; return true; }
    if (k == "knownRate") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.knownRate); out = b; return true; }
    if (k == "noviceTrips") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noviceTrips); out = b; return true; }
    if (k == "noviceRate") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noviceRate); out = b; return true; }
    if (k == "noviceQuota") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noviceQuota); out = b; return true; }
    if (k == "noviceStill") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.noviceStill); out = b; return true; }
    if (k == "exciteTime") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.exciteTime); out = b; return true; }
    if (k == "exciteRange") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.exciteRange); out = b; return true; }
    if (k == "waitHunger") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.waitHunger); out = b; return true; }
    if (k == "nightStart") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.nightStart); out = b; return true; }
    if (k == "unrestScout") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.unrestScout); out = b; return true; }
    if (k == "unrestSearch") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.unrestSearch); out = b; return true; }
    if (k == "scoutTime") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.scoutTime); out = b; return true; }
    if (k == "smellFood") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.smellFood); out = b; return true; }
    if (k == "sensePrey") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.sensePrey); out = b; return true; }
    if (k == "detourAfter") { std::snprintf(b, sizeof b, "%d", ants.foraging.detourAfter); out = b; return true; }
    if (k == "detourSteps") { std::snprintf(b, sizeof b, "%d", ants.foraging.detourSteps); out = b; return true; }
    if (k == "smellWater") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.smellWater); out = b; return true; }
    if (k == "tubeSense") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.tubeSense); out = b; return true; }
    if (k == "tubeCurious") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.tubeCurious); out = b; return true; }
    if (k == "coldStop") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.coldStop); out = b; return true; }
    if (k == "hotStop") { std::snprintf(b, sizeof b, "%g", (double)ants.foraging.hotStop); out = b; return true; }
    if (k == "yearOn") { std::snprintf(b, sizeof b, "%s", ants.year.yearOn ? "true" : "false"); out = b; return true; }
    if (k == "startStage") { std::snprintf(b, sizeof b, "%d", ants.year.startStage); out = b; return true; }
    if (k == "startSkipDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.startSkipDays); out = b; return true; }
    if (k == "tubeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.tubeDays); out = b; return true; }
    if (k == "startLarvae") { std::snprintf(b, sizeof b, "%d", ants.year.startLarvae); out = b; return true; }
    if (k == "founders") { std::snprintf(b, sizeof b, "%d", ants.year.founders); out = b; return true; }
    if (k == "nestGrows") { std::snprintf(b, sizeof b, "%s", ants.year.nestGrows ? "true" : "false"); out = b; return true; }
    if (k == "colonyCanDie") { std::snprintf(b, sizeof b, "%s", ants.year.colonyCanDie ? "true" : "false"); out = b; return true; }
    if (k == "devZero") { std::snprintf(b, sizeof b, "%g", (double)ants.year.devZero); out = b; return true; }
    if (k == "devMax") { std::snprintf(b, sizeof b, "%g", (double)ants.year.devMax); out = b; return true; }
    if (k == "eggDegreeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.eggDegreeDays); out = b; return true; }
    if (k == "larvaDegreeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.larvaDegreeDays); out = b; return true; }
    if (k == "pupaDegreeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.pupaDegreeDays); out = b; return true; }
    if (k == "broodSurvival") { std::snprintf(b, sizeof b, "%g", (double)ants.year.broodSurvival); out = b; return true; }
    if (k == "larvaePerWorker") { std::snprintf(b, sizeof b, "%g", (double)ants.year.larvaePerWorker); out = b; return true; }
    if (k == "layBase") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layBase); out = b; return true; }
    if (k == "layPer100") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layPer100); out = b; return true; }
    if (k == "layMax") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layMax); out = b; return true; }
    if (k == "layRampYears") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layRampYears); out = b; return true; }
    if (k == "layMinTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layMinTemp); out = b; return true; }
    if (k == "foundingBrood") { std::snprintf(b, sizeof b, "%g", (double)ants.year.foundingBrood); out = b; return true; }
    if (k == "foundingLay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.foundingLay); out = b; return true; }
    if (k == "firstEggDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.firstEggDays); out = b; return true; }
    if (k == "queenReserve") { std::snprintf(b, sizeof b, "%g", (double)ants.year.queenReserve); out = b; return true; }
    if (k == "reserveSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.year.reserveSpread); out = b; return true; }
    if (k == "naniticCost") { std::snprintf(b, sizeof b, "%g", (double)ants.year.naniticCost); out = b; return true; }
    if (k == "starvedEaten") { std::snprintf(b, sizeof b, "%g", (double)ants.year.starvedEaten); out = b; return true; }
    if (k == "starvedMean") { std::snprintf(b, sizeof b, "%g", (double)ants.year.starvedMean); out = b; return true; }
    if (k == "starvedDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.starvedDays); out = b; return true; }
    if (k == "eggMeal") { std::snprintf(b, sizeof b, "%g", (double)ants.year.eggMeal); out = b; return true; }
    if (k == "aloneReserve") { std::snprintf(b, sizeof b, "%g", (double)ants.year.aloneReserve); out = b; return true; }
    if (k == "aloneRefill") { std::snprintf(b, sizeof b, "%g", (double)ants.year.aloneRefill); out = b; return true; }
    if (k == "aloneAfter") { std::snprintf(b, sizeof b, "%g", (double)ants.year.aloneAfter); out = b; return true; }
    if (k == "dietDeath") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dietDeath); out = b; return true; }
    if (k == "dietStrain") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dietStrain); out = b; return true; }
    if (k == "dietStrainMax") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dietStrainMax); out = b; return true; }
    if (k == "normalWorkers") { std::snprintf(b, sizeof b, "%g", (double)ants.year.normalWorkers); out = b; return true; }
    if (k == "rivalWin") { std::snprintf(b, sizeof b, "%g", (double)ants.year.rivalWin); out = b; return true; }
    if (k == "rivalDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.rivalDays); out = b; return true; }
    if (k == "orphanDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.orphanDays); out = b; return true; }
    if (k == "orphanLay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.orphanLay); out = b; return true; }
    if (k == "founderFertility") { std::snprintf(b, sizeof b, "%g", (double)ants.year.founderFertility); out = b; return true; }
    if (k == "founderDay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.founderDay); out = b; return true; }
    if (k == "waveDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.waveDays); out = b; return true; }
    if (k == "layDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.layDays); out = b; return true; }
    if (k == "wavePeak") { std::snprintf(b, sizeof b, "%g", (double)ants.year.wavePeak); out = b; return true; }
    if (k == "pupateDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.pupateDays); out = b; return true; }
    if (k == "coolDormancy") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coolDormancy); out = b; return true; }
    if (k == "noColdStrength") { std::snprintf(b, sizeof b, "%g", (double)ants.year.noColdStrength); out = b; return true; }
    if (k == "coldTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coldTemp); out = b; return true; }
    if (k == "coldDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coldDays); out = b; return true; }
    if (k == "wakeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.wakeDays); out = b; return true; }
    if (k == "winter") { std::snprintf(b, sizeof b, "%s", ants.year.winter ? "true" : "false"); out = b; return true; }
    if (k == "skipWinter") { std::snprintf(b, sizeof b, "%s", ants.year.skipWinter ? "true" : "false"); out = b; return true; }
    if (k == "summerTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.summerTemp); out = b; return true; }
    if (k == "winterTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.winterTemp); out = b; return true; }
    if (k == "warmDay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.warmDay); out = b; return true; }
    if (k == "coolDay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coolDay); out = b; return true; }
    if (k == "dieIndoor") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dieIndoor); out = b; return true; }
    if (k == "dieForager") { std::snprintf(b, sizeof b, "%g", (double)ants.year.dieForager); out = b; return true; }
    if (k == "oldAge") { std::snprintf(b, sizeof b, "%g", (double)ants.year.oldAge); out = b; return true; }
    if (k == "oldDouble") { std::snprintf(b, sizeof b, "%g", (double)ants.year.oldDouble); out = b; return true; }
    if (k == "coldStupor") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coldStupor); out = b; return true; }
    if (k == "coldStuporWinter") { std::snprintf(b, sizeof b, "%g", (double)ants.year.coldStuporWinter); out = b; return true; }
    if (k == "heatStupor") { std::snprintf(b, sizeof b, "%g", (double)ants.year.heatStupor); out = b; return true; }
    if (k == "heatRecover") { std::snprintf(b, sizeof b, "%g", (double)ants.year.heatRecover); out = b; return true; }
    if (k == "queenLife") { std::snprintf(b, sizeof b, "%g", (double)ants.year.queenLife); out = b; return true; }
    if (k == "sexualWorkers") { std::snprintf(b, sizeof b, "%d", ants.year.sexualWorkers); out = b; return true; }
    if (k == "sexualFill") { std::snprintf(b, sizeof b, "%g", (double)ants.year.sexualFill); out = b; return true; }
    if (k == "sexualYears") { std::snprintf(b, sizeof b, "%g", (double)ants.year.sexualYears); out = b; return true; }
    if (k == "sexualShare") { std::snprintf(b, sizeof b, "%g", (double)ants.year.sexualShare); out = b; return true; }
    if (k == "maleDay") { std::snprintf(b, sizeof b, "%g", (double)ants.year.maleDay); out = b; return true; }
    if (k == "gyneDays") { std::snprintf(b, sizeof b, "%g", (double)ants.year.gyneDays); out = b; return true; }
    if (k == "flightTemp") { std::snprintf(b, sizeof b, "%g", (double)ants.year.flightTemp); out = b; return true; }
    if (k == "flightWind") { std::snprintf(b, sizeof b, "%g", (double)ants.year.flightWind); out = b; return true; }
    if (k == "hygieneOn") { std::snprintf(b, sizeof b, "%s", ants.hygiene.hygieneOn ? "true" : "false"); out = b; return true; }
    if (k == "toiletMax") { std::snprintf(b, sizeof b, "%d", ants.hygiene.toiletMax); out = b; return true; }
    if (k == "toiletSpacing") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.toiletSpacing); out = b; return true; }
    if (k == "toiletLeave") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.toiletLeave); out = b; return true; }
    if (k == "gutMeal") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.gutMeal); out = b; return true; }
    if (k == "toiletPause") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.toiletPause); out = b; return true; }
    if (k == "corpseFresh") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseFresh); out = b; return true; }
    if (k == "corpseOld") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseOld); out = b; return true; }
    if (k == "corpsePickStep") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpsePickStep); out = b; return true; }
    if (k == "corpseCarriers") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseCarriers); out = b; return true; }
    if (k == "corpseOthers") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseOthers); out = b; return true; }
    if (k == "corpseSeek") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseSeek); out = b; return true; }
    if (k == "corpseLay") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseLay); out = b; return true; }
    if (k == "corpseSick") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseSick); out = b; return true; }
    if (k == "corpseDecayDays") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.corpseDecayDays); out = b; return true; }
    if (k == "scrapPerFeed") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.scrapPerFeed); out = b; return true; }
    if (k == "wastePick") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.wastePick); out = b; return true; }
    if (k == "wasteMinAge") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.wasteMinAge); out = b; return true; }
    if (k == "wasteDecayDays") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.wasteDecayDays); out = b; return true; }
    if (k == "moldDaysMin") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.moldDaysMin); out = b; return true; }
    if (k == "moldDaysMax") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.moldDaysMax); out = b; return true; }
    if (k == "moldMoisture") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.moldMoisture); out = b; return true; }
    if (k == "sporeOutside") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sporeOutside); out = b; return true; }
    if (k == "sporeSource") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sporeSource); out = b; return true; }
    if (k == "sporeShare") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sporeShare); out = b; return true; }
    if (k == "acidGuard") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.acidGuard); out = b; return true; }
    if (k == "groomClean") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.groomClean); out = b; return true; }
    if (k == "groomUnit") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.groomUnit); out = b; return true; }
    if (k == "groomUrge") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.groomUrge); out = b; return true; }
    if (k == "sporeDeath") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sporeDeath); out = b; return true; }
    if (k == "keepOut") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.keepOut); out = b; return true; }
    if (k == "avoidMixed") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.avoidMixed); out = b; return true; }
    if (k == "broodClean") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.broodClean); out = b; return true; }
    if (k == "broodKill") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.broodKill); out = b; return true; }
    if (k == "dyingLeave") { std::snprintf(b, sizeof b, "%s", ants.hygiene.dyingLeave ? "true" : "false"); out = b; return true; }
    if (k == "dyingStay") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.dyingStay); out = b; return true; }
    if (k == "dyingDays") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.dyingDays); out = b; return true; }
    if (k == "sickSmell") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickSmell); out = b; return true; }
    if (k == "sickDays") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickDays); out = b; return true; }
    if (k == "sickLoad") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickLoad); out = b; return true; }
    if (k == "sickOut") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickOut); out = b; return true; }
    if (k == "sickLinger") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickLinger); out = b; return true; }
    if (k == "sickDeep") { std::snprintf(b, sizeof b, "%g", (double)ants.hygiene.sickDeep); out = b; return true; }
    if (k == "alarmOn") { std::snprintf(b, sizeof b, "%s", ants.alarm.alarmOn ? "true" : "false"); out = b; return true; }
    if (k == "scentLife") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.scentLife); out = b; return true; }
    if (k == "scentSpread") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.scentSpread); out = b; return true; }
    if (k == "scentHalf") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.scentHalf); out = b; return true; }
    if (k == "emit") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.emit); out = b; return true; }
    if (k == "exciteRise") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.exciteRise); out = b; return true; }
    if (k == "exciteFade") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.exciteFade); out = b; return true; }
    if (k == "adaptTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.adaptTime); out = b; return true; }
    if (k == "exciteAct") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.exciteAct); out = b; return true; }
    if (k == "alarmPaceMin") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.alarmPaceMin); out = b; return true; }
    if (k == "alarmPaceMax") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.alarmPaceMax); out = b; return true; }
    if (k == "alarmPaceOut") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.alarmPaceOut); out = b; return true; }
    if (k == "shakeTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeTime); out = b; return true; }
    if (k == "shakeRate") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeRate); out = b; return true; }
    if (k == "shakeSpore") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeSpore); out = b; return true; }
    if (k == "shakePass") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakePass); out = b; return true; }
    if (k == "shakeExcite") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeExcite); out = b; return true; }
    if (k == "shakeRest") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.shakeRest); out = b; return true; }
    if (k == "recognize") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.recognize); out = b; return true; }
    if (k == "boldColony") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.boldColony); out = b; return true; }
    if (k == "scentBold") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.scentBold); out = b; return true; }
    if (k == "queenCalm") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.queenCalm); out = b; return true; }
    if (k == "aphidGuard") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.aphidGuard); out = b; return true; }
    if (k == "biteIntruder") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.biteIntruder); out = b; return true; }
    if (k == "biteBack") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.biteBack); out = b; return true; }
    if (k == "acidEmit") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.acidEmit); out = b; return true; }
    if (k == "guardTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.guardTime); out = b; return true; }
    if (k == "guardNear") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.guardNear); out = b; return true; }
    if (k == "guardFar") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.guardFar); out = b; return true; }
    if (k == "guardColony") { std::snprintf(b, sizeof b, "%d", ants.alarm.guardColony); out = b; return true; }
    if (k == "intrudersPerDay") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.intrudersPerDay); out = b; return true; }
    if (k == "disturbTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.disturbTime); out = b; return true; }
    if (k == "knockDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.knockDepth); out = b; return true; }
    if (k == "lightDepth") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.lightDepth); out = b; return true; }
    if (k == "lightShock") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.lightShock); out = b; return true; }
    if (k == "leaveStress") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.leaveStress); out = b; return true; }
    if (k == "campTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.campTime); out = b; return true; }
    if (k == "evacTime") { std::snprintf(b, sizeof b, "%g", (double)ants.alarm.evacTime); out = b; return true; }
    if (k == "tasksOn") { std::snprintf(b, sizeof b, "%s", ants.tasks.tasksOn ? "true" : "false"); out = b; return true; }
    if (k == "steepness") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.steepness); out = b; return true; }
    if (k == "thresholdBase") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.thresholdBase); out = b; return true; }
    if (k == "spread") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.spread); out = b; return true; }
    if (k == "diligence") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.diligence); out = b; return true; }
    if (k == "lazyShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyShare); out = b; return true; }
    if (k == "lazyWork") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyWork); out = b; return true; }
    if (k == "lazyAwake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyAwake); out = b; return true; }
    if (k == "forageZeal") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.forageZeal); out = b; return true; }
    if (k == "lazyFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyFrom); out = b; return true; }
    if (k == "lazyFull") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.lazyFull); out = b; return true; }
    if (k == "nightWake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.nightWake); out = b; return true; }
    if (k == "unrestDays") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.unrestDays); out = b; return true; }
    if (k == "unrestWake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.unrestWake); out = b; return true; }
    if (k == "unrestWalk") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.unrestWalk); out = b; return true; }
    if (k == "checkSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.checkSeconds); out = b; return true; }
    if (k == "colonySpread") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.colonySpread); out = b; return true; }
    if (k == "digStartRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digStartRate); out = b; return true; }
    if (k == "digDemandGain") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digDemandGain); out = b; return true; }
    if (k == "digStopMin") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digStopMin); out = b; return true; }
    if (k == "digAge") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digAge); out = b; return true; }
    if (k == "digFreshShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digFreshShare); out = b; return true; }
    if (k == "digBookFrom") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digBookFrom); out = b; return true; }
    if (k == "digBookStart") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digBookStart); out = b; return true; }
    if (k == "digShareMax") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digShareMax); out = b; return true; }
    if (k == "digCrew") { std::snprintf(b, sizeof b, "%d", ants.tasks.digCrew); out = b; return true; }
    if (k == "buildEager") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.buildEager); out = b; return true; }
    if (k == "digShareFast") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digShareFast); out = b; return true; }
    if (k == "crowdPerNeed") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.crowdPerNeed); out = b; return true; }
    if (k == "crowdNeedMax") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.crowdNeedMax); out = b; return true; }
    if (k == "digFreshLoads") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.digFreshLoads); out = b; return true; }
    if (k == "trappedRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.trappedRate); out = b; return true; }
    if (k == "idleStop") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.idleStop); out = b; return true; }
    if (k == "stimGrow") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.stimGrow); out = b; return true; }
    if (k == "stimWork") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.stimWork); out = b; return true; }
    if (k == "ageFull") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.ageFull); out = b; return true; }
    if (k == "sizeEffect") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.sizeEffect); out = b; return true; }
    if (k == "hungerStop") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.hungerStop); out = b; return true; }
    if (k == "thirstStop") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.thirstStop); out = b; return true; }
    if (k == "broodNeed") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.broodNeed); out = b; return true; }
    if (k == "broodCareTime") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.broodCareTime); out = b; return true; }
    if (k == "larvaBeg") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.larvaBeg); out = b; return true; }
    if (k == "queenCareSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenCareSeconds); out = b; return true; }
    if (k == "relayRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.relayRate); out = b; return true; }
    if (k == "relayMinutes") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.relayMinutes); out = b; return true; }
    if (k == "relayEmpty") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.relayEmpty); out = b; return true; }
    if (k == "coldCluster") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.coldCluster); out = b; return true; }
    if (k == "fleeHeat") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.fleeHeat); out = b; return true; }
    if (k == "fleePull") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.fleePull); out = b; return true; }
    if (k == "forageShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.forageShare); out = b; return true; }
    if (k == "forageHunger") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.forageHunger); out = b; return true; }
    if (k == "scoutShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.scoutShare); out = b; return true; }
    if (k == "leaveInner") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.leaveInner); out = b; return true; }
    if (k == "groupHold") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.groupHold); out = b; return true; }
    if (k == "leaveForager") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.leaveForager); out = b; return true; }
    if (k == "napSeconds") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.napSeconds); out = b; return true; }
    if (k == "napGap") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.napGap); out = b; return true; }
    if (k == "sleepRate") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.sleepRate); out = b; return true; }
    if (k == "minAwake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.minAwake); out = b; return true; }
    if (k == "queenSleep") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenSleep); out = b; return true; }
    if (k == "queenAwake") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenAwake); out = b; return true; }
    if (k == "sleepWall") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.sleepWall); out = b; return true; }
    if (k == "sleepAlone") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.sleepAlone); out = b; return true; }
    if (k == "huddleInner") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.huddleInner); out = b; return true; }
    if (k == "huddleForager") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.huddleForager); out = b; return true; }
    if (k == "foragerGroup") { std::snprintf(b, sizeof b, "%d", ants.tasks.foragerGroup); out = b; return true; }
    if (k == "foragerGap") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.foragerGap); out = b; return true; }
    if (k == "doorQueue") { std::snprintf(b, sizeof b, "%d", ants.tasks.doorQueue); out = b; return true; }
    if (k == "foragerDoor") { std::snprintf(b, sizeof b, "%d", ants.tasks.foragerDoor); out = b; return true; }
    if (k == "restDoor") { std::snprintf(b, sizeof b, "%d", ants.tasks.restDoor); out = b; return true; }
    if (k == "restRoom") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restRoom); out = b; return true; }
    if (k == "restStill") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restStill); out = b; return true; }
    if (k == "restStir") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restStir); out = b; return true; }
    if (k == "restSqueeze") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restSqueeze); out = b; return true; }
    if (k == "restAir") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restAir); out = b; return true; }
    if (k == "restAirTight") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restAirTight); out = b; return true; }
    if (k == "waitDig") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.waitDig); out = b; return true; }
    if (k == "broodSeats") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.broodSeats); out = b; return true; }
    if (k == "restRoomTunnel") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.restRoomTunnel); out = b; return true; }
    if (k == "waitEnter") { std::snprintf(b, sizeof b, "%d", ants.tasks.waitEnter); out = b; return true; }
    if (k == "waitSpace") { std::snprintf(b, sizeof b, "%d", ants.tasks.waitSpace); out = b; return true; }
    if (k == "waitTrail") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.waitTrail); out = b; return true; }
    if (k == "restAtBrood") { std::snprintf(b, sizeof b, "%s", ants.tasks.restAtBrood ? "true" : "false"); out = b; return true; }
    if (k == "heapPull") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.heapPull); out = b; return true; }
    if (k == "heapSpace") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.heapSpace); out = b; return true; }
    if (k == "queenRoom") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenRoom); out = b; return true; }
    if (k == "queenCourt") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.queenCourt); out = b; return true; }
    if (k == "huddleStay") { std::snprintf(b, sizeof b, "%d", ants.tasks.huddleStay); out = b; return true; }
    if (k == "huddleStayForager") { std::snprintf(b, sizeof b, "%d", ants.tasks.huddleStayForager); out = b; return true; }
    if (k == "foragerMemory") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.foragerMemory); out = b; return true; }
    if (k == "foragerDays") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.foragerDays); out = b; return true; }
    if (k == "fetchShare") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.fetchShare); out = b; return true; }
    if (k == "homeDays") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.homeDays); out = b; return true; }
    if (k == "homeRadius") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.homeRadius); out = b; return true; }
    if (k == "homeRest") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.homeRest); out = b; return true; }
    if (k == "homeTask") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.homeTask); out = b; return true; }
    if (k == "foragerDeliver") { std::snprintf(b, sizeof b, "%g", (double)ants.tasks.foragerDeliver); out = b; return true; }
    if (k == "connectAtStart") { std::snprintf(b, sizeof b, "%s", ants.connect.connectAtStart ? "true" : "false"); out = b; return true; }
    if (k == "connectSizeX") { std::snprintf(b, sizeof b, "%d", ants.connect.connectSizeX); out = b; return true; }
    if (k == "connectGap") { std::snprintf(b, sizeof b, "%d", ants.connect.connectGap); out = b; return true; }
    if (k == "connectTube") { std::snprintf(b, sizeof b, "%d", ants.connect.connectTube); out = b; return true; }
    if (k == "connectZ") { std::snprintf(b, sizeof b, "%g", (double)ants.connect.connectZ); out = b; return true; }
    if (k == "connectNest") { std::snprintf(b, sizeof b, "%s", ants.connect.connectNest ? "true" : "false"); out = b; return true; }
    if (k == "connectSettle") { std::snprintf(b, sizeof b, "%g", (double)ants.connect.connectSettle); out = b; return true; }
    if (k == "connectShare") { std::snprintf(b, sizeof b, "%g", (double)ants.connect.connectShare); out = b; return true; }
    if (k == "connectEvery") { std::snprintf(b, sizeof b, "%g", (double)ants.connect.connectEvery); out = b; return true; }
    if (k == "connectSugar") { std::snprintf(b, sizeof b, "%s", ants.connect.connectSugar ? "true" : "false"); out = b; return true; }
    err = "Unbekannter Wert '" + k + "' (siehe antsim params)";
    return false;
}

std::vector<std::string> SettingNames()
{
    return {
        "soil.cellSize",
        "soil.sizeX",
        "soil.sizeY",
        "soil.sizeZ",
        "soil.soilHeight",
        "soil.roundGlass",
        "soil.startMoisture",
        "soil.hillHeight",
        "soil.collapseRate",
        "soil.supportNeeded",
        "soil.looseStickMoisture",
        "soil.crumbleMoisture",
        "soil.slideMoisture",
        "soil.mudMoisture",
        "soil.slideRate",
        "soil.archStrength",
        "soil.archExponent",
        "soil.diffusion",
        "soil.gravityFlow",
        "soil.fieldCapacity",
        "soil.evaporation",
        "soil.looseDrying",
        "soil.looseContact",
        "soil.saturatedMoisture",
        "soil.noDigDistance",
        "soil.saturationWater",
        "ants.antCount",
        "ants.traitSpread",
        "ants.colonyGrows",
        "ants.startWorkers",
        "ants.nestStart",
        "ants.roundNestAtGlass",
        "ants.foundAtGlass",
        "ants.hatchSeconds",
        "ants.broodRatio",
        "ants.broodMin",
        "ants.startBrood",
        "ants.antSpeed",
        "ants.eggSeconds",
        "ants.larvaSeconds",
        "ants.pupaSeconds",
        "ants.broodVolume",
        "ants.queenVolume",
        "ants.nurseVolume",
        "ants.nurseAge",
        "ants.workRate",
        "ants.stopRate",
        "ants.thresholdMin",
        "ants.thresholdMax",
        "ants.nurseThreshold",
        "ants.callowAge",
        "ants.foragerAge",
        "ants.forageRate",
        "ants.sleepBout",
        "ants.awakeShare",
        "ants.nurseAwake",
        "ants.forageTime",
        "ants.workerLifespan",
        "ants.lifeSpread",
        "ants.hungerForage",
        "ants.recruitRate",
        "ants.recruitTime",
        "ants.fidelityRate",
        "ants.memoryFollow",
        "ants.foodSmell",
        "ants.foodTrailDeposit",
        "ants.foodTrailFollow",
        "ants.foodTrailHalfLife",
        "ants.naniticWorkers",
        "ants.naniticSize",
        "ants.sizeSpread",
        "ants.baseCapacity",
        "ants.broodMoveRate",
        "ants.queenMoveWorkers",
        "ants.queenMoveDepth",
        "ants.pupaChamberSwitch",
        "ants.dayLength",
        "ants.tempMean",
        "ants.tempSwing",
        "ants.tempDepth",
        "ants.pupaTemp",
        "ants.tempSwitch",
        "ants.larvaGrown",
        "ants.larvaSwitch",
        "ants.digDuration",
        "ants.digSeconds",
        "ants.khDrop0",
        "ants.khDropN",
        "ants.khMaxLoads",
        "ants.pressShoulder",
        "ants.pressBuild",
        "ants.roofHeight",
        "ants.khPick",
        "ants.maxDiggers",
        "ants.jamTurn",
        "ants.wetStop",
        "ants.wetStopDist",
        "ants.backfillChance",
        "ants.backfillDepth",
        "ants.digDryCost",
        "ants.digWetCost",
        "ants.quarterLoads",
        "ants.bigLoadCapacity",
        "ants.digChance",
        "ants.digPheromoneBoost",
        "ants.branchChance",
        "ants.tipSharpness",
        "ants.tunnelWidth",
        "ants.tunnelSizeWidth",
        "ants.tunnelWidthSpread",
        "ants.slope",
        "ants.slopeWidth",
        "ants.mergeAvoid",
        "ants.glassStick",
        "ants.bottomMargin",
        "ants.deepBranch",
        "ants.targetDepth",
        "ants.depthPerSize",
        "ants.depthPower",
        "ants.depthLead",
        "ants.depthPerVolume",
        "ants.depthLate",
        "ants.depthLateFrom",
        "ants.lateFocus",
        "ants.lateFirst",
        "ants.lateSlope",
        "ants.deepFirst",
        "ants.deepFirstCrowd",
        "ants.deepFirstUntil",
        "ants.deepFocus",
        "ants.sideFocus",
        "ants.galleryGo",
        "ants.galleryStart",
        "ants.galleryFrom",
        "ants.galleryFromCrowd",
        "ants.galleryDeep",
        "ants.galleryCrew",
        "ants.galleryWander",
        "ants.galleryGap",
        "ants.galleryOut",
        "ants.nestVaries",
        "ants.galleryDemand",
        "ants.galleryReach",
        "ants.shaftReach",
        "ants.galleryHigh",
        "ants.chamberCrew",
        "ants.chamberAside",
        "ants.galleryCalm",
        "ants.galleryRoom",
        "ants.shaftApart",
        "ants.galleryFork",
        "ants.galleryDown",
        "ants.galleryNest",
        "ants.galleryLoop",
        "ants.galleryUp",
        "ants.entranceDemand",
        "ants.entranceApart",
        "ants.deepCrowd",
        "ants.deepSlope",
        "ants.nestSizeVaries",
        "ants.nestDoorsVary",
        "ants.chamberRadiusMin",
        "ants.chamberRadiusMax",
        "ants.chamberMain",
        "ants.chamberHeight",
        "ants.shaftBook",
        "ants.shaftHold",
        "ants.branchHold",
        "ants.roomCrew",
        "ants.chamberStart",
        "ants.chamberSide",
        "ants.chamberSpacing",
        "ants.chamberLow",
        "ants.chamberMinDepth",
        "ants.chamberChance",
        "ants.corpseRipe",
        "ants.corpsePick",
        "ants.middenMinDist",
        "ants.middenDrop",
        "ants.middenBoost",
        "ants.corpseDecay",
        "ants.tipChamberChance",
        "ants.nicheChance",
        "ants.chamberGap",
        "ants.chamberReach",
        "ants.nicheMinDepth",
        "ants.nicheFrom",
        "ants.chamberDig",
        "ants.chamberBook",
        "ants.tunnelBook",
        "ants.restVolume",
        "ants.exitDig",
        "ants.exitDemand",
        "ants.entranceDepth",
        "ants.entranceChance",
        "ants.exitLength",
        "ants.glassOpenness",
        "ants.forwardDig",
        "ants.wallBoost",
        "ants.dropChance",
        "ants.moundBoost",
        "ants.dumpSide",
        "ants.entranceAvoid",
        "ants.entranceClear",
        "ants.entranceWide",
        "ants.clearDig",
        "ants.plugSmell",
        "ants.maxCarryTime",
        "ants.trappedDrop",
        "ants.minSurfaceSteps",
        "ants.persistence",
        "ants.surfacePersistence",
        "ants.upBias",
        "ants.homeBias",
        "ants.homeStraight",
        "ants.dumpStraight",
        "ants.downBias",
        "ants.navigate",
        "ants.restPause",
        "ants.trailFollow",
        "ants.digFollow",
        "ants.minClearance",
        "ants.glassWalk",
        "ants.nestVolumePerAnt",
        "ants.nestVolumeFade",
        "ants.nestWeek",
        "ants.nestAgeGrow",
        "ants.nestVolumeMin",
        "ants.crowdAvoid",
        "ants.crowding",
        "ants.trailDeposit",
        "ants.digDeposit",
        "ants.trailHalfLife",
        "ants.digHalfLife",
        "ants.buildDeposit",
        "ants.buildLifetime",
        "ants.buildHeat",
        "ants.buildBoost",
        "ants.buildFollow",
        "motion.enabled",
        "motion.walkBout",
        "motion.stopTime",
        "motion.groomShare",
        "motion.groomTime",
        "motion.meetRate",
        "motion.meetTime",
        "motion.carryFocus",
        "motion.restSlow",
        "motion.restPause",
        "motion.speedJitter",
        "motion.rampTime",
        "motion.surfaceSpeed",
        "motion.nestSpeed",
        "motion.maxBoost",
        "motion.keepThroughput",
        "motion.tempSpeed",
        "motion.tempQ10",
        "motion.tempRef",
        "motion.tempMin",
        "motion.tempMax",
        "motion.wallSpeed",
        "motion.slopeSpeed",
        "motion.tapTime",
        "motion.traffic",
        "motion.laneAir",
        "motion.trafficAvoid",
        "motion.trafficWall",
        "motion.trafficWait",
        "motion.trafficPush",
        "motion.trafficPushWidth",
        "motion.trafficPushTime",
        "motion.trafficPushNest",
        "motion.meander",
        "motion.meanderWave",
        "motion.wander",
        "motion.follow",
        "motion.strideBodyLengths",
        "motion.maxStepHz",
        "motion.antennaHz",
        "motion.antennaSearchHz",
        "motion.bodyPush",
        "motion.detailDistance",
        "motion.maxDetailed",
        "motion.collideIterations",
        "motion.collideSoft",
        "food.enabled",
        "food.cropCapacity",
        "food.drinkRate",
        "food.shareRate",
        "food.minShareTime",
        "food.hungerTime",
        "food.queenHungerTime",
        "food.digestRate",
        "food.ownNeed",
        "food.begThreshold",
        "food.solicitRate",
        "food.giveFed",
        "food.giveSpread",
        "food.begFed",
        "food.giveEase",
        "food.giveKeep",
        "food.giveStarved",
        "food.larvaHungerTime",
        "food.larvaMeal",
        "food.larvaNeed",
        "food.larvaFeedTime",
        "food.larvaFeedRate",
        "food.starveSlow",
        "food.sourceX",
        "food.sourceZ",
        "food.sourceVolume",
        "food.refillTime",
        "food.sourceRadius",
        "food.allogroomRate",
        "food.allogroomTime",
        "food.allogroomSpread",
        "food.allogroomMax",
        "food.contactCells",
        "food.bioOn",
        "food.cropMax",
        "food.refVolume",
        "food.sugarEnergy",
        "food.restPower",
        "food.walkFactor",
        "food.walkDuty",
        "food.metabQ10",
        "food.emptyThrottle",
        "food.fatInside",
        "food.fatForager",
        "food.fatShed",
        "food.fatOldAge",
        "food.proteinEnergy",
        "food.waterQ10",
        "food.soilWetHum",
        "food.soilDrink",
        "food.soilDrinkTo",
        "food.insideTrips",
        "food.waterLoad",
        "food.fatGain",
        "food.dryDays",
        "food.nestDays",
        "food.airDry",
        "food.airHumid",
        "food.waterPerUl",
        "food.cropDrink",
        "food.preyLoad",
        "food.preyTime",
        "food.preyChew",
        "food.bigPreyTime",
        "food.tapTime",
        "food.larvaDays",
        "food.larvaProtein",
        "food.larvaBite",
        "food.larvaSugarShare",
        "food.larvaSip",
        "food.queenLickRate",
        "food.lickTime",
        "food.larvaFeedBio",
        "food.queenProteinFull",
        "food.queenFoundingUse",
        "food.queenProteinUse",
        "food.pupaFluidFrom",
        "food.pupaFluid",
        "food.pupaFluidProtein",
        "food.pupaFluidRate",
        "colony.timeLapse",
        "colony.bookFrom",
        "colony.startWorkerAgeMin",
        "colony.startWorkerAgeMax",
        "habitat.habitatOn",
        "habitat.decoOn",
        "habitat.streamOn",
        "habitat.streamSlip",
        "habitat.streamPaddle",
        "habitat.streamHome",
        "habitat.biotope",
        "habitat.endless",
        "habitat.nestX",
        "habitat.nestZ",
        "habitat.nestDepth",
        "habitat.startHollow",
        "habitat.sugarX",
        "habitat.sugarZ",
        "habitat.proteinX",
        "habitat.proteinZ",
        "habitat.waterX",
        "habitat.waterZ",
        "habitat.plantX",
        "habitat.plantZ",
        "habitat.lampX",
        "habitat.lampZ",
        "habitat.wetX",
        "habitat.wetZ",
        "habitat.wetLevel",
        "habitat.wetDepth",
        "habitat.wetUpper",
        "habitat.middenX",
        "habitat.middenZ",
        "habitat.treatTime",
        "habitat.treatEvery",
        "habitat.treatMolar",
        "habitat.sugarMolar",
        "habitat.sugarVolume",
        "habitat.waterVolume",
        "habitat.preyCount",
        "habitat.preyTeam",
        "habitat.preyTough",
        "habitat.preyFight",
        "habitat.preyWeak",
        "habitat.sugar2On",
        "habitat.sugar2X",
        "habitat.sugar2Z",
        "habitat.sugar2Molar",
        "habitat.lightHours",
        "habitat.roomTemp",
        "habitat.roomSwing",
        "habitat.heatTemp",
        "habitat.heatMat",
        "habitat.matContact",
        "habitat.matBottom",
        "habitat.matTop",
        "habitat.lampRadius",
        "habitat.airHumidity",
        "habitat.pupaDryFrom",
        "habitat.broodDry",
        "habitat.aphidStart",
        "habitat.aphidMax",
        "habitat.aphidMin",
        "habitat.honeydewPerDay",
        "habitat.honeydewDrop",
        "habitat.honeydewMolar",
        "habitat.aphidDoubling",
        "habitat.aphidLoss",
        "habitat.aphidCareTime",
        "habitat.aphidEat",
        "habitat.aphidEatSugar",
        "habitat.aphidLarvaBrake",
        "habitat.aphidGuards",
        "habitat.aphidGuardTime",
        "habitat.aphidLoyal",
        "habitat.mantleOn",
        "habitat.mantleHeight",
        "habitat.mantleRadius",
        "habitat.mantleRate",
        "habitat.beetleOn",
        "habitat.beetlePerDay",
        "habitat.beetleGap",
        "habitat.beetleStay",
        "habitat.beetleEatTime",
        "habitat.beetleAttack",
        "habitat.beetleBout",
        "habitat.beetleBoutDev",
        "habitat.beetleAttackers",
        "habitat.aphidProtein",
        "foraging.foragingOn",
        "foraging.trailLife",
        "foraging.trailLongLife",
        "foraging.trailLongShare",
        "foraging.trailHeat",
        "foraging.trailDry",
        "foraging.forkK",
        "foraging.trailHalf",
        "foraging.noticeTrail",
        "foraging.searchFollow",
        "foraging.naiveCap",
        "foraging.trailFollow",
        "foraging.strongFollow",
        "foraging.trailStrong",
        "foraging.exciteFollow",
        "foraging.exciteHalf",
        "foraging.uTurn",
        "foraging.trailPull",
        "foraging.memory1",
        "foraging.memory3",
        "foraging.returnPoor",
        "foraging.followDark",
        "foraging.avoidBusy",
        "foraging.learnDark",
        "foraging.homeSpeed",
        "foraging.turnAway",
        "foraging.turnBack",
        "foraging.memorySpeed",
        "foraging.layChance",
        "foraging.spurn",
        "foraging.layPoor",
        "foraging.layProtein",
        "foraging.layOnTrail",
        "foraging.layRepeat",
        "foraging.layRecruited",
        "foraging.layWeaker",
        "foraging.layDark",
        "foraging.crowdHalf",
        "foraging.homeSaturation",
        "foraging.seekWater",
        "foraging.layProteinNeed",
        "foraging.leanFat",
        "foraging.leanDays",
        "foraging.seekProtein",
        "foraging.seekAphids",
        "foraging.fetchWater",
        "foraging.broodHumid",
        "foraging.broodWater",
        "foraging.thirst",
        "foraging.proteinShare",
        "foraging.kindLoyal",
        "foraging.proteinStock",
        "foraging.proteinMemory",
        "foraging.bigPrey",
        "foraging.callPrey",
        "foraging.aphidWait",
        "foraging.openSpeed",
        "foraging.searchPull",
        "foraging.callGroup",
        "foraging.callRange",
        "foraging.layBigPrey",
        "foraging.callCrowd",
        "foraging.treatGroup",
        "foraging.treatShare",
        "foraging.vainHunt",
        "foraging.proteinRefuse",
        "foraging.startRate",
        "foraging.goAgain",
        "foraging.knownSated",
        "foraging.knownRate",
        "foraging.noviceTrips",
        "foraging.noviceRate",
        "foraging.noviceQuota",
        "foraging.noviceStill",
        "foraging.exciteTime",
        "foraging.exciteRange",
        "foraging.waitHunger",
        "foraging.nightStart",
        "foraging.unrestScout",
        "foraging.unrestSearch",
        "foraging.scoutTime",
        "foraging.smellFood",
        "foraging.sensePrey",
        "foraging.detourAfter",
        "foraging.detourSteps",
        "foraging.smellWater",
        "foraging.tubeSense",
        "foraging.tubeCurious",
        "foraging.coldStop",
        "foraging.hotStop",
        "year.yearOn",
        "year.startStage",
        "year.startSkipDays",
        "year.tubeDays",
        "year.startLarvae",
        "year.founders",
        "year.nestGrows",
        "year.colonyCanDie",
        "year.devZero",
        "year.devMax",
        "year.eggDegreeDays",
        "year.larvaDegreeDays",
        "year.pupaDegreeDays",
        "year.broodSurvival",
        "year.larvaePerWorker",
        "year.layBase",
        "year.layPer100",
        "year.layMax",
        "year.layRampYears",
        "year.layMinTemp",
        "year.foundingBrood",
        "year.foundingLay",
        "year.firstEggDays",
        "year.queenReserve",
        "year.reserveSpread",
        "year.naniticCost",
        "year.starvedEaten",
        "year.starvedMean",
        "year.starvedDays",
        "year.eggMeal",
        "year.aloneReserve",
        "year.aloneRefill",
        "year.aloneAfter",
        "year.dietDeath",
        "year.dietStrain",
        "year.dietStrainMax",
        "year.normalWorkers",
        "year.rivalWin",
        "year.rivalDays",
        "year.orphanDays",
        "year.orphanLay",
        "year.founderFertility",
        "year.founderDay",
        "year.waveDays",
        "year.layDays",
        "year.wavePeak",
        "year.pupateDays",
        "year.coolDormancy",
        "year.noColdStrength",
        "year.coldTemp",
        "year.coldDays",
        "year.wakeDays",
        "year.winter",
        "year.skipWinter",
        "year.summerTemp",
        "year.winterTemp",
        "year.warmDay",
        "year.coolDay",
        "year.dieIndoor",
        "year.dieForager",
        "year.oldAge",
        "year.oldDouble",
        "year.coldStupor",
        "year.coldStuporWinter",
        "year.heatStupor",
        "year.heatRecover",
        "year.queenLife",
        "year.sexualWorkers",
        "year.sexualFill",
        "year.sexualYears",
        "year.sexualShare",
        "year.maleDay",
        "year.gyneDays",
        "year.flightTemp",
        "year.flightWind",
        "hygiene.hygieneOn",
        "hygiene.toiletMax",
        "hygiene.toiletSpacing",
        "hygiene.toiletLeave",
        "hygiene.gutMeal",
        "hygiene.toiletPause",
        "hygiene.corpseFresh",
        "hygiene.corpseOld",
        "hygiene.corpsePickStep",
        "hygiene.corpseCarriers",
        "hygiene.corpseOthers",
        "hygiene.corpseSeek",
        "hygiene.corpseLay",
        "hygiene.corpseSick",
        "hygiene.corpseDecayDays",
        "hygiene.scrapPerFeed",
        "hygiene.wastePick",
        "hygiene.wasteMinAge",
        "hygiene.wasteDecayDays",
        "hygiene.moldDaysMin",
        "hygiene.moldDaysMax",
        "hygiene.moldMoisture",
        "hygiene.sporeOutside",
        "hygiene.sporeSource",
        "hygiene.sporeShare",
        "hygiene.acidGuard",
        "hygiene.groomClean",
        "hygiene.groomUnit",
        "hygiene.groomUrge",
        "hygiene.sporeDeath",
        "hygiene.keepOut",
        "hygiene.avoidMixed",
        "hygiene.broodClean",
        "hygiene.broodKill",
        "hygiene.dyingLeave",
        "hygiene.dyingStay",
        "hygiene.dyingDays",
        "hygiene.sickSmell",
        "hygiene.sickDays",
        "hygiene.sickLoad",
        "hygiene.sickOut",
        "hygiene.sickLinger",
        "hygiene.sickDeep",
        "alarm.alarmOn",
        "alarm.scentLife",
        "alarm.scentSpread",
        "alarm.scentHalf",
        "alarm.emit",
        "alarm.exciteRise",
        "alarm.exciteFade",
        "alarm.adaptTime",
        "alarm.exciteAct",
        "alarm.alarmPaceMin",
        "alarm.alarmPaceMax",
        "alarm.alarmPaceOut",
        "alarm.shakeTime",
        "alarm.shakeRate",
        "alarm.shakeSpore",
        "alarm.shakePass",
        "alarm.shakeExcite",
        "alarm.shakeRest",
        "alarm.recognize",
        "alarm.boldColony",
        "alarm.scentBold",
        "alarm.queenCalm",
        "alarm.aphidGuard",
        "alarm.biteIntruder",
        "alarm.biteBack",
        "alarm.acidEmit",
        "alarm.guardTime",
        "alarm.guardNear",
        "alarm.guardFar",
        "alarm.guardColony",
        "alarm.intrudersPerDay",
        "alarm.disturbTime",
        "alarm.knockDepth",
        "alarm.lightDepth",
        "alarm.lightShock",
        "alarm.leaveStress",
        "alarm.campTime",
        "alarm.evacTime",
        "tasks.tasksOn",
        "tasks.steepness",
        "tasks.thresholdBase",
        "tasks.spread",
        "tasks.diligence",
        "tasks.lazyShare",
        "tasks.lazyWork",
        "tasks.lazyAwake",
        "tasks.forageZeal",
        "tasks.lazyFrom",
        "tasks.lazyFull",
        "tasks.nightWake",
        "tasks.unrestDays",
        "tasks.unrestWake",
        "tasks.unrestWalk",
        "tasks.checkSeconds",
        "tasks.startRate",
        "tasks.colonySpread",
        "tasks.digStartRate",
        "tasks.digDemandGain",
        "tasks.digStopMin",
        "tasks.digAge",
        "tasks.digFreshShare",
        "tasks.digBookFrom",
        "tasks.digBookStart",
        "tasks.digShareMax",
        "tasks.digCrew",
        "tasks.buildEager",
        "tasks.digShareFast",
        "tasks.crowdPerNeed",
        "tasks.crowdNeedMax",
        "tasks.digFreshLoads",
        "tasks.trappedRate",
        "tasks.idleStop",
        "tasks.stopRate",
        "tasks.stimGrow",
        "tasks.stimWork",
        "tasks.ageFull",
        "tasks.sizeEffect",
        "tasks.hungerStop",
        "tasks.thirstStop",
        "tasks.broodNeed",
        "tasks.broodCareTime",
        "tasks.larvaBeg",
        "tasks.larvaNeed",
        "tasks.queenCareSeconds",
        "tasks.relayRate",
        "tasks.relayMinutes",
        "tasks.relayEmpty",
        "tasks.coldCluster",
        "tasks.fleeHeat",
        "tasks.fleePull",
        "tasks.forageShare",
        "tasks.forageHunger",
        "tasks.scoutShare",
        "tasks.leaveInner",
        "tasks.groupHold",
        "tasks.leaveForager",
        "tasks.napSeconds",
        "tasks.napGap",
        "tasks.sleepRate",
        "tasks.minAwake",
        "tasks.queenSleep",
        "tasks.queenAwake",
        "tasks.sleepWall",
        "tasks.sleepAlone",
        "tasks.huddleInner",
        "tasks.huddleForager",
        "tasks.foragerGroup",
        "tasks.foragerGap",
        "tasks.doorQueue",
        "tasks.foragerDoor",
        "tasks.restDoor",
        "tasks.restRoom",
        "tasks.restStill",
        "tasks.restStir",
        "tasks.restSqueeze",
        "tasks.restAir",
        "tasks.restAirTight",
        "tasks.waitDig",
        "tasks.broodSeats",
        "tasks.restRoomTunnel",
        "tasks.waitEnter",
        "tasks.waitSpace",
        "tasks.waitTrail",
        "tasks.restAtBrood",
        "tasks.heapPull",
        "tasks.heapSpace",
        "tasks.queenRoom",
        "tasks.queenCourt",
        "tasks.huddleStay",
        "tasks.huddleStayForager",
        "tasks.foragerMemory",
        "tasks.foragerDays",
        "tasks.fetchShare",
        "tasks.homeDays",
        "tasks.homeRadius",
        "tasks.homeRest",
        "tasks.homeTask",
        "tasks.foragerDeliver",
        "connect.connectAtStart",
        "connect.connectSizeX",
        "connect.connectGap",
        "connect.connectTube",
        "connect.connectZ",
        "connect.connectNest",
        "connect.connectSettle",
        "connect.connectShare",
        "connect.connectEvery",
        "connect.connectSugar",
    };
}

std::string ListSettingsText(const SoilSettings& soil, const AntSettings& ants, const MotionSettings& motion)
{
    std::string r; char b[160];
    r += "# SoilSettings\n";
    std::snprintf(b, sizeof b, "cellSize = " "%g" "\n", (double)soil.cellSize); r += b;
    std::snprintf(b, sizeof b, "sizeX = " "%d" "\n", soil.sizeX); r += b;
    std::snprintf(b, sizeof b, "sizeY = " "%d" "\n", soil.sizeY); r += b;
    std::snprintf(b, sizeof b, "sizeZ = " "%d" "\n", soil.sizeZ); r += b;
    std::snprintf(b, sizeof b, "soilHeight = " "%d" "\n", soil.soilHeight); r += b;
    std::snprintf(b, sizeof b, "roundGlass = " "%s" "\n", soil.roundGlass ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "startMoisture = " "%g" "\n", (double)soil.startMoisture); r += b;
    std::snprintf(b, sizeof b, "hillHeight = " "%g" "\n", (double)soil.hillHeight); r += b;
    std::snprintf(b, sizeof b, "collapseRate = " "%g" "\n", (double)soil.collapseRate); r += b;
    std::snprintf(b, sizeof b, "supportNeeded = " "%g" "\n", (double)soil.supportNeeded); r += b;
    std::snprintf(b, sizeof b, "looseStickMoisture = " "%g" "\n", (double)soil.looseStickMoisture); r += b;
    std::snprintf(b, sizeof b, "crumbleMoisture = " "%g" "\n", (double)soil.crumbleMoisture); r += b;
    std::snprintf(b, sizeof b, "slideMoisture = " "%g" "\n", (double)soil.slideMoisture); r += b;
    std::snprintf(b, sizeof b, "mudMoisture = " "%g" "\n", (double)soil.mudMoisture); r += b;
    std::snprintf(b, sizeof b, "slideRate = " "%g" "\n", (double)soil.slideRate); r += b;
    std::snprintf(b, sizeof b, "archStrength = " "%g" "\n", (double)soil.archStrength); r += b;
    std::snprintf(b, sizeof b, "archExponent = " "%g" "\n", (double)soil.archExponent); r += b;
    std::snprintf(b, sizeof b, "diffusion = " "%g" "\n", (double)soil.diffusion); r += b;
    std::snprintf(b, sizeof b, "gravityFlow = " "%g" "\n", (double)soil.gravityFlow); r += b;
    std::snprintf(b, sizeof b, "fieldCapacity = " "%g" "\n", (double)soil.fieldCapacity); r += b;
    std::snprintf(b, sizeof b, "evaporation = " "%g" "\n", (double)soil.evaporation); r += b;
    std::snprintf(b, sizeof b, "looseDrying = " "%g" "\n", (double)soil.looseDrying); r += b;
    std::snprintf(b, sizeof b, "looseContact = " "%g" "\n", (double)soil.looseContact); r += b;
    std::snprintf(b, sizeof b, "saturatedMoisture = " "%g" "\n", (double)soil.saturatedMoisture); r += b;
    std::snprintf(b, sizeof b, "noDigDistance = " "%d" "\n", soil.noDigDistance); r += b;
    std::snprintf(b, sizeof b, "saturationWater = " "%g" "\n", (double)soil.saturationWater); r += b;
    r += "# AntSettings\n";
    std::snprintf(b, sizeof b, "antCount = " "%d" "\n", ants.antCount); r += b;
    std::snprintf(b, sizeof b, "traitSpread = " "%g" "\n", (double)ants.traitSpread); r += b;
    std::snprintf(b, sizeof b, "colonyGrows = " "%s" "\n", ants.colonyGrows ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "startWorkers = " "%d" "\n", ants.startWorkers); r += b;
    std::snprintf(b, sizeof b, "nestStart = " "%d" "\n", (int)ants.nestStart); r += b;
    std::snprintf(b, sizeof b, "roundNestAtGlass = " "%g" "\n", (double)ants.roundNestAtGlass); r += b;
    std::snprintf(b, sizeof b, "foundAtGlass = " "%g" "\n", (double)ants.foundAtGlass); r += b;
    std::snprintf(b, sizeof b, "hatchSeconds = " "%g" "\n", (double)ants.hatchSeconds); r += b;
    std::snprintf(b, sizeof b, "broodRatio = " "%g" "\n", (double)ants.broodRatio); r += b;
    std::snprintf(b, sizeof b, "broodMin = " "%d" "\n", ants.broodMin); r += b;
    std::snprintf(b, sizeof b, "startBrood = " "%d" "\n", ants.startBrood); r += b;
    std::snprintf(b, sizeof b, "antSpeed = " "%g" "\n", (double)ants.antSpeed); r += b;
    std::snprintf(b, sizeof b, "eggSeconds = " "%g" "\n", (double)ants.eggSeconds); r += b;
    std::snprintf(b, sizeof b, "larvaSeconds = " "%g" "\n", (double)ants.larvaSeconds); r += b;
    std::snprintf(b, sizeof b, "pupaSeconds = " "%g" "\n", (double)ants.pupaSeconds); r += b;
    std::snprintf(b, sizeof b, "broodVolume = " "%g" "\n", (double)ants.broodVolume); r += b;
    std::snprintf(b, sizeof b, "queenVolume = " "%g" "\n", (double)ants.queenVolume); r += b;
    std::snprintf(b, sizeof b, "nurseVolume = " "%g" "\n", (double)ants.nurseVolume); r += b;
    std::snprintf(b, sizeof b, "nurseAge = " "%g" "\n", (double)ants.nurseAge); r += b;
    std::snprintf(b, sizeof b, "workRate = " "%g" "\n", (double)ants.workRate); r += b;
    std::snprintf(b, sizeof b, "stopRate = " "%g" "\n", (double)ants.stopRate); r += b;
    std::snprintf(b, sizeof b, "thresholdMin = " "%g" "\n", (double)ants.thresholdMin); r += b;
    std::snprintf(b, sizeof b, "thresholdMax = " "%g" "\n", (double)ants.thresholdMax); r += b;
    std::snprintf(b, sizeof b, "nurseThreshold = " "%g" "\n", (double)ants.nurseThreshold); r += b;
    std::snprintf(b, sizeof b, "callowAge = " "%g" "\n", (double)ants.callowAge); r += b;
    std::snprintf(b, sizeof b, "foragerAge = " "%g" "\n", (double)ants.foragerAge); r += b;
    std::snprintf(b, sizeof b, "forageRate = " "%g" "\n", (double)ants.forageRate); r += b;
    std::snprintf(b, sizeof b, "sleepBout = " "%g" "\n", (double)ants.sleepBout); r += b;
    std::snprintf(b, sizeof b, "awakeShare = " "%g" "\n", (double)ants.awakeShare); r += b;
    std::snprintf(b, sizeof b, "nurseAwake = " "%g" "\n", (double)ants.nurseAwake); r += b;
    std::snprintf(b, sizeof b, "forageTime = " "%g" "\n", (double)ants.forageTime); r += b;
    std::snprintf(b, sizeof b, "workerLifespan = " "%g" "\n", (double)ants.workerLifespan); r += b;
    std::snprintf(b, sizeof b, "lifeSpread = " "%g" "\n", (double)ants.lifeSpread); r += b;
    std::snprintf(b, sizeof b, "hungerForage = " "%g" "\n", (double)ants.hungerForage); r += b;
    std::snprintf(b, sizeof b, "recruitRate = " "%g" "\n", (double)ants.recruitRate); r += b;
    std::snprintf(b, sizeof b, "recruitTime = " "%g" "\n", (double)ants.recruitTime); r += b;
    std::snprintf(b, sizeof b, "fidelityRate = " "%g" "\n", (double)ants.fidelityRate); r += b;
    std::snprintf(b, sizeof b, "memoryFollow = " "%g" "\n", (double)ants.memoryFollow); r += b;
    std::snprintf(b, sizeof b, "foodSmell = " "%g" "\n", (double)ants.foodSmell); r += b;
    std::snprintf(b, sizeof b, "foodTrailDeposit = " "%g" "\n", (double)ants.foodTrailDeposit); r += b;
    std::snprintf(b, sizeof b, "foodTrailFollow = " "%g" "\n", (double)ants.foodTrailFollow); r += b;
    std::snprintf(b, sizeof b, "foodTrailHalfLife = " "%g" "\n", (double)ants.foodTrailHalfLife); r += b;
    std::snprintf(b, sizeof b, "naniticWorkers = " "%d" "\n", ants.naniticWorkers); r += b;
    std::snprintf(b, sizeof b, "naniticSize = " "%g" "\n", (double)ants.naniticSize); r += b;
    std::snprintf(b, sizeof b, "sizeSpread = " "%g" "\n", (double)ants.sizeSpread); r += b;
    std::snprintf(b, sizeof b, "baseCapacity = " "%d" "\n", ants.baseCapacity); r += b;
    std::snprintf(b, sizeof b, "broodMoveRate = " "%g" "\n", (double)ants.broodMoveRate); r += b;
    std::snprintf(b, sizeof b, "queenMoveWorkers = " "%d" "\n", ants.queenMoveWorkers); r += b;
    std::snprintf(b, sizeof b, "queenMoveDepth = " "%g" "\n", (double)ants.queenMoveDepth); r += b;
    std::snprintf(b, sizeof b, "pupaChamberSwitch = " "%g" "\n", (double)ants.pupaChamberSwitch); r += b;
    std::snprintf(b, sizeof b, "dayLength = " "%g" "\n", (double)ants.dayLength); r += b;
    std::snprintf(b, sizeof b, "tempMean = " "%g" "\n", (double)ants.tempMean); r += b;
    std::snprintf(b, sizeof b, "tempSwing = " "%g" "\n", (double)ants.tempSwing); r += b;
    std::snprintf(b, sizeof b, "tempDepth = " "%g" "\n", (double)ants.tempDepth); r += b;
    std::snprintf(b, sizeof b, "pupaTemp = " "%g" "\n", (double)ants.pupaTemp); r += b;
    std::snprintf(b, sizeof b, "tempSwitch = " "%g" "\n", (double)ants.tempSwitch); r += b;
    std::snprintf(b, sizeof b, "larvaGrown = " "%g" "\n", (double)ants.larvaGrown); r += b;
    std::snprintf(b, sizeof b, "larvaSwitch = " "%g" "\n", (double)ants.larvaSwitch); r += b;
    std::snprintf(b, sizeof b, "digDuration = " "%g" "\n", (double)ants.digDuration); r += b;
    std::snprintf(b, sizeof b, "digSeconds = " "%g" "\n", (double)ants.digSeconds); r += b;
    std::snprintf(b, sizeof b, "khDrop0 = " "%g" "\n", (double)ants.khDrop0); r += b;
    std::snprintf(b, sizeof b, "khDropN = " "%g" "\n", (double)ants.khDropN); r += b;
    std::snprintf(b, sizeof b, "khMaxLoads = " "%d" "\n", ants.khMaxLoads); r += b;
    std::snprintf(b, sizeof b, "pressShoulder = " "%d" "\n", ants.pressShoulder); r += b;
    std::snprintf(b, sizeof b, "pressBuild = " "%g" "\n", (double)ants.pressBuild); r += b;
    std::snprintf(b, sizeof b, "roofHeight = " "%d" "\n", ants.roofHeight); r += b;
    std::snprintf(b, sizeof b, "khPick = " "%g" "\n", (double)ants.khPick); r += b;
    std::snprintf(b, sizeof b, "maxDiggers = " "%d" "\n", ants.maxDiggers); r += b;
    std::snprintf(b, sizeof b, "jamTurn = " "%g" "\n", (double)ants.jamTurn); r += b;
    std::snprintf(b, sizeof b, "wetStop = " "%g" "\n", (double)ants.wetStop); r += b;
    std::snprintf(b, sizeof b, "wetStopDist = " "%g" "\n", (double)ants.wetStopDist); r += b;
    std::snprintf(b, sizeof b, "backfillChance = " "%g" "\n", (double)ants.backfillChance); r += b;
    std::snprintf(b, sizeof b, "backfillDepth = " "%g" "\n", (double)ants.backfillDepth); r += b;
    std::snprintf(b, sizeof b, "digDryCost = " "%g" "\n", (double)ants.digDryCost); r += b;
    std::snprintf(b, sizeof b, "digWetCost = " "%g" "\n", (double)ants.digWetCost); r += b;
    std::snprintf(b, sizeof b, "quarterLoads = " "%s" "\n", ants.quarterLoads ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "bigLoadCapacity = " "%d" "\n", ants.bigLoadCapacity); r += b;
    std::snprintf(b, sizeof b, "digChance = " "%g" "\n", (double)ants.digChance); r += b;
    std::snprintf(b, sizeof b, "digPheromoneBoost = " "%g" "\n", (double)ants.digPheromoneBoost); r += b;
    std::snprintf(b, sizeof b, "branchChance = " "%g" "\n", (double)ants.branchChance); r += b;
    std::snprintf(b, sizeof b, "tipSharpness = " "%g" "\n", (double)ants.tipSharpness); r += b;
    std::snprintf(b, sizeof b, "tunnelWidth = " "%g" "\n", (double)ants.tunnelWidth); r += b;
    std::snprintf(b, sizeof b, "tunnelSizeWidth = " "%g" "\n", (double)ants.tunnelSizeWidth); r += b;
    std::snprintf(b, sizeof b, "tunnelWidthSpread = " "%g" "\n", (double)ants.tunnelWidthSpread); r += b;
    std::snprintf(b, sizeof b, "slope = " "%g" "\n", (double)ants.slope); r += b;
    std::snprintf(b, sizeof b, "slopeWidth = " "%g" "\n", (double)ants.slopeWidth); r += b;
    std::snprintf(b, sizeof b, "mergeAvoid = " "%g" "\n", (double)ants.mergeAvoid); r += b;
    std::snprintf(b, sizeof b, "glassStick = " "%g" "\n", (double)ants.glassStick); r += b;
    std::snprintf(b, sizeof b, "bottomMargin = " "%g" "\n", (double)ants.bottomMargin); r += b;
    std::snprintf(b, sizeof b, "deepBranch = " "%g" "\n", (double)ants.deepBranch); r += b;
    std::snprintf(b, sizeof b, "targetDepth = " "%g" "\n", (double)ants.targetDepth); r += b;
    std::snprintf(b, sizeof b, "depthPerSize = " "%g" "\n", (double)ants.depthPerSize); r += b;
    std::snprintf(b, sizeof b, "depthPower = " "%g" "\n", (double)ants.depthPower); r += b;
    std::snprintf(b, sizeof b, "depthLead = " "%g" "\n", (double)ants.depthLead); r += b;
    std::snprintf(b, sizeof b, "depthPerVolume = " "%g" "\n", (double)ants.depthPerVolume); r += b;
    std::snprintf(b, sizeof b, "depthLate = " "%g" "\n", (double)ants.depthLate); r += b;
    std::snprintf(b, sizeof b, "depthLateFrom = " "%g" "\n", (double)ants.depthLateFrom); r += b;
    std::snprintf(b, sizeof b, "lateFocus = " "%g" "\n", (double)ants.lateFocus); r += b;
    std::snprintf(b, sizeof b, "lateFirst = " "%g" "\n", (double)ants.lateFirst); r += b;
    std::snprintf(b, sizeof b, "lateSlope = " "%g" "\n", (double)ants.lateSlope); r += b;
    std::snprintf(b, sizeof b, "deepFirst = " "%g" "\n", (double)ants.deepFirst); r += b;
    std::snprintf(b, sizeof b, "deepFirstCrowd = " "%g" "\n", (double)ants.deepFirstCrowd); r += b;
    std::snprintf(b, sizeof b, "deepFirstUntil = " "%g" "\n", (double)ants.deepFirstUntil); r += b;
    std::snprintf(b, sizeof b, "deepFocus = " "%g" "\n", (double)ants.deepFocus); r += b;
    std::snprintf(b, sizeof b, "sideFocus = " "%g" "\n", (double)ants.sideFocus); r += b;
    std::snprintf(b, sizeof b, "galleryGo = " "%g" "\n", (double)ants.galleryGo); r += b;
    std::snprintf(b, sizeof b, "galleryStart = " "%g" "\n", (double)ants.galleryStart); r += b;
    std::snprintf(b, sizeof b, "galleryFrom = " "%g" "\n", (double)ants.galleryFrom); r += b;
    std::snprintf(b, sizeof b, "galleryFromCrowd = " "%g" "\n", (double)ants.galleryFromCrowd); r += b;
    std::snprintf(b, sizeof b, "galleryDeep = " "%g" "\n", (double)ants.galleryDeep); r += b;
    std::snprintf(b, sizeof b, "galleryCrew = " "%g" "\n", (double)ants.galleryCrew); r += b;
    std::snprintf(b, sizeof b, "galleryWander = " "%g" "\n", (double)ants.galleryWander); r += b;
    std::snprintf(b, sizeof b, "galleryGap = " "%g" "\n", (double)ants.galleryGap); r += b;
    std::snprintf(b, sizeof b, "galleryOut = " "%g" "\n", (double)ants.galleryOut); r += b;
    std::snprintf(b, sizeof b, "nestVaries = " "%g" "\n", (double)ants.nestVaries); r += b;
    std::snprintf(b, sizeof b, "galleryDemand = " "%g" "\n", (double)ants.galleryDemand); r += b;
    std::snprintf(b, sizeof b, "galleryReach = " "%g" "\n", (double)ants.galleryReach); r += b;
    std::snprintf(b, sizeof b, "shaftReach = " "%g" "\n", (double)ants.shaftReach); r += b;
    std::snprintf(b, sizeof b, "galleryHigh = " "%g" "\n", (double)ants.galleryHigh); r += b;
    std::snprintf(b, sizeof b, "chamberCrew = " "%g" "\n", (double)ants.chamberCrew); r += b;
    std::snprintf(b, sizeof b, "chamberAside = " "%g" "\n", (double)ants.chamberAside); r += b;
    std::snprintf(b, sizeof b, "galleryCalm = " "%g" "\n", (double)ants.galleryCalm); r += b;
    std::snprintf(b, sizeof b, "galleryRoom = " "%g" "\n", (double)ants.galleryRoom); r += b;
    std::snprintf(b, sizeof b, "shaftApart = " "%g" "\n", (double)ants.shaftApart); r += b;
    std::snprintf(b, sizeof b, "galleryFork = " "%g" "\n", (double)ants.galleryFork); r += b;
    std::snprintf(b, sizeof b, "galleryDown = " "%g" "\n", (double)ants.galleryDown); r += b;
    std::snprintf(b, sizeof b, "galleryNest = " "%g" "\n", (double)ants.galleryNest); r += b;
    std::snprintf(b, sizeof b, "galleryLoop = " "%g" "\n", (double)ants.galleryLoop); r += b;
    std::snprintf(b, sizeof b, "galleryUp = " "%g" "\n", (double)ants.galleryUp); r += b;
    std::snprintf(b, sizeof b, "entranceDemand = " "%g" "\n", (double)ants.entranceDemand); r += b;
    std::snprintf(b, sizeof b, "entranceApart = " "%g" "\n", (double)ants.entranceApart); r += b;
    std::snprintf(b, sizeof b, "deepCrowd = " "%g" "\n", (double)ants.deepCrowd); r += b;
    std::snprintf(b, sizeof b, "deepSlope = " "%g" "\n", (double)ants.deepSlope); r += b;
    std::snprintf(b, sizeof b, "nestSizeVaries = " "%g" "\n", (double)ants.nestSizeVaries); r += b;
    std::snprintf(b, sizeof b, "nestDoorsVary = " "%g" "\n", (double)ants.nestDoorsVary); r += b;
    std::snprintf(b, sizeof b, "chamberRadiusMin = " "%g" "\n", (double)ants.chamberRadiusMin); r += b;
    std::snprintf(b, sizeof b, "chamberRadiusMax = " "%g" "\n", (double)ants.chamberRadiusMax); r += b;
    std::snprintf(b, sizeof b, "chamberMain = " "%g" "\n", (double)ants.chamberMain); r += b;
    std::snprintf(b, sizeof b, "chamberHeight = " "%g" "\n", (double)ants.chamberHeight); r += b;
    std::snprintf(b, sizeof b, "shaftBook = " "%g" "\n", (double)ants.shaftBook); r += b;
    std::snprintf(b, sizeof b, "shaftHold = " "%g" "\n", (double)ants.shaftHold); r += b;
    std::snprintf(b, sizeof b, "branchHold = " "%g" "\n", (double)ants.branchHold); r += b;
    std::snprintf(b, sizeof b, "roomCrew = " "%g" "\n", (double)ants.roomCrew); r += b;
    std::snprintf(b, sizeof b, "chamberStart = " "%g" "\n", (double)ants.chamberStart); r += b;
    std::snprintf(b, sizeof b, "chamberSide = " "%g" "\n", (double)ants.chamberSide); r += b;
    std::snprintf(b, sizeof b, "chamberSpacing = " "%g" "\n", (double)ants.chamberSpacing); r += b;
    std::snprintf(b, sizeof b, "chamberLow = " "%g" "\n", (double)ants.chamberLow); r += b;
    std::snprintf(b, sizeof b, "chamberMinDepth = " "%g" "\n", (double)ants.chamberMinDepth); r += b;
    std::snprintf(b, sizeof b, "chamberChance = " "%g" "\n", (double)ants.chamberChance); r += b;
    std::snprintf(b, sizeof b, "corpseRipe = " "%g" "\n", (double)ants.corpseRipe); r += b;
    std::snprintf(b, sizeof b, "corpsePick = " "%g" "\n", (double)ants.corpsePick); r += b;
    std::snprintf(b, sizeof b, "middenMinDist = " "%g" "\n", (double)ants.middenMinDist); r += b;
    std::snprintf(b, sizeof b, "middenDrop = " "%g" "\n", (double)ants.middenDrop); r += b;
    std::snprintf(b, sizeof b, "middenBoost = " "%g" "\n", (double)ants.middenBoost); r += b;
    std::snprintf(b, sizeof b, "corpseDecay = " "%g" "\n", (double)ants.corpseDecay); r += b;
    std::snprintf(b, sizeof b, "tipChamberChance = " "%g" "\n", (double)ants.tipChamberChance); r += b;
    std::snprintf(b, sizeof b, "nicheChance = " "%g" "\n", (double)ants.nicheChance); r += b;
    std::snprintf(b, sizeof b, "chamberGap = " "%g" "\n", (double)ants.chamberGap); r += b;
    std::snprintf(b, sizeof b, "chamberReach = " "%g" "\n", (double)ants.chamberReach); r += b;
    std::snprintf(b, sizeof b, "nicheMinDepth = " "%g" "\n", (double)ants.nicheMinDepth); r += b;
    std::snprintf(b, sizeof b, "nicheFrom = " "%g" "\n", (double)ants.nicheFrom); r += b;
    std::snprintf(b, sizeof b, "chamberDig = " "%g" "\n", (double)ants.chamberDig); r += b;
    std::snprintf(b, sizeof b, "chamberBook = " "%d" "\n", ants.chamberBook); r += b;
    std::snprintf(b, sizeof b, "tunnelBook = " "%g" "\n", (double)ants.tunnelBook); r += b;
    std::snprintf(b, sizeof b, "restVolume = " "%g" "\n", (double)ants.restVolume); r += b;
    std::snprintf(b, sizeof b, "exitDig = " "%g" "\n", (double)ants.exitDig); r += b;
    std::snprintf(b, sizeof b, "exitDemand = " "%g" "\n", (double)ants.exitDemand); r += b;
    std::snprintf(b, sizeof b, "entranceDepth = " "%g" "\n", (double)ants.entranceDepth); r += b;
    std::snprintf(b, sizeof b, "entranceChance = " "%g" "\n", (double)ants.entranceChance); r += b;
    std::snprintf(b, sizeof b, "exitLength = " "%d" "\n", ants.exitLength); r += b;
    std::snprintf(b, sizeof b, "glassOpenness = " "%g" "\n", (double)ants.glassOpenness); r += b;
    std::snprintf(b, sizeof b, "forwardDig = " "%g" "\n", (double)ants.forwardDig); r += b;
    std::snprintf(b, sizeof b, "wallBoost = " "%g" "\n", (double)ants.wallBoost); r += b;
    std::snprintf(b, sizeof b, "dropChance = " "%g" "\n", (double)ants.dropChance); r += b;
    std::snprintf(b, sizeof b, "moundBoost = " "%g" "\n", (double)ants.moundBoost); r += b;
    std::snprintf(b, sizeof b, "dumpSide = " "%g" "\n", (double)ants.dumpSide); r += b;
    std::snprintf(b, sizeof b, "entranceAvoid = " "%g" "\n", (double)ants.entranceAvoid); r += b;
    std::snprintf(b, sizeof b, "entranceClear = " "%g" "\n", (double)ants.entranceClear); r += b;
    std::snprintf(b, sizeof b, "entranceWide = " "%g" "\n", (double)ants.entranceWide); r += b;
    std::snprintf(b, sizeof b, "clearDig = " "%g" "\n", (double)ants.clearDig); r += b;
    std::snprintf(b, sizeof b, "plugSmell = " "%g" "\n", (double)ants.plugSmell); r += b;
    std::snprintf(b, sizeof b, "maxCarryTime = " "%g" "\n", (double)ants.maxCarryTime); r += b;
    std::snprintf(b, sizeof b, "trappedDrop = " "%g" "\n", (double)ants.trappedDrop); r += b;
    std::snprintf(b, sizeof b, "minSurfaceSteps = " "%d" "\n", ants.minSurfaceSteps); r += b;
    std::snprintf(b, sizeof b, "persistence = " "%g" "\n", (double)ants.persistence); r += b;
    std::snprintf(b, sizeof b, "surfacePersistence = " "%g" "\n", (double)ants.surfacePersistence); r += b;
    std::snprintf(b, sizeof b, "upBias = " "%g" "\n", (double)ants.upBias); r += b;
    std::snprintf(b, sizeof b, "homeBias = " "%g" "\n", (double)ants.homeBias); r += b;
    std::snprintf(b, sizeof b, "homeStraight = " "%g" "\n", (double)ants.homeStraight); r += b;
    std::snprintf(b, sizeof b, "dumpStraight = " "%g" "\n", (double)ants.dumpStraight); r += b;
    std::snprintf(b, sizeof b, "downBias = " "%g" "\n", (double)ants.downBias); r += b;
    std::snprintf(b, sizeof b, "navigate = " "%g" "\n", (double)ants.navigate); r += b;
    std::snprintf(b, sizeof b, "restPause = " "%g" "\n", (double)ants.restPause); r += b;
    std::snprintf(b, sizeof b, "trailFollow = " "%g" "\n", (double)ants.trailFollow); r += b;
    std::snprintf(b, sizeof b, "digFollow = " "%g" "\n", (double)ants.digFollow); r += b;
    std::snprintf(b, sizeof b, "minClearance = " "%d" "\n", ants.minClearance); r += b;
    std::snprintf(b, sizeof b, "glassWalk = " "%g" "\n", (double)ants.glassWalk); r += b;
    std::snprintf(b, sizeof b, "nestVolumePerAnt = " "%g" "\n", (double)ants.nestVolumePerAnt); r += b;
    std::snprintf(b, sizeof b, "nestVolumeFade = " "%g" "\n", (double)ants.nestVolumeFade); r += b;
    std::snprintf(b, sizeof b, "nestWeek = " "%g" "\n", (double)ants.nestWeek); r += b;
    std::snprintf(b, sizeof b, "nestAgeGrow = " "%g" "\n", (double)ants.nestAgeGrow); r += b;
    std::snprintf(b, sizeof b, "nestVolumeMin = " "%g" "\n", (double)ants.nestVolumeMin); r += b;
    std::snprintf(b, sizeof b, "crowdAvoid = " "%g" "\n", (double)ants.crowdAvoid); r += b;
    std::snprintf(b, sizeof b, "crowding = " "%g" "\n", (double)ants.crowding); r += b;
    std::snprintf(b, sizeof b, "trailDeposit = " "%g" "\n", (double)ants.trailDeposit); r += b;
    std::snprintf(b, sizeof b, "digDeposit = " "%g" "\n", (double)ants.digDeposit); r += b;
    std::snprintf(b, sizeof b, "trailHalfLife = " "%g" "\n", (double)ants.trailHalfLife); r += b;
    std::snprintf(b, sizeof b, "digHalfLife = " "%g" "\n", (double)ants.digHalfLife); r += b;
    std::snprintf(b, sizeof b, "buildDeposit = " "%g" "\n", (double)ants.buildDeposit); r += b;
    std::snprintf(b, sizeof b, "buildLifetime = " "%g" "\n", (double)ants.buildLifetime); r += b;
    std::snprintf(b, sizeof b, "buildHeat = " "%g" "\n", (double)ants.buildHeat); r += b;
    std::snprintf(b, sizeof b, "buildBoost = " "%g" "\n", (double)ants.buildBoost); r += b;
    std::snprintf(b, sizeof b, "buildFollow = " "%g" "\n", (double)ants.buildFollow); r += b;
    r += "# MotionSettings\n";
    std::snprintf(b, sizeof b, "enabled = " "%s" "\n", motion.enabled ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "walkBout = " "%g" "\n", (double)motion.walkBout); r += b;
    std::snprintf(b, sizeof b, "stopTime = " "%g" "\n", (double)motion.stopTime); r += b;
    std::snprintf(b, sizeof b, "groomShare = " "%g" "\n", (double)motion.groomShare); r += b;
    std::snprintf(b, sizeof b, "groomTime = " "%g" "\n", (double)motion.groomTime); r += b;
    std::snprintf(b, sizeof b, "meetRate = " "%g" "\n", (double)motion.meetRate); r += b;
    std::snprintf(b, sizeof b, "meetTime = " "%g" "\n", (double)motion.meetTime); r += b;
    std::snprintf(b, sizeof b, "carryFocus = " "%g" "\n", (double)motion.carryFocus); r += b;
    std::snprintf(b, sizeof b, "restSlow = " "%g" "\n", (double)motion.restSlow); r += b;
    std::snprintf(b, sizeof b, "speedJitter = " "%g" "\n", (double)motion.speedJitter); r += b;
    std::snprintf(b, sizeof b, "rampTime = " "%g" "\n", (double)motion.rampTime); r += b;
    std::snprintf(b, sizeof b, "surfaceSpeed = " "%g" "\n", (double)motion.surfaceSpeed); r += b;
    std::snprintf(b, sizeof b, "nestSpeed = " "%g" "\n", (double)motion.nestSpeed); r += b;
    std::snprintf(b, sizeof b, "maxBoost = " "%g" "\n", (double)motion.maxBoost); r += b;
    std::snprintf(b, sizeof b, "keepThroughput = " "%s" "\n", motion.keepThroughput ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "tempSpeed = " "%s" "\n", motion.tempSpeed ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "tempQ10 = " "%g" "\n", (double)motion.tempQ10); r += b;
    std::snprintf(b, sizeof b, "tempRef = " "%g" "\n", (double)motion.tempRef); r += b;
    std::snprintf(b, sizeof b, "tempMin = " "%g" "\n", (double)motion.tempMin); r += b;
    std::snprintf(b, sizeof b, "tempMax = " "%g" "\n", (double)motion.tempMax); r += b;
    std::snprintf(b, sizeof b, "wallSpeed = " "%g" "\n", (double)motion.wallSpeed); r += b;
    std::snprintf(b, sizeof b, "slopeSpeed = " "%g" "\n", (double)motion.slopeSpeed); r += b;
    std::snprintf(b, sizeof b, "tapTime = " "%g" "\n", (double)motion.tapTime); r += b;
    std::snprintf(b, sizeof b, "traffic = " "%s" "\n", motion.traffic ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "laneAir = " "%g" "\n", (double)motion.laneAir); r += b;
    std::snprintf(b, sizeof b, "trafficAvoid = " "%g" "\n", (double)motion.trafficAvoid); r += b;
    std::snprintf(b, sizeof b, "trafficWall = " "%g" "\n", (double)motion.trafficWall); r += b;
    std::snprintf(b, sizeof b, "trafficWait = " "%g" "\n", (double)motion.trafficWait); r += b;
    std::snprintf(b, sizeof b, "trafficPush = " "%g" "\n", (double)motion.trafficPush); r += b;
    std::snprintf(b, sizeof b, "trafficPushWidth = " "%g" "\n", (double)motion.trafficPushWidth); r += b;
    std::snprintf(b, sizeof b, "trafficPushTime = " "%g" "\n", (double)motion.trafficPushTime); r += b;
    std::snprintf(b, sizeof b, "trafficPushNest = " "%g" "\n", (double)motion.trafficPushNest); r += b;
    std::snprintf(b, sizeof b, "meander = " "%g" "\n", (double)motion.meander); r += b;
    std::snprintf(b, sizeof b, "meanderWave = " "%g" "\n", (double)motion.meanderWave); r += b;
    std::snprintf(b, sizeof b, "wander = " "%g" "\n", (double)motion.wander); r += b;
    std::snprintf(b, sizeof b, "follow = " "%g" "\n", (double)motion.follow); r += b;
    std::snprintf(b, sizeof b, "strideBodyLengths = " "%g" "\n", (double)motion.strideBodyLengths); r += b;
    std::snprintf(b, sizeof b, "maxStepHz = " "%g" "\n", (double)motion.maxStepHz); r += b;
    std::snprintf(b, sizeof b, "antennaHz = " "%g" "\n", (double)motion.antennaHz); r += b;
    std::snprintf(b, sizeof b, "antennaSearchHz = " "%g" "\n", (double)motion.antennaSearchHz); r += b;
    std::snprintf(b, sizeof b, "bodyPush = " "%g" "\n", (double)motion.bodyPush); r += b;
    std::snprintf(b, sizeof b, "detailDistance = " "%g" "\n", (double)motion.detailDistance); r += b;
    std::snprintf(b, sizeof b, "maxDetailed = " "%d" "\n", motion.maxDetailed); r += b;
    std::snprintf(b, sizeof b, "collideIterations = " "%d" "\n", motion.collideIterations); r += b;
    std::snprintf(b, sizeof b, "collideSoft = " "%g" "\n", (double)motion.collideSoft); r += b;
    r += "# FoodSettings\n";
    std::snprintf(b, sizeof b, "cropCapacity = " "%g" "\n", (double)motion.food.cropCapacity); r += b;
    std::snprintf(b, sizeof b, "drinkRate = " "%g" "\n", (double)motion.food.drinkRate); r += b;
    std::snprintf(b, sizeof b, "shareRate = " "%g" "\n", (double)motion.food.shareRate); r += b;
    std::snprintf(b, sizeof b, "minShareTime = " "%g" "\n", (double)motion.food.minShareTime); r += b;
    std::snprintf(b, sizeof b, "hungerTime = " "%g" "\n", (double)motion.food.hungerTime); r += b;
    std::snprintf(b, sizeof b, "queenHungerTime = " "%g" "\n", (double)motion.food.queenHungerTime); r += b;
    std::snprintf(b, sizeof b, "digestRate = " "%g" "\n", (double)motion.food.digestRate); r += b;
    std::snprintf(b, sizeof b, "ownNeed = " "%g" "\n", (double)motion.food.ownNeed); r += b;
    std::snprintf(b, sizeof b, "begThreshold = " "%g" "\n", (double)motion.food.begThreshold); r += b;
    std::snprintf(b, sizeof b, "solicitRate = " "%g" "\n", (double)motion.food.solicitRate); r += b;
    std::snprintf(b, sizeof b, "giveFed = " "%g" "\n", (double)motion.food.giveFed); r += b;
    std::snprintf(b, sizeof b, "giveSpread = " "%g" "\n", (double)motion.food.giveSpread); r += b;
    std::snprintf(b, sizeof b, "begFed = " "%g" "\n", (double)motion.food.begFed); r += b;
    std::snprintf(b, sizeof b, "giveEase = " "%g" "\n", (double)motion.food.giveEase); r += b;
    std::snprintf(b, sizeof b, "giveKeep = " "%g" "\n", (double)motion.food.giveKeep); r += b;
    std::snprintf(b, sizeof b, "giveStarved = " "%g" "\n", (double)motion.food.giveStarved); r += b;
    std::snprintf(b, sizeof b, "larvaHungerTime = " "%g" "\n", (double)motion.food.larvaHungerTime); r += b;
    std::snprintf(b, sizeof b, "larvaMeal = " "%g" "\n", (double)motion.food.larvaMeal); r += b;
    std::snprintf(b, sizeof b, "larvaNeed = " "%g" "\n", (double)motion.food.larvaNeed); r += b;
    std::snprintf(b, sizeof b, "larvaFeedTime = " "%g" "\n", (double)motion.food.larvaFeedTime); r += b;
    std::snprintf(b, sizeof b, "larvaFeedRate = " "%g" "\n", (double)motion.food.larvaFeedRate); r += b;
    std::snprintf(b, sizeof b, "starveSlow = " "%g" "\n", (double)motion.food.starveSlow); r += b;
    std::snprintf(b, sizeof b, "sourceX = " "%g" "\n", (double)motion.food.sourceX); r += b;
    std::snprintf(b, sizeof b, "sourceZ = " "%g" "\n", (double)motion.food.sourceZ); r += b;
    std::snprintf(b, sizeof b, "sourceVolume = " "%g" "\n", (double)motion.food.sourceVolume); r += b;
    std::snprintf(b, sizeof b, "refillTime = " "%g" "\n", (double)motion.food.refillTime); r += b;
    std::snprintf(b, sizeof b, "sourceRadius = " "%g" "\n", (double)motion.food.sourceRadius); r += b;
    std::snprintf(b, sizeof b, "allogroomRate = " "%g" "\n", (double)motion.food.allogroomRate); r += b;
    std::snprintf(b, sizeof b, "allogroomTime = " "%g" "\n", (double)motion.food.allogroomTime); r += b;
    std::snprintf(b, sizeof b, "allogroomSpread = " "%g" "\n", (double)motion.food.allogroomSpread); r += b;
    std::snprintf(b, sizeof b, "allogroomMax = " "%g" "\n", (double)motion.food.allogroomMax); r += b;
    std::snprintf(b, sizeof b, "contactCells = " "%g" "\n", (double)motion.food.contactCells); r += b;
    std::snprintf(b, sizeof b, "bioOn = " "%s" "\n", motion.food.bioOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "cropMax = " "%g" "\n", (double)motion.food.cropMax); r += b;
    std::snprintf(b, sizeof b, "refVolume = " "%g" "\n", (double)motion.food.refVolume); r += b;
    std::snprintf(b, sizeof b, "sugarEnergy = " "%g" "\n", (double)motion.food.sugarEnergy); r += b;
    std::snprintf(b, sizeof b, "restPower = " "%g" "\n", (double)motion.food.restPower); r += b;
    std::snprintf(b, sizeof b, "walkFactor = " "%g" "\n", (double)motion.food.walkFactor); r += b;
    std::snprintf(b, sizeof b, "walkDuty = " "%g" "\n", (double)motion.food.walkDuty); r += b;
    std::snprintf(b, sizeof b, "metabQ10 = " "%g" "\n", (double)motion.food.metabQ10); r += b;
    std::snprintf(b, sizeof b, "emptyThrottle = " "%g" "\n", (double)motion.food.emptyThrottle); r += b;
    std::snprintf(b, sizeof b, "fatInside = " "%g" "\n", (double)motion.food.fatInside); r += b;
    std::snprintf(b, sizeof b, "fatForager = " "%g" "\n", (double)motion.food.fatForager); r += b;
    std::snprintf(b, sizeof b, "fatShed = " "%g" "\n", (double)motion.food.fatShed); r += b;
    std::snprintf(b, sizeof b, "fatOldAge = " "%g" "\n", (double)motion.food.fatOldAge); r += b;
    std::snprintf(b, sizeof b, "proteinEnergy = " "%g" "\n", (double)motion.food.proteinEnergy); r += b;
    std::snprintf(b, sizeof b, "waterQ10 = " "%g" "\n", (double)motion.food.waterQ10); r += b;
    std::snprintf(b, sizeof b, "soilWetHum = " "%g" "\n", (double)motion.food.soilWetHum); r += b;
    std::snprintf(b, sizeof b, "soilDrink = " "%g" "\n", (double)motion.food.soilDrink); r += b;
    std::snprintf(b, sizeof b, "soilDrinkTo = " "%g" "\n", (double)motion.food.soilDrinkTo); r += b;
    std::snprintf(b, sizeof b, "insideTrips = " "%g" "\n", (double)motion.food.insideTrips); r += b;
    std::snprintf(b, sizeof b, "waterLoad = " "%g" "\n", (double)motion.food.waterLoad); r += b;
    std::snprintf(b, sizeof b, "fatGain = " "%g" "\n", (double)motion.food.fatGain); r += b;
    std::snprintf(b, sizeof b, "dryDays = " "%g" "\n", (double)motion.food.dryDays); r += b;
    std::snprintf(b, sizeof b, "nestDays = " "%g" "\n", (double)motion.food.nestDays); r += b;
    std::snprintf(b, sizeof b, "airDry = " "%g" "\n", (double)motion.food.airDry); r += b;
    std::snprintf(b, sizeof b, "airHumid = " "%g" "\n", (double)motion.food.airHumid); r += b;
    std::snprintf(b, sizeof b, "waterPerUl = " "%g" "\n", (double)motion.food.waterPerUl); r += b;
    std::snprintf(b, sizeof b, "cropDrink = " "%g" "\n", (double)motion.food.cropDrink); r += b;
    std::snprintf(b, sizeof b, "preyLoad = " "%g" "\n", (double)motion.food.preyLoad); r += b;
    std::snprintf(b, sizeof b, "preyTime = " "%g" "\n", (double)motion.food.preyTime); r += b;
    std::snprintf(b, sizeof b, "preyChew = " "%g" "\n", (double)motion.food.preyChew); r += b;
    std::snprintf(b, sizeof b, "bigPreyTime = " "%g" "\n", (double)motion.food.bigPreyTime); r += b;
    std::snprintf(b, sizeof b, "larvaDays = " "%g" "\n", (double)motion.food.larvaDays); r += b;
    std::snprintf(b, sizeof b, "larvaProtein = " "%g" "\n", (double)motion.food.larvaProtein); r += b;
    std::snprintf(b, sizeof b, "larvaBite = " "%g" "\n", (double)motion.food.larvaBite); r += b;
    std::snprintf(b, sizeof b, "larvaSugarShare = " "%g" "\n", (double)motion.food.larvaSugarShare); r += b;
    std::snprintf(b, sizeof b, "larvaSip = " "%g" "\n", (double)motion.food.larvaSip); r += b;
    std::snprintf(b, sizeof b, "queenLickRate = " "%g" "\n", (double)motion.food.queenLickRate); r += b;
    std::snprintf(b, sizeof b, "lickTime = " "%g" "\n", (double)motion.food.lickTime); r += b;
    std::snprintf(b, sizeof b, "larvaFeedBio = " "%g" "\n", (double)motion.food.larvaFeedBio); r += b;
    std::snprintf(b, sizeof b, "queenProteinFull = " "%g" "\n", (double)motion.food.queenProteinFull); r += b;
    std::snprintf(b, sizeof b, "queenFoundingUse = " "%g" "\n", (double)motion.food.queenFoundingUse); r += b;
    std::snprintf(b, sizeof b, "queenProteinUse = " "%g" "\n", (double)motion.food.queenProteinUse); r += b;
    std::snprintf(b, sizeof b, "pupaFluidFrom = " "%g" "\n", (double)motion.food.pupaFluidFrom); r += b;
    std::snprintf(b, sizeof b, "pupaFluid = " "%g" "\n", (double)motion.food.pupaFluid); r += b;
    std::snprintf(b, sizeof b, "pupaFluidProtein = " "%g" "\n", (double)motion.food.pupaFluidProtein); r += b;
    std::snprintf(b, sizeof b, "pupaFluidRate = " "%g" "\n", (double)motion.food.pupaFluidRate); r += b;
    r += "# ColonySettings\n";
    std::snprintf(b, sizeof b, "timeLapse = " "%g" "\n", (double)ants.colony.timeLapse); r += b;
    std::snprintf(b, sizeof b, "bookFrom = " "%g" "\n", (double)ants.colony.bookFrom); r += b;
    std::snprintf(b, sizeof b, "startWorkerAgeMin = " "%g" "\n", (double)ants.colony.startWorkerAgeMin); r += b;
    std::snprintf(b, sizeof b, "startWorkerAgeMax = " "%g" "\n", (double)ants.colony.startWorkerAgeMax); r += b;
    r += "# HabitatSettings\n";
    std::snprintf(b, sizeof b, "habitatOn = " "%s" "\n", ants.habitat.habitatOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "decoOn = " "%s" "\n", ants.habitat.decoOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "streamOn = " "%s" "\n", ants.habitat.streamOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "streamSlip = " "%g" "\n", (double)ants.habitat.streamSlip); r += b;
    std::snprintf(b, sizeof b, "streamPaddle = " "%g" "\n", (double)ants.habitat.streamPaddle); r += b;
    std::snprintf(b, sizeof b, "streamHome = " "%g" "\n", (double)ants.habitat.streamHome); r += b;
    std::snprintf(b, sizeof b, "biotope = " "%s" "\n", ants.habitat.biotope ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "endless = " "%s" "\n", ants.habitat.endless ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "nestX = " "%g" "\n", (double)ants.habitat.nestX); r += b;
    std::snprintf(b, sizeof b, "nestZ = " "%g" "\n", (double)ants.habitat.nestZ); r += b;
    std::snprintf(b, sizeof b, "nestDepth = " "%d" "\n", ants.habitat.nestDepth); r += b;
    std::snprintf(b, sizeof b, "startHollow = " "%d" "\n", ants.habitat.startHollow); r += b;
    std::snprintf(b, sizeof b, "sugarX = " "%g" "\n", (double)ants.habitat.sugarX); r += b;
    std::snprintf(b, sizeof b, "sugarZ = " "%g" "\n", (double)ants.habitat.sugarZ); r += b;
    std::snprintf(b, sizeof b, "proteinX = " "%g" "\n", (double)ants.habitat.proteinX); r += b;
    std::snprintf(b, sizeof b, "proteinZ = " "%g" "\n", (double)ants.habitat.proteinZ); r += b;
    std::snprintf(b, sizeof b, "waterX = " "%g" "\n", (double)ants.habitat.waterX); r += b;
    std::snprintf(b, sizeof b, "waterZ = " "%g" "\n", (double)ants.habitat.waterZ); r += b;
    std::snprintf(b, sizeof b, "plantX = " "%g" "\n", (double)ants.habitat.plantX); r += b;
    std::snprintf(b, sizeof b, "plantZ = " "%g" "\n", (double)ants.habitat.plantZ); r += b;
    std::snprintf(b, sizeof b, "lampX = " "%g" "\n", (double)ants.habitat.lampX); r += b;
    std::snprintf(b, sizeof b, "lampZ = " "%g" "\n", (double)ants.habitat.lampZ); r += b;
    std::snprintf(b, sizeof b, "wetX = " "%g" "\n", (double)ants.habitat.wetX); r += b;
    std::snprintf(b, sizeof b, "wetZ = " "%g" "\n", (double)ants.habitat.wetZ); r += b;
    std::snprintf(b, sizeof b, "wetLevel = " "%g" "\n", (double)ants.habitat.wetLevel); r += b;
    std::snprintf(b, sizeof b, "wetDepth = " "%d" "\n", ants.habitat.wetDepth); r += b;
    std::snprintf(b, sizeof b, "wetUpper = " "%g" "\n", (double)ants.habitat.wetUpper); r += b;
    std::snprintf(b, sizeof b, "middenX = " "%g" "\n", (double)ants.habitat.middenX); r += b;
    std::snprintf(b, sizeof b, "middenZ = " "%g" "\n", (double)ants.habitat.middenZ); r += b;
    std::snprintf(b, sizeof b, "treatTime = " "%g" "\n", (double)ants.habitat.treatTime); r += b;
    std::snprintf(b, sizeof b, "treatEvery = " "%g" "\n", (double)ants.habitat.treatEvery); r += b;
    std::snprintf(b, sizeof b, "treatMolar = " "%g" "\n", (double)ants.habitat.treatMolar); r += b;
    std::snprintf(b, sizeof b, "sugarMolar = " "%g" "\n", (double)ants.habitat.sugarMolar); r += b;
    std::snprintf(b, sizeof b, "sugarVolume = " "%g" "\n", (double)ants.habitat.sugarVolume); r += b;
    std::snprintf(b, sizeof b, "waterVolume = " "%g" "\n", (double)ants.habitat.waterVolume); r += b;
    std::snprintf(b, sizeof b, "preyCount = " "%d" "\n", ants.habitat.preyCount); r += b;
    std::snprintf(b, sizeof b, "preyTeam = " "%g" "\n", (double)ants.habitat.preyTeam); r += b;
    std::snprintf(b, sizeof b, "preyTough = " "%g" "\n", (double)ants.habitat.preyTough); r += b;
    std::snprintf(b, sizeof b, "preyFight = " "%g" "\n", (double)ants.habitat.preyFight); r += b;
    std::snprintf(b, sizeof b, "preyWeak = " "%g" "\n", (double)ants.habitat.preyWeak); r += b;
    std::snprintf(b, sizeof b, "sugar2On = " "%s" "\n", ants.habitat.sugar2On ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "sugar2X = " "%g" "\n", (double)ants.habitat.sugar2X); r += b;
    std::snprintf(b, sizeof b, "sugar2Z = " "%g" "\n", (double)ants.habitat.sugar2Z); r += b;
    std::snprintf(b, sizeof b, "sugar2Molar = " "%g" "\n", (double)ants.habitat.sugar2Molar); r += b;
    std::snprintf(b, sizeof b, "lightHours = " "%g" "\n", (double)ants.habitat.lightHours); r += b;
    std::snprintf(b, sizeof b, "roomTemp = " "%g" "\n", (double)ants.habitat.roomTemp); r += b;
    std::snprintf(b, sizeof b, "roomSwing = " "%g" "\n", (double)ants.habitat.roomSwing); r += b;
    std::snprintf(b, sizeof b, "heatTemp = " "%g" "\n", (double)ants.habitat.heatTemp); r += b;
    std::snprintf(b, sizeof b, "heatMat = " "%s" "\n", ants.habitat.heatMat ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "matContact = " "%g" "\n", (double)ants.habitat.matContact); r += b;
    std::snprintf(b, sizeof b, "matBottom = " "%g" "\n", (double)ants.habitat.matBottom); r += b;
    std::snprintf(b, sizeof b, "matTop = " "%g" "\n", (double)ants.habitat.matTop); r += b;
    std::snprintf(b, sizeof b, "lampRadius = " "%g" "\n", (double)ants.habitat.lampRadius); r += b;
    std::snprintf(b, sizeof b, "airHumidity = " "%g" "\n", (double)ants.habitat.airHumidity); r += b;
    std::snprintf(b, sizeof b, "pupaDryFrom = " "%g" "\n", (double)ants.habitat.pupaDryFrom); r += b;
    std::snprintf(b, sizeof b, "broodDry = " "%g" "\n", (double)ants.habitat.broodDry); r += b;
    std::snprintf(b, sizeof b, "aphidStart = " "%d" "\n", ants.habitat.aphidStart); r += b;
    std::snprintf(b, sizeof b, "aphidMax = " "%d" "\n", ants.habitat.aphidMax); r += b;
    std::snprintf(b, sizeof b, "aphidMin = " "%d" "\n", ants.habitat.aphidMin); r += b;
    std::snprintf(b, sizeof b, "honeydewPerDay = " "%g" "\n", (double)ants.habitat.honeydewPerDay); r += b;
    std::snprintf(b, sizeof b, "honeydewDrop = " "%g" "\n", (double)ants.habitat.honeydewDrop); r += b;
    std::snprintf(b, sizeof b, "honeydewMolar = " "%g" "\n", (double)ants.habitat.honeydewMolar); r += b;
    std::snprintf(b, sizeof b, "aphidDoubling = " "%g" "\n", (double)ants.habitat.aphidDoubling); r += b;
    std::snprintf(b, sizeof b, "aphidLoss = " "%g" "\n", (double)ants.habitat.aphidLoss); r += b;
    std::snprintf(b, sizeof b, "aphidCareTime = " "%g" "\n", (double)ants.habitat.aphidCareTime); r += b;
    std::snprintf(b, sizeof b, "aphidEat = " "%g" "\n", (double)ants.habitat.aphidEat); r += b;
    std::snprintf(b, sizeof b, "aphidEatSugar = " "%g" "\n", (double)ants.habitat.aphidEatSugar); r += b;
    std::snprintf(b, sizeof b, "aphidLarvaBrake = " "%g" "\n", (double)ants.habitat.aphidLarvaBrake); r += b;
    std::snprintf(b, sizeof b, "aphidGuards = " "%d" "\n", ants.habitat.aphidGuards); r += b;
    std::snprintf(b, sizeof b, "aphidGuardTime = " "%g" "\n", (double)ants.habitat.aphidGuardTime); r += b;
    std::snprintf(b, sizeof b, "aphidLoyal = " "%g" "\n", (double)ants.habitat.aphidLoyal); r += b;
    std::snprintf(b, sizeof b, "mantleOn = " "%s" "\n", ants.habitat.mantleOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "mantleHeight = " "%d" "\n", ants.habitat.mantleHeight); r += b;
    std::snprintf(b, sizeof b, "mantleRadius = " "%g" "\n", (double)ants.habitat.mantleRadius); r += b;
    std::snprintf(b, sizeof b, "mantleRate = " "%g" "\n", (double)ants.habitat.mantleRate); r += b;
    std::snprintf(b, sizeof b, "beetleOn = " "%s" "\n", ants.habitat.beetleOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "beetlePerDay = " "%g" "\n", (double)ants.habitat.beetlePerDay); r += b;
    std::snprintf(b, sizeof b, "beetleGap = " "%g" "\n", (double)ants.habitat.beetleGap); r += b;
    std::snprintf(b, sizeof b, "beetleStay = " "%g" "\n", (double)ants.habitat.beetleStay); r += b;
    std::snprintf(b, sizeof b, "beetleEatTime = " "%g" "\n", (double)ants.habitat.beetleEatTime); r += b;
    std::snprintf(b, sizeof b, "beetleAttack = " "%g" "\n", (double)ants.habitat.beetleAttack); r += b;
    std::snprintf(b, sizeof b, "beetleBout = " "%g" "\n", (double)ants.habitat.beetleBout); r += b;
    std::snprintf(b, sizeof b, "beetleBoutDev = " "%g" "\n", (double)ants.habitat.beetleBoutDev); r += b;
    std::snprintf(b, sizeof b, "beetleAttackers = " "%d" "\n", ants.habitat.beetleAttackers); r += b;
    std::snprintf(b, sizeof b, "aphidProtein = " "%g" "\n", (double)ants.habitat.aphidProtein); r += b;
    r += "# ForagingSettings\n";
    std::snprintf(b, sizeof b, "foragingOn = " "%s" "\n", ants.foraging.foragingOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "trailLife = " "%g" "\n", (double)ants.foraging.trailLife); r += b;
    std::snprintf(b, sizeof b, "trailLongLife = " "%g" "\n", (double)ants.foraging.trailLongLife); r += b;
    std::snprintf(b, sizeof b, "trailLongShare = " "%g" "\n", (double)ants.foraging.trailLongShare); r += b;
    std::snprintf(b, sizeof b, "trailHeat = " "%g" "\n", (double)ants.foraging.trailHeat); r += b;
    std::snprintf(b, sizeof b, "trailDry = " "%g" "\n", (double)ants.foraging.trailDry); r += b;
    std::snprintf(b, sizeof b, "forkK = " "%g" "\n", (double)ants.foraging.forkK); r += b;
    std::snprintf(b, sizeof b, "trailHalf = " "%g" "\n", (double)ants.foraging.trailHalf); r += b;
    std::snprintf(b, sizeof b, "noticeTrail = " "%g" "\n", (double)ants.foraging.noticeTrail); r += b;
    std::snprintf(b, sizeof b, "searchFollow = " "%g" "\n", (double)ants.foraging.searchFollow); r += b;
    std::snprintf(b, sizeof b, "naiveCap = " "%g" "\n", (double)ants.foraging.naiveCap); r += b;
    std::snprintf(b, sizeof b, "strongFollow = " "%g" "\n", (double)ants.foraging.strongFollow); r += b;
    std::snprintf(b, sizeof b, "trailStrong = " "%g" "\n", (double)ants.foraging.trailStrong); r += b;
    std::snprintf(b, sizeof b, "exciteFollow = " "%g" "\n", (double)ants.foraging.exciteFollow); r += b;
    std::snprintf(b, sizeof b, "exciteHalf = " "%g" "\n", (double)ants.foraging.exciteHalf); r += b;
    std::snprintf(b, sizeof b, "uTurn = " "%g" "\n", (double)ants.foraging.uTurn); r += b;
    std::snprintf(b, sizeof b, "trailPull = " "%g" "\n", (double)ants.foraging.trailPull); r += b;
    std::snprintf(b, sizeof b, "memory1 = " "%g" "\n", (double)ants.foraging.memory1); r += b;
    std::snprintf(b, sizeof b, "memory3 = " "%g" "\n", (double)ants.foraging.memory3); r += b;
    std::snprintf(b, sizeof b, "returnPoor = " "%g" "\n", (double)ants.foraging.returnPoor); r += b;
    std::snprintf(b, sizeof b, "followDark = " "%g" "\n", (double)ants.foraging.followDark); r += b;
    std::snprintf(b, sizeof b, "avoidBusy = " "%g" "\n", (double)ants.foraging.avoidBusy); r += b;
    std::snprintf(b, sizeof b, "learnDark = " "%g" "\n", (double)ants.foraging.learnDark); r += b;
    std::snprintf(b, sizeof b, "homeSpeed = " "%g" "\n", (double)ants.foraging.homeSpeed); r += b;
    std::snprintf(b, sizeof b, "turnAway = " "%g" "\n", (double)ants.foraging.turnAway); r += b;
    std::snprintf(b, sizeof b, "turnBack = " "%g" "\n", (double)ants.foraging.turnBack); r += b;
    std::snprintf(b, sizeof b, "memorySpeed = " "%g" "\n", (double)ants.foraging.memorySpeed); r += b;
    std::snprintf(b, sizeof b, "layChance = " "%g" "\n", (double)ants.foraging.layChance); r += b;
    std::snprintf(b, sizeof b, "spurn = " "%g" "\n", (double)ants.foraging.spurn); r += b;
    std::snprintf(b, sizeof b, "layPoor = " "%g" "\n", (double)ants.foraging.layPoor); r += b;
    std::snprintf(b, sizeof b, "layProtein = " "%g" "\n", (double)ants.foraging.layProtein); r += b;
    std::snprintf(b, sizeof b, "layOnTrail = " "%g" "\n", (double)ants.foraging.layOnTrail); r += b;
    std::snprintf(b, sizeof b, "layRepeat = " "%g" "\n", (double)ants.foraging.layRepeat); r += b;
    std::snprintf(b, sizeof b, "layRecruited = " "%g" "\n", (double)ants.foraging.layRecruited); r += b;
    std::snprintf(b, sizeof b, "layWeaker = " "%g" "\n", (double)ants.foraging.layWeaker); r += b;
    std::snprintf(b, sizeof b, "layDark = " "%g" "\n", (double)ants.foraging.layDark); r += b;
    std::snprintf(b, sizeof b, "crowdHalf = " "%g" "\n", (double)ants.foraging.crowdHalf); r += b;
    std::snprintf(b, sizeof b, "homeSaturation = " "%g" "\n", (double)ants.foraging.homeSaturation); r += b;
    std::snprintf(b, sizeof b, "seekWater = " "%s" "\n", ants.foraging.seekWater ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "layProteinNeed = " "%g" "\n", (double)ants.foraging.layProteinNeed); r += b;
    std::snprintf(b, sizeof b, "leanFat = " "%g" "\n", (double)ants.foraging.leanFat); r += b;
    std::snprintf(b, sizeof b, "leanDays = " "%g" "\n", (double)ants.foraging.leanDays); r += b;
    std::snprintf(b, sizeof b, "seekProtein = " "%s" "\n", ants.foraging.seekProtein ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "seekAphids = " "%s" "\n", ants.foraging.seekAphids ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "fetchWater = " "%s" "\n", ants.foraging.fetchWater ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "broodHumid = " "%g" "\n", (double)ants.foraging.broodHumid); r += b;
    std::snprintf(b, sizeof b, "broodWater = " "%g" "\n", (double)ants.foraging.broodWater); r += b;
    std::snprintf(b, sizeof b, "thirst = " "%g" "\n", (double)ants.foraging.thirst); r += b;
    std::snprintf(b, sizeof b, "proteinShare = " "%g" "\n", (double)ants.foraging.proteinShare); r += b;
    std::snprintf(b, sizeof b, "kindLoyal = " "%g" "\n", (double)ants.foraging.kindLoyal); r += b;
    std::snprintf(b, sizeof b, "proteinStock = " "%g" "\n", (double)ants.foraging.proteinStock); r += b;
    std::snprintf(b, sizeof b, "proteinMemory = " "%g" "\n", (double)ants.foraging.proteinMemory); r += b;
    std::snprintf(b, sizeof b, "bigPrey = " "%s" "\n", ants.foraging.bigPrey ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "callPrey = " "%g" "\n", (double)ants.foraging.callPrey); r += b;
    std::snprintf(b, sizeof b, "aphidWait = " "%g" "\n", (double)ants.foraging.aphidWait); r += b;
    std::snprintf(b, sizeof b, "openSpeed = " "%g" "\n", (double)ants.foraging.openSpeed); r += b;
    std::snprintf(b, sizeof b, "searchPull = " "%g" "\n", (double)ants.foraging.searchPull); r += b;
    std::snprintf(b, sizeof b, "callGroup = " "%g" "\n", (double)ants.foraging.callGroup); r += b;
    std::snprintf(b, sizeof b, "callRange = " "%g" "\n", (double)ants.foraging.callRange); r += b;
    std::snprintf(b, sizeof b, "layBigPrey = " "%g" "\n", (double)ants.foraging.layBigPrey); r += b;
    std::snprintf(b, sizeof b, "callCrowd = " "%g" "\n", (double)ants.foraging.callCrowd); r += b;
    std::snprintf(b, sizeof b, "treatGroup = " "%g" "\n", (double)ants.foraging.treatGroup); r += b;
    std::snprintf(b, sizeof b, "treatShare = " "%g" "\n", (double)ants.foraging.treatShare); r += b;
    std::snprintf(b, sizeof b, "vainHunt = " "%g" "\n", (double)ants.foraging.vainHunt); r += b;
    std::snprintf(b, sizeof b, "proteinRefuse = " "%g" "\n", (double)ants.foraging.proteinRefuse); r += b;
    std::snprintf(b, sizeof b, "startRate = " "%g" "\n", (double)ants.foraging.startRate); r += b;
    std::snprintf(b, sizeof b, "goAgain = " "%g" "\n", (double)ants.foraging.goAgain); r += b;
    std::snprintf(b, sizeof b, "knownSated = " "%g" "\n", (double)ants.foraging.knownSated); r += b;
    std::snprintf(b, sizeof b, "knownRate = " "%g" "\n", (double)ants.foraging.knownRate); r += b;
    std::snprintf(b, sizeof b, "noviceTrips = " "%g" "\n", (double)ants.foraging.noviceTrips); r += b;
    std::snprintf(b, sizeof b, "noviceRate = " "%g" "\n", (double)ants.foraging.noviceRate); r += b;
    std::snprintf(b, sizeof b, "noviceQuota = " "%g" "\n", (double)ants.foraging.noviceQuota); r += b;
    std::snprintf(b, sizeof b, "noviceStill = " "%g" "\n", (double)ants.foraging.noviceStill); r += b;
    std::snprintf(b, sizeof b, "exciteTime = " "%g" "\n", (double)ants.foraging.exciteTime); r += b;
    std::snprintf(b, sizeof b, "exciteRange = " "%g" "\n", (double)ants.foraging.exciteRange); r += b;
    std::snprintf(b, sizeof b, "waitHunger = " "%g" "\n", (double)ants.foraging.waitHunger); r += b;
    std::snprintf(b, sizeof b, "nightStart = " "%g" "\n", (double)ants.foraging.nightStart); r += b;
    std::snprintf(b, sizeof b, "unrestScout = " "%g" "\n", (double)ants.foraging.unrestScout); r += b;
    std::snprintf(b, sizeof b, "unrestSearch = " "%g" "\n", (double)ants.foraging.unrestSearch); r += b;
    std::snprintf(b, sizeof b, "scoutTime = " "%g" "\n", (double)ants.foraging.scoutTime); r += b;
    std::snprintf(b, sizeof b, "smellFood = " "%g" "\n", (double)ants.foraging.smellFood); r += b;
    std::snprintf(b, sizeof b, "sensePrey = " "%g" "\n", (double)ants.foraging.sensePrey); r += b;
    std::snprintf(b, sizeof b, "detourAfter = " "%d" "\n", ants.foraging.detourAfter); r += b;
    std::snprintf(b, sizeof b, "detourSteps = " "%d" "\n", ants.foraging.detourSteps); r += b;
    std::snprintf(b, sizeof b, "smellWater = " "%g" "\n", (double)ants.foraging.smellWater); r += b;
    std::snprintf(b, sizeof b, "tubeSense = " "%g" "\n", (double)ants.foraging.tubeSense); r += b;
    std::snprintf(b, sizeof b, "tubeCurious = " "%g" "\n", (double)ants.foraging.tubeCurious); r += b;
    std::snprintf(b, sizeof b, "coldStop = " "%g" "\n", (double)ants.foraging.coldStop); r += b;
    std::snprintf(b, sizeof b, "hotStop = " "%g" "\n", (double)ants.foraging.hotStop); r += b;
    r += "# YearSettings\n";
    std::snprintf(b, sizeof b, "yearOn = " "%s" "\n", ants.year.yearOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "startStage = " "%d" "\n", ants.year.startStage); r += b;
    std::snprintf(b, sizeof b, "startSkipDays = " "%g" "\n", (double)ants.year.startSkipDays); r += b;
    std::snprintf(b, sizeof b, "tubeDays = " "%g" "\n", (double)ants.year.tubeDays); r += b;
    std::snprintf(b, sizeof b, "startLarvae = " "%d" "\n", ants.year.startLarvae); r += b;
    std::snprintf(b, sizeof b, "founders = " "%d" "\n", ants.year.founders); r += b;
    std::snprintf(b, sizeof b, "nestGrows = " "%s" "\n", ants.year.nestGrows ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "colonyCanDie = " "%s" "\n", ants.year.colonyCanDie ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "devZero = " "%g" "\n", (double)ants.year.devZero); r += b;
    std::snprintf(b, sizeof b, "devMax = " "%g" "\n", (double)ants.year.devMax); r += b;
    std::snprintf(b, sizeof b, "eggDegreeDays = " "%g" "\n", (double)ants.year.eggDegreeDays); r += b;
    std::snprintf(b, sizeof b, "larvaDegreeDays = " "%g" "\n", (double)ants.year.larvaDegreeDays); r += b;
    std::snprintf(b, sizeof b, "pupaDegreeDays = " "%g" "\n", (double)ants.year.pupaDegreeDays); r += b;
    std::snprintf(b, sizeof b, "broodSurvival = " "%g" "\n", (double)ants.year.broodSurvival); r += b;
    std::snprintf(b, sizeof b, "larvaePerWorker = " "%g" "\n", (double)ants.year.larvaePerWorker); r += b;
    std::snprintf(b, sizeof b, "layBase = " "%g" "\n", (double)ants.year.layBase); r += b;
    std::snprintf(b, sizeof b, "layPer100 = " "%g" "\n", (double)ants.year.layPer100); r += b;
    std::snprintf(b, sizeof b, "layMax = " "%g" "\n", (double)ants.year.layMax); r += b;
    std::snprintf(b, sizeof b, "layRampYears = " "%g" "\n", (double)ants.year.layRampYears); r += b;
    std::snprintf(b, sizeof b, "layMinTemp = " "%g" "\n", (double)ants.year.layMinTemp); r += b;
    std::snprintf(b, sizeof b, "foundingBrood = " "%g" "\n", (double)ants.year.foundingBrood); r += b;
    std::snprintf(b, sizeof b, "foundingLay = " "%g" "\n", (double)ants.year.foundingLay); r += b;
    std::snprintf(b, sizeof b, "firstEggDays = " "%g" "\n", (double)ants.year.firstEggDays); r += b;
    std::snprintf(b, sizeof b, "queenReserve = " "%g" "\n", (double)ants.year.queenReserve); r += b;
    std::snprintf(b, sizeof b, "reserveSpread = " "%g" "\n", (double)ants.year.reserveSpread); r += b;
    std::snprintf(b, sizeof b, "naniticCost = " "%g" "\n", (double)ants.year.naniticCost); r += b;
    std::snprintf(b, sizeof b, "starvedEaten = " "%g" "\n", (double)ants.year.starvedEaten); r += b;
    std::snprintf(b, sizeof b, "starvedMean = " "%g" "\n", (double)ants.year.starvedMean); r += b;
    std::snprintf(b, sizeof b, "starvedDays = " "%g" "\n", (double)ants.year.starvedDays); r += b;
    std::snprintf(b, sizeof b, "eggMeal = " "%g" "\n", (double)ants.year.eggMeal); r += b;
    std::snprintf(b, sizeof b, "aloneReserve = " "%g" "\n", (double)ants.year.aloneReserve); r += b;
    std::snprintf(b, sizeof b, "aloneRefill = " "%g" "\n", (double)ants.year.aloneRefill); r += b;
    std::snprintf(b, sizeof b, "aloneAfter = " "%g" "\n", (double)ants.year.aloneAfter); r += b;
    std::snprintf(b, sizeof b, "dietDeath = " "%g" "\n", (double)ants.year.dietDeath); r += b;
    std::snprintf(b, sizeof b, "dietStrain = " "%g" "\n", (double)ants.year.dietStrain); r += b;
    std::snprintf(b, sizeof b, "dietStrainMax = " "%g" "\n", (double)ants.year.dietStrainMax); r += b;
    std::snprintf(b, sizeof b, "normalWorkers = " "%g" "\n", (double)ants.year.normalWorkers); r += b;
    std::snprintf(b, sizeof b, "rivalWin = " "%g" "\n", (double)ants.year.rivalWin); r += b;
    std::snprintf(b, sizeof b, "rivalDays = " "%g" "\n", (double)ants.year.rivalDays); r += b;
    std::snprintf(b, sizeof b, "orphanDays = " "%g" "\n", (double)ants.year.orphanDays); r += b;
    std::snprintf(b, sizeof b, "orphanLay = " "%g" "\n", (double)ants.year.orphanLay); r += b;
    std::snprintf(b, sizeof b, "founderFertility = " "%g" "\n", (double)ants.year.founderFertility); r += b;
    std::snprintf(b, sizeof b, "founderDay = " "%g" "\n", (double)ants.year.founderDay); r += b;
    std::snprintf(b, sizeof b, "waveDays = " "%g" "\n", (double)ants.year.waveDays); r += b;
    std::snprintf(b, sizeof b, "layDays = " "%g" "\n", (double)ants.year.layDays); r += b;
    std::snprintf(b, sizeof b, "wavePeak = " "%g" "\n", (double)ants.year.wavePeak); r += b;
    std::snprintf(b, sizeof b, "pupateDays = " "%g" "\n", (double)ants.year.pupateDays); r += b;
    std::snprintf(b, sizeof b, "coolDormancy = " "%g" "\n", (double)ants.year.coolDormancy); r += b;
    std::snprintf(b, sizeof b, "noColdStrength = " "%g" "\n", (double)ants.year.noColdStrength); r += b;
    std::snprintf(b, sizeof b, "coldTemp = " "%g" "\n", (double)ants.year.coldTemp); r += b;
    std::snprintf(b, sizeof b, "coldDays = " "%g" "\n", (double)ants.year.coldDays); r += b;
    std::snprintf(b, sizeof b, "wakeDays = " "%g" "\n", (double)ants.year.wakeDays); r += b;
    std::snprintf(b, sizeof b, "winter = " "%s" "\n", ants.year.winter ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "skipWinter = " "%s" "\n", ants.year.skipWinter ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "summerTemp = " "%g" "\n", (double)ants.year.summerTemp); r += b;
    std::snprintf(b, sizeof b, "winterTemp = " "%g" "\n", (double)ants.year.winterTemp); r += b;
    std::snprintf(b, sizeof b, "warmDay = " "%g" "\n", (double)ants.year.warmDay); r += b;
    std::snprintf(b, sizeof b, "coolDay = " "%g" "\n", (double)ants.year.coolDay); r += b;
    std::snprintf(b, sizeof b, "dieIndoor = " "%g" "\n", (double)ants.year.dieIndoor); r += b;
    std::snprintf(b, sizeof b, "dieForager = " "%g" "\n", (double)ants.year.dieForager); r += b;
    std::snprintf(b, sizeof b, "oldAge = " "%g" "\n", (double)ants.year.oldAge); r += b;
    std::snprintf(b, sizeof b, "oldDouble = " "%g" "\n", (double)ants.year.oldDouble); r += b;
    std::snprintf(b, sizeof b, "coldStupor = " "%g" "\n", (double)ants.year.coldStupor); r += b;
    std::snprintf(b, sizeof b, "coldStuporWinter = " "%g" "\n", (double)ants.year.coldStuporWinter); r += b;
    std::snprintf(b, sizeof b, "heatStupor = " "%g" "\n", (double)ants.year.heatStupor); r += b;
    std::snprintf(b, sizeof b, "heatRecover = " "%g" "\n", (double)ants.year.heatRecover); r += b;
    std::snprintf(b, sizeof b, "queenLife = " "%g" "\n", (double)ants.year.queenLife); r += b;
    std::snprintf(b, sizeof b, "sexualWorkers = " "%d" "\n", ants.year.sexualWorkers); r += b;
    std::snprintf(b, sizeof b, "sexualFill = " "%g" "\n", (double)ants.year.sexualFill); r += b;
    std::snprintf(b, sizeof b, "sexualYears = " "%g" "\n", (double)ants.year.sexualYears); r += b;
    std::snprintf(b, sizeof b, "sexualShare = " "%g" "\n", (double)ants.year.sexualShare); r += b;
    std::snprintf(b, sizeof b, "maleDay = " "%g" "\n", (double)ants.year.maleDay); r += b;
    std::snprintf(b, sizeof b, "gyneDays = " "%g" "\n", (double)ants.year.gyneDays); r += b;
    std::snprintf(b, sizeof b, "flightTemp = " "%g" "\n", (double)ants.year.flightTemp); r += b;
    std::snprintf(b, sizeof b, "flightWind = " "%g" "\n", (double)ants.year.flightWind); r += b;
    r += "# HygieneSettings\n";
    std::snprintf(b, sizeof b, "hygieneOn = " "%s" "\n", ants.hygiene.hygieneOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "toiletMax = " "%d" "\n", ants.hygiene.toiletMax); r += b;
    std::snprintf(b, sizeof b, "toiletSpacing = " "%g" "\n", (double)ants.hygiene.toiletSpacing); r += b;
    std::snprintf(b, sizeof b, "toiletLeave = " "%g" "\n", (double)ants.hygiene.toiletLeave); r += b;
    std::snprintf(b, sizeof b, "gutMeal = " "%g" "\n", (double)ants.hygiene.gutMeal); r += b;
    std::snprintf(b, sizeof b, "toiletPause = " "%g" "\n", (double)ants.hygiene.toiletPause); r += b;
    std::snprintf(b, sizeof b, "corpseFresh = " "%g" "\n", (double)ants.hygiene.corpseFresh); r += b;
    std::snprintf(b, sizeof b, "corpseOld = " "%g" "\n", (double)ants.hygiene.corpseOld); r += b;
    std::snprintf(b, sizeof b, "corpsePickStep = " "%g" "\n", (double)ants.hygiene.corpsePickStep); r += b;
    std::snprintf(b, sizeof b, "corpseCarriers = " "%g" "\n", (double)ants.hygiene.corpseCarriers); r += b;
    std::snprintf(b, sizeof b, "corpseOthers = " "%g" "\n", (double)ants.hygiene.corpseOthers); r += b;
    std::snprintf(b, sizeof b, "corpseSeek = " "%g" "\n", (double)ants.hygiene.corpseSeek); r += b;
    std::snprintf(b, sizeof b, "corpseLay = " "%g" "\n", (double)ants.hygiene.corpseLay); r += b;
    std::snprintf(b, sizeof b, "corpseSick = " "%g" "\n", (double)ants.hygiene.corpseSick); r += b;
    std::snprintf(b, sizeof b, "corpseDecayDays = " "%g" "\n", (double)ants.hygiene.corpseDecayDays); r += b;
    std::snprintf(b, sizeof b, "scrapPerFeed = " "%g" "\n", (double)ants.hygiene.scrapPerFeed); r += b;
    std::snprintf(b, sizeof b, "wastePick = " "%g" "\n", (double)ants.hygiene.wastePick); r += b;
    std::snprintf(b, sizeof b, "wasteMinAge = " "%g" "\n", (double)ants.hygiene.wasteMinAge); r += b;
    std::snprintf(b, sizeof b, "wasteDecayDays = " "%g" "\n", (double)ants.hygiene.wasteDecayDays); r += b;
    std::snprintf(b, sizeof b, "moldDaysMin = " "%g" "\n", (double)ants.hygiene.moldDaysMin); r += b;
    std::snprintf(b, sizeof b, "moldDaysMax = " "%g" "\n", (double)ants.hygiene.moldDaysMax); r += b;
    std::snprintf(b, sizeof b, "moldMoisture = " "%g" "\n", (double)ants.hygiene.moldMoisture); r += b;
    std::snprintf(b, sizeof b, "sporeOutside = " "%g" "\n", (double)ants.hygiene.sporeOutside); r += b;
    std::snprintf(b, sizeof b, "sporeSource = " "%g" "\n", (double)ants.hygiene.sporeSource); r += b;
    std::snprintf(b, sizeof b, "sporeShare = " "%g" "\n", (double)ants.hygiene.sporeShare); r += b;
    std::snprintf(b, sizeof b, "acidGuard = " "%g" "\n", (double)ants.hygiene.acidGuard); r += b;
    std::snprintf(b, sizeof b, "groomClean = " "%g" "\n", (double)ants.hygiene.groomClean); r += b;
    std::snprintf(b, sizeof b, "groomUnit = " "%g" "\n", (double)ants.hygiene.groomUnit); r += b;
    std::snprintf(b, sizeof b, "groomUrge = " "%g" "\n", (double)ants.hygiene.groomUrge); r += b;
    std::snprintf(b, sizeof b, "sporeDeath = " "%g" "\n", (double)ants.hygiene.sporeDeath); r += b;
    std::snprintf(b, sizeof b, "keepOut = " "%g" "\n", (double)ants.hygiene.keepOut); r += b;
    std::snprintf(b, sizeof b, "avoidMixed = " "%g" "\n", (double)ants.hygiene.avoidMixed); r += b;
    std::snprintf(b, sizeof b, "broodClean = " "%g" "\n", (double)ants.hygiene.broodClean); r += b;
    std::snprintf(b, sizeof b, "broodKill = " "%g" "\n", (double)ants.hygiene.broodKill); r += b;
    std::snprintf(b, sizeof b, "dyingLeave = " "%s" "\n", ants.hygiene.dyingLeave ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "dyingStay = " "%g" "\n", (double)ants.hygiene.dyingStay); r += b;
    std::snprintf(b, sizeof b, "dyingDays = " "%g" "\n", (double)ants.hygiene.dyingDays); r += b;
    std::snprintf(b, sizeof b, "sickSmell = " "%g" "\n", (double)ants.hygiene.sickSmell); r += b;
    std::snprintf(b, sizeof b, "sickDays = " "%g" "\n", (double)ants.hygiene.sickDays); r += b;
    std::snprintf(b, sizeof b, "sickLoad = " "%g" "\n", (double)ants.hygiene.sickLoad); r += b;
    std::snprintf(b, sizeof b, "sickOut = " "%g" "\n", (double)ants.hygiene.sickOut); r += b;
    std::snprintf(b, sizeof b, "sickLinger = " "%g" "\n", (double)ants.hygiene.sickLinger); r += b;
    std::snprintf(b, sizeof b, "sickDeep = " "%g" "\n", (double)ants.hygiene.sickDeep); r += b;
    r += "# AlarmSettings\n";
    std::snprintf(b, sizeof b, "alarmOn = " "%s" "\n", ants.alarm.alarmOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "scentLife = " "%g" "\n", (double)ants.alarm.scentLife); r += b;
    std::snprintf(b, sizeof b, "scentSpread = " "%g" "\n", (double)ants.alarm.scentSpread); r += b;
    std::snprintf(b, sizeof b, "scentHalf = " "%g" "\n", (double)ants.alarm.scentHalf); r += b;
    std::snprintf(b, sizeof b, "emit = " "%g" "\n", (double)ants.alarm.emit); r += b;
    std::snprintf(b, sizeof b, "exciteRise = " "%g" "\n", (double)ants.alarm.exciteRise); r += b;
    std::snprintf(b, sizeof b, "exciteFade = " "%g" "\n", (double)ants.alarm.exciteFade); r += b;
    std::snprintf(b, sizeof b, "adaptTime = " "%g" "\n", (double)ants.alarm.adaptTime); r += b;
    std::snprintf(b, sizeof b, "exciteAct = " "%g" "\n", (double)ants.alarm.exciteAct); r += b;
    std::snprintf(b, sizeof b, "alarmPaceMin = " "%g" "\n", (double)ants.alarm.alarmPaceMin); r += b;
    std::snprintf(b, sizeof b, "alarmPaceMax = " "%g" "\n", (double)ants.alarm.alarmPaceMax); r += b;
    std::snprintf(b, sizeof b, "alarmPaceOut = " "%g" "\n", (double)ants.alarm.alarmPaceOut); r += b;
    std::snprintf(b, sizeof b, "shakeTime = " "%g" "\n", (double)ants.alarm.shakeTime); r += b;
    std::snprintf(b, sizeof b, "shakeRate = " "%g" "\n", (double)ants.alarm.shakeRate); r += b;
    std::snprintf(b, sizeof b, "shakeSpore = " "%g" "\n", (double)ants.alarm.shakeSpore); r += b;
    std::snprintf(b, sizeof b, "shakePass = " "%g" "\n", (double)ants.alarm.shakePass); r += b;
    std::snprintf(b, sizeof b, "shakeExcite = " "%g" "\n", (double)ants.alarm.shakeExcite); r += b;
    std::snprintf(b, sizeof b, "shakeRest = " "%g" "\n", (double)ants.alarm.shakeRest); r += b;
    std::snprintf(b, sizeof b, "recognize = " "%g" "\n", (double)ants.alarm.recognize); r += b;
    std::snprintf(b, sizeof b, "boldColony = " "%g" "\n", (double)ants.alarm.boldColony); r += b;
    std::snprintf(b, sizeof b, "scentBold = " "%g" "\n", (double)ants.alarm.scentBold); r += b;
    std::snprintf(b, sizeof b, "queenCalm = " "%g" "\n", (double)ants.alarm.queenCalm); r += b;
    std::snprintf(b, sizeof b, "aphidGuard = " "%g" "\n", (double)ants.alarm.aphidGuard); r += b;
    std::snprintf(b, sizeof b, "biteIntruder = " "%g" "\n", (double)ants.alarm.biteIntruder); r += b;
    std::snprintf(b, sizeof b, "biteBack = " "%g" "\n", (double)ants.alarm.biteBack); r += b;
    std::snprintf(b, sizeof b, "acidEmit = " "%g" "\n", (double)ants.alarm.acidEmit); r += b;
    std::snprintf(b, sizeof b, "guardTime = " "%g" "\n", (double)ants.alarm.guardTime); r += b;
    std::snprintf(b, sizeof b, "guardNear = " "%g" "\n", (double)ants.alarm.guardNear); r += b;
    std::snprintf(b, sizeof b, "guardFar = " "%g" "\n", (double)ants.alarm.guardFar); r += b;
    std::snprintf(b, sizeof b, "guardColony = " "%d" "\n", ants.alarm.guardColony); r += b;
    std::snprintf(b, sizeof b, "intrudersPerDay = " "%g" "\n", (double)ants.alarm.intrudersPerDay); r += b;
    std::snprintf(b, sizeof b, "disturbTime = " "%g" "\n", (double)ants.alarm.disturbTime); r += b;
    std::snprintf(b, sizeof b, "knockDepth = " "%g" "\n", (double)ants.alarm.knockDepth); r += b;
    std::snprintf(b, sizeof b, "lightDepth = " "%g" "\n", (double)ants.alarm.lightDepth); r += b;
    std::snprintf(b, sizeof b, "lightShock = " "%g" "\n", (double)ants.alarm.lightShock); r += b;
    std::snprintf(b, sizeof b, "leaveStress = " "%g" "\n", (double)ants.alarm.leaveStress); r += b;
    std::snprintf(b, sizeof b, "campTime = " "%g" "\n", (double)ants.alarm.campTime); r += b;
    std::snprintf(b, sizeof b, "evacTime = " "%g" "\n", (double)ants.alarm.evacTime); r += b;
    r += "# TaskSettings\n";
    std::snprintf(b, sizeof b, "tasksOn = " "%s" "\n", ants.tasks.tasksOn ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "steepness = " "%g" "\n", (double)ants.tasks.steepness); r += b;
    std::snprintf(b, sizeof b, "thresholdBase = " "%g" "\n", (double)ants.tasks.thresholdBase); r += b;
    std::snprintf(b, sizeof b, "spread = " "%g" "\n", (double)ants.tasks.spread); r += b;
    std::snprintf(b, sizeof b, "diligence = " "%g" "\n", (double)ants.tasks.diligence); r += b;
    std::snprintf(b, sizeof b, "lazyShare = " "%g" "\n", (double)ants.tasks.lazyShare); r += b;
    std::snprintf(b, sizeof b, "lazyWork = " "%g" "\n", (double)ants.tasks.lazyWork); r += b;
    std::snprintf(b, sizeof b, "lazyAwake = " "%g" "\n", (double)ants.tasks.lazyAwake); r += b;
    std::snprintf(b, sizeof b, "forageZeal = " "%g" "\n", (double)ants.tasks.forageZeal); r += b;
    std::snprintf(b, sizeof b, "lazyFrom = " "%g" "\n", (double)ants.tasks.lazyFrom); r += b;
    std::snprintf(b, sizeof b, "lazyFull = " "%g" "\n", (double)ants.tasks.lazyFull); r += b;
    std::snprintf(b, sizeof b, "nightWake = " "%g" "\n", (double)ants.tasks.nightWake); r += b;
    std::snprintf(b, sizeof b, "unrestDays = " "%g" "\n", (double)ants.tasks.unrestDays); r += b;
    std::snprintf(b, sizeof b, "unrestWake = " "%g" "\n", (double)ants.tasks.unrestWake); r += b;
    std::snprintf(b, sizeof b, "unrestWalk = " "%g" "\n", (double)ants.tasks.unrestWalk); r += b;
    std::snprintf(b, sizeof b, "checkSeconds = " "%g" "\n", (double)ants.tasks.checkSeconds); r += b;
    std::snprintf(b, sizeof b, "colonySpread = " "%g" "\n", (double)ants.tasks.colonySpread); r += b;
    std::snprintf(b, sizeof b, "digStartRate = " "%g" "\n", (double)ants.tasks.digStartRate); r += b;
    std::snprintf(b, sizeof b, "digDemandGain = " "%g" "\n", (double)ants.tasks.digDemandGain); r += b;
    std::snprintf(b, sizeof b, "digStopMin = " "%g" "\n", (double)ants.tasks.digStopMin); r += b;
    std::snprintf(b, sizeof b, "digAge = " "%g" "\n", (double)ants.tasks.digAge); r += b;
    std::snprintf(b, sizeof b, "digFreshShare = " "%g" "\n", (double)ants.tasks.digFreshShare); r += b;
    std::snprintf(b, sizeof b, "digBookFrom = " "%g" "\n", (double)ants.tasks.digBookFrom); r += b;
    std::snprintf(b, sizeof b, "digBookStart = " "%g" "\n", (double)ants.tasks.digBookStart); r += b;
    std::snprintf(b, sizeof b, "digShareMax = " "%g" "\n", (double)ants.tasks.digShareMax); r += b;
    std::snprintf(b, sizeof b, "digCrew = " "%d" "\n", ants.tasks.digCrew); r += b;
    std::snprintf(b, sizeof b, "buildEager = " "%g" "\n", (double)ants.tasks.buildEager); r += b;
    std::snprintf(b, sizeof b, "digShareFast = " "%g" "\n", (double)ants.tasks.digShareFast); r += b;
    std::snprintf(b, sizeof b, "crowdPerNeed = " "%g" "\n", (double)ants.tasks.crowdPerNeed); r += b;
    std::snprintf(b, sizeof b, "crowdNeedMax = " "%g" "\n", (double)ants.tasks.crowdNeedMax); r += b;
    std::snprintf(b, sizeof b, "digFreshLoads = " "%g" "\n", (double)ants.tasks.digFreshLoads); r += b;
    std::snprintf(b, sizeof b, "trappedRate = " "%g" "\n", (double)ants.tasks.trappedRate); r += b;
    std::snprintf(b, sizeof b, "idleStop = " "%g" "\n", (double)ants.tasks.idleStop); r += b;
    std::snprintf(b, sizeof b, "stimGrow = " "%g" "\n", (double)ants.tasks.stimGrow); r += b;
    std::snprintf(b, sizeof b, "stimWork = " "%g" "\n", (double)ants.tasks.stimWork); r += b;
    std::snprintf(b, sizeof b, "ageFull = " "%g" "\n", (double)ants.tasks.ageFull); r += b;
    std::snprintf(b, sizeof b, "sizeEffect = " "%g" "\n", (double)ants.tasks.sizeEffect); r += b;
    std::snprintf(b, sizeof b, "hungerStop = " "%g" "\n", (double)ants.tasks.hungerStop); r += b;
    std::snprintf(b, sizeof b, "thirstStop = " "%g" "\n", (double)ants.tasks.thirstStop); r += b;
    std::snprintf(b, sizeof b, "broodNeed = " "%g" "\n", (double)ants.tasks.broodNeed); r += b;
    std::snprintf(b, sizeof b, "broodCareTime = " "%g" "\n", (double)ants.tasks.broodCareTime); r += b;
    std::snprintf(b, sizeof b, "larvaBeg = " "%g" "\n", (double)ants.tasks.larvaBeg); r += b;
    std::snprintf(b, sizeof b, "queenCareSeconds = " "%g" "\n", (double)ants.tasks.queenCareSeconds); r += b;
    std::snprintf(b, sizeof b, "relayRate = " "%g" "\n", (double)ants.tasks.relayRate); r += b;
    std::snprintf(b, sizeof b, "relayMinutes = " "%g" "\n", (double)ants.tasks.relayMinutes); r += b;
    std::snprintf(b, sizeof b, "relayEmpty = " "%g" "\n", (double)ants.tasks.relayEmpty); r += b;
    std::snprintf(b, sizeof b, "coldCluster = " "%g" "\n", (double)ants.tasks.coldCluster); r += b;
    std::snprintf(b, sizeof b, "fleeHeat = " "%g" "\n", (double)ants.tasks.fleeHeat); r += b;
    std::snprintf(b, sizeof b, "fleePull = " "%g" "\n", (double)ants.tasks.fleePull); r += b;
    std::snprintf(b, sizeof b, "forageShare = " "%g" "\n", (double)ants.tasks.forageShare); r += b;
    std::snprintf(b, sizeof b, "forageHunger = " "%g" "\n", (double)ants.tasks.forageHunger); r += b;
    std::snprintf(b, sizeof b, "scoutShare = " "%g" "\n", (double)ants.tasks.scoutShare); r += b;
    std::snprintf(b, sizeof b, "leaveInner = " "%g" "\n", (double)ants.tasks.leaveInner); r += b;
    std::snprintf(b, sizeof b, "groupHold = " "%g" "\n", (double)ants.tasks.groupHold); r += b;
    std::snprintf(b, sizeof b, "leaveForager = " "%g" "\n", (double)ants.tasks.leaveForager); r += b;
    std::snprintf(b, sizeof b, "napSeconds = " "%g" "\n", (double)ants.tasks.napSeconds); r += b;
    std::snprintf(b, sizeof b, "napGap = " "%g" "\n", (double)ants.tasks.napGap); r += b;
    std::snprintf(b, sizeof b, "sleepRate = " "%g" "\n", (double)ants.tasks.sleepRate); r += b;
    std::snprintf(b, sizeof b, "minAwake = " "%g" "\n", (double)ants.tasks.minAwake); r += b;
    std::snprintf(b, sizeof b, "queenSleep = " "%g" "\n", (double)ants.tasks.queenSleep); r += b;
    std::snprintf(b, sizeof b, "queenAwake = " "%g" "\n", (double)ants.tasks.queenAwake); r += b;
    std::snprintf(b, sizeof b, "sleepWall = " "%g" "\n", (double)ants.tasks.sleepWall); r += b;
    std::snprintf(b, sizeof b, "sleepAlone = " "%g" "\n", (double)ants.tasks.sleepAlone); r += b;
    std::snprintf(b, sizeof b, "huddleInner = " "%g" "\n", (double)ants.tasks.huddleInner); r += b;
    std::snprintf(b, sizeof b, "huddleForager = " "%g" "\n", (double)ants.tasks.huddleForager); r += b;
    std::snprintf(b, sizeof b, "foragerGroup = " "%d" "\n", ants.tasks.foragerGroup); r += b;
    std::snprintf(b, sizeof b, "foragerGap = " "%g" "\n", (double)ants.tasks.foragerGap); r += b;
    std::snprintf(b, sizeof b, "doorQueue = " "%d" "\n", ants.tasks.doorQueue); r += b;
    std::snprintf(b, sizeof b, "foragerDoor = " "%d" "\n", ants.tasks.foragerDoor); r += b;
    std::snprintf(b, sizeof b, "restDoor = " "%d" "\n", ants.tasks.restDoor); r += b;
    std::snprintf(b, sizeof b, "restRoom = " "%g" "\n", (double)ants.tasks.restRoom); r += b;
    std::snprintf(b, sizeof b, "restStill = " "%g" "\n", (double)ants.tasks.restStill); r += b;
    std::snprintf(b, sizeof b, "restStir = " "%g" "\n", (double)ants.tasks.restStir); r += b;
    std::snprintf(b, sizeof b, "restSqueeze = " "%g" "\n", (double)ants.tasks.restSqueeze); r += b;
    std::snprintf(b, sizeof b, "restAir = " "%g" "\n", (double)ants.tasks.restAir); r += b;
    std::snprintf(b, sizeof b, "restAirTight = " "%g" "\n", (double)ants.tasks.restAirTight); r += b;
    std::snprintf(b, sizeof b, "waitDig = " "%g" "\n", (double)ants.tasks.waitDig); r += b;
    std::snprintf(b, sizeof b, "broodSeats = " "%g" "\n", (double)ants.tasks.broodSeats); r += b;
    std::snprintf(b, sizeof b, "restRoomTunnel = " "%g" "\n", (double)ants.tasks.restRoomTunnel); r += b;
    std::snprintf(b, sizeof b, "waitEnter = " "%d" "\n", ants.tasks.waitEnter); r += b;
    std::snprintf(b, sizeof b, "waitSpace = " "%d" "\n", ants.tasks.waitSpace); r += b;
    std::snprintf(b, sizeof b, "waitTrail = " "%g" "\n", (double)ants.tasks.waitTrail); r += b;
    std::snprintf(b, sizeof b, "restAtBrood = " "%s" "\n", ants.tasks.restAtBrood ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "heapPull = " "%g" "\n", (double)ants.tasks.heapPull); r += b;
    std::snprintf(b, sizeof b, "heapSpace = " "%g" "\n", (double)ants.tasks.heapSpace); r += b;
    std::snprintf(b, sizeof b, "queenRoom = " "%g" "\n", (double)ants.tasks.queenRoom); r += b;
    std::snprintf(b, sizeof b, "queenCourt = " "%g" "\n", (double)ants.tasks.queenCourt); r += b;
    std::snprintf(b, sizeof b, "huddleStay = " "%d" "\n", ants.tasks.huddleStay); r += b;
    std::snprintf(b, sizeof b, "huddleStayForager = " "%d" "\n", ants.tasks.huddleStayForager); r += b;
    std::snprintf(b, sizeof b, "foragerMemory = " "%g" "\n", (double)ants.tasks.foragerMemory); r += b;
    std::snprintf(b, sizeof b, "foragerDays = " "%g" "\n", (double)ants.tasks.foragerDays); r += b;
    std::snprintf(b, sizeof b, "fetchShare = " "%g" "\n", (double)ants.tasks.fetchShare); r += b;
    std::snprintf(b, sizeof b, "homeDays = " "%g" "\n", (double)ants.tasks.homeDays); r += b;
    std::snprintf(b, sizeof b, "homeRadius = " "%g" "\n", (double)ants.tasks.homeRadius); r += b;
    std::snprintf(b, sizeof b, "homeRest = " "%g" "\n", (double)ants.tasks.homeRest); r += b;
    std::snprintf(b, sizeof b, "homeTask = " "%g" "\n", (double)ants.tasks.homeTask); r += b;
    std::snprintf(b, sizeof b, "foragerDeliver = " "%g" "\n", (double)ants.tasks.foragerDeliver); r += b;
    r += "# ConnectSettings\n";
    std::snprintf(b, sizeof b, "connectAtStart = " "%s" "\n", ants.connect.connectAtStart ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "connectSizeX = " "%d" "\n", ants.connect.connectSizeX); r += b;
    std::snprintf(b, sizeof b, "connectGap = " "%d" "\n", ants.connect.connectGap); r += b;
    std::snprintf(b, sizeof b, "connectTube = " "%d" "\n", ants.connect.connectTube); r += b;
    std::snprintf(b, sizeof b, "connectZ = " "%g" "\n", (double)ants.connect.connectZ); r += b;
    std::snprintf(b, sizeof b, "connectNest = " "%s" "\n", ants.connect.connectNest ? "true" : "false"); r += b;
    std::snprintf(b, sizeof b, "connectSettle = " "%g" "\n", (double)ants.connect.connectSettle); r += b;
    std::snprintf(b, sizeof b, "connectShare = " "%g" "\n", (double)ants.connect.connectShare); r += b;
    std::snprintf(b, sizeof b, "connectEvery = " "%g" "\n", (double)ants.connect.connectEvery); r += b;
    std::snprintf(b, sizeof b, "connectSugar = " "%s" "\n", ants.connect.connectSugar ? "true" : "false"); r += b;
    return r;
}

void ListSettings(SoilSettings& soil, AntSettings& ants, MotionSettings& motion) { std::fputs(ListSettingsText(soil, ants, motion).c_str(), stdout); }
