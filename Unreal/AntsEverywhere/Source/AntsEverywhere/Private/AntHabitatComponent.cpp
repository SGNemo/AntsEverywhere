#include "AntHabitatComponent.h"
#include "AntTerrarium.h"
#include "SimSpace.h"

#include "Components/StaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/SpotLight.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#include "antsim/SimWorld.h"

using AntSim::float3;
using AntSim::float4;
using AntSim::int3;

namespace
{
	constexpr float BasicSize = 100.f; // Engine-BasicShapes: 1 m Kantenlänge/Durchmesser, Mitte im Ursprung
	constexpr int32 RimSegments = 14;

	float Smooth01(float x) { x = FMath::Clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }

	/// Tageszeit 0..1 -> Lampe 0..1 mit weichem Übergang an beiden Enden (0 = an, 0,5 = aus).
	float DayLevel(float phase, float dawn)
	{
		dawn = FMath::Max(dawn, 0.001f);
		if (phase < 0.5f) return Smooth01(phase / dawn) * Smooth01((0.5f - phase) / dawn);
		return 0.f;
	}
}

UAntHabitatComponent::UAntHabitatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

// ---------------------------------------------------------------- Teile

UMaterialInterface* UAntHabitatComponent::LoadMat(const TCHAR* Name, const FLinearColor& Fallback, float Opacity)
{
	const FString Path = FString::Printf(TEXT("%s/%s.%s"), AAntTerrarium::MaterialFolder, Name, Name);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) return M;
	// Material fehlt (Aufbau-Skript noch nicht gelaufen): einfache Farbe auf dem Engine-Grundmaterial
	if (!BasicMat) return nullptr;
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(BasicMat, this);
	D->SetVectorParameterValue(TEXT("Color"), Fallback);
	Mids.Add(D);
	(void)Opacity;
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

void UAntHabitatComponent::BuildParts()
{
	bBuilt = true;
	CylMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	SphMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	BoxMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	BasicMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!CylMesh || !SphMesh || !BoxMesh) return;

	UMaterialInterface* Dish = LoadMat(TEXT("M_Schale"), FLinearColor(0.85f, 0.85f, 0.82f));
	UMaterialInterface* Sugar = LoadMat(TEXT("M_Zuckerwasser"), FLinearColor(0.75f, 0.45f, 0.08f));
	UMaterialInterface* Water = LoadMat(TEXT("M_Wasser"), FLinearColor(0.55f, 0.7f, 0.85f));
	UMaterialInterface* Prey = LoadMat(TEXT("M_Beute"), FLinearColor(0.09f, 0.055f, 0.03f));
	UMaterialInterface* Plant = LoadMat(TEXT("M_Pflanze"), FLinearColor(0.12f, 0.35f, 0.08f));
	UMaterialInterface* Mat = LoadMat(TEXT("M_Heizmatte"), FLinearColor(0.08f, 0.02f, 0.015f));

	SugarBottom = AddPart(TEXT("Schale_Zucker"), CylMesh, Dish);
	SugarLiquid = AddPart(TEXT("Zuckerwasser"), CylMesh, Sugar, false);
	WaterBottom = AddPart(TEXT("Schale_Wasser"), CylMesh, Dish);
	WaterLiquid = AddPart(TEXT("Wasser"), CylMesh, Water, false);
	for (int32 i = 0; i < RimSegments; i++)
	{
		SugarRim.Add(AddPart(*FString::Printf(TEXT("Schale_Zucker_Rand%d"), i), BoxMesh, Dish));
		WaterRim.Add(AddPart(*FString::Printf(TEXT("Schale_Wasser_Rand%d"), i), BoxMesh, Dish));
	}
	// Eiweißfutter: ein Stück Insekt (Hinterleib, Brust, Kopf), wird kleiner, wenn es zerlegt wird
	for (int32 i = 0; i < 3; i++) Protein.Add(AddPart(*FString::Printf(TEXT("Beute%d"), i), SphMesh, Prey));
	// Blattlauspflanze: Stängel und Blätter (die Läuse zeichnet die Lebewesen-Komponente)
	PlantStem = AddPart(TEXT("Pflanze_Staengel"), CylMesh, Plant);
	for (int32 i = 0; i < 6; i++) PlantLeaves.Add(AddPart(*FString::Printf(TEXT("Pflanze_Blatt%d"), i), SphMesh, Plant));
	if (bHeatMat)
	{
		HeatMat = AddPart(TEXT("Heizmatte"), BoxMesh, Mat, false);
		HeatGlow = UMaterialInstanceDynamic::Create(Mat ? Mat : BasicMat.Get(), this);
		HeatMat->SetMaterial(0, HeatGlow);
	}
}

FVector UAntHabitatComponent::SurfacePoint(const AntSim::SimWorld& W, float fx, float fz) const
{
	const AntSim::GridInfo g = W.Soil.Grid;
	const int32 x = FMath::Clamp((int32)(fx * (g.size.x - 1)), 0, g.size.x - 1);
	const int32 z = FMath::Clamp((int32)(fz * (g.size.z - 1)), 0, g.size.z - 1);
	const int32 col = x + g.size.x * z;
	int32 h = W.Soil.SoilTop;
	if (W.Soil.InitialHeight.IsCreated() && col < W.Soil.InitialHeight.Length()) h = W.Soil.InitialHeight[col];
	else if (W.Soil.HeightMap.IsCreated() && col < W.Soil.HeightMap.Length()) h = W.Soil.HeightMap[col];
	const float3 c = g.Center(int3(x, 0, z));
	return SimSpace::ToUE(float3(c.x, (h + 1) * g.cell, c.z));
}

void UAntHabitatComponent::PlaceDish(TArray<TObjectPtr<UStaticMeshComponent>>& Rim, UStaticMeshComponent* Bottom, const FVector& Ue)
{
	const float R = DishDiameter * 0.5f;
	const float Floor = 0.06f;
	if (Bottom)
	{
		Bottom->SetRelativeLocation(Ue + FVector(0, 0, Floor * 0.5f));
		Bottom->SetRelativeScale3D(FVector(DishDiameter, DishDiameter, Floor) / BasicSize);
	}
	const float Wall = 0.05f;
	const float Seg = 2.f * PI * R / RimSegments * 1.08f;
	for (int32 i = 0; i < Rim.Num(); i++)
	{
		if (!Rim[i]) continue;
		const float A = 2.f * PI * i / RimSegments;
		const FVector Off(FMath::Cos(A) * (R - Wall * 0.5f), FMath::Sin(A) * (R - Wall * 0.5f), DishHeight * 0.5f);
		Rim[i]->SetRelativeLocation(Ue + Off);
		Rim[i]->SetRelativeRotation(FRotator(0.f, FMath::RadiansToDegrees(A), 0.f));
		Rim[i]->SetRelativeScale3D(FVector(Wall, Seg, DishHeight) / BasicSize);
	}
}

void UAntHabitatComponent::PlaceParts(const AntSim::SimWorld& W)
{
	bLayoutDone = true;
	const AntSim::GridInfo g = W.Soil.Grid;
	// Zuckerwasser: dort, wo die Ernährung ihre Futterstelle hat (sonst Standardlage)
	FVector2D SugarPos(0.8, 0.35);
	if (W.Motion.Food.Settings)
	{
		SugarPos = FVector2D(W.Motion.Food.Settings->sourceX, W.Motion.Food.Settings->sourceZ);
	}
	if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0)
	{
		const float4 s = W.Motion.Food.Sources[0];
		const float3 c = g.Center(int3((int)s.x, (int)s.y, (int)s.z));
		SugarUe = SimSpace::ToUE(float3(c.x, ((int)s.y + 1) * g.cell, c.z));
		SugarUe.Z = SurfacePoint(W, (float)s.x / FMath::Max(1, g.size.x - 1), (float)s.z / FMath::Max(1, g.size.z - 1)).Z;
	}
	else
	{
		SugarUe = SurfacePoint(W, SugarPos.X, SugarPos.Y);
	}
	WaterUe = SurfacePoint(W, WaterDishPos.X, WaterDishPos.Y);
	ProteinUe = SurfacePoint(W, ProteinPos.X, ProteinPos.Y);
	PlantUe = SurfacePoint(W, PlantPos.X, PlantPos.Y);

	// Feste Umgebung der Simulation (Habitat, Paket H): ihre Lagen gelten vor dem Standard-Layout
	const AntSim::NativeArray<AntSim::HabitatItem>& Items = W.Habitat.Items;
	for (int i = 0; Items.IsCreated() && i < Items.Length(); i++)
	{
		const AntSim::HabitatItem& It = Items[i];
		if (It.kind == AntSim::HabitatItem::None) continue;
		// pos = Mitte am Boden in Zellen -> Sim-cm
		const FVector Ue = SimSpace::ToUE(float3(g.origin.x + (It.pos.x + 0.5f) * g.cell, It.pos.y * g.cell, g.origin.z + (It.pos.z + 0.5f) * g.cell));
		switch (It.kind)
		{
		case AntSim::HabitatItem::SugarWater: SugarUe = Ue; break;
		case AntSim::HabitatItem::Water: WaterUe = Ue; break;
		case AntSim::HabitatItem::Protein: ProteinUe = Ue; break;
		case AntSim::HabitatItem::Plant: PlantUe = Ue; if (It.half.y > 0.f) PlantHeight = 2.f * It.half.y * g.cell; break;
		default: break;
		}
	}

	PlaceDish(SugarRim, SugarBottom, SugarUe);
	PlaceDish(WaterRim, WaterBottom, WaterUe);

	if (PlantStem)
	{
		const float D = 0.22f;
		PlantStem->SetRelativeLocation(PlantUe + FVector(0, 0, PlantHeight * 0.5f - 1.0f)); // 1 cm im Sand
		PlantStem->SetRelativeScale3D(FVector(D, D, PlantHeight + 1.0f) / BasicSize);
	}
	for (int32 i = 0; i < PlantLeaves.Num(); i++)
	{
		if (!PlantLeaves[i]) continue;
		const float H = PlantHeight * (0.35f + 0.6f * i / FMath::Max(1, PlantLeaves.Num() - 1));
		const float Yaw = 137.5f * i; // Blattstellung wie bei echten Pflanzen (goldener Winkel)
		const float L = 2.6f - 0.25f * i;
		const FRotator Rot(-18.f, Yaw, 0.f);
		const FVector Dir = Rot.Vector();
		PlantLeaves[i]->SetRelativeLocation(PlantUe + FVector(0, 0, H) + Dir * (L * 0.5f));
		PlantLeaves[i]->SetRelativeRotation(Rot);
		PlantLeaves[i]->SetRelativeScale3D(FVector(L, L * 0.42f, 0.06f) / BasicSize);
	}
	if (HeatMat)
	{
		// außen an der rechten Seitenscheibe (Sim +x = Unreal +Y), so hoch wie die Erde
		const float Wd = g.size.x * g.cell, Dp = g.size.z * g.cell, Soil = W.Soil.SoilTop * g.cell;
		HeatMat->SetRelativeLocation(SimSpace::ToUE(float3(Wd * 0.5f + 0.55f, Soil * 0.45f, 0.f)));
		HeatMat->SetRelativeScale3D(FVector(Dp * 0.7f, 0.15f, Soil * 0.7f) / BasicSize);
	}
}

void UAntHabitatComponent::UpdateFill(const AntSim::SimWorld& W)
{
	SugarFill = 1.f;
	if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0 && W.Motion.Food.Settings)
	{
		const float Cap = FMath::Max(0.001f, W.Motion.Food.Settings->sourceVolume);
		SugarFill = FMath::Clamp(W.Motion.Food.Sources[0].w / Cap, 0.f, 1.f);
	}
	// Wasser und Eiweiß: bis Habitat Mengen liefert, immer voll ("perfekte" Umgebung, nichts geht aus)
	WaterFill = 1.f;
	ProteinFill = 1.f;

	const float R = DishDiameter * 0.5f - 0.06f;
	auto Liquid = [&](UStaticMeshComponent* C, const FVector& Ue, float Fill)
	{
		if (!C) return;
		const float H = FMath::Max(0.01f, (DishHeight - 0.1f) * Fill);
		C->SetVisibility(bShown && Fill > 0.005f);
		C->SetRelativeLocation(Ue + FVector(0, 0, 0.06f + H * 0.5f));
		C->SetRelativeScale3D(FVector(2.f * R, 2.f * R, H) / BasicSize);
	};
	Liquid(SugarLiquid, SugarUe, SugarFill);
	Liquid(WaterLiquid, WaterUe, WaterFill);

	if (Protein.Num() == 3)
	{
		const float S = FMath::Lerp(0.35f, 1.f, ProteinFill);
		const FVector Fwd(0.87f, 0.5f, 0.f);
		const FRotator Rot = Fwd.Rotation();
		const FVector Sizes[3] = { FVector(0.75f, 0.42f, 0.36f), FVector(0.42f, 0.36f, 0.32f), FVector(0.26f, 0.26f, 0.24f) };
		const float Offs[3] = { -0.32f, 0.22f, 0.5f };
		for (int32 i = 0; i < 3; i++)
		{
			if (!Protein[i]) continue;
			Protein[i]->SetRelativeLocation(ProteinUe + Fwd * (Offs[i] * S) + FVector(0, 0, Sizes[i].Z * S * 0.45f));
			Protein[i]->SetRelativeRotation(Rot);
			Protein[i]->SetRelativeScale3D(Sizes[i] * S / BasicSize);
		}
	}
}

// ---------------------------------------------------------------- Licht

void UAntHabitatComponent::UpdateLights(bool bXRay, float XRayLightScale)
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
		if (ULightComponent* L = It->GetLightComponent())
		{
			const float Lamp = bDayNight ? Day : 1.f;
			Apply(L, L->Intensity, Lamp * Xr, [L](float v) { L->SetIntensity(v); });
		}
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
		if (USkyLightComponent* S = It->GetLightComponent())
		{
			Apply(S, S->Intensity, (bDayNight ? Room : 1.f) * Xr, [S](float v) { S->SetIntensity(v); });
		}
	}
	if (HeatGlow)
	{
		HeatGlow->SetScalarParameterValue(TEXT("Glow"), bXRay ? 0.f : 1.f);
	}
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
		for (UStaticMeshComponent* C : AllParts) if (C) C->SetVisibility(bShown);
	}
	UpdateFill(W);

	const float Phase = W.Ants.DayPhase();
	Day = bDayNight ? DayLevel(Phase, DawnShare) : 1.f;
	UpdateLights(bXRay, XRayLightScale);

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
	const double Days = W.Clock.day; // Koloniezeit (Paket A)
	const float Phase = A.DayPhase(); // Lampe und Erdwärme laufen noch nach AntSystem::DayPhase
	const float Hour = FMath::Fmod(LampOnHour + Phase * 24.f, 24.f);
	const int32 HH = (int32)Hour, MM = (int32)((Hour - HH) * 60.f);
	FString S = FString::Printf(TEXT("Kolonietag %d (Zeitraffer %.0fx), Lampe %s, %02d:%02d Uhr\n"), (int32)Days + 1,
		W.Clock.timeLapse, Day > 0.99f ? TEXT("an") : (Day > 0.01f ? TEXT("dämmert") : TEXT("aus")), HH, MM);
	S += TEXT("Jahreszeit: Sommer (fest, bis der Jahreslauf kommt)\n");
	{
		// Temperatur mitten im Erdblock und an beiden Seiten (Wärmeseite rechts), aus Habitat
		const AntSim::GridInfo g = W.Soil.Grid;
		auto TempAt = [&](float fx, float depthMm) {
			const int x = FMath::Clamp((int)(fx * (g.size.x - 1)), 0, g.size.x - 1), z = g.size.z / 2;
			const int col = x + g.size.x * z;
			const int top = W.Soil.InitialHeight.IsCreated() ? W.Soil.InitialHeight[col] : W.Soil.SoilTop;
			const int y = FMath::Clamp(top - (int)(depthMm / (g.cell * 10.f)), 0, g.size.y - 1);
			return W.Habitat.TemperatureAt(W, int3(x, y, z));
		};
		S += FString::Printf(TEXT("Temperatur: Oberfläche %.1f °C, 3 cm tief %.1f °C, 8 cm tief %.1f °C\n"),
			TempAt(0.5f, 0.f), TempAt(0.5f, 30.f), TempAt(0.5f, 80.f));
		S += FString::Printf(TEXT("Seiten 3 cm tief: links %.1f °C, rechts (Wärmeseite) %.1f °C\n"), TempAt(0.05f, 30.f), TempAt(0.95f, 30.f));
	}
	if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0)
	{
		S += FString::Printf(TEXT("Zuckerwasser: %.0f µl (%.0f %%)\n"), W.Motion.Food.Sources[0].w, SugarFill * 100.f);
	}
	else
	{
		S += TEXT("Zuckerwasser: aus (Ernährung abgeschaltet)\n");
	}
	S += TEXT("Wasser: voll   Eiweiß: voll (geht nie aus)\n");
	if (!LastKeeper.IsEmpty()) S += TEXT("Zuletzt: ") + LastKeeper;
	CachedText = S;
}

// ---------------------------------------------------------------- Halter

FString UAntHabitatComponent::KeeperHelp()
{
	return TEXT(
		"zucker            Zuckerwasser-Schale auffüllen\n"
		"insekt            ein Insekt (Eiweiß) hinlegen\n"
		"wasser            Wasserschale auffüllen\n"
		"befeuchten        Boden an der feuchten Seite gießen\n"
		"heizen <°C>       mittlere Erdtemperatur setzen (z. B. heizen 25)\n"
		"stoeren           Licht an / Klopfen: Alarm, Brut in die Tiefe\n"
		"winter            Winterruhe geben (Jahresuhr zurücksetzen)\n"
		"abfall            Abfallhaufen entfernen");
}

FString UAntHabitatComponent::Keeper(AntSim::SimWorld& W, const FString& Action, float Value, bool& bOk)
{
	bOk = true;
	const FString A = Action.ToLower();
	FString Msg;
	if (A == TEXT("zucker"))
	{
		if (W.Motion.Food.Sources.IsCreated() && W.Motion.Food.Sources.Length() > 0 && W.Motion.Food.Settings)
		{
			W.Motion.Food.Sources[0].w = W.Motion.Food.Settings->sourceVolume;
			Msg = FString::Printf(TEXT("Zuckerwasser aufgefüllt (%.0f µl)."), W.Motion.Food.Settings->sourceVolume);
		}
		else { bOk = false; Msg = TEXT("Keine Futterstelle: Ernährung ist aus."); }
	}
	else if (A == TEXT("wasser"))
	{
		WaterFill = 1.f;
		Msg = TEXT("Wasserschale ist voll.");
	}
	else if (A == TEXT("befeuchten"))
	{
		const AntSim::GridInfo g = W.Soil.Grid;
		const int32 x = FMath::Clamp((int32)(WaterDishPos.X * (g.size.x - 1)), 0, g.size.x - 1);
		W.Soil.WaterAt(x, g.size.z / 2, 30, 0.6f);
		Msg = TEXT("Boden an der feuchten Seite gegossen.");
	}
	else if (A == TEXT("insekt"))
	{
		ProteinFill = 1.f;
		bOk = false;
		Msg = TEXT("Insekt liegt da (Ameisen tragen Beute erst mit der neuen Futtersuche ein).");
	}
	else if (A == TEXT("stoeren") || A == TEXT("winter") || A == TEXT("abfall"))
	{
		bOk = false;
		Msg = FString::Printf(TEXT("'%s' kommt mit der festen Umgebung der Simulation (Habitat)."), *A);
	}
	else if (A == TEXT("heizen"))
	{
		// läuft über AAntTerrarium::KeeperAction (Simulationswert tempMean), hier nur der Text
		Msg = FString::Printf(TEXT("Erde auf im Mittel %.1f °C."), Value);
	}
	else
	{
		bOk = false;
		Msg = TEXT("Unbekannter Eingriff. Möglich:\n") + KeeperHelp();
	}
	LastKeeper = Msg;
	return Msg;
}
