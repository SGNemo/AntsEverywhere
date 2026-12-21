using System;
using System.Collections.Generic;
using System.Linq;
using AntSim;

namespace ColonyLab
{
    /// <summary>Kennzahlen eines Zeitpunkts. Längen in mm, Flächen in cm², Volumen in mm³ (1 Zelle = 1 mm³ bei 1-mm-Zellen).</summary>
    public sealed partial class Metrics
    {
        public double Hours;
        public int ActiveAnts;
        public float NestProgress;
        public long Dug, Dropped, Collapses, ChambersPlanned;

        public double NestVolume;        // gegrabener Raum unter der Original-Oberfläche
        public double MaxDepth;          // tiefster gegrabener Punkt unter Original-Oberfläche
        public double MeanDepth;         // volumengewichtet
        public double[] DepthBands = new double[0]; // Volumen-Anteil je 1-cm-Tiefenband
        public double CraterArea;        // Fläche, auf der die Oberfläche ≥ 3 mm eingesunken ist
        public double OpenToSky;         // Anteil des Nestvolumens mit freiem Himmel darüber (Krater/Trichter)
        public double OpenArea;          // Grundfläche, auf der das Nest nach oben offen ist (Eingänge + Trichter), cm²
        public double MedianWidth, P90Width; // lichte Weite (kleinster Durchmesser) je Nestzelle: Median / 90-%-Wert
        public double TunnelWidthP10, TunnelWidthP50, TunnelWidthP90, TunnelWidthMean, TunnelWidthSd; // nur Gänge (ohne Kammern, ohne Räume ≥ 6 mm)
        public double ChamberFraction;   // Anteil des Volumens in Kammern (waagrecht ≥ 8 mm weit, ≥ 4 mm hoch)
        public int ChamberCount;         // erkannte Kammern (zusammenhängend, ≥ 80 mm³)
        public Dictionary<string, long> Colony = new(); // Brut und Zustände aus AntStat (Eier, Larven, Ruhende, Eingeschlossene …)
        public double WideFraction;      // Anteil des Volumens mit lichter Weite ≥ 6 mm (Kammern/Höhlen)
        public int Entrances;
        public int Tips;                 // Gang-Enden
        public int BlindTips;            // davon blind: enden nicht in einer Kammer
        public int MaxBranches;          // größte Zahl paralleler Äste in gleicher Weglänge vom Eingang
        public double LongestPath;       // längster Weg vom Eingang durch das Nest
        public double Tortuosity;        // LongestPath / MaxDepth (1 = gerader Schacht)
        public double Unreachable;       // Anteil abgeschnittener Hohlräume (verschüttet)
        public double GlassFraction;     // Anteil des Nestvolumens direkt an einer Scheibe (≤ 2 mm)
        public double[] GlassArea = new double[4]; // sichtbare Gangfläche je Scheibe (vorne, links, hinten, rechts)
        public double MoundVolume;       // lose Körner über der Original-Oberfläche
        public double AntsInNest, AntsCarrying;
        public double[] AntDepthBands = new double[0];
        public List<string> Flags = new();

        public static readonly string[] Sides = { "vorne", "links", "hinten", "rechts" };
    }

    public static partial class Analyzer
    {
        public static Metrics Analyze(Snapshot s, Snapshot prev = null)
        {
            var m = new Metrics
            {
                Hours = s.Seconds / 3600.0, ActiveAnts = s.ActiveAnts, NestProgress = s.NestProgress,
                Dug = s.Counters.GetValueOrDefault("dug"), Dropped = s.Counters.GetValueOrDefault("dropped"),
                Collapses = s.Counters.GetValueOrDefault("collapses"), ChambersPlanned = s.Counters.GetValueOrDefault("chambers"),
            };
            // alle Zähler außer den allgemeinen Grab-Zählern gelten als Kolonie-Zähler (auch künftige)
            var general = new HashSet<string> { "dug", "dropped", "nestvolume", "chambers", "hatched", "collapses", "falls", "count" };
            foreach (var kv in s.Counters)
                if (!general.Contains(kv.Key)) m.Colony[kv.Key] = kv.Value;
            int SX = s.SX, SY = s.SY, SZ = s.SZ, N = SX * SY * SZ;
            double mm = s.CellMm, mm3 = mm * mm * mm, cm2 = mm * mm / 100.0;
            int maxH0 = s.H0.Max();
            int bands = Math.Max(1, (int)Math.Ceiling(maxH0 * mm / 10.0));
            var depthVol = new double[bands];

            // ---- Volumen, Tiefe, Scheiben, offener Himmel ----
            var nest = new bool[N];
            long vol = 0, glassNear = 0, open = 0, mound = 0;
            double depthSum = 0, maxDepth = 0;
            for (int z = 0; z < SZ; z++)
            for (int x = 0; x < SX; x++)
            {
                int col = x + SX * z, h0 = s.H0[col];
                bool sky = true, openCol = false;
                for (int y = SY - 1; y >= 0; y--)
                {
                    int i = s.Index(x, y, z);
                    byte c = s.Cells[i];
                    if (c != CellType.Air) { sky = false; if (y >= h0 && c == CellType.Loose) mound++; continue; }
                    if (y >= h0 - 2) continue;
                    nest[i] = true;
                    vol++;
                    double d = (h0 - y) * mm;
                    depthSum += d;
                    maxDepth = Math.Max(maxDepth, d);
                    depthVol[Math.Min(bands - 1, (int)(d / 10.0))]++;
                    if (sky) { open++; openCol = true; }
                    if (x <= 1 || z <= 1 || x >= SX - 2 || z >= SZ - 2) glassNear++;
                    if (z == 0) m.GlassArea[0] += cm2;
                    if (x == 0) m.GlassArea[1] += cm2;
                    if (z == SZ - 1) m.GlassArea[2] += cm2;
                    if (x == SX - 1) m.GlassArea[3] += cm2;
                }
                if (openCol) m.OpenArea += cm2;
            }
            m.NestVolume = vol * mm3;
            m.MaxDepth = maxDepth;
            m.MeanDepth = vol > 0 ? depthSum / vol : 0;
            m.DepthBands = depthVol.Select(v => vol > 0 ? v / vol : 0).ToArray();
            m.OpenToSky = vol > 0 ? (double)open / vol : 0;
            m.GlassFraction = vol > 0 ? (double)glassNear / vol : 0;
            m.MoundVolume = mound * mm3;
            int crater = 0;
            for (int col = 0; col < SX * SZ; col++) if (s.HeightMap[col] + 1 < s.H0[col] - 3) crater++;
            m.CraterArea = crater * cm2;

            // ---- Breite: für jede Nestzelle die kürzeste Luft-Strecke durch sie hindurch (3 Achsen + 6 Diagonalen).
            //      Das ist die lichte Weite an dieser Stelle: im Gang die Gangbreite/-höhe, in der Kammer deren Höhe.
            var widths = new List<double>((int)vol);
            long wide = 0;
            var chamberCells = new List<int>();
            var tunnelWidths = new List<double>();
            for (int z = 0; z < SZ; z++)
            for (int y = 0; y < SY; y++)
            for (int x = 0; x < SX; x++)
            {
                int i = s.Index(x, y, z);
                if (!nest[i]) continue;
                double w = double.MaxValue;
                for (int k = 0; k < RX.Length; k++)
                {
                    int run = 1 + Run(s, x, y, z, RX[k], RY[k], RZ[k], 40) + Run(s, x, y, z, -RX[k], -RY[k], -RZ[k], 40);
                    double len = run * (k < 3 ? 1.0 : 1.4142);
                    if (len < w) w = len;
                }
                w *= mm;
                widths.Add(w);
                if (w >= 6.0) wide++;
                // Kammer: flacher, breiter Raum. Höhe ≥ 4 mm, waagrecht in die engere Richtung ≥ 4 mm
                // (Scheibe zählt als Wand, also passt auch ein halbes Oval am Glas), in die weitere ≥ 8 mm.
                double hgt = (1 + Run(s, x, y, z, 0, 1, 0, 40) + Run(s, x, y, z, 0, -1, 0, 40)) * mm;
                if (hgt >= 4.0)
                {
                    double hmin = double.MaxValue, hmax = 0;
                    for (int k = 0; k < HX.Length; k++)
                    {
                        double len = (1 + Run(s, x, y, z, HX[k], 0, HZ[k], 40) + Run(s, x, y, z, -HX[k], 0, -HZ[k], 40)) * (k < 2 ? 1.0 : 1.4142) * mm;
                        hmin = Math.Min(hmin, len);
                        hmax = Math.Max(hmax, len);
                    }
                    if (hmin >= 4.0 && hmax >= 8.0) { chamberCells.Add(i); continue; }
                }
                if (w < 6.0) tunnelWidths.Add(w);
            }
            widths.Sort();
            m.MedianWidth = widths.Count > 0 ? widths[widths.Count / 2] : 0;
            m.P90Width = widths.Count > 0 ? widths[(int)(widths.Count * 0.9)] : 0;
            tunnelWidths.Sort();
            if (tunnelWidths.Count > 0)
            {
                m.TunnelWidthP10 = tunnelWidths[(int)(tunnelWidths.Count * 0.1)];
                m.TunnelWidthP50 = tunnelWidths[tunnelWidths.Count / 2];
                m.TunnelWidthP90 = tunnelWidths[(int)(tunnelWidths.Count * 0.9)];
                m.TunnelWidthMean = tunnelWidths.Average();
                double mw = m.TunnelWidthMean;
                m.TunnelWidthSd = Math.Sqrt(tunnelWidths.Average(w => (w - mw) * (w - mw)));
            }
            m.WideFraction = vol > 0 ? (double)wide / vol : 0;
            m.ChamberFraction = vol > 0 ? (double)chamberCells.Count / vol : 0;
            var chamberSet = new HashSet<int>(chamberCells);
            {
                var set = chamberSet;
                int minCells = (int)Math.Ceiling(80 / mm3);
                var comps = Components(s, chamberCells, set.Contains).Where(c => c.Count >= minCells).ToList();
                m.ChamberCount = comps.Count;
                ChamberShapes(s, comps, m);
            }

            // ---- Wege: Breitensuche vom Eingang durchs Nest, dann Schalen gleicher Weglänge ----
            Topology(s, nest, vol, m, chamberSet);

            // ---- Ameisen ----
            var antBands = new double[bands];
            int inNest = 0, carry = 0;
            foreach (var a in s.Ants)
            {
                if (a.state == AntState.Carry) carry++;
                int h0 = s.H0[a.x + SX * a.z];
                if (a.y < h0 - 1)
                {
                    inNest++;
                    antBands[Math.Min(bands - 1, (int)((h0 - a.y) * mm / 10.0))]++;
                }
            }
            int na = Math.Max(1, s.Ants.Count);
            m.AntsInNest = (double)inNest / na;
            m.AntsCarrying = (double)carry / na;
            m.AntDepthBands = antBands.Select(v => v / na).ToArray();

            Extra(s, prev, m);
            Patterns.Judge(m);
            return m;
        }

        static readonly int[] RX = { 1, 0, 0, 1, 1, 0, 1, 1, 0 }, RY = { 0, 1, 0, 1, -1, 1, 0, 0, 1 }, RZ = { 0, 0, 1, 0, 0, 1, 1, -1, -1 };

        static readonly int[] HX = { 1, 0, 1, 1 }, HZ = { 0, 1, 1, -1 };

        static int Run(Snapshot s, int x, int y, int z, int dx, int dy, int dz, int max)
        {
            int n = 0;
            while (n < max)
            {
                x += dx; y += dy; z += dz;
                if (y >= s.SY) return max;            // oben offen
                if (!s.In(x, y, z) || s.Cell(x, y, z) != CellType.Air) return n;
                n++;
            }
            return n;
        }

        static readonly int[] DX = { 1, -1, 0, 0, 0, 0 }, DY = { 0, 0, 1, -1, 0, 0 }, DZ = { 0, 0, 0, 0, 1, -1 };

        static void Topology(Snapshot s, bool[] nest, long vol, Metrics m, HashSet<int> chamberSet)
        {
            int SX = s.SX, SY = s.SY, SZ = s.SZ, N = SX * SY * SZ;
            var geo = new int[N];
            Array.Fill(geo, -1);
            var q = new Queue<int>();
            // Startzellen: Nestzellen mit Kontakt zu Luft außerhalb des Nests (Eingang/Oberfläche)
            var seeds = new List<int>();
            for (int z = 0; z < SZ; z++)
            for (int y = 0; y < SY; y++)
            for (int x = 0; x < SX; x++)
            {
                int i = s.Index(x, y, z);
                if (!nest[i]) continue;
                for (int k = 0; k < 6; k++)
                {
                    int nx = x + DX[k], ny = y + DY[k], nz = z + DZ[k];
                    if (!s.In(nx, ny, nz)) continue;
                    int j = s.Index(nx, ny, nz);
                    if (!nest[j] && s.Cells[j] == CellType.Air) { seeds.Add(i); break; }
                }
            }
            foreach (var i in seeds) { geo[i] = 0; q.Enqueue(i); }
            m.Entrances = CountComponents(s, seeds, 2);
            int maxGeo = 0;
            long reached = 0;
            while (q.Count > 0)
            {
                int i = q.Dequeue();
                reached++;
                int x = i % SX, y = i / SX % SY, z = i / (SX * SY);
                for (int k = 0; k < 6; k++)
                {
                    int nx = x + DX[k], ny = y + DY[k], nz = z + DZ[k];
                    if (!s.In(nx, ny, nz)) continue;
                    int j = s.Index(nx, ny, nz);
                    if (!nest[j] || geo[j] >= 0) continue;
                    geo[j] = geo[i] + 1;
                    if (geo[j] > maxGeo) maxGeo = geo[j];
                    q.Enqueue(j);
                }
            }
            m.LongestPath = maxGeo * s.CellMm;
            m.Tortuosity = m.MaxDepth > 0 ? m.LongestPath / m.MaxDepth : 0;
            m.Unreachable = vol > 0 ? 1.0 - (double)reached / vol : 0;

            // Schalen von je 5 mm Weglänge: Zahl getrennter Stücke = parallele Äste; Stück ohne Fortsetzung = Gang-Ende
            int shellW = Math.Max(1, (int)Math.Round(5 / s.CellMm));
            int shells = maxGeo / shellW + 1;
            var shellCells = new List<int>[shells];
            for (int k = 0; k < shells; k++) shellCells[k] = new List<int>();
            for (int i = 0; i < N; i++) if (geo[i] >= 0) shellCells[geo[i] / shellW].Add(i);
            var label = new int[N];
            int tips = 0, blind = 0, maxBranches = 0;
            for (int k = 0; k < shells; k++)
            {
                var comps = Components(s, shellCells[k], c => geo[c] >= 0 && geo[c] / shellW == k);
                // nur Stücke mit etwas Substanz zählen (≥ 3 Zellen), sonst zählt Rauschen
                var real = comps.Where(c => c.Count >= 3).ToList();
                maxBranches = Math.Max(maxBranches, real.Count);
                foreach (var comp in real)
                {
                    bool continues = false;
                    foreach (int i in comp)
                    {
                        int x = i % SX, y = i / SX % SY, z = i / (SX * SY);
                        for (int d = 0; d < 6 && !continues; d++)
                        {
                            int nx = x + DX[d], ny = y + DY[d], nz = z + DZ[d];
                            if (!s.In(nx, ny, nz)) continue;
                            int j = s.Index(nx, ny, nz);
                            if (geo[j] >= 0 && geo[j] / shellW == k + 1) continues = true;
                        }
                        if (continues) break;
                    }
                    if (!continues && k > 0)
                    {
                        tips++;
                        if (!comp.Any(chamberSet.Contains)) blind++; // endet nicht in einer Kammer
                    }
                }
            }
            m.Tips = tips;
            m.BlindTips = blind;
            m.MaxBranches = maxBranches;
        }

        static List<List<int>> Components(Snapshot s, List<int> cells, Func<int, bool> member)
        {
            var seen = new HashSet<int>();
            var result = new List<List<int>>();
            int SX = s.SX, SY = s.SY;
            foreach (int start in cells)
            {
                if (!seen.Add(start)) continue;
                var comp = new List<int> { start };
                var st = new Stack<int>();
                st.Push(start);
                while (st.Count > 0)
                {
                    int i = st.Pop();
                    int x = i % SX, y = i / SX % SY, z = i / (SX * SY);
                    for (int dz = -1; dz <= 1; dz++)
                    for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                    {
                        int nx = x + dx, ny = y + dy, nz = z + dz;
                        if (!s.In(nx, ny, nz)) continue;
                        int j = s.Index(nx, ny, nz);
                        if (!member(j) || !seen.Add(j)) continue;
                        comp.Add(j);
                        st.Push(j);
                    }
                }
                result.Add(comp);
            }
            return result;
        }

        static int CountComponents(Snapshot s, List<int> cells, int minSize)
        {
            var set = new HashSet<int>(cells);
            return Components(s, cells, set.Contains).Count(c => c.Count >= minSize);
        }
    }
}
