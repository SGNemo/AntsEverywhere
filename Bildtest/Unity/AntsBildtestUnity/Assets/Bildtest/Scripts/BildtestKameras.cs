using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

namespace Bildtest
{
    /// <summary>
    /// Kamera-Wechsel für den Bildtest: Tasten 1–4 (1 = Nahaufnahme, 2 = Total, 3 = Seite, 4 = Oben).
    /// Rechte Maustaste ziehen = um den Blickpunkt drehen, Mausrad = näher/weiter, R = Kamera zurücksetzen.
    /// Stellt die Tiefenschärfe passend zur Kamera ein (Abstand zum Blickpunkt, Blende).
    /// </summary>
    public class BildtestKameras : MonoBehaviour
    {
        public List<Camera> kameras = new List<Camera>();
        public List<float> blende = new List<float>();
        public List<Vector3> ziele = new List<Vector3>();
        public VolumeProfile dof;
        int aktiv;
        Vector3[] startPos;
        Quaternion[] startRot;

        void Start()
        {
            DynamicGI.UpdateEnvironment();
            startPos = new Vector3[kameras.Count];
            startRot = new Quaternion[kameras.Count];
            for (int i = 0; i < kameras.Count; i++) { startPos[i] = kameras[i].transform.position; startRot[i] = kameras[i].transform.rotation; }
            Zeige(0);
        }

        void Zeige(int i)
        {
            if (i < 0 || i >= kameras.Count) return;
            aktiv = i;
            for (int k = 0; k < kameras.Count; k++) kameras[k].gameObject.SetActive(k == i);
            Schaerfe();
        }

        void Schaerfe()
        {
            if (dof == null || !dof.TryGet(out DepthOfField d)) return;
            var cam = kameras[aktiv];
            float dist = Vector3.Distance(cam.transform.position, ziele[aktiv]);
            d.focusDistance.Override(dist);
            // 1 Einheit = 1 cm, Unitys Tiefenschärfe rechnet in Metern: Brennweite × 10 gleicht das aus
            d.focalLength.Override(cam.focalLength * 10f);
            d.aperture.Override(blende[aktiv]);
        }

        void Update()
        {
            for (int k = 0; k < kameras.Count && k < 9; k++)
                if (Input.GetKeyDown(KeyCode.Alpha1 + k) || Input.GetKeyDown(KeyCode.Keypad1 + k)) Zeige(k);
            if (kameras.Count == 0) return;
            var t = kameras[aktiv].transform;
            Vector3 ziel = ziele[aktiv];
            if (Input.GetMouseButton(1))
            {
                t.RotateAround(ziel, Vector3.up, Input.GetAxis("Mouse X") * 3f);
                t.RotateAround(ziel, t.right, -Input.GetAxis("Mouse Y") * 3f);
            }
            float sc = Input.mouseScrollDelta.y;
            if (Mathf.Abs(sc) > 0.01f)
            {
                float dist = Vector3.Distance(t.position, ziel);
                t.position = ziel + (t.position - ziel).normalized * Mathf.Max(1f, dist * (1f - sc * 0.08f));
                Schaerfe();
            }
            if (Input.GetKeyDown(KeyCode.R)) { t.position = startPos[aktiv]; t.rotation = startRot[aktiv]; Schaerfe(); }
        }

        void OnGUI()
        {
            GUI.Label(new Rect(12, 10, 900, 24), "Unity 6.7 URP  ·  " + kameras[aktiv].name + "  ·  Tasten 1–4 Kamera, rechte Maus drehen, Mausrad Abstand, R zurück");
        }
    }
}
