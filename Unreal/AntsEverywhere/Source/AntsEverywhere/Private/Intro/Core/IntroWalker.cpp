#include "IntroWalker.h"
#include <cmath>

namespace Intro
{
	namespace m = AntSim::math;
	using AntSim::RigLayout;
	using AntSim::AntShape;

	float Hash(unsigned a, unsigned b)
	{
		unsigned h = a * 374761393u + b * 668265263u + 1274126177u;
		h = (h ^ (h >> 13)) * 1274126177u;
		h ^= h >> 16;
		return (float)(h & 0xFFFFFFu) / 16777216.0f;
	}

	float Smooth(float a, float b, float x)
	{
		float t = m::saturate((x - a) / (b - a));
		return t * t * (3.0f - 2.0f * t);
	}

	/// v um die Einheitsachse k drehen
	static float3 IW_Turn(const float3& v, const float3& k, float a)
	{
		float c = std::cos(a), s = std::sin(a);
		return v * c + m::cross(k, v) * s + k * (m::dot(k, v) * (1.0f - c));
	}

	float Walker::Ride() const
	{
		// Königin: großer Hinterleib, sie steht höher auf den Beinen
		return AntShape::Ride * size * (sex == 1 ? 1.45f : 1.1f) * (1.0f - 0.45f * crouch);
	}

	float Walker::FlapPhase(float time) const { return 6.2831853f * (time * (sex == 1 ? 7.3f : 9.1f) + Hash(id, 77u)); }

	float3 Walker::Hinge() const
	{
		return thorax + up * ((sex == 1 ? 0.060f : 0.045f) * size) - fwd * (0.03f * size);
	}

	void Walker::Move(const float3& p, const float3& dir, float dt, const Surface* s)
	{
		const float3 old = pos;
		pos = p;
		fwd = m::normalizesafe(dir, fwd);
		const float ride = Ride();
		if (air || !s)
		{
			up = m::normalizesafe(up - fwd * m::dot(up, fwd), float3(0, 1, 0));
			thorax = p;
			head = p + fwd * (AntShape::HeadToThorax * size);
			gaster = p - m::normalizesafe(fwd + up * (0.12f + 0.5f * curl), fwd) * (AntShape::ThoraxToGaster * size);
			ready = false;
			moving = 0.0f;
			return;
		}
		// Körper über dem Untergrund: Kopf und Hinterleib folgen ihm gedämpft (Mulden, Kanten)
		float3 q, n, qh, nh, qg, ng;
		(*s)(p, q, n);
		pos = q;
		const float3 flat = m::normalizesafe(fwd - n * m::dot(fwd, n), fwd);
		(*s)(q + flat * (AntShape::HeadToThorax * size), qh, nh);
		(*s)(q - flat * (AntShape::ThoraxToGaster * size), qg, ng);
		const float3 upNew = m::normalizesafe(n * 1.2f + nh + ng, n);
		const float follow = ready ? 1.0f - std::exp(-dt * 14.0f) : 1.0f;
		up = m::normalizesafe(m::lerp(up, upNew, follow), upNew);
		fwd = m::normalizesafe(flat - up * m::dot(flat, up), flat);
		const float bob = 0.004f * size * std::sin(phase * 12.566f) * m::saturate(moving);
		const float3 t = q + up * (ride + bob);
		const float3 h = m::lerp(t + fwd * (AntShape::HeadToThorax * size), qh + nh * ride, 0.55f);
		const float3 g = m::lerp(t - fwd * (AntShape::ThoraxToGaster * size), qg + ng * ride, 0.6f) - up * (0.05f * size * curl);
		thorax = t;
		head = t + m::normalizesafe(h - t, fwd) * (AntShape::HeadToThorax * size);
		gaster = t + m::normalizesafe(g - t, -fwd) * (AntShape::ThoraxToGaster * size);

		const float3 side = m::normalizesafe(m::cross(up, fwd), float3(1, 0, 0));
		const float walked = ready ? m::distance(old, q) : 0.0f;
		const float speed = dt > 0.0f ? walked / dt : 0.0f;
		moving = m::lerp(moving, m::saturate(speed / (0.3f * size)), m::saturate(dt * 10.0f));
		const float stride = 0.15f * size, share = 0.42f;
		phase = m::frac(phase + walked / stride);
		for (int k = 0; k < 6; k++)
		{
			const float3 rest = RigLayout::Foot(k) * size;
			const float3 base = q + side * rest.x + fwd * rest.z;
			float3 home, hn;
			(*s)(base, home, hn);
			if (!ready) { foot[k] = from[k] = home; swing[k] = false; continue; }
			const float lp = m::frac(phase + (RigLayout::Tripod(k) == 0 ? 0.0f : 0.5f));
			const bool walks = moving > 0.05f;
			if (walks && lp < share)
			{
				if (!swing[k]) { swing[k] = true; from[k] = foot[k]; }
				const float u = lp / share, e = u * u * (3.0f - 2.0f * u);
				float3 aim, an;
				(*s)(base + fwd * (0.5f * (1.0f - share) * stride + (share - lp) * stride), aim, an);
				foot[k] = m::lerp(from[k], aim, e) + up * (RigLayout::LegLift * size * std::sin(u * 3.14159265f));
			}
			else
			{
				if (swing[k] && walks) { float3 fq, fn; (*s)(foot[k], fq, fn); foot[k] = fq; }
				swing[k] = false;
				// steht: ein zu weit weg geratener Fuß (Drehen auf der Stelle, Anhalten im Schwung) rückt nach
				const float off = m::distance(foot[k], home);
				const float limit = walks ? 0.085f * size : 0.03f * size;
				float3 fq, fn;
				if (off > limit) (*s)(m::lerp(foot[k], home, m::saturate(dt * 9.0f)), fq, fn);
				else (*s)(foot[k], fq, fn);
				foot[k] = m::lerp(foot[k], fq, m::saturate(dt * 20.0f));
			}
		}
		ready = true;
	}

	void PushWing(AntVis::PoseFrame& out, const float3& hinge, const float3& fwd, const float3& up, int side, float length, float open, float lift, float veil, float fade)
	{
		const float sd = (float)side;
		const float3 u0 = m::normalizesafe(up, float3(0, 1, 0));
		const float3 sv = m::normalizesafe(m::cross(u0, fwd), float3(1, 0, 0));
		// Form: Länge nach −z, Vorderrand +x (außen). Aufklappen dreht sie um die Hochachse nach vorne, der Schlag um die Körperachse.
		const float yaw = 1.45f * open;
		float3 back = -fwd * std::cos(yaw) + sv * (sd * std::sin(yaw));
		float3 normal = m::normalizesafe(u0 + sv * (sd * 0.08f * (1.0f - open)), u0);
		back = IW_Turn(back, fwd, sd * lift);
		normal = IW_Turn(normal, fwd, sd * lift);
		normal = m::normalizesafe(normal - back * m::dot(normal, back), u0);
		AntVis::Inst i;
		i.pos = hinge + sv * (sd * 0.012f * length);
		i.fwd = -back;
		i.up = normal;
		i.scale = float3(sd * length, length, length);
		i.data = float4(veil, fade, 0, 0);
		i.key = (out.owner * 2654435761u | 1u) + out.ownerSub++; // Besitzer setzt AddAnt: Unreal kennt so die Bewegung je Flügel
		out.list[(int)AntVis::Part::Wings].push_back(i);
	}

	float Drift(float t, unsigned seed)
	{
		const float f = std::floor(t);
		const unsigned i = (unsigned)(int)f;
		return m::lerp(Hash(i, seed), Hash(i + 1u, seed), Smooth(0.0f, 1.0f, t - f)) * 2.0f - 1.0f;
	}

	void Walker::Bones(float time, Skeleton& o) const
	{
		const unsigned sd0 = id * 64u;
		const float go = air ? 0.0f : m::saturate(moving);
		const float3 side0 = m::normalizesafe(m::cross(up, fwd), float3(1, 0, 0));
		// Beim Gehen schwankt der Körper leicht über das stehende Dreibein, der Hinterleib schwingt nach
		const float step = phase * 6.2831853f, sway = 0.0055f * size * go * std::sin(step);
		o.up = m::normalizesafe(up + side0 * (0.045f * go * std::sin(step + 0.6f) + 0.02f * Drift(time * 0.7f, sd0 + 1u)), up);
		o.fwd = m::normalizesafe(fwd - o.up * m::dot(fwd, o.up) + side0 * (0.02f * go * std::cos(step)), fwd);
		const float3 side = m::normalizesafe(m::cross(o.up, o.fwd), side0);
		o.thorax = thorax + side0 * sway;
		o.head = head + side0 * (sway * 0.4f);
		o.gaster = gaster + side0 * (0.010f * size * (go * std::sin(step - 0.9f) + 0.5f * Drift(time * 0.8f, sd0 + 2u))) + up * (0.006f * size * Drift(time * 1.1f, sd0 + 3u));
		if (air)
		{
			// im Takt des (verlangsamt gezeigten) Flügelschlags hebt und senkt sich der Körper
			const float lift = 0.014f * size * beat * std::cos(FlapPhase(time));
			o.thorax = o.thorax + up * lift; o.head = o.head + up * (lift * 0.8f); o.gaster = o.gaster + up * (lift * 1.5f);
		}
		const float look = air ? 0.35f : 1.0f - 0.45f * go;
		const float yaw = 0.24f * look * Drift(time * 1.3f, sd0 + 4u), pitch = 0.10f * look * Drift(time * 1.1f, sd0 + 5u) - 0.10f - 0.25f * groom;
		const float3 hf0 = m::normalizesafe(o.head - o.thorax, o.fwd);
		o.headFwd = m::normalizesafe((hf0 * std::cos(yaw) + side * std::sin(yaw)) * std::cos(pitch) + o.up * std::sin(pitch), hf0);
		o.headUp = m::normalizesafe(o.up - o.headFwd * m::dot(o.up, o.headFwd) + side * (0.10f * look * Drift(time * 0.9f, sd0 + 6u) + 0.25f * groom), o.up);
		const float3 hside = m::normalizesafe(m::cross(o.headUp, o.headFwd), side);

		float3* j = o.joint;
		// ---- Fühler: Schaft und Geißel wie ein Knie, die Spitze tastet dicht über dem Boden, beide unabhängig
		const float male = sex == 2 ? 1.12f : 1.0f, ls = RigLayout::Scape * size * male, lf = RigLayout::Funiculus * size * male;
		for (int sd = 0; sd < 2; sd++)
		{
			const float3 outv = hside * (sd == 0 ? -1.0f : 1.0f);
			const float3 base = o.head + o.headFwd * (0.0165f * size) + outv * (0.0165f * size) + o.headUp * (0.021f * size);
			const unsigned q = sd0 + 10u + (unsigned)sd * 8u;
			const float speed = air ? 1.2f : 2.2f + 2.2f * busy;
			const float n1 = Drift(time * speed, q), n2 = Drift(time * speed * 0.8f, q + 1u), n3 = Drift(time * speed * 1.5f, q + 2u);
			float3 tip, pole;
			if (air)
			{
				tip = base + o.headFwd * ((0.150f + 0.012f * n1) * size) + outv * ((0.070f + 0.018f * n2) * size) + o.headUp * ((0.030f + 0.018f * n3) * size);
				pole = base + o.headUp * (0.2f * size) + outv * (0.05f * size);
			}
			else
			{
				const float3 low = base - o.up * m::dot(base - pos, o.up);
				tip = low + o.fwd * ((0.128f + 0.032f * n1) * size) + outv * ((0.050f + 0.045f * n2) * size) + o.up * ((0.010f + 0.055f * m::saturate(n3 * 1.3f) * (0.4f + 0.6f * busy)) * size);
				pole = base + o.headUp * (0.2f * size) + outv * (0.12f * size) + o.headFwd * (0.04f * size);
			}
			if (sd == 1 && groom > 0.0f)
			{
				const float3 g = o.head + o.headFwd * (0.085f * size) + outv * (0.030f * size) - o.up * (0.055f * size);
				tip = m::lerp(tip, g, groom);
				pole = m::lerp(pole, base + outv * (0.2f * size) + o.headFwd * (0.06f * size), groom);
			}
			float3 fo;
			j[18 + sd * 3] = base;
			j[19 + sd * 3] = AntSim::RigJob::Knee(base, tip, ls, lf, pole, fo);
			j[20 + sd * 3] = fo;
		}
		// ---- Beine
		for (int k = 0; k < 6; k++)
		{
			const float3 hr = RigLayout::Hip(k) * size;
			const float2 seg = RigLayout::Segments(k) * size;
			const float3 hip = o.thorax + side * hr.x + o.up * hr.y + o.fwd * hr.z;
			const float s1 = (float)RigLayout::Side(k);
			const int pair = RigLayout::Pair(k);
			float3 f = foot[k], pole = hip + o.up * (0.1f * size) + side * (s1 * 0.05f * size);
			if (air)
			{
				// im Flug: Vorderbeine angezogen, Hinterbeine lang nach hinten, alles pendelt für sich
				const float d1 = 0.016f * size * Drift(time * 2.1f, sd0 + 30u + (unsigned)k), d2 = 0.014f * size * Drift(time * 1.7f, sd0 + 40u + (unsigned)k);
				const float z = pair == 0 ? 0.095f : pair == 1 ? -0.075f : -0.235f;
				const float x = pair == 0 ? 0.050f : pair == 1 ? 0.105f : 0.075f;
				const float y = pair == 0 ? 0.075f : pair == 1 ? 0.110f : 0.105f;
				f = o.thorax + side * (s1 * x * size + d1) - o.up * (y * size + d2) + o.fwd * (z * size + d2);
			}
			else if (pair == 0 && s1 > 0.0f && groom > 0.0f)
			{
				// Putzen: Sporn am Vorderbein fährt den Fühler entlang zur Spitze, danach kurz zum Mund
				const float u = m::frac(time * 0.95f), along = Smooth(0.0f, 0.62f, u);
				const float3 on = m::lerp(j[22], j[23], 0.1f + 0.9f * along), mouth = o.head + o.headFwd * (0.055f * size) - o.up * (0.03f * size) + side * (0.01f * size);
				const float back = Smooth(0.62f, 0.78f, u) * (1.0f - Smooth(0.86f, 1.0f, u));
				f = m::lerp(f, m::lerp(on, mouth, back) - side * (0.006f * size), groom);
				pole = m::lerp(pole, hip + side * (0.12f * size) + o.fwd * (0.05f * size), groom);
			}
			float3 fo;
			j[k * 3] = hip;
			j[k * 3 + 1] = AntSim::RigJob::Knee(hip, f, seg.x, seg.y, pole, fo);
			j[k * 3 + 2] = fo;
		}
	}

	void Walker::Draw(AntVis::PoseFrame& out, const float3& cam, float time, float focus, float aperture) const
	{
		AntVis::PoseSettings ps;
		ps.farDistance = 220.0f;
		Skeleton sk;
		Bones(time, sk);
		AntSim::AntBody b{};
		b.head = sk.head; b.thorax = sk.thorax; b.gaster = sk.gaster;
		b.up = sk.up; b.scale = size; b.init = 1;
		b.gaitPhase = phase; b.speed = moving > 0.05f ? size : 0.0f;
		AntVis::AntLook look;
		look.body = &b;
		look.sex = sex;
		look.id = id;
		look.colony = colony;
		look.age = age;
		look.gaitMode = moving > 0.05f ? AntSim::GaitMode::Walk : AntSim::GaitMode::Still;
		look.dist = m::distance(thorax, cam);
		const bool isNear = look.dist < (air ? 25.0f : 16.0f);
		if (isNear) look.joints = sk.joint;
		AntVis::AddAnt(out, look, ps);

		const float3 hinge = Hinge();
		for (int sd = 0; sd < 2; sd++)
		{
			if (!wing[sd]) continue;
			const int sg = sd == 0 ? -1 : 1;
			const float circle = aperture * m::abs(look.dist - focus) / m::max(focus, 0.1f), wide = 0.3f * WingLength();
			const float clear = wide / (wide + circle);
			if (beat < 0.05f) { PushWing(out, hinge, fwd, up, sg, WingLength(), open, 0.04f * open, 0.0f, 1.0f - clear); continue; }
			// Über 100 Schläge je Sekunde sieht man nur als Schleier: viele dünne Lagen quer durch den Schlagbogen, an den Umkehrpunkten dichter
			const int layers = look.dist < 9.0f ? 32 : isNear ? 10 : 6;
			const float veil = clear * (layers == 32 ? 0.18f : layers == 10 ? 0.36f : 0.36f);
			if (veil < 0.012f) continue;
			// Vor hellem Himmel verschwindet ein reiner Schleier (PC-Runde 12, Sekunde 33). Aus der Nähe steht darum der verlangsamt gezeigte Flügel
			// selbst mit im Schleier, mit Adern, über eine halbe Bildzeit verwischt und im Takt des Körpers (FlapPhase)
			if (isNear)
				for (int l = 0; l < 4; l++)
					PushWing(out, hinge, fwd, up, sg, WingLength(), open, beat * (0.12f + 0.95f * std::cos(FlapPhase(time - 0.0035f * (float)l))), 0.0f, 1.0f - clear * (l == 0 ? 0.85f : 0.40f));
			// An den Umkehrpunkten und von oben gesehen liegen viele Lagen übereinander und würden zusammen schwarz (PC-Runde 13, Sekunde 31).
			// Darum je Lage: wie viele andere decken sie im Bild (Winkelabstand gegen Flügelbreite)? Der Stapel bleibt so durchscheinend.
			const float3 sv = m::normalizesafe(m::cross(up, fwd), float3(1, 0, 0)), eye = m::normalizesafe(cam - hinge, up);
			const float3 r0 = m::normalizesafe(m::cross(eye, fwd), sv), r1 = m::cross(eye, r0);
			float turn[32];
			for (int l = 0; l < layers; l++)
			{
				const float lift = beat * (0.12f + 0.95f * std::cos(3.14159265f * ((float)l + 0.5f) / (float)layers)), yaw = 1.45f * open;
				const float3 d = IW_Turn(sv * ((float)sg * std::sin(yaw)) - fwd * std::cos(yaw), fwd, (float)sg * lift);
				turn[l] = std::atan2(m::dot(d, r1), m::dot(d, r0));
			}
			for (int l = 0; l < layers; l++)
			{
				const float a = 3.14159265f * ((float)l + 0.5f) / (float)layers;
				PushWing(out, hinge, fwd, up, sg, WingLength(), open, beat * (0.12f + 0.95f * std::cos(a)), veil);
				float over = 0.0f;
				for (int o = 0; o < layers; o++) over += m::saturate(1.0f - m::abs(std::remainder(turn[o] - turn[l], 6.2831853f)) / 0.45f);
				const float thin = m::min(veil, (1.0f - std::pow(1.0f - 0.74f * clear, 1.0f / m::max(over, 1.0f))) / 1.35f);
				// Lagen, die man fast von der Kante sieht, stünden sonst als lose Striche nebeneinander: dort wird der Schleier dünner
				AntVis::Inst& w = out.list[(int)AntVis::Part::Wings].back();
				const float3 middle = w.pos - w.fwd * (0.5f * WingLength());
				w.data.x = thin * (0.08f + 0.92f * m::saturate(1.5f * m::abs(m::dot(w.up, m::normalizesafe(cam - middle, up)))));
			}
		}
	}
}
