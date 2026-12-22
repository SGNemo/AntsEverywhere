// Wasser im Boden nach dem Studien-Dokument (Abschnitte "Graben und Nestbau", "Temperatur, Feuchte, Winterruhe",
// "Eingriffe des Halters"):
// - Wasserquellen: Zellen, deren Feuchte die Sandphysik dauerhaft auf einem Wert hält (feuchte Seite, nasser Rand
//   an der Wasserstelle). Von dort zieht das Wasser mit der normalen Feuchte-Ausbreitung in den Boden.
// - Nasszonen: Ameisen graben nicht in wassergesättigten Boden und stoppen etwa 12 mm davor
//   (Pielström und Roces 2014, Atta, nur Richtwert). Dafür gibt es ein grobes Feld (4-mm-Blöcke):
//   1 = innerhalb von noDigDistance einer gesättigten Zelle.
// - Umrechnung Feuchte 0..1 → Gewichtsprozent Wasser und relative Luftfeuchte in Hohlräumen (Annahmen, siehe unten).
//
// Kosten: Die Nasszonen werden nur neu gerechnet, wenn sich in einem 4-mm-Block "gesättigt ja/nein" ändert
// (ohne nasse Stellen also nie).
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/SoilJobs.h"

namespace AntSim
{
    struct SoilWater
    {
        /// Kantenlänge eines Nasszonen-Blocks in Zellen (4 mm; 2 Blöcke je Feuchte-Brick-Kante).
        static constexpr int ZoneBlock = 4;

        static int3 ZoneBlocks(const GridInfo& g) { return (g.size + ZoneBlock - 1) / ZoneBlock; }
        static int ZoneCount(const GridInfo& g) { int3 n = ZoneBlocks(g); return n.x * n.y * n.z; }
        static int ZoneIndex(const GridInfo& g, int3 b) { int3 n = ZoneBlocks(g); return b.x + n.x * (b.y + n.y * b.z); }

        /// Liegt Zelle q in einer Nasszone (dort und bis noDigDistance davor wird nicht gegraben)?
        static bool InWetZone(const GridInfo& g, const NativeArray<byte>& wetZone, int3 q)
        {
            if (!wetZone.IsCreated() || !g.InBounds(q)) return false;
            return wetZone[ZoneIndex(g, q / ZoneBlock)] != 0;
        }

        /// Feuchte 0..1 → Gewichtsprozent Wasser. Annahme: Feuchte 1 = gesättigter Sand mit saturationWater %
        /// (Sand ≈ 20–25 %). Damit: 5 % (Grenze für gute Nester laut Doc) ≈ 0,2; Labor-Standard 15 % ≈ 0,6.
        static float WaterPercent(float m, float saturationWater) { return m * saturationWater; }
        static float MoistureFromPercent(float percent, float saturationWater) { return math::saturate(percent / saturationWater); }

        /// Relative Luftfeuchte (0..1) in einem Hohlraum bei Zelle q aus der Bodenfeuchte ringsum.
        /// Annahme: Schon wenig Wasser im Sand sättigt die Porenluft; ab etwa 5 % Wasser (Feuchte 0,2) ist die
        /// Luft in Gängen und Kammern praktisch 100 % feucht (Brutkammer laut Doc), trockener Sand fällt auf ~40 %.
        static float Humidity(const GridInfo& g, const NativeArray<byte>& cells, const NativeArray<float>& moisture, int3 q)
        {
            float sum = 0.0f;
            int n = 0;
            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int3 c = q + int3(dx, dy, dz);
                if (!g.InBounds(c)) continue;
                int i = g.Index(c);
                byte t = cells[i];
                if (t != CellType::Soil && t != CellType::Loose) continue;
                sum += moisture[i];
                n++;
            }
            if (n == 0) return 0.4f; // frei in der Luft: Raumluft
            return math::saturate(0.4f + 3.0f * (sum / n));
        }
    };

    /// Hält die Feuchte in Quell-Zellen auf ihrem Wert und merkt Bricks mit Quellen für den nächsten
    /// Feuchte-Schritt vor. Läuft nach CopyChunksJob, vor MoistureWetJob. (IJob)
    struct ANTSIM_API WaterSourceJob
    {
        GridInfo grid;
        NativeArray<byte> cells;
        NativeArray<float> moisture;
        /// Je Zelle: 0 = keine Quelle, sonst Feuchte-Sollwert × 255.
        NativeArray<byte> source;
        /// Je Brick: 1 = enthält Quellen.
        NativeArray<byte> sourceBrick;
        NativeArray<byte> chunkResult;
        NativeArray<byte> chunkDirty;

        void Execute(int b);
    };

    /// Nach dem Übernehmen der Feuchte: welche 4-mm-Blöcke enthalten gesättigte Zellen? (IJobParallelFor über Bricks)
    struct ANTSIM_API WetBlockJob
    {
        GridInfo grid;
        float saturated = 0.9f;
        NativeArray<byte> cells;
        NativeArray<float> moisture;
        NativeArray<byte> chunkResult;
        /// Je 4-mm-Block: 1 = enthält gesättigte Zelle.
        NativeArray<byte> satBlock;
        /// Je Brick: 1 = satBlock hat sich geändert.
        NativeArray<byte> satChanged;

        void Execute(int chunk);
    };

    /// Nasszonen = gesättigte Blöcke, um noDigDistance (in Zellen) erweitert. Rechnet nur, wenn sich etwas
    /// geändert hat. (IJob)
    struct ANTSIM_API WetZoneJob
    {
        GridInfo grid;
        int distance = 12;
        NativeArray<byte> satBlock;
        NativeArray<byte> satChanged;
        NativeArray<byte> wetZone;
        NativeArray<int> zoneCount; // [0] = Anzahl Blöcke in Nasszonen (Kennzahl)

        void Execute();
    };
}
