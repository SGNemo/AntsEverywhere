// Eine Ameise im Spielstart (Wiese, Luft, Reagenzglas): Körper folgt einer Fläche, die Füße bleiben beim Laufen stehen
// (Dreifuß-Gang wie AntRig), Fühler tasten, Flügel falten, schlagen und brechen ab. Reines C++ ohne Unreal.
#pragma once
#include "Ants/Core/AntPose.h"
#include "antsim/AntRig.h"
#include <functional>

namespace Intro
{
	using AntSim::float2;
	using AntSim::float3;
	using AntSim::float4;

	/// Untergrund: nächster Punkt q und Normale n zu p.
	using Surface = std::function<void(const float3& p, float3& q, float3& n)>;

	float Hash(unsigned a, unsigned b);                 // 0..1
	float Smooth(float a, float b, float x);            // 0..1, weich

	/// weiches Rauschen -1..1 über der Zeit, je seed eine andere Kurve
	float Drift(float t, unsigned seed);

	/// Alle Gelenke einer Ameise in einem Augenblick (aus Walker::Bones).
	struct Skeleton
	{
		float3 head, thorax, gaster, up, fwd, headFwd, headUp;
		float3 joint[AntSim::RigLayout::JointsPerAnt];
	};

	struct Walker
	{
		float3 pos;                 // Punkt am Boden unter der Brust (in der Luft: Mitte der Brust)
		float3 fwd = float3(0, 0, 1);
		float3 up = float3(0, 1, 0);
		float size = 1.0f;          // 1 = Arbeiterin (4,3 mm)
		unsigned char sex = 0;      // 0 Arbeiterin, 1 Königin, 2 Männchen
		unsigned id = 0;
		unsigned colony = 0;      // Königin: Startwert der Kolonie (AntLook::colony), damit sie im Glas und im Terrarium gleich aussieht
		bool air = false;           // fliegt: Beine hängen, Körper frei im Raum
		float open = 0.0f;          // Flügel: 0 gefaltet auf dem Rücken, 1 seitlich ausgestellt
		float beat = 0.0f;          // 0..1 Flügelschlag (als Bewegungsunschärfe gezeichnet)
		bool wing[2] = { false, false }; // links, rechts vorhanden
		float busy = 1.0f;          // Fühler: 0 ruhig, 1 tasten eifrig
		float crouch = 0.0f;        // 0..1 Körper abgesenkt
		float curl = 0.0f;          // 0..1 Hinterleib nach unten gekrümmt
		float groom = 0.0f;         // 0..1 zieht den rechten Fühler durch das Putzbein (Vorderbein)
		float age = 1e9f;

		/// Neue Lage übernehmen und Beine einen Zeitschritt weiter bewegen. s darf in der Luft fehlen.
		void Move(const float3& p, const float3& dir, float dt, const Surface* s);
		/// focus, aperture (cm): schwirrende Flügel verblassen mit der Unschärfe des Objektivs. Unreal zeichnet Durchsichtiges erst nach der
		/// Tiefenunschärfe, sonst blieben vom verschwommenen Männchen nur gestochen scharfe Flügel übrig. aperture 0 = alles scharf.
		void Draw(AntVis::PoseFrame& out, const float3& cam, float time, float focus = 1.0f, float aperture = 0.0f) const;
		/// Haltung in diesem Augenblick: Gang mit Schwanken, suchender Kopf, tastende Fühler, Putzen, hängende Beine im Flug
		void Bones(float time, Skeleton& out) const;
		/// Flügelgelenk und Länge (für abgeworfene Flügel).
		float3 Hinge() const;
		float WingLength() const { return (sex == 1 ? 0.60f : 0.50f) * size; }
		/// Schlagwinkel (rad) in Zeitlupe: über 100 Schläge je Sekunde wären nur ein Schleier, der Film zeigt sie verlangsamt
		float FlapPhase(float time) const;
		void Snap() { ready = false; }  // Beine beim nächsten Move neu aufsetzen
		float Ride() const;

	private:
		bool ready = false;
		float phase = 0.0f;
		float moving = 0.0f;
		float3 foot[6], from[6];
		bool swing[6] = {};
		float3 head, thorax, gaster;    // geglättete Lage über dem Untergrund
	};

	/// Ein Flügel, Gelenk in hinge; side = Seite nach außen, back = nach hinten; open wie Walker::open, lift = Schlagwinkel (rad).
	/// veil > 0: nur eine dünne Lage des Schleiers eines schlagenden Flügels mit dieser Deckkraft. fade 0..1: ruhender Flügel verblasst.
	void PushWing(AntVis::PoseFrame& out, const float3& hinge, const float3& fwd, const float3& up, int side, float length, float open, float lift, float veil = 0.0f, float fade = 0.0f);
}
