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

	void Walker::Draw(AntVis::PoseFrame& out, const float3& cam, float time, float focus, float aperture) const
	{
		AntVis::PoseSettings ps;
		ps.farDistance = 220.0f;
		AntSim::AntBody b{};
		b.head = head; b.thorax = thorax; b.gaster = gaster;
		b.up = up; b.scale = size; b.init = 1;
		b.gaitPhase = phase; b.speed = moving > 0.05f ? size : 0.0f;
		AntVis::AntLook look;
		look.body = &b;
		look.sex = sex;
		look.id = id;
		look.age = age;
		look.gaitMode = moving > 0.05f ? AntSim::GaitMode::Walk : AntSim::GaitMode::Still;
		look.dist = m::distance(thorax, cam);
		float3 j[RigLayout::JointsPerAnt];
		const bool isNear = look.dist < (air ? 25.0f : 16.0f);
		if (isNear)
		{
			const float3 side = m::normalizesafe(m::cross(up, fwd), float3(1, 0, 0));
			const float3 hf = m::normalizesafe(head - thorax, fwd);
			for (int k = 0; k < 6; k++)
			{
				const float3 hr = RigLayout::Hip(k) * size;
				const float2 seg = RigLayout::Segments(k) * size;
				const float3 hip = thorax + side * hr.x + up * hr.y + fwd * hr.z;
				float3 f = foot[k];
				if (air)
				{
					// im Flug: Beine angezogen, Hinterbeine lang nach hinten, alles schwingt leicht mit
					const float sway = 0.012f * size * std::sin(time * 9.0f + (float)k * 1.3f + (float)id);
					const float sd = (float)RigLayout::Side(k);
					const int pair = RigLayout::Pair(k);
					const float z = pair == 0 ? 0.075f : pair == 1 ? -0.06f : -0.20f;
					const float x = pair == 0 ? 0.055f : pair == 1 ? 0.085f : 0.075f;
					f = thorax + side * (sd * (x * size + sway)) - up * ((pair == 2 ? 0.075f : 0.095f) * size + sway) + fwd * (z * size);
				}
				const float3 pole = hip + up * (0.1f * size) + side * ((float)RigLayout::Side(k) * 0.05f * size);
				float3 fo;
				j[k * 3] = hip;
				j[k * 3 + 1] = AntSim::RigJob::Knee(hip, f, seg.x, seg.y, pole, fo);
				j[k * 3 + 2] = fo;
			}
			for (int sd = 0; sd < 2; sd++)
			{
				const float3 outv = side * (sd == 0 ? -1.0f : 1.0f);
				const float3 base = head + hf * (0.03f * size) + outv * (0.013f * size) + up * (0.016f * size);
				const float w = time * (air ? 3.0f : 5.5f) + (float)id * 1.7f + (sd == 0 ? 0.0f : 2.6f);
				const float amp = air ? 0.05f : 0.05f + 0.22f * busy;
				const float sweep = amp * std::sin(w) + 0.5f * amp * std::sin(w * 2.3f + 1.0f);
				const float dip = amp * std::cos(w * 1.3f);
				auto dirf = [&](float yaw, float pitch) {
					return m::normalizesafe((hf * std::cos(yaw) + outv * std::sin(yaw)) * std::cos(pitch) + up * std::sin(pitch), hf);
				};
				const float male = sex == 2 ? 1.15f : 1.0f;
				const float3 elbow = base + dirf(0.55f + sweep, (air ? 0.5f : 0.38f) - 0.4f * dip) * (RigLayout::Scape * size * male);
				const float3 tip = elbow + dirf(0.15f + 0.6f * sweep, (air ? -0.15f : -0.85f) - dip) * (RigLayout::Funiculus * size * male);
				j[18 + sd * 3] = base; j[19 + sd * 3] = elbow; j[20 + sd * 3] = tip;
			}
			look.joints = j;
		}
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
			const int layers = look.dist < 9.0f ? 24 : isNear ? 10 : 4;
			const float veil = clear * (layers == 24 ? 0.20f : layers == 10 ? 0.30f : 0.36f);
			if (veil < 0.012f) continue;
			for (int l = 0; l < layers; l++)
			{
				const float a = 3.14159265f * ((float)l + 0.5f) / (float)layers;
				PushWing(out, hinge, fwd, up, sg, WingLength(), open, beat * (0.12f + 0.95f * std::cos(a)), veil);
			}
		}
	}
}
