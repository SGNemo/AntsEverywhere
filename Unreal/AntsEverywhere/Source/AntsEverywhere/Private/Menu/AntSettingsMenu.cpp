#include "Menu/AntSettingsMenu.h"
#include "Menu/AntMenuKit.h"
#include "AntLang.h"
#include "AntPlayerController.h"
#include "AntSound.h"
#include "AntUserSettings.h"

#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"

class SAntSettingsMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAntSettingsMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAntPlayerController>, Owner)
	SLATE_END_ARGS()

	TWeakObjectPtr<AAntPlayerController> PC;
	int32 Tab = 0;

	static UAntUserSettings* S() { return UAntUserSettings::Get(); }
	static TFunction<FString()> Str(const FAntText& T) { return [T] { return T.Get().ToString(); }; }

	/// Eine Änderung machen, sofort anwenden und speichern.
	void Change(TFunction<void(UAntUserSettings&)> F)
	{
		if (!S() || !PC.IsValid()) return;
		F(*S());
		S()->ApplyAndSave(PC->GetWorld());
	}

	AntMenu::FChoice Pick(TFunction<FString()> Name, TFunction<bool(UAntUserSettings&)> Is, TFunction<void(UAntUserSettings&)> Set)
	{
		return { Name, [Is] { return S() && Is(*S()); }, [this, Set] { Change(Set); } };
	}

	TSharedRef<SWidget> LevelRow(const FAntText& Name, const FAntText& Hint, EAntGrafik What)
	{
		TArray<AntMenu::FChoice> List;
		for (int32 i = 0; i < UAntUserSettings::NumLevels; i++)
			List.Add(Pick([i] { return FString(UAntUserSettings::LevelName(i)); },
				[What, i](UAntUserSettings& U) { return U.Level(What) == i; }, [What, i](UAntUserSettings& U) { U.SetLevel(What, i); }));
		return AntMenu::Row(Str(Name), Str(Hint), AntMenu::Choices(List));
	}

	TSharedRef<SWidget> Heading(const FAntText& Name)
	{
		return SNew(SBox).Padding(FMargin(0, 12, 0, 2))[AntMenu::Text(Str(Name), 12, 0.95f, true)];
	}

	// ---------------------------------------------------------------- Reiter

	TSharedRef<SWidget> GrafikTab()
	{
		TArray<AntMenu::FChoice> Presets, Window, Limits, Sync, Scales, Legs, Budgets, Places;
		for (int32 i = 0; i < UAntUserSettings::NumLevels; i++)
			Presets.Add(Pick([i] { return FString(UAntUserSettings::LevelName(i)); },
				[i](UAntUserSettings& U) { return U.Preset() == i; }, [i](UAntUserSettings& U) { U.SetPreset(i); }));

		Window.Add(Pick(Str(AE_TEXT("Vollbild", "Full screen")), [](UAntUserSettings& U) { return U.GetFullscreenMode() != EWindowMode::Windowed; },
			[](UAntUserSettings& U) { U.SetFullscreenMode(EWindowMode::WindowedFullscreen); U.SetScreenResolution(U.GetDesktopResolution()); U.MarkWindow(); }));
		static const FIntPoint Sizes[] = { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080) };
		for (const FIntPoint& Size : Sizes)
			Window.Add(Pick([Size] { return FString::Printf(TEXT("%d × %d"), Size.X, Size.Y); },
				[Size](UAntUserSettings& U) { return U.GetFullscreenMode() == EWindowMode::Windowed && U.GetScreenResolution() == Size; },
				[Size](UAntUserSettings& U) { U.SetFullscreenMode(EWindowMode::Windowed); U.SetScreenResolution(Size); U.MarkWindow(); }));

		static const int32 Fps[] = { 30, 60, 120, 0 };
		for (const int32 N : Fps)
			Limits.Add(Pick([N] { return N > 0 ? FString::Printf(TEXT("%d"), N) : FString(AE_STR("Keine", "None")); },
				[N](UAntUserSettings& U) { return FMath::RoundToInt(U.GetFrameRateLimit()) == N; },
				[N](UAntUserSettings& U) { U.SetFrameRateLimit((float)N); U.MarkTouched(); }));

		Sync.Add(Pick(Str(AE_TEXT("Aus", "Off")), [](UAntUserSettings& U) { return !U.IsVSyncEnabled(); }, [](UAntUserSettings& U) { U.SetVSyncEnabled(false); U.MarkTouched(); }));
		Sync.Add(Pick(Str(AE_TEXT("An", "On")), [](UAntUserSettings& U) { return U.IsVSyncEnabled(); }, [](UAntUserSettings& U) { U.SetVSyncEnabled(true); U.MarkTouched(); }));

		static const int32 Percent[] = { 0, 50, 60, 75, 100 };
		for (const int32 N : Percent)
			Scales.Add(Pick([N] { return N > 0 ? FString::Printf(TEXT("%d %%"), N) : FString(TEXT("Auto")); },
				[N](UAntUserSettings& U) { return U.GetRenderScale() == N; }, [N](UAntUserSettings& U) { U.SetRenderScale(N); }));

		Places.Add(Pick(Str(AE_TEXT("Zimmer", "Room")), [](UAntUserSettings& U) { return !U.IsNature(); }, [](UAntUserSettings& U) { U.SetNature(false); }));
		Places.Add(Pick(Str(AE_TEXT("Natur", "Nature")), [](UAntUserSettings& U) { return U.IsNature(); }, [](UAntUserSettings& U) { U.SetNature(true); }));

		static const int32 LegCounts[] = { 40, 80, 120, 150, 300 };
		for (const int32 N : LegCounts)
			Legs.Add(Pick([N] { return FString::Printf(TEXT("%d"), N); },
				[N](UAntUserSettings& U) { return U.GetLegAnts() == N; }, [N](UAntUserSettings& U) { U.SetLegAnts(N); }));

		struct FBudget { FAntText Name; float Ms; };
		static const FBudget Work[] = { { AE_TEXT("Flüssiges Bild", "Smooth image"), 10.f }, { AE_TEXT("Ausgewogen", "Balanced"), 13.f }, { AE_TEXT("Mehr Tempo", "More speed"), 20.f } };
		for (const FBudget& B : Work)
		{
			const float Ms = B.Ms;
			Budgets.Add(Pick(Str(B.Name), [Ms](UAntUserSettings& U) { return FMath::IsNearlyEqual(U.GetSimBudget(), Ms); }, [Ms](UAntUserSettings& U) { U.SetSimBudget(Ms); }));
		}

		return SNew(SScrollBox)
			+ SScrollBox::Slot()[AntMenu::Row([] { return S() && S()->Preset() < 0 ? FString(AE_STR("Gesamtstufe: eigene", "Overall quality: custom")) : FString(AE_STR("Gesamtstufe", "Overall quality")); },
				Str(AE_TEXT("Stellt alles unter „Bild“ und „Ameisen“ auf einmal. Niedrig ist für schwache Grafikkarten.", "Sets everything under Image and Ants at once. Low is for weak graphics cards.")), AntMenu::Choices(Presets))]
			+ SScrollBox::Slot()[AntMenu::Text([this] { return PC.IsValid() ? AE_FMT("Gerade: %.0f Bilder pro Sekunde", "Right now: %.0f frames per second", PC->Fps) : FString(); }, 10, 0.7f)]

			+ SScrollBox::Slot()[Heading(AE_TEXT("Anzeige", "Display"))]
			+ SScrollBox::Slot()[AntMenu::Row(Str(AE_TEXT("Fenster", "Window")), Str(AE_TEXT("Wirkt nur im fertigen Spiel, nicht im Editor.", "Only works in the finished game, not in the editor.")), AntMenu::Choices(Window))]
			+ SScrollBox::Slot()[AntMenu::Row(Str(AE_TEXT("Höchstens Bilder pro Sekunde", "Frame rate limit")), Str(AE_TEXT("Eine Grenze hält den PC leiser und kühler.", "A limit keeps your PC quieter and cooler.")), AntMenu::Choices(Limits))]
			+ SScrollBox::Slot()[AntMenu::Row(Str(AE_TEXT("VSync", "VSync")), Str(AE_TEXT("Verhindert zerrissene Bilder bei Bewegung.", "Prevents screen tearing in motion.")), AntMenu::Choices(Sync))]

			+ SScrollBox::Slot()[Heading(AE_TEXT("Bild", "Image"))]
			+ SScrollBox::Slot()[AntMenu::Row(Str(AE_TEXT("Umgebung", "Surroundings")), Str(AE_TEXT("Natur zeigt das Terrarium wie draußen im Wald, mit Sonne durch Blätter.", "Nature shows the terrarium as if outdoors in a forest, with sunlight through leaves.")), AntMenu::Choices(Places))]
			+ SScrollBox::Slot()[AntMenu::Row(Str(AE_TEXT("Innere Auflösung", "Render resolution")), Str(AE_TEXT("Weniger bringt viel Tempo, das Bild wird etwas weicher.", "Lower is much faster, the image gets a little softer.")), AntMenu::Choices(Scales))]
			+ SScrollBox::Slot()[LevelRow(AE_TEXT("Licht und Spiegelungen", "Lighting and reflections"), AE_TEXT("Niedrig schaltet das indirekte Licht ab, dunkle Stellen sehen dann flacher aus.", "Low turns off indirect lighting, which makes dark areas look flatter."), EAntGrafik::Licht)]
			+ SScrollBox::Slot()[LevelRow(AE_TEXT("Schatten", "Shadows"), AE_TEXT("Schärfe und Weichheit der Schatten.", "How sharp and soft shadows are."), EAntGrafik::Schatten)]
			+ SScrollBox::Slot()[LevelRow(AE_TEXT("Texturen", "Textures"), AE_TEXT("Braucht vor allem Speicher der Grafikkarte.", "Mainly uses graphics card memory."), EAntGrafik::Texturen)]
			+ SScrollBox::Slot()[LevelRow(AE_TEXT("Kantenglättung", "Anti-aliasing"), AE_TEXT("Höher flimmert weniger, vor allem an Beinen und Fühlern.", "Higher flickers less, especially on legs and antennae."), EAntGrafik::Kanten)]
			+ SScrollBox::Slot()[LevelRow(AE_TEXT("Effekte", "Effects"), AE_TEXT("Unschärfe, Leuchten und Feinheiten der Oberflächen.", "Blur, glow and fine surface detail."), EAntGrafik::Effekte)]

			+ SScrollBox::Slot()[Heading(AE_TEXT("Ameisen", "Ants"))]
			+ SScrollBox::Slot()[AntMenu::Row(Str(AE_TEXT("Ameisen mit bewegten Beinen", "Ants with moving legs")), Str(AE_TEXT("Die nächsten an der Kamera. Entlastet Prozessor und Grafikkarte.", "Those closest to the camera. Fewer means less work for processor and graphics card.")), AntMenu::Choices(Legs))]
			+ SScrollBox::Slot()[AntMenu::Row(Str(AE_TEXT("Zeitraffer", "Time lapse")), Str(AE_TEXT("Wie viel Rechenzeit die Kolonie je Bild bekommt.", "How much computing time the colony gets per frame.")), AntMenu::Choices(Budgets))]

			+ SScrollBox::Slot().Padding(FMargin(0, 14, 0, 0)).HAlign(HAlign_Left)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[AntMenu::Button(Str(AE_TEXT("Passend zu diesem PC einstellen", "Adjust to this PC")), [this] { if (S() && PC.IsValid()) S()->AutoDetect(PC->GetWorld()); })]
				+ SHorizontalBox::Slot().AutoWidth()[AntMenu::Button(Str(AE_TEXT("Grafik zurücksetzen", "Reset graphics")), [this] { Change([](UAntUserSettings& U) { U.ResetAll(); }); })]
			];
	}

	TSharedRef<SWidget> TonTab()
	{
		auto Slider = [](const FAntText& Name, const FAntText& Hint, EAntVolume Which)
		{
			return AntMenu::Row(Str(Name), Str(Hint), AntMenu::Percent([Which] { return UAntSound::Volume(Which); }, [Which](float V) { UAntSound::SetVolume(Which, V); }));
		};
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Slider(AE_TEXT("Gesamtlautstärke", "Master volume"), AE_TEXT("Alles zusammen.", "Everything together."), EAntVolume::Gesamt)]
			+ SVerticalBox::Slot().AutoHeight()[Slider(AE_TEXT("Geräusche", "Sounds"), AE_TEXT("Zimmer, Wind und Grillen in warmen Nächten.", "The room, wind and crickets on warm nights."), EAntVolume::Geraeusche)]
			+ SVerticalBox::Slot().AutoHeight()[Slider(AE_TEXT("Musik", "Music"), AE_TEXT("Ruhige Stücke mit langen Pausen dazwischen.", "Calm pieces with long pauses in between."), EAntVolume::Musik)]
			+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 14, 0, 0)).HAlign(HAlign_Left)
			[AntMenu::Button(Str(AE_TEXT("Ton zurücksetzen", "Reset sound")), [] { UAntSound::ResetVolumes(); })];
	}
	TSharedRef<SWidget> SpracheTab()
	{
		TArray<AntMenu::FChoice> List;
		List.Add({ [] { return FString(TEXT("Deutsch")); }, [] { return !AntLang::IsEnglish(); }, [this] { if (PC.IsValid()) PC->SetLanguage(false); } });
		List.Add({ [] { return FString(TEXT("English")); }, [] { return AntLang::IsEnglish(); }, [this] { if (PC.IsValid()) PC->SetLanguage(true); } });
		return AntMenu::Row(Str(AE_TEXT("Sprache", "Language")), Str(AE_TEXT("Gilt sofort für alle Texte und Untertitel.", "Applies to all text and subtitles right away.")), AntMenu::Choices(List));
	}

	/// Wer und was im Spiel steckt. Quellen: Rohdaten/Texturen/QUELLEN_*.md, Rohdaten/Ton/LIZENZEN.md; bei neuen fremden Teilen hier ergänzen.
	TSharedRef<SWidget> UeberTab()
	{
		TSharedRef<SScrollBox> Box = SNew(SScrollBox);
		auto Line = [&Box](TFunction<FString()> F, int32 Size = 10) { Box->AddSlot().Padding(FMargin(0, 3, 12, 3))[AntMenu::Text(F, Size, 0.8f)]; };
		Line([] { return AE_FMT("AntsEverywhere, Version %s", "AntsEverywhere, version %s", *AAntPlayerController::GameVersion()); }, 12);
		Line(Str(AE_TEXT("Ein Terrarium mit einer Kolonie der Schwarzen Wegameise (Lasius niger). Graben, Futtersuche, Brutpflege und Jahreslauf richten sich nach veröffentlichten Studien.",
			"A terrarium with a colony of the black garden ant (Lasius niger). Digging, foraging, brood care and the yearly cycle follow published studies.")));
		Box->AddSlot()[Heading(AE_TEXT("Ameisen", "Ants"))];
		// Pflichtangabe (CC BY 4.0, Tools/IntroLab/kino/scan/QUELLE.md), in beiden Sprachen im gleichen Wortlaut
		Line([] { return FString(TEXT("Ant model based on micro-CT scan CASENT0745066 (Lasius niger) by J. Katzke et al., Antscan, KIT and OIST, 2025, doi.org/10.35097/aafvmfcce5xub3pp, CC BY 4.0 (creativecommons.org/licenses/by/4.0), modified.")); });
		Box->AddSlot()[Heading(AE_TEXT("Pflanzen, Steine, Holz und Zimmer", "Plants, stones, wood and room"))];
		Line(Str(AE_TEXT("Foto-Scans und Fotos von Poly Haven (polyhaven.com), Lizenz CC0.", "Photo scans and photos from Poly Haven (polyhaven.com), CC0 license.")));
		Box->AddSlot()[Heading(AE_TEXT("Musik und Geräusche", "Music and sounds"))];
		Line(Str(AE_TEXT("Musik: mit KI erzeugt (Google Flow Music). Geräusche: für dieses Spiel berechnet.", "Music: made with AI (Google Flow Music). Sounds: computed for this game.")));
		Box->AddSlot()[Heading(TEXT("Unreal Engine"))];
		// Pflichtangabe aus der Unreal-Lizenz (Wortlaut vor dem Verkauf mit unrealengine.com/eula abgleichen), darum in beiden Sprachen im englischen Wortlaut
		Line([] { return FString(TEXT("AntsEverywhere uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.")); });
		Line([] { return FString(TEXT("Unreal® Engine, Copyright 1998 - 2026, Epic Games, Inc. All rights reserved.")); });
		return Box;
	}

	void Construct(const FArguments& Args)
	{
		PC = Args._Owner;
		SetVisibility(EVisibility::SelfHitTestInvisible);

		struct FTab { FAntText Name; bool bReady; TSharedRef<SWidget> Body; };
		const FTab Tabs[] = {
			{ AE_TEXT("Grafik", "Graphics"), true, GrafikTab() },
			{ AE_TEXT("Ton", "Sound"), true, TonTab() },
			{ TEXT("Sprache / Language"), true, SpracheTab() }, // in beiden Sprachen, damit man sie immer findet
			{ AE_TEXT("Über das Spiel", "About"), true, UeberTab() },
		};
		TSharedRef<SHorizontalBox> Heads = SNew(SHorizontalBox);
		TSharedRef<SVerticalBox> Bodies = SNew(SVerticalBox);
		const int32 NumTabs = UE_ARRAY_COUNT(Tabs);
		for (int32 i = 0; i < NumTabs; i++)
		{
			if (!Tabs[i].bReady) continue;
			Heads->AddSlot().AutoWidth()[AntMenu::Button(Str(Tabs[i].Name), [this, i] { Tab = i; }, [this, i] { return Tab == i; })];
			Bodies->AddSlot().FillHeight(1.f)
			[
				SNew(SBox).Visibility_Lambda([this, i] { return Tab == i ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[Tabs[i].Body]
			];
		}

		ChildSlot
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(20, 20))
		[
			SNew(SBorder)
			.Visibility_Lambda([this] { return PC.IsValid() && PC->bShowSettings ? EVisibility::Visible : EVisibility::Collapsed; })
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
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[AntMenu::Text(Str(AE_TEXT("Einstellungen", "Settings")), 20, 0.95f, true)]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[AntMenu::Button(Str(AE_TEXT("Schließen (O)", "Close (O)")), [this] { if (PC.IsValid()) PC->bShowSettings = false; })]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 10, 0, 8))[Heads]
					+ SVerticalBox::Slot().FillHeight(1.f)[Bodies]
				]
			]
		];
	}
};

TSharedRef<SWidget> MakeAntSettingsMenu(TWeakObjectPtr<AAntPlayerController> Owner)
{
	return SNew(SAntSettingsMenu).Owner(Owner);
}
