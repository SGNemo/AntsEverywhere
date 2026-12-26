// Prüft das Makro-Objektiv (AntMacroLens.h) ohne Unreal. Aufruf im Repo-Ordner:
//   g++ -std=c++20 -Wall -Wextra -Wshadow -Werror -isystem SimCore/include -I Unreal/AntsEverywhere/Source/AntsEverywhere/Public Tools/MakroLab/pruefen.cpp -o /tmp/makro && /tmp/makro
#include "AntMacroLens.h"
#include <cstdio>
#include <vector>
using AntSim::float3;

static int Bad = 0;
static void Check(bool bOk, const char* What)
{
	std::printf("%s  %s\n", bOk ? "ok    " : "FEHLER", What);
	Bad += !bOk;
}

struct Body { float3 head, thorax, gaster; float scale = 1.f; int init = 1; };
static Body At(float X, float Z) { return { float3(X, 0, Z), float3(X, 0, Z), float3(X, 0, Z) }; }

int main()
{
	std::printf("Abstand  Sensor mm  Blende  | Unschärfe in Bildpunkten bei 1920 Breite: 2 mm davor, 2 mm, 5 mm, 20 mm dahinter\n");
	bool bRange = true, bMatch = true;
	for (float S : { 0.5f, 0.8f, 1.5f, 3.f, 5.f, 8.f, 12.f, 16.f, 25.f, 60.f })
	{
		const AntMacro::Lens L = AntMacro::For(S, 40.f, 1.f);
		const auto Px = [&](float D) { return 1920.f * AntMacro::BlurOf(L, 40.f, S + D); };
		std::printf("%5.1f cm  %8.2f  %6.1f  | %6.1f %6.1f %6.1f %6.1f\n", S, L.SensorMm, L.FStop, Px(-0.2f), Px(0.2f), Px(0.5f), Px(2.f));
		if (!L.bOn) continue;
		bRange &= L.SensorMm >= 0.1f && L.SensorMm <= 1000.f && L.SensorMm * 1.374f < S * 10.f;
		bMatch &= std::abs(AntMacro::BlurOf(L, 40.f, 1e6f) - AntMacro::BlurAt(S, 1.f)) < 1e-3f;
	}
	Check(bRange, "Brennweite bleibt immer kürzer als der Abstand, Sensor im erlaubten Bereich");
	Check(bMatch, "gewünschte Unschärfe kommt heraus");
	Check(!AntMacro::For(33.f, 40.f, 1.f).bOn, "Startansicht und ganzes Becken: aus");
	Check(!AntMacro::For(2.f, 40.f, 0.f).bOn, "Stärke 0: aus");
	Check(AntMacro::For(2.f, 40.f, 3.f).SensorMm * 1.374f < 20.f, "auch bei Stärke 3 gültig");

	std::vector<Body> B = { At(0.3f, 2.f), At(0.05f, 2.f), At(0.f, 5.f) };
	B[2].init = 0;
	const float3 Cam(0, 0, 0), Fwd(0, 0, 1);
	float Depth = 0.f;
	auto All = [](const float3&) { return true; };
	const auto Pick = [&](int Cur, auto Vis) { return AntMacro::PickAnt(B, (int)B.size(), Cam, Fwd, 0.364f, AntMacro::NoneCm, Cur, Vis, Depth); };
	Check(Pick(-1, All) == 1 && std::abs(Depth - 1.97f) < 1e-3f, "nächste an der Bildmitte, scharf auf ihrer Vorderseite");
	Check(Pick(0, All) == 0, "bisherige behält die Schärfe, solange sie nahe der Mitte ist");
	B[0] = At(0.6f, 2.f);
	Check(Pick(0, All) == 1, "läuft sie weg, übernimmt die nächste");
	Check(Pick(-1, [](const float3&) { return false; }) == -1, "hinter Erde: keine");
	Check(Pick(99, All) == 1, "Nummer nicht mehr vorhanden (neue Kolonie): kein Fehler");

	// Klumpen: drei Lagen übereinander, 2,6 cm vor der Kamera wie im PC-Test 26b
	const auto Tier = [](float X, float Z) { return Body{ float3(X, 0, Z - 0.05f), float3(X, 0, Z), float3(X, 0, Z + 0.05f) }; };
	std::printf("Klumpen   Schärfe  Bereich        | Bildpunkte bei 1920: vorn, hinten, 3 cm dahinter, Ferne\n");
	for (int Lagen : { 1, 2, 3 })
	{
		std::vector<Body> K;
		for (int I = 0; I < Lagen; I++) K.push_back(Tier(0.1f * (float)I, 2.6f + 0.15f * (float)I));
		K.push_back(Tier(0.f, 4.5f)); // tief darunter, gehört nicht dazu
		const int P = AntMacro::PickAnt(K, (int)K.size(), Cam, Fwd, 0.364f, AntMacro::NoneCm, -1, All, Depth);
		const AntMacro::Range R = AntMacro::SharpRange(K, (int)K.size(), Cam, Fwd, 0.364f, P, Depth, All);
		const AntMacro::Lens L = AntMacro::For(R.Focus(), 40.f, 1.f, R);
		const auto Px = [&](float D) { return 1920.f * AntMacro::BlurOf(L, 40.f, D); };
		std::printf("%d Lagen  %6.2f   %.2f bis %.2f  | %5.1f %5.1f %5.1f %5.1f\n", Lagen, R.Focus(), R.Near, R.Far, Px(R.Near), Px(R.Far), Px(R.Far + 3.f), Px(1e6f));
		Check(L.bOn && Px(R.Near) < 1.5f && Px(R.Far) < 1.5f, "ganze Tiere samt Beinen scharf");
		Check(R.Far < 3.2f && Px(1e6f) > 7.f, "Hintergrund bleibt weich, Tiere weit dahinter zählen nicht mit");
	}
	std::printf("%d Fehler\n", Bad);
	return Bad != 0;
}
