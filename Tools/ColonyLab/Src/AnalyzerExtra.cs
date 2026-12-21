using System;
using System.Collections.Generic;
using System.Linq;
using AntSim;

namespace ColonyLab
{
    /// <summary>Eine erkannte Kammer: Maße in mm, Volumen in mm³.</summary>
    public struct ChamberShape
    {
        public double Volume, Width, Height, Depth, BelowSurface;
        public bool AtGlass;
    }

    public sealed partial class Metrics
    {
        // ---- Lage zur Scheibe ----
        public double OffGlass;              // Anteil des Nests > 5 mm von jeder Seitenscheibe (von außen unsichtbar)
        public double[] GlassDistBands = new double[4]; // Anteil Volumen 0–2 / 2–5 / 5–15 / > 15 mm von der nächsten Scheibe
        // ---- Kammer-Vielfalt ----
        public List<ChamberShape> Chambers = new();
        public double ChamberVolMin, ChamberVolMedian, ChamberVolMax, ChamberVolCV; // CV = Streuung/Mittel
        public double ChamberAspectCV;       // Streuung der Form (Breite/Höhe)
        public double ChamberDepthSpread;    // Standardabweichung der Kammertiefen (mm)
        public double ChambersAtGlass;       // Anteil Kammern an einer Scheibe
        public double ChamberHeightSpread, ChamberThickSpread; // Standardabweichung Höhe / Dicke (mm)
        // ---- Grabstellen (seit dem letzten Zeitpunkt) ----
        public double NewDug;                // neu gegrabenes Volumen (mm³)
        public int DigSites;                 // aktive Grabstellen jetzt: Haufen von frischem Grabduft ≥ 2 (> 6 mm auseinander)
        public double LargestSiteShare;      // Anteil der größten Grabstelle am gesamten frischen Grabduft
        public double DigSpread;             // mittlerer Abstand neuer Grabungen von ihrem Schwerpunkt (mm)
        // ---- Brut ----
        public int[] BroodStages = new int[4]; // [1] Eier, [2] Larven, [3] Puppen
        public int BroodPiles;               // getrennte Brut-Haufen (Abstand > 8 mm)
        public double BroodDepth;            // mittlere Tiefe der Brut unter der Oberfläche (mm)
        public double BroodSpread;           // mittlerer Abstand der Brut vom Brut-Schwerpunkt (mm)
        public double BroodX = double.NaN, BroodY, BroodZ; // Schwerpunkt (Zellen), für Wanderung
        public double BroodMoved = double.NaN; // Verschiebung des Brut-Schwerpunkts seit dem letzten Zeitpunkt (mm)
        // ---- Kasten / Alter / Größe / Zustände (aus den Ameisen selbst gezählt) ----
        public Dictionary<string, int> AgeGroups = new();   // Jungtier, Amme, Innendienst, Aussendienst, Koenigin
        public Dictionary<string, int> SizeGroups = new();  // klein < 0,85, mittel, gross > 1,15
        public Dictionary<string, int> States = new();      // nach AntState-Namen
    }

    public static partial class Analyzer
    {
        static void ChamberShapes(Snapshot s, List<List<int>> comps, Metrics m)
        {
            int SX = s.SX, SY = s.SY;
            double mm = s.CellMm;
            foreach (var comp in comps)
            {
                int x0 = int.MaxValue, y0 = int.MaxValue, z0 = int.MaxValue, x1 = -1, y1 = -1, z1 = -1;
                double depth = 0;
                bool glass = false;
                foreach (int i in comp)
                {
                    int x = i % SX, y = i / SX % SY, z = i / (SX * SY);
                    x0 = Math.Min(x0, x); x1 = Math.Max(x1, x); y0 = Math.Min(y0, y); y1 = Math.Max(y1, y); z0 = Math.Min(z0, z); z1 = Math.Max(z1, z);
                    depth += s.H0[x + SX * z] - y;
                    if (x == 0 || z == 0 || x == SX - 1 || z == s.SZ - 1) glass = true;
                }
                m.Chambers.Add(new ChamberShape
                {
                    Volume = comp.Count * mm * mm * mm,
                    Width = Math.Max(x1 - x0 + 1, z1 - z0 + 1) * mm,
                    Depth = Math.Min(x1 - x0 + 1, z1 - z0 + 1) * mm,
                    Height = (y1 - y0 + 1) * mm,
                    BelowSurface = depth / comp.Count * mm,
                    AtGlass = glass,
                });
            }
            if (m.Chambers.Count == 0) return;
            var vols = m.Chambers.Select(c => c.Volume).OrderBy(v => v).ToList();
            m.ChamberVolMin = vols[0];
            m.ChamberVolMax = vols[^1];
            m.ChamberVolMedian = vols[vols.Count / 2];
            m.ChamberVolCV = CV(vols);
            m.ChamberAspectCV = CV(m.Chambers.Select(c => c.Width / Math.Max(0.5, c.Height)).ToList());
            m.ChamberDepthSpread = Std(m.Chambers.Select(c => c.BelowSurface).ToList());
            m.ChambersAtGlass = m.Chambers.Count(c => c.AtGlass) / (double)m.Chambers.Count;
            m.ChamberHeightSpread = Std(m.Chambers.Select(c => c.Height).ToList());
            m.ChamberThickSpread = Std(m.Chambers.Select(c => c.Depth).ToList());
        }

        static double Std(List<double> v)
        {
            if (v.Count < 2) return 0;
            double mean = v.Average();
            return Math.Sqrt(v.Sum(x => (x - mean) * (x - mean)) / v.Count);
        }

        static double CV(List<double> v)
        {
            if (v.Count < 2) return 0;
            double mean = v.Average();
            return mean > 0 ? Std(v) / mean : 0;
        }

        // Frischer Grabduft: ≥ 2 heißt, hier wurde in den letzten Minuten mehrfach gegraben (1 je Korn, Halbwertszeit 15 min).
        // Stellen, die weniger als 6 mm auseinander liegen, zählen als eine Grabstelle.
        const float DigThr = 2f;
        const double DigTol = 6;

        static void Extra(Snapshot s, Snapshot prev, Metrics m)
        {
            int SX = s.SX, SY = s.SY, SZ = s.SZ;
            double mm = s.CellMm, mm3 = mm * mm * mm;

            // ---- Abstand zur nächsten Seitenscheibe ----
            long vol = 0, off = 0;
            var bands = new long[4];
            var newCells = new List<int>();
            for (int z = 0; z < SZ; z++)
            for (int y = 0; y < SY; y++)
            for (int x = 0; x < SX; x++)
            {
                if (!s.Nest(x, y, z)) continue;
                vol++;
                double d = Math.Min(Math.Min(x, SX - 1 - x), Math.Min(z, SZ - 1 - z)) * mm;
                if (d > 5) off++;
                bands[d <= 2 ? 0 : d <= 5 ? 1 : d <= 15 ? 2 : 3]++;
                if (prev != null && prev.SX == SX && prev.SY == SY && prev.SZ == SZ && !prev.Nest(x, y, z)) newCells.Add(s.Index(x, y, z));
            }
            m.OffGlass = vol > 0 ? (double)off / vol : 0;
            for (int k = 0; k < 4; k++) m.GlassDistBands[k] = vol > 0 ? (double)bands[k] / vol : 0;

            // ---- Grabstellen seit dem letzten Zeitpunkt ----
            m.NewDug = newCells.Count * mm3;
            if (newCells.Count > 0)
            {
                double cx = 0, cy = 0, cz = 0;
                foreach (int i in newCells) { cx += i % SX; cy += i / SX % SY; cz += i / (SX * SY); }
                cx /= newCells.Count; cy /= newCells.Count; cz /= newCells.Count;
                double r = 0;
                foreach (int i in newCells)
                {
                    double dx = i % SX - cx, dy = i / SX % SY - cy, dz = i / (SX * SY) - cz;
                    r += Math.Sqrt(dx * dx + dy * dy + dz * dz);
                }
                m.DigSpread = r / newCells.Count * mm;
            }

            // ---- aktive Grabstellen: frischer Grabduft (Halbwertszeit ~15 min) zu Haufen zusammengefasst ----
            if (s.DigPher != null)
            {
                var pts = new List<(int x, int y, int z)>();
                var w = new List<double>();
                for (int i = 0; i < s.DigPher.Length; i++)
                {
                    if (s.DigPher[i] < DigThr) continue;
                    pts.Add((i % SX, i / SX % SY, i / (SX * SY)));
                    w.Add(s.DigPher[i]);
                }
                if (pts.Count > 0 && pts.Count < 20000)
                {
                    var label = PileLabels(pts, DigTol / mm);
                    var mass = new Dictionary<int, double>();
                    for (int i = 0; i < pts.Count; i++) mass[label[i]] = mass.GetValueOrDefault(label[i]) + w[i];
                    double total = w.Sum();
                    var real = mass.Where(kv => kv.Value >= 0.05 * total || kv.Value >= 3).ToList();
                    m.DigSites = real.Count;
                    m.LargestSiteShare = mass.Values.Max() / total;
                }
            }

            // ---- Brut ----
            if (s.Brood.Count > 0)
            {
                foreach (var b in s.Brood) if (b.stage < 4) m.BroodStages[b.stage]++;
                double bx = s.Brood.Average(b => b.x), by = s.Brood.Average(b => b.y), bz = s.Brood.Average(b => b.z);
                m.BroodX = bx; m.BroodY = by; m.BroodZ = bz;
                m.BroodDepth = s.Brood.Average(b => s.H0[b.x + SX * b.z] - b.y) * mm;
                m.BroodSpread = s.Brood.Average(b => Math.Sqrt((b.x - bx) * (b.x - bx) + (b.y - by) * (b.y - by) + (b.z - bz) * (b.z - bz))) * mm;
                m.BroodPiles = Piles(s.Brood.Select(b => (b.x, b.y, b.z)).ToList(), 8 / mm);
                if (prev != null && prev.Brood.Count > 0)
                {
                    double px = prev.Brood.Average(b => b.x), py = prev.Brood.Average(b => b.y), pz = prev.Brood.Average(b => b.z);
                    m.BroodMoved = Math.Sqrt((bx - px) * (bx - px) + (by - py) * (by - py) + (bz - pz) * (bz - pz)) * mm;
                }
            }

            // ---- Alter, Größe, Zustände ----
            foreach (var a in s.Ants)
            {
                string age = a.state == AntState.Queen ? "koenigin"
                    : a.age < s.CallowAge ? "jungtier" : a.age < s.NurseAge ? "amme" : a.age < s.ForagerAge ? "innendienst" : "aussendienst";
                m.AgeGroups[age] = m.AgeGroups.GetValueOrDefault(age) + 1;
                if (a.state != AntState.Queen)
                {
                    string size = a.size < 0.85f ? "klein" : a.size > 1.15f ? "gross" : "mittel";
                    m.SizeGroups[size] = m.SizeGroups.GetValueOrDefault(size) + 1;
                }
                string st = s.StateNames.TryGetValue(a.state, out var n) ? n.ToLowerInvariant() : $"zustand{a.state}";
                m.States[st] = m.States.GetValueOrDefault(st) + 1;
            }
        }

        /// <summary>Punkte zu Haufen zusammenfassen: alles, was näher als dist (Zellen) beieinander liegt, ist ein Haufen.</summary>
        static int Piles(List<(int x, int y, int z)> pts, double dist) => PileLabels(pts, dist).Distinct().Count();

        static int[] PileLabels(List<(int x, int y, int z)> pts, double dist)
        {
            int n = pts.Count;
            var parent = Enumerable.Range(0, n).ToArray();
            int Find(int a) { while (parent[a] != a) a = parent[a] = parent[parent[a]]; return a; }
            double d2 = dist * dist;
            for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
            {
                double dx = pts[i].x - pts[j].x, dy = pts[i].y - pts[j].y, dz = pts[i].z - pts[j].z;
                if (dx * dx + dy * dy + dz * dz <= d2) parent[Find(i)] = Find(j);
            }
            return Enumerable.Range(0, n).Select(Find).ToArray();
        }
    }
}
