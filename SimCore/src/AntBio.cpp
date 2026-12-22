#include "antsim/AntBio.h"
#include "antsim/AntJobs.h"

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
        if (homeDays > 0.0f && i > 0) MoveHome(b, i);
        bio[i] = b;
    }

    void BioTickJob::MoveHome(AntBio& b, int i) const
    {
        const Ant& a = ants[i];
        if (AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) return; // draußen zählt nicht
        if (math::all(b.home == int3(0, 0, 0))) { b.home = a.cell; return; }
        float k = 1.0f - math::exp(-days / homeDays);
        Random rng(math::hash(uint2(math::hash(uint2(seed ^ 0x48E1u, (uint)i)), (uint)tick)) | 1u);
        float3 to = float3(a.cell - b.home) * k;
        float rx = rng.NextFloat();
        float ry = rng.NextFloat();
        float rz = rng.NextFloat();
        b.home += int3((int)math::floor(to.x + rx), (int)math::floor(to.y + ry), (int)math::floor(to.z + rz));
    }
}
