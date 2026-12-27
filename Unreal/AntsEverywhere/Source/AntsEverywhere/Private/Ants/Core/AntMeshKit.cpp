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

    // ------------------------------------------------------------------ Brust (Mesosoma)

    // ------------------------------------------------------------------ Stielchen

    // ------------------------------------------------------------------ Hinterleib (Gaster)


    // ------------------------------------------------------------------ Beine, Fühler, Mandibeln (Einheitslänge)

    // ------------------------------------------------------------------ Königin

    // ------------------------------------------------------------------ Ameisen-Teile aus den Film-Modellen

#include "AntFormen.inl"
#include "AntFormenScan.inl"

    /// Base64-Text einer Formen-Datei auspacken.
    static std::vector<uint8_t> MK_Unpack(const char* const* lines, size_t count, int bytes)
    {
        int8_t val[256];
        for (int i = 0; i < 256; i++) val[i] = -1;
        const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; i++) val[(uint8_t)abc[i]] = (int8_t)i;
        std::vector<uint8_t> out;
        out.reserve((size_t)bytes + 3);
        uint32_t acc = 0; int bits = 0;
        for (size_t li = 0; li < count; li++)
            for (const char* q = lines[li]; *q; q++)
            {
                int v = val[(uint8_t)*q];
                if (v < 0) continue;
                acc = (acc << 6) | (uint32_t)v; bits += 6;
                if (bits >= 8) { bits -= 8; out.push_back((uint8_t)((acc >> bits) & 0xFFu)); }
            }
        return out;
    }
    static const std::vector<uint8_t>& MK_FormData()
    {
        static const std::vector<uint8_t> data = MK_Unpack(AF_Text, sizeof(AF_Text) / sizeof(AF_Text[0]), AF_Bytes);
        return data;
    }
    /// Kopf und Kiefer aus dem Scan (AntFormenScan.inl)
    static const std::vector<uint8_t>& MK_ScanData()
    {
        static const std::vector<uint8_t> data = MK_Unpack(AFS_Text, sizeof(AFS_Text) / sizeof(AFS_Text[0]), AFS_Bytes);
        return data;
    }

    /// Gebackene Form (Tools/AntForm/backen.py): stufe 0 nah, 1 grob; mirror = linke Seite (Kiefer).
    static MeshData MK_Baked(Part part, int stufe, bool mirror = false)
    {
        MeshData md;
        // Alpha sagt dem Material den Körperteil, weil jeder anders glänzt: 0 Hinterleib und Stielchen, 0,1 Brust, 0,2 Kopf (Scan 0,25: seine Fühlergruben sind geformt); ab 0,5 Stab-Teile:
        // 0,7 Kiefer, 0,8 Geißel, 1 Beine und Schaft
        const float teil = part == Part::Mesosoma || part == Part::QueenMesosoma ? 0.1f : part == Part::Head || part == Part::QueenHead ? 0.2f : part == Part::HeadScan ? 0.25f
            : part == Part::MandibleR || part == Part::MandibleL || part == Part::MandibleScanR ? 0.7f : part == Part::Funiculus ? 0.8f : -1.0f;
        const bool scan = part == Part::HeadScan || part == Part::MandibleScanR;
        const std::vector<uint8_t>& d = scan ? MK_ScanData() : MK_FormData();
        const AF_Teil* const list = scan ? AFS_Teile : AF_Teile;
        const size_t listCount = scan ? sizeof(AFS_Teile) / sizeof(AFS_Teile[0]) : sizeof(AF_Teile) / sizeof(AF_Teile[0]);
        for (size_t ti = 0; ti < listCount; ti++)
        {
            const AF_Teil& t = list[ti];
            if (t.part != part || t.stufe != stufe) continue;
            if ((size_t)t.ab + (size_t)t.ecken * 12 + (size_t)t.dreiecke * 6 > d.size()) return md;
            const uint8_t* q = d.data() + t.ab;
            auto u16 = [](const uint8_t* b) { return (uint32_t)b[0] | ((uint32_t)b[1] << 8); };
            for (int i = 0; i < t.ecken; i++, q += 12)
            {
                float3 pp(t.lo[0] + t.sp[0] * (float)u16(q) / 65535.0f, t.lo[1] + t.sp[1] * (float)u16(q + 2) / 65535.0f, t.lo[2] + t.sp[2] * (float)u16(q + 4) / 65535.0f);
                float nx = (float)q[6] / 127.5f - 1.0f, ny = (float)q[7] / 127.5f - 1.0f, nz = 1.0f - std::fabs(nx) - std::fabs(ny);
                if (nz < 0.0f)
                {
                    float ox = nx;
                    nx = (1.0f - std::fabs(ny)) * (ox >= 0.0f ? 1.0f : -1.0f);
                    ny = (1.0f - std::fabs(ox)) * (ny >= 0.0f ? 1.0f : -1.0f);
                }
                float3 nn = m::normalizesafe(float3(nx, ny, nz), float3(0, 1, 0));
                if (mirror) { pp.x = -pp.x; nn.x = -nn.x; }
                md.Add(pp, float2(pp.x, pp.z), float4((float)q[8], (float)q[9], (float)q[10], (float)q[11]) / 255.0f);
                if (teil >= 0.0f && q[10] < 128 && !(part == Part::HeadScan && q[11] > 200)) md.col.back().w = teil; // Alpha 1 am Scan-Kopf: Taster und Gelenkkopf, gefärbt wie der Fühler
                md.nrm.back() = nn;
                float3 tt = m::normalizesafe(m::cross(std::fabs(nn.y) < 0.9f ? float3(0, 1, 0) : float3(1, 0, 0), nn), float3(1, 0, 0));
                md.tan.back() = float4(tt.x, tt.y, tt.z, 1.0f);
            }
            for (int k = 0; k < t.dreiecke; k++, q += 6)
                if (mirror) md.Tri(u16(q), u16(q + 4), u16(q + 2));
                else md.Tri(u16(q), u16(q + 2), u16(q + 4));
        }
        return md;
    }

    float3 AnkleOf(float3 knee, float3 foot, float3 up)
    {
        const float3 c = foot - knee;
        const float L = m::length(c);
        if (L < 1e-5f) return knee;
        const float3 e = c / L;
        float3 down = up * -1.0f + e * m::dot(up, e);
        const float dl = m::length(down);
        const float3 mid = knee + c * 0.505f;
        // nur so weit durchhängen, dass der Knöchel über der Fußspitze bleibt
        const float height = m::max(m::dot(mid - foot, up), 0.0f);
        return dl < 1e-4f ? mid : mid + down * (m::min(0.15f * L, 0.45f * height) / dl);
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
        const float nod = AP_HeadDown;
        const float3 fwdH(0, -std::sin(nod), std::cos(nod)), upH(0, std::cos(nod), std::sin(nod)); // Kopf hängt wie in der Nähe schräg nach unten (AP_HeadNod)
        const float3 headC = float3(0, 0, AntSim::AntShape::HeadToThorax) + (fwdH - fwd) * AP_NeckArm;
        if (detail >= 2)
        {
            // ganz fern: drei Ovale + Beine/Fühler als dünne Stäbe
            MK_Ellipsoid(out, float3(0, 0, AntSim::AntShape::HeadToThorax), float3(0.044f, 0.032f, 0.046f), 5, 8, MK_Mask(0, 0, 0, 0));
            MK_Ellipsoid(out, float3(0, 0.008f, 0.005f), float3(0.026f, 0.030f, 0.065f), 5, 8, MK_Mask(0, 0, 0, 0));
            MK_Ellipsoid(out, float3(0, 0, 0.034f - AntSim::AntShape::ThoraxToGaster), float3(0.054f, 0.047f, 0.080f), 6, 8, MK_Mask(0, 0, 0, 0));
        }
        else
        {
            out.Append(MK_Baked(Part::Head, d), headC, fwdH, upH, float3(1.0f));
            out.Append(MK_Baked(Part::Mesosoma, d), float3(0.0f), fwd, up, float3(1.0f));
            out.Append(MK_Baked(Part::Petiole, d), float3(0.0f, -0.002f, -0.5f * (0.043f + AntSim::AntShape::ThoraxToGaster - 0.0986f)), fwd, up, float3(0.56f, 1.0f, 1.0f));
            out.Append(MK_Baked(Part::Gaster, d), float3(0, 0, 0.034f - AntSim::AntShape::ThoraxToGaster), fwd, up, float3(1.03f, 1.03f, 0.93f)); // Maße wie AntPose.cpp
        }
        MeshData femur = MK_Baked(Part::Femur, d), tibia = MK_Baked(Part::Tibia, d), tarsus = MK_Baked(Part::Tarsus, d);
        MeshData scape = MK_Baked(Part::Scape, d), funic = MK_Baked(Part::Funiculus, d);
        MeshData mandR = MK_Baked(Part::MandibleR, d), mandL = MK_Baked(Part::MandibleR, d, true);
        if (detail >= 2)
        {
            // noch gröber: Stäbe als 3-seitige Röhren
            femur = MeshData(); tibia = MeshData(); tarsus = MeshData(); scape = MeshData(); funic = MeshData();
            auto thin = [](MeshData& md) { MK_Tube(md, 1, 3, [](float t) { return float3(0, 0, t); }, [](float) { return float2(0.5f, 0.5f); }, MK_Mask(0.35f, 0, 0, 1)); };
            thin(femur); thin(tibia); thin(scape); thin(funic);
        }
        // Ab 14 cm Abstand sind Schienen und Fühler schmaler als ein Bildpunkt, und die Kantenglättung wischt sie weg: das Tier sähe
        // beinlos aus. Die ganze Ameise für mittlere Entfernung hat darum dickere Glieder, so dunkel und breit, wie man sie sieht.
        const float stout = detail == 1 ? 1.45f : 1.0f, slim = detail == 1 ? 1.75f : 1.0f;
        float3 j[AntSim::RigLayout::JointsPerAnt];
        RestJoints(pose, 1.0f, j);
        for (int k = 0; k < RigLayout::Legs; k++)
        {
            MK_Rod(out, femur, j[k * 3], j[k * 3 + 1], 0.0140f * stout, up);
            if (detail >= 2) { MK_Rod(out, tibia, j[k * 3 + 1], j[k * 3 + 2], 0.0094f * slim, up); continue; }
            const float3 ankle = AnkleOf(j[k * 3 + 1], j[k * 3 + 2], up);
            MK_Rod(out, tibia, j[k * 3 + 1], ankle, 0.0094f * slim, up);
            MK_Rod(out, tarsus, ankle, j[k * 3 + 2], 0.011f * slim, up);
        }
        for (int sd = 0; sd < 2; sd++)
        {
            int ab = RigLayout::Legs * 3 + sd * 3;
            const float3 socket = headC + float3(j[ab].x < 0.0f ? -0.0174f : 0.0174f, 0.0f, 0.0f) + upH * 0.0215f + fwdH * 0.0172f;
            MK_Rod(out, scape, detail < 2 ? socket : j[ab], j[ab + 1], 0.010f * slim, up);
            MK_Rod(out, funic, j[ab + 1], j[ab + 2], 0.0088f * slim, up);
        }
        if (detail < 2)
            for (int sd = -1; sd <= 1; sd += 2)
            {
                float3 root = headC + fwdH * 0.0389f + float3((float)sd * 0.0215f, 0, 0) - upH * 0.0042f;
                float3 dir = m::normalizesafe(fwdH * 0.936f - float3((float)sd * 0.352f, 0, 0), fwdH);
                out.Append(sd < 0 ? mandL : mandR, root, dir, upH, float3(0.0388f));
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
                float ring = 1.0f - 0.11f * std::pow(std::fabs(std::cos(13.0f * MK_Pi * t)), 4.0f); // Segmentfurchen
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
        MK_Ellipsoid(md, hc - hd * 0.012f, float3(0.066f, 0.060f, 0.055f), detail == 0 ? 8 : 4, detail == 0 ? 12 : 6, MK_Mask(0, 0, 0, 1), hd, float3(1, 0, 0));
        if (detail == 0)
            for (int k = 0; k < 64; k++) // kurze feine Borsten auf den Ringen, Rücken und Seiten
            {
                float t = (0.5f + std::floor(1.0f + 11.0f * MK_Hash01(101, k)) + 0.5f * (MK_Hash01(103, k) - 0.5f)) / 13.0f;
                float3 c = center(t);
                float3 n = m::normalizesafe(c - float3(0.0f, 0.1f, 0.0f), float3(0, 1, 0));
                float w = (MK_Hash01(102, k) - 0.5f) * 3.6f;
                float3 o = n * std::cos(w) + float3(std::sin(w), 0, 0);
                MK_Hair(md, c + o * MK_Profile(r, t, 0) * 0.95f, o, 0.045f + 0.03f * MK_Hash01(104, k), 0.0035f, 1.2f, float3(0, 0, 1));
            }
    }

    /// Ei: länglich, ein Ende stumpfer, ganz leicht gebogen (Länge 1, z -0,5 … 0,5)
    static void MK_EggShape(MeshData& md, int detail)
    {
        MK_Grid(md, detail == 0 ? 16 : 8, detail == 0 ? 20 : 10,
            [&](float t, float a)
            {
                const float z = -0.5f + t; // MK_Grid legt die Ringe schon zu den Polen hin enger
                const float r = 0.30f * std::pow(m::max(0.0f, 1.0f - 4.0f * z * z), 0.47f) * (1.0f + 0.16f * z);
                return float3(r * std::cos(a), r * std::sin(a) * 0.97f + 0.03f * (1.0f - 4.0f * z * z), z);
            },
            [&](float, float, float3) { return MK_Mask(0, 0, 0, 0); });
    }

    static void MK_CocoonShape(MeshData& md, int detail)
    {
        // Länge 1 (z −0,5 … 0,5), Durchmesser ~0,38, Seidenhülle leicht unregelmäßig; Kotfleck hinten (z < 0).
        const int rings = detail == 0 ? 36 : 12, segs = detail == 0 ? 32 : 10;
        MK_Grid(md, rings, segs,
            [&](float t, float a)
            {
                const float z = -0.5f + t; // MK_Grid legt die Ringe schon zu den Polen hin enger
                const float prof = std::sqrt(m::max(0.0f, 1.0f - std::pow(std::fabs(2.0f * z), 2.25f)));
                const float r = 0.19f * prof * (1.0f + 0.10f * z); // Kopfende etwas dicker
                // dünne Hülle: sie liegt nicht prall an, sondern hat flache Dellen und ein paar Längsfalten
                const float mid = 1.0f - 4.0f * z * z;
                const float bump = 1.0f + 0.016f * std::sin(a * 2.0f + z * 5.0f + 0.7f) * mid + 0.007f * std::sin(a * 7.0f + z * 6.0f) * std::sin(z * 9.0f + a) * mid
                    + 0.004f * std::sin(a * 13.0f - z * 11.0f) * mid;
                return float3(r * bump * std::cos(a), r * bump * std::sin(a) * 0.95f + 0.012f * mid, z);
            },
            // Kotfleck (Mekonium): schwarzer Punkt innen am Hinterende, Rand unregelmäßig
            [&](float, float a, float3 p) { return MK_Mask(MK_Smooth(-0.480f, -0.489f, p.z + 0.004f * std::sin(a * 3.0f + 1.0f)), 0, 0, 0); });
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

    /// Getragener Krümel: ein Klümpchen feuchter Erde aus vielen Körnern. Strahl aus der Mitte bis zur äußersten Kornkugel, mit
    /// weichen Übergängen und Kittmasse dazwischen. Maske R = Farbe des Korns 0..1, G = Fuge zwischen Körnern.
    static void MK_GrainShape(MeshData& md, int detail)
    {
        constexpr int Count = 26;
        float4 ball[Count]; float tone[Count];
        for (int k = 0; k < Count; k++)
        {
            auto U = [&](int n) { const float v = std::sin(k * 78.233f + n * 37.719f + 1.7f) * 43758.547f; return v - std::floor(v); };
            // gleichmäßig verteilte Richtungen (goldener Winkel), leicht verschoben; dicke und feine Körner gemischt
            const float y = 1.0f - 2.0f * (k + 0.5f) / Count, a = k * 2.39996f + 0.9f * (U(1) - 0.5f), q = std::sqrt(1.0f - y * y);
            const float r = 0.075f + 0.11f * U(2) * U(2) + 0.03f * U(3), out = 0.40f - r * (0.75f + 0.35f * U(4)) + 0.05f * (U(5) - 0.5f);
            ball[k] = float4(q * std::cos(a) * out * 1.06f, y * out * 0.86f, q * std::sin(a) * out, r);
            tone[k] = U(6);
        }
        auto dirOf = [](float t, float a)
        {
            const float z = -1.0f + 2.0f * t, q = std::sqrt(m::max(0.0f, 1.0f - z * z));
            return float3(q * std::cos(a), q * std::sin(a), z);
        };
        auto ray = [&](float3 d, float& shade, float& gap)
        {
            float best = 0.265f + 0.018f * std::sin(d.x * 7.0f + 1.0f) * std::sin(d.y * 6.0f + d.z * 8.0f), next = 0.0f; // Kittmasse
            shade = 0.35f;
            for (int k = 0; k < Count; k++)
            {
                const float3 c(ball[k].x, ball[k].y, ball[k].z);
                const float along = m::dot(c, d), off = ball[k].w * ball[k].w - (m::lengthsq(c) - along * along);
                if (off <= 0.0f) continue;
                const float r = along + std::sqrt(off);
                if (r > best) { next = best; best = r; shade = tone[k]; }
                else next = m::max(next, r);
            }
            const float e = m::saturate(1.0f - (best - next) / 0.035f);
            gap = e * e;
            return best - 0.008f * gap;
        };
        MK_Grid(md, detail == 0 ? 36 : 10, detail == 0 ? 48 : 14,
            [&](float t, float a) { float x, y; const float3 d = dirOf(t, a); return d * ray(d, x, y); },
            [&](float t, float a, float3) { float x, y; ray(dirOf(t, a), x, y); return MK_Mask(x, y, 0, 0); });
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
                const float half = k == 0 ? 0.20f : k == 1 ? 0.27f : 0.32f; // so breit ist der Körper dort: Beine liegen eng an, der Fuß unter dem Rand
                float3 hip(0.08f * sd, -0.12f, z0), knee((half + 0.015f) * sd, -0.13f, (z0 + zf) * 0.5f), foot((half + 0.005f) * sd, -0.37f, zf);
                const float3 ankle = m::lerp(knee, foot, 0.72f);
                MK_Tube(md, tr, ts, [&](float t) { return m::lerp(hip, knee, t); },
                    [](float t) { float v = (0.016f - 0.004f * t) * m::max(0.6f, MK_Cap(t, 0.10f)); return float2(v, v); }, MK_Mask(0, 0, 0, 0.15f));
                MK_Tube(md, tr, ts, [&](float t) { return m::lerp(knee + float3(0.0f, 0.010f, 0.0f), ankle, t); },
                    [](float t) { float v = (0.0105f - 0.002f * t) * m::max(0.7f, MK_Cap(t, 0.08f)); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
                MK_Tube(md, tr, ts, [&](float t) { return m::lerp(ankle, foot, t); },
                    [](float t) { float v = 0.0085f * m::max(0.7f, MK_Cap(t, 0.10f)); return float2(v, v); }, MK_Mask(0, 0, 0, 0.1f));
            }
        // Fühler: vom Kopf nach hinten-außen über den Rücken
        for (int sd = -1; sd <= 1; sd += 2)
            MK_Tube(md, detail == 0 ? 8 : 3, ts, [sd](float t)
                {
                    float a = t * 1.9f;
                    return float3(sd * (0.06f + 0.22f * std::sin(a * 0.8f)), 0.06f + 0.10f * std::sin(a), 0.44f + 0.10f * std::cos(a) - 0.12f - 0.32f * t);
                },
                [](float t) { float v = (0.012f - 0.007f * t) * MK_Cap(t, 0.04f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
    }

    // ------------------------------------------------------------------ Futterinsekten

    /// Fruchtfliege (Drosophila melanogaster) in Länge 1: Ursprung in der Brust, die Füße stehen später bei y = −0,27.
    static void MK_FlyBodyShape(MeshData& md, int detail)
    {
        const int rings = detail == 0 ? 30 : 8, segs = detail == 0 ? 36 : 8;
        const float4 plain = MK_Mask(0, 0, 0, 0);
        // Brust: hoch gewölbt, vorne steiler; dahinter das Schildchen
        MK_Grid(md, rings, segs, [](float t, float a)
            {
                float z = -1.0f + 2.0f * t, r = std::sqrt(m::max(0.0f, 1.0f - z * z));
                float top = 1.01f + 0.09f * std::sin(a);
                // Quernaht hinter der Mitte und Kante zwischen Rücken und Seite: sonst ist die Brust ein glattes Ei
                const float seam = 1.0f - 0.035f * std::exp(-std::pow((z + 0.12f) / 0.05f, 2.0f)) * m::saturate(1.4f - std::fabs(std::sin(a)))
                    - 0.030f * std::exp(-std::pow((std::sin(a) - 0.18f) / 0.10f, 2.0f)) * (1.0f - z * z);
                return float3(0.168f * r * seam * std::cos(a), 0.01f + 0.170f * top * r * seam * std::sin(a), 0.10f + 0.205f * z);
            },
            [](float, float a, float3 p) // vier feine dunkle Längsstreifen auf dem Rücken
            {
                float st = std::fabs(std::fabs(p.x) - 0.045f) < 0.012f && std::sin(a) > 0.5f ? 0.35f : 0.0f;
                return MK_Mask(st, 0, 0, 0);
            });
        MK_Ellipsoid(md, float3(0.0f, 0.115f, -0.095f), float3(0.085f, 0.042f, 0.065f), rings / 2, segs / 2 + 6, plain);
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
            MK_Ellipsoid(md, float3(0.108f * sd, 0.018f, 0.345f), float3(0.062f, 0.108f, 0.084f), detail == 0 ? 20 : 6, detail == 0 ? 26 : 6, MK_Mask(0, 1, 0, 0));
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
        for (int k = 0; k < 170; k++)
        {
            float a = MK_Pi * (0.08f + 0.84f * MK_Hash01(71, (uint32_t)k)), z = -0.85f + 1.6f * MK_Hash01(72, (uint32_t)k);
            float r = std::sqrt(1.0f - z * z);
            float3 n(0.168f * r * std::cos(a), 0.187f * r * std::sin(a), 0.205f * z);
            MK_Hair(md, float3(n.x, n.y + 0.01f, n.z + 0.10f), n + float3(0, 0, -0.22f), 0.026f, 0.0016f);
        }
        for (int k = 0; k < 190; k++)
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

    // ---- Marienkäfer (Coccinella septempunctata, 7 mm lang, 5,5 mm breit), Einheit = Körperlänge. Maske: R = weiße Zeichnung (weicher Verlauf, Kante bei 0,5 zieht das Material), G = Auge, A = Beine/Fühler

    /// Wölbung des Deckflügels: z entlang des Körpers, v = 0 Naht .. 1 Außenrand
    static float3 MK_ElytronAt(float z, float v, float grow)
    {
        const float q = m::clamp((z + 0.105f) / 0.395f, -1.0f, 1.0f);
        const float k = std::pow(m::max(0.0f, 1.0f - q * q), 0.46f), a = v * 1.62f;
        const float flange = 0.012f * MK_Smooth(0.86f, 1.0f, v); // schmal aufgebogener Rand
        return float3((0.375f * k + grow) * std::sin(a) + flange, 0.055f + (0.330f * k + grow) * std::cos(a) + 0.5f * flange, z);
    }

    static void MK_ElytronShape(MeshData& md, int detail, float sd)
    {
        const int nz = detail == 0 ? 40 : 14, nv = detail == 0 ? 22 : 8, row = 2 * nv + 2;
        const uint32_t base = (uint32_t)md.pos.size();
        for (int i = 0; i <= nz; i++)
        {
            const float z = -0.105f - 0.3949f * std::cos(MK_Pi * (float)i / (float)nz);
            for (int j = 0; j < row; j++) // außen von der Naht zum Rand, innen zurück: eine dünne Schale
            {
                const bool in = j > nv;
                const float v = (float)(in ? 2 * nv + 1 - j : j) / (float)nv;
                float3 p = MK_ElytronAt(z, v, in ? -0.012f : 0.0f);
                p.x = (p.x + 0.0012f) * sd; // haarfeine Naht in der Mitte
                md.Add(p, float2(v, (float)i / (float)nz), MK_Mask(0, 0, in ? 1.0f : 0.0f, 0));
            }
        }
        for (int i = 0; i < nz; i++)
            for (int j = 0; j < row; j++)
            {
                const uint32_t a0 = base + (uint32_t)(i * row + j), a1 = base + (uint32_t)(i * row + (j + 1) % row), b0 = a0 + (uint32_t)row, b1 = a1 + (uint32_t)row;
                if (sd < 0.0f) { md.Tri(a0, a1, b0); md.Tri(a1, b1, b0); }
                else { md.Tri(a0, b0, a1); md.Tri(a1, b0, b1); }
            }
    }

    static void MK_BeetleBodyShape(MeshData& md, int detail)
    {
        const int rings = detail == 0 ? 26 : 10, segs = detail == 0 ? 36 : 12;
        const float4 plain = MK_Mask(0, 0, 0, 0);
        // Bauch und Rücken unter den Deckflügeln, flach, mit Ringen
        MK_Grid(md, detail == 0 ? 44 : 14, segs, [](float t, float a)
            {
                const float z = -1.0f + 2.0f * t, r = std::sqrt(m::max(0.0f, 1.0f - z * z)) * (1.0f + 0.018f * std::sin(t * 44.0f));
                return float3(0.335f * r * std::cos(a), 0.085f + (std::sin(a) > 0.0f ? 0.150f : 0.085f) * r * std::sin(a), -0.10f + 0.370f * z);
            }, [&](float, float, float3) { return plain; });
        // Halsschild: quer, vorne ausgerandet, helle Vorderecken
        MK_Grid(md, rings, segs, [](float t, float a)
            {
                const float z = -1.0f + 2.0f * t, r = std::pow(m::max(0.0f, 1.0f - z * z), 0.42f), c = std::cos(a), s = std::sin(a);
                const float x = (0.268f - 0.050f * t) * r * MK_SPow(c, 0.9f);
                return float3(x, 0.115f + (s > 0.0f ? 0.165f - 0.055f * t : 0.080f) * r * MK_SPow(s, 0.9f), 0.325f + 0.095f * z + 0.55f * x * x);
            },
            [](float, float a, float3 p)
            {
                const float dx = std::fabs(p.x) - 0.200f, dz = p.z - 0.400f;
                return MK_Mask(std::sin(a) > -0.35f ? m::saturate(1.5f - std::sqrt(dx * dx / (0.044f * 0.044f) + dz * dz / (0.050f * 0.050f))) : 0.0f, 0, 0, 0);
            });
        // Hüften
        for (int k = 0; k < 6; k++)
            MK_Ellipsoid(md, float3((k & 1 ? 0.105f : -0.105f) * (1.0f + 0.12f * (float)(k / 2)), 0.030f, 0.255f - 0.165f * (float)(k / 2)), float3(0.075f, 0.040f, 0.048f), detail == 0 ? 10 : 5, detail == 0 ? 12 : 6, plain);
    }

    static void MK_BeetleHeadShape(MeshData& md, int detail)
    {
        const int rings = detail == 0 ? 24 : 9, segs = detail == 0 ? 28 : 10;
        MK_Grid(md, rings, segs, [](float t, float a)
            {
                const float z = -1.0f + 2.0f * t, r = std::pow(m::max(0.0f, 1.0f - z * z), 0.45f);
                return float3(0.128f * r * std::cos(a), 0.085f * r * std::sin(a) - 0.020f * t, 0.035f + 0.090f * z);
            },
            [](float, float a, float3 p) // zwei helle Flecken neben den Augen
            {
                const float dx = std::fabs(p.x) - 0.070f, dz = p.z - 0.070f;
                return MK_Mask(std::sin(a) > 0.1f ? m::saturate(1.5f - std::sqrt(dx * dx + dz * dz) / 0.017f) : 0.0f, 0, 0, 0);
            });
        for (int sd = -1; sd <= 1; sd += 2)
        {
            const float s = (float)sd;
            MK_Ellipsoid(md, float3(0.108f * s, 0.018f, 0.050f), float3(0.027f, 0.034f, 0.040f), detail == 0 ? 14 : 6, detail == 0 ? 16 : 8, MK_Mask(0, 1, 0, 0));
            // Fühler: kurz, mit Keule; darunter die beilförmigen Taster
            const float3 a0(0.066f * s, 0.000f, 0.108f), a1(0.150f * s, 0.028f, 0.195f), a2(0.215f * s, 0.000f, 0.250f);
            MK_Tube(md, detail == 0 ? 26 : 8, detail == 0 ? 9 : 5,
                [&](float t) { return a0 * ((1.0f - t) * (1.0f - t)) + a1 * (2.0f * t * (1.0f - t)) + a2 * (t * t); },
                [](float t) { const float v = (0.0085f + 0.0110f * MK_Smooth(0.68f, 0.88f, t)) * (0.90f + 0.10f * std::sin(t * 60.0f)) * MK_Cap(t, 0.05f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
            const float3 b0(0.040f * s, -0.060f, 0.095f), b1(0.062f * s, -0.082f, 0.165f);
            MK_Tube(md, detail == 0 ? 12 : 5, detail == 0 ? 8 : 5, [&](float t) { return b0 + (b1 - b0) * t; },
                [](float t) { const float v = (0.009f + 0.012f * MK_Smooth(0.5f, 0.9f, t)) * MK_Cap(t, 0.12f); return float2(v, v); }, MK_Mask(0, 0, 0, 1));
        }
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
                float wob = 0.78f + 0.07f * std::sin(2.0f * a + 1.3f) + 0.10f * std::cos(3.0f * a + 0.4f) + 0.07f * std::sin(5.0f * a + 2.1f) + 0.08f * MK_Hash01(31, (uint32_t)sg);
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
        // Flügel einer Seite in Ruhe (zurückgelegt), Umriss und Adern wie die Film-Ameisen (Tools/IntroLab/kino/ameise.py,
        // fluegel()): eine Kubitalzelle, dunkler Randfleck. Gelenk im Ursprung, nach hinten (−z), Vorderrand außen (+x). Der
        // Hinterflügel liegt darunter. Eine Lage: das Material ist beidseitig. Punkte unten: (Länge, Seite).
        using Line = std::vector<float2>;
        auto along = [](const Line& l, float t) // weiche Kurve durch die Punkte (Catmull-Rom), t 0..1 über alle Punkte
        {
            const int n = (int)l.size();
            const float x = m::saturate(t) * (float)(n - 1);
            const int i = m::min((int)x, n - 2);
            const float f = x - (float)i;
            const float2 p1 = l[(size_t)i], p2 = l[(size_t)i + 1];
            const float2 p0 = i > 0 ? l[(size_t)i - 1] : p1 * 2.0f - p2, p3 = i + 2 < n ? l[(size_t)i + 2] : p2 * 2.0f - p1;
            return (p1 * 2.0f + (p2 - p0) * f + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * (f * f) + (p1 * 3.0f - p0 - p2 * 3.0f + p3) * (f * f * f)) * 0.5f;
        };
        auto wing = [&](const Line& front, const Line& rear, const std::vector<std::pair<Line, float>>& veins, float y0)
        {
            auto wave = [&](float2 p) { return y0 + 0.0045f * std::sin(p.y * 52.0f + p.x * 5.0f) * MK_Smooth(0.0f, 0.25f, p.x) + 0.020f * p.x * p.x; }; // Haut leicht gewellt
            const int nl = detail == 0 ? 26 : 8, nw = detail == 0 ? 9 : 3;
            const uint32_t base = (uint32_t)md.pos.size();
            for (int i = 0; i <= nl; i++)
            {
                const float t = (float)i / (float)nl;
                const float2 a = along(front, t), b = along(rear, t);
                for (int j = 0; j <= nw; j++)
                {
                    const float v = (float)j / (float)nw;
                    const float2 p = a + (b - a) * v;
                    md.Add(float3(p.y, wave(p), -p.x), float2(v, t), MK_Mask(0, 0, 0, 0));
                }
            }
            const uint32_t row = (uint32_t)nw + 1u;
            for (int i = 0; i < nl; i++)
                for (int j = 0; j < nw; j++)
                {
                    const uint32_t a0 = base + (uint32_t)i * row + (uint32_t)j, a1 = a0 + 1u, b0 = a0 + row, b1 = b0 + 1u;
                    md.Tri(a0, a1, b0); md.Tri(a1, b1, b0);
                }
            // Adern: schmale Bänder knapp über der Haut, zum Ende hin dünner
            for (const auto& vein : veins)
            {
                const int ns = detail == 0 ? (int)vein.first.size() * 5 : (int)vein.first.size();
                const uint32_t v0 = (uint32_t)md.pos.size();
                for (int i = 0; i <= ns; i++)
                {
                    const float t = (float)i / (float)ns, h = 0.02f;
                    const float2 p = along(vein.first, t), q = along(vein.first, m::min(1.0f, t + h)) - along(vein.first, m::max(0.0f, t - h));
                    const float l = m::max(std::sqrt(q.x * q.x + q.y * q.y), 1e-6f);
                    const float2 side = float2(-q.y, q.x) * (vein.second * (1.0f - 0.45f * t) / l);
                    for (int k = -1; k <= 1; k += 2)
                    {
                        const float2 r = p + side * (float)k;
                        md.Add(float3(r.y, wave(p) + 0.0012f, -r.x), float2((float)k, t), MK_Mask(1, 0, 0, 0));
                    }
                }
                for (int i = 0; i < ns; i++)
                {
                    const uint32_t q = v0 + (uint32_t)i * 2u;
                    md.Tri(q, q + 2u, q + 1u); md.Tri(q + 1u, q + 2u, q + 3u);
                }
            }
        };
        wing({ { 0, -.02f }, { .12f, -.045f }, { .30f, -.085f }, { .48f, -.120f }, { .62f, -.150f }, { .70f, -.195f }, { .69f, -.250f } },
             { { 0, -.035f }, { .06f, -.070f }, { .18f, -.170f }, { .32f, -.265f }, { .46f, -.310f }, { .60f, -.300f }, { .685f, -.255f } },
             { { { { 0, -.024f }, { .15f, -.055f }, { .34f, -.098f }, { .50f, -.132f }, { .66f, -.170f } }, .0030f },
               { { { .02f, -.030f }, { .16f, -.090f }, { .30f, -.150f }, { .44f, -.205f }, { .60f, -.262f } }, .0025f },
               { { { .34f, -.098f }, { .36f, -.172f } }, .0020f }, { { { .16f, -.090f }, { .28f, -.200f }, { .36f, -.262f } }, .0020f } }, -0.012f);
        wing({ { 0, 0 }, { .10f, .035f }, { .30f, .058f }, { .52f, .066f }, { .72f, .068f }, { .86f, .056f }, { .95f, .020f }, { 1.0f, -.045f } },
             { { 0, -.012f }, { .12f, -.060f }, { .28f, -.150f }, { .45f, -.225f }, { .62f, -.255f }, { .80f, -.235f }, { .93f, -.180f }, { .998f, -.060f } },
             { { { { 0, 0 }, { .10f, .033f }, { .30f, .055f }, { .50f, .062f } }, .0052f }, { { { 0, -.004f }, { .15f, .018f }, { .33f, .034f }, { .50f, .054f } }, .0048f },
               { { { .50f, .058f }, { .60f, .060f }, { .72f, .062f }, { .86f, .052f }, { .94f, .024f } }, .0030f },
               { { { 0, -.010f }, { .16f, -.016f }, { .29f, -.036f }, { .42f, -.062f }, { .60f, -.085f }, { .80f, -.110f }, { .97f, -.128f } }, .0033f },
               { { { .31f, .031f }, { .335f, -.045f } }, .0030f }, { { { .335f, -.045f }, { .44f, -.036f }, { .56f, .020f }, { .575f, .050f } }, .0030f },
               { { { .44f, -.036f }, { .60f, -.024f }, { .78f, .010f }, { .90f, .044f } }, .0029f }, { { { .60f, -.024f }, { .62f, -.088f } }, .0024f },
               { { { .02f, -.014f }, { .14f, -.044f }, { .27f, -.090f }, { .40f, -.140f }, { .50f, -.200f } }, .0029f }, { { { .22f, -.022f }, { .235f, -.076f } }, .0024f },
               { { { .42f, -.062f }, { .52f, -.140f }, { .60f, -.215f } }, .0021f },
               { { { .475f, .055f }, { .52f, .052f }, { .565f, .050f }, { .605f, .056f } }, .0125f } }, 0.012f); // zuletzt: Randfleck (Pterostigma)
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
            case Part::HeadScan: return "KopfScan";
            case Part::MandibleScanL: return "MandibelScanLinks";
            case Part::MandibleScanR: return "MandibelScanRechts";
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
            case Part::Tarsus: return "Fuss";
            case Part::BeetleBody: return "KaeferKoerper";
            case Part::BeetleHead: return "KaeferKopf";
            case Part::BeetleElytronL: return "KaeferDeckfluegelLinks";
            case Part::BeetleElytronR: return "KaeferDeckfluegelRechts";
            default: return "?";
        }
    }

    int MaterialGroup(Part p)
    {
        switch (p)
        {
            case Part::Egg: case Part::Larva: case Part::Cocoon:
            case Part::Aphid: case Part::Prey: case Part::Feces: case Part::Mold:
            case Part::FlyBody: case Part::InsectFemur: case Part::InsectTibia: case Part::WormRing: case Part::WormHead: case Part::WormTail: case Part::CricketBody:
            case Part::BeetleBody: case Part::BeetleHead: case Part::BeetleElytronL: case Part::BeetleElytronR: return 1;
            case Part::Honey: return 2;
            case Part::Grain: return 3;
            case Part::Wings: case Part::FlyWing: return 4;
            default: return 0;
        }
    }

    /// Stab-Teil als Instanz: AP_Rod streckt es ungleich (Dicke, Dicke, Länge). Unreal dreht die Normale einer Instanz nur und rechnet die
    /// Streckung nicht heraus, dadurch waren Fühler und Beine hell-dunkel geringelt. Darum hier vorweg mit dem üblichen Verhältnis Dicke zu Länge
    static MeshData MK_Stab(Part p, int detail, float dickeZuLaenge)
    {
        MeshData md = MK_Baked(p, detail);
        for (float3& n : md.nrm) n = m::normalizesafe(float3(n.x, n.y, n.z * dickeZuLaenge), n);
        return md;
    }

    MeshData BuildPart(Part p, int detail)
    {
        MeshData md;
        switch (p)
        {
            case Part::Femur: return MK_Stab(p, detail, 0.13f);
            case Part::Tibia: return MK_Stab(p, detail, 0.10f);
            case Part::Tarsus: return MK_Stab(p, detail, 0.12f);
            case Part::Scape: return MK_Stab(p, detail, 0.105f);
            case Part::Funiculus: return MK_Stab(p, detail, 0.07f);
            case Part::Head: case Part::Mesosoma: case Part::Petiole: case Part::Gaster: case Part::MandibleR:
            case Part::QueenHead: case Part::QueenMesosoma: case Part::QueenGaster: case Part::HeadScan: case Part::MandibleScanR:
                return MK_Baked(p, detail); // Normalen kommen aus dem feinen Film-Netz, nicht neu rechnen
            case Part::MandibleL: return MK_Baked(Part::MandibleR, detail, true);
            case Part::MandibleScanL: return MK_Baked(Part::MandibleScanR, detail, true);
            case Part::FarWalk0: case Part::FarWalk1: case Part::FarWalk2: case Part::FarWalk3:
            case Part::FarWalk4: case Part::FarWalk5: case Part::FarWalk6: case Part::FarWalk7:
                return MK_WholeAnt(10 + ((int)p - (int)Part::FarWalk0), 1);
            case Part::FarStand: return MK_WholeAnt(2, 1);
            case Part::Corpse: return MK_WholeAnt(3, 0); // wenige Tiere, oft nah zu sehen: feine Teile
            case Part::Tiny: md = MK_WholeAnt(2, 2); break;
            case Part::Egg: MK_EggShape(md, detail); break;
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
            case Part::BeetleBody: MK_BeetleBodyShape(md, detail); break;
            case Part::BeetleHead: MK_BeetleHeadShape(md, detail); break;
            case Part::BeetleElytronL: MK_ElytronShape(md, detail, -1.0f); break;
            case Part::BeetleElytronR: MK_ElytronShape(md, detail, 1.0f); break;
            default: break;
        }
        md.Finish();
        return md;
    }
}
