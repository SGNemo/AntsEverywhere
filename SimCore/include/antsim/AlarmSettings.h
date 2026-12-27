// Einstellungen für Alarm, Flucht und Fremde (Paket K). Teil von AntSettings (ants.alarm, Schlüssel alarm.name).
// Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct AlarmSettings
    {
        bool alarmOn = true;
        // Duftwolke (Regnier und Wilson 1968: 2–10 cm, höchstens ~20 cm, erlischt in wenigen Minuten)
        float scentLife = 120.0f;       // mittlere Lebensdauer in s
        float scentSpread = 0.0375f;    // Ausbreitung in cm²/s (wenige mm: Sekunden, wenige cm: etwa eine Minute)
        float scentHalf = 0.02f;        // Konzentration, bei der eine Ameise halb erregt wird (legt die Reichweite fest, ~5 cm)
        float emit = 1.0f;              // Duftabgabe je s einer erregten Ameise, solange der Auslöser da ist
        // Erregung
        float exciteRise = 3.0f;        // Anstieg in s
        float exciteFade = 40.0f;       // Abklingen in s
        float adaptTime = 60.0f;        // Gewöhnung an den Duft in s: gleichbleibender Geruch erregt nicht mehr
        float exciteAct = 0.3f;         // ab hier bricht sie ihre Aufgabe ab
        float alarmPaceMin = 4.0f;      // Tempo im Gang in Körperlängen je s bei schwacher Erregung ...
        float alarmPaceMax = 7.0f;      // ... und bei voller (Solenopsis invicta: 4–7 statt 2)
        float alarmPaceOut = 10.0f;     // draußen höchstens
        // Körperzittern (Lasius niger, Dissertation Brown, Bristol 2025: wandert von Tier zu Tier, macht aktiver, auch bei Pilz; ohne Zahlen, alles Annahmen)
        float shakeTime = 1.0f;         // Dauer in s
        float shakeRate = 0.1f;         // je s bei einer Erregten, solange die Gefahr da ist
        float shakeSpore = 0.5f;        // Chance, wenn sie eine Belastete betastet
        float shakePass = 0.04f;        // Chance, dass eine Berührte mitzittert
        float shakeExcite = 0.15f;      // so weit steigt die Erregung einer Berührten (unter exciteAct: wacher, aber keine Flucht)
        float shakeRest = 30.0f;        // so lange (s) zittert sie danach nicht wieder
        // Fremde
        float recognize = 0.95f;        // Chance, eine Fremde beim Betasten zu erkennen
        float boldColony = 100.0f;      // Kolonie dieser Größe greift in der Hälfte der Fälle an, kleinere fliehen eher
        float scentBold = 0.5f;         // Alarmduft macht angriffslustig: Mut × (1 + scentBold × Erregung)
        float queenCalm = 0.7f;         // Königinnenduft dämpft Angriffe (Mut nahe der Königin, Zahl ist Annahme)
        float aphidGuard = 1.5f;        // Mut an der Blattlauspflanze (Zahl ist Annahme)
        float biteIntruder = 0.02f;     // Schaden je s, den eine Angreiferin der Fremden zufügt (1 = tot)
        float biteBack = 0.01f;         // Schaden je s, den die Fremde einer Angreiferin zufügt
        float acidEmit = 0.5f;          // Ameisensäure je s im Kampf (vertreibt)
        float guardTime = 600.0f;       // so lange (s) bleibt der Eingang nach einem Vorfall bewacht
        float guardNear = 8.0f;         // so weit (mm) vom Loch steht die Wache mindestens (Annahme)
        float guardFar = 13.0f;         // weiter weg geht sie nicht (Annahme)
        int guardColony = 100;          // ab so vielen Arbeiterinnen steht immer jemand Wache am Eingang, ab dem Vierfachen zwei (Annahme), 0 = nur nach einem Vorfall
        float intrudersPerDay = 0.0f;   // Fremde kommen von selbst (0 = nie; feste, sichere Umgebung)
        // Störung und Flucht
        float disturbTime = 45.0f;      // so lange (s) hält eine Störung den Alarm wach
        float knockDepth = 10.0f;       // Klopfen: nach so viel cm Tiefe kommt noch 1/e an (Annahme)
        float lightDepth = 1.0f;        // Licht: ebenso, es fällt nur durch den Eingang (Annahme)
        float lightShock = 0.7f;        // Stärke der Störung, wenn im Dunkeln plötzlich Licht angeht (Annahme)
        float leaveStress = 0.5f;       // ab dieser Dauerstörung räumt eine kleine Kolonie ohne tiefe Kammer das Nest (Annahme)
        float campTime = 60.0f;         // so lange (s) wartet sie draußen, wenn alle Brut dort ist (Annahme)
        float evacTime = 600.0f;        // so lange (s) bleiben Brut und Königin danach in der tiefen Kammer
    };
}
