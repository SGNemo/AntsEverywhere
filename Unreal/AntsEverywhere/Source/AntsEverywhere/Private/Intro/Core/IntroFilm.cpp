#include "IntroFilm.h"
#include "TubeScene.h"
#include <cmath>

namespace Intro
{
	namespace m = AntSim::math;

	const char* const MeshNames[MeshCount] = {
		"SM_Gras_Hoch_A", "SM_Gras_Hoch_B", "SM_Gras_Mittel_A", "SM_Gras_Mittel_B", "SM_Gras_Klein_A", "SM_Gras_Klein_B",
		"SM_Gras_Halm_A", "SM_Gras_Halm_B", "SM_Loewenzahn_A", "SM_Loewenzahn_B", "SM_Kraut_A",
		"SM_Moos_A", "SM_Moos_B", "SM_Moos_C", "SM_Klee_A", "SM_Klee_B", "SM_Klee_D", "SM_Laub_A", "SM_Laub_B", "SM_Laub_C",
		"SM_Kiesel_A", "SM_Kiesel_B", "SM_Kiesel_C", "SM_Kies_A", "SM_Kies_B", "SM_Kies_C", "SM_Krume_A", "SM_Krume_B",
		"SM_Rindenkruemel_A", "SM_Zweig_A" };

	namespace
	{
		constexpr float Pi = 3.14159265f;
		// Sonne im Foto (wiese_himmel.hdr): waagerecht bei 0,6003 der Bildbreite, 27° hoch. Hier soll sie hinten rechts stehen;
		// das Licht fällt etwas steiler ein als im Foto, sonst läge das Nest im Schatten der Gräser.
		constexpr float SunU = 0.6003f, SunElevation = 0.75f, SunAzimuth = 0.62f;

		// Zeiten der Einstellungen (s)
		constexpr float T_Climb = 13.0f, T_Air = 25.0f, T_Land = 38.0f, T_Tube = 54.5f, T_End = 66.0f;
		constexpr float T_Takeoff = 23.2f, T_Touch = 41.0f, T_Shed = 46.0f;

		const float3 LandAt(-34.0f, 0.0f, 9.0f);      // hier landet sie
		const float3 StalkAt(4.6f, 0.0f, 2.4f);       // Fuß des Halms
		constexpr float StalkHeight = 8.6f;

		float IF_Noise(float x, float z) { return AntSim::noise::cnoise(float2(x, z)); }

		/// Punkt auf dem Halm, u = 0 Fuß .. 1 Spitze: leicht geneigt, oben überhängend
		float3 StalkPoint(float u)
		{
			const float h = StalkHeight * (u - 0.10f * u * u);
			return float3(StalkAt.x + 0.5f * u + 1.7f * u * u * u, Film::Ground(StalkAt.x, StalkAt.z) - 0.3f + h, StalkAt.z + 0.5f * u * u);
		}
		float StalkRadius(float u) { return 0.085f - 0.045f * u; }

		/// Weg der Königin in der Luft (Mitte der Brust), a = Sekunden seit T_Air
		float3 FlightPath(float a)
		{
			return float3(-9.0f + 1.9f * a + 2.2f * std::sin(a * 0.75f), 150.0f + 1.1f * a + 1.4f * std::sin(a * 1.15f + 0.6f) + 0.15f * std::sin(a * 4.1f),
				30.0f + 2.4f * std::sin(a * 0.52f + 1.2f));
		}

		/// weiche Kurve durch Punkte (Catmull-Rom), t in Abschnitten
		float3 Spline(const float3* p, int n, float t)
		{
			t = m::clamp(t, 0.0f, (float)(n - 1) - 1e-4f);
			const int i = (int)t;
			const float f = t - (float)i;
			const float3 a = p[m::max(0, i - 1)], b = p[i], c = p[i + 1], d = p[m::min(n - 1, i + 2)];
			return (b * 2.0f + (c - a) * f + (a * 2.0f - b * 5.0f + c * 4.0f - d) * (f * f) + (b * 3.0f - a - c * 3.0f + d) * (f * f * f)) * 0.5f;
		}

		void OnGround(const float3& p, float3& q, float3& n)
		{
			q = float3(p.x, Film::Ground(p.x, p.z), p.z);
			n = Film::Normal(p.x, p.z);
		}

		void OnStalk(const float3& p, float3& q, float3& n)
		{
			float best = 1e9f, bu = 0.0f;
			for (int i = 0; i <= 40; i++)
			{
				const float u = (float)i / 40.0f, d = m::lengthsq(p - StalkPoint(u));
				if (d < best) { best = d; bu = u; }
			}
			float stepU = 0.0125f;
			for (int i = 0; i < 7; i++, stepU *= 0.5f)
				for (int k = -1; k <= 1; k += 2)
				{
					const float u = m::saturate(bu + (float)k * stepU), d = m::lengthsq(p - StalkPoint(u));
					if (d < best) { best = d; bu = u; }
				}
			const float3 c = StalkPoint(bu);
			n = m::normalizesafe(p - c, float3(0, 0, -1));
			q = c + n * StalkRadius(bu);
		}

		void OnTubeFloor(const float3& p, float3& q, float3& n)
		{
			const TubePose T = Film::Tube();
			const float3 r = p - T.pos;
			const float a = m::dot(r, T.axis);
			if (a > TubeShape::Length + 0.05f) { OnGround(p, q, n); return; }
			const float3 c = T.pos + T.axis * a;
			float3 d = m::normalizesafe(p - c, float3(0, -1, 0));
			if (d.y > -0.2f) d = float3(0, -1, 0);
			n = -d;
			q = c + d * TubeShape::Inner;
		}
	}

	TubePose Film::Tube()
	{
		TubePose T;
		T.axis = m::normalizesafe(float3(0.93f, 0.0f, -0.36f));
		// Öffnung liegt bei LandAt + (−4,2; 0; 1,6): dorthin läuft sie nach dem Abwerfen der Flügel
		const float3 mouth(LandAt.x - 4.4f, 0.0f, LandAt.z + 1.7f);
		T.pos = mouth - T.axis * TubeShape::Length;
		T.pos.y = Ground(mouth.x, mouth.z) + TubeShape::Outer - 0.12f;
		return T;
	}

	float Film::Duration() { return T_End; }

	float3 Film::SunDirection()
	{
		const float c = std::cos(SunElevation);
		return float3(-std::sin(SunAzimuth) * c, -std::sin(SunElevation), -std::cos(SunAzimuth) * c);
	}

	// ------------------------------------------------------------------------ Boden

	float Film::Ground(float x, float z)
	{
		float h = 0.55f * IF_Noise(x * 0.045f + 3.1f, z * 0.045f) + 0.22f * IF_Noise(x * 0.17f, z * 0.17f + 7.0f) + 0.05f * IF_Noise(x * 0.7f + 1.0f, z * 0.7f);
		const float fine = 0.022f * IF_Noise(x * 2.6f, z * 2.6f) + 0.010f * IF_Noise(x * 6.1f + 4.0f, z * 6.1f);
		// Landeplatz und Reagenzglas: eben getretene Erde
		{
			const float dx = x - (LandAt.x - 8.0f), dz = z - (LandAt.z + 3.0f);
			const float flat = 1.0f - Smooth(9.0f, 19.0f, std::sqrt(dx * dx * 0.55f + dz * dz * 1.6f));
			h *= 1.0f - 0.93f * flat;
		}
		// Nesthügel aus Aushub mit zwei Eingängen
		const float r = std::sqrt(x * x * 0.85f + z * z * 1.15f);
		const float lump = 1.0f + 0.35f * IF_Noise(x * 0.55f + 9.0f, z * 0.55f);
		h = h * Smooth(1.0f, 7.0f, r) + 1.25f * lump * std::exp(-r * r / 11.0f);
		auto hole = [&](float hx, float hz, float rad, float depth) {
			const float d = std::sqrt((x - hx) * (x - hx) + (z - hz) * (z - hz)) * (1.0f + 0.16f * IF_Noise(x * 1.9f + hx, z * 1.9f));
			h += 0.16f * std::exp(-(d - rad * 1.9f) * (d - rad * 1.9f) / (0.35f * rad)); // Ringwall
			h -= depth * (1.0f - Smooth(rad * 0.45f, rad * 1.25f, d));
		};
		hole(0.0f, 0.0f, 0.55f, 1.9f);
		hole(-2.7f, 1.7f, 0.40f, 1.5f);
		return h + fine;
	}

	float3 Film::Normal(float x, float z)
	{
		const float e = 0.09f;
		return m::normalizesafe(float3(Ground(x - e, z) - Ground(x + e, z), 2.0f * e, Ground(x, z - e) - Ground(x, z + e)), float3(0, 1, 0));
	}

	static void IF_Patch(AntVis::MeshData& md, float x0, float z0, float x1, float z1, float cell, bool hasHole, float hx0, float hz0, float hx1, float hz1)
	{
		const int nx = (int)((x1 - x0) / cell + 0.5f), nz = (int)((z1 - z0) / cell + 0.5f);
		std::vector<int> index((size_t)(nx + 1) * (size_t)(nz + 1), -1);
		auto inHole = [&](float x, float z) { return hasHole && x > hx0 && x < hx1 && z > hz0 && z < hz1; };
		auto vert = [&](int i, int k) {
			int& v = index[(size_t)i + (size_t)(nx + 1) * (size_t)k];
			if (v < 0)
			{
				const float x = x0 + (float)i * cell, z = z0 + (float)k * cell;
				v = (int)md.Add(float3(x, Film::Ground(x, z), z), float2(x * 0.1f, z * 0.1f), float4(1, 1, 1, 1));
			}
			return (uint32_t)v;
		};
		for (int k = 0; k < nz; k++)
			for (int i = 0; i < nx; i++)
			{
				if (inHole(x0 + ((float)i + 0.5f) * cell, z0 + ((float)k + 0.5f) * cell)) continue;
				const uint32_t a = vert(i, k), b = vert(i + 1, k), c = vert(i, k + 1), d = vert(i + 1, k + 1);
				md.Tri(a, c, b);
				md.Tri(b, c, d);
			}
		md.Finish();
	}

	void Film::GroundMesh(AntVis::MeshData& fine, AntVis::MeshData& coarse)
	{
		fine = AntVis::MeshData(); coarse = AntVis::MeshData();
		IF_Patch(fine, -10.0f, -10.0f, 10.0f, 10.0f, 0.08f, false, 0, 0, 0, 0);
		IF_Patch(coarse, -110.0f, -60.0f, 80.0f, 120.0f, 0.4f, true, -10.0f, -10.0f, 10.0f, 10.0f);
	}

	void Film::StalkMesh(AntVis::MeshData& md)
	{
		md = AntVis::MeshData();
		const int rows = 90, seg = 14;
		for (int i = 0; i <= rows; i++)
		{
			const float u = (float)i / rows;
			const float3 c = StalkPoint(u);
			const float3 t = m::normalizesafe(StalkPoint(m::min(1.0f, u + 0.01f)) - StalkPoint(m::max(0.0f, u - 0.01f)), float3(0, 1, 0));
			const float3 s = m::normalizesafe(m::cross(t, float3(0, 0, 1)), float3(1, 0, 0)), b = m::cross(s, t);
			// zwei Knoten, sonst fein gerillt
			const float knot = 1.0f + 0.35f * std::exp(-m::pow((u - 0.34f) * 60.0f, 2.0f)) + 0.3f * std::exp(-m::pow((u - 0.71f) * 60.0f, 2.0f));
			for (int k = 0; k <= seg; k++)
			{
				const float a = 2.0f * Pi * (float)k / seg;
				const float r = (i == rows ? 0.004f : StalkRadius(u) * knot * (1.0f + 0.03f * std::cos(a * 7.0f)));
				md.Add(c + (s * std::cos(a) + b * std::sin(a)) * r, float2((float)k / seg, u), float4(1, 1, 1, 1));
			}
		}
		for (int i = 0; i < rows; i++)
			for (int k = 0; k < seg; k++)
			{
				const uint32_t a = (uint32_t)(i * (seg + 1) + k), b = a + 1, c = a + seg + 1, d = c + 1;
				md.Tri(a, b, c);
				md.Tri(b, d, c);
			}
		md.Finish();
	}

	void Film::DomeMesh(AntVis::MeshData& md, float radius)
	{
		md = AntVis::MeshData();
		const int nu = 96, nv = 48;
		const float turn = 2.0f * Pi * (SunU - 0.5f) - SunAzimuth;
		for (int i = 0; i <= nv; i++)
			for (int k = 0; k <= nu; k++)
			{
				const float u = (float)k / nu, v = (float)i / nv;
				const float az = (u - 0.5f) * 2.0f * Pi - turn, el = Pi * (0.5f - v);
				md.Add(float3(std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el)) * radius, float2(u, v), float4(1, 1, 1, 1));
			}
		for (int i = 0; i < nv; i++)
			for (int k = 0; k < nu; k++)
			{
				const uint32_t a = (uint32_t)(i * (nu + 1) + k), b = a + 1, c = a + nu + 1, d = c + 1;
				md.Tri(a, b, c);   // Vorderseite nach innen
				md.Tri(b, d, c);
			}
		md.Finish();
	}

	// ------------------------------------------------------------------------ Pflanzen

	namespace
	{
		/// Abstand zum Streckenstück a-b in der Ebene
		float SegDist(float x, float z, float ax, float az, float bx, float bz)
		{
			const float dx = bx - ax, dz = bz - az;
			const float t = m::saturate(((x - ax) * dx + (z - az) * dz) / m::max(1e-6f, dx * dx + dz * dz));
			return std::sqrt(m::pow(x - ax - dx * t, 2.0f) + m::pow(z - az - dz * t, 2.0f));
		}
		/// So viel Platz (cm) hat eine Pflanze hier: Nest, Wege und Kamera bleiben frei.
		float Clearance(float x, float z)
		{
			float d = std::sqrt(x * x + z * z) - 5.2f;
			d = m::min(d, SegDist(x, z, 0.0f, 0.0f, StalkAt.x, StalkAt.z) - 1.2f);
			d = m::min(d, SegDist(x, z, -3.0f, -13.0f, -0.5f, -4.0f) - 3.2f);          // Kamera Nest
			d = m::min(d, SegDist(x, z, 1.0f, -9.0f, StalkAt.x, StalkAt.z) - 2.0f);    // Kamera Halm
			// Sonne aufs Nest und auf den Landeplatz
			d = m::min(d, SegDist(x, z, 0.0f, 0.0f, 7.5f, 10.5f) - 3.4f);
			d = m::min(d, SegDist(x, z, LandAt.x - 2.0f, LandAt.z, LandAt.x + 5.0f, LandAt.z + 10.0f) - 3.6f);
			const TubePose T = Film::Tube();
			const float3 e = T.pos + T.axis * TubeShape::Length;
			d = m::min(d, SegDist(x, z, T.pos.x, T.pos.z, e.x, e.z) - 2.2f);
			d = m::min(d, SegDist(x, z, e.x, e.z, LandAt.x + 3.5f, LandAt.z - 1.0f) - 2.8f);
			d = m::min(d, SegDist(x, z, LandAt.x + 1.0f, LandAt.z - 10.0f, LandAt.x - 5.0f, LandAt.z) - 3.4f); // Kamera Landung
			d = m::min(d, SegDist(x, z, T.pos.x + 9.0f, T.pos.z - 13.0f, e.x, e.z) - 3.2f);                    // Kamera Glas
			return d;
		}
	}

	void Film::Scene(std::vector<Placed>& out)
	{
		out.clear();
		AntSim::Random rng(20260720u);
		auto put = [&](int mesh, float x, float z, float scale, float tilt, float sink) {
			Placed p;
			p.mesh = mesh;
			const float a = rng.NextFloat(0.0f, 2.0f * Pi);
			p.up = m::normalizesafe(m::lerp(float3(0, 1, 0), Normal(x, z), mesh >= LaubA ? 0.9f : 0.3f) + float3(std::cos(a), 0, std::sin(a)) * tilt, float3(0, 1, 0));
			p.pos = float3(x, Ground(x, z) - sink, z);
			p.yaw = rng.NextFloat(0.0f, 2.0f * Pi);
			p.scale = scale;
			p.tint = rng.NextFloat();
			out.push_back(p);
		};
		auto inside = [](float x, float z, float pad) { return x > -62.0f + pad && x < 45.0f - pad && z > -24.0f + pad && z < 72.0f - pad; };
		// Gras: Büschel, dichter Bestand in der Ferne, einzelne Halme am Rand der freien Stellen
		for (int k = 0; k < 5200; k++)
		{
			const float x = rng.NextFloat(-62.0f, 45.0f), z = rng.NextFloat(-24.0f, 72.0f);
			const float c = Clearance(x, z), r = rng.NextFloat();
			if (c < 0.3f || !inside(x, z, 0.0f)) continue;
			const float dense = 0.45f + 0.4f * IF_Noise(x * 0.06f + 20.0f, z * 0.06f);
			if (r > dense + 0.35f) continue;
			const int pick = rng.NextInt(0, 100);
			if (c < 2.2f) put(pick < 50 ? GrasHalmA : GrasHalmB, x, z, rng.NextFloat(0.7f, 1.1f), 0.16f, 0.1f);
			else if (c < 4.5f) put(pick < 40 ? GrasKleinA : pick < 75 ? GrasKleinB : pick < 90 ? GrasHalmA : GrasHalmB, x, z, rng.NextFloat(0.55f, 0.9f), 0.12f, 0.15f);
			else put(pick < 22 ? GrasMittelA : pick < 44 ? GrasMittelB : pick < 62 ? GrasKleinA : pick < 80 ? GrasKleinB : pick < 90 ? GrasHochA : GrasHochB, x, z, rng.NextFloat(0.7f, 1.05f), 0.10f, 0.2f);
		}
		for (int k = 0; k < 420; k++)
		{
			const float x = rng.NextFloat(-60.0f, 43.0f), z = rng.NextFloat(-20.0f, 60.0f), c = Clearance(x, z);
			const int pick = rng.NextInt(0, 100);
			if (pick < 12) { if (c > 5.0f) put(LoewenzahnA, x, z, rng.NextFloat(0.8f, 1.05f), 0.05f, 0.1f); }
			else if (pick < 26) { if (c > 3.6f) put(LoewenzahnB, x, z, rng.NextFloat(0.7f, 1.0f), 0.05f, 0.1f); }
			else if (pick < 48) { if (c > 2.2f) put(KrautA, x, z, rng.NextFloat(0.7f, 1.1f), 0.08f, 0.1f); }
			else if (c > 1.4f) put(pick < 65 ? KleeA : pick < 82 ? KleeB : KleeD, x, z, rng.NextFloat(0.7f, 1.1f), 0.08f, 0.05f);
		}
		// Moos und altes Laub am Boden
		for (int k = 0; k < 5200; k++)
		{
			const float x = rng.NextFloat(-58.0f, 30.0f), z = rng.NextFloat(-20.0f, 40.0f);
			const float n = IF_Noise(x * 0.16f + 50.0f, z * 0.16f);
			if (n > 0.12f && Clearance(x, z) > 0.4f + rng.NextFloat() * 1.2f) put(rng.NextInt(MoosA, MoosC + 1), x, z, rng.NextFloat(0.8f, 1.5f), 0.1f, 0.03f);
		}
		for (int k = 0; k < 800; k++)
		{
			const float x = rng.NextFloat(-55.0f, 25.0f), z = rng.NextFloat(-18.0f, 30.0f);
			if (Clearance(x, z) > -1.4f && std::sqrt(x * x + z * z) > 4.2f && rng.NextFloat() < 0.4f) put(rng.NextInt(LaubA, LaubC + 1), x, z, rng.NextFloat(0.5f, 1.0f), 0.25f, -0.03f);
		}
		// Steinchen und Krümel: überall wenige, auf dem Nesthügel und am Landeplatz viele
		auto gravel = [&](float cx, float cz, float spread, int count) {
			for (int k = 0; k < count; k++)
			{
				const float r = spread * std::sqrt(rng.NextFloat()), a = rng.NextFloat(0.0f, 2.0f * Pi);
				const float x = cx + r * std::cos(a), z = cz + r * std::sin(a);
				if (x * x + z * z < 1.0f || m::pow(x + 2.7f, 2.0f) + m::pow(z - 1.7f, 2.0f) < 0.6f) continue;
				const float q = rng.NextFloat();
				if (q < 0.86f) put(rng.NextInt(KrumeA, KrumeB + 1), x, z, rng.NextFloat(0.05f, 0.125f), 0.4f, 0.005f);
				else if (q < 0.985f) put(rng.NextInt(KiesA, KiesC + 1), x, z, rng.NextFloat(0.06f, 0.17f) * (rng.NextFloat() < 0.06f ? 2.2f : 1.0f), 0.3f, 0.01f);
				else if (r > 2.0f) put(RindenkruemelA, x, z, rng.NextFloat(0.25f, 0.5f), 0.2f, 0.0f);
			}
		};
		gravel(0.0f, 0.0f, 5.0f, 6500);
		gravel(LandAt.x - 3.0f, LandAt.z, 9.0f, 6000);
		gravel(0.0f, 0.0f, 15.0f, 3000);
		put(KieselA, LandAt.x + 2.2f, LandAt.z + 2.9f, 1.0f, 0.1f, 0.12f);
		put(KieselB, LandAt.x - 2.4f, LandAt.z + 4.2f, 0.9f, 0.1f, 0.1f);
		put(KieselC, -4.9f, -1.0f, 0.9f, 0.1f, 0.1f);
		put(KieselA, 3.0f, 4.8f, 1.1f, 0.1f, 0.15f);
	}

	// ------------------------------------------------------------------------ Ablauf

	struct Film::State
	{
		float time = 0.0f;
		bool fresh = true;                      // noch kein Bild gerechnet
		float3 dropped[2];                      // abgeworfene Flügel
		Walker queen, mate;
		struct Extra { Walker w; float start = 0, turn = 0, wait = 0, leave = 1e9f; float3 fly; bool gone = false; };
		std::vector<Extra> crowd;
		AntSim::Random rng = AntSim::Random(77u);
		int scene = -1;                         // Einstellung, für die crowd gilt

		void Crowd(int which);
		void MoveCrowd(float t, float dt);
	};

	Film::Film() : st(std::make_unique<State>()) {}
	Film::~Film() = default;

	void Film::State::Crowd(int which)
	{
		scene = which;
		crowd.clear();
		if (which != 0) return;
		for (int i = 0; i < 74; i++)
		{
			Extra e;
			Walker& w = e.w;
			w.id = 100u + (unsigned)i;
			const bool male = i >= 50 && i < 70, gyne = i >= 70;
			w.sex = male ? 2 : gyne ? 1 : 0;
			w.size = male ? rng.NextFloat(1.0f, 1.12f) : gyne ? rng.NextFloat(1.75f, 1.9f) : rng.NextFloat(0.82f, 1.05f);
			w.wing[0] = w.wing[1] = male || gyne;
			// ein Teil ist schon draußen, die anderen kommen nach und nach aus dem Loch
			const bool outside = i < 30 || (male && i < 60) || i == 72;
			const float a = rng.NextFloat(0.0f, 2.0f * Pi), r = outside ? rng.NextFloat(1.3f, male || gyne ? 3.6f : 5.5f) : 0.15f;
			const bool second = !outside && rng.NextFloat() < 0.3f;
			w.pos = float3((second ? -2.7f : 0.0f) + r * std::cos(a), 0.0f, (second ? 1.7f : 0.0f) + r * std::sin(a));
			w.fwd = float3(std::cos(a + (outside ? rng.NextFloat(-2.0f, 2.0f) : 0.0f)), 0, std::sin(a));
			e.start = outside ? 0.0f : rng.NextFloat(0.2f, 22.0f);
			if (gyne && !outside) e.start = 4.0f + 6.0f * (float)(i - 70);
			if (male) { e.leave = rng.NextFloat(4.0f, 30.0f); e.fly = float3(rng.NextFloat(-3.0f, 3.0f), rng.NextFloat(5.0f, 9.0f), rng.NextFloat(1.0f, 7.0f)); }
			crowd.push_back(e);
		}
	}

	void Film::State::MoveCrowd(float t, float dt)
	{
		const Surface ground = OnGround;
		for (size_t i = 0; i < crowd.size(); i++)
		{
			Extra& e = crowd[i];
			Walker& w = e.w;
			if (t < e.start || e.gone) continue;
			if (w.sex == 2 && t > e.leave)
			{
				// Männchen: Flügel auf, kurz schwirren, ab
				const float a = t - e.leave;
				w.open = Smooth(0.0f, 0.5f, a);
				w.beat = Smooth(0.4f, 0.8f, a);
				if (a > 0.9f)
				{
					w.air = true;
					const float g = Smooth(0.9f, 2.4f, a);
					const float3 v = e.fly * g + float3(std::sin(t * 2.2f + (float)i), 0.4f * std::sin(t * 3.1f), std::cos(t * 1.7f + (float)i)) * 1.6f * g;
					w.Move(w.pos + v * dt + (a - dt <= 0.9f ? float3(0, w.Ride(), 0) : float3()), float3(e.fly.x, 1.5f, e.fly.z), dt, nullptr);
					if (a > 9.0f) e.gone = true;
					continue;
				}
				w.Move(w.pos, w.fwd, dt, &ground);
				continue;
			}
			// Umherlaufen mit kurzen Pausen, zurück zum Nest, wenn es zu weit wird
			e.wait -= dt;
			if (e.wait < -rng.NextFloat(1.5f, 6.0f)) e.wait = rng.NextFloat(0.2f, w.sex ? 2.2f : 0.9f);
			e.turn += (rng.NextFloat(-1.0f, 1.0f) * 9.0f - e.turn * 1.6f) * dt;
			float3 dir = w.fwd; dir.y = 0;
			dir = m::normalizesafe(dir, float3(0, 0, 1));
			float ang = e.turn * dt * 1.3f;
			const float r = std::sqrt(w.pos.x * w.pos.x + w.pos.z * w.pos.z);
			const float3 outward = m::normalizesafe(float3(w.pos.x, 0, w.pos.z), dir), side(dir.z, 0, -dir.x);
			const float far1 = w.sex ? 3.4f : 6.0f;
			if (r > far1) ang -= m::dot(side, outward) * dt * 2.4f + (m::dot(dir, outward) > 0.8f ? dt : 0.0f);
			if (r < 1.0f && t - e.start > 3.0f) ang += (m::dot(side, outward) >= 0.0f ? 1.0f : -1.0f) * dt * 3.0f;
			// anderen ausweichen
			float3 away;
			for (size_t k = 0; k < crowd.size(); k++)
			{
				if (k == i || crowd[k].gone || t < crowd[k].start || crowd[k].w.air) continue;
				const float3 d = w.pos - crowd[k].w.pos;
				const float l = m::length(d), need = 0.26f * (w.size + crowd[k].w.size);
				if (l < need && l > 1e-4f) away = away + d * ((need - l) / (l * need));
			}
			{
				const float3 d = w.pos - queen.pos;
				const float l = m::length(d), need = 0.28f * (w.size + queen.size);
				if (l < need && l > 1e-4f) away = away + d * ((need - l) / (l * need));
			}
			away.y = 0;
			ang += m::clamp(m::dot(side, away), -1.0f, 1.0f) * dt * 5.0f;
			// side = rechts; positiver Winkel dreht nach rechts
			const float c = std::cos(ang), s = std::sin(ang);
			dir = float3(dir.x * c + dir.z * s, 0, dir.z * c - dir.x * s);
			const float v = (e.wait > 0.0f ? 0.0f : 1.0f) * (w.sex == 1 ? 0.8f : w.sex == 2 ? 0.9f : 1.5f);
			w.busy = e.wait > 0.0f ? 1.0f : 0.6f;
			w.Move(w.pos + dir * (v * dt) + away * (dt * 0.5f), dir, dt, &ground);
		}
	}

	void Film::Step(float dt)
	{
		State& s = *st;
		const float t = s.time;
		const Surface ground = OnGround, stalk = OnStalk, tube = OnTubeFloor;
		Walker& q = s.queen;

		if (t < T_Air)
		{
			if (s.scene != 0) s.Crowd(0);
			s.MoveCrowd(t, dt);
		}
		else if (s.scene == 0) s.Crowd(1);

		// ---- Königin
		if (t < T_Climb)
		{
			// aus dem Nest zum Halm
			static const float3 way[6] = { float3(0.05f, 0, 0.1f), float3(0.35f, 0, -1.1f), float3(0.9f, 0, -2.3f), float3(2.1f, 0, -2.0f), float3(3.4f, 0, -0.3f), float3(4.45f, 0, 2.0f) };
			const float u = 5.0f * Smooth(1.2f, T_Climb + 1.0f, t);
			const float3 a = Spline(way, 6, u), b = Spline(way, 6, u + 0.05f);
			q.busy = 0.8f;
			q.Move(a, float3(b.x - a.x, 0, b.z - a.z), dt, &ground);
			q.wing[0] = q.wing[1] = true;
		}
		else if (t < T_Takeoff)
		{
			const float u = 0.12f + 0.84f * Smooth(T_Climb - 3.0f, T_Climb + 8.0f, t);
			const float3 a = StalkPoint(u), b = StalkPoint(u + 0.02f);
			const float3 at = a + float3(-0.35f, 0.0f, -1.0f) * 0.1f;
			q.open = Smooth(T_Takeoff - 2.6f, T_Takeoff - 1.5f, t) * 0.95f;
			q.beat = Smooth(T_Takeoff - 1.1f, T_Takeoff - 0.5f, t) * 0.8f;
			q.busy = t > T_Climb + 7.5f ? 1.0f : 0.5f;
			q.crouch = 0.6f * Smooth(T_Takeoff - 0.5f, T_Takeoff, t);
			if (t - dt < T_Climb) q.Snap();
			q.Move(at, b - a, dt, &stalk);
		}
		else if (t < T_Air)
		{
			const float a = t - T_Takeoff;
			q.air = true; q.beat = 1.0f; q.open = 1.0f; q.crouch = 0.0f;
			const float3 v = float3(1.2f, 3.0f + 3.0f * a, 3.4f) * Smooth(-0.1f, 0.8f, a);
			q.up = m::normalizesafe(m::lerp(q.up, float3(0, 1, -0.2f), m::saturate(dt * 4.0f)));
			q.Move(q.pos + v * dt + (a - dt <= 0.0f ? q.up * q.Ride() : float3()), m::lerp(q.fwd, float3(0.35f, 0.75f, 0.7f), m::saturate(dt * 5.0f)), dt, nullptr);
		}
		else if (t < T_Land)
		{
			const float a = t - T_Air;
			const float3 p = FlightPath(a), v = (FlightPath(a + 0.02f) - p) / 0.02f;
			q.air = true; q.beat = 1.0f; q.open = 1.0f;
			q.up = float3(0.12f * std::sin(a * 1.1f), 1, 0);
			q.Move(p, float3(v.x, 1.0f + 0.4f * v.y, v.z), dt, nullptr);
			// Männchen holt auf und hält sich am Hinterleib fest
			Walker& w = s.mate;
			w.sex = 2; w.size = 1.1f; w.id = 900; w.air = true; w.open = 1.0f; w.wing[0] = w.wing[1] = true;
			const float join = Smooth(4.0f, 6.6f, a);
			const float3 back = -q.fwd, chase = p + back * 5.5f + float3(1.2f * std::sin(a * 2.3f), 1.4f + 0.7f * std::sin(a * 3.3f), 1.3f * std::cos(a * 1.9f));
			const float3 hold = p + back * (0.40f * q.size) - q.up * (0.10f * q.size);
			w.beat = 1.0f - 0.55f * Smooth(6.2f, 7.0f, a);
			w.curl = join;
			w.up = q.up;
			w.Move(m::lerp(chase, hold, join), q.fwd + q.up * (0.55f * join), dt, nullptr);
		}
		else if (t < T_Touch)
		{
			// Anflug: aus der Höhe auf die freie Stelle
			const float a = Smooth(T_Land - 1.0f, T_Touch, t), rest = 1.0f - a;
			const float3 to(LandAt.x + 2.0f, Ground(LandAt.x + 2.0f, LandAt.z - 0.2f), LandAt.z - 0.2f);
			const float3 p = to + float3(7.0f * rest + 0.6f * std::sin(t * 3.0f) * rest, q.Ride() + 9.0f * rest * rest + 0.8f * rest, 2.5f * rest);
			q.air = true; q.beat = 1.0f; q.open = 1.0f;
			q.up = float3(0, 1, 0);
			q.Move(p, float3(-1.0f, 0.5f * rest, -0.12f), dt, nullptr);
		}
		else if (t < T_Tube)
		{
			// läuft, wirft die Flügel ab, putzt sich, läuft weiter zur Öffnung des Glases
			q.air = false;
			const TubePose T = Tube();
			const float3 mouth = T.pos + T.axis * (TubeShape::Length + 0.3f);
			const float3 way[4] = { float3(LandAt.x + 2.0f, 0, LandAt.z - 0.2f), float3(LandAt.x + 0.2f, 0, LandAt.z - 0.5f), float3(LandAt.x - 1.7f, 0, LandAt.z + 0.3f), float3(mouth.x, 0, mouth.z) };
			const float u = 0.95f * Smooth(T_Touch + 0.6f, T_Shed - 0.6f, t) + 1.25f * Smooth(T_Shed + 5.3f, T_Tube + 1.0f, t);
			const float3 a = Spline(way, 4, u), b = Spline(way, 4, u + 0.05f);
			const float shed = Smooth(T_Shed - 0.5f, T_Shed + 0.4f, t);
			q.beat = 1.0f - Smooth(T_Touch, T_Touch + 0.5f, t);
			// Flügel erst zusammenlegen, dann weit abspreizen, mit den Beinen nach unten drücken, abbrechen
			q.open = m::max(1.0f - Smooth(T_Touch + 0.3f, T_Touch + 1.3f, t), 1.15f * shed);
			q.crouch = 0.8f * shed * (1.0f - Smooth(T_Shed + 2.6f, T_Shed + 3.4f, t));
			q.curl = 0.6f * q.crouch;
			q.groom = Smooth(T_Shed + 2.7f, T_Shed + 3.2f, t) * (1.0f - Smooth(T_Shed + 5.0f, T_Shed + 5.5f, t));
			q.busy = 0.8f;
			for (int k = 0; k < 2; k++)
			{
				const float drop = T_Shed + (k == 0 ? 1.1f : 2.2f);
				const bool on = t < drop;
				if (q.wing[k] && !on)
				{
					s.dropped[k] = q.pos + m::normalizesafe(m::cross(q.up, q.fwd)) * (k == 0 ? -0.75f : 0.72f) - q.fwd * 0.25f;
					s.dropped[k].y = Ground(s.dropped[k].x, s.dropped[k].z);
				}
				q.wing[k] = on;
			}
			if (t - dt < T_Touch) { q.pos = a; q.Snap(); }
			q.Move(a, float3(b.x - a.x, 0, b.z - a.z), dt, &ground);
		}
		else
		{
			// ins Glas
			const TubePose T = Tube();
			const float a = TubeShape::Length + 0.9f - 6.6f * Smooth(T_Tube - 1.0f, T_End + 1.0f, t);
			q.wing[0] = q.wing[1] = false;
			q.air = false; q.open = q.beat = q.crouch = q.curl = q.groom = 0.0f;
			q.busy = 1.0f;
			const float3 p = T.pos + T.axis * a - float3(0, TubeShape::Inner, 0);
			if (t - dt < T_Tube) { q.pos = p; q.Snap(); }
			q.Move(p, -T.axis, dt, &tube);
		}
	}

	void Film::At(float t, Frame& out)
	{
		State& s = *st;
		t = m::clamp(t, 0.0f, T_End);
		const float dt = 1.0f / 60.0f;
		const bool first = s.fresh || t < s.time - 1e-3f;
		if (first)
		{
			*st = State();
			st->queen.size = 1.95f;
			st->queen.sex = 1;
			st->queen.id = 1;
			// das Gewimmel läuft beim ersten Bild schon
			st->time = -4.0f;
			st->fresh = false;
		}
		const float before = s.time;
		while (s.time + dt <= t + 1e-4f) { s.time += dt; Step(dt); }

		// ---- Kamera
		const float3 qp = s.queen.pos;
		Camera& c = out.cam;
		c = Camera();
		auto cutAt = [&](float at) { return before < at && t >= at; };
		out.cut = first || cutAt(T_Climb) || cutAt(T_Air) || cutAt(T_Land) || cutAt(T_Tube);
		if (t < T_Climb)
		{
			const float a = t / T_Climb, e = Smooth(0.0f, 1.0f, a);
			c.pos = m::lerp(float3(-3.4f, 2.3f, -8.8f), float3(qp.x + 2.2f, 0.0f, qp.z - 3.3f), e);
			c.pos.y = m::lerp(2.3f, m::max(qp.y, Ground(c.pos.x, c.pos.z)) + 1.05f, e);
			c.target = m::lerp(float3(-0.4f, 1.0f, 0.4f), qp + float3(0.0f, 0.25f, 0.0f), Smooth(0.25f, 0.8f, a));
			c.fov = 34.0f;
			c.focus = m::distance(c.pos, m::lerp(float3(0, 1.1f, -0.6f), qp, Smooth(0.2f, 0.5f, a)));
			c.blur = 0.55f;
		}
		else if (t < T_Air)
		{
			const float a = (t - T_Climb) / (T_Air - T_Climb);
			const float3 look = m::lerp(StalkPoint(m::saturate(0.12f + 0.84f * Smooth(T_Climb - 3.0f, T_Climb + 8.0f, t))), qp, Smooth(T_Takeoff - 0.1f, T_Takeoff + 0.6f, t));
			const float turn = -0.85f + 0.55f * a;
			c.pos = float3(look.x + 4.1f * std::sin(turn), m::min(look.y, StalkPoint(0.96f).y + 1.0f) - 0.5f + 0.4f * a, look.z - 4.1f * std::cos(turn));
			c.pos.y = m::max(c.pos.y, Ground(c.pos.x, c.pos.z) + 0.6f);
			c.target = look + float3(0.15f, 0.2f, 0.0f);
			c.fov = 32.0f;
			c.fill = 10.0f;
			c.focus = m::distance(c.pos, qp);
			c.blur = 0.8f;
		}
		else if (t < T_Land)
		{
			const float a = t - T_Air;
			const float3 p = FlightPath(m::max(0.0f, a - 0.12f));
			const float dist = m::lerp(8.5f, 5.0f, Smooth(3.0f, 8.0f, a));
			const float turn = -0.9f + 0.10f * a;
			c.pos = p + float3(dist * std::sin(turn), -0.10f * dist + 0.35f * std::sin(a * 0.6f), -dist * std::cos(turn));
			c.target = p + float3(-0.5f, 0.0f, 0.0f);
			c.fov = 38.0f;
			c.fill = 5.0f;
			c.focus = m::distance(c.pos, qp);
			c.blur = 0.7f;
		}
		else if (t < T_Tube)
		{
			const float a = (t - T_Land) / (T_Tube - T_Land);
			const float e = Smooth(0.18f, 0.5f, a);
			const float3 g(LandAt.x + 0.9f, Ground(LandAt.x, LandAt.z) + 0.5f, LandAt.z - 0.2f);
			const float3 look = m::lerp(m::lerp(qp, g, 0.65f), qp + float3(0, 0.12f, 0), e);
			c.pos = m::lerp(float3(LandAt.x + 0.5f, 2.2f, LandAt.z - 8.8f), look + float3(0.9f - 2.0f * a, 1.55f, -4.6f), e);
			c.target = look;
			c.fov = 33.0f;
			c.focus = m::distance(c.pos, qp);
			c.blur = 0.75f;
		}
		else
		{
			const TubePose T = Tube();
			const float a = (t - T_Tube) / (T_End - T_Tube);
			const float3 mouth = T.pos + T.axis * TubeShape::Length;
			const float3 look = m::lerp(mouth + float3(0, 0.2f, 0), qp + float3(0, 0.15f, 0), 0.35f + 0.4f * Smooth(0.0f, 0.9f, a));
			const float3 side = m::normalizesafe(m::cross(float3(0, 1, 0), T.axis));   // quer zum Glas, zur Kamera hin
			const float turn = side.z < 0.0f ? 1.0f : -1.0f;
			c.pos = mouth + m::lerp(T.axis * 5.2f + side * (3.9f * turn) + float3(0, 1.5f, 0), T.axis * 4.7f + side * (0.45f * turn) + float3(0, 0.75f, 0), Smooth(0.0f, 1.0f, a));
			c.target = look;
			c.fov = 36.0f;
			c.focus = m::distance(c.pos, qp);
			c.blur = 0.55f;
		}

		// ---- Blende und Text
		out.black = m::max(1.0f - Smooth(0.0f, 2.0f, t), Smooth(T_End - 1.6f, T_End - 0.1f, t));
		for (float at : { T_Air, T_Land }) out.black = m::max(out.black, 1.0f - Smooth(0.0f, 0.45f, m::abs(t - at)));
		struct Line { float a, b; const char* s; const char* en; };
		static const Line lines[] = {
			{ 2.2f, 6.6f, "Ein schwüler Nachmittag im Juli.", "A muggy afternoon in July." },
			{ 7.4f, 12.6f, "Auf dieses Wetter haben sie gewartet: Heute fliegen alle Nester der Umgebung zugleich.", "This is the weather they have been waiting for: today every nest around takes flight at once." },
			{ 14.2f, 20.0f, "Die Jungkönigin fliegt nur ein einziges Mal in ihrem Leben.", "The young queen flies only once in her life." },
			{ 27.0f, 31.0f, "Hoch in der Luft paart sie sich.", "High up in the air, she mates." },
			{ 31.8f, 37.2f, "Der Samenvorrat reicht für ihr ganzes Leben. Das können über zwanzig Jahre sein.", "The sperm she stores lasts for the rest of her life. That can be more than twenty years." },
			{ 45.2f, 51.5f, "Am Boden wirft sie die Flügel ab. Sie braucht sie nie wieder.", "Back on the ground, she sheds her wings. She will never need them again." },
			{ 56.0f, 63.6f, "Jetzt sucht sie einen dunklen, feuchten Platz. Du hast einen für sie.", "Now she is looking for a dark, damp place. You have one for her." },
		};
		out.text = out.textEn = ""; out.textAlpha = 0.0f;
		for (const Line& l : lines)
			if (t > l.a && t < l.b) { out.text = l.s; out.textEn = l.en; out.textAlpha = m::min(Smooth(l.a, l.a + 0.7f, t), 1.0f - Smooth(l.b - 0.7f, l.b, t)); }

		// ---- Ameisen
		AntVis::PoseFrame& f = out.ants;
		f.Clear();
		for (const State::Extra& e : s.crowd) if (s.scene == 0 && t >= e.start && !e.gone) e.w.Draw(f, c.pos, t, c.focus, 0.3f * c.blur);
		s.queen.Draw(f, c.pos, t, c.focus, 0.3f * c.blur);
		if (out.animals)
		{
			out.animals->clear();
			for (const State::Extra& e : s.crowd) if (s.scene == 0 && t >= e.start && !e.gone) out.animals->push_back(e.w);
			out.animals->push_back(s.queen);
		}
		if (t >= T_Air && t < T_Land)
		{
			const float a = t - T_Air;
			s.mate.Draw(f, c.pos, t, c.focus, 0.3f * c.blur);
			if (out.animals) out.animals->push_back(s.mate);
			// Schwarm: Männchen und andere Königinnen kreisen durcheinander, je weiter weg, desto mehr
			for (int i = 0; i < 190; i++)
			{
				const unsigned id = 1000u + (unsigned)i;
				const float h1 = Hash(id, 1), h2 = Hash(id, 2), h3 = Hash(id, 3), h4 = Hash(id, 4);
				const float spread = 6.0f + 85.0f * h1 * h1;
				const float w1 = 0.5f + 0.7f * h2, w2 = 0.6f + 0.8f * h3;
				auto at = [&](float x) {
					const float3 mid = FlightPath(x * 0.8f + 2.0f);
					return mid + float3((h2 - 0.5f) * 2.2f * spread + 3.0f * std::sin(x * w1 + h1 * 40.0f), (h3 - 0.45f) * 1.3f * spread + 2.0f * std::sin(x * w2 + h4 * 50.0f),
						2.5f + spread * (0.25f + h4) + 2.5f * std::cos(x * w1 * 0.9f + h3 * 30.0f));
				};
				Walker w;
				w.id = id; w.air = true; w.open = 1.0f; w.beat = 1.0f;
				w.sex = h4 > 0.9f ? 1 : 2;
				w.size = w.sex == 1 ? 1.85f : 1.05f;
				w.wing[0] = w.wing[1] = true;
				const float3 p = at(a), v = at(a + 0.05f) - p;
				if (m::distance(p, qp) < 2.5f) continue;
				w.Move(p, float3(v.x, 0.05f + 0.3f * v.y, v.z), dt, nullptr);
				w.Draw(f, c.pos, t, c.focus, 0.3f * c.blur);
				if (out.animals) out.animals->push_back(w);
			}
		}
		out.droppedUp[0] = out.droppedUp[1] = float3();
		if (t >= T_Touch)
			for (int k = 0; k < 2; k++)
			{
				const float drop = T_Shed + (k == 0 ? 1.1f : 2.2f);
				if (t < drop) continue;
				const float fall = 1.0f - Smooth(0.0f, 0.45f, t - drop);
				const float3 n = Normal(s.dropped[k].x, s.dropped[k].z);
				out.dropped[k] = s.dropped[k] + n * (0.03f + 0.27f * fall);
				out.droppedUp[k] = m::normalizesafe(n + float3(0.25f, 0, 0.1f));
				PushWing(f, s.dropped[k] + n * (0.05f + 0.25f * fall), float3(0.4f, 0, k == 0 ? 0.9f : -0.7f), n + float3(0.25f, 0, 0.1f), k == 0 ? -1 : 1, 1.15f, 0.7f, 0.5f * fall);
			}
	}
}
