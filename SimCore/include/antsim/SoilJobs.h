// Portiert aus Assets/AntSim/Runtime/SoilJobs.cs (bitgleich, siehe SimCore/PORTING.md).
// SoilUtil und CrumbUtil stehen inline hier, die Jobs sind in src/SoilJobs.cpp.
#pragma once
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/SoilSettings.h"

namespace AntSim
{
    struct SoilUtil
    {
        /// Merkt sich, dass sich eine Zelle geändert hat: Ihr Chunk (und an Chunk-Grenzen der Nachbar-Chunk)
        /// muss neu gezeichnet werden und die Physik schaut dort die nächsten Ticks genauer hin –
        /// und zwar nur in den Schichten, wo jetzt etwas rutschen oder einbrechen kann (chunkLayers).
        static void MarkChanged(const GridInfo& grid, int3 p, NativeArray<byte> chunkDirty,
            NativeArray<byte> chunkActive, NativeArray<uint> chunkLayers, NativeArray<byte> chunkWet,
            NativeArray<byte> columnDirty, int activeTicks)
        {
            MarkLayers(grid, p, chunkLayers);
            columnDirty[grid.Column(p)] = 1; // Höhenkarte dieser Spalte neu bestimmen
            MarkWet(grid, p, chunkWet);       // Feuchte dort beim nächsten Mal neu rechnen

            int3 c = p / GridInfo::ChunkSize;
            int3 local = p - c * GridInfo::ChunkSize;
            byte act = (byte)math::min(activeTicks, 255);

            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                // Nachbar-Chunk nur, wenn die Zelle an dessen Grenze liegt (bzw. darüber: Physik von oben).
                if (dx == -1 && local.x != 0) continue;
                if (dx == 1 && local.x != GridInfo::ChunkSize - 1) continue;
                if (dz == -1 && local.z != 0) continue;
                if (dz == 1 && local.z != GridInfo::ChunkSize - 1) continue;
                if (dy == -1 && local.y != 0) continue;
                if (dy == 1 && local.y != GridInfo::ChunkSize - 1) continue;

                int3 n = c + int3(dx, dy, dz);
                if (math::any(n < 0) || math::any(n >= grid.chunks)) continue;
                int ni = grid.ChunkIndex(n);
                chunkDirty[ni] = 1;
                chunkActive[ni] = act;
            }

            // Gezeichnet wird mit weicher Dichte (SurfaceNetsJob): Eine Zelle verschiebt Punkte bis zwei Zellen weit. Bleibt der
            // Nachbar-Chunk alt, klafft an der Grenze ein eckiger Riss. Nur fürs Zeichnen, die Physik oben bleibt gleich.
            const int3 lo = math::max(p - int3(2, 3, 2), int3::zero()) / GridInfo::ChunkSize, hi = math::min(p + 2, grid.size - 1) / GridInfo::ChunkSize;
            for (int z = lo.z; z <= hi.z; z++)
            for (int y = lo.y; y <= hi.y; y++)
            for (int x = lo.x; x <= hi.x; x++)
                chunkDirty[grid.ChunkIndex(int3(x, y, z))] = 1;

            // Über der Änderung kann jetzt etwas nachrutschen.
            int3 above = c + int3(0, 1, 0);
            if (above.y < grid.chunks.y) chunkActive[grid.ChunkIndex(above)] = act;
        }

        /// Die Feuchte wird in kleinen Würfeln ("Bricks", 8 × 8 × 8 Zellen) verwaltet: nur Bricks, in denen
        /// sich etwas geändert hat, werden neu gerechnet (siehe MoistureJob).
        static constexpr int WetBrick = 8;
        static int3 WetBricks(const GridInfo& g) { return (g.size + WetBrick - 1) / WetBrick; }
        static int WetBrickCount(const GridInfo& g) { int3 b = WetBricks(g); return b.x * b.y * b.z; }
        static int WetIndex(const GridInfo& g, int3 b) { int3 n = WetBricks(g); return b.x + n.x * (b.y + n.y * b.z); }
        static int3 WetCoord(const GridInfo& g, int i) { int3 n = WetBricks(g); return int3(i % n.x, (i / n.x) % n.y, i / (n.x * n.y)); }

        /// Brick der Zelle p neu rechnen lassen – und den Nachbar-Brick, wenn p an dessen Rand liegt.
        static void MarkWet(const GridInfo& g, int3 p, NativeArray<byte> wet)
        {
            int3 b = p / WetBrick;
            int3 local = p - b * WetBrick;
            int3 n = WetBricks(g);
            wet[WetIndex(g, b)] = 1;
            if (local.x == 0 && b.x > 0) wet[WetIndex(g, b - int3(1, 0, 0))] = 1;
            if (local.x == WetBrick - 1 && b.x < n.x - 1) wet[WetIndex(g, b + int3(1, 0, 0))] = 1;
            if (local.y == 0 && b.y > 0) wet[WetIndex(g, b - int3(0, 1, 0))] = 1;
            if (local.y == WetBrick - 1 && b.y < n.y - 1) wet[WetIndex(g, b + int3(0, 1, 0))] = 1;
            if (local.z == 0 && b.z > 0) wet[WetIndex(g, b - int3(0, 0, 1))] = 1;
            if (local.z == WetBrick - 1 && b.z < n.z - 1) wet[WetIndex(g, b + int3(0, 0, 1))] = 1;
        }

        /// Schichten (y) je Chunk, die die Physik ansehen muss: eine unter der Änderung bis drei darüber
        /// (darüber kann etwas nachrutschen; der flache Schüttwinkel schaut 3 Zellen weit), auch im Nachbar-Chunk,
        /// wenn die Änderung höchstens 3 Zellen von dessen Rand entfernt ist.
        static void MarkLayers(const GridInfo& grid, int3 p, NativeArray<uint> chunkLayers)
        {
            for (int dz = -3; dz <= 3; dz += 3)
            for (int dx = -3; dx <= 3; dx += 3)
            {
                int x = p.x + dx, z = p.z + dz;
                if (!grid.ColumnFree(x, z)) continue;
                for (int y = math::max(0, p.y - 1); y <= math::min(grid.size.y - 1, p.y + 3); y++)
                {
                    int ci = grid.ChunkOf(int3(x, y, z));
                    chunkLayers[ci] = chunkLayers[ci] | (1u << (y % GridInfo::ChunkSize));
                }
            }
        }

        static float Cohesion(float m)
        {
            // Trockene Erde hält kaum, feuchte Erde hält gut, sehr nasse wird matschig.
            float c = math::lerp(0.25f, 1.2f, math::smoothstep(0.05f, 0.35f, m));
            return c * (1.0f - 0.6f * math::smoothstep(0.8f, 1.0f, m));
        }

        /// Gewölbe-Effekt: Über einer schmalen Öffnung stützt sich die Erde gegenseitig ab (wie ein Bogen),
        /// über einer breiten nicht. span = lichte Weite der Öffnung unter der Decke in Zellen (mm).
        static float Arch(const SoilParams& p, int span) { return p.archStrength * math::pow((float)math::max(1, span), -p.archExponent); }

        /// Lichte Weite der Luft direkt unter einer Decken-Zelle q: die schmalere Richtung (x oder z) zählt,
        /// denn ein langer, schmaler Gang trägt sich über seine Breite. Scheibe und Erde begrenzen die Öffnung.
        static int SpanBelow(const GridInfo& grid, NativeArray<byte> cells, int3 q, int maxSpan)
        {
            int3 b = q + int3(0, -1, 0);
            int sx = 1 + Run(grid, cells, b, int3(1, 0, 0), maxSpan) + Run(grid, cells, b, int3(-1, 0, 0), maxSpan);
            if (sx <= 2) return sx;
            int sz = 1 + Run(grid, cells, b, int3(0, 0, 1), maxSpan) + Run(grid, cells, b, int3(0, 0, -1), maxSpan);
            return math::min(sx, sz);
        }

        static int Run(const GridInfo& grid, NativeArray<byte> cells, int3 from, int3 d, int max)
        {
            int n = 0;
            int3 c = from + d;
            while (n < max && grid.InBounds(c) && cells[grid.Index(c)] == CellType::Air)
            {
                n++;
                c += d;
            }
            return n;
        }

        /// Standfestigkeit einer Erdzelle (≥ 1 = hält sicher, darunter bricht sie mit der Zeit ab):
        /// Zusammenhalt (Feuchte) × Stütze durch Nachbarn × Gewölbe über der Öffnung darunter.
        /// support = feste Nachbarn seitlich + darüber (0..5).
        static float Strength(const SoilParams& p, float m, int support, int span)
        {
            return Cohesion(m) * (support + 0.5f) / p.supportNeeded * Arch(p, span);
        }

        static constexpr int MaxSpan = 48;

        /// Lesefunktion für das Ameisenverhalten: Wie standfest ist die Erde in Zelle q? 0 = bröckelt sofort, 1 = hält.
        /// Für eine Zelle mit Luft darunter zählt die Weite der Öffnung (Decke), sonst nur Feuchte und Nachbarn.
        /// Luft und lose Körner ergeben 0.
        static float Stability(const GridInfo& grid, const SoilParams& p, NativeArray<byte> cells, NativeArray<float> moisture, int3 q)
        {
            if (!grid.InBounds(q)) return 1.0f;
            int i = grid.Index(q);
            if (cells[i] != CellType::Soil) return 0.0f;
            int support = 0;
            if (IsSolid(grid, cells, q + int3(1, 0, 0))) support++;
            if (IsSolid(grid, cells, q + int3(-1, 0, 0))) support++;
            if (IsSolid(grid, cells, q + int3(0, 0, 1))) support++;
            if (IsSolid(grid, cells, q + int3(0, 0, -1))) support++;
            if (IsSolid(grid, cells, q + int3(0, 1, 0))) support++;
            int3 below = q + int3(0, -1, 0);
            int span = grid.InBounds(below) && cells[grid.Index(below)] == CellType::Air ? SpanBelow(grid, cells, q, MaxSpan) : 1;
            return math::saturate(Strength(p, moisture[i], support, span));
        }

        static bool IsSolid(const GridInfo& grid, NativeArray<byte> cells, int3 q)
        {
            return grid.InBounds(q) ? cells[grid.Index(q)] != CellType::Air : grid.IsGlass(q);
        }

        /// Ist unter diesen 8 Zellen eine Luftzelle? (Air = 0, also: gibt es ein Null-Byte)
        static bool AnyAir8(const byte* c)
        {
            static_assert(CellType::Air == 0);
            uint64_t v; std::memcpy(&v, c, 8);
            return ((v - 0x0101010101010101ull) & ~v & 0x8080808080808080ull) != 0;
        }

        static int MoistureBucket(byte type, float m)
        {
            if (type == CellType::Loose) return m < 0.35f ? 4 : 5;
            if (m < 0.2f) return 0;
            if (m < 0.45f) return 1;
            if (m < 0.7f) return 2;
            return 3;
        }
    };

    /// Hilfsfunktionen für einzelne Erdkrümel.
    struct CrumbUtil
    {
        /// Anzahl offener Seiten einer Zelle (Glas zählt als geschlossen).
        static int AirFaces(const GridInfo& grid, NativeArray<byte> cells, int3 q)
        {
            int n = 0;
            for (int k = 0; k < 6; k++)
            {
                int3 d = k == 0 ? int3(1, 0, 0) : k == 1 ? int3(-1, 0, 0) : k == 2 ? int3(0, 1, 0)
                       : k == 3 ? int3(0, -1, 0) : k == 4 ? int3(0, 0, 1) : int3(0, 0, -1);
                int3 r = q + d;
                if (grid.InBounds(r) ? cells[grid.Index(r)] == CellType::Air : r.y >= grid.size.y) n++;
            }
            return n;
        }
    };

    /// Höchste feste Zelle je Spalte. Darüber ist "Oberfläche". (IJobParallelFor über Spalten)
    struct ANTSIM_API HeightMapJob
    {
        GridInfo grid;
        /// true = alle Spalten, sonst nur Spalten mit columnDirty = 1 (ergibt dasselbe, nur schneller).
        bool all = false;
        NativeArray<byte> cells;
        NativeArray<byte> columnDirty;
        NativeArray<int> heightMap;

        NativeArray<int> initialHeight;
        float3 shelter;  // Mitte (x, z) und Halbmesser² (y) eines Schutzbaus draußen (Erdmantel): darunter gilt als draußen
        void Execute(int col);
    };

    /// Körnige Bodenphysik (zellulärer Automat, von unten nach oben):
    /// lose Körner fallen und rutschen seitlich ab (Schüttwinkel), schlecht gestützte Erde bricht ein.
    /// Feuchte Erde hält zusammen, trockene rieselt. (IJob)
    struct ANTSIM_API GrainPhysicsJob
    {
        GridInfo grid;
        SoilParams p;
        Random rng;
        static constexpr int SweepTicks = 200; // so oft wird alles angesehen
        bool fullSweep = false;
        int activeTicks = 0;

        NativeArray<byte> cells;
        NativeArray<float> moisture;
        NativeArray<byte> chunkDirty;
        NativeArray<byte> chunkActive;
        /// Je Chunk ein Bit pro Schicht: 1 = dort kann gerade etwas passieren.
        NativeArray<uint> chunkLayers;
        NativeArray<byte> chunkWet;
        NativeArray<byte> columnDirty;
        /// Je Chunk ein Bit pro Schicht: 1 = beim letzten Ansehen war dort nichts zu tun (nur Luft und
        /// aufliegende, nicht zu trockene Erde). Siehe C#-Kommentar.
        NativeArray<uint> chunkAirLayers;
        NativeArray<int> stats;
        /// Füllstand je Zelle in Vierteln (optional; ohne = alles voll).
        NativeArray<byte> fill;

        void Execute();

        bool Solid(int3 q) const;
        bool Air(int3 q) const;
        int LateralSupport(int3 q) const;
        /// Ein Korn bzw. eine Erdzelle. Gibt true zurück, solange hier noch etwas passieren kann.
        bool Step(int3 q);
        static int3 Dir(int k) { return k == 0 ? int3(1, 0, 0) : k == 1 ? int3(-1, 0, 0) : k == 2 ? int3(0, 0, 1) : int3(0, 0, -1); }
        /// Wie viele Luftzellen liegen ab c senkrecht untereinander (höchstens max)? Glas/außen = 0.
        int Drop(int3 c, int max) const;
        /// Schüttwinkel loser Körner, abhängig von der Feuchte (siehe C#-Kommentar).
        bool Slide(int3 q, float m);
        void Move(int3 from, int3 to, byte newType);
    };

    /// Feuchtigkeit: gleicht sich zwischen Nachbarn aus, sickert nach unten und verdunstet an der Oberfläche.
    /// (IJobParallelFor über Bricks)
    struct ANTSIM_API MoistureJob
    {
        /// Kleinere Änderung je Schritt (5 s) gilt als Ruhe: der Brick bleibt, wie er ist.
        static constexpr float Quiet = 2e-6f;
        GridInfo grid;
        SoilParams p;
        float seconds = 0.0f;

        NativeArray<byte> cells;
        NativeArray<float> moistureIn;
        NativeArray<int> initialHeight;
        /// 1 = Brick neu rechnen, 2 = ist schon vorgerechnet (sonst ändert sich dort nichts, siehe MoistureWetJob).
        NativeArray<byte> chunkWet;
        NativeArray<float> moistureOut;
        /// Je Brick: 0 = übersprungen, 1 = gerechnet, nichts geändert, 2 = geändert, 3 = geändert und Erde kreuzt crumbleMoisture.
        NativeArray<byte> chunkResult;
        NativeArray<byte> chunkDirty;

        void Execute(int chunk);

        /// Vorarbeit zwischen zwei Feuchte-Schritten: fällige Bricks schon rechnen und merken (chunkWet = Ahead,
        /// Ergebnis in moistureOut/chunkResult). Ändert sich dort danach noch etwas, setzt MarkWet wieder 1 und der
        /// Schritt rechnet den Brick neu: das Ergebnis ist bitgleich, die Rechenzeit verteilt sich nur.
        static constexpr byte Ahead = 2;
        static constexpr byte Repaint = 4; // Bit in chunkResult, nur bis zum Schritt: Chunk neu zeichnen
        void Prepare(int chunk);
        byte Compute(int chunk) const;

        float Cell(int i, int3 q, bool& repaint) const;
        float Exchange(byte t, int3 n, float m) const;
        /// Lose Krümel berühren sich nur punktweise: Wasser wandert zwischen ihnen viel langsamer.
        float Contact(byte a, byte b) const { return a == CellType::Loose || b == CellType::Loose ? p.looseContact : 1.0f; }
    };

    /// (IJobParallelFor)
    struct CopyFloatJob
    {
        NativeArray<float> src;
        NativeArray<float> dst;
        void Execute(int i) { dst[i] = src[i]; }
    };

    /// Übernimmt die neue Feuchte nur in den geänderten Bricks. (IJobParallelFor über Bricks)
    struct ANTSIM_API CopyChunksJob
    {
        GridInfo grid;
        NativeArray<byte> chunkResult;
        NativeArray<float> src;
        NativeArray<float> dst;

        void Execute(int chunk);
    };

    /// Welche Bricks beim nächsten Feuchte-Schritt gerechnet werden: die, in denen sich die Feuchte
    /// gerade geändert hat, und ihre direkten Nachbarn. (IJob)
    struct ANTSIM_API MoistureWetJob
    {
        GridInfo grid;
        NativeArray<byte> chunkResult;
        NativeArray<byte> chunkWet;
        /// Siehe GrainPhysicsJob.chunkAirLayers: Schichten mit trocken gewordener Erde wieder ansehen.
        NativeArray<uint> chunkAirLayers;

        void Execute();
        void Wet(int3 c, int3 n);
    };

    /// Durchschnittliche Feuchte aller Bodenzellen (für die Anzeige), je Aufruf ein Achtel der Zellen. (IJob)
    struct ANTSIM_API MoistureStatsJob
    {
        NativeArray<byte> cells;
        NativeArray<float> moisture;
        static constexpr int Parts = 8;
        NativeArray<double> result; // je Teil Summe und Anzahl
        int part = 0;

        void Execute();
    };
}
