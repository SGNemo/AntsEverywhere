#include "TonRegie.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include "antsim/SimWorld.h"

namespace AntTon
{
	namespace m = AntSim::math;

	const char* const LoopNames[LoopCount] = { "S_Schleife_Krabbeln", "S_Schleife_Gewimmel", "S_Schleife_Zimmer", "S_Schleife_Tag", "S_Schleife_Nacht",
		"S_Schleife_Wiese", "S_Schleife_Fliege", "S_Schleife_Kaefer", "S_Schleife_Koenigin" };
	const char* const ShotNames[ShotCount] = { "S_Korn", "S_Graben", "S_Rieseln", "S_Tropfen", "S_Wasserschale", "S_Giessen", "S_Klopfen", "S_Ablegen",
		"S_Schalter", "S_Anstecken", "S_Tippen", "S_Pinsel" };
	const int ShotVariants[ShotCount] = { 6, 6, 4, 3, 1, 1, 1, 1, 1, 1, 1, 1 };
	const char* const MusicNames[MusicCount] = { "M_Erde", "M_Sandkorn", "M_Nacht", "M_Hochzeitsflug", "M_Winter" };

	/// Mischung: Körner sind als Datei laut aufgenommen und sollen im Spiel leise bleiben
	static float Trim(Shot s) { return s == Korn ? 0.30f : s == Graben ? 0.34f : 0.36f; }

	float Regie::Near(float cm) { return 1.0f / (1.0f + std::pow(std::max(cm, 0.0f) / 7.0f, 2.0f)); }

	/// 0..1: Erde zwischen dieser Stelle und dem nächsten Glas oder der Oberfläche dämpft.
	static float Muffle(const AntSim::SimWorld& w, AntSim::int3 c)
	{
		const AntSim::GridInfo& g = w.Soil.Grid;
		if (!g.InBounds(c)) return 1.0f;
		const float up = (float)(w.Soil.InitialHeight[c.x + g.size.x * c.z] - c.y);
		if (up <= 0.0f) return 1.0f;
		float side;
		if (g.Round())
		{
			const AntSim::float2 a = g.Axis((float)c.x);
			side = g.roundR - m::length(AntSim::float2((float)c.x, (float)c.z) - a);
		}
		else side = (float)std::min(std::min(c.x - g.WallLo(c.x), g.WallHi(c.x) - 1 - c.x), std::min(c.z, g.size.z - 1 - c.z));
		return std::exp(-std::max(0.0f, std::min(side, up)) * g.cell / 1.5f);
	}

	void Regie::Ants(const Input& in, float& crowd, std::vector<Event>& events)
	{
		const AntSim::SimWorld& w = *in.world;
		const AntSim::GridInfo& g = w.Soil.Grid;
		const int n = w.Ants.Ants.Length();
		const bool known = (int)before.size() == n;
		if (!known) before.assign((size_t)std::max(0, n), 0);
		const bool bodies = w.Motion.Bodies.IsCreated() && w.Motion.Bodies.Length() >= n;
		float energy = 0.0f;
		for (int i = 0; i < n; i++)
		{
			const AntSim::Ant& a = w.Ants.Ants[i];
			if (a.state == AntSim::AntState::Unborn) { before[i] = 0; continue; }
			const unsigned char carry = a.state == AntSim::AntState::Carry;
			const bool changed = known && carry != before[i];
			before[i] = carry;
			const float speed = bodies ? w.Motion.Bodies[i].speed : 0.0f;
			if (!changed && speed < 0.05f) continue;
			const float3 at = g.Center(a.cell);
			const float heard = Near(m::length(at - in.camera)) * Muffle(w, a.cell);
			energy += heard * heard * std::min(speed, 1.5f);
			if (changed && heard > 0.02f) events.push_back({ carry ? Graben : Korn, heard, at });
		}
		crowd = energy;
	}

	void Regie::Soil(const Input& in, std::vector<Event>& events)
	{
		const AntSim::SoilSystem& s = in.world->Soil;
		if (!s.Stats.IsCreated()) return;
		const int f = s.Stats[AntSim::SoilStat::Falls], c = s.Stats[AntSim::SoilStat::Collapses];
		if (falls >= 0 && f >= falls) fallen += (float)(f - falls) + 6.0f * (float)std::max(0, c - collapses);
		falls = f; collapses = c;
		fallen *= std::exp(-in.dt / 0.4f);
		slideWait -= in.dt;
		if (fallen < 14.0f * std::sqrt(std::max(1.0f, in.tempo)) || slideWait > 0.0f) return;
		// Ort: der Kamera nächster Block, in dem sich gerade Sand bewegt
		const AntSim::GridInfo& g = s.Grid;
		float best = 1e9f;
		float3 where;
		for (int i = 0; i < g.ChunkCount(); i++)
		{
			if (!s.ChunkActive[i]) continue;
			const AntSim::int3 k(i % g.chunks.x, (i / g.chunks.x) % g.chunks.y, i / (g.chunks.x * g.chunks.y));
			const float3 mid = g.origin + (float3(k) + 0.5f) * ((float)AntSim::GridInfo::ChunkSize * g.cell);
			const float d = m::length(mid - in.camera);
			if (d < best) { best = d; where = mid; }
		}
		if (best > 1e8f) return;
		const float gain = Near(best) * m::saturate(fallen / 60.0f + 0.35f);
		fallen = 0.0f;
		slideWait = Rnd(0.7f, 1.8f);
		if (gain > 0.02f) events.push_back({ Rieseln, gain, where });
	}

	void Regie::Animals(const Input& in, float* want, Out& out)
	{
		const AntSim::SimWorld& w = *in.world;
		const AntSim::GridInfo& g = w.Soil.Grid;
		if (!w.Habitat.On) return;
		if (w.Habitat.PreyItems.IsCreated())
			for (int i = 0; i < w.Habitat.PreyItems.Length(); i++)
			{
				// Fruchtfliege, die springt oder festgehalten wird: sie schlägt mit den Flügeln
				const AntSim::Prey& p = w.Habitat.PreyItems[i];
				if (p.kind != AntSim::PreyKind::FruitFly || !p.Alive()) continue;
				if (p.state != AntSim::PreyState::Air && p.state != AntSim::PreyState::Held) continue;
				const float3 at = g.origin + (p.pos + 0.5f) * g.cell;
				const float v = (p.state == AntSim::PreyState::Air ? 0.8f : 0.45f) * Near(m::length(at - in.camera));
				if (v > want[Fliege]) { want[Fliege] = v; out.loopAt[Fliege] = at; }
			}
		const AntSim::Beetle& b = w.Habitat.Ladybird;
		if (b.state == AntSim::BeetleState::FlyIn || (b.state == AntSim::BeetleState::FlyOff && b.time > AntSim::Beetle::OpenTime))
		{
			const float3 at = g.origin + (b.pos + 0.5f) * g.cell;
			want[Kaefer] = 0.9f * std::sqrt(Near(m::length(at - in.camera) * 0.7f)); // deutlich lauter als eine Ameise
			out.loopAt[Kaefer] = at;
		}
	}

	void Regie::Background(const Input& in, float* want)
	{
		if (in.stage == Stage::Film)
		{
			// Zeiten aus Private/Intro/Core/IntroFilm: Abflug 23,2, in der Luft 25 bis 38, am Boden 41, im Glas 54,5
			const float t = in.filmTime;
			want[Wiese] = t < 54.5f ? 0.9f : 0.9f - 0.6f * m::saturate((t - 54.5f) / 3.0f);
			const float up = m::saturate((t - 22.8f) / 0.6f), down = 1.0f - m::saturate((t - 40.4f) / 0.6f);
			want[Koenigin] = 0.55f * std::min(up, down);
			return;
		}
		want[Zimmer] = 0.26f;
		if (!in.world) return;
		const AntSim::SimWorld& w = *in.world;
		const float phase = w.Ants.DayPhase(); // 0 = Lampe an, 0,25 Mittag, 0,5 Lampe aus
		const float day = m::saturate(0.5f + 2.0f * std::sin(phase * 6.2831853f));
		const float cold = w.Year.On ? m::saturate(-w.Year.TempOffset / 8.0f) : 0.0f; // 1 = Winter
		want[Tag] = 0.30f * day;
		want[Nacht] = 0.38f * (1.0f - day) * (1.0f - cold); // Grillen nur in warmen Nächten
		// nah am Glas tritt das Zimmer zurück
		const AntSim::GridInfo& g = w.Soil.Grid;
		const float3 lo = g.origin, hi = g.origin + float3(g.size) * g.cell, c = in.camera;
		const float3 out3 = m::max(m::max(lo - c, c - hi), float3(0.0f, 0.0f, 0.0f));
		const float duck = 1.0f - 0.45f * Near(m::length(out3) * 1.5f);
		want[Zimmer] *= duck; want[Tag] *= duck; want[Nacht] *= duck;
	}

	void Regie::Score(const Input& in, bool musicPlaying, Out& out)
	{
		if (first || in.stage != lastStage)
		{
			const bool film = in.stage == Stage::Film, wasFilm = !first && lastStage == Stage::Film;
			if (film)
			{
				out.startMusic = lastMusic = Hochzeitsflug;
				out.musicFrom = in.filmTime;
			}
			else if (wasFilm && musicPlaying) out.stopMusic = 6.0f; // Filmmusik darf ausklingen
			musicWait = in.stage == Stage::Menu ? 1.5f : wasFilm ? 14.0f : first ? 6.0f : std::max(musicWait, 4.0f);
			first = false;
			lastStage = in.stage;
			return;
		}
		if (musicPlaying) { musicWait = std::max(musicWait, 0.001f); wasPlaying = true; return; }
		if (wasPlaying)
		{
			// Nach einem Stück ist erst einmal Stille
			wasPlaying = false;
			if (in.stage != Stage::Film) musicWait = std::max(musicWait, in.stage == Stage::Menu ? Rnd(8.0f, 15.0f) : Rnd(70.0f, 160.0f));
		}
		if (in.stage == Stage::Film) return;
		musicWait -= in.dt;
		if (musicWait > 0.0f) return;
		int next = lastMusic == Erde ? Sandkorn : Erde;
		if (in.stage == Stage::Terrarium && in.world)
		{
			const AntSim::SimWorld& w = *in.world;
			const float phase = w.Ants.DayPhase();
			if (w.Year.On && w.Year.TempOffset < -6.0f && lastMusic != Winter) next = Winter;
			else if (phase > 0.5f && lastMusic != MusikNacht) next = MusikNacht;
		}
		out.startMusic = lastMusic = next;
		out.musicFrom = 0.0f;
	}

	void Regie::Update(const Input& in, bool musicPlaying, Out& out)
	{
		out.shots.clear();
		out.startMusic = -1; out.musicFrom = out.stopMusic = 0.0f;
		float want[LoopCount] = {};
		for (float& p : out.loopPitch) p = 1.0f;

		Background(in, want);
		std::vector<Event> events;
		const bool colony = in.world && in.stage != Stage::Film && in.stage != Stage::Tube;
		if (colony && !in.paused)
		{
			float energy = 0.0f;
			Ants(in, energy, events);
			Soil(in, events);
			Animals(in, want, out);
			// Wenige Füße in der Nähe: einzelnes Tippen; viele: dichtes Gewimmel. Zeitraffer macht es nur wenig lauter.
			const float loud = std::sqrt(energy) * (1.0f + 0.12f * std::log2(std::max(1.0f, in.tempo)));
			const float many = m::saturate((loud - 1.5f) / 7.0f);
			want[Krabbeln] = 0.75f * loud / (0.8f + loud) * (1.0f - 0.7f * many);
			want[Gewimmel] = 0.75f * loud / (8.0f + loud) * many;
			out.loopPitch[Krabbeln] = out.loopPitch[Gewimmel] = 1.0f + 0.03f * std::log2(std::max(1.0f, in.tempo));
		}
		else if (!colony) Reset();

		// Einzelklänge: die nächsten zuerst, insgesamt gedeckelt (im Zeitraffer passiert sonst zu viel auf einmal)
		budget = std::min(3.0f, budget + in.dt * ShotsPerSecond);
		std::sort(events.begin(), events.end(), [](const Event& a, const Event& b) { return a.gain > b.gain; });
		const float calm = 1.0f / (1.0f + 0.12f * std::log2(std::max(1.0f, in.tempo)));
		for (const Event& e : events)
		{
			if (budget < 1.0f) break;
			budget -= 1.0f;
			Play p;
			p.shot = e.shot;
			p.gain = Trim(e.shot) * std::min(1.0f, e.gain * calm * Rnd(0.65f, 1.0f));
			p.pitch = Rnd(0.88f, 1.14f);
			p.placed = true;
			p.at = e.at;
			// nie zweimal hintereinander dieselbe Fassung
			const int n = ShotVariants[e.shot];
			p.variant = (lastVariant[e.shot] + 1 + (int)(Rnd(0.0f, 0.999f) * (float)(n - 1))) % n;
			lastVariant[e.shot] = p.variant;
			out.shots.push_back(p);
		}

		for (int i = 0; i < LoopCount; i++)
		{
			const bool slow = i == Zimmer || i == Tag || i == Nacht || i == Wiese;
			const float tau = slow ? 2.5f : want[i] > level[i] ? 0.12f : 0.35f;
			level[i] += (want[i] - level[i]) * (1.0f - std::exp(-in.dt / tau));
			out.loop[i] = level[i] < 0.0005f ? 0.0f : level[i];
		}
		Score(in, musicPlaying, out);
	}

	void Regie::Keeper(const char* action, float value, std::vector<Play>& out)
	{
		auto is = [action](const char* s) { return std::strcmp(action, s) == 0; };
		auto add = [&out](Shot s, float gain, float pitch = 1.0f, int variant = 0) { Play p; p.shot = s; p.gain = gain; p.pitch = pitch; p.variant = variant; out.push_back(p); };
		if (is("wasser")) { if (value >= 0.0f) add(Wasserschale, 0.55f); else add(Ablegen, 0.4f, 0.8f); }
		else if (is("befeuchten") || is("giessen")) add(Giessen, 0.55f);
		else if (is("zucker")) { if (value >= 0.0f) add(Wasserschale, 0.35f, 0.86f); else add(Ablegen, 0.4f, 0.8f); } // dickflüssiger
		else if (is("insekt")) add(Ablegen, value >= 0.0f ? 0.45f : 0.35f, value >= 1.5f ? 0.85f : value >= 0.5f ? 0.95f : 1.2f);
		else if (is("licht") || is("heizen")) add(Schalter, 0.45f, is("heizen") ? 0.9f : 1.0f);
		else if (is("stoeren")) add(Klopfen, 0.8f);
		else if (is("abfall") || is("laeuse")) add(Pinsel, 0.45f, is("laeuse") ? 1.15f : 1.0f);
		else if (is("anstecken")) add(Anstecken, 0.7f);
		else if (is("tippen")) add(Tippen, 0.22f);
	}
}
