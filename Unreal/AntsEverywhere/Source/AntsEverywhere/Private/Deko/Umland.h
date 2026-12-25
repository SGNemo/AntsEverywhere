// Landschaft um das Terrarium herum ("wie draußen in der Natur"): Der Boden geht an den Scheiben ohne Stufe weiter, steigt nach
// außen etwas an und ist bewachsen, Felsen und Stämme werden nach außen größer. Vier Felder, an den Ecken schräg getrennt:
// links, rechts, hinten, vorn. Das Feld, in dem die Kamera steht, wird nicht gezeigt, sonst wäre der Schnitt durch die Erde und
// damit das Nest verdeckt; seine Nachbarn enden dort als Erdabbruch. Nur Bild, die Ameisen merken davon nichts.
// Reines C++ ohne Unreal, Vorschau: Tools/Deko/draussen.py.
#pragma once

#include <vector>

#include "DekoLayout.h"

namespace Deko
{
	enum UmlandSeite { UmlandLinks, UmlandRechts, UmlandHinten, UmlandVorn, UmlandFelder };

	struct UmlandFeld
	{
		std::vector<AntSim::float3> pos, normal; // cm, Sim-Achsen
		std::vector<int> tri;                    // Vorderseite gegen den Uhrzeigersinn (rechte Hand, y oben)
		std::vector<Inst> inst;                  // column = -1: folgt keinem Boden
	};

	/// boden = Höhe (cm), bis zu der der Erdabbruch hinunterreicht (Waldboden unter dem Becken).
	void BuildUmland(const AntSim::SimWorld& w, float boden, UmlandFeld (&out)[UmlandFelder]);

	/// Feld, in dem ein Punkt (cm, Sim-Achsen) liegt, -1 = über dem Becken: dann dürfen alle Felder zu sehen sein.
	int UmlandSeiteVon(const AntSim::GridInfo& g, float x, float z);
}
