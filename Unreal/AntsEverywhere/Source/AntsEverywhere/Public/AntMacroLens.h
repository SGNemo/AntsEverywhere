// Makro-Objektiv der Kamera: wie stark unscharf wird es (Lens) und auf welche Ameise wird scharf gestellt (PickAnt).
// Ohne Unreal, damit es in der Cloud prüfbar ist (Tools/MakroLab).
//
// Warum nicht einfach eine Blendenzahl: Unreal rechnet die Brennweite aus Bildwinkel und Sensorbreite. Mit einem
// 36-mm-Sensor wären das bei 40 Grad 49 mm, die Kamera steht aber oft nur 10 bis 40 mm vor der Ameise. Näher als die
// Brennweite kann keine Linse scharf stellen, die Rechnung gäbe Unsinn. Darum wird der gedachte Sensor mit dem Abstand
// kleiner und die Unschärfe direkt vorgegeben, als Anteil der Bildbreite.
#pragma once
#include <algorithm>
#include <cmath>
#include "antsim/umath.h"

namespace AntMacro
{
	constexpr float FStop = 8.f;       // fest, wirkt nur zusammen mit SensorMm
	constexpr float MaxBlur = 0.03f;   // Zerstreuungskreis eines unendlich fernen Punkts, Anteil der Bildbreite
	constexpr float FullCm = 3.f;      // so nah oder näher: volle Unschärfe
	constexpr float NoneCm = 18.f;     // ab hier nur noch FarBlur
	constexpr float FarBlur = 0.0035f; // Übersicht: Nest und Ameisen bleiben scharf (rund 1 Bildpunkt), die Bäumchen weit dahinter nicht mehr wie ausgeschnitten
	constexpr float MinFocusCm = 0.3f;

	struct Lens
	{
		bool bOn = false;
		float FocusCm = 0.f, FStop = AntMacro::FStop, SensorMm = 0.f;
	};

	/// Unschärfe eines unendlich fernen Punkts (Anteil der Bildbreite) bei diesem Schärfeabstand.
	inline float BlurAt(float FocusCm, float Strength)
	{
		const float T = std::clamp((FocusCm - FullCm) / (NoneCm - FullCm), 0.f, 1.f);
		return std::max(Strength, 0.f) * (MaxBlur + (FarBlur - MaxBlur) * T * T * (3.f - 2.f * T));
	}

	/// FovDeg = waagrechter Bildwinkel. Dünne Linse: Kreis = f² / (N (S - f)), f = SensorMm / (2 tan(Fov/2)).
	inline Lens For(float FocusCm, float FovDeg, float Strength)
	{
		Lens L;
		L.FocusCm = std::max(FocusCm, MinFocusCm);
		const float B = BlurAt(L.FocusCm, Strength);
		if (B < 0.001f) return L; // unter 2 Bildpunkten in Full HD: aus, spart Grafikleistung
		const float C = 0.5f / std::tan(FovDeg * 0.5f * 3.14159265f / 180.f); // Brennweite je mm Sensorbreite
		L.SensorMm = std::max(L.FocusCm * 10.f * B * L.FStop / (C * C + B * L.FStop * C), 0.1f);
		L.bOn = true;
		return L;
	}

	/// Unschärfe eines Punkts in DepthCm Tiefe (Anteil der Bildbreite), nachgerechnet wie in Unreal. Nur zum Prüfen.
	inline float BlurOf(const Lens& L, float FovDeg, float DepthCm)
	{
		if (!L.bOn) return 0.f;
		const float F = L.SensorMm * 0.5f / std::tan(FovDeg * 0.5f * 3.14159265f / 180.f), S = L.FocusCm * 10.f, D = DepthCm * 10.f;
		return F * F / (L.FStop * (S - F)) * std::abs(D - S) / D / L.SensorMm;
	}

	/// Ameise, auf die scharf gestellt wird: die nächste an der Bildmitte. Die bisherige (Current) behält die Schärfe,
	/// bis sie deutlich aus der Mitte läuft, sonst spränge die Schärfe hin und her. Visible(Punkt) = nichts davor.
	/// Kamera und Körper im selben Raum (cm), Fwd normiert, TanHalf = tan(Bildwinkel/2). Ergebnis -1 = keine.
	template <class TBodies, class TVisible>
	int PickAnt(const TBodies& Bodies, int Count, const AntSim::float3& Cam, const AntSim::float3& Fwd, float TanHalf,
	            float MaxDepth, int Current, TVisible&& Visible, float& OutDepth)
	{
		using AntSim::float3;
		constexpr float Enter = 0.22f, Keep = 0.45f; // Abstand von der Mitte, Anteil der halben Bildbreite
		int Best = -1;
		float BestOff = Enter;
		auto Try = [&](int I, float Limit) {
			const auto& B = Bodies[I];
			if (!B.init) return;
			for (const float3& P : { B.head, B.thorax, B.gaster })
			{
				const float3 D = P - Cam;
				const float Depth = AntSim::math::dot(D, Fwd);
				if (Depth < 0.2f || Depth > MaxDepth) continue;
				const float Off = AntSim::math::length(D - Fwd * Depth) / (Depth * TanHalf);
				if (Off >= Limit || !Visible(P)) continue;
				Limit = Off;
				Best = I; BestOff = Off;
				OutDepth = Depth - 0.03f * B.scale; // Vorderseite des Körpers, nicht seine Mitte
			}
		};
		if (Current >= 0 && Current < Count) Try(Current, Keep);
		if (Best >= 0) return Best;
		for (int I = 0; I < Count; I++) Try(I, BestOff);
		return Best;
	}
}
