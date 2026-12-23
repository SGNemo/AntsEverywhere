#include "ue_stub.h"

enum EConsoleVariableFlagsStub { ECVF_SetByCode };
struct IConsoleVariable { void Set(float, int) {} float GetFloat() const { return 0; } FString GetString() const { return {}; } };
