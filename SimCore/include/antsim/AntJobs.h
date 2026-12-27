// Port von Assets/AntSim/Runtime/AntJobs.cs Zeile 1–989: AntDecideJob, AntApplyJob, AntUtil.
// (Der Rest von AntJobs.cs – BroodJob, NestFieldJob, CrowdCountJob, NestVolumeJob, PheromoneDecayJob – steht in AntNestJobs.h.)
// Namen und Rechenschritte 1:1 wie in C# (siehe SimCore/PORTING.md).
#pragma once
#include "antsim/Api.h"
#include <cstdint>
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"
#include "antsim/TaskAlloc.h"
#include "antsim/SoilSystem.h"
#include "antsim/AntOrders.h"
#include "antsim/Foraging.h"
#include "antsim/Traffic.h"

namespace AntSim
{
    class Habitat;
    struct AntFood; // antsim/Nutrition.h

    /// Hilfsfunktionen des Ameisenverhaltens.
    struct AntUtil
    {
        /// Richtung (Bogenmaß), in der dieses Nest seinen Aushub meist ablegt (fest je Eingang).
        static float DumpAngle(int3 door) { return (float)(math::hash(door) & 1023u) / 1023.0f * 2.0f * math::PI_F; }
        /// Ist eine Zelle draußen an der Oberfläche? Nicht draußen ist, wer Erde über sich hat (Gang)
        /// oder tiefer steht als das ursprüngliche Gelände (Schacht). Erdhügel aus abgelegten Körnern
        /// zählen zur Oberfläche, so verwechseln die Ameisen den Fuß eines Hügels nicht mit dem Nest.
        static bool AtSurface(const GridInfo& grid, const NativeArray<int>& heightMap, const NativeArray<int>& initialHeight, int3 c)
        {
            int col = grid.Column(c);
            if (c.y < heightMap[col]) return false; // Erde über dem Kopf
            return c.y >= initialHeight[col] - 2;
        }

        /// Wie viele Schritte weit (bis 18) liegt von der Luftzelle at aus in dieser Richtung noch kein Hohlraum in der Nähe (gap Zellen ringsum)?
        static int FreeSoil(const GridInfo& grid, const NativeArray<byte>& cells, const NativeArray<byte>& wetZone, const NativeArray<int>& initialHeight, int3 at, int3 dir, int gap)
        {
            const int3 side = int3(-dir.z, 0, dir.x);
            for (int k = 3; k <= 18; k++)
            {
                const int3 c = at + dir * k;
                if (!grid.InBounds(c) || cells[grid.Index(c)] == CellType::Solid || SoilWater::InWetZone(grid, wetZone, c)) return k - 1;
                const int w = math::min(k - 1, gap);
                for (int o = 0; o < 5; o++)
                {
                    const int3 q = c + (o == 1 ? int3(0, w, 0) : o == 2 ? int3(0, -w, 0) : o == 3 ? side * w : o == 4 ? side * -w : int3(0, 0, 0));
                    if (grid.InBounds(q) && cells[grid.Index(q)] == CellType::Air && q.y < initialHeight[grid.Column(q)]) return k - 1;
                }
            }
            return 18;
        }

        /// Gibt die Luftzelle Halt? Boden, Wand oder Decke (Erde, Stein oder Glas) direkt daneben.
        static bool Holds(const GridInfo& grid, const NativeArray<byte>& cells, int3 c)
        {
            for (int f = 0; f < 6; f++)
            {
                int3 r = c + (f == 0 ? int3(0, -1, 0) : f == 1 ? int3(1, 0, 0) : f == 2 ? int3(-1, 0, 0) : f == 3 ? int3(0, 0, 1) : f == 4 ? int3(0, 0, -1) : int3(0, 1, 0));
                if (grid.InBounds(r) ? cells[grid.Index(r)] != CellType::Air : grid.IsGlass(r)) return true;
            }
            return false;
        }

        /// Richtung (eine der 26 Nachbarzellen) aus Index 0..26 (13 = keine).
        static int3 DirFromIndex(int k) { return int3(k % 3 - 1, (k / 3) % 3 - 1, k / 9 - 1); }
        static int DirIndex(int3 d) { return (d.x + 1) + 3 * (d.y + 1) + 9 * (d.z + 1); }

        /// Tageszeit 0..1 (0 = Lampe geht an, 0,25 = Mittag, 0,5 = Lampe aus, 0,75 = Mitternacht).
        static float DayPhase(const AntParams& p, float time)
        {
            float d = math::max(1.0f, p.dayLength);
            return math::frac(time / d);
        }
        /// Erdtemperatur (°C) in depthMm Tiefe unter der ursprünglichen Oberfläche: Tageswelle von oben,
        /// nach unten gedämpft und verspätet (wie echter Boden).
        static float Temperature(const AntParams& p, float depthMm, float time)
        {
            float D = math::max(1.0f, p.tempDepth);
            float z = math::max(0.0f, depthMm) / D;
            return p.tempMean + p.tempSwing * math::exp(-z) * math::sin(2.0f * math::PI_F * DayPhase(p, time) - z);
        }

        /// Schlaf/Wach-Rhythmus einer ruhenden Ameise: viele kurze Abschnitte (bout Sekunden), jeder mit Chance
        /// share wach. Fest je Ameise und Zeit (kein Zustand nötig), jede Ameise mit eigenem Takt.
        static bool Awake(float threshold, float time, float bout, float share)
        {
            if (bout <= 0.0f || share <= 0.0f) return false;
            uint h = math::hash(uint2(math::asuint(threshold), 0x5bd1e995u)); // Schwelle ist je Ameise zufällig
            float phase = (float)(h % 1000u) / 1000.0f * bout;
            uint k = (uint)((time + phase) / bout);
            uint h2 = math::hash(uint2(h, k));
            return (float)(h2 % 1000u) / 1000.0f < share;
        }
    };

    /// Entscheidet für jede Ameise parallel (alle CPU-Kerne), wohin sie läuft und ob sie gräbt oder ablegt.
    /// Der Boden wird hier nur gelesen. Änderungen am Boden macht danach AntApplyJob nacheinander,
    /// damit sich zwei Ameisen nie um dasselbe Korn streiten.
    struct ANTSIM_API AntDecideJob
    {
        GridInfo grid{};
        AntParams p{};
        float dt = 0.0f;
        float time = 0.0f;                 // Simulationszeit (s), für den Schlaf/Wach-Rhythmus
        NestDoors doors;
        const Habitat* habitat = nullptr;  // [ReadOnly] Wärmefeld der festen Umgebung, nullptr = Temperatur nur nach Tiefe
        byte larvaWarm = 0;                // Larven liegen in der Puppenkammer (AntStat::LarvaWarm)
        byte roleAge = 0;                  // Lebenslauf an: Schwellen nach dem Alter der Rolle (Ant.age), siehe TaskRules::RoleDays
        /// 0..1: Wie viel Nest fehlt noch? Bei 0 hören die Ameisen auf, Gänge zu graben (Grab-Stopp).
        float digDemand = 0.0f;
        float digDemand2 = 0.0f; // dasselbe fürs Zweignest
        float Demand(int3 c) const { return grid.Zone((float)c.x) == 2 ? digDemand2 : digDemand; }
        /// 0..1: Wie viel Tiefe fehlt dem Nest noch?
        int maxDepth = 0;                  // tiefste Stelle des Nests (Zellen unter der Oberfläche)
        float deepen = 0.0f;
        float roomWork = 0.0f;             // 1 = genug angefangene Kammern für alle Gräberinnen, 0 = keine (AntSystem::RoomWork)
        NativeArray<int> liquid;           // [ReadOnly] Habitat::Liquid: Flüssigkeit in Schalen, leer = keine
        NativeArray<int> fall;             // [ReadOnly] Habitat::Fall: Wasserfall, leer = keiner
        float foodReach = 2.5f;            // so nah (Zellen) an der Mitte der Zuckerquelle kann sie trinken
        CrowdGrid crowdGrid{};
        NativeArray<Brood> brood;          // [ReadOnly]

        NativeArray<byte> cells;           // [ReadOnly]
        NativeArray<byte> fill;            // [ReadOnly] Füllstand je Zelle in Ladungen
        float stickMoisture = 0.25f;       // ab dieser Feuchte kleben lose Krümel (Bodensystem)
        NativeArray<int> crowd;            // [ReadOnly]
        NativeArray<float4> chambers;      // [ReadOnly]
        NativeArray<float4> shapes;        // [ReadOnly]
        NativeArray<float> moisture;       // [ReadOnly]
        NativeArray<byte> wetZone;         // [ReadOnly] Nasszonen (SoilWater): dort und 12 mm davor wird nicht gegraben
        NativeArray<float> digPher;        // [ReadOnly]
        NativeArray<float> trailPher;      // [ReadOnly]
        NativeArray<float> buildPher;      // [ReadOnly]
        NativeArray<ushort> distOut;       // [ReadOnly]
        NativeArray<ushort> distRest;      // [ReadOnly]
        NativeArray<ushort> distBrood;     // [ReadOnly]
        NativeArray<ushort> distPupa;      // [ReadOnly]
        int restPlaces = 0, restOver = 0, restWaiting = 0; // freie Ruheplätze im Nest, Tiere zu viel, draußen Wartende (Stats)
        NativeArray<ushort> distFree;      // [ReadOnly] zum nächsten freien Ruheplatz; Far = keiner bekannt
        NativeArray<ushort> distStray;     // [ReadOnly] zu Brut am falschen Platz; nur gültig, wenn strays (1 = auch Eier/Larven, 2 = nur Puppen)
        byte strays = 0;
        NativeArray<byte> exitMark;        // [ReadOnly]
        NativeArray<int> heightMap;        // [ReadOnly]
        NativeArray<int> initialHeight;    // [ReadOnly]

        /// Tempo-Faktor aus der Bewegungsschicht (AntMotion): Laufphasen, Stopps, Putzen, Begegnungen.
        NativeArray<float> gait;           // [ReadOnly]

        /// Verkehr im Gang (Traffic.h): Ameisen je 2-mm-Feld. tp.on = 0: ohne Rücksicht auf volle Gänge.
        NativeArray<byte> traffic;         // [ReadOnly]
        TrafficGrid trafficGrid{};
        TrafficParams tp{};
        TrafficFlow flow{};                // [ReadOnly] Gegenverkehr (wer läuft wohin), leer = aus

        /// Ernährung (Nutrition): Kropf und Vorrat je Ameise, Futterstellen. foodOn = 0: ohne Hunger.
        NativeArray<AntFood> food;         // [ReadOnly]
        NativeArray<float> protein;        // [ReadOnly] mg Beute je Tier (leer = keine)
        NativeArray<float4> foodSources;   // [ReadOnly]
        /// Futterspur auf der Oberfläche (je Spalte x/z).
        NativeArray<float> foodTrail;      // [ReadOnly]
        /// [0] = Anregung durch heimgekehrte Sammlerinnen, [1] = Hunger der Kolonie 0..1.
        NativeArray<float> recruit;        // [ReadOnly]
        /// Futtersuche (Duftspur, Gedächtnis, Rekrutierung); on = 0: alte Regeln.
        ForageView forage;
        byte foodOn = 0;
        float cropCapacity = 0.0f;

        NativeArray<Corpse> corpses;       // [ReadOnly]
        NativeArray<float> sick;           // [ReadOnly] je Ameise: Krankheit gerochen 0..1 (Hygiene), leer = nie
        NativeArray<float4> midden;        // [ReadOnly]
        int corpseCount = 0;               // liegende Leichen (Stats), 0 = nicht suchen

        // Arbeitsteilung und Ruhegruppen (TaskAlloc.h, Paket B)
        byte tasksOn = 0;
        TaskSettings ts{};
        uint seed = 0;
        int64_t tick = 0;
        TaskZones zones{};
        NativeArray<AntTask> tasks;
        NativeArray<float> taskStim;       // [ReadOnly]
        NativeArray<float> restLoad;       // [ReadOnly] Belegung der Ruheplätze, 1 = voll (AntSystem::RestLoad)
        NativeArray<int> waitMap;          // [ReadOnly] draußen Wartende im Umkreis (AntSystem::WaitMap)
        NativeArray<int4> foragerRest;     // [ReadOnly] ruhende Sammlerinnen (AntSystem::ForagerRest)
        NativeArray<int> huddle;           // [ReadOnly] Schlafende je 4-mm-Zelle
        NativeArray<AntBio> bio;           // [ReadOnly]
        float lazyShare = 0.0f;            // Anteil der fast untätigen Arbeiterinnen (TaskRules::LazyShare)
        float workers = 0.0f;              // Arbeiterinnen der Kolonie
        float digRoom = 1.0f;              // 1 = noch keine Gräberin, 0 = im Zeitraffer graben schon genug (TaskSettings.digShareMax)
        float digBook = 1.0f;              // Zeitraffer-Verbuchung beim Graben (mehr Gräberinnen im Zeitraffer, siehe TaskSettings.digBookStart)
        int broodPlaces = 0;               // Ruheplätze in der Brutkammer (Stats BroodRestPlaces)
        int broodRest = 0;                 // Belegung der Brutkammer in % (Stats BroodRestFull): ab 100 ruht der übrige Innendienst in der nächsten freien Kammer
        int3 heapAt; float heapR = 0.0f;  // Ruhehaufen: Zelle der Königin und Radius (Zellen), 0 = keiner
        const int3* hungryLarvae = nullptr; int hungryCount = 0; // Larven, die gefüttert werden wollen (Zellen)
        int2 doorJam = int2(0, 0);         // so viele Tiere (ohne Ruhende) stehen draußen dicht am Haupteingang (x) und am Zweignest (y)
        int3 queenCell = int3(0, -1, 0);   // wo die Königin zu Beginn des Ticks steht (y < 0: keine)
        float lapse = 1.0f;                // Zeitraffer Z (Kolonie-Sekunden je Sim-Sekunde, für die Dauer der Sammlerinnen-Rolle)
        /// Aufträge aus Hygiene und Alarm: haben Vorrang vor allem anderen.
        NativeArray<AntOrder> orders;
        OrderWalker walker;
        const HygieneSettings* hygiene = nullptr;

        NativeArray<Ant> ants;
        NativeArray<AntIntent> intents;

        static constexpr int ModeWork = 0;
        static constexpr int ModeCarry = 1;
        static constexpr int ModeRest = 2;
        static constexpr int ModeForage = 3;
        static constexpr int ModeBrood = 4;
        static constexpr int ModeCorpse = 5;
        /// So lange (s) sucht eine Amme mit Puppe die Puppenkammer, dann legt sie sie im Nest ab.
        static constexpr float BroodCarryMax = 90.0f;
        static constexpr ushort Far = 0xFFFF; // = AntSystem::Far (ushort.MaxValue)

        void Execute(int i);
        /// Nächste hungrige Larve im Umkreis (Zellen), false = keine.
        bool HungryLarva(int3 c, int3& at) const;

        /// Nest voll: Ruhende warten draußen, bis wieder Ruheplätze frei sind.
        bool Spills(int i, float load) const;
        bool BroodFull(int i) const;
        bool ByFood(int3 c) const;
        bool Still(int i, float up = 1.0f) const;
        float Squeeze() const;
        int Waiting(int3 c) const;
        bool InDoorway(int3 c) const;
        bool WaitsOutside(const Ant& a, int i, int3 c);
        bool InPassage(int3 c) const;
        float CropFill(int i, const Ant& a);
        /// Geht eine ruhende Arbeiterin jetzt hinaus, Futter suchen?
        bool StartForaging(Ant& a, int i, bool nurse);
        /// Sammlerin: Kropf voll → heim; Futterstelle merken; leere Futterstelle vergessen.
        void Forage(Ant& a, int i);
        /// Sammlerin auf dem Heimweg (voller Kropf oder zu lange erfolglos gesucht)?
        bool Returning(const Ant& a);
        /// Angekommen in a.cell: graben, ablegen oder die nächste Zelle wählen.
        void Arrive(Ant& a, AntIntent& intent, bool nurse, bool callow, bool feeder = false, int self = -1);
        /// Arbeitsteilung (TaskAlloc.cpp): Aufgabe beenden/wählen, schlafen/aufwachen. Etwa 1× je s je Ameise.
        void ChooseTask(Ant& a, int i, bool callow);
        /// Zu heiß hier und anderswo kühler? cool = Richtung ins Kühle × Stärke 0..1. Überall gleich heiß: false, Flucht hilft nicht.
        bool IsHot(int3 cell, float3& cool) const;
        bool IsCold(int3 cell) const;
        bool AtWall(int3 c);
        void QueenSleep(Ant& a, int i, bool moving);
        bool HasFood(int i, float fill) const;
        /// Faktor auf die Schwelle einer Aufgabe am Ort: unter 1 in der eigenen Heimatzone, darüber weit weg.
        float HomeFactor(int i, int3 cell) const;
        bool ForageStart(Ant& a, int i, float checkSec); // Paket I entscheidet über Kundschaften/Sammeln
        /// Wohin läuft eine ruhende Ameise mit dieser Aufgabe (TaskAlloc.cpp)? home = dort angekommen (bleibt).
        NativeArray<ushort> TaskField(const Ant& a, int i, NativeArray<ushort> fallback, int ci, bool& homeOverride);
        bool AtSurface(int3 c);
        /// Wohin trägt eine Amme ihr Stück Brut? Puppen in die Puppenkammer, Eier und Larven zur Königin.
        NativeArray<ushort> BroodField(const Ant& a);
        /// Zählt freie Zellen im Würfel mit Radius r um c (ohne c selbst). Glas zählt mit glassWeight.
        float Openness(int3 c, int r, float glassWeight);
        float SmellAhead(int3 n, int3 d, const NativeArray<float>& field);
        bool HasAirFace(int3 q);
        bool IsAirIn(int3 q);
        bool IsAirCell(int3 q);
        void Contacts(int3 n, int& soilFaces, int& glassFaces);
        void Count(int3 q, int& soil, int& glass);
        static float DigMoistureFactor(float m);
        int GlassDist(int3 q);
        /// Wo wird gegraben? 1. vorgezeichnete Ausgänge, 2. Kammern, die wachsen sollen, 3. Gang-Enden.
        int ChooseDigTarget(Ant& a, int3 c, int ci, bool worker);
        /// Wie weit ein Gang hier werden darf (Offenheit, ab der kaum noch weitergegraben wird).
        /// Lose Krümel in den 26 Nachbarzellen.
        int LooseAround(int3 q);
        /// Nasse Erde an der Grabstelle oder bis wetStopDist voraus?
        bool WetAhead(int3 n, int3 d);
        /// Aushub in einem verlassenen Gang-Ende oben im Nest ablegen (Wiederverfüllen)?
        bool Backfill(Ant& a, int3 c, int ci);
        float TunnelWidthTarget(const Ant& a, int3 c);
        bool InChamber(int3 q, int4 nearK, int count);
        bool ShouldDrop(Ant& a, int3 c, int ci);
        bool NearLiquid(int3 c);
        bool KeepClear(int3 c) const;
        int FindCorpse(Ant& a, int3 c, int self);
        /// 0 = weiter, 1 = ablegen, 2 = unterwegs ablegen, die nächste trägt sie weiter.
        int ShouldDropCorpse(Ant& a, int3 c);
    };

    /// Was AntApplyJob von einer Ameise wissen muss, gleich nach ihrer Entscheidung notiert (auf dem Kern, der ihre Daten gerade
    /// hat). Bei den meisten gibt es nichts anzuwenden, dann reicht dieser Zettel.
    struct AntNote
    {
        static constexpr byte Alive = 1;   // geschlüpft
        static constexpr byte Work = 2;    // AntApplyJob muss sie ganz ansehen
        static constexpr byte Fed = 4;     // zählt für den Hunger der Kolonie
        static constexpr byte Recruit = 8; // junge Sammlerin
        static constexpr byte Knows = 16;  // kennt eine Futterstelle
        float reserve = 0.0f;
        byte flags = 0;
    };

    /// AntDecideJob, danach je Ameise ihr Zettel.
    struct ANTSIM_API AntDecideNoteJob
    {
        AntDecideJob decide;
        SoilEdit soil{};                   // [ReadOnly]
        AntNote* notes = nullptr;
        float foragerAge = 0.0f;
        byte foodOn = 0, forageOn = 0;
        void Execute(int i);
    };

    /// Führt die Grab- und Ablege-Wünsche nacheinander aus, legt Duftspuren, plant neue Kammern
    /// und befreit verschüttete Ameisen.
    struct ANTSIM_API AntApplyJob
    {
        GridInfo grid{};
        AntParams p{};
        float deepen = 0.0f;               // 1 = Nest noch ganz flach, 0 = tief genug

        /// Einziger Schreibzugriff auf den Boden: Korn nehmen / Korn ablegen.
        SoilEdit soil{};
        NativeArray<Ant> ants;
        NativeArray<AntIntent> intents;    // [ReadOnly]
        const AntNote* notes = nullptr;    // je Ameise, nullptr = alle ganz ansehen
        NativeArray<float> digPher;
        NativeArray<float> trailPher;
        NativeArray<float> buildPher;
        NativeArray<byte> pherBlock;       // wer Duft setzt, markiert hier den Block (PherBlock Zellen)
        NativeArray<byte> exitMark;
        NativeArray<int> stats;
        NativeArray<int> heightMap;        // [ReadOnly]
        NativeArray<int> initialHeight;    // [ReadOnly]
        NativeArray<float4> chambers;
        NativeArray<float4> shapes;
        /// Brut: getragene Puppen wandern mit ihrer Amme, abgelegte bleiben liegen.
        NativeArray<Brood> brood;

        float dt = 0.0f;
        int64_t tick = 0;
        byte foodOn = 0;
        byte forageOn = 0; // 1 = Spur legt und verwaltet Foraging
        NativeArray<AntFood> food;         // [ReadOnly]
        /// Futterspur je Spalte; wird hier gelegt und verfliegt hier.
        NativeArray<float> foodTrail;
        /// [0] = Anregung durch Heimkehrerinnen, [1] = Hunger der Kolonie (für den nächsten Tick).
        NativeArray<float> recruit;
        /// [0] = verlassenes Gang-Ende (Zellindex), an dem eine Kammer entstehen soll (NestFieldJob), -1 = keins.
        NativeArray<int> tipRequest;
        NativeArray<Corpse> corpses;
        TaskZones zones{};
        NativeArray<float> zoneDig;        // frisch gegrabene Ladungen je Zone (Reiz Graben)
        NativeArray<float> zoneBuild;      // frisch abgelegte Krümel draußen je Zone (Reiz Bauen)
        float stickMoisture = 0.25f;       // ab dieser Feuchte kleben lose Krümel (Bodensystem)
        NativeArray<byte> carryLoads;      // Viertel-Ladungen, die jede Ameise gerade trägt
        float book = 1.0f;                 // Zeitraffer-Verbuchung: so viele Ladungen zählt eine Grabhandlung (ColonyClock)

        NativeArray<byte> wetZone;         // [ReadOnly] dort wird nicht gegraben (SoilWater)
        NestDoors doors;                   // Haupteingang, Zweignest
        float digDemand = 0.0f;            // wie viel Nest noch fehlt (0..1)

        bool InAnyChamber(int3 q);
        int DriveGallery(int3 at, int3 dir, int rem, byte mark, Random& rng);
        int3 Bend(int3 dir, int turn, Random& rng, float down) const;
        bool Untouched(int3 q, int3 d, int length) const;
        int Shoulder(int3 c) const; // so viele der acht Säulen ringsum reichen bis höchstens eine Zelle unter c
        void Scent(int3 at, int3 dir, float strength); // Grabduft den Aufstieg entlang; 0 = Baustelle fertig, Duft weg
        /// Neue Kammer planen (entlang der Gänge alle paar Zentimeter, erst klein mit Stufe 0,5).
        void MaybePlanChamber(int3 dug, Random& rng, bool atTip);
        void Execute();
    };
}
