using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;

namespace ColonyLab
{
    public static class Report
    {
        static readonly CultureInfo C = CultureInfo.InvariantCulture;

        public static string Time(double hours)
        {
            int totalMin = (int)Math.Round(hours * 60);
            int d = totalMin / 1440, h = totalMin / 60 % 24, m = totalMin % 60;
            return d > 0 ? $"{d}d{h:00}h{m:00}" : $"{h}h{m:00}";
        }

        /// <summary>Übersichtsbild: Scheiben, Röntgen, 3D-Ausguss, Kennzahlen und Befunde auf einem Blatt.</summary>
        public static Img Overview(Snapshot s, Metrics m, string title)
        {
            var front = Renderer.Glass(s, 0).Scaled(2);
            var left = Renderer.Glass(s, 1).Scaled(2);
            var right = Renderer.Glass(s, 3).Scaled(2);
            var back = Renderer.Glass(s, 2).Scaled(2);
            var xf = Renderer.XRay(s, 0).Scaled(2);
            var xt = Renderer.XRay(s, 2).Scaled(2);
            var xs = Renderer.XRay(s, 1).Scaled(2);
            var cast = Renderer.Cast(s, -35, 28, 520, front.H, zoomToNest: true);
            int gap = 14, top = 40, lab = 22;
            int row1W = front.W + xf.W + cast.W + gap * 4;
            int row2W = left.W + back.W + right.W + xs.W + gap * 5;
            int W = Math.Max(row1W, row2W);
            int row2Y = top + lab + front.H + gap;
            int row3Y = row2Y + lab + left.H + gap;
            int H = row3Y + lab + Math.Max(xt.H, 300) + gap;
            var img = new Img(W, H, 0x0C0D10);
            img.Text(gap, 12, title, 0xFFFFFF, 2);

            int x = gap;
            void Put(Img p, string label, int y)
            {
                img.Text(x, y, label, 0xB8C0CC, 1);
                img.Blit(p, x, y + lab - 8);
                x += p.W + gap;
            }
            Put(front, "SCHEIBE VORNE (WIE IM TERRARIUM)", top);
            Put(xf, "ROENTGEN VON VORNE (GELB=VORNE, BLAU=HINTEN)", top);
            Put(cast, "3D-AUSGUSS, HERANGEZOOMT (GELB=FLACH, BLAU=TIEF)", top);
            x = gap;
            Put(left, "SCHEIBE LINKS", row2Y);
            Put(back, "SCHEIBE HINTEN", row2Y);
            Put(right, "SCHEIBE RECHTS", row2Y);
            Put(xs, "ROENTGEN VON LINKS (LINKS IM BILD=VORNE)", row2Y);
            x = gap;
            Put(xt, "ROENTGEN VON OBEN (UNTEN=VORNE, FARBE=TIEFE)", row3Y);

            int ty = row3Y;
            foreach (var line in MetricLines(m))
            {
                img.Text(x, ty, line, 0xDDE3EA, 1);
                ty += 12;
            }
            ty += 6;
            foreach (var f in m.Flags)
            {
                img.Text(x, ty, f, Patterns.IsProblem(f) ? 0xFF7A6Bu : 0x7BE38Eu, 1);
                ty += 12;
            }
            return img;
        }

        public static IEnumerable<string> MetricLines(Metrics m)
        {
            yield return $"AMEISEN AKTIV {m.ActiveAnts}   IM NEST {m.AntsInNest:P0}   TRAGEN {m.AntsCarrying:P0}   NEST FERTIG {m.NestProgress:P0}";
            yield return $"NESTVOLUMEN {m.NestVolume:F0} MM3   TIEFE MAX {m.MaxDepth:F0} MM / MITTEL {m.MeanDepth:F0} MM";
            yield return $"LICHTE WEITE MEDIAN {m.MedianWidth:F1} MM  P90 {m.P90Width:F1} MM   WEITE RAEUME {m.WideFraction:P0}";
            yield return $"KAMMERN ERKANNT {m.ChamberCount} ({m.ChamberFraction:P0} DES VOLUMENS)";
            if (m.Colony.Count > 0)
                yield return "BRUT/ZUSTAND: " + string.Join("  ", m.Colony.Select(kv => $"{Label(kv.Key)} {kv.Value}"));
            yield return $"EINGAENGE {m.Entrances}   GANG-ENDEN {m.Tips}   MAX AESTE {m.MaxBranches}   LAENGSTER WEG {m.LongestPath:F0} MM";
            yield return $"OFFEN NACH OBEN {m.OpenArea:F1} CM2 ({m.OpenToSky:P0})   KRATER {m.CraterArea:F1} CM2   VERSCHUETTET {m.Unreachable:P0}";
            yield return $"AN SCHEIBE {m.GlassFraction:P0}   SICHTBAR CM2 V/L/H/R {m.GlassArea[0]:F1}/{m.GlassArea[1]:F1}/{m.GlassArea[2]:F1}/{m.GlassArea[3]:F1}";
            yield return $"GEGRABEN {m.Dug}  ABGELEGT {m.Dropped}  EINSTUERZE {m.Collapses}  HUEGEL {m.MoundVolume:F0} MM3  KAMMERN GEPLANT {m.ChambersPlanned}";
        }

        static string Label(string k) => k switch
        {
            "eggs" => "EIER", "larvae" => "LARVEN", "pupae" => "PUPPEN", "resting" => "RUHEN", "digging" => "GRABEN",
            "carrying" => "TRAGEN", "nurses" => "AMMEN", "homeless" => "HEIMATLOS", "trapped" => "EINGESPERRT", _ => k.ToUpperInvariant(),
        };

        static readonly string[] ColonyKeys = { "eggs", "larvae", "pupae", "resting", "digging", "carrying", "nurses", "homeless", "trapped" };

        public static readonly string[] CsvColumns =
        {
            "stunden", "ameisen_aktiv", "nest_fertig", "gegraben", "abgelegt", "einstuerze", "kammern_geplant",
            "nestvolumen_mm3", "tiefe_max_mm", "tiefe_mittel_mm", "krater_cm2", "offen_flaeche_cm2", "offen_anteil", "weite_median_mm",
            "weite_p90_mm", "weite_raeume", "eingaenge", "gang_enden", "max_aeste", "laengster_weg_mm", "windung",
            "verschuettet", "an_scheibe", "sichtbar_vorne_cm2", "sichtbar_links_cm2", "sichtbar_hinten_cm2", "sichtbar_rechts_cm2",
            "huegel_mm3", "ameisen_im_nest", "ameisen_tragen", "kammern_erkannt", "kammer_anteil",
            "eier", "larven", "puppen", "ruhend", "grabend", "tragend", "ammen", "heimatlos", "eingesperrt", "befunde",
        };

        public static string CsvRow(Metrics m)
        {
            string F(double v) => v.ToString("0.###", C);
            var cells = new List<string>
            {
                F(m.Hours), m.ActiveAnts.ToString(C), F(m.NestProgress), m.Dug.ToString(C), m.Dropped.ToString(C), m.Collapses.ToString(C), m.ChambersPlanned.ToString(C),
                F(m.NestVolume), F(m.MaxDepth), F(m.MeanDepth), F(m.CraterArea), F(m.OpenArea), F(m.OpenToSky), F(m.MedianWidth),
                F(m.P90Width), F(m.WideFraction), m.Entrances.ToString(C), m.Tips.ToString(C), m.MaxBranches.ToString(C), F(m.LongestPath), F(m.Tortuosity),
                F(m.Unreachable), F(m.GlassFraction), F(m.GlassArea[0]), F(m.GlassArea[1]), F(m.GlassArea[2]), F(m.GlassArea[3]),
                F(m.MoundVolume), F(m.AntsInNest), F(m.AntsCarrying), m.ChamberCount.ToString(C), F(m.ChamberFraction),
            };
            cells.AddRange(ColonyKeys.Select(k => m.Colony.TryGetValue(k, out long v) ? v.ToString(C) : ""));
            cells.Add("\"" + string.Join(" ", m.Flags.Select(f => f.Split(']')[0].TrimStart('['))) + "\"");
            return string.Join(",", cells);
        }

        /// <summary>Zeitleiste: Röntgen von vorne zu jedem Zeitpunkt nebeneinander.</summary>
        public static Img Timeline(List<(Snapshot s, Metrics m)> frames, int maxCols = 6)
        {
            if (frames.Count == 0) return new Img(1, 1);
            var tiles = frames.Select(f => (img: Renderer.XRay(f.s, 0), m: f.m)).ToList();
            int tw = tiles[0].img.W, th = tiles[0].img.H, gap = 8, lab = 16;
            int cols = Math.Min(maxCols, tiles.Count), rows = (tiles.Count + cols - 1) / cols;
            var img = new Img(cols * (tw + gap) + gap, rows * (th + lab + gap) + gap, 0x0C0D10);
            for (int i = 0; i < tiles.Count; i++)
            {
                int cx = gap + i % cols * (tw + gap), cy = gap + i / cols * (th + lab + gap);
                img.Text(cx, cy, $"{Time(tiles[i].m.Hours)} {tiles[i].m.NestVolume:F0}MM3", 0xDDE3EA, 1);
                img.Blit(tiles[i].img, cx, cy + lab);
            }
            return img;
        }

        public static string Markdown(string title, string command, List<(Snapshot s, Metrics m, string dir)> frames, string extra, string outDir = null)
        {
            var sb = new StringBuilder();
            sb.AppendLine($"# {title}");
            sb.AppendLine();
            sb.AppendLine($"Aufruf: `{command}`");
            sb.AppendLine();
            if (frames.Count == 0) return sb.ToString();
            var last = frames[^1];
            sb.AppendLine($"Prüfsumme Endzustand: `{last.s.Hash:X16}` (gleicher Aufruf ⇒ gleiche Summe)");
            sb.AppendLine();
            sb.AppendLine("## Befunde am Ende");
            foreach (var f in last.m.Flags) sb.AppendLine($"- {f}");
            sb.AppendLine();
            sb.AppendLine("## Verlauf");
            sb.AppendLine();
            sb.AppendLine("| Zeit | Ameisen | Nest mm³ | Tiefe max | lichte Weite (Median) | weite Räume | Kammern | Enden | Äste | offen nach oben | an Scheibe | Befunde |");
            sb.AppendLine("|---|---|---|---|---|---|---|---|---|---|---|---|");
            foreach (var (s, m, _) in frames)
                sb.AppendLine($"| {Time(m.Hours)} | {m.ActiveAnts} | {m.NestVolume:F0} | {m.MaxDepth:F0} mm | {m.MedianWidth:F1} mm | {m.WideFraction:P0} | {m.ChamberCount} | {m.Tips} | {m.MaxBranches} | {m.OpenArea:F1} cm² | {m.GlassFraction:P0} | {string.Join(" ", m.Flags.Select(f => f.Split(']')[0] + "]"))} |");
            sb.AppendLine();
            if (last.m.Colony.Count > 0)
            {
                sb.AppendLine("## Kolonie am Ende");
                sb.AppendLine();
                sb.AppendLine(string.Join(", ", last.m.Colony.Select(kv => $"{Label(kv.Key)} {kv.Value}")));
                sb.AppendLine();
            }
            sb.AppendLine("## Tiefenverteilung am Ende (Anteil Nestvolumen / Anteil Ameisen je cm)");
            sb.AppendLine();
            for (int i = 0; i < last.m.DepthBands.Length; i++)
            {
                if (last.m.DepthBands[i] < 0.005 && last.m.AntDepthBands[i] < 0.005) continue;
                sb.AppendLine($"- {i}–{i + 1} cm: Nest {last.m.DepthBands[i]:P0} {new string('#', (int)(last.m.DepthBands[i] * 40))} | Ameisen {last.m.AntDepthBands[i]:P0}");
            }
            sb.AppendLine();
            sb.AppendLine("## Bilder");
            sb.AppendLine("- `timeline.png`: Röntgen von vorne über die Zeit");
            foreach (var (_, m, dir) in frames)
                if (System.IO.Directory.Exists(System.IO.Path.Combine(outDir ?? "", dir)) || outDir == null)
                    sb.AppendLine($"- `{dir}/overview.png` ({Time(m.Hours)}), Einzelbilder im selben Ordner");
            sb.AppendLine();
            sb.Append(extra);
            return sb.ToString();
        }
    }
}
