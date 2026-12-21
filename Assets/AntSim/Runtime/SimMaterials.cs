using UnityEngine;
using UnityEngine.Rendering;

namespace AntSim
{
    /// <summary>
    /// Materialien für URP (Standard) – mit Rückfall auf die alte Built-in-Pipeline, falls URP fehlt.
    /// Die Vorlagen liegen in Assets/AntSim/Resources (vom Editor-Setup erzeugt), damit die Shader
    /// auch in der fertigen .exe enthalten sind.
    /// </summary>
    public static class SimMaterials
    {
        public const string LitTemplate = "AntSimLit";
        public const string UnlitTemplate = "AntSimUnlit";

        static bool UsingSrp => GraphicsSettings.currentRenderPipeline != null;

        public static Material Lit(Color color, Texture texture = null, float smoothness = 0.15f)
        {
            Material m = FromTemplate(LitTemplate, UsingSrp ? "Universal Render Pipeline/Lit" : "Standard");
            SetColor(m, color);
            if (texture != null)
            {
                if (m.HasProperty("_BaseMap")) m.SetTexture("_BaseMap", texture);
                if (m.HasProperty("_MainTex")) m.SetTexture("_MainTex", texture);
            }
            if (m.HasProperty("_Smoothness")) m.SetFloat("_Smoothness", smoothness);
            if (m.HasProperty("_Glossiness")) m.SetFloat("_Glossiness", smoothness);
            return m;
        }

        public static Material Unlit(Color color)
        {
            Material m = FromTemplate(UnlitTemplate, UsingSrp ? "Universal Render Pipeline/Unlit" : "Unlit/Color");
            SetColor(m, color);
            return m;
        }

        static void SetColor(Material m, Color c)
        {
            if (m.HasProperty("_BaseColor")) m.SetColor("_BaseColor", c);
            if (m.HasProperty("_Color")) m.SetColor("_Color", c);
        }

        static Material FromTemplate(string resource, string fallbackShader)
        {
            var template = Resources.Load<Material>(resource);
            Material m;
            if (template != null && template.shader != null && template.shader.isSupported)
            {
                m = new Material(template);
            }
            else
            {
                Shader s = Shader.Find(fallbackShader);
                if (s == null) s = Shader.Find("Standard");
                if (s == null) s = Shader.Find("Hidden/InternalErrorShader");
                m = new Material(s);
            }
            m.enableInstancing = true;
            return m;
        }

        /// <summary>Körnige Bodentextur, per Code erzeugt (keine Bilddateien nötig).</summary>
        public static Texture2D GrainTexture(int size = 128, int seed = 7)
        {
            var tex = new Texture2D(size, size, TextureFormat.RGBA32, true)
            {
                name = "AntSim Grain",
                wrapMode = TextureWrapMode.Repeat,
                filterMode = FilterMode.Bilinear,
                anisoLevel = 4,
            };
            var rnd = new System.Random(seed);
            var px = new Color32[size * size];
            for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                // Mischung aus feinem Rauschen und gröberen "Körnern"
                float fine = (float)rnd.NextDouble();
                float coarse = Mathf.PerlinNoise(x * 0.18f + seed, y * 0.18f) ;
                float speck = rnd.NextDouble() < 0.04 ? 0.35f : 0f;
                float v = Mathf.Clamp01(0.62f + 0.22f * (coarse - 0.5f) + 0.18f * (fine - 0.5f) + speck);
                byte b = (byte)(v * 255f);
                px[x + y * size] = new Color32(b, b, b, 255);
            }
            tex.SetPixels32(px);
            tex.Apply(true);
            return tex;
        }
    }
}
