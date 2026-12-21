// Feste Umgebung: Futterstellen, Wasser, Blattlauspflanze, Wärme (Paket H).
// Gehört zu SimWorld: Init einmal, ScheduleTick jeden Tick (Reihenfolge siehe SimWorld::ScheduleTicks).
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/HabitatSettings.h"

namespace AntSim
{
    class SimWorld;

    /// Ein fester Gegenstand im Terrarium. Lage und Größe in Zellen (Sim-Achsen), wie Ant::cell.
    struct HabitatItem
    {
        static constexpr int None = 0;
        static constexpr int SugarWater = 1; // Zuckerwasser-Schale
        static constexpr int Protein = 2;    // Eiweiß (Fruchtfliegen)
        static constexpr int Water = 3;      // Wasserschale
        static constexpr int Plant = 4;      // Pflanze mit Blattläusen
        static constexpr int Lamp = 5;       // Wärmelampe

        int kind = None;
        float3 pos;            // Mitte am Boden (Zelle)
        float3 half;           // halbe Ausdehnung (Zellen)
        float amount = 0.0f;   // Vorrat (µl oder mg); endless = geht nie aus
        bool endless = true;
    };

    class ANTSIM_API Habitat
    {
    public:
        static constexpr int MaxItems = 16;
        NativeArray<HabitatItem> Items; // kind None = Platz frei
        /// Wärme an dieser Zelle in °C. Bis Paket H fertig ist: Temperatur nach Tiefe wie bisher.
        float TemperatureAt(const SimWorld& w, int3 cell) const;
        void Init(SimWorld& w);
        void ScheduleTick(SimWorld& w, float tickSeconds);
        void Dispose();
    };
}
