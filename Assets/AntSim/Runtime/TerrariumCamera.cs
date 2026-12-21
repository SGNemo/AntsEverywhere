using UnityEngine;

namespace AntSim
{
    /// <summary>
    /// Kamera, die um das Terrarium kreist. Bedienung kommt vom Bedienfeld (AntHud),
    /// damit es mit jedem Unity-Eingabesystem funktioniert.
    /// </summary>
    public class TerrariumCamera : MonoBehaviour
    {
        public Vector3 target;
        public float distance = 45f;
        public float yaw;          // 0 = von vorne
        public float pitch = 12f;
        public float minDistance = 3f;
        public float maxDistance = 150f;

        float curYaw, curPitch, curDistance;
        Vector3 curTarget;
        bool first = true;

        /// <summary>Seite, von der die Kamera schaut: 0 vorne, 1 links, 2 hinten, 3 rechts, 4 von oben.</summary>
        public int Side
        {
            get
            {
                if (pitch > 55f) return 4;
                return Mathf.RoundToInt(Mathf.Repeat(yaw, 360f) / 90f) % 4;
            }
        }

        /// <summary>Seitenrichtung ohne "oben" (für die Pfeiltasten).</summary>
        public int HorizontalSide => Mathf.RoundToInt(Mathf.Repeat(yaw, 360f) / 90f) % 4;

        public static readonly string[] SideNames = { "Vorne", "Links", "Hinten", "Rechts", "Oben" };

        /// <summary>Von oben auf das Terrarium schauen (für den waagerechten Schnitt).</summary>
        public void SnapToTop()
        {
            yaw = Mathf.Round(yaw / 90f) * 90f;
            pitch = 85f;
        }

        public void Rotate(float dYaw, float dPitch)
        {
            yaw += dYaw;
            pitch = Mathf.Clamp(pitch + dPitch, -20f, 85f);
        }

        public void Zoom(float factor) => distance = Mathf.Clamp(distance * factor, minDistance, maxDistance);

        public void Pan(Vector3 worldDelta) => target += worldDelta;

        public void SnapToSide(int side)
        {
            // kürzesten Weg zur gewünschten Seite drehen
            float want = side * 90f;
            float delta = Mathf.DeltaAngle(yaw, want);
            yaw += delta;
            pitch = 5f;
        }

        public void ResetView(Vector3 center, float dist)
        {
            target = center;
            distance = dist;
            yaw = Mathf.Round(yaw / 90f) * 90f;
            pitch = 12f;
        }

        void LateUpdate()
        {
            if (first)
            {
                curYaw = yaw; curPitch = pitch; curDistance = distance; curTarget = target;
                first = false;
            }
            float k = 1f - Mathf.Exp(-12f * Time.unscaledDeltaTime);
            curYaw = Mathf.LerpAngle(curYaw, yaw, k);
            curPitch = Mathf.Lerp(curPitch, pitch, k);
            curDistance = Mathf.Lerp(curDistance, distance, k);
            curTarget = Vector3.Lerp(curTarget, target, k);

            Quaternion rot = Quaternion.Euler(curPitch, curYaw, 0f);
            transform.position = curTarget + rot * new Vector3(0f, 0f, -curDistance);
            transform.rotation = rot;
        }
    }
}
