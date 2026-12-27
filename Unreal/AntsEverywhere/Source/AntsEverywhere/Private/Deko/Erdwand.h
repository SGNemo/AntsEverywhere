// Erdwand in der Umgebung Natur: der Schnitt durch den Boden als Netz mit echtem Relief (Krümel, Steine, Ausbrüche) aus einem
// Foto-Scan. Höhe (ErdwandHoehe.inc) und Farbe (M_Erdwand) stammen aus demselben Bild, Tools/Deko/erdwand_backen.py.
// Sie steht auf der Seite der Kamera wenige Millimeter vor der Scheibe und läuft links und rechts in die Landschaft weiter. Wo
// Ameisen an der Scheibe gegraben haben, hat sie ein Loch mit flachem Rand. Nur Bild. Reines C++ ohne Unreal.
#pragma once

#include <memory>
#include <vector>

#include "Umland.h"

namespace Deko
{
	struct WandNetz
	{
		std::vector<AntSim::float3> pos, normal; // cm, Sim-Achsen; die Normale zeigt gerade nach außen, das Relief bringt das Material
		std::vector<AntSim::float2> uv;          // Anteil von Breite und Tiefe des Scans, y = 0 an der Oberfläche
		std::vector<AntSim::float3> hang;        // Steigung der Wand nach rechts und nach unten im Bild, Überstand (cm)
		std::vector<AntSim::float3> fein;        // dasselbe genau an diesem Punkt, nicht gemittelt; z = 0..1, wie sehr sich das Foto hier zöge
		bool gespiegelt = false;                 // das Bild läuft von außen gesehen nach links
		std::vector<int> tri;                    // Vorderseite gegen den Uhrzeigersinn wie UmlandFeld
		std::vector<Inst> inst;                  // Grasnarbe, Wurzeln und Steine an der Wand; column = -1
	};

	/// Relief des Scans für die Wand der Nestöffnung (AntSim::NestWindow): wie weit sie an Spalte u, Höhe y vorsteht, in Zellen um die
	/// mittlere Lage, u + y * U. seite zählt wie CutInfo (0 vorn, 1 links, 2 hinten, 3 rechts), hoehe ist InitialHeight. Gleicher Ort im
	/// Scan wie bei der Erdwand und in M_Sand (Grube): Steine und Klumpen laufen vom Rand in die Grube weiter.
	void WandRelief(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int seite, std::vector<float>& out);

	/// Farbe der Aufnahme in der Grube an Spalte u, Höhe y (Zellen) als Inst::tint für Krümel: Sie sehen aus wie die Erde, auf der sie
	/// liegen. hell = Helligkeit dazu. Ort wie bei WandRelief.
	struct WandFarbe
	{
		WandFarbe(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int seite);
		float operator()(float u, float y, float hell) const;
		int seite;
		float cell;
		std::vector<float> kante;
	};

	/// Oberkante der Erde (cm, Sim-Höhe) an acht Stellen längs der Wand, für M_Sand (KanteA, KanteB). seite wie bei WandRelief.
	void WandKante(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int seite, float out[8]);

	/// Die beiden Enden neben dem Becken auf der Seite seite (UmlandSeite), fest. Mit zweitem Becken fehlt das rechte.
	void BuildWandEnden(const AntSim::SimWorld& w, float boden, int seite, WandNetz& out);

	namespace Land { struct Form; }
	/// Form des Geländes; hängt nur vom Startzustand ab, gilt also bis zum nächsten Init der Welt
	std::shared_ptr<const Land::Form> WandForm(const AntSim::SimWorld& w);

	/// Was das Stück vor dem Becken über den Boden wissen muss, herauskopiert: Damit rechnet BuildWandBecken neben der Simulation.
	struct WandBild
	{
		std::shared_ptr<const Land::Form> form;
		float boden = 0.0f, cell = 0.0f, tief = 0.0f; // tief = Unterkante der untersten Zelle (cm)
		int seite = 0, nu = 0, ny = 0;
		std::vector<unsigned char> fest;              // Raster vor der Scheibe, 1 = Erde gleich dahinter
		std::vector<float> oben;                      // Oberkante je Spalte (cm)
		std::vector<AntSim::float2> raus;             // Richtung nach außen je Spalte
	};
	/// Sieht am Boden nach (rund 0,3 ms). stand = Kennzahl des gezeigten Zustands; bleibt sie gleich, kommt false zurück.
	bool PruefeWandBecken(const AntSim::SimWorld& w, const AntSim::CutInfo& cut, const std::shared_ptr<const Land::Form>& form, float boden, int seite,
	                      unsigned long long& stand, WandBild& bild);
	void BuildWandBecken(const WandBild& bild, WandNetz& out);

	/// Das Stück vor dem Becken selbst: folgt der Oberfläche am Rand und lässt offen, wo keine Erde ist oder cut sie ausblendet.
	/// stand = Kennzahl des gezeigten Zustands; bleibt sie gleich, wird nichts gebaut und false zurückgegeben. Beides in einem.
	bool BuildWandBecken(const AntSim::SimWorld& w, const AntSim::CutInfo& cut, float boden, int seite, unsigned long long& stand, WandNetz& out);
}
