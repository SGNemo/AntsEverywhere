using System;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Bereich Ameisenverhalten: alle Ameisen, ihre Duftstoffe, Kammern und das Wachsen der Kolonie.
    /// Liest den Boden (SoilSystem) und verändert ihn nur über SoilEdit (Korn nehmen / Korn ablegen).
    /// Braucht nichts aus UnityEngine (läuft auch ohne Unity, z. B. im Test-Werkzeug).
    /// </summary>
    public sealed class AntSystem : IDisposable
    {
        public const int MaxChambers = 64;

        public AntSettings Settings { get; private set; }

        public NativeArray<Ant> Ants;
        /// <summary>Duftstoffe je Zelle (gleiches Raster wie der Boden).</summary>
        public NativeArray<float> DigPher, TrailPher, BuildPher;
        /// <summary>Geplante Kammern: xyz = Mitte (Zelle), w = 1 wenn belegt. [0] = Gründungskammer.</summary>
        public NativeArray<float4> Chambers;
        /// <summary>Ameisen je 4-mm-Zelle (Gedränge).</summary>
        public NativeArray<int> Crowd;
        /// <summary>Zähler, Index siehe AntStat.</summary>
        public NativeArray<int> Stats;

        public CrowdGrid CrowdGrid { get; private set; }
        public int3 NestEntrance { get; private set; }
        /// <summary>0..1: Wie viel Nest fehlt noch? Bei 0 hören die Ameisen auf zu graben (Grab-Stopp).</summary>
        public float DigDemand { get; private set; } = 1f;

        NativeArray<AntIntent> intents;
        AntParams p;
        GridInfo grid;
        uint seed;

        /// <summary>Schon geschlüpfte Arbeiterinnen.</summary>
        public int ActiveAnts => Stats.IsCreated ? Stats[AntStat.Hatched] : 0;

        /// <summary>Ziel-Nestvolumen in Zellen für die jetzige Koloniegröße.</summary>
        public float NestTarget => math.max(1f, Settings.nestVolumePerAnt * ActiveAnts * math.pow(grid.cell * 10f, -3f));

        /// <summary>0..1: Wie weit ist das Nest für die jetzige Koloniegröße fertig gegraben?</summary>
        public float NestProgress => Stats.IsCreated ? math.saturate(Stats[AntStat.NestVolume] / NestTarget) : 0f;

        public void Init(AntSettings s, SoilSystem soil, uint seed)
        {
            Dispose();
            Settings = s;
            this.seed = seed;
            p = AntParams.From(s);
            grid = soil.Grid;
            var g = grid;
            DigPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            TrailPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            BuildPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            CrowdGrid = CrowdGrid.Create(g);
            Crowd = new NativeArray<int>(CrowdGrid.Count, Allocator.Persistent);
            Chambers = new NativeArray<float4>(MaxChambers, Allocator.Persistent);
            Stats = new NativeArray<int>(AntStat.Count, Allocator.Persistent);
            DigDemand = 1f;

            DigFoundingChamber(soil);
            SpawnAnts(soil, math.max(1, s.antCount));
        }

        /// <summary>
        /// Gründungskammer: Wie bei einer echten Lasius-Kolonie hat die Königin einen kurzen Schacht mit Kammer
        /// gegraben. Dort riecht es nach Grabduft – hier setzen die Arbeiterinnen an.
        /// Der Schacht liegt direkt an der vorderen Scheibe, damit man das Nest von Anfang an sieht.
        /// </summary>
        void DigFoundingChamber(SoilSystem soil)
        {
            var g = grid;
            int cx = g.size.x / 2, cz = 2;
            int top = g.size.y - 1;
            while (top > 0 && soil.IsAir(new int3(cx, top, cz))) top--;
            int depth = math.min(25, top - 2);           // ca. 2,5 cm tief
            for (int y = top - depth; y <= top; y++)
            for (int z = cz - 2; z <= cz + 2; z++)
            for (int x = cx - 2; x <= cx + 2; x++)
            {
                // 5 × 5 mm Schacht, unten etwas breiter (Kammer)
                bool chamber = y <= top - depth + 4;
                if (!chamber && (math.abs(x - cx) == 2 && math.abs(z - cz) == 2)) continue;
                soil.Carve(new int3(x, y, z));
            }
            for (int z = cz - 2; z <= cz + 3; z++)
            for (int x = cx - 3; x <= cx + 3; x++)
                DigPher[g.Index(x, top - depth, z)] = 3f;
            NestEntrance = new int3(cx, top + 1, cz);
            // Die Gründungskammer ist die erste Kammer des Nests.
            Chambers[0] = new float4(cx, top - depth + 2, cz, 1f);
            Stats[AntStat.Chambers] = 1;
        }

        /// <summary>Freie Zelle in der Gründungskammer (dort schlüpfen neue Arbeiterinnen).</summary>
        int3 HatchCell(SoilSystem soil, ref Unity.Mathematics.Random rng)
        {
            float4 ch = Chambers[0];
            for (int tries = 0; tries < 40; tries++)
            {
                var c = new int3((int)ch.x + rng.NextInt(-4, 5), (int)ch.y + rng.NextInt(-2, 3), (int)ch.z + rng.NextInt(-2, 5));
                if (soil.IsAir(c)) return c;
            }
            var e = NestEntrance;
            while (e.y < grid.size.y - 1 && !soil.IsAir(e)) e.y++;
            return e;
        }

        void SpawnAnts(SoilSystem soil, int count)
        {
            var g = grid;
            var s = Settings;
            Ants = new NativeArray<Ant>(count, Allocator.Persistent);
            intents = new NativeArray<AntIntent>(count, Allocator.Persistent);
            var rng = new Unity.Mathematics.Random(seed | 1u);
            bool grows = s.colonyGrows;
            int startActive = grows ? math.clamp(s.startWorkers, 1, count) : count;
            Stats[AntStat.Hatched] = startActive;
            for (int i = 0; i < count; i++)
            {
                int x = rng.NextInt(2, g.size.x - 2);
                int z = rng.NextInt(2, g.size.z - 2);
                int y = 0;
                while (y < g.size.y - 1 && !soil.IsAir(new int3(x, y, z))) y++;
                var c = grows ? HatchCell(soil, ref rng) : new int3(x, y, z);
                float ang = rng.NextFloat(0f, math.PI * 2f);
                Ants[i] = new Ant
                {
                    cell = c,
                    prev = c,
                    progress = rng.NextFloat(),
                    stepLength = 1f,
                    heading = new float3(math.cos(ang), 0f, math.sin(ang)),
                    state = i < startActive ? AntState.Explore : AntState.Unborn,
                    rng = new Unity.Mathematics.Random(((uint)(i * 7919 + 17) ^ (seed * 2654435761u)) | 1u),
                    eagerness = 1f + s.traitSpread * rng.NextFloat(-1f, 1f),
                    pace = 1f + 0.5f * s.traitSpread * rng.NextFloat(-1f, 1f),
                };
            }
        }

        /// <summary>
        /// Ein Simulationsschritt der Ameisen (läuft vor der Sandphysik): schlüpfen, Gedränge zählen,
        /// entscheiden (parallel), Graben/Ablegen ausführen, Duftstoffe verfliegen lassen.
        /// </summary>
        public JobHandle ScheduleTick(long tick, float tickSeconds, SoilSystem soil, JobHandle h)
        {
            var g = grid;
            var s = Settings;

            if (tick % 200 == 0) // Nestgröße messen (für den Grab-Stopp)
                h = new NestVolumeJob { grid = g, cells = soil.Cells, initialHeight = soil.InitialHeight, stats = Stats }.Schedule(h);

            if (s.colonyGrows && tick % 20 == 0)
                h = new HatchJob
                {
                    grid = g, tick = tick, startWorkers = s.startWorkers, seed = seed,
                    ticksPerHatch = (long)math.max(1f, s.hatchSeconds / tickSeconds),
                    fallback = NestEntrance, cells = soil.Cells, chambers = Chambers, ants = Ants, stats = Stats,
                }.Schedule(h);

            h = new CrowdCountJob { crowdGrid = CrowdGrid, ants = Ants, crowd = Crowd }.Schedule(h);

            h = new AntDecideJob
            {
                grid = g, p = p, dt = tickSeconds, nestEntrance = NestEntrance,
                digDemand = DigDemand, crowdGrid = CrowdGrid, crowd = Crowd, chambers = Chambers,
                cells = soil.Cells, moisture = soil.Moisture, digPher = DigPher, trailPher = TrailPher, buildPher = BuildPher,
                heightMap = soil.HeightMap, initialHeight = soil.InitialHeight, ants = Ants, intents = intents,
            }.Schedule(Ants.Length, 64, h);

            h = new AntApplyJob
            {
                grid = g, p = p, soil = soil.Edit,
                ants = Ants, intents = intents,
                digPher = DigPher, trailPher = TrailPher, buildPher = BuildPher,
                stats = Stats, heightMap = soil.HeightMap, initialHeight = soil.InitialHeight, chambers = Chambers,
            }.Schedule(h);

            if (tick % 100 == 0) // Duftstoffe verfliegen (alle 5 simulierten Sekunden)
            {
                float sec = 100 * tickSeconds;
                h = new PheromoneDecayJob
                {
                    digFactor = math.pow(0.5f, sec / math.max(1f, s.digHalfLife)),
                    trailFactor = math.pow(0.5f, sec / math.max(1f, s.trailHalfLife)),
                    buildFactor = math.exp(-sec / math.max(1f, s.buildLifetime)),
                    digPher = DigPher, trailPher = TrailPher, buildPher = BuildPher,
                }.Schedule(g.CellCount, 4096, h);
            }
            return h;
        }

        /// <summary>
        /// Nach den Ticks (Jobs fertig): Grab-Stopp nachführen (Toffin et al. 2009). Die Kolonie gräbt, bis das
        /// Nest etwa nestVolumePerAnt mm³ pro Ameise groß ist. Kurz davor wird das Graben langsamer (S-Kurve).
        /// </summary>
        public void AfterTicks()
        {
            int volume = Stats[AntStat.NestVolume];
            if (volume <= 0) return; // noch nicht gemessen
            DigDemand = math.saturate((1f - volume / NestTarget) * 4f);
        }

        public void Dispose()
        {
            if (Ants.IsCreated) Ants.Dispose();
            if (intents.IsCreated) intents.Dispose();
            if (DigPher.IsCreated) DigPher.Dispose();
            if (TrailPher.IsCreated) TrailPher.Dispose();
            if (BuildPher.IsCreated) BuildPher.Dispose();
            if (Chambers.IsCreated) Chambers.Dispose();
            if (Crowd.IsCreated) Crowd.Dispose();
            if (Stats.IsCreated) Stats.Dispose();
        }
    }
}
