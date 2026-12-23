#pragma once
// Echte Signaturen laut Epic-API-Seite UGameUserSettings (5.9), damit Tippfehler auffallen
#include "ue_stub.h"
#include "Scalability.h"
namespace EWindowMode { enum Type { Fullscreen, WindowedFullscreen, Windowed }; }
enum EPropertyFlagsStub { CPF_Config };
extern FString GGameUserSettingsIni;
extern FString GGameIni;
struct UGameUserSettings : UObject
{
	UGameUserSettings() {}
	Scalability::FQualityLevels ScalabilityQuality;
	void SetGlobalIlluminationQuality(int32); void SetReflectionQuality(int32); void SetShadowQuality(int32); void SetTextureQuality(int32);
	void SetAntiAliasingQuality(int32); void SetPostProcessingQuality(int32); void SetVisualEffectQuality(int32); void SetShadingQuality(int32);
	void SetResolutionScaleValueEx(float); float GetDefaultResolutionScale();
	void ApplyResolutionSettings(bool); virtual void ApplyNonResolutionSettings(); virtual void SetToDefaults(); virtual void SaveSettings();
	void SetFullscreenMode(EWindowMode::Type); EWindowMode::Type GetFullscreenMode() const; void SetScreenResolution(FIntPoint); FIntPoint GetScreenResolution() const; FIntPoint GetDesktopResolution() const;
	void SetVSyncEnabled(bool); bool IsVSyncEnabled() const; void SetFrameRateLimit(float); float GetFrameRateLimit() const;
	virtual void RunHardwareBenchmark(int32 = 10, float = 1.f, float = 1.f); int32 GetGlobalIlluminationQuality() const; int32 GetShadingQuality() const;
	float GetLastCPUBenchmarkResult() const; float GetLastGPUBenchmarkResult() const;
	void SaveConfig(int, const TCHAR*);
};
