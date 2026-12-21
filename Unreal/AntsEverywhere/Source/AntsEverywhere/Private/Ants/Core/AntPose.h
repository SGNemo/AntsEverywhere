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
//   Ameisen: [0] Jungtier-Helligkeit 0..1 (frisch geschlüpft hell), [1] Kropf-Füllung 0..1, [2] Zufall 0..1, [3] Königin 0/1
//   Brut:    [0] Füllung der Larve 0..1 (Darm), [1] Alter im Stadium 0..1, [2] Zufall, [3] Stadium (1 Ei, 2 Larve, 3 Puppe)
#pragma once

#include "AntMeshKit.h"
#include "antsim/SimTypes.h"
#include <vector>

namespace AntSim { class SimWorld; class AntRigSystem; struct AntBody; }

namespace AntVis
{
    using AntSim::float3;
    using AntSim::float4;

    /// Eine Instanz in Simulations-Koordinaten (cm): Mesh-Achsen (x, y, z) → (side, up, fwd), dann * scale.
    struct Inst
    {
        float3 pos, fwd, up, scale;
        float4 data;
    };

    struct PoseSettings
    {
        float callowAge = 600.0f;     // so lange (s) ist eine frisch geschlüpfte Arbeiterin noch hell
        float farDistance = 60.0f;    // ab hier (cm) die ganz einfache Ameise
        float larvaSeconds = 60.0f;   // Dauer des Larvenstadiums (Wachstum)
        float eggSeconds = 60.0f, pupaSeconds = 60.0f;
        bool queenParts = true;       // Königin mit eigenen Formen (größere Brust, großer Hinterleib)
    };

    struct PoseFrame
    {
        std::vector<Inst> list[(int)Part::Count];
        int antsNear = 0, antsMid = 0, antsFar = 0, brood = 0, carrying = 0, corpses = 0; // carrying = Ameisen mit Last (Krümel/Brut)
        void Clear();
        int Total() const;
    };

    /// Welche Ameisen bekommen Beine und Fühler: die nächsten an der Kamera, höchstens maxDetailed, nur bis
    /// maxDistance (wie RigDetailJob im Unity-Prototyp). Schreibt rig.Detail (rig.Ensure vorher aufrufen).
    void SelectDetail(const AntSim::SimWorld& w, AntSim::AntRigSystem& rig, float3 cameraSim, float maxDistance, int maxDetailed);

    /// Alle Lebewesen eines Bildes. rig muss für die Detail-Ameisen schon gerechnet sein (rig.Schedule).
    void BuildFrame(PoseFrame& out, const AntSim::SimWorld& w, const AntSim::AntRigSystem& rig, const AntSim::CutInfo& cut,
                    float3 cameraSim, const PoseSettings& ps);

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
        bool carryGrain = false;
        float grainSize = 0.09f;    // Kantenlänge des Krümels (cm)
        int carryBroodStage = 0;    // 1..3: trägt dieses Stück Brut zwischen den Mandibeln
        float carryBroodAge = 0.0f; // 0..1
        float carryCorpseSize = 0.0f; // > 0: trägt eine tote Nestgenossin (deren Größe)
    };
    void AddAnt(PoseFrame& out, const AntLook& a, const PoseSettings& ps);

    /// Ein Stück Brut, liegend an pos (Boden darunter), mit Drehung um die Hochachse yaw.
    void AddBrood(PoseFrame& out, int stage, float3 floorPos, float yaw, float ageFrac, float food, unsigned id, float roll);
    /// Tote Ameise (eingekrümmte Beine) mit Mitte center, Achse fwd, Rückenrichtung up.
    void AddCorpse(PoseFrame& out, float3 center, float3 fwd, float3 up, float size, unsigned id);
    /// Honigtropfen aus Volumen (µl = mm³) an floorPos.
    void AddHoney(PoseFrame& out, float3 floorPos, float volumeMm3);

    /// Ruhelage der 24 Gelenkpunkte (Beine stehend/laufend, Fühler nach vorne) für eine Ameise mit Brust im
    /// Ursprung, Blick +z, Größe s. pose 0/1 Dreifuß, 2 stehend, 3 tot (Beine eingekrümmt) (Testbilder); 10..17 = Laufbild 0..7 eines
    /// Dreifuß-Schritts (Schwingphase 45 %, Fuß hebt im Bogen, Fühler pendeln gegengleich) für die mittlere Form.
    void RestJoints(int pose, float s, float3* joints24);
}
