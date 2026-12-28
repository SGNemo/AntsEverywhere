#include "BachForm.h"
#include "antsim/umath.h"
#include <cmath>

using AntSim::float2;
using AntSim::float3;
namespace m = AntSim::math;

namespace Deko
{
	namespace
	{
		/// Abstand zum Wasser zwischen den Säulen gemittelt (Säulenmitte = +0,5), in Zellen.
		float Edge(const AntSim::Habitat& h, float cx, float cz)
		{
			const AntSim::GridInfo& g = h.Grid;
			const int wide = g.WallHi(0);
			const float x = m::clamp(cx - 0.5f, 0.0f, (float)(wide - 1)), z = m::clamp(cz - 0.5f, 0.0f, (float)(g.size.z - 1));
			const int x0 = (int)x, z0 = (int)z, x1 = m::min(x0 + 1, wide - 1), z1 = m::min(z0 + 1, g.size.z - 1);
			const float tx = x - (float)x0, tz = z - (float)z0;
			auto E = [&](int a, int b) { return h.StreamEdge[a + g.size.x * b]; };
			return m::lerp(m::lerp(E(x0, z0), E(x1, z0), tx), m::lerp(E(x0, z1), E(x1, z1), tx), tz);
		}

		struct Spot { float level, half, depth, way, dist; float2 along; };
		/// Der Bach an der nächsten Stelle der Mitte, weich zwischen den Punkten.
		Spot Near(const AntSim::Habitat& h, float cx, float cz)
		{
			Spot s{};
			float best = 1e9f;
			const float2 p(cx - 0.5f, cz - 0.5f);
			for (size_t i = 0; i + 1 < h.Stream.size(); i++)
			{
				const AntSim::StreamPoint& a = h.Stream[i];
				const AntSim::StreamPoint& b = h.Stream[i + 1];
				const float2 from(a.pos.x, a.pos.z), ab = float2(b.pos.x, b.pos.z) - from;
				const float t = m::saturate(m::dot(p - from, ab) / m::max(1e-4f, m::dot(ab, ab)));
				const float d = m::length(p - from - ab * t);
				if (d >= best) continue;
				best = d;
				s.level = m::lerp(a.pos.y, b.pos.y, t); s.half = m::lerp(a.half, b.half, t); s.depth = m::lerp(a.depth, b.depth, t);
				s.way = m::lerp(a.way, b.way, t); s.dist = d; s.along = m::normalizesafe(ab, float2(0, -1));
			}
			return s;
		}
	}

	namespace
	{
		/// Dreiecke und Normalen aus dem Raster (id = Nummer der Ecke, -1 = kein Wasser)
		void Netz(const std::vector<int>& id, int nx, int nz, Bach& out)
		{
			for (int iz = 0; iz + 1 < nz; iz++)
				for (int ix = 0; ix + 1 < nx; ix++)
				{
					const int a = id[(size_t)(ix + nx * iz)], b = id[(size_t)(ix + 1 + nx * iz)], c = id[(size_t)(ix + nx * (iz + 1))], d = id[(size_t)(ix + 1 + nx * (iz + 1))];
					if (a < 0 || b < 0 || c < 0 || d < 0) continue;
					// Umlauf wie beim Sand: von oben sichtbar
					for (int k : { a, c, b, b, c, d }) out.tri.push_back(k);
				}
			for (size_t k = 0; k + 2 < out.tri.size(); k += 3)
			{
				const int a = out.tri[k], b = out.tri[k + 1], c = out.tri[k + 2];
				const float3 n = m::cross(out.pos[(size_t)b] - out.pos[(size_t)a], out.pos[(size_t)c] - out.pos[(size_t)a]);
				for (int v : { a, b, c }) out.normal[(size_t)v] = out.normal[(size_t)v] + n;
			}
			for (float3& n : out.normal) { n = m::normalizesafe(n, float3(0, 1, 0)); if (n.y < 0.0f) n = n * -1.0f; }
		}
	}

	bool BuildBach(const AntSim::SimWorld& w, Bach& out)
	{
		out = Bach();
		const AntSim::Habitat& h = w.Habitat;
		if (!h.On || !h.HasStream() || h.DecoBodies.empty()) return false;
		const AntSim::GridInfo& g = h.Grid;
		const float3 rock = h.DecoBodies.back().center; // die Felsstufe steht hinter der Deko
		out.fels = g.origin + rock * g.cell;
		out.fall = out.fels + float3(0.32f, 0.0f, -0.27f); // aus felsfall.py: Mitte am Fuß der Wasserhaut, Breite in BACH_HLSL

		constexpr float Step = 0.4f;   // Zellen
		constexpr float Under = 2.2f;  // so weit reicht das Wasser unter die Uferböschung
		float x0 = 1e9f, x1 = 0.0f, z0 = 1e9f, z1 = 0.0f;
		for (const AntSim::StreamPoint& p : h.Stream)
		{
			const float r = 1.25f * p.half + 4.0f;
			x0 = m::min(x0, p.pos.x - r); x1 = m::max(x1, p.pos.x + r); z0 = m::min(z0, p.pos.z - r); z1 = m::max(z1, p.pos.z + r);
		}
		x0 = m::max(x0, 0.05f); z0 = m::max(z0, 0.05f); x1 = m::min(x1, (float)g.WallHi(0) - 0.05f); z1 = m::min(z1, (float)g.size.z - 0.05f);
		const int nx = (int)((x1 - x0) / Step) + 1, nz = (int)((z1 - z0) / Step) + 1;
		std::vector<int> id((size_t)(nx * nz), -1);
		for (int iz = 0; iz < nz; iz++)
			for (int ix = 0; ix < nx; ix++)
			{
				const float cx = x0 + (float)ix * Step, cz = z0 + (float)iz * Step;
				float e = Edge(h, cx, cz);
				if (e > Under) continue;
				// Wasserlinie mit kleinen Buchten: Der Rand des Bachs ist im Kern glatt
				e += m::saturate(1.0f + e / 2.5f) * (0.75f * AntSim::noise::cnoise(float2(cx * 0.33f + 5.0f, cz * 0.33f)) + 0.60f * AntSim::noise::cnoise(float2(cx * 0.85f, cz * 0.85f + 9.0f)) + 0.15f);
				const Spot s = Near(h, cx, cz);
				// Das Bett fällt vom Rand her flach ab, höchstens 0,5 je Zelle: an einer steilen Wand zöge sich das Kieselbild in die Länge
				const float flat = 0.5f * m::max(0.0f, -e) / m::max(0.5f, s.depth);
				const float depth = s.depth * flat / m::pow(1.0f + flat * flat * flat, 1.0f / 3.0f) * g.cell;
				id[(size_t)(ix + nx * iz)] = (int)out.pos.size();
				// Randbogen, 0,16 mm; dahinter taucht die Fläche in die Böschung ab, damit nirgends ihre Schnittkante zu sehen ist
				const float over = m::max(0.0f, e - 0.2f);
				// wo ein Rinnsal eintaucht, wölbt sich das Becken ihm entgegen (Orte wie "herd" in BACH_HLSL: quer, nach hinten)
				float wulst = 0.0f;
				for (const float2& herd : { float2(-0.74f, 0.15f), float2(-0.40f, 0.13f), float2(0.34f, 0.02f), float2(0.70f, 0.03f) })
				{
					const float2 d = (g.origin.xz() + float2(cx, cz) * g.cell - out.fall.xz() - herd) / float2(0.30f, 0.22f);
					wulst = m::max(wulst, 0.55f * m::exp(-m::dot(d, d)));
				}
				// Der Randbogen ist nicht überall gleich hoch: Als durchgehende glatte Lippe wirkte er wie ein Wulst aus Gelee (Runde 27)
				const float lippe = m::saturate(0.45f + 0.9f * AntSim::noise::cnoise(float2(cx * 0.55f + 21.0f, cz * 0.55f + 4.0f)));
				const float rise = wulst + 0.16f * lippe * m::exp(-m::max(0.0f, -e) / 0.7f) - 0.9f * over * over / (over + 0.5f);
				out.pos.push_back(g.origin + float3(cx, s.level + rise, cz) * g.cell);
				out.normal.push_back(float3(0, 0, 0));
				out.tief.push_back(float2(depth, e * g.cell));
				// gleich viel Wasser überall (wie Habitat::SwimAnts), zur Scheibe hin wird es ruhiger
				const float q = m::saturate(s.dist / m::max(1.0f, s.half));
				const float v = m::min(14.0f, 160.0f / m::max(1.0f, s.half * s.depth)) * (1.0f - 0.6f * q * q) * (0.5f + 0.5f * m::saturate((h.Stream.back().way + s.half - s.way) / 12.0f));
				out.fluss.push_back(s.along * (v * g.cell));
			}
		Netz(id, nx, nz, out);
		return true;
	}

	float BankWet(const AntSim::Habitat& h, const float3& p)
	{
		if (!h.HasStream()) return 0.0f;
		const AntSim::GridInfo& g = h.Grid;
		const float3 q = (p - g.origin) / g.cell;
		if (q.x < 0.0f || q.x >= (float)g.WallHi(0) || q.z < 0.0f || q.z >= (float)g.size.z) return 0.0f;
		const float e = Edge(h, q.x, q.z);
		if (e > 9.0f) return 0.0f;
		const int col = (int)q.x + g.size.x * (int)q.z;
		const float level = h.Liquid[col] != 0 ? (float)h.Liquid[col] : Near(h, q.x, q.z).level;
		if (q.y < level - 20.0f || q.y > level + 8.0f) return 0.0f; // Gänge tief darunter und Hügel darüber bleiben, wie sie sind
		const float wide = 5.5f + 2.0f * AntSim::noise::cnoise(float2(q.x * 0.12f + 3.0f, q.z * 0.12f + 8.0f));
		return 1.25f * m::saturate(1.0f - (e - 1.0f) / wide);
	}

	void Auslauf::Bauen(const AntSim::SimWorld& w, const std::function<float(float2)>& boden)
	{
		lauf.clear();
		const AntSim::Habitat& h = w.Habitat;
		const AntSim::GridInfo& g = h.Grid;
		if (!h.On || !h.HasStream() || g.Round()) return;
		const AntSim::StreamPoint& e = h.Stream.back();
		const float2 ende(g.origin.x + (e.pos.x + 0.5f) * g.cell, g.origin.z + (e.pos.z + 0.5f) * g.cell);
		scheibe = g.origin.z;
		if (ende.y > g.origin.z + 25.0f * g.cell) return; // hört schon im Becken auf
		// Von der Mitte am Auslauf aus: Versatz (cm) und halbe Breite. Er läuft bis über den Rand der Landschaft: Hörte er vorher auf, sah man das von oben sofort
		struct Knick { float x, z, halb; };
		static const Knick K[] = { { 0.05f, 2.2f, 0.0f }, { 0.0f, 0.9f, 0.0f }, { -0.25f, -1.4f, 0.80f }, { -1.0f, -3.0f, 0.68f }, { -2.1f, -4.6f, 0.55f }, { -3.4f, -6.8f, 0.60f }, { -4.7f, -10.0f, 0.64f }, { -3.7f, -14.0f, 0.58f }, { -6.3f, -19.0f, 0.68f }, { -9.5f, -24.0f, 0.60f },
			{ -8.5f, -29.0f, 0.72f }, { -11.3f, -35.0f, 0.62f }, { -9.8f, -41.0f, 0.70f }, { -11.3f, -47.0f, 0.70f }, { -11.8f, -53.0f, 0.70f } };
		const float breit = e.half * g.cell;
		const int n = (int)(sizeof(K) / sizeof(K[0]));
		auto Kurve = [](float a, float b, float c, float d, float t) { return 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t + (3.0f * b - a - 3.0f * c + d) * t * t * t); };
		for (int i = 1; i + 2 < n; i++)
			for (int k = 0; k < 10; k++)
			{
				const float t = 0.1f * (float)k;
				Stelle s;
				s.p = ende + float2(Kurve(K[i - 1].x, K[i].x, K[i + 1].x, K[i + 2].x, t), Kurve(K[i - 1].z, K[i].z, K[i + 1].z, K[i + 2].z, t));
				s.halb = m::lerp(i == 1 ? breit : K[i].halb, K[i + 1].halb, t);
				s.halb *= 1.0f + 0.22f * AntSim::noise::cnoise(float2((float)(10 * i + k) * 0.17f, 3.0f)) * m::saturate((float)(10 * i + k - 10) / 8.0f);
				s.weg = lauf.empty() ? 0.0f : lauf.back().weg + m::length(s.p - lauf.back().p);
				s.spiegel = 0.0f;
				lauf.push_back(s);
			}
		// Der Spiegel fällt mit dem Boden neben dem Bach und steigt nie wieder an
		float spiegel = g.origin.y + e.pos.y * g.cell;
		for (const AntSim::StreamPoint& p : h.Stream) if (p.pos.z >= -0.5f) spiegel = g.origin.y + p.pos.y * g.cell; // so hoch steht er an der Scheibe
		for (size_t i = 0; i < lauf.size(); i++)
		{
			const float2 q = lauf[m::min((int)i + 1, (int)lauf.size() - 1)].p - lauf[m::max((int)i - 1, 0)].p;
			const float2 r = m::normalizesafe(float2(-q.y, q.x), float2(1, 0)) * (lauf[i].halb + 1.6f);
			const float neben = 0.5f * (boden(lauf[i].p + r) + boden(lauf[i].p - r)) - 0.16f;
			spiegel = m::min(spiegel - (lauf[i].p.y < scheibe ? 0.004f : 0.0f), m::lerp(spiegel, neben, 0.12f * m::saturate((lauf[i].weg - 1.0f) / 3.0f)));
			lauf[i].spiegel = spiegel;
		}
	}

	bool Auslauf::Nah(float2 p, float grenze, Stelle& s, float& ufer, float2& richtung) const
	{
		if (lauf.size() < 2) return false;
		float best = 1e9f;
		for (size_t i = 0; i + 1 < lauf.size(); i++)
		{
			const Stelle& a = lauf[i];
			const Stelle& b = lauf[i + 1];
			if (m::abs(p.y - 0.5f * (a.p.y + b.p.y)) > m::min(best, grenze + 1.5f) + 1.0f) continue; // zu weit weg, die Stücke sind unter 1 cm lang
			const float2 ab = b.p - a.p;
			const float t = m::saturate(m::dot(p - a.p, ab) / m::max(1e-4f, m::dot(ab, ab)));
			const float d = m::length(p - a.p - ab * t);
			if (d >= best) continue;
			best = d;
			s.p = a.p + ab * t; s.halb = m::lerp(a.halb, b.halb, t); s.spiegel = m::lerp(a.spiegel, b.spiegel, t); s.weg = m::lerp(a.weg, b.weg, t);
			richtung = m::normalizesafe(ab, float2(0, -1));
		}
		if (best > 1e8f) { ufer = best; return false; } // kein Stück in Reichweite: s ist leer, sonst entschied Zufall im Speicher über die Landschaft
		ufer = best - s.halb;
		return ufer < grenze;
	}

	float Auslauf::Hoehe(float2 p, float h) const
	{
		Stelle s; float e; float2 r;
		if (!Nah(p, 13.0f, s, e, r)) return h;
		// Draußen steigt das Gelände zu Hügeln an. Der Bach steigt nicht mit, darum liegt er dort in einem breiter werdenden Tal
		const float tal = m::lerp(2.6f, 11.0f, m::saturate((s.weg - 6.0f) / 14.0f));
		e += 0.10f * AntSim::noise::cnoise(p * 1.1f + 5.0f);
		const float bett = s.spiegel + (e < 0.0f ? m::max(-0.55f, 0.9f * e) : 0.42f * e);
		const float t = m::saturate((e - 0.35f) / tal);
		return m::lerp(bett, h, t * t * (3.0f - 2.0f * t));
	}

	float Auslauf::Nass(float2 p) const
	{
		Stelle s; float e; float2 r;
		if (!Nah(p, 1.0f, s, e, r)) return 0.0f;
		return 1.1f * m::saturate(1.0f - (e - 0.05f) / (0.55f + 0.2f * AntSim::noise::cnoise(p * 1.2f)));
	}

	void Auslauf::Wasser(Bach& out) const
	{
		out = Bach();
		if (lauf.empty()) return;
		constexpr float Schritt = 0.06f, Unter = 0.22f, Rand = 45.6f; // cm, Rand = so weit reicht die Landschaft (Land::Weit)
		float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f;
		const float z1 = lauf.front().p.y + 1.0f;
		for (const Stelle& s : lauf) { x0 = m::min(x0, s.p.x - s.halb - 0.4f); x1 = m::max(x1, s.p.x + s.halb + 0.4f); z0 = m::min(z0, s.p.y - s.halb - 0.4f); }
		z0 = m::max(z0, scheibe - Rand);
		const int nx = (int)((x1 - x0) / Schritt) + 1, nz = (int)((z1 - z0) / Schritt) + 1;
		std::vector<int> id((size_t)(nx * nz), -1);
		const float vorn = scheibe, e0 = 0.21f; // an der Scheibe so flach wie der Lauf im Becken
		for (int iz = 0; iz < nz; iz++)
			for (int ix = 0; ix < nx; ix++)
			{
				const float2 p(x0 + (float)ix * Schritt, m::min(vorn, z0 + (float)iz * Schritt));
				if (z0 + (float)(iz - 1) * Schritt > vorn) continue;
				Stelle s; float e; float2 r;
				if (!Nah(p, Unter, s, e, r)) continue;
				e += m::saturate(1.0f + e / 0.25f) * (0.075f * AntSim::noise::cnoise(p * 3.3f + 5.0f) + 0.045f * AntSim::noise::cnoise(p * 8.5f + 9.0f)) + 0.10f * AntSim::noise::cnoise(p * 1.1f + 5.0f);
				const float tiefe = m::min(m::lerp(e0, 0.55f, m::saturate(s.weg / 3.5f)), 0.9f * m::max(0.0f, -e));
				const float hinter = m::max(0.0f, e - 0.02f);
				id[(size_t)(ix + nx * iz)] = (int)out.pos.size();
				out.pos.push_back(float3(p.x, s.spiegel + 0.016f * m::exp(-m::max(0.0f, -e) / 0.07f) - 0.9f * hinter * hinter / (hinter + 0.05f), p.y));
				out.normal.push_back(float3(0, 0, 0));
				out.tief.push_back(float2(tiefe, e));
				out.fluss.push_back(r * (0.7f * m::saturate((lauf.back().weg - s.weg) / 3.0f)));
			}
		Netz(id, nx, nz, out);
	}
}
