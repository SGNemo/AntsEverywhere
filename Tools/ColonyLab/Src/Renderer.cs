using System;
using System.Threading.Tasks;
using AntSim;

namespace ColonyLab
{
    /// <summary>Zeichnet Ansichten einer Momentaufnahme. Bild-Oben = oben im Terrarium.</summary>
    public static class Renderer
    {
        const uint Sand = 0xA9825A, SandLoose = 0xCDA77C, Room = 0x1E232B, Tunnel = 0x3B2A1E, AntCol = 0xE5352B, AntCarry = 0xFFB020;

        /// <summary>Farbe je Ameisen-Zustand: rot = sucht/gräbt, orange = trägt Korn, blau = ruht, weiß = Königin.
        /// Zustände 3 (Ruhe) und 4 (Königin) als Zahlen, damit es auch vor deren Einführung kompiliert.</summary>
        public static uint AntColor(byte state) => state switch
        {
            AntState.Carry => AntCarry,
            3 => 0x4FA3FF,
            4 => 0xFFFFFF,
            _ => AntCol,
        };

        static float Grain(int a, int b, int c)
        {
            uint h = (uint)(a * 73856093 ^ b * 19349663 ^ c * 83492791);
            h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
            return 0.9f + (h & 255) / 255f * 0.2f;
        }

        /// <summary>
        /// Blick von außen durch eine Scheibe, wie im echten Terrarium. side: 0 vorne (−Z), 1 links (−X), 2 hinten (+Z), 3 rechts (+X).
        /// Erde direkt am Glas = Sandfarbe, Gang am Glas = dunkel (je dunkler, desto tiefer reicht der Hohlraum nach hinten).
        /// </summary>
        public static Img Glass(Snapshot s, int side)
        {
            int U = side % 2 == 0 ? s.SX : s.SZ, D = side % 2 == 0 ? s.SZ : s.SX;
            var img = new Img(U, s.SY, Room);
            Parallel.For(0, s.SY, row =>
            {
                int y = s.SY - 1 - row;
                for (int u = 0; u < U; u++)
                {
                    uint col = Room;
                    for (int k = 0; k < Math.Min(D, 60); k++)
                    {
                        var (x, z) = Map(s, side, u, k);
                        byte c = s.Cell(x, y, z);
                        if (c == CellType.Air) continue;
                        uint baseCol = c == CellType.Loose ? SandLoose : Sand;
                        baseCol = Img.Mul(baseCol, Grain(x, y, z));
                        if (k == 0) col = baseCol;
                        else
                        {
                            bool below = y < s.H0[x + s.SX * z];
                            col = below ? Img.Lerp(Img.Mul(Sand, 0.45f), Tunnel, Math.Min(1f, k / 8f))
                                        : Img.Lerp(Img.Mul(baseCol, 0.8f), Room, Math.Min(1f, k / 40f)); // Hügel hinter dem Glas
                        }
                        break;
                    }
                    img.Set(u, row, col);
                }
            });
            foreach (var b in s.Brood)
            {
                int k = side switch { 0 => b.z, 1 => b.x, 2 => s.SZ - 1 - b.z, _ => s.SX - 1 - b.x };
                if (k > 2) continue;
                int u = side switch { 0 => b.x, 1 => s.SZ - 1 - b.z, 2 => s.SX - 1 - b.x, _ => b.z };
                img.Set(u, s.SY - 1 - b.y, BroodColor(b.stage));
            }
            foreach (var a in s.Ants)
            {
                int k = side switch { 0 => a.z, 1 => a.x, 2 => s.SZ - 1 - a.z, _ => s.SX - 1 - a.x };
                if (k > 2) continue;
                int u = side switch { 0 => a.x, 1 => s.SZ - 1 - a.z, 2 => s.SX - 1 - a.x, _ => a.z };
                Dot(img, u, s.SY - 1 - a.y, AntColor(a.state));
                if (a.state == 4) { Dot(img, u - 1, s.SY - a.y, 0xFFFFFF); Dot(img, u + 1, s.SY - 2 - a.y, 0xFFFFFF); }
            }
            return img;
        }

        public static uint BroodColor(byte stage) => stage switch { 1 => 0xFFFFFF, 2 => 0xF3E2B0, _ => 0xC9A46A };

        /// <summary>Brut als kleine Punkte einzeichnen (alle, egal wie tief): axis wie XRay.</summary>
        public static void DrawBrood(Img img, Snapshot s, int axis, int scale)
        {
            foreach (var b in s.Brood)
            {
                int u = axis == 1 ? b.z : b.x;
                int v = axis == 2 ? s.SZ - 1 - b.z : s.SY - 1 - b.y;
                img.Fill(u * scale, v * scale, scale, scale, BroodColor(b.stage));
            }
        }

        static (int x, int z) Map(Snapshot s, int side, int u, int k) => side switch
        {
            0 => (u, k),                               // vorne: links→rechts = +x
            1 => (k, s.SZ - 1 - u),                    // links: Blick nach +x, links im Bild = hinten
            2 => (s.SX - 1 - u, s.SZ - 1 - k),         // hinten
            _ => (s.SX - 1 - k, u),                    // rechts
        };

        static void Dot(Img img, int x, int y, uint c)
        {
            img.Set(x, y, c); img.Set(x + 1, y, c); img.Set(x, y - 1, c); img.Set(x + 1, y - 1, c);
        }

        /// <summary>Farbe nach Lage: vorne/flach = warm, hinten/tief = kühl.</summary>
        public static uint Ramp(float t)
        {
            t = Math.Clamp(t, 0f, 1f);
            uint[] stops = { 0xFFE08A, 0xF2994A, 0xD1495B, 0x8E3B9E, 0x3D4FB8 };
            float f = t * (stops.Length - 1);
            int i = Math.Min(stops.Length - 2, (int)f);
            return Img.Lerp(stops[i], stops[i + 1], f - i);
        }

        /// <summary>
        /// Röntgenblick: alle gegrabenen Hohlräume übereinander projiziert. axis 0 = von vorne (Farbe = Abstand von der
        /// vorderen Scheibe), 1 = von der Seite (Farbe = Abstand von links), 2 = von oben (Farbe = Tiefe unter der Oberfläche).
        /// Helligkeit = wie viel Hohlraum hintereinander liegt.
        /// </summary>
        public static Img XRay(Snapshot s, int axis)
        {
            int W = axis == 1 ? s.SZ : s.SX, H = axis == 2 ? s.SZ : s.SY, D = axis == 0 ? s.SZ : axis == 1 ? s.SX : s.SY;
            var img = new Img(W, H, 0x101114);
            int maxDepth = 1;
            foreach (int h in s.H0) maxDepth = Math.Max(maxDepth, h);
            Parallel.For(0, H, row =>
            {
                for (int u = 0; u < W; u++)
                {
                    int count = 0, first = -1;
                    bool soil = false;
                    for (int k = 0; k < D; k++)
                    {
                        int x, y, z;
                        if (axis == 0) { x = u; y = s.SY - 1 - row; z = k; }
                        else if (axis == 1) { x = k; y = s.SY - 1 - row; z = u; }
                        else { x = u; z = s.SZ - 1 - row; y = s.SY - 1 - k; }
                        if (s.Cell(x, y, z) != CellType.Air) soil = true;
                        if (!s.Nest(x, y, z)) continue;
                        if (first < 0) first = axis == 2 ? s.H0[x + s.SX * z] - y : k;
                        count++;
                    }
                    uint col = soil ? 0x3A3026u : 0x101114u;
                    if (count > 0)
                    {
                        float t = axis == 2 ? first / (float)maxDepth : first / (float)D;
                        float bright = 0.55f + 0.45f * Math.Min(1f, count / 6f);
                        col = Img.Mul(Ramp(t), bright);
                    }
                    img.Set(u, row, col);
                }
            });
            return img;
        }

        /// <summary>
        /// 3D-Ansicht als „Ausguss“: der gegrabene Hohlraum, wie wenn man das Nest mit Gips ausgießt und die Erde
        /// wegnimmt. Farbe = Tiefe unter der Oberfläche (gelb flach → blau tief). Dazu der Glaskasten als Rahmen.
        /// azimuth 0 = von vorne, positiv = Kamera wandert nach rechts; elevation = Blick von oben (Grad).
        /// </summary>
        public static Img Cast(Snapshot s, float azimuthDeg, float elevationDeg, int width = 640, int height = 520, bool withAnts = true, bool zoomToNest = false)
        {
            double az = azimuthDeg * Math.PI / 180, el = elevationDeg * Math.PI / 180;
            // Blickrichtung (zur Szene hin)
            var dir = new V(-Math.Sin(az) * Math.Cos(el), -Math.Sin(el), Math.Cos(az) * Math.Cos(el));
            var right = new V(Math.Cos(az), 0, Math.Sin(az));
            var up = Cross(right, dir) * -1;
            var center = new V(s.SX / 2.0, s.SY * 0.45, s.SZ / 2.0);
            var box = new System.Collections.Generic.List<V>(Corners(s));
            if (zoomToNest && NestBounds(s, out var lo, out var hi))
            {
                lo = new V(Math.Max(0, lo.X - 8), Math.Max(0, lo.Y - 8), Math.Max(0, lo.Z - 8));
                hi = new V(Math.Min(s.SX, hi.X + 8), Math.Min(s.SY, hi.Y + 12), Math.Min(s.SZ, hi.Z + 8));
                center = (lo + hi) * 0.5;
                box.Clear();
                foreach (double x in new[] { lo.X, hi.X }) foreach (double y in new[] { lo.Y, hi.Y }) foreach (double z in new[] { lo.Z, hi.Z }) box.Add(new V(x, y, z));
            }
            // Maßstab so, dass der Kasten passt
            double ext = 0;
            foreach (var c in box)
            {
                var d = c - center;
                ext = Math.Max(ext, Math.Max(Math.Abs(Dot(d, right)) / (width * 0.5), Math.Abs(Dot(d, up)) / (height * 0.5)));
            }
            double scale = ext * 1.06;
            int maxH0 = 1;
            foreach (int h in s.H0) maxH0 = Math.Max(maxH0, h);
            var light = Norm(new V(-0.4, 0.8, -0.45));
            var img = new Img(width, height, 0x15171C);
            var zbuf = new double[width * height];
            Parallel.For(0, height, py =>
            {
                for (int px = 0; px < width; px++)
                {
                    zbuf[py * width + px] = double.MaxValue;
                    var o = center + right * ((px - width * 0.5 + 0.5) * scale) - up * ((py - height * 0.5 + 0.5) * scale) - dir * 1000;
                    if (!March(s, o, dir, out int hx, out int hy, out int hz, out int face, out double tHit)) continue;
                    var n = face switch { 0 => new V(-Math.Sign(dir.X), 0, 0), 1 => new V(0, -Math.Sign(dir.Y), 0), _ => new V(0, 0, -Math.Sign(dir.Z)) };
                    double lam = 0.35 + 0.65 * Math.Max(0, Dot(n, light));
                    float depth = (s.H0[hx + s.SX * hz] - hy) / (float)maxH0;
                    img.Set(px, py, Img.Mul(Ramp(depth * 1.3f), (float)lam));
                    zbuf[py * width + px] = tHit;
                }
            });
            // Glaskasten und Erdoberfläche als Linien
            V P(double x, double y, double z) => new V(x, y, z);
            (int, int) Proj(V w) { var d = w - center; return ((int)(width * 0.5 + Dot(d, right) / scale), (int)(height * 0.5 - Dot(d, up) / scale)); }
            void L(V a, V b, uint c) { var (x0, y0) = Proj(a); var (x1, y1) = Proj(b); img.Line(x0, y0, x1, y1, c); }
            double X = s.SX, Y = s.SY, Z = s.SZ, Hs = s.H0[s.SX / 2 + s.SX * (s.SZ / 2)];
            uint frame = 0x7A8494, surf = 0x6B5A3C;
            foreach (double y in new[] { 0.0, Y }) { L(P(0, y, 0), P(X, y, 0), frame); L(P(X, y, 0), P(X, y, Z), frame); L(P(X, y, Z), P(0, y, Z), frame); L(P(0, y, Z), P(0, y, 0), frame); }
            L(P(0, 0, 0), P(0, Y, 0), frame); L(P(X, 0, 0), P(X, Y, 0), frame); L(P(X, 0, Z), P(X, Y, Z), frame); L(P(0, 0, Z), P(0, Y, Z), frame);
            L(P(0, Hs, 0), P(X, Hs, 0), surf); L(P(X, Hs, 0), P(X, Hs, Z), surf); L(P(X, Hs, Z), P(0, Hs, Z), surf); L(P(0, Hs, Z), P(0, Hs, 0), surf);
            // „VORNE“ an die vordere Scheibe schreiben
            var (fx, fy) = Proj(P(X / 2, -6, 0));
            img.Text(fx - Img.TextWidth("VORNE", 1) / 2, fy, "VORNE", frame, 1);
            if (withAnts)
                foreach (var a in s.Ants)
                {
                    var w = P(a.x + 0.5, a.y + 0.5, a.z + 0.5);
                    var (ax, ay) = Proj(w);
                    if ((uint)ax >= (uint)width || (uint)ay >= (uint)height) continue;
                    double t = Dot(w - (center - dir * 1000), dir);
                    if (t > zbuf[ay * width + ax] + 2) continue; // verdeckt
                    img.Set(ax, ay, AntColor(a.state));
                    if (a.state == 4) { img.Set(ax + 1, ay, 0xFFFFFF); img.Set(ax, ay + 1, 0xFFFFFF); img.Set(ax + 1, ay + 1, 0xFFFFFF); }
                }
            return img;
        }

        static bool March(Snapshot s, V o, V d, out int hx, out int hy, out int hz, out int face, out double tHit)
        {
            hx = hy = hz = face = 0; tHit = 0;
            // Schnitt mit dem Kasten
            double t0 = 0, t1 = double.MaxValue;
            double[] oo = { o.X, o.Y, o.Z }, dd = { d.X, d.Y, d.Z }, mx = { s.SX, s.SY, s.SZ };
            int entryFace = 0;
            for (int a = 0; a < 3; a++)
            {
                if (Math.Abs(dd[a]) < 1e-12) { if (oo[a] < 0 || oo[a] > mx[a]) return false; continue; }
                double ta = (0 - oo[a]) / dd[a], tb = (mx[a] - oo[a]) / dd[a];
                if (ta > tb) (ta, tb) = (tb, ta);
                if (ta > t0) { t0 = ta; entryFace = a; }
                t1 = Math.Min(t1, tb);
            }
            if (t0 > t1) return false;
            double px = o.X + d.X * (t0 + 1e-6), py = o.Y + d.Y * (t0 + 1e-6), pz = o.Z + d.Z * (t0 + 1e-6);
            int x = Math.Clamp((int)Math.Floor(px), 0, s.SX - 1), y = Math.Clamp((int)Math.Floor(py), 0, s.SY - 1), z = Math.Clamp((int)Math.Floor(pz), 0, s.SZ - 1);
            int sx = Math.Sign(d.X), sy = Math.Sign(d.Y), sz = Math.Sign(d.Z);
            double tdx = sx != 0 ? Math.Abs(1 / d.X) : double.MaxValue, tdy = sy != 0 ? Math.Abs(1 / d.Y) : double.MaxValue, tdz = sz != 0 ? Math.Abs(1 / d.Z) : double.MaxValue;
            double tmx = sx != 0 ? t0 + ((sx > 0 ? x + 1 - px : px - x) * tdx) : double.MaxValue;
            double tmy = sy != 0 ? t0 + ((sy > 0 ? y + 1 - py : py - y) * tdy) : double.MaxValue;
            double tmz = sz != 0 ? t0 + ((sz > 0 ? z + 1 - pz : pz - z) * tdz) : double.MaxValue;
            face = entryFace;
            double t = t0;
            while (true)
            {
                if (s.Nest(x, y, z)) { hx = x; hy = y; hz = z; tHit = t; return true; }
                if (tmx < tmy && tmx < tmz) { x += sx; t = tmx; tmx += tdx; face = 0; if (x < 0 || x >= s.SX) return false; }
                else if (tmy < tmz) { y += sy; t = tmy; tmy += tdy; face = 1; if (y < 0 || y >= s.SY) return false; }
                else { z += sz; t = tmz; tmz += tdz; face = 2; if (z < 0 || z >= s.SZ) return false; }
            }
        }

        static bool NestBounds(Snapshot s, out V lo, out V hi)
        {
            int x0 = int.MaxValue, y0 = int.MaxValue, z0 = int.MaxValue, x1 = -1, y1 = -1, z1 = -1;
            for (int z = 0; z < s.SZ; z++)
            for (int y = 0; y < s.SY; y++)
            for (int x = 0; x < s.SX; x++)
            {
                if (!s.Nest(x, y, z)) continue;
                x0 = Math.Min(x0, x); y0 = Math.Min(y0, y); z0 = Math.Min(z0, z);
                x1 = Math.Max(x1, x); y1 = Math.Max(y1, y); z1 = Math.Max(z1, z);
            }
            lo = new V(x0, y0, z0); hi = new V(x1 + 1, y1 + 1, z1 + 1);
            return x1 >= 0;
        }

        static System.Collections.Generic.IEnumerable<V> Corners(Snapshot s)
        {
            foreach (int x in new[] { 0, s.SX })
            foreach (int y in new[] { 0, s.SY })
            foreach (int z in new[] { 0, s.SZ })
                yield return new V(x, y, z);
        }

        readonly struct V
        {
            public readonly double X, Y, Z;
            public V(double x, double y, double z) { X = x; Y = y; Z = z; }
            public static V operator +(V a, V b) => new V(a.X + b.X, a.Y + b.Y, a.Z + b.Z);
            public static V operator -(V a, V b) => new V(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
            public static V operator *(V a, double f) => new V(a.X * f, a.Y * f, a.Z * f);
        }
        static double Dot(V a, V b) => a.X * b.X + a.Y * b.Y + a.Z * b.Z;
        static V Cross(V a, V b) => new V(a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X);
        static V Norm(V a) { double l = Math.Sqrt(Dot(a, a)); return a * (1 / l); }
    }
}
