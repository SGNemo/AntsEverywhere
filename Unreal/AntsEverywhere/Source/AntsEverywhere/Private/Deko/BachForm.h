// Wasserfläche des Bachs als Dreiecke, ohne Unreal (dieselbe Rechnung wie die Cloud-Vorschau Tools/Deko).
// Lauf, Spiegel und Ufer kommen aus der Simulation (AntSim::Habitat::Stream, StreamEdge).
#pragma once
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

	/// Nässe der Erde am Ufer (0..1,25, wie UV 0 des Sands) an einem Punkt der Oberfläche (cm).
	float BankWet(const AntSim::Habitat& h, const AntSim::float3& p);
}
