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
		MeshCount
	};
	extern const char* const MeshNames[MeshCount];
	/// Textursatz/Material je Form: "steine" -> M_Deko_steine
	extern const char* const MeshMaterials[MeshCount];

	struct Inst
	{
		int mesh = 0;
		AntSim::float3 pos;     // cm, Sim-Achsen; Fuß auf dem Boden
		AntSim::float3 up;      // Hochachse der Form
		float yaw = 0;          // Drehung um up (Bogenmaß)
		float scale = 1;
		float tint = 0;         // 0..1, Farbunterschied je Stück
		float height = 0;       // cm über dem Boden: steigt der Sand darüber, ist das Teil verschüttet
		int column = -1;        // Säule (x + sizeX·z), deren Höhe es folgt; -1 = liegt fest
		float ground = 0;       // Bodenhöhe (cm) dieser Säule beim Aufstellen
	};

	/// Feld für Moos bzw. Kies an der Stelle (Anteil 0..1 von Breite und Tiefe), 0..1. Auch fürs Bodenmaterial nutzbar.
	float MossAt(float fx, float fz);
	float GravelAt(float fx, float fz);

	void Build(const AntSim::SimWorld& w, std::vector<Inst>& out);
}
