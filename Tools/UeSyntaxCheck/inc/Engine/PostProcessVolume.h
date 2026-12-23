#pragma once
#include "ue_stub.h"
enum class ELumenRayLightingModeOverride : uint8 { Default, SurfaceCache, HitLightingForReflections, HitLighting };
namespace EDynamicGlobalIlluminationMethod { enum Type { None, Lumen, ScreenSpace, Plugin }; }
namespace EReflectionMethod { enum Type { None, Lumen, ScreenSpace }; }
struct FLumenSettingsStub : FPostProcessSettings { bool bOverride_LumenFinalGatherQuality; float LumenSceneLightingQuality, LumenSceneDetail, LumenFinalGatherQuality, LumenReflectionQuality; ELumenRayLightingModeOverride LumenRayLightingMode; EDynamicGlobalIlluminationMethod::Type DynamicGlobalIlluminationMethod; EReflectionMethod::Type ReflectionMethod; };
#define FPostProcessSettings FLumenSettingsStub
struct APostProcessVolume : AActor { FPostProcessSettings Settings; };
