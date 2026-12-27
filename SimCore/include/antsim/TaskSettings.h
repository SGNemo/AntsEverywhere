// Arbeitsteilung und Ruhe (Paket B, Studien-Dokument "Arbeitsteilung", "Aufgabenkatalog mit Reizen",
// "Ruhe, Gruppenbildung und Tagesgang"). Teil von AntSettings (ants.tasks.*).
// Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct TaskSettings
    {
        bool tasksOn = true;              // Aufgabenwahl über örtliche Reize und Schwellen (aus = alte Regel: nur Graben/Sammeln)
        float steepness = 2.0f;           // n in Reiz^n / (Reiz^n + Schwelle^n) (Doc: 2 bis 4)
        float thresholdBase = 0.5f;       // Grundwert der Schwelle (Reize 0..1)
        float spread = 0.15f;             // Streuung von Schwelle und Effizienz je Ameise und Aufgabe (10–20 %)
        float diligence = 1.0f;           // Fleiß, fest je Ameise: alle Schwellen im Nest gemeinsam ÷ exp(±das), Faule schlafen auch länger und sind kürzer wach (Annahme), 0 = aus
        // Eine Gruppe tut fast nichts, solange es gut läuft (Charbonneau und Dornhaus, Temnothorax: rund 40 % fast immer untätig, sie springen als Reserve ein). Zahlen sind Annahmen
        float lazyShare = 0.3f;          // so viele Arbeiterinnen einer großen Kolonie gehören dazu, 0 = keine
        float lazyWork = 0.1f;            // so oft fangen sie noch etwas an, verglichen mit den anderen; bei Hunger im Nest wie alle
        float lazyAwake = 0.4f;           // sie bleiben so viel kürzer wach und liegen fest im Ruhehaufen, statt allein zu schlafen
        float forageZeal = 0.7f;          // Sammelgänge: Eifer je Ameise lognormal mit dieser Streuung, 0 = alle gleich (Annahme)
        float lazyFrom = 20.0f;           // Kolonien bis zu dieser Größe leisten sich keine
        float lazyFull = 50.0f;           // ... ab dieser den vollen Anteil
        float nightWake = 0.5f;           // bei Dunkelheit wachen Ruhende so viel seltener auf und sind so viel kürzer wach (Richtung: Sartoris 2025, Zahl ist Annahme), 1 = kein Tagesgang
        // Unruhe nach dem Einsetzen und nach dem Anstecken eines zweiten Terrariums (Oh 2026: klingt in 2 bis 3 Tagen ab). Stärken sind Annahmen
        float unrestDays = 1.0f;          // sinkt in so vielen Kolonietagen auf 37 %, 0 = aus
        float unrestWake = 0.5f;          // so viel öfter wachen Ruhende auf (0,5 = anderthalbmal so oft). Mehr treibt das Graben an: Wache zählen als Gedränge
        float unrestWalk = 0.005f;        // wache Tiere ohne Aufgabe laufen je s so oft los und erkunden das Nest
        float checkSeconds = 1.0f;        // eine freie Ameise prüft etwa einmal je Sekunde Verhaltenszeit
        float startRate = 0.05f;          // Anfangen je s bei vollem Reiz (× Reiz^n/(Reiz^n+Schwelle^n)); Sammeln/Kundschaften: Raten aus Paket I
        float colonySpread = 0.8f;        // Sammeln/Kundschaften/Läuse/Wasser: Schwelle × exp(Streuung · Zufall je Ameise) – feste Sammlerinnen
        float digStartRate = 0.0120f;      // Graben: Anfangen je s bei vollem Reiz (Gräberinnen ~15 % der Freien; Toffin 2009: halbe Fläche nach 9–12 h)
        float digDemandGain = 5.0f;       // Platzbedarf = (1 − Nest/Ziel) × das (gekappt auf 1): klein = sanftes Auslaufen (alt ohne Aufgaben: 4)
        float digStopMin = 0.85f;         // jede Ameise hört bei einem eigenen Anteil des Ziels auf zu graben (gleichverteilt digStopMin..1)
        float digAge = 1.0f;              // Alte fangen öfter an zu graben als Junge: 1 = im Verhältnis 82 zu 19 (Doc, andere Arten), 0 = nur über die Schwelle
        float digFreshShare = 0.7f;        // Grab-Reiz: so viel Anteil kommt von frischen Grabstellen (Rest: Gedränge)
        float digBookFrom = 25.0f;        // Zeitraffer Z: eine Grabhandlung zählt Z / digBookFrom Ladungen (Z = 100 → 4 = eine ganze Zelle)
        float digBookStart = 1.5f;        // ... und so viel häufiger fangen Gräberinnen an: Faktor (Z / digBookFrom) hoch das (Doc: Z-fach verbuchen)
        float digShareMax = 0.35f;        // im Zeitraffer gräbt höchstens dieser Anteil der Arbeiterinnen gleichzeitig (sonst bleibt niemand für die Futtersuche; Annahme, mit den kurzen Wegen draußen an Kammeranteil und Tiefe gemessen)
        int digCrew = 150;                // ... und höchstens so viele je Nesteingang: mehr passen nicht hindurch und stauen sich davor (Annahme, bei 1000 Tieren am Gedränge gemessen; Aguilar 2018), 0 = aus
        float buildEager = 3.0f;          // so viel schneller entscheidet eine Gräberin draußen über das Bauen: sie ist nur wenige Sekunden dort (Annahme, auf rund 60 Einsätze je h bei 150 Tieren angepasst)
        float digShareFast = 0.25f;       // ... und bei sehr hohem Tempo (Z = 1000) nur noch dieser (Annahme, am Wachstum gemessen)
        float crowdPerNeed = 1.0f;        // Grab-Reiz aus Gedränge: 1 je so viele wache Tiere in der Zone
        float crowdNeedMax = 30.0f;        // Grab-Reiz aus Gedränge: höchstens so viel
        float digFreshLoads = 16.0f;       // ... so viele frische Ladungen je Zone geben den vollen Reiz
        float trappedRate = 0.005f;       // eingeschlossen (kein Weg hinaus): so oft je s beginnt eine, sich freizugraben (wenige, nicht alle)
        float idleStop = 0.05f;           // ohne Aufgabe unterwegs (Explore): so schnell (je s) wieder ruhen
        float stopRate = 0.005f;          // Aufhören je s (im Mittel 200 s am Stück)
        float stimGrow = 0.01f;           // Reiz wächst je s um so viel × Bedarf (0..1)
        float stimWork = 0.005f;          // ... und sinkt je s um so viel × Summe der Effizienzen (1 Ameise baut den vollen Reiz in 200 s ab)
        float ageFull = 80.0f;            // Altersfaktor der Schwellen: von 0,5 (Schlupf) bis 2 nach so vielen Kolonietagen (und umgekehrt)
        float sizeEffect = 0.4f;          // große Arbeiterinnen bleiben eher innen (Schwelle innen × (1 − e·(Größe−1)))
        float hungerStop = 0.7f;          // eigener Hunger (0..1) ab hier: jede Aufgabe sofort beenden, erst Futter (Doc "Aufhören"; Zahl ist Annahme)
        float thirstStop = 0.24f;         // ... ebenso unter diesem Wasserstand (0..1; Annahme, wie starker Durst bei der Futtersuche)
        float broodNeed = 0.2f;           // Reiz "Brut lecken" je Stück, das lange niemand gepflegt hat ...
        float broodCareTime = 300.0f;     // ... voll nach so vielen s (Verhaltenszeit), frisch belecktes zählt nicht (Doc: Zeit seit der letzten Pflege; Zahlen sind Annahmen)
        float larvaBeg = 0.8f;            // Reiz "Larven füttern": Hunger je Larve = (das − Futterstand) / das, satte Larven zählen nicht
        float larvaNeed = 0.25f;          // ... und so viel Reiz je ganz hungriger Larve
        float queenCareSeconds = 600.0f;  // Reiz "Königin pflegen": 0,4 gleich nach einer Fütterung, voll nach so vielen s (Annahme)
        float relayRate = 0.5f;           // Futter abnehmen: Anfangen je s beim Kontakt mit einer vollen Heimkehrerin (sofortiger Reiz)
        float relayMinutes = 10.0f;       // so lange (min Verhaltenszeit) nach der Heimkehr ruft eine Volle Abnehmerinnen
        float relayEmpty = 0.3f;          // nur wer weniger als diesen Anteil im Kropf hat, nimmt ab; mit mehr trägt sie weiter zur Brut
        float coldCluster = 10.0f;        // unter dieser Temperatur (°C) keine Aufgaben: Traube in der Tiefe
        // Hitze: 30 und 35 °C überstehen Arbeiterinnen eine Stunde ohne Tote, bei 40 °C sterben die ersten nach 10 min (da Silva 2026)
        float fleeHeat = 35.0f;           // darüber lässt sie alles liegen und läuft dorthin, wo es kühler ist (Annahme zwischen 35 und 40), 0 = aus
        float fleePull = 4.0f;            // wie straff sie das tut, voll ab 3 °C darüber (Annahme)
        // Sammeln/Kundschaften als Anteil der Kolonie (bis Paket I seine Reize liefert)
        float forageShare = 0.08f;        // satte Kolonie: so viele Arbeiterinnen draußen suchen/sammeln
        float forageHunger = 0.25f;       // ... plus so viel × Hunger der Kolonie
        float scoutShare = 0.02f;         // Kundschafterinnen (ohne Futterort)
        // Ruhe in Gruppen (Depickère 2004, Cassill 2009)
        float leaveInner = 0.01f;          // Ruhegruppe verlassen je s, Innendienst: geteilt durch (1 + Nachbarinnen)
        float groupHold = 0.02f;          // ... im Innendienst geteilt durch (1 + das × Nachbarinnen²), höchstens 15 zählen (Form ist Annahme)
        float leaveForager = 0.03f;       // ... Sammlerinnen
        float napSeconds = 90.0f;         // so lange dauert ein Nickerchen, wenn sie nicht vorher aufsteht. Gemessen kommen damit 75 s heraus (Feuerameise: gut 1 min, rund 250 am Tag, zusammen 4,8 h)
        float napGap = 75.0f;             // ... dazwischen sitzt sie so lange still in der Gruppe, ohne zu schlafen
        float sleepRate = 0.03f;          // einschlafen je s (wach und ohne Aufgabe), mal (1 + Nachbarinnen)
        float minAwake = 150.0f;          // nach dem Aufwachen (oder einer Aufgabe) so viele s wach, bevor sie wieder einschlafen kann
        float queenSleep = 360.0f;        // Schlaf der Königin: Nickerchen von im Mittel 6 min (Cassill 2009) ...
        float queenAwake = 560.0f;        // ... dazwischen so lange wach (90 Nickerchen je Tag, zusammen 9,4 h)
        float sleepWall = 1.3f;           // an Wand oder Decke schlafen Arbeiterinnen so viel länger (Richtung gemessen, Zahl ist Annahme)
        float sleepAlone = 0.2f;          // ... allein schläft sie so viel seltener ein (Faktor statt 1 + 0 Nachbarinnen)
        float huddleInner = 1.5f;         // Anziehung zu schlafenden Nestgenossinnen (Innendienst: ein dichter Haufen)
        float huddleForager = 1.0f;       // ... Sammlerinnen (mehrere kleine, wechselnde Haufen)
        int foragerGroup = 8;             // Sammlerinnen setzen sich nur zu Gruppen bis zu dieser Größe, sonst laufen sie weiter: mehrere kleine Haufen (Annahme), 0 = aus
        float foragerGap = 6.0f;          // ... oder allein an einen Platz, der so viele Zellen von der nächsten Gruppe entfernt ist
        int doorQueue = 6;                // drängen sich so viele am Eingang, warten heimkehrende Gräberinnen mit Abstand, statt sich davor zu stapeln (Annahme), 0 = aus
        int foragerDoor = 14;             // ... aber nicht näher als so viele Zellen am Ausgang (der bleibt frei)
        int restDoor = 22;                // näher am Ausgang (Zellen Laufweg) ruht niemand: Wer dort sitzt, geht tiefer oder wartet draußen mit Abstand, sonst verstopft die Öffnung (Annahme; kleine Völker weniger, unter 50 Tieren gar nicht), 0 = aus
        float restRoom = 0.25f;           // so viele Ruhende passen je mm² Boden, Wand oder Decke in Kammern (ein Leib ist 4 × 1 mm: eine Lage, Körper an Körper); mehr weichen aus, 0 = aus
        float restStill = 1500.0f;        // Ruhende sitzen am Stück: höchstens einmal in so vielen s stehen sie auf und suchen sich einen besseren Platz (Oh 2026, Lasius niger: 600 bis 1200 s Ruhe), 0 = aus
        float restStir = 60.0f;          // ... und dann für so viele s (Oh 2026: 0 bis 300 s Aktivität, meist als Arbeit)
        float restSqueeze = 4.0f;        // ... solange der Platz nicht voller ist als das (1 = voll belegt)
        float restAir = 0.13f;           // ... und höchstens so viele je mm³ Luft im 4-mm-Block (ein Leib hat etwa 1,9 mm³, 0,13 = ein Viertel gefüllt): sonst stecken die Körper in engen Gängen ineinander, 0 = aus
        float restAirTight = 0.3f;       // ... und so viele, solange viele keinen Platz im Nest finden: dann rücken sie dicht zusammen, wie eine frisch eingezogene Kolonie (Annahme), 0 = aus
        float waitDig = 0.25f;           // Wer vor dem vollen Nest wartet, gräbt mit, bis so ein Anteil der Arbeiterinnen am Bau ist (Annahme: mehr stehen sich im Weg)
        float broodSeats = 1.0f;         // je Ruheplatz in der Brutkammer hat so viele des Volks dort ihren Stammplatz, die übrigen ruhen immer woanders (Annahme)
        float restRoomTunnel = 0.4f;      // ... im Gang nur dieser Anteil davon, damit der Weg frei bleibt
        int waitEnter = 30;               // so viele Wartende gehen höchstens zugleich hinein (Los alle 30 s), sonst staut es sich am Loch (Annahme), 0 = aus
        int waitSpace = 4;                // ... und nur, wo im Umkreis von 12 × 12 mm höchstens so viele warten (mit ihr): sie verteilen sich über die Fläche, statt Haufen zu bilden (Annahme), 0 = aus
        float waitTrail = 6.0f;           // wer draußen wartet, setzt sich nur dorthin, wo die Futterspur höchstens so stark ist (Passagen, Annahme), und hält enge Durchgänge frei
        bool restAtBrood = true;          // Innendienst ruht bei der Brut (ein Haufen); aus = Ammen bei Brut/Puppen, andere in der Ruhekammer
        float heapPull = 1.5f;            // wache Innendienst-Ameisen ohne Aufgabe rücken so stark zur Königin (Haufen um Königin und Brut), 0 = aus
        float heapSpace = 0.8f;           // Radius dieses Haufens in mm je Wurzel aus der Zahl der Ameisen: wer darin sitzt, bleibt
        float queenRoom = 10.0f;          // so nah (Zellen, von ihrer Mitte) sitzt an der Königin nur, wer sie pflegt; die übrigen Ruhenden bilden einen Kreis um sie (Annahme, keine Studie nennt ein Maß), 0 = aus
        float queenCourt = 0.12f;         // dieser Anteil der Ruhenden in ihrer Nähe ist gerade ihr Hofstaat, sitzt dicht bei ihr und beleckt sie (wechselt alle zehn Minuten, Annahme)
        int huddleStay = 3;               // wache Innendienst-Ameisen ohne Aufgabe bleiben (meist) sitzen, wo so viele schlafen
        int huddleStayForager = 2;        // ... Sammlerinnen schon zu zweit: mehrere kleine Gruppen
        float foragerMemory = 259200.0f;  // wer in so vielen Kolonie-Sekunden (3 Tage) draußen auf Futtersuche war, ruht wie eine Sammlerin (kleine Gruppen nahe dem Eingang)
        float foragerDays = 40.0f;        // ab diesem Alter (Kolonietage) zählt eine Ameise für die Ruhe als Sammlerin
        float fetchShare = 0.3f;          // liegen Eier oder Larven noch in der alten Kammer, holt dieser Anteil des Innendiensts sie nach (Annahme)
        // Heimatzone je Tier (Raumtreue, Mersch 2013). Zahlen sind Annahmen
        float homeDays = 3.0f;            // so viele Kolonietage wirkt der Aufenthalt im Nest nach (gleitende Mitte), 0 = aus
        float homeRadius = 12.0f;         // so weit (Zellen) reicht die Zone um diese Mitte
        float homeRest = 1.5f;            // wache Ruhende rücken in ihrer Kammer so stark zu ihrer Zone zurück
        float homeTask = 0.4f;            // Schwellen für Aufgaben am Ort: in der Zone um diesen Anteil niedriger, weit weg höher
        float foragerDeliver = 600.0f;    // so lange (s) nach der Heimkehr bringt eine Sammlerin mit vollem Kropf das Futter zur Brut, danach ruht sie in der Ruhekammer
    };
}
