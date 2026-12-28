// Feste Umgebung des Terrariums (Paket H): EIN gesetztes, "perfektes" Terrarium – nichts davon hängt vom Seed ab.
// Zuckerwasser, Eiweißfutter, Wasserschale, Blattlauspflanze mit Läusen, Lampe/Wärmeseite, feuchte Seite, Abfallecke,
// Temperaturfeld, Tag/Nacht und die Eingriffe des Halters. Quelle: Studien-Doc, Abschnitte "Temperatur, Feuchte,
// Winterruhe", "Blattläuse im Detail", "Eingriffe des Halters". Annahmen sind als solche markiert.
//
// Aufteilung: Habitat kennt nur Dinge, Mengen und Klima. WANN eine Ameise trinkt, melkt oder Beute holt, entscheiden
// Futtersuche (Foraging) und Ernährung (Nutrition); sie rufen dafür Drink/TapAphid/EatAphid/TakePrey auf.
// Abfragen (TemperatureAt, ItemInReach, ...) sind aus Parallel-Jobs erlaubt, alles was Mengen ändert nur aus einem
// Job mit einem Thread (feste Reihenfolge = wiederholbar).
//
// Zwei Uhren (ColonyClock): Vorräte je Handlung in Verhaltenszeit, Läuse und Winter in Kolonietagen. Entnommene
// Mengen sind "je Handlung" (Verhaltenszeit); wer sie der Kolonie gutschreibt, multipliziert selbst mit book.
#pragma once
#include <vector>
#include "antsim/SoilSdf.h"
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/HabitatSettings.h"

namespace AntSim
{
    class SoilSystem;
    class SimWorld;

    /// Eingriffe des Halters für Habitat::Keeper(action, value).
    struct KeeperAction
    {
        static constexpr int Sugar = 0;      // Zuckerwasser: >= 0 auffüllen, < 0 wegnehmen
        static constexpr int Insect = 1;     // Insekt geben: value = PreyKind, < 0 alles Eiweiß wegnehmen
        static constexpr int Water = 2;      // >= 0 Schale füllen und feuchte Seite gießen, < 0 Schale leeren
        static constexpr int Heat = 3;       // Lampe: Zieltemperatur der Wärmeseite in °C, <= 0 = Wärme aus
        static constexpr int Room = 4;       // Raumtemperatur am Tag in °C (nachts um roomSwing kühler)
        static constexpr int Disturb = 5;    // Klopfen/Deckel öffnen: Stärke 0..1
        static constexpr int Winter = 6;     // Winterruhe: so viele Kolonietage bei Kälte, <= 0 = Winter beenden
        static constexpr int CleanWaste = 7; // Abfall entfernen (Hygiene liest WasteRequests)
        static constexpr int Aphids = 8;     // Blattlauspflanze: > 0 besetzen, <= 0 alle Läuse entfernen
        static constexpr int Light = 9;      // HabitatLight
        static constexpr int Endless = 10;   // Vorräte gehen nie aus: 1 an, 0 aus
        static constexpr int Beetle = 11;    // Marienkäfer: > 0 einen anfliegen lassen, <= 0 verscheuchen
        static constexpr int Count = 12;
    };

    struct HabitatLight
    {
        static constexpr int Auto = 0; // Tag/Nacht
        static constexpr int On = 1;   // immer hell
        static constexpr int Off = 2;  // immer dunkel
        static constexpr int Red = 3;  // Rotlicht: die Ameisen nehmen es wahr (Depickère 2004), lernen dabei aber keine Wege
    };

    struct PreyKind
    {
        static constexpr int FruitFly = 0; // 0,28 mg Trockenmasse (3–4 Fliegen je neue Arbeiterin, Annahme im Doc)
        static constexpr int Mealworm = 1; // Stück Mehlwurm, 8 mg: wird zerlegt
        static constexpr int Cricket = 2;  // kleine Grille, 15 mg: wird zerlegt
    };

    /// Ein fester Gegenstand im Terrarium. Lage und Größe in Zellen (Sim-Achsen), wie Ant::cell.
    /// Art kind liegt immer auf Platz kind - 1 in Habitat::Items (also AntBio::goal == kind).
    struct HabitatItem
    {
        static constexpr int None = 0;
        static constexpr int SugarWater = 1; // Zuckerwasser-Schale (µl)
        static constexpr int Protein = 2;    // Teller mit Insekten (mg Trockenmasse), Stücke in Habitat::PreyItems
        static constexpr int Water = 3;      // Wasserschale (µl)
        static constexpr int Plant = 4;      // Stängel mit Blattläusen (µl Honigtau, der gerade bereitsteht)
        static constexpr int Lamp = 5;       // Wärmelampe: Mitte der Wärmeseite, half = Radius des Lichtkegels
        static constexpr int WetSide = 6;    // feuchte Seite des Bodens
        static constexpr int Midden = 7;     // Vorschlag für die Abfallecke (weit weg von Nest und Futter)
        static constexpr int SugarWater2 = 8; // zweite Zuckerschale, nur mit sugar2On (Versuche)

        int kind = None;
        float3 pos;            // Mitte, y = erste freie Zelle über Boden/Flüssigkeit an dieser Stelle
        float3 half;           // halbe Ausdehnung (Zellen); y = halbe Höhe über dem Boden
        float amount = 0.0f;   // Vorrat (µl oder mg); 0 = leer
        bool endless = true;   // geht nie aus
        float capacity = 0.0f;
        float molar = 0.0f;    // Zucker in mol/l (0 = keiner)
        float reach = 0.0f;    // waagerechter Abstand (Zellen) von der Mitte, ab dem eine Ameise herankommt
        float inner = 0.0f;    // Schalen: Radius der Flüssigkeit (Zellen), dort kann niemand laufen
    };

    /// Eine Blattlaus am Stängel. cell = Luftzelle, in der sie sitzt, normal zeigt vom Stängel weg.
    /// Sitzt an der Stelle (ang, h) des Stängels: Winkel um die Achse, Höhe in Zellen über Item(Plant).pos. Die Tiere
    /// halten Abstand nach Körpergröße (dichte, unregelmäßige Kolonie) und ziehen ab und zu ein Stück um.
    struct Aphid
    {
        int3 cell;
        float3 normal;
        float ang = 0, h = 0;       // Sitzplatz
        float va = 0, vh = 0;       // Zellen/s um den Stängel und nach oben
        float goalAng = 0, goalH = 0, walk = 0; // zieht um: Ziel und Restzeit (s)
        float turn = 0;             // Körper gedreht gegen "Kopf nach unten" (rad)
        /// Körperlänge in Zellen (1 Zelle = 1 mm), wächst bis zum erwachsenen Tier.
        float Length() const { return 1.6f * math::clamp(0.45f + 0.55f * ageDays / 7.0f, 0.45f, 1.0f); }
        float drop = 0;       // Honigtau, der gerade abgegeben werden kann (µl)
        float ageDays = 0;    // Kolonietage
        float tapped = 1e6f;  // s seit dem letzten Betasten (für die Darstellung)
        byte alive = 0;
    };

    struct PreyState
    {
        static constexpr byte Walk = 0;
        static constexpr byte Rest = 1;
        static constexpr byte Groom = 2;  // putzt sich
        static constexpr byte Air = 3;    // springt oder wird vom Halter hineingegeben
        static constexpr byte Held = 4;   // von Ameisen gepackt, wehrt sich
        static constexpr byte Dead = 5;   // liegt still, wird zerlegt oder heimgetragen
    };

    /// Ein Futterinsekt (mg = 0: Platz frei). Es läuft lebend herum, bis Ameisen es packen und töten (HabitatPrey.cpp).
    /// Flugunfähige Fruchtfliegen und kleine Grillen gibt es im Handel genau dafür.
    struct Prey
    {
        float3 pos;           // x, z in Zellen (ganze Zahl = Zellmitte), y = Höhe der Bodenoberfläche (Zellkante)
        float3 vel;           // nur in der Luft: Zellen/s
        float yaw = 0;        // Blickrichtung (sin, 0, cos)
        float goalYaw = 0;
        float timer = 0;      // s bis zum nächsten Entschluss
        float life = 0;       // so viele Ameisen-Sekunden Gegenwehr noch
        float loose = 0;      // s, seit niemand mehr festhält
        float away = 0;       // s, die es noch vor einer Ameise davonläuft
        int grip = 0;         // Ameisen, die in diesem Tick festhalten
        int holders = 0;      // ... im letzten Tick
        byte state = PreyState::Walk;
        bool Alive() const { return mg > 0.0f && state != PreyState::Dead; }
        int3 cell;
        int kind = 0;
        float mg = 0;         // noch da (Trockenmasse)
        float full = 0;       // am Anfang
        float ageDays = 0;    // so viele Kolonietage im Terrarium, nach dem Tod ab da (Schimmel)
        float refill = 0;     // Platz frei: s bis zum Nachlegen
        byte placed = 0;      // 1 = vom Halter hingelegt: Reste werden nicht weggeräumt und können schimmeln
    };

    /// Futterinsekt, wie man es sieht (weich zwischen den Ticks, auf der sichtbaren Oberfläche). Rechnet PoseInsects.
    struct InsectBody
    {
        float3 feet;          // Punkt am Boden unter der Mitte (cm, Sim-Achsen)
        float3 fwd, up;
        static constexpr int Spine = 6;
        float3 spine[Spine];  // Mehlwurm: Bodenpunkte vom Kopf bis zum Hinterende, jeder folgt dem davor
        float walked = 0;     // cm Weg (Beintakt)
        float speed = 0;      // cm/s
        float dead = 0;       // 0..1 auf die Seite gefallen
        byte init = 0;
    };

    struct BeetleState
    {
        static constexpr byte Away = 0;   // keiner da
        static constexpr byte FlyIn = 1;  // fliegt an
        static constexpr byte Walk = 2;   // läuft am Stängel, sucht Läuse
        static constexpr byte Eat = 3;    // frisst Laus prey (eaten 0..1)
        static constexpr byte Duck = 4;   // wird angegriffen: an den Stängel gedrückt, Beine und Fühler unter dem Panzer
        static constexpr byte Flee = 5;   // läuft den Stängel hinauf
        static constexpr byte FlyOff = 6; // öffnet die Deckflügel (time < OpenTime) und fliegt weg
    };

    /// Der Marienkäfer an der Läusepflanze (Coccinella septempunctata, 7 mm), höchstens einer (HabitatBeetle.cpp).
    /// Er frisst Läuse, tut den Ameisen nichts und gilt nicht als Fremde.
    struct Beetle
    {
        static constexpr float Half = 3.5f;      // halbe Länge (Zellen)
        static constexpr float OpenTime = 0.7f;  // s, bis die Flügel zum Abflug offen sind (Annahme)
        byte state = BeetleState::Away;
        float3 pos;            // Fußpunkt unter der Körpermitte (Zellen, ganze Zahl = Zellmitte)
        float3 fwd, up;        // Kopfrichtung und Rücken
        float ang = 0, h = 0;  // Platz am Stängel wie bei Aphid
        float turn = 0;        // Kopf gegen "nach oben" gedreht (rad, + = zu größerem ang)
        float time = 0;        // s in diesem Zustand
        float stay = 0;        // s, die er noch bleibt
        float bout = 0;        // s Angriff, nach denen er flieht
        float contact = 0;     // s, die er schon gebissen wurde
        float calm = 0;        // s seit dem letzten Biss
        float search = 0;      // s ohne Laus
        float eatTime = 0;
        float eaten = 0;       // 0..1 von der Laus prey weg
        float wings = 0;       // 0 zu, 1 offen und in der Luft
        float pause = 0;       // s, die er stehen bleibt
        float wobble = 0;
        int prey = -1;         // Laus, auf die er zuläuft oder die er frisst
        int attackers = 0;     // Ameisen, die gerade beißen oder spritzen
        float3 from, to, v0, v1; // Flugbahn
        float flight = 1;      // Flugdauer (s)
        bool OnPlant() const { return state >= BeetleState::Walk && (state < BeetleState::FlyOff || time < OpenTime); }
        bool There() const { return state != BeetleState::Away; }
    };

    /// Der Käfer, wie man ihn sieht (cm, Sim-Achsen, weich zwischen den Ticks). Rechnet PoseInsects.
    struct BeetleBody
    {
        float3 feet, fwd, up;  // feet = Fußpunkt unter der Mitte, up = Rücken
        float walked = 0;      // cm Weg am Stängel (Beintakt)
        float speed = 0;       // cm/s
        float wings = 0;       // 0..1 Deckflügel offen
        float fly = 0;         // 0..1 in der Luft (Hautflügel schlagen)
        float duck = 0;        // 0..1 geduckt
        float eat = 0;         // 0..1 Kopf an der Laus
        byte init = 0;         // 0 = keiner da
    };

    /// Eine Säule eines festen Deko-Teils: Lage zur Mitte, erste feste und erste freie Zelle relativ zur Bodenhöhe.
    struct DecoColumn { signed char dx, dz, lo, hi; };

    /// Stein, Kiesel oder Rinde: liegt fest, die Ameisen laufen darüber und können darunter graben.
    struct DecoItem
    {
        int shape = 0;       // DecoShape
        int3 cell;           // Mitte; y = Bodenhöhe (erste freie Zelle), auf der die Form sitzt
        float radius = 0;    // größte Ausdehnung um die Mitte (Zellen)
        float2 slope;        // Zweige liegen am Hang an: Höhe (Zellen) je Zelle in x und z
    };
    /// Ein Punkt der Bachmitte, vom Wasserfall zum Tümpel (Zellen).
    struct StreamPoint
    {
        float3 pos;          // y = Wasserspiegel
        float half = 0;      // halbe Breite
        float depth = 0;     // Tiefe in der Mitte
        float way = 0;       // Weg vom Wasserfall
    };

    /// Eine Ameise im Bach (oder gerade wieder an Land).
    struct Swimmer
    {
        int ant = 0;
        float2 pos;          // Zellen (x, z)
        float time = 0;      // s im Wasser, danach s an Land
        float rest = 0;      // so lange putzt sie sich an Land
        byte ashore = 0;
    };

    struct DecoShape
    {
        static constexpr int StonePlate = 0, StoneGrey = 1, StoneBrown = 2;
        static constexpr int PebbleA = 3, PebbleB = 4, PebbleC = 5, PebbleD = 6;
        static constexpr int BarkA = 7, BarkB = 8;
        static constexpr int TwigA = 9, TwigB = 10, TwigC = 11, TwigD = 12, TwigE = 13;
        static constexpr int RockA = 14, RockB = 15, RockC = 16, RockD = 17, RockE = 18, RockF = 19; // Felsen des Biotops
        static constexpr int BranchA = 20, BranchB = 21; // dicke trockene Äste
        static constexpr int RockG = 22, RockH = 23, RockI = 24, RockJ = 25, RockK = 26, RockL = 27; // echte Fels-Scans; A bis F nur noch in alten Spielständen
        static constexpr int Trunk = 28;                 // umgestürzter alter Stamm
        static constexpr int Count = 29;
        static constexpr bool IsRock(int s) { return (s >= RockA && s <= RockF) || (s >= RockG && s <= RockL); }
        static constexpr bool IsBranch(int s) { return s == BranchA || s == BranchB || s == Trunk; }
    };

    struct HabitatStat
    {
        static constexpr int Drinks = 0;       // Entnahmen aus Schalen
        static constexpr int Taps = 1;         // Läuse betastet
        static constexpr int AphidsEaten = 2;
        static constexpr int AphidsBorn = 3;
        static constexpr int AphidsLost = 4;   // ohne Pflege verschwunden
        static constexpr int PreyCuts = 5;     // Beutestücke abgeholt
        static constexpr int GrainsWiped = 6;  // Sandkörner aus Schalen gewischt
        static constexpr int Refills = 7;
        static constexpr int SugarVisits = 8;  // so oft hat eine Ameise an der Zuckerschale zu trinken begonnen
        static constexpr int Sugar2Visits = 9; // dasselbe an der zweiten Schale
        static constexpr int WaterVisits = 10; // so oft hat eine Ameise an der Wasserschale zu trinken begonnen
        static constexpr int GuardShifts = 11; // Wachen, die an den Läusen begonnen haben
        static constexpr int Guards = 12;      // gerade auf Wache an den Läusen
        static constexpr int PreyTries = 13;   // Fangversuche an lebender Beute
        static constexpr int PreyEscapes = 14; // hat sich wieder losgerissen
        static constexpr int PreyKills = 15;
        static constexpr int SandWiped = 16;  // dabei entfernter Sand in Viertel-Ladungen (fehlt sonst in der Sandbilanz)
        static constexpr int BeetleVisits = 17;    // Marienkäfer, die an der Pflanze gelandet sind
        static constexpr int BeetleAttacked = 18;  // ... davon von Ameisen gebissen
        static constexpr int BeetleAte = 19;       // Läuse, die Marienkäfer gefressen haben
        static constexpr int BeetleContact = 20;   // s, in denen einer gebissen oder bespritzt wurde
        static constexpr int Swims = 21;           // Ameisen, die in den Bach gerutscht sind
        static constexpr int SwamAshore = 22;      // ... davon wieder an Land
        static constexpr int Count = 23;
    };

    class ANTSIM_API Habitat
    {
    public:
        static constexpr int MaxItems = 16;
        static constexpr int HeatCell = 10;   // Wärmegitter: 10 Sandzellen (1 cm)
        static constexpr int MaxPrey = 12;
        static constexpr float AphidAdultDays = 7.0f; // davor halbe Menge Honigtau

        const HabitatSettings* Settings = nullptr;
        bool On = false;                      // eingebaut (habitatOn bei Build); aus = Verhalten wie früher
        GridInfo Grid;
        NativeArray<HabitatItem> Items;       // Platz kind - 1, kind None = frei
        NativeArray<Aphid> Aphids;
        NativeArray<Prey> PreyItems;
        static float PreyVigor(const Prey& p); // 1 = frisch, 0 = fast überwältigt
        NativeArray<InsectBody> Insects;      // [nicht speichern] zu PreyItems, nur Darstellung
        Beetle Ladybird;                      // Marienkäfer an der Pflanze
        BeetleBody LadybirdBody;              // [nicht speichern] ... nur Darstellung
        float InsectTime = 0;                 // [nicht speichern] s Anzeigezeit (kleine Bewegungen)
        double insectClock = 0;               // [nicht speichern] siehe AntMotion::ShowTime
        float PreyWanted = 1.0f;              // 0..1 Eiweißhunger der Kolonie (setzt Foraging)
        std::vector<DecoItem> Deco;           // Steine, Rinden und Zweige (decoOn), fest gesetzt
        std::vector<DecoBody> DecoBodies;     // dieselben als Abstandsfeld für die Körper der Ameisen
        int DecoVersion = 0;                  // [nicht speichern] zählt bei jedem Aufbau hoch
        /// Je Spalte (x + sizeX·z): 0 = begehbar, sonst Höhe der Flüssigkeit (erste freie Zelle darüber).
        NativeArray<int> Liquid;
        /// Fallendes Wasser: je Spalte unterste und oberste nasse Zelle (lo | hi << 16), 0 = keins. Leer ohne Bach.
        NativeArray<int> Fall;                // [nicht speichern] steht fest, FillFall baut es beim Laden neu
        std::vector<StreamPoint> Stream;      // Bachlauf (streamOn), leer = Wasserschale
        NativeArray<float> StreamEdge;        // je Spalte: Zellen bis zum Wasser, negativ = im Wasser (nur mit Bach)
        std::vector<Swimmer> Swimmers;
        bool HasStream() const { return !Stream.empty() && StreamEdge.IsCreated(); }
        /// Wohin von `from` aus laufen, um nach `to` zu kommen: direkt, oder am Ufer entlang um den Bach, wenn er dazwischen liegt.
        float3 AroundStream(int3 from, float3 to) const;
        /// Trennt der Bach diese Spalte vom Nest? Zu Fuß kommt von dort niemand heim. Mit zweitem Terrarium gilt das nicht: der Schlauch beginnt drüben.
        bool AcrossStream(int col) const { return HasStream() && !Grid.Connected() && (int)wayLeft.size() == Grid.ColumnCount() && wayLeft[(size_t)col] >= 1e9f && wayRight[(size_t)col] < 1e9f; }
        static constexpr int DrinkAphid = 1000; // AntFood::partner beim Trinken: Laus-Nummer + 1000
        static constexpr int DrinkPrey = 2000;  // Beutestück + 2000
        /// Wo der Mund beim Trinken hinzeigt (cm): Rand des Tropfens auf der eigenen Seite, Wasserkante, Laus oder Beute.
        /// partner = AntFood::partner, at = ihr Platz, body = wo ihr Körper gerade steht (Nachbarinnen schieben). false = dort ist nichts.
        bool DrinkPoint(int partner, int3 cell, float3 at, float3 body, float3& point) const;
        /// Lässt Ameise i ins Wasser neben ihr fallen (Prüfung und Zufall). false = keines da.
        bool Swim(SimWorld& w, int i);
        /// Nächste Stelle der Bachmitte: Nummer in Stream, Abstand (Zellen) und Fließrichtung (x, z).
        int StreamNear(float x, float z, float& dist, float2& along) const;
        /// Nach dem Laden: alte Spielstände haben noch die Wasserschale.
        void AfterLoad();
        /// Bodentemperatur je Wärmezelle (hx + hs.x · (hy + hs.y · hz)).
        NativeArray<float> Heat;
        int3 HeatSize;
        float HeatGround = 0;                 // Bodenhöhe des Wärmegitters (Zellen)
        NativeArray<int> Stats;               // HabitatStat

        /// Feste Nestlage: Schacht-Spalte x/z, y = Tiefe der Gründungskammer in Zellen.
        int3 Nest;

        float DayClock = 6;                   // Tageszeit 0..24 h (6 = Licht an), folgt ColonyClock::DayPhase
        float Vibration = 0;                  // Klopfen/Deckel: 0..1, klingt in etwa 30 s ab (Alarm liest das)
        float Stress = 0;                     // Dauerstörung 0..1, klingt über etwa einen Kolonietag ab (Annahme)
        float Care = 1;                       // Pflege der Läuse 0..1 (1 = werden regelmäßig besucht)
        float SeasonDrop = 0;                 // so viele °C ist es wegen Winter gerade kühler
        float WinterLeft = 0;                 // ohne Jahreslauf: Kolonietage Winter, die noch kommen (0 = kein Winter)
        float MatPower = 0;                   // 0..1, wie stark die Heizmatte gerade heizt
        float LampPower = 0;                  // 0..1, was die Lampe gerade heizt (Thermostat)
        int LightMode = 0;                    // HabitatLight
        bool beyondSugar = false;             // SugarWater2 steht im zweiten Terrarium (AddSugar)
        int WasteRequests = 0;                // zählt hoch, wenn der Halter Abfall entfernt

        /// Baut Schalen und Stängel in den frischen Boden und legt die Nestlage fest (nach SoilSystem::Init, vor AntSystem::Init).
        void Build(const HabitatSettings* s, SoilSystem* soil);
        /// Feuchte Seite: Wasserquelle im Boden zwischen x0..x1 und z0..z1 (auch für das zweite Terrarium).
        static void WetSource(SoilSystem* soil, const HabitatSettings& s, int x0, int x1, int z0, int z1);
        void Init(SimWorld& w);
        void ScheduleTick(SimWorld& w, float tickSeconds);
        /// Raster wurde größer (zweites Terrarium): Felder umziehen.
        void Regrid(const GridInfo& from, const GridInfo& to);
        /// Schale Zuckerwasser an Spalte (x, z) dazustellen (zweites Terrarium).
        void AddSugar(int x, int z);
        /// Vorspulen: Klima, Läuse und Vorräte so, als wären days Kolonietage vergangen.
        void Skip(double days);
        void Dispose();

        // ---- Klima ----
        /// Temperatur in °C am Ort; über dem Boden die der Bodenoberfläche (dort laufen die Ameisen).
        float TemperatureAt(const SimWorld& w, int3 cell) const;
        /// Dasselbe ohne SimWorld (nur wenn On), für Jobs.
        float GroundTemperature(int3 c) const;
        /// Luft über dem Boden, ohne Lampe.
        float RoomTemperature() const;
        /// Tagesmittel im Boden bei cell, wenn Raum und Lampe so bleiben wie jetzt (ohne die Jahreszeit).
        float NestMean(int3 cell) const;
        /// Relative Luftfeuchte 0..1: draußen Raumluft, im Nest aus der Bodenfeuchte ringsum (SoilWater::Humidity).
        float HumidityAt(const SimWorld& w, int3 cell, bool outside) const;
        /// Feuchte der Luft im Nest: die der nächsten Wand (bis 8 Zellen), auch mitten in einer Kammer; nie unter `air` (Raumluft).
        static float NestHumidity(const SoilSystem& soil, int3 cell, float air);
        /// Licht 0..1 (mit Dämmerung). Rotlicht zählt als 0: Wege lernen geht darin nicht.
        float LampOn() const;
        bool IsNight() const { return LampOn() < 0.5f; }
        /// x-Zelle der Wärmeseite.
        float HeatSide() const { return On ? Item(HabitatItem::Lamp).pos.x : 0.0f; }
        bool IsWinter() const { return SeasonDrop > 0.0f || WinterLeft > 0.0f; }

        // ---- Futter und Wasser ----
        HabitatItem& Item(int kind) const { return Items[kind - 1]; }
        /// Teller, Schalen und Stängel, wie die Umgebung sie zeichnet (für Körper und Beine).
        void Shapes(std::vector<SolidShape>& out) const;
        /// Zuckerschale in Reichweite, die nicht leer ist (SugarWater oder SugarWater2), sonst 0.
        int SugarAt(int3 cell) const;
        /// Kann eine Ameise in Zelle c an den Gegenstand kommen (Rand der Schale, Teller, Stängelfuß)?
        bool InReach(int kind, int3 c) const;
        /// Entnimmt bis zu volume µl aus SugarWater oder Water, gibt die wirkliche Menge zurück.
        float Drink(int kind, float volume);
        /// Nächste Laus in Fühlerreichweite (maxDist Zellen) mit mindestens minDrop µl, -1 = keine.
        int FindAphid(int3 c, float maxDist = 1.8f, float minDrop = 0.02f) const;
        /// Laus betasten: gibt ihren Honigtau ab (höchstens volume µl).
        float TapAphid(int i, float volume);
        /// Frisst die Ameise die Laus statt sie zu melken? Mit anderem Zucker viel öfter (Offenberg 2001).
        bool WantsToEat(Random& rng, bool otherSugar, float book = 1.0f) const;
        /// Wie schlecht passt die Kammer für Brut, weil sie zu trocken ist (in °C Abweichung).
        float BroodDryness(int3 cell, bool pupa = false) const;
        /// Laus fressen: gibt mg Trockenmasse Eiweiß zurück.
        float EatAphid(int i);
        /// Nächstes Beutestück in Reichweite, -1 = keines.
        int FindPrey(int3 c, float maxDist = 2.5f) const;
        /// Fangversuch an Beute i: true = gepackt (oder schon tot). Sonst flieht das Tier.
        bool Grab(int i, Random& r);
        /// Festhalten, jeden Tick aufrufen: 0 = entwischt oder weg, 1 = lebt noch, 2 = tot.
        int Hold(int i);
        bool PreyGravel(float x, float z) const;
        float PreyWall(float x, float z, float r) const;
        /// Futterinsekten für das Bild nachführen (nach dem Abstandsfeld des Bodens, dt = Bildzeit).
        void PoseInsects(const SoilSdf& sdf, float dt);
        /// Mitte (Zellen) der Laus auf der Stängelachse in ihrer Höhe und Richtung nach außen.
        float3 AphidDir(const Aphid& a) const { return float3(math::cos(a.ang), 0.0f, math::sin(a.ang)); }
        /// Schneidet bis zu mg vom Beutestück ab, gibt die wirkliche Menge zurück.
        float TakePrey(int i, float mg);
        int AphidCount() const { int n = 0; for (int i = 0; i < Aphids.Length(); i++) n += Aphids[i].alive; return n; }

        /// Eingriff des Halters (KeeperAction). false = unbekannt oder gerade nicht möglich.
        bool Treat() const { return treatLeft > 0.0f; } // lockt gerade ein frischer Honigtropfen?
        bool Keeper(int action, float value);

        /// Darf eine Ameise in diese Zelle treten? (nicht auf die Flüssigkeit)
        static bool Blocked(const NativeArray<int>& liquid, int column, int y)
        {
            int l = liquid.Length() > column ? liquid[column] : 0;
            return l != 0 && y >= l && y < l + 4;
        }

        /// Liegt die Zelle im Wasserfall oder auf dem Fels dicht daneben? Ameisen gehen außen herum.
        static bool InFall(const NativeArray<int>& fall, int column, int y)
        {
            const int f = fall.Length() > column ? fall[column] : 0;
            return f != 0 && y >= (f & 0xffff) && y <= f >> 16;
        }

    private:
        friend struct SaveAccess; // Spielstand (SaveGame.cpp)
        SoilSystem* soilRef = nullptr;
        SimWorld* world = nullptr;
        bool winterStop = false;              // Halter hat den Winter beendet (mit Jahreslauf: Kalender springt aufs Frühjahr)
        float WinterTemp() const;             // tiefste Temperatur der Winterruhe: year.winterTemp, eine Stelle für alle
        bool YearLeads() const;               // year.yearOn: Winter kommt aus ColonyYear::TempOffset
        Random rng;
        double heatDebt = 0;                  // s Tagesuhr, die das Wärmegitter noch aufholen muss
        double births = 0, losses = 0;
        bool endless = true;
        float heatTarget = 0, roomDay = 0;
        float treatLeft = 0;                  // s, die der frische Honigtropfen noch lockt
        float treatIn = 0.6f;                 // Kolonietage bis zum nächsten von selbst

        void Place(SoilSystem* soil, int kind, float fx, float fz);
        void BuildDish(SoilSystem* soil, int kind, float inner, int depth);
        void BuildPlate(SoilSystem* soil);
        // Bach (HabitatStream.cpp)
        static const DecoField* StreamRock();
        bool StreamFits() const;
        void BuildStream(SoilSystem* soil);
        void SwimAnts(SimWorld& w, float dt);
        void WipeStream(SoilSystem* soil);
        void FillFall(float3 rock);
        void StreamWays();
        void NearBank(SimWorld& w);          // neue Kolonie: niemand startet jenseits des Bachs
        std::vector<float> wayLeft, wayRight; // [nicht speichern] Landweg je Spalte zur linken und rechten Bachseite (Zellen)
        float3 streamAt;                      // [nicht speichern] Platz der Felsstufe, nur beim Aufbau
        std::vector<byte> streamRock;         // [nicht speichern] Spalten der Felsstufe, nur beim Aufbau
        Random swimRng;                       // eigene Zufallszahlen: ohne Bach ändert sich nichts
        void BuildPlant(SoilSystem* soil);
        void BuildDeco(SoilSystem* soil);
        int Level(SoilSystem* soil, float3 pos, float radius);
        void AdvanceDayClock(double seconds);
        void HeatStep(float seconds);
        void HeatRun(double seconds);
        std::vector<int> matX;                // Wärmezellen an der Heizmatte, je z
        void Season(double days);
        void GrowAphids(double days, double seconds, double book);
        void AddAphid();
        void SeatAphid(Aphid& a) const;
        void SpreadAphids(float dt);          // Abstand halten und Umzüge (einmal je s)
        void MoveAphids(float dt);
        void MovePrey(SimWorld& w, float dt);
        void NewPrey(Prey& p, int kind, bool drop, bool atPlate);
        void KillPrey(Prey& p);
        bool Hop(Prey& p, float yaw);
        bool PreyMay(float x, float z, float fromY) const;
        bool PreyPath(int i, float3 d, float step) const;
        bool PreyClear(float x, float z, float half) const;
        float PreyGround(float x, float z) const;
        void GuardAphids(SimWorld& w);
        void Sip(SimWorld& w, int i);             // Wache trinkt nebenbei Honigtau
        // Erdmantel am Stängelfuß (HabitatMantle.cpp)
        bool BuildMantle(SimWorld& w, int i);
        int MantleSite(const SoilSystem& soil);
        int MantleSource(const SoilSystem& soil);
    public:
        bool InMantle(int3 q) const;
        float MantleShare(const SoilSystem& soil, bool low) const;
    private:
        Random beetleRng;                     // eigene Zufallszahlen: ohne Käfer ändert sich sonst nichts
        float beetleGap = 0;                  // s bis frühestens der nächste kommt
        void ComeBeetle();
        void LeaveBeetle();
        void VisitBeetle(float dt, double days);  // einmal je s: kommt einer?
        void MoveBeetle(SimWorld& w, float dt);
        void MeetBeetle(SimWorld& w, float dt);   // Ameisen am Käfer
        void SeatBeetle(float3& pos, float3& fwd, float3& up) const;
        bool BeetleMayEat() const { return !endless || AphidCount() > Settings->aphidMin; }
        void PoseBeetle(float dt);
        float LarvaBrake() const;
        void Restock(float dt, double days);
        void Wipe(SoilSystem* soil);
        int HeatIndex(int x, int y, int z) const { return x + HeatSize.x * (y + HeatSize.y * z); }
    };
}
