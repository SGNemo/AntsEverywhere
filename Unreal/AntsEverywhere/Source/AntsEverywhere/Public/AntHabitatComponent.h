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
class UTextureCube;
class ASpotLight;
class UAntDekoComponent;
namespace AntSim { class SimWorld; }
namespace Deko { struct Bruch; }

UCLASS(ClassGroup = (AntsEverywhere), meta = (BlueprintSpawnableComponent))
class ANTSEVERYWHERE_API UAntHabitatComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UAntHabitatComponent();

	/// Tag/Nacht: Lampe (SpotLight) folgt der Tageszeit der Simulation (AntSystem::DayPhase).
	UPROPERTY(EditAnywhere, Category = "Umgebung") bool bDayNight = true;
	/// Nachts bleibt so viel vom Fenster- und Zimmerlicht (0..1), damit man noch etwas sieht.
	UPROPERTY(EditAnywhere, Category = "Umgebung") float NightLevel = 0.08f;
	/** Mondlicht durchs Fenster: Fensterlicht nachts als Vielfaches des Tagwerts (5,5 lx), zusammen rund 7,4 lx. Gemessen: 6 lx ergaben 44 von 255 auf der Erde (PC-Runde 16), Ziel ist etwa 50. */
	UPROPERTY(EditAnywhere, Category = "Umgebung") float MoonLevel = 1.35f;
	/** Zimmer-Foto nachts als Anteil des Tagwerts. */
	UPROPERTY(EditAnywhere, Category = "Umgebung") float NightRoom = 0.18f;
	/// Lampe geht über so viel der Tageslänge (0..0,1) weich an und aus.
	UPROPERTY(EditAnywhere, Category = "Umgebung") float DawnShare = 0.015f;
	/// Uhrzeit (h), zu der die Lampe angeht (Tagesphase 0). Nur für die Anzeige.
	UPROPERTY(EditAnywhere, Category = "Umgebung") float LampOnHour = 7.f;
	/// Heizmatte außen an der Seitenscheibe der Wärmeseite (aus Habitat: Lampe; sonst links).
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
	/// RoomScale = Raumlicht im Nestlicht (1 = normal).
	void UpdateHabitat(AntSim::SimWorld& World, bool bXRay, float XRayLightScale, float DeltaSeconds, float RoomScale = 1.f);
	/// Nach einem Neustart der Simulation: Lage neu bestimmen (Sand kann anders liegen).
	void ResetLayout();
	/// So viel (cm) muss eine Kamera an Eye (relativ zum Terrarium) steigen, um über das Moos zu schauen; 0 = frei.
	float MossLift(const FVector& Eye) const;
	/// Krümel und Wurzeln auf der offenen Erde (Nestlicht), nullptr = weg.
	/// Portionsweise, je Aufruf eine Sorte (Step zählt weiter, false = fertig): alles auf einmal gab einen Ruckler.
	bool ShowBruch(const Deko::Bruch* B, int32& Step);
	void DropBruch();

	/// Eingriff des Halters. Action: zucker, insekt (Value 0 Fliege, 1 Mehlwurm, 2 Grille), wasser, befeuchten,
	/// heizen (Value = °C, 0 = aus), raum (°C), stoeren, winter (Tage, 0 = beenden), abfall, laeuse, marienkaefer (0 = verscheuchen), licht
	/// (0 auto, 1 an, 2 aus, 3 rot), endlos (1/0); Negativwert bei zucker/insekt/wasser nimmt weg. Rückgabe: Text für Bedienfeld/Konsole. bOk = false: (noch) nicht möglich. World muss beschreibbar
	/// sein (vorher AAntTerrarium::WaitForSim).
	FString Keeper(AntSim::SimWorld& World, const FString& Action, float Value, bool& bOk);
	/// Alle Eingriffe mit kurzer Erklärung (für ant.keeper und die Hilfe).
	static FString KeeperHelp();
	/** Wert, wenn bei einem Eingriff keiner angegeben ist (Konsole ohne Zahl) */
	static float KeeperDefault(const FString& Action);

	/// Anzeige fürs Bedienfeld (wird in UpdateHabitat zwischengespeichert).
	FString HabitatText() const { return CachedText; }
	void BuildText(const AntSim::SimWorld& World);
	/// Letzte Meldung vergessen (nach dem Umschalten der Sprache stünde sie noch in der alten).
	void ClearLastKeeper() { LastKeeper.Empty(); }
	/// 0..1: Lampe an (1 = Tag).
	float LampLevel() const { return Day; }

private:
	/// Eine Schale (Flaschendeckel): Boden, Flüssigkeit, Rand aus Segmenten. Rohe Zeiger: AllParts hält die Teile.
	struct FDish
	{
		UStaticMeshComponent* Bottom = nullptr;
		UStaticMeshComponent* Liquid = nullptr;
		TArray<UStaticMeshComponent*> Rim;
		FVector Ue = FVector::ZeroVector; // Mitte auf Höhe des Sandes (Unreal, relativ)
		float OuterR = 0.9f, InnerR = 0.8f, RimUp = 0.1f, Depth = 0.3f, Fill = 1.f;
		bool bMirror = false;             // gebackener Wasserspiegel (SM_Spiegel_*)
		bool bStone = false;              // ausgehöhlter Stein (Rohdaten/Deko) statt Zylinder und Rand
		float BakedInnerR = 0.3f;
		bool bLevel = false;              // Maße aus der Simulation: volle Flüssigkeit steht genau auf Sandhöhe
	};
	UStaticMeshComponent* AddPart(const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Mat, bool bShadow = true);
	UMaterialInterface* LoadMat(const TCHAR* Name, const FLinearColor& Fallback);
	void BuildParts();
	void MakeDish(FDish& D, const TCHAR* Name, bool bBig, UMaterialInterface* DishMat, UMaterialInterface* LiquidMat);
	void PlaceDish(FDish& D);
	void PlaceParts(const AntSim::SimWorld& World);
	void UpdateFill(const AntSim::SimWorld& World);
	void UpdateLights(const AntSim::SimWorld& World, bool bXRay, float XRayLightScale);
	float RoomDim = 1.f;
	float SunAngle = 0.f; // Halbschatten der Sonne aus der Szene (Grad), 0 = noch nicht gelesen
	/// Umgebung wechseln: false = Zimmer mit Holztisch, true = Wald mit Sonne durch Blätter (Einstellungen, ant.umgebung).
	void ShowNature(bool bOn);
	/// Unreal-Punkt (relativ) auf der ursprünglichen Sandoberfläche bei Anteil (fx, fz) bzw. bei Zelle (x, z).
	FVector SurfacePoint(const AntSim::SimWorld& World, float fx, float fz) const;
	FVector SurfaceAtCell(const AntSim::SimWorld& World, float cx, float cz) const;
	/// Zelle (Sim-Gitter, auch Bruchteile) -> Unreal relativ; y = Unterkante der Zelle.
	FVector CellToUe(const AntSim::SimWorld& World, float cx, float cy, float cz) const;

	bool bBuilt = false;
	bool bLayoutDone = false;
	int32 LayoutFrames = 0;
	bool bShown = true;
	float Day = 1.f;
	bool bRed = false;
	float TextTimer = 0.f;
	FString CachedText;
	FString LastKeeper;
	FDish Sugar, Water;
	FDish Sugar2;               // Zuckerschale im zweiten Terrarium (SugarWater2), sonst unsichtbar
	bool bSugar2 = false;
	/// Zweite Lampe über dem angesteckten Terrarium: Kopie der ersten, um den Abstand der Terrarien versetzt.
	TWeakObjectPtr<ASpotLight> Lamp2;
	void UpdateLamp2(const AntSim::SimWorld& World);
	FVector ProteinUe = FVector::ZeroVector, PlantUe = FVector::ZeroVector;
	float PlateR = 0.6f, StemR = 0.15f;
	bool bRoomSearched = false;
	bool bNature = false;    // gewünschte Umgebung
	FLinearColor RoomSkyColor = FLinearColor::White; // Farbe des Himmelslichts im Zimmer
	FRotator RoomSunRot = FRotator::ZeroRotator;
	FLinearColor RoomTone = FLinearColor(0.f, 0.f, 0.f);
	bool bSunRot = false;    // RoomSunRot ist gemerkt
	bool bNatureLit = false; // sie ist wirklich da (sonst bliebe das Zimmer mit falschem Licht stehen)
	float RoomBase = 0.1f, RoomLast = -1.f;
	float HeatSideSign = -1.f;  // -1 = Wärmeseite links (Sim -x), +1 rechts
	float HeatPower = 0.3f;     // 0..1 Glimmen der Heizmatte
	/// Ausgangs-Helligkeit/-Farbe je Licht (beim ersten Fund gemerkt), damit Tag/Nacht und Röntgen nur skalieren.
	TMap<TWeakObjectPtr<UObject>, float> BaseLight;
	TMap<TWeakObjectPtr<UObject>, float> LastLight;
	TMap<TWeakObjectPtr<UObject>, FLinearColor> BaseColor;

	bool bStonePlate = false, bRealPlant = false;
	/// Moos, Kies, Steine, Pflanzen; lädt auch die Formen für Schalen, Teller und Läusepflanze.
	UPROPERTY() TObjectPtr<UAntDekoComponent> Deko;
	UPROPERTY() TObjectPtr<UStaticMesh> HeatRound; // gewölbte Heizmatte fürs runde Glas
	UPROPERTY() TObjectPtr<UStaticMesh> CylMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> BoxMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BasicMat;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> AllParts;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Plate;
	/// Zimmer-Hintergrund, dunkelt nachts und bei Rotlicht mit ab.
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RoomMid;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RoomBall;          // Kugel mit dem Hintergrundfoto
	UPROPERTY() TObjectPtr<UMaterialInterface> RoomMaterial;        // M_Zimmer
	UPROPERTY() TObjectPtr<UTextureCube> RoomSky;                   // Himmelslicht des Zimmers
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PlantStem;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PlantStalk;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PlantTip;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PlantLeaves;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HeatMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> HeatGlow;
};
