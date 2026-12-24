#include "AntRoundGlass.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr int32 RoundSides = 192; // ein Stück ist an der Wand 2,9 mm breit, der Umriss wirkt rund

	/// Flächen, die durch Drehen eines Profils (Abstand von der Achse, Höhe) um die Hochachse entstehen.
	struct FLathe
	{
		FVector2D Center;
		TArray<FVector> V, N;
		TArray<int32> Tri;
		TArray<FVector2D> Uv;

		/// Band zwischen zwei Profilpunkten. NA/NB = Normalen (radial, hoch) an beiden Enden. Skip: Stück weglassen (Öffnung).
		void Band(FVector2D A, FVector2D B, FVector2D NA, FVector2D NB, TFunctionRef<bool(float)> Skip)
		{
			for (int32 k = 0; k < RoundSides; k++)
			{
				const float A0 = 2.f * PI * k / RoundSides, A1 = 2.f * PI * (k + 1) / RoundSides;
				if (Skip((A0 + A1) * 0.5f)) continue;
				const int32 First = V.Num();
				for (int32 c = 0; c < 4; c++)
				{
					const float Ang = (c & 1) ? A1 : A0;
					const FVector2D& Pt = (c & 2) ? B : A;
					const FVector2D& Nm = (c & 2) ? NB : NA;
					const FVector Dir(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
					V.Add(FVector(Center.X, Center.Y, 0.f) + Dir * Pt.X + FVector(0.f, 0.f, Pt.Y));
					N.Add((Dir * Nm.X + FVector(0.f, 0.f, Nm.Y)).GetSafeNormal());
					Uv.Add(FVector2D(Ang * Pt.X, Pt.Y));
				}
				Quad(First);
			}
		}

		/// Umlaufrichtung so wählen, dass die Fläche von der Seite ihrer Normalen sichtbar ist: In Unreal zeigt
		/// Cross(B - A, C - A) dafür GEGEN die Normale (andersherum sieht man nur die Rückseiten durch das Glas hindurch).
		void Quad(int32 F)
		{
			Triangle(F, F + 1, F + 3);
			Triangle(F, F + 3, F + 2);
		}
		void Triangle(int32 A, int32 B, int32 C)
		{
			const FVector X = FVector::CrossProduct(V[B] - V[A], V[C] - V[A]);
			if (X.SizeSquared() < 1e-14f) return; // an der Achse fallen Ecken zusammen
			const bool bTurn = FVector::DotProduct(X, N[A] + N[B] + N[C]) > 0.f;
			Tri.Add(A); Tri.Add(bTurn ? C : B); Tri.Add(bTurn ? B : C);
		}

		void Commit(UProceduralMeshComponent* Mesh, int32 Section, UMaterialInterface* Mat) const
		{
			static const TArray<FLinearColor> NoColors;
			static const TArray<FProcMeshTangent> NoTangents;
			if (!Mesh || Tri.Num() == 0) return;
			Mesh->CreateMeshSection_LinearColor(Section, V, Tri, N, Uv, NoColors, NoTangents, false);
			if (Mat) Mesh->SetMaterial(Section, Mat);
		}
	};
}

void FAntRoundGlass::Build(UProceduralMeshComponent* Wall, UProceduralMeshComponent* Base) const
{
	const float Ri = Radius, Ro = Radius + Glass;
	const auto Whole = [](float) { return false; };
	// Runder Wulst: Mitte (Abstand, Höhe), Radius, Bogen ab der Innenseite über oben
	const auto Round = [&Whole](FLathe& L, float Rm, float Z, float r, float Sweep) {
		constexpr int32 Arc = 8;
		for (int32 i = 0; i < Arc; i++)
		{
			const float a0 = Sweep * i / Arc, a1 = Sweep * (i + 1) / Arc;
			const FVector2D n0(-FMath::Cos(a0), FMath::Sin(a0)), n1(-FMath::Cos(a1), FMath::Sin(a1));
			L.Band(FVector2D(Rm, Z) + n0 * r, FVector2D(Rm, Z) + n1 * r, n0, n1, Whole);
		}
	};

	// Wand: innen und außen, um die Öffnung herum in drei Höhen geteilt
	if (GlassMat)
	{
		FLathe W;
		W.Center = Center;
		const auto Hole = [this](float Ang) {
			return FMath::Sin(Ang) * OpenSide > 0.f && FMath::Abs(FMath::Cos(Ang)) * Radius < HoleHalf;
		};
		TArray<float> Cuts;
		Cuts.Add(0.f);
		if (OpenSide != 0) { Cuts.Add(HoleZ - HoleHalf); Cuts.Add(HoleZ + HoleHalf); }
		Cuts.Add(Height);
		for (int32 i = 0; i + 1 < Cuts.Num(); i++)
		{
			const bool bHole = OpenSide != 0 && i == 1;
			const FVector2D In(-1.f, 0.f), Out(1.f, 0.f);
			if (bHole)
			{
				W.Band(FVector2D(Ri, Cuts[i]), FVector2D(Ri, Cuts[i + 1]), In, In, Hole);
				W.Band(FVector2D(Ro, Cuts[i]), FVector2D(Ro, Cuts[i + 1]), Out, Out, Hole);
			}
			else
			{
				W.Band(FVector2D(Ri, Cuts[i]), FVector2D(Ri, Cuts[i + 1]), In, In, Whole);
				W.Band(FVector2D(Ro, Cuts[i]), FVector2D(Ro, Cuts[i + 1]), Out, Out, Whole);
			}
		}
		// Feuerpolierter Rand: halbrund und klar wie die Wand
		Round(W, (Ri + Ro) * 0.5f, Height, Glass * 0.5f, PI);
		W.Commit(Wall, 0, GlassMat);
	}

	// Nur ein feiner grünlicher Kern im Rand, ein deckender Wulst in voller Glasdicke wirkte wie ein Plastikring
	FLathe Core;
	Core.Center = Center;
	Round(Core, (Ri + Ro) * 0.5f, Height + Glass * 0.5f - 0.03f, 0.035f, 2.f * PI);
	Core.Commit(Wall, 1, EdgeMat);

	FLathe Rim;
	Rim.Center = Center;
	// Glasboden mit abgerundeter Außenkante, oben unter der Erde
	const float Soft = 0.05f;
	Rim.Band(FVector2D(0.f, 0.f), FVector2D(Ro, 0.f), FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), Whole);
	Rim.Band(FVector2D(Ro, 0.f), FVector2D(Ro, Soft - Floor), FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), Whole);
	for (int32 i = 0; i < 4; i++)
	{
		const float a0 = PI * 0.5f * i / 4, a1 = PI * 0.5f * (i + 1) / 4;
		const FVector2D n0(FMath::Cos(a0), -FMath::Sin(a0)), n1(FMath::Cos(a1), -FMath::Sin(a1));
		const FVector2D C(Ro - Soft, Soft - Floor);
		Rim.Band(C + n0 * Soft, C + n1 * Soft, n0, n1, Whole);
	}
	Rim.Commit(Base, 0, EdgeMat);

	// Dunkle Matte darunter
	FLathe Mat;
	Mat.Center = Center;
	const float Rp = Ro - 0.15f;
	Mat.Band(FVector2D(0.f, -Floor), FVector2D(Rp, -Floor), FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), Whole);
	Mat.Band(FVector2D(Rp, -Floor), FVector2D(Rp, -Floor - Pad), FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), Whole);
	Mat.Commit(Base, 1, PadMat);
}

void FAntRoundGlass::BuildPane(UProceduralMeshComponent* Mesh, const FVector& Low, const FVector& High, float HoleX, float HoleZ, float HoleHalf, UMaterialInterface* Mat)
{
	FLathe L; // hier nur als Sammler für Ecken und Dreiecke
	const auto Face = [&L](const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Normal) {
		const int32 First = L.V.Num();
		for (const FVector& P : {A, B, C, D})
		{
			L.V.Add(P);
			L.N.Add(Normal);
			L.Uv.Add(FVector2D(P.X, P.Z));
		}
		L.Quad(First);
	};
	// Beide Seiten als Gitter 3 x 3 ohne die Mitte. Die Öffnung selbst bleibt ohne Rand, der Ring verdeckt ihn.
	const float X[4] = {(float)Low.X, HoleX - HoleHalf, HoleX + HoleHalf, (float)High.X};
	const float Z[4] = {(float)Low.Z, HoleZ - HoleHalf, HoleZ + HoleHalf, (float)High.Z};
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		const float Y = (float)(Side < 0 ? Low.Y : High.Y);
		for (int32 i = 0; i < 3; i++)
		for (int32 k = 0; k < 3; k++)
		{
			if (i == 1 && k == 1) continue;
			Face(FVector(X[i], Y, Z[k]), FVector(X[i + 1], Y, Z[k]), FVector(X[i], Y, Z[k + 1]), FVector(X[i + 1], Y, Z[k + 1]), FVector(0.f, Side, 0.f));
		}
	}
	// Oberkante. Vorn, hinten und unten stößt die Scheibe an Glas, dort sieht man keine Fläche.
	Face(FVector(Low.X, Low.Y, High.Z), FVector(High.X, Low.Y, High.Z), FVector(Low.X, High.Y, High.Z), FVector(High.X, High.Y, High.Z), FVector(0.f, 0.f, 1.f));
	L.Commit(Mesh, 0, Mat);
}

void FAntRoundGlass::BuildRing(UProceduralMeshComponent* Mesh, const FVector& At, float Width, float Inner, float Outer, UMaterialInterface* Mat)
{
	const auto Whole = [](float) { return false; };
	const float Half = Width * 0.5f, Soft = FMath::Min(0.05f, FMath::Min(Width * 0.25f, (Outer - Inner) * 0.4f));
	const FVector2D In(-1.f, 0.f), Out(1.f, 0.f), Up(0.f, 1.f), Down(0.f, -1.f);
	FLathe L;
	L.Center = FVector2D::ZeroVector;
	L.Band(FVector2D(Inner, -Half), FVector2D(Inner, Half), In, In, Whole);
	L.Band(FVector2D(Inner, Half), FVector2D(Outer - Soft, Half), Up, Up, Whole);
	L.Band(FVector2D(Outer, Half - Soft), FVector2D(Outer, Soft - Half), Out, Out, Whole);
	L.Band(FVector2D(Outer - Soft, -Half), FVector2D(Inner, -Half), Down, Down, Whole);
	constexpr int32 Arc = 5;
	for (int32 i = 0; i < Arc; i++)
	{
		const float a0 = PI * 0.5f * i / Arc, a1 = PI * 0.5f * (i + 1) / Arc;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const FVector2D n0(FMath::Cos(a0), Side * FMath::Sin(a0)), n1(FMath::Cos(a1), Side * FMath::Sin(a1));
			const FVector2D C(Outer - Soft, Side * (Half - Soft));
			L.Band(C + n0 * Soft, C + n1 * Soft, n0, n1, Whole);
		}
	}
	// Von der Hochachse auf Unreal Y legen. Y und Z zu tauschen spiegelt, darum die Dreiecke umdrehen.
	for (FVector& P : L.V) P = At + FVector(P.X, P.Z, P.Y);
	for (FVector& P : L.N) P = FVector(P.X, P.Z, P.Y);
	for (int32 i = 0; i + 2 < L.Tri.Num(); i += 3) Swap(L.Tri[i + 1], L.Tri[i + 2]);
	L.Commit(Mesh, 0, Mat);
}
