// Startmenü, Untertitel, Blende und Bedienung des Reagenzglases (Slate). Liegt über allem, lässt Mausklicks neben den Knöpfen durch.
#pragma once
#include "CoreMinimal.h"

class AAntPlayerController;
class SWidget;

TSharedRef<SWidget> MakeAntIntroHud(TWeakObjectPtr<AAntPlayerController> Owner);
