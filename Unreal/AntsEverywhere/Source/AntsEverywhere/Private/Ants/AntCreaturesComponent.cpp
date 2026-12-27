#include "Ants/AntCreaturesComponent.h"
#include "SimSpace.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "HAL/PlatformTime.h"
#include "HAL/IConsoleManager.h"

#include "Core/AntMeshKit.h"
#include "Core/AntPose.h"
#include "antsim/SimWorld.h"
#include "antsim/AntRig.h"
#include "antsim/AntMotion.h"

namespace
{
	const TCHAR* AntMaterialFolder = TEXT("/Game/AntsEverywhere/Materialien");

	/// Lage wie SimSpace::TRS, aber als Quaternion (genauer als über Rotator).
	FTransform AC_ToTransform(const AntVis::Inst& I)
	{
		const FVector F = SimSpace::ToUE(I.fwd), U = SimSpace::ToUE(I.up);
		const FQuat Q = FRotationMatrix::MakeFromXZ(F.IsNearlyZero() ? FVector::ForwardVector : F, U.IsNearlyZero() ? FVector::UpVector : U).ToQuat();
		// Mesh-Achsen (x Seite, y oben, z vorne) liegen im Unreal-Mesh als (X vorne, Y Seite, Z oben)
		return FTransform(Q, SimSpace::ToUE(I.pos), FVector(I.scale.z, I.scale.x, I.scale.y));
	}

	/// Versteckte Instanz (statt Löschen: die Anzahl der Instanzen bleibt stabil, kein Neuaufbau je Bild).
	const FTransform AC_Hidden(FQuat::Identity, FVector(0.0, 0.0, -100000.0), FVector(1e-4));

	UStaticMesh* AC_BuildMesh(UObject* Outer, const AntVis::MeshData& Md, const FName Name, bool bFlip)
	{
		FMeshDescription Desc;
		FStaticMeshAttributes Attr(Desc);
		Attr.Register();
		TVertexAttributesRef<FVector3f> Pos = Attr.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Nrm = Attr.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tan = Attr.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Sign = Attr.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attr.GetVertexInstanceUVs();
		TVertexInstanceAttributesRef<FVector4f> Col = Attr.GetVertexInstanceColors();
		UVs.SetNumChannels(1);

		const int32 NV = Md.Vertices();
		const int32 NT = Md.Triangles();
		Desc.ReserveNewVertices(NV);
		Desc.ReserveNewVertexInstances(NV);
		Desc.ReserveNewTriangles(NT);
		Desc.ReserveNewEdges(NT * 3);

		const FPolygonGroupID Group = Desc.CreatePolygonGroup();
		Attr.GetPolygonGroupMaterialSlotNames()[Group] = FName(TEXT("Material"));

		TArray<FVertexInstanceID> Inst;
		Inst.SetNumUninitialized(NV);
		for (int32 i = 0; i < NV; i++)
		{
			const FVertexID V = Desc.CreateVertex();
			Pos[V] = SimSpace::ToUEf(Md.pos[i]);
			const FVertexInstanceID I = Desc.CreateVertexInstance(V);
			Nrm[I] = SimSpace::ToUEf(Md.nrm[i]);
			Tan[I] = SimSpace::ToUEf(AntSim::float3(Md.tan[i].x, Md.tan[i].y, Md.tan[i].z));
			Sign[I] = Md.tan[i].w;
			UVs.Set(I, 0, FVector2f(Md.uv[i].x, Md.uv[i].y));
			Col[I] = FVector4f(Md.col[i].x, Md.col[i].y, Md.col[i].z, Md.col[i].w);
			Inst[i] = I;
		}
		for (int32 t = 0; t < NT; t++)
		{
			FVertexInstanceID Tri[3] = { Inst[Md.idx[t * 3]], Inst[Md.idx[t * 3 + 1]], Inst[Md.idx[t * 3 + 2]] };
			if (bFlip) Swap(Tri[1], Tri[2]);
			Desc.CreateTriangle(Group, MakeArrayView(Tri, 3));
		}

		UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer, Name, RF_Transient);
		// Der dritte Name im Konstruktor existiert nur im Editor, das Feld selbst auch in der .exe
		FStaticMaterial Slot(nullptr, FName(TEXT("Material")));
		Slot.ImportedMaterialSlotName = FName(TEXT("Material"));
		Slot.UVChannelData = FMeshUVChannelInfo(1.f); // sonst meldet die .exe beim Start einen Fehler (Textur-Streaming, UVChannelData.bInitialized)
		Mesh->GetStaticMaterials().Add(Slot);
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bBuildSimpleCollision = false;
		Params.bFastBuild = true;
		Params.bCommitMeshDescription = false;
		Params.bMarkPackageDirty = false;
		TArray<const FMeshDescription*> Descs;
		Descs.Add(&Desc);
		Mesh->BuildFromMeshDescriptions(Descs, Params);
		return Mesh;
	}
}

UAntCreaturesComponent::UAntCreaturesComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Movable);
}

struct UAntCreaturesComponent::FSlotMemories
{
	AntVis::SlotMemory Slots[(int32)AntVis::Part::Count];
	std::vector<int> Was; // Zwischenspeicher je Teil
	AntVis::WholeMemory Whole; // ganze Ameisen über alle Schritt-Formen hinweg
	TArray<FTransform> WholeXf, WholeLast; // ihre Lagen in diesem und im letzten Bild (ohne den Versatz der Komponente)
};

void UAntCreaturesComponent::OnRegister()
{
	Super::OnRegister();
	if (!Frame) Frame = new AntVis::PoseFrame();
}

void UAntCreaturesComponent::BeginDestroy()
{
	delete Frame;
	Frame = nullptr;
	delete Memory;
	Memory = nullptr;
	Super::BeginDestroy();
}

void UAntCreaturesComponent::LoadMaterials()
{
	auto Load = [](TObjectPtr<UMaterialInterface>& Slot, const TCHAR* Name, const TCHAR* Fallback)
	{
		if (Slot) return;
		for (const TCHAR* N : { Name, Fallback })
		{
			if (!N) continue;
			const FString Path = FString::Printf(TEXT("%s/%s.%s"), AntMaterialFolder, N, N);
			Slot = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Slot) return;
		}
		UE_LOG(LogTemp, Warning, TEXT("[AntsEverywhere] Ameisen-Material %s fehlt (Aufbau-Skript noch nicht gelaufen?)"), Name);
	};
	Load(CuticleMaterial, TEXT("M_AmeisePanzer"), TEXT("M_Ameise"));
	Load(FarMaterial, TEXT("M_AmeiseFern"), TEXT("M_AmeisePanzer"));
	Load(BroodMaterial, TEXT("M_AmeiseBrut"), TEXT("M_Brut"));
	Load(HoneyMaterial, TEXT("M_AmeiseHonig"), TEXT("M_Honig"));
	Load(GrainMaterial, TEXT("M_AmeiseKruemel"), TEXT("M_Korn"));
	Load(WingMaterial, TEXT("M_AmeiseFluegel"), nullptr);
}

void UAntCreaturesComponent::EnsureBuilt()
{
	const int32 Count = (int32)AntVis::Part::Count;
	if (PartComponents.Num() == Count && bBuiltFlipped == bFlipWinding) return;

	for (UInstancedStaticMeshComponent* C : PartComponents)
		if (C) C->DestroyComponent();
	PartComponents.Reset();
	PartMeshes.Reset();
	PartStates.Reset();
	delete Memory;
	Memory = nullptr;
	LoadMaterials();
	// Röntgen-Ansicht schaltet über den Parameter "Roentgen" (Ameisen weiß, Brut rosa); dafür eigene Instanzen
	CuticleInstance = CuticleMaterial ? UMaterialInstanceDynamic::Create(CuticleMaterial, this) : nullptr;
	FarInstance = FarMaterial ? UMaterialInstanceDynamic::Create(FarMaterial, this) : nullptr;
	PixelApplied = 0.f;
	BroodInstance = BroodMaterial ? UMaterialInstanceDynamic::Create(BroodMaterial, this) : nullptr;
	WingInstance = WingMaterial ? UMaterialInstanceDynamic::Create(WingMaterial, this) : nullptr;
	bXRayApplied = !bXRay;

	AActor* Owner = GetOwner();
	for (int32 p = 0; p < Count; p++)
	{
		const AntVis::Part Part = (AntVis::Part)p;
		const AntVis::MeshData Md = AntVis::BuildPart(Part, 0);
		const FString Name = FString::Printf(TEXT("Ameisen_%s"), ANSI_TO_TCHAR(AntVis::PartName(Part)));
		UStaticMesh* Mesh = AC_BuildMesh(this, Md, FName(*(Name + TEXT("_Mesh"))), bFlipWinding);
		PartMeshes.Add(Mesh);

		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Owner ? (UObject*)Owner : (UObject*)this, FName(*Name), RF_Transient);
		C->SetupAttachment(this);
		C->SetStaticMesh(Mesh);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		// keine Schatten für Teile, deren Schatten man nicht sieht (unter Kopf/Körper oder flach am Boden):
		// spart je Schatten-Kaskade einen Zeichenaufruf
		const bool bNoShadow = Part == AntVis::Part::Honey || Part == AntVis::Part::Wings || Part == AntVis::Part::FlyWing
			|| Part == AntVis::Part::MandibleL || Part == AntVis::Part::MandibleR || Part == AntVis::Part::MandibleScanL || Part == AntVis::Part::MandibleScanR || Part == AntVis::Part::Petiole
			|| Part == AntVis::Part::Feces || Part == AntVis::Part::Mold || Part == AntVis::Part::Tiny;
		C->SetCastShadow(bCastShadows && !bNoShadow);
		// Der kurze Schatten aus dem fertigen Bild (contact_shadow_length der Sonne) kennt die Dicke der Teile nicht: der Fühlerschaft warf dicht
		// über dem Kopf schwarze, zackige Flecken. Nur die Beine behalten ihn, damit die Füße auf der Erde stehen
		C->bCastContactShadow = Part == AntVis::Part::Tibia || Part == AntVis::Part::Tarsus
			|| (AntVis::IsWholeAnt(Part) && Part != AntVis::Part::Tiny); // ab 14 cm sieht man die Flecken nicht, ohne ihn schwebt das ganze Tier
		C->NumCustomDataFloats = 4;
		UMaterialInterface* Mat = nullptr;
		switch (AntVis::MaterialGroup(Part))
		{
			case 0: Mat = AntVis::IsWholeAnt(Part) && FarInstance ? (UMaterialInterface*)FarInstance.Get() : CuticleInstance ? (UMaterialInterface*)CuticleInstance.Get() : CuticleMaterial.Get(); break;
			case 1: Mat = BroodInstance ? (UMaterialInterface*)BroodInstance.Get() : BroodMaterial.Get(); break;
			case 2: Mat = HoneyMaterial; break;
			case 4: Mat = WingInstance ? (UMaterialInterface*)WingInstance.Get() : (WingMaterial ? WingMaterial.Get() : CuticleMaterial.Get()); break;
			default: Mat = GrainMaterial; break;
		}
		if (Mat) C->SetMaterial(0, Mat);
		C->RegisterComponent();
		PartComponents.Add(C);
		PartStates.AddDefaulted();
	}
	RaysApplied = 2; // neue Teile sind für Strahlen sichtbar
	bBuiltFlipped = bFlipWinding;
}

UStaticMesh* UAntCreaturesComponent::BuildMesh(UObject* Outer, const AntVis::MeshData& Md, const FName Name, bool bFlip)
{
	return AC_BuildMesh(Outer, Md, Name, bFlip);
}

void UAntCreaturesComponent::ShowFrame(const AntVis::PoseFrame& In)
{
	EnsureBuilt();
	if (!Frame) return;
	for (int32 p = 0; p < PartComponents.Num(); p++)
	{
		Frame->list[p] = In.list[p];
	}
	UpdateParts();
}

void UAntCreaturesComponent::HideAll()
{
	if (Frame) Frame->Clear();
	UpdateParts();
}

static TAutoConsoleVariable<int32> CVarAntVektoren(TEXT("ant.vektoren"), 1,
	TEXT("1 = Bewegung der Ameisen sicher an die Kantenglättung melden (keine durchsichtigen Läuferinnen), 0 = alter Weg zum Vergleich"));

void UAntCreaturesComponent::UpdateParts()
{
	if (!Frame) return;
	if (!Memory) Memory = new FSlotMemories();
	Memory->Whole.Match(*Frame);
	Memory->WholeXf.SetNum(Memory->Whole.Count(), EAllowShrinking::No);
	for (int32 p = 0; p < PartComponents.Num(); p++) UpdatePart(p);
	Swap(Memory->WholeXf, Memory->WholeLast);
}

void UAntCreaturesComponent::UpdatePart(int32 PartIndex)
{
	UInstancedStaticMeshComponent* C = PartComponents[PartIndex];
	FPartState& St = PartStates[PartIndex];
	if (!C || !Frame) return;
	const std::vector<AntVis::Inst>& L = Frame->list[PartIndex];
	const int32 Need = (int32)L.size();

	// Leere Teile ausblenden: eine Komponente mit versteckten Instanzen kostet sonst je Bild Zeichenaufrufe
	// (Bild und jede Schatten-Kaskade) und Hochladen der Lagen. Erst nach 30 leeren Bildern, damit kurz
	// verschwindende Teile (getragene Krümel) nicht ständig den Render-Zustand neu aufbauen.
	if (Need == 0)
	{
		// Schritt-Formen erst nach 300 Bildern: laufen nur wenige, ist eine Form oft kurz leer, und frisch eingeblendet
		// fehlen ihr im ersten Bild die Bewegungsvektoren
		if (++St.EmptyFrames >= (AntVis::IsWholeAnt((AntVis::Part)PartIndex) ? 300 : 30))
		{
			if (C->IsVisible())
			{
				C->SetVisibility(false);
				if (Memory) Memory->Slots[PartIndex].Reset(); // beim Wiedereinblenden keine alten Vorgänger-Lagen
			}
			return; // St.Used bleibt: beim Wiedereinblenden werden die alten Instanzen versteckt
		}
	}
	else
	{
		St.EmptyFrames = 0;
		if (!C->IsVisible()) C->SetVisibility(true);
	}

	// Wachsen in Stufen (×1,5), damit nicht jedes Bild Instanzen angelegt werden
	if (Need > St.Capacity)
	{
		const int32 NewCap = FMath::Max(Need, FMath::Max(16, St.Capacity * 3 / 2));
		TArray<FTransform> Add;
		Add.Init(AC_Hidden, NewCap - St.Capacity);
		C->AddInstances(Add, false);
		// Bewegungsvektoren je Instanz (sonst zieht TSR/TAA bewegte Ameisen halb durchsichtig nach): erst NACH
		// AddInstances einschalten, AddInstances füllt die Vorgänger-Lagen nicht (UE-356699)
		C->SetHasPerInstancePrevTransforms(true);
		St.Custom.SetNumZeroed(NewCap * 4);
		St.LastXf.SetNum(NewCap);
		for (int32 i = St.Capacity; i < NewCap; i++) St.LastXf[i] = AC_Hidden;
		for (int32 i = St.Capacity; i < NewCap; i++) St.Custom[i * 4] = -1.f; // erzwingt erstes Setzen
		St.Capacity = NewCap;
	}
	const int32 Touch = FMath::Max(Need, St.Used);
	if (Touch == 0) return;

	Scratch.SetNumUninitialized(Touch, EAllowShrinking::No);
	PrevScratch.SetNumUninitialized(Touch, EAllowShrinking::No);
	const bool bWhole = AntVis::IsWholeAnt((AntVis::Part)PartIndex);
	if (!bWhole) Memory->Slots[PartIndex].Match(L, Memory->Was);
	// Unreal schreibt Bewegungsvektoren vermutlich nur für Komponenten, die sich selbst bewegt haben (PC-Runde 17: Läuferinnen
	// lösten sich in Flecken auf, durch die man die Erde sah). Darum springt die Komponente jedes Bild 0,02 mm hin und her, und
	// die Instanzen gleichen das genau aus: Die Lage am Schirm bleibt gleich. LastXf gilt immer zur Komponenten-Lage seines Bildes.
	const FVector OldNudge = C->GetRelativeLocation();
	St.bNudge = CVarAntVektoren.GetValueOnGameThread() != 0 && !St.bNudge;
	const FVector Nudge(0.0, 0.0, St.bNudge ? 0.002 : 0.0);
	if (!C->GetRelativeLocation().Equals(Nudge, 0.0001)) C->SetRelativeLocation(Nudge);
	for (int32 i = 0; i < Need; i++)
	{
		const AntVis::Inst& I = L[i];
		Scratch[i] = AC_ToTransform(I);
		if (bWhole)
		{
			// Schritt-Form gewechselt: die alte Lage steht bei einer anderen Komponente. Darum ohne deren Versatz gemerkt
			// und auf die alte Lage DIESER Komponente umgerechnet.
			const int32 WasWhole = Memory->Whole.WasAt((AntVis::Part)PartIndex, i);
			Memory->WholeXf[Memory->Whole.Index((AntVis::Part)PartIndex, i)] = Scratch[i];
			PrevScratch[i] = WasWhole >= 0 ? Memory->WholeLast[WasWhole] : Scratch[i];
			PrevScratch[i].AddToTranslation(-OldNudge);
		}
		Scratch[i].AddToTranslation(-Nudge);
		// Vorgänger-Lage: wo dasselbe Ding (Schlüssel) im letzten Bild war, auch wenn es seinen Platz gewechselt hat;
		// neu aufgetaucht: ruhend (kein falscher Schweif)
		if (!bWhole)
		{
			const int32 Was = Memory->Was[i];
			PrevScratch[i] = Was >= 0 ? St.LastXf[Was] : Scratch[i]; // (neu: 0,02 mm Versatz, unsichtbar)
		}
		// Instanz-Daten nur schicken, wenn sie sich spürbar geändert haben
		float* Last = &St.Custom[i * 4];
		const float D[4] = { I.data.x, I.data.y, I.data.z, I.data.w };
		if (FMath::Abs(Last[0] - D[0]) > 0.004f || FMath::Abs(Last[1] - D[1]) > 0.004f || Last[2] != D[2] || Last[3] != D[3])
		{
			Last[0] = D[0]; Last[1] = D[1]; Last[2] = D[2]; Last[3] = D[3];
			C->SetCustomData(i, MakeArrayView(D, 4), false);
		}
	}
	for (int32 i = Need; i < Touch; i++) { Scratch[i] = AC_Hidden; PrevScratch[i] = AC_Hidden; }
	// für das nächste Bild merken
	for (int32 i = 0; i < Need; i++) St.LastXf[i] = Scratch[i];
	// mit Vorgänger-Lagen: Unreal kennt so die Bewegung je Instanz (TSR ohne halb durchsichtige Schlieren)
	C->BatchUpdateInstancesTransforms(0, Scratch, PrevScratch, false, true, true);
	St.Used = Need;
}

static TAutoConsoleVariable<int32> CVarAntStrahlen(TEXT("ant.strahlen"), 2,
	TEXT("Ameisen und Brut in der Strahlen-Szene (Lampenschatten, Spiegelung, Abprall-Licht): 2 = alles, 1 = ohne Beine, Fuehler und Kleinteile, 0 = nichts (zum Messen)"));

static TAutoConsoleVariable<int32> CVarAntScan(TEXT("ant.scan"), 1,
	TEXT("Arbeiterinnen nah an der Kamera: 1 = Kopf und Kiefer nach dem echten 3D-Scan (Vorgabe), 0 = Kopf von Hand geformt"));

static TAutoConsoleVariable<int32> CVarAntBeine(TEXT("ant.beine"), -1,
	TEXT("ant.beine <n>: höchstens so viele Ameisen nah an der Kamera mit Beinen und Fühlern (-1 = MaxDetailed der Komponente, 0 = keine)"));

void UAntCreaturesComponent::UpdateCreatures(AntSim::SimWorld& World, AntSim::AntRigSystem& Rig, const AntSim::CutInfo& Cut, float BodyDt,
                                             const AntSim::float3& CameraSim, float CallowAge, float EggSeconds, float LarvaSeconds, float PupaSeconds)
{
	const double T0 = FPlatformTime::Seconds();
	if (!Frame) Frame = new AntVis::PoseFrame();
	EnsureBuilt();
	if (bXRay != bXRayApplied)
	{
		bXRayApplied = bXRay;
		const float V = bXRay ? 1.f : 0.f;
		if (CuticleInstance) CuticleInstance->SetScalarParameterValue(TEXT("Roentgen"), V);
		if (FarInstance) FarInstance->SetScalarParameterValue(TEXT("Roentgen"), V);
		if (BroodInstance) BroodInstance->SetScalarParameterValue(TEXT("Roentgen"), V);
		if (WingInstance) WingInstance->SetScalarParameterValue(TEXT("Roentgen"), V);
	}

	// Kamera im Nest: Panzer und Brut spiegeln keinen Himmel (Material-Eingang ImNest)
	if (FMath::Abs(NestInside - NestInsideApplied) > 0.02f || (NestInside != NestInsideApplied && (NestInside <= 0.f || NestInside >= 1.f)))
	{
		NestInsideApplied = NestInside;
		for (UMaterialInstanceDynamic* I : { CuticleInstance.Get(), FarInstance.Get(), BroodInstance.Get() })
			if (I) I->SetScalarParameterValue(TEXT("ImNest"), NestInside);
	}

	// Beine und Fühler ganzer Ameisen bleiben mindestens 1,5 gerechnete Bildpunkte breit (FERN_BEINE_HLSL)
	const APlayerController* Viewer = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (FarInstance && Viewer && Viewer->PlayerCameraManager)
	{
		static const IConsoleVariable* Percent = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
		int32 Wide = 0, High = 0;
		Viewer->GetViewportSize(Wide, High);
		const float Set = Percent ? Percent->GetFloat() : 0.f;
		const float Share = Set > 1.f ? FMath::Clamp(Set * 0.01f, 0.4f, 1.f) : 0.75f; // 0 = Unreal wählt selbst
		const float Pixel = Wide > 0 ? 2.f * FMath::Tan(FMath::DegreesToRadians(Viewer->PlayerCameraManager->GetFOVAngle() * 0.5f)) / ((float)Wide * Share) : 0.f;
		if (FMath::Abs(Pixel - PixelApplied) > 0.02f * PixelApplied)
		{
			PixelApplied = Pixel;
			FarInstance->SetScalarParameterValue(TEXT("Bildpunkt"), Pixel);
		}
	}

	// Körper bewegen (nur fürs Zeichnen), Ameisen mit Beinen auswählen, Beine und Fühler stellen
	// BodyDt < 0: Körper wurden schon anderswo bewegt (z. B. im Hintergrund zusammen mit den Sim-Ticks)
	// Körper-Kollision nur für die Ameisen nahe der Kamera voll rechnen (weiter weg billig), 0 = alle
	if (CollideRadius < 0.f)
	{
		// Erde zu (kein Röntgen, Querschnitt, Nestlicht, Kamera nicht im Nest): Tiere tief in der Erde brauchen keine Kollision
		const bool bClosed = !bXRay && !bCloseCamera && Cut.depth <= 0 && Cut.open == nullptr;
		World.Motion.FocusNearest(World.Ants, CameraSim, World.Motion.Hurry ? 150 : 800, 3.f, GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f, bClosed);
	}
	else
	{
		World.Motion.CollideFocus = CameraSim;
		World.Motion.CollideRadius = CollideRadius;
		World.Motion.Unseen.clear();
	}
	LastCollideRadius = World.Motion.CollideRadius;
	LastUnseen = 0;
	for (const AntSim::byte Hidden : World.Motion.Unseen) LastUnseen += Hidden;
	if (BodyDt >= 0.f) World.Motion.ScheduleBodies(BodyDt, &World.Ants, &World.Soil);
	Rig.Ensure(World.Ants.Ants.Length());
	const int32 Beine = CVarAntBeine.GetValueOnGameThread();
	AntVis::SelectDetail(World, Rig, CameraSim, DetailDistance, Beine >= 0 ? Beine : MaxDetailed);
	Rig.Schedule(&World.Motion, &World.Ants, &World.Soil);

	AntVis::PoseSettings Ps;
	Ps.scanForm = CVarAntScan.GetValueOnGameThread() != 0;
	Ps.callowAge = CallowAge;
	Ps.farDistance = FarDistance;
	Ps.eggSeconds = EggSeconds;
	Ps.larvaSeconds = LarvaSeconds;
	Ps.pupaSeconds = PupaSeconds;
	Ps.queenParts = bQueenParts;
	Frame->Tick(FMath::Min(GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f, 0.1f)); // Atmen, Kiefer, Larven: echte Zeit, auch im Zeitraffer ruhig
	AntVis::BuildFrame(*Frame, World, Rig, Cut, CameraSim, Ps);
	LastLimbMs = Frame->limbMs;
	if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		if (PC->PlayerCameraManager)
		{
			const FMinimalViewInfo& View = PC->PlayerCameraManager->GetCameraCacheView();
			const auto& PP = View.PostProcessSettings;
			if (PP.bOverride_DepthOfFieldSensorWidth && PP.bOverride_DepthOfFieldFocalDistance && PP.DepthOfFieldSensorWidth > 0.f)
			{
				const float FocalMm = PP.DepthOfFieldSensorWidth * 0.5f / FMath::Tan(FMath::DegreesToRadians(View.FOV * 0.5f));
				const float RestMm = FMath::Max(PP.DepthOfFieldFocalDistance * 10.f - FocalMm, 0.01f);
				AntVis::FadeWings(*Frame, CameraSim, PP.DepthOfFieldFocalDistance,
				                  FocalMm * FocalMm / (FMath::Max(PP.DepthOfFieldFstop, 0.1f) * RestMm * PP.DepthOfFieldSensorWidth));
			}
		}
	AntVis::ShareBrood(*Frame, World); // Körper-Kollision nimmt die gezeichnete Lage der Brut
	if (PhotoAnt >= 0) AntVis::ClearSight(*Frame, CameraSim, PhotoAnt, SimSpace::ToSim(PhotoLook), PhotoClear);
	if (bCloseCamera)
	{
		const bool bBody = RideAnt >= 0 && RideAnt < World.Motion.Bodies.Length();
		AntVis::ClearView(*Frame, CameraSim, RideAnt, RideBack, bBody ? World.Motion.Bodies[RideAnt].head : CameraSim,
		                  bBody ? World.Motion.Bodies[RideAnt].thorax : CameraSim, bBody ? World.Motion.Bodies[RideAnt].gaster : CameraSim);
	}

	const int32 Rays = FMath::Clamp(CVarAntStrahlen.GetValueOnGameThread(), 0, 2);
	if (Rays != RaysApplied)
	{
		RaysApplied = Rays;
		for (int32 p = 0; p < PartComponents.Num(); p++)
		{
			const AntVis::Part Part = (AntVis::Part)p;
			const bool bSmall = Part == AntVis::Part::Femur || Part == AntVis::Part::Tibia || Part == AntVis::Part::Tarsus
				|| Part == AntVis::Part::Scape || Part == AntVis::Part::Funiculus || Part == AntVis::Part::MandibleL
				|| Part == AntVis::Part::MandibleR || Part == AntVis::Part::MandibleScanL || Part == AntVis::Part::MandibleScanR || Part == AntVis::Part::Petiole || Part == AntVis::Part::Feces || Part == AntVis::Part::Mold;
			if (PartComponents[p]) PartComponents[p]->SetVisibleInRayTracing(Rays == 2 || (Rays == 1 && !bSmall));
		}
	}
	UpdateParts();

	LastNear = Frame->antsNear;
	LastMid = Frame->antsMid;
	LastFar = Frame->antsFar;
	LastCarrying = Frame->carrying;
	LastInstances = Frame->Total();
	LastMilliseconds = FMath::Lerp(LastMilliseconds, (float)((FPlatformTime::Seconds() - T0) * 1000.0), 0.1f);
}
