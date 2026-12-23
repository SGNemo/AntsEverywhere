// Der Hochzeitsflug: eine Sommerwiese, in der ein Nest seine Geflügelten freilässt. Eine Jungkönigin steigt am Halm hoch,
// fliegt, paart sich, landet, wirft die Flügel ab und läuft ins Reagenzglas. Dieser Teil weiß nur, was wann wo ist: Kamera,
// Ameisen, Pflanzen, Text. Gezeichnet wird es in Unreal (AAntIntro) und als Vorschau in der Cloud (Tools/IntroLab).
// Achsen wie die Simulation: x rechts, y oben, z nach hinten, cm. Reines C++ ohne Unreal.
#pragma once
#include "IntroWalker.h"
#include <memory>
#include <vector>

namespace Intro
{
	/// Feste Teile der Wiese; Namen in MeshNames (SM_*), Ordner Deko oder Wiese.
	enum Mesh : int
	{
		GrasHochA, GrasHochB, GrasMittelA, GrasMittelB, GrasKleinA, GrasKleinB, GrasHalmA, GrasHalmB,
		LoewenzahnA, LoewenzahnB, KrautA,                                        // Ordner Wiese
		MoosA, MoosB, MoosC, KleeA, KleeB, KleeD, LaubA, LaubB, LaubC,          // Ordner Deko
		KieselA, KieselB, KieselC, KiesA, KiesB, KiesC, KrumeA, KrumeB, RindenkruemelA, ZweigA,
		MeshCount
	};
	extern const char* const MeshNames[MeshCount];
	constexpr int FirstDekoMesh = MoosA;

	struct Placed { int mesh; float3 pos, up; float yaw, scale, tint; };

	struct Camera
	{
		float3 pos, target;
		float fov = 40.0f;       // waagerecht, Grad
		float focus = 5.0f;      // cm bis zur scharfen Ebene
		float blur = 1.0f;       // Unschärfe: 1 = Makro-Objektiv, 0 = alles scharf
		float fill = 0.0f;       // Aufheller neben der Kamera (lx an der scharfen Ebene), gegen das Gegenlicht
	};

	struct Frame
	{
		Camera cam;
		float black = 0.0f;              // 0 Bild, 1 schwarz
		const char* text = "";           // Untertitel deutsch, UTF-8
		const char* textEn = "";         // derselbe auf Englisch
		float textAlpha = 0.0f;
		bool cut = false;                // neue Einstellung: keine Bewegungsunschärfe zum letzten Bild
		AntVis::PoseFrame ants;
		std::vector<Walker>* animals = nullptr;   // nur für den vorgerechneten Film (Tools/IntroLab/kino): alle Tiere des Bilds
		float3 dropped[2];                        // abgeworfene Flügel, up = 0 solange sie noch dran sind
		float3 droppedUp[2];
	};

	/// Lage des Reagenzglases (Achse vom geschlossenen Ende zur Öffnung).
	struct TubePose { float3 pos; float3 axis; };

	class Film
	{
	public:
		Film();
		~Film();
		static float Duration();
		/// Zeit setzen (rechnet in festen Schritten vorwärts; rückwärts beginnt von vorn) und Bild bauen.
		void At(float t, Frame& out);

		static float Ground(float x, float z);
		static float3 Normal(float x, float z);
		/// Boden: innen fein (um das Nest), außen grob. Eckenfarbe R = 1 (sauber), wie die Steine der Deko.
		static void GroundMesh(AntVis::MeshData& fine, AntVis::MeshData& coarse);
		/// Der Halm, an dem die Königin hochläuft (uv.y = Höhe).
		static void StalkMesh(AntVis::MeshData& out);
		static void Scene(std::vector<Placed>& out);
		/// Himmel und Horizont: Kugel, von innen gesehen, UV passend zum Rundum-Foto (wiese_himmel).
		static void DomeMesh(AntVis::MeshData& out, float radius);
		/// Richtung, in die das Sonnenlicht fällt (passt zur Sonne im Foto).
		static float3 SunDirection();
		static TubePose Tube();

	private:
		struct State;
		std::unique_ptr<State> st;
		void Step(float dt);
	};
}
