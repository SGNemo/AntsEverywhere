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
            float ph = math::frac(b.gaitPhase + math::lerp(waveOff, tripodOff, tripodW) + (Hash01(i * 6 + k) - 0.5f) * 0.1f);
            float swingShare = 1.0f - math::lerp(0.8f, duty, tripodW);
            bool inSwing = ph < swingShare;
            float sw = inSwing ? ph / swingShare : 0.0f;

            // Zielpunkt: Ruhelage plus halber Schritt nach vorne, auf die nächste Oberfläche gesetzt
            float reach = stride * duty * 0.5f;
            float3 restW = b.thorax + side * restL.x + fwd * (restL.z + reach) - up * AntShape::Ride * s;
            float3 tgt = Ground(restW, up, s);

            if (L.init == 0)
            {
                float3 r0 = Ground(b.thorax + side * restL.x + fwd * restL.z - up * AntShape::Ride * s, up, s);
                L.foot = L.planted = L.target = r0;
                L.swing = 0;
                L.init = 1;
            }

            bool groomLeg = grooming && RigLayout::Pair(k) == 0 && RigLayout::Side(k) == g.groomSide;
            float maxR = (seg.x + seg.y) * 0.95f;
            if (groomLeg)
            {
                // Vorderbein zieht den Fühler durch die Putzscharte: Fuß kreist vor dem Kopf
                float c = math::sin(time * 9.0f + i);
                L.foot = b.head + headFwd * (0.03f + 0.02f * c) * s + side * (g.groomSide * 0.025f) * s - upB * 0.01f * s;
                L.swing = 2;
                L.t = 0.0f;
                L.planted = L.foot;
                L.target = tgt;
            }
            else if (L.swing == 2)
            {
                // Nachsetz-Schritt (nach dem Putzen, beim Drehen auf der Stelle, wenn der Körper geschoben wurde)
                L.t += dt / 0.08f;
                L.target = tgt;
                float e = math::saturate(L.t);
                L.foot = math::lerp(L.planted, L.target, e * e * (3.0f - 2.0f * e)) + up * RigLayout::LegLift * s * math::sin(math::PI_F * e);
                if (L.t >= 1.0f) { L.swing = 0; L.planted = L.foot = L.target; }
            }
            else if (L.swing == 1 && !moving)
            {
                // angehalten mitten im Schritt: Fuß in ~80 ms fertig aufsetzen statt in der Luft zu bleiben
                L.swing = 2;
                L.t = 0.0f;
                L.planted = L.foot;
            }
            else if (inSwing && !still && moving)
            {
                if (L.swing == 0) { L.swing = 1; L.planted = L.foot; } // abheben
                L.target = tgt;
                float lift = RigLayout::LegLift * s * math::sin(math::PI_F * sw);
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
                }
                // Fuß zu weit weg (Körper geschoben, gedreht, Untergrund weggebrochen): schnell nachsetzen,
                // höchstens ein Bein je Dreifuß-Gruppe gleichzeitig
                bool groupFree = RigLayout::Tripod(k) == 0 ? forcedA == 0 : forcedB == 0;
                bool tooFar = math::distance(hip, L.foot) > maxR || math::distance(L.foot, tgt) > math::max(stride * 0.6f + stride * duty * 0.5f, 0.1f * s);
                if (tooFar && (groupFree || math::distance(hip, L.foot) > maxR))
                {
                    L.swing = 2;
                    L.t = 0.0f;
                    L.planted = L.foot;
                    if (RigLayout::Tripod(k) == 0) forcedA++; else forcedB++;
                }
            }
            legs[li] = L;

            // Zwei-Gelenk: Knie zeigt nach oben und außen
            float3 pole = hip + up * 0.1f * s + side * (float)RigLayout::Side(k) * 0.05f * s;
            float3 footReach;
            float3 knee = Knee(hip, L.foot, seg.x, seg.y, pole, footReach);
            joints[jb + k * 3 + 0] = hip;
            joints[jb + k * 3 + 1] = knee;
            joints[jb + k * 3 + 2] = footReach;
        }

        // ---------------- Fühler ----------------
        bool walking = g.mode == GaitMode::Walk && g.speed > 0.01f;
        bool carry = a.state == AntState::Carry || a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry;
        float4 nz = b.antennaNoise;
        float ph2 = b.antennaPhase * 6.2832f;
        for (int sd = 0; sd < 2; sd++)
        {
            float sideSign = sd == 0 ? -1.0f : 1.0f;
            float3 hSide = math::normalizesafe(math::cross(up, headFwd), side);
            float3 hUp = math::cross(headFwd, hSide);
            float3 baseP = b.head + headFwd * 0.03f * s + hSide * sideSign * 0.013f * s + hUp * 0.016f * s;
            // Grundhaltung: Schaft schräg nach vorne-außen-oben, Geißel nach vorne-unten
            float yaw = 0.55f, pitch = 0.45f, fYaw = 0.15f, fPitch = -0.8f;
            float nYaw = sd == 0 ? nz.x : nz.y, nPitch = sd == 0 ? nz.z : nz.w;
            if (walking)
            {
                // abwechselnd links/rechts schwingen plus Zufall; auf der Spur eng und tief, beim Erkunden weit (±60°)
                bool trail = g.onTrail != 0 || carry;
                float ampY = trail ? 0.2f : 0.55f;
                float sweep = math::sin(ph2 + sd * math::PI_F);
                yaw += ampY * (0.6f * sweep + 0.6f * nYaw);
                fYaw += 0.15f * sweep;
                fPitch += (trail ? -0.3f : -0.1f) - 0.2f * math::max(0.0f, math::sin(2.0f * ph2 + sd * 1.3f)) + 0.1f * nPitch;
                if (carry) { pitch += 0.25f; fPitch += 0.3f; } // mit Last: Fühler höher
            }
            else if (g.mode == GaitMode::Stop && b.hungry != 0 && b.contactDist < 0.4f)
            {
                // Hungrige bettelt: Fühler trommeln schnell auf die nächste Nestgenossin
                float3 toC = b.contact - baseP;
                float cy = math::atan2(math::dot(toC, hSide), math::dot(toC, headFwd));
                yaw = sideSign * cy + 0.3f + 0.15f * math::sin(ph2 * 4.0f + sd * 2.2f);
                pitch = 0.3f;
                fYaw = -0.2f;
                fPitch = -0.6f + 0.35f * math::sin(ph2 * 5.0f + sd * 1.7f);
            }
            else if (g.mode == GaitMode::Stop)
            {
                // Tasten: weite, unabhängige Bewegungen, schnell
                float n1 = 0.5f * math::sin(ph2 * (1.0f + 0.3f * sd) + sd * 2.0f) + 0.8f * nYaw;
                float n2 = 0.5f * math::sin(ph2 * 1.7f + sd) + 0.7f * nPitch;
                yaw += 0.55f * n1;
                pitch += 0.15f * n2;
                fPitch += -0.35f * (0.5f + 0.5f * n2);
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
                float hz = b.act == FoodRole::Receiver ? 4.0f : 1.2f;
                yaw = sideSign * cy + 0.35f + 0.12f * math::sin(ph2 * hz + sd * 2.2f);
                pitch = 0.25f + 0.5f * cp;
                fYaw = -0.25f;
                fPitch = -0.7f + 0.35f * math::sin(ph2 * hz * 1.3f + sd * 1.7f);
            }
            else if ((g.mode == GaitMode::Meet || b.meetT > 0.0f) && b.contactDist < 0.6f)
            {
                // zur anderen Ameise zeigen und schnell betrillern
                float3 toC = b.contact - baseP;
                float cy = math::atan2(math::dot(toC, hSide), math::dot(toC, headFwd));
                yaw = sideSign * cy + 0.15f * math::sin(ph2 * 2.0f + sd);
                fYaw = 0.05f;
                fPitch = -0.3f + 0.25f * math::sin(ph2 * 3.0f + sd * 1.5f);
            }
            else if (grooming && (sideSign > 0.0f) == (g.groomSide > 0))
            {
                // dieser Fühler wird geputzt: nach unten zum Vorderbein gezogen
                yaw = 0.25f; pitch = -0.2f; fYaw = 0.0f; fPitch = -1.1f + 0.15f * math::sin(time * 9.0f + i);
            }
            else
            {
                // Ruhe: kleine, langsame Bewegungen
                yaw += 0.08f * math::sin(ph2 * 0.3f + sd * 2.1f) + 0.06f * nYaw;
                pitch -= 0.15f;
                fPitch += -0.35f + 0.04f * nPitch;
            }

            float3 dirS = Dir(headFwd, hSide * sideSign, hUp, yaw, pitch);
            float3 elbow = baseP + dirS * RigLayout::Scape * s;
            // Geißel relativ zur Körperachse, nach außen gedreht
            float3 dirF = Dir(headFwd, hSide * sideSign, hUp, fYaw, fPitch);
            float3 tip = elbow + dirF * RigLayout::Funiculus * s;
            // Spitze nicht in den Boden stecken; ist sie nah an einer Fläche, liegt sie auf (Tasten, Kontakt)
            float3 nTip;
            float dTip = field.Distance(tip, nTip);
            if (dTip < 0.01f) tip += nTip * (0.01f - dTip);
            else if (dTip < 0.04f * s && !grooming) tip -= nTip * (dTip - 0.008f);
            int ab = jb + RigLayout::Legs * 3 + sd * 3;
            joints[ab + 0] = baseP;
            joints[ab + 1] = elbow;
            joints[ab + 2] = tip;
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
        float3 n;
        float d = field.Distance(p, n);
        if (d >= 2.4f * field.grid.cell) return p - up * 0.01f * s;
        return p - n * d;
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
        job.joints = Joints;
        ScheduleParallel(job, colony->Ants.Length(), 16, "RigJob");
    }

    void AntRigSystem::Dispose()
    {
        if (Legs.IsCreated()) Legs.Dispose();
        if (Joints.IsCreated()) Joints.Dispose();
        if (Detail.IsCreated()) Detail.Dispose();
    }
}
