using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using AntSim;
using Unity.Collections;
using Unity.Mathematics;

namespace ColonyLab
{
    /// <summary>
    /// "colonylab export": lässt die Kolonie einige Stunden laufen und schreibt den Erdblock samt Ameisen und Brut als
    /// glTF-Dateien (.glb), z. B. zum Ansehen in Blender oder Unreal.
    ///
    /// Ausgabe (Standard Tools/ColonyLab/out/export/):
    ///   sand.glb      Sandoberfläche (dieselben Surface Nets wie im Unity-Prototyp), UV 0 und Farbe: x/R = Feuchte, y/G = lose Krümel
    ///   ameisen.glb   Ameisen mit Beinen und Fühlern (Pose aus der Bewegungsschicht), Jungtiere, Brut, getragene Krümel
    ///   marker_*.glb  vier winzige Punkte (Mitte, vordere Scheibe, Deckel, rechte Scheibe), damit Unreal die Lage sicher bestimmen kann
    ///   szene.json    Maße des Glaskastens und Kamerapositionen (in Simulations-Koordinaten, cm)
    /// Koordinaten: Simulation in cm, y oben, -z = vordere Scheibe (Unity, linkshändig). glTF: Meter, rechtshändig,
    /// daher z gespiegelt (und die Dreiecke umgedreht).
    /// </summary>
    static class Export
    {
        static readonly CultureInfo C = CultureInfo.InvariantCulture;

        public static int Run(string[] args)
        {
            double hours = 4; uint seed = 1; bool small = false; string outDir = null; string engine = "cpp";
            var sets = new List<string>();
            for (int i = 0; i < args.Length; i++)
            {
                string Next() => i + 1 < args.Length ? args[++i] : throw new ArgumentException($"{args[i]} braucht einen Wert");
                switch (args[i])
                {
                    case "--hours": hours = double.Parse(Next(), C); break;
                    case "--minutes": hours = double.Parse(Next(), C) / 60.0; break;
                    case "--seed": seed = uint.Parse(Next(), C); break;
                    case "--small": small = true; break;
                    case "--engine": engine = Next().ToLowerInvariant(); if (engine is not ("cs" or "cpp")) throw new ArgumentException("--engine cs|cpp"); break;
                    case "--out": outDir = Next(); break;
                    case "--set": sets.Add(Next()); break;
                    case "--ants": sets.Add("antCount=" + Next()); break;
                    default: throw new ArgumentException($"Unbekannte Option '{args[i]}' für export");
                }
            }
            outDir ??= Path.Combine(FindRepoRoot(), "Tools", "ColonyLab", "out", "export");
            Directory.CreateDirectory(outDir);

            var soilS = new SoilSettings();
            var antS = new AntSettings();
            var motS = new MotionSettings();
            if (small) { soilS.sizeX = 100; soilS.sizeY = 120; soilS.sizeZ = 60; soilS.soilHeight = 80; }
            var explicitSets = new List<(string, string)>();
            foreach (var kv0 in sets)
            {
                var kv = kv0.Split('=', 2);
                if (kv.Length != 2) throw new ArgumentException("--set erwartet name=wert");
                object target = null; System.Reflection.FieldInfo f = null;
                foreach (var t in new object[] { soilS, antS, motS })
                {
                    f = t.GetType().GetField(kv[0].Trim());
                    if (f != null) { target = t; break; }
                }
                explicitSets.Add((kv[0].Trim(), kv[1].Trim()));
                if (f == null && engine == "cpp") continue; // nur der C++-Kern kennt den Wert
                if (f == null) throw new ArgumentException($"Unbekannter Wert '{kv[0]}'");
                string v = kv[1].Trim();
                f.SetValue(target, f.FieldType == typeof(bool) ? (object)(v is "1" or "true" or "ja") : Convert.ChangeType(v, f.FieldType, C));
            }

            var sw = Stopwatch.StartNew();
            using var engineRun = new EngineRunner(engine, soilS, antS, motS, Math.Max(1u, seed), explicitSets);
            var sim = engineRun.Sim;
            long ticks = (long)Math.Round(hours * 3600 / SimWorld.TickSeconds);
            Console.WriteLine($"Seed {seed}: {hours:0.##} h Kolonie simulieren ({soilS.sizeX}x{soilS.sizeY}x{soilS.sizeZ} Zellen) …");
            long nextReport = 0;
            for (long k = 0; k < ticks; k += 20)
            {
                engineRun.Step((int)Math.Min(20, ticks - k), copy: false);
                if (k >= nextReport)
                {
                    Console.WriteLine($"  {k * SimWorld.TickSeconds / 3600.0:0.0} h  ({sw.Elapsed.TotalSeconds:F0} s)");
                    nextReport += Math.Max(20, ticks / 8);
                }
            }

            engineRun.Sync();
            // Körper und Beine einschwingen lassen (2 s simulierte Zeit, 30 Bilder/s), damit die Pose natürlich ist
            var rig = new AntRigSystem();
            rig.Ensure(sim.Ants.Ants.Length);
            for (int i = 0; i < rig.Detail.Length; i++) rig.Detail[i] = 1;
            const int fps = 30; // 4 * fps Bilder à 0,025 s = 3 s
            float fdt = SimWorld.TickSeconds / 2f;
            for (int f = 0; f < 4 * fps; f++)
            {
                if (f % 2 == 0) engineRun.Step(1);
                engineRun.Bodies(fdt);
                engineRun.Rig(rig);
            }

            var g = sim.Soil.Grid;
            Console.WriteLine("Sandoberfläche bauen …");
            var sand = BuildSand(sim);
            Console.WriteLine($"  {sand.Positions.Count:N0} Punkte, {sand.Indices.Count / 3:N0} Dreiecke");
            var antsMesh = BuildAnts(sim, rig, out int antCount, out int broodCount);
            Console.WriteLine($"  {antCount} Ameisen, {broodCount} Brut-Teile");

            Glb.Write(Path.Combine(outDir, "sand.glb"), new[] { sand });
            Glb.Write(Path.Combine(outDir, "ameisen.glb"), antsMesh.Where(m => m.Indices.Count > 0).ToArray());
            float w = g.size.x * g.cell, h = g.size.y * g.cell, d = g.size.z * g.cell;
            Glb.Write(Path.Combine(outDir, "marker_mitte.glb"), new[] { Marker("Marker_Mitte", new float3(0, 0, 0)) });
            Glb.Write(Path.Combine(outDir, "marker_vorne.glb"), new[] { Marker("Marker_Vorne", new float3(0, 0, -d * 0.5f)) });
            Glb.Write(Path.Combine(outDir, "marker_oben.glb"), new[] { Marker("Marker_Oben", new float3(0, h, 0)) });
            Glb.Write(Path.Combine(outDir, "marker_rechts.glb"), new[] { Marker("Marker_Rechts", new float3(w * 0.5f, 0, 0)) });

            WriteSceneJson(Path.Combine(outDir, "szene.json"), sim, hours, seed, antCount, broodCount);
            Console.WriteLine($"Fertig nach {sw.Elapsed.TotalSeconds:F0} s: {outDir}");
            rig.Dispose();
            return 0;
        }

        static string FindRepoRoot()
        {
            var dir = new DirectoryInfo(AppContext.BaseDirectory);
            while (dir != null && !Directory.Exists(Path.Combine(dir.FullName, "Assets", "AntSim"))) dir = dir.Parent;
            return dir?.FullName ?? Directory.GetCurrentDirectory();
        }

        // ------------------------------------------------------------------ Sand

        static MeshData BuildSand(SimWorld sim)
        {
            var g = sim.Soil.Grid;
            var m = new MeshData("Sand", "Sand", withColor: true);
            var b = new
            {
                v = new NativeArray<float3>(SurfaceNetsJob.MaxVertices, Allocator.Persistent),
                n = new NativeArray<float3>(SurfaceNetsJob.MaxVertices, Allocator.Persistent),
                uv = new NativeArray<float2>(SurfaceNetsJob.MaxVertices, Allocator.Persistent),
                wet = new NativeArray<float2>(SurfaceNetsJob.MaxVertices, Allocator.Persistent),
                idx = new NativeArray<int>(SurfaceNetsJob.MaxIndices, Allocator.Persistent),
                map = new NativeArray<int>(SurfaceNetsJob.MaxVertices, Allocator.Persistent),
                den = new NativeArray<float>(SurfaceNetsJob.MaxDensity, Allocator.Persistent),
                cnt = new NativeArray<int>(1 + 2 * SurfaceNetsJob.Submeshes, Allocator.Persistent),
            };
            for (int ci = 0; ci < g.ChunkCount; ci++)
            {
                int3 c = new int3(ci % g.chunks.x, (ci / g.chunks.x) % g.chunks.y, ci / (g.chunks.x * g.chunks.y));
                var job = new SurfaceNetsJob
                {
                    grid = g, cut = default, chunk = c, textureTile = 1.5f,
                    cells = sim.Soil.Cells, moisture = sim.Soil.Moisture,
                    vertices = b.v, normals = b.n, uvs = b.uv, wetness = b.wet, indices = b.idx,
                    vertexMap = b.map, density = b.den, counts = b.cnt,
                };
                job.Execute();
                int vc = b.cnt[0];
                if (vc == 0) continue;
                int baseV = m.Positions.Count;
                for (int k = 0; k < vc; k++)
                {
                    m.Positions.Add(b.v[k]);
                    m.Normals.Add(math.normalizesafe(b.n[k], new float3(0, 1, 0)));
                    // UV-Kanal 0 = (Feuchte, lose Krümel): exakt in beiden Engines (Farbkanäle werden teils sRGB-gewandelt)
                    m.Uvs.Add(math.saturate(b.wet[k]));
                    m.Colors.Add(new float4(math.saturate(b.wet[k].x), math.saturate(b.wet[k].y), 0f, 1f));
                }
                for (int s = 0; s < SurfaceNetsJob.Submeshes; s++)
                {
                    int start = b.cnt[1 + s], len = b.cnt[7 + s];
                    for (int k = 0; k < len; k++) m.Indices.Add(baseV + b.idx[start + k]);
                }
            }
            b.v.Dispose(); b.n.Dispose(); b.uv.Dispose(); b.wet.Dispose(); b.idx.Dispose(); b.map.Dispose(); b.den.Dispose(); b.cnt.Dispose();
            return m;
        }

        // ------------------------------------------------------------------ Ameisen

        static MeshData[] BuildAnts(SimWorld sim, AntRigSystem rig, out int antCount, out int broodCount)
        {
            var g = sim.Soil.Grid;
            var adult = new MeshData("Ameisen", "Ameise", false);
            var callowM = new MeshData("Ameisen", "Jungtier", false);
            var queenM = new MeshData("Ameisen", "Koenigin", false);
            var broodM = new MeshData("Ameisen", "Brut", false);
            var grainM = new MeshData("Ameisen", "Korn", false);
            var ants = sim.Ants.Ants;
            var bodies = sim.Motion.Bodies;
            var gait = sim.Motion.Gait;
            float callowAge = 120f;
            var fi = typeof(AntSettings).GetField("callowAge");
            if (fi != null && fi.FieldType == typeof(float)) callowAge = (float)fi.GetValue(sim.Ants.Settings);
            antCount = 0;
            for (int i = 0; i < ants.Length; i++)
            {
                Ant a = ants[i];
                AntBody b = bodies[i];
                if (a.state == AntState.Unborn || b.init == 0) continue;
                antCount++;
                float s = b.scale > 0f ? b.scale : 1f;
                bool callow = a.state != AntState.Queen && a.age < callowAge;
                var M = a.state == AntState.Queen ? queenM : callow ? callowM : adult;
                float3 up = math.normalizesafe(b.up, new float3(0, 1, 0));
                float3 axis = math.normalizesafe(b.head - b.gaster, new float3(0, 0, 1));
                float3 fwdT = math.normalizesafe(b.head - b.thorax, axis);
                float3 fwdG = math.normalizesafe(b.thorax - b.gaster, axis);
                quaternion rotHead = quaternion.LookRotationSafe(fwdT, up);
                quaternion rotG = quaternion.LookRotationSafe(fwdG, up);

                // wie RigMatrixJob (AntRigRender.cs): Hinterleib, Stielchen, Brust, Kopf als Ovale
                M.Ellipsoid(b.gaster, rotG, new float3(0.12f, 0.105f, 0.19f) * s, 10, 14);
                M.Ellipsoid(math.lerp(b.thorax, b.gaster, 0.42f) + up * 0.008f * s, rotG, new float3(0.03f, 0.05f, 0.03f) * s, 4, 6);
                M.Ellipsoid(b.thorax + up * 0.006f * s, rotG, new float3(0.06f, 0.065f, 0.15f) * s, 8, 10);
                M.Ellipsoid(b.head, rotHead, new float3(0.09f, 0.075f, 0.095f) * s, 8, 12);
                int jb = i * RigLayout.JointsPerAnt;
                for (int k = 0; k < RigLayout.Legs; k++)
                {
                    float3 hip = rig.Joints[jb + k * 3], knee = rig.Joints[jb + k * 3 + 1], foot = rig.Joints[jb + k * 3 + 2];
                    M.Rod(hip, knee, 0.016f * s, up);
                    M.Rod(knee, foot, 0.011f * s, up);
                }
                for (int sd = 0; sd < 2; sd++)
                {
                    int ab = jb + RigLayout.Legs * 3 + sd * 3;
                    M.Rod(rig.Joints[ab], rig.Joints[ab + 1], 0.010f * s, up);
                    M.Rod(rig.Joints[ab + 1], rig.Joints[ab + 2], 0.011f * s, up);
                }
                float3 side = math.normalizesafe(math.cross(up, fwdT), new float3(1, 0, 0));
                float open = gait[i].mode == GaitMode.Meet || b.meetT > 0f ? 0.6f : (a.state == AntState.Carry || a.state == AntState.BroodCarry) ? 0.45f : 0.25f;
                for (int sd = -1; sd <= 1; sd += 2)
                {
                    float3 root = b.head + fwdT * 0.04f * s + side * sd * 0.022f * s - up * 0.012f * s;
                    float3 dir = math.normalizesafe(fwdT - side * sd * open, fwdT);
                    M.Rod(root, root + dir * 0.04f * s, 0.012f * s, up);
                }
                if (a.state == AntState.Carry)
                {
                    float3 gp = b.head + fwdT * 0.075f * s - up * 0.005f * s;
                    uint h = math.hash(new int2(i, 0x5A17));
                    float3 euler = new float3(h & 1023u, (h >> 10) & 1023u, (h >> 20) & 1023u) * (2f * math.PI / 1024f);
                    grainM.Ellipsoid(gp, math.mul(rotHead, quaternion.EulerXYZ(euler)), new float3(g.cell * 0.9f * s) * new float3(1f, 0.8f, 1.15f), 6, 8);
                }
            }
            broodCount = 0;
            var brood = sim.Ants.BroodItems;
            if (brood.IsCreated)
                for (int k = 0; k < brood.Length; k++)
                {
                    var br = brood[k];
                    if (br.stage == Brood.None) continue;
                    broodCount++;
                    float s = br.stage == Brood.Egg ? 0.35f : br.stage == Brood.Larva ? 0.7f : 1f;
                    float3 scale = g.cell * new float3(s, s * 0.8f, s * (br.stage == Brood.Pupa ? 2.2f : 1.3f));
                    float3 pos = g.Center(br.cell) - new float3(0f, g.cell * 0.5f - scale.y * 0.5f, 0f);
                    broodM.Ellipsoid(pos, quaternion.RotateY(k * 2.39996f), scale, 8, 12);
                }
            return new[] { adult, callowM, queenM, broodM, grainM };
        }

        static MeshData Marker(string name, float3 p)
        {
            var m = new MeshData(name, name, false);
            m.Ellipsoid(p, quaternion.identity, new float3(0.05f), 3, 4);
            return m;
        }

        // ------------------------------------------------------------------ Szene / Kameras

        static void WriteSceneJson(string path, SimWorld sim, double hours, uint seed, int antCount, int broodCount)
        {
            var g = sim.Soil.Grid;
            float w = g.size.x * g.cell, h = g.size.y * g.cell, d = g.size.z * g.cell;
            // Nahaufnahme: an allen 4 Scheiben das 4 × 2,5 cm große Fenster mit den meisten Gängen, Ameisen und Brut suchen
            int winY = (int)(2.5f / g.cell);
            var cells = sim.Soil.Cells;
            var brood = sim.Ants.BroodItems;
            // Seite: 0 vorne (-z), 1 links (-x), 2 hinten (+z), 3 rechts (+x). u läuft von links nach rechts, von außen gesehen
            int3 Cell(int side, int u, int y, int depth) => side switch
            {
                0 => new int3(u, y, depth),
                1 => new int3(depth, y, g.size.z - 1 - u),
                2 => new int3(g.size.x - 1 - u, y, g.size.z - 1 - depth),
                _ => new int3(g.size.x - 1 - depth, y, u),
            };
            int Width(int side) => side % 2 == 0 ? g.size.x : g.size.z;
            int bestSide = 0, bu = 0, by = 0; double best = -1;
            var sideScore = new double[4];
            for (int side = 0; side < 4; side++)
            {
                int wu = Width(side), winU = Math.Min(wu, (int)(4f / g.cell));
                var score = new float[wu, g.size.y];
                for (int u = 0; u < wu; u++)
                for (int y = 0; y < g.size.y; y++)
                {
                    int3 c = Cell(side, u, y, 0);
                    if (y < sim.Soil.InitialHeight[g.Column(c)] - 2 && cells[g.Index(c)] == CellType.Air) score[u, y] += 1f;
                }
                void AddNear(int3 c, float v)
                {
                    for (int u = 0; u < wu; u++)
                    {   // Zelle auf dieser Scheibe innerhalb 4 mm?
                        for (int dd = 0; dd <= 4; dd++)
                            if (math.all(Cell(side, u, c.y, dd) == c)) { if (c.y >= 0 && c.y < g.size.y) score[u, c.y] += v; return; }
                    }
                }
                for (int i = 0; i < sim.Ants.Ants.Length; i++)
                {
                    var a = sim.Ants.Ants[i];
                    if (a.state == AntState.Unborn) continue;
                    AddNear(a.cell, a.state == AntState.Queen ? 300f : 40f);
                }
                if (brood.IsCreated)
                    for (int k = 0; k < brood.Length; k++)
                        if (brood[k].stage != Brood.None) AddNear(brood[k].cell, 25f);
                var sum = new double[wu + 1, g.size.y + 1];
                for (int u = 0; u < wu; u++)
                for (int y = 0; y < g.size.y; y++)
                    sum[u + 1, y + 1] = score[u, y] + sum[u, y + 1] + sum[u + 1, y] - sum[u, y];
                sideScore[side] = sum[wu, g.size.y];
                for (int u = 0; u + winU <= wu; u += 2)
                for (int y = 0; y + winY <= g.size.y; y += 2)
                {
                    double v = sum[u + winU, y + winY] - sum[u, y + winY] - sum[u + winU, y] + sum[u, y];
                    if (v > best) { best = v; bestSide = side; bu = u + winU / 2; by = y + winY / 2; }
                }
            }
            float3[] outward = { new float3(0, 0, -1), new float3(-1, 0, 0), new float3(0, 0, 1), new float3(1, 0, 0) };
            float3 nahZiel = g.Center(Cell(bestSide, bu, by, 1));
            float3 nOut = outward[bestSide];
            float glass = 0.3f;
            // Schreibtischlampe: schräg oberhalb vor der Nahaufnahme-Scheibe, etwas nach links versetzt
            float3 lampe = nahZiel + nOut * 22f + new float3(0, 32f, 0) + math.cross(new float3(0, 1, 0), nOut) * 8f;
            // 50-mm-Objektiv, Bildbreite 36 mm: Abstand so, dass ~4,5 cm Breite ins Bild passen
            float nahAbstand = 4.5f * 0.5f / MathF.Tan(MathF.Atan(18f / 50f));
            float3 nahPos = nahZiel + nOut * (nahAbstand + 0.15f) + new float3(0, 0.6f, 0);
            // zweitbeste Scheibe für die Seitenansicht
            int second = Enumerable.Range(0, 4).Where(sd => sd != bestSide).OrderByDescending(sd => sideScore[sd]).First();
            Console.WriteLine($"  Nahaufnahme an Scheibe {new[] { "vorne", "links", "hinten", "rechts" }[bestSide]}, Seitenansicht {new[] { "vorne", "links", "hinten", "rechts" }[second]}");

            float soilTop = sim.Soil.Settings.soilHeight * g.cell;
            // Total: von schräg vorne, auf der Seite der Nahaufnahme-Scheibe (vorne/hinten: von links)
            float3 corner = bestSide switch { 1 => new float3(-1, 0, -1), 3 => new float3(1, 0, -1), 2 => new float3(-1, 0, 1), _ => new float3(-1, 0, -1) };
            float3 totalPos = new float3(corner.x * w * 0.9f, h * 1.25f, corner.z * d * 3.2f);
            if (bestSide % 2 == 1) totalPos = new float3(corner.x * w * 1.6f, h * 1.25f, -d * 2.6f);
            float wallW = (second % 2 == 0 ? w : d);
            float3 seiteZiel = outward[second] * (second % 2 == 0 ? d * 0.5f : w * 0.5f) + new float3(0, soilTop * 0.5f, 0);
            float seiteAbstand = wallW * 1.05f * 0.5f / (18f / 50f) + 0.3f;
            string V(float3 v) => $"[{v.x.ToString("0.###", C)}, {v.y.ToString("0.###", C)}, {v.z.ToString("0.###", C)}]";
            var cams = new (string name, float3 pos, float3 target, float focal, float aperture)[]
            {
                ("Kamera_Nah", nahPos, nahZiel, 50f, 8f),
                ("Kamera_Total", totalPos, new float3(0, soilTop * 0.55f, 0), 35f, 11f),
                ("Kamera_Seite", seiteZiel + outward[second] * seiteAbstand + new float3(0, 1.5f, 0), seiteZiel, 50f, 8f),
                ("Kamera_Oben", new float3(0, h + 25f, -8f), new float3(0, soilTop, 0), 35f, 11f),
            };
            var sb = new StringBuilder();
            sb.Append("{\n");
            sb.Append("  \"hinweis\": \"Koordinaten der Simulation in cm: x rechts, y oben, z nach hinten (vordere Scheibe bei z = -tiefe/2). Erzeugt mit Tools/ColonyLab/colonylab.sh export.\",\n");
            sb.Append($"  \"seed\": {seed},\n  \"stunden\": {hours.ToString("0.##", C)},\n  \"ameisen\": {antCount},\n  \"brut\": {broodCount},\n");
            sb.Append($"  \"innen\": {V(new float3(w, h, d))},\n  \"erdhoehe\": {soilTop.ToString("0.###", C)},\n  \"glasdicke\": {glass.ToString(C)},\n  \"rahmen\": 0.35,\n");
            sb.Append($"  \"lampe\": {V(lampe)},\n  \"lampe_ziel\": {V(nahZiel)},\n");
            sb.Append("  \"kameras\": [\n");
            for (int i = 0; i < cams.Length; i++)
            {
                var c = cams[i];
                sb.Append($"    {{ \"name\": \"{c.name}\", \"pos\": {V(c.pos)}, \"ziel\": {V(c.target)}, \"brennweite\": {c.focal.ToString(C)}, \"blende\": {c.aperture.ToString(C)} }}");
                sb.Append(i + 1 < cams.Length ? ",\n" : "\n");
            }
            sb.Append("  ]\n}\n");
            File.WriteAllText(path, sb.ToString());
        }
    }

    /// <summary>Ein Teil-Mesh mit einem Material (Simulations-Koordinaten, cm).</summary>
    sealed class MeshData
    {
        public readonly string MeshName, Material;
        public readonly bool WithColor;
        public readonly List<float3> Positions = new(), Normals = new();
        public readonly List<float2> Uvs = new();
        public readonly List<float4> Colors = new();
        public readonly List<int> Indices = new();
        public MeshData(string meshName, string material, bool withColor) { MeshName = meshName; Material = material; WithColor = withColor; }

        public void Ellipsoid(float3 c, quaternion r, float3 diameter, int rings, int seg)
        {
            int start = Positions.Count;
            float3 rad = diameter * 0.5f;
            for (int i = 0; i <= rings; i++)
            {
                float th = math.PI * i / rings;
                for (int j = 0; j <= seg; j++)
                {
                    float ph = 2f * math.PI * j / seg;
                    float3 u = new float3(math.sin(th) * math.cos(ph), math.cos(th), math.sin(th) * math.sin(ph));
                    Positions.Add(c + math.mul(r, u * rad));
                    Normals.Add(math.normalizesafe(math.mul(r, u / math.max(rad, 1e-6f)), u));
                    Uvs.Add(new float2((float)j / seg, (float)i / rings));
                }
            }
            for (int i = 0; i < rings; i++)
            for (int j = 0; j < seg; j++)
            {
                int a = start + i * (seg + 1) + j, b = a + seg + 1;
                Indices.Add(a); Indices.Add(a + 1); Indices.Add(b);
                Indices.Add(a + 1); Indices.Add(b + 1); Indices.Add(b);
            }
        }

        /// <summary>Stab von a nach b mit Durchmesser thick, runde Enden (kleine Halbkugeln).</summary>
        public void Rod(float3 a, float3 b, float thick, float3 up)
        {
            float3 d = b - a;
            float len = math.length(d);
            if (len < 1e-5f) return;
            float3 dir = d / len;
            float3 u = math.abs(math.dot(dir, up)) > 0.95f ? math.cross(dir, new float3(1, 0, 0)) : up;
            float3 x = math.normalizesafe(math.cross(u, dir));
            float3 y = math.cross(dir, x);
            const int sides = 6;
            int start = Positions.Count;
            float r = thick * 0.5f;
            for (int ring = 0; ring < 2; ring++)
            for (int k = 0; k <= sides; k++)
            {
                float t = 2f * math.PI * k / sides;
                float3 n = x * math.cos(t) + y * math.sin(t);
                Positions.Add((ring == 0 ? a : b) + n * r);
                Normals.Add(n);
                Uvs.Add(new float2((float)k / sides, ring));
            }
            for (int k = 0; k < sides; k++)
            {
                int a0 = start + k, a1 = a0 + 1, b0 = start + sides + 1 + k, b1 = b0 + 1;
                Indices.Add(a0); Indices.Add(a1); Indices.Add(b0);
                Indices.Add(a1); Indices.Add(b1); Indices.Add(b0);
            }
            // nur am Ende ein kleines rundes Gelenk (Anfang steckt im vorigen Glied oder im Körper)
            Ellipsoid(b, quaternion.LookRotationSafe(dir, u), new float3(thick), 2, sides);
        }
    }

    /// <summary>Minimaler glTF-2.0-Binärschreiber (.glb): je MeshData ein Primitive, gleichnamige Meshes werden zusammengefasst.</summary>
    static class Glb
    {
        public static void Write(string path, MeshData[] parts)
        {
            var bin = new MemoryStream();
            var bw = new BinaryWriter(bin);
            var views = new List<string>();
            var accessors = new List<string>();
            var materials = new List<string>();
            var meshes = new List<(string name, List<string> prims)>();
            var C = CultureInfo.InvariantCulture;
            string F(float v) => v.ToString("R", C);

            int View(long offset, long length, int target)
                => Add(views, $"{{\"buffer\":0,\"byteOffset\":{offset},\"byteLength\":{length}" + (target > 0 ? $",\"target\":{target}" : "") + "}");
            static int Add(List<string> l, string s) { l.Add(s); return l.Count - 1; }
            void Align() { while (bin.Length % 4 != 0) bw.Write((byte)0); }

            foreach (var m in parts)
            {
                int n = m.Positions.Count;
                // Position (Meter, z gespiegelt)
                Align();
                long off = bin.Length;
                float3 lo = new float3(float.MaxValue), hi = new float3(float.MinValue);
                foreach (var p0 in m.Positions)
                {
                    float3 p = new float3(p0.x, p0.y, -p0.z) * 0.01f;
                    lo = math.min(lo, p); hi = math.max(hi, p);
                    bw.Write(p.x); bw.Write(p.y); bw.Write(p.z);
                }
                int aPos = Add(accessors, $"{{\"bufferView\":{View(off, bin.Length - off, 34962)},\"componentType\":5126,\"count\":{n},\"type\":\"VEC3\",\"min\":[{F(lo.x)},{F(lo.y)},{F(lo.z)}],\"max\":[{F(hi.x)},{F(hi.y)},{F(hi.z)}]}}");
                off = bin.Length;
                foreach (var q in m.Normals) { bw.Write(q.x); bw.Write(q.y); bw.Write(-q.z); }
                int aNor = Add(accessors, $"{{\"bufferView\":{View(off, bin.Length - off, 34962)},\"componentType\":5126,\"count\":{n},\"type\":\"VEC3\"}}");
                off = bin.Length;
                foreach (var t in m.Uvs) { bw.Write(t.x); bw.Write(t.y); }
                int aUv = Add(accessors, $"{{\"bufferView\":{View(off, bin.Length - off, 34962)},\"componentType\":5126,\"count\":{n},\"type\":\"VEC2\"}}");
                int aCol = -1;
                if (m.WithColor)
                {
                    off = bin.Length;
                    foreach (var c in m.Colors) { bw.Write(c.x); bw.Write(c.y); bw.Write(c.z); bw.Write(c.w); }
                    aCol = Add(accessors, $"{{\"bufferView\":{View(off, bin.Length - off, 34962)},\"componentType\":5126,\"count\":{n},\"type\":\"VEC4\"}}");
                }
                off = bin.Length;
                for (int k = 0; k + 2 < m.Indices.Count; k += 3)
                {   // Spiegelung ⇒ Umlaufsinn umdrehen
                    bw.Write((uint)m.Indices[k]); bw.Write((uint)m.Indices[k + 2]); bw.Write((uint)m.Indices[k + 1]);
                }
                int aIdx = Add(accessors, $"{{\"bufferView\":{View(off, bin.Length - off, 34963)},\"componentType\":5125,\"count\":{m.Indices.Count / 3 * 3},\"type\":\"SCALAR\"}}");

                int mat = materials.FindIndex(s => s.Contains($"\"name\":\"{m.Material}\""));
                if (mat < 0) mat = Add(materials, $"{{\"name\":\"{m.Material}\",\"pbrMetallicRoughness\":{{\"baseColorFactor\":[0.5,0.5,0.5,1],\"metallicFactor\":0,\"roughnessFactor\":0.6}}}}");
                string attrs = $"\"POSITION\":{aPos},\"NORMAL\":{aNor},\"TEXCOORD_0\":{aUv}" + (aCol >= 0 ? $",\"COLOR_0\":{aCol}" : "");
                string prim = $"{{\"attributes\":{{{attrs}}},\"indices\":{aIdx},\"material\":{mat},\"mode\":4}}";
                int mi = meshes.FindIndex(x => x.name == m.MeshName);
                if (mi < 0) meshes.Add((m.MeshName, new List<string> { prim }));
                else meshes[mi].prims.Add(prim);
            }
            Align();

            var json = new StringBuilder();
            json.Append("{\"asset\":{\"version\":\"2.0\",\"generator\":\"AntsEverywhere ColonyLab export\"},\"scene\":0,");
            json.Append("\"scenes\":[{\"nodes\":[" + string.Join(",", Enumerable.Range(0, meshes.Count)) + "]}],");
            json.Append("\"nodes\":[" + string.Join(",", meshes.Select((x, i) => $"{{\"name\":\"{x.name}\",\"mesh\":{i}}}")) + "],");
            json.Append("\"meshes\":[" + string.Join(",", meshes.Select(x => $"{{\"name\":\"{x.name}\",\"primitives\":[{string.Join(",", x.prims)}]}}")) + "],");
            json.Append("\"materials\":[" + string.Join(",", materials) + "],");
            json.Append("\"accessors\":[" + string.Join(",", accessors) + "],");
            json.Append("\"bufferViews\":[" + string.Join(",", views) + "],");
            json.Append($"\"buffers\":[{{\"byteLength\":{bin.Length}}}]}}");
            var jb = Encoding.UTF8.GetBytes(json.ToString());
            int jpad = (4 - jb.Length % 4) % 4;

            using var fs = File.Create(path);
            var w = new BinaryWriter(fs);
            w.Write(0x46546C67u); w.Write(2u);
            w.Write((uint)(12 + 8 + jb.Length + jpad + 8 + bin.Length));
            w.Write((uint)(jb.Length + jpad)); w.Write(0x4E4F534Au);
            w.Write(jb); for (int i = 0; i < jpad; i++) w.Write((byte)' ');
            w.Write((uint)bin.Length); w.Write(0x004E4942u);
            bin.Position = 0; bin.CopyTo(fs);
        }
    }
}
