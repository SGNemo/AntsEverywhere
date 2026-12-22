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
	float Pad = 0.15f;      // Matte unter dem Glasboden
	/// Öffnung für den Schlauch: Seite in Unreal Y (-1, +1, 0 = keine), Höhe und halbe Kantenlänge
	int32 OpenSide = 0;
	float HoleZ = 0.f, HoleHalf = 0.f;

	UMaterialInterface* GlassMat = nullptr;
	UMaterialInterface* EdgeMat = nullptr;
	UMaterialInterface* PadMat = nullptr;

	/// Abschnitt 0 in Wall = Glaswand (im Röntgen ausgeblendet), Base = Rand, Boden, Matte.
	void Build(UProceduralMeshComponent* Wall, UProceduralMeshComponent* Base) const;
};
