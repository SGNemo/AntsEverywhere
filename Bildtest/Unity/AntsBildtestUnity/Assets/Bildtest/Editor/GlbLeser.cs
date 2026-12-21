using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using UnityEngine;
using UnityEngine.Rendering;

namespace Bildtest.EditorTools
{
    /// <summary>
    /// Liest die .glb-Dateien aus "colonylab export" (Tools/ColonyLab/Src/Export.cs) – genau dieses Format, kein
    /// allgemeiner glTF-Importer. Rechnet zurück in die Koordinaten der Simulation (cm, y oben, -z = vordere Scheibe),
    /// also genau so, wie der Unity-Prototyp die Welt aufbaut. Je glTF-Primitive ein Submesh; Materialnamen bleiben erhalten.
    /// UV 0 der Datei (Sand: Feuchte, lose Krümel) landet in UV-Kanal 0 und 1 (der Sand-Shader liest Kanal 1).
    /// </summary>
    public static class GlbLeser
    {
        public sealed class Ergebnis
        {
            public Mesh Mesh;
            public List<string> Materialien = new List<string>();
        }

        public static Ergebnis Lade(string pfad)
        {
            byte[] b = File.ReadAllBytes(pfad);
            if (b.Length < 20 || BitConverter.ToUInt32(b, 0) != 0x46546C67u) throw new IOException("Keine .glb-Datei: " + pfad);
            int jsonLen = (int)BitConverter.ToUInt32(b, 12);
            string json = Encoding.UTF8.GetString(b, 20, jsonLen);
            int binStart = 20 + jsonLen + 8;
            var root = (Dictionary<string, object>)MiniJson.Parse(json);
            var accessors = (List<object>)root["accessors"];
            var views = (List<object>)root["bufferViews"];
            var mats = root.ContainsKey("materials") ? (List<object>)root["materials"] : new List<object>();
            var meshes = (List<object>)root["meshes"];

            var pos = new List<Vector3>();
            var nor = new List<Vector3>();
            var uv = new List<Vector2>();
            var subs = new List<int[]>();
            var e = new Ergebnis();

            foreach (Dictionary<string, object> mesh in meshes)
            foreach (Dictionary<string, object> prim in (List<object>)mesh["primitives"])
            {
                var attr = (Dictionary<string, object>)prim["attributes"];
                int baseV = pos.Count;
                float[] p = Floats(b, binStart, accessors, views, Int(attr["POSITION"]), out int n, out _);
                float[] q = Floats(b, binStart, accessors, views, Int(attr["NORMAL"]), out _, out _);
                float[] t = attr.ContainsKey("TEXCOORD_0") ? Floats(b, binStart, accessors, views, Int(attr["TEXCOORD_0"]), out _, out _) : null;
                for (int i = 0; i < n; i++)
                {
                    // glTF (Meter, rechtshändig) -> Simulation (cm, linkshändig): z spiegeln, × 100
                    pos.Add(new Vector3(p[i * 3] * 100f, p[i * 3 + 1] * 100f, -p[i * 3 + 2] * 100f));
                    nor.Add(new Vector3(q[i * 3], q[i * 3 + 1], -q[i * 3 + 2]));
                    uv.Add(t != null ? new Vector2(t[i * 2], t[i * 2 + 1]) : Vector2.zero);
                }
                uint[] idx = UInts(b, binStart, accessors, views, Int(prim["indices"]));
                var tri = new int[idx.Length];
                for (int k = 0; k + 2 < idx.Length; k += 3)
                {   // Spiegelung ⇒ Umlaufsinn zurückdrehen
                    tri[k] = baseV + (int)idx[k];
                    tri[k + 1] = baseV + (int)idx[k + 2];
                    tri[k + 2] = baseV + (int)idx[k + 1];
                }
                subs.Add(tri);
                string matName = "Material";
                if (prim.ContainsKey("material"))
                {
                    var md = (Dictionary<string, object>)mats[Int(prim["material"])];
                    if (md.ContainsKey("name")) matName = (string)md["name"];
                }
                e.Materialien.Add(matName);
            }

            var m = new Mesh { name = Path.GetFileNameWithoutExtension(pfad), indexFormat = IndexFormat.UInt32 };
            m.SetVertices(pos);
            m.SetNormals(nor);
            m.SetUVs(0, uv);
            m.SetUVs(1, uv);
            m.subMeshCount = subs.Count;
            for (int s = 0; s < subs.Count; s++) m.SetTriangles(subs[s], s, false);
            m.RecalculateBounds();
            m.RecalculateTangents();
            e.Mesh = m;
            return e;
        }

        static int Int(object o) => Convert.ToInt32(o, CultureInfo.InvariantCulture);

        static float[] Floats(byte[] b, int bin, List<object> acc, List<object> views, int i, out int count, out int comps)
        {
            var a = (Dictionary<string, object>)acc[i];
            var v = (Dictionary<string, object>)views[Int(a["bufferView"])];
            count = Int(a["count"]);
            comps = (string)a["type"] == "VEC4" ? 4 : (string)a["type"] == "VEC3" ? 3 : (string)a["type"] == "VEC2" ? 2 : 1;
            int off = bin + Int(v["byteOffset"]) + (a.ContainsKey("byteOffset") ? Int(a["byteOffset"]) : 0);
            var r = new float[count * comps];
            Buffer.BlockCopy(b, off, r, 0, r.Length * 4);
            return r;
        }

        static uint[] UInts(byte[] b, int bin, List<object> acc, List<object> views, int i)
        {
            var a = (Dictionary<string, object>)acc[i];
            var v = (Dictionary<string, object>)views[Int(a["bufferView"])];
            int count = Int(a["count"]);
            int off = bin + Int(v["byteOffset"]) + (a.ContainsKey("byteOffset") ? Int(a["byteOffset"]) : 0);
            var r = new uint[count];
            Buffer.BlockCopy(b, off, r, 0, count * 4);
            return r;
        }
    }

    /// <summary>Kleiner JSON-Leser: Objekte → Dictionary, Listen → List, Zahlen → double, Texte → string.</summary>
    public static class MiniJson
    {
        public static object Parse(string s)
        {
            int i = 0;
            return Value(s, ref i);
        }

        static void Ws(string s, ref int i) { while (i < s.Length && char.IsWhiteSpace(s[i])) i++; }

        static object Value(string s, ref int i)
        {
            Ws(s, ref i);
            char c = s[i];
            if (c == '{')
            {
                var d = new Dictionary<string, object>();
                i++;
                Ws(s, ref i);
                if (s[i] == '}') { i++; return d; }
                while (true)
                {
                    Ws(s, ref i);
                    string k = Str(s, ref i);
                    Ws(s, ref i); i++; // ':'
                    d[k] = Value(s, ref i);
                    Ws(s, ref i);
                    if (s[i] == ',') { i++; continue; }
                    i++; // '}'
                    return d;
                }
            }
            if (c == '[')
            {
                var l = new List<object>();
                i++;
                Ws(s, ref i);
                if (s[i] == ']') { i++; return l; }
                while (true)
                {
                    l.Add(Value(s, ref i));
                    Ws(s, ref i);
                    if (s[i] == ',') { i++; continue; }
                    i++; // ']'
                    return l;
                }
            }
            if (c == '"') return Str(s, ref i);
            if (s.Length - i >= 4 && string.CompareOrdinal(s, i, "true", 0, 4) == 0) { i += 4; return true; }
            if (s.Length - i >= 5 && string.CompareOrdinal(s, i, "false", 0, 5) == 0) { i += 5; return false; }
            if (s.Length - i >= 4 && string.CompareOrdinal(s, i, "null", 0, 4) == 0) { i += 4; return null; }
            int st = i;
            while (i < s.Length && "+-0123456789.eE".IndexOf(s[i]) >= 0) i++;
            return double.Parse(s.Substring(st, i - st), CultureInfo.InvariantCulture);
        }

        static string Str(string s, ref int i)
        {
            var sb = new StringBuilder();
            i++; // '"'
            while (s[i] != '"')
            {
                if (s[i] == '\\')
                {
                    i++;
                    char e = s[i];
                    if (e == 'u') { sb.Append((char)Convert.ToInt32(s.Substring(i + 1, 4), 16)); i += 4; }
                    else sb.Append(e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e == 'b' ? '\b' : e == 'f' ? '\f' : e);
                }
                else sb.Append(s[i]);
                i++;
            }
            i++;
            return sb.ToString();
        }
    }
}
