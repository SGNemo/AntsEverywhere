// Portiert aus Assets/AntSim/Runtime/SimTypes.cs (bitgleich, siehe SimCore/PORTING.md).
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    /// Was in einer Bodenzelle (Voxel) liegt.
    struct CellType
    {
        static constexpr byte Air = 0;   // leer (Luft, Gang, Kammer)
        static constexpr byte Soil = 1;  // gewachsener, verdichteter Boden
        static constexpr byte Loose = 2; // lose Körner (abgelegt oder nachgerutscht)
        /// Fester Gegenstand im oder auf dem Boden (Schale, Pflanzenstängel, Stein): nicht grabbar, fällt nicht,
        /// trägt Sand, hält kein Wasser, ist für Ameisen begehbar, gehört aber nicht zum Sand-Mesh.
        static constexpr byte Solid = 3;
    };

    /// Füllstand einer Zelle in Ladungen (Vierteln): Eine Ameise trägt etwa ¼ Zelle (Krümel ≈ 0,24 mm³).
    struct CellFill
    {
        static constexpr byte Full = 4;
    };

    /// So viele Zellen (im Array hintereinander) teilen sich eine Marke „hier liegt Duft“ (AntSystem::PherBlocks).
    static constexpr int PherBlock = 512;

    /// Größe und Lage des Voxel-Gitters. Gitter-Koordinate (x,y,z), y zeigt nach oben.
    struct GridInfo
    {
        static constexpr int ChunkSize = 32;

        int3 size;
        float cell = 0.0f;
        float3 origin;   // Weltposition der Ecke (0,0,0)
        int3 chunks;     // Anzahl Chunks pro Achse

        // Zweites Terrarium (Connect.h): Das Raster geht dann nach rechts (+X) weiter. Die Spalten gapLo..gapHi-1 sind die
        // Lücke zwischen den Gläsern; sie gelten überall als Glas, nur das Innere des Schlauchs ist begehbar.
        static constexpr int NoGap = 0x7FFFFFFF;
        int gapLo = NoGap, gapHi = NoGap;
        int tubeY = 0, tubeZ = 0, tubeR = 0; // Mitte und Innenradius des Schlauchs (Zellen)

        // Rundes Glas (SoilSettings::roundGlass): Glaszylinder um die Mitte des Rasters. Spalten außerhalb sind Glas
        // (InBounds false, Zellen Solid). Angesteckt steht rechts ein gleicher Zylinder.
        float roundR = 0.0f;    // Innenradius des Glases in Zellen, 0 = eckig
        int roundD2 = 0;        // (doppelter größter Abstand einer Zellmitte von der Achse)², 0 = eckig
        static constexpr float RimGap = 0.3f; // so weit liegen die äußersten Zellmitten mindestens vor dem Glas
        static constexpr int TubeReach = 8;   // so tief reicht der Schlauch durch die Rundung bis in den Zylinder (Zellen)

        bool Round() const { return roundD2 != 0; }
        /// Spalte (x, z) im Inneren eines Glaszylinders? (nur rund)
        bool InRound(int x, int z) const
        {
            int w = size.x;
            if (Connected()) { w = gapLo; if (x >= gapHi) x -= gapHi; }
            int dx = 2 * x + 1 - w, dz = 2 * z + 1 - size.z;
            return dx * dx + dz * dz <= roundD2;
        }
        /// Rund: Stück des Schlauchs zwischen dem Rasterrand (Lücke) und der gewölbten Glaswand?
        bool InReach(int x, int z) const
        {
            return Connected() && x >= gapLo - TubeReach && x < gapHi + TubeReach && z >= tubeZ - tubeR && z <= tubeZ + tubeR && !InRound(x, z);
        }
        /// Rund: Achse des Zylinders, in oder an dem x liegt (Zell-Koordinaten, Zellmitte = ganze Zahl).
        float2 Axis(float x) const
        {
            float w = (float)(Connected() ? gapLo : size.x);
            float lo = Connected() && x >= 0.5f * (float)(gapLo + gapHi) ? (float)gapHi : 0.0f;
            return float2(lo + 0.5f * (w - 1.0f), 0.5f * (float)(size.z - 1));
        }
        /// Rund: Richtung (x, z) von der Achse nach außen.
        float2 Outward(float x, float z) const
        {
            float2 d = float2(x, z) - Axis(x);
            float l = math::length(d);
            return l > 1e-4f ? d / l : float2(0.0f, -1.0f);
        }
        /// Rund: Punkt in derselben Richtung, depth Zellen vor der Glaswand.
        float2 OnRim(float x, float z, float depth) const { return Axis(x) + Outward(x, z) * (roundR - depth); }
        /// Rund: Spalte im Glas auf die nächste freie davor ziehen (freie bleiben).
        int3 PullIn(int3 p) const
        {
            if (InRound(p.x, p.z) || InGap(p.x) || InReach(p.x, p.z)) return p;
            float2 c = OnRim((float)p.x, (float)p.z, RimGap + 0.75f);
            return int3((int)math::round(c.x), p.y, (int)math::round(c.y));
        }
        /// Rund: Liegt der Würfel der Spalten x..x+1, z..z+1 genau auf der Glaswand (Zeichnen)?
        bool AtRim(int x, int z) const
        {
            if (!Round()) return false;
            int n = InRound(x, z) + InRound(x + 1, z) + InRound(x, z + 1) + InRound(x + 1, z + 1);
            return n > 0 && n < 4;
        }
        /// Rund: Weltpunkt waagerecht auf die Innenseite der Glaswand schieben.
        float3 ToRim(float3 w) const
        {
            float2 c = OnRim((w.x - origin.x) / cell - 0.5f, (w.z - origin.z) / cell - 0.5f, 0.0f);
            return float3(origin.x + (c.x + 0.5f) * cell, w.y, origin.z + (c.y + 0.5f) * cell);
        }
        /// Freie Zellen zwischen (x, z) und der nächsten Scheibe (0 = direkt am Glas).
        int WallDist(int x, int z) const
        {
            if (!Round()) return math::min(math::min(x - WallLo(x), WallHi(x) - 1 - x), math::min(z, size.z - 1 - z));
            float d = roundR - RimGap - math::length(float2((float)x, (float)z) - Axis((float)x));
            return d > 0.0f ? (int)d : 0;
        }
        /// Alle Zellen im Umkreis m (Würfel) sicher im Glas, also ohne Randprüfung lesbar? (ohne Schlauch)
        bool Clear(int3 c, int m) const
        {
            if (c.x - m < 0 || c.y - m < 0 || c.z - m < 0 || c.x + m >= size.x || c.y + m >= size.y || c.z + m >= size.z) return false;
            if (!Round()) return true;
            return InRound(c.x - m, c.z - m) && InRound(c.x + m, c.z - m) && InRound(c.x - m, c.z + m) && InRound(c.x + m, c.z + m);
        }
        /// Lage als Anteil von Breite und Tiefe (0..1, z = 0 ist vorne) in Zell-Koordinaten (x, z). Eckig: Anteil × (Größe − 1).
        /// Rund: das Rechteck wird auf die Kreisscheibe gedrückt, der Rand bleibt Rand. second = im angesteckten Glas.
        float2 PlaceXZ(float fx, float fz, bool second = false) const
        {
            int lo = second && Connected() ? gapHi : 0, w = Connected() ? (second ? size.x - gapHi : gapLo) : size.x;
            fx = math::saturate(fx); fz = math::saturate(fz);
            if (!Round()) return float2((float)lo + fx * (float)(w - 1), fz * (float)(size.z - 1));
            float u = 2.0f * fx - 1.0f, v = 2.0f * fz - 1.0f, r = roundR - RimGap - 0.75f;
            return Axis((float)lo) + float2(u * math::sqrt(1.0f - 0.5f * v * v), v * math::sqrt(1.0f - 0.5f * u * u)) * r;
        }

        /// Umkehrung von PlaceXZ im ersten Terrarium: Anteil 0..1 von Breite und Tiefe.
        float2 FracXZ(float x, float z) const
        {
            if (!Round()) return float2(math::saturate(x / (float)((Connected() ? gapLo : size.x) - 1)), math::saturate(z / (float)(size.z - 1)));
            const float r = roundR - RimGap - 0.75f, k = 2.0f * math::sqrt(2.0f);
            const float2 a = Axis(0.0f);
            const float X = (x - a.x) / r, Z = (z - a.y) / r, d = X * X - Z * Z;
            auto S = [](float v) { return math::sqrt(math::max(0.0f, v)); };
            const float u = 0.5f * (S(2.0f + d + k * X) - S(2.0f + d - k * X)), v = 0.5f * (S(2.0f - d + k * Z) - S(2.0f - d - k * Z));
            return float2(math::saturate(0.5f + 0.5f * u), math::saturate(0.5f + 0.5f * v));
        }

        bool Connected() const { return gapLo != NoGap; }
        bool InGap(int x) const { return x >= gapLo && x < gapHi; }
        /// Innenraum des Schlauchs (Zellen in der Lücke)?
        bool InTube(int3 p) const
        {
            if (!InGap(p.x) && !(Round() && InReach(p.x, p.z))) return false;
            int dy = p.y - tubeY, dz = p.z - tubeZ;
            return dy * dy + dz * dz <= tubeR * tubeR + tubeR;
        }
        /// Spalte (x, z) im Raster und nicht im Glas zwischen den Terrarien (Schlauch zählt als frei)?
        bool ColumnFree(int x, int z) const
        {
            if (x < 0 || z < 0 || x >= size.x || z >= size.z) return false;
            if (InGap(x)) return z >= tubeZ - tubeR && z <= tubeZ + tubeR;
            return !Round() || InRound(x, z) || InReach(x, z);
        }
        /// Spalte des Schlauchs (gilt als draußen, Sand bleibt dort nicht liegen)?
        bool TubeColumn(int x, int z) const { return (InGap(x) && ColumnFree(x, z)) || (Round() && InReach(x, z)); }
        /// 0 = erstes Terrarium, 1 = Schlauch, 2 = zweites Terrarium.
        int Zone(float x) const { return x < (float)gapLo ? 0 : x < (float)gapHi ? 1 : 2; }
        /// Seitenwände (x) des Terrariums, in oder an dem x liegt: Zellen WallLo..WallHi-1.
        int WallLo(int x) const { return Connected() && x >= (gapLo + gapHi) / 2 ? gapHi : 0; }
        int WallHi(int x) const { return Connected() && x < (gapLo + gapHi) / 2 ? gapLo : size.x; }
        /// Wohin muss man von `from` aus zuerst, um nach `to` zu kommen? Im selben Terrarium direkt, sonst zum Schlauch.
        float3 Toward(int3 from, float3 to) const
        {
            if (!Connected()) return to;
            int a = Zone((float)from.x), b = Zone(to.x);
            if (a == b) return to;
            bool right = b > a;
            float x = right ? (a == 0 && b >= 1 ? (float)gapLo + 2.0f : (float)gapHi + 2.0f)
                            : (a == 2 ? (float)gapHi - 3.0f : (float)gapLo - 3.0f);
            return float3(x, (float)tubeY, (float)tubeZ);
        }

        static GridInfo Create(int sx, int sy, int sz, float cell)
        {
            GridInfo g;
            g.size = int3(sx, sy, sz);
            g.cell = cell;
            g.origin = float3(-sx * cell * 0.5f, 0.0f, -sz * cell * 0.5f);
            g.chunks = (g.size + ChunkSize - 1) / ChunkSize;
            return g;
        }
        /// Rundes Glas mit der Grundfläche von sx × sz Zellen (Raster auf 8 gerundet, wie es Schlauch und Blöcke brauchen).
        static GridInfo CreateRound(int sx, int sy, int sz, float cell)
        {
            float in = math::sqrt((float)(sx * sz) / math::PI_F);
            int d = ((int)math::ceil(2.0f * (in + RimGap)) + 7) / 8 * 8;
            GridInfo g = Create(d, sy, d, cell);
            g.SetRound(in + RimGap);
            return g;
        }
        void SetRound(float r) { roundR = r; roundD2 = (int)(4.0f * (r - RimGap) * (r - RimGap)); }

        int CellCount() const { return size.x * size.y * size.z; }
        int ColumnCount() const { return size.x * size.z; }
        int ChunkCount() const { return chunks.x * chunks.y * chunks.z; }

        int Index(int3 p) const { return p.x + size.x * (p.y + size.y * p.z); }
        int Index(int x, int y, int z) const { return x + size.x * (y + size.y * z); }
        int Column(int3 p) const { return p.x + size.x * p.z; }

        int3 Coord(int index) const
        {
            int x = index % size.x;
            int t = index / size.x;
            int y = t % size.y;
            int z = t / size.y;
            return int3(x, y, z);
        }

        bool InBounds(int3 p) const
        {
            return p.x >= 0 && p.y >= 0 && p.z >= 0 && p.x < size.x && p.y < size.y && p.z < size.z &&
                   (p.x < gapLo || p.x >= gapHi || InTube(p)) && (roundD2 == 0 || InGap(p.x) || InRound(p.x, p.z) || InTube(p));
        }

        float3 Center(int3 p) const { return origin + (float3(p) + 0.5f) * cell; }

        int3 WorldToCell(float3 w) const { return int3(math::floor((w - origin) / cell)); }

        int ChunkIndex(int3 c) const { return c.x + chunks.x * (c.y + chunks.y * c.z); }
        int ChunkOf(int3 p) const { return ChunkIndex(p / ChunkSize); }

        /// Außerhalb des Gitters: Seiten und Boden sind Glas (fest), oben ist offen.
        bool IsGlass(int3 p) const { return !InBounds(p) && p.y < size.y; }
    };

    /// Schnittansicht: blendet von der Kameraseite her eine Schicht des Erdblocks aus.
    struct CutInfo
    {
        int side = 0;   // 0 = Kamera vorne (-Z), 1 = links (-X), 2 = hinten (+Z), 3 = rechts (+X), 4 = oben
        int depth = 0;  // so viele Zellen werden ausgeblendet (0 = aus)
        int topY = 0;   // für den Schnitt von oben: Höhe der Erdoberfläche (Zelle)
        const short* open = nullptr; // Öffnung vor dem Nest (NestWindow): Tiefe ab der Scheibe side in 1/OpenUnit Zelle, je [u + y * openU]
        int openU = 0;
        static constexpr int OpenUnit = 64;

        bool IsCut(int3 p, int3 size) const { return Behind(p, size) <= 0 || IsPlane(p, size); }

        /// Öffnung einer Spalte in der Tiefe d (Zellen). Je Spalte steht nur eine Tiefe fest, steile Wände wären darum in die
        /// Tiefe gezogene Leisten wie gehobeltes Holz. Der seitliche Versatz wechselt mit der Tiefe und bricht sie auf. Er nimmt
        /// nur Erde weg und bleibt in derselben Höhe: Kammern werden nicht verdeckt und behalten ihren Boden.
        static float OpenAt(const short* open, int openU, int u, int y, int d)
        {
            const short* row = open + (size_t)y * openU;
            const float own = row[u];
            const int edge = math::min(u, openU - 1 - u) - 2;
            if (edge <= 0) return own;
            const float a = u + math::min(1.0f, edge / 6.0f) * Ragged(d, y);
            const int i = math::clamp((int)a, 0, openU - 2);
            const float f = math::clamp(a - i, 0.0f, 1.0f);
            return math::max(own, row[i] + (row[i + 1] - row[i]) * f);
        }

        /// Weiches Rauschen -4..4 Zellen, wiederholt sich nach 64 Zellen.
        static float Ragged(int d, int y)
        {
            struct Table
            {
                float v[64 * 64];
                static float Dice(int a, int b)
                {
                    uint h = (uint)a * 374761393u + (uint)b * 668265263u + 9u;
                    h = (h ^ (h >> 13)) * 1274126177u;
                    return (float)((h ^ (h >> 16)) & 0xffff) / 32767.5f - 1.0f;
                }
                static float Soft(int a, int b, int s, int salt)
                {
                    const int n = 64 / s, i = a / s, j = b / s;
                    float x = (float)(a % s) / s, y = (float)(b % s) / s;
                    x = x * x * (3 - 2 * x); y = y * y * (3 - 2 * y);
                    auto at = [&](int k, int l) { return Dice((k % n) + salt, l % n); };
                    return (at(i, j) * (1 - x) + at(i + 1, j) * x) * (1 - y) + (at(i, j + 1) * (1 - x) + at(i + 1, j + 1) * x) * y;
                }
                Table() { for (int b = 0; b < 64; b++) for (int a = 0; a < 64; a++) v[a + 64 * b] = 2.7f * Soft(a, b, 8, 100) + 1.3f * Soft(a, b, 4, 300); }
            };
            static const Table t;
            return t.v[(d & 63) + 64 * (y & 63)];
        }

        /// So weit liegt die Zellmitte hinter der Öffnung (1/OpenUnit Zelle), 0 oder weniger = weggelassen. Ohne Öffnung sehr groß.
        int Behind(int3 p, int3 size) const
        {
            if (!open || side >= 4 || p.y < 0 || p.y >= size.y) return 1 << 24;
            const bool across = side == 0 || side == 2;
            const int u = across ? p.x : p.z, d = side == 0 ? p.z : side == 1 ? p.x : side == 2 ? size.z - 1 - p.z : size.x - 1 - p.x;
            if (u < 0 || u >= openU || d < 0) return 1 << 24;
            const int o = (int)OpenAt(open, openU, u, p.y, d);
            return o <= 0 ? 1 << 24 : d * OpenUnit + OpenUnit / 2 - o + Crumbs(p);
        }

        /// Wie Behind, aber senkrecht zur Bruchfläche gemessen. Wo sie steil abfällt, springt die Tiefe von Spalte zu Spalte
        /// um mehrere Zellen; ohne das zeigt das Mesh dort Rillen im Zellraster.
        float BehindSlanted(int3 p, int3 size) const
        {
            const int b = Behind(p, size);
            if (b > 32 * OpenUnit || b < -32 * OpenUnit) return (float)b;
            const int u = side == 0 || side == 2 ? p.x : p.z, d = side == 0 ? p.z : side == 1 ? p.x : side == 2 ? size.z - 1 - p.z : size.x - 1 - p.x;
            auto at = [&](int a, int y) { return OpenAt(open, openU, math::clamp(a, 0, openU - 1), math::clamp(y, 0, size.y - 1), d); };
            const float du = (at(u + 1, p.y) - at(u - 1, p.y)) * (0.5f / OpenUnit), dy = (at(u, p.y + 1) - at(u, p.y - 1)) * (0.5f / OpenUnit);
            return (float)b / math::sqrt(1.0f + math::min(du * du + dy * dy, 64.0f));
        }

        /// Schollen und Krümel der Bruchfläche in 1/OpenUnit Zelle, räumlich (wiederholt sich nach 64 Zellen): Auch steile Wände sind so rau.
        /// Glatt wirkten sie wie gebürstet. Nimmt fast nur Erde weg, damit nichts vor eine Kammer ragt.
        static int Crumbs(int3 p)
        {
            struct Table
            {
                signed char v[64 * 64 * 64];
                static float Dice(int a, int b, int c)
                {
                    uint h = (uint)a * 374761393u + (uint)b * 668265263u + (uint)c * 2246822519u + 77u;
                    h = (h ^ (h >> 13)) * 1274126177u;
                    h = (h ^ (h >> 15)) * 2654435761u;
                    return (float)((h >> 8) & 0xffff) / 65535.0f;
                }
                /// Fuge zwischen zwei Schollen: 1 genau dazwischen, 0 in der Scholle
                static float Joint(int x, int y, int z, int s, float width, int salt)
                {
                    const int n = 64 / s, i = x / s, j = y / s, k = z / s;
                    float one = 1e9f, two = 1e9f;
                    for (int c = -1; c <= 1; c++) for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++)
                    {
                        const int q = (i + a + n) % n + salt, r = (j + b + n) % n, t = (k + c + n) % n;
                        const float dx = (i + a + Dice(q, r, t)) * s - x, dy = (j + b + Dice(q, r, t + 90)) * s - y, dz = (k + c + Dice(q, r, t + 180)) * s - z;
                        const float l = math::sqrt(dx * dx + dy * dy + dz * dz);
                        if (l < one) { two = one; one = l; } else if (l < two) two = l;
                    }
                    return math::max(0.0f, 1.0f - (two - one) / width);
                }
                Table()
                {
                    for (int z = 0; z < 64; z++) for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++)
                    {
                        const float cut = 0.2f - 1.1f * Joint(x, y, z, 16, 4.0f, 0) - 0.8f * Joint(x, y, z, 8, 2.5f, 300) - 0.8f * Dice(x, y, z + 700);
                        v[x + 64 * (y + 64 * z)] = (signed char)(OpenUnit * math::max(cut, -1.95f));
                    }
                }
            };
            static const Table t;
            return t.v[(p.x & 63) + 64 * ((p.y & 63) + 64 * (p.z & 63))];
        }

        /// Ebener Schnitt (depth), ohne die Öffnung vor dem Nest.
        bool IsPlane(int3 p, int3 size) const
        {
            if (depth <= 0) return false;
            switch (side)
            {
                case 0: return p.z < depth;
                case 1: return p.x < depth;
                case 2: return p.z > size.z - 1 - depth;
                case 3: return p.x > size.x - 1 - depth;
                default: return p.y >= topY - depth; // waagerechter Schnitt: alles oberhalb wird ausgeblendet
            }
        }
    };
}
