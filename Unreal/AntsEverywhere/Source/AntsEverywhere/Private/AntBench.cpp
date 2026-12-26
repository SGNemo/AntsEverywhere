#include "AntBench.h"
#include "AntTerrarium.h"
#include "AntUserSettings.h"
#include "AntCameraPawn.h"
#include "AntPlayerController.h"
#include "Ants/AntCreaturesComponent.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "CoreGlobals.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "UObject/UObjectArray.h"
#include "RenderTimer.h"
#include "ProfilingDebugging/CsvProfiler.h"

#include "antsim/Native.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include "Windows/WindowsHWrapper.h"
#include "Windows/HideWindowsPlatformTypes.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogAntBench, Log, All);

namespace
{
	struct FPhaseDef
	{
		const TCHAR* Name;
		float Seconds;
		float Speed;
		int32 Cam;   // 0 Übersicht, 1 Zoomen (Scheibe ↔ weit), 2 nah an der Scheibe (fährt entlang),
	             // 3 Ameise an der Scheibe (immer dieselbe Stelle), 4 nah am Gras, 5 wie 3, aber die Ameise, die jetzt vorn sitzt,
	             // 8 Kamera so lassen, 6 die zuletzt gewählte Ameisen-Stelle, 7 feste Stelle rechts am Glas (Nest 4242, PC-Runde 18: 20 ms Grafikkarte)
		bool bXRay;
		int32 Level = -1; // Grafikstufe 0..3, −1 = so lassen, wie sie ist
		int32 Threads = 0; // Helfer-Fäden der Simulation, 0 = Einstellung ant.faeden
		const TCHAR* Cmd = nullptr;  // Konsolenbefehl am Anfang des Abschnitts
		const TCHAR* Undo = nullptr; // und an seinem Ende
	};

	const FPhaseDef GPhases[] = {
		{ TEXT("Aufwaermen"),      6.f,   1.f, 0, false },
		{ TEXT("Normal"),          20.f,  1.f, 0, false },
		{ TEXT("Zoomen"),          24.f,  1.f, 1, false },
		{ TEXT("Nah_an_Scheibe"),  12.f,  1.f, 2, false },
		{ TEXT("Zeitraffer_10"),   15.f,  10.f, 0, false },
		{ TEXT("Zeitraffer_100"),  15.f,  100.f, 0, false },
		{ TEXT("Zeitraffer_500"),  15.f,  500.f, 0, false },
		{ TEXT("Zoomen_100"),      18.f,  100.f, 1, false },
		{ TEXT("Roentgen"),        12.f,  1.f, 0, true },
		{ TEXT("Roentgen_Zoomen"), 12.f,  1.f, 1, true },
		// Wie viele Helfer-Fäden sind auf diesem PC am besten?
		{ TEXT("Faeden_3_100x"),   7.f,   100.f, 0, false, -1, 3 },
		{ TEXT("Faeden_5_100x"),   7.f,   100.f, 0, false, -1, 5 },
		{ TEXT("Faeden_8_100x"),   7.f,   100.f, 0, false, -1, 8 },
		{ TEXT("Faeden_11_100x"),  7.f,   100.f, 0, false, -1, 11 },
	};

	// Strecke "stufen": je Grafikstufe erst einschwingen (Lumen, Texturen), dann drei kurze Messungen
	const FPhaseDef GLevelPhases[] = {
		{ TEXT("Aufwaermen"),            6.f, 1.f,   0, false },
		{ TEXT("Niedrig_Einschwingen"),  5.f, 1.f,   0, false, 0 },
		{ TEXT("Niedrig_Normal"),        8.f, 1.f,   0, false, 0 },
		{ TEXT("Niedrig_Nah"),           8.f, 1.f,   2, false, 0 },
		{ TEXT("Niedrig_100x"),          8.f, 100.f, 0, false, 0 },
		{ TEXT("Mittel_Einschwingen"),   5.f, 1.f,   0, false, 1 },
		{ TEXT("Mittel_Normal"),         8.f, 1.f,   0, false, 1 },
		{ TEXT("Mittel_Nah"),            8.f, 1.f,   2, false, 1 },
		{ TEXT("Mittel_100x"),           8.f, 100.f, 0, false, 1 },
		{ TEXT("Hoch_Einschwingen"),     5.f, 1.f,   0, false, 2 },
		{ TEXT("Hoch_Normal"),           8.f, 1.f,   0, false, 2 },
		{ TEXT("Hoch_Nah"),              8.f, 1.f,   2, false, 2 },
		{ TEXT("Hoch_100x"),             8.f, 100.f, 0, false, 2 },
		{ TEXT("SehrHoch_Einschwingen"), 5.f, 1.f,   0, false, 3 },
		{ TEXT("SehrHoch_Normal"),       8.f, 1.f,   0, false, 3 },
		{ TEXT("SehrHoch_Nah"),          8.f, 1.f,   2, false, 3 },
		{ TEXT("SehrHoch_100x"),         8.f, 100.f, 0, false, 3 },
	};

	// Strecke "gras": Wird es an der Scheibe langsam, weil die Kamera beim Gras war, weil Zeit vergangen ist oder weil
	// eine andere Ameise vorn sitzt? (PC-Runde 17: 117 FPS, nach dem Gras 40.) Alles andere bleibt gleich.
	const FPhaseDef GGrassPhases[] = {
		{ TEXT("Aufwaermen"),             8.f,  1.f, 0, false, -1, 0, TEXT("ant.makro 0") },
		{ TEXT("Scheibe_frisch"),         8.f,  1.f, 3, false },
		{ TEXT("Scheibe_warten"),         45.f, 1.f, 3, false },
		{ TEXT("Scheibe_nach_Warten"),    8.f,  1.f, 3, false },
		{ TEXT("Neue_Ameise_vor_Gras"),   8.f,  1.f, 5, false },
		{ TEXT("Gras"),                   15.f, 1.f, 4, false },
		{ TEXT("Scheibe_nach_Gras"),      8.f,  1.f, 3, false },
		{ TEXT("Neue_Ameise_nach_Gras"),  8.f,  1.f, 5, false },
		// Ist es jetzt langsam, zeigt der Abschnitt, in dem es wieder schnell wird, woran es liegt
		// (Kamera 6 bleibt auf derselben Ameise: In Runde 18 sprang sie bei "ohne_Lumen_Licht" an eine andere Stelle, 47 FPS sagten nichts)
		{ TEXT("ohne_Schatten"),          5.f,  1.f, 6, false, -1, 0, TEXT("ShowFlag.DynamicShadows 0"), TEXT("ShowFlag.DynamicShadows 2") },
		{ TEXT("ohne_Lumen_Licht"),       5.f,  1.f, 6, false, -1, 0, TEXT("ShowFlag.LumenGlobalIllumination 0"), TEXT("ShowFlag.LumenGlobalIllumination 2") },
		{ TEXT("ohne_Beine"),             5.f,  1.f, 6, false, -1, 0, TEXT("ant.beine 0"), TEXT("ant.beine -1") },
		{ TEXT("ohne_Wind"),              5.f,  1.f, 6, false, -1, 0, TEXT("ant.wind 0"), TEXT("ant.wind 1") },
		{ TEXT("ohne_Gras"),              6.f,  1.f, 6, false, -1, 0, TEXT("ant.gras 0"), TEXT("ant.gras 1") },
		{ TEXT("Ameisen_ohne_Strahlen"),  5.f,  1.f, 6, false, -1, 0, TEXT("ant.strahlen 0"), TEXT("ant.strahlen 2") },
		{ TEXT("Vergleich_danach"),       5.f,  1.f, 6, false },
		// die langsame Stelle aus Runde 18, mit und ohne Lumen
		{ TEXT("Stelle_rechts"),          6.f,  1.f, 7, false },
		{ TEXT("Stelle_rechts_ohne_Lumen"), 5.f, 1.f, 7, false, -1, 0, TEXT("ShowFlag.LumenGlobalIllumination 0"), TEXT("ShowFlag.LumenGlobalIllumination 2") },
		{ TEXT("Stelle_rechts_ohne_Strahlen"), 5.f, 1.f, 7, false, -1, 0, TEXT("ant.strahlen 0"), TEXT("ant.strahlen 2") },
		{ TEXT("Normal_danach"),          6.f,  1.f, 0, false },
		{ TEXT("Scheibe_zuletzt"),        8.f,  1.f, 3, false, -1, 0, nullptr, TEXT("ant.makro 1") },
	};

	// Strecke "nestlicht": Fällt die Bildrate nach dem Schließen weiter (PC-Runde 25: 142, dann 125, 106, 95 im Abstand von 7 s)?
	// Erst nur mit der Kamera nah heran und zurück, dann Nestlicht mit Aufräumen, dann der alte Stand ohne Aufräumen.
	const FPhaseDef GNestPhases[] = {
		{ TEXT("Aufwaermen"),        10.f, 1.f, 0, false },
		{ TEXT("Vorher"),            12.f, 1.f, 0, false },
		{ TEXT("Nur_Kamera_nah"),    6.f,  1.f, 2, false },
		{ TEXT("Nur_Kamera_zurueck"), 12.f, 1.f, 0, false },
		{ TEXT("Nestlicht"),         8.f,  1.f, 8, false, -1, 0, TEXT("ant.nestlicht"), TEXT("ant.nestlicht") },
		{ TEXT("Schliessen"),        4.f,  1.f, 0, false },
		{ TEXT("Zu_1"),              10.f, 1.f, 0, false },
		{ TEXT("Zu_2"),              10.f, 1.f, 0, false },
		{ TEXT("Zu_3"),              10.f, 1.f, 0, false },
		{ TEXT("Zu_4"),              10.f, 1.f, 0, false },
		{ TEXT("Alt_Vorher"),        4.f,  1.f, 0, false, -1, 0, TEXT("ant.nestlicht.aufraeumen 0") },
		{ TEXT("Alt_Nestlicht"),     8.f,  1.f, 8, false, -1, 0, TEXT("ant.nestlicht"), TEXT("ant.nestlicht") },
		{ TEXT("Alt_Schliessen"),    4.f,  1.f, 0, false },
		{ TEXT("Alt_Zu_1"),          10.f, 1.f, 0, false },
		{ TEXT("Alt_Zu_2"),          10.f, 1.f, 0, false },
		{ TEXT("Alt_Zu_3"),          10.f, 1.f, 0, false },
		// Fällt es noch, zeigt der Abschnitt, in dem es wieder schnell wird, woran es liegt
		{ TEXT("Speicher_geraeumt"), 8.f,  1.f, 0, false, -1, 0, TEXT("obj gc") },
		{ TEXT("Simulation_steht"),  6.f,  0.f, 0, false },
		{ TEXT("ohne_Umland"),       6.f,  1.f, 0, false, -1, 0, TEXT("ant.umland 0"), TEXT("ant.umland 1") },
		{ TEXT("Aufgeraeumt"),       10.f, 1.f, 0, false, -1, 0, TEXT("ant.nestlicht.aufraeumen 1") },
	};

	TConstArrayView<FPhaseDef> Phases(EAntBenchRoute Route)
	{
		if (Route == EAntBenchRoute::Nest) return MakeArrayView(GNestPhases);
		if (Route == EAntBenchRoute::Levels) return MakeArrayView(GLevelPhases);
		if (Route == EAntBenchRoute::Grass) return MakeArrayView(GGrassPhases);
		return MakeArrayView(GPhases);
	}
	const FPhaseDef& PhaseAt(EAntBenchRoute Route, int32 I) { return Phases(Route)[I]; }
	int32 PhaseCount(EAntBenchRoute Route) { return Phases(Route).Num(); }

	/// Mitte des dichtesten Grasbüschels in der vorderen linken Ecke (Unreal: X und Y kleiner als die Mitte des Erdblocks).
	bool DenseGrass(const AAntTerrarium* T, FVector& Out)
	{
		const FVector Mid = T->BlockCenter();
		TArray<FVector> At;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(T);
		for (const UInstancedStaticMeshComponent* C : Parts)
		{
			if (!C->GetName().StartsWith(TEXT("Deko_SM_Gras"))) continue;
			for (int32 i = 0; i < C->GetInstanceCount(); i++)
			{
				FTransform X;
				if (!C->GetInstanceTransform(i, X, true)) continue;
				const FVector L = X.GetLocation();
				if (L.X < Mid.X && L.Y < Mid.Y) At.Add(L);
			}
		}
		int32 Best = 0;
		for (const FVector& A : At)
		{
			int32 N = 0;
			for (const FVector& B : At) N += FVector::DistSquared(A, B) < 1.5 * 1.5;
			if (N > Best) { Best = N; Out = A; }
		}
		return Best > 0;
	}

	AAntTerrarium* FindTerrarium(UWorld* W)
	{
		for (TActorIterator<AAntTerrarium> It(W); It; ++It) return *It;
		return nullptr;
	}

	AAntCameraPawn* FindCamera(UWorld* W)
	{
		if (APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr)
			return Cast<AAntCameraPawn>(PC->GetPawn());
		return nullptr;
	}

	/// Prozessorzeit seit dem Start in 100 ns, über alle Prozessor-Fäden: X = alles, X − Y = belegt, Z = davon dieses Spiel.
	FVector CpuTimes()
	{
#if PLATFORM_WINDOWS
		auto Num = [](const ::FILETIME& F) { return (double)(((uint64)F.dwHighDateTime << 32) | F.dwLowDateTime); };
		::FILETIME Idle, Kernel, User, Made, Gone, OwnKernel, OwnUser;
		if (::GetSystemTimes(&Idle, &Kernel, &User) && ::GetProcessTimes(::GetCurrentProcess(), &Made, &Gone, &OwnKernel, &OwnUser))
			return FVector(Num(Kernel) + Num(User), Num(Idle), Num(OwnKernel) + Num(OwnUser)); // Kernel enthält Idle
#endif
		return FVector::ZeroVector;
	}

	float Percentile(TArray<float> V, float P)
	{
		if (V.Num() == 0) return 0.f;
		V.Sort();
		const int32 I = FMath::Clamp(FMath::FloorToInt(P * (V.Num() - 1) + 0.5f), 0, V.Num() - 1);
		return V[I];
	}

	FAutoConsoleCommandWithWorldAndArgs GBenchCmd(
		TEXT("ant.bench"),
		TEXT("ant.bench [ameisen=2000] [stufen|gras|nestlicht] [quit]: feste Mess-Strecke gegen Ruckler, mit stufen alle vier Grafikstufen, mit gras die Scheibe vor und nach dem Gras, mit nestlicht die Bildrate nach dem Schließen des Nests, Ergebnis in Saved/AntBench"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			int32 Ants = 2000;
			bool bQuit = false;
			EAntBenchRoute NewRoute = EAntBenchRoute::Normal;
			for (const FString& A : Args)
			{
				if (A.Equals(TEXT("quit"), ESearchCase::IgnoreCase)) bQuit = true;
				else if (A.Equals(TEXT("stufen"), ESearchCase::IgnoreCase)) NewRoute = EAntBenchRoute::Levels;
				else if (A.Equals(TEXT("gras"), ESearchCase::IgnoreCase)) NewRoute = EAntBenchRoute::Grass;
				else if (A.Equals(TEXT("nestlicht"), ESearchCase::IgnoreCase)) NewRoute = EAntBenchRoute::Nest;
				else if (A.IsNumeric()) Ants = FCString::Atoi(*A);
			}
			// -ExecCmds kann vor dem Laden der Karte kommen: dann die Spielwelt nehmen, sobald es sie gibt
			UWorld* W = World;
			if (!W || !W->IsGameWorld())
			{
				W = nullptr;
				if (GEngine)
					for (const FWorldContext& C : GEngine->GetWorldContexts())
						if (C.World() && C.World()->IsGameWorld()) { W = C.World(); break; }
			}
			if (W)
			{
				if (UAntBenchSubsystem* B = W->GetSubsystem<UAntBenchSubsystem>()) { B->Arm(Ants, bQuit, NewRoute); return; }
			}
			// noch keine Spielwelt: merken und beim ersten Spiel-Weltstart scharf schalten
			static FDelegateHandle Handle;
			Handle = FWorldDelegates::OnPostWorldInitialization.AddLambda([Ants, bQuit, NewRoute](UWorld* NewWorld, const UWorld::InitializationValues)
			{
				if (!NewWorld || !NewWorld->IsGameWorld()) return;
				if (UAntBenchSubsystem* B = NewWorld->GetSubsystem<UAntBenchSubsystem>()) B->Arm(Ants, bQuit, NewRoute);
				FWorldDelegates::OnPostWorldInitialization.Remove(Handle);
			});
			UE_LOG(LogAntBench, Display, TEXT("ant.bench: startet, sobald das Terrarium läuft"));
		}));
}

TStatId UAntBenchSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UAntBenchSubsystem, STATGROUP_Tickables); }

void UAntBenchSubsystem::Arm(int32 Ants, bool bQuitAfter, EAntBenchRoute NewRoute)
{
	Route = NewRoute;
	AntsWanted = FMath::Max(1, Ants);
	bQuit = bQuitAfter;
	bArmed = true;
	WaitTime = 0.f;
	UE_LOG(LogAntBench, Display, TEXT("ant.bench: %d Ameisen%s"), AntsWanted, bQuit ? TEXT(", beendet danach das Spiel") : TEXT(""));
}

void UAntBenchSubsystem::Begin(AAntTerrarium* T)
{
	AAntPlayerController::LeaveIntro(GetWorld()); // Startmenü oder Film würden mitgemessen
	T->bFoundingStart = false;
	OldAnts = T->AntCount;
	OldNest = T->NestNumber;
	bOldGrows = T->bColonyGrows;
	OldSpeed = T->TimeScale;
	bOldXRay = T->bXRay;

	T->AntCount = AntsWanted;
	T->bColonyGrows = false; // alle Ameisen von Anfang an
	T->NestNumber = 4242;    // immer dasselbe Nest
	T->bPaused = false;
	T->bXRay = false;
	T->bNestLight = false;
	T->Restart();            // speichert vorher die Kolonie des Spielers
	T->bKeepColony = false;  // das Mess-Nest nicht

	const FVector Size = T->BlockSize();
	FrontCenter = T->BlockCenter() - FVector(Size.X * 0.5f, 0.f, Size.Z * 0.15f);

	T->WaitForSim();
	JobsAtStart.Reset();
	for (const auto& KV : AntSim::Jobs::Times())
		JobsAtStart.Add(UTF8_TO_TCHAR(KV.first.c_str()), TPair<double, long long>(KV.second.first, KV.second.second));
	AntSim::Jobs::Profile = true;

	if (GEngine)
	{
		GEngine->Exec(GetWorld(), TEXT("r.GPUCsvStatsEnabled 1"));
		GEngine->Exec(GetWorld(), TEXT("csvprofile start"));
	}
	Rows.Reset();
	Rows.Reserve(20000);
	CpuLoad.Init(FVector2f(-1.f, -1.f), PhaseCount(Route));
	GlassAnt = NewAnt = FVector::ZeroVector;
	Phase = 0;
	PhaseTime = 0.f;
	ApplyPhase(T, 0);
}

void UAntBenchSubsystem::ApplyPhase(AAntTerrarium* T, int32 P)
{
	const FPhaseDef& D = PhaseAt(Route, P);
	CpuAtPhase = CpuTimes();
	T->TimeScale = D.Speed;
	T->bXRay = D.bXRay;
	T->SimThreads = D.Threads;
	if (D.Level >= 0 && (P == 0 || PhaseAt(Route, P - 1).Level != D.Level))
		if (UAntUserSettings* S = UAntUserSettings::Get()) S->TestLevel(GetWorld(), D.Level);
	CSV_EVENT_GLOBAL(TEXT("Abschnitt_%s"), D.Name);
	UE_LOG(LogAntBench, Display, TEXT("ant.bench: Abschnitt %s (%.0f s, Tempo %.0fx)"), D.Name, D.Seconds, D.Speed);
	if (D.Cmd && GEngine) GEngine->Exec(GetWorld(), D.Cmd);
	if (AAntCameraPawn* C = FindCamera(GetWorld()))
	{
		if (D.Cam == 8) return;
		if (D.Cam >= 3)
		{
			// Blick wie in PC-Runde 17: Ameise aus 2,34 cm, Gras aus 4,56 cm, beide schräg von links oben
			const bool bGrass = D.Cam == 4;
			if (D.Cam == 5 || GlassAnt.IsZero())
			{
				T->WaitForSim();
				FVector At;
				if (T->FrontAnt(At)) { NewAnt = At; if (GlassAnt.IsZero()) GlassAnt = At; }
			}
			FVector Grass = FrontCenter;
			if (bGrass && !DenseGrass(T, Grass)) { UE_LOG(LogAntBench, Warning, TEXT("ant.bench: kein Gras gefunden")); }
			const FVector RightSpot(-5.958, 6.044, 22.752);
			C->ResetView(bGrass ? Grass : D.Cam == 7 ? RightSpot : D.Cam == 3 ? GlassAnt : NewAnt, bGrass ? 4.56f : 2.34f);
			C->Yaw = bGrass ? 20.6f : 15.3f;
			C->Pitch = bGrass ? 20.5f : 12.3f;
			UE_LOG(LogAntBench, Display, TEXT("ant.bench: Kamera auf %s"), *C->Target.ToString());
			return;
		}
		if (D.Cam == 0)
		{
			C->FrameBlock(T->BlockCenter(), T->BlockSize(), (float)T->GetActorLocation().Z);
		}
		else
		{
			C->ResetView(FrontCenter, D.Cam == 2 ? 2.5f : 20.f);
		}
		C->Yaw = 0.f;
		C->Pitch = D.Cam == 0 ? 12.f : 3.f;
	}
}

void UAntBenchSubsystem::Tick(float DeltaTime)
{
	if (!bArmed && Phase < 0) return;
	UWorld* W = GetWorld();
	AAntTerrarium* T = FindTerrarium(W);
	if (!T) return;

	if (bArmed)
	{
		// Karte und Terrarium kurz einschwingen lassen
		WaitTime += DeltaTime;
		if (WaitTime < 3.f || !FindCamera(W)) return;
		bArmed = false;
		Begin(T);
		return;
	}

	// --- Messwerte des Bildes, das gerade fertig wurde
	const FPhaseDef& D = PhaseAt(Route, Phase);
	FRow R;
	R.Phase = Phase;
	R.T = PhaseTime;
	R.FrameMs = DeltaTime * 1000.f;
	R.GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
	R.RenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
	R.RhiMs = FPlatformTime::ToMilliseconds(GRHIThreadTime);
	R.GpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
	const AAntTerrarium::FFramePerf& P = T->Perf;
	R.SimTaskMs = P.SimTaskMs; R.SimWaitMs = P.SimWaitMs; R.RemeshMs = P.RemeshMs; R.MeshBuildMs = P.MeshBuildMs; R.BodyMs = P.BodyMs; R.CreaturesMs = P.CreaturesMs; R.PherMs = P.PheromoneMs;
	R.NestMs = P.NestMs; R.HabitatMs = P.HabitatMs;
	R.Objects = GUObjectArray.GetObjectArrayNumMinusAvailable();
	R.SimTicks = P.SimTicks; R.RemeshChunks = P.RemeshChunks; R.DirtyLeft = P.DirtyChunksLeft;
	R.Speed = DeltaTime > 0.f ? P.SimTicks * 0.05f / DeltaTime : 0.f;
	R.Near = R.Mid = R.Far = R.Instances = 0;
	if (UAntCreaturesComponent* Cr = T->GetCreatures())
	{
		R.Near = Cr->LastNear; R.Mid = Cr->LastMid; R.Far = Cr->LastFar; R.Instances = Cr->LastInstances;
	}
	AAntCameraPawn* C = FindCamera(W);
	R.CameraDistance = C ? C->Distance : 0.f;
	Rows.Add(R);

	// --- Kamera fahren
	PhaseTime += DeltaTime;
	if (C && D.Cam == 1)
	{
		// zwischen 1,5 cm (an der Scheibe) und 50 cm hin und her, eine Runde in 6 s
		const float S = 0.5f - 0.5f * FMath::Cos(PhaseTime * 2.f * PI / 6.f);
		C->Distance = FMath::Exp(FMath::Lerp(FMath::Loge(50.f), FMath::Loge(1.5f), S));
	}
	else if (C && D.Cam == 2)
	{
		// langsam an der Scheibe entlang, damit immer neue Ameisen ins Bild kommen
		C->Target = FrontCenter + FVector(0.f, 4.f * FMath::Sin(PhaseTime * 0.5f), 1.5f * FMath::Sin(PhaseTime * 0.31f));
	}

	if (PhaseTime >= D.Seconds)
	{
		// Wie viel Prozessor nahm das Spiel, wie viel nahmen andere Programme? Ohne das sieht Fremdlast wie ein Fehler im Spiel aus
		const FVector Used = CpuTimes() - CpuAtPhase;
		if (Used.X > 0.0 && CpuLoad.IsValidIndex(Phase))
			CpuLoad[Phase] = FVector2f((float)(100.0 * Used.Z / Used.X), (float)FMath::Max(0.0, 100.0 * (Used.X - Used.Y - Used.Z) / Used.X));
		if (D.Undo && GEngine) GEngine->Exec(W, D.Undo);
		Phase++;
		PhaseTime = 0.f;
		if (Phase >= PhaseCount(Route)) { Finish(T); return; }
		ApplyPhase(T, Phase);
	}
}

void UAntBenchSubsystem::Finish(AAntTerrarium* T)
{
	Phase = -1;
	T->SimThreads = 0;
	T->WaitForSim();
	AntSim::Jobs::Profile = false;
	if (GEngine) GEngine->Exec(GetWorld(), TEXT("csvprofile stop"));

	const FString Dir = FPaths::ProjectSavedDir() / TEXT("AntBench");
	const FString Stamp = FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
	const FString CsvPath = Dir / FString::Printf(TEXT("bench_%s.csv"), *Stamp);
	const FString MdPath = Dir / FString::Printf(TEXT("bench_%s.md"), *Stamp);

	// --- je Bild
	FString Csv = TEXT("abschnitt,t,bild_ms,spiel_ms,render_ms,rhi_ms,gpu_ms,sim_ms,sim_warten_ms,sim_ticks,tempo,sand_hochladen_ms,sand_bauen_ms,sand_chunks,sand_offen,koerper_ms,ameisen_ms,duft_ms,nah,mittel,fern,instanzen,kamera_cm,nestlicht_ms,umgebung_ms,objekte\n");
	for (const FRow& R : Rows)
		Csv += FString::Printf(TEXT("%s,%.3f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%.1f,%.2f,%.2f,%d,%d,%.2f,%.2f,%.2f,%d,%d,%d,%d,%.2f,%.2f,%.2f,%d\n"),
			PhaseAt(Route, R.Phase).Name, R.T, R.FrameMs, R.GameMs, R.RenderMs, R.RhiMs, R.GpuMs, R.SimTaskMs, R.SimWaitMs, R.SimTicks, R.Speed,
			R.RemeshMs, R.MeshBuildMs, R.RemeshChunks, R.DirtyLeft, R.BodyMs, R.CreaturesMs, R.PherMs, R.Near, R.Mid, R.Far, R.Instances, R.CameraDistance, R.NestMs, R.HabitatMs, R.Objects);
	FFileHelper::SaveStringToFile(Csv, *CsvPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	// --- je Abschnitt
	FString Md = FString::Printf(TEXT("# ant.bench %s\n\n%d Ameisen, Nest 4242, %s\n\n"), *Stamp, AntsWanted, *FString(FPlatformMisc::GetCPUBrand()).TrimStartAndEnd());
	Md += FString::Printf(TEXT("GPU: %s\n\n"), *GRHIAdapterName);
	FVector2D View(0.0, 0.0);
	if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(View);
	const UAntUserSettings* Settings = UAntUserSettings::Get();
	const TCHAR* LevelText = Route == EAntBenchRoute::Levels ? TEXT("alle vier") : (Settings ? UAntUserSettings::LevelName(Settings->Preset()) : TEXT("unbekannt"));
	Md += FString::Printf(TEXT("Bild %.0f × %.0f, Grafikstufe: %s, Prozessor-Threads: %d\n\n"), View.X, View.Y,
		LevelText, FPlatformMisc::NumberOfCoresIncludingHyperthreads());
	float Foreign = 0.f;
	for (const FVector2f& L : CpuLoad) Foreign = FMath::Max(Foreign, L.Y);
	if (Foreign > 15.f)
		Md += FString::Printf(TEXT("**ACHTUNG: Andere Programme belegten bis zu %.0f %% des Prozessors (letzte Spalte). Diese Zahlen taugen nicht zum Vergleich.**\n\n"), Foreign);
	Md += TEXT("| Abschnitt | Bilder | FPS | Bild ms Ø | P95 | P99 | max | >33 ms | >50 ms | Spiel ms | Render ms | GPU ms | Sim ms | Warten ms | Tempo Ø | Sand hochladen ms Ø/max | Sand bauen ms (Hintergrund) | Körper ms (Hintergrund) | Ameisen ms (Spiel-Thread) | nah/mittel/fern | Prozessor % Spiel / andere | Nestlicht ms | Umgebung ms | Unreal-Objekte |\n");
	Md += TEXT("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
	for (int32 p = 0; p < PhaseCount(Route); p++)
	{
		TArray<float> Frame;
		double G = 0, Rn = 0, Gpu = 0, Sm = 0, Wt = 0, Sp = 0, Rm = 0, Mb = 0, Bo = 0, Am = 0, Nn = 0, Mm = 0, Ff = 0, Nl = 0, Ha = 0, Ob = 0;
		float RmMax = 0.f;
		int32 Over33 = 0, Over50 = 0;
		for (const FRow& R : Rows)
		{
			if (R.Phase != p) continue;
			Frame.Add(R.FrameMs);
			G += R.GameMs; Rn += R.RenderMs; Gpu += R.GpuMs; Sm += R.SimTaskMs; Wt += R.SimWaitMs; Sp += R.Speed;
			Rm += R.RemeshMs; Mb += R.MeshBuildMs; Bo += R.BodyMs; RmMax = FMath::Max(RmMax, R.RemeshMs); Am += R.CreaturesMs; Nn += R.Near; Mm += R.Mid; Ff += R.Far;
			Nl += R.NestMs; Ha += R.HabitatMs; Ob += R.Objects;
			Over33 += R.FrameMs > 33.4f; Over50 += R.FrameMs > 50.f;
		}
		const int32 N = Frame.Num();
		if (N == 0) continue;
		double Sum = 0; float Mx = 0.f;
		for (float F : Frame) { Sum += F; Mx = FMath::Max(Mx, F); }
		Md += FString::Printf(TEXT("| %s | %d | %.0f | %.1f | %.1f | %.1f | %.0f | %d | %d | %.1f | %.1f | %.1f | %.1f | %.1f | %.0fx | %.1f / %.0f | %.1f | %.1f | %.1f | %.0f/%.0f/%.0f | %.0f / %.0f | %.2f | %.2f | %.0f |\n"),
			PhaseAt(Route, p).Name, N, 1000.0 / (Sum / N), Sum / N, Percentile(Frame, 0.95f), Percentile(Frame, 0.99f), Mx, Over33, Over50,
			G / N, Rn / N, Gpu / N, Sm / N, Wt / N, Sp / N, Rm / N, RmMax, Mb / N, Bo / N, Am / N, Nn / N, Mm / N, Ff / N, CpuLoad[p].X, CpuLoad[p].Y, Nl / N, Ha / N, Ob / N);
	}

	// --- teuerste Simulations-Jobs während der Strecke
	struct FJob { FString Name; double Ms; long long Count; };
	TArray<FJob> JobList;
	for (const auto& KV : AntSim::Jobs::Times())
	{
		const FString Name = UTF8_TO_TCHAR(KV.first.c_str());
		double Ms = KV.second.first; long long Cnt = KV.second.second;
		if (const TPair<double, long long>* Old = JobsAtStart.Find(Name)) { Ms -= Old->Key; Cnt -= Old->Value; }
		if (Cnt > 0) JobList.Add({ Name, Ms, Cnt });
	}
	JobList.Sort([](const FJob& A, const FJob& B) { return A.Ms > B.Ms; });
	Md += TEXT("\n## Simulations-Jobs (gesamt über die Strecke)\n\n| Job | ms gesamt | Aufrufe | ms je Aufruf |\n|---|---|---|---|\n");
	for (int32 i = 0; i < FMath::Min(25, JobList.Num()); i++)
		Md += FString::Printf(TEXT("| %s | %.0f | %lld | %.3f |\n"), *JobList[i].Name, JobList[i].Ms, JobList[i].Count, JobList[i].Ms / FMath::Max(1ll, JobList[i].Count));
	Md += TEXT("\nDazu legt Unreal eine CSV mit GPU-Durchgängen in Saved/Profiling/CSV ab (csvprofile).\n");
	FFileHelper::SaveStringToFile(Md, *MdPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogAntBench, Display, TEXT("ant.bench fertig: %s"), *MdPath);
	UE_LOG(LogAntBench, Display, TEXT("%s"), *Md);

	// --- wie vorher
	if (Route == EAntBenchRoute::Levels)
		if (UAntUserSettings* S = UAntUserSettings::Get()) S->TestLevel(GetWorld(), -1);
	T->AntCount = OldAnts;
	T->NestNumber = OldNest;
	T->bColonyGrows = bOldGrows;
	T->TimeScale = OldSpeed;
	T->bXRay = bOldXRay;
	Rows.Empty();
	if (bQuit)
	{
		if (GEngine) GEngine->Exec(GetWorld(), TEXT("quit"));
	}
	else
	{
		T->Restart();
	}
}
