// Prüft den Ablauf der Hinweise beim ersten Spielen (AntHintFlow.h) ohne Unreal. Aufruf im Repo-Ordner:
//   g++ -std=c++20 -Wall -Wextra -Wshadow -Werror -I Unreal/AntsEverywhere/Source/AntsEverywhere/Public Tools/HilfeLab/pruefen.cpp -o /tmp/hilfe && /tmp/hilfe
#include "AntHintFlow.h"
#include <cstdio>
using namespace AntHints;

static int Bad = 0;
static void Check(bool bOk, const char* What)
{
	std::printf("%s  %s\n", bOk ? "ok    " : "FEHLER", What);
	Bad += !bOk;
}

/// Sekunden laufen lassen; gibt zurück, wie oft gespeichert würde.
static int Run(Flow& F, const FView& V, float Seconds, bool bFree = true)
{
	int Saves = 0;
	for (int i = 0; i < (int)(Seconds * 60.f + 0.5f); i++) Saves += F.Tick(1.f / 60.f, V, bFree);
	return Saves;
}

int main()
{
	FView V;
	V.Distance = 45.f;
	{
		Flow F;
		Run(F, V, 60.f, false);
		Check(F.Current() < 0, "unter dem Startmenü kommt nichts");
		Run(F, V, 3.f);
		Check(F.Current() < 0, "erst etwas Ruhe");
		Run(F, V, 2.f);
		Check(F.Current() == Look, "dann der erste Hinweis");
		FView W = V;
		W.Yaw += 40.f;
		Run(F, W, 3.f);
		Check(F.Current() == Look, "nur gedreht: bleibt stehen");
		W.Distance = 20.f;
		Run(F, W, 1.f);
		Check(F.Current() == Look, "erledigt: bleibt kurz stehen");
		Check(Run(F, W, 1.f) == 1 && F.Current() < 0 && F.Seen == 1u, "geht dann weg und wird einmal gespeichert");
		W.bXRay = true;
		Run(F, W, 10.f);
		Check(F.Current() == Time, "Röntgen schon selbst gefunden: dieser Hinweis entfällt");
		Check(F.Dismiss() && F.Current() < 0 && !F.Dismiss(), "wegklicken geht, zweimal schadet nicht");
		F.Did(Feed);
		F.Did(Keys);
		Run(F, W, 100.f);
		Check(F.Current() < 0 && F.AllSeen(), "alles bekannt: Schluss");
		F.Again();
		Run(F, W, 5.f);
		Check(F.Current() == Look, "von vorn");
	}
	{
		Flow F;
		int Order[Num] = {}, N = 0, Before = -1;
		for (int i = 0; i < 60 * 60 * 6; i++)
		{
			F.Tick(1.f / 60.f, V, true);
			if (F.Current() >= 0 && F.Current() != Before && N < Num) Order[N++] = F.Current();
			Before = F.Current();
		}
		bool bOrder = N == Num;
		for (int i = 0; i < N; i++) bOrder &= Order[i] == i;
		Check(bOrder && F.AllSeen() && F.Current() < 0, "ohne jede Bedienung: alle nacheinander, jeder geht von selbst");
	}
	{
		Flow F;
		F.Tick(0.016f, V, true);
		FView W = V;
		W.Yaw += 180.f;
		W.Distance = 10.f;
		F.Rebase();
		Run(F, W, 5.f);
		Check(F.Current() == Look, "Kamera vom Spiel versetzt: zählt nicht als Bedienung");
		F.SetOn(false);
		Run(F, W, 100.f);
		Check(F.Current() < 0 && F.Seen == 0u, "abgeschaltet: nichts mehr");
		F.SetOn(true);
		for (int i = 0; i < 3; i++) F.Tick(5.f, W, true);
		Check(F.Current() < 0, "Ruckler überspringen die Ruhe nicht");
	}
	return Bad ? 1 : 0;
}
