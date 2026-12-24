// Mess-Strecke für Ruckler: Konsolenbefehl "ant.bench [ameisen] [quit]".
// Startet das Terrarium mit fester Nest-Nummer und fester Ameisenzahl neu und fährt eine feste Strecke ab
// (Normal, Zoomen, nah an der Scheibe, Zeitraffer 10/100/500, Röntgen, Zoomen im Zeitraffer, dazu Zeitraffer 100 mit 3, 5, 8 und 11 Helfer-Fäden). Jedes Bild wird
// gemessen; Ergebnis in Saved/AntBench/: bench_<zeit>.csv (je Bild) und bench_<zeit>.md (je Abschnitt,
// Mittel/P95/P99/Spitzen, Prozessor-Anteil des Spiels und fremder Programme, dazu die teuersten Simulations-Jobs). Mit "quit" beendet sich das Spiel danach,
// so lässt sich die Strecke ohne Bedienung starten:
//   UnrealEditor.exe AntsEverywhere.uproject -game -windowed -ResX=1920 -ResY=1080 -ExecCmds="ant.bench 2000 quit"
// "ant.bench 2000 stufen quit" misst stattdessen alle vier Grafikstufen (je normal, nah, Zeitraffer 100), gut 2 Minuten.
// Schwächere PCs nachstellen: Tools/SchwacherPC.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AntBench.generated.h"

class AAntTerrarium;

UCLASS()
class ANTSEVERYWHERE_API UAntBenchSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	/// Strecke vormerken; sie beginnt, sobald das Terrarium läuft.
	void Arm(int32 Ants, bool bQuitAfter, bool bAllLevels = false);
	bool IsRunning() const { return Phase >= 0 || bArmed; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
	{
		return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
	}

	struct FRow
	{
		int32 Phase;
		float T, FrameMs, GameMs, RenderMs, RhiMs, GpuMs;
		float SimTaskMs, SimWaitMs, RemeshMs, MeshBuildMs, BodyMs, CreaturesMs, PherMs, Speed;
		int32 SimTicks, RemeshChunks, DirtyLeft, Near, Mid, Far, Instances;
		float CameraDistance;
	};

private:
	void Begin(AAntTerrarium* T);
	void Finish(AAntTerrarium* T);
	void ApplyPhase(AAntTerrarium* T, int32 P);

	bool bArmed = false;
	bool bQuit = false;
	bool bLevels = false; // Strecke "stufen"
	int32 AntsWanted = 2000;
	int32 Phase = -1;
	float PhaseTime = 0.f;
	float WaitTime = 0.f;
	TArray<FRow> Rows;
	// alte Einstellungen, damit nach der Strecke alles wieder wie vorher ist
	int32 OldAnts = 0, OldNest = 0;
	bool bOldGrows = true;
	float OldSpeed = 1.f;
	bool bOldXRay = false;
	TMap<FString, TPair<double, long long>> JobsAtStart;
	FVector CpuAtPhase = FVector::ZeroVector; // Prozessorzeiten am Anfang des Abschnitts
	TArray<FVector2f> CpuLoad;                // je Abschnitt: % des Prozessors für das Spiel und für andere Programme, −1 = unbekannt
	FVector FrontCenter = FVector::ZeroVector;
};
