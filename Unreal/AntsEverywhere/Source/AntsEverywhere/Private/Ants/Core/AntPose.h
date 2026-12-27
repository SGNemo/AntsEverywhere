// Lage aller Lebewesen in einem Bild: aus Simulation (SimWorld) und Gelenkpunkten (AntRigSystem) wird je Form
// (AntMeshKit::Part) eine Liste von Instanzen. Reines C++ ohne Unreal (geprüft in Tools/AntVisLab).
//
// Abstufung nach Entfernung zur Kamera:
//   nah    (Detail-Flag aus SelectDetail): Kopf, Brust, Stielchen, Hinterleib, 6 Beine (Oberschenkel + Schiene),
//          2 Fühler (Schaft + Geißel), 2 Mandibeln – alles aus den Gelenkpunkten der Bewegungsschicht
//   mittel (bis farDistance): ganze Ameise in einem Stück, wechselt zwischen zwei Dreifuß-Stellungen im Takt
//          des Gangs (sieht aus der Entfernung wie Laufen aus), steht sie, die Stand-Pose
//   fern   : sehr einfache Ameise
// Instanz-Daten (4 Zahlen fürs Material, Unreal: PerInstanceCustomData 0..3):
//   Ameisen: [0] Jungtier-Helligkeit 0..1 (frisch geschlüpft hell), [1] Kropf-Füllung 0..1, [2] Zufall 0..1,
//            [3] Art: 0 Arbeiterin, 1 Königin/Jungkönigin, 2 Männchen, 3 fremde Ameise
//   Brut:    [0] Füllung der Larve 0..1 (Darm) bzw. Zerfall, [1] Alter 0..1, [2] Zufall,
//            [3] Art: 1 Ei, 2 Larve, 3 Puppe, 4 Blattlaus, 5 Beutestück, 6 Kotfleck, 7 Schimmel, 8 Marienkäfer ([0] 1 = Deckflügel)
//   Honig:   [0] 0 = Honig/Zuckerwasser, 1 = Wasser
#pragma once

#include "AntMeshKit.h"
#include "antsim/SimTypes.h"
#include <unordered_map>
#include <vector>

namespace AntSim { class SimWorld; class AntRigSystem; struct AntBody; struct BeetleBody; }

namespace AntVis
{
    using AntSim::float3;
    using AntSim::float4;

    /// Eine Instanz in Simulations-Koordinaten (cm): Mesh-Achsen (x, y, z) → (side, up, fwd), dann * scale.
    struct Inst
    {
        float3 pos, fwd, up, scale;
        float4 data;
        uint64_t key = 0; // Besitzer << 16 | Teil-Nr.: gleiches Ding im nächsten Bild = gleicher Schlüssel (ohne Kollisionen)
    };

    /// Findet zu jeder Instanz ihren Platz im letzten Bild (gleicher Schlüssel). Die Reihenfolge ändert sich kaum,
    /// darum reicht fast immer der nächste Platz; nur wer dort nicht steht, wird in einer Tabelle gesucht.
    /// Kein TMap: der verteilt diese Schlüssel (Besitzer << 16) fast alle in dasselbe Fach und sucht dann alle durch.
    class SlotMemory
    {
    public:
        /// was[i] = Platz im letzten Bild oder -1. Merkt sich danach die neuen Schlüssel.
        void Match(const std::vector<Inst>& now, std::vector<int>& was);
        void Reset() { last.clear(); }
    private:
        std::vector<uint64_t> last;
        std::vector<int> table; // offene Adressierung, Platz + 1, 0 = leer
    };

    /// Ganze Ameisen in einem Stück (mittlere und ferne Form). Eine Läuferin wechselt mit jedem Schritt-Bild die Form,
    /// bei flottem Lauf fast jedes Bild. Wer nur je Form nachsieht, findet ihre alte Lage dann nicht: Unreal hält sie für
    /// neu und stehend, und die Kantenglättung löst sie halb durchsichtig auf (PC-Runde 22). Darum ein gemeinsames Gedächtnis.
    inline bool IsWholeAnt(Part p) { return ((int)p >= (int)Part::FarWalk0 && (int)p <= (int)Part::FarStand) || p == Part::Tiny; }

    struct PoseFrame;
    class WholeMemory
    {
    public:
        /// Einmal je Bild vor WasAt: sucht alle ganzen Ameisen im letzten Bild, egal in welcher Form.
        void Match(const PoseFrame& f);
        /// Laufende Nummer der Instanz i der Form p (0..Count()-1) und ihre Nummer im letzten Bild (-1 = neu).
        int Index(Part p, int i) const { return start[(int)p] + i; }
        int WasAt(Part p, int i) const { return was[(size_t)Index(p, i)]; }
        int Count() const { return (int)all.size(); }
    private:
        SlotMemory memory;
        std::vector<Inst> all;
        std::vector<int> was;
        int start[(int)Part::Count] = {};
    };

    struct PoseSettings
    {
        int avoidAnts = 800; // so viele Ameisen nah an der Kamera führen Beine und Fühler an Nachbarinnen vorbei (0 = keine)
        float callowAge = 600.0f;     // so lange (s) ist eine frisch geschlüpfte Arbeiterin noch hell
        float farDistance = 60.0f;    // ab hier (cm) die ganz einfache Ameise
        float sexualDetail = 6.0f;    // Geflügelte (ohne eigene Bewegungsschicht) bis hier (cm) mit Beinen in Ruhehaltung
        float larvaSeconds = 60.0f;   // Dauer des Larvenstadiums (Wachstum)
        float eggSeconds = 60.0f, pupaSeconds = 60.0f;
        bool queenParts = true;       // Königin mit eigenen Formen (größere Brust, großer Hinterleib)
        bool scanForm = true;         // Arbeiterin mit Kopf und Kiefern aus dem Mikro-CT-Scan (false = von Hand geformt wie vorher)
    };

    struct PoseFrame
    {
        std::vector<Inst> list[(int)Part::Count];
        int antsNear = 0, antsMid = 0, antsFar = 0, brood = 0, carrying = 0, corpses = 0, things = 0; // carrying = Ameisen mit Last (Krümel/Brut)
        /// Einpassung der Brut in die Kammer (Röntgen-Hülle), je Brutstück gemerkt und nur neu gerechnet, wenn es
        /// Zelle/Platz/Stadium/Größe wechselt oder nach ~1,5 s (Boden kann sich ändern). Bleibt über Clear() erhalten.
        struct BroodFit { int key = -1; float3 offset; float yaw = 0.0f, maxLen = 1e9f; int age = 0; };
        std::vector<BroodFit> broodFit;
        /// Brut-Häufchen: jedes Stück schiebt sich von den anderen weg, sinkt auf Boden oder Nachbarn und bleibt in der Kammer.
        /// Bleibt über Clear() erhalten. home = eingepasster Platz, pos = wo es liegt (Mitte), still = Bilder ohne Bewegung (ruhende
        /// Stücke kosten nichts), seen = in diesem Bild gezeichnet.
        struct BroodRest { bool init = false, seen = false; int stage = 0, still = 0, age = 0, cellKey = -1; float3 home, pos; float yaw = 0.0f, roll = 0.0f, len = 0.0f;   uint16_t open[6] = {}; float wallDeep = 0.0f; int openAge = 0; float3 openAt = float3(0, 0, 0); float openYaw = 0.0f; // freie Wand-Richtungen (Merker)
        };
        std::vector<BroodRest> broodRest;
        /// Kotflecken auf den sichtbaren Boden gelegt (Höhe und Neigung), gemerkt je Fleck. Bleibt über Clear() erhalten
        struct SpotFit { int key = -1, age = 0; bool ok = false; float3 pos, up; };
        std::vector<SpotFit> spotFit;
        /// Blattläuse: so weit ist jede vor Ameisen ausgewichen (Winkel um den Stängel, Höhe). Gemerkt, sonst springt sie jedes Bild neu
        struct AphidSlip { float ang = 0.0f, y = 0.0f; uint32_t seat = 0; };
        std::vector<AphidSlip> aphidSlip;
        const AntSim::SimWorld* world = nullptr; // nur während BuildFrame gesetzt: Fühler weichen Erdwänden aus
        bool broodFresh = true; // erstes Bild: gleich fertig zurechtrücken
        int broodWait = 0; // Bilder seit dem letzten Rücken (weit weg)
        unsigned broodLook = 0; // welches ruhende Stück als Nächstes gegen die Wand geprüft wird
        int broodMoving = 0; // so viele Stücke rücken gerade (Messung)
        int fitCount = 0; // neu gerechnete Einpassungen im letzten Bild (Messung)
        /// Einpassung des Königin-Hinterleibs, gemerkt solange sie still steht (sie bewegt sich selten)
        struct QueenFit { bool valid = false; unsigned id = 0; float3 thorax, fwd, dir, up; float k = 1.0f, shift = 0.0f; int age = 0;
            bool shown = false; float3 sDir, sUp; float sK = 1.0f, sShift = 0.0f; }; // s*: weich nachgeführte Lage (kein Springen zwischen Passformen)
        QueenFit queenFit;
        /// Liegende Larven und Kokons als Kugeln (Mitte, Radius), 4 je Stück; broodAt = Hüllkugel je Stück. Füße und Fühler
        /// naher Ameisen stehen darauf statt darin.
        std::vector<float4> broodBalls, broodAt;
        /// Körper der Ameisen nahe der Kamera als je AntBalls Kugeln (Hinterleib, Brust, Kopf): Beine und Fühler anderer Tiere gehen daran vorbei
        /// statt hindurch. antAt = Hüllkugel je Tier, antOf = Nummer, antGrid/antNext = Suchgitter
        static constexpr int AntBalls = 6;
        std::vector<float4> antBalls, antAt;
        std::vector<unsigned> antOf;
        std::vector<int> antGrid, antNext;
        float antRange = 0.0f; // bis zu diesem Abstand von der Kamera weichen Glieder den Nachbarinnen aus: höchstens die nächsten PoseSettings::avoidAnts Tiere
        std::vector<float> antDist;
        /// Versatz der Beine (je Knie, Knöchel, Fuß) und Fühler (Knick, Spitze) an Nachbarinnen vorbei: aim = zuletzt gerechnetes Ziel, at = weich
        /// nachgeführt und gezeichnet. Bleibt über Clear() erhalten
        struct LimbShift
        {
            static constexpr int Points = 6 * 3 + 2 * 2;
            float3 aim[Points], at[Points];
            unsigned seen = 0;
            LimbShift() { for (int k = 0; k < Points; k++) aim[k] = at[k] = float3(0, 0, 0); }
            void Aim0() { for (float3& v : aim) v = float3(0, 0, 0); }
            void Apply(float3* p, int n, int from, float t) { for (int k = 1; k < n; k++) { float3& v = at[from + k - 1]; v = v + (aim[from + k - 1] - v) * t; p[k] = p[k] + v; } }
            bool Idle() const { for (int k = 0; k < Points; k++) if (AntSim::math::lengthsq(aim[k]) + AntSim::math::lengthsq(at[k]) > 1e-8f) return false; return true; }
        };
        std::unordered_map<uint32_t, LimbShift> limbShift;
        float limbMs = 0.0f; // so lange hat AP_SolveLimbs zuletzt gerechnet (nur Messung)
        /// Haltungen aus der Simulation, die nach dem Zeichnen gegen die Nachbarinnen gerechnet werden (auf allen Kernen)
        struct LimbWork { LimbShift* shift = nullptr; float3 thorax; float scale = 1.0f; unsigned id = 0; float3 leg[6][4], feeler[2][3]; };
        std::vector<LimbWork> limbWork;
        unsigned limbFrame = 0; // zählt die Bilder
        float limbNear[3] = {}; // Abstände der 40., 120. und 300. Ameise zur Kamera: nähere rechnen öfter neu
        std::vector<int> broodOf; // Nummer des Brutstücks dazu
        /// Uhr der kleinen Eigenbewegungen (Atmen, Kiefer, Larven) in echten Sekunden, der Aufrufer zählt sie weiter. 0 = still
        float time = 0.0f, dt = 0.0f;
        double clock = 0.0; // dahinter: beginnt nach 4,5 Stunden neu, sonst würde time in langen Sitzungen zu grob
        std::unordered_map<uint32_t, float> jaw; // Kieferöffnung je naher Ameise, weich nachgeführt. Bleibt über Clear() erhalten
        std::unordered_map<uint32_t, float> nod; // Neigung des Kopfs je naher Ameise, weich nachgeführt
        std::unordered_map<uint32_t, float> shake; // Stärke des Körperzitterns 0..1 je Ameise, weich an und aus
        void Tick(float seconds) { dt = seconds; clock += (double)seconds; if (clock >= 16384.0) clock -= 16384.0; time = (float)clock; if (jaw.size() > 4096) jaw.clear(); if (nod.size() > 4096) nod.clear(); if (shake.size() > 4096) shake.clear(); }
        /// Besitzer der folgenden Teile (für Inst::key, Bewegungsvektoren in Unreal)
        uint32_t owner = 0, ownerSub = 0;
        void Own(uint32_t o) { owner = o; ownerSub = 0; }
        void Clear();
        int Total() const;
    };

    /// Welche Ameisen bekommen Beine und Fühler: die nächsten an der Kamera, höchstens maxDetailed, nur bis
    /// maxDistance (wie RigDetailJob im Unity-Prototyp). Schreibt rig.Detail (rig.Ensure vorher aufrufen).
    void SelectDetail(const AntSim::SimWorld& w, AntSim::AntRigSystem& rig, float3 cameraSim, float maxDistance, int maxDetailed);

    /// Liegt p (Sim-Koordinaten) hinter der sichtbaren Röntgen-Hülle (Kammerwand)? Für Prüfungen in AntVisLab.
    bool XRayHullSolid(const AntSim::SimWorld& w, float3 p);

    /// Alle Lebewesen eines Bildes. rig muss für die Detail-Ameisen schon gerechnet sein (rig.Schedule).
    void BuildFrame(PoseFrame& out, const AntSim::SimWorld& w, const AntSim::AntRigSystem& rig, const AntSim::CutInfo& cut,
                    float3 cameraSim, const PoseSettings& ps);

    /// Gezeichnete Lage der Brut an die Körper-Kollision geben (AntMotion::BroodShape), nach BuildFrame aufrufen: Ameisen
    /// stoßen dann dort an, wo die Brut zu sehen ist.
    /// Unreal zeichnet Durchsichtiges erst nach der Tiefenunschärfe, Flügel blieben also vor verschwommenem Hintergrund scharf: sie
    /// verblassen dort. focusCm = Schärfeabstand, blurFar = Unschärfe eines unendlich fernen Punkts (Anteil der Bildbreite)
    void FadeWings(PoseFrame& frame, float3 cam, float focusCm, float blurFar);

    void ShareBrood(const PoseFrame& f, AntSim::SimWorld& w);

    /// Kamera mitten im Gedränge: Körperteile und Brut weglassen, in denen sie gerade steckt, sonst sähe man sie von innen.
    /// own = Ameise, auf der die Kamera sitzt (bleibt ganz), sonst -1. Nach ShareBrood aufrufen.
    /// Dazu ganze Ameisen, die ihr das Bild versperren; aus eigener Sicht (back = 0) auch die eigenen Beine, die Fühler bleiben.
    /// look = worauf die Kamera schaut, wenn sie hinter der Ameise sitzt (deren Kopf).
    void ClearView(PoseFrame& frame, float3 cam, int own, float back = 0.0f, float3 look = float3(0, 0, 0), float3 chest = float3(0, 0, 0), float3 tail = float3(0, 0, 0));

    /// Foto von einer Ameise (own): was zwischen Kamera und look steht, verschwindet, Ameisen immer ganz. radius = freier Kreis
    /// um look (cm), zur Kamera hin schmaler. Nur für Prüfbilder, im Spiel bleibt das Gedränge, wie es ist.
    void ClearSight(PoseFrame& frame, float3 cam, int own, float3 look, float radius);

    /// Eine Ameise in den Frame legen (auch für Testbilder ohne Simulation). joints = 24 Gelenkpunkte oder nullptr
    /// (dann mittlere/ferne Form je nach dist). state wie AntState, gaitMode wie GaitMode.
    struct AntLook
    {
        const AntSim::AntBody* body = nullptr;
        const float3* joints = nullptr;
        unsigned char state = 0, gaitMode = 0;
        float age = 1e9f;
        float dist = 0.0f;
        unsigned id = 0;
        unsigned colony = 0;        // Königin: Startwert der Kolonie. Daraus folgt ihr Aussehen (Farbe, Ränder, Beine, Glanz, Umfang); 0 = aus id
        bool carryGrain = false;
        float grainSize = 0.09f;    // Kantenlänge des Krümels (cm)
        int carryBroodStage = 0;    // 1..3: trägt dieses Stück Brut zwischen den Mandibeln
        float carryBroodAge = 0.0f; // 0..1
        float carryCorpseSize = 0.0f; // > 0: trägt eine tote Nestgenossin (deren Größe)
        float carryPreySize = 0.0f; // > 0: trägt ein Beutestück (Länge in cm, Fruchtfliege ~0,25)
        float carryPreyDecay = 0.0f; // 0 frisch .. 1 zerkaut (Abfall zum Haufen)
        bool carryWaste = false;    // trägt einen Abfall-/Kotkrümel aus dem Nest
        bool drinkWater = false;    // trinkt Wasser: Tropfen an den Mundteilen
        bool asleep = false;        // schläft (TaskState.asleep): Fühler angelegt, Beine ruhig, keine Erregung
        unsigned char sex = 0;      // 0 Arbeiterin, 1 Jungkönigin (geflügelt, Königinnen-Formen), 2 Männchen (geflügelt)
        bool winged = false;        // Flügel noch dran (Geschlechtstiere vor dem Hochzeitsflug)
        bool foreign = false;       // Ameise einer fremden Kolonie (leicht anders getönt)
        bool shaking = false;       // zittert mit dem ganzen Körper auf der Stelle (Pilzsporen bemerkt, Alarm::Shake)
        float alarm = 0.0f;         // 0..1 Erregung: Mandibeln auf, Hinterleib nach vorne unten gekrümmt
        const AntSim::SimWorld* world = nullptr; // gesetzt: Hinterleib der Königin in freie Zellen einpassen
    };
    void AddAnt(PoseFrame& out, const AntLook& a, const PoseSettings& ps);

    /// Ein Stück Brut, liegend an pos (Boden darunter), mit Drehung um die Hochachse yaw.
    void AddBrood(PoseFrame& out, int stage, float3 floorPos, float yaw, float ageFrac, float food, unsigned id, float roll, float sizeMul = 1.0f,
                  float maxLen = 1e9f);
    /// Tote Ameise (eingekrümmte Beine) mit Mitte center, Achse fwd, Rückenrichtung up.
    void AddCorpse(PoseFrame& out, float3 center, float3 fwd, float3 up, float size, unsigned id);
    /// Honigtropfen aus Volumen (µl = mm³) an floorPos (water = klarer Wassertropfen).
    void AddHoney(PoseFrame& out, float3 floorPos, float volumeMm3, bool water = false);
    /// Blattlaus (Aphis fabae, Länge size ~0,2 cm) auf dem Boden/Blatt bei floorPos; honeydew 0..1 = Tropfen an der Cauda.
    void AddAphid(PoseFrame& out, float3 floorPos, float3 fwd, float3 up, float size, unsigned id, float honeydew);
    /// Beutestück (Fruchtfliege ohne Flügel) mit Mitte center; decay 0 frisch .. 1 zerkaut/alt.
    void AddPrey(PoseFrame& out, float3 center, float3 fwd, float3 up, float size, unsigned id, float decay);
    /// Ein Futterinsekt (Habitat::PreyItems/Insects): lebend mit Beinen und Flügeln oder tot (InsectPose.cpp).
    struct InsectLook
    {
        int kind = 0;               // PreyKind
        unsigned char state = 0;    // PreyState
        float3 feet, fwd, up;       // Punkt am Boden unter der Mitte (cm)
        float walked = 0.0f, speed = 0.0f; // cm, cm/s
        float dead = 0.0f;          // 0..1 umgefallen
        float vigor = 1.0f;         // Kraft: 1 frisch, 0 fast überwältigt
        float left = 1.0f;          // so viel ist noch da
        float time = 0.0f;          // s Anzeigezeit
        unsigned id = 0;
        const float3* spine = nullptr; // Mehlwurm: InsectBody::spine (Bodenpunkte vom Kopf nach hinten)
    };
    void AddInsect(PoseFrame& out, const InsectLook& a);
    float InsectLength(int kind);   // cm
    /// Marienkäfer auf dem Stängel (Halbmesser stem, cm) oder im Flug.
    void AddBeetle(PoseFrame& out, const AntSim::BeetleBody& b, float time, float stem);
    /// Kotfleck (Toilettenecke) auf dem Boden, Radius radius (cm), age 0 frisch .. 1 alt/trocken.
    void AddFeces(PoseFrame& out, float3 floorPos, float3 up, float radius, unsigned id, float age);
    /// Schimmelrasen auf dem Boden (Abfallhaufen), Radius radius (cm), amount 0..1 Höhe der Hyphen, age 0..1 grünlich.
    void AddMold(PoseFrame& out, float3 floorPos, float3 up, float radius, float amount, unsigned id, float age);
    /// Flügelpaar der Geschlechtstiere auf dem Rücken: Gelenk hinge, Körperachse fwd (zum Kopf), length = Vorderflügel.
    void AddWings(PoseFrame& out, float3 hinge, float3 fwd, float3 up, float length, float spread);

    static constexpr float AP_HeadDown = 0.44f; // Neigung des Kopfs in Ruhe und beim Laufen (rund 25°)
    static constexpr float AP_NeckArm = 0.016f; // Drehpunkt hinter der Kopfmitte, cm bei Größe 1

    /// Ruhelage der 24 Gelenkpunkte (Beine stehend/laufend, Fühler nach vorne) für eine Ameise mit Brust im
    /// Ursprung, Blick +z, Größe s. pose 0/1 Dreifuß, 2 stehend, 3 tot (Beine eingekrümmt) (Testbilder); 10..17 = Laufbild 0..7 eines
    /// Dreifuß-Schritts (Schwingphase 45 %, Fuß hebt im Bogen, Fühler pendeln gegengleich) für die mittlere Form.
    void RestJoints(int pose, float s, float3* joints24);
}
