// Portiert aus Assets/AntSim/Runtime/SoilSettings.cs (bitgleich, siehe SimCore/PORTING.md).
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    /// Einstellungen für Erdblock und Sandphysik. Einheit für Längen: Zentimeter, Zeit: Sekunden.
    /// (Gehört zum Bereich Sandphysik – Ameisenverhalten steht in AntSettings.)
    struct SoilSettings
    {
        // Terrarium (Innenmaß in Zellen, 1 Zelle = cellSize cm)
        float cellSize = 0.1f;          // 1 mm
        int sizeX = 200;     // 20 cm breit
        int sizeY = 260;     // 26 cm hoch (6 cm Luft über der Erde)
        int sizeZ = 120;     // 12 cm tief
        int soilHeight = 200; // 20 cm Erde: echte Nester gehen 14 bis 19 cm tief
        bool roundGlass = false; // rundes Glas (Zylinder) mit gleicher Grundfläche und Höhe statt des Kastens
        float startMoisture = 0.45f;   // [0..1]
        float hillHeight = 11.0f;      // Hügel im Startgelände: hinten links höher, zur Frontscheibe flach (Zellen; 0 = nur sanfte Wellen)

        // Boden-Physik
        float collapseRate = 0.004f;      // Grundrate pro Tick für schlecht gestützte Zellen
        float supportNeeded = 2.5f;
        float looseStickMoisture = 0.25f; // ab hier kleben lose Körner zusammen (feuchte Krümel)
        float crumbleMoisture = 0.15f;    // darunter bröckelt gewachsene Erde an Kanten ab
        float slideMoisture = 0.2f;       // darunter: trockener Sand, Schüttwinkel ~34° (darüber ~45°, Krümel haften)
        float mudMoisture = 0.8f;         // ab hier Matsch: fließt wieder flach (~34°)
        float slideRate = 0.5f;           // Anteil der Körner, die je Tick abrutschen dürfen (wirkt natürlicher)
        float archStrength = 2.8f;        // Gewölbe: schmale Öffnungen tragen besser als breite ...
        float archExponent = 0.57f;       // ... Faktor = archStrength × Weite^-archExponent (3 mm: 1,5; 30 mm: 0,4)
        float diffusion = 0.02f;          // Feuchte-Ausgleich pro Sekunde
        float gravityFlow = 0.015f;       // Wasser sickert nach unten ...
        float fieldCapacity = 0.5f;       // ... aber nur, was über diese Feuchte hinausgeht (Erde hält Wasser fest)
        float evaporation = 1e-4f;        // Verdunstung an der äußeren Oberfläche pro Sekunde (Gefälle: Oberfläche links ≈ 7 %, rechts ≈ 8,5 % Wasser)
        float looseDrying = 0.004f;       // nur ausgeworfene lose Krümel draußen trocknen an der Luft
        float looseContact = 0.1f;        // Wasser wandert zwischen losen Krümeln so viel langsamer als in fester Erde

        // Wasser (Studien-Doc): gesättigter Boden, Nasszonen, Umrechnung in Gewichtsprozent
        float saturatedMoisture = 0.9f;   // ab hier gilt der Boden als wassergesättigt (Nasszone)
        int noDigDistance = 12;           // so viele Zellen (mm) vor gesättigtem Boden hören Ameisen auf zu graben (Pielström & Roces 2014)
        float saturationWater = 25.0f;    // Gewichtsprozent Wasser bei Feuchte 1 (Annahme, Sand ≈ 20–25 %)
    };

    /// Blittable Kopie der Boden-Einstellungen für die Jobs.
    struct SoilParams
    {
        float collapseRate = 0, supportNeeded = 0, looseStickMoisture = 0, crumbleMoisture = 0, slideMoisture = 0;
        float mudMoisture = 0, slideRate = 0, archStrength = 0, archExponent = 0;
        float diffusion = 0, gravityFlow = 0, fieldCapacity = 0, evaporation = 0, looseDrying = 0, looseContact = 0;

        static SoilParams From(const SoilSettings& s)
        {
            SoilParams r;
            r.collapseRate = s.collapseRate; r.supportNeeded = s.supportNeeded;
            r.looseStickMoisture = s.looseStickMoisture; r.crumbleMoisture = s.crumbleMoisture; r.slideMoisture = s.slideMoisture;
            r.mudMoisture = s.mudMoisture; r.slideRate = s.slideRate; r.archStrength = s.archStrength; r.archExponent = s.archExponent;
            r.diffusion = s.diffusion; r.gravityFlow = s.gravityFlow; r.fieldCapacity = s.fieldCapacity; r.evaporation = s.evaporation;
            r.looseDrying = s.looseDrying; r.looseContact = s.looseContact;
            return r;
        }
        /// Wie C# SoilParams.From(settings) mit Referenz (Zeiger darf nicht nullptr sein).
        static SoilParams From(const SoilSettings* s) { return From(*s); }
    };

    /// Zähler der Sandphysik (Index in SoilSystem.Stats).
    struct SoilStat
    {
        static constexpr int Collapses = 0;
        static constexpr int Falls = 1;
        static constexpr int Count = 2;
    };
}
