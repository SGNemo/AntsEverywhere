#include "Menu/AntHelp.h"
#include "Menu/AntMenuKit.h"
#include "AntLang.h"
#include "AntPlayerController.h"

#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"

class SAntHelp : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAntHelp) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAntPlayerController>, Owner)
	SLATE_END_ARGS()

	TWeakObjectPtr<AAntPlayerController> PC;

	static TFunction<FString()> Str(const FAntText& T) { return [T] { return T.Get().ToString(); }; }

	/// Text eines Hinweises. Jede genannte Taste steht auch in der Übersicht.
	static FString HintText(int32 Hint)
	{
		switch (Hint)
		{
			case AntHints::Look: return AE_STR("Mit gedrückter linker Maustaste drehst du das Terrarium. Mit dem Mausrad gehst du näher heran, bis an eine einzelne Ameise.",
				"Hold the left mouse button and drag to rotate the terrarium. Use the mouse wheel to move in, as close as a single ant.");
			case AntHints::Inside: return AE_STR("Das Nest liegt in der Erde. Die Taste X blendet die Erde aus und zeigt nur Gänge und Kammern, noch einmal X blendet sie wieder ein.",
				"The nest is inside the soil. Press X to hide the soil and see only tunnels and chambers. Press X again to bring it back.");
			case AntHints::Time: return AE_STR("Eine Kolonie braucht Wochen, um zu wachsen. Schneller und langsamer geht es mit + und - oder den Knöpfen unter „Zeit“ im Bedienfeld. Die Leertaste hält an.",
				"A colony takes weeks to grow. Speed time up or down with + and - or the buttons under \"Time\" in the panel. Space pauses.");
			case AntHints::Feed: return AE_STR("Zucker und Wasser werden von selbst nachgefüllt. Unter „Umgebung“ im Bedienfeld kannst du zusätzlich ein Insekt hineingeben und zusehen, wie sie es holen.",
				"Sugar and water are refilled automatically. Under \"Environment\" in the panel you can also add an insect and watch them bring it in.");
			case AntHints::Keys: return AE_STR("Alle Tasten und Ansichten stehen in der Hilfe, Taste H. Gespeichert wird von selbst.",
				"All keys and views are listed in the help, press H. The game saves automatically.");
			default: return FString();
		}
	}

	TSharedRef<SWidget> HintCard()
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.01f, 0.012f, 0.008f, 0.8f))
			.Padding(FMargin(18, 14))
		[
			SNew(SBox).WidthOverride(400.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[AntMenu::Text([this] { return PC.IsValid() ? HintText(PC->Hints.Current()) : FString(); }, 11, 0.92f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 10, 0, 0))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[AntMenu::Button(Str(AE_TEXT("Verstanden", "Got it")), [this] { if (PC.IsValid()) PC->DismissHint(); })]
					+ SHorizontalBox::Slot().AutoWidth()[AntMenu::Button(Str(AE_TEXT("Keine Hinweise mehr", "No more hints")), [this] { if (PC.IsValid()) PC->SetHints(false); })]
				]
			]
		];
	}

	TSharedRef<SWidget> Overview()
	{
		TSharedRef<SScrollBox> List = SNew(SScrollBox);
		auto Group = [&List](const FAntText& Name) { List->AddSlot().Padding(FMargin(0, 10, 0, 3))[AntMenu::Text(Str(Name), 12, 0.95f, true)]; };
		auto Key = [&List](const FAntText& Name, const FAntText& What)
		{
			List->AddSlot().Padding(FMargin(0, 2, 12, 2))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(210.f)[AntMenu::Text(Str(Name), 10, 0.95f)]]
				+ SHorizontalBox::Slot().FillWidth(1.f)[AntMenu::Text(Str(What), 10, 0.7f)]
			];
		};

		Group(AE_TEXT("Umsehen", "Looking around"));
		Key(AE_TEXT("Linke Maustaste ziehen", "Drag with left mouse button"), AE_TEXT("Terrarium drehen", "Rotate the terrarium"));
		Key(AE_TEXT("Rechte Maustaste ziehen", "Drag with right mouse button"), AE_TEXT("Ansicht verschieben", "Pan the view"));
		Key(AE_TEXT("Mausrad", "Mouse wheel"), AE_TEXT("Näher heran, zur Stelle unter dem Mauszeiger, oder weiter weg", "Move in towards the spot under the pointer, or back out"));
		Key(AE_TEXT("1 bis 5", "1 to 5"), AE_TEXT("Von vorne, links, hinten, rechts und von oben", "From the front, left, back, right and from above"));
		Key(AE_TEXT("Pfeiltasten", "Arrow keys"), AE_TEXT("Links und rechts: nächste Seite. Hoch und runter: kippen", "Left and right: next side. Up and down: tilt"));
		Key(TEXT("R"), AE_TEXT("Wieder das ganze Terrarium zeigen", "Show the whole terrarium again"));
		Key(TEXT("T"), AE_TEXT("Erstes, zweites oder beide Terrarien, sobald ein zweites angesteckt ist", "First, second or both terrariums, once a second one is connected"));

		Group(AE_TEXT("Ansichten", "Views"));
		Key(TEXT("X"), AE_TEXT("Röntgen: nur Gänge und Kammern, die Erde ist ausgeblendet", "X-ray: tunnels and chambers only, the soil is hidden"));
		Key(TEXT("N"), AE_TEXT("Nestlicht: öffnet die Erde bis in die Kammern und beleuchtet sie, dann mit dem Mausrad hinein", "Nest light: opens the soil into the chambers and lights them, then zoom in with the mouse wheel"));
		Key(TEXT("P"), AE_TEXT("Duftspuren: blau = Weg, orange = Grabstelle, grün = Futterspur", "Scent trails: blue = path, orange = dig site, green = food trail"));
		Key(AE_TEXT("Schieber „Schnitt“", "\"Cut\" slider"), AE_TEXT("Im Bedienfeld unter „Ansicht“: schneidet die Erde von der Kameraseite her auf", "In the panel under \"View\": cuts the soil open from the camera side"));

		Group(AE_TEXT("Mitten in der Kolonie", "Inside the colony"));
		Key(TEXT("K"), AE_TEXT("Auf der Königin mitlaufen, aus ihrer Sicht mit den Fühlern im Bild", "Ride along on the queen, seen through her eyes with her antennae in view"));
		Key(TEXT("J"), AE_TEXT("Auf einer zufälligen Ameise mitlaufen, noch einmal J nimmt eine andere", "Ride along on a random ant, press J again for another one"));
		Key(TEXT("L"), AE_TEXT("Der Königin zuschauen: wie Ammen sie belecken und füttern. Noch einmal L geht zurück", "Watch the queen: nurses licking and feeding her. Press L again to go back"));
		Key(TEXT("B"), AE_TEXT("Der Brutpflege zuschauen: Eier, Larven und Kokons. Noch einmal B geht zurück", "Watch the brood care: eggs, larvae and cocoons. Press B again to go back"));
		Key(AE_TEXT("Beim Mitlaufen", "While riding along"), AE_TEXT("Maustaste halten: umsehen. Mausrad: hinter die Ameise und wieder auf ihren Kopf", "Hold a mouse button: look around. Mouse wheel: move behind the ant and back onto her head"));
		Key(TEXT("F"), AE_TEXT("Frei fliegen, auch durch Gänge und Kammern. Hinein geht es durch den Nesteingang oder mit Nestlicht (N) von vorn", "Fly freely, even through tunnels and chambers. Enter through the nest entrance or, with nest light (N), from the front"));
		Key(AE_TEXT("Beim Fliegen", "While flying"), AE_TEXT("W A S D bewegen, E hoch, Q runter, Maustaste halten: umsehen, Mausrad: Tempo, Umschalt: schnell", "W A S D to move, E up, Q down, hold a mouse button: look around, mouse wheel: speed, Shift: fast"));
		Key(TEXT("Esc"), AE_TEXT("Beim Fliegen und Mitlaufen: zurück zum Terrarium", "While flying or riding along: back to the terrarium"));

		Group(AE_TEXT("Zeit", "Time"));
		Key(AE_TEXT("Leertaste", "Space"), AE_TEXT("Anhalten und weiterlaufen lassen", "Pause and resume"));
		Key(AE_TEXT("+ und -", "+ and -"), AE_TEXT("Schneller und langsamer, 1-fach bis 500-fach", "Faster and slower, 1× to 500×"));

		Group(AE_TEXT("Pflegen", "Caring"));
		Key(AE_TEXT("Bedienfeld „Umgebung“", "\"Environment\" in the panel"), AE_TEXT("Insekten, Wärme und Licht. Zucker und Wasser werden von selbst nachgefüllt", "Insects, heat and light. Sugar and water are refilled automatically"));
		Key(AE_TEXT("Umschalt + Linksklick", "Shift + left click"), AE_TEXT("Die Erde an dieser Stelle gießen", "Water the soil at that spot"));

		Group(AE_TEXT("Spiel", "Game"));
		Key(TEXT("Tab"), AE_TEXT("Bedienfeld ein- und ausklappen", "Show or hide the panel"));
		Key(TEXT("O"), AE_TEXT("Einstellungen: Grafik, Ton, Sprache", "Settings: graphics, sound, language"));
		Key(TEXT("H"), AE_TEXT("Diese Hilfe", "This help"));
		Key(TEXT("Esc"), AE_TEXT("Startmenü, dort auch Beenden. Gespeichert wird von selbst", "Start menu, also to quit. The game saves automatically"));

		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.01f, 0.012f, 0.008f, 0.94f))
			.Padding(FMargin(28, 22))
		[
			SNew(SBox).WidthOverride(760.f).HeightOverride(640.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[AntMenu::Text(Str(AE_TEXT("Tasten und Ansichten", "Keys and views")), 20, 0.95f, true)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[AntMenu::Button(Str(AE_TEXT("Schließen (H)", "Close (H)")), [this] { if (PC.IsValid()) PC->bShowHelp = false; })]
				]
				+ SVerticalBox::Slot().FillHeight(1.f)[List]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 12, 0, 0))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[AntMenu::Text(Str(AE_TEXT("Kurze Hinweise beim Spielen", "Short hints while playing")), 11, 0.92f)]
					+ SHorizontalBox::Slot().AutoWidth()[AntMenu::Button(Str(AE_TEXT("Aus", "Off")), [this] { if (PC.IsValid()) PC->SetHints(false); }, [this] { return PC.IsValid() && !PC->Hints.bOn; })]
					+ SHorizontalBox::Slot().AutoWidth()[AntMenu::Button(Str(AE_TEXT("An", "On")), [this] { if (PC.IsValid()) PC->SetHints(true); }, [this] { return PC.IsValid() && PC->Hints.bOn; })]
					+ SHorizontalBox::Slot().AutoWidth()[AntMenu::Button(Str(AE_TEXT("Von vorn zeigen", "Show again")), [this] { if (PC.IsValid()) PC->RepeatHints(); })]
				]
			]
		];
	}

	void Construct(const FArguments& Args)
	{
		PC = Args._Owner;
		SetVisibility(EVisibility::SelfHitTestInvisible);
		ChildSlot
		[
			SNew(SOverlay)
			.Visibility(EVisibility::SelfHitTestInvisible)
			// unten rechts: links steht das Bedienfeld
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 24, 24))
			[
				SNew(SBox).Visibility_Lambda([this] { return PC.IsValid() && PC->bHintVisible ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[HintCard()]
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(20, 20))
			[
				SNew(SBox).Visibility_Lambda([this] { return PC.IsValid() && PC->bShowHelp ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[Overview()]
			]
		];
	}
};

TSharedRef<SWidget> MakeAntHelp(TWeakObjectPtr<AAntPlayerController> Owner)
{
	return SNew(SAntHelp).Owner(Owner);
}
