#include "DekoLayout.h"
#include "antsim/GroundCover.h"
#include <algorithm>
#include <cmath>

using AntSim::float2;
using AntSim::float3;
using AntSim::int3;
namespace m = AntSim::math;

namespace Deko
{
	const char* const MeshNames[MeshCount] = {
		"SM_Stein_Platte", "SM_Stein_Grau", "SM_Stein_Braun", "SM_Kiesel_A", "SM_Kiesel_B", "SM_Kiesel_C", "SM_Kiesel_D", "SM_Rinde_A", "SM_Rinde_B",
		"SM_Zweig_A", "SM_Zweig_B", "SM_Zweig_C", "SM_Zweig_D", "SM_Zweig_E",
		"SM_Kies_A", "SM_Kies_B", "SM_Kies_C",
		"SM_Rindenkruemel_A", "SM_Rindenkruemel_B",
		"SM_Polster_A", "SM_Polster_B", "SM_Polster_C", "SM_Polster_D",
		"SM_Calathea_A", "SM_Calathea_B", "SM_Farn", "SM_Klee_A", "SM_Klee_B", "SM_Klee_C", "SM_Klee_D", "SM_Blattpflanze",
		"SM_Laub_A", "SM_Laub_B", "SM_Laub_C", "SM_Laub_D",
		"SM_Krume_A", "SM_Krume_B",
		"SM_Nadel_A", "SM_Nadel_B",
		"SM_Koerner_A", "SM_Koerner_B", "SM_Koerner_C", "SM_Koerner_D",
		"SM_Teppich_A", "SM_Teppich_B", "SM_Teppich_C",
		"SM_Fels_A", "SM_Fels_B", "SM_Fels_C", "SM_Fels_D", "SM_Fels_E", "SM_Fels_F",
		"SM_Ast_A", "SM_Ast_B",
		"SM_Splitt_A", "SM_Splitt_B", "SM_Splitt_C", "SM_Splitt_D", "SM_Splitt_E",
		"SM_Kiefer_A", "SM_Kiefer_B", "SM_Tanne_A",
		"SM_Halm_A", "SM_Halm_B", "SM_Halm_C", "SM_Halm_D", "SM_Halm_E",
		"SM_Gras_A", "SM_Gras_B", "SM_Gras_C", "SM_Gras_D", "SM_Gras_E", "SM_Gras_F", "SM_Gras_G", "SM_Gras_H",
		"SM_Wedel_A", "SM_Wedel_B", "SM_Wedel_C",
		"SM_Kraut_A", "SM_Kraut_B", "SM_Kraut_C", "SM_Kraut_D", "SM_Kraut_E",
		"SM_Loewenzahn_A", "SM_Loewenzahn_B",
		"SM_Fels_G", "SM_Fels_H", "SM_Fels_I", "SM_Fels_J", "SM_Fels_K", "SM_Fels_L", "SM_Stamm",
		"SM_Immergruen_A", "SM_Immergruen_B", "SM_Immergruen_C",
		"SM_Falllaub_A", "SM_Falllaub_B", "SM_Falllaub_C", "SM_Falllaub_D", "SM_Falllaub_E", "SM_Falllaub_F", "SM_Falllaub_G", "SM_Falllaub_H",
		"SM_Falllaub_I", "SM_Falllaub_J", "SM_Falllaub_K", "SM_Falllaub_L", "SM_Falllaub_M", "SM_Falllaub_N", "SM_Falllaub_O", "SM_Falllaub_P",
		"SM_Streu_A", "SM_Streu_B", "SM_Streu_C", "SM_Streu_D", "SM_Streu_E", "SM_Streu_F", "SM_Streu_G", "SM_Streu_H",
		"SM_Wurzel_A", "SM_Wurzel_B", "SM_Wurzel_C", "SM_Wurzel_D", "SM_Wurzel_E", "SM_Wurzel_F", "SM_Wurzel_G",
		"SM_Broesel_A", "SM_Broesel_B", "SM_Broesel_C",
		"SM_Erdstueck_A", "SM_Erdstueck_B", "SM_Erdstueck_C", "SM_Erdstueck_D",
		"SM_Flechten_A", "SM_Flechten_B", "SM_Flechten_C", "SM_Flechten_D", "SM_Flechten_E", "SM_Flechten_F", "SM_Flechten_G", "SM_Flechten_H", "SM_Flechten_I", "SM_Flechten_J", "SM_Flechten_K", "SM_Flechten_L", "SM_Flechten_Stamm" };
	const char* const MeshMaterials[MeshCount] = {
		"steine", "felsen", "steine", "steine", "felsen", "steine", "felsen", "rinde", "rinde",
		"zweig", "zweig", "zweig", "zweig", "zweig",
		"bachfels", "bachfels", "bachfels",
		"rinde", "rinde",
		"polster", "polster", "polster", "polster",
		"calathea", "calathea", "farn", "klee", "klee", "klee", "klee", "blattpflanze",
		"laub", "laub", "laub", "laub",
		"krume", "krume",
		"korn", "korn",
		"korn", "korn", "korn", "korn",
		"korn", "korn", "korn",
		"fels1", "fels1", "fels2", "fels2", "fels2", "fels2",
		"zweig", "zweig",
		"fels4", "fels4", "fels4", "fels4", "fels4",
		"kiefer", "kiefer", "tanne", // Holz: zweiter Stoff "textur" in deko.json
		"halm", "halm", "halm", "halm", "halm",
		"gras", "gras", "gras", "gras", "gras", "gras", "gras", "gras",
		"wedel", "wedel", "wedel",
		"kraut", "kraut", "kraut", "kraut", "kraut",
		"loewenzahn", "loewenzahn",
		"fels3", "fels3", "fels4", "fels4", "fels3", "fels4", "stamm",
		"immergruen", "immergruen", "immergruen",
		"falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub",
		"falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub",
		"falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub", "falllaub",
		"wurzel", "wurzel", "wurzel", "wurzel", "wurzel", "wurzel", "wurzel",
		"krume", "krume", "krume", "krume", "krume", "krume", "krume",
		"flechte", "flechte", "flechte", "flechte", "flechte", "flechte", "flechte", "flechte", "flechte", "flechte", "flechte", "flechte", "flechte" };

	namespace
	{
		struct Rng
		{
			uint32_t s;
			float Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) * (1.0f / 16777216.0f); }
			float Range(float a, float b) { return a + (b - a) * Next(); }
		};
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

	/// Kiesel am Ufer, halb im Wasser, und Moos auf der Felsstufe, wo kein Wasser läuft (eigene Zufallsfolge).
	static void AlongStream(const AntSim::SimWorld& w, const Ground& gr, std::vector<Inst>& out)
	{
		const AntSim::Habitat& h = w.Habitat;
		Rng rng{ 41207u };
		const float TwoPi = 6.2831853f;
		std::vector<float3> taken; // Ort und halbe Breite in Zellen: Steine liegen nebeneinander, nicht ineinander
		auto Fits = [&](float x, float z, float r)
		{
			for (const float3& t : taken) { const float dx = t.x - x, dz = t.y - z, d = 0.85f * (t.z + r); if (dx * dx + dz * dz < d * d) return false; }
			taken.push_back(float3(x, z, r));
			return true;
		};
		// ---- Ein paar größere Steine im Lauf: Das Wasser geht darum herum, oben schauen sie heraus. Anteil am Weg, quer (1 = Ufer), Größe, wie weit heraus (cm)
		struct Block { float way, side, size, out; int moss; };
		static const Block Blocks[] = {
			{ 0.17f, -0.62f, 0.74f, 0.13f, 0 }, { 0.23f, 0.70f, 0.52f, 0.05f, 0 }, { 0.36f, 0.35f, 0.62f, 0.12f, 0 }, { 0.40f, -0.72f, 0.88f, 0.22f, 1 },
			{ 0.54f, 0.75f, 0.70f, 0.15f, 0 }, { 0.60f, -0.15f, 0.46f, 0.03f, 0 }, { 0.72f, -0.68f, 0.66f, 0.12f, 0 }, { 0.80f, 0.66f, 0.95f, 0.20f, 1 }, { 0.86f, 0.10f, 0.50f, -0.02f, 0 } };
		for (const Block& b : Blocks)
		{
			const int k = m::min((int)(b.way * (float)h.Stream.size()), (int)h.Stream.size() - 2);
			const AntSim::StreamPoint& p = h.Stream[(size_t)k];
			const float2 along = m::normalizesafe(float2(h.Stream[(size_t)k + 1].pos.x - p.pos.x, h.Stream[(size_t)k + 1].pos.z - p.pos.z), float2(0, -1));
			const float x = p.pos.x + 0.5f - along.y * b.side * p.half, z = p.pos.z + 0.5f + along.x * b.side * p.half;
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next();
			if (!gr.Inside(x, z) || gr.Edge(x, z) < b.size * 5.5f) continue;
			Inst q;
			q.mesh = r1 < 0.3f ? KiesA : r1 < 0.65f ? KiesB : KiesC;
			q.up = m::normalize(float3(0.5f * (r3 - 0.5f), 1.0f, 0.5f * (r4 - 0.5f)));
			q.pos = gr.World(x, p.pos.y, z) + float3(0, b.out - 0.50f * b.size, 0);
			q.yaw = r2 * TwoPi; q.scale = b.size; q.tint = 1.1f + 0.7f * r3; // über 1: nass
			out.push_back(q);
			taken.push_back(float3(x, z, b.size * 5.0f));
			for (int j = 0; j < 5 * b.moss; j++)
			{
				const float a = TwoPi * rng.Next(), l = b.size * 1.9f * std::sqrt(rng.Next());
				Inst c;
				c.mesh = MoosA + (int)(rng.Next() * 3.999f);
				c.scale = 0.13f + 0.09f * rng.Next();
				c.pos = q.pos + float3(l * std::cos(a) * gr.g.cell, b.size * (0.49f - 0.10f * l * l / (b.size * b.size * 3.6f)) - 0.02f, l * std::sin(a) * gr.g.cell);
				c.up = m::normalize(q.up + float3(std::cos(a), 0.0f, std::sin(a)) * (0.16f * l / b.size));
				c.yaw = a * 5.0f; c.tint = 0.5f * rng.Next();
				out.push_back(c);
			}
		}
		// ---- Ufer: erst wenige große, dann viele kleine, alle verschieden und halb im Boden
		for (int i = 0; i < 5200; i++)
		{
			const AntSim::StreamPoint& p = h.Stream[(size_t)(rng.Next() * (float)(h.Stream.size() - 1))];
			const float a = TwoPi * rng.Next(), r = p.half * 0.75f + 11.0f * rng.Next();
			const float x = p.pos.x + 0.5f + r * std::cos(a), z = p.pos.z + 0.5f + r * std::sin(a);
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
			if (!gr.Inside(x, z)) continue;
			const int col = gr.Column(x, z);
			const float e = h.StreamEdge[col];
			// Nester statt gleichmäßig gestreut, am dichtesten an der Wasserlinie
			const float nest = m::saturate(0.25f + 1.6f * AntSim::noise::cnoise(float2(x * 0.09f + 51.0f, z * 0.09f + 17.0f)));
			if (e < -2.2f || e > 8.0f || r1 > nest * (e < 0.0f ? 0.55f : m::exp(-e / 3.0f))) continue;
			if (gr.solid[(size_t)col] && h.Liquid[col] == 0) continue; // Fels, Schale
			const float size = i < 260 ? 0.34f + 0.34f * r2 * r2 : i < 1500 ? 0.17f + 0.17f * r2 : 0.07f + 0.10f * r2;
			if (gr.Edge(x, z) < size * 5.5f || !Fits(x, z, size * 5.0f)) continue;
			// am Wasser nass und dunkel (Zufall + 1), weiter oben trocken
			const bool wet = e < 5.0f + 1.6f * AntSim::noise::cnoise(float2(x * 0.21f, z * 0.21f));
			Inst q = Place(gr, r3 < 0.18f ? KiesA : r3 < 0.6f ? KiesB : KiesC, x, z, r4 * TwoPi, size, 0.12f + 0.75f * r5 + (wet ? 1.0f : 0.0f), size * 0.6f, 0.6f, size * (e < 0.0f ? 0.14f : 0.03f + 0.18f * r4));
			q.up = m::normalize(q.up + float3(r5 - 0.5f, 0.0f, r4 - 0.5f) * 0.7f);
			out.push_back(q);
		}
		// ---- Splitt und Krümel genau auf der Wasserlinie, ringsum: Sonst endet das Wasser an einer glatten Lippe aus Erde
		Rng fein{ 90533u };
		for (int i = 0; i < 9000; i++)
		{
			const AntSim::StreamPoint& p = h.Stream[(size_t)(fein.Next() * (float)(h.Stream.size() - 1))];
			const float a = TwoPi * fein.Next(), r = p.half * 0.7f + 7.0f * fein.Next();
			const float x = p.pos.x + 0.5f + r * std::cos(a), z = p.pos.z + 0.5f + r * std::sin(a);
			const float r1 = fein.Next(), r2 = fein.Next(), r3 = fein.Next(), r4 = fein.Next(), r5 = fein.Next();
			if (!gr.Inside(x, z)) continue;
			const int col = gr.Column(x, z);
			const float e = h.StreamEdge[col];
			if (e < -1.6f || e > 3.2f || r1 > m::exp(-m::abs(e - 0.4f) / 1.1f)) continue;
			if (gr.solid[(size_t)col] && h.Liquid[col] == 0) continue;
			const float size = 0.045f + 0.075f * r2 * r2;
			if (gr.Edge(x, z) < size * 5.5f || !Fits(x, z, size * 5.0f)) continue;
			const bool erde = e > 0.3f && r3 > 0.62f;
			Inst q = Place(gr, erde ? (r3 > 0.8f ? KrumeA : KrumeB) : r3 < 0.2f ? KiesA : r3 < 0.42f ? KiesB : KiesC, x, z, r4 * TwoPi, size, 0.10f + 0.75f * r5 + (erde ? 0.0f : 1.0f), size * 0.6f, 0.6f, size * 0.10f);
			q.up = m::normalize(q.up + float3(r5 - 0.5f, 0.0f, r4 - 0.5f) * 0.8f);
			out.push_back(q);
		}
		if (h.DecoBodies.size() != h.Deco.size() + 1) return;
		const AntSim::DecoBody& rock = h.DecoBodies.back();
		// ---- Am Fuß der Wand: Steine und Splitt brechen die gerade Linie zwischen Fels und Becken und decken die nackte Erde daneben.
		// Wo die Rinnsale eintauchen, bleibt das Wasser frei (Orte wie "herd" in BACH_HLSL)
		for (int i = 0; i < 4500; i++)
		{
			const float dx = fein.Range(-12.0f, 19.0f), dz = fein.Range(-8.5f, 1.0f);
			const float r1 = fein.Next(), r2 = fein.Next(), r3 = fein.Next(), r4 = fein.Next(), r5 = fein.Next();
			const float x = rock.center.x + dx, z = rock.center.z + dz;
			if (!gr.Inside(x, z)) continue;
			const int col = gr.Column(x, z);
			const bool nass = h.Liquid[col] != 0;
			float ab = 99.0f; float3 nn(0, 1, 0);
			if (nass && (!rock.Distance(float3(x, h.Stream.front().pos.y, z), ab, nn) || ab < -1.0f || ab > (r1 < 0.12f ? 4.5f : 1.0f + 1.7f * r2))) continue; // sie lehnen am Fels
			if (!nass && (gr.solid[(size_t)col] || h.StreamEdge[col] > 8.0f)) continue;
			const float size = i < 700 ? 0.15f + 0.24f * r2 * r2 : 0.05f + 0.11f * r2 * r2;
			bool strahl = false;
			for (float herd : { -4.2f, -0.8f, 6.6f, 10.2f }) strahl |= nass && m::abs(dx - herd) < (size > 0.14f ? 1.6f : 0.6f);
			if (strahl) continue;
			if (gr.Edge(x, z) < size * 5.5f || !Fits(x, z, size * 5.0f)) continue;
			const int mesh = r3 < 0.25f ? KiesA : r3 < 0.6f ? KiesB : KiesC;
			Inst q;
			if (nass)
			{
				q.mesh = mesh; q.scale = size; q.yaw = r4 * TwoPi; q.tint = 1.05f + 0.7f * r5;
				q.pos = gr.World(x, h.Stream.front().pos.y, z) + float3(0, -size * (0.10f + 0.24f * r5), 0);
			}
			else q = Place(gr, mesh, x, z, r4 * TwoPi, size, 1.05f + 0.7f * r5, size * 0.6f, 0.6f, size * 0.10f);
			q.up = m::normalize(q.up + float3(r5 - 0.5f, 0.0f, r4 - 0.5f) * 0.6f);
			out.push_back(q);
		}
		for (int i = 0; i < 12000; i++)
		{
			const float dx = rng.Range(-37.0f, 24.0f), dz = rng.Range(-21.0f, 16.0f);
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next();
			const float x = rock.center.x + dx, z = rock.center.z + dz;
			if (!gr.Inside(x, z)) continue;
			// große, zusammenhängende Polster mit ausgefranstem Rand, nach hinten mehr
			const float f = 0.75f * AntSim::noise::cnoise(float2(x * 0.075f + 8.0f, z * 0.075f + 33.0f)) + 0.35f * AntSim::noise::cnoise(float2(x * 0.23f, z * 0.23f)) + dz / 60.0f + 0.02f;
			if (f < 0.10f + 0.22f * r1) continue;
			bool wet = false;
			for (int k = 0; k < 12 && !wet; k++)
			{
				const float a = TwoPi * (float)k / 12.0f, q = k % 2 ? 3.5f : 1.8f;
				wet = h.Liquid[gr.Column(x + q * std::cos(a), z + q * std::sin(a))] != 0;
			}
			if (wet || h.Liquid[gr.Column(x, z)] != 0) continue;
			float y = rock.center.y + 31.0f, dist = 1.0f; float3 nrm(0, 1, 0);
			bool hit = false;
			for (int q = 0; q < 70 && !hit && y > rock.center.y; q++)
			{
				if (rock.Distance(float3(x, y, z), dist, nrm)) { if (dist < 0.06f) { hit = true; break; } y -= m::max(0.05f, 0.7f * dist); }
				else y -= 1.0f;
			}
			if (!hit || nrm.y < 0.45f || y < gr.Height(x, z) - 2.0f) continue;
			Inst q;
			const bool moos = r2 < 0.35f + 1.2f * f;
			q.mesh = moos ? MoosA + (int)(r3 * 3.999f) : KrumeA + (r3 > 0.5f ? 1 : 0);
			q.scale = moos ? 0.16f + 0.26f * m::saturate(f) + 0.08f * r4 : 0.05f + 0.07f * r4;
			if (gr.Edge(x, z) < q.scale * 6.0f) continue;
			q.pos = gr.World(x, y, z) - float3(0, 0.1f * q.scale, 0);
			q.up = m::normalize(m::lerp(float3(0, 1, 0), nrm, 0.7f));
			q.yaw = r4 * 37.0f; q.tint = 0.7f * r1;
			out.push_back(q);
		}
		// ---- Quelle: Das Wasser kommt unter einem bemoosten Block hervor. Zwei weitere Blöcke liegen am Fuß der Wand
		struct Boulder { float x, z, y, scale, yaw; int mesh; };
		static const Boulder Boulders[] = { { 3.5f, 13.6f, 25.0f, 0.72f, 0.4f, FelsL }, { 11.5f, 13.8f, 23.0f, 0.44f, 2.1f, FelsJ }, { -13.5f, -8.5f, -1.0f, 0.55f, 1.2f, FelsK }, { 18.0f, -8.0f, -1.0f, 0.60f, 4.0f, FelsL } };
		for (const Boulder& b : Boulders)
		{
			Inst q;
			q.mesh = b.mesh; q.scale = b.scale; q.yaw = b.yaw; q.tint = b.y < 0.0f ? 1.5f : 0.5f; // unten im Spritzwasser: nass
			q.pos = gr.World(rock.center.x + b.x, rock.center.y + b.y, rock.center.z + b.z);
			q.up = m::normalize(float3(0.12f, 1.0f, -0.10f));
			out.push_back(q);
		}
		// ---- Farn an der Quelle: kleine Wedel in den Fugen neben und hinter dem Überlauf (Zellen neben der Mitte der Felsstufe)
		struct Frond { float x, z, y, scale; int mesh; };
		static const Frond Fronds[] = { { -2.5f, 11.0f, 24.0f, 0.42f, WedelA }, { 12.5f, 10.5f, 23.0f, 0.36f, WedelB }, { -10.0f, 10.0f, 23.0f, 0.30f, WedelC }, { 17.0f, 7.5f, 20.0f, 0.28f, WedelB }, { -15.0f, -3.0f, 2.0f, 0.26f, WedelB } };
		for (const Frond& f : Fronds)
		{
			const float r1 = rng.Next(), r2 = rng.Next();
			const float x = rock.center.x + f.x, z = rock.center.z + f.z;
			if (!gr.Inside(x, z)) continue;
			Inst q;
			q.mesh = f.mesh; q.scale = f.scale;
			q.pos = gr.World(x, rock.center.y + f.y, z);
			q.up = m::normalize(float3(0.1f * (r1 - 0.5f), 1.0f, -0.35f));
			q.yaw = r1 * TwoPi; q.tint = r2;
			out.push_back(q);
		}
	}

	void Flechten(std::vector<Inst>& all, size_t from)
	{
		for (size_t i = from, n = all.size(); i < n; i++)
		{
			Inst q = all[i];
			if (q.tint > 1.0f) continue; // steht im Spritzwasser
			if (q.mesh >= FelsA && q.mesh <= FelsF) q.mesh += FlechtenA - FelsA;
			else if (q.mesh >= FelsG && q.mesh <= FelsL) q.mesh += FlechtenA + 6 - FelsG;
			else if (q.mesh == Stamm) q.mesh = FlechtenStamm;
			else continue;
			all.push_back(q);
		}
	}

	float MossAt(float fx, float fz) { return AntSim::GroundCover::MossAt(fx, fz); }
	float GravelAt(float fx, float fz) { return AntSim::GroundCover::GravelAt(fx, fz); }

	float Aushub(const AntSim::SimWorld& w, int column, float rand, float& height, float3& up, bool anfang)
	{
		const AntSim::GridInfo& g = w.Soil.Grid;
		auto H = [&](int x, int z) { const int k = x + g.size.x * z; return anfang ? w.Soil.InitialHeight[k] - 1 : w.Soil.HeightMap[k]; };
		const int cx = column % g.size.x, cz = column / g.size.x, mid = H(cx, cz);
		float s = 0, sh = 0, sx = 0, sz = 0, sxx = 0, szz = 0;
		for (int dz = -2; dz <= 2; dz++)
			for (int dx = -2; dx <= 2; dx++)
			{
				const int x = cx + dx, z = cz + dz;
				if (x < 0 || z < 0 || x >= g.size.x || z >= g.size.z) continue;
				const int h = H(x, z);
				if (h < mid - 4 || h > mid + 4) continue;
				const float k = (float)((3 - std::abs(dx)) * (3 - std::abs(dz)));
				s += k; sh += k * (float)(h + 1);
				sx += k * (float)(dx * (h - mid)); sxx += k * (float)(dx * dx);
				sz += k * (float)(dz * (h - mid)); szz += k * (float)(dz * dz);
			}
		height = sh / s;
		const float ax = sxx > 0 ? sx / sxx : 0.0f, az = szz > 0 ? sz / szz : 0.0f;
		up = m::normalize(float3(-ax, 1.0f, -az));
		if (rand <= 0.0f) return 1.0f;

		// Kein Fleck darf in der Luft hängen: Ameisen sind 1 mm hoch, im PC-Lauf 5 lagen schwebende Krümel auf ihren Köpfen. Erst
		// kleiner machen, wo er mehr als gut 1 mm absteht, dann den Rest so weit absenken, dass er höchstens 0,75 mm absteht.
		constexpr int Ringe = 6;
		auto Luft = [&](float r, int k) // so viele Zellen hängt der Fleck dort über der Erde (negativ: steckt darin)
		{
			const float dx = r * std::cos(0.5235988f * (float)k), dz = r * std::sin(0.5235988f * (float)k);
			const int x = cx + (int)std::lround(dx), z = cz + (int)std::lround(dz);
			return x < 0 || z < 0 || x >= g.size.x || z >= g.size.z ? 0.0f : height + ax * dx + az * dz - (float)(H(x, z) + 1);
		};
		float passt = 1.0f, hoch = 0.0f;
		for (int ring = Ringe; ring >= 1; ring--)
			for (int k = 0; k < 12; k++)
			{
				const float luft = Luft(rand * (float)ring / Ringe, k);
				if (luft > 1.25f) passt = m::min(passt, (float)(ring - 1) / Ringe);
				else if (luft < -1.15f) passt = m::min(passt, m::max(0.35f, -1.15f / luft));
			}
		if (passt < 0.3f) return 0.0f;
		for (int ring = 0; ring <= Ringe; ring++)
			for (int k = 0; k < 12; k++) hoch = m::max(hoch, Luft(rand * passt * (float)ring / Ringe, k));
		height -= m::max(0.0f, hoch - 0.75f);
		return passt;
	}

	void Grains(const std::vector<Inst>& all, std::vector<AntSim::GroundGrain>& out)
	{
		// Maße der Formen bei Größe 1 (cm): halbe Breite, halbe Höhe, Mitte über dem Fuß (deko.json, min/max)
		struct Shape { float half, flat, mid; };
		static const Shape Kies[] = { { 0.49f, 0.25f, 0.12f }, { 0.47f, 0.26f, 0.13f }, { 0.47f, 0.26f, 0.13f } };
		static const Shape Krume[] = { { 0.46f, 0.37f, 0.19f }, { 0.49f, 0.385f, 0.17f } };
		static const Shape Splitt[] = { { 0.50f, 0.39f, 0.16f }, { 0.31f, 0.50f, 0.42f }, { 0.50f, 0.24f, 0.26f }, { 0.50f, 0.38f, 0.25f }, { 0.50f, 0.40f, 0.39f } };
		out.clear();
		for (const Inst& q : all)
		{
			if (q.column < 0) continue;
			const Shape* s = q.mesh >= KiesA && q.mesh <= KiesC ? &Kies[q.mesh - KiesA] : q.mesh == KrumeA || q.mesh == KrumeB ? &Krume[q.mesh - KrumeA]
				: q.mesh >= SplittA && q.mesh <= SplittE ? &Splitt[q.mesh - SplittA] : nullptr;
			if (!s || (s->mid + s->flat) * q.scale < 0.03f) continue; // niedriger als 0,3 mm merkt eine Ameise nicht
			AntSim::GroundGrain g;
			g.up = q.up;
			g.center = q.pos + q.up * (s->mid * q.scale);
			g.half = s->half * q.scale; g.flat = s->flat * q.scale;
			g.column = q.column; g.ground = q.ground; g.bury = q.height;
			out.push_back(g);
		}
	}

	namespace { void Wild(const AntSim::SimWorld& w, const Ground& gr, float grass, std::vector<Inst>& out); }

	void Build(const AntSim::SimWorld& w, std::vector<Inst>& out, float grass)
	{
		out.clear();
		if (!w.Habitat.On) return;
		const Ground gr(w);
		const float W = (float)gr.Width(), D = (float)gr.g.size.z;
		Rng rng{ 20261222u };
		const float TwoPi = 6.2831853f;

		// Alte Spielstände haben noch die früheren Steine: dort bleibt auch der Rest wie früher
		bool bio = w.Habitat.Settings && w.Habitat.Settings->biotope;
		for (const AntSim::DecoItem& d : w.Habitat.Deco) if (d.shape <= RindeB) bio = false;
		auto GravelAt = [bio](float fx, float fz) { return bio ? 0.0f : Deko::GravelAt(fx, fz); };

		// ---- feste Steine, Rinden und Zweige, genau wie in der Simulation
		for (const AntSim::DecoItem& d : w.Habitat.Deco)
		{
			Inst i;
			i.mesh = d.shape < AntSim::DecoShape::RockA ? d.shape : d.shape < AntSim::DecoShape::RockG ? FelsA + d.shape - AntSim::DecoShape::RockA : FelsG + d.shape - AntSim::DecoShape::RockG;
			i.pos = gr.World((float)d.cell.x + 0.5f, (float)d.cell.y, (float)d.cell.z + 0.5f);
			i.up = m::normalize(float3(-d.slope.x, 1.0f, -d.slope.y)); // nur Zweige liegen geneigt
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
		if (!bio) for (const Plant& p : Plants)
		{
			const float2 a0 = gr.At(p.x / 20.0f, p.z / 12.0f);
			const float2 at = gr.Keep(a0.x, a0.y, PlantR[p.mesh - CalatheaA] * p.scale * 10.0f * 0.92f);
			if (w.Habitat.HasStream() && (w.Habitat.StreamEdge[gr.Column(at.x, at.y)] < 2.0f || !gr.Free(at.x, at.y, 1.5f))) continue; // steht im Bach oder im Fels
			out.push_back(Place(gr, p.mesh, at.x, at.y, p.yaw, p.scale, rng.Next(), p.height, 0.25f, 0.05f));
		}

		// ---- Moospolster: dicht an dicht, zum Rand hin niedriger und lockerer
		const float NestX = (float)w.Habitat.Nest.x, NestZ = (float)w.Habitat.Nest.z;
		auto NestDist = [&](float cx, float cz) { return m::length(float2(cx - NestX, cz - NestZ)); };
		const AntSim::HabitatItem& Stem = w.Habitat.Item(AntSim::HabitatItem::Plant);
		// Büschel: einzelne Polster von 1 bis 1,5 cm mit niedrigen Stellen dazwischen
		auto Tuft = [](float cx, float cz) { return m::saturate(0.5f + 0.9f * AntSim::noise::cnoise(float2(cx * 0.16f + 71.0f, cz * 0.16f + 23.0f))); };
		// Kuppen und Senken im Polster: Höhe und Farbe wechseln weich über 2–4 cm, wie bei gewachsenem Moos
		auto Hummock = [](float cx, float cz) { return 0.5f + 0.5f * AntSim::noise::cnoise(float2(cx * 0.075f + 11.0f, cz * 0.075f + 5.0f)); };
		const float Step = 2.4f;
		for (float cz = 1.5f; cz < D; cz += Step)
			for (float cx = 1.5f; cx < W; cx += Step)
			{
				const float fx = (cx + rng.Range(-1.6f, 1.6f)) / W, fz = (cz + rng.Range(-1.6f, 1.6f)) / D;
				const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next();
				const float f = MossAt(fx, fz);
				const float s = (0.28f + 0.44f * f) * (0.75f + 0.4f * r2) * (0.75f + 0.6f * Hummock(cx, cz)) * (0.62f + 0.68f * Tuft(cx, cz));
				// am Glas nur die Triebspitzen: die drückt das Material an die Scheibe (M_Deko_polster)
				const float2 a0 = gr.At(fx, fz), at = gr.Keep(a0.x, a0.y, 5.0f * s);
				const float x = at.x, z = at.y;
				if (f < 0.03f + 0.40f * r1 * r1 || NestDist(x, z) < 24.0f) continue;
				if (!gr.Free(x, z, 1.2f)) continue;
				if (m::length(float2(x - Stem.pos.x, z - Stem.pos.z)) < 5.0f) continue;
				out.push_back(Place(gr, MoosA + (int)(r3 * 3.999f), x, z, r4 * TwoPi, s, m::saturate(0.42f + 0.65f * AntSim::noise::cnoise(float2(x * 0.06f, z * 0.06f + 40.0f)) + 0.5f * (r2 - 0.5f)), 0.45f * s, 0.8f, 0.02f));
			}

		// ---- Kies: 1–2,5 mm, dicht geschüttet, am Rand einzelne Körner
		if (!bio) for (int i = 0; i < 42000; i++)
		{
			const float fx = rng.Next(), fz = rng.Next();
			const float2 at = gr.At(fx, fz);
			const float x = at.x, z = at.y;
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
			const float f = GravelAt(fx, fz);
			if (r1 > f * f * 0.9f + 0.006f || NestDist(x, z) < 18.0f) continue;
			if (w.Habitat.HasStream() && w.Habitat.StreamEdge[gr.Column(x, z)] < 11.0f + 5.0f * r2) continue; // am Bach liegen eigene, dunklere Kiesel
			if (!gr.Free(x, z, 0.8f)) continue;
			const float size = 0.10f + 0.13f * r2 * r2 * r2 + 0.05f * f;
			if (gr.Edge(x, z) < size * 5.5f) continue;
			Inst g = Place(gr, r3 < 0.62f ? KiesA : r3 < 0.82f ? KiesB : KiesC, x, z, r4 * TwoPi, size, m::saturate(0.25f + 0.85f * r5), size * 0.6f, 0.7f, size * 0.06f);
			if (f > 0.75f) g.pos.y += size * 0.38f * r5; // zweite Lage
			// Körner liegen kreuz und quer, nicht alle flach
			g.up = m::normalize(g.up + float3(r1 * 40.0f - std::floor(r1 * 40.0f) - 0.5f, 0.0f, r2 * 40.0f - std::floor(r2 * 40.0f) - 0.5f) * 1.1f);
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

		// ---- Sandkörner und Würzelchen auf der offenen Erde, mal dicht, mal fast keine (eigene Zufallsfolge: der Rest bleibt gleich)
		{
			Rng kr{ 77003u };
			for (float cz = 1.2f; cz < D; cz += 2.0f)
				for (float cx = 1.2f; cx < W; cx += 2.0f)
				{
					const float fx = (cx + kr.Range(-1.3f, 1.3f)) / W, fz = (cz + kr.Range(-1.3f, 1.3f)) / D;
					const float r1 = kr.Next(), r2 = kr.Next(), r3 = kr.Next(), r4 = kr.Next(), r5 = kr.Next();
					const float2 at = gr.At(fx, fz);
					const float x = at.x, z = at.y;
					const float clump = 0.5f + 0.5f * AntSim::noise::cnoise(float2(x * 0.055f + 31.0f, z * 0.055f + 13.0f));
					if (r1 > 0.25f + 0.85f * clump || MossAt(fx, fz) > 0.35f || GravelAt(fx, fz) > 0.6f || NestDist(x, z) < 7.0f) continue;
					if (!gr.Free(x, z, 1.8f)) continue;
					const float s = 0.8f + 0.4f * r2;
					if (gr.Edge(x, z) < 2.1f * s) continue;
					out.push_back(Place(gr, KoernerA + (int)(r3 * 3.999f), x, z, r4 * TwoPi, s, r5, 0.05f, 1.0f, 0.002f));
				}
		}

		// ---- Loser Krümelboden: Flecken Stoß an Stoß auf der offenen Erde, darunter schaut stellenweise der Boden hervor.
		// Nur Bild und höchstens 0,4 mm hoch, Ameisen setzen die Füße dazwischen (eigene Zufallsfolge)
		{
			Rng tr{ 51413u };
			for (float cz = 2.0f; cz < D; cz += 4.6f)
				for (float cx = 2.0f; cx < W; cx += 4.6f)
				{
					const float fx = (cx + tr.Range(-1.4f, 1.4f)) / W, fz = (cz + tr.Range(-1.4f, 1.4f)) / D;
					const float r1 = tr.Next(), r2 = tr.Next(), r3 = tr.Next(), r4 = tr.Next(), r5 = tr.Next();
					const float2 at = gr.At(fx, fz);
					const float x = at.x, z = at.y;
					const float clump = 0.5f + 0.5f * AntSim::noise::cnoise(float2(x * 0.045f + 83.0f, z * 0.045f + 47.0f));
					if (r1 > 0.85f + 0.7f * clump || MossAt(fx, fz) > 0.45f || GravelAt(fx, fz) > 0.55f || NestDist(x, z) < 8.0f) continue;
					const float s = 0.85f + 0.3f * r2;
					if (!gr.Free(x, z, 3.0f * s) || gr.Edge(x, z) < 4.0f * s) continue;
					// Wo der Boden sich auf 3 mm zu stark wölbt, stünde der Fleck über
					const float h = gr.Height(x, z), e = 3.0f * s;
					const float2 k(gr.Height(x + e, z) + gr.Height(x - e, z) - 2.0f * h, gr.Height(x, z + e) + gr.Height(x, z - e) - 2.0f * h);
					if (m::max(std::fabs(k.x), std::fabs(k.y)) > 0.9f) continue;
					Inst fleck = Place(gr, TeppichA + (int)(r3 * 2.999f), x, z, r4 * TwoPi, s, r5, 0.05f, 1.0f, 0.004f);
					if (fleck.column >= 0)
					{
						float hoehe;
						fleck.scale *= Aushub(w, fleck.column, Fleckrand(fleck.mesh) * s / gr.g.cell, hoehe, fleck.up, true);
						if (fleck.scale <= 0.0f) continue;
						fleck.pos.y = m::min(fleck.pos.y, gr.g.origin.y + hoehe * gr.g.cell - 0.005f);
					}
					out.push_back(fleck);
				}
		}

		// ---- Zwischen den Flecken, am Fuß der Steine und unter lockerem Moos blieb glatte dunkle Erde stehen: kleinere Flecken füllen sie.
		// Einzelne Lücken bleiben (eigene Zufallsfolge)
		{
			const int nx = (int)W, nz = (int)D;
			std::vector<unsigned char> voll((size_t)(nx * nz), 0);
			// Gedeckt ist nur, wo der ebene Fleck auch über der Erde liegt: Kleine Buckel stießen glatt und dunkel durch ihn hindurch
			auto Decke = [&](float x, float z, float r, const Inst* f)
			{
				for (int j = m::max(0, (int)(z - r)); j <= m::min(nz - 1, (int)(z + r)); j++)
					for (int i = m::max(0, (int)(x - r)); i <= m::min(nx - 1, (int)(x + r)); i++)
					{
						const float2 q((float)i + 0.5f - x, (float)j + 0.5f - z);
						if (q.x * q.x + q.y * q.y > r * r) continue;
						if (f && (f->pos.y - gr.g.origin.y) / gr.g.cell - (f->up.x * q.x + f->up.z * q.y) / f->up.y < gr.Height(x + q.x, z + q.y) - 0.06f) continue;
						voll[(size_t)(i + nx * j)] = 1;
					}
			};
			for (const Inst& i : out)
				if (i.height >= 0.0f && Fleckrand(i.mesh) > 0.0f) { const float3 c = (i.pos - gr.g.origin) / gr.g.cell; Decke(c.x, c.z, Fleckrand(i.mesh) / gr.g.cell * 0.9f * i.scale, &i); }
			Rng lr{ 66029u };
			for (int k = 0; k < 26000; k++)
			{
				const float r1 = lr.Next(), r2 = lr.Next(), r3 = lr.Next(), r4 = lr.Next(), r5 = lr.Next(), r6 = lr.Next();
				const float2 at = gr.At(r1, r2);
				const float x = at.x, z = at.y;
				const int i = (int)x, j = (int)z;
				if (i < 0 || j < 0 || i >= nx || j >= nz || voll[(size_t)(i + nx * j)] || GravelAt(r1, r2) > 0.55f || NestDist(x, z) < 8.0f) continue;
				const float s = 0.30f + 0.32f * r3;
				if (r6 < 0.08f || !gr.Free(x, z, 2.6f * s) || gr.Edge(x, z) < 4.0f * s || w.Habitat.Liquid[gr.Column(x, z)] != 0) { Decke(x, z, 0.8f, nullptr); continue; }
				const float h = gr.Height(x, z), e = m::max(1.0f, 3.0f * s);
				const float2 b(gr.Height(x + e, z) + gr.Height(x - e, z) - 2.0f * h, gr.Height(x, z + e) + gr.Height(x, z - e) - 2.0f * h);
				const float buckel = m::max(std::fabs(b.x), std::fabs(b.y));
				if (buckel > 1.6f) continue;
				const float klein = s * (1.0f - 0.35f * m::saturate(buckel - 0.5f));
				out.push_back(Place(gr, TeppichA + (int)(r4 * 2.999f), x, z, r5 * TwoPi, klein, r6, 0.05f, 1.0f, 0.004f));
				const Inst neu = out.back();
				Decke(x, z, 3.1f * klein, &neu);
				Decke(x, z, 1.4f * klein, nullptr);
			}
		}

		// ---- Vorrat für den Aushub ums Nest: kleinere Flecken, die erst erscheinen, wenn Erde ihre Säule deckt (eigene Zufallsfolge)
		{
			Rng vr{ 90217u };
			for (float cz = 1.5f; cz < D; cz += 2.0f)
				for (float cx = 1.5f; cx < W; cx += 2.0f)
				{
					const float r1 = vr.Next(), r2 = vr.Next(), r3 = vr.Next(), r4 = vr.Next(), r5 = vr.Next();
					const float2 at = gr.At((cx + 2.2f * (r1 - 0.5f)) / W, (cz + 2.2f * (r2 - 0.5f)) / D);
					const float s = 0.42f + 0.33f * r3, nest = NestDist(at.x, at.y);
					if (nest < 3.0f || nest > 60.0f || !gr.Free(at.x, at.y, 2.0f * s) || gr.Edge(at.x, at.y) < 4.0f * s) continue;
					out.push_back(Place(gr, TeppichA + (int)(r4 * 2.999f), at.x, at.y, r5 * TwoPi, s, r1, Vorrat, 1.0f, 0.004f));
				}
		}

		// ---- Die Flecken hören 4 mm vor dem Glas auf: Streifen aus einzelnen Krümeln bis an die Scheibe, mal dicht, mal offen.
		// Kleiner als 0,3 mm hoch, für die Ameisen also kein Hindernis (eigene Zufallsfolge)
		{
			Rng er{ 33091u };
			for (int i = 0; i < 7000; i++)
			{
				const float2 mitte = gr.At(er.Next(), er.Next());
				const float a = TwoPi * er.Next(), r1 = er.Next(), r2 = er.Next(), r3 = er.Next(), r4 = er.Next(), r5 = er.Next();
				// von innen bis an die Scheibe schieben, dann ein Stück zurück
				const float2 rand = gr.Keep(mitte.x + 400.0f * std::cos(a), mitte.y + 400.0f * std::sin(a), 0.3f + 5.2f * r1 * r1);
				const float x = rand.x, z = rand.y;
				const float clump = 0.5f + 0.9f * AntSim::noise::cnoise(float2(x * 0.12f + 5.0f, z * 0.12f + 91.0f));
				if (r2 > 0.35f + 0.65f * clump || !gr.Free(x, z, 0.0f)) continue;
				if (w.Habitat.HasStream() && w.Habitat.StreamEdge[gr.Column(x, z)] < 0.5f) continue;
				const float size = 0.022f + 0.030f * r3 * r3;
				if (gr.Edge(x, z) < size * 5.0f) continue;
				out.push_back(Place(gr, KrumeA + (r4 > 0.5f ? 1 : 0), x, z, r5 * TwoPi, size, r4, size * 0.4f, 0.6f, size * 0.05f));
			}
		}

		// ---- Trockene Fichtennadeln: wenige, zu zweit oder dritt beieinander, eher hinten (eigene Zufallsfolge)
		{
			Rng nr{ 90217u };
			for (int i = 0; i < 40; i++)
			{
				const float fx = nr.Next(), fz = std::sqrt(nr.Next());
				const int zahl = 1 + (int)(nr.Next() * 2.6f);
				const float2 mitte = gr.At(fx, fz);
				for (int k = 0; k < zahl; k++)
				{
					const float r1 = nr.Next(), r2 = nr.Next(), r3 = nr.Next();
					const float x = mitte.x + nr.Range(-7.0f, 7.0f), z = mitte.y + nr.Range(-7.0f, 7.0f), s = 0.8f + 0.35f * r2;
					if (MossAt(fx, fz) > 0.45f || GravelAt(fx, fz) > 0.45f || NestDist(x, z) < 16.0f) continue;
					if (!gr.Free(x, z, 6.0f * s) || gr.Edge(x, z) < 7.5f * s) continue;
					// Nur Bild: 0,4 mm dünn, die Ameisen setzen die Füße darüber
					out.push_back(Place(gr, r3 < 0.5f ? NadelA : NadelB, x, z, r1 * TwoPi, s, r3, 0.03f, 1.0f, 0.004f * s));
				}
			}
		}

		// ---- Rindenstückchen
		for (int i = 0; i < 2600; i++)
		{
			const float fx = rng.Next(), fz = rng.Next();
			const float2 at = gr.At(fx, fz);
			const float x = at.x, z = at.y;
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
			const float clump = 0.5f + 0.5f * AntSim::noise::cnoise(float2(x * 0.05f + 9.0f, z * 0.05f + 77.0f));
			const float back = 0.35f + 0.65f * fz;
			if (r1 > clump * back * 0.42f || GravelAt(fx, fz) > 0.4f || NestDist(x, z) < 22.0f) continue;
			const float size = 0.12f + 0.55f * r2 * r2 * r2;
			if (!gr.Free(x, z, 1.0f) || gr.Edge(x, z) < size * 6.0f) continue;
			// dazwischen einzelne dünne Holzfasern
			const int mesh = r3 < 0.12f ? ZweigC : r3 < 0.56f ? RindenkruemelA : RindenkruemelB;
			const float scale = mesh == ZweigC ? 0.16f + 0.2f * r2 : size;
			if (gr.Edge(x, z) < scale * (mesh == ZweigC ? 11.0f : 6.0f)) continue;
			// Die Fasern stecken bis auf 0,25 mm in der Erde: Sie sind nur Bild, Ameisen laufen sonst durch sie hindurch
			out.push_back(Place(gr, mesh, x, z, r4 * TwoPi, scale, r5, size * 0.15f, 1.0f, mesh == ZweigC ? m::max(0.0f, 0.195f * scale - 0.025f) : 0.0f));
		}

		// ---- Falllaub: trockene Blätter unter und neben den Pflanzen, flach auf der Erde
		for (int i = 0; i < 260; i++)
		{
			if (w.Habitat.HasStream() || AntSim::DecoShape::IsRock(w.Habitat.Deco.empty() ? 0 : w.Habitat.Deco[0].shape)) break;
			const float fx = rng.Next(), fz = rng.Next();
			const float2 at = gr.At(fx, fz);
			const float x = at.x, z = at.y;
			const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
			const float moss = MossAt(fx, fz);
			const float want = (0.1f + 0.9f * fz) * (moss > 0.05f && moss < 0.7f ? 0.55f : 0.16f);
			const float size = 0.45f + 0.65f * r2;
			if (r1 > want || GravelAt(fx, fz) > 0.6f || NestDist(x, z) < 34.0f || !gr.Free(x, z, size * 5.0f) || gr.Edge(x, z) < size * 5.0f) continue;
			out.push_back(Place(gr, LaubA + (int)(r3 * 3.999f), x, z, r4 * TwoPi, size, r5, 0.08f, 1.0f, -0.015f));
		}

		// ---- Um jeden Stein liegt angeschwemmte Erde, am großen wächst Moos hoch: sonst sieht er hingelegt aus
		auto Ring = [&](float cx, float cz, float radius)
		{
			const int n = (int)(radius * 14.0f);
			for (int i = 0; i < n; i++)
			{
				const float a = TwoPi * rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
				float l = radius + 1.0f;
				while (l > 1.0f && !gr.solid[(size_t)gr.Column(cx + l * std::cos(a), cz + l * std::sin(a))]) l -= 0.5f;
				l += 0.3f + 2.2f * r2 * r2;
				const float x = cx + l * std::cos(a), z = cz + l * std::sin(a);
				if (!gr.Inside(x, z) || gr.solid[(size_t)gr.Column(x, z)]) continue;
				const float size = 0.06f + 0.10f * r3 * r3;
				if (gr.Edge(x, z) < size * 7.0f) continue;
				out.push_back(Place(gr, KrumeA + (r4 > 0.5f ? 1 : 0), x, z, r5 * TwoPi, size, r3, size * 0.4f, 0.6f, 0.0f));
			}
		};
		// (Schalen und Futterstein bringen ihren Erdrand mit, siehe mit_erdrand in Tools/Deko/backen.py)
		for (size_t k = 0; k < w.Habitat.Deco.size(); k++)
		{
			const AntSim::DecoItem& d = w.Habitat.Deco[k];
			if (d.shape > RindeB && !AntSim::DecoShape::IsRock(d.shape) && d.shape != AntSim::DecoShape::Trunk) continue;
			const float cx = (float)d.cell.x + 0.5f, cz = (float)d.cell.z + 0.5f;
			Ring(cx, cz, d.radius);
			if (d.shape != SteinPlatte || k >= w.Habitat.DecoBodies.size()) continue;
			// Moosinseln und Erde oben auf der Platte, hinten mehr; Höhe aus der sichtbaren Form
			for (int i = 0; i < 3200; i++)
			{
				const float dx = rng.Range(-d.radius, d.radius), dz = rng.Range(-d.radius, d.radius);
				const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next();
				const float f = 0.75f * AntSim::noise::cnoise(float2(dx * 0.11f + 3.0f, dz * 0.11f + 21.0f)) + dz / d.radius * 0.9f - dx / d.radius * 0.35f + 0.02f;
				if (f < 0.12f + 0.16f * r1) continue;
				const float x = cx + dx, z = cz + dz;
				float y = (float)d.cell.y + 14.0f, dist = 1.0f; float3 nrm(0, 1, 0);
				bool hit = false;
				for (int q = 0; q < 60 && !hit; q++)
				{
					if (w.Habitat.DecoBodies[k].Distance(float3(x, y, z), dist, nrm)) { if (dist < 0.06f) { hit = true; break; } y -= m::max(0.05f, 0.7f * dist); }
					else y -= 1.0f;
				}
				if (!hit || nrm.y < 0.6f || y < (float)d.cell.y + 1.0f) continue;
				const bool moos = r2 < 0.30f + f;
				Inst q;
				q.mesh = moos ? MoosA + (int)(r3 * 3.999f) : KrumeA + (r3 > 0.5f ? 1 : 0);
				q.scale = moos ? 0.20f + 0.22f * m::saturate(f) + 0.08f * r4 : 0.05f + 0.07f * r4;
				q.pos = gr.World(x, y, z) - float3(0, 0.1f * q.scale, 0);
				q.up = m::normalize(m::lerp(float3(0, 1, 0), nrm, 0.7f));
				q.yaw = r4 * 37.0f; q.tint = 0.7f * r1;
				if (gr.Edge(x, z) < q.scale * 6.0f) continue;
				out.push_back(q);
			}
		}
		if (w.Habitat.HasStream()) AlongStream(w, gr, out);
		if (bio) Wild(w, gr, grass, out);
		if (bio) Flechten(out);
		if (bio) // Moos wächst unter einem Blatt, nie hindurch, egal welche Regel es gesetzt hat
		{
			std::vector<float3> laub;
			for (const Inst& q : out) if (q.mesh >= FalllaubA && q.mesh <= FalllaubP) laub.push_back(float3(q.pos.x, 1.0f * q.scale, q.pos.z));
			out.erase(std::remove_if(out.begin(), out.end(), [&](const Inst& q)
			{
				if (q.mesh < MoosA || q.mesh > MoosD) return false;
				for (const float3& b : laub) if ((b.x - q.pos.x) * (b.x - q.pos.x) + (b.z - q.pos.z) * (b.z - q.pos.z) < b.y * b.y) return true;
				return false;
			}), out.end());
		}
		if (bio && w.Habitat.HasStream()) // Wasserfall und Bach bleiben zu sehen: nichts Ausladendes hängt darüber
			out.erase(std::remove_if(out.begin(), out.end(), [&](const Inst& i)
			{
				const bool laub = i.mesh >= FalllaubA && i.mesh <= StreuH;
				const float weit = (laub ? 1.05f : 0.8f) * Ausladung(i.mesh) * i.scale;
				if (weit < 0.25f) return false;
				const float x = (i.pos.x - gr.g.origin.x) / gr.g.cell, z = (i.pos.z - gr.g.origin.z) / gr.g.cell;
				// Sichtgasse vor dem Fall, nach vorn breiter: Halme davor verdecken ihn und nehmen ihm das Licht
				const AntSim::StreamPoint& fall = w.Habitat.Stream.front();
				const float vor = fall.pos.z - z;
				if (weit > 0.35f && i.mesh != AstA && i.mesh != AstB && !laub && vor > -4.0f && vor < 80.0f && m::abs(x - fall.pos.x) < 20.0f + 0.30f * vor) return true;
				if (laub && weit > 0.6f && vor > -4.0f && vor < 45.0f && m::abs(x - fall.pos.x) < 14.0f + 0.30f * vor) return true; // große Blätter liegen nicht vor dem Fall
				return gr.Inside(x, z) && w.Habitat.StreamEdge[gr.Column(x, z)] * gr.g.cell < weit && gr.Height(x, z) < w.Habitat.DecoBodies.back().center.y + 8.0f;
			}), out.end());
	}

	namespace
	{
		/// Biotop: Bäumchen, Farne, Gras und Kräuter, dicht hinten und an den Seiten, frei um das Nest. Nichts wächst auf Stein
		/// oder im Wasser. Vorlage: Tools/Deko/biotop.py, Lage in cm von der Mitte (x rechts, y hinten).
		void Wild(const AntSim::SimWorld& w, const Ground& gr, float grass, std::vector<Inst>& out)
		{
			const float TwoPi = 6.2831853f;
			const AntSim::Habitat& hb = w.Habitat;
			const AntSim::HabitatItem& stem = hb.Item(AntSim::HabitatItem::Plant);
			auto Shore = [&](float x, float z) { return hb.HasStream() ? hb.StreamEdge[gr.Column(x, z)] : 99.0f; };
			auto Nest = [&](float x, float z) { return m::length(float2(x - (float)hb.Nest.x, z - (float)hb.Nest.z)); };
			auto Stem = [&](float x, float z) { return m::length(float2(x - stem.pos.x, z - stem.pos.z)); };
			/// Abstand zum Rand der Futterstellen: dort bleibt es niedrig, sonst sieht man die trinkenden Ameisen nicht
			auto Dish = [&](float x, float z)
			{
				float d = 99.0f;
				for (int kind : { AntSim::HabitatItem::SugarWater, AntSim::HabitatItem::SugarWater2, AntSim::HabitatItem::Water, AntSim::HabitatItem::Protein })
				{
					const AntSim::HabitatItem& it = hb.Item(kind);
					if (it.kind != kind || (kind == AntSim::HabitatItem::Water && hb.HasStream())) continue;
					const float front = z < it.pos.z ? 1.6f : 1.0f; // vor der Schale (zur Kamera hin) mehr
					d = m::min(d, m::length(float2(x - it.pos.x, z - it.pos.z)) / front - it.half.x);
				}
				return d;
			};
			auto At = [&](float x, float y) { return gr.At((x + 10.0f) / 20.0f, (y + 6.0f) / 12.0f); };
			std::vector<float2> moos;
			std::vector<float2> halme;                         // Füße von Gras und Kraut: dort liegt kein Blatt, durch das sie wachsen
			auto Put = [&](int mesh, float x, float z, float yaw, float scale, float tint, float height, float tilt, float dir, float sink)
			{
				Inst q = Place(gr, mesh, x, z, yaw, scale, tint, height, 0.3f, sink);
				q.up = m::normalize(q.up + float3(std::cos(dir), 0.0f, std::sin(dir)) * tilt);
				out.push_back(q);
				if (mesh >= HalmA && mesh <= KrautE) halme.push_back(float2(x, z));
				if ((mesh >= MoosA && mesh <= MoosD) || (mesh >= HalmA && mesh <= KrautE)) moos.push_back(float2(x, z));
			};
			/// Nächster freier Platz um die gewünschte Stelle (Zellen), höchstens 2,5 cm weiter
			auto Spot = [&](float2 at, float r, float edge, float2& found)
			{
				at = gr.Keep(at.x, at.y, edge);
				for (int k = 0; k < 160; k++)
				{
					const float a = 2.39996f * (float)k, l = 2.0f * std::sqrt((float)k);
					found = gr.Keep(at.x + l * std::cos(a), at.y + l * std::sin(a), edge);
					if (gr.Free(found.x, found.y, r) && Shore(found.x, found.y) > 5.0f && Nest(found.x, found.y) > 26.0f && Stem(found.x, found.y) > 8.0f) return true;
				}
				return false;
			};

			std::vector<float2> trees;
			auto Tree = [&](float x, float z) { float d = 99.0f; for (const float2& t : trees) d = m::min(d, m::length(float2(x, z) - t)); return d; };

			// ---- gesetzte große Pflanzen: Platz am Stamm, Abstand zur Scheibe (die Zweigspitzen drückt das Material zurück)
			struct Big { int mesh; float x, y, scale, room, edge; };
			static const Big Bigs[] = {
				// Farn und hohe Halme stehen hinten und an den Seiten, vorn und in der Mitte bleibt der Blick frei. Echte Größen: ein Wedel misst
				// 6 bis 8 cm, ein Halm ist so lang wie der Boden tief ist. Keine Bäumchen und keine Blüten, sie machten daraus ein Modell
				// Unregelmäßig in Gruppen, nicht als Reihe an den Scheiben entlang
				{ WedelA, -8.3f, 3.4f, 1.75f, 1.5f, 8.0f }, { WedelC, -6.3f, 5.0f, 1.25f, 1.5f, 6.0f }, { WedelB, 2.9f, 4.3f, 1.50f, 1.5f, 6.0f }, { WedelA, 9.0f, 1.6f, 1.15f, 1.5f, 7.0f },
				{ HalmE, 1.5f, 4.9f, 1.90f, 1.5f, 5.0f }, { HalmE, 2.2f, 3.4f, 1.45f, 1.5f, 5.0f }, { HalmD, -7.4f, 4.6f, 2.00f, 1.5f, 5.0f },
				{ HalmD, -8.9f, 1.6f, 1.70f, 1.5f, 5.0f }, { HalmE, -5.2f, 3.9f, 1.50f, 1.5f, 5.0f }, { HalmD, -0.8f, 5.2f, 1.60f, 1.5f, 5.0f },
				{ HalmA, -8.8f, -3.0f, 1.50f, 1.5f, 5.0f }, { HalmC, 9.2f, -2.4f, 1.40f, 1.5f, 5.0f },
				{ KrautA, -4.2f, 3.4f, 1.10f, 2.5f, 6.0f }, { KrautC, 3.4f, 3.0f, 1.25f, 2.5f, 6.0f }, { KrautD, -7.8f, 0.8f, 1.00f, 2.5f, 6.0f }, { KrautB, 4.6f, 4.2f, 1.30f, 2.5f, 6.0f } };
			{
				Rng rng{ 2412u };
				for (const Big& b : Bigs)
				{
					const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next();
					float2 at;
					// Hohe Halme brauchen Platz: Dicht am Fels liefen sie mitten durch den Stein
					if (!Spot(At(b.x, b.y), b.mesh >= HalmA && b.mesh <= HalmE ? 9.0f : b.room, b.edge, at) && !Spot(At(b.x, b.y), b.room, b.edge, at)) continue;
					if (b.mesh >= WedelA && b.mesh <= WedelC) trees.push_back(at);
					Put(b.mesh, at.x, at.y, r1 * TwoPi, b.scale, r2, 1.4f * b.scale, 0.07f * r3, r4 * TwoPi, 0.03f);
				}
			}

			// ---- Grasnarbe: Büschel mit Lücken, zur Mitte hin auslaufend
			{
				Rng rng{ 40713u };
				const int Most = 2400, count = m::min(Most, (int)(1200.0f * m::max(0.0f, grass)));
				for (int i = 0; i < count; i++)
				{
					const float x = rng.Range(-9.7f, 9.7f), y = rng.Range(-5.8f, 5.8f);
					const float r1 = rng.Next(), kind = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next(), r6 = rng.Next();
					// Nur die Karte der Bestände entscheidet, wie in der Landschaft: Ein Kranz am Rand entlang sah von oben aus wie ein Beet
					const float mx = (x + 0.3f) / 5.6f, my = (y + 1.6f) / 4.4f, frei = std::sqrt(mx * mx + my * my) + 0.35f * AntSim::noise::cnoise(float2(x * 0.45f, y * 0.45f + 63.0f));
					const float want = (0.05f + 0.95f * Bestand::Gras(float2(x, y))) * m::saturate((frei - 0.55f) * 2.2f);
					if (r1 > want) continue;
					const float2 at = At(x, y);
					const float shore = Shore(at.x, at.y);
					if (Nest(at.x, at.y) < 26.0f || Stem(at.x, at.y) < 6.0f || shore < 5.0f || Tree(at.x, at.y) < 6.5f || Dish(at.x, at.y) < 5.0f || !gr.Free(at.x, at.y, 1.7f)) continue;
					if (shore < 16.0f && r6 < (y < 0.5f ? 0.88f : 0.6f)) continue; // Blick aufs Wasser
					// vor dem Wasserfall bleibt es offen: nur einzelne kurze Büschel
					const bool front = w.Habitat.HasStream() && m::length(at - float2(w.Habitat.Stream.front().pos.x, w.Habitat.Stream.front().pos.z - 6.0f)) < 34.0f;
					if (front && (r6 < 0.80f || kind >= 0.70f)) continue;
					int mesh; float scale, room, height;
					if (kind < 0.70f || (kind < 0.86f && shore < 22.0f)) // am Bach bleibt das Gras kurz
					{
						mesh = GrasA + (int)(r2 * 7.999f); scale = (1.05f + 1.10f * r3) * (front ? 0.6f : y < -1.5f ? 0.75f : 1.0f); room = 1.6f; height = 0.7f;
					}
					else if (kind < 0.86f) { mesh = HalmA + (int)(r2 * 2.999f); scale = 0.95f + 0.75f * r3; room = 1.8f; height = 1.0f; }
					else { mesh = KrautA + (int)(r2 * 4.999f); scale = 0.60f + 0.60f * r3; room = 4.0f; height = 0.5f; }
					if (gr.Edge(at.x, at.y) < room * scale) continue;
					if (mesh >= HalmA && mesh <= HalmE && !gr.Free(at.x, at.y, 8.0f)) continue; // liefe durch den Fels
					Put(mesh, at.x, at.y, r4 * TwoPi, scale, r5, height * scale, 0.20f * r6, r2 * 97.0f, 0.03f);
				}
			}

			// ---- Sode an der vorderen Schnittkante: kurzer dichter Rasen, Moos und Kräutchen bis an die Scheibe, damit die Erde oben
			// nicht wie abgeschnitten endet. Nur ein Streifen von gut 1 cm, der Blick auf das Nest bleibt frei
			if (grass > 0.0f)
			{
				Rng sr{ 90217u };
				const int count = (int)(1150.0f * m::min(1.0f, grass));
				for (int i = 0; i < count; i++)
				{
					const float along = sr.Next(), r0 = sr.Next(), r1 = sr.Next(), r2 = sr.Next(), r3 = sr.Next(), r4 = sr.Next(), r5 = sr.Next();
					const float off = 1.6f + 13.0f * r0 * r0;
					const float2 at = gr.Keep((float)gr.Width() * along, 0.0f, off);
					// Dichte schwankt, reißt aber nie ganz ab; hinten im Streifen dünnt sie aus
					const float dense = 0.72f + 0.55f * AntSim::noise::cnoise(float2(at.x * 0.045f + 7.0f, 2.0f)) - 0.035f * off;
					if (r1 > dense || !gr.Inside(at.x, at.y)) continue;
					if (Nest(at.x, at.y) < 17.0f || Shore(at.x, at.y) < 2.5f || Dish(at.x, at.y) < 5.0f || Stem(at.x, at.y) < 5.0f || !gr.Free(at.x, at.y, 1.0f)) continue;
					const float patch = AntSim::noise::cnoise(float2(at.x * 0.085f + 31.0f, at.y * 0.2f));
					if (r2 < 0.20f + 0.45f * patch) Put(MoosA + (int)(r3 * 3.999f), at.x, at.y, r4 * TwoPi, 0.16f + 0.20f * r5, 0.25f + 0.5f * r1, 0.12f, 0.10f * r5, r4 * 31.0f, 0.02f);
					else if (r2 > 0.95f) Put(KrautA + (int)(r3 * 4.999f), at.x, at.y, r4 * TwoPi, 0.22f + 0.18f * r5, r1, 0.3f, 0.10f, r4 * 31.0f, 0.02f);
					else if (Shore(at.x, at.y) > 8.0f) Put(GrasA + (int)(r3 * 7.999f), at.x, at.y, r4 * TwoPi, 0.26f + 0.34f * r5 * r5 + 0.10f * r1, r1, 0.4f, 0.32f * r5, -1.5708f + 1.2f * (r4 - 0.5f), 0.03f); // nicht über den Bach
				}
			}

			std::vector<float3> laub;                          // Mitte und Halbmesser (Zellen): darunter wächst kein Moos hindurch
			auto UnterLaub = [&](float x, float z)
			{
				for (const float3& b : laub)
					if ((b.x - x) * (b.x - x) + (b.z - z) * (b.z - z) < b.y * b.y) return true;
				return false;
			};
			// ---- Waldboden wie draußen: Laubstreu und einzelne Buchenblätter in echter Größe, Moosmatten nach derselben Karte wie die
			// Landschaft ringsum. Rund um das Nest bleibt die Erde offen, dort soll man graben und laufen sehen (eigene Zufallsfolge)
			{
				Rng lr{ 77317u };
				auto Offen = [&](float x, float z) { return m::saturate((Nest(x, z) - 30.0f) / 30.0f); };
				for (int i = 0; i < 420; i++)
				{
					const float2 at = gr.At(lr.Next(), lr.Next());
					const float r1 = lr.Next(), r2 = lr.Next(), r3 = lr.Next(), r4 = lr.Next(), r5 = lr.Next();
					const float x = at.x, z = at.y;
					const float3 q = gr.World(x, 0.0f, z);
					const float offen = Offen(x, z), s = m::min(m::min(0.34f + 0.60f * r2, 0.022f * (Nest(x, z) - 24.0f)), gr.Edge(x, z) / 37.0f);
					if (r1 > 0.85f * offen * m::max(0.30f, Bestand::Laub(float2(q.x, q.z))) || s < 0.28f) continue;
					if (Shore(x, z) < 26.0f * s || Dish(x, z) < 24.0f * s || Stem(x, z) < 8.0f || !gr.Free(x, z, m::min(8.0f * s, 3.0f)) || gr.Edge(x, z) < 36.9f * s) continue; // nichts hängt als Blech über die Kante
					Put(r3 < 0.6f ? StreuA + 4 + (int)(r3 / 0.6f * 3.999f) : StreuA + (int)((r3 - 0.6f) / 0.4f * 3.999f), x, z, r4 * TwoPi, s, r5, 0.5f * s, 0.05f * r5, r4 * 31.0f, 0.12f * s + 0.02f);
				}
				for (int i = 0; i < 520; i++)
				{
					const float2 at = gr.At(lr.Next(), lr.Next());
					const float r1 = lr.Next(), r2 = lr.Next(), r3 = lr.Next(), r4 = lr.Next(), r5 = lr.Next();
					const float x = at.x, z = at.y;
					const float3 q = gr.World(x, 0.0f, z);
					const float s = 0.40f + 0.52f * r2 * r2;
					if (r1 > 0.55f * Offen(x, z) * (0.12f + 0.88f * Bestand::Laub(float2(q.x, q.z)))) continue;
					if (Shore(x, z) < 6.0f || Dish(x, z) < 10.0f || Stem(x, z) < 8.0f || !gr.Free(x, z, 6.5f * s) || gr.Edge(x, z) < 5.0f) continue;   // nicht im Stein stecken
					bool halm = false;
					for (const float2& h : halme) halm = halm || (h.x - x) * (h.x - x) + (h.y - z) * (h.y - z) < 64.0f * s * s;
					if (halm) continue;
					laub.push_back(float3(x, 9.0f * s, z));
					Put(FalllaubA + (int)(r3 * 15.999f), x, z, r4 * TwoPi, s, r5, 0.5f * s, 0.30f * r5, r4 * 31.0f, -0.04f - 0.12f * r2);
				}
				for (int i = 0; i < 2600; i++)
				{
					const float2 at = gr.At(lr.Next(), lr.Next());
					const float r1 = lr.Next(), r2 = lr.Next(), r3 = lr.Next(), r4 = lr.Next(), r5 = lr.Next();
					const float x = at.x, z = at.y;
					const float3 q = gr.World(x, 0.0f, z);
					const float dicht = Bestand::Moos(float2(q.x, q.z)) * m::saturate((Nest(x, z) - 24.0f) / 14.0f);
					if (r1 > dicht || Shore(x, z) < 2.0f || Dish(x, z) < 6.0f || Stem(x, z) < 5.0f || !gr.Free(x, z, 1.0f)) continue;
					if (UnterLaub(x, z)) continue;
					const float s = (0.26f + 0.30f * r2) * (0.55f + 0.55f * dicht);
					Put(MoosA + (int)(r3 * 3.999f), x, z, r4 * TwoPi, s, 0.25f + 0.5f * r5, 0.45f * s, 0.14f * r5, r4 * 31.0f, 0.04f * s);
				}
			}

			// ---- Offene Erde um das Nest: nicht kahl, aber niedrig. Inselchen aus Moos, Keimlingen, Steinchen und Laubstücken,
			// dazwischen bleibt Erde frei zum Graben und Laufen
			{
				Rng rng{ 60611u };
				for (int i = 0; i < 26; i++)
				{
					const float2 mid = At(rng.Range(-6.6f, 6.6f), rng.Range(-5.2f, 2.6f));
					const float kind = rng.Next(), wide = rng.Range(2.5f, 7.0f);
					const int n = 4 + (int)(rng.Next() * 7.0f);
					for (int k = 0; k < n; k++)
					{
						const float a = TwoPi * rng.Next(), l = wide * std::sqrt(rng.Next());
						const float r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
						const float x = mid.x + l * std::cos(a), z = mid.y + l * std::sin(a);
						if (!gr.Inside(x, z)) continue;
						const float nest = Nest(x, z);
						if (nest < 15.0f || Shore(x, z) < 4.0f || Dish(x, z) < 5.0f || Stem(x, z) < 6.0f) continue;
						int mesh; float s, room, height, sink = 0.02f;
						if (kind < 0.45f && r1 < 0.62f) { mesh = MoosA + (int)(r2 * 3.999f); s = 0.16f + 0.26f * r3; room = 5.0f * s; height = 0.45f * s; }
						else if (r1 < 0.34f) // Keimlinge: einzelne kurze Halme und Blättchen
						{
							if (nest < 19.0f || grass <= 0.0f) continue;
							mesh = r2 < 0.75f ? GrasF + (int)(r2 * 3.999f) : KrautA + (int)(r3 * 1.999f);
							s = r2 < 0.75f ? 0.40f + 0.35f * r3 : 0.26f + 0.16f * r5; room = 5.0f * s; height = 0.8f * s;
						}
						else if (r1 < 0.92f) { mesh = SplittA + (int)(r2 * 4.999f); s = 0.07f + 0.30f * r3 * r3 * r3; room = 1.0f + 3.0f * s; height = 0.25f * s; }
						else
						{
							if (nest < 24.0f) continue;
							mesh = FalllaubA + (int)(r2 * 15.999f); s = 0.45f + 0.35f * r3; room = 2.5f; height = 0.3f; sink = -0.03f;
						}
						if (!gr.Free(x, z, room) || gr.Edge(x, z) < 7.0f * s) continue;
						if (mesh < SplittA || mesh > SplittE)
						{
							bool belegt = UnterLaub(x, z);
							if (mesh >= FalllaubA) for (const float2& h : moos) belegt = belegt || (h.x - x) * (h.x - x) + (h.y - z) * (h.y - z) < 81.0f * s * s;
							if (belegt) continue;
							if (mesh >= FalllaubA) laub.push_back(float3(x, 9.0f * s, z));
						}
						Put(mesh, x, z, r4 * TwoPi, s, r5, height, mesh >= SplittA && mesh <= SplittE ? 0.5f * r5 : 0.0f, r1 * 77.0f, sink);
					}
				}
			}

			// ---- Rand der Futterstellen: Steinchen und hinten etwas Moos nehmen dem Stein den glatten Umriss
			{
				Rng rr{ 33391u };
				for (int kind : { AntSim::HabitatItem::SugarWater, AntSim::HabitatItem::SugarWater2, AntSim::HabitatItem::Protein })
				{
					const AntSim::HabitatItem& it = hb.Item(kind);
					if (it.kind != kind) continue;
					for (int i = 0; i < 34; i++)
					{
						const float a = TwoPi * rr.Next(), r1 = rr.Next(), r2 = rr.Next(), r3 = rr.Next(), r4 = rr.Next(), r5 = rr.Next();
						const bool moss = i % 4 == 3;
						if (moss && std::sin(a) < 0.1f) continue; // vorn bleibt der Blick auf die Ameisen frei
						const float s = moss ? 0.14f + 0.14f * r2 : 0.05f + 0.16f * r2 * r2;
						float l = it.half.x + 3.0f;
						while (l > 1.0f && gr.Free(it.pos.x + l * std::cos(a), it.pos.z + l * std::sin(a), 0.0f)) l -= 0.25f;
						l += 0.3f + (moss ? 1.5f : 2.6f) * r1;
						const float x = it.pos.x + l * std::cos(a), z = it.pos.z + l * std::sin(a);
						if (!gr.Free(x, z, 0.0f) || gr.Edge(x, z) < 7.0f * s || Shore(x, z) < 1.0f) continue;
						if (moss) Put(MoosA + (int)(r3 * 3.999f), x, z, r4 * TwoPi, s, 0.25f + 0.5f * r5, 0.45f * s, 0.0f, 0.0f, 0.02f);
						else Put(SplittA + (int)(r3 * 4.999f), x, z, r4 * TwoPi, s, r5, 0.25f * s, 0.5f * r5, r1 * 77.0f, 0.06f * s);
					}
				}
			}

			// ---- Am Fuß der Felsen: abgewitterter Splitt und Moos, das in den Ritzen Halt findet
			Rng rng{ 81239u };
			for (const AntSim::DecoItem& d : hb.Deco)
			{
				if (!AntSim::DecoShape::IsRock(d.shape) && d.shape != AntSim::DecoShape::Trunk) continue;
				const float cx = (float)d.cell.x + 0.5f, cz = (float)d.cell.z + 0.5f;
				const int n = (int)(d.radius * 2.4f);
				for (int i = 0; i < n * 2; i++)
				{
					const float a = TwoPi * rng.Next(), r1 = rng.Next(), r2 = rng.Next(), r3 = rng.Next(), r4 = rng.Next(), r5 = rng.Next();
					const bool moss = i % 2 == 1;
					// vom Rand der Form aus nach außen
					float l = d.radius + 1.0f;
					while (l > 1.0f && !gr.solid[(size_t)gr.Column(cx + l * std::cos(a), cz + l * std::sin(a))]) l -= 0.5f;
					l += moss ? 1.2f + 5.0f * r1 * r1 : 0.8f + 11.0f * r1 * r1;
					const float x = cx + l * std::cos(a), z = cz + l * std::sin(a);
					if (Shore(x, z) < 3.0f || Nest(x, z) < 22.0f || Stem(x, z) < 5.0f) continue;
					if (moss)
					{
						const float s = 0.22f + 0.38f * r2;
						if (!gr.Free(x, z, 0.8f) || gr.Edge(x, z) < 5.0f * s) continue;
						Put(MoosA + (int)(r3 * 3.999f), x, z, r4 * TwoPi, s, 0.25f + 0.5f * r5, 0.45f * s, 0.0f, 0.0f, 0.02f);
					}
					else
					{
						const float s = 0.14f + 0.50f * r2 * r2 * r2 * r2;
						if (!gr.Free(x, z, 1.0f + 3.0f * s) || gr.Edge(x, z) < 7.0f * s) continue;
						Put(SplittA + (int)(r3 * 4.999f), x, z, r4 * TwoPi, s, r5, 0.25f * s, 0.5f * r5, r1 * 77.0f, (0.04f + 0.06f * r3) * s); // eingegraben, nicht hingelegt
					}
				}
			}

			// ---- Streu: Nadeln, Blattstücke, Rinde und Reisig sammeln sich in Nestern, wo der Wind sie liegen lässt: am Fuß der
			// Felsen, unter den Bäumchen und zwischen dem Gras. Um das Nest bleibt es frei.
			// Nur Bild und flach eingesunken wie die übrigen Nadeln und Fasern (eigene Zufallsfolge)
			{
				Rng lr{ 118801u };
				/// Nähe zu einem Stein (1 = daneben, 0 = weiter als 8 mm)
				auto Wall = [&](float x, float z)
				{
					for (int k = 1; k <= 4; k++)
						for (int a = 0; a < 8; a++)
						{
							const float wx = x + 2.0f * (float)k * std::cos(0.7854f * (float)a), wz = z + 2.0f * (float)k * std::sin(0.7854f * (float)a);
							if (gr.Inside(wx, wz) && gr.solid[(size_t)gr.Column(wx, wz)]) return 1.0f - 0.22f * (float)(k - 1);
						}
					return 0.0f;
				};
				for (int i = 0; i < 42000; i++)
				{
					const float2 at = gr.At(lr.Next(), lr.Next());
					const float r1 = lr.Next(), r2 = lr.Next(), r3 = lr.Next(), r4 = lr.Next(), r5 = lr.Next(), kind = lr.Next();
					const float x = at.x, z = at.y, nest = Nest(x, z);
					if (nest < 24.0f || Shore(x, z) < 3.0f || Dish(x, z) < 3.0f || Stem(x, z) < 4.0f || !gr.Inside(x, z)) continue;
					const float tree = m::saturate(1.0f - Tree(x, z) / 26.0f);
					const float heap = m::saturate(1.5f * AntSim::noise::cnoise(float2(x * 0.075f + 140.0f, z * 0.075f + 12.0f)) - 0.15f);
					// Wo weder Laub noch Moos liegt, ist Waldboden trotzdem nie glatt
					const float3 ort = gr.World(x, 0.0f, z);
					const float kahl = m::saturate(1.0f - Bestand::Laub(float2(ort.x, ort.z)) - Bestand::Moos(float2(ort.x, ort.z)));
					const float want = 0.18f + 0.22f * kahl + 0.50f * heap + 0.40f * Wall(x, z) * (0.3f + heap) + 0.75f * tree * tree;
					if (r1 > want * m::saturate((nest - 20.0f) / 14.0f)) continue;
					int mesh; float s, room, sink, height = 0.03f;
					if (kind < 0.30f + 0.50f * tree) { mesh = r2 < 0.5f ? NadelA : NadelB; s = 0.55f + 0.60f * r3; room = 6.6f * s; sink = (0.010f * r5 - 0.004f) * s; }
					else if (kind < 0.74f + 0.10f * tree) { mesh = r2 < 0.5f ? RindenkruemelA : RindenkruemelB; s = 0.10f + 0.45f * r3 * r3; room = 5.0f * s; sink = 0.03f * s; height = 0.05f; }
					else if (kind < 0.94f) { mesh = r2 < 0.5f ? RindenkruemelA : RindenkruemelB; s = 0.08f + 0.34f * r3 * r3; room = 5.0f * s; sink = 0.02f * s; }
					else { mesh = ZweigC; s = 0.18f + 0.35f * r3; room = 9.5f * s; sink = m::max(0.0f, 0.195f * s - 0.035f); }
					if (!gr.Free(x, z, m::min(room, 3.5f)) || gr.Edge(x, z) < room + 0.3f) continue;
					// lange Teile dürfen nicht in den Stein ragen
					const float yaw = r4 * TwoPi;
					bool hits = false;
					if (mesh == NadelA || mesh == NadelB || mesh == ZweigC)
						for (float l = -room; l <= room && !hits; l += 1.0f) hits = !gr.Free(x - l * std::sin(yaw), z + l * std::cos(yaw), 0.0f);
					if (hits) continue;
					Put(mesh, x, z, yaw, s, r5, height, 0.10f * r2, r1 * 211.0f, sink);
				}
			}
		}
	}
}
