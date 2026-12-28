#include "AntPlayerController.h"
#include "AntCameraPawn.h"
#include "AntRideCam.h"
#include "AntLang.h"
#include "AntTerrarium.h"
#include "AntSound.h"
#include "AntHabitatComponent.h"
#include "AntIntro.h"
#include "Intro/AntIntroHud.h"
#include "AntBench.h"
#include "AntUserSettings.h"
#include "Menu/AntHelp.h"
#include "Menu/AntSettingsMenu.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/Light.h"
#include "Components/LightComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

// ============================================================================ Bedienfeld (Slate)

class SAntHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAntHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAntPlayerController>, Owner)
	SLATE_END_ARGS()

	TWeakObjectPtr<AAntPlayerController> PC;

	AAntTerrarium* T() const { return PC.IsValid() ? PC->Terrarium() : nullptr; }
	AAntCameraPawn* C() const { return PC.IsValid() ? PC->Cam() : nullptr; }

	static FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	TSharedRef<SWidget> Title(const FAntText& S)
	{
		return SNew(SBox).Padding(FMargin(0, 8, 0, 2))[SNew(STextBlock).Text_Lambda([S] { return S.Get(); }).Font(Font(12, true))];
	}

	TSharedRef<SWidget> Label(TFunction<FString()> F, int32 Size = 9)
	{
		return SNew(STextBlock).Text_Lambda([F] { return FText::FromString(F()); }).Font(Font(Size)).AutoWrapText(true);
	}

	TSharedRef<SWidget> Button(const FAntText& S, TFunction<void()> F, TFunction<bool()> Active = nullptr)
	{
		return SNew(SBox).Padding(FMargin(0, 0, 3, 3))
		[
			SNew(SButton)
			.IsFocusable(false) // sonst drückt die Leertaste nach einem Klick den Knopf statt anzuhalten
			.ButtonColorAndOpacity_Lambda([Active] { return (Active && Active()) ? FLinearColor(0.2f, 0.5f, 1.f) : FLinearColor(0.35f, 0.35f, 0.35f); })
			.OnClicked_Lambda([F] { UAntSound::Click(); F(); return FReply::Handled(); })
			[SNew(STextBlock).Text_Lambda([S] { return S.Get(); }).Font(Font(9))]
		];
	}

	/// Knopf für einen Eingriff des Halters (UAntHabitatComponent::Keeper); Ergebnis unten im Bedienfeld.
	TSharedRef<SWidget> Keep(const FAntText& S, const FString& Action, float Value = 0.f)
	{
		return Button(S, [this, Action, Value] {
			if (!T()) return;
			FString Msg;
			if (T()->KeeperAction(Action, Value, Msg) && Action == TEXT("insekt")) PC->Hints.Did(AntHints::Feed);
			PC->LastAction = Msg;
		});
	}

	TSharedRef<SWidget> Check(const FAntText& S, TFunction<bool()> Get, TFunction<void(bool)> Set)
	{
		return SNew(SCheckBox)
			.IsFocusable(false)
			.IsChecked_Lambda([Get] { return Get() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Set](ECheckBoxState St) { Set(St == ECheckBoxState::Checked); })
			[SNew(STextBlock).Text_Lambda([S] { return S.Get(); }).Font(Font(9)).AutoWrapText(true)];
	}

	void Construct(const FArguments& Args)
	{
		PC = Args._Owner;
		TSharedRef<SHorizontalBox> Speeds = SNew(SHorizontalBox);
		Speeds->AddSlot().AutoWidth()[Button(AE_TEXT("Pause", "Pause"), [this] { if (T()) T()->bPaused = !T()->bPaused; }, [this] { return T() && T()->bPaused; })];
		for (int32 i = 0; i < AAntPlayerController::NumSpeeds; i++)
		{
			FString L = FString::Printf(TEXT("%g×"), AAntPlayerController::SpeedValue(i));
			Speeds->AddSlot().AutoWidth()[Button(L, [this, i] { PC->SetSpeed(i); }, [this, i] { return T() && !T()->bPaused && FMath::IsNearlyEqual(T()->TimeScale, AAntPlayerController::SpeedValue(i)); })];
		}
		TSharedRef<SHorizontalBox> Sides = SNew(SHorizontalBox);
		for (int32 s = 0; s < 5; s++)
			Sides->AddSlot().AutoWidth()[Button(FAntText(FString::Printf(TEXT("%d %s"), s + 1, *AAntCameraPawn::SideName(s).De.ToString()), FString::Printf(TEXT("%d %s"), s + 1, *AAntCameraPawn::SideName(s).En.ToString())), [this, s] { PC->ViewSide(s); }, [this, s] { return C() && C()->Side() == s; })];

		ChildSlot
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(10)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
			.Padding(10)
			[
				SNew(SBox).WidthOverride(430)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Button(AE_TEXT("Bedienfeld ein-/ausklappen (Tab)", "Show/hide panel (Tab)"), [this] { PC->bCollapsed = !PC->bCollapsed; })]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Einstellungen (O)", "Settings (O)"), [this] { PC->bShowSettings = true; })]
						+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Hilfe (H)", "Help (H)"), [this] { PC->bShowHelp = true; })]
					]
					+ SVerticalBox::Slot().FillHeight(1.f) // höchstens bis zum Bildrand, der Rest scrollt
					[
						SNew(SBox).Visibility_Lambda([this] { return PC.IsValid() && PC->bCollapsed ? EVisibility::Collapsed : EVisibility::Visible; })
						[
							SNew(SScrollBox)
							+ SScrollBox::Slot()[Title(AE_TEXT("Kolonie", "Colony"))]
							+ SScrollBox::Slot()[Label([this] { return T() ? T()->StatusText() : FString(); })]
							+ SScrollBox::Slot()[Label([this] { return PC.IsValid() ? FString::Printf(TEXT("FPS: %.0f"), PC->Fps) : FString(); })]
							+ SScrollBox::Slot()[Label([this] { return T() ? T()->ColonyText() : FString(); }, 8)]

							+ SScrollBox::Slot()[Title(AE_TEXT("Zeit", "Time"))]
							+ SScrollBox::Slot()[Speeds]

							+ SScrollBox::Slot()[Title(AE_TEXT("Ansicht", "View"))]
							+ SScrollBox::Slot()[Sides]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Frei fliegen (F)", "Fly freely (F)"), [this] { PC->FlyCamera(); }, [this] { return C() && C()->Mode() == EAntCamMode::Fly; })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Königin (K)", "Queen (K)"), [this] { PC->RideAnt(true); }, [this] { return T() && T()->IsRidingQueen(); })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Zufällige Ameise (J)", "Random ant (J)"), [this] { PC->RideAnt(false); }, [this] { return T() && T()->IsRiding() && !T()->IsRidingQueen() && !T()->IsWatching(); })]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Königin zuschauen (L)", "Watch the queen (L)"), [this] { PC->WatchCare(1); }, [this] { return T() && T()->Watched() == 1; })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Brutpflege zuschauen (B)", "Watch the brood care (B)"), [this] { PC->WatchCare(2); }, [this] { return T() && T()->Watched() == 2; })]
							]
							+ SScrollBox::Slot()[Check(AE_TEXT("Duftspuren zeigen (P): blau = Weg, orange = Grabstelle, grün = Futterspur", "Show scent trails (P): blue = path, orange = dig site, green = food trail"),
								[this] { return T() && T()->bShowPheromones; }, [this](bool b) { if (T()) T()->bShowPheromones = b; })]
							+ SScrollBox::Slot()[Check(AE_TEXT("Röntgen (X): nur Gänge und Kammern, Erde ausgeblendet", "X-ray (X): tunnels and chambers only, soil hidden"),
								[this] { return T() && T()->bXRay; }, [this](bool b) { if (T()) T()->bXRay = b; })]
							+ SScrollBox::Slot()[Check(AE_TEXT("Nestlicht (N): öffnet die Erde bis in die Kammern und beleuchtet sie", "Nest light (N): opens the soil into the chambers and lights them"),
								[this] { return T() && T()->bNestLight; }, [this](bool b) { if (T()) { T()->bNestLight = b; T()->bXRay = false; } })]
							+ SScrollBox::Slot()[Check(AE_TEXT("Schatten", "Shadows"),
								[this] { return PC.IsValid() && PC->bShadows; }, [this](bool b) { if (PC.IsValid()) PC->SetShadows(b); })]
							+ SScrollBox::Slot()[Check(AE_TEXT("Makro-Unschärfe (nah dran, scharf ist die Ameise in der Bildmitte)", "Macro blur (up close, the ant in the center is in focus)"),
								[this] { return C() && C()->bDepthOfField; }, [this](bool b) { if (C()) C()->bDepthOfField = b; })]
							+ SScrollBox::Slot()[Check(AE_TEXT("Realistischer Sand (aus = einfarbig, zeigt die Form deutlicher)", "Realistic sand (off = plain color, shows the shape more clearly)"),
								[this] { return T() && T()->bRealisticSand; }, [this](bool b) { if (T()) T()->bRealisticSand = b; })]
							+ SScrollBox::Slot()[Label([this] {
								if (!T()) return FString();
								return T()->CutSide == 4 ? AE_FMT("Schnitt von oben: %d mm", "Cut from above: %d mm", T()->CutDepth)
								                         : AE_FMT("Schnitt von der Kameraseite: %d mm", "Cut from the camera side: %d mm", T()->CutDepth);
							})]
							+ SScrollBox::Slot()
							[
								SNew(SSlider)
								.Value_Lambda([this] { return T() ? T()->CutDepth / 150.f : 0.f; })
								.OnValueChanged_Lambda([this](float V) { if (T()) T()->CutDepth = FMath::RoundToInt(V * 150.f); })
							]

							+ SScrollBox::Slot()[Title(AE_TEXT("Umgebung", "Environment"))]
							+ SScrollBox::Slot()[Label([this] { return T() && T()->GetHabitat() ? T()->GetHabitat()->HabitatText() : FString(); }, 8)]
							+ SScrollBox::Slot()[Check(AE_TEXT("Tag und Nacht (Lampe folgt der Tageszeit)", "Day and night (lamp follows the time of day)"),
								[this] { return T() && T()->GetHabitat() && T()->GetHabitat()->bDayNight; },
								[this](bool b) { if (T() && T()->GetHabitat()) T()->GetHabitat()->bDayNight = b; })]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Honigtropfen geben", "Give honey drop"), TEXT("zucker"))]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Wasser auffüllen", "Refill water"), TEXT("wasser"))]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Befeuchten", "Moisten"), TEXT("befeuchten"))]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Fruchtfliege", "Fruit fly"), TEXT("insekt"), 0.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Mehlwurm-Stück", "Mealworm piece"), TEXT("insekt"), 1.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Kleine Grille", "Small cricket"), TEXT("insekt"), 2.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Blattläuse", "Aphids"), TEXT("laeuse"), 1.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Marienkäfer", "Ladybug"), TEXT("marienkaefer"), 1.f)]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Wärme 25 °C", "Heat 25 °C"), TEXT("heizen"), 25.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("28 °C"), TEXT("heizen"), 28.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("30 °C"), TEXT("heizen"), 30.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Heizen aus", "Heating off"), TEXT("heizen"), 0.f)]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Raum 22 °C", "Room 22 °C"), TEXT("raum"), 22.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("24,5 °C", "24.5 °C"), TEXT("raum"), 24.5f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Licht Auto", "Light auto"), TEXT("licht"), 0.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("An", "On"), TEXT("licht"), 1.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Aus", "Off"), TEXT("licht"), 2.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Rot", "Red"), TEXT("licht"), 3.f)]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Stören (Klopfen)", "Disturb (knock)"), TEXT("stoeren"))]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Winterruhe geben", "Start hibernation"), TEXT("winter"), 90.f)]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Winter beenden", "End winter"), TEXT("winter"), 0.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Abfall entfernen", "Remove waste"), TEXT("abfall"))]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Vorräte endlos", "Endless supplies"), TEXT("endlos"), 1.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("Vorräte können ausgehen", "Supplies can run out"), TEXT("endlos"), 0.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(AE_TEXT("30 Tage vorspulen", "Skip 30 days"), TEXT("vorspulen"), 30.f)]
							]

							+ SScrollBox::Slot()[Title(AE_TEXT("Zweites Terrarium", "Second terrarium"))]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Anstecken (Schlauch)", "Connect (tube)"), [this] { PC->AttachTerrarium(); }, [this] { return T() && T()->IsConnected(); })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Erstes", "First"), [this] { PC->ViewTerrarium(0); }, [this] { return PC.IsValid() && PC->ShownTerrarium == 0; })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Zweites", "Second"), [this] { PC->ViewTerrarium(1); }, [this] { return PC.IsValid() && PC->ShownTerrarium == 1; })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Beide", "Both"), [this] { PC->ViewTerrarium(2); }, [this] { return PC.IsValid() && PC->ShownTerrarium == 2; })]
							]
							+ SScrollBox::Slot()[Label([this] {
								if (!T()) return FString();
								return T()->IsConnected() ? FString(AE_STR("Dieselbe Kolonie in beiden Terrarien. T wechselt die Ansicht. Ein Neustart steckt es wieder ab.", "The same colony lives in both terrariums. T switches the view. A restart disconnects it again."))
								                          : FString(AE_STR("Steckt rechts ein zweites Terrarium an. Deine Ameisen laufen durch den Schlauch und breiten sich aus.", "Connects a second terrarium on the right. Your ants walk through the tube and spread out."));
							}, 8)]

							+ SScrollBox::Slot()[Title(AE_TEXT("Boden", "Soil"))]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Gießen (Mitte)", "Water (center)"), [this] { if (T()) { T()->WaterCenter(); PC->LastAction = AE_STR("Gegossen.", "Watered."); } })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Austrocknen", "Dry out"), [this] { if (T()) { T()->DryOut(); PC->LastAction = AE_STR("Boden ausgetrocknet: Gänge können einstürzen.", "Soil dried out: tunnels may collapse."); } })]
							]
							+ SScrollBox::Slot()[Label([] { return FString(AE_STR("Shift + Linksklick auf die Erde: dort gießen", "Shift + left click on the soil: water that spot")); }, 8)]

							+ SScrollBox::Slot()[Title(AE_TEXT("Spielstand", "Saved game"))]
							+ SScrollBox::Slot()[Button(AE_TEXT("Jetzt speichern", "Save now"), [this] { if (T()) T()->RequestSave(); })]
							+ SScrollBox::Slot()[Label([this] { return T() ? T()->SaveText() : FString(); })]

							+ SScrollBox::Slot()[Title(AE_TEXT("Neustart", "Restart"))]
							+ SScrollBox::Slot()[Label([this] {
								if (!T()) return FString();
								return T()->bColonyGrows ? AE_FMT("Koloniegröße (Ziel): %d", "Colony size (target): %d", PC->AntCountSetting)
								                         : AE_FMT("Anzahl Ameisen: %d", "Number of ants: %d", PC->AntCountSetting);
							})]
							+ SScrollBox::Slot()
							[
								SNew(SSlider)
								.Value_Lambda([this] { return PC.IsValid() ? (PC->AntCountSetting - 10) / 9990.f : 0.f; })
								.OnValueChanged_Lambda([this](float V) { PC->AntCountSetting = FMath::RoundToInt((10.f + V * 9990.f) / 10.f) * 10; })
							]
							+ SScrollBox::Slot()[Check(AE_TEXT("Kolonie wächst (Königin legt Eier, Arbeiterinnen schlüpfen nach)", "Colony grows (the queen lays eggs, new workers emerge)"),
								[this] { return T() && T()->bColonyGrows; }, [this](bool b) { if (T()) T()->bColonyGrows = b; })]
							+ SScrollBox::Slot()[Check(AE_TEXT("Nest an zufälliger Stelle gründen (sonst vorne an der Scheibe)", "Found the nest in a random spot (otherwise at the front glass)"),
								[this] { return T() && T()->NestStart == EAntNestStart::Zufaellig; },
								[this](bool b) { if (T()) T()->NestStart = b ? EAntNestStart::Zufaellig : EAntNestStart::Vorne; })]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Eckiges Glas", "Square glass"), [this] { if (T()) T()->bRoundGlass = false; }, [this] { return T() && !T()->bRoundGlass; })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(AE_TEXT("Rundes Glas", "Round glass"), [this] { if (T()) T()->bRoundGlass = true; }, [this] { return T() && T()->bRoundGlass; })]
							]
							+ SScrollBox::Slot()[Label([] { return FString(AE_STR("Form gilt ab dem Neustart, beide haben gleich viel Platz.", "The shape applies after a restart. Both have the same amount of space.")); }, 8)]
							+ SScrollBox::Slot()[Button(AE_TEXT("Terrarium neu starten", "Restart terrarium"), [this] {
								if (!T()) return;
								T()->AntCount = PC->AntCountSetting;
								T()->NestNumber = 0;
								T()->bFoundingStart = false; // fertige kleine Kolonie; neu gründen geht über das Startmenü
								T()->Restart();
								PC->LastAction = AE_FMT("Neu gestartet mit %d Ameisen.", "Restarted with %d ants.", PC->AntCountSetting);
							})]
							+ SScrollBox::Slot()[Button(AE_TEXT("Startmenü und Beenden (Esc)", "Start menu and quit (Esc)"), [this] {
								if (!PC->Intro()) return;
								if (T()) { T()->NestNumber = 0; T()->AntCount = PC->AntCountSetting; }
								PC->Intro()->OpenMenu();
							})]
							+ SScrollBox::Slot()[Label([this] { return PC.IsValid() ? PC->LastAction : FString(); })]
						]
					]
				]
			]
		];
	}
};

// ============================================================================ Steuerung

AAntPlayerController::AAntPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
}

float AAntPlayerController::SpeedValue(int32 I)
{
	static const float V[NumSpeeds] = { 1.f, 10.f, 50.f, 100.f, 500.f };
	return V[FMath::Clamp(I, 0, NumSpeeds - 1)];
}

AAntTerrarium* AAntPlayerController::Terrarium() const
{
	for (TActorIterator<AAntTerrarium> It(GetWorld()); It; ++It) return *It;
	return nullptr;
}

AAntCameraPawn* AAntPlayerController::Cam() const { return Cast<AAntCameraPawn>(GetPawn()); }

void AAntPlayerController::SetSpeed(int32 I)
{
	if (AAntTerrarium* T = Terrarium())
	{
		T->TimeScale = SpeedValue(I);
		T->bPaused = false;
	}
}

void AAntPlayerController::ChangeSpeed(int32 D)
{
	const AAntTerrarium* T = Terrarium();
	if (!T || D == 0) return;
	int32 I = D > 0 ? 0 : NumSpeeds - 1;
	if (D > 0)
		while (I < NumSpeeds - 1 && SpeedValue(I) <= T->TimeScale) I++;
	else
		while (I > 0 && SpeedValue(I) >= T->TimeScale) I--;
	SetSpeed(I);
}

void AAntPlayerController::SetShadows(bool bOn)
{
	bShadows = bOn;
	for (TActorIterator<ALight> It(GetWorld()); It; ++It)
		if (ULightComponent* L = It->GetLightComponent())
			L->SetCastShadows(bOn);
}

void AAntPlayerController::FlyCamera()
{
	AAntCameraPawn* C = Cam();
	if (!C) return;
	if (C->Mode() == EAntCamMode::Fly) { LeaveCloseCamera(); return; }
	if (AAntTerrarium* T = Terrarium()) T->StopRide();
	FlyVelocity = FVector::ZeroVector;
	C->SetMode(EAntCamMode::Fly);
	LastAction = AE_STR("Freier Flug: W A S D, hoch E, runter Q, umsehen mit gedrückter Maustaste, Tempo mit dem Mausrad, zurück mit Esc.",
		"Free flight: W A S D, up E, down Q, look around with a mouse button held, speed with the mouse wheel, back with Esc.");
}

void AAntPlayerController::RideAnt(bool bQueen)
{
	AAntTerrarium* T = Terrarium();
	AAntCameraPawn* C = Cam();
	if (!T || !C) return;
	if (bQueen && T->IsRidingQueen()) { LeaveCloseCamera(); return; }
	if (T->IsWatching()) T->RideBack = 0.f; // nach dem Zuschauen wieder aus ihrer Sicht
	if (!T->StartRide(bQueen))
	{
		LastAction = bQueen ? AE_STR("Gerade ist keine Königin da.", "There is no queen right now.") : AE_STR("Gerade ist keine Ameise da.", "There is no ant right now.");
		return;
	}
	T->bXRay = false;
	if (C->Mode() != EAntCamMode::Ride) SetSpeed(0); // im Zeitraffer springt sie nur noch
	C->SetMode(EAntCamMode::Ride);
	LastAction = AE_STR("Du läufst mit. Umsehen mit gedrückter Maustaste, mit dem Mausrad hinter die Ameise, J nimmt eine andere, zurück mit Esc.",
		"You are along for the ride. Look around with a mouse button held, use the mouse wheel to move behind the ant, J picks another one, back with Esc.");
}

void AAntPlayerController::WatchCare(int32 What)
{
	AAntTerrarium* T = Terrarium();
	AAntCameraPawn* C = Cam();
	if (!T || !C) return;
	if (T->Watched() == What) { LeaveCloseCamera(); return; } // noch einmal gedrückt: zurück
	if (!T->StartWatch(What))
	{
		LastAction = AE_STR("Gerade gibt es dort nichts zu sehen.", "There is nothing to see there right now.");
		return;
	}
	T->bXRay = false;
	if (T->RideBack < AntCam::WatchCam::MinDist) T->RideBack = 0.9f;
	if (C->Mode() != EAntCamMode::Ride) SetSpeed(0); // im Zeitraffer springen die Tiere nur noch
	C->SetMode(EAntCamMode::Ride);
	LastAction = AE_STR("Du schaust bei der Pflege zu. Näher und weiter mit dem Mausrad, zurück mit Esc.",
		"You are watching the nurses. Closer and farther with the mouse wheel, back with Esc.");
}

void AAntPlayerController::LeaveCloseCamera()
{
	if (AAntTerrarium* T = Terrarium()) T->StopRide();
	if (AAntCameraPawn* C = Cam()) C->SetMode(EAntCamMode::Orbit);
}

void AAntPlayerController::CloseCameraInput(float DeltaTime)
{
	AAntTerrarium* T = Terrarium();
	AAntCameraPawn* C = Cam();
	if (!T || !C) return;
	C->SetHeadLamp(T->bXRay ? 0.f : T->Inside * T->PhotoLamp());
	float DX = 0.f, DY = 0.f;
	GetInputMouseDelta(DX, DY);
	const bool bLook = IsInputKeyDown(EKeys::LeftMouseButton) || IsInputKeyDown(EKeys::RightMouseButton);
	const float Wheel = (WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f) - (WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f);
	if (C->Mode() == EAntCamMode::Ride)
	{
		if (bLook)
		{
			T->RideYaw = FMath::Clamp(T->RideYaw + DX * 3.f, -160.f, 160.f);
			T->RidePitch = FMath::Clamp(T->RidePitch + DY * 3.f, -60.f, 60.f);
		}
		else
		{
			// losgelassen: langsam wieder dorthin schauen, wo sie hinläuft
			T->RideYaw = FMath::FInterpTo(T->RideYaw, 0.f, DeltaTime, 1.5f);
			T->RidePitch = FMath::FInterpTo(T->RidePitch, 0.f, DeltaTime, 1.5f);
		}
		if (Wheel != 0.f)
		{
			const float Back = FMath::Clamp(T->RideBack - Wheel * 0.15f, 0.f, AntCam::MaxBack);
			T->RideBack = Back < 0.05f ? 0.f : Back;
		}
		return;
	}
	if (bLook)
	{
		C->FlyYaw = FRotator::NormalizeAxis(C->FlyYaw + DX * 3.f);
		C->FlyPitch = FMath::Clamp(C->FlyPitch + DY * 3.f, -85.f, 85.f);
	}
	if (Wheel != 0.f) C->FlySpeed = FMath::Clamp(C->FlySpeed * (Wheel > 0.f ? 1.25f : 0.8f), 0.3f, 12.f);
	const FRotationMatrix Look(FRotator(C->FlyPitch, C->FlyYaw, 0.f));
	auto Key = [this](const FKey& Plus, const FKey& Minus) { return (IsInputKeyDown(Plus) ? 1.f : 0.f) - (IsInputKeyDown(Minus) ? 1.f : 0.f); };
	const FVector Want = (Look.GetUnitAxis(EAxis::X) * Key(EKeys::W, EKeys::S) + Look.GetUnitAxis(EAxis::Y) * Key(EKeys::D, EKeys::A) + FVector::UpVector * Key(EKeys::E, EKeys::Q)).GetClampedToMaxSize(1.0);
	const bool bFast = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	// draußen sind die Wege lang, in den Gängen nur Millimeter
	const float Speed = C->FlySpeed * FMath::Lerp(5.f, 1.f, T->Inside) * (bFast ? 3.f : 1.f);
	FlyVelocity = FMath::Lerp(FlyVelocity, Want * Speed, 1.f - FMath::Exp(-7.f * DeltaTime));
	FVector To = T->FlyMove(C->GetActorLocation(), FlyVelocity * FMath::Min(DeltaTime, 0.1f));
	// nicht unter den Tisch und nicht weiter weg als die normale Kamera
	To.Z = FMath::Max(To.Z, (double)FMath::Min(T->TableTopWorldZ(), (float)T->GetActorLocation().Z) + 0.05);
	const FVector Mid = T->BlockCenter(ShownTerrarium);
	C->SetActorLocation(Mid + (To - Mid).GetClampedToMaxSize(C->MaxDistance));
}

void AAntPlayerController::ViewSide(int32 S)
{
	LeaveCloseCamera();
	if (AAntCameraPawn* C = Cam())
	{
		// Aus der Startansicht der Natur zuerst zurück auf das ganze Becken, sonst fehlte das Nest im Bild
		if (AAntTerrarium* T = Terrarium(); T && C->AtLandscape())
			C->FrameBlock(T->BlockCenter(ShownTerrarium), T->BlockSize(ShownTerrarium), (float)T->GetActorLocation().Z);
		if (S == 4) C->SnapToTop();
		else C->SnapToSide(S);
	}
}

void AAntPlayerController::ResetCamera()
{
	AAntTerrarium* T = Terrarium();
	AAntCameraPawn* C = Cam();
	if (!T || !C) return;
	LeaveCloseCamera();
	if (!T->IsConnected()) ShownTerrarium = 0;
	Hints.Rebase();
	const float BaseZ = (float)T->GetActorLocation().Z;
	const IConsoleVariable* Forced = IConsoleManager::Get().FindConsoleVariable(TEXT("ant.umgebung"));
	const UAntUserSettings* Settings = UAntUserSettings::Get();
	const bool bNature = Forced && Forced->GetInt() >= 0 ? Forced->GetInt() > 0 : Settings && Settings->IsNature();
	if (bNature) C->FrameLandscape(T->BlockCenter(ShownTerrarium), T->BlockSize(ShownTerrarium), BaseZ + T->GroundHeight());
	else C->FrameBlock(T->BlockCenter(ShownTerrarium), T->BlockSize(ShownTerrarium), BaseZ);
}

void AAntPlayerController::ViewTerrarium(int32 Which)
{
	const AAntTerrarium* T = Terrarium();
	if (Which != 0 && (!T || !T->IsConnected()))
	{
		LastAction = AE_STR("Erst das zweite Terrarium anstecken.", "Connect the second terrarium first.");
		return;
	}
	ShownTerrarium = FMath::Clamp(Which, 0, 2);
	ResetCamera();
}

void AAntPlayerController::AttachTerrarium()
{
	AAntTerrarium* T = Terrarium();
	if (!T) return;
	FString Msg;
	if (T->AttachTerrarium(Msg)) ViewTerrarium(2);
	LastAction = Msg;
}

// ---------------------------------------------------------------- Hinweise beim ersten Spielen

namespace
{
	const TCHAR* const HintSection = TEXT("AntsEverywhere"); // wie die Sprache (AntLang.cpp)
	const TCHAR* const HintOnKey = TEXT("Hinweise");
	const TCHAR* const HintSeenKey = TEXT("HinweiseGesehen");
}

void AAntPlayerController::LoadHints()
{
	bHintsAllowed = !FParse::Param(FCommandLine::Get(), TEXT("OhneMenue")); // Messungen, Bildschirmfotos
	if (!GConfig) return;
	int32 Seen = 0;
	GConfig->GetBool(HintSection, HintOnKey, Hints.bOn, GGameUserSettingsIni);
	if (GConfig->GetInt(HintSection, HintSeenKey, Seen, GGameUserSettingsIni)) Hints.Seen = (uint32)Seen;
}

void AAntPlayerController::SaveHints() const
{
	if (!GConfig) return;
	GConfig->SetBool(HintSection, HintOnKey, Hints.bOn, GGameUserSettingsIni);
	GConfig->SetInt(HintSection, HintSeenKey, (int32)Hints.Seen, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AAntPlayerController::DismissHint()
{
	if (Hints.Dismiss()) SaveHints();
}

void AAntPlayerController::SetHints(bool bOn)
{
	// wieder angeschaltet, obwohl alle schon dran waren: dann von vorn, sonst käme nichts mehr
	if (bOn && Hints.AllSeen()) Hints.Again();
	else Hints.SetOn(bOn);
	SaveHints();
}

void AAntPlayerController::RepeatHints()
{
	Hints.Again();
	SaveHints();
}

void AAntPlayerController::TickHints(float DeltaTime, bool bFree)
{
	const AAntTerrarium* T = Terrarium();
	const AAntCameraPawn* C = Cam();
	const UAntBenchSubsystem* Bench = GetWorld()->GetSubsystem<UAntBenchSubsystem>();
	bFree = bFree && bHintsAllowed && T && C && !(Bench && Bench->IsRunning());
	AntHints::FView V;
	if (bFree)
	{
		V.Yaw = C->Yaw;
		V.Pitch = C->Pitch;
		V.Distance = C->Distance;
		V.TimeScale = T->TimeScale;
		V.bXRay = T->bXRay;
	}
	if (Hints.Tick(DeltaTime, V, bFree)) SaveHints();
	bHintVisible = bFree && Hints.Current() >= 0;
}

void AAntPlayerController::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

FString AAntPlayerController::GameVersion()
{
	static const FString Version = []
	{
		FString V;
		if (GConfig) GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), V, GGameIni);
		return V;
	}();
	return Version;
}

void AAntPlayerController::SetLanguage(bool bEnglish)
{
	AntLang::SetEnglish(bEnglish);
	// fertige Meldungen stünden sonst noch in der alten Sprache da; alles andere wird laufend neu geschrieben
	LastAction.Empty();
	if (AAntTerrarium* T = Terrarium())
		if (UAntHabitatComponent* H = T->GetHabitat()) H->ClearLastKeeper();
}

void AAntPlayerController::BeginPlay()
{
	Super::BeginPlay();
	AntLang::Load(); // vor dem Bedienfeld
	LoadHints();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	if (UAntUserSettings* S = UAntUserSettings::Get()) S->ApplyAtStart(GetWorld());

	if (AAntTerrarium* T = Terrarium()) AntCountSetting = T->AntCount;
	ResetCamera();

	if (GEngine && GEngine->GameViewport)
	{
		Hud = SNew(SAntHud).Owner(this);
		GEngine->GameViewport->AddViewportWidgetContent(Hud.ToSharedRef(), 10);
		// Startmenü über dem laufenden Terrarium; -OhneMenue lässt es weg (Messungen, Bildschirmfotos)
		IntroActor = AAntIntro::Get(GetWorld());
		IntroHud = MakeAntIntroHud(this);
		GEngine->GameViewport->AddViewportWidgetContent(IntroHud.ToSharedRef(), 20);
		SettingsMenu = MakeAntSettingsMenu(this);
		GEngine->GameViewport->AddViewportWidgetContent(SettingsMenu.ToSharedRef(), 30);
		HelpMenu = MakeAntHelp(this);
		GEngine->GameViewport->AddViewportWidgetContent(HelpMenu.ToSharedRef(), 25);
		if (IntroActor.IsValid() && !FParse::Param(FCommandLine::Get(), TEXT("OhneMenue"))) IntroActor->OpenMenu();
	}
}

void AAntPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UAntUserSettings* S = UAntUserSettings::Get()) S->RestoreEditor();
	if (SettingsMenu.IsValid() && GEngine && GEngine->GameViewport)
		GEngine->GameViewport->RemoveViewportWidgetContent(SettingsMenu.ToSharedRef());
	SettingsMenu.Reset();
	if (HelpMenu.IsValid() && GEngine && GEngine->GameViewport)
		GEngine->GameViewport->RemoveViewportWidgetContent(HelpMenu.ToSharedRef());
	HelpMenu.Reset();
	if (Hud.IsValid() && GEngine && GEngine->GameViewport)
		GEngine->GameViewport->RemoveViewportWidgetContent(Hud.ToSharedRef());
	Hud.Reset();
	if (IntroHud.IsValid() && GEngine && GEngine->GameViewport)
		GEngine->GameViewport->RemoveViewportWidgetContent(IntroHud.ToSharedRef());
	IntroHud.Reset();
	Super::EndPlay(Reason);
}

void AAntPlayerController::LeaveIntro(UWorld* World)
{
	if (AAntIntro* I = AAntIntro::Get(World, false)) I->Close();
}

void AAntPlayerController::IntroInput(AAntIntro& I)
{
	float DX = 0.f, DY = 0.f;
	GetInputMouseDelta(DX, DY);
	switch (I.Phase())
	{
		case EAntIntroPhase::Loading:
		case EAntIntroPhase::Film:
			if (WasInputKeyJustPressed(EKeys::SpaceBar) || WasInputKeyJustPressed(EKeys::Enter) || bEscPressed) I.SkipFilm();
			break;
		case EAntIntroPhase::Tube:
			if (IsInputKeyDown(EKeys::LeftMouseButton) || IsInputKeyDown(EKeys::RightMouseButton)) I.Orbit(DX * 3.f, -DY * 3.f);
			if (WasInputKeyJustPressed(EKeys::MouseScrollUp)) I.Zoom(0.85f);
			if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) I.Zoom(1.f / 0.85f);
			if (WasInputKeyJustPressed(EKeys::SpaceBar)) I.DaysPerSecond = I.DaysPerSecond > 0.f ? 0.f : 1.f;
			break;
		case EAntIntroPhase::Menu:
			// Esc hat das Menü geöffnet, Esc schließt es auch wieder
			if (bEscPressed) I.BackToColony();
			break;
		default: break;
	}
}

void AAntPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	// Esc öffnet und schließt: zählt nur einmal je Druck, die Tastenwiederholung einer gehaltenen Taste nicht
	bEscPressed = !bEscHeld && WasInputKeyJustPressed(EKeys::Escape);
	bEscHeld = IsInputKeyDown(EKeys::Escape);
	AAntTerrarium* T = Terrarium();
	AAntCameraPawn* C = Cam();
	if (!C) return;
	if (T && ShownTerrarium != 0 && !T->IsConnected()) ResetCamera(); // nach einem Neustart steht nur noch das erste da
	if (T && SeenLoads != T->LoadCount) { SeenLoads = T->LoadCount; AntCountSetting = 0; } // Kolonie geladen: Regler und Kamera neu
	if (T && AntCountSetting == 0) { AntCountSetting = T->AntCount; ResetCamera(); }
	if (DeltaTime > 0.f) Fps = Fps <= 0.f ? 1.f / DeltaTime : FMath::Lerp(Fps, 1.f / DeltaTime, 0.05f);

	// Startmenü, Hochzeitsflug, Reagenzglas: eigene Bedienung, das Bedienfeld des Terrariums wartet
	AAntIntro* In = Intro();
	const bool bIntro = In && In->IsActive();
	// Strom sparen: Startmenü höchstens 60 Bilder, Fenster im Hintergrund 30 (im Zeitraffer 60, sonst käme er nicht nach)
	if (UAntUserSettings* S = UAntUserSettings::Get())
	{
		int32 Quiet = bIntro && In->Phase() == EAntIntroPhase::Menu ? 60 : 0;
#if UE_BUILD_SHIPPING // Testfassungen laufen für Messungen und Bilder oft ohne Fokus
		if (!FApp::HasFocus()) Quiet = T && !T->bPaused && T->TimeScale > 10.f ? 60 : 30;
#endif
		const UAntBenchSubsystem* Bench = GetWorld()->GetSubsystem<UAntBenchSubsystem>();
		S->LimitFps(Bench && Bench->IsRunning() ? 0 : Quiet);
	}
	if (Hud.IsValid()) Hud->SetVisibility(bIntro ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible);
	// Einstellungen: O öffnet und schließt, nur nicht mitten im Film; solange sie offen sind, ruht die übrige Bedienung
	const bool bFilm = bIntro && In->Phase() != EAntIntroPhase::Menu && In->Phase() != EAntIntroPhase::Tube;
	if (bFilm) bShowSettings = bShowHelp = false;
	else if (WasInputKeyJustPressed(EKeys::O)) bShowSettings = !bShowSettings;
	else if (WasInputKeyJustPressed(EKeys::H) && !bShowSettings) bShowHelp = !bShowHelp;
	else if (bEscPressed && (bShowSettings || bShowHelp))
	{
		bShowSettings = bShowHelp = false;
		bEscPressed = false; // schließt nur das Fenster, nicht auch noch das Startmenü dahinter
	}
	if (bShowSettings) bShowHelp = false; // nie beide übereinander
	if (bShowHelp) Hints.Did(AntHints::Keys);
	TickHints(DeltaTime, !bIntro && !bShowSettings && !bShowHelp);
	if (bShowSettings || bShowHelp)
	{
		bLeftWasDown = false;
		return;
	}
	if (bIntro)
	{
		IntroInput(*In);
		bLeftWasDown = false;
		return;
	}

	// Fliegen und Mitlaufen enden mit Esc, beim Messen und wenn keine Ameise mehr da ist
	const UAntBenchSubsystem* Measuring = GetWorld()->GetSubsystem<UAntBenchSubsystem>();
	if (C->Mode() != EAntCamMode::Orbit
		&& (bEscPressed || (Measuring && Measuring->IsRunning()) || (C->Mode() == EAntCamMode::Ride && (!T || !T->IsRiding()))))
	{
		LeaveCloseCamera();
		bEscPressed = false;
	}
	if (In && bEscPressed)
	{
		In->OpenMenu();
		bLeftWasDown = false;
		return;
	}

	// Schärfe auf die Ameise in der Bildmitte, sonst auf die Erde dort (im Röntgenbild der erste Gang), alle 4 Bilder
	if (T) T->bWantFocus = C->bDepthOfField;
	if (T && C->bDepthOfField && T->FocusAntDepth > 0.f) C->SetFocus(T->FocusAntDepth, T->FocusNear, T->FocusFar);
	else if (T && C->bDepthOfField && (FocusFrame++ & 3) == 0)
	{
		const FVector From = C->GetActorLocation(), Dir = C->GetActorForwardVector();
		FVector Hit;
		float Cm = T->RaycastSoil(From, Dir, Hit) ? (float)FVector::Dist(From, Hit) : 0.f;
		if (T->FocusRockDepth > 0.f && (Cm <= 0.f || T->FocusRockDepth < Cm)) Cm = T->FocusRockDepth;
		C->SetFocus(Cm < 0.3f ? 0.f : Cm); // streift die Kamera eine Kante, wäre sonst alles unscharf (PC-Lauf 4, 107)
	}

	// --- Tasten
	if (WasInputKeyJustPressed(EKeys::One) || WasInputKeyJustPressed(EKeys::NumPadOne)) ViewSide(0);
	if (WasInputKeyJustPressed(EKeys::Two) || WasInputKeyJustPressed(EKeys::NumPadTwo)) ViewSide(1);
	if (WasInputKeyJustPressed(EKeys::Three) || WasInputKeyJustPressed(EKeys::NumPadThree)) ViewSide(2);
	if (WasInputKeyJustPressed(EKeys::Four) || WasInputKeyJustPressed(EKeys::NumPadFour)) ViewSide(3);
	if (WasInputKeyJustPressed(EKeys::Five) || WasInputKeyJustPressed(EKeys::NumPadFive)) ViewSide(4);
	if (WasInputKeyJustPressed(EKeys::F)) FlyCamera();
	if (WasInputKeyJustPressed(EKeys::K)) RideAnt(true);
	if (WasInputKeyJustPressed(EKeys::J)) RideAnt(false);
	if (WasInputKeyJustPressed(EKeys::L)) WatchCare(1);
	if (WasInputKeyJustPressed(EKeys::B)) WatchCare(2);
	const bool bOrbit = C->Mode() == EAntCamMode::Orbit;
	if (bOrbit && WasInputKeyJustPressed(EKeys::Left)) C->SnapToSide((C->HorizontalSide() + 3) % 4);
	if (bOrbit && WasInputKeyJustPressed(EKeys::Right)) C->SnapToSide((C->HorizontalSide() + 1) % 4);
	if (bOrbit && WasInputKeyJustPressed(EKeys::Up)) C->Rotate(0.f, 10.f);
	if (bOrbit && WasInputKeyJustPressed(EKeys::Down)) C->Rotate(0.f, -10.f);
	if (WasInputKeyJustPressed(EKeys::R)) ResetCamera();
	if (WasInputKeyJustPressed(EKeys::T)) ViewTerrarium((ShownTerrarium + 1) % 3);
	if (WasInputKeyJustPressed(EKeys::Tab)) bCollapsed = !bCollapsed;
	if (WasInputKeyJustPressed(EKeys::Add) || WasInputKeyJustPressed(EKeys::Equals)) ChangeSpeed(+1);
	if (WasInputKeyJustPressed(EKeys::Subtract) || WasInputKeyJustPressed(EKeys::Hyphen)) ChangeSpeed(-1);
	if (T)
	{
		if (WasInputKeyJustPressed(EKeys::P)) T->bShowPheromones = !T->bShowPheromones;
		if (WasInputKeyJustPressed(EKeys::X) && !T->IsRiding()) T->bXRay = !T->bXRay;
		if (WasInputKeyJustPressed(EKeys::N)) { T->bNestLight = !T->bNestLight; T->bXRay = false; }
		if (WasInputKeyJustPressed(EKeys::SpaceBar)) T->bPaused = !T->bPaused;
		if (C->Mode() == EAntCamMode::Orbit) T->CutSide = C->Side(); // Schnitt immer von der Kameraseite
	}
	if (C->Mode() != EAntCamMode::Orbit)
	{
		CloseCameraInput(DeltaTime);
		bLeftWasDown = false;
		return;
	}

	// --- Maus: links ziehen = drehen, rechts ziehen = verschieben, Rad = Zoom, Shift+Klick = gießen
	float DX = 0.f, DY = 0.f;
	GetInputMouseDelta(DX, DY);
	const bool bLeft = IsInputKeyDown(EKeys::LeftMouseButton);
	const bool bRight = IsInputKeyDown(EKeys::RightMouseButton);
	const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	if (bLeft && !bShift)
	{
		C->Rotate(DX * 3.f, -DY * 3.f);
		DragTravel += FMath::Abs(DX) + FMath::Abs(DY);
	}
	if (bRight)
	{
		const FRotator R = C->GetActorRotation();
		const FVector Right = FRotationMatrix(R).GetUnitAxis(EAxis::Y), Up = FRotationMatrix(R).GetUnitAxis(EAxis::Z);
		C->Pan((-Right * DX - Up * DY) * C->Distance * 0.03f);
	}
	if (WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		// Heranzoomen zielt auf die Stelle unter dem Mauszeiger: so kommt man bis an die Scheibe eines Gangs
		FVector Origin, Dir, Hit;
		if (T && DeprojectMousePositionToWorld(Origin, Dir) && T->RaycastSoil(Origin, Dir, Hit))
		{
			const float Along = FVector::DotProduct(Hit - C->Target, Dir);
			C->Target = FMath::Lerp(C->Target, Hit - Dir * Along, 0.25f); // seitlich zum Punkt, Abstand regelt der Zoom
			C->Target = FMath::Lerp(C->Target, Hit, 0.12f);
		}
		C->Zoom(0.85f);
	}
	if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) C->Zoom(1.f / 0.85f);
	if (bLeft && !bLeftWasDown) DragTravel = 0.f;
	if (!bLeft && bLeftWasDown && bShift && T)
	{
		FVector Origin, Dir;
		if (DeprojectMousePositionToWorld(Origin, Dir))
			LastAction = T->WaterAtRay(Origin, Dir) ? AE_STR("Dort gegossen.", "Watered there.") : AE_STR("Keine Erde getroffen.", "No soil hit.");
	}
	bLeftWasDown = bLeft;
}
