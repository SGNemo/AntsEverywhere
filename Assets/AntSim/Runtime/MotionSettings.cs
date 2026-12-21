using System;
using UnityEngine;

namespace AntSim
{
    /// <summary>
    /// Einstellungen der Bewegungsschicht: wie Ameisen laufen, anhalten, tasten, sich putzen und begegnen (Gang),
    /// und wie ihr Körper, ihre Beine und Fühler sich bewegen (Körper). Werte aus der Lauf-Recherche, siehe AntMotion.cs.
    /// </summary>
    [Serializable]
    public class MotionSettings
    {
        [Header("Gang (wirkt auf die Simulation)")]
        [Tooltip("Aus = Ameisen laufen gleichmäßig wie früher")] public bool enabled = true;
        [Tooltip("typische Dauer einer Laufphase in s (Median, log-normal; Temnothorax 8–10 s)")] public float walkBout = 6f;
        [Tooltip("typische Dauer eines Stopps in s (Median; meist unter 1 s): Fühler tasten, Kopf schwenkt")] public float stopTime = 0.7f;
        [Tooltip("Anteil der Stopps, die eine Putzpause werden (Putzen ≈ 5 % der Zeit)")] public float groomShare = 0.12f;
        [Tooltip("typische Dauer einer Putzpause in s")] public float groomTime = 4f;
        [Tooltip("Begegnungen je s und Nachbarin im 4-mm-Umkreis")] public float meetRate = 0.025f;
        [Tooltip("typische Dauer einer Begegnung (Betrillern mit den Fühlern) in s")] public float meetTime = 1f;
        [Tooltip("Trägerinnen halten so viel seltener an (Faktor auf die Laufphase)")] public float carryFocus = 2.5f;
        [Tooltip("Ruhende: Laufphasen so viel kürzer")] public float restSlow = 3f;
        [Tooltip("Ruhende: typische Dauer einer Pause in s (sehr schief: oft Sekunden, manchmal Minuten)")] public float restPause = 20f;
        [Tooltip("Tempo schwankt beim Laufen so stark (0 = gleichmäßig)")] public float speedJitter = 0.3f;
        [Tooltip("Beim Wiederanlaufen so viele s Beschleunigung")] public float rampTime = 0.15f;
        [Tooltip("draußen auf der Oberfläche so viel schneller als im Gang (L. niger draußen 25–45 mm/s, im Gang ~8 mm/s)")] public float surfaceSpeed = 4f;
        [Tooltip("im Nest so viel schneller als die Grund-Geschwindigkeit (Ziel: Median ~7 mm/s in Gängen)")] public float nestSpeed = 1.3f;
        [Tooltip("höchstens so viel schneller nach Pausen (Ausgleich für den Durchsatz)")] public float maxBoost = 1.25f;
        [Tooltip("1 = Pausen werden durch schnelleres Laufen ausgeglichen, der Grab-Durchsatz bleibt gleich")] public bool keepThroughput = true;

        [Header("Körper (nur Darstellung)")]
        [Tooltip("Schlängeln beim Laufen: seitlicher Ausschlag in cm")] public float meander = 0.03f;
        [Tooltip("Schlängeln: Wellenlänge in cm Laufweg")] public float meanderWave = 0.9f;
        [Tooltip("Zufälliges seitliches Abweichen in cm")] public float wander = 0.025f;
        [Tooltip("wie schnell der Kopf dem Weg folgt (1/s)")] public float follow = 14f;
        [Tooltip("(alt, ungenutzt) Schrittlänge in Körperlängen")] public float strideBodyLengths = 0.8f;
        [Tooltip("höchste sichtbare Schrittfrequenz in Hz (echte L. niger bis 19 Hz; darüber flimmert es bei 60 Bildern/s)")] public float maxStepHz = 12f;
        [Tooltip("Fühler-Schwingen beim Laufen in Hz")] public float antennaHz = 3f;
        [Tooltip("Fühler-Schwingen beim Stopp/Tasten in Hz")] public float antennaSearchHz = 5f;
        [Tooltip("Ameisen schieben sich gegenseitig weg (0 = durchdringen)")] public float bodyPush = 0.6f;
        [Tooltip("Details (Beine, Fühler) nur bis zu dieser Kamera-Entfernung in cm")] public float detailDistance = 14f;
        [Tooltip("höchstens so viele Ameisen mit Beinen und Fühlern")] public int maxDetailed = 1500;
    }
}
