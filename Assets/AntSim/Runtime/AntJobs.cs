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
        public AntParams p;
        public float dt;
        public int3 nestEntrance;
        /// <summary>0..1: Wie viel Nest fehlt noch? Bei 0 hören die Ameisen auf, Gänge zu graben (Grab-Stopp).</summary>
        public float digDemand;
        /// <summary>0..1: Wie viel Tiefe fehlt dem Nest noch? Echte Nester sind nach wenigen Tagen tief, danach wachsen die Kammern.</summary>
        public float deepen;
        public CrowdGrid crowdGrid;
        [ReadOnly] public NativeArray<Brood> brood;

        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<int> crowd;
        [ReadOnly] public NativeArray<float4> chambers;
        [ReadOnly] public NativeArray<float4> shapes;
        [ReadOnly] public NativeArray<float> moisture;
        [ReadOnly] public NativeArray<float> digPher;
        [ReadOnly] public NativeArray<float> trailPher;
        [ReadOnly] public NativeArray<float> buildPher;
        [ReadOnly] public NativeArray<ushort> distOut;
        [ReadOnly] public NativeArray<ushort> distRest;
        [ReadOnly] public NativeArray<ushort> distBrood;
        [ReadOnly] public NativeArray<ushort> distPupa;
        [ReadOnly] public NativeArray<byte> exitMark;
        [ReadOnly] public NativeArray<int> heightMap;
        [ReadOnly] public NativeArray<int> initialHeight;

        /// <summary>Tempo-Faktor aus der Bewegungsschicht (AntMotion): Laufphasen, Stopps, Putzen, Begegnungen.</summary>
        [ReadOnly] public NativeArray<float> gait;

        /// <summary>Ernährung (Nutrition): Kropf und Vorrat je Ameise, Futterstellen. foodOn = 0: ohne Hunger.</summary>
        [ReadOnly] public NativeArray<AntFood> food;
        [ReadOnly] public NativeArray<float4> foodSources;
        /// <summary>Futterspur auf der Oberfläche (je Spalte x/z).</summary>
        [ReadOnly] public NativeArray<float> foodTrail;
        /// <summary>[0] = Anregung durch heimgekehrte Sammlerinnen, [1] = Hunger der Kolonie 0..1.</summary>
        [ReadOnly] public NativeArray<float> recruit;
        public byte foodOn;
        public float cropCapacity;

        public NativeArray<Ant> ants;
        public NativeArray<AntIntent> intents;

        const int ModeWork = 0, ModeCarry = 1, ModeRest = 2, ModeForage = 3, ModeBrood = 4;
        /// <summary>So lange (s) sucht eine Amme mit Puppe die Puppenkammer, dann legt sie sie im Nest ab.</summary>
        const float BroodCarryMax = 90f;
        const ushort Far = AntSystem.Far;

        public void Execute(int i)
        {
            Ant a = ants[i];
            var intent = new AntIntent { action = AntIntent.None, target = -1, moved = 0 };

            if (a.state == AntState.Unborn)
            {
                intents[i] = intent; // noch nicht geschlüpft
                return;
            }
            if (a.state == AntState.Queen)
            {
                // Die Königin bleibt in der Brutkammer. Ist die Brutkammer umgezogen (tiefer), läuft sie langsam hinterher.
                int qi = grid.Index(a.cell);
                if (distBrood[qi] != 0 && distBrood[qi] != Far)
                {
                    a.progress += p.antSpeed * a.pace * dt / (math.max(a.stepLength, 0.1f) * grid.cell);
                    if (a.progress >= 1f)
                    {
                        a.progress = 0f;
                        Arrive(ref a, ref intent, true, false);
                    }
                    ants[i] = a;
                }
                intents[i] = intent;
                return;
            }
            a.age += dt;
            if (a.state == AntState.Carry || a.state == AntState.Forage || a.state == AntState.BroodCarry) a.carryTime += dt;
            bool nurse = a.age < p.nurseAge;
            bool callow = a.age < p.callowAge; // frisch geschlüpft: noch hell und weich, bleibt bei der Brut

            // Arbeitsteilung (Reizschwelle): Reiz = Platzbedarf der Kolonie. Ruhende fangen mit
            // Wahrscheinlichkeit S² / (S² + Schwelle²) an zu graben, Gräberinnen hören mit fester Rate wieder auf.
            if (a.state == AntState.Rest && !callow)
            {
                float th = nurse ? p.nurseThreshold : a.threshold;
                float s2 = digDemand * digDemand;
                if (s2 > 0f && a.rng.NextFloat() < p.workRate * dt * s2 / (s2 + th * th))
                    a.state = AntState.Explore;
                // Futtersuche: Ältere gehen suchen (mehr, wenn die Kolonie hungert), heimgekehrte Sammlerinnen
                // regen weitere zum Mitgehen an, wer eine Futterstelle kennt, geht wieder hin.
                else if (StartForaging(ref a, i, nurse))
                {
                    a.state = AntState.Forage;
                    a.carryTime = 0f;
                    a.foodTrip = 0;
                }
            }
            if (a.state == AntState.Forage) Forage(ref a, i);
            // Zurück von draußen: sobald sie wieder im Nest ist, ruht sie (und verteilt dort ihren Kropf).
            if (a.state == AntState.Forage && Returning(a) && !AtSurface(a.cell))
            {
                a.state = AntState.Rest;
                if (a.foodTrip == 1) a.foodTrip = 2; // AntApplyJob zählt die Heimkehr (Rekrutierung)
            }
            if (a.state == AntState.Rest && distOut[grid.Index(a.cell)] == Far && distRest[grid.Index(a.cell)] == Far &&
                !AtSurface(a.cell) && a.rng.NextFloat() < 0.2f * dt)
                a.state = AntState.Explore; // eingeschlossen: freigraben statt ausruhen
            else if (a.state == AntState.Rest && AtSurface(a.cell) && a.rng.NextFloat() < 0.5f * dt)
                a.state = AntState.Explore; // draußen wird nicht geruht: zurück ins Nest, notfalls den Eingang freiräumen
            else if (a.state == AntState.Explore)
            {
                float stop = digDemand <= 0f ? 20f * p.stopRate : p.stopRate;
                if (a.rng.NextFloat() < stop * dt) a.state = AntState.Rest;
            }

            a.progress += p.antSpeed * a.pace * gait[i] * dt / (math.max(a.stepLength, 0.1f) * grid.cell);
            // Schnelle Ameisen schaffen mehrere Zellen pro Takt (draußen laufen Lasius bis ca. 4 cm/s).
            for (int step = 0; step < 3 && a.progress >= 1f; step++)
            {
                float prevLen = math.max(a.stepLength, 0.1f);
                float left = a.progress - 1f;
                Arrive(ref a, ref intent, nurse, callow, CropFill(i, a) >= 0.7f);
                if (intent.action != AntIntent.None) { a.progress = 0f; break; }
                a.progress = left * prevLen / math.max(a.stepLength, 0.1f);
            }
            if (a.progress >= 1f) a.progress = 0.99f;
            ants[i] = a;
            intents[i] = intent;
        }

        float CropFill(int i, in Ant a)
        {
            if (foodOn == 0 || i >= food.Length) return 0f;
            float sz = a.size > 0f ? a.size : 1f;
            return food[i].crop / math.max(1e-4f, cropCapacity * sz * sz * sz);
        }

        /// <summary>Geht eine ruhende Arbeiterin jetzt hinaus, Futter suchen?</summary>
        bool StartForaging(ref Ant a, int i, bool nurse)
        {
            if (nurse) return false;
            if (foodOn == 0) return a.age >= p.foragerAge && a.rng.NextFloat() < p.forageRate * dt;
            if (CropFill(i, a) > 0.4f) return false; // hat noch Futter zum Verteilen
            float hunger = recruit[1], excite = recruit[0];
            float rate;
            if (a.age >= p.foragerAge) rate = p.forageRate * (0.5f + p.hungerForage * hunger) + p.recruitRate * excite;
            // Innendienst: bei Hunger suchen auch Jüngere (junge Kolonie ohne alte Sammlerinnen), Heimkehrerinnen rekrutieren sie
            else rate = p.forageRate * hunger * hunger + p.recruitRate * excite * hunger;
            if (a.foodKnown != 0) rate += p.fidelityRate * (0.25f + hunger);
            return a.rng.NextFloat() < rate * dt;
        }

        /// <summary>Sammlerin: Kropf voll → heim; Futterstelle merken; leere Futterstelle vergessen.</summary>
        void Forage(ref Ant a, int i)
        {
            if (foodOn == 0) return;
            if (!AtSurface(a.cell)) return;
            if (a.foodTrip == 0 && CropFill(i, a) >= 0.6f) a.foodTrip = 1;
            if (i < food.Length && food[i].role == FoodRole.Drink && foodSources.Length > 0)
            {
                a.foodMem = (int3)foodSources[0].xyz;
                a.foodKnown = 1;
            }
            else if (a.foodKnown != 0 && a.foodTrip == 0)
            {
                int3 d = math.abs(a.cell - a.foodMem);
                bool empty = foodSources.Length == 0 || foodSources[0].w <= 0.01f || math.any((int2)foodSources[0].xz != a.foodMem.xz);
                if (d.x + d.z <= 3 && empty) a.foodKnown = 0; // nichts mehr da: vergessen, weiter suchen
            }
        }

        /// <summary>Sammlerin auf dem Heimweg (voller Kropf oder zu lange erfolglos gesucht)?</summary>
        bool Returning(in Ant a) =>
            a.foodTrip == 1 || a.carryTime >= p.forageTime * (a.foodKnown != 0 ? 2f : 1f);

        /// <summary>Angekommen in a.cell: graben, ablegen oder die nächste Zelle wählen.</summary>
        void Arrive(ref Ant a, ref AntIntent intent, bool nurse, bool callow, bool feeder = false)
        {
            // Angekommen in a.cell.
            intent.moved = 1;
            a.prev = a.cell;
            a.stepLength = 1f;

            int3 c = a.cell;
            int ci = grid.Index(c);

            if (a.state == AntState.Explore || a.state == AntState.Rest)
            {
                int digTarget = ChooseDigTarget(ref a, c, ci, a.state == AntState.Explore);
                if (digTarget >= 0)
                {
                    intent.action = AntIntent.Dig;
                    intent.target = digTarget;
                    // Graben kostet Zeit. Kleine Ameisen (wenig Tragkraft) brauchen für dieselbe Erde länger, große geht es schneller.
                    a.stepLength = p.digDuration * math.sqrt(8f / math.max(1, a.capacity));
                    return;
                }
            }
            else if (a.state == AntState.BroodCarry)
            {
                // Puppe in der Puppenkammer auf den Boden legen (oder nach langer Suche irgendwo im Nest)
                bool floor = c.y == 0 || cells[grid.Index(c + new int3(0, -1, 0))] != CellType.Air;
                if (floor && (BroodField(a)[ci] == 0 || (a.carryTime > BroodCarryMax && !AtSurface(c))))
                {
                    intent.action = AntIntent.DropBrood;
                    intent.target = ci;
                    a.stepLength = 2f;
                    return;
                }
            }
            else if (a.state == AntState.Forage || a.state == AntState.Queen) { }
            else if (ShouldDrop(ref a, c, ci))
            {
                intent.action = AntIntent.Drop;
                intent.target = ci;
                a.stepLength = 1.5f;
                return;
            }

            int mode = a.state == AntState.Carry ? ModeCarry : a.state == AntState.Rest || a.state == AntState.Queen ? ModeRest :
                       a.state == AntState.Forage ? ModeForage : a.state == AntState.BroodCarry ? ModeBrood : ModeWork;
            bool returning = mode == ModeForage && Returning(a);
            // Ammen verteilen sich auf Brutkammer (Königin, Eier, Larven) und Puppenkammer
            NativeArray<ushort> field = mode == ModeCarry || mode == ModeForage ? distOut : mode == ModeBrood ? BroodField(a) :
                                        nurse ? ((math.asuint(a.threshold) & 1u) == 0 || a.state == AntState.Queen ? distBrood : distPupa) :
                                        // Innendienst mit vollem Kropf bringt das Futter zu Ammen, Larven und Königin (Bewegungs-Thread)
                                        mode == ModeRest && feeder ? distBrood : distRest;
            int dHere = field[ci];
            bool home = mode == ModeRest && dHere == 0; // ruht schon in ihrer Kammer

            // Nächste Zelle wählen (gewichtete Zufallswahl unter den 26 Nachbarn).
            float total = 0f;
            int3 best = c;
            float3 bestDir = a.heading;
            bool onTrail = trailPher[ci] > 0.05f;
            bool atSurface = AtSurface(c);
            // Heimweg: Ameisen merken sich, wo der Nesteingang liegt (Wegintegration) und laufen draußen dorthin zurück.
            float3 toNest = math.normalizesafe((float3)(nestEntrance - c));
            // Futtersuche: Ziel ist die gemerkte Futterstelle, sonst das Futter, wenn sie es schon riecht.
            float3 toFood = float3.zero;
            float foodPull = 0f;
            bool nearFood = false;
            float trailHere = 0f;
            if (mode == ModeForage && atSurface && foodOn != 0)
            {
                trailHere = foodTrail[grid.Column(c)];
                bool hasSource = foodSources.Length > 0 && foodSources[0].w > 0.01f;
                float3 src = hasSource ? foodSources[0].xyz : float3.zero;
                if (!returning && a.foodKnown != 0)
                {
                    toFood = math.normalizesafe((float3)(a.foodMem - c));
                    foodPull = p.memoryFollow;
                }
                if (!returning && hasSource)
                {
                    float dist = math.length((src - (float3)c).xz);
                    if (dist < p.foodSmell)
                    {
                        toFood = math.normalizesafe(src - (float3)c);
                        foodPull = math.max(foodPull, 3f * (1f - dist / p.foodSmell) + 1f);
                        nearFood = dist <= 2.5f;
                    }
                }
            }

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
                w *= math.exp((home ? 0.3f : atSurface ? p.surfacePersistence : p.persistence) * math.dot(dir, a.heading));

                // Bekannter Weg (raus, zur Kammer, zur Brut): Ameisen kennen ihr Nest und nehmen meist den kürzesten Weg.
                int dn = field[ni];
                bool known = mode != ModeWork && !returning && dHere != Far && dn != Far;
                if (home)
                {
                    if (dn != 0) continue; // in der Kammer bleiben
                }
                else if (known && !atSurface)
                {
                    w *= math.exp(-p.navigate * math.clamp(dn - dHere, -3, 3));
                }

                if (mode == ModeCarry)
                {
                    if (!atSurface)
                    {
                        // im Nest: nach oben und der Spur nach raus (wenn der Weg noch nicht bekannt ist)
                        if (!known) w *= math.exp(p.upBias * dy) * (1f + p.trailFollow * trailPher[ni]);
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
                else if (mode == ModeForage)
                {
                    if (atSurface)
                    {
                        // draußen umherlaufen, auf dem Boden bleiben; satt oder nach forageTime zurück zum Eingang
                        if (dy > 0) w *= 0.3f;
                        if (soilFaces == 0) w *= 0.15f;
                        if (returning) w *= math.exp(3f * p.homeBias * math.dot(dir, toNest));
                        if (foodOn != 0)
                        {
                            float ft = foodTrail[grid.Column(n)];
                            if (returning) w *= 1f + 0.5f * p.foodTrailFollow * ft; // heim meist auf der eigenen Spur
                            else
                            {
                                // Rekrutierte folgen der Spur vom Nest weg zum Futter
                                w *= 1f + p.foodTrailFollow * ft;
                                if (trailHere > 0.05f && foodPull == 0f) w *= math.exp(1.5f * math.dot(dir, -toNest));
                                if (foodPull > 0f) w *= math.exp(foodPull * math.dot(dir, toFood));
                                if (nearFood && math.length(((float3)n - foodSources[0].xyz).xz) > 2.5f) w *= 0.05f; // am Tropfen bleiben, bis sie trinkt
                            }
                        }
                    }
                    else if (returning) w *= math.exp(-0.5f * dy);
                }
                else if (mode == ModeRest || mode == ModeBrood)
                {
                    if (atSurface) w *= math.exp(2f * p.homeBias * math.dot(dir, toNest)); // nach Hause
                    else if (!known) w *= math.exp(-0.5f * dy);                            // Weg unbekannt: nicht absteigen
                }
                else
                {
                    // Gräberin. Riechen mit den Fühlern: Duft direkt vor den Füßen und etwa 3 mm voraus
                    float trailSmell = trailPher[ni] + 0.5f * SmellAhead(n, d, trailPher);
                    float digSmell = digPher[ni] + 0.5f * SmellAhead(n, d, digPher);
                    w *= 1f + p.trailFollow * trailSmell + p.digFollow * digSmell;
                    if (atSurface) w *= math.exp(p.homeBias * math.dot(dir, toNest)); // zurück zum Eingang
                    else
                    {
                        w *= math.exp(-p.downBias * dy); // im Nest: leicht nach unten
                        // Gedränge meiden: Wo schon viele arbeiten, gehen Neue lieber woanders hin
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
                a.stepLength = math.length((float3)(best - c)) * (home ? p.restPause : 1f);
                float3 h = math.lerp(a.heading, bestDir, 0.35f) + a.rng.NextFloat3Direction() * 0.15f;
                a.heading = math.normalizesafe(h, bestDir);
            }
            else
            {
                // Eingeklemmt oder Ruhepause: kurz warten, AntApplyJob befreit sie notfalls.
                a.heading = a.rng.NextFloat3Direction();
                if (home) a.stepLength = p.restPause;
            }

        }

        bool AtSurface(int3 c) => AntUtil.AtSurface(grid, heightMap, initialHeight, c);

        /// <summary>Wohin trägt eine Amme ihr Stück Brut? Puppen in die Puppenkammer, Eier und Larven zur Königin.</summary>
        NativeArray<ushort> BroodField(in Ant a) =>
            a.broodItem >= 0 && a.broodItem < brood.Length && brood[a.broodItem].stage != Brood.Pupa ? distBrood : distPupa;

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

        bool IsAirIn(int3 q) => grid.InBounds(q) && cells[grid.Index(q)] == CellType.Air;

        bool IsAirCell(int3 q) => grid.InBounds(q) ? cells[grid.Index(q)] == CellType.Air : q.y >= 0;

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

        int GlassDist(int3 q) => math.min(math.min(q.x, grid.size.x - 1 - q.x), math.min(q.z, grid.size.z - 1 - q.z));

        /// <summary>
        /// Wo wird gegraben? Drei Arten von Grabstellen, in dieser Reihenfolge:
        /// 1. vorgezeichnete Ausgänge einer fertigen Kammer,
        /// 2. Kammern, die wachsen sollen (alle Richtungen, bis das flache Oval fertig ist),
        /// 3. Gang-Enden (nur Gräberinnen, nur wenn das Nest noch zu klein ist).
        /// Ruhende graben nur in ihrer eigenen Kammer (wird sie zu eng, machen sie sie selbst größer).
        /// </summary>
        int ChooseDigTarget(ref Ant a, int3 c, int ci, bool worker)
        {
            bool outside = AtSurface(c);
            bool tunnels = worker && digDemand > 0f;

            var nearChambers = new int4(-1, -1, -1, -1);
            int nearCount = 0;
            for (int k = 0; k < chambers.Length && nearCount < 4; k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0f) continue;
                float4 sh = shapes[k];
                float3 d = math.abs((float3)c - ch.xyz);
                if (d.x <= sh.x + 2f && d.y <= sh.y + 2f && d.z <= sh.z + 2f) nearChambers[nearCount++] = k;
            }
            if (!worker && nearCount == 0) return -1;

            // Gedränge (Toffin et al. 2009): Wo viele arbeiten, gräbt jede einzelne weniger.
            int crowdCount = crowd[crowdGrid.Index(c)];
            float crowdFactor = 1f / (1f + p.crowding * math.max(0, crowdCount - 1));
            bool nearGlass = GlassDist(c) <= 2;

            float total = 0f, chamberTotal = 0f, exitTotal = 0f;
            int chosen = -1, chamberChosen = -1, exitChosen = -1;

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
                if (outside && (t == CellType.Soil ||
                    (digPher[ni] + digPher[ci] < 0.1f && math.lengthsq((float2)(n.xz - nestEntrance.xz)) > p.entranceClear * p.entranceClear))) continue;
                // nur Körner, die frei liegen (mindestens eine offene Seite) – man gräbt von der Wand aus
                if (!HasAirFace(n)) continue;
                float moist = DigMoistureFactor(moisture[ni]);

                if (worker && exitMark[ni] != 0)
                {
                    float w = p.exitDig * moist * a.eagerness;
                    exitTotal += w;
                    if (a.rng.NextFloat() * exitTotal < w) exitChosen = ni;
                    continue;
                }
                if (worker && !outside && t == CellType.Loose)
                {
                    // Aufräumen: lose Körner im Nest (nachgerutschter Sand) werden bevorzugt hinausgetragen,
                    // so bleiben Gänge und der Eingang offen.
                    float w = p.clearDig * moist * a.eagerness;
                    chamberTotal += w;
                    if (a.rng.NextFloat() * chamberTotal < w) chamberChosen = ni;
                    continue;
                }
                if (nearCount > 0 && InChamber(n, nearChambers, nearCount))
                {
                    float w = p.chamberDig * moist * (dy > 0 ? 0.6f : 1f) * (worker ? a.eagerness : 0.3f);
                    chamberTotal += w;
                    if (a.rng.NextFloat() * chamberTotal < w) chamberChosen = ni;
                    continue;
                }
                if (!tunnels || outside) continue;

                float3 dir = math.normalize(new float3(dx, dy, dz));
                float facing = math.dot(dir, a.heading);
                if (facing < 0.4f) continue; // nur was vor dem Kopf liegt, nicht seitlich oder hinten
                // Grabduft (Khuong 2016): gegraben wird fast nur dort, wo kürzlich schon gegraben wurde (Gang-Spitzen).
                // Alte Gangwände riechen nicht mehr, dort entsteht nur selten ein neuer Seitengang.
                // Solange das Nest noch nicht tief ist, entstehen kaum Seitengänge: erst runter, dann in die Breite.
                float localPher = p.branchChance * (1f - 0.8f * deepen) + p.digPheromoneBoost * math.max(digPher[ci], digPher[ni]);
                float prob = p.digChance * a.eagerness * localPher * moist * crowdFactor * digDemand;
                prob *= math.exp(p.forwardDig * facing); // genau vor dem Kopf am liebsten
                // Neigung: echte Gänge laufen meist schräg nach unten, selten senkrecht, fast nie nach oben.
                float sl = dir.y - math.lerp(p.slope, p.deepSlope, deepen);
                prob *= math.exp(-sl * sl / p.slopeWidth);
                if (dy < 0 && n.y < p.bottomMargin) prob *= 0.05f; // nicht bis auf den Glasboden
                if (t == CellType.Loose) prob *= 1.5f;
                // Nicht in einen anderen Gang durchbrechen: Liegt kurz dahinter schon Hohlraum, wird selten weitergegraben
                // (sonst wird aus vielen Gängen ein Netz/Schwamm).
                int3 d1 = new int3(dx, dy, dz);
                if (IsAirIn(n + d1 * 2) || IsAirIn(n + d1 * 3)) prob *= p.mergeAvoid;
                // Ameisen halten sich gern an Wänden (Thigmotaxis): nahe der Scheibe wird lieber gegraben,
                // und wer an der Scheibe gräbt, bleibt an ihr (deshalb sieht man die Gänge von außen).
                int gd = GlassDist(n);
                prob *= 1f + p.wallBoost * math.exp(-gd / 3f);
                if (nearGlass) prob *= gd <= 2 ? p.glassStick : 1f / p.glassStick;

                total += prob;
                if (a.rng.NextFloat() * total < prob) chosen = ni;
            }

            float roll = a.rng.NextFloat();
            if (exitChosen >= 0 && roll < math.min(exitTotal, 0.9f)) return exitChosen;
            if (chamberChosen >= 0 && roll < math.min(chamberTotal, 0.9f)) return chamberChosen;
            if (chosen < 0) return -1;

            // Würfel 7 × 7 × 7 mm um die Ameise: Gang-Ende (eng) ~ 0,13, gerader Gang ~ 0,18,
            // breiter Schacht oder Kammer ~ 0,5 und mehr. Steile Kurve: vorne am Gang-Ende wird ein
            // Vielfaches gegraben, in weiten Räumen kaum – so bleiben Gänge etwa ameisenbreit.
            const float MaxTip = 60f;
            float open = Openness(c, 3, p.glassOpenness) / 342f;
            float tip = math.min(MaxTip, math.exp(p.tipSharpness * (TunnelWidthTarget(a, c) - open)));
            return a.rng.NextFloat() < math.min(total * tip, 0.9f) ? chosen : -1;
        }

        /// <summary>
        /// Wie weit ein Gang hier werden darf (Offenheit, ab der kaum noch weitergegraben wird). Echte Gänge sind
        /// verschieden breit: große Arbeiterinnen graben breitere (Nanitics enge), und jeder Gangabschnitt ist etwas
        /// anders (Bodenstelle, wer zuerst gegraben hat). 0,3 ≈ 2,8 mm.
        /// </summary>
        float TunnelWidthTarget(in Ant a, int3 c)
        {
            float sz = a.size > 0f ? a.size : 1f;
            // Abschnitte von ca. 1 cm: feste Abweichung je Ort (gleiche Nest-Nummer = gleiche Gänge)
            uint h = math.hash(c / 10);
            float local = ((h & 1023u) / 1023f - 0.5f) * 2f;
            return p.tunnelWidth + p.tunnelSizeWidth * (sz - 1f) + p.tunnelWidthSpread * local;
        }

        bool InChamber(int3 q, int4 near, int count)
        {
            for (int k = 0; k < count; k++)
                if (ChamberUtil.Inside(q, chambers[near[k]], shapes[near[k]])) return true;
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
            // Eingeschlossen (kein Weg nach draußen bekannt): Korn hier ablegen und freigraben statt ewig festzustecken.
            bool trapped = !atSurface && distOut[ci] == Far && a.carryTime > p.trappedDrop;
            if (trapped || (atSurface ? a.carryTime > p.maxCarryTime : a.carryTime > 3f * p.maxCarryTime))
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
                // nicht direkt neben dem Eingang ablegen, sonst rutscht der Hügel in den Schacht (Lasius bauen einen Ringwall)
                float2 fromEntrance = (float2)(c.xz - nestEntrance.xz);
                float far = math.smoothstep(p.entranceClear, 2f * p.entranceClear, math.length(fromEntrance));
                // Aushub liegt meist ungleichmäßig, eher auf einer Seite (Richtung fest je Nest)
                float dumpAng = (math.hash(nestEntrance) & 1023u) / 1023f * 2f * math.PI;
                float side = math.dot(math.normalizesafe(fromEntrance), new float2(math.cos(dumpAng), math.sin(dumpAng)));
                far *= math.saturate((1f + p.dumpSide * side) / (1f + p.dumpSide));
                if (far <= 0f || a.rng.NextFloat() > far) return false;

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
    /// Führt die Grab- und Ablege-Wünsche nacheinander aus, legt Duftspuren, plant neue Kammern
    /// und befreit verschüttete Ameisen.
    /// </summary>
    [BurstCompile]
    public struct AntApplyJob : IJob
    {
        public GridInfo grid;
        public AntParams p;

        /// <summary>Einziger Schreibzugriff auf den Boden: Korn nehmen / Korn ablegen.</summary>
        public SoilEdit soil;
        public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<AntIntent> intents;
        public NativeArray<float> digPher;
        public NativeArray<float> trailPher;
        public NativeArray<float> buildPher;
        public NativeArray<byte> exitMark;
        public NativeArray<int> stats;
        [ReadOnly] public NativeArray<int> heightMap;
        [ReadOnly] public NativeArray<int> initialHeight;
        public NativeArray<float4> chambers;
        public NativeArray<float4> shapes;
        /// <summary>Brut: getragene Puppen wandern mit ihrer Amme, abgelegte bleiben liegen.</summary>
        public NativeArray<Brood> brood;

        public float dt;
        public long tick;
        public byte foodOn;
        [ReadOnly] public NativeArray<AntFood> food;
        /// <summary>Futterspur je Spalte; wird hier gelegt und verfliegt hier.</summary>
        public NativeArray<float> foodTrail;
        /// <summary>[0] = Anregung durch Heimkehrerinnen, [1] = Hunger der Kolonie (für den nächsten Tick).</summary>
        public NativeArray<float> recruit;
        /// <summary>[0] = verlassenes Gang-Ende (Zellindex), an dem eine Kammer entstehen soll (NestFieldJob), -1 = keins.</summary>
        public NativeArray<int> tipRequest;

        bool InAnyChamber(int3 q)
        {
            for (int k = 0; k < chambers.Length; k++)
                if (ChamberUtil.Inside(q, chambers[k], shapes[k])) return true;
            return false;
        }

        /// <summary>
        /// Neue Kammer planen: Echte Lasius-niger-Nester haben entlang der Gänge alle paar Zentimeter flache
        /// Kammern (für Brut, Ruhe und Vorräte). Ab und zu wird an einer frischen Gang-Grabstelle eine Kammer
        /// angelegt, wenn sie tief genug liegt und keine andere Kammer in der Nähe ist. Haben ruhende Ameisen
        /// keinen Platz mehr, passiert das deutlich öfter. Neue Kammern sind erst klein (Stufe 0,5).
        /// </summary>
        void MaybePlanChamber(int3 dug, ref Random rng, bool atTip)
        {
            int resting = math.max(1, stats[AntStat.Resting]);
            float need = 1f + 8f * math.saturate(stats[AntStat.Homeless] / (float)resting);
            int depth = initialHeight[grid.Column(dug)] - dug.y;
            // Kammern eher in der Tiefe (dort liegt bei echten Nestern der meiste Hohlraum)
            float depthFrac = math.saturate(depth / math.max(1f, 0.8f * initialHeight[grid.Column(dug)]));
            if (!atTip && rng.NextFloat() >= p.chamberChance * need * (0.4f + 1.2f * depthFrac)) return;
            if (depth < p.chamberMinDepth) return;
            if (dug.y < p.bottomMargin * 0.5f + p.chamberHeight + 1) return;
            int free = -1;
            for (int k = 0; k < chambers.Length; k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0f) { if (free < 0) free = k; continue; }
                float3 d = (float3)dug - ch.xyz;
                d.y *= 2f; // übereinander brauchen Kammern weniger Abstand als nebeneinander
                if (math.length(d) < p.chamberSpacing) return;
            }
            if (free < 0) return;

            // Jede Kammer anders: meist mittelgroß, manchmal groß, tiefer etwas kleiner; verschieden hoch (4–8 mm)
            // und meist länglich (echte Kammern: bauchig bis langgezogen, García Ibarra 2023, Lasius neoniger).
            float u = rng.NextFloat();
            float r = math.lerp(p.chamberRadiusMin, p.chamberRadiusMax, u * u);
            if (rng.NextFloat() < 0.2f) r *= 1.4f;
            float soil = math.max(1f, initialHeight[grid.Column(dug)]);
            r *= 1.15f - 0.3f * math.saturate(depth / (0.8f * soil));
            // Höhe 4,4–7,6 mm (CT-Scans): größere Kammern sind auch dicker
            float halfH = math.clamp(p.chamberHeight * (0.55f + 0.05f * r) * rng.NextFloat(0.85f, 1.15f), 2.2f, 3.9f);
            float3 center = dug;
            float4 shape;
            bool glass = false;
            // Liegt die Grabstelle schon fast am Glas, wird die Kammer direkt ans Glas gelegt (dann sieht man sie).
            int gx = math.min(dug.x, grid.size.x - 1 - dug.x), gz = math.min(dug.z, grid.size.z - 1 - dug.z);
            if (math.min(gx, gz) <= 3)
            {
                glass = true;
                if (gz <= gx)
                {
                    center.z = dug.z < grid.size.z / 2 ? 1f : grid.size.z - 2f;
                    shape = new float4(r * rng.NextFloat(1f, 1.4f), halfH, r * 0.7f, 0.5f);
                }
                else
                {
                    center.x = dug.x < grid.size.x / 2 ? 1f : grid.size.x - 2f;
                    shape = new float4(r * 0.7f, halfH, r * rng.NextFloat(1f, 1.4f), 0.5f);
                }
            }
            else
            {
                shape = new float4(r * rng.NextFloat(1f, 1.4f), halfH, r * rng.NextFloat(0.65f, 0.95f), 0.5f);
            }
            center.x = math.clamp(center.x, 1f, grid.size.x - 2f);
            center.z = math.clamp(center.z, 1f, grid.size.z - 2f);
            // Kammer am Ende eines Gangs: meist nur ein weiterer Ausgang (sie liegt am Ende, nicht unterwegs)
            int exits = atTip ? (rng.NextFloat() < 0.4f ? 1 : 0) : 1 + (rng.NextFloat() < 0.5f ? 1 : 0) + (rng.NextFloat() < 0.2f ? 1 : 0);
            chambers[free] = new float4(center, 1f + exits + (glass ? 0.5f : 0f));
            shapes[free] = shape;
            stats[AntStat.Chambers] = stats[AntStat.Chambers] + 1;
            if (atTip) stats[AntStat.TipChambers] = stats[AntStat.TipChambers] + 1;
        }

        public void Execute()
        {
            float excite = recruit[0] * math.exp(-dt / math.max(1f, p.recruitTime));
            float hungerSum = 0f;
            int fed = 0, hungry = 0, recruits = 0, know = 0;
            float hunger = recruit[1];
            if (tipRequest[0] >= 0)
            {
                var trng = new Random(math.hash(new int2((int)tick, tipRequest[0])) | 1u);
                MaybePlanChamber(grid.Coord(tipRequest[0]), ref trng, true);
                tipRequest[0] = -1;
            }
            if (tick % 100 == 0) // Futterspur verfliegt
            {
                float f = math.pow(0.5f, 100f * dt / math.max(1f, p.foodTrailHalfLife));
                for (int k = 0; k < foodTrail.Length; k++)
                {
                    float v = foodTrail[k];
                    if (v != 0f) foodTrail[k] = v * f < 0.01f ? 0f : v * f;
                }
            }
            for (int i = 0; i < ants.Length; i++)
            {
                Ant a = ants[i];
                if (a.state == AntState.Unborn) continue;
                AntIntent it = intents[i];

                if (foodOn != 0 && a.state != AntState.Queen)
                {
                    float r = food[i].reserve;
                    hungerSum += 1f - r; fed++;
                    if (r < 0.25f) hungry++;
                    if (a.state == AntState.Forage && a.age < p.foragerAge) recruits++;
                    if (a.foodKnown != 0) know++;
                }
                // Heimgekehrte Sammlerin mit vollem Kropf: regt im Nest weitere zur Futtersuche an
                if (a.foodTrip == 2)
                {
                    a.foodTrip = 0;
                    excite += 1f;
                    stats[AntStat.FoodTrips] = stats[AntStat.FoodTrips] + 1;
                }
                // Auf dem Heimweg mit vollem Kropf legt sie eine Duftspur (mehr, wenn die Kolonie hungert)
                if (it.moved == 1 && a.state == AntState.Forage && a.foodTrip == 1 &&
                    AntUtil.AtSurface(grid, heightMap, initialHeight, a.prev))
                {
                    int col = grid.Column(a.prev);
                    foodTrail[col] = math.min(foodTrail[col] + p.foodTrailDeposit * (0.5f + hunger), 5f);
                }

                if (it.action == AntIntent.Dig)
                {
                    byte mark = exitMark[it.target];
                    int3 dugCell = grid.Coord(it.target);
                    bool chamberCell = mark == 0 && InAnyChamber(dugCell);
                    if (soil.TakeGrain(it.target, out float grainMoisture))
                    {
                        a.carriedMoisture = grainMoisture;
                        a.state = AntState.Carry;
                        a.surfaceSteps = 0;
                        a.carryTime = 0f;
                        a.grains++;
                        stats[AntStat.Dug] = stats[AntStat.Dug] + 1;
                        int ci = grid.Index(a.cell);
                        digPher[it.target] = math.min(digPher[it.target] + p.digDeposit, 5f);
                        digPher[ci] = math.min(digPher[ci] + 0.5f * p.digDeposit, 5f);
                        if (mark != 0)
                        {
                            // Vorgezeichneten Ausgang ein Stück weiterführen
                            exitMark[it.target] = 0;
                            int rem = mark >> 5;
                            int3 dir = AntUtil.DirFromIndex((mark & 31) - 1);
                            // Ausgänge nach oben (neuer Nesteingang) werden bis an die Oberfläche vorgezeichnet
                            bool up = dir.y > 0 && dugCell.y < initialHeight[grid.Column(dugCell)] - 1;
                            if (rem > 0 || up)
                            {
                                int3 next = dugCell + dir;
                                if (grid.InBounds(next))
                                {
                                    int nx = grid.Index(next);
                                    if (!soil.IsAir(next)) exitMark[nx] = (byte)((mark & 31) | ((up ? rem : rem - 1) << 5));
                                }
                            }
                        }
                        else if (!chamberCell)
                        {
                            MaybePlanChamber(dugCell, ref a.rng, false);
                        }
                    }
                    else if (mark != 0) exitMark[it.target] = 0;
                }
                else if (it.action == AntIntent.Drop)
                {
                    int3 up = a.cell + new int3(0, 1, 0);
                    bool canStepUp = soil.IsAir(up);
                    // Kein Platz über ihr? Dann zur Seite ausweichen.
                    for (int f = 0; f < 4 && !canStepUp; f++)
                    {
                        int3 side = a.cell + (f == 0 ? new int3(1, 0, 0) : f == 1 ? new int3(-1, 0, 0) : f == 2 ? new int3(0, 0, 1) : new int3(0, 0, -1));
                        if (soil.IsAir(side)) { up = side; canStepUp = true; }
                    }
                    if (canStepUp && soil.PlaceGrain(it.target, a.carriedMoisture))
                    {
                        a.state = AntState.Explore;
                        a.carryTime = 0f;
                        stats[AntStat.Dropped] = stats[AntStat.Dropped] + 1;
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

                else if (it.action == AntIntent.DropBrood)
                {
                    if (a.broodItem >= 0 && a.broodItem < brood.Length)
                    {
                        Brood b = brood[a.broodItem];
                        b.cell = a.cell;
                        b.carrier = 0;
                        brood[a.broodItem] = b;
                        stats[AntStat.BroodMoved] = stats[AntStat.BroodMoved] + 1;
                    }
                    a.broodItem = -1;
                    a.state = AntState.Rest;
                    a.carryTime = 0f;
                }

                // Trägerinnen legen eine Duftspur vom Nest bis zur Ablagestelle. Andere folgen ihr zurück zum Eingang.
                if (it.moved == 1 && a.state == AntState.Carry)
                {
                    int pi = grid.Index(a.prev);
                    float amount = AntUtil.AtSurface(grid, heightMap, initialHeight, a.prev) ? 0.5f * p.trailDeposit : p.trailDeposit;
                    trailPher[pi] = math.min(trailPher[pi] + amount, 5f);
                }

                // Verschüttet? Nach oben ausgraben.
                if (!soil.IsAir(a.cell))
                {
                    int3 q = a.cell;
                    while (q.y < grid.size.y - 1 && !soil.IsAir(q)) q.y++;
                    a.cell = q;
                    a.prev = q;
                    a.progress = 0f;
                }

                // Getragene Brut ist dort, wo die Amme ist.
                if (a.state == AntState.BroodCarry && a.broodItem >= 0 && a.broodItem < brood.Length)
                {
                    Brood b = brood[a.broodItem];
                    b.cell = a.cell;
                    brood[a.broodItem] = b;
                }

                ants[i] = a;
            }
            recruit[0] = excite;
            recruit[1] = fed > 0 ? hungerSum / fed : 0f;
            stats[AntStat.Hungry] = hungry;
            stats[AntStat.Satiety] = fed > 0 ? (int)math.round(100f * (1f - hungerSum / fed)) : 100;
            stats[AntStat.Recruits] = recruits;
            stats[AntStat.KnowFood] = know;
        }
    }

    /// <summary>Hilfsfunktionen des Ameisenverhaltens.</summary>
    public static class AntUtil
    {
        /// <summary>
        /// Ist eine Zelle draußen an der Oberfläche? Nicht draußen ist, wer Erde über sich hat (Gang)
        /// oder tiefer steht als das ursprüngliche Gelände (Schacht). Erdhügel aus abgelegten Körnern
        /// zählen zur Oberfläche, so verwechseln die Ameisen den Fuß eines Hügels nicht mit dem Nest.
        /// </summary>
        public static bool AtSurface(in GridInfo grid, NativeArray<int> heightMap, NativeArray<int> initialHeight, int3 c)
        {
            int col = grid.Column(c);
            if (c.y < heightMap[col]) return false; // Erde über dem Kopf
            return c.y >= initialHeight[col] - 2;
        }

        /// <summary>Richtung (eine der 26 Nachbarzellen) aus Index 0..26 (13 = keine).</summary>
        public static int3 DirFromIndex(int k) => new int3(k % 3 - 1, (k / 3) % 3 - 1, k / 9 - 1);
        public static int DirIndex(int3 d) => (d.x + 1) + 3 * (d.y + 1) + 9 * (d.z + 1);
    }

    /// <summary>
    /// Königin und Brut: Die Königin legt regelmäßig ein Ei in die Brutkammer. Ei → Larve → Puppe → Arbeiterin
    /// (Dauer im Zeitraffer, siehe AntSettings). Die frisch geschlüpfte Arbeiterin ist zuerst Amme.
    /// Läuft als Teil jedes Simulationsschritts, damit ein Nest mit derselben Nest-Nummer genau gleich wächst.
    /// </summary>
    [BurstCompile]
    public struct BroodJob : IJob
    {
        public GridInfo grid;
        public AntParams p;
        public long tick;
        public float dt;
        public long ticksPerEgg;
        public int startWorkers;
        public bool grows;
        public uint seed;
        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<float4> chambers;
        [ReadOnly] public NativeArray<float4> shapes;
        public NativeArray<Ant> ants;
        public NativeArray<Brood> brood;
        public NativeArray<int> stats;

        public void Execute()
        {
            // Brut-Platz b gehört zur Arbeiterin b + 1: aus dieser Brut schlüpft genau sie.
            int workers = ants.Length - 1;
            int maxBrood = math.min(workers, brood.Length);
            int died = stats[AntStat.Died], born = stats[AntStat.Born];

            if (grows)
            {
                // Arbeiterinnen leben nicht ewig (Zeitraffer). Stirbt eine, wird ihr Platz für neue Brut frei:
                // so gibt es in einer großen Kolonie immer Brut, Jungtiere und Ammen.
                for (int i = 1; i <= workers; i++)
                {
                    Ant a = ants[i];
                    if (a.state != AntState.Rest && a.state != AntState.Explore && a.state != AntState.Forage) continue;
                    uint h = math.hash(new uint2((uint)i, math.asuint(a.threshold))); // fest je Ameise
                    float life = p.workerLifespan * (1f + p.lifeSpread * ((h % 2001u) / 1000f - 1f));
                    if (a.age < life) continue;
                    a.state = AntState.Unborn;
                    a.broodItem = -1;
                    ants[i] = a;
                    died++;
                }

                // Die Königin legt alle hatchSeconds ein Ei, solange es freie Plätze gibt.
                long per = math.max(1L, ticksPerEgg);
                long due = tick / per - math.max(0L, tick - 20) / per;
                if (tick == 0) due = 0;
                Ant queen = ants[0];
                for (int b = 0; b < maxBrood && due > 0; b++)
                {
                    if (brood[b].stage != Brood.None || ants[b + 1].state != AntState.Unborn) continue;
                    var rng = new Random((seed * 747796405u + (uint)b * 2891336453u + (uint)tick * 97u) | 1u);
                    brood[b] = new Brood { cell = BroodCell(queen.cell, ref rng), stage = Brood.Egg, age = 0f, worker = b + 1 };
                    due--;
                }
            }

            int eggs = 0, larvae = 0, pupae = 0;
            int pk = math.clamp(stats[AntStat.PupaChamber], 0, chambers.Length - 1);
            float4 pupaCh = chambers[pk], pupaSh = shapes[pk];
            var moveRng = new Random((seed ^ (uint)(tick * 0x9E3779B1L)) | 1u);
            for (int b = 0; b < maxBrood; b++)
            {
                Brood br = brood[b];
                if (br.stage == Brood.None) continue;
                // Getragen? Trägt die Amme sie noch (oder hat sie sie schon abgelegt)?
                if (br.carrier > 0)
                {
                    Ant c = ants[br.carrier];
                    if (c.state != AntState.BroodCarry || c.broodItem != b) br.carrier = 0;
                }
                // Brut umlagern: Puppen in die Puppenkammer, Eier und Larven zur Königin in die Brutkammer
                // (zieht die Brutkammer um, wandert die Brut mit).
                else if (moveRng.NextFloat() < p.broodMoveRate * dt &&
                         (br.stage == Brood.Pupa ? pupaCh.w > 0f && !ChamberUtil.Inside(br.cell, pupaCh, pupaSh)
                                                 : !ChamberUtil.Inside(br.cell, chambers[0], shapes[0])))
                {
                    int carrier = FindNurse(br.cell);
                    if (carrier > 0)
                    {
                        Ant c = ants[carrier];
                        c.state = AntState.BroodCarry;
                        c.broodItem = b;
                        c.carryTime = 0f;
                        ants[carrier] = c;
                        br.carrier = carrier;
                        br.cell = c.cell;
                    }
                }
                br.age += dt;
                float dur = br.stage == Brood.Egg ? p.eggSeconds : br.stage == Brood.Larva ? p.larvaSeconds : p.pupaSeconds;
                if (br.age >= dur)
                {
                    br.age = 0f;
                    br.stage++;
                    if (br.stage > Brood.Pupa)
                    {
                        // Eine neue Arbeiterin schlüpft aus der Puppe (wird sie gerade getragen, ist die Amme frei)
                        if (br.carrier > 0)
                        {
                            Ant c = ants[br.carrier];
                            c.state = AntState.Rest;
                            c.broodItem = -1;
                            ants[br.carrier] = c;
                            br.carrier = 0;
                        }
                        Ant a = ants[br.worker];
                        a.cell = a.prev = br.cell;
                        a.state = AntState.Rest;
                        a.progress = 0f;
                        a.age = 0f;
                        a.carryTime = 0f;
                        a.broodItem = -1;
                        a.foodKnown = 0;
                        a.foodTrip = 0;
                        born++;
                        // Nanitics nur ganz am Anfang; spätere Arbeiterinnen sind normal groß (mit Streuung)
                        if (born > p.naniticWorkers && a.size < 0.9f)
                        {
                            var srng = new Random(((uint)br.worker * 2246822519u ^ (uint)born) | 1u);
                            a.size = 1f + p.sizeSpread * (srng.NextFloat(-1f, 1f) + srng.NextFloat(-1f, 1f));
                            a.capacity = math.clamp((int)math.round(p.baseCapacity * a.size * a.size * a.size), 1, 4 * p.baseCapacity);
                        }
                        ants[br.worker] = a;
                        br.stage = Brood.None;
                    }
                }
                if (br.stage == Brood.Egg) eggs++;
                else if (br.stage == Brood.Larva) larvae++;
                else if (br.stage == Brood.Pupa) pupae++;
                brood[b] = br;
            }
            int alive = 0;
            for (int i = 1; i <= workers; i++) if (ants[i].state != AntState.Unborn) alive++;
            stats[AntStat.Hatched] = alive;
            stats[AntStat.Born] = born;
            stats[AntStat.Died] = died;
            stats[AntStat.Eggs] = eggs;
            stats[AntStat.Larvae] = larvae;
            stats[AntStat.Pupae] = pupae;
        }

        /// <summary>Ruhende Amme (kein Jungtier) in der Nähe einer Puppe, 0 = keine.</summary>
        int FindNurse(int3 at)
        {
            for (int i = 1; i < ants.Length; i++)
            {
                Ant a = ants[i];
                if (a.state != AntState.Rest || a.age < p.callowAge || a.age >= p.nurseAge || a.broodItem >= 0) continue;
                int3 d = math.abs(a.cell - at);
                if (math.cmax(d) <= 6) return i;
            }
            return 0;
        }

        /// <summary>Brut liegt in der Brutkammer auf dem Boden, nahe der Königin.</summary>
        int3 BroodCell(int3 near, ref Random rng)
        {
            float4 ch = chambers[0];
            float4 sh = shapes[0];
            for (int tries = 0; tries < 40; tries++)
            {
                var c = near + new int3(rng.NextInt(-6, 7), rng.NextInt(-1, 2), rng.NextInt(-3, 4));
                if (!grid.InBounds(c) || cells[grid.Index(c)] != CellType.Air) continue;
                if (!ChamberUtil.Inside(c, ch, sh)) continue;
                while (c.y > 0 && cells[grid.Index(c + new int3(0, -1, 0))] == CellType.Air) c.y--;
                return c;
            }
            return near;
        }
    }

    /// <summary>
    /// Alle 5 simulierten Sekunden: Kammern bewerten (wie voll, wie weit gegraben, wachsen, neue Ausgänge)
    /// und das Weg-Wissen der Ameisen erneuern (Schritte nach draußen, zur nächsten freien Kammer, zur Brut).
    /// Echte Ameisen kennen ihr Nest (Wegintegration, Gedächtnis); hier ist das als Entfernungskarte durch
    /// die Gänge gelöst, damit niemand stundenlang im Kreis läuft.
    /// </summary>
    [BurstCompile]
    public struct NestFieldJob : IJob
    {
        public GridInfo grid;
        public AntParams p;
        public long tick;
        public uint seed;
        public float digDemand;
        [ReadOnly] public NativeArray<byte> cells;
        [ReadOnly] public NativeArray<int> heightMap;
        [ReadOnly] public NativeArray<int> initialHeight;
        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<Brood> brood;
        public NativeArray<float4> chambers;
        public NativeArray<float4> shapes;
        public NativeArray<float4> info;
        public NativeArray<ushort> distOut, distRest, distBrood, distPupa;
        public NativeArray<byte> exitMark;
        public NativeArray<float> digPher;
        public NativeArray<int> queueOut, queueRest, queueBrood, queuePupa, queueLen;
        public NativeArray<int> stats;
        public NativeArray<int> tipRequest;

        bool Air(int3 q) => grid.InBounds(q) && cells[grid.Index(q)] == CellType.Air;
        bool Inside(int3 q) => Air(q) && !AntUtil.AtSurface(grid, heightMap, initialHeight, q);

        int ChamberOf(int3 q)
        {
            for (int k = 0; k < chambers.Length; k++)
                if (ChamberUtil.Inside(q, chambers[k], shapes[k])) return k;
            return -1;
        }

        /// <summary>
        /// Kann eine Ameise hier stehen? Gleiche Regel wie beim Laufen (AntDecideJob): etwas Festes zum Festhalten
        /// und genug Platz für den Körper. So kennt das Weg-Wissen nur Wege, die Ameisen auch gehen können
        /// (sonst stecken Trägerinnen an einer zu engen Stelle fest, obwohl "ein Weg" bekannt ist).
        /// </summary>
        bool Passable(int3 c)
        {
            // Festhalten: irgendeine feste Nachbarzelle (auch schräg), weil die Breitensuche nur in 6 Richtungen geht,
            // Ameisen aber auch schräg laufen (an gewölbten Wänden gibt es sonst Lücken im Weg).
            bool contact = false;
            float open = 0f;
            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                if (dx == 0 && dy == 0 && dz == 0) continue;
                int3 q = c + new int3(dx, dy, dz);
                if (grid.InBounds(q))
                {
                    if (cells[grid.Index(q)] == CellType.Air) open++;
                    else contact = true;
                }
                else if (q.y >= grid.size.y) open++;
                else { if (q.y >= 0) open++; contact = true; } // Glas: man kann daran laufen
            }
            return contact && open >= p.minClearance;
        }

        public void Execute()
        {
            var rng = new Random((seed ^ (uint)(tick * 2654435761L)) | 1u);

            // 1. Kammern vermessen: Platz, gegraben, gebraucht (ruhende Ameisen, Königin, Brut)
            for (int k = 0; k < chambers.Length; k++)
            {
                float4 ch = chambers[k];
                float4 inf = info[k];
                if (ch.w <= 0f) { info[k] = float4.zero; continue; }
                ChamberUtil.Bounds(grid, ch, shapes[k], out int3 lo, out int3 hi);
                int mask = 0, dug = 0;
                for (int z = lo.z; z <= hi.z; z++)
                for (int y = lo.y; y <= hi.y; y++)
                for (int x = lo.x; x <= hi.x; x++)
                {
                    var q = new int3(x, y, z);
                    if (!ChamberUtil.Inside(q, ch, shapes[k])) continue;
                    mask++;
                    if (cells[grid.Index(q)] == CellType.Air) dug++;
                }
                info[k] = new float4(mask, dug, 0f, inf.w);
            }
            int resting = 0, homeless = 0, digging = 0, carrying = 0, nurses = 0;
            int callows = 0, nestWorkers = 0, foragers = 0, outside = 0;
            for (int i = 0; i < ants.Length; i++)
            {
                Ant a = ants[i];
                if (a.state == AntState.Unborn) continue;
                if (i > 0)
                {
                    // Altersstufen: Jungtier → Amme → Innendienst → Außendienst
                    if (a.age < p.callowAge) callows++;
                    else if (a.age < p.nurseAge) nurses++;
                    else if (a.age < p.foragerAge) nestWorkers++;
                    else foragers++;
                    if (grid.InBounds(a.cell) && AntUtil.AtSurface(grid, heightMap, initialHeight, a.cell)) outside++;
                }
                if (a.state == AntState.Explore) { digging++; continue; }
                if (a.state == AntState.Carry) { carrying++; continue; }
                if (a.state != AntState.Rest && a.state != AntState.Queen) continue;
                if (a.state == AntState.Rest) resting++;
                int k = ChamberOf(a.cell);
                if (k < 0) { if (a.state == AntState.Rest) homeless++; continue; }
                float4 inf = info[k];
                inf.z += a.state == AntState.Queen ? p.queenVolume : a.age < p.nurseAge ? p.nurseVolume : p.restVolume;
                info[k] = inf;
            }
            for (int b = 0; b < brood.Length; b++)
            {
                if (brood[b].stage == Brood.None) continue;
                int k = ChamberOf(brood[b].cell);
                if (k < 0) continue;
                float4 inf = info[k];
                inf.z += p.broodVolume;
                info[k] = inf;
            }
            stats[AntStat.Resting] = resting;
            stats[AntStat.Homeless] = homeless;
            stats[AntStat.Digging] = digging;
            stats[AntStat.Carrying] = carrying;
            stats[AntStat.Nurses] = nurses;
            stats[AntStat.Callows] = callows;
            stats[AntStat.NestWorkers] = nestWorkers;
            stats[AntStat.Foragers] = foragers;
            stats[AntStat.Outside] = outside;

            // 2. Wachsen und Ausgänge: Ist eine Kammer fast fertig gegraben und trotzdem eng, wird sie größer geplant.
            //    Ist sie fertig ausgebaut, bekommt sie ihre Ausgänge (dort geht das Nest weiter).
            bool anyFree = false, anyGrowable = false;
            for (int k = 0; k < chambers.Length; k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0f) continue;
                float4 sh = shapes[k];
                float4 inf = info[k];
                bool done = inf.y >= 0.85f * inf.x;
                if (done && inf.z > 0.8f * inf.y && sh.w < 1f)
                {
                    sh.w = math.min(1f, sh.w + 0.1f);
                    shapes[k] = sh;
                }
                if (sh.w < 1f) anyGrowable = true;
                if (k > 0 && inf.y > 0 && inf.z + p.restVolume <= inf.y) anyFree = true;
                int planned = (int)ch.w - 1;
                // Neue Ausgänge nur, solange das Nest noch deutlich wachsen soll: kurz vor dem Grab-Stopp begonnene
                // Gänge würden sonst als blinde Stummel enden.
                if (done && sh.w >= 0.75f && inf.w < planned && digDemand > p.exitDemand)
                {
                    if (MakeExit(k, ch, sh, ref rng)) inf.w += 1f;
                    else inf.w += 0.25f; // kein Platz für einen Ausgang: später nochmal, irgendwann aufgeben
                    info[k] = inf;
                }
            }

            // Puppenkammer: Brut wird nach Stadium sortiert und umgelagert. In echten Lasius-niger-Nestern liegen Brut
            // und Ammen unten, die oberen Kammern sind oft leer (García Ibarra 2023). Gewählt wird deshalb die tiefste
            // fertige Kammer mit Platz (nicht die Brutkammer der Königin). Gewechselt wird nur, wenn eine deutlich
            // tiefere da ist, sonst tragen die Ammen hin und her. (Später: nach Temperatur, tagsüber höher.)
            int pk = stats[AntStat.PupaChamber];
            if (pk < 0 || pk >= chambers.Length || chambers[pk].w <= 0f) pk = 0;
            int bestK = -1;
            float bestDepth = float.MaxValue;
            for (int k = 1; k < chambers.Length; k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0f) continue;
                float4 inf = info[k];
                bool done = inf.y >= 0.85f * inf.x && shapes[k].w >= 0.6f;
                bool room = inf.z + 4f * p.broodVolume <= inf.y || k == pk;
                float depth = initialHeight[grid.Column((int3)ch.xyz)] - ch.y;
                if (!done || !room || depth < p.chamberMinDepth) continue;
                if (-depth < bestDepth) { bestDepth = -depth; bestK = k; }
            }
            if (bestK > 0 && bestK != pk)
            {
                float cur = pk > 0 ? initialHeight[grid.Column((int3)chambers[pk].xyz)] - chambers[pk].y : 0f;
                if (pk == 0 || -bestDepth > cur + p.pupaChamberSwitch) pk = bestK;
            }
            // Umzug der Brutkammer: Wächst die Kolonie, zieht die Königin in eine deutlich tiefere, fertige Kammer mit
            // genug Platz. Die Kammer-Daten werden getauscht (Brutkammer ist immer Kammer 0); die Königin läuft
            // hinterher, Ammen tragen Eier und Larven nach (BroodJob).
            if (stats[AntStat.Hatched] >= p.queenMoveWorkers)
            {
                float d0 = initialHeight[grid.Column((int3)chambers[0].xyz)] - chambers[0].y;
                int best = -1;
                float bestD = d0 + p.queenMoveDepth;
                for (int k = 1; k < chambers.Length; k++)
                {
                    float4 ch = chambers[k];
                    if (ch.w <= 0f || k == pk) continue;
                    float4 inf = info[k];
                    bool done = inf.y >= 0.85f * inf.x && shapes[k].w >= 0.6f;
                    float depth = initialHeight[grid.Column((int3)ch.xyz)] - ch.y;
                    if (!done || inf.z + p.queenVolume + 20f * p.broodVolume > inf.y || depth < bestD) continue;
                    bestD = depth; best = k;
                }
                if (best > 0)
                {
                    float4 t = chambers[0]; chambers[0] = chambers[best]; chambers[best] = t;
                    t = shapes[0]; shapes[0] = shapes[best]; shapes[best] = t;
                    t = info[0]; info[0] = info[best]; info[best] = t;
                    stats[AntStat.QueenMoves] = stats[AntStat.QueenMoves] + 1;
                }
            }
            stats[AntStat.PupaChamber] = pk;

            // 3. Weg-Wissen erneuern (Breitensuche durch die Gänge)
            //    raus: von allen Ausgängen nach innen
            Reset(distOut, queueOut, 0);
            int n = 0;
            for (int z = 0; z < grid.size.z; z++)
            for (int x = 0; x < grid.size.x; x++)
            {
                int col = x + grid.size.x * z;
                int ih = initialHeight[col];
                int top = math.max(ih, heightMap[col]) + 1; // auch durch einen Erdhügel hindurch
                for (int y = math.max(0, ih - 3); y <= math.min(grid.size.y - 1, top); y++)
                {
                    var q = new int3(x, y, z);
                    if (!Air(q) || !AntUtil.AtSurface(grid, heightMap, initialHeight, q)) continue;
                    if (Inside(q + new int3(0, -1, 0)) || Inside(q + new int3(1, 0, 0)) || Inside(q + new int3(-1, 0, 0)) ||
                        Inside(q + new int3(0, 0, 1)) || Inside(q + new int3(0, 0, -1)))
                    {
                        int qi = grid.Index(q);
                        if (distOut[qi] != 0 && n < queueOut.Length) { distOut[qi] = 0; queueOut[n++] = qi; }
                    }
                }
            }
            queueLen[0] = Bfs(distOut, queueOut, n);
            FindAbandonedTip(queueLen[0]);

            //    zur Kammer: Quellen sind Kammern mit freiem Platz (ohne Brutkammer). Gibt es keine,
            //    gehen Ruhende in Kammern, die noch wachsen können, und zuletzt in irgendeine.
            Reset(distRest, queueRest, 1);
            n = 0;
            for (int k = 1; k < chambers.Length; k++)
            {
                float4 ch = chambers[k];
                if (ch.w <= 0f) continue;
                float4 inf = info[k];
                bool free = inf.y > 0 && inf.z + p.restVolume <= inf.y;
                bool use = anyFree ? free : anyGrowable ? shapes[k].w < 1f || inf.y < 0.85f * inf.x : true;
                if (use) n = Seed(k, distRest, queueRest, n);
            }
            if (n == 0) n = Seed(0, distRest, queueRest, n);
            queueLen[1] = Bfs(distRest, queueRest, n);

            //    zur Brutkammer (Königin, Eier, Larven; die Hälfte der Ammen)
            Reset(distBrood, queueBrood, 2);
            n = Seed(0, distBrood, queueBrood, 0);
            queueLen[2] = Bfs(distBrood, queueBrood, n);

            //    zur Puppenkammer (Ammen, die eine Puppe tragen)
            Reset(distPupa, queuePupa, 3);
            n = Seed(pk, distPupa, queuePupa, 0);
            queueLen[3] = Bfs(distPupa, queuePupa, n);

            // Eingeschlossene Ameisen zählen (im Nest, aber kein Weg nach draußen)
            int trappedAnts = 0;
            for (int i = 1; i < ants.Length; i++)
            {
                Ant a = ants[i];
                if (a.state == AntState.Unborn) continue;
                if (!grid.InBounds(a.cell) || AntUtil.AtSurface(grid, heightMap, initialHeight, a.cell)) continue;
                if (distOut[grid.Index(a.cell)] == AntSystem.Far) trappedAnts++;
            }
            stats[AntStat.Trapped] = trappedAnts;
        }

        /// <summary>
        /// Verlassene Gang-Enden: Echte Lasius-Gänge enden meist in einer Kammer, kaum blind. Ein Gang-Ende, an dem
        /// niemand mehr gräbt (kein frischer Grabduft) und das weit genug von allen Kammern liegt, wird zur Kammer
        /// (Kammern entstehen als Erweiterung eines Gang-Endes, Tschinkel 2004). Höchstens eins je Durchlauf,
        /// das am weitesten vom Ausgang entfernte zuerst.
        /// </summary>
        void FindAbandonedTip(int count)
        {
            if (tipRequest[0] >= 0 || p.tipChamberChance <= 0f) return;
            var rng = new Random(math.hash(new uint2((uint)tick, seed)) | 1u);
            if (rng.NextFloat() >= p.tipChamberChance) return;
            int best = -1, bestD = 0;
            for (int k = 0; k < count; k++)
            {
                int qi = queueOut[k];
                int d = distOut[qi];
                if (d < 8 || d <= bestD || digPher[qi] > 0.25f) continue; // ca. 40 min niemand mehr gegraben
                int3 q = grid.Coord(qi);
                // Gang-Ende: kein Nachbar liegt weiter vom Ausgang weg
                bool tip = true;
                for (int f = 0; f < 6 && tip; f++)
                {
                    int3 r = q + (f == 0 ? new int3(1, 0, 0) : f == 1 ? new int3(-1, 0, 0) : f == 2 ? new int3(0, 1, 0) :
                                  f == 3 ? new int3(0, -1, 0) : f == 4 ? new int3(0, 0, 1) : new int3(0, 0, -1));
                    if (!grid.InBounds(r)) continue;
                    ushort dr = distOut[grid.Index(r)];
                    if (dr != AntSystem.Far && dr > d) tip = false;
                }
                if (!tip) continue;
                int depth = initialHeight[grid.Column(q)] - q.y;
                if (depth < p.chamberMinDepth || q.y < p.bottomMargin * 0.5f + p.chamberHeight + 1) continue;
                bool farFromChambers = true;
                for (int c = 0; c < chambers.Length && farFromChambers; c++)
                {
                    float4 ch = chambers[c];
                    if (ch.w <= 0f) continue;
                    float3 dd = (float3)q - ch.xyz;
                    dd.y *= 2f;
                    if (math.length(dd) < p.chamberSpacing) farFromChambers = false;
                }
                if (!farFromChambers) continue;
                best = qi; bestD = d;
            }
            tipRequest[0] = best;
        }

        void Reset(NativeArray<ushort> dist, NativeArray<int> queue, int slot)
        {
            int len = queueLen[slot];
            for (int i = 0; i < len; i++) dist[queue[i]] = AntSystem.Far;
            queueLen[slot] = 0;
        }

        int Seed(int k, NativeArray<ushort> dist, NativeArray<int> queue, int n)
        {
            float4 ch = chambers[k];
            float4 sh = shapes[k];
            ChamberUtil.Bounds(grid, ch, sh, out int3 lo, out int3 hi);
            for (int z = lo.z; z <= hi.z; z++)
            for (int y = lo.y; y <= hi.y; y++)
            for (int x = lo.x; x <= hi.x; x++)
            {
                var q = new int3(x, y, z);
                if (!Air(q) || !ChamberUtil.Inside(q, ch, sh)) continue;
                int qi = grid.Index(q);
                if (dist[qi] == 0 || n >= queue.Length) continue;
                dist[qi] = 0;
                queue[n++] = qi;
            }
            return n;
        }

        int Bfs(NativeArray<ushort> dist, NativeArray<int> queue, int n)
        {
            int head = 0;
            while (head < n)
            {
                int qi = queue[head++];
                int3 q = grid.Coord(qi);
                int d = dist[qi] + 1;
                if (d >= AntSystem.Far) continue;
                // Zu enge Stellen bekommen eine Entfernung (eine Ameise kann dort stehen, z. B. am Gang-Ende), aber kein
                // Weg führt durch sie hindurch. Sonst stecken Trägerinnen an einer Engstelle fest, obwohl "ein Weg" bekannt ist.
                if (d > 1 && !Passable(q)) continue;
                for (int f = 0; f < 6; f++)
                {
                    int3 r = q + (f == 0 ? new int3(1, 0, 0) : f == 1 ? new int3(-1, 0, 0) : f == 2 ? new int3(0, 1, 0) :
                                  f == 3 ? new int3(0, -1, 0) : f == 4 ? new int3(0, 0, 1) : new int3(0, 0, -1));
                    if (!Inside(r)) continue;
                    int ri = grid.Index(r);
                    if (dist[ri] <= d || n >= queue.Length) continue;
                    dist[ri] = (ushort)d;
                    queue[n++] = ri;
                }
            }
            return n;
        }

        /// <summary>
        /// Neuer Ausgang aus einer fertigen Kammer: die ersten Millimeter werden vorgezeichnet (ExitMark) und mit
        /// Grabduft markiert, Gräberinnen graben ihn dann als normalen Gang weiter. An der Scheibe gehen Ausgänge
        /// seitlich oder schräg nach unten an der Scheibe entlang, im Inneren in eine zufällige Richtung.
        /// </summary>
        bool MakeExit(int k, float4 ch, float4 sh, ref Random rng)
        {
            bool frontBack = ch.z <= 2f || ch.z >= grid.size.z - 3;
            bool leftRight = ch.x <= 2f || ch.x >= grid.size.x - 3;
            // Flache Kammern bekommen manchmal einen Ausgang nach oben: ein weiterer Nesteingang
            // (echte Lasius-Nester haben mehrere Eingänge, das entlastet den Hauptschacht).
            int depth = initialHeight[grid.Column((int3)ch.xyz)] - (int)ch.y;
            bool upExit = k > 0 && depth <= p.entranceDepth && rng.NextFloat() < p.entranceChance;
            for (int tries = 0; tries < 8; tries++)
            {
                int sx = rng.NextFloat() < 0.5f ? -1 : 1;
                int dy = upExit && tries < 4 ? 1 : rng.NextFloat() < 0.6f ? -1 : 0;
                int3 d;
                // An der Scheibe gehen Ausgänge meist am Glas entlang, aber oft auch weg vom Glas in den Erdblock
                // (echte Nester liegen nur zum kleinen Teil an einer Scheibe).
                bool inward = rng.NextFloat() < 0.4f;
                int inZ = ch.z <= 2f ? 1 : -1, inX = ch.x <= 2f ? 1 : -1;
                if (frontBack) d = new int3(inward && rng.NextFloat() < 0.5f ? 0 : sx, dy, inward ? inZ : 0);
                else if (leftRight) d = new int3(inward ? inX : 0, dy, inward && rng.NextFloat() < 0.5f ? 0 : sx);
                else d = new int3(rng.NextInt(-1, 2), dy, rng.NextInt(-1, 2));
                if (d.x == 0 && d.z == 0) d.x = sx;
                // Unterhalb der Kammer nicht zu nah an den Boden
                if (d.y < 0 && ch.y - sh.y < p.bottomMargin + 4f) d.y = 0;

                // Vom Rand der Kammer aus: erste Erdzelle in Richtung d (auf Bodenhöhe der Kammer)
                float3 pos = ch.xyz + new float3(0f, -sh.y * 0.4f, 0f);
                if (frontBack) pos.z = ch.z <= 2f ? 1f : grid.size.z - 2f;
                if (leftRight) pos.x = ch.x <= 2f ? 1f : grid.size.x - 2f;
                int3 q = (int3)math.round(pos);
                int3 last = q;
                bool found = false;
                for (int s = 0; s < 40; s++)
                {
                    q += d;
                    if (!grid.InBounds(q)) break;
                    if (cells[grid.Index(q)] != CellType.Air && !ChamberUtil.Inside(q, ch, sh)) { found = true; break; }
                    last = q;
                }
                if (!found) continue;
                int qi = grid.Index(q);
                if (exitMark[qi] != 0) continue;
                int len = math.clamp(p.exitLength, 1, 7);
                exitMark[qi] = (byte)((AntUtil.DirIndex(d) + 1) | ((len - 1) << 5));
                if (grid.InBounds(last)) digPher[grid.Index(last)] = math.max(digPher[grid.Index(last)], 3f);
                return true;
            }
            return false;
        }
    }

    /// <summary>Zählt, wie viele arbeitende Ameisen in jeder 4-mm-Zelle stehen (für das Gedränge beim Graben).</summary>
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
                byte s = ants[i].state;
                if (s != AntState.Explore && s != AntState.Carry) continue;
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
            int volume = 0, maxDepth = 0;
            for (int z = 0; z < grid.size.z; z++)
            for (int y = 0; y < grid.size.y; y++)
            for (int x = 0; x < grid.size.x; x++)
            {
                // die obersten 2 mm zählen nicht (Unebenheiten der Oberfläche)
                int ih = initialHeight[x + grid.size.x * z];
                if (y < ih - 2 && cells[grid.Index(x, y, z)] == CellType.Air)
                {
                    volume++;
                    maxDepth = math.max(maxDepth, ih - y);
                }
            }
            stats[AntStat.NestVolume] = volume;
            stats[AntStat.MaxDepth] = maxDepth;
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
