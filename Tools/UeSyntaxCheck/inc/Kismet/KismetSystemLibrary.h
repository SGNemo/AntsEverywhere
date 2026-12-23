#pragma once
#include "ue_stub.h"
namespace EQuitPreference { enum Type { Quit, Background }; }
struct UKismetSystemLibrary { template <class A, class B> static void QuitGame(A*, B*, EQuitPreference::Type, bool) {} };
