using System;
using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Beine und Fühler einer Ameise als Gelenkpunkte (ohne UnityEngine, damit das Test-Werkzeug sie auch zeichnen kann).
    ///
    /// Beine: Dreifuß-Gang wie bei echten Ameisen. Gruppe A (links vorne, rechts Mitte, links hinten) und Gruppe B
    /// (rechts vorne, links Mitte, rechts hinten) setzen abwechselnd auf. Ein Fuß bleibt während der Stützphase fest an
    /// seiner Stelle am Boden stehen (kein Rutschen), in der Schwungphase wird er angehoben und vor dem Körper wieder auf
    /// die nächste Oberfläche gesetzt (Boden, Wand oder Decke). Hüfte → Knie → Fuß per Zwei-Gelenk-Rechnung.
    ///
    /// Fühler: gekniet (Schaft + Geißel). Beim Laufen schwingen sie abwechselnd und tippen auf den Boden, beim Stopp
    /// tasten sie weiter und schneller, bei einer Begegnung zeigen sie zur anderen Ameise, beim Putzen wird ein Fühler
    /// mit dem Vorderbein heruntergezogen.
    /// </summary>
    public static class RigLayout
    {
        public const int Legs = 6;
        public const int JointsPerAnt = Legs * 3 + 2 * 3; // je Bein Hüfte, Knie, Fuß; je Fühler Ansatz, Knick, Spitze

        // Bein k: 0 = links vorne, 1 = links Mitte, 2 = links hinten, 3 = rechts vorne, 4 = rechts Mitte, 5 = rechts hinten
        public static int Side(int k) => k < 3 ? -1 : 1;
        public static int Pair(int k) => k % 3;
        /// <summary>Dreifuß-Gruppe: A = 0 (L1, R2, L3), B = 1 (R1, L2, R3).</summary>
        public static int Tripod(int k) => (k == 0 || k == 2 || k == 4) ? 0 : 1;

        /// <summary>Hüfte relativ zur Brust (x = Seite, y = oben, z = vorne), cm bei Größe 1.</summary>
        public static float3 Hip(int k)
        {
            float z = Pair(k) == 0 ? 0.035f : Pair(k) == 1 ? 0.0f : -0.03f;
            return new float3(Side(k) * 0.02f, -0.012f, z);
        }

        /// <summary>Ruhelage des Fußes relativ zur Brust auf Bodenhöhe (y wird auf den Untergrund gesetzt).</summary>
        public static float3 Foot(int k)
        {
            switch (Pair(k))
            {
                case 0: return new float3(Side(k) * 0.10f, 0f, 0.10f);
                case 1: return new float3(Side(k) * 0.14f, 0f, 0.0f);
                default: return new float3(Side(k) * 0.12f, 0f, -0.12f);
            }
        }

        /// <summary>Länge Oberschenkel (Femur) und Unterschenkel + Fuß (Tibia + Tarsus).</summary>
        public static float2 Segments(int k)
        {
            switch (Pair(k))
            {
                case 0: return new float2(0.10f, 0.13f);
                case 1: return new float2(0.11f, 0.14f);
                default: return new float2(0.13f, 0.17f);
            }
        }

        public const float Scape = 0.09f, Funiculus = 0.115f;
        public const float LegLift = 0.03f;
    }

    /// <summary>Zustand eines Beins (bleibt zwischen Frames erhalten).</summary>
    public struct LegState
    {
        public float3 foot;     // wo der Fuß jetzt ist
        public float3 planted;  // Standpunkt (Stützphase) bzw. Startpunkt des Schwungs
        public float3 target;   // Ziel des Schwungs
        public byte swing;      // 1 = in der Luft (Gang), 2 = schneller Nachsetz-Schritt
        public byte init;
        public float t;         // Fortschritt des Nachsetz-Schritts 0..1
    }

    [BurstCompile]
    public struct RigJob : IJobParallelFor
    {
        public MotionParams m;
        public float time;
        public float duty;      // Anteil der Stützphase (0,5–0,7)
        public float dt;        // Sekunden seit dem letzten Frame
        public SoilField field;
        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<AntGait> gait;
        [ReadOnly] public NativeArray<AntBody> bodies;
        /// <summary>1 = diese Ameise bekommt Beine und Fühler (nah an der Kamera), 0 = überspringen.</summary>
        [ReadOnly] public NativeArray<byte> detail;
        [NativeDisableParallelForRestriction] public NativeArray<LegState> legs;   // 6 je Ameise
        [NativeDisableParallelForRestriction] public NativeArray<float3> joints;   // JointsPerAnt je Ameise

        public void Execute(int i)
        {
            if (detail[i] == 0) { InvalidateLegs(i); return; }
            AntBody b = bodies[i];
            if (b.init == 0) { InvalidateLegs(i); return; }
            Ant a = ants[i];
            AntGait g = gait[i];
            float s = b.scale > 0f ? b.scale : 1f;

            float3 up = b.up;
            // Körperachse für Hüften und Füße: Brust–Hinterleib (Kopfschwenken bewegt die Beine nicht)
            float3 fwd = math.normalizesafe(b.thorax - b.gaster, new float3(0, 0, 1));
            fwd = math.normalizesafe(fwd - up * math.dot(fwd, up) * 0.5f, fwd); // Körper darf etwas geneigt sein
            float3 headFwd = math.normalizesafe(b.head - b.thorax, fwd);
            float3 side = math.normalizesafe(math.cross(up, fwd), new float3(1, 0, 0));
            float3 upB = math.cross(fwd, side); // senkrecht zur Körperachse
            int jb = i * RigLayout.JointsPerAnt;

            float stride = MotionParams.Stride(m, b.speed, s);
            bool grooming = g.mode == GaitMode.Groom;
            bool still = g.mode == GaitMode.Still;
            bool moving = b.speed > 0.03f * s;
            // Dreifuß ab ~0,5 Körperlängen/s, darunter Wellengang; Königin immer Wellengang (Zollikofer 1994)
            float tripodW = a.state == AntState.Queen ? 0f : math.saturate((b.speed - 0.15f * s) / (0.2f * s));
            // Wie viele Beine je Dreifuß-Gruppe setzen gerade schnell nach? (höchstens eins je Gruppe)
            int forcedA = 0, forcedB = 0;
            for (int k2 = 0; k2 < RigLayout.Legs; k2++)
                if (legs[i * RigLayout.Legs + k2].swing == 2) { if (RigLayout.Tripod(k2) == 0) forcedA++; else forcedB++; }

            // ---------------- Beine ----------------
            for (int k = 0; k < RigLayout.Legs; k++)
            {
                int li = i * RigLayout.Legs + k;
                LegState L = legs[li];
                float3 hipL = RigLayout.Hip(k) * s;
                float3 hip = b.thorax + side * hipL.x + upB * hipL.y + fwd * hipL.z;
                float2 seg = RigLayout.Segments(k) * s;
                float3 restL = RigLayout.Foot(k) * s;

                // Phase dieses Beins. Schnell: Dreifuß (Gruppe B um eine halbe Periode versetzt).
                // Sehr langsam, beim Anlaufen und bei der Königin: Wellengang von hinten nach vorne (L3 → L2 → L1).
                float tripodOff = RigLayout.Tripod(k) == 0 ? 0f : 0.5f;
                float waveOff = (RigLayout.Pair(k) == 2 ? 0f : RigLayout.Pair(k) == 1 ? 1f / 3f : 2f / 3f) + (RigLayout.Side(k) > 0 ? 0.5f : 0f);
                float ph = math.frac(b.gaitPhase + math.lerp(waveOff, tripodOff, tripodW) + (Hash01(i * 6 + k) - 0.5f) * 0.1f);
                float swingShare = 1f - math.lerp(0.8f, duty, tripodW);
                bool inSwing = ph < swingShare;
                float sw = inSwing ? ph / swingShare : 0f;

                // Zielpunkt: Ruhelage plus halber Schritt nach vorne, auf die nächste Oberfläche gesetzt
                float reach = stride * duty * 0.5f;
                float3 restW = b.thorax + side * restL.x + fwd * (restL.z + reach) - up * AntShape.Ride * s;
                float3 tgt = Ground(restW, up, s);

                if (L.init == 0)
                {
                    float3 r0 = Ground(b.thorax + side * restL.x + fwd * restL.z - up * AntShape.Ride * s, up, s);
                    L.foot = L.planted = L.target = r0;
                    L.swing = 0;
                    L.init = 1;
                }

                bool groomLeg = grooming && RigLayout.Pair(k) == 0 && RigLayout.Side(k) == g.groomSide;
                float maxR = (seg.x + seg.y) * 0.95f;
                if (groomLeg)
                {
                    // Vorderbein zieht den Fühler durch die Putzscharte: Fuß kreist vor dem Kopf
                    float c = math.sin(time * 9f + i);
                    L.foot = b.head + headFwd * (0.03f + 0.02f * c) * s + side * (g.groomSide * 0.025f) * s - upB * 0.01f * s;
                    L.swing = 2;
                    L.t = 0f;
                    L.planted = L.foot;
                    L.target = tgt;
                }
                else if (L.swing == 2)
                {
                    // Nachsetz-Schritt (nach dem Putzen, beim Drehen auf der Stelle, wenn der Körper geschoben wurde)
                    L.t += dt / 0.08f;
                    L.target = tgt;
                    float e = math.saturate(L.t);
                    L.foot = math.lerp(L.planted, L.target, e * e * (3f - 2f * e)) + up * RigLayout.LegLift * s * math.sin(math.PI * e);
                    if (L.t >= 1f) { L.swing = 0; L.planted = L.foot = L.target; }
                }
                else if (L.swing == 1 && !moving)
                {
                    // angehalten mitten im Schritt: Fuß in ~80 ms fertig aufsetzen statt in der Luft zu bleiben
                    L.swing = 2;
                    L.t = 0f;
                    L.planted = L.foot;
                }
                else if (inSwing && !still && moving)
                {
                    if (L.swing == 0) { L.swing = 1; L.planted = L.foot; } // abheben
                    L.target = tgt;
                    float lift = RigLayout.LegLift * s * math.sin(math.PI * sw);
                    float e = sw * sw * (3f - 2f * sw); // weich
                    L.foot = math.lerp(L.planted, L.target, e) + up * lift;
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
                    bool groupFree = RigLayout.Tripod(k) == 0 ? forcedA == 0 : forcedB == 0;
                    bool tooFar = math.distance(hip, L.foot) > maxR || math.distance(L.foot, tgt) > math.max(stride * 0.6f + stride * duty * 0.5f, 0.1f * s);
                    if (tooFar && (groupFree || math.distance(hip, L.foot) > maxR))
                    {
                        L.swing = 2;
                        L.t = 0f;
                        L.planted = L.foot;
                        if (RigLayout.Tripod(k) == 0) forcedA++; else forcedB++;
                    }
                }
                legs[li] = L;

                // Zwei-Gelenk: Knie zeigt nach oben und außen
                float3 pole = hip + up * 0.1f * s + side * RigLayout.Side(k) * 0.05f * s;
                float3 knee = Knee(hip, L.foot, seg.x, seg.y, pole, out float3 footReach);
                joints[jb + k * 3 + 0] = hip;
                joints[jb + k * 3 + 1] = knee;
                joints[jb + k * 3 + 2] = footReach;
            }

            // ---------------- Fühler ----------------
            bool walking = g.mode == GaitMode.Walk && g.speed > 0.01f;
            bool carry = a.state == AntState.Carry || a.state == AntState.BroodCarry;
            float4 nz = b.antennaNoise;
            float ph2 = b.antennaPhase * 6.2832f;
            for (int sd = 0; sd < 2; sd++)
            {
                float sideSign = sd == 0 ? -1f : 1f;
                float3 hSide = math.normalizesafe(math.cross(up, headFwd), side);
                float3 hUp = math.cross(headFwd, hSide);
                float3 baseP = b.head + headFwd * 0.03f * s + hSide * sideSign * 0.013f * s + hUp * 0.016f * s;
                // Grundhaltung: Schaft schräg nach vorne-außen-oben, Geißel nach vorne-unten
                float yaw = 0.55f, pitch = 0.45f, fYaw = 0.15f, fPitch = -0.8f;
                float nYaw = sd == 0 ? nz.x : nz.y, nPitch = sd == 0 ? nz.z : nz.w;
                if (walking)
                {
                    // abwechselnd links/rechts schwingen plus Zufall; auf der Spur eng und tief (Spitze tippt 1–1,5 mm
                    // vor dem Kopf auf den Boden), beim Erkunden weit (±60°)
                    bool trail = g.onTrail != 0 || carry;
                    float ampY = trail ? 0.2f : 0.55f;
                    float sweep = math.sin(ph2 + sd * math.PI);
                    yaw += ampY * (0.6f * sweep + 0.6f * nYaw);
                    fYaw += 0.15f * sweep;
                    fPitch += (trail ? -0.3f : -0.1f) - 0.2f * math.max(0f, math.sin(2f * ph2 + sd * 1.3f)) + 0.1f * nPitch;
                    if (carry) { pitch += 0.25f; fPitch += 0.3f; } // mit Last: Fühler höher
                }
                else if (g.mode == GaitMode.Stop && b.hungry != 0 && b.contactDist < 0.4f)
                {
                    // Hungrige bettelt: Fühler trommeln schnell auf die nächste Nestgenossin
                    float3 toC = b.contact - baseP;
                    float cy = math.atan2(math.dot(toC, hSide), math.dot(toC, headFwd));
                    yaw = sideSign * cy + 0.3f + 0.15f * math.sin(ph2 * 4f + sd * 2.2f);
                    pitch = 0.3f;
                    fYaw = -0.2f;
                    fPitch = -0.6f + 0.35f * math.sin(ph2 * 5f + sd * 1.7f);
                }
                else if (g.mode == GaitMode.Stop)
                {
                    // Tasten: weite, unabhängige Bewegungen, schnell
                    float n1 = 0.5f * math.sin(ph2 * (1f + 0.3f * sd) + sd * 2f) + 0.8f * nYaw;
                    float n2 = 0.5f * math.sin(ph2 * 1.7f + sd) + 0.7f * nPitch;
                    yaw += 0.55f * n1;
                    pitch += 0.15f * n2;
                    fPitch += -0.35f * (0.5f + 0.5f * n2);
                }
                else if (b.act == FoodRole.Donor)
                {
                    // Geberin: Mandibeln weit offen, Fühler nach hinten-oben angelegt (Hölldobler & Wilson 1990)
                    yaw = 1.15f + 0.05f * nYaw; pitch = 0.95f; fYaw = 0.5f; fPitch = -0.15f + 0.05f * math.sin(ph2 * 0.5f + sd);
                }
                else if (b.act == FoodRole.Receiver || b.act == FoodRole.Groomer || b.act == FoodRole.Drink || b.act == FoodRole.FeedLarva)
                {
                    // Bettlerin trommelt schnell mit den Fühlern auf Kopf und Mundwerkzeuge der Geberin; beim Trinken,
                    // Larvenfüttern und Putzen tasten die Fühler langsamer am Ziel
                    float3 toC = b.contact - baseP;
                    float cy = math.atan2(math.dot(toC, hSide), math.dot(toC, headFwd));
                    float cp = math.atan2(math.dot(toC, hUp), math.length(toC - hUp * math.dot(toC, hUp)));
                    float hz = b.act == FoodRole.Receiver ? 4f : 1.2f;
                    yaw = sideSign * cy + 0.35f + 0.12f * math.sin(ph2 * hz + sd * 2.2f);
                    pitch = 0.25f + 0.5f * cp;
                    fYaw = -0.25f;
                    fPitch = -0.7f + 0.35f * math.sin(ph2 * hz * 1.3f + sd * 1.7f);
                }
                else if ((g.mode == GaitMode.Meet || b.meetT > 0f) && b.contactDist < 0.6f)
                {
                    // zur anderen Ameise zeigen und schnell betrillern
                    float3 toC = b.contact - baseP;
                    float cy = math.atan2(math.dot(toC, hSide), math.dot(toC, headFwd));
                    yaw = sideSign * cy + 0.15f * math.sin(ph2 * 2f + sd);
                    fYaw = 0.05f;
                    fPitch = -0.3f + 0.25f * math.sin(ph2 * 3f + sd * 1.5f);
                }
                else if (grooming && (sideSign > 0f) == (g.groomSide > 0))
                {
                    // dieser Fühler wird geputzt: nach unten zum Vorderbein gezogen
                    yaw = 0.25f; pitch = -0.2f; fYaw = 0f; fPitch = -1.1f + 0.15f * math.sin(time * 9f + i);
                }
                else
                {
                    // Ruhe: kleine, langsame Bewegungen
                    yaw += 0.08f * math.sin(ph2 * 0.3f + sd * 2.1f) + 0.06f * nYaw;
                    pitch -= 0.15f;
                    fPitch += -0.35f + 0.04f * nPitch;
                }

                float3 dirS = Dir(headFwd, hSide * sideSign, hUp, yaw, pitch);
                float3 elbow = baseP + dirS * RigLayout.Scape * s;
                // Geißel relativ zur Körperachse, nach außen gedreht
                float3 dirF = Dir(headFwd, hSide * sideSign, hUp, fYaw, fPitch);
                float3 tip = elbow + dirF * RigLayout.Funiculus * s;
                // Spitze nicht in den Boden stecken; ist sie nah an einer Fläche, liegt sie auf (Tasten, Kontakt)
                float dTip = field.Distance(tip, out float3 nTip);
                if (dTip < 0.01f) tip += nTip * (0.01f - dTip);
                else if (dTip < 0.04f * s && !grooming) tip -= nTip * (dTip - 0.008f);
                int ab = jb + RigLayout.Legs * 3 + sd * 3;
                joints[ab + 0] = baseP;
                joints[ab + 1] = elbow;
                joints[ab + 2] = tip;
            }
        }

        void InvalidateLegs(int i)
        {
            for (int k = 0; k < RigLayout.Legs; k++)
            {
                int li = i * RigLayout.Legs + k;
                LegState L = legs[li];
                L.init = 0;
                legs[li] = L;
            }
        }

        static float Hash01(int i)
        {
            uint h = (uint)i * 2654435761u;
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            return (h & 0xFFFFFF) / 16777216f;
        }

        /// <summary>Richtung aus Gier (nach außen) und Nick (nach oben) relativ zur Körperachse.</summary>
        static float3 Dir(float3 fwd, float3 outward, float3 up, float yaw, float pitch)
        {
            float3 h = fwd * math.cos(yaw) + outward * math.sin(yaw);
            return math.normalizesafe(h * math.cos(pitch) + up * math.sin(pitch), fwd);
        }

        /// <summary>Punkt auf die nächste Oberfläche setzen (Boden, Wand, Decke); ohne Untergrund in Reichweite hängt er unter dem Körper.</summary>
        float3 Ground(float3 p, float3 up, float s)
        {
            float d = field.Distance(p, out float3 n);
            if (d >= 2.4f * field.grid.cell) return p - up * 0.01f * s;
            return p - n * d;
        }

        static float3 Knee(float3 hip, float3 foot, float a, float b, float3 pole, out float3 footOut)
        {
            float3 d = foot - hip;
            float len = math.length(d);
            float maxL = (a + b) * 0.999f, minL = math.abs(a - b) + 1e-4f;
            float3 e = len > 1e-6f ? d / len : new float3(0, -1, 0);
            float l = math.clamp(len, minL, maxL);
            footOut = hip + e * l;
            float x = (a * a - b * b + l * l) / (2f * l);
            float h = math.sqrt(math.max(0f, a * a - x * x));
            float3 toPole = pole - hip;
            float3 u = math.normalizesafe(toPole - e * math.dot(toPole, e), new float3(0, 1, 0));
            return hip + e * x + u * h;
        }
    }

    /// <summary>Hält die Zustände der Beine und die Gelenkpunkte aller Ameisen.</summary>
    public sealed class AntRigSystem : IDisposable
    {
        public NativeArray<LegState> Legs;
        public NativeArray<float3> Joints;
        public NativeArray<byte> Detail;
        public float Duty = 0.6f;

        public void Ensure(int antCount)
        {
            if (Legs.IsCreated && Legs.Length == antCount * RigLayout.Legs) return;
            Dispose();
            Legs = new NativeArray<LegState>(antCount * RigLayout.Legs, Allocator.Persistent);
            Joints = new NativeArray<float3>(antCount * RigLayout.JointsPerAnt, Allocator.Persistent);
            Detail = new NativeArray<byte>(antCount, Allocator.Persistent);
        }

        public JobHandle Schedule(AntMotion motion, AntSystem colony, SoilSystem soil, JobHandle h = default)
        {
            Ensure(colony.Ants.Length);
            return new RigJob
            {
                m = MotionParams.From(motion.Settings), time = motion.BodyTime, duty = Duty, dt = motion.LastDt,
                field = new SoilField { grid = soil.Grid, cells = soil.Cells },
                ants = colony.Ants, gait = motion.Gait, bodies = motion.Bodies, detail = Detail,
                legs = Legs, joints = Joints,
            }.Schedule(colony.Ants.Length, 16, h);
        }

        public void Dispose()
        {
            if (Legs.IsCreated) Legs.Dispose();
            if (Joints.IsCreated) Joints.Dispose();
            if (Detail.IsCreated) Detail.Dispose();
        }
    }
}
