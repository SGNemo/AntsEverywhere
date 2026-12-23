// Sprache der sichtbaren Texte: Deutsch und Englisch stehen im Code nebeneinander, beide immer zusammen ändern.
//   AE_TEXT("Schatten", "Shadows")        feste Beschriftung (Knopf, Überschrift, Häkchen), wechselt sofort beim Umschalten
//   AE_STR("an", "on")                    Text in der eingestellten Sprache, const TCHAR*
//   AE_FMT("%d Tage", "%d days", N)       wie FString::Printf, beide Formate brauchen dieselben Werte in derselben Reihenfolge
// Log- und Konsolentexte bleiben deutsch. Prüfung auf vergessene Texte: Tools/Sprache/pruefen.py
#pragma once
#include "CoreMinimal.h"

namespace AntLang
{
	ANTSEVERYWHERE_API bool IsEnglish();
	/// Umschalten und merken. Aus dem Spiel über AAntPlayerController::SetLanguage, das räumt auch alte Meldungen weg.
	ANTSEVERYWHERE_API void SetEnglish(bool bEnglish);
	/// Beim Spielstart: -Sprache=de|en, sonst gemerkte Wahl, sonst Sprache von Windows (Deutsch, alles andere Englisch).
	ANTSEVERYWHERE_API void Load();

	inline const TCHAR* Pick(const TCHAR* InDe, const TCHAR* InEn) { return IsEnglish() ? InEn : InDe; }
}

/// Eine Beschriftung in beiden Sprachen. Aus einem einzelnen Text gebaut ist sie in beiden gleich (Zahlen, Namen).
struct FAntText
{
	FText De, En;

	FAntText() {}
	FAntText(const TCHAR* Both) : De(FText::FromString(Both)), En(De) {}
	FAntText(const FString& Both) : De(FText::FromString(Both)), En(De) {}
	FAntText(const FString& InDe, const FString& InEn) : De(FText::FromString(InDe)), En(FText::FromString(InEn)) {}

	const FText& Get() const { return AntLang::IsEnglish() ? En : De; }
	const TCHAR* operator*() const { return *Get().ToString(); }
};

#define AE_TEXT(InDe, InEn) FAntText(FString(TEXT(InDe)), FString(TEXT(InEn)))
#define AE_STR(InDe, InEn) AntLang::Pick(TEXT(InDe), TEXT(InEn))
#define AE_FMT(InDe, InEn, ...) (AntLang::IsEnglish() ? FString::Printf(TEXT(InEn), ##__VA_ARGS__) : FString::Printf(TEXT(InDe), ##__VA_ARGS__))
