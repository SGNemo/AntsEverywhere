// Ergänzungen zu umath.h für AntNestJobs (Unity.Mathematics-Funktionen, die umath.h noch nicht hat).
#pragma once
#include <cstdint>
#include "antsim/umath.h"

namespace AntSim
{
    namespace math
    {
        // math.max/min(long, long) wie Unity.Mathematics
        inline int64_t max(int64_t x, int64_t y) { return x > y ? x : y; }
        inline int64_t min(int64_t x, int64_t y) { return x < y ? x : y; }
    }
}
