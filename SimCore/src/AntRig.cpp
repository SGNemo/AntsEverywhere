// Portiert aus Assets/AntSim/Runtime/AntRig.cs (bitgleich, siehe SimCore/PORTING.md).
#include "antsim/AntRig.h"
#include "antsim/AntSystem.h"
#include "antsim/SoilSystem.h"

namespace AntSim
{
    void RigJob::Execute(int i)
    {
        if (detail[i] == 0) { InvalidateLegs(i); return; }
        AntBody b = bodies[i];
        if (b.init == 0) { InvalidateLegs(i); return; }
        Ant a = ants[i];
        AntGait g = gait[i];
        float s = b.scale > 0.0f ? b.scale : 1.0f;

        float3 up = b.up;
        // Körperachse für Hüften und Füße: Brust–Hinterleib (Kopfschwenken bewegt die Beine nicht)
        float3 fwd = math::normalizesafe(b.thorax - b.gaster, float3(0, 0, 1));
        fwd = math::normalizesafe(fwd - up * math::dot(fwd, up) * 0.5f, fwd); // Körper darf etwas geneigt sein
        float3 headFwd = math::normalizesafe(b.head - b.thorax, fwd);
        float3 side = math::normalizesafe(math::cross(up, fwd), float3(1, 0, 0));
        float3 upB = math::cross(fwd, side); // senkrecht zur Körperachse
        int jb = i * RigLayout::JointsPerAnt;

        float stride = MotionParams::Stride(m, b.speed, s);
        bool grooming = g.mode == GaitMode::Groom;
        bool still = g.mode == GaitMode::Still;
        bool moving = b.speed > 0.03f * s;
        // Dreifuß ab ~0,5 Körperlängen/s, darunter Wellengang; Königin immer Wellengang (Zollikofer 1994)
        float tripodW = a.state == AntState::Queen ? 0.0f : math::saturate((b.speed - 0.15f * s) / (0.2f * s));
        // Wie viele Beine je Dreifuß-Gruppe setzen gerade schnell nach? (höchstens eins je Gruppe)
        int forcedA = 0, forcedB = 0;
        for (int k2 = 0; k2 < RigLayout::Legs; k2++)
            if (legs[i * RigLayout::Legs + k2].swing == 2) { if (RigLayout::Tripod(k2) == 0) forcedA++; else forcedB++; }

        Near ball;
        Gather(b.thorax, 0.42f * s, ball);

        // ---------------- Beine ----------------
        for (int k = 0; k < RigLayout::Legs; k++)
        {
            int li = i * RigLayout::Legs + k;
            LegState L = legs[li];
            float3 hipL = RigLayout::Hip(k) * s;
            float3 hip = b.thorax + side * hipL.x + upB * hipL.y + fwd * hipL.z;
            float2 seg = RigLayout::Segments(k) * s;
            float3 restL = RigLayout::Foot(k) * s;

            // Phase dieses Beins. Schnell: Dreifuß (Gruppe B um eine halbe Periode versetzt).
            // Sehr langsam, beim Anlaufen und bei der Königin: Wellengang von hinten nach vorne (L3 → L2 → L1).
            float tripodOff = RigLayout::Tripod(k) == 0 ? 0.0f : 0.5f;
            float waveOff = (RigLayout::Pair(k) == 2 ? 0.0f : RigLayout::Pair(k) == 1 ? 1.0f / 3.0f : 2.0f / 3.0f) + (RigLayout::Side(k) > 0 ? 0.5f : 0.0f);
            float ph = math::frac(b.gaitPhase + math::lerp(waveOff, tripodOff, tripodW) + (Hash01(i * 6 + k) - 0.5f) * 0.1f + 0.04f * AntLife::Drift(time * 0.8f, (uint)i * 64u + 20u + (uint)k));
            float swingShare = 1.0f - math::lerp(0.8f, duty, tripodW);
            bool inSwing = ph < swingShare;
            float sw = inSwing ? ph / swingShare : 0.0f;

            // Zielpunkt: Ruhelage plus halber Schritt nach vorne, auf die nächste Oberfläche gesetzt
            // (jeder Tritt fällt etwas anders aus: kürzer, weiter, breiter; jede Ameise steht etwas breiter oder schmaler)
            float reach = stride * duty * 0.5f;
            const uint stepKey = (uint)(i * 6 + k) * 7919u + L.steps;
            const float tread = AntLife::Hash01(stepKey, 1u) - 0.5f, wide = AntLife::Hash01(stepKey, 2u) - 0.5f;
            restL.x *= 0.92f + 0.16f * AntLife::Hash01((uint)i, 12u) + 0.14f * wide;
            restL.z += 0.03f * s * tread;
            float3 restW = b.thorax + side * restL.x + fwd * (restL.z + reach * (1.0f + 0.3f * tread)) - up * AntShape::Ride * s;
            const float maxR = (seg.x + seg.y) * 0.95f;
            const float3 outward = side * (float)RigLayout::Side(k);
            float3 tgt = Foothold(restW, hip, up, outward, maxR, s);
            // Vorderfuß neben den Kopf setzen, nicht darunter: Dreht sie den Kopf oder läuft um eine Kurve, ging die Schiene mitten durch ihn
            const float3 headOut = math::normalizesafe(outward - headFwd * math::dot(outward, headFwd), outward);
            if (RigLayout::Pair(k) == 0)
            {
                const float3 d = tgt - b.head;
                const float along = math::saturate(1.0f - (math::abs(math::dot(d, headFwd)) - 0.05f * s) / (0.04f * s));
                const float inside = 0.055f * s - math::dot(d, headOut);
                if (along * inside > 0.0f) tgt = Ground(tgt + headOut * (along * inside), up, s);
            }
            tgt += ball.Off(tgt); // auf die Larve treten statt hinein
            if (field.sdf != nullptr) tgt = field.sdf->KeepDry(tgt, 0.02f * s); // Füße am Rand des Tropfens, nicht darin

            if (L.init == 0)
            {
                float3 r0 = Foothold(b.thorax + side * restL.x + fwd * restL.z - up * AntShape::Ride * s, hip, up, outward, maxR, s);
                L.foot = L.planted = L.target = r0;
                L.swing = 0;
                L.init = 1;
            }

            bool groomLeg = grooming && RigLayout::Pair(k) == 0 && RigLayout::Side(k) == g.groomSide;
            if (groomLeg)
            {
                // Vorderbein zieht den Fühler durch die Putzscharte: vom Knick zur Spitze, danach kurz zum Mund.
                // Tempo und Pausen wechseln; der Fuß läuft weich nach (auch beim Anheben vom Boden).
                const int ab = jb + RigLayout::Legs * 3 + (g.groomSide > 0 ? 3 : 0);
                const float u = math::frac(time * 0.95f * (0.8f + 0.4f * Hash01(i * 13 + 5)) + 0.25f * AntLife::Drift(time * 0.4f, (uint)i * 64u + 30u));
                auto ease = [](float x0, float x1, float x) { float t = math::saturate((x - x0) / (x1 - x0)); return t * t * (3.0f - 2.0f * t); };
                const float3 on = math::lerp(joints[ab + 1], joints[ab + 2], 0.1f + 0.85f * ease(0.0f, 0.62f, u));
                const float3 mouth = b.head + headFwd * 0.05f * s - upB * 0.03f * s + side * (g.groomSide * 0.01f) * s;
                const float3 want = math::lerp(on, mouth, ease(0.62f, 0.78f, u) * (1.0f - ease(0.86f, 1.0f, u)));
                L.foot = math::lerp(L.foot, want, 1.0f - math::exp(-16.0f * dt));
                L.swing = 2;
                L.t = 0.0f;
                L.planted = L.foot;
                L.target = tgt;
            }
            else if (L.swing == 2)
            {
                // Nachsetz-Schritt (nach dem Putzen, beim Drehen auf der Stelle, wenn der Körper geschoben wurde)
                L.t += dt / (0.08f * L.pace);
                L.target = tgt;
                float e = math::saturate(L.t);
                L.foot = math::lerp(L.planted, L.target, e * e * (3.0f - 2.0f * e)) + up * RigLayout::LegLift * s * math::sin(math::PI_F * e);
                if (L.t >= 1.0f) { L.swing = 0; L.planted = L.foot = L.target; L.steps++; }
            }
            else if (L.swing == 1 && !moving)
            {
                // angehalten mitten im Schritt: Fuß in ~80 ms fertig aufsetzen statt in der Luft zu bleiben
                L.swing = 2;
                L.t = 0.0f;
                L.pace = 1.0f + 0.6f * AntLife::Hash01(stepKey, 4u);
                L.planted = L.foot;
            }
            else if (inSwing && !still && moving)
            {
                if (L.swing == 0) { L.swing = 1; L.planted = L.foot; } // abheben
                L.target = tgt;
                float lift = RigLayout::LegLift * s * (0.75f + 0.5f * AntLife::Hash01(stepKey, 3u)) * math::sin(math::PI_F * sw);
                float e = sw * sw * (3.0f - 2.0f * sw); // weich
                L.foot = math::lerp(L.planted, L.target, e) + up * lift;
            }
            else
            {
                if (L.swing == 1)
                {
                    // aufsetzen
                    L.swing = 0;
                    L.planted = L.target;
                    L.foot = L.planted;
                    L.steps++;
                }
                // Fuß zu weit weg (Körper geschoben, gedreht, Untergrund weggebrochen): schnell nachsetzen,
                // höchstens ein Bein je Dreifuß-Gruppe gleichzeitig
                bool groupFree = RigLayout::Tripod(k) == 0 ? forcedA == 0 : forcedB == 0;
                bool tooFar = math::distance(hip, L.foot) > maxR || math::distance(L.foot, tgt) > math::max(stride * 0.6f + stride * duty * 0.5f, 0.1f * s);
                // Im Stehen setzt ab und zu ein Bein um (wach etwa alle 10 s eines), Schlafende nicht
                const float beat = time * 0.6f + 97.0f * Hash01(i * 6 + k);
                const bool shift = !moving && !still && b.awake > 0.5f && groupFree && math::frac(beat) < 0.6f * dt &&
                                   AntLife::Hash01((uint)(int)math::floor(beat), (uint)(i * 6 + k) + 5000u) < 0.028f * AntLife::Vigor(i, time);
                if (shift) L.steps++;
                if (shift || tooFar && (groupFree || math::distance(hip, L.foot) > maxR))
                {
                    L.swing = 2;
                    L.t = 0.0f;
                    L.pace = shift ? 1.6f + 1.2f * AntLife::Hash01(stepKey, 4u) : 0.9f + 0.7f * AntLife::Hash01(stepKey, 4u);
                    L.planted = L.foot;
                    if (RigLayout::Tripod(k) == 0) forcedA++; else forcedB++;
                }
            }
            legs[li] = L;

            // Zwei-Gelenk: Knie zeigt nach oben und außen
            float3 pole = hip + up * 0.1f * s + side * (float)RigLayout::Side(k) * 0.05f * s;
            float3 footReach;
            float3 knee = Knee(hip, L.foot + ball.Off(L.foot), seg.x, seg.y, pole, footReach);
            if (RigLayout::Pair(k) == 0 && !groomLeg)
            {
                // Steckt das Bein trotzdem im Kopf, dreht das Knie so weit nach außen, wie es darin steckt (weich, ohne Sprung)
                float deep = 0.0f;
                for (int t = 1; t <= 10; t++)
                {
                    const float3 d = (t <= 4 ? math::lerp(hip, knee, 0.25f * (float)t) : math::lerp(knee, footReach, (float)(t - 4) / 6.0f)) - b.head;
                    const float z = math::dot(d, headFwd);
                    const float3 q = d - headFwd * z;
                    deep = math::max(deep, 1.15f - math::sqrt(math::lengthsq(q) / (0.034f * 0.034f * s * s) + z * z / (0.046f * 0.046f * s * s)));
                }
                if (deep > 0.0f) knee = Knee(hip, L.foot + ball.Off(L.foot), seg.x, seg.y, pole + headOut * (0.35f * math::saturate(deep * 1.5f)) * s, footReach);
            }
            joints[jb + k * 3 + 0] = hip;
            joints[jb + k * 3 + 1] = knee;
            joints[jb + k * 3 + 2] = footReach;
        }

        // ---------------- Fühler ----------------
        bool walking = g.mode == GaitMode::Walk && g.speed > 0.01f;
        bool carry = a.state == AntState::Carry || a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry;
        float4 nz = b.antennaNoise;
        const float vigor = AntLife::Vigor(i, time);
        const float awake = 0.12f + 0.88f * b.awake;
        for (int sd = 0; sd < 2; sd++)
        {
            FeelerState F = feelers[i * 2 + sd];
            const uint fk = (uint)i * 64u + 40u + (uint)sd * 8u;
            const bool fresh = F.init == 0;
            if (fresh) F.clock = 1000.0f * AntLife::Hash01(fk, 3u);
            // Tasten kommt in Schüben: mal lebhaft, mal kurz innehalten
            const float urge = math::saturate(0.75f + 0.65f * AntLife::Drift(time * 0.6f, fk + 3u));
            const float hz = walking ? m.antennaHz : grooming ? 1.5f : g.mode == GaitMode::Stop ? 0.5f * m.antennaSearchHz : 0.6f * m.antennaSearchHz;
            F.clock += dt * hz * (0.9f + 0.2f * AntLife::Hash01(fk, 4u)) * math::clamp(vigor, 0.6f, 1.4f) * awake;
            if (F.clock > 1000.0f) F.clock -= 1000.0f; // alle Vielfachen unten haben eine Nachkommastelle: die Schwingung läuft nahtlos weiter
            const float ph2 = F.clock * 6.2831853f;
            float sideSign = sd == 0 ? -1.0f : 1.0f;
            float3 hSide = math::normalizesafe(math::cross(up, headFwd), side);
            float3 hUp = math::cross(headFwd, hSide);
            float3 baseP = b.head + headFwd * 0.03f * s + hSide * sideSign * 0.013f * s + hUp * 0.016f * s;
            // Grundhaltung: Schaft schräg nach vorne-außen-oben, Geißel nach vorne-unten
            float yaw = 0.55f, pitch = 0.45f, fYaw = 0.10f, fPitch = -0.95f;
            // Jede Seite hält ihren Fühler anders (einer weiter außen und hoch, der andere vorn und tief) und tauscht
            // langsam, über etwa 5 bis 10 s: gemeinsame Neigung gegengleich plus eigene Abweichung je Seite
            const float lean = AntLife::Drift(time * 0.17f, (uint)i * 64u + 60u);
            auto own = [&](float rate, uint k) { return 0.8f * sideSign * lean + 0.6f * AntLife::Drift(time * rate, fk + 0x40000000u + k); };
            const float ownYaw = 0.45f * own(0.21f, 0u), ownPitch = 0.32f * own(0.19f, 1u), ownBend = 0.30f * own(0.26f, 2u);
            float nYaw = sd == 0 ? nz.x : nz.y, nPitch = sd == 0 ? nz.z : nz.w;
            if (walking)
            {
                // abwechselnd links/rechts schwingen plus Zufall; auf der Spur eng und tief, beim Erkunden weit (±60°)
                bool trail = g.onTrail != 0 || carry;
                float ampY = trail ? 0.2f : 0.55f;
                float sweep = math::sin(ph2 + sd * math::PI_F);
                yaw += ampY * vigor * (0.45f * sweep + 0.3f * nYaw + 0.5f * AntLife::Drift(time * 1.1f, fk));
                fYaw += 0.15f * sweep;
                fPitch += (trail ? -0.18f : -0.05f) - 0.2f * math::max(0.0f, math::sin(2.0f * ph2 + sd * 1.3f)) + 0.1f * nPitch + 0.2f * AntLife::Drift(time * 1.3f, fk + 1u);
                pitch += 0.12f * AntLife::Drift(time * 0.9f, fk + 2u);
                const float hold = trail ? 0.65f : 1.0f; // auf der Spur bleiben beide näher am Boden
                yaw += hold * ownYaw; pitch += hold * ownPitch; fPitch += hold * ownBend;
                if (carry) { pitch += 0.25f; fPitch += 0.3f; } // mit Last: Fühler höher
            }
            else if (g.mode == GaitMode::Stop && b.hungry != 0 && b.contactDist < 0.4f)
            {
                // Hungrige bettelt: Fühler trommeln schnell auf die nächste Nestgenossin
                float3 toC = b.contact - baseP;
                float cy = math::atan2(math::dot(toC, hSide), math::dot(toC, headFwd));
                yaw = sideSign * cy + 0.3f + 0.15f * math::sin(ph2 * 2.4f + sd * 2.2f);
                pitch = 0.3f;
                fYaw = -0.2f;
                fPitch = -0.6f + 0.35f * math::sin(ph2 * 3.0f + sd * 1.7f);
            }
            else if (g.mode == GaitMode::Stop)
            {
                // Tasten: weite, unabhängige Bewegungen, schnell
                float n1 = 0.5f * math::sin(ph2 * (1.0f + 0.3f * sd) + sd * 2.0f) + 0.3f * nYaw + 0.6f * AntLife::Drift(time * 1.6f, fk);
                float n2 = 0.5f * math::sin(ph2 * 1.7f + sd) + 0.3f * nPitch + 0.6f * AntLife::Drift(time * 1.9f, fk + 1u);
                yaw += 0.55f * urge * n1;
                pitch += 0.2f * urge * n2;
                fPitch += -0.35f * (0.5f + 0.5f * n2);
                yaw += 0.8f * ownYaw; pitch += 0.8f * ownPitch; fPitch += 0.8f * ownBend;
            }
            else if (b.act == FoodRole::Donor)
            {
                // Geberin: Mandibeln weit offen, Fühler nach hinten-oben angelegt (Hölldobler & Wilson 1990)
                yaw = 1.15f + 0.05f * nYaw; pitch = 0.95f; fYaw = 0.5f; fPitch = -0.15f + 0.05f * math::sin(ph2 * 0.5f + sd);
            }
            else if (b.act == FoodRole::Receiver || b.act == FoodRole::Groomer || b.act == FoodRole::Drink || b.act == FoodRole::FeedLarva)
            {
                // Bettlerin trommelt schnell mit den Fühlern auf Kopf und Mundwerkzeuge der Geberin; beim Trinken,
                // Larvenfüttern und Putzen tasten die Fühler langsamer am Ziel
                float3 toC = b.contact - baseP;
                float cy = math::atan2(math::dot(toC, hSide), math::dot(toC, headFwd));
                float cp = math::atan2(math::dot(toC, hUp), math::length(toC - hUp * math::dot(toC, hUp)));
                float drum = b.act == FoodRole::Receiver ? 2.4f : 0.8f;
                yaw = sideSign * cy + 0.35f + 0.12f * math::sin(ph2 * drum + sd * 2.2f);
                pitch = 0.25f + 0.5f * cp;
                fYaw = -0.25f;
                fPitch = -0.7f + 0.35f * math::sin(ph2 * drum + 0.9f + sd * 1.7f);
                if (b.act != FoodRole::Receiver)
                {
                    // Trinken und Putzen dauern lange: Takt und Lage wandern, damit sich nichts sichtbar wiederholt
                    const float busy = math::saturate(0.6f + AntLife::Drift(time * 0.5f, fk + 2u));
                    yaw += 0.15f * AntLife::Drift(time * 1.1f, fk + 3u);
                    fPitch = -0.7f + 0.35f * busy * math::sin(ph2 * drum + 0.9f + sd * 1.7f) + 0.2f * AntLife::Drift(time * 0.9f, fk + 4u);
                }
            }
            else if ((g.mode == GaitMode::Meet || g.tap != 0 || b.meetT > 0.0f) && b.contactDist < 0.36f * s)
            {
                // Die Spitze trillert auf dem Kopf der anderen, erst reicht der Schaft hin, dann die Geißel (zwei Glieder mit Knick)
                const float sl = RigLayout::Scape * s, fl = RigLayout::Funiculus * s;
                float3 goal = b.contact + hSide * (sideSign * (0.022f + 0.014f * math::sin(ph2 * 1.8f + sd)) * s) + hUp * ((0.030f + 0.018f * math::sin(ph2 * 2.6f + sd * 1.5f)) * s);
                float3 to = goal - baseP;
                goal -= math::normalizesafe(to) * 0.035f * s; // auf der Haut, nicht in der Kopfmitte
                to = goal - baseP;
                const float want = math::length(to), len = math::clamp(want, math::abs(fl - sl) + 1e-3f, (sl + fl) * 0.995f);
                const float3 line = math::normalizesafe(to, headFwd);
                const float ca = math::clamp((sl * sl + len * len - fl * fl) / (2.0f * sl * len), -1.0f, 1.0f);
                float3 bend = hUp + hSide * (sideSign * 0.6f);
                bend = math::normalizesafe(bend - line * math::dot(bend, line), hUp);
                const float3 dS = line * ca + bend * math::sqrt(1.0f - ca * ca);
                const float3 dF = math::normalizesafe(line * len - dS * sl, line);
                auto angles = [&](float3 d, float& y, float& p) { y = math::atan2(math::dot(d, hSide) * sideSign, math::dot(d, headFwd)); p = math::asin(math::clamp(math::dot(d, hUp), -1.0f, 1.0f)); };
                angles(dS, yaw, pitch);
                angles(dF, fYaw, fPitch);
            }
            else if (grooming && (sideSign > 0.0f) == (g.groomSide > 0))
            {
                // dieser Fühler wird geputzt: nach unten zum Vorderbein gezogen
                yaw = 0.25f; pitch = -0.2f; fYaw = 0.0f; fPitch = -1.0f + 0.12f * AntLife::Drift(time * 2.0f, fk);
            }
            else
            {
                // Ruhe: ab und zu tasten, dazwischen fast still. Schlafende legen die Fühler an, sie zucken nur selten.
                const float busy = awake * vigor * (0.25f + 0.75f * urge * urge);
                yaw += 0.10f * busy * math::sin(ph2 * 0.3f + sd * 2.1f) + 0.35f * busy * AntLife::Drift(time * 0.7f, fk) + 0.03f * awake * nYaw;
                pitch += -0.15f + 0.22f * busy * AntLife::Drift(time * 0.6f, fk + 1u);
                fYaw += 0.15f * busy * AntLife::Drift(time * 0.9f, fk + 2u);
                fPitch += -0.20f + 0.25f * busy * AntLife::Drift(time * 0.8f, fk + 4u) + 0.02f * awake * nPitch;
                yaw += ownYaw; pitch += ownPitch; fPitch += ownBend;
                const float fold = 1.0f - b.awake;
                yaw = math::lerp(yaw, 0.95f, fold); pitch = math::lerp(pitch, -0.1f, fold); fYaw = math::lerp(fYaw, 0.45f, fold);
                fPitch = math::lerp(fPitch, -0.75f, fold) + 0.35f * fold * math::saturate(6.0f * AntLife::Drift(time * 0.25f, fk + 5u) - 5.0f);
            }

            // Den Zielwinkeln weich nachlaufen (kritisch gedämpfte Feder): Wechsel der Haltung ohne Sprung
            const float4 want(math::clamp(yaw, -0.7f, 1.9f), math::clamp(pitch, -0.9f, 1.2f), fYaw, fPitch);
            if (F.init == 0) { F.ang = want; F.vel = float4::zero(); F.init = 1; }
            const float w = g.tap != 0 ? 45.0f : 28.0f, ex = math::exp(-w * dt);
            const float4 off = F.ang - want, tmp = (F.vel + off * w) * dt;
            F.vel = (F.vel - tmp * w) * ex;
            F.ang = want + (off + tmp) * ex;
            yaw = F.ang.x; pitch = F.ang.y; fYaw = F.ang.z; fPitch = F.ang.w;

            float3 dirS = Dir(headFwd, hSide * sideSign, hUp, yaw, pitch);
            float3 elbow = baseP + dirS * RigLayout::Scape * s;
            // Geißel relativ zur Körperachse, nach außen gedreht
            float3 dirF = Dir(headFwd, hSide * sideSign, hUp, fYaw, fPitch);
            float3 tip = elbow + dirF * RigLayout::Funiculus * s;
            // Spitze nicht in den Boden stecken; ist sie nah an einer Fläche, liegt sie auf (Tasten, Kontakt)
            float3 nTip;
            float dTip = field.Distance(tip, nTip);
            float3 touch = float3::zero();
            if (dTip < 0.01f) touch = nTip * (0.01f - dTip);
            else if (dTip < 0.05f * s && !grooming) touch = -nTip * (dTip - 0.01f) * math::saturate((0.05f * s - dTip) / (0.025f * s));
            // Fühler betasten Brut von außen: Spitze und Mitte der Geißel bleiben auf der Haut
            if (ball.count > 0)
            {
                touch += ball.Off(tip + touch);
                touch += ball.Off(math::lerp(elbow, tip + touch, 0.5f));
            }
            F.touch = fresh ? touch : math::lerp(F.touch, touch, 1.0f - math::exp(-25.0f * dt));
            tip += F.touch;
            feelers[i * 2 + sd] = F;
            int ab = jb + RigLayout::Legs * 3 + sd * 3;
            joints[ab + 0] = baseP;
            joints[ab + 1] = elbow;
            joints[ab + 2] = tip;
        }
    }

    float3 RigJob::Near::Off(float3 p) const
    {
        const float3 p0 = p;
        for (int pass = 0; pass < 2; pass++)
            for (int k = 0; k < count; k++)
            {
                const float3 d = p - ball[k].xyz();
                const float l2 = math::lengthsq(d), r = ball[k].w;
                if (l2 >= r * r) continue;
                const float l = math::sqrt(l2);
                p += (l > 1e-5f ? d / l : float3(0, 1, 0)) * (r - l);
            }
        return p - p0;
    }

    void RigJob::Gather(float3 at, float reach, Near& out) const
    {
        if (!brood.IsCreated() || !gridStart.IsCreated() || gridMask == 0) return;
        const float C = PartHashJob::CellSize;
        const int3 lo = int3(math::floor((at - reach) / C)), hi = int3(math::floor((at + reach) / C));
        for (int z = lo.z; z <= hi.z; z++)
        for (int y = lo.y; y <= hi.y; y++)
        for (int x = lo.x; x <= hi.x; x++)
        {
            const int3 c(x, y, z);
            const int key = BodyHash::Key(c, gridMask);
            for (int it = gridStart[key], end = gridStart[key + 1]; it < end; it++)
            {
                const int id = gridItems[it] - firstBrood;
                if (id < 0 || out.count >= Near::Max) continue;
                const float4 q = brood[id];
                if (q.w <= 0.0f || math::distancesq(q.xyz(), at) > (reach + q.w) * (reach + q.w)) continue;
                if (math::any(int3(math::floor(q.xyz() / C)) != c)) continue; // andere Zelle mit gleichem Schlüssel
                out.ball[out.count++] = q;
            }
        }
    }

    void RigJob::InvalidateLegs(int i)
    {
        for (int k = 0; k < RigLayout::Legs; k++)
        {
            int li = i * RigLayout::Legs + k;
            LegState L = legs[li];
            L.init = 0;
            legs[li] = L;
        }
        for (int sd = 0; sd < 2; sd++) feelers[i * 2 + sd].init = 0;
    }

    float RigJob::Hash01(int i)
    {
        uint h = (uint)i * 2654435761u;
        h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        return (h & 0xFFFFFF) / 16777216.0f;
    }

    float3 RigJob::Dir(float3 fwd, float3 outward, float3 up, float yaw, float pitch)
    {
        float3 h = fwd * math::cos(yaw) + outward * math::sin(yaw);
        return math::normalizesafe(h * math::cos(pitch) + up * math::sin(pitch), fwd);
    }

    float3 RigJob::Ground(float3 p, float3 up, float s)
    {
        // Das Abstandsfeld ist nur nah an der Fläche genau und reicht 2,4 Zellen weit. Ein einziger Schritt ließ jeden dritten
        // Fuß im Nest in der Luft enden, darum schrittweise bis zur Fläche; ohne Fläche in Sicht nach unten weitertasten.
        const float cell = field.grid.cell;
        float3 n;
        for (int step = 0; step < 6; step++)
        {
            const float d = field.Distance(p, n);
            if (d >= 2.4f * cell) { p -= up * (1.2f * cell); continue; }
            p -= n * d;
            if (math::abs(d) < 0.004f) break;
        }
        return p;
    }

    /// Trittstelle für ein Bein: auf der Fläche, in Reichweite und auf der eigenen Körperseite.
    float3 RigJob::Foothold(float3 rest, float3 hip, float3 up, float3 outward, float reach, float s)
    {
        float3 best = rest;
        float worst = 1e9f;
        for (int k = 0; k < 4; k++)
        {
            // Findet sich außen nichts Brauchbares (Loch, enge Wand), näher an der Hüfte suchen
            const float3 p = Ground(math::lerp(rest, hip, 0.25f * (float)k), up, s);
            float3 n;
            const float air = math::abs(field.Distance(p, n)), beyond = math::max(0.0f, math::distance(p, hip) - reach);
            const float cross = math::max(0.0f, 0.015f * s - math::dot(p - hip, outward));
            const float miss = air + beyond + cross;
            if (miss < worst - 0.005f) { worst = miss; best = p; }
            if (miss < 0.01f) break;
        }
        return best;
    }

    float3 RigJob::Knee(float3 hip, float3 foot, float a, float b, float3 pole, float3& footOut)
    {
        float3 d = foot - hip;
        float len = math::length(d);
        float maxL = (a + b) * 0.999f, minL = math::abs(a - b) + 1e-4f;
        float3 e = len > 1e-6f ? d / len : float3(0, -1, 0);
        float l = math::clamp(len, minL, maxL);
        footOut = hip + e * l;
        float x = (a * a - b * b + l * l) / (2.0f * l);
        float h = math::sqrt(math::max(0.0f, a * a - x * x));
        float3 toPole = pole - hip;
        float3 u = math::normalizesafe(toPole - e * math::dot(toPole, e), float3(0, 1, 0));
        return hip + e * x + u * h;
    }

    void AntRigSystem::Ensure(int antCount)
    {
        if (Legs.IsCreated() && Legs.Length() == antCount * RigLayout::Legs) return;
        Dispose();
        Legs = NativeArray<LegState>(antCount * RigLayout::Legs);
        Feelers = NativeArray<FeelerState>(antCount * 2);
        Joints = NativeArray<float3>(antCount * RigLayout::JointsPerAnt);
        Detail = NativeArray<byte>(antCount);
    }

    void AntRigSystem::Schedule(AntMotion* motion, AntSystem* colony, SoilSystem* soil)
    {
        Ensure(colony->Ants.Length());
        RigJob job;
        job.m = MotionParams::From(motion->Settings);
        job.time = motion->BodyTime();
        job.duty = Duty;
        job.dt = motion->LastDt;
        job.field.grid = soil->Grid;
        job.field.cells = soil->Cells;
        job.field.sdf = motion->UseSdf ? &motion->Sdf : nullptr;
        job.ants = colony->Ants;
        job.gait = motion->Gait;
        job.bodies = motion->Bodies;
        job.detail = Detail;
        job.legs = Legs;
        job.feelers = Feelers;
        job.joints = Joints;
        if (motion->partStart.IsCreated() && motion->Settings->collideIterations > 0)
        {
            job.brood = motion->broodSphere;
            job.gridStart = motion->partStart;
            job.gridItems = motion->partItems;
            job.gridMask = motion->partMask;
            job.firstBrood = motion->Bodies.Length() * 3;
        }
        ScheduleParallel(job, colony->Ants.Length(), 16, "RigJob");
    }

    void AntRigSystem::Dispose()
    {
        if (Legs.IsCreated()) Legs.Dispose();
        if (Feelers.IsCreated()) Feelers.Dispose();
        if (Joints.IsCreated()) Joints.Dispose();
        if (Detail.IsCreated()) Detail.Dispose();
    }
}
