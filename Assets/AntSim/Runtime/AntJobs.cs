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
        public int3 nestEntrance;
        /// <summary>0..1: Wie viel Nest fehlt noch? Bei 0 hören die Ameisen auf zu graben (Grab-Stopp).</summary>
        public float digDemand;
        public CrowdGrid crowdGrid;

        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<int> crowd;
        /// <summary>Geplante Kammern: xyz = Mitte (Zelle), w = 1 wenn belegt.</summary>
        [ReadOnly] public NativeArray<float4> chambers;
        [ReadOnly] public NativeArray<float> moisture;
        [ReadOnly] public NativeArray<float> digPher;
        [ReadOnly] public NativeArray<float> trailPher;
        [ReadOnly] public NativeArray<float> buildPher;
        [ReadOnly] public NativeArray<int> heightMap;
        [ReadOnly] public NativeArray<int> initialHeight;

        public NativeArray<Ant> ants;
        public NativeArray<AntIntent> intents;

        public void Execute(int i)
        {
            Ant a = ants[i];
            var intent = new AntIntent { action = AntIntent.None, target = -1, moved = 0 };

            if (a.state == AntState.Unborn)
            {
                intents[i] = intent; // noch nicht geschlüpft
                return;
            }
            if (a.state == AntState.Carry) a.carryTime += dt;

            a.progress += p.antSpeed * a.pace * dt / (math.max(a.stepLength, 0.1f) * grid.cell);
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
            bool atSurface = AtSurface(c);
            // Heimweg: Ameisen merken sich, wo der Nesteingang liegt (Wegintegration) und laufen draußen dorthin zurück.
            float3 toNest = math.normalizesafe((float3)(nestEntrance - c));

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
                if (Openness(n, 1, 1f) < p.minClearance) continue; // zu eng für den Ameisenkörper (an der Scheibe darf sie anliegen)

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
                        // Bauduft: zu Stellen, wo frisch abgelegt wurde (so entstehen Hügel statt verstreuter Körner)
                        w *= 1f + p.buildFollow * buildPher[ni];
                    }
                }
                else
                {
                    // Riechen mit den Fühlern: Duft direkt vor den Füßen und etwa 3 mm voraus
                    float trailSmell = trailPher[ni] + 0.5f * SmellAhead(n, d, trailPher);
                    float digSmell = digPher[ni] + 0.5f * SmellAhead(n, d, digPher);
                    w *= 1f + p.trailFollow * trailSmell + p.digFollow * digSmell;
                    if (atSurface) w *= math.exp(p.homeBias * math.dot(dir, toNest)); // zurück zum Eingang
                    else
                    {
                        w *= math.exp(-p.downBias * dy); // im Nest: leicht nach unten
                        // Gedränge meiden: Wo schon viele stehen, gehen Neue lieber woanders hin
                        // (sonst sammeln sich bei vielen Ameisen alle am tiefsten Punkt).
                        w /= 1f + p.crowdAvoid * crowd[crowdGrid.Index(n)];
                    }
                    if (onTrail) w *= math.exp(-0.5f * p.downBias * dy);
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

        bool AtSurface(int3 c) => SoilUtil.AtSurface(grid, heightMap, initialHeight, c);

        /// <summary>Zählt freie Zellen im Würfel mit Radius r um c (ohne c selbst). Glas zählt mit glassWeight.</summary>
        float Openness(int3 c, int r, float glassWeight)
        {
            float n = 0;
            for (int dz = -r; dz <= r; dz++)
            for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++)
            {
                if (dx == 0 && dy == 0 && dz == 0) continue;
                int3 q = c + new int3(dx, dy, dz);
                if (grid.InBounds(q))
                {
                    if (cells[grid.Index(q)] == CellType.Air) n++;
                }
                else if (q.y >= grid.size.y)
                {
                    n++;
                }
                else if (q.y >= 0)
                {
                    n += glassWeight;
                }
            }
            return n;
        }

        float SmellAhead(int3 n, int3 d, NativeArray<float> field)
        {
            int3 q = n + d * 3;
            if (!grid.InBounds(q)) return 0f;
            return field[grid.Index(q)];
        }

        bool HasAirFace(int3 q) =>
            IsAirCell(q + new int3(1, 0, 0)) || IsAirCell(q + new int3(-1, 0, 0)) ||
            IsAirCell(q + new int3(0, 1, 0)) || IsAirCell(q + new int3(0, -1, 0)) ||
            IsAirCell(q + new int3(0, 0, 1)) || IsAirCell(q + new int3(0, 0, -1));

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
            if (digDemand <= 0f) return -1; // Nest ist groß genug für die Kolonie
            bool outside = AtSurface(c);

            // Grabfront erkennen: Ist es rundherum eng (Gang-Ende), wird viel gegraben, auf freier Fläche kaum.
            // So entstehen Gänge statt breiter Mulden. Die Scheibe zählt halb als Wand: Wie in einer echten
            // Ameisenfarm graben die Ameisen auch an ihr entlang, aber die Glaskante einer Höhle ist kein
            // "Gang-Ende" (sonst wächst an der Scheibe eine flache Riesenhöhle).
            // (Berechnet wird das unten erst, wenn überhaupt ein Korn in Frage kommt – spart Rechenzeit.)

            // Gedränge (Toffin et al. 2009): Wo viele Ameisen stehen, gräbt jede einzelne weniger.
            // Dadurch wachsen einzelne Ausbuchtungen davon – aus dem Hohlraum werden verzweigte Gänge.
            int crowdCount = crowd[crowdGrid.Index(c)];
            float crowdFactor = 1f / (1f + p.crowding * math.max(0, crowdCount - 1));
            float total = 0f;
            int chosen = -1;

            // Kammern (Lagerräume, Brutkammern): Liegt die Ameise an einer geplanten Kammer, darf sie dort
            // auch in die Breite graben – bis die flache, runde Kammer fertig ist.
            var nearChambers = new int4(-1, -1, -1, -1);
            int nearCount = 0;
            for (int k = 0; k < chambers.Length && nearCount < 4; k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0f) continue;
                float3 d = (float3)c - ch.xyz;
                if (math.abs(d.y) <= p.chamberHeight + 2f && math.lengthsq(d.xz) <= (p.chamberRadius + 2f) * (p.chamberRadius + 2f))
                    nearChambers[nearCount++] = k;
            }
            float chamberTotal = 0f;
            int chamberChosen = -1;

            // Körner direkt vor dem Kopf lösen (mit den Mandibeln, Nachbarzellen). Weil die Ameise
            // rundherum Platz braucht, werden die Gänge dabei etwa 3 mm breit – wie bei echten Lasius niger.
            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                if (dx == 0 && dy == 0 && dz == 0) continue;

                int3 n = c + new int3(dx, dy, dz);
                if (!grid.InBounds(n)) continue;
                int ni = grid.Index(n);
                byte t = cells[ni];
                if (t == CellType.Air) continue;
                // Draußen wird nicht gegraben (sonst entsteht ein Krater). Ausnahme: ein zugerutschter Eingang,
                // dort liegen lose Körner und es riecht nach Grabduft.
                if (outside && (t == CellType.Soil || digPher[ni] + digPher[ci] < 0.1f)) continue;
                // nur Körner, die frei liegen (mindestens eine offene Seite) – man gräbt von der Wand aus
                if (!HasAirFace(n)) continue;

                float3 dir = math.normalize(new float3(dx, dy, dz));
                float facing = math.dot(dir, a.heading);
                bool chamberCell = nearCount > 0 && InChamber(n, nearChambers, nearCount);
                if (facing < (chamberCell ? -0.2f : 0.4f)) continue; // nur was vor dem Kopf liegt, nicht seitlich oder hinten
                float localPher = 1f + p.digPheromoneBoost * math.max(digPher[ci], digPher[ni]);
                float prob = p.digChance * a.eagerness * localPher * DigMoistureFactor(moisture[ni]) * crowdFactor * digDemand;
                prob *= math.exp(p.forwardDig * facing); // genau vor dem Kopf am liebsten
                prob *= dy < 0 ? p.digDownBias : dy > 0 ? 0.5f : 1f;
                if (t == CellType.Loose) prob *= 1.5f;
                // Ameisen halten sich gern an Wänden (Thigmotaxis): nahe der Scheibe wird lieber gegraben,
                // deshalb laufen viele Gänge direkt am Glas entlang und sind von außen zu sehen.
                int glassDist = math.min(math.min(n.x, grid.size.x - 1 - n.x), math.min(n.z, grid.size.z - 1 - n.z));
                prob *= 1f + p.wallBoost * math.exp(-glassDist / 3f);

                if (chamberCell)
                {
                    chamberTotal += prob;
                    if (a.rng.NextFloat() * chamberTotal < prob) chamberChosen = ni;
                }
                else
                {
                    total += prob;
                    if (a.rng.NextFloat() * total < prob) chosen = ni;
                }
            }

            if (chosen < 0 && chamberChosen < 0) return -1;

            const float MaxTip = 60f;
            float chamberWeight = chamberTotal * p.chamberTip;
            float roll = a.rng.NextFloat();
            if (roll >= math.min(total * MaxTip + chamberWeight, 0.9f)) return -1; // klappt auch am engsten Gang-Ende nicht
            if (chosen < 0)
                return roll < math.min(chamberWeight, 0.9f) ? chamberChosen : -1;

            // Würfel 7 × 7 × 7 mm um die Ameise: Gang-Ende (eng) ~ 0,13, gerader Gang ~ 0,18,
            // breiter Schacht oder Kammer ~ 0,5 und mehr. Steile Kurve: vorne am Gang-Ende wird ein
            // Vielfaches gegraben, in weiten Räumen kaum – so bleiben Gänge etwa ameisenbreit.
            float open = Openness(c, 3, p.glassOpenness) / 342f;
            float tip = math.min(MaxTip, math.exp(p.tipSharpness * (0.3f - open)));
            float tunnelWeight = total * tip;
            if (roll >= math.min(tunnelWeight + chamberWeight, 0.9f)) return -1;
            if (chamberChosen < 0) return chosen;
            return a.rng.NextFloat() * (tunnelWeight + chamberWeight) < tunnelWeight ? chosen : chamberChosen;
        }

        /// <summary>Liegt q in einer der Kammern? Kammern sind flach: breit, aber nur wenige mm hoch.</summary>
        bool InChamber(int3 q, int4 near, int count)
        {
            for (int k = 0; k < count; k++)
            {
                float4 ch = chambers[near[k]];
                float3 d = (float3)q - ch.xyz;
                float r = p.chamberRadius, h = p.chamberHeight;
                if ((d.x * d.x + d.z * d.z) / (r * r) + d.y * d.y / (h * h) <= 1f) return true;
            }
            return false;
        }

        bool ShouldDrop(ref Ant a, int3 c, int ci)
        {
            bool belowSolid = c.y == 0 || cells[grid.Index(c + new int3(0, -1, 0))] != CellType.Air;
            if (!belowSolid) return false;
            if (c.y >= grid.size.y - 1) return false;

            float prob;
            bool atSurface = AtSurface(c);
            // Notlösung, wenn eine Trägerin ewig nicht hinausfindet. Im Nest erst sehr spät,
            // damit Gänge und Schacht nicht mit losem Sand zulaufen.
            if (atSurface ? a.carryTime > p.maxCarryTime : a.carryTime > 3f * p.maxCarryTime)
            {
                prob = 0.2f;
            }
            else
            {
                if (!atSurface)
                {
                    a.surfaceSteps = 0;
                    return false;
                }
                a.surfaceSteps++;
                if (a.surfaceSteps < p.minSurfaceSteps) return false; // erst ein Stück vom Eingang weg tragen

                // Nur auf festem, fast ebenem Grund ablegen – nicht an einer Lochkante, sonst rieselt das Korn zurück.
                int holes = 0;
                for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    int3 q = c + new int3(dx, -1, dz);
                    if (grid.InBounds(q) && cells[grid.Index(q)] == CellType.Air) holes++;
                }
                if (holes > 2) return false;

                int looseNear = 0;
                for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    int3 q = c + new int3(dx, -1, dz);
                    if (grid.InBounds(q) && cells[grid.Index(q)] == CellType.Loose) looseNear++;
                }

                // Khuong 2016: Ablegen wird wahrscheinlicher, je mehr Körner daliegen und je frischer der Bauduft ist.
                prob = p.dropChance * (1f + p.moundBoost * looseNear / 9f) * (1f + p.buildBoost * buildPher[ci])
                       / (1f + p.entranceAvoid * digPher[ci]);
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
        public NativeArray<float> buildPher;
        public NativeArray<byte> chunkDirty;
        public NativeArray<byte> chunkActive;
        public NativeArray<int> stats;
        [ReadOnly] public NativeArray<int> heightMap;
        [ReadOnly] public NativeArray<int> initialHeight;
        public NativeArray<float4> chambers;

        /// <summary>
        /// Neue Kammer planen: Echte Lasius-niger-Nester haben entlang der Gänge alle paar Zentimeter flache
        /// Kammern (für Brut und Vorräte). Ab und zu wird an einer frischen Grabstelle eine Kammer angelegt,
        /// wenn sie tief genug liegt und keine andere Kammer in der Nähe ist.
        /// </summary>
        void MaybePlanChamber(int3 dug, ref Ant a)
        {
            if (a.rng.NextFloat() >= p.chamberChance) return;
            int depth = initialHeight[grid.Column(dug)] - dug.y;
            if (depth < p.chamberMinDepth) return;
            if (dug.y < p.chamberHeight + 2) return;
            int free = -1;
            for (int k = 0; k < chambers.Length; k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0f) { if (free < 0) free = k; continue; }
                if (math.distance((float3)dug, ch.xyz) < p.chamberSpacing) return;
            }
            if (free < 0) return;
            float3 center = dug;
            // Nahe einer Scheibe wird die Kammer direkt ans Glas gelegt (wie in einer Ameisenfarm sichtbar).
            int gx = math.min(dug.x, grid.size.x - 1 - dug.x), gz = math.min(dug.z, grid.size.z - 1 - dug.z);
            if (math.min(gx, gz) <= 6)
            {
                if (gz <= gx) center.z = dug.z < grid.size.z / 2 ? 1f : grid.size.z - 2f;
                else center.x = dug.x < grid.size.x / 2 ? 1f : grid.size.x - 2f;
            }
            else if (a.rng.NextFloat() > 0.3f) return; // tief im Block seltener
            center.x = math.clamp(center.x, 1f, grid.size.x - 2f);
            center.z = math.clamp(center.z, 1f, grid.size.z - 2f);
            chambers[free] = new float4(center, 1f);
            stats[Stat.Chambers] = stats[Stat.Chambers] + 1;
        }

        /// <summary>
        /// Nach dem Graben: Bleibt daneben ein einzelner Erdkrümel stehen (fast rundherum Luft),
        /// bricht er ab und wird zu losem Sand – so entstehen keine löchrigen "Schwamm"-Wände.
        /// </summary>
        void LoosenCrumbs(int3 dug)
        {
            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int3 q = dug + new int3(dx, dy, dz);
                if (!grid.InBounds(q)) continue;
                int qi = grid.Index(q);
                if (cells[qi] != CellType.Soil) continue;
                if (CrumbUtil.AirFaces(grid, cells, q) >= 5)
                {
                    cells[qi] = CellType.Loose;
                    SoilUtil.MarkChanged(grid, q, chunkDirty, chunkActive, activeTicks);
                }
            }
        }

        public void Execute()
        {
            for (int i = 0; i < ants.Length; i++)
            {
                Ant a = ants[i];
                if (a.state == AntState.Unborn) continue;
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
                        int3 dug = grid.Coord(it.target);
                        SoilUtil.MarkChanged(grid, dug, chunkDirty, chunkActive, activeTicks);
                        LoosenCrumbs(dug);
                        MaybePlanChamber(dug, ref a);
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
                        // Bauduft an der Ablagestelle (Luftzellen rund um das neue Korn)
                        for (int k = 0; k < 5; k++)
                        {
                            int3 q = up + (k == 0 ? int3.zero : k == 1 ? new int3(1, 0, 0) : k == 2 ? new int3(-1, 0, 0) : k == 3 ? new int3(0, 0, 1) : new int3(0, 0, -1));
                            if (!grid.InBounds(q)) continue;
                            int qi = grid.Index(q);
                            buildPher[qi] = math.min(buildPher[qi] + p.buildDeposit, 5f);
                        }
                    }
                }

                // Trägerinnen legen eine Duftspur vom Nest bis zur Ablagestelle. Andere folgen ihr zurück zum Eingang.
                if (it.moved == 1 && a.state == AntState.Carry)
                {
                    int pi = grid.Index(a.prev);
                    float amount = SoilUtil.AtSurface(grid, heightMap, initialHeight, a.prev) ? 0.5f * p.trailDeposit : p.trailDeposit;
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

    /// <summary>Hilfsfunktionen für AntApplyJob.</summary>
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

    /// <summary>
    /// Bau in Stufen: Neue Arbeiterinnen schlüpfen nach und nach in der Gründungskammer.
    /// Läuft als Teil jedes Simulationsschritts, damit ein Nest mit derselben Nest-Nummer genau gleich wächst.
    /// </summary>
    [BurstCompile]
    public struct HatchJob : IJob
    {
        public GridInfo grid;
        public long tick;
        public long ticksPerHatch;
        public int startWorkers;
        public uint seed;
        public int3 fallback;
        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<float4> chambers;
        public NativeArray<Ant> ants;
        public NativeArray<int> stats;

        public void Execute()
        {
            int hatched = stats[Stat.Hatched];
            long target = math.min((long)ants.Length, startWorkers + tick / math.max(1L, ticksPerHatch));
            while (hatched < target)
            {
                var rng = new Random((seed * 747796405u + (uint)hatched * 2891336453u) | 1u);
                Ant a = ants[hatched];
                a.cell = a.prev = HatchCell(ref rng);
                a.state = AntState.Explore;
                a.progress = 0f;
                ants[hatched] = a;
                hatched++;
            }
            stats[Stat.Hatched] = hatched;
        }

        int3 HatchCell(ref Random rng)
        {
            float4 ch = chambers[0];
            for (int tries = 0; tries < 40; tries++)
            {
                var c = new int3((int)ch.x + rng.NextInt(-4, 5), (int)ch.y + rng.NextInt(-2, 3), (int)ch.z + rng.NextInt(-2, 5));
                if (grid.InBounds(c) && cells[grid.Index(c)] == CellType.Air) return c;
            }
            return fallback;
        }
    }

    /// <summary>Zählt, wie viele Ameisen in jeder 4-mm-Zelle stehen (für das Gedränge beim Graben).</summary>
    [BurstCompile]
    public struct CrowdCountJob : IJob
    {
        public CrowdGrid crowdGrid;
        [ReadOnly] public NativeArray<Ant> ants;
        public NativeArray<int> crowd;

        public void Execute()
        {
            for (int i = 0; i < crowd.Length; i++) crowd[i] = 0;
            for (int i = 0; i < ants.Length; i++)
            {
                if (ants[i].state == AntState.Unborn) continue;
                int k = crowdGrid.Index(ants[i].cell);
                crowd[k] = crowd[k] + 1;
            }
        }
    }

    /// <summary>
    /// Misst das gegrabene Nestvolumen: leere Zellen unterhalb der ursprünglichen Geländehöhe.
    /// Daraus ergibt sich, ob die Kolonie noch Platz braucht (Grab-Stopp).
    /// </summary>
    [BurstCompile]
    public struct NestVolumeJob : IJob
    {
        public GridInfo grid;
        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<int> initialHeight;
        public NativeArray<int> stats;

        public void Execute()
        {
            int volume = 0;
            for (int z = 0; z < grid.size.z; z++)
            for (int y = 0; y < grid.size.y; y++)
            for (int x = 0; x < grid.size.x; x++)
            {
                // die obersten 2 mm zählen nicht (Unebenheiten der Oberfläche)
                if (y < initialHeight[x + grid.size.x * z] - 2 && cells[grid.Index(x, y, z)] == CellType.Air) volume++;
            }
            stats[Stat.NestVolume] = volume;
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
        public float buildFactor;
        public NativeArray<float> digPher;
        public NativeArray<float> trailPher;
        public NativeArray<float> buildPher;

        public void Execute(int i)
        {
            float d = digPher[i] * digFactor;
            float t = trailPher[i] * trailFactor;
            float b = buildPher[i] * buildFactor;
            digPher[i] = d < 0.001f ? 0f : d;
            trailPher[i] = t < 0.001f ? 0f : t;
            buildPher[i] = b < 0.001f ? 0f : b;
        }
    }
}
