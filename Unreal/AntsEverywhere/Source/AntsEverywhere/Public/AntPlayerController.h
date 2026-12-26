// Bedienung: Maus/Tasten für Kamera und Simulation, dazu das Bedienfeld (Slate, ohne Editor-Assets).
#pragma once
#include "CoreMinimal.h"
#include "AntHintFlow.h"
#include "GameFramework/PlayerController.h"
#include "AntPlayerController.generated.h"

class AAntTerrarium;
class AAntCameraPawn;
class AAntIntro;
class SWidget;

UCLASS()
class ANTSEVERYWHERE_API AAntPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AAntPlayerController();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float DeltaTime) override;

	AAntTerrarium* Terrarium() const;
	AAntCameraPawn* Cam() const;
	/// Startmenü, Hochzeitsflug und Reagenzglas (nullptr = nicht angelegt).
	AAntIntro* Intro() const { return IntroActor.Get(); }
	/// Startmenü oder Film beenden, das Terrarium zeigen (Konsolenbefehle, Messungen).
	static void LeaveIntro(UWorld* World);

	// vom Bedienfeld benutzt
	static constexpr int32 NumSpeeds = 5;
	static float SpeedValue(int32 I);
	void SetSpeed(int32 I);
	/// Eine Stufe schneller (D > 0) oder langsamer, ausgehend vom wirklichen Tempo (auch nach ant.speed).
	void ChangeSpeed(int32 D);
	void ViewSide(int32 S);
	void ResetCamera();
	/// Welches Terrarium die Kamera zeigt: 0 = erstes, 1 = zweites (angestecktes), 2 = beide.
	void ViewTerrarium(int32 Which);
	int32 ShownTerrarium = 0;
	/// Frei durchs Terrarium und in die Gänge fliegen (Taste F).
	void FlyCamera();
	/// Auf der Königin (K) oder einer zufälligen Ameise (J) mitlaufen; J noch einmal nimmt eine andere.
	void RideAnt(bool bQueen);
	/// Bei der Pflege zuschauen: 1 = Königin, 2 = Brut (Konsole: ant.kamera pflege | brut).
	void WatchCare(int32 What);
	/// Zurück zur Kamera, die um das Terrarium kreist.
	void LeaveCloseCamera();
	/// Zweites Terrarium mit dem Schlauch anstecken und beide zeigen.
	void AttachTerrarium();
	/// Übersicht der Tasten und Ansichten offen (Taste H); Kamera und Tasten des Spiels ruhen dann.
	bool bShowHelp = false;
	/// Kurze Hinweise beim ersten Spielen; an/aus und schon Gesehenes merkt sich GameUserSettings.ini.
	AntHints::Flow Hints;
	/// Gerade ist einer zu sehen (nicht unter Menü, Film, Einstellungen oder beim Messen).
	bool bHintVisible = false;
	void DismissHint();
	void SetHints(bool bOn);
	void RepeatHints();
	/// Einstellungsmenü offen (Taste O); Kamera und Tasten des Spiels ruhen dann.
	bool bShowSettings = false;
	/// Schatten aller Lichter an/aus.
	bool bShadows = true;
	void SetShadows(bool bOn);
	/// Bilder pro Sekunde (geglättet) für die Statuszeile.
	float Fps = 0.f;
	bool bCollapsed = false;
	FString LastAction;
	/// Spiel beenden; die laufende Kolonie speichert sich dabei von selbst (AAntTerrarium::EndPlay).
	void QuitGame();
	/// Versionsnummer aus Config/DefaultGame.ini (ProjectVersion), steht im Startmenü und unter Einstellungen > Über das Spiel.
	static FString GameVersion();
	/// Sprache aller Texte umschalten (Deutsch/Englisch) und merken.
	void SetLanguage(bool bEnglish);
	int32 AntCountSetting = 0;

private:
	TSharedPtr<SWidget> Hud;
	TSharedPtr<SWidget> IntroHud;
	TSharedPtr<SWidget> SettingsMenu;
	TSharedPtr<SWidget> HelpMenu;
	void LoadHints();
	void SaveHints() const;
	void TickHints(float DeltaTime, bool bFree);
	bool bHintsAllowed = true;
	TWeakObjectPtr<AAntIntro> IntroActor;
	/// Tasten und Maus, solange Menü, Film oder Glas zu sehen sind.
	void IntroInput(AAntIntro& I);
	/// Tasten und Maus beim Fliegen und Mitlaufen.
	void CloseCameraInput(float DeltaTime);
	FVector FlyVelocity = FVector::ZeroVector;
	float DragTravel = 0.f;
	bool bLeftWasDown = false;
	bool bEscPressed = false; // in diesem Bild neu gedrückt
	bool bEscHeld = false;
	int32 FocusFrame = 0;
	int32 SeenLoads = 0;
};
