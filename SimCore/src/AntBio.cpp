#include "antsim/AntBio.h"

namespace AntSim
{
    AntBio BioTickJob::Fresh(uint seed, int i, long long tick, float ageDays)
    {
        Random rng(math::hash(uint2(math::hash(uint2(seed, (uint)i)), (uint)tick)) | 1u);
        AntBio b;
        b.alive = 1;
        b.ageDays = ageDays;
        b.desiredVolume = rng.NextFloat(0.64f, 0.90f);
        b.home = int3(0, 0, 0);
        return b;
    }

    void BioTickJob::Execute(int i)
    {
        AntBio b = bio[i];
        if (ants[i].state == AntState::Unborn)
        {
            if (b.alive != 0) bio[i] = AntBio(); // gestorben: Platz frei
            return;
        }
        if (b.alive == 0) { bio[i] = Fresh(seed, i, tick, 0.0f); return; }
        b.ageDays += days;
        bio[i] = b;
    }
}
