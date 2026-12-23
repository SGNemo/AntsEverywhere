// Bausteine für Menüs (Slate): Zeile mit Beschriftung, Auswahlknöpfe, Schieber, Häkchen.
#pragma once
#include "CoreMinimal.h"
#include "AntSound.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace AntMenu
{
	inline FSlateFontInfo Font(int32 Size, bool bBold = false) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }

	inline TSharedRef<SWidget> Text(TFunction<FString()> F, int32 Size = 10, float Bright = 0.85f, bool bBold = false)
	{
		return SNew(STextBlock).Text_Lambda([F] { return FText::FromString(F()); }).Font(Font(Size, bBold))
			.ColorAndOpacity(FLinearColor(Bright, Bright, Bright)).AutoWrapText(true);
	}

	inline TSharedRef<SWidget> Button(TFunction<FString()> Name, TFunction<void()> F, TFunction<bool()> Active = nullptr)
	{
		return SNew(SBox).Padding(FMargin(0, 0, 4, 0))
		[
			SNew(SButton)
			.IsFocusable(false) // sonst landen Tasten nach einem Klick beim Knopf statt im Spiel
			.ContentPadding(FMargin(9, 4))
			.ButtonColorAndOpacity_Lambda([Active] { return (Active && Active()) ? FLinearColor(0.25f, 0.5f, 0.2f) : FLinearColor(0.2f, 0.2f, 0.2f, 0.95f); })
			.OnClicked_Lambda([F] { UAntSound::Click(); F(); return FReply::Handled(); })
			[SNew(STextBlock).Text_Lambda([Name] { return FText::FromString(Name()); }).Font(Font(10))]
		];
	}

	/// Beschriftung links (mit kleiner Erklärung darunter), Bedienung rechts.
	inline TSharedRef<SWidget> Row(TFunction<FString()> Name, TFunction<FString()> Hint, const TSharedRef<SWidget>& Control)
	{
		return SNew(SBox).Padding(FMargin(0, 5))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(290.f).Padding(FMargin(0, 0, 14, 0))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Text(Name, 11, 0.92f)]
					+ SVerticalBox::Slot().AutoHeight()[Text(Hint, 8, 0.6f)]
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Control]
		];
	}

	struct FChoice
	{
		TFunction<FString()> Name;
		TFunction<bool()> Active;
		TFunction<void()> Pick;
	};

	inline TSharedRef<SWidget> Choices(const TArray<FChoice>& List)
	{
		TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);
		for (const FChoice& C : List) Box->AddSlot().AutoWidth()[Button(C.Name, C.Pick, C.Active)];
		return Box;
	}

	/// Schieber 0..1 mit Prozentzahl daneben.
	inline TSharedRef<SWidget> Percent(TFunction<float()> Get, TFunction<void(float)> Set)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SSlider).IsFocusable(false).Value_Lambda([Get] { return Get(); }).OnValueChanged_Lambda([Set](float V) { Set(V); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(10, 0, 0, 0))
			[
				SNew(SBox).WidthOverride(48.f)[Text([Get] { return FString::Printf(TEXT("%d %%"), FMath::RoundToInt(Get() * 100.f)); })]
			];
	}
}
