#include "AntDekoComponent.h"
#include "AntTerrarium.h"
#include "SimSpace.h"
#include "Deko/DekoLayout.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#include "antsim/SimWorld.h"

namespace
{
	constexpr int32 DekoHidden = MIN_int32;
	constexpr int32 DekoPerFrame = 160;   // so viele Teile je Bild mit dem Boden vergleichen (alle in etwa 1 s)
}

const TCHAR* const UAntDekoComponent::MeshFolder = TEXT("/Game/AntsEverywhere/Deko");

static TAutoConsoleVariable<int32> CVarAntTeppich(TEXT("ant.teppich"), 1,
	TEXT("Loser Kruemelboden aus echten Formen: 1 = an, 0 = aus (zum Messen der Bildrate)"));

static TAutoConsoleVariable<float> CVarAntWind(TEXT("ant.wind"), 1.f,
	TEXT("Luftzug fuer Pflanzen und Moos: 0 = aus, 1 = normal, 2 = kraeftig"));

static TAutoConsoleVariable<float> CVarAntGras(TEXT("ant.gras"), 1.f,
	TEXT("Dichte von Gras und Kraeutern im Biotop: 0 = keine, 1 = normal, 2 = doppelt (wirkt sofort)"));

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

void UAntDekoComponent::PlaceAll(AntSim::SimWorld& W)
{
	bPlaced = true;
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
		for (const TObjectPtr<UMeshComponent>& C : Leaves)
		{
			for (int32 k = 0; C && k < C->GetNumMaterials(); k++)
			{
				UMaterialInstanceDynamic* Mid = C->CreateDynamicMaterialInstance(k);
				if (!Mid) continue;
				Mid->SetVectorParameterValue(TEXT("GlasMin"), FLinearColor(Lo.X, Lo.Y, 0.f));
				Mid->SetVectorParameterValue(TEXT("GlasMax"), FLinearColor(Hi.X, Hi.Y, 0.f));
				Mid->SetScalarParameterValue(TEXT("GlasR"), q.Round() ? q.roundR * q.cell : 0.f);
			}
		}
		WindNow = -1.f;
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
		if (Q.column < 0) continue;
		FPiece P;
		P.Mesh = Q.mesh; P.Index = Index;
		P.X = Q.column % g.size.x; P.Z = Q.column / g.size.x;
		P.Ground = W.Soil.InitialHeight[Q.column];
		P.Height = Q.height;
		P.T = X;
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
void UAntDekoComponent::FollowGround(const AntSim::SimWorld& W)
{
	const AntSim::GridInfo g = W.Soil.Grid;
	if (!W.Soil.HeightMap.IsCreated() || Pieces.Num() == 0) return;
	const int32 n = FMath::Min(DekoPerFrame, Pieces.Num());
	TArray<UInstancedStaticMeshComponent*, TInlineAllocator<8>> Dirty;
	for (int32 k = 0; k < n; k++)
	{
		if (NextPiece >= Pieces.Num()) NextPiece = 0;
		FPiece& P = Pieces[NextPiece++];
		int32 Diff = W.Soil.HeightMap[P.X + g.size.x * P.Z] + 1 - P.Ground; // HeightMap = oberste volle Zelle
		if (Diff * g.cell > P.Height || Diff < -8) Diff = DekoHidden;      // verschüttet oder in den Schacht gefallen
		else if (Diff > 0) Diff = 0;                                        // steckt halb im Aushub
		if (Diff == P.Shown) continue;
		P.Shown = Diff;
		UInstancedStaticMeshComponent* C = Parts[P.Mesh];
		if (!C) continue;
		FTransform X = P.T;
		if (Diff == DekoHidden) X.SetScale3D(FVector(0.0001));
		else X.AddToTranslation(FVector(0, 0, Diff * g.cell));
		C->UpdateInstanceTransform(P.Index, X, false, false, true);
		Dirty.AddUnique(C);
	}
	for (UInstancedStaticMeshComponent* C : Dirty) C->MarkRenderStateDirty();
}

void UAntDekoComponent::UpdateDeko(AntSim::SimWorld& W, bool bShow, float DeltaSeconds)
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
	if (bShow) FollowGround(W);
}
