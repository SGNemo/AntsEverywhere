// Einstellungen für Hygiene und Krankheit (Paket K). Teil von AntSettings (ants.hygiene, Schlüssel hygiene.name).
// Nach neuen Feldern: python3 SimCore/tools/gen_settings.py
#pragma once
#include "antsim/umath.h"

namespace AntSim
{
    struct HygieneSettings
    {
        bool hygieneOn = true;          // Toiletten, Abfall, Schimmel, Sporen an
        // Toiletten (Czaczkes 2015: 1–4 Kotflecken je Nest, fast immer in Kammerecken)
        int toiletMax = 4;              // höchstens so viele Toiletten je Nest
        float toiletSpacing = 120.0f;   // erst wenn die nächste weiter weg ist (Schritte), entsteht eine neue
        float toiletLeave = 0.5f;       // liegt so lange (Kolonietage) Brut daneben, wird sie aufgegeben (Annahme)
        float gutMeal = 0.3f;           // nach so viel verdautem Futter (Anteil des Kropfs) muss eine Ameise
        float toiletPause = 4.0f;       // Dauer in s
        // Tote (Diez 2013, Myrmica rubra): Anteil der Leichen, die als tot erkannt werden
        float corpseFresh = 0.15f;      // ganz frisch
        float corpseOld = 0.8f;         // 1 bis 6 Tage alt (danach alle)
        float corpsePickStep = 0.3f;    // Chance je Schritt neben einer erkannten Leiche, sie aufzuheben
        float corpseDecayDays = 30.0f;  // so lange (Kolonietage) bleibt sie auf dem Abfallhaufen erkennbar
        // Abfall
        float scrapPerFeed = 0.02f;     // Futterrest je Larvenfütterung (Chance)
        float wastePick = 0.05f;        // Chance je s, dass eine Ameise in Reichweite reifen Abfall aufhebt
        float wasteMinAge = 15.0f;      // Abfall tragen erst ab diesem Alter in Tagen (Aufgabe für mittlere und alte Tiere)
        float wasteDecayDays = 40.0f;   // Abfall auf dem Haufen zerfällt nach so vielen Tagen
        // Schimmel (Annahme im Studien-Dokument: 3–5 Tage bei hoher Feuchte)
        float moldDaysMin = 3.0f;
        float moldDaysMax = 5.0f;
        float moldMoisture = 0.4f;      // ab dieser Bodenfeuchte schimmelt es voll, darunter 5-mal langsamer
        // Sporen
        float sporeOutside = 0.00005f;  // Keime je s draußen
        float sporeSource = 0.02f;      // Aufnahme je s neben schimmelndem Abfall (Last 0..1)
        float sporeShare = 0.1f;        // je Kontakt gleicht sich dieser Teil des Unterschieds aus
        float acidGuard = 0.5f;         // beim Futterteilen nur dieser Teil davon (saurer Kropf, Tragust 2020)
        float groomClean = 0.5f;        // so viel Last bleibt nach einem Putzvorgang
        float groomUrge = 0.05f;        // zusätzliches Putzen je s bei hoher Last
        float sporeDeath = 10.0f;       // Sterberisiko je Tag × (1 + sporeDeath × Last)
        float keepOut = 0.15f;          // ab dieser Last meiden Sammlerinnen die Brutkammer (Stroeymeyt 2018)
        float avoidMixed = 0.7f;        // so oft brechen Sammlerin und Innendienst eine Begegnung ab, wenn eine belastet ist (Zahl ist Annahme)
        float broodClean = 0.1f;        // Chance je s, dass eine Amme belastete Brut neben sich putzt und mit Säure desinfiziert
        float broodKill = 0.6f;         // ab dieser Last wird kranke Brut ausgepackt und vernichtet (Pull 2018)
    };
}
