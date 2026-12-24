// Rundes Glas: Zylinder mit poliertem Rand, Glasboden und Matte als glattes Mesh (AAntTerrarium::BuildStaticParts).
#pragma once
#include "CoreMinimal.h"

class UMaterialInterface;
class UProceduralMeshComponent;

struct FAntRoundGlass
{
	// Alles in cm und Unreal-Achsen relativ zum Terrarium; Z = 0 ist die Unterkante der Erde.
	FVector2D Center = FVector2D::ZeroVector;
	float Radius = 8.77f;   // Innenseite der Wand
	float Height = 18.f;
	float Glass = 0.3f;     // Wandstärke
	float Floor = 0.14f;    // Dicke des Glasbodens
	float Pad = 0.06f;      // Matte unter dem Glasboden
	/// Öffnung für den Schlauch: Seite in Unreal Y (-1, +1, 0 = keine), Höhe und halbe Kantenlänge
	int32 OpenSide = 0;
	float HoleZ = 0.f, HoleHalf = 0.f;

	UMaterialInterface* GlassMat = nullptr;
	UMaterialInterface* EdgeMat = nullptr;
	UMaterialInterface* PadMat = nullptr;

	/// Wall (im Röntgen ausgeblendet) = Glaswand mit rundem Rand, feine Kantenlinie. Base = Boden, Matte.
	void Build(UProceduralMeshComponent* Wall, UProceduralMeshComponent* Base) const;

	/// Ebene Seitenscheibe (Flächen quer zu Unreal Y) mit quadratischer Öffnung, aus einem Stück: Aus vier Quadern
	/// gebaut, sah man deren Stoßflächen als schräge helle Streifen im Glas. Low/High = Ecken der Scheibe.
	static void BuildPane(UProceduralMeshComponent* Mesh, const FVector& Low, const FVector& High, float HoleX, float HoleZ, float HoleHalf, UMaterialInterface* Mat);

	/// Ring um eine Achse entlang Unreal Y (Anstecker und Klemmringe am Schlauch), Außenkanten leicht gerundet.
	/// At = Mitte, Width = Länge entlang der Achse, Inner/Outer = Radien.
	static void BuildRing(UProceduralMeshComponent* Mesh, const FVector& At, float Width, float Inner, float Outer, UMaterialInterface* Mat);
};
