using System;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Schnittstelle Ameisen → Boden: Das ist der EINZIGE Weg, wie Ameisen den Boden verändern.
    /// Ameisen nehmen ein Korn heraus (TakeGrain) oder legen eins ab (PlaceGrain). Alles, was danach mit
    /// dem Sand passiert (abbröckeln, rutschen, Feuchte, neu zeichnen), regelt die Sandphysik selbst.
    /// Lesen dürfen Ameisen Cells, Moisture, HeightMap und InitialHeight direkt (nur lesend).
    /// </summary>
    public struct SoilEdit
    {
        public GridInfo grid;
        public int activeTicks;
        public NativeArray<byte> cells;
        public NativeArray<float> moisture;
        public NativeArray<byte> chunkDirty;
        public NativeArray<byte> chunkActive;
        public NativeArray<uint> chunkLayers;
        public NativeArray<byte> chunkWet;
        public NativeArray<byte> columnDirty;

        public bool IsAir(int3 q) => grid.InBounds(q) && cells[grid.Index(q)] == CellType.Air;

        /// <summary>
        /// Löst das Korn in Zelle index (Erde oder loser Sand). Gibt false zurück, wenn dort nichts liegt.
        /// grainMoisture ist die Feuchte des Korns (die Ameise trägt sie mit).
        /// </summary>
        public bool TakeGrain(int index, out float grainMoisture)
        {
            if (cells[index] == CellType.Air)
            {
                grainMoisture = 0f;
                return false;
            }
            grainMoisture = moisture[index];
            cells[index] = CellType.Air;
            moisture[index] = 0f;
            int3 q = grid.Coord(index);
            SoilUtil.MarkChanged(grid, q, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
            LoosenCrumbs(q);
            return true;
        }

        /// <summary>Legt ein loses Korn mit der Feuchte m in die leere Zelle index. False, wenn sie belegt ist.</summary>
        public bool PlaceGrain(int index, float m)
        {
            if (cells[index] != CellType.Air) return false;
            cells[index] = CellType.Loose;
            moisture[index] = m;
            SoilUtil.MarkChanged(grid, grid.Coord(index), chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
            return true;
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
                    SoilUtil.MarkChanged(grid, q, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
                }
            }
        }
    }

    /// <summary>
    /// Bereich Sandphysik: der Erdblock (Körner-Raster mit Feuchte) und alles, was der Sand von selbst tut.
    /// Braucht nichts aus UnityEngine (läuft auch ohne Unity, z. B. im Test-Werkzeug).
    /// Liest nichts von den Ameisen.
    /// </summary>
    public sealed class SoilSystem : IDisposable
    {
        /// <summary>So viele Ticks schaut die Physik nach einer Änderung in einem Chunk genauer hin.</summary>
        public const int ActiveTicks = 40;

        public SoilSettings Settings { get; private set; }
        public GridInfo Grid { get; private set; }

        /// <summary>CellType je Zelle (Index über Grid.Index).</summary>
        public NativeArray<byte> Cells;
        /// <summary>Feuchte 0..1 je Zelle (Luft = 0).</summary>
        public NativeArray<float> Moisture;
        /// <summary>Höchste feste Zelle je Spalte (x + sizeX·z), wird alle 10 Ticks erneuert.</summary>
        public NativeArray<int> HeightMap;
        /// <summary>Ursprüngliche Geländehöhe je Spalte (ändert sich nie).</summary>
        public NativeArray<int> InitialHeight;
        /// <summary>1 = Chunk muss neu gezeichnet werden (setzt die Darstellung wieder auf 0).</summary>
        public NativeArray<byte> ChunkDirty;
        /// <summary>&gt; 0 = in diesem Chunk ist gerade etwas in Bewegung.</summary>
        public NativeArray<byte> ChunkActive;
        /// <summary>Je Chunk ein Bit pro Schicht (y): 1 = dort kann gerade etwas rutschen oder einbrechen.</summary>
        public NativeArray<uint> ChunkLayers;
        /// <summary>Zähler, Index siehe SoilStat.</summary>
        public NativeArray<int> Stats;

        /// <summary>Höchste ursprüngliche Erdoberfläche (Zelle).</summary>
        public int SoilTop { get; private set; }

        NativeArray<float> moistureTmp;
        NativeArray<byte> chunkWet;      // je Brick (8³ Zellen, SoilUtil.WetBrick): 1 = Feuchte beim nächsten Mal neu rechnen
        NativeArray<byte> chunkResult;   // Ergebnis des letzten Feuchte-Schritts je Brick
        NativeArray<byte> columnDirty;   // 1 = Höhenkarte dieser Spalte neu bestimmen
        NativeArray<uint> chunkAirLayers; // je Chunk: Schichten, in denen beim letzten Ansehen nichts zu tun war
        NativeArray<double> statSum;
        SoilParams p;
        uint seed;

        /// <summary>Schreibzugriff für die Ameisen (siehe SoilEdit).</summary>
        public SoilEdit Edit => new SoilEdit
        {
            grid = Grid, activeTicks = ActiveTicks,
            cells = Cells, moisture = Moisture, chunkDirty = ChunkDirty, chunkActive = ChunkActive, chunkLayers = ChunkLayers,
            chunkWet = chunkWet, columnDirty = columnDirty,
        };

        public void Init(SoilSettings s, uint seed)
        {
            Dispose();
            Settings = s;
            this.seed = seed;
            p = SoilParams.From(s);
            Grid = GridInfo.Create(s.sizeX, s.sizeY, s.sizeZ, s.cellSize);
            var g = Grid;
            Cells = new NativeArray<byte>(g.CellCount, Allocator.Persistent);
            Moisture = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            moistureTmp = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            ChunkDirty = new NativeArray<byte>(g.ChunkCount, Allocator.Persistent);
            ChunkActive = new NativeArray<byte>(g.ChunkCount, Allocator.Persistent);
            ChunkLayers = new NativeArray<uint>(g.ChunkCount, Allocator.Persistent);
            chunkWet = new NativeArray<byte>(SoilUtil.WetBrickCount(g), Allocator.Persistent);
            chunkResult = new NativeArray<byte>(SoilUtil.WetBrickCount(g), Allocator.Persistent);
            columnDirty = new NativeArray<byte>(g.ColumnCount, Allocator.Persistent);
            chunkAirLayers = new NativeArray<uint>(g.ChunkCount, Allocator.Persistent);
            HeightMap = new NativeArray<int>(g.ColumnCount, Allocator.Persistent);
            InitialHeight = new NativeArray<int>(g.ColumnCount, Allocator.Persistent);
            Stats = new NativeArray<int>(SoilStat.Count, Allocator.Persistent);
            statSum = new NativeArray<double>(2, Allocator.Persistent);
            Generate();
            UpdateHeightMapNow();
            MarkAllDirty();
        }

        void Generate()
        {
            var g = Grid;
            var s = Settings;
            SoilTop = 0;
            for (int z = 0; z < g.size.z; z++)
            for (int x = 0; x < g.size.x; x++)
            {
                // sanft gewelltes Gelände (±5 mm), unabhängig von UnityEngine, damit es im Test genauso aussieht
                float n = 0.5f * noise.cnoise(new float2(x * 0.025f + 3.1f, z * 0.025f + 7.3f));
                int h = math.clamp(s.soilHeight + (int)math.round(n * 10f), 1, g.size.y - 20);
                float m = math.saturate(s.startMoisture); // überall gleich feucht (Nass/Trocken kommt später)
                for (int y = 0; y < h; y++)
                {
                    int i = g.Index(x, y, z);
                    Cells[i] = CellType.Soil;
                    Moisture[i] = m;
                }
                InitialHeight[x + g.size.x * z] = h;
                SoilTop = math.max(SoilTop, h);
            }
        }

        /// <summary>Höhenkarte sofort neu berechnen (z. B. nach dem Aufbau).</summary>
        public void UpdateHeightMapNow() => ScheduleHeightMap(default, true).Complete();

        /// <summary>Höhenkarte erneuern – nur die Spalten, in denen sich seit dem letzten Mal etwas geändert hat (all = alle).</summary>
        public JobHandle ScheduleHeightMap(JobHandle dependsOn, bool all = false)
        {
            var g = Grid;
            return new HeightMapJob { grid = g, all = all, cells = Cells, columnDirty = columnDirty, heightMap = HeightMap }.Schedule(g.ColumnCount, 256, dependsOn);
        }

        /// <summary>
        /// Ein Simulationsschritt der Sandphysik (läuft nach den Ameisen): Körner fallen und rutschen,
        /// Erde bricht ein, alle 100 Ticks gleicht sich die Feuchte aus.
        /// </summary>
        public JobHandle ScheduleTick(long tick, float tickSeconds, JobHandle h)
        {
            var g = Grid;
            h = new GrainPhysicsJob
            {
                grid = g, p = p, rng = new Unity.Mathematics.Random((seed ^ (uint)(tick * 2654435761L)) | 1u),
                fullSweep = tick % 200 == 0, activeTicks = ActiveTicks,
                cells = Cells, moisture = Moisture, chunkDirty = ChunkDirty, chunkActive = ChunkActive, chunkLayers = ChunkLayers, stats = Stats,
                chunkWet = chunkWet, columnDirty = columnDirty, chunkAirLayers = chunkAirLayers,
            }.Schedule(h);

            if (tick % 100 == 0) // Feuchte alle 5 simulierten Sekunden
            {
                // Nur Bricks, in denen sich die Feuchte bewegt oder etwas gegraben/abgelegt wurde.
                h = new MoistureJob
                {
                    grid = g, p = p, seconds = 100 * tickSeconds,
                    cells = Cells, moistureIn = Moisture, initialHeight = InitialHeight, chunkWet = chunkWet,
                    moistureOut = moistureTmp, chunkResult = chunkResult, chunkDirty = ChunkDirty,
                }.Schedule(chunkResult.Length, 16, h);
                h = new CopyChunksJob { grid = g, chunkResult = chunkResult, src = moistureTmp, dst = Moisture }.Schedule(chunkResult.Length, 16, h);
                h = new MoistureWetJob { grid = g, chunkResult = chunkResult, chunkWet = chunkWet, chunkAirLayers = chunkAirLayers }.Schedule(h);
            }
            return h;
        }

        /// <summary>Leert eine Zelle beim Aufbau (z. B. Gründungskammer der Königin).</summary>
        public void Carve(int3 c)
        {
            var g = Grid;
            if (!g.InBounds(c)) return;
            int i = g.Index(c);
            Cells[i] = CellType.Air;
            Moisture[i] = 0f;
            SoilUtil.MarkChanged(g, c, ChunkDirty, ChunkActive, ChunkLayers, chunkWet, columnDirty, ActiveTicks);
        }

        public bool IsAir(int3 c) => Grid.InBounds(c) && Cells[Grid.Index(c)] == CellType.Air;

        /// <summary>Alles neu zeichnen und die Physik überall genau hinsehen lassen.</summary>
        public void MarkAllDirty()
        {
            for (int i = 0; i < ChunkDirty.Length; i++)
            {
                ChunkDirty[i] = 1;
                ChunkLayers[i] = ~0u;
            }
            for (int i = 0; i < chunkWet.Length; i++) chunkWet[i] = 1;
            for (int i = 0; i < columnDirty.Length; i++) columnDirty[i] = 1;
        }

        /// <summary>Wie viele Bricks (8³ Zellen) der nächste Feuchte-Schritt rechnen muss (Rest ruht) – für Messungen.</summary>
        public int MoistureBricksToCompute
        {
            get { int n = 0; for (int i = 0; i < chunkWet.Length; i++) n += chunkWet[i] != 0 ? 1 : 0; return n; }
        }

        /// <summary>Durchschnittliche Feuchte aller Bodenzellen.</summary>
        public float AverageMoisture()
        {
            new MoistureStatsJob { cells = Cells, moisture = Moisture, result = statSum }.Schedule().Complete();
            return statSum[1] > 0 ? (float)(statSum[0] / statSum[1]) : 0f;
        }

        /// <summary>Gießt Wasser auf die Erde um eine Spalte (x, z) herum.</summary>
        public void WaterAt(int cx, int cz, int radius = 14, float amount = 0.6f)
        {
            var g = Grid;
            for (int z = cz - radius; z <= cz + radius; z++)
            for (int x = cx - radius; x <= cx + radius; x++)
            {
                if (x < 0 || z < 0 || x >= g.size.x || z >= g.size.z) continue;
                float r = math.length(new float2(x - cx, z - cz)) / radius;
                if (r > 1f) continue;
                float add = amount * (1f - r * r);
                int y = g.size.y - 1;
                while (y >= 0 && Cells[g.Index(x, y, z)] == CellType.Air) y--;
                for (int k = 0; k < 8 && y - k >= 0; k++)
                {
                    int i = g.Index(x, y - k, z);
                    if (Cells[i] == CellType.Air) continue;
                    Moisture[i] = math.saturate(Moisture[i] + add * (1f - k * 0.1f));
                    SoilUtil.MarkChanged(g, new int3(x, y - k, z), ChunkDirty, ChunkActive, ChunkLayers, chunkWet, columnDirty, ActiveTicks);
                }
            }
        }

        /// <summary>Trocknet den ganzen Boden stark aus – gut, um Einstürze zu beobachten.</summary>
        public void DryOut()
        {
            for (int i = 0; i < Moisture.Length; i++) Moisture[i] *= 0.25f;
            for (int i = 0; i < ChunkDirty.Length; i++)
            {
                ChunkDirty[i] = 1;
                ChunkActive[i] = 60;
                ChunkLayers[i] = ~0u;
            }
            for (int i = 0; i < chunkWet.Length; i++) chunkWet[i] = 1;
        }

        public void Dispose()
        {
            if (Cells.IsCreated) Cells.Dispose();
            if (Moisture.IsCreated) Moisture.Dispose();
            if (moistureTmp.IsCreated) moistureTmp.Dispose();
            if (chunkWet.IsCreated) chunkWet.Dispose();
            if (chunkResult.IsCreated) chunkResult.Dispose();
            if (columnDirty.IsCreated) columnDirty.Dispose();
            if (chunkAirLayers.IsCreated) chunkAirLayers.Dispose();
            if (ChunkDirty.IsCreated) ChunkDirty.Dispose();
            if (ChunkActive.IsCreated) ChunkActive.Dispose();
            if (ChunkLayers.IsCreated) ChunkLayers.Dispose();
            if (HeightMap.IsCreated) HeightMap.Dispose();
            if (InitialHeight.IsCreated) InitialHeight.Dispose();
            if (Stats.IsCreated) Stats.Dispose();
            if (statSum.IsCreated) statSum.Dispose();
        }
    }
}
