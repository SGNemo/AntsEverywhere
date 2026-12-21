using System;

namespace ColonyLab
{
    /// <summary>
    /// Automatische Musterprüfung. Grobe, absichtlich einfache Regeln – sie sollen „nur ein Loch“, Krater,
    /// unsichtbare Nester usw. sofort erkennbar machen, nicht ein echtes Nest bewerten.
    /// Kürzel in [] sind stabil (für Skripte/grep), der Text ist für Menschen.
    /// Grobe Zielwerte Lasius niger (Labor, Glas-Formicarium): Gänge ~2–4 mm breit, Kammern ~1–2 cm breit und
    /// flach, mehrere Äste und Gang-Enden, Nest wächst in die Tiefe, offene Fläche nur am Eingang.
    /// </summary>
    public static class Patterns
    {
        public static void Judge(Metrics m)
        {
            var f = m.Flags;
            if (m.NestVolume < 300)
            {
                f.Add("[ZU_FRUEH] Noch zu wenig gegraben für eine Bewertung.");
                return;
            }
            if (m.OpenArea > 1.5 || m.CraterArea > 4)
                f.Add($"[KRATER] Nest auf {m.OpenArea:F1} cm² nach oben offen ({m.OpenToSky:P0} des Volumens), Oberfläche auf {m.CraterArea:F1} cm² eingesunken (Eingang allein: ~0,3 cm²).");
            if (m.WideFraction > 0.5 && m.Tips <= 2)
                f.Add($"[EIN_LOCH] {m.WideFraction:P0} des Volumens ist weiter Hohlraum (≥ 6 mm), nur {m.Tips} Gang-Ende(n) – eher ein Loch als Gänge.");
            if (m.MedianWidth > 5)
                f.Add($"[ZU_BREIT] Lichte Weite im Mittel {m.MedianWidth:F1} mm breit (Ziel ~2–4 mm).");
            if (m.NestVolume > 2000 && m.MaxBranches <= 1)
                f.Add("[UNVERZWEIGT] Nur ein durchgehender Schacht, keine Verzweigung.");
            if (m.NestVolume > 3000 && m.MaxDepth < 25)
                f.Add($"[FLACH] Tiefster Punkt nur {m.MaxDepth:F0} mm unter der Oberfläche.");
            if (m.GlassFraction < 0.15)
                f.Add($"[UNSICHTBAR] Nur {m.GlassFraction:P0} des Nests liegt an einer Scheibe – von außen kaum zu sehen.");
            if (m.Unreachable > 0.2)
                f.Add($"[VERSCHUETTET] {m.Unreachable:P0} des Hohlraums ist vom Eingang abgeschnitten.");
            if (m.NestVolume > 5000 && m.ChamberCount == 0)
                f.Add("[KEINE_KAMMERN] Keine Kammer erkannt (waagrecht ≥ 8 mm weit, ≥ 4 mm hoch, ≥ 80 mm³) – nur Gänge.");
            if (m.Colony.TryGetValue("trapped", out long trapped) && m.ActiveAnts > 0 && trapped > 0.05 * m.ActiveAnts)
                f.Add($"[EINGESPERRT] {trapped} Ameisen ({(double)trapped / m.ActiveAnts:P0}) sitzen im Nest ohne Weg nach draußen.");
            if (m.NestVolume > 3000 && m.OffGlass < 0.2)
                f.Add($"[ALLES_AM_GLAS] Nur {m.OffGlass:P0} des Nests liegt weiter als 5 mm hinter einer Scheibe – im echten Nest liegt das meiste innen.");
            if (m.ChamberCount >= 4 && ((m.ChamberVolCV < 0.3 && m.ChamberAspectCV < 0.2) || (m.ChamberHeightSpread < 1.0 && m.ChamberThickSpread < 1.5)))
                f.Add($"[KAMMERN_GLEICH] {m.ChamberCount} Kammern fast gleich geformt (Höhe ±{m.ChamberHeightSpread:F1} mm, Dicke ±{m.ChamberThickSpread:F1} mm, Volumen-Streuung {m.ChamberVolCV:P0}, am Glas {m.ChambersAtGlass:P0}).");
            if (m.ActiveAnts >= 50 && m.DigSites > 0 && m.LargestSiteShare > 0.7 && m.DigSites <= 2)
                f.Add($"[EINE_GRABSTELLE] {m.LargestSiteShare:P0} des frischen Grabdufts an einer Stelle ({m.DigSites} aktive Grabstelle(n)) – es wird fast nur an einem Ort gegraben.");
            if (m.MedianWidth >= 2 && m.MedianWidth <= 5 && m.Tips >= 3 && m.OpenArea <= 1.5)
                f.Add($"[GAENGE_OK] Gänge ~{m.MedianWidth:F1} mm breit, {m.Tips} Gang-Enden, bis zu {m.MaxBranches} Äste nebeneinander.");
        }

        public static bool IsProblem(string flag) => !flag.StartsWith("[GAENGE_OK]") && !flag.StartsWith("[ZU_FRUEH]");
    }
}
