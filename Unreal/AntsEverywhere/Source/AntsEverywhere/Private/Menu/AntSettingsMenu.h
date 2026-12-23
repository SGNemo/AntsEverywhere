// Einstellungsmenü (Slate): Reiter Grafik, Ton, Sprache. Öffnen mit O, aus dem Startmenü oder dem Bedienfeld.
#pragma once
#include "CoreMinimal.h"

class AAntPlayerController;
class SWidget;

TSharedRef<SWidget> MakeAntSettingsMenu(TWeakObjectPtr<AAntPlayerController> Owner);
