// Ernährung und soziale Kontakte (Teil der Bewegungsschicht, deterministisch im Simulations-Tick).
// Gegenstück zu Assets/AntSim/Runtime/Nutrition.cs (Namen 1:1, bitgleich).
//
// - Jede Ameise hat einen Kropf ("sozialer Magen", µl) und einen eigenen Vorrat (0..1, wie satt sie ist).
//   Der Vorrat sinkt mit der Zeit, aus dem Kropf füllt sie ihn nach. Larven haben einen eigenen Futterstand.
// - Draußen liegt eine Futterstelle (Honigtropfen). Wer vorbeikommt und Platz im Kropf hat, trinkt (L. niger ~50 s,
//   ~0,5 µl, Mailleux et al. 2009). Später füttert hier der Spieler.
// - Mund-zu-Mund-Füttern (Trophallaxis): Hungrige betteln Nestgenossinnen mit vollerem Kropf an. Die Geberin würgt
//   einen Teil hoch (satte Kolonie: weniger als ein Drittel, hungrige: fast alles), die Futter-Kette läuft so von
//   den Sammlerinnen bis zu den Ammen. Beide stehen dabei still, Kopf an Kopf (Ereignis > 5 s, Planckaert et al. 2019).
// - Ammen füttern Larven und die Königin aus ihrem Kropf.
// - Gegenseitiges Putzen: Ruhende putzen ab und zu eine Nachbarin.
//
// Zeitmaßstab: Fressen, Teilen und Putzen laufen in echter Zeit, der Hunger aber im Zeitraffer der Kolonie.
#pragma once
#include "antsim/Api.h"
#include <functional>
#include <memory>
#include <vector>
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"
#include "antsim/MotionSettings.h"

namespace AntSim
{
    constexpr float PreyPiece = 0.1f; // mg Eiweiß: ab hier trägt sie ein sichtbares Beutestück in den Kiefern (AntPose zeichnet es), darunter ist es Vorrat im Kropf

    struct AntGait;     // antsim/AntMotion.h (AntMotion.h bindet diesen Header ein)
    class AntSystem;    // antsim/AntSystem.h
    class SoilSystem;   // antsim/SoilSystem.h
    class Habitat;      // antsim/Habitat.h
    class SimWorld;     // antsim/SimWorld.h
    class ColonyYear;   // antsim/ColonyYear.h
    struct AntBio;      // antsim/AntBio.h

    struct AntTask; // antsim/TaskAlloc.h
    struct FoodRole
    {
        static constexpr byte None = 0;
        static constexpr byte Donor = 1;     // gibt Futter (Mund-zu-Mund) an partner
        static constexpr byte Receiver = 2;  // bekommt Futter von partner
        static constexpr byte Drink = 3;     // trinkt an der Futterstelle
        static constexpr byte FeedLarva = 4; // Amme füttert Larve (partner = Brut-Index)
        static constexpr byte Groomer = 5;   // putzt die Nestgenossin partner
        static constexpr byte Groomed = 6;   // wird von partner geputzt
        static constexpr byte LickBrood = 8; // Amme beleckt ein Stück Brut (partner = Brut-Index)
        static constexpr byte LickQueen = 9; // Amme beleckt die Königin (partner = 0). Mehrere zugleich, die Königin bleibt dabei frei
        static constexpr byte PupaFluid = 7; // Amme nimmt Flüssigkeit einer späten Puppe auf (partner = Brut-Index)
    };

    /// Ernährungs-Zustand einer Ameise.
    struct AntFood
    {
        float crop = 0;      // Kropf-Inhalt in µl
        float reserve = 0;   // eigener Vorrat 0..1 (1 = satt)
        int partner = 0;     // Partnerin (Ameise) bzw. Brut-Index, -1 = keine
        byte role = 0;       // FoodRole
        float timer = 0;     // Restdauer der Handlung in s
        float rate = 0;      // µl/s beim Teilen und Trinken
        float cooldown = 0;  // so lange keine neue Handlung (s)
        byte alive = 0;      // 0 = war beim letzten Tick noch nicht geschlüpft
        // Klima am Ort (Zwischenspeicher, alle halbe Sekunde neu: Wärme und Feuchte zu suchen ist teuer)
        byte climOut = 0;       // war draußen
        float climHeat = 1.0f;  // Umsatz-Faktor aus der Temperatur (Q10)
        float climDays = 0.0f;  // Tage bis zum Verdursten bei der Luftfeuchte hier, 0 = noch nicht bestimmt
        float climSoil = 0.0f;  // Wasseraufnahme aus feuchter Kammerwand hier (Anteil je Kolonietag)
        float seen = 0.0f;      // Hunger der Nestgenossinnen, denen sie zuletzt Futter gab (0..1, gleitendes Mittel)
        Random rng;
    };

    /// Zähler für Auswertungen (ColonyLab).
    struct FoodStat
    {
        static constexpr int Shares = 0;
        static constexpr int ShareTicks = 1;
        static constexpr int Drinks = 2;
        static constexpr int DrinkTicks = 3;
        static constexpr int LarvaFeeds = 4;
        static constexpr int QueenFeeds = 5;
        static constexpr int Grooms = 6;
        static constexpr int GroomTicks = 7;
        static constexpr int ProteinIn = 8;     // Eiweiß ins Nest geholt (Beute, Läuse), µg je Handlung (ungebucht)
        static constexpr int ProteinLarva = 9;  // an Larven verfüttert, µg
        static constexpr int ProteinQueen = 10; // an die Königin weitergegeben, µg
        static constexpr int ProteinPupa = 11;  // aus Puppen-Flüssigkeit, µg
        static constexpr int SugarIn = 12;     // Zucker aus Schale und Läusen getrunken, 0,1 µg (ungebucht)
        static constexpr int Count = 13;
    };

    /// Werte für den Job (aus FoodSettings).
    struct ANTSIM_API FoodParams
    {
        byte enabled = 0;
        float begFed = 1.0f, cropCapacity = 0, drinkRate = 0, shareRate = 0, minShareTime = 0, hungerTime = 0, queenHungerTime = 0, digestRate = 0, ownNeed = 0;
        float begThreshold = 0, solicitRate = 0, giveSpread = 0, giveEase = 1, giveKeep = 0, giveFed = 0, giveStarved = 0, larvaHungerTime = 0, larvaMeal = 0, larvaNeed = 0, larvaFeedTime = 0, larvaFeedRate = 0, starveSlow = 0;
        float sourceVolume = 0, refillTime = 0, sourceRadius = 0, groomRate = 0, groomTime = 0, groomSpread = 0, groomMax = 0, contactCells = 0;
        float2 sourcePos;
        // Energiebilanz (Studien-Dokument), siehe FoodSettings
        byte bioOn = 0;
        float cropMax = 0, refVolume = 0, sugarEnergy = 0, restPower = 0, walkFactor = 0, walkDuty = 0, metabQ10 = 0, emptyThrottle = 0;
        float fatOldAge = 0, insideTrips = 0, waterLoad = 0, proteinEnergy = 0, waterQ10 = 0, soilWetHum = 0, soilDrink = 0, soilDrinkTo = 0;
        float fatInside = 0, fatForager = 0, fatShed = 0, fatGain = 0, dryDays = 0, nestDays = 0, airDry = 0, airHumid = 0, cropDrink = 0, waterPerUl = 0;
        float preyLoad = 0, preyTime = 0, bigPreyTime = 0, preyChew = 0, tapTime = 0, larvaDays = 0, larvaProtein = 0, larvaBite = 0, larvaSip = 0, larvaFeedBio = 0, lickTime = 8.0f, queenLickRate = 0, larvaSugarShare = 0;
        float queenProteinFull = 0, queenProteinUse = 0, queenFoundingUse = 0, pupaFluidFrom = 0, pupaFluid = 0, pupaFluidProtein = 0, pupaFluidRate = 0;
        float pupaSeconds = 300;   // Dauer des Puppenstadiums (AntSettings.pupaSeconds), setzt Nutrition

        static FoodParams From(const FoodSettings* s);
    };

    /// Ein Tick Ernährung für alle Ameisen (ein Thread, feste Reihenfolge = wiederholbar).
    /// Paare werden nur alle pairEvery Ticks gesucht (Nachbarsuche über das Gedränge-Raster, Zählsortierung).
    struct ANTSIM_API NutritionJob
    {
        FoodParams p;
        float dt = 0;
        long long tick = 0;
        int pairEvery = 0;
        GridInfo grid;
        CrowdGrid crowdGrid;
        NativeArray<Ant> ants;
        NativeArray<Brood> brood;
        NativeArray<AntGait> gait;
        NativeArray<int> heightMap;
        NativeArray<int> initialHeight;
        NativeArray<AntFood> food;
        NativeArray<float> larvaFood;
        NativeArray<float4> sources;   // xyz = Zelle der Futterstelle (Mitte), w = Rest in µl
        NativeArray<float> sourceTimer;
        NativeArray<int> stats;
        int mask = 0;                  // Hash-Tabelle der 4-mm-Zellen: Größe mask + 1 (2er-Potenz ≥ 2 × Ameisen)
        NativeArray<int> cellStart;    // mask + 2
        NativeArray<int> cellItems;    // ants.Length
        NativeArray<int> larvaStart;   // mask + 2
        NativeArray<int> larvaItems;   // brood.Length
        /// Fremde kleine Aufträge (lesen nur Ameisen, schreiben nichts von hier), die neben dem Stoffwechsel auf den anderen
        /// Kernen laufen statt einzeln auf einem.
        const Jobs::Tasks* beside = nullptr;
        NativeArray<int> visit;        // mask + 1: zuletzt durchsucht bei Suche Nr. stamp
        NativeArray<int> begHint;      // je Ameise: vorab (parallel) gefundene Geberin beim Betteln, -1 keine, -2 nicht gesucht
        NativeArray<int> stampRef;     // [0] = laufende Suchnummer (bleibt zwischen Ticks)
        NativeArray<int> tender;       // je Brutplatz: Amme, die gerade füttert (-1 = keine)
        NativeArray<byte> cells;       // Bodenzellen: Kontakt nur durch Luft, nicht durch Erdwände
        int stamp = 0;
        uint seed = 0;                 // Nest-Nummer: feste Eigenarten je Ameise
        float Keeps(int j) const;
        bool Willing(int j, const Ant& o) const; // gibt sie in dieser Runde Futter ab?

        // ---- Energiebilanz (p.bioOn, NutritionBio.cpp)
        NativeArray<AntTask> tasks;      // [ReadOnly] Aufgabe je Ameise; leer = ohne Aufgabenwahl
        NativeArray<AntBio> bio;         // Fett (J), Wasser 0..1, Wunschvolumen; leer = alter Hunger
        NativeArray<float> protein;      // Eiweiß je Tier in mg (Beute im Kiefer / im Körper)
        NativeArray<float> cropMolar;    // Zucker im Kropf in mol/l
        Habitat* habitat = nullptr;      // Schalen, Läuse, Beute (nur dieser eine Thread entnimmt); nullptr/aus = Sources[0]
        const SimWorld* world = nullptr; // Wärme und Luftfeuchte je Zelle
        NativeArray<byte> larvaRest;     // je Brutplatz 1 = Larvenruhe (Jahreslauf setzt Nutrition::LarvaRest), leer = keine
        float dayStep = 0, book = 1;     // Kolonietage je Tick, Buchungsfaktor je Handlung (ColonyClock)

        void Execute();

        /// Hunger 0..1 (1 = ausgehungert) aus Kropf und Fett; für Futtersuche und Rekrutierung.
        static float Hunger(const AntFood& f) { return 1.0f - math::saturate(f.reserve); }

    private:
        float Capacity(const Ant& a);
        AntFood Fresh(AntFood f);
        bool Free(int i, const AntFood& f, const Ant& a);
        void UpdateSource();
        void Continue(int i);
        AntFood EndOf(AntFood f);
        static bool Far(int3 a, int3 b, float cells);
        int Key(int3 q);
        void BuildCells();
        bool TryDrink(int i, const Ant& a, AntFood f, float cap);
        bool TryBeg(int i, float interval);
        /// Beste Geberin für Bettlerin i (nächste, bei Gleichstand die zuerst gefundene). Ändert nichts (läuft parallel).
        int ScanBeg(int i, const Ant& a, float fillI);
        /// Geberinnen-Daten je Platz der Zellen-Tabelle (vorab gepackt für die parallele Bettel-Vorsuche)
        struct Donor { int3 cell; float fill; byte ok, cropOk, prey, open; }; // open: ok, aber auch für die Königin
        /// Donor-Daten dieser Runde in der Reihenfolge von cellItems (nullptr = ohne Vorsuche).
        const Donor* packed = nullptr;
        /// Tabellen-Plätze der 27 Felder um cell, in denen jemand in Kontaktweite sein kann: jeder einmal, in Suchreihenfolge.
        int NearKeys(int3 cell, int* keys);
        int ScanBegPacked(int i, const Ant& a, float fillI, const Donor* dn);
        /// Kommt j gerade als Geberin für Bettlerin i in Frage?
        bool BegCandidate(int i, const Ant& a, int j, float fillI);
        float GiveShare(const AntFood& receiver, const AntFood& donor);
        /// Geberin merkt sich, wie hungrig die Empfängerin war (rund die letzten 6 Fütterungen).
        static void Notice(AntFood& donor, const AntFood& receiver) { donor.seen += (math::saturate(1.0f - receiver.reserve) - donor.seen) * 0.15f; }
        bool Reach(int3 a, int3 b);
        bool Reach(int3 a, int3 b, float range);
        void FeedQueen(int q, float interval);
        bool TryOffer(int i, float interval);
        bool TryFeedLarva(int i, const Ant& a, float interval);
        void TryGroom(int i, const Ant& a, float interval);
    public:
        /// Dauer eines Putzvorgangs in s: meist kurz, selten Minuten.
        static float GroomSeconds(Random& rng, float median, float spread, float most);
    private:
        void ForNeighbours(int3 cell, int3& q0);
        // Energiebilanz
        bool BioOn() const { return p.bioOn != 0 && bio.Length() == ants.Length(); }
        float Metabolize(int i, const Ant& a, AntFood& f);
        void LarvaHunger();
        bool TryHabitat(int i, const Ant& a, AntFood f);
        bool ContinueHabitat(int i, const Ant& a, AntFood& f);
        void ShareExtras(int donor, int receiver, float give, float least = 0.0f);
        bool HasProtein() const;
        bool QueenWantsProtein(int q) const;
        bool LatePupa(int b) const;
        bool TryPupaFluid(int i, const Ant& a, float interval);
        /// Amme mit der Aufgabe Brutpflege beleckt das Stück neben sich, das am längsten gewartet hat.
        bool TryLickBrood(int i, const Ant& a);
        bool TryLickQueen(int i, const Ant& a, float interval);
    };

    /// Ernährung aller Ameisen (Daten + Einplanen). Gehört zu AntMotion.
    class ANTSIM_API Nutrition
    {
    public:
        /// Einstellungen (gehören dem Aufrufer; bei nullptr in Init eigene Standardwerte). nullptr vor Init.
        FoodSettings* Settings = nullptr;
        NativeArray<AntFood> Food;
        /// Futterstand je Brutplatz (nur Larven: 0 = hungrig, 1 = satt).
        NativeArray<float> LarvaFood;
        /// Futterstellen: xyz = Zelle, w = Rest in µl.
        NativeArray<float4> Sources;
        NativeArray<int> Stats;
        /// Energiebilanz: Eiweiß je Tier (mg) und Zucker im Kropf (mol/l). Leer, wenn bioOn aus.
        NativeArray<float> Protein;
        NativeArray<float> CropMolar;
        /// Larvenruhe je Brutplatz (1 = gestoppt, braucht 10× weniger). Gehört dem Jahreslauf (ColonyYear), leer = keine.
        NativeArray<byte> LarvaRest;
        /// Eiweißstand 0..1 (Königin: gegen queenProteinFull, Arbeiterin: gegen eine Beuteladung).
        float ProteinLevel(int i, bool queen) const;
        /// Zucker im Kropf 0..1 (Wasser im Kropf zählt nicht; 1 = halber Bezugskropf mit 0,5-molarem oder süßerem Inhalt).
        float SugarLevel(int i, float size) const;
        /// Bezug für "wie voll ist der Kropf" in µl (bioOn: refVolume, sonst cropCapacity).
        float RefVolume() const { return fp.bioOn != 0 ? fp.refVolume : fp.cropCapacity; }

        /// Zuckerwasser kommt aus der festen Umgebung (Lage, Reichweite, Vorrat) statt aus sourceX/sourceZ. nullptr = wie früher.
        void UseHabitat(Habitat* h) { habitat = h; }
        void Init(FoodSettings* s, int antCount, int broodCount, CrowdGrid crowdGrid, uint seed);
        void ScheduleTick(float dt, NativeArray<AntGait> gait, AntSystem* colony, SoilSystem* soil, const Jobs::Tasks& beside);
        /// Energiebilanz: Körperzustand und Uhren der Welt (setzt SimWorld vor jedem Tick).
        NativeArray<AntBio> Bio; // [nicht speichern]
        const SimWorld* World = nullptr;
        /// Kropf-Größe einer Ameise in µl (wächst mit dem Körpervolumen).
        float Capacity(float size);
        void Dispose();
        /// Einstellungen neu einlesen, ohne Neustart (Werte, die nur Größen festlegen, wirken erst bei Init).
        void RefreshParams();

    private:
        friend struct SaveAccess; // Spielstand (SaveGame.cpp)
        std::shared_ptr<FoodSettings> ownSettings; // C#: new FoodSettings(), wenn s == null
        NativeArray<float> sourceTimer;
        NativeArray<int> cellStart, cellItems, larvaStart, larvaItems;
        FoodParams fp;
        Habitat* habitat = nullptr;
        long long tick = 0;
        int mask = 0;
        NativeArray<int> visit, stampRef, tender, begHint;
    };
}
