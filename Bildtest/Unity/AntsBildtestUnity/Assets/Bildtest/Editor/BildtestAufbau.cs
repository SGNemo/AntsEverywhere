using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

namespace Bildtest.EditorTools
{
    /// <summary>
    /// Baut die Unity-Hälfte des Bildtests auf – dieselbe Szene wie im Unreal-Projekt (Bildtest/Unreal):
    /// Sand und Ameisen aus Bildtest/Daten (ColonyLab-Export), Glaskasten, Holztisch, Zimmer-Foto als Himmel,
    /// Fensterlicht + Schreibtischlampe, 4 Kameras. Grafik: URP mit Surface Cache GI (Unity 6.7), SSAO, weiche Schatten.
    /// Läuft beim ersten Öffnen von selbst; Menü "Bildtest > Szene neu aufbauen" wiederholt es.
    /// Einheiten wie im Prototyp: 1 Unity-Einheit = 1 cm.
    /// </summary>
    [InitializeOnLoad]
    public static class BildtestAufbau
    {
        const string Root = "Assets/Bildtest";
        const string Gen = Root + "/Generiert";
        const string TexDir = Root + "/Texturen";
        const string ScenePath = Root + "/Terrarium.unity";

        static BildtestAufbau()
        {
            EditorApplication.delayCall += () =>
            {
                if (EditorApplication.isPlayingOrWillChangePlaymode) return;
                if (!File.Exists(ScenePath)) Aufbauen(false);
            };
        }

        [MenuItem("Bildtest/Szene neu aufbauen")]
        static void Menu() => Aufbauen(true);

        [MenuItem("Bildtest/Szene öffnen")]
        static void Oeffnen()
        {
            if (File.Exists(ScenePath) && EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo())
                EditorSceneManager.OpenScene(ScenePath);
        }

        /// <summary>Sucht "Daten" (mit szene.json) neben/über dem Projekt, auch als "Bildtest/Daten".</summary>
        static string DatenOrdner()
        {
            var dir = new DirectoryInfo(Path.GetFullPath(Path.Combine(Application.dataPath, "..")));
            var tried = new List<string>();
            for (int up = 0; dir != null && up < 6; up++, dir = dir.Parent)
            {
                foreach (var c in new[] { Path.Combine(dir.FullName, "Daten"), Path.Combine(dir.FullName, "Bildtest", "Daten") })
                {
                    tried.Add(c);
                    if (File.Exists(Path.Combine(c, "szene.json"))) return c;
                }
            }
            throw new DirectoryNotFoundException("Ordner 'Daten' mit szene.json nicht gefunden. Gesucht in:\n" + string.Join("\n", tried.Take(6)));
        }

        /// <summary>Im Prototyp-Projekt (Assets/AntSim) nie etwas umbauen: dort würde die Grafik-Einstellung überschrieben.</summary>
        static bool IstPrototypProjekt() => AssetDatabase.IsValidFolder("Assets/AntSim");

        static void Aufbauen(bool fragen)
        {
            if (IstPrototypProjekt())
            {
                Debug.LogWarning("[Bildtest] Das ist das Prototyp-Projekt (Assets/AntSim) – der Bildtest wird hier nicht aufgebaut. Bitte Bildtest/Unity/AntsBildtestUnity im Unity Hub öffnen.");
                if (fragen) EditorUtility.DisplayDialog("AntsEverywhere Bildtest", "Das hier ist dein Prototyp-Projekt. Der Bildtest baut sich hier absichtlich nicht auf.\n\nBitte im Unity Hub den Ordner Bildtest\\Unity\\AntsBildtestUnity hinzufügen und öffnen.", "OK");
                return;
            }
            try
            {
                string daten = DatenOrdner();
                Debug.Log("[Bildtest] Daten: " + daten);
                // große Meshes (fast 1 Mio. Punkte) binär speichern, sonst werden die Dateien riesig
                EditorSettings.serializationMode = SerializationMode.ForceBinary;
                Ordner(Gen);
                Ordner(TexDir);
                var urp = UrpEinrichten();
                TexturenKopieren(Path.Combine(daten, "Texturen"));
                SzeneBauen(daten, urp);
                AssetDatabase.SaveAssets();
                Debug.Log("[Bildtest] fertig: Szene " + ScenePath + ". Play drücken, Tasten 1–4 wechseln die Kamera.");
                EditorUtility.DisplayDialog("AntsEverywhere Bildtest",
                        "Die Szene ist aufgebaut und gespeichert.\n\nOben auf ▶ (Play) drücken. Tasten 1–4 wechseln die Kamera (1 = Nahaufnahme).\n\n" +
                        "Hinweis: Damit das Echtzeit-Abprall-Licht (Surface Cache GI) läuft, bitte einmal die Schritte unter 'Surface Cache GI prüfen' in der Anleitung machen.",
                        "OK");
            }
            catch (Exception ex)
            {
                Debug.LogError("[Bildtest] Aufbau fehlgeschlagen: " + ex);
                EditorUtility.DisplayDialog("AntsEverywhere Bildtest", "Beim Aufbau ist etwas schiefgegangen:\n\n" + ex.Message + "\n\nBitte unten in der Console einen Screenshot machen und an Claude schicken.", "OK");
            }
        }

        static void Ordner(string path)
        {
            if (AssetDatabase.IsValidFolder(path)) return;
            string parent = Path.GetDirectoryName(path).Replace('\\', '/');
            Ordner(parent);
            AssetDatabase.CreateFolder(parent, Path.GetFileName(path));
        }

        // ------------------------------------------------------------------------------ URP + Surface Cache GI

        static UniversalRendererData rendererData;

        static UniversalRenderPipelineAsset UrpEinrichten()
        {
            string rdPath = Gen + "/Bildtest_Renderer.asset", urpPath = Gen + "/Bildtest_URP.asset";
            rendererData = AssetDatabase.LoadAssetAtPath<UniversalRendererData>(rdPath);
            if (rendererData == null)
            {
                rendererData = ScriptableObject.CreateInstance<UniversalRendererData>();
                try
                {
                    var m = typeof(PostProcessData).GetMethod("GetDefaultPostProcessData", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public);
                    if (m != null) rendererData.postProcessData = m.Invoke(null, null) as PostProcessData;
                }
                catch (Exception) { }
                AssetDatabase.CreateAsset(rendererData, rdPath);
            }
            var asset = AssetDatabase.LoadAssetAtPath<UniversalRenderPipelineAsset>(urpPath);
            if (asset == null)
            {
                asset = UniversalRenderPipelineAsset.Create(rendererData);
                AssetDatabase.CreateAsset(asset, urpPath);
            }
            // Qualität: Terrarium ist klein (cm), daher kurze Schattenreichweite, dafür hohe Auflösung
            Setze(asset, "m_ShadowDistance", 150f);
            Setze(asset, "m_ShadowCascadeCount", 3);
            Setze(asset, "m_MainLightShadowmapResolution", 4096);
            Setze(asset, "m_AdditionalLightsRenderingMode", 1); // pro Pixel
            Setze(asset, "m_AdditionalLightShadowsSupported", true);
            Setze(asset, "m_AdditionalLightsShadowmapResolution", 4096);
            Setze(asset, "m_SoftShadowsSupported", true);
            Setze(asset, "m_SoftShadowQuality", 3);
            Setze(asset, "m_SupportsHDR", true);
            Setze(asset, "m_MSAA", 4);
            Setze(asset, "m_RenderScale", 1f);
            Setze(rendererData, "m_RenderingMode", 0); // Forward
            Setze(rendererData, "m_DepthPrimingMode", 0);

            Feature(rendererData, "ScreenSpaceAmbientOcclusion", "SSAO (Kontaktschatten)");
            if (!Feature(rendererData, "SurfaceCache", "Surface Cache Global Illumination"))
                Debug.LogWarning("[Bildtest] Renderer Feature 'Surface Cache Global Illumination' nicht gefunden – bitte von Hand hinzufügen (siehe Anleitung).");

            GraphicsSettings.defaultRenderPipeline = asset;
            int cur = QualitySettings.GetQualityLevel();
            for (int i = 0; i < QualitySettings.names.Length; i++)
            {
                QualitySettings.SetQualityLevel(i, false);
                QualitySettings.renderPipeline = asset;
            }
            QualitySettings.SetQualityLevel(cur, false);
            GraphicsSettings.lightsUseLinearIntensity = true;
            GraphicsSettings.lightsUseColorTemperature = true;
            PlayerSettings.colorSpace = ColorSpace.Linear;

            // Surface Cache GI verlangt: Mesh-Puffer "Raw" und keine statische Bündelung
            ProjektEinstellungFuerSurfaceCache();
            EditorUtility.SetDirty(asset);
            EditorUtility.SetDirty(rendererData);
            return asset;
        }

        static void ProjektEinstellungFuerSurfaceCache()
        {
            bool raw = false;
            foreach (var t in new[] { typeof(PlayerSettings), typeof(GraphicsSettings), Type.GetType("UnityEditor.Rendering.EditorGraphicsSettings, UnityEditor") }.Where(x => x != null))
            foreach (var p in t.GetProperties(BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic))
            {
                if (!p.Name.ToLowerInvariant().Contains("meshbuffertarget") || !p.CanWrite || !p.PropertyType.IsEnum) continue;
                var names = Enum.GetNames(p.PropertyType);
                string rawName = names.FirstOrDefault(n => n.ToLowerInvariant() == "raw");
                if (rawName == null) continue;
                try { p.SetValue(null, Enum.Parse(p.PropertyType, rawName)); raw = true; Debug.Log("[Bildtest] " + t.Name + "." + p.Name + " = Raw"); }
                catch (Exception e) { Debug.LogWarning("[Bildtest] " + p.Name + ": " + e.Message); }
            }
            if (!raw) Debug.LogWarning("[Bildtest] 'Default Mesh Buffer Target' bitte von Hand auf 'Raw' stellen: Edit > Project Settings > Graphics > Mesh Settings.");
            try
            {
                var m = typeof(PlayerSettings).GetMethod("SetStaticBatchingForPlatform", BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic);
                if (m != null) { m.Invoke(null, new object[] { EditorUserBuildSettings.activeBuildTarget, false }); Debug.Log("[Bildtest] Statische Bündelung aus"); }
            }
            catch (Exception e) { Debug.LogWarning("[Bildtest] Statische Bündelung: " + e.Message); }
        }

        static void Setze(UnityEngine.Object o, string feld, object wert)
        {
            var so = new SerializedObject(o);
            var p = so.FindProperty(feld);
            if (p == null) { Debug.Log("[Bildtest] (Einstellung " + feld + " gibt es in dieser Version nicht)"); return; }
            switch (wert)
            {
                case bool b: p.boolValue = b; break;
                case int i: p.intValue = i; break; // bei Aufzählungen der Zahlenwert (z. B. MSAA 4, Auflösung 4096)
                case float f: p.floatValue = f; break;
            }
            so.ApplyModifiedPropertiesWithoutUndo();
        }

        static bool Feature(UniversalRendererData data, string typeNamePart, string name)
        {
            if (data.rendererFeatures.Any(f => f != null && f.GetType().Name.Contains(typeNamePart))) return true;
            Type t = TypeCache.GetTypesDerivedFrom<ScriptableRendererFeature>()
                .FirstOrDefault(x => !x.IsAbstract && x.Name.Contains(typeNamePart));
            if (t == null) return false;
            var feat = (ScriptableRendererFeature)ScriptableObject.CreateInstance(t);
            feat.name = name;
            AssetDatabase.AddObjectToAsset(feat, data);
            data.rendererFeatures.Add(feat);
            // URP führt eine Liste der Unter-Objekte mit (m_RendererFeatureMap)
            if (AssetDatabase.TryGetGUIDAndLocalFileIdentifier(feat, out string _, out long localId))
            {
                var mapField = typeof(ScriptableRendererData).GetField("m_RendererFeatureMap", BindingFlags.Instance | BindingFlags.NonPublic);
                if (mapField?.GetValue(data) is List<long> map) map.Add(localId);
            }
            feat.SetActive(true);
            EditorUtility.SetDirty(data);
            AssetDatabase.SaveAssets();
            Debug.Log("[Bildtest] Renderer Feature hinzugefügt: " + t.FullName);
            return true;
        }

        // ------------------------------------------------------------------------------ Texturen

        static void TexturenKopieren(string quelle)
        {
            if (!Directory.Exists(quelle)) throw new DirectoryNotFoundException("Texturen fehlen: " + quelle);
            foreach (var f in Directory.GetFiles(quelle))
            {
                string ziel = Path.Combine(TexDir, Path.GetFileName(f));
                if (!File.Exists(ziel)) File.Copy(f, ziel);
            }
            AssetDatabase.Refresh();
            foreach (var guid in AssetDatabase.FindAssets("t:Texture", new[] { TexDir }))
            {
                string p = AssetDatabase.GUIDToAssetPath(guid);
                if (!(AssetImporter.GetAtPath(p) is TextureImporter ti)) continue;
                string n = Path.GetFileName(p).ToLowerInvariant();
                bool normal = n.Contains("_normal") || n.Contains("nor_gl");
                bool linear = normal || n.Contains("_arm");
                ti.textureType = normal ? TextureImporterType.NormalMap : TextureImporterType.Default;
                ti.sRGBTexture = !linear;
                ti.wrapMode = n.EndsWith(".hdr") ? TextureWrapMode.Clamp : TextureWrapMode.Repeat;
                ti.mipmapEnabled = true;
                ti.anisoLevel = 8;
                ti.filterMode = FilterMode.Trilinear;
                ti.maxTextureSize = 2048;
                if (n.EndsWith(".hdr")) ti.textureCompression = TextureImporterCompression.Uncompressed;
                ti.SaveAndReimport();
            }
        }

        static Texture2D Tex(string name) => AssetDatabase.LoadAssetAtPath<Texture2D>(TexDir + "/" + name);

        // ------------------------------------------------------------------------------ Szene

        [Serializable] class Kamera { public string name; public float[] pos; public float[] ziel; public float brennweite; public float blende; }
        [Serializable] class Szene { public int seed; public float stunden; public int ameisen; public int brut; public float[] innen; public float erdhoehe; public float glasdicke; public float rahmen; public float[] lampe; public float[] lampe_ziel; public Kamera[] kameras; }

        static Vector3 V(float[] a) => new Vector3(a[0], a[1], a[2]);

        static Material Mat(string name, Shader shader)
        {
            string path = Gen + "/" + name + ".mat";
            var m = AssetDatabase.LoadAssetAtPath<Material>(path);
            if (m == null) { m = new Material(shader); AssetDatabase.CreateAsset(m, path); }
            else m.shader = shader;
            return m;
        }

        static Material Lit(string name, Color c, float smooth)
        {
            var m = Mat(name, Shader.Find("Universal Render Pipeline/Lit"));
            m.SetColor("_BaseColor", c);
            m.SetFloat("_Smoothness", smooth);
            m.SetFloat("_Metallic", 0f);
            EditorUtility.SetDirty(m);
            return m;
        }

        static Mesh MeshSpeichern(Mesh m, string name)
        {
            string path = Gen + "/" + name + ".asset";
            AssetDatabase.DeleteAsset(path);
            AssetDatabase.CreateAsset(m, path);
            return m;
        }

        static void SzeneBauen(string daten, UniversalRenderPipelineAsset urp)
        {
            var sz = JsonUtility.FromJson<Szene>(File.ReadAllText(Path.Combine(daten, "szene.json")));
            float w = sz.innen[0], h = sz.innen[1], d = sz.innen[2];
            float glass = sz.glasdicke > 0 ? sz.glasdicke : 0.3f, bar = sz.rahmen > 0 ? sz.rahmen : 0.35f;

            var scene = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);

            // Materialien (Farben wie im Prototyp, sRGB)
            var sandShader = Shader.Find("Bildtest/Sand");
            if (sandShader == null) throw new Exception("Shader Bildtest/Sand nicht gefunden");
            var sand = Mat("M_Sand", sandShader);
            sand.SetTexture("_DetailAlbedo", Tex("SandDetail_Albedo.jpg"));
            sand.SetTexture("_DetailNormal", Tex("SandDetail_Normal.jpg"));
            sand.SetTexture("_DetailARM", Tex("SandDetail_ARM.jpg"));
            sand.SetTexture("_MacroAlbedo", Tex("SandMacro_Albedo.jpg"));
            sand.SetTexture("_BaseMap", Tex("SandMacro_Albedo.jpg"));
            EditorUtility.SetDirty(sand);
            var ameise = Lit("M_Ameise", new Color(0.05f, 0.045f, 0.04f), 0.65f);
            var jung = Lit("M_Jungtier", new Color(0.42f, 0.33f, 0.26f), 0.55f);
            var brut = Lit("M_Brut", new Color(0.93f, 0.90f, 0.80f), 0.5f);
            var korn = Lit("M_Korn", new Color(0.50f, 0.38f, 0.26f), 0.15f);
            var rahmen = Lit("M_Rahmen", new Color(0.15f, 0.15f, 0.16f), 0.65f);
            var holz = Lit("M_Holz", Color.white, 0.4f);
            holz.SetTexture("_BaseMap", Tex("oak_veneer_01_diff_1k.jpg"));
            holz.SetTexture("_BumpMap", Tex("oak_veneer_01_nor_gl_1k.jpg"));
            holz.EnableKeyword("_NORMALMAP");
            holz.SetTextureScale("_BaseMap", new Vector2(w * 5f / 40f, d * 6f / 40f)); // 40-cm-Kachel wie in Unreal
            var glas = Lit("M_Glas", new Color(0.9f, 0.95f, 0.95f, 0.05f), 0.97f);
            glas.SetFloat("_Surface", 1f);
            glas.SetFloat("_Blend", 0f);
            glas.SetFloat("_BlendModePreserveSpecular", 1f);
            glas.SetFloat("_SrcBlend", (float)BlendMode.One);
            glas.SetFloat("_DstBlend", (float)BlendMode.OneMinusSrcAlpha);
            glas.SetFloat("_SrcBlendAlpha", (float)BlendMode.One);
            glas.SetFloat("_DstBlendAlpha", (float)BlendMode.OneMinusSrcAlpha);
            glas.SetFloat("_ZWrite", 0f);
            glas.EnableKeyword("_SURFACE_TYPE_TRANSPARENT");
            glas.EnableKeyword("_ALPHAPREMULTIPLY_ON");
            glas.SetOverrideTag("RenderType", "Transparent");
            glas.renderQueue = (int)RenderQueue.Transparent;
            EditorUtility.SetDirty(glas);
            var proMat = new Dictionary<string, Material> { { "Ameise", ameise }, { "Koenigin", ameise }, { "Jungtier", jung }, { "Brut", brut }, { "Korn", korn }, { "Sand", sand } };

            // Sand und Ameisen
            Objekt("Sand", GlbLeser.Lade(Path.Combine(daten, "sand.glb")), proMat, "Sand", true);
            Objekt("Ameisen", GlbLeser.Lade(Path.Combine(daten, "ameisen.glb")), proMat, "Ameisen", true);

            // Glaskasten, Rahmen, Tisch (wie AntSimulation.BuildFrameAndTable im Prototyp)
            var root = new GameObject("Terrarium-Rahmen");
            void Box(string name, Vector3 c, Vector3 s, Material m, bool shadows = true)
            {
                var go = GameObject.CreatePrimitive(PrimitiveType.Cube);
                UnityEngine.Object.DestroyImmediate(go.GetComponent<Collider>());
                go.name = name;
                go.transform.SetParent(root.transform, false);
                go.transform.localPosition = c;
                go.transform.localScale = s;
                var r = go.GetComponent<MeshRenderer>();
                r.sharedMaterial = m;
                r.shadowCastingMode = shadows ? ShadowCastingMode.On : ShadowCastingMode.Off;
            }
            Box("Glas_Vorne", new Vector3(0, h / 2, -d / 2 - glass / 2), new Vector3(w, h, glass), glas, false);
            Box("Glas_Hinten", new Vector3(0, h / 2, d / 2 + glass / 2), new Vector3(w, h, glass), glas, false);
            Box("Glas_Links", new Vector3(-w / 2 - glass / 2, h / 2, 0), new Vector3(glass, h, d), glas, false);
            Box("Glas_Rechts", new Vector3(w / 2 + glass / 2, h / 2, 0), new Vector3(glass, h, d), glas, false);
            float hx = w / 2 + bar / 2, hz = d / 2 + bar / 2;
            foreach (int sx in new[] { -1, 1 })
            foreach (int sz2 in new[] { -1, 1 })
                Box("Kante", new Vector3(sx * hx, h / 2, sz2 * hz), new Vector3(bar, h, bar), rahmen);
            foreach (float y in new[] { -bar / 2, h + bar / 2 })
            {
                Box("Kante", new Vector3(0, y, -hz), new Vector3(w + bar * 2, bar, bar), rahmen);
                Box("Kante", new Vector3(0, y, hz), new Vector3(w + bar * 2, bar, bar), rahmen);
                Box("Kante", new Vector3(-hx, y, 0), new Vector3(bar, bar, d), rahmen);
                Box("Kante", new Vector3(hx, y, 0), new Vector3(bar, bar, d), rahmen);
            }
            Box("Bodenplatte", new Vector3(0, -bar / 2, 0), new Vector3(w, bar, d), rahmen);
            Box("Tisch", new Vector3(0, -bar - 1.5f, 0), new Vector3(w * 5, 3, d * 6), holz);

            // Zimmer-Foto als Himmel: Umgebungslicht und Spiegelungen
            var hdr = AssetDatabase.LoadAssetAtPath<Texture>(TexDir + "/lebombo_2k.hdr");
            var skyShader = Shader.Find("Skybox/Panoramic");
            if (hdr != null && skyShader != null)
            {
                var sky = Mat("M_Zimmer", skyShader);
                sky.SetTexture("_MainTex", hdr);
                sky.SetFloat("_Exposure", 1f);
                sky.SetFloat("_Mapping", 1f); // Lat-Long
                EditorUtility.SetDirty(sky);
                RenderSettings.skybox = sky;
            }
            RenderSettings.ambientMode = AmbientMode.Skybox;
            RenderSettings.ambientIntensity = 1f;
            RenderSettings.defaultReflectionMode = DefaultReflectionMode.Skybox;
            RenderSettings.reflectionIntensity = 1f;
            RenderSettings.fog = false;
            var probeGo = new GameObject("Spiegelung (Echtzeit)");
            probeGo.transform.position = new Vector3(0, h * 0.5f, 0);
            var probe = probeGo.AddComponent<ReflectionProbe>();
            probe.mode = ReflectionProbeMode.Realtime;
            probe.refreshMode = ReflectionProbeRefreshMode.OnAwake;
            probe.size = new Vector3(w * 6, h * 4, d * 8);
            probe.nearClipPlane = 0.1f;
            probe.farClipPlane = 5000f;
            probe.resolution = 512;
            probe.hdr = true;

            // Licht: gleiche Werte wie in Unreal (dort in Lux/Candela umgerechnet)
            var sunGo = new GameObject("Fensterlicht");
            sunGo.transform.rotation = Quaternion.LookRotation(new Vector3(0.45f, -0.57f, 0.68f).normalized);
            var sun = sunGo.AddComponent<Light>();
            sun.type = LightType.Directional;
            sun.intensity = 1.5f;
            sun.color = new Color(0.95f, 0.98f, 1f);
            sun.shadows = LightShadows.Soft;
            sun.shadowBias = 0.02f;
            sun.shadowNormalBias = 0.1f;
            RenderSettings.sun = sun;

            var nah = sz.kameras.FirstOrDefault(c => c.name == "Kamera_Nah");
            Vector3 lampPos = sz.lampe != null && sz.lampe.Length == 3 ? V(sz.lampe) : new Vector3(-14f, 36f, -26f);
            Vector3 lampTarget = sz.lampe_ziel != null && sz.lampe_ziel.Length == 3 ? V(sz.lampe_ziel)
                : nah != null ? V(nah.ziel) : new Vector3(0, sz.erdhoehe * 0.6f, -d / 2);
            var lampGo = new GameObject("Lampe");
            lampGo.transform.position = lampPos;
            lampGo.transform.rotation = Quaternion.LookRotation(lampTarget - lampPos);
            var lamp = lampGo.AddComponent<Light>();
            lamp.type = LightType.Spot;
            float dist = Vector3.Distance(lampPos, lampTarget);
            lamp.intensity = 1.2f * dist * dist; // 1 Einheit = 1 cm: Licht fällt mit 1/Abstand² ab ⇒ am Nest 1,2
            lamp.range = 300f;
            lamp.spotAngle = 76f;
            lamp.innerSpotAngle = 40f;
            lamp.useColorTemperature = true;
            lamp.colorTemperature = 3600f;
            lamp.shadows = LightShadows.Soft;
            lamp.shadowBias = 0.02f;
            lamp.shadowNearPlane = 1f;

            // Nachbearbeitung: Tonemapping wie Unreal (ACES), leichtes Leuchten, Vignette, Tiefenschärfe
            var profile = AssetDatabase.LoadAssetAtPath<VolumeProfile>(Gen + "/Bildtest_Volume.asset");
            if (profile == null) { profile = ScriptableObject.CreateInstance<VolumeProfile>(); AssetDatabase.CreateAsset(profile, Gen + "/Bildtest_Volume.asset"); }
            var tm = Override<Tonemapping>(profile); tm.mode.Override(TonemappingMode.ACES);
            var bl = Override<Bloom>(profile); bl.intensity.Override(0.3f); bl.threshold.Override(1f);
            var vg = Override<Vignette>(profile); vg.intensity.Override(0.25f);
            var dof = Override<DepthOfField>(profile); dof.mode.Override(DepthOfFieldMode.Bokeh);
            dof.focusDistance.Override(6f); dof.focalLength.Override(500f); dof.aperture.Override(16f);
            SurfaceCacheOverride(profile);
            EditorUtility.SetDirty(profile);
            var volGo = new GameObject("Nachbearbeitung");
            var vol = volGo.AddComponent<Volume>();
            vol.isGlobal = true;
            vol.sharedProfile = profile;

            // Kameras
            var kamerasGo = new GameObject("Kameras");
            var steuer = kamerasGo.AddComponent<BildtestKameras>();
            steuer.dof = profile;
            steuer.kameras = new List<Camera>();
            steuer.blende = new List<float>();
            steuer.ziele = new List<Vector3>();
            foreach (var c in sz.kameras)
            {
                var go = new GameObject(c.name);
                go.transform.SetParent(kamerasGo.transform, false);
                go.transform.position = V(c.pos);
                go.transform.rotation = Quaternion.LookRotation(V(c.ziel) - V(c.pos));
                var cam = go.AddComponent<Camera>();
                cam.usePhysicalProperties = true;
                cam.sensorSize = new Vector2(36f, 20.25f);
                cam.gateFit = Camera.GateFitMode.Horizontal;
                cam.focalLength = c.brennweite;
                cam.nearClipPlane = 0.05f;
                cam.farClipPlane = 5000f;
                cam.clearFlags = CameraClearFlags.Skybox;
                cam.allowHDR = true;
                cam.allowMSAA = true;
                var add = go.AddComponent<UniversalAdditionalCameraData>();
                add.renderPostProcessing = true;
                add.antialiasing = AntialiasingMode.SubpixelMorphologicalAntiAliasing;
                add.antialiasingQuality = AntialiasingQuality.High;
                add.renderShadows = true;
                go.SetActive(steuer.kameras.Count == 0);
                if (steuer.kameras.Count == 0) go.tag = "MainCamera";
                steuer.kameras.Add(cam);
                steuer.blende.Add(c.blende * (c.name == "Kamera_Nah" ? 2f : 1f));
                steuer.ziele.Add(V(c.ziel));
            }

            EditorSceneManager.SaveScene(scene, ScenePath);
            var list = EditorBuildSettings.scenes.Where(s => s.path != ScenePath).ToList();
            list.Insert(0, new EditorBuildSettingsScene(ScenePath, true));
            EditorBuildSettings.scenes = list.ToArray();
            try { DynamicGI.UpdateEnvironment(); } catch (Exception) { }
            var sv = SceneView.lastActiveSceneView;
            if (sv != null && steuer.kameras.Count > 0) sv.AlignViewToObject(steuer.kameras[0].transform);
        }

        static void Objekt(string name, GlbLeser.Ergebnis e, Dictionary<string, Material> mats, string meshName, bool shadows)
        {
            var mesh = MeshSpeichern(e.Mesh, meshName);
            var go = new GameObject(name);
            go.AddComponent<MeshFilter>().sharedMesh = mesh;
            var r = go.AddComponent<MeshRenderer>();
            r.sharedMaterials = e.Materialien.Select(n => mats.TryGetValue(n, out var m) ? m : mats["Ameise"]).ToArray();
            r.shadowCastingMode = shadows ? ShadowCastingMode.On : ShadowCastingMode.Off;
            r.receiveShadows = true;
        }

        static T Override<T>(VolumeProfile p) where T : VolumeComponent
        {
            if (p.TryGet(out T c)) return c;
            c = p.Add<T>(true);
            c.name = typeof(T).Name;
            AssetDatabase.AddObjectToAsset(c, p);
            return c;
        }

        static void SurfaceCacheOverride(VolumeProfile p)
        {
            Type t = TypeCache.GetTypesDerivedFrom<VolumeComponent>().FirstOrDefault(x => !x.IsAbstract && x.Name.Contains("SurfaceCache"));
            if (t == null)
            {
                Debug.LogWarning("[Bildtest] Volume Override 'Surface Cache Global Illumination' nicht gefunden – bitte von Hand hinzufügen (siehe Anleitung).");
                return;
            }
            if (p.components.Any(c => c != null && c.GetType() == t)) return;
            var comp = p.Add(t, true);
            comp.name = t.Name;
            AssetDatabase.AddObjectToAsset(comp, p);
            // "Size" anhaken (laut Handbuch nötig), Wert bleibt Standard
            foreach (var f in t.GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic))
                if (typeof(VolumeParameter).IsAssignableFrom(f.FieldType) && f.Name.ToLowerInvariant().Contains("size"))
                    if (f.GetValue(comp) is VolumeParameter vp) vp.overrideState = true;
            Debug.Log("[Bildtest] Volume Override hinzugefügt: " + t.FullName);
        }
    }
}
