#include "AntTerrarium.h"
#include "SimSpace.h"
#include "AntRoundGlass.h"
#include "AntMacroLens.h"
#include "AntRideCam.h"
#include "AntCameraPawn.h"
#include "Ants/AntCreaturesComponent.h"
#include "AntHabitatComponent.h"
#include "AntSound.h"
#include "AntLang.h"
#include "AntSave.h"
#include "Deko/DekoLayout.h"
#include "Deko/BachForm.h"
#include "Deko/Bruch.h"
#include "Deko/Erdwand.h"

#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "HAL/PlatformTime.h"
#include "HAL/IConsoleManager.h"
#include "Async/ParallelFor.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "EngineUtils.h"
#include "Engine/Light.h"
#include "Engine/SkyLight.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"

#include "antsim/SimWorld.h"
#include "antsim/ColonyMetrics.h"
#include "antsim/SettingsTable.h"
#include "antsim/SurfaceNetsJob.h"
#include "antsim/CavityMeshJob.h"
#include "antsim/AntRig.h"
#include "antsim/NestWindow.h"

#include <atomic>

using AntSim::float3;
using AntSim::int3;
using AntSim::int2;
namespace amath = AntSim::math;

/// Ansicht, für die ein Chunk-Mesh gebaut wurde (ändert sie sich unterwegs, wird der Chunk neu gebaut).
struct FMeshMode
{
	bool bXRay = false;
	int32 CutSide = 0, CutDepth = 0;
	/// Öffnung des Nestlichts. Zählt nicht zum Vergleich: ändert sie sich, sind genau die betroffenen Chunks schon vorgemerkt.
	TSharedPtr<const AntSim::NestWindow> Window;
	bool operator==(const FMeshMode& O) const { return bXRay == O.bXRay && CutSide == O.CutSide && CutDepth == O.CutDepth; }
};

/// Fertige Mesh-Daten eines Chunks (im Hintergrund gebaut, im Spiel-Thread hochgeladen).
struct FChunkMesh
{
	int32 Chunk = 0;
	TArray<FVector> V, N;
	TArray<FVector2D> UV;
	TArray<int32> Tri;
};

/// Hilfsspeicher für den Bau eines Chunks; je parallelem Bauer einer.
struct FMeshScratch
{
	AntSim::NativeArray<AntSim::float3> Vertices, Normals;
	AntSim::NativeArray<AntSim::float2> Uvs, Wetness;
	AntSim::NativeArray<int> Indices, Counts, VertexMap;
	AntSim::NativeArray<float> Density;
	FMeshScratch()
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
	~FMeshScratch()
	{
		Vertices.Dispose(); Normals.Dispose(); Uvs.Dispose(); Wetness.Dispose();
		Indices.Dispose(); Counts.Dispose(); VertexMap.Dispose(); Density.Dispose();
	}
};

/// Auftrag "Öffnung des Nestlichts": eigene Kopie des Bodens und das Ergebnis. Rechnet 20 bis 30 ms neben der Simulation her;
/// am Ende des Sim-Durchlaufs hätte jedes Mal das Bild darauf gewartet.
struct FNestJob
{
	Deko::BruchBoden Soil;
	decltype(AntSim::AntSystem::DistOut) DistOut;
	int32 For = 0;                   // Seite, von der der Spieler schaut
	TSharedPtr<const AntSim::NestWindow> Last; // schon offen: Seite und Kamera bleiben, solange er dort steht
	float Amount = 0.f;
	TSharedPtr<AntSim::NestWindow> Window;
	TSharedPtr<Deko::Bruch> Bruch;
	std::atomic<bool> bDone{ false };

	std::vector<char> Keep;          // Bodenspalten, die stehen bleiben (Bach, Pflanze, Schalen)
	std::vector<int3> Brood;
	int3 Heart = int3(-999, -999, -999); // Zelle der Königin

	explicit FNestJob(const AntSim::SimWorld& W)
	{
		for (int i = 0; i < W.Ants.BroodItems.Length(); i++)
			if (W.Ants.BroodItems[i].stage != AntSim::Brood::None) Brood.push_back(W.Ants.BroodItems[i].cell);
		Keep = AntSim::NestKeep(W.Habitat, W.Soil.Grid);
		for (int i = 0; i < W.Ants.Ants.Length() && i < W.Motion.Bodies.Length(); i++)
			if (W.Ants.Ants[i].state == AntSim::AntState::Queen && W.Motion.Bodies[i].init) { Heart = W.Soil.Grid.WorldToCell(W.Motion.Bodies[i].thorax); break; }
		const AntSim::SoilSystem& S = W.Soil;
		Soil.Grid = S.Grid;
		Soil.Cells = AntSim::NativeArray<AntSim::byte>::CopyOf(S.Cells.data, S.Cells.Length());
		Soil.InitialHeight = AntSim::NativeArray<int>::CopyOf(S.InitialHeight.data, S.InitialHeight.Length());
		Soil.HeightMap = AntSim::NativeArray<int>::CopyOf(S.HeightMap.data, S.HeightMap.Length());
		DistOut = decltype(DistOut)::CopyOf(W.Ants.DistOut.data, W.Ants.DistOut.Length());
	}
	FNestJob(const FNestJob&) = delete;
	FNestJob& operator=(const FNestJob&) = delete;
	~FNestJob() { Soil.Cells.Dispose(); Soil.InitialHeight.Dispose(); Soil.HeightMap.Dispose(); DistOut.Dispose(); }

	void Run()
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AntSim_Nestlicht);
		Window = MakeShared<AntSim::NestWindow>();
		AntSim::NestView View;
		int32 Side = For;
		if (Last && Last->For == For) { Side = Last->Side; View = Last->View; }
		else Side = AntSim::NestWindow::BestSide(Soil.Grid, Soil.Cells, Soil.InitialHeight, DistOut, For, &Heart, &Keep, &Brood, View);
		std::vector<float> Relief;
		Deko::WandRelief(Soil.Grid, Soil.InitialHeight, Side, Relief);
		Window->Build(Soil.Grid, Soil.Cells, Soil.InitialHeight, DistOut, Side, 1.3f, Amount, &Relief, &Heart, &Keep, &Brood);
		Window->For = For;
		Window->View = View;
		// Krümel erst, wenn die Öffnung steht: beim Aufblenden wären sie nach 0,1 s schon wieder falsch
		if (Amount >= 1.f) { Bruch = MakeShared<Deko::Bruch>(); Deko::BuildBruch(Soil, *Window, *Bruch); }
		bDone = true;
	}
};

/// Alles, was die Simulation braucht (reines C++, kein UObject).
struct FAntSimState
{
	AntSim::SoilSettings Soil;
	AntSim::AntSettings Ants;
	AntSim::MotionSettings Motion;
	AntSim::SimWorld World;
	AntSim::AntRigSystem Rig;
	bool bInitialized = false;

	// Mesh-Bau: Hilfsspeicher je parallelem Bauer, Ergebnisse des letzten Hintergrund-Durchlaufs
	TArray<TUniquePtr<FMeshScratch>> Scratch;
	TArray<FChunkMesh> MeshResults;
	FMeshMode ResultsMode;
	/// Stufe der Öffnung: alle betroffenen Chunks gehören zusammen. Einzeln gezeigt klaffen zwischen alten und neuen Löcher.
	bool bStep = false;
	int32 StepPhase = 0;       // 0 = Ergebnisse liegen bereit, 1 = hochladen, 2 = zeigen, 3 = alte leeren
	TArray<int32> StepBlocks;  // betroffene Blöcke
	int32 StepNext = 0;        // nächster Block zum Hochladen
	TSharedPtr<const AntSim::NestWindow> MeshWindow; // Öffnung, mit der die gezeigten Chunks gebaut sind
	AntCam::RideCam Ride; // Mitlauf-Kamera
	AntCam::WatchCam Watch; // Zuschau-Kamera
	/// Öffnung des Nestlichts (leer = aus). Wird nie verändert, nur ersetzt: der Bau im Hintergrund hält seine eigene fest.
	TSharedPtr<const AntSim::NestWindow> Window;
	/// Auftrag an den nächsten Hintergrund-Durchlauf: Er kopiert den Boden und startet NestJob. Auf NestJob wartet niemand; die
	/// Aufgabe hält ihn selbst fest, darum darf man ihn jederzeit loslassen. Nur zwischen WaitForSim und LaunchSim anfassen.
	bool bWantWindow = false;
	int32 WantSide = 0;
	float WantAmount = 0.f;
	TSharedPtr<FNestJob> NestJob;
	TSharedPtr<const Deko::Bruch> Bruch; // Krümel und Wurzeln dazu
	double MeshMs = 0.0;
	// Kopie des Bodens für den Mesh-Bau: Nur die Bereiche der gerade gebauten Chunks werden hineinkopiert, damit
	// der Bau neben der weiterlaufenden Simulation über mehrere Bilder laufen kann.
	AntSim::NativeArray<AntSim::byte> SnapCells;
	AntSim::NativeArray<float> SnapMoisture; // Feuchte, wie sie gerade gezeichnet ist
	TArray<uint8> Later; // während einer Stufe der Öffnung zurückgestellt: danach mit frischer Feuchte bauen
	AntSim::NativeArray<AntSim::byte> SnapFill; // Füllstand je Zelle (Viertel), gleiche Momentaufnahme wie SnapCells

	FAntSimState()
	{
		const int32 Builders = FMath::Clamp(FPlatformMisc::NumberOfCoresIncludingHyperthreads() - 2, 2, 8);
		for (int32 i = 0; i < Builders; i++) Scratch.Add(MakeUnique<FMeshScratch>());
	}
	~FAntSimState()
	{
		World.Dispose();
		Rig.Dispose();
		if (SnapCells.IsCreated()) SnapCells.Dispose();
		if (SnapMoisture.IsCreated()) SnapMoisture.Dispose();
		if (SnapFill.IsCreated()) SnapFill.Dispose();
	}

	/// Kopiert Zellen und Feuchte um die Chunks (mit Rand für Glättung und Feuchte-Mittel) in die Boden-Kopie.
	/// bKeepMoisture: Stufen der Öffnung bauen nur einen Teil der Chunks neu. Mit frischer Feuchte hoben die sich als dunkles
	/// Rechteck von den Nachbarn ab, die noch die alte zeigen (PC-Runde 23). Darum bleibt dort die gezeichnete Feuchte.
	void SnapshotChunks(const TArray<int32>& List, bool bKeepMoisture)
	{
		AntSim::SoilSystem& SoilSys = World.Soil;
		const AntSim::GridInfo g = SoilSys.Grid;
		const int32 N = SoilSys.Cells.Length();
		if (!SnapCells.IsCreated() || SnapCells.Length() != N) { if (SnapCells.IsCreated()) SnapCells.Dispose(); SnapCells.Allocate(N); }
		if (!SnapMoisture.IsCreated() || SnapMoisture.Length() != N) { if (SnapMoisture.IsCreated()) SnapMoisture.Dispose(); SnapMoisture.Allocate(N); bKeepMoisture = false; }
		const bool bFill = SoilSys.Fill.IsCreated() && SoilSys.Fill.Length() == N;
		if (bFill && (!SnapFill.IsCreated() || SnapFill.Length() != N)) { if (SnapFill.IsCreated()) SnapFill.Dispose(); SnapFill.Allocate(N); }
		constexpr int Margin = 4;
		constexpr int CS = AntSim::GridInfo::ChunkSize;
		for (int32 ci : List)
		{
			const AntSim::int3 c(ci % g.chunks.x, (ci / g.chunks.x) % g.chunks.y, ci / (g.chunks.x * g.chunks.y));
			const int x0 = FMath::Max(0, c.x * CS - Margin), x1 = FMath::Min(g.size.x, (c.x + 1) * CS + Margin);
			const int y0 = FMath::Max(0, c.y * CS - Margin), y1 = FMath::Min(g.size.y, (c.y + 1) * CS + Margin);
			const int z0 = FMath::Max(0, c.z * CS - Margin), z1 = FMath::Min(g.size.z, (c.z + 1) * CS + Margin);
			const int Row = x1 - x0;
			if (Row <= 0) continue;
			for (int z = z0; z < z1; z++)
				for (int y = y0; y < y1; y++)
				{
					const int i = g.Index(x0, y, z);
					FMemory::Memcpy(&SnapCells[i], &SoilSys.Cells[i], Row * sizeof(AntSim::byte));
					if (!bKeepMoisture) FMemory::Memcpy(&SnapMoisture[i], &SoilSys.Moisture[i], Row * sizeof(float));
					if (bFill) { FMemory::Memcpy(&SnapFill[i], &SoilSys.Fill[i], Row * sizeof(AntSim::byte)); }
				}
		}
	}

	/// Geänderte Chunks einsammeln (höchstens Max) und als erledigt markieren.
	void CollectDirty(int32 Max, TArray<int32>& Out)
	{
		AntSim::SoilSystem& SoilSys = World.Soil;
		Out.Reset();
		for (int32 ci = 0; ci < SoilSys.ChunkDirty.Length() && Out.Num() < Max; ci++)
		{
			if (SoilSys.ChunkDirty[ci] == 0) continue;
			SoilSys.ChunkDirty[ci] = 0;
			Out.Add(ci);
		}
	}

	int32 DirtyCount()
	{
		int32 n = 0;
		for (int32 ci = 0; ci < World.Soil.ChunkDirty.Length(); ci++) n += World.Soil.ChunkDirty[ci] != 0;
		return n;
	}

	/// Baut die Meshes der Chunks parallel (je Bauer ein eigener Hilfsspeicher). Liest nur den Boden.
	void BuildChunks(const FMeshMode& Mode, const TArray<int32>& List, TArray<FChunkMesh>& Out, bool bFromSnapshot)
	{
		Out.SetNum(List.Num());
		if (List.Num() == 0) return;
		const int32 K = FMath::Min(List.Num(), Scratch.Num());
		ParallelFor(K, [this, &Mode, &List, &Out, K, bFromSnapshot](int32 k)
		{
			for (int32 i = k; i < List.Num(); i += K) BuildChunk(*Scratch[k], Mode, List[i], Out[i], bFromSnapshot);
		});
	}

	void BuildChunk(FMeshScratch& B, const FMeshMode& Mode, int32 ci, FChunkMesh& R, bool bFromSnapshot)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AntSim_ChunkMesh);
		AntSim::SoilSystem& SoilSys = World.Soil;
		const AntSim::GridInfo g = SoilSys.Grid;
		const AntSim::NativeArray<AntSim::byte> Cells = bFromSnapshot ? SnapCells : SoilSys.Cells;
		const AntSim::NativeArray<float> Moist = bFromSnapshot ? SnapMoisture : SoilSys.Moisture;
		// Füllstand (Viertel-Ladungen): teilgefüllte Zellen kleiner zeichnen; leer = alle Zellen voll
		AntSim::NativeArray<AntSim::byte> FillArr;
		if (bFromSnapshot ? SnapFill.IsCreated() : SoilSys.Fill.IsCreated()) FillArr = bFromSnapshot ? SnapFill : SoilSys.Fill;
		AntSim::CutInfo cut;
		cut.side = Mode.CutSide;
		cut.depth = Mode.CutDepth;
		cut.topY = SoilSys.SoilTop;
		if (Mode.Window && !Mode.bXRay) { cut.depth = 0; Mode.Window->Apply(cut); }
		const AntSim::int3 c(ci % g.chunks.x, (ci / g.chunks.x) % g.chunks.y, ci / (g.chunks.x * g.chunks.y));
		R.Chunk = ci;
		int vc = 0, ic = 0;
		if (Mode.bXRay)
		{
			AntSim::CavityMeshJob job;
			job.grid = g; job.cut = cut; job.chunk = c; job.cells = Cells; job.initialHeight = SoilSys.InitialHeight;
			job.vertices = B.Vertices; job.normals = B.Normals; job.uvs = B.Uvs; job.indices = B.Indices;
			job.vertexMap = B.VertexMap; job.density = B.Density; job.counts = B.Counts;
			job.Execute();
			vc = B.Counts[0];
			ic = B.Counts[1];
		}
		else
		{
			AntSim::SurfaceNetsJob job;
			job.grid = g; job.cut = cut; job.chunk = c; job.textureTile = 1.5f;
			job.cells = Cells; job.moisture = Moist; job.fill = FillArr;
			job.startSurface = SoilSys.StartSurface; // genaue Starthöhe je Säule: unberührter Sand ohne 1-mm-Stufen
			job.vertices = B.Vertices; job.normals = B.Normals; job.uvs = B.Uvs; job.wetness = B.Wetness; job.indices = B.Indices;
			job.vertexMap = B.VertexMap; job.density = B.Density; job.counts = B.Counts;
			job.Execute();
			vc = B.Counts[0];
			// Teil-Meshes liegen hintereinander im Index-Puffer: alle zusammen als ein Abschnitt
			for (int sm = 0; sm < AntSim::SurfaceNetsJob::Submeshes; sm++) ic = FMath::Max(ic, B.Counts[1 + sm] + B.Counts[7 + sm]);
		}
		if (vc == 0 || ic == 0)
		{
			R.V.Reset(); R.N.Reset(); R.UV.Reset(); R.Tri.Reset();
			return;
		}
		const bool bStream = World.Habitat.HasStream();
		R.V.SetNumUninitialized(vc); R.N.SetNumUninitialized(vc); R.UV.SetNumUninitialized(vc);
		for (int i = 0; i < vc; i++)
		{
			if (!Mode.bXRay) Deko::RoughGlassEdge(g, B.Vertices[i]);
			R.V[i] = SimSpace::ToUE(B.Vertices[i]);
			R.N[i] = SimSpace::ToUE(B.Normals[i]);
			// Sand: UV0 = (Feuchte, lose Krümel) wie im Bildtest; Röntgen: UV wie geliefert
			R.UV[i] = Mode.bXRay ? FVector2D(B.Uvs[i].x, B.Uvs[i].y) : FVector2D(B.Wetness[i].x, B.Wetness[i].y);
			// Räume heben sich so auch von fern vom hellen Bruch ab (PC-Runde 21: alles gleich hell, keine Kammer zu erkennen)
			if (Mode.Window && !Mode.bXRay) R.UV[i].X = FMath::Max(R.UV[i].X, 0.72 * (double)AntSim::RoomWall(g, Cells, SoilSys.InitialHeight, B.Vertices[i], B.Normals[i]));
			if (bStream && !Mode.bXRay) R.UV[i].X = FMath::Max(R.UV[i].X, (double)Deko::BankWet(World.Habitat, B.Vertices[i])); // nasses Ufer
		}
		R.Tri.SetNumUninitialized(ic);
		FMemory::Memcpy(R.Tri.GetData(), &B.Indices[0], sizeof(int32) * ic);
	}

	const AntSim::GridInfo& Grid() const { return World.Soil.Grid; }
};

namespace
{
	// Engine-Grundformen: Kugel und Würfel 100 cm, Zylinder 100 cm hoch (Mitte im Ursprung), Radius 50 cm.
	constexpr float BasicSize = 100.f;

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

	// Ameisen, Königin, Brut, Honig, getragene Krümel (eigene Formen und Materialien, siehe Ants/)
	Creatures = CreateDefaultSubobject<UAntCreaturesComponent>(TEXT("Lebewesen"));
	Creatures->SetupAttachment(Root);
	Habitat = CreateDefaultSubobject<UAntHabitatComponent>(TEXT("Umgebung"));
	Habitat->SetupAttachment(Root);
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

void AAntTerrarium::WaitForSim() const
{
	if (SimTask.IsValid() && !SimTask.IsCompleted())
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AntSim_Warten);
		SimTask.Wait();
	}
}

void AAntTerrarium::FreeSim()
{
	WaitForSim();
	if (MeshTask.IsValid()) MeshTask.Wait();
	MeshTask = UE::Tasks::FTask();
	SimTask = UE::Tasks::FTask();
	PendingTicks = 0;
	CaptureJob.Reset();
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
	KeepBeforeLeaving(30.0, true);
	if (SaveTask.IsValid()) SaveTask.Wait();
	FreeSim();
	Super::EndPlay(Reason);
}

void AAntTerrarium::FillSettings(AntSim::SoilSettings& Soil, AntSim::AntSettings& Ants, AntSim::MotionSettings& Motion) const
{
	if (AntCount > 0) Ants.antCount = AntCount;
	Ants.colonyGrows = bColonyGrows;
	Ants.nestStart = NestStart == EAntNestStart::Zufaellig ? AntSim::NestStart::Zufaellig : AntSim::NestStart::Vorne;
	Ants.year.colonyCanDie = bColonyCanDie;
	Soil.roundGlass = bRoundGlass;
	for (const TPair<FString, FString>& KV : SettingOverrides)
	{
		std::string Err;
		if (!::ApplySetting(Soil, Ants, Motion, TCHAR_TO_UTF8(*KV.Key), TCHAR_TO_UTF8(*KV.Value), Err))
		{
			UE_LOG(LogTemp, Warning, TEXT("[AntsEverywhere] Wert %s: %s"), *KV.Key, UTF8_TO_TCHAR(Err.c_str()));
		}
	}
	if (bFoundingStart)
	{
		// wie AntSim::FoundingTube::Apply: genau die Tiere aus dem Glas
		Ants.year.startStage = 1;
		Ants.year.tubeDays = FoundingDays;
		Ants.year.startSkipDays = 0.f;
	}
}

void AAntTerrarium::InitSimulation()
{
	FreeSim();
	if (Habitat) Habitat->ResetLayout();
	Sim = new FAntSimState();
	FAntSimState& S = *Sim;
	if (AntCount <= 0) AntCount = S.Ants.antCount;
	FillSettings(S.Soil, S.Ants, S.Motion);
	if (DetailDistance <= 0.f) DetailDistance = S.Motion.detailDistance;

	uint32 Seed = NestNumber != 0 ? (uint32)NestNumber : (uint32)FMath::RandRange(1, 999999);
	S.World.Init(&S.Soil, &S.Ants, Seed, &S.Motion);
	ColonyId.Empty();
	SavedSimSeconds = -1.0;
	SavedAt = 0.0;
	ShowSimulation();
}

void AAntTerrarium::ShowSimulation()
{
	FAntSimState& S = *Sim;
	S.bInitialized = true;
	StopRide(); // andere Kolonie, andere Ameisen
	AutoSaveClock = 0.0;
	bSaveFailed = bSaveNow = false;
	TickAccumulator = 0.0;
	LastCutSide = LastCutDepth = -1;
	NestTimer = 0.f;
	if (Sim) { Sim->Window.Reset(); Sim->NestJob.Reset(); Sim->Bruch.Reset(); Sim->bWantWindow = false; } // gehört zum alten Nest

	LoadDefaultMaterials();
	BuildStaticParts();
	ApplyMaterials();
	// Körper einmal anlegen (sonst hätte das erste Bild noch keine; danach bewegt LaunchSim sie im Hintergrund)
	S.World.Motion.ScheduleBodies(0.f, &S.World.Ants, &S.World.Soil);
	LastBodyMs = 0.0;
	RebuildAllChunks(); // erstes Bild: alle Chunks sofort bauen (parallel)
	CacheTexts();
	if (Habitat) Habitat->BuildText(S.World); // sonst stünden bis zum nächsten Bild die Werte der vorigen Kolonie da
	TextTimer = 0.f;
}

void AAntTerrarium::RebuildAllChunks()
{
	FAntSimState& S = *Sim;
	DropStep();
	S.MeshWindow = S.Window;
	SandMesh->ClearAllMeshSections();
	XRayMesh->ClearAllMeshSections();
	for (UProceduralMeshComponent* C : SandChunks) if (C) C->ClearAllMeshSections();
	for (UProceduralMeshComponent* C : XRayChunks) if (C) C->ClearAllMeshSections();
	S.World.Soil.MarkAllDirty();
	TArray<int32> All;
	S.CollectDirty(INT32_MAX, All);
	S.ResultsMode = CurrentMeshMode();
	S.Later.Reset();
	S.BuildChunks(S.ResultsMode, All, S.MeshResults, false);
	const AntSim::NativeArray<float>& Moist = S.World.Soil.Moisture;
	if (!S.SnapMoisture.IsCreated() || S.SnapMoisture.Length() != Moist.Length()) { if (S.SnapMoisture.IsCreated()) S.SnapMoisture.Dispose(); S.SnapMoisture.Allocate(Moist.Length()); }
	FMemory::Memcpy(S.SnapMoisture.data, Moist.data, Moist.Length() * sizeof(float));
	UploadChunkMeshes();
}

bool AAntTerrarium::IsConnected() const { return Sim && Sim->bInitialized && Sim->World.Soil.Grid.Connected(); }

bool AAntTerrarium::AttachTerrarium(FString& OutMessage)
{
	if (!Sim || !Sim->bInitialized) { OutMessage = AE_STR("Kein Terrarium aktiv.", "No active terrarium."); return false; }
	if (IsConnected()) { OutMessage = AE_STR("Das zweite Terrarium ist schon angesteckt.", "The second terrarium is already connected."); return false; }
	// Das Raster der Simulation wird breiter: weder die Simulation noch der Sand-Bau dürfen dabei lesen
	WaitForSim();
	if (MeshTask.IsValid()) MeshTask.Wait();
	MeshTask = UE::Tasks::FTask();
	FAntSimState& S = *Sim;
	for (const FChunkMesh& R : S.MeshResults) S.World.Soil.ChunkDirty[R.Chunk] = 1; // klappt es nicht, fehlte dieser Sand sonst im Bild
	S.MeshResults.Reset();
	if (!S.World.AttachTerrarium())
	{
		OutMessage = AE_STR("Anstecken geht gerade nicht: An der rechten Scheibe liegt der Sand zu hoch.", "Cannot connect right now: the sand is piled too high at the right-hand glass.");
		return false;
	}
	S.NestJob.Reset(); // rechnet noch mit dem alten Grundriss
	if (Habitat) Habitat->ResetLayout();
	BuildStaticParts();
	S.World.Motion.ScheduleBodies(0.f, &S.World.Ants, &S.World.Soil);
	RebuildAllChunks();
	PheromoneFrame = 0;
	UAntSound::Action(TEXT("anstecken"));
	CacheTexts();
	OutMessage = AE_STR("Zweites Terrarium angesteckt. Die Ameisen entdecken den Schlauch nach und nach.", "Second terrarium connected. The ants will gradually discover the tube.");
	return true;
}

bool AAntTerrarium::ApplySimSetting(const FString& Key, const FString& Value, FString& OutError)
{
	AntSim::SoilSettings Soil;
	AntSim::AntSettings Ants;
	AntSim::MotionSettings Motion;
	std::string Err;
	const std::string K = TCHAR_TO_UTF8(*Key), V = TCHAR_TO_UTF8(*Value);
	// erst an Kopien prüfen, damit ein Tippfehler nichts verstellt
	if (!::ApplySetting(Soil, Ants, Motion, K, V, Err))
	{
		OutError = UTF8_TO_TCHAR(Err.c_str());
		return false;
	}
	SettingOverrides.Add(Key, Value);
	WaitForSim();
	if (Sim && Sim->bInitialized)
	{
		::ApplySetting(Sim->Soil, Sim->Ants, Sim->Motion, K, V, Err);
		Sim->World.RefreshParams(); // Kern kopiert die meisten Werte beim Start; so wirken sie sofort
	}
	return true;
}

bool AAntTerrarium::GetSimSetting(const FString& Key, FString& OutValue) const
{
	if (!Sim) { OutValue = TEXT("Simulation läuft nicht"); return false; } // nur Konsole
	WaitForSim();
	std::string V, Err;
	const bool bOk = ::GetSetting(Sim->Soil, Sim->Ants, Sim->Motion, TCHAR_TO_UTF8(*Key), V, Err);
	OutValue = UTF8_TO_TCHAR((bOk ? V : Err).c_str());
	return bOk;
}

FString AAntTerrarium::ListSimSettings() const
{
	if (!Sim) return FString();
	WaitForSim();
	return UTF8_TO_TCHAR(::ListSettingsText(Sim->Soil, Sim->Ants, Sim->Motion).c_str());
}

void AAntTerrarium::LoadDefaultMaterials()
{
	auto Load = [](TObjectPtr<UMaterialInterface>& Slot, const TCHAR* Name) {
		if (Slot) return;
		const FString Path = FString::Printf(TEXT("%s/%s.%s"), MaterialFolder, Name, Name);
		Slot = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Slot) { UE_LOG(LogTemp, Warning, TEXT("[AntsEverywhere] Material %s fehlt (Aufbau-Skript noch nicht gelaufen?), nehme Ersatzfarbe"), *Path); }
	};
	Load(SandMaterial, TEXT("M_Sand"));
	if (SandMaterial) SandShown = UMaterialInstanceDynamic::Create(SandMaterial, this);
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

void AAntTerrarium::ApplyXRayLighting(bool bOn)
{
	UWorld* W = GetWorld();
	if (!W) return;
	// Das Raumlicht dimmt UAntHabitatComponent (Tag/Nacht und Röntgen zusammen), hier nur das Zimmer.
	// Zimmer-Hintergrund (Tag AE_Zimmer, gesetzt von ae_aufbau.py) im Röntgen-Modus ausblenden
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		if (It->ActorHasTag(TEXT("AE_Zimmer"))) { It->SetActorHiddenInGame(bOn); }
	}
}

void AAntTerrarium::ApplyMaterials()
{
	XRayInstance = nullptr;
	if (XRayMaterial)
	{
		XRayInstance = UMaterialInstanceDynamic::Create(XRayMaterial, this);
		XRayInstance->SetScalarParameterValue(TEXT("SoilTop"), Sim ? Sim->World.Soil.SoilTop * Sim->Soil.cellSize : 12.f);
		XRayInstance->SetScalarParameterValue(TEXT("Strength"), XRayStrength);
	}

	// Farben wie im Unity-Prototyp/Bildtest (linear)
	// Ameisen-Materialien setzt UAntCreaturesComponent selbst (M_AmeisePanzer usw., getragene Krümel M_AmeiseKruemel, Rückfall M_Ameise/M_Brut/M_Honig/M_Korn)
	TrailMarks->SetMaterial(0, Colored(nullptr, FLinearColor(0.1f, 0.35f, 1.f), true));
	DigMarks->SetMaterial(0, Colored(nullptr, FLinearColor(1.f, 0.45f, 0.05f), true));
	FoodMarks->SetMaterial(0, Colored(nullptr, FLinearColor(0.15f, 0.9f, 0.2f), true));
}

void AAntTerrarium::ShowGlass(bool bOn)
{
	// Draußen gibt es keine Scheiben: Ihre Tönung und ihre Ränder zeichneten das Becken als Rechteck in die Erde. Der Schlauch bleibt
	for (UPrimitiveComponent* C : GlassPanes) if (C) C->SetVisibility(bOn && (!bNature || C->GetName().StartsWith(TEXT("Schlauch"))));
	for (UProceduralMeshComponent* C : RoundWalls) if (C) C->SetVisibility(bOn && !bNature);
}

void AAntTerrarium::SetRoomLight(float Brightness)
{
	RoomLight = Brightness;
	for (UPrimitiveComponent* C : GlassPanes) if (C) C->SetCustomPrimitiveDataFloat(0, RoomLight * Mirror * (bNature ? 0.05f : 0.6f)); // 0,6: das Zimmer ist seit VERSION 67 heller, die Scheiben sollen nicht mehr blenden
	if (!Table) return;
	// Der Tisch blendet an den hinteren Kanten weich ins Zimmerfoto über (M_Holz): Helligkeit, Mitte und halbe Größe
	const FBox Bounds = Table->CalcBounds(Table->GetComponentTransform()).GetBox();
	const FVector Mid = Bounds.GetCenter(), Half = Bounds.GetExtent();
	Table->SetCustomPrimitiveDataFloat(0, RoomLight);
	Table->SetCustomPrimitiveDataFloat(1, (float)Mid.X);
	Table->SetCustomPrimitiveDataFloat(2, (float)Mid.Y);
	Table->SetCustomPrimitiveDataFloat(3, (float)Half.X);
	Table->SetCustomPrimitiveDataFloat(4, (float)Half.Y);
}

void AAntTerrarium::SetNature(bool bOn)
{
	bNature = bOn;
	if (Table)
	{
		UMaterialInterface* Ground = bOn ? LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/M_Waldboden.M_Waldboden"), MaterialFolder), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		Table->SetMaterial(0, Ground ? Ground : Colored(TableMaterial, FLinearColor(0.25f, 0.13f, 0.06f)));
	}
	ApplySurroundings();
	SetRoomLight(RoomLight);
}

void AAntTerrarium::KeepTableUp(bool bUp)
{
	bTableUp = bUp;
	ApplySurroundings();
}

void AAntTerrarium::ApplySurroundings()
{
	// Draußen gibt es kein Becken: weder Schnittkanten und Fugen noch Glasboden und Matte
	for (UStaticMeshComponent* C : Boxes) if (C) C->SetVisibility(!bNature);
	for (UProceduralMeshComponent* C : RoundBases) if (C && C->GetName().StartsWith(TEXT("Boden_Rund"))) C->SetVisibility(!bNature);
	for (UProceduralMeshComponent* C : Plinths) if (C) C->SetVisibility(bNature && !bXRayShown);
	for (UStaticMeshComponent* C : SoilGhosts) if (C) C->SetVisibility(bXRayShown);
	ShowGlass(!bXRayShown);
	if (SandShown && Sim)
	{
		const AntSim::GridInfo g = Sim->World.Soil.Grid;
		const float x0 = g.origin.x, x1 = g.origin.x + g.WallHi(0) * g.cell, z0 = g.origin.z, z1 = g.origin.z + g.size.z * g.cell;
		SandShown->SetVectorParameterValue(TEXT("Rand"), FLinearColor(z0, z1, x0, x1)); // Unreal (X, Y) = Sim (z, x)
		SandShown->SetScalarParameterValue(TEXT("RandAn"), bNature && !g.Connected() ? 1.f : 0.f);
	}
	// Die Erde reicht in der Natur weiter hinunter, als die Startansicht zeigt. So ist kein Tisch mehr im Bild.
	const float Want = bNature && !bTableUp ? NatureDepth : 0.f;
	if (!Table || Want == GroundDrop) return;
	Table->AddRelativeLocation(FVector(0, 0, GroundDrop - Want));
	GroundDrop = Want;
}

void AAntTerrarium::BuildStaticParts()
{
	for (UProceduralMeshComponent* C : RoundWalls) if (C) C->DestroyComponent();
	for (UProceduralMeshComponent* C : RoundBases) if (C) C->DestroyComponent();
	RoundWalls.Reset();
	RoundBases.Reset();
	for (UStaticMeshComponent* C : Boxes) if (C) C->DestroyComponent();
	for (UPrimitiveComponent* C : GlassPanes) if (C) C->DestroyComponent();
	if (Table) Table->DestroyComponent();
	for (UProceduralMeshComponent* C : Plinths) if (C) C->DestroyComponent();
	for (UStaticMeshComponent* C : SoilGhosts) if (C) C->DestroyComponent();
	Plinths.Reset();
	SoilGhosts.Reset();
	GroundDrop = 0.f;
	Boxes.Reset();
	GlassPanes.Reset();
	Table = nullptr;

	const AntSim::SoilSettings& s = Sim->Soil;
	const float h = s.sizeY * s.cellSize, d = s.sizeZ * s.cellSize;
	constexpr float Pad = 0.15f, glass = 0.3f; // Matte unter dem Becken, Glasdicke (cm)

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
	auto Extra = [](const TCHAR* Name) {
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), MaterialFolder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	UMaterialInterface* Edge = Colored(Extra(TEXT("M_Glaskante")), FLinearColor(0.06f, 0.2f, 0.16f));
	UMaterialInterface* Seam = Colored(Extra(TEXT("M_Silikon")), FLinearColor(0.5f, 0.54f, 0.54f));
	const AntSim::GridInfo g = Sim->World.Soil.Grid;
	const bool bTube = g.Connected();
	// Schlauch: Mitte und Radius in cm (gleiche Zellen wie GridInfo::InTube)
	const float TubeR = (g.tubeR + 0.6f) * g.cell;
	const float TubeY = g.origin.y + (g.tubeY + 0.5f) * g.cell, TubeZ = g.origin.z + (g.tubeZ + 0.5f) * g.cell;
	const float Hole = TubeR * 1.15f; // halbe Kantenlänge der Öffnung in der Scheibe, vom Anstecker verdeckt

	auto NewMesh = [this](const TCHAR* Name, bool bShadow) {
		UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), Name), RF_Transient);
		C->SetupAttachment(Root);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(bShadow);
		C->RegisterComponent();
		return C;
	};
	// Ein Glaskasten mit Mitte cx und Breite w. Open: Seite mit der Öffnung für den Schlauch (-1 links, +1 rechts, 0 keine)
	auto Case = [&](float cx, float w, int32 Open)
	{
		// Rahmenloses, geklebtes Becken: grünliche Schnittkanten, Silikonfugen an den Ecken, Glasboden auf dunkler Matte.
		// Vorder- und Rückscheibe laufen über die Seitenscheiben. Alles liegt außerhalb der Erde (Sim-Zellen bleiben frei).
		const float ox = w * 0.5f + glass, oz = d * 0.5f + glass; // Außenmaß
		// Schnittkanten: deckende Leisten, 0,6 mm tief in der Scheibe, die nur minimal überstehen. Hauchdünne
		// durchsichtige Quader an dieser Stelle funkelten bunt; die Breite bleibt hinter der Scheibenfläche zurück.
		constexpr float Cut = 0.06f, Over = 0.005f, Slim = glass - 0.02f;
		for (int32 sz = -1; sz <= 1; sz += 2)
		{
			const float pz = sz * (d * 0.5f + glass * 0.5f);
			Boxes.Add(Box(TEXT("Kante"), float3(cx, h + Over - Cut * 0.5f, pz), float3(2 * ox, Cut, Slim), Edge, false));
			for (int32 sx = -1; sx <= 1; sx += 2)
			{
				Boxes.Add(Box(TEXT("Kante"), float3(cx + sx * (ox + Over - Cut * 0.5f), h * 0.5f, pz), float3(Cut, h, Slim), Edge, false));
				Boxes.Add(Box(TEXT("Silikon"), float3(cx + sx * (w * 0.5f + glass * 0.5f), h * 0.5f, sz * d * 0.5f), float3(glass * 0.5f, h - 0.02f, 0.05f), Seam, false));
			}
		}
		for (int32 sx = -1; sx <= 1; sx += 2)
		{
			Boxes.Add(Box(TEXT("Kante"), float3(cx + sx * (w * 0.5f + glass * 0.5f), h + Over - Cut * 0.5f, 0), float3(Slim, Cut, d), Edge, false));
		}
		Boxes.Add(Box(TEXT("Bodenplatte"), float3(cx, -glass * 0.5f, 0), float3(2 * ox, glass, 2 * oz), Edge, true));
		Boxes.Add(Box(TEXT("Matte"), float3(cx, -glass - Pad * 0.5f, 0), float3(2 * ox - 0.3f, Pad, 2 * oz - 0.3f), Frame, true));
		if (!GlassMaterial) return;
		GlassPanes.Add(Box(TEXT("Glas_Vorne"), float3(cx, h / 2, -d / 2 - glass / 2), float3(w + 2 * glass, h, glass), GlassMaterial, false));
		GlassPanes.Add(Box(TEXT("Glas_Hinten"), float3(cx, h / 2, d / 2 + glass / 2), float3(w + 2 * glass, h, glass), GlassMaterial, false));
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const float px = cx + Side * (w / 2 + glass / 2);
			const TCHAR* Name = Side < 0 ? TEXT("Glas_Links") : TEXT("Glas_Rechts");
			if (Side != Open)
			{
				GlassPanes.Add(Box(Name, float3(px, h / 2, 0), float3(glass, h, d), GlassMaterial, false));
				continue;
			}
			UProceduralMeshComponent* Pane = NewMesh(Name, false);
			FAntRoundGlass::BuildPane(Pane, SimSpace::ToUE(float3(px - glass * 0.5f, 0, -d * 0.5f)), SimSpace::ToUE(float3(px + glass * 0.5f, h, d * 0.5f)), TubeZ, TubeY, Hole, GlassMaterial);
			GlassPanes.Add(Pane);
		}
	};
	// Runder Glaszylinder mit Achse bei Sim x = cx (eigenes Mesh, siehe AntRoundGlass.cpp)
	auto Cylinder = [&](float cx, int32 Open)
	{
		FAntRoundGlass R;
		R.Center = FVector2D(0.f, cx); // Unreal (X, Y) = Sim (z, x)
		R.Radius = g.roundR * g.cell;
		R.Height = h;
		R.Glass = glass;
		R.OpenSide = Open;
		R.HoleZ = TubeY;
		R.HoleHalf = Hole;
		UMaterialInterface* RoundMat = Extra(TEXT("M_GlasRund")); // mit Glanzstreifen, sonst sieht man die Wölbung nicht
		R.GlassMat = RoundMat ? RoundMat : GlassMaterial.Get();
		R.EdgeMat = Edge;
		R.PadMat = Frame;
		UProceduralMeshComponent* Wall = NewMesh(TEXT("Glas_Rund"), false);
		UProceduralMeshComponent* Base = NewMesh(TEXT("Boden_Rund"), true);
		R.Build(Wall, Base);
		RoundWalls.Add(Wall);
		RoundBases.Add(Base);
	};
	// Natur: Unter dem Becken geht die Erde weiter (senkrechte Wände in der Flucht der Erde, M_Sand rechnet aus dem Ort).
	// Röntgen: durchscheinender Block bis zur Oberfläche, sonst hingen Gänge und Ameisen im Schwarzen.
	UMaterialInterface* Ghost = Extra(TEXT("M_RoentgenErde"));
	auto Earth = [&](float cx, float w)
	{
		const bool bRing = g.Round();
		const float Rad = g.roundR * g.cell;
		TArray<FVector> V, N;
		TArray<FVector2D> Uv;
		TArray<int32> Tri;
		auto Wall = [&](const FVector2D& A, const FVector2D& B, const FVector2D& Na, const FVector2D& Nb)
		{
			const int32 At = V.Num();
			for (const FVector2D& P : { A, B })
			{
				V.Add(FVector(P.X, P.Y, 0.0)); V.Add(FVector(P.X, P.Y, -NatureDepth - 1.0));
				Uv.Add(FVector2D(0.45, 0.0)); Uv.Add(FVector2D(0.45, 0.0)); // feucht wie die Erde darüber am Anfang und wie der Erdabbruch (Umland)
			}
			for (const FVector2D& Q : { Na, Na, Nb, Nb }) N.Add(FVector(Q.X, Q.Y, 0.0));
			// In Unreal zeigt Cross(B - A, C - A) bei sichtbarer Vorderseite gegen die Normale
			const bool bTurn = FVector::DotProduct(FVector::CrossProduct(V[At + 1] - V[At], V[At + 2] - V[At]), N[At]) > 0.0;
			for (const FIntVector& T : { FIntVector(0, 1, 2), FIntVector(2, 1, 3) })
			{
				Tri.Add(At + T.X); Tri.Add(At + (bTurn ? T.Z : T.Y)); Tri.Add(At + (bTurn ? T.Y : T.Z));
			}
		};
		if (bRing)
		{
			constexpr int32 Steps = 96;
			for (int32 i = 0; i < Steps; i++)
			{
				const float W0 = 2.f * PI * i / Steps, W1 = 2.f * PI * (i + 1) / Steps;
				const FVector2D N0(FMath::Cos(W0), FMath::Sin(W0)), N1(FMath::Cos(W1), FMath::Sin(W1)), Mid(0.0, cx);
				Wall(Mid + N0 * Rad, Mid + N1 * Rad, N0, N1);
			}
		}
		else
		{
			const FVector2D C00(-d * 0.5f, cx - w * 0.5f), C01(-d * 0.5f, cx + w * 0.5f), C10(d * 0.5f, cx - w * 0.5f), C11(d * 0.5f, cx + w * 0.5f);
			Wall(C00, C01, FVector2D(-1, 0), FVector2D(-1, 0));
			Wall(C10, C11, FVector2D(1, 0), FVector2D(1, 0));
			Wall(C00, C10, FVector2D(0, -1), FVector2D(0, -1));
			Wall(C01, C11, FVector2D(0, 1), FVector2D(0, 1));
		}
		UProceduralMeshComponent* P = NewMesh(TEXT("Erdsockel"), false);
		P->CreateMeshSection_LinearColor(0, V, Tri, N, Uv, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		P->SetMaterial(0, SandMaterial);
		Plinths.Add(P);
		if (!Ghost) return;
		const float Top = Sim->World.Soil.SoilTop * s.cellSize;
		UStaticMeshComponent* B = Box(TEXT("Roentgen_Erde"), float3(cx, Top * 0.5f, 0), bRing ? float3(2 * Rad, Top, 2 * Rad) : float3(w, Top, d), Ghost, false);
		if (bRing) B->SetStaticMesh(CylinderMesh);
		SoilGhosts.Add(B);
	};
	const bool bRound = g.Round();
	const float w1 = s.sizeX * s.cellSize;
	if (bRound) Cylinder(g.origin.x + g.WallHi(0) * g.cell * 0.5f, bTube ? 1 : 0);
	else Case(0.f, w1, bTube ? 1 : 0);
	Earth(bRound ? g.origin.x + g.WallHi(0) * g.cell * 0.5f : 0.f, w1);
	Table = Box(TEXT("Tisch"), float3(0, -(bRound ? FAntRoundGlass().Floor + FAntRoundGlass().Pad : glass + Pad) - 1.5f, 0), float3(w1 * 5, 3, d * 6), Colored(TableMaterial, FLinearColor(0.25f, 0.13f, 0.06f)), true);

	if (bTube)
	{
		const float w2 = (g.size.x - g.gapHi) * g.cell;
		const float cx2 = g.origin.x + g.gapHi * g.cell + w2 * 0.5f;
		if (bRound) Cylinder(cx2, -1);
		else Case(cx2, w2, -1);
		Earth(cx2, w2);

		// Klarer Schlauch von Scheibe zu Scheibe (Zylinder liegt entlang Sim x = Unreal Y)
		const float a = g.origin.x + g.gapLo * g.cell, b = g.origin.x + g.gapHi * g.cell;
		if (GlassMaterial)
		{
			// Das Scheibenglas ist fast unsichtbar; der Schlauch hat ein eigenes Material mit sichtbarem Rand
			UMaterialInterface* TubeMat = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/M_Schlauch.M_Schlauch"), MaterialFolder), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!TubeMat) TubeMat = GlassMaterial;
			UStaticMeshComponent* Tube = Box(TEXT("Schlauch"), float3((a + b) * 0.5f, TubeY, TubeZ), float3(1, 1, 1), TubeMat, false);
			Tube->SetStaticMesh(CylinderMesh);
			Tube->SetRelativeRotation(FRotationMatrix::MakeFromZ(FVector(0, 1, 0)).Rotator());
			// Er endet in den Ringen: bis an die Innenseite der Scheibe schaute hinter dem Ring ein Stück hervor
			const float End = glass + 0.04f;
			Tube->SetRelativeScale3D(FVector(2.f * TubeR, 2.f * TubeR, b - a - 2.f * End) / BasicSize);
			GlassPanes.Add(Tube);
		}
		// Anstecker: je ein Ring außen an beiden Scheiben, dazu zwei schmale Klemmringe auf dem Schlauch
		auto Ring = [&](float x, float Width, float Inner, float Outer)
		{
			UProceduralMeshComponent* C = NewMesh(TEXT("Anstecker"), true);
			FAntRoundGlass::BuildRing(C, SimSpace::ToUE(float3(x, TubeY, TubeZ)), Width, Inner, Outer, Frame);
			RoundBases.Add(C); // bleibt wie der Boden auch im Röntgen sichtbar
		};
		// An der Wölbung reicht der große Ring etwas tiefer, sonst bliebe seitlich ein Spalt zum Glas
		const float Sink = bRound ? 0.16f : 0.f;
		Ring(a + glass + 0.12f - Sink * 0.5f, 0.24f + Sink, TubeR, Hole * 1.5f);
		Ring(b - glass - 0.12f + Sink * 0.5f, 0.24f + Sink, TubeR, Hole * 1.5f);
		// Die Klemmringe stecken 1 mm tief im großen Ring: Stießen sie mit ihrer gerundeten Kante nur an, blieb eine
		// feine Rille, in der die Schattenkante gezackt war
		Ring(a + glass + 0.4f, 0.52f, TubeR, TubeR + 0.13f);
		Ring(b - glass - 0.4f, 0.52f, TubeR, TubeR + 0.13f);
	}
	SetNature(bNature); // neue Scheiben kennen Umgebung und Helligkeit noch nicht
	if (bXRayShown) // Neustart, Laden und Anstecken bei eingeschaltetem Röntgen
	{
		if (Table) Table->SetVisibility(false);
		ShowGlass(false);
	}
}

CSV_DEFINE_CATEGORY(AntsEverywhere, true);

/// PC-Runde 25: Nach einmal Nestlicht an und aus fiel die Bildrate stetig weiter. Der Schalter zeigt, ob es an den liegen gebliebenen Bauteilen lag.
// Zum Einstellen am laufenden Spiel (PC-Runden): Faktor auf das jeweilige Licht am offenen Nest, 1 = Vorgabe
static TAutoConsoleVariable<float> CVarAntNestFuell(TEXT("ant.nest.fuell"), 1.f, TEXT("Licht von vorn oben mit Schatten am offenen Nest (Faktor)"));
static TAutoConsoleVariable<float> CVarAntNestHimmel(TEXT("ant.nest.himmel"), 1.f, TEXT("Weiches Licht ohne Schatten am offenen Nest (Faktor)"));
static TAutoConsoleVariable<float> CVarAntNestLampen(TEXT("ant.nest.lampen"), 1.f, TEXT("Laempchen in den Kammern (Faktor)"));
static TAutoConsoleVariable<int32> CVarAntNestAufraeumen(TEXT("ant.nestlicht.aufraeumen"), 1,
	TEXT("Bauteile des Nestlichts nach dem Schliessen: 1 = entfernen, 0 = nur ausblenden (alter Stand, zum Messen)"));

/// 0 = Simulation wie früher im Spiel-Thread abwarten (zum Vergleichen mit ant.bench), 1 = im Hintergrund.
static TAutoConsoleVariable<int32> CVarAntSimAsync(TEXT("ant.simasync"), 1,
	TEXT("1 = Simulation rechnet im Hintergrund parallel zum Bild, 0 = wie früher im Spiel-Thread (Vergleich)"));

/// Helfer-Fäden der Simulation. Unreal braucht selbst mehrere (Spiel, Zeichnen, Grafikkarte, Sand-Netze). Belegt die Simulation
/// alle, warten beide aufeinander.
static TAutoConsoleVariable<int32> CVarAntThreads(TEXT("ant.faeden"), 0,
	TEXT("Helfer-Fäden der Simulation, 0 = automatisch (halb so viele wie der Prozessor hat, höchstens 8)"));

static int32 SimWorkers(int32 Forced)
{
	const int32 Set = Forced > 0 ? Forced : CVarAntThreads.GetValueOnGameThread();
	return Set > 0 ? FMath::Min(Set, 64) : FMath::Clamp(FPlatformMisc::NumberOfCoresIncludingHyperthreads() / 2, 1, 8);
}

void AAntTerrarium::Tick(float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AntTerrarium_Tick);
	Super::Tick(DeltaSeconds);
	if (!Sim || !Sim->bInitialized) return;
	FAntSimState& S = *Sim;
	const float TickSeconds = AntSim::SimWorld::TickSeconds;

	// --- Simulation: Sie rechnet auf einem Hintergrund-Thread, während Unreal das letzte Bild zeichnet (LaunchSim
	// am Ende dieses Ticks). Hier wird der Durchlauf abgeholt; meist ist er schon fertig. Zwischen hier und LaunchSim
	// liest und ändert nur der Spiel-Thread die Simulation (Sand-Meshes, Ameisen zeichnen, Bedienfeld-Texte).
	const double T0 = FPlatformTime::Seconds();
	// Wird gerade fürs Speichern kopiert (beim ersten Mal bis 0,1 s), wartet das Bild nicht darauf: Kamera und
	// Bedienfeld laufen weiter, die Ameisen stehen so lange. Die Kopie liest nur, Lesen nebenher ist also erlaubt.
	if (CaptureJob && SimTask.IsValid() && !SimTask.IsCompleted()) return;
	WaitForSim();
	if (CaptureJob) { WriteSave(CaptureJob); CaptureJob.Reset(); }
	FinishSave();
	Perf.SimWaitMs = (float)((FPlatformTime::Seconds() - T0) * 1000.0);
	const int32 Ticks = PendingTicks;
	PendingTicks = 0;
	Perf.SimTicks = Ticks;
	Perf.SimTaskMs = (float)PendingTaskMs;
	Perf.BodyMs = (float)LastBodyMs;
	PendingTaskMs = 0.0;
	if (DeltaSeconds > 0.f)
		EffectiveSpeed = FMath::Lerp(EffectiveSpeed, Ticks * TickSeconds / DeltaSeconds, 0.05f);

	// --- Ansicht umschalten (Röntgen, Schnitt) => betroffene Darstellung neu bauen
	if (bXRay != bXRayShown)
	{
		bXRayShown = bXRay;
		SandMesh->SetVisibility(!bXRay);
		XRayMesh->SetVisibility(bXRay);
		if (Table) Table->SetVisibility(!bXRay);
		ShowGlass(!bXRay);
		ApplySurroundings();
		ApplyXRayLighting(bXRay);
		S.World.Soil.MarkAllDirty();
	}
	if (bRealisticSand != bRealisticShown)
	{
		bRealisticShown = bRealisticSand;
		S.World.Soil.MarkAllDirty();
	}
	if (CutSide != LastCutSide || CutDepth != LastCutDepth)
	{
		LastCutSide = CutSide;
		LastCutDepth = CutDepth;
		S.World.Soil.MarkAllDirty();
	}
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AntTerrarium_Nestlicht);
		const double N0 = FPlatformTime::Seconds();
		UpdateNestLight(DeltaSeconds);
		SyncChunkVisibility();
		Perf.NestMs = (float)((FPlatformTime::Seconds() - N0) * 1000.0);
	}
	{
		// Sand-Chunks: Der Bau läuft als eigene Hintergrund-Aufgabe auf einer Kopie des Bodens, auch über mehrere
		// Bilder; das Bild wartet nie darauf. Ist er fertig, werden die Meshes hochgeladen und die nächsten
		// geänderten Chunks kopiert und losgeschickt.
		TRACE_CPUPROFILER_EVENT_SCOPE(AntTerrarium_Remesh);
		const double R0 = FPlatformTime::Seconds();
		Perf.RemeshChunks = 0;
		if (!MeshTask.IsValid() || MeshTask.IsCompleted())
		{
			if (MeshTask.IsValid())
			{
				if (!S.bStep) UploadChunkMeshes();
				Perf.MeshBuildMs = (float)S.MeshMs;
				MeshTask = UE::Tasks::FTask();
			}
			TArray<int32> List;
			const bool bReady = !S.bStep || UploadStep();
			const FMeshMode Mode = CurrentMeshMode();
			const bool bNewStep = bReady && !Mode.bXRay && Mode.Window != S.MeshWindow;
			if (bReady) S.CollectDirty(bNewStep ? INT32_MAX : FMath::Max(1, MaxChunksPerFrame), List);
			if (bReady && !Mode.bXRay) S.MeshWindow = Mode.Window;
			if (List.Num() > 0)
			{
				S.bStep = bNewStep;
				S.StepPhase = 0;
				S.SnapshotChunks(List, bNewStep);
				S.ResultsMode = Mode;
				FAntSimState* St = Sim;
				MeshTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [St, Mode, List = MoveTemp(List)]()
				{
					TRACE_CPUPROFILER_EVENT_SCOPE(AntSim_Sand);
					const double M0 = FPlatformTime::Seconds();
					St->BuildChunks(Mode, List, St->MeshResults, true);
					St->MeshMs = (FPlatformTime::Seconds() - M0) * 1000.0;
				});
			}
		}
		Perf.RemeshMs = (float)((FPlatformTime::Seconds() - R0) * 1000.0);
	}
	SimMilliseconds = FMath::Lerp(SimMilliseconds, Perf.SimTaskMs, 0.1f);

	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AntTerrarium_Ameisen);
		const double A0 = FPlatformTime::Seconds();
		S.World.Motion.Hurry = TimeScale >= 20.f; // schneller Zeitraffer: Rechenzeit lieber für die Kolonie als für die Kollision der Körper
		DrawAnts(-1.f); // Körper sind schon im Hintergrund-Durchlauf bewegt worden (LaunchSim)
		Perf.CreaturesMs = (float)((FPlatformTime::Seconds() - A0) * 1000.0);
	}
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AntTerrarium_Duft);
		const double P0 = FPlatformTime::Seconds();
		if (bShowPheromones) DrawPheromones();
		else if (TrailMarks->GetInstanceCount() > 0)
		{
			TrailMarks->ClearInstances();
			DigMarks->ClearInstances();
			FoodMarks->ClearInstances();
		}
		Perf.PheromoneMs = (float)((FPlatformTime::Seconds() - P0) * 1000.0);
	}
	// Bedienfeld-Texte 4× pro Sekunde (die mittlere Bodenfeuchte kostet ~2 ms)
	TextTimer -= DeltaSeconds;
	if (TextTimer <= 0.f) { CacheTexts(); TextTimer = 0.25f; }

	CSV_CUSTOM_STAT(AntsEverywhere, SimTicks, Perf.SimTicks, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, SimTaskMs, Perf.SimTaskMs, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, SimWaitMs, Perf.SimWaitMs, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, BodyMs, Perf.BodyMs, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, LimbMs, Creatures ? Creatures->LastLimbMs : 0.f, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, AntsUnseen, Creatures ? Creatures->LastUnseen : 0, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, RemeshMs, Perf.RemeshMs, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, RemeshChunks, Perf.RemeshChunks, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, CreaturesMs, Perf.CreaturesMs, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, NestMs, Perf.NestMs, ECsvCustomStatOp::Set);
	CSV_CUSTOM_STAT(AntsEverywhere, HabitatMs, Perf.HabitatMs, ECsvCustomStatOp::Set);

	// Ton: hört der Simulation zu, solange sie steht
	if (UAntSound* Sound = UAntSound::Get()) Sound->Observe(S.World, DeltaSeconds);

	// Nächsten Durchlauf starten: rechnet, während der Rest des Bildes läuft
	LaunchSim(DeltaSeconds);
	if (CVarAntSimAsync.GetValueOnGameThread() == 0) WaitForSim();
}

void AAntTerrarium::LaunchSim(float DeltaSeconds)
{
	if (!Sim || !Sim->bInitialized) return;
	AntSim::Jobs::SetWorkers(SimWorkers(SimThreads)); // tut nur etwas, wenn sich die Zahl ändert
	const float TickSeconds = AntSim::SimWorld::TickSeconds;
	int32 Want = 0;
	if (!bPaused)
	{
		TickAccumulator += DeltaSeconds * TimeScale / TickSeconds;
		Want = (int32)TickAccumulator;
		// Was nicht in die Zeit passt, fällt weg (Zeitraffer wird gedeckelt statt die Bildrate zu drücken)
		TickAccumulator -= Want;
	}
	// Feste Zeit je Bild für Simulation + Körper, damit der Zeitraffer die Bildrate nicht drückt.
	// Die Körper-Zeit des letzten Durchlaufs geht davon ab.
	const double BudgetMs = FMath::Max(2.0, (double)SimBudgetMs - LastBodyMs);
	const float WallDt = bPaused ? 0.f : DeltaSeconds * TimeScale;
	FAntSimState* St = Sim;
	// Automatisch speichern: Dieser Durchlauf kopiert die Kolonie, statt zu rechnen; die Ticks holt der nächste nach
	AutoSaveClock += DeltaSeconds;
	if (bKeepColony && (bSaveNow || AutoSaveClock >= AutoSaveSeconds) && !WriteJob)
	{
		AutoSaveClock = 0.0;
		const bool bChanged = bSaveNow || St->World.SimulatedSeconds() != SavedSimSeconds;
		bSaveNow = false;
		if (bChanged)
		{
			TickAccumulator += Want;
			CaptureJob = NewSaveJob();
			SimTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [St, Job = CaptureJob]()
			{
				TRACE_CPUPROFILER_EVENT_SCOPE(AntSim_SpeichernKopie);
				Job->Snap.Capture(St->World);
			});
			return;
		}
	}
	SimTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [this, St, Want, BudgetMs, WallDt, TickSeconds]()
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AntSim_Ticks);
		const double T0 = FPlatformTime::Seconds();
		int32 Done = 0;
		while (Done < Want)
		{
			const int32 n = FMath::Min(4, Want - Done);
			St->World.ScheduleTicks(n);
			Done += n;
			if ((FPlatformTime::Seconds() - T0) * 1000.0 > BudgetMs) break;
		}
		if (Done > 0) St->World.AfterTicks();
		PendingTicks = Done;
		const double T1 = FPlatformTime::Seconds();
		PendingTaskMs = (T1 - T0) * 1000.0;

		// Körper (Kette, Kollision) gleich mit bewegen, auch im Hintergrund: Das Bild zeichnet danach nur noch
		// Beine und Instanzen (UpdateCreatures mit BodyDt < 0).
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(AntSim_Koerper);
			const float BodyDt = FMath::Min(WallDt, Done * TickSeconds + TickSeconds);
			St->World.Motion.ScheduleBodies(BodyDt, &St->World.Ants, &St->World.Soil);
		}
		LastBodyMs = (FPlatformTime::Seconds() - T1) * 1000.0;
		if (St->bWantWindow && !St->NestJob)
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(AntSim_NestlichtKopie);
			St->bWantWindow = false;
			St->NestJob = MakeShared<FNestJob>(St->World);
			St->NestJob->For = St->WantSide;
			St->NestJob->Last = St->Window;
			St->NestJob->Amount = St->WantAmount;
			UE::Tasks::Launch(TEXT("AntSim_Nestlicht"), [Job = St->NestJob]() { Job->Run(); }, UE::Tasks::ETaskPriority::BackgroundNormal);
		}
	});
}

FMeshMode AAntTerrarium::CurrentMeshMode() const
{
	FMeshMode M;
	M.bXRay = bXRay;
	M.CutSide = CutSide;
	M.CutDepth = CutDepth;
	if (Sim) M.Window = Sim->Window;
	return M;
}

AntSim::CutInfo AAntTerrarium::CurrentCut() const
{
	AntSim::CutInfo cut;
	cut.side = CutSide; cut.depth = CutDepth; cut.topY = Sim->World.Soil.SoilTop;
	if (Sim->Window && !bXRay) { cut.depth = 0; Sim->Window->Apply(cut); }
	return cut;
}

void AAntTerrarium::UpdateNestLight(float DeltaSeconds)
{
	FAntSimState& S = *Sim;
	AntSim::SoilSystem& SoilSys = S.World.Soil;
	const float Was = NestOpen;
	AAntCameraPawn* Pawn = nullptr;
	if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr) Pawn = Cast<AAntCameraPawn>(PC->GetPawn());
	auto UnderGround = [&](const FVector& WorldPos)
	{
		const int3 At = SoilSys.Grid.WorldToCell(SimSpace::ToSim(GetActorTransform().InverseTransformPosition(WorldPos)));
		return SoilSys.Grid.InBounds(At) && At.y < SoilSys.InitialHeight[At.x + SoilSys.Grid.size.x * At.z] - 1;
	};
	// Beim Schließen fährt die Kamera erst aus der Erde heraus, sonst schlösse sie sich um die Kamera (PC-Runde 22: schwarze Bilder)
	const bool bClosing = NestOpen > 0.f && !bNestLight && !bXRay && !IsRiding();
	CloseWait = bClosing ? CloseWait + DeltaSeconds : 0.f;
	const bool bHold = bClosing && CloseWait < 1.5f && Pawn && Pawn->Mode() == EAntCamMode::Orbit && UnderGround(Pawn->GetActorLocation());
	if (bNestFramed && !bNestLight) { bNestFramed = false; if (Pawn) Pawn->LeaveNest(); }
	if (bHold) Pawn->BackOut();
	// Aufs Tier gesprungen: Die Grube schließt sofort, sonst liefe die Kamera durch abgetragene Erde (PC-Lauf 4, 108_0)
	else if (IsRiding() && S.MeshWindow) NestOpen = 0.f;
	else
	{
		// Beim Mitlaufen ist die Erde zu. Nie weiter als eine Stufe voraus: sonst verschwand das letzte Loch auf einmal (PC-Runde 23)
		const bool bBusy = S.bStep || S.NestJob || S.bWantWindow;
		if (!bBusy || FMath::Abs(NestOpen - NestSent) < 0.15f)
			NestOpen = FMath::FInterpConstantTo(NestOpen, bNestLight && !bXRay && !IsRiding() ? 1.f : 0.f, FMath::Min(DeltaSeconds, 0.1f), 0.55f);
	}
	// Ganz nah heran geht nur, solange dort Luft ist: In der Erde sah man vorher nur Matsch (PC-Runde 23, Abstand 2)
	if (Pawn)
	{
		float Floor = 0.f;
		const FVector Off = Pawn->GetActorLocation() - Pawn->Target;
		if (S.Window && !bXRay && Pawn->Mode() == EAntCamMode::Orbit && Off.Size() > 0.1)
		{
			const AntSim::CutInfo Cut = CurrentCut();
			const FVector Dir = Off.GetUnsafeNormal();
			const auto Free = [&](float D)
			{
				const int3 At = SoilSys.Grid.WorldToCell(SimSpace::ToSim(GetActorTransform().InverseTransformPosition(Pawn->Target + Dir * D)));
				return !SoilSys.Grid.InBounds(At) || Cut.IsCut(At, SoilSys.Grid.size) || SoilSys.Cells[SoilSys.Grid.Index(At)] == AntSim::CellType::Air;
			};
			// Der Zielpunkt liegt oft in der Wand: Der Abstand zählt ab ihrer Oberfläche. Sonst stand die Kamera wenige Millimeter
			// vor der Erde, alles war unscharf und schwarz (PC-Lauf 4, 107)
			float Wall = 0.f;
			for (float D = 0.05f; D < 6.f; D += 0.1f) if (!Free(D)) Wall = D;
			float D = Pawn->Distance + Wall * FMath::Clamp((8.f - Pawn->Distance) / 4.f, 0.f, 1.f); // aus der Ferne unverändert
			for (int32 i = 0; i < 200 && !(Free(D) && Free(D + 0.3f) && Free(D - 0.3f)); i++) D += 0.15f;
			if (D > Pawn->Distance) Floor = D;
		}
		Pawn->SetFloor(Floor);
		Pawn->NestBlur = S.Window ? 0.35f : 1.f;
	}
	// Das Licht von vorn bleibt an, bis das Loch wirklich zu ist: vorher war es zuletzt schwarz
	FillGlow = FMath::FInterpConstantTo(FillGlow, bXRay ? 0.f : S.MeshWindow || bNestLight ? 1.f : 0.f, DeltaSeconds, 1.5f);
	// Kamera unter der Erde (freier Flug, Mitlaufen)?
	bool bUnder = false;
	if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		if (PC->PlayerCameraManager) bUnder = UnderGround(PC->PlayerCameraManager->GetCameraLocation());
	Inside = FMath::FInterpConstantTo(Inside, bUnder ? 1.f : 0.f, DeltaSeconds, 1.5f);
	const float Glow = bXRay ? 0.f : FMath::Max(NestOpen, Inside);
	int32 NoStep = 0;
	if (bBruch && (bXRay || !S.Window)) { bBruch = false; BruchStep = -1; S.Bruch.Reset(); Habitat->ShowBruch(nullptr, NoStep); }
	if (Glow <= 0.f && Was <= 0.f && !S.Window && FillGlow <= 0.f)
	{
		for (UPointLightComponent* L : NestLamps) if (L && L->IsVisible()) L->SetVisibility(false);
		if (NestFill && NestFill->IsVisible()) NestFill->SetVisibility(false);
		if (NestSky && NestSky->IsVisible()) NestSky->SetVisibility(false);
		S.NestJob.Reset();
		if (!S.bStep && !S.MeshWindow && !bNestLight) TidyNestLight();
		return;
	}

	// Fertige Öffnung aus dem letzten Hintergrund-Durchlauf übernehmen; nur die geänderten Chunks werden neu gebaut
	if (S.NestJob && S.NestJob->bDone)
	{
		const TSharedPtr<const AntSim::NestWindow> Next = S.NestJob->Window;
		const TSharedPtr<const Deko::Bruch> Loose = S.NestJob->Bruch;
		S.NestJob.Reset();
		static const AntSim::NestWindow None;
		S.Later.SetNumZeroed(SoilSys.ChunkDirty.Length());
		for (int32 k = 0; k < S.Later.Num(); k++) S.Later[k] |= SoilSys.ChunkDirty[k];
		// Ist inzwischen ganz zugeblendet, zählt der Unterschied zur geschlossenen Erde, sonst bliebe die letzte Stufe als Delle stehen
		const bool bUse = Next->NestColumns > 0 && NestOpen > 0.f;
		(bUse ? *Next : None).MarkChanged(S.Window ? *S.Window : None, SoilSys.Grid, SoilSys.ChunkDirty);
		const bool bSame = S.Window && S.Window->Side == Next->Side && S.Window->Open == Next->Open;
		if (bUse) S.Window = Next;
		else S.Window.Reset();
		if (S.Window && Loose && !bXRay && !(bSame && bBruch)) { bBruch = true; S.Bruch = Loose; BruchStep = 0; }
	}
	// M_Sand zeigt in der Grube die Aufnahme der Erdwand und braucht dafür deren Seite und Oberkante
	const int32 Pit = S.Window ? S.Window->Side : S.MeshWindow ? S.MeshWindow->Side : -1;
	if (SandShown && Pit != GrubeShown)
	{
		GrubeShown = Pit;
		SandShown->SetScalarParameterValue(TEXT("Grube"), (float)Pit);
		float Edge[8] = {};
		if (Pit >= 0) Deko::WandKante(SoilSys.Grid, SoilSys.InitialHeight, Pit, Edge);
		SandShown->SetVectorParameterValue(TEXT("KanteA"), FLinearColor(Edge[0], Edge[1], Edge[2], Edge[3]));
		SandShown->SetVectorParameterValue(TEXT("KanteB"), FLinearColor(Edge[4], Edge[5], Edge[6], Edge[7]));
	}
	if (BruchStep >= 0 && (!S.Bruch || !Habitat->ShowBruch(S.Bruch.Get(), BruchStep))) BruchStep = -1;

	// Von oben (Seite 4) bleibt die zuletzt gezeigte Öffnung stehen
	const int32 From = CutSide < 4 ? CutSide : (S.Window ? S.Window->For : 0);
	NestTimer -= DeltaSeconds;
	const bool bWindow = NestOpen > 0.f || Was > 0.f || S.Window; // sonst leuchten nur die Kammern
	const bool bStep = NestOpen != Was, bSide = S.Window && S.Window->For != From;
	// Beim Auf- und Zublenden in Stufen, sonst alle 2 s, weil weiter gegraben wird. Gerechnet wird nebenher (FNestJob).
	const bool bDue = bWindow && (bSide || NestTimer <= 0.f || (bStep && (NestOpen <= 0.f || NestOpen >= 1.f)));
	if (bDue && S.bStep) NestTimer = 0.f; // die vorige Stufe ist noch nicht zu sehen: gleich danach
	else if (bDue)
	{
		NestTimer = bStep ? 0.12f : 2.f;
		S.bWantWindow = true;
		S.WantSide = From;
		S.WantAmount = NestOpen * NestOpen * (3.f - 2.f * NestOpen);
		NestSent = NestOpen;
	}

	// Lämpchen: je fertiger Kammer eines, bei offener Erde etwas vor der Mitte. Es hält Abstand zu Decke und Rand: Millimeter
	// daneben ist Erde hundertmal heller als das Zimmerlicht und brannte am PC weiß aus (Runde 21).
	const int32 Side = S.Window ? S.Window->Side : From; // geöffnet ist vielleicht eine andere Seite (NestWindow::BestSide)
	const int3 Front = Side == 0 ? int3(0, 0, -1) : Side == 1 ? int3(-1, 0, 0) : Side == 2 ? int3(0, 0, 1) : int3(1, 0, 0);
	const FVector Out = SimSpace::ToUE(AntSim::float3((float)Front.x, 0.f, (float)Front.z)); // von der Erde zur Kamera
	FVector Middle = FVector::ZeroVector; // Mitte der beleuchteten Kammern
	FBox RoomBox(ForceInit);
	// Ohne Abnahme mit dem Quadrat des Abstands: eine Kammer ist wenige Millimeter hoch, Brut und Ränder dicht an der Lampe
	// brannten weiß aus, während die Ameisen daneben schwarz blieben (PC-Runden 21 bis 23). So bekommt alles etwa gleich viel.
	constexpr float LampLux = 2.5f; // schwächer als das Licht von vorn: Kammern sind dunkle Hohlräume, keine Laternen (Runde 23)
	int32 Lit = 0;
	const AntSim::CutInfo NestCut = CurrentCut();
	const auto& Rooms = S.World.Ants.Chambers;
	const AntSim::GridInfo& g = SoilSys.Grid;
	constexpr int32 MaxLamps = 24;
	for (int32 k = 0; k < Rooms.Length() && Lit < MaxLamps && Glow > 0.f; k++)
	{
		const AntSim::float4 Room = Rooms[k];
		const AntSim::float4 Shape = S.World.Ants.ChamberShape[k];
		if (Room.w <= 0.f || S.World.Ants.ChamberInfo[k].y < 40.f) continue;
		// höchste freie Zelle darüber, damit die Lampe nie in der Erde steckt
		int3 At((int)Room.x, (int)Room.y, (int)Room.z);
		if (!g.InBounds(At) || SoilSys.Cells[g.Index(At)] != AntSim::CellType::Air) continue;
		const int Ahead = NestOpen > 0.f ? (int)(0.3f * (Side == 0 || Side == 2 ? Shape.z : Shape.x)) : 0;
		for (int h = 0; h < Ahead; h++)
		{
			const int3 Next = At + Front;
			if (!g.InBounds(Next) || SoilSys.Cells[g.Index(Next)] != AntSim::CellType::Air) break;
			At = Next;
		}
		int Rise = 0;
		for (; Rise < (int)Shape.y - 1; Rise++)
		{
			const int3 Up = At + int3(0, 1, 0);
			if (!g.InBounds(Up) || SoilSys.Cells[g.Index(Up)] != AntSim::CellType::Air) break;
			At = Up;
		}
		At.y -= (Rise + 1) / 3;
		if (!NestLamps.IsValidIndex(Lit))
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetMobility(EComponentMobility::Movable);
			L->SetupAttachment(Root);
			L->SetIntensityUnits(ELightUnits::Unitless);
			L->SetUseInverseSquaredFalloff(false);
			L->SetLightFalloffExponent(6.f);
			L->SetLightColor(FLinearColor(1.f, 0.90f, 0.78f));
			L->SetAttenuationRadius(6.f);
			L->SetSourceRadius(0.35f); // breiter Glanz: daran erkennt man die dunklen Körper
			L->SetSpecularScale(0.35f); // voll spiegelte der feuchte Boden so dicht an der Lampe weiß (PC-Runde 24)
			L->RegisterComponent();
			NestLamps.Add(L);
		}
		UPointLightComponent* L = NestLamps[Lit++];
		const FVector Want = SimSpace::ToUE(g.Center(At));
		if (!L->GetRelativeLocation().Equals(Want, 0.05f)) L->SetRelativeLocation(Want);
		Middle += Want;
		const FVector Reach = SimSpace::ToUE(AntSim::float3(Shape.x, Shape.y, Shape.z) * g.cell).GetAbs();
		RoomBox += FBox(Want - Reach, Want + Reach);
		// Aufgeschnittene Kammern liegen im Tageslicht, ein Lämpchen in der Luft davor wäre falsch
		L->SetIntensity(NestCut.IsCut(At, g.size) ? 0.f : LampLux * CVarAntNestLampen.GetValueOnGameThread() * NestGlow * Glow);
		L->SetVisibility(true);
	}
	for (int32 k = Lit; k < NestLamps.Num(); k++) if (NestLamps[k]) NestLamps[k]->SetVisibility(false);

	if (Lit > 0)
	{
		FillAim = Middle / Lit;
		if (S.Window && S.Window->Rooms.size() > 0)
		{
			// Die Königin und so viele Nachbarkammern, dass jede Ameise noch gut zu sehen ist (NestWindow::Look). Das ganze Nest auf
			// einmal zeigte sie nur als Punkte (PC-Runde 24); mit dem Mausrad geht es weiter hinaus.
			const AntSim::NestView& View = S.Window->View;
			if (View.any)
			{
				FBox Near(ForceInit);
				Near += SimSpace::ToUE(View.lo);
				Near += SimSpace::ToUE(View.hi);
				FillAim = Near.GetCenter();
				// Auch wenn der Spieler ums Becken herumgeht. Wo Bach oder Pflanze davor stehen, rückt die Kamera seitlich an ihnen
				// vorbei: Von rechts war sonst nur eine dunkle Wand zu sehen (PC-Runden 25 und 26). Nach einem Seitenwechsel erst,
				// wenn die Grube zur neuen Seite gehört, sonst dreht sie sofort zurück (PC-Lauf 26c)
				if (Pawn && bNestLight && NestOpen > 0.f && !Pawn->IsTurning() && (!bNestFramed || ((Pawn->WantsNest() || FramedSide != S.Window->For) && Pawn->Side() == S.Window->For)))
				{
					FramedSide = S.Window->For;
					bNestFramed = true;
					Pawn->FrameNest(Near.TransformBy(GetActorTransform()), View.down, S.Window->For, View.turn);
				}
			}
		}
	}

	const bool bFill = FillGlow > 0.f && (NestFill || Lit > 0);
	if (bFill)
	{
		if (!NestFill)
		{
			NestFill = NewObject<USpotLightComponent>(this);
			NestFill->SetMobility(EComponentMobility::Movable);
			NestFill->SetupAttachment(Root);
			NestFill->SetIntensityUnits(ELightUnits::Candelas);
			NestFill->SetLightColor(FLinearColor(1.f, 0.97f, 0.93f)); // Tageslicht; warm wirkte die Erde orange
			NestFill->SetAttenuationRadius(120.f);
			// Breiter, weich auslaufender Kegel: Der Rand liegt außerhalb der Grube, sonst sähe es nach Taschenlampe aus
			NestFill->SetInnerConeAngle(8.f);
			NestFill->SetOuterConeAngle(34.f);
			NestFill->SetSourceRadius(4.f); // weiche Schattenränder
			NestFill->SetCastShadows(true); // erst der Schatten der Decke macht aus einer Kammer einen Hohlraum
			NestFill->RegisterComponent();
		}
		if (!NestSky)
		{
			// Schwaches Himmelslicht ohne Schatten von der Kameraseite: Vertiefungen und die Seiten der Grube standen sonst
			// pechschwarz da (PC-Runde 25). Es füllt nur auf, Form geben Sonne und NestFill.
			NestSky = NewObject<USpotLightComponent>(this);
			NestSky->SetMobility(EComponentMobility::Movable);
			NestSky->SetupAttachment(Root);
			NestSky->SetIntensityUnits(ELightUnits::Candelas);
			NestSky->SetLightColor(FLinearColor(0.90f, 0.95f, 1.f));
			NestSky->SetAttenuationRadius(120.f);
			NestSky->SetInnerConeAngle(12.f);
			NestSky->SetOuterConeAngle(44.f);
			NestSky->SetSpecularScale(0.f);
			NestSky->SetCastShadows(false);
			NestSky->RegisterComponent();
		}
		// Schräg von oben wie die Sonne, 32 cm entfernt: 14 cm vor den Kammern brannten Wurzeln und Wandkante weiß aus (PC-Runde 24)
		if (Lit > 0) FillGoal = FillAim + Out * 21.0 + FVector(-Out.Y, Out.X, 0.0) * 11.0 + FVector(0.0, 0.0, 21.0);
		const FVector Now = NestFill->GetRelativeLocation();
		NestFill->SetRelativeLocation(NestFill->IsVisible() ? FMath::VInterpTo(Now, FillGoal, DeltaSeconds, 1.5f) : FillGoal);
		NestFill->SetRelativeRotation((FillAim - NestFill->GetRelativeLocation()).Rotation());
		// Glanz auf den Panzern nur draußen: Im Zimmer spiegelte er sich als Lichtpunkt in der Scheibe
		NestFill->SetSpecularScale(bNature ? 0.6f : 0.f);
		// rund 5 lx am Nest, dazu kommt draußen die Sonne: Die Grube ist nach oben offen (geschätzt)
		const float Metres = (FillAim - FillGoal).Size() * 0.01f;
		const float Ramp = Metres * Metres * FillGlow * FMath::Clamp(FMath::Max(NestOpen * 1.6f - 0.3f, 0.f), 0.f, 1.f);
		NestFill->SetIntensity(3.4f * CVarAntNestFuell.GetValueOnGameThread() * Ramp);
		NestSky->SetRelativeLocation(NestFill->GetRelativeLocation() - FVector(-Out.Y, Out.X, 0.0) * 18.0);
		NestSky->SetRelativeRotation((FillAim - NestSky->GetRelativeLocation()).Rotation());
		NestSky->SetIntensity(0.6f * CVarAntNestHimmel.GetValueOnGameThread() * Ramp);
	}
	if (NestFill && NestFill->IsVisible() != bFill) NestFill->SetVisibility(bFill);
	if (NestSky && NestSky->IsVisible() != bFill) NestSky->SetVisibility(bFill);
}

void AAntTerrarium::TidyNestLight()
{
	// Ein Bauteil je Bild, damit das Aufräumen selbst nicht ruckelt. Beim nächsten Öffnen entstehen sie neu.
	if (CVarAntNestAufraeumen.GetValueOnGameThread() == 0) return;
	if (NestFill) { NestFill->DestroyComponent(); NestFill = nullptr; return; }
	if (NestSky) { NestSky->DestroyComponent(); NestSky = nullptr; return; }
	if (NestLamps.Num() > 0)
	{
		if (UPointLightComponent* L = NestLamps.Last()) L->DestroyComponent();
		NestLamps.RemoveAt(NestLamps.Num() - 1);
		return;
	}
	if (SandNext.Num() > 0)
	{
		if (UProceduralMeshComponent* C = SandNext.Last()) C->DestroyComponent();
		SandNext.RemoveAt(SandNext.Num() - 1);
		return;
	}
	if (Habitat) Habitat->DropBruch();
}

UProceduralMeshComponent* AAntTerrarium::ChunkMesh(bool bForXRay, int32 Chunk, int32& OutSection, bool bNext)
{
	// Je 2×2×2 Chunks teilen sich eine Komponente (ein Abschnitt je Chunk): Ändert sich ein Chunk, lädt Unreal
	// nur diesen Block neu hoch (statt früher alle 168), und der Render-Thread hat ~24 statt 168 Objekte
	// (jedes Objekt kostet dort Sichtbarkeit, Schattendurchgang und Zeichenaufrufe).
	const AntSim::GridInfo& g = Sim->World.Soil.Grid;
	const int cx = Chunk % g.chunks.x, cy = (Chunk / g.chunks.x) % g.chunks.y, cz = Chunk / (g.chunks.x * g.chunks.y);
	const int bx = (g.chunks.x + 1) / 2, by = (g.chunks.y + 1) / 2;
	const int32 Block = cx / 2 + bx * (cy / 2 + by * (cz / 2));
	OutSection = (cx & 1) | ((cy & 1) << 1) | ((cz & 1) << 2);

	TArray<TObjectPtr<UProceduralMeshComponent>>& List = bForXRay ? XRayChunks : bNext ? SandNext : SandChunks;
	if (List.Num() <= Block) List.SetNum(Block + 1);
	if (UProceduralMeshComponent* C = List[Block]) return C;
	UProceduralMeshComponent* Parent = bForXRay ? XRayMesh.Get() : SandMesh.Get();
	UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this,
		MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), FName(*FString::Printf(TEXT("%s_Block%02d"), bForXRay ? TEXT("Roentgen") : TEXT("Sand"), Block))), RF_Transient);
	C->SetupAttachment(Parent);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCanEverAffectNavigation(false);
	C->bUseAsyncCooking = true;
	C->SetCastShadow(Parent->CastShadow);
	C->SetVisibility(Parent->IsVisible());
	C->RegisterComponent();
	List[Block] = C;
	return C;
}

void AAntTerrarium::SyncChunkVisibility()
{
	// Andere Stellen schalten SandMesh/XRayMesh sichtbar/unsichtbar; die Chunk-Meshes folgen ihren Eltern.
	for (int32 k = 0; k < 3; k++)
	{
		UProceduralMeshComponent* Parent = k == 1 ? XRayMesh.Get() : SandMesh.Get();
		const bool bVis = Parent && Parent->IsVisible();
		const bool bShadow = Parent && Parent->CastShadow;
		for (UProceduralMeshComponent* C : (k == 1 ? XRayChunks : k == 2 ? SandNext : SandChunks))
		{
			if (!C) continue;
			if (C->IsVisible() != bVis) C->SetVisibility(bVis);
			if (C->CastShadow != bShadow) C->SetCastShadow(bShadow);
		}
	}
}

void AAntTerrarium::UploadChunkMeshes()
{
	FAntSimState& S = *Sim;
	const FMeshMode Now = CurrentMeshMode();
	const bool bStale = !(S.ResultsMode == Now);
	const bool bX = S.ResultsMode.bXRay;
	UMaterialInterface* Mat = bX ? (XRayInstance ? (UMaterialInterface*)XRayInstance.Get() : XRayMaterial.Get()) : SandShown ? (UMaterialInterface*)SandShown.Get() : SandMaterial.Get();
	if (!bX && (!bRealisticSand || !Mat))
	{
		if (!PlainSand) PlainSand = Colored(nullptr, FLinearColor(0.32f, 0.22f, 0.12f));
		Mat = PlainSand;
	}
	if (!Mat) Mat = Colored(nullptr, FLinearColor(0.3f, 0.6f, 1.f));

	static const TArray<FLinearColor> NoColors;
	static const TArray<FProcMeshTangent> NoTangents;
	int32 Done = 0;
	for (FChunkMesh& R : S.MeshResults)
	{
		if (bStale)
		{
			// Ansicht hat inzwischen gewechselt: Chunk für die neue Ansicht noch einmal bauen
			S.World.Soil.ChunkDirty[R.Chunk] = 1;
			continue;
		}
		// Jeder Chunk hat sein eigenes Mesh. Im Röntgenbild wird die Röntgen-Hülle gebaut, die Sand-Chunks bleiben
		// wie sie sind (unsichtbar) und werden beim Zurückschalten neu gebaut (MarkAllDirty).
		int32 Sec = 0;
		UProceduralMeshComponent* Target = ChunkMesh(bX, R.Chunk, Sec);
		Done++;
		if (R.Tri.Num() == 0)
		{
			Target->ClearMeshSection(Sec);
			continue;
		}
		Target->CreateMeshSection_LinearColor(Sec, R.V, R.Tri, R.N, R.UV, NoColors, NoTangents, false);
		if (Target->GetMaterial(Sec) != Mat) Target->SetMaterial(Sec, Mat);
	}
	S.MeshResults.Reset();
	Perf.RemeshChunks += Done;
	Perf.DirtyChunksLeft = S.DirtyCount();
}

void AAntTerrarium::DropStep()
{
	FAntSimState& S = *Sim;
	if (S.bStep && MeshTask.IsValid() == false)
		for (const FChunkMesh& R : S.MeshResults)
			if (R.Chunk < S.World.Soil.ChunkDirty.Length()) S.World.Soil.ChunkDirty[R.Chunk] = 1;
	if (S.bStep) S.MeshResults.Reset();
	for (UProceduralMeshComponent* C : SandNext) if (C && C->GetNumSections() > 0) C->ClearAllMeshSections();
	S.bStep = false;
	S.StepPhase = 0;
	S.StepBlocks.Reset();
}

bool AAntTerrarium::UploadStep()
{
	FAntSimState& S = *Sim;
	// Ansicht hat inzwischen gewechselt (nach dem Umschalten in Phase 3 ist schon alles gezeigt)
	if (S.StepPhase < 3 && !(S.ResultsMode == CurrentMeshMode())) { DropStep(); return true; }
	if (S.StepPhase == 0)
	{
		S.StepBlocks.Reset();
		int32 Sec = 0;
		for (const FChunkMesh& R : S.MeshResults)
		{
			ChunkMesh(false, R.Chunk, Sec);
			UProceduralMeshComponent* Next = ChunkMesh(false, R.Chunk, Sec, true);
			S.StepBlocks.AddUnique(SandNext.IndexOfByKey(Next));
		}
		S.StepNext = 0;
		S.StepPhase = 1;
	}
	if (S.StepPhase == 1)
	{
		// Höchstens rund 3 ms je Bild: auf einmal ruckelte das Aufblenden
		static const TArray<FLinearColor> NoColors;
		static const TArray<FProcMeshTangent> NoTangents;
		const double T0 = FPlatformTime::Seconds();
		while (S.StepNext < S.StepBlocks.Num() && FPlatformTime::Seconds() - T0 < 0.003)
		{
			const int32 Block = S.StepBlocks[S.StepNext++];
			UProceduralMeshComponent* Old = SandChunks[Block];
			UProceduralMeshComponent* Next = SandNext[Block];
			// derselbe Stoff wie in UploadChunkMeshes: nur er kennt die Seite der Grube und den Beckenrand
			UMaterialInterface* Mat = !bRealisticSand ? nullptr : SandShown ? (UMaterialInterface*)SandShown.Get() : SandMaterial.Get();
			if (!Mat) { if (!PlainSand) PlainSand = Colored(nullptr, FLinearColor(0.32f, 0.22f, 0.12f)); Mat = PlainSand; }
			uint32 Fresh = 0; // Abschnitte mit neuem Chunk, die übrigen kommen unverändert aus dem gezeigten Block
			for (const FChunkMesh& R : S.MeshResults)
			{
				int32 Sec = 0;
				if (ChunkMesh(false, R.Chunk, Sec, true) != Next) continue;
				if (R.Tri.Num() > 0) Next->CreateMeshSection_LinearColor(Sec, R.V, R.Tri, R.N, R.UV, NoColors, NoTangents, false);
				Fresh |= 1u << Sec;
			}
			for (int32 k = 0; k < Old->GetNumSections(); k++)
			{
				const FProcMeshSection* Part = (Fresh >> k) & 1u ? nullptr : Old->GetProcMeshSection(k);
				if (Part && Part->ProcIndexBuffer.Num() > 0) Next->SetProcMeshSection(k, *Part);
			}
			for (int32 k = 0; k < Next->GetNumSections(); k++)
			{
				if (Next->GetMaterial(k) != Mat) Next->SetMaterial(k, Mat);
				Next->SetMeshSectionVisible(k, false);
			}
		}
		if (S.StepNext >= S.StepBlocks.Num()) S.StepPhase = 2; // gezeigt wird im nächsten Bild, dann liegt alles auf der Grafikkarte
		return false;
	}
	if (S.StepPhase == 2)
	{
		for (int32 Block : S.StepBlocks)
		{
			for (int32 k = 0; k < SandChunks[Block]->GetNumSections(); k++) SandChunks[Block]->SetMeshSectionVisible(k, false);
			for (int32 k = 0; k < SandNext[Block]->GetNumSections(); k++) SandNext[Block]->SetMeshSectionVisible(k, true);
			Swap(SandChunks[Block], SandNext[Block]);
		}
		Perf.RemeshChunks += S.MeshResults.Num();
		S.MeshResults.Reset();
		S.StepPhase = 3;
		return false;
	}
	for (int32 Block : S.StepBlocks) SandNext[Block]->ClearAllMeshSections();
	S.StepBlocks.Reset();
	S.StepPhase = 0;
	S.bStep = false;
	if (NestOpen <= 0.f || NestOpen >= 1.f)
	{
		for (int32 k = 0; k < S.Later.Num() && k < S.World.Soil.ChunkDirty.Length(); k++) if (S.Later[k]) S.World.Soil.ChunkDirty[k] = 1;
		S.Later.Reset();
	}
	return true;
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
	// ohne die Öffnung des Nestlichts: Tiere im vorderen Teil einer geöffneten Kammer stehen auf ihrem Boden und bleiben zu sehen
	AntSim::CutInfo cut;
	cut.side = CutSide; cut.depth = NestOpen > 0.f ? 0 : CutDepth; cut.topY = W.Soil.SoilTop;

	UpdateRide(GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f);
	float3 cam(0, 10, -30);
	if (const UWorld* World = GetWorld())
		if (const APlayerController* PC = World->GetFirstPlayerController())
			if (PC->PlayerCameraManager)
				cam = SimSpace::ToSim(GetActorTransform().InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation()));
	if (IsRiding() && S.Ride.bHas) cam = S.Ride.eye; // die Kamera springt erst nach diesem Tick mit

	// Feste Umgebung (Schalen, Futter, Pflanze, Licht nach Tageszeit, Anzeigen): UAntHabitatComponent
	if (Habitat)
	{
		const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
		const double H0 = FPlatformTime::Seconds();
		Habitat->UpdateHabitat(W, bXRay, XRayLightScale, Dt, FMath::Lerp(1.f, NestRoomScale, bXRay ? 0.f : NestOpen));
		Perf.HabitatMs = (float)((FPlatformTime::Seconds() - H0) * 1000.0);
	}

	// Körper bewegen, Beine auswählen und stellen, alle Lebewesen zeichnen: UAntCreaturesComponent
	if (!Creatures) return;
	Creatures->DetailDistance = DetailDistance;
	Creatures->bXRay = bXRay;
	Creatures->RideAnt = RideAnt;
	Creatures->RideBack = IsWatching() ? 0.f : RideBack; // beim Zuschauen verschwindet nur, wer die Kamera berührt
	Creatures->bCloseCamera = IsRiding() || Inside > 0.f;
	Creatures->NestInside = Inside;
	Creatures->PhotoAnt = PhotoAnt;
	Creatures->PhotoLook = PhotoLook;
	Creatures->PhotoClear = PhotoClear;
	Creatures->UpdateCreatures(W, S.Rig, cut, BodyDt, cam, S.Ants.callowAge, S.Ants.eggSeconds, S.Ants.larvaSeconds, S.Ants.pupaSeconds);

	// Hier und nicht in der Steuerung: Die Körper darf nur lesen, wer gerade nicht neben der Simulation läuft
	if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		if (PC->PlayerCameraManager)
			UpdateFocusAnt(PC->PlayerCameraManager->GetCameraLocation(), PC->PlayerCameraManager->GetCameraRotation().Vector(), PC->PlayerCameraManager->GetFOVAngle());
}

bool AAntTerrarium::StartRide(bool bQueen)
{
	WaitForSim();
	if (!Sim || !Sim->bInitialized) return false;
	const auto& Ants = Sim->World.Ants.Ants;
	const auto& Bodies = Sim->World.Motion.Bodies;
	const int32 Count = FMath::Min(Ants.Length(), Bodies.Length());
	int32 Pick = -1;
	if (bQueen)
	{
		for (int32 i = 0; i < Count && Pick < 0; i++)
			if (Ants[i].state == AntSim::AntState::Queen && Bodies[i].init) Pick = i;
		// Sitzt sie mit dem Kopf vor der Wand, zeigte ihre Sicht nur Erde (PC-Lauf 26c): dann von hinten auf sie, das Mausrad geht wieder heran
		if (Pick >= 0 && RideBack < 0.02f)
		{
			const auto& B = Bodies[Pick];
			const AntSim::SoilSystem& Soil = Sim->World.Soil;
			const AntSim::float3 F = AntSim::math::normalizesafe(B.head - B.thorax, AntSim::float3(0, 0, 1));
			for (float D = 0.15f; D < 0.7f && RideBack < 0.02f; D += 0.08f)
			{
				const int3 c = Soil.Grid.WorldToCell(B.head + B.up * 0.08f + F * D);
				if (Soil.Grid.InBounds(c) && Soil.Cells[Soil.Grid.Index(c)] != AntSim::CellType::Air) RideBack = 0.6f;
			}
		}
	}
	else
	{
		const auto Worker = [&](int i) { return Ants[i].state != AntSim::AntState::Unborn && Ants[i].state != AntSim::AntState::Queen; };
		// am liebsten eine, die aufrecht läuft und 1 cm freie Sicht hat, sonst sieht man nur Leiber oder Wand
		const AntSim::SoilSystem& Soil = Sim->World.Soil;
		float Clear = 1.f;
		const auto Free = [&](int i) {
			const auto& B = Bodies[i];
			if (!Worker(i) || B.up.y < 0.5f) return false;
			if (Habitat && Habitat->MossLift(SimSpace::ToUE(B.head)) > 0.f) return false; // im Moos sähe man nur Blättchen, kein Tier (PC-Runde 25)
			const AntSim::float3 F = AntSim::math::normalizesafe(B.head - B.thorax, AntSim::float3(0, 0, 1));
			for (float D = 0.1f; D < Clear; D += 0.08f)
			{
				const int3 c = Soil.Grid.WorldToCell(B.head + B.up * 0.08f + F * D);
				if (Soil.Grid.InBounds(c) && Soil.Cells[Soil.Grid.Index(c)] != AntSim::CellType::Air) return false;
			}
			for (int32 k = 0; k < Count; k++)
				if (k != i && Bodies[k].init && AntSim::math::length(Bodies[k].thorax - B.head - F * 0.25f) < 0.3f) return false;
			return true;
		};
		Pick = AntCam::PickRider(Bodies, Count, RideAnt, Free, [] { return FMath::FRand(); });
		Clear = 0.45f; // enge Gänge: wenigstens etwas Sicht, sonst sah man in jedem zweiten Bild nur Erde (PC-Lauf 26c)
		if (Pick < 0) Pick = AntCam::PickRider(Bodies, Count, RideAnt, Free, [] { return FMath::FRand(); });
		if (Pick < 0) Pick = AntCam::PickRider(Bodies, Count, RideAnt, Worker, [] { return FMath::FRand(); });
	}
	if (Pick < 0) return false;
	if (RideAnt < 0) { CutBeforeRide = CutDepth; CutDepth = 0; }
	RideAnt = Pick;
	bRideQueen = bQueen;
	WatchWhat = 0;
	RideYaw = RidePitch = RideLift = 0.f;
	Sim->Ride.Reset();
	return true;
}

bool AAntTerrarium::TakePhoto(int32 Kind, float Cm, bool bSame)
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	AAntCameraPawn* C = PC ? Cast<AAntCameraPawn>(PC->GetPawn()) : nullptr;
	StopRide();
	WaitForSim();
	if (!C || !Sim || !Sim->bInitialized) return false;
	const auto& Ants = Sim->World.Ants.Ants;
	const auto& Bodies = Sim->World.Motion.Bodies;
	const AntSim::SoilSystem& Soil = Sim->World.Soil;
	const AntSim::GridInfo g = Soil.Grid;
	const int32 Count = FMath::Min(Ants.Length(), Bodies.Length());
	const FTransform& T = GetActorTransform();
	const auto Solid = [&](const float3& At) {
		const int3 c = g.WorldToCell(At);
		return g.InBounds(c) && Soil.Cells[g.Index(c)] != AntSim::CellType::Air;
	};
	// Steine und Pflanzen der Deko als Kästen: Sie stehen nicht in den Zellen, die Kamera steckte in PC-Runde 24 im Fels
	struct FThing { FTransform At; FBox Box; bool bRock; };
	TArray<FThing> Things;
	if (Kind < 2)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(this);
		for (const UInstancedStaticMeshComponent* Many : Parts)
		{
			const FString Name = Many->GetName();
			if (!Name.StartsWith(TEXT("Deko_SM_")) || !Many->IsVisible() || !Many->GetStaticMesh()) continue;
			const FBox Box = Many->GetStaticMesh()->GetBoundingBox();
			const bool bRock = Name.Contains(TEXT("Fels")) || Name.Contains(TEXT("Stamm")) || Name.Contains(TEXT("Ast"));
			for (int32 i = 0; i < Many->GetInstanceCount(); i++)
			{
				FTransform At;
				if (Many->GetInstanceTransform(i, At, true) && Box.GetSize().GetMax() * At.GetMaximumAxisScale() > 0.4f) Things.Add({ At, Box, bRock });
			}
		}
	}
	const auto Cover = [&](const float3& Eye, const float3& At) {
		const FVector A = T.TransformPosition(SimSpace::ToUE(Eye)), B = T.TransformPosition(SimSpace::ToUE(At));
		float Sum = 0.f;
		for (const FThing& Th : Things)
		{
			const FVector P = Th.At.InverseTransformPosition(A), Q = Th.At.InverseTransformPosition(B);
			if (!FMath::LineBoxIntersection(Th.Box, P, Q, Q - P)) continue;
			Sum += Th.bRock ? 1.5f : 0.4f;
			if (Sum > 4.f) break;
		}
		return Sum;
	};
	int32 Pick = -1;
	if (Kind >= 2)
	{
		for (int32 i = 0; i < Count && Pick < 0; i++)
			if (Ants[i].state == AntSim::AntState::Queen && Bodies[i].init) Pick = i;
	}
	else if (bSame && LastPhotoAnt >= 0 && LastPhotoAnt < Count && Ants[LastPhotoAnt].state != AntSim::AntState::Unborn) Pick = LastPhotoAnt;
	else
	{
		const auto Outside = [&](int i) {
			const int3 c = g.WorldToCell(Bodies[i].thorax);
			return Ants[i].state != AntSim::AntState::Unborn && Ants[i].state != AntSim::AntState::Queen && Bodies[i].up.y > 0.8f
				&& g.InBounds(c) && c.y > Soil.HeightMap[c.x + g.size.x * c.z];
		};
		// Platz über ihr: Unter Gras und Laub steht jede Kamera schlecht
		const auto Cost = [&](int i) { return 0.5f * Cover(Bodies[i].thorax + float3(0.5f, 1.2f, 0.f), Bodies[i].thorax) + 0.5f * Cover(Bodies[i].thorax + float3(-0.5f, 1.2f, 0.f), Bodies[i].thorax); };
		Pick = AntCam::PickModel(Bodies, Count, Outside, Cost);
	}
	if (Pick < 0) return false;
	AntCam::Motif M = AntCam::PhotoOf(Bodies[Pick], Kind);
	if (Cm > 0.f) M.dist = Cm;
	const AntCam::Shot Shot = AntCam::FindShot(Bodies[Pick], M, Solid, Cover);
	bPaused = true;
	bXRay = false;
	CutBeforeRide = CutDepth;
	CutDepth = 0;
	PhotoAnt = LastPhotoAnt = Pick;
	PhotoClear = M.clear;
	PhotoLook = SimSpace::ToUE(Shot.at);
	C->SetMode(EAntCamMode::Fly);
	C->LookFrom(T.TransformPosition(SimSpace::ToUE(Shot.eye)), T.TransformPosition(PhotoLook), Shot.fov);
	UE_LOG(LogTemp, Display, TEXT("Foto %d: Ameise %d, Abstand %.2f cm, Bildwinkel %.0f, Güte %.2f%s"), Kind, Pick, Shot.reach, Shot.fov, Shot.score,
		Shot.score < 0.8f ? TEXT(" (schlecht zu sehen, etwas laufen lassen und noch einmal)") : TEXT(""));
	return true;
}

void AAntTerrarium::StopRide()
{
	if (PhotoAnt >= 0) { PhotoAnt = -1; CutDepth = CutBeforeRide; }
	if (RideAnt < 0) return;
	RideAnt = -1;
	if (WatchWhat != 0) RideBack = 0.f; // der Abstand gilt nur fürs Zuschauen
	WatchWhat = 0;
	CutDepth = CutBeforeRide;
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (RideDark > 0.f && PC && PC->PlayerCameraManager) PC->PlayerCameraManager->StopCameraFade();
	RideDark = RideWait = 0.f;
	if (Sim) Sim->Ride.Reset();
}

bool AAntTerrarium::StartWatch(int32 What)
{
	if (!StartRide(true)) return false; // die Königin hält den Platz, auch wenn die Brut im Bild ist
	WatchWhat = What;
	WatchBrood = -1;
	WatchIdle = 1e6f;
	Sim->Watch.Reset();
	FVector At;
	if (WatchPoint(0.f, At)) return true;
	StopRide();
	return false;
}

bool AAntTerrarium::WatchPoint(float DeltaSeconds, FVector& Out)
{
	const FAntSimState& S = *Sim;
	const auto& Bodies = S.World.Motion.Bodies;
	if (WatchWhat == 1)
	{
		if (RideAnt >= Bodies.Length()) return false;
		Out = SimSpace::ToUE(Bodies[RideAnt].thorax);
		return true;
	}
	const auto& Brood = S.World.Ants.BroodItems;
	const auto& Food = S.World.Motion.Food.Food;
	const auto Lies = [&](int32 k) { return k >= 0 && k < Brood.Length() && Brood[k].stage != AntSim::Brood::None && Brood[k].carrier == 0; };
	const auto Tended = [&](int32 i) {
		const auto Role = Food[i].role;
		return (Role == AntSim::FoodRole::LickBrood || Role == AntSim::FoodRole::FeedLarva) && Lies(Food[i].partner);
	};
	// Bei demselben Stück bleiben, solange sich jemand kümmert, danach noch ein paar Sekunden
	WatchIdle += DeltaSeconds;
	int32 Next = -1;
	for (int32 i = 0; i < Food.Length(); i++)
	{
		if (!Tended(i)) continue;
		if (Food[i].partner == WatchBrood) { WatchIdle = 0.f; Next = -1; break; }
		if (Next < 0) Next = Food[i].partner;
	}
	if (!Lies(WatchBrood) || (WatchIdle > 5.f && Next >= 0))
	{
		if (Next < 0) // gerade pflegt keine: irgendein Stück, das liegt
			for (int32 k = 0; k < Brood.Length() && Next < 0; k++) if (Lies(k)) Next = k;
		if (Next < 0) return false;
		WatchBrood = Next;
		WatchIdle = 0.f;
	}
	const AntSim::GridInfo& g = S.World.Soil.Grid;
	const int3 c = Brood[WatchBrood].cell;
	Out = SimSpace::ToUE(g.origin + float3((float)c.x + 0.5f, (float)c.y + 0.5f, (float)c.z + 0.5f) * g.cell);
	return true;
}

void AAntTerrarium::UpdateRide(float DeltaSeconds)
{
	if (RideAnt < 0) return;
	FAntSimState& S = *Sim;
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	AAntCameraPawn* C = PC ? Cast<AAntCameraPawn>(PC->GetPawn()) : nullptr;
	// Gestorben: auf einer anderen weiterlaufen (keine mehr da: die Steuerung geht zurück zum Terrarium)
	const bool bGone = RideAnt >= S.World.Motion.Bodies.Length() || S.World.Ants.Ants[RideAnt].state == AntSim::AntState::Unborn;
	if (!C || (bGone && !StartRide(false))) { StopRide(); return; }
	// Kommt man aus dem geöffneten Nest, bleibt das Bild kurz schwarz, bis die Erde wieder zu ist, und blendet dann auf
	RideWait = S.MeshWindow ? RideWait + DeltaSeconds : 0.f;
	const float Dark = S.MeshWindow && RideWait < 4.f ? 1.f : FMath::Max(RideDark - DeltaSeconds / 0.35f, 0.f);
	if (Dark > 0.f || RideDark > 0.f)
		if (APlayerCameraManager* M = PC->PlayerCameraManager) M->SetManualCameraFade(Dark, FLinearColor::Black, false);
	RideDark = Dark;
	const AntSim::SoilSystem& Soil = S.World.Soil;
	const AntSim::GridInfo& g = Soil.Grid;
	const auto Solid = [&](const float3& At) {
		const int3 c = g.WorldToCell(At);
		return g.InBounds(c) && Soil.Cells[g.Index(c)] != AntSim::CellType::Air;
	};
	const FTransform& T = GetActorTransform();
	FVector Look;
	if (WatchWhat != 0 && !WatchPoint(DeltaSeconds, Look)) { StopRide(); return; }
	if (WatchWhat != 0)
	{
		const auto& Bodies = S.World.Motion.Bodies;
		const float3 Spot = SimSpace::ToSim(Look);
		const AntCam::Pose W = S.Watch.Step(Spot, RideBack, DeltaSeconds, Bodies, Bodies.Length(), WatchWhat == 1 ? RideAnt : -1, Solid, &S.World.Motion.BroodShape);
		S.Ride.eye = W.pos; S.Ride.bHas = true; // für die Körper-Nähe wie beim Mitlaufen
		C->ShowRide(T.TransformPosition(SimSpace::ToUE(W.pos)),
			T.TransformRotation(FRotationMatrix::MakeFromXZ(SimSpace::ToUE(W.fwd), SimSpace::ToUE(W.up)).ToQuat()).Rotator(), AntSim::math::length(Spot - W.pos) - AntCam::RideFocusCm);
		return;
	}
	// Königin aus Abstand: Ihr Hinterleib ist länger als die Kammer hoch, von hinten sah man nur ihren Rücken oder Beine der anderen
	// (PC-Lauf 4). Die Kamera sucht sich in der Kammer einen Platz mit freiem Blick auf das ganze Tier.
	const bool bWhole = bRideQueen && RideBack >= (bQueenWhole ? 0.30f : 0.35f);
	if (bWhole != bQueenWhole) { bQueenWhole = bWhole; S.Watch.Reset(); S.Ride.Reset(); }
	if (bWhole)
	{
		const auto& Bodies = S.World.Motion.Bodies;
		const auto& Q = Bodies[RideAnt];
		const AntCam::Pose W = S.Watch.Step(AntSim::math::lerp(Q.thorax, Q.gaster, 0.3f), RideBack + 0.45f, DeltaSeconds, Bodies, Bodies.Length(), RideAnt, Solid, &S.World.Motion.BroodShape);
		S.Ride.eye = W.pos; S.Ride.bHas = true; // für die Körper-Nähe wie beim Mitlaufen
		const float3 F = AntCam::Turn(AntCam::Turn(W.fwd, AntSim::math::cross(W.up, W.fwd), -RidePitch * 0.0174533f), W.up, RideYaw * 0.0174533f);
		C->ShowRide(T.TransformPosition(SimSpace::ToUE(W.pos)), T.TransformRotation(FRotationMatrix::MakeFromXZ(SimSpace::ToUE(F), SimSpace::ToUE(W.up)).ToQuat()).Rotator(), RideBack);
		return;
	}
	const AntCam::Pose P = S.Ride.Step(S.World.Motion.Bodies[RideAnt], DeltaSeconds, RideYaw, RidePitch, RideBack, Solid);
	// Läuft sie unter einem Moospolster durch, steckte die Kamera zwischen riesigen Blättchen (PC-Runde 24): Dann steigt sie über
	// das Moos und schaut weiter auf dieselbe Stelle.
	FVector Eye = SimSpace::ToUE(P.pos), Ahead = SimSpace::ToUE(P.fwd);
	const FVector Up = SimSpace::ToUE(P.up);
	const float Want = Habitat && Up.Z > 0.5 ? FMath::Max(Habitat->MossLift(Eye), Habitat->MossLift(Eye + Ahead * 0.25)) : 0.f;
	RideLift += (Want - RideLift) * (1.f - FMath::Exp(-DeltaSeconds / 0.3f));
	if (RideLift > 0.002f)
	{
		const FVector Spot = Eye + Ahead * (0.28 + RideBack); // ihre Fühler
		Eye.Z += RideLift;
		Ahead = (Spot - Eye).GetSafeNormal();
	}
	C->ShowRide(T.TransformPosition(Eye), T.TransformRotation(FRotationMatrix::MakeFromXZ(Ahead, Up).ToQuat()).Rotator(), RideBack);
}

FVector AAntTerrarium::FlyMove(const FVector& From, const FVector& Move) const
{
	if (!Sim || !Sim->bInitialized) return From + Move;
	const AntSim::SoilSystem& Soil = Sim->World.Soil;
	const AntSim::GridInfo g = Soil.Grid;
	const AntSim::CutInfo Cut = CurrentCut();
	const FTransform& T = GetActorTransform();
	// liest die Zellen wie RaycastSoil, ohne auf die Simulation zu warten
	const float3 To = AntCam::Fly(SimSpace::ToSim(T.InverseTransformPosition(From)), SimSpace::ToSim(T.InverseTransformVectorNoScale(Move)), [&](const float3& At) {
		const int3 c = g.WorldToCell(At);
		return g.InBounds(c) && !Cut.IsCut(c, g.size) && Soil.Cells[g.Index(c)] != AntSim::CellType::Air;
	});
	return T.TransformPosition(SimSpace::ToUE(To));
}

void AAntTerrarium::UpdateFocusAnt(const FVector& CamWorld, const FVector& FwdWorld, float FovDeg)
{
	if (!bWantFocus) { FocusAnt = -1; FocusAntDepth = 0.f; return; }
	if ((FocusFrame++ & 3) != 0) return;
	const FTransform& T = GetActorTransform();
	const float3 Cam = SimSpace::ToSim(T.InverseTransformPosition(CamWorld));
	const float3 Fwd = SimSpace::ToSim(T.InverseTransformVectorNoScale(FwdWorld).GetSafeNormal());
	// Verdeckt, wenn die Erde deutlich vor der Ameise liegt. Im Röntgenbild ist die Erde ausgeblendet.
	auto Visible = [&](const float3& P) {
		if (bXRay) return true;
		const FVector To = T.TransformPosition(SimSpace::ToUE(P));
		FVector Hit;
		return !RaycastSoil(CamWorld, To - CamWorld, Hit) || FVector::Dist(CamWorld, Hit) > FVector::Dist(CamWorld, To) - 0.1f;
	};
	float Depth = 0.f;
	const auto& Bodies = Sim->World.Motion.Bodies;
	FocusAnt = AntMacro::PickAnt(Bodies, FMath::Min(Bodies.Length(), Sim->World.Ants.Ants.Length()), Cam, Fwd,
	                             FMath::Tan(FMath::DegreesToRadians(FovDeg * 0.5f)), AntMacro::NoneCm, FocusAnt, Visible, Depth);
	FocusAntDepth = 0.f;
	if (FocusAnt >= 0)
	{
		const AntMacro::Range Sharp = AntMacro::SharpRange(Bodies, FMath::Min(Bodies.Length(), Sim->World.Ants.Ants.Length()), Cam, Fwd,
		                                                   FMath::Tan(FMath::DegreesToRadians(FovDeg * 0.5f)), FocusAnt, Depth, Visible);
		FocusAntDepth = Sharp.Focus();
		FocusNear = Sharp.Near;
		FocusFar = Sharp.Far;
	}

	// Steine und Stämme in ihrer gezeichneten Form: Ihre Zellen liegen einige Millimeter dahinter, ganz nah war der Fels
	// darum unscharf (PC-Runde 24, 50_felsgruppe)
	FocusRockDepth = 0.f;
	const AntSim::GridInfo& G = Sim->World.Soil.Grid;
	for (float D = 0.3f; D < AntMacro::NoneCm && FocusRockDepth <= 0.f && FocusAnt < 0; )
	{
		const float3 U = (Cam + Fwd * D - G.origin) / G.cell;
		float Near = 1.f; // Zellen
		for (const AntSim::DecoBody& Body : Sim->World.Habitat.DecoBodies)
		{
			float Dist = 0.f;
			float3 N;
			if (Body.Distance(U, Dist, N)) Near = FMath::Min(Near, Dist);
		}
		if (Near < 0.1f) FocusRockDepth = D;
		D += FMath::Max(Near * 0.7f, 0.1f) * G.cell;
	}
}

bool AAntTerrarium::FrontAnt(FVector& OutWorld) const
{
	if (!Sim) return false;
	const auto& Bodies = Sim->World.Motion.Bodies;
	int32 Best = -1;
	for (int32 i = 0; i < Bodies.Length(); i++)
		if (Bodies[i].init && Bodies[i].thorax.y < Sim->World.Soil.SoilTop - 0.5f && (Best < 0 || Bodies[i].thorax.z < Bodies[Best].thorax.z)) Best = i;
	if (Best < 0) return false;
	OutWorld = GetActorTransform().TransformPosition(SimSpace::ToUE(Bodies[Best].thorax));
	return true;
}

void AAntTerrarium::DrawPheromones()
{
	// Der Duft-Scan über alle Zellen ist teuer, darum nur alle 10 Bilder neu.
	if (PheromoneFrame-- > 0) return;
	PheromoneFrame = 10;
	FAntSimState& S = *Sim;
	AntSim::AntSystem& Colony = S.World.Ants;
	const AntSim::GridInfo g = S.World.Soil.Grid;
	const AntSim::CutInfo cut = CurrentCut();

	static TArray<FTransform> Tr, Dg, Fd;
	Tr.Reset(); Dg.Reset(); Fd.Reset();
	const int MaxMarks = 60000;
	// Trägerinnen laufen draußen weit umher: ihr Weg-Duft deckte schwach fast den ganzen Boden zu und verbarg die Futterspuren
	constexpr float TrailOutside = 1.f, FoodFrom = 0.5f;
	for (int i = 0; i < Colony.DigPher.Length(); i++)
	{
		float t = Colony.TrailPher[i], d = Colony.DigPher[i];
		if (t < 0.05f && d < 0.05f) continue;
		int3 p = g.Coord(i);
		if (cut.IsCut(p, g.size)) continue;
		if (t < TrailOutside && p.y >= S.World.Soil.InitialHeight[p.x + g.size.x * p.z] - 1) t = 0.f;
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
		if (f < FoodFrom) continue;
		int3 p(col % g.size.x, amath::clamp(S.World.Soil.HeightMap[col], 0, g.size.y - 1), col / g.size.x);
		float s = g.cell * amath::clamp(0.25f + 0.2f * f, 0.25f, 0.8f);
		Fd.Add(FTransform(FQuat::Identity, SimSpace::ToUE(g.Center(p)), FVector(s / BasicSize)));
	}
	SetInstances(TrailMarks, Tr);
	SetInstances(DigMarks, Dg);
	SetInstances(FoodMarks, Fd);
}

// ---------------------------------------------------------------- Aktionen

void AAntTerrarium::Restart()
{
	KeepBeforeLeaving(600.0, false);
	InitSimulation();
}

// ---------------------------------------------------------------- Spielstand

TSharedPtr<FAntSaveJob> AAntTerrarium::NewSaveJob()
{
	if (ColonyId.IsEmpty()) ColonyId = AntSave::NewId();
	TSharedPtr<FAntSaveJob> Job = MakeShared<FAntSaveJob>();
	Job->Id = ColonyId;
	Job->SimSeconds = Sim->World.SimulatedSeconds();
	return Job;
}

void AAntTerrarium::WriteSave(TSharedPtr<FAntSaveJob> Job)
{
	if (SaveTask.IsValid()) SaveTask.Wait(); // nie zwei zugleich
	FinishSave();
	auto Add = [&Job](const FString& Key, const FString& Value) { Job->Snap.Info.extra.push_back({ TCHAR_TO_UTF8(*Key), TCHAR_TO_UTF8(*Value) }); };
	Add(TEXT("zeit"), LexToString(FDateTime::UtcNow().GetTicks()));
	Add(TEXT("tempo"), FString::SanitizeFloat(TimeScale));
	for (const TPair<FString, FString>& KV : SettingOverrides) Add(TEXT("set.") + KV.Key, KV.Value);
	WriteJob = Job;
	SaveTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Job]() { Job->Run(); }, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void AAntTerrarium::FinishSave()
{
	if (!WriteJob || !SaveTask.IsCompleted()) return;
	if (!WriteJob->bOk) bSaveFailed = true; // auch die Kolonie vor einem Neustart: sonst ginge ihr Ende unbemerkt verloren
	else if (WriteJob->Id == ColonyId)
	{
		bSaveFailed = false;
		SavedSimSeconds = WriteJob->SimSeconds;
		SavedAt = FPlatformTime::Seconds();
		UE_LOG(LogTemp, Display, TEXT("[AntsEverywhere] Spielstand %s gespeichert in %s"), *WriteJob->Id, *AntSave::Folder());
	}
	WriteJob.Reset();
	SaveTask = UE::Tasks::FTask();
}

void AAntTerrarium::SaveColony(bool bWait)
{
	if (!Sim || !Sim->bInitialized) return;
	WaitForSim();
	CaptureJob.Reset(); // diese Aufnahme ist neuer
	TSharedPtr<FAntSaveJob> Job = NewSaveJob();
	Job->Snap.Capture(Sim->World);
	bKeepColony = true;
	AutoSaveClock = 0.0;
	WriteSave(Job);
	if (!bWait) return;
	SaveTask.Wait();
	FinishSave();
}

bool AAntTerrarium::KeepBeforeLeaving(double MinSimSeconds, bool bWait)
{
	if (!bKeepColony || !Sim || !Sim->bInitialized) return true;
	if (ColonyId.IsEmpty() && SimulatedSeconds() < MinSimSeconds) return true;
	SaveColony(bWait);
	return !bWait || !bSaveFailed;
}

int32 AAntTerrarium::LoadColony(const FString& Id)
{
	// Lässt sich die laufende nicht speichern, bleibt sie da: Laden würde sie sonst löschen
	if (Id != ColonyId && !KeepBeforeLeaving(600.0, true)) return AntSave::CannotKeep;
	WaitForSim();
	if (SaveTask.IsValid()) SaveTask.Wait();
	FinishSave();

	// In einen neuen Zustand laden: Klappt es nicht, läuft die bisherige Kolonie weiter
	FAntSimState* New = nullptr;
	AntSim::SaveInfo Info;
	std::string Note;
	const int32 Error = AntSave::Read(Id, [&New, &Info, &Note](const uint8* Data, int64 Size)
	{
		delete New;
		New = new FAntSimState();
		Info = AntSim::SaveInfo();
		Note.clear();
		AntSim::SaveGame::ReadInfo(Data, (size_t)Size, Info);
		return AntSim::SaveGame::Load(Data, (size_t)Size, New->World, &New->Soil, &New->Ants, &New->Motion, &Note);
	});
	if (Error != AntSim::SaveError::None)
	{
		delete New;
		UE_LOG(LogTemp, Warning, TEXT("[AntsEverywhere] Spielstand %s nicht geladen (Fehler %d)"), *Id, Error);
		return Error;
	}
	if (!Note.empty()) { UE_LOG(LogTemp, Display, TEXT("[AntsEverywhere] Spielstand %s aus einer anderen Version:\n%s"), *Id, UTF8_TO_TCHAR(Note.c_str())); }

	FreeSim();
	if (Habitat) Habitat->ResetLayout();
	Sim = New;

	// Bedienfeld auf diese Kolonie stellen
	const AntSim::AntSettings& A = Sim->Ants;
	AntCount = A.antCount;
	bColonyGrows = A.colonyGrows;
	NestStart = A.nestStart == AntSim::NestStart::Zufaellig ? EAntNestStart::Zufaellig : EAntNestStart::Vorne;
	bColonyCanDie = A.year.colonyCanDie;
	bRoundGlass = Sim->Soil.roundGlass;
	bFoundingStart = false; // gilt nur für den nächsten Neustart
	SettingOverrides.Reset();
	for (const auto& E : Info.extra)
	{
		const FString Key = UTF8_TO_TCHAR(E.first.c_str());
		if (Key.StartsWith(TEXT("set."))) SettingOverrides.Add(Key.Mid(4), UTF8_TO_TCHAR(E.second.c_str()));
	}
	TimeScale = FMath::Max(0.f, FCString::Atof(UTF8_TO_TCHAR(Info.Extra("tempo", "1").c_str())));
	bPaused = false;

	ColonyId = Id;
	SavedSimSeconds = SimulatedSeconds();
	SavedAt = 0.0;
	bKeepColony = true;
	LoadCount++;
	ShowSimulation();
	return Error;
}

FString AAntTerrarium::SaveText() const
{
	if (bSaveFailed) return AE_STR("Speichern hat nicht geklappt. Ist die Festplatte voll?", "Saving failed. Is the disk full?");
	if (WriteJob || bSaveNow) return AE_STR("Speichert ...", "Saving ...");
	if (SavedAt <= 0.0) return bKeepColony ? AE_STR("Speichert von selbst, auch beim Beenden.", "Saves automatically, also when you quit.") : AE_STR("Noch nicht gespeichert.", "Not saved yet.");
	const int32 Minutes = FMath::FloorToInt((FPlatformTime::Seconds() - SavedAt) / 60.0);
	return Minutes < 1 ? FString(AE_STR("Gerade gespeichert.", "Just saved.")) : AE_FMT("Zuletzt gespeichert vor %d min.", "Last saved %d min ago.", Minutes);
}

void AAntTerrarium::WaterCenter()
{
	if (!Sim) return;
	WaitForSim();
	const AntSim::GridInfo g = Sim->World.Soil.Grid;
	Sim->World.Soil.WaterAt(g.WallHi(0) / 2, g.size.z / 2, 40, 0.7f);
	if (g.Connected()) Sim->World.Soil.WaterAt((g.gapHi + g.size.x) / 2, g.size.z / 2, 40, 0.7f);
}

bool AAntTerrarium::KeeperAction(const FString& Action, float Value, FString& OutMessage)
{
	if (!Sim || !Habitat) { OutMessage = AE_STR("Kein Terrarium aktiv.", "No active terrarium."); return false; }
	WaitForSim();
	if (!Sim->World.Habitat.On && Action.Equals(TEXT("heizen"), ESearchCase::IgnoreCase))
	{
		FString Err;
		if (!ApplySimSetting(TEXT("tempMean"), FString::SanitizeFloat(FMath::Clamp(Value, 0.f, 40.f)), Err))
		{
			OutMessage = Err;
			return false;
		}
	}
	bool bOk = true;
	OutMessage = Habitat->Keeper(Sim->World, Action, Value, bOk);
	if (bOk) UAntSound::Action(Action, Value);
	return bOk;
}

void AAntTerrarium::DryOut()
{
	WaitForSim();
	if (Sim) Sim->World.Soil.DryOut();
}

bool AAntTerrarium::RaycastSoil(const FVector& Origin, const FVector& Dir, FVector& OutHit) const
{
	if (!Sim) return false;
	const AntSim::SoilSystem& Soil = Sim->World.Soil;
	const AntSim::GridInfo g = Soil.Grid;
	const AntSim::CutInfo cut = CurrentCut();
	const FTransform& T = GetActorTransform();
	float3 o = SimSpace::ToSim(T.InverseTransformPosition(Origin));
	float3 d = SimSpace::ToSim(T.InverseTransformVectorNoScale(Dir).GetSafeNormal());
	const float step = g.cell * 0.25f;
	// Nur das Stück des Strahls ablaufen, das im Erdblock liegt (früher bis zu 20000 Schritte durch die Luft).
	// Liest die Zellen ohne auf die Simulation zu warten: ein Bild alter Stand reicht für Schärfe und Gießen.
	float t0 = 0.f, t1 = 500.f;
	{
		const float3 lo = g.origin, hi = g.origin + float3(g.size) * g.cell;
		const float ov[3] = { o.x, o.y, o.z }, dv[3] = { d.x, d.y, d.z }, lv[3] = { lo.x, lo.y, lo.z }, hv[3] = { hi.x, hi.y, hi.z };
		for (int a = 0; a < 3; a++)
		{
			if (FMath::Abs(dv[a]) < 1e-6f) { if (ov[a] < lv[a] || ov[a] > hv[a]) return false; continue; }
			float ta = (lv[a] - ov[a]) / dv[a], tb = (hv[a] - ov[a]) / dv[a];
			if (ta > tb) Swap(ta, tb);
			t0 = FMath::Max(t0, ta); t1 = FMath::Min(t1, tb);
		}
		if (t0 > t1) return false;
	}
	for (float t = t0; t <= t1 + step; t += step)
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
	if (!Sim) return false;
	WaitForSim();
	if (!RaycastSoil(Origin, Dir, Hit)) return false;
	const AntSim::GridInfo g = Sim->World.Soil.Grid;
	int3 c = g.WorldToCell(SimSpace::ToSim(GetActorTransform().InverseTransformPosition(Hit)));
	Sim->World.Soil.WaterAt(c.x, c.z, 14, 0.6f);
	return true;
}

// ---------------------------------------------------------------- Anzeige

double AAntTerrarium::SimulatedSeconds() const { return Sim ? Sim->World.SimulatedSeconds() : 0.0; }
uint32 AAntTerrarium::SeedUsed() const { return Sim ? Sim->World.Seed : 0; }

int32 AAntTerrarium::BlockCells(int32 Which, int32& OutX0) const
{
	const AntSim::GridInfo& g = Sim->World.Soil.Grid;
	OutX0 = Which == 1 && g.Connected() ? g.gapHi : 0;
	return (Which == 0 || !g.Connected() ? g.WallHi(0) : g.size.x) - OutX0;
}

FVector AAntTerrarium::BlockSize(int32 Which) const
{
	if (!Sim) return FVector(12, 20, 18);
	const AntSim::SoilSettings& s = Sim->Soil;
	int32 X0 = 0;
	const int32 Cells = BlockCells(Which, X0);
	return SimSpace::ToUE(float3(Cells * s.cellSize, s.sizeY * s.cellSize, Sim->World.Soil.Grid.size.z * s.cellSize)); // rund ist tiefer
}

float AAntTerrarium::GroundHeight() const { return Sim ? Sim->Soil.soilHeight * Sim->Soil.cellSize : 14.f; }

FVector AAntTerrarium::BlockCenter(int32 Which) const
{
	const FVector Size = BlockSize(Which);
	float Side = 0.f; // seitlich (Sim x = Unreal Y): das erste Terrarium steht in der Mitte
	if (Sim)
	{
		int32 X0 = 0;
		const int32 Cells = BlockCells(Which, X0);
		const AntSim::GridInfo& g = Sim->World.Soil.Grid;
		Side = g.origin.x + (X0 + Cells * 0.5f) * g.cell;
	}
	return GetActorTransform().TransformPosition(FVector(0, Side, Size.Z * 0.5f));
}

float AAntTerrarium::TableTopWorldZ() const
{
	return Table ? (float)Table->Bounds.GetBox().Max.Z + GroundDrop : (float)GetActorLocation().Z;
}

float AAntTerrarium::SoilTopWorldZ() const
{
	if (!Sim) return GetActorLocation().Z;
	return GetActorLocation().Z + Sim->World.Soil.SoilTop * Sim->Soil.cellSize;
}

FString AAntTerrarium::BuildStatusText() const
{
	if (!Sim) return FString();
	// Sim zeigt auf nicht-konstante Daten; die Kern-Methoden (AverageMoisture, ActiveAnts …) sind nicht const
	AntSim::AntSystem& C = Sim->World.Ants;
	AntSim::SoilSystem& Soil = Sim->World.Soil;
	const int32 Total = C.Ants.Length() - 1;
	const int32 Active = C.ActiveAnts();
	const FString Beyond = IsConnected() ? AE_FMT("\nim zweiten Terrarium oder im Schlauch: %d", "\nin the second terrarium or the tube: %d", Sim->World.AntsBeyond()) : FString();
	FString Line1 = Active < Total ? AE_FMT("Ameisen: %d von %d geschlüpft", "Ants: %d of %d emerged", Active, Total)
	                               : AE_FMT("Ameisen: %d", "Ants: %d", Total);
	return Line1 + Beyond + AE_FMT("\nKörner gegraben: %d   abgelegt: %d\nEinstürze: %d   Boden-Feuchte Ø: %.0f%%\nNest fertig: %.0f%%   Kammern: %d\nSimulierte Zeit: %s   Nest-Nummer: %u\nRechenzeit: %.1f ms   Tempo: %.0f×", "\nGrains dug: %d   dropped: %d\nCollapses: %d   average soil moisture: %.0f%%\nNest complete: %.0f%%   chambers: %d\nSimulated time: %s   nest number: %u\nCompute time: %.1f ms   speed: %.0f×",
		C.Stats[AntSim::AntStat::Dug], C.Stats[AntSim::AntStat::Dropped],
		Soil.Stats[AntSim::SoilStat::Collapses], Soil.AverageMoisture() * 100.f,
		C.NestProgress() * 100.f, C.Stats[AntSim::AntStat::Chambers],
		*FTimespan::FromSeconds(SimulatedSeconds()).ToString(AE_STR("%d T %h:%m:%s", "%d d %h:%m:%s")), SeedUsed(),
		SimMilliseconds, EffectiveSpeed);
}

FString AAntTerrarium::BuildColonyText() const
{
	if (!Sim) return FString();
	const auto& St = Sim->World.Ants.Stats;
	using AntSim::AntStat;
	return AE_FMT("Königin 1   Brut: %d Eier, %d Larven, %d Puppen\nArbeiterinnen: %d Jungtiere, %d Ammen, %d Innendienst, %d Außendienst\ngerade: ruhen %d   graben %d   tragen %d   draußen %d   eingeschlossen %d\nFutter: satt %d %%   hungrig %d   kennen Futterstelle %d", "Queen 1   Brood: %d eggs, %d larvae, %d pupae\nWorkers: %d callows, %d nurses, %d nest workers, %d foragers\nright now: resting %d   digging %d   carrying %d   outside %d   trapped %d\nFood: fed %d %%   hungry %d   know the feeding site %d",
		St[AntStat::Eggs], St[AntStat::Larvae], St[AntStat::Pupae],
		St[AntStat::Callows], St[AntStat::Nurses], St[AntStat::NestWorkers], St[AntStat::Foragers],
		St[AntStat::Resting], St[AntStat::Digging], St[AntStat::Carrying], St[AntStat::Outside], St[AntStat::Trapped],
		St[AntStat::Satiety], St[AntStat::Hungry], St[AntStat::KnowFood]);
}

FString AAntTerrarium::ForagerText(int32 Top) const
{
	WaitForSim();
	return Sim ? FString(UTF8_TO_TCHAR(AntSim::ForagerListText(Sim->World, Top).c_str())) : FString();
}

void AAntTerrarium::CacheTexts()
{
	if (!Sim) return;
	CachedStatus = BuildStatusText();
	CachedColony = BuildColonyText();
}
