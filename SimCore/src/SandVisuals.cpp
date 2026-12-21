// Gegenstück zu Assets/AntSim/Runtime/SandVisuals.cs (Namen 1:1, bitgleich). Beschreibung siehe SandVisuals.h.
// System.Math rechnet in double: Math.X(double) → std::X, Math.Round → std::nearbyint, Math.Max/Min/Clamp → math::.
#include "antsim/SandVisuals.h"
#include <cmath>

namespace AntSim
{
    std::vector<byte> SandVisuals::Texture(int size, int seed, float meanGrainMm)
    {
        float pxPerMm = size / TileMm;
        int cells = math::max(4, (int)std::nearbyint((double)(size / (meanGrainMm * pxPerMm))));
        float spacing = (float)size / cells;

        // Körner als gewichtetes Voronoi (Power-Diagramm): unterschiedlich große Körner.
        int n = cells * cells;
        std::vector<float> sx(n), sy(n), sr(n);
        std::vector<float> col(n * 3);
        for (int cy = 0; cy < cells; cy++)
        for (int cx = 0; cx < cells; cx++)
        {
            int i = cx + cy * cells;
            uint h = Hash((uint)i, (uint)seed);
            sx[i] = (cx + 0.15f + 0.7f * U(h, 1)) * spacing;
            sy[i] = (cy + 0.15f + 0.7f * U(h, 2)) * spacing;
            // Korngröße 0,1–0,3 mm (mehr kleine als große)
            float r = 0.55f + 1.0f * U(h, 3) * U(h, 4);
            sr[i] = r * spacing * 0.5f;
            Mineral(U(h, 5), U(h, 6), col[i * 3], col[i * 3 + 1], col[i * 3 + 2]);
        }

        std::vector<float> rgb(size * size * 3);
        double sum = 0;
        for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
        {
            float px = x + 0.5f, py = y + 0.5f;
            int gx = (int)(px / spacing), gy = (int)(py / spacing);
            float best = math::FLOAT_MAX, second = math::FLOAT_MAX;
            int bi = 0; float bdx = 0, bdy = 0;
            for (int oy = -2; oy <= 2; oy++)
            for (int ox = -2; ox <= 2; ox++)
            {
                int cx = gx + ox, cy = gy + oy;
                int wx = Wrap(cx, cells), wy = Wrap(cy, cells);
                int i = wx + wy * cells;
                float dx = px - (sx[i] + (cx - wx) * spacing);
                float dy = py - (sy[i] + (cy - wy) * spacing);
                float d = dx * dx + dy * dy - sr[i] * sr[i];
                if (d < best) { second = best; best = d; bi = i; bdx = dx; bdy = dy; }
                else if (d < second) second = d;
            }

            float r0 = sr[bi];
            // Abstand zur Korngrenze (in Pixeln, grob): klein = Spalt/Pore zwischen Körnern
            float edge = (second - best) / (4.0f * math::max(r0, 1.0f));
            float rr = math::min(1.0f, (bdx * bdx + bdy * bdy) / (r0 * r0 * 1.6f));
            // Kuppel-Schattierung: Licht von oben links
            float shade = 0.92f - 0.28f * (bdx * 0.6f - bdy * 0.6f) / (r0 * 1.3f) - 0.18f * rr;
            float gap = Smooth(0.15f, 1.3f, edge);
            shade *= 0.5f + 0.5f * gap;

            uint ph = Hash((uint)(x + y * size), (uint)seed ^ 0x9E3779B9u);
            float grainNoise = 1.0f + 0.08f * (U(ph, 1) - 0.5f);
            for (int c = 0; c < 3; c++)
            {
                float v = col[bi * 3 + c] * shade * grainNoise;
                rgb[(x + y * size) * 3 + c] = v;
                sum += v;
            }
        }

        float scale = (float)(0.62 * size * size * 3 / math::max(sum, 1e-6));
        std::vector<byte> bytes(size * size * 4);
        for (int p = 0; p < size * size; p++)
        {
            for (int c = 0; c < 3; c++)
                bytes[p * 4 + c] = (byte)std::nearbyint((double)(255.0f * math::clamp(rgb[p * 3 + c] * scale, 0.0f, 1.0f)));
            bytes[p * 4 + 3] = 255;
        }
        return bytes;
    }

    void SandVisuals::Mineral(float pick, float var, float& r, float& g, float& b)
    {
        float k = 0.88f + 0.24f * var;
        if (pick < 0.70f) { r = 1.00f; g = 0.97f; b = 0.91f; }       // Quarz
        else if (pick < 0.86f) { r = 1.00f; g = 0.90f; b = 0.82f; }  // Feldspat
        else if (pick < 0.94f) { r = 0.55f; g = 0.52f; b = 0.50f; }  // dunkle Minerale
        else { r = 0.95f; g = 0.78f; b = 0.62f; }                    // Eisenoxid-Überzug
        r *= k; g *= k; b *= k;
    }

    SandVisuals::MeshData SandVisuals::Crumb(int seed, int grains)
    {
        MeshData md;
        constexpr int rings = 3, segs = 5;
        for (int k = 0; k < grains; k++)
        {
            uint h = Hash((uint)k, (uint)seed * 7919u + 17u);
            // Kornmittelpunkt in einer leicht abgeflachten Kugel (Krümel ist ein Klümpchen)
            float cx, cy, cz;
            int tries = 0;
            do
            {
                uint t = Hash(h, (uint)tries++);
                cx = U(t, 1) * 2.0f - 1.0f; cy = U(t, 2) * 2.0f - 1.0f; cz = U(t, 3) * 2.0f - 1.0f;
            } while (cx * cx + cy * cy + cz * cz > 1.0f && tries < 32);
            float spread = 0.30f;
            cx *= spread; cy *= spread * 0.8f; cz *= spread;
            float rad = 0.11f + 0.09f * U(h, 4) + 0.05f * U(h, 5) * U(h, 5);
            float ax = rad * (0.8f + 0.4f * U(h, 6)), ay = rad * (0.7f + 0.3f * U(h, 7)), az = rad * (0.8f + 0.4f * U(h, 8));
            float uo = U(h, 9), vo = U(h, 10);

            int start = md.VertexCount();
            for (int r = 0; r <= rings; r++)
            {
                double phi = math::PI_DBL * r / rings;
                for (int s = 0; s <= segs; s++)
                {
                    double th = 2 * math::PI_DBL * (s % segs) / segs;
                    float ux = (float)(std::sin(phi) * std::cos(th));
                    float uy = (float)std::cos(phi);
                    float uz = (float)(std::sin(phi) * std::sin(th));
                    // kantig: jede Ecke etwas anders weit draußen (gleiche Werte für die Naht s = segs)
                    uint vh = Hash(h, (uint)(r * 31 + (s % segs)));
                    float j = (r == 0 || r == rings) ? 0.9f : 0.75f + 0.45f * U(vh, 1);
                    md.positions.push_back(cx + ux * ax * j); md.positions.push_back(cy + uy * ay * j); md.positions.push_back(cz + uz * az * j);
                    float nx = ux / ax, ny = uy / ay, nz = uz / az;
                    float nl = (float)std::sqrt((double)(nx * nx + ny * ny + nz * nz));
                    md.normals.push_back(nx / nl); md.normals.push_back(ny / nl); md.normals.push_back(nz / nl);
                    // ein Korn ≈ 0,2 mm von 15 mm Kachel → kleiner Ausschnitt der Textur
                    md.uvs.push_back(uo + 0.012f * s / segs); md.uvs.push_back(vo + 0.012f * r / rings);
                }
            }
            int row = segs + 1;
            for (int r = 0; r < rings; r++)
            for (int s = 0; s < segs; s++)
            {
                int i0 = start + r * row + s, i1 = i0 + 1, i2 = i0 + row, i3 = i2 + 1;
                // Dreiecke nach außen (Unity: im Uhrzeigersinn von außen gesehen)
                md.triangles.push_back(i0); md.triangles.push_back(i1); md.triangles.push_back(i2);
                md.triangles.push_back(i1); md.triangles.push_back(i3); md.triangles.push_back(i2);
            }
        }
        return md;
    }
}
