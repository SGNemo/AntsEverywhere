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
	constexpr float MaxBlur = 0.014f;  // Zerstreuungskreis eines unendlich fernen Punkts, Anteil der Bildbreite (0,03 machte in Runde 24 Gras und Fels matschig)
	constexpr float FullCm = 2.f;      // so nah oder näher: volle Unschärfe
	constexpr float NoneCm = 8.f;      // ab hier alles scharf: bei 14 war Gras aus 4,5 cm noch weich (PC-Runde 26, 51_gras_nah gegen makro 0)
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
		return MaxBlur * std::max(Strength, 0.f) * (1.f - T * T * (3.f - 2.f * T));
	}

	/// Schärfebereich in cm Tiefe: Near bis Far soll scharf aussehen. Von dort aus ist der Zerstreuungskreis nach vorn und
	/// hinten gleich groß, wenn die Schärfe auf Focus() liegt (nicht in der Mitte, sondern etwas davor).
	struct Range
	{
		float Near = 0.f, Far = 0.f;
		float Focus() const { return 2.f * Near * Far / std::max(Near + Far, 1e-3f); }
	};

	/// Größte Unschärfe (wie BlurAt), bei der an den Enden des Bereichs höchstens SharpCm verschwimmen: ein Zehntel einer Beinbreite. Ab etwa
	/// zwei Bildpunkten zeichnet Unreal dünne Beine halb durchscheinend (Vermutung nach PC-Test 26b).
	inline float SharpBlur(const Range& R, float FovDeg)
	{
		constexpr float SharpCm = 0.0012f;
		const float Width = 2.f * R.Focus() * std::tan(FovDeg * 0.5f * 3.14159265f / 180.f); // Bildbreite in cm an der Schärfe
		return SharpCm / std::max(Width, 0.01f) * (R.Far + R.Near) / std::max(R.Far - R.Near, 1e-3f);
	}

	/// FovDeg = waagrechter Bildwinkel. Sharp = dieser Bereich bleibt scharf (0 = nur die Schärfeebene). Dünne Linse: Kreis = f² / (N (S - f)), f = SensorMm / (2 tan(Fov/2)).
	inline Lens For(float FocusCm, float FovDeg, float Strength, const Range& Sharp = Range())
	{
		Lens L;
		L.FocusCm = std::max(FocusCm, MinFocusCm);
		float B = BlurAt(L.FocusCm, Strength);
		// Ein Rest bleibt immer, sonst sähe ein tief gestaffelter Klumpen wieder nach Spielzeug ohne Raumtiefe aus
		if (Sharp.Far > Sharp.Near && Sharp.Near > 0.f) B = std::min(B, std::max(SharpBlur(Sharp, FovDeg), 0.3f * B));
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

	/// Tiefenbereich der angepeilten Ameise samt Beinen und der Nachbarn im Klumpen. Eine Schärfeebene auf der Vorderseite eines
	/// Körpers ließ die Beine und alle Tiere darüber und darunter verschwimmen (PC-Test 26b, nur ShowFlag.DepthOfField 0 half).
	template <class TBodies, class TVisible>
	Range SharpRange(const TBodies& Bodies, int Count, const AntSim::float3& Cam, const AntSim::float3& Fwd, float TanHalf,
	                 int Focus, float FocusDepth, TVisible&& Visible)
	{
		using AntSim::float3;
		constexpr float Reach = 0.09f;    // so weit reichen Beine und Fühler vor und hinter die Körpermitte (cm, Arbeiterin)
		constexpr float Middle = 0.5f;    // Bildmitte, Anteil der halben Bildbreite
		constexpr float Deep = 0.6f;      // weiter weg gehört es nicht mehr zum selben Klumpen (cm)
		Range R{ FocusDepth, FocusDepth };
		for (int I = 0; I < Count; I++)
		{
			const auto& B = Bodies[I];
			if (!B.init) continue;
			const float3 M = B.thorax - Cam;
			const float D = AntSim::math::dot(M, Fwd);
			if (I != Focus && (std::abs(D - FocusDepth) > Deep || D < 0.2f || AntSim::math::length(M - Fwd * D) > Middle * D * TanHalf || !Visible(B.thorax))) continue;
			for (const float3& P : { B.head, B.thorax, B.gaster })
			{
				const float Depth = AntSim::math::dot(P - Cam, Fwd);
				R.Near = std::min(R.Near, Depth - Reach * B.scale);
				R.Far = std::max(R.Far, Depth + Reach * B.scale);
			}
		}
		R.Near = std::max(R.Near, 0.2f);
		R.Far = std::max(R.Far, R.Near);
		return R;
	}
}
