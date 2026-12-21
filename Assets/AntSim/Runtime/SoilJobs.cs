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
            NativeArray<byte> chunkActive, NativeArray<uint> chunkLayers, int activeTicks)
        {
            MarkLayers(grid, p, chunkLayers);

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
        [ReadOnly] public NativeArray<byte> cells;
        [WriteOnly] public NativeArray<int> heightMap;

        public void Execute(int col)
        {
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
                    bool busy = false;
                    for (int z = z0; z < z1; z++)
                    for (int k = x0; k < x1; k++)
                    {
                        int x = reverse ? (x1 - 1 - (k - x0)) : k;
                        busy |= Step(new int3(x, y, z));
                    }
                    if (busy) chunkLayers[chunk] = chunkLayers[chunk] | bit;
                    else chunkLayers[chunk] = chunkLayers[chunk] & ~bit;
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
            SoilUtil.MarkChanged(grid, from, chunkDirty, chunkActive, chunkLayers, activeTicks);
            SoilUtil.MarkChanged(grid, to, chunkDirty, chunkActive, chunkLayers, activeTicks);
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
        [WriteOnly] public NativeArray<float> moistureOut;
        [NativeDisableParallelForRestriction] public NativeArray<byte> chunkDirty;

        public void Execute(int i)
        {
            byte t = cells[i];
            if (t == CellType.Air)
            {
                moistureOut[i] = 0f;
                return;
            }

            int3 q = grid.Coord(i);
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
            moistureOut[i] = nm;

            if (SoilUtil.MoistureBucket(t, nm) != SoilUtil.MoistureBucket(t, m))
                chunkDirty[grid.ChunkOf(q)] = 1;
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
