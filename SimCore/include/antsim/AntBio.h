// Körperzustand je Ameise, der über die Bewegung hinausgeht (Studien-Dokument, Abschnitt "Zustand je Tier").
// Eigenes Array statt neuer Felder in Ant, weil das Layout von Ant an ColonyLab gebunden ist.
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/AntSettings.h"
#include "antsim/ColonyClock.h"

namespace AntSim
{
    struct AntBio
    {
        byte alive = 0;          // 1 = geschlüpft und erfasst (0 = Platz frei oder noch Brut)
        byte goal = 0;           // wohin die Sammlerin will: 0 = nichts Bestimmtes, sonst 1 + Nummer in Habitat::Items
        ushort visits = 0;       // Besuche an der gemerkten Stelle (Ortsgedächtnis)
        float ageDays = 0.0f;    // Alter in Kolonietagen
        float fat = 8.0f;        // Fettreserve in J (8 innen, 2,5 Sammlerin)
        float water = 1.0f;      // Wasserhaushalt 0..1
        float excite = 0.0f;     // Erregung 0..1 (Alarm, Rekrutierung)
        float spores = 0.0f;     // Sporenlast (0 = sauber)
        float desiredVolume = 0.77f; // Wunschvolumen im Kropf in µl (0,64–0,90)
        float strain = 0.0f;     // bleibender Schaden durch zu viel Eiweiß (Zuschlag auf das Sterberisiko, YearRules::DietStrain)
        float trips = 0.0f;      // Zahl der Sammelflüge draußen
        int3 home;               // Heimatzone (Zelle): gleitende Mitte ihres Aufenthalts im Nest, (0,0,0) = noch keine
    };

    /// Alle 20 Ticks: Alter weiterzählen, frisch geschlüpfte Tiere mit eigenen Werten anlegen, Tote freigeben.
    struct ANTSIM_API BioTickJob
    {
        static constexpr int Every = 20;
        float days = 0.0f;       // Kolonietage seit dem letzten Aufruf
        uint seed = 0;
        long long tick = 0;
        NativeArray<Ant> ants;   // [ReadOnly]
        NativeArray<AntBio> bio;

        float homeDays = 3.0f;   // so viele Kolonietage wirkt der Aufenthalt nach (tasks.homeDays), 0 = keine Heimatzone
        GridInfo grid{};
        NativeArray<int> heightMap;     // [ReadOnly]
        NativeArray<int> initialHeight; // [ReadOnly]

        void Execute(int i);
        /// Heimatzone nachführen (nur im Nest). Ganze Zellen: den Rest entscheidet der Zufall, so stimmt es im Mittel.
        void MoveHome(AntBio& b, int i) const;
        /// Anfangswerte eines Tieres (gleiche Zahlen je seed, Tier und Zeitpunkt).
        static AntBio Fresh(uint seed, int i, long long tick, float ageDays);
    };
}
