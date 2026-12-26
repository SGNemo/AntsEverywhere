// Natürliche Deko des Terrariums: Moos, Kies, Steine, Rinde, Pflanzen, Erdkrümel (Foto-Scans aus Rohdaten/Deko).
// Verteilung: Private/Deko/DekoLayout.cpp (ohne Unreal, dieselbe Rechnung wie die Cloud-Vorschau Tools/Deko).
// Materialien und Import: Content/Python/ae_deko.py. Wird von UAntHabitatComponent angelegt und jedes Bild gerufen.
#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "AntDekoComponent.generated.h"

class UInstancedStaticMeshComponent;
class UMeshComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
namespace AntSim { class SimWorld; }
namespace Deko { struct Bruch; struct Bach; }

UCLASS(ClassGroup = (AntsEverywhere))
class ANTSEVERYWHERE_API UAntDekoComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UAntDekoComponent();

	/// Einmal pro Bild, solange die Simulation steht: aufstellen, dem Boden folgen (verschütten, nachrutschen).
	void UpdateDeko(AntSim::SimWorld& World, bool bShow, float DeltaSeconds);
	/// Umgebung "Natur": Der Waldboden geht rings um das Becken weiter (Deko/Umland.h). Aufgebaut beim ersten Zeigen; das Feld,
	/// in dem die Kamera steht, bleibt weg, damit der Schnitt durch die Erde frei ist. GroundZ = Waldboden unter dem Becken (relativ).
	void UpdateUmland(const AntSim::SimWorld& World, bool bShow, UMaterialInterface* Soil, float GroundZ);
	/// Krümel, Steinchen und Wurzeln auf der offenen Erde vor dem Nest (Deko/Bruch.h); nullptr = Öffnung zu.
	/// Portionsweise, je Aufruf eine Sorte (Step zählt weiter, false = fertig): alles auf einmal gab einen Ruckler.
	bool ShowBruch(const Deko::Bruch* B, int32& Step);
	/// Nach einem Neustart der Simulation neu verteilen.
	void ResetLayout() { bPlaced = false; }

	/// Form /Game/AntsEverywhere/Deko/<Name>, nullptr = noch nicht importiert.
	UStaticMesh* LoadPart(const TCHAR* Name);
	/// Lage einer Form mit Ausgleich für die Achsen und Einheiten des glTF-Imports (aus SM_Marker abgelesen).
	FTransform Place(const FQuat& Rot, const FVector& At, const FVector& Scale) const;

	/// Pflanze, die im Luftzug (ant.wind) mitgeht und im Glas bleibt; vor dem Aufstellen melden.
	void AddLeaves(UMeshComponent* Plant) { if (Plant) Leaves.AddUnique(Plant); }

	static const TCHAR* const MeshFolder;

private:
	struct FPiece
	{
		int32 Mesh = 0, Index = 0;   // Instanz Index in Parts[Mesh]
		int32 X = 0, Z = 0;          // Säule des Bodens
		int32 Ground = 0;            // erste freie Zelle beim Aufstellen
		int32 Shown = 0;             // zuletzt gezeigter Unterschied in Zellen (Hidden = verschüttet)
		float Height = 0.f;          // cm
		FTransform T;
	};
	void ReadMarker();
	void PlaceAll(AntSim::SimWorld& World);
	/// Bach mit Wasserfall (AntSim::Habitat::Stream); ohne Bach verschwindet alles.
	void PlaceStream(const AntSim::SimWorld& World);
	void FillWater(class UProceduralMeshComponent* Water, const Deko::Bach& B, const FVector& Fall);
	void FollowGround(const AntSim::SimWorld& World);
	void BuildUmland(const AntSim::SimWorld& World, UMaterialInterface* Soil, float GroundZ);

	bool bMarkerRead = false;
	bool bPlaced = false;
	bool bVisibleNow = true;
	bool bCarpetNow = true;          // Krümelboden (ant.teppich)
	FQuat ImportRot = FQuat::Identity;
	float ImportScale = 1.f;
	float WindNow = -1.f;            // zuletzt gesetzter Luftzug (ant.wind)
	int32 ShadowMode = -1;   // zuletzt gesetzte Schalter ant.gras.schatten und ant.gras.strahlen
	float GrassNow = 1.f;             // Grasdichte beim letzten Aufstellen (ant.gras)
	int32 NextPiece = 0;
	TArray<FPiece> Pieces;           // nur Teile, die dem Boden folgen
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UMeshComponent>> Leaves; // alles mit Glas- und Windmaterial
	struct FUmlandFeld { TArray<UPrimitiveComponent*> Teile; bool bShown = false; }; // UmlandTeile hält sie fest
	FUmlandFeld Umland[8]; // Deko::UmlandFelder
	bool bUmland = false;            // aufgebaut
	float UmlandWind = -1.f;
	UPROPERTY(Transient) TArray<TObjectPtr<UPrimitiveComponent>> UmlandTeile;
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> BruchParts;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> BruchRoots;
	bool bStream = false;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> StreamWater;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StreamRock;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StreamFall;
};
