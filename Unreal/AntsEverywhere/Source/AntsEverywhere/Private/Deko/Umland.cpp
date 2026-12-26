#include "Umland.h"

#include <cmath>
#include <cstdint>

#include "antsim/SimWorld.h"

namespace Deko
{
	using AntSim::float2;
	using AntSim::float3;
	namespace m = AntSim::math;

	namespace
	{
		constexpr float Weit = 46.0f;   // so weit reicht die Landschaft (cm)
		constexpr float Spalt = 0.0f;   // fängt an der Innenseite der Scheibe an, sonst bliebe ein dunkler Streifen
		constexpr float Pi = 3.14159265f;

		float Weich(float a, float b, float x) { const float t = m::saturate((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }

		struct Zufall
		{
			uint32_t s;
			float Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) * (1.0f / 16777216.0f); }
		};

		struct Form
		{
			AntSim::GridInfo g;
			std::vector<float> top;
			float x0, x1, z0, z1, mitte = 0.0f, r = 0.0f;
			float2 c;
			Auslauf bach;                                                     // der Bach läuft vorn hinaus weiter

			explicit Form(const AntSim::SimWorld& w) : g(w.Soil.Grid)
			{
				const int n = g.ColumnCount(), breit = g.WallHi(0);
				top.resize((size_t)n);
				for (int i = 0; i < n; i++)
				{
					const float s = w.Soil.StartSurface.IsCreated() ? w.Soil.StartSurface[i] : 0.0f;
					top[(size_t)i] = g.origin.y + g.cell * (s > 0.0f ? s : (float)w.Soil.InitialHeight[i]);
				}
				x0 = g.origin.x; x1 = g.origin.x + (float)breit * g.cell;
				z0 = g.origin.z; z1 = g.origin.z + (float)g.size.z * g.cell;
				c = float2(0.5f * (x0 + x1), 0.5f * (z0 + z1));
				if (g.Round())
				{
					const float2 a = g.Axis(0.0f) + float2(0.5f, 0.5f);
					c = float2(g.origin.x + a.x * g.cell, g.origin.z + a.y * g.cell);
					r = g.roundR * g.cell;
				}
				float sum = 0.0f;
				for (int s = 0; s < UmlandSeiten; s++) for (int i = 0; i < 16; i++) { const float2 p = Punkt(s, ((float)i + 0.5f) / 16.0f, 0.0f); sum += Rand(p); }
				mitte = sum / (16.0f * (float)UmlandSeiten);
				Auslauf neu;
				neu.Bauen(w, [this](float2 p) { return Hoehe(UmlandVorn, (p.x - x0) / (x1 - x0), z0 - p.y); });
				bach = neu;
			}
			/// Bodenhöhe im Becken an der nächsten Stelle zum Punkt
			float Rand(float2 p) const
			{
				float cx = (p.x - g.origin.x) / g.cell, cz = (p.y - g.origin.z) / g.cell;
				if (g.Round())
				{
					const float2 d = p - c;
					const float k = (r - 1.6f * g.cell) / m::max(m::length(d), 1e-4f);
					cx = (c.x + d.x * k - g.origin.x) / g.cell; cz = (c.y + d.y * k - g.origin.z) / g.cell;
				}
				const int breit = g.WallHi(0);
				cx = m::clamp(cx - 0.5f, 0.0f, (float)(breit - 1)); cz = m::clamp(cz - 0.5f, 0.0f, (float)(g.size.z - 1));
				const int a = (int)cx, b = (int)cz, a1 = m::min(a + 1, breit - 1), b1 = m::min(b + 1, g.size.z - 1);
				auto T = [&](int i, int k) { return top[(size_t)(i + g.size.x * k)]; };
				return m::lerp(m::lerp(T(a, b), T(a1, b), cx - (float)a), m::lerp(T(a, b1), T(a1, b1), cx - (float)a), cz - (float)b);
			}
			/// Punkt eines Feldes: u = 0..1 entlang der Scheibe, d = Abstand nach außen (cm)
			float2 Punkt(int seite, float u, float d) const
			{
				if (r > 0.0f)
				{
					static const float Von[UmlandSeiten] = { 0.75f, -0.25f, 0.25f, 1.25f }; // Winkel / Pi: x = cos, z = sin
					const float w = (Von[seite] + 0.5f * u) * Pi;
					return c + float2(std::cos(w), std::sin(w)) * (r + d);
				}
				switch (seite)
				{
				case UmlandLinks: return float2(x0 - d, m::lerp(z1, z0, u));
				case UmlandRechts: return float2(x1 + d, m::lerp(z0, z1, u));
				case UmlandHinten: return float2(m::lerp(x1, x0, u), z1 + d);
				case UmlandVorn: return float2(m::lerp(x0, x1, u), z0 - d);
				// Ecken: Quadrate, d nach links oder rechts, u nach hinten oder vorn
				case UmlandEckeLH: return float2(x0 - d, z1 + u * Weit);
				case UmlandEckeRH: return float2(x1 + d, z1 + u * Weit);
				case UmlandEckeLV: return float2(x0 - d, z0 - u * Weit);
				default: return float2(x1 + d, z0 - u * Weit);
				}
			}
			/// Abstand (cm) eines Punkts vom eckigen Becken
			float Abstand(float2 p) const
			{
				return m::length(float2(m::max(m::max(x0 - p.x, p.x - x1), 0.0f), m::max(m::max(z0 - p.y, p.y - z1), 0.0f)));
			}
			float Hoehe(int seite, float u, float d) const
			{
				const float2 p = Punkt(seite, u, d);
				// Die Höhe hängt nur vom Ort ab, dann passen Nachbarfelder an der Naht von selbst zusammen
				if (!(r > 0.0f)) d = Abstand(p);
				const float nah = r > 0.0f ? Rand(Punkt(seite, u, 0.0f)) : Rand(float2(m::clamp(p.x, x0, x1), m::clamp(p.y, z0, z1)));
				const float huegel = 5.5f * Weich(9.0f, 34.0f, d) * (0.65f + 0.5f * AntSim::noise::cnoise(p * 0.045f + 7.0f));
				const float welle = 1.1f * AntSim::noise::cnoise(p * 0.13f) + 0.35f * AntSim::noise::cnoise(p * 0.41f + 31.0f);
				const float fern = mitte + huegel + welle * Weich(0.0f, 7.0f, d) - 5.0f * Weich(Weit - 9.0f, Weit, d);
				return bach.Hoehe(p, m::lerp(nah, fern, Weich(0.0f, 6.0f, d)) + 0.05f * AntSim::noise::cnoise(p * 2.3f) * Weich(0.2f, 1.5f, d));
			}
		};
	}

	namespace
	{
		/// Wie weit der Erdabbruch an dieser Stelle vorsteht (cm): bröckelnde Bänke, breite flache Absätze, darin Schollen, keine
		/// runden Dellen. An Kante und Scheibe bündig, unten vorgerutscht. t = 0 oben, 1 unten
		float Wulst(int seite, float u, float d, float y, float t)
		{
			const float frei = Weich(0.3f, 9.0f, d) * Weich(0.0f, 0.04f, t);
			const float dq = d + 17.0f * (float)seite + 5.0f * u, bank = AntSim::noise::cnoise(float2(dq * 0.16f, y * 0.42f + 5.0f * u));
			const float scholle = std::fabs(AntSim::noise::cnoise(float2(dq * 0.55f, y * 0.95f + 40.0f * u)));
			return frei * (0.34f * bank - 0.30f * scholle + 0.09f * AntSim::noise::cnoise(float2(dq * 1.5f, y * 1.9f + 23.0f)) - 0.12f + 3.2f * t * t * t);
		}
	}

	int UmlandSeiteVon(const AntSim::GridInfo& g, float x, float z)
	{
		const float cx = g.Round() ? g.origin.x + (g.Axis(0.0f).x + 0.5f) * g.cell : g.origin.x + 0.5f * (float)g.WallHi(0) * g.cell;
		const float cz = g.Round() ? g.origin.z + (g.Axis(0.0f).y + 0.5f) * g.cell : g.origin.z + 0.5f * (float)g.size.z * g.cell;
		const float hx = g.Round() ? 0.0f : 0.5f * (float)g.WallHi(0) * g.cell, hz = g.Round() ? 0.0f : 0.5f * (float)g.size.z * g.cell;
		const float dx = std::fabs(x - cx) - hx, dz = std::fabs(z - cz) - hz;
		if (g.Round() ? (x - cx) * (x - cx) + (z - cz) * (z - cz) < g.roundR * g.roundR * g.cell * g.cell : dx < 0.0f && dz < 0.0f) return -1;
		return dx > dz ? (x < cx ? UmlandLinks : UmlandRechts) : (z > cz ? UmlandHinten : UmlandVorn);
	}

	bool UmlandWeg(int feld, int seite)
	{
		switch (feld)
		{
		case UmlandEckeLH: return seite == UmlandLinks || seite == UmlandHinten;
		case UmlandEckeRH: return seite == UmlandRechts || seite == UmlandHinten;
		case UmlandEckeLV: return seite == UmlandLinks || seite == UmlandVorn;
		case UmlandEckeRV: return seite == UmlandRechts || seite == UmlandVorn;
		default: return feld == seite;
		}
	}

	void BuildUmland(const AntSim::SimWorld& w, float boden, UmlandFeld (&out)[UmlandFelder])
	{
		const Form f(w);
		// Reihen nach außen immer gröber
		std::vector<float> reihe;
		reihe.push_back(Spalt);
		for (float d = Spalt + 0.03f; d < Weit; d += 0.22f + 0.045f * d) reihe.push_back(d);
		reihe.push_back(Weit);
		const int nd = (int)reihe.size();
		struct Platz { float2 p; float r; };
		std::vector<Platz> belegt;                                        // Große Teile aller Felder: Nachbarn stecken nicht ineinander
		for (int s = 0; s < UmlandFelder; s++)
		{
			UmlandFeld& o = out[s];
			o.pos.clear(); o.normal.clear(); o.tri.clear(); o.inst.clear(); o.nass.clear(); o.bach = Bach();
			const bool ecke = s >= UmlandSeiten;
			if (ecke && f.r > 0.0f) continue;                             // rundes Glas: vier Viertelringe ohne Ecken
			const float lang = m::length(f.Punkt(s, 0.45f, 6.0f) - f.Punkt(s, 0.55f, 6.0f)) * 10.0f;
			const int nu = ecke ? nd - 1 : m::max(24, (int)(lang / 0.55f));
			auto Dazu = [&](float3 p, float3 n) { o.pos.push_back(p); o.normal.push_back(n); return (int)o.pos.size() - 1; };
			for (int j = 0; j < nd; j++)
				for (int i = 0; i <= nu; i++)
				{
					const float u = ecke ? reihe[(size_t)i] / Weit : (float)i / (float)nu, d = reihe[(size_t)j], e = 0.3f; // Ecken: gleiche Reihen wie die Nachbarn
					const float2 p = f.Punkt(s, u, d);
					const float du = e / m::max(lang, 1.0f);
					const float2 pu = f.Punkt(s, u + du, d) - f.Punkt(s, u - du, d), pd = f.Punkt(s, u, d + e) - f.Punkt(s, u, d - e);
					const float3 a(pu.x, f.Hoehe(s, u + du, d) - f.Hoehe(s, u - du, d), pu.y), b(pd.x, f.Hoehe(s, u, d + e) - f.Hoehe(s, u, d - e), pd.y);
					float3 n = m::normalize(m::cross(a, b));
					if (n.y < 0.0f) n = n * -1.0f;
					// Erste Reihe greift 1,5 mm unter die Erde im Becken, sonst sieht man von oben in einen dunklen Spalt
					const bool unter = j == 0 && !ecke;
					const float2 pi = unter ? f.Punkt(s, u, -0.15f) : p;
					Dazu(float3(pi.x, f.Hoehe(s, u, d) - (unter ? 0.08f : 0.0f), pi.y), n);
				}
			auto Dreieck = [&](int a, int b, int c, float3 nach)
			{
				const float3 n = m::cross(o.pos[(size_t)b] - o.pos[(size_t)a], o.pos[(size_t)c] - o.pos[(size_t)a]);
				const bool dreh = m::dot(n, nach) < 0.0f;
				o.tri.push_back(a); o.tri.push_back(dreh ? c : b); o.tri.push_back(dreh ? b : c);
			};
			for (int j = 0; j + 1 < nd; j++)
				for (int i = 0; i < nu; i++)
				{
					const int a = j * (nu + 1) + i, b = a + 1, c = a + nu + 1, e = c + 1;
					Dreieck(a, b, e, float3(0, 1, 0)); Dreieck(a, e, c, float3(0, 1, 0));
				}
			if (s == UmlandVorn && !f.bach.lauf.empty())
			{
				for (const float3& p : o.pos) o.nass.push_back(f.bach.Nass(float2(p.x, p.z)));
				f.bach.Wasser(o.bach);
			}
			// Erdabbruch an den beiden Enden. Am eckigen Becken liegt er in einer Flucht mit der Scheibe: Das Nest steht dann mitten in
			// einem durchgehenden Bodenprofil. Nach außen wird er wulstig und rutscht unten etwas vor
			for (int k = 0; k < (ecke ? 0 : 2); k++)
			{
				const float u = (float)k;
				const int stufen = 90, erste = (int)o.pos.size(), spalten = 110; // die Wand liegt offen da: feiner als der Boden
				for (int j = 0; j < spalten; j++)
				{
					const float dt = (float)j / (float)(spalten - 1), d = Weit * dt * (0.55f + 0.45f * dt), oben = f.Hoehe(s, u, d);
					const float2 p = f.Punkt(s, u, d), innen = f.Punkt(s, k ? 0.99f : 0.01f, d) - p; // zeigt ins Feld hinein
					const float2 aus = innen * (-1.0f / m::max(m::length(innen), 1e-4f));
					for (int i = 0; i <= stufen; i++)
					{
						const float t = (float)i / (float)stufen, y = m::lerp(oben, boden, t);
						const float2 q = p + aus * Wulst(s, u, d, y, t);
						Dazu(float3(q.x, y, q.y), float3(aus.x, 0.0f, aus.y));
					}
				}
				for (int j = 0; j < spalten; j++)
					for (int i = 0; i <= stufen; i++)
					{
						auto Ort = [&](int jj, int ii) { return o.pos[(size_t)(erste + m::clamp(jj, 0, spalten - 1) * (stufen + 1) + m::clamp(ii, 0, stufen))]; };
						float3& n = o.normal[(size_t)(erste + j * (stufen + 1) + i)];
						const float3 q = m::normalize(m::cross(Ort(j + 1, i) - Ort(j - 1, i), Ort(j, i + 1) - Ort(j, i - 1)));
						n = m::dot(q, n) < 0.0f ? q * -1.0f : q;
					}
				for (int j = 0; j + 1 < spalten; j++)
					for (int i = 0; i < stufen; i++)
					{
						const int a = erste + j * (stufen + 1) + i, b = a + 1, c = a + stufen + 1, e = c + 1;
						const float3 nach = o.normal[(size_t)a];
						Dreieck(a, b, e, nach); Dreieck(a, e, c, nach);
					}
			}

			// ---- Bewuchs. Weiter außen größer und lockerer, dort sieht man ihn nur noch schräg und unscharf
			Zufall z{ 90001u + 7717u * (uint32_t)s };
			auto Frei = [&](float2 p, float r)
			{
				for (const Platz& b : belegt) { const float2 q = b.p - p; if (q.x * q.x + q.y * q.y < (b.r + r) * (b.r + r)) return false; }
				return true;
			};
			auto Setzen = [&](int mesh, float u, float d, float gross, float schief, float tief)
			{
				const float2 p = f.Punkt(s, u, d);
				const float w1 = z.Next() * 2.0f * Pi, w2 = z.Next() * 2.0f * Pi, ton = z.Next();
				Inst i;
				i.mesh = mesh;
				i.pos = float3(p.x, f.Hoehe(s, u, d) - tief * gross, p.y);
				i.up = m::normalize(float3(schief * std::cos(w2), 1.0f, schief * std::sin(w2)));
				i.yaw = w1; i.scale = gross; i.tint = ton; i.height = 1000.0f; i.column = -1;
				// Bach frei halten; am Ende, wo er versickert, liegt Laub darüber
				Auslauf::Stelle st; float ufer; float2 fluss;
				const bool gross1 = (mesh >= FelsG && mesh <= FelsL) || mesh == Stamm, laub = mesh >= LaubA && mesh <= LaubD;
				const float platz = gross1 ? 2.6f * gross : laub ? 0.45f * gross : mesh >= MoosA && mesh <= MoosD ? 0.35f + 0.6f * gross : mesh >= GrasA && mesh <= HalmE ? 0.35f + 0.9f * gross : 0.30f + 0.6f * gross;
				if (f.bach.Nah(p, platz, st, ufer, fluss) && !(laub && st.weg > 0.74f * f.bach.lauf.back().weg)) return;
				o.inst.push_back(i);
			};
			// Fläche des Bandes von a bis b cm Abstand in einem Feld: Anzahlen gelten für die ganze Landschaft und werden danach verteilt
			auto Band = [&](int feld, float a, float b)
			{
				if (f.r > 0.0f) return feld < UmlandSeiten ? 0.25f * Pi * ((f.r + b) * (f.r + b) - (f.r + a) * (f.r + a)) : 0.0f;
				if (feld >= UmlandSeiten) return 0.25f * Pi * (b * b - a * a);
				return (feld == UmlandLinks || feld == UmlandRechts ? f.z1 - f.z0 : f.x1 - f.x0) * (b - a);
			};
			auto Anzahl = [&](int gesamt, float a, float b)
			{
				float alle = 0.0f;
				for (int i = 0; i < UmlandFelder; i++) alle += Band(i, a, b);
				return (int)((float)gesamt * Band(s, a, b) / m::max(alle, 1e-3f) + 0.5f);
			};
			float u = 0.0f, d = 0.0f, ab = 0.0f;                          // Ort im Feld und Abstand vom Becken
			/// Zufälliger Ort mit Abstand von..bis, je Fläche gleich oft; false = zu nah an einem Ende, dort bricht der Boden ab
			auto Ort = [&](float von, float bis, float rand)
			{
				const float a = z.Next(), b = z.Next();
				if (ecke)
				{
					ab = std::sqrt(m::lerp(von * von, bis * bis, a));
					d = ab * std::cos(0.5f * Pi * b); u = ab * std::sin(0.5f * Pi * b) / Weit;
					return true;
				}
				d = f.r > 0.0f ? std::sqrt(m::lerp((f.r + von) * (f.r + von), (f.r + bis) * (f.r + bis), a)) - f.r : m::lerp(von, bis, a);
				ab = d; u = b;
				const float breit = f.r > 0.0f ? 0.5f * Pi * (f.r + d) : lang;
				return u * breit > rand && (1.0f - u) * breit > rand;
			};
			// Halbmesser der großen Formen bei Größe 1 (cm): Nichts darf über den Erdabbruch hinausragen, der bei der Kamera offen liegt
			auto Radius = [](int mesh)
			{
				switch (mesh)
				{
				case FelsG: return 3.4f; case FelsH: return 1.8f; case FelsI: return 1.5f; case FelsJ: return 1.3f; case FelsK: return 1.15f; case FelsL: return 0.95f;
				case Stamm: return 3.7f; default: return 2.4f;
				}
			};
			static const int Brocken[] = { FelsG, FelsH, FelsI, FelsJ, FelsK, FelsL };
			for (int k = 0, n = Anzahl(60, 5.0f, Weit - 6.0f); k < n; k++) // große Felsen
			{
				const float a = z.Next(), b = z.Next();
				const int mesh = Brocken[(int)(b * 2.999f)];
				const float gross = 1.1f + 1.7f * a, rf = Radius(mesh) * gross;
				if (!Ort(5.0f, Weit - 6.0f, rf + 0.4f) || ab < rf + 2.0f) continue;
				const float2 p = f.Punkt(s, u, d);
				if (!Frei(p, 0.9f * rf)) continue;
				belegt.push_back({ p, 0.75f * rf });
				Setzen(mesh, u, d, gross, 0.15f, 0.25f);
			}
			for (int k = 0, n = Anzahl(150, 2.0f, Weit - 6.0f); k < n; k++) // kleine Begleiter
			{
				const float a = z.Next(), b = z.Next();
				const int mesh = Brocken[2 + (int)(b * 3.999f)];
				const float gross = 0.45f + 0.8f * a, rf = Radius(mesh) * gross;
				if (!Ort(2.0f, Weit - 6.0f, rf + 0.2f) || ab < rf + 0.4f) continue;
				const float2 p = f.Punkt(s, u, d);
				if (!Frei(p, 0.9f * rf)) continue;
				belegt.push_back({ p, 0.85f * rf });
				Setzen(mesh, u, d, gross, 0.15f, 0.25f);
			}
			for (int k = 0, n = Anzahl(16, 6.0f, Weit - 12.0f); k < n; k++) // umgefallene Stämme
			{
				const float gross = 1.3f + 1.3f * z.Next(), rf = Radius(Stamm) * gross;
				if (!Ort(6.0f, Weit - 12.0f, rf) || ab < rf + 1.0f || !Frei(f.Punkt(s, u, d), 0.65f * rf)) continue;
				belegt.push_back({ f.Punkt(s, u, d), 0.5f * rf });
				Setzen(Stamm, u, d, gross, 0.08f, 0.15f);
			}
			for (int k = 0, n = Anzahl(280, 6.0f, Weit - 4.0f); k < n; k++) // junge Kiefern und Tannen, außen dicht
			{
				const float a = z.Next(), b = z.Next();
				const float gross = 1.0f + 1.4f * a;
				if (!Ort(6.0f, Weit - 4.0f, 1.2f * gross) || b * 40.0f > ab || !Frei(f.Punkt(s, u, d), 1.1f * gross)) continue;
				belegt.push_back({ f.Punkt(s, u, d), 0.5f * gross });
				Setzen(KieferA + (int)(z.Next() * 2.999f), u, d, gross, 0.12f, 0.05f);
			}
			for (int k = 0, n = Anzahl(28000, 0.3f, Weit - 2.0f); k < n; k++) // Gras, Farn, Kräuter, Moos in Flecken
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), g1 = z.Next();
				if (!Ort(0.3f, Weit - 2.0f, 0.2f)) continue;
				const float fern = 1.0f + ab / 24.0f;
				if (c1 * fern * fern > 0.62f) continue;
				const float2 p = f.Punkt(s, u, d);
				const float fleck = AntSim::noise::cnoise(p * 0.21f + 60.0f) + 0.5f * AntSim::noise::cnoise(p * 0.55f);
				if (fleck < -0.42f + 0.012f * (20.0f - ab)) continue;         // dazwischen offener Boden mit Laub
				int mesh; float gross = fern * (0.45f + 0.85f * g1), raum;
				if (a < 0.48f) { mesh = GrasA + (int)(b * 7.999f); raum = 0.5f; }
				else if (a < 0.58f) { mesh = HalmA + (int)(b * 4.999f); raum = 0.8f; }
				else if (a < 0.69f) { mesh = WedelA + (int)(b * 2.999f); raum = 1.7f; gross *= 0.7f; }
				else if (a < 0.80f) { mesh = KrautA + (int)(b * 4.999f); raum = 0.8f; gross *= 0.8f; }
				else if (a < 0.96f) { mesh = MoosA + (int)(b * 3.999f); raum = 0.6f; gross *= 0.55f; }
				else if (a < 0.98f) { mesh = LoewenzahnA + (int)(b * 1.999f); raum = 0.8f; }
				else { mesh = ImmergruenA + (int)(b * 2.999f); raum = 0.8f; }
				// nah am Becken kleiner statt gar nicht: sonst bliebe um die Scheiben ein kahler Rahmen
				if (raum * gross > ab) { if (mesh >= WedelA && mesh <= WedelC) continue; gross = ab / raum; if (gross < 0.2f) continue; }
				if (!ecke)
				{
					const float breit = f.r > 0.0f ? 0.5f * Pi * (f.r + d) : lang, ende = m::min(u, 1.0f - u) * breit;
					if (ende < 0.45f * raum * gross) continue;                   // Halme dürfen über die Kante nicken, Horste nicht
				}
				if (!Frei(p, 0.15f * gross)) continue;
				Setzen(mesh, u, d, gross, 0.18f, 0.03f);
			}
			// Gleicher Boden wie im Becken: Krümel, Moospolster, kleines Laub und Keimlinge gehen über die Scheiben hinweg weiter und
			// werden erst nach und nach gröber. Sonst zeichnet sich von oben das Rechteck des Beckens ab
			for (int k = 0, n = Anzahl(2300, 0.3f, 12.0f); k < n; k++)
			{
				const float b = z.Next();
				if (!Ort(0.3f, 12.0f, 0.4f)) continue;
				const float gross = 0.9f + 0.05f * ab;
				if (ab < 0.36f * gross || !Frei(f.Punkt(s, u, d), 0.2f)) continue;
				Setzen(TeppichA + (int)(b * 2.999f), u, d, gross, 0.0f, 0.004f);
			}
			for (int k = 0, n = Anzahl(1100, 12.0f, Weit - 8.0f); k < n; k++)
			{
				const float b = z.Next();
				if (!Ort(12.0f, Weit - 8.0f, 0.8f)) continue;
				const float gross = 0.9f + 0.05f * ab;
				if (!Frei(f.Punkt(s, u, d), 0.2f)) continue;
				Setzen(TeppichA + (int)(b * 2.999f), u, d, gross, 0.0f, 0.004f);
			}
			for (int k = 0, n = Anzahl(3600, 0.15f, 16.0f); k < n; k++)
			{
				const float b = z.Next(), c1 = z.Next(), g1 = z.Next();
				if (!Ort(0.15f, 16.0f, 0.25f) || c1 * (1.0f + ab / 7.0f) > 1.0f) continue;
				const float2 p = f.Punkt(s, u, d);
				const float fleck = AntSim::noise::cnoise(p * 0.24f + 11.0f) + 0.45f * AntSim::noise::cnoise(p * 0.8f + 3.0f);
				if (fleck < 0.05f) continue;
				const float gross = m::min((0.32f + 0.38f * g1) * (0.6f + 0.5f * m::min(fleck, 1.0f)) * (1.0f + ab / 20.0f), ab / 0.75f);
				if (gross < 0.15f || !Frei(p, 0.3f * gross)) continue;
				Setzen(MoosA + (int)(b * 3.999f), u, d, gross, 0.12f, 0.02f);
			}
			for (int k = 0, n = Anzahl(4400, 0.15f, 14.0f); k < n; k++)
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), g1 = z.Next();
				if (!Ort(0.15f, 14.0f, 0.1f) || c1 * (1.0f + ab / 7.0f) > 1.0f) continue;
				const float2 p = f.Punkt(s, u, d);
				if (!Frei(p, 0.0f)) continue;
				if (a < 0.52f)                                                // Laub in Nestern, klein wie im Becken
				{
					const float gross = m::min((0.22f + 0.38f * g1) * (1.0f + ab / 14.0f), ab / 0.55f);
					if (AntSim::noise::cnoise(p * 0.3f + 90.0f) > -0.15f) Setzen(LaubA + (int)(b * 3.999f), u, d, gross, 0.14f, 0.0f);
				}
				else if (a < 0.86f) Setzen(GrasA + (int)(b * 7.999f), u, d, m::min(0.22f + 0.32f * g1, ab / 0.5f), 0.25f, 0.03f);
				else if (a < 0.94f) Setzen(KrautA + (int)(b * 4.999f), u, d, m::min(0.20f + 0.22f * g1, ab / 0.9f), 0.2f, 0.03f);
				else Setzen(SplittA + (int)(b * 4.999f), u, d, m::min(0.08f + 0.25f * g1, ab / 0.5f), 0.4f, 0.08f);
			}
			// Sode an den Enden: kurzes dichtes Grün bis an die Abbruchkante, wie an der vorderen Scheibe (DekoLayout.cpp)
			for (int k = 0; k < (ecke ? 0 : 900); k++)
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), g1 = z.Next(), e1 = z.Next();
				d = ab = 0.2f + (Weit - 4.0f) * a * a;                       // nah am Becken dichter
				const float fern = 1.0f + d / 18.0f, breit = f.r > 0.0f ? 0.5f * Pi * (f.r + d) : lang, ein = (0.08f + 1.2f * c1 * c1 * fern) / breit;
				u = (k & 1) ? ein : 1.0f - ein;
				const float2 p = f.Punkt(s, u, d);
				if (AntSim::noise::cnoise(p * 0.45f + 19.0f) < -0.45f || !Frei(p, 0.1f)) continue;
				const float eng = ab / 0.6f;
				if (e1 < 0.30f) Setzen(MoosA + (int)(b * 3.999f), u, d, m::min((0.18f + 0.22f * g1) * fern, eng), 0.12f, 0.03f);
				else if (e1 < 0.36f) Setzen(KrautA + (int)(b * 4.999f), u, d, m::min((0.22f + 0.2f * g1) * fern, eng), 0.2f, 0.03f);
				else Setzen(GrasA + (int)(b * 7.999f), u, d, m::min((0.26f + 0.38f * g1 * g1) * fern, eng), 0.3f, 0.03f);
			}
			// Im Erdabbruch stecken Steinchen, oben hängen feine Wurzeln heraus. Gleich neben dem Becken noch keine: Dort liegt Glas davor
			for (int k = 0; k < (ecke ? 0 : 240); k++)
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), g1 = z.Next(), w1 = z.Next(), ton = z.Next();
				const bool wurzel = k % 5 == 0;
				u = (k & 1) ? 1.0f : 0.0f;
				d = 0.8f + (Weit - 8.0f) * a * (0.45f + 0.55f * a);
				const float oben = f.Hoehe(s, u, d), t = wurzel ? 0.02f + 0.06f * c1 : 0.03f + 0.93f * c1;
				const float2 p = f.Punkt(s, u, d), innen = f.Punkt(s, u > 0.5f ? 0.99f : 0.01f, d) - p;
				const float2 aus = innen * (-1.0f / m::max(m::length(innen), 1e-4f));
				const float y = m::lerp(oben, boden, t), gross = wurzel ? 0.35f + 0.55f * g1 : 0.10f + 0.55f * g1 * g1 * g1 * (1.0f + d / 30.0f);
				const float vor = Wulst(s, u, d, y, t) - (wurzel ? 0.0f : 0.10f * gross);
				Inst i;
				i.mesh = wurzel ? ZweigC : SplittA + (int)(b * 4.999f);
				i.pos = float3(p.x + aus.x * vor, y, p.y + aus.y * vor);
				i.up = m::normalize(float3(aus.x, 0.5f * (b - 0.5f), aus.y));
				i.yaw = w1 * 2.0f * Pi; i.scale = gross; i.tint = ton; i.height = 1000.0f; i.column = -1;
				o.inst.push_back(i);
			}
			// Ufergeröll am Bach: wenige große, viele kleine, dicht an der Wasserlinie und am Ende, wo er zwischen Steinen versickert
			for (int k = 0, n = s == UmlandVorn && !f.bach.lauf.empty() ? 5200 : 0; k < n; k++)
			{
				Zufall zb{ 4711u + 2654435761u * (uint32_t)(k + 1) };
				zb.Next();
				const float a = zb.Next(), b = zb.Next(), c1 = zb.Next(), g1 = zb.Next(), t1 = zb.Next(), w1 = zb.Next();
				const Auslauf::Stelle& st = f.bach.lauf[(size_t)(a * (float)(f.bach.lauf.size() - 1))];
				const float ende = m::saturate((st.weg / f.bach.lauf.back().weg - 0.70f) / 0.25f);
				const float2 p = st.p + float2(std::cos(2.0f * Pi * b), std::sin(2.0f * Pi * b)) * (st.halb * 0.7f + (1.3f + 0.7f * ende) * c1);
				Auslauf::Stelle nah; float ufer; float2 fluss;
				if (p.y > f.z0 - 0.03f - 0.5f * (0.07f + 0.7f * (k < 300 ? 1.0f : 0.2f)) || !f.bach.Nah(p, 2.0f, nah, ufer, fluss)) continue;
				const float nest = m::saturate(0.5f + 1.1f * AntSim::noise::cnoise(p * 0.9f + 51.0f));
				if (ufer < -0.22f - 0.6f * ende - 0.8f * m::saturate(1.9f - nah.weg) || t1 > (nah.weg < 1.9f ? 1.6f : nest) * (ufer < 0.0f ? 0.6f + 0.4f * ende : m::exp(-ufer / 0.38f))) continue;
				const float gross = k < 300 ? 0.36f + 0.42f * g1 * g1 : k < 1700 ? 0.17f + 0.18f * g1 : 0.07f + 0.10f * g1;
				if (k < 300 && !Frei(p, 0.4f * gross)) continue;
				if (k < 300) belegt.push_back({ p, 0.35f * gross });
				Inst i;
				i.mesh = w1 < 0.18f ? KiesA : w1 < 0.6f ? KiesB : KiesC;
				i.pos = float3(p.x, f.Hoehe(s, (p.x - f.x0) / (f.x1 - f.x0), f.z0 - p.y) - gross * 0.015f, p.y);
				i.up = m::normalize(float3(0.7f * (g1 - 0.5f), 1.0f, 0.7f * (c1 - 0.5f)));
				i.yaw = 17.0f * t1 + 2.0f * Pi * w1; i.scale = gross; i.height = 1000.0f; i.column = -1;
				i.tint = 0.12f + 0.75f * zb.Next() + (ufer < 0.34f + 0.16f * AntSim::noise::cnoise(p * 2.1f) ? 1.0f : 0.0f); // am Wasser nass
				o.inst.push_back(i);
			}
			for (int k = 0, n = Anzahl(26000, 0.4f, Weit - 6.0f); k < n; k++) // Laub, Steinchen und Reisig
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next();
				if (!Ort(0.4f, Weit - 6.0f, 0.4f)) continue;
				const float fern = 1.0f + ab / 24.0f;
				if (c1 * fern * fern > 0.42f + 0.38f * Weich(2.0f, 14.0f, ab)) continue;
				const float gross = fern * (0.30f + 0.60f * b);
				if (ab < 0.6f * gross || !Frei(f.Punkt(s, u, d), 0.0f)) continue;
				if (a < 0.80f) Setzen(LaubA + (int)(z.Next() * 3.999f), u, d, gross, 0.12f, 0.0f);
				else if (a < 0.90f) Setzen(SplittA + (int)(z.Next() * 4.999f), u, d, 0.6f * gross, 0.4f, 0.08f);
				else Setzen(ZweigC, u, d, 0.8f * gross, 0.05f, 0.05f);
			}
		}
	}
}
