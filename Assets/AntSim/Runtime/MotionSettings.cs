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
        [Tooltip("im Nest so viel schneller als die Grund-Geschwindigkeit (Ziel: Median ~7 mm/s in Gängen)")] public float nestSpeed = 2f;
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

        [Header("Futter, Teilen, Putzen (wirkt auf die Simulation)")]
        public FoodSettings food = new FoodSettings();
    }

    /// <summary>
    /// Ernährung: Kropf, Hunger, Futterstelle, Mund-zu-Mund-Füttern (Trophallaxis), Larven/Königin füttern, gegenseitiges
    /// Putzen. Zahlen aus der Recherche (Abschnitt "Futter teilen" im Recherche-Doc), siehe Nutrition.cs.
    /// </summary>
    [Serializable]
    public class FoodSettings
    {
        [Tooltip("Aus = kein Hunger, kein Teilen")] public bool enabled = true;
        [Tooltip("Kropf einer Arbeiterin in µl (L. niger nimmt 0,5–0,75 µl auf, Mailleux 2009); wächst mit Körpergröße³")] public float cropCapacity = 0.6f;
        [Tooltip("Trinken an der Futterstelle in µl/s (Mailleux 2009: ~0,5 µl in ~50 s)")] public float drinkRate = 0.01f;
        [Tooltip("Fluss beim Mund-zu-Mund-Füttern in µl/s (Annahme)")] public float shareRate = 0.006f;
        [Tooltip("ein Futter-Teilen dauert mindestens so viele s (Planckaert 2019 zählt Kontakte > 5 s)")] public float minShareTime = 5f;
        [Tooltip("Zeitraffer: nach so vielen s ist eine satte Arbeiterin ohne Futter hungrig (Vorrat leer)")] public float hungerTime = 2400f;
        [Tooltip("Zeitraffer: dasselbe für die Königin (große Reserven für die Gründung)")] public float queenHungerTime = 7200f;
        [Tooltip("so viel ihres Kropfs (Anteil je s) verdaut eine Ameise höchstens für sich selbst")] public float digestRate = 0.01f;
        [Tooltip("so viel Kropf (Anteil) füllt den eigenen Vorrat von leer auf satt")] public float ownNeed = 0.3f;
        [Tooltip("unter diesem Vorrat (0..1) bettelt eine Ameise Nestgenossinnen an")] public float begThreshold = 0.55f;
        [Tooltip("Betteln: Chance je s, dass eine Nachbarin mit vollerem Kropf darauf eingeht")] public float solicitRate = 0.4f;
        [Tooltip("satte Bettlerin: die Geberin gibt so viel ihres Kropfs ab (unter einem Drittel)")] public float giveFed = 0.25f;
        [Tooltip("ausgehungerte Bettlerin: so viel (fast alles)")] public float giveStarved = 0.85f;
        [Tooltip("Zeitraffer: so lange bleibt eine Larve ohne Futter satt (s)")] public float larvaHungerTime = 400f;
        [Tooltip("eine Mahlzeit für eine Larve in µl")] public float larvaMeal = 0.05f;
        [Tooltip("so viel µl machen eine Larve von hungrig zu satt")] public float larvaNeed = 0.08f;
        [Tooltip("Larve füttern dauert etwa so viele s")] public float larvaFeedTime = 6f;
        [Tooltip("Amme mit Futter neben einer hungrigen Larve: Chance je s, sie zu füttern")] public float larvaFeedRate = 0.3f;
        [Tooltip("ausgehungerte Ameisen (Vorrat unter 0,2) laufen bis zu so viel langsamer (0 = gar nicht)")] public float starveSlow = 0.4f;
        [Tooltip("Futterstelle (Honigtropfen) auf der Oberfläche: Lage als Anteil der Breite (0..1)")] public float sourceX = 0.8f;
        [Tooltip("Futterstelle: Lage als Anteil der Tiefe (0 = vorne an der Scheibe, 1 = hinten)")] public float sourceZ = 0.35f;
        [Tooltip("Futterstelle: so viele µl, 0 = keine")] public float sourceVolume = 20f;
        [Tooltip("Futterstelle wird alle so viele s wieder aufgefüllt (später füttert der Spieler)")] public float refillTime = 600f;
        [Tooltip("Futterstelle: Radius in Zellen (mm)")] public float sourceRadius = 2.5f;
        [Tooltip("Ruhende putzen eine Nachbarin mit dieser Chance je s")] public float allogroomRate = 0.004f;
        [Tooltip("typische Dauer des Putzens einer Nestgenossin in s")] public float allogroomTime = 8f;
        [Tooltip("Köpfe gelten in diesem Abstand (Zellen = mm) als in Reichweite")] public float contactCells = 2f;
    }
}
