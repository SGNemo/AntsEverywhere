using System;
using UnityEngine;

namespace AntSim
{
    /// <summary>
    /// Einstellungen für Erdblock und Sandphysik. Einheit für Längen: Zentimeter, Zeit: Sekunden.
    /// Kann im Unity-Inspector am Objekt "AntSimulation" unter "Boden" verändert werden.
    /// (Gehört zum Bereich Sandphysik – Ameisenverhalten steht in AntSettings.)
    /// </summary>
    [Serializable]
    public class SoilSettings
    {
        [Header("Terrarium (Innenmaß in Zellen, 1 Zelle = cellSize cm)")]
        public float cellSize = 0.1f;          // 1 mm
        public int sizeX = 200;     // 20 cm breit
        public int sizeY = 180;     // 18 cm hoch
        public int sizeZ = 120;     // 12 cm tief
        public int soilHeight = 120; // 12 cm Erde
        [Range(0f, 1f)] public float startMoisture = 0.45f;

        [Header("Boden-Physik")]
        public float collapseRate = 0.004f;      // Grundrate pro Tick für schlecht gestützte Zellen
        public float supportNeeded = 2.5f;
        public float looseStickMoisture = 0.25f; // ab hier kleben lose Körner zusammen (feuchte Krümel)
        public float crumbleMoisture = 0.15f;    // darunter bröckelt gewachsene Erde an Kanten ab
        public float slideMoisture = 0.2f;       // darunter: trockener Sand, Schüttwinkel ~34° (darüber ~45°, Krümel haften)
        public float mudMoisture = 0.8f;         // ab hier Matsch: fließt wieder flach (~34°)
        [Range(0f, 1f)] public float slideRate = 0.5f; // Anteil der Körner, die je Tick abrutschen dürfen (wirkt natürlicher)
        public float archStrength = 2.8f;        // Gewölbe: schmale Öffnungen tragen besser als breite ...
        public float archExponent = 0.57f;       // ... Faktor = archStrength × Weite^-archExponent (3 mm: 1,5; 30 mm: 0,4)
        public float diffusion = 0.02f;          // Feuchte-Ausgleich pro Sekunde
        public float gravityFlow = 0.015f;       // Wasser sickert nach unten ...
        public float fieldCapacity = 0.5f;       // ... aber nur, was über diese Feuchte hinausgeht (Erde hält Wasser fest)
        public float evaporation = 0f;           // Verdunstung an der Oberfläche pro Sekunde (vorerst aus, Nass/Trocken kommt später)
        public float looseDrying = 0.004f;       // nur ausgeworfene lose Krümel draußen trocknen an der Luft (0,45 → 0,2 in ca. 3–4 min)
        [Range(0f, 1f)] public float looseContact = 0.1f; // Wasser wandert zwischen losen Krümeln so viel langsamer als in fester Erde
    }

    /// <summary>Blittable Kopie der Boden-Einstellungen für Burst-Jobs.</summary>
    public struct SoilParams
    {
        public float collapseRate, supportNeeded, looseStickMoisture, crumbleMoisture, slideMoisture;
        public float mudMoisture, slideRate, archStrength, archExponent;
        public float diffusion, gravityFlow, fieldCapacity, evaporation, looseDrying, looseContact;

        public static SoilParams From(SoilSettings s)
        {
            return new SoilParams
            {
                collapseRate = s.collapseRate, supportNeeded = s.supportNeeded,
                looseStickMoisture = s.looseStickMoisture, crumbleMoisture = s.crumbleMoisture, slideMoisture = s.slideMoisture,
                mudMoisture = s.mudMoisture, slideRate = s.slideRate, archStrength = s.archStrength, archExponent = s.archExponent,
                diffusion = s.diffusion, gravityFlow = s.gravityFlow, fieldCapacity = s.fieldCapacity, evaporation = s.evaporation,
                looseDrying = s.looseDrying, looseContact = s.looseContact,
            };
        }
    }

    /// <summary>Zähler der Sandphysik (Index in SoilSystem.Stats).</summary>
    public static class SoilStat
    {
        public const int Collapses = 0, Falls = 1, Count = 2;
    }
}
