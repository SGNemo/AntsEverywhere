// Tonregie: entscheidet, was man gerade hört. Liest die Simulation (ohne sie zu ändern) und die Kamera und liefert je Bild
// Lautstärken der Schleifen, einzelne Klänge mit Ort und die Musik. Abgespielt wird es in Unreal (UAntSound) und als Hörprobe in
// der Cloud (Tools/TonLab). Reines C++ ohne Unreal; Achsen und cm wie die Simulation.
//
// Klangbild: weit weg ist nur ein stilles Zimmer zu hören. Je näher die Kamera ans Glas kommt, desto mehr klingt es, als läge
// ein Mikrofon an der Scheibe: Kiefer an der Erde, fallende Krümel, nachrieselnder Sand, viele kleine Füße.
// Jeder dieser Klänge gehört zu etwas, das in der Simulation wirklich passiert.
#pragma once
#include <random>
#include <vector>
#include "antsim/umath.h"

namespace AntSim { class SimWorld; }

namespace AntTon
{
	using AntSim::float3;

	enum Loop : int { Krabbeln, Gewimmel, Zimmer, Tag, Nacht, Wiese, Fliege, Kaefer, Koenigin, LoopCount };
	enum Shot : int { Korn, Graben, Rieseln, Tropfen, Wasserschale, Giessen, Klopfen, Ablegen, Schalter, Anstecken, Tippen, Pinsel, ShotCount };
	enum Music : int { Erde, Sandkorn, MusikNacht, Hochzeitsflug, Winter, MusicCount };

	/// Dateinamen in Rohdaten/Ton und /Game/AntsEverywhere/Ton; Einzelklänge mit mehreren Fassungen enden auf _1, _2, ...
	extern const char* const LoopNames[LoopCount];
	extern const char* const ShotNames[ShotCount];
	extern const int ShotVariants[ShotCount];
	extern const char* const MusicNames[MusicCount];

	/// Lautstärke der Musik bei Regler 100 %, passend zu den Geräuschen.
	constexpr float MusicGain = 0.55f;

	/// Dieser Schleife gibt Out::loopAt einen Ort im Raum.
	inline bool Placed(Loop l) { return l == Fliege || l == Kaefer; }

	struct Play
	{
		Shot shot = Korn;
		int variant = 0;         // 0 .. ShotVariants - 1
		float gain = 1.0f, pitch = 1.0f;
		bool placed = false;     // at gilt (cm, Simulation), sonst kommt der Klang aus der Mitte
		float3 at;
	};

	enum class Stage : int { Terrarium, Menu, Film, Tube };

	struct Input
	{
		const AntSim::SimWorld* world = nullptr; // nur lesen, die Simulation steht währenddessen; nullptr = keine da
		float3 camera;           // cm
		float dt = 0.0f;         // echte Sekunden seit dem letzten Aufruf
		float tempo = 1.0f;      // Zeitraffer
		bool paused = false;
		Stage stage = Stage::Terrarium;
		float filmTime = 0.0f;   // s, nur Stage::Film
	};

	struct Out
	{
		float loop[LoopCount] = {};     // 0..1, schon geglättet
		float loopPitch[LoopCount] = {};
		float3 loopAt[LoopCount];
		std::vector<Play> shots;
		int startMusic = -1;            // Music: jetzt beginnen
		float musicFrom = 0.0f;         // s, ab hier
		float stopMusic = 0.0f;         // > 0: laufende Musik in so vielen Sekunden ausblenden
	};

	class Regie
	{
	public:
		explicit Regie(unsigned seed = 1) : rng(seed) {}
		/// Ein Bild. musicPlaying = läuft gerade ein Stück?
		void Update(const Input& in, bool musicPlaying, Out& out);
		/// Nach Neustart oder Anstecken: Zustände der Ameisen neu merken, statt lauter Ereignisse zu melden.
		void Reset() { before.clear(); falls = -1; }

		/// Klänge zu einem Eingriff des Halters (Namen wie UAntHabitatComponent::Keeper, dazu giessen, anstecken, tippen).
		static void Keeper(const char* action, float value, std::vector<Play>& out);

		/// 0..1: Wie laut ist etwas in dieser Entfernung (cm)?
		static float Near(float cm);

		static constexpr float ShotsPerSecond = 9.0f; // mehr einzelne Klänge gibt es nie, auch nicht im Zeitraffer

	private:
		struct Event { Shot shot; float gain; float3 at; };
		void Ants(const Input& in, float& crowd, std::vector<Event>& events);
		void Soil(const Input& in, std::vector<Event>& events);
		void Animals(const Input& in, float* want, Out& out);
		void Background(const Input& in, float* want);
		void Score(const Input& in, bool musicPlaying, Out& out);
		float Rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

		std::mt19937 rng;
		std::vector<unsigned char> before;   // je Ameise: trug sie im letzten Bild ein Korn?
		int falls = -1, collapses = 0;
		float fallen = 0.0f;                 // gerade gerutschte Zellen (klingt ab)
		float budget = 0.0f, slideWait = 0.0f;
		float level[LoopCount] = {};
		int lastVariant[ShotCount] = {};
		Stage lastStage = Stage::Terrarium;
		bool first = true;
		float musicWait = 0.0f;
		int lastMusic = -1;
		bool wasPlaying = false;
	};
}
