// Hilfe (Slate): Übersicht aller Tasten und Ansichten (H, auch im Startmenü) und die kurzen Hinweise beim ersten Spielen.
#pragma once
#include "CoreMinimal.h"

class AAntPlayerController;
class SWidget;

TSharedRef<SWidget> MakeAntHelp(TWeakObjectPtr<AAntPlayerController> Owner);
