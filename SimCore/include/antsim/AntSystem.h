// Port von Assets/AntSim/Runtime/AntSystem.cs.
// Bereich Ameisenverhalten: Königin, Brut, alle Arbeiterinnen, ihre Duftstoffe, Kammern und das Wachsen der Kolonie.
// Liest den Boden (SoilSystem) und verändert ihn nur über SoilEdit (Korn nehmen / Korn ablegen).
//
// Wie ein echtes Lasius-niger-Nest entsteht (vereinfacht):
// - Die Königin sitzt mit der Brut in der Brutkammer (Gründungskammer). Aus Puppen schlüpfen neue Arbeiterinnen.
// - Junge Arbeiterinnen sind Ammen und bleiben bei der Brut. Die anderen ruhen in Kammern.
// - Ob eine Arbeiterin gräbt, hängt vom Platzbedarf der Kolonie ab und von ihrer persönlichen Reizschwelle.
// - Wird eine Kammer zu eng, wird sie größer gegraben. Ist sie fertig, bekommt sie neue Ausgänge.
//   Gänge, die weit genug von anderen Kammern weg sind, bekommen eine neue Kammer. So wächst das Nest in Stufen.
#pragma once
#include "antsim/Api.h"
#include <memory>
#include <cstdint>
#include <vector>
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"
#include "antsim/AntJobs.h"
#include "antsim/SoilSystem.h"
#include "antsim/AntOrders.h"

namespace AntSim
{
    struct PassMemo; // AntNestJobs.h
    struct AntFood; // antsim/Nutrition.h
    class SimWorld;

    class ANTSIM_API AntSystem
    {
    public:
        static constexpr int MaxChambers = 64;
        static constexpr ushort Far = 0xFFFF; // ushort.MaxValue

        AntSettings* Settings = nullptr;
        /// Die Welt, zu der diese Kolonie gehört (Zugriff auf Bio, Clock, Habitat, Foraging, ...). Setzt SimWorld::Init.
        SimWorld* World = nullptr;
        /// Feste Nestlage aus der Umgebung (Habitat): Spalte x/z, y = Tiefe der Gründungskammer. Setzt SimWorld vor Init.
        bool FixedNest = false;
        int3 NestAt;

        /// Alle Ameisen. [0] ist die Königin, danach die Arbeiterinnen (noch nicht geschlüpfte = Unborn).
        NativeArray<Ant> Ants;
        /// Brut: Eier, Larven, Puppen (Stadium None = leer / schon geschlüpft).
        NativeArray<Brood> BroodItems;
        /// Duftstoffe je Zelle (gleiches Raster wie der Boden).
        NativeArray<float> DigPher, TrailPher, BuildPher;
        NativeArray<byte> PherBlocks; // je PherBlock Zellen: hier kann Duft liegen (wer Duft setzt, markiert)
        /// Kammern: xyz = Mitte (Zelle), w = 0 unbenutzt, sonst 1 + geplante Ausgänge. [0] = Brutkammer der Königin.
        NativeArray<float4> Chambers;
        /// Kammer-Form: Halbachsen x, y, z (mm) und w = Ausbaustufe 0..1.
        NativeArray<float4> ChamberShape;
        /// Kammer-Zustand: x = Platz, wenn fertig ausgebaut (mm³), y = schon gegraben, z = gebraucht, w = gemachte Ausgänge.
        NativeArray<float4> ChamberInfo;
        /// Weg-Wissen der Ameisen (Schritte bis): nach draußen, zur nächsten Kammer mit Platz, zur Brutkammer.
        NativeArray<ushort> DistOut, DistRest, DistBrood;
        /// Weg zur Puppenkammer (Ammen tragen Puppen dorthin).
        NativeArray<ushort> DistFree;    // zum nächsten freien Ruheplatz (leer, solange alle Platz haben)
        NativeArray<ushort> DistStray;   // zu Eiern und Larven am falschen Platz (leer, wenn keine)
        NativeArray<ushort> DistPupa;
        /// Vorgezeichnete Ausgänge aus Kammern (Richtung + Restlänge je Erdzelle, 0 = keiner).
        NativeArray<byte> ExitMark;
        /// Arbeitende Ameisen je 4-mm-Zelle (Gedränge).
        NativeArray<int> Crowd;
        /// Je Ameise der zuletzt gezählte Crowd-Index (für schnelles Nullen, siehe CrowdCountJob).
        NativeArray<int> CrowdTouched;
        const void* CrowdTouchedFor = nullptr; // Crowd-Speicher, zu dem CrowdTouched gehört
        /// Zähler, Index siehe AntStat.
        NativeArray<int> Stats;
        /// Tempo-Faktor je Ameise aus der Bewegungsschicht (AntMotion): 0 = steht gerade (Stopp, Putzen, Begegnung).
        NativeArray<float> GaitSpeed; // [nicht speichern]
        /// Verkehr im Gang aus der Bewegungsschicht (Traffic.h); SimWorld setzt sie vor jedem Tick. traffic.on = 0: aus.
        NativeArray<byte> Traffic; // [nicht speichern]
        AntSim::TrafficGrid TrafficGrid{}; // [nicht speichern]
        TrafficParams TrafficP{};
        TrafficFlow TrafficF{}; // [nicht speichern]
        /// Futterspur auf der Oberfläche, je Spalte (x + Breite · z).
        NativeArray<float> FoodTrail;
        /// [0] = Anregung durch heimgekehrte Sammlerinnen, [1] = Hunger der Kolonie 0..1.
        NativeArray<float> Recruit;
        /// Tote Arbeiterinnen (fürs Zeichnen: liegen zusammengekrümmt, werden getragen, Abfallhaufen draußen).
        NativeArray<Corpse> Corpses;
        /// [0]: xyz = Mitte des Abfallhaufens (Zelle), w = Leichen darauf (0 = noch keiner).
        NativeArray<float4> Midden;
        static constexpr int MaxCorpses = 256;
        /// Arbeitsteilung (TaskAlloc.h): Aufgabe/Schlaf je Ameise, Reiz je 8-mm-Zone × Aufgabe, Schlafende je 4-mm-Zelle,
        /// Ameisen je Aufgabe ([16] = schlafend), frisch gegraben/abgelegt je Zone, Zusatz-Bedarf je Aufgabe (andere Pakete).
        NativeArray<AntTask> TaskState;
        NativeArray<byte> CarryLoads;   // Viertel-Ladungen je Ameise (Graben mit Füllstand)
        NativeArray<float> TaskStim;
        NativeArray<byte> StimOn;     // je Zone: irgendein Reiz ist nicht 0
        NativeArray<int4> ForagerRest;       // Plätze ruhender Sammlerinnen: [0].x = Anzahl, danach Zelle und Zahl der Nachbarinnen (≤ 3 Zellen)
        NativeArray<int> WaitMap;           // draußen Wartende im Umkreis von 12 × 12 mm, je 4-mm-Feld (an dessen erster Spalte)
        NativeArray<float> RestLoad;        // Ruhende je Ruheplatz im 4-mm-Block (1 = voll)
        NativeArray<int> Huddle;
        std::vector<int3> hungryLarvae;    // Zellen der Larven, die gefüttert werden wollen
        NativeArray<int> TaskCount;
        NativeArray<float> ZoneDig, ZoneBuild;
        NativeArray<float> TaskNeed;
        /// [0] = Sekunden seit der letzten Fütterung der Königin (Reiz "Königin pflegen").
        NativeArray<float> QueenFed;
        TaskZones Zones{};
        /// Aufträge aus Hygiene und Alarm (OrderWalk::None = keiner, dann gilt die normale Aufgabenwahl).
        NativeArray<AntOrder> Orders;
        /// Laufschritt nach Auftrag mit dem jetzigen Boden und Weg-Wissen.
        OrderWalker Walker(float dt) const;
        /// Ernährung aus der Bewegungsschicht (Nutrition); SimWorld setzt sie vor jedem Tick. Leer = ohne Hunger.
        NativeArray<AntFood> Food; // [nicht speichern]
        NativeArray<float4> FoodSources; // [nicht speichern]
        bool FoodOn = false;
        float CropCapacity = 0.6f;

        // (in C# privat)
        NativeArray<int> tipRequest;
        std::shared_ptr<PassMemo> passMemo; // Merkzettel der Wege-Berechnung (NestFieldJob), kein Zustand
        NativeArray<AntFood> noFood; // [nicht speichern]
        NativeArray<float4> noSources; // [nicht speichern]

        AntSim::CrowdGrid CrowdGrid{};
        int3 NestEntrance;
        /// Eingang des Zweignests im zweiten Terrarium (y < 0 = keins).
        int3 SecondEntrance = int3(0, -1, 0);
        NestDoors Doors() const;
        /// Zweignest: Bewohnerinnen, Volumen (mm³) und eigener Platzbedarf, siehe SimWorld::ScheduleSettlers.
        int SecondAnts = 0, SecondVolume = 0;
        float SecondDemand = 0.0f;
        bool SecondFound = false;   // eine Kundschafterin war schon drüben
        float settleWait = 0.0f;
        /// Kurzer Schacht mit kleiner Kammer an der Frontscheibe bei Spalte x (zweites Terrarium). false = kein Platz.
        bool DigSecondNest(SoilSystem* soil, int x);
        /// 0..1: Wie viel Nest fehlt noch? Bei 0 hören die Ameisen auf, Gänge zu graben (Grab-Stopp).
        float DigDemand = 1.0f;
        /// Simulationszeit (s) des letzten Ticks, für Tag/Nacht und Wärme.
        float SimTime = 0.0f;
        /// Tageszeit 0..1 (0 = Lampe an, 0,25 = Mittag, 0,5 = Lampe aus, 0,75 = Mitternacht) – fürs Licht der Lampe.
        float DayPhase() const;
        /// Erdtemperatur (°C) in so vielen mm unter der ursprünglichen Oberfläche (für eine Wärme-Ansicht).
        float TemperatureAt(float depthMm) const;
        /// Lebensdauer des Bauduftes in s bei der Luft am Eingang.
        float BuildLife() const;
        /// 0..1: Wie viel Tiefe fehlt dem Nest noch? (erst tief, dann breit)
        float LatePhase() const; // 0 = Anfang (verzweigt, flach), 1 = danach geht es in die Tiefe
        float LateRatio() const; // Hohlraum im Verhältnis zu dem, der als Anfang gilt
        float DeepFirst() const; // Vorrang des Schachts, für sehr große Kolonien höher
        float RoomWork() const; // 0..1: wie viel Arbeit angefangene Kammern bieten
        int EntrancesMissing = 0; // so viele Nesteingänge fehlen dem Alter der Kolonie nach noch (StartGalleries)
        float Deepen = 1.0f;

        // (in C# privat)
        int soilTop = 0;
        NativeArray<AntIntent> intents; // [nicht speichern]
        std::vector<AntNote> notes;     // [nicht speichern] zwischen Entscheiden und Anwenden
        NativeArray<int> queueOut, queueRest, queueBrood, queuePupa, queueStray, queueFree, queueLen;
        AntParams p{};
        GridInfo grid{};
        uint seed = 0;

        /// Schon geschlüpfte Arbeiterinnen (ohne Königin).
        int ActiveAnts() const { return Stats.IsCreated() ? Stats[AntStat::Hatched] : 0; }
        /// So tief bleibt der Weg am Ausgang frei von Ruhenden: Ein kleines Volk verstopft ihn nicht und hat noch kaum Tiefe
        int RestDoor() const { return (int)((float)Settings->tasks.restDoor * math::saturate((float)(ActiveAnts() - 50) / 200.0f)); }

        /// Grab-Ziel in mm³ je Ameise: Die Fläche wächst langsamer als die Zahl der Tiere (Toffin 2009).
        static float NestPerAnt(const AntSettings& s, int ants)
        {
            float v = s.nestVolumePerAnt * math::pow(50.0f / (float)math::max(50, ants), math::max(0.0f, s.nestVolumeFade));
            return math::max(v, math::min(s.nestVolumeMin, s.nestVolumePerAnt));
        }

        /// Ziel-Nestvolumen in Zellen für die jetzige Koloniegröße.
        float NestAge() const; // das Nest wird auch bei gleicher Zahl von Tieren langsam weiter ausgebaut
        float Nature(uint which) const; // Eigenart der Kolonie
        float NestTarget() const
        {
            return math::max(1.0f, NestPerAnt(*Settings, ActiveAnts()) * ActiveAnts() * NestAge() * NestNature() * math::pow(grid.cell * 10.0f, -3.0f));
        }

        /// Eigenart der Kolonie: manche graben mehr, manche weniger. Der Anfang bleibt bei allen gleich.
        float NestNature() const;

        /// 0..1: Wie weit ist das Nest für die jetzige Koloniegröße fertig gegraben?
        float NestProgress() const
        {
            return Stats.IsCreated() ? math::saturate(Stats[AntStat::NestVolume] / NestTarget()) : 0.0f;
        }

        void Init(AntSettings* s, SoilSystem* soil, uint seed);
        uint NestSeed() const { return seed; } // Nest-Nummer: daraus folgen die festen Eigenarten je Ameise
        /// Raster wurde größer (zweites Terrarium): Felder umziehen.
        void Regrid(const GridInfo& from, const GridInfo& to);

        /// Ein Simulationsschritt der Ameisen (läuft vor der Sandphysik): Brut entwickeln, Wege und Kammern
        /// aktualisieren, Gedränge zählen, entscheiden (parallel), Graben/Ablegen ausführen, Duftstoffe verfliegen lassen.
        void ScheduleTick(int64_t tick, float tickSeconds, SoilSystem* soil);

        /// Nach den Ticks: Grab-Stopp nachführen (Toffin et al. 2009).
        void AfterTicks();

        void Dispose();
        /// Einstellungen neu einlesen, ohne Neustart (Werte, die nur Größen festlegen, wirken erst bei Init).
        void RefreshParams();
        ~AntSystem() { Dispose(); }

        // (in C# privat)
        static NativeArray<ushort> NewDist(int n);
        /// Gründungskammer der Königin (kurzer Schacht + kleine Kammer, Lage aus der Nest-Nummer).
        void DigFoundingChamber(SoilSystem* soil);
        /// Freie Zelle auf dem Boden der Brutkammer (dort liegen Königin und Brut).
        int3 FloorCell(SoilSystem* soil, Random& rng);
        void SpawnAnts(SoilSystem* soil, int count);
    };
}
