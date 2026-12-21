// Portiert aus Assets/AntSim/Runtime/MotionSettings.cs (bitgleich, siehe SimCore/PORTING.md).
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    /// Ernährung: Kropf, Hunger, Futterstelle, Mund-zu-Mund-Füttern (Trophallaxis), Larven/Königin füttern, gegenseitiges
    /// Putzen. Zahlen aus der Recherche (Abschnitt "Futter teilen" im Recherche-Doc), siehe Nutrition.h.
    /// (In C# hinter MotionSettings definiert; hier davor, weil MotionSettings sie als Wert enthält.)
    struct FoodSettings
    {
        bool enabled = true;            // Aus = kein Hunger, kein Teilen
        float cropCapacity = 0.6f;      // Kropf einer Arbeiterin in µl; wächst mit Körpergröße³
        float drinkRate = 0.01f;        // Trinken an der Futterstelle in µl/s
        float shareRate = 0.006f;       // Fluss beim Mund-zu-Mund-Füttern in µl/s
        float minShareTime = 5.0f;      // ein Futter-Teilen dauert mindestens so viele s
        float hungerTime = 2400.0f;     // Zeitraffer: nach so vielen s ist eine satte Arbeiterin ohne Futter hungrig
        float queenHungerTime = 7200.0f;// dasselbe für die Königin
        float digestRate = 0.01f;       // so viel ihres Kropfs (Anteil je s) verdaut eine Ameise höchstens für sich selbst
        float ownNeed = 0.3f;           // so viel Kropf (Anteil) füllt den eigenen Vorrat von leer auf satt
        float begThreshold = 0.55f;     // unter diesem Vorrat (0..1) bettelt eine Ameise Nestgenossinnen an
        float solicitRate = 0.4f;       // Betteln: Chance je s, dass eine Nachbarin mit vollerem Kropf darauf eingeht
        float giveFed = 0.25f;          // satte Bettlerin: die Geberin gibt so viel ihres Kropfs ab
        float giveStarved = 0.85f;      // ausgehungerte Bettlerin: so viel (fast alles)
        float larvaHungerTime = 400.0f; // Zeitraffer: so lange bleibt eine Larve ohne Futter satt (s)
        float larvaMeal = 0.05f;        // eine Mahlzeit für eine Larve in µl
        float larvaNeed = 0.08f;        // so viel µl machen eine Larve von hungrig zu satt
        float larvaFeedTime = 6.0f;     // Larve füttern dauert etwa so viele s
        float larvaFeedRate = 0.3f;     // Amme mit Futter neben einer hungrigen Larve: Chance je s, sie zu füttern
        float starveSlow = 0.4f;        // ausgehungerte Ameisen (Vorrat unter 0,2) laufen bis zu so viel langsamer
        float sourceX = 0.8f;           // Futterstelle: Lage als Anteil der Breite (0..1)
        float sourceZ = 0.35f;          // Futterstelle: Lage als Anteil der Tiefe (0 = vorne an der Scheibe, 1 = hinten)
        float sourceVolume = 60.0f;     // Futterstelle: so viele µl, 0 = keine
        float refillTime = 600.0f;      // Futterstelle wird alle so viele s wieder aufgefüllt
        float sourceRadius = 2.5f;      // Futterstelle: Radius in Zellen (mm)
        float allogroomRate = 0.004f;   // Ruhende putzen eine Nachbarin mit dieser Chance je s
        float allogroomTime = 8.0f;     // typische Dauer des Putzens einer Nestgenossin in s
        float contactCells = 2.0f;      // Köpfe gelten in diesem Abstand (Zellen = mm) als in Reichweite
    };

    /// Einstellungen der Bewegungsschicht: wie Ameisen laufen, anhalten, tasten, sich putzen und begegnen (Gang),
    /// und wie ihr Körper, ihre Beine und Fühler sich bewegen (Körper). Werte aus der Lauf-Recherche, siehe AntMotion.h.
    struct MotionSettings
    {
        // ---- Gang (wirkt auf die Simulation)
        bool enabled = true;            // Aus = Ameisen laufen gleichmäßig wie früher
        float walkBout = 6.0f;          // typische Dauer einer Laufphase in s (Median, log-normal)
        float stopTime = 0.7f;          // typische Dauer eines Stopps in s (Median; meist unter 1 s)
        float groomShare = 0.12f;       // Anteil der Stopps, die eine Putzpause werden
        float groomTime = 4.0f;         // typische Dauer einer Putzpause in s
        float meetRate = 0.025f;        // Begegnungen je s und Nachbarin im 4-mm-Umkreis
        float meetTime = 1.0f;          // typische Dauer einer Begegnung (Betrillern mit den Fühlern) in s
        float carryFocus = 2.5f;        // Trägerinnen halten so viel seltener an (Faktor auf die Laufphase)
        float restSlow = 3.0f;          // Ruhende: Laufphasen so viel kürzer
        float restPause = 20.0f;        // Ruhende: typische Dauer einer Pause in s
        float speedJitter = 0.3f;       // Tempo schwankt beim Laufen so stark (0 = gleichmäßig)
        float rampTime = 0.15f;         // Beim Wiederanlaufen so viele s Beschleunigung
        float surfaceSpeed = 4.0f;      // draußen auf der Oberfläche so viel schneller als im Gang
        float nestSpeed = 2.0f;         // im Nest so viel schneller als die Grund-Geschwindigkeit
        float maxBoost = 1.25f;         // höchstens so viel schneller nach Pausen (Ausgleich für den Durchsatz)
        bool keepThroughput = true;     // Pausen werden durch schnelleres Laufen ausgeglichen
        bool tempSpeed = true;          // Tempo folgt der Temperatur (Studien-Dokument: ×1,33 von 20 auf 25 °C, L. flavus)
        float tempQ10 = 1.77f;          // Tempo-Faktor je +10 °C
        float tempRef = 22.0f;          // bei dieser Temperatur gilt das eingestellte Tempo (°C; so wurde es abgeglichen)
        float tempMin = 5.0f;           // darunter wird nicht langsamer gerechnet (°C, Kältestarre nicht nachgebildet)
        float tempMax = 35.0f;          // darüber nicht schneller (°C)
        // ---- Verkehr im Gang (wirkt auf die Simulation): Platz je Gangstelle = Gangbreite / Körperbreite
        bool traffic = true;            // Aus = Ameisen drängen sich ohne Rücksicht durch enge Gänge
        float laneAir = 5.0f;           // so viele freie Nachbarzellen (von 26) braucht eine Ameise als Spur
        float trafficAvoid = 1.2f;      // je Ameise über der Kapazität wird ein Schritt dorthin so viel unwahrscheinlicher (exp)
        float trafficWait = 0.6f;       // Chance, vor einem vollen Gangstück zu warten statt sich hineinzudrängen

        // ---- Körper (nur Darstellung)
        float meander = 0.03f;          // Schlängeln beim Laufen: seitlicher Ausschlag in cm
        float meanderWave = 0.9f;       // Schlängeln: Wellenlänge in cm Laufweg
        float wander = 0.025f;          // Zufälliges seitliches Abweichen in cm
        float follow = 14.0f;           // wie schnell der Kopf dem Weg folgt (1/s)
        float strideBodyLengths = 0.8f; // (alt, ungenutzt) Schrittlänge in Körperlängen
        float maxStepHz = 12.0f;        // höchste sichtbare Schrittfrequenz in Hz
        float antennaHz = 3.0f;         // Fühler-Schwingen beim Laufen in Hz
        float antennaSearchHz = 5.0f;   // Fühler-Schwingen beim Stopp/Tasten in Hz
        float bodyPush = 0.6f;          // Ameisen schieben sich gegenseitig weg (0 = durchdringen)
        float detailDistance = 14.0f;   // Details (Beine, Fühler) nur bis zu dieser Kamera-Entfernung in cm
        int maxDetailed = 1500;         // höchstens so viele Ameisen mit Beinen und Fühlern
        int collideIterations = 3;      // Körper-Kollision: Durchläufe je Bild (Ameise–Ameise, Sand, Glas, Brut); 0 = aus
        float collideSoft = 0.8f;       // Anteil der Überlappung zweier Ameisen, den jede je Durchlauf auflöst (0,5 = je zur Hälfte)

        // ---- Futter, Teilen, Putzen (wirkt auf die Simulation)
        FoodSettings food;              // C#: new FoodSettings() (Referenz) – hier als Wert; Zeiger: &settings.food
    };
}
