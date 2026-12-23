// Alarm, Verteidigung und Fremderkennung (Paket K, Studien-Dokument "Alarm, Verteidigung und Fremderkennung").
//
// - Alarmduft (Undecan) und Ameisensäure sind zwei Duftwolken im 4-mm-Gitter. Sie breiten sich nur durch Luft aus
//   (Gänge, Kammern, draußen) und verfliegen mit scentLife. Undecan zieht an und erregt, Säure vertreibt.
// - Erregte Tiere laufen schneller, brechen ihre Aufgabe ab und geben selbst Duft ab, solange der Auslöser da ist
//   (Fremde in Fühlernähe oder eine Störung von außen).
// - Fremde werden erst beim Betasten erkannt. Stufen: betasten, drohen, beißen und spritzen. Allein oder in einer
//   kleinen Kolonie flieht eine Ameise eher.
// - Störung (Erschütterung, Licht, Öffnen): Ammen tragen Brut in die tiefste Kammer, die Königin zieht mit.
// - Nach einem Vorfall am Eingang bleiben alte Arbeiterinnen eine Weile als Wache dort.
//
// Alles hier rechnet in Verhaltenssekunden.
#pragma once
#include <vector>
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntOrders.h"
#include "antsim/AlarmSettings.h"

namespace AntSim
{
    class SimWorld;

    /// Eine fremde Ameise (andere Kolonie, derselbe Körperbau).
    struct Intruder
    {
        static constexpr byte None = 0;
        static constexpr byte Wander = 1;  // läuft umher
        static constexpr byte Fight = 2;   // wehrt sich
        static constexpr byte Flee = 3;    // läuft weg vom Nest
        Ant body;             // Lage, Laufrichtung, Größe
        AntOrder walk;
        byte state = 0;       // None = Platz frei
        byte colony = 1;      // Kennung des Kolonieduftes (eigene Kolonie = 0)
        int attackers = 0;    // so viele beißen gerade
        float harm = 0.0f;    // 1 = tot
        float time = 0.0f;    // s im Terrarium
    };

    struct AlarmStat
    {
        static constexpr int Excited = 0;     // erregte Arbeiterinnen
        static constexpr int Emitting = 1;    // geben gerade Alarmduft ab
        static constexpr int Intruders = 2;
        static constexpr int Inspected = 3;   // Betastungen
        static constexpr int Recognized = 4;  // davon als fremd erkannt
        static constexpr int Attacks = 5;
        static constexpr int Retreats = 6;    // erkannt, aber zurückgewichen
        static constexpr int IntrudersKilled = 7;
        static constexpr int WorkersKilled = 8;
        static constexpr int Guards = 9;
        static constexpr int BroodEvacuated = 10;
        static constexpr int Evacuating = 11; // 1 = Brut und Königin sollen in die Tiefe
        static constexpr int SafeChamber = 12;
        static constexpr int BroodReturned = 13; // nach dem Räumen des Nests wieder heimgetragen
        static constexpr int NestsLeft = 14;     // so oft hat die Kolonie das Nest geräumt
        static constexpr int Shakes = 15;        // Körperzittern (alle)
        static constexpr int ShakesPassed = 16;  // davon von einer Nachbarin übernommen
        static constexpr int Count = 17;
    };

    class ANTSIM_API Alarm
    {
    public:
        static constexpr int MaxIntruders = 32;
        /// Alarmduft (Undecan) und Ameisensäure je 4-mm-Zelle (AntSystem::CrowdGrid).
        NativeArray<float> Scent, Acid;
        NativeArray<Intruder> Intruders;
        /// Verletzung je Ameise (1 = tot), heilt langsam.
        NativeArray<float> Harm;
        /// Körperzittern je Ameise: noch so viele Sekunden (0 = zittert nicht). Fürs Zeichnen.
        NativeArray<float> Shake;
        /// Weg in die tiefste fertige Kammer (nur während einer Flucht aktuell).
        NativeArray<ushort> DistSafe;
        NativeArray<int> Stats;

        void Init(SimWorld& w);
        void ScheduleTick(SimWorld& w, float tickSeconds);
        /// Raster wurde größer (zweites Terrarium): Felder umziehen.
        void Regrid(const GridInfo& from, const GridInfo& to);
        void Dispose();

        /// Störung von außen (Klopfen, Licht, Deckel öffnen). strength 0..1; ab 0,5 wird die Brut in Sicherheit gebracht. reach = cm Tiefe, nach denen noch 1/e ankommt.
        void Disturb(SimWorld& w, float strength, float reach = 10.0f);
        /// Fremde Ameisen setzen (Rand der Oberfläche, wenn cell.x < 0). Rückgabe: wie viele Platz hatten.
        int AddIntruders(SimWorld& w, int count, int3 cell = int3(-1, -1, -1));
        void RemoveIntruders();
        /// Duft an einer Stelle abgeben (field = Scent oder Acid).
        void Emit(NativeArray<float>& field, SimWorld& w, int3 cell, float amount);
        /// Ameise i zittert mit dem ganzen Körper und warnt, wen sie berührt.
        void StartShake(SimWorld& w, int i, bool passed = false);
        /// Läuft gerade eine Flucht mit Brut?
        bool Evacuating() const { return evacLeft > 0.0f || returning; }

    private:
        friend struct SaveAccess; // Spielstand (SaveGame.cpp)
        AntGrid nearby;
        std::vector<int> safeQueue;
        std::vector<float> shakeWait; // je Ameise: s bis sie wieder zittern kann
        int shaking = 0;              // so viele zittern gerade
        void Shakes(SimWorld& w, const OrderWalker& walk, float dt);
        std::vector<float> adapt; // je Ameise: Duft, an den sie sich gewöhnt hat
        std::vector<float> flow, open, link[3]; // [nicht speichern] Zwischenwerte der Ausbreitung
        int3 lo, hi;                            // Bereich, in dem Duft liegt
        bool scentOn = false;
        int safe = -1;
        float disturbLeft = 0.0f, evacLeft = 0.0f, guardNeed = 0.0f, shook = 0.0f, returnTime = 0.0f, lamp = 0.0f;
        int lampMode = 0;
        int3 camp;                              // Lagerplatz draußen (y < 0: keiner)
        bool returning = false;
        Random rng;

        void Diffuse(SimWorld& w, float dt);
        void MeasureAir(SimWorld& w);
        void Excite(SimWorld& w, const OrderWalker& walk, float dt);
        void Meetings(SimWorld& w, const OrderWalker& walk, float dt);
        void MoveIntruders(SimWorld& w, const OrderWalker& walk, float dt);
        void Orders(SimWorld& w, const OrderWalker& walk, float sec);
        void Evacuate(SimWorld& w, const OrderWalker& walk);
        void Pace(SimWorld& w);
        int SafeChamber(SimWorld& w);
        bool FindCamp(SimWorld& w, const OrderWalker& walk);
        float Boldness(SimWorld& w, int i, int friends);
    };
}
