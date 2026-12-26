// Portiert aus Assets/AntSim/Runtime/SurfaceNetsJob.cs (bitgleich, siehe SimCore/PORTING.md).
// Erzeugt Mesh-Daten (float3/float2/int in NativeArrays), keine Unity-Typen.
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/SoilJobs.h"

namespace AntSim
{
    /// Baut die sichtbare Sandoberfläche eines Chunks als glattes Mesh ("Surface Nets"):
    /// 6 Teil-Meshes (Submeshes) für Feuchte-Stufen und lose Körner, jeweils mit eigener Farbe.
    /// Die Lage jedes Punkts kommt aus einer leicht weichgezeichneten Dichte (Mittel über 3×3×3 Nachbarn). (IJob)
    struct ANTSIM_API SurfaceNetsJob
    {
        static constexpr int Submeshes = 6;

        GridInfo grid;
        CutInfo cut;
        int3 chunk;
        float textureTile = 0.0f; // cm pro Textur-Wiederholung

        NativeArray<byte> cells;
        NativeArray<float> moisture;
        /// Optional: Füllstand je Zelle (Soil.Fill). Teilgefüllte Zellen werden kleiner gezeichnet.
        NativeArray<byte> fill;
        /// Optional: genaue Starthöhe je Säule (Soil.StartSurface). Unberührte Oberfläche wird dann glatt statt in
        /// 1-mm-Stufen gezeichnet (nur Darstellung, die Simulation bleibt auf ganzen Zellen).
        NativeArray<float> startSurface;

        NativeArray<float3> vertices;
        NativeArray<float3> normals;
        NativeArray<float2> uvs;
        /// Je Ecke: x = Feuchte, y = Anteil loser Krümel – weich gemittelt (UV-Kanal 1, für den Sand-Shader).
        NativeArray<float2> wetness;
        NativeArray<int> indices;
        NativeArray<int> vertexMap; // Hilfsspeicher, (ChunkSize + 2)^3
        NativeArray<float> density; // Hilfsspeicher, (ChunkSize + 3)^3
        // [0] = Anzahl Vertices, [1..6] = Start je Submesh, [7..12] = Anzahl Indizes je Submesh
        NativeArray<int> counts;

        int3 pLo, pHi, cubeLo, mapSize;

        static int MaxDensity() { return (GridInfo::ChunkSize + 3) * (GridInfo::ChunkSize + 3) * (GridInfo::ChunkSize + 3); }
        static int MaxVertices() { return (GridInfo::ChunkSize + 2) * (GridInfo::ChunkSize + 2) * (GridInfo::ChunkSize + 2); }
        static int MaxIndices() { return 3 * (GridInfo::ChunkSize + 1) * (GridInfo::ChunkSize + 1) * (GridInfo::ChunkSize + 1) * 6; }

        void Execute();

        bool Solid(int3 p) const;
        /// Fest oder nicht, ohne Schnitt; außerhalb: Glas wie die nächste Zelle, oben Luft.
        float Raw(int3 p) const;
        /// Säule (x, z) oben noch wie beim Start? Dann genaue Höhe H und gerundete Höhe h.
        bool StartTop(int x, int z, float& H, int& h) const;
        /// Oberkante von Aushub in der Säule (x, z) nahe der Zelle y: Höhe H in Zellen, mit Füllstand. Falsch in Gängen, unter
        /// Überhängen und überall, wo die Erde nicht über dem Startgelände liegt.
        bool SpoilTop(int x, int z, int y, float& H) const;
        /// Wie SpoilTop, mit den acht Säulen ringsum weich gemittelt: ohne Stufen im Millimeterraster.
        bool SpoilHeight(int x, int z, int y, float& H) const;
        /// Dichte an einem Gitterpunkt: fest = 0,5..1, leer = 0..0,5 (Oberfläche liegt bei 0,5).
        float Density(int3 p) const;
        int DensityIndex(int3 p) const;
        int MapIndex(int3 cube) const;
        /// Glas oder ausgeblendet (ebener Schnitt): hier ist kein sichtbarer Sand.
        bool Wall(int3 p) const;
        /// Achsen (Bit 0 = x, 1 = y, 2 = z), entlang derer der Würfel q genau an einer Wand liegt.
        int WallAxes(int3 q) const;
        static bool IsSide(int wm, int lo, int hi) { return ((wm & lo) == lo && (wm & hi) != hi) || ((wm & hi) == hi && (wm & lo) != lo); }
        /// Die vier Würfel um die Kante müssen im Bereich dieses Chunks liegen (immer erfüllt).
        bool InQuadRange(int3 p, int axis) const { (void)p; (void)axis; return true; }
        /// Feuchte und Anteil loser Krümel um den Würfel q, weich gemittelt über 4×4×4 Zellen (innere 2×2×2 doppelt).
        float2 Wetness(int3 q) const;
        int Bucket(int3 p) const;

        static float F(const float4x2& f, int k) { return k < 4 ? f.c0[k] : f.c1[k - 4]; }
        static int Get(const int4x2& m, int s) { return s < 4 ? m.c0[s] : m.c1[s - 4]; }
        static void Add(int4x2& m, int s, int value)
        {
            if (s < 4) m.c0[s] += value;
            else m.c1[s - 4] += value;
        }
    };
}
