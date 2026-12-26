#include "AntUserSettings.h"
#include "AntLang.h"
#include "AntTerrarium.h"
#include "Ants/AntCreaturesComponent.h"

#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "CoreGlobals.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogAntSettings, Log, All);

namespace
{
	// Sehr hoch = Werte, mit denen das Spiel gebaut ist (Lumen-Güte aus ae_aufbau.py, 150 Ameisen mit Beinen, 13 ms)
	const FAntGrafikWerte GPresets[UAntUserSettings::NumLevels] = {
		{ 0, 0, 0, 0, 0, 60, 40, 10.f },
		{ 1, 1, 1, 1, 1, 75, 80, 13.f },
		{ 2, 2, 2, 2, 2, 0, 120, 13.f },
		{ 3, 3, 3, 3, 3, 0, 150, 13.f },
	};

	/// Setzt eine Konsolenvariable, falls es sie in dieser Unreal-Version gibt.
	void AntSetCVar(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(Value, ECVF_SetByCode);
		else { UE_LOG(LogAntSettings, Warning, TEXT("Konsolenvariable %s gibt es nicht"), Name); }
	}
	float AntGetCVar(const TCHAR* Name)
	{
		const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name);
		return V ? V->GetFloat() : 0.f;
	}

	/// Teures, das in DefaultEngine.ini fest eingeschaltet ist: Unreals eigene Stufen fassen es deshalb nicht an.
	/// Sparsame Stufen überschreiben es hier; sonst gilt wieder der gemerkte Wert, "Sehr hoch" bleibt also unberührt.
	struct FAntSparWert
	{
		const TCHAR* Name;
		float Before = 0.f;
		bool bTaken = false;

		void Save(bool bSparen, float Value)
		{
			if (!bSparen) { Restore(); return; }
			if (!bTaken)
			{
				if (!IConsoleManager::Get().FindConsoleVariable(Name)) { UE_LOG(LogAntSettings, Warning, TEXT("Konsolenvariable %s gibt es nicht"), Name); return; }
				Before = AntGetCVar(Name);
				bTaken = true;
			}
			if (!FMath::IsNearlyEqual(AntGetCVar(Name), Value)) AntSetCVar(Name, Value);
		}
		void Restore()
		{
			if (bTaken) AntSetCVar(Name, Before);
			bTaken = false;
		}
	};
	FAntSparWert GSparKanten{ TEXT("r.AntiAliasingMethod") };
	FAntSparWert GSparDreiecke{ TEXT("r.Nanite.MaxPixelsPerEdge") };
	FAntSparWert GSparStrahlen{ TEXT("r.RayTracing.Enable") };
	FAntSparWert GSparSchatten{ TEXT("r.Shadow.Virtual.Clipmap.FirstLevel") };
}

UAntUserSettings* UAntUserSettings::Get()
{
	return GEngine ? Cast<UAntUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

const TCHAR* UAntUserSettings::LevelName(int32 N)
{
	switch (N)
	{
		case 0: return AE_STR("Niedrig", "Low");
		case 1: return AE_STR("Mittel", "Medium");
		case 2: return AE_STR("Hoch", "High");
		case 3: return AE_STR("Sehr hoch", "Very high");
		default: return AE_STR("Eigene", "Custom");
	}
}

int32* UAntUserSettings::Slot(EAntGrafik What)
{
	switch (What)
	{
		case EAntGrafik::Licht: return &LevelLicht;
		case EAntGrafik::Schatten: return &LevelSchatten;
		case EAntGrafik::Texturen: return &LevelTexturen;
		case EAntGrafik::Kanten: return &LevelKanten;
		default: return &LevelEffekte;
	}
}

int32 UAntUserSettings::Level(EAntGrafik What) const { return FMath::Clamp(*const_cast<UAntUserSettings*>(this)->Slot(What), 0, NumLevels - 1); }

void UAntUserSettings::SetLevel(EAntGrafik What, int32 N)
{
	*Slot(What) = FMath::Clamp(N, 0, NumLevels - 1);
	bTouched = true;
}

int32 UAntUserSettings::Preset() const
{
	for (int32 i = 0; i < NumLevels; i++)
	{
		const FAntGrafikWerte& P = GPresets[i];
		if (LevelLicht == P.Licht && LevelSchatten == P.Schatten && LevelTexturen == P.Texturen && LevelKanten == P.Kanten
			&& LevelEffekte == P.Effekte && RenderScale == P.Scale && LegAnts == P.Legs && FMath::IsNearlyEqual(SimBudget, P.Budget)) return i;
	}
	return -1;
}

void UAntUserSettings::SetPreset(int32 N)
{
	SetValues(GPresets[FMath::Clamp(N, 0, NumLevels - 1)]);
	bTouched = true;
}

FAntGrafikWerte UAntUserSettings::Values() const
{
	return { LevelLicht, LevelSchatten, LevelTexturen, LevelKanten, LevelEffekte, RenderScale, LegAnts, SimBudget };
}

void UAntUserSettings::SetValues(const FAntGrafikWerte& V)
{
	LevelLicht = V.Licht;
	LevelSchatten = V.Schatten;
	LevelTexturen = V.Texturen;
	LevelKanten = V.Kanten;
	LevelEffekte = V.Effekte;
	RenderScale = V.Scale;
	LegAnts = V.Legs;
	SimBudget = V.Budget;
}

void UAntUserSettings::AutoDetect(UWorld* World)
{
	// Unreal misst und trägt je Gruppe eine Stufe 0..4 ein; die schwächste entscheidet über unsere Gesamtstufe
	RunHardwareBenchmark();
	const float Cpu = GetLastCPUBenchmarkResult(), Gpu = GetLastGPUBenchmarkResult();
	int32 N = NumLevels - 1;
	if (Cpu > 0.f && Gpu > 0.f) N = FMath::Min(N, FMath::Min(GetGlobalIlluminationQuality(), GetShadingQuality()));
	UE_LOG(LogAntSettings, Display, TEXT("PC gemessen: Prozessor %.0f, Grafikkarte %.0f, Stufe %d"), Cpu, Gpu, N);
	SetPreset(N);
	ApplyAndSave(World);
}

void UAntUserSettings::TestLevel(UWorld* World, int32 N)
{
	if (N >= 0)
	{
		if (!bTesting) { BeforeTest = Values(); bTouchedBeforeTest = bTouched; }
		bTesting = true;
		SetPreset(N);
	}
	else
	{
		if (!bTesting) return;
		bTesting = false;
		SetValues(BeforeTest);
		bTouched = bTouchedBeforeTest;
	}
	ApplyRest();
	ApplyWorld(World);
	if (N >= 0)
	{
		AntSetCVar(TEXT("t.MaxFPS"), 0.f);
		AntSetCVar(TEXT("r.VSync"), 0.f);
	}
	else if (!bTouched) RestoreEditor();
}

void UAntUserSettings::LimitFps(int32 QuietFps)
{
	if (GIsEditor || bTesting || (QuietFps <= 0 && !bFpsTaken)) return;
	const float Own = GetFrameRateLimit();
	const float Want = QuietFps <= 0 ? Own : Own > 0.f ? FMath::Min(Own, (float)QuietFps) : (float)QuietFps;
	if (!FMath::IsNearlyEqual(AntGetCVar(TEXT("t.MaxFPS")), Want)) AntSetCVar(TEXT("t.MaxFPS"), Want);
	bFpsTaken = true; // ab hier immer selbst setzen: SetByCode überstimmt, was Unreal aus dem Menü setzt
}

void UAntUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	SetPreset(NumLevels - 1);
	bTouched = false;
}

void UAntUserSettings::ResetAll()
{
	SetToDefaults();
	MarkWindow(); // damit die Vorgabe auch wirklich angewendet wird
}

void UAntUserSettings::RememberEditor()
{
	if (!GIsEditor || bEditorSaved) return;
	EditorLevels = Scalability::GetQualityLevels();
	EditorMaxFps = AntGetCVar(TEXT("t.MaxFPS"));
	EditorVSync = (int32)AntGetCVar(TEXT("r.VSync"));
	EditorMegaLights = AntGetCVar(TEXT("r.MegaLights.Allowed"));
	bEditorSaved = true;
}

void UAntUserSettings::RestoreEditor()
{
	if (!bEditorSaved) return;
	bEditorSaved = false;
	Scalability::SetQualityLevels(EditorLevels);
	AntSetCVar(TEXT("t.MaxFPS"), EditorMaxFps);
	AntSetCVar(TEXT("r.VSync"), (float)EditorVSync);
	AntSetCVar(TEXT("r.MegaLights.Allowed"), EditorMegaLights);
	GSparKanten.Restore();
	GSparDreiecke.Restore();
	GSparStrahlen.Restore();
	GSparSchatten.Restore();
}

void UAntUserSettings::FillEngine()
{
	const int32 Licht = Level(EAntGrafik::Licht), Effekte = Level(EAntGrafik::Effekte);
	// Licht 0 = kein Lumen, 1 = vereinfachtes Lumen, 2/3 = volles Lumen (Epic: Lumen Performance Guide)
	SetGlobalIlluminationQuality(Licht);
	SetReflectionQuality(Licht);
	// Stufe 0 der Schatten hieße in Unreal "gar keine"; dafür gibt es den Schalter im Bedienfeld
	SetShadowQuality(FMath::Max(Level(EAntGrafik::Schatten), 1));
	SetTextureQuality(Level(EAntGrafik::Texturen));
	SetAntiAliasingQuality(Level(EAntGrafik::Kanten));
	SetPostProcessingQuality(Effekte);
	SetVisualEffectQuality(Effekte);
	SetShadingQuality(Effekte);
	SetResolutionScaleValueEx(RenderScale > 0 ? (float)RenderScale : GetDefaultResolutionScale());
}

/// Alles außer Fenster und Auflösung.
void UAntUserSettings::ApplyRest()
{
	RememberEditor();
	FillEngine();
	ApplyNonResolutionSettings();
	// MegaLights rechnet Schatten mit Strahlen; bei nur drei Lampen sind normale Schattenkarten für schwache Karten leichter
	AntSetCVar(TEXT("r.MegaLights.Allowed"), Level(EAntGrafik::Schatten) >= 2 ? 1.f : 0.f);
	// 2 = einfache zeitliche Glättung statt TSR, das auf schwachen Karten mehrere ms je Bild kostet
	GSparKanten.Save(Level(EAntGrafik::Kanten) == 0, 2.f);
	// Nanite (Deko, Möbel): Dreiecke dürfen am Bildschirm größer werden
	const int32 Effekte = Level(EAntGrafik::Effekte);
	GSparDreiecke.Save(Effekte <= 1, Effekte == 0 ? 2.f : 1.5f);
	// Ohne Lumen und MegaLights braucht niemand die Strahlen-Szene; sonst baut Unreal sie trotzdem jedes Bild neu
	GSparStrahlen.Save(Level(EAntGrafik::Licht) == 0 && Level(EAntGrafik::Schatten) < 2, 0.f);
	// Die zwei feinsten Karten des Sonnenschattens (glatte Kanten auf nahen Ameisen) erst ab "Hoch"
	GSparSchatten.Save(Level(EAntGrafik::Schatten) < 2, 3.f);
}

void UAntUserSettings::ApplyWorld(UWorld* World) const
{
	if (!World) return;
	// Die Szene setzt die Lumen-Güte fest auf 2 (ae_aufbau.py), das überstimmt Unreals Stufen
	static const float Quality[NumLevels] = { 0.5f, 0.75f, 1.f, 2.f };
	const int32 Licht = Level(EAntGrafik::Licht);
	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		FPostProcessSettings& S = It->Settings;
		if (!S.bOverride_LumenFinalGatherQuality) continue; // nicht unser Volumen
		// Die Szene verlangt Lumen ausdrücklich; bei Niedrig muss es auch hier aus sein
		S.DynamicGlobalIlluminationMethod = Licht == 0 ? EDynamicGlobalIlluminationMethod::None : EDynamicGlobalIlluminationMethod::Lumen;
		S.ReflectionMethod = Licht == 0 ? EReflectionMethod::None : EReflectionMethod::Lumen;
		S.LumenSceneLightingQuality = Quality[Licht];
		S.LumenSceneDetail = Quality[Licht];
		S.LumenFinalGatherQuality = Quality[Licht];
		S.LumenReflectionQuality = Quality[Licht];
		S.LumenRayLightingMode = Licht == 3 ? ELumenRayLightingModeOverride::HitLightingForReflections : ELumenRayLightingModeOverride::Default;
	}
	for (TActorIterator<AAntTerrarium> It(World); It; ++It)
	{
		It->SimBudgetMs = FMath::Clamp(SimBudget, 4.f, 40.f);
		if (UAntCreaturesComponent* C = It->GetCreatures())
		{
			C->MaxDetailed = FMath::Clamp(LegAnts, 0, 1000);
			// Ab hier (cm) die ganz einfache Ameise ohne Schatten; 2000 Ameisen in der mittleren Form sind fast 8 Mio. Dreiecke
			static const float Far[NumLevels] = { 35.f, 45.f, 60.f, 60.f };
			C->FarDistance = Far[Level(EAntGrafik::Effekte)];
		}
	}
}

void UAntUserSettings::ApplyAndSave(UWorld* World)
{
	// Nur wenn das Fenster verstellt wurde: sonst spränge es bei jedem Stufenwechsel auf die gespeicherte Größe zurück,
	// auch wenn das Spiel mit -ResX/-ResY gestartet wurde. Im Editor gehört das Fenster dem Editor.
	if (bWindowChanged && !GIsEditor) ApplyResolutionSettings(false);
	bWindowChanged = false;
	ApplyRest();
	ApplyWorld(World);
	// SaveSettings schriebe im Editor unsere Stufen in dessen eigene Einstellungen; dort nur die Werte dieser Klasse ablegen
	if (GIsEditor) SaveConfig(CPF_Config, *GGameUserSettingsIni);
	else SaveSettings();
}

FString UAntUserSettings::EngineState()
{
	static const TCHAR* Names[] = {
		TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.ReflectionQuality"), TEXT("sg.ShadowQuality"), TEXT("sg.TextureQuality"),
		TEXT("sg.AntiAliasingQuality"), TEXT("sg.PostProcessQuality"), TEXT("sg.EffectsQuality"), TEXT("sg.ShadingQuality"), TEXT("sg.ResolutionQuality"),
		TEXT("r.ScreenPercentage"), TEXT("r.Lumen.DiffuseIndirect.Allow"), TEXT("r.Lumen.Reflections.Allow"), TEXT("r.MegaLights.Allowed"),
		TEXT("r.AntiAliasingMethod"), TEXT("r.Nanite.MaxPixelsPerEdge"), TEXT("r.RayTracing.Enable"),
		TEXT("r.Shadow.Virtual.Clipmap.FirstLevel"), TEXT("r.Shadow.Virtual.SMRT.RayCountLocal"), TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal"), TEXT("r.VolumetricFog"),
	};
	FString Out;
	for (const TCHAR* Name : Names)
	{
		const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name);
		Out += FString::Printf(TEXT(" %s=%s"), Name, V ? *V->GetString() : TEXT("fehlt"));
	}
	return Out;
}

void UAntUserSettings::ApplyAtStart(UWorld* World)
{
#if UE_BUILD_SHIPPING
	// Allererster Start des fertigen Spiels: gleich passend zum PC einstellen
	if (!bTouched)
	{
		SetVSyncEnabled(true); // ohne Grenze rechnet eine starke Karte weit mehr Bilder, als der Bildschirm zeigt
		AutoDetect(World);
		return;
	}
#endif
	if (!bTouched) return;
	// Fenster und Auflösung hat Unreal beim Start schon gesetzt (auch -ResX/-windowed), nur den Rest anwenden
	ApplyRest();
	ApplyWorld(World);
	UE_LOG(LogAntSettings, Display, TEXT("Grafikstufe: %s"), LevelName(Preset()));
}

// Konsole: ant.grafik [0-3]
static FAutoConsoleCommandWithWorldAndArgs GAntCmdGrafik(
	TEXT("ant.grafik"), TEXT("ant.grafik [0-3|auto]: Grafikstufe niedrig, mittel, hoch, sehr hoch oder passend zum PC (ohne Angabe: Stand zeigen)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
		UAntUserSettings* S = UAntUserSettings::Get();
		if (!S) return;
		if (Args.Num() > 0 && Args[0].IsNumeric())
		{
			S->SetPreset(FCString::Atoi(*Args[0]));
			S->ApplyAndSave(W);
		}
		else if (Args.Num() > 0 && Args[0] == TEXT("auto")) S->AutoDetect(W);
		UE_LOG(LogAntSettings, Display, TEXT("Grafikstufe: %s, in Unreal:%s"), UAntUserSettings::LevelName(S->Preset()), *UAntUserSettings::EngineState());
	}));
