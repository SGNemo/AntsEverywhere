using System.Collections.Generic;
using UnityEngine;

namespace AntSim
{
    /// <summary>Erzeugt einfache Meshes per Code: Würfel und eine Low-Poly-Ameise (Lasius niger, ca. 4,5 mm).</summary>
    public static class MeshFactory
    {
        public static Mesh Cube()
        {
            var verts = new List<Vector3>();
            var norms = new List<Vector3>();
            var uvs = new List<Vector2>();
            var tris = new List<int>();
            AddBox(verts, norms, uvs, tris, Matrix4x4.identity);
            var m = new Mesh { name = "AntSim Cube" };
            m.SetVertices(verts);
            m.SetNormals(norms);
            m.SetUVs(0, uvs);
            m.SetTriangles(tris, 0);
            m.RecalculateBounds();
            return m;
        }

        /// <summary>Getragener Krümel: viele kleine, kantig-runde Sandkörner (Durchmesser ≈ 1), siehe SandVisuals.</summary>
        public static Mesh Crumb(int seed = 3)
        {
            var d = SandVisuals.Crumb(seed);
            int nv = d.VertexCount;
            var verts = new List<Vector3>(nv);
            var norms = new List<Vector3>(nv);
            var uvs = new List<Vector2>(nv);
            for (int i = 0; i < nv; i++)
            {
                verts.Add(new Vector3(d.positions[i * 3], d.positions[i * 3 + 1], d.positions[i * 3 + 2]));
                norms.Add(new Vector3(d.normals[i * 3], d.normals[i * 3 + 1], d.normals[i * 3 + 2]));
                uvs.Add(new Vector2(d.uvs[i * 2], d.uvs[i * 2 + 1]));
            }
            var m = new Mesh { name = "AntSim Crumb" };
            m.SetVertices(verts);
            m.SetNormals(norms);
            m.SetUVs(0, uvs);
            m.SetTriangles(d.triangles, 0);
            m.RecalculateBounds();
            return m;
        }

        /// <summary>Einheitswürfel (-0.5..0.5), transformiert mit matrix.</summary>
        static void AddBox(List<Vector3> v, List<Vector3> n, List<Vector2> uv, List<int> t, Matrix4x4 matrix)
        {
            Vector3[] dirs = { Vector3.right, Vector3.left, Vector3.up, Vector3.down, Vector3.forward, Vector3.back };
            foreach (var d in dirs)
            {
                Vector3 b = Mathf.Abs(d.y) > 0.5f ? Vector3.forward : Vector3.up;
                Vector3 a = Vector3.Cross(d, b);
                Vector3 c = d * 0.5f;
                int s = v.Count;
                Vector3[] corners = { c + (-a - b) * 0.5f, c + (-a + b) * 0.5f, c + (a + b) * 0.5f, c + (a - b) * 0.5f };
                Vector2[] cuv = { new Vector2(0, 0), new Vector2(0, 1), new Vector2(1, 1), new Vector2(1, 0) };
                Vector3 wn = matrix.MultiplyVector(d).normalized;
                for (int k = 0; k < 4; k++)
                {
                    v.Add(matrix.MultiplyPoint3x4(corners[k]));
                    n.Add(wn);
                    uv.Add(cuv[k]);
                }
                t.Add(s); t.Add(s + 1); t.Add(s + 2);
                t.Add(s); t.Add(s + 2); t.Add(s + 3);
            }
        }

        static void AddEllipsoid(List<Vector3> v, List<Vector3> n, List<Vector2> uv, List<int> t,
            Vector3 center, Vector3 radii, int rings = 6, int segments = 8)
        {
            int start = v.Count;
            for (int r = 0; r <= rings; r++)
            {
                float phi = Mathf.PI * r / rings;
                for (int s = 0; s <= segments; s++)
                {
                    float theta = 2f * Mathf.PI * s / segments;
                    // Längsachse = Z (Laufrichtung)
                    var unit = new Vector3(Mathf.Sin(phi) * Mathf.Cos(theta), Mathf.Sin(phi) * Mathf.Sin(theta), Mathf.Cos(phi));
                    v.Add(center + Vector3.Scale(unit, radii));
                    n.Add(new Vector3(unit.x / radii.x, unit.y / radii.y, unit.z / radii.z).normalized);
                    uv.Add(new Vector2((float)s / segments, (float)r / rings));
                }
            }
            int row = segments + 1;
            for (int r = 0; r < rings; r++)
            for (int s = 0; s < segments; s++)
            {
                int i0 = start + r * row + s;
                int i1 = i0 + 1;
                int i2 = i0 + row;
                int i3 = i2 + 1;
                // Reihenfolge so, dass die Dreiecke nach außen zeigen (Unity: im Uhrzeigersinn)
                t.Add(i0); t.Add(i2); t.Add(i1);
                t.Add(i1); t.Add(i2); t.Add(i3);
            }
        }

        static void AddRod(List<Vector3> v, List<Vector3> n, List<Vector2> uv, List<int> t,
            Vector3 from, Vector3 to, float thickness)
        {
            Vector3 d = to - from;
            if (d.sqrMagnitude < 1e-8f) return;
            Quaternion rot = Quaternion.LookRotation(d.normalized, Mathf.Abs(d.normalized.y) > 0.9f ? Vector3.forward : Vector3.up);
            var m = Matrix4x4.TRS((from + to) * 0.5f, rot, new Vector3(thickness, thickness, d.magnitude));
            AddBox(v, n, uv, t, m);
        }

        /// <summary>Einfaches Oval mit Radius 0,5 (Würfel 1 × 1 × 1 passt drumherum) – für Eier, Larven, Puppen.</summary>
        public static Mesh Blob()
        {
            var v = new List<Vector3>();
            var n = new List<Vector3>();
            var uv = new List<Vector2>();
            var t = new List<int>();
            AddEllipsoid(v, n, uv, t, Vector3.zero, new Vector3(0.5f, 0.5f, 0.5f), 6, 10);
            var mesh = new Mesh { name = "AntSim Blob" };
            mesh.SetVertices(v);
            mesh.SetNormals(n);
            mesh.SetUVs(0, uv);
            mesh.SetTriangles(t, 0);
            mesh.RecalculateBounds();
            return mesh;
        }

        /// <summary>
        /// Ameise in Zentimetern, Füße auf y = 0, Kopf zeigt nach +Z. Gesamtlänge ca. 0,45 cm.
        /// </summary>
        public static Mesh Ant()
        {
            var v = new List<Vector3>();
            var n = new List<Vector3>();
            var uv = new List<Vector2>();
            var t = new List<int>();

            const float h = 0.075f; // Körperhöhe über dem Boden
            AddEllipsoid(v, n, uv, t, new Vector3(0, h, -0.13f), new Vector3(0.065f, 0.058f, 0.10f)); // Hinterleib (Gaster)
            AddEllipsoid(v, n, uv, t, new Vector3(0, h + 0.005f, -0.025f), new Vector3(0.018f, 0.025f, 0.02f), 4, 6); // Stielchen (Petiolus)
            AddEllipsoid(v, n, uv, t, new Vector3(0, h + 0.01f, 0.04f), new Vector3(0.035f, 0.035f, 0.07f)); // Brust (Mesosoma)
            AddEllipsoid(v, n, uv, t, new Vector3(0, h + 0.01f, 0.15f), new Vector3(0.048f, 0.042f, 0.045f)); // Kopf

            // 6 Beine: je Oberschenkel und Unterschenkel
            float[] zs = { 0.075f, 0.04f, 0.005f };
            float[] reach = { 0.06f, 0.0f, -0.07f };
            for (int side = -1; side <= 1; side += 2)
            {
                for (int k = 0; k < 3; k++)
                {
                    var hip = new Vector3(side * 0.025f, h, zs[k]);
                    var knee = new Vector3(side * 0.10f, h + 0.045f, zs[k] + reach[k] * 0.5f);
                    var foot = new Vector3(side * 0.16f, 0f, zs[k] + reach[k]);
                    AddRod(v, n, uv, t, hip, knee, 0.012f);
                    AddRod(v, n, uv, t, knee, foot, 0.009f);
                }

                // Fühler (gekniet)
                var root = new Vector3(side * 0.02f, h + 0.035f, 0.18f);
                var elbow = new Vector3(side * 0.05f, h + 0.09f, 0.22f);
                var tip = new Vector3(side * 0.09f, h + 0.06f, 0.30f);
                AddRod(v, n, uv, t, root, elbow, 0.008f);
                AddRod(v, n, uv, t, elbow, tip, 0.007f);
            }

            var mesh = new Mesh { name = "AntSim Ant (Low-Poly)" };
            mesh.SetVertices(v);
            mesh.SetNormals(n);
            mesh.SetUVs(0, uv);
            mesh.SetTriangles(t, 0);
            mesh.RecalculateBounds();
            return mesh;
        }
    }
}
