// Ablauf der Hinweise beim ersten Spielen: welcher gerade zu sehen ist und wann er als erledigt gilt.
// Ohne Unreal, Prüfung: Tools/HilfeLab. Texte und Anzeige: Private/Menu/AntHelp.cpp.
#pragma once
#include <cmath>

namespace AntHints
{
	/// Reihenfolge = Reihenfolge im Spiel. Die Nummern stehen als Bits in den Einstellungen: nur hinten anfügen.
	enum EHint : int { Look, Inside, Time, Feed, Keys, Num };

	/// Was der Spieler gerade eingestellt hat; aus den Änderungen erkennt Flow, was er schon kann.
	struct FView
	{
		float Yaw = 0.f, Pitch = 0.f, Distance = 0.f, TimeScale = 1.f;
		bool bXRay = false;
	};

	class Flow
	{
	public:
		static constexpr float FirstWait = 4.f;  // s bis zum ersten Hinweis
		static constexpr float Gap = 8.f;        // s Ruhe zwischen zwei Hinweisen
		static constexpr float Linger = 1.5f;    // s bleibt ein erledigter Hinweis noch stehen
		static constexpr float Longest = 60.f;   // s, danach geht er von selbst
		static constexpr float TurnNeeded = 15.f; // Grad

		bool bOn = true;
		unsigned Seen = 0; // Bit je Hinweis, wird gespeichert

		int Current() const { return Now; }
		bool AllSeen() const { return Seen == (1u << Num) - 1u; }

		/// Der Spieler hat es selbst getan (auch bevor der Hinweis kam: dann kommt er gar nicht mehr).
		void Did(EHint H) { Done |= 1u << H; }
		/// Kamera wurde vom Spiel versetzt: diese Änderung zählt nicht als Bedienung.
		void Rebase() { bHave = false; }
		/// Weggeklickt. true = speichern.
		bool Dismiss()
		{
			if (Now < 0) return false;
			Finish();
			return true;
		}
		void SetOn(bool b) { bOn = b; Now = -1; Wait = FirstWait; }
		void Again() { Seen = Done = 0; Turned = 0.f; bNearer = false; SetOn(true); }

		/// Je Bild. bFree = nichts verdeckt das Terrarium (Menü, Film, Einstellungen, Messung). true = Seen hat sich geändert, speichern.
		bool Tick(float Dt, const FView& V, bool bFree)
		{
			if (!bFree) { bHave = false; return false; }
			if (bHave) Watch(V);
			Last = V;
			bHave = true;
			if (!bOn) return false;
			Dt = std::fmin(Dt, 0.1f); // ein Ruckler verschluckt keinen Hinweis
			if (Now >= 0)
			{
				Shown += Dt;
				if (Done & (1u << Now)) DoneFor += Dt;
				if (DoneFor < Linger && Shown < Longest) return false;
				Finish();
				return true;
			}
			const unsigned Before = Seen;
			Seen |= Done;
			if (!AllSeen() && (Wait -= Dt) <= 0.f)
			{
				Now = 0;
				while (Seen & (1u << Now)) Now++;
				Shown = DoneFor = 0.f;
			}
			return Seen != Before;
		}

	private:
		void Watch(const FView& V)
		{
			Turned += std::fabs(V.Yaw - Last.Yaw) + std::fabs(V.Pitch - Last.Pitch);
			if (V.Distance < Last.Distance * 0.99f) bNearer = true;
			if (Turned >= TurnNeeded && bNearer) Did(Look);
			if (V.bXRay && !Last.bXRay) Did(Inside);
			if (V.TimeScale != Last.TimeScale) Did(Time);
		}
		void Finish()
		{
			Seen |= 1u << Now;
			Now = -1;
			Wait = Gap;
		}

		int Now = -1;
		unsigned Done = 0;
		float Wait = FirstWait, Shown = 0.f, DoneFor = 0.f, Turned = 0.f;
		bool bHave = false, bNearer = false;
		FView Last;
	};
}
