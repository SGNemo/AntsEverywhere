// Portiert aus Assets/AntSim/Runtime/AntMotion.cs (bitgleich, siehe SimCore/PORTING.md).
//
// Bewegungsschicht über dem Verhalten (AntSystem). Zwei Teile:
//
// 1. Gang (im Simulations-Tick, deterministisch): Echte Ameisen laufen nicht gleichmäßig, sondern in kurzen
//    Laufphasen mit Stopps dazwischen, in denen sie mit den Fühlern tasten und den Kopf schwenken. Ab und zu putzen
//    sie sich, und wenn sie einer Nestgenossin begegnen, betrillern sie sich kurz mit den Fühlern.
//    Ergebnis je Ameise ist ein Tempo-Faktor (Gait), mit dem AntDecideJob ihren Schritt-Fortschritt multipliziert.
//    Mit keepThroughput laufen sie zwischen den Pausen etwas schneller, sodass sie im Mittel gleich viel schaffen.
//
// 2. Körper (nur fürs Zeichnen, ändert nichts an der Simulation): Kopf, Brust und Hinterleib sind drei Punkte mit
//    festen Abständen (Kettenprinzip). Der Kopf folgt dem logischen Weg der Ameise mit Schlängeln und Zufall, Brust
//    und Hinterleib ziehen hinterher. Ein Abstandsfeld aus den Bodenzellen hält den Körper an der Oberfläche (auch an
//    Wänden und Decken). Ameisen schieben sich gegenseitig weg. Beine/Fühler: AntRig.h.
#pragma once
#include "antsim/Api.h"
#include <memory>
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntSettings.h"
#include "antsim/MotionSettings.h"
#include "antsim/Nutrition.h" // Nutrition.h deklariert AntGait nur vor und bindet diesen Header nicht ein
#include "antsim/SoilSdf.h"
#include "antsim/Traffic.h"
#include "antsim/Encounter.h"
#include <vector>

namespace AntSim
{
    class AntSystem;   // antsim/AntSystem.h
    class SoilSystem;  // antsim/SoilSystem.h

    struct GaitMode
    {
        static constexpr byte Walk = 0;      // läuft
        static constexpr byte Stop = 1;      // kurzer Stopp: Fühler tasten, Kopf schwenkt
        static constexpr byte Groom = 2;     // putzt Fühler und Beine
        static constexpr byte Meet = 3;      // Begegnung: Fühler-Kontakt mit einer Nestgenossin
        static constexpr byte Still = 4;     // steht still (Königin, ruhend in der Kammer)
        static constexpr byte Share = 5;     // Mund-zu-Mund-Füttern (gibt oder bekommt), steht Kopf an Kopf
        static constexpr byte Drink = 6;     // trinkt an der Futterstelle
        static constexpr byte Tend = 7;      // Amme füttert eine Larve
        static constexpr byte Allogroom = 8; // putzt eine Nestgenossin oder wird geputzt
    };

    /// Gang-Zustand einer Ameise (im Simulations-Tick).
    struct AntGait
    {
        byte dozed = 0;      // ruhte im letzten Tick (lange Ruhepausen enden, sobald sie etwas vorhat)
        byte mode = 0;
        float timer = 0;     // Restdauer des Zustands in s
        float jitter = 0;    // langsam schwankendes Tempo (Ornstein-Uhlenbeck)
        float ramp = 0;      // 0..1 Anlaufen nach einem Stopp
        float speed = 0;     // Ergebnis: Tempo-Faktor für AntDecideJob (0 = steht)
        float hesitate = 0;  // > 0: zögert gerade (s)
        byte onTrail = 0;    // 1 = läuft auf einer Duftspur (Fühler eng und tief)
        float mean = 0;      // gleitender Mittelwert des Tempos ohne Ausgleich (für keepThroughput)
        byte tap = 0;        // 1 = tippt gerade eine Entgegenkommende an (Encounter.h), steht dabei
        int groomSide = 0;   // welcher Fühler geputzt wird (-1 / +1)
        Random rng;
    };

    class SimWorld;

    /// Werte für die Jobs (aus MotionSettings).
    struct ANTSIM_API MotionParams
    {
        byte enabled = 0, keepThroughput = 0, tempSpeed = 0;
        float tempQ10 = 1, tempRef = 22, tempMin = 5, tempMax = 35, wallSpeed = 1, slopeSpeed = 1, tapTime = 0;
        float walkBout = 0, stopTime = 0, groomShare = 0, groomTime = 0, meetRate = 0, meetTime = 0, carryFocus = 0, restSlow = 0;
        float speedJitter = 0, rampTime = 0, surfaceSpeed = 0, nestSpeed = 0, maxBoost = 0, restPause = 0;
        float meander = 0, meanderWave = 0, wander = 0, follow = 0, strideBodyLengths = 0, antennaHz = 0, antennaSearchHz = 0, bodyPush = 0, maxStepHz = 0;

        /// s darf nicht nullptr sein (wie in C#).
        static MotionParams From(const MotionSettings* s);

        /// Tempo-Faktor bei Temperatur t (°C): tempQ10^((t − tempRef) / 10), t begrenzt auf tempMin..tempMax.
        static float TempFactor(const MotionParams& m, float t);

        /// Schrittlänge (cm) je Tempo: Schrittfrequenz f = 19 Hz · (v / 30 mm/s)^0,55, gedeckelt bei maxStepHz.
        static float Stride(const MotionParams& m, float speed, float scale);
    };

    /// Gang je Ameise und Tick. Läuft vor AntDecideJob. Liest nur Ants/Crowd/Höhen, schreibt nur Gait/Speed.
    /// Eigener Zufall je Ameise, damit der Zufall des Verhaltens unberührt bleibt.
    struct ANTSIM_API GaitTickJob
    {
        MotionParams m;
        float dt = 0;
        GridInfo grid;
        CrowdGrid crowdGrid;
        NativeArray<Ant> ants;
        NativeArray<int> crowd;
        NativeArray<int> heightMap;
        NativeArray<int> initialHeight;
        NativeArray<float> trailPher;
        NativeArray<AntFood> food;   // leer = keine Ernährung
        float starveSlow = 0;        // Ausgehungerte laufen bis zu so viel langsamer
        const SimWorld* world = nullptr; // Wärme je Zelle (Habitat::TemperatureAt); nullptr = kein Temperatur-Tempo
        NativeArray<byte> cells;         // Boden: an Wand und Decke (keine Erde darunter) etwas langsamer; leer = aus
        const float* tap = nullptr;      // Restdauer eines Kontakts auf der Straße (Encounters::Hold)
        NativeArray<AntGait> gait;
        NativeArray<float> speed;

        void Execute(int i);

        /// Log-normal verteilte Dauer mit gegebenem Median (schief: viele kurze, wenige lange).
        static float LogNormal(Random& rng, float median, float sigma);
        static float Normal(Random& rng);
    };

    /// Körper einer Ameise in Weltkoordinaten (cm). Kopf, Brust, Hinterleib = Mittelpunkte der Körperteile.
    struct AntBody
    {
        float3 head, thorax, gaster;
        float3 up;               // Körper-Oben (zeigt vom Untergrund weg, an der Decke nach unten)
        float travel = 0;        // gelaufener Weg in cm (für Schlängeln und Beine)
        float lateral = 0;       // zufälliges seitliches Abweichen (cm)
        float gaitPhase = 0;     // Dreifuß-Gang: 0..1
        float antennaPhase = 0;  // Fühler-Schwingen
        float3 contact;          // Kopf der nächsten Nestgenossin (für Fühler-Kontakt)
        float contactDist = 0;   // Abstand dazu (cm), groß = niemand
        float clearance = 0;     // Platz um die Brust (cm) – für enge Gänge
        float scale = 0;         // Körpergröße (1 = Arbeiterin)
        float speed = 0;         // geglättetes Tempo der Brust (cm/s)
        float3 heading;          // Laufrichtung der Brust
        float3 axisPrev;         // Körperachse im letzten Frame (Drehen auf der Stelle treibt die Beine)
        float3 logPrev;          // logische Lage im letzten Frame
        float vLog = 0;          // Tempo der logischen Lage (cm/s)
        float neck = 0;          // Halswinkel (rad)
        float stopT = 0;         // so lange steht sie schon (s)
        float meetT = 0;         // > 0: Fühler-Kontakt mit der Ameise bei contact
        float contactFacing = 0; // Skalarprodukt der Laufrichtungen mit der nächsten Nestgenossin (−1 = entgegen)
        float4 antennaNoise;     // Zufall der Fühler: Gier links/rechts, Nick links/rechts
        byte act = 0;            // laufende Kontakt-Handlung (FoodRole): Füttern, Trinken, Larve, Putzen
        byte hungry = 0;         // 1 = hungrig: bettelt (Kopf höher, Fühler trommeln schneller)
        float fill = 0;          // Kropf-Füllung 0..1 (voller Kropf = dicker Hinterleib)
        uint frame = 0;
        int init = 0;            // 0 = noch nicht aufgestellt
        float3 logA, logB;       // logische Lage: von wo nach wo sie gerade gleitet (die Simulation rechnet nur 20 Takte je s)
        float logT = 0;          // s seit dem letzten Takt, der sie bewegt hat
        float3 pace;             // Geschwindigkeit der Brust beim Laufen (cm/s, weich)
        float3 swayT, swayH, swayG; // feine Eigenbewegung von Brust, Kopf, Hinterleib (steckt in thorax, head, gaster; BodyLifeJob)
        float3 upBase;           // Körper-Oben ohne Eigenbewegung
        float awake = 1;         // 0 = schläft, 1 = wach (weich)
        byte swayed = 0;         // 1 = Eigenbewegung ist aufgelegt
    };

    /// Körpermaße einer Arbeiterin (cm), werden mit AntBody.scale multipliziert.
    struct AntShape
    {
        static constexpr float Length = 0.43f;      // Gesamtlänge
        static constexpr float HeadToThorax = 0.115f;
        static constexpr float ThoraxToGaster = 0.17f;
        static constexpr float Ride = 0.05f;        // Abstand der Körpermitte zum Untergrund
        static constexpr float Radius = 0.035f;     // für Kollision mit dem Boden
        static constexpr float Spacing = 0.09f;     // so dicht kommen sich zwei Körperachsen höchstens
        static constexpr float LegReach = 0.16f;    // seitliche Reichweite eines Fußes
    };

    /// Abstandsfeld aus den Bodenzellen: Abstand zum nächsten festen Material (Erde, lose Körner, Glas).
    struct ANTSIM_API SoilField
    {
        GridInfo grid;
        NativeArray<byte> cells;
        const SoilSdf* sdf = nullptr; // gesetzt: Abstand zur sichtbaren (weichen) Oberfläche statt zu den Zellkanten

        bool Solid(int3 q) const
        {
            if (!grid.InBounds(q)) return grid.IsGlass(q);
            return cells[grid.Index(q)] != CellType::Air;
        }

        /// Abstand von p zur nächsten festen Zelle (Kasten-Abstand) im Umkreis von 2 Zellen und die Richtung weg von ihr.
        /// Kein fester Untergrund in Reichweite: dist = 2,5 Zellen, normal = (0,1,0).
        /// body: Rumpf, Kieskörner zählen geglättet (SoilSdf::Distance).
        float Distance(float3 p, float3& normal, bool body = false) const;
    };

    /// Räumliches Raster für Nachbarsuche der Körper (Zählsortierung, deterministisch).
    /// Zelle 2 mm. Schritt 1: Zählen, 2: Präfixsumme, 3: Einsortieren (alles in BodyHashJob).
    struct BodyHash
    {
        static constexpr float CellSize = 0.2f;
        int mask = 0; // Tabellengröße - 1 (2er-Potenz)

        static int Key(float3 p, int mask)
        {
            int3 c = int3(math::floor(p / CellSize));
            return Key(c, mask);
        }

        static int Key(int3 c, int mask)
        {
            uint h = (uint)c.x * 73856093u ^ (uint)c.y * 19349663u ^ (uint)c.z * 83492791u;
            return (int)(h & (uint)mask);
        }
    };

    struct ANTSIM_API BodyHashJob
    {
        int mask = 0;
        NativeArray<AntBody> bodies;
        NativeArray<Ant> ants;
        NativeArray<int> start;   // mask+2 Einträge
        NativeArray<int> items;   // n Einträge

        void Execute();
    };

    /// Körper je Ameise und Frame bewegen (nur Darstellung). Liest die Körper des letzten Frames (prev) und schreibt
    /// die neuen (bodies).
    struct ANTSIM_API BodyStepJob
    {
        static constexpr float NeckLimit = 0.6f;     // rad, ±35°
        static constexpr float PetioleLimit = 0.45f; // rad, ±25°

        MotionParams m;
        float frameDt = 0;     // simulierte Sekunden seit dem letzten Frame
        float time = 0;        // simulierte Zeit (für Schwingungen)
        float4 focus;          // Kamera und Umkreis (cm) wie in BodyCollideJob
        uint step = 0;         // zählt die Bilder
        byte halfRate = 0;     // 1 = außerhalb des Umkreises nur jedes zweite Bild rechnen
        int mask = 0;
        SoilField field;
        NativeArray<Ant> ants;
        NativeArray<AntGait> gait;
        NativeArray<AntBody> prev;
        NativeArray<int> hashStart;
        NativeArray<int> hashItems;
        NativeArray<AntFood> food;     // Ernährung (leer = aus)
        NativeArray<Brood> brood;
        NativeArray<float4> sources;   // Futterstellen (Zelle, Rest)
        const Habitat* habitat = nullptr; // feste Umgebung: sagt, wo genau der Mund trinkt
        NativeArray<float4> rimSlot;   // Trinkplatz am Rand der Zuckerschale (x, Winkel, z, 1 = gesetzt), siehe AntMotion::AssignRim
        float cropCapacity = 0;
        float begThreshold = 0;
        int contactOnly = 0;           // 1 = keine Nachbarsuche: Wegschieben und Fühler-Kontakt macht BodyCollideJob
        const int* mate = nullptr;     // Partnerin beim Antippen auf der Straße (Encounters::Mate, -1 = keine)
        NativeArray<AntBody> bodies;

        void Execute(int i);

        static void Push(float3 p, float r, const AntBody& o, float so, float3& push);
        static void Add(float3 p, float r, float3 q, float rq, float3& push);
        static float3 NoInto(float3 push, float3 n);
        static float3 RotateToward(float3 from, float3 to, float maxAngle);
        static constexpr float Tick = 0.05f;        // s, SimWorld::TickSeconds
        static constexpr float SurfaceRate = 25.0f; // 1/s: so schnell federt der Körper auf seine Höhe über dem Boden (Annahme)
        float3 Surface(float3 p, float ride, float3& n, float& dist, float dt, bool hard = false);
        static float Hash01(int i);
        /// Zufallszahl ungefähr normalverteilt (Mittel 0, Streuung 1) je Ameise und Frame.
        static float Gauss(int i, uint frame);
        /// Glattes Rauschen -1..1 über die Zeit (für sehr langsame Bewegungen).
        static float Smooth(int i, float t);
    };

    /// Ein Körperteil als Kapsel (Strecke a–b mit Radius r; Kugel: a == b).
    struct BodyPart
    {
        float3 a, b;
        float r = 0;
        float3 Mid() const { return (a + b) * 0.5f; }
    };

    /// Kollisionsformen einer Ameise, passend zu den Meshes der Darstellung (Kapseln für Kopf, Brust und Hinterleib;
    /// voller Kropf macht den Hinterleib dicker; Königin mit eigenem Hinterleib).
    struct ANTSIM_API BodyParts
    {
        /// Hals und Stielchen geben nur begrenzt nach: Kopf und Hinterleib höchstens MaxBend aus der Flucht. Ohne die Grenze klappt das
        /// Gedränge Tiere wie ein Taschenmesser zusammen (jedes siebte über 60 Grad).
        static constexpr float MaxBend = 0.80f;
        static constexpr float HeadHalf = 0.018f; // halbe Strecke der Kopf-Kapsel (Größe 1, cm)
        /// Mitte des gezeichneten Hinterleibs hinter der Brust (Größe 1, cm).
        static constexpr float GasterAt(bool queen) { return queen ? 0.232f : 0.139f; }
        static void Unfold(AntBody& b, float share);
        static void Of(const AntBody& b, bool queen, BodyPart out[3]);
        /// Kürzester Abstand zweier Strecken; pa/pb = nächste Punkte.
        static float SegmentDistance(float3 a0, float3 a1, float3 b0, float3 b1, float3& pa, float3& pb);
    };

    /// Raster der Körperteile (3 je Ameise) und der Brutstücke (je eine Kugel) für die Kollision. Zelle 2 mm.
    /// Teile, die weiter als BigReach um ihre Mitte reichen (Königin), stehen statt im Raster in der Liste big.
    struct ANTSIM_API PartHashJob
    {
        static constexpr float CellSize = 0.2f;
        static constexpr float BigReach = 0.14f;
        int mask = 0;
        GridInfo grid;
        float larvaSeconds = 60.0f;
        NativeArray<AntBody> bodies;
        NativeArray<Ant> ants;
        NativeArray<Brood> brood;
        static constexpr int BroodBalls = 6; // Kugeln je Brutstück
        NativeArray<float4> broodSphere; // BroodBalls je Brutstück: Mitte, Radius (0 = keins, wird getragen)
        const std::vector<float4>* broodShape = nullptr; // AntMotion::BroodShape (gezeichnete Lage) oder leer
        const std::vector<int>* broodShapeKey = nullptr;
        NativeArray<float4> partA;       // je Teil (3 je Ameise): Anfang, Radius (0 = ungültig)
        NativeArray<float4> partB;       // je Teil: Ende
        NativeArray<int> start;          // mask+2
        NativeArray<int> items;          // 3n + Brut
        NativeArray<int> big;            // [0] = Anzahl, danach Teil-Nummern (3n + 1)
        NativeArray<float4> sortedMid;   // Hüllkugel je Eintrag in items-Reihenfolge: Mitte, Reichweite
        int partsOnly = 0;               // 1 = nur partA/partB neu (spätere Kollisions-Durchläufe)
        const std::vector<int>* only = nullptr; // mit partsOnly: nur diese Ameisen nachführen (alle anderen stehen still)
        NativeArray<float4> candAt;      // BodyCollideJob::candAt (lesen)
        NativeArray<int> cellMoved;      // mask+1: so viele Einträge der Zelle (sie stehen vorn) haben sich seit ihrer letzten Suche weit bewegt
        std::vector<int2>* order = nullptr; // Zwischenspeicher: Brut nach Zelle sortiert (Häufchen)

        void Execute();
        static int Key(float3 p, int mask) { return BodyHash::Key(int3(math::floor(p / CellSize)), mask); }
        /// Lage eines liegenden Brutstücks (Boden der Zelle; Häufchen-Spirale je Zelle, k = Nummer in der Zelle in
        /// Index-Reihenfolge, Abstand nach Stadium, höchstens 3 Lagen). Die Darstellung ruft dieselbe Funktion.
        static float3 BroodPos(const GridInfo& g, int3 cell, int k, byte stage);
        /// Halbe Breite eines Brutstücks (cm).
        static float BroodRadius(const Brood& br, float larvaSeconds);
    };

    /// Körper im Gedränge setzen sich träge: Haften am Boden und Wegschieben im Gedränge ziehen sonst in jedem Bild
    /// abwechselnd, und das Tier springt bis zu 1 mm hin und her (Ruhehaufen bei der Königin).
    struct ANTSIM_API BodySettleJob
    {
        static constexpr float Rate = 5.0f;  // 1/s: so schnell folgt ein stehender Körper (Annahme, Zeitkonstante 0,2 s)
        static constexpr float RateMoving = 12.0f; // 1/s: seitlich, hoch und zurück bei Laufenden im Gedränge (Annahme)
        static constexpr float Crowd = 0.5f; // cm: so nah ist die nächste Nachbarin (Kopf zu Kopf) im Gedränge
        static constexpr float Jump = 0.3f;  // cm: weiter weg = neu aufgestellt, nicht dämpfen
        static constexpr float Near = 0.01f; // cm: so wenig verschoben steckt nichts neu im Sand, nicht nachsehen (teuer)
        float dt = 0;
        float4 focus;                // wie BodyCollideJob: weiter weg schiebt niemand, also nichts zu dämpfen
        SoilField field;
        NativeArray<Ant> ants;       // [ReadOnly]
        NativeArray<AntGait> gait;   // [ReadOnly]
        NativeArray<AntBody> prev;   // [ReadOnly] fertiges letztes Bild
        NativeArray<AntBody> bodies;
        const byte* unseen = nullptr; // AntMotion::Unseen (nullptr = alle sichtbar)

        void Execute(int i);
    };

    struct AntTask; // antsim/TaskAlloc.h

    /// Zufall für die Darstellung: folgt nur aus Nummer und Zeit, gleiche Zeit = gleiche Lage.
    struct ANTSIM_API AntLife
    {
        static float Hash01(uint a, uint b);
        /// Weicher Zufall −1..1, etwa ein Richtungswechsel je Einheit von t.
        static float Drift(float t, uint key);
        /// Wie lebhaft Ameise i gerade ist (~0,4 bis 1,8, im Mittel 1).
        static float Vigor(int i, float time);
    };

    /// Letzter Schritt: legt die feine Eigenbewegung auf die fertige Körperlage (AntLife.cpp). BodyStepJob nimmt sie im
    /// nächsten Bild zuerst wieder weg, Laufen und Kollision rechnen also ohne sie.
    struct ANTSIM_API BodyLifeJob
    {
        float4 focus;                // w > 0: weiter weg von der Kamera sieht man das Schwanken (0,05 mm) nicht
        float dt = 0;
        float time = 0;
        NativeArray<Ant> ants;       // [ReadOnly]
        NativeArray<AntTask> tasks;  // [ReadOnly] schläft sie?
        NativeArray<AntBody> bodies;
        void Execute(int i);
        static void Remove(AntBody& b);
    };

    /// Ein Durchlauf Körper-Kollision (Jacobi: alle lesen src, jede schreibt nur sich nach dst), wie bei
    /// Verlet-/Positions-Physik: Überlappungen mit Nachbarinnen werden je zur Hälfte aufgelöst, Brut und Sand/Glas
    /// ganz (Ameisen steigen über Brut). Danach Abstände Kopf–Brust–Hinterleib wiederherstellen. Im letzten Durchlauf
    /// zum Schluss nochmals Sand/Glas, damit nie etwas im Boden steckt.
    struct ANTSIM_API BodyCollideJob
    {
        static constexpr int CandMax = 40;          // gemerkte Nachbarformen je Teil
        static constexpr float CandMargin = 0.05f;  // Rand (cm), um den sich Teile zwischen den Durchläufen bewegen dürfen
        int mask = 0;
        float4 focus;       // w > 0: nur Ameisen höchstens w cm um xyz rechnen (die anderen bleiben Hindernisse)
        int collect = 1;    // 1 = Nachbarn im Raster suchen, wo das Teil sich bewegt hat (1. Durchlauf), 0 = gemerkte nehmen
        int last = 0;
        float soft = 0.5f;
        float stackLayer = 0.2f;       // so hoch über dem Boden (cm) dürfen sie liegen: zwei Hinterleiber dick (je 1 mm), sonst stecken sie ineinander (Annahme)
        SoilField field;
        NativeArray<Ant> ants;
        NativeArray<AntFood> food;
        NativeArray<AntBody> src;
        NativeArray<float4> broodSphere;
        NativeArray<float4> partA, partB;
        NativeArray<int> start;
        NativeArray<int> items;
        NativeArray<int> big;
        NativeArray<float4> sortedMid;
        NativeArray<byte> activeIn;  // leer = alle; sonst nur, wer im letzten Durchlauf etwas berührt hat
        NativeArray<byte> activeOut; // 1 = hat in diesem Durchlauf etwas berührt
        NativeArray<int> cand;       // je Teil CandMax Nachbarformen
        NativeArray<int> candCount;  // je Teil
        NativeArray<int> cellMoved;  // siehe PartHashJob
        NativeArray<float4> candAt;  // je Teil: Mitte, als die Liste gesucht wurde (w = 1 gültig); bleibt über Bilder
        NativeArray<AntBody> dst;
        const byte* unseen = nullptr; // AntMotion::Unseen (nullptr = alle sichtbar)

        const int* mate = nullptr;     // Partnerin beim Antippen auf der Straße (Encounters::Mate, -1 = keine)
        void Execute(int i);
        /// Verschiebung, die das Teil ganz aus Sand/Glas holt (0 = steckt nicht drin); n = Boden-Normale an der Mitte.
        float3 SoilPush(const BodyPart& p, float3& n) const;
        /// Kein Körperteil steckt in der Flüssigkeit einer Schale.
        static void StayDry(AntBody& b, const SoilSdf* sdf);
    };

    /// Verwaltet Gang (Sim-Tick) und Körper (Frame) aller Ameisen.
    class ANTSIM_API AntMotion
    {
    public:
        /// Einstellungen (gehören dem Aufrufer; bei nullptr in Init eigene Standardwerte). nullptr vor Init.
        MotionSettings* Settings = nullptr;
        NativeArray<AntGait> Gait;
        /// Tempo-Faktor je Ameise für AntDecideJob (0 = steht, 1 = normal).
        NativeArray<float> Speed;
        /// Alle Ameisen je 4-mm-Zelle, auch ruhende (für Begegnungen; AntSystem::Crowd zählt nur Grabende und Tragende).
        NativeArray<int> Nearby, NearbyTouched;
        /// Verkehr: Ameisen je 2-mm-Feld (Traffic.h), einmal je Tick nach dem Gang gezählt. AntDecideJob liest es.
        AntSim::TrafficGrid TrafficGrid{};
        NativeArray<byte> Traffic;
        NativeArray<int> trafficAt;
        /// Begegnungen auf der Straße (Encounter.h).
        Encounters Taps;
        /// Gegenverkehr: zuletzt gezählte Ameise je Feld und Laufrichtung je Ameise (Traffic.h, TrafficFlow).
        NativeArray<int> trafficSeen;
        int trafficNow = 0;
        TrafficFlow Flow() const;
        void DisposeTraffic();
        /// Zählfelder für Gedränge und Verkehr passend zum Raster anlegen. true = das Gedränge-Feld ist neu.
        bool PrepareCounts(const AntSystem* colony, const SoilSystem* soil);
        TrafficParams TrafficP() const;
        NativeArray<AntBody> Bodies; // [nicht speichern]
        /// Gezeichnete Lage der liegenden Brut für die Körper-Kollision: PartHashJob::BroodBalls Kugeln je Stück (Mitte, Radius; 0 = keine), dazu
        /// Zellnummer * 4 + Stadium. Setzt die Darstellung nach jedem Bild; passt der Schlüssel nicht (umgelagert, ohne
        /// Darstellung), gilt PartHashJob::BroodPos mit einer Kugel. Nur fürs Zeichnen der Körper, kein Einfluss auf den Takt.
        std::vector<float4> BroodShape; // [nicht speichern]
        std::vector<int> BroodShapeKey; // [nicht speichern]
        /// Ernährung, Futter-Teilen und gegenseitiges Putzen (deterministisch im Tick).
        Nutrition Food;
        /// Schrittweite des letzten Körper-Frames (s).
        float LastDt = 0; // [nicht speichern]
        /// Abstandsfeld der sichtbaren Sand-Oberfläche (für Körper, Füße, Fühler).
        SoilSdf Sdf; // [nicht speichern]
        /// Kollision nur nahe der Kamera rechnen (weit weg sieht man 0,3 mm Überlappung nicht): Mitte (Sim-Koordinaten,
        /// cm) und Radius; Radius 0 = alle Ameisen. Weiter weg wird nur noch aus Sand/Glas geholt. Der Aufrufer setzt beides vor ScheduleBodies, z. B. jedes Bild.
        float3 CollideFocus; // [nicht speichern]
        float CollideRadius = 0; // [nicht speichern]
        /// Bis zu diesem Abstand vom Fokus rechnet die Kollision NearIterations statt collideIterations Durchläufe (setzt FocusNearest, 0 = nie)
        float NearRadius = 0; // [nicht speichern]
        static constexpr int NearCount = 250; // so viele Tiere bekommen so viele Durchläufe je Bild (je Zeile nur eine Konstante, siehe Tools/UeSyntaxCheck)
        static constexpr int NearIterations = 9;
        static constexpr float NearReach = 8.0f; // weiter weg sieht man nicht, ob Leiber ineinander stecken (cm)
        /// Setzt CollideFocus und CollideRadius so, dass die `count` Ameisen, die `camera` am nächsten sind, darin liegen (mindestens
        /// `least` cm). Ein fester Umkreis reichte nicht: Das Nest liegt mitten in der Erde, oft weiter als 8 cm von der Kamera.
        /// Der Umkreis wächst sofort und schrumpft langsam, sonst wechseln Tiere am Rand ständig zwischen getrennt und nicht getrennt.
        /// closed = die Erde ist zu (kein Nestlicht, Querschnitt, Röntgen, Kamera nicht im Nest): Wer unter der Erde sitzt und nicht an
        /// der Scheibe, den sieht niemand (Unseen). Er zählt nicht zu den nächsten und wird wie weit entfernte Tiere nur aus Sand und
        /// Glas geholt. Sonst kostet der Pulk unter dem Eingang (Licht an, 2000 Tiere) bald mehr als das ganze übrige Spiel.
        void FocusNearest(const AntSystem& colony, float3 camera, int count, float least, float seconds, bool closed = false);
        /// Je Ameise 1 = in geschlossener Erde, unsichtbar (siehe FocusNearest); leer = alle sichtbar.
        std::vector<byte> Unseen; // [nicht speichern]
        /// Zeitraffer: ein Kollisions-Durchlauf statt mehrerer. Zwischen zwei Bildern laufen die Tiere dann ohnehin zentimeterweit, ob
        /// sie sich dabei streifen, sieht niemand; die Zeit bekommt dafür die Kolonie. Der Aufrufer setzt es vor ScheduleBodies.
        bool Hurry = false; // [nicht speichern]
        /// false = alter Kasten-Abstand zu den Zellkanten statt der sichtbaren Oberfläche (nur zum Vergleich).
        bool UseSdf = true; // [nicht speichern]
        /// Körper und Beine richten sich an Teller, Schalen und Stängel nach der gezeichneten Form (false nur zum Vergleich).
        bool UseShapes = true; // [nicht speichern]

        AntMotion() = default;
        AntMotion(const AntMotion&) = delete;
        AntMotion& operator=(const AntMotion&) = delete;
        ~AntMotion() { Dispose(); }

        void Init(MotionSettings* s, int antCount, uint seed);
        /// Gang eines Ticks (vor den Ameisen-Jobs).
        void ScheduleTick(float dt, AntSystem* colony, SoilSystem* soil);
        /// Körper um dt simulierte Sekunden weiterbewegen (fürs Zeichnen, einmal je Frame). Erst nach den Sim-Jobs aufrufen.
        void ScheduleBodies(float dt, AntSystem* colony, SoilSystem* soil);

        float BodyTime() const { return bodyTime; }
        /// So lange läuft eine Anzeige-Uhr, dann beginnt sie neu (s). Endlos gezählt würde float nach Stunden zu grob: Die
        /// kleinen Bewegungen ruckten erst und blieben dann stehen.
        static constexpr double ShowClock = 16384.0;
        static float ShowTime(double& clock, float dt) { clock += (double)dt; if (clock >= ShowClock) clock -= ShowClock; return (float)clock; }

        void Dispose();
        /// Einstellungen neu einlesen, ohne Neustart (Werte, die nur Größen festlegen, wirken erst bei Init).
        void RefreshParams();

    private:
        friend struct SaveAccess; // Spielstand (SaveGame.cpp)
        friend class AntRigSystem; // liest das Raster der Brut für Beine und Fühler
        std::shared_ptr<MotionSettings> ownSettings; // C#: new MotionSettings(), wenn s == null
        /// Trinkplätze an den Zuckerschalen: verteilt die Trinkenden so am Rand, dass jede Platz für Kopf und Körper hat.
        /// Ohne das drängen sich alle auf der Seite, von der sie kommen, und steigen übereinander.
        void AssignRim(const AntSystem* colony);
        static constexpr float RimWidth = 0.115f; // Platz je Trinkende am Rand des Tropfens (cm), ausprobiert mit 1000 Ameisen
        NativeArray<float4> rimSlot; // [nicht speichern]
        std::vector<int> rimUsed; // [nicht speichern]
        NativeArray<AntBody> bodiesPrev; // [nicht speichern]
        NativeArray<int> hashStart, hashItems; // [nicht speichern]
        int hashMask = 0; // [nicht speichern]
        NativeArray<AntBody> bodiesTmp; // [nicht speichern]
        std::vector<int> nearAnts;      // [nicht speichern] Tiere mit zusätzlichen Kollisions-Durchläufen (NearRadius)
        NativeArray<float4> broodSphere, partA, partB; // [nicht speichern]
        NativeArray<int> partStart, partItems, partBig, partCand, partCandCount; // [nicht speichern]
        NativeArray<float4> partCandAt; // [nicht speichern]
        NativeArray<int> partCellMoved; // [nicht speichern]
        NativeArray<float4> partSorted; // [nicht speichern]
        NativeArray<byte> partActiveA, partActiveB; // [nicht speichern]
        int partMask = 0; // [nicht speichern]
        std::vector<int2> broodOrder; // [nicht speichern]
        MotionParams mp;
        float bodyTime = 0; // [nicht speichern] bodyClock, alle ShowClock Sekunden wieder von vorn
        double bodyClock = 0; // [nicht speichern]
        uint bodyStep = 0;  // [nicht speichern]
        uint seed = 0;
    };
}
