// Die zweite Uhr: Koloniezeit in Tagen. Das Verhalten (Laufen, Graben, Füttern) rechnet weiter in Sekunden.
#pragma once
#include "antsim/umath.h"
#include "antsim/ColonySettings.h"

namespace AntSim
{
    struct ColonyClock
    {
        static constexpr float SecondsPerDay = 86400.0f;

        double day = 0.0;       // Koloniezeit in Tagen seit dem Start
        float dayStep = 0.0f;   // Kolonietage je Tick
        float timeLapse = 1.0f; // Z in diesem Tick
        float book = 1.0f;      // Buchungsfaktor: so oft zählt eine einzelne Handlung in der Bilanz

        /// Einen Tick weiter. Z darf sich im Lauf ändern.
        void Advance(const ColonySettings& s, float tickSeconds)
        {
            timeLapse = math::clamp(s.timeLapse, 1.0f, 1000.0f);
            dayStep = timeLapse * tickSeconds / SecondsPerDay;
            book = math::max(1.0f, timeLapse / math::max(1.0f, s.bookFrom));
            day += (double)dayStep;
        }
        /// Tageszeit 0..1 der Koloniezeit (0 = Lampe an, 0,5 = Lampe aus).
        float DayPhase() const { return (float)(day - (double)(long long)day); }
    };
}
