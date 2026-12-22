#include "AntHabitatComponent.h"
#include "AntDekoComponent.h"
#include "AntTerrarium.h"
#include "SimSpace.h"

#include "Components/StaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/SpotLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#include "antsim/SimWorld.h"
#include "antsim/TaskAlloc.h"

using AntSim::float3;
using AntSim::float4;
using AntSim::int3;

namespace
{
	constexpr float BasicSize = 100.f; // Engine-BasicShapes: 1 m Kantenlänge/Durchmesser, Mitte im Ursprung
	constexpr int32 RimSegments = 14;
	constexpr int32 MaxPreySlots = 8;  // wie AntSim::Habitat::MaxPrey
	constexpr int32 PreyPieces = 7;    // Einzelteile je Beutetier

	/// Ein Teil eines Beutetiers (Ellipsoid): Mitte und Größe in cm bei ganzem Tier, X = vorne, Z = 0 auf dem Teller.
	/// Mat: 0 dunkler Körper, 1 Mehlwurm, 2 Flügel
	struct FPreyPiece { float X, Y, Z, Sx, Sy, Sz, Pitch, Yaw; int32 Mat; };

	const FPreyPiece FlyPieces[PreyPieces] = {
		{ 0.095f, 0.f, 0.055f, 0.065f, 0.085f, 0.07f, 0.f, 0.f, 0 },      // Kopf
		{ 0.03f, 0.f, 0.06f, 0.1f, 0.09f, 0.1f, 0.f, 0.f, 1 },            // Brust (hellbraun)
		{ -0.065f, 0.f, 0.05f, 0.14f, 0.09f, 0.085f, 0.f, 0.f, 0 },       // Hinterleib
		{ -0.075f, 0.05f, 0.108f, 0.24f, 0.09f, 0.008f, 0.f, -18.f, 2 },  // Flügel, länger als der Hinterleib
		{ -0.075f, -0.05f, 0.108f, 0.24f, 0.09f, 0.008f, 0.f, 18.f, 2 },
		{ 0.1f, 0.03f, 0.062f, 0.045f, 0.035f, 0.052f, 0.f, 0.f, 3 },     // rote Augen
		{ 0.1f, -0.03f, 0.062f, 0.045f, 0.035f, 0.052f, 0.f, 0.f, 3 },
	};
	const FPreyPiece WormPieces[PreyPieces] = {                              // Stück Mehlwurm: Ringe in leichtem Bogen
		{ 0.195f, 0.035f, 0.055f, 0.08f, 0.09f, 0.09f, 0.f, 22.f, 0 },    // dunkler Kopf
		{ 0.135f, 0.013f, 0.06f, 0.1f, 0.115f, 0.115f, 0.f, 15.f, 1 },
		{ 0.07f, 0.f, 0.062f, 0.1f, 0.12f, 0.12f, 0.f, 6.f, 1 },
		{ 0.005f, -0.004f, 0.062f, 0.1f, 0.122f, 0.122f, 0.f, 0.f, 1 },
		{ -0.06f, 0.f, 0.062f, 0.1f, 0.12f, 0.12f, 0.f, -6.f, 1 },
		{ -0.125f, 0.013f, 0.06f, 0.1f, 0.115f, 0.115f, 0.f, -15.f, 1 },
		{ -0.185f, 0.033f, 0.055f, 0.09f, 0.095f, 0.095f, 0.f, -22.f, 1 },
	};
	const FPreyPiece CricketPieces[PreyPieces] = {
		{ 0.235f, 0.f, 0.1f, 0.12f, 0.14f, 0.14f, 0.f, 0.f, 0 },          // Kopf
		{ 0.145f, 0.f, 0.1f, 0.13f, 0.16f, 0.15f, 0.f, 0.f, 0 },          // Halsschild
		{ -0.07f, 0.f, 0.09f, 0.38f, 0.16f, 0.15f, 0.f, 0.f, 0 },         // Hinterleib
		{ -0.06f, 0.1f, 0.13f, 0.24f, 0.05f, 0.065f, -22.f, -8.f, 0 },    // Sprungbeine: Schenkel ...
		{ -0.06f, -0.1f, 0.13f, 0.24f, 0.05f, 0.065f, -22.f, 8.f, 0 },
		{ -0.21f, 0.125f, 0.09f, 0.22f, 0.018f, 0.018f, 48.f, -4.f, 0 },  // ... und Schienen
		{ -0.21f, -0.125f, 0.09f, 0.22f, 0.018f, 0.018f, 48.f, 4.f, 0 },
	};

	float Smooth01(float x) { x = FMath::Clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }

	/// Tageszeit 0..1 -> Lampe 0..1 mit weichem Übergang an beiden Enden (0 = an, 0,5 = aus). Nur ohne Habitat.
	float DayLevel(float phase, float dawn)
	{
		dawn = FMath::Max(dawn, 0.001f);
		if (phase < 0.5f) return Smooth01(phase / dawn) * Smooth01((0.5f - phase) / dawn);
		return 0.f;
	}

	const TCHAR* LightName(int mode)
	{
		switch (mode)
		{
		case AntSim::HabitatLight::On: return TEXT("immer an");
		case AntSim::HabitatLight::Off: return TEXT("immer aus");
		case AntSim::HabitatLight::Red: return TEXT("Rotlicht");
		default: return TEXT("Tag/Nacht");
		}
	}
}

UAntHabitatComponent::UAntHabitatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UAntHabitatComponent::ResetLayout()
{
	bLayoutDone = false;
	if (Deko) Deko->ResetLayout();
}

// ---------------------------------------------------------------- Teile

UMaterialInterface* UAntHabitatComponent::LoadMat(const TCHAR* Name, const FLinearColor& Fallback)
{
	const FString Path = FString::Printf(TEXT("%s/%s.%s"), AAntTerrarium::MaterialFolder, Name, Name);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) return M;
	// Material fehlt (Aufbau-Skript noch nicht gelaufen): einfache Farbe auf dem Engine-Grundmaterial
	if (!BasicMat) return nullptr;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(BasicMat, this);
	D->SetVectorParameterValue(TEXT("Color"), Fallback);
	Mids.Add(D);
	return D;
}

UStaticMeshComponent* UAntHabitatComponent::AddPart(const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Mat, bool bShadow)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner(), FName(Name));
	C->SetupAttachment(this);
	C->SetStaticMesh(Mesh);
	if (Mat) C->SetMaterial(0, Mat);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	C->SetMobility(EComponentMobility::Movable);
	C->RegisterComponent();
	AllParts.Add(C);
	return C;
}

void UAntHabitatComponent::MakeDish(FDish& D, const TCHAR* Name, bool bBig, UMaterialInterface* DishMat, UMaterialInterface* LiquidMat)
{
	// Ausgehöhlter Stein aus Rohdaten/Deko; fehlt er (Aufbau-Skript nicht gelaufen), Zylinder mit Rand aus Segmenten
	UStaticMesh* Stone = Deko->LoadPart(bBig ? TEXT("SM_Schale_Wasser") : TEXT("SM_Schale_Zucker"));
	D.bStone = Stone != nullptr;
	D.BakedInnerR = bBig ? 0.7f : 0.3f;
	D.Bottom = AddPart(*FString::Printf(TEXT("Schale_%s"), Name), Stone ? Stone : CylMesh.Get(), Stone ? nullptr : DishMat);
	UStaticMesh* Level = Stone ? Deko->LoadPart(bBig ? TEXT("SM_Spiegel_Wasser") : TEXT("SM_Spiegel_Zucker")) : nullptr;
	D.bMirror = Level != nullptr; // gewölbter Wasserspiegel mit eigenem Material statt Zylinder
	D.Liquid = AddPart(*FString::Printf(TEXT("Fluessigkeit_%s"), Name), Level ? Level : CylMesh.Get(), Level ? nullptr : LiquidMat, false);
	if (D.bStone) return;
	for (int32 i = 0; i < RimSegments; i++) D.Rim.Add(AddPart(*FString::Printf(TEXT("Schale_%s_Rand%d"), Name, i), BoxMesh, DishMat));
}

void UAntHabitatComponent::BuildParts()
{
	bBuilt = true;
	CylMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	SphMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	BoxMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	BasicMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Deko = NewObject<UAntDekoComponent>(GetOwner(), TEXT("Deko"), RF_Transient);
	Deko->SetupAttachment(this);
	Deko->RegisterComponent();
	if (!CylMesh || !SphMesh || !BoxMesh) return;

	UMaterialInterface* DishMat = LoadMat(TEXT("M_Schale"), FLinearColor(0.85f, 0.85f, 0.82f));
	UMaterialInterface* SugarMat = LoadMat(TEXT("M_Zuckerwasser"), FLinearColor(0.75f, 0.45f, 0.08f));
	UMaterialInterface* WaterMat = LoadMat(TEXT("M_Wasser"), FLinearColor(0.55f, 0.7f, 0.85f));
	UMaterialInterface* PreyMat = LoadMat(TEXT("M_Beute"), FLinearColor(0.09f, 0.055f, 0.03f));
	UMaterialInterface* PlantMat = LoadMat(TEXT("M_Pflanze"), FLinearColor(0.12f, 0.35f, 0.08f));
	UMaterialInterface* MatMat = LoadMat(TEXT("M_Heizmatte"), FLinearColor(0.08f, 0.02f, 0.015f));

	MakeDish(Sugar, TEXT("Zucker"), false, DishMat, SugarMat);
	MakeDish(Water, TEXT("Wasser"), true, DishMat, WaterMat);
	MakeDish(Sugar2, TEXT("Zucker2"), false, DishMat, SugarMat);
	UStaticMesh* Slate = Deko->LoadPart(TEXT("SM_Teller")); // flacher Stein statt Teller
	bStonePlate = Slate != nullptr;
	Plate = AddPart(TEXT("Teller_Eiweiss"), Slate ? Slate : CylMesh.Get(), Slate ? nullptr : DishMat);
	PreyMats.Add(PreyMat);
	PreyMats.Add(LoadMat(TEXT("M_Mehlwurm"), FLinearColor(0.42f, 0.22f, 0.06f)));
	PreyMats.Add(LoadMat(TEXT("M_Insektenfluegel"), FLinearColor(0.5f, 0.5f, 0.45f)));
	PreyMats.Add(LoadMat(TEXT("M_Fliegenauge"), FLinearColor(0.3f, 0.02f, 0.01f)));
	for (int32 i = 0; i < MaxPreySlots * PreyPieces; i++) Prey.Add(AddPart(*FString::Printf(TEXT("Beute%d_%d"), i / PreyPieces, i % PreyPieces), SphMesh, PreyMat));
	PreyShown.Init(-1.f, MaxPreySlots);
	// Blattlauspflanze: Stängel und Blätter (Blätter nur als Bild; die Läuse zeichnet die Lebewesen-Komponente)
	UStaticMesh* Nettle = Deko->LoadPart(TEXT("SM_Laeusepflanze")); // ganze Brennnessel, unten gerader Stängel für die Läuse
	bRealPlant = Nettle != nullptr;
	PlantStem = AddPart(TEXT("Pflanze_Staengel"), bRealPlant ? Nettle : CylMesh.Get(), bRealPlant ? nullptr : PlantMat);
	if (!bRealPlant) PlantTip = AddPart(TEXT("Pflanze_Spitze"), SphMesh, PlantMat);
	for (int32 i = 0; i < (bRealPlant ? 0 : 6); i++) PlantLeaves.Add(AddPart(*FString::Printf(TEXT("Pflanze_Blatt%d"), i), SphMesh, PlantMat));
	if (bHeatMat)
	{
		HeatMat = AddPart(TEXT("Heizmatte"), BoxMesh, MatMat, false);
		HeatRound = Deko->LoadPart(TEXT("SM_Heizmatte_rund"));
		HeatGlow = UMaterialInstanceDynamic::Create(MatMat ? MatMat : BasicMat.Get(), this);
		HeatMat->SetMaterial(0, HeatGlow);
	}
}

// ---------------------------------------------------------------- Lage

FVector UAntHabitatComponent::CellToUe(const AntSim::SimWorld& W, float cx, float cy, float cz) const
{
	const AntSim::GridInfo g = W.Soil.Grid;
	return SimSpace::ToUE(float3(g.origin.x + (cx + 0.5f) * g.cell, g.origin.y + cy * g.cell, g.origin.z + (cz + 0.5f) * g.cell));
}

FVector UAntHabitatComponent::SurfaceAtCell(const AntSim::SimWorld& W, float cx, float cz) const
{
	const AntSim::GridInfo g = W.Soil.Grid;
	const int32 x = FMath::Clamp((int32)cx, 0, g.size.x - 1);
	const int32 z = FMath::Clamp((int32)cz, 0, g.size.z - 1);
	const int32 col = x + g.size.x * z;
	int32 Free = W.Soil.SoilTop; // erste freie Zelle über dem Sand
	if (W.Soil.InitialHeight.IsCreated() && col < W.Soil.InitialHeight.Length()) Free = W.Soil.InitialHeight[col];
	else if (W.Soil.HeightMap.IsCreated() && col < W.Soil.HeightMap.Length()) Free = W.Soil.HeightMap[col] + 1; // HeightMap = oberste volle Zelle
	return CellToUe(W, cx, (float)Free, cz);
}

FVector UAntHabitatComponent::SurfacePoint(const AntSim::SimWorld& W, float fx, float fz) const
{
	const AntSim::GridInfo g = W.Soil.Grid;
	return SurfaceAtCell(W, fx * (g.WallHi(0) - 1), fz * (g.size.z - 1));
}

void UAntHabitatComponent::PlaceDish(FDish& D)
{
	if (D.bStone)
	{
		// Form ist für Innenradius 3 bzw. 7 mm gebacken; andere Maße aus den Einstellungen dehnen sie nur waagerecht
		const float S = D.InnerR / D.BakedInnerR;
		if (D.Bottom) D.Bottom->SetRelativeTransform(Deko->Place(FQuat::Identity, D.Ue, FVector(S, S, 1.f)));
		return;
	}
	const float Bottom = -D.Depth;                 // Boden der Schale (im Sand versenkt)
	const float Floor = 0.05f;
	if (D.Bottom)
	{
		D.Bottom->SetRelativeLocation(D.Ue + FVector(0, 0, Bottom + Floor * 0.5f));
		D.Bottom->SetRelativeScale3D(FVector(2.f * D.OuterR, 2.f * D.OuterR, Floor) / BasicSize);
	}
	const float Wall = FMath::Max(0.03f, D.OuterR - D.InnerR);
	const float H = D.Depth + D.RimUp;
	const float Seg = 2.f * PI * D.OuterR / RimSegments * 1.08f;
	for (int32 i = 0; i < D.Rim.Num(); i++)
	{
		if (!D.Rim[i]) continue;
		const float A = 2.f * PI * i / RimSegments;
		const float Rr = D.OuterR - Wall * 0.5f;
		D.Rim[i]->SetRelativeLocation(D.Ue + FVector(FMath::Cos(A) * Rr, FMath::Sin(A) * Rr, Bottom + H * 0.5f));
		D.Rim[i]->SetRelativeRotation(FRotator(0.f, FMath::RadiansToDegrees(A), 0.f));
		D.Rim[i]->SetRelativeScale3D(FVector(Wall, Seg, H) / BasicSize);
	}
}

void UAntHabitatComponent::PlaceParts(const AntSim::SimWorld& W)
{
	bLayoutDone = true;
	const AntSim::GridInfo g = W.Soil.Grid;
	const AntSim::Habitat& Hb = W.Habitat;
	const bool bHab = Hb.On && Hb.Items.IsCreated();

	// --- Standard-Layout (ohne feste Umgebung der Simulation)
	FVector2D SugarPos(0.8, 0.35);
	if (W.Motion.Food.Settings) SugarPos = FVector2D(W.Motion.Food.Settings->sourceX, W.Motion.Food.Settings->sourceZ);
	Sugar.Ue = SurfacePoint(W, SugarPos.X, SugarPos.Y);
	if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0)
	{
		const float4 s = W.Motion.Food.Sources[0];
		Sugar.Ue = SurfaceAtCell(W, s.x, s.z);
	}
	Water.Ue = SurfacePoint(W, WaterDishPos.X, WaterDishPos.Y);
	ProteinUe = SurfacePoint(W, ProteinPos.X, ProteinPos.Y);
	PlantUe = SurfacePoint(W, PlantPos.X, PlantPos.Y);
	Sugar.OuterR = Water.OuterR = DishDiameter * 0.5f;
	Sugar.InnerR = Water.InnerR = DishDiameter * 0.5f - 0.06f;
	Sugar.RimUp = Water.RimUp = DishHeight * 0.4f;
	Sugar.Depth = Water.Depth = DishHeight * 0.6f;
	Sugar.bLevel = Water.bLevel = false;
	PlateR = 0.6f;
	StemR = 0.11f;
	HeatSideSign = -1.f;
	bSugar2 = false;

	// --- Feste Umgebung (Paket H): Lagen und Maße der Simulation
	if (bHab)
	{
		auto Apply = [&](FDish& D, const AntSim::HabitatItem& It, float DepthCm)
		{
			D.Ue = CellToUe(W, It.pos.x, It.pos.y, It.pos.z); // Sandhöhe = Höhe der vollen Schale; der Rand steht 1 mm darüber
			D.OuterR = FMath::Max(0.1f, (It.half.x > 0.f ? It.half.x : It.inner + 1.3f) * g.cell);
			D.InnerR = FMath::Clamp(It.inner * g.cell, 0.05f, D.OuterR - 0.03f);
			D.RimUp = FMath::Max(0.05f, 2.f * It.half.y * g.cell);
			D.Depth = DepthCm;
			D.bLevel = true;
		};
		const AntSim::HabitatItem& S = Hb.Item(AntSim::HabitatItem::SugarWater);
		const AntSim::HabitatItem& S2 = Hb.Item(AntSim::HabitatItem::SugarWater2);
		const AntSim::HabitatItem& Wt = Hb.Item(AntSim::HabitatItem::Water);
		const AntSim::HabitatItem& P = Hb.Item(AntSim::HabitatItem::Protein);
		const AntSim::HabitatItem& Pl = Hb.Item(AntSim::HabitatItem::Plant);
		const AntSim::HabitatItem& L = Hb.Item(AntSim::HabitatItem::Lamp);
		if (S.kind != AntSim::HabitatItem::None) Apply(Sugar, S, 0.2f);   // Zucker: 2 mm tief
		if (S2.kind != AntSim::HabitatItem::None) { Apply(Sugar2, S2, 0.2f); bSugar2 = true; }
		if (Wt.kind != AntSim::HabitatItem::None) Apply(Water, Wt, 0.3f); // Wasser: 3 mm tief
		if (P.kind != AntSim::HabitatItem::None)
		{
			ProteinUe = CellToUe(W, P.pos.x, P.pos.y - 1.f, P.pos.z); // pos.y liegt schon auf dem 1 mm hohen Teller
			PlateR = FMath::Max(0.2f, P.half.x * g.cell);
		}
		if (Pl.kind != AntSim::HabitatItem::None)
		{
			PlantUe = CellToUe(W, Pl.pos.x, Pl.pos.y, Pl.pos.z);
			StemR = FMath::Max(0.05f, Pl.half.x * g.cell);
			if (Pl.half.y > 0.f) PlantHeight = 2.f * Pl.half.y * g.cell;
		}
		if (L.kind != AntSim::HabitatItem::None) HeatSideSign = L.pos.x < g.WallHi(0) * 0.5f ? -1.f : 1.f;
	}

	PlaceDish(Sugar);
	PlaceDish(Water);
	if (bSugar2) PlaceDish(Sugar2);
	UpdateLamp2(W);
	if (Plate && bStonePlate)
	{
		Plate->SetRelativeTransform(Deko->Place(FQuat::Identity, ProteinUe, FVector(PlateR / 0.6f, PlateR / 0.6f, 1.f)));
	}
	else if (Plate)
	{
		const float H = 0.1f;
		Plate->SetRelativeLocation(ProteinUe + FVector(0, 0, H * 0.5f));
		Plate->SetRelativeScale3D(FVector(2.f * PlateR, 2.f * PlateR, H) / BasicSize);
	}
	if (bRealPlant)
	{
		// Gebacken mit 1,5 mm Stängelradius und 6 cm Höhe; die Läuse sitzen auf den unteren 2,5 cm
		const float S = StemR / 0.15f;
		PlantStem->SetRelativeTransform(Deko->Place(FQuat::Identity, PlantUe, FVector(S, S, 1.f)));
	}
	else if (PlantStem && PlantTip)
	{
		PlantStem->SetRelativeLocation(PlantUe + FVector(0, 0, (PlantHeight - 1.0f) * 0.5f)); // von 1 cm im Sand bis PlantHeight
		PlantStem->SetRelativeScale3D(FVector(2.f * StemR, 2.f * StemR, PlantHeight + 1.0f) / BasicSize);
		PlantTip->SetRelativeLocation(PlantUe + FVector(0, 0, PlantHeight)); // runde Triebspitze statt Schnittfläche
		PlantTip->SetRelativeScale3D(FVector(2.f * StemR, 2.f * StemR, 3.f * StemR) / BasicSize);
	}
	for (int32 i = 0; i < PlantLeaves.Num(); i++)
	{
		if (!PlantLeaves[i]) continue;
		const float H = PlantHeight * (0.45f + 0.52f * i / FMath::Max(1, PlantLeaves.Num() - 1));
		const float Yaw = 137.5f * i; // Blattstellung wie bei echten Pflanzen (goldener Winkel)
		const float Len = FMath::Max(0.8f, PlantHeight * 0.45f - 0.15f * i);
		const FRotator Rot(-18.f, Yaw, 0.f);
		PlantLeaves[i]->SetRelativeLocation(PlantUe + FVector(0, 0, H) + Rot.Vector() * (Len * 0.5f)); // Ansatz steckt im Stängel
		PlantLeaves[i]->SetRelativeRotation(Rot);
		PlantLeaves[i]->SetRelativeScale3D(FVector(Len, Len * 0.42f, 0.05f) / BasicSize);
	}
	if (HeatMat)
	{
		// außen an der Seitenscheibe der Wärmeseite (Sim ±x = Unreal ±Y), so hoch wie die Erde
		const float Wd = g.WallHi(0) * g.cell, Dp = g.size.z * g.cell, SoilH = W.Soil.SoilTop * g.cell;
		UStaticMesh* const Shape = g.Round() && HeatRound ? HeatRound.Get() : BoxMesh.Get();
		if (HeatMat->GetStaticMesh() != Shape)
		{
			HeatMat->SetStaticMesh(Shape);
			HeatMat->SetMaterial(0, HeatGlow);
		}
		if (Shape != BoxMesh)
		{
			// rundes Glas: Matte folgt der Wölbung (gebacken links, Mitte = Achse des Glases, Innenradius 8,77 cm)
			const AntSim::float2 Ax = g.Axis(0.f);
			const float S = g.roundR * g.cell / 8.77f;
			const FQuat Turn(FVector::UpVector, HeatSideSign > 0.f ? PI : 0.f);
			HeatMat->SetRelativeTransform(Deko->Place(Turn, CellToUe(W, Ax.x, 0.f, Ax.y), FVector(S, S, 1.f)));
		}
		else
		{
			HeatMat->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
			HeatMat->SetRelativeLocation(SimSpace::ToUE(float3(HeatSideSign * (Wd * 0.5f + 0.4f), SoilH * 0.45f, 0.f)));
			HeatMat->SetRelativeScale3D(FVector(Dp * (g.Round() ? 0.25f : 0.7f), 0.15f, // rundes Glas: schmal, sonst stehen die Kanten ab
				 SoilH * 0.7f) / BasicSize);
		}
	}
}

// ---------------------------------------------------------------- Füllstände, Beute

void UAntHabitatComponent::UpdateFill(const AntSim::SimWorld& W)
{
	const AntSim::Habitat& Hb = W.Habitat;
	auto ItemFill = [&](int Kind, float Def) {
		if (!Hb.On || !Hb.Items.IsCreated()) return Def;
		const AntSim::HabitatItem& It = Hb.Item(Kind);
		if (It.kind == AntSim::HabitatItem::None) return Def;
		return It.capacity > 0.f ? FMath::Clamp(It.amount / It.capacity, 0.f, 1.f) : 1.f;
	};
	float SugarDef = 1.f;
	if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0 && W.Motion.Food.Settings)
	{
		SugarDef = FMath::Clamp(W.Motion.Food.Sources[0].w / FMath::Max(0.001f, W.Motion.Food.Settings->sourceVolume), 0.f, 1.f);
	}
	Sugar.Fill = ItemFill(AntSim::HabitatItem::SugarWater, SugarDef);
	Water.Fill = ItemFill(AntSim::HabitatItem::Water, 1.f);
	ProteinFill = ItemFill(AntSim::HabitatItem::Protein, 1.f);

	Sugar2.Fill = bSugar2 ? ItemFill(AntSim::HabitatItem::SugarWater2, 1.f) : 0.f;
	if (Sugar2.Bottom) Sugar2.Bottom->SetVisibility(bShown && bSugar2);
	for (UStaticMeshComponent* C : Sugar2.Rim) if (C) C->SetVisibility(bShown && bSugar2);

	for (FDish* D : { &Sugar, &Water, &Sugar2 })
	{
		if (!D->Liquid) continue;
		const float Full = FMath::Max(0.02f, D->Depth - 0.05f + (D->bLevel ? 0.f : D->RimUp * 0.5f)); // ab Schalenboden (0,5 mm dick)
		const float H = FMath::Max(0.01f, Full * D->Fill);
		D->Liquid->SetVisibility(bShown && D->Fill > 0.005f);
		if (D->bMirror)
		{
			// Spiegel in Höhe des Pegels; die Mulde wird nach unten enger
			const float S = D->InnerR / D->BakedInnerR * FMath::Pow(FMath::Clamp(H / Full, 0.02f, 1.f), 1.f / 6.f);
			D->Liquid->SetRelativeTransform(Deko->Place(FQuat::Identity, D->Ue + FVector(0, 0, H - Full - 0.01f), FVector(S, S, 1.f)));
			continue;
		}
		D->Liquid->SetRelativeLocation(D->Ue + FVector(0, 0, -D->Depth + 0.05f + H * 0.5f));
		const float R = D->InnerR * (D->bStone ? 1.04f : 1.f); // unrunde Steinmulde: Flüssigkeit reicht bis in die Wand
		D->Liquid->SetRelativeScale3D(FVector(2.f * R, 2.f * R, H) / BasicSize);
	}
	UpdatePrey(W);
}

void UAntHabitatComponent::UpdatePrey(const AntSim::SimWorld& W)
{
	const AntSim::Habitat& Hb = W.Habitat;
	const bool bHab = Hb.On && Hb.PreyItems.IsCreated();
	for (int32 i = 0; i < PreyShown.Num(); i++)
	{
		int32 Kind = AntSim::PreyKind::Cricket;
		float Left = bHab ? 0.f : (i == 0 ? ProteinFill : 0.f);
		FVector At = ProteinUe + FVector(0, 0, 0.1f);
		if (bHab && i < Hb.PreyItems.Length() && Hb.PreyItems[i].mg > 0.f)
		{
			const AntSim::Prey& P = Hb.PreyItems[i];
			Kind = P.kind;
			Left = P.full > 0.f ? FMath::Clamp(P.mg / P.full, 0.01f, 1.f) : 1.f;
			At = CellToUe(W, (float)P.cell.x, (float)P.cell.y, (float)P.cell.z);
		}
		// Schlüssel aus Art, Rest, Lage und Sichtbarkeit: nur bei Änderung neu setzen
		const float Key = (Left <= 0.f || !bShown) ? 0.f : 1.f + Kind + 0.01f * FMath::RoundToFloat(Left * 50.f) + 10.f * (float)(At.X + 7.0 * At.Y + 31.0 * At.Z);
		if (PreyShown[i] == Key) continue;
		PreyShown[i] = Key;

		// Zerlegte Beute wird kleiner (Volumen ~ Rest, wie beim Schimmel in AntPose)
		const float Scale = FMath::Max(0.35f, FMath::Pow(Left, 1.f / 3.f));
		// Fliegen quer zum Radius. Mehlwurm und Grille sind länger als der Abstand der Plätze: sie liegen
		// längs zum Radius, Kopf nach außen, sonst stecken sie in den Nachbarn.
		const bool bLong = bHab && Kind != AntSim::PreyKind::FruitFly;
		const FRotator Rot(0.f, bLong ? 90.f - 45.f * i : -45.f * i + ((i * 37) % 40 - 20), 0.f);
		if (bLong) At += Rot.Vector() * 0.06f;
		const FPreyPiece* Pieces = Kind == AntSim::PreyKind::Mealworm ? WormPieces : Kind == AntSim::PreyKind::Cricket ? CricketPieces : FlyPieces;
		for (int32 k = 0; k < PreyPieces; k++)
		{
			UStaticMeshComponent* C = Prey[i * PreyPieces + k];
			if (!C) continue;
			const FPreyPiece& Q = Pieces[k];
			const bool bOn = Key != 0.f && Q.Sx > 0.f;
			C->SetVisibility(bOn);
			if (!bOn) continue;
			if (PreyMats[Q.Mat]) C->SetMaterial(0, PreyMats[Q.Mat]);
			C->SetRelativeLocation(At + Rot.RotateVector(FVector(Q.X, Q.Y, Q.Z) * Scale));
			C->SetRelativeRotation(FRotator(Q.Pitch, Rot.Yaw + Q.Yaw, 0.f));
			C->SetRelativeScale3D(FVector(Q.Sx, Q.Sy, Q.Sz) * Scale / BasicSize);
		}
	}
}

// ---------------------------------------------------------------- Licht

void UAntHabitatComponent::UpdateLamp2(const AntSim::SimWorld& W)
{
	UWorld* World = GetWorld();
	const AntSim::GridInfo g = W.Soil.Grid;
	if (!g.Connected())
	{
		if (ASpotLight* Old = Lamp2.Get()) Old->Destroy();
		Lamp2.Reset();
		return;
	}
	if (!World || Lamp2.IsValid()) return;
	ASpotLight* First = nullptr;
	for (TActorIterator<ASpotLight> It(World); It && !First; ++It) First = *It;
	USpotLightComponent* From = First ? Cast<USpotLightComponent>(First->GetLightComponent()) : nullptr;
	if (!From) return;
	// Abstand der beiden Terrarien-Mitten (Sim x = Unreal Y)
	const float Shift = (g.gapHi + (g.size.x - g.gapHi) * 0.5f - g.gapLo * 0.5f) * g.cell;
	const FVector Move = GetComponentTransform().TransformVectorNoScale(FVector(0, Shift, 0));
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	ASpotLight* Lamp = World->SpawnActor<ASpotLight>(First->GetActorLocation() + Move, First->GetActorRotation(), Params);
	USpotLightComponent* To = Lamp ? Cast<USpotLightComponent>(Lamp->GetLightComponent()) : nullptr;
	if (!To) return;
	To->SetMobility(EComponentMobility::Movable);
	Lamp->SetActorLocationAndRotation(First->GetActorLocation() + Move, First->GetActorRotation());
	To->SetIntensityUnits(From->IntensityUnits);
	To->SetOuterConeAngle(From->OuterConeAngle);
	To->SetInnerConeAngle(From->InnerConeAngle);
	To->SetSourceRadius(From->SourceRadius);
	To->SetSoftSourceRadius(From->SoftSourceRadius);
	To->SetAttenuationRadius(From->AttenuationRadius);
	To->SetTemperature(From->Temperature);
	To->SetUseTemperature(From->bUseTemperature);
	To->SetCastShadows(From->CastShadows);
	// UpdateLights merkt sich Helligkeit und Farbe beim ersten Sehen: beides ungedimmt übernehmen
	const float* Base = BaseLight.Find(From);
	const FLinearColor* Col = BaseColor.Find(From);
	To->SetIntensity(Base ? *Base : From->Intensity);
	To->SetLightColor(Col ? *Col : From->GetLightColor());
	Lamp2 = Lamp;
}

void UAntHabitatComponent::UpdateLights(const AntSim::SimWorld& W, bool bXRay, float XRayLightScale)
{
	UWorld* World = GetWorld();
	if (!World) return;
	const float Xr = bXRay ? XRayLightScale : 1.f;
	const float Room = FMath::Lerp(NightLevel, 1.f, Day);
	auto Apply = [&](UObject* Key, float Current, float Factor, TFunctionRef<void(float)> Set)
	{
		float* Base = BaseLight.Find(Key);
		if (!Base) Base = &BaseLight.Add(Key, Current);
		const float Want = *Base * Factor;
		float* Last = LastLight.Find(Key);
		if (Last && FMath::IsNearlyEqual(*Last, Want, FMath::Max(0.002f, *Base * 0.004f))) return; // nur bei Änderung
		LastLight.Add(Key, Want);
		Set(Want);
	};
	for (TActorIterator<ASpotLight> It(World); It; ++It)
	{
		ULightComponent* L = It->GetLightComponent();
		if (!L) continue;
		// Rotlicht: Lampe glimmt rot (die Ameisen sehen es, Studien-Doc), sonst die eigene Farbe
		const FLinearColor* Col = BaseColor.Find(L);
		if (!Col) Col = &BaseColor.Add(L, L->GetLightColor());
		const FLinearColor Want = bRed ? FLinearColor(1.f, 0.08f, 0.03f) : *Col;
		if (!L->GetLightColor().Equals(Want, 0.01f)) L->SetLightColor(Want);
		const float Lamp = bDayNight ? (bRed ? 0.35f : Day) : 1.f;
		Apply(L, L->Intensity, Lamp * Xr, [L](float v) { L->SetIntensity(v); });
	}
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		if (ULightComponent* L = It->GetLightComponent())
		{
			Apply(L, L->Intensity, (bDayNight ? Room : 1.f) * Xr, [L](float v) { L->SetIntensity(v); });
		}
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		if (USkyLightComponent* Sky = It->GetLightComponent())
		{
			Apply(Sky, Sky->Intensity, (bDayNight ? Room : 1.f) * Xr, [Sky](float v) { Sky->SetIntensity(v); });
		}
	}
	// Das Zimmer-Foto leuchtet selbst (unlit) und muss mit dem Raumlicht dunkler werden (Tag AE_Zimmer aus ae_aufbau.py)
	if (!RoomMid && !bRoomSearched)
	{
		bRoomSearched = true;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("AE_Zimmer"))) continue;
			if (UStaticMeshComponent* C = It->GetStaticMeshComponent()) RoomMid = C->CreateAndSetMaterialInstanceDynamic(0);
			if (RoomMid) RoomBase = RoomMid->K2_GetScalarParameterValue(TEXT("Brightness"));
		}
	}
	const float RoomWant = RoomBase * (bDayNight ? FMath::Lerp(NightLevel * 0.2f, 1.f, Day) : 1.f); // Fenster nachts fast schwarz
	if (RoomMid && !FMath::IsNearlyEqual(RoomWant, RoomLast, 0.0005f))
	{
		RoomLast = RoomWant;
		RoomMid->SetScalarParameterValue(TEXT("Brightness"), RoomWant);
	}
	if (HeatGlow)
	{
		HeatGlow->SetScalarParameterValue(TEXT("Glow"), bXRay ? 0.f : HeatPower);
	}
	(void)W;
}

// ---------------------------------------------------------------- Bild

void UAntHabitatComponent::UpdateHabitat(const AntSim::SimWorld& W, bool bXRay, float XRayLightScale, float DeltaSeconds)
{
	if (!bBuilt) BuildParts();
	if (!W.Soil.Grid.size.x) return;
	// Lage regelmäßig nachführen (die feste Umgebung der Simulation kann Gegenstände setzen oder verschieben)
	if (!bLayoutDone || --LayoutFrames <= 0) { LayoutFrames = 30; PlaceParts(W); }

	const bool bWantShown = !bXRay;
	if (bWantShown != bShown)
	{
		bShown = bWantShown;
		for (UStaticMeshComponent* C : AllParts) if (C && !Prey.Contains(C)) C->SetVisibility(bShown); // Beute: UpdatePrey
		if (PlantTip) PlantTip->SetVisibility(true);
		if (PlantStem) PlantStem->SetVisibility(true); // bleibt im Röntgenbild, sonst schweben die Blattläuse
	}
	UpdateFill(W);
	Deko->UpdateDeko(W, bShown, DeltaSeconds);

	const AntSim::Habitat& Hb = W.Habitat;
	if (Hb.On)
	{
		Day = bDayNight ? Hb.LampOn() : 1.f;
		bRed = bDayNight && Hb.LightMode == AntSim::HabitatLight::Red;
		HeatPower = FMath::Clamp(Hb.LampPower, 0.f, 1.f);
	}
	else
	{
		Day = bDayNight ? DayLevel(W.Ants.DayPhase(), DawnShare) : 1.f;
		bRed = false;
		HeatPower = 0.3f;
	}
	UpdateLights(W, bXRay, XRayLightScale);

	TextTimer -= DeltaSeconds;
	if (TextTimer <= 0.f)
	{
		TextTimer = 0.25f;
		BuildText(W);
	}
}

void UAntHabitatComponent::BuildText(const AntSim::SimWorld& W)
{
	const AntSim::AntSystem& A = W.Ants;
	const AntSim::Habitat& Hb = W.Habitat;
	const double Days = W.Clock.day; // Koloniezeit (Paket A)
	float Hour = FMath::Fmod(LampOnHour + A.DayPhase() * 24.f, 24.f);
	if (Hb.On) Hour = FMath::Fmod(Hb.DayClock, 24.f);
	const int32 HH = (int32)Hour, MM = (int32)((Hour - HH) * 60.f);
	FString S = FString::Printf(TEXT("Kolonietag %d, %02d:%02d Uhr (Zeitraffer %.0fx)\n"), (int32)Days + 1, HH, MM, W.Clock.timeLapse);
	const TCHAR* LampText = Day > 0.99f ? TEXT("an") : (Day > 0.01f ? TEXT("dämmert") : TEXT("aus"));
	if (Hb.On)
	{
		S += FString::Printf(TEXT("Licht: %s, Lampe %s, heizt %.0f %%\n"), LightName(Hb.LightMode), bRed ? TEXT("rot") : LampText, Hb.LampPower * 100.f);
		if (!W.Year.On)
		{
			S += Hb.IsWinter() ? FString::Printf(TEXT("Winterruhe: noch %.0f Tage (%.1f °C kühler)\n"), Hb.WinterLeft, Hb.SeasonDrop)
			                   : FString(TEXT("Jahreszeit: Saison (keine Winterruhe)\n"));
		}
	}
	else
	{
		S += FString::Printf(TEXT("Lampe %s\n"), LampText);
	}
	if (W.Year.On)
	{
		// Jahreslauf (Paket J): Kalender, Winterruhe, Königin
		static const TCHAR* SeasonNames[] = { TEXT("Winterruhe"), TEXT("Frühling"), TEXT("Sommer"), TEXT("Herbst") };
		const int32 Se = FMath::Clamp(W.Year.Season(W), 0, 3);
		S += FString::Printf(TEXT("Jahreszeit: %s, Tag %.0f im Jahr, %.1f °C kühler als Sommer%s%s\n"),
			SeasonNames[Se], W.Year.DayOfYear(W), -W.Year.TempOffset,
			W.Year.Hibernating ? TEXT(", Kolonie ruht") : TEXT(""),
			W.Year.QueenAlive() ? TEXT("") : TEXT(", Königin tot"));
		S += FString::Printf(TEXT("Eier gelegt %d (gefressen %d), Schwarmflug %d Weibchen / %d Männchen\n"),
			W.Year.EggsLaid, W.Year.EggsEaten, W.Year.FlownGynes, W.Year.FlownMales);
	}

	{
		// Temperatur mitten im Erdblock und an beiden Seiten
		const AntSim::GridInfo g = W.Soil.Grid;
		auto TempAt = [&](float fx, float depthMm) {
			const int wide = g.WallHi(0); // Breite des ersten Terrariums
			const int x = FMath::Clamp((int)(fx * (wide - 1)), 0, wide - 1), z = g.size.z / 2;
			const int col = x + g.size.x * z;
			const int top = W.Soil.InitialHeight.IsCreated() ? W.Soil.InitialHeight[col] : W.Soil.SoilTop;
			const int y = FMath::Clamp(top - (int)(depthMm / (g.cell * 10.f)), 0, g.size.y - 1);
			return Hb.TemperatureAt(W, int3(x, y, z));
		};
		if (Hb.On) S += FString::Printf(TEXT("Raum %.1f °C   "), Hb.RoomTemperature());
		S += FString::Printf(TEXT("Erde: oben %.1f °C, 3 cm %.1f °C, 8 cm %.1f °C\n"), TempAt(0.5f, 0.f), TempAt(0.5f, 30.f), TempAt(0.5f, 80.f));
		S += FString::Printf(TEXT("3 cm tief: links %.1f °C, rechts %.1f °C (Wärmeseite %s)\n"), TempAt(0.05f, 30.f), TempAt(0.95f, 30.f),
			HeatSideSign < 0.f ? TEXT("links") : TEXT("rechts"));
	}

	if (Hb.On && Hb.Items.IsCreated())
	{
		const AntSim::HabitatItem& Su = Hb.Item(AntSim::HabitatItem::SugarWater);
		const AntSim::HabitatItem& Wa = Hb.Item(AntSim::HabitatItem::Water);
		const AntSim::HabitatItem& Pr = Hb.Item(AntSim::HabitatItem::Protein);
		const AntSim::HabitatItem& Pl = Hb.Item(AntSim::HabitatItem::Plant);
		S += FString::Printf(TEXT("Zuckerwasser %.1f µl, Wasser %.1f µl, Eiweiß %.2f mg%s\n"), Su.amount, Wa.amount, Pr.amount,
			Su.endless ? TEXT(" (geht nie aus)") : TEXT(""));
		S += FString::Printf(TEXT("Blattläuse %d, Honigtau bereit %.2f µl\n"), Hb.AphidCount(), Pl.amount);
		if (Hb.Stats.IsCreated() && Hb.Stats.Length() >= AntSim::HabitatStat::Count)
		{
			// HabitatStat::Drinks zählt jeden Schluck je Rechenschritt, das sagt dem Nutzer nichts
			S += FString::Printf(TEXT("Läuse gemolken %d×, gefressen %d, Beute geholt %d×\n"),
				Hb.Stats[AntSim::HabitatStat::Taps], Hb.Stats[AntSim::HabitatStat::AphidsEaten], Hb.Stats[AntSim::HabitatStat::PreyCuts]);
		}
	}
	else if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0)
	{
		S += FString::Printf(TEXT("Zuckerwasser %.0f µl (%.0f %%), Wasser und Eiweiß voll\n"), W.Motion.Food.Sources[0].w, Sugar.Fill * 100.f);
	}
	if (A.TaskCount.IsCreated() && A.TaskCount.Length() > AntSim::Task::Asleep)
	{
		// Arbeitsteilung (Paket B): Ameisen je Aufgabe, nur belegte
		static const TCHAR* TaskNames[AntSim::Task::Count] = {
			TEXT("Ruhe"), TEXT("Königin pflegen"), TEXT("Brutpflege"), TEXT("Larven füttern"), TEXT("Brut tragen"),
			TEXT("Schlupfhilfe"), TEXT("Futter weitergeben"), TEXT("Putzen"), TEXT("Graben"), TEXT("Schutt"),
			TEXT("Bauen"), TEXT("Wache"), TEXT("Kundschaften"), TEXT("Sammeln"), TEXT("Läuse"), TEXT("Wasser") };
		FString Tasks;
		for (int32 t = 0; t < AntSim::Task::Count; t++)
		{
			const int32 N = A.TaskCount[t];
			if (N <= 0) continue;
			if (!Tasks.IsEmpty()) Tasks += TEXT(", ");
			Tasks += FString::Printf(TEXT("%s %d"), TaskNames[t], N);
			if (t == 0 && A.TaskCount[AntSim::Task::Asleep] > 0) Tasks += FString::Printf(TEXT(" (%d schlafen)"), A.TaskCount[AntSim::Task::Asleep]);
		}
		if (!Tasks.IsEmpty()) S += TEXT("Aufgaben: ") + Tasks + TEXT("\n");
	}
	if (!LastKeeper.IsEmpty()) S += TEXT("Zuletzt: ") + LastKeeper;
	CachedText = S;
}

// ---------------------------------------------------------------- Halter

FString UAntHabitatComponent::KeeperHelp()
{
	return TEXT(
		"zucker [-1]         Zuckerwasser auffüllen (-1 = wegnehmen)\n"
		"insekt [0|1|2]      Fruchtfliege / Mehlwurm-Stück / kleine Grille hinlegen (-1 = Eiweiß wegnehmen)\n"
		"wasser [-1]         Wasserschale füllen und feuchte Seite gießen (-1 = Schale leeren)\n"
		"befeuchten          feuchte Seite gießen\n"
		"heizen <°C>         Lampe heizt die Wärmeseite auf so viel °C (0 = Wärme aus)\n"
		"raum <°C>           Raumtemperatur am Tag\n"
		"stoeren [0..1]      Klopfen / Deckel öffnen: Alarm, Brut in die Tiefe\n"
		"winter [Tage]       Winterruhe geben (Standard 90 Tage, 0 = beenden)\n"
		"abfall              Abfall entfernen\n"
		"laeuse [0]          Blattläuse auf die Pflanze setzen (0 = alle entfernen)\n"
		"licht <0..3>        0 Tag/Nacht, 1 immer an, 2 immer aus, 3 Rotlicht\n"
		"endlos <1|0>        Vorräte gehen nie aus (an/aus)\n"
		"vorspulen <tage>    Kolonietage als Bilanz vorspulen (Jahreslauf)");
}

float UAntHabitatComponent::KeeperDefault(const FString& Action)
{
	const FString A = Action.ToLower();
	if (A == TEXT("heizen")) return 28.f;
	if (A == TEXT("raum")) return 24.5f;
	if (A == TEXT("winter")) return 90.f;
	if (A == TEXT("vorspulen")) return 30.f;
	if (A == TEXT("laeuse") || A == TEXT("endlos")) return 1.f;
	return 0.f;
}

FString UAntHabitatComponent::Keeper(AntSim::SimWorld& W, const FString& Action, float Value, bool& bOk)
{
	bOk = true;
	const FString A = Action.ToLower();
	FString Msg;
	AntSim::Habitat& Hb = W.Habitat;
	using KA = AntSim::KeeperAction;

	if (Hb.On)
	{
		// Feste Umgebung der Simulation (Paket H): alle Eingriffe wirken dort
		int Act = -1;
		float V = Value;
		if (A == TEXT("zucker")) { Act = KA::Sugar; Msg = V < 0.f ? TEXT("Zuckerwasser weggenommen.") : TEXT("Zuckerwasser aufgefüllt."); }
		else if (A == TEXT("insekt"))
		{
			Act = KA::Insect;
			Msg = V < 0.f ? TEXT("Eiweiß weggenommen.") : (V >= 2.f ? TEXT("Kleine Grille hingelegt.") : V >= 1.f ? TEXT("Mehlwurm-Stück hingelegt.") : TEXT("Fruchtfliege hingelegt."));
		}
		else if (A == TEXT("wasser") || A == TEXT("befeuchten")) { Act = KA::Water; if (A == TEXT("befeuchten")) V = 1.f; Msg = V < 0.f ? TEXT("Wasserschale geleert.") : TEXT("Wasser aufgefüllt, feuchte Seite gegossen."); }
		else if (A == TEXT("heizen")) { Act = KA::Heat; Msg = V > 0.f ? FString::Printf(TEXT("Wärmeseite auf %.0f °C."), V) : FString(TEXT("Lampe heizt nicht mehr.")); }
		else if (A == TEXT("raum")) { Act = KA::Room; Msg = FString::Printf(TEXT("Raum am Tag %.0f °C."), V); }
		else if (A == TEXT("stoeren")) { Act = KA::Disturb; if (V <= 0.f) V = 1.f; Msg = TEXT("Geklopft: Alarm."); }
		else if (A == TEXT("winter") && W.Year.On)
		{
			// Mit Jahreslauf springt der Kalender auf den Beginn der Abkühlung
			if (V > 0.f) { W.Year.StartWinter(W); Msg = TEXT("Winterruhe beginnt: der Raum kühlt ab."); }
			else { Msg = TEXT("Der Jahreslauf beendet die Winterruhe von selbst (oder: ant.keeper vorspulen <tage>)."); }
			LastKeeper = Msg;
			return Msg;
		}
		else if (A == TEXT("vorspulen"))
		{
			if (!W.Year.On) { bOk = false; Msg = TEXT("Vorspulen braucht den Jahreslauf (year.yearOn = 1)."); }
			else { const float D = V > 0.f ? V : 30.f; W.Year.FastForward(W, D); Msg = FString::Printf(TEXT("%.0f Kolonietage vorgespult."), D); }
			LastKeeper = Msg;
			return Msg;
		}
		else if (A == TEXT("winter")) { Act = KA::Winter; Msg = V > 0.f ? FString::Printf(TEXT("Winterruhe für %.0f Tage."), V) : FString(TEXT("Winterruhe beendet.")); }
		else if (A == TEXT("abfall")) { Act = KA::CleanWaste; Msg = TEXT("Abfall entfernt."); }
		else if (A == TEXT("laeuse")) { Act = KA::Aphids; Msg = V > 0.f ? TEXT("Blattläuse auf die Pflanze gesetzt.") : TEXT("Blattläuse entfernt."); }
		else if (A == TEXT("licht"))
		{
			Act = KA::Light;
			V = (float)FMath::Clamp((int32)V, 0, 3);
			Msg = FString::Printf(TEXT("Licht: %s."), LightName((int)V));
		}
		else if (A == TEXT("endlos")) { Act = KA::Endless; Msg = V > 0.f ? TEXT("Vorräte gehen nie aus.") : TEXT("Vorräte können ausgehen."); }

		if (Act < 0)
		{
			bOk = false;
			Msg = TEXT("Unbekannter Eingriff. Möglich:\n") + KeeperHelp();
		}
		else if (!Hb.Keeper(Act, V))
		{
			bOk = false;
			Msg = TEXT("Geht gerade nicht: ") + Msg;
		}
		LastKeeper = Msg;
		return Msg;
	}

	// Ohne feste Umgebung (habitatOn aus): nur was die Simulation sonst kann
	if (A == TEXT("zucker"))
	{
		if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0 && W.Motion.Food.Settings)
		{
			W.Motion.Food.Sources[0].w = Value < 0.f ? 0.f : W.Motion.Food.Settings->sourceVolume;
			Msg = Value < 0.f ? FString(TEXT("Zuckerwasser weggenommen.")) : FString::Printf(TEXT("Zuckerwasser aufgefüllt (%.0f µl)."), W.Motion.Food.Settings->sourceVolume);
		}
		else { bOk = false; Msg = TEXT("Keine Futterstelle: Ernährung ist aus."); }
	}
	else if (A == TEXT("wasser") || A == TEXT("befeuchten"))
	{
		const AntSim::GridInfo g = W.Soil.Grid;
		const int32 x = FMath::Clamp((int32)(WaterDishPos.X * (g.WallHi(0) - 1)), 0, g.WallHi(0) - 1);
		W.Soil.WaterAt(x, g.size.z / 2, 30, 0.6f);
		Msg = TEXT("Boden gegossen.");
	}
	else if (A == TEXT("heizen"))
	{
		// AAntTerrarium::KeeperAction setzt dafür den Simulationswert tempMean
		Msg = FString::Printf(TEXT("Erde auf im Mittel %.1f °C."), Value);
	}
	else
	{
		bOk = false;
		Msg = FString::Printf(TEXT("'%s' braucht die feste Umgebung (Simulationswert habitatOn = 1)."), *A);
	}
	LastKeeper = Msg;
	return Msg;
}
