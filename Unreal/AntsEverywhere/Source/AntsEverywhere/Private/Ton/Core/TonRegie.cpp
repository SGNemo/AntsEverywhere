#include "TonRegie.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace AntTon
{
	static float Saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }

	const char* const LoopNames[LoopCount] = { "S_Schleife_Zimmer", "S_Schleife_Tag", "S_Schleife_Nacht", "S_Schleife_Wiese", "S_Schleife_Koenigin" };
	const char* const ShotNames[ShotCount] = { "S_Wasserschale", "S_Giessen", "S_Klopfen", "S_Ablegen", "S_Schalter", "S_Anstecken", "S_Tippen", "S_Pinsel" };
	const char* const MusicNames[MusicCount] = { "M_Erde", "M_Sandkorn", "M_Nacht", "M_Hochzeitsflug", "M_Winter" };

	void Regie::Background(const Input& in, float* want)
	{
		if (in.stage == Stage::Film)
		{
			// Zeiten aus Private/Intro/Core/IntroFilm: Abflug 23,2, in der Luft 25 bis 38, am Boden 41, im Glas 54,5
			const float t = in.filmTime;
			want[Wiese] = t < 54.5f ? 0.9f : 0.9f - 0.6f * Saturate((t - 54.5f) / 3.0f);
			const float up = Saturate((t - 22.8f) / 0.6f), down = 1.0f - Saturate((t - 40.4f) / 0.6f);
			want[Koenigin] = 0.55f * std::min(up, down);
			return;
		}
		want[Zimmer] = 0.26f;
		if (!in.colony) return;
		const float day = Saturate(0.5f + 2.0f * std::sin(in.dayPhase * 6.2831853f));
		want[Tag] = 0.30f * day;
		want[Nacht] = 0.38f * (1.0f - day) * (1.0f - in.cold); // Grillen nur in warmen Nächten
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
		if (in.stage == Stage::Terrarium && in.colony)
		{
			if (in.cold > 0.75f && lastMusic != Winter) next = Winter;
			else if (in.dayPhase > 0.5f && lastMusic != MusikNacht) next = MusikNacht;
		}
		out.startMusic = lastMusic = next;
		out.musicFrom = 0.0f;
	}

	void Regie::Update(const Input& in, bool musicPlaying, Out& out)
	{
		out.startMusic = -1; out.musicFrom = out.stopMusic = 0.0f;
		float want[LoopCount] = {};
		Background(in, want);
		for (int i = 0; i < LoopCount; i++)
		{
			const bool slow = i != Koenigin;
			const float tau = slow ? 2.5f : want[i] > level[i] ? 0.12f : 0.35f;
			level[i] += (want[i] - level[i]) * (1.0f - std::exp(-in.dt / tau));
			out.loop[i] = level[i] < 0.0005f ? 0.0f : level[i];
		}
		Score(in, musicPlaying, out);
	}

	void Regie::Keeper(const char* action, float value, std::vector<Play>& out)
	{
		auto is = [action](const char* s) { return std::strcmp(action, s) == 0; };
		auto add = [&out](Shot s, float gain, float pitch = 1.0f) { Play p; p.shot = s; p.gain = gain; p.pitch = pitch; out.push_back(p); };
		if (is("wasser")) { if (value >= 0.0f) add(Wasserschale, 0.38f); else add(Ablegen, 0.4f, 0.8f); }
		else if (is("befeuchten") || is("giessen")) add(Giessen, 0.38f);
		else if (is("zucker")) { if (value >= 0.0f) add(Wasserschale, 0.26f, 0.86f); else add(Ablegen, 0.4f, 0.8f); } // dickflüssiger
		else if (is("insekt")) add(Ablegen, value >= 0.0f ? 0.45f : 0.35f, value >= 1.5f ? 0.85f : value >= 0.5f ? 0.95f : 1.2f);
		else if (is("licht") || is("heizen")) add(Schalter, 0.45f, is("heizen") ? 0.9f : 1.0f);
		else if (is("stoeren")) add(Klopfen, 0.8f);
		else if (is("abfall") || is("laeuse")) add(Pinsel, 0.45f, is("laeuse") ? 1.15f : 1.0f);
		else if (is("anstecken")) add(Anstecken, 0.7f);
		else if (is("tippen")) add(Tippen, 0.22f);
	}
}
