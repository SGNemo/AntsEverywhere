#pragma once
#include "ue_stub.h"
namespace Scalability { struct FQualityLevels { float ResolutionQuality = 0; }; inline FQualityLevels GetQualityLevels() { return {}; } inline void SetQualityLevels(const FQualityLevels&, bool = false) {} }
