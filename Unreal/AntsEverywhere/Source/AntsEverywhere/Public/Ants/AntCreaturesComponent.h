// Darstellung aller Lebewesen im Terrarium: Arbeiterinnen, Königin, Brut (Ei, Larve, Kokon), Honigtropfen und
// getragene Krümel. Formen und Lage je Bild kommen aus dem engine-freien Teil (Private/Ants/Core: AntMeshKit,
// AntPose), hier werden daraus Unreal-Meshes und Instanzen (je Form ein Instanced Static Mesh).
//
// Benutzung (AAntTerrarium): einmal pro Bild UpdateCreatures(...) mit der Simulation aufrufen. Die Komponente
// bewegt die Körper (Bewegungsschicht), wählt die Ameisen mit Beinen aus (nah an der Kamera), rechnet die
// Gelenke und setzt alle Instanzen.
#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "AntCreaturesComponent.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
namespace AntSim { class SimWorld; class AntRigSystem; struct CutInfo; struct float3; }
namespace AntVis { struct PoseFrame; struct MeshData; }

UCLASS(ClassGroup = (AntsEverywhere), meta = (BlueprintSpawnableComponent))
class ANTSEVERYWHERE_API UAntCreaturesComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UAntCreaturesComponent();

	/// Bis zu dieser Kamera-Entfernung (cm) bekommen Ameisen Beine, Fühler und Mandibeln (einzeln bewegt).
	UPROPERTY(EditAnywhere, Category = "Ameisen|Darstellung") float DetailDistance = 14.f;
	/// Höchstens so viele Ameisen mit Beinen gleichzeitig (die nächsten an der Kamera; Konsole: ant.beine <n>). Jede kostet
	/// etwa fünfmal so viele Einzelteile wie die einfache Form.
	UPROPERTY(EditAnywhere, Category = "Ameisen|Darstellung", meta = (ClampMin = "0")) int32 MaxDetailed = 150;
	/// Ab dieser Entfernung (cm) nur noch die ganz einfache Ameise.
	UPROPERTY(EditAnywhere, Category = "Ameisen|Darstellung") float FarDistance = 60.f;
	UPROPERTY(EditAnywhere, Category = "Ameisen|Darstellung") bool bCastShadows = true;
	/// Körper-Kollision (Ameise/Brut/Sand) nur bis zu diesem Abstand von der Kamera voll rechnen (Sim-cm);
	/// weiter weg nur billig aus dem Sand holen. 0 = alle Ameisen voll; < 0 = automatisch: die 800 nächsten Ameisen, im schnellen Zeitraffer 150
	/// (bei 2000 Tieren rund 2,7 statt 1,2 ms im Hintergrund).
	UPROPERTY(EditAnywhere, Category = "Ameisen|Darstellung") float CollideRadius = -1.f;
	/// Falls Ameisen "von innen" (durchsichtig, Rückseiten) erscheinen: umschalten, dann werden die Formen neu gebaut.
	// AntMeshKit baut im Sim-Raum mit cross(b−a, c−a) nach außen (Unity-Umlauf). Unreal zeigt bei dieser Umrechnung
	// (SimSpace::ToUE, keine Spiegelung) die andere Seite als Vorderseite: ohne Umdrehen sah man Körper von innen
	// (PC-Bilder 22.12., Löcher in Läusen, Augen der Königin durch den Kopf, Krümel wie offene Schachteln).
	UPROPERTY(EditAnywhere, Category = "Ameisen|Darstellung") bool bFlipWinding = true;
	/// Königin mit eigenen Formen (große Brust mit Flügelansätzen, großer Hinterleib).
	UPROPERTY(EditAnywhere, Category = "Ameisen|Darstellung") bool bQueenParts = true;

	/// Röntgen-Ansicht (Erde ausgeblendet): Ameisen hell weiß, Jungtiere gelblich, Brut rosa (wie im Unity-Prototyp).
	UPROPERTY(EditAnywhere, Category = "Ameisen|Darstellung") bool bXRay = false;

	/// Materialien (leer = aus /Game/AntsEverywhere/Materialien laden: M_AmeisePanzer, M_AmeiseBrut, M_AmeiseHonig, M_AmeiseKruemel, M_AmeiseFluegel).
	UPROPERTY(EditAnywhere, Category = "Ameisen|Materialien") TObjectPtr<UMaterialInterface> CuticleMaterial;
	UPROPERTY(EditAnywhere, Category = "Ameisen|Materialien") TObjectPtr<UMaterialInterface> FarMaterial; // ganze Ameisen ab 14 cm (M_AmeiseFern)
	UPROPERTY(EditAnywhere, Category = "Ameisen|Materialien") TObjectPtr<UMaterialInterface> BroodMaterial;
	UPROPERTY(EditAnywhere, Category = "Ameisen|Materialien") TObjectPtr<UMaterialInterface> HoneyMaterial;
	UPROPERTY(EditAnywhere, Category = "Ameisen|Materialien") TObjectPtr<UMaterialInterface> GrainMaterial;
	UPROPERTY(EditAnywhere, Category = "Ameisen|Materialien") TObjectPtr<UMaterialInterface> WingMaterial;

	/// Ein Bild: Körper bewegen (BodyDt Sekunden Sim-Zeit; BodyDt < 0 = Körper schon bewegt, ScheduleBodies
	/// überspringen), Beine auswählen und stellen, Instanzen setzen.
	/// CameraSim = Kamera in Simulations-Koordinaten (cm), CallowAge = AntSettings.callowAge.
	void UpdateCreatures(AntSim::SimWorld& World, AntSim::AntRigSystem& Rig, const AntSim::CutInfo& Cut, float BodyDt,
	                     const AntSim::float3& CameraSim, float CallowAge, float EggSeconds, float LarvaSeconds, float PupaSeconds);
	/// Kamera im Nest (Flug, Mitlaufen): Teile weglassen, in denen sie steckt. RideAnt = Ameise unter der Kamera (-1 = keine).
	bool bCloseCamera = false;
	/// 1 = Kamera unter der Erde: kein Himmel, der sich in Panzern spiegelt
	float NestInside = 0.f;
	int32 RideAnt = -1;
	float RideBack = 0.f; // cm hinter ihr, 0 = aus ihrer Sicht
	/// Prüfbild: Was zwischen Kamera und PhotoLook vor dieser Ameise steht, wird weggelassen (-1 = kein Prüfbild).
	int32 PhotoAnt = -1;
	FVector PhotoLook = FVector::ZeroVector; // Raum des Terrariums (cm)
	float PhotoClear = 0.f;
	/// Ein fertig gerechnetes Bild zeigen, ohne Simulation (Hochzeitsflug-Intro, Reagenzglas).
	void ShowFrame(const AntVis::PoseFrame& In);
	/// Baut aus einer Form von AntMeshKit ein Static Mesh (Raum wie die Simulation, wird umgerechnet).
	static UStaticMesh* BuildMesh(UObject* Outer, const AntVis::MeshData& Md, const FName Name, bool bFlip);
	/// Alles ausblenden (z. B. beim Neustart der Simulation).
	void HideAll();

	/// Für Statuszeile/Bedienfeld: Ameisen nah (= volle Detailstufe, Unity "DetailedAnts") / mittel / fern im letzten
	/// Bild, Ameisen mit Last (Unity "CarryingAnts"), Instanzen gesamt.
	int32 LastNear = 0, LastMid = 0, LastFar = 0, LastCarrying = 0, LastInstances = 0;
	int32 GetDetailedAnts() const { return LastNear; }
	float LastMilliseconds = 0.f;
	float LastCollideRadius = 0.f; // zuletzt benutzter Kollisions-Radius (cm)
	float LastLimbMs = 0.f;        // Beine und Fühler um Nachbarinnen herum (ms), nur Messung
	int32 LastUnseen = 0;          // Tiere in geschlossener Erde, ohne Kollision der Körper

	virtual void BeginDestroy() override;

protected:
	virtual void OnRegister() override;

private:
	void EnsureBuilt();
	void LoadMaterials();
	void UpdateParts(); // alle Formen des Bildes (sucht zuerst die ganzen Ameisen im letzten Bild)
	void UpdatePart(int32 PartIndex);

	struct FPartState
	{
		int32 Capacity = 0;   // so viele Instanzen hat die Komponente
		int32 Used = 0;       // so viele waren im letzten Bild sichtbar
		TArray<float> Custom; // letzte Instanz-Daten (4 je Instanz), nur Änderungen werden geschickt
		int32 EmptyFrames = 0; // so viele Bilder in Folge ohne Instanz (ab 30 wird die Komponente ausgeblendet)
		bool bNudge = false;  // Komponente steht dieses Bild 0,02 mm höher (siehe UpdatePart, Bewegungsvektoren)
		TArray<FTransform> LastXf;  // Lage je Instanz im letzten Bild (Vorgänger-Lage für Bewegungsvektoren)
	};

	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> PartComponents;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> PartMeshes;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CuticleInstance;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FarInstance;
	float NestInsideApplied = 0.f;
	float PixelApplied = 0.f; // Größe eines Bildpunkts je cm Abstand, zuletzt an FarInstance gegeben
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BroodInstance;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WingInstance;
	bool bXRayApplied = false;
	int32 RaysApplied = 2;         // zuletzt gesetzter Wert von ant.strahlen
	TArray<FPartState> PartStates;
	TArray<FTransform> Scratch;
	TArray<FTransform> PrevScratch;
	struct FSlotMemories; // welcher Platz gehörte im letzten Bild demselben Ding (für LastXf)
	FSlotMemories* Memory = nullptr; // gehört dieser Komponente
	AntVis::PoseFrame* Frame = nullptr; // gehört dieser Komponente (BeginDestroy gibt frei)
	bool bBuiltFlipped = false;
};
