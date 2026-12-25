// Königin, Brut und Jahreslauf (Paket J). Zwei Nutzer derselben Regeln:
//  - ColonyBalance: Kolonie nur als Bilanz (ohne Bewegung), zum Vorspulen und für die Wachstums-Tests.
//  - die laufende Simulation (BroodJob), je Kolonie-Zeitschritt.
// Zahlen und Belege: Studien-Doc. "Annahme" steht dabei, wo das Doc keine Messung nennt.
#pragma once
#include <vector>
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/AntSettings.h"
#include "antsim/YearSettings.h"

namespace AntSim
{
    class SimWorld;

    /// Kaste eines Brutstücks bzw. Geschlechtstiers.
    struct Caste
    {
        static constexpr byte Worker = 0;
        static constexpr byte Gyne = 1; // Jungkönigin
        static constexpr byte Male = 2;
    };

    /// Zusatzwerte je Brutstück (gleicher Index wie AntSystem.BroodItems).
    struct BroodBio
    {
        float progress = 0.0f; // 0..1 im jetzigen Stadium (Wärmesumme / Gradtage der Stufe)
        byte caste = 0;
        byte dormant = 0;      // Larvenruhe: wächst zwar bis zur Reife, verpuppt sich aber erst im nächsten Schub
        byte wintered = 0;     // hat eine Winterruhe hinter sich
        float fed = 0.0f;      // 0..1 wie gut sie als Larve gefüttert wurde (bestimmt die Größe)
    };

    /// Ausgeflogene Jungkönigin: kann ein zweites Terrarium gründen (ColonyYear::DaughterSettings).
    struct Daughter
    {
        uint seed = 1;            // Nest-Nummer der neuen Kolonie
        float fertility = 1.0f;   // halb von der Mutter, halb zufällig (Annahme)
        float flightDay = 200.0f; // Tag im Jahr
    };

    /// Jahresuhr der Königin.
    struct SeasonClock
    {
        float waveDay = -1.0f;    // Tag im laufenden Schub, < 0 = noch keiner (Winter / vor dem ersten Ei)
        float strength = 1.0f;    // 1 nach Kälte, sonst noColdStrength
        float coldSum = 0.0f;     // Kältetage seit dem letzten Schub
        float warmSum = 0.0f;     // warme Tage nach der Kälte
        float meanTemp = 25.0f;   // Tagesmittel der Temperatur bei Königin und Brut
        float queenAge = 0.0f;    // Tage seit dem Hochzeitsflug
        float reserve = 0.0f;     // mg Gründungsreserve
        float eggDebt = 0.0f;     // angefangenes Ei (Bruchteil)
        float orphan = 0.0f;      // Tage seit dem Tod der Königin
        float careless = 0.0f;    // Tage, seit zuletzt eine Arbeiterin Brut oder Königin gepflegt hat
        float lackDays = 0.0f;    // so viele Tage hungert die ganze Brut schon ohne Pause
        byte queenDead = 0;
        byte founding = 0;        // 1 = Königin pflegt selbst: Gründung, oder keine Arbeiterin pflegt mehr
        byte waveCount = 0;
        byte cooled = 0;          // Kälte war lang genug, Uhr ist zurückgesetzt
    };

    /// Die Regeln selbst, ohne Zustand.
    struct ANTSIM_API YearRules
    {
        static float DegreeDays(const YearSettings& s, byte stage);
        /// Fortschritt 0..1 je Tag in diesem Stadium bei temp °C.
        static float DevPerDay(const YearSettings& s, byte stage, float temp);
        /// Sterberisiko eines Brutstücks je Tag (über die Entwicklung verteilt, so dass broodSurvival übrig bleibt; Kälte: Eier werden gefressen).
        static float BroodDeathPerDay(const YearSettings& s, byte stage, float temp);
        /// Form des Legeschubs: Mittelwert 1 über layDays, Gipfel bei wavePeak.
        static float WaveShape(const YearSettings& s, float waveDay);
        /// Eier je Tag. protein 0..1 = Eiweißversorgung, fertility = persönliche Fruchtbarkeit (um 1).
        static float EggsPerDay(const YearSettings& s, const SeasonClock& c, int workers, int brood, float protein, float fertility);
        /// Fruchtbarkeit der Königin (0,67..1,44, fest je Nest-Nummer).
        static float Fertility(uint seed);
        /// Reserve einer Gründungskönigin (mg), je Nest verschieden, unabhängig von der Fruchtbarkeit.
        static float FoundingReserve(const YearSettings& s, uint seed);
        /// Größe einer frisch geschlüpften Arbeiterin (1 = normal): kleine Kolonie und mageres Larvenfutter geben kleine Tiere.
        static float HatchSize(const YearSettings& s, float nanitic, int workers, float fed);
        /// Pflegt niemand (cared = false) für aloneAfter Tage, kehrt die Königin zur Brutpflege zurück; sobald wieder Arbeiterinnen
        /// pflegen, hört sie auf (Le Lay 2026, Majidifar 2024: es zählt die Pflege, nicht die Anwesenheit). true = gerade umgeschaltet.
        static bool BackToBroodCare(const YearSettings& s, SeasonClock& c, bool cared, float days);
        /// mg Reserve, die sie für eine Larve noch braucht: was Arbeiterinnen schon gefüttert haben (bio.fed), kostet sie nichts mehr.
        static float RaiseCost(const YearSettings& s, const BroodBio& bio) { return s.naniticCost * (1.0f - math::saturate(bio.fed)); }
        /// Allein und ohne Reserve: frisst sie jetzt ein eigenes Ei? (je Tag bis zu zwei)
        static bool EatsEgg(const YearSettings& s, SeasonClock& c, int eggs, int larvae, float days, Random& rng);
        /// Zusätzliches Risiko je Tag für eine Königin ohne Reserve, ohne Brut und ohne Arbeiterinnen.
        static float ExhaustedPerDay(const YearSettings& s, const SeasonClock& c, int brood);
        /// Trockenmasse eines Geschlechtstiers in mg (Boomsma & Isaaks): Jungkönigin 4 → 15,5, Männchen 0,9.
        static float SexualMass(const YearSettings& s, byte caste, float ageDays);
        /// Muss eine reife Puppe noch warten? (Männchen erscheinen erst kurz vor dem Schwarmflug)
        static bool HoldPupa(const YearSettings& s, byte caste, float dayOfYear) { return caste == Caste::Male && dayOfYear < s.maleDay; }
        /// Geht eine Larve bei kühler Temperatur in Ruhe? Risiko je Tag.
        static float DormancyPerDay(const YearSettings& s, const SeasonClock& c, float temp);
        /// Füttert die Kolonie alle Larven? 0..1
        static float LarvaCare(const YearSettings& s, int workers, int larvae);
        /// Verpuppen sich reife Larven gerade?
        static bool MayPupate(const YearSettings& s, const SeasonClock& c);

        /// Sterberisiko je Tag durch Alter und Tätigkeit.
        static float AgeDeathPerDay(const YearSettings& s, float ageDays, bool forager);
        /// Dasselbe mit falschem Futter (diet = DietFactor).
        static float WorkerDeathPerDay(const YearSettings& s, float ageDays, bool forager, float diet);
        /// Faktor auf das Sterberisiko durch das Verhältnis Eiweiß zu Zucker (0,2 = bestes Futter).
        static float DietFactor(const YearSettings& s, float proteinToSugar);
        /// Bleibender Schaden durch falsches Futter: wächst, solange diet (= DietFactor) über 1 liegt, und heilt nicht.
        static void DietStrain(const YearSettings& s, float& strain, float diet, float days);
        /// Zusätzliches Risiko je Tag durch das Tagesmittel (Dauerhitze, zu kalte Winterruhe).
        static float ClimateDeathPerDay(float meanTemp);
        /// Dasselbe für eine laufende Ameise nach der Temperatur im Augenblick an ihrem Platz: im Mittel eines warmen Tages
        /// (35/30 °C) genauso viel, aber ohne die Trägheit des Tagesmittels. Über 35 °C übernimmt ShockDeathPerHour.
        static float ClimateDeathAt(float temp);
        /// Risiko je STUNDE durch die Temperatur im Augenblick (Hitzeschock, Frost). acclimated = Winterruhe hinter sich.
        static float ShockDeathPerHour(float temp, bool acclimated);
        /// Königin: Risiko je Tag.
        static float QueenDeathPerDay(const YearSettings& s, float meanTemp, bool founding, float queenAge);
        /// Kältestarre: aktive Arbeiterinnen unter 1,7 °C, an Kälte gewöhnte unter −3,5 °C.
        static bool Torpid(float temp, bool acclimated) { return temp < (acclimated ? -3.5f : 1.7f); }
        /// Winterruhe: kein Sammeln, Kolonie sitzt dicht in der Tiefe.
        static bool Hibernating(const SeasonClock& c) { return c.meanTemp < 10.0f; }
        static float Chance(float ratePerDay, float days) { return 1.0f - math::exp(-ratePerDay * days); }

        /// Grundtemperatur des Halters am Tag des Jahres (0..365, 0 = 1. Januar).
        static float CalendarTemp(const YearSettings& s, float dayOfYear);
        static float DayOfYear(float day) { return day - 365.0f * math::floor(day / 365.0f); }

        /// Unbefruchtete Eier der Arbeiterinnen je Tag, wenn die Königin lange genug tot ist (nur in der Legezeit).
        static float OrphanEggsPerDay(const YearSettings& s, const SeasonClock& c, int workers, float protein);

        /// Jahresuhr um days weiterdrehen (temp = Temperatur bei der Königin). Liefert true, wenn ein neuer Schub beginnt.
        static bool AdvanceClock(const YearSettings& s, SeasonClock& c, float temp, float days);
    };

    /// Mitgründerinnen (höchstens zwei neben der Königin). Jede legt aus eigener Reserve; nach den ersten Arbeiterinnen
    /// kämpfen sie, bis eine übrig bleibt (Teggers 2021).
    struct ANTSIM_API Rivals
    {
        static constexpr int Max = 2;
        struct Queen { byte alive = 0; float fertility = 1.0f; float reserve = 0.0f; float eggDebt = 0.0f; };
        Queen Q[Max];

        void Found(const YearSettings& s, uint seed);
        int Count() const { return Q[0].alive + Q[1].alive; }
        bool Fed(const SeasonClock& c) const { return c.reserve > 0.0f || (Q[0].alive && Q[0].reserve > 0.0f) || (Q[1].alive && Q[1].reserve > 0.0f); }
        /// Legeleistung aller zusammen, bezogen auf die Königin (1 = allein).
        float Share(float fertility) const;
        /// Eier der Mitgründerinnen in days Tagen.
        int Eggs(const YearSettings& s, const SeasonClock& c, int brood, float fertility, float days);
        /// Kosten einer Gründungs-Arbeiterin zahlt die mit den größten Reserven.
        void Pay(SeasonClock& c, float mg);
        /// Tod durch Klima und Alter; stirbt die Königin, rückt eine Mitgründerin nach.
        void Mortality(const YearSettings& s, SeasonClock& c, float& fertility, float days, Random& rng);
        /// Kampf mit Mitgründerin k entscheiden. true = die Königin hat gewonnen, sonst nimmt k ihren Platz ein.
        bool Fight(const YearSettings& s, int k, SeasonClock& c, float& fertility, Random& rng);
    };

    /// Kolonie als Bilanz: jedes Tier und jedes Brutstück einzeln, aber ohne Ort und Bewegung.
    class ANTSIM_API ColonyBalance
    {
    public:
        struct Worker { float age = 0.0f; float size = 1.0f; bool forager = false; int id = 0; float strain = 0.0f; }; // id: Nummer in der laufenden Welt, 0 = neu
        struct Item { byte stage = 0; BroodBio bio; int id = 0; }; // id: Nummer in der laufenden Welt + 1, 0 = neu

        YearSettings S;
        SeasonClock Clock;
        float Day = 0.0f;          // absoluter Tag, Tag 0 = 1. Januar im Jahr des Hochzeitsflugs
        float Fertility = 1.0f;
        Rivals Others;
        std::vector<Worker> Workers;
        std::vector<Item> Brood;
        int MaxWorkers = 40000;
        int Gynes = 0, Males = 0, FlownGynes = 0, FlownMales = 0;
        float FlightDay = 200.0f;  // Tag im Jahr des letzten Schwarmflugs
        int Born = 0, Died = 0, EggsLaid = 0, EggsEaten = 0;
        float LifeSum = 0.0f;      // Summe der erreichten Lebensalter (Died Tiere)
        float Sugar = 1.0f, Protein = 1.0f; // Versorgung 0..1
        float DietFactor = 1.0f;   // Sterblichkeit durch falsches Futter, siehe YearRules::DietFactor
        float StarveDays = 0.0f;
        bool UseCalendar = true;   // sonst gilt Temp
        float Temp = 25.0f;        // feste Temperatur, wenn UseCalendar aus ist
        float TempShift = 0.0f;    // Abweichung des Nests vom Kalender (°C), mit UseCalendar: Raum kühler oder wärmer gestellt
        float TempDay = 0.0f;      // zusätzlich Tag/Nacht-Ausschlag (±), nur mit Temp
        float Wind = 0.0f;
        Random Rng;

        /// Gründung: Königin nach dem Hochzeitsflug am Tag flightDay (20. Juli).
        void Found(const YearSettings& s, uint seed, float flightDay = 200.0f);
        /// Um days Tage vorspulen (Schritt 1/4 Tag).
        void Advance(float days);
        void AdvanceToDay(float day) { if (day > Day) Advance(day - Day); }
        int Count(byte stage) const;
        float MeanLife() const { return Died > 0 ? LifeSum / (float)Died : 0.0f; }
        bool Alive() const { return !Clock.queenDead || !Workers.empty(); }

    private:
        void Step(float dt);
        float CalendarNest(float dayOfYear) const;
    };

    /// Geflügeltes Geschlechtstier in der laufenden Welt (zum Zeichnen; bewegt sich nur zum Schwarmflug).
    struct Sexual
    {
        static constexpr byte None = 0;
        static constexpr byte Nest = 1;    // sitzt in der Kammer
        static constexpr byte Leaving = 2; // läuft zum Ausgang
        static constexpr byte Gather = 3;  // sammelt sich am Eingang, fliegt gleich ab
        static constexpr byte Founder = 4; // flügellose Mitgründerin in der Gründungskammer
        static constexpr byte Fight = 5;   // Mitgründerin kämpft mit der Königin
        int3 cell;
        int3 prev;
        byte state = 0;
        byte caste = 0;          // Caste::Gyne oder Caste::Male
        float ageDays = 0.0f;
        float timer = 0.0f;      // Sekunden bis zum Abflug (Gather) oder bis der Kampf entschieden ist (Fight)
        byte rival = 0;          // Founder/Fight: Nummer in ColonyYear::Others.Q
    };

    /// Lebenslauf in der laufenden Welt. Gehört zu SimWorld. Rechnet alle Every Ticks.
    class ANTSIM_API ColonyYear
    {
    public:
        static constexpr int Every = 20;
        static constexpr int MaxSexuals = 256;

        bool On = false;
        SeasonClock Clock;
        NativeArray<BroodBio> Brood;     // Zusatzwerte je Brutstück, gleiche Nummern wie Ants.BroodItems
        NativeArray<Sexual> Sexuals;
        NativeArray<byte> Doomed;        // je Tier: stirbt, sobald sie ihre Erde abgelegt hat (Todesursache 1..4, 5 = schon gezählt)
        NativeArray<float> DyingDays;    // je Tier: > 0 = stirbt in so vielen Kolonietagen und verlässt vorher das Nest (Hygiene::UpdateDying)
        NativeArray<byte> DyingCause;    // dazu die Todesursache wie bei Doomed, 6 = Sporen
        NativeArray<ushort> DistStrewn;  // Weg zu Brut außerhalb der Brutkammer, solange die Königin selbst sammelt (sonst leer)
        NativeArray<float> Torpid;       // je Tier (0 = Königin): noch so viele Sekunden in Kälte- oder Hitzestarre
        double YearDay0 = 0.0;           // absoluter Tag beim Start (Tag 0 = 1. Januar im Jahr des Hochzeitsflugs)
        float TempOffset = 0.0f;         // so viel kälter als im Sommer ist es gerade (°C, <= 0): Kalender des Halters
        bool Hibernating = false;        // Winterruhe: kein Sammeln, kein Graben
        float Foragers = 0.0f;           // erfahrene Sammlerinnen jetzt, dazu die in den letzten Monaten gestorbenen (klingt ab)
        float ForagersLost = 0.0f;
        float AteSugar = 0.0f;           // Zucker, den die Kolonie am letzten Tag geholt hat (mg ungebucht, klingt ab)
        int SeenSugar = 0;               // Zählerstand (FoodStat::SugarIn) beim letzten Mal
        float DietNow = 1.0f;            // DietFactor des Futters, von dem sie gerade leben (ohne Glättung)
        float DietRatio = 0.2f;          // Eiweiß zu Zucker im Futter der Arbeiterinnen (gleitendes Mittel)
        float Fertility = 1.0f;
        Rivals Others;                   // Mitgründerinnen; gezeichnet als Sexuals mit state Founder/Fight
        float Wind = 0.0f;               // im Zimmer windstill
        int EggsLaid = 0, EggsEaten = 0, LarvaeEaten = 0, FlownGynes = 0, FlownMales = 0, Skipped = 0, NestDug = 0, NestPlaced = 0;
        int DeadAge = 0, DeadHunger = 0, DeadThirst = 0, DeadClimate = 0;

        /// Jungköniginnen, die ausgeflogen sind (die letzten MaxDaughters, älteste zuerst). Begattet gelten alle (Annahme).
        static constexpr int MaxDaughters = 16;
        std::vector<Daughter> Daughters;
        /// Einstellungen für das Terrarium der Jungkönigin k: gleiche Regeln wie hier, Start mit der Gründung am Tag ihres Flugs.
        /// Danach neue Welt mit SimWorld::Init(..., &out, Daughters[k].seed, ...). Diese Kolonie bleibt unverändert.
        bool DaughterSettings(const AntSettings& mother, int k, AntSettings& out) const;

        void Init(SimWorld& w);
        void ScheduleTick(SimWorld& w, float tickSeconds);
        void Dispose();
        void Regrid(const GridInfo& from, const GridInfo& to); // zweites Terrarium angesteckt (Connect.cpp)

        /// Arbeiterin i stirbt: Leiche bleibt liegen, Platz wird frei. false = trägt gerade etwas, später noch einmal.
        bool Kill(SimWorld& w, int i, bool corpse = true);
        /// Arbeiterin i stirbt bald (cause wie Doomed) und zieht sich vorher zurück. false = geht nicht (Winter, kein Weg, schon draußen): dann stirbt sie an Ort und Stelle.
        bool Fade(SimWorld& w, int i, byte cause);
        /// Vorspulen: days Kolonietage nur als Bilanz rechnen, dann alle Tiere wieder an plausible Orte setzen.
        void FastForward(SimWorld& w, float days);
        /// Halter gibt jetzt Winterruhe: der Kalender springt auf den Beginn der Abkühlung (mit year.skipWinter wird der Rest vorgespult).
        void StartWinter(SimWorld& w);
        /// Halter beendet die Winterruhe: der Kalender springt auf das Aufwärmen. Zu kurze Kälte zählt weiter als zu kurze Kälte.
        void EndWinter(SimWorld& w);
        double AbsoluteDay(const SimWorld& w) const;
        float DayOfYear(const SimWorld& w) const { double d = AbsoluteDay(w); return (float)(d - 365.0 * math::floor(d / 365.0)); }
        /// 0 = Winterruhe, 1 = Frühling, 2 = Sommer, 3 = Herbst (für die Anzeige).
        int Season(const SimWorld& w) const;
        /// Fehlen der Kolonie erfahrene Sammlerinnen, weil sie noch nie genug hatte? Gestorbene zählen eine Weile mit: ein Nest, dem
        /// draußen alle umkommen, schickt nicht gleich die nächsten hinterher (Innendienst hungert still, Dussutour 2016).
        bool ForagersMissing(const SimWorld& w) const;
        bool QueenAlive() const { return !On || Clock.queenDead == 0; }

    private:
        friend struct SaveAccess; // Spielstand (SaveGame.cpp)
        void Step(SimWorld& w, float tickSeconds);
        /// Hat gerade eine Arbeiterin eine Pflege-Aufgabe (Königin, Brut, Larven, Umtragen, Schlupfhilfe)?
        bool WorkersCare(SimWorld& w) const;
        /// Selbstpflege sichtbar: die Königin holt verstreute Brut heim und putzt sie Stück für Stück.
        void QueenTend(SimWorld& w, float seconds);
        void QueenCarry(SimWorld& w);
        bool FindStrewn(SimWorld& w);
        std::vector<int> held;           // Brut, die die Königin gerade trägt
        std::vector<int> strewnQueue;
        float tendPause = 0.0f, strewnWait = 0.0f; // s bis zum nächsten Stück / zur nächsten Suche
        float careGap = 0.0f;            // s Verhalten, seit zuletzt eine Arbeiterin pflegte
        ColonyBalance ToBalance(SimWorld& w);
        /// Zieht die Königin gleich nach dem Vorspulen um, ist sie mit Eiern und Larven schon dort (dafür war Zeit genug).
        void Settle(SimWorld& w);
        /// Zählt Tier i für das Sterberisiko als Sammlerin?
        static bool Forager(const SimWorld& w, int i);
        int settleMoves = 0;
        int64_t settleUntil = 0;
        void SupplyBalance(SimWorld& w, ColonyBalance& c);
        void FromBalance(SimWorld& w, const ColonyBalance& c, bool start);
        bool Hatch(SimWorld& w, int3 cell, float ageDays, float size);
        void AddDaughter(SimWorld& w, float flightDay);
        void SetRoles(SimWorld& w);
        void SetTorpor(SimWorld& w, float seconds, bool acclimated);
        int NewBrood(SimWorld& w, byte stage, const BroodBio& bio, uint salt);
        void SetClimate(SimWorld& w);
        void RemoveQueen(SimWorld& w, bool corpse);
        void PlaceRivals(SimWorld& w);
        void StepRivals(SimWorld& w, float days, float seconds);
        void UpdateDiet(SimWorld& w, float days);
        void StepSexuals(SimWorld& w, float days, float seconds);
        void Recount(SimWorld& w);
        void ClearBrood(SimWorld& w, int b);
        Random rng;
        NativeArray<float> ripeWait;     // so lange (s) wartet eine reife Puppe schon auf Schlupfhilfe
    };
}
