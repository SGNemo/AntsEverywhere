using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Entscheidet für jede Ameise parallel (alle CPU-Kerne), wohin sie läuft und ob sie gräbt oder ablegt.
    /// Der Boden wird hier nur gelesen. Änderungen am Boden macht danach AntApplyJob nacheinander,
    /// damit sich zwei Ameisen nie um dasselbe Korn streiten.
    /// </summary>
    [BurstCompile]
    public struct AntDecideJob : IJobParallelFor
    {
        public GridInfo grid;
        public SimParams p;
        public float dt;

        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<float> moisture;
        [ReadOnly] public NativeArray<float> digPher;
        [ReadOnly] public NativeArray<float> trailPher;
        [ReadOnly] public NativeArray<int> heightMap;

        public NativeArray<Ant> ants;
        public NativeArray<AntIntent> intents;

        public void Execute(int i)
        {
            Ant a = ants[i];
            var intent = new AntIntent { action = AntIntent.None, target = -1, moved = 0 };

            if (a.state == AntState.Carry) a.carryTime += dt;

            a.progress += p.antSpeed * dt / (math.max(a.stepLength, 0.1f) * grid.cell);
            if (a.progress < 1f)
            {
                ants[i] = a;
                intents[i] = intent;
                return;
            }

            // Angekommen in a.cell.
            a.progress = 0f;
            intent.moved = 1;
            a.prev = a.cell;
            a.stepLength = 1f;

            int3 c = a.cell;
            int ci = grid.Index(c);

            if (a.state == AntState.Explore)
            {
                int digTarget = ChooseDigTarget(ref a, c, ci);
                if (digTarget >= 0)
                {
                    intent.action = AntIntent.Dig;
                    intent.target = digTarget;
                    a.stepLength = p.digDuration; // Graben kostet Zeit
                    ants[i] = a;
                    intents[i] = intent;
                    return;
                }
            }
            else if (ShouldDrop(ref a, c, ci))
            {
                intent.action = AntIntent.Drop;
                intent.target = ci;
                a.stepLength = 1.5f;
                ants[i] = a;
                intents[i] = intent;
                return;
            }

            // Nächste Zelle wählen (gewichtete Zufallswahl unter den 26 Nachbarn).
            float total = 0f;
            int3 best = c;
            float3 bestDir = a.heading;
            bool onTrail = trailPher[ci] > 0.05f;
            bool atSurface = a.state == AntState.Carry && AtSurface(c);

            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                if (dx == 0 && dy == 0 && dz == 0) continue;
                int3 d = new int3(dx, dy, dz);
                int3 n = c + d;
                if (!grid.InBounds(n)) continue;
                int ni = grid.Index(n);
                if (cells[ni] != CellType.Air) continue;

                Contacts(n, out int soilFaces, out int glassFaces);
                if (soilFaces + glassFaces == 0) continue; // Ameisen fliegen nicht

                float3 dir = math.normalize((float3)d);
                float w = soilFaces > 0 ? 1f : p.glassWalk;
                w *= math.exp(p.persistence * math.dot(dir, a.heading));

                if (a.state == AntState.Carry)
                {
                    if (!atSurface)
                    {
                        // im Nest: nach oben und der Spur nach raus
                        w *= math.exp(p.upBias * dy) * (1f + p.trailFollow * trailPher[ni]);
                    }
                    else
                    {
                        // draußen: auf dem Boden bleiben, nicht die Scheibe hochklettern
                        if (dy > 0) w *= 0.25f;
                        if (soilFaces == 0) w *= 0.2f;
                    }
                }
                else
                {
                    w *= 1f + p.trailFollow * trailPher[ni] + p.digFollow * digPher[ni];
                    if (onTrail) w *= math.exp(-p.downBias * dy);
                }

                total += w;
                if (a.rng.NextFloat() * total < w)
                {
                    best = n;
                    bestDir = dir;
                }
            }

            if (total > 0f)
            {
                a.cell = best;
                a.stepLength = math.length((float3)(best - c));
                float3 h = math.lerp(a.heading, bestDir, 0.35f) + a.rng.NextFloat3Direction() * 0.15f;
                a.heading = math.normalizesafe(h, bestDir);
            }
            else
            {
                // Eingeklemmt: kurz warten, AntApplyJob befreit sie notfalls.
                a.heading = a.rng.NextFloat3Direction();
            }

            ants[i] = a;
            intents[i] = intent;
        }

        bool AtSurface(int3 c) => SoilUtil.AtSurface(grid, heightMap, c);

        // Für die Grabfront zählt die Scheibe als offen – sonst würden Ameisen entlang des Glases Gräben ziehen.
        bool IsAirCell(int3 q) => grid.InBounds(q) ? cells[grid.Index(q)] == CellType.Air : q.y >= 0;

        bool IsSolid(int3 q)
        {
            if (!grid.InBounds(q)) return grid.IsGlass(q);
            return cells[grid.Index(q)] != CellType.Air;
        }

        void Contacts(int3 n, out int soilFaces, out int glassFaces)
        {
            soilFaces = 0;
            glassFaces = 0;
            Count(n + new int3(1, 0, 0), ref soilFaces, ref glassFaces);
            Count(n + new int3(-1, 0, 0), ref soilFaces, ref glassFaces);
            Count(n + new int3(0, 1, 0), ref soilFaces, ref glassFaces);
            Count(n + new int3(0, -1, 0), ref soilFaces, ref glassFaces);
            Count(n + new int3(0, 0, 1), ref soilFaces, ref glassFaces);
            Count(n + new int3(0, 0, -1), ref soilFaces, ref glassFaces);
        }

        void Count(int3 q, ref int soil, ref int glass)
        {
            if (grid.InBounds(q))
            {
                if (cells[grid.Index(q)] != CellType.Air) soil++;
            }
            else if (grid.IsGlass(q))
            {
                glass++;
            }
        }

        static float DigMoistureFactor(float m)
        {
            // trocken: hart und bröselig; mittel: ideal; nass: Matsch
            float wet = math.smoothstep(0.05f, 0.3f, m);
            float mud = math.smoothstep(0.75f, 0.95f, m);
            return 0.1f + 0.9f * wet * (1f - 0.7f * mud);
        }

        int ChooseDigTarget(ref Ant a, int3 c, int ci)
        {
            bool outside = AtSurface(c);

            // Grabfront erkennen: In einer Sackgasse (wenige offene Seiten) wird gegraben,
            // auf freier Fläche kaum. So entstehen Gänge statt breiter Mulden.
            int airFaces = 0;
            if (IsAirCell(c + new int3(1, 0, 0))) airFaces++;
            if (IsAirCell(c + new int3(-1, 0, 0))) airFaces++;
            if (IsAirCell(c + new int3(0, 1, 0))) airFaces++;
            if (IsAirCell(c + new int3(0, -1, 0))) airFaces++;
            if (IsAirCell(c + new int3(0, 0, 1))) airFaces++;
            if (IsAirCell(c + new int3(0, 0, -1))) airFaces++;
            float tip = airFaces <= 1 ? 3f : airFaces == 2 ? 1.5f : airFaces == 3 ? 0.4f : 0.1f;
            float total = 0f;
            int chosen = -1;

            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 0; dy++)  // nur seitlich und nach unten, nicht in die Decke
            for (int dx = -1; dx <= 1; dx++)
            {
                int manhattan = math.abs(dx) + math.abs(dy) + math.abs(dz);
                bool face = manhattan == 1;
                bool lowerEdge = dy == -1 && manhattan == 2;
                if (!face && !lowerEdge) continue;

                int3 n = c + new int3(dx, dy, dz);
                if (!grid.InBounds(n)) continue;
                int ni = grid.Index(n);
                byte t = cells[ni];
                if (t == CellType.Air) continue;
                // eigene Erdhügel draußen nicht wieder abtragen – außer ein Eingang ist zugerutscht (dort riecht es nach Grabduft)
                if (outside && t == CellType.Loose && digPher[ni] + digPher[ci] < 0.1f) continue;

                float localPher = 1f + p.digPheromoneBoost * math.max(digPher[ci], digPher[ni]);
                float prob = p.digChance * tip * localPher * DigMoistureFactor(moisture[ni]);
                prob *= math.exp(0.8f * math.dot(math.normalize(new float3(dx, dy, dz)), a.heading)); // eher nach vorne
                // Richtung: senkrecht nach unten am liebsten, schräg nach unten gern, seitlich weniger
                if (dy < 0) prob *= face ? p.digDownBias : 0.5f * p.digDownBias;
                else prob *= 0.6f;
                if (t == CellType.Loose) prob *= 1.5f;
                bool atGlass = n.x == 0 || n.z == 0 || n.x == grid.size.x - 1 || n.z == grid.size.z - 1;
                if (atGlass) prob *= p.wallBoost;

                total += prob;
                if (a.rng.NextFloat() * total < prob) chosen = ni;
            }

            if (chosen < 0) return -1;
            return a.rng.NextFloat() < math.min(total, 0.9f) ? chosen : -1;
        }

        bool ShouldDrop(ref Ant a, int3 c, int ci)
        {
            bool belowSolid = c.y == 0 || cells[grid.Index(c + new int3(0, -1, 0))] != CellType.Air;
            if (!belowSolid) return false;
            if (c.y >= grid.size.y - 1) return false;

            float prob;
            if (a.carryTime > p.maxCarryTime)
            {
                prob = 0.2f;
            }
            else
            {
                if (!AtSurface(c))
                {
                    a.surfaceSteps = 0;
                    return false;
                }
                a.surfaceSteps++;
                if (a.surfaceSteps < p.minSurfaceSteps) return false; // erst ein Stück vom Eingang weg tragen

                int looseNear = 0;
                for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    int3 q = c + new int3(dx, -1, dz);
                    if (grid.InBounds(q) && cells[grid.Index(q)] == CellType.Loose) looseNear++;
                }

                prob = p.dropChance * (1f + p.moundBoost * looseNear / 9f) / (1f + p.entranceAvoid * digPher[ci]);
            }

            return a.rng.NextFloat() < prob;
        }
    }

    /// <summary>
    /// Führt die Grab- und Ablege-Wünsche nacheinander aus, legt Duftspuren und befreit verschüttete Ameisen.
    /// </summary>
    [BurstCompile]
    public struct AntApplyJob : IJob
    {
        public GridInfo grid;
        public SimParams p;
        public int activeTicks;

        public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<AntIntent> intents;
        public NativeArray<byte> cells;
        public NativeArray<float> moisture;
        public NativeArray<float> digPher;
        public NativeArray<float> trailPher;
        public NativeArray<byte> chunkDirty;
        public NativeArray<byte> chunkActive;
        public NativeArray<int> stats;
        [ReadOnly] public NativeArray<int> heightMap;

        public void Execute()
        {
            for (int i = 0; i < ants.Length; i++)
            {
                Ant a = ants[i];
                AntIntent it = intents[i];

                if (it.action == AntIntent.Dig)
                {
                    if (cells[it.target] != CellType.Air)
                    {
                        cells[it.target] = CellType.Air;
                        a.carriedMoisture = moisture[it.target];
                        moisture[it.target] = 0f;
                        a.state = AntState.Carry;
                        a.surfaceSteps = 0;
                        a.carryTime = 0f;
                        a.grains++;
                        stats[Stat.Dug] = stats[Stat.Dug] + 1;
                        int ci = grid.Index(a.cell);
                        digPher[it.target] = math.min(digPher[it.target] + p.digDeposit, 5f);
                        digPher[ci] = math.min(digPher[ci] + 0.5f * p.digDeposit, 5f);
                        SoilUtil.MarkChanged(grid, grid.Coord(it.target), chunkDirty, chunkActive, activeTicks);
                    }
                }
                else if (it.action == AntIntent.Drop)
                {
                    int3 up = a.cell + new int3(0, 1, 0);
                    bool canStepUp = grid.InBounds(up) && cells[grid.Index(up)] == CellType.Air;
                    if (canStepUp && cells[it.target] == CellType.Air)
                    {
                        cells[it.target] = CellType.Loose;
                        moisture[it.target] = a.carriedMoisture;
                        a.state = AntState.Explore;
                        a.carryTime = 0f;
                        stats[Stat.Dropped] = stats[Stat.Dropped] + 1;
                        SoilUtil.MarkChanged(grid, a.cell, chunkDirty, chunkActive, activeTicks);
                        a.prev = up;
                        a.cell = up;
                        a.progress = 0f;
                    }
                }

                // Trägerinnen legen eine Duftspur vom Nest bis zur Ablagestelle. Andere folgen ihr zurück zum Eingang.
                if (it.moved == 1 && a.state == AntState.Carry)
                {
                    int pi = grid.Index(a.prev);
                    float amount = SoilUtil.AtSurface(grid, heightMap, a.prev) ? 0.5f * p.trailDeposit : p.trailDeposit;
                    trailPher[pi] = math.min(trailPher[pi] + amount, 5f);
                }

                // Verschüttet? Nach oben ausgraben.
                if (cells[grid.Index(a.cell)] != CellType.Air)
                {
                    int3 q = a.cell;
                    while (q.y < grid.size.y - 1 && cells[grid.Index(q)] != CellType.Air) q.y++;
                    a.cell = q;
                    a.prev = q;
                    a.progress = 0f;
                }

                ants[i] = a;
            }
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

    /// <summary>Duftstoffe verfliegen mit der Zeit.</summary>
    [BurstCompile]
    public struct PheromoneDecayJob : IJobParallelFor
    {
        public float digFactor;
        public float trailFactor;
        public NativeArray<float> digPher;
        public NativeArray<float> trailPher;

        public void Execute(int i)
        {
            float d = digPher[i] * digFactor;
            float t = trailPher[i] * trailFactor;
            digPher[i] = d < 0.001f ? 0f : d;
            trailPher[i] = t < 0.001f ? 0f : t;
        }
    }
}
