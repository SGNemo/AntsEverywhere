// Wasserfläche des Bachs als Dreiecke, ohne Unreal (dieselbe Rechnung wie die Cloud-Vorschau Tools/Deko).
// Lauf, Spiegel und Ufer kommen aus der Simulation (AntSim::Habitat::Stream, StreamEdge).
#pragma once
#include <functional>
#include <vector>
#include "antsim/SimWorld.h"

namespace Deko
{
	struct Bach
	{
		std::vector<AntSim::float3> pos, normal; // cm, Sim-Achsen; am Ufer zieht sich das Wasser etwas hoch
		std::vector<AntSim::float2> tief;        // Tiefe (cm), Abstand zum Ufer (cm, negativ = im Wasser)
		std::vector<AntSim::float2> fluss;       // Strömung (cm/s) in x und z
		std::vector<int> tri;
		AntSim::float3 fels;                     // Nullpunkt von SM_Bachfels und SM_Wasserfall (cm)
		AntSim::float3 fall;                     // hier trifft der Wasserfall auf (cm)
	};

	/// false = kein Bach in diesem Terrarium.
	bool BuildBach(const AntSim::SimWorld& w, Bach& out);

	/// Der Bach läuft vor der Scheibe in der Landschaft weiter (Umland.cpp, Feld vorn), fällt mit dem Boden, wird schmaler und
	/// versickert zwischen Steinen und Laub. Leer beim runden Glas oder ohne Bach.
	struct Auslauf
	{
		struct Stelle { AntSim::float2 p; float halb, spiegel, weg; }; // cm; spiegel = Höhe des Wassers
		std::vector<Stelle> lauf;
		float scheibe = 0.0f;                                         // z der vorderen Scheibe (cm)

		/// boden = Höhe der Landschaft (cm) an einem Punkt, noch ohne Bach
		void Bauen(const AntSim::SimWorld& w, const std::function<float(AntSim::float2)>& boden);
		/// Nächste Stelle der Mitte; false = weiter als grenze (cm) vom Ufer weg. ufer = Abstand zum Ufer (cm, negativ = im Wasser)
		bool Nah(AntSim::float2 p, float grenze, Stelle& s, float& ufer, AntSim::float2& richtung) const;
		/// Bodenhöhe mit Bachbett und Böschung
		float Hoehe(AntSim::float2 p, float h) const;
		/// Nässe des Bodens (0..1,1)
		float Nass(AntSim::float2 p) const;
		void Wasser(Bach& out) const;
	};

	/// Nässe der Erde am Ufer (0..1,25, wie UV 0 des Sands) an einem Punkt der Oberfläche (cm).
	float BankWet(const AntSim::Habitat& h, const AntSim::float3& p);
}
