// Umrechnung zwischen Simulation (Unity-Achsen: x rechts, y oben, z nach hinten; Einheit cm)
// und Unreal (X vorne/hinten, Y rechts, Z oben; Einheit cm).
// Abbildung: Unreal (X, Y, Z) = (sim.z, sim.x, sim.y). Das ist eine zyklische Vertauschung, die Händigkeit
// bleibt also gleich (Dreiecke behalten ihre Umlaufrichtung). Die vordere Scheibe (sim -z) liegt bei Unreal -X.
#pragma once
#include "CoreMinimal.h"
#include "antsim/umath.h"

namespace SimSpace
{
	inline FVector ToUE(const AntSim::float3& v) { return FVector(v.z, v.x, v.y); }
	inline FVector3f ToUEf(const AntSim::float3& v) { return FVector3f(v.z, v.x, v.y); }
	inline AntSim::float3 ToSim(const FVector& v) { return AntSim::float3((float)v.Y, (float)v.Z, (float)v.X); }

	/// Lage wie Unitys Matrix4x4.TRS(pos, LookRotation(fwd, up), scale) für ein Mesh, dessen lokale Achsen
	/// ebenfalls umgerechnet sind (lokal X = vorne, Y = rechts, Z = oben). Skalierung (sx, sy, sz) in Unity-Achsen.
	inline FTransform TRS(const AntSim::float3& pos, const AntSim::float3& fwd, const AntSim::float3& up, const AntSim::float3& scale)
	{
		const FVector F = ToUE(fwd), U = ToUE(up);
		FRotator R = FRotationMatrix::MakeFromXZ(F.IsNearlyZero() ? FVector::ForwardVector : F, U.IsNearlyZero() ? FVector::UpVector : U).Rotator();
		return FTransform(R, ToUE(pos), FVector(scale.z, scale.x, scale.y));
	}
}
