#include "AntLang.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include <atomic>

namespace
{
	std::atomic<bool> GAntEnglish{ false };
	const TCHAR* const LangSection = TEXT("AntsEverywhere");
	const TCHAR* const LangKey = TEXT("Sprache");
}

bool AntLang::IsEnglish() { return GAntEnglish.load(std::memory_order_relaxed); }

void AntLang::SetEnglish(bool bEnglish)
{
	GAntEnglish.store(bEnglish, std::memory_order_relaxed);
	if (!GConfig) return;
	GConfig->SetString(LangSection, LangKey, bEnglish ? TEXT("en") : TEXT("de"), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AntLang::Load()
{
	FString Code;
	if (!FParse::Value(FCommandLine::Get(), TEXT("Sprache="), Code)
		&& !(GConfig && GConfig->GetString(LangSection, LangKey, Code, GGameUserSettingsIni)))
		Code = FPlatformMisc::GetDefaultLanguage();
	GAntEnglish.store(!Code.StartsWith(TEXT("de")), std::memory_order_relaxed);
}
