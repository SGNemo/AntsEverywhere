// Portiert aus Assets/AntSim/Runtime/CavityMeshJob.cs (bitgleich, siehe SimCore/PORTING.md).
#include "antsim/CavityMeshJob.h"

namespace AntSim
{
    float CavityMeshJob::Density(int3 p) const
    {
        if (!grid.InBounds(p) || cut.IsCut(p, grid.size)) return 0.0f; // an Glas und Schnitt geschlossen
        float sum = 0.0f;
        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            int k = math::abs(dx) + math::abs(dy) + math::abs(dz);
            float w = k == 0 ? 1.0f : k == 1 ? 0.5f : k == 2 ? 0.25f : 0.125f;
            if (RawCavity(p + int3(dx, dy, dz))) sum += w;
        }
        float blur = sum / 8.0f;
        return Cavity(p) ? 0.5f + 0.5f * blur : 0.5f * blur;
    }

    int CavityMeshJob::DensityIndex(int3 p) const
    {
        int3 l = p - cubeLo;
        int3 ds = mapSize + 1;
        return l.x + ds.x * (l.y + ds.y * l.z);
    }

    int CavityMeshJob::MapIndex(int3 cube) const
    {
        int3 l = cube - cubeLo;
        return l.x + mapSize.x * (l.y + mapSize.y * l.z);
    }

    float CavityMeshJob::DepthCm(float3 local, int3 q) const
    {
        int3 c = math::clamp(q + int3(math::round(local)), int3::zero(), grid.size - 1);
        float top = (float)initialHeight[c.x + grid.size.x * c.z];
        return math::max(0.0f, (top - (q.y + local.y + 0.5f)) * grid.cell);
    }

    void CavityMeshJob::Execute()
    {
        const int S = GridInfo::ChunkSize;
        int3 lo = chunk * S;
        pHi = math::min(lo + S, grid.size);
        pLo = int3(lo.x == 0 ? -1 : lo.x, lo.y == 0 ? -1 : lo.y, lo.z == 0 ? -1 : lo.z);
        cubeLo = pLo - 1;
        mapSize = pHi - cubeLo;

        // Schnell raus, wenn der Chunk (mit Rand) keinen Hohlraum hat – das sind die meisten.
        bool any = false;
        int3 scanLo = math::max(cubeLo, int3::zero()), scanHi = math::min(pHi + 1, grid.size);
        for (int z = scanLo.z; z < scanHi.z && !any; z++)
        for (int y = scanLo.y; y < scanHi.y && !any; y++)
        for (int x = scanLo.x; x < scanHi.x && !any; x++)
            any = Cavity(int3(x, y, z));
        if (!any)
        {
            counts[0] = 0;
            counts[1] = 0;
            return;
        }

        for (int z = cubeLo.z; z <= pHi.z; z++)
        for (int y = cubeLo.y; y <= pHi.y; y++)
        for (int x = cubeLo.x; x <= pHi.x; x++)
        {
            int3 q = int3(x, y, z);
            density[DensityIndex(q)] = Density(q);
        }

        int vcount = 0;
        for (int z = cubeLo.z; z < pHi.z; z++)
        for (int y = cubeLo.y; y < pHi.y; y++)
        for (int x = cubeLo.x; x < pHi.x; x++)
        {
            int3 q = int3(x, y, z);
            int mi = MapIndex(q);
            vertexMap[mi] = -1;

            int mask = 0;
            float4x2 f{};
            for (int k = 0; k < 8; k++)
            {
                int3 o = int3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
                float d = density[DensityIndex(q + o)];
                if (k < 4) f.c0[k] = d; else f.c1[k - 4] = d;
                if (d > 0.5f) mask |= 1 << k;
            }
            if (mask == 0 || mask == 255) continue;

            float3 sum = float3::zero();
            int n = 0;
            float3 grad = float3::zero();
            for (int k = 0; k < 8; k++)
            {
                float3 o = float3((float)(k & 1), (float)((k >> 1) & 1), (float)((k >> 2) & 1));
                grad += F(f, k) * (o * 2.0f - 1.0f);
            }
            for (int e = 0; e < 12; e++)
            {
                int axis = e >> 2;
                int a = e & 3;
                int3 c0 = axis == 0 ? int3(0, a & 1, a >> 1) : axis == 1 ? int3(a & 1, 0, a >> 1) : int3(a & 1, a >> 1, 0);
                int3 c1 = c0;
                c1[axis] = 1;
                int k0 = c0.x | (c0.y << 1) | (c0.z << 2);
                int k1 = c1.x | (c1.y << 1) | (c1.z << 2);
                if (((mask >> k0) & 1) == ((mask >> k1) & 1)) continue;
                float f0 = F(f, k0), f1 = F(f, k1);
                float tEdge = math::clamp((0.5f - f0) / (f1 - f0), 0.02f, 0.98f);
                sum += math::lerp(float3(c0), float3(c1), tEdge);
                n++;
            }

            float3 local = sum / (float)n;
            vertices[vcount] = grid.origin + (float3(q) + local + 0.5f) * grid.cell;
            normals[vcount] = math::normalizesafe(-grad, float3(0.0f, 1.0f, 0.0f)); // zeigt aus dem Hohlraum heraus
            if (grid.AtRim(q.x, q.z)) // rundes Glas: Gänge an der Scheibe glatt auf der Wölbung schließen
            {
                float3 on = grid.ToRim(vertices[vcount]);
                float2 o = grid.Outward((on.x - grid.origin.x) / grid.cell - 0.5f, (on.z - grid.origin.z) / grid.cell - 0.5f);
                float h = math::length(float2(grad.x, grad.z));
                vertices[vcount] = on;
                normals[vcount] = math::normalizesafe(float3(o.x * h, -grad.y, o.y * h), float3(0.0f, 1.0f, 0.0f));
            }
            uvs[vcount] = float2(DepthCm(local, q), 0.0f);
            vertexMap[mi] = vcount;
            vcount++;
        }

        int idx = 0;
        for (int z = pLo.z; z < pHi.z; z++)
        for (int y = pLo.y; y < pHi.y; y++)
        for (int x = pLo.x; x < pHi.x; x++)
        {
            int3 p = int3(x, y, z);
            bool sp = Cavity(p);
            for (int axis = 0; axis < 3; axis++)
            {
                int3 q = p;
                q[axis] += 1;
                bool sq = Cavity(q);
                if (sp == sq) continue;

                int3 u = int3::zero(), v = int3::zero();
                u[(axis + 1) % 3] = 1;
                v[(axis + 2) % 3] = 1;
                int i00 = vertexMap[MapIndex(p - u - v)];
                int i10 = vertexMap[MapIndex(p - v)];
                int i11 = vertexMap[MapIndex(p)];
                int i01 = vertexMap[MapIndex(p - u)];
                if (i00 < 0 || i10 < 0 || i11 < 0 || i01 < 0) continue;
                if (!sp) { int tmp = i10; i10 = i01; i01 = tmp; }
                if (idx + 6 > indices.Length()) break;
                indices[idx] = i00; indices[idx + 1] = i10; indices[idx + 2] = i11;
                indices[idx + 3] = i00; indices[idx + 4] = i11; indices[idx + 5] = i01;
                idx += 6;
            }
        }

        counts[0] = vcount;
        counts[1] = idx;
    }
}
