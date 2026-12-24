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

	bool BuildBach(const AntSim::SimWorld& w, Bach& out)
	{
		out = Bach();
		const AntSim::Habitat& h = w.Habitat;
		if (!h.On || !h.HasStream() || h.DecoBodies.empty()) return false;
		const AntSim::GridInfo& g = h.Grid;
		const float3 rock = h.DecoBodies.back().center; // die Felsstufe steht hinter der Deko
		out.fels = g.origin + rock * g.cell;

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
				const float e = Edge(h, cx, cz);
				if (e > Under) continue;
				const Spot s = Near(h, cx, cz);
				// Das Bett fällt vom Rand her flach ab, höchstens 0,5 je Zelle: an einer steilen Wand zöge sich das Kieselbild in die Länge
				const float flat = 0.5f * m::max(0.0f, -e) / m::max(0.5f, s.depth);
				const float depth = s.depth * flat / m::pow(1.0f + flat * flat * flat, 1.0f / 3.0f) * g.cell;
				id[(size_t)(ix + nx * iz)] = (int)out.pos.size();
				// Randbogen, 0,16 mm; dahinter taucht die Fläche in die Böschung ab, damit nirgends ihre Schnittkante zu sehen ist
				const float over = m::max(0.0f, e - 0.2f);
				const float rise = 0.16f * m::exp(-m::max(0.0f, -e) / 0.7f) - 0.9f * over * over / (over + 0.5f);
				out.pos.push_back(g.origin + float3(cx, s.level + rise, cz) * g.cell);
				out.normal.push_back(float3(0, 0, 0));
				out.tief.push_back(float2(depth, e * g.cell));
				// gleich viel Wasser überall (wie Habitat::SwimAnts), am Auslauf versickert es
				const float q = m::saturate(s.dist / m::max(1.0f, s.half));
				const float v = m::min(14.0f, 160.0f / m::max(1.0f, s.half * s.depth)) * (1.0f - 0.6f * q * q) * m::saturate((h.Stream.back().way + s.half - s.way) / 12.0f);
				out.fluss.push_back(s.along * (v * g.cell));
			}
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
		out.fall = out.fels + float3(-0.60f, 0.0f, -0.74f); // aus felsfall.py: Fuß der Wasserhaut links, das Rinnsal rechts rechnet BACH_HLSL dazu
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
}
