#include "AntHabitatComponent.h"
#include "AntDekoComponent.h"
#include "AntLang.h"
#include "AntTerrarium.h"
#include "AntUserSettings.h"
#include "SimSpace.h"

#include "Components/StaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/SpotLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureCube.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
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

	TAutoConsoleVariable<int32> CVarAntUmgebung(TEXT("ant.umgebung"), -1,
		TEXT("Umgebung: 0 = Zimmer, 1 = Natur (Wald, Sonne durch Blaetter), -1 = wie in den Einstellungen"));

	/// Lichtstärken der Umgebung "Natur" als Vielfaches des Zimmers: mehr Sonne und Himmel, wenig Lampe
	/// Draußen gibt es tags nur Sonne und Himmel: Die Schreibtischlampen füllten jeden Schatten, Ameisen sahen wie aufgeklebt
	/// aus (PC-Runde 23). Dafür viel Himmel: Mit 3,5 waren die Wände
	/// links und hinten und Ameisen im Schatten in Runde 24 fast schwarz, mit 6,5 noch der Humus unter dem Gras (Runde 25).
	constexpr float NatureSun = 2.1f, NatureLamp = 0.f, NatureSky = 8.5f, NatureSkyNight = 1.4f;
	/// Das Himmelslicht des Waldfotos ist fast weiß (R/B 1,1 bis 1,2), im Zimmer waren es 1,6: ohne Tönung wirkten Steine und Schatten bläulich
	// Draußen steht die Sonne höher und mehr von vorn als im Zimmer: Seitlich kommt sie an der Erdkante der Landschaft nicht
	// vorbei (Felder von Umland.cpp, unter 45 Grad geschnitten) und warf eine gerade, harte Schattenkante quer über die Erde
	// (PC-Runde 20). Gleiche Richtung in BLAETTER_HLSL (ae_aufbau.py).
	const FVector NatureSunDir(0.566, -0.252, -0.784);
	/// Schatten fast neutral, die Sonne nur leicht warm: Prüfer nannten alles "honiggelb" (Runde 23 und 24)
	const FLinearColor NatureSkyTint(1.f, 0.99f, 0.97f), NatureSunTint(0.97f, 1.06f, 1.26f);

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
		case AntSim::HabitatLight::On: return AE_STR("immer an", "always on");
		case AntSim::HabitatLight::Off: return AE_STR("immer aus", "always off");
		case AntSim::HabitatLight::Red: return AE_STR("Rotlicht", "red light");
		default: return AE_STR("Tag/Nacht", "day/night");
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
	TextTimer = 0.f; // Texte gleich neu, nicht die der vorigen Kolonie
	if (Deko) Deko->ResetLayout();
}

float UAntHabitatComponent::MossLift(const FVector& Eye) const
{
	return Deko ? Deko->MossLift(Eye) : 0.f;
}

bool UAntHabitatComponent::ShowBruch(const Deko::Bruch* B, int32& Step)
{
	return Deko && Deko->ShowBruch(B, Step);
}

void UAntHabitatComponent::DropBruch() { if (Deko) Deko->DropBruch(); }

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
	UMaterialInterface* PlantMat = LoadMat(TEXT("M_Pflanze"), FLinearColor(0.12f, 0.35f, 0.08f));
	UMaterialInterface* MatMat = LoadMat(TEXT("M_Heizmatte"), FLinearColor(0.08f, 0.02f, 0.015f));

	MakeDish(Sugar, TEXT("Zucker"), false, DishMat, SugarMat);
	MakeDish(Water, TEXT("Wasser"), true, DishMat, WaterMat);
	MakeDish(Sugar2, TEXT("Zucker2"), false, DishMat, SugarMat);
	UStaticMesh* Slate = Deko->LoadPart(TEXT("SM_Teller")); // flacher Stein statt Teller
	bStonePlate = Slate != nullptr;
	Plate = AddPart(TEXT("Teller_Eiweiss"), Slate ? Slate : CylMesh.Get(), Slate ? nullptr : DishMat);
	// Blattlauspflanze: Stängel und Blätter (Blätter nur als Bild; die Läuse zeichnet die Lebewesen-Komponente)
	UStaticMesh* Nettle = Deko->LoadPart(TEXT("SM_Laeuseblatt")); // Blätter der Brennnessel mit echter Dicke
	if (!Nettle) Nettle = Deko->LoadPart(TEXT("SM_Laeusepflanze"));
	bRealPlant = Nettle != nullptr;
	PlantStem = AddPart(TEXT("Pflanze_Staengel"), bRealPlant ? Nettle : CylMesh.Get(), bRealPlant ? nullptr : PlantMat);
	if (bRealPlant) Deko->AddLeaves(PlantStem.Get());                    // Blätter zittern im Luftzug, der Stängel mit den Läusen steht still
	if (UStaticMesh* Stalk = Deko->LoadPart(TEXT("SM_Laeusestiel"))) PlantStalk = AddPart(TEXT("Pflanze_Stiel"), Stalk, nullptr);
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
		// Gebacken mit 1,1 mm Stängelradius und 6 cm Höhe; die Läuse sitzen auf den unteren 2,5 cm
		const float S = StemR / 0.11f;
		PlantStem->SetRelativeTransform(Deko->Place(FQuat::Identity, PlantUe, FVector(S, S, 1.f)));
		if (PlantStalk) PlantStalk->SetRelativeTransform(PlantStem->GetRelativeTransform());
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
		const float MatLo = W.Ants.Settings ? W.Ants.Settings->habitat.matBottom : 0.1f, MatHi = W.Ants.Settings ? W.Ants.Settings->habitat.matTop : 0.42f;
		UStaticMesh* const Shape = g.Round() && HeatRound ? HeatRound.Get() : BoxMesh.Get();
		if (HeatMat->GetStaticMesh() != Shape)
		{
			HeatMat->SetStaticMesh(Shape);
			HeatMat->SetMaterial(0, HeatGlow);
		}
		// Maße für die Zeichnung der Folie (M_Heizmatte): Unter- und Oberkante, halbe Breite
		HeatGlow->SetScalarParameterValue(TEXT("Unten"), MatLo * SoilH);
		HeatGlow->SetScalarParameterValue(TEXT("Oben"), MatHi * SoilH);
		HeatGlow->SetScalarParameterValue(TEXT("Halb"), Shape != BoxMesh ? 4.34f * g.roundR * g.cell / 8.77f : Dp * (g.Round() ? 0.125f : 0.35f));
		if (Shape != BoxMesh)
		{
			// rundes Glas: Matte folgt der Wölbung (gebacken links, Mitte = Achse des Glases, Innenradius 8,77 cm)
			const AntSim::float2 Ax = g.Axis(0.f);
			const float S = g.roundR * g.cell / 8.77f;
			const FQuat Turn(FVector::UpVector, HeatSideSign > 0.f ? PI : 0.f);
			// gebacken von 1,2 bis 9,6 cm Höhe: auf Unter- und Oberkante der Simulation strecken
			const float K = (MatHi - MatLo) * SoilH / 8.4f;
			HeatMat->SetRelativeTransform(Deko->Place(Turn, CellToUe(W, Ax.x, (MatLo * SoilH - 1.2f * K) / g.cell, Ax.y), FVector(S, S, K)));
		}
		else
		{
			HeatMat->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
			HeatMat->SetRelativeLocation(SimSpace::ToUE(float3(HeatSideSign * (Wd * 0.5f + 0.4f), SoilH * 0.5f * (MatLo + MatHi), 0.f)));
			HeatMat->SetRelativeScale3D(FVector(Dp * (g.Round() ? 0.25f : 0.7f), 0.15f, // rundes Glas: schmal, sonst stehen die Kanten ab
				 SoilH * (MatHi - MatLo)) / BasicSize);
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

	Sugar2.Fill = bSugar2 ? ItemFill(AntSim::HabitatItem::SugarWater2, 1.f) : 0.f;
	if (Sugar2.Bottom) Sugar2.Bottom->SetVisibility(bShown && bSugar2);
	for (UStaticMeshComponent* C : Sugar2.Rim) if (C) C->SetVisibility(bShown && bSugar2);

	// Mit Bach (UAntDekoComponent::PlaceStream) gibt es keine Wasserschale
	const bool bDish = bShown && !W.Habitat.HasStream();
	if (Water.Bottom) Water.Bottom->SetVisibility(bDish);
	for (UStaticMeshComponent* C : Water.Rim) if (C) C->SetVisibility(bDish);

	for (FDish* D : { &Sugar, &Water, &Sugar2 })
	{
		if (!D->Liquid) continue;
		const float Full = FMath::Max(0.02f, D->Depth - 0.05f + (D->bLevel ? 0.f : D->RimUp * 0.5f)); // ab Schalenboden (0,5 mm dick)
		const float H = FMath::Max(0.01f, Full * D->Fill);
		D->Liquid->SetVisibility(bShown && D->Fill > 0.005f && !(D == &Water && W.Habitat.HasStream()));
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
	for (TActorIterator<ASpotLight> It(World); It && !First; ++It)
	{
		if (!It->ActorHasTag(TEXT("AE_Aufhellung"))) First = *It; // nicht das schwache Licht hinten
	}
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

void UAntHabitatComponent::ShowNature(bool bOn)
{
	UWorld* World = GetWorld();
	if (!World || !RoomBall) return;
	auto Load = [](const TCHAR* Name) {
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), AAntTerrarium::MaterialFolder, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	UMaterialInterface* Back = bOn ? Load(TEXT("M_Natur")) : RoomMaterial.Get();
	bNature = bOn; // auch wenn etwas fehlt: nicht jedes Bild neu suchen
	if (!Back) { UE_LOG(LogTemp, Warning, TEXT("Umgebung Natur fehlt noch: Szene mit ae_aufbau.py neu aufbauen")); return; }
	bNatureLit = bOn;
	RoomMid = UMaterialInstanceDynamic::Create(Back, this);
	RoomBall->SetMaterial(0, RoomMid);
	RoomBase = RoomMid->K2_GetScalarParameterValue(TEXT("Brightness"));
	RoomLast = -1.f;
	RoomTone = FLinearColor(0.f, 0.f, 0.f); // neu setzen
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		USkyLightComponent* Sky = It->GetLightComponent();
		if (!Sky) continue;
		if (!RoomSky)
		{
			RoomSky = Sky->Cubemap;
			RoomSkyColor = Sky->GetLightColor();
		}
		Sky->SetLightColor(bOn ? RoomSkyColor * NatureSkyTint : RoomSkyColor);
		UTextureCube* Cube = bOn ? LoadObject<UTextureCube>(nullptr, TEXT("/Game/AntsEverywhere/Texturen/T_Natur_HDRI.T_Natur_HDRI"), nullptr, LOAD_NoWarn | LOAD_Quiet) : RoomSky.Get();
		if (Cube) Sky->SetCubemap(Cube);
	}
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		ULightComponent* L = It->GetLightComponent();
		if (!L) continue;
		if (!bSunRot) { RoomSunRot = L->GetComponentRotation(); bSunRot = true; }
		L->SetWorldRotation(bOn ? FRotationMatrix::MakeFromX(NatureSunDir).Rotator() : RoomSunRot);
		L->SetLightFunctionMaterial(bOn ? Load(TEXT("M_Blaetterlicht")) : nullptr);
	}
	if (AAntTerrarium* T = Cast<AAntTerrarium>(GetOwner())) T->SetNature(bOn);
}

void UAntHabitatComponent::UpdateLights(const AntSim::SimWorld& W, bool bXRay, float XRayLightScale)
{
	UWorld* World = GetWorld();
	if (!World) return;
	const float Xr = bXRay ? XRayLightScale : RoomDim;
	if (RoomBall)
	{
		const int32 Forced = CVarAntUmgebung.GetValueOnGameThread();
		const UAntUserSettings* Settings = UAntUserSettings::Get();
		const bool bWant = Forced >= 0 ? Forced > 0 : Settings && Settings->IsNature();
		if (bWant != bNature) ShowNature(bWant);
	}
	const float Room = FMath::Lerp(NightLevel, 1.f, Day);
	const bool bOut = bNatureLit && !bXRay; // im Röntgenbild gilt überall dasselbe Licht
	// Offene Erde liegt draußen im lichten Schatten: Die harte Sonne warf vom Rand der Grube eckige Schlagschatten quer über
	// Boden und Kammern (PC-Runde 26, 105_links). Weniger und weicher von der Sonne, dafür mehr vom Himmel.
	const AAntTerrarium* Pit = Cast<AAntTerrarium>(GetOwner());
	const float Shade = Pit && bOut && !bRed ? FMath::Clamp((1.f - RoomDim) / FMath::Max(1.f - Pit->NestRoomScale, 0.05f), 0.f, 1.f) : 0.f;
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
		const float Lamp = bDayNight ? (bRed ? 0.97f : Day) : 1.f;
		Apply(L, L->Intensity, Lamp * Xr * (bOut && !bRed ? NatureLamp : 1.f), [L](float v) { L->SetIntensity(v); });
	}
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		if (ULightComponent* L = It->GetLightComponent())
		{
			// Nachts scheint der Mond durchs Fenster: schwach und bläulich, sonst sähe man gar nichts. Bei Rotlicht bleibt es rot.
			const FLinearColor* Col = BaseColor.Find(L);
			if (!Col) Col = &BaseColor.Add(L, L->GetLightColor());
			const FLinearColor Moon = bOut ? FLinearColor(0.60f, 0.74f, 1.f) : FLinearColor(0.34f, 0.54f, 1.f); // draußen war die Erdwand nachts knallblau (Runde 25)
			const FLinearColor Warm = bOut && !bRed ? *Col * NatureSunTint : *Col;
			const FLinearColor Blue = bDayNight && !bRed ? FMath::Lerp(Moon, Warm, Day) : Warm;
			if (!L->GetLightColor().Equals(Blue, 0.01f)) L->SetLightColor(Blue);
			const float Window = bRed ? Room * 0.145f : FMath::Lerp(MoonLevel, 1.f, Day); // 0,145: das Fenster ist stark, es soll das Rot nicht verwässern; nur die Lampe wurde nach PC-Runde 14 heller (war 18 von 255)
			if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(L))
			{
				if (SunAngle <= 0.f) SunAngle = Sun->LightSourceAngle;
				const float Angle = Shade > 0.5f ? 6.f : SunAngle; // in einem Schritt: Jede Änderung legt das Licht neu an
				if (!FMath::IsNearlyEqual(Sun->LightSourceAngle, Angle, 0.01f)) Sun->SetLightSourceAngle(Angle);
			}
			Apply(L, L->Intensity, (bDayNight ? Window : 1.f) * Xr * FMath::Lerp(1.f, 0.55f, Shade) * (bOut ? FMath::Lerp(1.25f, NatureSun, Day) : 1.f), [L](float v) { L->SetIntensity(v); });
		}
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		if (USkyLightComponent* Sky = It->GetLightComponent())
		{
			// Sitzt die Kamera im Nest, spiegelte sich der Himmel durch die Erde hindurch als weißer Saum in den Ameisen (PC-Runde 23)
			const AAntTerrarium* Nest = Cast<AAntTerrarium>(GetOwner());
			const float Cave = Nest ? FMath::Lerp(1.f, 0.12f, Nest->Inside) : 1.f;
			Apply(Sky, Sky->Intensity, Cave * (bDayNight ? Room : 1.f) * Xr * FMath::Lerp(1.f, 1.4f, Shade) * (bOut ? FMath::Lerp(NatureSkyNight, NatureSky, bRed ? 0.f : Day) : 1.f), [Sky](float v) { Sky->SetIntensity(v); });
		}
	}
	// Das Zimmer-Foto leuchtet selbst (unlit) und muss mit dem Raumlicht dunkler werden (Tag AE_Zimmer aus ae_aufbau.py)
	if (!RoomMid && !bRoomSearched)
	{
		bRoomSearched = true;
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("AE_Zimmer"))) continue;
			if (UStaticMeshComponent* C = It->GetStaticMeshComponent())
			{
				RoomBall = C;
				RoomMaterial = C->GetMaterial(0);
				RoomMid = C->CreateAndSetMaterialInstanceDynamic(0);
			}
			if (RoomMid) RoomBase = RoomMid->K2_GetScalarParameterValue(TEXT("Brightness"));
		}
	}
	const float RoomWant = RoomBase * (bDayNight ? FMath::Lerp(NightRoom, 1.f, Day) : 1.f) * RoomDim; // nachts nur noch zu ahnen
	if (RoomMid && bNatureLit)
	{
		// Der Wald im Hintergrund nimmt die Farbe des Lichts an: nachts eine Spur bläulich (0,48/0,66/1 war in Runde 26 noch knallblau), bei Rotlicht rot (blieb in Runde 20 gelblich)
		const FLinearColor Tone = bRed ? FLinearColor(0.60f, 0.05f, 0.03f) : FMath::Lerp(FLinearColor(0.78f, 0.87f, 1.f), FLinearColor(1.f, 1.f, 1.f), bDayNight ? Day : 1.f);
		if (!Tone.Equals(RoomTone, 0.01f)) { RoomTone = Tone; RoomMid->SetVectorParameterValue(TEXT("Licht"), Tone); }
	}
	if (RoomMid && !FMath::IsNearlyEqual(RoomWant, RoomLast, 0.0005f))
	{
		RoomLast = RoomWant;
		RoomMid->SetScalarParameterValue(TEXT("Brightness"), RoomWant);
		if (AAntTerrarium* T = Cast<AAntTerrarium>(GetOwner())) T->SetRoomLight(RoomWant); // Spiegelbild des Zimmers in den Scheiben
	}
	if (HeatGlow)
	{
		HeatGlow->SetScalarParameterValue(TEXT("Glow"), bXRay ? 0.f : HeatPower);
	}
	(void)W;
}

// ---------------------------------------------------------------- Bild

void UAntHabitatComponent::UpdateHabitat(AntSim::SimWorld& W, bool bXRay, float XRayLightScale, float DeltaSeconds, float RoomScale)
{
	RoomDim = RoomScale;
	if (!bBuilt) BuildParts();
	if (!W.Soil.Grid.size.x) return;
	// Lage regelmäßig nachführen (die feste Umgebung der Simulation kann Gegenstände setzen oder verschieben)
	if (!bLayoutDone || --LayoutFrames <= 0) { LayoutFrames = 30; PlaceParts(W); }

	const bool bWantShown = !bXRay;
	if (bWantShown != bShown)
	{
		bShown = bWantShown;
		for (UStaticMeshComponent* C : AllParts) if (C) C->SetVisibility(bShown);
		if (PlantTip) PlantTip->SetVisibility(true);
		if (PlantStalk) PlantStalk->SetVisibility(true);
		if (PlantStem) PlantStem->SetVisibility(true); // bleibt im Röntgenbild, sonst schweben die Blattläuse
	}
	if (HeatMat && HeatMat->GetVisibleFlag() != (bShown && !bNatureLit)) HeatMat->SetVisibility(bShown && !bNatureLit); // draußen klebt keine Heizmatte an der Erde
	UpdateFill(W);
	const AAntTerrarium* T = Cast<AAntTerrarium>(GetOwner());
	if (Plate)
	{
		// Der Teller ist nur eine flache Platte: Liegt er über dem geöffneten Nest, fehlt er so lange wie die Erde darunter
		const AntSim::CutInfo Cut = T ? T->CurrentCut() : AntSim::CutInfo();
		bool bGone = false;
		for (int32 a = 0; a < 5 && Cut.open; a++)
		{
			const AntSim::int3 At = W.Soil.Grid.WorldToCell(SimSpace::ToSim(ProteinUe + FVector(a == 1 ? PlateR : a == 2 ? -PlateR : 0.f, a == 3 ? PlateR : a == 4 ? -PlateR : 0.f, -0.15f)));
			bGone |= W.Soil.Grid.InBounds(At) && Cut.IsCut(At, W.Soil.Grid.size);
		}
		if (Plate->GetVisibleFlag() != (bShown && !bGone)) Plate->SetVisibility(bShown && !bGone);
	}
	Deko->UpdateDeko(W, T ? T->CurrentCut() : AntSim::CutInfo(), bShown, DeltaSeconds);
	if (T)
		Deko->UpdateUmland(W, T->CurrentCut(), bShown && bNatureLit, T->SandMaterial, T->NatureGroundWorldZ() - (float)T->GetActorLocation().Z);

	const AntSim::Habitat& Hb = W.Habitat;
	if (Hb.On)
	{
		Day = bDayNight ? Hb.LampOn() : 1.f;
		bRed = bDayNight && Hb.LightMode == AntSim::HabitatLight::Red;
		HeatPower = FMath::Clamp(Hb.MatPower, 0.f, 1.f);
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
	FString S = AE_FMT("Kolonietag %d, %02d:%02d Uhr (Zeitraffer %.0fx)\n", "Colony day %d, %02d:%02d (time lapse %.0fx)\n", (int32)Days + 1, HH, MM, W.Clock.timeLapse);
	const TCHAR* LampText = Day > 0.99f ? AE_STR("an", "on") : (Day > 0.01f ? AE_STR("dämmert", "dimming") : AE_STR("aus", "off"));
	if (Hb.On)
	{
		S += AE_FMT("Licht: %s, Lampe %s, heizt %.0f %%, Heizmatte %.0f %%\n", "Light: %s, lamp %s, heating %.0f %%, heat mat %.0f %%\n", LightName(Hb.LightMode), bRed ? AE_STR("rot", "red") : LampText, Hb.LampPower * 100.f, Hb.MatPower * 100.f);
		if (!W.Year.On)
		{
			S += Hb.IsWinter() ? AE_FMT("Winterruhe: noch %.0f Tage (%.1f °C kühler)\n", "Hibernation: %.0f days left (%.1f °C cooler)\n", Hb.WinterLeft, Hb.SeasonDrop)
			                   : FString(AE_STR("Jahreszeit: Saison (keine Winterruhe)\n", "Season: active (no hibernation)\n"));
		}
	}
	else
	{
		S += AE_FMT("Lampe %s\n", "Lamp %s\n", LampText);
	}
	if (W.Year.On)
	{
		// Jahreslauf (Paket J): Kalender, Winterruhe, Königin
		static const FAntText SeasonNames[] = { AE_TEXT("Winterruhe", "Hibernation"), AE_TEXT("Frühling", "Spring"), AE_TEXT("Sommer", "Summer"), AE_TEXT("Herbst", "Fall") };
		const int32 Se = FMath::Clamp(W.Year.Season(W), 0, 3);
		S += AE_FMT("Jahreszeit: %s, Tag %.0f im Jahr, %.1f °C kühler als Sommer%s%s\n", "Season: %s, day %.0f of the year, %.1f °C cooler than summer%s%s\n",
			*SeasonNames[Se], W.Year.DayOfYear(W), -W.Year.TempOffset,
			W.Year.Hibernating ? AE_STR(", Kolonie ruht", ", colony is resting") : TEXT(""),
			W.Year.QueenAlive() ? TEXT("") : AE_STR(", Königin tot", ", queen dead"));
		S += AE_FMT("Eier gelegt %d (gefressen %d), Schwarmflug %d Weibchen / %d Männchen\n", "Eggs laid %d (eaten %d), nuptial flight %d females / %d males\n",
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
		if (Hb.On) S += AE_FMT("Raum %.1f °C   ", "Room %.1f °C   ", Hb.RoomTemperature());
		S += AE_FMT("Erde: oben %.1f °C, 3 cm %.1f °C, 8 cm %.1f °C\n", "Soil: top %.1f °C, 3 cm %.1f °C, 8 cm %.1f °C\n", TempAt(0.5f, 0.f), TempAt(0.5f, 30.f), TempAt(0.5f, 80.f));
		S += AE_FMT("3 cm tief: links %.1f °C, rechts %.1f °C (Wärmeseite %s)\n", "3 cm deep: left %.1f °C, right %.1f °C (warm side %s)\n", TempAt(0.05f, 30.f), TempAt(0.95f, 30.f),
			HeatSideSign < 0.f ? AE_STR("links", "left") : AE_STR("rechts", "right"));
	}

	if (Hb.On && Hb.Items.IsCreated())
	{
		const AntSim::HabitatItem& Su = Hb.Item(AntSim::HabitatItem::SugarWater);
		const AntSim::HabitatItem& Wa = Hb.Item(AntSim::HabitatItem::Water);
		const AntSim::HabitatItem& Pr = Hb.Item(AntSim::HabitatItem::Protein);
		const AntSim::HabitatItem& Pl = Hb.Item(AntSim::HabitatItem::Plant);
		S += AE_FMT("Zuckerwasser %.1f µl, Wasser %.1f µl, Eiweiß %.2f mg%s\n", "Sugar water %.1f µl, water %.1f µl, protein %.2f mg%s\n", Su.amount, Wa.amount, Pr.amount,
			Su.endless ? AE_STR(" (geht nie aus)", " (never runs out)") : TEXT(""));
		if (Hb.Treat()) S += AE_STR("Frischer Honigtropfen: Er lockt gerade das ganze Nest.\n", "Fresh honey drop: it is drawing out the whole nest.\n");
		S += AE_FMT("Blattläuse %d, Honigtau bereit %.2f µl\n", "Aphids %d, honeydew ready %.2f µl\n", Hb.AphidCount(), Pl.amount);
		if (Hb.Stats.IsCreated() && Hb.Stats.Length() >= AntSim::HabitatStat::Count)
		{
			// HabitatStat::Drinks zählt jeden Schluck je Rechenschritt, das sagt dem Nutzer nichts
			S += AE_FMT("Läuse gemolken %d×, gefressen %d, Beute geholt %d×\n", "Aphids milked %d×, eaten %d, prey collected %d×\n",
				Hb.Stats[AntSim::HabitatStat::Taps], Hb.Stats[AntSim::HabitatStat::AphidsEaten], Hb.Stats[AntSim::HabitatStat::PreyCuts]);
		}
	}
	else if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0)
	{
		S += AE_FMT("Zuckerwasser %.0f µl (%.0f %%), Wasser und Eiweiß voll\n", "Sugar water %.0f µl (%.0f %%), water and protein full\n", W.Motion.Food.Sources[0].w, Sugar.Fill * 100.f);
	}
	if (A.TaskCount.IsCreated() && A.TaskCount.Length() > AntSim::Task::Asleep)
	{
		// Arbeitsteilung (Paket B): Ameisen je Aufgabe, nur belegte
		static const FAntText TaskNames[AntSim::Task::Count] = {
			AE_TEXT("Ruhe", "resting"), AE_TEXT("Königin pflegen", "tending the queen"), AE_TEXT("Brutpflege", "brood care"), AE_TEXT("Larven füttern", "feeding larvae"), AE_TEXT("Brut tragen", "carrying brood"),
			AE_TEXT("Schlupfhilfe", "helping callows emerge"), AE_TEXT("Futter weitergeben", "sharing food"), AE_TEXT("Putzen", "grooming"), AE_TEXT("Graben", "digging"), AE_TEXT("Schutt", "clearing debris"),
			AE_TEXT("Bauen", "building"), AE_TEXT("Wache", "guarding"), AE_TEXT("Kundschaften", "scouting"), AE_TEXT("Sammeln", "foraging"), AE_TEXT("Läuse", "aphids"), AE_TEXT("Wasser", "water") };
		FString Tasks;
		for (int32 t = 0; t < AntSim::Task::Count; t++)
		{
			const int32 N = A.TaskCount[t];
			if (N <= 0) continue;
			if (!Tasks.IsEmpty()) Tasks += TEXT(", ");
			Tasks += FString::Printf(TEXT("%s %d"), *TaskNames[t], N);
			if (t == 0 && A.TaskCount[AntSim::Task::Asleep] > 0) Tasks += AE_FMT(" (%d schlafen)", " (%d asleep)", A.TaskCount[AntSim::Task::Asleep]);
		}
		if (!Tasks.IsEmpty()) S += AE_STR("Aufgaben: ", "Tasks: ") + Tasks + TEXT("\n");
	}
	if (!LastKeeper.IsEmpty()) S += AE_STR("Zuletzt: ", "Last: ") + LastKeeper;
	CachedText = S;
}

// ---------------------------------------------------------------- Halter

FString UAntHabitatComponent::KeeperHelp()
{
	return TEXT( // nur Konsole
		"zucker [-1]         frischen Honigtropfen geben, er lockt das Nest rund 7 Minuten (-1 = Zucker wegnehmen)\n"
		"insekt [0|1|2]      Fruchtfliege / Mehlwurm-Stück / kleine Grille hinlegen (-1 = Eiweiß wegnehmen)\n"
		"wasser [-1]         Wasserschale füllen und feuchte Seite gießen (-1 = Schale leeren)\n"
		"befeuchten          feuchte Seite gießen\n"
		"heizen <°C>         Lampe heizt die Wärmeseite auf so viel °C (0 = Wärme aus)\n"
		"raum <°C>           Raumtemperatur am Tag\n"
		"stoeren [0..1]      Klopfen / Deckel öffnen: Alarm, Brut in die Tiefe\n"
		"winter [0]          Winterruhe geben, Dauer nach dem Jahreskalender (0 = beenden)\n"
		"abfall              Abfall entfernen\n"
		"laeuse [0]          Blattläuse auf die Pflanze setzen (0 = alle entfernen)\n"
		"marienkaefer [0]    Marienkäfer an die Läuse fliegen lassen (0 = verscheuchen)\n"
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
	if (A == TEXT("laeuse") || A == TEXT("marienkaefer") || A == TEXT("endlos")) return 1.f;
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
		if (A == TEXT("zucker")) { Act = KA::Sugar; Msg = V < 0.f ? AE_STR("Zuckerwasser weggenommen.", "Sugar water removed.") : AE_STR("Ein frischer Honigtropfen! Gleich rücken viele aus.", "A fresh honey drop! Many ants will soon head out."); }
		else if (A == TEXT("insekt"))
		{
			Act = KA::Insect;
			Msg = V < 0.f ? AE_STR("Eiweiß weggenommen.", "Protein removed.") : (V >= 3.f ? AE_STR("Tote Grille hingelegt.", "Dead cricket placed.") : V >= 2.f ? AE_STR("Kleine Grille hingelegt.", "Small cricket placed.") : V >= 1.f ? AE_STR("Mehlwurm-Stück hingelegt.", "Mealworm piece placed.") : AE_STR("Fruchtfliege hingelegt.", "Fruit fly placed."));
		}
		else if (A == TEXT("wasser") || A == TEXT("befeuchten")) { Act = KA::Water; if (A == TEXT("befeuchten")) V = 1.f; Msg = V < 0.f ? AE_STR("Wasser weggenommen (der Bach fließt immer weiter).", "Water removed (the stream always keeps flowing).") : AE_STR("Wasser aufgefüllt, feuchte Seite gegossen.", "Water refilled, moist side watered."); }
		else if (A == TEXT("heizen")) { Act = KA::Heat; Msg = V > 0.f ? AE_FMT("Wärmeseite auf %.0f °C.", "Warm side set to %.0f °C.", V) : FString(AE_STR("Lampe heizt nicht mehr.", "The lamp no longer heats.")); }
		else if (A == TEXT("raum")) { Act = KA::Room; Msg = AE_FMT("Raum am Tag %.0f °C.", "Room set to %.0f °C by day.", V); }
		else if (A == TEXT("stoeren")) { Act = KA::Disturb; if (V <= 0.f) V = 1.f; Msg = AE_STR("Geklopft: Alarm.", "Knocked: alarm."); }
		else if (A == TEXT("winter") && W.Year.On)
		{
			// Mit Jahreslauf springt der Kalender auf den Beginn der Abkühlung
			if (V > 0.f) { W.Year.StartWinter(W); Msg = AE_STR("Winterruhe beginnt: der Raum kühlt ab.", "Hibernation begins: the room is cooling down."); }
			else { W.Year.EndWinter(W); Msg = AE_STR("Winterruhe beendet: es wird wieder warm.", "Hibernation over: it is getting warm again."); }
			LastKeeper = Msg;
			return Msg;
		}
		else if (A == TEXT("vorspulen"))
		{
			if (!W.Year.On) { bOk = false; Msg = AE_STR("Vorspulen braucht den Jahreslauf (year.yearOn = 1).", "Skipping days needs the yearly cycle (year.yearOn = 1)."); }
			else { const float D = V > 0.f ? V : 30.f; W.Year.FastForward(W, D); Msg = AE_FMT("%.0f Kolonietage vorgespult.", "Skipped %.0f colony days.", D); }
			LastKeeper = Msg;
			return Msg;
		}
		else if (A == TEXT("winter")) { Act = KA::Winter; Msg = V > 0.f ? AE_FMT("Winterruhe für %.0f Tage.", "Hibernation for %.0f days.", V) : FString(AE_STR("Winterruhe beendet.", "Hibernation ended.")); }
		else if (A == TEXT("abfall")) { Act = KA::CleanWaste; Msg = AE_STR("Abfall entfernt.", "Waste removed."); }
		else if (A == TEXT("laeuse")) { Act = KA::Aphids; Msg = V > 0.f ? AE_STR("Blattläuse auf die Pflanze gesetzt.", "Aphids placed on the plant.") : AE_STR("Blattläuse entfernt.", "Aphids removed."); }
		else if (A == TEXT("marienkaefer")) { Act = KA::Beetle; Msg = V > 0.f ? AE_STR("Ein Marienkäfer fliegt an.", "A ladybug is flying in.") : AE_STR("Marienkäfer verscheucht.", "Ladybug chased away."); }
		else if (A == TEXT("licht"))
		{
			Act = KA::Light;
			V = (float)FMath::Clamp((int32)V, 0, 3);
			Msg = AE_FMT("Licht: %s.", "Light: %s.", LightName((int)V));
		}
		else if (A == TEXT("endlos")) { Act = KA::Endless; Msg = V > 0.f ? AE_STR("Vorräte gehen nie aus.", "Supplies never run out.") : AE_STR("Vorräte können ausgehen.", "Supplies can run out."); }

		if (Act < 0)
		{
			bOk = false;
			Msg = AE_STR("Unbekannter Eingriff. Möglich:\n", "Unknown action. Available:\n") + KeeperHelp();
		}
		else if (!Hb.Keeper(Act, V))
		{
			bOk = false;
			Msg = AE_STR("Geht gerade nicht: ", "Not possible right now: ") + Msg;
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
			Msg = Value < 0.f ? FString(AE_STR("Zuckerwasser weggenommen.", "Sugar water removed.")) : AE_FMT("Zuckerwasser aufgefüllt (%.0f µl).", "Sugar water refilled (%.0f µl).", W.Motion.Food.Settings->sourceVolume);
		}
		else { bOk = false; Msg = AE_STR("Keine Futterstelle: Ernährung ist aus.", "No feeding site: nutrition is off."); }
	}
	else if (A == TEXT("wasser") || A == TEXT("befeuchten"))
	{
		const AntSim::GridInfo g = W.Soil.Grid;
		const int32 x = FMath::Clamp((int32)(WaterDishPos.X * (g.WallHi(0) - 1)), 0, g.WallHi(0) - 1);
		W.Soil.WaterAt(x, g.size.z / 2, 30, 0.6f);
		Msg = AE_STR("Boden gegossen.", "Soil watered.");
	}
	else if (A == TEXT("heizen"))
	{
		// AAntTerrarium::KeeperAction setzt dafür den Simulationswert tempMean
		Msg = AE_FMT("Erde auf im Mittel %.1f °C.", "Soil set to %.1f °C on average.", Value);
	}
	else
	{
		bOk = false;
		Msg = AE_FMT("'%s' braucht die feste Umgebung (Simulationswert habitatOn = 1).", "'%s' needs the fixed environment (simulation value habitatOn = 1).", *A);
	}
	LastKeeper = Msg;
	return Msg;
}
