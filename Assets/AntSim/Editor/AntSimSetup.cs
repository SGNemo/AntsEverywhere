using System;
using System.IO;
using System.Reflection;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using UnityEngine.SceneManagement;

namespace AntSim.EditorTools
{
    /// <summary>
    /// Richtet das Projekt beim ersten Öffnen automatisch ein, damit man nur noch auf Play drücken muss:
    /// 1. URP-Grafikeinstellungen anlegen und aktivieren
    /// 2. Material-Vorlagen anlegen (damit die Shader auch in der .exe landen)
    /// 3. Szene "Terrarium" anlegen, öffnen und für den Windows-Build eintragen
    /// Erneut ausführen: Menü "AntSim" → "Projekt einrichten".
    /// </summary>
    [InitializeOnLoad]
    public static class AntSimSetup
    {
        const string GeneratedDir = "Assets/AntSim/Generated";
        const string ResourcesDir = "Assets/AntSim/Resources";
        const string ScenePath = "Assets/Scenes/Terrarium.unity";
        const string UrpAssetPath = GeneratedDir + "/AntSim_URP.asset";
        const string RendererPath = GeneratedDir + "/AntSim_URP_Renderer.asset";

        static AntSimSetup()
        {
            EditorApplication.delayCall += () =>
            {
                if (EditorApplication.isPlayingOrWillChangePlaymode) return;
                if (NeedsSetup()) Run(false);
            };
        }

        static bool NeedsSetup() =>
            GraphicsSettings.defaultRenderPipeline == null ||
            !File.Exists(ScenePath) ||
            !File.Exists(ResourcesDir + "/" + SimMaterials.LitTemplate + ".mat") ||
            !File.Exists(ResourcesDir + "/" + SimMaterials.UnlitTemplate + ".mat") ||
            (GraphicsSettings.defaultRenderPipeline != null && !File.Exists(ResourcesDir + "/" + SimMaterials.SandTemplate + ".mat")) ||
            (GraphicsSettings.defaultRenderPipeline != null && !File.Exists(ResourcesDir + "/" + SimMaterials.XRayTemplate + ".mat"));

        [MenuItem("AntSim/Projekt einrichten")]
        static void RunFromMenu() => Run(true);

        [MenuItem("AntSim/Terrarium-Szene öffnen")]
        static void OpenScene()
        {
            if (File.Exists(ScenePath) && EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo())
                EditorSceneManager.OpenScene(ScenePath);
        }

        static void Run(bool verbose)
        {
            try
            {
                EnsureFolder(GeneratedDir);
                EnsureFolder(ResourcesDir);
                EnsureFolder("Assets/Scenes");

                bool urp = EnsureUrp();
                EnsureMaterialTemplates(urp);
                EnsureScene();
                AssetDatabase.SaveAssets();

                Debug.Log("[AntSim] Projekt ist eingerichtet. Szene 'Terrarium' ist offen – einfach oben auf ▶ Play drücken.");
                if (verbose)
                    EditorUtility.DisplayDialog("AntSim", "Projekt ist eingerichtet.\n\nOben in der Mitte auf ▶ (Play) drücken, um den Prototyp zu starten.", "OK");
            }
            catch (Exception ex)
            {
                Debug.LogError("[AntSim] Einrichtung fehlgeschlagen: " + ex);
            }
        }

        static void EnsureFolder(string path)
        {
            if (AssetDatabase.IsValidFolder(path)) return;
            string parent = Path.GetDirectoryName(path)?.Replace('\\', '/');
            if (!string.IsNullOrEmpty(parent) && !AssetDatabase.IsValidFolder(parent)) EnsureFolder(parent);
            AssetDatabase.CreateFolder(parent, Path.GetFileName(path));
        }

        /// <summary>Legt eine URP-Pipeline an, falls noch keine aktiv ist. Gibt zurück, ob URP aktiv ist.</summary>
        static bool EnsureUrp()
        {
            if (GraphicsSettings.defaultRenderPipeline is UniversalRenderPipelineAsset) return true;
            if (GraphicsSettings.defaultRenderPipeline != null)
            {
                Debug.LogWarning("[AntSim] Es ist bereits eine andere Render-Pipeline aktiv – wird beibehalten.");
                return false;
            }

            var asset = AssetDatabase.LoadAssetAtPath<UniversalRenderPipelineAsset>(UrpAssetPath);
            if (asset == null)
            {
                var rendererData = ScriptableObject.CreateInstance<UniversalRendererData>();
                TryAssignDefaultPostProcessData(rendererData);
                AssetDatabase.CreateAsset(rendererData, RendererPath);

                asset = UniversalRenderPipelineAsset.Create(rendererData);
                asset.shadowDistance = 150f;      // Terrarium ist klein: Schatten-Reichweite in cm
                asset.msaaSampleCount = 4;
                AssetDatabase.CreateAsset(asset, UrpAssetPath);
                AssetDatabase.SaveAssets();
            }

            GraphicsSettings.defaultRenderPipeline = asset;
            for (int i = 0; i < QualitySettings.names.Length; i++)
            {
                // Qualitätsstufen ohne eigene Pipeline nutzen automatisch die Standard-Pipeline.
                // Stufen mit fremder Pipeline (z. B. aus einem Template) auf unsere umstellen.
                var q = QualitySettings.GetRenderPipelineAssetAt(i);
                if (q != null && !(q is UniversalRenderPipelineAsset))
                {
                    QualitySettings.SetQualityLevel(i, false);
                    QualitySettings.renderPipeline = asset;
                }
            }
            Debug.Log("[AntSim] URP (Universal Render Pipeline) wurde eingerichtet.");
            return true;
        }

        static void TryAssignDefaultPostProcessData(UniversalRendererData data)
        {
            try
            {
                var m = typeof(PostProcessData).GetMethod("GetDefaultPostProcessData",
                    BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public);
                if (m != null) data.postProcessData = m.Invoke(null, null) as PostProcessData;
            }
            catch (Exception)
            {
                // Ohne Post-Processing läuft der Prototyp genauso.
            }
        }

        static void EnsureMaterialTemplates(bool urp)
        {
            CreateTemplate(SimMaterials.LitTemplate, urp ? "Universal Render Pipeline/Lit" : "Standard");
            CreateTemplate(SimMaterials.UnlitTemplate, urp ? "Universal Render Pipeline/Unlit" : "Unlit/Color");
            if (urp) CreateTemplate(SimMaterials.SandTemplate, SimMaterials.SandShader); // Sand als Masse (nur URP)
            if (urp) CreateTemplate(SimMaterials.XRayTemplate, SimMaterials.XRayShader); // Röntgen-Ansicht (nur URP)
        }

        static void CreateTemplate(string name, string shaderName)
        {
            string path = ResourcesDir + "/" + name + ".mat";
            var shader = Shader.Find(shaderName);
            if (shader == null)
            {
                Debug.LogWarning("[AntSim] Shader nicht gefunden: " + shaderName);
                return;
            }
            var existing = AssetDatabase.LoadAssetAtPath<Material>(path);
            if (existing != null)
            {
                if (existing.shader != shader) existing.shader = shader;
                existing.enableInstancing = true;
                EditorUtility.SetDirty(existing);
                return;
            }
            var mat = new Material(shader) { name = name, enableInstancing = true };
            AssetDatabase.CreateAsset(mat, path);
        }

        static void EnsureScene()
        {
            if (!File.Exists(ScenePath))
            {
                if (!EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo()) return;
                var scene = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
                var go = new GameObject("AntSimulation");
                go.AddComponent<AntSimulation>();
                EditorSceneManager.SaveScene(scene, ScenePath);
            }

            var scenes = EditorBuildSettings.scenes;
            bool listed = false;
            foreach (var s in scenes)
                if (s.path == ScenePath) listed = true;
            if (!listed)
            {
                var list = new EditorBuildSettingsScene[scenes.Length + 1];
                list[0] = new EditorBuildSettingsScene(ScenePath, true);
                Array.Copy(scenes, 0, list, 1, scenes.Length);
                EditorBuildSettings.scenes = list;
            }

            if (SceneManager.GetActiveScene().path != ScenePath && EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo())
                EditorSceneManager.OpenScene(ScenePath);
        }
    }
}
