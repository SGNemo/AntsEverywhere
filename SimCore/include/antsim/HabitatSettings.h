// Feste Umgebung: Futter, Wasser, Blattlauspflanze, Wärme (Paket H).
// Teil von AntSettings (siehe dort). Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
// Lage der Dinge als Anteil von Breite/Tiefe (0..1; z = 0 ist die Frontscheibe). Alles fest gesetzt, nichts zufällig.
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct HabitatSettings
    {
        bool habitatOn = true;          // feste Umgebung an
        bool decoOn = true;             // Steine, Kiesel und Rinde als feste Gegenstände (Lage in Habitat.cpp, Formen in DecoShapes.inc)
        bool streamOn = true;           // Bach mit Wasserfall rechts statt der Wasserschale (HabitatStream.cpp, nur eckiges Becken)
        float streamSlip = 0.0005f;     // Chance je s, dass eine Sammlerin direkt am Ufer hineinrutscht (Annahme)
        float streamPaddle = 2.0f;      // Zellen/s, so langsam rudert sie zum Ufer (Annahme, schwache Schwimmerin)
        float streamHome = 0.05f;      // Chance je s, dass eine Ameise auf der falschen Bachseite am Ufer ins Wasser geht, um heimzukommen (Annahme): zu Fuß führt kein Weg zurück
        bool biotope = true;            // Felsen und Wildwuchs wie draußen; aus: die früheren Steine, Kiesel, Rinden und Zimmerpflanzen
        bool endless = true;            // Zucker, Eiweiß, Wasser und Läuse gehen nie aus
        // ---- Lage
        float nestX = 0.5f, nestZ = 0.5f; // Eingang der Gründungskammer: mitten im Terrarium (Nutzer 24.12.); nestZ 0 = direkt an der Frontscheibe wie früher (nestX 0,46)
        int nestDepth = 34;             // Tiefe der Gründungskammer (Zellen), wenn startHollow 0 ist oder das Nest an der Scheibe liegt
        int startHollow = 13;           // Neue Kolonie: nur eine flache, schräge Höhlung so tief (mm) unter der Oberfläche, wie eine junge Königin sie gräbt; den Schacht und alles Weitere graben die Ameisen selbst (Nutzer 24.12.). 0 = fertiger Schacht bis nestDepth
        float sugarX = 0.76f, sugarZ = 0.36f;
        float proteinX = 0.20f, proteinZ = 0.32f;
        float waterX = 0.86f, waterZ = 0.74f;
        float plantX = 0.40f, plantZ = 0.78f;
        float lampX = 0.37f, lampZ = 0.30f;     // Wärmeseite links, feuchte Seite rechts
        float wetX = 0.88f, wetZ = 0.50f;
        float wetLevel = 0.75f;         // feuchte Seite: Boden (5–25 mm über dem Grund) wird auf dieser Feuchte gehalten (≈ 19 % Wasser; ab 0,9 graben sie nicht)
        int wetDepth = 75;              // ... darüber steht das Wasser kapillar bis so viele mm unter die Oberfläche (nur in tiefer Erde, Annahme: sonst käme oben rechts nichts davon an)
        float wetUpper = 0.5f;          // ... mit dieser Feuchte (Feldkapazität: mehr würde nach links unten laufen und dort den Boden fluten)
        float middenX = 0.07f, middenZ = 0.90f;
        // ---- Vorräte
        // --- Frischer Honigtropfen: Ab und zu gibt der Halter einen (Knopf Zucker oder von selbst). Er ist so süß, dass auch ein sattes Nest dafür ausrückt
        float treatTime = 420.0f;       // so lange (s) lockt er, dann ist er wieder gewöhnliches Zuckerwasser (Annahme), 0 = aus
        float treatEvery = 1.5f;        // von selbst alle so viele Kolonietage (Annahme), 0 = nur auf Knopfdruck
        float treatMolar = 2.0f;        // so süß ist er (mol/l, Honig verdünnt; Annahme)
        float sugarMolar = 1.0f;        // 1 mol/l = 5,6 J je µl
        float sugarVolume = 60.0f;      // µl
        float waterVolume = 350.0f;     // µl
        int preyCount = 6;              // Fruchtfliegen auf dem Teller
        float preyTeam = 4.0f;          // so viele müssen an großer Beute ziehen, bis sie voll Schaden nimmt; weniger brauchen viel länger (Annahme)
        float preyTough = 4.0f;         // so viel länger hält große Beute (Grille) durch, bis sie überwältigt ist (Annahme)
        float preyFight = 12.0f;        // ... und so viele Minuten wehrt sich eine gesunde Grille mindestens, auch wenn viele sie halten (eine geschwächte nach ihrem Rest an Kraft kürzer; Annahme), 0 = keine Grenze
        float preyWeak = 0.35f;         // so viel Kraft hat ein Insekt noch, das der Halter hineinlegt (Halter geben große Beute geschwächt oder tot, sonst entkommt sie; Zahl ist Annahme), 1 = gesund
        // ---- Zweite Zuckerschale, nur für Versuche (Abnahmetest "Zwei Quellen"), gleich weit vom Nest wie die erste
        bool sugar2On = false;
        float sugar2X = 0.507f, sugar2Z = 0.613f;
        float sugar2Molar = 0.1f;
        // ---- Tag und Klima
        float lightHours = 12.0f;       // Licht ab 6 Uhr (Tageszeit = ColonyClock::DayPhase, 0 = Licht an)
        float roomTemp = 24.5f;         // Raum am Tag (°C); das Brutnest hat damit im Tagesmittel 24–26 °C
        float roomSwing = 2.5f;         // nachts so viel kühler, aber nie unter 20 °C (Eiablage)
        float heatTemp = 28.0f;         // Thermostat: Oberfläche unter der Lampe (Brut sucht Wärme bis 28 °C)
        bool heatMat = true;            // Heizmatte außen an der linken Scheibe (so ist sie auch gezeichnet), Regler wie die Lampe auf heatTemp
        float matContact = 1.0f;        // ... Wärmeübergang, 1 = wie 1 cm Boden (4 mm Glas und eine halbe Bodenzelle, gerechnet)
        float matBottom = 0.1f, matTop = 0.42f; // ... Unter- und Oberkante, Anteil der Bodenhöhe. Nur unten: tags ist es oben unter der Lampe am wärmsten, nachts unten (Annahme)
        float lampRadius = 38.0f;       // Lichtkegel (Zellen)
        float airHumidity = 0.5f;       // Raumluft
        float pupaDryFrom = 0.95f;      // Puppen mögen es trockener als Eier und Larven (Studien-Dokument): für sie zählt Trockenheit erst unter dieser Feuchte (Zahl ist Annahme)
        float broodDry = 25.0f;         // trockene Kammer zählt für die Brut wie so viele °C daneben (je 1 = ganz trocken, Annahme)
        // ---- Blattläuse (Aphis fabae)
        int aphidStart = 70;
        int aphidMax = 100;             // Platz am Stängel (Annahme)
        int aphidMin = 30;              // endless: so viele bleiben immer
        float honeydewPerDay = 3.0f;    // µl je erwachsene Laus und Kolonietag, junge die Hälfte
        float honeydewDrop = 0.15f;     // größter Tropfen (µl), kleiner als das Wunschvolumen (Annahme)
        float honeydewMolar = 0.24f;    // 80 µg Zucker je µl, als Saccharose gerechnet (Fischer 2002)
        float aphidDoubling = 7.0f;     // Kolonietage bis zur Verdopplung unter Pflege
        float aphidLoss = 0.10f;        // Verlust je Kolonietag ohne Pflege
        float aphidCareTime = 7200.0f;  // so lange (s) wirkt ein Besuch nach (Annahme)
        float aphidEat = 0.00005f;      // Chance je Betasten in Echtzeit, dass sie gefressen wird (Annahme)
        float aphidEatSugar = 30.0f;    // ... Faktor, wenn es anderen Zucker gibt: sie melken dann nur etwa 1/4 so oft, die Kolonie frisst so rund achtmal mehr (Offenberg 2001)
        float aphidLarvaBrake = 0.2f;   // Ameisenlarven im Nest bremsen das Wachstum der Läuse um bis zu so viel (Richtung gemessen, Zahl ist Annahme)
        int aphidGuards = 4;            // so viele Sammlerinnen bleiben höchstens als Wache am Stängel, eine und eine weitere je 20 Tiere (Annahme; Oliver 2012 zählte mittags 0,3 bis 0,5 an 2 Pflanzen bei 20 Tieren)
        float aphidGuardTime = 600.0f;  // ... so lange (s, Annahme) mindestens; dann geht sie heim, sobald die nächste Melkerin da ist (Novgorodova 2015)
        float aphidLoyal = 0.87f;       // so oft zieht eine Melkerin wieder zu den Läusen, wenn sie Zucker holt (über 87 % der markierten Melkerinnen kamen regelmäßig wieder, Novgorodova 2015, mehrere Arten)
        // ---- Erdmantel um die Läuse am Stängelfuß (L. niger baut ihn, Völkl 1995; Größe und Bauzeit unbelegt, alles Annahmen)
        bool mantleOn = true;
        int mantleHeight = 10;          // Zellen über dem Boden
        float mantleRadius = 4.9f;      // Zellen von der Stängelmitte bis außen (im Mittel)
        float mantleRate = 0.1f;        // Chance je s, dass eine Wache den nächsten Krümel holt, solange etwas fehlt
        // ---- Marienkäfer an den Läusen (Coccinella septempunctata)
        bool beetleOn = true;           // kommt ab und zu von selbst (der Halter-Knopf geht immer)
        float beetlePerDay = 0.2f;      // Besuche je Kolonietag, nur bei Licht und Wärme (keine Zahl gefunden, Annahme)
        float beetleGap = 600.0f;       // ... aber nie öfter als alle so viele s (Annahme)
        float beetleStay = 900.0f;      // so lange (s) bleibt er etwa, wenn ihn niemand stört (Annahme)
        float beetleEatTime = 83.0f;    // s je Laus bei 25 °C (0,023 h, Altaf 2025), bei 15 °C viermal so lange
        float beetleAttack = 0.95f;     // Chance, dass eine Ameise nach dem Betasten angreift (25 von 25 Käfern angegriffen, Novgorodova 2005)
        float beetleBout = 47.0f;       // so lange (s) wird er im Mittel gebissen und bespritzt, bis er flieht (47 ± 30 s, Völkl 1995)
        float beetleBoutDev = 30.0f;    // ... Streuung
        int beetleAttackers = 4;        // so viele greifen höchstens zugleich an (Platz am Stängel, Annahme)
        float aphidProtein = 0.12f;     // mg Trockenmasse je Laus (Annahme)
    };
}
