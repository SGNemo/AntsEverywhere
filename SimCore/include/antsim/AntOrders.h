// Aufträge: Hygiene und Alarm lenken einzelne Ameisen für eine Weile (Toilette, Abfall tragen, fliehen, verteidigen ...).
// Hat eine Ameise einen Auftrag, macht AntDecideJob nur diesen Schritt und lässt die normale Aufgabenwahl aus.
#pragma once
#include <vector>
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"

namespace AntSim
{
    /// Was die Ameise gerade tut (auch fürs Zeichnen).
    struct OrderKind
    {
        static constexpr byte None = 0;
        static constexpr byte Toilet = 1;     // geht zur Toilette
        static constexpr byte WasteCarry = 2; // trägt Abfall hinaus (item = Hygiene::Waste)
        static constexpr byte KeepOut = 3;    // Sammlerin mit Sporen verlässt die Brutkammer
        // ab hier Alarm (hat Vorrang vor allem darüber)
        static constexpr byte Alarmed = 4;    // läuft dem Alarmduft nach
        static constexpr byte Flee = 5;       // weicht aus
        static constexpr byte Inspect = 6;    // betastet eine Fremde (item = Alarm::Intruders)
        static constexpr byte Threat = 7;     // droht (Zucken, Kiefer offen)
        static constexpr byte Fight = 8;      // beißt und spritzt Säure
        static constexpr byte Guard = 9;      // bewacht den Eingang
        static constexpr byte EvacCarry = 10; // trägt Brut in die tiefe Kammer (item = Brut)
        static constexpr byte EvacReturn = 11; // holt das nächste Stück Brut
        static constexpr byte BroodClean = 13; // putzt belastete Brut und desinfiziert sie mit Säure (item = Brut)
        static constexpr byte EvacQueen = 12; // die Königin zieht in die tiefe Kammer
        // kein Alarm, nur weitergezählt
        static constexpr byte Tend = 15;      // bewacht die Blattläuse am Stängel (Habitat)
        static constexpr byte Dying = 17;     // stirbt bald: geht hinaus und steht abseits (Hygiene)
        static constexpr byte BroodDeep = 18; // trägt ein Stück Brut tiefer in die Kammer, weil es nach Pilz riecht (item = Brut)
        static constexpr byte Linger = 19;   // Sammlerin bleibt noch draußen, weil es im Nest nach Pilz riecht
        static constexpr byte Fetch = 20;    // riecht eine Leiche und geht hin (item = Leiche)
        static constexpr byte Swim = 21;     // im Bach: stage 0 treibt und rudert, 1 ist an Land und putzt sich (Habitat)
        static constexpr byte Beetle = 16;    // Marienkäfer an den Läusen: stage 0 hingehen und betasten, 1 beißen, 2 Säure spritzen
        static constexpr byte QueenCare = 17; // Königin ohne pflegende Arbeiterinnen: sammelt und putzt ihre Brut selbst (item = Brut)
        static constexpr byte Settle = 14;    // zieht durch den Schlauch ins Zweignest (Connect.cpp)
    };

    /// Wie sie dabei läuft.
    struct OrderWalk
    {
        static constexpr byte None = 0;      // kein Auftrag
        static constexpr byte Stay = 1;      // bleibt stehen
        static constexpr byte Point = 2;     // zu target (draußen oder ganz nah)
        static constexpr byte Field = 3;     // Weg-Wissen field folgen, draußen zu target
        static constexpr byte ScentUp = 4;   // dem Alarmduft nach
        static constexpr byte ScentDown = 5; // vom Alarmduft weg
        static constexpr byte Wander = 6;    // umherlaufen
        static constexpr byte Away = 7;      // draußen weg von target
    };

    struct OrderField
    {
        static constexpr byte Out = 0;
        static constexpr byte Rest = 1;
        static constexpr byte BroodRoom = 2;
        static constexpr byte Toilet = 3;
        static constexpr byte Safe = 4;
        static constexpr byte Strewn = 5;    // zu Brut außerhalb der Brutkammer (nur für die Königin, ColonyYear)
        static constexpr byte Count = 6;
    };

    struct AntOrder
    {
        byte kind = 0;      // OrderKind
        byte walk = 0;      // OrderWalk, None = kein Auftrag
        byte field = 0;     // OrderField
        byte stage = 0;
        int item = -1;      // Nummer von Abfall, Brut, Toilette oder Fremder
        int3 target;        // Zelle
        float time = 0.0f;  // s seit Beginn
        float wait = 0.0f;  // s, die sie noch stehen bleibt
    };

    /// Ein Laufschritt nach Auftrag. Nur lesend außer der eigenen Ameise.
    struct ANTSIM_API OrderWalker
    {
        GridInfo grid{};
        AntParams p{};
        float dt = 0.0f;
        CrowdGrid scentGrid{};
        NativeArray<byte> cells;         // [ReadOnly]
        NativeArray<int> heightMap;      // [ReadOnly]
        NativeArray<int> initialHeight;  // [ReadOnly]
        NativeArray<float> scent;        // [ReadOnly] Alarmduft
        NativeArray<int> liquid;         // [ReadOnly] Flüssigkeit in Schalen (leer = keine)
        NativeArray<int> fall;           // [ReadOnly] Habitat::Fall: Wasserfall (leer = keiner)
        NativeArray<ushort> fields[OrderField::Count]; // [ReadOnly]

        bool Air(int3 q) const { return grid.InBounds(q) && cells[grid.Index(q)] == CellType::Air; }
        bool AtSurface(int3 c) const;
        /// Kann eine Ameise in Zelle q stehen (Halt und genug Platz)? floor = Halt auf Erde statt nur an Glas.
        bool Standable(int3 q, bool& floor) const;
        void Step(Ant& a, AntOrder& o, float speed) const;
        /// Nächste Zelle wählen.
        void Next(Ant& a, const AntOrder& o) const;
        /// Freier Weg (gerade Linie durch Luft) zwischen zwei nahen Zellen?
        bool Reach(int3 a, int3 b, int range) const;
    };

    /// Weg-Wissen (Breitensuche im Nest) von gegebenen Startzellen aus. dist wird vorher zurückgesetzt.
    struct ANTSIM_API OrderPath
    {
        static constexpr ushort Far = 0xFFFF;
        static int Build(const OrderWalker& w, const std::vector<int>& sources, NativeArray<ushort>& dist, std::vector<int>& queue, bool outside = false); // outside: auch über die Oberfläche
    };

    /// Ameisen nach 4-mm-Zellen sortiert (Nachbarsuche).
    struct ANTSIM_API AntGrid
    {
        CrowdGrid grid{};
        std::vector<int> start, items, fill;
        void Build(const CrowdGrid& g, const NativeArray<Ant>& ants);
        /// Ruft f(Nummer) für alle Ameisen in den 27 Nachbarzellen von cell auf.
        template <typename F> void Near(int3 cell, F f) const
        {
            int3 q0 = cell / CrowdGrid::Cell;
            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int3 q = q0 + int3(dx, dy, dz);
                if (q.x < 0 || q.y < 0 || q.z < 0 || q.x >= grid.size.x || q.y >= grid.size.y || q.z >= grid.size.z) continue;
                int k = q.x + grid.size.x * (q.y + grid.size.y * q.z);
                for (int s = start[k]; s < start[k + 1]; s++) f(items[s]);
            }
        }
    };
}
