// Die ganze Simulation ohne Grafik: Boden (Sandphysik) + Ameisen (Verhalten) + Bewegungsschicht.
// Gegenstück zu Assets/AntSim/Runtime/SimWorld.cs. Unreal und das Werkzeug antsim rufen genau diesen Code auf.
//
// Ablauf je Tick (0,05 s):
//   0. Koloniezeit weiterzählen, Alter (Bio), Umgebung (Habitat), Jahreslauf (Year)
//   1. alle 10 Ticks: Höhenkarte des Bodens erneuern
//   2. Bewegungsschicht (Gang, Futter), Futtersuche, Hygiene, Alarm, dann Ameisen: lesen den Boden, nehmen/legen Körner über SoilEdit
//   3. Sandphysik: Körner fallen/rutschen, Erde bricht ein, Feuchte
// Gleiche Nest-Nummer (seed) und gleiche Einstellungen ergeben immer genau dasselbe Nest.
#pragma once
#include "antsim/Api.h"
#include "antsim/SoilSystem.h"
#include "antsim/AntSystem.h"
#include "antsim/AntMotion.h"
#include "antsim/ColonyClock.h"
#include "antsim/AntBio.h"
#include "antsim/Habitat.h"
#include "antsim/Foraging.h"
#include "antsim/ColonyYear.h"
#include "antsim/Hygiene.h"
#include "antsim/Alarm.h"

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

        /// Zweite Uhr: Koloniezeit in Tagen (Alter, Brut, Verbrauch, Jahreszeit).
        ColonyClock Clock;
        /// Körperzustand je Ameise, gleiche Nummern wie Ants.Ants ([0] = Königin).
        NativeArray<AntBio> Bio;
        // Module zum Studien-Dokument (jedes in eigenen Dateien, mit eigenem Schalter in seinen Einstellungen)
        AntSim::Habitat Habitat;
        AntSim::Foraging Foraging;
        AntSim::ColonyYear Year;
        AntSim::Hygiene Hygiene;
        AntSim::Alarm Alarm;

        uint Seed = 0;
        long long Tick = 0;
        bool Initialized = false;

        double SettledDay = 0.0; // Kolonietag, an dem sie zuletzt in ein neues Becken kam (Start, zweites Terrarium)
        /// Unruhe in ungewohnter Umgebung: 1 gleich nach dem Einsetzen, klingt mit TaskSettings::unrestDays ab.
        float Unrest() const;

        double SimulatedSeconds() const { return Tick * (double)TickSeconds; }

        /// Die Einstellungen gehören dem Aufrufer und müssen leben, solange die Welt läuft.
        void Init(SoilSettings* soilSettings, AntSettings* antSettings, uint seed, MotionSettings* motionSettings = nullptr);
        /// Steckt rechts ein zweites Terrarium an (Glas, frischer Sand, Schlauch knapp über dem Sand), auch mitten im Spiel.
        /// Dieselbe Kolonie kann hinüberlaufen. Zellen und Weltpositionen des ersten bleiben gleich, das Raster wird breiter
        /// (Soil.Grid.gapLo/gapHi/tube*). false = schon angesteckt oder kein Platz.
        bool AttachTerrarium();
        /// Ameisen im Schlauch und im zweiten Terrarium.
        int AntsBeyond() const;
        /// Umzug ins Zweignest: War eine Kundschafterin drüben, ziehen nach und nach weitere Arbeiterinnen durch den Schlauch.
        void ScheduleSettlers();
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
