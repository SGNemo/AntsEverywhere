#include "antsim/SimWorld.h"

namespace AntSim
{
    void SimWorld::Init(SoilSettings* soilSettings, AntSettings* antSettings, uint seed, MotionSettings* motionSettings)
    {
        Dispose();
        Seed = seed;
        Tick = 0;
        Soil.Init(soilSettings, seed);
        Habitat.Build(&antSettings->habitat, &Soil); // Schalen und Pflanze stehen vor dem Nest
        Ants.FixedNest = Habitat.On;
        Ants.NestAt = Habitat.Nest;
        Ants.Init(antSettings, &Soil, seed);
        Motion.Init(motionSettings, Ants.Ants.Length(), seed);
        Ants.GaitSpeed = Motion.Speed;
        Ants.World = this;
        if (Habitat.On) Motion.Food.UseHabitat(&Habitat);
        Clock = ColonyClock();
        SettledDay = 0.0;
        Bio = NativeArray<AntBio>(Ants.Ants.Length());
        for (int i = 0; i < Bio.Length(); i++)
        {
            Bio[i] = AntBio();
            if (Ants.Ants[i].state == AntState::Unborn) continue;
            Random rng(math::hash(uint2(seed ^ 0xA5A5u, (uint)i)) | 1u);
            const ColonySettings& c = antSettings->colony;
            Bio[i] = BioTickJob::Fresh(seed, i, 0, rng.NextFloat(c.startWorkerAgeMin, math::max(c.startWorkerAgeMin + 1.0f, c.startWorkerAgeMax)));
        }
        Soil.UpdateHeightMapNow();
        Soil.MarkAllDirty();
        Habitat.Init(*this);
        Foraging.Init(*this);
        Year.Init(*this);
        Hygiene.Init(*this);
        Alarm.Init(*this);
        Initialized = true;
        if (antSettings->connect.connectAtStart) AttachTerrarium();
    }

    float SimWorld::Unrest() const
    {
        const float days = Ants.Settings->tasks.unrestDays;
        return days > 0.0f ? math::exp(-(float)(Clock.day - SettledDay) / days) : 0.0f;
    }

    void SimWorld::ScheduleTicks(int ticks)
    {
        for (int t = 0; t < ticks; t++)
        {
            Tick++;
            Clock.Advance(Ants.Settings->colony, TickSeconds);
            if (Tick % BioTickJob::Every == 0)
            {
                BioTickJob j;
                j.days = Clock.dayStep * BioTickJob::Every; j.seed = Seed; j.tick = Tick; j.ants = Ants.Ants; j.bio = Bio;
                j.homeDays = Ants.Settings->tasks.homeDays; j.grid = Soil.Grid; j.heightMap = Soil.HeightMap; j.initialHeight = Soil.InitialHeight;
                ScheduleParallel(j, Bio.Length(), 256, "BioTickJob");
            }
            Habitat.ScheduleTick(*this, TickSeconds);
            Year.ScheduleTick(*this, TickSeconds);
            if (Tick % 10 == 0) // Geländehöhe ändert sich langsam
                Soil.ScheduleHeightMap();
            Motion.Food.Bio = Bio; Motion.Food.World = this; // Energiebilanz je Tier (Nutrition, bioOn)
            Motion.ScheduleTick(TickSeconds, &Ants, &Soil);
            Ants.Traffic = Motion.Traffic; Ants.TrafficGrid = Motion.TrafficGrid; Ants.TrafficP = Motion.TrafficP(); Ants.TrafficF = Motion.Flow();
            // Hunger und Futter aus der Bewegungsschicht an das Verhalten (Futtersuche, Rekrutierung)
            Ants.Food = Motion.Food.Food;
            Ants.FoodSources = Motion.Food.Sources;
            Ants.FoodOn = Motion.Food.Settings != nullptr && Motion.Food.Settings->enabled;
            Ants.CropCapacity = Motion.Food.Settings != nullptr ? Motion.Food.RefVolume() : 0.6f;
            Foraging.ScheduleTick(*this, TickSeconds);
            Hygiene.ScheduleTick(*this, TickSeconds);
            Alarm.ScheduleTick(*this, TickSeconds);
            if (Ants.SecondEntrance.y >= 0) ScheduleSettlers();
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
        Alarm.Dispose();
        Hygiene.Dispose();
        Year.Dispose();
        Foraging.Dispose();
        Habitat.Dispose();
        if (Bio.IsCreated()) Bio.Dispose();
        Motion.Dispose();
        Ants.Dispose();
        Soil.Dispose();
    }

    void SimWorld::RefreshParams() { Soil.RefreshParams(); Ants.RefreshParams(); Motion.RefreshParams(); }
}
