using UnityEngine;

namespace AntSim
{
    /// <summary>
    /// Einfaches Bedienfeld (Unity IMGUI) plus Maus- und Tastatursteuerung der Kamera.
    /// IMGUI funktioniert unabhängig davon, welches Eingabesystem im Projekt aktiv ist.
    /// </summary>
    public class AntHud : MonoBehaviour
    {
        AntSimulation sim;
        TerrariumCamera cam;
        Rect panel = new Rect(10, 10, 360, 10);
        bool showHelp = true;
        bool collapsed;
        float fps;
        int antCountSetting;
        int cutDepth;
        string lastAction = "";
        GUIStyle small, title;

        static readonly float[] Speeds = { 1f, 10f, 50f, 100f };
        static readonly string[] SpeedLabels = { "1×", "10×", "50×", "100×" };

        void Start()
        {
            sim = GetComponent<AntSimulation>();
            antCountSetting = sim.antSettings.antCount;
        }

        void Update()
        {
            if (Time.unscaledDeltaTime > 0f)
                fps = Mathf.Lerp(fps, 1f / Time.unscaledDeltaTime, 0.05f);
            if (cam == null && Camera.main != null) cam = Camera.main.GetComponent<TerrariumCamera>();
            if (cam != null && sim != null) sim.cut = new CutInfo { side = cam.Side, depth = cutDepth, topY = sim.SoilTop };
        }

        void OnGUI()
        {
            if (sim == null) return;
            if (small == null)
            {
                small = new GUIStyle(GUI.skin.label) { fontSize = 12, wordWrap = true };
                title = new GUIStyle(GUI.skin.label) { fontSize = 15, fontStyle = FontStyle.Bold };
            }

            panel = GUILayout.Window(4711, panel, DrawPanel, "AntsEverywhere – Physik-Prototyp", GUILayout.Width(360));
            HandleInput(Event.current);
        }

        void DrawPanel(int id)
        {
            if (GUILayout.Button(collapsed ? "Bedienfeld aufklappen" : "Bedienfeld einklappen")) collapsed = !collapsed;
            if (collapsed)
            {
                GUI.DragWindow();
                return;
            }

            // --- Zahlen ---
            GUILayout.Label(sim.ActiveAnts < sim.AntCount
                ? $"Ameisen: {sim.ActiveAnts} von {sim.AntCount} geschlüpft   (tragen gerade: {sim.CarryingAnts})"
                : $"Ameisen: {sim.AntCount}   (tragen gerade: {sim.CarryingAnts})", small);
            GUILayout.Label($"Körner gegraben: {sim.Dug}   abgelegt: {sim.Dropped}", small);
            GUILayout.Label($"Einstürze: {sim.Collapses}   Boden-Feuchte Ø: {sim.AverageMoisture * 100f:0}%", small);
            GUILayout.Label($"Nest fertig: {sim.NestProgress * 100f:0}% (Platz für {sim.ActiveAnts} Ameisen)   Kammern: {sim.Chambers}", small);
            GUILayout.Label(sim.ColonySummary, small);
            GUILayout.Label($"Simulierte Zeit: {FormatTime(sim.SimulatedSeconds)}   Nest-Nummer: {sim.RandomSeedUsed}", small);
            GUILayout.Label($"FPS: {fps:0}   Rechenzeit: {sim.SimMilliseconds:0.0} ms   Tempo: {sim.EffectiveSpeed:0}×", small);

            // --- Zeit ---
            GUILayout.Space(6);
            GUILayout.Label("Zeit", title);
            GUILayout.BeginHorizontal();
            if (GUILayout.Toggle(sim.paused, "Pause", "Button")) sim.paused = true; else if (sim.paused) sim.paused = false;
            for (int i = 0; i < Speeds.Length; i++)
            {
                bool on = !sim.paused && Mathf.Approximately(sim.timeScale, Speeds[i]);
                if (GUILayout.Toggle(on, SpeedLabels[i], "Button") && !on)
                {
                    sim.timeScale = Speeds[i];
                    sim.paused = false;
                }
            }
            GUILayout.EndHorizontal();

            // --- Ansicht ---
            GUILayout.Space(6);
            GUILayout.Label("Ansicht", title);
            if (cam != null)
            {
                GUILayout.BeginHorizontal();
                for (int s = 0; s < 5; s++)
                {
                    if (GUILayout.Toggle(cam.Side == s, $"{s + 1} {TerrariumCamera.SideNames[s]}", "Button") && cam.Side != s)
                    {
                        if (s == 4) cam.SnapToTop(); else cam.SnapToSide(s);
                    }
                }
                GUILayout.EndHorizontal();
            }
            sim.showPheromones = GUILayout.Toggle(sim.showPheromones, " Duftspuren zeigen (P)   blau = Weg, orange = Grabstelle, grün = Futterspur");
            sim.xray = GUILayout.Toggle(sim.xray, " Röntgen (X): nur Gänge und Kammern, Erde ausgeblendet");
            if (sim.xray) GUILayout.Label("   Farbe = Tiefe: orange flach, grün mittel, blau tief.  Ameisen weiß, Brut rosa", small);
            bool sh = GUILayout.Toggle(sim.shadows, " Schatten");
            if (sh != sim.shadows) sim.SetShadows(sh);
            var look = cam != null ? cam.GetComponent<SimLook>() : null;
            if (look != null) look.depthOfField = GUILayout.Toggle(look.depthOfField, " Makro-Unschärfe (scharf ist die Bildmitte)");

            bool fromTop = cam != null && cam.Side == 4;
            int maxCut = fromTop ? sim.SoilTop - 1 : Mathf.Max(sim.Grid.size.x, sim.Grid.size.z) - 2;
            cutDepth = Mathf.Min(cutDepth, maxCut);
            GUILayout.Label(fromTop
                ? $"Schnitt von oben: {cutDepth * sim.Grid.cell:0.0} cm unter der Erdoberfläche"
                : $"Schnitt (Blick ins Innere): {cutDepth * sim.Grid.cell:0.0} cm von der Scheibe", small);
            cutDepth = Mathf.RoundToInt(GUILayout.HorizontalSlider(cutDepth, 0, maxCut));

            // --- Boden ---
            GUILayout.Space(6);
            GUILayout.Label("Boden", title);
            GUILayout.BeginHorizontal();
            if (GUILayout.Button("Gießen (Mitte)")) { sim.WaterCenter(); lastAction = "Gegossen."; }
            if (GUILayout.Button("Austrocknen")) { sim.DryOut(); lastAction = "Boden ausgetrocknet – Gänge können einstürzen."; }
            GUILayout.EndHorizontal();
            GUILayout.Label("Shift + Linksklick auf die Erde: dort gießen", small);

            // --- Kolonie ---
            GUILayout.Space(6);
            GUILayout.Label("Neustart", title);
            GUILayout.Label(sim.antSettings.colonyGrows ? $"Koloniegröße (Ziel): {antCountSetting}" : $"Anzahl Ameisen: {antCountSetting}", small);
            antCountSetting = Mathf.RoundToInt(GUILayout.HorizontalSlider(antCountSetting, 10, 10000) / 10f) * 10;
            sim.antSettings.colonyGrows = GUILayout.Toggle(sim.antSettings.colonyGrows,
                $" Kolonie wächst (Start mit {sim.antSettings.startWorkers}, Bau in Stufen)");
            if (GUILayout.Button("Terrarium neu starten"))
            {
                sim.antSettings.antCount = antCountSetting;
                sim.Restart();
                lastAction = $"Neu gestartet mit {antCountSetting} Ameisen.";
            }

            if (!string.IsNullOrEmpty(lastAction)) GUILayout.Label(lastAction, small);

            GUILayout.Space(6);
            showHelp = GUILayout.Toggle(showHelp, " Hilfe anzeigen (H)");
            if (showHelp)
            {
                GUILayout.Label(
                    "Maus: rechte Taste ziehen = drehen, linke Taste ziehen (neben dem Feld) = drehen, " +
                    "Mausrad = zoomen, mittlere Taste ziehen = verschieben.\n" +
                    "Tasten: 1-4 = Seite wählen, 5 = von oben (Schnitt-Regler = waagerechter Schnitt), Pfeil links/rechts = nächste Seite, Pfeil hoch/runter = kippen, P = Duftspuren, X = Röntgen, " +
                    "Leertaste = Pause, +/- = schneller/langsamer, R = Ansicht zurücksetzen.", small);
            }

            GUI.DragWindow();
        }

        void HandleInput(Event e)
        {
            if (cam == null) return;
            bool overPanel = panel.Contains(e.mousePosition);

            switch (e.type)
            {
                case EventType.MouseDrag:
                    if (overPanel || GUIUtility.hotControl != 0) break;
                    if (e.button == 0 || e.button == 1)
                    {
                        cam.Rotate(e.delta.x * 0.3f, e.delta.y * 0.3f);
                        e.Use();
                    }
                    else if (e.button == 2)
                    {
                        float s = cam.distance * 0.0015f;
                        cam.Pan(cam.transform.TransformDirection(new Vector3(-e.delta.x * s, e.delta.y * s, 0f)));
                        e.Use();
                    }
                    break;

                case EventType.ScrollWheel:
                    if (overPanel) break;
                    cam.Zoom(1f + e.delta.y * 0.04f);
                    e.Use();
                    break;

                case EventType.MouseDown:
                    if (!overPanel && e.button == 0 && e.shift)
                    {
                        // GUI-Koordinaten (y nach unten) in Bildschirm-Koordinaten (y nach oben) umrechnen
                        var mp = new Vector3(e.mousePosition.x, Screen.height - e.mousePosition.y, 0f);
                        var camera = cam.GetComponent<Camera>();
                        if (sim.RaycastSoil(camera.ScreenPointToRay(mp), out var hit))
                        {
                            sim.WaterAt(hit.x, hit.z);
                            lastAction = "Gegossen.";
                        }
                        e.Use();
                    }
                    break;

                case EventType.KeyDown:
                    if (GUIUtility.keyboardControl != 0) break;
                    switch (e.keyCode)
                    {
                        case KeyCode.Alpha1: case KeyCode.Keypad1: cam.SnapToSide(0); break;
                        case KeyCode.Alpha2: case KeyCode.Keypad2: cam.SnapToSide(1); break;
                        case KeyCode.Alpha3: case KeyCode.Keypad3: cam.SnapToSide(2); break;
                        case KeyCode.Alpha4: case KeyCode.Keypad4: cam.SnapToSide(3); break;
                        case KeyCode.Alpha5: case KeyCode.Keypad5: cam.SnapToTop(); break;
                        case KeyCode.LeftArrow: cam.SnapToSide((cam.HorizontalSide + 3) % 4); break;
                        case KeyCode.RightArrow: cam.SnapToSide((cam.HorizontalSide + 1) % 4); break;
                        case KeyCode.UpArrow: cam.Rotate(0f, 10f); break;
                        case KeyCode.DownArrow: cam.Rotate(0f, -10f); break;
                        case KeyCode.P: sim.showPheromones = !sim.showPheromones; break;
                        case KeyCode.X: sim.xray = !sim.xray; break;
                        case KeyCode.H: showHelp = !showHelp; break;
                        case KeyCode.Space: sim.paused = !sim.paused; break;
                        case KeyCode.Plus: case KeyCode.KeypadPlus: case KeyCode.Equals: ChangeSpeed(+1); break;
                        case KeyCode.Minus: case KeyCode.KeypadMinus: ChangeSpeed(-1); break;
                        case KeyCode.R:
                            var s = sim.soilSettings;
                            cam.ResetView(new Vector3(0f, s.sizeY * s.cellSize * 0.45f, 0f),
                                Mathf.Max(s.sizeX, s.sizeY) * s.cellSize * 2.2f);
                            break;
                        default: return;
                    }
                    e.Use();
                    break;
            }
        }

        void ChangeSpeed(int dir)
        {
            int idx = 0;
            for (int i = 0; i < Speeds.Length; i++)
                if (Mathf.Approximately(sim.timeScale, Speeds[i])) idx = i;
            idx = Mathf.Clamp(idx + dir, 0, Speeds.Length - 1);
            sim.timeScale = Speeds[idx];
        }

        static string FormatTime(double seconds)
        {
            var ts = System.TimeSpan.FromSeconds(seconds);
            if (ts.TotalHours >= 1) return $"{(int)ts.TotalHours} h {ts.Minutes:00} min";
            return $"{ts.Minutes} min {ts.Seconds:00} s";
        }
    }
}
