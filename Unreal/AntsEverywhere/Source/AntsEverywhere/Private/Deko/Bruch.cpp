#include "Bruch.h"
#include <algorithm>
#include <cmath>

using AntSim::float2;
using AntSim::float3;
using AntSim::int3;

namespace Deko
{
	namespace
	{
		namespace sm = AntSim::math;

		struct BruchRng
		{
			uint32_t s;
			BruchRng(int a, int b)
			{
				s = (uint32_t)a * 374761393u + (uint32_t)b * 668265263u + 91u;
				s = (s ^ (s >> 13)) * 1274126177u;
				s = (s ^ (s >> 16)) | 1u;
				Next(); Next();
			}
			float Next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) * (1.0f / 16777216.0f); }
			float Range(float a, float b) { return a + (b - a) * Next(); }
		};

		/// Bruchfläche in Zellen: quer u, hoch y, Tiefe ab der Scheibe.
		struct Face
		{
			const AntSim::SimWorld& w;
			const AntSim::NestWindow& win;
			AntSim::GridInfo g;

			Face(const AntSim::SimWorld& world, const AntSim::NestWindow& nw) : w(world), win(nw), g(world.Soil.Grid) {}

			float Cell(int u, int y) const
			{
				u = std::min(std::max(u, 0), win.U - 1); y = std::min(std::max(y, 0), win.Y - 1);
				return win.Open[(size_t)u + (size_t)y * win.U] * (1.0f / AntSim::CutInfo::OpenUnit);
			}
			float Depth(float u, float y) const
			{
				const float a = u - 0.5f, b = y - 0.5f;
				const int i = (int)std::floor(a), j = (int)std::floor(b);
				const float fx = a - i, fy = b - j;
				return (Cell(i, j) * (1 - fx) + Cell(i + 1, j) * fx) * (1 - fy) + (Cell(i, j + 1) * (1 - fx) + Cell(i + 1, j + 1) * fx) * fy;
			}
			/// Sim-Punkt (cm) zu quer, hoch, Tiefe (alles in Zellen)
			float3 At(float u, float y, float d) const
			{
				const float X = (float)g.size.x, Z = (float)g.size.z;
				const float3 c = win.Side == 0 ? float3(u, y, d) : win.Side == 1 ? float3(d, y, u) : win.Side == 2 ? float3(u, y, Z - d) : float3(X - d, y, u);
				return g.origin + c * g.cell;
			}
			/// Normale zur Kamera hin; steep = Betrag der Steigung
			float3 Normal(float u, float y, float& steep) const
			{
				const float du = 0.5f * (Depth(u + 1, y) - Depth(u - 1, y)), dy = 0.5f * (Depth(u, y + 1) - Depth(u, y - 1));
				steep = std::sqrt(du * du + dy * dy);
				const float3 n = win.Side == 0 ? float3(du, dy, -1) : win.Side == 1 ? float3(-1, dy, du) : win.Side == 2 ? float3(du, dy, 1) : float3(1, dy, du);
				return sm::normalizesafe(n, float3(0, 1, 0));
			}
			/// Liegt hinter der Fläche wirklich Erde (keine Kammer, kein Gang, kein Stein)?
			bool Soil(float u, float y, float d) const
			{
				for (int k = 0; k < 2; k++)
				{
					const int3 p = g.WorldToCell(At(u, y, d + 0.6f + k));
					if (!g.InBounds(p)) return false;
					const AntSim::byte t = w.Soil.Cells[g.Index(p)];
					if (t == AntSim::CellType::Air || t == AntSim::CellType::Solid) return false;
				}
				return true;
			}
			/// Oberkante des Bodens über der Stelle (Zellen)
			int Top(float u, float d) const
			{
				const int3 p = sm::clamp(g.WorldToCell(At(u, 0.5f, d)), int3::zero(), g.size - 1);
				return w.Soil.InitialHeight[p.x + g.size.x * p.z];
			}
		};

		void Tube(const Root& q, RootMesh& m)
		{
			constexpr int Ring = 6;
			const int n = (int)q.at.size();
			if (n < 3) return;
			const int base = (int)m.pos.size();
			float3 side = float3(0, 0, 0);
			float len = 0.0f;
			for (int i = 0; i < n; i++)
			{
				const float3 t = sm::normalizesafe(q.at[std::min(i + 1, n - 1)] - q.at[std::max(i - 1, 0)], float3(0, -1, 0));
				if (i == 0) side = std::fabs(t.x) < 0.8f ? float3(1, 0, 0) : float3(0, 0, 1);
				else len += sm::length(q.at[i] - q.at[i - 1]);
				side = sm::normalizesafe(side - t * sm::dot(side, t), float3(1, 0, 0));
				const float3 up = sm::cross(t, side);
				for (int k = 0; k <= Ring; k++)
				{
					const float a = 6.2831853f * (float)k / Ring;
					const float3 o = side * std::cos(a) + up * std::sin(a);
					m.pos.push_back(q.at[i] + o * q.r[i]);
					m.nrm.push_back(o);
					m.uv.push_back(float2((float)k / Ring, len * 0.5f));
				}
			}
			for (int i = 0; i + 1 < n; i++)
			for (int k = 0; k < Ring; k++)
			{
				const int a = base + i * (Ring + 1) + k, b = a + Ring + 1;
				const int six[6] = { a, a + 1, b, a + 1, b + 1, b };
				m.idx.insert(m.idx.end(), six, six + 6);
			}
		}

		/// Läuft auf der Bruchfläche nach unten, hängt über Löchern frei und wird zur Spitze hin dünner.
		void Grow(const Face& f, BruchRng& rng, float u, float y, float dir, float r, int steps, int depth, RootMesh& m)
		{
			Root q;
			float d = f.Depth(u, y), bend = 0.0f;
			for (int i = 0; i < steps; i++)
			{
				if (y < 2.0f || u < 2.0f || u > f.win.U - 2.0f) break;
				const float o = f.Depth(u, y);
				if (o < 1.0f) break;                          // am Rand der Öffnung verschwindet sie in der Erde
				d = std::min(o, d + std::min(std::max(o - d, -1.2f), 0.7f));
				const float t = (float)i / steps, rr = r * (1.0f - 0.8f * t);
				q.at.push_back(f.At(u, y, d - rr / f.g.cell * 0.4f));
				q.r.push_back(rr);
				bend = 0.72f * bend + rng.Range(-0.24f, 0.24f);
				dir += bend * 0.6f - dir * 0.06f;             // zieht immer wieder nach unten
				u += std::sin(dir) * 1.1f;
				y -= std::cos(dir) * 1.1f;
				if (depth < 2 && i > 4 && rng.Next() < 0.10f)
					Grow(f, rng, u, y, dir + (rng.Next() < 0.5f ? -1.0f : 1.0f) * rng.Range(0.5f, 1.1f), rr * rng.Range(0.4f, 0.65f), (int)((steps - i) * rng.Range(0.3f, 0.7f)), depth + 1, m);
			}
			Tube(q, m);
		}
	}

	void BuildBruch(const AntSim::SimWorld& w, const AntSim::NestWindow& win, Bruch& out)
	{
		out.loose.clear();
		out.roots = RootMesh();
		if (win.Open.empty() || win.NestColumns == 0) return;
		const Face f(w, win);

		for (int y = 2; y < win.Y - 2; y++)
		for (int u = 2; u < win.U - 2; u++)
		{
			if (f.Cell(u, y) < 1.5f) continue;
			BruchRng rng(u + 13, y);
			const float a = u + rng.Next(), b = y + rng.Next(), pick = rng.Next();
			const float d = f.Depth(a, b);
			float steep;
			const float3 n = f.Normal(a, b, steep);
			// An Kammern springt die Tiefe: dort nichts ankleben. Steile Stellen sind länger, als sie von vorn aussehen.
			if (steep > 3.5f || !f.Soil(a, b, d)) continue;
			const float area = std::sqrt(1.0f + steep * steep), flat = std::max(0.0f, n.y);
			const float p = pick / area;
			Inst q;
			float sink = 0.0f;
			q.yaw = rng.Range(0.0f, 6.2831853f);
			q.tint = rng.Next();
			q.up = sm::normalizesafe(n + float3(rng.Range(-0.2f, 0.2f), rng.Range(-0.2f, 0.2f), rng.Range(-0.2f, 0.2f)), n);
			const float big = rng.Next();
			if (p < 0.075f) { q.mesh = KoernerA + (int)(rng.Next() * 3.999f); q.scale = rng.Range(0.7f, 1.15f); sink = 0.012f; }
			else if (p < 0.14f + 0.06f * flat) { q.mesh = KrumeA + (rng.Next() > 0.5f ? 1 : 0); q.scale = 0.05f + 0.30f * big * big * big * big + 0.05f * big; sink = 0.22f * q.scale; }
			else if (p > 0.40f && p < 0.4045f) { q.mesh = KiesA + (int)(rng.Next() * 2.999f); q.scale = 0.06f + 0.44f * big * big * big * big; sink = 0.17f * q.scale; }
			else if (p > 0.60f && p < 0.604f) { q.mesh = rng.Next() < 0.5f ? RindenkruemelA : RindenkruemelB; q.scale = 0.12f + 0.3f * big * big; sink = 0.01f; }
			else continue;
			q.pos = f.At(a, b, d) - n * sink;
			out.loose.push_back(q);
		}

		// Wurzeln: aus der Grasnarbe, dichter und dicker oben; einige feine kommen weiter unten aus der Erde
		for (int u = 3; u < win.U - 3; u++)
		{
			BruchRng rng(u, 7001);
			if (rng.Next() < 0.30f)
			{
				const int top = f.Top((float)u, f.Cell(u, win.Y - 1));
				float y = (float)std::min(top, win.Y - 1) - rng.Range(1.0f, 9.0f);
				if (y > 3.0f && f.Depth((float)u, y) > 3.0f)
					Grow(f, rng, (float)u, y, rng.Range(-0.5f, 0.5f), 0.017f + 0.045f * std::pow(rng.Next(), 3.0f), (int)rng.Range(14.0f, 62.0f), 0, out.roots);
			}
		}
		for (int y = 6; y < win.Y - 12; y++)
		for (int u = 3; u < win.U - 3; u++)
		{
			if (f.Cell(u, y) < 4.0f) continue;
			BruchRng rng(u, y + 9001);
			if (rng.Next() > 0.0018f) continue;
			if (!f.Soil((float)u, (float)y, f.Depth((float)u, (float)y))) continue;
			Grow(f, rng, (float)u, (float)y, rng.Range(-1.3f, 1.3f), rng.Range(0.009f, 0.022f), (int)rng.Range(8.0f, 30.0f), 1, out.roots);
		}
	}
}
