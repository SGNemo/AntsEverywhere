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
        float giveSpread = 2.6f;        // Futter weitergeben: Bereitschaft je Ameise lognormal mit dieser Streuung, fest fürs Leben (Planckaert 2019: 20 % leisten über 60 % der Übergaben), 0 = alle gleich
        float begFed = 0.03f;           // so oft betteln und füttern Satte im Vergleich zu einer Hungrigen (Annahme, an 2 bis 3 Gaben je Tier und Stunde gemessen)
        float giveEase = 0.05f;         // ... so oft willigt eine mittlere Ameise ein, wenn sie gefragt wird (Annahme)
        float giveKeep = 1.2f;          // ... und so voll behält die weniger fleißige Hälfte ihren Kropf (Anteil am üblichen), die fleißigsten 20 % geben bis 0,15 (Annahme)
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
        float allogroomRate = 0.0007f;  // Ruhende putzen eine Nachbarin mit dieser Chance je s (Zeitanteil wie früher mit 0,004 und 8 s)
        float allogroomTime = 40.0f;    // mittlere (Median) Dauer des Putzens einer Nestgenossin in s, ohne Unterbrechung (Annahme)
        float allogroomSpread = 1.22f;  // Streuung (Lognormal): jeder zehnte Vorgang dauert über 2 min (Lasius neglectus, Nat. Commun. 2023)
        float allogroomMax = 600.0f;    // höchstens so lange in s (Annahme)
        float contactCells = 2.0f;      // Köpfe gelten in diesem Abstand (Zellen = mm) als in Reichweite

        // ---- Energiebilanz nach dem Studien-Dokument (Abschnitt "Ernährung je Tier"), Kolonieuhr statt hungerTime
        bool bioOn = true;              // Aus = alter Zeitraffer-Hunger (hungerTime), sonst Joule, Fett, Wasser, Eiweiß
        float cropMax = 1.8f;           // Kropf höchstens so viele µl (gefüllt wird nur bis zum Wunschvolumen, AntBio)
        float refVolume = 0.77f;        // üblicher Kropf (µl): Bezug für "wie voll" (Wunschvolumen 0,64–0,90)
        float sugarEnergy = 5.6f;       // J je µl einer 1-molaren Zuckerlösung
        float restPower = 0.26f;        // Ruhestoffwechsel in J je Kolonietag bei 25 °C (3 µW)
        float walkFactor = 7.0f;        // Laufen kostet so viel mehr als Ruhe
        float walkDuty = 0.2f;          // Sim-Ameisen laufen fast ununterbrochen, echte nur einen Teil der Zeit: so viel der
                                        // Laufkosten wird gebucht (abgeglichen: hungernde Sammlerin stirbt nach 9–10 Tagen)
        float metabQ10 = 2.07f;         // Verbrauch je +10 °C
        float emptyThrottle = 0.333f;   // Innendienst mit leerem Kropf spart: Verbrauch auf diesen Anteil
        float fatInside = 8.0f;         // Fettreserve (J), bis zu der Innendienst-Tiere aufbauen
        float fatForager = 2.5f;        // dasselbe für Sammlerinnen
        float fatShed = 0.8f;           // Sammlerin mit mehr Fett als fatForager baut so viele J je Kolonietag ab (Annahme)
        float fatOldAge = 100.0f;       // Starttiere ab diesem Alter (Tage) sind schon Sammlerinnen: Fett wie nach 10 Gängen, voll 30 Tage später (Annahme)
        float proteinEnergy = 8.5f;     // J je mg Eiweiß, wenn Hungernde es verbrennen (17 J/mg, etwa halb verwertet; Annahme)
        float waterQ10 = 2.0f;          // Wasserverlust je +10 °C (Sättigungsdampfdruck verdoppelt sich etwa; bei 5 °C nur ein Viertel von 25 °C)
        float soilWetHum = 0.9f;        // ab dieser Feuchte am Ort lecken Tiere im Nest Wasser von der Kammerwand (Annahme) ...
        float soilDrink = 0.3f;         // ... so viel Wasserstand je Kolonietag bei ganz nasser Wand ...
        float soilDrinkTo = 0.8f;       // ... bis zu diesem Stand (voll macht nur die Wasserschale oder der Kropf)
        float insideTrips = 3.0f;       // bis zu so vielen Sammelgängen gilt ein Tier als Innendienst (spart mit leerem Kropf)
        float waterLoad = 0.5f;         // an der Wasserschale füllt eine Sammlerin den Kropf bis zu diesem Anteil des Wunschvolumens mit Wasser
        float fatGain = 1.0f;           // so viele J je Kolonietag baut ein Tier mit gut gefülltem Kropf als Fett auf (Annahme)
        float dryDays = 0.5f;           // Wasserhaushalt 1 → 0 in so vielen Kolonietagen in trockener Luft
        float nestDays = 20.0f;         // dasselbe in feuchter Nestluft
        float airDry = 0.5f;            // bis zu dieser rel. Luftfeuchte gilt die Luft als trocken (dryDays)
        float airHumid = 0.75f;         // ab dieser als feuchte Nestluft (nestDays); dazwischen geometrisch
        float waterPerUl = 1.33f;       // so viel Wasserhaushalt bringt 1 µl Getrunkenes (0,75 µl = voll)
        float cropDrink = 2.0f;         // Durstige nehmen bis zu so viele µl je Kolonietag aus dem eigenen Kropf auf (Flüssigfutter ist auch Wasser)
        float preyLoad = 0.3f;          // mg Eiweiß, die eine Sammlerin je Gang vom Beutestück abschneidet (Annahme)
        float preyTime = 20.0f;         // so viele s dauert das Abschneiden
        float preyChew = 600.0f;        // ein Beutestück, das niemand abnimmt, kaut die Trägerin im Nest in so vielen s klein, schluckt den Saft und trägt es nicht ewig umher (Annahme), 0 = aus
        float bigPreyTime = 240.0f;     // ... an Grille und Mehlwurm: durch den harten Panzer nagen und Saft lecken dauert Minuten (Annahme)
        float tapTime = 8.0f;           // so viele s dauert das Betasten einer Blattlaus
        float larvaDays = 3.0f;         // so viele Kolonietage bleibt eine satte Larve ohne Futter satt (gestoppte: 10×); 3 ergibt etwa 1 mg Eiweiß je Arbeiterin (Studien-Dokument)
        float larvaProtein = 0.16f;     // mg Eiweiß machen eine Larve von hungrig zu satt (1 mg je Arbeiterin über 9,5 Tage)
        float larvaBite = 0.1f;        // mg Eiweiß je Fütterung (wird mit book gebucht; so groß, dass Ammen im Zeitraffer nachkommen)
        float larvaSugarShare = 0.0f;   // Fütterung ohne Eiweiß (nur Kropfinhalt) zählt so viel wie ein Eiweißbissen: 0 = Zucker hält Larven nur am Leben, Wachstum nur aus Eiweiß (Studien-Dokument)
        float larvaSip = 0.0015f;       // µl Kropfinhalt je Fütterung (1,5 nl)
        float queenLickRate = 0.3f;    // je s: Eine Amme neben der Königin fängt an, sie zu belecken (Annahme, keine Zahl für Lasius niger gefunden)
        float lickTime = 8.0f;          // ein Stück Brut belecken dauert typisch so viele s (Median, Annahme)
        float larvaFeedBio = 11.0f;     // Larve füttern dauert so viele s (11 ± 2)
        float queenProteinFull = 0.5f;  // mg Eiweiß: Königin gilt als voll versorgt
        float queenFoundingUse = 0.85f; // ... während der Gründung nur dieser Anteil, den Rest zahlt die Körperreserve (angepasst: 13 bis 38 Larven nach dem 1. Winter)
        float queenProteinUse = 0.2f;   // mg Eiweiß je Kolonietag für Eier (Annahme)
        float pupaFluidFrom = 0.6f;     // Puppen geben im letzten Teil ihrer Zeit Flüssigkeit ab (ab diesem Anteil; ~6 Tage, Snir 2022)
        float pupaFluid = 0.002f;       // µl je Aufnahme (Annahme), Zucker 0,1 mol/l
        float pupaFluidProtein = 0.01f; // mg Eiweiß darin (Aminosäuren; Ammen geben es an junge Larven weiter)
        float pupaFluidRate = 0.05f;    // Amme neben einer späten Puppe: Chance je s, die Flüssigkeit aufzunehmen
    };

    /// Einstellungen der Bewegungsschicht: wie Ameisen laufen, anhalten, tasten, sich putzen und begegnen (Gang),
    /// und wie ihr Körper, ihre Beine und Fühler sich bewegen (Körper). Werte aus der Lauf-Recherche, siehe AntMotion.h.
    struct MotionSettings
    {
        // ---- Gang (wirkt auf die Simulation)
        bool enabled = true;            // Aus = Ameisen laufen gleichmäßig wie früher
        float walkBout = 9.0f;          // typische Dauer einer Laufphase in s (Median = geometrisches Mittel, log-normal; Doc 8–10 s)
        float stopTime = 0.7f;          // typische Dauer eines Stopps in s (Median; meist unter 0,8 s, im Mittel 1,3 s wie im Doc)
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
        float nestSpeed = 1.0f;         // im Gang: Grund-Geschwindigkeit 8 mm/s (Studien-Dokument: ruhig 7–8 mm/s; 2 war das Alarmtempo)
        float maxBoost = 1.25f;         // höchstens so viel schneller nach Pausen (Ausgleich für den Durchsatz)
        bool keepThroughput = true;     // Pausen werden durch schnelleres Laufen ausgeglichen
        bool tempSpeed = true;          // Tempo folgt der Temperatur (Studien-Dokument: ×1,33 von 20 auf 25 °C, L. flavus)
        float tempQ10 = 1.77f;          // Tempo-Faktor je +10 °C
        float tempRef = 22.0f;          // bei dieser Temperatur gilt das eingestellte Tempo (°C; so wurde es abgeglichen)
        float tempMin = 5.0f;           // darunter wird nicht langsamer gerechnet (°C, Kältestarre nicht nachgebildet)
        float tempMax = 35.0f;          // darüber nicht schneller (°C)
        float wallSpeed = 0.75f;        // an Wand und Decke (nichts Festes unter ihr) so viel langsamer als waagrecht
        float slopeSpeed = 0.33f;       // an freien Flächen ab 60° Neigung (Glas, Stängel, Hang) so viel langsamer (L. niger rund dreimal, Khuong 2013); 1 = aus
        float tapTime = 0.4f;           // Begegnung auf der Straße: beide halten im Mittel so viele s (L. niger verliert 0,43–0,48 s, Dussutour 2005); 0 = aus
        // ---- Verkehr im Gang (wirkt auf die Simulation): Platz je Gangstelle = Gangbreite / Körperbreite
        bool traffic = true;            // Aus = Ameisen drängen sich ohne Rücksicht durch enge Gänge
        float laneAir = 5.0f;           // so viele freie Nachbarzellen (von 26) braucht eine Ameise als Spur
        float trafficAvoid = 1.2f;      // je Ameise über der Kapazität wird ein Schritt dorthin so viel unwahrscheinlicher (exp)
        float trafficWall = 2.0f;       // draußen: Schritt an einer Wand entlang so viel wahrscheinlicher (66 % an der Wand)
        float trafficWait = 0.6f;       // Chance, vor einem vollen Gangstück zu warten statt sich hineinzudrängen
        float trafficPush = 0.57f;      // Gegenverkehr: Chance je Zusammenstoß mit einer Entgegenkommenden, nach vorn in eine andere Zelle/einen anderen Ast auszuweichen (Dussutour 2004: γ = 0,571)
        float trafficPushWidth = 2.0f;  // ... volle Chance bis zu dieser Gangbreite (mm), breiter ∝ 1/Breite² (Annahme; auf 10 mm kaum Stöße)
        float trafficPushTime = 3.0f;   // ... so lange (s) versperrt eine Entgegenkommende das Gangstück (Annahme; a = 0,1 mm·min in Dussutour 2004 ergibt bei 2 mm Breite rund 3 s; Gabelungs-Test über 3 h, 6 Startwerte: breit rund 83, schmal rund 67 %)
        float trafficPushNest = 2.25f;  // ... und so lange für alle, die nicht auf Futtersuche sind: der Versuch gilt nur für Sammlerinnen, länger zerreißt es den Ruhehaufen (Annahme, nach Abnahme-Test 15)

        // ---- Körper (nur Darstellung)
        float meander = 0.03f;          // Schlängeln beim Laufen: seitlicher Ausschlag in cm
        float meanderWave = 0.9f;       // Schlängeln: Wellenlänge in cm Laufweg
        float wander = 0.025f;          // Zufälliges seitliches Abweichen in cm
        float follow = 14.0f;           // wie schnell der Kopf dem Weg folgt (1/s)
        float strideBodyLengths = 0.8f; // (alt, ungenutzt) Schrittlänge in Körperlängen
        float maxStepHz = 10.0f;        // höchste sichtbare Schrittfrequenz in Hz (bei 12 dauert ein Schwung nur 2 Bilder)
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
