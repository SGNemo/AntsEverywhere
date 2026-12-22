#include "DekoLayout.h"
#include <cmath>

using AntSim::float2;
using AntSim::float3;
using AntSim::int3;
namespace m = AntSim::math;

namespace Deko
{
	const char* const MeshNames[MeshCount] = {
		"SM_Stein_Platte", "SM_Stein_Grau", "SM_Stein_Braun", "SM_Kiesel_A", "SM_Kiesel_B", "SM_Kiesel_C", "SM_Kiesel_D", "SM_Rinde_A", "SM_Rinde_B",
		"SM_Kies_A", "SM_Kies_B", "SM_Kies_C",
		"SM_Rindenkruemel_A", "SM_Rindenkruemel_B", "SM_Zweig_A", "SM_Zweig_B",
		"SM_Moos_A", "SM_Moos_B", "SM_Moos_C", "SM_Moos_D",
		"SM_Calathea_A", "SM_Calathea_B", "SM_Farn", "SM_Klee_A", "SM_Klee_B", "SM_Klee_C", "SM_Klee_D", "SM_Blattpflanze",
		"SM_Krume_A", "SM_Krume_B" };
	const char* const MeshMaterials[MeshCount] = {
		"steine", "felsen", "steine", "steine", "felsen", "steine", "felsen", "rinde", "rinde",
		"steine", "felsen", "felsen",
		"rinde", "rinde", "zweig", "zweig",
		"moos", "moos", "moos", "moos",
		"calathea", "calathea", "farn", "klee", "klee", "klee", "klee", "blattpflanze",
		"krume", "krume" };

	namespace
	{
		struct Rng
		{
			uint32_t s;
			float Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) * (1.0f / 16777216.0f); }
			float Range(float a, float b) { return a + (b - a) * Next(); }
		};
		/// Fleck in cm auf der Fläche 20 x 12: Mitte, Halbachsen.
		struct Blob { float x, z, rx, rz; };
		const Blob MossBlobs[] = {
			{ 3.6f, 9.9f, 2.4f, 1.3f }, { 6.6f, 9.0f, 1.5f, 1.7f }, { 5.6f, 6.2f, 1.7f, 0.9f }, { 2.0f, 6.9f, 1.2f, 1.2f },
			{ 9.7f, 10.6f, 2.6f, 1.1f }, { 14.6f, 10.3f, 2.2f, 1.2f }, { 18.6f, 10.9f, 1.3f, 0.9f }, { 18.6f, 1.3f, 1.5f, 1.4f },
			{ 0.9f, 2.6f, 0.9f, 1.8f }, { 13.9f, 0.6f, 1.6f, 0.6f }, { 10.9f, 8.6f, 1.0f, 0.8f }, { 19.3f, 6.5f, 0.6f, 1.3f } };
		const Blob GravelBlobs[] = {
			{ 15.8f, 6.4f, 2.4f, 1.1f }, { 13.0f, 7.7f, 1.7f, 0.8f }, { 18.0f, 5.0f, 1.4f, 1.3f }, { 12.6f, 5.2f, 1.1f, 0.8f },
			{ 2.3f, 4.6f, 1.2f, 0.8f }, { 17.0f, 7.4f, 1.6f, 0.8f }, { 1.9f, 1.0f, 1.6f, 0.7f } };

		template <int N> float Field(const Blob (&b)[N], float fx, float fz, float seed)
		{
			const float x = fx * 20.0f, z = fz * 12.0f;
			float best = -1.0f;
			for (const Blob& q : b)
			{
				const float dx = (x - q.x) / q.rx, dz = (z - q.z) / q.rz;
				best = m::max(best, 1.0f - std::sqrt(dx * dx + dz * dz));
			}
			// ausgefranster Rand in zwei Größen
			best += 0.34f * AntSim::noise::cnoise(float2(x * 0.75f + seed, z * 0.75f)) + 0.2f * AntSim::noise::cnoise(float2(x * 2.3f, z * 2.3f + seed));
			return m::saturate(best * 3.2f + 0.45f);
		}

		struct Ground
		{
			const AntSim::SimWorld& w;
			AntSim::GridInfo g;
			std::vector<float> top;          // genaue Bodenhöhe in Zellen je Säule
			std::vector<unsigned char> solid; // 1 = Stein, Schale, Stängel

			explicit Ground(const AntSim::SimWorld& world) : w(world), g(world.Soil.Grid)
			{
				const int n = g.ColumnCount();
				top.resize((size_t)n); solid.assign((size_t)n, 0);
				for (int c = 0; c < n; c++)
				{
					const int h = w.Soil.InitialHeight[c];
					const float s = w.Soil.StartSurface.IsCreated() ? w.Soil.StartSurface[c] : 0.0f;
					top[(size_t)c] = s > 0.0f ? s : (float)h;
					const int x = c % g.size.x, z = c / g.size.x;
					if (h > 0 && w.Soil.Cells[g.Index(int3(x, h - 1, z))] == AntSim::CellType::Solid) solid[(size_t)c] = 1;
				}
			}
			bool Inside(float cx, float cz) const { return cx >= 0 && cz >= 0 && cx < (float)Width() && cz < (float)g.size.z && g.ColumnFree((int)cx, (int)cz); }
			/// Anteil (0..1) der Fläche -> Säulen-Koordinate, eckig und rund wie die Gegenstände der Simulation
			float2 At(float fx, float fz) const { return g.PlaceXZ(fx, fz) + float2(0.5f, 0.5f); }
			int Width() const { return g.WallHi(0); }
			int Column(float cx, float cz) const
			{
				return m::clamp((int)cx, 0, g.size.x - 1) + g.size.x * m::clamp((int)cz, 0, g.size.z - 1);
			}
			/// Bodenhöhe in Zellen, zwischen den Säulen gemittelt (Säulenmitte = +0,5).
			float Height(float cx, float cz) const
			{
				const float x = m::clamp(cx - 0.5f, 0.0f, (float)(Width() - 1)), z = m::clamp(cz - 0.5f, 0.0f, (float)(g.size.z - 1));
				const int x0 = (int)x, z0 = (int)z, x1 = m::min(x0 + 1, Width() - 1), z1 = m::min(z0 + 1, g.size.z - 1);
				const float tx = x - (float)x0, tz = z - (float)z0;
				auto T = [&](int a, int b) { return top[(size_t)(a + g.size.x * b)]; };
				return m::lerp(m::lerp(T(x0, z0), T(x1, z0), tx), m::lerp(T(x0, z1), T(x1, z1), tx), tz);
			}
			float3 Normal(float cx, float cz, float r) const
			{
				return m::normalize(float3(Height(cx - r, cz) - Height(cx + r, cz), 2.0f * r, Height(cx, cz - r) - Height(cx, cz + r)));
			}
			/// Kein Stein/keine Schale im Umkreis r (Zellen) und genug Abstand zum Glas
			bool Free(float cx, float cz, float r) const
			{
				if (!Inside(cx, cz) || (float)g.WallDist((int)cx, (int)cz) + 0.5f < r) return false;
				const int ri = (int)std::ceil(r);
				for (int dz = -ri; dz <= ri; dz++)
					for (int dx = -ri; dx <= ri; dx++)
						if ((float)(dx * dx + dz * dz) <= r * r + 0.5f && solid[(size_t)Column(cx + (float)dx, cz + (float)dz)]) return false;
				return true;
			}
			/// Punkt so weit ins Glas ziehen, dass ein Teil mit Radius r (Zellen) die Scheibe nicht durchdringt.
			float2 Keep(float cx, float cz, float r) const
			{
				if (g.Round())
				{
					const float2 a = g.Axis(cx) + float2(0.5f, 0.5f), d = float2(cx, cz) - a;
					const float l = m::length(d), most = m::max(0.0f, g.roundR - r);
					return l > most ? a + d * (most / l) : float2(cx, cz);
				}
				return float2(m::clamp(cx, r, (float)Width() - r), m::clamp(cz, r, (float)g.size.z - r));
			}
			/// Abstand zur Scheibe in Zellen.
			float Edge(float cx, float cz) const
			{
				if (g.Round()) return g.roundR - m::length(float2(cx, cz) - g.Axis(cx) - float2(0.5f, 0.5f));
				return m::min(m::min(cx, (float)Width() - cx), m::min(cz, (float)g.size.z - cz));
			}
			float3 World(float cx, float cy, float cz) const { return float3(g.origin.x + cx * g.cell, g.origin.y + cy * g.cell, g.origin.z + cz * g.cell); }
		};

		Inst Place(const Ground& gr, int mesh, float cx, float cz, float yaw, float scale, float tint, float height, float align, float sink)
		{
			Inst i;
			i.mesh = mesh;
			const float h = gr.Height(cx, cz);
			i.pos = gr.World(cx, h, cz) - float3(0, sink, 0);
			i.up = m::normalize(m::lerp(float3(0, 1, 0), gr.Normal(cx, cz, 3.0f), align));
			i.yaw = yaw; i.scale = scale; i.tint = tint; i.height = height;
			i.column = gr.Column(cx, cz);
			i.ground = gr.g.origin.y + (float)gr.w.Soil.InitialHeight[i.column] * gr.g.cell;
			return i;
		}
	}

	float MossAt(float fx, float fz) { return Field(MossBlobs, fx, fz, 4.7f); }
	float GravelAt(float fx, float fz) { return Field(GravelBlobs, fx, fz, 19.3f) * (1.0f - MossAt(fx, fz)); }

	void Build(const AntSim::SimWorld& w, std::vector<Inst>& out)
	{
		out.clear();
		if (!w.Habitat.On) return;
		const Ground gr(w);
		const float W = (float)gr.Width(), D = (float)gr.g.size.z;
		Rng rng{ 20261222u };
		const float TwoPi = 6.2831853f;

		// ---- feste Steine und Rinden, genau wie in der Simulation
		for (const AntSim::DecoItem& d : w.Habitat.Deco)
		{
			Inst i;
			i.mesh = d.shape;
			i.pos = gr.World((float)d.cell.x + 0.5f, (float)d.cell.y, (float)d.cell.z + 0.5f);
			i.up = float3(0, 1, 0);
			i.tint = rng.Next();
			out.push_back(i);
		}

		// ---- Pflanzen: gesetzte Plätze (cm auf 20 x 12), Blätter bleiben im Glas
		// Radius der Formen (cm, aus deko.json) von CalatheaA bis Blattpflanze: so viel Abstand brauchen sie zur Scheibe
		static const float PlantR[] = { 4.2f, 2.95f, 2.65f, 1.64f, 1.12f, 0.58f, 1.25f, 2.15f };
		struct Plant { int mesh; float x, z, yaw, scale, height; };
		static const Plant Plants[] = {
			{ CalatheaA, 14.1f, 9.1f, 0.3f, 0.72f, 3.8f }, { CalatheaB, 11.2f, 9.9f, 2.1f, 0.62f, 2.4f },
			{ Farn, 2.3f, 8.9f, 0.4f, 0.95f, 1.6f }, { Blattpflanze, 18.2f, 5.6f, 1.2f, 0.62f, 1.2f },
			{ KleeD, 5.9f, 10.7f, 0.0f, 0.75f, 1.4f }, { KleeA, 1.5f, 5.9f, 1.0f, 0.6f, 1.0f }, { KleeB, 18.7f, 0.95f, 2.0f, 0.7f, 0.8f },
			{ KleeC, 9.9f, 10.9f, 0.5f, 0.9f, 1.0f }, { KleeC, 6.9f, 7.1f, 3.5f, 0.75f, 0.8f }, { KleeA, 16.4f, 10.9f, 4.0f, 0.6f, 1.0f },
			{ KleeC, 0.8f, 3.4f, 5.0f, 0.65f, 0.7f }, { KleeC, 13.4f, 0.75f, 1.4f, 0.6f, 0.7f }, { KleeC, 19.1f, 1.9f, 0.4f, 0.8f, 0.9f } };
		for (const Plant& p : Plants)
			{
			const float2 a0 = gr.At(p.x / 20.0f, p.z / 12.0f);
			const float2 at = gr.Keep(a0.x, a0.y, PlantR[p.mesh - CalatheaA] * p.scale * 10.0f * 0.92f);
			out.push_back(Place(gr, p.mesh, at.x, at.y, p.yaw, p.scale, rng.Next(), p.height, 0.25f, 0.05f));
		}

		// ---- Moospolster: dicht an dicht, zum Rand hin niedriger und lockerer
		const float NestX = (float)w.Habitat.Nest.x, NestZ = (float)w.Habitat.Nest.z;
		auto NestDist = [&](float cx, float cz) { return m::length(float2(cx - NestX, cz - NestZ)); };
		const AntSim::HabitatItem& Stem = w.Habitat.Item(AntSim::HabitatItem::Plant);
		const float Step = 3.4f;
		for (float cz = 1.5f; cz < D; cz += Step)
			for (float cx = 1.5f; cx < W; cx += Step)
			{
				const float fx = (cx + rng.Range(-1.6f, 1.6f)) / W, fz = (cz + rng.Range(-1.6f, 1.6f)) / D;
				const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next();
				const float f = MossAt(fx, fz);
				const float s = (0.5f + 0.42f * f) * (0.8f + 0.4f * r2);
				// am Glas nur die Triebspitzen: die drückt das Material an die Scheibe (M_Deko_moos)
				const float2 a0 = gr.At(fx, fz), at = gr.Keep(a0.x, a0.y, 3.6f * s);
				const float x = at.x, z = at.y;
				if (f < 0.12f + 0.45f * r1 || NestDist(x, z) < 24.0f) continue;
				if (!gr.Free(x, z, 1.2f)) continue;
				if (m::length(float2(x - Stem.pos.x, z - Stem.pos.z)) < 5.0f) continue;
				out.push_back(Place(gr, MoosA + (int)(r3 * 3.999f), x, z, r4 * TwoPi, s, m::saturate(0.5f + 0.5f * AntSim::noise::cnoise(float2(x * 0.06f, z * 0.06f + 40.0f)) + 0.25f * (r2 - 0.5f)), 0.45f * s, 0.8f, 0.02f));
			}

		// ---- Kies: 1,5–3,5 mm, halb eingesunken, am Rand einzelne Körner
		for (int i = 0; i < 16000; i++)
		{
			const float fx = rng.Next(), fz = rng.Next();
			const float2 at = gr.At(fx, fz);
			const float x = at.x, z = at.y;
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
			const float f = GravelAt(fx, fz);
			if (r1 > f * f * 0.9f + 0.012f || NestDist(x, z) < 18.0f) continue;
			if (!gr.Free(x, z, 0.8f)) continue;
			const float size = 0.13f + 0.2f * r2 * r2 * r2 + 0.05f * f;
			if (gr.Edge(x, z) < size * 5.5f) continue;
			Inst g = Place(gr, r3 < 0.62f ? KiesA : r3 < 0.82f ? KiesB : KiesC, x, z, r4 * TwoPi, size, r5, size * 0.6f, 0.7f, size * 0.06f);
			out.push_back(g);
		}

		// ---- Erdkrümel überall, dichter wo weder Moos noch Kies liegt
		for (int i = 0; i < 9000; i++)
		{
			const float fx = rng.Next(), fz = rng.Next();
			const float2 at = gr.At(fx, fz);
			const float x = at.x, z = at.y;
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
			const float clump = 0.5f + 0.5f * AntSim::noise::cnoise(float2(x * 0.09f + 60.0f, z * 0.09f));
			if (r1 > 0.25f + 0.75f * clump) continue;
			if (!gr.Free(x, z, 0.6f)) continue;
			const float size = 0.05f + 0.045f * r2 + 0.13f * r2 * r2 * r2 * r2 * r2 * r2;
			if (gr.Edge(x, z) < size * 7.0f) continue;
			out.push_back(Place(gr, KrumeA + (r3 > 0.5f ? 1 : 0), x, z, r4 * TwoPi, size, r5, size * 0.4f, 0.6f, size * 0.05f));
		}

		// ---- Rindenstückchen und Zweige
		for (int i = 0; i < 420; i++)
		{
			const float fx = rng.Next(), fz = rng.Next();
			const float2 at = gr.At(fx, fz);
			const float x = at.x, z = at.y;
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
			const float clump = 0.5f + 0.5f * AntSim::noise::cnoise(float2(x * 0.05f + 9.0f, z * 0.05f + 77.0f));
			const float back = 0.35f + 0.65f * fz;
			if (r1 > clump * back * 0.55f || GravelAt(fx, fz) > 0.4f || NestDist(x, z) < 22.0f) continue;
			const float size = 0.22f + 0.55f * r2 * r2;
			if (!gr.Free(x, z, 1.5f) || gr.Edge(x, z) < size * 6.0f) continue;
			out.push_back(Place(gr, RindenkruemelA + (r3 > 0.5f ? 1 : 0), x, z, r4 * TwoPi, size, r5, size * 0.15f, 1.0f, 0.0f));
		}
		static const Plant Twigs[] = {
			{ ZweigA, 7.9f, 7.6f, 0.5f, 3.2f, 0.2f }, { ZweigB, 16.6f, 3.2f, 2.6f, 2.2f, 0.15f }, { ZweigB, 3.4f, 5.4f, 1.2f, 1.9f, 0.15f },
			{ ZweigA, 12.4f, 2.4f, 3.9f, 1.8f, 0.15f }, { ZweigB, 9.2f, 9.9f, 5.2f, 2.6f, 0.15f } };
		for (const Plant& p : Twigs)
			{
			const float2 a0 = gr.At(p.x / 20.0f, p.z / 12.0f);
			const float2 at = gr.Keep(a0.x, a0.y, p.scale * 6.0f);
			out.push_back(Place(gr, p.mesh, at.x, at.y, p.yaw, p.scale, rng.Next(), p.height, 1.0f, 0.0f));
		}
	}
}
