using System;
using System.Collections.Generic;

namespace AntSim
{
    /// <summary>
    /// Aussehen des Sandes – ohne UnityEngine, damit es auch headless (ColonyLab) testbar ist.
    ///
    /// Die Simulation rechnet weiter mit 1-mm-Zellen (ein Krümel ≈ eine Zelle). Echte Sandkörner sind
    /// aber 0,1–0,3 mm groß, und ein Krümel, den eine Lasius niger trägt (≈ 0,24 mm³), besteht aus
    /// vielen solchen Körnern. Das zeigen wir nur optisch:
    ///  - <see cref="Texture"/>: kachelbare Textur mit einzelnen Körnern (Quarz hell, Feldspat rötlich,
    ///    dunkle Minerale, Eisenflecken), kleinen Poren dazwischen und leichter Schattierung.
    ///  - <see cref="Crumb"/>: ein Krümel aus vielen kleinen, unregelmäßigen Körnern (statt Würfel).
    /// </summary>
    public static class SandVisuals
    {
        /// <summary>Wie viele Millimeter eine Textur-Kachel abdeckt (passt zu textureTile = 1,5 cm).</summary>
        public const float TileMm = 15f;

        /// <summary>
        /// RGBA-Pixel (Zeile für Zeile, unten beginnend wie bei Unity) einer kachelbaren Sandtextur.
        /// Mittlere Helligkeit ≈ 0,62, damit die Bodenfarben der Materialien gleich bleiben.
        /// </summary>
        public static byte[] Texture(int size = 512, int seed = 7, float meanGrainMm = 0.18f)
        {
            float pxPerMm = size / TileMm;
            int cells = Math.Max(4, (int)Math.Round(size / (meanGrainMm * pxPerMm)));
            float spacing = (float)size / cells;

            // Körner als gewichtetes Voronoi (Power-Diagramm): unterschiedlich große Körner.
            int n = cells * cells;
            var sx = new float[n]; var sy = new float[n]; var sr = new float[n];
            var col = new float[n * 3];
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
                Mineral(U(h, 5), U(h, 6), out col[i * 3], out col[i * 3 + 1], out col[i * 3 + 2]);
            }

            var rgb = new float[size * size * 3];
            double sum = 0;
            for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                float px = x + 0.5f, py = y + 0.5f;
                int gx = (int)(px / spacing), gy = (int)(py / spacing);
                float best = float.MaxValue, second = float.MaxValue;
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
                float edge = (second - best) / (4f * Math.Max(r0, 1f));
                float rr = Math.Min(1f, (bdx * bdx + bdy * bdy) / (r0 * r0 * 1.6f));
                // Kuppel-Schattierung: Licht von oben links
                float shade = 0.92f - 0.28f * (bdx * 0.6f - bdy * 0.6f) / (r0 * 1.3f) - 0.18f * rr;
                float gap = Smooth(0.15f, 1.3f, edge);
                shade *= 0.5f + 0.5f * gap;

                uint ph = Hash((uint)(x + y * size), (uint)seed ^ 0x9E3779B9u);
                float grainNoise = 1f + 0.08f * (U(ph, 1) - 0.5f);
                for (int c = 0; c < 3; c++)
                {
                    float v = col[bi * 3 + c] * shade * grainNoise;
                    rgb[(x + y * size) * 3 + c] = v;
                    sum += v;
                }
            }

            float scale = (float)(0.62 * size * size * 3 / Math.Max(sum, 1e-6));
            var bytes = new byte[size * size * 4];
            for (int p = 0; p < size * size; p++)
            {
                for (int c = 0; c < 3; c++)
                    bytes[p * 4 + c] = (byte)Math.Round(255f * Math.Clamp(rgb[p * 3 + c] * scale, 0f, 1f));
                bytes[p * 4 + 3] = 255;
            }
            return bytes;
        }

        /// <summary>Farbe eines Korns: meist Quarz (hell), dazu Feldspat, dunkle Minerale, Eisenflecken.</summary>
        static void Mineral(float pick, float var, out float r, out float g, out float b)
        {
            float k = 0.88f + 0.24f * var;
            if (pick < 0.70f) { r = 1.00f; g = 0.97f; b = 0.91f; }       // Quarz
            else if (pick < 0.86f) { r = 1.00f; g = 0.90f; b = 0.82f; }  // Feldspat
            else if (pick < 0.94f) { r = 0.55f; g = 0.52f; b = 0.50f; }  // dunkle Minerale
            else { r = 0.95f; g = 0.78f; b = 0.62f; }                    // Eisenoxid-Überzug
            r *= k; g *= k; b *= k;
        }

        /// <summary>Ein Krümel-Mesh (Durchmesser ≈ 1) aus vielen kleinen, unregelmäßigen Körnern.</summary>
        public struct MeshData
        {
            public List<float> positions, normals, uvs; // je 3 / 3 / 2 Werte pro Ecke
            public List<int> triangles;
            public int VertexCount => positions.Count / 3;
        }

        /// <summary>
        /// Krümel aus <paramref name="grains"/> Körnern. Ein echter Krümel (≈ 0,77 mm) besteht aus
        /// Körnern von 0,1–0,3 mm, also gut 15–25 Körnern; die Körner sind kantig gerundet.
        /// UVs sind so klein, dass die Sandtextur auf dem Krümel ungefähr maßstabsgetreu erscheint.
        /// </summary>
        public static MeshData Crumb(int seed = 3, int grains = 20)
        {
            var md = new MeshData { positions = new List<float>(), normals = new List<float>(), uvs = new List<float>(), triangles = new List<int>() };
            const int rings = 3, segs = 5;
            for (int k = 0; k < grains; k++)
            {
                uint h = Hash((uint)k, (uint)seed * 7919u + 17u);
                // Kornmittelpunkt in einer leicht abgeflachten Kugel (Krümel ist ein Klümpchen)
                float cx, cy, cz;
                int tries = 0;
                do
                {
                    uint t = Hash(h, (uint)tries++);
                    cx = U(t, 1) * 2f - 1f; cy = U(t, 2) * 2f - 1f; cz = U(t, 3) * 2f - 1f;
                } while (cx * cx + cy * cy + cz * cz > 1f && tries < 32);
                float spread = 0.30f;
                cx *= spread; cy *= spread * 0.8f; cz *= spread;
                float rad = 0.11f + 0.09f * U(h, 4) + 0.05f * U(h, 5) * U(h, 5);
                float ax = rad * (0.8f + 0.4f * U(h, 6)), ay = rad * (0.7f + 0.3f * U(h, 7)), az = rad * (0.8f + 0.4f * U(h, 8));
                float uo = U(h, 9), vo = U(h, 10);

                int start = md.VertexCount;
                for (int r = 0; r <= rings; r++)
                {
                    double phi = Math.PI * r / rings;
                    for (int s = 0; s <= segs; s++)
                    {
                        double th = 2 * Math.PI * (s % segs) / segs;
                        float ux = (float)(Math.Sin(phi) * Math.Cos(th));
                        float uy = (float)Math.Cos(phi);
                        float uz = (float)(Math.Sin(phi) * Math.Sin(th));
                        // kantig: jede Ecke etwas anders weit draußen (gleiche Werte für die Naht s = segs)
                        uint vh = Hash(h, (uint)(r * 31 + (s % segs)));
                        float j = (r == 0 || r == rings) ? 0.9f : 0.75f + 0.45f * U(vh, 1);
                        md.positions.Add(cx + ux * ax * j); md.positions.Add(cy + uy * ay * j); md.positions.Add(cz + uz * az * j);
                        float nx = ux / ax, ny = uy / ay, nz = uz / az;
                        float nl = (float)Math.Sqrt(nx * nx + ny * ny + nz * nz);
                        md.normals.Add(nx / nl); md.normals.Add(ny / nl); md.normals.Add(nz / nl);
                        // ein Korn ≈ 0,2 mm von 15 mm Kachel → kleiner Ausschnitt der Textur
                        md.uvs.Add(uo + 0.012f * s / segs); md.uvs.Add(vo + 0.012f * r / rings);
                    }
                }
                int row = segs + 1;
                for (int r = 0; r < rings; r++)
                for (int s = 0; s < segs; s++)
                {
                    int i0 = start + r * row + s, i1 = i0 + 1, i2 = i0 + row, i3 = i2 + 1;
                    // Dreiecke nach außen (Unity: im Uhrzeigersinn von außen gesehen)
                    md.triangles.Add(i0); md.triangles.Add(i1); md.triangles.Add(i2);
                    md.triangles.Add(i1); md.triangles.Add(i3); md.triangles.Add(i2);
                }
            }
            return md;
        }

        static int Wrap(int v, int n) => ((v % n) + n) % n;

        static float Smooth(float a, float b, float x)
        {
            float t = Math.Clamp((x - a) / (b - a), 0f, 1f);
            return t * t * (3f - 2f * t);
        }

        static uint Hash(uint a, uint b)
        {
            uint h = a * 0x27D4EB2Du ^ (b + 0x165667B1u) * 0x85EBCA6Bu;
            h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
            return h;
        }

        static float U(uint h, uint k) => (Hash(h, k) & 0xFFFFFF) / 16777216f;
    }
}
