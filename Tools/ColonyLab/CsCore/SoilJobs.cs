using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    public static class SoilUtil
    {
        /// <summary>
        /// Merkt sich, dass sich eine Zelle geändert hat: Ihr Chunk (und an Chunk-Grenzen der Nachbar-Chunk)
        /// muss neu gezeichnet werden und die Physik schaut dort die nächsten Ticks genauer hin –
        /// und zwar nur in den Schichten, wo jetzt etwas rutschen oder einbrechen kann (chunkLayers).
        /// </summary>
        public static void MarkChanged(in GridInfo grid, int3 p, NativeArray<byte> chunkDirty,
            NativeArray<byte> chunkActive, NativeArray<uint> chunkLayers, NativeArray<byte> chunkWet,
            NativeArray<byte> columnDirty, int activeTicks)
        {
            MarkLayers(grid, p, chunkLayers);
            columnDirty[grid.Column(p)] = 1; // Höhenkarte dieser Spalte neu bestimmen
            MarkWet(grid, p, chunkWet);       // Feuchte dort beim nächsten Mal neu rechnen

            int3 c = p / GridInfo.ChunkSize;
            int3 local = p - c * GridInfo.ChunkSize;
            byte act = (byte)math.min(activeTicks, 255);

            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                // Nachbar-Chunk nur, wenn die Zelle an dessen Grenze liegt (bzw. darüber: Physik von oben).
                if (dx == -1 && local.x != 0) continue;
                if (dx == 1 && local.x != GridInfo.ChunkSize - 1) continue;
                if (dz == -1 && local.z != 0) continue;
                if (dz == 1 && local.z != GridInfo.ChunkSize - 1) continue;
                if (dy == -1 && local.y != 0) continue;
                if (dy == 1 && local.y != GridInfo.ChunkSize - 1) continue;

                int3 n = c + new int3(dx, dy, dz);
                if (math.any(n < 0) || math.any(n >= grid.chunks)) continue;
                int ni = grid.ChunkIndex(n);
                chunkDirty[ni] = 1;
                chunkActive[ni] = act;
            }

            // Über der Änderung kann jetzt etwas nachrutschen.
            int3 above = c + new int3(0, 1, 0);
            if (above.y < grid.chunks.y) chunkActive[grid.ChunkIndex(above)] = act;
        }

        /// <summary>
        /// Die Feuchte wird in kleinen Würfeln ("Bricks", 8 × 8 × 8 Zellen) verwaltet: nur Bricks, in denen
        /// sich etwas geändert hat, werden neu gerechnet (siehe MoistureJob).
        /// </summary>
        public const int WetBrick = 8;
        public static int3 WetBricks(in GridInfo g) => (g.size + WetBrick - 1) / WetBrick;
        public static int WetBrickCount(in GridInfo g) { int3 b = WetBricks(g); return b.x * b.y * b.z; }
        public static int WetIndex(in GridInfo g, int3 b) { int3 n = WetBricks(g); return b.x + n.x * (b.y + n.y * b.z); }
        public static int3 WetCoord(in GridInfo g, int i) { int3 n = WetBricks(g); return new int3(i % n.x, (i / n.x) % n.y, i / (n.x * n.y)); }

        /// <summary>Brick der Zelle p neu rechnen lassen – und den Nachbar-Brick, wenn p an dessen Rand liegt.</summary>
        public static void MarkWet(in GridInfo g, int3 p, NativeArray<byte> wet)
        {
            int3 b = p / WetBrick;
            int3 local = p - b * WetBrick;
            int3 n = WetBricks(g);
            wet[WetIndex(g, b)] = 1;
            if (local.x == 0 && b.x > 0) wet[WetIndex(g, b - new int3(1, 0, 0))] = 1;
            if (local.x == WetBrick - 1 && b.x < n.x - 1) wet[WetIndex(g, b + new int3(1, 0, 0))] = 1;
            if (local.y == 0 && b.y > 0) wet[WetIndex(g, b - new int3(0, 1, 0))] = 1;
            if (local.y == WetBrick - 1 && b.y < n.y - 1) wet[WetIndex(g, b + new int3(0, 1, 0))] = 1;
            if (local.z == 0 && b.z > 0) wet[WetIndex(g, b - new int3(0, 0, 1))] = 1;
            if (local.z == WetBrick - 1 && b.z < n.z - 1) wet[WetIndex(g, b + new int3(0, 0, 1))] = 1;
        }

        /// <summary>
        /// Schichten (y) je Chunk, die die Physik ansehen muss: eine unter der Änderung bis drei darüber
        /// (darüber kann etwas nachrutschen; der flache Schüttwinkel schaut 3 Zellen weit), auch im Nachbar-Chunk,
        /// wenn die Änderung höchstens 3 Zellen von dessen Rand entfernt ist.
        /// </summary>
        public static void MarkLayers(in GridInfo grid, int3 p, NativeArray<uint> chunkLayers)
        {
            for (int dz = -3; dz <= 3; dz += 3)
            for (int dx = -3; dx <= 3; dx += 3)
            {
                int x = p.x + dx, z = p.z + dz;
                if (x < 0 || z < 0 || x >= grid.size.x || z >= grid.size.z) continue;
                for (int y = math.max(0, p.y - 1); y <= math.min(grid.size.y - 1, p.y + 3); y++)
                {
                    int ci = grid.ChunkOf(new int3(x, y, z));
                    chunkLayers[ci] = chunkLayers[ci] | (1u << (y % GridInfo.ChunkSize));
                }
            }
        }

        public static float Cohesion(float m)
        {
            // Trockene Erde hält kaum, feuchte Erde hält gut, sehr nasse wird matschig.
            float c = math.lerp(0.25f, 1.2f, math.smoothstep(0.05f, 0.35f, m));
            return c * (1f - 0.6f * math.smoothstep(0.8f, 1f, m));
        }

        /// <summary>
        /// Gewölbe-Effekt: Über einer schmalen Öffnung stützt sich die Erde gegenseitig ab (wie ein Bogen),
        /// über einer breiten nicht. span = lichte Weite der Öffnung unter der Decke in Zellen (mm).
        /// </summary>
        public static float Arch(in SoilParams p, int span) => p.archStrength * math.pow(math.max(1, span), -p.archExponent);

        /// <summary>
        /// Lichte Weite der Luft direkt unter einer Decken-Zelle q: die schmalere Richtung (x oder z) zählt,
        /// denn ein langer, schmaler Gang trägt sich über seine Breite. Scheibe und Erde begrenzen die Öffnung.
        /// </summary>
        public static int SpanBelow(in GridInfo grid, NativeArray<byte> cells, int3 q, int maxSpan)
        {
            int3 b = q + new int3(0, -1, 0);
            int sx = 1 + Run(grid, cells, b, new int3(1, 0, 0), maxSpan) + Run(grid, cells, b, new int3(-1, 0, 0), maxSpan);
            if (sx <= 2) return sx;
            int sz = 1 + Run(grid, cells, b, new int3(0, 0, 1), maxSpan) + Run(grid, cells, b, new int3(0, 0, -1), maxSpan);
            return math.min(sx, sz);
        }

        static int Run(in GridInfo grid, NativeArray<byte> cells, int3 from, int3 d, int max)
        {
            int n = 0;
            int3 c = from + d;
            while (n < max && grid.InBounds(c) && cells[grid.Index(c)] == CellType.Air)
            {
                n++;
                c += d;
            }
            return n;
        }

        /// <summary>
        /// Standfestigkeit einer Erdzelle (≥ 1 = hält sicher, darunter bricht sie mit der Zeit ab):
        /// Zusammenhalt (Feuchte) × Stütze durch Nachbarn × Gewölbe über der Öffnung darunter.
        /// support = feste Nachbarn seitlich + darüber (0..5).
        /// </summary>
        public static float Strength(in SoilParams p, float m, int support, int span) =>
            Cohesion(m) * (support + 0.5f) / p.supportNeeded * Arch(p, span);

        /// <summary>
        /// Lesefunktion für das Ameisenverhalten: Wie standfest ist die Erde in Zelle q? 0 = bröckelt sofort, 1 = hält.
        /// Für eine Zelle mit Luft darunter zählt die Weite der Öffnung (Decke), sonst nur Feuchte und Nachbarn.
        /// Luft und lose Körner ergeben 0.
        /// </summary>
        public static float Stability(in GridInfo grid, in SoilParams p, NativeArray<byte> cells, NativeArray<float> moisture, int3 q)
        {
            if (!grid.InBounds(q)) return 1f;
            int i = grid.Index(q);
            if (cells[i] != CellType.Soil) return 0f;
            int support = 0;
            if (IsSolid(grid, cells, q + new int3(1, 0, 0))) support++;
            if (IsSolid(grid, cells, q + new int3(-1, 0, 0))) support++;
            if (IsSolid(grid, cells, q + new int3(0, 0, 1))) support++;
            if (IsSolid(grid, cells, q + new int3(0, 0, -1))) support++;
            if (IsSolid(grid, cells, q + new int3(0, 1, 0))) support++;
            int3 below = q + new int3(0, -1, 0);
            int span = grid.InBounds(below) && cells[grid.Index(below)] == CellType.Air ? SpanBelow(grid, cells, q, MaxSpan) : 1;
            return math.saturate(Strength(p, moisture[i], support, span));
        }

        public const int MaxSpan = 48;

        static bool IsSolid(in GridInfo grid, NativeArray<byte> cells, int3 q) =>
            grid.InBounds(q) ? cells[grid.Index(q)] != CellType.Air : grid.IsGlass(q);

        public static int MoistureBucket(byte type, float m)
        {
            if (type == CellType.Loose) return m < 0.35f ? 4 : 5;
            if (m < 0.2f) return 0;
            if (m < 0.45f) return 1;
            if (m < 0.7f) return 2;
            return 3;
        }
    }

    /// <summary>Hilfsfunktionen für einzelne Erdkrümel.</summary>
    public static class CrumbUtil
    {
        /// <summary>Anzahl offener Seiten einer Zelle (Glas zählt als geschlossen).</summary>
        public static int AirFaces(in GridInfo grid, NativeArray<byte> cells, int3 q)
        {
            int n = 0;
            for (int k = 0; k < 6; k++)
            {
                int3 d = k == 0 ? new int3(1, 0, 0) : k == 1 ? new int3(-1, 0, 0) : k == 2 ? new int3(0, 1, 0)
                       : k == 3 ? new int3(0, -1, 0) : k == 4 ? new int3(0, 0, 1) : new int3(0, 0, -1);
                int3 r = q + d;
                if (grid.InBounds(r) ? cells[grid.Index(r)] == CellType.Air : r.y >= grid.size.y) n++;
            }
            return n;
        }
    }

    /// <summary>Höchste feste Zelle je Spalte. Darüber ist "Oberfläche".</summary>
    [BurstCompile]
    public struct HeightMapJob : IJobParallelFor
    {
        public GridInfo grid;
        /// <summary>true = alle Spalten, sonst nur Spalten mit columnDirty = 1 (ergibt dasselbe, nur schneller).</summary>
        public bool all;
        [ReadOnly] public NativeArray<byte> cells;
        public NativeArray<byte> columnDirty;
        [WriteOnly] public NativeArray<int> heightMap;

        public void Execute(int col)
        {
            if (!all && columnDirty[col] == 0) return;
            columnDirty[col] = 0;
            int x = col % grid.size.x;
            int z = col / grid.size.x;
            int h = -1;
            for (int y = grid.size.y - 1; y >= 0; y--)
            {
                if (cells[grid.Index(x, y, z)] != CellType.Air)
                {
                    h = y;
                    break;
                }
            }
            heightMap[col] = h;
        }
    }

    /// <summary>
    /// Körnige Bodenphysik (zellulärer Automat, von unten nach oben):
    /// lose Körner fallen und rutschen seitlich ab (Schüttwinkel), schlecht gestützte Erde bricht ein.
    /// Feuchte Erde hält zusammen, trockene rieselt.
    /// </summary>
    [BurstCompile]
    public struct GrainPhysicsJob : IJob
    {
        public GridInfo grid;
        public SoilParams p;
        public Random rng;
        public bool fullSweep;
        public int activeTicks;

        public NativeArray<byte> cells;
        public NativeArray<float> moisture;
        public NativeArray<byte> chunkDirty;
        public NativeArray<byte> chunkActive;
        /// <summary>Je Chunk ein Bit pro Schicht: 1 = dort kann gerade etwas passieren.</summary>
        public NativeArray<uint> chunkLayers;
        public NativeArray<byte> chunkWet;
        public NativeArray<byte> columnDirty;
        /// <summary>
        /// Je Chunk ein Bit pro Schicht: 1 = beim letzten Ansehen war dort nichts zu tun (nur Luft und
        /// aufliegende, nicht zu trockene Erde). Jede Änderung setzt das chunkLayers-Bit, dann wird die Schicht
        /// wieder angesehen und das Bit neu bestimmt; Feuchte, die crumbleMoisture kreuzt, löscht es (MoistureWetJob).
        /// </summary>
        public NativeArray<uint> chunkAirLayers;
        public NativeArray<int> stats;

        public void Execute()
        {
            const int S = GridInfo.ChunkSize;
            for (int cy = 0; cy < grid.chunks.y; cy++)
            for (int cz = 0; cz < grid.chunks.z; cz++)
            for (int cx = 0; cx < grid.chunks.x; cx++)
            {
                int chunk = grid.ChunkIndex(new int3(cx, cy, cz));
                if (!fullSweep && chunkActive[chunk] == 0) continue;

                int y0 = cy * S, y1 = math.min(y0 + S, grid.size.y);
                int z0 = cz * S, z1 = math.min(z0 + S, grid.size.z);
                int x0 = cx * S, x1 = math.min(x0 + S, grid.size.x);

                for (int y = math.max(y0, 1); y < y1; y++)
                {
                    // Nur Schichten, in denen sich etwas geändert hat oder noch etwas wackelt.
                    // Alle 200 Ticks (fullSweep) wird alles angesehen, z. B. nach Feuchte-Änderungen.
                    uint bit = 1u << (y - y0);
                    if (!fullSweep && (chunkLayers[chunk] & bit) == 0) continue;
                    bool reverse = rng.NextBool();
                    // Ruhige Schicht, in der sich seitdem nichts geändert hat: da passiert nichts.
                    if ((chunkLayers[chunk] & bit) == 0 && (chunkAirLayers[chunk] & bit) != 0) continue;
                    bool busy = false, anyStep = false;
                    int below = grid.size.x; // Index-Abstand zur Zelle darunter
                    for (int z = z0; z < z1; z++)
                    {
                        int row = grid.Index(x0, y, z);
                        for (int k = x0; k < x1; k++)
                        {
                            int x = reverse ? (x1 - 1 - (k - x0)) : k;
                            int i = row + (x - x0);
                            byte t = cells[i];
                            // Schnellwege (ergeben genau dasselbe wie Step, nur ohne Umweg):
                            // Luft tut nichts; gewachsene, nicht zu trockene Erde, die aufliegt, bleibt liegen.
                            if (t == CellType.Air) continue;
                            if (t == CellType.Soil && cells[i - below] != CellType.Air && moisture[i] >= p.crumbleMoisture) continue;
                            anyStep = true;
                            busy |= Step(new int3(x, y, z));
                        }
                    }
                    if (busy) chunkLayers[chunk] = chunkLayers[chunk] | bit;
                    else chunkLayers[chunk] = chunkLayers[chunk] & ~bit;
                    if (anyStep) chunkAirLayers[chunk] = chunkAirLayers[chunk] & ~bit;
                    else chunkAirLayers[chunk] = chunkAirLayers[chunk] | bit;
                }
            }

            for (int c = 0; c < chunkActive.Length; c++)
                if (chunkActive[c] > 0) chunkActive[c] = (byte)(chunkActive[c] - 1);
        }

        bool Solid(int3 q)
        {
            if (!grid.InBounds(q)) return grid.IsGlass(q);
            return cells[grid.Index(q)] != CellType.Air;
        }

        bool Air(int3 q) => grid.InBounds(q) && cells[grid.Index(q)] == CellType.Air;

        int LateralSupport(int3 q)
        {
            int s = 0;
            if (Solid(q + new int3(1, 0, 0))) s++;
            if (Solid(q + new int3(-1, 0, 0))) s++;
            if (Solid(q + new int3(0, 0, 1))) s++;
            if (Solid(q + new int3(0, 0, -1))) s++;
            return s;
        }

        /// <summary>Ein Korn bzw. eine Erdzelle. Gibt true zurück, solange hier noch etwas passieren kann.</summary>
        bool Step(int3 q)
        {
            int i = grid.Index(q);
            byte t = cells[i];
            if (t == CellType.Air) return false;

            int3 below = q + new int3(0, -1, 0);
            float m = moisture[i];

            if (Air(below))
            {
                int lateral = LateralSupport(q);
                if (t == CellType.Loose)
                {
                    // Feuchte Krümel kleben an der Wand fest, wenn sie seitlich genug Halt haben.
                    // Trockene Körner fallen immer.
                    bool sticks = m > p.looseStickMoisture && lateral >= 2;
                    if (!sticks || rng.NextFloat() < 0.001f)
                    {
                        Move(q, below, CellType.Loose);
                        return true;
                    }
                    return false; // klebt fest (fällt nur ganz selten bei einem der regelmäßigen Gesamtdurchgänge)
                }

                int support = lateral + (Solid(q + new int3(0, 1, 0)) ? 1 : 0);
                // Stabilität = Zusammenhalt (Feuchte) × Stütze durch Nachbarn × Gewölbe (schmale Öffnung trägt besser)
                float st = SoilUtil.Cohesion(m) * (support + 0.5f) / p.supportNeeded;
                if (support > 0 && st * SoilUtil.Arch(p, SoilUtil.MaxSpan) < 1f) // sonst hält sie auch über der breitesten Öffnung
                    st *= SoilUtil.Arch(p, SoilUtil.SpanBelow(grid, cells, q, SoilUtil.MaxSpan));
                else
                    st *= SoilUtil.Arch(p, SoilUtil.MaxSpan);
                float weak = math.saturate(1f - st);
                float failChance = p.collapseRate * weak * weak * 4f;
                if (support == 0) failChance = 0.3f; // hängt frei in der Luft
                if (failChance <= 0f) return false; // hält sicher

                if (rng.NextFloat() < failChance)
                {
                    stats[SoilStat.Collapses] = stats[SoilStat.Collapses] + 1;
                    Move(q, below, CellType.Loose);
                }
                return true; // wackelt: weiter beobachten
            }

            // Liegt auf: lose Körner rutschen ab, wenn der Hang steiler ist als ihr Schüttwinkel.
            if (t == CellType.Loose) return Slide(q, m);

            // Sehr trockene Erde bröckelt an steilen Kanten ab und rieselt nach – wie echter Sand.
            if (t != CellType.Soil || m >= p.crumbleMoisture) return false;
            int start = rng.NextInt(4);
            for (int k = 0; k < 4; k++)
            {
                int3 d = Dir((start + k) & 3);
                int3 side = q + d;
                int3 sideBelow = side + new int3(0, -1, 0);
                if (Air(side) && Air(sideBelow))
                {
                    if (rng.NextFloat() < p.collapseRate * 2f * (1f - m / p.crumbleMoisture))
                        Move(q, sideBelow, CellType.Loose);
                    return true; // steile Kante: weiter beobachten
                }
            }
            return false;
        }

        static int3 Dir(int k) => k == 0 ? new int3(1, 0, 0) : k == 1 ? new int3(-1, 0, 0) : k == 2 ? new int3(0, 0, 1) : new int3(0, 0, -1);

        /// <summary>Wie viele Luftzellen liegen ab c senkrecht untereinander (höchstens max)? Glas/außen = 0.</summary>
        int Drop(int3 c, int max)
        {
            int n = 0;
            while (n < max && Air(c))
            {
                n++;
                c.y--;
            }
            return n;
        }

        /// <summary>
        /// Schüttwinkel loser Körner, abhängig von der Feuchte:
        /// trocken (unter slideMoisture) ~34° wie echter Sand, erdfeucht ~45° (Krümel haften aneinander),
        /// sehr nass (ab mudMoisture) wieder ~34° (Matsch fließt).
        /// Weil Zellen nur ganze Stufen kennen, wird der flache Winkel über 3 Zellen gemessen:
        /// 2 Stufen auf 3 Zellen = 33,7°. Rutscht ein Korn, rückt es eine Zelle zur Seite (und fällt danach).
        /// </summary>
        bool Slide(int3 q, float m)
        {
            bool flat = m < p.slideMoisture || m >= p.mudMoisture;
            int start = rng.NextInt(4);
            for (int k = 0; k < 4; k++)
            {
                int3 d = Dir((start + k) & 3);
                int3 side = q + d;
                int a1 = Drop(side, 2);
                if (a1 == 0) continue;
                int3 target;
                if (a1 >= 2) target = side + new int3(0, -1, 0); // mehr als 45°: rutscht diagonal ab
                // flacher Hang: Fällt das Gelände auf 3 Zellen um 3 oder mehr ab, ist es steiler als ~34°.
                else if (flat && Drop(q + 2 * d, 3) >= 1 && Drop(q + 3 * d, 3) >= 3) target = side;
                else continue;
                // Nicht jedes Korn rutscht sofort: so wirkt der Hang natürlicher statt treppenförmig.
                if (rng.NextFloat() < p.slideRate) Move(q, target, CellType.Loose);
                return true;
            }
            return false;
        }

        void Move(int3 from, int3 to, byte newType)
        {
            int a = grid.Index(from);
            int b = grid.Index(to);
            cells[b] = newType;
            moisture[b] = moisture[a];
            cells[a] = CellType.Air;
            moisture[a] = 0f;
            stats[SoilStat.Falls] = stats[SoilStat.Falls] + 1;
            SoilUtil.MarkChanged(grid, from, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
            SoilUtil.MarkChanged(grid, to, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
        }
    }

    /// <summary>
    /// Feuchtigkeit: gleicht sich zwischen Nachbarn aus, sickert nach unten und verdunstet an der Oberfläche.
    /// Die Flüsse sind paarweise symmetrisch, so geht kein Wasser verloren (außer durch Verdunstung).
    /// </summary>
    [BurstCompile]
    public struct MoistureJob : IJobParallelFor
    {
        public GridInfo grid;
        public SoilParams p;
        public float seconds;

        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<float> moistureIn;
        [ReadOnly] public NativeArray<int> initialHeight;
        /// <summary>1 = Brick neu rechnen (sonst ändert sich dort nichts, siehe MoistureWetJob).</summary>
        [ReadOnly] public NativeArray<byte> chunkWet;
        [NativeDisableParallelForRestriction, WriteOnly] public NativeArray<float> moistureOut;
        /// <summary>Je Brick: 0 = übersprungen, 1 = gerechnet, nichts geändert, 2 = geändert, 3 = geändert und Erde kreuzt crumbleMoisture.</summary>
        [WriteOnly] public NativeArray<byte> chunkResult;
        [NativeDisableParallelForRestriction] public NativeArray<byte> chunkDirty;

        /// <summary>
        /// Ein Brick (8³ Zellen) je Aufruf. Übersprungene Bricks hatten beim letzten Mal keine Änderung und seitdem
        /// hat sich in ihnen und an ihrem Rand nichts geändert – das Ergebnis wäre wieder genau dasselbe.
        /// </summary>
        public void Execute(int chunk)
        {
            if (chunkWet[chunk] == 0) { chunkResult[chunk] = 0; return; }
            int3 lo = SoilUtil.WetCoord(grid, chunk) * SoilUtil.WetBrick;
            int3 hi = math.min(lo + SoilUtil.WetBrick, grid.size);
            bool changed = false, crossed = false;
            for (int z = lo.z; z < hi.z; z++)
            for (int y = lo.y; y < hi.y; y++)
            for (int x = lo.x; x < hi.x; x++)
            {
                int i = grid.Index(x, y, z);
                float before = moistureIn[i];
                float nm = Cell(i, new int3(x, y, z));
                moistureOut[i] = nm;
                if (nm != before)
                {
                    changed = true;
                    // Erde wird so trocken, dass sie abbröckeln kann (oder wieder fester): Physik muss hinsehen.
                    if (cells[i] == CellType.Soil && (before < p.crumbleMoisture) != (nm < p.crumbleMoisture)) crossed = true;
                }
            }
            chunkResult[chunk] = (byte)(crossed ? 3 : changed ? 2 : 1);
        }

        float Cell(int i, int3 q)
        {
            byte t = cells[i];
            if (t == CellType.Air) return 0f;

            float m = moistureIn[i];
            float flux = 0f;

            flux += Exchange(t, q + new int3(1, 0, 0), m);
            flux += Exchange(t, q + new int3(-1, 0, 0), m);
            flux += Exchange(t, q + new int3(0, 0, 1), m);
            flux += Exchange(t, q + new int3(0, 0, -1), m);
            flux += Exchange(t, q + new int3(0, -1, 0), m);

            int3 up = q + new int3(0, 1, 0);
            if (grid.InBounds(up))
            {
                int ui = grid.Index(up);
                if (cells[ui] != CellType.Air)
                {
                    float mu = moistureIn[ui];
                    flux += Contact(t, cells[ui]) * p.diffusion * (mu - m);
                    flux += p.gravityFlow * math.max(0f, mu - p.fieldCapacity) * (1f - m); // von oben nachsickern
                }
                else
                {
                    flux -= p.evaporation * m;                     // freie Oberfläche verdunstet
                    // Ausgeworfene Krümel draußen trocknen an der Luft (Hügel werden krümelig und flacher).
                    if (t == CellType.Loose && q.y >= initialHeight[grid.Column(q)] - 2)
                        flux -= p.looseDrying * m;
                }
            }

            int3 down = q + new int3(0, -1, 0);
            if (grid.InBounds(down))
            {
                int di = grid.Index(down);
                if (cells[di] != CellType.Air)
                    flux -= p.gravityFlow * math.max(0f, m - p.fieldCapacity) * (1f - moistureIn[di]); // nach unten abgeben
            }

            float nm = math.saturate(m + flux * seconds);

            if (SoilUtil.MoistureBucket(t, nm) != SoilUtil.MoistureBucket(t, m))
                chunkDirty[grid.ChunkOf(q)] = 1;
            return nm;
        }

        float Exchange(byte t, int3 n, float m)
        {
            if (!grid.InBounds(n)) return 0f;
            int ni = grid.Index(n);
            byte tn = cells[ni];
            if (tn == CellType.Air) return 0f;
            return Contact(t, tn) * p.diffusion * (moistureIn[ni] - m);
        }

        /// <summary>Lose Krümel berühren sich nur punktweise: Wasser wandert zwischen ihnen viel langsamer (beidseitig gleich, nichts geht verloren).</summary>
        float Contact(byte a, byte b) => a == CellType.Loose || b == CellType.Loose ? p.looseContact : 1f;
    }

    [BurstCompile]
    public struct CopyFloatJob : IJobParallelFor
    {
        [ReadOnly] public NativeArray<float> src;
        [WriteOnly] public NativeArray<float> dst;
        public void Execute(int i) => dst[i] = src[i];
    }

    /// <summary>Übernimmt die neue Feuchte nur in den geänderten Bricks (statt alle 4 Mio. Zellen zu kopieren).</summary>
    [BurstCompile]
    public struct CopyChunksJob : IJobParallelFor
    {
        public GridInfo grid;
        [ReadOnly] public NativeArray<byte> chunkResult;
        [ReadOnly] public NativeArray<float> src;
        [NativeDisableParallelForRestriction, WriteOnly] public NativeArray<float> dst;

        public void Execute(int chunk)
        {
            if (chunkResult[chunk] < 2) return; // ohne Änderung ist die neue Feuchte gleich der alten
            int3 lo = SoilUtil.WetCoord(grid, chunk) * SoilUtil.WetBrick;
            int3 hi = math.min(lo + SoilUtil.WetBrick, grid.size);
            for (int z = lo.z; z < hi.z; z++)
            for (int y = lo.y; y < hi.y; y++)
            {
                int start = grid.Index(lo.x, y, z), end = start + (hi.x - lo.x);
                for (int i = start; i < end; i++) dst[i] = src[i];
            }
        }
    }

    /// <summary>
    /// Welche Bricks beim nächsten Feuchte-Schritt gerechnet werden: die, in denen sich die Feuchte
    /// gerade geändert hat, und ihre direkten Nachbarn (deren Randzellen lesen die geänderten Werte).
    /// Änderungen durch Graben/Rutschen kommen über SoilUtil.MarkChanged dazu.
    /// </summary>
    [BurstCompile]
    public struct MoistureWetJob : IJob
    {
        public GridInfo grid;
        [ReadOnly] public NativeArray<byte> chunkResult;
        public NativeArray<byte> chunkWet;
        /// <summary>Siehe GrainPhysicsJob.chunkAirLayers: Schichten mit trocken gewordener Erde wieder ansehen.</summary>
        public NativeArray<uint> chunkAirLayers;

        public void Execute()
        {
            for (int i = 0; i < chunkWet.Length; i++) chunkWet[i] = 0;
            int3 n = SoilUtil.WetBricks(grid);
            for (int i = 0; i < chunkResult.Length; i++)
            {
                if (chunkResult[i] < 2) continue;
                int3 c = SoilUtil.WetCoord(grid, i);
                if (chunkResult[i] == 3)
                {
                    int3 lo = c * SoilUtil.WetBrick;
                    int h = math.min(SoilUtil.WetBrick, grid.size.y - lo.y);
                    uint bits = ((1u << h) - 1u) << (lo.y % GridInfo.ChunkSize);
                    int ch = grid.ChunkOf(lo);
                    chunkAirLayers[ch] = chunkAirLayers[ch] & ~bits;
                }
                Wet(c, n);
                Wet(c + new int3(1, 0, 0), n); Wet(c + new int3(-1, 0, 0), n);
                Wet(c + new int3(0, 1, 0), n); Wet(c + new int3(0, -1, 0), n);
                Wet(c + new int3(0, 0, 1), n); Wet(c + new int3(0, 0, -1), n);
            }
        }

        void Wet(int3 c, int3 n)
        {
            if (math.any(c < 0) || math.any(c >= n)) return;
            chunkWet[SoilUtil.WetIndex(grid, c)] = 1;
        }
    }
}

namespace AntSim
{
    /// <summary>Durchschnittliche Feuchte aller Bodenzellen (für die Anzeige).</summary>
    [Unity.Burst.BurstCompile]
    public struct MoistureStatsJob : Unity.Jobs.IJob
    {
        [Unity.Collections.ReadOnly] public Unity.Collections.NativeArray<byte> cells;
        [Unity.Collections.ReadOnly] public Unity.Collections.NativeArray<float> moisture;
        public Unity.Collections.NativeArray<double> result; // [0] Summe, [1] Anzahl

        public void Execute()
        {
            double sum = 0;
            double n = 0;
            for (int i = 0; i < cells.Length; i++)
            {
                if (cells[i] == CellType.Air) continue;
                sum += moisture[i];
                n += 1;
            }
            result[0] = sum;
            result[1] = n;
        }
    }
}
