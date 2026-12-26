// Portiert aus Assets/AntSim/Runtime/SurfaceNetsJob.cs (bitgleich, siehe SimCore/PORTING.md).
#include "antsim/SurfaceNetsJob.h"

namespace AntSim
{
    bool SurfaceNetsJob::Solid(int3 p) const
    {
        if (!grid.InBounds(p)) return false;
        byte t = cells[grid.Index(p)];
        if (t == CellType::Air || t == CellType::Solid) return false; // feste Gegenstände zeichnet die Umgebung selbst
        return !cut.IsCut(p, grid.size);
    }

    float SurfaceNetsJob::Raw(int3 p) const
    {
        if (p.y >= grid.size.y) return 0.0f;
        p = math::clamp(p, int3::zero(), grid.size - 1);
        if (grid.Round()) p = grid.PullIn(p);
        if (grid.InGap(p.x)) p.x = math::clamp(p.x, grid.WallLo(p.x), grid.WallHi(p.x) - 1);
        int i = grid.Index(p);
        byte t = cells[i];
        if (t == CellType::Air || t == CellType::Solid) return 0.0f;
        return fill.IsCreated() ? fill[i] * (1.0f / CellFill::Full) : 1.0f;
    }

    bool SurfaceNetsJob::StartTop(int x, int z, float& H, int& h) const
    {
        x = math::clamp(x, 0, grid.size.x - 1);
        z = math::clamp(z, 0, grid.size.z - 1);
        if (grid.InGap(x)) return false;
        if (grid.Round()) { int3 c = grid.PullIn(int3(x, 0, z)); x = c.x; z = c.z; }
        H = startSurface[x + grid.size.x * z];
        h = (int)math::floor(H + 0.5f);
        if (h < 1 || h >= grid.size.y) return false;
        int top = grid.Index(x, h - 1, z);
        if (cells[top] != CellType::Soil || (fill.IsCreated() && fill[top] != CellFill::Full)) return false;
        return cells[grid.Index(x, h, z)] == CellType::Air;
    }

    bool SurfaceNetsJob::SpoilTop(int x, int z, int y, float& H) const
    {
        if (x < 0 || z < 0 || x >= grid.size.x || z >= grid.size.z || y < 1 || y + 3 >= grid.size.y || grid.InGap(x)) return false;
        if (grid.Round() && !math::all(grid.PullIn(int3(x, 0, z)) == int3(x, 0, z))) return false;
        if ((float)(y + 2) < startSurface[x + grid.size.x * z]) return false;
        if (Solid(int3(x, y + 3, z))) return false;
        for (int k = y + 2; k >= y - 1; k--)
        {
            const int i = grid.Index(x, k, z);
            if (cells[i] == CellType::Solid) return false;
            if (!Solid(int3(x, k, z))) continue;
            H = (float)k + (fill.IsCreated() ? fill[i] * (1.0f / CellFill::Full) : 1.0f);
            return true;
        }
        return false;
    }

    bool SurfaceNetsJob::SpoilHeight(int x, int z, int y, float& H) const
    {
        float mid;
        if (!SpoilTop(x, z, y, mid)) return false;
        float sum = 0.0f, wSum = 0.0f;
        for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++)
        {
            float h = mid;
            if ((dx != 0 || dz != 0) && !SpoilTop(x + dx, z + dz, y, h)) continue;
            const float w = (dx == 0 ? 2.0f : 1.0f) * (dz == 0 ? 2.0f : 1.0f);
            sum += w * h;
            wSum += w;
        }
        H = sum / wSum;
        return true;
    }

    float SurfaceNetsJob::Density(int3 p) const
    {
        bool outside = !grid.InBounds(p) && p.y < grid.size.y;
        if (outside || (grid.InBounds(p) && cut.IsPlane(p, grid.size))) return 0.0f; // Glas und Schnitt bleiben eben
        float sum = 0.0f;
        for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            int k = math::abs(dx) + math::abs(dy) + math::abs(dz);
            float w = k == 0 ? 1.0f : k == 1 ? 0.5f : k == 2 ? 0.25f : 0.125f;
            sum += w * Raw(p + int3(dx, dy, dz));
        }
        float blur = sum / 8.0f;
        const float behind = grid.InBounds(p) ? cut.BehindSlanted(p, grid.size) : 1e9f;
        if (behind >= 2.0f * CutInfo::OpenUnit) return Solid(p) ? 0.5f + 0.5f * blur : 0.5f * blur;
        // Öffnung vor dem Nest: Die Bruchfläche liegt auf Bruchteile einer Zelle genau, sonst sieht man das Raster als Rillen
        const byte t = cells[grid.Index(p)];
        const float soil = t == CellType::Air || t == CellType::Solid ? 0.5f * blur : 0.5f + 0.5f * blur;
        return math::min(soil, math::max(0.0f, 0.5f + behind * (0.25f / CutInfo::OpenUnit)));
    }

    int SurfaceNetsJob::DensityIndex(int3 p) const
    {
        int3 l = p - cubeLo;
        int3 ds = mapSize + 1;
        return l.x + ds.x * (l.y + ds.y * l.z);
    }

    int SurfaceNetsJob::MapIndex(int3 cube) const
    {
        int3 l = cube - cubeLo;
        return l.x + mapSize.x * (l.y + mapSize.y * l.z);
    }

    void SurfaceNetsJob::Execute()
    {
        const int S = GridInfo::ChunkSize;
        int3 lo = chunk * S;
        pHi = math::min(lo + S, grid.size);
        // Der erste Chunk jeder Achse besitzt auch die Kante zur Glasscheibe (Sample -1).
        pLo = int3(lo.x == 0 ? -1 : lo.x, lo.y == 0 ? -1 : lo.y, lo.z == 0 ? -1 : lo.z);
        cubeLo = pLo - 1;
        mapSize = pHi - cubeLo; // Würfel cubeLo .. pHi-1

        // ---- Pass 0: weiche Dichte an allen Eckpunkten ----
        for (int z = cubeLo.z; z <= pHi.z; z++)
        for (int y = cubeLo.y; y <= pHi.y; y++)
        for (int x = cubeLo.x; x <= pHi.x; x++)
        {
            int3 q = int3(x, y, z);
            density[DensityIndex(q)] = Density(q);
        }

        // ---- Pass 1: Vertex je Würfel mit Vorzeichenwechsel ----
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

            // Schnittpunkte der Dichte 0,5 auf den Kanten mit Wechsel mitteln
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

            float3 local = sum / (float)n;                // 0..1 innerhalb des Würfels

            // An Glas und Schnittfläche liegt der Sand platt an: Punkte genau in die Ebene legen und die
            // Normale nur aus fest/leer bestimmen.
            int wallAxes = WallAxes(q);
            if (wallAxes != 0)
            {
                grad = float3::zero();
                for (int k = 0; k < 8; k++)
                {
                    float3 o = float3((float)(k & 1), (float)((k >> 1) & 1), (float)((k >> 2) & 1));
                    grad += (float)((mask >> k) & 1) * (o * 2.0f - 1.0f);
                }
                for (int a = 0; a < 3; a++)
                    if ((wallAxes & (1 << a)) != 0) local[a] = 0.5f;
            }
            float3 pos = grid.origin + (float3(q) + local + 0.5f) * grid.cell;
            float3 nrm = math::normalizesafe(-grad, float3(0.0f, 1.0f, 0.0f));
            bool rim = grid.AtRim(q.x, q.z);
            if (rim) // rundes Glas: Sand liegt an der Wölbung an, Punkte genau auf den Zylinder legen
            {
                if (wallAxes == 0)
                {
                    grad = float3::zero();
                    for (int k = 0; k < 8; k++)
                        grad += (float)((mask >> k) & 1) * (float3((float)(k & 1), (float)((k >> 1) & 1), (float)((k >> 2) & 1)) * 2.0f - 1.0f);
                }
                float3 on = grid.ToRim(pos);
                float2 o = float2(on.x, on.z) - float2(grid.origin.x, grid.origin.z);
                o = grid.Outward(o.x / grid.cell - 0.5f, o.y / grid.cell - 0.5f);
                if ((wallAxes & 1) == 0) pos.x = on.x;
                if ((wallAxes & 4) == 0) pos.z = on.z;
                float h = math::length(float2(grad.x, grad.z));
                nrm = math::normalizesafe(float3(o.x * h, -grad.y, o.y * h), float3(0.0f, 1.0f, 0.0f));
            }

            // Unberührte Oberfläche des Startgeländes: Höhe und Neigung aus der genauen Starthöhe (sonst sieht man
            // die 1-mm-Stufen des Rasters von oben wie Höhenlinien einer Landkarte).
            if (startSurface.IsCreated() && startSurface.Length() == grid.ColumnCount())
            {
                float h00, h10, h01, h11;
                int r00, r10, r01, r11;
                if (StartTop(q.x, q.z, h00, r00) && StartTop(q.x + 1, q.z, h10, r10) &&
                    StartTop(q.x, q.z + 1, h01, r01) && StartTop(q.x + 1, q.z + 1, h11, r11))
                {
                    int rmin = math::min(math::min(r00, r10), math::min(r01, r11));
                    int rmax = math::max(math::max(r00, r10), math::max(r01, r11));
                    if (q.y >= rmin - 1 && q.y <= rmax - 1)
                    {
                        float sx = math::saturate(local.x), sz = math::saturate(local.z);
                        float H = math::lerp(math::lerp(h00, h10, sx), math::lerp(h01, h11, sx), sz);
                        pos.y = grid.origin.y + H * grid.cell;
                        if (wallAxes == 0 && !rim)
                        {
                            float dx = math::lerp(h10 - h00, h11 - h01, sz), dz = math::lerp(h01 - h00, h11 - h10, sx);
                            nrm = math::normalizesafe(float3(-dx, 1.0f, -dz), float3(0.0f, 1.0f, 0.0f));
                        }
                    }
                }
                else if (wallAxes == 0 && !rim &&
                    SpoilHeight(q.x, q.z, q.y, h00) && SpoilHeight(q.x + 1, q.z, q.y, h10) &&
                    SpoilHeight(q.x, q.z + 1, q.y, h01) && SpoilHeight(q.x + 1, q.z + 1, q.y, h11))
                {
                    // Aushub: Auf dem Raster warf jede Stufe bei flacher Sonne einen eckigen schwarzen Schatten
                    const float sx = local.x, sz = local.z;
                    pos.y = grid.origin.y + math::lerp(math::lerp(h00, h10, sx), math::lerp(h01, h11, sx), sz) * grid.cell;
                    const float dx = math::lerp(h10 - h00, h11 - h01, sz), dz = math::lerp(h01 - h00, h11 - h10, sx);
                    nrm = math::normalizesafe(float3(-dx, 1.0f, -dz), float3(0.0f, 1.0f, 0.0f));
                }
            }

            vertices[vcount] = pos;
            normals[vcount] = nrm;
            float3 an = math::abs(nrm);
            float2 uv = an.y >= an.x && an.y >= an.z ? pos.xz() : an.x >= an.z ? pos.zy() : pos.xy();
            uvs[vcount] = uv / textureTile;
            wetness[vcount] = Wetness(q);
            vertexMap[mi] = vcount;
            vcount++;
        }

        // ---- Pass 2: Vierecke je Kante zwischen fest und leer zählen ----
        int4x2 quadCount{};
        for (int z = pLo.z; z < pHi.z; z++)
        for (int y = pLo.y; y < pHi.y; y++)
        for (int x = pLo.x; x < pHi.x; x++)
        {
            int3 p = int3(x, y, z);
            bool sp = Solid(p);
            for (int axis = 0; axis < 3; axis++)
            {
                int3 q = p;
                q[axis] += 1;
                if (!InQuadRange(p, axis)) continue;
                bool sq = Solid(q);
                if (sp == sq) continue;
                Add(quadCount, Bucket(sp ? p : q), 1);
            }
        }

        int start = 0;
        int4x2 cursor{};
        for (int s = 0; s < Submeshes; s++)
        {
            counts[1 + s] = start;
            counts[7 + s] = Get(quadCount, s) * 6;
            Add(cursor, s, start);
            start += Get(quadCount, s) * 6;
        }

        // ---- Pass 3: Indizes schreiben ----
        for (int z = pLo.z; z < pHi.z; z++)
        for (int y = pLo.y; y < pHi.y; y++)
        for (int x = pLo.x; x < pHi.x; x++)
        {
            int3 p = int3(x, y, z);
            bool sp = Solid(p);
            for (int axis = 0; axis < 3; axis++)
            {
                int3 q = p;
                q[axis] += 1;
                if (!InQuadRange(p, axis)) continue;
                bool sq = Solid(q);
                if (sp == sq) continue;

                int3 u = int3::zero(), v = int3::zero();
                u[(axis + 1) % 3] = 1;
                v[(axis + 2) % 3] = 1;
                int i00 = vertexMap[MapIndex(p - u - v)];
                int i10 = vertexMap[MapIndex(p - v)];
                int i11 = vertexMap[MapIndex(p)];
                int i01 = vertexMap[MapIndex(p - u)];

                int sm = Bucket(sp ? p : q);
                int idx = Get(cursor, sm);
                if (!sp)
                {
                    // Außenseite zeigt in -axis: Reihenfolge umdrehen
                    int tmp = i10; i10 = i01; i01 = tmp;
                }
                // Das Viereck entlang der Diagonale teilen, bei der beide Dreiecke nach außen zeigen.
                float3 outward = float3::zero();
                outward[axis] = sp ? 1.0f : -1.0f;
                float3 v00 = vertices[i00], v10 = vertices[i10], v11 = vertices[i11], v01 = vertices[i01];
                float splitA = math::min(math::dot(math::cross(v10 - v00, v11 - v00), outward),
                                         math::dot(math::cross(v11 - v00, v01 - v00), outward));
                float splitB = math::min(math::dot(math::cross(v10 - v00, v01 - v00), outward),
                                         math::dot(math::cross(v11 - v10, v01 - v10), outward));
                if (splitA >= splitB)
                {
                    indices[idx] = i00; indices[idx + 1] = i10; indices[idx + 2] = i11;
                    indices[idx + 3] = i00; indices[idx + 4] = i11; indices[idx + 5] = i01;
                }
                else
                {
                    indices[idx] = i00; indices[idx + 1] = i10; indices[idx + 2] = i01;
                    indices[idx + 3] = i10; indices[idx + 4] = i11; indices[idx + 5] = i01;
                }
                Add(cursor, sm, 6);
            }
        }

        counts[0] = vcount;
    }

    bool SurfaceNetsJob::Wall(int3 p) const
    {
        if (grid.Round() && p.y >= 0 && !grid.InBounds(p)) return false; // die Wölbung behandelt AtRim
        return grid.IsGlass(p) || (grid.InBounds(p) && cut.IsPlane(p, grid.size));
    }

    int SurfaceNetsJob::WallAxes(int3 q) const
    {
        int wm = 0;
        for (int k = 0; k < 8; k++)
            if (Wall(q + int3(k & 1, (k >> 1) & 1, (k >> 2) & 1))) wm |= 1 << k;
        if (wm == 0) return 0;
        int result = 0;
        // Ecken mit o[a] = 0 bzw. 1: x 0x55/0xAA, y 0x33/0xCC, z 0x0F/0xF0
        if (IsSide(wm, 0x55, 0xAA)) result |= 1;
        if (IsSide(wm, 0x33, 0xCC)) result |= 2;
        if (IsSide(wm, 0x0F, 0xF0)) result |= 4;
        return result;
    }

    float2 SurfaceNetsJob::Wetness(int3 q) const
    {
        float wSum = 0.0f, mSum = 0.0f, lSum = 0.0f;
        for (int dz = -1; dz <= 2; dz++)
        for (int dy = -1; dy <= 2; dy++)
        for (int dx = -1; dx <= 2; dx++)
        {
            int3 c = q + int3(dx, dy, dz);
            if (!grid.InBounds(c)) continue;
            int i = grid.Index(c);
            byte t = cells[i];
            if (t == CellType::Air || t == CellType::Solid) continue;
            bool inner = dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1 && dz >= 0 && dz <= 1;
            float w = inner ? 2.0f : 1.0f;
            wSum += w;
            mSum += w * moisture[i];
            if (t == CellType::Loose) lSum += w;
        }
        return wSum > 0.0f ? float2(mSum / wSum, lSum / wSum) : float2(0.45f, 0.0f);
    }

    int SurfaceNetsJob::Bucket(int3 p) const
    {
        int i = grid.Index(p);
        return SoilUtil::MoistureBucket(cells[i], moisture[i]);
    }
}
