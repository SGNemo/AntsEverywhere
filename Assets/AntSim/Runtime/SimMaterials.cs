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
        public const string SandTemplate = "AntSimSand";
        public const string SandShader = "AntSim/Sand";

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

        /// <summary>
        /// Sand als Masse (Shader AntSim/Sand, Assets/AntSim/Shaders): Körner werden für jeden Punkt im Raum
        /// berechnet statt als Bild aufgelegt – keine Nähte, kein Verziehen, kein Kachelmuster.
        /// Gibt null zurück, wenn der Shader nicht verfügbar ist (dann bitte Lit mit GrainTexture nehmen).
        /// </summary>
        public static Material Sand(Color color, float smoothness, float poreDarkness = 0.35f, float grainBump = 0.7f)
        {
            if (!UsingSrp) return null;
            Material m;
            var template = Resources.Load<Material>(SandTemplate);
            if (template != null && template.shader != null && template.shader.isSupported)
            {
                m = new Material(template);
            }
            else
            {
                Shader s = Shader.Find(SandShader);
                if (s == null || !s.isSupported) return null;
                m = new Material(s);
            }
            m.enableInstancing = true;
            SetColor(m, color);
            m.SetFloat("_Smoothness", smoothness);
            m.SetFloat("_PoreDarkness", poreDarkness);
            m.SetFloat("_GrainBump", grainBump);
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

        /// <summary>
        /// Körnige Bodentextur, per Code erzeugt (keine Bilddateien nötig): einzelne Sandkörner von
        /// 0,1–0,3 mm (bei 1,5 cm pro Kachel), Quarz/Feldspat/dunkle Minerale, Poren dazwischen.
        /// Graustufen-nah, die Bodenfarbe kommt vom Material.
        /// </summary>
        public static Texture2D GrainTexture(int size = 512, int seed = 7)
        {
            var tex = new Texture2D(size, size, TextureFormat.RGBA32, true)
            {
                name = "AntSim Sand",
                wrapMode = TextureWrapMode.Repeat,
                filterMode = FilterMode.Trilinear,
                anisoLevel = 8,
            };
            byte[] rgba = SandVisuals.Texture(size, seed);
            var px = new Color32[size * size];
            for (int p = 0; p < px.Length; p++)
                px[p] = new Color32(rgba[p * 4], rgba[p * 4 + 1], rgba[p * 4 + 2], rgba[p * 4 + 3]);
            tex.SetPixels32(px);
            tex.Apply(true);
            return tex;
        }
    }
}
