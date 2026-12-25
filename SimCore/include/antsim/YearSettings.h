// Einstellungen für Königin, Brut und Jahreslauf (Paket J, Studien-Doc "Lebenszyklus", "Königin", "Brutpflege",
// "Jahreszyklus", "Sterblichkeit"). Alle Zeiten in Kolonietagen, Temperaturen in °C. Einstellbar als year.<name>.
#pragma once

namespace AntSim
{
    struct YearSettings
    {
        bool yearOn = true;            // neuer Lebenslauf an (ersetzt alte Eiablage, Brutdauer in Sekunden und Lebensdauer)
        // --- Start der Kolonie
        int startStage = 0;            // 0 = Frühling nach dem 1. Winter, 1 = Gründung (Königin allein), 2 = nach dem 2. Winter (vorgespult)
        float startSkipDays = 0.0f;    // so viele Kolonietage beim Start sofort vorspulen (z. B. 180 = kurz vor dem Winter)
        float tubeDays = 0.0f;         // nur mit startStage 1: so viele Tage hat die Königin schon im Reagenzglas verbracht (FoundingTube.h, Schritte von 0,25)
        int startLarvae = 38;          // so viele überwinterte Larven hat die Startkolonie (Keller & Passera 1990: 23,5 Arbeiterinnen, 38 Larven)
        int founders = 1;              // so viele Königinnen gründen gemeinsam (1 bis 3), nach den ersten Arbeiterinnen bleibt eine
        bool nestGrows = true;         // beim Vorspulen wächst das Nest passend zur Kolonie mit
        bool colonyCanDie = true;      // aus: Königin und die letzten 5 Arbeiterinnen sterben nicht
        // --- Brut nach Wärmesumme: Entwicklung je Tag = (T − devZero) / Gradtage
        float devZero = 15.0f;         // darunter keine Entwicklung
        float devMax = 28.0f;          // darüber nicht schneller
        float eggDegreeDays = 125.0f;
        float larvaDegreeDays = 95.0f;
        float pupaDegreeDays = 150.0f;
        float broodSurvival = 0.7f;    // Anteil der Eier, aus denen eine Arbeiterin wird
        float larvaePerWorker = 1.0f;  // mehr Larven je Arbeiterin werden nicht mehr voll gefüttert
        // --- Königin
        float layBase = 2.2f;          // Eier je Tag im Saisonmittel, die jede begattete Königin schafft (Gründung: 30-65 Brut in 17 Tagen)
        float layPer100 = 1.8f;        // dazu so viele Eier je 100 Arbeiterinnen und Tag (Wachstum: 1,5-2; durch layMax ausgewachsen rund 1)
        float layMax = 75.0f;          // Höchstleistung im Saisonmittel (Kolonie mit 5000 Tieren)
        float layRampYears = 4.0f;     // Höchstleistung erst nach so vielen Jahren (junge Königin: ein Viertel davon; Zahl ist Annahme)
        float layMinTemp = 20.0f;      // darunter legt sie nicht
        float foundingBrood = 45.0f;   // so viel Brut zieht eine Gründungskönigin höchstens an (je Königin × 0,67..1,44)
        float foundingLay = 3.5f;      // Eier je Tag in der Gründung
        float firstEggDays = 4.0f;     // Tage vom Eingraben bis zum ersten Ei
        float queenReserve = 12.5f;    // mg Reserve in der Gründung (27,6 -> 15,1 mg)
        float reserveSpread = 0.4f;    // Königinnen gründen mit verschieden viel Reserve: × exp(±das), gleichverteilt (Annahme, Kolonien streuen 18 ± 8)
        float naniticCost = 0.85f;      // mg Reserve je Gründungs-Arbeiterin (angepasst: 18 Arbeiterinnen nach dem 1. Winter)
        float starvedEaten = 0.15f;    // so viele ganz ausgehungerte Larven fressen die Arbeiterinnen je Kolonietag und verfüttern sie an die anderen (Brutkannibalismus bei Eiweißmangel, Zahl ist Annahme), 0 = aus
        float starvedMean = 0.3f;     // nur wenn alle Larven zusammen im Mittel weniger satt sind als das (Annahme)
        float starvedDays = 5.0f;     // und das so viele Kolonietage am Stück: nach dem Winter sind alle Larven kurz leer (Annahme)
        float eggMeal = 0.05f;         // mg Reserve je gefressenem eigenem Ei (Notfall in der Gründung, Annahme)
        float aloneReserve = 5.0f;     // mg Reserve, mit der eine Königin ohne Arbeiterinnen wieder selbst Brut pflegt (Annahme)
        float aloneRefill = 30.0f;     // Tage, in denen gepflegte Königinnen diese Reserve wieder auffüllen (Annahme)
        float aloneAfter = 0.5f;       // Tage ohne pflegende Arbeiterin, bis sie selbst pflegt (gemessen: in unter 24 h, Majidifar 2024)
        float dietDeath = 25.0f;       // Sterberisiko im Nest, solange sie nur von Eiweiß leben (5:1), als Vielfaches von gutem Futter
        float dietStrain = 1.4f;      // Schaden, der nach dem ersten Tag davon bleibt: Zuschlag auf das Sterberisiko (angepasst: ein Tag kostet 20 % Lebenszeit)
        float dietStrainMax = 3.0f;    // mehr bleibender Schaden sammelt sich nicht an (Annahme)
        float normalWorkers = 75.0f;   // ab so vielen Arbeiterinnen schlüpfen normal große Tiere (Kramer 2016)
        float rivalWin = 0.75f;        // Kampf der Gründerinnen: so oft siegt die fruchtbarere (Teggers 2021)
        float rivalDays = 3.0f;        // so viele Tage nach der ersten Arbeiterin beginnt im Mittel der Kampf (Annahme)
        float orphanDays = 14.0f;      // so lange nach dem Tod der Königin legen Arbeiterinnen eigene Eier (Annahme)
        float orphanLay = 1.0f;        // unbefruchtete Eier je 100 Arbeiterinnen und Tag; daraus werden Männchen (Annahme)
        float founderFertility = 0.0f; // Fruchtbarkeit der Gründerin (0,67-1,44), 0 = aus der Nest-Nummer. Tochterkolonien erben sie
        float founderDay = 200.0f;     // Tag des Hochzeitsflugs (20. Juli)
        // --- Jahresuhr
        float waveDays = 140.0f;       // Abstand von Legeschub zu Legeschub
        float layDays = 115.0f;        // so lange legt sie je Schub (danach Pause bis zum nächsten)
        float wavePeak = 20.0f;        // Tag mit der höchsten Legerate (die Eizahl gipfelt dann um Tag 20-40)
        float pupateDays = 105.0f;     // nach diesem Tag des Schubs verpuppen sich Larven nicht mehr (Larvenruhe)
        float coolDormancy = 0.05f;    // um 20 °C gehen so viele Larven je Tag in Ruhe (ohne Kälte erlebt zu haben; danach ein Viertel; Annahme)
        float noColdStrength = 0.5f;   // Legerate eines Schubs ohne vorherige Kälte
        float coldTemp = 12.0f;        // höchstens so warm zählt als Kälte
        float coldDays = 90.0f;        // so viele Kältetage setzen die Uhr zurück
        float wakeDays = 9.0f;         // Tage in der Wärme, bis nach der Kälte das erste Ei kommt
        // --- Kalender des Halters (Temperatur-Grundwert übers Jahr)
        bool winter = true;            // Winterruhe geben
        bool skipWinter = true;        // Winterruhe automatisch vorspulen
        float summerTemp = 25.0f;
        float winterTemp = 7.0f;       // +7 °C kostet weniger Arbeiterinnen als +2 °C
        float warmDay = 74.0f;         // 15. März: es wird wärmer (2 °C je Tag)
        float coolDay = 274.0f;        // 1. Oktober: es wird kühler (1 °C je Tag)
        // --- Sterblichkeit je Kolonietag
        float dieIndoor = 0.001f;
        float dieForager = 0.003f;
        float oldAge = 300.0f;         // ab hier verdoppelt sich das Risiko ...
        float oldDouble = 100.0f;      // ... alle so viele Tage
        float coldStupor = 1.7f;       // Kältestarre aktiver Arbeiterinnen (°C)
        float coldStuporWinter = -3.7f; // ... nach der Winterruhe
        float heatStupor = 42.0f;      // Hitzestarre ab dieser Temperatur (°C, Annahme innerhalb 39-50)
        float heatRecover = 600.0f;    // Erholung aus der Hitzestarre (s Verhaltenszeit, etwa 10 min)
        float queenLife = 9000.0f;     // mittlere Lebensdauer der Königin (rund 25 Jahre)
        // --- Geschlechtstiere und Schwarmflug
        int sexualWorkers = 4000;      // ab so vielen Arbeiterinnen (kleinere Terrarien: siehe sexualFill)
        float sexualFill = 0.5f;       // ... oder ab diesem Anteil von antCount, gezählt nach dem Winter, wenn die Kolonie am kleinsten ist (Annahme)
        float sexualYears = 3.0f;      // und frühestens in diesem Alter der Kolonie
        float sexualShare = 0.4f;      // Anteil der überwinterten Larven, die Geschlechtstiere werden (Annahme)
        float maleDay = 171.0f;        // Männchen schlüpfen erst ab diesem Tag (20. Juni), kurz vor der Flugzeit (Tag ist Annahme)
        float gyneDays = 14.0f;        // so lange mästen sich Jungköniginnen von 4 auf 15,5 mg, erst dann fliegen sie (Dauer ist Annahme)
        float flightTemp = 13.0f;      // Schwarmflug nur über dieser Temperatur
        float flightWind = 6.3f;       // und unter diesem Wind (m/s)
    };
}
