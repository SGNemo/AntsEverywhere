#include "Bruch.h"
#include "Erdwand.h"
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
			const BruchBoden& w;
			const AntSim::NestWindow& win;
			AntSim::GridInfo g;

			Face(const BruchBoden& soil, const AntSim::NestWindow& nw) : w(soil), win(nw), g(soil.Grid) {}

			float Cell(int u, int y) const
			{
				u = std::min(std::max(u, 0), win.U - 1); y = std::min(std::max(y, 0), win.Y - 1);
				// wie das Mesh: die Bruchfläche ist seitlich je Tiefe versetzt (CutInfo::OpenAt)
				float open = win.Open[(size_t)u + (size_t)y * win.U] * (1.0f / AntSim::CutInfo::OpenUnit);
				if (open <= 0.0f) return open;
				for (int k = 0; k < 3; k++)
				{
					const float next = AntSim::CutInfo::OpenAt(win.Open.data(), win.U, u, y, (int)open) * (1.0f / AntSim::CutInfo::OpenUnit);
					if (next <= open + 0.05f) break;
					open = next;
				}
				return open;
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
					const AntSim::byte t = w.Cells[g.Index(p)];
					if (t == AntSim::CellType::Air || t == AntSim::CellType::Solid) return false;
				}
				return true;
			}
			/// Haufen: 0 = kahl, 1 = dicht. Lose Teile sammeln sich auf Absätzen und in Mulden, dazwischen bleibt Erde frei.
			float Heap(int u, int y, float flat) const
			{
				float s = 0.0f, a = 0.6f;
				for (int o = 0; o < 2; o++, a = 0.4f)
				{
					const float k = o == 0 ? 1.0f / 13.0f : 1.0f / 4.7f, x = u * k + 5.0f * o, z = y * k;
					const int i = (int)std::floor(x), j = (int)std::floor(z);
					float fx = x - i, fz = z - j;
					fx = fx * fx * (3 - 2 * fx); fz = fz * fz * (3 - 2 * fz);
					auto dice = [&](int p, int q) { BruchRng r(p + 4001 + 977 * o, q); return r.Next(); };
					s += a * ((dice(i, j) * (1 - fx) + dice(i + 1, j) * fx) * (1 - fz) + (dice(i, j + 1) * (1 - fx) + dice(i + 1, j + 1) * fx) * fz);
				}
				s = std::min(std::max((s - 0.40f) / 0.28f, 0.0f), 1.0f);
				return std::min(1.0f, 0.12f + 0.88f * s * s * (3 - 2 * s) + 0.5f * flat);
			}
			/// Unterkante der Grassode: erste Höhe unter der Oberfläche, in der die Öffnung wirklich offen ist
			float Under(float u, float top) const
			{
				for (int k = 0; k < 16; k++) if (Depth(u, top - k) > 3.2f) return top - k;
				return -1.0f;
			}
			/// Oberkante des Bodens über der Stelle (Zellen)
			int Top(float u, float d) const
			{
				const int3 p = sm::clamp(g.WorldToCell(At(u, 0.5f, d)), int3::zero(), g.size - 1);
				return w.InitialHeight[p.x + g.size.x * p.z];
			}
		};

		/// Höhe der Vorlage bei Größe 1 (cm)
		float Tall(int mesh) { return mesh == KieselA ? 0.35f : mesh == KieselC ? 0.185f : 0.60f; }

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
		void Grow(const Face& f, BruchRng& rng, float u, float y, float dir, float r, int steps, int depth, RootMesh& m, bool glass = false)
		{
			Root q;
			const float phase = rng.Range(0.0f, 6.28f), wave = rng.Range(0.45f, 0.9f);
			float d = f.Depth(u, y), bend = 0.0f;
			for (int i = 0; i < steps; i++)
			{
				if (y < 2.0f || u < 2.0f || u > f.win.U - 2.0f) break;
				const float o = f.Depth(u, y);
				if (glass ? o > 1.0f || y > f.Top(u, 0.5f) - 1.0f : o < 1.0f) break; // am Rand der Öffnung verschwindet sie in der Erde
				bool room = false;                            // vor Kammern endet sie, sonst hängen Fäden vor den Tieren
				for (int k = 0; !glass && k < 8 && !room; k++) room = !f.Soil(u + 2.2f * std::cos(0.7854f * k), y + 2.2f * std::sin(0.7854f * k), f.Depth(u + 2.2f * std::cos(0.7854f * k), y + 2.2f * std::sin(0.7854f * k)));
				if (room) break;
				d = std::min(o, d + std::min(std::max(o - d, -1.2f), 2.6f)); // liegt an der Wand an, frei hing sie wie ein Kabel davor
				const float t = (float)i / steps, rr = r * (1.0f - 0.8f * t) * rng.Range(0.8f, 1.25f); // knotig
				// kommt aus der Erde heraus und taucht unterwegs immer wieder halb hinein
				const float in = std::max(0.0f, 5.0f - 1.5f * i) + rr / f.g.cell * (0.9f * std::sin(wave * i + phase) - 0.1f);
				q.at.push_back(f.At(u, y, glass ? d - rr / f.g.cell * 0.4f : d + in));
				q.r.push_back(rr);
				bend = 0.72f * bend + rng.Range(-0.24f, 0.24f);
				dir += bend * 0.6f - dir * 0.06f;             // zieht immer wieder nach unten
				u += std::sin(dir) * 1.1f;
				y -= std::cos(dir) * 1.1f;
				if (depth < 2 && i > 4 && rng.Next() < 0.16f)
					Grow(f, rng, u, y, dir + (rng.Next() < 0.5f ? -1.0f : 1.0f) * rng.Range(0.5f, 1.1f), rr * rng.Range(0.4f, 0.65f), (int)((steps - i) * rng.Range(0.3f, 0.7f)), depth + 1, m, glass);
			}
			// Beide Enden stecken in der Erde und laufen dünn aus: abgeschnitten lagen sie wie Streichhölzer auf der Wand
			const size_t n = q.at.size();
			if (n < 6) return;
			const float3 into = f.At(0, 0, 1) - f.At(0, 0, 0);
			for (size_t k = 0; k < 4; k++)
			{
				if (!glass) q.at[n - 1 - k] = q.at[n - 1 - k] + into * (3.4f - 1.0f * (float)k);
				q.r[n - 1 - k] *= 0.25f + 0.2f * (float)k;
				q.r[k] *= 0.4f + 0.15f * (float)k;
			}
			Tube(q, m);
		}
	}

	void BuildBruch(const AntSim::SimWorld& w, const AntSim::NestWindow& win, Bruch& out)
	{
		BuildBruch(BruchBoden{ w.Soil.Grid, w.Soil.Cells, w.Soil.InitialHeight, w.Soil.HeightMap }, win, out);
	}

	void BuildBruch(const BruchBoden& w, const AntSim::NestWindow& win, Bruch& out)
	{
		const auto NearRoom = [&](float u, float y, float gap) {
			for (const AntSim::NestWindow::Room& r : win.Rooms)
				if (u > r.u0 - gap && u < r.u1 + 1 + gap && y > r.y0 - gap && y < r.y1 + 1 + 1.6f * gap) return true;
			return false;
		};
		out.loose.clear();
		out.roots = RootMesh();
		if (win.Open.empty() || win.NestColumns == 0) return;
		const Face f(w, win);
		// Krümel und Körner nehmen die Farbe der Erde, auf der sie liegen: Einheitlich gefärbt wirkten sie aufgestreut (Prüfer, Lauf 1 bis 4)
		const WandFarbe Farbe(w.Grid, w.InitialHeight, win.Side);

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
			const float p = pick / area, heap = f.Heap(u, y, flat);
			Inst q;
			float sink = 0.0f;
			q.yaw = rng.Range(0.0f, 6.2831853f);
			q.tint = rng.Next();
			q.up = sm::normalizesafe(n + float3(rng.Range(-0.2f, 0.2f), rng.Range(-0.2f, 0.2f), rng.Range(-0.2f, 0.2f)), n);
			const float big = rng.Next();
			if (p < 0.035f + 0.05f * heap) { q.mesh = KoernerA + (int)(rng.Next() * 3.999f); q.scale = rng.Range(0.7f, 1.15f); sink = 0.012f; }
			// Helle Sandkörner nur vereinzelt (PC-Runde 26: weiß gesprenkelt). Krümel klein und halb versunken: große helle lagen in PC-Runde 24 wie Popcorn auf der Wand. Die Klumpen kommen aus dem Relief
			else if (p < 0.075f + 0.20f * heap) { q.mesh = KrumeA + (rng.Next() > 0.5f ? 1 : 0); q.scale = 0.028f + 0.035f * big + 0.12f * std::pow(big, 14.0f); sink = 0.40f * q.scale; }
			else if (p > 0.40f && p < 0.4005f + 0.004f * heap) { q.mesh = rng.Next() < 0.35f ? KiesA + (int)(rng.Next() * 2.999f) : KieselA + 2 * (int)(rng.Next() * 1.999f); q.scale = 0.05f + 0.10f * big + 0.12f * std::pow(big, 12.0f); sink = (0.16f + 0.18f * rng.Next()) * q.scale; q.up = sm::normalizesafe(n + float3(rng.Range(-1.2f, 1.2f), rng.Range(-1.2f, 1.2f), rng.Range(-1.2f, 1.2f)), n); }
			else if (p > 0.60f && p < 0.604f) { q.mesh = rng.Next() < 0.5f ? RindenkruemelA : RindenkruemelB; q.scale = 0.12f + 0.3f * big * big; sink = 0.01f; }
			else continue;
			if (NearRoom(a, b, q.mesh >= KoernerA && q.mesh < KoernerA + 4 ? 3.0f : q.scale > 0.05f ? 9.0f : 0.0f)) continue; // Brocken nie vor eine Kammer, sie verdecken sonst die Tiere
			if (q.mesh == KrumeA || q.mesh == KrumeB) q.tint = Farbe(a, b, 0.78f + 0.20f * q.tint);
			q.pos = f.At(a, b, d) - n * sink;
			out.loose.push_back(q);
		}

		// Bröckel am Rand der Kammern: Im Raster ist er eckig wie ein Ziegel, gebrochene Erde ist ausgefranst
		std::vector<char> hollow((size_t)win.U * win.Y, 0);
		for (int y = 1; y < win.Y - 1; y++)
		for (int u = 1; u < win.U - 1; u++)
			if (f.Cell(u, y) >= 1.0f && !f.Soil(u + 0.5f, y + 0.5f, f.Cell(u, y))) hollow[(size_t)u + (size_t)y * win.U] = 1;
		for (int y = 1; y < win.Y - 1; y++)
		for (int u = 1; u < win.U - 1; u++)
		{
			if (hollow[(size_t)u + (size_t)y * win.U] || f.Cell(u, y) < 1.0f) continue;
			float du = 0.0f, dy = 0.0f;
			for (int b = -1; b <= 1; b++)
			for (int c = -1; c <= 1; c++)
				if (hollow[(size_t)(u + c) + (size_t)(y + b) * win.U]) { du += c; dy += b; }
			if (du == 0.0f && dy == 0.0f) continue;
			BruchRng rng(u + 5003, y);
			const bool corner = du != 0.0f && dy != 0.0f;     // Ecken runden sich zuerst
			if (dy > 0.0f && !corner) continue;               // der Boden bleibt frei: dort laufen Ameisen über die Kante
			if (rng.Next() > (corner ? 0.34f : 0.12f)) continue;
			const float len = std::sqrt(du * du + dy * dy), off = rng.Range(0.1f, corner ? 0.75f : 0.5f);
			Inst q;
			q.mesh = KrumeA + (rng.Next() > 0.5f ? 1 : 0);
			q.scale = rng.Range(0.025f, corner ? 0.055f : 0.045f); // größere lagen wie helle Kügelchen um die Kammer (PC-Runde 25)
			q.up = sm::normalizesafe(float3(rng.Range(-1, 1), rng.Range(-1, 1), rng.Range(-1, 1)), float3(0, 1, 0));
			q.yaw = rng.Range(0.0f, 6.2831853f);
			q.tint = rng.Next();
			q.tint = Farbe(u + 0.5f, y + 0.5f, 0.70f + 0.18f * q.tint);
			q.pos = f.At(u + 0.5f + off * du / len, y + 0.5f + off * dy / len, f.Cell(u, y) + rng.Range(0.3f, 1.4f));
			out.loose.push_back(q);
		}

		// Ein paar Krümel auf den Böden der angeschnittenen Kammern
		const int3 in = win.Side == 0 ? int3(0, 0, 1) : win.Side == 1 ? int3(1, 0, 0) : win.Side == 2 ? int3(0, 0, -1) : int3(-1, 0, 0);
		for (int y = 1; y < win.Y - 2; y++)
		for (int u = 1; u < win.U - 1; u++)
		{
			int3 p = f.g.WorldToCell(f.At(u + 0.5f, y + 0.5f, f.Cell(u, y) + 0.6f));
			for (int k = 0; k < 12 && f.g.InBounds(p) && w.Cells[f.g.Index(p)] == AntSim::CellType::Air; k++, p = p + in)
			{
				const int3 under = p + int3(0, -1, 0);
				if (!f.g.InBounds(under) || w.Cells[f.g.Index(under)] == AntSim::CellType::Air || w.Cells[f.g.Index(under)] == AntSim::CellType::Solid) continue;
				if (p.y >= w.InitialHeight[p.x + f.g.size.x * p.z] - 2) continue;
				BruchRng rng(p.x + 17 * p.z + 6007, p.y);
				if (rng.Next() > 0.11f) continue;
				Inst q;
				q.mesh = KrumeA + (rng.Next() > 0.5f ? 1 : 0);
				q.scale = rng.Range(0.02f, 0.05f);           // flach genug, dass die Ameisen darüber laufen
				q.up = float3(0, 1, 0);
				q.yaw = rng.Range(0.0f, 6.2831853f);
				q.tint = rng.Next();
				q.tint = Farbe(u + 0.5f, y + 0.5f, 0.56f + 0.16f * q.tint); // Kammerboden ist feucht und dunkler
				q.pos = f.g.origin + (float3((float)p.x, (float)p.y, (float)p.z) + float3(rng.Next(), 0.0f, rng.Next())) * f.g.cell;
				out.loose.push_back(q);
			}
		}

		// Wurzeln: aus der Grasnarbe, dichter und dicker oben; einige feine kommen weiter unten aus der Erde
		for (int u = 3; u < win.U - 3; u++)
		{
			BruchRng rng(u, 7001);
			if (rng.Next() < 0.055f) // wenige: als Vorhang verdeckten sie das Nest (PC-Runde 24)
			{
				const int top = f.Top((float)u, f.Cell(u, win.Y - 1));
				float y = f.Under((float)u, (float)std::min(top, win.Y - 1)) - rng.Range(0.0f, 6.0f);
				if (y > 3.0f && f.Depth((float)u, y) > 3.0f)
					Grow(f, rng, (float)u, y, rng.Range(-0.5f, 0.5f), 0.007f + 0.016f * std::pow(rng.Next(), 4.0f), (int)rng.Range(10.0f, 34.0f), 0, out.roots);
			}
		}
		// Wurzelfilz: viele kurze, haarfeine Fasern dicht unter dem Gras, in Büscheln
		for (int u = 3; u < win.U - 3; u++)
		{
			BruchRng rng(u, 8009);
			const int many = (int)(2.2f * f.Heap(u, 500, 0.0f) * rng.Next() + rng.Next());
			for (int k = 0; k < many; k++)
			{
				const float a = u + rng.Next();
				const float y = f.Under(a, (float)std::min(f.Top(a, f.Cell(u, win.Y - 1)), win.Y - 1)) - rng.Range(0.0f, 4.0f);
				if (y < 3.0f || f.Depth(a, y) < 3.0f) continue;
				Grow(f, rng, a, y, rng.Range(-0.9f, 0.9f), rng.Range(0.004f, 0.009f), (int)rng.Range(4.0f, 13.0f), 2, out.roots);
			}
		}
		for (int y = 6; y < win.Y - 12; y++)
		for (int u = 3; u < win.U - 3; u++)
		{
			if (f.Cell(u, y) < 4.0f) continue;
			BruchRng rng(u, y + 9001);
			if (rng.Next() > 0.0018f || NearRoom((float)u, (float)y, 7.0f)) continue;
			if (!f.Soil((float)u, (float)y, f.Depth((float)u, (float)y))) continue;
			Grow(f, rng, (float)u, (float)y, rng.Range(-1.3f, 1.3f), rng.Range(0.009f, 0.022f), (int)rng.Range(8.0f, 30.0f), 1, out.roots);
		}

		// Seiten, an denen die Erde an der Scheibe steht: vereinzelt plattgedrückte Steinchen und Würzelchen, die am Glas
		// entlangwachsen. Sie stecken fast ganz in der Erde und stehen höchstens ein paar Zehntel Millimeter vor.
		const float3 toGlass = sm::normalizesafe(f.At(0, 0, 0) - f.At(0, 0, 1), float3(0, 0, -1));
		for (int y = 3; y < win.Y - 3; y++)
		for (int u = 3; u < win.U - 3; u++)
		{
			if (f.Cell(u, y) >= 0.5f) continue;
			BruchRng rng(u + 11003, y);
			const float dice = rng.Next();
			const int below = f.Top((float)u, 0.5f) - y;
			if (dice > 0.016f || below < 3 || !f.Soil(u + 0.5f, y + 0.5f, 0.0f)) continue;
			if (dice < 0.0012f + 0.004f * std::exp(-below / 25.0f))
			{
				Grow(f, rng, u + 0.5f, y + 0.5f, rng.Range(-1.0f, 1.0f), rng.Range(0.007f, 0.018f), (int)rng.Range(10.0f, 45.0f), 1, out.roots, true);
				continue;
			}
			Inst q;
			const float big = rng.Next();
			const bool stone = rng.Next() < 0.12f;
			q.mesh = stone ? (rng.Next() < 0.5f ? KieselA : KieselC) : KrumeA + (rng.Next() > 0.5f ? 1 : 0);
			q.scale = 0.08f + 0.12f * big + 0.3f * std::pow(big, 8.0f);
			q.up = sm::normalizesafe(toGlass + float3(rng.Range(-0.2f, 0.2f), rng.Range(-0.2f, 0.2f), rng.Range(-0.2f, 0.2f)), toGlass);
			q.yaw = rng.Range(0.0f, 6.2831853f);
			q.tint = rng.Next();
			q.pos = f.At(u + rng.Next(), y + rng.Next(), 0.0f) - q.up * (Tall(q.mesh) * q.scale - rng.Range(0.01f, 0.03f));
			out.loose.push_back(q);
		}

		// Aushub an der Scheibe: Die Ameisen stapeln Krümel zu kleinen Türmen, im Raster sieht das aus wie Zinnen.
		// Lose Krümel füllen die Lücken und liegen auf den Kanten, so wird daraus ein krümeliger Haufen.
		const int R = 5;
		for (int d = 0; d < 5; d++)
		{
			std::vector<int> h(win.U, 0), ground(win.U, 0), wide(win.U, 0), full(win.U, 0);
			for (int u = 0; u < win.U; u++)
			{
				const int3 p = sm::clamp(f.g.WorldToCell(f.At(u + 0.5f, 0.5f, d + 0.5f)), int3::zero(), f.g.size - 1);
				h[u] = w.HeightMap[p.x + f.g.size.x * p.z]; ground[u] = w.InitialHeight[p.x + f.g.size.x * p.z];
			}
			// Schließen: überall so hoch wie der niedrigere der beiden Nachbartürme, mit schräger Schulter
			for (int u = 0; u < win.U; u++) for (int k = std::max(0, u - R); k <= std::min(win.U - 1, u + R); k++) wide[u] = std::max(wide[u], h[k] - std::abs(k - u) / 2);
			for (int u = 0; u < win.U; u++) { full[u] = wide[u]; for (int k = std::max(0, u - R); k <= std::min(win.U - 1, u + R); k++) full[u] = std::min(full[u], wide[k] + std::abs(k - u) / 2); }
			for (int u = 1; u < win.U - 1; u++)
			{
				const bool pile = h[u] > ground[u] + 1, gap = full[u] > h[u] && full[u] > ground[u] + 1;
				if (!pile && !gap) continue;
				// Wo die Erde bis hierher abgetragen ist, hingen die Krümel als Kette frei vor der Kammer (PC-Lauf 4)
				if (f.Cell(u, std::min(std::max(h[u] - 1, 0), win.Y - 1)) > d + 0.5f) continue;
				BruchRng rng(u + 13001, d);
				const int from = h[u], to = std::max(h[u] + 1, std::min(full[u], h[u] + 6));
				for (int y = from; y < to; y++)
				for (int k = 0; k < 2; k++)
				{
					if (y > from && y + 1 == to && rng.Next() < 0.4f) continue;
					if (!gap && rng.Next() > 0.8f) continue;
					Inst q;
					q.mesh = KrumeA + (rng.Next() > 0.5f ? 1 : 0);
					q.scale = 0.09f + 0.14f * rng.Next() * rng.Next();
					q.up = sm::normalizesafe(float3(rng.Range(-1, 1), rng.Range(-0.2f, 1), rng.Range(-1, 1)), float3(0, 1, 0));
					q.yaw = rng.Range(0.0f, 6.2831853f);
					q.tint = rng.Next();
					q.pos = f.At(u + rng.Next(), y + rng.Range(-0.4f, 0.2f), std::max(0.9f, d + rng.Next()));
					out.loose.push_back(q);
				}
			}
		}
	}
}
