// Formen aller Lebewesen im Terrarium (Lasius niger): Arbeiterin aus Einzelteilen, Königin, einfache Ameisen
// für die Ferne, Brut (Ei, Larve, Kokon), Honigtropfen und Krümel. Reines C++ ohne Unreal, damit die Formen in der
// Cloud gebaut und als Bild geprüft werden können (Tools/AntVisLab).
//
// Achsen wie die Simulation (Unity): x rechts, y oben, z vorne, Einheit cm. Vorderseiten der Dreiecke:
// Normale = cross(b - a, c - a) zeigt nach außen (wie Unity und Unreal nach SimSpace::ToUE).
//
// Ecken-Farbe (Maske fürs Material, nicht die echte Farbe):
//   R = Gelenkhaut zwischen den Hinterleibsplatten (wird bei vollem Kropf sichtbar) bzw. Darm der Larve /
//       Kotfleck (Mekonium) am Kokon
//   G = Auge (Facettenauge, Punktaugen der Königin)
//   B = Haar (Borsten)
//   A = Teil-Ton: 0 = Kopf/Brust/Hinterleib, 1 = Beine, Fühler, Mandibeln (etwas heller, rötlich braun)
//   Laus/Beute: G = Auge, A = Beine/Fühler; Flügel: R = Ader; Schimmel: B = Sporenköpfchen
#pragma once

#include "antsim/umath.h"
#include <cstdint>
#include <vector>

namespace AntVis
{
    using AntSim::float2;
    using AntSim::float3;
    using AntSim::float4;

    struct MeshData
    {
        std::vector<float3> pos, nrm;
        std::vector<float4> tan;   // xyz = Tangente (entlang u), w = Vorzeichen der Binormalen
        std::vector<float2> uv;
        std::vector<float4> col;   // Masken, siehe oben
        std::vector<uint32_t> idx; // je 3 = ein Dreieck

        int Vertices() const { return (int)pos.size(); }
        int Triangles() const { return (int)idx.size() / 3; }
        uint32_t Add(float3 p, float2 t, float4 c);
        void Tri(uint32_t a, uint32_t b, uint32_t c) { idx.push_back(a); idx.push_back(b); idx.push_back(c); }
        /// Hängt o an, gedreht/verschoben: lokale Achsen (x, y, z) von o werden zu (side, up, fwd), dann * scale, + at.
        void Append(const MeshData& o, float3 at, float3 fwd, float3 up, float3 scale);
        /// Glatte Normalen (Ecken an gleicher Stelle teilen sich die Normale) und Tangenten neu rechnen.
        void Finish();
        void Bounds(float3& lo, float3& hi) const;
    };

    /// Alle Formen. Die Reihenfolge ist zugleich die Reihenfolge der Instanz-Listen in AntPose.
    enum class Part : uint8_t
    {
        Head,           // Arbeiterin: Kopf mit Facettenaugen, Clypeus, Wangen; Ursprung = AntBody.head
        Mesosoma,       // Brust mit Hüften (Coxen) aller 6 Beine; Ursprung = AntBody.thorax
        Petiole,        // Stielchen-Schuppe (Formicinae: eine aufrechte Schuppe)
        Gaster,         // Hinterleib mit 5 Platten, Borstenreihen, Säureporus; Ursprung = AntBody.gaster
        Femur,          // Oberschenkel: Länge 1 entlang +z, Dicke 1
        Tibia,          // Schiene mit Sporn: Länge 1 entlang +z, Dicke 1 (Fuß = Tarsus, ganz unten)
        Scape,          // Fühlerschaft: Länge 1 entlang +z
        Funiculus,      // Geißel (11 Glieder, zur Spitze dicker): Länge 1 entlang +z
        MandibleL,      // Oberkiefer links: Länge 1 entlang +z (Zähne innen)
        MandibleR,
        QueenHead,      // Königin: Kopf mit 3 Punktaugen
        QueenMesosoma,  // Königin: große Brust mit Flügelmuskeln und Flügelstummeln
        QueenGaster,    // Königin: großer Hinterleib
        FarWalk0,       // ganze Ameise in einem Stück, laufend: 8 Bilder eines Dreifuß-Schritts (mittlere Entfernung,
        FarWalk1,       // Ursprung = Brust). Bild k = Schrittphase k/8 (siehe RestJoints, pose 10+k).
        FarWalk2, FarWalk3, FarWalk4, FarWalk5, FarWalk6, FarWalk7,
        FarStand,       // dito, stehend
        Corpse,         // tote Ameise: ganzes Modell, Beine eingekrümmt, Fühler eingeklappt
        Tiny,           // ganz einfache Ameise für große Entfernung
        Egg,            // Ei: 1 lang (z), 0,72 breit
        Larva,          // Larve, C-förmig gekrümmt, Länge ~1 (z)
        Cocoon,         // Puppe im Kokon (L. niger spinnt Kokons), Länge 1 (z), Kotfleck hinten (z < 0)
        Honey,          // Honigtropfen: Kugelkappe, Grundradius 1 (x, z), Höhe 1 (y)
        Grain,          // getragener Krümel (aus SandVisuals::Crumb), Größe ~1
        Aphid,          // Schwarze Bohnenlaus (Aphis fabae, ungeflügelt): birnenförmig, Länge 1 (z), Siphonen hinten
        Prey,           // Beute im Kiefer: tote Fruchtfliege, Beine angezogen, ohne Flügel, Länge 1 (z)
        Feces,          // Kotfleck in einer Kammerecke: flacher, unregelmäßiger Fleck, Radius 1 (x, z), Höhe ~0,08
        Mold,           // Schimmelrasen: Hyphen mit Sporenköpfchen auf Radius 1, Höhe ~0,6
        Wings,          // Flügelpaar einer Seite (Vorder- und Hinterflügel) für Geschlechtstiere: Länge 1 nach −z
        // Lebende Futterinsekten (InsectPose.cpp setzt sie zusammen), Körper Länge 1 (z), Kopf vorne
        FlyBody,        // Fruchtfliege: Kopf, Brust, Hinterleib, Borsten, Schwingkölbchen (ohne Beine und Flügel)
        FlyWing,        // ein Flügel mit Adern (Drosophila): Gelenk im Ursprung, Länge 1 nach −z, Vorderrand +x
        InsectFemur,    // Oberschenkel: Länge 1 entlang +z, Dicke 1, in der Mitte kräftiger
        InsectTibia,    // Schiene mit Fußgliedern: Länge 1 entlang +z, Dicke 1
        WormRing,       // ein Ring des Mehlwurms: Länge 1 (z), Radius 1
        WormHead,       // Kopf des Mehlwurms: Länge 1 nach +z, Radius 1
        WormTail,       // letzter Ring des Mehlwurms: läuft nach −z spitz zu, Länge 1, Radius 1 vorne
        CricketBody,    // kleine Grille (Nymphe) ohne Beine und Fühler
        Tarsus,         // Fuß der Ameise: 5 Glieder, Krallen, Haftlappen: Länge 1 entlang +z, Dicke 1 (Tibia = nur Schiene)
        BeetleBody,     // Marienkäfer (Siebenpunkt): Halsschild, Bauch, Hüften; Länge 1 (−0,5..0,5), Bauch auf y = 0. Material: Art 8
        BeetleHead,     // Kopf mit Augen, Fühlern und Tastern: Ursprung = Hals
        BeetleElytronL, // Deckflügel in Körper-Koordinaten (Punkte rechnet das Material aus der Lage)
        BeetleElytronR,
        HeadScan,       // Kopf der Arbeiterin nach dem Mikro-CT-Scan (Schalter ant.scan, PoseSettings::scanForm)
        MandibleScanL,  // ihre Kiefer aus demselben Scan: Ursprung = Gelenk, Maße des Scans / 0,037
        MandibleScanR,
        CricketThigh,   // Grille, Teile in wahrer Dicke bei Länge 1 (+z), gleichmäßig vergrößert (GrilleFormen.inl): Schenkel des Sprungbeins
        CricketShin,    // Schiene des Sprungbeins mit Dornen
        CricketFemur,   // Schenkel und Schiene der vorderen Beine
        CricketTibia,
        CricketFoot,    // Fuß: drei Glieder, zwei Krallen
        CricketFeeler,  // Fühler, lang und fadendünn
        Count
    };

    /// Knöchel zwischen Knie und Fußspitze: der Fuß liegt flacher am Boden als die Schiene (AntPose und ferne Form gleich).
    float3 AnkleOf(float3 knee, float3 foot, float3 up);

    const char* PartName(Part p);
    /// Baut eine Form. detail 0 = fein (nah), 1 = gröber.
    MeshData BuildPart(Part p, int detail = 0);
    /// Material-Gruppe einer Form: 0 = Ameise (Panzer), 1 = Brut und Organisches (Ei, Larve, Kokon, Laus, Beute, Kot,
    /// Schimmel; Art in Instanz-Daten [3]), 2 = Flüssigkeit (Honig/Wasser), 3 = Krümel (Sand), 4 = Flügel.
    int MaterialGroup(Part p);
}
