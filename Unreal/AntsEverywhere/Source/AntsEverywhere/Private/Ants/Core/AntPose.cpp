// Lage der Lebewesen je Bild (siehe AntPose.h). Vorlage: RigDetailJob, RigMatrixJob und AntMatrixJob aus dem
// Unity-Prototyp (AntRigRender.cs, RenderJobs.cs).
#include "AntPose.h"
#include "antsim/SimWorld.h"
#include "antsim/AntRig.h"
#include "antsim/AntMotion.h"
#include "antsim/Habitat.h"
#include "antsim/ColonyYear.h"
#include "antsim/Hygiene.h"
#include "antsim/Alarm.h"
#include "antsim/AntOrders.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
#include <memory>
#include <unordered_map>

namespace AntVis
{
    namespace m = AntSim::math;
    using AntSim::int3;

    static float AP_Hash01(uint32_t a, uint32_t b)
    {
        uint32_t h = a * 0x27D4EB2Du ^ (b * 0x165667B1u + 0x9E3779B9u);
        h ^= h >> 15; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
        return (h & 0xFFFFFFu) / 16777216.0f;
    }

    static void AP_Push(PoseFrame& f, Part p, float3 pos, float3 fwd, float3 up, float3 scale, float4 data)
    {
        Inst i;
        i.pos = pos; i.fwd = fwd; i.up = up; i.scale = scale; i.data = data;
        i.key = ((uint64_t)f.owner << 16) | (uint64_t)(f.ownerSub++ & 0xFFFFu);
        f.list[(int)p].push_back(i);
    }

    /// Stab-Teil (Einheitslänge entlang z) von a nach b.
    static void AP_Rod(PoseFrame& f, Part p, float3 a, float3 b, float thick, float3 up, float4 data)
    {
        float3 d = b - a;
        float len = m::length(d);
        float3 dir = len > 1e-6f ? d / len : float3(0, 0, 1);
        float3 u = std::fabs(m::dot(dir, up)) > 0.95f ? m::cross(dir, float3(1, 0, 0)) : up;
        AP_Push(f, p, a, dir, u, float3(thick, thick, m::max(len, 1e-4f)), data);
    }

    /// Hohlraum-Feld wie die Röntgen-Hülle (CavityMeshJob::Density, gleiche Unschärfe), dreifach linear zwischen den
    /// Zellmitten: < 0,5 liegt hinter der sichtbaren Kammerwand. Werte je Zelle werden für ein Bild gemerkt.
    struct AP_CavityField
    {
        const AntSim::SimWorld& w;
        const AntSim::GridInfo& g;
        std::unordered_map<int, float> memo;
        explicit AP_CavityField(const AntSim::SimWorld& world) : w(world), g(world.Soil.Grid) { memo.reserve(4096); }

        bool Raw(int3 p) const
        {
            if (!g.InBounds(p)) return false;
            if (w.Soil.Cells[g.Index(p)] != AntSim::CellType::Air) return false;
            return p.y < w.Soil.InitialHeight[p.x + g.size.x * p.z];
        }
        float Cell(int3 p)
        {
            if (!g.InBounds(p)) return 0.0f;
            int key = g.Index(p);
            auto it = memo.find(key);
            if (it != memo.end()) return it->second;
            float sum = 0.0f;
            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int k = std::abs(dx) + std::abs(dy) + std::abs(dz);
                float wt = k == 0 ? 1.0f : k == 1 ? 0.5f : k == 2 ? 0.25f : 0.125f;
                if (Raw(p + int3(dx, dy, dz))) sum += wt;
            }
            float blur = sum / 8.0f;
            float d = Raw(p) ? 0.5f + 0.5f * blur : 0.5f * blur;
            memo.emplace(key, d);
            return d;
        }
        float At(float3 p)
        {
            float3 q = (p - g.origin) / g.cell - float3(0.5f, 0.5f, 0.5f);
            int3 b((int)std::floor(q.x), (int)std::floor(q.y), (int)std::floor(q.z));
            float3 t = q - float3((float)b.x, (float)b.y, (float)b.z);
            float r = 0.0f;
            for (int k = 0; k < 8; k++)
            {
                int3 o(k & 1, (k >> 1) & 1, (k >> 2) & 1);
                float wt = (o.x ? t.x : 1.0f - t.x) * (o.y ? t.y : 1.0f - t.y) * (o.z ? t.z : 1.0f - t.z);
                if (wt > 0.0f) r += wt * Cell(b + o);
            }
            return r;
        }
        /// Hinter der sichtbaren Wand (Röntgen-Hülle), mit kleinem Puffer
        bool Solid(float3 p)
        {
            int3 c = g.WorldToCell(p);
            if (c.x >= 0 && c.z >= 0 && c.x < g.size.x && c.z < g.size.z && c.y >= w.Soil.InitialHeight[c.x + g.size.x * c.z])
                return c.y < g.size.y && w.Soil.Cells[g.Index(c)] != AntSim::CellType::Air; // über der Startfläche: keine Hülle
            return At(p) < 0.53f;
        }
        /// Freie Strecke von p in Richtung dir (Schritt 0,2 mm, höchstens maxD)
        float Run(float3 p, float3 dir, float maxD)
        {
            const float step = 0.02f;
            if (Solid(p)) return 0.0f;
            for (float d = step; d <= maxD; d += step)
                if (Solid(p + dir * d)) return d - step;
            return maxD;
        }
    };

    /// Punkt nahe p auf den sichtbaren Boden legen, dazu die Neigung. Falsch, wenn dort keiner ist (sonst schwebte ein Fleck vor der Wand).
    static bool AP_OnFloor(AP_CavityField& F, float3 p, float3& at, float3& up)
    {
        const float cell = F.g.cell;
        const int3 c = F.g.WorldToCell(p + float3(0, 0.5f * cell, 0));
        const float3 mid = F.g.Center(c);
        float3 s(p.x, mid.y + 0.3f * cell, p.z);
        for (int k = 0; k < 4 && F.Solid(s); k++) s = s + (mid - s) * 0.4f; // im Freien beginnen
        if (F.Solid(s)) return false;
        float down = 0.0f;
        while (down < 1.6f * cell && !F.Solid(s - float3(0, down, 0))) down += 0.02f;
        if (down >= 1.6f * cell) return false;
        float a = m::max(0.0f, down - 0.02f), b = down;
        for (int k = 0; k < 4; k++) { const float t = 0.5f * (a + b); if (F.Solid(s - float3(0, t, 0))) b = t; else a = t; }
        at = s - float3(0, b, 0);
        up = float3(0, 1, 0);
        const int3 h = F.g.WorldToCell(at);
        if (h.x < 0 || h.z < 0 || h.x >= F.g.size.x || h.z >= F.g.size.z || h.y >= F.w.Soil.InitialHeight[h.x + F.g.size.x * h.z]) return true; // draußen: flach
        const float e = 0.35f * cell;
        up = m::normalizesafe(float3(F.At(at + float3(e, 0, 0)) - F.At(at - float3(e, 0, 0)), F.At(at + float3(0, e, 0)) - F.At(at - float3(0, e, 0)),
                                     F.At(at + float3(0, 0, e)) - F.At(at - float3(0, 0, e))), float3(0, 1, 0));
        for (int k = 0; k < 4; k++) // dicht an der Scheibe fällt der gezeichnete Sand zum Glas hin ab, dort schwebte der Fleck
            if (!F.g.InBounds(F.g.WorldToCell(at + float3(k == 0 ? e * 1.7f : k == 1 ? -e * 1.7f : 0.0f, 0.0f, k == 2 ? e * 1.7f : k == 3 ? -e * 1.7f : 0.0f)))) return false;
        return up.y > 0.55f; // an steilen Wänden hält kein Fleck
    }

    /// Brutstück in die Kammer einpassen (siehe BuildFrame). base = Lage im Häufchen (Boden der Zelle), len = Länge.
    static void FitBrood(AP_CavityField& F, int stage, int3 cell, float3 base, float len, float baseYaw, PoseFrame::BroodFit& bf)
    {
        bf.offset = float3(0, 0, 0);
        bf.yaw = baseYaw;
        bf.maxLen = 1e9f;
        const AntSim::GridInfo& g = F.g;
        // über der ursprünglichen Oberfläche gibt es keine Röntgen-Hülle: nichts einzupassen
        if (!g.InBounds(cell) || cell.y >= F.w.Soil.InitialHeight[cell.x + g.size.x * cell.z]) return;
        const bool egg = stage == AntSim::Brood::Egg;
        const float r = egg ? 0.022f : stage == AntSim::Brood::Larva ? 0.18f * len : 0.2f * len; // halbe Dicke
        const float h = egg ? 0.34f * len : stage == AntSim::Brood::Larva ? 0.24f * len : 0.18f * len; // Mitte über Boden
        const float3 up(0, 1, 0);
        const float3 dirs[4] = { float3(1, 0, 0), float3(-1, 0, 0), float3(0, 0, 1), float3(0, 0, -1) };
        // 1) freien Platz in der Nähe suchen (erst an Ort und Stelle, dann in Ringen bis 2,5 mm)
        static const float rings[] = { 0.0f, 0.03f, 0.06f, 0.1f, 0.15f, 0.2f, 0.25f, 0.32f, 0.4f };
        float bestScore = -1.0f, bestHead = 0.0f, bestSide = 0.0f;
        float3 bestFloor = base;
        bool found = false;
        for (float rho : rings)
        {
            for (int q = 0; q < (rho == 0.0f ? 1 : 8) && !found; q++)
            {
                float ang = baseYaw + q * 0.7853982f;
                float3 b = base + float3(std::cos(ang), 0.0f, std::sin(ang)) * rho;
                float3 start = b + up * 0.05f;
                if (F.Solid(start)) start = b + up * 0.12f; // Häufchen liegt manchmal unter dem Boden der Kammer
                if (F.Solid(start)) start = b + up * 0.02f;
                if (F.Solid(start)) continue;
                float3 floorP = start - up * F.Run(start, -up, 0.25f);
                float3 c = floorP + up * h;
                if (F.Solid(c)) continue;
                float head = F.Run(floorP + up * 0.01f, up, h + r + 0.05f) + 0.01f;
                float side = 1e9f;
                for (const float3& d : dirs) side = m::min(side, F.Run(c, d, r + 0.03f));
                float score = m::min(side / m::max(r, 1e-3f), head / (h + r));
                if (score > bestScore) { bestScore = score; bestFloor = floorP; bestHead = head; bestSide = side; }
                if (score >= 1.0f) found = true;
            }
            if (found) break;
        }
        if (bestScore < 0.0f) return; // ganz im Boden: so lassen (kommt nur kurz beim Umbauen vor)
        float3 floorP = bestFloor;
        float shrink = m::min(1.0f, bestScore);
        if (!egg)
        {
            // 2) Längsachse: längste freie Strecke durch die Mitte (8 Richtungen à 22,5°)
            float3 c = floorP + up * (h * shrink);
            float best = -1.0f, bestYaw = baseYaw, dF = 0, dB = 0;
            for (int q = 0; q < 8; q++)
            {
                float y = baseYaw + q * 0.3926991f;
                float3 d(std::sin(y), 0.0f, std::cos(y));
                float f1 = F.Run(c, d, 0.25f), f2 = F.Run(c, -d, 0.25f);
                if (f1 + f2 > best + 0.02f) { best = f1 + f2; bestYaw = y; dF = f1; dB = f2; }
            }
            bf.yaw = bestYaw;
            float3 ax(std::sin(bestYaw), 0.0f, std::cos(bestYaw)), sd(ax.z, 0.0f, -ax.x);
            float along = m::clamp((dF - dB) * 0.5f, -0.1f, 0.1f);
            floorP = floorP + ax * along;
            float maxLen = m::max(0.04f, (best - 0.01f) * 0.95f);
            // 3) seitlich mittig zwischen die Wände, wenn es eng ist
            float3 c2 = floorP + up * (h * shrink);
            float sL = F.Run(c2, sd, r + 0.06f), sR = F.Run(c2, -sd, r + 0.06f);
            if (m::min(sL, sR) < r) floorP = floorP + sd * m::clamp((sL - sR) * 0.5f, -0.06f, 0.06f);
            // 4) zu niedrig oder zu schmal: kleiner zeichnen (Dicke wächst mit der Länge)
            float fitScale = m::min(1.0f, bestHead / (h + r));
            fitScale = m::min(fitScale, (sL + sR) / m::max(2.0f * r, 1e-3f));
            maxLen = m::min(maxLen, len * m::max(0.35f, fitScale));
            // 5) Probe am ganzen Körper (Enden, Ringe um Mitte und beide Hälften): an gewölbten Kammerböden tauchen
            //    sonst die Enden ein. Erst etwas anheben (höchstens so weit, wie über ihr frei ist), dann kürzen.
            const float hF = stage == AntSim::Brood::Larva ? 0.24f : 0.18f, rF = stage == AntSim::Brood::Larva ? 0.17f : 0.19f;
            auto hits = [&](float3 fp, float l) {
                float3 cb = fp + up * (hF * l);
                float L = 0.47f * l, R = rF * l;
                int n = (int)F.Solid(cb + ax * L) + (int)F.Solid(cb - ax * L);
                for (int q = 0; q < 8; q++)
                {
                    float an = q * 0.785398f;
                    float3 rv = (sd * std::cos(an) + up * std::sin(an)) * R;
                    n += (int)F.Solid(cb + rv) + (int)F.Solid(cb + ax * (L * 0.5f) + rv * 0.8f) + (int)F.Solid(cb - ax * (L * 0.5f) + rv * 0.8f);
                }
                return n;
            };
            float l = m::min(maxLen, len);
            for (int tries = 0; tries < 12 && hits(floorP, l) > 0; tries++)
            {
                if (tries % 3 != 2 && hits(floorP + up * 0.012f, l) < hits(floorP, l)) floorP = floorP + up * 0.012f;
                else l *= 0.9f;
            }
            bf.maxLen = m::min(maxLen, l);
        }
        bf.offset = floorP - base;
    }

    bool XRayHullSolid(const AntSim::SimWorld& w, float3 p)
    {
        AP_CavityField F(w);
        return F.Solid(p);
    }

    static size_t AP_MixKey(uint64_t k)
    {
        k ^= k >> 33; k *= 0xff51afd7ed558ccdULL;
        k ^= k >> 33; k *= 0xc4ceb9fe1a85ec53ULL;
        return (size_t)(k ^ (k >> 33));
    }

    void SlotMemory::Match(const std::vector<Inst>& now, std::vector<int>& was)
    {
        const int n = (int)now.size(), m = (int)last.size();
        was.resize((size_t)n);
        bool built = false;
        size_t mask = 0;
        int next = 0; // hier steht der Gesuchte, wenn die Reihenfolge gleich blieb
        for (int i = 0; i < n; i++)
        {
            const uint64_t key = now[(size_t)i].key;
            if (next < m && last[(size_t)next] == key) { was[(size_t)i] = next++; continue; }
            if (!built)
            {
                built = true;
                size_t size = 16;
                while (size < (size_t)m * 2) size *= 2;
                mask = size - 1;
                table.assign(size, 0);
                for (int j = 0; j < m; j++)
                {
                    size_t h = AP_MixKey(last[(size_t)j]) & mask;
                    while (table[h]) h = (h + 1) & mask;
                    table[h] = j + 1;
                }
            }
            int found = -1;
            for (size_t h = AP_MixKey(key) & mask; table[h]; h = (h + 1) & mask)
                if (last[(size_t)(table[h] - 1)] == key) { found = table[h] - 1; break; }
            was[(size_t)i] = found;
            if (found >= 0) next = found + 1;
        }
        last.resize((size_t)n);
        for (int i = 0; i < n; i++) last[(size_t)i] = now[(size_t)i].key;
    }

    void WholeMemory::Match(const PoseFrame& f)
    {
        all.clear();
        for (int p = 0; p < (int)Part::Count; p++)
        {
            start[p] = (int)all.size();
            if (IsWholeAnt((Part)p)) all.insert(all.end(), f.list[p].begin(), f.list[p].end());
        }
        memory.Match(all, was);
    }

    void PoseFrame::Clear()
    {
        for (auto& l : list) l.clear();
        owner = ownerSub = 0;
        broodBalls.clear();
        broodAt.clear();
        broodOf.clear();
        antBalls.clear(); antAt.clear(); antOf.clear(); antNext.clear();
        antsNear = antsMid = antsFar = brood = carrying = corpses = things = 0;
    }

    int PoseFrame::Total() const
    {
        int n = 0;
        for (const auto& l : list) n += (int)l.size();
        return n;
    }

    // ------------------------------------------------------------------ Detail-Auswahl

    void SelectDetail(const AntSim::SimWorld& w, AntSim::AntRigSystem& rig, float3 cam, float maxDistance, int maxDetailed)
    {
        const auto& ants = w.Ants.Ants;
        const auto& bodies = w.Motion.Bodies;
        const int n = ants.Length();
        if (rig.Detail.Length() < n || bodies.Length() < n) return;
        // Die maxDetailed nächsten Ameisen innerhalb maxDistance bekommen Beine. Früher wurde in 16 Ringen gezählt:
        // lag schon ein Ring über maxDetailed, bekam keine Ameise Beine, sonst fast alle (Gedränge an der Scheibe:
        // mal 0, mal 400 nahe Ameisen, also stark schwankende Bildzeit). Jetzt genau die nächsten, ohne Sprung.
        const float d2max = maxDistance * maxDistance;
        static thread_local std::vector<float> keys;
        keys.clear();
        for (int i = 0; i < n; i++)
        {
            if (ants[i].state == AntSim::AntState::Unborn || bodies[i].init == 0) continue;
            float d2 = m::distancesq(bodies[i].thorax, cam) * (rig.Detail[i] ? 0.81f : 1.0f); // wer schon Beine hat, behält sie etwas länger
            if (d2 <= d2max) keys.push_back(d2);
        }
        float l2 = d2max;
        if (maxDetailed <= 0) l2 = -1.0f;
        else if ((int)keys.size() > maxDetailed)
        {
            std::nth_element(keys.begin(), keys.begin() + (maxDetailed - 1), keys.end());
            l2 = keys[(size_t)(maxDetailed - 1)];
        }
        for (int i = 0; i < n; i++)
        {
            bool on = ants[i].state != AntSim::AntState::Unborn && bodies[i].init != 0
                && m::distancesq(bodies[i].thorax, cam) * (rig.Detail[i] ? 0.81f : 1.0f) <= l2;
            // die Königin immer mit eigenen Formen (die mittlere Form ist der starre Arbeiterinnen-Körper, ihr
            // großer Hinterleib passt sonst in engen Kammern nicht und ragt durch die Erde)
            if (ants[i].state == AntSim::AntState::Queen && bodies[i].init != 0 && m::distancesq(bodies[i].thorax, cam) < d2max * 4.0f) on = true;
            rig.Detail[i] = (AntSim::byte)(on ? 1 : 0);
        }
    }

    // ------------------------------------------------------------------ Ruhelage (Testbilder, ferne Form)

    void RestJoints(int pose, float s, float3* j)
    {
        using AntSim::RigLayout;
        const float3 up(0, 1, 0), fwd(0, 0, 1);
        for (int k = 0; k < RigLayout::Legs; k++)
        {
            float3 hip = RigLayout::Hip(k) * s;
            float2 seg = RigLayout::Segments(k) * s;
            float3 rest = RigLayout::Foot(k) * s;
            float shift = 0.0f, lift = 0.0f;
            if (pose >= 10)
            {
                // Laufbild: Phase dieses Beins (Gruppe B eine halbe Periode versetzt), Schwingen 45 %, Stemmen 55 %
                const float A = 0.035f * s, swingShare = 0.45f;
                float lp = m::frac((float)(pose - 10) / 8.0f + (RigLayout::Tripod(k) == 0 ? 0.0f : 0.5f));
                if (lp < swingShare)
                {
                    float t = lp / swingShare;
                    shift = -A + 2.0f * A * (t * t * (3.0f - 2.0f * t));
                    lift = 0.014f * s * std::sin(t * 3.14159265f);
                }
                else shift = A - 2.0f * A * ((lp - swingShare) / (1.0f - swingShare));
            }
            else if (pose < 2)
            {
                bool ahead = (RigLayout::Tripod(k) == 0) == (pose == 0);
                shift = (ahead ? 0.035f : -0.035f) * s;
                lift = (ahead ? 0.0f : 0.012f) * s;
            }
            float3 foot(rest.x, -AntSim::AntShape::Ride * s + lift, rest.z + shift);
            if (pose == 4) // Schlaf: Körper abgesenkt, Beine etwas angezogen und breiter
                foot = float3(rest.x * 1.08f, -AntSim::AntShape::Ride * s * 0.62f, hip.z + (rest.z - hip.z) * 0.8f);
            if (pose == 3) // tot: Beine eingekrümmt, Füße dicht unter dem Körper
                foot = float3(rest.x * 0.42f, -0.028f * s, hip.z + (rest.z - hip.z) * 0.3f);
            float3 pole = hip + up * 0.1f * s + float3((float)RigLayout::Side(k) * 0.05f * s, 0, 0);
            // Zwei-Gelenk wie AntRig::Knee
            float3 d = foot - hip;
            float len = m::length(d);
            float maxL = (seg.x + seg.y) * 0.999f, minL = std::fabs(seg.x - seg.y) + 1e-4f;
            float3 e = len > 1e-6f ? d / len : float3(0, -1, 0);
            float l = m::clamp(len, minL, maxL);
            float3 footR = hip + e * l;
            float x = (seg.x * seg.x - seg.y * seg.y + l * l) / (2.0f * l);
            float h = std::sqrt(m::max(0.0f, seg.x * seg.x - x * x));
            float3 toPole = pole - hip;
            float3 u = m::normalizesafe(toPole - e * m::dot(toPole, e), float3(0, 1, 0));
            j[k * 3 + 0] = hip;
            j[k * 3 + 1] = hip + e * x + u * h;
            j[k * 3 + 2] = footR;
        }
        const float3 headC(0, 0, AntSim::AntShape::HeadToThorax * s);
        for (int sd = 0; sd < 2; sd++)
        {
            float sideSign = sd == 0 ? -1.0f : 1.0f;
            float3 out(sideSign, 0, 0);
            float3 baseP = headC + fwd * 0.03f * s + out * 0.013f * s + up * 0.016f * s;
            auto dirf = [&](float yaw, float pitch)
            {
                float3 hh = fwd * std::cos(yaw) + out * std::sin(yaw);
                return m::normalizesafe(hh * std::cos(pitch) + up * std::sin(pitch), fwd);
            };
            float sweep = 0.0f, dip = 0.0f;
            if (pose >= 10)
            {
                // Fühler pendeln beim Laufen gegengleich vor dem Kopf (Tasten nach links und rechts)
                float w = 6.2831853f * (float)(pose - 10) / 8.0f + (sd == 0 ? 0.0f : 3.14159265f);
                sweep = 0.14f * std::sin(w);
                dip = 0.10f * std::cos(w);
            }
            if (pose == 3) { sweep = -0.25f; dip = 0.55f; } // tot: Fühler eingeklappt, Geißel hängt
            if (pose == 4)
            {
                // Schlaf: Fühler angelegt, Schaft nach hinten an den Kopf, Geißel vor dem Kopf nach unten geklappt
                float3 elbowS = baseP + dirf(1.95f, 0.15f) * RigLayout::Scape * s;
                float3 tipS = elbowS + dirf(0.35f, -1.05f) * RigLayout::Funiculus * s;
                int abS = RigLayout::Legs * 3 + sd * 3;
                j[abS + 0] = baseP; j[abS + 1] = elbowS; j[abS + 2] = tipS;
                continue;
            }
            float3 elbow = baseP + dirf(0.55f + sweep, 0.45f - (pose >= 2 && pose < 10 ? 0.15f : 0.0f)) * RigLayout::Scape * s;
            float3 tip = elbow + dirf(0.15f + 0.5f * sweep, -0.8f - dip - (pose == 2 ? 0.35f : pose == 3 ? 0.0f : 0.1f)) * RigLayout::Funiculus * s;
            int ab = RigLayout::Legs * 3 + sd * 3;
            j[ab + 0] = baseP;
            j[ab + 1] = elbow;
            j[ab + 2] = tip;
        }
    }

    /// Ruhiges Zufallsschwanken −1..1 für kleine Eigenbewegungen: weich, wiederholt sich nicht sichtbar, je Tier (id) anders
    static float AP_Drift(float t, uint32_t id, uint32_t salt)
    {
        const float x = t + 97.0f * AP_Hash01(id, salt), fl = std::floor(x), k = x - fl;
        const uint32_t c = (uint32_t)(int)fl;
        const float h0 = AP_Hash01(id * 31u + c, salt), h1 = AP_Hash01(id * 31u + c + 1u, salt);
        return (h0 + (h1 - h0) * (k * k * (3.0f - 2.0f * k))) * 2.0f - 1.0f;
    }

    /// Pumpen des Hinterleibs (Atmen) −1..1: in Schüben mit Pausen dazwischen, Takt je Tier etwas anders
    static float AP_Breath(float t, uint32_t id)
    {
        const float hub = m::saturate(AP_Drift(t * 0.16f, id, 0xB1) * 1.6f + 0.45f);
        return hub * std::sin(6.2831853f * (t * (0.55f + 0.3f * AP_Hash01(id, 0xB2)) + AP_Hash01(id, 0xB3)));
    }

    // ------------------------------------------------------------------ eine Ameise

    static constexpr int BroodBalls = AntSim::PartHashJob::BroodBalls;

    /// Umriss einer Larve (C-förmig) oder eines Kokons als Kugeln, passend zu den Formen in AntMeshKit.
    static const float4* AP_BroodShape(bool larva)
    {
        // an die gezeichneten Formen angepasst: höchstens 5 % (Larve) und 1 % (Kokon) der Länge daneben, sonst sinken Beine sichtbar ein
        static const float4 L[BroodBalls] = { float4(0, 0.294f, -0.167f, 0.235f), float4(0, 0.152f, -0.294f, 0.266f), float4(0, -0.011f, -0.325f, 0.259f),
            float4(0, -0.178f, -0.177f, 0.234f), float4(0, -0.217f, 0.076f, 0.179f), float4(0, -0.085f, 0.292f, 0.068f) };
        static const float4 C[BroodBalls] = { float4(0, 0.004f, -0.368f, 0.126f), float4(0, 0.009f, -0.213f, 0.175f), float4(0, 0.012f, -0.054f, 0.192f),
            float4(0, 0.011f, 0.096f, 0.192f), float4(0, 0.009f, 0.227f, 0.177f), float4(0, 0.004f, 0.358f, 0.136f) };
        return larva ? L : C;
    }

    static void AP_BroodBalls(PoseFrame& f, const Inst& i, bool larva)
    {
        const float s = i.scale.z;
        const float4* shape = AP_BroodShape(larva);
        for (int q = 0; q < BroodBalls; q++)
        {
            const float4& b = shape[q];
            const float3 p = i.pos + i.up * (b.y * s) + i.fwd * (b.z * s);
            f.broodBalls.push_back(float4(p.x, p.y, p.z, b.w * s));
        }
        f.broodAt.push_back(float4(i.pos.x, i.pos.y, i.pos.z, 0.56f * s));
    }

    /// Häufchen zurechtrücken: überlappende Stücke drücken sich auseinander, sinken ab und bleiben vor den Kammerwänden.
    /// Nur Stücke, die noch nicht ruhen (und ihre Nachbarn), werden gerechnet.
    /// Längsachse eines Eis: sie kleben kreuz und quer aneinander, nicht alle flach
    static float3 AP_EggFwd(float yaw, uint32_t id)
    {
        return m::normalizesafe(float3(std::sin(yaw), 0.9f * (AP_Hash01(id, 992) - 0.5f), std::cos(yaw)), float3(0, 0, 1));
    }
    static void AP_SettleBrood(PoseFrame& f, const AntSim::SimWorld& w, std::unique_ptr<AP_CavityField>& field)
    {
        using Rest = PoseFrame::BroodRest;
        auto& R = f.broodRest;
        f.broodMoving = 0;
        std::vector<int> lie;
        bool any = false;
        // Körper, die in einem Stück stecken, schieben es beiseite (die Ameise weicht über AntMotion::BroodShape zugleich aus)
        struct Press { int q; AntSim::BodyPart part; };
        std::vector<Press> press;
        std::unordered_map<int64_t, std::vector<int>> grid;
        const float C = 0.45f;
        auto cellOf = [&](float x) { return (int64_t)std::floor(x / C) + 100000; };
        auto id = [](int64_t x, int64_t y, int64_t z) { return (x << 42) ^ (y << 21) ^ z; };
        float3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
        for (int i = 0; i < (int)R.size(); i++)
            if (R[(size_t)i].seen && R[(size_t)i].init)
            {
                const float3 at = R[(size_t)i].pos;
                grid[id(cellOf(at.x), cellOf(at.y), cellOf(at.z))].push_back((int)lie.size());
                lo = m::min(lo, at); hi = m::max(hi, at);
                lie.push_back(i);
            }
        lo = lo - float3(C, C, C); hi = hi + float3(C, C, C);
        for (int i = 0; i < w.Ants.Ants.Length() && !lie.empty(); i++)
        {
            const AntSim::AntBody& bd = w.Motion.Bodies[i];
            if (w.Ants.Ants[i].state == AntSim::AntState::Unborn || !bd.init) continue;
            const float3 th = bd.thorax;
            if (th.x < lo.x || th.y < lo.y || th.z < lo.z || th.x > hi.x || th.y > hi.y || th.z > hi.z) continue;
            AntSim::BodyPart bp[3];
            AntSim::BodyParts::Of(bd, w.Ants.Ants[i].state == AntSim::AntState::Queen, bp);
            const int64_t cx = cellOf(bd.thorax.x), cy = cellOf(bd.thorax.y), cz = cellOf(bd.thorax.z);
            for (int64_t x = cx - 1; x <= cx + 1; x++) for (int64_t y = cy - 1; y <= cy + 1; y++) for (int64_t z = cz - 1; z <= cz + 1; z++)
            {
                auto it = grid.find(id(x, y, z));
                if (it == grid.end()) continue;
                for (int q : it->second)
                {
                    Rest& b = R[(size_t)lie[(size_t)q]];
                    for (int k = 0; k < 3; k++)
                    {
                        float3 pa, pb;
                        const float gap = AntSim::BodyParts::SegmentDistance(bp[k].a, bp[k].b, b.pos, b.pos, pa, pb) - bp[k].r - 0.52f * b.len;
                        if (gap >= 0.0f) continue;
                        press.push_back({ q, bp[k] });
                    }
                }
            }
        }
        // erst jetzt wecken: nur Stücke, in denen wirklich ein Körper steckt
        for (const Press& pr : press)
        {
            Rest& b = R[(size_t)lie[(size_t)pr.q]];
            if (b.still < 12) continue;
            const float3 fwd(std::sin(b.yaw), 0.0f, std::cos(b.yaw));
            const float3 up = m::normalizesafe(float3(std::cos(b.yaw) * b.roll, 1.0f, -std::sin(b.yaw) * b.roll), float3(0, 1, 0));
            for (int k = 0; k < BroodBalls; k++)
            {
                const bool egg = b.stage == AntSim::Brood::Egg;
                if (egg && k > 0) break;
                const float4 c = egg ? float4(0, 0, 0, 0.33f) : AP_BroodShape(b.stage == AntSim::Brood::Larva)[k];
                const float3 at = b.pos + up * (c.y * b.len) + fwd * (c.z * b.len);
                float3 pa, pb;
                if (AntSim::BodyParts::SegmentDistance(pr.part.a, pr.part.b, at, at, pa, pb) < pr.part.r + c.w * b.len - 0.02f) { b.still = 0; b.age = 40; break; }
            }
        }
        // Richtungen für die Wände: auch schräg, sonst ragt ein schräg liegender Kokon mit dem Ende in die Kammerwand und wird gerade abgeschnitten
        static const float g3 = 0.57735f;
        static const float3 dirs[14] = { float3(1, 0, 0), float3(-1, 0, 0), float3(0, 1, 0), float3(0, -1, 0), float3(0, 0, 1), float3(0, 0, -1),
            float3(g3, g3, g3), float3(-g3, g3, g3), float3(g3, -g3, g3), float3(-g3, -g3, g3), float3(g3, g3, -g3), float3(-g3, g3, -g3), float3(g3, -g3, -g3), float3(-g3, -g3, -g3) };
        // reihum ein ruhendes Stück je Aufruf: hat sich die Wand davor verändert (Ablagerung), rückt es noch einmal
        if (!lie.empty() && !f.broodFresh)
        {
            Rest& b = R[(size_t)lie[(size_t)(f.broodLook++ % lie.size())]];
            if (b.still >= 12 && b.stage != AntSim::Brood::Egg)
            {
                if (!field) field.reset(new AP_CavityField(w));
                const float3 fwd(std::sin(b.yaw), 0.0f, std::cos(b.yaw));
                const float3 up = m::normalizesafe(float3(std::cos(b.yaw) * b.roll, 1.0f, -std::sin(b.yaw) * b.roll), float3(0, 1, 0));
                float deep = 0.0f;
                for (int k = 0; k < BroodBalls; k++)
                {
                    const float4& c = AP_BroodShape(b.stage == AntSim::Brood::Larva)[k];
                    const float3 at = b.pos + up * (c.y * b.len) + fwd * (c.z * b.len);
                    for (const float3& v : dirs)
                        for (float t : { 0.9f, 0.7f, 0.4f })
                        {
                            if (!field->Solid(at + v * (c.w * b.len * t))) break;
                            deep = m::max(deep, c.w * b.len * (1.0f - t));
                        }
                }
                // nur wecken, wenn es schlimmer ist als beim letzten Mal: eingeklemmte Stücke sollen Ruhe geben
                if (deep > b.wallDeep + 0.008f) { b.wallDeep = deep; b.still = 0; b.age = 60; b.openAge = 0; }
            }
        }
        for (int i : lie) any = any || R[(size_t)i].still < 12;
        if (!any) return;
        if (!field) field.reset(new AP_CavityField(w));
        AP_CavityField& F = *field;
        struct Ball { float3 at; float r; };
        const int count = (int)lie.size();
        std::vector<Ball> balls((size_t)count * BroodBalls);
        std::vector<float3> push((size_t)count);
        std::vector<float> turn((size_t)count), touch((size_t)count), squeeze((size_t)count);
        auto ballsOf = [&](int q)
        {
            const Rest& b = R[(size_t)lie[(size_t)q]];
            const float3 fwd(std::sin(b.yaw), 0.0f, std::cos(b.yaw));
            const float3 up = m::normalizesafe(float3(std::cos(b.yaw) * b.roll, 1.0f, -std::sin(b.yaw) * b.roll), float3(0, 1, 0));
            for (int k = 0; k < BroodBalls; k++)
            {
                Ball& o = balls[(size_t)(q * BroodBalls + k)];
                if (b.stage == AntSim::Brood::Egg) { o.at = b.pos + AP_EggFwd(b.yaw, (uint32_t)lie[(size_t)q]) * ((k == 0 ? 0.2f : -0.2f) * b.len); o.r = k < 2 ? 0.29f * b.len : 0.0f; continue; }
                const float4& c = AP_BroodShape(b.stage == AntSim::Brood::Larva)[k];
                o.at = b.pos + up * (c.y * b.len) + fwd * (c.z * b.len);
                o.r = c.w * b.len;
            }
        };
        for (int q = 0; q < count; q++) ballsOf(q);
        // Paare in Reichweite, einmal je Bild gesucht (die Stücke rücken je Bild nur wenig), beim ersten Aufbau öfter
        std::vector<std::pair<int, int>> pairs;
        auto findPairs = [&]
        {
            pairs.clear();
            grid.clear();
            for (int q = 0; q < count; q++)
            {
                const Rest& b = R[(size_t)lie[(size_t)q]];
                const int64_t cx = cellOf(b.pos.x), cy = cellOf(b.pos.y), cz = cellOf(b.pos.z);
                for (int64_t x = cx - 1; x <= cx + 1; x++) for (int64_t y = cy - 1; y <= cy + 1; y++) for (int64_t z = cz - 1; z <= cz + 1; z++)
                {
                    auto it = grid.find(id(x, y, z));
                    if (it == grid.end()) continue;
                    for (int o : it->second)
                    {
                        const Rest& a = R[(size_t)lie[(size_t)o]];
                        const float reach = 0.52f * (a.len + b.len) + 0.02f;
                        if (m::lengthsq(a.pos - b.pos) < reach * reach) pairs.emplace_back(o, q);
                    }
                }
                grid[id(cx, cy, cz)].push_back(q);
            }
        };
        findPairs();
        // wer sich bewegt, weckt seine Nachbarn
        for (const auto& pr : pairs)
        {
            Rest &a = R[(size_t)lie[(size_t)pr.first]], &b = R[(size_t)lie[(size_t)pr.second]];
            if (a.age < 30 && b.still >= 12) { b.still = 0; b.age = 30; } // nur frisch bewegte wecken, sonst nie Ruhe
            if (b.age < 30 && a.still >= 12) { a.still = 0; a.age = 30; }
        }
        std::vector<float3> before((size_t)count);
        for (int q = 0; q < count; q++) before[(size_t)q] = R[(size_t)lie[(size_t)q]].pos;
        // nie durch eine Wand vom Platz weg (sonst läge es hinter der Kammerecke im Freien): bis vor die Wand zurück
        auto behindWall = [&](Rest& b)
        {
            const float3 way = b.pos - b.home;
            if (m::lengthsq(way) <= 0.05f * 0.05f || F.Solid(b.home)) return;
            for (int k = 1; k <= 8; k++)
                if (F.Solid(b.home + way * (k / 8.0f))) { b.pos = b.home + way * ((k - 1) / 8.0f); return; }
        };
        // Ein ganz neues Bild (Start, Laden, Schnitt) wird gleich fertig gerechnet, sonst rückt alles sichtbar langsam nach
        const int rounds = f.broodFresh ? m::clamp(40000 / m::max(1, count), 60, 300) : 3; // sehr viel Brut: Ladezeit begrenzen
        for (int it = 0; it < rounds; it++)
        {
            if (it > 0 && it % 5 == 0)
            {
                // Beim ersten Aufbau rücken Stücke weit genug, um an neue Nachbarn zu geraten. Und wer hinter eine Wand geriet, muss
                // schon jetzt zurück: erst ganz am Ende landete er wieder mitten in den anderen.
                for (int q = 0; q < count; q++) { behindWall(R[(size_t)lie[(size_t)q]]); ballsOf(q); }
                findPairs();
            }
            for (int q = 0; q < count; q++) { push[(size_t)q] = float3(0, 0, 0); turn[(size_t)q] = 0.0f; touch[(size_t)q] = 0.0f; squeeze[(size_t)q] = 0.0f; }
            for (const auto& pr : pairs)
            {
                const Rest &a = R[(size_t)lie[(size_t)pr.first]], &b = R[(size_t)lie[(size_t)pr.second]];
                if (a.still >= 12 && b.still >= 12) continue;
                float deep = 0.0005f;
                float3 n(0, 0, 0), at(0, 0, 0);
                for (int x = 0; x < BroodBalls; x++)
                {
                    const Ball& p = balls[(size_t)(pr.first * BroodBalls + x)];
                    if (p.r <= 0.0f) continue;
                    for (int y = 0; y < BroodBalls; y++)
                    {
                        const Ball& o = balls[(size_t)(pr.second * BroodBalls + y)];
                        const float need = p.r + o.r;
                        const float3 d = p.at - o.at;
                        const float l2 = m::lengthsq(d);
                        if (o.r <= 0.0f || l2 >= need * need) continue;
                        const float l = std::sqrt(l2);
                        if (need - l <= deep) continue;
                        deep = need - l;
                        const float an = AP_Hash01((uint32_t)lie[(size_t)pr.first], (uint32_t)lie[(size_t)pr.second]) * 6.283f;
                        n = l > 1e-4f ? d / l : float3(std::cos(an), 0.3f, std::sin(an));
                        at = o.at + n * o.r;
                    }
                }
                if (deep <= 0.0005f) continue;
                const float ma = a.len * a.len, mb = b.len * b.len, share = mb / (ma + mb); // das kleinere weicht mehr
                const float3 pa = n * (deep * share * 0.6f), pb = n * (-deep * (1.0f - share) * 0.6f);
                push[(size_t)pr.first] += pa; push[(size_t)pr.second] += pb;
                touch[(size_t)pr.first] += 1.0f; touch[(size_t)pr.second] += 1.0f;
                squeeze[(size_t)pr.first] += m::length(pa); squeeze[(size_t)pr.second] += m::length(pb);
                const float3 ra = at - a.pos, rb = at - b.pos;
                turn[(size_t)pr.first] += (ra.z * pa.x - ra.x * pa.z) / m::max(0.12f * ma, 1e-5f);
                turn[(size_t)pr.second] += (rb.z * pb.x - rb.x * pb.z) / m::max(0.12f * mb, 1e-5f);
            }
            for (const Press& pr : press)
            {
                if (R[(size_t)lie[(size_t)pr.q]].still >= 12) continue;
                float deep = 0.012f;
                float3 n(0, 0, 0);
                for (int k = 0; k < BroodBalls; k++)
                {
                    const Ball& o = balls[(size_t)(pr.q * BroodBalls + k)];
                    if (o.r <= 0.0f) continue;
                    float3 pa, pb;
                    const float l = AntSim::BodyParts::SegmentDistance(pr.part.a, pr.part.b, o.at, o.at, pa, pb);
                    if (pr.part.r + o.r - l <= deep || l < 1e-5f) continue;
                    deep = pr.part.r + o.r - l;
                    n = (pb - pa) / l;
                }
                push[(size_t)pr.q] += n * ((deep - 0.012f) * 0.5f);
                touch[(size_t)pr.q] += 1.0f;
            }
            for (int q = 0; q < count; q++)
            {
                Rest& b = R[(size_t)lie[(size_t)q]];
                if (b.still >= 12) continue;
                const float soft = 1.0f / std::sqrt(m::max(1.0f, touch[(size_t)q]));
                const float calm = f.broodFresh ? 1.0f : 1.0f / (1.0f + b.age * 0.03f); // beruhigt sich: kein endloses Hin und Her
                float3 d = push[(size_t)q] * (soft * calm);
                // von mehreren Seiten eingeklemmt: seitlich hebt sich der Druck auf, das Stück weicht nach oben auf den Haufen aus
                const float jam = squeeze[(size_t)q] - m::length(push[(size_t)q]);
                const float lift = jam > 0.0f && (push[(size_t)q].y >= -0.2f * squeeze[(size_t)q]) ? jam * calm * (0.4f + 1.2f * AP_Hash01((uint32_t)lie[(size_t)q], 77)) : 0.0f;
                const float lim = 0.02f, l = m::length(d);
                if (l > lim) d = d * (lim / l);
                b.pos += d + float3(0, lift - m::min(0.0015f, 0.006f * b.len) * calm, 0); // Gewicht (Eier leicht, sonst drückt es sie in den Boden)
                if (b.stage != AntSim::Brood::Egg) b.yaw += m::clamp(turn[(size_t)q] * soft * calm, -0.08f, 0.08f);
                // nicht vom Platz wegwandern: dort sucht die Pflegerin es
                float3 h = b.pos - b.home;
                const float away = m::length(h);
                if (away > 0.42f) b.pos = b.home + h * (0.42f / away);
                // vor den Wänden und auf dem Boden bleiben
                ballsOf(q);
                float3 back(0, 0, 0);
                // Richtungen, in denen auch mit etwas Luft keine Wand war, erst wieder prüfen, wenn das Stück gerückt ist (oder nach
                // einer halben Sekunde, es wird ja gegraben)
                if (b.openAge <= 0 || m::lengthsq(b.pos - b.openAt) > 0.015f * 0.015f || std::fabs(b.yaw - b.openYaw) > 0.05f)
                { for (uint16_t& o : b.open) o = 0; b.openAge = 30; b.openAt = b.pos; b.openYaw = b.yaw; }
                for (int k = 0; k < BroodBalls; k++)
                {
                    const Ball& o = balls[(size_t)(q * BroodBalls + k)];
                    if (o.r <= 0.0f) continue;
                    for (int n = 0; n < 14; n++)
                    {
                        const float3 v = dirs[n];
                        const uint16_t bit = (uint16_t)(1 << n);
                        if (b.open[k] & bit) continue;
                        float in = 0.0f;
                        for (float t : { 0.95f, 0.6f, 0.2f })
                        {
                            if (!F.Solid(o.at + v * (o.r * t)))
                                {
                                    // außen frei: innen auch
                                    if (t > 0.9f && !F.Solid(o.at + v * (o.r * t + 0.03f))) b.open[k] = (uint16_t)(b.open[k] | bit);
                                    break;
                                }
                            in = 1.0f - t + 0.05f;
                        }
                        if (in <= 0.0f) continue;
                        const float3 m1 = v * (-in * o.r * 0.6f);
                        // stärkster Druck je Achse und Richtung
                        if (std::fabs(m1.x) > std::fabs(back.x)) back.x = m1.x;
                        if (std::fabs(m1.y) > std::fabs(back.y) || (m1.y > 0.0f && back.y <= 0.0f)) back.y = m1.y;
                        if (std::fabs(m1.z) > std::fabs(back.z)) back.z = m1.z;
                    }
                }
                if (m::lengthsq(back) > 0.0f) { b.pos += back; ballsOf(q); } // die Wand geht vor: lieber enger liegen als hinausragen
            }
        }
        for (int q = 0; q < count; q++)
        {
            Rest& b = R[(size_t)lie[(size_t)q]];
            if (b.still >= 12) continue;
            f.broodMoving++;
            behindWall(b);
            b.openAge--;
            // höchstens 0,1 mm je Bild (außer beim ersten Aufbau): die Brut gleitet, sie springt nicht
            float3 d = b.pos - before[(size_t)q];
            const float l = m::length(d);
            if (!f.broodFresh && l > 0.010f) b.pos = before[(size_t)q] + d * (0.010f / l);
            if (l < 0.0006f) b.still++; else b.still = 0;
            if (f.broodFresh) b.still = 0;
            if (++b.age > 150) b.still = 12; // zu eng zum Ruhen: irgendwann bleibt es trotzdem liegen
        }
        f.broodFresh = false;
    }

    /// Schiebt p aus den Kugeln heraus (nach oben bevorzugt: eine Ameise steht auf der Brut).
    static float3 AP_OutOfBrood(const std::vector<float4>& balls, float3 p, float skin)
    {
        for (int pass = 0; pass < 7; pass++)
        {
            bool hit = false;
            for (const float4& b : balls)
            {
                const float3 d = p - float3(b.x, b.y, b.z);
                const float need = b.w + skin, l2 = m::lengthsq(d);
                if (l2 >= need * need) continue;
                // Weg entlang der bevorzugten Richtung bis zur Oberfläche: am Rand 0, also ohne Sprung. Nie nach unten (in den
                // Boden); wer unter die Rundung gerät, wird mit der Tiefe zunehmend nach oben geholt
                const float3 dir = m::normalizesafe(float3(d.x, m::max(d.y, 0.0f) + 0.6f * need, d.z), float3(0, 1, 0));
                const float along = m::dot(d, dir);
                float way = std::sqrt(m::max(0.0f, along * along + need * need - l2)) - along;
                if (along < 0.0f) way *= m::saturate((need - std::sqrt(l2)) / (0.25f * need));
                p = p + dir * way;
                hit = true;
            }
            if (!hit) break;
        }
        return p;
    }

    /// Kugeln der Brut in Reichweite einer Ameise. Gibt false zurück, wenn keine da ist.
    static bool AP_BroodAround(const PoseFrame& f, const AntSim::AntBody& b, std::vector<float4>& around)
    {
        around.clear();
        const float reach = 0.42f * m::max(b.scale, 0.5f);
        for (size_t i = 0; i < f.broodAt.size(); i++)
        {
            const float4& c = f.broodAt[i];
            const float R = reach + c.w;
            if (m::lengthsq(float3(c.x, c.y, c.z) - b.thorax) < R * R) around.insert(around.end(), f.broodBalls.begin() + (std::ptrdiff_t)(i * BroodBalls), f.broodBalls.begin() + (std::ptrdiff_t)(i * BroodBalls + BroodBalls));
        }
        return !around.empty();
    }

    static constexpr float AP_AntRange = 8.0f;   // an Nachbarinnen vorbei nur nah, das kostet am meisten (cm)
    static constexpr float AP_LimbRange = 14.0f; // weiter weg sieht man nicht, ob ein Bein durch etwas hindurchgeht (cm)
    /// Wie oft eine Ameise neu rechnet, wie ihre Glieder an Nachbarinnen vorbeikommen: die nächsten 40 jedes 2. Bild, bis zur 120. jedes 4. und
    /// so weiter. Zusammen höchstens rund 95 Ameisen je Bild
    static constexpr int AP_LimbRanks = 3;
    static constexpr int AP_LimbRank[AP_LimbRanks] = { 40, 120, 300 };
    static constexpr int AP_LimbPasses = 2;
    static constexpr float AP_LimbFollow = 25.0f; // so schnell folgt das Glied dem neuen Weg (je Sekunde)
    static constexpr float AP_AntCell = 0.6f;    // Suchgitter der Ameisen-Körper (cm)
    static unsigned AP_LimbEvery(const PoseFrame& f, float dist)
    {
        unsigned every = 2u;
        for (int k = 0; k < AP_LimbRanks; k++) if (dist >= f.limbNear[k]) every = 4u << k;
        return every;
    }
    static int AP_AntSlot(int x, int y, int z) { return (int)(((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u) & 1023u); }

    /// Körper einer Ameise als Kugeln merken (Maße der gezeichneten Formen, etwas knapper)
    static void AP_KeepBody(PoseFrame& f, const AntSim::AntBody& b, unsigned id, bool queen)
    {
        const float s = b.scale > 0.0f ? b.scale : 1.0f;
        const float3 axis = m::normalizesafe(b.thorax - b.gaster, float3(0, 0, 1));
        const float wide = queen ? 0.068f * s : 0.046f * s * (1.0f + 0.3f * b.fill), half = (queen ? 0.075f : 0.042f) * s;
        auto ball = [&](float3 p, float r) { f.antBalls.push_back(float4(p.x, p.y, p.z, r)); };
        const float3 rear = b.thorax - axis * (AntSim::BodyParts::GasterAt(queen) * s); // dort ist er gezeichnet, nicht an b.gaster
        ball(rear + axis * half, wide * 0.92f); ball(rear, wide); ball(rear - axis * half, wide * 0.82f);
        ball(b.thorax + axis * (0.026f * s), (queen ? 0.034f : 0.023f) * s); ball(b.thorax - axis * (0.026f * s), (queen ? 0.032f : 0.020f) * s);
        ball(b.head, (queen ? 0.038f : 0.034f) * s);
        f.antAt.push_back(float4(b.thorax.x, b.thorax.y, b.thorax.z, AntSim::BodyParts::GasterAt(queen) * s + half + wide));
        f.antOf.push_back(id);
        if (f.antGrid.size() != 1024) f.antGrid.assign(1024, -1);
        const int slot = AP_AntSlot((int)std::floor(b.thorax.x / AP_AntCell), (int)std::floor(b.thorax.y / AP_AntCell), (int)std::floor(b.thorax.z / AP_AntCell));
        f.antNext.push_back(f.antGrid[(size_t)slot]);
        f.antGrid[(size_t)slot] = (int)f.antOf.size() - 1;
    }

    /// Kugeln der Nachbarinnen in Reichweite anhängen (nicht die eigenen)
    static void AP_AntsAround(const PoseFrame& f, float3 thorax, float scale, unsigned id, std::vector<float4>& around)
    {
        if (f.antOf.empty()) return;
        const float reach = 0.30f * m::max(scale, 0.5f);
        const int x0 = (int)std::floor((thorax.x - 0.55f) / AP_AntCell), x1 = (int)std::floor((thorax.x + 0.55f) / AP_AntCell);
        const int y0 = (int)std::floor((thorax.y - 0.55f) / AP_AntCell), y1 = (int)std::floor((thorax.y + 0.55f) / AP_AntCell);
        const int z0 = (int)std::floor((thorax.z - 0.55f) / AP_AntCell), z1 = (int)std::floor((thorax.z + 0.55f) / AP_AntCell);
        int seen[27], ns = 0;
        for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++)
        {
            const int slot = AP_AntSlot(x, y, z);
            bool twice = false;
            for (int q = 0; q < ns; q++) twice = twice || seen[q] == slot;
            if (twice || ns >= 27) continue;
            seen[ns++] = slot;
            for (int i = f.antGrid[(size_t)slot]; i >= 0; i = f.antNext[(size_t)i])
            {
                const float4& c = f.antAt[(size_t)i];
                const float R = reach + c.w;
                if (f.antOf[(size_t)i] == id || m::lengthsq(float3(c.x, c.y, c.z) - thorax) > R * R) continue;
                for (int k = 0; k < PoseFrame::AntBalls; k++)
                {
                    const float4& q = f.antBalls[(size_t)(i * PoseFrame::AntBalls + k)];
                    const float near2 = (reach - 0.06f) + q.w;
                    if (m::lengthsq(float3(q.x, q.y, q.z) - thorax) < near2 * near2) around.push_back(q);
                }
            }
        }
    }

    /// Fühler nicht durch die Erdwand stecken: läuft er mitten hindurch, faltet er sich so weit wie nötig an den Kopf, wie es Ameisen in
    /// engen Gängen tun (Schaft nach hinten, Geißel nach vorn). Mit der Spitze die Wand betasten ist erlaubt.
    static void AP_FeelerOutOfWall(const AntSim::SimWorld& w, float3* p, float3 back, float3 fold)
    {
        const AntSim::GridInfo& g = w.Soil.Grid;
        auto solid = [&](float3 q)
        {
            const int3 c = g.WorldToCell(q);
            return g.InBounds(c) && c.y < w.Soil.InitialHeight[c.x + g.size.x * c.z] && w.Soil.Cells[g.Index(c)] != AntSim::CellType::Air;
        };
        auto bad = [&](const float3* q) { return solid(q[1]) || solid(q[1] + (q[2] - q[1]) * 0.35f) || solid(q[1] + (q[2] - q[1]) * 0.7f); };
        if (!bad(p)) return;
        const float l0 = m::distance(p[0], p[1]), l1 = m::distance(p[1], p[2]);
        const float3 d0 = m::normalizesafe(p[1] - p[0], back), d1 = m::normalizesafe(p[2] - p[1], fold);
        float3 q[3] = { p[0], p[1], p[2] };
        auto pose = [&](float t)
        {
            q[1] = q[0] + m::normalizesafe(d0 + (back - d0) * t, back) * l0;
            q[2] = q[1] + m::normalizesafe(d1 + (fold - d1) * t, fold) * l1;
        };
        float lo = 0.0f, hi = 1.0f;
        for (int k = 1; k <= 8; k++) { hi = 0.125f * (float)k; pose(hi); if (!bad(q)) break; lo = hi; }
        for (int k = 0; k < 4 && lo < hi; k++) { const float t = 0.5f * (lo + hi); pose(t); if (bad(q)) lo = t; else hi = t; }
        pose(hi);
        p[1] = q[1]; p[2] = q[2];
    }

    /// Bein oder Fühler (Kette aus n Punkten, p[0] sitzt am Körper fest) um die Brut herumführen: Jede Strecke wird an ihrer
    /// tiefsten Stelle aus jeder Kugel geschoben, dabei bleiben die Glieder ungefähr gleich lang. Beginnt jedes Bild bei der
    /// Haltung aus der Simulation, darum folgt das Glied ihr weich und merkt sich nichts. thick = halbe Dicke je Strecke.
    static void AP_LimbOutOfBrood(const std::vector<float4>& around, float3* p, int n, const float* thick, int passes = 6)
    {
        const float skin = m::max(thick[0], m::max(thick[1], thick[n - 2])); // dickstes Glied: nur zum Vorsortieren
        static thread_local std::vector<float4> balls;
        float len[4] = { 0, 0, 0, 0 };
        float3 lo = p[0], hi = p[0]; // Hüllkasten des Glieds mit etwas Luft zum Ausweichen
        for (int k = 1; k < n; k++)
        {
            lo = float3(m::min(lo.x, p[k].x), m::min(lo.y, p[k].y), m::min(lo.z, p[k].z));
            hi = float3(m::max(hi.x, p[k].x), m::max(hi.y, p[k].y), m::max(hi.z, p[k].z));
        }
        const float3 air(0.05f, 0.05f, 0.05f);
        lo = lo - air; hi = hi + air;
        for (int k = 0; k + 1 < n; k++) len[k] = m::distance(p[k], p[k + 1]);
        // nur Kugeln, die das Glied überhaupt erreichen kann (die meisten Beine berühren keine Brut)
        balls.clear();
        bool touches = false;
        for (const float4& b : around)
        {
            const float3 c(b.x, b.y, b.z);
            const float need = b.w + skin;
            if (c.x < lo.x - need || c.x > hi.x + need || c.y < lo.y - need || c.y > hi.y + need || c.z < lo.z - need || c.z > hi.z + need || b.w <= 0.0f) continue;
            float close = 1e9f;
            for (int k = 0; k + 1 < n; k++)
            {
                const float3 d = p[k + 1] - p[k];
                const float t = m::saturate(m::dot(c - p[k], d) / m::max(m::lengthsq(d), 1e-9f));
                const float l2 = m::lengthsq(p[k] + d * t - c), own = b.w + thick[k];
                close = m::min(close, l2);
                touches = touches || l2 < own * own;
            }
            if (close >= (need + 0.05f) * (need + 0.05f)) continue; // etwas Luft: das Glied weicht ja aus
            balls.push_back(b);
        }
        if (!touches) return;
        p[n - 1] = AP_OutOfBrood(balls, p[n - 1], thick[n - 2]); // der Fuß steht auf der Brut
        for (int pass = 0; pass < passes; pass++)
        {
            float worst = 0.0f;
            for (const float4& b : balls)
            {
                const float3 c(b.x, b.y, b.z);
                for (int k = 0; k + 1 < n; k++)
                {
                    const float need = b.w + thick[k];
                    const float3 d = p[k + 1] - p[k];
                    float t = m::saturate(m::dot(c - p[k], d) / m::max(m::lengthsq(d), 1e-9f));
                    if (k == 0) t = m::max(t, 0.25f); // das Ende am Körper kann nicht weichen
                    const float3 away = p[k] + d * t - c;
                    const float l2 = m::lengthsq(away);
                    if (l2 >= need * need) continue;
                    const float l = std::sqrt(l2);
                    worst = m::max(worst, need - l);
                    // mitten durch: nach oben, sonst auf dem kürzesten Weg
                    const float3 dir = m::normalizesafe(away + float3(0, 0.35f * (need - l), 0), float3(0, 1, 0));
                    const float a = k == 0 ? 0.0f : 1.0f - t, w = a * a + t * t;
                    const float3 move = dir * ((need - l) / m::max(w, 0.15f));
                    if (k > 0) p[k] = p[k] + move * a;
                    p[k + 1] = p[k + 1] + move * t;
                }
            }
            if (worst < 0.004f) break; // unter 0,04 mm sieht man nichts
            for (int k = 0; k + 1 < n; k++)
            {
                const float3 d = p[k + 1] - p[k];
                const float l = m::length(d), want = m::clamp(l, 0.88f * len[k], 1.12f * len[k]);
                if (l < 1e-6f || l == want) continue;
                const float3 fix = d * ((want - l) / l);
                if (k == 0) p[1] = p[1] + fix;
                else { p[k] = p[k] - fix * 0.5f; p[k + 1] = p[k + 1] + fix * 0.5f; }
            }
        }
    }

    /// Wohin die Nachbarinnen ein Glied schieben: Versatz je Punkt gegenüber der Haltung aus der Simulation (ohne den Ansatz am Körper)
    static void AP_LimbAim(const std::vector<float4>& others, const float3* p, int n, const float* thick, float3* aim)
    {
        float3 q[4];
        for (int k = 0; k < n; k++) q[k] = p[k];
        AP_LimbOutOfBrood(others, q, n, thick, AP_LimbPasses);
        for (int k = 1; k < n; k++) aim[k - 1] = q[k] - p[k];
    }

    /// Alle vorgemerkten Haltungen auf allen Kernen rechnen
    static void AP_SolveLimbs(PoseFrame& f)
    {
        using AntSim::RigLayout;
        AntSim::Jobs::ParallelFor((int)f.limbWork.size(), 4, [&f](int from, int to)
        {
            static thread_local std::vector<float4> others;
            const float thin[3] = { 0.006f, 0.006f, 0.006f };
            for (int i = from; i < to; i++)
            {
                const PoseFrame::LimbWork& w = f.limbWork[(size_t)i];
                others.clear();
                AP_AntsAround(f, w.thorax, w.scale, w.id, others);
                if (others.empty()) { w.shift->Aim0(); continue; }
                for (int k = 0; k < RigLayout::Legs; k++) AP_LimbAim(others, w.leg[k], 4, thin, &w.shift->aim[k * 3]);
                for (int k = 0; k < 2; k++) AP_LimbAim(others, w.feeler[k], 3, thin, &w.shift->aim[RigLayout::Legs * 3 + k * 2]);
            }
        });
        f.limbWork.clear();
    }

    /// Körperzittern: Lasius zittert auf der Stelle mit dem ganzen Körper, wenn sie Pilzsporen bemerkt (Alarm::Shake).
    /// ANNAHME: Ausschlag (0,06 mm) und Takt (rund 9 je Sekunde) sind geschätzt, die Quelle nennt keine Zahlen.
    static float3 AP_Shake(PoseFrame& f, const AntLook& a)
    {
        auto it = f.shake.find(a.id);
        if (it == f.shake.end())
        {
            if (!a.shaking || f.time <= 0.0f) return float3(0, 0, 0);
            it = f.shake.emplace(a.id, 0.0f).first;
        }
        it->second = m::lerp(a.shaking ? 1.0f : 0.0f, it->second, std::exp(-f.dt * 12.0f));
        const float k = it->second;
        if (!a.shaking && k < 0.02f) { f.shake.erase(it); return float3(0, 0, 0); }
        const AntSim::AntBody& b = *a.body;
        const float3 fwd = m::normalizesafe(b.head - b.gaster, float3(0, 0, 1)), side = m::normalizesafe(m::cross(b.up, fwd), float3(1, 0, 0));
        // kein reiner Sinus: Takt und Richtung schwanken, und jede Ameise zittert anders
        const float w = 6.283f * (f.time * 9.0f + 0.35f * AP_Drift(f.time * 3.0f, a.id, 0xC5)) + 6.283f * AP_Hash01(a.id, 0xC6);
        return (fwd * std::sin(w) + side * (0.45f * std::sin(w * 1.37f + 1.0f))) * (0.006f * m::max(b.scale, 0.5f) * k * (0.8f + 0.2f * AP_Drift(f.time * 4.0f, a.id, 0xC7)));
    }

    static void AP_AddAnt(PoseFrame& f, const AntLook& a, const PoseSettings& ps);

    /// Kieferlänge (Größe 1, cm), wie die Steam-Ameise
    static const float AP_JawLength = 0.0388f;
    /// Winkel des Kiefers nach außen (Bogenmaß) aus der Öffnung 0,25 (geschlossen, Spitzen kreuzen sich) … 1
    static float AP_JawAngle(float open) { return -0.36f + (open - 0.25f) * 1.3f; }
    /// Öffnung, bei der die Spitzen seitlich an einem Korn dieser Kantenlänge liegen
    static float AP_GrainJaw(float size, float s)
    {
        const float x = (0.42f * size - 0.0215f * s) / (AP_JawLength * s);
        return 0.25f + (m::clamp(std::asin(m::clamp(x, -0.3f, 0.7f)), -0.2f, 0.65f) + 0.36f) / 1.3f;
    }
    // Kiefer aus dem Scan: anderes Gelenk, und geschlossen heißt Winkel 0. Die Spitze liegt 0,03 cm vor und 0,03 cm innen neben dem Gelenk.
    static const float AP_ScanTip = 0.0300f;
    static float AP_ScanJawAngle(float open) { return (open - 0.25f) * 1.3f + 0.07f; }
    static float AP_ScanGrainJaw(float size, float s)
    {
        const float u = (0.42f * size / s + AP_ScanTip - 0.0199f) / AP_ScanTip; // = sin w + 1 - cos w
        return 0.25f + m::clamp(0.7854f + std::asin(m::clamp((u - 1.0f) * 0.7071f, -0.7071f, 0.6f)) - 0.07f, 0.0f, 0.85f) / 1.3f;
    }

    void AddAnt(PoseFrame& f, const AntLook& a, const PoseSettings& ps)
    {
        const float3 d = AP_Shake(f, a);
        if (m::lengthsq(d) == 0.0f) { AP_AddAnt(f, a, ps); return; }
        using AntSim::RigLayout;
        AntSim::AntBody b = *a.body;
        b.head = b.head + d; b.thorax = b.thorax + d; b.gaster = b.gaster - d * 0.4f; // der Hinterleib schwingt gegen
        AntLook look = a;
        look.body = &b;
        float3 j[RigLayout::JointsPerAnt];
        if (a.joints != nullptr)
        {
            // die Füße bleiben stehen, Hüften und Fühler gehen mit dem Körper, die Knie halb
            for (int k = 0; k < RigLayout::JointsPerAnt; k++)
                j[k] = a.joints[k] + d * (k >= RigLayout::Legs * 3 || k % 3 == 0 ? 1.0f : k % 3 == 1 ? 0.5f : 0.0f);
            look.joints = j;
        }
        AP_AddAnt(f, look, ps);
    }

    /// Neigung des Kopfs gegen den Körper. Am Futter, beim Füttern und Tragen gilt die Richtung aus der Simulation (dort liegt das Maul
    /// genau am Ziel), dicht vor Erde hebt sie ihn, damit die Kiefer nicht darin stecken.
    static float AP_HeadNod(PoseFrame& f, const AntLook& a, const AntSim::AntBody& b, float3 level, float3 upK, float s)
    {
        const bool mouth = b.act == AntSim::FoodRole::Donor || b.act == AntSim::FoodRole::Receiver || b.act == AntSim::FoodRole::Drink || b.act == AntSim::FoodRole::FeedLarva
            || a.drinkWater || a.carryPreySize > 0.0f || a.carryWaste || a.state == AntSim::AntState::Carry || a.state == AntSim::AntState::BroodCarry;
        float want = mouth ? 0.0f : a.carryGrain ? 0.12f : AP_HeadDown * (1.0f - 0.6f * m::saturate(a.alarm)) * (a.gaitMode == AntSim::GaitMode::Meet || b.meetT > 0.0f ? 0.5f : 1.0f);
        if (want > 0.0f && a.dist < AP_LimbRange && f.world != nullptr)
        {
            const AntSim::GridInfo& g = f.world->Soil.Grid;
            auto solid = [&](float3 q)
            {
                const int3 c = g.WorldToCell(q);
                return g.InBounds(c) && c.y < f.world->Soil.InitialHeight[c.x + g.size.x * c.z] && f.world->Soil.Cells[g.Index(c)] != AntSim::CellType::Air;
            };
            for (int k = 0; k < 4 && want > 0.0f; k++)
            {
                const float3 dir = level * std::cos(want) - upK * std::sin(want), low = upK * std::cos(want) + level * std::sin(want);
                const float3 maul = b.head + (dir - level) * (AP_NeckArm * s) - low * (0.009f * s); // Unterkante der Kiefer
                if (!solid(maul + dir * (0.066f * s)) && !solid(maul + dir * (0.052f * s))) break;
                want = k == 3 ? 0.0f : want - 0.11f;
            }
        }
        if (f.time <= 0.0f) return want;
        auto it = f.nod.emplace(a.id, want).first;
        it->second += (want - it->second) * (1.0f - std::exp(-f.dt * 5.0f));
        return it->second;
    }

    static void AP_AddAnt(PoseFrame& f, const AntLook& a, const PoseSettings& ps)
    {
        f.Own(0x10000000u + a.id);
        using AntSim::RigLayout;
        AntSim::AntBody b = *a.body;
        const float s = b.scale > 0.0f ? b.scale : 1.0f;
        const bool queen = a.state == AntSim::AntState::Queen || a.sex == 1;
        const bool scan = ps.scanForm && !queen && a.sex == 0; // Kopf und Kiefer aus dem 3D-Scan
        const bool male = a.sex == 2;
        const float callow = queen || male ? 0.0f : m::saturate(1.0f - a.age / m::max(ps.callowAge, 1.0f));
        // Zufall des Tieres; eine Königin sieht in jeder Kolonie etwas anders aus, im selben Spielstand immer gleich
        const float rnd = queen && a.colony != 0 ? AP_Hash01(a.colony, 0x0E16) : AP_Hash01(a.id, 77);
        const float kind = queen ? 1.0f : male ? 2.0f : a.foreign ? 3.0f : 0.0f;
        const float4 data(callow, m::saturate(b.fill), rnd, kind);
        const float alarm = a.asleep ? 0.0f : m::saturate(a.alarm);

        const float3 up = m::normalizesafe(b.up, float3(0, 1, 0));
        const float3 axis = m::normalizesafe(b.head - b.gaster, float3(0, 0, 1));
        float3 fwdT = m::normalizesafe(b.head - b.thorax, axis);
        const float3 fwdG = m::normalizesafe(b.thorax - b.gaster, axis);
        const float3 side = m::normalizesafe(m::cross(up, fwdT), float3(1, 0, 0));
        if (scan && a.joints != nullptr)
        {
            // Der Kopf hängt wie am echten Tier schräg nach unten: von vorn sieht man das Gesicht, nicht die Kehle
            const float nod = AP_HeadNod(f, a, b, fwdT, m::normalizesafe(m::cross(fwdT, side), up), s);
            const float3 level = fwdT;
            fwdT = m::normalizesafe(level * std::cos(nod) - m::normalizesafe(m::cross(level, side), up) * std::sin(nod), level);
            b.head = b.head + (fwdT - level) * (AP_NeckArm * s);
        }
        const float3 upK = m::normalizesafe(m::cross(fwdT, side), up); // oben am KOPF: er neigt sich gegen den Körper, mit up säßen Fühler und Kiefer daneben (Spalt am Gelenkkopf)

        if (a.joints == nullptr)
        {
            // mittlere/ferne Form: ein Stück, Ursprung = Brust, Achse Brust → Kopf gemittelt
            if (a.dist >= ps.farDistance) { AP_Push(f, Part::Tiny, b.thorax, axis, up, float3(s), data); f.antsFar++; }
            else
            {
                Part p = Part::FarStand;
                if (b.speed > 0.03f * s && a.gaitMode == AntSim::GaitMode::Walk)
                    p = (Part)((int)Part::FarWalk0 + m::min(7, (int)(m::frac(b.gaitPhase) * 8.0f)));
                AP_Push(f, p, b.thorax, axis, up, float3(s), data);
                f.antsMid++;
            }
            if (a.winged && a.dist < ps.farDistance)
                AddWings(f, b.thorax + up * (queen ? 0.041f : 0.034f) * s - axis * 0.005f * s, axis, up, (queen ? 0.60f : 0.50f) * s, 0.0f);
        }
        else
        {
            f.antsNear++;
            // Atmen: die Platten des Hinterleibs schieben sich leicht ineinander, im Schlaf flacher
            const float puls = f.time > 0.0f ? AP_Breath(f.time, a.id) * (0.5f + 0.5f * m::saturate(b.awake) + alarm) : 0.0f;
            const float sw = 1.0f + 0.3f * b.fill + 0.008f * puls, sl = 1.0f + 0.12f * b.fill + 0.014f * puls; // voller Kropf dehnt den Hinterleib
            // Alarm (Formicinae): Hinterleib am Stielchen nach vorne unten gekrümmt (Säure-Spritzhaltung), bis 35°
            const float curl = -0.61f * alarm; // negativ: Spitze nach unten (um side gedreht)
            const float cc = std::cos(curl), cs = std::sin(curl);
            auto bend = [&](float3 v) { return v * cc + m::cross(side, v) * cs + side * m::dot(side, v) * (1.0f - cc); }; // Drehung um side
            const float3 pivot = b.thorax - fwdG * (queen ? 0.108f : 0.08f) * s;
            // Stielchen zwischen Brust-Ende und Hinterleib-Anfang einhängen, auch wenn der Hinterleib knickt
            auto petiole = [&](float3 from, float3 to, float ps1)
            {
                const float3 d = from - to;
                const float len = m::length(d);
                const float3 dir = m::dot(d, fwdG) > 0.25f * len ? m::normalizesafe(d, fwdG) : fwdG;
                AP_Push(f, Part::Petiole, (from + to) * 0.5f - up * (0.002f * ps1), dir, up, float3(ps1 * 0.56f, ps1, ps1 * m::clamp(len / (0.030f * ps1), 0.85f, 1.6f)), data);
            };
            const float3 fwdGa = m::normalizesafe(bend(fwdG), fwdG), upGa = m::normalizesafe(bend(up), up);
            if (queen && ps.queenParts)
            {
                AP_Push(f, Part::QueenHead, b.head, fwdT, up, float3(s), data);
                AP_Push(f, Part::QueenMesosoma, b.thorax, fwdG, up, float3(s), data);
                // Hinterleib der Königin: ohne Kropf-Dehnung und etwas kleiner/tiefer, damit er in engen Kammern nicht
                // durch die Wand ragt (Kollision rechnet mit dem Arbeiterinnen-Körper, Ride 0,05·s)
                const float qg = 0.88f * (0.95f + 0.10f * m::frac(rnd * 61.7f)); // ±5 % Umfang (Annahme), je Königin
                float3 gq = b.thorax - fwdG * (0.225f * s * (0.5f + 0.5f * qg)) - up * 0.010f * s;
                float3 gPos = pivot + bend(gq - pivot), gFwd = fwdGa, upQ = upGa;
                float gScale = 1.0f;
                if (a.world != nullptr)
                {
                    // Einpassen: der Hinterleib knickt am Stielchen zur Seite (bis ±75°) und hebt die Spitze an (bis
                    // ~40°), wenn er sonst durch Kammerwand oder -boden ragen würde. Prüfpunkte: Spitze, Ringe um die
                    // Mitte und um beide Hälften (wie die Prüfung in AntVisLab). Passt nichts: etwas kleiner zeichnen.
                    const float3 rel = gPos - pivot;
                    const float relLen = m::length(rel);
                    AP_CavityField F(*a.world); // gegen die Röntgen-Hülle prüfen, nicht gegen Zellgrenzen
                    auto misses = [&](float3 dir, float3 u0, float k, float shift) {
                        float3 c = pivot + fwdG * shift - dir * (relLen * (0.6f + 0.4f * k));
                        float3 uu = m::normalizesafe(u0 - dir * m::dot(u0, dir), up);
                        float3 sdv = m::normalizesafe(m::cross(uu, dir), side);
                        const float L = 0.17f * s * qg * k, R = 0.08f * s * qg * k;
                        int mi = (int)F.Solid(c - dir * L) * 2;
                        for (int q = 0; q < 8; q++)
                        {
                            float an = q * 0.785398f;
                            float3 rv = (sdv * std::cos(an) + uu * std::sin(an)) * R;
                            mi += (int)F.Solid(c + rv) + (int)F.Solid(c - dir * (L * 0.5f) + rv * 0.8f) + (int)F.Solid(c + dir * (L * 0.5f) + rv * 0.8f);
                        }
                        return mi;
                    };
                    static const float tryYaw[7] = { 0.0f, 0.436f, -0.436f, 0.873f, -0.873f, 1.31f, -1.31f };
                    static const float tryPitch[3] = { 0.0f, 0.35f, 0.7f };
                    static const float trySize[4] = { 1.0f, 0.9f, 0.8f, 0.72f };
                    static const float tryShift[3] = { 0.0f, 0.035f, 0.07f }; // Hinterleib dichter an die Brust (·s)
                    int bestMiss = 1 << 20;
                    float3 bestDir = gFwd, bestUp = upQ;
                    float bestK = 1.0f, bestSh = 0.0f;
                    PoseFrame::QueenFit& qf = f.queenFit;
                    if (qf.valid && qf.id == a.id && m::distance(qf.thorax, b.thorax) < 0.004f && m::dot(qf.fwd, gFwd) > 0.995f && ++qf.age < 60)
                    {
                        bestDir = qf.dir; bestUp = qf.up; bestK = qf.k; bestSh = qf.shift; bestMiss = 0;
                    }
                    else
                    {
                        for (float k : trySize)
                        {
                            for (float sh : tryShift)
                            {
                                for (float tp : tryPitch)
                                {
                                    for (float ty : tryYaw)
                                    {
                                        float c0 = std::cos(ty), s0 = std::sin(ty);
                                        float3 dy = m::normalizesafe(gFwd * c0 + m::cross(up, gFwd) * s0, gFwd);
                                        float3 dir = m::normalizesafe(dy * std::cos(tp) - up * std::sin(tp), dy); // Spitze hebt sich
                                        int mi = misses(dir, upQ, k, sh * s);
                                        if (mi < bestMiss) { bestMiss = mi; bestDir = dir; bestK = k; bestSh = sh; bestUp = m::normalizesafe(upQ - dir * m::dot(upQ, dir), upQ); }
                                        if (mi == 0) break;
                                    }
                                    if (bestMiss == 0) break;
                                }
                                if (bestMiss == 0) break;
                            }
                            if (bestMiss == 0) break;
                        }
                        qf.valid = true; qf.id = a.id; qf.thorax = b.thorax; qf.fwd = gFwd; qf.age = 0;
                        qf.dir = bestDir; qf.up = bestUp; qf.k = bestK; qf.shift = bestSh;
                    }
                    // neue Passform weich anfahren statt springen (springende Lage = Schliere bei TSR)
                    if (!qf.shown || qf.id != a.id || m::distance(qf.thorax, b.thorax) > 0.05f)
                    {
                        qf.shown = true; qf.sDir = bestDir; qf.sUp = bestUp; qf.sK = bestK; qf.sShift = bestSh;
                    }
                    else
                    {
                        const float t = 0.12f;
                        qf.sDir = m::normalizesafe(m::lerp(qf.sDir, bestDir, t), bestDir);
                        qf.sUp = m::normalizesafe(m::lerp(qf.sUp, bestUp, t), bestUp);
                        qf.sK += (bestK - qf.sK) * t;
                        qf.sShift += (bestSh - qf.sShift) * t;
                    }
                    bestDir = qf.sDir; bestUp = m::normalizesafe(qf.sUp - bestDir * m::dot(qf.sUp, bestDir), upQ);
                    bestK = qf.sK; bestSh = qf.sShift;
                    gFwd = bestDir;
                    upQ = bestUp;
                    gPos = pivot + fwdG * (bestSh * s) - bestDir * (relLen * (0.6f + 0.4f * bestK));
                    gScale = bestK;
                }
                petiole(b.thorax - fwdG * 0.092f * s, gPos + gFwd * (0.086f * s * qg * gScale), s * 1.15f);
                AP_Push(f, Part::QueenGaster, gPos, gFwd, upQ, float3(s * qg * gScale, s * qg * gScale * (1.0f + 0.005f * puls), s * qg * gScale), data);
            }
            else
            {
                AP_Push(f, scan ? Part::HeadScan : Part::Head, b.head, fwdT, up, float3(s), data);
                AP_Push(f, Part::Mesosoma, b.thorax, fwdG, up, float3(s), data);
                float3 gw = b.gaster + fwdG * (0.034f - 0.168f * (sl - 1.0f) * 0.5f) * s; // sitzt dicht am Hinterrücken wie am echten Tier
                const float3 ga = pivot + bend(gw - pivot);
                petiole(b.thorax - fwdG * 0.043f * s, ga + fwdGa * (0.0716f * s * sl), s);
                AP_Push(f, Part::Gaster, ga, fwdGa, upGa, float3(1.03f * s * sw, 1.03f * s * sw, 0.93f * s * sl), data);
            }
            // Hals: dreht sich der Kopf stark zur Seite, liegt sonst das offene Halsende der Brust als schwarzes Loch frei
            if (m::dot(fwdT, fwdG) < 0.92f)
                AP_Rod(f, Part::Femur, b.thorax + fwdG * (0.058f * s), b.head - fwdT * ((queen ? 0.030f : 0.026f) * s), 0.0150f * s, up, data);
            const float3* j = a.joints; // Schlafhaltung (angelegte Fühler, AntBody::awake) kommt schon weich aus AntRig
            static thread_local std::vector<float4> balls;
            balls.clear();
            if (a.dist < AP_LimbRange) AP_BroodAround(f, b, balls); // von weitem sieht man es nicht
            // An den Nachbarinnen vorbei rechnet jede Ameise nur alle paar Bilder (reihum, AP_LimbEvery), dazwischen gilt der gemerkte Versatz. Er folgt
            // weich, sonst springen Beine, sobald eine Nachbarin sich rührt. Wer aus der Nähe der Kamera gerät, verliert ihn ebenso weich
            PoseFrame::LimbShift* past = nullptr;
            PoseFrame::LimbWork* work = nullptr; // diese Haltung nach dem Zeichnen rechnen (SolveLimbs), gilt ab dem nächsten Bild
            float follow = 1.0f;
            {
                auto it = f.limbShift.find(f.owner);
                const bool near = a.dist < f.antRange, fresh = it == f.limbShift.end();
                if (near || !fresh)
                {
                    past = fresh ? &f.limbShift[f.owner] : &it->second;
                    if (near || !past->Idle()) past->seen = f.limbFrame;
                    const bool solve = near && (f.dt <= 0.0f || (f.limbFrame + a.id) % AP_LimbEvery(f, a.dist) == 0);
                    if (f.dt > 0.0f) follow = 1.0f - std::exp(-AP_LimbFollow * f.dt);
                    if (solve) { f.limbWork.emplace_back(); work = &f.limbWork.back(); work->shift = past; work->thorax = b.thorax; work->scale = b.scale; work->id = a.id; }
                    if (!near) past->Aim0();
                }
            }
            const bool brood = !balls.empty() || past != nullptr;
            // erst an den Nachbarinnen vorbei, zuletzt aus der Brut: im Gedränge geht beides nicht immer, helle Brut fällt mehr auf
            const float leg[3] = { 0.014f * s, 0.008f * s, 0.005f * s }, feeler[3] = { 0.009f * s, 0.014f * s, 0.014f * s };
            const float3 sideG = m::normalizesafe(m::cross(up, fwdG), side), upG = m::cross(fwdG, sideG);
            for (int k = 0; k < RigLayout::Legs; k++)
            {
                // der Schenkel beginnt am Ende der gezeichneten Hüfte (HUEFTE in Tools/AntForm/backen.py), sonst schwebt er daneben
                static const float3 coxa[3] = { float3(0.0237f, -0.0262f, 0.0273f), float3(0.0266f, -0.0238f, 0.0003f), float3(0.0266f, -0.0199f, -0.0335f) };
                // Die Brust der Königin hat ihre Hüften an anderer Stelle (Mitte der Gelenkkugeln am Hüftende im Netz KoeniginBrust)
                static const float3 coxaQueen[3] = { float3(0.0187f, -0.0211f, 0.0401f), float3(0.0222f, -0.0201f, 0.0050f), float3(0.0212f, -0.0191f, -0.0240f) };
                const float3 cx = (queen ? coxaQueen : coxa)[RigLayout::Pair(k)];
                float3 hip = b.thorax + (sideG * (cx.x * (float)RigLayout::Side(k)) + upG * cx.y + fwdG * cx.z) * s, knee = j[k * 3 + 1], foot = j[k * 3 + 2];
                float3 ankle = AnkleOf(knee, foot, up); // Fuß liegt flacher am Boden als die Schiene
                if (brood)
                {
                    float3 p[4] = { hip, knee, ankle, foot };
                    if (work) for (int q = 0; q < 4; q++) work->leg[k][q] = p[q];
                    if (past) past->Apply(p, 4, k * 3, follow);
                    // Ausweichen darf ein Bein nie unter oder über dem eigenen Körper hindurch auf die andere Seite schieben
                    const float3 outward = sideG * (float)RigLayout::Side(k);
                    const float least[4] = { 0.0f, 0.030f * s, 0.026f * s, 0.022f * s };
                    for (int q = 1; q < 4; q++) p[q] = p[q] + outward * m::max(0.0f, least[q] - m::dot(p[q] - b.thorax, outward));
                    AP_LimbOutOfBrood(balls, p, 4, leg);
                    knee = p[1]; ankle = p[2]; foot = p[3];
                }
                AP_Rod(f, Part::Femur, hip, knee, 0.0140f * s, up, data);
                AP_Rod(f, Part::Tibia, knee, ankle, 0.0094f * s, up, data);
                AP_Rod(f, Part::Tarsus, ankle, foot, 0.011f * s, up, data);
            }
            for (int sd = 0; sd < 2; sd++)
            {
                int ab = RigLayout::Legs * 3 + sd * 3;
                // Schaft sitzt in der Fühlergrube des Kopfs (das Gelenk der Simulation liegt etwas davor)
                const float out = m::dot(j[ab] - b.head, side) < 0.0f ? -1.0f : 1.0f;
                const float3 socket = b.head + (scan ? fwdT * 0.0122f + side * (out * 0.0197f) + upK * 0.0231f : fwdT * 0.0168f + side * (out * 0.0166f) + upK * 0.0196f) * s; // Gelenkkopf halb in der Grube versenkt
                float3 p[3] = { socket, j[ab + 1], j[ab + 2] };
                // Der Schaft liegt höchstens dicht am Kopf an, nie darin: beim Trinken zielt er sonst steil nach unten und kommt erst unter den Kiefern
                // wieder heraus. Die Fläche fällt von der Fühlergrube zum Mund hin ab, die Geißel behält Länge und Ziel
                {
                    const float3 haut = m::normalizesafe(fwdT * 0.45f + side * (out * 0.35f) + upK * 0.82f, upK), schaft = p[1] - p[0];
                    const float lang = m::length(schaft);
                    const float3 dr = m::normalizesafe(schaft, fwdT);
                    const float heb = m::dot(dr, haut);
                    if (heb < 0.30f)
                    {
                        const float geissel = m::length(p[2] - p[1]);
                        p[1] = p[0] + (m::normalizesafe(dr - haut * heb, fwdT) * 0.9539f + haut * 0.30f) * lang;
                        p[2] = p[1] + m::normalizesafe(p[2] - p[1], fwdT) * geissel;
                    }
                }
                if (brood)
                {
                    const int at = RigLayout::Legs * 3 + sd * 2;
                    if (work) for (int q = 0; q < 3; q++) work->feeler[sd][q] = p[q];
                    if (past) past->Apply(p, 3, at, follow);
                    AP_LimbOutOfBrood(balls, p, 3, feeler);
                }
                if (a.dist < AP_LimbRange && f.world) AP_FeelerOutOfWall(*f.world, p, m::normalizesafe(fwdT * -0.85f + side * (out * 0.45f) + upK * 0.25f, upK), m::normalizesafe(fwdT * 0.9f + side * (out * 0.30f) - upK * 0.15f, fwdT));
                // Beide Rohre haben am Knick eine runde Kappe (kappe() in backen.py): die Geißel beginnt im Inneren des Schaftendes, sonst ragt sie oben heraus. Der Ansatz steckt ein Stück im Kopf, sonst sieht man ein abgeschnittenes Ende
                const float3 ds = m::normalizesafe(p[1] - p[0], fwdT), dg = m::normalizesafe(p[2] - p[1], fwdT);
                AP_Rod(f, Part::Scape, p[0] - (scan ? ds * 0.0012f + upK * 0.0012f : ds * 0.0008f + upK * 0.0015f) * s, p[1] + ds * (0.0040f * s), 0.010f * s, upK, data);
                AP_Rod(f, Part::Funiculus, p[1] + dg * (0.0006f * s) + ds * (0.0016f * s), p[2], 0.0088f * s, upK, data);
            }
            // Mandibeln: in Ruhe geschlossen (Spitzen kreuzen sich vorne), beim Tragen um die Last gespreizt,
            // Geberin beim Füttern weit offen
            const AntSim::byte mode = a.gaitMode;
            float open = mode == AntSim::GaitMode::Meet || b.meetT > 0.0f ? 0.6f
                : (a.state == AntSim::AntState::Carry || a.state == AntSim::AntState::BroodCarry) ? 0.45f : 0.31f + 0.13f * AP_Hash01(a.id, 0xB6); // je Tier etwas anders: ganz zu sehen die Kiefer von vorn aus wie eine Lippe
            if (a.carryGrain) open = scan ? AP_ScanGrainJaw(a.grainSize, s) : AP_GrainJaw(a.grainSize, s); // so weit, dass die Spitzen seitlich am Korn liegen
            if (b.act == AntSim::FoodRole::Donor) open = 0.85f;
            else if (b.act == AntSim::FoodRole::Receiver || b.act == AntSim::FoodRole::Drink || b.act == AntSim::FoodRole::FeedLarva || a.drinkWater) open = 0.55f;
            if (a.carryPreySize > 0.0f || a.carryWaste) open = m::max(open, 0.5f);
            open = m::max(open, 0.25f + 0.75f * alarm); // drohen: Mandibeln weit auf
            if (f.time > 0.0f)
            {
                // Kiefer: ab und zu ein kleines Öffnen oder Nachgreifen, und nie sprunghaft von einer Stellung in die andere
                if (!a.asleep && !a.carryGrain) open += 0.10f * m::saturate(AP_Drift(f.time * 0.9f, a.id, 0xB4) * 2.2f - 0.9f) + 0.02f * AP_Drift(f.time * 2.3f, a.id, 0xB5);
                auto it = f.jaw.emplace(a.id, open).first;
                it->second += (open - it->second) * (1.0f - std::exp(-f.dt * 9.0f));
                open = it->second;
            }
            for (int sd = -1; scan && sd <= 1; sd += 2)
            {
                // Lage wie im Scan (tier.py, KieferA): geschlossen taucht der rechte Kiefer unter den linken und beide schwenken etwas nach rechts
                const float zu = m::saturate(1.0f - (open - 0.25f) * 4.0f), r = sd > 0 ? 1.0f : 0.0f;
                const float w = 0.035f * zu + (float)sd * AP_ScanJawAngle(open);
                const float ne = m::lerp(0.0f, sd > 0 ? 0.10f : -0.10f, zu);
                const float3 root = b.head + (fwdT * 0.0352f + side * m::lerp(-0.0198f, 0.0195f, r) - upK * m::lerp(0.0062f, 0.0050f, r)) * s;
                const float3 km = fwdT * std::cos(ne) - upK * std::sin(ne), ko = upK * std::cos(ne) + fwdT * std::sin(ne);
                AP_Push(f, sd < 0 ? Part::MandibleScanL : Part::MandibleScanR, root, m::normalizesafe(km * std::cos(w) + side * std::sin(w), fwdT), ko,
                    float3(0.0395f, m::lerp(0.0320f, 0.0310f, r), m::lerp(0.0365f, m::lerp(0.0365f, 0.0345f, zu), r)) * s, data);
            }
            for (int sd = -1; !scan && sd <= 1; sd += 2)
            {
                float3 root = b.head + fwdT * 0.0389f * s + side * ((float)sd * 0.0215f * s) - upK * 0.0042f * s;
                // geschlossen kreuzen sich die Spitzen vorne: der linke Kiefer liegt über dem rechten, man sieht seine Zahnreihe
                const float zu = m::saturate(1.0f - (open - 0.25f) * 4.0f), ma = AP_JawAngle(open) + (sd < 0 ? 0.06f * zu : 0.0f);
                root = root - upK * (0.0021f * (float)sd * s * zu);
                float3 dir = m::normalizesafe(fwdT * std::cos(ma) + side * ((float)sd * std::sin(ma)), fwdT);
                AP_Push(f, sd < 0 ? Part::MandibleL : Part::MandibleR, root, dir, upK, float3(AP_JawLength * s), data);
            }
            if (a.winged)
                AddWings(f, b.thorax + up * (queen ? 0.041f : 0.034f) * s - fwdG * 0.005f * s, fwdG, up, (queen ? 0.60f : 0.50f) * s, 0.0f);
        }

        // Last zwischen den Mandibeln
        if (a.carryGrain)
        {
            // sitzt zwischen den Kieferspitzen, nicht davor, und stößt nicht an den Kopf
            const float half = 0.5f * a.grainSize;
            const float w = scan ? AP_ScanJawAngle(AP_ScanGrainJaw(a.grainSize, s)) : 0.0f;
            const float reach = m::max(scan ? (0.0380f + AP_ScanTip * (std::cos(w) + std::sin(w))) * s + 0.15f * half
                : 0.0389f * s + AP_JawLength * s * std::cos(AP_JawAngle(AP_GrainJaw(a.grainSize, s))) + 0.15f * half, 0.052f * s + 0.9f * half);
            float3 gp = b.head + fwdT * reach - up * 0.006f * s;
            float h1 = AP_Hash01(a.id, 0x5A17), h2 = AP_Hash01(a.id, 0x5A18), h3 = AP_Hash01(a.id, 0x5A19);
            float3 rf = m::normalizesafe(float3(h1 - 0.5f, h2 - 0.5f, h3 - 0.5f), float3(0, 0, 1));
            float3 ru = m::normalizesafe(m::cross(rf, float3(h3 - 0.5f, 1.0f, h1 - 0.5f)), float3(0, 1, 0));
            AP_Push(f, Part::Grain, gp, rf, ru, float3(a.grainSize), float4(0, 0, h1, 0));
            f.carrying++;
        }
        if (b.act == AntSim::FoodRole::Donor && a.joints != nullptr)
        {
            // Geberin beim Füttern (Trophallaxis): kleiner Futtertropfen zwischen den offenen Mandibeln
            float3 dp = b.head + fwdT * 0.072f * s - up * 0.010f * s;
            float r = 0.018f * s;
            AP_Push(f, Part::Honey, dp, fwdT, up, float3(r, 0.8f * r, r), float4(0, 0, 0, 0));
        }
        if (a.drinkWater && a.joints != nullptr)
        {
            // Wasser trinken: klarer Tropfen an den Mundteilen
            float3 dp = b.head + fwdT * 0.070f * s - up * 0.016f * s;
            float r = 0.022f * s;
            AP_Push(f, Part::Honey, dp, fwdT, up, float3(r, 0.75f * r, r), float4(1, 0, 0, 0));
        }
        if (a.carryPreySize > 0.0f)
        {
            // Beutestück quer zwischen den Mandibeln, Bauchseite zur Ameise, etwas angehoben
            float ps2 = a.carryPreySize;
            const bool whole = ps2 >= 0.22f; // ganze Fliege, sonst ein Stück
            float3 c = b.head + fwdT * (0.07f * s + 0.30f * ps2) + up * 0.01f * s;
            float3 pf = m::normalizesafe(side + fwdT * 0.25f, side);
            float3 pu = m::normalizesafe(up + fwdT * 0.4f, up);
            AddPrey(f, c, pf, pu, ps2, a.id ^ 0xBEEFu, a.carryPreyDecay);
            if (whole)
            {
                float3 pside = m::normalizesafe(m::cross(pu, pf), fwdT);
                for (int sd = -1; sd <= 1; sd += 2)
                {
                    float3 back = m::normalizesafe(pside * (0.35f * (float)sd) + pu * 0.12f - pf, -pf);
                    AP_Push(f, Part::FlyWing, c + (pside * (0.095f * (float)sd) + pu * 0.15f) * ps2, -back, pu, float3((float)sd * 0.96f * ps2, 0.96f * ps2, 0.96f * ps2), float4(0, 0, 0, 0));
                }
            }
            f.carrying++;
        }
        if (a.carryWaste)
        {
            // Abfall (Futterreste, Kotkrümel) als kleiner dunkler Klumpen zwischen den Mandibeln
            float3 c = b.head + fwdT * 0.072f * s - up * 0.004f * s;
            float r = 0.022f * s * (0.8f + 0.4f * AP_Hash01(a.id, 0x3A5));
            AP_Push(f, Part::Feces, c, fwdT, up, float3(r, 10.0f * r, r), float4(0, 0.6f, AP_Hash01(a.id, 0x3A6), 6.0f));
            f.carrying++;
        }
        if (a.carryBroodStage > 0)
        {
            // Brut quer bzw. längs zwischen den Mandibeln, leicht angehoben
            float len = a.carryBroodStage == AntSim::Brood::Egg ? 0.05f : a.carryBroodStage == AntSim::Brood::Larva ? 0.06f + 0.2f * a.carryBroodAge : 0.30f;
            float3 c = b.head + fwdT * (0.06f * s + len * 0.45f) - up * 0.004f * s;
            Part p = a.carryBroodStage == AntSim::Brood::Egg ? Part::Egg : a.carryBroodStage == AntSim::Brood::Larva ? Part::Larva : Part::Cocoon;
            AP_Push(f, p, c, fwdT, up, float3(len), float4(0.5f, a.carryBroodAge, rnd, (float)a.carryBroodStage));
            f.brood++;
            f.carrying++;
        }
        if (a.carryCorpseSize > 0.0f)
        {
            // Leiche quer im Maul, auf der Seite, etwas angehoben (L. niger trägt Tote zum Abfallhaufen)
            float cs = a.carryCorpseSize;
            float3 c = b.head + fwdT * (0.07f * s + 0.10f * cs) + up * 0.02f * s;
            float3 cf = m::normalizesafe(side + fwdT * 0.3f, side);
            AddCorpse(f, c, cf, m::normalizesafe(up * 0.3f - fwdT, up), cs, a.id ^ 0xC0C0u);
            f.carrying++;
        }
    }

    // ------------------------------------------------------------------ Brut und Honig

    void AddBrood(PoseFrame& f, int stage, float3 floorPos, float yaw, float ageFrac, float food, unsigned id, float roll, float sizeMul, float maxLen)
    {
        f.Own(0x20000000u + id);
        float3 fwd(std::sin(yaw), 0.0f, std::cos(yaw));
        float3 up = m::normalizesafe(float3(std::cos(yaw) * roll, 1.0f, -std::sin(yaw) * roll), float3(0, 1, 0));
        float rnd = AP_Hash01(id, 991);
        float4 data(m::saturate(food), m::saturate(ageFrac), rnd, (float)stage);
        if (stage == AntSim::Brood::Egg)
        {
            // Ei ~0,5 mm lang (L. niger), glänzend weiß, klebt in Päckchen
            float len = 0.05f * (0.92f + 0.16f * rnd) * (0.5f + 0.5f * sizeMul); // Eier kaum größer
            fwd = AP_EggFwd(yaw, id);
            up = m::normalizesafe(up - fwd * m::dot(up, fwd), up);
            const float slim = len * (0.93f + 0.14f * AP_Hash01(id, 993));
            AP_Push(f, Part::Egg, floorPos + float3(0, len * 0.30f, 0), fwd, up, float3(slim, slim, len), data);
        }
        else if (stage == AntSim::Brood::Larva)
        {
            // wächst vom Schlüpfen (~0,6 mm) bis zur Verpuppung (~3 mm)
            float len = m::min(maxLen, (0.06f + 0.21f * m::saturate(ageFrac) * (0.9f + 0.2f * rnd)) * (1.0f + (sizeMul - 1.0f) * m::saturate(ageFrac)));
            if (f.time > 0.0f)
            {
                // Larven haben keine Beine: sie winden sich nur langsam, hungrige heben suchend den Kopf
                const float hunger = 1.0f - m::saturate(food), wind = m::saturate(AP_Drift(f.time * 0.21f, id, 0xB6) * 1.5f + 0.3f);
                const float3 sd = m::normalizesafe(m::cross(up, fwd), float3(1, 0, 0));
                fwd = m::normalizesafe(fwd + sd * (0.09f * wind * AP_Drift(f.time * 0.7f, id, 0xB7)) + up * (0.13f * hunger * m::saturate(AP_Drift(f.time * 0.5f, id, 0xB8))), fwd);
                up = m::normalizesafe(up + sd * (0.10f * wind * AP_Drift(f.time * 0.6f, id, 0xB9)), up);
                up = m::normalizesafe(up - fwd * m::dot(up, fwd), up);
            }
            AP_Push(f, Part::Larva, floorPos + float3(0, len * 0.24f, 0), fwd, up, float3(len), data);
        }
        else if (stage == AntSim::Brood::Pupa)
        {
            float len = m::min(maxLen, 0.32f * (0.94f + 0.12f * rnd) * sizeMul);
            float3 c = floorPos + float3(0, len * 0.18f, 0);
            AP_Push(f, Part::Cocoon, c, fwd, up, float3(len), data);
            if (ageFrac > 0.97f)
            {
                // Schlupf: Helferinnen öffnen den Kokon vorne, der helle Kopf der Jungameise schaut heraus
                float t = m::saturate((ageFrac - 0.97f) / 0.03f);
                float3 hp = c + fwd * len * (0.36f + 0.16f * t) + up * len * 0.04f;
                AP_Push(f, Part::Head, hp, m::normalizesafe(fwd + up * 0.25f, fwd), up, float3(0.92f * sizeMul), float4(1.0f, 0.0f, rnd, 0.0f));
            }
        }
        f.brood++;
    }

    void AddCorpse(PoseFrame& f, float3 center, float3 fwd, float3 up, float size, unsigned id)
    {
        f.Own(0x30000000u + id);
        // Tote Arbeiterin: ganzes Modell mit eingekrümmten Beinen; Instanz-Daten: matt, etwas heller (ausgetrocknet)
        AP_Push(f, Part::Corpse, center, fwd, up, float3(size), float4(0.05f, 0.0f, AP_Hash01(id, 91), 0.0f));
        f.corpses++;
    }

    void AddHoney(PoseFrame& f, float3 floorPos, float vol, bool water)
    {
        // Kugelkappe mit Randwinkel ~60°: Höhe h = 0,55 a, Volumen π h (3a² + h²) / 6 ≈ 0,951 a³
        float a = std::cbrt(m::max(vol, 0.0f) / 0.951f) * 0.1f; // mm → cm
        AP_Push(f, Part::Honey, floorPos, float3(0, 0, 1), float3(0, 1, 0), float3(a, 0.55f * a, a), float4(water ? 1.0f : 0.0f, 0, 0, 0));
    }

    void AddAphid(PoseFrame& f, float3 floorPos, float3 fwd, float3 up, float size, unsigned id, float honeydew)
    {
        f.Own(0x40000000u + id);
        // Form: Länge ~1 entlang z, Füße bei y = −0,26 → um 0,26·size anheben
        float rnd = AP_Hash01(id, 0xA1);
        float sz = size * (0.85f + 0.3f * rnd);
        float3 u = m::normalizesafe(up, float3(0, 1, 0));
        float3 c = floorPos + u * 0.26f * sz;
        AP_Push(f, Part::Aphid, c, fwd, u, float3(sz), float4(0, 0, rnd, 4.0f));
        if (honeydew > 0.02f)
        {
            // Honigtau-Tropfen an der Cauda (wird von Ameisen abgenommen)
            float r = 0.11f * sz * std::cbrt(m::saturate(honeydew));
            AP_Push(f, Part::Honey, c - fwd * 0.60f * sz + u * 0.06f * sz, fwd, u, float3(r, 0.9f * r, r), float4(0, 0, 0, 0));
        }
        f.things++;
    }

    void AddPrey(PoseFrame& f, float3 center, float3 fwd, float3 up, float size, unsigned id, float decay)
    {
        AP_Push(f, Part::Prey, center, fwd, up, float3(size), float4(m::saturate(decay), 0, AP_Hash01(id, 0xB1), 5.0f));
        f.things++;
    }

    void AddFeces(PoseFrame& f, float3 floorPos, float3 up, float radius, unsigned id, float age)
    {
        f.Own(0x51000000u + id);
        float yaw = AP_Hash01(id, 0xC1) * 6.283f;
        float3 u = m::normalizesafe(up, float3(0, 1, 0));
        float3 fw = m::normalizesafe(m::cross(u, float3(std::cos(yaw), 0.0f, std::sin(yaw))), float3(0, 0, 1));
        float r = radius * (0.8f + 0.4f * AP_Hash01(id, 0xC2));
        AP_Push(f, Part::Feces, floorPos + u * 0.002f, fw, u, float3(r, r, r * (0.7f + 0.5f * AP_Hash01(id, 0xC3))), float4(0, m::saturate(age), AP_Hash01(id, 0xC4), 6.0f));
        f.things++;
    }

    void AddMold(PoseFrame& f, float3 floorPos, float3 up, float radius, float amount, unsigned id, float age)
    {
        f.Own(0x52000000u + id);
        float yaw = AP_Hash01(id, 0xD1) * 6.283f;
        float3 u = m::normalizesafe(up, float3(0, 1, 0));
        float3 fw = m::normalizesafe(m::cross(u, float3(std::cos(yaw), 0.0f, std::sin(yaw))), float3(0, 0, 1));
        float h = radius * (0.15f + 0.85f * m::saturate(amount));
        AP_Push(f, Part::Mold, floorPos, fw, u, float3(radius, h, radius), float4(0, m::saturate(age), AP_Hash01(id, 0xD2), 7.0f));
        f.things++;
    }

    void AddWings(PoseFrame& f, float3 hinge, float3 fwd, float3 up, float length, float spread)
    {
        // Flügel liegen flach über dem Hinterleib, leicht gespreizt; Form: Seite +x, nach −z gelegt.
        // Linker Flügel = gespiegelt (Maßstab x negativ), die Form ist beidseitig.
        float3 u = m::normalizesafe(up, float3(0, 1, 0));
        float3 side = m::normalizesafe(m::cross(u, fwd), float3(1, 0, 0));
        for (int sd = -1; sd <= 1; sd += 2)
        {
            float3 fw = m::normalizesafe(fwd - side * ((float)sd * spread), fwd);
            float3 uw = m::normalizesafe(u + side * ((float)sd * 0.08f), u); // Flügel fallen seitlich etwas ab
            AP_Push(f, Part::Wings, hinge + side * ((float)sd * 0.012f * length), fw, uw, float3((float)sd * length, length, length), float4(0, 0, 0, 0));
        }
    }

    // ------------------------------------------------------------------ Tiere ohne Bewegungsschicht

    /// Ameise, die nur als Zellen-Schritt prev → cell vorliegt (Geflügelte, Fremde): Körper aus Lage und Laufrichtung,
    /// nah mit Beinen aus RestJoints (stehend oder in einem der 8 Laufbilder), sonst mittlere Form.
    static void AP_LooseAnt(PoseFrame& out, const AntSim::GridInfo& g, int3 from, int3 to, float t, float3 heading,
                            float s, AntLook look, float3 cam, const PoseSettings& ps, float phase)
    {
        float3 a0 = g.Center(from), a1 = g.Center(to);
        float3 move = a1 - a0;
        bool moving = m::lengthsq(move) > 1e-8f;
        float3 hd = m::normalizesafe(float3(heading.x, 0.0f, heading.z), float3(0, 0, 1));
        float3 fwd = moving ? m::normalizesafe(float3(move.x, 0.0f, move.z), hd) : hd;
        float3 up(0, 1, 0), side = m::normalizesafe(m::cross(up, fwd), float3(1, 0, 0));
        float3 th = m::lerp(a0, a1, m::saturate(t)) + up * (AntSim::AntShape::Ride * s - 0.5f * g.cell);
        AntSim::AntBody b{};
        b.thorax = th;
        b.head = th + fwd * (AntSim::AntShape::HeadToThorax * s);
        b.gaster = th - fwd * (AntSim::AntShape::ThoraxToGaster * s);
        b.up = up; b.scale = s; b.init = 1;
        b.speed = moving ? 0.5f * s : 0.0f;
        b.gaitPhase = m::frac(phase);
        float3 jw[AntSim::RigLayout::JointsPerAnt];
        look.body = &b;
        look.gaitMode = moving ? AntSim::GaitMode::Walk : AntSim::GaitMode::Still;
        look.dist = m::distance(th, cam);
        look.joints = nullptr;
        if (look.dist < ps.sexualDetail)
        {
            RestJoints(moving ? 10 + m::min(7, (int)(b.gaitPhase * 8.0f)) : 2, s, jw);
            for (int j = 0; j < AntSim::RigLayout::JointsPerAnt; j++)
                jw[j] = th + side * jw[j].x + up * jw[j].y + fwd * jw[j].z;
            look.joints = jw;
        }
        AddAnt(out, look, ps);
    }

    // ------------------------------------------------------------------ ganzes Bild

    namespace
    {
        /// Ist das Tier mit der Erde weggelassen? Bei der Nestöffnung bleibt der Boden jeder Kammer als Absatz stehen: Was darauf
        /// liegt oder läuft, bleibt zu sehen, auch wenn die Luft darüber schon zur Öffnung gehört.
        bool Gone(const AntSim::SimWorld& w, const AntSim::CutInfo& cut, int3 c)
        {
            const AntSim::GridInfo& g = w.Soil.Grid;
            if (!cut.IsCut(c, g.size)) return false;
            if (!cut.open) return true;
            for (int k = 0; k < 8; k++) // Haufen in den Kammern sind mehrere Tiere hoch
            {
                const int3 q(c.x, c.y - k, c.z);
                if (!g.InBounds(q)) return true;
                if (w.Soil.Cells[g.Index(q)] != AntSim::CellType::Air) return cut.IsCut(q, g.size);
            }
            return true;
        }
    }

    void BuildFrame(PoseFrame& out, const AntSim::SimWorld& w, const AntSim::AntRigSystem& rig, const AntSim::CutInfo& cut,
                    float3 cam, const PoseSettings& ps)
    {
        out.Clear();
        struct WorldGuard { PoseFrame& f; ~WorldGuard() { f.world = nullptr; } } guard{ out };
        out.world = &w;
        const AntSim::GridInfo& g = w.Soil.Grid;
        const auto& ants = w.Ants.Ants;
        const auto& bodies = w.Motion.Bodies;
        const auto& gait = w.Motion.Gait;
        const auto& brood = w.Ants.BroodItems;
        const int n = m::min(ants.Length(), bodies.Length());
        const bool haveRig = rig.Detail.Length() >= n && rig.Joints.Length() >= n * AntSim::RigLayout::JointsPerAnt;

        // Brut: liegt in Häufchen. Mehrere Stücke in derselben Zelle rücken spiralförmig auseinander und
        // stapeln sich (echte Brut liegt in Paketen, Eier kleben zusammen).
        std::unordered_map<int, int> perCell;
        perCell.reserve((size_t)brood.Length());
        std::unique_ptr<AP_CavityField> field; // erst anlegen, wenn eine Einpassung neu zu rechnen ist
        out.fitCount = 0;
        const auto& larvaFood = w.Motion.Food.LarvaFood;
        struct Lying { int bi; float food, ageFrac, sizeMul, maxLen, roll, lift; };
        std::vector<Lying> lying;
        if ((int)out.broodRest.size() != brood.Length()) { out.broodRest.assign((size_t)brood.Length(), PoseFrame::BroodRest()); out.broodFresh = true; }
        for (auto& rest : out.broodRest) { if (!rest.seen) rest.init = false; rest.seen = false; }
        for (int bi = 0; bi < brood.Length(); bi++)
        {
            const AntSim::Brood& br = brood[bi];
            if (br.stage == AntSim::Brood::None) continue;
            if (br.carrier > 0 && br.carrier < n && ants[br.carrier].state == AntSim::AntState::BroodCarry && ants[br.carrier].broodItem == bi)
                continue; // wird getragen: oben bei der Trägerin gezeichnet
            if (Gone(w, cut, br.cell)) continue;
            int key = g.Index(br.cell);
            int k = perCell[key]++;
            // Lage im Häufchen: dieselbe Formel wie die Körper-Kollision (AntMotion, PartHashJob::BroodPos),
            // damit Ameisen genau dort an der Brut anstoßen, wo sie gezeichnet wird
            float3 pos = AntSim::PartHashJob::BroodPos(g, br.cell, k, br.stage);
            float dur = br.stage == AntSim::Brood::Egg ? ps.eggSeconds : br.stage == AntSim::Brood::Larva ? ps.larvaSeconds : ps.pupaSeconds;
            float food = larvaFood.Length() > bi ? larvaFood[bi] : 0.5f;
            float roll = (AP_Hash01((uint32_t)bi, 5) - 0.5f) * 1.6f;
            float ageFrac = br.age / m::max(dur, 1.0f), sizeMul = 1.0f;
            if (w.Year.On && w.Year.Brood.Length() > bi)
            {
                // Jahreslauf (Paket J): Fortschritt nach Wärmesumme; Geschlechtstier-Brut ist deutlich größer
                const AntSim::BroodBio& bb = w.Year.Brood[bi];
                ageFrac = bb.progress;
                // größer, aber gedeckelt: Brut liegt in Häufchen dicht an der Kammerwand (sonst ragt sie im Röntgen heraus)
                sizeMul = bb.caste == AntSim::Caste::Gyne ? 1.5f : bb.caste == AntSim::Caste::Male ? 1.2f : 1.0f;
            }
            // In die Kammer einpassen (gegen die Röntgen-Hülle, nicht die Zellgrenzen): freien Platz in der Nähe
            // suchen, auf den sichtbaren Boden legen, Längsachse in die längste freie Richtung, Länge/Dicke auf den
            // Platz begrenzen. Teuer, daher je Brutstück gemerkt (PoseFrame::broodFit).
            float yaw = bi * 2.39996f, maxLen = 1e9f;
            {
                float rnd = AP_Hash01((uint32_t)bi, 991), af = m::saturate(ageFrac);
                float len = br.stage == AntSim::Brood::Egg ? 0.05f
                          : br.stage == AntSim::Brood::Larva ? (0.06f + 0.21f * af * (0.9f + 0.2f * rnd)) * (1.0f + (sizeMul - 1.0f) * af)
                          : 0.32f * (0.94f + 0.12f * rnd) * sizeMul;
                int fitKey = (key * 4 + k % 4) * 64 + br.stage * 16 + m::min(15, (int)(len * 40.0f));
                if ((int)out.broodFit.size() < brood.Length()) out.broodFit.resize((size_t)brood.Length());
                PoseFrame::BroodFit& bf = out.broodFit[(size_t)bi];
                if (bf.key != fitKey || ++bf.age > 90 + (bi % 30))
                {
                    if (!field) field.reset(new AP_CavityField(w));
                    FitBrood(*field, br.stage, br.cell, pos, len, yaw, bf);
                    bf.key = fitKey;
                    bf.age = 0;
                    out.fitCount++;
                }
                pos = pos + bf.offset;
                yaw = bf.yaw;
                maxLen = bf.maxLen;
            }
            // Lage im Häufchen: dort ruht es, bis sich etwas ändert (AP_SettleBrood rückt es zurecht)
            const float rnd = AP_Hash01((uint32_t)bi, 991), af = m::saturate(ageFrac);
            Lying l;
            l.bi = bi; l.food = food; l.ageFrac = ageFrac; l.sizeMul = sizeMul; l.maxLen = maxLen;
            // Larven liegen auf der Seite (sie haben keine Beine), Kokons und Eier leicht gerollt
            l.roll = br.stage == AntSim::Brood::Larva ? (roll < 0.0f ? -1.0f : 1.0f) * (1.3f + 1.2f * std::fabs(roll)) : roll;
            const float len = br.stage == AntSim::Brood::Egg ? 0.05f * (0.92f + 0.16f * rnd) * (0.5f + 0.5f * sizeMul)
                : m::min(maxLen, br.stage == AntSim::Brood::Larva ? (0.06f + 0.21f * af * (0.9f + 0.2f * rnd)) * (1.0f + (sizeMul - 1.0f) * af) : 0.32f * (0.94f + 0.12f * rnd) * sizeMul);
            l.lift = len * (br.stage == AntSim::Brood::Egg ? 0.30f : br.stage == AntSim::Brood::Larva ? 0.24f : 0.18f);
            PoseFrame::BroodRest& rest = out.broodRest[(size_t)bi];
            const float3 at = pos + float3(0, l.lift, 0);
            if (!rest.init || rest.stage != br.stage || rest.cellKey != key || m::lengthsq(rest.home - at) > 0.02f * 0.02f || std::fabs(rest.len - len) > 0.04f * len)
            {
                // neu, abgelegt, verpuppt oder gewachsen; gewachsene Stücke bleiben, wo sie sind
                if (!rest.init || rest.cellKey != key) { rest.pos = at; rest.yaw = yaw; }
                rest.init = true; rest.stage = br.stage; rest.cellKey = key; rest.home = at; rest.len = len;
                rest.still = 0; rest.age = 0; rest.wallDeep = 0.0f;
                rest.roll = l.roll;
            }
            rest.seen = true;
            lying.push_back(l);
        }
        // jedes zweite Bild genügt (die Stücke gleiten langsam), von weitem noch seltener
        const float3 heap = lying.empty() ? cam : out.broodRest[(size_t)lying[0].bi].pos;
        if (out.broodFresh || ++out.broodWait >= (m::lengthsq(heap - cam) < 20.0f * 20.0f ? 2 : 6)) { out.broodWait = 0; AP_SettleBrood(out, w, field); }
        for (const Lying& l : lying)
        {
            const PoseFrame::BroodRest& rest = out.broodRest[(size_t)l.bi];
            const Part shape = rest.stage == AntSim::Brood::Larva ? Part::Larva : Part::Cocoon;
            const size_t before = out.list[(int)shape].size();
            AddBrood(out, rest.stage, rest.pos - float3(0, l.lift, 0), rest.yaw, l.ageFrac, l.food, (unsigned)l.bi, l.roll, l.sizeMul, l.maxLen);
            if (rest.stage != AntSim::Brood::Egg && out.list[(int)shape].size() > before)
            {
                AP_BroodBalls(out, out.list[(int)shape][before], shape == Part::Larva);
                out.broodOf.push_back(l.bi);
            }
        }

        // Wer weicht aus (die nächsten avoidAnts Tiere)? Danach die Körper in deren Nähe merken, bevor das erste Bein gezeichnet wird
        std::fill(out.antGrid.begin(), out.antGrid.end(), -1);
        out.antDist.clear();
        out.antRange = ps.avoidAnts > 0 ? AP_AntRange : 0.0f;
        for (int i = 0; i < n && ps.avoidAnts > 0; i++)
        {
            const float d2 = m::distancesq(bodies[i].thorax, cam);
            if (ants[i].state != AntSim::AntState::Unborn && bodies[i].init != 0 && d2 < AP_AntRange * AP_AntRange) out.antDist.push_back(std::sqrt(d2));
        }
        if ((int)out.antDist.size() > ps.avoidAnts)
        {
            std::nth_element(out.antDist.begin(), out.antDist.begin() + ps.avoidAnts, out.antDist.end());
            out.antRange = m::min(out.antRange, out.antDist[(size_t)ps.avoidAnts]);
        }
        out.limbFrame++;
        // Abstände, bis zu denen die nächsten 40, 120 und 300 Tiere liegen
        for (int k = AP_LimbRanks - 1, end = (int)out.antDist.size(); k >= 0; k--)
        {
            const int at = AP_LimbRank[k];
            out.limbNear[k] = at < end ? 0.0f : AP_AntRange;
            if (at >= end) continue;
            std::nth_element(out.antDist.begin(), out.antDist.begin() + at, out.antDist.begin() + end);
            out.limbNear[k] = out.antDist[(size_t)at];
            end = at;
        }
        for (auto it = out.limbShift.begin(); it != out.limbShift.end();) // nicht mehr gezeichnet oder wieder in der eigenen Haltung
            if (out.limbFrame - it->second.seen > 2u) it = out.limbShift.erase(it); else ++it;
        for (int i = 0; i < n && !out.antDist.empty(); i++)
        {
            const float R = out.antRange + 0.65f; // Reichweite der Beine und halbe Körperlänge der Nachbarin
            if (ants[i].state == AntSim::AntState::Unborn || bodies[i].init == 0 || m::distancesq(bodies[i].thorax, cam) > R * R) continue;
            AP_KeepBody(out, bodies[i], (unsigned)i, ants[i].state == AntSim::AntState::Queen);
        }

        for (int i = 0; i < n; i++)
        {
            const AntSim::Ant& a = ants[i];
            const AntSim::AntBody& b = bodies[i];
            if (a.state == AntSim::AntState::Unborn || b.init == 0) continue;
            if (Gone(w, cut, g.WorldToCell(b.thorax))) continue;
            AntLook look;
            look.body = &b;
            look.world = &w;
            look.joints = haveRig && rig.Detail[i] != 0 ? &rig.Joints[i * AntSim::RigLayout::JointsPerAnt] : nullptr;
            look.state = a.state;
            look.gaitMode = gait.Length() > i ? gait[i].mode : 0;
            look.age = a.age;
            look.dist = m::distance(b.thorax, cam);
            look.id = (unsigned)i;
            if (a.state == AntSim::AntState::Queen) look.colony = (unsigned)w.Seed;
            look.carryGrain = a.state == AntSim::AntState::Carry;
            // Krümel-Kante ∝ Tragkraft (Achtel-Zellen, 8 = normale Arbeiterin): Kante ∝ Kubikwurzel
            float cap = a.capacity > 0 ? (float)a.capacity : 8.0f;
            look.grainSize = g.cell * 0.9f * std::cbrt(cap / 8.0f);
            if (a.state == AntSim::AntState::BroodCarry && a.broodItem >= 0 && a.broodItem < brood.Length())
            {
                const AntSim::Brood& br = brood[a.broodItem];
                if (br.stage != AntSim::Brood::None && br.carrier == i)
                {
                    look.carryBroodStage = br.stage;
                    float dur = br.stage == AntSim::Brood::Egg ? ps.eggSeconds : br.stage == AntSim::Brood::Larva ? ps.larvaSeconds : ps.pupaSeconds;
                    look.carryBroodAge = m::saturate(br.age / m::max(dur, 1.0f));
                }
            }
            if (a.state == AntSim::AntState::CorpseCarry && a.broodItem >= 0 && a.broodItem < w.Ants.Corpses.Length())
            {
                const AntSim::Corpse& co = w.Ants.Corpses[a.broodItem];
                if (co.state != AntSim::Corpse::None && co.carrier == i) look.carryCorpseSize = co.size > 0.0f ? co.size : 1.0f;
            }
            // Erregung (AntBio::excite, Alarm/Rekrutierung): erst ab 0,3 sichtbar, voll ab 0,8
            look.shaking = w.Alarm.Shake.Length() > i && w.Alarm.Shake[i] > 0.0f;
            if (w.Bio.Length() > i) look.alarm = m::saturate((w.Bio[i].excite - 0.3f) * 2.0f);
            // Schlaf (Aufgabenwahl, TaskState.asleep): Fühler angelegt, still; Königin hält ~90 Nickerchen am Tag
            if (w.Ants.TaskState.Length() > i && w.Ants.TaskState[i].asleep == 1) look.asleep = true;
            // Trinken an der Wasserschale (Ernährung: role Drink, partner 3 = Wasserschale): klarer Tropfen am Mund
            const auto& foodState = w.Motion.Food.Food;
            if (foodState.Length() > i && foodState[i].role == AntSim::FoodRole::Drink && foodState[i].partner == 3) look.drinkWater = true;
            // Beutestück im Kiefer (Ernährung: Protein[i] in mg; ein abgeschnittenes Stück ~0,2 mg ≈ 1,2 mm)
            const auto& protein = w.Motion.Food.Protein;
            if (a.state != AntSim::AntState::Queen && protein.Length() > i && protein[i] >= 0.1f && !look.carryGrain && look.carryBroodStage == 0
                && look.carryCorpseSize <= 0.0f)
            {
                // eine ganze Fliege (0,28 mg) bleibt erkennbar, weniger ist ein abgeschnittenes Stück
                const bool whole = protein[i] >= 0.26f && a.state == AntSim::AntState::Forage;
                look.carryPreySize = whole ? 0.25f : m::clamp(0.12f * std::cbrt(protein[i] / 0.2f), 0.06f, 0.14f);
                look.carryPreyDecay = whole ? 0.0f : 0.3f;
            }
            // Aufträge aus Hygiene und Alarm (Paket K): Drohen/Kämpfen = volle Alarmhaltung, Wache = Kiefer leicht offen,
            // Abfall hinaustragen = Krümel im Kiefer
            if (w.Ants.Orders.Length() > i)
            {
                const AntSim::AntOrder& od = w.Ants.Orders[i];
                if (od.kind == AntSim::OrderKind::Threat || od.kind == AntSim::OrderKind::Fight) look.alarm = 1.0f;
                else if (od.kind == AntSim::OrderKind::Beetle) look.alarm = m::max(look.alarm, od.stage >= 1 ? 1.0f : 0.4f); // Marienkäfer: betasten, dann beißen und spritzen
                else if (od.kind == AntSim::OrderKind::Alarmed || od.kind == AntSim::OrderKind::Inspect) look.alarm = m::max(look.alarm, 0.5f);
                else if (od.kind == AntSim::OrderKind::Guard) look.alarm = m::max(look.alarm, 0.25f);
                if (od.kind == AntSim::OrderKind::WasteCarry && od.item >= 0 && od.item < w.Hygiene.Waste.Length()
                    && w.Hygiene.Waste[od.item].carrier == i)
                    look.carryWaste = true;
            }
            AddAnt(out, look, ps);
        }
        const auto limbStart = std::chrono::steady_clock::now();
        AP_SolveLimbs(out); // wie die Glieder an Nachbarinnen vorbeikommen, gilt ab dem nächsten Bild
        out.limbMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - limbStart).count();

        // Tote: liegen auf der Seite, auf dem Abfallhaufen eng beieinander (Spirale je Zelle)
        const auto& corpses = w.Ants.Corpses;
        std::unordered_map<int, int> corpsePerCell;
        for (int ci = 0; ci < corpses.Length(); ci++)
        {
            const AntSim::Corpse& co = corpses[ci];
            if (co.state == AntSim::Corpse::None) continue;
            if (co.carrier > 0 && co.carrier < n && ants[co.carrier].state == AntSim::AntState::CorpseCarry && ants[co.carrier].broodItem == ci)
                continue; // wird getragen: bei der Trägerin gezeichnet
            if (Gone(w, cut, co.cell)) continue;
            int key = g.Index(co.cell);
            int k = corpsePerCell[key]++;
            float sz = co.size > 0.0f ? co.size : 1.0f;
            float ang = k * 2.39996f + AP_Hash01((uint32_t)ci, 11) * 6.283f;
            float rad = g.cell * 0.35f * std::sqrt((float)k);
            float yaw = AP_Hash01((uint32_t)ci, 12) * 6.283f;
            float3 fwd(std::cos(yaw), 0.0f, std::sin(yaw));
            float rollSide = AP_Hash01((uint32_t)ci, 13) < 0.5f ? -1.0f : 1.0f;
            float3 sideV = m::cross(float3(0, 1, 0), fwd) * rollSide;
            float3 upV = m::normalizesafe(sideV + float3(0, 0.35f, 0), float3(0, 1, 0)); // auf der Seite
            float3 pos = g.Center(co.cell) + float3(std::cos(ang) * rad, -g.cell * 0.5f + 0.035f * sz + (float)(k / 6) * 0.04f * sz, std::sin(ang) * rad);
            AddCorpse(out, pos, fwd, upV, sz, (unsigned)ci);
        }

        // Geflügelte (Paket J): eigene Liste ohne Bewegungsschicht, Lage nur alle ColonyYear::Every Ticks;
        // dazwischen gleiten sie von prev nach cell. Nah mit Beinen in Ruhe-/Laufhaltung, sonst mittlere Form.
        if (w.Year.On)
        {
            const auto& sx = w.Year.Sexuals;
            const float tl = (float)(w.Tick % AntSim::ColonyYear::Every) / (float)AntSim::ColonyYear::Every;
            for (int k = 0; k < sx.Length(); k++)
            {
                const AntSim::Sexual& x = sx[k];
                if (x.state == AntSim::Sexual::None || Gone(w, cut, x.cell)) continue;
                const bool gyne = x.caste == AntSim::Caste::Gyne;
                AntLook look;
                look.state = AntSim::AntState::Rest;
                look.id = 0x70000u + (unsigned)k;
                look.sex = gyne ? 1 : 2;
                look.winged = x.state < AntSim::Sexual::Founder; // Mitgründerinnen haben die Flügel abgeworfen
                float yaw = AP_Hash01((uint32_t)k, 0x5E) * 6.283f;
                AP_LooseAnt(out, g, x.prev, x.cell, tl, float3(std::cos(yaw), 0.0f, std::sin(yaw)), !look.winged ? 1.8f : gyne ? 1.7f : 1.1f, look, cam, ps,
                            tl * 2.0f + AP_Hash01((uint32_t)k, 0x5F));
            }
        }

        // Kotflecken in den Toilettenecken (Paket K): je Stelle mehrere Flecken, mehr Besuche = mehr Flecken
        const auto& spots = w.Hygiene.Spots;
        if ((int)out.spotFit.size() != spots.Length() * 6) out.spotFit.assign((size_t)spots.Length() * 6, PoseFrame::SpotFit());
        for (int k = 0; k < spots.Length(); k++)
        {
            const float4 sp = spots[k];
            if (sp.w <= 0.0f) continue;
            int3 c((int)sp.x, (int)sp.y, (int)sp.z);
            if (Gone(w, cut, c)) continue;
            int blots = m::clamp((int)std::ceil(sp.w * 0.5f), 1, 6);
            float3 base = g.Center(c) - float3(0, 0.5f * g.cell, 0);
            for (int q = 0; q < blots; q++)
            {
                float a = AP_Hash01((uint32_t)k, 0xF0 + q) * 6.283f, r = g.cell * 0.45f * std::sqrt(AP_Hash01((uint32_t)k, 0xF8 + q));
                float age = m::saturate(AP_Hash01((uint32_t)k, 0x100 + q) * 0.8f + (q == blots - 1 ? 0.0f : 0.2f));
                PoseFrame::SpotFit& sf = out.spotFit[(size_t)(k * 6 + q)];
                if (sf.key != g.Index(c) || --sf.age <= 0)
                {
                    if (!field) field.reset(new AP_CavityField(w));
                    sf.key = g.Index(c); sf.age = 90 + (k * 7 + q * 13) % 60;
                    sf.ok = false;
                    for (int t = 0; t < 4 && !sf.ok; t++) // sonst näher zur Mitte der Zelle
                        sf.ok = AP_OnFloor(*field, base + float3(std::cos(a) * r, 0.0f, std::sin(a) * r) * (1.0f - 0.3f * (float)t), sf.pos, sf.up);
                }
                if (sf.ok) AddFeces(out, sf.pos, sf.up, 0.018f + 0.012f * AP_Hash01((uint32_t)k, 0x108 + q), (unsigned)(k * 8 + q), 0.45f + 0.55f * age); // nie ganz frisch: nass spiegelte der Fleck den Himmel
            }
        }

        // Abfall (Futterreste, leere Puppenhüllen, vernichtete Brut) liegend, im Nest oder auf dem Abfallhaufen;
        // Getragenes zeichnet die Trägerin (Krümel im Kiefer). Schimmel nach mold.
        const auto& waste = w.Hygiene.Waste;
        std::unordered_map<int, int> wastePerCell;
        for (int k = 0; k < waste.Length(); k++)
        {
            const AntSim::WasteItem& wi = waste[k];
            if (wi.kind == AntSim::WasteItem::None || wi.carrier > 0 || Gone(w, cut, wi.cell)) continue;
            out.Own(0x50000000u + (unsigned)k);
            int q = wastePerCell[g.Index(wi.cell)]++;
            float a = q * 2.39996f + AP_Hash01((uint32_t)k, 0x111) * 6.283f, r = g.cell * 0.3f * std::sqrt((float)q);
            float3 base = g.Center(wi.cell) + float3(std::cos(a) * r, -0.5f * g.cell + (float)(q / 6) * 0.02f, std::sin(a) * r);
            float yaw = AP_Hash01((uint32_t)k, 0x112) * 6.283f;
            float3 fwd(std::cos(yaw), 0.0f, std::sin(yaw));
            float sizeCm = m::clamp(wi.size > 0.0f ? wi.size * 0.1f : 0.08f, 0.03f, 0.5f);
            float rnd = AP_Hash01((uint32_t)k, 0x113);
            if (wi.kind == AntSim::WasteItem::Cocoon)
            {
                // leere Puppenhülle: flachgedrückter Kokon, dunkler (alt)
                AP_Push(out, Part::Cocoon, base + float3(0, sizeCm * 0.1f, 0), fwd, float3(0, 1, 0), float3(sizeCm, sizeCm * 0.55f, sizeCm),
                        float4(0, 1, rnd * 0.3f, 3.0f));
            }
            else if (wi.kind == AntSim::WasteItem::DeadBrood)
            {
                AP_Push(out, Part::Larva, base + float3(0, sizeCm * 0.2f, 0), fwd, float3(0, 1, 0), float3(sizeCm),
                        float4(0.2f, 1, rnd, 5.0f)); // Beute-Farbe, zerfallen: braungrau
            }
            else
            {
                // Futterrest: zerkaute, plattgedrückte Beute, graubraun
                AP_Push(out, Part::Prey, base + float3(0, sizeCm * 0.06f, 0), fwd, m::normalizesafe(float3(0.3f, 1, 0), float3(0, 1, 0)),
                        float3(sizeCm * 0.7f, sizeCm * 0.4f, sizeCm * 0.6f), float4(1.0f, 0, rnd, 5.0f));
            }
            out.things++;
            if (wi.mold > 0.1f)
                AddMold(out, base, float3(0, 1, 0), sizeCm * (0.5f + 0.6f * wi.mold), wi.mold, (unsigned)k + 6000u, m::saturate(wi.mold * 1.3f - 0.3f));
        }

        // Fremde Ameisen (Paket K): eigene Liste mit Ant-Körper (Zellen-Schritt), leicht anders getönt; kämpfen sie,
        // volle Alarmhaltung, auf der Flucht Laufbild; harm färbt nicht (tot = verschwindet aus der Liste)
        const auto& intr = w.Alarm.Intruders;
        for (int k = 0; k < intr.Length(); k++)
        {
            const AntSim::Intruder& it = intr[k];
            if (it.state == AntSim::Intruder::None || Gone(w, cut, it.body.cell)) continue;
            AntLook look;
            look.state = AntSim::AntState::Explore;
            look.id = 0x90000u + (unsigned)k;
            look.foreign = true;
            look.alarm = it.state == AntSim::Intruder::Fight ? 1.0f : it.attackers > 0 ? 0.6f : 0.0f;
            float s = it.body.size > 0.0f ? it.body.size : 1.0f;
            AP_LooseAnt(out, g, it.body.prev, it.body.cell, it.body.progress, it.body.heading, s, look, cam, ps,
                        it.time * 2.2f + AP_Hash01((uint32_t)k, 0x91));
        }

        // Futterstelle(n): Honigtropfen, schrumpft beim Austrinken
        const auto& src = w.Motion.Food.Sources;
        for (int k = 0; k < src.Length(); k++)
        {
            float vol = src[k].w;
            if (vol <= 0.05f) continue;
            float3 c = g.Center(int3(src[k].xyz())) - float3(0.0f, 0.5f * g.cell, 0.0f);
            out.Own(0x53000000u + (unsigned)k);
            AddHoney(out, c, vol);
        }

        // Blattläuse am Stängel der Pflanze (Paket H): sitzen auf der Stängel-Oberfläche, Rücken nach außen,
        // Kopf zum Stängel hinab (saugen mit dem Rüssel nach unten gerichtet); junge Läuse kleiner
        const auto& aphids = w.Habitat.Aphids;
        bool hasStem = false;
        float3 stemAxis(0, 0, 0);
        float stemR = 0.0f;
        if (w.Habitat.Items.Length() >= AntSim::HabitatItem::Plant)
        {
            const AntSim::HabitatItem& pl = w.Habitat.Item(AntSim::HabitatItem::Plant);
            if (pl.kind == AntSim::HabitatItem::Plant)
            {
                hasStem = true;
                stemAxis = g.origin + float3(pl.pos.x + 0.5f, 0.0f, pl.pos.z + 0.5f) * g.cell; // wie CellToUe
                stemR = m::max(0.05f, pl.half.x * g.cell);
            }
        }
        // Körperteile der Ameisen am Stängel: Läuse rücken vor ihnen um den Stängel herum zur Seite (echte Läuse
        // werden geschoben und weichen aus), sonst laufen die Ameisen sichtbar mitten durch die Kolonie
        std::vector<float4> stemAnts;
        if (hasStem && aphids.Length() > 0)
        {
            for (int i = 0; i < n && i < bodies.Length(); i++)
            {
                const AntSim::AntBody& bd = bodies[i];
                if (!bd.init || ants[i].state == AntSim::AntState::Unborn) continue;
                float dx = bd.thorax.x - stemAxis.x, dz = bd.thorax.z - stemAxis.z;
                if (dx * dx + dz * dz > (stemR + 0.4f) * (stemR + 0.4f)) continue;
                float sc = bd.scale > 0.0f ? bd.scale : 1.0f;
                stemAnts.push_back(float4(bd.head.x, bd.head.y, bd.head.z, 0.045f * sc));
                stemAnts.push_back(float4(bd.thorax.x, bd.thorax.y, bd.thorax.z, 0.05f * sc));
                stemAnts.push_back(float4(bd.gaster.x, bd.gaster.y, bd.gaster.z, 0.065f * sc));
                stemAnts.push_back(float4((bd.thorax.x + bd.gaster.x) * 0.5f, (bd.thorax.y + bd.gaster.y) * 0.5f, (bd.thorax.z + bd.gaster.z) * 0.5f, 0.04f * sc));
            }
        }
        if ((int)out.aphidSlip.size() != aphids.Length()) out.aphidSlip.assign((size_t)aphids.Length(), PoseFrame::AphidSlip());
        for (int k = 0; k < aphids.Length(); k++)
        {
            const AntSim::Aphid& ap = aphids[k];
            if (!ap.alive || Gone(w, cut, ap.cell)) continue;
            float3 nrm = m::normalizesafe(ap.normal, float3(0, 1, 0));
            // auf der Oberfläche des Stängels sitzen: Achse und Radius wie UAntHabitatComponent (Item(Plant), StemR)
            float3 seat = g.Center(ap.cell) - nrm * (0.5f * g.cell);
            if (hasStem)
            {
                // eigener Sitzplatz (Winkel, Höhe) statt der Zellmitte: unregelmäßig dicht wie eine echte Kolonie
                float3 c = g.Center(ap.cell);
                c.y = g.origin.y + (w.Habitat.Item(AntSim::HabitatItem::Plant).pos.y + ap.h) * g.cell;
                float3 dir = w.Habitat.AphidDir(ap);
                seat = float3(stemAxis.x, c.y, stemAxis.z) + dir * stemR;
                nrm = dir;
                // vor Ameisen ausweichen: auf der Stängel-Oberfläche weg vom Körperteil rutschen (um die Achse und
                // längs des Stängels), mehrere kleine Durchgänge, insgesamt höchstens ~3 mm
                const float apSize = 0.1f * ap.Length();
                const float aphidR = 0.36f * apSize + 0.015f, aphidLift = 0.3f * apSize;
                const float ang0 = std::atan2(dir.z, dir.x);
                PoseFrame::AphidSlip& slip = out.aphidSlip[(size_t)k];
                const uint32_t seatKey = (uint32_t)g.Index(ap.cell) + 1u;
                if (slip.seat != seatKey) { slip = PoseFrame::AphidSlip(); slip.seat = seatKey; }
                const PoseFrame::AphidSlip was = slip; // Lage im letzten Bild: von dort aus weiter
                float ang = ang0 + was.ang, yy = c.y + was.y, moved = 0.0f, tight = 0.0f;
                dir = float3(std::cos(ang), 0.0f, std::sin(ang));
                seat = float3(stemAxis.x, yy, stemAxis.z) + dir * stemR;
                nrm = dir;
                for (int pass = 0; pass < 8 && !stemAnts.empty(); pass++)
                {
                    float3 tang(-dir.z, 0.0f, dir.x);
                    float3 mid = seat + dir * aphidLift;
                    float push = 0.0f;
                    float3 away = tang;
                    // Prüfpunkte: Körper der Laus und (Hinterende zeigt nach oben) der Honigtau-Tropfen an der Cauda
                    const float3 probes[2] = { mid, mid + float3(0, 0.6f * apSize, 0) };
                    const float probeR[2] = { aphidR, 0.04f };
                    for (int pi = 0; pi < 2; pi++)
                        for (const float4& pa : stemAnts)
                        {
                            float3 dv = probes[pi] - float3(pa.x, pa.y, pa.z);
                            float need = pa.w + probeR[pi] - m::length(dv);
                            tight = m::max(tight, need + 0.02f);
                            if (need <= push) continue;
                            push = need;
                            float3 t = dv - dir * m::dot(dv, dir); // auf der Oberfläche
                            away = m::lengthsq(t) > 1e-6f ? m::normalize(t) : (((k & 1) != 0) ? tang : -tang);
                        }
                    if (push <= 0.0f || moved > 0.35f) break;
                    float stepD = push + 0.01f;
                    moved += stepD;
                    ang += m::dot(away, tang) * stepD / stemR;
                    yy += away.y * stepD;
                    dir = float3(std::cos(ang), 0.0f, std::sin(ang));
                    seat = float3(stemAxis.x, yy, stemAxis.z) + dir * stemR;
                }
                // langsam ausweichen, ohne Ameise daneben noch langsamer zurück auf den eigenen Platz
                float da = ang - ang0, dy = yy - c.y;
                if (tight <= 0.0f) { da *= 0.97f; dy *= 0.97f; }
                float ga = da - was.ang, gy = dy - was.y;
                const float go = std::sqrt(ga * ga * stemR * stemR + gy * gy), most = 0.004f; // cm je Bild
                if (go > most) { ga *= most / go; gy *= most / go; }
                slip.ang = m::clamp(was.ang + ga, -0.35f / stemR, 0.35f / stemR);
                slip.y = m::clamp(was.y + gy, -0.35f, 0.35f);
                ang = ang0 + slip.ang;
                dir = float3(std::cos(ang), 0.0f, std::sin(ang));
                seat = float3(stemAxis.x, c.y + slip.y, stemAxis.z) + dir * stemR;
                nrm = dir;
            }
            float3 down = float3(0, -1, 0) - nrm * m::dot(float3(0, -1, 0), nrm);
            float3 fwd = m::normalizesafe(down, m::normalizesafe(m::cross(nrm, float3(1, 0, 0)), float3(0, 0, 1)));
            // etwas gedreht je Laus, damit die Kolonie nicht wie ausgerichtet wirkt
            // frisch betastet wippt sie kurz mit dem Hinterleib, sonst bewegt sie sich kaum
            float stir = ap.tapped < 2.0f ? 0.16f : 0.035f;
            float tw = ap.turn + stir * std::sin(w.Habitat.InsectTime * (ap.tapped < 2.0f ? 9.0f : 1.3f) + 6.28f * AP_Hash01((uint32_t)k, 0xA7));
            float3 sideA = m::cross(nrm, fwd);
            fwd = m::normalizesafe(fwd * std::cos(tw) + sideA * std::sin(tw), fwd);
            float size = 0.1f * ap.Length();
            // Den Tropfen hält nur, wer gerade betastet wird, und ab und zu eine andere
            const bool shows = ap.tapped < 5.0f || AP_Hash01((uint32_t)k, 0xA9) < 0.15f;
            AddAphid(out, seat, fwd, nrm, size, (unsigned)k, shows ? m::saturate(ap.drop / 0.15f) : 0.0f);
        }

        // Marienkäfer an der Läusepflanze (gezeichneter Stängelradius 1,1 Zellen wie in HabitatBeetle.cpp)
        AddBeetle(out, w.Habitat.LadybirdBody, w.Habitat.InsectTime, 1.1f * g.cell);

        // Futterinsekten: laufen, putzen sich, zappeln gepackt oder liegen tot; auf alten Resten wächst Schimmel
        const auto& prey = w.Habitat.PreyItems;
        for (int k = 0; k < prey.Length() && k < w.Habitat.Insects.Length(); k++)
        {
            const AntSim::Prey& pr = prey[k];
            const AntSim::InsectBody& ib = w.Habitat.Insects[k];
            if (pr.mg <= 0.0f || ib.init == 0 || Gone(w, cut, pr.cell)) continue;
            InsectLook look;
            look.kind = pr.kind; look.state = pr.state;
            look.feet = ib.feet; look.fwd = ib.fwd; look.up = ib.up;
            look.walked = ib.walked; look.speed = ib.speed; look.dead = ib.dead;
            look.vigor = m::saturate(w.Habitat.PreyVigor(pr) / m::max(0.05f, w.Habitat.Settings ? w.Habitat.Settings->preyWeak : 1.0f)); // geschwächt hineingelegt wehrt sie sich zuerst trotzdem heftig
            look.left = m::saturate(pr.mg / m::max(pr.full, 1e-4f));
            look.time = w.Habitat.InsectTime + 1.7f * (float)k;
            look.id = (unsigned)k + 900u;
            look.spine = ib.spine;
            AddInsect(out, look);
            if (pr.state == AntSim::PreyState::Dead && pr.ageDays > 1.5f)
            {
                float amount = m::saturate((pr.ageDays - 1.5f) / 3.0f);
                AddMold(out, ib.feet, ib.up, InsectLength(pr.kind) * m::max(0.35f, std::cbrt(look.left)) * (0.4f + 0.5f * amount), amount, (unsigned)k + 4000u, amount);
            }
        }
    }

    void FadeWings(PoseFrame& f, float3 cam, float focusCm, float blurFar)
    {
        if (blurFar <= 0.0f || focusCm <= 0.0f) return;
        for (const Part p : { Part::Wings, Part::FlyWing })
            for (Inst& i : f.list[(int)p])
            {
                const float d = m::max(m::distance(i.pos - i.fwd * (0.5f * i.scale.z), cam), 0.1f);
                const float blur = blurFar * std::fabs(d - focusCm) / d;
                i.data.y = m::max(i.data.y, 0.8f * m::saturate((blur - 0.002f) / 0.013f)); // ab rund 4 Bildpunkten in Full HD
            }
    }

    // Abstand eines Punkts zum Kasten um das Teil (cm)
    static float PartGap(int p, const Inst& i, const float3& at)
    {
        struct Box { float3 lo, hi; };
        static const std::vector<Box> boxes = [] {
            std::vector<Box> b((size_t)Part::Count);
            for (int k = 0; k < (int)Part::Count; k++)
            {
                const MeshData md = BuildPart((Part)k, 0);
                Box x{ float3(1e9f), float3(-1e9f) };
                for (const float3& v : md.pos) { x.lo = m::min(x.lo, v); x.hi = m::max(x.hi, v); }
                b[(size_t)k] = x;
            }
            return b;
        }();
        const Box& x = boxes[(size_t)p];
        const float3 d = at - i.pos;
        const float3 fw = m::normalizesafe(i.fwd, float3(0, 0, 1)), up = m::normalizesafe(i.up - fw * m::dot(i.up, fw), float3(0, 1, 0));
        const float3 q(m::dot(d, m::cross(up, fw)), m::dot(d, up), m::dot(d, fw));
        return m::length(m::max(m::max(x.lo * i.scale - q, q - x.hi * i.scale), float3(0, 0, 0)));
    }

    static constexpr uint64_t AntKey = 0x10000000u, AntKeys = 0x10000000u; // Schlüssel wie in AddAnt
    static bool IsAnt(const Inst& i) { const uint64_t k = i.key >> 16; return k >= AntKey && k < AntKey + AntKeys; }

    void ClearSight(PoseFrame& f, float3 cam, int own, float3 look, float radius)
    {
        const uint64_t me = AntKey + (uint64_t)m::max(own, 0);
        const float len = m::distance(cam, look);
        auto blocks = [&](int p, const Inst& i) {
            if (i.scale.x <= 0.0f || i.scale.y <= 0.0f || i.scale.z <= 0.0f) return false;
            for (float t = 0.0f; t < 0.93f; t += 0.06f / m::max(len, 0.06f)) // dicht hinter und neben ihr bleibt alles stehen
                if (PartGap(p, i, m::lerp(cam, look, t)) < m::lerp(0.03f, radius, t)) return true;
            return false;
        };
        std::vector<uint64_t> gone; // Ameisen, von denen auch nur ein Teil im Weg ist
        for (int p = 0; p < (int)Part::Count; p++)
        {
            std::vector<Inst>& l = f.list[p];
            l.erase(std::remove_if(l.begin(), l.end(), [&](const Inst& i) {
                if ((i.key >> 16) == me || m::distance(i.pos, look) > len + 1.5f || !blocks(p, i)) return false;
                if (IsAnt(i)) gone.push_back(i.key >> 16);
                return true;
            }), l.end());
        }
        std::sort(gone.begin(), gone.end());
        for (std::vector<Inst>& l : f.list)
            l.erase(std::remove_if(l.begin(), l.end(), [&](const Inst& i) { return IsAnt(i) && std::binary_search(gone.begin(), gone.end(), i.key >> 16); }), l.end());
    }

    void ClearView(PoseFrame& f, float3 cam, int own, float back, float3 look, float3 chest, float3 tail)
    {
        const uint64_t me = AntKey + (uint64_t)m::max(own, 0);
        const bool ride = own >= 0, behind = ride && back > 0.02f;
        const float reach = 0.6f + back;

        // Wer der Kamera beim Mitlaufen im Weg ist, verschwindet ganz: halbe Ameisen sähen schlimmer aus
        std::vector<uint64_t> gone;
        if (ride)
            for (int p = 0; p < (int)Part::Count; p++)
                for (const Inst& i : f.list[p])
                {
                    // Auch Brut: Vor der Königin lag sie als weiße Wand, von ihr selbst war nichts zu sehen (PC-Runde 24)
                    if ((i.key >> 16) == me || m::distance(i.pos, cam) > reach || i.scale.x <= 0.0f || i.scale.y <= 0.0f || i.scale.z <= 0.0f) continue;
                    bool hit = PartGap(p, i, cam) < (IsAnt(i) ? 0.09f : 0.16f);
                    for (int k = 1; behind && k < 8 && !hit; k++) {
                        const float r = 0.13f - 0.0125f * k;
                        hit = PartGap(p, i, m::lerp(cam, look, k / 8.0f)) < r || PartGap(p, i, m::lerp(cam, chest, k / 8.0f)) < 0.7f * r || PartGap(p, i, m::lerp(cam, tail, k / 8.0f)) < 0.5f * r;
                    } // freie Sicht auf sie, dicht bei ihr bleiben alle stehen
                    if (hit) gone.push_back(i.key >> 16);
                }
        std::sort(gone.begin(), gone.end());

        for (int p = 0; p < (int)Part::Count; p++)
        {
            const bool leg = p == (int)Part::Femur || p == (int)Part::Tibia || p == (int)Part::Tarsus;
            std::vector<Inst>& l = f.list[p];
            l.erase(std::remove_if(l.begin(), l.end(), [&](const Inst& i) {
                if (ride)
                {
                    if (IsAnt(i) && (i.key >> 16) == me)
                    {
                        // Was sie im Kiefer trägt: Steckte die Kamera in der Larve, schwebten nur deren Härchen im Bild (PC-Runde 26)
                        const bool load = p == (int)Part::Egg || p == (int)Part::Larva || p == (int)Part::Cocoon || p == (int)Part::Grain || p == (int)Part::Prey || p == (int)Part::Corpse;
                        return load ? PartGap(p, i, cam) < 0.03f : leg && !behind;
                    }
                    if (std::binary_search(gone.begin(), gone.end(), i.key >> 16)) return true;
                }
                if (m::distance(i.pos, cam) > 0.6f || i.scale.x <= 0.0f || i.scale.y <= 0.0f || i.scale.z <= 0.0f) return false;
                return PartGap(p, i, cam) < 0.03f;
            }), l.end());
        }
    }

    void ShareBrood(const PoseFrame& f, AntSim::SimWorld& w)
    {
        const size_t n = (size_t)w.Ants.BroodItems.Length();
        auto& shape = w.Motion.BroodShape;
        auto& key = w.Motion.BroodShapeKey;
        shape.assign(n * BroodBalls, float4(0, 0, 0, 0));
        key.assign(n, -1);
        for (size_t q = 0; q < f.broodOf.size(); q++)
        {
            const size_t bi = (size_t)f.broodOf[q];
            if (bi >= n) continue;
            for (size_t k = 0; k < (size_t)BroodBalls; k++) shape[bi * BroodBalls + k] = f.broodBalls[q * BroodBalls + k];
            key[bi] = f.broodRest[bi].cellKey * 4 + f.broodRest[bi].stage;
        }
    }
}
