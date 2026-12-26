// Landschaft um das Terrarium herum ("wie draußen in der Natur"): Der Boden geht an den Scheiben ohne Stufe weiter, steigt nach
// außen etwas an und ist bewachsen, Felsen und Stämme werden nach außen größer. Vier Felder links,
// rechts, hinten, vorn und vier Ecken dazwischen (rundes Glas: vier Viertelringe). Das Feld, in dem die Kamera steht, und seine Ecken
// werden nicht gezeigt, sonst wäre der Schnitt durch die Erde und damit das Nest verdeckt; die Nachbarn enden dort als Erdabbruch. Nur Bild, die Ameisen merken davon nichts.
// Reines C++ ohne Unreal, Vorschau: Tools/Deko/draussen.py.
#pragma once

#include <vector>

#include "BachForm.h"
#include "DekoLayout.h"

namespace Deko
{
	enum UmlandSeite { UmlandLinks, UmlandRechts, UmlandHinten, UmlandVorn, UmlandSeiten, UmlandEckeLH = UmlandSeiten, UmlandEckeRH, UmlandEckeLV, UmlandEckeRV, UmlandFelder };

	struct UmlandFeld
	{
		std::vector<AntSim::float3> pos, normal; // cm, Sim-Achsen
		std::vector<int> tri;                    // Vorderseite gegen den Uhrzeigersinn (rechte Hand, y oben)
		std::vector<float> nass;                 // Nässe des Bodens je Ecke am Bach (0..1,1), leer = überall trocken
		Bach bach;                               // Wasserfläche, nur im Feld vorn
		std::vector<Inst> inst;                  // column = -1: folgt keinem Boden
	};

	/// boden = Höhe (cm), bis zu der der Erdabbruch hinunterreicht (Waldboden unter dem Becken).
	void BuildUmland(const AntSim::SimWorld& w, float boden, UmlandFeld (&out)[UmlandFelder]);

	/// Bleibt ein Feld weg, wenn die Kamera auf dieser Seite steht? Ecken gehören zu beiden Seiten.
	bool UmlandWeg(int feld, int seite);

	/// Seite, auf der ein Punkt (cm, Sim-Achsen) liegt, -1 = über dem Becken: dann dürfen alle Felder zu sehen sein.
	int UmlandSeiteVon(const AntSim::GridInfo& g, float x, float z);
}
