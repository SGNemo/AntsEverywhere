#include "TubeScene.h"
#include <algorithm>
#include <cmath>

namespace Intro
{
	namespace m = AntSim::math;

	namespace
	{
		constexpr float TwoPi = 6.2831853f;

		/// Drehkörper um +x: Profil (x, Radius); Normalen zeigen nach außen, wenn x wächst.
		void Lathe(AntVis::MeshData& md, const std::vector<float2>& prof, int seg, float rough, float seed)
		{
			const uint32_t base = (uint32_t)md.pos.size();
			const int row = seg + 1;
			for (size_t i = 0; i < prof.size(); i++)
				for (int k = 0; k <= seg; k++)
				{
					const float an = TwoPi * (float)(k % seg) / (float)seg;
					float r = prof[i].y, x = prof[i].x;
					if (rough > 0.0f)
					{
						// Watte: weiche Wülste und Fasern
						const float cx = std::cos(an) * 1.6f, cy = std::sin(an) * 1.6f;
						const float n = AntSim::noise::cnoise(float2(x * 1.9f + seed + cx, cy + x * 0.7f)) + 0.5f * AntSim::noise::cnoise(float2(x * 5.0f + seed + cx * 3.0f, cy * 3.0f)) + 0.25f * AntSim::noise::cnoise(float2(x * 14.0f + cx * 9.0f, cy * 9.0f + seed));
						const float edge = m::saturate(r / 0.3f);
						x += rough * 1.6f * n * (1.0f - m::saturate((r - 0.55f) / 0.2f));
						r = m::max(0.0f, r + rough * (n - 0.6f) * edge);
					}
					md.Add(float3(x, r * std::cos(an), r * std::sin(an)), float2((float)k / (float)seg * 3.0f, x), float4(1, 1, 1, 1));
				}
			for (size_t i = 0; i + 1 < prof.size(); i++)
				for (int k = 0; k < seg; k++)
				{
					const uint32_t a = base + (uint32_t)((int)i * row + k), b = a + 1, c = a + (uint32_t)row, d = c + 1;
					md.Tri(a, b, c);
					md.Tri(b, d, c);
				}
		}

		/// Platz k in einem kleinen Haufen (dichte Kugelpackung, nach unten offen), Abstand 1.
		const std::vector<float3>& Heap()
		{
			static const std::vector<float3> slots = [] {
				std::vector<float3> v;
				for (int y = 0; y < 4; y++)
					for (int z = -8; z <= 8; z++)
						for (int x = -8; x <= 8; x++)
							v.push_back(float3((float)x + 0.5f * (float)((z + y) & 1), 0.80f * (float)y, 0.866f * (float)z + 0.29f * (float)(y & 1)));
				std::sort(v.begin(), v.end(), [](const float3& a, const float3& b) {
					const float da = a.x * a.x + a.z * a.z + 5.0f * a.y * a.y, db = b.x * b.x + b.z * b.z + 5.0f * b.y * b.y;
					return da != db ? da < db : a.x != b.x ? a.x < b.x : a.z < b.z;
				});
				return v;
			}();
			return slots;
		}

		/// Punkt auf der Innenwand: a entlang der Achse, w seitlich (Bogenlänge), h darüber
		float3 Wall(float a, float w, float h)
		{
			const float phi = m::clamp(w / TubeShape::Inner, -1.35f, 1.35f), r = TubeShape::Inner - h;
			return float3(a, -r * std::cos(phi), r * std::sin(phi));
		}

		void OnWall(const float3& p, float3& q, float3& n)
		{
			float3 d = m::normalizesafe(float3(0, p.y, p.z), float3(0, -1, 0));
			n = -d;
			q = float3(p.x, 0, 0) + d * TubeShape::Inner;
		}
	}

	void TubeGlassMesh(AntVis::MeshData& md)
	{
		md = AntVis::MeshData();
		const float ro = TubeShape::Outer, ri = TubeShape::Inner, len = TubeShape::Length;
		std::vector<float2> p;
		for (int i = 0; i <= 14; i++) { const float a = 0.25f * TwoPi * (float)i / 14.0f; p.push_back(float2(ro - ro * std::cos(a), ro * std::sin(a))); }
		for (int i = 1; i <= 12; i++) p.push_back(float2(ro + (len - ro - 0.12f) * (float)i / 12.0f, ro));
		// Rand leicht aufgeweitet und rund geschmolzen
		p.push_back(float2(len - 0.05f, ro + 0.05f));
		p.push_back(float2(len, ro + 0.03f));
		p.push_back(float2(len + 0.02f, 0.5f * (ro + ri)));
		p.push_back(float2(len, ri));
		p.push_back(float2(len - 0.15f, ri));
		Lathe(md, p, 64, 0.0f, 0.0f);
		md.Finish();
	}

	void TubeWaterMesh(AntVis::MeshData& md)
	{
		md = AntVis::MeshData();
		const float r = TubeShape::Inner - 0.004f;
		std::vector<float2> p;
		for (int i = 0; i <= 14; i++) { const float a = 0.25f * TwoPi * (float)i / 14.0f; p.push_back(float2(0.1f + r - r * std::cos(a), r * std::sin(a))); }
		for (int i = 1; i <= 8; i++) p.push_back(float2(0.1f + r + (TubeShape::Water + 0.3f - r - 0.1f) * (float)i / 8.0f, r));
		p.push_back(float2(TubeShape::Water + 0.3f, 0.0f));
		Lathe(md, p, 48, 0.0f, 0.0f);
		md.Finish();
	}

	void TubeBubbleMesh(AntVis::MeshData& md)
	{
		// flach an die Glaswand gedrückt: oben folgt sie der Rundung, unten der Wasserspiegel
		md = AntVis::MeshData();
		const float half = 0.95f, wide = 0.36f, deep = 0.17f, r = TubeShape::Inner - 0.012f, at = 2.35f;
		const int rows = 20, seg = 32;
		for (int i = 0; i <= rows; i++)
		{
			const float u = 0.5f * TwoPi * (float)i / rows, c = std::sin(u);
			for (int k = 0; k <= seg; k++)
			{
				const float a = TwoPi * (float)(k % seg) / seg;
				const float z = wide * c * std::cos(a), s = std::sin(a);
				const float roof = std::sqrt(r * r - z * z), mid = roof - 0.5f * deep;
				md.Add(float3(at - half * std::cos(u), mid + 0.5f * deep * c * s, z), float2((float)k / seg, (float)i / rows), float4(1, 1, 1, 1));
			}
		}
		for (int i = 0; i < rows; i++)
			for (int k = 0; k < seg; k++)
			{
				const uint32_t a = (uint32_t)(i * (seg + 1) + k), b = a + 1, c = a + (uint32_t)seg + 1, d = c + 1;
				md.Tri(a, c, b);
				md.Tri(b, c, d);
			}
		md.Finish();
	}

	void TubeShadowMesh(AntVis::MeshData& md)
	{
		md = AntVis::MeshData();
		const float y = -TubeShape::Outer + 0.012f, z0 = -1.0f, z1 = 1.8f, x0 = -0.3f, x1 = TubeShape::Length + 0.5f;
		for (int i = 0; i < 4; i++)
		{
			const float x = i & 1 ? x1 : x0, z = i & 2 ? z1 : z0;
			md.Add(float3(x, y, z), float2(z, x), float4(1, 1, 1, 1));
		}
		md.Tri(0, 2, 1);
		md.Tri(1, 2, 3);
		md.Finish();
	}

	void TubeCottonMesh(AntVis::MeshData& md, int which)
	{
		md = AntVis::MeshData();
		const float r = TubeShape::Inner - 0.005f;
		const float a = which ? TubeShape::Plug : TubeShape::Water, b = which ? TubeShape::PlugEnd : TubeShape::Cotton;
		std::vector<float2> p;
		const int cap = 14, mid = 40;
		for (int i = 0; i <= cap; i++) { const float u = 0.25f * TwoPi * (float)i / cap; p.push_back(float2(a + 0.22f - 0.22f * std::cos(u), r * std::sin(u))); }
		for (int i = 1; i < mid; i++)
		{
			const float x = m::lerp(a + 0.22f, b - 0.3f, (float)i / mid);
			// außerhalb des Glases quillt der Stopfen etwas auf
			p.push_back(float2(x, r + 0.16f * Smooth(TubeShape::Length + 0.02f, TubeShape::Length + 0.3f, x)));
		}
		for (int i = 0; i <= cap; i++) { const float u = 0.25f * TwoPi * (float)i / cap; p.push_back(float2(b - 0.3f + 0.3f * std::sin(u), (r + (which ? 0.16f : 0.0f)) * std::cos(u))); }
		Lathe(md, p, 72, 0.045f, which ? 3.0f : 11.0f);
		md.Finish();
	}

	void TubeView::Update(const AntSim::FoundingTube& t, float dt)
	{
		dt = m::min(dt, 0.1f);
		time += dt;
		const Surface wall = OnWall;
		alive = t.QueenAlive();

		// ---- Königin: sitzt bei der Brut, das Gesicht meist zu ihr, rückt ab und zu ein Stück
		if (!started)
		{
			queen.size = 1.95f; queen.sex = 1; queen.id = 1;
		}
		if (alive)
		{
			qWait -= dt;
			if (qWait < 0.0f) { qWait = rng.NextFloat(9.0f, 24.0f); qGoal = rng.NextFloat(8.35f, 8.95f); }
			const float go = m::clamp(qGoal - qa, -0.12f * dt, 0.12f * dt);
			qa += go;
			queen.busy = 0.35f + 0.65f * Smooth(0.2f, 0.9f, std::sin(time * 0.31f));
			queen.curl = t.Colony.Count(AntSim::Brood::Egg) > 0 ? 0.5f * Smooth(0.75f, 0.98f, std::sin(time * 0.17f + 2.0f)) : 0.0f; // legt gerade
			queen.Move(Wall(qa, 0.10f * std::sin(time * 0.05f), 0.0f), float3(-1.0f, 0, 0.12f * std::sin(time * 0.11f)), dt, &wall);
		}

		// ---- Brut: Eier vor der Königin, Larven dahinter, Kokons an der feuchten Watte
		for (auto& b : brood) b.second.seen = false;
		int n[4] = { 0, 0, 0, 0 };
		std::vector<const AntSim::ColonyBalance::Item*> order;
		for (const auto& b : t.Colony.Brood) order.push_back(&b);
		std::sort(order.begin(), order.end(), [](const auto* a, const auto* b) { return a->id < b->id; });
		for (const auto* b : order)
		{
			const int st = m::clamp((int)b->stage, 1, 3);
			const std::vector<float3>& slots = Heap();
			const float3 s = slots[(size_t)m::min(n[st]++, (int)slots.size() - 1)];
			const float gap = st == 1 ? 0.062f : st == 2 ? 0.125f : 0.17f;
			const float at = st == 1 ? 7.62f : st == 2 ? 7.12f : 6.45f;
			const unsigned id = (unsigned)b->id;
			const float jx = (Hash(id, 5) - 0.5f) * 0.3f * gap, jz = (Hash(id, 6) - 0.5f) * 0.3f * gap;
			// Kokons liegen quer, brauchen längs mehr Platz
			const float3 goal(at + (s.x + jx) * gap * (st == 3 ? 0.95f : 1.0f), s.y * gap * 0.9f, s.z * gap * (st == 3 ? 1.75f : 1.0f) + jz);
			Item& q = brood[b->id];
			if (q.stage == 0) { q.at = started ? float3(st == 1 ? 7.85f : goal.x, goal.y, goal.z) : goal; q.yaw = TwoPi * Hash(id, 7); q.roll = TwoPi * Hash(id, 8); }
			if (st == 3) q.yaw = (Hash(id, 7) > 0.5f ? 0.0f : 3.14159265f) + 0.5f * (Hash(id, 9) - 0.5f);
			q.stage = st;
			q.age = m::saturate(b->bio.progress);
			q.at = m::lerp(q.at, goal, started ? m::saturate(dt * 1.2f) : 1.0f);
			q.seen = true;
		}
		for (auto it = brood.begin(); it != brood.end();) it = it->second.seen ? std::next(it) : brood.erase(it);

		// ---- Arbeiterinnen: laufen langsam zwischen Brut und Königin umher
		for (auto& w : workers) w.second.seen = false;
		for (const auto& x : t.Colony.Workers)
		{
			auto found = workers.find(x.id);
			if (found == workers.end())
			{
				Nurse k;
				k.w.id = (unsigned)x.id + 50u; k.w.size = m::max(0.6f, x.size);
				k.a = 6.5f + 0.8f * Hash((unsigned)x.id, 3); k.phi = 0.9f * (Hash((unsigned)x.id, 4) - 0.5f);
				k.heading = TwoPi * Hash((unsigned)x.id, 5);
				found = workers.emplace(x.id, k).first;
			}
			Nurse& k = found->second;
			k.seen = true;
			k.w.age = x.age < 6.0f ? x.age * 100.0f : 1e9f; // frisch geschlüpft hell
			k.wait -= dt;
			if (k.wait < -rng.NextFloat(1.0f, 5.0f)) k.wait = rng.NextFloat(0.5f, 7.0f);
			k.turn += (rng.NextFloat(-1.0f, 1.0f) * 8.0f - k.turn * 1.5f) * dt;
			k.heading += k.turn * dt;
			const float v = k.wait > 0.0f ? 0.0f : 0.45f;
			// zurück zur Brut, nicht auf die Königin und nicht zu hoch an die Wand
			float da = std::cos(k.heading), dp = std::sin(k.heading);
			if (k.a > 10.6f) da = -m::abs(da);
			if (k.a < 6.15f) da = m::abs(da);
			if (k.phi > 1.1f) dp = -m::abs(dp);
			if (k.phi < -1.1f) dp = m::abs(dp);
			const float qx = k.a - qa, qz = k.phi * TubeShape::Inner;
			if (alive && m::abs(qx) < 0.62f && m::abs(qz) < 0.40f) dp = qz >= 0.0f ? 0.9f : -0.9f;
			for (auto& o : workers)
			{
				if (o.first == found->first) continue;
				const float ox = k.a - o.second.a, oz = (k.phi - o.second.phi) * TubeShape::Inner, l = std::sqrt(ox * ox + oz * oz);
				if (l < 0.32f && l > 1e-4f) { da += 1.5f * ox / l * (0.32f - l) / 0.32f; dp += 1.5f * oz / l * (0.32f - l) / 0.32f; }
			}
			const float2 dir = m::normalizesafe(float2(da, dp), float2(1, 0));
			k.heading = std::atan2(dir.y, dir.x);
			k.a += dir.x * v * dt;
			k.phi = m::clamp(k.phi + dir.y * v * dt / TubeShape::Inner, -1.3f, 1.3f);
			k.w.busy = 0.8f;
			const float3 side(0, std::sin(k.phi), std::cos(k.phi));
			const float3 want = float3(1, 0, 0) * dir.x + side * dir.y;
			k.w.Move(Wall(k.a, k.phi * TubeShape::Inner, 0.0f), m::lerp(k.w.fwd, want, m::saturate(dt * 5.0f)), dt, &wall);
		}
		for (auto it = workers.begin(); it != workers.end();) it = it->second.seen ? std::next(it) : workers.erase(it);
		started = true;
	}

	void TubeView::Draw(AntVis::PoseFrame& f, const float3& cam) const
	{
		if (!started) return;
		if (alive) queen.Draw(f, cam, time);
		else AntVis::AddCorpse(f, Wall(qa, 0.0f, 0.10f), float3(-1, 0, 0), float3(0, 1, 0), 1.9f, 1);
		for (const auto& b : brood)
		{
			const Item& q = b.second;
			const float3 floorAt = Wall(q.at.x, q.at.z, 0.0f) + float3(0, q.at.y, 0);
			AntVis::AddBrood(f, q.stage, floorAt, q.yaw, q.age, q.stage == 2 ? 0.8f : 0.0f, (unsigned)b.first, q.roll);
		}
		for (const auto& w : workers) w.second.w.Draw(f, cam, time);
		if (!workers.empty()) AntVis::AddHoney(f, Wall(10.6f, 0.0f, 0.0f), 4.0f); // der Halter gibt den ersten Honigtropfen
	}
}
