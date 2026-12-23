#pragma once
#include "ue_stub.h"
struct FConfigCacheIni
{
	void SetString(const TCHAR*, const TCHAR*, const TCHAR*, const FString&);
	bool GetString(const TCHAR*, const TCHAR*, FString&, const FString&) const;
	void Flush(bool, const FString&);
};
extern FConfigCacheIni* GConfig;
extern FString GGameUserSettingsIni;
