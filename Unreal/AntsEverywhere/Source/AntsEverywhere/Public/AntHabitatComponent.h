// Feste "perfekte" Umgebung im Terrarium (Paket E des Studien-Plans): Zuckerwasser-Schale, Wasserschale,
// Eiweißfutter (Insektenstück), Blattlauspflanze, Heizmatte an der Wärmeseite, Tag/Nacht der Lampe aus der
// Simulation, Anzeigen fürs Bedienfeld (Kolonietag, Tageszeit, Temperatur, Vorräte) und die Eingriffe des Halters.
//
// Lage und Füllstand der Gegenstände kommen aus der Simulation: heute die Futterstelle der Ernährung
// (Motion.Food.Sources), später alles aus SimCore Habitat (Paket H). Fehlt eine Angabe, gilt das feste
// Standard-Layout unten (Anteile von Breite/Tiefe des Erdblocks).
//
// Benutzung (AAntTerrarium): einmal pro Bild UpdateHabitat(World, ...) an der Stelle, an der die Simulation gerade
// nicht rechnet (neben UpdateCreatures). Eingriffe über AAntTerrarium::KeeperAction (wartet auf die Simulation).
#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "AntHabitatComponent.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
namespace AntSim { class SimWorld; }

UCLASS(ClassGroup = (AntsEverywhere), meta = (BlueprintSpawnableComponent))
class ANTSEVERYWHERE_API UAntHabitatComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UAntHabitatComponent();

	/// Tag/Nacht: Lampe (SpotLight) folgt der Tageszeit der Simulation (AntSystem::DayPhase).
	UPROPERTY(EditAnywhere, Category = "Umgebung") bool bDayNight = true;
	/// Nachts bleibt so viel vom Fenster- und Zimmerlicht (0..1), damit man noch etwas sieht.
	UPROPERTY(EditAnywhere, Category = "Umgebung") float NightLevel = 0.12f;
	/// Lampe geht über so viel der Tageslänge (0..0,1) weich an und aus.
	UPROPERTY(EditAnywhere, Category = "Umgebung") float DawnShare = 0.015f;
	/// Uhrzeit (h), zu der die Lampe angeht (Tagesphase 0). Nur für die Anzeige.
	UPROPERTY(EditAnywhere, Category = "Umgebung") float LampOnHour = 7.f;
	/// Heizmatte an der rechten Seitenscheibe (Wärmeseite).
	UPROPERTY(EditAnywhere, Category = "Umgebung") bool bHeatMat = true;

	/// Standard-Layout (Anteile 0..1 von Breite x und Tiefe z; z = 0 vorne an der Scheibe), solange Habitat
	/// keine Lage liefert. Die Futterstelle der Ernährung (sourceX/sourceZ) gilt immer vor diesen Werten.
	UPROPERTY(EditAnywhere, Category = "Umgebung|Layout") FVector2D WaterDishPos = FVector2D(0.18, 0.40);
	UPROPERTY(EditAnywhere, Category = "Umgebung|Layout") FVector2D ProteinPos = FVector2D(0.62, 0.72);
	UPROPERTY(EditAnywhere, Category = "Umgebung|Layout") FVector2D PlantPos = FVector2D(0.42, 0.86);
	/// Durchmesser der Schalen (cm), wie ein Flaschendeckel.
	UPROPERTY(EditAnywhere, Category = "Umgebung|Layout") float DishDiameter = 1.8f;
	UPROPERTY(EditAnywhere, Category = "Umgebung|Layout") float DishHeight = 0.45f;
	/// Höhe der Blattlauspflanze über dem Sand (cm).
	UPROPERTY(EditAnywhere, Category = "Umgebung|Layout") float PlantHeight = 8.f;

	/// Einmal pro Bild: Teile anlegen/verschieben, Füllstände, Licht, Anzeige-Texte. bXRay = Röntgen-Ansicht an
	/// (Gegenstände aus, Raumlicht gedimmt auf XRayLightScale).
	void UpdateHabitat(const AntSim::SimWorld& World, bool bXRay, float XRayLightScale, float DeltaSeconds);
	/// Nach einem Neustart der Simulation: Lage neu bestimmen (Sand kann anders liegen).
	void ResetLayout() { bLayoutDone = false; }

	/// Eingriff des Halters. Action: zucker, insekt, wasser, befeuchten, heizen (Value = °C), stoeren, winter,
	/// abfall. Rückgabe: Text für Bedienfeld/Konsole. bOk = false: (noch) nicht möglich. World muss beschreibbar
	/// sein (vorher AAntTerrarium::WaitForSim).
	FString Keeper(AntSim::SimWorld& World, const FString& Action, float Value, bool& bOk);
	/// Alle Eingriffe mit kurzer Erklärung (für ant.keeper und die Hilfe).
	static FString KeeperHelp();

	/// Anzeige fürs Bedienfeld (wird in UpdateHabitat zwischengespeichert).
	FString HabitatText() const { return CachedText; }
	/// 0..1: Lampe an (1 = Tag).
	float LampLevel() const { return Day; }

private:
	UStaticMeshComponent* AddPart(const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Mat, bool bShadow = true);
	UMaterialInterface* LoadMat(const TCHAR* Name, const FLinearColor& Fallback, float Opacity = 1.f);
	void BuildParts();
	void PlaceParts(const AntSim::SimWorld& World);
	void UpdateFill(const AntSim::SimWorld& World);
	void UpdateLights(bool bXRay, float XRayLightScale);
	void BuildText(const AntSim::SimWorld& World);
	/// Sim-Punkt (cm, Sim-Achsen) auf der ursprünglichen Oberfläche bei Anteil (fx, fz).
	FVector SurfacePoint(const AntSim::SimWorld& World, float fx, float fz) const;
	void PlaceDish(TArray<TObjectPtr<UStaticMeshComponent>>& Rim, UStaticMeshComponent* Bottom, const FVector& Ue);

	bool bBuilt = false;
	bool bLayoutDone = false;
	int32 LayoutFrames = 0;
	bool bShown = true;
	float Day = 1.f;
	float TextTimer = 0.f;
	FString CachedText;
	FString LastKeeper;
	FVector SugarUe = FVector::ZeroVector, WaterUe = FVector::ZeroVector, ProteinUe = FVector::ZeroVector, PlantUe = FVector::ZeroVector;
	float SugarFill = 1.f, WaterFill = 1.f, ProteinFill = 1.f;
	/// Ausgangs-Helligkeit je Licht (beim ersten Fund gemerkt), damit Tag/Nacht und Röntgen nur skalieren.
	TMap<TWeakObjectPtr<UObject>, float> BaseLight;
	TMap<TWeakObjectPtr<UObject>, float> LastLight;

	UPROPERTY() TObjectPtr<UStaticMesh> CylMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> BoxMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BasicMat;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> AllParts;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SugarBottom;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SugarLiquid;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SugarRim;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WaterBottom;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> WaterLiquid;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> WaterRim;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Protein;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PlantStem;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PlantLeaves;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HeatMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HeatGlow;
};
