#include "antsim/SimWorld.h"

namespace AntSim
{
    void SimWorld::Init(SoilSettings* soilSettings, AntSettings* antSettings, uint seed, MotionSettings* motionSettings)
    {
        Dispose();
        Seed = seed;
        Tick = 0;
        Soil.Init(soilSettings, seed);
        Ants.Init(antSettings, &Soil, seed);
        Motion.Init(motionSettings, Ants.Ants.Length(), seed);
        Ants.GaitSpeed = Motion.Speed;
        Soil.UpdateHeightMapNow();
        Soil.MarkAllDirty();
        Initialized = true;
    }

    void SimWorld::ScheduleTicks(int ticks)
    {
        for (int t = 0; t < ticks; t++)
        {
            Tick++;
            if (Tick % 10 == 0) // Geländehöhe ändert sich langsam
                Soil.ScheduleHeightMap();
            Motion.ScheduleTick(TickSeconds, &Ants, &Soil);
            // Hunger und Futter aus der Bewegungsschicht an das Verhalten (Futtersuche, Rekrutierung)
            Ants.Food = Motion.Food.Food;
            Ants.FoodSources = Motion.Food.Sources;
            Ants.FoodOn = Motion.Food.Settings != nullptr && Motion.Food.Settings->enabled;
            Ants.CropCapacity = Motion.Food.Settings != nullptr ? Motion.Food.Settings->cropCapacity : 0.6f;
            Ants.ScheduleTick(Tick, TickSeconds, &Soil);
            Soil.ScheduleTick(Tick, TickSeconds);
        }
    }

    void SimWorld::AfterTicks() { Ants.AfterTicks(); }

    void SimWorld::Step(int ticks)
    {
        if (!Initialized || ticks <= 0) return;
        ScheduleTicks(ticks);
        AfterTicks();
    }

    void SimWorld::Dispose()
    {
        Initialized = false;
        Motion.Dispose();
        Ants.Dispose();
        Soil.Dispose();
    }

    void SimWorld::RefreshParams() { Soil.RefreshParams(); Ants.RefreshParams(); Motion.RefreshParams(); }
}
