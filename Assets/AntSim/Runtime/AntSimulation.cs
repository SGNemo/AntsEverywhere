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
    /// Unity-Hülle der Simulation: startet jeden Frame die Ticks von SimWorld (Boden + Ameisen),
    /// zeichnet den Erdblock (Surface Nets) und die Ameisen (GPU-Instancing) und nimmt Eingaben an.
    /// Die eigentliche Simulation steckt in SimWorld, SoilSystem und AntSystem.
    /// </summary>
    public class AntSimulation : MonoBehaviour
    {
        [Tooltip("Nest-Nummer: 0 = jedes Mal ein anderes Nest; eine feste Zahl = genau dasselbe Nest wieder")]
        public int randomSeed = 0;
        [Tooltip("Erdblock und Sandphysik")] public SoilSettings soilSettings = new SoilSettings();
        [Tooltip("Verhalten der Ameisen")] public AntSettings antSettings = new AntSettings();
        [Tooltip("Laufen, Körper, Beine und Fühler")] public MotionSettings motionSettings = new MotionSettings();

        // Wenn sich die Standardwerte im Code ändern, werden alte, in der Szene gespeicherte Werte ersetzt.
        const int CurrentSettingsVersion = 14;
        [SerializeField, HideInInspector] int settingsVersion;

        [Header("Zeit")]
        [Tooltip("1 = Echtzeit")] public float timeScale = 1f;
        public bool paused;
        public const float TickSeconds = SimWorld.TickSeconds;
        public int maxTicksPerFrame = 60;

        [Header("Ansicht")]
        public bool showPheromones;
        public CutInfo cut;
        public bool shadows = true;
        [Tooltip("Sand aus echten Fotos (Shader AntSim/Sand). Aus = alte aufgelegte Textur.")]
        public bool realisticSand = true;
        [Tooltip("Röntgen: Erde ausblenden, nur die gegrabenen Gänge und Kammern als leuchtende Form zeigen, dazu Ameisen und Brut (Taste X)")]
        public bool xray;

        // ---- Simulation (ohne Grafik) ----
        readonly SimWorld world = new SimWorld();
        public SimWorld World => world;
        public GridInfo Grid => world.Soil.Grid;
        SoilSystem Soil => world.Soil;
        AntSystem Colony => world.Ants;
        bool initialized;
        double tickAccumulator;

        // ---- Darstellung ----
        const int MeshPool = 16;
                MeshBuffers[] meshBuffers;
        Mesh[] chunkMeshes;
        GameObject chunkRoot;
        Material[] soilMaterials;
        Material antMaterial, grainMaterial, broodMaterial, trailMaterial, digMaterial, foodTrailMaterial, frameMaterial, tableMaterial;
        Mesh antMesh, cubeMesh, blobMesh, crumbMesh;
        Mesh rodMesh;
        // Bewegungsschicht: Beine und Fühler nah an der Kamera
        readonly AntRigSystem rig = new AntRigSystem();
        NativeArray<Matrix4x4> rigSimple, rigParts, rigRods, rigGrains, rigSimpleC, rigPartsC, rigRodsC;
        Material callowMaterial;
        Material honeyMaterial; // Futterstelle (Honigtropfen)
        NativeArray<int> rigCounts;
        float bodyDt;
        NativeArray<Matrix4x4> antMatrices, grainMatrices, broodMatrices, trailMatrices, digMatrices, foodTrailMatrices;
        int trailCount, digCount, foodTrailCount, pheromoneFrame;
        NativeArray<int> renderCounts;
        int lastCutSide = -1, lastCutDepth = -1;
        bool staticSceneBuilt;
        Light sun;
        // Röntgen-Ansicht: eigene Chunk-Meshes mit der Hülle der Hohlräume
        GameObject xrayRoot, tableObject;
        Mesh[] xrayMeshes;
        Material xrayMaterial, xrayAntMaterial, xrayCallowMaterial, xrayBroodMaterial;
        bool xrayShown;
        Color normalBackground;

        // ---- Anzeige-Werte ----
        public float SimMilliseconds { get; private set; }
        public float AverageMoisture { get; private set; }
        public int Dug => initialized ? Colony.Stats[AntStat.Dug] : 0;
        public int Dropped => initialized ? Colony.Stats[AntStat.Dropped] : 0;
        public int Collapses => initialized ? Soil.Stats[SoilStat.Collapses] : 0;
        /// <summary>0..1: Wie weit ist das Nest für die jetzige Koloniegröße fertig gegraben?</summary>
        public float NestProgress => initialized ? Colony.NestProgress : 0f;
        public int Chambers => initialized ? Colony.Stats[AntStat.Chambers] : 0;
        /// <summary>Höchste ursprüngliche Erdoberfläche (Zelle), Bezug für den Schnitt von oben.</summary>
        public int SoilTop => initialized ? Soil.SoilTop : 0;
        public int CarryingAnts { get; private set; }
        /// <summary>So viele Ameisen werden gerade mit Beinen und Fühlern gezeichnet (nah an der Kamera).</summary>
        public int DetailedAnts { get; private set; }
        /// <summary>Schon geschlüpfte Arbeiterinnen (bei wachsender Kolonie weniger als AntCount).</summary>
        public int ActiveAnts => initialized ? Colony.ActiveAnts : 0;
        /// <summary>Zufallszahl dieses Nests. Im Inspector unter randomSeed eintragen, um es genau so wieder zu bekommen.</summary>
        public uint RandomSeedUsed => world.Seed;
        public double SimulatedSeconds => world.SimulatedSeconds;
        /// <summary>Tatsächlich erreichter Zeitraffer (kann bei schwachem PC unter dem gewählten liegen).</summary>
        public float EffectiveSpeed { get; private set; }
        public int AntCount => initialized ? Colony.Ants.Length - 1 : 0; // ohne Königin
        /// <summary>Kurzfassung der Kolonie: Brut und was die Arbeiterinnen gerade tun.</summary>
        public string ColonySummary => !initialized ? "" :
            $"Königin 1   Brut: {Colony.Stats[AntStat.Eggs]} Eier, {Colony.Stats[AntStat.Larvae]} Larven, {Colony.Stats[AntStat.Pupae]} Puppen\n" +
            $"Arbeiterinnen: {Colony.Stats[AntStat.Callows]} Jungtiere, {Colony.Stats[AntStat.Nurses]} Ammen, " +
            $"{Colony.Stats[AntStat.NestWorkers]} Innendienst, {Colony.Stats[AntStat.Foragers]} Außendienst\n" +
            $"gerade: ruhen {Colony.Stats[AntStat.Resting]}   graben {Colony.Stats[AntStat.Digging]}   tragen {Colony.Stats[AntStat.Carrying]}   " +
            $"draußen {Colony.Stats[AntStat.Outside]}   Puppen umgelagert {Colony.Stats[AntStat.BroodMoved]}   eingeschlossen {Colony.Stats[AntStat.Trapped]}\n" +
            $"Futter: satt {Colony.Stats[AntStat.Satiety]} %   hungrig {Colony.Stats[AntStat.Hungry]}   kennen Futterstelle {Colony.Stats[AntStat.KnowFood]}   " +
            $"Heimkehrten mit Futter {Colony.Stats[AntStat.FoodTrips]}   rekrutierte Jüngere {Colony.Stats[AntStat.Recruits]}";
        float statTimer;

        struct MeshBuffers
        {
            public NativeArray<float3> vertices, normals;
            public NativeArray<float2> uvs, wetness;
            public NativeArray<int> indices, counts, vertexMap;
            public NativeArray<float> density;

            public static MeshBuffers Create()
            {
                return new MeshBuffers
                {
                    vertices = new NativeArray<float3>(SurfaceNetsJob.MaxVertices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                    normals = new NativeArray<float3>(SurfaceNetsJob.MaxVertices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                    uvs = new NativeArray<float2>(SurfaceNetsJob.MaxVertices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
                    wetness = new NativeArray<float2>(SurfaceNetsJob.MaxVertices, Allocator.Persistent, NativeArrayOptions.UninitializedMemory),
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
                if (wetness.IsCreated) wetness.Dispose();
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
            soilSettings = new SoilSettings();
            antSettings = new AntSettings();
            motionSettings = new MotionSettings();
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
            // Zufall, der sich wiederholen lässt: gleiche Zahl = gleiches Nest.
            uint seed = randomSeed != 0 ? (uint)randomSeed : (uint)UnityEngine.Random.Range(1, 1000000);
            world.Init(soilSettings, antSettings, seed, motionSettings);

            int n = Colony.Ants.Length;
            antMatrices = new NativeArray<Matrix4x4>(n, Allocator.Persistent);
            grainMatrices = new NativeArray<Matrix4x4>(n, Allocator.Persistent);
            broodMatrices = new NativeArray<Matrix4x4>(math.max(1, Colony.BroodItems.Length), Allocator.Persistent);
            renderCounts = new NativeArray<int>(4, Allocator.Persistent);
            rig.Ensure(n);
            int maxDetail = math.min(n, math.max(1, motionSettings.maxDetailed));
            rigSimple = new NativeArray<Matrix4x4>(n, Allocator.Persistent);
            rigParts = new NativeArray<Matrix4x4>(maxDetail * 4, Allocator.Persistent);
            rigRods = new NativeArray<Matrix4x4>(maxDetail * 18, Allocator.Persistent);
            rigGrains = new NativeArray<Matrix4x4>(n, Allocator.Persistent);
            rigCounts = new NativeArray<int>(8, Allocator.Persistent);
            rigSimpleC = new NativeArray<Matrix4x4>(n, Allocator.Persistent);
            rigPartsC = new NativeArray<Matrix4x4>(maxDetail * 4, Allocator.Persistent);
            rigRodsC = new NativeArray<Matrix4x4>(maxDetail * 18, Allocator.Persistent);

            CreateChunkObjects();
            Soil.MarkAllDirty();
            while (RemeshDirtyChunks(MeshPool) > 0) { }

            tickAccumulator = 0;
            initialized = true;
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

            if (xrayRoot != null) Destroy(xrayRoot);
            xrayRoot = new GameObject("Röntgen (Hohlräume)");
            xrayRoot.transform.SetParent(transform, false);
            xrayMeshes = new Mesh[g.ChunkCount];
            for (int ci = 0; ci < g.ChunkCount; ci++)
            {
                var go = new GameObject($"Hohlraum {ci}");
                go.transform.SetParent(xrayRoot.transform, false);
                var mesh = new Mesh { name = go.name, indexFormat = IndexFormat.UInt32 };
                mesh.MarkDynamic();
                go.AddComponent<MeshFilter>().sharedMesh = mesh;
                var mr = go.AddComponent<MeshRenderer>();
                mr.sharedMaterial = xrayMaterial;
                mr.shadowCastingMode = ShadowCastingMode.Off;
                mr.receiveShadows = false;
                xrayMeshes[ci] = mesh;
            }
            ApplyXRayView();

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
            // Sand aus echten Fotos (Shader AntSim/Sand): ein Material für alles, Feuchte und lose Krümel
            // kommen fließend aus dem Mesh – keine eckigen Ränder zwischen nass und trocken.
            // Ohne den Shader wie bisher: 6 Materialien mit aufgelegter Textur.
            Material sand = realisticSand ? SimMaterials.Sand() : null;
            if (sand != null)
            {
                soilMaterials = new[] { sand, sand, sand, sand, sand, sand };
            }
            else
            {
                soilMaterials = new[]
                {
                    SimMaterials.Lit(new Color(0.55f, 0.42f, 0.30f), grain, 0.05f), // trocken
                    SimMaterials.Lit(new Color(0.42f, 0.31f, 0.21f), grain, 0.10f), // erdfeucht
                    SimMaterials.Lit(new Color(0.31f, 0.22f, 0.15f), grain, 0.20f), // feucht
                    SimMaterials.Lit(new Color(0.21f, 0.15f, 0.10f), grain, 0.45f), // nass
                    SimMaterials.Lit(new Color(0.62f, 0.50f, 0.36f), grain, 0.05f), // lose, trocken
                    SimMaterials.Lit(new Color(0.40f, 0.30f, 0.21f), grain, 0.15f), // lose, feucht
                };
            }
            antMaterial = SimMaterials.Lit(new Color(0.05f, 0.045f, 0.04f), null, 0.6f);
            grainMaterial = SimMaterials.Lit(new Color(0.50f, 0.38f, 0.26f), grain, 0.1f);
            broodMaterial = SimMaterials.Lit(new Color(0.93f, 0.90f, 0.80f), null, 0.5f); // Eier, Larven, Puppen: cremeweiß
            trailMaterial = SimMaterials.Unlit(new Color(0.25f, 0.65f, 1f));
            foodTrailMaterial = SimMaterials.Unlit(new Color(0.35f, 1f, 0.35f)); // Futterspur grün
            digMaterial = SimMaterials.Unlit(new Color(1f, 0.55f, 0.1f));
            frameMaterial = SimMaterials.Lit(new Color(0.12f, 0.12f, 0.13f), null, 0.7f);
            tableMaterial = SimMaterials.Lit(new Color(0.33f, 0.24f, 0.17f), null, 0.3f);
            xrayMaterial = SimMaterials.XRay();
            // Im Röntgenbild sind die Ameisen hell (sonst auf dunklem Grund unsichtbar), Brut rosa zum Unterscheiden.
            xrayAntMaterial = SimMaterials.Lit(new Color(0.92f, 0.92f, 0.95f), null, 0.4f);
            xrayCallowMaterial = SimMaterials.Lit(new Color(0.75f, 0.72f, 0.55f), null, 0.4f);
            xrayBroodMaterial = SimMaterials.Lit(new Color(1f, 0.45f, 0.62f), null, 0.4f);

            antMesh = MeshFactory.Ant();
            rodMesh = RigMeshes.Rod();
            callowMaterial = SimMaterials.Lit(new Color(0.42f, 0.33f, 0.26f), null, 0.45f);
            honeyMaterial = SimMaterials.Lit(new Color(0.85f, 0.52f, 0.08f), null, 0.95f);
            blobMesh = MeshFactory.Blob();
            cubeMesh = MeshFactory.Cube();
            crumbMesh = MeshFactory.Crumb();

            trailMatrices = new NativeArray<Matrix4x4>(65536, Allocator.Persistent);
            digMatrices = new NativeArray<Matrix4x4>(65536, Allocator.Persistent);
            foodTrailMatrices = new NativeArray<Matrix4x4>(16384, Allocator.Persistent);

            EnsureCameraAndLight();
            BuildFrameAndTable();
        }

        void EnsureCameraAndLight()
        {
            var s = soilSettings;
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
            normalBackground = cam.backgroundColor;
            var ctrl = cam.GetComponent<TerrariumCamera>();
            if (ctrl == null) ctrl = cam.gameObject.AddComponent<TerrariumCamera>();
            ctrl.target = new Vector3(0f, s.sizeY * s.cellSize * 0.45f, 0f);
            ctrl.distance = Mathf.Max(s.sizeX, s.sizeY) * s.cellSize * 2.2f;
            var look = cam.GetComponent<SimLook>();
            if (look == null) look = cam.gameObject.AddComponent<SimLook>();
            look.sim = this;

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

            // Umgebungslicht von oben heller und kühler, von unten dunkel: Überhänge und Gang-Decken wirken plastisch.
            RenderSettings.ambientMode = AmbientMode.Trilight;
            RenderSettings.ambientSkyColor = new Color(0.50f, 0.52f, 0.58f);
            RenderSettings.ambientEquatorColor = new Color(0.40f, 0.38f, 0.35f);
            RenderSettings.ambientGroundColor = new Color(0.16f, 0.14f, 0.12f);
            DynamicGI.UpdateEnvironment();
        }

        public void SetShadows(bool on)
        {
            shadows = on;
            if (sun != null) sun.shadows = on ? LightShadows.Soft : LightShadows.None;
        }

        void BuildFrameAndTable()
        {
            var s = soilSettings;
            float w = s.sizeX * s.cellSize, h = s.sizeY * s.cellSize, d = s.sizeZ * s.cellSize;
            float bar = 0.35f;
            var root = new GameObject("Terrarium-Rahmen");
            root.transform.SetParent(transform, false);

            GameObject Box(string name, Vector3 center, Vector3 size, Material mat)
            {
                var go = new GameObject(name);
                go.transform.SetParent(root.transform, false);
                go.transform.localPosition = center;
                go.transform.localScale = size;
                go.AddComponent<MeshFilter>().sharedMesh = cubeMesh;
                go.AddComponent<MeshRenderer>().sharedMaterial = mat;
                return go;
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
            tableObject = Box("Tisch", new Vector3(0, -bar - 1f, 0), new Vector3(w * 4f, 2f, d * 5f), tableMaterial);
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
            world.Step(ticks);
            // Körper/Beine laufen in simulierter Zeit weiter (pausiert = still)
            bodyDt = paused ? 0f : Mathf.Min(Time.unscaledDeltaTime * timeScale, ticks * TickSeconds + TickSeconds);
            if (Time.unscaledDeltaTime > 0f)
                EffectiveSpeed = Mathf.Lerp(EffectiveSpeed, ticks * TickSeconds / Time.unscaledDeltaTime, 0.05f);

            if (xray != xrayShown)
            {
                ApplyXRayView();
                Soil.MarkAllDirty(); // die gerade gezeigte Darstellung neu bauen (die andere ruht)
            }
            if (cut.side != lastCutSide || cut.depth != lastCutDepth)
            {
                lastCutSide = cut.side;
                lastCutDepth = cut.depth;
                Soil.MarkAllDirty();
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

        /// <summary>Baut bis zu maxChunks geänderte Chunks neu (parallel). Gibt die Anzahl zurück.</summary>
        int RemeshDirtyChunks(int maxChunks)
        {
            var g = Grid;
            var chunkDirty = Soil.ChunkDirty;
            var todo = new int[Mathf.Min(maxChunks, MeshPool)];
            int n = 0;
            for (int i = 0; i < chunkDirty.Length && n < todo.Length; i++)
            {
                if (chunkDirty[i] == 0) continue;
                chunkDirty[i] = 0;
                todo[n++] = i;
            }
            if (n == 0) return 0;

            if (xray) return RemeshCavities(todo, n);

            var handles = new NativeArray<JobHandle>(n, Allocator.Temp);
            for (int k = 0; k < n; k++)
            {
                int ci = todo[k];
                int3 c = new int3(ci % g.chunks.x, (ci / g.chunks.x) % g.chunks.y, ci / (g.chunks.x * g.chunks.y));
                var b = meshBuffers[k];
                handles[k] = new SurfaceNetsJob
                {
                    grid = g, cut = cut, chunk = c, textureTile = 1.5f,
                    cells = Soil.Cells, moisture = Soil.Moisture,
                    vertices = b.vertices, normals = b.normals, uvs = b.uvs, wetness = b.wetness, indices = b.indices,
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
                mesh.SetUVs(1, b.wetness, 0, vc); // Feuchte fließend für den Sand-Shader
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

        /// <summary>Röntgen: baut die Hohlraum-Hülle der angegebenen Chunks neu (parallel).</summary>
        int RemeshCavities(int[] todo, int n)
        {
            var g = Grid;
            var handles = new NativeArray<JobHandle>(n, Allocator.Temp);
            for (int k = 0; k < n; k++)
            {
                int ci = todo[k];
                int3 c = new int3(ci % g.chunks.x, (ci / g.chunks.x) % g.chunks.y, ci / (g.chunks.x * g.chunks.y));
                var b = meshBuffers[k];
                handles[k] = new CavityMeshJob
                {
                    grid = g, cut = cut, chunk = c, cells = Soil.Cells, initialHeight = Soil.InitialHeight,
                    vertices = b.vertices, normals = b.normals, uvs = b.uvs, indices = b.indices,
                    vertexMap = b.vertexMap, density = b.density, counts = b.counts,
                }.Schedule();
            }
            JobHandle.CompleteAll(handles);
            handles.Dispose();

            for (int k = 0; k < n; k++)
            {
                var b = meshBuffers[k];
                var mesh = xrayMeshes[todo[k]];
                int vc = b.counts[0];
                mesh.Clear();
                if (vc == 0 || b.counts[1] == 0) continue;
                mesh.SetVertices(b.vertices, 0, vc);
                mesh.SetNormals(b.normals, 0, vc);
                mesh.SetUVs(0, b.uvs, 0, vc);
                mesh.SetIndices(b.indices, 0, b.counts[1], MeshTopology.Triangles, 0, false);
                mesh.RecalculateBounds();
            }
            return n;
        }

        /// <summary>Schaltet zwischen Erdblock und Röntgenbild um (Erde, Tisch, Hintergrund).</summary>
        void ApplyXRayView()
        {
            xrayShown = xray;
            if (chunkRoot != null) chunkRoot.SetActive(!xray);
            if (xrayRoot != null) xrayRoot.SetActive(xray);
            if (tableObject != null) tableObject.SetActive(!xray);
            var cam = Camera.main;
            if (cam != null) cam.backgroundColor = xray ? new Color(0.015f, 0.02f, 0.03f) : normalBackground;
        }

        void DrawAnts()
        {
            // Brut (und die alte, einfache Ameisen-Lage) aus dem bisherigen Job
            new AntMatrixJob
            {
                grid = Grid, cut = cut, antScale = 1f,
                ants = Colony.Ants, brood = Colony.BroodItems, cells = Soil.Cells,
                antMatrices = antMatrices, grainMatrices = grainMatrices, broodMatrices = broodMatrices, counts = renderCounts,
            }.Schedule().Complete();
            var bounds = new Bounds(Vector3.zero, Vector3.one * 1000f);
            DrawInstanced(blobMesh, xray ? xrayBroodMaterial : broodMaterial, broodMatrices, renderCounts[2], bounds, true);

            // Ameisen: weicher Körper, nah an der Kamera mit Beinen und Fühlern (Bewegungsschicht)
            var motion = world.Motion;
            var cam = Camera.main;
            float3 camPos = cam != null ? (float3)cam.transform.position : new float3(0, 10, -30);
            JobHandle h = motion.ScheduleBodies(bodyDt, Colony, Soil);
            h = new RigDetailJob
            {
                camera = camPos, maxDistance = motionSettings.detailDistance, maxDetailed = rigParts.Length / 4,
                ants = Colony.Ants, bodies = motion.Bodies, detail = rig.Detail,
            }.Schedule(h);
            h = rig.Schedule(motion, Colony, Soil, h);
            h = new RigMatrixJob
            {
                grid = Grid, cut = cut, time = motion.BodyTime,
                ants = Colony.Ants, bodies = motion.Bodies, gait = motion.Gait, joints = rig.Joints, detail = rig.Detail,
                simple = rigSimple, parts = rigParts, rods = rigRods, grains = rigGrains, counts = rigCounts,
                callowAge = antSettings.callowAge, simpleC = rigSimpleC, partsC = rigPartsC, rodsC = rigRodsC,
            }.Schedule(h);
            h.Complete();

            CarryingAnts = rigCounts[3];
            DetailedAnts = (rigCounts[1] + rigCounts[5]) / 4;
            Material antMat = xray ? xrayAntMaterial : antMaterial, callowMat = xray ? xrayCallowMaterial : callowMaterial;
            DrawInstanced(antMesh, antMat, rigSimple, rigCounts[0], bounds, true);
            DrawInstanced(blobMesh, antMat, rigParts, rigCounts[1], bounds, true);
            DrawInstanced(rodMesh, antMat, rigRods, rigCounts[2], bounds, true);
            DrawInstanced(crumbMesh, grainMaterial, rigGrains, rigCounts[3], bounds, true);
            // Jungtiere (frisch geschlüpft): noch hell graubraun, werden in den ersten Tagen dunkel
            DrawInstanced(antMesh, callowMat, rigSimpleC, rigCounts[4], bounds, true);
            DrawInstanced(blobMesh, callowMat, rigPartsC, rigCounts[5], bounds, true);
            DrawInstanced(rodMesh, callowMat, rigRodsC, rigCounts[6], bounds, true);

            // Futterstelle: flacher Honigtropfen, schrumpft beim Austrinken (Volumen µl = mm³, Halbkugel)
            var src = motion.Food.Sources;
            for (int k = 0; k < src.Length; k++)
            {
                float vol = src[k].w;
                if (vol <= 0.05f) continue;
                float r = math.pow(3f * vol / (2f * math.PI), 1f / 3f) * 0.1f; // mm → cm
                float3 c = Grid.Center((int3)src[k].xyz) - new float3(0f, 0.5f * Grid.cell, 0f);
                var m = Matrix4x4.TRS(c, Quaternion.identity, new Vector3(2f * r, 0.9f * r, 2f * r));
                Graphics.RenderMesh(new RenderParams(honeyMaterial) { worldBounds = bounds, receiveShadows = true }, blobMesh, 0, m);
            }
        }

        void DrawPheromones()
        {
            // Der Duft-Scan über alle Zellen ist teuer, darum nur alle 10 Frames neu.
            if (pheromoneFrame-- <= 0)
            {
                pheromoneFrame = 10;
                new PheromoneViewJob
                {
                    grid = Grid, cut = cut, digPher = Colony.DigPher, trailPher = Colony.TrailPher,
                    trailMatrices = trailMatrices, digMatrices = digMatrices, counts = renderCounts,
                    foodTrail = Colony.FoodTrail, heightMap = Soil.HeightMap, foodMatrices = foodTrailMatrices,
                }.Schedule().Complete();
                trailCount = renderCounts[0];
                digCount = renderCounts[1];
                foodTrailCount = renderCounts[2];
            }
            var bounds = new Bounds(Vector3.zero, Vector3.one * 1000f);
            DrawInstanced(cubeMesh, trailMaterial, trailMatrices, trailCount, bounds, false);
            DrawInstanced(cubeMesh, digMaterial, digMatrices, digCount, bounds, false);
            DrawInstanced(cubeMesh, foodTrailMaterial, foodTrailMatrices, foodTrailCount, bounds, false);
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

        void UpdateStats()
        {
            AverageMoisture = Soil.AverageMoisture();
        }

        // =====================================================================
        // Aktionen für das Bedienfeld
        // =====================================================================

        public void Restart()
        {
            DisposeSimulation();
            if (chunkRoot != null) Destroy(chunkRoot);
            chunkRoot = null;
            if (xrayRoot != null) Destroy(xrayRoot);
            xrayRoot = null;
            lastCutSide = lastCutDepth = -1;
            Init();
        }

        /// <summary>Gießt Wasser auf die Erde um eine Spalte (x, z) herum.</summary>
        public void WaterAt(int cx, int cz, int radius = 14, float amount = 0.6f)
        {
            if (initialized) Soil.WaterAt(cx, cz, radius, amount);
        }

        public void WaterCenter() => WaterAt(Grid.size.x / 2, Grid.size.z / 2, 40, 0.7f);

        /// <summary>Trocknet den ganzen Boden stark aus – gut, um Einstürze zu beobachten.</summary>
        public void DryOut()
        {
            if (initialized) Soil.DryOut();
        }

        /// <summary>Findet die erste sichtbare Bodenzelle entlang eines Strahls (z. B. Mausklick). Im Röntgenbild: den ersten Gang.</summary>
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
                if (cut.IsCut(c, g.size)) continue;
                // Röntgen: die Erde ist unsichtbar, getroffen wird der erste Gang (z. B. für den Autofokus)
                bool visible = xray
                    ? Soil.Cells[g.Index(c)] == CellType.Air && c.y < Soil.InitialHeight[c.x + g.size.x * c.z]
                    : Soil.Cells[g.Index(c)] != CellType.Air;
                if (visible)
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
            world.Dispose();
            if (antMatrices.IsCreated) antMatrices.Dispose();
            if (rigSimple.IsCreated) rigSimple.Dispose();
            if (rigParts.IsCreated) rigParts.Dispose();
            if (rigRods.IsCreated) rigRods.Dispose();
            if (rigGrains.IsCreated) rigGrains.Dispose();
            if (rigCounts.IsCreated) rigCounts.Dispose();
            if (rigSimpleC.IsCreated) rigSimpleC.Dispose();
            if (rigPartsC.IsCreated) rigPartsC.Dispose();
            if (rigRodsC.IsCreated) rigRodsC.Dispose();
            rig.Dispose();
            if (grainMatrices.IsCreated) grainMatrices.Dispose();
            if (broodMatrices.IsCreated) broodMatrices.Dispose();
            if (renderCounts.IsCreated) renderCounts.Dispose();
        }

        void DisposeRendering()
        {
            if (meshBuffers != null)
                foreach (var b in meshBuffers) b.Dispose();
            meshBuffers = null;
            if (trailMatrices.IsCreated) trailMatrices.Dispose();
            if (digMatrices.IsCreated) digMatrices.Dispose();
            if (foodTrailMatrices.IsCreated) foodTrailMatrices.Dispose();
        }
    }
}
