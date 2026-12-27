// Natürliche Deko des Terrariums: Moos, Kies, Steine, Rinde, Pflanzen, Erdkrümel (Foto-Scans aus Rohdaten/Deko).
// Verteilung: Private/Deko/DekoLayout.cpp (ohne Unreal, dieselbe Rechnung wie die Cloud-Vorschau Tools/Deko).
// Materialien und Import: Content/Python/ae_deko.py. Wird von UAntHabitatComponent angelegt und jedes Bild gerufen.
#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"

#include <memory>
#include <vector>

#include "AntDekoComponent.generated.h"

class UInstancedStaticMeshComponent;
class UMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
namespace AntSim { class SimWorld; struct CutInfo; }
namespace Deko { struct Bruch; struct Inst; struct WandNetz; struct Bach; namespace Land { struct Form; } }

UCLASS(ClassGroup = (AntsEverywhere))
class ANTSEVERYWHERE_API UAntDekoComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UAntDekoComponent();

	/// Einmal pro Bild, solange die Simulation steht: aufstellen, dem Boden folgen (verschütten, nachrutschen).
	/// Cut = Nestöffnung: Was auf abgestochener Erde steht, verschwindet mit ihr und kommt beim Schließen wieder.
	void UpdateDeko(AntSim::SimWorld& World, const AntSim::CutInfo& Cut, bool bShow, float DeltaSeconds);
	/// Umgebung "Natur": Der Waldboden geht rings um das Becken weiter (Deko/Umland.h). Aufgebaut beim ersten Zeigen; das Feld,
	/// in dem die Kamera steht, bleibt weg, damit der Schnitt durch die Erde frei ist. GroundZ = Waldboden unter dem Becken (relativ).
	/// Cut = Schnitt und Nestöffnung: Dort und wo Ameisen an der Scheibe gegraben haben, bekommt die Erdwand Löcher.
	void UpdateUmland(const AntSim::SimWorld& World, const AntSim::CutInfo& Cut, bool bShow, UMaterialInterface* Soil, float GroundZ);
	/// Krümel, Steinchen und Wurzeln auf der offenen Erde vor dem Nest (Deko/Bruch.h); nullptr = Öffnung zu.
	/// Portionsweise, je Aufruf eine Sorte (Step zählt weiter, false = fertig): alles auf einmal gab einen Ruckler.
	bool ShowBruch(const Deko::Bruch* B, int32& Step);
	/// Entfernt eines der ausgeblendeten Bauteile dazu.
	void DropBruch();
	/// So viel (cm) muss eine Kamera an Eye steigen, um über das Moospolster zu schauen, in dem sie steckt; 0 = frei.
	float MossLift(const FVector& Eye) const;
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
		float Yaw = 0.f;             // nur für Krümel auf Aushub
		bool bSpoil = false;         // liegt auf Aushub obenauf (Deko::Aushubkruemel)
		bool bFixed = false;         // liegt fest, folgt nur der Nestöffnung
		FTransform T;
	};
	void ReadMarker();
	void PlaceAll(AntSim::SimWorld& World);
	/// Bach mit Wasserfall (AntSim::Habitat::Stream); ohne Bach verschwindet alles.
	void PlaceStream(const AntSim::SimWorld& World);
	void FillWater(class UProceduralMeshComponent* Water, const Deko::Bach& B, const FVector& Fall);
	void FollowGround(const AntSim::SimWorld& World, const AntSim::CutInfo& Cut);
	void BuildUmland(const AntSim::SimWorld& World, UMaterialInterface* Soil, float GroundZ);

	/// Erdwand auf der Kameraseite (Deko/Erdwand.h): Netz mit Grasnarbe, Wurzeln und Steinen.
	struct FWand
	{
		UProceduralMeshComponent* Netz = nullptr;
		TMap<int32, UInstancedStaticMeshComponent*> Teile;
		bool bGebaut = false, bShown = false;
	};
	void UpdateWand(const AntSim::SimWorld& World, const AntSim::CutInfo& Cut, int32 Seite, float GroundZ);
	/// Netz hochladen; Bewuchs, Wurzeln und Steine stellt danach PlaceUmlandInst auf.
	void ShowWandNetz(FWand& Wand, const struct FAntWandNetz& Netz);
	void ShowWandTeile(FWand& Wand, bool bShow);
	/// Baut ein Teil der Landschaft: hängt an dieser Komponente, ohne Kollision und Strahlen, Schatten bleibt stehen.
	void AddUmlandTeil(UPrimitiveComponent* C);
	/// Formen aufstellen; schon vorhandene Bauteile in Pool werden neu gefüllt, übrige geleert. Nur >= 0: allein diese Form.
	int32 PlaceUmlandInst(const std::vector<Deko::Inst>& Inst, const TCHAR* Prefix, TMap<int32, UInstancedStaticMeshComponent*>& Pool, int32 Nur = -1);
	/// Moos und trockenes Laub: ohne Scheibe bewegt ihr Material sie nicht sichtbar, dann zeichnet Nanite sie im billigen Weg.
	void SparsamZeichnen(UInstancedStaticMeshComponent* C, int32 Mesh, bool bOhneScheibe);

	bool bMarkerRead = false;
	bool bPlaced = false;
	bool bVisibleNow = true;
	bool bCarpetNow = true;          // Krümelboden (ant.teppich)
	FQuat ImportRot = FQuat::Identity;
	float ImportScale = 1.f;
	float WindNow = -1.f;            // zuletzt gesetzter Luftzug (ant.wind)
	bool bLeavesFar = false; // Übersicht: Schatten der Pflanzen stehen still
	int32 ShadowMode = -1;   // zuletzt gesetzte Schalter ant.gras.schatten und ant.gras.strahlen
	float GrassNow = 1.f;             // Grasdichte beim letzten Aufstellen (ant.gras)
	int32 UmlandZuletzt = -1;         // zuletzt weggelassene Seite der Landschaft
	const void* PieceCut = nullptr;   // Nestöffnung, zu der die Teile passen (nur zum Vergleichen)
	int32 NextPiece = 0;
	TArray<FPiece> Pieces;           // nur Teile, die dem Boden folgen
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UMeshComponent>> Leaves; // alles mit Glas- und Windmaterial
	struct FUmlandFeld { TArray<UPrimitiveComponent*> Teile; bool bShown = false; }; // UmlandTeile hält sie fest
	FUmlandFeld Umland[8]; // Deko::UmlandFelder
	bool bUmland = false;            // aufgebaut
	float UmlandWind = -1.f;
	FWand WandEnden[4], WandBecken;  // je Seite die Enden neben dem Becken, dazu das Stück vor dem Becken auf der gezeigten Seite
	int32 WandSeite = -1;
	const void* WandCut = nullptr;   // Nestöffnung, mit der die Wand gebaut ist (nur zum Vergleichen)
	unsigned long long WandStand = 0;
	double WandNext = 0.0;
	TSharedPtr<struct FAntWandJob> WandJob;      // rechnet im Hintergrund oder wird gerade Form für Form gezeigt
	TSharedPtr<struct FAntWandJob> WandGezeigt;  // steht im Bild
	int32 WandStufe = -1;                        // -1 = Netz noch nicht hochgeladen, sonst nächste Form
	std::shared_ptr<const Deko::Land::Form> WandGelaende; // bleibt bis zum nächsten Aufstellen gleich
	bool bGlassOpen = false;         // Natur: Pflanzen im Becken hängen über die Kante, keine Scheibe hält sie auf
	TMap<UMaterialInterface*, UMaterialInstanceDynamic*> UmlandStoffe; // die Bauteile halten sie fest
	UPROPERTY(Transient) TArray<TObjectPtr<UPrimitiveComponent>> UmlandTeile;
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> BruchParts;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> BruchRoots;
	bool bStream = false;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> StreamWater;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StreamRock;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StreamFall;
};
