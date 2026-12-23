// Spielstart: der Hochzeitsflug auf der Sommerwiese (Film) und danach die Gründung im Reagenzglas auf dem Tisch vor dem
// Terrarium. Was wann wo ist, rechnet Private/Intro/Core (ohne Unreal, Vorschau in der Cloud: Tools/IntroLab); die Kolonie im
// Glas rechnet AntSim::FoundingTube. Dieser Actor zeichnet beides und hat dafür eigene Kamera und eigenes Licht.
// Die Wiese steht weit weg vom Zimmer und wird erst aufgebaut, wenn der Film startet.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AntIntro.generated.h"

class AAntTerrarium;
class UAntCreaturesComponent;
class UAntDekoComponent;
class UCameraComponent;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkyLightComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FAntIntroState;

UENUM()
enum class EAntIntroPhase : uint8
{
	Off,        // Terrarium spielt
	Menu,       // Startmenü liegt über dem Terrarium
	Loading,    // schwarz, Wiese wird aufgebaut
	Film,       // Hochzeitsflug
	Tube,       // Reagenzglas
	Moving,     // Blende ins Terrarium
};

UCLASS()
class ANTSEVERYWHERE_API AAntIntro : public AActor
{
	GENERATED_BODY()
public:
	AAntIntro();
	virtual ~AAntIntro();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/// Ein AAntIntro je Welt; wird beim ersten Aufruf angelegt.
	static AAntIntro* Get(UWorld* World, bool bCreate = true);

	EAntIntroPhase Phase() const { return CurPhase; }
	/// Filmzeit in Sekunden (für den Ton).
	float FilmSeconds() const { return FilmTime; }
	bool IsActive() const { return CurPhase != EAntIntroPhase::Off; }
	void OpenMenu();
	/// Startmenü: fertige kleine Kolonie. Beim ersten Menü läuft sie schon, später beginnt sie neu.
	void StartColony();
	/// Startmenü: zurück zum laufenden Terrarium.
	void BackToColony();
	/// Startmenü: gespeicherte Kolonie laden (erst nach dem nächsten Bild, damit "Wird geladen" zu sehen ist).
	void ContinueColony(int32 Index);
	/// Text zum gespeicherten Spiel Index (0 = zuletzt gespielt), leer = gibt es nicht.
	FString SavedLabel(int32 Index) const;
	/// "Wird geladen" oder warum es nicht ging, sonst leer.
	FString LoadMessage() const;
	/// Gibt es ein laufendes Spiel, zu dem man aus dem Menü zurück kann?
	bool CanReturn() const { return bPlayed; }
	/// Ein Spielstand ist gewählt und wird gleich geladen.
	bool IsLoading() const { return !LoadId.IsEmpty(); }
	/// Film ab Sekunde From; bHoldThere hält das Bild dort an (für Bildschirmfotos).
	void StartFilm(float From = 0.f, bool bHoldThere = false);
	/// Reagenzglas; Days > 0 = so viele Tage schon vergangen.
	void StartTube(float Days = 0.f);
	/// Film überspringen: weiter zum Reagenzglas.
	void SkipFilm();
	/// Königin und Brut ins Terrarium setzen (Neustart mit genau dieser Kolonie).
	void MoveIn();
	/// Alles beenden und das Terrarium zeigen, wie es ist.
	void Close();

	/// "Kolonie kann sterben" (Startmenü); gilt für das Glas und den nächsten Neustart des Terrariums.
	void SetColonyCanDie(bool bOn);
	bool ColonyCanDie() const;

	// ---------------------------------------------------------------- Reagenzglas
	float DaysPerSecond = 1.f;
	float TubeDays() const;
	int32 TubeWorkers() const;
	bool TubeReady() const;
	bool QueenAlive() const;
	FString TubeCounts() const;   // "12 Eier, 20 Larven, 5 Puppen"
	FString TubeStory() const;    // was gerade passiert
	void Orbit(float DYaw, float DPitch);
	void Zoom(float Factor);

	// ---------------------------------------------------------------- Anzeige (Slate)
	float Black() const { return BlackNow; }
	FString Caption() const { return CaptionText; }
	float CaptionAlpha() const { return CaptionNow; }

	/// Helligkeiten der Wiese (Konsole: ant.intro sonne|himmel|belichtung <Wert>)
	UPROPERTY(EditAnywhere, Category = "Intro") float SunLux = 9.f;
	UPROPERTY(EditAnywhere, Category = "Intro") float SkyBrightness = 2.2f;
	UPROPERTY(EditAnywhere, Category = "Intro") float ExposureBias = 0.26f;
	UPROPERTY(EditAnywhere, Category = "Intro") float TubeLampLux = 7.f;
	/// Spiegelungen auf Glas und Wasser (1 = normal).
	UPROPERTY(EditAnywhere, Category = "Intro") float GlassShine = 1.f;
	/// Aufheller im Film gegen das Gegenlicht (Faktor).
	UPROPERTY(EditAnywhere, Category = "Intro") float FillLight = 1.f;
	void ApplyLight();

private:
	void BuildMeadow();
	void BuildTube();
	void ShowMeadow(bool bOn);
	void ShowTube(bool bOn);
	/// Zimmerlicht aus, solange die Wiese zu sehen ist (Sonne und Himmel gelten sonst überall).
	void RoomLight(bool bOn);
	void TakeCamera(bool bOn);
	void TickFilm(float DeltaSeconds);
	void TickTube(float DeltaSeconds);
	void PauseTerrarium(bool bPause);
	void FindSaves();
	AAntTerrarium* Terrarium() const;
	UStaticMeshComponent* AddMesh(USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Mat, bool bShadow);
	UMaterialInterface* Mat(const TCHAR* Name) const;
	void SetLens(float Fov, float FocusCm, float ApertureCm);

	EAntIntroPhase CurPhase = EAntIntroPhase::Off;
	FString LoadId;
	int32 LoadWait = 0, LoadError = 0;
	FAntIntroState* State = nullptr; // Film, Glas (ohne Unreal-Typen im Kopf)
	float FilmTime = 0.f, FilmFrom = 0.f;
	int32 LoadFrames = 0;
	bool bPlayed = false, bHold = false, bWasReady = false, bRestarted = false, bMeadowBuilt = false, bTubeBuilt = false, bRoomDark = false, bHasCamera = false, bPausedByUs = false;
	float BlackNow = 0.f, Fade = 0.f, FadeWant = 0.f, CaptionNow = 0.f;
	FString CaptionText;
	float OrbitYaw = 0.f, OrbitPitch = 14.f, OrbitDist = 10.f;
	float CurYaw = 0.f, CurPitch = 14.f, CurDist = 10.f;

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneComponent> Meadow;
	UPROPERTY() TObjectPtr<USceneComponent> TubeRoot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> TubePlug;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> TubeShadow;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> GlassMaterials;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<USpotLightComponent> TubeLamp;
	UPROPERTY() TObjectPtr<UAntCreaturesComponent> Ants; // für Wiese und Glas, steht jeweils dort
	UPROPERTY() TObjectPtr<UAntDekoComponent> Parts;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SkyMaterial;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> MeadowPieces;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> TubePieces;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> RoomLights;
};
