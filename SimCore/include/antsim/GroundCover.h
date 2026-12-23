// Wo auf dem Startgelände Moos und Kies liegen (Anteil 0..1 von Breite und Tiefe). Moos und Kieskörner selbst sind nur
// Bild (Unreal: Deko/DekoLayout), aber Futtertiere meiden den Kies: die Körner sind so groß wie eine Fliege.
#pragma once
#include <cmath>
#include "antsim/umath.h"

namespace AntSim
{
    namespace GroundCover
    {
        /// Fleck in cm auf der Fläche 20 x 12: Mitte, Halbachsen.
        struct Blob { float x, z, rx, rz; };
        inline constexpr Blob MossBlobs[] = {
            { 3.6f, 9.9f, 2.4f, 1.3f }, { 6.6f, 9.0f, 1.5f, 1.7f }, { 5.6f, 6.2f, 1.7f, 0.9f }, { 2.0f, 6.9f, 1.2f, 1.2f },
            { 9.7f, 10.6f, 2.6f, 1.1f }, { 14.6f, 10.3f, 2.2f, 1.2f }, { 18.6f, 10.9f, 1.3f, 0.9f }, { 18.6f, 1.3f, 1.5f, 1.4f },
            { 0.9f, 2.6f, 0.9f, 1.8f }, { 13.9f, 0.6f, 1.6f, 0.6f }, { 10.9f, 8.6f, 1.0f, 0.8f }, { 19.3f, 6.5f, 0.6f, 1.3f } };
        inline constexpr Blob GravelBlobs[] = {
            { 15.8f, 6.4f, 2.4f, 1.1f }, { 13.0f, 7.7f, 1.7f, 0.8f }, { 18.0f, 5.0f, 1.4f, 1.3f }, { 12.6f, 5.2f, 1.1f, 0.8f },
            { 2.3f, 4.6f, 1.2f, 0.8f }, { 17.0f, 7.4f, 1.6f, 0.8f }, { 1.9f, 1.0f, 1.6f, 0.7f } };

        template <int N> float Field(const Blob (&b)[N], float fx, float fz, float seed)
        {
            const float x = fx * 20.0f, z = fz * 12.0f;
            float best = -1.0f;
            for (const Blob& q : b)
            {
                const float dx = (x - q.x) / q.rx, dz = (z - q.z) / q.rz;
                best = math::max(best, 1.0f - std::sqrt(dx * dx + dz * dz));
            }
            // ausgefranster Rand in zwei Größen
            best += 0.34f * noise::cnoise(float2(x * 0.75f + seed, z * 0.75f)) + 0.2f * noise::cnoise(float2(x * 2.3f, z * 2.3f + seed));
            return math::saturate(best * 3.2f + 0.45f);
        }

        inline float MossAt(float fx, float fz) { return Field(MossBlobs, fx, fz, 4.7f); }
        inline float GravelAt(float fx, float fz) { return Field(GravelBlobs, fx, fz, 19.3f) * (1.0f - MossAt(fx, fz)); }
    }
}
