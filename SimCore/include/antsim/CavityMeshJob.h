// Portiert aus Assets/AntSim/Runtime/CavityMeshJob.cs (bitgleich, siehe SimCore/PORTING.md).
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"

namespace AntSim
{
    /// Röntgen-Ansicht: baut für einen Chunk die Hülle der GEGRABENEN Hohlräume (Gänge und Kammern) als glattes
    /// Mesh – wie ein Gipsausguss des Nests. Hohlraum = Luft unterhalb der ursprünglichen Erdoberfläche (InitialHeight).
    /// Gleiches Verfahren wie SurfaceNetsJob, aber nur ein Teil-Mesh.
    /// UV0.x = Tiefe unter der ursprünglichen Oberfläche in cm. Nutzt dieselben Hilfsspeicher-Größen wie SurfaceNetsJob. (IJob)
    struct ANTSIM_API CavityMeshJob
    {
        GridInfo grid;
        CutInfo cut;
        int3 chunk;

        NativeArray<byte> cells;
        NativeArray<int> initialHeight;

        NativeArray<float3> vertices;
        NativeArray<float3> normals;
        NativeArray<float2> uvs;
        NativeArray<int> indices;
        NativeArray<int> vertexMap; // (ChunkSize + 2)^3
        NativeArray<float> density; // (ChunkSize + 3)^3
        // [0] = Anzahl Vertices, [1] = Anzahl Indizes
        NativeArray<int> counts;

        int3 pLo, pHi, cubeLo, mapSize;

        /// Gegrabener Hohlraum: Luft unter der ursprünglichen Oberfläche. Außerhalb = Glas/Himmel = kein Hohlraum.
        bool RawCavity(int3 p) const
        {
            if (!grid.InBounds(p)) return false;
            if (cells[grid.Index(p)] != CellType::Air) return false;
            return p.y < initialHeight[p.x + grid.size.x * p.z];
        }

        /// Hohlraum fürs Zeichnen: einzelne Löcher in Wand oder Boden (höchstens ein Hohlraum-Nachbar) und einzelne
        /// Krümel, die in den Raum ragen (mindestens vier Hohlraum-Nachbarn), zählen nicht. Sonst werden daraus in der
        /// Hülle spitze Zacken; die weiche Dichte (RawCavity) zeigt sie weiter als flache Delle bzw. Beule.
        bool Cavity(int3 p) const
        {
            if (!grid.InBounds(p) || cut.IsCut(p, grid.size)) return false;
            int n = RawCavity(p + int3(1, 0, 0)) + RawCavity(p + int3(-1, 0, 0)) + RawCavity(p + int3(0, 1, 0)) +
                    RawCavity(p + int3(0, -1, 0)) + RawCavity(p + int3(0, 0, 1)) + RawCavity(p + int3(0, 0, -1));
            return RawCavity(p) ? n >= 2 : n >= 4;
        }

        float Density(int3 p) const;
        int DensityIndex(int3 p) const;
        int MapIndex(int3 cube) const;
        float DepthCm(float3 local, int3 q) const;

        void Execute();

        static float F(const float4x2& f, int k) { return k < 4 ? f.c0[k] : f.c1[k - 4]; }
    };
}
