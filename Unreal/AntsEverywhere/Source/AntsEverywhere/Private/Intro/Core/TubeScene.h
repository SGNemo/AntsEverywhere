// Das Reagenzglas: Glas, Wasser hinter Watte, Königin mit ihrer ersten Brut und den ersten Arbeiterinnen. Wie viele es sind,
// rechnet AntSim::FoundingTube; hier bekommt jedes Tier seinen Platz. Reines C++ ohne Unreal.
#pragma once
#include "IntroWalker.h"
#include "antsim/FoundingTube.h"
#include <map>
#include <vector>

namespace Intro
{
	/// Maße in cm; a = Abstand vom geschlossenen Ende entlang der Achse.
	struct TubeShape
	{
		static constexpr float Length = 14.0f, Inner = 0.75f, Outer = 0.85f;
		static constexpr float Water = 4.6f;     // bis hier Wasser
		static constexpr float Cotton = 5.9f;    // bis hier die nasse Watte
		static constexpr float Plug = 11.4f;     // ab hier der Stopfen
		static constexpr float PlugEnd = 14.7f;
	};

	/// Formen im eigenen Raum des Glases: Achse = +x, oben = +y, geschlossenes Ende bei x = 0, Mitte der Achse im Ursprung.
	void TubeGlassMesh(AntVis::MeshData& out);
	void TubeWaterMesh(AntVis::MeshData& out);
	/// Luftblase, die oben im Wasser schwimmt.
	void TubeBubbleMesh(AntVis::MeshData& out);
	/// Fläche auf dem Tisch für Schatten und Lichtlinie des Glases; uv = (cm nach hinten, cm längs)
	void TubeShadowMesh(AntVis::MeshData& out);
	/// which 0 = nasse Watte am Wasser, 1 = Stopfen
	void TubeCottonMesh(AntVis::MeshData& out, int which);

	class TubeView
	{
	public:
		/// Bringt Königin, Brut und Arbeiterinnen auf den Stand von t. dt = Anzeigezeit in s.
		void Update(const AntSim::FoundingTube& t, float dt);
		/// Zeichnet in den eigenen Raum des Glases (siehe oben). cam im selben Raum.
		void Draw(AntVis::PoseFrame& out, const float3& cam) const;
		void Reset() { *this = TubeView(); }
		float3 QueenAt() const { return queen.pos; }
		void SetColony(unsigned seed) { queen.colony = seed; }

	private:
		struct Item { float3 at; float yaw = 0, roll = 0, age = 0; int stage = 0; bool seen = false; };
		struct Nurse { Walker w; float a = 7.2f, phi = 0, heading = 0, turn = 0, wait = 0; bool seen = false; };
		std::map<int, Item> brood;
		std::map<int, Nurse> workers;
		Walker queen; // queen.colony = Nest-Nummer (SetColony): dieselbe Königin wie später im Terrarium
		bool started = false, alive = true;
		float time = 0.0f, qa = 8.7f, qGoal = 8.6f, qWait = 6.0f;
		AntSim::Random rng = AntSim::Random(4711u);
	};
}
