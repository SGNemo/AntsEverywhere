// Das Terrarium: rechnet die Simulation (SimCore) und zeigt Sand, Ameisen, Brut, Duftspuren, Honig,
// Glaskasten und Tisch. Gegenstück zu AntSimulation.cs im Unity-Prototyp.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tasks/Task.h"
#include "AntTerrarium.generated.h"

class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;
class UAntCreaturesComponent;
class UAntHabitatComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UPointLightComponent;
class USpotLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FAntSimState;
struct FMeshMode;
struct FAntSaveJob;
namespace AntSim { struct SoilSettings; struct AntSettings; struct MotionSettings; struct CutInfo; }

UENUM(BlueprintType)
enum class EAntNestStart : uint8
{
	Vorne = 0 UMETA(DisplayName = "Vorne an der Scheibe"),
	Zufaellig = 1 UMETA(DisplayName = "Zufällig"),
};

UCLASS()
class ANTSEVERYWHERE_API AAntTerrarium : public AActor
{
	GENERATED_BODY()

public:
	AAntTerrarium();
	virtual ~AAntTerrarium();

	// ---------------------------------------------------------------- Einstellungen (Bedienfeld / Details)
	/// Nest-Nummer: gleiche Nummer = gleiches Nest. 0 = zufällig beim Start.
	UPROPERTY(EditAnywhere, Category = "Ameisen") int32 NestNumber = 0;
	/// Ziel-Koloniegröße (oder feste Anzahl, wenn die Kolonie nicht wächst).
	UPROPERTY(EditAnywhere, Category = "Ameisen") int32 AntCount = 0;
	UPROPERTY(EditAnywhere, Category = "Ameisen") bool bColonyGrows = true;
	UPROPERTY(EditAnywhere, Category = "Ameisen") EAntNestStart NestStart = EAntNestStart::Vorne;

	/// Rundes Glas (Zylinder) mit gleicher Grundfläche statt des Kastens. Gilt ab dem nächsten Neustart.
	UPROPERTY(EditAnywhere, Category = "Ameisen") bool bRoundGlass = false;

	/// Aus: Königin und die letzten Arbeiterinnen sterben nicht (Startmenü).
	UPROPERTY(EditAnywhere, Category = "Ameisen") bool bColonyCanDie = true;
	/// Gründung im Reagenzglas (AAntIntro): der nächste Neustart setzt die Königin mit der Brut von FoundingDays Tagen ein.
	/// Aus = fertige kleine Kolonie nach dem ersten Winter.
	UPROPERTY(EditAnywhere, Category = "Ameisen") bool bFoundingStart = false;
	UPROPERTY(EditAnywhere, Category = "Ameisen") float FoundingDays = 0.f;

	/// 1 = Echtzeit.
	UPROPERTY(EditAnywhere, Category = "Zeit") float TimeScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Zeit") bool bPaused = false;
	/// So viel Rechenzeit (ms) bekommen Simulation und Sand-Neubau pro Bild. Beide laufen auf Hintergrund-Threads,
	/// während Unreal das Bild zeichnet; reicht die Zeit nicht, wird der Zeitraffer gedeckelt statt die Bildrate.
	UPROPERTY(EditAnywhere, Category = "Zeit") float SimBudgetMs = 13.f;
	/// Helfer-Fäden der Simulation, 0 = Einstellung ant.faeden (nur ant.bench ändert das).
	int32 SimThreads = 0;
	/// Höchstens so viele geänderte Sand-Chunks werden je Durchlauf neu gebaut (parallel im Hintergrund).
	UPROPERTY(EditAnywhere, Category = "Zeit") int32 MaxChunksPerFrame = 16;

	UPROPERTY(EditAnywhere, Category = "Ansicht") bool bShowPheromones = false;
	UPROPERTY(EditAnywhere, Category = "Ansicht") bool bXRay = false;
	/// Im Röntgen-Modus wird das Raumlicht auf diesen Anteil gedimmt und das Zimmer ausgeblendet, damit die Gänge sichtbar bleiben.
	UPROPERTY(EditAnywhere, Category = "Ansicht") float XRayLightScale = 0.15f;
	/// Helligkeit der Röntgen-Gänge (Material-Parameter Strength).
	UPROPERTY(EditAnywhere, Category = "Ansicht") float XRayStrength = 0.5f;
	/// Nestlicht: öffnet die Erde von der Kameraseite aus genau bis in die Kammern und beleuchtet sie warm, das Zimmer wird
	/// abends dunkel. Nur das Bild ändert sich, Nest und Simulation nicht (SimCore NestWindow).
	UPROPERTY(EditAnywhere, Category = "Ansicht") bool bNestLight = false;
	/// Raumlicht im Nestlicht (Anteil) und Helligkeit der Kammern (ant.nestlicht <Kammern> <Raum>).
	UPROPERTY(EditAnywhere, Category = "Ansicht") float NestRoomScale = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Ansicht") float NestGlow = 1.f;
	/// Aus = einfarbiger Sand (schneller, zeigt die Form deutlicher).
	UPROPERTY(EditAnywhere, Category = "Ansicht") bool bRealisticSand = true;
	/// Schnitt: 0 vorne, 1 links, 2 hinten, 3 rechts, 4 oben; Tiefe in Zellen (mm).
	UPROPERTY(EditAnywhere, Category = "Ansicht") int32 CutSide = 0;
	UPROPERTY(EditAnywhere, Category = "Ansicht") int32 CutDepth = 0;
	/// Bis zu dieser Entfernung (cm) bekommen Ameisen Beine und Fühler.
	UPROPERTY(EditAnywhere, Category = "Ansicht") float DetailDistance = 0.f;

	// ---------------------------------------------------------------- Materialien (vom Aufbau-Skript gesetzt)
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> SandMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> XRayMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> GlassMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> TableMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> AntMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> CallowMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> BroodMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> GrainMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> HoneyMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> FrameMaterial;
	/// Leuchtende Punkte der Duftspur-Ansicht (Parameter "Color").
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> PheromoneMaterial;

	/// Ordner, in dem das Aufbau-Skript (Content/Python/ae_aufbau.py) die Materialien anlegt. Leere Felder oben
	/// werden beim Start von dort geladen (M_Sand, M_Roentgen, M_Glas, ...).
	/// Helligkeit des Zimmers für sein Spiegelbild in den Scheiben (UAntHabitatComponent, folgt der Tageszeit)
	void SetRoomLight(float Brightness);
	/// Umgebung "Natur": Waldboden statt Holztisch, keine grünen Glaskanten, Scheiben fast ohne Spiegelung (UAntHabitatComponent)
	void SetNature(bool bOn);
	bool bNature = false;
	bool bTableUp = false;
	float GroundDrop = 0.f; // so tief liegt der Boden gerade unter seinem Platz im Zimmer (cm)
	/// Blendet ein, was zu Umgebung und Röntgen gehört (Glasboden, Kanten, Erdsockel, Erdblock, Tischhöhe).
	void ApplySurroundings();
	float RoomLight = 0.2f;
	/// Stärke der Spiegelung in den Scheiben (ant.spiegelung, 0 = aus)
	float Mirror = 1.f;

	static constexpr const TCHAR* MaterialFolder = TEXT("/Game/AntsEverywhere/Materialien");

	// ---------------------------------------------------------------- Aktionen
	/// Neu anlegen. Die bisherige Kolonie wird vorher gespeichert (bKeepColony).
	UFUNCTION(BlueprintCallable, Category = "Ameisen") void Restart();

	// ---------------------------------------------------------------- Spielstand (Dateien: Private/AntSave)
	/// Kolonie von selbst speichern: alle AutoSaveSeconds, vor einem Neustart und beim Beenden. Das Startmenü schaltet
	/// es ein; Messungen und Bildschirmfotos ohne Menü lassen so keine Spielstände liegen.
	bool bKeepColony = false;
	UPROPERTY(EditAnywhere, Category = "Spielstand") float AutoSaveSeconds = 300.f;
	/// Beim nächsten Durchlauf speichern, ganz im Hintergrund (Knopf, Konsole).
	void RequestSave() { bSaveNow = bKeepColony = true; }
	/// Sofort speichern (hält das Bild an). Das Schreiben läuft im Hintergrund weiter, bWait wartet darauf.
	void SaveColony(bool bWait = false);
	/// Gespeicherte Kolonie laden. Ergebnis: AntSim::SaveError; bei einem Fehler läuft die bisherige weiter.
	int32 LoadColony(const FString& Id);
	/// Name des Spielstands der laufenden Kolonie, leer = noch nie gespeichert.
	const FString& ColonySave() const { return ColonyId; }
	/// "Zuletzt gespeichert vor 3 Minuten" fürs Bedienfeld.
	FString SaveText() const;
	/// Zählt geladene Kolonien (Bedienfeld und Kamera richten sich danach neu aus).
	int32 LoadCount = 0;

	/// Einstellungen, mit denen InitSimulation die Simulation anlegt (Bedienfeld und ant.set).
	void FillSettings(AntSim::SoilSettings& Soil, AntSim::AntSettings& Ants, AntSim::MotionSettings& Motion) const;

	/// Simulationswert setzen (Namen wie in SimCore/SettingsTable, z. B. "digChance" oder "soil.slideRate").
	/// Gilt sofort für die laufende Simulation (soweit der Kern ihn live liest) und bleibt bei jedem Neustart erhalten.
	bool ApplySimSetting(const FString& Key, const FString& Value, FString& OutError);
	/// Alle mit ApplySimSetting gesetzten Werte (Schlüssel = Wert).
	const TMap<FString, FString>& SimSettingOverrides() const { return SettingOverrides; }
	void ClearSimSettingOverrides() { SettingOverrides.Reset(); }
	/// Aktueller Wert eines Simulationswerts als Text. false = unbekannter Name (OutValue = Fehlertext).
	bool GetSimSetting(const FString& Key, FString& OutValue) const;
	/// Alle Simulationswerte (Name = Wert, je Zeile).
	FString ListSimSettings() const;
	UFUNCTION(BlueprintCallable, Category = "Ameisen") void WaterCenter();
	/// Eingriff des Halters (zucker, insekt, wasser, befeuchten, heizen <°C>, stoeren, winter, abfall), siehe
	/// UAntHabitatComponent::KeeperHelp. Wartet auf die Simulation. OutMessage = Text fürs Bedienfeld/Konsole.
	bool KeeperAction(const FString& Action, float Value, FString& OutMessage);
	UFUNCTION(BlueprintCallable, Category = "Ameisen") void DryOut();
	/// Gießt dort, wo der Strahl (Welt) die Erde trifft. false = nichts getroffen.
	bool WaterAtRay(const FVector& Origin, const FVector& Dir);
	/// Erste sichtbare Bodenzelle entlang eines Strahls (im Röntgenbild: erster Gang). Gibt Weltpunkt zurück.
	bool RaycastSoil(const FVector& Origin, const FVector& Dir, FVector& OutHit) const;
	/// Schärfe der Kamera nachführen (setzt die Kamera). bWantFocus = Makro-Unschärfe ist an.
	bool bWantFocus = false;
	/// Tiefe (cm entlang der Blickachse) der Ameise in der Bildmitte, 0 = dort ist keine. Gilt für das letzte Bild.
	float FocusAntDepth = 0.f;
	float FocusNear = 0.f, FocusFar = 0.f; // dieser Tiefenbereich soll scharf sein: Beine und Nachbarn im Klumpen
	float FocusRockDepth = 0.f; // gezeichnete Oberfläche eines Steins oder Stamms in der Bildmitte (cm), 0 = keiner

	// ---------------------------------------------------------------- Kamera im Nest (AntRideCam.h)
	/// Mitlaufen: Die Kamera sitzt auf dieser Ameise. bQueen = Königin, sonst eine zufällige Arbeiterin (jedes Mal eine andere).
	/// false = keine da.
	bool StartRide(bool bQueen);
	/// Zuschauen statt mitlaufen: 1 = Königin und ihre Ammen, 2 = Brut, die gerade gepflegt wird. false = nichts davon da.
	bool StartWatch(int32 What);
	bool IsWatching() const { return RideAnt >= 0 && WatchWhat != 0; }
	/// 1 = schaut der Königin zu, 2 = der Brut, 0 = keinem von beiden
	int32 Watched() const { return RideAnt >= 0 ? WatchWhat : 0; }
	void StopRide();
	bool IsRiding() const { return RideAnt >= 0; }
	/// Stirnlampe auf Prüfbildern im Nest heller, sonst sieht man die Königin kaum (ant.foto).
	float PhotoLamp() const { return PhotoAnt >= 0 ? 2.2f : 1.f; }
	bool IsRidingQueen() const { return RideAnt >= 0 && bRideQueen && WatchWhat == 0; }
	/// Prüfbild (Konsole ant.foto): hält an, stellt die freie Kamera an eine Ameise und räumt weg, was davor steht.
	/// Kind 0 = Ameise auf der Erde, 1 = ihre Füße, 2 = ganze Königin, 3 = ihr Hals. Cm = Abstand (0 = Vorgabe).
	/// bSame = dieselbe Ameise wie beim letzten Mal (für Bilder aus mehreren Abständen). false = keine da.
	bool TakePhoto(int32 Kind, float Cm, bool bSame);
	/// Umsehen (Grad gegen die Laufrichtung) und Abstand hinter der Ameise (cm, 0 = aus ihrer Sicht).
	float RideYaw = 0.f, RidePitch = 0.f, RideBack = 0.f;
	bool bQueenWhole = false; // Königin gerade aus Abstand, ganz im Bild
	float RideDark = 0.f, RideWait = 0.f; // schwarz (0 bis 1), solange sich beim Aufsitzen die Grube schließt
	float RideLift = 0.f; // cm über dem Platz auf der Ameise, solange sie durch Moos läuft
	/// Freier Flug: Schritt von einem Punkt aus (Welt), der an der Erde entlanggleitet.
	FVector FlyMove(const FVector& From, const FVector& Move) const;
	/// 0..1 weich: Die Kamera ist unter der Erde (dann leuchten die Kammern und das Lämpchen an der Kamera).
	float CloseWait = 0.f; // so lange wartet das Schließen schon auf die Kamera (s)
	float Inside = 0.f;

	// ---------------------------------------------------------------- Anzeige-Werte fürs Bedienfeld
	/// Texte fürs Bedienfeld (werden jedes Bild zwischengespeichert, weil die Simulation nebenher weiterrechnet).
	FString StatusText() const { return CachedStatus; }
	FString ColonyText() const { return CachedColony; }
	/// Ameisen mit den meisten Sammelgängen (Nummer, Gänge, was sie tut), fürs Log.
	FString ForagerText(int32 Top) const;
	double SimulatedSeconds() const;
	uint32 SeedUsed() const;
	float EffectiveSpeed = 0.f;
	float SimMilliseconds = 0.f;

	// ---------------------------------------------------------------- Messwerte des letzten Bildes (ant.bench, ant.perf)
	struct FFramePerf
	{
		int32 SimTicks = 0;        // Simulations-Ticks, die im letzten Hintergrund-Durchlauf gerechnet wurden
		float SimTaskMs = 0.f;     // so lange hat dieser Durchlauf gerechnet (Hintergrund-Thread)
		float SimWaitMs = 0.f;     // so lange musste das Bild auf die Simulation warten (Spiel-Thread)
		float RemeshMs = 0.f;      // fertige Sand-/Röntgen-Chunks hochladen (Spiel-Thread)
		float MeshBuildMs = 0.f;   // Chunks bauen (Hintergrund, parallel)
		int32 RemeshChunks = 0;
		int32 DirtyChunksLeft = 0; // noch offene Chunks
		float CreaturesMs = 0.f;   // Beine, Auswahl, Instanzen der Ameisen (Spiel-Thread)
		float BodyMs = 0.f;        // Körper bewegen (Hintergrund, mit den Sim-Ticks)
		float PheromoneMs = 0.f;
		float NestMs = 0.f;        // Nestlicht: Lampen, Öffnung, Krümel (Spiel-Thread)
		float HabitatMs = 0.f;     // Deko, Erdwand, Schalen, Licht (Spiel-Thread, zählt in CreaturesMs mit)
	};
	FFramePerf Perf;
	/// Wartet, bis der Hintergrund-Durchlauf der Simulation fertig ist. Vor jedem Schreiben in die Simulation aufrufen.
	void WaitForSim() const;
	/// Ameise unter der Erde, die am dichtesten an der vorderen Scheibe ist (Welt). Nur, solange die Simulation steht (WaitForSim).
	bool FrontAnt(FVector& OutWorld) const;
	UAntCreaturesComponent* GetCreatures() const { return Creatures; }
	UAntHabitatComponent* GetHabitat() const { return Habitat; }
	/// Mittelpunkt und Größe des Erdblocks in Weltkoordinaten (für die Kamera).
	/// Which: 0 = erstes Terrarium, 1 = zweites (angestecktes), 2 = beide zusammen. Ohne zweites gilt immer das erste.
	FVector BlockCenter(int32 Which = 0) const;
	FVector BlockSize(int32 Which = 0) const;
	float GroundHeight() const; // mittlere Höhe der Erde über der Unterkante (cm)
	/// Steckt ein zweites Terrarium am Schlauch?
	bool IsConnected() const;
	/// Zweites Terrarium rechts mit einem Schlauch anstecken: dieselbe Kolonie läuft hinüber und breitet sich aus.
	/// Bleibt bis zum Neustart. OutMessage = Text fürs Bedienfeld/Konsole.
	bool AttachTerrarium(FString& OutMessage);
	float SoilTopWorldZ() const;
	/// Höhe der Tischplatte (Welt).
	float TableTopWorldZ() const;
	/// Grund des Erdabbruchs in der Umgebung "Natur": So weit unter der Tischplatte liegt dort der Waldboden.
	static constexpr float NatureDepth = 26.f; // cm
	float NatureGroundWorldZ() const { return TableTopWorldZ() - NatureDepth; }
	/// Solange das Reagenzglas auf dem Tisch liegt (Intro), bleibt der Boden auch in der Natur oben.
	void KeepTableUp(bool bUp);

	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return false; }

	/// Schnitt und Öffnung, wie Erde, Duft und Mausstrahl sie gerade benutzen.
	AntSim::CutInfo CurrentCut() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void InitSimulation();
	/// Sim ist neu (angelegt oder geladen): Glas, Tisch und Sand passend dazu aufbauen.
	void ShowSimulation();
	TSharedPtr<FAntSaveJob> NewSaveJob();
	void WriteSave(TSharedPtr<FAntSaveJob> Job);
	/// Ist das Schreiben fertig? Ergebnis übernehmen.
	void FinishSave();
	/// Vor Neustart, Laden und Beenden: die laufende Kolonie sichern, wenn sie schon so lange lebt oder gespeichert ist.
	bool KeepBeforeLeaving(double MinSimSeconds, bool bWait);
	void BuildStaticParts();
	/// Alle Sand-/Röntgen-Meshes verwerfen und sofort neu bauen (Start, Anstecken). Nur ohne laufende MeshTask.
	void RebuildAllChunks();
	/// Breite von links bis rechts in Zellen: x0 = erste Zelle, Rückgabe = Anzahl (Which wie BlockCenter).
	int32 BlockCells(int32 Which, int32& OutX0) const;
	void ApplyMaterials();
	void LoadDefaultMaterials();
	void UploadChunkMeshes();
	/// Lädt eine ganze Stufe der Öffnung über mehrere Bilder unsichtbar hoch und zeigt sie dann auf einmal. true = fertig.
	bool UploadStep();
	/// Angefangene Stufe verwerfen, ihre Chunks werden neu gebaut.
	void DropStep();
	FMeshMode CurrentMeshMode() const;
	UProceduralMeshComponent* ChunkMesh(bool bForXRay, int32 Chunk, int32& OutSection, bool bNext = false);
	void SyncChunkVisibility();
	void LaunchSim(float DeltaSeconds);
	void CacheTexts();
	FString BuildStatusText() const;
	FString BuildColonyText() const;
	void DrawAnts(float BodyDt);
	void DrawPheromones();
	void SetInstances(UInstancedStaticMeshComponent* C, const TArray<FTransform>& T);
	UInstancedStaticMeshComponent* MakeISM(const TCHAR* Name, UStaticMesh* Mesh, bool bShadows);
	UMaterialInterface* Colored(UMaterialInterface* Preferred, const FLinearColor& Color, bool bEmissive = false);

	/// Simulation (reines C++). Roher Zeiger statt unique_ptr: der von Unreal erzeugte Code kennt FAntSimState nicht.
	FAntSimState* Sim = nullptr;
	void FreeSim();
	double TickAccumulator = 0.0;
	FString ColonyId;
	TSharedPtr<FAntSaveJob> CaptureJob; // Momentaufnahme im laufenden SimTask
	TSharedPtr<FAntSaveJob> WriteJob;   // wird gerade geschrieben
	UE::Tasks::FTask SaveTask;
	double AutoSaveClock = 0.0, SavedSimSeconds = -1.0;
	double SavedAt = 0.0; // FPlatformTime::Seconds, 0 = noch nicht gespeichert
	bool bSaveFailed = false, bSaveNow = false;
	mutable UE::Tasks::FTask SimTask;
	UE::Tasks::FTask MeshTask;        // Sand-Chunks bauen (eigene Aufgabe, darf über mehrere Bilder laufen)
	int32 PendingTicks = 0;        // vom laufenden Durchlauf gerechnete Ticks (gilt nach WaitForSim)
	double PendingTaskMs = 0.0;
	double LastBodyMs = 0.0;
	FString CachedStatus, CachedColony;
	float TextTimer = 0.f;
	int32 LastCutSide = -1, LastCutDepth = -1;
	int32 RideAnt = -1;
	bool bRideQueen = false;
	int32 PhotoAnt = -1, LastPhotoAnt = -1; // Tier auf dem Prüfbild (-1 = keins)
	float PhotoClear = 0.f;
	FVector PhotoLook = FVector::ZeroVector; // Zielpunkt der Kamera, Raum des Terrariums
	int32 WatchWhat = 0;     // StartWatch
	int32 WatchBrood = -1;   // dieses Stück Brut ist im Bild
	float WatchIdle = 0.f;   // so lange (s) kümmert sich schon keine mehr darum
	/// Worauf die Zuschau-Kamera blickt (im Terrarium, cm). false = nichts da.
	bool WatchPoint(float DeltaSeconds, FVector& Out);
	int32 CutBeforeRide = 0; // Der Schnitt ist beim Mitlaufen zu, danach wieder wie vorher
	/// Mitlauf-Kamera ein Bild weiter; setzt die Kamera, bevor die Ameisen für dieses Bild gezeichnet werden.
	void UpdateRide(float DeltaSeconds);
	float NestOpen = 0.f;    // 0..1, blendet Öffnung und Licht auf
	float NestSent = 0.f;    // zuletzt in Auftrag gegebene Stufe davon
	float FillGlow = 0.f;    // Licht von vorn, bleibt bis das Loch zu ist
	FVector FillGoal = FVector::ZeroVector, FillAim = FVector::ZeroVector; // wo es steht, wohin es leuchtet
	int32 GrubeShown = -2;   // Seite der Öffnung, die M_Sand kennt (-1 = zu)
	float NestTimer = 0.f;   // bis zum nächsten Nachrechnen der Öffnung (das Nest wächst weiter)
	/// Nestlicht ist ganz zu: seine ausgeblendeten Bauteile nach und nach entfernen.
	void TidyNestLight();
	void UpdateNestLight(float DeltaSeconds);
	bool bXRayShown = false;
	/// Zimmer-Hintergrund im Röntgen-Modus ausblenden (das Licht dimmt UAntHabitatComponent).
	void ApplyXRayLighting(bool bOn);
	bool bRealisticShown = true;
	TMap<FString, FString> SettingOverrides;
	int32 PheromoneFrame = 0;
	int32 FocusAnt = -1, FocusFrame = 0;
	void UpdateFocusAnt(const FVector& CamWorld, const FVector& FwdWorld, float FovDeg);

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SandMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> XRayMesh;
	/// Ein eigenes Mesh je Chunk (Kinder von SandMesh/XRayMesh): ändert sich ein Chunk, lädt Unreal nur ihn neu hoch
	/// (früher: alle 168 Abschnitte einer Komponente bei jeder Änderung = Lag-Spitzen beim Graben).
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> SandChunks;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> XRayChunks;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> SandNext; // nächste Stufe der Öffnung, noch unsichtbar
	/// Ameisen, Königin, Brut, Honig, getragene Krümel (Private/Ants, Thread "Ameisen in Unreal darstellen")
	UPROPERTY(VisibleAnywhere, Category = "Ameisen") TObjectPtr<UAntCreaturesComponent> Creatures;
	/// Feste Umgebung: Schalen, Futter, Pflanze, Heizmatte, Tag/Nacht-Licht, Anzeigen (AntHabitatComponent)
	UPROPERTY(VisibleAnywhere, Category = "Umgebung") TObjectPtr<UAntHabitatComponent> Habitat;
	/// Warme Lämpchen in den Kammern (Nestlicht), werden bei Bedarf angelegt.
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> NestLamps;
	/// Weicher Schein von außen in die Öffnung, ohne Schatten: sonst liegt sie unter der Grasnarbe schwarz da.
	UPROPERTY() TObjectPtr<USpotLightComponent> NestFill;
	UPROPERTY() TObjectPtr<USpotLightComponent> NestSky;   // schwaches Himmelslicht in der Grube, ohne Schatten
	bool bBruch = false; // Krümel und Wurzeln auf der offenen Erde stehen
	int32 BruchStep = -1; // so weit sind sie aufgestellt, -1 = fertig
	int32 FramedSide = -1;                  // Seite, für die sie das tat
	bool bNestFramed = false;               // die Kamera ist für diese Öffnung schon ans Nest gefahren
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> TrailMarks;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DigMarks;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> FoodMarks;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Boxes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Table;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Plinths;  // Natur: Erde unter dem Becken
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SoilGhosts;   // Röntgen: Umriss der Erde
	UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> GlassPanes;
	/// Rundes Glas (AntRoundGlass.cpp): Wände, dazu Rand, Boden und Matte
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> RoundWalls;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> RoundBases;
	/// Scheiben ein- oder ausblenden (Röntgen)
	void ShowGlass(bool bOn);

	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BasicMaterial;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;
	/// Röntgen-Material mit der Höhe der Erdoberfläche (Farbe = Tiefe darunter).
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> XRayInstance;
	/// M_Sand der Erde im Becken: kennt dessen Grenzen, damit sie in der Natur ohne Rand in die Erde ringsum übergeht.
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SandShown;
	/// Einfarbiger Sand (Schalter "realistischer Sand" aus, oder M_Sand fehlt).
	UPROPERTY() TObjectPtr<UMaterialInterface> PlainSand;
};
