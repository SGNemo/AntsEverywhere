// Aussehen des Sandes – ohne Engine, damit es auch headless testbar ist.
// Gegenstück zu Assets/AntSim/Runtime/SandVisuals.cs (Namen 1:1, bitgleich).
//
// Die Simulation rechnet weiter mit 1-mm-Zellen (ein Krümel ≈ eine Zelle). Echte Sandkörner sind
// aber 0,1–0,3 mm groß, und ein Krümel, den eine Lasius niger trägt (≈ 0,24 mm³), besteht aus
// vielen solchen Körnern. Das zeigen wir nur optisch:
//  - Texture: kachelbare Textur mit einzelnen Körnern (Quarz hell, Feldspat rötlich,
//    dunkle Minerale, Eisenflecken), kleinen Poren dazwischen und leichter Schattierung.
//  - Crumb: ein Krümel aus vielen kleinen, unregelmäßigen Körnern (statt Würfel).
#pragma once
#include "antsim/Api.h"
#include <vector>
#include "antsim/umath.h"

namespace AntSim
{
    struct ANTSIM_API SandVisuals
    {
        /// Wie viele Millimeter eine Textur-Kachel abdeckt (passt zu textureTile = 1,5 cm).
        static constexpr float TileMm = 15.0f;

        /// RGBA-Pixel (Zeile für Zeile, unten beginnend wie bei Unity) einer kachelbaren Sandtextur.
        /// Mittlere Helligkeit ≈ 0,62, damit die Bodenfarben der Materialien gleich bleiben.
        static std::vector<byte> Texture(int size = 512, int seed = 7, float meanGrainMm = 0.18f);

        /// Ein Krümel-Mesh (Durchmesser ≈ 1) aus vielen kleinen, unregelmäßigen Körnern.
        struct MeshData
        {
            std::vector<float> positions, normals, uvs; // je 3 / 3 / 2 Werte pro Ecke
            std::vector<int> triangles;
            int VertexCount() const { return (int)positions.size() / 3; }
        };

        /// Krümel aus grains Körnern. Ein echter Krümel (≈ 0,77 mm) besteht aus Körnern von 0,1–0,3 mm,
        /// also gut 15–25 Körnern; die Körner sind kantig gerundet.
        /// UVs sind so klein, dass die Sandtextur auf dem Krümel ungefähr maßstabsgetreu erscheint.
        static MeshData Crumb(int seed = 3, int grains = 20);

    private:
        /// Farbe eines Korns: meist Quarz (hell), dazu Feldspat, dunkle Minerale, Eisenflecken.
        static void Mineral(float pick, float var, float& r, float& g, float& b);
        static int Wrap(int v, int n) { return ((v % n) + n) % n; }
        static float Smooth(float a, float b, float x)
        {
            float t = math::clamp((x - a) / (b - a), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }
        static uint Hash(uint a, uint b)
        {
            uint h = (a * 0x27D4EB2Du) ^ ((b + 0x165667B1u) * 0x85EBCA6Bu);
            h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
            return h;
        }
        static float U(uint h, uint k) { return (float)(Hash(h, k) & 0xFFFFFFu) / 16777216.0f; }
    };
}
