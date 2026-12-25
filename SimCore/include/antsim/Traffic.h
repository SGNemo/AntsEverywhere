// Verkehr im Gang (Studien-Dokument, Abschnitt "Verkehr"): Jede Gangstelle fasst nur so viele Ameisen, wie
// nebeneinander hineinpassen (Gangbreite / Körperbreite). Ist sie voll, warten Ameisen oder nehmen an einer Gabel den
// anderen Ast. So nutzen Ameisen an engen Gabeln beide Äste, an weiten fast nur einen (Dussutour 2004/2005).
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"

namespace AntSim
{
    /// Grobes Raster für die Belegung: 2 × 2 × 2 Zellen (mm) je Feld.
    struct TrafficGrid
    {
        static constexpr int Cell = 2;
        int3 size;

        void Init(const GridInfo& g) { size = int3((g.size.x + Cell - 1) / Cell, (g.size.y + Cell - 1) / Cell, (g.size.z + Cell - 1) / Cell); }
        int Count() const { return size.x * size.y * size.z; }
        int Index(int3 c) const
        {
            int3 t = int3(math::clamp(c.x / Cell, 0, size.x - 1), math::clamp(c.y / Cell, 0, size.y - 1), math::clamp(c.z / Cell, 0, size.z - 1));
            return t.x + size.x * (t.y + size.y * t.z);
        }
    };

    /// Einstellungen für die Wegwahl (aus MotionSettings, siehe dort).
    struct TrafficParams
    {
        byte on = 0;
        float laneAir = 5.0f;
        float avoid = 1.2f;
        float wait = 0.6f;
        float wall = 2.0f;
        float push = 0.0f;       // Gegenverkehr: Chance, bei einem Zusammenstoß in den anderen Ast gedrängt zu werden
        float pushWidth = 2.0f;  // ... volle Chance bis zu dieser Gangbreite (Zellen = mm), breiter ∝ 1/Breite

        /// Steht eine Wand (Erde, Stein oder Scheibe) seitlich neben Zelle n?
        static bool AtWall(const GridInfo& g, const NativeArray<byte>& cells, int3 n)
        {
            const int3 side[4] = {int3(1, 0, 0), int3(-1, 0, 0), int3(0, 0, 1), int3(0, 0, -1)};
            for (int k = 0; k < 4; k++)
            {
                int3 q = n + side[k];
                if (!g.InBounds(q) || cells[g.Index(q)] != CellType::Air) return true;
            }
            return false;
        }

        /// Wie gern eine Ameise in eine Zelle mit `open` freien Nachbarn (0..26) tritt, wenn dort schon `others` andere
        /// Ameisen sind: 1 = Platz frei, darunter exp(−avoid · Überfüllung).
        static float Weight(const TrafficParams& t, float open, int others)
        {
            float capacity = math::max(1.0f, (open + 1.0f) / math::max(0.5f, t.laneAir));
            float over = (float)(others + 1) - capacity;
            return over > 0.0f ? math::exp(-t.avoid * over) : 1.0f;
        }
    };

    /// Gegenverkehr (Dussutour 2004): wer läuft in welchem Feld wohin. Vom TrafficCountJob geschrieben, in AntDecideJob gelesen.
    struct TrafficFlow
    {
        static constexpr int Dirs = 8; // Laufrichtungen zu je 45°
        NativeArray<int> seen;   // je Feld und Richtung: Takt, in dem dort zuletzt eine Ameise so lief
        int now = 0;             // Takt der letzten Zählung
        int hold = 1;            // so viele Takte versperrt eine Entgegenkommende das Feld (Sammlerinnen)
        int holdNest = 1;        // ... und für alle anderen
        bool IsCreated() const { return seen.IsCreated(); }
        static int Dir(float2 d) { return (int)math::round(math::atan2(d.y, d.x) / (0.25f * math::PI_F)) & (Dirs - 1); }
    };

    /// Zusammenstoß mit Entgegenkommenden an einer Gabel (Dussutour et al. 2004, Nature 428:70): Begegnet eine Ameise am
    /// Anfang eines Astes einer entgegenkommenden, wird sie mit γ ≈ 0,57 je Begegnung in den anderen Ast gedrängt (Fig. 3d,
    /// Steigung 0,571). Kehrt sie stattdessen um, entsteht kein symmetrischer Verkehr (Paper), also nur Ausweichen nach vorn.
    struct ANTSIM_API TrafficPush
    {
        /// Lief im Feld von n in den letzten `hold` Takten eine Ameise gegen die Richtung `dir` (±45°)? Die Dauer steckt im Paper in
        /// a = 0,1 mm·min: bei 2 mm Breite rund 3 s (so abgeleitet, im Paper nicht als Dauer gemessen: Annahme).
        static bool Oncoming(const TrafficFlow& f, const TrafficGrid& tg, int3 n, float3 dir, bool forager);
        /// Chance, gedrängt zu werden: push bis pushWidth, breiter ∝ (pushWidth / Breite)² (Paper: Term γ·a·Φ/w, auf
        /// 10 mm aber "practically never observed"; das Quadrat ist Annahme). Breite = freie Zellen quer zur Laufrichtung in Höhe von n.
        static float Chance(const TrafficParams& t, const GridInfo& g, const NativeArray<byte>& cells, int3 n, float3 dir);
    };

    /// Zählt einmal je Tick, wie viele Ameisen in jedem Feld stehen (geschlüpfte, auch Königin und Ruhende).
    struct ANTSIM_API TrafficCountJob
    {
        TrafficGrid tg;
        NativeArray<Ant> ants;   // [ReadOnly]
        NativeArray<byte> count;
        NativeArray<int> at;     // Feld je Ameise vom letzten Zählen (−1 = keins); nur diese werden wieder abgezogen
        NativeArray<int> seen;   // optional: siehe TrafficFlow (Gegenverkehr)
        int now = 0;

        void Execute();
    };
}
