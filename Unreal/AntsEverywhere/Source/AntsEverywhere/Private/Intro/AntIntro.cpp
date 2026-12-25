#include "AntIntro.h"
#include "AntSave.h"
#include "AntDekoComponent.h"
#include "AntLang.h"
#include "AntTerrarium.h"
#include "Ants/AntCreaturesComponent.h"
#include "SimSpace.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#include "Intro/Core/IntroFilm.h"
#include "Intro/Core/TubeScene.h"
#include "antsim/FoundingTube.h"
#include "antsim/SimWorld.h"

DEFINE_LOG_CATEGORY_STATIC(LogAntIntro, Log, All);

struct FAntIntroState
{
	TArray<FAntSaveEntry> Saves; // fürs Startmenü, ohne die laufende Kolonie
	Intro::Film Film;
	Intro::Frame Frame;
	AntSim::FoundingTube Tube;
	Intro::TubeView View;
	AntVis::PoseFrame TubeAnts;
	uint32 Seed = 1;
	bool bTubeRunning = false;
};

namespace
{
	const FVector IntroMeadowAt(20000.0, 0.0, 0.0);   // weit weg vom Zimmer (Kugel mit 30 m Radius um das Terrarium)
	constexpr float IntroDomeRadius = 2500.f;
	const FVector IntroTubeLook(0.0, 6.6, -0.1);      // zwischen Wasser und Kammer im Raum des Glases (X hinten, Y rechts, Z oben)
	constexpr int32 IntroWarmFrames = 45;             // so viele Bilder steht die Wiese schwarz: Texturen und Licht kommen nach
}

// ------------------------------------------------------------------------------------------------ Anlegen

AAntIntro::AAntIntro()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Wurzel"));
	RootComponent = Root;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("IntroKamera"));
	Camera->SetupAttachment(Root);
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("IntroSonne"));
	Sun->SetupAttachment(Root);
	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("IntroHimmel"));
	Sky->SetupAttachment(Root);
	TubeLamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("IntroGlaslampe"));
	TubeLamp->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sky->SetMobility(EComponentMobility::Movable);
	TubeLamp->SetMobility(EComponentMobility::Movable);
	Sun->SetVisibility(false);
	Sky->SetVisibility(false);
	TubeLamp->SetVisibility(false);
}

AAntIntro::~AAntIntro()
{
	delete State;
	State = nullptr;
}

void AAntIntro::EndPlay(const EEndPlayReason::Type Reason)
{
	delete State;
	State = nullptr;
	CurPhase = EAntIntroPhase::Off;
	Super::EndPlay(Reason);
}

AAntIntro* AAntIntro::Get(UWorld* World, bool bCreate)
{
	if (!World || !World->IsGameWorld()) return nullptr;
	for (TActorIterator<AAntIntro> It(World); It; ++It) return *It;
	if (!bCreate) return nullptr;
	return World->SpawnActor<AAntIntro>(AAntIntro::StaticClass(), FTransform(IntroMeadowAt));
}

AAntTerrarium* AAntIntro::Terrarium() const
{
	for (TActorIterator<AAntTerrarium> It(GetWorld()); It; ++It) return *It;
	return nullptr;
}

UMaterialInterface* AAntIntro::Mat(const TCHAR* Name) const
{
	return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), AAntTerrarium::MaterialFolder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

UStaticMeshComponent* AAntIntro::AddMesh(USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Material, bool bShadow)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), Name), RF_Transient);
	C->SetupAttachment(Parent);
	C->SetStaticMesh(Mesh);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	if (Material) C->SetMaterial(0, Material);
	C->RegisterComponent();
	return C;
}

void AAntIntro::BuildMeadow()
{
	bMeadowBuilt = true;
	const double T0 = FPlatformTime::Seconds();
	Meadow = NewObject<USceneComponent>(this, TEXT("Wiese"), RF_Transient);
	Meadow->SetupAttachment(Root);
	Meadow->RegisterComponent();
	Meadow->SetWorldLocation(IntroMeadowAt);
	if (!Parts)
	{
		Parts = NewObject<UAntDekoComponent>(this, TEXT("WieseTeile"), RF_Transient);
		Parts->SetupAttachment(Root);
		Parts->RegisterComponent();
	}

	auto Build = [this](const AntVis::MeshData& Md, const TCHAR* Name)
	{
		return UAntCreaturesComponent::BuildMesh(this, Md, MakeUniqueObjectName(this, UStaticMesh::StaticClass(), Name), true);
	};
	AntVis::MeshData Fine, Coarse, Stalk, Dome;
	Intro::Film::GroundMesh(Fine, Coarse);
	Intro::Film::StalkMesh(Stalk);
	Intro::Film::DomeMesh(Dome, IntroDomeRadius);
	UMaterialInterface* Earth = Mat(TEXT("M_Deko_wiesenboden"));
	if (!Earth) Earth = Mat(TEXT("M_Deko_krume"));
	if (!Earth) { UE_LOG(LogAntIntro, Warning, TEXT("[AntsEverywhere] Material der Wiese fehlt: AntsEverywhere > Szene neu aufbauen")); }
	MeadowPieces.Add(AddMesh(Meadow, TEXT("BodenFein"), Build(Fine, TEXT("BodenFein_Mesh")), Earth, true));
	MeadowPieces.Add(AddMesh(Meadow, TEXT("BodenGrob"), Build(Coarse, TEXT("BodenGrob_Mesh")), Earth, true));
	MeadowPieces.Add(AddMesh(Meadow, TEXT("Halm"), Build(Stalk, TEXT("Halm_Mesh")), Mat(TEXT("M_Wiesenhalm")), true));

	UStaticMeshComponent* DomeC = AddMesh(Meadow, TEXT("Himmelskugel"), Build(Dome, TEXT("Himmel_Mesh")), Mat(TEXT("M_Himmel")), false);
	DomeC->bAffectDynamicIndirectLighting = false;
	DomeC->bAffectDistanceFieldLighting = false;
	DomeC->SetVisibleInRayTracing(false);
	DomeC->MarkRenderStateDirty();
	SkyMaterial = DomeC->GetMaterial(0) ? DomeC->CreateDynamicMaterialInstance(0) : nullptr;
	MeadowPieces.Add(DomeC);

	// Pflanzen und Steinchen: je Form ein Instanz-Bauteil
	std::vector<Intro::Placed> All;
	Intro::Film::Scene(All);
	TArray<TArray<FTransform>> T;
	TArray<TArray<float>> Tint;
	T.SetNum(Intro::MeshCount);
	Tint.SetNum(Intro::MeshCount);
	for (const Intro::Placed& Q : All)
	{
		const FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, SimSpace::ToUE(Q.up).GetSafeNormal()) * FQuat(FVector::UpVector, -Q.yaw);
		T[Q.mesh].Add(Parts->Place(Rot, SimSpace::ToUE(Q.pos), FVector(Q.scale)));
		Tint[Q.mesh].Add(Q.tint);
	}
	int32 Missing = 0;
	for (int32 i = 0; i < Intro::MeshCount; i++)
	{
		if (T[i].Num() == 0) continue;
		const FString Name(Intro::MeshNames[i]);
		// Löwenzahn und Kraut der Wiese heißen anders als die gleichnamigen im Terrarium (ae_wiese.py)
		const bool bOwn = i >= Intro::LoewenzahnA && i <= Intro::KrautA;
		UStaticMesh* Mesh = Parts->LoadPart(bOwn ? *Name.Replace(TEXT("SM_"), TEXT("SM_Wiese_")) : *Name);
		if (!Mesh) { Missing++; continue; }
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, FName(*(TEXT("Wiese_") + Name)), RF_Transient);
		C->SetupAttachment(Meadow);
		C->SetStaticMesh(Mesh);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->NumCustomDataFloats = 1;
		C->SetCastShadow(true);
		C->bAffectDistanceFieldLighting = false;
		C->SetVisibleInRayTracing(false); // tausende Kleinteile: Schatten und Umgebungslicht kommen ohne sie aus
		C->RegisterComponent();
		if (i >= Intro::MoosA && i <= Intro::LaubC)
		{
			// Blätter der Terrarium-Deko drückt ihr Material an die Scheiben; hier gibt es keine
			if (UMaterialInstanceDynamic* Mid = C->CreateDynamicMaterialInstance(0))
			{
				Mid->SetVectorParameterValue(TEXT("GlasMin"), FLinearColor(-1e6f, -1e6f, 0.f));
				Mid->SetVectorParameterValue(TEXT("GlasMax"), FLinearColor(1e6f, 1e6f, 0.f));
				Mid->SetScalarParameterValue(TEXT("GlasR"), 0.f);
			}
		}
		C->AddInstances(T[i], false);
		for (int32 k = 0; k < Tint[i].Num(); k++) C->SetCustomDataValue(k, 0, Tint[i][k], false);
		C->MarkRenderStateDirty();
		MeadowPieces.Add(C);
	}
	if (Missing > 0) { UE_LOG(LogAntIntro, Warning, TEXT("[AntsEverywhere] Wiese: %d Formen fehlen (AntsEverywhere > Szene neu aufbauen)"), Missing); }

	Sun->SetWorldRotation(FRotationMatrix::MakeFromX(SimSpace::ToUE(Intro::Film::SunDirection())).ToQuat());
	Sun->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
	Sun->SetLightSourceAngle(0.53f);
	Sky->SetWorldLocation(IntroMeadowAt + FVector(0, 0, 60));
	Sky->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	Sky->SkyDistanceThreshold = IntroDomeRadius * 0.5f;
	Sky->bLowerHemisphereIsBlack = false;
	UE_LOG(LogAntIntro, Log, TEXT("[AntsEverywhere] Wiese: %d Teile in %.0f ms aufgebaut"), (int32)All.size(), (FPlatformTime::Seconds() - T0) * 1000.0);
}

void AAntIntro::BuildTube()
{
	bTubeBuilt = true;
	TubeRoot = NewObject<USceneComponent>(this, TEXT("Reagenzglas"), RF_Transient);
	TubeRoot->SetupAttachment(Root);
	TubeRoot->RegisterComponent();
	auto Build = [this](const AntVis::MeshData& Md, const TCHAR* Name)
	{
		return UAntCreaturesComponent::BuildMesh(this, Md, MakeUniqueObjectName(this, UStaticMesh::StaticClass(), Name), true);
	};
	auto Shiny = [this](const TCHAR* Name) -> UMaterialInterface*
	{
		UMaterialInterface* Base = Mat(Name);
		UMaterialInstanceDynamic* Mid = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
		if (Mid) GlassMaterials.Add(Mid);
		return Mid;
	};
	AntVis::MeshData Md;
	Intro::TubeCottonMesh(Md, 0);
	TubePieces.Add(AddMesh(TubeRoot, TEXT("Watte_nass"), Build(Md, TEXT("Watte0_Mesh")), Mat(TEXT("M_Watte_nass")), true));
	Md = AntVis::MeshData();
	Intro::TubeCottonMesh(Md, 1);
	TubePlug = AddMesh(TubeRoot, TEXT("Watte_Stopfen"), Build(Md, TEXT("Watte1_Mesh")), Mat(TEXT("M_Watte")), true);
	TubePieces.Add(TubePlug.Get());
	Md = AntVis::MeshData();
	Intro::TubeShadowMesh(Md);
	TubeShadow = AddMesh(TubeRoot, TEXT("Glasschatten"), Build(Md, TEXT("Glasschatten_Mesh")), Shiny(TEXT("M_Glasschatten")), false);
	TubeShadow->SetTranslucentSortPriority(0);
	TubePieces.Add(TubeShadow.Get());
	Md = AntVis::MeshData();
	Intro::TubeWaterMesh(Md);
	UStaticMeshComponent* Water = AddMesh(TubeRoot, TEXT("Glaswasser"), Build(Md, TEXT("Wasser_Mesh")), Shiny(TEXT("M_Glaswasser")), false);
	Water->SetTranslucentSortPriority(1);
	TubePieces.Add(Water);
	Md = AntVis::MeshData();
	Intro::TubeBubbleMesh(Md);
	UMaterialInterface* GlassMat = Shiny(TEXT("M_Reagenzglas"));
	UStaticMeshComponent* Bubble = AddMesh(TubeRoot, TEXT("Luftblase"), Build(Md, TEXT("Luftblase_Mesh")), GlassMat, false);
	Bubble->SetTranslucentSortPriority(2);
	TubePieces.Add(Bubble);
	Md = AntVis::MeshData();
	Intro::TubeGlassMesh(Md);
	UStaticMeshComponent* Glass = AddMesh(TubeRoot, TEXT("Glas"), Build(Md, TEXT("Glas_Mesh")), GlassMat, false);
	Glass->SetTranslucentSortPriority(3);
	TubePieces.Add(Glass);
}

// ------------------------------------------------------------------------------------------------ Umschalten

void AAntIntro::ShowMeadow(bool bOn)
{
	for (USceneComponent* C : MeadowPieces) if (C) C->SetVisibility(bOn);
	Sun->SetVisibility(bOn);
	Sky->SetVisibility(bOn);
}

void AAntIntro::ShowTube(bool bOn)
{
	for (USceneComponent* C : TubePieces) if (C) C->SetVisibility(bOn);
	TubeLamp->SetVisibility(bOn);
}

void AAntIntro::RoomLight(bool bOn)
{
	if (bOn == !bRoomDark) return;
	bRoomDark = !bOn;
	if (!bOn)
	{
		RoomLights.Reset();
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			if (USceneComponent* L = It->GetLightComponent()) RoomLights.Add(L);
		}
		for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
		{
			if (USceneComponent* L = It->GetLightComponent()) RoomLights.Add(L);
		}
	}
	for (USceneComponent* L : RoomLights) if (L) L->SetVisibility(bOn);
}

void AAntIntro::TakeCamera(bool bOn)
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || bOn == bHasCamera) return;
	bHasCamera = bOn;
	if (AAntTerrarium* T = Terrarium()) T->KeepTableUp(bOn); // das Reagenzglas liegt auf dem Tisch
	if (bOn) PC->SetViewTarget(this);
	else if (PC->GetPawn()) PC->SetViewTarget(PC->GetPawn());
	if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
}

void AAntIntro::PauseTerrarium(bool bPause)
{
	AAntTerrarium* T = Terrarium();
	if (!T) return;
	if (bPause)
	{
		if (!T->bPaused) { T->bPaused = true; bPausedByUs = true; }
	}
	else if (bPausedByUs)
	{
		T->bPaused = false;
		bPausedByUs = false;
	}
}

void AAntIntro::ApplyLight()
{
	Sun->SetIntensity(SunLux);
	Sky->SetIntensity(1.f);
	if (SkyMaterial) SkyMaterial->SetScalarParameterValue(TEXT("Brightness"), SkyBrightness);
	if (Sky->IsVisible()) Sky->RecaptureSky();
	// 7 lx auf 25 cm Abstand; steht als Candela im Licht
	TubeLamp->SetIntensityUnits(ELightUnits::Candelas);
	if (CurPhase != EAntIntroPhase::Film && CurPhase != EAntIntroPhase::Loading) TubeLamp->SetIntensity(TubeLampLux * 0.25f * 0.25f); // im Film ist sie der Aufheller
	const bool bTable = CurPhase == EAntIntroPhase::Tube;
	for (UMaterialInstanceDynamic* Mid : GlassMaterials)
	{
		if (!Mid) continue;
		Mid->SetScalarParameterValue(TEXT("Glanz"), GlassShine * (bTable ? 1.5f : 1.f)); // der Tisch ist hell
		const FVector Axis = TubeRoot ? TubeRoot->GetRightVector() : FVector::RightVector; // Achse des Glases (Unreal Y)
		Mid->SetVectorParameterValue(TEXT("Achse"), FLinearColor((float)Axis.X, (float)Axis.Y, (float)Axis.Z, 0.f));
		Mid->SetScalarParameterValue(TEXT("Licht"), bTable ? TubeLampLux / PI + 0.8f : (SunLux * 0.6f + SkyBrightness) / PI); // weiße Fläche dort
	}
}

/// ApertureCm = Durchmesser der Blende. Kleiner gedachter Sensor, damit die Blendenzahl im üblichen Bereich bleibt.
void AAntIntro::SetLens(float Fov, float FocusCm, float ApertureCm)
{
	Camera->SetFieldOfView(Fov);
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	Camera->PostProcessBlendWeight = 1.f;
	constexpr float SensorMm = 12.f;
	const float FocalMm = 0.5f * SensorMm / FMath::Tan(FMath::DegreesToRadians(Fov * 0.5f));
	PP.bOverride_DepthOfFieldFocalDistance = true;
	PP.bOverride_DepthOfFieldFstop = true;
	PP.bOverride_DepthOfFieldSensorWidth = true;
	PP.DepthOfFieldFocalDistance = FMath::Max(FocusCm, 0.5f);
	PP.DepthOfFieldSensorWidth = SensorMm;
	PP.DepthOfFieldFstop = FMath::Clamp(FocalMm / FMath::Max(ApertureCm * 10.f, 0.05f), 0.7f, 64.f);
	// Außerhalb des Flugs wie im Terrarium (AntCameraPawn): Tiere ganz nah nicht zu Schlieren verwischen
	const bool bStill = CurPhase != EAntIntroPhase::Film && CurPhase != EAntIntroPhase::Loading;
	PP.bOverride_MotionBlurAmount = PP.bOverride_MotionBlurMax = PP.bOverride_MotionBlurTargetFPS = bStill;
	PP.MotionBlurAmount = 0.2f;
	PP.MotionBlurMax = 0.5f;
	PP.MotionBlurTargetFPS = 60;
	PP.bOverride_AutoExposureBias = CurPhase == EAntIntroPhase::Film || CurPhase == EAntIntroPhase::Loading;
	PP.AutoExposureBias = ExposureBias;
}

void AAntIntro::OpenMenu()
{
	if (CurPhase == EAntIntroPhase::Film || CurPhase == EAntIntroPhase::Loading || CurPhase == EAntIntroPhase::Tube) Close();
	CurPhase = EAntIntroPhase::Menu;
	FindSaves();
}

void AAntIntro::FindSaves()
{
	LoadId.Empty();
	LoadError = 0;
	if (!State) State = new FAntIntroState();
	State->Saves = AntSave::List();
	if (const AAntTerrarium* T = Terrarium()) State->Saves.RemoveAll([T](const FAntSaveEntry& E) { return E.Id == T->ColonySave(); });
}

FString AAntIntro::SavedLabel(int32 Index) const { return State && State->Saves.IsValidIndex(Index) ? State->Saves[Index].Label() : FString(); }

FString AAntIntro::LoadMessage() const
{
	return LoadId.IsEmpty() ? AntSave::ErrorText(LoadError) : FString(AE_STR("Wird geladen ...", "Loading ..."));
}

void AAntIntro::ContinueColony(int32 Index)
{
	if (CurPhase != EAntIntroPhase::Menu || !LoadId.IsEmpty() || !State || !State->Saves.IsValidIndex(Index)) return;
	LoadId = State->Saves[Index].Id;
	LoadWait = 3;
}

void AAntIntro::BackToColony()
{
	if (CurPhase != EAntIntroPhase::Menu || !bPlayed || !LoadId.IsEmpty()) return;
	// Wer hierher zurückgeht, spielt diese Kolonie, auch wenn sie bisher nur hinter dem Menü lief: ab jetzt speichern
	if (AAntTerrarium* T = Terrarium()) T->bKeepColony = true;
	Close();
}

void AAntIntro::StartColony()
{
	const bool bAgain = bPlayed;
	Close();
	AAntTerrarium* T = Terrarium();
	if (!T) return;
	T->bKeepColony = true;
	if (!bAgain) return;
	T->bFoundingStart = false;
	T->NestNumber = 0;
	T->bPaused = false; // die neue Kolonie soll nicht stehen, weil die vorige angehalten war
	T->Restart();
}

void AAntIntro::StartFilm(float From, bool bHoldThere)
{
	if (!State) State = new FAntIntroState();
	if (AAntTerrarium* T = Terrarium()) T->bXRay = false;
	ShowTube(false);
	PauseTerrarium(true);
	FilmFrom = FMath::Clamp(From, 0.f, Intro::Film::Duration() - 0.05f);
	bHold = bHoldThere;
	FilmTime = FilmFrom;
	LoadFrames = 0;
	CaptionNow = 0.f;
	FadeWant = 1.f;
	CurPhase = EAntIntroPhase::Loading;
}

void AAntIntro::StartTube(float Days)
{
	if (!State) State = new FAntIntroState();
	AAntTerrarium* T = Terrarium();
	if (T) T->bXRay = false; // im Röntgenbild fehlen Tisch und Zimmer, das Glas schwebte
	PauseTerrarium(true);
	if (!bTubeBuilt) BuildTube();
	if (!Ants)
	{
		Ants = NewObject<UAntCreaturesComponent>(this, TEXT("IntroAmeisen"), RF_Transient);
		Ants->SetupAttachment(Root);
		Ants->RegisterComponent();
	}

	// Kolonie mit genau den Einstellungen, die das Terrarium gleich benutzt
	AntSim::SoilSettings Soil;
	AntSim::AntSettings AntS;
	AntSim::MotionSettings Motion;
	State->Seed = (uint32)FMath::RandRange(1, 999999);
	if (T)
	{
		if (T->NestNumber != 0) State->Seed = (uint32)T->NestNumber;
		T->FillSettings(Soil, AntS, Motion);
	}
	State->Tube = AntSim::FoundingTube();
	State->Tube.Init(AntS.year, State->Seed, AntS.antCount);
	State->View.SetColony(State->Seed);
	State->View.Reset();
	if (Days > 0.f) State->Tube.Advance(Days);
	State->bTubeRunning = true;
	bWasReady = State->Tube.Ready();
	DaysPerSecond = 1.f;

	// Platz auf dem Tisch vor der vorderen Scheibe (Unreal -X), Öffnung nach rechts
	FVector At(-15.0, 0.0, 1.0);
	if (T)
	{
		const FVector Center = T->BlockCenter(0), Size = T->BlockSize(0);
		At = FVector(Center.X - Size.X * 0.5 - 9.0, Center.Y, T->TableTopWorldZ());
	}
	At.Y -= Intro::TubeShape::Length * 0.5f;
	At.Z += Intro::TubeShape::Outer;
	TubeRoot->SetWorldLocationAndRotation(At, FQuat::Identity);
	Ants->HideAll();
	Ants->SetWorldLocationAndRotation(At, FQuat::Identity);
	const FVector LampAt = At + IntroTubeLook + FVector(-13.0, -8.0, 20.0);
	TubeLamp->SetWorldLocationAndRotation(LampAt, FRotationMatrix::MakeFromX(At + IntroTubeLook - LampAt).ToQuat());
	TubeLamp->SetAttenuationRadius(80.f);
	TubeLamp->SetInnerConeAngle(12.f);
	TubeLamp->SetOuterConeAngle(28.f);
	TubeLamp->SetSourceRadius(1.5f);
	TubeLamp->SetUseTemperature(true);
	TubeLamp->SetTemperature(4500.f);

	ShowMeadow(false);
	RoomLight(true);
	ShowTube(true);
	CurPhase = EAntIntroPhase::Tube; // vor ApplyLight: davon hängen Lampe und Glanz ab
	ApplyLight();
	OrbitYaw = CurYaw = -4.f; OrbitPitch = CurPitch = 16.f; OrbitDist = CurDist = 17.f;
	CaptionNow = 0.f;
	bRestarted = false;
	Fade = 1.f; FadeWant = 0.f;
	TakeCamera(true);
	TickTube(0.f);
}

void AAntIntro::SkipFilm()
{
	if (CurPhase == EAntIntroPhase::Film || CurPhase == EAntIntroPhase::Loading) StartTube();
}

void AAntIntro::MoveIn()
{
	if (CurPhase != EAntIntroPhase::Tube || !State || !State->Tube.QueenAlive()) return;
	CurPhase = EAntIntroPhase::Moving;
	bRestarted = false;
	FadeWant = 1.f;
}

void AAntIntro::Close()
{
	if (CurPhase == EAntIntroPhase::Off) return;
	bPlayed = true;
	const bool bOnlyMenu = CurPhase == EAntIntroPhase::Menu;
	CurPhase = EAntIntroPhase::Off;
	CaptionNow = 0.f;
	FadeWant = 0.f;
	if (bOnlyMenu) return;
	ShowMeadow(false);
	ShowTube(false);
	RoomLight(true);
	if (Ants) Ants->HideAll();
	TakeCamera(false);
	PauseTerrarium(false);
}

void AAntIntro::SetColonyCanDie(bool bOn)
{
	AAntTerrarium* T = Terrarium();
	if (!T || T->bColonyCanDie == bOn) return;
	T->bColonyCanDie = bOn;
	FString Err;
	T->ApplySimSetting(TEXT("year.colonyCanDie"), bOn ? TEXT("true") : TEXT("false"), Err); // wirkt auch auf die laufende Kolonie
}

bool AAntIntro::ColonyCanDie() const
{
	const AAntTerrarium* T = Terrarium();
	return !T || T->bColonyCanDie;
}

// ------------------------------------------------------------------------------------------------ Bild für Bild

void AAntIntro::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Fade = FMath::FInterpConstantTo(Fade, FadeWant, FMath::Min(DeltaSeconds, 0.05f), FadeWant > Fade ? 1.8f : 1.1f);
	switch (CurPhase)
	{
		case EAntIntroPhase::Menu:
			if (!LoadId.IsEmpty() && --LoadWait <= 0)
			{
				AAntTerrarium* T = Terrarium();
				const FString Id = LoadId;
				const int32 Error = T ? T->LoadColony(Id) : 0;
				FindSaves();
				LoadError = Error;
				if (T && Error == 0) Close();
			}
			break;
		case EAntIntroPhase::Loading:
		case EAntIntroPhase::Film: TickFilm(DeltaSeconds); break;
		case EAntIntroPhase::Tube: TickTube(DeltaSeconds); break;
		case EAntIntroPhase::Moving:
			TickTube(DeltaSeconds);
			if (Fade >= 0.999f && !bRestarted)
			{
				bRestarted = true;
				if (AAntTerrarium* T = Terrarium())
				{
					T->NestNumber = (int32)State->Seed;
					T->bFoundingStart = true;
					T->FoundingDays = State->Tube.Days;
					T->Restart();
					T->bKeepColony = true;
					// Beides galt nur für diesen Start: sonst wäre jede spätere Königin wieder genau dieselbe
					T->NestNumber = 0;
					T->bFoundingStart = false;
				}
				bPausedByUs = true;
				Close();
			}
			break;
		default: break;
	}
	BlackNow = Fade;
	if (CurPhase == EAntIntroPhase::Film && State) BlackNow = FMath::Max(Fade, State->Frame.black);
}

void AAntIntro::TickFilm(float DeltaSeconds)
{
	if (!State) return;
	if (CurPhase == EAntIntroPhase::Loading)
	{
		// erst schwarz, dann aufbauen (dauert einen Moment), dann einige Bilder im Dunkeln stehen lassen
		if (Fade < 0.999f) return;
		LoadFrames++;
		if (LoadFrames == 3)
		{
			if (!bMeadowBuilt) BuildMeadow();
			if (!bTubeBuilt) BuildTube();
			if (!Ants)
			{
				Ants = NewObject<UAntCreaturesComponent>(this, TEXT("IntroAmeisen"), RF_Transient);
				Ants->SetupAttachment(Root);
				Ants->RegisterComponent();
			}
			Ants->HideAll();
			Ants->SetWorldLocationAndRotation(IntroMeadowAt, FQuat::Identity);
			// am Ende des Films läuft sie in das Glas, das dort offen in der Erde liegt (noch ohne Stopfen)
			const Intro::TubePose Pose = Intro::Film::Tube();
			TubeRoot->SetWorldLocationAndRotation(IntroMeadowAt + SimSpace::ToUE(Pose.pos), FRotationMatrix::MakeFromYZ(SimSpace::ToUE(Pose.axis), FVector::UpVector).ToQuat());
			ShowTube(true);
			TubeLamp->SetVisibility(false);
			if (TubePlug) TubePlug->SetVisibility(false);
			if (TubeShadow) TubeShadow->SetVisibility(false); // gilt nur für den ebenen Tisch
			RoomLight(false);
			ShowMeadow(true);
			TakeCamera(true);
		}
		if (LoadFrames == 6 || LoadFrames == IntroWarmFrames - 5) ApplyLight();
		if (LoadFrames < 3) return;
		if (LoadFrames >= IntroWarmFrames)
		{
			CurPhase = EAntIntroPhase::Film;
			FadeWant = 0.f;
			if (FilmFrom > 0.f) Fade = 0.f;
		}
	}
	else if (!bHold) FilmTime += FMath::Min(DeltaSeconds, 0.05f); // nach einem Hänger nicht springen

	Intro::Frame& F = State->Frame;
	State->Film.At(FilmTime, F);
	Ants->ShowFrame(F.ants);
	const FVector Pos = IntroMeadowAt + SimSpace::ToUE(F.cam.pos), Look = IntroMeadowAt + SimSpace::ToUE(F.cam.target);
	Camera->SetWorldLocationAndRotation(Pos, FRotationMatrix::MakeFromX(Look - Pos).ToQuat());
	SetLens(F.cam.fov, F.cam.focus, 0.3f * F.cam.blur);
	const bool bFill = F.cam.fill * FillLight > 0.f;
	if (TubeLamp->IsVisible() != bFill) TubeLamp->SetVisibility(bFill);
	if (bFill)
	{
		// wie ein weißer Karton neben dem Objektiv: groß, weich, etwas von oben
		const FVector Dir = (Look - Pos).GetSafeNormal(), Side = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
		const FVector Target = Pos + Dir * F.cam.focus, At = Pos - Dir * 2.0 + Side * 3.0 + FVector(0.0, 0.0, 2.5);
		const float Meters = (float)FVector::Dist(At, Target) * 0.01f;
		TubeLamp->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromX(Target - At).ToQuat());
		TubeLamp->SetAttenuationRadius(60.f);
		TubeLamp->SetInnerConeAngle(20.f);
		TubeLamp->SetOuterConeAngle(45.f);
		TubeLamp->SetTemperature(5600.f);
		TubeLamp->SetIntensity(F.cam.fill * FillLight * Meters * Meters);
	}
	if (F.cut)
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
	const FString Said = UTF8_TO_TCHAR(AntLang::IsEnglish() ? F.textEn : F.text);
	if (!Said.IsEmpty()) CaptionText = Said;
	CaptionNow = Said.IsEmpty() || CurPhase == EAntIntroPhase::Loading ? 0.f : F.textAlpha;
	if (CurPhase == EAntIntroPhase::Film && !bHold && FilmTime >= Intro::Film::Duration()) StartTube();
}

void AAntIntro::TickTube(float DeltaSeconds)
{
	if (!State || !State->bTubeRunning || !TubeRoot || !Ants) return;
	AntSim::FoundingTube& Tube = State->Tube;
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	if (CurPhase == EAntIntroPhase::Tube && Tube.QueenAlive() && DaysPerSecond > 0.f)
	{
		Tube.Advance(Dt * DaysPerSecond);
		if (Tube.Ready() && !bWasReady)
		{
			// die ersten Arbeiterinnen sind da: Zeit anhalten, der Spieler entscheidet
			bWasReady = true;
			DaysPerSecond = 0.f;
		}
	}
	State->View.Update(Tube, Dt);

	const float K = 1.f - FMath::Exp(-10.f * Dt);
	CurYaw = FMath::Lerp(CurYaw, OrbitYaw, K);
	CurPitch = FMath::Lerp(CurPitch, OrbitPitch, K);
	CurDist = FMath::Lerp(CurDist, OrbitDist, K);
	const float P = FMath::DegreesToRadians(CurPitch), Y = FMath::DegreesToRadians(CurYaw);
	const FVector Local = IntroTubeLook + FVector(-CurDist * FMath::Cos(P) * FMath::Cos(Y), -CurDist * FMath::Cos(P) * FMath::Sin(Y), CurDist * FMath::Sin(P));
	State->TubeAnts.Clear();
	State->View.Draw(State->TubeAnts, SimSpace::ToSim(Local));
	Ants->ShowFrame(State->TubeAnts);
	const FVector Base = TubeRoot->GetComponentLocation();
	Camera->SetWorldLocationAndRotation(Base + Local, FRotationMatrix::MakeFromX(IntroTubeLook - Local).ToQuat());
	SetLens(36.f, CurDist, 0.14f);
}

void AAntIntro::Orbit(float DYaw, float DPitch)
{
	OrbitYaw = FMath::Clamp(OrbitYaw + DYaw, -70.f, 70.f);
	OrbitPitch = FMath::Clamp(OrbitPitch + DPitch, 3.f, 80.f);
}

void AAntIntro::Zoom(float Factor) { OrbitDist = FMath::Clamp(OrbitDist * Factor, 3.f, 30.f); }

// ------------------------------------------------------------------------------------------------ Texte

float AAntIntro::TubeDays() const { return State ? State->Tube.Days : 0.f; }
int32 AAntIntro::TubeWorkers() const { return State ? State->Tube.Workers() : 0; }
bool AAntIntro::TubeReady() const { return State && State->Tube.Ready(); }
bool AAntIntro::QueenAlive() const { return !State || State->Tube.QueenAlive(); }

FString AAntIntro::TubeCounts() const
{
	if (!State) return FString();
	const int32 Eggs = State->Tube.Colony.Count(1), Larvae = State->Tube.Colony.Count(2), Pupae = State->Tube.Colony.Count(3), W = State->Tube.Workers();
	return FString::Printf(TEXT("%d %s, %d %s, %d %s, %d %s"), Eggs, Eggs == 1 ? AE_STR("Ei", "egg") : AE_STR("Eier", "eggs"), Larvae, Larvae == 1 ? AE_STR("Larve", "larva") : AE_STR("Larven", "larvae"),
		Pupae, Pupae == 1 ? AE_STR("Puppe", "pupa") : AE_STR("Puppen", "pupae"), W, W == 1 ? AE_STR("Arbeiterin", "worker") : AE_STR("Arbeiterinnen", "workers"));
}

FString AAntIntro::TubeStory() const
{
	if (!State) return FString();
	const AntSim::FoundingTube& Tube = State->Tube;
	if (!Tube.QueenAlive()) return AE_STR("Die Königin ist gestorben. Das passiert auch in der Natur den meisten Gründerinnen.", "The queen has died. In nature, too, this happens to most founding queens.");
	if (Tube.Ready()) return AE_STR("Die ersten Arbeiterinnen sind da. Die kleine Kolonie ist bereit für ihr Terrarium.", "The first workers are here. The small colony is ready for its terrarium.");
	if (Tube.Workers() > 0) return AE_STR("Die ersten Arbeiterinnen schlüpfen. Sie bleiben kleiner als alle, die nach ihnen kommen.", "The first workers are emerging. They stay smaller than all who come after them.");
	if (Tube.Colony.Count(3) > 0) return AE_STR("Die ersten Larven haben sich eingesponnen. Im Kokon werden sie zu Arbeiterinnen.", "The first larvae have spun their cocoons. Inside, they turn into workers.");
	if (Tube.Colony.Count(2) > 0) return AE_STR("Die Larven sind geschlüpft. Die Königin füttert sie aus ihren eigenen Reserven, dafür baut sie ihre Flugmuskeln ab.", "The larvae have hatched. The queen feeds them from her own reserves by breaking down her flight muscles.");
	if (Tube.Colony.Count(1) > 0) return AE_STR("Die ersten Eier. Bis die Arbeiterinnen da sind, frisst die Königin nichts.", "The first eggs. The queen eats nothing until the workers arrive.");
	return AE_STR("Dunkel, feucht und ruhig: Hier gründet sie ihre Kolonie.", "Dark, damp and quiet: this is where she founds her colony.");
}

// ------------------------------------------------------------------------------------------------ Konsole

namespace
{
	// ant.intro menue | film [sekunde] [halt] | glas [tage] | ein | aus | sonne <lx> | himmel <x> | belichtung <x> | glaslampe <lx> | glanz <x> | aufheller <x>
	FAutoConsoleCommandWithWorldAndArgs GAntCmdIntro(
		TEXT("ant.intro"), TEXT("ant.intro menue | film [sekunde] [halt] | glas [tage] | einsetzen | aus | sonne/himmel/belichtung/glaslampe/glanz/aufheller <wert>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntIntro* I = AAntIntro::Get(W);
			if (!I) return;
			const FString What = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("menue"));
			const float V = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f;
			if (What == TEXT("film")) I->StartFilm(V, Args.Num() > 2);
			else if (What == TEXT("glas")) I->StartTube(V);
			else if (What == TEXT("einsetzen")) I->MoveIn();
			else if (What == TEXT("aus")) I->Close();
			else if (What == TEXT("menue")) I->OpenMenu();
			else if (Args.Num() > 1)
			{
				if (What == TEXT("sonne")) I->SunLux = V;
				else if (What == TEXT("himmel")) I->SkyBrightness = V;
				else if (What == TEXT("belichtung")) I->ExposureBias = V;
				else if (What == TEXT("glaslampe")) I->TubeLampLux = V;
				else if (What == TEXT("glanz")) I->GlassShine = V;
				else if (What == TEXT("aufheller")) I->FillLight = V;
				I->ApplyLight();
			}
			UE_LOG(LogAntIntro, Display, TEXT("Intro: Sonne %.2f, Himmel %.2f, Belichtung %.2f, Glaslampe %.2f, Glanz %.2f, Aufheller %.2f, Phase %d"), I->SunLux, I->SkyBrightness, I->ExposureBias, I->TubeLampLux, I->GlassShine, I->FillLight, (int32)I->Phase());
		}));
}
