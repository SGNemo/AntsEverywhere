// tonlab probe [film] > ton.txt : Hörprobe, 70 s Terrarium (Tag, dann warme Nacht) oder der 66-s-Film (danach mischen.py ton.txt aus.wav)
// tonlab pruefen                : Prüfungen der Tonregie (Exit 1 = etwas stimmt nicht)
#include "Ton/Core/TonRegie.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
using namespace AntTon;

static int Probe(bool film)
{
	Regie r(1);
	Out o;
	float musicEnd = -1;
	const float dt = 1.0f / 30.0f;
	const struct { float at; const char* action; } hand[] = { { 14, "befeuchten" }, { 21, "wasser" }, { 27, "licht" }, { 60, "befeuchten" } };
	for (int f = 0; (float)f * dt < (film ? 66.0f : 70.0f); f++)
	{
		const float t = (float)f * dt;
		Input i;
		i.colony = true; i.dt = dt;
		i.dayPhase = t < 28 ? 0.25f : 0.75f;
		if (film) { i.stage = Stage::Film; i.filmTime = t; }
		r.Update(i, t < musicEnd, o);
		std::printf("B %.4f", t);
		for (float v : o.loop) std::printf(" %.4f", v);
		std::printf("\n");
		for (const auto& h : hand)
		{
			if (film || f != (int)(h.at / dt)) continue;
			std::vector<Play> list;
			Regie::Keeper(h.action, 1, list);
			for (const Play& p : list) std::printf("K %.4f %s %.4f %.4f\n", t, ShotNames[p.shot], p.gain, p.pitch);
		}
		if (o.startMusic >= 0) { std::printf("M %.4f %s\n", t, MusicNames[o.startMusic]); musicEnd = t + 120; }
	}
	return 0;
}

static int Check()
{
	int fails = 0;
	auto ok = [&](const char* name, bool good, float v) { if (!good) fails++; std::printf("%-62s %8.3f  %s\n", name, v, good ? "ok" : "DANEBEN"); };

	// Hintergrund nach 30 s
	auto after = [](float phase, float cold)
	{
		Regie r(1); Out o; Input i; i.colony = true; i.dayPhase = phase; i.cold = cold; i.dt = 0.1f;
		for (int f = 0; f < 300; f++) r.Update(i, true, o);
		return o;
	};
	const Out tag = after(0.25f, 0), nacht = after(0.75f, 0), kalt = after(0.75f, 1);
	ok("Zimmer immer zu hören", std::min({ tag.loop[Zimmer], nacht.loop[Zimmer], kalt.loop[Zimmer] }) > 0.05f, tag.loop[Zimmer]);
	ok("Tag: Wind, keine Grillen", tag.loop[Tag] > 0.2f && tag.loop[Nacht] == 0, tag.loop[Tag]);
	ok("warme Nacht: Grillen, kein Tag", nacht.loop[Nacht] > 0.2f && nacht.loop[Tag] == 0, nacht.loop[Nacht]);
	ok("kalte Nacht: keine Grillen", kalt.loop[Nacht] == 0, kalt.loop[Nacht]);

	// Musik: über eine Stunde kein Stück zweimal hintereinander, dazwischen Stille
	for (const float cold : { 0.0f, 1.0f })
		for (const float phase : { 0.25f, 0.75f })
		{
			Regie r(1); Out o; Input i; i.colony = true; i.dt = 0.1f; i.dayPhase = phase; i.cold = cold;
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
		}
	{
		Regie r(1); Out o; Input i; i.dt = 0.1f;
		r.Update(i, false, o);
		i.stage = Stage::Film; r.Update(i, true, o);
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
	std::printf("%s\n", fails ? "NICHT in Ordnung" : "alles ok");
	return fails ? 1 : 0;
}

int main(int argc, char** argv)
{
	if (argc > 1 && !std::strcmp(argv[1], "probe")) return Probe(argc > 2 && !std::strcmp(argv[2], "film"));
	if (argc > 1 && !std::strcmp(argv[1], "pruefen")) return Check();
	std::fprintf(stderr, "tonlab probe [film] | pruefen\n");
	return 2;
}
