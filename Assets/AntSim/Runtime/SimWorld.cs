using System;
using Unity.Jobs;

namespace AntSim
{
    /// <summary>
    /// Die ganze Simulation ohne Grafik: Boden (Sandphysik) + Ameisen (Verhalten).
    /// Braucht nichts aus UnityEngine. Unity (AntSimulation) und das Test-Werkzeug rufen genau diesen Code auf.
    ///
    /// Ablauf je Tick (0,05 s):
    ///   1. alle 10 Ticks: Höhenkarte des Bodens erneuern
    ///   2. Ameisen: lesen den Boden, nehmen/legen Körner über SoilEdit
    ///   3. Sandphysik: Körner fallen/rutschen, Erde bricht ein, Feuchte
    /// Gleiche Nest-Nummer (seed) und gleiche Einstellungen ergeben immer genau dasselbe Nest.
    /// </summary>
    public sealed class SimWorld : IDisposable
    {
        public const float TickSeconds = 0.05f;   // feste Simulations-Schrittweite (20 Ticks pro Sekunde)

        public SoilSystem Soil { get; } = new SoilSystem();
        public AntSystem Ants { get; } = new AntSystem();
        /// <summary>Bewegungsschicht: Gang (Laufphasen, Stopps, Putzen, Begegnungen) und Körper fürs Zeichnen.</summary>
        public AntMotion Motion { get; } = new AntMotion();

        public uint Seed { get; private set; }
        public long Tick { get; private set; }
        public double SimulatedSeconds => Tick * (double)TickSeconds;
        public bool Initialized { get; private set; }

        public void Init(SoilSettings soilSettings, AntSettings antSettings, uint seed, MotionSettings motionSettings = null)
        {
            Dispose();
            Seed = seed;
            Tick = 0;
            Soil.Init(soilSettings, seed);
            Ants.Init(antSettings, Soil, seed);
            Motion.Init(motionSettings, Ants.Ants.Length, seed);
            Ants.GaitSpeed = Motion.Speed;
            Soil.UpdateHeightMapNow();
            Soil.MarkAllDirty();
            Initialized = true;
        }

        /// <summary>Plant ticks Schritte als Jobs ein. Danach Complete() und AfterTicks() aufrufen (oder gleich Step nutzen).</summary>
        public JobHandle ScheduleTicks(int ticks, JobHandle h = default)
        {
            for (int t = 0; t < ticks; t++)
            {
                Tick++;
                if (Tick % 10 == 0) // Geländehöhe ändert sich langsam
                    h = Soil.ScheduleHeightMap(h);
                h = Motion.ScheduleTick(TickSeconds, Ants, Soil, h);
                // Hunger und Futter aus der Bewegungsschicht an das Verhalten (Futtersuche, Rekrutierung)
                Ants.Food = Motion.Food.Food;
                Ants.FoodSources = Motion.Food.Sources;
                Ants.FoodOn = Motion.Food.Settings != null && Motion.Food.Settings.enabled;
                Ants.CropCapacity = Motion.Food.Settings != null ? Motion.Food.Settings.cropCapacity : 0.6f;
                h = Ants.ScheduleTick(Tick, TickSeconds, Soil, h);
                h = Soil.ScheduleTick(Tick, TickSeconds, h);
            }
            return h;
        }

        /// <summary>Nach dem Abschluss der Jobs: Werte nachführen, die zwischen den Frames gelten (Grab-Stopp).</summary>
        public void AfterTicks() => Ants.AfterTicks();

        /// <summary>Rechnet ticks Schritte und wartet, bis sie fertig sind.</summary>
        public void Step(int ticks)
        {
            if (!Initialized || ticks <= 0) return;
            ScheduleTicks(ticks).Complete();
            AfterTicks();
        }

        public void Dispose()
        {
            Initialized = false;
            Motion.Dispose();
            Ants.Dispose();
            Soil.Dispose();
        }
    }
}
