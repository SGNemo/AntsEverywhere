// Drei Kameras im Nest, ohne Unreal gerechnet (geprüft mit Tools/NestLab):
//   RideCam: sitzt auf dem Kopf einer Ameise und läuft mit, die eigenen Fühler ragen vorn ins Bild
//   WatchCam: steht in der Kammer und schaut der Pflege von Königin oder Brut zu
//   Fly:     freier Flug, der an der Erde entlanggleitet statt durch sie hindurch
// Alle Punkte in Simulations-Koordinaten (cm).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "antsim/umath.h"

namespace AntCam
{
	using AntSim::float3;
	namespace m = AntSim::math;

	constexpr float NearClip = 0.012f;   // cm; die Fühler beginnen 0,5 mm vor der Kamera
	constexpr float RideFov = 84.f;      // waagrecht, Grad
	constexpr float FlyFov = 60.f;
	constexpr float RideFocusCm = 0.3f;  // scharf auf den Fühlerspitzen
	constexpr float MaxBack = 1.6f;      // cm hinter der Ameise, ganz herausgezoomt
	constexpr float BodyRadius = 0.07f;  // so viel Abstand hält der freie Flug zur Erde (Gänge sind 0,3 cm weit)

	struct Pose { float3 pos, fwd = float3(0, 0, 1), up = float3(0, 1, 0); };

	inline float3 Turn(const float3& v, const float3& axis, float a)
	{
		return v * std::cos(a) + m::cross(axis, v) * std::sin(a) + axis * (m::dot(axis, v) * (1.f - std::cos(a)));
	}

	struct RideCam
	{
		bool bHas = false;
		static constexpr float Down = 0.36f; // Blick unter die Laufrichtung (Bogenmaß)
		float lean = -1.f;                   // um so viel hebt er sich gerade, weich nachgeführt
		float3 head, vel, fwd, up;
		float3 eye;        // Kamera im letzten Bild
		float3 seat;       // Platz der Kamera gegen den Kopf, weich nachgeführt
		float sky = -1.f;  // 1 = unter freiem Himmel, weich nachgeführt
		float reach = 1.f; // wie weit die Kamera auf ihrem Platz sitzt: unter niedriger Decke rückt sie an den Kopf

		void Reset() { bHas = false; }

		/// Ein Bild weiter. Yaw/Pitch = Umsehen mit der Maus (Grad), Back = cm hinter der Ameise (0 = aus ihrer Sicht).
		/// Solid(Punkt) = dort ist Erde.
		template <class TBody, class TSolid>
		Pose Step(const TBody& B, float Dt, float Yaw, float Pitch, float Back, TSolid&& Solid)
		{
			const float S = B.scale > 0.f ? B.scale : 1.f;
			const float3 F = m::normalizesafe(B.head - B.thorax, float3(0, 0, 1));
			const float3 U = m::normalizesafe(B.up - F * m::dot(B.up, F), float3(0, 1, 0));
			const bool bNew = !bHas || m::length(B.head - head) > 0.6f;
			// neu aufgesessen oder gesprungen (Zeitraffer): sofort dort, nicht hinterherfliegen
			if (bNew)
			{
				bHas = true; lean = sky = -1.f;
				head = B.head; vel = float3(0, 0, 0); fwd = F; up = U; reach = 1.f;
			}
			else if (Dt > 0.f)
			{
				// Ort: glättet das Zittern, hängt beim Laufen aber nicht nach (rechnet das Tempo mit)
				const float K = 1.f - std::exp(-Dt / 0.07f);
				head = head + vel * Dt;
				const float3 E = B.head - head;
				head = head + E * K;
				vel = vel + E * (K * K / (2.f - K) / Dt);
				// Blick: das Pendeln des Kopfs nur gedämpft. Beim Umklettern einer Kante dreht das Bild mit.
				const float KF = 1.f - std::exp(-Dt / 0.25f), KU = 1.f - std::exp(-Dt / 0.35f);
				fwd = m::normalizesafe(m::lerp(fwd, m::dot(fwd, F) < -0.95f ? m::normalizesafe(F + U * 0.4f, F) : F, KF), F);
				up = m::lerp(up, m::dot(up, U) < -0.95f ? m::normalizesafe(U + F * 0.4f, U) : U, KU);
				up = m::normalizesafe(up - fwd * m::dot(up, fwd), U);
			}

			// Unter niedriger Decke rückt die Kamera vors Gesicht zwischen die Fühler, nicht in den Kopf hinein: Dort sah man ihn
			// als aufgeschnittene Schale mit schwebenden Härchen (PC-Runde 23)
			const float3 Face = head + fwd * (0.075f * S) + up * (0.01f * S);
			const float3 Seat = Back < 0.02f && !Solid(Face) ? Face : head + up * (0.03f * S);
			// Aus ihrer Sicht: dicht über dem Scheitel, vor den eigenen Knien. So stehen die Fühler links und rechts im Bild.
			// Etwas hinter und über dem Kopf, damit beide Fühler ganz im Bild sind und keiner die Kamera durchstößt (PC-Runde 25). Klettert
			// sie draußen steil, rückt die Kamera weiter ab: So sieht man sie mit den Fühlern vor dem Halm oder Stein statt nur Himmel.
			const float Steep = std::clamp((fwd.y - 0.3f) / 0.5f, 0.f, 1.f) * std::clamp(sky, 0.f, 1.f);
			// Hinter der Königin höher und mit Blick auf ihre Brust: Ihr langer Hinterleib füllte sonst das Bild (PC-Runde 26)
			const float Big = std::clamp((S - 1.25f) / 0.3f, 0.f, 1.f);
			const float3 Eye = head + up * ((0.115f + 0.17f * Steep) * S + (0.45f + 0.40f * Big) * Back) - fwd * ((0.10f - 0.03f * Steep) * S + Back);
			// freier Weg vom Kopf zum Platz der Kamera
			const float3 Way = Eye - Seat;
			const float Len = m::length(Way);
			float Free = 1.f;
			for (float D = 0.02f; D < Len + 0.03f; D += 0.02f)
				if (Solid(Seat + Way * (D / Len))) { Free = std::clamp((D - 0.05f) / Len, 0.f, 1.f); break; }
			reach = Free < reach || Dt <= 0.f ? Free : reach + (Free - reach) * (1.f - std::exp(-Dt / 0.4f));

			Pose P;
			P.pos = Seat + Way * reach;
			// streift der Kopf selbst die Erde (enger Gang), zurück über die Brust, dort ist sicher Platz
			if (Solid(P.pos))
				for (const float3& Q : { head, m::lerp(head, B.thorax, 0.5f), m::lerp(head, B.thorax, 0.5f) + up * (0.03f * S), B.thorax + up * (0.03f * S), B.thorax })
					if (!Solid(Q)) { P.pos = Q; break; }
			seat = bNew ? P.pos - head : seat + (P.pos - head - seat) * (1.f - std::exp(-Dt / 0.05f));
			if (Solid(head + seat)) seat = P.pos - head;
			P.pos = eye = head + seat;
			const float Behind = std::clamp(Back / 0.4f, 0.f, 1.f);
			// Aus ihrer Sicht etwas nach unten: dorthin tasten die Fühler. Klettert sie steil oder steht dicht vor ihr Erde, zeigte
			// das nur Himmel oder Erde: dann hebt sich der Blick zur freien Seite. Im senkrechten Gang ist das weiter der Gang.
			float Best = -1e9f, Want = 0.f;
			for (int k = 0; k <= 4; k++)
			{
				const float A = 0.28f * k;
				const float3 Look = Turn(fwd, m::cross(up, fwd), Down - A);
				float Sight = 0.f;
				while (Sight < 1.2f && !Solid(P.pos + Look * (Sight + 0.06f))) Sight += 0.06f;
				const float Score = Sight - 1.4f * std::max(0.f, std::fabs(Look.y) - 0.55f) - 0.3f * A - (std::fabs(A - lean) < 0.2f ? 0.f : 0.08f);
				if (Score > Best) { Best = Score; Want = A; }
			}
			lean = lean < 0.f || Dt <= 0.f ? Want : lean + (Want - lean) * (1.f - std::exp(-Dt / 0.6f));
			const float3 Ego = Turn(fwd, m::cross(up, fwd), Down - lean);
			const float3 D = m::normalizesafe(m::lerp(Ego, m::normalizesafe(m::lerp(head + fwd * 0.12f, B.thorax, 0.7f * Big) - P.pos, Ego), Behind), Ego);
			float3 Dy = Turn(D, up, Yaw * 0.0174533f);
			// Unter freiem Himmel klettert sie auch senkrecht an Halmen und Steinen: ihr Blick zeigte dann nur Himmel, und das Bild
			// lag auf der Seite (PC-Runde 23). Dort bleibt der Blick nah am Waagrechten und das Bild fast aufrecht.
			float Roof = 0.f;
			while (Roof < 3.f && !Solid(P.pos + float3(0, Roof + 0.06f, 0))) Roof += 0.06f;
			const float WantSky = Roof >= 3.f ? 1.f : 0.f;
			sky = sky < 0.f || Dt <= 0.f ? WantSky : sky + (WantSky - sky) * (1.f - std::exp(-Dt / 0.5f));
			constexpr float Highest = 0.1f; // Sinus des steilsten Blicks nach oben
			if (Dy.y > Highest)
			{
				const float3 Flat = m::normalizesafe(m::normalizesafe(float3(Dy.x, 0, Dy.z), float3(0, 0, 0)) + float3(up.x, 0, up.z) * 0.5f, float3(0, 0, 1));
				const float Y = Dy.y + (Highest - Dy.y) * sky;
				Dy = Flat * std::sqrt(std::max(0.f, 1.f - Y * Y)) + float3(0, Y, 0);
			}
			// Die Fühler bleiben im Bild: Kopf und Fühler dürfen nur so weit neben der Bildmitte liegen (in PC-Runde 25 zeigten zwei von
			// acht Bildern gar kein Tier). Wer sich mit der Maus umsieht, darf weiter weg schauen.
			if (Behind < 1.f)
			{
				const float3 Aim = m::normalizesafe(head + m::lerp(fwd, F, 0.6f) * (0.14f * S) - P.pos, Dy);
				const float Most = 0.20f - 0.10f * Steep + (std::fabs(Yaw) + std::fabs(Pitch)) * 0.0174533f;
				const float Off = std::acos(std::clamp(m::dot(Aim, Dy), -1.f, 1.f));
				if (Off > Most)
				{
					const float3 Axis = m::normalizesafe(m::cross(Dy, Aim), up);
					const float Near = std::clamp((m::length(P.pos - head) - 0.06f * S) / (0.06f * S), 0.f, 1.f); // vor dem Gesicht sitzend nicht
					Dy = m::normalizesafe(Turn(Dy, Axis, std::min(Off - Most, 0.8f) * Near), Dy);
				}
			}
			const float3 Level = m::normalizesafe(float3(0, 1, 0) - Dy * Dy.y, up);
			const float3 Own = m::normalizesafe(up - Dy * m::dot(up, Dy), Level);
			const float3 Mix = Own + (Level - Own) * (0.8f * sky);
			const float3 Up = m::length(Mix) > 0.1f ? m::normalizesafe(Mix, Level) : Level;
			P.fwd = m::normalizesafe(Turn(Dy, m::normalizesafe(m::cross(Up, Dy), float3(1, 0, 0)), -Pitch * 0.0174533f), D);
			P.up = Up;
			return P;
		}
	};

	/// Zuschauen: steht still in der Kammer und schaut auf einen Punkt (Königin, Bruthaufen). Sucht sich selbst einen freien Platz.
	struct WatchCam
	{
		static constexpr float MinDist = 0.35f, MaxDist = 1.5f; // cm
		bool bHas = false;
		float3 at, eye, seat;  // Blickpunkt, Kamera, gewählter Platz gegen den Blickpunkt
		float wait = 0.f;      // bis zum nächsten Umsehen nach einem besseren Platz (s)
		float open = 0.f;      // so weit ist der gewählte Platz weg (cm)

		void Reset() { bHas = false; }

		/// Freie Strecke vom Blickpunkt aus, höchstens Want. Die Kamera hält dabei Abstand zur Erde.
		template <class TSolid>
		static float Clear(const float3& From, const float3& Dir, float Want, TSolid&& Solid)
		{
			float D = 0.f;
			while (D < Want + 0.1f && !Solid(From + Dir * (D + 0.04f))) D += 0.04f;
			return std::min(Want, D - 0.1f);
		}

		/// Wie viel von einem Tier ist zu sehen (0 bis 1)? Zählt, was andere Leiber und liegende Brut (Balls: Mitte und Halbmesser,
		/// AntMotion::BroodShape) verdecken; dicht vor der Kamera zählt mehr.
		template <class TBodies>
		static float Seen(const float3& Eye, const TBodies& Bodies, int Count, int Self, const std::vector<AntSim::float4>* Balls = nullptr)
		{
			const auto& B = Bodies[Self];
			float Sum = 0.f;
			for (int p = 0; p < 6; p++)
			{
				const float3 To = p < 1 ? B.head : p < 3 ? m::lerp(B.head, B.thorax, 0.5f * p) : m::lerp(B.thorax, B.gaster, (p - 2) / 2.5f);
				const float3 W = To - Eye;
				const float L = std::max(m::length(W), 1e-4f);
				bool bFree = true;
				for (int i = 0; i < Count && bFree; i++)
				{
					if (i == Self || !Bodies[i].init) continue;
					const float K = Bodies[i].scale > 0.f ? Bodies[i].scale : 1.f;
					if (m::length(Bodies[i].thorax - Eye) > L + 0.5f) continue;
					const float3 Part[3] = { Bodies[i].head, Bodies[i].thorax, Bodies[i].gaster };
					const float Wide[3] = { 0.06f, 0.05f, 0.09f };
					for (int k = 0; k < 3 && bFree; k++)
					{
						const float3 Q = Part[k] - Eye;
						const float S = std::clamp(m::dot(Q, W) / L, 0.f, L - 0.05f);
						bFree = m::length(Q - W * (S / L)) > Wide[k] * K + 0.02f;
					}
				}
				if (Balls)
					for (size_t i = 0; i < Balls->size() && bFree; i++)
					{
						const AntSim::float4& Q4 = (*Balls)[i];
						if (Q4.w <= 0.f) continue;
						const float3 Q = float3(Q4.x, Q4.y, Q4.z) - Eye;
						const float S = std::clamp(m::dot(Q, W) / L, 0.f, L);
						bFree = m::length(Q - W * (S / L)) > Q4.w + 0.01f;
					}
				Sum += bFree ? 1.f : 0.f;
			}
			return Sum / 6.f;
		}

		/// Ein Bild weiter. Target = worauf sie schaut, Dist = gewünschter Abstand (cm).
		/// Bodies/Count: wer im Weg steht, zählt gegen einen Platz. Self = die Beobachtete (-1 = keine).
		template <class TBodies, class TSolid>
		Pose Step(const float3& Target, float Dist, float Dt, const TBodies& Bodies, int Count, int Self, TSolid&& Solid, const std::vector<AntSim::float4>* Balls = nullptr)
		{
			Dist = std::clamp(Dist, MinDist, MaxDist);
			const bool bNew = !bHas || m::length(Target - at) > 1.f;
			at = bNew ? Target : at + (Target - at) * (1.f - std::exp(-Dt / 0.5f));
			wait -= Dt;
			// Der Blick beginnt knapp über dem Ziel, damit der Boden darunter nicht als Hindernis zählt
			float3 From = at;
			for (int k = 0; k < 6 && Solid(From); k++) From = From + float3(0, 0.05f, 0);
			const auto Free = [&](const float3& S) { const float L = m::length(S); return L > 0.05f && Clear(From, S * (1.f / L), L, Solid) >= 0.95f * L; };
			if (bNew || wait <= 0.f || !Free(seat))
			{
				float Best = -1e9f; float3 Pick = seat;
				for (int e = 0; e < (Self < 0 ? 4 : 5); e++)
					for (int a = 0; a < 24; a++)
					{
						const float El = 0.3f + 0.3f * e, Az = 0.2617994f * a;
						const float3 D(std::cos(El) * std::cos(Az), std::sin(El), std::cos(El) * std::sin(Az));
						const float L = Clear(From, D, Dist, Solid);
						if (L < 0.12f) continue;
						float Score = 3.f * L / Dist - 0.4f * std::fabs(El - 0.6f);
						for (int i = 0; i < Count; i++)
						{
							if (Self >= 0 || !Bodies[i].init) continue;
							const float3 Q = Bodies[i].thorax - From;
							const float S = m::dot(Q, D);
							if (S > 0.25f && S < L + 0.2f && m::length(Q - D * S) < 0.12f) Score -= S > L - 0.15f ? 0.8f : 0.3f; // dicht vor der Kamera stört am meisten
						}
						{
							// Aus einem Gang heraus sähe man die Kammer nur durch ein Loch: auch schräg zur Seite muss es frei sein
							const float3 Side = m::normalizesafe(m::cross(float3(0, 1, 0), D), float3(1, 0, 0)), Over = m::cross(D, Side);
							for (const float3& O : { Side, Side * -1.f, Over, Over * -1.f })
								Score += 0.5f * std::max(Clear(From + D * L, m::normalizesafe(O * 0.45f - D, D * -1.f), 0.6f * L, Solid), 0.f) / (0.6f * L);
						}
						if (Self >= 0) Score += 4.f * Seen(From + D * L, Bodies, Count, Self, Balls) - 1.f * std::fabs(L / Dist - 1.f);
						if (!bNew && m::dot(D, m::normalizesafe(seat, D)) > 0.95f) Score += 0.8f; // lieber stehen bleiben
						if (Score > Best) { Best = Score; Pick = D * L; }
					}
				if (Best > -1e8f) seat = Pick;
				else if (bNew) seat = float3(0, 0.12f, 0); // ganz eng: von dicht darüber
				open = m::length(seat); wait = 3.f;
			}
			const float3 Goal = From + seat;
			const float3 Next = bNew ? Goal : eye + (Goal - eye) * (1.f - std::exp(-Dt / 0.7f));
			// auf dem Weg zum neuen Platz nie durch Erde und nie ohne Sicht: dann gleich dorthin
			eye = Solid(Next) || !Free(Next - From) ? Goal : Next;
			bHas = true;
			Pose P;
			P.pos = eye;
			P.fwd = m::normalizesafe(From - eye, float3(0, -1, 0));
			const float3 Up = std::fabs(P.fwd.y) > 0.98f ? float3(0, 0, 1) : float3(0, 1, 0);
			P.up = m::normalizesafe(Up - P.fwd * m::dot(Up, P.fwd), Up);
			return P;
		}
	};

	/// Eine andere Arbeiterin, möglichst eine, die gerade läuft. Rnd() = Zufall 0..1. Ergebnis -1 = keine da.
	template <class TBodies, class TOk, class TRnd>
	int PickRider(const TBodies& Bodies, int Count, int Current, TOk&& Ok, TRnd&& Rnd)
	{
		int Best = -1;
		float BestSpeed = -1.f;
		for (int K = 0; K < 200 && Count > 0; K++)
		{
			const int I = std::min((int)(Rnd() * Count), Count - 1);
			if (I == Current || !Bodies[I].init || !Ok(I) || Bodies[I].speed <= BestSpeed) continue;
			Best = I; BestSpeed = Bodies[I].speed;
			if (BestSpeed > 0.4f) return Best;
		}
		for (int I = 0; I < Count && Best < 0; I++) if (I != Current && Bodies[I].init && Ok(I)) Best = I; // sehr kleine Kolonie
		return Best;
	}

	/// Was auf dem Foto sein soll (Konsole ant.foto): Art 0 Ameise, 1 Füße auf dem Boden, 2 ganze Königin, 3 ihr Hals
	struct Motif { float3 at; float dist, side, low, high, clear; }; // clear = freier Kreis um at (cm)
	template <class TBody>
	Motif PhotoOf(const TBody& B, int Kind)
	{
		const float S = B.scale > 0.f ? B.scale : 1.f;
		if (Kind == 3) return { m::lerp(B.head, B.thorax, -0.35f) - B.up * (0.06f * S), 0.6f, 80.f, 5.f, 35.f, 0.22f * S }; // nah und flach von der Seite: aus 0,8 cm gewann in der Kammer der Blick von oben, ohne Hals (PC-Lauf 2); die große Brust der Königin schiebt den Kopf weiter vor
		if (Kind == 2) return { m::lerp(B.thorax, B.gaster, 0.3f), 1.4f, 80.f, 5.f, 50.f, 0.34f * S };
		if (Kind == 1) return { B.thorax - B.up * (0.05f * S), 1.0f, 90.f, 5.f, 17.f, 0.25f * S };
		return { B.thorax, 1.5f, 75.f, 12.f, 40.f, 0.3f * S };
	}

	constexpr float PhotoFov = 40.f; // waagrecht, wie die normale Kamera
	/// Foto-Kamera: freier Platz um einen Punkt am Tier. at = worauf sie schaut, reach = wie weit sie wegkam (cm),
	/// fov = Bildwinkel: in enger Kammer weiter, damit das Tier trotzdem ins Bild passt.
	struct Shot { float3 eye, at; float reach = 0.f, score = -1e9f, fov = PhotoFov; };

	/// Sucht rund um das Motiv den besten Platz: freie Sicht auf Kopf, Brust und Hinterleib, nicht in Erde oder Stein, am liebsten
	/// aus dem gewünschten Winkel. Liegt der Zielpunkt für sich hinter einer Wand, rückt er zur Brust hin. Solid(Punkt) = dort ist
	/// Erde, Cover(Kamera, Ziel) = Abzug für alles, was sonst davor steht (0 = frei).
	template <class TBody, class TSolid, class TCover>
	Shot FindShot(const TBody& B, const Motif& M, TSolid&& Solid, TCover&& Cover)
	{
		constexpr float Rad = 0.0174533f, Step = 0.03f, Room = 0.08f, Thick = 0.05f; // Thick = so dick muss der freie Strahl sein
		const float Dist = M.dist;
		const float3 Up = B.up, Heading = B.head - B.thorax;
		const float3 F = m::normalizesafe(Heading - Up * m::dot(Heading, Up), float3(0, 0, 1)), R = m::cross(Up, F);
		float Way = 0.f;
		while (Way < 1.f && !Solid(m::lerp(B.thorax, M.at, Way + 0.1f))) Way += 0.1f;
		const float3 At = m::lerp(B.thorax, M.at, Way);
		Shot Best;
		for (int A = 0; A < 36; A++)
			for (int H = 0; H < 5; H++)
			{
				const float Turned = (float)A * 10.f - 180.f, Lift = M.low + (M.high - M.low) * (float)H * 0.25f;
				const float3 Flat = F * std::cos(Turned * Rad) + R * std::sin(Turned * Rad);
				const float3 D = Flat * std::cos(Lift * Rad) + Up * std::sin(Lift * Rad);
				const float3 Across = m::cross(Up, Flat), Over = m::cross(D, Across);
				auto Hit = [&](float T) { // am Tier selbst dünn: Es steht ja auf der Erde
					const float3 P = At + D * T, X = Across * std::min(Thick, T * 0.1f), Y = Over * std::min(Thick, T * 0.1f);
					return Solid(P) || Solid(P + X) || Solid(P - X) || Solid(P + Y) || Solid(P - Y);
				};
				float Free = 0.f;
				while (Free < Dist && !Hit(Free + Step)) Free += Step;
				const bool bWall = Free < Dist;
				Shot S;
				S.score = 0.f;
				S.at = At;
				S.reach = bWall ? std::max(Free - Room, 0.f) : Dist;
				S.eye = At + D * S.reach;
				for (const float3& N : { float3(Room, 0, 0), float3(-Room, 0, 0), float3(0, Room, 0), float3(0, -Room, 0), float3(0, 0, Room), float3(0, 0, -Room) })
					if (Solid(S.eye + N)) S.score -= 0.1f;
				S.score += 2.f * S.reach / Dist - std::fabs(std::fabs(Turned) - M.side) / 90.f * 0.6f - 0.1f * (float)H;
				if (S.score <= Best.score) continue;
				for (const float3& Part : { B.head, B.thorax, B.gaster })
					for (float T = 0.08f; T < 0.9f; T += 0.05f)
						if (Solid(m::lerp(S.eye, Part, T))) { S.score -= 0.4f; break; }
				S.score -= Cover(S.eye, At);
				if (S.score > Best.score) Best = S;
			}
		if (Best.reach > 0.f) Best.fov = std::clamp(2.f / Rad * std::atan(std::tan(PhotoFov * 0.5f * Rad) * Dist / Best.reach), PhotoFov, 90.f);
		return Best;
	}

	/// Die beste Ameise für ein Foto: Sie steht, aufrecht und für sich. Ok(i) = kommt infrage, Cost(i) = Abzug (Pflanzen).
	template <class TBodies, class TOk, class TCost>
	int PickModel(const TBodies& Bodies, int Count, TOk&& Ok, TCost&& Cost)
	{
		int Best = -1;
		float Top = -1e9f;
		for (int I = 0; I < Count; I++)
		{
			const auto& B = Bodies[I];
			if (!B.init || !Ok(I)) continue;
			float Near = 1.f;
			for (int K = 0; K < Count; K++) if (K != I && Bodies[K].init) Near = std::min(Near, m::distance(Bodies[K].thorax, B.thorax));
			const float Score = B.up.y - 2.f * std::min(B.speed, 1.f) + Near - Cost(I);
			if (Score > Top) { Top = Score; Best = I; }
		}
		return Best;
	}

	/// Freier Flug: Schritt Move ab From, an der Erde entlang. Wer schon in der Erde steckt, kommt immer heraus.
	template <class TSolid>
	float3 Fly(const float3& From, const float3& Move, TSolid&& Solid)
	{
		auto Blocked = [&](const float3& P) {
			const float R = BodyRadius;
			for (const float3& D : { float3(0, 0, 0), float3(R, 0, 0), float3(-R, 0, 0), float3(0, R, 0), float3(0, -R, 0), float3(0, 0, R), float3(0, 0, -R) })
				if (Solid(P + D)) return true;
			return false;
		};
		if (Blocked(From)) return From + Move;
		const float Len = m::length(Move);
		const int Steps = std::clamp((int)std::ceil(Len / 0.04f), 1, 400);
		const float3 D = Move * (1.f / (float)Steps);
		float3 P = From;
		for (int K = 0; K < Steps; K++)
		{
			const float3 Old = P;
			if (!Blocked(P + D)) { P = P + D; continue; }
			for (const float3& A : { float3(D.x, 0, 0), float3(0, D.y, 0), float3(0, 0, D.z) })
				if (!Blocked(P + A)) P = P + A;
			if (m::length(P - Old) < 1e-6f) break;
		}
		return P;
	}
}
