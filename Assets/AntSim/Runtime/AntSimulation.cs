using System.Diagnostics;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;
using UnityEngine;
using UnityEngine.Rendering;
using Debug = UnityEngine.Debug;

namespace AntSim
{
    /// <summary>
    /// Herzstück des Physik-Prototyps: hält den Erdblock (Voxel), die Ameisen und startet jeden Frame
    /// die Burst-Jobs für Ameisen, Bodenphysik, Feuchte und Duftstoffe. Zeichnet alles per GPU-Instancing.
    /// </summary>
    public class AntSimulation : MonoBehaviour
    {
        public SimSettings settings = new SimSettings();

        // Wenn sich die Standardwerte im Code ändern, werden alte, in der Szene gespeicherte Werte ersetzt.
        const int CurrentSettingsVersion = 5;
        [SerializeField, HideInInspector] int settingsVersion;

        [Header("Zeit")]
        [Tooltip("1 = Echtzeit")] public float timeScale = 1f;
        public bool paused;
        public const float TickSeconds = 0.05f;   // feste Simulations-Schrittweite (20 Ticks pro Sekunde)
        public int maxTicksPerFrame = 60;

        [Header("Ansicht")]
        public bool showPheromones;
        public CutInfo cut;
        public bool shadows = true;

        // ---- Simulationsdaten ----
        public GridInfo Grid { get; private set; }
        NativeArray<byte> cells;
        NativeArray<float> moisture, moistureTmp;
        NativeArray<float> digPher, trailPher, buildPher;
        NativeArray<byte> chunkDirty, chunkActive;
        NativeArray<int> heightMap, initialHeight, crowd;
        NativeArray<float4> chambers;
        const int MaxChambers = 64;
        CrowdGrid crowdGrid;
        float digDemand = 1f;
        NativeArray<Ant> ants;
        NativeArray<AntIntent> intents;
        NativeArray<int> stats;
        SimParams simParams;
        bool initialized;
        double tickAccumulator;
        long tickCounter;
        uint seed = 12345;
        int3 nestEntrance;

        // ---- Darstellung ----
        const int MeshPool = 16;
                MeshBuffers[] meshBuffers;
        Mesh[] chunkMeshes;
        GameObject chunkRoot;
        Material[] soilMaterials;
        Material antMaterial, grainMaterial, trailMaterial, digMaterial, frameMaterial, tableMaterial;
        Mesh antMesh, cubeMesh;
        NativeArray<Matrix4x4> antMatrices, grainMatrices, trailMatrices, digMatrices;
        int trailCount, digCount, pheromoneFrame;
        NativeArray<double> statSum;
        NativeArray<int> renderCounts;
        int lastCutSide = -1, lastCutDepth = -1;
        bool staticSceneBuilt;
        Light sun;

        // ---- Anzeige-Werte ----
        public float SimMilliseconds { get; private set; }
        public float AverageMoisture { get; private set; }
        public int Dug => initialized ? stats[Stat.Dug] : 0;
        public int Dropped => initialized ? stats[Stat.Dropped] : 0;
        public int Collapses => initialized ? stats[Stat.Collapses] : 0;
        /// <summary>0..1: Wie weit ist das Nest für die jetzige Koloniegröße fertig gegraben?</summary>
        public float NestProgress => initialized ? math.saturate(stats[Stat.NestVolume] / NestTarget) : 0f;
        public int Chambers => initialized ? stats[Stat.Chambers] : 0;
        float NestTarget => math.max(1f, settings.nestVolumePerAnt * ActiveAnts * math.pow(Grid.cell * 10f, -3f));
        /// <summary>Höchste ursprüngliche Erdoberfläche (Zelle), Bezug für den Schnitt von oben.</summary>
        public int SoilTop { get; private set; }
        public int CarryingAnts { get; private set; }
        /// <summary>Schon geschlüpfte Arbeiterinnen (bei wachsender Kolonie weniger als AntCount).</summary>
        public int ActiveAnts => initialized ? stats[Stat.Hatched] : 0;
        /// <summary>Zufallszahl dieses Nests. Im Inspector unter randomSeed eintragen, um es genau so wieder zu bekommen.</summary>
        public uint RandomSeedUsed { get; private set; }
        public double SimulatedSeconds { get; private set; }
        /// <summary>Tatsächlich erreichter Zeitraffer (kann bei schwachem PC unter dem gewählten liegen).</summary>
        public float EffectiveSpeed { get; private set; }
        public int AntCount => initialized ? ants.Length : 0;
        float statTimer;

        struct MeshBuffers
        {
            public NativeArray<float3> vertices, normals;
            public NativeArray<float2> uvs;
            public NativeArray<int> indices, counts, vertexMap;
            public NativeArray<float> density;

            public static MeshBuffers Create()
            {
                return new MeshBuffers
                {
                    vertices = new NativeArray<float3>(SurfaceNetsJob.MaxVertices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                    normals = new NativeArray<float3>(SurfaceNetsJob.MaxVertices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                    uvs = new NativeArray<float2>(SurfaceNetsJob.MaxVertices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                    indices = new NativeArray<int>(SurfaceNetsJob.MaxIndices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                    vertexMap = new NativeArray<int>(SurfaceNetsJob.MaxVertices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                    counts = new NativeArray<int>(1 + 2 * SurfaceNetsJob.Submeshes, Allocator.Persistent),
                    density = new NativeArray<float>(SurfaceNetsJob.MaxDensity, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                };
            }

            public void Dispose()
            {
                if (vertices.IsCreated) vertices.Dispose();
                if (normals.IsCreated) normals.Dispose();
                if (uvs.IsCreated) uvs.Dispose();
                if (indices.IsCreated) indices.Dispose();
                if (counts.IsCreated) counts.Dispose();
                if (vertexMap.IsCreated) vertexMap.Dispose();
                if (density.IsCreated) density.Dispose();
            }
        }

        // Startet die Simulation automatisch, auch in einer leeren Szene (einfach auf Play drücken).
        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
        static void AutoStart()
        {
#if UNITY_2023_1_OR_NEWER
            var existing = Object.FindAnyObjectByType<AntSimulation>();
#else
            var existing = Object.FindObjectOfType<AntSimulation>();
#endif
            if (existing == null)
                new GameObject("AntSimulation").AddComponent<AntSimulation>();
        }

        void OnValidate() => UpgradeSettings();

        void UpgradeSettings()
        {
            if (settingsVersion >= CurrentSettingsVersion) return;
            if (settingsVersion > 0) Debug.Log("[AntSim] Neue Standardwerte der Simulation übernommen.");
            settings = new SimSettings();
            settingsVersion = CurrentSettingsVersion;
        }

        void Start()
        {
            UpgradeSettings();
            Application.targetFrameRate = -1;
            BuildStaticScene();
            Init();
        }

        void OnDestroy()
        {
            DisposeSimulation();
            DisposeRendering();
        }

        // =====================================================================
        // Aufbau
        // =====================================================================

        void Init()
        {
            var s = settings;
            // Zufall, der sich wiederholen lässt: gleiche Zahl = gleiches Nest.
            RandomSeedUsed = s.randomSeed != 0 ? (uint)s.randomSeed : (uint)UnityEngine.Random.Range(1, 1000000);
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

            antMatrices = new NativeArray<Matrix4x4>(ants.Length, Allocator.Persistent);
            grainMatrices = new NativeArray<Matrix4x4>(ants.Length, Allocator.Persistent);
            renderCounts = new NativeArray<int>(4, Allocator.Persistent);

            new HeightMapJob { grid = g, cells = cells, heightMap = heightMap }.Schedule(g.ColumnCount, 64).Complete();

            CreateChunkObjects();
            for (int i = 0; i < chunkDirty.Length; i++) chunkDirty[i] = 1;
            while (RemeshDirtyChunks(MeshPool) > 0) { }

            tickAccumulator = 0;
            tickCounter = 0;
            SimulatedSeconds = 0;
            initialized = true;
        }

        void GenerateSoil()
        {
            var g = Grid;
            var s = settings;
            SoilTop = 0;
            for (int z = 0; z < g.size.z; z++)
            for (int x = 0; x < g.size.x; x++)
            {
                float n = Mathf.PerlinNoise(x * 0.025f + 3.1f, z * 0.025f + 7.3f) - 0.5f;
                int h = Mathf.Clamp(s.soilHeight + Mathf.RoundToInt(n * 10f), 1, g.size.y - 20);
                for (int y = 0; y < h; y++)
                {
                    int i = g.Index(x, y, z);
                    cells[i] = CellType.Soil;
                    moisture[i] = Mathf.Clamp01(s.startMoisture); // überall gleich feucht (Nass/Trocken kommt später)
                }
                initialHeight[x + g.size.x * z] = h;
                SoilTop = math.max(SoilTop, h);
            }
        }

        /// <summary>
        /// Gründungskammer: Wie bei einer echten Lasius-Kolonie hat die Königin einen kurzen Schacht mit Kammer
        /// gegraben. Dort riecht es nach Grabduft – hier setzen die Arbeiterinnen an.
        /// Der Schacht liegt direkt an der vorderen Scheibe, damit man das Nest von Anfang an sieht.
        /// </summary>
        void DigFoundingChamber()
        {
            var g = Grid;
            int cx = g.size.x / 2, cz = 2;
            int top = g.size.y - 1;
            while (top > 0 && cells[g.Index(cx, top, cz)] == CellType.Air) top--;
            int depth = Mathf.Min(25, top - 2);           // ca. 2,5 cm tief
            for (int y = top - depth; y <= top; y++)
            for (int z = cz - 2; z <= cz + 2; z++)
            for (int x = cx - 2; x <= cx + 2; x++)
            {
                // 5 × 5 mm Schacht, unten etwas breiter (Kammer)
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
            // Die Gründungskammer ist die erste Kammer des Nests.
            chambers[0] = new float4(cx, top - depth + 2, cz, 1f);
            stats[Stat.Chambers] = 1;
        }

        /// <summary>Freie Zelle in der Gründungskammer (dort schlüpfen neue Arbeiterinnen).</summary>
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

        void CreateChunkObjects()
        {
            var g = Grid;
            if (chunkRoot != null) Destroy(chunkRoot);
            chunkRoot = new GameObject("Erdblock (Chunks)");
            chunkRoot.transform.SetParent(transform, false);
            chunkMeshes = new Mesh[g.ChunkCount];

            for (int cz = 0; cz < g.chunks.z; cz++)
            for (int cy = 0; cy < g.chunks.y; cy++)
            for (int cx = 0; cx < g.chunks.x; cx++)
            {
                int ci = g.ChunkIndex(new int3(cx, cy, cz));
                var go = new GameObject($"Chunk {cx},{cy},{cz}");
                go.transform.SetParent(chunkRoot.transform, false);
                var mesh = new Mesh { name = go.name, indexFormat = IndexFormat.UInt32 };
                mesh.MarkDynamic();
                go.AddComponent<MeshFilter>().sharedMesh = mesh;
                var mr = go.AddComponent<MeshRenderer>();
                mr.sharedMaterials = soilMaterials;
                mr.shadowCastingMode = ShadowCastingMode.On;
                mr.receiveShadows = true;
                chunkMeshes[ci] = mesh;
            }

            if (meshBuffers == null)
            {
                meshBuffers = new MeshBuffers[MeshPool];
                for (int i = 0; i < MeshPool; i++) meshBuffers[i] = MeshBuffers.Create();
            }
        }

        /// <summary>Kamera, Licht, Tisch, Glasrahmen und Materialien – einmalig.</summary>
        void BuildStaticScene()
        {
            if (staticSceneBuilt) return;
            staticSceneBuilt = true;

            var grain = SimMaterials.GrainTexture();
            soilMaterials = new[]
            {
                SimMaterials.Lit(new Color(0.55f, 0.42f, 0.30f), grain, 0.05f), // trocken
                SimMaterials.Lit(new Color(0.42f, 0.31f, 0.21f), grain, 0.10f), // erdfeucht
                SimMaterials.Lit(new Color(0.31f, 0.22f, 0.15f), grain, 0.20f), // feucht
                SimMaterials.Lit(new Color(0.21f, 0.15f, 0.10f), grain, 0.45f), // nass
                SimMaterials.Lit(new Color(0.62f, 0.50f, 0.36f), grain, 0.05f), // lose, trocken
                SimMaterials.Lit(new Color(0.40f, 0.30f, 0.21f), grain, 0.15f), // lose, feucht
            };
            antMaterial = SimMaterials.Lit(new Color(0.05f, 0.045f, 0.04f), null, 0.6f);
            grainMaterial = SimMaterials.Lit(new Color(0.50f, 0.38f, 0.26f), grain, 0.1f);
            trailMaterial = SimMaterials.Unlit(new Color(0.25f, 0.65f, 1f));
            digMaterial = SimMaterials.Unlit(new Color(1f, 0.55f, 0.1f));
            frameMaterial = SimMaterials.Lit(new Color(0.12f, 0.12f, 0.13f), null, 0.7f);
            tableMaterial = SimMaterials.Lit(new Color(0.33f, 0.24f, 0.17f), null, 0.3f);

            antMesh = MeshFactory.Ant();
            cubeMesh = MeshFactory.Cube();

            trailMatrices = new NativeArray<Matrix4x4>(65536, Allocator.Persistent);
            digMatrices = new NativeArray<Matrix4x4>(65536, Allocator.Persistent);

            EnsureCameraAndLight();
            BuildFrameAndTable();
        }

        void EnsureCameraAndLight()
        {
            var s = settings;
            var cam = Camera.main;
            if (cam == null)
            {
                var go = new GameObject("Main Camera");
                go.tag = "MainCamera";
                cam = go.AddComponent<Camera>();
            }
            cam.nearClipPlane = 0.05f;
            cam.farClipPlane = 2000f;
            cam.clearFlags = CameraClearFlags.SolidColor;
            cam.backgroundColor = new Color(0.10f, 0.11f, 0.12f);
            var ctrl = cam.GetComponent<TerrariumCamera>();
            if (ctrl == null) ctrl = cam.gameObject.AddComponent<TerrariumCamera>();
            ctrl.target = new Vector3(0f, s.sizeY * s.cellSize * 0.45f, 0f);
            ctrl.distance = Mathf.Max(s.sizeX, s.sizeY) * s.cellSize * 2.2f;

            if (GetComponent<AntHud>() == null) gameObject.AddComponent<AntHud>();

            sun = RenderSettings.sun;
            if (sun == null)
            {
                var lgo = new GameObject("Licht (Sonne)");
                sun = lgo.AddComponent<Light>();
                sun.type = LightType.Directional;
                sun.intensity = 1.1f;
                sun.color = new Color(1f, 0.96f, 0.9f);
                lgo.transform.rotation = Quaternion.Euler(55f, -35f, 0f);
                RenderSettings.sun = sun;
            }
            sun.shadows = shadows ? LightShadows.Soft : LightShadows.None;

            RenderSettings.ambientMode = AmbientMode.Flat;
            RenderSettings.ambientLight = new Color(0.42f, 0.42f, 0.46f);
        }

        public void SetShadows(bool on)
        {
            shadows = on;
            if (sun != null) sun.shadows = on ? LightShadows.Soft : LightShadows.None;
        }

        void BuildFrameAndTable()
        {
            var s = settings;
            float w = s.sizeX * s.cellSize, h = s.sizeY * s.cellSize, d = s.sizeZ * s.cellSize;
            float bar = 0.35f;
            var root = new GameObject("Terrarium-Rahmen");
            root.transform.SetParent(transform, false);

            void Box(string name, Vector3 center, Vector3 size, Material mat)
            {
                var go = new GameObject(name);
                go.transform.SetParent(root.transform, false);
                go.transform.localPosition = center;
                go.transform.localScale = size;
                go.AddComponent<MeshFilter>().sharedMesh = cubeMesh;
                go.AddComponent<MeshRenderer>().sharedMaterial = mat;
            }

            float hx = w * 0.5f + bar * 0.5f, hz = d * 0.5f + bar * 0.5f;
            // senkrechte Kanten
            Box("Kante", new Vector3(-hx, h * 0.5f, -hz), new Vector3(bar, h, bar), frameMaterial);
            Box("Kante", new Vector3(hx, h * 0.5f, -hz), new Vector3(bar, h, bar), frameMaterial);
            Box("Kante", new Vector3(-hx, h * 0.5f, hz), new Vector3(bar, h, bar), frameMaterial);
            Box("Kante", new Vector3(hx, h * 0.5f, hz), new Vector3(bar, h, bar), frameMaterial);
            // obere und untere Kanten
            foreach (float y in new[] { -bar * 0.5f, h + bar * 0.5f })
            {
                Box("Kante", new Vector3(0, y, -hz), new Vector3(w + bar * 2, bar, bar), frameMaterial);
                Box("Kante", new Vector3(0, y, hz), new Vector3(w + bar * 2, bar, bar), frameMaterial);
                Box("Kante", new Vector3(-hx, y, 0), new Vector3(bar, bar, d), frameMaterial);
                Box("Kante", new Vector3(hx, y, 0), new Vector3(bar, bar, d), frameMaterial);
            }
            // Bodenplatte und Tisch
            Box("Bodenplatte", new Vector3(0, -bar * 0.5f, 0), new Vector3(w, bar, d), frameMaterial);
            Box("Tisch", new Vector3(0, -bar - 1f, 0), new Vector3(w * 4f, 2f, d * 5f), tableMaterial);
        }

        // =====================================================================
        // Ablauf pro Frame
        // =====================================================================

        void Update()
        {
            if (!initialized) return;

            int ticks = 0;
            if (!paused)
            {
                tickAccumulator += Time.unscaledDeltaTime * timeScale / TickSeconds;
                ticks = (int)tickAccumulator;
                if (ticks > maxTicksPerFrame)
                {
                    ticks = maxTicksPerFrame; // Rechner kommt nicht hinterher: Zeitraffer wird gedeckelt
                    tickAccumulator = 0;
                }
                else
                {
                    tickAccumulator -= ticks;
                }
            }

            var sw = Stopwatch.StartNew();
            if (ticks > 0)
            {
                ScheduleTicks(ticks).Complete();
                UpdateDigDemand();
            }
            SimulatedSeconds += ticks * TickSeconds;
            if (Time.unscaledDeltaTime > 0f)
                EffectiveSpeed = Mathf.Lerp(EffectiveSpeed, ticks * TickSeconds / Time.unscaledDeltaTime, 0.05f);

            if (cut.side != lastCutSide || cut.depth != lastCutDepth)
            {
                lastCutSide = cut.side;
                lastCutDepth = cut.depth;
                for (int i = 0; i < chunkDirty.Length; i++) chunkDirty[i] = 1;
            }
            RemeshDirtyChunks(MeshPool);
            SimMilliseconds = Mathf.Lerp(SimMilliseconds, (float)sw.Elapsed.TotalMilliseconds, 0.1f);

            DrawAnts();
            if (showPheromones) DrawPheromones();

            statTimer -= Time.unscaledDeltaTime;
            if (statTimer <= 0f)
            {
                statTimer = 1f;
                UpdateStats();
            }
        }

        JobHandle ScheduleTicks(int ticks)
        {
            var g = Grid;
            JobHandle h = default;
            for (int t = 0; t < ticks; t++)
            {
                tickCounter++;

                if (tickCounter % 10 == 0) // Geländehöhe ändert sich langsam
                    h = new HeightMapJob { grid = g, cells = cells, heightMap = heightMap }.Schedule(g.ColumnCount, 64, h);
                if (tickCounter % 200 == 0) // Nestgröße messen (für den Grab-Stopp)
                    h = new NestVolumeJob { grid = g, cells = cells, initialHeight = initialHeight, stats = stats }.Schedule(h);

                if (settings.colonyGrows && tickCounter % 20 == 0)
                    h = new HatchJob
                    {
                        grid = g, tick = tickCounter, startWorkers = settings.startWorkers, seed = RandomSeedUsed,
                        ticksPerHatch = (long)math.max(1f, settings.hatchSeconds / TickSeconds),
                        fallback = nestEntrance, cells = cells, chambers = chambers, ants = ants, stats = stats,
                    }.Schedule(h);

                h = new CrowdCountJob { crowdGrid = crowdGrid, ants = ants, crowd = crowd }.Schedule(h);

                h = new AntDecideJob
                {
                    grid = g, p = simParams, dt = TickSeconds, nestEntrance = nestEntrance,
                    digDemand = digDemand, crowdGrid = crowdGrid, crowd = crowd, chambers = chambers,
                    cells = cells, moisture = moisture, digPher = digPher, trailPher = trailPher, buildPher = buildPher, heightMap = heightMap,
                    initialHeight = initialHeight, ants = ants, intents = intents,
                }.Schedule(ants.Length, 64, h);

                h = new AntApplyJob
                {
                    grid = g, p = simParams, activeTicks = 40,
                    ants = ants, intents = intents, cells = cells, moisture = moisture,
                    digPher = digPher, trailPher = trailPher, buildPher = buildPher,
                    chunkDirty = chunkDirty, chunkActive = chunkActive, stats = stats, heightMap = heightMap,
                    initialHeight = initialHeight, chambers = chambers,
                }.Schedule(h);

                h = new GrainPhysicsJob
                {
                    grid = g, p = simParams, rng = new Unity.Mathematics.Random((RandomSeedUsed ^ (uint)(tickCounter * 2654435761L)) | 1u),
                    fullSweep = tickCounter % 200 == 0, activeTicks = 40,
                    cells = cells, moisture = moisture, chunkDirty = chunkDirty, chunkActive = chunkActive, stats = stats,
                }.Schedule(h);

                if (tickCounter % 100 == 0) // Feuchte alle 5 simulierten Sekunden
                {
                    h = new MoistureJob
                    {
                        grid = g, p = simParams, seconds = 100 * TickSeconds,
                        cells = cells, moistureIn = moisture, moistureOut = moistureTmp, chunkDirty = chunkDirty,
                    }.Schedule(g.CellCount, 1024, h);
                    h = new CopyFloatJob { src = moistureTmp, dst = moisture }.Schedule(g.CellCount, 4096, h);
                }

                if (tickCounter % 100 == 0) // Duftstoffe verfliegen (alle 5 simulierten Sekunden)
                {
                    float sec = 100 * TickSeconds;
                    h = new PheromoneDecayJob
                    {
                        digFactor = math.pow(0.5f, sec / math.max(1f, settings.digHalfLife)),
                        trailFactor = math.pow(0.5f, sec / math.max(1f, settings.trailHalfLife)),
                        buildFactor = math.exp(-sec / math.max(1f, settings.buildLifetime)),
                        digPher = digPher, trailPher = trailPher, buildPher = buildPher,
                    }.Schedule(g.CellCount, 4096, h);
                }
            }
            return h;
        }

        /// <summary>Baut bis zu maxChunks geänderte Chunks neu (parallel). Gibt die Anzahl zurück.</summary>
        int RemeshDirtyChunks(int maxChunks)
        {
            var g = Grid;
            var todo = new int[Mathf.Min(maxChunks, MeshPool)];
            int n = 0;
            for (int i = 0; i < chunkDirty.Length && n < todo.Length; i++)
            {
                if (chunkDirty[i] == 0) continue;
                chunkDirty[i] = 0;
                todo[n++] = i;
            }
            if (n == 0) return 0;

            var handles = new NativeArray<JobHandle>(n, Allocator.Temp);
            for (int k = 0; k < n; k++)
            {
                int ci = todo[k];
                int3 c = new int3(ci % g.chunks.x, (ci / g.chunks.x) % g.chunks.y, ci / (g.chunks.x * g.chunks.y));
                var b = meshBuffers[k];
                handles[k] = new SurfaceNetsJob
                {
                    grid = g, cut = cut, chunk = c, textureTile = 1.5f,
                    cells = cells, moisture = moisture,
                    vertices = b.vertices, normals = b.normals, uvs = b.uvs, indices = b.indices,
                    vertexMap = b.vertexMap, density = b.density, counts = b.counts,
                }.Schedule();
            }
            JobHandle.CompleteAll(handles);
            handles.Dispose();

            for (int k = 0; k < n; k++)
            {
                var b = meshBuffers[k];
                var mesh = chunkMeshes[todo[k]];
                int vc = b.counts[0];
                mesh.Clear();
                if (vc == 0) continue;
                mesh.SetVertices(b.vertices, 0, vc);
                mesh.SetNormals(b.normals, 0, vc);
                mesh.SetUVs(0, b.uvs, 0, vc);
                mesh.subMeshCount = SurfaceNetsJob.Submeshes;
                for (int s = 0; s < SurfaceNetsJob.Submeshes; s++)
                {
                    int start = b.counts[1 + s];
                    int len = b.counts[7 + s];
                    mesh.SetIndices(b.indices, start, len, MeshTopology.Triangles, s, false);
                }
                mesh.RecalculateBounds();
            }
            return n;
        }

        void DrawAnts()
        {
            new AntMatrixJob
            {
                grid = Grid, cut = cut, antScale = 1f,
                ants = ants, cells = cells,
                antMatrices = antMatrices, grainMatrices = grainMatrices, counts = renderCounts,
            }.Schedule().Complete();

            int na = renderCounts[0], ng = renderCounts[1];
            CarryingAnts = ng;
            var bounds = new Bounds(Vector3.zero, Vector3.one * 1000f);
            DrawInstanced(antMesh, antMaterial, antMatrices, na, bounds, true);
            DrawInstanced(cubeMesh, grainMaterial, grainMatrices, ng, bounds, true);
        }

        void DrawPheromones()
        {
            // Der Duft-Scan über alle Zellen ist teuer, darum nur alle 10 Frames neu.
            if (pheromoneFrame-- <= 0)
            {
                pheromoneFrame = 10;
                new PheromoneViewJob
                {
                    grid = Grid, cut = cut, digPher = digPher, trailPher = trailPher,
                    trailMatrices = trailMatrices, digMatrices = digMatrices, counts = renderCounts,
                }.Schedule().Complete();
                trailCount = renderCounts[0];
                digCount = renderCounts[1];
            }
            var bounds = new Bounds(Vector3.zero, Vector3.one * 1000f);
            DrawInstanced(cubeMesh, trailMaterial, trailMatrices, trailCount, bounds, false);
            DrawInstanced(cubeMesh, digMaterial, digMatrices, digCount, bounds, false);
        }

        static void DrawInstanced(Mesh mesh, Material mat, NativeArray<Matrix4x4> matrices, int count, Bounds bounds, bool castShadows)
        {
            if (count <= 0) return;
            var rp = new RenderParams(mat)
            {
                worldBounds = bounds,
                shadowCastingMode = castShadows ? ShadowCastingMode.On : ShadowCastingMode.Off,
                receiveShadows = true,
            };
            const int batch = 1023;
            for (int start = 0; start < count; start += batch)
                Graphics.RenderMeshInstanced(rp, mesh, 0, matrices, math.min(batch, count - start), start);
        }

        /// <summary>
        /// Grab-Stopp (Toffin et al. 2009): Die Kolonie gräbt, bis das Nest etwa nestVolumePerAnt mm³ pro Ameise
        /// groß ist. Kurz davor wird das Graben langsamer, wie die S-Kurve im echten Experiment.
        /// </summary>
        void UpdateDigDemand()
        {
            int volume = stats[Stat.NestVolume];
            if (volume <= 0) return; // noch nicht gemessen
            digDemand = math.saturate((1f - volume / NestTarget) * 4f);
        }

        void UpdateStats()
        {
            if (!statSum.IsCreated) statSum = new NativeArray<double>(2, Allocator.Persistent);
            new MoistureStatsJob { cells = cells, moisture = moisture, result = statSum }.Schedule().Complete();
            AverageMoisture = statSum[1] > 0 ? (float)(statSum[0] / statSum[1]) : 0f;
        }

        // =====================================================================
        // Aktionen für das Bedienfeld
        // =====================================================================

        public void Restart()
        {
            DisposeSimulation();
            if (chunkRoot != null) Destroy(chunkRoot);
            chunkRoot = null;
            lastCutSide = lastCutDepth = -1;
            Init();
        }

        /// <summary>Gießt Wasser auf die Erde um eine Spalte (x, z) herum.</summary>
        public void WaterAt(int cx, int cz, int radius = 14, float amount = 0.6f)
        {
            if (!initialized) return;
            var g = Grid;
            for (int z = cz - radius; z <= cz + radius; z++)
            for (int x = cx - radius; x <= cx + radius; x++)
            {
                if (x < 0 || z < 0 || x >= g.size.x || z >= g.size.z) continue;
                float r = math.length(new float2(x - cx, z - cz)) / radius;
                if (r > 1f) continue;
                float add = amount * (1f - r * r);
                int y = g.size.y - 1;
                while (y >= 0 && cells[g.Index(x, y, z)] == CellType.Air) y--;
                for (int k = 0; k < 8 && y - k >= 0; k++)
                {
                    int i = g.Index(x, y - k, z);
                    if (cells[i] == CellType.Air) continue;
                    moisture[i] = math.saturate(moisture[i] + add * (1f - k * 0.1f));
                    SoilUtil.MarkChanged(g, new int3(x, y - k, z), chunkDirty, chunkActive, 40);
                }
            }
        }

        public void WaterCenter() => WaterAt(Grid.size.x / 2, Grid.size.z / 2, 40, 0.7f);

        /// <summary>Trocknet den ganzen Boden stark aus – gut, um Einstürze zu beobachten.</summary>
        public void DryOut()
        {
            if (!initialized) return;
            for (int i = 0; i < moisture.Length; i++) moisture[i] *= 0.25f;
            for (int i = 0; i < chunkDirty.Length; i++)
            {
                chunkDirty[i] = 1;
                chunkActive[i] = 60;
            }
        }

        /// <summary>Findet die erste sichtbare Bodenzelle entlang eines Strahls (z. B. Mausklick).</summary>
        public bool RaycastSoil(Ray ray, out int3 hit)
        {
            hit = default;
            if (!initialized) return false;
            var g = Grid;
            float step = g.cell * 0.25f;
            float3 o = ray.origin, d = ray.direction;
            for (float t = 0f; t < 500f; t += step)
            {
                int3 c = g.WorldToCell(o + d * t);
                if (!g.InBounds(c)) continue;
                if (cells[g.Index(c)] != CellType.Air && !cut.IsCut(c, g.size))
                {
                    hit = c;
                    return true;
                }
            }
            return false;
        }

        // =====================================================================
        // Aufräumen
        // =====================================================================

        void DisposeSimulation()
        {
            initialized = false;
            if (cells.IsCreated) cells.Dispose();
            if (moisture.IsCreated) moisture.Dispose();
            if (moistureTmp.IsCreated) moistureTmp.Dispose();
            if (digPher.IsCreated) digPher.Dispose();
            if (trailPher.IsCreated) trailPher.Dispose();
            if (buildPher.IsCreated) buildPher.Dispose();
            if (chunkDirty.IsCreated) chunkDirty.Dispose();
            if (chunkActive.IsCreated) chunkActive.Dispose();
            if (heightMap.IsCreated) heightMap.Dispose();
            if (initialHeight.IsCreated) initialHeight.Dispose();
            if (crowd.IsCreated) crowd.Dispose();
            if (chambers.IsCreated) chambers.Dispose();
            if (ants.IsCreated) ants.Dispose();
            if (intents.IsCreated) intents.Dispose();
            if (stats.IsCreated) stats.Dispose();
            if (antMatrices.IsCreated) antMatrices.Dispose();
            if (grainMatrices.IsCreated) grainMatrices.Dispose();
            if (renderCounts.IsCreated) renderCounts.Dispose();
            if (statSum.IsCreated) statSum.Dispose();
        }

        void DisposeRendering()
        {
            if (meshBuffers != null)
                foreach (var b in meshBuffers) b.Dispose();
            meshBuffers = null;
            if (trailMatrices.IsCreated) trailMatrices.Dispose();
            if (digMatrices.IsCreated) digMatrices.Dispose();
        }
    }
}
