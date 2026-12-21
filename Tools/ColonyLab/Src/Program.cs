using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using AntSim;

namespace ColonyLab
{
    /// <summary>
    /// ColonyLab: lässt die Ameisen-Simulation ohne Unity laufen (fester Seed ⇒ reproduzierbar) und schreibt
    /// Bilder, Kennzahlen und Befunde. Aufruf siehe README.md in diesem Ordner oder "colonylab help".
    /// </summary>
    static class Program
    {
        static readonly CultureInfo C = CultureInfo.InvariantCulture;

        static int Main(string[] args)
        {
            try
            {
                if (args.Length == 0 || args[0] is "help" or "-h" or "--help") { Help(); return 0; }
                if (args[0] == "params") { Params(); return 0; }
                if (args[0] == "run") return Run(args.Skip(1).ToArray());
                if (args[0] == "motion") return MotionLab.Run(args.Skip(1).ToArray());
                Console.Error.WriteLine($"Unbekannter Befehl '{args[0]}'.");
                Help();
                return 2;
            }
            catch (ArgumentException e)
            {
                Console.Error.WriteLine("Fehler: " + e.Message);
                return 2;
            }
        }

        static void Help()
        {
            Console.WriteLine(@"ColonyLab – Kolonie headless simulieren und auswerten

  colonylab run [Optionen]
    --hours H          simulierte Zeit in Stunden (Standard 2). Auch --minutes M.
    --snap H           alle H Stunden Bilder + Kennzahlen (Standard: 6 Zeitpunkte)
    --seed N           Zufallszahl (Standard 1). Gleicher Seed + gleiche Werte = gleiches Nest.
    --seeds 1,2,3      mehrere Läufe nacheinander, je eigener Unterordner + Vergleichstabelle
    --ants N           Koloniegröße (Ziel). Kurz für --set antCount=N
    --set name=wert    beliebigen Wert aus SoilSettings/AntSettings ändern (mehrfach möglich), z. B. --set digChance=0.0001
    --small            kleines Terrarium 100x120x60 (viel schneller, für schnelle Versuche)
    --out ORDNER       Ausgabeordner (Standard Tools/ColonyLab/out/<name>)
    --name NAME        Name des Laufs (Standard aus Seed/Zeit)
    --no-images        nur Kennzahlen (schneller)
    --quiet            weniger Ausgabe
  colonylab params     alle einstellbaren Werte mit Standard auflisten
  colonylab motion [--warmup MIN] [--seconds S] [--fps N] [--focus I] [--seed N] [--small] [--set name=wert]
                       Laufen, Beine und Fühler Bild für Bild beobachten, mit echten Ameisen vergleichen

Ausgabe: report.md (Befunde, Verlauf, Tiefen), metrics.csv, timeline.png, t_<zeit>/overview.png + Einzelbilder.
Rückgabewert: 0 = ok, 3 = Befund mit Problem-Kürzel am Ende (z. B. [KRATER], [EIN_LOCH]).");
        }

        static void Params()
        {
            Console.WriteLine("# Boden / Sandphysik (SoilSettings)");
            var s = new SoilSettings();
            foreach (var f in typeof(SoilSettings).GetFields())
                Console.WriteLine($"{f.Name} = {Convert.ToString(f.GetValue(s), C)}");
            Console.WriteLine("# Ameisen / Verhalten (AntSettings)");
            var a = new AntSettings();
            foreach (var f in typeof(AntSettings).GetFields())
                Console.WriteLine($"{f.Name} = {Convert.ToString(f.GetValue(a), C)}");
        }

        sealed class Options
        {
            public double Hours = 2, Snap = -1;
            public List<uint> Seeds = new() { 1 };
            public List<(string k, string v)> Sets = new();
            public string Out, Name;
            public bool Images = true, Quiet, Small;
        }

        static Options Parse(string[] a)
        {
            var o = new Options();
            for (int i = 0; i < a.Length; i++)
            {
                string Next() => i + 1 < a.Length ? a[++i] : throw new ArgumentException($"{a[i]} braucht einen Wert");
                switch (a[i])
                {
                    case "--hours": o.Hours = double.Parse(Next(), C); break;
                    case "--minutes": o.Hours = double.Parse(Next(), C) / 60.0; break;
                    case "--days": o.Hours = double.Parse(Next(), C) * 24.0; break;
                    case "--snap": o.Snap = double.Parse(Next(), C); break;
                    case "--seed": o.Seeds = new List<uint> { uint.Parse(Next(), C) }; break;
                    case "--seeds": o.Seeds = Next().Split(',').Select(x => uint.Parse(x.Trim(), C)).ToList(); break;
                    case "--ants": o.Sets.Add(("antCount", Next())); break;
                    case "--set":
                        var kv = Next().Split('=', 2);
                        if (kv.Length != 2) throw new ArgumentException("--set erwartet name=wert");
                        o.Sets.Add((kv[0].Trim(), kv[1].Trim()));
                        break;
                    case "--out": o.Out = Next(); break;
                    case "--name": o.Name = Next(); break;
                    case "--no-images": o.Images = false; break;
                    case "--quiet": o.Quiet = true; break;
                    case "--small": o.Small = true; break;
                    default: throw new ArgumentException($"Unbekannte Option {a[i]}");
                }
            }
            if (o.Snap <= 0) o.Snap = o.Hours / 6.0;
            return o;
        }

        static (SoilSettings, AntSettings) MakeSettings(Options o)
        {
            var soil = new SoilSettings();
            var ants = new AntSettings();
            if (o.Small)
            {
                soil.sizeX = 100; soil.sizeY = 120; soil.sizeZ = 60; soil.soilHeight = 80;
            }
            foreach (var (k, v) in o.Sets)
            {
                object target = soil;
                var f = typeof(SoilSettings).GetField(k);
                if (f == null) { f = typeof(AntSettings).GetField(k); target = ants; }
                if (f == null) throw new ArgumentException($"Weder SoilSettings noch AntSettings haben einen Wert '{k}' (siehe 'colonylab params')");
                object val = f.FieldType == typeof(bool) ? (object)(v is "1" or "true" or "ja") : Convert.ChangeType(v, f.FieldType, C);
                f.SetValue(target, val);
            }
            return (soil, ants);
        }

        static IEnumerable<string> Changed(object now, object def)
        {
            foreach (var f in now.GetType().GetFields())
            {
                var a = Convert.ToString(f.GetValue(now), C);
                var b = Convert.ToString(f.GetValue(def), C);
                if (a != b && f.Name != "randomSeed") yield return $"- {f.Name} = {a} (Standard {b})";
            }
        }

        static string ToolDir()
        {
            var d = AppContext.BaseDirectory;
            for (int i = 0; i < 6 && d != null; i++, d = Path.GetDirectoryName(d.TrimEnd('/', '\\')))
                if (File.Exists(Path.Combine(d, "ColonyLab.csproj"))) return d;
            return Directory.GetCurrentDirectory();
        }

        static int Run(string[] args)
        {
            var o = Parse(args);
            string cmd = "colonylab run " + string.Join(" ", args);
            string name = o.Name ?? $"lauf_{DateTime.UtcNow:yyyyMMdd_HHmmss}";
            string root = o.Out ?? Path.Combine(ToolDir(), "out", name);
            Directory.CreateDirectory(root);
            int worst = 0;
            var summary = new List<(uint seed, Metrics m, ulong hash)>();
            foreach (uint seed in o.Seeds)
            {
                string dir = o.Seeds.Count > 1 ? Path.Combine(root, $"seed_{seed}") : root;
                var (m, hash) = RunOne(o, seed, dir, cmd);
                summary.Add((seed, m, hash));
                if (m.Flags.Any(Patterns.IsProblem)) worst = 3;
            }
            if (o.Seeds.Count > 1)
            {
                var sb = new StringBuilder();
                sb.AppendLine($"# Vergleich über {o.Seeds.Count} Seeds");
                sb.AppendLine();
                sb.AppendLine($"Aufruf: `{cmd}`");
                sb.AppendLine();
                sb.AppendLine("| Seed | Nest mm³ | Tiefe max | lichte Weite | weite Räume | Kammern | Enden | Äste | offen | an Scheibe | Befunde |");
                sb.AppendLine("|---|---|---|---|---|---|---|---|---|---|---|");
                foreach (var (seed, m, _) in summary)
                    sb.AppendLine($"| {seed} | {m.NestVolume:F0} | {m.MaxDepth:F0} mm | {m.MedianWidth:F1} mm | {m.WideFraction:P0} | {m.ChamberCount} | {m.Tips} | {m.MaxBranches} | {m.OpenArea:F1} cm² | {m.GlassFraction:P0} | {string.Join(" ", m.Flags.Select(f => f.Split(']')[0] + "]"))} |");
                File.WriteAllText(Path.Combine(root, "vergleich.md"), sb.ToString());
                Console.WriteLine();
                Console.WriteLine(sb.ToString());
            }
            Console.WriteLine($"Ergebnisse: {Path.GetFullPath(root)}");
            return worst;
        }

        static (Metrics, ulong) RunOne(Options o, uint seed, string dir, string cmd)
        {
            Directory.CreateDirectory(dir);
            var (soilSettings, antSettings) = MakeSettings(o);
            var sw = Stopwatch.StartNew();
            using var sim = new SimWorld();
            sim.Init(soilSettings, antSettings, Math.Max(1u, seed));
            long totalTicks = (long)Math.Round(o.Hours * 3600 / SimWorld.TickSeconds);
            long snapTicks = Math.Max(20, (long)Math.Round(o.Snap * 3600 / SimWorld.TickSeconds));
            var frames = new List<(Snapshot s, Metrics m, string dir)>();
            var csv = new StringBuilder();
            csv.AppendLine(string.Join(",", Report.CsvColumns));
            Console.WriteLine($"Seed {seed}: {soilSettings.sizeX}x{soilSettings.sizeY}x{soilSettings.sizeZ} Zellen, bis zu {antSettings.antCount} Ameisen, {Report.Time(o.Hours)} simulieren …");

            long done = 0;
            while (true)
            {
                var snap = Snapshot.From(sim);
                var m = Analyzer.Analyze(snap);
                string sub = "t_" + Report.Time(m.Hours);
                frames.Add((snap, m, sub));
                csv.AppendLine(Report.CsvRow(m));
                if (o.Images)
                {
                    string d = Path.Combine(dir, sub);
                    Directory.CreateDirectory(d);
                    Report.Overview(snap, m, $"SEED {seed}  {Report.Time(m.Hours)}  {m.ActiveAnts} AMEISEN").Save(Path.Combine(d, "overview.png"));
                    for (int side = 0; side < 4; side++)
                        Renderer.Glass(snap, side).Scaled(3).Save(Path.Combine(d, $"scheibe_{Metrics.Sides[side]}.png"));
                    Renderer.XRay(snap, 0).Scaled(3).Save(Path.Combine(d, "roentgen_vorne.png"));
                    Renderer.XRay(snap, 1).Scaled(3).Save(Path.Combine(d, "roentgen_links.png"));
                    Renderer.XRay(snap, 2).Scaled(3).Save(Path.Combine(d, "roentgen_oben.png"));
                    Renderer.Cast(snap, -35, 28, 900, 720).Save(Path.Combine(d, "ausguss_3d_vorne_links.png"));
                    Renderer.Cast(snap, 145, 28, 900, 720).Save(Path.Combine(d, "ausguss_3d_hinten_rechts.png"));
                    Renderer.Cast(snap, 0, 80, 900, 720).Save(Path.Combine(d, "ausguss_3d_oben.png"));
                    Renderer.Cast(snap, -35, 28, 900, 720, zoomToNest: true).Save(Path.Combine(d, "ausguss_3d_nah.png"));
                }
                if (!o.Quiet)
                    Console.WriteLine($"  {Report.Time(m.Hours),7}  Ameisen {m.ActiveAnts,5}  Nest {m.NestVolume,7:F0} mm³  Tiefe {m.MaxDepth,3:F0} mm  Weite {m.MedianWidth,4:F1} mm  Kammern {m.ChamberCount,2}  Enden {m.Tips,3}  Äste {m.MaxBranches,2}  offen {m.OpenArea,4:F1} cm²  Scheibe {m.GlassFraction,4:P0}  {string.Join(" ", m.Flags.Select(f => f.Split(']')[0] + "]"))}   ({sw.Elapsed.TotalSeconds:F0} s)");
                if (done >= totalTicks) break;
                long step = Math.Min(snapTicks, totalTicks - done);
                // in 1-Sekunden-Häppchen wie Unity-Frames: Grab-Stopp wird dazwischen nachgeführt
                for (long k = 0; k < step; k += 20) sim.Step((int)Math.Min(20, step - k));
                done += step;
            }
            File.WriteAllText(Path.Combine(dir, "metrics.csv"), csv.ToString());
            if (o.Images) Report.Timeline(frames.Select(f => (f.s, f.m)).ToList()).Save(Path.Combine(dir, "timeline.png"));
            var last = frames[^1];
            var extra = new StringBuilder();
            extra.AppendLine("## Einstellungen (geändert gegenüber Standard)");
            foreach (var line in Changed(soilSettings, new SoilSettings())) extra.AppendLine(line);
            foreach (var line in Changed(antSettings, new AntSettings())) extra.AppendLine(line);
            extra.AppendLine($"- Seed = {seed}");
            extra.AppendLine();
            extra.AppendLine($"Rechenzeit: {sw.Elapsed.TotalSeconds:F0} s für {Report.Time(o.Hours)} simulierte Zeit ({o.Hours * 3600 / Math.Max(1, sw.Elapsed.TotalSeconds):F0}× Echtzeit).");
            File.WriteAllText(Path.Combine(dir, "report.md"), Report.Markdown($"ColonyLab – Seed {seed}, {Report.Time(o.Hours)}", cmd, frames, extra.ToString()));
            Console.WriteLine($"  Befunde: {string.Join(" | ", last.m.Flags)}");
            Console.WriteLine($"  Prüfsumme {last.s.Hash:X16}   Bericht: {Path.Combine(dir, "report.md")}");
            return (last.m, last.s.Hash);
        }
    }
}
