// Futtersuche: Duftspuren, Heimbereichs-Marke, Gedächtnis, Rekrutierung (Paket I).
// Teil von AntSettings (siehe dort). Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
// Zahlen aus dem Studien-Dokument, Abschnitte "Duftspuren und Futtersuche" und "Futtersuche im Detail".
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct ForagingSettings
    {
        bool foragingOn = true;     // neue Futtersuche an
        // --- Duftspur (Einheit: Passagen einer legenden Ameise)
        float trailLife = 2820.0f;      // mittlere Lebensdauer in s Verhaltenszeit (47 min, Beckers 1993)
        float trailLongLife = 28800.0f; // lang haltender Anteil (8 h)
        float trailLongShare = 0.1f;    // so groß ist der lang haltende Anteil
        float trailHeat = 0.04f;        // je Grad über 25 °C verfliegt der Duft um diesen Anteil schneller (Annahme)
        float trailDry = 1.0f;          // in trockener Luft verfliegt er schneller: bei 0 % Feuchte um die Hälfte gegenüber 50 % (Zahl ist Annahme)
        float forkK = 6.0f;             // k der Wahlformel (k + L)² / ((k + L)² + (k + R)²)
        float trailHalf = 18.0f;        // bei so vielen Passagen folgt die Hälfte einer einzelnen Spur: kleine Kolonien bleiben darunter, ab ~75 Tieren reicht es (Annahme zur Schwelle von Mailleux 2003)
        float noticeTrail = 2.0f;       // ab dieser Stärke bemerkt eine Suchende eine Spur, sobald sie darauf tritt (Passagen, Annahme)
        float searchFollow = 0.75f;     // so oft geht sie höchstens auf eine Spur ein, auf die sie beim Suchen tritt; die übrigen kreuzen sie (angepasst auf rund 77 % in der richtigen Richtung, Evison 2008)
        float naiveCap = 0.8f;          // höchstens so oft nimmt eine Unerfahrene den stärkeren Ast (74–83 %, Czaczkes 2017)
        float trailFollow = 0.15f;      // so oft folgt sie schon am Ausgang einer Spur; andere finden sie unterwegs
        float strongFollow = 0.15f;     // ... so oft auf einer sehr starken Spur (über 40 Startwerte auf rund 79 % in der richtigen Richtung angepasst)
        float trailStrong = 150.0f;    // ab etwa so vielen Passagen folgen am Ausgang auch nicht angeregte Tiere (Zahl ist Annahme)
        float exciteFollow = 0.8f;      // ... so oft, wenn eine Heimkehrerin sie im hungrigen Nest angeregt hat (Annahme)
        float exciteHalf = 9.0f;        // ... und ab dieser Stärke folgt dann die Hälfte (Annahme)
        float uTurn = 0.02f;            // auf schwacher Spur: Chance je Entscheidung, umzukehren (Beckers 1992)
        float trailPull = 4.0f;         // wie straff sie der Spur folgt
        // --- Gedächtnis (Grüter 2011)
        float memory1 = 0.75f;          // folgt ihrem Gedächtnis nach 1 Besuch
        float memory3 = 0.95f;          // ... nach 3 Besuchen
        float returnPoor = 0.25f;        // Faktor, mit dem sie zu 0,1-molarem Zucker zurückkehrt, gegen 1-molaren (Annahme)
        float followDark = 1.3f;        // im Dunkeln folgt sie der Spur öfter (Jones 2019, Zahl ist Annahme)
        float avoidBusy = 0.5f;         // je Trinkender zählt eine Stelle so viele Zellen weiter weg (Annahme)
        float learnDark = 0.2f;         // Chance, im Dunkeln etwas zu lernen (Jones 2019)
        float homeSpeed = 1.25f;       // Tempo auf markiertem Boden gegen fremden (Devigne und Detrain 2002: 29,9 gegen 24,0 mm/s)
        float turnAway = 2.2f;         // Knicke beim Suchen vom Nest weg (Faktor, gemessen: Stücke 11 mm, mittlerer Kosinus 0,59; Studie 10–12 mm, 0,44)
        float turnBack = 0.7f;         // ... und zurück (gemessen 0,69, Studie 0,69)
        float memorySpeed = 1.3f;       // Tempo mit Gedächtnis plus Spur (Czaczkes 2011)
        // --- Spurlegen: ja oder nein
        float layChance = 0.9f;         // hat ihr Wunschvolumen bekommen (87–93 %, Mailleux 2006)
        float spurn = 0.65f;            // so oft lässt sie 6-mal faderen Zucker stehen, als sie gewohnt ist (Wendt 2019: 0,25 nach 1,5 mol/l)
        float layPoor = 0.7f;           // Faktor bei 0,1-molarem gegen 1-molaren Zucker (+43 %, Beckers 1993)
        float layProtein = 0.5f;        // Faktor bei Eiweiß (Kolonie verteilt sich, Portha 2002; Annahme)
        float layOnTrail = 0.59f;       // so viel weniger, wenn schon eine starke Spur da ist (Czaczkes 2011)
        float layRepeat = 0.85f;        // Faktor je weiterem Gang (Beckers 1992, Zahl ist Annahme)
        float layRecruited = 0.75f;     // Rekrutierte legen seltener als Selbstfinderinnen (Zahl ist Annahme)
        float layWeaker = 0.95f;        // je weiterem Gang auch etwas schwächer (Beckers 1992, Zahl ist Annahme)
        float layDark = 1.2f;           // im Dunkeln mehr Duft (Zahl ist Annahme)
        float crowdHalf = 0.0598f;      // je Begegnung auf 20 cm: exp(-x); 10 Begegnungen = 45 % weniger (Czaczkes 2013)
        // --- Heimbereichs-Marke
        float homeSaturation = 50.0f;   // nach so vielen Passagen je Zelle gesättigt, verfliegt nicht
        // --- Was sie holt außer Zuckerwasser
        bool seekWater = true;
        float layProteinNeed = 1.0f;    // ... und so viel, wenn die Larven hungern: dann ruft sie Hilfe zur Beute (Annahme)
        float leanFat = 1.5f;             // unter so viel Fett (J × Größe³) und mit leerem Kropf zählt ein Tier als hungernd und die Kolonie holt mehr Beute (Annahme)
        float leanDays = 1.0f;          // ... wenn das schon so viele Tage anhält (Annahme)
        bool seekProtein = true;
        bool seekAphids = true;        // Honigtau an der Blattlauspflanze
        bool fetchWater = true;         // trockene Brutkammer: Wasser holen und die Wände anfeuchten
        float broodHumid = 0.9f;        // unter dieser Luftfeuchte an der Königin (0..1) entsteht der Reiz; voll bei 0,4 (trockener Sand; Doc: Brut fast 100 %)
        float broodWater = 0.5f;         // µl Wasser je Gang für die Kammer, mit dem Zeitraffer verbucht (Annahme)
        float thirst = 0.4f;            // unter diesem Wasserstand (0..1) geht sie Wasser holen (Annahme)
        float proteinShare = 0.5f;      // Gewicht von Eiweiß gegen Zucker, wenn beides gleich fehlt (Annahme)
        float kindLoyal = 3.0f;         // so viel stärker zieht sie die Futterart ihrer gemerkten Stelle (Annahme)
        float proteinStock = 0.05f;     // so viel Eiweiß (mg) je Nestgenossin im Kropf, und niemand nimmt mehr ab: kein Reiz (Annahme)
        float proteinMemory = 1800.0f;  // so lange (s) hält, was sie über den Eiweißbedarf gehört hat (Annahme). Mit 300 s kam der Hunger der Larven aus einem tiefen Nest nicht bei den Sammlerinnen an
        bool bigPrey = true;            // Grille und Mehlwurm holen Sammlerinnen auch ohne Bedarf und rufen dafür Hilfe (Lasius niger nimmt tote und lebende Insekten, wo sie sie findet; Annahme), Fliegen nur bei Bedarf
        float callPrey = 0.85f;         // Chance, nach einem Losreißen großer Beute heimzulaufen und mit einer Spur Hilfe zu holen (Annahme)
        float aphidWait = 25.0f;        // so lange (s) wartet sie an der Läusepflanze auf den nächsten Tropfen, dann geht sie weiter oder heim (Annahme)
        float openSpeed = 1.4f;         // Sammlerinnen laufen draußen so viel schneller als Trägerinnen (Weg mit Pausen 24 mm/s auf freiem, 30 auf markiertem Boden, Depickère 2004)
        float searchPull = 4.5f;        // so fest hält eine Suchende ihre Richtung zwischen zwei Knicken (1,8 = sie tastet hin und her und kommt kaum vom Fleck; echt 24 mm/s auf freiem Boden, Depickère 2004)
        float callGroup = 10.0f;        // so viele Wartende im Nest ruft eine Finderin großer Beute höchstens mit hinaus (0 = keine). Sie laufen der frischen Spur nach (Massenrekrutierung; Zahl ist Annahme)
        float callRange = 70.0f;        // ... im Umkreis von so vielen mm: sie läuft dazu durch die oberen Kammern (Annahme)
        float layBigPrey = 1.0f;        // ... und so oft legt sie dafür auf dem Heimweg eine Spur, solange wenige an der Beute sitzen (Annahme)
        float callCrowd = 26.0f;        // ... immer weniger, bis so viele an der Beute sitzen (Annahme: rund um eine Grille ist dann kein Platz mehr)
        float treatGroup = 15.0f;       // frischer Honigtropfen: so viele Wartende ruft eine Heimkehrerin mit hinaus (Annahme), 0 = keine
        float treatShare = 0.2f;        // ... immer weniger, bis dieser Anteil des Volks dorthin unterwegs ist (mindestens 60 Tiere, Annahme)
        float vainHunt = 0.5f;          // so viel der Jagdlust bleibt nach jeder vergeblichen Jagd (Ravary 2007: Erfolglose gehen immer seltener; Zahl ist Annahme)
        float proteinRefuse = 0.5f;     // so viele Kundschafterinnen lassen Eiweiß liegen, solange kein Bedarf herrscht (Zahl ist Annahme)
        // --- Hinausgehen
        float startRate = 0.004f;       // je s bei vollem Reiz: Kundschaften oder Sammeln beginnen
        float goAgain = 0.6f;          // erst wieder hinaus, wenn der Kropf unter diesen Anteil des Wunschvolumens geleert ist (Annahme)
        float knownSated = 0.1f;       // so viel vom Reiz bleibt im satten Nest, wenn sie eine Futterstelle kennt (Greenwald 2018: dort rund 1/5 der Gänge)
        float knownRate = 0.02f;        // je s bei vollem Reiz: zur eigenen Futterstelle zurück
        float noviceTrips = 3.0f;       // bis zu so vielen Sammelgängen gehört sie zum Innendienst (wie food.insideTrips)
        float noviceRate = 0.04f;       // ... und beginnt nur so oft einen Gang wie eine erfahrene Sammlerin (Annahme; bei Z = 100, darüber entsprechend öfter)
        float noviceQuota = 0.2f;       // ... außer es gibt weniger erfahrene Sammlerinnen als diesen Anteil: dann rücken die Ältesten sofort nach (junge Gründungsnester; Annahme)
        float noviceStill = 0.2f;       // ... mit leerem Kropf noch so viel davon: sie bleibt still und spart (Zahl ist Annahme)
        float exciteTime = 300.0f;      // so lange (s) wirkt eine Heimkehrerin nach
        float exciteRange = 20.0f;      // ... auf Wartende in diesem Umkreis (Zellen)
        float waitHunger = 0.35f;       // ab diesem Hunger im Umfeld rücken Ruhende zum Eingang vor (Mailleux 2011)
        float nightStart = 0.25f;       // im Dunkeln rücken sie so viel seltener aus, außer bei Durst (Richtung: Sartoris 2025, Zahl ist Annahme)
        float unrestScout = 0.05f;      // Reiz zum Kundschaften gleich nach dem Einsetzen (Annahme), klingt mit tasks.unrestDays ab
        float unrestSearch = 0.5f;      // ... und um diesen Anteil kürzer sind die ersten Suchgänge (Annahme)
        float scoutTime = 420.0f;       // so lange (s) sucht sie ohne Fund
        float smellFood = 18.0f;        // aus so vielen Zellen riecht sie Futter
        float sensePrey = 20.0f;        // ... und bemerkt ein Insekt (Geruch, Erschütterung, Bewegung; Annahme)
        int detourAfter = 20;           // so viele Schritte ohne Fortschritt, dann läuft sie außen um das Hindernis vor der Beute (Annahme)
        int detourSteps = 18;           // ... beim ersten Mal so viele Schritte zur Seite, danach mehr (Annahme), 0 = aus
        float smellWater = 40.0f;       // ... und feuchte Luft über Wasser (Annahme)
        float tubeSense = 100.0f;       // aus so vielen Zellen bemerkt sie die Öffnung zum zweiten Terrarium (Annahme)
        float tubeCurious = 0.35f;      // ... und geht je Richtungswahl (alle 1 bis 2 cm) mit dieser Chance hinein (Annahme)
        float coldStop = 10.0f;         // darunter kaum Außenaktivität (°C)
        float hotStop = 40.0f;          // darüber keine Außenaktivität (°C)
    };
}
