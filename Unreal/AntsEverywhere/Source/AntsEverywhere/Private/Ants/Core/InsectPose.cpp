// Lebende Futterinsekten im Bild: Fruchtfliege, Mehlwurm und kleine Grille aus Einzelteilen, mit Beinen, die im
// Dreifuß-Gang laufen, Putzen, Zappeln in den Kiefern der Ameisen, Springen und totem Liegen. Die Lage kommt aus
// Habitat::Insects (weich geführt, auf der sichtbaren Oberfläche). Reines C++ ohne Unreal.
#include "AntPose.h"
#include "antsim/Habitat.h"
#include <cmath>

namespace AntVis
{
    namespace m = AntSim::math;
    using AntSim::PreyKind;
    using AntSim::PreyState;

    namespace
    {
        constexpr float IP_Pi = 3.14159265f;

        float IP_Hash(unsigned a, unsigned b)
        {
            unsigned h = a * 374761393u + b * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return (float)((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
        }

        void IP_Push(PoseFrame& f, Part p, float3 pos, float3 fwd, float3 up, float3 scale, float4 data)
        {
            Inst i;
            i.pos = pos; i.fwd = fwd; i.up = up; i.scale = scale; i.data = data;
            i.key = ((uint64_t)f.owner << 16) | (uint64_t)(f.ownerSub++ & 0xFFFFu); // Bewegungsvektoren in Unreal
            f.list[(int)p].push_back(i);
        }

        void IP_Rod(PoseFrame& f, Part p, float3 a, float3 b, float thick, float3 up, float4 data)
        {
            float3 d = b - a;
            float l = m::length(d);
            if (l < 1e-5f) return;
            float3 fw = d / l;
            float3 u = m::normalizesafe(up - fw * m::dot(up, fw), m::normalizesafe(m::cross(fw, float3(0.31f, 0.2f, 0.93f)), float3(0, 1, 0)));
            IP_Push(f, p, a, fw, u, float3(thick, thick, l), data);
        }

        /// Wie IP_Rod, aber gleichmäßig vergrößert: Das Teil bringt seine Dicke mit.
        void IP_Glied(PoseFrame& f, Part p, float3 a, float3 b, float3 up, float4 data)
        {
            const float l = m::length(b - a);
            if (l > 1e-5f) IP_Rod(f, p, a, b, l, up, data);
        }

        /// Knie zwischen Hüfte und Fuß bei festen Längen, gebeugt in Richtung bend.
        float3 IP_Knee(float3 hip, float3 foot, float la, float lb, float3 bend)
        {
            float3 d = foot - hip;
            float l = m::max(1e-5f, m::length(d));
            float reach = m::min(l, 0.999f * (la + lb));
            float x = (reach * reach + la * la - lb * lb) / (2.0f * reach);
            float h = std::sqrt(m::max(0.0f, la * la - x * x));
            float3 fw = d / l;
            float3 b = m::normalizesafe(bend - fw * m::dot(bend, fw), float3(0, 1, 0));
            return hip + fw * m::min(x, l) + b * h;
        }

        /// Körperrahmen: lokale Punkte in Körperlängen (x Seite, y oben, z vorne).
        struct IP_Frame
        {
            float3 at, side, up, fwd;
            float s;
            float3 P(float3 q) const { return at + (side * q.x + up * q.y + fwd * q.z) * s; }
            float3 D(float3 q) const { return side * q.x + up * q.y + fwd * q.z; }
        };

        struct IP_Leg { float3 hip, foot; float femur, tibia, thick; }; // rechte Seite, in Körperlängen, Fuß relativ zum Boden

        const IP_Leg IP_FlyLegs[3] = {
            { float3(0.070f, -0.115f, 0.215f), float3(0.235f, 0.0f, 0.450f), 0.250f, 0.360f, 0.052f },
            { float3(0.090f, -0.130f, 0.085f), float3(0.420f, 0.0f, 0.110f), 0.290f, 0.420f, 0.052f },
            { float3(0.080f, -0.115f, -0.040f), float3(0.340f, 0.0f, -0.330f), 0.300f, 0.450f, 0.054f } };
        const IP_Leg IP_CricketLegs[3] = {
            { float3(0.090f, -0.075f, 0.270f), float3(0.260f, 0.0f, 0.480f), 0.190f, 0.260f, 0.050f },
            { float3(0.100f, -0.080f, 0.150f), float3(0.340f, 0.0f, 0.100f), 0.200f, 0.270f, 0.050f },
            { float3(0.105f, -0.050f, 0.030f), float3(0.300f, 0.0f, -0.420f), 0.480f, 0.500f, 0.125f } };

        /// Wie heftig sie sich gepackt wehrt: in Schüben, und mit jedem Biss schwächer, bis sie nur noch zuckt.
        float IP_Fight(const InsectLook& a)
        {
            const float bout = m::saturate(0.62f + 0.75f * std::sin(0.9f * a.time + 1.7f * std::sin(0.37f * a.time)));
            return m::lerp(0.12f, 1.0f, m::saturate(a.vigor)) * m::lerp(0.18f, 1.0f, bout);
        }

        /// Beine beider Tiere. lift = Höhe des Körper-Ursprungs über dem Boden (Körperlängen).
        void IP_Legs(PoseFrame& f, const InsectLook& a, const IP_Frame& b, const IP_Leg* legs, float lift, float stride, int count, float4 data)
        {
            const float t = a.time;
            const float phase = a.walked / (stride * b.s);
            const float move = m::saturate(a.speed / (0.8f * b.s)); // 0 steht, 1 läuft
            for (int k = 0; k < 6; k++)
            {
                int pair = k / 2; float sd = (k & 1) ? 1.0f : -1.0f;
                if ((k * 5 + 2) % 6 >= count) continue; // zerlegte Tiere verlieren Beine
                const IP_Leg& g = legs[pair];
                float3 hip(g.hip.x * sd, g.hip.y, g.hip.z), foot(g.foot.x * sd, -lift, g.foot.z);
                float3 bend(0.55f * sd, 1.0f, pair == 2 && a.kind == PreyKind::Cricket ? -0.4f : 0.0f);
                float r1 = IP_Hash(a.id, 31u + (unsigned)k), r2 = IP_Hash(a.id, 41u + (unsigned)k);
                if (a.state == PreyState::Dead)
                {
                    // Tot: Beine über dem Bauch zusammengezogen
                    float e = a.dead;
                    foot = m::lerp(foot, float3(0.045f * sd * (1.0f + r1), g.hip.y - 0.17f - 0.05f * r2, g.hip.z * 0.8f + 0.05f * (r1 - 0.5f)), e);
                    bend = m::lerp(bend, float3(1.0f * sd, -0.7f, 0.3f - 0.4f * (float)pair), e);
                }
                else if (a.state == PreyState::Held)
                {
                    // Zappelt: jedes Bein strampelt für sich
                    float w = 17.0f + 9.0f * r1;
                    foot += float3(0.08f * std::sin(w * t + 6.0f * r2), 0.09f + 0.09f * std::sin(1.3f * w * t + 5.0f * r1), 0.12f * std::cos(w * t + 3.0f * r2)) * IP_Fight(a);
                }
                else if (a.state == PreyState::Air)
                    foot = float3(foot.x * 0.8f, g.hip.y - 0.22f, foot.z - 0.12f * (float)pair - 0.02f); // hängen nach hinten
                else if (a.state == PreyState::Groom && a.kind == PreyKind::FruitFly)
                {
                    // Putzt sich: Vorderbeine reiben aneinander und wischen über den Kopf, dazwischen die Hinterbeine über die Flügel
                    float part = m::frac(t * 0.16f + IP_Hash(a.id, 7u)), rub = std::sin(26.0f * t);
                    if (pair == 0 && part < 0.65f)
                    {
                        float head = part > 0.35f ? 1.0f : 0.0f;
                        foot = m::lerp(float3(0.022f * sd, -0.16f, 0.53f + 0.045f * rub * sd), float3(0.07f * sd, 0.02f + 0.08f * rub, 0.44f), head);
                        bend = float3(1.0f * sd, 0.2f, 0.2f);
                    }
                    if (pair == 2 && part >= 0.65f)
                    {
                        foot = float3(0.05f * sd, 0.10f + 0.02f * rub * sd, -0.42f + 0.10f * rub);
                        bend = float3(1.0f * sd, 0.7f, -0.2f);
                    }
                }
                else
                {
                    // Dreifuß-Gang: drei Beine stehen, drei schwingen; der Fuß bleibt am Boden stehen, während der Körper weiterzieht
                    int group = (pair + (k & 1)) & 1;
                    float q = m::frac(phase + 0.5f * (float)group), z, y = 0.0f;
                    if (q < 0.6f) z = 0.5f - q / 0.6f;
                    else { float v = (q - 0.6f) / 0.4f; z = -0.5f + v * v * (3.0f - 2.0f * v); y = std::sin(IP_Pi * v); }
                    foot.z += 0.6f * stride * z * move;
                    foot.y += 0.09f * y * move;
                    foot.x += 0.03f * (r1 - 0.5f); foot.z += 0.05f * (r2 - 0.5f);
                }
                float3 H = b.P(hip), F = b.P(foot);
                if (a.kind == PreyKind::Cricket)
                {
                    // Der Fuß liegt flach nach außen am Boden, das Gelenk steht etwas darüber
                    const bool sprung = pair == 2;
                    const float fuss = (sprung ? 0.170f : 0.120f) * b.s;
                    float3 weg = m::normalizesafe(b.D(float3(foot.x - hip.x, 0.0f, foot.z - hip.z)), b.fwd);
                    float3 A = F - weg * (fuss * 0.92f) + b.up * (fuss * 0.38f);
                    float3 K = IP_Knee(H, A, g.femur * b.s, g.tibia * b.s, b.D(bend));
                    float3 d = A - K; const float l = m::length(d), lt = g.tibia * b.s;
                    if (l > lt) A = K + d * (lt / l);
                    IP_Glied(f, sprung ? Part::CricketThigh : Part::CricketFemur, H, K, b.up, data);
                    IP_Glied(f, sprung ? Part::CricketShin : Part::CricketTibia, K, A, b.up, data);
                    IP_Glied(f, Part::CricketFoot, A, A + m::normalizesafe(F - A, weg) * fuss, b.up, data);
                    continue;
                }
                float3 K = IP_Knee(H, F, g.femur * b.s, g.tibia * b.s, b.D(bend));
                float th = g.thick * b.s;
                IP_Rod(f, Part::InsectFemur, H, K, th, b.up, data);
                // reicht das Bein nicht ganz, endet es in seiner Länge
                float3 d = F - K; float l = m::length(d), lt = g.tibia * b.s;
                IP_Rod(f, Part::InsectTibia, K, l > lt ? K + d * (lt / l) : F, m::min(th, 0.056f * b.s), b.up, data);
            }
        }

        void IP_Fly(PoseFrame& f, const InsectLook& a, float len)
        {
            IP_Frame b;
            b.s = len;
            b.up = m::normalizesafe(a.up, float3(0, 1, 0));
            b.fwd = m::normalizesafe(a.fwd - b.up * m::dot(a.fwd, b.up), float3(0, 0, 1));
            float lift = 0.265f, wild = 0.0f;
            const float side = IP_Hash(a.id, 3u) < 0.5f ? -1.0f : 1.0f;
            if (a.state == PreyState::Held) wild = 1.0f;
            float roll = a.dead * side * (1.5f + 0.8f * IP_Hash(a.id, 5u)) + wild * 0.45f * std::sin(9.0f * a.time);
            lift = m::lerp(lift, 0.165f, a.dead) - 0.03f * wild;
            float3 s0 = m::cross(b.up, b.fwd);
            if (wild > 0.0f)
            {
                float yw = 0.25f * std::sin(13.0f * a.time + 1.0f);
                b.fwd = b.fwd * std::cos(yw) + s0 * std::sin(yw);
                s0 = m::cross(b.up, b.fwd);
            }
            float3 floorUp = b.up;
            b.at = a.feet + floorUp * (lift * len);
            b.up = b.up * std::cos(roll) + s0 * std::sin(roll);
            b.side = m::cross(b.up, b.fwd);
            const float rnd = IP_Hash(a.id, 1u);
            const float4 data(0.0f, 0.0f, rnd, 5.0f);
            IP_Push(f, Part::FlyBody, b.at, b.fwd, b.up, float3(len), data);
            IP_Legs(f, a, b, IP_FlyLegs, lift, 0.50f, 6, data);
            // Flügel: in Ruhe flach über dem Hinterleib übereinander; gepackt oder in der Luft schwirren sie
            const bool buzz = a.state == PreyState::Air || (a.state == PreyState::Held && std::sin(2.1f * a.time + 9.0f * rnd) > -0.2f);
            for (int sd = -1; sd <= 1; sd += 2)
            {
                float S = (float)sd;
                float open = a.state == PreyState::Air ? 1.25f : buzz ? 0.9f : 0.07f + 0.9f * a.dead * IP_Hash(a.id, 11u + (unsigned)(sd + 1));
                float beat = buzz ? 0.75f * std::sin(a.time * 90.0f + S) : 0.0f;
                const float rest = buzz ? 0.02f : -0.10f; // in Ruhe entlang des Hinterleibs geneigt
                float3 back = b.D(m::normalize(float3(S * std::sin(open), rest + beat, -std::cos(open))));
                float3 up = b.D(m::normalizesafe(float3(0.16f * S, 1.0f, 0.06f) - float3(S * std::sin(open), rest + beat, -std::cos(open)) * beat, float3(0, 1, 0)));
                float w = 0.96f * len;
                IP_Push(f, Part::FlyWing, b.P(float3(0.095f * S, 0.150f + 0.007f * S, -0.005f)), -back, up, float3(S * w, w, w), float4(0, 0, 0, 0));
            }
        }

        void IP_Cricket(PoseFrame& f, const InsectLook& a, float len)
        {
            IP_Frame b;
            b.s = len;
            b.up = m::normalizesafe(a.up, float3(0, 1, 0));
            b.fwd = m::normalizesafe(a.fwd - b.up * m::dot(a.fwd, b.up), float3(0, 0, 1));
            float3 s0 = m::cross(b.up, b.fwd);
            const float wild = a.state == PreyState::Held ? IP_Fight(a) : 0.0f;
            float roll = a.dead * (IP_Hash(a.id, 3u) < 0.5f ? -1.35f : 1.35f) + 0.25f * wild * std::sin(8.0f * a.time);
            float lift = m::lerp(0.185f - 0.03f * wild, 0.13f, a.dead);
            b.at = a.feet + b.up * (lift * len);
            b.up = b.up * std::cos(roll) + s0 * std::sin(roll);
            b.side = m::cross(b.up, b.fwd);
            const float rnd = IP_Hash(a.id, 1u);
            const float4 data(0.0f, 1.0f, rnd, 5.0f);
            IP_Push(f, Part::CricketBody, b.at, b.fwd, b.up, float3(len), data);
            IP_Legs(f, a, b, IP_CricketLegs, lift, 0.42f, a.state == PreyState::Dead ? (int)std::ceil(6.0f * m::saturate(1.6f * a.left - 0.5f)) : 6, data);
            // lange Fühler, tasten langsam
            for (int sd = -1; sd <= 1; sd += 2)
            {
                float S = (float)sd, q = std::sin(1.7f * a.time + 2.0f * S + 6.0f * rnd) * (1.0f - a.dead);
                const float3 dir = b.D(m::normalize(float3((0.42f + 0.20f * q) * S, 0.30f + 0.10f * q - 0.25f * a.dead, 1.0f)));
                const float3 fuss = b.P(float3(0.044f * S, 0.028f, 0.482f)), auf = m::normalizesafe(b.up - dir * m::dot(b.up, dir), b.up);
                IP_Push(f, Part::CricketFeeler, fuss, dir, auf, float3(1.35f * len), data);
            }
        }

        void IP_Worm(PoseFrame& f, const InsectLook& a)
        {
            constexpr int Rings = 13;
            const float r = 0.072f;
            const float4 data(0.0f, 0.5f, IP_Hash(a.id, 1u), 5.0f);
            float3 up = m::normalizesafe(a.up, float3(0, 1, 0));
            auto at = [&](float u) // 0 = Kopf, 1 = Hinterende
            {
                float x = m::clamp(u, 0.0f, 1.0f) * (float)(AntSim::InsectBody::Spine - 1);
                int i = m::min((int)x, AntSim::InsectBody::Spine - 2);
                float t = x - (float)i;
                auto P = [&](int k) { return a.spine[m::clamp(k, 0, AntSim::InsectBody::Spine - 1)]; };
                float3 p0 = P(i - 1), p1 = P(i), p2 = P(i + 1), p3 = P(i + 2);
                float3 p = (p1 * 2.0f + (p2 - p0) * t + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * (t * t) + (p1 * 3.0f - p0 - p2 * 3.0f + p3) * (t * t * t)) * 0.5f;
                if (a.state == PreyState::Held)
                {
                    float3 sd = m::normalizesafe(m::cross(up, a.fwd), float3(1, 0, 0));
                    p += sd * (0.09f * std::sin(7.0f * a.time + 5.0f * u) * std::fabs(u - 0.45f) * 2.0f); // windet sich
                }
                return p + up * r;
            };
            int show = m::max(1, (int)std::ceil((float)Rings * m::saturate(a.left))); // zerlegt: wird von hinten kürzer
            for (int k = 0; k < show; k++)
            {
                float u0 = (float)k / Rings, u1 = (float)(k + 1) / Rings;
                float3 p0 = at(u0), p1 = at(u1), d = p0 - p1;
                float l = m::length(d);
                float3 fw = l > 1e-6f ? d / l : a.fwd;
                float wide = r * (k == 0 ? 0.94f : k == Rings - 1 ? 0.84f : k == Rings - 2 ? 0.92f : k == Rings - 3 ? 0.97f : 1.0f);
                // Kriechen: Ringe ziehen sich wellenförmig zusammen
                wide *= 1.0f + 0.03f * std::sin(a.walked * 14.0f + 1.2f * (float)k) * m::saturate(a.speed * 10.0f);
                float3 u = m::normalizesafe(up - fw * m::dot(up, fw), float3(0, 1, 0));
                IP_Push(f, k == Rings - 1 ? Part::WormTail : Part::WormRing, (p0 + p1) * 0.5f, fw, u, float3(wide, wide, l), data);
                if (k == 0) IP_Push(f, Part::WormHead, p0, fw, u, float3(r * 0.80f, r * 0.80f, r * 0.95f), data);
                if (k < 3 && a.dead < 0.5f)
                    for (int sd = -1; sd <= 1; sd += 2) // drei kurze Beinpaare vorne
                    {
                        float3 side = m::cross(u, fw) * (float)sd;
                        float sw = std::sin(a.walked * 40.0f + 2.1f * (float)k + 1.6f * (float)sd) * m::saturate(a.speed * 10.0f);
                        float3 mid = (p0 + p1) * 0.5f, h = mid + side * (0.55f * r) - u * (0.72f * r), kn = mid + side * (1.25f * r) - u * (0.65f * r) + fw * (0.2f * r * sw);
                        IP_Rod(f, Part::InsectFemur, h, kn, 0.016f, u, data);
                        IP_Rod(f, Part::InsectTibia, kn, mid + side * (1.45f * r) - u * (0.99f * r) + fw * (0.55f * r * sw), 0.014f, u, data);
                    }
            }
        }
    }

    void AddBeetle(PoseFrame& out, const AntSim::BeetleBody& b, float time, float stem)
    {
        if (b.init == 0) return;
        out.Own(0x70000001u);
        IP_Frame q;
        const float len = 0.7f;
        q.s = len;
        q.up = m::normalizesafe(b.up, float3(0, 1, 0));
        q.fwd = m::normalizesafe(b.fwd - q.up * m::dot(b.fwd, q.up), float3(0, 0, 1));
        q.side = m::normalizesafe(m::cross(q.up, q.fwd), float3(1, 0, 0));
        const float walk = m::saturate(b.speed / 0.4f) * (1.0f - b.fly), still = (1.0f - walk) * (1.0f - b.fly) * (1.0f - b.duck);
        const float phase = b.walked / (0.42f * len), lift = 0.085f * (1.0f - 0.85f * b.duck);
        const float rock = 0.004f * std::sin(IP_Pi * 4.0f * phase) * walk + 0.0025f * std::sin(1.9f * time) * still;
        q.at = b.feet + q.up * ((lift + rock) * len);
        const float4 body(0.0f, 0.0f, 0.5f, 8.0f), shell(1.0f, 0.0f, 0.5f, 8.0f), bein(0.0f, 1.0f, 0.5f, 8.0f);
        IP_Push(out, Part::BeetleBody, q.at, q.fwd, q.up, float3(len, len, len), body);

        // Kopf: nickt beim Fressen an die Laus, geduckt unter den Halsschild gezogen
        {
            const float nod = 0.25f + b.eat * (0.45f + 0.10f * std::sin(9.0f * time)) + 0.05f * std::sin(2.3f * time) * still;
            const float turn = 0.10f * std::sin(0.9f * time) * still;
            const float3 n = q.P(float3(0.0f, 0.115f - 0.025f * b.duck, 0.385f - 0.055f * b.duck));
            const float3 fw = m::normalizesafe(q.D(float3(std::sin(turn), -std::sin(nod), std::cos(nod))), q.fwd);
            IP_Push(out, Part::BeetleHead, n, fw, m::normalizesafe(q.up - fw * m::dot(q.up, fw), q.up), float3(len, len, len) * 0.86f, body);
        }

        // Deckflügel: drehen um die Schulter nach außen und oben
        for (int sd = -1; sd <= 1; sd += 2)
        {
            const float s = (float)sd, o = b.wings, yaw = 0.95f * o * s, tilt = 0.75f * o;
            const float3 hinge(0.115f * s, 0.255f, 0.235f);
            // Achsen in Körper-Koordinaten: erst Spitze anheben (um x), dann nach außen schwenken (um y)
            const float3 f0(-std::sin(yaw) * std::cos(tilt), -std::sin(tilt), std::cos(yaw) * std::cos(tilt));
            const float3 u0 = m::normalizesafe(float3(-std::sin(yaw) * std::sin(tilt), std::cos(tilt), std::cos(yaw) * std::sin(tilt)), float3(0, 1, 0));
            const float3 x0 = m::cross(u0, f0);
            const float3 at = hinge - (x0 * hinge.x + u0 * hinge.y + f0 * hinge.z);
            IP_Push(out, sd < 0 ? Part::BeetleElytronL : Part::BeetleElytronR, q.P(at), q.D(f0), q.D(u0), float3(len, len, len), shell);
        }

        // Hautflügel: schlagen zu schnell fürs Auge (etwa 80 Hz), darum ein Schleier aus dünnen Lagen
        if (b.wings > 0.35f)
        {
            const float show = m::saturate((b.wings - 0.35f) / 0.4f);
            const int layers = 16;
            for (int sd = -1; sd <= 1; sd += 2)
                for (int l = 0; l < layers; l++)
                {
                    const float s = (float)sd, beat = b.fly > 0.02f ? -0.10f + 1.05f * std::cos(IP_Pi * ((float)l + 0.5f) / (float)layers) * m::max(0.25f, b.fly) : 0.05f * (float)l;
                    const float yaw = 0.35f + 0.95f * show;
                    const float3 back(s * std::sin(yaw) * std::cos(beat), std::sin(beat), -std::cos(yaw) * std::cos(beat)); // Gelenk -> Spitze
                    const float3 n = m::normalizesafe(float3(-s * std::sin(beat), std::cos(beat), 0.0f), float3(0, 1, 0));
                    const float w = 1.15f * len * (0.4f + 0.6f * show);
                    IP_Push(out, Part::Wings, q.P(float3(0.13f * s, 0.215f, 0.17f)), q.D(back * -1.0f), q.D(m::normalizesafe(n - back * m::dot(n, back), n)), float3(s * w, w, w), float4(0.17f * show, 0.0f, 0.0f, 0.0f));
                }
        }

        // Beine: Dreifuß-Gang, die Füße greifen um den Stängel; im Flug angewinkelt, geduckt unter den Körper gezogen
        const float r = m::max(0.05f, stem / len);
        const float hipZ[3] = { 0.255f, 0.090f, -0.075f }, footZ[3] = { 0.420f, 0.075f, -0.290f }, wide[3] = { 1.10f, 1.35f, 1.20f };
        for (int k = 0; k < 6; k++)
        {
            const int pair = k / 2;
            const float s = (k & 1) ? 1.0f : -1.0f;
            const float3 hip(0.150f * s, 0.030f, hipZ[pair]);
            const float u = m::frac(phase + 0.5f * (float)((pair + (k & 1)) & 1) + 0.04f * (IP_Hash(5u, (unsigned)k) - 0.5f));
            float z, y = 0.0f;
            if (u < 0.6f) z = 0.5f - u / 0.6f;
            else { const float w = (u - 0.6f) / 0.4f; z = -0.5f + w * w * (3.0f - 2.0f * w); y = 0.055f * std::sin(IP_Pi * w); }
            const float ang = wide[pair] * (1.0f - 0.25f * b.duck);
            float3 foot((r * std::sin(ang) + 0.10f) * s, -lift - r * (1.0f - std::cos(ang)) + y * walk, footZ[pair] + 0.25f * z * walk);
            foot = m::lerp(foot, float3(0.170f * s, -lift * 0.6f, hipZ[pair] + 0.02f), b.duck * 0.9f);
            foot = m::lerp(foot, float3(0.235f * s, -0.115f, footZ[pair] * 0.75f - 0.09f), b.fly);
            const float3 knee = IP_Knee(hip, foot, 0.175f, 0.205f, float3(1.0f * s, 0.55f, pair == 0 ? 0.35f : pair == 2 ? -0.35f : 0.0f));
            IP_Rod(out, Part::InsectFemur, q.P(hip), q.P(knee), 0.060f * len, q.up, bein);
            IP_Rod(out, Part::InsectTibia, q.P(knee), q.P(foot), 0.045f * len, q.up, bein);
        }
    }

    float InsectLength(int kind) { return kind == PreyKind::FruitFly ? 0.25f : kind == PreyKind::Mealworm ? 1.1f : 0.75f; }

    void AddInsect(PoseFrame& out, const InsectLook& a)
    {
        out.Own(0x60000000u + a.id);
        const float size = 0.94f + 0.12f * IP_Hash(a.id, 2u);
        if (a.kind == PreyKind::Mealworm) { if (a.spine) IP_Worm(out, a); }
        else if (a.kind == PreyKind::Cricket) IP_Cricket(out, a, InsectLength(a.kind) * size * m::max(0.6f, std::cbrt(m::saturate(a.left))));
        else IP_Fly(out, a, InsectLength(a.kind) * size);
        out.things++;
    }
}
