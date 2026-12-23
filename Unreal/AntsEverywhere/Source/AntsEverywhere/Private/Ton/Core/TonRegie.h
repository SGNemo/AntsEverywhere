// Tonregie: entscheidet, was man gerade hört: Zimmer, Wind am Tag, Grillen in warmen Nächten, Eingriffe des Halters und Musik.
// Liefert je Bild Lautstärken der Schleifen und den Start der Musik. Abgespielt wird es in Unreal (UAntSound) und als Hörprobe in
// der Cloud (Tools/TonLab). Reines C++ ohne Unreal und ohne Simulation.
//
// Klangbild (Entscheidung des Nutzers, 23.12.2026): nur, was man auch vor einem echten Terrarium hören würde.
// Schritte, Graben und fallende Körner der Ameisen gehören deshalb NICHT dazu. Wasser hat er vorerst auch abgewählt.
#pragma once
#include <random>
#include <vector>

namespace AntTon
{
	enum Loop : int { Zimmer, Tag, Nacht, Wiese, Koenigin, LoopCount };
	enum Shot : int { Klopfen, Ablegen, Schalter, Anstecken, Tippen, Pinsel, ShotCount };
	enum Music : int { Erde, Sandkorn, MusikNacht, Hochzeitsflug, Winter, Moos, MusicCount };

	/// Dateinamen in Rohdaten/Ton und /Game/AntsEverywhere/Ton
	extern const char* const LoopNames[LoopCount];
	extern const char* const ShotNames[ShotCount];
	extern const char* const MusicNames[MusicCount];

	/// Lautstärke der Musik bei Regler 100 %, passend zu den Geräuschen.
	constexpr float MusicGain = 0.55f;

	struct Play
	{
		Shot shot = Tippen;
		float gain = 1.0f, pitch = 1.0f;
	};

	enum class Stage : int { Terrarium, Menu, Film, Tube };

	struct Input
	{
		bool colony = false;     // gibt es eine Kolonie, gelten die nächsten beiden?
		float dayPhase = 0.25f;  // 0 = Lampe an, 0,25 Mittag, 0,5 Lampe aus
		float cold = 0.0f;       // 0 = Sommer, 1 = Winter
		float dt = 0.0f;         // echte Sekunden seit dem letzten Aufruf
		Stage stage = Stage::Terrarium;
		float filmTime = 0.0f;   // s, nur Stage::Film
	};

	struct Out
	{
		float loop[LoopCount] = {};     // 0..1, schon geglättet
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
		/// Klänge zu einem Eingriff des Halters (Namen wie UAntHabitatComponent::Keeper, dazu anstecken, tippen). Andere Namen bleiben still.
		static void Keeper(const char* action, float value, std::vector<Play>& out);

	private:
		void Background(const Input& in, float* want);
		void Score(const Input& in, bool musicPlaying, Out& out);
		float Rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

		std::mt19937 rng;
		float level[LoopCount] = {};
		Stage lastStage = Stage::Terrarium;
		bool first = true;
		float musicWait = 0.0f;
		int lastMusic = -1;
		bool wasPlaying = false;
	};
}
