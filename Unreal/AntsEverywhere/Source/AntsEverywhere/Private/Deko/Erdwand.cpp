#include "Erdwand.h"
#include "UmlandForm.h"

#include <algorithm>

namespace Deko
{
	using AntSim::float2;
	using AntSim::float3;
	using AntSim::int3;
	namespace m = AntSim::math;
	using namespace Land;

	namespace
	{
		constexpr int Breite = 640, Tiefe = 480;         // Werte der Höhenkarte, je 1 mm
		constexpr float Hub = 1.6f;                      // cm bei 255
		constexpr float KarteB = 64.0f, KarteT = 48.0f;  // cm
		constexpr float Flach = 0.05f;                   // so weit steht die Wand mindestens vor der Scheibe
		const unsigned char Karte[Tiefe * Breite] = {
#include "ErdwandHoehe.inc"
		};

		constexpr int TonB = 128, TonT = 96;             // Farbe des Fotos, je 5 mm ein Wert: je Kanal 7 Bit, Wurzel der Helligkeit
		const unsigned char TonKarte[TonT * TonB * 3] = {
#include "ErdwandTon.inc"
		};

		/// Farbe des Fotos an dieser Stelle als eine Zahl für die Krümel, die darauf liegen (M_Deko_krume packt sie aus: ab 4)
		float Ton(float x, float t, float hell)
		{
			const int i = (((int)std::floor(x * 2.0f) % TonB) + TonB) % TonB, j = m::clamp((int)(t * 2.0f), 0, TonT - 1);
			// Helle Halme und Steinchen im Foto geben keine weißen Häufchen
			const unsigned char* q = TonKarte + 3 * (j * TonB + i);
			const float l = (0.30f * (float)q[0] + 0.59f * (float)q[1] + 0.11f * (float)q[2]) * hell;
			if (l > 48.0f) hell *= (48.0f + 0.35f * (l - 48.0f)) / l;
			int s = 4;
			for (int k = 0; k < 3; k++) s += m::clamp((int)((float)q[k] * hell + 0.5f), 0, 127) << (7 * k);
			return (float)s;
		}

		/// Dunkler Humus als feste Farbe: Die gemischten Töne der Krümel leuchteten an der Kante in der Sonne hellbraun (PC-Lauf 5)
		float Humus(float hell)
		{
			const float q[3] = { 23.5f, 20.5f, 16.0f };
			int s = 4;
			for (int k = 0; k < 3; k++) s += m::clamp((int)(q[k] * hell + 0.5f), 0, 127) << (7 * k);
			return (float)s;
		}

		/// Höhe des Scans (cm über der tiefsten Stelle); x läuft um, t = Tiefe unter der Oberfläche
		float ScanHoehe(float x, float t)
		{
			x = x * 10.0f - 0.5f; t = m::clamp(t * 10.0f - 0.5f, 0.0f, (float)(Tiefe - 1) - 0.01f);
			const float fx = std::floor(x), fy = std::floor(t), a = x - fx, b = t - fy;
			const int i = (((int)fx % Breite) + Breite) % Breite, i1 = (i + 1) % Breite, j = (int)fy * Breite, j1 = m::min((int)fy + 1, Tiefe - 1) * Breite;
			const float v = m::lerp(m::lerp((float)Karte[j + i], (float)Karte[j + i1], a), m::lerp((float)Karte[j1 + i], (float)Karte[j1 + i1], a), b);
			return v * (Hub / 255.0f);
		}

		/// Überstand der Grasnarbe (cm), von 0,05 bis 0,7, in Buchten
		float Ueberhang(float x)
		{
			return 0.05f + 0.65f * Weich(-0.55f, 0.75f, AntSim::noise::cnoise(float2(x * 0.32f, 71.0f)) + 0.45f * AntSim::noise::cnoise(float2(x * 1.1f, 23.0f)));
		}

		/// Wie weit die Wand vorsteht (cm). Oben rundet sie sich zur Fläche hin ab, unten rutscht sie etwas vor
		float Vor(float x, float t)
		{
			const float unten = Weich(26.0f, 46.0f, t);
			// Die durchwurzelte Narbe hält zusammen und steht über, gleich darunter ist die Erde ausgebrochen
			const float narbe = Ueberhang(x) * (1.0f - Weich(0.25f, 1.1f, t)) * Weich(-0.15f, 0.15f, t);
			// Klumpen von 2 bis 8 mm im Wurzelfilz: Hier oben zeigt der Scan nur Laub, ganz nah wäre die Narbe ein glatter Wulst
			const float band = Weich(0.05f, 0.45f, t) * (1.0f - Weich(2.0f, 4.5f, t));
			float klumpen = 0.0f;
			if (band > 0.0f) klumpen = 0.34f * std::sqrt(m::max(0.0f, AntSim::noise::cnoise(float2(x * 1.7f, t * 2.1f + 5.0f)))) + 0.22f * std::sqrt(m::max(0.0f, AntSim::noise::cnoise(float2(x * 4.1f + 9.0f, t * 4.4f))));
			return Flach + band * klumpen + m::max(0.0f, ScanHoehe(x, t) - 0.30f) * Weich(-0.12f, 0.45f, t) + narbe + 2.2f * unten * unten;
		}

		/// Zeilen der Wand, Tiefe unter der Oberfläche als Anteil: oben alle 1,5 mm, unter dem Becken gröber
		std::vector<float> Zeilen(float gesamt)
		{
			std::vector<float> r;
			for (float t = 0.0f; t < gesamt; t += t < 0.6f ? 0.1f : t < 23.0f ? 0.15f : 0.32f) r.push_back(t);
			r.push_back(gesamt);
			return r;
		}

		/// Links und hinten läuft das Bild andersherum: Sonst steht derselbe auffällige Stein in drei Ansichten
		bool Spiegel(int seite) { return seite == UmlandLinks || seite == UmlandHinten; }
		/// Ort im Bild (cm) zum Ort x entlang der Wand; M_Sand (Nestöffnung) rechnet genauso
		/// Jede Seite zeigt ein eigenes Stück der 64 cm (vorn 51 bis 7, rechts 7 bis 19, hinten 19 bis 39, links 39 bis 51): Mit gleichen
		/// Abständen lag dieselbe Mulde hinten und rechts (PC-Runde 27)
		float BildOrt(int seite, float x)
		{
			constexpr float Ab[4] = { 51.0f, 7.0f, 39.0f, 51.0f }; // links, rechts, hinten, vorn
			return (Spiegel(seite) ? -x : x) + Ab[m::clamp(seite, 0, 3)];
		}

		struct Spalte
		{
			float2 p, aus;       // Fußpunkt auf der Scheibe und Richtung nach außen
			float x, oben;       // Ort entlang der Wand (cm) und Oberkante
		};

		/// Netz aus Spalten von links nach rechts (von außen gesehen). offen(i, y, nah): nah = 0 im Loch, 1 weit weg davon
		template <class F>
		void Netz(const std::vector<Spalte>& sp, float boden, int seite, WandNetz& out, F offen)
		{
			float hoch = 0.0f;
			for (const Spalte& q : sp) hoch = m::max(hoch, q.oben - boden);
			const std::vector<float> zeile = Zeilen(hoch);
			const int nz = (int)zeile.size() + 1, erste = (int)out.pos.size();
			const float dreh = Spiegel(seite) ? -1.0f : 1.0f;
			out.gespiegelt = Spiegel(seite);
			std::vector<float> stand;            // Überstand je Punkt
			std::vector<unsigned char> da(sp.size() * (size_t)nz, 1);
			for (size_t i = 0; i < sp.size(); i++)
			{
				const Spalte& q = sp[i];
				const float x = BildOrt(seite, q.x);
				// Oberkante bröckelt unregelmäßig ab
				const float brocken = 0.10f + 0.10f * AntSim::noise::cnoise(float2(x * 0.7f, 3.0f)) + 0.08f * AntSim::noise::cnoise(float2(x * 2.6f, 9.0f));
				for (int j = 0; j < nz; j++)
				{
					// Zeile 0 = Anschluss an der Scheibe, damit oben kein Spalt klafft
					const float t = j == 0 ? 0.0f : zeile[(size_t)(j - 1)], y = m::max(q.oben - t, boden);
					float nah = 1.0f;
					if (!offen(i, y, nah)) da[i * (size_t)nz + (size_t)j] = 0;
					const float vor = j == 0 ? -0.02f : m::lerp(Flach, Vor(x, t), nah);
					const float ab = j == 0 ? 0.0f : m::max(0.0f, brocken) * (1.0f - Weich(0.0f, 0.5f, t)) * nah;
					out.pos.push_back(float3(q.p.x + q.aus.x * vor, y - ab, q.p.y + q.aus.y * vor));
					out.normal.push_back(j <= 1 ? m::normalize(float3(q.aus.x * 0.35f, 1.0f, q.aus.y * 0.35f)) : float3(q.aus.x, 0.0f, q.aus.y));
					out.uv.push_back(float2(x / KarteB, m::min(t, KarteT - 0.1f) / KarteT));
					stand.push_back(j == 0 ? 0.0f : vor);
				}
			}
			// Steigung in Bildrichtung: Damit legt M_Erdwand das Foto auch um Kanten und in Löcher, ohne es zu verziehen. Waagrecht über
			// rund 1 cm gemittelt: Kippte sie von einer Spalte zur nächsten, sprang das Bild am Grund einer Mulde zu einer geraden Naht
			for (int i = 0; i < (int)sp.size(); i++)
				for (int j = 0; j < nz; j++)
				{
					const int letzte = (int)sp.size() - 1, jj = m::max(j, 1), c = m::max(jj - 2, 1), d = m::min(jj + 2, nz - 1);
					auto V = [&](int k, int l) { return stand[(size_t)(k * nz + l)]; };
					float quer;
					if (i < 3 || i > letzte - 3) // über das Ende hinaus weitergerechnet: Dort schließt das nächste Wandstück an, sonst bliebe ein Strich
					{
						const float x = sp[(size_t)i].x, t = zeile[(size_t)(jj - 1)];
						quer = (Vor(BildOrt(seite, x + 0.45f), t) - Vor(BildOrt(seite, x - 0.45f), t)) / 0.9f;
					}
					else quer = (V(i + 3, jj) - V(i - 3, jj)) / m::max(sp[(size_t)(i + 3)].x - sp[(size_t)(i - 3)].x, 0.01f);
					const float wt = m::max(zeile[(size_t)(d - 1)] - zeile[(size_t)(c - 1)], 0.01f);
					out.hang.push_back(float3(dreh * quer, (V(i, d) - V(i, c)) / wt, V(i, jj)));
				}
			// Schmale steile Stellen fallen in dem Mittel weg, dort zöge sich das Foto zu Schlieren (Ecken in PC-Runde 27). M_Erdwand zeigt sie
			// als Krümel in der Farbe der Umgebung; der Wert reicht einen Punkt über die Stelle hinaus und läuft dann weich aus
			std::vector<float> zug(stand.size()), weit(stand.size());
			const size_t vorher = out.hang.size() - stand.size();
			const int letzte = (int)sp.size() - 1;
			for (int i = 0; i <= letzte; i++)
				for (int j = 0; j < nz; j++)
				{
					const int jj = m::max(j, 1), a = m::max(i - 1, 0), b = m::min(i + 1, letzte), c = m::max(jj - 1, 1), d = m::min(jj + 1, nz - 1), k = i * nz + j;
					auto V = [&](int p, int l) { return stand[(size_t)(p * nz + l)]; };
					const float gx = dreh * (V(b, jj) - V(a, jj)) / m::max(sp[(size_t)b].x - sp[(size_t)a].x, 0.01f);
					const float gt = (V(i, d) - V(i, c)) / m::max(zeile[(size_t)(d - 1)] - zeile[(size_t)(c - 1)], 0.01f);
					const float3& h = out.hang[vorher + (size_t)k];
					zug[(size_t)k] = Weich(0.42f, 1.00f, m::max(m::length(float2(gx - h.x, gt - h.y)), 0.62f * m::length(float2(gx, gt))));
					out.fein.push_back(float3(gx, gt, 0.0f));
				}
			for (int lauf = 0; lauf < 3; lauf++, zug.swap(weit))
				for (int i = 0; i <= letzte; i++)
					for (int j = 0; j < nz; j++)
					{
						float groesster = 0.0f, summe = 0.0f, zahl = 0.0f;
						for (int u = m::max(i - 1, 0); u <= m::min(i + 1, letzte); u++)
							for (int v = m::max(j - 1, 0); v <= m::min(j + 1, nz - 1); v++)
							{
								const float z = zug[(size_t)(u * nz + v)];
								groesster = m::max(groesster, z); summe += z; zahl += 1.0f;
							}
						weit[(size_t)(i * nz + j)] = lauf == 0 ? groesster : summe / zahl;
					}
			for (size_t k = 0; k < zug.size(); k++) out.fein[vorher + k].z = zug[k];
			for (int i = 0; i + 1 < (int)sp.size(); i++)
				for (int j = 0; j + 1 < nz; j++)
				{
					const int a = i * nz + j, b = a + nz, c = a + 1, d = b + 1;
					if (!da[(size_t)a] || !da[(size_t)b] || !da[(size_t)c] || !da[(size_t)d]) continue;
					if (out.pos[(size_t)(erste + a)].y - out.pos[(size_t)(erste + c)].y + out.pos[(size_t)(erste + b)].y - out.pos[(size_t)(erste + d)].y < 1e-4f && j > 0) continue;
					const int q[6] = { a, d, c, a, b, d };
					for (int k : q) out.tri.push_back(erste + k);
				}
		}

		/// Grasnarbe, Wurzeln und Steine der Wand. Jeder Platz hat seine eigene Zufallszahl: Gräbt eine Ameise ein Loch, fehlt nur, was
		/// dort hing, der Rest bleibt stehen. offen wie bei Netz.
		template <class F>
		void Narbe(const std::vector<Spalte>& sp, float boden, int seite, WandNetz& out, F offen)
		{
			if (sp.size() < 2) return;
			const float dreh0 = Spiegel(seite) ? -1.0f : 1.0f, x0 = sp.front().x, x1 = sp.back().x;
			size_t wo = 0;
			auto Los = [](int k, int art) { uint32_t h = (uint32_t)k * 2654435761u ^ (uint32_t)(art + 1) * 40503u * 65537u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return Zufall{ h | 1u }; };
			auto Suche = [&](float x) { while (wo > 0 && sp[wo].x > x) wo--; while (wo + 2 < sp.size() && sp[wo + 1].x < x) wo++; return wo; };
			auto Fest = [&](size_t i, float t) { float nah = 1.0f; return offen(i, sp[i].oben - t, nah) && nah > 0.8f; };
			/// t = Tiefe unter der Kante, raus = über die Wandfläche hinaus; kipp neigt die Hochachse nach außen, dreh = nach außen zeigende Seite
			auto Setzen = [&](int mesh, float x, float t, float raus, float gross, float kipp, float schraeg, float yaw, float ton)
			{
				const size_t i = Suche(x);
				const Spalte& a = sp[i]; const Spalte& b = sp[i + 1];
				const float s = m::saturate((x - a.x) / m::max(b.x - a.x, 1e-4f));
				const float2 p = m::lerp(a.p, b.p, s), aus = m::normalize(m::lerp(a.aus, b.aus, s)), quer(aus.y, -aus.x);
				Inst q;
				q.mesh = mesh;
				q.pos = float3(p.x + aus.x * raus, m::lerp(a.oben, b.oben, s) - t, p.y + aus.y * raus);
				q.up = m::normalize(float3(aus.x * kipp + quer.x * schraeg, 1.0f, aus.y * kipp + quer.y * schraeg));
				q.yaw = yaw; q.scale = gross; q.tint = ton; q.height = 1000.0f; q.column = -1;
				out.inst.push_back(q);
			};
			/// Neigt das zuletzt gesetzte Teil weiter: hoch = Höhe der Hochachse gegen die Strecke nach außen, unter 0 hängt es
			auto Kippen = [&](float hoch) { float3& u = out.inst.back().up; const float l = std::sqrt(u.x * u.x + u.z * u.z); u = m::normalize(float3(u.x, hoch * l, u.z)); };
			/// Flach auf der Wand: Die Hochachse zeigt aus der Fläche heraus, w = Ort mit Versatz
			auto Auflegen = [&](int mesh, float x, float t, float hoch, float gross, float yaw, float ton)
			{
				const float w = BildOrt(seite, x), h = 0.12f;
				const float dx = dreh0 * (Vor(w + h, t) - Vor(w - h, t)) / (2.0f * h), dt = (Vor(w, t + h) - Vor(w, m::max(0.0f, t - h))) / (t > h ? 2.0f * h : t + h);
				Setzen(mesh, x, t, Vor(w, t) + hoch, gross, 0.0f, 0.0f, yaw, ton);
				const size_t i = Suche(x);
				const float2 aus = sp[i].aus, lang = m::normalize(sp[i + 1].p - sp[i].p);
				out.inst.back().up = m::normalize(float3(aus.x - 0.8f * dx * lang.x, m::clamp(0.8f * dt, -1.2f, 1.2f), aus.y - 0.8f * dx * lang.y));
			};
			auto Aussen = [&](float x) { const Spalte& a = sp[Suche(x)]; return std::atan2(-a.aus.x, a.aus.y); };
			const float Schritt = 0.10f;
			for (int k = (int)std::ceil(x0 / Schritt); (float)k * Schritt < x1; k++)
			{
				Zufall z = Los(k, 1 + 8 * seite);
				z.Next();
				const float x = (float)k * Schritt, a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), e = z.Next(), g = z.Next();
				const size_t i = Suche(x);
				const float ab = m::max(0.0f, m::max(-x, x - x1)), w = BildOrt(seite, x), ueber = Ueberhang(w);
				if (!Fest(i, 0.15f)) continue;
				const float2 ort = sp[i].p;
				const float moos = Bestand::Moos(ort), gras = Bestand::Gras(ort), dreh = 2.0f * Pi * e;
				(void)ab;
				// Gras: außen am Rand nickt es über die Kante, dahinter steht es
				if (a < 0.40f + 0.48f * gras) Setzen(b < 0.12f ? HalmA + (int)(d * 2.999f) : GrasA + (int)(d * 7.999f), x, 0.03f, ueber * (0.2f + 0.75f * c1) - 0.05f, (0.7f + 1.1f * g * g) * (0.75f + 0.5f * gras), 0.22f + 1.10f * c1 * std::sqrt(c1), 0.5f * (b - 0.5f), dreh, g);
				// Moos hängt als Polster über die Kante
				if (b < 0.22f + 0.60f * moos) Setzen(MoosA + (int)(g * 3.999f), x, 0.02f + 0.40f * a * a, ueber * (0.55f + 0.4f * d), 0.30f + 0.42f * c1, 0.35f + 1.2f * a, 0.4f * (e - 0.5f), dreh, d);
				if (k % 9 == 0) Setzen(WurzelA + (int)(a * 3.999f), x + 0.4f * (b - 0.5f), 0.16f + 0.25f * c1, 0.06f + 0.75f * ueber, 0.65f + 0.65f * d, 0.0f, 0.3f * (e - 0.5f), Aussen(x) + 0.6f * (g - 0.5f), b);
				// Lose Krümel und Bröckchen auf und unter der Kante
				for (int q = 0; q < 3; q++)
				{
					const float kx = x + Schritt * z.Next(), h1 = z.Next(), kt = 0.05f + 2.6f * h1 * h1, h2 = z.Next(), kg = 0.035f + 0.04f * h1 + 0.22f * h2 * h2 * h2 * h2 * h2 * h2;
					const float kd = 2.0f * Pi * z.Next();
					if (kt < 0.5f || Fest(i, kt + 0.2f)) Setzen(KrumeA + (q & 1), kx, kt, m::max(0.02f, Vor(BildOrt(seite, kx), kt) - 0.12f * kg), kg, 0.7f * (h2 - 0.3f), 0.8f * (h1 - 0.5f), kd, h1);
				}
				// Auf dem Absatz oben liegen Krümel dicht an dicht, sonst schaut dort das Foto als helle glatte Platte heraus
				if (const float hinaus = ueber * (0.1f + 0.95f * std::sqrt(d)); k % 2 == 0 && ueber > 0.10f)
					Setzen(BroeselA + (int)(g * 2.999f), x + 0.15f * (a - 0.5f), 0.04f + 0.16f * d * d, hinaus, 0.50f + 0.35f * c1, 0.35f * d, 0.3f * (b - 0.5f), dreh, 0.35f * c1);
				if (c1 < 0.055f) Setzen(FalllaubA + (int)(a / 1.0001f * 15.999f), x, -0.10f, ueber * 0.8f, 0.55f + 0.5f * d, 0.3f + 0.8f * b, 0.6f * (e - 0.5f), dreh, g);
				if (d < 0.030f && Fest(i, 1.0f)) Setzen(ZweigA + (int)(a * 4.999f), x, 0.05f + 0.5f * b, ueber * 0.8f, 0.8f + 0.9f * g, 0.9f + 0.7f * b, 0.6f * (e - 0.5f), dreh, g);
			}
			// Überhängende Soden: Alle paar Zentimeter ist die Erde unter der Grasnarbe weggebrochen. Dort hängen Horste, Moos und ein Wurzelbart
			// über die Kante herunter, dazwischen bleibt sie kurz. Höchstens rund 3 cm tief, der Bau darunter bleibt frei
			for (int k = (int)std::ceil(x0 / 3.1f); (float)k * 3.1f < x1; k++)
			{
				Zufall z = Los(k, 40 + seite);
				z.Next();
				const float mitte = (float)k * 3.1f + 2.4f * (z.Next() - 0.5f), breit = 0.45f + 1.25f * z.Next(), wucht = z.Next();
				if (wucht < 0.30f) continue;
				const int n = (int)(breit * (24.0f + 22.0f * wucht));
				for (int q = 0; q < n; q++)
				{
					const float r = 2.0f * z.Next() - 1.0f, a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), e = z.Next(), x = mitte + breit * r * std::fabs(r) * 0.5f + 0.5f * breit * r;
					const float voll = 1.0f - 0.6f * std::fabs(r);          // in der Mitte am längsten
					if (x < x0 + 0.1f || x > x1 - 0.1f) continue;
					const size_t i = Suche(x);
					if (!Fest(i, 0.15f)) continue;
					const float t = 0.70f * b * b * (0.4f + 0.6f * voll), vor = Vor(BildOrt(seite, x), t), ueber = Ueberhang(BildOrt(seite, x)), dreh = 2.0f * Pi * d;
					Setzen(a < 0.16f ? HalmA + (int)(e * 4.999f) : GrasA + (int)(e * 7.999f), x, t, vor + 0.10f * c1, (0.70f + 0.60f * wucht) * (0.55f + 0.65f * c1) * voll, 1.0f, 0.7f * (e - 0.5f), dreh, 0.15f + 0.8f * c1);
					// Schweres Gras fällt über die Kante. Nie genau waagerecht, von vorn sähe der Horst sonst aus wie ein Stern
					Kippen(b < 0.45f ? 1.3f - 1.6f * b : -0.6f - 2.6f * b);
					if (q % 3 == 0) Setzen(MoosA + (int)(c1 * 3.999f), x, t, vor + 0.02f, (0.34f + 0.42f * a) * voll, 0.6f + 2.4f * b, 0.5f * (d - 0.5f), dreh, a);
					if (q % 6 == 1 && Fest(i, 1.2f)) Setzen(WurzelA + (int)(b * 3.999f), x, 0.20f + 0.5f * c1, 0.10f + 0.9f * ueber, (0.9f + 1.0f * wucht) * voll, 0.10f * (a - 0.3f), 0.25f * (d - 0.5f), Aussen(x) + 1.0f * (e - 0.5f), a);
				}
			}
			// Abbruchkante aus Krümeln: Häufchen dicht an dicht im Humus, darunter dünnen sie aus. Weit draußen genügen weniger
			for (int k = (int)std::ceil(x0 / 0.05f); (float)k * 0.05f < x1; k++)
			{
				Zufall z = Los(k, 4 + 8 * seite);
				z.Next();
				const float x = (float)k * 0.05f, a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), e = z.Next();
				if (z.Next() < 0.7f * Weich(4.0f, 20.0f, m::max(-x, x - 20.0f))) continue;
				const float bild = BildOrt(seite, x);
				// Der Humus ist mal zwei Finger dick, mal kaum da, und reicht in alten Wurzelgängen als dunkle Zunge tiefer
				const float zunge = m::saturate(AntSim::noise::cnoise(float2(bild * 0.55f, 91.0f)) * 2.6f - 0.9f);
				const float tief = m::max(1.0f, 2.7f + 2.6f * AntSim::noise::cnoise(float2(bild * 0.17f, 55.0f))) + 3.2f * zunge;
				const float t = e < 0.86f ? 0.04f + tief * std::pow(a, 1.35f) : 3.0f + 14.0f * a * a;
				if (!Fest(Suche(x), m::max(t, 0.15f)) || !Fest(Suche(x), t + 0.35f)) continue;
				Auflegen(BroeselA + (int)(b * 2.999f), x, t, -0.012f, (t > 3.5f ? 0.55f : 0.75f) + 0.6f * c1, 2.0f * Pi * d, t > 0.45f * tief + 1.2f * b ? Ton(BildOrt(seite, x), t, 0.86f + 0.22f * c1) : Humus(0.80f + 0.45f * c1));
			}
			// Die Rundung der Narbe selbst liegt lückenlos voll: Dort zieht sich das Foto zu glatten Platten (PC-Lauf 5, 55b)
			for (int k = (int)std::ceil(x0 / 0.03f); (float)k * 0.03f < x1; k++)
			{
				Zufall z = Los(k, 44 + seite);
				z.Next();
				const float x = (float)k * 0.03f, a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), t = 0.02f + 1.25f * a;
				if (z.Next() < 0.75f * Weich(2.0f, 12.0f, m::max(-x, x - 20.0f)) || !Fest(Suche(x), m::max(t, 0.15f)) || !Fest(Suche(x), t + 0.35f)) continue;
				Auflegen(BroeselA + (int)(b * 2.999f), x, t, -0.015f, 0.55f + 0.50f * c1, 2.0f * Pi * d, Humus(0.75f + 0.50f * c1));
			}
			// Krümel über die ganze Tiefe, vor allem an schrägen Flanken: Dort liegt das Foto schief und sah von der Seite aus wie Schlieren
			for (int k = (int)std::ceil(x0 / 0.045f); (float)k * 0.045f < x1; k++)
			{
				Zufall z = Los(k, 5 + 8 * seite);
				z.Next();
				const float x = (float)k * 0.045f, a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), e = z.Next();
				if (z.Next() < 0.8f * Weich(3.0f, 14.0f, m::max(-x, x - 20.0f))) continue;
				const float t = 2.6f + 19.0f * a, w = BildOrt(seite, x), flanke = std::fabs(Vor(w + 0.25f, t) - Vor(w - 0.25f, t)) * 2.0f;
				if (e > 0.10f + 0.95f * Weich(0.25f, 0.9f, flanke) || !Fest(Suche(x), t) || !Fest(Suche(x), t + 0.35f)) continue;
				Auflegen(BroeselA + (int)(b * 2.999f), x, t, -0.020f, 0.50f + 0.65f * c1, 2.0f * Pi * d, Ton(w, t, 0.86f + 0.22f * c1));
			}
			// Gebrochene Erde aus echten Brocken und Steinchen über gut die Hälfte der Wand. Von der Seite gesehen (Blick auf die Ecke) drängen
			// sich im flachen Foto alle Steine zu senkrechten Strichen zusammen, Körper nicht
			for (int k = (int)std::ceil(x0 / 0.036f); (float)k * 0.036f < x1; k++)
			{
				Zufall z = Los(k, 6 + 8 * seite);
				z.Next();
				const float x = (float)k * 0.036f + 0.4f * (z.Next() - 0.5f), a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), e = z.Next();
				if (x < x0 + 0.1f || x > x1 - 0.1f || z.Next() < 0.65f * Weich(9.0f, 28.0f, m::max(-x, x - 20.0f))) continue;
				const float t = 1.9f + 20.5f * a, w = BildOrt(seite, x), dicht = 0.86f + 0.80f * AntSim::noise::cnoise(float2(w * 0.23f, t * 0.31f + 40.0f));
				// Im Foto stoßen hier zwei Aufnahmen fast gerade aneinander, das sah aus wie eine Naht
				const float naht = m::max(0.0f, 1.0f - std::fabs(w - 64.0f * std::floor(w / 64.0f) - 29.65f) / 0.9f) * Weich(4.2f, 4.9f, t) * Weich(8.8f, 7.8f, t);
				// An schrägen Flanken liegt das Foto am schiefsten, dort immer
				const float flanke = std::fabs(Vor(w + 0.4f, t) - Vor(w - 0.4f, t)) * 1.25f;
				if (e > dicht + 1.5f * naht + 0.7f * Weich(0.35f, 0.9f, flanke) || !Fest(Suche(x), t) || !Fest(Suche(x), t + 0.8f) || !Fest(Suche(x), t - 0.8f) || !Fest(Suche(x + 0.8f), t) || !Fest(Suche(x - 0.8f), t)) continue;
				Auflegen(ErdstueckA + (int)(b * 3.999f), x, t, -0.015f - 0.035f * d, 0.60f + 0.70f * c1, 2.0f * Pi * d, Ton(w, t, 0.90f + 0.20f * b));
			}
			// Einzelne kräftige Wurzeln: Glied an Glied der Wand nach, gut zur Hälfte in der Erde. Mal tauchen sie ganz ein, zur Spitze werden sie dünn
			auto Strang = [&](auto&& selbst, Zufall& z, float x, float t, float richtung, float halb, float lang, int stufe) -> void
			{
				float drall = 0.0f, tauch = 6.0f * z.Next(), gang = 0.0f, yaw = 2.0f * Pi * z.Next();
				const float ton = z.Next(), anfang = halb;
				for (int n = 0; n < 400 && gang < lang; n++)
				{
					const float r = anfang * std::pow(1.0f - 0.93f * gang / lang, 0.8f);
					if (r < 0.0075f) return;                                     // feiner als ein Haar: sieht niemand
					float schritt = (r > 0.05f ? 1.35f : 1.8f) * r + 0.010f;
					drall = 0.86f * drall + 0.30f * (z.Next() - 0.5f);
					richtung += drall * (0.25f + schritt);                        // 0 = senkrecht nach unten
					richtung -= 0.06f * schritt * richtung;
					// An steilen Flanken kürzer treten, sonst ziehen sich die Glieder auseinander und die Wurzel sieht aus wie eine Kordel
					const float vx = Vor(BildOrt(seite, x), t), steil = std::fabs(Vor(BildOrt(seite, x + std::sin(richtung) * schritt), t + std::cos(richtung) * schritt) - vx) / schritt;
					schritt /= m::clamp(std::sqrt(1.0f + steil * steil) / 1.15f, 1.0f, 2.5f);
					const float x2 = x + std::sin(richtung) * schritt, t2 = t + std::cos(richtung) * schritt;
					if (x2 < x0 + 0.1f || x2 > x1 - 0.1f || t2 < 0.35f) return;
					const size_t i = Suche(x);
					if (sp[i].oben - t2 < boden + 0.5f || !Fest(i, t)) return;
					tauch += schritt * 1.1f;
					const float rein = r * (0.40f + 0.9f * m::saturate(std::sin(tauch) - 0.25f) + (gang < 0.25f ? 1.0f - 4.0f * gang : 0.0f));
					const float w = BildOrt(seite, x), w2 = BildOrt(seite, x2), v = 0.5f * Vor(w, t) + 0.25f * (Vor(w - 0.15f, t) + Vor(w + 0.15f, t)), v2 = 0.5f * Vor(w2, t2) + 0.25f * (Vor(w2 - 0.15f, t2) + Vor(w2 + 0.15f, t2));
					Setzen(WurzelG, x, t, v - rein, r / 0.25f, 0.0f, 0.0f, yaw, ton);
					yaw += 0.35f * (z.Next() - 0.5f);         // Glieder fast gleich gedreht: die Fasern laufen durch
					const float2 aus = sp[i].aus, quer = m::normalize(sp[i + 1].p - sp[i].p);
					const float dv = m::clamp(v2 - v, -2.0f * schritt, 2.0f * schritt);
					// Die Tiefe zählt ab der Oberkante: Steigt der Boden, steigt die Wurzel mit, sonst stehen die Glieder schräg zum Weg wie eine Kordel
					const float hebt = (sp[i + 1].oben - sp[i].oben) / m::max(sp[i + 1].x - sp[i].x, 1e-4f) * (x2 - x);
					out.inst.back().up = m::normalize(float3(quer.x * (x2 - x) + aus.x * dv, t - t2 + hebt, quer.y * (x2 - x) + aus.y * dv));
					if (stufe > 0 && z.Next() < 0.32f * schritt * (stufe > 1 ? 1.6f : 1.0f) / 0.3f)
						selbst(selbst, z, x, t, richtung + (z.Next() < 0.5f ? -1.0f : 1.0f) * (0.5f + 0.6f * z.Next()), r * (0.35f + 0.25f * z.Next()), (lang - gang) * (0.25f + 0.4f * z.Next()), stufe - 1);
					x = x2; t = t2; gang += schritt;
				}
			};
			for (int k = (int)std::ceil(x0 / 4.0f); (float)k * 4.0f < x1; k++)
			{
				Zufall z = Los(k, 2 + 8 * seite);
				z.Next();
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), x = (float)k * 4.0f + 3.4f * (b - 0.5f);
				const float ab = m::max(0.0f, m::max(-x, x - 20.0f));
				if (d < (ab > 12.0f ? 0.65f : 0.22f) || x < x0 + 0.2f || x > x1 - 0.2f) continue;
				// Jede fünfte ist eine alte Baumwurzel: dick und tief hinunter, sonst endet alles Leben unter der Grasnarbe
				if (c1 < 0.20f) Strang(Strang, z, x, 0.4f + a, 5.0f * (c1 - 0.1f), 0.11f + 0.07f * d, 9.0f + 7.0f * a, ab > 8.0f ? 1 : 2);
				else Strang(Strang, z, x, a < 0.7f ? 0.5f + 0.8f * a : 1.5f + 9.0f * (a - 0.7f), 1.6f * (c1 - 0.5f), 0.026f + 0.085f * d * d, 3.0f + 9.0f * z.Next(), ab > 8.0f ? 1 : 2);
			}
			// Auch tiefer kommen Wurzeln aus der Erde und verzweigen sich, nicht nur unter der Grasnarbe
			for (int k = (int)std::ceil(x0 / 6.0f); (float)k * 6.0f < x1; k++)
			{
				Zufall z = Los(k, 7 + 8 * seite);
				z.Next();
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), x = ((float)k + 0.8f * (b - 0.5f)) * 6.0f;
				if (d < 0.25f || m::max(-x, x - 20.0f) > 8.0f || x < x0 + 0.2f || x > x1 - 0.2f) continue;
				Strang(Strang, z, x, 2.8f + 10.0f * a, 2.2f * (c1 - 0.5f), 0.055f + 0.055f * d * d, 5.0f + 6.0f * z.Next(), 1);
			}
			// Die auffällige Mulde im Bild (Ort 27 bis 34, Tiefe 10 bis 13) zeigen hinten und links beide. Links liegt dort ein Feldstein davor
			if (seite == UmlandLinks)
			{
				const float ort[4][5] = { { 29.0f, 10.3f, 1.45f, 0.0f, 0.2f }, { 32.4f, 11.3f, 0.85f, 2.0f, 2.1f }, { 26.2f, 12.4f, 0.70f, 3.0f, 4.0f }, { 30.9f, 12.9f, 0.40f, 1.0f, 5.2f } };
				for (const auto& o : ort)
				{
					const float x = 51.0f - o[0];
					if (x < x0 + 1.5f || x > x1 - 1.5f || !Fest(Suche(x), o[1]) || !Fest(Suche(x), o[1] + o[2]) || !Fest(Suche(x), o[1] - o[2])) continue;
					Setzen(FelsI + (int)o[3], x, o[1], Vor(o[0], o[1]) - 0.30f * o[2], o[2], 1.0f, 0.5f - 0.1f * o[4], o[4], 0.3f);
				}
			}
			// Steine: viele kleine, wenige große, nach unten mehr. Gut zur Hälfte in der Erde, wie frisch angeschnitten
			for (int k = (int)std::ceil(x0 / 0.30f); (float)k * 0.30f < x1; k++)
			{
				Zufall z = Los(k, 3 + 8 * seite);
				z.Next();
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), d = z.Next(), e = z.Next(), g = z.Next(), x = (float)k * 0.30f + 0.5f * (b - 0.5f);
				if (e > 0.55f || x < x0 || x > x1) continue;
				const float gross = 0.14f + 1.05f * a * a * a * a * a, t = 1.4f + 23.0f * std::sqrt(c1);
				const size_t i = Suche(x);
				if (sp[i].oben - t < boden + 0.5f || !Fest(i, t) || !Fest(i, t + 0.4f * gross) || !Fest(i, t - 0.4f * gross)) continue;
				const bool fels = gross > 0.75f;
				Setzen(fels ? FelsI + (int)(d * 3.999f) : g < 0.90f ? KieselA + (int)(d * 3.999f) : SplittA + (int)(d * 4.999f), x, t, m::max(0.0f, Vor(BildOrt(seite, x), t) - (fels ? 0.27f : 0.40f) * gross), fels ? 0.6f * gross : gross, 1.2f * (g - 0.3f), 1.6f * (d - 0.5f), 2.0f * Pi * g, 0.30f * b);
			}
		}

		/// Nachbarfeld und Ende (u), an das die Seite grenzt: von außen gesehen links (k = 0) und rechts (k = 1)
		struct Ende { int feld; float u; };
		Ende EndeVon(int seite, int k)
		{
			switch (seite)
			{
			case UmlandVorn: return k ? Ende{ UmlandRechts, 0.0f } : Ende{ UmlandLinks, 1.0f };
			case UmlandRechts: return k ? Ende{ UmlandHinten, 0.0f } : Ende{ UmlandVorn, 1.0f };
			case UmlandHinten: return k ? Ende{ UmlandLinks, 0.0f } : Ende{ UmlandRechts, 1.0f };
			default: return k ? Ende{ UmlandVorn, 0.0f } : Ende{ UmlandHinten, 1.0f };
			}
		}

		float Lang(const Form& f, int seite) { return f.r > 0.0f ? 0.5f * Pi * f.r : m::length(f.Punkt(seite, 1.0f, 0.0f) - f.Punkt(seite, 0.0f, 0.0f)); }
	}

	namespace
	{
		/// Oberkante je Spalte der Wand (Zellen, geglättet); u zählt wie im Schnitt mit der x- oder z-Achse
		std::vector<float> Kante(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int seite)
		{
			const bool quer = seite == 0 || seite == 2;
			const int U = quer ? g.size.x : g.size.z;
			std::vector<float> k((size_t)U);
			for (int u = 0; u < U; u++)
			{
				float sum = 0.0f, wt = 0.0f;
				for (int a = m::max(0, u - 6); a <= m::min(U - 1, u + 6); a++)
				{
					const int x = quer ? a : seite == 1 ? 0 : g.size.x - 1, z = quer ? (seite == 0 ? 0 : g.size.z - 1) : a;
					const float q = 7.0f - std::fabs((float)(a - u));
					sum += q * (float)hoehe[x + g.size.x * z]; wt += q;
				}
				k[(size_t)u] = sum / wt;
			}
			return k;
		}
		/// Von außen gesehen läuft x bei links und hinten gegen die Achse (Form::Punkt)
		bool Gewendet(int seite) { return seite == 1 || seite == 2; }
		constexpr int FeldSeite[4] = { UmlandVorn, UmlandLinks, UmlandHinten, UmlandRechts };
	}

	void WandRelief(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int seite, std::vector<float>& out)
	{
		out.clear();
		if (seite < 0 || seite > 3) return;
		const std::vector<float> k = Kante(g, hoehe, seite);
		const int U = (int)k.size(), Y = g.size.y;
		out.resize((size_t)U * (size_t)Y, 0.0f);
		for (int u = 0; u < U; u++)
		{
			const float x = BildOrt(FeldSeite[seite], g.cell * (Gewendet(seite) ? (float)U - (float)u - 0.5f : (float)u + 0.5f));
			for (int y = 0; y < Y; y++)
			{
				const float t = g.cell * (k[(size_t)u] - (float)y - 0.5f);
				if (t > 0.0f) out[(size_t)u + (size_t)y * (size_t)U] = (ScanHoehe(x, t) - 0.55f) / g.cell;
			}
		}
	}

	float WandFarbe::operator()(float u, float y, float hell) const
	{
		const int U = (int)kante.size();
		if (U == 0) return 0.5f;
		const float x = BildOrt(FeldSeite[seite], cell * (Gewendet(seite) ? (float)U - u : u));
		const float t = m::max(0.0f, cell * (kante[(size_t)m::clamp((int)u, 0, U - 1)] - y));
		if (t < 2.0f + 0.8f * (hell - 0.9f)) return 0.2f; // oben im Humus passt die Farbe ohne Aufnahme besser, dort wären sie zu hell
		// M_Sand zieht die Helligkeit der Aufnahme aus der Nähe zur Mitte (gHell), M_Deko_krume nimmt im Mittel 0,7 davon. Die Zahl ist
		// die Wurzel der Helligkeit
		const int ton = (int)Ton(x, t, 1.0f) - 4;
		const auto Hell = [&](int k) { const float v = (float)((ton >> (7 * k)) & 127) / 127.0f; return v * v; };
		const float l = m::max(0.30f * Hell(0) + 0.59f * Hell(1) + 0.11f * Hell(2), 0.01f);
		return Ton(x, t, hell * std::sqrt(m::clamp(0.93f * (0.0715f + 0.45f * l) / (0.7f * l), 0.5f, 3.0f)));
	}

	WandFarbe::WandFarbe(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int s) : seite(m::clamp(s, 0, 3)), cell(g.cell), kante(Kante(g, hoehe, m::clamp(s, 0, 3))) {}

	void WandKante(const AntSim::GridInfo& g, const AntSim::NativeArray<int>& hoehe, int seite, float out[8])
	{
		const std::vector<float> k = Kante(g, hoehe, m::clamp(seite, 0, 3));
		const int n = (int)k.size() - 1;
		for (int i = 0; i < 8; i++)
		{
			const int u = (int)((float)(Gewendet(seite) ? 7 - i : i) / 7.0f * (float)n + 0.5f);
			out[i] = g.origin.y + g.cell * k[(size_t)u];
		}
	}

	void BuildWandEnden(const AntSim::SimWorld& w, float boden, int seite, WandNetz& out)
	{
		const Form f(w);
		out = WandNetz();
		const float lang = Lang(f, seite);
		for (int k = 0; k < 2; k++)
		{
			const Ende e = EndeVon(seite, k);
			if (w.Soil.Grid.Connected() && (e.feld == UmlandRechts || seite == UmlandRechts)) continue;
			std::vector<Spalte> sp;
			std::vector<float> weit{ -0.06f };       // ein Hauch hinter die Beckenwand, sonst blitzt es am Stoß durch
			for (float d = 0.0f; d < Weit; d += 0.15f + 0.004f * d) weit.push_back(d);
			weit.push_back(Weit);
			for (float d : weit)
			{
				Spalte q;
				q.p = f.Punkt(e.feld, e.u, d);
				const float2 innen = f.Punkt(e.feld, e.u > 0.5f ? 0.99f : 0.01f, d) - q.p;
				q.aus = innen * (-1.0f / m::max(m::length(innen), 1e-4f));
				if (d < 0.0f) q.p = q.p - q.aus * 0.03f;
				q.x = k ? lang + d : -d;
				q.oben = f.Hoehe(e.feld, e.u, m::max(d, 0.0f));
				sp.push_back(q);
			}
			if (!k) std::vector<Spalte>(sp.rbegin(), sp.rend()).swap(sp);
			auto Zu = [](size_t, float, float&) { return true; };
			Netz(sp, boden, seite, out, Zu);
			Narbe(sp, boden, seite, out, Zu);
		}
	}

	std::shared_ptr<const Form> WandForm(const AntSim::SimWorld& w) { return std::make_shared<const Form>(w); }

	bool PruefeWandBecken(const AntSim::SimWorld& w, const AntSim::CutInfo& cut, const std::shared_ptr<const Form>& form, float boden, int seite,
	                      unsigned long long& stand, WandBild& bild)
	{
		const Form& f = *form;
		const AntSim::GridInfo& g = w.Soil.Grid;
		const float lang = Lang(f, seite), c = g.cell;
		const int nu = m::max(8, (int)(lang / c + 0.5f)), ny = g.size.y;
		// Raster vor der Scheibe: eine Zelle breit und hoch, 1 = Erde gleich dahinter
		std::vector<unsigned char> fest((size_t)nu * (size_t)ny, 0);
		std::vector<float> oben((size_t)nu, 0.0f);
		std::vector<float2> fuss((size_t)nu), raus((size_t)nu);
		unsigned long long zahl = 1469598103934665603ull;
		auto Merke = [&](unsigned v) { zahl = (zahl ^ v) * 1099511628211ull; };
		for (int i = 0; i < nu; i++)
		{
			const float u = ((float)i + 0.5f) / (float)nu;
			fuss[(size_t)i] = f.Punkt(seite, u, 0.0f);
			const float2 weg = f.Punkt(seite, u, 1.0f) - fuss[(size_t)i];
			raus[(size_t)i] = weg;
			// Rundes Glas: die äußerste Zelle liegt halb im Rand, darum zwei Tiefen ansehen
			const float tief[2] = { 0.5f * c, (f.r > 0.0f ? 1.9f : 1.5f) * c };
			int3 zelle[2];
			for (int k = 0; k < 2; k++)
			{
				const float2 q = fuss[(size_t)i] - weg * tief[k];
				zelle[k] = int3(m::clamp((int)std::floor((q.x - g.origin.x) / c), 0, g.size.x - 1), 0, m::clamp((int)std::floor((q.y - g.origin.z) / c), 0, g.size.z - 1));
			}
			const int saeule = zelle[1].x + g.size.x * zelle[1].z, jetzt = w.Soil.HeightMap[saeule] + 1;
			oben[(size_t)i] = jetzt == w.Soil.InitialHeight[saeule] ? f.Rand(fuss[(size_t)i]) : g.origin.y + c * (float)jetzt;
			Merke((unsigned)jetzt);
			unsigned zeile = 0;
			for (int y = 0; y < ny; y++)
			{
				bool erde = y < jetzt;
				if (erde)
				{
					erde = false;
					for (int k = 0; k < 2 && !erde; k++)
					{
						const int3 z(zelle[k].x, y, zelle[k].z);
						erde = w.Soil.Cells[g.Index(z)] != AntSim::CellType::Air && !cut.IsCut(z, g.size);
					}
				}
				fest[(size_t)(i + nu * y)] = erde ? 1 : 0;
				zeile = zeile * 2 + (erde ? 1u : 0u);
				if ((y & 31) == 31 || y == ny - 1) { Merke(zeile); zeile = 0; }
			}
		}
		Merke((unsigned)seite);
		if (zahl == stand) return false;
		stand = zahl;
		bild.form = form;
		bild.boden = boden; bild.cell = c; bild.tief = g.origin.y;
		bild.seite = seite; bild.nu = nu; bild.ny = ny;
		bild.fest.swap(fest); bild.oben.swap(oben); bild.raus.swap(raus);
		return true;
	}

	void BuildWandBecken(const WandBild& bild, WandNetz& out)
	{
		const Form& f = *bild.form;
		const std::vector<unsigned char>& fest = bild.fest;
		const std::vector<float>& oben = bild.oben;
		const std::vector<float2>& raus = bild.raus;
		const int seite = bild.seite, nu = bild.nu, ny = bild.ny;
		const float lang = Lang(f, seite), c = bild.cell, boden = bild.boden, tief = bild.tief;
		out = WandNetz();

		// Aushub am Rand liegt locker: die Oberkante folgt ihm geglättet
		std::vector<float> glatt = oben;
		for (int n = 0; n < 3; n++)
		{
			const std::vector<float> vorher = glatt;
			for (int i = 1; i + 1 < nu; i++) glatt[(size_t)i] = 0.25f * vorher[(size_t)(i - 1)] + 0.5f * vorher[(size_t)i] + 0.25f * vorher[(size_t)(i + 1)];
		}
		// Abstand (Zellen, höchstens 5) zum nächsten Loch unterhalb der Oberfläche: dort läuft die Wand flach aus
		std::vector<float> weg((size_t)nu * (size_t)ny, 5.0f);
		for (int y = 0; y < ny; y++)
			for (int i = 0; i < nu; i++)
			{
				// Ist die Spalte bis oben offen (Nestöffnung), bleibt auch von ihrer Oberkante kein Streifen stehen
				const int rand = m::clamp((int)((glatt[(size_t)i] - tief) / c) - 1, 0, ny - 1);
				const bool frei = !fest[(size_t)(i + nu * rand)] && !fest[(size_t)(i + nu * m::max(0, rand - 2))];
				if (fest[(size_t)(i + nu * y)] || tief + c * ((float)y + (frei ? -2.5f : 1.5f)) > glatt[(size_t)i]) continue;
				for (int b = -5; b <= 5; b++)
					for (int a = -5; a <= 5; a++)
					{
						const int i2 = i + a, y2 = y + b;
						if (i2 < 0 || i2 >= nu || y2 < 0 || y2 >= ny) continue;
						float& v = weg[(size_t)(i2 + nu * y2)];
						v = m::min(v, std::sqrt((float)(a * a + b * b)));
					}
			}
		const int fein = m::max(8, (int)(lang / 0.15f));
		std::vector<Spalte> sp;
		for (int i = 0; i <= fein; i++)
		{
			const float u = (float)i / (float)fein, z = m::clamp(u * (float)nu - 0.5f, 0.0f, (float)nu - 1.001f);
			const int a = (int)z, b = m::min(a + 1, nu - 1);
			Spalte q;
			q.p = f.Punkt(seite, u, 0.0f);
			q.aus = m::normalize(m::lerp(raus[(size_t)a], raus[(size_t)b], z - (float)a));
			q.x = u * lang;
			q.oben = m::lerp(glatt[(size_t)a], glatt[(size_t)b], z - (float)a);
			const float rand = Weich(0.0f, 1.0f, m::min(u, 1.0f - u) * lang); // an den Ecken genau wie die Enden daneben
			q.oben = m::lerp(f.Rand(q.p), q.oben, rand);
			sp.push_back(q);
		}
		auto Offen = [&](size_t i, float y, float& nah)
		{
			const float z = m::clamp((float)i / (float)fein * (float)nu - 0.5f, 0.0f, (float)nu - 1.001f), h = (y - tief) / c - 0.5f;
			if (h < 0.0f) return true;                                // unter dem Becken
			const int a = (int)z, b = m::min((int)h, ny - 2);
			auto W = [&](int k, int l) { return weg[(size_t)(m::min(a + k, nu - 1) + nu * (b + l))]; };
			const float s = z - (float)a, t = m::min(h - (float)b, 1.0f);
			const float v = m::lerp(m::lerp(W(0, 0), W(1, 0), s), m::lerp(W(0, 1), W(1, 1), s), t);
			nah = Weich(0.6f, 4.5f, v);
			return v > 0.45f;
		};
		Netz(sp, boden, seite, out, Offen);
		Narbe(sp, boden, seite, out, Offen);
		// Wo der Bach vorn hinausfließt, hängt kein Bewuchs über die Kante ins Wasser
		if (seite == UmlandVorn && !f.bach.lauf.empty())
			out.inst.erase(std::remove_if(out.inst.begin(), out.inst.end(), [&](const Inst& i)
			{
				Auslauf::Stelle st; float ufer; float2 fluss;
				const float2 p(i.pos.x, m::max(i.pos.z, f.z0));
				return i.mesh != ZweigC && f.bach.Nah(p, 0.05f, st, ufer, fluss) && i.pos.y > st.spiegel - 0.4f;
			}), out.inst.end());
	}

	bool BuildWandBecken(const AntSim::SimWorld& w, const AntSim::CutInfo& cut, float boden, int seite, unsigned long long& stand, WandNetz& out)
	{
		WandBild bild;
		if (!PruefeWandBecken(w, cut, WandForm(w), boden, seite, stand, bild)) return false;
		BuildWandBecken(bild, out);
		return true;
	}
}
