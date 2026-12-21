using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text;

namespace ColonyLab
{
    public sealed partial class Metrics
    {
        /// <summary>Kennzahlen aus SimCore (leer bei --engine cs).</summary>
        public List<(string k, double v)> Extra = new();
    }

    /// <summary>
    /// Kennzahlen aus SimCore (ColonyMetrics über antsim_metrics): Vorräte, Duftspuren, Aufgaben, Brut, Kolonie-Uhr.
    /// Zeilen für die Übersicht, CSV-Spalten, Verlaufstabelle, Umgebungsbild von oben und Verlaufsdiagramm.
    /// Neue Kennzahlen kommen ohne Änderung hier an (CSV und Tabelle nehmen alle Namen); nur die Diagramme wählen aus.
    /// </summary>
    static class ColonyView
    {
        static readonly CultureInfo C = CultureInfo.InvariantCulture;

        public static List<(string k, double v)> Parse(string text)
        {
            var l = new List<(string, double)>();
            foreach (var line in text.Split('\n'))
            {
                int eq = line.IndexOf('=');
                if (eq <= 0) continue;
                if (double.TryParse(line.AsSpan(eq + 1), NumberStyles.Float, C, out double v)) l.Add((line[..eq], v));
            }
            return l;
        }

        public static double Get(List<(string k, double v)> e, string key, double def = double.NaN)
        {
            foreach (var (k, v) in e) if (k == key) return v;
            return def;
        }

        /// <summary>Gegenstände der Umgebung: (Name, x, z, halbe Breite x/z, Menge).</summary>
        public static List<(string name, double x, double z, double hx, double hz, double amount)> Items(List<(string k, double v)> e)
        {
            var r = new List<(string, double, double, double, double, double)>();
            foreach (var g in e.Where(p => p.k.StartsWith("umgebung.") && p.k.Count(c => c == '.') == 3)
                               .GroupBy(p => p.k[..p.k.LastIndexOf('.')]))
            {
                double V(string s) => g.FirstOrDefault(p => p.k.EndsWith("." + s)).v;
                string name = g.Key.Split('.')[2];
                r.Add((name, V("x"), V("z"), V("halb_x"), V("halb_z"), V("menge")));
            }
            return r;
        }

        /// <summary>Für CSV und Verlauf: alles außer der Lage der Gegenstände (die bleibt gleich).</summary>
        public static bool Column(string k) => !(k.StartsWith("umgebung.") && k.Count(c => c == '.') == 3 && !k.EndsWith(".menge"));

        public static IEnumerable<string> Lines(List<(string k, double v)> e)
        {
            if (e == null || e.Count == 0) yield break;
            double G(string k) => Get(e, k, 0);
            yield return $"KOLONIE TAG {G("kolonie.tag"):F1} (Z {G("kolonie.zeitraffer"):F0})   ALTER MEDIAN {G("alter.median_tage"):F0} D (P10 {G("alter.p10_tage"):F0} / P90 {G("alter.p90_tage"):F0})";
            yield return $"VORRAT KROPF {G("vorrat.kropf_mittel_ul"):F2} UL  SATT {G("vorrat.satt_mittel"):P0}  HUNGRIG {G("vorrat.hungrig_anteil"):P0}  FETT INNEN {G("vorrat.fett_innen_J"):F1} J / SAMMLERIN {G("vorrat.fett_sammlerin_J"):F1} J  WASSER {G("vorrat.wasser_mittel"):P0}";
            yield return $"DUFT FUTTERSPUR {G("duft.futterspur_spalten"):F0} SPALTEN (SUMME {G("duft.futterspur_summe"):F0})  SPUR {G("duft.spur_zellen"):F0}  BAUDUFT {G("duft.bauduft_zellen"):F0}  GRABDUFT {G("duft.grabduft_zellen"):F0}  REKRUT. {G("rekrutierung.anregung"):F2}";
            if (!double.IsNaN(Get(e, "hygiene.toiletten")))
                yield return $"HYGIENE TOILETTEN {G("hygiene.toiletten"):F0}  ABFALL INNEN {G("hygiene.abfall_innen"):F0} / HINAUS {G("hygiene.abfall_hinaus"):F0}  SCHIMMEL {G("hygiene.schimmel"):F0}  SPOREN {G("hygiene.sporen_promille"):F0} PROMILLE   ALARM ERREGT {G("alarm.erregt"):F0}  EINDRINGLINGE {G("alarm.eindringlinge"):F0}";
            var items = Items(e);
            if (items.Count > 0)
                yield return "UMGEBUNG: " + string.Join("  ", items.Select(i => $"{i.name.ToUpperInvariant()} {i.amount:F0}"));
        }

        /// <summary>Tabelle über die Zeit für report.md (ausgewählte Spalten).</summary>
        public static string Table(List<(Snapshot s, Metrics m, string dir)> frames)
        {
            var withExtra = frames.Where(f => f.s.Extra.Count > 0).ToList();
            if (withExtra.Count == 0) return "";
            string[] cols = { "kolonie.tag", "alter.median_tage", "vorrat.kropf_mittel_ul", "vorrat.satt_mittel", "vorrat.fett_innen_J", "vorrat.fett_sammlerin_J",
                              "vorrat.wasser_mittel", "vorrat.larven_futter_mittel", "duft.futterspur_spalten", "duft.spur_zellen", "brut.stuecke", "brut.getragen", "brut.tiefe_mittel_mm" };
            var sb = new StringBuilder();
            sb.AppendLine("## Kolonie: Vorräte, Duft, Brut, Uhr (aus SimCore)");
            sb.AppendLine();
            sb.AppendLine("| Zeit | " + string.Join(" | ", cols) + " |");
            sb.AppendLine("|---|" + string.Concat(cols.Select(_ => "---|")));
            foreach (var f in withExtra)
                sb.AppendLine($"| {Report.Time(f.m.Hours)} | " + string.Join(" | ", cols.Select(c => { double v = Get(f.s.Extra, c); return double.IsNaN(v) ? "–" : v.ToString(Math.Abs(v) >= 100 ? "F0" : "0.##", C); })) + " |");
            var items = Items(withExtra[^1].s.Extra);
            if (items.Count > 0)
            {
                sb.AppendLine();
                sb.AppendLine("Umgebung am Ende: " + string.Join(", ", items.Select(i => $"{i.name} {i.amount.ToString("0.##", C)}")));
            }
            sb.AppendLine();
            sb.AppendLine("Alle Kennzahlen je Zeitpunkt stehen in metrics.csv (Spalten mit Punkt im Namen). Bilder: t_*/umgebung_oben.png, verlauf.png.");
            sb.AppendLine();
            return sb.ToString();
        }

        /// <summary>
        /// Draufsicht: Geländehöhe grau, Futterspur gelb bis rot, Nest-Hohlräume blau (projiziert), Gegenstände als Rahmen
        /// mit Namen und Menge, Ameisen draußen als Punkte (Farbe nach Zustand).
        /// </summary>
        public static Img TopView(Snapshot s, int scale = 4)
        {
            var img = new Img(s.SX * scale, s.SZ * scale + 14, 0x101214);
            float trailMax = 0;
            if (s.FoodTrail != null) foreach (float t in s.FoodTrail) trailMax = Math.Max(trailMax, t);
            for (int z = 0; z < s.SZ; z++)
                for (int x = 0; x < s.SX; x++)
                {
                    int c = x + s.SX * z;
                    float h = s.HeightMap[c] / (float)Math.Max(1, s.SY);
                    uint col = Img.Lerp(0x3A3027, 0xB9A586, Math.Clamp(h * 1.4f - 0.2f, 0, 1));
                    int nest = 0;
                    for (int y = 0; y < s.SY; y++) if (s.Nest(x, y, z)) nest++;
                    if (nest > 0) col = Img.Lerp(col, 0x3D6FB8, Math.Min(0.7f, 0.15f + nest / 20f));
                    if (s.FoodTrail != null && trailMax > 0 && s.FoodTrail[c] > 0.01f)
                        col = Img.Lerp(col, Renderer.Ramp(1 - s.FoodTrail[c] / trailMax), Math.Min(1f, 0.4f + s.FoodTrail[c] / trailMax));
                    img.Fill(x * scale, z * scale, scale, scale, col);
                }
            foreach (var it in Items(s.Extra))
            {
                int x0 = (int)((it.x - it.hx) * scale), z0 = (int)((it.z - it.hz) * scale);
                int w = Math.Max(3, (int)(2 * it.hx * scale)), h = Math.Max(3, (int)(2 * it.hz * scale));
                uint c = it.name switch { "zuckerwasser" => 0xF2C94C, "eiweiss" => 0xEB5757, "wasser" => 0x56CCF2, "pflanze" => 0x6FCF97, "lampe" => 0xFFFFFF, "feucht" => 0x2F80ED, _ => 0xBBBBBB };
                img.Rect(x0, z0, w, h, c);
                string label = $"{it.name.ToUpperInvariant()} {it.amount:F0}";
                img.Text(Math.Clamp(x0 + 2, 0, Math.Max(0, img.W - Img.TextWidth(label, 1))), Math.Max(0, z0 - 9), label, c, 1);
            }
            foreach (var a in s.Ants)
            {
                if (a.y < s.H0[a.x + s.SX * a.z] - 1) continue; // nur draußen
                img.Fill(a.x * scale + scale / 2 - 1, a.z * scale + scale / 2 - 1, 3, 3, Renderer.AntColor(a.state));
            }
            img.Text(4, s.SZ * scale + 3, $"VON OBEN  {Report.Time(s.Seconds / 3600)}  TAG {Get(s.Extra, "kolonie.tag", 0):F1}  GELB-ROT = FUTTERSPUR  BLAU = NEST", 0xDDE3EA, 1);
            return img;
        }

        /// <summary>Verlauf über die Zeit: mehrere Kurven, jede auf ihr eigenes Maximum skaliert (Beschriftung zeigt das Maximum).</summary>
        public static Img Chart(List<(Snapshot s, Metrics m, string dir)> frames)
        {
            var series = new List<(string name, uint color, Func<(Snapshot s, Metrics m, string dir), double> f)>
            {
                ("ARBEITERINNEN", 0xDDE3EA, f => f.m.ActiveAnts),
                ("EIER", 0xFFFFFF, f => f.m.BroodStages[1]),
                ("LARVEN", 0xF3E2B0, f => f.m.BroodStages[2]),
                ("PUPPEN", 0xC9A46A, f => f.m.BroodStages[3]),
                ("NEST MM3", 0x3D6FB8, f => f.m.NestVolume),
                ("KROPF UL", 0xF2C94C, f => Get(f.s.Extra, "vorrat.kropf_mittel_ul")),
                ("SATT", 0x6FCF97, f => Get(f.s.Extra, "vorrat.satt_mittel")),
                ("FETT INNEN J", 0xF2994A, f => Get(f.s.Extra, "vorrat.fett_innen_J")),
                ("FUTTERSPUR", 0xD1495B, f => Get(f.s.Extra, "duft.futterspur_spalten")),
            };
            int W = 900, H = 420, L = 60, R = 200, T = 20, B = 40;
            var img = new Img(W, H, 0x0C0D10);
            img.Rect(L, T, W - L - R, H - T - B, 0x3A3F47);
            if (frames.Count < 2) { img.Text(L + 10, T + 10, "ZU WENIG ZEITPUNKTE", 0xDDE3EA, 2); return img; }
            double t0 = frames[0].m.Hours, t1 = Math.Max(t0 + 1e-6, frames[^1].m.Hours);
            int ly = T + 4;
            foreach (var (name, color, f) in series)
            {
                var v = frames.Select(fr => f(fr)).ToList();
                double max = v.Where(x => !double.IsNaN(x)).DefaultIfEmpty(0).Max();
                if (max <= 0) continue;
                int px = -1, py = -1;
                for (int i = 0; i < frames.Count; i++)
                {
                    if (double.IsNaN(v[i])) { px = -1; continue; }
                    int x = L + (int)((frames[i].m.Hours - t0) / (t1 - t0) * (W - L - R - 1));
                    int y = H - B - 1 - (int)(v[i] / max * (H - T - B - 2));
                    if (px >= 0) img.Line(px, py, x, y, color);
                    px = x; py = y;
                }
                img.Text(W - R + 8, ly, $"{name} MAX {max:0.##}", color, 1);
                ly += 12;
            }
            img.Text(L, H - B + 8, Report.Time(t0), 0xAAB0B8, 1);
            string end = Report.Time(t1);
            double d0 = Get(frames[0].s.Extra, "kolonie.tag", double.NaN), d1 = Get(frames[^1].s.Extra, "kolonie.tag", double.NaN);
            if (!double.IsNaN(d1)) end += $" (KOLONIETAG {d0:F1} - {d1:F1})";
            img.Text(W - R - Img.TextWidth(end, 1), H - B + 8, end, 0xAAB0B8, 1);
            img.Text(L, H - 14, "VERLAUF: JEDE KURVE AUF IHR MAXIMUM SKALIERT", 0xAAB0B8, 1);
            return img;
        }
    }
}
