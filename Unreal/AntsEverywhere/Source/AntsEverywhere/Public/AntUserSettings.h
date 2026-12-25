// Gespeicherte Einstellungen des Spielers (Grafik, Fenster). Unreal legt sie in Saved/Config/.../GameUserSettings.ini ab.
// Eingetragen in DefaultEngine.ini (GameUserSettingsClassName). Oberfläche dazu: Private/Menu/AntSettingsMenu.cpp.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "Scalability.h"
#include "AntUserSettings.generated.h"

/// Einzelregler im Reiter Grafik. Stufen immer 0 = niedrig .. 3 = sehr hoch.
enum class EAntGrafik : uint8 { Licht, Schatten, Texturen, Kanten, Effekte };

/// Alle Regler, die eine Grafikstufe ausmachen.
struct FAntGrafikWerte
{
	int32 Licht, Schatten, Texturen, Kanten, Effekte, Scale, Legs;
	float Budget;
};

UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class ANTSEVERYWHERE_API UAntUserSettings : public UGameUserSettings
{
	GENERATED_BODY()
public:
	/// nullptr, falls die Klasse in DefaultEngine.ini nicht eingetragen ist.
	static UAntUserSettings* Get();

	static constexpr int32 NumLevels = 4; // niedrig, mittel, hoch, sehr hoch (= so, wie das Spiel gebaut ist)
	static const TCHAR* LevelName(int32 N);

	/// Gesamtstufe 0..3, −1 = eigene Mischung.
	int32 Preset() const;
	void SetPreset(int32 N);
	int32 Level(EAntGrafik What) const;
	void SetLevel(EAntGrafik What, int32 N);

	/// Innere Auflösung in Prozent, 0 = Unreal entscheidet (Vorgabe).
	int32 GetRenderScale() const { return RenderScale; }
	void SetRenderScale(int32 Percent) { RenderScale = Percent; bTouched = true; }
	/// So viele Ameisen nahe der Kamera haben bewegliche Beine und Fühler.
	int32 GetLegAnts() const { return LegAnts; }
	void SetLegAnts(int32 N) { LegAnts = N; bTouched = true; }
	/// Rechenzeit der Simulation je Bild (ms): kleiner = flüssigeres Bild, größer = schnellerer Zeitraffer.
	float GetSimBudget() const { return SimBudget; }
	void SetSimBudget(float Ms) { SimBudget = Ms; bTouched = true; }
	void MarkTouched() { bTouched = true; }
	/// Umgebung des Terrariums: true = Natur (Wald, Vorgabe), false = Zimmer. Gehört zu keiner Grafikstufe.
	bool IsNature() const { return bNature; }
	void SetNature(bool bOn) { bNature = bOn; }
	/// Fenster oder Auflösung wurden verstellt: nur dann fasst das nächste Anwenden das Fenster an.
	void MarkWindow() { bTouched = true; bWindowChanged = true; }
	/// Was Unreal gerade wirklich eingestellt hat (fürs Log, damit man sieht, ob eine Stufe ankommt).
	static FString EngineState();

	/// Misst Prozessor und Grafikkarte (einige Sekunden Stillstand) und stellt die passende Stufe ein.
	void AutoDetect(UWorld* World);
	/// Für Messungen (ant.bench stufen): Stufe N ohne Speichern anwenden, FPS-Grenze und VSync aus. N < 0 stellt alles zurück.
	void TestLevel(UWorld* World, int32 N);

	/// Alles auf die Vorgabe zurück (Stufe "sehr hoch", Vollbild).
	void ResetAll();
	/// Sofort anwenden und speichern.
	void ApplyAndSave(UWorld* World);
	/// Beim Spielstart: gespeicherte Werte anwenden. Tut nichts, solange nie etwas verstellt wurde.
	void ApplyAtStart(UWorld* World);
	/// Beim Spielende: im Editor dessen eigene Grafikstufe zurückgeben.
	void RestoreEditor();

	/// Jedes Bild: höchstens QuietFps Bilder je Sekunde, solange es ruhig zugeht (Startmenü, Fenster im Hintergrund);
	/// 0 = wieder die eigene Grenze des Spielers. Wird nicht gespeichert, im Editor und bei Messungen ohne Wirkung.
	void LimitFps(int32 QuietFps);

	virtual void SetToDefaults() override;

private:
	/// Eigene Stufen in Unreals Skalierungsgruppen eintragen (noch nicht anwenden).
	void FillEngine();
	void ApplyRest();
	void ApplyWorld(UWorld* World) const;
	void RememberEditor();

	UPROPERTY(config) bool bTouched = false;
	UPROPERTY(config) bool bNature = true;
	UPROPERTY(config) int32 LevelLicht = 3;
	UPROPERTY(config) int32 LevelSchatten = 3;
	UPROPERTY(config) int32 LevelTexturen = 3;
	UPROPERTY(config) int32 LevelKanten = 3;
	UPROPERTY(config) int32 LevelEffekte = 3;
	UPROPERTY(config) int32 RenderScale = 0;
	UPROPERTY(config) int32 LegAnts = 150;    // wie UAntCreaturesComponent::MaxDetailed
	UPROPERTY(config) float SimBudget = 13.f; // wie AAntTerrarium::SimBudgetMs

	int32* Slot(EAntGrafik What);
	FAntGrafikWerte Values() const;
	void SetValues(const FAntGrafikWerte& V);
	FAntGrafikWerte BeforeTest = {};
	bool bTesting = false, bTouchedBeforeTest = false;
	bool bWindowChanged = false;
	bool bFpsTaken = false;
	bool bEditorSaved = false;
	Scalability::FQualityLevels EditorLevels;
	float EditorMaxFps = 0.f;
	int32 EditorVSync = 0;
	float EditorMegaLights = 1.f;
};
