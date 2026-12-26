// Erdwand in der Umgebung Natur: der Schnitt durch den Boden als Netz mit echtem Relief (Krümel, Steine, Ausbrüche) aus einem
// Foto-Scan. Höhe (ErdwandHoehe.inc) und Farbe (M_Erdwand) stammen aus demselben Bild, Tools/Deko/erdwand_backen.py.
// Sie steht auf der Seite der Kamera wenige Millimeter vor der Scheibe und läuft links und rechts in die Landschaft weiter. Wo
// Ameisen an der Scheibe gegraben haben, hat sie ein Loch mit flachem Rand. Nur Bild. Reines C++ ohne Unreal.
#pragma once

#include <vector>

#include "Umland.h"

namespace Deko
{
	struct WandNetz
	{
		std::vector<AntSim::float3> pos, normal; // cm, Sim-Achsen; die Normale zeigt gerade nach außen, das Relief bringt das Material
		std::vector<AntSim::float2> uv;          // Anteil von Breite und Tiefe des Scans, y = 0 an der Oberfläche
		std::vector<int> tri;                    // Vorderseite gegen den Uhrzeigersinn wie UmlandFeld
		std::vector<Inst> inst;                  // Grasnarbe, Wurzeln und Steine an der Wand; column = -1
	};

	/// Relief des Scans für die Wand der Nestöffnung (AntSim::NestWindow): wie weit sie an Spalte u, Höhe y vorsteht, in Zellen um die
	/// mittlere Lage, u + y * U. seite zählt wie CutInfo (0 vorn, 1 links, 2 hinten, 3 rechts), hoehe ist InitialHeight. Gleicher Ort im
	/// Scan wie bei der Erdwand und in M_Sand (Grube): Steine und Klumpen laufen vom Rand in die Grube weiter.
	void WandRelief(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int seite, std::vector<float>& out);

	/// Oberkante der Erde (cm, Sim-Höhe) an acht Stellen längs der Wand, für M_Sand (KanteA, KanteB). seite wie bei WandRelief.
	void WandKante(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int seite, float out[8]);

	/// Die beiden Enden neben dem Becken auf der Seite seite (UmlandSeite), fest. Mit zweitem Becken fehlt das rechte.
	void BuildWandEnden(const AntSim::SimWorld& w, float boden, int seite, WandNetz& out);

	/// Das Stück vor dem Becken selbst: folgt der Oberfläche am Rand und lässt offen, wo keine Erde ist oder cut sie ausblendet.
	/// stand = Kennzahl des gezeigten Zustands; bleibt sie gleich, wird nichts gebaut und false zurückgegeben.
	bool BuildWandBecken(const AntSim::SimWorld& w, const AntSim::CutInfo& cut, float boden, int seite, unsigned long long& stand, WandNetz& out);
}
