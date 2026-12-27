// Arbeitsteilung (Paket B): 16 Aufgaben mit örtlichen Reizen, Schwelle × Altersfaktor, Effizienz je Ameise,
// Aufhören mit fester Rate; dazu Ruhe in Gruppen (schlafen, aufwachen, zusammenrücken).
//
// Studien-Dokument: Ulrich et al. 2021 (Schwelle + Effizienz + Bedarf der Larven), Mersch 2013 (Raumtreue),
// Depickère 2004 (Ruhegruppen), Cassill 2009 (Nickerchen).
// - Reize gelten je Zone (8-mm-Würfel), Sammeln/Kundschaften/Wasser/Blattläuse je Kolonie (bis Paket I/H liefern).
// - Reiz je s: + stimGrow · Bedarf − stimWork · Summe der Effizienzen aller, die gerade daran arbeiten.
// - Eine freie Ameise prüft etwa 1× je s alle Aufgaben in zufälliger Reihenfolge: Start mit S^n / (S^n + θ^n).
// - Rolle (Amme, Innendienst, Sammlerin) wird nicht gespeichert; sie ergibt sich aus Alter, Größe, Ort und Reiz.
// Hygiene, Abfall, Wache und Putzen macht Paket K (eigene Aufträge), Futter teilen/füttern Paket C,
// Futtersuche im Detail Paket I. Hier wird nur entschieden, WER WAS tut und WO er ruht.
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"
#include "antsim/TaskSettings.h"

namespace AntSim
{
    struct AntBio;
    struct AntFood;
    struct AntOrder;
    struct ForagerMind;
    struct ForageSource;

    struct Task
    {
        static constexpr byte Rest = 0;        // nichts über der Schwelle: ruhen (schlafen oder dösen)
        static constexpr byte QueenCare = 1;   // Königin pflegen und füttern
        static constexpr byte BroodCare = 2;   // Eier und Larven lecken und sortieren
        static constexpr byte FeedLarvae = 3;  // Larven füttern (Fütterung selbst: Paket C)
        static constexpr byte BroodMove = 4;   // Brut umtragen (Wärme, Feuchte)
        static constexpr byte HatchHelp = 5;   // Schlupfhilfe an reifen Puppen
        static constexpr byte FoodRelay = 6;   // Futter abnehmen und weiterreichen (nahe am Eingang)
        static constexpr byte Groom = 7;       // Putzen (Paket K)
        static constexpr byte Dig = 8;         // Graben
        static constexpr byte Haul = 9;        // Aushub und Tote tragen
        static constexpr byte Build = 10;      // Bauen draußen (lose Krümel, Bauduft)
        static constexpr byte Guard = 11;      // Eingang bewachen (Paket K)
        static constexpr byte Scout = 12;      // Kundschaften
        static constexpr byte Forage = 13;     // Sammeln an bekannter Quelle
        static constexpr byte Aphids = 14;     // Blattläuse melken und schützen
        static constexpr byte Water = 15;      // Wasser holen
        static constexpr int Count = 16;
        static constexpr int Asleep = 16;      // Zähler-Index: schlafende Ameisen (in TaskCount)
        static constexpr int CountWithSleep = 17;
    };

    /// Zustand der Aufgabenwahl je Ameise (gleiche Nummern wie Ants).
    struct AntTask
    {
        byte task = Task::Rest;
        byte asleep = 0;       // 0 = wach, 1 = Nickerchen in der Ruhegruppe (Fühler angelegt), 2 = sitzt zwischen zwei Nickerchen still, aber wach
        ushort zone = 0;       // Zone, in der die Aufgabe begann (Grabstelle)
        float since = 0.0f;    // Sekunden in der jetzigen Aufgabe
        float outT = 1e9f;     // Kolonie-Sekunden seit sie zuletzt draußen suchte/sammelte (Rolle Sammlerin fürs Ruhen)
        byte moves = 0;        // ruht, muss aber aus einem überfüllten Platz weg: läuft zügig (GaitTickJob)
    };

    /// Zonen-Raster für die Reize (8 mm).
    struct TaskZones
    {
        static constexpr int Cell = 8;
        int3 size;
        static TaskZones Create(const GridInfo& g)
        {
            TaskZones z;
            z.size = (g.size + Cell - 1) / Cell;
            return z;
        }
        int Count() const { return size.x * size.y * size.z; }
        int Index(int3 cell) const
        {
            int3 q = math::clamp(cell / Cell, int3(0, 0, 0), size - 1);
            return q.x + size.x * (q.y + size.y * q.z);
        }
        /// Zellen-x in der Mitte von Zone z.
        int CenterX(int z) const { return z % size.x * Cell + Cell / 2; }
    };

    namespace TaskRules
    {
        /// Viele finden keinen Platz im Nest: so viel dichter rücken die Ruhenden zusammen (1 = normal)
        inline float Tight(const TaskSettings& s, int waiting, int ants)
        {
            if (s.restAirTight <= s.restAir || s.restAir <= 0.0f) return 1.0f;
            return math::lerp(1.0f, s.restAirTight / s.restAir, math::saturate(5.0f * (float)waiting / (float)math::max(1, ants) - 0.1f));
        }

        /// Ruheplätze in einem 4-mm-Block: nach der Fläche mit Halt (mindestens 3), aber nie mehr, als Leiber in die Luft passen (mindestens 1).
        inline float RestPlaces(float perArea, float perAir, int spots, int air, float mm)
        {
            const float area = math::max(3.0f, perArea * mm * mm * (float)spots);
            return perAir > 0.0f ? math::min(area, math::max(1.0f, perAir * mm * mm * mm * (float)air)) : area;
        }

        /// Welche Aufgaben sucht diese Ameise in der Nähe der Brut, welche draußen? (für Altersfaktor und Größe)
        inline bool BroodTask(int t) { return t >= Task::QueenCare && t <= Task::HatchHelp; }
        inline bool OutsideTask(int t) { return t == Task::Build || t == Task::Scout || t == Task::Forage || t == Task::Aphids || t == Task::Water || t == Task::Guard; }
        inline bool ColonyTask(int t) { return t == Task::Scout || t == Task::Forage || t == Task::Aphids || t == Task::Water; }
        /// Aufgaben, die diese Datei vergibt (die anderen gehören Paket K).
        inline bool Mine(int t) { return t != Task::Groom && t != Task::Guard && t != Task::Rest; }

        /// Alter in Kolonietagen, das zur Rolle gehört (Umkehrung von ColonyYear::SetRoles). Fehlt eine Altersgruppe, gelten
        /// die jüngsten 25 % als Ammen: dann müssen auch ihre Schwellen die einer Amme sein.
        inline float RoleDays(const AntParams& p, float age)
        {
            if (age < p.callowAge) return 2.0f * age / math::max(1.0f, p.callowAge);
            if (age < p.nurseAge) return 2.0f + 28.0f * (age - p.callowAge) / math::max(1.0f, p.nurseAge - p.callowAge);
            if (age < p.foragerAge) return 30.0f + 10.0f * (age - p.nurseAge) / math::max(1.0f, p.foragerAge - p.nurseAge);
            return 40.0f + (age - p.foragerAge) / 864.0f;
        }

        /// Folgt dieses Stück der Wärme? Puppen immer, Larven bei larvaWarm, aber nur halb gewachsene:
        /// Eier und kleine Larven bleiben feucht und nah an der Königin (Doc: "Sortieren").
        inline bool Follows(const Brood& b, bool larvaWarm, const AntParams& p)
        {
            return b.stage == Brood::Pupa || (b.stage == Brood::Larva && larvaWarm && b.age >= p.larvaGrown * p.larvaSeconds);
        }

        /// Liegt dieses Stück Brut am falschen Platz? Was der Wärme folgt, gehört in die Puppenkammer pk, der Rest zur Königin in Kammer 0.
        inline bool BroodMisplaced(const Brood& b, bool larvaWarm, const AntParams& p, const NativeArray<float4>& chambers, const NativeArray<float4>& shapes, int pk)
        {
            if (Follows(b, larvaWarm, p)) return chambers[pk].w > 0.0f && !ChamberUtil::Inside(b.cell, chambers[pk], shapes[pk]);
            return !ChamberUtil::Inside(b.cell, chambers[0], shapes[0]);
        }

        /// Was tut sie gerade wirklich (Anzeige, Zähler)? Aufträge (Läuse bewachen, Abfall, Wache) und getragene Lasten zählen
        /// als ihre Aufgabe (foodRole = AntFood::role: Nestgenossin putzen), auch wenn sie nicht über eine Reizschwelle vergeben wurden.
        ANTSIM_API byte Doing(const Ant& a, const AntTask& tk, const AntOrder* order, const ForagerMind* mind, const NativeArray<ForageSource>& sources, byte foodRole = 0);

        /// Altersfaktor der Schwelle (Doc: Brutpflege 0,5 beim Schlupf → 2 mit 80 Tagen, Außenarbeit umgekehrt;
        /// Graben: Junge selten (19 %), Alte oft (82 %)).
        inline float AgeFactor(const TaskSettings& s, int t, float ageDays)
        {
            float f = math::saturate(ageDays / math::max(1.0f, s.ageFull));
            if (BroodTask(t)) return 0.5f + 1.5f * f;
            if (OutsideTask(t)) return 2.0f - 1.5f * f;
            if (t == Task::Dig || t == Task::Haul) return 2.6f - 2.0f * f; // Junge graben selten (19 %), Alte oft (82 %)
            return 1.0f;
        }

        /// So oft fängt ein Tier dieses Alters im Vergleich zum Mittel an zu graben (Junge 19 %, Alte 82 %). Wirkt auch, wenn der Reiz satt ist.
        inline float DigAge(const TaskSettings& s, float ageDays)
        {
            float f = math::saturate((ageDays - 30.0f) / 10.0f); // Ammen bis 30 Tage, Sammlerinnen ab 40
            return math::max(0.0f, 1.0f + s.digAge * ((0.38f + 1.26f * f) - 1.0f));
        }

        /// Fester Zufallswert −1..1 je Ameise und Aufgabe (Schwelle bzw. Effizienz, gleiche Nest-Nummer = gleiche Tiere).
        inline float Noise(uint seed, int i, int t, uint salt)
        {
            uint h = math::hash(uint3(seed ^ salt, (uint)i * 2654435761u, (uint)t + 1u));
            return (float)(h % 2001u) / 1000.0f - 1.0f;
        }

        /// Fleiß: ein fester Faktor je Ameise, gleich für alle Aufgaben im Nest (über 1 = fleißig). Im Mittel der Kolonie 1, sonst wären
        /// insgesamt mehr Tiere wach, und die zählen als Gedränge und treiben das Graben an.
        inline float Diligence(const TaskSettings& s, uint seed, int i)
        {
            const float d = s.diligence;
            return d > 0.01f ? math::exp(d * Noise(seed, i, 0, 0xF1E1u)) * 2.0f * d / (math::exp(d) - math::exp(-d)) : 1.0f;
        }

        /// Rang 0..1 im Fleiß (0 = faulste), derselbe Zufallswert wie in Diligence.
        inline float DiligenceRank(uint seed, int i) { return 0.5f + 0.5f * Noise(seed, i, 0, 0xF1E1u); }

        /// Anteil der fast untätigen Tiere in einer Kolonie mit so vielen Arbeiterinnen.
        inline float LazyShare(const TaskSettings& s, float workers)
        {
            return math::clamp(s.lazyShare, 0.0f, 0.8f) * math::saturate((workers - s.lazyFrom) / math::max(1.0f, s.lazyFull - s.lazyFrom));
        }

        /// Der Rang als Wert einer Normalverteilung (Näherung): für lognormal verteilten Eifer.
        inline float DiligenceScore(uint seed, int i)
        {
            const float u = math::clamp(DiligenceRank(seed, i), 0.002f, 0.998f);
            return (math::pow(u, 0.135f) - math::pow(1.0f - u, 0.135f)) / 0.1975f;
        }

        /// So oft bricht sie zum Sammeln auf (Mittel der Kolonie 1): wenige machen die meisten Gänge, kleine Nester teilen gleich. In großer Not gehen alle.
        inline float ForageZeal(const TaskSettings& s, uint seed, int i, float workers, float hunger)
        {
            const float sp = s.forageZeal * math::saturate((workers - s.lazyFrom) / math::max(1.0f, s.lazyFull - s.lazyFrom)) * (1.0f - math::saturate(5.0f * hunger - 4.0f));
            return sp > 0.0f ? math::exp(sp * DiligenceScore(seed, i) - 0.5f * sp * sp) : 1.0f;
        }

        /// So oft fängt sie beim Graben etwas an (Mittel der Kolonie 1). need 0..1: bei Not arbeiten alle gleich.
        inline float LazyRate(const TaskSettings& s, uint seed, int i, float share, float need)
        {
            const float low = math::lerp(s.lazyWork, 1.0f, math::saturate(need));
            return (DiligenceRank(seed, i) < share ? low : 1.0f) / (1.0f - share * (1.0f - low));
        }

        inline float Threshold(const TaskSettings& s, uint seed, int i, int t, float ageDays, float size)
        {
            float th = s.thresholdBase * (1.0f + s.spread * Noise(seed, i, t, 0x7A5Bu)) * AgeFactor(s, t, ageDays);
            // Draußen-Arbeit: eine feste Neigung je Ameise (gleich für alle Außenaufgaben), breit gestreut
            if (ColonyTask(t)) th *= math::exp(s.colonySpread * Noise(seed, i, 0, 0x0D7Fu));
            // Graben ausgenommen: Seine Menge ist an den Studien eingestellt und hängt an der Streuung der Schwelle
            else if (t != Task::Dig) th /= Diligence(s, seed, i);
            float sz = size > 0.0f ? size : 1.0f;
            // Größere bleiben eher im Nest (Ulrich 2021), kleinere gehen eher hinaus
            if (OutsideTask(t)) th *= 1.0f + s.sizeEffect * (sz - 1.0f);
            else th *= math::max(0.3f, 1.0f - s.sizeEffect * (sz - 1.0f));
            return math::max(0.02f, th);
        }

        /// Ruht sie als Sammlerin (war in der letzten Zeit draußen auf Futtersuche)?
        inline bool RestsAsForager(const TaskSettings& s, const AntTask& tk) { return tk.outT < s.foragerMemory; }

        /// Ab diesem Anteil des Nest-Ziels (0..1) gräbt diese Ameise nicht mehr an (fest je Ameise).
        inline float DigSatisfied(const TaskSettings& s, uint seed, int i)
        {
            float u = 0.5f + 0.5f * Noise(seed, i, 0, 0x5A71u); // 0..1
            return s.digStopMin + (1.0f - s.digStopMin) * u;
        }

        inline float Efficiency(const TaskSettings& s, uint seed, int i, int t)
        {
            return math::max(0.3f, 1.0f + s.spread * Noise(seed, i, t, 0xEFF1u));
        }

        /// Startwahrscheinlichkeit je Prüfung: S^n / (S^n + θ^n).
        inline float StartChance(float stim, float th, float n)
        {
            if (stim <= 0.0f) return 0.0f;
            float sn = math::pow(stim, n), tn = math::pow(th, n);
            return sn / (sn + tn);
        }
    }

    /// Jede Sekunde: Bedarf je Zone zählen (Brut, Königin, Larven, reife und falsch liegende Puppen, volle Kröpfe,
    /// Gedränge für das Graben, Aushub für das Bauen), Arbeitende je Zone zählen und die Reize nachführen.
    /// Zählt außerdem die Schlafenden je 4-mm-Zelle (Ruhegruppen) und die Ameisen je Aufgabe.
    struct ANTSIM_API TaskZoneJob
    {
        GridInfo grid{};
        AntParams p{};
        TaskSettings s{};
        TaskZones zones{};
        CrowdGrid crowdGrid{};
        uint seed = 0;
        float dt = 1.0f;                 // Sekunden seit dem letzten Lauf
        float digDemand = 0.0f, digDemand2 = 0.0f; // Hauptnest, Zweignest
        float hunger = 0.0f, excite = 0.0f;
        int pupaChamber = 0;
        bool larvaWarm = false;          // Larven gehören in die warme Kammer (AntStat::LarvaWarm)
        byte foodOn = 0;
        float cropCapacity = 0.6f;
        NativeArray<Ant> ants;           // [ReadOnly]
        NativeArray<AntTask> tasks;      // [ReadOnly]
        NativeArray<AntBio> bio;         // [ReadOnly] (leer = ohne Alter in Tagen)
        NativeArray<Brood> brood;        // schreibt nur care
        NativeArray<Corpse> corpses;     // [ReadOnly]
        NativeArray<AntFood> food;       // [ReadOnly]
        NativeArray<float> larvaFood;    // [ReadOnly] Futterstand je Brutstück 0..1 (leer = ohne Hunger der Larven)
        NativeArray<AntOrder> orders;    // [ReadOnly] Aufträge (für den Zähler je Aufgabe)
        NativeArray<ForagerMind> minds;  // [ReadOnly] Futtersuche je Tier (leer = aus)
        NativeArray<ForageSource> sources; // [ReadOnly]
        NativeArray<float> queenFed;     // [0] = s seit der letzten Fütterung der Königin
        float lapse = 1.0f;              // Zeitraffer (AntTask::outT zählt Kolonie-Sekunden)
        NativeArray<float4> chambers;    // [ReadOnly]
        NativeArray<float4> shapes;      // [ReadOnly]
        NativeArray<int> heightMap;      // [ReadOnly]
        NativeArray<int> initialHeight;  // [ReadOnly]
        NativeArray<float> zoneDig;      // frisch gegrabene Ladungen je Zone (AntApplyJob zählt, hier klingt es ab)
        NativeArray<float> zoneBuild;    // frisch abgelegte Krümel draußen je Zone (AntApplyJob zählt, hier klingt es ab)
        NativeArray<float> colonyNeed;   // [ReadOnly] Zusatz-Bedarf je Aufgabe von anderen Paketen (Habitat, Futtersuche), 0..1
        NativeArray<float> stim;         // Reiz je Zone × Aufgabe (Kolonie-Aufgaben in Zone 0)
        NativeArray<byte> stimOn;        // je Zone: irgendein Reiz ist nicht 0 (ruhige Zonen werden übersprungen)
        NativeArray<ushort> distBrood;  // [ReadOnly] 0 = Brutkammer
        NativeArray<float> restLoad;     // Belegung der Ruheplätze je 4-mm-Block (AntSystem::RestLoad)
        NativeArray<byte> cells;         // [ReadOnly]
        NativeArray<ushort> distRest;    // [ReadOnly] 0 = Kammer
        NativeArray<int> waitMap;        // draußen Wartende im Umkreis (AntSystem::WaitMap)
        NativeArray<int4> foragerRest;   // ruhende Sammlerinnen (AntSystem::ForagerRest)
        NativeArray<int> huddle;         // Schlafende je 4-mm-Zelle
        NativeArray<int> taskCount;      // Ameisen je Aufgabe, [Task::Asleep] = schlafend
        NativeArray<int> stats;          // AntStat::Awake = wache Ruhende
        float digFade = 1.0f, buildFade = 1.0f; // Abklingen von zoneDig/zoneBuild je Lauf

        void Execute();
    };
}
