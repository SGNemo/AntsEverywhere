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
        float checkSeconds = 1.0f;        // eine freie Ameise prüft etwa einmal je Sekunde Verhaltenszeit
        float startRate = 0.05f;          // Anfangen je s bei vollem Reiz (× Reiz^n/(Reiz^n+Schwelle^n)); Sammeln/Kundschaften: Raten aus Paket I
        float colonySpread = 0.8f;        // Sammeln/Kundschaften/Läuse/Wasser: Schwelle × exp(Streuung · Zufall je Ameise) – feste Sammlerinnen
        float digStartRate = 0.003f;      // Graben: Anfangen je s bei vollem Reiz (Gräberinnen ~15 % der Freien; Toffin 2009: halbe Fläche nach 9–12 h)
        float digFreshShare = 0.9f;       // Grab-Reiz: so viel Anteil kommt von frischen Grabstellen (Rest: Gedränge)
        float digFreshLoads = 8.0f;       // ... so viele frische Ladungen je Zone geben den vollen Reiz
        float idleStop = 0.05f;           // ohne Aufgabe unterwegs (Explore): so schnell (je s) wieder ruhen
        float stopRate = 0.005f;          // Aufhören je s (im Mittel 200 s am Stück)
        float stimGrow = 0.01f;           // Reiz wächst je s um so viel × Bedarf (0..1)
        float stimWork = 0.005f;          // ... und sinkt je s um so viel × Summe der Effizienzen (1 Ameise baut den vollen Reiz in 200 s ab)
        float ageFull = 80.0f;            // Altersfaktor der Schwellen: von 0,5 (Schlupf) bis 2 nach so vielen Kolonietagen (und umgekehrt)
        float sizeEffect = 0.4f;          // große Arbeiterinnen bleiben eher innen (Schwelle innen × (1 − e·(Größe−1)))
        float coldCluster = 10.0f;        // unter dieser Temperatur (°C) keine Aufgaben: Traube in der Tiefe
        // Sammeln/Kundschaften als Anteil der Kolonie (bis Paket I seine Reize liefert)
        float forageShare = 0.08f;        // satte Kolonie: so viele Arbeiterinnen draußen suchen/sammeln
        float forageHunger = 0.25f;       // ... plus so viel × Hunger der Kolonie
        float scoutShare = 0.02f;         // Kundschafterinnen (ohne Futterort)
        // Ruhe in Gruppen (Depickère 2004, Cassill 2009)
        float leaveInner = 0.01f;         // Ruhegruppe verlassen je s, Innendienst: geteilt durch (1 + Nachbarinnen)
        float leaveForager = 0.03f;       // ... Sammlerinnen
        float sleepRate = 0.03f;          // einschlafen je s (wach und ohne Aufgabe), mal (1 + Nachbarinnen)
        float minAwake = 150.0f;          // nach dem Aufwachen (oder einer Aufgabe) so viele s wach, bevor sie wieder einschlafen kann
        float sleepAlone = 0.2f;          // ... allein schläft sie so viel seltener ein (Faktor statt 1 + 0 Nachbarinnen)
        float huddleInner = 1.2f;         // Anziehung zu schlafenden Nestgenossinnen (Innendienst: ein dichter Haufen)
        float huddleForager = 0.3f;       // ... Sammlerinnen (mehrere kleine, wechselnde Haufen)
        float foragerDays = 40.0f;        // ab diesem Alter (Kolonietage) zählt eine Ameise für die Ruhe als Sammlerin
    };
}
