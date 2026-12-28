// Futtersuche: Duftspuren, Heimbereichs-Marke, Gedächtnis, Rekrutierung (Paket I).
// Gehört zu SimWorld: Init einmal, ScheduleTick jeden Tick (Reihenfolge siehe SimWorld::ScheduleTicks).
//
// - Zwei Duftfelder auf der Oberfläche: Futterspur (90 % mit 47 min, 10 % mit 8 h Lebensdauer) und Heimbereichs-Marke
//   (jeder Schritt draußen, verfliegt nicht). Kundschafterinnen legen keine Futterspur.
// - Eine Sammlerin läuft nach Gedächtnis, nach Spur oder sie sucht. Das entscheidet sie am Ausgang und an Gabelungen.
// - Ob sie eine Spur legt, ist ein Ja oder Nein je Weg: nur mit erreichtem Wunschvolumen, seltener bei schwachem
//   Zucker, vorhandener Spur, Gedränge und nach vielen Gängen.
// - Ob jemand antwortet, entscheiden die Wartenden: nur wer im hungrigen Umfeld sitzt, geht mit.
//
// Aufteilung: ForageView rechnet je Ameise in AntDecideJob (parallel, schreibt nur Mind[i], Bio[i]);
// Foraging::ScheduleTick legt Düfte und zählt Begegnungen (nacheinander).
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"
#include "antsim/ForagingSettings.h"

namespace AntSim
{
    class SimWorld;
    struct AntFood;
    struct AntBio;
    struct Aphid;
    struct Prey;
    class Habitat;

    /// Eine Futterquelle, wie die Sammlerinnen sie sehen (aus Habitat::Items, sonst aus Nutrition::Sources).
    struct ForageSource
    {
        float3 pos;             // Zelle
        float radius = 2.5f;    // Zellen
        float amount = 0.0f;    // 0 = leer
        float molar = 1.0f;     // Zuckergehalt (1 = 1-molar)
        int item = 0;           // Nummer in Habitat::Items
        byte plant = 0;         // 1 = Läuse am Stängel, sie muss klettern
        byte big = 0;          // große Beute (Grille, Mehlwurm)
        byte treat = 0;         // frischer Honigtropfen: Finderinnen rufen das Nest wie bei großer Beute
        byte kind = 0;          // Sugar, Protein oder Water
        int drinkers = 0;       // trinken gerade hier

        static constexpr byte Sugar = 0;
        static constexpr byte Protein = 1;
        static constexpr byte Water = 2;
    };

    struct ForageGuide
    {
        static constexpr byte None = 0;    // noch nicht entschieden (im Nest oder gerade am Ausgang)
        static constexpr byte Search = 1;  // sucht
        static constexpr byte Trail = 2;   // folgt der Spur
        static constexpr byte Memory = 3;  // läuft zur gemerkten Stelle
    };

    /// Gedächtnis und Vorhaben einer Sammlerin (gleiche Nummern wie Ants.Ants).
    struct ForagerMind
    {
        byte guide = 0;         // ForageGuide
        byte lay = 0;           // legt auf diesem Weg eine Futterspur
        byte drank = 0;         // 1 = trinkt oder hat gerade getrunken, 2 = fertig
        byte visited = 0;       // war auf diesem Gang schon an der Quelle
        byte layNext = 0;       // legte auf dem letzten Heimweg, tut es auch auf dem nächsten Hinweg
        byte altGoal = 0;       // gemerkte Stelle der anderen Futterart (Eintrag + 1, 0 = keine), sonst wie AntBio::goal/visits, Ant::foodMem
        ushort altVisits = 0;
        int3 altMem;
        byte satisfied = 0;     // hat auf dem letzten Gang ihr Wunschvolumen bekommen
        byte recruited = 0;     // fand die Stelle über eine Spur
        byte out = 0;           // ist auf einem Sammelgang
        byte first = 0;         // womit sie diesen Gang begann (ForageGuide), für die Auswertung
        byte ev = 0;            // Ereignisse seit dem letzten Tick (Ev*), zählt Foraging::ScheduleTick
        byte want = 0;          // was sie sucht (ForageSource::Sugar ...)
        byte noProtein = 0;     // lässt auf diesem Gang Eiweiß liegen
        byte onTrail = 0;       // steht beim Suchen auf einer Spur, auf die sie schon geachtet hat
        byte lost = 0;          // so oft hintereinander keine Spur gerochen
        byte pushed = 0;        // gerade von einer Entgegenkommenden abgedrängt: an der Gabel nimmt sie den anderen Ast (Schritte, so lange gilt es)
        byte spurned = 0;       // Zuckerstelle, die sie auf diesem Gang als zu fade abgelehnt hat (Eintrag + 1, 0 = keine)
        float expects = 0.0f;   // Süße, die sie gewohnt ist (mol/l, 0 = kennt noch keine)
        byte knowsWater = 0;    // war schon an der Wasserstelle
        byte milker = 0;        // hat schon an den Läusen gewacht und kehrt meist zu ihnen zurück
        int source = -1;        // Quelle, an der sie trank
        int commit = 0;         // so viele Schritte noch in dieser Richtung
        int forkCool = 0;       // so viele Schritte keine neue Gabelungs-Wahl
        float3 dir;             // gewünschte Richtung (waagerecht)
        float pull = 0.0f;      // wie stark
        float desire = 0.0f;    // persönliches Wunschvolumen (Normalwert, bleibt über alle Gänge gleich)
        float bout = 0.0f;      // Gänge zur selben Stelle in Folge
        float encounters = 0.0f;// Begegnungen auf den letzten etwa 20 cm
        float hungerSeen = 0.0f;// Hunger der Nestgenossinnen, denen sie begegnet (0..1)
        float proteinSeen = 0.0f;// Eiweißbedarf der Larven, wie sie ihn an ihrem Ort erfährt (0..1)
        float lean = 0.0f;      // so viele Tage hungert sie schon (kaum Fett, leerer Kropf)
        float excite = 0.0f;    // Anregung durch Heimkehrerinnen (0..1)
        byte hunt = 0;          // zog los, um Beute zu holen
        float linger = 0.0f;    // so lange (s) wartet sie schon vergeblich an den Läusen
        byte called = 0;        // von einer Finderin zu großer Beute gerufen (Quelle + 1, 0 = nein)
        float vain = 0.0f;      // vergebliche Jagden der letzten Zeit
        float heat = 0.0f;      // Hitzebelastung (1 = eine Stunde bei 40 °C)
        byte aim = 0;           // Beute, auf die sie gerade zuläuft (Quelle + 1, 0 = keine)
        byte stuck = 0;         // so viele Schritte kam sie ihr nicht näher (ein Stein liegt dazwischen)
        byte detours = 0;       // so oft lief sie schon außen herum
        byte beyond = 0;        // Beute, die sie auf diesem Gang aufgegeben hat (Quelle + 1, 0 = keine)
        int around = 0;         // so viele Schritte läuft sie noch außen herum
        float closest = 0.0f;   // so nah (mm) war sie der Beute schon
        int3 last;              // Zelle beim letzten Tick
        int block = -1;         // 4-mm-Block (Begegnungen)

        static constexpr byte EvStart = 1;
        static constexpr byte EvVisit = 2;
        static constexpr byte EvLayHome = 4;
        static constexpr byte EvNoLay = 8;
        static constexpr byte EvLayOut = 16;
        static constexpr byte EvUTurn = 32;
        static constexpr byte EvFork = 64;
    };

    /// Zähler (Foraging::Stats).
    struct ForageStat
    {
        static constexpr int Trips = 0;       // begonnene Gänge
        static constexpr int Visits = 1;      // Besuche an einer Quelle
        static constexpr int LayHome = 2;     // Heimwege mit Spur
        static constexpr int NoLayHome = 3;   // Heimwege mit Futter ohne Spur
        static constexpr int LayOut = 4;      // Hinwege mit Spur
        static constexpr int ByMemory = 5;    // Besuche, begonnen nach Gedächtnis
        static constexpr int ByTrail = 6;     // ... nach Spur
        static constexpr int BySearch = 7;    // ... durch Suchen
        static constexpr int Failed = 8;      // Gänge ohne Fund
        static constexpr int StartTrail = 9;  // Gänge, die der Spur folgen
        static constexpr int StartMemory = 10;
        static constexpr int StartSearch = 11;
        static constexpr int UTurns = 12;     // auf der Spur umgekehrt
        static constexpr int Forks = 13;      // Gabelungen
        static constexpr int Outside = 14;    // gerade unterwegs
        static constexpr int VisitWater = 15;   // Besuche je Art der Quelle
        static constexpr int VisitProtein = 16;
        static constexpr int VisitPlant = 17;
        static constexpr int WaterLoads = 18;  // Wasserladungen in die trockene Brutkammer
        static constexpr int Count = 19;
    };

    /// Alles, was eine Ameise für ihre Entscheidung braucht. Wird je Tick an AntDecideJob übergeben.
    struct ANTSIM_API ForageView
    {
        const Habitat* habitat = nullptr; // [ReadOnly] Bach im Weg?
        byte on = 0;
        ForagingSettings s;
        GridInfo grid{};
        NestDoors doors;
        float dt = 0.0f;
        float light = 1.0f;         // 0 = dunkel, 1 = hell (Wegelernen)
        float unrest = 0.0f;        // 1 = gerade eingesetzt, klingt ab (SimWorld::Unrest)
        float broodDry = 0.0f;      // 0..1: Brutkammer zu trocken (Reiz "Wasser holen")
        float weather = 1.0f;       // 0..1 aus der Temperatur draußen
        float exitTrail = 0.0f;     // Spur am Ausgang (Passagen)
        float openAge = 0.0f;       // > 0: es fehlen Sammlerinnen, ab diesem Rollenalter (s) geht auch eine Unerfahrene ungebremst hinaus
        float novicePace = 1.0f;    // Raffung gegen Z = 100 (mindestens 1): Nachrücken zählt nach Kolonietagen
        float huntPace = 1.0f;      // ... und um so viel öfter brechen sie zur Jagd auf
        float cropMax = 1.8f;       // µl, mehr passt nicht in den Kropf (Größe 1)
        float preyLoad = 0.3f;      // mg Eiweiß je Gang
        NativeArray<Aphid> aphids;        // [ReadOnly]
        NativeArray<Prey> prey;           // [ReadOnly]
        NativeArray<int> heightMap;       // [ReadOnly]
        NativeArray<int> initialHeight;   // [ReadOnly]
        NativeArray<float> smell;         // [ReadOnly] Futterspur, über 5 mm Breite gemittelt (Passagen je Spalte)
        NativeArray<float> home;          // [ReadOnly] Heimbereichs-Marke 0..1
        NativeArray<ForageSource> sources;// [ReadOnly]
        float aphidLoyal = 0.0f;          // so oft kehrt eine Melkerin zu den Läusen zurück
        NativeArray<AntFood> food;        // [ReadOnly]
        NativeArray<float> protein;       // [ReadOnly] mg Eiweiß, das sie trägt
        NativeArray<ForagerMind> minds;
        NativeArray<AntBio> bio;

        /// Reize für die Aufgabenwahl (0..1), nur aus dem, was die Ameise an ihrem Ort erlebt.
        float ScoutStimulus(int i, const Ant& a, float protein) const;
        float CollectStimulus(int i, const Ant& a, float protein) const;
        /// Geht eine ruhende Arbeiterin jetzt hinaus?
        bool Start(Ant& a, int i, bool nurse);
        /// Beginnt einen Gang (auch für die Aufgabenwahl, wenn sie Kundschaften oder Sammeln startet).
        void Begin(Ant& a, int i, bool forPrey = false);
        /// Hungrige Ruhende rücken aus der Tiefe zum Eingang vor und warten dort. Liefert den Abstand (Schritte), 0 = nein.
        int WaitDistance(int i, const Ant& a) const;
        /// Vor jedem Schritt draußen: getrunken? satt? Stelle leer?
        void Update(Ant& a, int i);
        bool Returning(const Ant& a) const { return a.foodTrip == 1 || a.carryTime >= s.scoutTime * (a.foodKnown != 0 ? 2.0f : 1.0f); }
        /// Wohin im nächsten Schritt? Ergebnis in minds[i].dir / pull. nearFood = am Tropfen bleiben.
        void Steer(Ant& a, int i, int3 c, bool returning, bool& nearFood, float3& foodPos);
        /// Tempo-Zuschlag (Gedächtnis plus Spur).
        float Speed(int i, const Ant& a) const;

        float SmellAt(float3 p) const;
        /// Anteil, mit dem der erste Ast gewählt wird: (k + L)² / ((k + L)² + (k + R)²), gekappt für Unerfahrene.
        static float ForkChance(const ForagingSettings& s, float left, float right);
        /// Antwort 0..1 auf eine einzelne Spur dieser Stärke (Passagen).
        static float TrailResponse(const ForagingSettings& s, float t);
        /// Chance, nach so vielen Besuchen dem Gedächtnis zu folgen.
        static float MemoryChance(const ForagingSettings& s, int visits);
        /// Chance, dass sie Zucker nach einem kurzen Schluck stehen lässt, weil sie süßeren gewohnt ist: 0,25 nach 1,5 mol/l 60 %
        /// (Annahmewert 0,39 statt 0,99, Wendt 2019). Zwischenwerte nach dem Verhältnis der Süße (Annahme).
        static float SpurnChance(const ForagingSettings& s, float expects, float molar, float leanDays);
        /// Gewohnte Süße nach einem Schluck: Besseres prägt sich schnell ein, Schlechteres langsam (Zahlen sind Annahmen, an Wendt 2019 angepasst).
        static float Expect(float old, float molar, bool drunk) { return old <= 0.0f ? molar : math::lerp(old, molar, molar > old ? 0.8f : drunk ? 0.3f : 0.15f); }
        static constexpr float FullCrop = 0.95f; // ab diesem Anteil des Wunschvolumens lohnt kein Schluck mehr
        /// Wunschvolumen in µl: lognormal, fest je Tier (desire), steigt mit dem Hunger (0..1 = 1..8 Tage).
        static float DesiredVolume(float desire, float hunger);
        float Hunger(int i) const;
        static float HeatRate(float t);
        static float HeatWill(float load);

    private:
        static void SwapPlace(Ant& a, ForagerMind& m, AntBio& b);
        float ExitFollow(const ForagerMind& m) const;
        float Desired(const Ant& a, float volume) const; // Wunschvolumen für ihre Körpergröße, wie in NutritionJob
        float Taste(const ForageSource& q) const;        // 0 = 0,1-molar, 1 = 1-molar oder süßer
        bool CarriesProtein(int i) const;
        bool LeadsToPoor(const Ant& a, int i, int3 c, float3 dir) const;
        float ProteinStimulus(int i) const;
        /// Genaues Ziel an einer Quelle: Laus mit Tropfen, Beutestück oder Mitte der Schale.
        float3 Target(const ForageSource& src, int i, int3 c) const;
        int SourceAt(int goal) const;
        int SourceNear(float3 p, float reach, byte want, int skip = 0, int skipPrey = 0) const; // skip: Eintrag + 1, der nicht zählt; skipPrey: ebenso die Quelle + 1
        void Detour(ForagerMind& m, int i, int src, float away, float radius, bool big) const;
        void ChooseGuide(Ant& a, int i, int3 c);
        bool FollowTrail(Ant& a, ForagerMind& m, int3 c, bool atExit, float3 goal = float3(0.0f, 0.0f, 0.0f));
        void Search(Ant& a, ForagerMind& m, int3 c);
        bool SearchTube(Ant& a, ForagerMind& m, int3 c) const;
        bool DecideLaying(Ant& a, const ForagerMind& m, const ForageSource& src, float3 at) const;
    };

    class ANTSIM_API Foraging
    {
    public:
        NativeArray<ForagerMind> Minds;
        /// Futterspur je Spalte (x + Breite · z) in Passagen, geglättet = so riecht es die Ameise.
        NativeArray<float> Smell;
        /// Heimbereichs-Marke je Spalte 0..1.
        NativeArray<float> Home;
        NativeArray<ForageSource> Sources;
        NativeArray<int> Stats;
        float ExitTrail = 0.0f;
        float BroodDry = 0.0f;       // 0..1: Brutkammer zu trocken (alle s neu)
        static constexpr float WallWet = 0.35f; // so feucht machen Wasserträgerinnen die Kammerwand
        float ProteinNeed = 0.0f;

        void Init(SimWorld& w);
        void ScheduleTick(SimWorld& w, float tickSeconds);
        /// Raster wurde größer (zweites Terrarium): Felder umziehen.
        void Regrid(const GridInfo& from, const GridInfo& to);
        void Dispose();
        /// Sicht für AntDecideJob (on = 0, wenn ausgeschaltet).
        ForageView View(SimWorld& w, float tickSeconds) const;
        /// Eine Passage Futterduft an dieser Spalte (Werkzeuge und Tests).
        void Deposit(const GridInfo& g, int x, int z, float amount, float longShare);
        /// Sucht heraus, bei wem Track etwas zu tun hat (draußen, unterwegs, Ereignis). Liest nur Ameisen und Gedächtnis und läuft
        /// darum neben dem Gang auf einem anderen Kern. Gilt für das nächste ScheduleTick.
        void Collect(const SimWorld& w);

    private:
        friend struct SaveAccess; // Spielstand (SaveGame.cpp)
        NativeArray<float> smellFast, smellSlow, rawFast, rawSlow;
        NativeArray<float> cellHunger;
        NativeArray<int> cellCount, blockCount;
        struct CellProtein { float larvaNeed = 0.0f, queenNeed = 0.0f, told = 0.0f, carried = 0.0f; int larvae = 0, ants = 0, lean = 0; };
        NativeArray<CellProtein> cellProtein;
        void LocalProtein(SimWorld& w, float seconds);
        int blocksX = 0;
        void UpdateSources(SimWorld& w);
        void UpdatePrey(SimWorld& w);
        void Decay(SimWorld& w, float seconds);
        void Social(SimWorld& w, float seconds);
        void Track(SimWorld& w);
        std::vector<int> trackList; // [nicht speichern]
        bool collected = false;     // [nicht speichern]
        /// Feuchtet die Wände der Brutkammer mit ul Wasser an, die trockensten zuerst.
        void WetBroodRoom(SimWorld& w, float ul);
        bool NearSource(int3 c) const;
    };
}
