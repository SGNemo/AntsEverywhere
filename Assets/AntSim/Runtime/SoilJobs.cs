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
        /// muss neu gezeichnet werden und die Physik schaut dort die nächsten Ticks genauer hin.
        /// </summary>
        public static void MarkChanged(in GridInfo grid, int3 p, NativeArray<byte> chunkDirty,
            NativeArray<byte> chunkActive, int activeTicks)
        {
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

        public static float Cohesion(float m)
        {
            // Trockene Erde hält kaum, feuchte Erde hält gut, sehr nasse wird matschig.
            float c = math.lerp(0.25f, 1.2f, math.smoothstep(0.05f, 0.35f, m));
            return c * (1f - 0.6f * math.smoothstep(0.8f, 1f, m));
        }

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
                    bool reverse = rng.NextBool();
                    for (int z = z0; z < z1; z++)
                    for (int k = x0; k < x1; k++)
                    {
                        int x = reverse ? (x1 - 1 - (k - x0)) : k;
                        Step(new int3(x, y, z));
                    }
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

        void Step(int3 q)
        {
            int i = grid.Index(q);
            byte t = cells[i];
            if (t == CellType.Air) return;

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
                    }
                }
                else
                {
                    int support = lateral + (Solid(q + new int3(0, 1, 0)) ? 1 : 0);
                    // Stabilität = Zusammenhalt (Feuchte) × Stütze durch Nachbarn
                    float st = SoilUtil.Cohesion(m) * (support + 0.5f) / p.supportNeeded;
                    float weak = math.saturate(1f - st);
                    float failChance = p.collapseRate * weak * weak * 4f;
                    if (support == 0) failChance = 0.3f; // hängt frei in der Luft

                    if (rng.NextFloat() < failChance)
                    {
                        stats[SoilStat.Collapses] = stats[SoilStat.Collapses] + 1;
                        Move(q, below, CellType.Loose);
                    }
                }
                return;
            }

            // Liegt auf: lose, trockene Körner rutschen diagonal nach unten ab (Schüttwinkel ~45°).
            // Sehr trockene Erde bröckelt an steilen Kanten ab und rieselt nach – wie echter Sand.
            bool crumbles = t == CellType.Soil && m < p.crumbleMoisture &&
                            rng.NextFloat() < p.collapseRate * 2f * (1f - m / p.crumbleMoisture);
            if ((t == CellType.Loose && m < p.slideMoisture) || crumbles)
            {
                int start = rng.NextInt(4);
                for (int k = 0; k < 4; k++)
                {
                    int dir = (start + k) & 3;
                    int3 d = dir == 0 ? new int3(1, 0, 0) : dir == 1 ? new int3(-1, 0, 0) : dir == 2 ? new int3(0, 0, 1) : new int3(0, 0, -1);
                    int3 side = q + d;
                    int3 sideBelow = side + new int3(0, -1, 0);
                    if (Air(side) && Air(sideBelow))
                    {
                        Move(q, sideBelow, CellType.Loose);
                        return;
                    }
                }
            }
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
            SoilUtil.MarkChanged(grid, from, chunkDirty, chunkActive, activeTicks);
            SoilUtil.MarkChanged(grid, to, chunkDirty, chunkActive, activeTicks);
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

            flux += Exchange(q + new int3(1, 0, 0), m);
            flux += Exchange(q + new int3(-1, 0, 0), m);
            flux += Exchange(q + new int3(0, 0, 1), m);
            flux += Exchange(q + new int3(0, 0, -1), m);
            flux += Exchange(q + new int3(0, -1, 0), m);

            int3 up = q + new int3(0, 1, 0);
            if (grid.InBounds(up))
            {
                int ui = grid.Index(up);
                if (cells[ui] != CellType.Air)
                {
                    float mu = moistureIn[ui];
                    flux += p.diffusion * (mu - m);
                    flux += p.gravityFlow * math.max(0f, mu - p.fieldCapacity) * (1f - m); // von oben nachsickern
                }
                else
                {
                    flux -= p.evaporation * m;                     // freie Oberfläche verdunstet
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

        float Exchange(int3 n, float m)
        {
            if (!grid.InBounds(n)) return 0f;
            int ni = grid.Index(n);
            if (cells[ni] == CellType.Air) return 0f;
            return p.diffusion * (moistureIn[ni] - m);
        }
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
