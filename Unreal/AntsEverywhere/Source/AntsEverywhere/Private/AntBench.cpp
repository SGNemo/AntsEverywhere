#include "AntBench.h"
#include "AntTerrarium.h"
#include "AntUserSettings.h"
#include "AntCameraPawn.h"
#include "AntPlayerController.h"
#include "Ants/AntCreaturesComponent.h"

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
		int32 Cam;   // 0 Übersicht, 1 Zoomen (Scheibe ↔ weit), 2 nah an der Scheibe
		bool bXRay;
		int32 Level = -1; // Grafikstufe 0..3, −1 = so lassen, wie sie ist
		int32 Threads = 0; // Helfer-Fäden der Simulation, 0 = Einstellung ant.faeden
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

	const FPhaseDef& PhaseAt(bool bLevels, int32 I) { return bLevels ? GLevelPhases[I] : GPhases[I]; }
	int32 PhaseCount(bool bLevels) { return bLevels ? (int32)UE_ARRAY_COUNT(GLevelPhases) : (int32)UE_ARRAY_COUNT(GPhases); }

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
		TEXT("ant.bench [ameisen=2000] [stufen] [quit]: feste Mess-Strecke gegen Ruckler, mit stufen alle vier Grafikstufen, Ergebnis in Saved/AntBench"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			int32 Ants = 2000;
			bool bQuit = false, bAllLevels = false;
			for (const FString& A : Args)
			{
				if (A.Equals(TEXT("quit"), ESearchCase::IgnoreCase)) bQuit = true;
				else if (A.Equals(TEXT("stufen"), ESearchCase::IgnoreCase)) bAllLevels = true;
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
				if (UAntBenchSubsystem* B = W->GetSubsystem<UAntBenchSubsystem>()) { B->Arm(Ants, bQuit, bAllLevels); return; }
			}
			// noch keine Spielwelt: merken und beim ersten Spiel-Weltstart scharf schalten
			static FDelegateHandle Handle;
			Handle = FWorldDelegates::OnPostWorldInitialization.AddLambda([Ants, bQuit, bAllLevels](UWorld* NewWorld, const UWorld::InitializationValues)
			{
				if (!NewWorld || !NewWorld->IsGameWorld()) return;
				if (UAntBenchSubsystem* B = NewWorld->GetSubsystem<UAntBenchSubsystem>()) B->Arm(Ants, bQuit, bAllLevels);
				FWorldDelegates::OnPostWorldInitialization.Remove(Handle);
			});
			UE_LOG(LogAntBench, Display, TEXT("ant.bench: startet, sobald das Terrarium läuft"));
		}));
}

TStatId UAntBenchSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UAntBenchSubsystem, STATGROUP_Tickables); }

void UAntBenchSubsystem::Arm(int32 Ants, bool bQuitAfter, bool bAllLevels)
{
	bLevels = bAllLevels;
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
	CpuLoad.Init(FVector2f(-1.f, -1.f), PhaseCount(bLevels));
	Phase = 0;
	PhaseTime = 0.f;
	ApplyPhase(T, 0);
}

void UAntBenchSubsystem::ApplyPhase(AAntTerrarium* T, int32 P)
{
	const FPhaseDef& D = PhaseAt(bLevels, P);
	CpuAtPhase = CpuTimes();
	T->TimeScale = D.Speed;
	T->bXRay = D.bXRay;
	T->SimThreads = D.Threads;
	if (D.Level >= 0 && (P == 0 || PhaseAt(bLevels, P - 1).Level != D.Level))
		if (UAntUserSettings* S = UAntUserSettings::Get()) S->TestLevel(GetWorld(), D.Level);
	CSV_EVENT_GLOBAL(TEXT("Abschnitt_%s"), D.Name);
	UE_LOG(LogAntBench, Display, TEXT("ant.bench: Abschnitt %s (%.0f s, Tempo %.0fx)"), D.Name, D.Seconds, D.Speed);
	if (AAntCameraPawn* C = FindCamera(GetWorld()))
	{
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
	const FPhaseDef& D = PhaseAt(bLevels, Phase);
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
		Phase++;
		PhaseTime = 0.f;
		if (Phase >= PhaseCount(bLevels)) { Finish(T); return; }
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
	FString Csv = TEXT("abschnitt,t,bild_ms,spiel_ms,render_ms,rhi_ms,gpu_ms,sim_ms,sim_warten_ms,sim_ticks,tempo,sand_hochladen_ms,sand_bauen_ms,sand_chunks,sand_offen,koerper_ms,ameisen_ms,duft_ms,nah,mittel,fern,instanzen,kamera_cm\n");
	for (const FRow& R : Rows)
		Csv += FString::Printf(TEXT("%s,%.3f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%.1f,%.2f,%.2f,%d,%d,%.2f,%.2f,%.2f,%d,%d,%d,%d,%.2f\n"),
			PhaseAt(bLevels, R.Phase).Name, R.T, R.FrameMs, R.GameMs, R.RenderMs, R.RhiMs, R.GpuMs, R.SimTaskMs, R.SimWaitMs, R.SimTicks, R.Speed,
			R.RemeshMs, R.MeshBuildMs, R.RemeshChunks, R.DirtyLeft, R.BodyMs, R.CreaturesMs, R.PherMs, R.Near, R.Mid, R.Far, R.Instances, R.CameraDistance);
	FFileHelper::SaveStringToFile(Csv, *CsvPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	// --- je Abschnitt
	FString Md = FString::Printf(TEXT("# ant.bench %s\n\n%d Ameisen, Nest 4242, %s\n\n"), *Stamp, AntsWanted, *FString(FPlatformMisc::GetCPUBrand()).TrimStartAndEnd());
	Md += FString::Printf(TEXT("GPU: %s\n\n"), *GRHIAdapterName);
	FVector2D View(0.0, 0.0);
	if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(View);
	const UAntUserSettings* Settings = UAntUserSettings::Get();
	const TCHAR* LevelText = bLevels ? TEXT("alle vier") : (Settings ? UAntUserSettings::LevelName(Settings->Preset()) : TEXT("unbekannt"));
	Md += FString::Printf(TEXT("Bild %.0f × %.0f, Grafikstufe: %s, Prozessor-Threads: %d\n\n"), View.X, View.Y,
		LevelText, FPlatformMisc::NumberOfCoresIncludingHyperthreads());
	float Foreign = 0.f;
	for (const FVector2f& L : CpuLoad) Foreign = FMath::Max(Foreign, L.Y);
	if (Foreign > 15.f)
		Md += FString::Printf(TEXT("**ACHTUNG: Andere Programme belegten bis zu %.0f %% des Prozessors (letzte Spalte). Diese Zahlen taugen nicht zum Vergleich.**\n\n"), Foreign);
	Md += TEXT("| Abschnitt | Bilder | FPS | Bild ms Ø | P95 | P99 | max | >33 ms | >50 ms | Spiel ms | Render ms | GPU ms | Sim ms | Warten ms | Tempo Ø | Sand hochladen ms Ø/max | Sand bauen ms (Hintergrund) | Körper ms (Hintergrund) | Ameisen ms (Spiel-Thread) | nah/mittel/fern | Prozessor % Spiel / andere |\n");
	Md += TEXT("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
	for (int32 p = 0; p < PhaseCount(bLevels); p++)
	{
		TArray<float> Frame;
		double G = 0, Rn = 0, Gpu = 0, Sm = 0, Wt = 0, Sp = 0, Rm = 0, Mb = 0, Bo = 0, Am = 0, Nn = 0, Mm = 0, Ff = 0;
		float RmMax = 0.f;
		int32 Over33 = 0, Over50 = 0;
		for (const FRow& R : Rows)
		{
			if (R.Phase != p) continue;
			Frame.Add(R.FrameMs);
			G += R.GameMs; Rn += R.RenderMs; Gpu += R.GpuMs; Sm += R.SimTaskMs; Wt += R.SimWaitMs; Sp += R.Speed;
			Rm += R.RemeshMs; Mb += R.MeshBuildMs; Bo += R.BodyMs; RmMax = FMath::Max(RmMax, R.RemeshMs); Am += R.CreaturesMs; Nn += R.Near; Mm += R.Mid; Ff += R.Far;
			Over33 += R.FrameMs > 33.4f; Over50 += R.FrameMs > 50.f;
		}
		const int32 N = Frame.Num();
		if (N == 0) continue;
		double Sum = 0; float Mx = 0.f;
		for (float F : Frame) { Sum += F; Mx = FMath::Max(Mx, F); }
		Md += FString::Printf(TEXT("| %s | %d | %.0f | %.1f | %.1f | %.1f | %.0f | %d | %d | %.1f | %.1f | %.1f | %.1f | %.1f | %.0fx | %.1f / %.0f | %.1f | %.1f | %.1f | %.0f/%.0f/%.0f | %.0f / %.0f |\n"),
			PhaseAt(bLevels, p).Name, N, 1000.0 / (Sum / N), Sum / N, Percentile(Frame, 0.95f), Percentile(Frame, 0.99f), Mx, Over33, Over50,
			G / N, Rn / N, Gpu / N, Sm / N, Wt / N, Sp / N, Rm / N, RmMax, Mb / N, Bo / N, Am / N, Nn / N, Mm / N, Ff / N, CpuLoad[p].X, CpuLoad[p].Y);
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
	if (bLevels)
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
