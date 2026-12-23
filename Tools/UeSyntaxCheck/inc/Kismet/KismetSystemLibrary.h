#pragma once
#include "ue_stub.h"
namespace EQuitPreference { enum Type { Quit, Background }; }
struct UKismetSystemLibrary { static void QuitGame(const UEAny&, const UEAny&, EQuitPreference::Type, bool) {} };
