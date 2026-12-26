// Konsolenbefehle für Agenten (Unreal MCP / Remote Control) und Tüftler: Werte drehen, ohne den Editor anzufassen.
// In der Konsole (Taste ^ im Spiel, oder Cmd-Zeile im Editor während Play) eingeben, z. B.
//   ant.set digChance 0.0002      Simulationswert setzen (Namen wie "antsim params"/SettingsTable), wirkt sofort
//   ant.get <name> | ant.list    Wert zeigen / alle Werte ins Log
//   ant.overrides                 alle gesetzten Werte zeigen     ant.reset   alle wieder auf Standard (mit Neustart)
//   ant.restart [nest]            neu starten (optional mit Nest-Nummer = Seed)
//   ant.speichern | ant.laden [name]   Kolonie speichern / laden (ohne Namen: zuletzt gespielte; Liste im Log)
//   ant.speed 100 | ant.pause | ant.view 0-4 | ant.xray | ant.pher | ant.status
//   ant.fleiss [anzahl]           Ameisen mit den meisten Sammelgängen (Nummer, Gänge, was sie tut) ins Log
//   ant.keeper zucker | insekt [0-3, 3 = tote Grille] | wasser | befeuchten | heizen 28 | raum 24 | stoeren | winter [tage] | abfall | laeuse | marienkaefer [1|0] | licht [auto|an|aus|rot] | endlos [1|0]   Eingriffe des Halters
//   ant.kamera nah [Abstand]      wie Mausrad: so nah (cm) an den Zielpunkt, z. B. an die Kammern
//   ant.kamera frei | koenigin | zufall [Abstand] | normal   im Nest fliegen, auf einer Ameise mitlaufen (AntRideCam.h)
//   ant.kamera pflege | brut [Abstand 0.35-1.5]   zuschauen, wie Ammen die Königin oder die Brut pflegen (steht still, sucht sich selbst freie Sicht)
//   ant.habitat                   Umgebung (Kolonietag, Uhrzeit, Temperatur, Vorräte) ins Log
//   ant.anstecken | ant.terrarium 1-3   zweites Terrarium mit Schlauch anstecken / Kamera auf 1, 2 oder beide (3)
//   ant.intro menue | film [sekunde] [halt] | glas [tage] | einsetzen | aus   Startmenü, Hochzeitsflug, Reagenzglas (AntIntro.cpp)
//   ant.daynight 0|1              Lampe nach Tageszeit an/aus (0 = Lampe immer an)
// Größen (soil.sizeX …, antCount), enabled-Schalter und Startwerte (nestStart …) wirken erst nach ant.restart.
#include "AntTerrarium.h"
#include "AntSave.h"
#include "AntSound.h"
#include "AntCameraPawn.h"
#include "AntPlayerController.h"
#include "AntHabitatComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogAnt, Log, All);

namespace
{
	AAntTerrarium* FindTerrarium(UWorld* W)
	{
		if (!W) return nullptr;
		for (TActorIterator<AAntTerrarium> It(W); It; ++It) return *It;
		UE_LOG(LogAnt, Warning, TEXT("Kein Terrarium: Befehle wirken nur, während das Spiel läuft (Play)."));
		return nullptr;
	}

	AAntPlayerController* FindPC(UWorld* W)
	{
		return W ? Cast<AAntPlayerController>(W->GetFirstPlayerController()) : nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs GAntCmdSet(
		TEXT("ant.set"), TEXT("ant.set <name> <wert>: Simulationswert setzen (bleibt bei Neustarts erhalten)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			if (Args.Num() < 2) { UE_LOG(LogAnt, Warning, TEXT("ant.set <name> <wert>")); return; }
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			FString Err;
			if (T->ApplySimSetting(Args[0], Args[1], Err)) { UE_LOG(LogAnt, Display, TEXT("ant.set %s = %s"), *Args[0], *Args[1]); }
			else { UE_LOG(LogAnt, Warning, TEXT("ant.set: %s"), *Err); }
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdGet(
		TEXT("ant.get"), TEXT("ant.get <name>: aktuellen Simulationswert zeigen"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T || Args.Num() < 1) return;
			FString V;
			if (T->GetSimSetting(Args[0], V)) { UE_LOG(LogAnt, Display, TEXT("%s = %s"), *Args[0], *V); }
			else { UE_LOG(LogAnt, Warning, TEXT("ant.get: %s"), *V); }
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdList(
		TEXT("ant.list"), TEXT("Alle Simulationswerte ins Log schreiben"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			if (AAntTerrarium* T = FindTerrarium(W)) { UE_LOG(LogAnt, Display, TEXT("\n%s"), *T->ListSimSettings()); }
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdOverrides(
		TEXT("ant.overrides"), TEXT("Zeigt alle mit ant.set gesetzten Werte"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			if (T->SimSettingOverrides().Num() == 0) { UE_LOG(LogAnt, Display, TEXT("keine (alles Standard)")); }
			for (const TPair<FString, FString>& KV : T->SimSettingOverrides()) { UE_LOG(LogAnt, Display, TEXT("%s = %s"), *KV.Key, *KV.Value); }
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdReset(
		TEXT("ant.reset"), TEXT("Alle mit ant.set gesetzten Werte verwerfen und neu starten"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			if (AAntTerrarium* T = FindTerrarium(W)) { T->ClearSimSettingOverrides(); T->Restart(); UE_LOG(LogAnt, Display, TEXT("Standardwerte, neu gestartet")); }
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdRestart(
		TEXT("ant.restart"), TEXT("ant.restart [nest-nummer]: Terrarium neu starten (gleiche Nummer = gleiches Nest)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			AAntPlayerController::LeaveIntro(W);
			T->bFoundingStart = false;
			T->NestNumber = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
			T->Restart();
			UE_LOG(LogAnt, Display, TEXT("neu gestartet, Nest-Nummer %u"), T->SeedUsed());
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdSave(
		TEXT("ant.speichern"), TEXT("Kolonie jetzt speichern (danach auch von selbst)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			T->RequestSave(); // Name und Ordner stehen im Log, sobald die Datei fertig ist
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdLoad(
		TEXT("ant.laden"), TEXT("ant.laden [name]: gespeicherte Kolonie laden, ohne Namen die zuletzt gespielte"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			const TArray<FAntSaveEntry> All = AntSave::List();
			for (const FAntSaveEntry& E : All) { UE_LOG(LogAnt, Display, TEXT("%s: %s"), *E.Id, *E.Label()); }
			if (Args.Num() < 1 && All.Num() == 0) { UE_LOG(LogAnt, Warning, TEXT("Keine Spielstände in %s"), *AntSave::Folder()); return; }
			AAntPlayerController::LeaveIntro(W);
			const FString Id = Args.Num() > 0 ? Args[0] : All[0].Id;
			const int32 Error = T->LoadColony(Id);
			UE_LOG(LogAnt, Display, TEXT("Laden %s: %s"), *Id, Error == 0 ? TEXT("gut") : *AntSave::ErrorText(Error));
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdSpeed(
		TEXT("ant.speed"), TEXT("ant.speed <faktor>: Zeitraffer (1 = Echtzeit)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T || Args.Num() < 1) return;
			T->TimeScale = FMath::Max(0.f, FCString::Atof(*Args[0]));
			T->bPaused = false;
			UE_LOG(LogAnt, Display, TEXT("Tempo %g×"), T->TimeScale);
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdMirror(
		TEXT("ant.spiegelung"), TEXT("ant.spiegelung <faktor>: Spiegelbild des Zimmers in den Scheiben (1 = normal, 0 = aus)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T || Args.Num() < 1) return;
			T->Mirror = FMath::Clamp(FCString::Atof(*Args[0]), 0.f, 5.f);
			T->SetRoomLight(T->RoomLight);
			UE_LOG(LogAnt, Display, TEXT("Spiegelung %.2f"), T->Mirror);
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdPause(
		TEXT("ant.pause"), TEXT("Pause an/aus"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			if (AAntTerrarium* T = FindTerrarium(W)) T->bPaused = !T->bPaused;
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdXRay(
		TEXT("ant.xray"), TEXT("Röntgen an/aus"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			if (AAntTerrarium* T = FindTerrarium(W)) T->bXRay = !T->bXRay;
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdNestLight(
		TEXT("ant.nestlicht"), TEXT("Nestlicht an/aus; mit Zahlen: ant.nestlicht <Helligkeit der Kammern> [Raumlicht 0..1]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			if (Args.Num() == 0) { T->bNestLight = !T->bNestLight; T->bXRay = false; return; }
			T->bNestLight = true;
			T->bXRay = false;
			T->NestGlow = FMath::Max(0.f, FCString::Atof(*Args[0]));
			if (Args.Num() > 1) T->NestRoomScale = FMath::Clamp(FCString::Atof(*Args[1]), 0.f, 1.f);
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdCamera(
		TEXT("ant.kamera"), TEXT("ant.kamera frei | koenigin | zufall | pflege | brut [Abstand in cm] | nah [Abstand in cm] | normal: fliegen, auf einer Ameise mitlaufen, heranfahren, zurück"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			AAntPlayerController* PC = FindPC(W);
			if (!T || !PC) return;
			AAntPlayerController::LeaveIntro(W);
			const FString What = Args.Num() > 0 ? Args[0] : FString(TEXT("normal"));
			PC->LeaveCloseCamera();
			if (What.StartsWith(TEXT("na")))
			{
				if (AAntCameraPawn* C = Cast<AAntCameraPawn>(PC->GetPawn()))
					C->Distance = FMath::Clamp(Args.Num() > 1 ? FCString::Atof(*Args[1]) : 2.f, C->MinDistance, C->MaxDistance);
				return;
			}
			if (Args.Num() > 1) T->RideBack = FMath::Clamp(FCString::Atof(*Args[1]), 0.f, 1.6f);
			if (What.StartsWith(TEXT("f"))) PC->FlyCamera();
			else if (What.StartsWith(TEXT("k"))) PC->RideAnt(true);
			else if (What.StartsWith(TEXT("z"))) PC->RideAnt(false);
			else if (What.StartsWith(TEXT("p"))) PC->WatchCare(1);
			else if (What.StartsWith(TEXT("b"))) PC->WatchCare(2);
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdPhoto(
		TEXT("ant.foto"), TEXT("ant.foto ameise | fuesse | koenigin | hals [Abstand in cm] [gleiche]: Prüfbild, hält an und stellt die Kamera frei an das Tier. Zurück: ant.kamera normal, ant.pause"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			AAntPlayerController::LeaveIntro(W);
			const FString What = Args.Num() > 0 ? Args[0] : FString(TEXT("ameise"));
			const int32 Kind = What.StartsWith(TEXT("h")) ? 3 : What.StartsWith(TEXT("k")) ? 2 : What.StartsWith(TEXT("f")) ? 1 : 0;
			if (!T->TakePhoto(Kind, Args.Num() > 1 ? FMath::Clamp(FCString::Atof(*Args[1]), 0.f, 40.f) : 0.f, Args.Num() > 0 && Args.Last().StartsWith(TEXT("g"))))
				UE_LOG(LogAnt, Display, TEXT("Foto: gerade ist kein passendes Tier da"));
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdPher(
		TEXT("ant.pher"), TEXT("Duftspuren an/aus"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			if (AAntTerrarium* T = FindTerrarium(W)) T->bShowPheromones = !T->bShowPheromones;
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdView(
		TEXT("ant.view"), TEXT("ant.view <0-4>: 0 vorne, 1 links, 2 hinten, 3 rechts, 4 oben"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntPlayerController::LeaveIntro(W);
			if (AAntPlayerController* PC = FindPC(W)) PC->ViewSide(Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 0, 4) : 0);
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdMacro(
		TEXT("ant.makro"), TEXT("ant.makro <0..3>: Stärke der Makro-Unschärfe (0 = aus, 1 = Vorgabe)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntPlayerController* PC = FindPC(W);
			AAntCameraPawn* Cam = PC ? Cast<AAntCameraPawn>(PC->GetPawn()) : nullptr;
			if (!Cam) return;
			if (Args.Num() > 0) { Cam->MacroStrength = FMath::Clamp(FCString::Atof(*Args[0]), 0.f, 3.f); Cam->bDepthOfField = Cam->MacroStrength > 0.f; }
			UE_LOG(LogAnt, Display, TEXT("Makro-Unschärfe %s, Stärke %.2f"), Cam->bDepthOfField ? TEXT("an") : TEXT("aus"), Cam->MacroStrength);
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdLanguage(
		TEXT("ant.sprache"), TEXT("ant.sprache <de|en>: Sprache der sichtbaren Texte, wird gemerkt"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntPlayerController* PC = FindPC(W);
			if (PC && Args.Num() > 0) PC->SetLanguage(Args[0].StartsWith(TEXT("en")));
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdAttach(
		TEXT("ant.anstecken"), TEXT("Zweites Terrarium mit dem Schlauch anstecken (bleibt bis zum Neustart)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			AAntPlayerController* PC = FindPC(W);
			if (!PC) return;
			AAntPlayerController::LeaveIntro(W);
			PC->AttachTerrarium();
			UE_LOG(LogAnt, Display, TEXT("%s"), *PC->LastAction);
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdShape(
		TEXT("ant.form"), TEXT("ant.form <rund|eckig>: Form des Glases, startet das Terrarium neu"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T || Args.Num() == 0) return;
			AAntPlayerController::LeaveIntro(W);
			T->bRoundGlass = Args[0].StartsWith(TEXT("r"));
			T->Restart();
			if (AAntPlayerController* PC = FindPC(W)) PC->ResetCamera();
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdShow(
		TEXT("ant.terrarium"), TEXT("ant.terrarium <1|2|3>: Kamera auf das erste, das zweite oder beide Terrarien"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntPlayerController::LeaveIntro(W);
			if (AAntPlayerController* PC = FindPC(W)) PC->ViewTerrarium(Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 1, 3) - 1 : 0);
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdSound(
		TEXT("ant.ton"), TEXT("ant.ton: was ist gerade zu hören; ant.ton gesamt|geraeusche|musik <0-100>; ant.ton <Klang>: einen Klang anhören (z. B. S_Graben_1, M_Erde)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld*) {
			UAntSound* Sound = UAntSound::Get();
			if (!Sound) return;
			if (Args.Num() == 1)
			{
				if (!Sound->PlayByName(Args[0])) { UE_LOG(LogAnt, Warning, TEXT("Klang %s gibt es nicht"), *Args[0]); }
				return;
			}
			if (Args.Num() > 1)
			{
				const float V = FCString::Atof(*Args[1]) / 100.f;
				if (Args[0].StartsWith(TEXT("ge")) && Args[0].Contains(TEXT("samt"))) UAntSound::SetVolume(EAntVolume::Gesamt, V);
				else if (Args[0].StartsWith(TEXT("ge"))) UAntSound::SetVolume(EAntVolume::Geraeusche, V);
				else if (Args[0].StartsWith(TEXT("mu"))) UAntSound::SetVolume(EAntVolume::Musik, V);
			}
			UE_LOG(LogAnt, Display, TEXT("\n%s"), *Sound->Status());
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdHelp(
		TEXT("ant.hilfe"), TEXT("ant.hilfe: Übersicht der Tasten auf/zu; ant.hilfe an|aus|neu: Hinweise beim Spielen anschalten, abschalten, von vorn zeigen"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntPlayerController* PC = FindPC(W);
			if (!PC) return;
			if (Args.Num() == 0) PC->bShowHelp = !PC->bShowHelp;
			else if (Args[0] == TEXT("neu")) PC->RepeatHints();
			else PC->SetHints(Args[0] == TEXT("an"));
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdStatus(
		TEXT("ant.status"), TEXT("Kennzahlen der Kolonie ins Log schreiben"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			UE_LOG(LogAnt, Display, TEXT("\n%s\n%s"), *T->StatusText(), *T->ColonyText());
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdFleiss(
		TEXT("ant.fleiss"), TEXT("ant.fleiss [anzahl]: Ameisen mit den meisten Sammelgängen ins Log (Nummer, Gänge, was sie gerade tut)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			UE_LOG(LogAnt, Display, TEXT("\n%s"), *T->ForagerText(Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 20));
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdKeeper(
		TEXT("ant.keeper"), TEXT("ant.keeper <eingriff> [wert]: Eingriff des Halters (ohne Angabe: Liste)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			if (Args.Num() == 0)
			{
				UE_LOG(LogAnt, Display, TEXT("\n%s"), *UAntHabitatComponent::KeeperHelp());
				return;
			}
			AAntTerrarium* T = FindTerrarium(W);
			if (!T) return;
			FString Msg;
			float V = Args.Num() > 1 ? FCString::Atof(*Args[1]) : UAntHabitatComponent::KeeperDefault(Args[0]);
			if (Args.Num() > 1 && Args[0].ToLower() == TEXT("licht"))
			{
				// Auch als Wort: "aus" ergäbe als Zahl 0, also Auto
				static const TCHAR* const Words[] = { TEXT("auto"), TEXT("an"), TEXT("aus"), TEXT("rot") };
				for (int32 i = 0; i < 4; i++)
				{
					if (Args[1].ToLower() == Words[i]) V = (float)i;
				}
			}
			if (T->KeeperAction(Args[0], V, Msg)) { UE_LOG(LogAnt, Display, TEXT("%s"), *Msg); }
			else { UE_LOG(LogAnt, Warning, TEXT("%s"), *Msg); }
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdHabitat(
		TEXT("ant.habitat"), TEXT("Umgebung ins Log: Kolonietag, Uhrzeit, Temperatur, Vorräte"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (T && T->GetHabitat()) { UE_LOG(LogAnt, Display, TEXT("\n%s"), *T->GetHabitat()->HabitatText()); }
		}));

	FAutoConsoleCommandWithWorldAndArgs GAntCmdDayNight(
		TEXT("ant.daynight"), TEXT("ant.daynight 0|1: Lampe folgt der Tageszeit (1) oder bleibt an (0)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W) {
			AAntTerrarium* T = FindTerrarium(W);
			if (!T || !T->GetHabitat()) return;
			T->GetHabitat()->bDayNight = Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !T->GetHabitat()->bDayNight;
			UE_LOG(LogAnt, Display, TEXT("Tag/Nacht %s"), T->GetHabitat()->bDayNight ? TEXT("an") : TEXT("aus"));
		}));
}
