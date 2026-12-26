#include "Erdwand.h"
#include "UmlandForm.h"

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

		/// Höhe des Scans (cm über der tiefsten Stelle); x läuft um, t = Tiefe unter der Oberfläche
		float ScanHoehe(float x, float t)
		{
			x = x * 10.0f - 0.5f; t = m::clamp(t * 10.0f - 0.5f, 0.0f, (float)(Tiefe - 1) - 0.01f);
			const float fx = std::floor(x), fy = std::floor(t), a = x - fx, b = t - fy;
			const int i = (((int)fx % Breite) + Breite) % Breite, i1 = (i + 1) % Breite, j = (int)fy * Breite, j1 = m::min((int)fy + 1, Tiefe - 1) * Breite;
			const float v = m::lerp(m::lerp((float)Karte[j + i], (float)Karte[j + i1], a), m::lerp((float)Karte[j1 + i], (float)Karte[j1 + i1], a), b);
			return v * (Hub / 255.0f);
		}

		/// Wie weit die Wand vorsteht (cm). Oben rundet sie sich zur Fläche hin ab, unten rutscht sie etwas vor
		float Vor(float x, float t)
		{
			const float unten = Weich(26.0f, 46.0f, t);
			return Flach + m::max(0.0f, ScanHoehe(x, t) - 0.30f) * Weich(-0.12f, 0.45f, t) + 2.2f * unten * unten;
		}

		/// Zeilen der Wand, Tiefe unter der Oberfläche als Anteil: oben alle 1,5 mm, unter dem Becken gröber
		std::vector<float> Zeilen(float gesamt)
		{
			std::vector<float> r;
			for (float t = 0.0f; t < gesamt; t += t < 0.6f ? 0.1f : t < 23.0f ? 0.15f : 0.32f) r.push_back(t);
			r.push_back(gesamt);
			return r;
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
			const float versatz = 17.0f * (float)seite;
			std::vector<unsigned char> da(sp.size() * (size_t)nz, 1);
			for (size_t i = 0; i < sp.size(); i++)
			{
				const Spalte& q = sp[i];
				const float x = q.x + versatz;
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
				}
			}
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
			std::vector<float> weit;
			for (float d = 0.0f; d < Weit; d += 0.15f + 0.004f * d) weit.push_back(d);
			weit.push_back(Weit);
			for (float d : weit)
			{
				Spalte q;
				q.p = f.Punkt(e.feld, e.u, d);
				const float2 innen = f.Punkt(e.feld, e.u > 0.5f ? 0.99f : 0.01f, d) - q.p;
				q.aus = innen * (-1.0f / m::max(m::length(innen), 1e-4f));
				q.x = k ? lang + d : -d;
				q.oben = f.Hoehe(e.feld, e.u, d);
				sp.push_back(q);
			}
			if (!k) std::vector<Spalte>(sp.rbegin(), sp.rend()).swap(sp);
			Netz(sp, boden, seite, out, [](size_t, float, float&) { return true; });
		}
	}

	bool BuildWandBecken(const AntSim::SimWorld& w, const AntSim::CutInfo& cut, float boden, int seite, unsigned long long& stand, WandNetz& out)
	{
		const Form f(w);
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
				if (fest[(size_t)(i + nu * y)] || g.origin.y + c * ((float)y + 1.5f) > glatt[(size_t)i]) continue;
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
		Netz(sp, boden, seite, out, [&](size_t i, float y, float& nah)
		{
			const float z = m::clamp((float)i / (float)fein * (float)nu - 0.5f, 0.0f, (float)nu - 1.001f), h = (y - g.origin.y) / c - 0.5f;
			if (h < 0.0f) return true;                                // unter dem Becken
			const int a = (int)z, b = m::min((int)h, ny - 2);
			auto W = [&](int k, int l) { return weg[(size_t)(m::min(a + k, nu - 1) + nu * (b + l))]; };
			const float s = z - (float)a, t = m::min(h - (float)b, 1.0f);
			const float v = m::lerp(m::lerp(W(0, 0), W(1, 0), s), m::lerp(W(0, 1), W(1, 1), s), t);
			nah = Weich(0.6f, 4.5f, v);
			return v > 0.45f;
		});
		return true;
	}
}
