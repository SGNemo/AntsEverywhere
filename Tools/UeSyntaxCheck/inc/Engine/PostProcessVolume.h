#pragma once
#include "ue_stub.h"
enum class ELumenRayLightingModeOverride : uint8 { Default, SurfaceCache, HitLightingForReflections, HitLighting };
struct FLumenSettingsStub : FPostProcessSettings { bool bOverride_LumenFinalGatherQuality; float LumenSceneLightingQuality, LumenSceneDetail, LumenFinalGatherQuality, LumenReflectionQuality; ELumenRayLightingModeOverride LumenRayLightingMode; };
#define FPostProcessSettings FLumenSettingsStub
struct APostProcessVolume : AActor { FPostProcessSettings Settings; };
