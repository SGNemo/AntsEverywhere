using System;
using AntSim;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace ColonyLab
{
    /// <summary>
    /// Headless-Nachbau von AntSimulation (ohne Rendering/MonoBehaviour): gleiche Jobs, gleiche Reihenfolge,
    /// gleiche Takte, gleicher Seed-Umgang. Die Jobs selbst kommen 1:1 aus Assets/AntSim/Runtime.
    ///
    /// Stand: AntSimulation.cs aus Commit fa9005c. Ändert sich dort Init(), GenerateSoil(), DigFoundingChamber(),
    /// HatchCell(), SpawnAnts(), ScheduleTicks() oder UpdateDigDemand(), muss diese Datei nachgezogen werden
    /// (Abschnitte sind gleich benannt). Ziel: Sobald die Simulation eine Klasse ohne UnityEngine hat,
    /// ruft ColonyLab diese direkt auf und diese Datei entfällt.
    /// Einziger gewollter Unterschied: Gelände-Rauschen per noise.cnoise statt Mathf.PerlinNoise (±5 mm Gelände).
    /// </summary>
    public sealed class HeadlessSim : IDisposable
    {
        public const float TickSeconds = 0.05f;   // wie AntSimulation.TickSeconds
        const int MaxChambers = 64;

        public SimSettings settings;
        public GridInfo Grid;
        public NativeArray<byte> cells;
        public NativeArray<float> moisture, moistureTmp, digPher, trailPher, buildPher;
        public NativeArray<byte> chunkDirty, chunkActive;
        public NativeArray<int> heightMap, initialHeight, crowd, stats;
        public NativeArray<float4> chambers;
        public CrowdGrid crowdGrid;
        public float digDemand = 1f;
        public NativeArray<Ant> ants;
        public NativeArray<AntIntent> intents;
        public SimParams simParams;
        public long tickCounter;
        uint seed;
        public uint RandomSeedUsed { get; private set; }
        public int3 nestEntrance;
        public int SoilTop { get; private set; }
        public double SimulatedSeconds;

        public int ActiveAnts => stats[Stat.Hatched];
        float NestTarget => math.max(1f, settings.nestVolumePerAnt * ActiveAnts * math.pow(Grid.cell * 10f, -3f));
        public float NestProgress => math.saturate(stats[Stat.NestVolume] / NestTarget);

        public HeadlessSim(SimSettings s, uint randomSeed)
        {
            settings = s;
            settings.randomSeed = (int)math.max(1u, randomSeed);
            Init();
        }

        // ---- Init() ----
        void Init()
        {
            var s = settings;
            RandomSeedUsed = (uint)s.randomSeed; // headless immer fester Seed
            seed = RandomSeedUsed;
            Grid = GridInfo.Create(s.sizeX, s.sizeY, s.sizeZ, s.cellSize);
            var g = Grid;
            simParams = SimParams.From(s);

            cells = new NativeArray<byte>(g.CellCount, Allocator.Persistent);
            moisture = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            moistureTmp = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            digPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            trailPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            buildPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            chunkDirty = new NativeArray<byte>(g.ChunkCount, Allocator.Persistent);
            chunkActive = new NativeArray<byte>(g.ChunkCount, Allocator.Persistent);
            heightMap = new NativeArray<int>(g.ColumnCount, Allocator.Persistent);
            initialHeight = new NativeArray<int>(g.ColumnCount, Allocator.Persistent);
            crowdGrid = CrowdGrid.Create(g);
            crowd = new NativeArray<int>(crowdGrid.Count, Allocator.Persistent);
            chambers = new NativeArray<float4>(MaxChambers, Allocator.Persistent);
            digDemand = 1f;
            stats = new NativeArray<int>(Stat.Count, Allocator.Persistent);

            GenerateSoil();
            DigFoundingChamber();
            SpawnAnts(math.max(1, s.antCount));

            new HeightMapJob { grid = g, cells = cells, heightMap = heightMap }.Schedule(g.ColumnCount, 64).Complete();
            tickCounter = 0;
            SimulatedSeconds = 0;
        }

        // ---- GenerateSoil() ----
        void GenerateSoil()
        {
            var g = Grid;
            var s = settings;
            SoilTop = 0;
            for (int z = 0; z < g.size.z; z++)
            for (int x = 0; x < g.size.x; x++)
            {
                // Unity: Mathf.PerlinNoise(...) - 0.5 ; hier gleichwertiges Perlin-Rauschen aus Unity.Mathematics
                float n = noise.cnoise(new float2(x * 0.025f + 3.1f, z * 0.025f + 7.3f)) * 0.5f;
                int h = math.clamp(s.soilHeight + (int)math.round(n * 10f), 1, g.size.y - 20);
                for (int y = 0; y < h; y++)
                {
                    int i = g.Index(x, y, z);
                    cells[i] = CellType.Soil;
                    moisture[i] = math.saturate(s.startMoisture);
                }
                initialHeight[x + g.size.x * z] = h;
                SoilTop = math.max(SoilTop, h);
            }
        }

        // ---- DigFoundingChamber() ----
        void DigFoundingChamber()
        {
            var g = Grid;
            int cx = g.size.x / 2, cz = 2;
            int top = g.size.y - 1;
            while (top > 0 && cells[g.Index(cx, top, cz)] == CellType.Air) top--;
            int depth = math.min(25, top - 2);
            for (int y = top - depth; y <= top; y++)
            for (int z = cz - 2; z <= cz + 2; z++)
            for (int x = cx - 2; x <= cx + 2; x++)
            {
                bool chamber = y <= top - depth + 4;
                if (!chamber && (math.abs(x - cx) == 2 && math.abs(z - cz) == 2)) continue;
                int i = g.Index(x, y, z);
                cells[i] = CellType.Air;
                moisture[i] = 0f;
            }
            for (int z = cz - 2; z <= cz + 3; z++)
            for (int x = cx - 3; x <= cx + 3; x++)
                digPher[g.Index(x, top - depth, z)] = 3f;
            nestEntrance = new int3(cx, top + 1, cz);
            chambers[0] = new float4(cx, top - depth + 2, cz, 1f);
            stats[Stat.Chambers] = 1;
        }

        // ---- HatchCell() ----
        int3 HatchCell(ref Unity.Mathematics.Random rng)
        {
            var g = Grid;
            float4 ch = chambers[0];
            for (int tries = 0; tries < 40; tries++)
            {
                var c = new int3((int)ch.x + rng.NextInt(-4, 5), (int)ch.y + rng.NextInt(-2, 3), (int)ch.z + rng.NextInt(-2, 5));
                if (g.InBounds(c) && cells[g.Index(c)] == CellType.Air) return c;
            }
            var e = nestEntrance;
            while (e.y < g.size.y - 1 && cells[g.Index(e)] != CellType.Air) e.y++;
            return e;
        }

        // ---- SpawnAnts() ----
        void SpawnAnts(int count)
        {
            var g = Grid;
            ants = new NativeArray<Ant>(count, Allocator.Persistent);
            intents = new NativeArray<AntIntent>(count, Allocator.Persistent);
            var rng = new Unity.Mathematics.Random(seed++ | 1u);
            bool grows = settings.colonyGrows;
            int startActive = grows ? math.clamp(settings.startWorkers, 1, count) : count;
            stats[Stat.Hatched] = startActive;
            for (int i = 0; i < count; i++)
            {
                int x = rng.NextInt(2, g.size.x - 2);
                int z = rng.NextInt(2, g.size.z - 2);
                int y = 0;
                while (y < g.size.y - 1 && cells[g.Index(x, y, z)] != CellType.Air) y++;
                var c = grows ? HatchCell(ref rng) : new int3(x, y, z);
                float ang = rng.NextFloat(0f, math.PI * 2f);
                ants[i] = new Ant
                {
                    cell = c,
                    prev = c,
                    progress = rng.NextFloat(),
                    stepLength = 1f,
                    heading = new float3(math.cos(ang), 0f, math.sin(ang)),
                    state = i < startActive ? AntState.Explore : AntState.Unborn,
                    rng = new Unity.Mathematics.Random(((uint)(i * 7919 + 17) ^ (RandomSeedUsed * 2654435761u)) | 1u),
                    eagerness = 1f + settings.traitSpread * rng.NextFloat(-1f, 1f),
                    pace = 1f + 0.5f * settings.traitSpread * rng.NextFloat(-1f, 1f),
                };
            }
        }

        /// <summary>Simuliert so viele Ticks (20 Ticks = 1 Sekunde). Der Grab-Stopp wird jede simulierte Sekunde
        /// nachgeführt (in Unity einmal pro Frame, also ähnlich oft).</summary>
        public void Step(long ticks)
        {
            while (ticks > 0)
            {
                int batch = (int)math.min(ticks, 20);
                ScheduleTicks(batch);
                UpdateDigDemand();
                SimulatedSeconds += batch * TickSeconds;
                ticks -= batch;
            }
        }

        // ---- ScheduleTicks() ----
        void ScheduleTicks(int ticks)
        {
            var g = Grid;
            for (int t = 0; t < ticks; t++)
            {
                tickCounter++;

                if (tickCounter % 10 == 0)
                    new HeightMapJob { grid = g, cells = cells, heightMap = heightMap }.Schedule(g.ColumnCount, 64);
                if (tickCounter % 200 == 0)
                    new NestVolumeJob { grid = g, cells = cells, initialHeight = initialHeight, stats = stats }.Schedule();

                if (settings.colonyGrows && tickCounter % 20 == 0)
                    new HatchJob
                    {
                        grid = g, tick = tickCounter, startWorkers = settings.startWorkers, seed = RandomSeedUsed,
                        ticksPerHatch = (long)math.max(1f, settings.hatchSeconds / TickSeconds),
                        fallback = nestEntrance, cells = cells, chambers = chambers, ants = ants, stats = stats,
                    }.Schedule();

                new CrowdCountJob { crowdGrid = crowdGrid, ants = ants, crowd = crowd }.Schedule();

                new AntDecideJob
                {
                    grid = g, p = simParams, dt = TickSeconds, nestEntrance = nestEntrance,
                    digDemand = digDemand, crowdGrid = crowdGrid, crowd = crowd, chambers = chambers,
                    cells = cells, moisture = moisture, digPher = digPher, trailPher = trailPher, buildPher = buildPher, heightMap = heightMap,
                    initialHeight = initialHeight, ants = ants, intents = intents,
                }.Schedule(ants.Length, 64);

                new AntApplyJob
                {
                    grid = g, p = simParams, activeTicks = 40,
                    ants = ants, intents = intents, cells = cells, moisture = moisture,
                    digPher = digPher, trailPher = trailPher, buildPher = buildPher,
                    chunkDirty = chunkDirty, chunkActive = chunkActive, stats = stats, heightMap = heightMap,
                    initialHeight = initialHeight, chambers = chambers,
                }.Schedule();

                new GrainPhysicsJob
                {
                    grid = g, p = simParams, rng = new Unity.Mathematics.Random((RandomSeedUsed ^ (uint)(tickCounter * 2654435761L)) | 1u),
                    fullSweep = tickCounter % 200 == 0, activeTicks = 40,
                    cells = cells, moisture = moisture, chunkDirty = chunkDirty, chunkActive = chunkActive, stats = stats,
                }.Schedule();

                if (tickCounter % 100 == 0)
                {
                    new MoistureJob
                    {
                        grid = g, p = simParams, seconds = 100 * TickSeconds,
                        cells = cells, moistureIn = moisture, moistureOut = moistureTmp, chunkDirty = chunkDirty,
                    }.Schedule(g.CellCount, 1024);
                    new CopyFloatJob { src = moistureTmp, dst = moisture }.Schedule(g.CellCount, 4096);
                }

                if (tickCounter % 100 == 0)
                {
                    float sec = 100 * TickSeconds;
                    new PheromoneDecayJob
                    {
                        digFactor = math.pow(0.5f, sec / math.max(1f, settings.digHalfLife)),
                        trailFactor = math.pow(0.5f, sec / math.max(1f, settings.trailHalfLife)),
                        buildFactor = math.exp(-sec / math.max(1f, settings.buildLifetime)),
                        digPher = digPher, trailPher = trailPher, buildPher = buildPher,
                    }.Schedule(g.CellCount, 4096);
                }
            }
        }

        // ---- UpdateDigDemand() ----
        void UpdateDigDemand()
        {
            int volume = stats[Stat.NestVolume];
            if (volume <= 0) return;
            digDemand = math.saturate((1f - volume / NestTarget) * 4f);
        }

        /// <summary>Prüfsumme über Boden + Ameisen: gleicher Seed + gleiche Werte ⇒ gleiche Summe.</summary>
        public ulong StateHash()
        {
            ulong h = 1469598103934665603UL;
            var c = cells.Raw;
            for (int i = 0; i < c.Length; i++) { h ^= c[i]; h *= 1099511628211UL; }
            for (int i = 0; i < ants.Length; i++)
            {
                var a = ants[i];
                h ^= (ulong)(uint)Grid.Index(a.cell); h *= 1099511628211UL;
                h ^= a.state; h *= 1099511628211UL;
            }
            return h;
        }

        public void Dispose()
        {
            cells.Dispose(); moisture.Dispose(); moistureTmp.Dispose(); digPher.Dispose(); trailPher.Dispose(); buildPher.Dispose();
            chunkDirty.Dispose(); chunkActive.Dispose(); heightMap.Dispose(); initialHeight.Dispose(); chambers.Dispose();
            crowd.Dispose(); stats.Dispose(); ants.Dispose(); intents.Dispose();
        }
    }
}
