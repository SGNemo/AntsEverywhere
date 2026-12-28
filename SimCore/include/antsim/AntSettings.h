// Port von Assets/AntSim/Runtime/AntSettings.cs: Einstellungen und Daten des Ameisenverhaltens
// (AntState, NestStart, AntSettings, AntParams, CrowdGrid, Ant, AntIntent, Brood, AntStat, ChamberUtil).
// Namen und Rechenschritte 1:1 wie in C# (siehe SimCore/PORTING.md).
#pragma once
#include <cstdint>
#include "antsim/umath.h"
#include "antsim/SimTypes.h"
#include "antsim/ColonySettings.h"
#include "antsim/HabitatSettings.h"
#include "antsim/ForagingSettings.h"
#include "antsim/YearSettings.h"
#include "antsim/HygieneSettings.h"
#include "antsim/TaskSettings.h"
#include "antsim/AlarmSettings.h"
#include "antsim/ConnectSettings.h"

namespace AntSim
{
    struct AntState
    {
        static constexpr byte Explore = 0; // Gräberin: sucht eine Grabstelle oder gräbt
        static constexpr byte Carry = 1;   // trägt ein Korn nach draußen
        static constexpr byte Unborn = 2;  // noch nicht geschlüpft (liegt noch als Brut in der Brutkammer)
        static constexpr byte Rest = 3;    // ruht in einer Kammer (Amme: bei der Brut)
        static constexpr byte Queen = 4;   // die Königin (bleibt in der Brutkammer)
        static constexpr byte Forage = 5;  // Sammlerin: sucht draußen Futter, trinkt und bringt es im Kropf heim
        static constexpr byte BroodCarry = 6; // Amme trägt ein Stück Brut in eine andere Kammer
        static constexpr byte CorpseCarry = 7; // trägt eine tote Nestgenossin hinaus zum Abfallhaufen (broodItem = Leiche)
    };

    /// Wo die Königin ihr Nest beginnt.
    enum class NestStart : int
    {
        Vorne = 0,    // nah an der vorderen Scheibe (0–20 mm dahinter): man sieht das Nest von vorne
        Zufaellig = 1 // irgendwo im Erdblock oder an einer beliebigen Scheibe (realistischer, vorne oft wenig zu sehen)
    };

    /// Einstellungen für das Verhalten der Ameisen (graben, tragen, ablegen, Duftstoffe, Kammern, Königin, Brut, Rollen).
    /// Einheit für Längen: Zentimeter, Zeit: Sekunden. (Sandphysik steht in SoilSettings.)
    struct AntSettings
    {
        // --- Ameisen
        int antCount = 400;               // Koloniegröße (Ziel, wenn die Kolonie wächst)
        float traitSpread = 0.15f; // jede Ameise ist etwas anders (Grabeifer, Tempo), ±15 %
        bool colonyGrows = true;          // Bau in Stufen: Kolonie startet klein, neue Arbeiterinnen schlüpfen nach und nach
        int startWorkers = 20;            // so viele Arbeiterinnen gibt es am Anfang
        NestStart nestStart = NestStart::Vorne; // Nestlage: vorne (gut sichtbar) oder zufällig (realistischer)
        float roundNestAtGlass = 0.5f; // rundes Glas: Anteil der Kammern, die beim Vorspulen an der Rundung entstehen (Annahme)
        float foundAtGlass = 0.35f; // so oft liegt die Gründungskammer direkt an einer Scheibe (sonst knapp dahinter bzw. im Erdblock)
        float hatchSeconds = 3.0f;          // so oft legt die Königin höchstens ein Ei (solange die Brut unter broodRatio liegt)
        float broodRatio = 0.8f;            // so viel Brut (Eier + Larven + Puppen) je Arbeiterin hält die Kolonie (Sommer: etwa so viel Brut wie Arbeiterinnen)
        int broodMin = 25;                  // ... mindestens so viel (Gründung: die Königin legt erst einmal ein Eipaket)
        int startBrood = 15;                // Gründungskolonie startet mit so viel Brut (Eier, Larven, Puppen gemischt)
        float antSpeed = 0.8f;            // cm/s, Lasius niger läuft ca. 0,5–2 cm/s
        // --- Königin und Brut (Zeitraffer: echte Dauer ca. 8–10 Wochen)
        float eggSeconds = 300.0f;          // Ei → Larve (echt ca. 3 Wochen; Verhältnis Ei : Larve : Puppe ≈ 1 : 1,2 : 1)
        float larvaSeconds = 360.0f;        // Larve → Puppe
        float pupaSeconds = 300.0f;         // Puppe → Arbeiterin (schlüpft erst, wenn in der Kolonie Platz ist)
        float broodVolume = 6.0f;           // so viel Platz (mm³) braucht ein Stück Brut in der Kammer
        float queenVolume = 60.0f;          // so viel Platz braucht die Königin (mit Hofstaat)
        float nurseVolume = 12.0f;          // Ammen sitzen dicht gedrängt auf der Brut (mm³ je Amme)
        // --- Rollen (Reizschwelle, Ulrich et al. 2021)
        float nurseAge = 1200.0f;           // so lange (s) bleibt eine junge Arbeiterin Amme bei der Brut (junge graben selten)
        float workRate = 0.01f;           // pro s: wie schnell eine Ruhende bei vollem Reiz zu arbeiten beginnt
        float stopRate = 0.01f;           // pro s: wie oft eine Gräberin wieder aufhört (Recherche: ca. 0,5–1 %/s)
        float thresholdMin = 0.15f;       // persönliche Reizschwelle zum Graben: von ...
        float thresholdMax = 0.9f;        // ... bis (jede Ameise anders)
        float nurseThreshold = 3.0f;        // Ammen graben nur, wenn ihre eigene Kammer zu eng wird
        float callowAge = 120.0f;           // so lange ist eine frisch geschlüpfte Arbeiterin noch hell und weich (Jungtier)
        float foragerAge = 3600.0f;         // ab diesem Alter (s) gehen Arbeiterinnen auch nach draußen (Außendienst, die Ältesten)
        float forageRate = 0.01f;         // pro s: wie oft eine ruhende Außendienst-Ameise hinausgeht (ca. alle 2 min)
        float sleepBout = 60.0f;            // Länge eines Schlaf-/Wachabschnitts (s); Arbeiterinnen schlafen in vielen kurzen Nickerchen (Cassill 2009)
        float awakeShare = 0.45f;           // so oft ist eine "ruhende" Innen-/Außendienst-Ameise wach und läuft Rundgänge durchs Nest
        float nurseAwake = 0.65f;           // Ammen sind öfter wach (pflegen und belecken die Brut, laufen dabei im Brutnest umher)
        float forageTime = 180.0f;          // so lange sucht sie draußen ohne Fund, dann kommt sie zurück
        float workerLifespan = 21600.0f;    // so lange (s) lebt eine Arbeiterin im Mittel im Zeitraffer (echt ca. 1 Jahr), danach rückt Brut nach
        float lifeSpread = 0.8f; // Anteil der Lebensdauer, der zufällig ist (Exponential-Verteilung; 0 = alle gleich alt)
        // --- Futtersuche (Lasius niger: Massenrekrutierung über eine Duftspur)
        float hungerForage = 4.0f;          // hungrige Kolonie: so viel mehr Außendienst-Ameisen gehen suchen (× Hunger 0..1)
        float recruitRate = 0.004f;       // pro s und heimgekehrter Sammlerin: Chance, dass eine Ruhende mit hinausgeht (Rekrutierung)
        float recruitTime = 90.0f;          // so lange (s) wirkt eine heimgekehrte Sammlerin im Nest anregend
        float fidelityRate = 0.01f;       // pro s: Sammlerin, die eine Futterstelle kennt, geht mit leerem Kropf wieder hin (Ortstreue)
        float memoryFollow = 2.5f;        // wie zielstrebig sie zur gemerkten Futterstelle läuft (Grüter 2011: Gedächtnis schlägt Duftspur)
        float foodSmell = 18.0f;            // aus so vielen mm riecht eine Ameise das Futter
        float foodTrailDeposit = 1.0f;      // Duftspur je Schritt auf dem Heimweg mit vollem Kropf (mehr, wenn die Kolonie hungert)
        float foodTrailFollow = 4.0f;       // wie stark Suchende der Futterspur folgen
        float foodTrailHalfLife = 240.0f;   // Halbwertszeit der Futterspur in s (Zeitraffer)
        // --- Körpergröße (Lasius niger: 3–5 mm, die ersten Arbeiterinnen kleiner)
        int naniticWorkers = 25;          // so viele erste Arbeiterinnen sind Nanitics (klein)
        float naniticSize = 0.75f;        // deren Größe relativ zu einer normalen Arbeiterin
        float sizeSpread = 0.12f;         // Streuung der Größe bei normalen Arbeiterinnen (±2× davon, Mitte häufiger)
        int baseCapacity = 8;             // so viele Achtel-Körner trägt eine normal große Arbeiterin (wächst mit dem Körpergewicht)
        // --- Brut umlagern (Puppen kommen in eine tiefe Kammer, Brut liegt unten)
        float broodMoveRate = 0.3f;       // pro s und Puppe: wie oft eine Amme in der Nähe sie in die Puppenkammer trägt
        int queenMoveWorkers = 60;        // ab so vielen Arbeiterinnen zieht die Königin in eine tiefere Kammer um
        float queenMoveDepth = 20.0f;       // ... wenn diese mindestens so viele mm tiefer liegt
        float pupaChamberSwitch = 8.0f;     // (alt, nicht mehr benutzt – Puppenkammer folgt jetzt der Wärme, siehe tempSwitch)
        // --- Wärme: Lampe über dem Terrarium, Tag und Nacht. Die Erde wird von oben gewärmt, tiefer schwankt es weniger
        //     und später. Ammen tragen die Puppen in die Kammer, deren Wärme am besten passt (tagsüber eher oben).
        float dayLength = 1800.0f;          // ein Tag (Lampe an + aus) in Sekunden Zeitraffer
        float tempMean = 22.0f;             // mittlere Erdtemperatur (°C)
        float tempSwing = 5.0f;             // so viel wärmer (Tag) / kälter (Nacht) ist es direkt unter der Oberfläche
        float tempDepth = 30.0f;            // nach so vielen mm Tiefe ist die Schwankung auf ein Drittel gedämpft
        float pupaTemp = 27.0f;             // Wunsch-Wärme der Puppen (Lasius: warm, 25–30 °C)
        float tempSwitch = 0.15f;           // Puppen ziehen erst um, wenn eine Kammer um so viel °C besser passt (Annahme; nachts sind tiefe Kammern nur 0,3–0,7 °C wärmer als flache)
        float larvaGrown = 0.4f;            // Anteil ihrer Entwicklung, ab dem Larven der Wärme folgen; kleinere bleiben bei der Königin (Annahme)
        float larvaSwitch = 0.4f;           // Larven folgen erst später als die Puppen: hin ab dem Doppelten, zurück unter diesem Unterschied (°C)
        // --- Graben
        float digDuration = 3.0f;           // (alt, nicht mehr benutzt – siehe digSeconds)
        float digSeconds = 15.0f;           // Lockern und Pressen einer Ladung (Studien-Doc: 10–30 s, 3–7 Anläufe); kleine brauchen länger
        float khDrop0 = 0.025f;             // Khuong 2016: Ablegen draußen, Rate je s = khDrop0 + khDropN · n (n = lose Krümel in den 26 Nachbarzellen)
        float khDropN = 0.11f;
        int khMaxLoads = 26;                // so viele Krümel zählen höchstens (Messbereich: 26 Nachbarn mit je einem Krümel)
        int pressShoulder = 6;             // ... aber nur, wo von den acht Stellen ringsum so viele fast gleich hoch sind: ein Wall wächst in die Breite, einzelne Türme entstehen nicht (Annahme)
        float pressBuild = 0.3f;            // ab so viel frischem Bauduft (je Krümel 1) drücken sie feuchte Krümel draußen fest an, 0 = nie (Annahme)
        int roofHeight = 4;                 // ab dieser Höhe in mm (Körperlänge) bauen Ameisen seitlich an Wände und Pfeiler an, so entstehen Dächer (Khuong 2016)
        float khPick = 0.029f;              // Khuong 2016: lose Krümel draußen aufheben, Rate je s = khPick / n (Einzelkrümel eher, Haufen kaum)
        int maxDiggers = 2;                 // höchstens so viele Gräberinnen je 4-mm-Zone (≈ 1 je 2 mm Wand); sonst Umkehr (Aguilar 2018)
        float jamTurn = 0.5f;               // Chance, bei Stau an der Grabstelle umzukehren statt zu warten
        float wetStop = 0.8f;               // ab dieser Feuchte gilt Erde als nass: dort wird nicht hineingegraben ...
        float wetStopDist = 12.0f;          // ... und schon so viele mm davor aufgehört (Pielström und Roces 2014)
        float backfillChance = 0.004f;      // Chance je Schritt, Aushub in einem verlassenen Gang-Ende oben im Nest abzulegen (ca. 2 % des Nests)
        float backfillDepth = 70.0f;
        float digDryCost = 0.6f;            // trockene Erde (Feuchte 0): Ladung dauert so viel länger (Anteil)
        float digWetCost = 1.0f;            // sehr nasse Erde (Feuchte ≥ 0,8): Ladung dauert so viel länger
        bool quarterLoads = true;           // eine Ladung = ¼ Zelle (Sandphysik), große Ameisen tragen 2 Ladungen
        int bigLoadCapacity = 11;           // ab dieser Tragkraft (Achtel-Zellen, normal 8) 2 Ladungen je Gang        // Wiederverfüllen nur in den oberen so vielen mm (García Ibarra 2023: 1–7 cm)
        float digChance = 0.00005f;       // Grundwahrscheinlichkeit pro Schritt, ein Korn zu lösen
        float digPheromoneBoost = 5.0f;     // wie stark Grab-Duft das Graben anregt
        float branchChance = 0.006f;      // Graben ohne Grabduft (neuer Seitengang aus einer alten Gangwand), relativ – selten, sonst Wurzelwerk
        float tipSharpness = 25.0f;         // wie stark enge Gang-Enden bevorzugt werden (macht Gänge statt Höhlen)
        float tunnelWidth = 0.3f;         // Gangweite (Offenheit am Gang-Ende, ab der kaum noch gegraben wird): 0,3 ≈ 2,8 mm
        float tunnelSizeWidth = 0.25f;    // große Arbeiterinnen graben breitere Gänge (je Größen-Unterschied)
        float tunnelWidthSpread = 0.04f;  // ± so viel Gangweite je Gangabschnitt (ca. 1 cm), fest je Ort
        float slope = -0.25f;             // Lieblings-Neigung der Gänge (-1 = senkrecht runter, 0 = waagrecht)
        float slopeWidth = 0.5f;          // wie streng die Neigung eingehalten wird (kleiner = strenger)
        float mergeAvoid = 0.1f;          // in einen schon vorhandenen Gang durchbrechen: so viel seltener
        float glassStick = 1.5f;          // Gänge an der Scheibe bleiben eher an der Scheibe (Wandvorliebe, echt nur schwach: 66 %)
        float bottomMargin = 12.0f;         // so viele mm über dem Glasboden wird nicht mehr nach unten gegraben
        float deepBranch = 0.0f;   // junges, noch flaches Nest: neue Gänge nach unten um diesen Faktor häufiger; 0, seit deepFocus einen einzigen Schacht zieht (viele Gänge nebeneinander machen das Nest flacher)
        float targetDepth = 0.85f; // erst tief: bis das Nest so tief ist (Anteil der Erdhöhe), gehen Gänge steiler runter
        float depthPerSize = 150.0f;  // so tief (mm) darf das Nest von 150 Arbeiterinnen höchstens werden, 0 = immer targetDepth ...
        float depthPower = 0.4f;          // ... kleinere Kolonien flacher, Tiefe ∝ Zahl hoch das (Annahme; bei gleicher Form wäre es 1/3)
        float depthLead = 70.0f;          // ... und höchstens so viele mm unter die tiefste ausgebaute Kammer: dann ist erst wieder eine Kammer dran (Annahme), 0 = aus
        float depthPerVolume = 26.0f;     // ... es sei denn, das Nest hat schon viel Raum: so viele mm × (Hohlraum in cm³) hoch 0,65 sind immer erlaubt (Annahme)
        float depthLate = 140.0f;          // nach dem Anfang geht es deutlich tiefer: Der Schacht läuft dann um so viele mm weiter voraus (Annahme; Studien 140 bis 190 mm), 0 = aus
        float depthLateFrom = 13.0f;      // ... Anfang = bis das Nest so viele mm³ je Arbeiterin hat, mindestens aber 2 cm³ (Annahme)
        float lateFocus = 5.0f;           // ... dann deepFocus so groß: es wächst vor allem das tiefste Gang-Ende (Annahme)
        float lateFirst = 0.95f;          // ... und deepFirst so groß, solange der Schacht noch nicht tief genug ist (Annahme)
        float lateSlope = -0.45f;          // ... und deepSlope: der tiefe Schacht läuft schräg statt wie ein Spieß senkrecht (Annahme)
        float deepFirst = 0.3f;           // solange das Nest noch flach ist, werden Kammern um so viel seltener erweitert (erst Schacht, dann Kammern; García Ibarra 2023), 0 = aus
        float deepFirstCrowd = 1.0f;      // dasselbe für sehr große Kolonien (ab 1000 Tieren zunehmend, voll ab 1400), solange das Nest noch keine deepFirstUntil tief ist: sonst zieht der Ausbau der Kammern zu viele von den Futterstraßen ab (Annahme)
        float deepFirstUntil = 60.0f;     // ... Tiefe in mm, danach bauen auch sie Kammern wie alle anderen (Annahme)
        float deepFocus = 2.0f;          // ... und Gänge wachsen vor allem am tiefsten Ende: je 10 mm darüber um e hoch −so viel seltener, 0 = aus
        float sideFocus = 0.0f;           // ... aber Seitengänge weiter oben wachsen immer mindestens so stark mit, und zwar flach (Neigung slope). Echte Nester sind breit und verzweigt (Leckie 2025, Zenodo 15353580: 57 % der Ganglänge flacher als 15 Grad); Stärke ist Annahme, 0 = aus
        float galleryGo = 1.0f;           // Seitengänge laufen als Galerien weiter: so oft geht es nach je 7 mm noch ein Stück weiter (Leckie 2025: breite, verzweigte Netze), 0 = aus
        float galleryStart = 0.1f;       // ... und so oft (je gegrabener Zelle im Gang) beginnt eine neue am Schacht (Annahme)
        float galleryFrom = 25.0f;        // ... ab dieser Nesttiefe (mm) wächst das Nest nur noch über Galerien und Kammern, vorher als Schacht (Annahme)
        float galleryFromCrowd = 60.0f;   // ... ab 1000 Tieren erst ab dieser Tiefe (mm), dazwischen gleitend: sonst fehlen in Echtzeit die Sammlerinnen (Test 17)
        float galleryDeep = 1.0f;         // ... und so oft geht es am tiefsten Ende schräg weiter hinab, solange das Nest noch tiefer werden soll (Annahme)
        float galleryCrew = 10.0f;       // ... auf so viele Arbeiterinnen kommt ein offenes Gang-Ende (dazu zwei), an dem gegraben wird; bis 60 Tiere höchstens 8, ab 150 dieser Wert (Annahme: mit weniger Enden zerfällt in kleinen Kolonien der Ruhehaufen)
        float galleryWander = 0.3f;       // ... und sie winden sich: so oft (je mm) weicht der Gang um 1 mm zur Seite aus, halb so oft in der Höhe (Annahme), 0 = schnurgerade
        float galleryGap = 6.0f;          // ... mit so vielen mm Erde bis zum nächsten Hohlraum, wenn es geht (Annahme)
        float galleryOut = 6.0f;          // ... und eher vom Schacht weg (Annahme), 0 = gleich gern in jede Richtung
        float nestVaries = 0.4f;         // so stark unterscheiden sich Kolonien darin, ob sie eher tief oder eher breit bauen (Leckie 2025: gleich große Kolonien, sehr verschiedene Nester), 0 = alle gleich
        float galleryDemand = 0.08f;      // neue Gänge und Eingänge, solange so viel Nest noch fehlt (Grab-Reiz 0..1)
        float galleryReach = 35.0f;       // ... bis so viele mm vom Schacht (bei 150 Tieren), weiter draußen zieht es sie wieder zurück, so bleibt das Nest in der Mitte (Annahme)
        float shaftReach = 12.0f;         // ... der Schacht nach unten dagegen nur so viele mm: er windet sich um die Mitte, statt als gerader Spieß schräg davonzulaufen (Annahme), 0 = wie die Galerien
        float galleryHigh = 60.0f;        // ... vor allem weit oben: je so viele mm tiefer um e seltener (Leckie 2025, Wang 1995: das Gangnetz liegt flach unter der Oberfläche), 0 = überall gleich
        float chamberCrew = 45.0f;        // auf so viele Arbeiterinnen kommt eine Kammer (dazu zwei), mehr werden nicht angelegt (Leckie 2025: 4,9 Kammern bei 200 Tieren), 0 = ohne Grenze
        float chamberAside = 0.0f;        // so viel seltener entsteht eine Kammer direkt unter dem Eingang (näher als 15 mm an der Achse), 1 = überall gleich (Annahme)
        float galleryCalm = 0.002f;        // ... und so stark wird sonst noch waagerecht gegraben, wo keine Galerie vorgezeichnet ist (Annahme), 1 = wie ohne Galerien
        float galleryRoom = 0.2f;         // ... und so oft (alle 7 mm) liegt daran eine Kammer (Annahme)
        float shaftApart = 0.15f;         // ... und so viel seltener geht ein Schacht in die Tiefe, wenn 5 mm daneben schon Hohlraum ist (je Seite, Annahme), 1 = aus
        float galleryFork = 0.1f;        // ... und so oft gabeln sie sich dabei (Annahme, Ziel: eine Kreuzung alle 1 bis 1,5 cm)
        float galleryDown = 0.15f;        // ... und so oft geht ein Stück schräg nach unten statt waagerecht (Leckie 2025: gut die Hälfte der Länge fast waagerecht)
        float galleryNest = 60.0f;        // ... höchstens eins je so vielen mm³ Nest, damit ein junges Nest nicht auf einmal überall wächst (Annahme)
        float galleryLoop = 0.0f;         // ... und so oft bricht einer in einen anderen Gang durch statt davor zu enden (echte Nester haben Ringe)
        float galleryUp = 2.65f;          // so viele weitere Nesteingänge haben 200 Tiere nach einem Tag, mehr mit der Wurzel aus dem Alter und schwächer mit der Zahl, höchstens 8 (Leckie 2025: 3 bis 4 Eingänge nach einem Tag, 8 nach sieben)
        float entranceDemand = 0.2f;       // solange noch Eingänge fehlen, wird auch im fertigen Nest mit diesem kleinen Reiz weitergegraben, höchstens 6 % über die Zielgröße (Annahme, Leckie 2025: Eingänge kommen bis zum siebten Tag dazu), 0 = aus
        float entranceApart = 33.0f;       // so viele mm liegen zwischen zwei Eingängen mindestens
        float deepCrowd = 7.0f;          // ... aber nur, solange am Ende Platz ist: bei so vielen Gräberinnen (im Zeitraffer bis zum Achtfachen, weil jede dort für mehrere Ladungen steht) sinkt das auf ein Drittel, dann graben sie auch daneben (Annahme), 0 = aus
        float deepSlope = -0.95f;         // Neigung der Gänge, solange das Nest noch nicht tief genug ist
        // --- Kammern (Brut, Ruhe, Vorräte)
        float nestSizeVaries = 0.3f;     // so stark unterscheidet sich ab dem dritten Tag, wie viel gleich große Kolonien graben (Leckie 2025: gleich große Kolonien, sehr verschiedene Nester; das Maß ist eine Annahme), 0 = alle gleich
        float nestDoorsVary = 0.4f;      // ... und wie viele Eingänge sie anlegen (Annahme), 0 = alle gleich
        float chamberRadiusMin = 5.5f;      // halbe Länge einer Kammer in mm: von ...
        float chamberRadiusMax = 10.0f;     // ... bis (selten auch 50 % größer)
        float chamberMain = 11.5f;        // ... halbe Länge der einen Hauptkammer, die jedes Nest einmal hat (rund 25 bis 30 mm lang, Studien-Doc: eine große neben vielen kleinen), 0 = keine
        float chamberHeight = 4.0f;       // halbe Höhe in mm → ca. 5 bis 8 mm hoch (flach wie bei echten Lasius-Nestern)
        float shaftBook = 1.0f;            // im Zeitraffer nimmt eine Gräberin am tiefsten Ende so oft auch die Zelle darunter mit (Annahme), 0 = aus
        float shaftHold = 0.003f;           // Schacht tief genug: am tiefsten Ende wird nur noch so viel weitergegraben, bis die Kammern dort fertig sind (Annahme), 1 = aus
        float branchHold = 0.3f;          // solange dort Kammern angefangen sind, entstehen auch anderswo kaum neue Gänge: nur noch so viel davon (Annahme), 1 = aus ...
        float roomCrew = 150.0f;           // ... voll, wenn auf so viele Arbeiterinnen mindestens eine angefangene Kammer kommt, sonst entsprechend schwächer (Annahme)
        float chamberStart = 0.75f;         // so weit (Anteil der vollen Breite) wird eine neue Kammer sofort ausgebaut, den Rest erst bei Gedränge
        float chamberSide = 1.1f;           // so weit neben dem Gang liegt ihre Mitte (Anteil der halben Breite), 0 = der Gang geht mitten hindurch
        float chamberSpacing = 18.0f;       // Mindestabstand zwischen Kammermitten (mm)
        float chamberLow = 12.0f;  // solange das Nest noch keine 2,5-mal so tief ist, entstehen Kammern erst ab dieser Tiefe (mm). Kammern beginnen flach: bei Lasius niger nimmt der Hohlraum mit der Tiefe ab (Tůma und Frouz 2015)
        float chamberMinDepth = 12.0f;      // erst ab 1,2 cm Tiefe
        float chamberChance = 0.04f;     // Chance je gegrabenem Gang-Korn, hier eine neue Kammer zu planen
        // Tote und Abfallhaufen (Nekrophorese; Czaczkes 2015: alle L.-niger-Kolonien legen draußen einen Abfallhaufen an,
        // Diez 2013: frische Leichen bleiben erst liegen, nach Anstieg der Ölsäure werden sie hinausgetragen)
        float corpseRipe = 120.0f;          // so lange (s, Zeitraffer) bis eine Leiche voll "nach Tod riecht" (Ölsäure)
        float corpsePick = 0.3f;            // Chance je Schritt neben einer reifen Leiche, sie aufzuheben
        float middenMinDist = 45.0f;        // Abfallhaufen mindestens so weit (mm) vom Eingang
        float middenDrop = 0.02f;           // Chance je Schritt, die Leiche draußen abzulegen (weit genug weg)
        float middenBoost = 15.0f;          // am bestehenden Abfallhaufen viel lieber ablegen (er wächst an einer Stelle)
        float corpseDecay = 3600.0f;        // so lange (s) liegt eine Leiche auf dem Haufen, dann ist sie zerfallen
        float tipChamberChance = 0.3f; // so oft (je 5 s) wird ein verlassenes Gang-Ende zur Kammer (weniger blinde Gänge)
        float nicheChance = 0.3f;           // so oft (je 5 s) beginnt am Schacht eine Kammer als Nische (Tschinkel 2004), solange das Nest wachsen soll ...
        float chamberGap = 10.0f;           // ... dort, wo auf so vielen mm Höhe darüber und darunter noch keine Kammer liegt
        float chamberReach = 22.0f;         // ... dabei zählen nur Kammern, die waagerecht näher als so viele mm liegen: an Seitengängen entstehen auch auf gleicher Höhe welche (Annahme), 0 = alle
        float nicheMinDepth = 12.0f;        // ... und erst so tief (mm): darüber trocknet die Erde aus, dort legen die Ammen keine Brut hin
        float nicheFrom = 0.0f;             // ... und erst, wenn das Nest so tief ist (Anteil der Erdhöhe): zuerst in die Tiefe, dann Kammern
        float chamberDig = 0.15f;         // so eifrig wird in einer Kammer, die wachsen soll, gegraben (pro Schritt)
        int chamberBook = 23;             // im Zeitraffer: so viele Zellen schält eine Handlung beim Ausbau einer Kammer höchstens ab (steht für viele Ladungen), 1 = aus
        float tunnelBook = 61.0f;         // ... ebenso im Gang: so viele Zellen des Gang-Endes treibt eine Handlung höchstens voran (Annahme; Nachbau von Toffin 2009 im Zeitraffer), 1 = aus
        float restVolume = 50.0f;           // so viel Kammer-Platz (mm³) braucht eine ruhende Ameise (Kammern = Großteil des Nests)
        float exitDig = 0.5f;
        float exitDemand = 0.35f; // neue Kammer-Ausgänge nur, solange so viel Nest noch fehlt (Grab-Reiz 0..1)            // so eifrig wird ein neuer Ausgang aus einer Kammer gegraben
        float entranceDepth = 35.0f;        // Kammern bis so tief (mm) können einen weiteren Eingang nach oben bekommen
        float entranceChance = 0.8f;     // ... mit dieser Wahrscheinlichkeit
        int exitLength = 6;               // die ersten so vielen mm eines neuen Ausgangs sind vorgezeichnet
        // --- Grab-Feinheiten
        float glassOpenness = 0.35f;       // 0 = Scheibe wirkt beim Graben wie Erde, 1 = wie offener Raum
        float forwardDig = 3.0f;            // wie stark vor dem Kopf statt seitlich gegraben wird
        float wallBoost = 0.5f;           // nahe der Scheibe wird etwas lieber gegraben
        float dropChance = 0.06f;         // Ablegen an der Oberfläche pro Schritt
        float moundBoost = 2.0f;            // lieber dort ablegen, wo schon Körner liegen
        float dumpSide = 0.4f;            // Aushub liegt eher auf einer Seite des Eingangs (0 = rundherum gleich)
        float entranceAvoid = 3.0f;         // nicht direkt auf dem Eingang ablegen
        float entranceClear = 5.0f;         // im Umkreis von so vielen mm um den Eingang wird nichts abgelegt, bis zum Doppelten seltener
        float entranceWide = 2.0f;          // ein neuer Nebeneingang wird oben mit diesem Halbmesser (mm) aufgeweitet, 0 = so eng wie der Gang (Annahme, L. niger ist rund 1 mm breit, Löcher meist 3 bis 5 mm)
        float clearDig = 0.1f;            // wie eifrig lose Körner im Nest weggeräumt werden (pro Schritt)
        float plugSmell = 3.0f;           // verschüttete Gänge: am Pfropf aus losen Körnern, hinter dem ein Stück Nest liegt, riecht es so stark nach Graben (Nowbahari 2009: Cataglyphis cursor gräbt verschüttete Nestgenossinnen aus; für Lasius Annahme), 0 = aus
        float maxCarryTime = 300.0f;        // danach wird das Korn irgendwo abgelegt
        float trappedDrop = 20.0f;          // eingeschlossene Trägerin legt ihr Korn nach so vielen s ab und gräbt sich frei
        int minSurfaceSteps = 20;         // Körner mindestens so viele Schritte vom Eingang weg tragen
        float persistence = 1.4f;         // Neigung geradeaus zu laufen
        float surfacePersistence = 2.5f;  // draußen laufen Ameisen gerader (freie Weglänge ca. 1–1,5 cm)
        float upBias = 1.3f;              // Trägerinnen laufen nach oben (wenn sie den Weg noch nicht kennen)
        float homeBias = 0.7f;            // draußen zurück zum Nesteingang
        float homeStraight = 2.1f;        // ... mit Grab-Aufgabe nach dem Ablegen: fast gerade heim (Wegintegration, so stark wie bei Sammlerinnen; Zahl ist Annahme), 0 = aus
        float dumpStraight = 1.4f;        // Aushub: so straff läuft sie zuerst auf die Ablageseite des Nests, statt um den Eingang zu kreisen (Annahme), 0 = aus
        float downBias = 0.2f;            // Gräberinnen laufen im Nest leicht nach unten
        float navigate = 2.0f;              // wie zielstrebig Ameisen den bekannten Weg (raus / zur Kammer) nehmen
        float restPause = 8.0f;             // Ruhende bewegen sich so viel langsamer
        float trailFollow = 5.0f;
        float digFollow = 16.0f;
        int minClearance = 12;            // so viel Platz (freie Nachbarzellen von 26) braucht eine Ameise
        float glassWalk = 0.25f;          // Laufen an der Scheibe ist möglich, aber unbeliebter
        float nestVolumePerAnt = 115.0f;    // Grab-Ziel: so viele mm³ Nest pro Ameise bei bis zu 50 Tieren; erreicht wird weniger, weil jede bei ihrem eigenen Maß aufhört
        float nestVolumeFade = 0.28f;       // größere Kolonien graben je Tier weniger: × (50 / Zahl)^so viel (Toffin 2009: 50 Tiere 20 cm², 300 nur 75 cm²)
        float nestWeek = 1.0f;              // nach sieben Tagen so viel mal mehr (Leckie 2025, CT: 20,2 cm³ bei 200 Tieren) ...
        float nestAgeGrow = 0.2f;          // ... und danach mit dem Logarithmus der Zeit weiter (dort Tag 4 bis 7: 18,5 auf 20,2 cm³), 0 = aus
        float nestVolumeMin = 50.0f;        // ... aber nie weniger als so viele mm³ (Doc: 50–80 mm³ je Tier)
        float crowdAvoid = 0.4f;          // Gräberinnen gehen Gedränge aus dem Weg
        float crowding = 0.6f;            // Gedränge bremst das Graben je Ameise (lässt Gänge verzweigen)
        // --- Duftstoffe (Pheromone)
        float trailDeposit = 0.35f;
        float digDeposit = 1.0f;
        float trailHalfLife = 600.0f;       // Sekunden
        float digHalfLife = 3600.0f;          // Grabduft-Halbwertszeit (s): wenige Gräberinnen halten eine Grabstelle so lange "frisch"
        float buildDeposit = 1.0f;          // Bauduft je abgelegtem Korn
        float buildLifetime = 1000.0f;      // mittlere Lebensdauer des Bauduftes in s (Khuong 2016: 800–1200 s)
        float buildHeat = 2.0f;             // Bauduft verfliegt je 10 °C über 25 °C so viel schneller (Annahme, das Doc nennt keine Formel)
        float buildBoost = 3.0f;            // frischer Bauduft macht Ablegen wahrscheinlicher
        float buildFollow = 3.0f;           // Trägerinnen laufen draußen zum Bauduft

        // --- Studien-Dokument: je Paket eine eigene Einstellungs-Datei
        ColonySettings colony;     // zwei Uhren (Zeitraffer der Kolonie)
        HabitatSettings habitat;   // feste Umgebung
        ForagingSettings foraging; // Futtersuche
        YearSettings year;         // Königin, Brut, Jahreslauf
        HygieneSettings hygiene;   // Hygiene und Krankheit
        TaskSettings tasks;        // Arbeitsteilung und Ruhegruppen (Paket B)
        AlarmSettings alarm;       // Alarm und Fremde
        ConnectSettings connect;   // zweites Terrarium mit Schlauch
    };

    /// Blittable Kopie der Ameisen-Einstellungen für die Jobs.
    struct AntParams
    {
        float digSeconds = 0.0f, khDrop0 = 0.0f, khDropN = 0.0f, khPick = 0.0f, roofHeight = 0.0f, pressBuild = 0.0f, pressShoulder = 0.0f, jamTurn = 0.0f, wetStop = 0.0f, wetStopDist = 0.0f, backfillChance = 0.0f, backfillDepth = 0.0f;
        byte quarterLoads = 0; int bigLoadCapacity = 0; float digDryCost = 0.0f, digWetCost = 0.0f;
        int maxDiggers = 0;
        float antSpeed = 0.0f, digDuration = 0.0f, digChance = 0.0f, digPheromoneBoost = 0.0f, branchChance = 0.0f, deepBranch = 0.0f, wallBoost = 0.0f;
        float dropChance = 0.0f, moundBoost = 0.0f, dumpSide = 0.0f, entranceAvoid = 0.0f, entranceClear = 0.0f, entranceWide = 0.0f, clearDig = 0.0f, plugSmell = 0.0f, maxCarryTime = 0.0f, trappedDrop = 0.0f;
        int minSurfaceSteps = 0;
        float tunnelWidth = 0.0f, tunnelSizeWidth = 0.0f, tunnelWidthSpread = 0.0f;
        float persistence = 0.0f, surfacePersistence = 0.0f, upBias = 0.0f, homeBias = 0.0f, homeStraight = 0.0f, dumpStraight = 0.0f, downBias = 0.0f, trailFollow = 0.0f, digFollow = 0.0f, glassWalk = 0.0f;
        float crowding = 0.0f, crowdAvoid = 0.0f, tipSharpness = 0.0f, forwardDig = 0.0f, glassOpenness = 0.0f;
        int khMaxLoads = 26;
        float buildDeposit = 0.0f, buildBoost = 0.0f, buildFollow = 0.0f;
        float chamberRadiusMin = 0.0f, chamberRadiusMax = 0.0f, chamberMain = 0.0f, chamberHeight = 0.0f, chamberSpacing = 0.0f, nicheChance = 0.0f, chamberGap = 0.0f, chamberReach = 0.0f, chamberSide = 0.0f, chamberStart = 0.0f, shaftHold = 1.0f, branchHold = 1.0f, shaftBook = 0.0f, chamberBook = 1.0f, tunnelBook = 1.0f, nicheMinDepth = 0.0f, nicheFrom = 0.0f, chamberLow = 0.0f, chamberMinDepth = 0.0f, chamberChance = 0.0f, chamberDig = 0.0f;
        float restVolume = 0.0f, exitDig = 0.0f, exitDemand = 0.0f, entranceDepth = 0.0f, entranceChance = 0.0f, tipChamberChance = 0.0f;
        float corpseRipe = 0.0f, corpsePick = 0.0f, middenMinDist = 0.0f, middenDrop = 0.0f, middenBoost = 0.0f, corpseDecay = 0.0f;
        int exitLength = 0;
        int minClearance = 0;
        float trailDeposit = 0.0f, digDeposit = 0.0f;
        float deepFirst = 0.0f, deepFocus = 0.0f, sideFocus = 0.0f, galleryGo = 0.0f, galleryStart = 0.0f, shaftApart = 1.0f, galleryRoom = 0.0f, galleryCalm = 1.0f, galleryFork = 0.0f, galleryDown = 0.0f, galleryLoop = 0.0f, shaftReach = 0.0f, galleryUp = 0.0f, galleryHigh = 0.0f, galleryNest = 1.0f, galleryReach = 1.0f, galleryDemand = 0.0f, galleryWander = 0.0f, galleryOpen = 0.0f, galleryFrom = 0.0f, galleryDeep = 0.0f, galleryGap = 0.0f, galleryOut = 0.0f, chamberMax = 0.0f, chamberAside = 1.0f, entranceApart = 0.0f, slope = 0.0f, slopeWidth = 0.0f, deepSlope = 0.0f, queenMoveDepth = 0.0f, mergeAvoid = 0.0f, glassStick = 0.0f, bottomMargin = 0.0f, navigate = 0.0f, restPause = 0.0f;
        float nurseAge = 0.0f, workRate = 0.0f, stopRate = 0.0f, nurseThreshold = 0.0f, callowAge = 0.0f, foragerAge = 0.0f, forageRate = 0.0f, forageTime = 0.0f;
        float sleepBout = 0.0f, awakeShare = 0.0f, nurseAwake = 0.0f;
        float hungerForage = 0.0f, recruitRate = 0.0f, recruitTime = 0.0f, fidelityRate = 0.0f, memoryFollow = 0.0f, foodSmell = 0.0f, foodTrailDeposit = 0.0f, foodTrailFollow = 0.0f, foodTrailHalfLife = 0.0f;
        float dayLength = 0.0f, tempMean = 0.0f, tempSwing = 0.0f, tempDepth = 0.0f, pupaTemp = 0.0f, tempSwitch = 0.0f, larvaSwitch = 0.0f, larvaGrown = 0.0f;
        float broodMoveRate = 0.0f, pupaChamberSwitch = 0.0f, workerLifespan = 0.0f, lifeSpread = 0.0f, naniticSize = 0.0f, sizeSpread = 0.0f;
        int naniticWorkers = 0, baseCapacity = 0, queenMoveWorkers = 0;
        float broodRatio = 0.0f;
        int broodMin = 0;
        float eggSeconds = 0.0f, larvaSeconds = 0.0f, pupaSeconds = 0.0f, broodVolume = 0.0f, queenVolume = 0.0f, nurseVolume = 0.0f;

        static AntParams From(const AntSettings* s)
        {
            AntParams r;
            r.pressBuild = s->pressBuild; r.pressShoulder = (float)s->pressShoulder; r.digSeconds = s->digSeconds; r.quarterLoads = (byte)(s->quarterLoads ? 1 : 0); r.digDryCost = s->digDryCost; r.digWetCost = s->digWetCost; r.bigLoadCapacity = s->bigLoadCapacity; r.khDrop0 = s->khDrop0; r.khDropN = s->khDropN; r.khPick = s->khPick; r.khMaxLoads = s->khMaxLoads; r.roofHeight = (float)s->roofHeight; r.jamTurn = s->jamTurn;
            r.wetStop = s->wetStop; r.wetStopDist = s->wetStopDist; r.backfillChance = s->backfillChance; r.backfillDepth = s->backfillDepth; r.maxDiggers = s->maxDiggers;
            r.antSpeed = s->antSpeed; r.digDuration = s->digDuration; r.digChance = s->digChance;
            r.digPheromoneBoost = s->digPheromoneBoost; r.branchChance = s->branchChance; r.deepBranch = s->deepBranch; r.wallBoost = s->wallBoost;
            r.dropChance = s->dropChance; r.moundBoost = s->moundBoost; r.dumpSide = s->dumpSide;
            r.entranceAvoid = s->entranceAvoid; r.entranceClear = s->entranceClear; r.entranceWide = s->entranceWide; r.clearDig = s->clearDig; r.plugSmell = s->plugSmell;
            r.maxCarryTime = s->maxCarryTime; r.trappedDrop = s->trappedDrop; r.minSurfaceSteps = s->minSurfaceSteps;
            r.persistence = s->persistence; r.surfacePersistence = s->surfacePersistence; r.upBias = s->upBias;
            r.homeBias = s->homeBias; r.homeStraight = s->homeStraight; r.dumpStraight = s->dumpStraight; r.downBias = s->downBias; r.trailFollow = s->trailFollow; r.digFollow = s->digFollow;
            r.glassWalk = s->glassWalk; r.minClearance = s->minClearance; r.trailDeposit = s->trailDeposit;
            r.digDeposit = s->digDeposit; r.crowding = s->crowding; r.crowdAvoid = s->crowdAvoid;
            r.buildDeposit = s->buildDeposit; r.buildBoost = s->buildBoost; r.buildFollow = s->buildFollow;
            r.tipSharpness = s->tipSharpness; r.tunnelWidth = s->tunnelWidth; r.tunnelSizeWidth = s->tunnelSizeWidth;
            r.tunnelWidthSpread = s->tunnelWidthSpread; r.forwardDig = s->forwardDig; r.glassOpenness = s->glassOpenness;
            r.chamberRadiusMin = s->chamberRadiusMin; r.chamberRadiusMax = s->chamberRadiusMax; r.chamberMain = s->chamberMain;
            r.chamberHeight = s->chamberHeight; r.chamberSpacing = s->chamberSpacing; r.tunnelBook = s->tunnelBook; r.nicheChance = s->nicheChance; r.chamberGap = s->chamberGap; r.chamberReach = s->chamberReach; r.chamberSide = s->chamberSide; r.chamberStart = s->chamberStart; r.shaftHold = s->shaftHold; r.branchHold = s->branchHold; r.shaftBook = s->shaftBook; r.chamberBook = (float)s->chamberBook; r.nicheMinDepth = s->nicheMinDepth; r.nicheFrom = s->nicheFrom; r.chamberMinDepth = s->chamberMinDepth; r.chamberLow = s->chamberLow;
            r.chamberChance = s->chamberChance; r.chamberDig = s->chamberDig; r.restVolume = s->restVolume;
            r.corpseRipe = s->corpseRipe; r.corpsePick = s->corpsePick; r.middenMinDist = s->middenMinDist;
            r.middenDrop = s->middenDrop; r.middenBoost = s->middenBoost; r.corpseDecay = s->corpseDecay;
            r.tipChamberChance = s->tipChamberChance; r.exitDig = s->exitDig; r.exitDemand = s->exitDemand;
            r.entranceDepth = s->entranceDepth; r.entranceChance = s->entranceChance; r.exitLength = s->exitLength;
            r.slope = s->slope; r.slopeWidth = s->slopeWidth; r.deepSlope = s->deepSlope; r.deepFirst = s->deepFirst; r.deepFocus = s->deepFocus; r.sideFocus = s->sideFocus; r.galleryUp = s->galleryUp; r.shaftReach = s->shaftReach; r.galleryHigh = s->galleryHigh; r.galleryNest = s->galleryNest; r.galleryDemand = s->galleryDemand; r.galleryWander = s->galleryWander; r.galleryFrom = s->galleryFrom; r.galleryDeep = s->galleryDeep; r.galleryGap = s->galleryGap; r.galleryOut = s->galleryOut; r.chamberAside = s->chamberAside; r.entranceApart = s->entranceApart; r.galleryGo = s->galleryGo; r.shaftApart = s->shaftApart; r.galleryRoom = s->galleryRoom; r.galleryCalm = s->galleryCalm; r.galleryStart = s->galleryStart; r.galleryFork = s->galleryFork; r.galleryDown = s->galleryDown; r.galleryLoop = s->galleryLoop; r.queenMoveDepth = s->queenMoveDepth;
            r.queenMoveWorkers = s->queenMoveWorkers; r.mergeAvoid = s->mergeAvoid; r.glassStick = s->glassStick;
            r.bottomMargin = s->bottomMargin; r.navigate = s->navigate; r.restPause = s->restPause; r.nurseAge = s->nurseAge;
            r.workRate = s->workRate; r.stopRate = s->stopRate; r.nurseThreshold = s->nurseThreshold; r.callowAge = s->callowAge;
            r.foragerAge = s->foragerAge; r.forageRate = s->forageRate; r.forageTime = s->forageTime;
            r.sleepBout = s->sleepBout; r.awakeShare = s->awakeShare; r.nurseAwake = s->nurseAwake;
            r.hungerForage = s->hungerForage; r.recruitRate = s->recruitRate; r.recruitTime = s->recruitTime;
            r.fidelityRate = s->fidelityRate; r.memoryFollow = s->memoryFollow; r.foodSmell = s->foodSmell;
            r.foodTrailDeposit = s->foodTrailDeposit; r.foodTrailFollow = s->foodTrailFollow;
            r.foodTrailHalfLife = s->foodTrailHalfLife; r.broodMoveRate = s->broodMoveRate;
            r.pupaChamberSwitch = s->pupaChamberSwitch;
            r.dayLength = s->dayLength; r.tempMean = s->tempMean; r.tempSwing = s->tempSwing; r.tempDepth = s->tempDepth; r.pupaTemp = s->pupaTemp; r.tempSwitch = s->tempSwitch; r.larvaSwitch = s->larvaSwitch; r.larvaGrown = s->larvaGrown;
            r.workerLifespan = s->workerLifespan; r.lifeSpread = s->lifeSpread;
            r.naniticSize = s->naniticSize; r.sizeSpread = s->sizeSpread; r.naniticWorkers = s->naniticWorkers;
            r.broodRatio = s->broodRatio; r.broodMin = s->broodMin;
            r.baseCapacity = s->baseCapacity; r.eggSeconds = s->eggSeconds; r.larvaSeconds = s->larvaSeconds;
            r.pupaSeconds = s->pupaSeconds; r.broodVolume = s->broodVolume; r.queenVolume = s->queenVolume;
            r.nurseVolume = s->nurseVolume;
            return r;
        }
    };

    /// Eingänge der Kolonie: Hauptnest und, wenn ein zweites Terrarium angesteckt ist, das Zweignest drüben.
    struct NestDoors
    {
        int3 main;
        int3 second = int3(0, -1, 0); // y < 0 = kein Zweignest
        float settle = 0.0f;          // Anteil der Tiere, die drüben wohnen bleiben; 0 in der Kälte (alle zur Königin)

        /// Der Eingang im selben Terrarium wie Zelle c.
        int3 Near(const GridInfo& g, int3 c) const { return second.y >= 0 && g.Zone((float)c.x) == 2 ? second : main; }
        /// Wohin läuft dieses Tier heim? Wer drüben ist, zieht je nach Tier (fester Zufall) ins Zweignest oder läuft zurück.
        int3 Home(const GridInfo& g, int3 c, float trait) const
        {
            if (second.y < 0 || settle <= 0.0f || g.Zone((float)c.x) != 2) return main;
            return (float)(math::hash(uint2(math::asuint(trait), 0x2e57u)) % 1000u) < 1000.0f * settle ? second : main;
        }
    };

    /// Grobes Zählgitter (4 mm) für Gedränge: wie viele arbeitende Ameisen stehen in der Nähe?
    struct CrowdGrid
    {
        static constexpr int Cell = 4;
        int3 size;

        static CrowdGrid Create(const GridInfo& g)
        {
            CrowdGrid c;
            c.size = (g.size + Cell - 1) / Cell;
            return c;
        }
        int Count() const { return size.x * size.y * size.z; }
        int Index(int3 cell) const
        {
            int3 q = cell / Cell;
            return q.x + size.x * (q.y + size.y * q.z);
        }
    };

    struct Ant
    {
        int3 cell;                 // Zelle, in die die Ameise gerade läuft (bzw. in der sie steht)
        int3 prev;                 // Zelle, aus der sie kommt
        float progress = 0.0f;     // 0..1 auf dem Weg von prev nach cell
        float stepLength = 0.0f;   // Länge des aktuellen Schritts in Zellen (Pausen = länger)
        float3 heading;            // bevorzugte Laufrichtung
        byte state = 0;
        float carryTime = 0.0f;
        float carriedMoisture = 0.0f; // Feuchte des getragenen Korns
        int surfaceSteps = 0;      // Schritte seit dem Verlassen des Nests (mit Korn)
        int grains = 0;            // wie viele Körner diese Ameise schon getragen hat
        float eagerness = 0.0f;    // persönlicher Grabeifer (um 1)
        float pace = 0.0f;         // persönliches Lauftempo (um 1)
        float threshold = 0.0f;    // persönliche Reizschwelle fürs Graben (Ulrich et al. 2021)
        float age = 0.0f;          // Sekunden seit dem Schlüpfen (junge Arbeiterinnen sind Ammen)
        float size = 0.0f;         // Körpergröße relativ zur Arbeiterin (Königin ≈ 1,8; 0 = 1)
        int capacity = 0;          // Tragkraft in Achtel-Zellen (8 = normale Arbeiterin)
        int broodItem = 0;         // welches Stück Brut sie gerade trägt (nur bei BroodCarry)
        int3 foodMem;              // gemerkte Futterstelle (Wegintegration + Landmarken)
        byte foodKnown = 0;        // 1 = kennt eine Futterstelle
        byte foodTrip = 0;         // 1 = kehrt mit vollem Kropf heim (legt Duftspur), 2 = gerade im Nest angekommen
        Random rng;
    };

    struct AntIntent
    {
        static constexpr int None = 0;
        static constexpr int Dig = 1;
        static constexpr int Drop = 2;
        static constexpr int DropBrood = 3;
        static constexpr int PickCorpse = 4;   // target = Leiche
        static constexpr int DropCorpse = 5;
        static constexpr int HalfWay = -2;    // target bei DropCorpse: nur eine Etappe, sie liegt noch nicht auf dem Haufen
        int action = 0;
        int target = 0;  // Zellindex
        byte moved = 0;  // 1 = ist diesen Tick in eine neue Zelle angekommen
    };

    /// Ein Stück Brut (Ei, Larve oder Puppe). Liegt in der Brutkammer, aus Puppen schlüpfen Arbeiterinnen.
    struct Brood
    {
        static constexpr byte None = 0;
        static constexpr byte Egg = 1;
        static constexpr byte Larva = 2;
        static constexpr byte Pupa = 3;
        int3 cell;
        byte stage = 0;
        float age = 0.0f;   // Sekunden im jetzigen Stadium
        int worker = 0;     // (alt, nicht mehr benutzt) – beim Schlüpfen bekommt die Puppe einen freien Arbeiterinnen-Platz
        int carrier = 0;    // Ameise, die es gerade trägt (0 = liegt)
        float care = 0.0f;  // Sekunden, seit eine Amme es zuletzt beleckt hat (Verhaltenszeit)
    };

    /// Eine tote Arbeiterin. Liegt, bis sie "reif" riecht, dann trägt eine Nestgenossin sie zum Abfallhaufen.
    struct Corpse
    {
        static constexpr byte None = 0;
        static constexpr byte Lying = 1;   // liegt (im Nest oder draußen, noch nicht auf dem Haufen)
        static constexpr byte Midden = 2;  // auf dem Abfallhaufen
        int3 cell;
        byte state = 0;
        float age = 0.0f;   // Sekunden seit dem Tod
        float size = 0.0f;  // Körpergröße der Toten
        int carrier = 0;    // Ameise, die sie gerade trägt (0 = liegt)
        int last = 0;       // wer sie zuletzt trug: eine Weile trägt eine andere weiter
        int moves = 0;      // so oft aufgehoben
        float laid = 0.0f;  // age beim letzten Ablegen
        float spores = 0.0f; // Sporenlast beim Tod
    };

    /// Zähler des Ameisenverhaltens (Index in AntSystem.Stats).
    struct AntStat
    {
        static constexpr int Dug = 0;
        static constexpr int Dropped = 1;
        static constexpr int NestVolume = 2;
        static constexpr int Chambers = 3;
        static constexpr int Hatched = 4;
        static constexpr int Eggs = 5;
        static constexpr int Larvae = 6;
        static constexpr int Pupae = 7;
        static constexpr int Resting = 8;
        static constexpr int Digging = 9;
        static constexpr int Carrying = 10;
        static constexpr int Nurses = 11;
        static constexpr int Homeless = 12;
        static constexpr int Trapped = 13;
        static constexpr int Callows = 14;
        static constexpr int Foragers = 15;
        static constexpr int Outside = 16;
        static constexpr int NestWorkers = 17;
        static constexpr int PupaChamber = 18;
        static constexpr int BroodMoved = 19;
        static constexpr int Born = 20;
        static constexpr int Died = 21;
        static constexpr int QueenMoves = 22;
        static constexpr int MaxDepth = 23;
        static constexpr int FoodTrips = 24;
        static constexpr int Hungry = 25;
        static constexpr int Satiety = 26;
        static constexpr int Recruits = 27;
        static constexpr int KnowFood = 28;
        static constexpr int TipChambers = 29;
        static constexpr int Corpses = 30;       // Leichen, die noch nicht auf dem Abfallhaufen liegen
        static constexpr int MiddenCorpses = 31; // Leichen auf dem Abfallhaufen
        static constexpr int CorpsesOut = 32;    // so viele wurden schon hinausgetragen
        static constexpr int Awake = 33;         // ruhende Ameisen, die gerade wach sind (Rundgang, Brutpflege)
        static constexpr int LarvaWarm = 34;     // 1 = Larven liegen mit den Puppen in der warmen Kammer (Brutkammer zu kalt oder zu trocken)
        static constexpr int RestPlaces = 35;    // freie Ruheplätze im Nest (Boden, Wand, Decke)
        static constexpr int RestOver = 36;      // Ruhende ohne Platz
        static constexpr int RestWaiting = 37;   // Ruhende draußen vor dem vollen Nest
        static constexpr int BroodRestFull = 38; // Belegung der Ruheplätze in der Brutkammer in % (100 = voll)
        static constexpr int BroodRestPlaces = 39; // Ruheplätze in der Brutkammer (alle, auch belegte)
        static constexpr int Count = 40;
    };

    /// Kammer-Daten. Kammern sind flache, gedrehte Ellipsoide mit Lappen; an der Scheibe liegen sie als halbes Oval direkt am Glas.
    /// Kammer-Mitte w = 1 + geplante Ausgänge, + 0,5 wenn sie an einer Scheibe liegt.
    struct ChamberUtil
    {
        /// Größe nach Tiefe: am größten in der Mitte der Erde (García Ibarra 2023, Lasius niger im CT: am meisten Hohlraum in 8 bis
        /// 13 cm bei 24 cm Erde), oben und ganz unten kleiner. deep = Tiefe / Erdhöhe.
        static float DepthScale(float deep) { const float d = (deep - 0.5f) / 0.22f; return 0.85f + 0.35f * math::exp(-d * d); }

        /// Liegt q in Kammer (center, shape)? shape = Halbachsen x, y, z und w = Ausbaustufe (0..1).
        /// Drehung und Lappen ergeben sich fest aus der Lage der Kammer (Tschinkel 2004).
        static bool Inside(int3 q, float4 center, float4 shape)
        {
            if (center.w <= 0.0f) return false;
            float s = shape.w;
            float sh = 0.8f + 0.2f * s;           // Höhe wächst weniger mit als die Breite (bauchig schon früh)
            float3 d = float3(q) - center.xyz();
            float3 r = math::max(float3(shape.x * s, shape.y * sh, shape.z * s), float3(1.2f));
            uint h = Hash(center);
            // Drehung um die Hochachse. Kammern an einer Scheibe (w endet auf ,5) bleiben fast parallel zum Glas.
            bool atGlass = math::frac(center.w) > 0.25f;
            float ang = atGlass ? ((float)(h & 1023u) / 1023.0f - 0.5f) * 0.5f : (float)(h & 1023u) / 1023.0f * math::PI_F;
            if (atGlass) ang += (math::frac(center.w) - 0.5f) * (math::PI_F / 0.4f); // rundes Glas: Richtung der Wand (GlassW)
            float sa, ca;
            math::sincos(ang, sa, ca);
            if (d.y < -0.6f * r.y) return false; // ebener Boden, gewölbte Decke (Tschinkel 2004)
            float3 e = float3(ca * d.x + sa * d.z, d.y, -sa * d.x + ca * d.z) / r;
            if (math::dot(e, e) <= 1.0f) return true;
            // Lappen: 1–3 kleinere Ausbuchtungen am Rand
            int lobes = 1 + (int)((h >> 10) % 3u);
            for (int l = 0; l < lobes; l++)
            {
                uint hl = math::hash(uint2(h, (uint)l + 1u));
                float la = (float)(hl & 1023u) / 1023.0f * 2.0f * math::PI_F;
                float dist = 0.65f + 0.3f * (float)((hl >> 10) & 255u) / 255.0f;
                float scale = 0.5f + 0.3f * (float)((hl >> 18) & 255u) / 255.0f;
                float sl, cl;
                math::sincos(la, sl, cl);
                float3 off = float3(cl * r.x * dist, -0.15f * r.y, sl * r.z * dist);
                float3 lr = float3(r.x * scale, r.y * 0.85f, r.z * scale);
                float3 f = (float3(ca * d.x + sa * d.z, d.y, -sa * d.x + ca * d.z) - off) / math::max(lr, float3(1.2f));
                if (math::dot(f, f) <= 1.0f) return true;
            }
            return false;
        }

        /// Nachkommateil von w für eine Kammer an der Scheibe. Eckig ,5: längs der x-Achse (Seitenscheiben tauschen die
        /// Halbachsen). Rund ,3 bis ,7: Richtung der Wand an dieser Stelle, Halbachse x läuft am Glas entlang.
        static float GlassW(const GridInfo& g, float x, float z)
        {
            if (!g.Round()) return 0.5f;
            float2 o = g.Outward(x, z);
            float a = math::atan2(o.x, -o.y); // Tangente (−o.y, o.x) in (x, z)
            if (a > 0.5f * math::PI_F) a -= math::PI_F;
            if (a < -0.5f * math::PI_F) a += math::PI_F;
            return 0.5f + a / math::PI_F * 0.4f;
        }
        static uint Hash(float4 center) { return math::hash(int3(math::round(center.xyz()))) | 1u; }

        /// Würfel um die Kammer (für schnelle Schleifen, mit Platz für Drehung und Lappen).
        static void Bounds(const GridInfo& g, float4 center, float4 shape, int3& lo, int3& hi)
        {
            float rh = 1.75f * math::max(shape.x, shape.z) + 1.0f;
            float3 r = float3(rh, shape.y + 1.0f, rh);
            lo = math::max(int3(math::floor(center.xyz() - r)), int3(0));
            hi = math::min(int3(math::ceil(center.xyz() + r)), g.size - 1);
        }
    };
}
