#include "antsim/Traffic.h"

namespace AntSim
{
    void TrafficCountJob::Execute()
    {
        // Nur die Felder vom letzten Mal abziehen statt das ganze Raster zu leeren (wenige tausend Ameisen, 0,5 Mio. Felder)
        for (int i = 0; i < ants.Length(); i++)
        {
            int k = at[i];
            if (k >= 0 && count[k] > 0) count[k] = (byte)(count[k] - 1);
            at[i] = -1;
        }
        for (int i = 0; i < ants.Length(); i++)
        {
            const Ant& a = ants[i];
            if (a.state == AntState::Unborn) continue;
            int k = tg.Index(a.cell);
            if (count[k] < 255) { count[k] = (byte)(count[k] + 1); at[i] = k; }
        }
    }
}
