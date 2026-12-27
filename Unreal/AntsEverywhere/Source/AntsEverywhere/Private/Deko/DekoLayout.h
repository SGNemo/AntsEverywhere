// Verteilt die Deko des Terrariums (Moos, Kies, Krümel, Pflanzen) auf dem Startgelände. Ohne Unreal-Includes:
// Tools/Deko/vorschau baut dieselbe Datei und rechnet damit die Bilder in der Cloud.
// Alles ist fest gesetzt (gleicher Startwert): das Terrarium sieht jedes Mal gleich aus. Die festen Steine, Rinden und Zweige
// kommen aus der Simulation (AntSim::Habitat::Deco), alles andere hier ist nur Bild.
#pragma once
#include "antsim/SimWorld.h"
#include <vector>

namespace Deko
{
	/// Alle Formen; Dateinamen in MeshNames (Rohdaten/Deko/*.glb, in Unreal /Game/AntsEverywhere/Deko/*).
	enum Mesh : int
	{
		SteinPlatte, SteinGrau, SteinBraun, KieselA, KieselB, KieselC, KieselD, RindeA, RindeB,
		ZweigA, ZweigB, ZweigC, ZweigD, ZweigE, // bis hier Reihenfolge = AntSim::DecoShape
		KiesA, KiesB, KiesC,
		RindenkruemelA, RindenkruemelB,
		MoosA, MoosB, MoosC, MoosD,
		CalatheaA, CalatheaB, Farn, KleeA, KleeB, KleeC, KleeD, Blattpflanze,
		LaubA, LaubB, LaubC, LaubD,
		KrumeA, KrumeB,
		NadelA, NadelB, // trockene Fichtennadeln
		KoernerA, KoernerB, KoernerC, KoernerD, // Flecken von 3 mm mit Sandkörnern und Würzelchen
		TeppichA, TeppichB, TeppichC, // Flecken von 7 mm, dicht mit losen Krümeln bedeckt
		// Biotop (biotop_backen.py)
		FelsA, FelsB, FelsC, FelsD, FelsE, FelsF, // Reihenfolge = AntSim::DecoShape::RockA..BranchB
		AstA, AstB,
		SplittA, SplittB, SplittC, SplittD, SplittE,
		KieferA, KieferB, TanneA,
		HalmA, HalmB, HalmC, HalmD, HalmE,
		GrasA, GrasB, GrasC, GrasD, GrasE, GrasF, GrasG, GrasH,
		WedelA, WedelB, WedelC,
		KrautA, KrautB, KrautC, KrautD, KrautE,
		LoewenzahnA, LoewenzahnB,
		FelsG, FelsH, FelsI, FelsJ, FelsK, FelsL, Stamm, // Reihenfolge = AntSim::DecoShape::RockG..Trunk
		ImmergruenA, ImmergruenB, ImmergruenC,
		// Waldstreu (streu_backen.py): einzelne Buchenblätter (rund 2,6 cm), Flecken Laubstreu (rund 8 cm), Wurzelfilz und Wurzeln in der Erdwand
		// (G ist ein einzelnes Glied, Erdwand.cpp reiht sie aneinander), Broesel = Handvoll Krümel aller Größen für die Abbruchkante
		FalllaubA, FalllaubP = FalllaubA + 15, StreuA, StreuH = StreuA + 7, WurzelA, WurzelG = WurzelA + 6, BroeselA, BroeselB, BroeselC,
		ErdstueckA, ErdstueckB, ErdstueckC, ErdstueckD, // Stück gebrochener Erdwand aus eingebetteten Brocken und Krümeln
		FlechtenA, FlechtenL = FlechtenA + 11, FlechtenStamm, // liegen genau auf FelsA bis FelsL und dem Stamm, gleiche Lage und Größe
		MeshCount
	};
	/// Kleinteile: tausende, für Abprall-Licht ohne Bedeutung
	inline bool IsTiny(int i) { return (i >= KrumeA && i <= TeppichC) || (i >= KiesA && i <= RindenkruemelB) || (i >= SplittA && i <= SplittE) || (i >= BroeselA && i <= FlechtenStamm); }
	/// Körnchen, Krümelboden und Flechten werfen keinen eigenen Schatten
	inline bool IsFlat(int i) { return (i >= KoernerA && i <= TeppichC) || (i >= FlechtenA && i <= FlechtenStamm); }
	/// Moos, Blätter, Bäumchen: bewegen sich im Luftzug und bleiben vor der Scheibe
	/// Halbmesser (cm) ausladender Pflanzenteile bei Größe 1, 0 = klein oder kein Teil, das Wasser verdecken kann
	inline float Ausladung(int i)
	{
		if (i >= StreuA && i <= StreuH) return 3.6f;
		if (i >= FalllaubA && i <= FalllaubP) return 1.3f;
		if (i >= WedelA && i <= WedelC) return 2.1f;
		if (i >= GrasA && i <= GrasH) return 1.0f;
		if (i >= HalmA && i <= HalmE) return 1.3f;
		if (i >= KrautA && i <= KrautE) return 0.9f;
		if (i == AstA || i == AstB) return 3.0f;
		return 0.0f;
	}
	inline bool IsLeaf(int i) { return (i >= MoosA && i <= LaubD) || (i >= KieferA && i <= LoewenzahnB) || (i >= ImmergruenA && i <= StreuH); }
	extern const char* const MeshNames[MeshCount];
	/// Textursatz/Material je Form: "steine" -> M_Deko_steine
	extern const char* const MeshMaterials[MeshCount];

	/// Inst::height von Krümelflecken, die erst erscheinen, wenn Aushub ihre Säule deckt
	constexpr float Vorrat = -1.0f;

	struct Inst
	{
		int mesh = 0;
		AntSim::float3 pos;     // cm, Sim-Achsen; Fuß auf dem Boden
		AntSim::float3 up;      // Hochachse der Form
		float yaw = 0;          // Drehung um up (Bogenmaß)
		float scale = 1;
		float tint = 0;         // 0..1, Farbunterschied je Stück
		float height = 0;       // cm über dem Boden: steigt der Sand darüber, ist das Teil verschüttet; Vorrat = erst auf Aushub zu sehen
		int column = -1;        // Säule (x + sizeX·z), deren Höhe es folgt; -1 = liegt fest
		float ground = 0;       // Bodenhöhe (cm) dieser Säule beim Aufstellen
	};

	/// Legt auf jeden trockenen Felsen und Stamm ab from seine Flechten.
	void Flechten(std::vector<Inst>& all, size_t from = 0);

	/// Feld für Moos bzw. Kies an der Stelle (Anteil 0..1 von Breite und Tiefe), 0..1. Auch fürs Bodenmaterial nutzbar.
	float MossAt(float fx, float fz);
	float GravelAt(float fx, float fz);

	/// Was wo in Beständen wächst (cm, Sim-Achsen x und z), 0..1. Gilt im Becken wie in der Landschaft ringsum: Moosmatten, Grashorste und
	/// Laub laufen über die Scheiben hinweg weiter, von oben ist kein Rechteck zu sehen.
	namespace Bestand
	{
		inline float N(AntSim::float2 p, float f, float o) { return AntSim::noise::cnoise(p * f + o); }
		inline float S(float a, float b, float x) { const float t = AntSim::math::saturate((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
		inline float Moos(AntSim::float2 p) { return S(-0.10f, 0.30f, N(p, 0.105f, 41.0f) + 0.35f * N(p, 0.34f, 7.0f) + 0.12f * N(p, 1.3f, 3.0f)); }
		inline float Gras(AntSim::float2 p) { return S(-0.10f, 0.55f, N(p, 0.085f, 87.0f) + 0.55f * N(p, 0.27f, 19.0f) + 0.15f * N(p, 0.9f, 77.0f)) * (1.0f - 0.5f * Moos(p)); }
		inline float Farn(AntSim::float2 p) { return S(0.05f, 0.5f, N(p, 0.07f, 133.0f) + 0.3f * N(p, 0.3f, 51.0f)); }
		inline float Kraut(AntSim::float2 p) { return S(0.12f, 0.6f, N(p, 0.13f, 211.0f) + 0.4f * N(p, 0.5f, 23.0f)); }
		inline float Laub(AntSim::float2 p) { return AntSim::math::saturate(1.0f - 0.95f * Moos(p)) * S(-0.75f, 0.05f, N(p, 0.12f, 167.0f) + 0.3f * N(p, 0.5f, 61.0f)); }
	}

	/// grass: Dichte von Gras und Kräutern im Biotop, 0 = keine, 1 = normal, 2 = doppelt. Mehr Dichte setzt nur weitere Büschel
	/// dazwischen, die anderen bleiben stehen.
	void Build(const AntSim::SimWorld& w, std::vector<Inst>& out, float grass = 1.0f);

	/// Krümel, die auf frischem Aushub obenauf liegen, statt darunter zu verschwinden: Aushub besteht selbst aus Krümeln. Größere
	/// bleiben verschüttet, die Ameisen kennen sie nur an ihrem alten Platz.
	inline bool Aushubkruemel(int mesh, float scale) { return (mesh >= KoernerA && mesh <= TeppichC) || ((mesh == KrumeA || mesh == KrumeB) && scale < 0.11f); }

	/// Oberfläche über der Säule, über 5 x 5 Säulen weich gemittelt: Höhe in Zellen und Hochachse. Schächte zählen nicht mit.
	/// Zurück kommt, wie groß ein Fleck mit Halbmesser rand (Zellen) höchstens sein darf (Anteil), damit er auf Graten nicht übersteht.
	float Aushub(const AntSim::SimWorld& w, int column, float rand, float& height, AntSim::float3& up, bool anfang = false);
	/// Halbmesser eines Krümelflecks in cm bei Größe 1, 0 = einzelner Krümel
	inline float Fleckrand(int mesh) { return mesh >= TeppichA && mesh <= TeppichC ? 0.35f : mesh >= KoernerA && mesh <= KoernerD ? 0.18f : 0.0f; }

	/// Kies und größere Erdkrümel als Körner für die Ameisenkörper (AntSim::GrainMap): Sie klettern darüber statt hindurch.
	void Grains(const std::vector<Inst>& all, std::vector<AntSim::GroundGrain>& out);

	/// Schacht und Gänge an der Scheibe bekommen krümelige Ränder statt schnurgerader: Sand-Ecken bis 4 mm hinter dem Glas
	/// rücken entlang der Scheibe um höchstens 0,7 mm, direkt am Glas auch etwas auf und ab. Nur aus der Lage gerechnet,
	/// passt also über Chunks hinweg. Weiter innen bleibt die Höhe unverändert: Dort laufen Ameisen auf der Fläche.
	inline void RoughGlassEdge(const AntSim::GridInfo& g, AntSim::float3& p)
	{
		const AntSim::float3 q = (p - g.origin) / g.cell;
		if (q.y < 1.0f || q.x > (float)g.WallHi(0) + 0.02f) return;
		const float Depth = 4.0f;
		float dist;
		AntSim::float3 along(0, 0, 0);
		if (g.Round())
		{
			const AntSim::float2 d = AntSim::float2(q.x, q.z) - g.Axis(q.x) - AntSim::float2(0.5f, 0.5f);
			const float l = AntSim::math::length(d);
			dist = g.roundR - l;
			if (dist > Depth || l < 1.0f) return;
			along = AntSim::float3(-d.y / l, 0, d.x / l);
		}
		else
		{
			const float dz = AntSim::math::min(q.z, (float)g.size.z - q.z), dx = AntSim::math::min(q.x, (float)g.WallHi(0) - q.x);
			dist = AntSim::math::min(dx, dz);
			if (dist > Depth) return;
			const float corner = AntSim::math::saturate((AntSim::math::max(dx, dz) - Depth) / Depth); // in der Glasecke stehen bleiben
			along = dz < dx ? AntSim::float3(corner, 0, 0) : AntSim::float3(0, 0, corner);
		}
		const float u = p.x + 1.7f * p.z, v = p.y, fade = AntSim::math::saturate((Depth - dist) / 2.5f);
		auto n = [&](float s, float o) { return AntSim::noise::cnoise(AntSim::float2(u * s + o, v * s - o)); };
		p += along * (fade * (0.050f * n(3.7f, 5.0f) + 0.020f * n(11.0f, 17.0f)));
		if (dist < 0.02f) p.y += 0.030f * n(3.7f, 31.0f) + 0.013f * n(11.0f, 47.0f);
	}
}
