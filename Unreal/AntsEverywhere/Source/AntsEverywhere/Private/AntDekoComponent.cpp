#include "AntDekoComponent.h"
#include "AntTerrarium.h"
#include "SimSpace.h"
#include "Deko/BachForm.h"
#include "Deko/Bruch.h"
#include "Deko/DekoLayout.h"
#include "Deko/Erdwand.h"
#include "Deko/Umland.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

#include "Tasks/Task.h"

#include "antsim/SimWorld.h"

#include <atomic>

/// Netz der Erdwand, fertig für Unreal umgesetzt
struct FAntWandNetz
{
	TArray<FVector> V, N;
	TArray<FVector2D> Uv, Hang, Stand, Fein; // Hang = Steigung im Bild, Stand = Überstand in cm und Verzug 0..1, Fein = Steigung genau hier
	TArray<FProcMeshTangent> Tan;
	TArray<int32> Tri;

	FAntWandNetz() = default;
	explicit FAntWandNetz(const Deko::WandNetz& B);
};

/// Baut das Wandstück vor dem Becken neben dem Spiel, aus einer eigenen Kopie des Bodens.
struct FAntWandJob
{
	Deko::WandBild Bild;
	Deko::WandNetz Roh;
	FAntWandNetz Netz;
	TArray<int32> Neu;           // Formen, deren Stücke sich gegenüber dem gezeigten Stand geändert haben
	std::atomic<bool> bDone{ false };

	void Run(const FAntWandJob* Alt)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(AntDeko_Erdwand);
		Deko::BuildWandBecken(Bild, Roh);
		Netz = FAntWandNetz(Roh);
		TArray<TArray<const Deko::Inst*>> A, B;
		A.SetNum(Deko::MeshCount); B.SetNum(Deko::MeshCount);
		if (Alt) for (const Deko::Inst& Q : Alt->Roh.inst) A[Q.mesh].Add(&Q);
		for (const Deko::Inst& Q : Roh.inst) B[Q.mesh].Add(&Q);
		for (int32 i = 0; i < Deko::MeshCount; i++)
		{
			bool bGleich = A[i].Num() == B[i].Num();
			for (int32 k = 0; bGleich && k < A[i].Num(); k++)
			{
				const Deko::Inst &p = *A[i][k], &q = *B[i][k];
				bGleich = p.pos.x == q.pos.x && p.pos.y == q.pos.y && p.pos.z == q.pos.z && p.up.x == q.up.x && p.up.y == q.up.y && p.up.z == q.up.z
					&& p.yaw == q.yaw && p.scale == q.scale && p.tint == q.tint;
			}
			if (!bGleich) Neu.Add(i);
		}
		bDone = true;
	}
};

namespace
{
	constexpr int32 DekoHidden = MIN_int32;
	constexpr int32 DekoPerFrame = 160;   // so viele Teile je Bild mit dem Boden vergleichen (alle in etwa 1 s)

	/// Ein veränderlicher Stoff für alle Bauteile, die dasselbe Material tragen. Nanite zeichnet jeden eigenen Stoff mit Windbewegung
	/// in einem eigenen Durchgang (Bild und Schatten): ein Stoff je Bauteil wären mit der Landschaft weit über hundert davon.
	UMaterialInstanceDynamic* GemeinsamerStoff(TMap<UMaterialInterface*, UMaterialInstanceDynamic*>& Stoffe, UMeshComponent* C, int32 Slot, UObject* Halter)
	{
		UMaterialInterface* M = C->GetMaterial(Slot);
		if (!M) return nullptr;
		if (UMaterialInstanceDynamic* Schon = Cast<UMaterialInstanceDynamic>(M)) return Schon; // aus einem früheren Aufstellen
		UMaterialInstanceDynamic*& Mid = Stoffe.FindOrAdd(M);
		if (!Mid) Mid = UMaterialInstanceDynamic::Create(M, Halter);
		if (Mid) C->SetMaterial(Slot, Mid);
		return Mid;
	}
}

const TCHAR* const UAntDekoComponent::MeshFolder = TEXT("/Game/AntsEverywhere/Deko");

static TAutoConsoleVariable<int32> CVarAntTeppich(TEXT("ant.teppich"), 1,
	TEXT("Loser Kruemelboden aus echten Formen: 1 = an, 0 = aus (zum Messen der Bildrate)"));

static TAutoConsoleVariable<float> CVarAntWind(TEXT("ant.wind"), 1.f,
	TEXT("Luftzug fuer Pflanzen und Moos: 0 = aus, 1 = normal, 2 = kraeftig"));

static TAutoConsoleVariable<float> CVarAntGras(TEXT("ant.gras"), 1.f,
	TEXT("Dichte von Gras und Kraeutern im Biotop: 0 = keine, 1 = normal, 2 = doppelt (wirkt sofort)"));

// Nah am Gras kosten Schatten und Strahlen am meisten (PC-Runde 17: 62 statt 130 FPS). Beide Schalter wirken sofort.
static TAutoConsoleVariable<int32> CVarAntGrasSchatten(TEXT("ant.gras.schatten"), 2,
	TEXT("Schatten der Pflanzen: 0 = keine, 1 = bleiben stehen (Schattenkarte wird behalten), 2 = wehen mit, in der Uebersicht stehen sie, 3 = wehen immer mit"));

static TAutoConsoleVariable<int32> CVarAntGrasStrahlen(TEXT("ant.gras.strahlen"), 0,
	TEXT("Gras und Kraeuter in der Strahlen-Szene (Lampenschatten, Abprall-Licht): 1 = ja, 0 = nein (nah am Gras 28 % schneller)"));

static TAutoConsoleVariable<int32> CVarAntUmland(TEXT("ant.umland"), 1,
	TEXT("Waldboden mit Bewuchs rings um das Becken (nur Umgebung Natur): 1 = an, 0 = aus (zum Messen der Bildrate)"));

UAntDekoComponent::UAntDekoComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UStaticMesh* UAntDekoComponent::LoadPart(const TCHAR* Name)
{
	if (!bMarkerRead) ReadMarker();
	const FString Path = FString::Printf(TEXT("%s/%s.%s"), MeshFolder, Name, Name);
	return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
}

/// SM_Marker ist ein kleiner Würfel, dessen Mitte bei (1, 2, 3) cm liegen soll (X hinten, Y rechts, Z oben). Liegt sie
/// anders, hat der Import Achsen vertauscht oder in Metern gelesen: daraus folgt die Korrektur für alle Formen.
void UAntDekoComponent::ReadMarker()
{
	bMarkerRead = true;
	const FString Path = FString::Printf(TEXT("%s/SM_Marker.SM_Marker"), MeshFolder);
	UStaticMesh* Marker = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Marker) return;
	const FVector C = Marker->GetBounds().Origin;
	const double Biggest = FMath::Max3(FMath::Abs(C.X), FMath::Abs(C.Y), FMath::Abs(C.Z));
	if (Biggest < 1e-6) return;
	const double Unit = Biggest / 3.0;
	FVector Axis[3] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	const double V[3] = { C.X / Unit, C.Y / Unit, C.Z / Unit };
	for (int32 i = 0; i < 3; i++)
	{
		const int32 To = FMath::Clamp(FMath::RoundToInt(FMath::Abs(V[i])), 1, 3) - 1;
		Axis[i][To] = V[i] < 0.0 ? -1.0 : 1.0;
	}
	const double Det = FVector::DotProduct(FVector::CrossProduct(Axis[0], Axis[1]), Axis[2]);
	ImportScale = (float)(1.0 / Unit);
	if (Det < 0.5)
	{
		UE_LOG(LogTemp, Warning, TEXT("[AntsEverywhere] Deko: Marker liegt bei %s, Achsen nicht erkannt"), *C.ToString());
		return;
	}
	ImportRot = FQuat(FMatrix(Axis[0], Axis[1], Axis[2], FVector::ZeroVector));
	ImportRot.Normalize();
	UE_LOG(LogTemp, Log, TEXT("[AntsEverywhere] Deko: Marker %s, Drehung %s, Maß %.4f"), *C.ToString(), *ImportRot.Rotator().ToString(), ImportScale);
}

FTransform UAntDekoComponent::Place(const FQuat& Rot, const FVector& At, const FVector& Scale) const
{
	// Skalierung wirkt vor der Drehung auf die Achsen des Imports: Maße entsprechend umsortieren
	const FVector S = ImportRot.UnrotateVector(Scale).GetAbs() * ImportScale;
	return FTransform(Rot * ImportRot, At, S);
}

/// Wasserfläche (Deko::Bach) als Netz mit M_Deko_bach
void UAntDekoComponent::FillWater(UProceduralMeshComponent* Water, const Deko::Bach& B, const FVector& F)
{
	const int32 n = (int32)B.pos.size();
	TArray<FVector> V, N;
	TArray<FVector2D> Tief, Fluss;
	TArray<int32> Tri;
	V.Reserve(n); N.Reserve(n); Tief.Reserve(n); Fluss.Reserve(n);
	for (int32 i = 0; i < n; i++)
	{
		V.Add(SimSpace::ToUE(B.pos[i]));
		N.Add(SimSpace::ToUE(B.normal[i]));
		Tief.Add(FVector2D(B.tief[i].x, B.tief[i].y));
		Fluss.Add(FVector2D(B.fluss[i].y, B.fluss[i].x)); // Unreal X = nach hinten (Sim z), Y = nach rechts (Sim x)
	}
	// In Unreal zeigt Cross(B - A, C - A) bei sichtbarer Vorderseite gegen die Normale
	Tri.Reserve((int32)B.tri.size());
	for (size_t k = 0; k + 2 < B.tri.size(); k += 3)
	{
		const int32 a = B.tri[k], b = B.tri[k + 1], c = B.tri[k + 2];
		const bool bTurn = FVector::CrossProduct(V[b] - V[a], V[c] - V[a]).Z > 0.0;
		Tri.Add(a); Tri.Add(bTurn ? c : b); Tri.Add(bTurn ? b : c);
	}
	static const TArray<FVector2D> NoUv;
	static const TArray<FLinearColor> NoColors;
	static const TArray<FProcMeshTangent> NoTangents;
	Water->CreateMeshSection_LinearColor(0, V, Tri, N, Tief, Fluss, NoUv, NoUv, NoColors, NoTangents, false);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/M_Deko_bach.M_Deko_bach"), AAntTerrarium::MaterialFolder), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(M, this);
		Mid->SetVectorParameterValue(TEXT("Fall"), FLinearColor(F.X, F.Y, F.Z));
		Water->SetMaterial(0, Mid);
	}
}

void UAntDekoComponent::PlaceStream(const AntSim::SimWorld& W)
{
	Deko::Bach B;
	bStream = Deko::BuildBach(W, B);
	if (StreamWater) StreamWater->ClearAllMeshSections();
	auto Show = [&](UStaticMeshComponent* C) { if (C) C->SetVisibility(bStream && bVisibleNow); };
	Show(StreamRock);
	Show(StreamFall);
	if (!bStream) return;

	if (!StreamWater)
	{
		StreamWater = NewObject<UProceduralMeshComponent>(GetOwner(), TEXT("Bach_Wasser"), RF_Transient);
		StreamWater->SetupAttachment(this);
		StreamWater->SetMobility(EComponentMobility::Movable);
		StreamWater->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		StreamWater->SetCastShadow(false); // liegt im Bett, darunter ist nichts
		StreamWater->RegisterComponent();
	}
	FillWater(StreamWater, B, SimSpace::ToUE(B.fall));
	StreamWater->SetVisibility(bVisibleNow);

	auto Make = [&](const TCHAR* Name, bool bShadow) -> UStaticMeshComponent*
	{
		UStaticMesh* Mesh = LoadPart(Name);
		if (!Mesh) return nullptr;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner(), FName(*(FString(TEXT("Bach_")) + Name)), RF_Transient);
		C->SetupAttachment(this);
		C->SetStaticMesh(Mesh);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(bShadow);
		C->RegisterComponent();
		return C;
	};
	if (!StreamRock) StreamRock = Make(TEXT("SM_Bachfels"), true);
	if (!StreamFall) StreamFall = Make(TEXT("SM_Wasserfall"), false);
	if (StreamFall) StreamFall->SetRenderCustomDepth(true); // M_Deko_wasserfall zeigt damit nur die vorderste Lage Wasser
	const FTransform T = Place(FQuat::Identity, SimSpace::ToUE(B.fels), FVector(1.0));
	for (UStaticMeshComponent* C : { StreamRock.Get(), StreamFall.Get() }) if (C) C->SetRelativeTransform(T);
	Show(StreamRock);
	Show(StreamFall);
	UE_LOG(LogTemp, Log, TEXT("[AntsEverywhere] Bach: %d Dreiecke, Felsstufe %s, Wasserfall %s"), (int32)B.tri.size() / 3, StreamRock ? TEXT("da") : TEXT("fehlt"), StreamFall ? TEXT("da") : TEXT("fehlt"));
}

void UAntDekoComponent::PlaceAll(AntSim::SimWorld& W)
{
	bPlaced = true;
	PlaceStream(W);
	bUmland = false; // Bodenhöhe am Rand kann neu sein
	Pieces.Reset();
	NextPiece = 0;
	std::vector<Deko::Inst> All;
	GrassNow = FMath::Clamp(CVarAntGras.GetValueOnGameThread(), 0.f, 2.f);
	Deko::Build(W, All, GrassNow);
	// Kies und Krümel auch für die Körper der Ameisen: Sie klettern darüber statt hindurch (AntSim::GrainMap)
	std::vector<AntSim::GroundGrain> Grains;
	Deko::Grains(All, Grains);
	W.Motion.Sdf.grainMap.Set(Grains, W.Soil);

	if (Parts.Num() == 0)
	{
		Parts.SetNum(Deko::MeshCount);
		for (int32 i = 0; i < Deko::MeshCount; i++)
		{
			const FString Name(Deko::MeshNames[i]);
			UStaticMesh* Mesh = LoadPart(*Name);
			if (!Mesh) continue;
			UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(GetOwner(), FName(*(TEXT("Deko_") + Name)), RF_Transient);
			C->SetupAttachment(this);
			C->SetStaticMesh(Mesh);
			C->SetMobility(EComponentMobility::Movable);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->NumCustomDataFloats = 1;
			const bool bTiny = Deko::IsTiny(i);
			C->SetCastShadow(!Deko::IsFlat(i)); // Krümel ohne Schatten sahen aufgelegt aus
			C->bAffectDistanceFieldLighting = !bTiny;
			const bool bMoss = (i >= Deko::MoosA && i <= Deko::MoosD) || (i >= Deko::LaubA && i <= Deko::LaubD);
			if (bTiny || bMoss) C->SetVisibleInRayTracing(false); // tausende Kleinteile: fürs Abprall-Licht ohne Bedeutung, kosten nur
			C->RegisterComponent();
			Parts[i] = C;
		}
	}

	// Blätter dürfen nicht durch die Scheibe: ihr Material drückt sie an diese Grenzen (ae_deko.py, GLAS_HLSL)
	{
		const AntSim::GridInfo q = W.Soil.Grid;
		const FVector Lo = SimSpace::ToUE(AntSim::float3(q.origin.x, 0.f, q.origin.z));
		const FVector Hi = SimSpace::ToUE(AntSim::float3(q.origin.x + q.WallHi(0) * q.cell, 0.f, q.origin.z + q.size.z * q.cell));
		for (int32 i = 0; i < Deko::MeshCount; i++) if (Deko::IsLeaf(i)) AddLeaves(Parts[i].Get());
		TMap<UMaterialInterface*, UMaterialInstanceDynamic*> Stoffe;
		for (const TObjectPtr<UMeshComponent>& C : Leaves)
		{
			for (int32 k = 0; C && k < C->GetNumMaterials(); k++)
			{
				UMaterialInstanceDynamic* Mid = GemeinsamerStoff(Stoffe, C, k, this);
				if (!Mid) continue;
				Mid->SetVectorParameterValue(TEXT("GlasMin"), FLinearColor(Lo.X, Lo.Y, 0.f));
				Mid->SetVectorParameterValue(TEXT("GlasMax"), FLinearColor(Hi.X, Hi.Y, 0.f));
				Mid->SetScalarParameterValue(TEXT("GlasR"), q.Round() ? q.roundR * q.cell : 0.f);
			}
		}
		WindNow = -1.f;
		bGlassOpen = false;
		for (int32 i = 0; i < Parts.Num(); i++) SparsamZeichnen(Parts[i], i, false);
	}

	TArray<TArray<FTransform>> T;
	TArray<TArray<float>> Tint;
	T.SetNum(Deko::MeshCount);
	Tint.SetNum(Deko::MeshCount);
	const AntSim::GridInfo g = W.Soil.Grid;
	for (const Deko::Inst& Q : All)
	{
		if (!Parts[Q.mesh]) continue;
		// yaw dreht von rechts (Sim x) nach hinten (Sim z); in Unreal ist das von +Y nach +X, also andersherum
		const FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, SimSpace::ToUE(Q.up).GetSafeNormal()) * FQuat(FVector::UpVector, -Q.yaw);
		const FTransform X = Place(Rot, SimSpace::ToUE(Q.pos), FVector(Q.scale));
		const int32 Index = T[Q.mesh].Add(X);
		Tint[Q.mesh].Add(Q.tint);
		if (Q.column < 0)
		{
			const AntSim::int3 At = g.WorldToCell(Q.pos);
			if (!g.InBounds(At)) continue;
			FPiece F;
			F.Mesh = Q.mesh; F.Index = Index;
			F.X = At.x; F.Z = At.z;
			F.Ground = W.Soil.InitialHeight[At.x + g.size.x * At.z];
			F.bFixed = true;
			F.T = X;
			Pieces.Add(F);
			continue;
		}
		FPiece P;
		P.Mesh = Q.mesh; P.Index = Index;
		P.X = Q.column % g.size.x; P.Z = Q.column / g.size.x;
		P.Ground = W.Soil.InitialHeight[Q.column];
		P.Height = Q.height;
		P.Yaw = Q.yaw;
		P.bSpoil = Deko::Aushubkruemel(Q.mesh, Q.scale);
		P.T = X;
		if (P.bSpoil && P.Height < 0.f) // Vorrat für den Aushub: unsichtbar, bis FollowGround ihn braucht
		{
			P.Shown = DekoHidden;
			T[Q.mesh][Index].SetScale3D(FVector(0.0001));
		}
		Pieces.Add(P);
	}
	for (int32 i = 0; i < Deko::MeshCount; i++)
	{
		UInstancedStaticMeshComponent* C = Parts[i];
		if (!C) continue;
		C->ClearInstances();
		if (T[i].Num() == 0) continue;
		C->AddInstances(T[i], false);
		for (int32 k = 0; k < Tint[i].Num(); k++) C->SetCustomDataValue(k, 0, Tint[i][k], false);
		C->MarkRenderStateDirty();
	}
	UE_LOG(LogTemp, Log, TEXT("[AntsEverywhere] Deko: %d Teile aufgestellt, %d folgen dem Boden"), (int32)All.size(), Pieces.Num());
}

/// Graben die Ameisen ein Teil frei, sackt es mit dem Boden ab; häufen sie Aushub darüber, verschwindet es darunter.
float UAntDekoComponent::MossLift(const FVector& Eye) const
{
	if (!bVisibleNow || !bPlaced) return 0.f;
	double Lift = 0.0;
	for (const FPiece& P : Pieces)
	{
		if (P.Mesh < Deko::MoosA || P.Mesh > Deko::MoosD || P.Shown == DekoHidden) continue;
		// Ein Polster ist bei Größe 1 gut 1,4 cm breit und 0,42 cm hoch, zum Rand hin niedriger
		const double Size = P.T.GetScale3D().X / ImportScale, R = 0.75 * Size;
		const FVector D = Eye - P.T.GetLocation();
		const double Out = (D.X * D.X + D.Y * D.Y) / (R * R);
		if (Out >= 1.0 || D.Z < -0.15) continue; // darunter: im Gang, nicht im Moos
		Lift = FMath::Max(Lift, 0.42 * Size * (1.0 - 0.6 * Out) + 0.06 - D.Z);
	}
	return (float)FMath::Min(Lift, 0.5);
}

void UAntDekoComponent::FollowGround(const AntSim::SimWorld& W, const AntSim::CutInfo& Cut)
{
	const AntSim::GridInfo g = W.Soil.Grid;
	if (!W.Soil.HeightMap.IsCreated() || Pieces.Num() == 0) return;
	// Geht das Nest auf oder zu, alle auf einmal: Halme über der offenen Grube sähen sonst sekundenlang aus wie schwebend
	const bool bAll = Cut.open != PieceCut;
	PieceCut = Cut.open;
	const int32 n = bAll ? Pieces.Num() : FMath::Min(DekoPerFrame, Pieces.Num());
	const auto Open = [&](int32 X, int32 Z, int32 Y) {
		return X >= 0 && Z >= 0 && X < g.size.x && Z < g.size.z && Cut.IsCut(AntSim::int3(X, FMath::Clamp(Y, 0, g.size.y - 1), Z), g.size);
	};
	// Zweige und Rinde auch dann, wenn nur ein Ende über die Grube ragt: Es hing unscharf mitten vor den Kammern
	const auto OverPit = [&](const FPiece& P) {
		if (Open(P.X, P.Z, P.Ground - 1)) return true;
		// Moospolster und große Blätter ragen weit über ihren Mittelpunkt hinaus und standen vor der Kammer (PC-Lauf 4, 105_rechts)
		const bool bBreit = (P.Mesh >= Deko::MoosA && P.Mesh <= Deko::MoosD) || (P.Mesh >= Deko::LaubA && P.Mesh <= Deko::LaubD) || (P.Mesh >= Deko::FalllaubA && P.Mesh <= Deko::StreuH);
		if (!(P.bFixed || bBreit) || !Parts[P.Mesh] || !Parts[P.Mesh]->GetStaticMesh()) return false;
		const FBox Box = Parts[P.Mesh]->GetStaticMesh()->GetBoundingBox();
		const FVector Mid = Box.GetCenter(), Half = Box.GetExtent() * 0.8;
		for (int32 a = 0; a < 6; a++)
		{
			const FVector End = Mid + FVector(a / 2 == 0 ? Half.X : 0.0, a / 2 == 1 ? Half.Y : 0.0, a / 2 == 2 ? Half.Z : 0.0) * (a & 1 ? 1.0 : -1.0);
			const AntSim::int3 At = g.WorldToCell(SimSpace::ToSim(P.T.TransformPosition(End)));
			if (Open(At.x, At.z, P.Ground - 1)) return true;
		}
		return false;
	};
	TArray<UInstancedStaticMeshComponent*, TInlineAllocator<8>> Dirty;
	for (int32 k = 0; k < n; k++)
	{
		if (NextPiece >= Pieces.Num()) NextPiece = 0;
		FPiece& P = Pieces[NextPiece++];
		int32 Diff = W.Soil.HeightMap[P.X + g.size.x * P.Z] + 1 - P.Ground; // HeightMap = oberste volle Zelle
		if (Cut.open && OverPit(P)) Diff = DekoHidden; // steht über der Grube
		else if (P.bFixed) Diff = 0;
		else if (P.bSpoil && P.Height < 0.f && Diff < 1) Diff = DekoHidden;     // Vorrat: noch kein Aushub hier
		else if (Diff > 0 && P.bSpoil) {}                                    // Aushub ist selbst krümelig
		else if (Diff * g.cell > P.Height || Diff < -8) Diff = DekoHidden;      // verschüttet oder in den Schacht gefallen
		else if (Diff > 0) Diff = 0;                                        // steckt halb im Aushub
		if (Diff == P.Shown) continue;
		P.Shown = Diff;
		UInstancedStaticMeshComponent* C = Parts[P.Mesh];
		if (!C) continue;
		FTransform X = P.T;
		if (Diff == DekoHidden) X.SetScale3D(FVector(0.0001));
		else if (Diff > 0)
		{
			float H = 0.f;
			AntSim::float3 Up;
			const float Fit = Deko::Aushub(W, P.X + g.size.x * P.Z, Deko::Fleckrand(P.Mesh) * (float)P.T.GetScale3D().X / ImportScale / g.cell, H, Up);
			const FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, SimSpace::ToUE(Up).GetSafeNormal()) * FQuat(FVector::UpVector, -P.Yaw);
			FVector At = P.T.GetLocation();
			At.Z = g.origin.y + H * g.cell - 0.005;
			X = FTransform(Rot * ImportRot, At, P.T.GetScale3D() * FMath::Max(Fit, 0.0001f)); // 0 = hier hinge er in der Luft
		}
		else X.AddToTranslation(FVector(0, 0, Diff * g.cell));
		C->UpdateInstanceTransform(P.Index, X, false, false, true);
		Dirty.AddUnique(C);
	}
	for (UInstancedStaticMeshComponent* C : Dirty) C->MarkRenderStateDirty();
}

void UAntDekoComponent::UpdateDeko(AntSim::SimWorld& W, const AntSim::CutInfo& Cut, bool bShow, float DeltaSeconds)
{
	if (!W.Soil.Grid.size.x) return;
	if (bPlaced && GrassNow != FMath::Clamp(CVarAntGras.GetValueOnGameThread(), 0.f, 2.f)) bPlaced = false;
	if (!bPlaced) PlaceAll(W);
	const bool bCarpet = CVarAntTeppich.GetValueOnGameThread() != 0;
	if (bShow != bVisibleNow || bCarpet != bCarpetNow)
	{
		bVisibleNow = bShow;
		bCarpetNow = bCarpet;
		for (UInstancedStaticMeshComponent* C : Parts) if (C) C->SetVisibility(bShow);
		if (StreamWater) StreamWater->SetVisibility(bShow && bStream);
		if (StreamRock) StreamRock->SetVisibility(bShow && bStream);
		if (StreamFall) StreamFall->SetVisibility(bShow && bStream);
		for (int32 i = Deko::TeppichA; i <= Deko::TeppichC && i < Parts.Num(); i++) if (Parts[i]) Parts[i]->SetVisibility(bShow && bCarpet);
	}
	const float Wind = FMath::Clamp(CVarAntWind.GetValueOnGameThread(), 0.f, 3.f);
	if (Wind != WindNow)
	{
		WindNow = Wind;
		for (const TObjectPtr<UMeshComponent>& C : Leaves)
			for (int32 k = 0; C && k < C->GetNumMaterials(); k++)
				if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(C->GetMaterial(k))) Mid->SetScalarParameterValue(TEXT("Wind"), Wind);
	}
	// Was sich im Wind nicht sichtbar bewegt, muss seine Schattenkarte nicht in jedem Bild neu bekommen. Das Moos (Tausende
	// Blättchen je Polster) zittert nur um Zehntelmillimeter, sein Schatten bleibt deshalb immer stehen.
	const int32 Shadow = FMath::Clamp(CVarAntGrasSchatten.GetValueOnGameThread(), 0, 3), Rays = CVarAntGrasStrahlen.GetValueOnGameThread() != 0 ? 1 : 0;
	// In der Übersicht bleiben auch die Schatten der Halme stehen: Wehende Pflanzen lassen ihre Schattenkarten jedes Bild neu
	// zeichnen, von so weit sieht man die Bewegung nur an den Halmen selbst. Mit Spielraum, damit es an der Grenze nicht hin und her springt.
	if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr; PC && PC->PlayerCameraManager)
	{
		const AntSim::GridInfo& g = W.Soil.Grid;
		const AntSim::float3 Cam = SimSpace::ToSim(GetComponentTransform().InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation()));
		const AntSim::float3 Mitte(g.origin.x + 0.5f * g.WallHi(0) * g.cell, g.origin.y + W.Soil.SoilTop * g.cell, g.origin.z + 0.5f * g.size.z * g.cell);
		bLeavesFar = AntSim::math::length(Cam - Mitte) > (bLeavesFar ? 27.f : 30.f); // Startansicht: rund 33 cm
	}
	if (Shadow == 3) bLeavesFar = false;
	const int32 Mode = (Wind <= 0.f || bLeavesFar ? 8 : 0) + Shadow * 2 + Rays;
	if (Mode != ShadowMode)
	{
		ShadowMode = Mode;
		for (int32 i = 0; i < Parts.Num(); i++)
		{
			UInstancedStaticMeshComponent* C = Parts[i];
			if (!C || !Deko::IsLeaf(i)) continue;
			// Trockenes Laub bewegt sich gar nicht
			const bool bMoss = (i >= Deko::MoosA && i <= Deko::MoosD) || (i >= Deko::FalllaubA && i <= Deko::StreuH);
			const EShadowCacheInvalidationBehavior Old = C->ShadowCacheInvalidationBehavior;
			C->ShadowCacheInvalidationBehavior = bMoss || Shadow < 2 || Wind <= 0.f || bLeavesFar ? EShadowCacheInvalidationBehavior::Rigid : EShadowCacheInvalidationBehavior::Auto;
			if (i >= Deko::HalmA) C->SetCastShadow(Shadow > 0);
			if (i >= Deko::HalmA) C->SetVisibleInRayTracing(Rays != 0);
			if (C->ShadowCacheInvalidationBehavior != Old) C->MarkRenderStateDirty(); // die beiden Schalter darüber melden sich selbst
		}
	}
	if (bShow) FollowGround(W, Cut);
}

void UAntDekoComponent::DropBruch()
{
	if (BruchRoots) { BruchRoots->DestroyComponent(); BruchRoots = nullptr; return; }
	while (BruchParts.Num() > 0)
	{
		UInstancedStaticMeshComponent* C = BruchParts.Last();
		BruchParts.RemoveAt(BruchParts.Num() - 1);
		if (C) { C->DestroyComponent(); return; }
	}
}

bool UAntDekoComponent::ShowBruch(const Deko::Bruch* B, int32& Step)
{
	if (!B)
	{
		for (UInstancedStaticMeshComponent* C : BruchParts) if (C) C->SetVisibility(false);
		if (BruchRoots) BruchRoots->SetVisibility(false);
		return false;
	}
	if (BruchParts.Num() == 0) BruchParts.SetNum(Deko::MeshCount);
	for (; Step < Deko::MeshCount; Step++)
	{
		TArray<FTransform> T;
		TArray<float> Tint;
		for (const Deko::Inst& Q : B->loose)
		{
			if (Q.mesh != Step) continue;
			const FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, SimSpace::ToUE(Q.up).GetSafeNormal()) * FQuat(FVector::UpVector, -Q.yaw);
			T.Add(Place(Rot, SimSpace::ToUE(Q.pos), FVector(Q.scale)));
			Tint.Add(Q.tint);
		}
		if (T.Num() == 0) { if (BruchParts[Step]) BruchParts[Step]->SetVisibility(false); continue; }
		if (!BruchParts[Step])
		{
			const FString Name(Deko::MeshNames[Step]);
			UStaticMesh* Mesh = LoadPart(*Name);
			if (!Mesh) continue;
			UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UInstancedStaticMeshComponent::StaticClass(), FName(*(TEXT("Bruch_") + Name))), RF_Transient);
			C->SetupAttachment(this);
			C->SetStaticMesh(Mesh);
			C->SetMobility(EComponentMobility::Movable);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->NumCustomDataFloats = 1;
			C->SetCastShadow(!Deko::IsFlat(Step));
			C->bAffectDistanceFieldLighting = false;
			C->SetVisibleInRayTracing(false);
			C->RegisterComponent();
			BruchParts[Step] = C;
		}
		UInstancedStaticMeshComponent* C = BruchParts[Step];
		C->ClearInstances();
		C->AddInstances(T, false);
		for (int32 k = 0; k < Tint.Num(); k++) C->SetCustomDataValue(k, 0, Tint[k], false);
		C->SetVisibility(true);
		C->MarkRenderStateDirty();
		Step++;
		return true; // die nächste Sorte im nächsten Bild
	}

	const Deko::RootMesh& R = B->roots;
	if (R.idx.empty()) { if (BruchRoots) BruchRoots->SetVisibility(false); return false; }
	if (!BruchRoots)
	{
		BruchRoots = NewObject<UProceduralMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UProceduralMeshComponent::StaticClass(), TEXT("Bruch_Wurzeln")), RF_Transient);
		BruchRoots->SetupAttachment(this);
		BruchRoots->SetMobility(EComponentMobility::Movable);
		BruchRoots->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BruchRoots->SetVisibleInRayTracing(false);
		BruchRoots->bAffectDistanceFieldLighting = false;
		BruchRoots->RegisterComponent();
	}
	TArray<FVector> V, N;
	TArray<FVector2D> Uv;
	TArray<int32> Tri;
	const int32 n = (int32)R.pos.size();
	V.Reserve(n); N.Reserve(n); Uv.Reserve(n); Tri.Reserve((int32)R.idx.size());
	for (int32 i = 0; i < n; i++)
	{
		V.Add(SimSpace::ToUE(R.pos[i]));
		N.Add(SimSpace::ToUE(R.nrm[i]));
		Uv.Add(FVector2D(R.uv[i].x, R.uv[i].y));
	}
	// In Unreal zeigt Cross(B - A, C - A) bei sichtbarer Vorderseite gegen die Normale, im Netz mit ihr
	for (size_t k = 0; k + 2 < R.idx.size(); k += 3) { Tri.Add(R.idx[k]); Tri.Add(R.idx[k + 2]); Tri.Add(R.idx[k + 1]); }
	static const TArray<FLinearColor> NoColors;
	static const TArray<FProcMeshTangent> NoTangents;
	BruchRoots->CreateMeshSection_LinearColor(0, V, Tri, N, Uv, NoColors, NoTangents, false);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/M_Deko_wurzel.M_Deko_wurzel"), AAntTerrarium::MaterialFolder), nullptr, LOAD_NoWarn | LOAD_Quiet))
		BruchRoots->SetMaterial(0, M);
	BruchRoots->SetVisibility(true);
	return false;
}

void UAntDekoComponent::AddUmlandTeil(UPrimitiveComponent* C)
{
	C->SetupAttachment(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetVisibleInRayTracing(false);          // Umgebung: für die Strahlen reicht das Rundum-Foto
	C->bAffectDistanceFieldLighting = false;
	C->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Rigid; // Schatten stehen still, das spart jedes Bild
	C->SetVisibility(false);
	C->RegisterComponent();
	UmlandTeile.Add(C);
}

void UAntDekoComponent::SparsamZeichnen(UInstancedStaticMeshComponent* C, int32 Mesh, bool bOhneScheibe)
{
	// Ein Material, das Punkte verschiebt, zeichnet Nanite je Dreiecksgruppe über einen eigenen, langsameren Weg und bläst die
	// Gruppen dabei auf (weniger wird als verdeckt aussortiert). Tools/Deko/weg.py: Trockenes Laub steht im Wind still, Moos
	// zittert um 0,2 mm, das sind ab 20 cm Abstand weniger als drei Bildpunkte. An der Scheibe drückt sie das Material dagegen platt.
	if (!C) return;
	const bool bLaub = Mesh >= Deko::FalllaubA && Mesh <= Deko::StreuH, bMoos = Mesh >= Deko::MoosA && Mesh <= Deko::MoosD;
	if (bLaub) C->SetEvaluateWorldPositionOffset(!bOhneScheibe);
	else if (bMoos) C->SetWorldPositionOffsetDisableDistance(bOhneScheibe ? 20 : 0);
}

int32 UAntDekoComponent::PlaceUmlandInst(const std::vector<Deko::Inst>& Inst, const TCHAR* Prefix, TMap<int32, UInstancedStaticMeshComponent*>& Pool, int32 Nur)
{
	TArray<TArray<FTransform>> T;
	TArray<TArray<float>> Tint;
	T.SetNum(Deko::MeshCount);
	Tint.SetNum(Deko::MeshCount);
	for (const Deko::Inst& Q : Inst)
	{
		if (Nur >= 0 && Q.mesh != Nur) continue;
		const FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, SimSpace::ToUE(Q.up).GetSafeNormal()) * FQuat(FVector::UpVector, -Q.yaw);
		T[Q.mesh].Add(Place(Rot, SimSpace::ToUE(Q.pos), FVector(Q.scale)));
		Tint[Q.mesh].Add(Q.tint);
	}
	int32 Count = 0;
	for (int32 i = 0; i < Deko::MeshCount; i++)
	{
		if (Nur >= 0 && i != Nur) continue;
		UInstancedStaticMeshComponent** Da = Pool.Find(i);
		UInstancedStaticMeshComponent* C = Da ? *Da : nullptr;
		if (T[i].Num() == 0) { if (C) C->ClearInstances(); continue; }
		if (!C)
		{
			const FString Name(Deko::MeshNames[i]);
			UStaticMesh* Mesh = LoadPart(*Name);
			if (!Mesh) continue;
			C = NewObject<UInstancedStaticMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UInstancedStaticMeshComponent::StaticClass(), FName(*(FString(Prefix) + Name))), RF_Transient);
			C->SetStaticMesh(Mesh);
			C->NumCustomDataFloats = 1;
			C->SetCastShadow(!Deko::IsFlat(i));
			SparsamZeichnen(C, i, true);
			AddUmlandTeil(C);
			Pool.Add(i, C);
			for (int32 k = 0; Deko::IsLeaf(i) && k < C->GetNumMaterials(); k++)
			{
				UMaterialInstanceDynamic* Mid = GemeinsamerStoff(UmlandStoffe, C, k, this);
				if (!Mid) continue;
				Mid->SetVectorParameterValue(TEXT("GlasMin"), FLinearColor(-1000.f, -1000.f, 0.f)); // hier draußen drückt keine Scheibe
				Mid->SetVectorParameterValue(TEXT("GlasMax"), FLinearColor(1000.f, 1000.f, 0.f));
				Mid->SetScalarParameterValue(TEXT("GlasR"), 0.f);
			}
			UmlandWind = -1.f;
		}
		else C->ClearInstances();
		C->AddInstances(T[i], false);
		for (int32 k = 0; k < Tint[i].Num(); k++) C->SetCustomDataValue(k, 0, Tint[i][k], false);
		C->MarkRenderStateDirty();
		Count += T[i].Num();
	}
	return Count;
}

void UAntDekoComponent::BuildUmland(const AntSim::SimWorld& W, UMaterialInterface* Soil, float GroundZ)
{
	bUmland = true;
	UmlandWind = -1.f;
	for (const TObjectPtr<UPrimitiveComponent>& C : UmlandTeile) if (C) C->DestroyComponent();
	UmlandTeile.Reset();
	UmlandStoffe.Reset();
	for (FUmlandFeld& F : Umland) { F.Teile.Reset(); F.bShown = false; }
	for (FWand& F : WandEnden) F = FWand();
	WandBecken = FWand();
	WandSeite = -1;
	WandStand = 0;
	WandJob.Reset();
	WandGezeigt.Reset();
	WandGelaende = Deko::WandForm(W);

	Deko::UmlandFeld Felder[Deko::UmlandFelder];
	Deko::BuildUmland(W, GroundZ, Felder);
	static const TArray<FLinearColor> NoColors;
	static const TArray<FProcMeshTangent> NoTangents;
	int32 Count = 0;
	for (int32 s = 0; s < Deko::UmlandFelder; s++)
	{
		if (Deko::UmlandWeg(s, Deko::UmlandRechts) && W.Soil.Grid.Connected()) continue; // dort steht das zweite Becken
		const Deko::UmlandFeld& F = Felder[s];
		const int32 Erstes = UmlandTeile.Num();
		// ---- Boden
		{
			UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UProceduralMeshComponent::StaticClass(), TEXT("Umland_Boden")), RF_Transient);
			// Schatten werfen Bewuchs und Steine, der Boden selbst nicht: Bei flacher Sonne standen sonst eckige Dreiecke darauf
			C->SetCastShadow(false);
			AddUmlandTeil(C);
			const int32 n = (int32)F.pos.size();
			TArray<FVector> V, N;
			TArray<FVector2D> Uv;
			TArray<int32> Tri;
			V.Reserve(n); N.Reserve(n); Uv.Reserve(n);
			for (int32 i = 0; i < n; i++)
			{
				V.Add(SimSpace::ToUE(F.pos[i]));
				N.Add(SimSpace::ToUE(F.normal[i]));
				Uv.Add(FVector2D(i < (int32)F.nass.size() ? F.nass[i] : 0.0, 0.0)); // wie UploadChunkMeshes: Feuchte und Füllung, trocken bis auf das Ufer des Bachs
			}
			Tri.Reserve((int32)F.tri.size());
			for (size_t k = 0; k + 2 < F.tri.size(); k += 3)
			{
				// In Unreal zeigt Cross(B - A, C - A) bei sichtbarer Vorderseite gegen die Normale
				const int32 a = F.tri[k], b = F.tri[k + 1], c = F.tri[k + 2];
				const bool bTurn = FVector::DotProduct(FVector::CrossProduct(V[b] - V[a], V[c] - V[a]), N[a] + N[b] + N[c]) > 0.0;
				Tri.Add(a); Tri.Add(bTurn ? c : b); Tri.Add(bTurn ? b : c);
			}
			C->CreateMeshSection_LinearColor(0, V, Tri, N, Uv, NoColors, NoTangents, false);
			if (Soil) C->SetMaterial(0, Soil);
		}
		// ---- Der Bach läuft vorn weiter
		if (!F.bach.tri.empty())
		{
			UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UProceduralMeshComponent::StaticClass(), TEXT("Umland_Bach")), RF_Transient);
			C->SetCastShadow(false);
			AddUmlandTeil(C);
			FillWater(C, F.bach, FVector(1000.0, 1000.0, 0.0)); // kein Wasserfall hier: keine Ringe, keine Blasen
		}
		// ---- Bewuchs und Steine
		TMap<int32, UInstancedStaticMeshComponent*> Pool;
		Count += PlaceUmlandInst(F.inst, TEXT("Umland_"), Pool);
		for (int32 i = Erstes; i < UmlandTeile.Num(); i++) Umland[s].Teile.Add(UmlandTeile[i].Get());
	}
	for (int32 s = 0; s < 4; s++) // alle Seiten gleich beim Start, sonst ruckt es beim ersten Umrunden
	{
		Deko::WandNetz B;
		Deko::BuildWandEnden(W, GroundZ, s, B);
		ShowWandNetz(WandEnden[s], FAntWandNetz(B));
		PlaceUmlandInst(B.inst, TEXT("Erdwand_"), WandEnden[s].Teile);
	}
	UE_LOG(LogTemp, Log, TEXT("[AntsEverywhere] Umland: %d Teile in %d Formen"), Count, UmlandTeile.Num());
}

FAntWandNetz::FAntWandNetz(const Deko::WandNetz& B)
{
	const int32 n = (int32)B.pos.size();
	V.Reserve(n); N.Reserve(n); Uv.Reserve(n); Hang.Reserve(n); Stand.Reserve(n); Fein.Reserve(n); Tan.Reserve(n); Tri.Reserve((int32)B.tri.size());
	for (int32 i = 0; i < n; i++)
	{
		const AntSim::float3 q = B.normal[i];
		V.Add(SimSpace::ToUE(B.pos[i]));
		N.Add(SimSpace::ToUE(q));
		Uv.Add(FVector2D(B.uv[i].x, B.uv[i].y));
		Hang.Add(FVector2D(B.hang[i].x, B.hang[i].y));
		Stand.Add(FVector2D(B.hang[i].z, B.fein[i].z));
		Fein.Add(FVector2D(B.fein[i].x, B.fein[i].y));
		// Das Bild läuft von außen gesehen nach rechts (gespiegelt nach links) und nach unten
		const FVector Rechts = SimSpace::ToUE(AntSim::float3(-q.z, 0.f, q.x)).GetSafeNormal() * (B.gespiegelt ? -1.0 : 1.0);
		Tan.Add(FProcMeshTangent(Rechts, FVector::CrossProduct(N[i], Rechts).Z > 0.0));
	}
	for (const int k : B.tri) Tri.Add(k);
	// In Unreal zeigt Cross(B - A, C - A) bei sichtbarer Vorderseite gegen die Normale. Alle Dreiecke haben denselben Drehsinn: einmal an der Summe messen, nicht je Dreieck (schmale Krümelkanten kippen)
	double Gegen = 0.0;
	for (int32 k = 0; k + 2 < Tri.Num(); k += 3 * 97)
		Gegen += FVector::DotProduct(FVector::CrossProduct(V[Tri[k + 1]] - V[Tri[k]], V[Tri[k + 2]] - V[Tri[k]]), N[Tri[k]]);
	if (Gegen > 0.0) for (int32 k = 0; k + 2 < Tri.Num(); k += 3) Swap(Tri[k + 1], Tri[k + 2]);
}

void UAntDekoComponent::ShowWandNetz(FWand& Wand, const FAntWandNetz& B)
{
	if (!Wand.Netz)
	{
		Wand.Netz = NewObject<UProceduralMeshComponent>(GetOwner(), MakeUniqueObjectName(GetOwner(), UProceduralMeshComponent::StaticClass(), TEXT("Erdwand")), RF_Transient);
		AddUmlandTeil(Wand.Netz);
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/M_Erdwand.M_Erdwand"), AAntTerrarium::MaterialFolder), nullptr, LOAD_NoWarn | LOAD_Quiet))
			Wand.Netz->SetMaterial(0, M);
	}
	static const TArray<FLinearColor> NoColors;
	Wand.Netz->ClearAllMeshSections();
	if (B.Tri.Num() > 0) Wand.Netz->CreateMeshSection_LinearColor(0, B.V, B.Tri, B.N, B.Uv, B.Hang, B.Stand, B.Fein, NoColors, B.Tan, false);
	Wand.bGebaut = true;
}

void UAntDekoComponent::ShowWandTeile(FWand& Wand, bool bShow)
{
	Wand.bShown = bShow;
	if (Wand.Netz) Wand.Netz->SetVisibility(bShow);
	for (const TPair<int32, UInstancedStaticMeshComponent*>& P : Wand.Teile) if (P.Value) P.Value->SetVisibility(bShow);
}

void UAntDekoComponent::UpdateWand(const AntSim::SimWorld& W, const AntSim::CutInfo& Cut, int32 Seite, float GroundZ)
{
	for (int32 s = 0; s < 4; s++) if (WandEnden[s].bGebaut && WandEnden[s].bShown != (s == Seite)) ShowWandTeile(WandEnden[s], s == Seite);
	if (Seite < 0) { if (WandBecken.bShown) ShowWandTeile(WandBecken, false); return; }

	// Das Stück vor dem Becken folgt der Erde dahinter: ab und zu nachsehen, neu bauen nur, wenn sich an der Scheibe etwas getan hat.
	// Gerechnet wird im Hintergrund, gezeigt eine Form je Bild: Mit vielen Ameisen ändert sich vorn ständig etwas, und jedes
	// Neubauen am Stück hielt das Bild über 15 ms an.
	const double Now = FPlatformTime::Seconds();
	if (Seite != WandSeite)
	{
		// Andere Seite: gleich fertig zeigen, sonst fehlt die Wand für einen Augenblick
		WandSeite = Seite;
		WandCut = Cut.open;
		WandStand = 0;
		WandGezeigt.Reset();
		WandJob = MakeShared<FAntWandJob>();
		if (Deko::PruefeWandBecken(W, Cut, WandGelaende, GroundZ, Seite, WandStand, WandJob->Bild))
		{
			WandJob->Run(nullptr);
			ShowWandNetz(WandBecken, WandJob->Netz);
			PlaceUmlandInst(WandJob->Roh.inst, TEXT("Erdwand_"), WandBecken.Teile);
			WandBecken.bShown = false;
			WandGezeigt = WandJob;
		}
		WandJob.Reset();
		WandNext = Now + 0.8;
	}
	else if (!WandJob)
	{
		// Geht das Nest auf oder zu, macht die Wand jede Stufe gleich mit: 0,8 s später stand dort eine glatte Fläche (PC-Runde 24)
		if (Now >= WandNext || Cut.open != WandCut)
		{
			WandCut = Cut.open;
			WandNext = Now + 0.8;
			TSharedPtr<FAntWandJob> Job = MakeShared<FAntWandJob>();
			if (Deko::PruefeWandBecken(W, Cut, WandGelaende, GroundZ, Seite, WandStand, Job->Bild))
			{
				WandJob = Job;
				WandStufe = -1;
				// Die Aufgabe hält ihre Daten selbst fest, niemand wartet auf sie
				UE::Tasks::Launch(TEXT("AntDeko_Erdwand"), [Job, Alt = WandGezeigt] { Job->Run(Alt.Get()); }, UE::Tasks::ETaskPriority::BackgroundNormal);
			}
		}
	}
	else if (WandJob->bDone)
	{
		if (WandStufe < 0) ShowWandNetz(WandBecken, WandJob->Netz);
		else if (WandStufe < WandJob->Neu.Num()) PlaceUmlandInst(WandJob->Roh.inst, TEXT("Erdwand_"), WandBecken.Teile, WandJob->Neu[WandStufe]);
		if (++WandStufe >= WandJob->Neu.Num())
		{
			WandBecken.bShown = false; // neue Bauteile einblenden
			WandGezeigt = WandJob;
			WandJob.Reset();
			WandNext = Now + 2.0;
		}
	}
	if (!WandBecken.bShown) ShowWandTeile(WandBecken, true);
}

void UAntDekoComponent::UpdateUmland(const AntSim::SimWorld& W, const AntSim::CutInfo& Cut, bool bShow, UMaterialInterface* Soil, float GroundZ)
{
	const bool bOn = bShow && CVarAntUmland.GetValueOnGameThread() != 0 && W.Soil.Grid.size.x > 0;
	if (bOn && !bUmland) BuildUmland(W, Soil, GroundZ);
	int32 Weg = Deko::UmlandVorn; // ohne Kamera (Aufnahmen) wie von vorn
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (bOn && PC && PC->PlayerCameraManager)
	{
		const AntSim::float3 Cam = SimSpace::ToSim(GetComponentTransform().InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation()));
		Weg = Deko::UmlandSeiteVon(W.Soil.Grid, Cam.x, Cam.z);
		// Steil von oben fehlt sonst eine Seite des Waldbodens und das Becken steht wieder als Rechteck da: dann alle vier zeigen
		const AntSim::GridInfo& g = W.Soil.Grid;
		const float Hoch = Cam.y - (g.origin.y + 20.f), Neben = FMath::Sqrt(FMath::Square(Cam.x - g.origin.x - 0.5f * g.WallHi(0) * g.cell) + FMath::Square(Cam.z - g.origin.z - 0.5f * g.size.z * g.cell));
		if (Hoch > 12.f && Hoch > 1.7f * Neben) Weg = -1;
	}
	// Steht das Nest offen, bleibt die Landschaft vor der Grube weg, auch wenn die Kamera steil darüber schwebt: Beim Öffnen
	// flog sie sonst durch hohes Gras, das vor den Kammern stand (PC-Lauf 4, 101_aufblenden)
	constexpr int32 Seiten[4] = { Deko::UmlandVorn, Deko::UmlandLinks, Deko::UmlandHinten, Deko::UmlandRechts };
	if (Weg < 0 && Cut.open) Weg = UmlandZuletzt >= 0 ? UmlandZuletzt : Seiten[FMath::Clamp((int32)Cut.side, 0, 3)];
	UmlandZuletzt = Weg;
	UpdateWand(W, Cut, bOn ? Weg : -1, GroundZ);
	// Ohne Scheiben dürfen Halme und Farn aus dem Becken über die Kante hängen (nicht, wo ein zweites Becken daneben steht)
	const bool bFrei = bOn && !W.Soil.Grid.Connected();
	if (bFrei != bGlassOpen)
	{
		bGlassOpen = bFrei;
		for (int32 i = 0; i < Parts.Num(); i++) SparsamZeichnen(Parts[i], i, bFrei);
		const AntSim::GridInfo q = W.Soil.Grid;
		const FVector Lo = SimSpace::ToUE(AntSim::float3(q.origin.x, 0.f, q.origin.z)), Hi = SimSpace::ToUE(AntSim::float3(q.origin.x + q.WallHi(0) * q.cell, 0.f, q.origin.z + q.size.z * q.cell));
		for (const TObjectPtr<UMeshComponent>& C : Leaves)
			for (int32 k = 0; C && k < C->GetNumMaterials(); k++)
				if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(C->GetMaterial(k)))
				{
					Mid->SetVectorParameterValue(TEXT("GlasMin"), bFrei ? FLinearColor(-1000.f, -1000.f, 0.f) : FLinearColor(Lo.X, Lo.Y, 0.f));
					Mid->SetVectorParameterValue(TEXT("GlasMax"), bFrei ? FLinearColor(1000.f, 1000.f, 0.f) : FLinearColor(Hi.X, Hi.Y, 0.f));
					Mid->SetScalarParameterValue(TEXT("GlasR"), !bFrei && q.Round() ? q.roundR * q.cell : 0.f);
				}
	}
	const float Wind = FMath::Clamp(CVarAntWind.GetValueOnGameThread(), 0.f, 3.f);
	for (int32 s = 0; s < Deko::UmlandFelder; s++)
	{
		FUmlandFeld& F = Umland[s];
		const bool bNow = bOn && !Deko::UmlandWeg(s, Weg);
		if (bNow != F.bShown)
		{
			F.bShown = bNow;
			for (UPrimitiveComponent* C : F.Teile) if (C) C->SetVisibility(bNow);
		}
	}
	if (!bOn || Wind == UmlandWind) return;
	UmlandWind = Wind;
	for (const TPair<UMaterialInterface*, UMaterialInstanceDynamic*>& P : UmlandStoffe) if (P.Value) P.Value->SetScalarParameterValue(TEXT("Wind"), Wind);
}
