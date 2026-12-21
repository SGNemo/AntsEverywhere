// Das Terrarium: rechnet die Simulation (SimCore) und zeigt Sand, Ameisen, Brut, Duftspuren, Honig,
// Glaskasten und Tisch. Gegenstück zu AntSimulation.cs im Unity-Prototyp.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AntTerrarium.generated.h"

class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;
class UAntCreaturesComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FAntSimState;

UENUM(BlueprintType)
enum class EAntNestStart : uint8
{
	Vorne = 0 UMETA(DisplayName = "Vorne an der Scheibe"),
	Zufaellig = 1 UMETA(DisplayName = "Zufällig"),
};

UCLASS()
class ANTSEVERYWHERE_API AAntTerrarium : public AActor
{
	GENERATED_BODY()

public:
	AAntTerrarium();
	virtual ~AAntTerrarium();

	// ---------------------------------------------------------------- Einstellungen (Bedienfeld / Details)
	/// Nest-Nummer: gleiche Nummer = gleiches Nest. 0 = zufällig beim Start.
	UPROPERTY(EditAnywhere, Category = "Ameisen") int32 NestNumber = 0;
	/// Ziel-Koloniegröße (oder feste Anzahl, wenn die Kolonie nicht wächst).
	UPROPERTY(EditAnywhere, Category = "Ameisen") int32 AntCount = 0;
	UPROPERTY(EditAnywhere, Category = "Ameisen") bool bColonyGrows = true;
	UPROPERTY(EditAnywhere, Category = "Ameisen") EAntNestStart NestStart = EAntNestStart::Vorne;

	/// 1 = Echtzeit.
	UPROPERTY(EditAnywhere, Category = "Zeit") float TimeScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Zeit") bool bPaused = false;
	/// So viel Rechenzeit (ms) darf die Simulation pro Bild höchstens brauchen; reicht sie nicht, wird der Zeitraffer gedeckelt.
	UPROPERTY(EditAnywhere, Category = "Zeit") float MaxSimMsPerFrame = 25.f;

	UPROPERTY(EditAnywhere, Category = "Ansicht") bool bShowPheromones = false;
	UPROPERTY(EditAnywhere, Category = "Ansicht") bool bXRay = false;
	/// Im Röntgen-Modus wird das Raumlicht auf diesen Anteil gedimmt und das Zimmer ausgeblendet, damit die Gänge sichtbar bleiben.
	UPROPERTY(EditAnywhere, Category = "Ansicht") float XRayLightScale = 0.06f;
	/// Helligkeit der Röntgen-Gänge (Material-Parameter Strength).
	UPROPERTY(EditAnywhere, Category = "Ansicht") float XRayStrength = 0.35f;
	/// Aus = einfarbiger Sand (schneller, zeigt die Form deutlicher).
	UPROPERTY(EditAnywhere, Category = "Ansicht") bool bRealisticSand = true;
	/// Schnitt: 0 vorne, 1 links, 2 hinten, 3 rechts, 4 oben; Tiefe in Zellen (mm).
	UPROPERTY(EditAnywhere, Category = "Ansicht") int32 CutSide = 0;
	UPROPERTY(EditAnywhere, Category = "Ansicht") int32 CutDepth = 0;
	/// Bis zu dieser Entfernung (cm) bekommen Ameisen Beine und Fühler.
	UPROPERTY(EditAnywhere, Category = "Ansicht") float DetailDistance = 0.f;

	// ---------------------------------------------------------------- Materialien (vom Aufbau-Skript gesetzt)
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> SandMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> XRayMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> GlassMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> TableMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> AntMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> CallowMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> BroodMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> GrainMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> HoneyMaterial;
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> FrameMaterial;
	/// Leuchtende Punkte der Duftspur-Ansicht (Parameter "Color").
	UPROPERTY(EditAnywhere, Category = "Materialien") TObjectPtr<UMaterialInterface> PheromoneMaterial;

	/// Ordner, in dem das Aufbau-Skript (Content/Python/ae_aufbau.py) die Materialien anlegt. Leere Felder oben
	/// werden beim Start von dort geladen (M_Sand, M_Roentgen, M_Glas, ...).
	static constexpr const TCHAR* MaterialFolder = TEXT("/Game/AntsEverywhere/Materialien");

	// ---------------------------------------------------------------- Aktionen
	UFUNCTION(BlueprintCallable, Category = "Ameisen") void Restart();

	/// Simulationswert setzen (Namen wie in SimCore/SettingsTable, z. B. "digChance" oder "soil.slideRate").
	/// Gilt sofort für die laufende Simulation (soweit der Kern ihn live liest) und bleibt bei jedem Neustart erhalten.
	bool ApplySimSetting(const FString& Key, const FString& Value, FString& OutError);
	/// Alle mit ApplySimSetting gesetzten Werte (Schlüssel = Wert).
	const TMap<FString, FString>& SimSettingOverrides() const { return SettingOverrides; }
	void ClearSimSettingOverrides() { SettingOverrides.Reset(); }
	/// Aktueller Wert eines Simulationswerts als Text. false = unbekannter Name (OutValue = Fehlertext).
	bool GetSimSetting(const FString& Key, FString& OutValue) const;
	/// Alle Simulationswerte (Name = Wert, je Zeile).
	FString ListSimSettings() const;
	UFUNCTION(BlueprintCallable, Category = "Ameisen") void WaterCenter();
	UFUNCTION(BlueprintCallable, Category = "Ameisen") void DryOut();
	/// Gießt dort, wo der Strahl (Welt) die Erde trifft. false = nichts getroffen.
	bool WaterAtRay(const FVector& Origin, const FVector& Dir);
	/// Erste sichtbare Bodenzelle entlang eines Strahls (im Röntgenbild: erster Gang). Gibt Weltpunkt zurück.
	bool RaycastSoil(const FVector& Origin, const FVector& Dir, FVector& OutHit) const;

	// ---------------------------------------------------------------- Anzeige-Werte fürs Bedienfeld
	FString StatusText() const;
	FString ColonyText() const;
	double SimulatedSeconds() const;
	uint32 SeedUsed() const;
	float EffectiveSpeed = 0.f;
	float SimMilliseconds = 0.f;
	/// Mittelpunkt und Größe des Erdblocks in Weltkoordinaten (für die Kamera).
	FVector BlockCenter() const;
	FVector BlockSize() const;
	float SoilTopWorldZ() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return false; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void InitSimulation();
	void BuildStaticParts();
	void ApplyMaterials();
	void LoadDefaultMaterials();
	void RemeshDirtyChunks(int32 MaxChunks);
	void DrawAnts(float BodyDt);
	void DrawPheromones();
	void SetInstances(UInstancedStaticMeshComponent* C, const TArray<FTransform>& T);
	UInstancedStaticMeshComponent* MakeISM(const TCHAR* Name, UStaticMesh* Mesh, bool bShadows);
	UMaterialInterface* Colored(UMaterialInterface* Preferred, const FLinearColor& Color, bool bEmissive = false);

	/// Simulation (reines C++). Roher Zeiger statt unique_ptr: der von Unreal erzeugte Code kennt FAntSimState nicht.
	FAntSimState* Sim = nullptr;
	void FreeSim();
	double TickAccumulator = 0.0;
	int32 LastCutSide = -1, LastCutDepth = -1;
	bool bXRayShown = false;
	/// Raumlicht für den Röntgen-Modus dimmen (bOn) bzw. wiederherstellen; Originalwerte in SavedLight.
	void ApplyXRayLighting(bool bOn);
	TMap<TWeakObjectPtr<UObject>, float> SavedLight;
	bool bRealisticShown = true;
	TMap<FString, FString> SettingOverrides;
	int32 PheromoneFrame = 0;

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SandMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> XRayMesh;
	/// Ameisen, Königin, Brut, Honig, getragene Krümel (Private/Ants, Thread "Ameisen in Unreal darstellen")
	UPROPERTY(VisibleAnywhere, Category = "Ameisen") TObjectPtr<UAntCreaturesComponent> Creatures;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> TrailMarks;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DigMarks;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> FoodMarks;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Boxes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Table;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> GlassPanes;

	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BasicMaterial;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;
	/// Röntgen-Material mit der Höhe der Erdoberfläche (Farbe = Tiefe darunter).
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> XRayInstance;
	/// Einfarbiger Sand (Schalter "realistischer Sand" aus, oder M_Sand fehlt).
	UPROPERTY() TObjectPtr<UMaterialInterface> PlainSand;
};
