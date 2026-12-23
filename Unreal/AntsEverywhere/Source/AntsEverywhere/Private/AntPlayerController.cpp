#include "AntPlayerController.h"
#include "AntCameraPawn.h"
#include "AntTerrarium.h"
#include "AntHabitatComponent.h"
#include "AntIntro.h"
#include "Intro/AntIntroHud.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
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

	TSharedRef<SWidget> Title(const FString& S)
	{
		return SNew(SBox).Padding(FMargin(0, 8, 0, 2))[SNew(STextBlock).Text(FText::FromString(S)).Font(Font(12, true))];
	}

	TSharedRef<SWidget> Label(TFunction<FString()> F, int32 Size = 9)
	{
		return SNew(STextBlock).Text_Lambda([F] { return FText::FromString(F()); }).Font(Font(Size)).AutoWrapText(true);
	}

	TSharedRef<SWidget> Button(const FString& S, TFunction<void()> F, TFunction<bool()> Active = nullptr)
	{
		return SNew(SBox).Padding(FMargin(0, 0, 3, 3))
		[
			SNew(SButton)
			.ButtonColorAndOpacity_Lambda([Active] { return (Active && Active()) ? FLinearColor(0.2f, 0.5f, 1.f) : FLinearColor(0.35f, 0.35f, 0.35f); })
			.OnClicked_Lambda([F] { F(); return FReply::Handled(); })
			[SNew(STextBlock).Text(FText::FromString(S)).Font(Font(9))]
		];
	}

	/// Knopf für einen Eingriff des Halters (UAntHabitatComponent::Keeper); Ergebnis unten im Bedienfeld.
	TSharedRef<SWidget> Keep(const FString& S, const FString& Action, float Value = 0.f)
	{
		return Button(S, [this, Action, Value] {
			if (!T()) return;
			FString Msg;
			T()->KeeperAction(Action, Value, Msg);
			PC->LastAction = Msg;
		});
	}

	TSharedRef<SWidget> Check(const FString& S, TFunction<bool()> Get, TFunction<void(bool)> Set)
	{
		return SNew(SCheckBox)
			.IsChecked_Lambda([Get] { return Get() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Set](ECheckBoxState St) { Set(St == ECheckBoxState::Checked); })
			[SNew(STextBlock).Text(FText::FromString(S)).Font(Font(9)).AutoWrapText(true)];
	}

	void Construct(const FArguments& Args)
	{
		PC = Args._Owner;
		TSharedRef<SHorizontalBox> Speeds = SNew(SHorizontalBox);
		Speeds->AddSlot().AutoWidth()[Button(TEXT("Pause"), [this] { if (T()) T()->bPaused = !T()->bPaused; }, [this] { return T() && T()->bPaused; })];
		for (int32 i = 0; i < AAntPlayerController::NumSpeeds; i++)
		{
			FString L = FString::Printf(TEXT("%g×"), AAntPlayerController::SpeedValue(i));
			Speeds->AddSlot().AutoWidth()[Button(L, [this, i] { PC->SetSpeed(i); }, [this, i] { return T() && !T()->bPaused && FMath::IsNearlyEqual(T()->TimeScale, AAntPlayerController::SpeedValue(i)); })];
		}
		TSharedRef<SHorizontalBox> Sides = SNew(SHorizontalBox);
		for (int32 s = 0; s < 5; s++)
			Sides->AddSlot().AutoWidth()[Button(FString::Printf(TEXT("%d %s"), s + 1, AAntCameraPawn::SideName(s)), [this, s] { PC->ViewSide(s); }, [this, s] { return C() && C()->Side() == s; })];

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
					+ SVerticalBox::Slot().AutoHeight()[Button(TEXT("Bedienfeld ein-/ausklappen (Tab)"), [this] { PC->bCollapsed = !PC->bCollapsed; })]
					+ SVerticalBox::Slot().FillHeight(1.f) // höchstens bis zum Bildrand, der Rest scrollt
					[
						SNew(SBox).Visibility_Lambda([this] { return PC.IsValid() && PC->bCollapsed ? EVisibility::Collapsed : EVisibility::Visible; })
						[
							SNew(SScrollBox)
							+ SScrollBox::Slot()[Title(TEXT("Kolonie"))]
							+ SScrollBox::Slot()[Label([this] { return T() ? T()->StatusText() : FString(); })]
							+ SScrollBox::Slot()[Label([this] { return PC.IsValid() ? FString::Printf(TEXT("FPS: %.0f"), PC->Fps) : FString(); })]
							+ SScrollBox::Slot()[Label([this] { return T() ? T()->ColonyText() : FString(); }, 8)]

							+ SScrollBox::Slot()[Title(TEXT("Zeit"))]
							+ SScrollBox::Slot()[Speeds]

							+ SScrollBox::Slot()[Title(TEXT("Ansicht"))]
							+ SScrollBox::Slot()[Sides]
							+ SScrollBox::Slot()[Check(TEXT("Duftspuren zeigen (P): blau = Weg, orange = Grabstelle, grün = Futterspur"),
								[this] { return T() && T()->bShowPheromones; }, [this](bool b) { if (T()) T()->bShowPheromones = b; })]
							+ SScrollBox::Slot()[Check(TEXT("Röntgen (X): nur Gänge und Kammern, Erde ausgeblendet"),
								[this] { return T() && T()->bXRay; }, [this](bool b) { if (T()) T()->bXRay = b; })]
							+ SScrollBox::Slot()[Check(TEXT("Schatten"),
								[this] { return PC.IsValid() && PC->bShadows; }, [this](bool b) { if (PC.IsValid()) PC->SetShadows(b); })]
							+ SScrollBox::Slot()[Check(TEXT("Makro-Unschärfe (scharf ist die Bildmitte)"),
								[this] { return C() && C()->bDepthOfField; }, [this](bool b) { if (C()) C()->bDepthOfField = b; })]
							+ SScrollBox::Slot()[Check(TEXT("Realistischer Sand (aus = einfarbig, zeigt die Form deutlicher)"),
								[this] { return T() && T()->bRealisticSand; }, [this](bool b) { if (T()) T()->bRealisticSand = b; })]
							+ SScrollBox::Slot()[Label([this] {
								if (!T()) return FString();
								return T()->CutSide == 4 ? FString::Printf(TEXT("Schnitt von oben: %d mm"), T()->CutDepth)
								                         : FString::Printf(TEXT("Schnitt von der Kameraseite: %d mm"), T()->CutDepth);
							})]
							+ SScrollBox::Slot()
							[
								SNew(SSlider)
								.Value_Lambda([this] { return T() ? T()->CutDepth / 150.f : 0.f; })
								.OnValueChanged_Lambda([this](float V) { if (T()) T()->CutDepth = FMath::RoundToInt(V * 150.f); })
							]

							+ SScrollBox::Slot()[Title(TEXT("Umgebung"))]
							+ SScrollBox::Slot()[Label([this] { return T() && T()->GetHabitat() ? T()->GetHabitat()->HabitatText() : FString(); }, 8)]
							+ SScrollBox::Slot()[Check(TEXT("Tag und Nacht (Lampe folgt der Tageszeit)"),
								[this] { return T() && T()->GetHabitat() && T()->GetHabitat()->bDayNight; },
								[this](bool b) { if (T() && T()->GetHabitat()) T()->GetHabitat()->bDayNight = b; })]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Zucker auffüllen"), TEXT("zucker"))]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Wasser auffüllen"), TEXT("wasser"))]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Befeuchten"), TEXT("befeuchten"))]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Fruchtfliege"), TEXT("insekt"), 0.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Mehlwurm-Stück"), TEXT("insekt"), 1.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Kleine Grille"), TEXT("insekt"), 2.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Blattläuse"), TEXT("laeuse"), 1.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Marienkäfer"), TEXT("marienkaefer"), 1.f)]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Wärme 25 °C"), TEXT("heizen"), 25.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("28 °C"), TEXT("heizen"), 28.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("30 °C"), TEXT("heizen"), 30.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Heizen aus"), TEXT("heizen"), 0.f)]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Raum 22 °C"), TEXT("raum"), 22.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("24,5 °C"), TEXT("raum"), 24.5f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Licht Auto"), TEXT("licht"), 0.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("An"), TEXT("licht"), 1.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Aus"), TEXT("licht"), 2.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Rot"), TEXT("licht"), 3.f)]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Stören (Klopfen)"), TEXT("stoeren"))]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Winterruhe geben"), TEXT("winter"), 90.f)]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Winter beenden"), TEXT("winter"), 0.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Abfall entfernen"), TEXT("abfall"))]
							]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Vorräte endlos"), TEXT("endlos"), 1.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("Vorräte können ausgehen"), TEXT("endlos"), 0.f)]
								+ SHorizontalBox::Slot().AutoWidth()[Keep(TEXT("30 Tage vorspulen"), TEXT("vorspulen"), 30.f)]
							]

							+ SScrollBox::Slot()[Title(TEXT("Zweites Terrarium"))]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Anstecken (Schlauch)"), [this] { PC->AttachTerrarium(); }, [this] { return T() && T()->IsConnected(); })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Erstes"), [this] { PC->ViewTerrarium(0); }, [this] { return PC.IsValid() && PC->ShownTerrarium == 0; })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Zweites"), [this] { PC->ViewTerrarium(1); }, [this] { return PC.IsValid() && PC->ShownTerrarium == 1; })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Beide"), [this] { PC->ViewTerrarium(2); }, [this] { return PC.IsValid() && PC->ShownTerrarium == 2; })]
							]
							+ SScrollBox::Slot()[Label([this] {
								if (!T()) return FString();
								return T()->IsConnected() ? FString(TEXT("Dieselbe Kolonie in beiden Terrarien. T wechselt die Ansicht. Ein Neustart steckt es wieder ab."))
								                          : FString(TEXT("Steckt rechts ein zweites Terrarium an. Deine Ameisen laufen durch den Schlauch und breiten sich aus."));
							}, 8)]

							+ SScrollBox::Slot()[Title(TEXT("Boden"))]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Gießen (Mitte)"), [this] { if (T()) { T()->WaterCenter(); PC->LastAction = TEXT("Gegossen."); } })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Austrocknen"), [this] { if (T()) { T()->DryOut(); PC->LastAction = TEXT("Boden ausgetrocknet: Gänge können einstürzen."); } })]
							]
							+ SScrollBox::Slot()[Label([] { return FString(TEXT("Shift + Linksklick auf die Erde: dort gießen")); }, 8)]

							+ SScrollBox::Slot()[Title(TEXT("Neustart"))]
							+ SScrollBox::Slot()[Label([this] {
								if (!T()) return FString();
								return T()->bColonyGrows ? FString::Printf(TEXT("Koloniegröße (Ziel): %d"), PC->AntCountSetting)
								                         : FString::Printf(TEXT("Anzahl Ameisen: %d"), PC->AntCountSetting);
							})]
							+ SScrollBox::Slot()
							[
								SNew(SSlider)
								.Value_Lambda([this] { return PC.IsValid() ? (PC->AntCountSetting - 10) / 9990.f : 0.f; })
								.OnValueChanged_Lambda([this](float V) { PC->AntCountSetting = FMath::RoundToInt((10.f + V * 9990.f) / 10.f) * 10; })
							]
							+ SScrollBox::Slot()[Check(TEXT("Kolonie wächst (Königin legt Eier, Arbeiterinnen schlüpfen nach)"),
								[this] { return T() && T()->bColonyGrows; }, [this](bool b) { if (T()) T()->bColonyGrows = b; })]
							+ SScrollBox::Slot()[Check(TEXT("Nest an zufälliger Stelle gründen (sonst vorne an der Scheibe)"),
								[this] { return T() && T()->NestStart == EAntNestStart::Zufaellig; },
								[this](bool b) { if (T()) T()->NestStart = b ? EAntNestStart::Zufaellig : EAntNestStart::Vorne; })]
							+ SScrollBox::Slot()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Eckiges Glas"), [this] { if (T()) T()->bRoundGlass = false; }, [this] { return T() && !T()->bRoundGlass; })]
								+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Rundes Glas"), [this] { if (T()) T()->bRoundGlass = true; }, [this] { return T() && T()->bRoundGlass; })]
							]
							+ SScrollBox::Slot()[Label([] { return FString(TEXT("Form gilt ab dem Neustart, beide haben gleich viel Platz.")); }, 8)]
							+ SScrollBox::Slot()[Button(TEXT("Terrarium neu starten (R)"), [this] {
								if (!T()) return;
								T()->AntCount = PC->AntCountSetting;
								T()->NestNumber = 0;
								T()->bFoundingStart = false; // fertige kleine Kolonie; neu gründen geht über das Startmenü
								T()->Restart();
								PC->LastAction = FString::Printf(TEXT("Neu gestartet mit %d Ameisen."), PC->AntCountSetting);
							})]
							+ SScrollBox::Slot()[Button(TEXT("Startmenü (Hochzeitsflug, Reagenzglas)"), [this] {
								if (!PC->Intro()) return;
								if (T()) { T()->NestNumber = 0; T()->AntCount = PC->AntCountSetting; }
								PC->Intro()->OpenMenu();
							})]
							+ SScrollBox::Slot()[Label([this] { return PC.IsValid() ? PC->LastAction : FString(); })]

							+ SScrollBox::Slot()[Check(TEXT("Hilfe anzeigen (H)"), [this] { return PC.IsValid() && PC->bShowHelp; }, [this](bool b) { PC->bShowHelp = b; })]
							+ SScrollBox::Slot()
							[
								SNew(SBox).Visibility_Lambda([this] { return PC.IsValid() && PC->bShowHelp ? EVisibility::Visible : EVisibility::Collapsed; })
								[Label([] { return FString(TEXT(
									"Linke Maustaste ziehen: drehen\nRechte Maustaste ziehen: verschieben\nMausrad: näher/weiter\n"
									"1-4: Seiten, 5: von oben, Pfeile: weiterdrehen\nLeertaste: Pause, +/-: Zeitraffer\nT: erstes, zweites oder beide Terrarien zeigen\n"
									"P: Duftspuren, X: Röntgen, R: Ansicht zurücksetzen, Tab: Bedienfeld\nEsc: Beenden (im Editor)")); })]
							]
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

void AAntPlayerController::ViewSide(int32 S)
{
	if (AAntCameraPawn* C = Cam())
	{
		if (S == 4) C->SnapToTop();
		else C->SnapToSide(S);
	}
}

void AAntPlayerController::ResetCamera()
{
	AAntTerrarium* T = Terrarium();
	AAntCameraPawn* C = Cam();
	if (!T || !C) return;
	if (!T->IsConnected()) ShownTerrarium = 0;
	const FVector Size = T->BlockSize(ShownTerrarium);
	FVector Center = T->BlockCenter(ShownTerrarium);
	Center.Z = T->GetActorLocation().Z + Size.Z * 0.35f;
	C->ResetView(Center, FMath::Max(Size.X, Size.Y) * (ShownTerrarium == 2 ? 1.6f : 2.2f));
}

void AAntPlayerController::ViewTerrarium(int32 Which)
{
	const AAntTerrarium* T = Terrarium();
	if (Which != 0 && (!T || !T->IsConnected()))
	{
		LastAction = TEXT("Erst das zweite Terrarium anstecken.");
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

void AAntPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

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
		if (IntroActor.IsValid() && !FParse::Param(FCommandLine::Get(), TEXT("OhneMenue"))) IntroActor->OpenMenu();
	}
}

void AAntPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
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
			if (WasInputKeyJustPressed(EKeys::SpaceBar) || WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::Escape)) I.SkipFilm();
			break;
		case EAntIntroPhase::Tube:
			if (IsInputKeyDown(EKeys::LeftMouseButton) || IsInputKeyDown(EKeys::RightMouseButton)) I.Orbit(DX * 3.f, -DY * 3.f);
			if (WasInputKeyJustPressed(EKeys::MouseScrollUp)) I.Zoom(0.85f);
			if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) I.Zoom(1.f / 0.85f);
			if (WasInputKeyJustPressed(EKeys::SpaceBar)) I.DaysPerSecond = I.DaysPerSecond > 0.f ? 0.f : 1.f;
			break;
		default: break;
	}
}

void AAntPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	AAntTerrarium* T = Terrarium();
	AAntCameraPawn* C = Cam();
	if (!C) return;
	if (T && ShownTerrarium != 0 && !T->IsConnected()) ResetCamera(); // nach einem Neustart steht nur noch das erste da
	if (T && AntCountSetting == 0) { AntCountSetting = T->AntCount; ResetCamera(); }
	if (DeltaTime > 0.f) Fps = Fps <= 0.f ? 1.f / DeltaTime : FMath::Lerp(Fps, 1.f / DeltaTime, 0.05f);

	// Startmenü, Hochzeitsflug, Reagenzglas: eigene Bedienung, das Bedienfeld des Terrariums wartet
	AAntIntro* In = Intro();
	const bool bIntro = In && In->IsActive();
	if (Hud.IsValid()) Hud->SetVisibility(bIntro ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible);
	if (bIntro)
	{
		IntroInput(*In);
		bLeftWasDown = false;
		return;
	}

	// Schärfe auf die Stelle in der Bildmitte (Erde bzw. im Röntgenbild der erste Gang), alle 4 Bilder
	if (T && C->bDepthOfField && (FocusFrame++ & 3) == 0)
	{
		const FVector From = C->GetActorLocation(), Dir = C->GetActorForwardVector();
		FVector Hit;
		C->SetFocus(T->RaycastSoil(From, Dir, Hit) ? FVector::Dist(From, Hit) : 0.f);
	}

	// --- Tasten
	if (WasInputKeyJustPressed(EKeys::One) || WasInputKeyJustPressed(EKeys::NumPadOne)) ViewSide(0);
	if (WasInputKeyJustPressed(EKeys::Two) || WasInputKeyJustPressed(EKeys::NumPadTwo)) ViewSide(1);
	if (WasInputKeyJustPressed(EKeys::Three) || WasInputKeyJustPressed(EKeys::NumPadThree)) ViewSide(2);
	if (WasInputKeyJustPressed(EKeys::Four) || WasInputKeyJustPressed(EKeys::NumPadFour)) ViewSide(3);
	if (WasInputKeyJustPressed(EKeys::Five) || WasInputKeyJustPressed(EKeys::NumPadFive)) ViewSide(4);
	if (WasInputKeyJustPressed(EKeys::Left)) C->SnapToSide((C->HorizontalSide() + 3) % 4);
	if (WasInputKeyJustPressed(EKeys::Right)) C->SnapToSide((C->HorizontalSide() + 1) % 4);
	if (WasInputKeyJustPressed(EKeys::Up)) C->Rotate(0.f, 10.f);
	if (WasInputKeyJustPressed(EKeys::Down)) C->Rotate(0.f, -10.f);
	if (WasInputKeyJustPressed(EKeys::R)) ResetCamera();
	if (WasInputKeyJustPressed(EKeys::T)) ViewTerrarium((ShownTerrarium + 1) % 3);
	if (WasInputKeyJustPressed(EKeys::H)) bShowHelp = !bShowHelp;
	if (WasInputKeyJustPressed(EKeys::Tab)) bCollapsed = !bCollapsed;
	if (WasInputKeyJustPressed(EKeys::Add) || WasInputKeyJustPressed(EKeys::Equals)) ChangeSpeed(+1);
	if (WasInputKeyJustPressed(EKeys::Subtract) || WasInputKeyJustPressed(EKeys::Hyphen)) ChangeSpeed(-1);
	if (T)
	{
		if (WasInputKeyJustPressed(EKeys::P)) T->bShowPheromones = !T->bShowPheromones;
		if (WasInputKeyJustPressed(EKeys::X)) T->bXRay = !T->bXRay;
		if (WasInputKeyJustPressed(EKeys::SpaceBar)) T->bPaused = !T->bPaused;
		T->CutSide = C->Side(); // Schnitt immer von der Kameraseite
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
			LastAction = T->WaterAtRay(Origin, Dir) ? TEXT("Dort gegossen.") : TEXT("Keine Erde getroffen.");
	}
	bLeftWasDown = bLeft;
}
