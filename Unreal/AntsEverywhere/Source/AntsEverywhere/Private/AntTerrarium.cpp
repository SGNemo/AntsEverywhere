#include "AntTerrarium.h"
#include "SimSpace.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "HAL/PlatformTime.h"

#include "antsim/SimWorld.h"
#include "antsim/SurfaceNetsJob.h"
#include "antsim/CavityMeshJob.h"
#include "antsim/AntRig.h"

using AntSim::float3;
using AntSim::int3;
using AntSim::int2;
namespace amath = AntSim::math;

/// Alles, was die Simulation braucht (reines C++, kein UObject).
struct FAntSimState
{
	AntSim::SoilSettings Soil;
	AntSim::AntSettings Ants;
	AntSim::MotionSettings Motion;
	AntSim::SimWorld World;
	AntSim::AntRigSystem Rig;
	bool bInitialized = false;

	// Puffer für den Mesh-Bau eines Chunks
	AntSim::NativeArray<float3> Vertices, Normals;
	AntSim::NativeArray<AntSim::float2> Uvs, Wetness;
	AntSim::NativeArray<int> Indices, Counts, VertexMap;
	AntSim::NativeArray<float> Density;

	FAntSimState()
	{
		Vertices.Allocate(AntSim::SurfaceNetsJob::MaxVertices());
		Normals.Allocate(AntSim::SurfaceNetsJob::MaxVertices());
		Uvs.Allocate(AntSim::SurfaceNetsJob::MaxVertices());
		Wetness.Allocate(AntSim::SurfaceNetsJob::MaxVertices());
		Indices.Allocate(AntSim::SurfaceNetsJob::MaxIndices());
		VertexMap.Allocate(AntSim::SurfaceNetsJob::MaxVertices());
		Counts.Allocate(1 + 2 * AntSim::SurfaceNetsJob::Submeshes);
		Density.Allocate(AntSim::SurfaceNetsJob::MaxDensity());
	}
	~FAntSimState()
	{
		World.Dispose();
		Rig.Dispose();
		Vertices.Dispose(); Normals.Dispose(); Uvs.Dispose(); Wetness.Dispose();
		Indices.Dispose(); Counts.Dispose(); VertexMap.Dispose(); Density.Dispose();
	}

	const AntSim::GridInfo& Grid() const { return World.Soil.Grid; }
};

namespace
{
	// Engine-Grundformen: Kugel und Würfel 100 cm, Zylinder 100 cm hoch (Mitte im Ursprung), Radius 50 cm.
	constexpr float BasicSize = 100.f;

	FTransform Blob(const float3& pos, const float3& fwd, const float3& up, const float3& scaleUnity)
	{
		return SimSpace::TRS(pos, fwd, up, scaleUnity * (1.f / BasicSize));
	}

	/// Stab von a nach b mit Dicke thick (wie RigMatrixJob.Rod, aber für den Engine-Zylinder).
	FTransform Rod(const float3& a, const float3& b, float thick, const float3& up)
	{
		float3 d = b - a;
		float len = amath::length(d);
		float3 dir = len > 1e-6f ? d / len : float3(0, 0, 1);
		float3 u = amath::abs(amath::dot(dir, up)) > 0.95f ? amath::cross(dir, float3(1, 0, 0)) : up;
		const FVector Z = SimSpace::ToUE(dir), X = SimSpace::ToUE(u);
		FRotator R = FRotationMatrix::MakeFromZX(Z, X).Rotator();
		float l = amath::max(len, 1e-4f);
		return FTransform(R, SimSpace::ToUE((a + b) * 0.5f), FVector(thick / BasicSize, thick / BasicSize, l / BasicSize));
	}

	bool IsCut(const AntSim::CutInfo& cut, const int3& p, const int3& size) { return cut.IsCut(p, size); }
}

AAntTerrarium::AAntTerrarium()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereF(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylF(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeF(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicF(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	SphereMesh = SphereF.Object;
	CylinderMesh = CylF.Object;
	CubeMesh = CubeF.Object;
	BasicMaterial = BasicF.Object;

	SandMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Sand"));
	SandMesh->SetupAttachment(Root);
	SandMesh->bUseAsyncCooking = true;
	SandMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	XRayMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Roentgen"));
	XRayMesh->SetupAttachment(Root);
	XRayMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	XRayMesh->SetCastShadow(false);
	XRayMesh->SetVisibility(false);

	AntParts = MakeISM(TEXT("Ameisen_Koerper"), SphereMesh, true);
	AntRods = MakeISM(TEXT("Ameisen_Beine"), CylinderMesh, true);
	CallowParts = MakeISM(TEXT("Jungtiere_Koerper"), SphereMesh, true);
	CallowRods = MakeISM(TEXT("Jungtiere_Beine"), CylinderMesh, true);
	Grains = MakeISM(TEXT("Kruemel"), SphereMesh, true);
	Brood = MakeISM(TEXT("Brut"), SphereMesh, true);
	Honey = MakeISM(TEXT("Honig"), SphereMesh, true);
	TrailMarks = MakeISM(TEXT("Duft_Weg"), CubeMesh, false);
	DigMarks = MakeISM(TEXT("Duft_Graben"), CubeMesh, false);
	FoodMarks = MakeISM(TEXT("Duft_Futter"), CubeMesh, false);
}

UInstancedStaticMeshComponent* AAntTerrarium::MakeISM(const TCHAR* Name, UStaticMesh* Mesh, bool bShadows)
{
	UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	C->SetupAttachment(Root);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadows);
	C->SetMobility(EComponentMobility::Movable);
	return C;
}

UMaterialInterface* AAntTerrarium::Colored(UMaterialInterface* Preferred, const FLinearColor& Color, bool bEmissive)
{
	if (Preferred) return Preferred;
	UMaterialInterface* Base = bEmissive && PheromoneMaterial ? PheromoneMaterial.Get() : BasicMaterial.Get();
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
	M->SetVectorParameterValue(TEXT("Color"), Color);
	DynamicMaterials.Add(M);
	return M;
}

AAntTerrarium::~AAntTerrarium() { FreeSim(); }

void AAntTerrarium::FreeSim()
{
	delete Sim;
	Sim = nullptr;
}

void AAntTerrarium::BeginPlay()
{
	Super::BeginPlay();
	InitSimulation();
}

void AAntTerrarium::EndPlay(const EEndPlayReason::Type Reason)
{
	FreeSim();
	Super::EndPlay(Reason);
}

void AAntTerrarium::InitSimulation()
{
	FreeSim();
	Sim = new FAntSimState();
	FAntSimState& S = *Sim;
	if (AntCount > 0) S.Ants.antCount = AntCount;
	else AntCount = S.Ants.antCount;
	S.Ants.colonyGrows = bColonyGrows;
	S.Ants.nestStart = NestStart == EAntNestStart::Zufaellig ? AntSim::NestStart::Zufaellig : AntSim::NestStart::Vorne;
	if (DetailDistance <= 0.f) DetailDistance = S.Motion.detailDistance;

	uint32 Seed = NestNumber != 0 ? (uint32)NestNumber : (uint32)FMath::RandRange(1, 999999);
	S.World.Init(&S.Soil, &S.Ants, Seed, &S.Motion);
	S.bInitialized = true;
	TickAccumulator = 0.0;
	LastCutSide = LastCutDepth = -1;

	SandMesh->ClearAllMeshSections();
	XRayMesh->ClearAllMeshSections();
	LoadDefaultMaterials();
	BuildStaticParts();
	ApplyMaterials();
	S.World.Soil.MarkAllDirty();
	// Erstes Bild: alle Chunks sofort bauen
	RemeshDirtyChunks(INT32_MAX);
}

void AAntTerrarium::LoadDefaultMaterials()
{
	auto Load = [](TObjectPtr<UMaterialInterface>& Slot, const TCHAR* Name) {
		if (Slot) return;
		const FString Path = FString::Printf(TEXT("%s/%s.%s"), MaterialFolder, Name, Name);
		Slot = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Slot) UE_LOG(LogTemp, Warning, TEXT("[AntsEverywhere] Material %s fehlt (Aufbau-Skript noch nicht gelaufen?), nehme Ersatzfarbe"), *Path);
	};
	Load(SandMaterial, TEXT("M_Sand"));
	Load(XRayMaterial, TEXT("M_Roentgen"));
	Load(GlassMaterial, TEXT("M_Glas"));
	Load(TableMaterial, TEXT("M_Holz"));
	Load(AntMaterial, TEXT("M_Ameise"));
	Load(CallowMaterial, TEXT("M_Jungtier"));
	Load(BroodMaterial, TEXT("M_Brut"));
	Load(GrainMaterial, TEXT("M_Korn"));
	Load(HoneyMaterial, TEXT("M_Honig"));
	Load(FrameMaterial, TEXT("M_Rahmen"));
	Load(PheromoneMaterial, TEXT("M_Duft"));
}

void AAntTerrarium::ApplyMaterials()
{
	XRayInstance = nullptr;
	if (XRayMaterial)
	{
		XRayInstance = UMaterialInstanceDynamic::Create(XRayMaterial, this);
		XRayInstance->SetScalarParameterValue(TEXT("SoilTop"), Sim ? Sim->World.Soil.SoilTop * Sim->Soil.cellSize : 12.f);
	}

	// Farben wie im Unity-Prototyp/Bildtest (linear)
	AntParts->SetMaterial(0, Colored(AntMaterial, FLinearColor(0.004f, 0.0035f, 0.003f)));
	AntRods->SetMaterial(0, Colored(AntMaterial, FLinearColor(0.004f, 0.0035f, 0.003f)));
	CallowParts->SetMaterial(0, Colored(CallowMaterial, FLinearColor(0.147f, 0.089f, 0.055f)));
	CallowRods->SetMaterial(0, Colored(CallowMaterial, FLinearColor(0.147f, 0.089f, 0.055f)));
	Grains->SetMaterial(0, Colored(GrainMaterial ? GrainMaterial.Get() : SandMaterial.Get(), FLinearColor(0.21f, 0.12f, 0.055f)));
	Brood->SetMaterial(0, Colored(BroodMaterial, FLinearColor(0.85f, 0.79f, 0.6f)));
	Honey->SetMaterial(0, Colored(HoneyMaterial, FLinearColor(0.6f, 0.3f, 0.02f)));
	TrailMarks->SetMaterial(0, Colored(nullptr, FLinearColor(0.1f, 0.35f, 1.f), true));
	DigMarks->SetMaterial(0, Colored(nullptr, FLinearColor(1.f, 0.45f, 0.05f), true));
	FoodMarks->SetMaterial(0, Colored(nullptr, FLinearColor(0.15f, 0.9f, 0.2f), true));
}

void AAntTerrarium::BuildStaticParts()
{
	for (UStaticMeshComponent* C : Boxes) if (C) C->DestroyComponent();
	for (UStaticMeshComponent* C : GlassPanes) if (C) C->DestroyComponent();
	if (Table) Table->DestroyComponent();
	Boxes.Reset();
	GlassPanes.Reset();
	Table = nullptr;

	const AntSim::SoilSettings& s = Sim->Soil;
	const float w = s.sizeX * s.cellSize, h = s.sizeY * s.cellSize, d = s.sizeZ * s.cellSize;
	const float bar = 0.35f, glass = 0.3f;

	auto Box = [this](const TCHAR* Name, float3 center, float3 size, UMaterialInterface* Mat, bool bShadow) {
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), Name));
		C->SetupAttachment(Root);
		C->SetStaticMesh(CubeMesh);
		C->SetRelativeLocation(SimSpace::ToUE(center));
		C->SetRelativeScale3D(FVector(size.z, size.x, size.y) / BasicSize);
		if (Mat) C->SetMaterial(0, Mat);
		C->SetCastShadow(bShadow);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		return C;
	};

	UMaterialInterface* Frame = Colored(FrameMaterial, FLinearColor(0.02f, 0.02f, 0.022f));
	const float hx = w * 0.5f + bar * 0.5f, hz = d * 0.5f + bar * 0.5f;
	for (int sx = -1; sx <= 1; sx += 2)
		for (int sz = -1; sz <= 1; sz += 2)
			Boxes.Add(Box(TEXT("Kante"), float3(sx * hx, h * 0.5f, sz * hz), float3(bar, h, bar), Frame, true));
	for (float y : {-bar * 0.5f, h + bar * 0.5f})
	{
		Boxes.Add(Box(TEXT("Kante"), float3(0, y, -hz), float3(w + bar * 2, bar, bar), Frame, true));
		Boxes.Add(Box(TEXT("Kante"), float3(0, y, hz), float3(w + bar * 2, bar, bar), Frame, true));
		Boxes.Add(Box(TEXT("Kante"), float3(-hx, y, 0), float3(bar, bar, d), Frame, true));
		Boxes.Add(Box(TEXT("Kante"), float3(hx, y, 0), float3(bar, bar, d), Frame, true));
	}
	Boxes.Add(Box(TEXT("Bodenplatte"), float3(0, -bar * 0.5f, 0), float3(w, bar, d), Frame, true));
	Table = Box(TEXT("Tisch"), float3(0, -bar - 1.5f, 0), float3(w * 5, 3, d * 6), Colored(TableMaterial, FLinearColor(0.25f, 0.13f, 0.06f)), true);

	if (GlassMaterial)
	{
		GlassPanes.Add(Box(TEXT("Glas_Vorne"), float3(0, h / 2, -d / 2 - glass / 2), float3(w, h, glass), GlassMaterial, false));
		GlassPanes.Add(Box(TEXT("Glas_Hinten"), float3(0, h / 2, d / 2 + glass / 2), float3(w, h, glass), GlassMaterial, false));
		GlassPanes.Add(Box(TEXT("Glas_Links"), float3(-w / 2 - glass / 2, h / 2, 0), float3(glass, h, d), GlassMaterial, false));
		GlassPanes.Add(Box(TEXT("Glas_Rechts"), float3(w / 2 + glass / 2, h / 2, 0), float3(glass, h, d), GlassMaterial, false));
	}
}

void AAntTerrarium::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Sim || !Sim->bInitialized) return;
	FAntSimState& S = *Sim;
	const float TickSeconds = AntSim::SimWorld::TickSeconds;

	// --- Simulation: so viele Ticks, wie die Zeit verlangt, aber höchstens MaxSimMsPerFrame Rechenzeit
	const double T0 = FPlatformTime::Seconds();
	int32 Ticks = 0;
	if (!bPaused)
	{
		TickAccumulator += DeltaSeconds * TimeScale / TickSeconds;
		int32 Want = (int32)TickAccumulator;
		TickAccumulator -= Want;
		const int32 Batch = 4;
		while (Ticks < Want)
		{
			int32 n = FMath::Min(Batch, Want - Ticks);
			S.World.ScheduleTicks(n);
			Ticks += n;
			if ((FPlatformTime::Seconds() - T0) * 1000.0 > MaxSimMsPerFrame)
			{
				TickAccumulator = 0.0; // Rechner kommt nicht hinterher: Zeitraffer wird gedeckelt
				break;
			}
		}
		if (Ticks > 0) S.World.AfterTicks();
	}
	if (DeltaSeconds > 0.f)
		EffectiveSpeed = FMath::Lerp(EffectiveSpeed, Ticks * TickSeconds / DeltaSeconds, 0.05f);
	const float BodyDt = bPaused ? 0.f : FMath::Min(DeltaSeconds * TimeScale, Ticks * TickSeconds + TickSeconds);

	// --- Ansicht umschalten (Röntgen, Schnitt) => betroffene Darstellung neu bauen
	if (bXRay != bXRayShown)
	{
		bXRayShown = bXRay;
		SandMesh->SetVisibility(!bXRay);
		XRayMesh->SetVisibility(bXRay);
		if (Table) Table->SetVisibility(!bXRay);
		for (UStaticMeshComponent* C : GlassPanes) if (C) C->SetVisibility(!bXRay);
		S.World.Soil.MarkAllDirty();
	}
	if (CutSide != LastCutSide || CutDepth != LastCutDepth)
	{
		LastCutSide = CutSide;
		LastCutDepth = CutDepth;
		S.World.Soil.MarkAllDirty();
	}
	RemeshDirtyChunks(24);
	SimMilliseconds = FMath::Lerp(SimMilliseconds, (float)((FPlatformTime::Seconds() - T0) * 1000.0), 0.1f);

	DrawAnts(BodyDt);
	if (bShowPheromones) DrawPheromones();
	else if (TrailMarks->GetInstanceCount() > 0)
	{
		TrailMarks->ClearInstances();
		DigMarks->ClearInstances();
		FoodMarks->ClearInstances();
	}
}

void AAntTerrarium::RemeshDirtyChunks(int32 MaxChunks)
{
	FAntSimState& S = *Sim;
	AntSim::SoilSystem& Soil = S.World.Soil;
	const AntSim::GridInfo g = Soil.Grid;
	AntSim::CutInfo cut;
	cut.side = CutSide;
	cut.depth = CutDepth;
	cut.topY = Soil.SoilTop;
	UProceduralMeshComponent* Target = bXRay ? XRayMesh.Get() : SandMesh.Get();
	UMaterialInterface* Mat = bXRay ? (XRayInstance ? (UMaterialInterface*)XRayInstance.Get() : XRayMaterial.Get()) : SandMaterial.Get();
	if (!Mat) Mat = Colored(nullptr, bXRay ? FLinearColor(0.3f, 0.6f, 1.f) : FLinearColor(0.32f, 0.22f, 0.12f));

	TArray<FVector> V;
	TArray<FVector> N;
	TArray<FVector2D> UV;
	TArray<int32> Tri;
	TArray<FLinearColor> Col;
	TArray<FProcMeshTangent> Tan;

	int32 Done = 0;
	for (int32 ci = 0; ci < Soil.ChunkDirty.Length() && Done < MaxChunks; ci++)
	{
		if (Soil.ChunkDirty[ci] == 0) continue;
		Soil.ChunkDirty[ci] = 0;
		Done++;
		int3 c(ci % g.chunks.x, (ci / g.chunks.x) % g.chunks.y, ci / (g.chunks.x * g.chunks.y));

		int vc = 0, ic = 0;
		if (bXRay)
		{
			AntSim::CavityMeshJob job;
			job.grid = g; job.cut = cut; job.chunk = c; job.cells = Soil.Cells; job.initialHeight = Soil.InitialHeight;
			job.vertices = S.Vertices; job.normals = S.Normals; job.uvs = S.Uvs; job.indices = S.Indices;
			job.vertexMap = S.VertexMap; job.density = S.Density; job.counts = S.Counts;
			job.Execute();
			vc = S.Counts[0];
			ic = S.Counts[1];
		}
		else
		{
			AntSim::SurfaceNetsJob job;
			job.grid = g; job.cut = cut; job.chunk = c; job.textureTile = 1.5f;
			job.cells = Soil.Cells; job.moisture = Soil.Moisture;
			job.vertices = S.Vertices; job.normals = S.Normals; job.uvs = S.Uvs; job.wetness = S.Wetness; job.indices = S.Indices;
			job.vertexMap = S.VertexMap; job.density = S.Density; job.counts = S.Counts;
			job.Execute();
			vc = S.Counts[0];
			// Teil-Meshes liegen hintereinander im Index-Puffer: alle zusammen als ein Abschnitt
			for (int sm = 0; sm < AntSim::SurfaceNetsJob::Submeshes; sm++) ic = FMath::Max(ic, S.Counts[1 + sm] + S.Counts[7 + sm]);
		}

		if (vc == 0 || ic == 0)
		{
			Target->ClearMeshSection(ci);
			continue;
		}
		V.SetNum(vc); N.SetNum(vc); UV.SetNum(vc);
		for (int i = 0; i < vc; i++)
		{
			V[i] = SimSpace::ToUE(S.Vertices[i]);
			N[i] = SimSpace::ToUE(S.Normals[i]);
			// Sand: UV0 = (Feuchte, lose Krümel) wie im Bildtest; Röntgen: UV wie geliefert
			UV[i] = bXRay ? FVector2D(S.Uvs[i].x, S.Uvs[i].y) : FVector2D(S.Wetness[i].x, S.Wetness[i].y);
		}
		Tri.SetNum(ic);
		for (int i = 0; i < ic; i++) Tri[i] = S.Indices[i];
		Target->CreateMeshSection_LinearColor(ci, V, Tri, N, UV, Col, Tan, false);
		Target->SetMaterial(ci, Mat);
	}
}

void AAntTerrarium::SetInstances(UInstancedStaticMeshComponent* C, const TArray<FTransform>& T)
{
	const int32 Have = C->GetInstanceCount();
	if (Have != T.Num())
	{
		C->ClearInstances();
		if (T.Num() > 0) C->AddInstances(T, false);
		return;
	}
	if (T.Num() > 0) C->BatchUpdateInstancesTransforms(0, T, false, true, true);
}

void AAntTerrarium::DrawAnts(float BodyDt)
{
	FAntSimState& S = *Sim;
	AntSim::SimWorld& W = S.World;
	const AntSim::GridInfo g = W.Soil.Grid;
	AntSim::CutInfo cut;
	cut.side = CutSide; cut.depth = CutDepth; cut.topY = W.Soil.SoilTop;
	AntSim::AntSystem& Colony = W.Ants;
	AntSim::AntMotion& Motion = W.Motion;

	// Körper bewegen (nur fürs Zeichnen) und Beine/Fühler stellen
	Motion.ScheduleBodies(BodyDt, &Colony, &W.Soil);

	// Welche Ameisen bekommen Beine? Nächste zur Kamera, höchstens MaxDetailed (wie RigDetailJob)
	const int32 MaxDetailed = 400;
	float3 cam(0, 10, -30);
	if (const UWorld* World = GetWorld())
		if (const APlayerController* PC = World->GetFirstPlayerController())
			if (PC->PlayerCameraManager)
				cam = SimSpace::ToSim(GetActorTransform().InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation()));

	const int n = Colony.Ants.Length();
	S.Rig.Ensure(n);
	{
		int ring[16] = {};
		const float d2max = DetailDistance * DetailDistance;
		for (int i = 0; i < n; i++)
		{
			if (Colony.Ants[i].state == AntSim::AntState::Unborn || Motion.Bodies[i].init == 0) continue;
			float d2 = amath::distancesq(Motion.Bodies[i].thorax, cam);
			if (d2 > d2max) continue;
			ring[amath::min(15, (int)(amath::sqrt(d2 / d2max) * 16.f))]++;
		}
		int limitRing = 16, sum = 0;
		for (int r = 0; r < 16; r++)
		{
			sum += ring[r];
			if (sum > MaxDetailed) { limitRing = r; break; }
		}
		const float limit = DetailDistance * limitRing / 16.f, l2 = limit * limit;
		for (int i = 0; i < n; i++)
		{
			bool on = Colony.Ants[i].state != AntSim::AntState::Unborn && Motion.Bodies[i].init != 0 && amath::distancesq(Motion.Bodies[i].thorax, cam) <= l2;
			S.Rig.Detail[i] = (AntSim::byte)(on ? 1 : 0);
		}
	}
	S.Rig.Schedule(&Motion, &Colony, &W.Soil);

	// Lage aller Teile (wie RigMatrixJob): nahe Ameisen mit Beinen, ferne nur Kopf/Brust/Hinterleib
	static TArray<FTransform> Parts, Rods, PartsC, RodsC, GrainT, BroodT, HoneyT;
	Parts.Reset(); Rods.Reset(); PartsC.Reset(); RodsC.Reset(); GrainT.Reset(); BroodT.Reset(); HoneyT.Reset();
	const float callowAge = S.Ants.callowAge;
	for (int i = 0; i < n; i++)
	{
		const AntSim::Ant& a = Colony.Ants[i];
		const AntSim::AntBody& b = Motion.Bodies[i];
		if (a.state == AntSim::AntState::Unborn || b.init == 0) continue;
		int3 c = g.WorldToCell(b.thorax);
		if (cut.IsCut(c, g.size)) continue;
		const float s = b.scale > 0.f ? b.scale : 1.f;
		const bool callow = a.state != AntSim::AntState::Queen && a.age < callowAge;
		TArray<FTransform>& P = callow ? PartsC : Parts;
		TArray<FTransform>& R = callow ? RodsC : Rods;

		const float3 up = b.up;
		const float3 axis = amath::normalizesafe(b.head - b.gaster, float3(0, 0, 1));
		const float3 fwdT = amath::normalizesafe(b.head - b.thorax, axis);
		const float3 fwdG = amath::normalizesafe(b.thorax - b.gaster, axis);

		const float sw = 1.f + 0.3f * b.fill, sl = 1.f + 0.12f * b.fill;
		P.Add(Blob(b.gaster - fwdG * 0.19f * s * (sl - 1.f) * 0.5f, fwdG, up, float3(0.12f * sw, 0.105f * sw, 0.19f * sl) * s));
		P.Add(Blob(b.thorax + up * 0.006f * s, fwdG, up, float3(0.06f, 0.065f, 0.15f) * s));
		P.Add(Blob(b.head, fwdT, up, float3(0.09f, 0.075f, 0.095f) * s));
		if (S.Rig.Detail[i] != 0)
		{
			P.Add(Blob(amath::lerp(b.thorax, b.gaster, 0.42f) + up * 0.008f * s, fwdG, up, float3(0.03f, 0.05f, 0.03f) * s));
			const int jb = i * AntSim::RigLayout::JointsPerAnt;
			for (int k = 0; k < AntSim::RigLayout::Legs; k++)
			{
				float3 hip = S.Rig.Joints[jb + k * 3], knee = S.Rig.Joints[jb + k * 3 + 1], foot = S.Rig.Joints[jb + k * 3 + 2];
				R.Add(Rod(hip, knee, 0.016f * s, up));
				R.Add(Rod(knee, foot, 0.011f * s, up));
			}
			for (int sd = 0; sd < 2; sd++)
			{
				int ab = jb + AntSim::RigLayout::Legs * 3 + sd * 3;
				R.Add(Rod(S.Rig.Joints[ab], S.Rig.Joints[ab + 1], 0.010f * s, up));
				R.Add(Rod(S.Rig.Joints[ab + 1], S.Rig.Joints[ab + 2], 0.011f * s, up));
			}
			// Mandibeln
			float3 side = amath::normalizesafe(amath::cross(up, fwdT), float3(1, 0, 0));
			float open = Motion.Gait[i].mode == AntSim::GaitMode::Meet || b.meetT > 0.f ? 0.6f
				: (a.state == AntSim::AntState::Carry || a.state == AntSim::AntState::BroodCarry) ? 0.45f : 0.25f;
			if (b.act == AntSim::FoodRole::Donor) open = 0.85f;
			else if (b.act == AntSim::FoodRole::Receiver || b.act == AntSim::FoodRole::Drink || b.act == AntSim::FoodRole::FeedLarva) open = 0.55f;
			for (int sd = -1; sd <= 1; sd += 2)
			{
				float3 root = b.head + fwdT * 0.04f * s + side * (float)sd * 0.022f * s - up * 0.012f * s;
				float3 dir = amath::normalizesafe(fwdT - side * (float)sd * open, fwdT);
				R.Add(Rod(root, root + dir * 0.04f * s, 0.012f * s, up));
			}
		}
		if (a.state == AntSim::AntState::Carry)
		{
			// Krümel zwischen den Mandibeln (Zelle × 0,9 × Körpergröße)
			float3 gp = b.head + fwdT * 0.075f * s - up * 0.005f * s;
			GrainT.Add(Blob(gp, fwdT, up, float3(g.cell * 0.9f * s)));
		}
	}

	// Brut: Eier klein, Larven mittel, Puppen (Kokons) groß und länglich
	for (int bi = 0; bi < Colony.BroodItems.Length(); bi++)
	{
		const AntSim::Brood& br = Colony.BroodItems[bi];
		if (br.stage == AntSim::Brood::None) continue;
		if (cut.IsCut(br.cell, g.size)) continue;
		float sc = br.stage == AntSim::Brood::Egg ? 0.35f : br.stage == AntSim::Brood::Larva ? 0.7f : 1.f;
		float3 scale = g.cell * float3(sc, sc * 0.8f, sc * (br.stage == AntSim::Brood::Pupa ? 2.2f : 1.3f));
		float3 pos = g.Center(br.cell) - float3(0.f, g.cell * 0.5f - scale.y * 0.5f, 0.f);
		float ang = bi * 2.39996f;
		BroodT.Add(Blob(pos, float3(FMath::Sin(ang), 0, FMath::Cos(ang)), float3(0, 1, 0), scale));
	}

	// Futterstelle: flacher Honigtropfen, schrumpft beim Austrinken (Volumen µl = mm³, Halbkugel)
	const auto& src = Motion.Food.Sources;
	for (int k = 0; k < src.Length(); k++)
	{
		float vol = src[k].w;
		if (vol <= 0.05f) continue;
		float r = FMath::Pow(3.f * vol / (2.f * PI), 1.f / 3.f) * 0.1f; // mm -> cm
		float3 c = g.Center(int3(src[k].xyz())) - float3(0.f, 0.5f * g.cell, 0.f);
		HoneyT.Add(Blob(c, float3(0, 0, 1), float3(0, 1, 0), float3(2.f * r, 0.9f * r, 2.f * r)));
	}

	SetInstances(AntParts, Parts);
	SetInstances(AntRods, Rods);
	SetInstances(CallowParts, PartsC);
	SetInstances(CallowRods, RodsC);
	SetInstances(Grains, GrainT);
	SetInstances(Brood, BroodT);
	SetInstances(Honey, HoneyT);
}

void AAntTerrarium::DrawPheromones()
{
	// Der Duft-Scan über alle Zellen ist teuer, darum nur alle 10 Bilder neu.
	if (PheromoneFrame-- > 0) return;
	PheromoneFrame = 10;
	FAntSimState& S = *Sim;
	AntSim::AntSystem& Colony = S.World.Ants;
	const AntSim::GridInfo g = S.World.Soil.Grid;
	AntSim::CutInfo cut;
	cut.side = CutSide; cut.depth = CutDepth; cut.topY = S.World.Soil.SoilTop;

	static TArray<FTransform> Tr, Dg, Fd;
	Tr.Reset(); Dg.Reset(); Fd.Reset();
	const int MaxMarks = 60000;
	for (int i = 0; i < Colony.DigPher.Length(); i++)
	{
		float t = Colony.TrailPher[i], d = Colony.DigPher[i];
		if (t < 0.05f && d < 0.05f) continue;
		int3 p = g.Coord(i);
		if (cut.IsCut(p, g.size)) continue;
		float3 c = g.Center(p);
		if (t >= 0.05f && Tr.Num() < MaxMarks)
		{
			float s = g.cell * amath::clamp(0.2f + 0.25f * t, 0.2f, 0.8f);
			Tr.Add(FTransform(FQuat::Identity, SimSpace::ToUE(c), FVector(s / BasicSize)));
		}
		if (d >= 0.05f && Dg.Num() < MaxMarks)
		{
			float s = g.cell * amath::clamp(0.25f + 0.3f * d, 0.25f, 0.9f);
			Dg.Add(FTransform(FQuat::Identity, SimSpace::ToUE(c), FVector(s / BasicSize)));
		}
	}
	for (int col = 0; col < Colony.FoodTrail.Length() && Fd.Num() < MaxMarks; col++)
	{
		float f = Colony.FoodTrail[col];
		if (f < 0.05f) continue;
		int3 p(col % g.size.x, amath::clamp(S.World.Soil.HeightMap[col], 0, g.size.y - 1), col / g.size.x);
		float s = g.cell * amath::clamp(0.25f + 0.2f * f, 0.25f, 0.8f);
		Fd.Add(FTransform(FQuat::Identity, SimSpace::ToUE(g.Center(p)), FVector(s / BasicSize)));
	}
	SetInstances(TrailMarks, Tr);
	SetInstances(DigMarks, Dg);
	SetInstances(FoodMarks, Fd);
}

// ---------------------------------------------------------------- Aktionen

void AAntTerrarium::Restart() { InitSimulation(); }

void AAntTerrarium::WaterCenter()
{
	if (!Sim) return;
	const AntSim::GridInfo g = Sim->World.Soil.Grid;
	Sim->World.Soil.WaterAt(g.size.x / 2, g.size.z / 2, 40, 0.7f);
}

void AAntTerrarium::DryOut()
{
	if (Sim) Sim->World.Soil.DryOut();
}

bool AAntTerrarium::RaycastSoil(const FVector& Origin, const FVector& Dir, FVector& OutHit) const
{
	if (!Sim) return false;
	const AntSim::SoilSystem& Soil = Sim->World.Soil;
	const AntSim::GridInfo g = Soil.Grid;
	AntSim::CutInfo cut;
	cut.side = CutSide; cut.depth = CutDepth; cut.topY = Soil.SoilTop;
	const FTransform& T = GetActorTransform();
	float3 o = SimSpace::ToSim(T.InverseTransformPosition(Origin));
	float3 d = SimSpace::ToSim(T.InverseTransformVectorNoScale(Dir).GetSafeNormal());
	const float step = g.cell * 0.25f;
	for (float t = 0.f; t < 500.f; t += step)
	{
		float3 p = o + d * t;
		int3 c = g.WorldToCell(p);
		if (!g.InBounds(c) || cut.IsCut(c, g.size)) continue;
		bool visible = bXRay
			? Soil.Cells[g.Index(c)] == AntSim::CellType::Air && c.y < Soil.InitialHeight[c.x + g.size.x * c.z]
			: Soil.Cells[g.Index(c)] != AntSim::CellType::Air;
		if (visible)
		{
			OutHit = T.TransformPosition(SimSpace::ToUE(g.Center(c)));
			return true;
		}
	}
	return false;
}

bool AAntTerrarium::WaterAtRay(const FVector& Origin, const FVector& Dir)
{
	FVector Hit;
	if (!Sim || !RaycastSoil(Origin, Dir, Hit)) return false;
	const AntSim::GridInfo g = Sim->World.Soil.Grid;
	int3 c = g.WorldToCell(SimSpace::ToSim(GetActorTransform().InverseTransformPosition(Hit)));
	Sim->World.Soil.WaterAt(c.x, c.z, 14, 0.6f);
	return true;
}

// ---------------------------------------------------------------- Anzeige

double AAntTerrarium::SimulatedSeconds() const { return Sim ? Sim->World.SimulatedSeconds() : 0.0; }
uint32 AAntTerrarium::SeedUsed() const { return Sim ? Sim->World.Seed : 0; }

FVector AAntTerrarium::BlockSize() const
{
	if (!Sim) return FVector(12, 20, 18);
	const AntSim::SoilSettings& s = Sim->Soil;
	return SimSpace::ToUE(float3(s.sizeX * s.cellSize, s.sizeY * s.cellSize, s.sizeZ * s.cellSize));
}

FVector AAntTerrarium::BlockCenter() const
{
	const FVector Size = BlockSize();
	return GetActorTransform().TransformPosition(FVector(0, 0, Size.Z * 0.5f));
}

float AAntTerrarium::SoilTopWorldZ() const
{
	if (!Sim) return GetActorLocation().Z;
	return GetActorLocation().Z + Sim->World.Soil.SoilTop * Sim->Soil.cellSize;
}

FString AAntTerrarium::StatusText() const
{
	if (!Sim) return FString();
	// Sim zeigt auf nicht-konstante Daten; die Kern-Methoden (AverageMoisture, ActiveAnts …) sind nicht const
	AntSim::AntSystem& C = Sim->World.Ants;
	AntSim::SoilSystem& Soil = Sim->World.Soil;
	const int32 Total = C.Ants.Length() - 1;
	const int32 Active = C.ActiveAnts();
	FString Line1 = Active < Total ? FString::Printf(TEXT("Ameisen: %d von %d geschlüpft"), Active, Total)
	                               : FString::Printf(TEXT("Ameisen: %d"), Total);
	return Line1 + FString::Printf(TEXT("\nKörner gegraben: %d   abgelegt: %d\nEinstürze: %d   Boden-Feuchte Ø: %.0f%%\nNest fertig: %.0f%%   Kammern: %d\nSimulierte Zeit: %s   Nest-Nummer: %u\nRechenzeit: %.1f ms   Tempo: %.0f×"),
		C.Stats[AntSim::AntStat::Dug], C.Stats[AntSim::AntStat::Dropped],
		Soil.Stats[AntSim::SoilStat::Collapses], Soil.AverageMoisture() * 100.f,
		C.NestProgress() * 100.f, C.Stats[AntSim::AntStat::Chambers],
		*FTimespan::FromSeconds(SimulatedSeconds()).ToString(TEXT("%d T %h:%m:%s")), SeedUsed(),
		SimMilliseconds, EffectiveSpeed);
}

FString AAntTerrarium::ColonyText() const
{
	if (!Sim) return FString();
	const auto& St = Sim->World.Ants.Stats;
	using AntSim::AntStat;
	return FString::Printf(TEXT("Königin 1   Brut: %d Eier, %d Larven, %d Puppen\nArbeiterinnen: %d Jungtiere, %d Ammen, %d Innendienst, %d Außendienst\ngerade: ruhen %d   graben %d   tragen %d   draußen %d   eingeschlossen %d\nFutter: satt %d %%   hungrig %d   kennen Futterstelle %d"),
		St[AntStat::Eggs], St[AntStat::Larvae], St[AntStat::Pupae],
		St[AntStat::Callows], St[AntStat::Nurses], St[AntStat::NestWorkers], St[AntStat::Foragers],
		St[AntStat::Resting], St[AntStat::Digging], St[AntStat::Carrying], St[AntStat::Outside], St[AntStat::Trapped],
		St[AntStat::Satiety], St[AntStat::Hungry], St[AntStat::KnowFood]);
}
