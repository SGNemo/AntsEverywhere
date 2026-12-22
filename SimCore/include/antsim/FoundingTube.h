// Gründung im Reagenzglas (Spielstart): dieselbe Bilanz, mit der ColonyYear::Init bei startStage 1 und tubeDays die Kolonie
// ins Terrarium setzt. Gleiche Einstellungen und gleiche Nest-Nummer ergeben darum genau die Tiere, die man im Glas sah.
#pragma once
#include "antsim/ColonyYear.h"

namespace AntSim
{
    class ANTSIM_API FoundingTube
    {
    public:
        static constexpr float Step = 0.25f; // so genau rechnet die Bilanz (Tage)

        ColonyBalance Colony;                // Brood[k].id und Workers[k].id sind hier fortlaufende Nummern (>= 1), fest je Tier
        float Days = 0.0f;                   // Tage im Glas, immer ein Vielfaches von Step

        /// maxWorkers wie AntSettings::antCount.
        void Init(const YearSettings& s, uint seed, int maxWorkers);
        /// Zeit vergeht; angefangene Vierteltage merkt sich das Glas.
        void Advance(float days);
        bool QueenAlive() const { return Colony.Clock.queenDead == 0; }
        int Workers() const { return (int)Colony.Workers.size(); }
        /// Bereit fürs Terrarium: Halter warten gewöhnlich auf die ersten rund zehn Arbeiterinnen.
        bool Ready() const { return QueenAlive() && Workers() >= 10; }
        /// Trägt den Stand in die Einstellungen ein; danach SimWorld::Init mit derselben Nest-Nummer.
        void Apply(YearSettings& s) const { s.startStage = 1; s.tubeDays = Days; s.startSkipDays = 0.0f; }

    private:
        void Number();
        float rest = 0.0f;
        int next = 1;
    };
}
