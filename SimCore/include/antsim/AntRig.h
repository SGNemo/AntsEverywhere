// Portiert aus Assets/AntSim/Runtime/AntRig.cs (bitgleich, siehe SimCore/PORTING.md). Ohne Engine: wird vom
// Unreal-Renderer benutzt (Gelenkpunkte je Ameise in Joints).
//
// Beine: Dreifuß-Gang wie bei echten Ameisen. Gruppe A (links vorne, rechts Mitte, links hinten) und Gruppe B
// (rechts vorne, links Mitte, rechts hinten) setzen abwechselnd auf. Ein Fuß bleibt während der Stützphase fest an
// seiner Stelle am Boden stehen (kein Rutschen), in der Schwungphase wird er angehoben und vor dem Körper wieder auf
// die nächste Oberfläche gesetzt (Boden, Wand oder Decke). Hüfte → Knie → Fuß per Zwei-Gelenk-Rechnung.
//
// Fühler: gekniet (Schaft + Geißel). Beim Laufen schwingen sie abwechselnd und tippen auf den Boden, beim Stopp
// tasten sie weiter und schneller, bei einer Begegnung zeigen sie zur anderen Ameise, beim Putzen wird ein Fühler
// mit dem Vorderbein heruntergezogen.
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/AntMotion.h"

namespace AntSim
{
    class AntSystem;   // antsim/AntSystem.h
    class SoilSystem;  // antsim/SoilSystem.h

    struct RigLayout
    {
        static constexpr int Legs = 6;
        static constexpr int JointsPerAnt = Legs * 3 + 2 * 3; // je Bein Hüfte, Knie, Fuß; je Fühler Ansatz, Knick, Spitze

        // Bein k: 0 = links vorne, 1 = links Mitte, 2 = links hinten, 3 = rechts vorne, 4 = rechts Mitte, 5 = rechts hinten
        static int Side(int k) { return k < 3 ? -1 : 1; }
        static int Pair(int k) { return k % 3; }
        /// Dreifuß-Gruppe: A = 0 (L1, R2, L3), B = 1 (R1, L2, R3).
        static int Tripod(int k) { return (k == 0 || k == 2 || k == 4) ? 0 : 1; }

        /// Hüfte relativ zur Brust (x = Seite, y = oben, z = vorne), cm bei Größe 1.
        static float3 Hip(int k)
        {
            float z = Pair(k) == 0 ? 0.035f : Pair(k) == 1 ? 0.0f : -0.03f;
            return float3(Side(k) * 0.02f, -0.012f, z);
        }

        /// Ruhelage des Fußes relativ zur Brust auf Bodenhöhe (y wird auf den Untergrund gesetzt).
        static float3 Foot(int k)
        {
            switch (Pair(k))
            {
                case 0: return float3(Side(k) * 0.130f, 0.0f, 0.140f);
                case 1: return float3(Side(k) * 0.180f, 0.0f, 0.005f);
                default: return float3(Side(k) * 0.155f, 0.0f, -0.180f);
            }
        }

        /// Länge Oberschenkel (Femur) und Unterschenkel + Fuß (Tibia + Tarsus).
        static float2 Segments(int k)
        {
            switch (Pair(k))
            {
                case 0: return float2(0.083f, 0.155f);
                case 1: return float2(0.084f, 0.158f);
                default: return float2(0.100f, 0.194f);
            }
        }

        static constexpr float Scape = 0.083f;
        static constexpr float Funiculus = 0.115f;
        static constexpr float LegLift = 0.03f;
    };

    /// Zustand eines Beins (bleibt zwischen Frames erhalten).
    struct LegState
    {
        float3 foot;     // wo der Fuß jetzt ist
        float3 planted;  // Standpunkt (Stützphase) bzw. Startpunkt des Schwungs
        float3 target;   // Ziel des Schwungs
        byte swing = 0;  // 1 = in der Luft (Gang), 2 = schneller Nachsetz-Schritt
        byte init = 0;
        float t = 0;     // Fortschritt des Nachsetz-Schritts 0..1
        float pace = 1;  // Dauer dieses Schritts gegen den Durchschnitt
        uint steps = 0;  // so viele Schritte schon (jeder fällt etwas anders aus)
    };

    /// Zustand eines Fühlers: die vier Winkel laufen ihrem Ziel weich nach, kein Umschalten zwischen Haltungen.
    struct FeelerState
    {
        float4 ang;      // Schaft Gier/Nick, Geißel Gier/Nick (rad)
        float4 vel;      // rad/s
        float3 touch;    // um so viel ist die Spitze durch Boden und Wände versetzt (weich)
        float clock = 0; // eigene Uhr (Schwingungen), jeder Fühler hat sein Tempo
        byte init = 0;
    };

    struct ANTSIM_API RigJob
    {
        MotionParams m;
        float time = 0;
        float duty = 0;      // Anteil der Stützphase (0,5–0,7)
        float dt = 0;        // Sekunden seit dem letzten Frame
        SoilField field;
        NativeArray<Ant> ants;
        NativeArray<AntGait> gait;
        NativeArray<AntBody> bodies;
        /// 1 = diese Ameise bekommt Beine und Fühler (nah an der Kamera), 0 = überspringen.
        NativeArray<byte> detail;
        NativeArray<LegState> legs;   // 6 je Ameise
        NativeArray<FeelerState> feelers; // 2 je Ameise
        NativeArray<float3> joints;   // JointsPerAnt je Ameise
        // Brut als Kugeln im Raster der Körper-Kollision (PartHashJob); leer = Beine und Fühler achten nicht darauf
        NativeArray<float4> brood;
        NativeArray<int> gridStart, gridItems;
        int gridMask = 0;
        int firstBrood = 0;           // ab dieser Nummer stehen im Raster Brut-Kugeln

        /// Brut-Kugeln in Reichweite der Beine und Fühler einer Ameise.
        struct Near
        {
            static constexpr int Max = 64;
            float4 ball[Max];
            int count = 0;
            /// Verschiebung, die p auf die Oberfläche der Kugeln setzt (0 = steckt in keiner).
            float3 Off(float3 p) const;
        };
        void Gather(float3 at, float reach, Near& out) const;

        void Execute(int i);

        void InvalidateLegs(int i);
        static float Hash01(int i);
        /// Richtung aus Gier (nach außen) und Nick (nach oben) relativ zur Körperachse.
        static float3 Dir(float3 fwd, float3 outward, float3 up, float yaw, float pitch);
        /// Punkt auf die nächste Oberfläche setzen; ohne Untergrund in Reichweite hängt er unter dem Körper.
        float3 Ground(float3 p, float3 up, float s);
        float3 Foothold(float3 rest, float3 hip, float3 up, float3 outward, float reach, float s);
        static float3 Knee(float3 hip, float3 foot, float a, float b, float3 pole, float3& footOut);
    };

    /// Hält die Zustände der Beine und die Gelenkpunkte aller Ameisen.
    class ANTSIM_API AntRigSystem
    {
    public:
        NativeArray<LegState> Legs;
        NativeArray<FeelerState> Feelers;
        NativeArray<float3> Joints;
        NativeArray<byte> Detail;
        float Duty = 0.6f;

        AntRigSystem() = default;
        AntRigSystem(const AntRigSystem&) = delete;
        AntRigSystem& operator=(const AntRigSystem&) = delete;
        ~AntRigSystem() { Dispose(); }

        void Ensure(int antCount);
        void Schedule(AntMotion* motion, AntSystem* colony, SoilSystem* soil);
        void Dispose();
    };
}
