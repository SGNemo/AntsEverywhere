// Formen der Lebewesen (siehe AntMeshKit.h). Maße nach Lasius niger (Arbeiterin ~4,3 mm, Königin ~8 mm,
// Seifert 2018 "The Ants of Central and North Europe"): Kopf breiter als lang, hinten leicht eingebuchtet,
// Brust mit Metanotum-Einsattelung, eine aufrechte Stielchen-Schuppe, Hinterleib aus 5 dachziegelartig
// überlappenden Platten mit Borstenreihen, Fühler 12-gliedrig (Schaft + 11 Geißelglieder), Beine mit
// 5-gliedrigem Fuß und Krallen. Abstände der Körperteile wie in AntShape (AntMotion.h).
#include "AntMeshKit.h"
#include "AntPose.h"
#include "antsim/AntRig.h"
#include "antsim/AntMotion.h"
#include "antsim/SandVisuals.h"

#include <cmath>
#include <unordered_map>

namespace AntVis
{
    namespace m = AntSim::math;

    // ------------------------------------------------------------------ kleine Helfer (Namen mit MK_-Vorsilbe,
    // weil Unreal mehrere .cpp in eine Datei zusammenfasst und gleiche Namen sonst kollidieren)

    static constexpr float MK_Pi = 3.14159265358979f;

    static float MK_Hash01(uint32_t a, uint32_t b)
    {
        uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
        h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
        return (h & 0xFFFFFFu) / 16777216.0f;
    }

    static float MK_Smooth(float e0, float e1, float x)
    {
        float t = m::saturate((x - e0) / (e1 - e0));
        return t * t * (3.0f - 2.0f * t);
    }

    /// Profil-Tabelle: je Schlüssel t und bis zu 4 Werte, weich (Catmull-Rom) dazwischen.
    struct MK_Key { float t, v0, v1, v2, v3; };

    static float MK_Get(const MK_Key& k, int c) { return c == 0 ? k.v0 : c == 1 ? k.v1 : c == 2 ? k.v2 : k.v3; }

    static float MK_Profile(const std::vector<MK_Key>& keys, float t, int c)
    {
        const int n = (int)keys.size();
        if (t <= keys[0].t) return MK_Get(keys[0], c);
        if (t >= keys[n - 1].t) return MK_Get(keys[n - 1], c);
        int i = 0;
        while (i < n - 2 && t > keys[i + 1].t) i++;
        const MK_Key& k1 = keys[i];
        const MK_Key& k2 = keys[i + 1];
        const MK_Key& k0 = keys[i > 0 ? i - 1 : i];
        const MK_Key& k3 = keys[i + 2 < n ? i + 2 : i + 1];
        float u = (t - k1.t) / (k2.t - k1.t);
        float p0 = MK_Get(k0, c), p1 = MK_Get(k1, c), p2 = MK_Get(k2, c), p3 = MK_Get(k3, c);
        // Catmull-Rom, aber nicht über die Nachbarn hinaus schwingen (kein Überschießen an Kanten)
        float v = 0.5f * ((2.0f * p1) + (-p0 + p2) * u + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * u * u + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * u * u * u);
        float lo = m::min(p1, p2), hi = m::max(p1, p2);
        float slack = (hi - lo) * 0.25f;
        return m::clamp(v, lo - slack, hi + slack);
    }

    /// Superellipse: Exponent n = 2 rund, > 2 kantiger.
    static float MK_SPow(float v, float e) { return (v < 0.0f ? -1.0f : 1.0f) * std::pow(std::fabs(v), e); }

    // ------------------------------------------------------------------ MeshData

    uint32_t MeshData::Add(float3 p, float2 t, float4 c)
    {
        pos.push_back(p);
        nrm.push_back(float3(0, 1, 0));
        tan.push_back(float4(1, 0, 0, 1));
        uv.push_back(t);
        col.push_back(c);
        return (uint32_t)pos.size() - 1;
    }

    void MeshData::Append(const MeshData& o, float3 at, float3 fwd, float3 up, float3 scale)
    {
        float3 f = m::normalizesafe(fwd, float3(0, 0, 1));
        float3 side = m::normalizesafe(m::cross(up, f), float3(1, 0, 0));
        float3 u = m::cross(f, side);
        const uint32_t base = (uint32_t)pos.size();
        // Spiegelung (negative Skalierung) dreht die Umlaufrichtung um
        const bool flip = scale.x * scale.y * scale.z < 0.0f;
        for (int i = 0; i < o.Vertices(); i++)
        {
            float3 p = o.pos[i] * scale;
            pos.push_back(at + side * p.x + u * p.y + f * p.z);
            float3 n = o.nrm[i] / scale; // Normale mit der inversen Skalierung
            nrm.push_back(m::normalizesafe(side * n.x + u * n.y + f * n.z, u));
            float3 t3 = float3(o.tan[i].x, o.tan[i].y, o.tan[i].z) * scale;
            float3 tw = m::normalizesafe(side * t3.x + u * t3.y + f * t3.z, side);
            tan.push_back(float4(tw.x, tw.y, tw.z, o.tan[i].w));
            uv.push_back(o.uv[i]);
            col.push_back(o.col[i]);
        }
        for (size_t k = 0; k + 2 < o.idx.size(); k += 3)
        {
            if (flip) Tri(base + o.idx[k], base + o.idx[k + 2], base + o.idx[k + 1]);
            else Tri(base + o.idx[k], base + o.idx[k + 1], base + o.idx[k + 2]);
        }
    }

    void MeshData::Bounds(float3& lo, float3& hi) const
    {
        lo = float3(1e9f); hi = float3(-1e9f);
        for (const float3& p : pos) { lo = m::min(lo, p); hi = m::max(hi, p); }
    }

    void MeshData::Finish()
    {
        const int n = Vertices();
        std::vector<float3> nsum(n, float3(0.0f));
        std::vector<float3> tsum(n, float3(0.0f));
        std::vector<float3> bsum(n, float3(0.0f));
        for (size_t k = 0; k + 2 < idx.size(); k += 3)
        {
            uint32_t a = idx[k], b = idx[k + 1], c = idx[k + 2];
            float3 e1 = pos[b] - pos[a], e2 = pos[c] - pos[a];
            float3 fn = m::cross(e1, e2); // Länge = doppelte Fläche: flächengewichtet
            nsum[a] += fn; nsum[b] += fn; nsum[c] += fn;
            float2 d1 = uv[b] - uv[a], d2 = uv[c] - uv[a];
            float det = d1.x * d2.y - d2.x * d1.y;
            if (std::fabs(det) > 1e-12f)
            {
                float r = 1.0f / det;
                float3 t = (e1 * d2.y - e2 * d1.y) * r;
                float3 bt = (e2 * d1.x - e1 * d2.x) * r;
                float w = m::length(fn);
                t = m::normalizesafe(t, float3(0.0f)) * w;
                bt = m::normalizesafe(bt, float3(0.0f)) * w;
                tsum[a] += t; tsum[b] += t; tsum[c] += t;
                bsum[a] += bt; bsum[b] += bt; bsum[c] += bt;
            }
        }
        // Ecken an derselben Stelle (Naht, Pole) teilen sich die Normale, außer sie gehören zu Haaren/Augen
        // (andere Maske) – dann bleibt die Kante sichtbar.
        // Schlüssel = exakte (gerundete) Lage + Maske; ein reiner Hash als Schlüssel ließ verschiedene Stellen
        // zusammenfallen (falsche Normalen = dunkle Flecken).
        struct WeldKey
        {
            int64_t x, y, z; int mask;
            bool operator==(const WeldKey& o) const { return x == o.x && y == o.y && z == o.z && mask == o.mask; }
        };
        struct KeyHash
        {
            size_t operator()(const WeldKey& k) const
            {
                uint64_t h = (uint64_t)k.x * 0x9E3779B97F4A7C15ull;
                h ^= (uint64_t)k.y * 0xC2B2AE3D27D4EB4Full + (h << 6) + (h >> 2);
                h ^= (uint64_t)k.z * 0x165667B19E3779F9ull + (h << 6) + (h >> 2);
                return (size_t)(h ^ (uint64_t)k.mask);
            }
        };
        std::unordered_map<WeldKey, float3, KeyHash> weld;
        weld.reserve(n * 2);
        auto key = [&](int i) -> WeldKey
        {
            const float q = 200000.0f; // 0,05 µm
            return WeldKey{ (int64_t)std::llround(pos[i].x * q), (int64_t)std::llround(pos[i].y * q), (int64_t)std::llround(pos[i].z * q),
                            (col[i].y > 0.5f ? 1 : 0) | (col[i].z > 0.5f ? 2 : 0) };
        };
        for (int i = 0; i < n; i++) weld[key(i)] += nsum[i];
        for (int i = 0; i < n; i++)
        {
            float3 nn = m::normalizesafe(weld[key(i)], m::normalizesafe(nsum[i], float3(0, 1, 0)));
            nrm[i] = nn;
            float3 t = tsum[i] - nn * m::dot(nn, tsum[i]);
            if (m::lengthsq(t) < 1e-20f)
            {
                float3 any = std::fabs(nn.y) < 0.9f ? float3(0, 1, 0) : float3(1, 0, 0);
                t = m::cross(any, nn);
            }
            t = m::normalizesafe(t, float3(1, 0, 0));
            float sign = m::dot(m::cross(nn, t), bsum[i]) < 0.0f ? -1.0f : 1.0f;
            tan[i] = float4(t.x, t.y, t.z, sign);
        }
    }

    // ------------------------------------------------------------------ Grundformen

    /// Gitter aus (rings + 1) × (segs + 1) Ecken: shape(t, a) liefert den Punkt (t entlang, a = Winkel 0..2π),
    /// mask(t, a, p) die Maske. Damit die Vorderseite außen liegt, muss shape bei wachsendem a von +x über +y
    /// (oben) laufen und t entlang +Achse.
    template <class FShape, class FMask>
    static void MK_Grid(MeshData& md, int rings, int segs, FShape shape, FMask mask, bool flip = false)
    {
        const uint32_t base = (uint32_t)md.pos.size();
        for (int r = 0; r <= rings; r++)
        {
            // dichter an den Enden (runde Kappen)
            float u = (float)r / rings;
            float t = 0.5f - 0.5f * std::cos(MK_Pi * u);
            for (int s = 0; s <= segs; s++)
            {
                float a = 2.0f * MK_Pi * s / segs;
                float3 p = shape(t, a);
                md.Add(p, float2((float)s / segs, t), mask(t, a, p));
            }
        }
        const int row = segs + 1;
        for (int r = 0; r < rings; r++)
            for (int s = 0; s < segs; s++)
            {
                uint32_t a0 = base + r * row + s, a1 = a0 + 1, b0 = a0 + row, b1 = b0 + 1;
                // Umlauf so, dass cross(b - a, c - a) nach außen zeigt (Achse t = +z, Winkel von +x nach +y)
                if (!flip) { md.Tri(a0, a1, b0); md.Tri(a1, b1, b0); }
                else { md.Tri(a0, b0, a1); md.Tri(a1, b0, b1); }
            }
    }

    static float4 MK_Mask(float r, float g, float b, float a) { return float4(r, g, b, a); }

    /// Ellipsoid um c mit Halbachsen rad, Achsen (side, up, fwd).
    static void MK_Ellipsoid(MeshData& md, float3 c, float3 rad, int rings, int segs, float4 mask,
                             float3 fwd = float3(0, 0, 1), float3 up = float3(0, 1, 0))
    {
        float3 f = m::normalizesafe(fwd, float3(0, 0, 1));
        float3 side = m::normalizesafe(m::cross(up, f), float3(1, 0, 0));
        float3 u = m::cross(f, side);
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                float z = -1.0f + 2.0f * t;
                float rr = std::sqrt(m::max(0.0f, 1.0f - z * z));
                return c + side * (rad.x * rr * std::cos(a)) + u * (rad.y * rr * std::sin(a)) + f * (rad.z * z);
            },
            [&](float, float, float3) { return mask; });
    }

    /// Rohr entlang einer Mittellinie: center(t), radius(t) (zwei Halbachsen), mit runden Enden.
    template <class FCenter, class FRad>
    static void MK_Tube(MeshData& md, int rings, int segs, FCenter center, FRad radius, float4 mask, float3 upHint = float3(0, 1, 0))
    {
        // Rahmen per Paralleltransport
        std::vector<float3> cs(rings + 1), fs(rings + 1), ss(rings + 1), us(rings + 1);
        std::vector<float> ts(rings + 1);
        for (int r = 0; r <= rings; r++)
        {
            float u = (float)r / rings;
            ts[r] = 0.5f - 0.5f * std::cos(MK_Pi * u);
            cs[r] = center(ts[r]);
        }
        for (int r = 0; r <= rings; r++)
        {
            float3 d = r < rings ? cs[r + 1] - cs[r] : cs[r] - cs[r - 1];
            if (r > 0 && r < rings) d = cs[r + 1] - cs[r - 1];
            fs[r] = m::normalizesafe(d, r > 0 ? fs[r - 1] : float3(0, 0, 1));
        }
        float3 side0 = m::cross(upHint, fs[0]);
        if (m::lengthsq(side0) < 1e-10f) side0 = m::cross(float3(1, 0, 0), fs[0]);
        ss[0] = m::normalizesafe(side0, float3(1, 0, 0));
        us[0] = m::cross(fs[0], ss[0]);
        for (int r = 1; r <= rings; r++)
        {
            float3 s = ss[r - 1] - fs[r] * m::dot(fs[r], ss[r - 1]);
            ss[r] = m::normalizesafe(s, ss[r - 1]);
            us[r] = m::cross(fs[r], ss[r]);
        }
        const uint32_t base = (uint32_t)md.pos.size();
        for (int r = 0; r <= rings; r++)
        {
            float t = ts[r];
            float2 rad = radius(t);
            // runde Enden: Radius an den beiden Enden auf 0, Mittellinie dort ein Stück verlängert
            for (int s = 0; s <= segs; s++)
            {
                float a = 2.0f * MK_Pi * s / segs;
                float3 p = cs[r] + ss[r] * (rad.x * std::cos(a)) + us[r] * (rad.y * std::sin(a));
                md.Add(p, float2((float)s / segs, t), mask);
            }
        }
        const int row = segs + 1;
        for (int r = 0; r < rings; r++)
            for (int s = 0; s < segs; s++)
            {
                uint32_t a0 = base + r * row + s, a1 = a0 + 1, b0 = a0 + row, b1 = b0 + 1;
                md.Tri(a0, a1, b0); md.Tri(a1, b1, b0);
            }
    }

    /// Rohr-Radius mit runder Kappe an beiden Enden: Profil p(t) * Kappe.
    static float MK_Cap(float t, float capT)
    {
        float a = m::saturate(t / capT), b = m::saturate((1.0f - t) / capT);
        return std::sqrt(m::max(0.0f, 1.0f - (1.0f - a) * (1.0f - a))) * std::sqrt(m::max(0.0f, 1.0f - (1.0f - b) * (1.0f - b)));
    }

    /// Eine Borste: dünner, spitzer Kegel (3 Seiten) von root in Richtung dir.
    static void MK_Hair(MeshData& md, float3 root, float3 dir, float len, float thick, float curl = 0.0f, float3 curlDir = float3(0, 1, 0), float aspect = 1.0f)
    {
        float3 d = m::normalizesafe(dir, float3(0, 1, 0));
        float3 a = m::normalizesafe(m::cross(d, std::fabs(d.y) < 0.9f ? float3(0, 1, 0) : float3(1, 0, 0)), float3(1, 0, 0));
        float3 b = m::cross(d, a);
        const float4 mask = MK_Mask(0, 0, 1, 0);
        // zwei Abschnitte, damit die Borste leicht gebogen sein kann
        float3 mid = root + d * (len * 0.55f) + curlDir * (curl * len * 0.15f);
        float3 tip = root + d * len + curlDir * (curl * len * 0.45f);
        uint32_t base = (uint32_t)md.pos.size();
        for (int k = 0; k < 3; k++)
        {
            float ang = 2.0f * MK_Pi * k / 3.0f;
            float3 o = a * std::cos(ang) + b * std::sin(ang);
            md.Add(root - d * thick + o * thick, float2(k / 3.0f, 0.0f), mask);
        }
        for (int k = 0; k < 3; k++)
        {
            float ang = 2.0f * MK_Pi * k / 3.0f;
            float3 o = a * std::cos(ang) + b * std::sin(ang);
            md.Add(mid + o * thick * 0.55f, float2(k / 3.0f, 0.55f), mask);
        }
        uint32_t tipI = md.Add(tip, float2(0.5f, 1.0f), mask);
        for (int k = 0; k < 3; k++)
        {
            uint32_t r0 = base + k, r1 = base + (k + 1) % 3, m0 = base + 3 + k, m1 = base + 3 + (k + 1) % 3;
            md.Tri(r0, r1, m0); md.Tri(r1, m1, m0);
            md.Tri(m0, m1, tipI);
        }
        // Stab-Teile werden später entlang z um ihre Länge gestreckt (Länge/Dicke = aspect): z-Abstände vorher
        // stauchen, damit die Borste danach rund und nicht als breite Fahne erscheint
        if (aspect != 1.0f)
            for (size_t i = base; i < md.pos.size(); i++) md.pos[i].z = root.z + (md.pos[i].z - root.z) / aspect;
    }

    /// Kugelkoordinaten-Richtung auf einer Ellipse: a = Winkel um die z-Achse (0 = +x, π/2 = oben).
    static float3 MK_Around(float a) { return float3(std::cos(a), std::sin(a), 0.0f); }

    // ------------------------------------------------------------------ Kopf

    static void MK_HeadShape(MeshData& md, int detail, bool queen)
    {
        // Länge 0,092 cm (z −0,046 … +0,046), breiteste Stelle hinter den Augen, Hinterrand leicht eingebuchtet,
        // flach gedrückt (Oberseite flacher als Unterseite), vorne Clypeus mit Mittelkiel.
        static const std::vector<MK_Key> keys = {
            // t, Halbbreite, Höhe oben, Höhe unten, Mitte y
            {0.00f, 0.000f, 0.000f, 0.000f, 0.000f},
            {0.03f, 0.026f, 0.018f, 0.020f, 0.000f},
            {0.10f, 0.038f, 0.027f, 0.029f, 0.000f},
            {0.25f, 0.0445f, 0.031f, 0.033f, 0.000f},
            {0.45f, 0.0455f, 0.032f, 0.034f, 0.000f},
            {0.65f, 0.0425f, 0.030f, 0.032f, -0.001f},
            {0.82f, 0.0360f, 0.026f, 0.027f, -0.002f},
            {0.93f, 0.0280f, 0.020f, 0.021f, -0.003f},
            {0.98f, 0.0180f, 0.012f, 0.013f, -0.004f},
            {1.00f, 0.000f, 0.000f, 0.000f, -0.004f},
        };
        const float L = 0.092f;
        int rings = detail == 0 ? 40 : 14, segs = detail == 0 ? 40 : 14;
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                float hw = MK_Profile(keys, t, 0), ht = MK_Profile(keys, t, 1), hb = MK_Profile(keys, t, 2), cy = MK_Profile(keys, t, 3);
                float ca = std::cos(a), sa = std::sin(a);
                float x = hw * MK_SPow(ca, 2.0f / 2.25f);
                float y = cy + (sa > 0.0f ? ht : hb) * MK_SPow(sa, 2.0f / 2.3f);
                float z = -0.5f * L + L * t;
                // Hinterrand eingebuchtet: Mitte hinten nach vorne gedrückt
                float xr = hw > 1e-5f ? x / hw : 0.0f;
                z += 0.009f * (1.0f - xr * xr) * MK_Smooth(0.22f, 0.0f, t);
                // Clypeus: Wölbung vorne oben in der Mitte, mit feinem Kiel
                float front = std::exp(-((t - 0.87f) / 0.07f) * ((t - 0.87f) / 0.07f));
                if (sa > 0.0f) y += (0.004f * std::exp(-(x / 0.018f) * (x / 0.018f)) + 0.0012f * std::exp(-(x / 0.003f) * (x / 0.003f))) * front * sa;
                // Fühlergruben: leichte Mulden seitlich vor den Augen
                float pit = std::exp(-((t - 0.78f) / 0.05f) * ((t - 0.78f) / 0.05f)) * std::exp(-((std::fabs(x) - 0.020f) / 0.006f) * ((std::fabs(x) - 0.020f) / 0.006f));
                if (sa > 0.2f) y -= 0.003f * pit;
                return float3(x, y, z);
            },
            [&](float, float, float3) { return MK_Mask(0, 0, 0, 0); });

        // Facettenaugen: flache Ovale seitlich, etwas vor der Mitte (L. niger: mittelgroß, ~0,2 mm)
        for (int sd = -1; sd <= 1; sd += 2)
        {
            float3 c((float)sd * 0.0395f, 0.007f, 0.004f);
            MK_Ellipsoid(md, c, float3(0.0072f, 0.0105f, 0.0140f), detail == 0 ? 12 : 6, detail == 0 ? 16 : 8, MK_Mask(0, 1, 0, 0),
                         float3((float)sd * 0.25f, 0.0f, 1.0f), float3(0, 1, 0));
        }
        // Mundteile (Oberlippe, Taster als kleine Wülste) unten vorne
        MK_Ellipsoid(md, float3(0.0f, -0.013f, 0.040f), float3(0.012f, 0.006f, 0.008f), 6, 10, MK_Mask(0, 0, 0, 1));
        if (queen)
        {
            // drei Punktaugen (Ocellen) auf dem Scheitel
            const float3 oc[3] = { float3(0.0f, 0.032f, -0.004f), float3(-0.006f, 0.0305f, -0.012f), float3(0.006f, 0.0305f, -0.012f) };
            for (const float3& c : oc) MK_Ellipsoid(md, c, float3(0.0028f), 5, 8, MK_Mask(0, 1, 0, 0));
        }
        if (detail == 0)
        {
            // Borsten: einige auf dem Clypeus nach vorne, wenige auf dem Scheitel nach oben-hinten
            for (int k = 0; k < 8; k++)
            {
                float x = -0.012f + 0.024f * MK_Hash01(11, k);
                float3 root(x, 0.020f + 0.002f * MK_Hash01(12, k), 0.030f + 0.010f * MK_Hash01(13, k));
                MK_Hair(md, root, float3(x * 4.0f, 0.6f, 1.0f), 0.006f + 0.003f * MK_Hash01(14, k), 0.0005f, 0.4f, float3(0, -1, 0));
            }
            for (int k = 0; k < 6; k++)
            {
                float x = -0.025f + 0.05f * MK_Hash01(21, k);
                float3 root(x, 0.030f, -0.030f + 0.03f * MK_Hash01(22, k));
                MK_Hair(md, root, float3(x * 3.0f, 1.0f, -0.4f), 0.006f + 0.003f * MK_Hash01(23, k), 0.0005f, 0.3f, float3(0, 0, -1));
            }
        }
    }

    // ------------------------------------------------------------------ Brust (Mesosoma)

    static void MK_Coxae(MeshData& md, int detail, float s)
    {
        // Hüften aller 6 Beine unter der Brust, bis zum Hüftgelenk aus RigLayout::Hip (dort beginnt der Oberschenkel)
        for (int k = 0; k < AntSim::RigLayout::Legs; k++)
        {
            float3 hip = AntSim::RigLayout::Hip(k) * s;
            float sd = (float)AntSim::RigLayout::Side(k);
            int pair = AntSim::RigLayout::Pair(k);
            float3 inner(sd * 0.007f * s, -0.006f * s, hip.z + (pair == 0 ? 0.006f : -0.002f) * s);
            float3 outer = hip + float3(sd * 0.002f * s, -0.002f * s, 0.0f);
            float r = (pair == 0 ? 0.0105f : 0.0085f) * s;
            MK_Tube(md, detail == 0 ? 8 : 4, detail == 0 ? 10 : 6,
                [&](float t) { return m::lerp(inner, outer, t); },
                [&](float t) { float c = MK_Cap(t, 0.3f); return float2(r * c, r * 0.9f * c); },
                MK_Mask(0, 0, 0, 1));
        }
    }

    static void MK_MesosomaShape(MeshData& md, int detail)
    {
        // Länge 0,13 cm (z −0,060 … +0,070): vorne Pronotum (höchste, breiteste Stelle), Mesonotum, Einsattelung
        // (Metanotum), Propodeum mit abfallender Rückseite. Ursprung = Brustpunkt der Simulation.
        static const std::vector<MK_Key> keys = {
            {0.00f, 0.000f, 0.000f, 0.000f, 0.004f},
            {0.04f, 0.013f, 0.010f, 0.011f, 0.004f},
            {0.12f, 0.0205f, 0.019f, 0.019f, 0.006f},
            {0.25f, 0.0235f, 0.025f, 0.021f, 0.008f},
            {0.40f, 0.0195f, 0.019f, 0.021f, 0.006f},
            {0.52f, 0.0240f, 0.029f, 0.023f, 0.008f},
            {0.68f, 0.0300f, 0.035f, 0.025f, 0.008f},
            {0.82f, 0.0295f, 0.031f, 0.023f, 0.006f},
            {0.92f, 0.0200f, 0.019f, 0.015f, 0.003f},
            {0.98f, 0.0115f, 0.010f, 0.009f, 0.002f},
            {1.00f, 0.000f, 0.000f, 0.000f, 0.002f},
        };
        const float z0 = -0.060f, L = 0.130f;
        int rings = detail == 0 ? 44 : 14, segs = detail == 0 ? 36 : 12;
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                float hw = MK_Profile(keys, t, 0), ht = MK_Profile(keys, t, 1), hb = MK_Profile(keys, t, 2), cy = MK_Profile(keys, t, 3);
                float ca = std::cos(a), sa = std::sin(a);
                float x = hw * MK_SPow(ca, 2.0f / 2.4f);
                float y = cy + (sa > 0.0f ? ht : hb) * MK_SPow(sa, 2.0f / 2.2f);
                // Naht zwischen Pronotum und Mesonotum (feine Furche oben)
                float suture = std::exp(-((t - 0.60f) / 0.015f) * ((t - 0.60f) / 0.015f));
                if (sa > 0.3f) y -= 0.0015f * suture * sa;
                return float3(x, y, z0 + L * t);
            },
            [&](float, float, float3) { return MK_Mask(0, 0, 0, 0); });
        MK_Coxae(md, detail, 1.0f);
        if (detail == 0)
        {
            // einige abstehende Borsten auf Pronotum und Mesonotum
            for (int k = 0; k < 10; k++)
            {
                float t = 0.45f + 0.35f * MK_Hash01(31, k);
                float x = (-0.016f + 0.032f * MK_Hash01(32, k));
                float y = 0.008f + MK_Profile(keys, t, 1) * 0.95f;
                MK_Hair(md, float3(x, y, z0 + L * t), float3(x * 3.0f, 1.0f, -0.25f), 0.007f + 0.004f * MK_Hash01(33, k), 0.0005f, 0.35f, float3(0, 0, -1));
            }
        }
    }

    // ------------------------------------------------------------------ Stielchen

    static void MK_PetioleShape(MeshData& md, int detail)
    {
        // Aufrechte Schuppe, von vorne breit, von der Seite dünn, Oberrand leicht ausgerandet; unten der Stiel,
        // der Brust und Hinterleib verbindet. Ursprung: Mitte des Stiels.
        static const std::vector<MK_Key> keys = {
            {0.00f, 0.010f, 0.0080f, 0, 0},
            {0.30f, 0.018f, 0.0070f, 0, 0},
            {0.70f, 0.0215f, 0.0050f, 0, 0},
            {0.90f, 0.0200f, 0.0040f, 0, 0},
            {1.00f, 0.000f, 0.0000f, 0, 0},
        };
        const float y0 = -0.006f, H = 0.040f;
        int rings = detail == 0 ? 20 : 8, segs = detail == 0 ? 20 : 10;
        // Achse t = +y: Winkel von +z (vorne) nach +x, damit die Außenseite stimmt (Rechtssystem x, y, z → z, x, y)
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                float hw = MK_Profile(keys, t, 0), th = MK_Profile(keys, t, 1);
                float x = hw * MK_SPow(std::sin(a), 2.0f / 2.2f);
                float z = th * std::cos(a);
                float y = y0 + H * t;
                float xr = hw > 1e-5f ? x / hw : 0.0f;
                y -= 0.004f * std::exp(-(xr * 2.2f) * (xr * 2.2f)) * MK_Smooth(0.75f, 1.0f, t);
                z += 0.004f * t; // leicht nach vorne geneigt
                return float3(x, y, z);
            },
            [&](float, float, float3) { return MK_Mask(0, 0, 0, 0); });
        MK_Tube(md, detail == 0 ? 10 : 4, detail == 0 ? 10 : 6,
            [&](float t) { return float3(0.0f, -0.010f, -0.017f + 0.034f * t); },
            [&](float t) { float c = MK_Cap(t, 0.25f); return float2(0.0065f * c, 0.0055f * c); },
            MK_Mask(0, 0, 0, 0));
    }

    // ------------------------------------------------------------------ Hinterleib (Gaster)

    static const float MK_GasterBounds[4] = { 0.80f, 0.60f, 0.41f, 0.24f }; // Plattengrenzen (t, 1 = vorne)

    static void MK_GasterShape(MeshData& md, int detail, float lengthScale, float widthScale, float hairScale)
    {
        // Länge 0,186 cm (z −0,093 … +0,093), 5 Platten (Tergite), jede hinten etwas über die nächste geschoben.
        static const std::vector<MK_Key> keys = {
            {0.00f, 0.000f, 0.000f, 0.000f, -0.005f},
            {0.04f, 0.012f, 0.010f, 0.010f, -0.004f},
            {0.12f, 0.030f, 0.026f, 0.022f, -0.002f},
            {0.25f, 0.048f, 0.040f, 0.036f, 0.000f},
            {0.45f, 0.058f, 0.050f, 0.044f, 0.002f},
            {0.62f, 0.060f, 0.052f, 0.046f, 0.003f},
            {0.78f, 0.056f, 0.050f, 0.042f, 0.003f},
            {0.90f, 0.044f, 0.042f, 0.034f, 0.002f},
            {0.96f, 0.030f, 0.030f, 0.024f, 0.000f},
            {1.00f, 0.000f, 0.000f, 0.000f, 0.000f},
        };
        const float L = 0.168f * lengthScale;
        const float zShift = 0.010f * lengthScale; // Platz zum Stielchen schließen
        auto step = [&](float t) -> float
        {
            // Plattenstufe: hinten an jeder Platte (kurz vor ihrer Grenze nach hinten) etwas dicker
            float mul = 1.0f;
            for (float b : MK_GasterBounds)
            {
                // die Platte vor der Grenze b reicht von b bis b + ~0,2; ihr Hinterrand liegt bei b
                float d = t - b; // > 0: vor der Grenze (auf der Platte), < 0: dahinter
                if (d > 0.0f && d < 0.2f) mul += 0.032f * MK_Smooth(0.2f, 0.01f, d) * MK_Smooth(0.0f, 0.006f, d);
            }
            return mul;
        };
        auto membrane = [&](float t) -> float
        {
            float r = 0.0f;
            for (float b : MK_GasterBounds) { float d = b - t; if (d > 0.0f && d < 0.04f) r = m::max(r, MK_Smooth(0.04f, 0.015f, d)); }
            return r;
        };
        int rings = detail == 0 ? 80 : 18, segs = detail == 0 ? 40 : 14;
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                float hw = MK_Profile(keys, t, 0) * widthScale, ht = MK_Profile(keys, t, 1) * widthScale, hb = MK_Profile(keys, t, 2) * widthScale;
                float cy = MK_Profile(keys, t, 3);
                float k = step(t);
                float ca = std::cos(a), sa = std::sin(a);
                float x = hw * k * MK_SPow(ca, 2.0f / 2.1f);
                float y = cy + (sa > 0.0f ? ht : hb * 0.96f) * k * MK_SPow(sa, 2.0f / 2.1f);
                float z = -0.5f * L + L * t + zShift;
                // Vorderseite des 1. Tergits senkrecht, unten Kerbe für den Stiel
                float xr = hw > 1e-5f ? x / (hw * k) : 0.0f;
                z -= 0.010f * lengthScale * (1.0f - xr * xr) * MK_Smooth(0.9f, 1.0f, t) * (sa < 0.2f ? 1.0f : 0.4f);
                return float3(x, y, z);
            },
            [&](float t, float, float3) { return MK_Mask(detail == 0 ? membrane(t) : 0.0f, 0, 0, 0); });

        if (detail == 0)
        {
            // Borstenreihen an den Hinterrändern der Platten (Oberseite) und ein Kranz um den Säureporus
            for (int bi = 0; bi < 4; bi++)
            {
                float t = MK_GasterBounds[bi] + 0.012f;
                float hw = MK_Profile(keys, t, 0) * widthScale * 1.03f, ht = MK_Profile(keys, t, 1) * widthScale * 1.03f, hb = MK_Profile(keys, t, 2) * widthScale;
                float cy = MK_Profile(keys, t, 3);
                int n = 11;
                for (int k = 0; k < n; k++)
                {
                    float a = 0.15f * MK_Pi + 0.7f * MK_Pi * (k + 0.5f * MK_Hash01(41 + bi, k)) / n;
                    float ca = std::cos(a), sa = std::sin(a);
                    float3 root(hw * MK_SPow(ca, 2.0f / 2.1f), cy + ht * MK_SPow(sa, 2.0f / 2.1f), -0.5f * L + L * t + zShift);
                    float3 nrm = m::normalizesafe(float3(ca / m::max(hw, 1e-4f), sa / m::max(ht, 1e-4f), 0.0f), float3(0, 1, 0));
                    float3 dir = m::normalizesafe(nrm * 0.75f + float3(0, 0, -0.65f), nrm);
                    MK_Hair(md, root, dir, (0.008f + 0.004f * MK_Hash01(51 + bi, k)) * hairScale, 0.0005f, 0.5f, float3(0, 0, -1));
                }
                // Unterseite: wenige
                for (int k = 0; k < 4; k++)
                {
                    float a = 1.25f * MK_Pi + 0.5f * MK_Pi * (k + 0.5f) / 4.0f;
                    float3 root(hw * std::cos(a), cy + hb * std::sin(a), -0.5f * L + L * t + zShift);
                    MK_Hair(md, root, float3(std::cos(a) * 0.4f, -0.8f, -0.6f), 0.007f * hairScale, 0.0005f, 0.4f, float3(0, 0, -1));
                }
            }
            for (int k = 0; k < 7; k++)
            {
                float a = 2.0f * MK_Pi * k / 7.0f;
                float3 root(0.004f * std::cos(a), -0.005f + 0.004f * std::sin(a), -0.5f * L + 0.004f + zShift);
                MK_Hair(md, root, float3(std::cos(a) * 0.5f, std::sin(a) * 0.5f - 0.2f, -1.0f), 0.008f * hairScale, 0.0005f, 0.2f, float3(0, -1, 0));
            }
        }
    }

    // ------------------------------------------------------------------ Beine, Fühler, Mandibeln (Einheitslänge)

    static void MK_FemurShape(MeshData& md, int detail)
    {
        static const std::vector<MK_Key> r = { {0.0f, 0.32f, 0, 0, 0}, {0.08f, 0.42f, 0, 0, 0}, {0.30f, 0.46f, 0, 0, 0}, {0.70f, 0.42f, 0, 0, 0}, {0.95f, 0.43f, 0, 0, 0}, {1.0f, 0.42f, 0, 0, 0} };
        MK_Tube(md, detail == 0 ? 18 : 5, detail == 0 ? 10 : 5,
            [](float t) { return float3(0.0f, 0.0f, -0.03f + 1.06f * t); },
            [&](float t) { float c = MK_Cap(t, 0.06f); float v = MK_Profile(r, t, 0) * c; return float2(v, v * 0.88f); },
            MK_Mask(0, 0, 0, 1));
        if (detail == 0)
            for (int k = 0; k < 4; k++)
                MK_Hair(md, float3(0.0f, 0.40f, 0.2f + 0.18f * k), float3(0.6f * (MK_Hash01(61, k) - 0.5f), 1.0f, 0.5f), 0.55f, 0.04f, 0.2f, float3(0, 0, 1), 7.0f);
    }

    static void MK_TibiaShape(MeshData& md, int detail)
    {
        // Schiene (0 … 0,52), Sporn, dann 5 Fußglieder (Basitarsus lang), am Ende zwei Krallen
        const float4 mk = MK_Mask(0, 0, 0, 1);
        int ringsMain = detail == 0 ? 14 : 4, segs = detail == 0 ? 8 : 5;
        MK_Tube(md, ringsMain, segs,
            [](float t) { return float3(0.0f, 0.0f, -0.02f + 0.56f * t); },
            [&](float t) { float c = MK_Cap(t, 0.08f); float v = (0.36f + 0.10f * t) * c; return float2(v, v); }, mk);
        const float segStart[5] = { 0.54f, 0.765f, 0.85f, 0.905f, 0.95f };
        const float segEnd[5] = { 0.76f, 0.845f, 0.90f, 0.945f, 0.995f };
        const float segR[5] = { 0.27f, 0.24f, 0.22f, 0.21f, 0.19f };
        if (detail != 0)
        {
            // grob: Fuß als eine durchgehende, schlanker werdende Röhre (einzelne Glieder zerfallen sonst in Perlen)
            MK_Tube(md, 4, 4,
                [](float t) { return float3(0.0f, -0.05f * (0.45f * t), 0.53f + 0.465f * t); },
                [](float t) { float c = MK_Cap(t, 0.08f); float v = (0.27f - 0.08f * t) * c; return float2(v, v); }, mk);
            return;
        }
        for (int k = 0; k < 5; k++)
        {
            float a = segStart[k], b = segEnd[k], rr = segR[k];
            MK_Tube(md, detail == 0 ? 8 : 3, detail == 0 ? 7 : 4,
                [&](float t) { return float3(0.0f, -0.05f * (a + (b - a) * t - 0.54f), a + (b - a) * t); },
                [&](float t) { float c = MK_Cap(t, 0.12f); float v = rr * (1.0f + 0.2f * t) * c; return float2(v, v); }, mk);
        }
        if (detail == 0)
        {
            // Sporn am Schienenende (kammförmig am Vorderbein, hier einfach)
            MK_Hair(md, float3(0.0f, -0.3f, 0.52f), float3(0.0f, -0.4f, 1.0f), 0.6f, 0.06f, 0.0f, float3(0, 1, 0), 12.0f);
            // Krallen
            for (int sd = -1; sd <= 1; sd += 2)
                MK_Hair(md, float3(0.05f * sd, -0.03f, 0.985f), float3(0.5f * sd, -0.6f, 0.6f), 0.4f, 0.05f, 1.0f, float3(0, -1, 0), 12.0f);
            // abstehende Borsten auf der Schiene (bei L. niger typisch)
            for (int k = 0; k < 6; k++)
            {
                float a = 2.0f * MK_Pi * MK_Hash01(71, k);
                float3 o = MK_Around(a);
                MK_Hair(md, float3(o.x * 0.38f, o.y * 0.38f, 0.08f + 0.07f * k), float3(o.x, o.y, 0.6f), 0.55f, 0.035f, 0.25f, float3(0, 0, 1), 12.0f);
            }
            // feine Borsten unter den Fußgliedern
            for (int k = 0; k < 5; k++)
                MK_Hair(md, float3(0.0f, -0.2f, segStart[k] + 0.03f), float3(0.0f, -1.0f, 0.6f), 0.25f, 0.03f, 0.0f, float3(0, 1, 0), 12.0f);
        }
    }

    static void MK_ScapeShape(MeshData& md, int detail)
    {
        static const std::vector<MK_Key> r = { {0.0f, 0.46f, 0, 0, 0}, {0.05f, 0.42f, 0, 0, 0}, {0.09f, 0.28f, 0, 0, 0}, {0.14f, 0.36f, 0, 0, 0}, {0.85f, 0.40f, 0, 0, 0}, {1.0f, 0.47f, 0, 0, 0} };
        MK_Tube(md, detail == 0 ? 18 : 5, detail == 0 ? 8 : 5,
            [](float t) { return float3(0.0f, 0.0f, -0.03f + 1.06f * t); },
            [&](float t) { float c = MK_Cap(t, 0.05f); float v = MK_Profile(r, t, 0) * c; return float2(v, v); },
            MK_Mask(0, 0, 0, 1));
        if (detail == 0)
            for (int k = 0; k < 6; k++)
            {
                float a = 2.0f * MK_Pi * MK_Hash01(81, k);
                float3 o = MK_Around(a);
                MK_Hair(md, float3(o.x * 0.36f, o.y * 0.36f, 0.2f + 0.12f * k), float3(o.x, o.y, 0.6f), 0.65f, 0.04f, 0.3f, float3(0, 0, 1), 9.0f);
            }
    }

    static void MK_FuniculusShape(MeshData& md, int detail)
    {
        // 11 Glieder: Pedicellus etwas länger, dann zur Spitze allmählich dicker, Endglied länger und spitz
        float len[11] = { 1.5f, 0.95f, 0.9f, 0.9f, 0.9f, 0.92f, 0.95f, 0.98f, 1.0f, 1.05f, 1.6f };
        if (detail != 0)
        {
            // grob: eine durchgehende Röhre, zur Spitze dicker, Spitze abgerundet
            MK_Tube(md, 6, 5, [](float t) { return float3(0.0f, 0.0f, t); },
                [](float t) { float v = (0.38f + 0.18f * t) * MK_Cap(t, 0.06f) * (t > 0.85f ? std::sqrt(m::max(0.0f, 1.0f - std::pow((t - 0.85f) / 0.15f, 2.0f))) : 1.0f); return float2(v, v); },
                MK_Mask(0, 0, 0, 1));
            return;
        }
        float total = 0.0f;
        for (float l : len) total += l;
        float z = 0.0f;
        for (int k = 0; k < 11; k++)
        {
            float a = z / total, b = (z + len[k]) / total;
            z += len[k];
            float rr = 0.36f + 0.20f * k / 10.0f;
            bool last = k == 10;
            if (detail != 0 && k % 2 == 1 && !last) continue; // grob: jedes zweite Glied reicht
            float bb = detail != 0 && !last ? m::min(1.0f, b + len[k] / total) : b;
            MK_Tube(md, detail == 0 ? 7 : 3, detail == 0 ? 8 : 5,
                [&](float t) { return float3(0.0f, 0.0f, a - 0.012f + (bb - a + 0.024f) * t); },
                [&](float t)
                {
                    float c = last ? std::sqrt(m::max(0.0f, 1.0f - std::pow(m::saturate((t - 0.3f) / 0.7f), 2.0f))) * MK_Cap(t, 0.1f) : MK_Cap(t, 0.07f);
                    float v = rr * (0.93f + 0.07f * std::sin(MK_Pi * t)) * c;
                    return float2(v, v);
                },
                MK_Mask(0, 0, 0, 1));
        }
    }

    static void MK_MandibleShape(MeshData& md, int detail, bool left)
    {
        // Dreieckige Klinge in der x-z-Ebene: Außenrand gebogen, Innenrand mit 7 Zähnen, Spitze nach innen.
        // Rechte Mandibel: innen = −x. Linke = gespiegelt.
        std::vector<float2> outline; // (x, z), gegen den Uhrzeigersinn von oben (y) gesehen
        const int nOuter = detail == 0 ? 10 : 4;
        // Außenrand: von der Basis außen (x 0,24, z 0) zur Spitze (x −0,30, z 1,0)
        for (int k = 0; k <= nOuter; k++)
        {
            float t = (float)k / nOuter;
            float x = 0.24f - 0.54f * t * t;
            float zz = std::sin(t * MK_Pi * 0.5f) * 1.0f;
            outline.push_back(float2(x, zz));
        }
        // Innenrand mit Zähnen zurück von der Spitze zur Basis innen (x −0,18, z 0,12)
        const int teeth = 7;
        float2 tip = outline.back();
        float2 baseIn(-0.18f, 0.12f);
        for (int k = 1; k <= teeth * 2; k++)
        {
            float t = (float)k / (teeth * 2);
            float2 p = tip + (baseIn - tip) * t;
            if (detail == 0 && k % 2 == 1)
            {
                // Zahn: ein Stück nach innen (−x) und zur Spitze hin
                p = p + float2(-0.06f * (1.0f - 0.5f * t), 0.02f);
            }
            outline.push_back(p);
        }
        outline.push_back(float2(0.03f, -0.02f)); // Gelenk
        const float th = 0.07f; // halbe Dicke
        const float4 mk = MK_Mask(0, 0, 0, 1);
        const float sx = left ? -1.0f : 1.0f;
        const int n = (int)outline.size();
        float2 c(0.0f, 0.0f);
        for (const float2& p : outline) c = c + p;
        c = c / (float)n;
        c = float2(0.0f, 0.35f); // Fächer-Mitte (Klinge ist um diesen Punkt sternförmig)
        uint32_t base = (uint32_t)md.pos.size();
        // obere Fläche (y = +th), untere (y = −th); Außenrand dünner zur Spitze
        for (int side = 0; side < 2; side++)
        {
            float y = side == 0 ? th : -th;
            uint32_t ci = md.Add(float3(c.x * sx, y * 0.8f, c.y), float2(0.5f, 0.5f), mk);
            uint32_t s0 = (uint32_t)md.pos.size();
            for (int k = 0; k < n; k++)
            {
                float taper = 1.0f - 0.6f * m::saturate(outline[k].y);
                md.Add(float3(outline[k].x * sx, y * taper, outline[k].y), float2(outline[k].x + 0.5f, outline[k].y), mk);
            }
            for (int k = 0; k < n; k++)
            {
                uint32_t a = s0 + k, b = s0 + (k + 1) % n;
                // Umriss läuft (von oben gesehen, Rechtssystem x/z) – Umlauf je nach Seite und Spiegelung
                bool up = side == 0;
                if (left) up = !up;
                if (up) md.Tri(ci, b, a); else md.Tri(ci, a, b);
            }
        }
        // Rand
        uint32_t top0 = base + 1, bot0 = base + 1 + n + 1;
        for (int k = 0; k < n; k++)
        {
            uint32_t a = top0 + k, b = top0 + (k + 1) % n, a2 = bot0 + k, b2 = bot0 + (k + 1) % n;
            if (!left) { md.Tri(a, b, a2); md.Tri(b, b2, a2); }
            else { md.Tri(a, a2, b); md.Tri(b, a2, b2); }
        }
    }

    // ------------------------------------------------------------------ Königin

    static void MK_QueenMesosomaShape(MeshData& md, int detail)
    {
        // Länge 0,175 (× Größe 1,8 ≈ 3,2 mm): kleiner Pronotum-Kragen, großes gewölbtes Mesoscutum (Flugmuskeln),
        // Scutellum als Buckel, Propodeum fällt steil ab. Seitlich die Ansätze der abgeworfenen Flügel.
        static const std::vector<MK_Key> keys = {
            {0.00f, 0.000f, 0.000f, 0.000f, 0.004f},
            {0.04f, 0.016f, 0.012f, 0.014f, 0.004f},
            {0.13f, 0.030f, 0.026f, 0.026f, 0.006f},
            {0.25f, 0.038f, 0.036f, 0.030f, 0.008f},
            {0.36f, 0.042f, 0.044f, 0.032f, 0.010f},  // Scutellum
            {0.44f, 0.044f, 0.040f, 0.033f, 0.010f},
            {0.62f, 0.047f, 0.050f, 0.034f, 0.010f},  // Mesoscutum
            {0.80f, 0.042f, 0.044f, 0.032f, 0.008f},
            {0.90f, 0.030f, 0.026f, 0.022f, 0.004f},  // Pronotum-Kragen
            {0.97f, 0.016f, 0.013f, 0.012f, 0.002f},
            {1.00f, 0.000f, 0.000f, 0.000f, 0.002f},
        };
        const float z0 = -0.105f, L = 0.175f;
        int rings = detail == 0 ? 50 : 14, segs = detail == 0 ? 40 : 12;
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                float hw = MK_Profile(keys, t, 0), ht = MK_Profile(keys, t, 1), hb = MK_Profile(keys, t, 2), cy = MK_Profile(keys, t, 3);
                float ca = std::cos(a), sa = std::sin(a);
                float x = hw * MK_SPow(ca, 2.0f / 2.3f);
                float y = cy + (sa > 0.0f ? ht : hb) * MK_SPow(sa, 2.0f / 2.2f);
                float groove = std::exp(-((t - 0.40f) / 0.012f) * ((t - 0.40f) / 0.012f)) + 0.7f * std::exp(-((t - 0.84f) / 0.012f) * ((t - 0.84f) / 0.012f));
                if (sa > 0.2f) y -= 0.0025f * groove * sa;
                return float3(x, y, z0 + L * t);
            },
            [&](float, float, float3) { return MK_Mask(0, 0, 0, 0); });
        // Flügelstummel: kleine flache Lappen, nach hinten gerichtet
        for (int sd = -1; sd <= 1; sd += 2)
            for (int w = 0; w < 2; w++)
            {
                float3 c((float)sd * 0.043f, 0.030f - 0.008f * w, (w == 0 ? 0.012f : -0.022f));
                MK_Ellipsoid(md, c, float3(0.007f, 0.0035f, 0.012f), detail == 0 ? 8 : 4, detail == 0 ? 10 : 6, MK_Mask(0, 0, 0, 1),
                             float3((float)sd * 0.5f, -0.1f, -1.0f), float3(0, 1, 0));
            }
        MK_Coxae(md, detail, 1.0f);
        if (detail == 0)
            for (int k = 0; k < 14; k++)
            {
                float t = 0.3f + 0.55f * MK_Hash01(91, k);
                float x = -0.03f + 0.06f * MK_Hash01(92, k);
                float y = 0.010f + MK_Profile(keys, t, 1) * 0.95f;
                MK_Hair(md, float3(x, y, z0 + L * t), float3(x * 2.0f, 1.0f, -0.3f), 0.008f + 0.004f * MK_Hash01(93, k), 0.0006f, 0.35f, float3(0, 0, -1));
            }
    }

    // ------------------------------------------------------------------ Ganze Ameise (Ferne)

    /// Stab-Teil (Einheitslänge entlang z) von a nach b einsetzen, Dicke thick.
    static void MK_Rod(MeshData& dst, const MeshData& unit, float3 a, float3 b, float thick, float3 up)
    {
        float3 d = b - a;
        float len = m::length(d);
        float3 dir = len > 1e-6f ? d / len : float3(0, 0, 1);
        float3 u = std::fabs(m::dot(dir, up)) > 0.95f ? m::cross(dir, float3(1, 0, 0)) : up;
        dst.Append(unit, a, dir, u, float3(thick, thick, m::max(len, 1e-4f)));
    }

    /// Ganze Arbeiterin als ein Mesh: Brust im Ursprung, Kopf vorne (+z), Füße auf y = −Ride.
    /// pose 0 = Dreifuß A vorne, 1 = Dreifuß B vorne, 2 = stehend; detail 1 = mittlere Entfernung, 2 = ganz fern.
    static MeshData MK_WholeAnt(int pose, int detail)
    {
        using AntSim::RigLayout;
        MeshData out;
        const int d = detail >= 2 ? 1 : detail; // Teile in grob
        const float3 up(0, 1, 0), fwd(0, 0, 1);
        if (detail >= 2)
        {
            // ganz fern: drei Ovale + Beine/Fühler als dünne Stäbe
            MK_Ellipsoid(out, float3(0, 0, AntSim::AntShape::HeadToThorax), float3(0.044f, 0.032f, 0.046f), 5, 8, MK_Mask(0, 0, 0, 0));
            MK_Ellipsoid(out, float3(0, 0.008f, 0.005f), float3(0.026f, 0.030f, 0.065f), 5, 8, MK_Mask(0, 0, 0, 0));
            MK_Ellipsoid(out, float3(0, 0, -AntSim::AntShape::ThoraxToGaster), float3(0.058f, 0.050f, 0.093f), 6, 8, MK_Mask(0, 0, 0, 0));
        }
        else
        {
            MeshData head, meso, pet, gas;
            MK_HeadShape(head, d, false); MK_MesosomaShape(meso, d); MK_PetioleShape(pet, d); MK_GasterShape(gas, d, 1.0f, 0.9f, 1.0f);
            out.Append(head, float3(0, 0, AntSim::AntShape::HeadToThorax), fwd, up, float3(1.0f));
            out.Append(meso, float3(0.0f), fwd, up, float3(1.0f));
            out.Append(pet, float3(0.0f, 0.004f, -0.068f), fwd, up, float3(1.0f));
            out.Append(gas, float3(0, 0, -AntSim::AntShape::ThoraxToGaster), fwd, up, float3(1.0f));
        }
        MeshData femur, tibia, scape, funic, mandL, mandR;
        MK_FemurShape(femur, 1); MK_TibiaShape(tibia, 1); MK_ScapeShape(scape, 1); MK_FuniculusShape(funic, 1);
        MK_MandibleShape(mandL, 1, true); MK_MandibleShape(mandR, 1, false);
        if (detail >= 2)
        {
            // noch gröber: Stäbe als 3-seitige Röhren
            femur = MeshData(); tibia = MeshData(); scape = MeshData(); funic = MeshData();
            auto thin = [](MeshData& md) { MK_Tube(md, 1, 3, [](float t) { return float3(0, 0, t); }, [](float) { return float2(0.5f, 0.5f); }, MK_Mask(0, 0, 0, 1)); };
            thin(femur); thin(tibia); thin(scape); thin(funic);
        }
        float3 j[AntSim::RigLayout::JointsPerAnt];
        RestJoints(pose, 1.0f, j);
        for (int k = 0; k < RigLayout::Legs; k++)
        {
            MK_Rod(out, femur, j[k * 3], j[k * 3 + 1], 0.016f, up);
            MK_Rod(out, tibia, j[k * 3 + 1], j[k * 3 + 2], 0.011f, up);
        }
        for (int sd = 0; sd < 2; sd++)
        {
            int ab = RigLayout::Legs * 3 + sd * 3;
            MK_Rod(out, scape, j[ab], j[ab + 1], 0.010f, up);
            MK_Rod(out, funic, j[ab + 1], j[ab + 2], 0.011f, up);
        }
        const float3 headC(0, 0, AntSim::AntShape::HeadToThorax);
        if (detail < 2)
            for (int sd = -1; sd <= 1; sd += 2)
            {
                float3 root = headC + fwd * 0.036f + float3((float)sd * 0.020f, 0, 0) - up * 0.012f;
                float3 dir = m::normalizesafe(fwd - up * 0.15f, fwd);
                out.Append(sd < 0 ? mandL : mandR, root, dir, up, float3(0.038f));
            }
        return out;
    }

    // ------------------------------------------------------------------ Brut, Honig, Krümel

    static void MK_LarvaShape(MeshData& md, int detail)
    {
        // C-förmig gekrümmt (Kopf vorne unten eingerollt), 13 Ringe, hinten dick, vorne schmaler Hals mit Kopf.
        const float R = 0.30f;
        auto center = [&](float t)
        {
            float ang = (-0.55f + 1.35f * t) * MK_Pi; // von hinten unten über den Rücken nach vorne unten
            return float3(0.0f, R * std::sin(ang) * 0.85f + 0.05f, R * std::cos(ang) * 1.05f) * -1.0f + float3(0.0f, 0.1f, 0.0f);
        };
        static const std::vector<MK_Key> r = { {0.0f, 0.18f, 0, 0, 0}, {0.15f, 0.25f, 0, 0, 0}, {0.45f, 0.27f, 0, 0, 0}, {0.75f, 0.20f, 0, 0, 0}, {0.92f, 0.12f, 0, 0, 0}, {1.0f, 0.09f, 0, 0, 0} };
        const int rings = detail == 0 ? 60 : 16, segs = detail == 0 ? 20 : 10;
        // Darm-Maske: Mitte des Körpers, Rückenseite
        std::vector<float3> cs;
        MK_Tube(md, rings, segs, center,
            [&](float t)
            {
                float c = MK_Cap(t, 0.06f);
                float ring = 1.0f - 0.07f * std::pow(std::fabs(std::cos(13.0f * MK_Pi * t)), 5.0f); // Segmentfurchen
                float v = MK_Profile(r, t, 0) * c * ring;
                return float2(v, v * 0.95f);
            },
            MK_Mask(0, 0, 0, 0), float3(1, 0, 0));
        // Darm: Ecken in der Körpermitte markieren (nachträglich über t im UV)
        for (size_t i = 0; i < md.uv.size(); i++)
        {
            float t = md.uv[i].y;
            md.col[i].x = MK_Smooth(0.12f, 0.3f, t) * MK_Smooth(0.75f, 0.55f, t);
        }
        // Kopfkapsel
        float3 hc = center(1.0f);
        float3 hd = m::normalizesafe(center(1.0f) - center(0.96f), float3(0, -1, 0));
        MK_Ellipsoid(md, hc + hd * 0.02f, float3(0.075f, 0.07f, 0.06f), detail == 0 ? 8 : 4, detail == 0 ? 12 : 6, MK_Mask(0, 0, 0, 1), hd, float3(1, 0, 0));
        if (detail == 0)
            for (int k = 0; k < 14; k++)
            {
                float t = 0.15f + 0.7f * MK_Hash01(101, k);
                float3 c = center(t);
                float3 n = m::normalizesafe(c - float3(0.0f, 0.1f, 0.0f), float3(0, 1, 0));
                float3 o = m::normalizesafe(n + float3((MK_Hash01(102, k) - 0.5f) * 1.2f, 0, 0), n);
                MK_Hair(md, c + o * MK_Profile(r, t, 0) * 0.95f, o, 0.07f, 0.006f, 1.2f, float3(0, 0, 1));
            }
    }

    static void MK_CocoonShape(MeshData& md, int detail)
    {
        // Länge 1 (z −0,5 … 0,5), Durchmesser ~0,38, Seidenhülle leicht unregelmäßig; Kotfleck hinten (z < 0).
        const int rings = detail == 0 ? 36 : 12, segs = detail == 0 ? 28 : 10;
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                float z = -0.5f + t;
                float prof = std::sqrt(m::max(0.0f, 1.0f - std::pow(std::fabs(2.0f * z), 2.4f)));
                float r = 0.19f * prof * (1.0f + 0.04f * (t - 0.5f));
                float bump = 1.0f + 0.010f * std::sin(a * 5.0f + t * 17.0f) * std::sin(t * 23.0f + a * 3.0f); // Seide: nur leicht uneben
                return float3(r * bump * std::cos(a), r * bump * std::sin(a) * 0.96f, z);
            },
            [&](float t, float a, float3) { float spot = MK_Smooth(0.1f, 0.03f, t) * (0.6f + 0.4f * std::cos(a * 2.0f + 1.0f)); return MK_Mask(spot, 0, 0, 0); });
    }

    static void MK_HoneyShape(MeshData& md, int detail)
    {
        // Kugelkappe mit Grundradius 1 und Höhe 1 (wird flach skaliert), plus Boden
        const int rings = detail == 0 ? 20 : 8, segs = detail == 0 ? 40 : 16;
        // Kappe als Gitter: t von Rand (0) zur Spitze (1), Winkel von +x über... (Achse +y: von +z nach +x)
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                float phi = (1.0f - t) * 0.5f * MK_Pi; // 0 = Spitze, π/2 = Rand
                float r = std::sin(phi);
                float y = std::cos(phi);
                // am Rand etwas steiler (Randwinkel), oben flacher
                y = std::pow(m::max(y, 0.0f), 0.8f);
                return float3(r * std::sin(a), y, r * std::cos(a));
            },
            [&](float, float, float3) { return MK_Mask(0, 0, 0, 0); });
        uint32_t c = md.Add(float3(0, 0, 0), float2(0.5f, 0.0f), MK_Mask(0, 0, 0, 0));
        uint32_t s0 = (uint32_t)md.pos.size();
        for (int s = 0; s < segs; s++)
        {
            float a = 2.0f * MK_Pi * s / segs;
            md.Add(float3(std::sin(a), 0.0f, std::cos(a)), float2(0, 0), MK_Mask(0, 0, 0, 0));
        }
        for (int s = 0; s < segs; s++) md.Tri(c, s0 + (s + 1) % segs, s0 + s);
    }

    static void MK_GrainShape(MeshData& md, int detail)
    {
        AntSim::SandVisuals::MeshData cr = AntSim::SandVisuals::Crumb(3, detail == 0 ? 20 : 8);
        uint32_t base = (uint32_t)md.pos.size();
        for (int i = 0; i < cr.VertexCount(); i++)
        {
            float3 p(cr.positions[i * 3], cr.positions[i * 3 + 1], cr.positions[i * 3 + 2]);
            float2 t = cr.uvs.size() >= (size_t)(i * 2 + 2) ? float2(cr.uvs[i * 2], cr.uvs[i * 2 + 1]) : float2(0, 0);
            md.Add(p, t, MK_Mask(0, 0, 0, 0));
        }
        for (size_t k = 0; k + 2 < cr.triangles.size(); k += 3)
            md.Tri(base + (uint32_t)cr.triangles[k], base + (uint32_t)cr.triangles[k + 1], base + (uint32_t)cr.triangles[k + 2]);
    }

    // ------------------------------------------------------------------ Umgebung: Läuse, Beute, Kot, Schimmel, Flügel

    static void MK_AphidShape(MeshData& md, int detail)
    {
        // Aphis fabae, ungeflügelte Erwachsene ~2 mm: birnenförmiger Hinterleib, kleiner Kopf vorne, zwei
        // Siphonen (Röhrchen) oben hinten, Cauda (Schwänzchen), 6 dünne Beine, Fühler nach hinten über den Rücken.
        const int rings = detail == 0 ? 18 : 8, segs = detail == 0 ? 16 : 8;
        MK_Tube(md, rings, segs, [](float t) { return float3(0.0f, 0.02f * std::sin(MK_Pi * t), -0.48f + 0.86f * t); },
            [](float t)
            {
                // hinten dick (Hinterleib), vorne schmal (Brust/Kopf)
                float w = 0.36f * std::pow(std::sin(MK_Pi * m::min(1.0f, t * 0.85f + 0.08f)), 0.7f) * (1.15f - 0.55f * t);
                float c = MK_Cap(t, 0.12f);
                return float2(w * c, w * 0.82f * c);
            }, MK_Mask(0, 0, 0, 0));
        // Kopf mit Augen
        MK_Ellipsoid(md, float3(0.0f, 0.01f, 0.40f), float3(0.12f, 0.10f, 0.09f), detail == 0 ? 8 : 4, detail == 0 ? 10 : 6, MK_Mask(0, 0, 0, 0));
        for (int sd = -1; sd <= 1; sd += 2)
            MK_Ellipsoid(md, float3(0.10f * sd, 0.04f, 0.40f), float3(0.035f), 4, 6, MK_Mask(0, 1, 0, 0));
        const int tr = detail == 0 ? 5 : 2, ts = detail == 0 ? 8 : 3;
        // Siphonen
        for (int sd = -1; sd <= 1; sd += 2)
            MK_Tube(md, tr, ts, [sd](float t) { return float3(0.12f * sd + 0.04f * sd * t, 0.20f + 0.12f * t, -0.30f - 0.16f * t); },
                [](float t) { float v = 0.024f * (1.0f - 0.3f * t) * MK_Cap(t, 0.15f); return float2(v, v); }, MK_Mask(0, 0, 0, 0));
        // Cauda
        MK_Tube(md, tr, ts, [](float t) { return float3(0.0f, 0.03f + 0.03f * t, -0.42f - 0.13f * t); },
            [](float t) { float v = 0.035f * MK_Cap(t, 0.3f); return float2(v, v * 0.8f); }, MK_Mask(0, 0, 0, 0));
        // Beine: Hüfte unten an der Brust, Knie nach außen oben, Fuß am Boden. Schenkel schwarz, Schiene gelbbraun (Maske A), Fuß dunkel
        for (int k = 0; k < 3; k++)
            for (int sd = -1; sd <= 1; sd += 2)
            {
                // Die Läuse sitzen am runden Stängel (Radius ~0,69 Körperlängen): seitlich liegt er 0,13 tiefer als unter dem Bauch
                float z0 = 0.22f - 0.18f * k, zf = z0 + (k == 0 ? 0.12f : k == 1 ? 0.0f : -0.16f);
                float3 hip(0.08f * sd, -0.12f, z0), knee(0.34f * sd, -0.02f, (z0 + zf) * 0.5f), foot(0.38f * sd, -0.42f, zf);
                const float3 ankle = m::lerp(knee, foot, 0.72f);
                MK_Tube(md, tr, ts, [&](float t) { return m::lerp(hip, knee, t); },
                    [](float t) { float v = (0.016f - 0.004f * t) * m::max(0.6f, MK_Cap(t, 0.10f)); return float2(v, v); }, MK_Mask(0, 0, 0, 0.15f));
                MK_Tube(md, tr, ts, [&](float t) { return m::lerp(knee, ankle, t); },
                    [](float t) { float v = (0.0105f - 0.002f * t) * m::max(0.7f, MK_Cap(t, 0.08f)); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
                MK_Tube(md, tr, ts, [&](float t) { return m::lerp(ankle, foot, t); },
                    [](float t) { float v = 0.0085f * m::max(0.7f, MK_Cap(t, 0.10f)); return float2(v, v); }, MK_Mask(0, 0, 0, 0.1f));
            }
        // Fühler: vom Kopf nach hinten-außen über den Rücken
        for (int sd = -1; sd <= 1; sd += 2)
            MK_Tube(md, detail == 0 ? 8 : 3, ts, [sd](float t)
                {
                    float a = t * 1.9f;
                    return float3(sd * (0.06f + 0.22f * std::sin(a * 0.8f)), 0.08f + 0.14f * std::sin(a), 0.44f + 0.10f * std::cos(a) - 0.12f - 0.32f * t);
                },
                [](float t) { float v = (0.012f - 0.007f * t) * MK_Cap(t, 0.04f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
    }

    // ------------------------------------------------------------------ Futterinsekten

    /// Fruchtfliege (Drosophila melanogaster) in Länge 1: Ursprung in der Brust, die Füße stehen später bei y = −0,27.
    static void MK_FlyBodyShape(MeshData& md, int detail)
    {
        const int rings = detail == 0 ? 20 : 8, segs = detail == 0 ? 20 : 8;
        const float4 plain = MK_Mask(0, 0, 0, 0);
        // Brust: hoch gewölbt, vorne steiler; dahinter das Schildchen
        MK_Grid(md, rings, segs, [](float t, float a)
            {
                float z = -1.0f + 2.0f * t, r = std::sqrt(m::max(0.0f, 1.0f - z * z));
                float top = std::sin(a) > 0.0f ? 1.10f : 0.92f;
                return float3(0.168f * r * std::cos(a), 0.01f + 0.170f * top * r * std::sin(a), 0.10f + 0.205f * z);
            },
            [](float, float a, float3 p) // vier feine dunkle Längsstreifen auf dem Rücken
            {
                float st = std::fabs(std::fabs(p.x) - 0.045f) < 0.012f && std::sin(a) > 0.5f ? 0.35f : 0.0f;
                return MK_Mask(st, 0, 0, 0);
            });
        MK_Ellipsoid(md, float3(0.0f, 0.115f, -0.095f), float3(0.085f, 0.042f, 0.065f), rings / 2, segs / 2 + 4, plain);
        // Hinterleib: eiförmig, hängt leicht, 5 Platten mit dunklem Hinterrand
        MK_Grid(md, detail == 0 ? 44 : 14, segs, [](float t, float a)
            {
                float u = 1.0f - t; // 0 = vorne
                float w = 0.170f * std::pow(m::max(0.0f, std::sin(MK_Pi * m::min(1.0f, 0.16f + 0.84f * std::pow(m::max(0.0f, u), 1.15f)))), 0.62f) * MK_Cap(t, 0.07f);
                float step = 1.0f + 0.030f * (m::frac(u * 5.4f) - 0.5f) * (u < 0.92f ? 1.0f : 0.0f); // Platten überlappen
                return float3(w * step * std::cos(a), -0.01f - 0.085f * u * u + 0.92f * w * step * std::sin(a), -0.06f - 0.46f * u);
            },
            [](float t, float a, float3)
            {
                float u = 1.0f - t, f = m::frac(u * 5.4f), back = MK_Smooth(-0.35f, 0.25f, std::sin(a));
                float band = m::max(MK_Smooth(0.55f, 0.75f, f), MK_Smooth(0.72f, 0.88f, u) * 0.8f);
                return MK_Mask(band * back, 0, 0, 0);
            });
        // Kopf: breiter als lang, große Facettenaugen an den Seiten, Rüssel unten
        MK_Ellipsoid(md, float3(0.0f, 0.005f, 0.350f), float3(0.130f, 0.128f, 0.078f), rings / 2 + 4, segs, plain);
        for (int sd = -1; sd <= 1; sd += 2)
        {
            MK_Ellipsoid(md, float3(0.108f * sd, 0.018f, 0.345f), float3(0.062f, 0.108f, 0.084f), detail == 0 ? 14 : 6, detail == 0 ? 16 : 6, MK_Mask(0, 1, 0, 0));
            // Fühler: kurzes, rundes Endglied mit Fiederborste
            MK_Ellipsoid(md, float3(0.030f * sd, 0.000f, 0.432f), float3(0.019f, 0.036f, 0.018f), 6, 8, MK_Mask(0, 0, 0, 1));
            // Schwingkölbchen hinter dem Flügelgelenk
            MK_Ellipsoid(md, float3(0.175f * sd, 0.030f, -0.055f), float3(0.018f, 0.018f, 0.030f), 5, 6, MK_Mask(0, 0, 0, 1));
        }
        MK_Tube(md, 6, 8, [](float t) { return float3(0.0f, -0.09f - 0.075f * t, 0.375f + 0.02f * t); },
            [](float t) { float v = (0.038f - 0.008f * t) * MK_Cap(t, 0.2f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
        if (detail != 0) return;
        for (int sd = -1; sd <= 1; sd += 2)
        {
            MK_Hair(md, float3(0.034f * sd, 0.012f, 0.445f), float3(0.9f * sd, 0.35f, 0.6f), 0.085f, 0.0022f);
            for (int k = 0; k < 3; k++) MK_Hair(md, float3((0.055f + 0.016f * k) * sd, 0.022f + 0.006f * k, 0.462f + 0.008f * k), float3(0.4f * sd, 1.0f, 0.2f), 0.028f, 0.0016f);
        }
        // Große Borsten nach hinten geneigt: Stirn, Rücken, Schildchen; dazu feine Härchen
        for (int sd = -1; sd <= 1; sd += 2)
        {
            for (int k = 0; k < 3; k++) MK_Hair(md, float3((0.030f + 0.018f * k) * sd, 0.120f - 0.004f * k, 0.375f - 0.022f * k), float3(0.25f * sd, 1.0f, 0.25f - 0.5f * k), 0.075f, 0.0034f, 0.3f, float3(0, 0, -1));
            for (int k = 0; k < 4; k++) MK_Hair(md, float3(0.072f * sd, 0.182f - 0.012f * std::fabs((float)k - 1.0f), 0.19f - 0.075f * k), float3(0.18f * sd, 0.85f, -0.75f), 0.10f + 0.012f * k, 0.0038f, 0.4f, float3(0, 0, -1));
            MK_Hair(md, float3(0.050f * sd, 0.140f, -0.125f), float3(0.15f * sd, 0.55f, -1.0f), 0.16f, 0.0042f, 0.3f, float3(0, -1, 0));
            MK_Hair(md, float3(0.022f * sd, 0.140f, -0.150f), float3(-0.12f * sd, 0.45f, -1.0f), 0.15f, 0.0042f, 0.3f, float3(0, -1, 0));
        }
        for (int k = 0; k < 90; k++)
        {
            float a = MK_Pi * (0.08f + 0.84f * MK_Hash01(71, (uint32_t)k)), z = -0.85f + 1.6f * MK_Hash01(72, (uint32_t)k);
            float r = std::sqrt(1.0f - z * z);
            float3 n(0.168f * r * std::cos(a), 0.187f * r * std::sin(a), 0.205f * z);
            MK_Hair(md, float3(n.x, n.y + 0.01f, n.z + 0.10f), n + float3(0, 0, -0.22f), 0.026f, 0.0016f);
        }
        for (int k = 0; k < 110; k++)
        {
            float a = MK_Pi * (-0.1f + 1.2f * MK_Hash01(73, (uint32_t)k)), u = 0.1f + 0.84f * MK_Hash01(74, (uint32_t)k);
            float w = 0.166f * std::pow(m::max(0.0f, std::sin(MK_Pi * m::min(1.0f, 0.16f + 0.84f * std::pow(m::max(0.0f, u), 1.15f)))), 0.62f);
            float3 n(std::cos(a), std::sin(a), 0.0f);
            MK_Hair(md, float3(w * n.x, -0.01f - 0.085f * u * u + 0.92f * w * n.y, -0.06f - 0.46f * u), n + float3(0, 0, -1.6f), 0.034f, 0.0018f);
        }
    }

    static void MK_InsectFemurShape(MeshData& md, int detail)
    {
        MK_Tube(md, detail == 0 ? 10 : 4, detail == 0 ? 8 : 5, [](float t) { return float3(0.0f, 0.0f, -0.02f + 1.04f * t); },
            [](float t) { float v = (0.34f + 0.16f * std::sin(MK_Pi * std::pow(t, 0.8f))) * MK_Cap(t, 0.08f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
        if (detail == 0)
            for (int k = 0; k < 5; k++) MK_Hair(md, float3(0.0f, 0.42f, 0.15f + 0.17f * k), float3(0.8f * (MK_Hash01(81, (uint32_t)k) - 0.5f), 1.0f, 0.8f), 0.5f, 0.03f, 0.0f, float3(0, 1, 0), 7.0f);
    }

    static void MK_InsectTibiaShape(MeshData& md, int detail)
    {
        // Schiene bis 0,55, dann 5 Fußglieder, am Ende zwei Krallen
        MK_Tube(md, detail == 0 ? 8 : 3, detail == 0 ? 7 : 4, [](float t) { return float3(0.0f, 0.0f, -0.02f + 0.58f * t); },
            [](float t) { float v = (0.26f + 0.08f * t) * MK_Cap(t, 0.08f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
        static const float at[6] = { 0.55f, 0.73f, 0.82f, 0.89f, 0.95f, 1.0f };
        for (int k = 0; k < (detail == 0 ? 5 : 1); k++)
        {
            float z0 = at[k], z1 = detail == 0 ? at[k + 1] : 1.0f;
            MK_Tube(md, 4, detail == 0 ? 6 : 4, [&](float t) { return float3(0.0f, 0.0f, z0 + (z1 - z0) * t); },
                [&](float t) { float v = (0.17f + 0.05f * t) * MK_Cap(t, 0.2f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
        }
        if (detail != 0) return;
        for (int sd = -1; sd <= 1; sd += 2) MK_Hair(md, float3(0.05f * sd, 0.0f, 0.99f), float3(0.7f * sd, -0.2f, 0.7f), 0.30f, 0.06f, 0.4f, float3(0, -1, 0), 7.0f);
        for (int k = 0; k < 8; k++)
        {
            float a = 2.4f * k;
            MK_Hair(md, float3(0.28f * std::cos(a), 0.28f * std::sin(a), 0.08f + 0.055f * k), float3(std::cos(a), std::sin(a), 1.2f), 0.40f, 0.03f, 0.0f, float3(0, 1, 0), 7.0f);
        }
    }

    static void MK_FlyWingShape(MeshData& md, int detail)
    {
        // Umriss und Adern nach Drosophila: Vorderrand (Costa), Längsadern L2–L5, zwei Queradern. Eine Lage, beidseitig.
        const int nl = detail == 0 ? 72 : 10, nw = detail == 0 ? 44 : 4;
        auto front = [](float t) { return 0.055f + 0.115f * std::sqrt(m::saturate(t * 3.0f)) * std::sqrt(m::max(0.0f, 1.0f - std::pow(t, 5.0f))) - 0.10f * std::pow(t, 6.0f) - 0.055f * (1.0f - m::saturate(t * 6.0f)); };
        auto back = [](float t) { return -0.30f * std::pow(m::max(0.0f, std::sin(MK_Pi * std::pow(m::min(1.0f, t * 0.965f + 0.02f), 0.72f))), 0.62f); };
        auto line = [](float x, float at, float w) { return MK_Smooth(w, 0.35f * w, std::fabs(x - at)); };
        uint32_t base = (uint32_t)md.pos.size();
        for (int i = 0; i <= nl; i++)
        {
            float t = (float)i / nl;
            float f = front(t), b = m::min(f - 0.004f, back(t));
            for (int j = 0; j <= nw; j++)
            {
                float v = (float)j / nw, x = m::lerp(f, b, v);
                const float w = 0.0125f, s = m::saturate((t - 0.10f) / 0.9f);
                float vein = MK_Smooth(0.06f, 0.0f, v);                                                 // Costa
                if (t > 0.08f)
                {
                    vein = m::max(vein, line(x, m::lerp(0.025f, 0.135f, std::pow(s, 0.8f)), w));        // L2
                    vein = m::max(vein, line(x, m::lerp(0.015f, 0.030f, s) + 0.02f * std::sin(MK_Pi * s), w)); // L3
                    vein = m::max(vein, line(x, m::lerp(-0.005f, -0.095f, std::pow(s, 1.1f)), w));      // L4
                    if (s < 0.72f) vein = m::max(vein, line(x, m::lerp(-0.020f, -0.255f, std::pow(s / 0.72f, 1.2f)), w)); // L5
                    float l3 = m::lerp(0.015f, 0.030f, s) + 0.02f * std::sin(MK_Pi * s), l4 = m::lerp(-0.005f, -0.095f, std::pow(s, 1.1f));
                    float l5 = m::lerp(-0.020f, -0.255f, std::pow(m::min(1.0f, s / 0.72f), 1.2f));
                    if (x < l3 && x > l4) vein = m::max(vein, line(t, 0.46f, 0.012f));                  // vordere Querader
                    if (x < l4 && x > l5) vein = m::max(vein, line(t, 0.66f, 0.012f));                  // hintere Querader
                }
                float y = 0.018f * std::sin(MK_Pi * v) + 0.012f * std::sin(MK_Pi * t);                   // leicht gewölbt
                md.Add(float3(x, y, -t), float2(v, t), MK_Mask(0.75f * m::saturate(vein), 0, 0, 0));
            }
        }
        const int row = nw + 1;
        for (int i = 0; i < nl; i++)
            for (int j = 0; j < nw; j++)
            {
                uint32_t a0 = base + i * row + j, a1 = a0 + 1, b0 = a0 + row, b1 = b0 + 1;
                md.Tri(a0, a1, b0); md.Tri(a1, b1, b0);
            }
    }

    /// Gelenkhaut: Halbkugel um das vordere Gelenk, steckt im Ring davor. In Kurven sieht man außen sie statt einer Lücke.
    static void MK_WormJoint(MeshData& md, int detail)
    {
        MK_Grid(md, detail == 0 ? 10 : 4, detail == 0 ? 40 : 8, [](float t, float a)
            {
                const float w = 0.5f * MK_Pi * t, v = 0.955f * std::cos(w) + 0.001f;
                return float3(v * std::cos(a), 0.92f * v * std::sin(a), 0.5f + 0.78f * std::sin(w));
            },
            [](float, float, float3) { return MK_Mask(0.22f, 0, 0, 0); });
    }

    static void MK_WormRingShape(MeshData& md, int detail)
    {
        // Ring des Mehlwurms: glattes Rohr, Hinterrand dunkler und leicht wulstig (Maske R), Bauch heller
        MK_Grid(md, detail == 0 ? 20 : 5, detail == 0 ? 40 : 8, [](float t, float a)
            {
                float v = (0.975f + 0.025f * std::sin(MK_Pi * t)) * std::sqrt(MK_Cap(t, 0.05f));
                return float3(v * std::cos(a), 0.92f * v * std::sin(a), -0.56f + 1.12f * t);
            },
            [](float t, float a, float3) { return MK_Mask(m::saturate(MK_Smooth(0.24f, 0.09f, t) * (0.65f + 0.35f * std::sin(a))), 0, 0, 0); });
        MK_WormJoint(md, detail);
    }

    static void MK_WormHeadShape(MeshData& md, int detail)
    {
        MK_Ellipsoid(md, float3(0, -0.02f, 0.30f), float3(0.86f, 0.74f, 0.62f), detail == 0 ? 12 : 5, detail == 0 ? 16 : 8, MK_Mask(0.35f, 0, 0, 0));
        for (int sd = -1; sd <= 1; sd += 2)
        {
            MK_Ellipsoid(md, float3(0.32f * sd, -0.34f, 0.80f), float3(0.20f, 0.16f, 0.22f), 6, 8, MK_Mask(1, 0, 0, 0)); // Kiefer
            MK_Tube(md, 5, 6, [sd](float t) { return float3((0.55f + 0.35f * t) * sd, 0.10f, 0.66f + 0.45f * t); }, [](float t) { float v = 0.09f * MK_Cap(t, 0.2f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
        }
    }

    static void MK_WormTailShape(MeshData& md, int detail)
    {
        // Hinterende: rund zulaufend, dunkle Spitze mit zwei kleinen Dornen, wie beim echten Mehlwurm nach oben gezogen
        MK_Grid(md, detail == 0 ? 16 : 6, detail == 0 ? 20 : 8, [](float t, float a)
            {
                float v = std::sqrt(m::max(0.0f, 1.0f - std::pow(1.0f - t, 2.4f))) * (t > 0.95f ? std::sqrt(MK_Cap(t, 0.05f)) : 1.0f);
                return float3(v * std::cos(a), 0.92f * v * std::sin(a) + 0.22f * (1.0f - t) * (1.0f - t), -0.70f + 1.26f * t);
            },
            [](float t, float, float3) { return MK_Mask(0.75f * MK_Smooth(0.30f, 0.02f, t), 0, 0, 0); });
        MK_WormJoint(md, detail);
        for (int sd = -1; sd <= 1; sd += 2)
            MK_Tube(md, 5, 6, [sd](float t) { return float3(0.16f * sd, 0.24f + 0.10f * t, -0.62f - 0.18f * t); }, [](float t) { float v = 0.07f * (1.0f - 0.8f * t) * MK_Cap(t, 0.15f); return float2(v, v); }, MK_Mask(1, 0, 0, 0));
    }

    static void MK_CricketBodyShape(MeshData& md, int detail)
    {
        // Kleine Grille (Nymphe): großer runder Kopf, sattelförmiger Halsschild, geringelter Hinterleib, zwei Cerci
        const int rings = detail == 0 ? 20 : 8, segs = detail == 0 ? 20 : 8;
        MK_Grid(md, detail == 0 ? 40 : 14, detail == 0 ? 48 : 14, [](float t, float a)
            {
                float z = -1.0f + 2.0f * t, r = std::sqrt(m::max(0.0f, 1.0f - z * z));
                return float3(0.125f * r * std::cos(a), 0.01f + 0.135f * r * std::sin(a), 0.40f + 0.095f * z);
            },
            [](float, float, float3 p) // dunkle Querbinden zwischen den Augen, Flecken auf der Stirn
            {
                float y = p.y - 0.01f;
                float band = m::max(MK_Smooth(0.034f, 0.004f, std::fabs(y - 0.055f)), MK_Smooth(0.030f, 0.0f, std::fabs(y - 0.0f)) * 0.55f);
                float lines = 0.6f * MK_Smooth(0.0f, 1.0f, std::sin(60.0f * p.x + 1.57f)) * MK_Smooth(0.07f, 0.11f, y);
                return MK_Mask(m::saturate(0.12f + 0.75f * m::max(band, lines)), 0, 0, 0);
            });
        for (int sd = -1; sd <= 1; sd += 2)
        {
            MK_Ellipsoid(md, float3(0.108f * sd, 0.045f, 0.415f), float3(0.030f, 0.046f, 0.040f), 8, 10, MK_Mask(1, 1, 0, 0));
            MK_Tube(md, 8, 6, [sd](float t) { return float3((0.045f + 0.09f * t) * sd, -0.02f + 0.03f * t, -0.47f - 0.22f * t); }, [](float t) { float v = 0.012f * (1.0f - 0.7f * t) * MK_Cap(t, 0.1f); return float2(v, v); }, MK_Mask(0, 0, 0, 1)); // Cerci
            MK_Tube(md, 6, 6, [sd](float t) { return float3(0.05f * sd, -0.09f - 0.07f * t, 0.45f - 0.02f * t); }, [](float t) { float v = 0.013f * MK_Cap(t, 0.2f); return float2(v, v); }, MK_Mask(0, 0, 0, 1)); // Taster
        }
        MK_Grid(md, rings, segs, [](float t, float a) // Halsschild
            {
                float w = 0.142f * MK_Cap(t, 0.10f) * (1.0f - 0.05f * std::cos(2.0f * MK_Pi * t));
                return float3(w * std::cos(a), 0.012f + 0.92f * w * std::sin(a), 0.13f + 0.215f * t);
            },
            [](float t, float a, float3 p) { return MK_Mask(m::saturate(MK_Smooth(0.12f, 0.02f, t) + 0.45f * MK_Smooth(0.55f, 0.9f, std::sin(3.0f * a + 14.0f * p.z))), 0, 0, 0); });
        MK_Grid(md, detail == 0 ? 60 : 16, segs, [](float t, float a) // Hinterleib mit 9 Ringen
            {
                float u = 1.0f - t, f = m::frac(u * 9.0f);
                float w = 0.138f * (1.0f - 0.62f * std::pow(m::max(0.0f, u), 2.6f)) * MK_Cap(t, 0.05f) * (1.0f + 0.05f * (f - 0.5f));
                return float3(w * std::cos(a), 0.005f - 0.03f * u + 0.95f * w * std::sin(a), 0.16f - 0.66f * u);
            },
            [](float t, float a, float3 p)
            {
                float f = m::frac((1.0f - t) * 9.0f), back = MK_Smooth(-0.2f, 0.3f, std::sin(a));
                float mid = MK_Smooth(0.022f, 0.010f, std::fabs(p.x)) * back;  // helle Mittellinie
                return MK_Mask(m::saturate((0.35f + 0.65f * MK_Smooth(0.5f, 0.85f, f)) * back - mid), 0, 0, 0);
            });
    }

    static void MK_PreyShape(MeshData& md, int detail)
    {
        // Tote Fruchtfliege im Kiefer einer Ameise: gleicher Körper, die Beine sind über dem Bauch angezogen
        MK_FlyBodyShape(md, detail);
        const int tr = detail == 0 ? 6 : 3, ts = detail == 0 ? 6 : 3;
        for (int k = 0; k < 3; k++)
            for (int sd = -1; sd <= 1; sd += 2)
            {
                float z0 = 0.20f - 0.09f * k;
                float3 hip(0.07f * sd, -0.13f, z0), knee(0.17f * sd, -0.30f, z0 + 0.09f - 0.10f * k), foot(0.03f * sd, -0.27f, z0 - 0.04f - 0.05f * k);
                MK_Tube(md, tr, ts, [&](float t) { return m::lerp(hip, knee, t); }, [](float t) { float v = 0.020f * MK_Cap(t, 0.1f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
                MK_Tube(md, tr, ts, [&](float t) { return m::lerp(knee, foot, t); }, [](float t) { float v = 0.012f * MK_Cap(t, 0.1f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
            }
    }

    static void MK_FecesShape(MeshData& md, int detail)
    {
        // flacher, unregelmäßiger Fleck (Radius 1 in x/z, Höhe ~0,08), leicht gewölbt; Rand ausgefranst
        const int rings = detail == 0 ? 6 : 3, segs = detail == 0 ? 28 : 12;
        uint32_t c = md.Add(float3(0.0f, 0.08f, 0.0f), float2(0.5f, 0.5f), MK_Mask(1, 0, 0, 0));
        std::vector<uint32_t> prev;
        for (int r = 1; r <= rings; r++)
        {
            float t = (float)r / rings;
            std::vector<uint32_t> cur;
            for (int sg = 0; sg < segs; sg++)
            {
                float a = 2.0f * MK_Pi * sg / segs;
                float wob = 0.86f + 0.10f * std::sin(2.0f * a + 1.3f) + 0.06f * std::cos(3.0f * a + 0.4f) + 0.03f * MK_Hash01(31, (uint32_t)sg);
                float rr = t * wob;
                float y = 0.08f * (1.0f - t * t);
                cur.push_back(md.Add(float3(rr * std::sin(a), y, rr * std::cos(a)), float2(0.5f + 0.5f * rr * std::sin(a), 0.5f + 0.5f * rr * std::cos(a)), MK_Mask(1.0f - t * 0.6f, 0, 0, 0)));
            }
            for (int sg = 0; sg < segs; sg++)
            {
                int n = (sg + 1) % segs;
                // Umlauf wie MK_Ellipsoid (Oberseite zeigt nach +y)
                if (r == 1) md.Tri(c, cur[sg], cur[n]);
                else { md.Tri(prev[sg], cur[n], prev[n]); md.Tri(prev[sg], cur[sg], cur[n]); }
            }
            prev = cur;
        }
    }

    static void MK_MoldShape(MeshData& md, int detail)
    {
        // Schimmelrasen (z. B. Köpfchenschimmel): flaches, unregelmäßiges Myzel-Polster + dichte, feine Hyphen mit
        // winzigen Sporenköpfchen. Radius 1 in x/z, Höhe der Hyphen 0,15..0,45.
        MK_Ellipsoid(md, float3(0.0f, 0.0f, 0.0f), float3(0.95f, 0.09f, 0.95f), detail == 0 ? 6 : 3, detail == 0 ? 18 : 8, MK_Mask(0, 0, 0, 0));
        MK_Ellipsoid(md, float3(0.35f, 0.02f, -0.25f), float3(0.55f, 0.11f, 0.5f), detail == 0 ? 5 : 3, detail == 0 ? 12 : 6, MK_Mask(0, 0, 0, 0));
        MK_Ellipsoid(md, float3(-0.3f, 0.02f, 0.3f), float3(0.5f, 0.10f, 0.55f), detail == 0 ? 5 : 3, detail == 0 ? 12 : 6, MK_Mask(0, 0, 0, 0));
        const int n = detail == 0 ? 160 : 24;
        for (int k = 0; k < n; k++)
        {
            float a = 2.0f * MK_Pi * MK_Hash01(41, (uint32_t)k), r = 0.92f * std::sqrt(MK_Hash01(42, (uint32_t)k));
            float h = (0.15f + 0.30f * MK_Hash01(43, (uint32_t)k)) * (1.0f - 0.5f * r);
            float3 root(r * std::cos(a), 0.06f * (1.0f - r * r), r * std::sin(a));
            float3 dir = m::normalizesafe(float3((MK_Hash01(44, (uint32_t)k) - 0.5f) * 0.9f + 0.3f * std::cos(a) * r, 1.0f, (MK_Hash01(45, (uint32_t)k) - 0.5f) * 0.9f + 0.3f * std::sin(a) * r), float3(0, 1, 0));
            MK_Hair(md, root, dir, h, 0.008f, 0.15f, float3(1, 0, 0));
            if (MK_Hash01(47, (uint32_t)k) < 0.7f)
                MK_Ellipsoid(md, root + dir * h, float3(0.018f + 0.014f * MK_Hash01(46, (uint32_t)k)), detail == 0 ? 3 : 2, detail == 0 ? 5 : 4, MK_Mask(0, 0, 1, 0));
        }
    }

    static void MK_WingsShape(MeshData& md, int detail)
    {
        // Flügel einer Seite in Ruhe (zurückgelegt): flach in der x/z-Ebene, Gelenk im Ursprung, nach hinten (−z).
        // Vorderrand (Costa, Ader) liegt außen (+x), der Hinterrand reicht über die Mittellinie (−x), so dass sich
        // linker und rechter Flügel über dem Hinterleib überdecken wie bei echten Geschlechtstieren.
        // Vorderflügel Länge 1, Hinterflügel 0,7 darunter. Eine Lage: das Material ist beidseitig (two-sided).
        auto wing = [&](float len, float width, float y)
        {
            const int nl = detail == 0 ? 14 : 6, nw = detail == 0 ? 5 : 2;
            for (int face = 0; face < 1; face++)
            {
                uint32_t base = (uint32_t)md.pos.size();
                for (int i = 0; i <= nl; i++)
                {
                    float t = (float)i / nl;
                    // Umriss: schmal am Gelenk, breit hinten, abgerundete Spitze
                    float w = width * std::sqrt(m::max(0.0f, std::sin(MK_Pi * m::min(1.0f, 0.15f + 0.85f * t)))) * (0.4f + 0.6f * std::sqrt(t));
                    for (int j = 0; j <= nw; j++)
                    {
                        float v = (float)j / nw;
                        float x = 0.07f * t + 0.03f - w * v;
                        float z = -len * t + 0.06f * len * v * t;
                        // Adern: Vorderrand, eine Längsader, eine Querader
                        float vein = m::max(MK_Smooth(0.12f, 0.0f, v), m::max(MK_Smooth(0.08f, 0.0f, std::fabs(v - 0.45f)) * MK_Smooth(0.85f, 0.6f, t), MK_Smooth(0.05f, 0.0f, std::fabs(t - 0.45f)) * 0.8f));
                        md.Add(float3(x, y, z), float2(v, t), MK_Mask(vein, 0, 0, 0));
                    }
                }
                const int row = nw + 1;
                for (int i = 0; i < nl; i++)
                    for (int j = 0; j < nw; j++)
                    {
                        uint32_t a0 = base + i * row + j, a1 = a0 + 1, b0 = a0 + row, b1 = b0 + 1;
                        if (face == 0) { md.Tri(a0, a1, b0); md.Tri(a1, b1, b0); }
                        else { md.Tri(a0, b0, a1); md.Tri(a1, b0, b1); }
                    }
            }
        };
        wing(1.0f, 0.30f, 0.01f);
        wing(0.72f, 0.20f, -0.01f);
    }

    // ------------------------------------------------------------------ öffentlich

    const char* PartName(Part p)
    {
        switch (p)
        {
            case Part::Head: return "Kopf";
            case Part::Mesosoma: return "Brust";
            case Part::Petiole: return "Stielchen";
            case Part::Gaster: return "Hinterleib";
            case Part::Femur: return "Oberschenkel";
            case Part::Tibia: return "Schiene";
            case Part::Scape: return "Fuehlerschaft";
            case Part::Funiculus: return "Fuehlergeissel";
            case Part::MandibleL: return "MandibelLinks";
            case Part::MandibleR: return "MandibelRechts";
            case Part::QueenHead: return "KoeniginKopf";
            case Part::QueenMesosoma: return "KoeniginBrust";
            case Part::QueenGaster: return "KoeniginHinterleib";
            case Part::FarWalk0: return "FernLaufen0";
            case Part::FarWalk1: return "FernLaufen1";
            case Part::FarWalk2: return "FernLaufen2";
            case Part::FarWalk3: return "FernLaufen3";
            case Part::FarWalk4: return "FernLaufen4";
            case Part::FarWalk5: return "FernLaufen5";
            case Part::FarWalk6: return "FernLaufen6";
            case Part::FarWalk7: return "FernLaufen7";
            case Part::FarStand: return "FernStehen";
            case Part::Corpse: return "Leiche";
            case Part::Tiny: return "Winzig";
            case Part::Egg: return "Ei";
            case Part::Larva: return "Larve";
            case Part::Cocoon: return "Kokon";
            case Part::Honey: return "Honig";
            case Part::Grain: return "Kruemel";
            case Part::Aphid: return "Blattlaus";
            case Part::Prey: return "Beute";
            case Part::Feces: return "Kot";
            case Part::Mold: return "Schimmel";
            case Part::Wings: return "Fluegel";
            case Part::FlyBody: return "FliegeKoerper";
            case Part::FlyWing: return "FliegeFluegel";
            case Part::InsectFemur: return "InsektOberschenkel";
            case Part::InsectTibia: return "InsektSchiene";
            case Part::WormRing: return "MehlwurmRing";
            case Part::WormHead: return "MehlwurmKopf";
            case Part::WormTail: return "MehlwurmEnde";
            case Part::CricketBody: return "GrilleKoerper";
            default: return "?";
        }
    }

    int MaterialGroup(Part p)
    {
        switch (p)
        {
            case Part::Egg: case Part::Larva: case Part::Cocoon:
            case Part::Aphid: case Part::Prey: case Part::Feces: case Part::Mold:
            case Part::FlyBody: case Part::InsectFemur: case Part::InsectTibia: case Part::WormRing: case Part::WormHead: case Part::WormTail: case Part::CricketBody: return 1;
            case Part::Honey: return 2;
            case Part::Grain: return 3;
            case Part::Wings: case Part::FlyWing: return 4;
            default: return 0;
        }
    }

    MeshData BuildPart(Part p, int detail)
    {
        MeshData md;
        switch (p)
        {
            case Part::Head: MK_HeadShape(md, detail, false); break;
            case Part::Mesosoma: MK_MesosomaShape(md, detail); break;
            case Part::Petiole: MK_PetioleShape(md, detail); break;
            case Part::Gaster: MK_GasterShape(md, detail, 1.0f, 0.9f, 1.0f); break;
            case Part::Femur: MK_FemurShape(md, detail); break;
            case Part::Tibia: MK_TibiaShape(md, detail); break;
            case Part::Scape: MK_ScapeShape(md, detail); break;
            case Part::Funiculus: MK_FuniculusShape(md, detail); break;
            case Part::MandibleL: MK_MandibleShape(md, detail, true); break;
            case Part::MandibleR: MK_MandibleShape(md, detail, false); break;
            case Part::QueenHead: MK_HeadShape(md, detail, true); break;
            case Part::QueenMesosoma: MK_QueenMesosomaShape(md, detail); break;
            // Königin-Hinterleib: länger (0,24) und breiter, Borsten etwas kürzer im Verhältnis
            case Part::QueenGaster: MK_GasterShape(md, detail, 1.45f, 1.12f, 0.8f); break;
            case Part::FarWalk0: case Part::FarWalk1: case Part::FarWalk2: case Part::FarWalk3:
            case Part::FarWalk4: case Part::FarWalk5: case Part::FarWalk6: case Part::FarWalk7:
                md = MK_WholeAnt(10 + ((int)p - (int)Part::FarWalk0), 1); break;
            case Part::FarStand: md = MK_WholeAnt(2, 1); break;
            case Part::Corpse: md = MK_WholeAnt(3, 1); break;
            case Part::Tiny: md = MK_WholeAnt(2, 2); break;
            case Part::Egg: MK_Ellipsoid(md, float3(0.0f), float3(0.36f, 0.34f, 0.5f), detail == 0 ? 16 : 8, detail == 0 ? 20 : 10, MK_Mask(0, 0, 0, 0)); break;
            case Part::Larva: MK_LarvaShape(md, detail); break;
            case Part::Cocoon: MK_CocoonShape(md, detail); break;
            case Part::Honey: MK_HoneyShape(md, detail); break;
            case Part::Grain: MK_GrainShape(md, detail); break;
            case Part::Aphid: MK_AphidShape(md, detail); break;
            case Part::Prey: MK_PreyShape(md, detail); break;
            case Part::Feces: MK_FecesShape(md, detail); break;
            case Part::Mold: MK_MoldShape(md, detail); break;
            case Part::Wings: MK_WingsShape(md, detail); break;
            case Part::FlyBody: MK_FlyBodyShape(md, detail); break;
            case Part::FlyWing: MK_FlyWingShape(md, detail); break;
            case Part::InsectFemur: MK_InsectFemurShape(md, detail); break;
            case Part::InsectTibia: MK_InsectTibiaShape(md, detail); break;
            case Part::WormRing: MK_WormRingShape(md, detail); break;
            case Part::WormHead: MK_WormHeadShape(md, detail); break;
            case Part::WormTail: MK_WormTailShape(md, detail); break;
            case Part::CricketBody: MK_CricketBodyShape(md, detail); break;
            default: break;
        }
        md.Finish();
        return md;
    }
}
