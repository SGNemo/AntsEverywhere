using Unity.Mathematics;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

namespace AntSim
{
    /// <summary>
    /// Licht und Kamera wie bei einem Makrofoto: Farbwiedergabe wie ein Film (ACES), leichtes Leuchten
    /// nasser Glanzstellen, dunklere Bildränder und Tiefenunschärfe mit Autofokus auf den Sand in der Bildmitte.
    /// Dazu wird die Reichweite der Schatten an den Kameraabstand angepasst: nah dran = scharfe, feine Schatten.
    /// Wird von AntSimulation automatisch an die Kamera gehängt. Alles lässt sich im Inspector abschalten.
    /// </summary>
    public class SimLook : MonoBehaviour
    {
        [Tooltip("Filmische Farben, Leuchten, Vignette (Nachbearbeitung von URP).")]
        public bool postProcessing = true;
        [Tooltip("Tiefenunschärfe wie bei einem Makro-Objektiv; scharf ist immer der Sand in der Bildmitte.")]
        public bool depthOfField = true;
        [Tooltip("Wie stark die Unschärfe ist (1 = wie ein Makrofoto).")]
        [Range(0f, 3f)] public float blurStrength = 1f;
        [Tooltip("Helligkeit in Blendenstufen (ACES macht das Bild etwas dunkler).")]
        [Range(-2f, 2f)] public float exposure = 0.35f;
        [Tooltip("Schatten-Reichweite folgt dem Kameraabstand (feinere Schatten beim Reinzoomen).")]
        public bool adaptiveShadows = true;

        public AntSimulation sim;

        Camera cam;
        TerrariumCamera orbit;
        Volume volume;
        VolumeProfile profile;
        Tonemapping tonemapping;
        Bloom bloom;
        Vignette vignette;
        ColorAdjustments colorAdjust;
        DepthOfField dof;

        UniversalRenderPipelineAsset urp;
        float originalShadowDistance = -1f;
        float focus = -1f;
        int frame;

        void Start()
        {
            cam = GetComponent<Camera>();
            orbit = GetComponent<TerrariumCamera>();

            var camData = cam.GetUniversalAdditionalCameraData();
            if (camData != null) camData.renderPostProcessing = true;
            cam.allowHDR = true;

            profile = ScriptableObject.CreateInstance<VolumeProfile>();
            profile.name = "AntSim Makrofoto";

            tonemapping = profile.Add<Tonemapping>();
            tonemapping.mode.Override(TonemappingMode.ACES);

            colorAdjust = profile.Add<ColorAdjustments>();
            colorAdjust.postExposure.Override(exposure);
            colorAdjust.contrast.Override(6f);
            colorAdjust.saturation.Override(4f);

            bloom = profile.Add<Bloom>();
            bloom.threshold.Override(1.1f);  // nur echte Glanzlichter (nasse Körner)
            bloom.intensity.Override(0.12f);
            bloom.scatter.Override(0.6f);

            vignette = profile.Add<Vignette>();
            vignette.intensity.Override(0.22f);
            vignette.smoothness.Override(0.45f);

            dof = profile.Add<DepthOfField>();
            dof.mode.Override(DepthOfFieldMode.Bokeh);
            dof.focusDistance.Override(10f);
            dof.focalLength.Override(100f);
            dof.aperture.Override(8f);
            dof.bladeCount.Override(6);

            var vgo = new GameObject("Licht und Kamera (Makrofoto)");
            vgo.transform.SetParent(transform, false);
            vgo.layer = gameObject.layer;
            volume = vgo.AddComponent<Volume>();
            volume.isGlobal = true;
            volume.priority = 10f;
            volume.sharedProfile = profile;

            urp = GraphicsSettings.currentRenderPipeline as UniversalRenderPipelineAsset;
            if (urp != null) originalShadowDistance = urp.shadowDistance;
        }

        void LateUpdate()
        {
            if (volume == null) return;
            volume.weight = postProcessing ? 1f : 0f;
            colorAdjust.postExposure.value = exposure;

            float camDist = orbit != null ? orbit.distance : 40f;

            // Autofokus: Abstand zum ersten sichtbaren Sand in der Bildmitte (nicht jedes Bild nötig)
            if (depthOfField && (frame++ & 3) == 0)
            {
                float want = camDist;
                if (sim != null && sim.RaycastSoil(new Ray(cam.transform.position, cam.transform.forward), out int3 hit))
                {
                    Vector3 c = sim.Grid.Center(hit);
                    want = Mathf.Max(Vector3.Dot(c - cam.transform.position, cam.transform.forward), cam.nearClipPlane * 2f);
                }
                focus = focus < 0f ? want : Mathf.Lerp(focus, want, 0.35f);
            }

            dof.active = postProcessing && depthOfField && focus > 0f && blurStrength > 0.01f;
            if (dof.active)
            {
                // Nah dran wie ein Makrofoto (wenig Schärfentiefe), von weitem nur ein Hauch.
                float closeness = Mathf.InverseLerp(Mathf.Log(40f), Mathf.Log(2f), Mathf.Log(Mathf.Max(focus, 0.1f)));
                float target = Mathf.Lerp(0.2f, 0.6f, closeness) * blurStrength;
                Lens(focus, target, out float focal, out float aperture);
                dof.focusDistance.value = focus;
                dof.focalLength.value = focal;
                dof.aperture.value = aperture;
            }

            if (urp != null && originalShadowDistance > 0f)
            {
                // Was weiter weg ist als der Terrarium-Rand, braucht keinen Schatten; nah dran feinere Schattenpunkte.
                float want = adaptiveShadows ? Mathf.Clamp(camDist * 1.6f + 12f, 8f, originalShadowDistance) : originalShadowDistance;
                if (Mathf.Abs(urp.shadowDistance - want) > 0.5f) urp.shadowDistance = want;
            }
        }

        /// <summary>
        /// Objektiv so wählen, dass Dinge weit hinter der Schärfe um "target" × (größte Unschärfe) verwischen.
        /// URP rechnet maxCoC = (Brennweite/Blende · Brennweite/1000) / (Fokus − Brennweite/1000).
        /// </summary>
        static void Lens(float focusDist, float target, out float focal, out float aperture)
        {
            focal = 300f;
            float f = focal / 1000f;
            aperture = focusDist > f * 1.5f ? focal * f / (target * (focusDist - f)) : 99f;
            if (aperture > 32f)
            {
                // Sehr nah: Blende ganz zu, dafür kürzere Brennweite (f² + 32·t·f − 32000·t·P = 0)
                aperture = 32f;
                float t = Mathf.Max(target, 1e-3f);
                focal = Mathf.Clamp((-32f * t + Mathf.Sqrt(1024f * t * t + 128000f * t * focusDist)) * 0.5f, 1f, 300f);
            }
            aperture = Mathf.Clamp(aperture, 1f, 32f);
        }

        void OnDestroy()
        {
            if (urp != null && originalShadowDistance > 0f) urp.shadowDistance = originalShadowDistance;
            if (profile != null) Destroy(profile);
        }
    }
}
