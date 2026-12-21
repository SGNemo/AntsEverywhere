using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using AntSim;
using Unity.Mathematics;

namespace ColonyLab
{
    /// <summary>
    /// "colonylab motion": Laufen der Ameisen wie in Unity Frame für Frame beobachten (Körper, Beine, Fühler) und mit
    /// Werten echter Ameisen vergleichen. Erst wird die Kolonie --warmup Minuten simuliert, dann --seconds Sekunden
    /// mit --fps Bildern pro Sekunde beobachtet.
    /// Ausgabe: motion.md (Kennzahlen + Vergleich mit der Recherche), spuren.png (Laufwege vor der Scheibe),
    /// film.png (eine Ameise in Nahaufnahme, Bild für Bild mit Beinen und Fühlern), zustaende.png (Stopp/Putzen/Begegnung).
    /// </summary>
    static class MotionLab
    {
        static readonly CultureInfo C = CultureInfo.InvariantCulture;

        sealed class Opt
        {
            public double Warmup = 30, Seconds = 30;
            public int Fps = 60, Focus = -1;
            public uint Seed = 1;
            public bool Small;
            public string Engine = "cpp";
            public string Name, Out;
            public List<string> Sets = new();
        }

        public static int Run(string[] a)
        {
            var o = new Opt();
            for (int i = 0; i < a.Length; i++)
            {
                string Next() => i + 1 < a.Length ? a[++i] : throw new ArgumentException($"{a[i]} braucht einen Wert");
                switch (a[i])
                {
                    case "--warmup": o.Warmup = double.Parse(Next(), C); break;
                    case "--seconds": o.Seconds = double.Parse(Next(), C); break;
                    case "--fps": o.Fps = int.Parse(Next(), C); break;
                    case "--focus": o.Focus = int.Parse(Next(), C); break;
                    case "--seed": o.Seed = uint.Parse(Next(), C); break;
                    case "--small": o.Small = true; break;
                    case "--engine": o.Engine = Next().ToLowerInvariant(); if (o.Engine is not ("cs" or "cpp")) throw new ArgumentException("--engine cs|cpp"); break;
                    case "--name": o.Name = Next(); break;
                    case "--out": o.Out = Next(); break;
                    case "--set": o.Sets.Add(Next()); break;
                    default: throw new ArgumentException($"Unbekannte Option {a[i]}");
                }
            }
            string cmd = "colonylab motion " + string.Join(" ", a);
            string dir = o.Out ?? Path.Combine(AppContext.BaseDirectory, "../../../out", o.Name ?? $"motion_{DateTime.UtcNow:yyyyMMdd_HHmmss}");
            dir = Path.GetFullPath(dir);
            Directory.CreateDirectory(dir);

            var soilS = new SoilSettings();
            var antS = new AntSettings();
            var motS = new MotionSettings();
            if (o.Small) { soilS.sizeX = 100; soilS.sizeY = 120; soilS.sizeZ = 60; soilS.soilHeight = 80; }
            var explicitSets = new List<(string, string)>();
            foreach (var kv0 in o.Sets)
            {
                var kv = kv0.Split('=', 2);
                if (kv.Length != 2) throw new ArgumentException("--set erwartet name=wert");
                object target = null; System.Reflection.FieldInfo f = null;
                foreach (var t in new object[] { soilS, antS, motS, motS.food })
                {
                    f = t.GetType().GetField(kv[0].Trim());
                    if (f != null) { target = t; break; }
                }
                explicitSets.Add((kv[0].Trim(), kv[1].Trim()));
                if (f == null && o.Engine == "cpp") continue; // nur der C++-Kern kennt den Wert
                if (f == null) throw new ArgumentException($"Unbekannter Wert '{kv[0]}'");
                string v = kv[1].Trim();
                f.SetValue(target, f.FieldType == typeof(bool) ? (object)(v is "1" or "true" or "ja") : Convert.ChangeType(v, f.FieldType, C));
            }

            var sw = Stopwatch.StartNew();
            using var engineRun = new EngineRunner(o.Engine, soilS, antS, motS, Math.Max(1u, o.Seed), explicitSets);
            var sim = engineRun.Sim;
            long warm = (long)Math.Round(o.Warmup * 60 / SimWorld.TickSeconds);
            Console.WriteLine($"Seed {o.Seed}: {o.Warmup:F0} min Kolonie vorlaufen lassen …");
            var foodRows = new StringBuilder("min,arbeiterinnen,kropf_fuell_pct,hungrig_pct,vorrat_mittel,larven,larven_satt_mittel,koenigin_vorrat,futterstelle_ul,teilen,trinken,larven_gefuettert,putzen,koenigin_gefuettert\n");
            long perMin = (long)Math.Round(60 / SimWorld.TickSeconds);
            for (long k = 0; k < warm; k += 20)
            {
                bool row = (k + 20) % perMin == 0;
                engineRun.Step((int)Math.Min(20, warm - k), copy: row);
                if (row) foodRows.AppendLine(FoodRow(sim, (k + 20) / perMin));
            }
            engineRun.Sync();
            Console.WriteLine($"  fertig nach {sw.Elapsed.TotalSeconds:F0} s. Beobachte {o.Seconds:F0} s mit {o.Fps} Bildern/s …");

            var ants = sim.Ants;
            var motion = sim.Motion;
            var rig = new AntRigSystem();
            rig.Ensure(ants.Ants.Length);
            for (int i = 0; i < rig.Detail.Length; i++) rig.Detail[i] = 1;
            var field = new SoilField { grid = sim.Soil.Grid, cells = sim.Soil.Cells };
            var grid = sim.Soil.Grid;
            int n = ants.Ants.Length;
            float fdt = 1f / o.Fps;
            int framesPerTick = Math.Max(1, (int)Math.Round(SimWorld.TickSeconds / fdt));
            fdt = SimWorld.TickSeconds / framesPerTick;
            int ticks = (int)Math.Round(o.Seconds / SimWorld.TickSeconds);

            // Aufzeichnung
            var pos = new List<float3[]>();
            var mode = new List<byte[]>();
            var state = new List<byte[]>();
            var outside = new List<bool[]>();
            var dist = new List<float[]>();
            var slip = new double[n];
            var slipFrames = new long[n];
            var jumps = new long[n];
            double strideCycles = 0, strideTime = 0;
            var phasePrev = new float[n];
            int overlapFrames = 0, pairChecks = 0;
            var bends = new List<double>(); var bendYaw = new List<double>(); var heights = new List<double>();
            var antTip = new List<double>(); var antFwd = new List<double>();
            long stillFrames = 0, stillAirFrames = 0; var airByMode = new long[40]; long meetFrames = 0;

            // Fokus-Ameise für den Film: eine laufende Gräberin in der Nähe der Scheibe
            int focus = o.Focus;
            var filmFrames = new List<(float3[] joints, AntBody body, byte mode, byte state)>();
            var stateFrames = new List<(float3[] joints, AntBody body, byte mode, byte state, float t)>();

            // Einschwingen der Körper (1 s), nicht aufzeichnen
            for (int f = 0; f < o.Fps; f++)
            {
                if (f % framesPerTick == 0) engineRun.Step(1);
                engineRun.Bodies(fdt);
                engineRun.Rig(rig);
            }
            if (focus < 0) focus = PickFocus(sim);
            Console.WriteLine($"  Nahaufnahme: Ameise {focus}");

            var traceCsv = new StringBuilder("t,mode,state,gaitSpeed,progress,stepLength,bodyMmS,logMmS,cell\n");
            var prevFeet = new float3[n * RigLayout.Legs];
            var prevSwing = new byte[n * RigLayout.Legs];
            for (int k = 0; k < prevFeet.Length; k++) { prevFeet[k] = rig.Legs[k].foot; prevSwing[k] = rig.Legs[k].swing; }

            int totalFrames = ticks * framesPerTick;
            for (int f = 0; f < totalFrames; f++)
            {
                if (f % framesPerTick == 0) engineRun.Step(1);
                engineRun.Bodies(fdt);
                engineRun.Rig(rig);

                var p = new float3[n]; var md = new byte[n]; var st = new byte[n]; var ou = new bool[n]; var ds = new float[n];
                for (int i = 0; i < n; i++)
                {
                    var b = motion.Bodies[i];
                    var an = ants.Ants[i];
                    p[i] = b.thorax; md[i] = motion.Gait[i].mode; st[i] = an.state;
                    ou[i] = AntUtil.AtSurface(grid, sim.Soil.HeightMap, sim.Soil.InitialHeight, an.cell);
                    ds[i] = b.init != 0 ? field.Distance(b.thorax, out _) : -1f;
                    if (an.state == AntState.Unborn || b.init == 0) continue;
                    // Fußrutschen: ein Fuß in der Stützphase sollte stillstehen
                    for (int k = 0; k < RigLayout.Legs; k++)
                    {
                        int li = i * RigLayout.Legs + k;
                        var L = rig.Legs[li];
                        if (L.swing == 0 && prevSwing[li] == 0)
                        {
                            float d = math.distance(L.foot, prevFeet[li]);
                            if (d > 0.05f) jumps[i]++; // Notschritt (Fuß springt > 0,5 mm)
                            else { slip[i] += d; slipFrames[i]++; }
                        }
                        prevFeet[li] = L.foot; prevSwing[li] = L.swing;
                    }
                    // Körperhaltung: Knick Kopf-Brust-Hinterleib, Höhe der Brust über den Füßen, Füße in der Luft im Stand
                    float3 ax1 = math.normalizesafe(b.head - b.thorax), ax2 = math.normalizesafe(b.thorax - b.gaster);
                    float bend = math.degrees(math.acos(math.clamp(math.dot(ax1, ax2), -1f, 1f)));
                    if (md[i] == GaitMode.Walk && b.speed > 0.1f)
                    {
                        bends.Add(bend);
                        float3 p1 = math.normalizesafe(ax1 - b.up * math.dot(ax1, b.up)), p2 = math.normalizesafe(ax2 - b.up * math.dot(ax2, b.up));
                        bendYaw.Add(math.degrees(math.acos(math.clamp(math.dot(p1, p2), -1f, 1f))));
                    }
                    if (b.meetT > 0f) meetFrames++;
                    float3 feetMean = 0; int airFeet = 0;
                    for (int k = 0; k < RigLayout.Legs; k++)
                    {
                        var L = rig.Legs[i * RigLayout.Legs + k];
                        feetMean += L.foot;
                        if (L.swing != 0) airFeet++;
                    }
                    feetMean /= RigLayout.Legs;
                    heights.Add(math.dot(b.thorax - feetMean, b.up) * 10f);
                    int ab0 = i * RigLayout.JointsPerAnt + RigLayout.Legs * 3;
                    antTip.Add(math.dot(rig.Joints[ab0 + 2] - b.head, b.up) * 10f);
                    antFwd.Add(math.dot(rig.Joints[ab0 + 2] - b.head, math.normalizesafe(b.head - b.thorax)) * 10f);
                    if (b.speed < 0.02f && md[i] != GaitMode.Groom) { stillFrames++; if (airFeet > 0) { stillAirFrames++; airByMode[Math.Min(4, (int)md[i]) * 8 + Math.Min(7, (int)an.state)]++; } }
                    if (md[i] == GaitMode.Walk && an.state != AntState.Queen)
                    {
                        float dp = b.gaitPhase - phasePrev[i];
                        if (dp < 0) dp += 1f;
                        strideCycles += dp; strideTime += fdt;
                    }
                    phasePrev[i] = b.gaitPhase;
                }
                // Überlappung der Körper (Brust-Brust näher als halbe Körperbreite)
                if (f % 30 == 0)
                {
                    for (int i = 1; i < n; i++)
                    {
                        if (st[i] == AntState.Unborn) continue;
                        for (int j = i + 1; j < n; j++)
                        {
                            if (st[j] == AntState.Unborn) continue;
                            if (math.distancesq(p[i], p[j]) > 0.04f) continue;
                            pairChecks++;
                            if (math.distance(p[i], p[j]) < 0.045f) overlapFrames++;
                        }
                    }
                }
                pos.Add(p); mode.Add(md); state.Add(st); outside.Add(ou); dist.Add(ds);

                if (traceCsv != null)
                {
                    var tb = motion.Bodies[focus]; var ta = ants.Ants[focus];
                    traceCsv.AppendLine(string.Join(",", (f * fdt).ToString("F3", C), motion.Gait[focus].mode, ta.state, motion.Gait[focus].speed.ToString("F2", C),
                        ta.progress.ToString("F2", C), ta.stepLength.ToString("F2", C), (tb.speed * 10).ToString("F2", C), (tb.vLog * 10).ToString("F2", C),
                        $"{ta.cell.x} {ta.cell.y} {ta.cell.z}"));
                }
                var fb = motion.Bodies[focus];
                var fj = new float3[RigLayout.JointsPerAnt];
                for (int k = 0; k < fj.Length; k++) fj[k] = rig.Joints[focus * RigLayout.JointsPerAnt + k];
                if (filmFrames.Count < 24 && f % Math.Max(1, o.Fps / 30) == 0) filmFrames.Add((fj, fb, md[focus], st[focus]));
                // Kontakt-Handlungen mitten im Ablauf festhalten (Köpfe sollen sich dann berühren)
                if (f > o.Fps * 3 && f % 15 == 0) CaptureStates(true);
            }
            CaptureStates(false);

            // Zustandsbilder: je eine Ameise, die gerade stoppt, sich putzt, eine Begegnung hat, trägt, füttert, trinkt …
            void CaptureStates(bool socialOnly)
            {
            foreach (byte want in new[] { GaitMode.Walk, GaitMode.Stop, GaitMode.Groom, GaitMode.Meet, GaitMode.Share, GaitMode.Drink, GaitMode.Tend, GaitMode.Allogroom })
            {
                if (stateFrames.Any(x => x.mode == want)) continue;
                if (socialOnly && want < GaitMode.Share) continue;
                for (int i = 1; i < n; i++)
                {
                    if (motion.Gait[i].mode != want || ants.Ants[i].state == AntState.Unborn) continue;
                    if (socialOnly && (motion.Bodies[i].act == FoodRole.Groomed || motion.Bodies[i].act == FoodRole.Receiver)) continue;
                    if (want == GaitMode.Walk && ants.Ants[i].state != AntState.Carry) continue;
                    var fj = new float3[RigLayout.JointsPerAnt];
                    for (int k = 0; k < fj.Length; k++) fj[k] = rig.Joints[i * RigLayout.JointsPerAnt + k];
                    stateFrames.Add((fj, motion.Bodies[i], want, ants.Ants[i].state, 0));
                    break;
                }
            }
            }

            // ---------------- Auswertung ----------------
            var rep = new StringBuilder();
            rep.AppendLine($"# Laufen beobachtet – Seed {o.Seed}, nach {o.Warmup:F0} min, {o.Seconds:F0} s mit {o.Fps} Bildern/s");
            rep.AppendLine();
            rep.AppendLine($"Aufruf: `{cmd}`");
            rep.AppendLine();
            int frames = pos.Count;
            var speedsIn = new List<double>(); var speedsOut = new List<double>();
            var bouts = new List<double>(); var pauses = new List<double>();
            var boutsOut = new List<double>(); var pausesOut = new List<double>();
            var straight = new List<double>();
            long movingFrames = 0, activeFrames = 0, inSoil = 0, floating = 0, distFrames = 0;
            var modeCount = new long[9];
            var stateMoving = new Dictionary<byte, (long mv, long all)>();
            const float MoveThr = 0.1f; // cm/s = 1 mm/s
            for (int i = 1; i < n; i++)
            {
                double run = 0; bool? moving = null; bool first = true;
                double pathAcc = 0; float3 chordStart = default; bool hasChord = false;
                for (int f = 1; f < frames; f++)
                {
                    byte st = state[f][i];
                    if (st == AntState.Unborn || st == AntState.Queen || dist[f][i] < 0f) { moving = null; hasChord = false; continue; }
                    activeFrames++;
                    modeCount[Math.Min(8, (int)mode[f][i])]++;
                    float d = dist[f][i];
                    distFrames++;
                    if (d < AntShape.Ride * 0.5f) inSoil++;
                    if (d > AntShape.Ride * 1.5f) floating++;
                    // Tempo über 0,2 s geglättet, mit Hysterese (an ab 1,5 mm/s, aus unter 0,5 mm/s)
                    int kw = Math.Max(1, Math.Min(f, (int)Math.Round(0.2 / fdt)));
                    float v = math.distance(pos[f][i], pos[f - kw][i]) / (kw * fdt);
                    bool mv = moving == true ? v > MoveThr * 0.5f : v > MoveThr * 1.5f;
                    if (mv) { movingFrames++; (outside[f][i] ? speedsOut : speedsIn).Add(v * 10.0); }
                    var e = stateMoving.TryGetValue(st, out var x) ? x : (0, 0);
                    stateMoving[st] = (e.mv + (mv ? 1 : 0), e.all + 1);
                    if (moving == null) { moving = mv; run = fdt; first = true; }
                    else if (moving == mv) run += fdt;
                    else
                    {
                        // erste (abgeschnittene) Phase nicht zählen; Nest und draußen getrennt, Gräberinnen beim Graben zählen als Pause
                        if (!first && st != AntState.Rest) (outside[f][i] ? (moving.Value ? boutsOut : pausesOut) : (moving.Value ? bouts : pauses)).Add(run);
                        first = false; moving = mv; run = fdt;
                    }
                    // Geradlinigkeit über je 1 cm Weg
                    if (!hasChord) { chordStart = pos[f][i]; pathAcc = 0; hasChord = true; }
                    if (!outside[f][i]) { hasChord = false; continue; } // Geradlinigkeit nur draußen auf freier Fläche
                    pathAcc += math.distance(pos[f][i], pos[f - 1][i]);
                    if (pathAcc >= 1.0)
                    {
                        straight.Add(math.distance(pos[f][i], chordStart) / pathAcc);
                        hasChord = false;
                    }
                }
            }
            double Med(List<double> l) => l.Count == 0 ? double.NaN : l.OrderBy(x => x).ElementAt(l.Count / 2);
            double P(List<double> l, double q) => l.Count == 0 ? double.NaN : l.OrderBy(x => x).ElementAt(Math.Min(l.Count - 1, (int)(l.Count * q)));
            double GeoMean(List<double> l) => l.Count == 0 ? double.NaN : Math.Exp(l.Average(x => Math.Log(Math.Max(1e-3, x))));
            double totalSlipFrames = slipFrames.Sum();
            double slipMmS = totalSlipFrames > 0 ? slip.Sum() / totalSlipFrames / fdt * 10.0 : 0;
            long jumpSum = jumps.Sum();
            double strideHz = strideTime > 0 ? strideCycles / strideTime : 0;

            string F(double x, string fmt = "F1") => double.IsNaN(x) ? "–" : x.ToString(fmt, C);
            rep.AppendLine("## Kennzahlen gegen echte Ameisen");
            rep.AppendLine();
            rep.AppendLine("| Kennzahl | Simulation | echte Ameisen (Recherche) |");
            rep.AppendLine("|---|---|---|");
            rep.AppendLine($"| Tempo im Nest beim Laufen (Median / 90 %) | {F(Med(speedsIn))} / {F(P(speedsIn, 0.9))} mm/s | 7–8 mm/s ruhig in Gängen (Solenopsis, 2 Körperlängen/s) |");
            rep.AppendLine($"| Tempo draußen beim Laufen (Median / 90 %) | {F(Med(speedsOut))} / {F(P(speedsOut, 0.9))} mm/s | 25–45 mm/s offen (L. niger) |");
            rep.AppendLine($"| Anteil der Zeit in Bewegung (alle Arbeiterinnen) | {F(100.0 * movingFrames / Math.Max(1, activeFrames), "F0")} % | im Nest ~30–40 % (60 % stehen still, Temnothorax) |");
            rep.AppendLine($"| Laufphasen im Nest, arbeitende (geom. Mittel / Median) | {F(GeoMean(bouts))} / {F(Med(bouts))} s | 8–10 s geom. Mittel (Temnothorax, im Nest) |");
            rep.AppendLine($"| Pausen im Nest, arbeitende (geom. Mittel / Median) | {F(GeoMean(pauses))} / {F(Med(pauses))} s | ~1,3 s geom. Mittel, meist < 0,8 s |");
            rep.AppendLine($"| Laufphasen / Pausen draußen (geom. Mittel) | {F(GeoMean(boutsOut))} / {F(GeoMean(pausesOut))} s | Suchen: ~1,7 s laufen, ~0,4 s tasten (Melophorus) |");
            rep.AppendLine($"| Geradlinigkeit je 1 cm Weg draußen (Median) | {F(Med(straight), "F2")} | 0,88 Median (Camponotus) |");
            rep.AppendLine($"| Schrittfrequenz beim Laufen | {F(strideHz)} Hz | 19 Hz bei ~30 mm/s (L. niger), langsamer = weniger |");
            rep.AppendLine($"| Putzen (Anteil Zeit) | {F(100.0 * modeCount[GaitMode.Groom] / Math.Max(1, activeFrames))} % | ~5 % (3–13 %) |");
            rep.AppendLine($"| Stopp / Begegnung (Anteil Zeit) | {F(100.0 * modeCount[GaitMode.Stop] / Math.Max(1, activeFrames))} % / {F(100.0 * modeCount[GaitMode.Meet] / Math.Max(1, activeFrames))} % | soziale Kontakte < 15 % |");
            rep.AppendLine($"| Futter teilen / trinken / Larve füttern / Nestgenossin putzen (Anteil Zeit) | {F(100.0 * modeCount[GaitMode.Share] / Math.Max(1, activeFrames))} % / {F(100.0 * modeCount[GaitMode.Drink] / Math.Max(1, activeFrames))} % / {F(100.0 * modeCount[GaitMode.Tend] / Math.Max(1, activeFrames))} % / {F(100.0 * modeCount[GaitMode.Allogroom] / Math.Max(1, activeFrames))} % | Trophallaxis wenige % der Zeit |");
            rep.AppendLine();
            FoodSection(rep, sim, o.Warmup * 60.0 + o.Seconds);
            rep.AppendLine();
            rep.AppendLine("## Technische Prüfungen");
            rep.AppendLine();
            rep.AppendLine($"- Körper steckt im Boden (Brust < halbe Höhe): {F(100.0 * inSoil / Math.Max(1, distFrames))} % der Bilder");
            rep.AppendLine($"- Körper schwebt (> 3× Höhe über Untergrund): {F(100.0 * floating / Math.Max(1, distFrames))} % der Bilder");
            rep.AppendLine($"- Fußrutschen in der Stützphase: {F(slipMmS, "F2")} mm/s im Mittel (ideal 0)");
            rep.AppendLine($"- Stehende Ameisen (ohne Putzen) mit Fuß in der Luft: {F(100.0 * stillAirFrames / Math.Max(1, stillFrames))} % (Nachsetzen beim Anhalten ist normal)");
            rep.AppendLine($"  (davon je Gang/Zustand: {string.Join(", ", Enumerable.Range(0, 40).Where(x => airByMode[x] > 0).Select(x => $"g{x / 8}/s{x % 8}={airByMode[x]}"))})");
            rep.AppendLine($"- Fühler-Kontakte Kopf an Kopf (nur Darstellung): {F(100.0 * meetFrames / Math.Max(1, activeFrames))} % der Zeit");
            rep.AppendLine($"- Knick Kopf-Brust-Hinterleib beim Laufen: Median {F(Med(bends), "F0")}°, 99 % unter {F(P(bends, 0.99), "F0")}° (Hals ±35° + Stielchen ±25°), davon seitlich Median {F(Med(bendYaw), "F0")}°");
            rep.AppendLine($"- Fühlerspitze relativ zum Kopf: {F(Med(antFwd), "F2")} mm voraus, {F(Med(antTip), "F2")} mm über dem Kopf (Median; Ziel: voraus, eher tiefer)");
            rep.AppendLine($"- Brust über der Fuß-Ebene: Median {F(Med(heights), "F2")} mm (Ziel ~0,5 mm)");
            rep.AppendLine($"- Notschritte (Fuß springt): {jumpSum} in {frames} Bildern ({F(jumpSum / Math.Max(1.0, activeFrames) * 100.0, "F2")} je 100 Ameisen-Bilder)");
            rep.AppendLine($"- Körper überlappen (Brust-Abstand < 0,45 mm): {F(100.0 * overlapFrames / Math.Max(1, pairChecks))} % der nahen Paare");
            rep.AppendLine();
            rep.AppendLine("## In Bewegung je Zustand");
            rep.AppendLine();
            foreach (var kv in stateMoving.OrderBy(k => k.Key))
                rep.AppendLine($"- {StateName(kv.Key)}: {100.0 * kv.Value.mv / Math.Max(1, kv.Value.all):F0} % in Bewegung");
            rep.AppendLine();
            rep.AppendLine($"Rechenzeit: {sw.Elapsed.TotalSeconds:F0} s");
            File.WriteAllText(Path.Combine(dir, "motion.md"), rep.ToString());

            File.WriteAllText(Path.Combine(dir, "fokus_verlauf.csv"), traceCsv.ToString());
            File.WriteAllText(Path.Combine(dir, "futter_verlauf.csv"), foodRows.ToString());
            DrawTraces(sim, pos, state, Math.Min(frames, o.Fps * 20)).Save(Path.Combine(dir, "spuren.png"));
            DrawFilm(filmFrames, "NAHAUFNAHME AMEISE " + focus + " - JE 1/30 S").Save(Path.Combine(dir, "film.png"));
            DrawFilm(stateFrames.Select(s => (s.joints, s.body, s.mode, s.state)).ToList(), "TRAGEN / STOPP / PUTZEN / BEGEGNUNG / FUETTERN / TRINKEN / LARVE / NESTGENOSSIN PUTZEN").Save(Path.Combine(dir, "zustaende.png"));
            Console.WriteLine(rep.ToString());
            Console.WriteLine($"Ergebnisse: {dir}");
            rig.Dispose();
            return 0;
        }

        /// <summary>Eine Zeile Futter-Verlauf (für futter_verlauf.csv).</summary>
        static string FoodRow(SimWorld sim, long minute)
        {
            var nu = sim.Motion.Food;
            if (!nu.Food.IsCreated) return $"{minute}";
            var a = sim.Ants.Ants;
            int workers = 0, hungry = 0, larvae = 0;
            double fill = 0, reserve = 0, lf = 0;
            float beg = nu.Settings.begThreshold;
            for (int i = 1; i < a.Length; i++)
            {
                if (a[i].state == AntState.Unborn) continue;
                workers++;
                fill += nu.Food[i].crop / nu.Capacity(a[i].size);
                reserve += nu.Food[i].reserve;
                if (nu.Food[i].reserve < beg) hungry++;
            }
            var br = sim.Ants.BroodItems;
            for (int b = 0; b < br.Length; b++) if (br[b].stage == Brood.Larva) { larvae++; lf += nu.LarvaFood[b]; }
            float src = nu.Sources.Length > 0 ? nu.Sources[0].w : 0f;
            var st = nu.Stats;
            return string.Join(",", minute, workers, (100 * fill / Math.Max(1, workers)).ToString("F1", C), (100.0 * hungry / Math.Max(1, workers)).ToString("F1", C),
                (reserve / Math.Max(1, workers)).ToString("F2", C), larvae, (lf / Math.Max(1, larvae)).ToString("F2", C), nu.Food[0].reserve.ToString("F2", C),
                src.ToString("F2", C), st[FoodStat.Shares], st[FoodStat.Drinks], st[FoodStat.LarvaFeeds], st[FoodStat.Grooms], st[FoodStat.QueenFeeds]);
        }

        static void FoodSection(StringBuilder rep, SimWorld sim, double seconds)
        {
            var nu = sim.Motion.Food;
            if (!nu.Food.IsCreated) return;
            var st = nu.Stats;
            var a = sim.Ants.Ants;
            int workers = 0, hungry = 0, outsideFull = 0, outsideN = 0, insideN = 0, larvae = 0, hungryLarvae = 0;
            double fill = 0, fillOut = 0, fillIn = 0, lf = 0;
            var grid = sim.Soil.Grid;
            for (int i = 1; i < a.Length; i++)
            {
                if (a[i].state == AntState.Unborn) continue;
                workers++;
                double fr = nu.Food[i].crop / nu.Capacity(a[i].size);
                fill += fr;
                if (nu.Food[i].reserve < nu.Settings.begThreshold) hungry++;
                if (a[i].state == AntState.Forage) { outsideN++; fillOut += fr; if (fr > 0.5) outsideFull++; }
                else { insideN++; fillIn += fr; }
            }
            var br = sim.Ants.BroodItems;
            for (int b = 0; b < br.Length; b++) if (br[b].stage == Brood.Larva) { larvae++; lf += nu.LarvaFood[b]; if (nu.LarvaFood[b] < 0.3f) hungryLarvae++; }
            double hours = seconds / 3600.0;
            double shareDur = st[FoodStat.Shares] > 0 ? st[FoodStat.ShareTicks] * SimWorld.TickSeconds / st[FoodStat.Shares] : double.NaN;
            double drinkDur = st[FoodStat.Drinks] > 0 ? st[FoodStat.DrinkTicks] * SimWorld.TickSeconds / st[FoodStat.Drinks] : double.NaN;
            double groomDur = st[FoodStat.Grooms] > 0 ? st[FoodStat.GroomTicks] * SimWorld.TickSeconds / st[FoodStat.Grooms] : double.NaN;
            string F(double x, string fmt = "F1") => double.IsNaN(x) ? "–" : x.ToString(fmt, C);
            rep.AppendLine("## Futter, Teilen, Putzen (ganzer Lauf inkl. Vorlauf)");
            rep.AppendLine();
            rep.AppendLine("| Kennzahl | Simulation | echte Ameisen (Recherche) |");
            rep.AppendLine("|---|---|---|");
            rep.AppendLine($"| Mund-zu-Mund-Füttern je Arbeiterin und Stunde | {F(st[FoodStat.Shares] / Math.Max(1, workers) / Math.Max(1e-6, hours))} | ~1–2 (L. niger nach Hunger, 99 Kontakte/53 Ameisen/90 min, Planckaert 2019); Zeitraffer erlaubt mehr |");
            rep.AppendLine($"| Dauer eines Füttern (Mittel) | {F(shareDur)} s | > 5 s (Definition), Sekunden bis 1 min |");
            rep.AppendLine($"| Trinken an der Futterstelle: Besuche / Dauer | {st[FoodStat.Drinks]} / {F(drinkDur)} s | ~50 s für ~0,5 µl (Mailleux 2009) |");
            rep.AppendLine($"| Larven gefüttert / Königin gefüttert | {st[FoodStat.LarvaFeeds]} / {st[FoodStat.QueenFeeds]} | Ammen füttern Larven, Königin wird gefüttert |");
            rep.AppendLine($"| Nestgenossin geputzt: Anzahl / Dauer | {st[FoodStat.Grooms]} / {F(groomDur)} s | (keine Zahlen für L. niger gefunden) |");
            rep.AppendLine($"| Kropf-Füllung: alle / Außendienst / Innendienst | {F(100 * fill / Math.Max(1, workers), "F0")} % / {F(100 * fillOut / Math.Max(1, outsideN), "F0")} % / {F(100 * fillIn / Math.Max(1, insideN), "F0")} % | Sammlerinnen voll, Kette nach innen abnehmend |");
            rep.AppendLine($"| Hungrige Arbeiterinnen (bettelnd) | {F(100.0 * hungry / Math.Max(1, workers), "F0")} % | |");
            rep.AppendLine($"| Larven: Futterstand Mittel / hungrig | {F(lf / Math.Max(1, larvae), "F2")} / {hungryLarvae} von {larvae} | |");
            int qNear = 0, qNearFood = 0, qNearFree = 0;
            for (int i = 1; i < a.Length; i++)
            {
                if (a[i].state == AntState.Unborn) continue;
                int dq = Math.Max(Math.Abs(a[i].cell.x - a[0].cell.x), Math.Max(Math.Abs(a[i].cell.y - a[0].cell.y), Math.Abs(a[i].cell.z - a[0].cell.z)));
                if (dq > 2 * nu.Settings.contactCells) continue;
                qNear++;
                if (nu.Food[i].crop >= 0.15f * nu.Capacity(a[i].size)) { qNearFood++; if (nu.Food[i].role == FoodRole.None && nu.Food[i].cooldown <= 0f) qNearFree++; }
            }
            rep.AppendLine($"| Königin: Vorrat / gefüttert | {F(nu.Food[0].reserve, "F2")} / {st[FoodStat.QueenFeeds]} (je h {F(st[FoodStat.QueenFeeds] / Math.Max(1e-6, hours))}) | wird ständig vom Hofstaat gefüttert |");
            rep.AppendLine($"| Königin: Nachbarinnen in {2 * nu.Settings.contactCells:F0} mm / davon mit Futter / frei | {qNear} / {qNearFood} / {qNearFree} (Zustand {a[0].state}, Rolle {nu.Food[0].role}, Gang {sim.Motion.Gait[0].mode}) | |");
            rep.AppendLine($"| Futterstelle: Rest | {F(nu.Sources.Length > 0 ? nu.Sources[0].w : 0, "F1")} µl von {F(nu.Settings.sourceVolume, "F0")} | |");
        }

        static string StateName(byte s) => s switch
        {
            0 => "graben/suchen", 1 => "Korn tragen", 3 => "ruhen", 4 => "Königin", 5 => "Futter suchen", 6 => "Brut tragen", _ => "Zustand " + s,
        };

        static int PickFocus(SimWorld sim)
        {
            var ants = sim.Ants.Ants;
            int best = 1; float bestScore = -1;
            for (int i = 1; i < ants.Length; i++)
            {
                var a = ants[i];
                if (a.state != AntState.Explore && a.state != AntState.Carry) continue;
                float score = (sim.Motion.Gait[i].mode == GaitMode.Walk ? 2f : 0f) + 1f / (1f + a.cell.z);
                if (score > bestScore) { bestScore = score; best = i; }
            }
            return best;
        }

        /// <summary>Laufwege vor der vorderen Scheibe: Röntgenblick aufs Nest, darüber die Spuren der Ameisen (je Farbe eine Ameise).</summary>
        static Img DrawTraces(SimWorld sim, List<float3[]> pos, List<byte[]> state, int frames)
        {
            var g = sim.Soil.Grid;
            int sx = g.size.x, sy = g.size.y;
            const int S = 4;
            var img = new Img(sx * S, sy * S, 0x161616);
            var cells = sim.Soil.Cells;
            for (int x = 0; x < sx; x++)
            for (int y = 0; y < sy; y++)
            {
                int air = 0, solid = 0;
                for (int z = 0; z < g.size.z; z++)
                {
                    byte c = cells[g.Index(x, y, z)];
                    if (c == CellType.Air) air++; else solid++;
                }
                uint col = solid == 0 ? 0x101418u : air == 0 ? 0x8a6a48u : Img.Lerp(0x3a2c20u, 0x8a6a48u, solid / (float)g.size.z);
                img.Fill(x * S, (sy - 1 - y) * S, S, S, col);
            }
            uint[] pal = { 0xff5050, 0x50ff50, 0x5090ff, 0xffd040, 0xff60ff, 0x40ffff, 0xffffff, 0xff9030 };
            int n = pos[0].Length;
            int drawn = 0;
            for (int i = 1; i < n && drawn < 60; i++)
            {
                if (state[0][i] == AntState.Unborn) continue;
                drawn++;
                uint c = pal[i % pal.Length];
                for (int f = 1; f < frames; f++)
                {
                    var a = (pos[f - 1][i] - g.origin) / g.cell * S;
                    var b = (pos[f][i] - g.origin) / g.cell * S;
                    img.Line((int)a.x, sy * S - (int)a.y, (int)b.x, sy * S - (int)b.y, c);
                }
            }
            img.Text(8, 8, "LAUFWEGE 20 S (VORNE, ROENTGEN) - JE FARBE EINE AMEISE", 0xffffff, 2);
            return img;
        }

        /// <summary>Ameisen als Strichzeichnung von oben (in Blickrichtung gegen ihr "Oben"), je Bild ein Feld.</summary>
        static Img DrawFilm(List<(float3[] joints, AntBody body, byte mode, byte state)> fr, string title)
        {
            const int Cell = 220, Cols = 6;
            int rows = Math.Max(1, (fr.Count + Cols - 1) / Cols);
            var img = new Img(Cols * Cell, rows * Cell * 2 + 30, 0x1a1a1a);
            img.Text(6, 6, title, 0xffffff, 2);
            for (int k = 0; k < fr.Count; k++)
            {
                var (j, b, md, st) = fr[k];
                int ox = (k % Cols) * Cell, oy = 30 + (k / Cols) * Cell * 2;
                // Blick von oben (gegen b.up) und von der Seite
                float3 up = b.up;
                float3 fwd = math.normalizesafe(b.head - b.gaster, new float3(0, 0, 1));
                float3 side = math.normalizesafe(math.cross(up, fwd), new float3(1, 0, 0));
                float3 center = b.thorax;
                const float Sc = 450f; // px je cm
                for (int view = 0; view < 2; view++)
                {
                    int vy = oy + view * Cell;
                    img.Rect(ox + 2, vy + 2, Cell - 4, Cell - 4, 0x333333);
                    (int, int) Pt(float3 p)
                    {
                        float3 d = p - center;
                        float u = math.dot(d, fwd), w = view == 0 ? math.dot(d, side) : -math.dot(d, up);
                        return (ox + Cell / 2 + (int)(w * Sc), vy + Cell / 2 - (int)(u * Sc));
                    }
                    if (view == 1)
                    {
                        // Seitenansicht: Bodenlinie
                        var (gx0, gy0) = Pt(center - up * AntShape.Ride + fwd * 0.25f);
                        var (gx1, gy1) = Pt(center - up * AntShape.Ride - fwd * 0.25f);
                        img.Line(gx0, gy0, gx1, gy1, 0x806040);
                    }
                    void L(float3 a, float3 c, uint col)
                    {
                        var (x0, y0) = Pt(a); var (x1, y1) = Pt(c);
                        img.Line(x0, y0, x1, y1, col); img.Line(x0 + 1, y0, x1 + 1, y1, col);
                    }
                    for (int leg = 0; leg < RigLayout.Legs; leg++)
                    {
                        uint col = RigLayout.Tripod(leg) == 0 ? 0xd08040u : 0x40a0d0u;
                        L(j[leg * 3], j[leg * 3 + 1], col);
                        L(j[leg * 3 + 1], j[leg * 3 + 2], col);
                        var (fx, fy) = Pt(j[leg * 3 + 2]);
                        img.Fill(fx - 2, fy - 2, 5, 5, col);
                    }
                    for (int s = 0; s < 2; s++)
                    {
                        int a0 = RigLayout.Legs * 3 + s * 3;
                        L(j[a0], j[a0 + 1], 0xe0e060);
                        L(j[a0 + 1], j[a0 + 2], 0xe0e060);
                    }
                    if (b.act != FoodRole.None && b.act != FoodRole.Groomed) Blob(img, Pt(b.contact), 8, 0xff8020); // Ziel: Kopf der Partnerin / Larve / Tropfen
                    Blob(img, Pt(b.gaster), (int)(26 * (1f + 0.3f * b.fill)), 0xb0b0b0);
                    Blob(img, Pt(b.thorax), 15, 0xd0d0d0);
                    Blob(img, Pt(b.head), 19, 0xffffff);
                }
                string label = (md switch { 0 => "LAUFEN", 1 => "STOPP", 2 => "PUTZEN", 3 => "BEGEGNUNG", 5 => b.act == FoodRole.Donor ? "GIBT FUTTER" : "BETTELT", 6 => "TRINKT", 7 => "FUETTERT LARVE", 8 => b.act == FoodRole.Groomer ? "PUTZT ANDERE" : "WIRD GEPUTZT", _ => "STEHT" }) + (st == AntState.Carry ? " +KORN" : "");
                img.Text(ox + 8, oy + 8, label, 0xffffff, 1);
            }
            return img;
        }

        static void Blob(Img img, (int x, int y) c, int r, uint col)
        {
            for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++)
                if (dx * dx + dy * dy <= r * r) img.Set(c.x + dx, c.y + dy, col);
        }
    }
}
