// Die ganze Simulation ohne Grafik: Boden (Sandphysik) + Ameisen (Verhalten) + Bewegungsschicht.
// Gegenstück zu Assets/AntSim/Runtime/SimWorld.cs. Unreal und das Werkzeug antsim rufen genau diesen Code auf.
//
// Ablauf je Tick (0,05 s):
//   1. alle 10 Ticks: Höhenkarte des Bodens erneuern
//   2. Bewegungsschicht (Gang, Futter), dann Ameisen: lesen den Boden, nehmen/legen Körner über SoilEdit
//   3. Sandphysik: Körner fallen/rutschen, Erde bricht ein, Feuchte
// Gleiche Nest-Nummer (seed) und gleiche Einstellungen ergeben immer genau dasselbe Nest.
#pragma once
#include "antsim/Api.h"
#include "antsim/SoilSystem.h"
#include "antsim/AntSystem.h"
#include "antsim/AntMotion.h"

namespace AntSim
{
    class ANTSIM_API SimWorld
    {
    public:
        static constexpr float TickSeconds = 0.05f; // feste Simulations-Schrittweite (20 Ticks pro Sekunde)

        SoilSystem Soil;
        AntSystem Ants;
        /// Bewegungsschicht: Gang (Laufphasen, Stopps, Putzen, Begegnungen) und Körper fürs Zeichnen.
        AntMotion Motion;

        uint Seed = 0;
        long long Tick = 0;
        bool Initialized = false;

        double SimulatedSeconds() const { return Tick * (double)TickSeconds; }

        /// Die Einstellungen gehören dem Aufrufer und müssen leben, solange die Welt läuft.
        void Init(SoilSettings* soilSettings, AntSettings* antSettings, uint seed, MotionSettings* motionSettings = nullptr);
        /// Rechnet ticks Schritte (ohne AfterTicks).
        void ScheduleTicks(int ticks);
        /// Nach den Ticks: Werte nachführen, die zwischen den Frames gelten (Grab-Stopp).
        void AfterTicks();
        /// Rechnet ticks Schritte und führt danach AfterTicks aus.
        void Step(int ticks);
        void Dispose();
        /// Geänderte Einstellungen (z. B. per ApplySetting) live übernehmen. Größen (Terrarium, Ameisenzahl) erst nach Init.
        void RefreshParams();
        ~SimWorld() { Dispose(); }
    };
}
