#include "Umland.h"
#include "UmlandForm.h"

namespace Deko
{
	using AntSim::float2;
	using AntSim::float3;
	namespace m = AntSim::math;
	using namespace Land;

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
		struct Platz { float2 p; float r; };
		std::vector<Platz> belegt;                                        // Große Teile aller Felder: Nachbarn stecken nicht ineinander
		for (int s = 0; s < UmlandFelder; s++)
		{
			UmlandFeld& o = out[s];
			o.pos.clear(); o.normal.clear(); o.tri.clear(); o.inst.clear(); o.nass.clear(); o.bach = Bach();
			const bool ecke = s >= UmlandSeiten;
			if (ecke && f.r > 0.0f) continue;                             // rundes Glas: vier Viertelringe ohne Ecken
			const float lang = m::length(f.Punkt(s, 0.45f, 6.0f) - f.Punkt(s, 0.55f, 6.0f)) * 10.0f;
			// Am Bach feiner, sonst fehlt weiter draußen das Bett (1,3 cm breit) und der Boden deckt das Wasser zu.
			// Alle groben Reihen bleiben dabei, und die Ränder folgen ihnen: So passt die Naht zu den Eckfeldern
			const bool amBach = s == UmlandVorn && !f.bach.lauf.empty();
			std::vector<float> reihen;
			std::vector<int> grob;                                        // zu jeder Reihe die grobe davor
			for (size_t j = 0; j < reihe.size(); j++)
			{
				const int teile = amBach && j + 1 < reihe.size() ? m::max(1, (int)std::ceil((reihe[j + 1] - reihe[j]) / 0.3f)) : 1;
				for (int k = 0; k < teile; k++)
				{
					reihen.push_back(k == 0 ? reihe[j] : m::lerp(reihe[j], reihe[j + 1], (float)k / (float)teile));
					grob.push_back((int)j);
				}
			}
			const int nd = (int)reihen.size();
			const int nu = ecke ? nd - 1 : m::max(24, (int)(lang / (amBach ? 0.3f : 0.55f)));
			auto Dazu = [&](float3 p, float3 n) { o.pos.push_back(p); o.normal.push_back(n); return (int)o.pos.size() - 1; };
			for (int j = 0; j < nd; j++)
				for (int i = 0; i <= nu; i++)
				{
					const float u = ecke ? reihe[(size_t)i] / Weit : (float)i / (float)nu, d = reihen[(size_t)j], e = 0.3f; // Ecken: gleiche Reihen wie die Nachbarn
					const float2 p = f.Punkt(s, u, d);
					const float du = e / m::max(lang, 1.0f);
					const float2 pu = f.Punkt(s, u + du, d) - f.Punkt(s, u - du, d), pd = f.Punkt(s, u, d + e) - f.Punkt(s, u, d - e);
					const float3 a(pu.x, f.Hoehe(s, u + du, d) - f.Hoehe(s, u - du, d), pu.y), b(pd.x, f.Hoehe(s, u, d + e) - f.Hoehe(s, u, d - e), pd.y);
					float3 n = m::normalize(m::cross(a, b));
					if (n.y < 0.0f) n = n * -1.0f;
					// Erste Reihe greift 1,5 mm unter die Erde im Becken, sonst sieht man von oben in einen dunklen Spalt
					const bool unter = j == 0 && !ecke;
					const float2 pi = unter ? f.Punkt(s, u, -0.15f) : p;
					float hoch = f.Hoehe(s, u, d);
					if (amBach && (i == 0 || i == nu) && d > reihe[(size_t)grob[(size_t)j]])
					{
						const float d0 = reihe[(size_t)grob[(size_t)j]], d1 = reihe[(size_t)grob[(size_t)j] + 1];
						hoch = m::lerp(f.Hoehe(s, u, d0), f.Hoehe(s, u, d1), (d - d0) / (d1 - d0));
					}
					Dazu(float3(pi.x, hoch - (unter ? 0.08f : 0.0f), pi.y), n);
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
			// ---- Bewuchs. Weiter außen größer und lockerer, dort sieht man ihn nur noch schräg und unscharf
			Zufall z{ 90001u + 7717u * (uint32_t)s };
			auto Frei = [&](float2 p, float r)
			{
				for (const Platz& b : belegt) { const float2 q = b.p - p; if (q.x * q.x + q.y * q.y < (b.r + r) * (b.r + r)) return false; }
				return true;
			};
			/// Weg vom Bach im Becken bis hierher (cm)
			auto Uferweit = [&](float2 p)
			{
				const int cx = m::clamp((int)((p.x - f.g.origin.x) / f.g.cell), 0, f.g.WallHi(0) - 1), cz = m::clamp((int)((p.y - f.g.origin.z) / f.g.cell), 0, f.g.size.z - 1);
				return f.Abstand(p) + m::max(0.0f, w.Habitat.StreamEdge[cx + f.g.size.x * cz]) * f.g.cell;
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
				// Der Bach im Becken und davor bleibt offen: nichts hängt breit darüber. Wo er draußen versickert, darf Laub liegen
				if (const float weit = (mesh >= FalllaubA && mesh <= StreuH ? 1.25f : 0.85f) * Ausladung(mesh) * gross; weit > 0.0f && !f.bach.lauf.empty())
				{
					Auslauf::Stelle st; float ufer; float2 fluss;
					if (f.bach.Nah(p, weit, st, ufer, fluss) && !(st.weg > 0.92f * f.bach.lauf.back().weg && mesh >= FalllaubA && mesh <= StreuH)) return;
					if (Uferweit(p) < weit) return;
				}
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
			// Der Bach fließt vorn aus dem Becken in die Landschaft (BachForm.cpp): sein Lauf bleibt frei
			auto BachFrei = [&](float2 p, float r)
			{
				Auslauf::Stelle st; float ufer; float2 fluss;
				return !f.bach.Nah(p, 0.3f + 0.5f * r, st, ufer, fluss);
			};
			static const int Brocken[] = { FelsG, FelsH, FelsI, FelsJ, FelsK, FelsL };
			// Maßstab: Es sind 20 cm echter Waldrand. Halme sind länger als das halbe Becken, Farne reichen über den Bildrand, ein Blatt ist
			// sechs Ameisen lang. Kein fertiges Bäumchen, keine Blüte: Die machten aus der Landschaft ein Modell.
			// Alles wächst in Beständen. Vier Karten sagen, was wo wächst; sie gelten auch im Becken (Bestand in DekoLayout.h)
			auto Frei2 = [&](float2 p, float r) { return Frei(p, r) && BachFrei(p, r); };
			// Teile mit Halbmesser r bleiben so weit vom Ende, dass nichts als Blech über die Erdwand hinausragt
			for (int k = 0, n = Anzahl(34, 6.0f, Weit - 6.0f); k < n; k++) // große Felsen
			{
				const float a = z.Next(), b = z.Next();
				const int mesh = Brocken[(int)(b * 2.999f)];
				const float gross = 1.3f + 1.9f * a * a, rf = Radius(mesh) * gross;
				if (!Ort(6.0f, Weit - 6.0f, rf + 0.4f) || ab < rf + 2.0f) continue;
				const float2 p = f.Punkt(s, u, d);
				if (!Frei2(p, 0.9f * rf)) continue;
				belegt.push_back({ p, 0.75f * rf });
				Setzen(mesh, u, d, gross, 0.15f, 0.34f);
			}
			for (int k = 0, n = Anzahl(9, 9.0f, Weit - 12.0f); k < n; k++) // umgefallene Stämme
			{
				const float gross = 1.8f + 1.4f * z.Next(), rf = Radius(Stamm) * gross;
				if (!Ort(9.0f, Weit - 12.0f, rf) || ab < rf + 1.0f || !Frei2(f.Punkt(s, u, d), 0.65f * rf)) continue;
				belegt.push_back({ f.Punkt(s, u, d), 0.5f * rf });
				Setzen(Stamm, u, d, gross, 0.08f, 0.18f);
			}
			for (int k = 0, n = Anzahl(70, 1.5f, Weit - 6.0f); k < n; k++) // kleine Steine, tief in der Erde
			{
				const float a = z.Next(), b = z.Next();
				const int mesh = Brocken[2 + (int)(b * 3.999f)];
				const float gross = 0.35f + 0.9f * a * a, rf = Radius(mesh) * gross;
				if (!Ort(1.5f, Weit - 6.0f, rf + 0.2f) || ab < rf + 0.4f) continue;
				const float2 p = f.Punkt(s, u, d);
				if (!Frei2(p, 0.9f * rf)) continue;
				belegt.push_back({ p, 0.7f * rf });
				Setzen(mesh, u, d, gross, 0.25f, 0.42f);
			}
			// Ufergeröll am Bach: wenige große, viele kleine, dicht an der Wasserlinie. Ab 9 cm Entfernung lockerer und ohne die feinsten
			size_t nahe = 0;
			while (nahe + 1 < f.bach.lauf.size() && f.bach.lauf[nahe].weg < 9.0f) nahe++;
			for (int k = 0, n = s == UmlandVorn && !f.bach.lauf.empty() ? 11200 : 0; k < n; k++)
			{
				Zufall zb{ 4711u + 2654435761u * (uint32_t)(k + 1) };
				zb.Next();
				const float a = zb.Next(), b = zb.Next(), c1 = zb.Next(), g1 = zb.Next(), t1 = zb.Next(), w1 = zb.Next();
				const Auslauf::Stelle& st = f.bach.lauf[k < 5200 ? (size_t)(a * (float)nahe) : nahe + (size_t)(a * (float)(f.bach.lauf.size() - 1 - nahe))];
				const bool fern = k >= 5200;
				const float2 p = st.p + float2(std::cos(2.0f * Pi * b), std::sin(2.0f * Pi * b)) * (st.halb * 0.7f + 1.3f * c1);
				Auslauf::Stelle nah; float ufer; float2 fluss;
				if (p.y > f.z0 - 0.03f - 0.5f * (0.07f + 0.7f * (k < 300 ? 1.0f : 0.2f)) || p.y < f.z0 - Weit + 1.0f || !f.bach.Nah(p, 2.0f, nah, ufer, fluss)) continue;
				const float nest = m::saturate(0.22f + 1.7f * AntSim::noise::cnoise(p * 0.8f + 51.0f));
				if (ufer < (k % 9 == 0 ? -0.8f : -0.22f) || t1 > nest * (ufer < 0.0f ? 0.6f : m::exp(-ufer / 0.38f))) continue;
				const bool block = k < 300 || (fern && k % 24 == 0);
				const float gross = block ? 0.36f + 0.42f * g1 * g1 : fern ? 0.16f + 0.20f * g1 : k < 1700 ? 0.17f + 0.18f * g1 : 0.07f + 0.10f * g1;
				if (block && !Frei(p, 0.4f * gross)) continue;
				if (block) belegt.push_back({ p, 0.35f * gross });
				Inst i;
				i.mesh = w1 < 0.18f ? KiesA : w1 < 0.6f ? KiesB : KiesC;
				i.pos = float3(p.x, f.Hoehe(s, (p.x - f.x0) / (f.x1 - f.x0), f.z0 - p.y) - gross * (0.03f + 0.20f * w1), p.y);
				i.up = m::normalize(float3(0.7f * (g1 - 0.5f), 1.0f, 0.7f * (c1 - 0.5f)));
				i.yaw = 17.0f * t1 + 2.0f * Pi * w1; i.scale = gross; i.height = 1000.0f; i.column = -1;
				i.tint = 0.12f + 0.75f * zb.Next() + (ufer < 0.34f + 0.16f * AntSim::noise::cnoise(p * 2.1f) ? 1.0f : 0.0f); // am Wasser nass
				o.inst.push_back(i);
			}
			auto Ende = [&]() { return ecke ? 99.0f : m::min(u, 1.0f - u) * (f.r > 0.0f ? 0.5f * Pi * (f.r + d) : lang); };
			// Laubstreu deckt den Boden, dort wo kein Moos wächst: erst das dunkle Eichenlaub, darauf Flecken mit großen Blättern
			for (int k = 0, n = Anzahl(1500, 0.3f, Weit - 2.0f); k < n; k++)
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next();
				if (!Ort(0.3f, Weit - 2.0f, 0.3f)) continue;
				const float2 p = f.Punkt(s, u, d);
				if (c1 > 0.45f + 0.75f * Bestand::Laub(p)) continue;
				// Am Becken und an den Enden kleiner, dann reicht die Streu bis an die Kante
				float gross = 0.80f + 0.95f * a * a;
				gross = m::min(gross, m::min((ab + 3.1f) / 3.8f, (Ende() + 0.5f) / 3.8f));
				if (gross < 0.28f || !Frei2(p, 0.4f * gross)) continue;
				Setzen(b < 0.62f ? StreuA + 4 + (int)(b / 0.62f * 3.999f) : StreuA + (int)((b - 0.62f) / 0.38f * 3.999f), u, d, gross, 0.05f, 0.05f);
			}
			for (int k = 0, n = Anzahl(2600, 0.2f, Weit - 5.0f); k < n; k++) // einzelne Blätter obenauf
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next();
				if (!Ort(0.2f, Weit - 5.0f, 0.1f)) continue;
				const float2 p = f.Punkt(s, u, d);
				const float gross = 0.42f + 0.68f * a * a, luft = 0.12f + 0.45f * Bestand::Laub(p) * z.Next();
				if (c1 > 0.25f + 0.9f * Bestand::Laub(p) || ab < 0.25f * gross || !BachFrei(p, 0.4f) || !Frei(p, 0.0f)) continue;
				Setzen(FalllaubA + (int)(b * 15.999f), u, d, gross, 0.45f, -luft / gross);
			}
			for (int k = 0, n = Anzahl(420, 0.6f, Weit - 5.0f); k < n; k++) // Reisig und Äste
			{
				const float a = z.Next(), b = z.Next();
				if (!Ort(0.6f, Weit - 5.0f, 1.6f)) continue;
				const bool dick = b < 0.10f && ab > 7.0f;
				const float gross = dick ? 1.2f + 1.6f * a : 0.7f + 2.1f * a * a;
				if (ab < 0.9f * gross || !Frei2(f.Punkt(s, u, d), dick ? 1.0f : 0.2f)) continue;
				Setzen(dick ? AstA + (int)(z.Next() * 1.999f) : ZweigA + (int)(z.Next() * 4.999f), u, d, gross, 0.14f, dick ? 0.06f : -0.10f);
			}
			for (int k = 0, nah = Anzahl(3000, 0.1f, 3.5f), n = nah + Anzahl(8000, 0.2f, Weit - 3.0f); k < n; k++) // Moos: dichte Matten, am Rand einzelne kleine Polster
			{
				const float b = z.Next(), c1 = z.Next(), g1 = z.Next();
				if (!(k < nah ? Ort(0.1f, 3.5f, 0.2f) : Ort(0.2f, Weit - 3.0f, 0.2f))) continue;
				const float2 p = f.Punkt(s, u, d);
				// Das Moos am Bach hört nicht am Beckenrand auf
				const float feucht = f.bach.lauf.empty() ? 0.0f : m::saturate(1.0f - Uferweit(p) / 3.2f + 0.55f * AntSim::noise::cnoise(p * 0.9f + 29.0f));
				const float dicht = m::max(k < nah ? 0.0f : Bestand::Moos(p), feucht);
				if (c1 > dicht * (1.25f - 0.4f * Weich(18.0f, Weit, ab))) continue;
				const float gross = m::min((0.45f + 0.55f * g1) * (0.55f + 0.65f * dicht) * (1.0f + ab / 40.0f), (ab + 0.4f) / 0.8f);
				if (gross < 0.2f || !Frei2(p, 0.1f)) continue;
				Setzen(MoosA + (int)(b * 3.999f), u, d, gross, 0.16f, 0.05f);
			}
			for (int k = 0, n = Anzahl(170, 2.2f, Weit - 3.0f); k < n; k++) // Farn, überhängend
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next();
				if (!Ort(2.2f, Weit - 3.0f, 1.5f)) continue;
				const float2 p = f.Punkt(s, u, d);
				if (c1 > 0.10f + 1.3f * Bestand::Farn(p) * Weich(0.0f, 6.0f, ab)) continue;
				const float gross = (1.4f + 1.9f * a) * (0.62f + 0.38f * Weich(2.0f, 14.0f, ab));
				if (!Frei2(p, 0.7f)) continue;
				belegt.push_back({ p, 0.45f });
				Setzen(WedelA + (int)(b * 2.999f), u, d, gross, 0.22f, 0.02f);
			}
			for (int k = 0, n = Anzahl(11000, 0.3f, Weit - 2.0f); k < n; k++) // Gras in Horsten und Streifen
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), g1 = z.Next();
				if (!Ort(0.3f, Weit - 2.0f, 0.15f)) continue;
				const float2 p = f.Punkt(s, u, d);
				const float dicht = Bestand::Gras(p);
				if (c1 > dicht) continue;
				const bool halm = a < 0.30f && ab > 1.2f;
				const float hoch = 0.62f + 0.38f * Weich(1.0f, 9.0f, ab);      // zum Becken hin niedriger, dort soll man hineinsehen
				const float gross = halm ? hoch * (1.3f + 1.5f * g1) : hoch * (1.6f + 1.9f * g1) * (0.7f + 0.4f * dicht);
				if (!Frei2(p, halm ? 0.8f : 0.25f)) continue;
				Setzen(halm ? HalmA + (int)(b * 4.999f) : GrasA + (int)(b * 7.999f), u, d, gross, 0.26f, 0.03f);
			}
			// Mittelgrund: Weit hinten stehen hohe Farne und Horste in Gruppen. Von scharfem Gras sprang der Blick sonst direkt auf das Waldfoto
			for (int k = 0, n = Anzahl(420, 27.0f, Weit - 2.0f); k < n; k++)
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next();
				if (!Ort(27.0f, Weit - 2.0f, 3.0f)) continue;
				const float2 p = f.Punkt(s, u, d);
				if (c1 > m::saturate(0.32f + 1.3f * AntSim::noise::cnoise(p * 0.075f + 83.0f)) || !Frei2(p, 0.5f)) continue;
				const float fern = Weich(26.0f, Weit, ab);
				if (a < 0.45f) Setzen(WedelA + (int)(b * 2.999f), u, d, 2.6f + 2.2f * fern * (0.5f + a), 0.18f, 0.02f);
				else Setzen(b < 0.35f ? HalmA + (int)(b / 0.35f * 4.999f) : GrasA + (int)((b - 0.35f) / 0.65f * 7.999f), u, d, 3.2f + 2.6f * fern * a, 0.20f, 0.03f);
			}
			for (int k = 0, n = Anzahl(1500, 0.4f, Weit - 4.0f); k < n; k++) // niedrige Kräuter zwischen Laub und Moos
			{
				const float a = z.Next(), b = z.Next(), c1 = z.Next();
				if (!Ort(0.4f, Weit - 4.0f, 0.3f)) continue;
				const float2 p = f.Punkt(s, u, d);
				if (c1 > Bestand::Kraut(p) || !Frei2(p, 0.4f)) continue;
				Setzen(KrautA + (int)(b * 4.999f), u, d, m::min(0.8f + 1.0f * a, (ab + 0.6f) / 0.9f), 0.2f, 0.03f);
			}
			// Wo weder Laub noch Moos liegt: Nadeln, Rinde, Blattstücke und Steinchen, sonst bleibt glatte Erde stehen (vor allem nah am Becken)
			// Am Becken so dicht wie darin, sonst zeichnet sich sein Rand als Linie ab
			for (int k = 0, nah = Anzahl(9000, 0.15f, 3.5f), n = nah + Anzahl(5000, 0.2f, 22.0f); k < n; k++)
			{
				const float bis = k < nah ? 3.5f : 22.0f;
				const float a = z.Next(), b = z.Next(), c1 = z.Next(), g1 = z.Next();
				if (!Ort(0.15f, bis, 0.3f)) continue;
				if (k < nah && k % 5 < 2) // lose Krümel
				{
					if (BachFrei(f.Punkt(s, u, d), 0.0f) && c1 > 0.7f * Weich(1.0f, 3.5f, ab)) Setzen(KrumeA + (int)(b * 1.999f), u, d, 0.05f + 0.045f * g1 + 0.13f * a * a * a * a * a * a, 0.4f, 0.03f);
					continue;
				}
				const float2 p = f.Punkt(s, u, d);
				const float haufen = m::saturate(0.55f + 1.2f * AntSim::noise::cnoise(p * 0.75f + 17.0f));
				if (c1 > (m::saturate(1.15f - Bestand::Laub(p) - Bestand::Moos(p)) * 0.95f + 0.05f) * haufen || !Frei2(p, 0.05f)) continue;
				if (a < 0.42f) { if (ab > 0.7f) Setzen(NadelA + (int)(b * 1.999f), u, d, 0.6f + 0.6f * g1, 0.10f, 0.0f); }
				else if (a < 0.80f) Setzen(RindenkruemelA + (int)(b * 1.999f), u, d, 0.10f + 0.50f * g1 * g1, 0.25f, 0.03f);
				else if (a < 0.90f) Setzen(SplittA + (int)(b * 4.999f), u, d, 0.07f + 0.25f * g1 * g1 * g1, 0.35f, 0.08f);
				else if (ab > 1.2f) Setzen(StreuA + 4 + (int)(b * 3.999f), u, d, 0.28f + 0.16f * g1, 0.05f, 0.05f);
			}
			// Humus zwischen dem Laub: gleicher Krümelboden wie im Becken
			for (int k = 0, n = Anzahl(3600, 0.3f, 14.0f); k < n; k++)
			{
				const float b = z.Next();
				if (!Ort(0.3f, 14.0f, 0.4f)) continue;
				if (ab < 0.4f || !Frei(f.Punkt(s, u, d), 0.2f)) continue;
				Setzen(TeppichA + (int)(b * 2.999f), u, d, 0.9f + 0.05f * ab, 0.0f, 0.004f);
			}
			// Übrig blieben glatte kahle Flecken von 1 bis 4 cm (PC-Runde 27). Was schon liegt, wird in ein Raster eingetragen, die Lücken
			// bekommen echte Krümelhäufchen und feine Streu. So wächst die Zahl der Teile nur dort, wo man Erde sieht
			{
				constexpr float Feld = 0.45f, Rand = 27.0f;
				const float gx = f.x0 - Rand, gy = f.z0 - Rand;
				const int nx = (int)((f.x1 - f.x0 + 2.0f * Rand) / Feld) + 1, ny = (int)((f.z1 - f.z0 + 2.0f * Rand) / Feld) + 1;
				std::vector<unsigned char> voll((size_t)nx * (size_t)ny, 0);
				auto Decke = [&](float2 p, float r)
				{
					for (int j = m::max(0, (int)((p.y - r - gy) / Feld)); j <= m::min(ny - 1, (int)((p.y + r - gy) / Feld)); j++)
						for (int i = m::max(0, (int)((p.x - r - gx) / Feld)); i <= m::min(nx - 1, (int)((p.x + r - gx) / Feld)); i++)
						{
							const float2 q(gx + ((float)i + 0.5f) * Feld - p.x, gy + ((float)j + 0.5f) * Feld - p.y);
							if (q.x * q.x + q.y * q.y <= r * r) voll[(size_t)(i + nx * j)] = 1;
						}
				};
				for (const Inst& i : o.inst)
				{
					// deckender Halbmesser bei Größe 1: Laub und Moos ganz, Gras nur am Fuß
					const float r = i.mesh >= StreuA && i.mesh <= StreuH ? 2.2f : i.mesh >= FalllaubA && i.mesh <= FalllaubP ? 0.9f : i.mesh >= MoosA && i.mesh <= MoosA + 3 ? 0.55f : i.mesh >= GrasA && i.mesh <= GrasH ? 0.16f : 0.0f;
					if (r > 0.0f) Decke(float2(i.pos.x, i.pos.z), r * i.scale);
				}
				for (const Platz& b : belegt) Decke(b.p, 0.5f * b.r);      // Felsen sind nicht rund: Dicht an ihrem Fuß blieb ein kahler Ring
				for (int k = 0, nah = Anzahl(16000, 0.12f, 7.0f), n = nah + Anzahl(20000, 7.0f, 25.0f); k < n; k++)
				{
					if (!(k < nah ? Ort(0.12f, 7.0f, 0.25f) : Ort(7.0f, 25.0f, 0.4f))) continue;
					const float a = z.Next(), b = z.Next(), g1 = z.Next();
					const float2 p = f.Punkt(s, u, d);
					const int i = (int)((p.x - gx) / Feld), j = (int)((p.y - gy) / Feld);
					if (i < 0 || j < 0 || i >= nx || j >= ny || voll[(size_t)(i + nx * j)] || !BachFrei(p, 0.1f)) continue;
					const float gross = (k < nah ? 0.62f : 0.95f) + 0.55f * g1;
					Decke(p, 0.36f * gross);
					Setzen(BroeselA + (int)(b * 2.999f), u, d, gross, 0.10f, 0.030f);
					if (a < 0.30f) Setzen(RindenkruemelA + (int)(b * 1.999f), u, d, 0.25f + 0.45f * g1, 0.25f, -0.03f);
					else if (a < 0.48f && ab > 1.0f) Setzen(NadelA + (int)(b * 1.999f), u, d, 0.6f + 0.6f * g1, 0.10f, -0.05f);
					else if (a < 0.58f && ab > 1.0f) Setzen(FalllaubA + (int)(b * 15.999f), u, d, 0.24f + 0.24f * g1, 0.35f, -0.15f);
				}
			}
			Flechten(o.inst);
		}
	}
}
