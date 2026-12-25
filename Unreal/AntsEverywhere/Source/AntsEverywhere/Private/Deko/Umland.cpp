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
		constexpr float Spalt = 0.03f;  // fängt gleich hinter der Innenseite der Scheibe an, sonst bliebe ein dunkler Streifen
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
				for (int s = 0; s < UmlandFelder; s++) for (int i = 0; i < 16; i++) { const float2 p = Punkt(s, ((float)i + 0.5f) / 16.0f, 0.0f); sum += Rand(p); }
				mitte = sum / (16.0f * (float)UmlandFelder);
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
					static const float Von[UmlandFelder] = { 0.75f, -0.25f, 0.25f, 1.25f }; // Winkel / Pi: x = cos, z = sin
					const float w = (Von[seite] + 0.5f * u) * Pi;
					return c + float2(std::cos(w), std::sin(w)) * (r + d);
				}
				switch (seite)
				{
				case UmlandLinks: return float2(x0 - d, m::lerp(z1 + d, z0 - d, u));
				case UmlandRechts: return float2(x1 + d, m::lerp(z0 - d, z1 + d, u));
				case UmlandHinten: return float2(m::lerp(x1 + d, x0 - d, u), z1 + d);
				default: return float2(m::lerp(x0 - d, x1 + d, u), z0 - d);
				}
			}
			float Hoehe(int seite, float u, float d) const
			{
				const float2 p = Punkt(seite, u, d);
				const float rand = Rand(Punkt(seite, r > 0.0f ? u : m::saturate(u), 0.0f));
				// Die Naht zum Nachbarfeld liegt bei u = 0 und 1: dort muss die Höhe nur vom Ort abhängen
				const float nah = r > 0.0f ? rand : Rand(float2(m::clamp(p.x, x0, x1), m::clamp(p.y, z0, z1)));
				const float huegel = 5.5f * Weich(9.0f, 34.0f, d) * (0.65f + 0.5f * AntSim::noise::cnoise(p * 0.045f + 7.0f));
				const float welle = 1.1f * AntSim::noise::cnoise(p * 0.13f) + 0.35f * AntSim::noise::cnoise(p * 0.41f + 31.0f);
				const float fern = mitte + huegel + welle * Weich(0.0f, 7.0f, d) - 5.0f * Weich(Weit - 9.0f, Weit, d);
				return m::lerp(nah, fern, Weich(0.0f, 6.0f, d)) + 0.05f * AntSim::noise::cnoise(p * 2.3f) * Weich(0.2f, 1.5f, d);
			}
		};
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

	void BuildUmland(const AntSim::SimWorld& w, float boden, UmlandFeld (&out)[UmlandFelder])
	{
		const Form f(w);
		// Reihen nach außen immer gröber
		std::vector<float> reihe;
		for (float d = Spalt; d < Weit; d += 0.22f + 0.045f * d) reihe.push_back(d);
		reihe.push_back(Weit);
		const int nd = (int)reihe.size();
		for (int s = 0; s < UmlandFelder; s++)
		{
			UmlandFeld& o = out[s];
			o.pos.clear(); o.normal.clear(); o.tri.clear(); o.inst.clear();
			const float lang = m::length(f.Punkt(s, 0.45f, 6.0f) - f.Punkt(s, 0.55f, 6.0f)) * 10.0f;
			const int nu = m::max(24, (int)(lang / 0.55f));
			auto Dazu = [&](float3 p, float3 n) { o.pos.push_back(p); o.normal.push_back(n); return (int)o.pos.size() - 1; };
			for (int j = 0; j < nd; j++)
				for (int i = 0; i <= nu; i++)
				{
					const float u = (float)i / (float)nu, d = reihe[(size_t)j], e = 0.3f;
					const float2 p = f.Punkt(s, u, d);
					const float du = e / m::max(lang, 1.0f);
					const float2 pu = f.Punkt(s, u + du, d) - f.Punkt(s, u - du, d), pd = f.Punkt(s, u, d + e) - f.Punkt(s, u, d - e);
					const float3 a(pu.x, f.Hoehe(s, u + du, d) - f.Hoehe(s, u - du, d), pu.y), b(pd.x, f.Hoehe(s, u, d + e) - f.Hoehe(s, u, d - e), pd.y);
					float3 n = m::normalize(m::cross(a, b));
					if (n.y < 0.0f) n = n * -1.0f;
					Dazu(float3(p.x, f.Hoehe(s, u, d), p.y), n);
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
			// Erdabbruch an den beiden Enden: nicht glatt geschnitten, mit Wülsten, unten etwas vorgerutscht
			for (int k = 0; k < 2; k++)
			{
				const float u = (float)k;
				const int stufen = 40, erste = (int)o.pos.size();
				for (int j = 0; j < nd; j++)
				{
					const float d = reihe[(size_t)j], oben = f.Hoehe(s, u, d);
					const float2 p = f.Punkt(s, u, d), innen = f.Punkt(s, k ? 0.99f : 0.01f, d) - p;
					const float2 aus = innen * (-1.0f / m::max(m::length(innen), 1e-4f));
					for (int i = 0; i <= stufen; i++)
					{
						const float t = (float)i / (float)stufen, y = m::lerp(oben, boden, t);
						const float frei = Weich(0.0f, 2.0f, d) * Weich(0.0f, 0.04f, t);  // an Kante und Scheibe bündig
						const float wulst = 0.55f * AntSim::noise::cnoise(float2(d * 0.55f + 13.0f * (float)s, y * 0.7f + 5.0f * u)) + 0.20f * AntSim::noise::cnoise(float2(d * 1.9f, y * 2.1f + 40.0f * u));
						const float2 q = p + aus * (frei * (wulst - 0.35f + 3.2f * t * t * t));
						Dazu(float3(q.x, y, q.y), float3(aus.x, 0.0f, aus.y));
					}
				}
				for (int j = 0; j < nd; j++)
					for (int i = 0; i <= stufen; i++)
					{
						auto Ort = [&](int jj, int ii) { return o.pos[(size_t)(erste + m::clamp(jj, 0, nd - 1) * (stufen + 1) + m::clamp(ii, 0, stufen))]; };
						float3& n = o.normal[(size_t)(erste + j * (stufen + 1) + i)];
						const float3 q = m::normalize(m::cross(Ort(j + 1, i) - Ort(j - 1, i), Ort(j, i + 1) - Ort(j, i - 1)));
						n = m::dot(q, n) < 0.0f ? q * -1.0f : q;
					}
				for (int j = 0; j + 1 < nd; j++)
					for (int i = 0; i < stufen; i++)
					{
						const int a = erste + j * (stufen + 1) + i, b = a + 1, c = a + stufen + 1, e = c + 1;
						const float3 nach = o.normal[(size_t)a];
						Dreieck(a, b, e, nach); Dreieck(a, e, c, nach);
					}
			}

			// ---- Bewuchs. Weiter außen größer und lockerer, dort sieht man ihn nur noch schräg und unscharf
			Zufall z{ 90001u + 7717u * (uint32_t)s };
			struct Platz { float2 p; float r; };
			std::vector<Platz> belegt;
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
				o.inst.push_back(i);
			};
			/// Zufälliger Ort im Feld, je Fläche gleich oft; false = zu nah am Rand des Feldes
			auto Ort = [&](float von, float bis, float rand, float& u, float& d)
			{
				const float g0 = lang - 12.0f, a = z.Next();             // Breite des Feldes etwa g0 + 2 d
				const float A = g0 * von + von * von, B = g0 * bis + bis * bis;
				d = 0.5f * (-g0 + std::sqrt(g0 * g0 + 4.0f * m::lerp(A, B, a)));
				u = z.Next();
				const float breit = g0 + 2.0f * d;
				return u * breit > rand && (1.0f - u) * breit > rand;
			};
			float u, d;
			static const int Brocken[] = { FelsG, FelsH, FelsI, FelsJ, FelsK, FelsL };
			for (int k = 0; k < 90; k++)                                  // Felsen, wenige große und Begleiter
			{
				const float a = z.Next(), b = z.Next();
				const bool dick = k < 14;
				const float gross = dick ? 1.1f + 1.7f * a : 0.55f + 0.7f * a;
				if (!Ort(dick ? 9.0f : 3.5f, Weit - 6.0f, 2.5f * gross, u, d)) continue;
				const float2 p = f.Punkt(s, u, d);
				if (!Frei(p, (dick ? 2.6f : 1.4f) * gross) || (int)belegt.size() > 34) continue;
				belegt.push_back({ p, 1.6f * gross });
				Setzen(Brocken[dick ? (int)(b * 2.999f) : 2 + (int)(b * 3.999f)], u, d, gross, 0.15f, 0.25f);
			}
			for (int k = 0; k < 4; k++)                                   // umgefallene Stämme
			{
				const float gross = 1.3f + 1.3f * z.Next();
				if (!Ort(8.0f, Weit - 12.0f, 4.0f * gross, u, d) || !Frei(f.Punkt(s, u, d), 2.4f * gross)) continue;
				belegt.push_back({ f.Punkt(s, u, d), 1.8f * gross });
				Setzen(Stamm, u, d, gross, 0.08f, 0.15f);
			}
			for (int k = 0; k < 70; k++)                                  // junge Kiefern und Tannen, außen dicht
			{
				const float a = z.Next(), b = z.Next();
				const float gross = 1.0f + 1.4f * a;
				if (!Ort(9.0f, Weit - 4.0f, 2.0f, u, d) || b * 40.0f > d || !Frei(f.Punkt(s, u, d), 1.1f * gross)) continue;
				belegt.push_back({ f.Punkt(s, u, d), 0.5f * gross });
				Setzen(KieferA + (int)(z.Next() * 2.999f), u, d, gross, 0.12f, 0.05f);
			}
			for (int k = 0; k < 7000; k++)                                // Gras, Farn, Kräuter, Moos in Flecken
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next();
				if (!Ort(0.5f, Weit - 2.0f, 0.8f, u, d)) continue;
				const float fern = 1.0f + d / 24.0f;
				if (c1 * fern * fern > 0.62f) continue;
				const float2 p = f.Punkt(s, u, d);
				const float fleck = AntSim::noise::cnoise(p * 0.21f + 60.0f) + 0.5f * AntSim::noise::cnoise(p * 0.55f);
				if (fleck < -0.42f + 0.012f * (20.0f - d)) continue;          // dazwischen offener Boden mit Laub
				int mesh; float gross = fern * (0.45f + 0.85f * z.Next()), raum;
				if (a < 0.44f) { mesh = GrasA + (int)(b * 7.999f); raum = 0.5f; }
				else if (a < 0.54f) { mesh = HalmA + (int)(b * 4.999f); raum = 0.8f; }
				else if (a < 0.70f) { mesh = WedelA + (int)(b * 2.999f); raum = 1.7f; gross *= 0.8f; }
				else if (a < 0.80f) { mesh = KrautA + (int)(b * 4.999f); raum = 0.8f; gross *= 0.8f; }
				else if (a < 0.96f) { mesh = MoosA + (int)(b * 3.999f); raum = 0.6f; gross *= 0.55f; }
				else if (a < 0.98f) { mesh = LoewenzahnA + (int)(b * 1.999f); raum = 0.8f; }
				else { mesh = ImmergruenA + (int)(b * 2.999f); raum = 0.8f; }
				if (d < raum * gross + Spalt) continue;                       // nicht durch die Scheibe
				if (!Frei(p, 0.15f * gross)) continue;
				Setzen(mesh, u, d, gross, 0.18f, 0.03f);
			}
			for (int k = 0; k < 420; k++)                                 // Krümelboden wie im Becken, nur nah an der Scheibe
			{
				const float b = z.Next();
				if (!Ort(1.5f, 13.0f, 0.6f, u, d)) continue;
				const float gross = 1.0f + 0.05f * d;
				if (d < 0.36f * gross + Spalt || !Frei(f.Punkt(s, u, d), 0.2f)) continue;
				Setzen(TeppichA + (int)(b * 2.999f), u, d, gross, 0.0f, 0.004f);
			}
			for (int k = 0; k < 6500; k++)                                // Laub, Steinchen und Reisig
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next();
				if (!Ort(0.4f, Weit - 6.0f, 0.4f, u, d)) continue;
				const float fern = 1.0f + d / 24.0f;
				if (c1 * fern * fern > 0.8f) continue;
				const float gross = fern * (0.35f + 0.65f * b);
				if (d < 0.6f * gross + Spalt || !Frei(f.Punkt(s, u, d), 0.0f)) continue;
				if (a < 0.80f) Setzen(LaubA + (int)(z.Next() * 3.999f), u, d, gross, 0.12f, 0.0f);
				else if (a < 0.90f) Setzen(SplittA + (int)(z.Next() * 4.999f), u, d, 0.6f * gross, 0.4f, 0.08f);
				else Setzen(ZweigC, u, d, 0.8f * gross, 0.05f, 0.05f);
			}
		}
	}
}
