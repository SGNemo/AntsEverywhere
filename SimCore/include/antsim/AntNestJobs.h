// Port von Assets/AntSim/Runtime/AntJobs.cs ab Zeile 990: BroodJob, NestFieldJob, CrowdCountJob, NestVolumeJob,
// PheromoneDecayJob. Namen und Rechenschritte 1:1 wie in C# (siehe SimCore/PORTING.md).
#pragma once
#include "antsim/Api.h"
#include <cstdint>
#include <vector>
#include "antsim/umath.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"
#include "antsim/TaskAlloc.h"

namespace AntSim
{
    class Habitat;

    /// Königin und Brut: Die Königin legt regelmäßig ein Ei in die Brutkammer. Ei → Larve → Puppe → Arbeiterin
    /// (Dauer im Zeitraffer, siehe AntSettings). Die frisch geschlüpfte Arbeiterin ist zuerst Amme.
    /// Läuft als Teil jedes Simulationsschritts, damit ein Nest mit derselben Nest-Nummer genau gleich wächst.
    struct ANTSIM_API BroodJob
    {
        GridInfo grid{};
        AntParams p{};
        int64_t tick = 0;
        float dt = 0.0f;
        int64_t ticksPerEgg = 0;
        int startWorkers = 0;
        bool grows = false;
        bool yearOn = false;          // Lebenslauf in ColonyYear: hier kein Alterstod, keine Eier, keine Entwicklung
        uint seed = 0;
        NativeArray<byte> cells;      // [ReadOnly]
        NativeArray<float4> chambers; // [ReadOnly]
        NativeArray<float4> shapes;   // [ReadOnly]
        NativeArray<Ant> ants;
        NativeArray<AntTask> tasks;   // [ReadOnly] leer = ohne Arbeitsteilung: irgendeine Amme trägt
        NativeArray<Brood> brood;
        NativeArray<int> stats;
        NativeArray<Corpse> corpses;
        NativeArray<float4> midden;
        NativeArray<int> heightMap;      // [ReadOnly]
        NativeArray<int> initialHeight;  // [ReadOnly]
        bool hold = false;               // Flucht: Brut nicht zurücktragen, solange der Alarm läuft
        float4 pile;                      // Abfallhaufen, solange dort noch keine Leiche liegt (w = 0: keiner)

        void Execute();
        /// Brut liegt in der Brutkammer auf dem Boden, nahe der Königin.
        int3 BroodCell(int3 near, Random& rng, float rMin = 0.0f, float rMax = 99.0f);

    private:
        /// Tote Arbeiterin als Leiche liegen lassen (wenn Platz in der Leichen-Liste ist).
        void AddCorpse(const Ant& a);
        /// Leichen altern, zerfallen auf dem Haufen; Mitte des Abfallhaufens und Zähler.
        void UpdateCorpses();
        /// Ruhende Amme (kein Jungtier) in der Nähe einer Puppe, 0 = keine.
        int FindNurse(int3 at);
    };

    /// Merkzettel: in welche Zellen eine Ameise passt. Gilt nur für einen Durchgang (round, gerade Zahl; das unterste Bit ist die Antwort).
    struct PassMemo
    {
        std::vector<byte> cell;
        byte round = 0;
        void Next(size_t cells)
        {
            round = (byte)(round + 2);
            if (round == 0 || cell.size() != cells) { cell.assign(cells, 0); round = 2; }
        }
    };

    /// Alle 5 simulierten Sekunden: Kammern bewerten (wie voll, wie weit gegraben, wachsen, neue Ausgänge)
    /// und das Weg-Wissen der Ameisen erneuern (Schritte nach draußen, zur nächsten freien Kammer, zur Brut).
    struct ANTSIM_API NestFieldJob
    {
        GridInfo grid{};
        AntParams p{};
        int64_t tick = 0;
        float time = 0.0f;                 // Simulationszeit (s), für den Schlaf/Wach-Rhythmus (Zählung)
        uint seed = 0;
        byte tasksOn = 0;                  // Arbeitsteilung an: wache Ruhende zählt TaskZoneJob
        float digDemand = 0.0f;
        int* entrancesMissing = nullptr; // Ausgabe: so viele Eingänge fehlen noch
        const Habitat* habitat = nullptr;  // Wärmefeld der festen Umgebung, nullptr = Temperatur nur nach Tiefe
        PassMemo* passable = nullptr;      // Merkzettel für Passable, nullptr = jedes Mal nachsehen
        NativeArray<byte> cells;          // [ReadOnly]
        NativeArray<int> heightMap;       // [ReadOnly]
        NativeArray<int> initialHeight;   // [ReadOnly]
        NativeArray<Ant> ants;            // [ReadOnly]
        NativeArray<Brood> brood;         // [ReadOnly]
        NativeArray<float4> chambers;
        NativeArray<float4> shapes;
        NativeArray<float4> info;
        NativeArray<ushort> distOut, distRest, distBrood, distPupa, distStray, distFree;
        NativeArray<byte> exitMark;
        NativeArray<byte> wetZone;         // [ReadOnly] dort wird nicht gegraben (SoilWater)
        NativeArray<float> digPher;
        NativeArray<byte> pherBlock;       // wer Duft setzt, markiert hier den Block (PherBlock Zellen)
        NativeArray<int> queueOut, queueRest, queueBrood, queuePupa, queueStray, queueFree, queueLen;
        NativeArray<float> restLoad;      // [ReadOnly] Belegung der Ruheplätze (AntSystem::RestLoad)
        CrowdGrid crowdGrid{};
        float deepen = 0.0f;             // 1 = Nest noch ganz flach, 0 = tief genug (AntSystem::Deepen)
        float restRoom = 0.0f, restRoomTunnel = 0.0f, restAir = 0.0f; // Plätze je mm² (TaskSettings)
        int freeDoor = 0;                 // so weit vom Ausgang bleibt der Weg frei (TaskSettings.foragerDoor)
        NativeArray<int> stats;
        NativeArray<int> tipRequest;

        void Execute();

    private:
        bool Air(int3 q);
        bool Inside(int3 q);
        int ChamberOf(int3 q);
        /// Kann eine Ameise hier stehen? Gleiche Regel wie beim Laufen (AntDecideJob).
        bool Passable(int3 c);
        bool FitsThrough(int3 c); // Platz und Halt für eine Ameise
        /// Verlassene Gang-Enden werden zur Kammer (höchstens eins je Durchlauf).
        bool Reachable(int3 q);
        void OpenPlugs(int count);
        void FindAbandonedTip(int count);
        void FindNiche(int count);
        void WidenDoors(const std::vector<int3>& doors);
        void StartGalleries(int count);
        void Reset(NativeArray<ushort> dist, NativeArray<int> queue, int slot);
        int Seed(int k, NativeArray<ushort> dist, NativeArray<int> queue, int n);
        /// Wege zu den nächsten freien Ruheplätzen (nur, wenn irgendwo zu viele Tiere liegen).
        void FreePlaces();
        int Bfs(NativeArray<ushort> dist, NativeArray<int> queue, int n);
        /// Neuer Ausgang aus einer fertigen Kammer (ExitMark + Grabduft).
        bool MakeExit(int k, float4 ch, float4 sh, Random& rng, bool shaft = false);
    };

    /// Zählt, wie viele arbeitende Ameisen in jeder 4-mm-Zelle stehen (für das Gedränge beim Graben).
    struct ANTSIM_API CrowdCountJob
    {
        CrowdGrid crowdGrid{};
        NativeArray<Ant> ants; // [ReadOnly]
        NativeArray<int> crowd;
        /// Index in crowd, den Ameise i beim letzten Zählen erhöht hat (-1 = keinen). Nur diese Einträge werden
        /// genullt statt des ganzen Rasters (gleiches Ergebnis, viel schneller).
        NativeArray<int> touched;
        bool all = false; // alle lebenden Ameisen zählen (Begegnungen), sonst nur die im Gang arbeitenden
        bool fullClear = true; // touched noch ungültig (neu angelegt): ganzes Raster nullen

        void Execute();
    };

    /// Misst das gegrabene Nestvolumen: leere Zellen unterhalb der ursprünglichen Geländehöhe.
    /// Daraus ergibt sich, ob die Kolonie noch Platz braucht (Grab-Stopp).
    struct ANTSIM_API NestVolumeJob
    {
        GridInfo grid{};
        NativeArray<byte> cells;        // [ReadOnly]
        NativeArray<int> initialHeight; // [ReadOnly]
        NativeArray<int> stats;

        void Execute();
    };

    /// Duftstoffe verfliegen mit der Zeit.
    struct ANTSIM_API PheromoneDecayJob
    {
        float digFactor = 0.0f;
        float trailFactor = 0.0f;
        float buildFactor = 0.0f;
        NativeArray<float> digPher;
        NativeArray<float> trailPher;
        NativeArray<float> buildPher;
        NativeArray<byte> block;    // je PherBlock Zellen: hier kann Duft liegen (sonst ist alles 0 und bleibt es)

        void Execute(int b);
    };
}
