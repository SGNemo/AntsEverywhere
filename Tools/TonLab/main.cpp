// tonlab probe [AMEISEN] > ton.txt   : Hörprobe, 80 s Kamerafahrt an ein grabendes Nest (danach mischen.py ton.txt aus.wav)
// tonlab pruefen                     : Prüfungen der Tonregie (Exit 1 = etwas stimmt nicht)
#include "Ton/Core/TonRegie.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include "antsim/SettingsTable.h"
#include "antsim/SimWorld.h"
using namespace AntSim;
using namespace AntTon;
namespace m = AntSim::math;

struct Lab
{
	SoilSettings soil; AntSettings ants; MotionSettings motion;
	SimWorld w;
	explicit Lab(int n)
	{
		std::string err;
		const std::string z = std::to_string(n);
		const std::pair<const char*, std::string> sets[] = { { "antCount", z }, { "startWorkers", z }, { "timeLapse", "1" } };
		for (auto& s : sets) if (!ApplySetting(soil, ants, motion, s.first, s.second, err)) std::fprintf(stderr, "%s\n", err.c_str());
		w.Init(&soil, &ants, 1, &motion);
		w.Step(20 * 60 * 8); // 8 min graben lassen
		w.Motion.ScheduleBodies(0.0f, &w.Ants, &w.Soil);
	}
	/// Ein Bild wie im Spiel.
	void Frame(float dt, float tempo, float& rest)
	{
		rest += dt * tempo / SimWorld::TickSeconds;
		const int k = (int)rest;
		rest -= (float)k;
		if (k > 0) { w.ScheduleTicks(k); w.AfterTicks(); }
		w.Motion.ScheduleBodies(dt * tempo, &w.Ants, &w.Soil);
	}
};

static float Smooth(float a, float b, float t) { t = m::saturate((t - a) / (b - a)); return t * t * (3 - 2 * t); }

static int Probe(int n)
{
	Lab L(n);
	Regie r(1);
	Out o;
	float rest = 0, musicEnd = -1;
	const float dt = 1.0f / 30.0f;
	const GridInfo g = L.w.Soil.Grid;
	// Ziel: die Grabende, die dem vorderen Glas am nächsten ist
	int3 at = L.w.Ants.NestEntrance;
	float best = 1e9f;
	for (int i = 0; i < L.w.Ants.Ants.Length(); i++)
	{
		const Ant& a = L.w.Ants.Ants[i];
		if ((a.state == AntState::Carry || a.state == AntState::Explore) && (float)a.cell.z < best) { best = (float)a.cell.z; at = a.cell; }
	}
	const float3 goal = g.Center(at);
	std::printf("# Ameisen %d, Ziel %.1f %.1f %.1f\n", n, goal.x, goal.y, goal.z);
	for (int f = 0; f * dt < 80.0f; f++)
	{
		const float t = f * dt;
		// 0-10 weit weg, 10-20 heran, 20-45 dicht am Glas, 45-55 Zeitraffer 20×, 55-65 zurück
		const float in = Smooth(10, 20, t) * (1 - Smooth(56, 66, t));
		const float d = std::exp(m::lerp(std::log(75.0f), std::log(2.5f), in));
		const float tempo = t > 45 && t < 55 ? 20.0f : 1.0f;
		Input i;
		i.world = &L.w; i.dt = dt; i.tempo = tempo;
		i.camera = float3(goal.x * in, m::lerp(g.origin.y + 12.0f, goal.y, in), g.origin.z - d);
		L.Frame(dt, tempo, rest);
		r.Update(i, t < musicEnd, o);
		if (f == (int)(68 / dt)) Regie::Keeper("befeuchten", 1, o.shots);
		if (f == (int)(72.5f / dt)) Regie::Keeper("stoeren", 1, o.shots);
		if (f == (int)(75 / dt)) Regie::Keeper("wasser", 1, o.shots);
		std::printf("B %.4f", t);
		for (int k = 0; k < LoopCount; k++) std::printf(" %.4f", o.loop[k]);
		std::printf("\n");
		for (const Play& p : o.shots)
		{
			const float3 v = p.at - i.camera;
			const float pan = p.placed ? std::sin(std::atan2(v.x, v.z)) : 0.0f;
			std::printf("K %.4f %s%s %.4f %.4f %.3f\n", t, ShotNames[p.shot], ShotVariants[p.shot] > 1 ? ("_" + std::to_string(p.variant + 1)).c_str() : "", p.gain, p.pitch, pan);
		}
		if (o.startMusic >= 0) { std::printf("M %.4f %s\n", t, MusicNames[o.startMusic]); musicEnd = t + 120; }
	}
	return 0;
}

static int Check()
{
	int fails = 0;
	auto ok = [&](const char* name, bool good, float v) { if (!good) fails++; std::printf("%-62s %8.3f  %s\n", name, v, good ? "ok" : "DANEBEN"); };
	const auto t0 = std::chrono::steady_clock::now();
	Lab L(300);
	const GridInfo g = L.w.Soil.Grid;
	const float3 nest = g.Center(L.w.Ants.NestEntrance);
	struct Result { float loops[LoopCount] = {}; int shots = 0; float gain = 0; double ms = 0; };
	auto run = [&](float dist, float tempo, bool paused, float seconds)
	{
		Regie r(1); Out o; Result e; float rest = 0;
		const float dt = 1.0f / 30.0f;
		const int frames = (int)(seconds / dt);
		for (int f = 0; f < frames; f++)
		{
			if (!paused) L.Frame(dt, tempo, rest);
			Input i; i.world = &L.w; i.dt = dt; i.tempo = tempo; i.paused = paused;
			i.camera = float3(nest.x, nest.y, g.origin.z - dist);
			const auto a = std::chrono::steady_clock::now();
			r.Update(i, false, o);
			e.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / frames;
			e.shots += (int)o.shots.size();
			for (const Play& p : o.shots) e.gain = std::max(e.gain, p.gain);
			for (int k = 0; k < LoopCount; k++) e.loops[k] = std::max(e.loops[k], o.loop[k]);
		}
		return e;
	};
	const Result nah = run(2, 1, false, 20), fern = run(75, 1, false, 20), pause = run(2, 1, true, 5), raffer = run(2, 100, false, 6);
	ok("nah: Krabbeln oder Gewimmel zu hören", nah.loops[Krabbeln] + nah.loops[Gewimmel] > 0.1f, nah.loops[Krabbeln] + nah.loops[Gewimmel]);
	ok("fern: Ameisen kaum zu hören", fern.loops[Krabbeln] + fern.loops[Gewimmel] < 0.08f, fern.loops[Krabbeln] + fern.loops[Gewimmel]);
	ok("nah: Graben und Körner zu hören", nah.shots > 5, (float)nah.shots);
	ok("fern: Einzelklänge viel leiser als nah", fern.gain < 0.35f * nah.gain, fern.gain);
	ok("Pause: keine Ameisen", pause.shots == 0 && pause.loops[Krabbeln] + pause.loops[Gewimmel] == 0.0f, (float)pause.shots);
	ok("100fach: höchstens 9 Einzelklänge je Sekunde", raffer.shots <= 6 * 9 + 3, raffer.shots / 6.0f);
	ok("Zimmer immer zu hören", pause.loops[Zimmer] > 0.05f, pause.loops[Zimmer]);

	// Musik: über eine Stunde kein Stück zweimal hintereinander, dazwischen Stille
	{
		Regie r(1); Out o; Input i; i.world = &L.w; i.paused = true; i.dt = 0.1f;
		float end = -1, last = 0; int prev = -1, count = 0; bool twice = false; float gap = 1e9f;
		for (float t = 0; t < 3600; t += i.dt)
		{
			r.Update(i, t < end, o);
			if (o.startMusic < 0) continue;
			twice |= o.startMusic == prev;
			if (count++) gap = std::min(gap, t - last);
			prev = o.startMusic; end = last = t + 120;
		}
		ok("Musik: Stücke in einer Stunde", count > 10 && count < 20, (float)count);
		ok("Musik: nie zweimal dasselbe hintereinander", !twice, twice);
		ok("Musik: Stille dazwischen (s)", gap > 60, gap);
		i.stage = Stage::Film; i.world = nullptr;
		r.Update(i, true, o);
		ok("Film beginnt mit seiner Musik", o.startMusic == Hochzeitsflug, (float)o.startMusic);
		i.stage = Stage::Tube; r.Update(i, true, o);
		ok("nach dem Film klingt die Musik aus", o.stopMusic > 0, o.stopMusic);
	}
	// raum, winter, vorspulen und endlos haben nur das Tippen des Knopfs
	for (const char* a : { "zucker", "insekt", "wasser", "befeuchten", "heizen", "stoeren", "abfall", "laeuse", "licht", "anstecken", "tippen" })
	{
		std::vector<Play> p; Regie::Keeper(a, 1, p);
		if (p.empty()) ok(a, false, 0);
	}
	Lab Big(2000);
	{
		Regie r(1); Out o; Input i; i.world = &Big.w; i.dt = 0.016f; i.camera = float3(0, g.origin.y + 10, g.origin.z - 3);
		const auto a = std::chrono::steady_clock::now();
		for (int f = 0; f < 200; f++) r.Update(i, false, o);
		const float ms = (float)std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 200.0f;
		ok("Rechenzeit je Bild mit 2000 Ameisen (ms)", ms < 0.3f, ms);
	}
	std::printf("%s, %.0f s\n", fails ? "NICHT in Ordnung" : "alles ok", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
	return fails ? 1 : 0;
}

int main(int argc, char** argv)
{
	if (argc > 1 && !std::strcmp(argv[1], "probe")) return Probe(argc > 2 ? std::atoi(argv[2]) : 300);
	if (argc > 1 && !std::strcmp(argv[1], "pruefen")) return Check();
	std::fprintf(stderr, "tonlab probe [AMEISEN] | pruefen\n");
	return 2;
}
