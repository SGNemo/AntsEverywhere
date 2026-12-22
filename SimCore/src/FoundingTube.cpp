#include "antsim/FoundingTube.h"

namespace AntSim
{
    void FoundingTube::Init(const YearSettings& s, uint seed, int maxWorkers)
    {
        Colony = ColonyBalance();
        Colony.Found(s, seed, s.founderDay);
        Colony.MaxWorkers = maxWorkers;
        Days = rest = 0.0f;
        next = 1;
        Number();
    }

    void FoundingTube::Number()
    {
        for (ColonyBalance::Item& b : Colony.Brood) if (b.id == 0) b.id = next++;
        for (ColonyBalance::Worker& w : Colony.Workers) if (w.id == 0) w.id = next++;
    }

    void FoundingTube::Advance(float days)
    {
        rest += math::max(0.0f, days);
        while (rest >= Step)
        {
            rest -= Step;
            Colony.Advance(Step);
            Days += Step;
            Number();
        }
    }
}
