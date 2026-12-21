using UnityEditor;
using UnityEngine;

namespace AntSim.EditorTools
{
    /// <summary>
    /// Import-Einstellungen für die Sand-Fotos in Assets/AntSim/Resources/Sand:
    /// *_Normal = Normal-Map, *_ARM = linear (AO/Rauheit sind keine Farben), alles wiederholbar, scharf aus
    /// schrägem Blickwinkel (Aniso 8), volle 2k-Auflösung.
    /// </summary>
    public class SandTextureImport : AssetPostprocessor
    {
        const string Dir = "Assets/AntSim/Resources/Sand";

        void OnPreprocessTexture()
        {
            if (!assetPath.StartsWith(Dir + "/")) return;
            Apply((TextureImporter)assetImporter, assetPath);
        }

        static bool Apply(TextureImporter ti, string path)
        {
            bool normal = path.Contains("_Normal");
            bool linear = normal || path.Contains("_ARM");
            bool changed = false;

            var type = normal ? TextureImporterType.NormalMap : TextureImporterType.Default;
            if (ti.textureType != type) { ti.textureType = type; changed = true; }
            if (ti.sRGBTexture == linear) { ti.sRGBTexture = !linear; changed = true; }
            if (ti.wrapMode != TextureWrapMode.Repeat) { ti.wrapMode = TextureWrapMode.Repeat; changed = true; }
            if (!ti.mipmapEnabled) { ti.mipmapEnabled = true; changed = true; }
            if (ti.anisoLevel < 8) { ti.anisoLevel = 8; changed = true; }
            if (ti.filterMode != FilterMode.Trilinear) { ti.filterMode = FilterMode.Trilinear; changed = true; }
            if (ti.maxTextureSize < 2048) { ti.maxTextureSize = 2048; changed = true; }
            return changed;
        }

        /// <summary>Falls die Fotos schon vor diesem Skript importiert wurden: Einstellungen nachziehen.</summary>
        [InitializeOnLoadMethod]
        static void FixExisting()
        {
            EditorApplication.delayCall += () =>
            {
                if (!AssetDatabase.IsValidFolder(Dir)) return;
                foreach (string guid in AssetDatabase.FindAssets("t:Texture2D", new[] { Dir }))
                {
                    string p = AssetDatabase.GUIDToAssetPath(guid);
                    if (AssetImporter.GetAtPath(p) is TextureImporter ti && Apply(ti, p))
                        ti.SaveAndReimport();
                }
            };
        }
    }
}
