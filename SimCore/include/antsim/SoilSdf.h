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

    struct ANTSIM_API SoilSdf
    {
        GridInfo grid;
        NativeArray<byte> dens;   // Dichte je Zelle × 255 (Zellmitte)
        NativeArray<byte> copy;   // Zellen beim letzten Abgleich
        int roundRobin = 0;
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
        float Distance(float3 p, float3& normal) const;

    private:
        void Recompute(const NativeArray<byte>& cells, int3 lo, int3 hi, std::vector<float>& tmpA, std::vector<float>& tmpB);
        std::vector<float> tmpA, tmpB;
        std::vector<int3> boxLo, boxHi;
    };
}
