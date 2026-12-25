// Krümel, Steinchen und feine Wurzeln auf der aufgebrochenen Erde vor dem Nest (Nestlicht, AntSim::NestWindow). Nur Bild.
// Ohne Unreal-Includes: Tools/NestLab benutzt dieselbe Datei. Jede Spalte der Scheibe würfelt für sich, darum bleibt beim
// Weitergraben alles liegen, was nicht selbst betroffen ist.
#pragma once
#include "DekoLayout.h"
#include "antsim/NestWindow.h"
#include <vector>

namespace Deko
{
	/// Feine Wurzel: Punkte von oben nach unten (cm, Sim-Achsen), Halbmesser je Punkt (cm).
	struct Root
	{
		std::vector<AntSim::float3> at;
		std::vector<float> r;
	};
	/// Röhrennetz aller Wurzeln (Dreiecke nach außen gegen den Uhrzeigersinn in Sim-Achsen).
	struct RootMesh
	{
		std::vector<AntSim::float3> pos, nrm;
		std::vector<AntSim::float2> uv;
		std::vector<int> idx;
	};
	struct Bruch
	{
		std::vector<Inst> loose;
		RootMesh roots;
	};

	/// Was BuildBruch vom Boden braucht. Nur Verweise: Die Felder müssen leben, solange gerechnet wird.
	struct BruchBoden
	{
		AntSim::GridInfo Grid;
		AntSim::NativeArray<AntSim::byte> Cells;
		AntSim::NativeArray<int> InitialHeight, HeightMap;
	};

	void BuildBruch(const BruchBoden& soil, const AntSim::NestWindow& win, Bruch& out);
	void BuildBruch(const AntSim::SimWorld& w, const AntSim::NestWindow& win, Bruch& out);
}
