#include "Intro/AntIntroHud.h"
#include "AntSound.h"
#include "AntIntro.h"
#include "AntLang.h"
#include "AntPlayerController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

class SAntIntroHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAntIntroHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAntPlayerController>, Owner)
	SLATE_END_ARGS()

	TWeakObjectPtr<AAntPlayerController> PC;

	AAntIntro* I() const { return PC.IsValid() ? PC->Intro() : nullptr; }
	EAntIntroPhase Phase() const { return I() ? I()->Phase() : EAntIntroPhase::Off; }

	static FSlateFontInfo Font(int32 Size, bool bBold = false) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }

	TSharedRef<SWidget> Text(TFunction<FString()> F, int32 Size, float Bright = 0.85f, bool bBold = false, bool bWrap = true)
	{
		return SNew(STextBlock).Text_Lambda([F] { return FText::FromString(F()); }).Font(Font(Size, bBold))
			.ColorAndOpacity(FLinearColor(Bright, Bright, Bright)).AutoWrapText(bWrap);
	}

	/// Großer Knopf im Startmenü: Titel und eine Zeile Erklärung.
	TSharedRef<SWidget> Choice(const FAntText& Name, const FAntText& What, TFunction<void()> F)
	{
		return SNew(SBox).Padding(FMargin(0, 5))
		[
			SNew(SButton)
			.IsFocusable(false)
			.ButtonColorAndOpacity(FLinearColor(0.16f, 0.18f, 0.15f, 0.95f))
			.ContentPadding(FMargin(14, 10))
			.OnClicked_Lambda([F] { UAntSound::Click(); F(); return FReply::Handled(); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([Name] { return Name.Get(); }).Font(Font(15, true)).ColorAndOpacity(FLinearColor(0.95f, 0.93f, 0.85f))]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 3, 0, 0))[SNew(STextBlock).Text_Lambda([What] { return What.Get(); }).Font(Font(10)).ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.66f)).AutoWrapText(true)]
			]
		];
	}

	/// Gespeichertes Spiel: das zuletzt gespielte groß, die davor als kleine Zeilen.
	TSharedRef<SWidget> Saved(int32 Index)
	{
		return SNew(SBox).Padding(FMargin(0, Index == 0 ? 5 : 2))
			.Visibility_Lambda([this, Index] { return I() && !I()->SavedLabel(Index).IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed; })
		[
			SNew(SButton)
			.IsFocusable(false)
			.ButtonColorAndOpacity(Index == 0 ? FLinearColor(0.2f, 0.36f, 0.16f, 0.95f) : FLinearColor(0.16f, 0.18f, 0.15f, 0.95f))
			.ContentPadding(Index == 0 ? FMargin(14, 10) : FMargin(14, 4))
			.OnClicked_Lambda([this, Index] { if (I()) I()->ContinueColony(Index); return FReply::Handled(); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text_Lambda([] { return FText::FromString(AE_STR("Weiterspielen", "Continue")); }).Font(Font(15, true)).ColorAndOpacity(FLinearColor(0.95f, 0.93f, 0.85f))
					.Visibility(Index == 0 ? EVisibility::Visible : EVisibility::Collapsed)
				]
				+ SVerticalBox::Slot().AutoHeight()[Text([this, Index] { return I() ? I()->SavedLabel(Index) : FString(); }, 10, 0.75f)]
			]
		];
	}

	TSharedRef<SWidget> Small(const FAntText& Name, TFunction<void()> F, TFunction<bool()> Active, TFunction<bool()> Shown)
	{
		return SNew(SBox).Padding(FMargin(0, 0, 5, 0))
			.Visibility_Lambda([Shown] { return !Shown || Shown() ? EVisibility::Visible : EVisibility::Collapsed; })
		[
			SNew(SButton)
			.IsFocusable(false)
			.ContentPadding(FMargin(9, 5))
			.ButtonColorAndOpacity_Lambda([Active] { return (Active && Active()) ? FLinearColor(0.25f, 0.5f, 0.2f) : FLinearColor(0.2f, 0.2f, 0.2f, 0.95f); })
			.OnClicked_Lambda([F] { UAntSound::Click(); F(); return FReply::Handled(); })
			[SNew(STextBlock).Text_Lambda([Name] { return Name.Get(); }).Font(Font(11))]
		];
	}

	TSharedRef<SWidget> Speed(const FAntText& Name, float Days)
	{
		return Small(Name, [this, Days] { if (I()) I()->DaysPerSecond = Days; }, [this, Days] { return I() && I()->DaysPerSecond == Days; }, [this] { return I() && I()->QueenAlive(); });
	}

	TSharedRef<SWidget> Menu()
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.01f, 0.012f, 0.008f, 0.82f))
			.Padding(FMargin(34, 28))
		[
			SNew(SBox).WidthOverride(470)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Text([] { return FString(TEXT("Lasius niger")); }, 26, 0.95f, true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 2, 0, 14))[Text([] { return FString(AE_STR("Wie soll deine Kolonie beginnen?", "How should your colony begin?")); }, 12, 0.7f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 0, 0, 8))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[Small(TEXT("Deutsch"), [this] { PC->SetLanguage(false); }, [] { return !AntLang::IsEnglish(); }, nullptr)]
					+ SHorizontalBox::Slot().AutoWidth()[Small(TEXT("English"), [this] { PC->SetLanguage(true); }, [] { return AntLang::IsEnglish(); }, nullptr)]
					+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right).VAlign(VAlign_Center)[Text([] { return AE_FMT("Version %s", "Version %s", *AAntPlayerController::GameVersion()); }, 9, 0.5f, false, false)]
				]
				+ SVerticalBox::Slot().AutoHeight()[Saved(0)]
				+ SVerticalBox::Slot().AutoHeight()[Saved(1)]
				+ SVerticalBox::Slot().AutoHeight()[Saved(2)]
				+ SVerticalBox::Slot().AutoHeight()[Saved(3)]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).Visibility_Lambda([this] { return I() && !I()->LoadMessage().IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed; })
					[Text([this] { return I() ? I()->LoadMessage() : FString(); }, 11, 0.95f)]
				]
				+ SVerticalBox::Slot().AutoHeight()[Choice(AE_TEXT("Hochzeitsflug", "Nuptial flight"), AE_TEXT("Von Anfang an: der Flug der Jungkönigin, danach die Gründung im Reagenzglas. Der Film dauert gut eine Minute.", "From the very beginning: the young queen's flight, then founding the colony in a test tube. The film takes a little over a minute."), [this] { if (I()) I()->StartFilm(); })]
				+ SVerticalBox::Slot().AutoHeight()[Choice(AE_TEXT("Königin im Reagenzglas", "Queen in a test tube"), AE_TEXT("Schnellstart: Die Königin sitzt schon im Glas. Nach etwa sechs Wochen (im Zeitraffer unter einer Minute) kommen ihre ersten Arbeiterinnen.", "Quick start: the queen is already in the tube. Her first workers arrive after about six weeks (less than a minute in time lapse)."), [this] { if (I()) I()->StartTube(); })]
				+ SVerticalBox::Slot().AutoHeight()[Choice(AE_TEXT("Kleine Kolonie im Terrarium", "Small colony in the terrarium"), AE_TEXT("Sofort loslegen: Die Kolonie hat ihren ersten Winter schon hinter sich.", "Start right away: the colony has already survived its first winter."), [this] { if (I()) I()->StartColony(); })]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 6, 0, 0))[Small(AE_TEXT("Zurück zum laufenden Terrarium", "Back to the running terrarium"), [this] { if (I()) I()->BackToColony(); }, nullptr, [this] { return I() && I()->CanReturn(); })]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 6, 0, 0))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[Small(AE_TEXT("Einstellungen (O)", "Settings (O)"), [this] { if (PC.IsValid()) PC->bShowSettings = true; }, nullptr, nullptr)]
					+ SHorizontalBox::Slot().AutoWidth()[Small(AE_TEXT("Hilfe (H)", "Help (H)"), [this] { if (PC.IsValid()) PC->bShowHelp = true; }, nullptr, nullptr)]
					+ SHorizontalBox::Slot().AutoWidth()[Small(AE_TEXT("Spiel beenden", "Quit game"), [this] { if (PC.IsValid()) PC->QuitGame(); }, nullptr, nullptr)]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 14, 0, 0))
				[
					// Text neben dem Kästchen statt darin: nur so bricht er an der Kastenbreite um
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(FMargin(0, 0, 8, 0))
					[
					SNew(SCheckBox)
					.IsFocusable(false)
					.IsChecked_Lambda([this] { return !I() || I()->ColonyCanDie() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([this](ECheckBoxState St) { if (I()) I()->SetColonyCanDie(St == ECheckBoxState::Checked); })
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[SNew(STextBlock).Text_Lambda([] { return FText::FromString(AE_STR("Die Kolonie kann sterben (ohne Häkchen überleben Königin und letzte Arbeiterinnen immer)", "The colony can die (if unchecked, the queen and the last workers always survive)")); }).Font(Font(10)).ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.76f)).AutoWrapText(true)]
				]
			]
		];
	}

	TSharedRef<SWidget> TubePanel()
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.01f, 0.012f, 0.008f, 0.72f))
			.Padding(FMargin(20, 14))
		[
			SNew(SBox).WidthOverride(700)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[Text([this] { return I() ? AE_FMT("Tag %d im Reagenzglas", "Day %d in the test tube", FMath::FloorToInt(I()->TubeDays()) + 1) : FString(); }, 15, 0.95f, true)]
					+ SHorizontalBox::Slot().AutoWidth()[Small(AE_TEXT("Zum Startmenü", "To the start menu"), [this] { if (I()) I()->OpenMenu(); }, nullptr, nullptr)]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 2, 0, 4))[Text([this] { return I() ? I()->TubeCounts() : FString(); }, 11, 0.75f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 0, 0, 10))[Text([this] { return I() ? I()->TubeStory() : FString(); }, 12, 0.9f)]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[Speed(AE_TEXT("Anhalten", "Pause"), 0.f)]
					+ SHorizontalBox::Slot().AutoWidth()[Speed(AE_TEXT("1 Tag je Sekunde", "1 day per second"), 1.f)]
					+ SHorizontalBox::Slot().AutoWidth()[Speed(AE_TEXT("4 Tage", "4 days"), 4.f)]
					+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(SBox)]
					+ SHorizontalBox::Slot().AutoWidth()[Small(AE_TEXT("Ins Terrarium setzen", "Move to the terrarium"), [this] { if (I()) I()->MoveIn(); }, [this] { return I() && I()->TubeReady(); }, [this] { return I() && I()->QueenAlive(); })]
					+ SHorizontalBox::Slot().AutoWidth()[Small(AE_TEXT("Neue Königin", "New queen"), [this] { if (I()) I()->StartTube(); }, nullptr, [this] { return I() && !I()->QueenAlive(); })]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 8, 0, 0))[Text([] { return FString(AE_STR("Maus ziehen: drehen, Mausrad: näher heran. Du kannst die Königin auch früher umsetzen, sie zieht ihre Brut dann im Nest groß.", "Drag the mouse to rotate, use the wheel to zoom. You can also move the queen earlier, she will then raise her brood in the nest.")); }, 9, 0.6f)]
			]
		];
	}

	void Construct(const FArguments& Args)
	{
		PC = Args._Owner;
		SetVisibility(EVisibility::SelfHitTestInvisible);
		auto When = [this](EAntIntroPhase P) { return [this, P] { return Phase() == P ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }; };
		ChildSlot
		[
			SNew(SOverlay)
			.Visibility(EVisibility::SelfHitTestInvisible)

			// Blende
			+ SOverlay::Slot()
			[
				SNew(SBorder)
				.Visibility_Lambda([this] { return I() && I()->Black() > 0.002f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor_Lambda([this] { return FLinearColor(0.f, 0.f, 0.f, I() ? I()->Black() : 0.f); })
			]

			// Untertitel
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(40, 0, 40, 70))
			[
				SNew(SBox).WidthOverride(1000.f) // feste Breite: mit AutoWrapText und nur einer Höchstbreite bricht Slate viel zu früh um
				.Visibility_Lambda([this] { return Phase() == EAntIntroPhase::Film ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(STextBlock)
					.Text_Lambda([this] { return I() ? FText::FromString(I()->Caption()) : FText::GetEmpty(); })
					.Font(Font(20))
					.Justification(ETextJustify::Center)
					.AutoWrapText(true)
					.ColorAndOpacity_Lambda([this] { return FSlateColor(FLinearColor(1.f, 1.f, 1.f, I() ? I()->CaptionAlpha() : 0.f)); })
					.ShadowOffset(FVector2D(1.5f, 1.5f))
					.ShadowColorAndOpacity_Lambda([this] { return FLinearColor(0.f, 0.f, 0.f, I() ? 0.8f * I()->CaptionAlpha() : 0.f); })
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 24, 18))
			[
				SNew(SBox).Visibility_Lambda([this] { return Phase() == EAntIntroPhase::Film ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[Text([] { return FString(AE_STR("Leertaste: überspringen", "Space: skip")); }, 10, 0.55f, false, false)]
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SBox).Visibility_Lambda([this] { return Phase() == EAntIntroPhase::Loading && I()->Black() > 0.98f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[Text([] { return FString(AE_STR("Einen Moment …", "One moment …")); }, 13, 0.45f, false, false)]
			]

			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).Visibility_Lambda([this] { return Phase() == EAntIntroPhase::Menu && !PC->bShowSettings && !PC->bShowHelp ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[Menu()]]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 26))[SNew(SBox).Visibility_Lambda(When(EAntIntroPhase::Tube))[TubePanel()]]
		];
	}
};

TSharedRef<SWidget> MakeAntIntroHud(TWeakObjectPtr<AAntPlayerController> Owner)
{
	return SNew(SAntIntroHud).Owner(Owner);
}
