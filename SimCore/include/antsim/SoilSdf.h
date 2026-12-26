// Abstandsfeld des Bodens passend zur SICHTBAREN Sand-Oberfläche (nur für Körper und Beine, nicht für die Simulation).
//
// Die Sand-Oberfläche wird mit Surface Nets aus einer weichgezeichneten Dichte gezeichnet (SurfaceNetsJob::Density:
// fest = 0,5 + 0,5·blur, Luft = 0,5·blur, blur = 3×3×3-Mittel mit Gewichten 1 / ½ / ¼ / ⅛). Die Fläche liegt bei
// Dichte 0,5. Dieses Feld speichert genau diese Dichte je Zelle (als Byte) und liefert daraus den Abstand zur
// Fläche: d ≈ (0,5 − ρ) / |∇ρ| (trilinear). So stehen Ameisen und ihre Füße auf dem, was man sieht, statt auf den
// eckigen Zellen. Die Glasscheiben (Seiten und Boden) kommen als Ebenen dazu.
//
// Aktualisierung: Kopie der Zellen; je Bild wird reihum ein Achtel des Rasters blockweise verglichen (memcmp;
// höchstens 8 Bilder Verzug, die Sand-Oberfläche wird ohnehin nur alle paar Bilder neu vernetzt). Je Chunk wird nur der Kasten der geänderten Zellen mit 1 Zelle Rand neu berechnet (die Weichzeichnung ist
// trennbar: drei 1-D-Durchläufe).
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include <vector>

namespace AntSim
{
    class SoilSystem;

    /// Fester Gegenstand, wie ihn die Umgebung zeichnet: stehender Zylinder oder Ring (inner > 0), alles in Zellen.
    struct ANTSIM_API SolidShape
    {
        float2 center;              // x, z der Achse
        float inner = 0.0f, outer = 0.0f;
        float bottom = 0.0f, top = 0.0f;
        float skirt = 0.0f;         // > 0: außen fällt der Naturstein über diese Breite rund auf Bodenhöhe ab (eine Zelle tiefer)

        /// Abstand (Zellen) von u (Zellen ab Rasterecke), innen negativ. Kanten leicht gerundet, damit normal nicht springt.
        float Distance(float3 u, float3& normal) const;
    private:
        float Ring(float3 u, float3& normal) const;
    };

    /// Abstandsfeld einer Deko-Form, erzeugt von Tools/Deko/backen.py: Punkte im 1-mm-Raster um die Mitte, 1/40 Zelle je Einheit.
    struct DecoField { const signed char* dist; int x0, y0, z0, nx, ny, nz; };

    /// Aufgestelltes Deko-Teil. Die Zellen darunter sind grob; die Körper stellen sich auf die sichtbare Form.
    struct ANTSIM_API DecoBody
    {
        const DecoField* field = nullptr;
        float3 center;              // Zellen ab Rasterecke; y = Bodenhöhe
        float2 slope;               // Neigung des Bodens darunter (Zellen Höhe je Zelle)

        /// Abstand (Zellen), innen negativ; false = zu weit weg.
        bool Distance(float3 u, float& d, float3& normal) const;
    };

    /// Kieskorn oder Erdkrümel, nur Bild (Deko/DekoLayout): gedrehtes Ellipsoid, das auf dem Boden liegt.
    struct ANTSIM_API GroundGrain
    {
        float3 center, up;          // cm; Achse der kurzen Seite
        float half = 0, flat = 0;   // halbe Breite quer zu up, halbe Höhe längs up (cm)
        int column = 0;             // Säule, deren Höhe es folgt
        float ground = 0;           // Bodenhöhe (cm) dieser Säule beim Aufstellen
        float bury = 0;             // steigt der Boden um mehr (cm), ist es verschüttet
    };

    /// Oberseite aller Körner als Höhenkarte (halbes Zellmaß): Ameisen klettern darüber statt hindurch.
    struct ANTSIM_API GrainMap
    {
        static constexpr int Tile = 16;                     // Säulen je Kachel
        void Set(const std::vector<GroundGrain>& list, const SoilSystem& soil);
        /// Kacheln, deren Boden sich geändert hat, neu rechnen (je Aufruf wenige Kacheln).
        void Update(const SoilSystem& soil);
        bool Empty() const { return grains.empty(); }
        /// Abstand (Zellen) von u (Zellen ab Rasterecke); body = geglättet, für den Rumpf. false = hier liegt nichts.
        bool Distance(float3 u, bool body, float& d, float3& normal) const;

    private:
        void Build(const SoilSystem& soil, int tile);
        std::vector<GroundGrain> grains;
        std::vector<std::vector<int>> at;                   // Körner je Kachel (mit Rand)
        std::vector<int> ground;                            // Bodenhöhe je Säule beim letzten Rechnen
        std::vector<float> top, soft;                       // Höhe (Zellen) für Füße und für den Rumpf
        int3 size; int tx = 0, tz = 0, next = 0;
        std::vector<float> tmp;
    };

    struct ANTSIM_API SoilSdf
    {
        GridInfo grid;
        NativeArray<byte> dens;   // Dichte je Zelle × 255 (Zellmitte)
        NativeArray<byte> copy;   // Zellen beim letzten Abgleich
        int roundRobin = 0;
        /// Teller, Schalen und Stängel in ihrer gezeichneten Form: Die weichgezeichneten Zellen liegen am Rand bis zu
        /// 1 mm darunter, dort steckten die Ameisen sonst im Gegenstand. Setzt AntMotion aus Habitat.
        std::vector<SolidShape> shapes;
        /// Aus der Flüssigkeit einer Schale zurück an den Rand (nur waagerecht); margin = Abstand zum Tropfen (cm).
        /// Die Ameise soll am Rand stehen und trinken, nicht darin stecken.
        static constexpr float WetEdge = 1.04f;             // die gezeichnete Flüssigkeit reicht etwas in die Wand (AntHabitatComponent)
        float3 KeepDry(float3 p, float margin) const;
        /// Steht hier ein Tier so nah an einer Schale, dass etwas von ihm hineinreichen kann? (billig)
        bool NearDish(float3 p) const;
        /// Schub, der in den Tropfen führte, geht am Rand entlang weiter (sonst bleiben Nachbarinnen dort ineinander stecken).
        float3 AlongEdge(float3 p, float3 push, float margin) const;
        std::vector<DecoBody> decos;       // Steine, Rinde, Zweige (SetDecos)
        std::vector<byte> decoAt;          // je Säule: 1 + Nummer des Teils, 0 = keins
        int decoVersion = -1;
        GrainMap grainMap;                 // Kies und Krümel (AntMotion::Sdf.grainMap.Set, von der Deko gefüllt)
        void SetDecos(const std::vector<DecoBody>& list, int version);
        int updatedChunks = 0;    // im letzten Update neu berechnete Chunks (für Messungen)

        bool IsCreated() const { return dens.IsCreated(); }

        /// Feld anlegen und ganz berechnen.
        void Init(const SoilSystem& soil);
        /// Geänderte Chunks nachführen (einmal je Bild vor den Körpern).
        void Update(const SoilSystem& soil);
        void Dispose();

        /// Dichte (0..1) trilinear an p und ihr Gradient (je Zelle).
        float Density(float3 p, float3& grad) const;

        /// Abstand (cm) von p zur sichtbaren Oberfläche oder Glasscheibe; positiv in der Luft, negativ im Sand.
        /// normal zeigt in die Luft. Weit weg von allem: 2,5 Zellen und normal = oben.
        /// body: Kieskörner zählen geglättet (Rumpf), sonst genau (Füße, Fühler).
        float Distance(float3 p, float3& normal, bool body = false) const;

    private:
        void Recompute(const NativeArray<byte>& cells, int3 lo, int3 hi, std::vector<float>& tmpA, std::vector<float>& tmpB);
        std::vector<float> tmpA, tmpB;
        std::vector<int3> boxLo, boxHi;
    };
}
