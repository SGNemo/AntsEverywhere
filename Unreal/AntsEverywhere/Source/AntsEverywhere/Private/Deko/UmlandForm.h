// Form des Geländes rings um das Becken: gemeinsam für die Landschaft (Umland.cpp) und die Erdwand davor (Erdwand.cpp).
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

#include "Umland.h"
#include "antsim/SimWorld.h"

namespace Deko
{
	using AntSim::float2;
	using AntSim::float3;
	namespace m = AntSim::math;

	namespace Land
	{
		constexpr float Weit = 46.0f;   // so weit reicht die Landschaft (cm)
		constexpr float Spalt = 0.0f;   // fängt an der Innenseite der Scheibe an, sonst bliebe ein dunkler Streifen
		constexpr float Pi = 3.14159265f;

		inline float Weich(float a, float b, float x) { const float t = m::saturate((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }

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
			Auslauf bach;                   // der Bach läuft vorn hinaus weiter (BachForm.cpp)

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
}
