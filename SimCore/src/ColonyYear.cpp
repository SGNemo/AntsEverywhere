// Regeln für Königin, Brut, Jahresuhr und Sterblichkeit + Kolonie-Bilanz zum Vorspulen (siehe ColonyYear.h).
#include "antsim/ColonyYear.h"
#include <algorithm>
#include <utility>
#include "antsim/SimWorld.h"
#include "antsim/AntJobs.h"
#include "antsim/AntNestJobs.h"
#include "antsim/NestGrowth.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace AntSim
{
    // ======================================================================== Brut

    float YearRules::DegreeDays(const YearSettings& s, byte stage)
    {
        float d = stage == Brood::Egg ? s.eggDegreeDays : stage == Brood::Larva ? s.larvaDegreeDays : s.pupaDegreeDays;
        return math::max(1.0f, d);
    }

    float YearRules::DevPerDay(const YearSettings& s, byte stage, float temp)
    {
        return math::max(0.0f, math::min(temp, s.devMax) - s.devZero) / DegreeDays(s, stage);
    }

    float YearRules::BroodDeathPerDay(const YearSettings& s, byte stage, float temp)
    {
        // Verluste laufen mit der Entwicklung mit: über alle drei Stufen bleibt broodSurvival übrig.
        float total = s.eggDegreeDays + s.larvaDegreeDays + s.pupaDegreeDays;
        float warm = math::max(0.0f, math::min(temp, s.devMax) - s.devZero);
        float r = -math::log(math::clamp(s.broodSurvival, 0.01f, 1.0f)) * warm / math::max(1.0f, total);
        // Kälte: Eier schlüpfen nicht und werden gefressen, Puppen verschwinden bis zum Winter, Larven überwintern (Kamitani 2015).
        // Die Raten je Tag sind Annahmen.
        if (temp <= s.devZero) r += stage == Brood::Egg ? 0.15f : stage == Brood::Pupa ? 0.08f : 0.0005f;
        return r;
    }

    float YearRules::LarvaCare(const YearSettings& s, int workers, int larvae)
    {
        if (larvae <= 0) return 1.0f;
        return math::saturate(s.larvaePerWorker * (float)workers / (float)larvae);
    }

    bool YearRules::MayPupate(const YearSettings& s, const SeasonClock& c)
    {
        return c.waveDay >= 0.0f && c.waveDay < s.pupateDays;
    }

    // ======================================================================== Königin

    float YearRules::Fertility(uint seed)
    {
        // logarithmisch gleichverteilt 0,67..1,44 (entspricht 30..65 Stück Brut nach 17 Tagen, Teggers 2021)
        float u = (float)(math::hash(uint2(seed, 0x51ed270bu)) % 10000u) / 10000.0f;
        return 0.67f * math::exp(u * math::log(1.44f / 0.67f));
    }

    float YearRules::FoundingReserve(const YearSettings& s, uint seed)
    {
        float u = (float)(math::hash(uint2(seed, 0x2f6b1a35u)) % 10000u) / 5000.0f - 1.0f;
        return s.queenReserve * math::exp(u * math::max(0.0f, s.reserveSpread));
    }

    float YearRules::HatchSize(const YearSettings& s, float nanitic, int workers, float fed)
    {
        float colony = math::lerp(nanitic, 1.0f, math::saturate((float)workers / math::max(1.0f, s.normalWorkers)));
        return colony * math::lerp(0.88f, 1.0f, math::saturate(fed)); // Futteranteil an der Größe ist Annahme
    }

    bool YearRules::BackToBroodCare(const YearSettings& s, SeasonClock& c, bool cared, float days)
    {
        c.careless = cared ? 0.0f : c.careless + days;
        if (c.queenDead) return false;
        if (cared) c.founding = 0;
        if (c.founding) return false;
        // Gepflegt und gefüttert setzt sie wieder Reserve an, von der sie im Notfall zehrt
        if (cared && c.reserve < s.aloneReserve) c.reserve = math::min(s.aloneReserve, c.reserve + s.aloneReserve * days / math::max(1.0f, s.aloneRefill));
        if (c.careless < s.aloneAfter) return false;
        c.founding = 1;
        return true;
    }

    bool YearRules::EatsEgg(const YearSettings& s, SeasonClock& c, int eggs, int larvae, float days, Random& rng)
    {
        if (!c.founding || c.queenDead || eggs <= 0 || larvae <= 0 || c.reserve > 0.0f) return false;
        if (rng.NextFloat() >= Chance(2.0f, days)) return false;
        c.reserve += s.eggMeal; // auch eine Schuld (Reserve < 0) wird so abgetragen
        return true;
    }

    float YearRules::ExhaustedPerDay(const YearSettings& s, const SeasonClock& c, int brood)
    {
        return c.founding && c.waveCount > 0 && brood == 0 && c.reserve < s.naniticCost ? 0.03f : 0.0f; // Annahme
    }

    float YearRules::SexualMass(const YearSettings& s, byte caste, float ageDays)
    {
        if (caste == Caste::Male) return 0.9f;
        return math::lerp(4.0f, 15.5f, math::saturate(ageDays / math::max(0.1f, s.gyneDays)));
    }

    float YearRules::DormancyPerDay(const YearSettings& s, const SeasonClock& c, float temp)
    {
        if (c.founding || temp <= s.devZero || temp >= 23.0f) return 0.0f;
        float cool = math::saturate((23.0f - temp) / 3.0f); // ab 20 °C voll (Kamitani 2015: bei 20 °C verpuppen sich viele nicht mehr)
        bool cold = c.waveCount > 1 && c.strength >= 1.0f;  // Arbeiterinnen haben Kälte erlebt
        return s.coolDormancy * cool * (cold ? 0.25f : 1.0f);
    }

    float YearRules::WaveShape(const YearSettings& s, float waveDay)
    {
        if (waveDay < 0.0f || waveDay >= s.layDays) return 0.0f;
        // steigt in wavePeak Tagen von 0,3 auf 1, fällt dann gerade auf 0. Fläche auf layDays normiert.
        float peak = math::clamp(s.wavePeak, 1.0f, s.layDays - 1.0f);
        float h = waveDay < peak ? 0.3f + 0.7f * waveDay / peak : (s.layDays - waveDay) / (s.layDays - peak);
        float area = 0.65f * peak + 0.5f * (s.layDays - peak);
        return h * s.layDays / area;
    }

    float YearRules::EggsPerDay(const YearSettings& s, const SeasonClock& c, int workers, int brood, float protein, float fertility)
    {
        if (c.queenDead || c.waveDay < 0.0f || c.meanTemp < s.layMinTemp) return 0.0f;
        if (c.founding)
        {
            // allein: rasch ein Brutpaket, dann nur noch Ersatz; ohne Reserve nichts mehr
            if (c.reserve <= 0.0f || (c.waveCount > 1 && c.reserve < 1.5f * s.naniticCost) || (float)brood >= s.foundingBrood * fertility) return 0.0f;
            return s.foundingLay * fertility;
        }
        float warm = 0.5f + 0.5f * math::saturate((c.meanTemp - s.layMinTemp) / 3.0f); // 20 °C halb, ab 23 °C voll (Annahme)
        float mean = math::min(s.layMax * math::saturate(0.25f + 0.75f * c.queenAge / math::max(1.0f, 365.0f * s.layRampYears)), s.layBase + s.layPer100 * 0.01f * (float)workers) * fertility;
        return mean * WaveShape(s, c.waveDay) * c.strength * warm * math::saturate(protein);
    }

    // ======================================================================== Jahresuhr

    bool YearRules::AdvanceClock(const YearSettings& s, SeasonClock& c, float temp, float days)
    {
        if (days <= 0.0f) return false;
        c.meanTemp += (temp - c.meanTemp) * (1.0f - math::exp(-days)); // Tagesmittel
        c.queenAge += days;
        if (temp <= s.coldTemp) { c.coldSum += days; c.warmSum = 0.0f; }
        if (c.waveDay >= 0.0f) c.waveDay += days;
        if (!c.cooled && c.coldSum >= s.coldDays)
        {
            c.cooled = 1;        // Uhr zurückgesetzt, wartet auf Wärme
            c.waveDay = -1.0f;
        }
        bool warm = c.meanTemp >= s.layMinTemp;
        bool start = false;
        float strength = 1.0f;
        if (c.waveCount == 0 && !c.cooled) // allererstes Ei der Gründungskönigin
        {
            if (warm && c.queenAge >= s.firstEggDays) start = true;
        }
        else if (c.cooled)
        {
            if (warm) c.warmSum += days;
            if (warm && c.warmSum >= s.wakeDays) start = true;
        }
        else if (c.waveDay >= s.waveDays && warm) { start = true; strength = s.noColdStrength; } // ohne Kälte: schwacher Schub
        if (!start) return false;
        c.waveDay = 0.0f;
        c.strength = strength;
        c.coldSum = 0.0f; c.warmSum = 0.0f; c.cooled = 0;
        if (c.waveCount < 255) c.waveCount++;
        return true;
    }

    float YearRules::CalendarTemp(const YearSettings& s, float doy)
    {
        if (!s.winter) return s.summerTemp;
        if (doy >= s.coolDay) return math::max(s.winterTemp, s.summerTemp - (doy - s.coolDay));
        if (doy >= s.warmDay) return math::min(s.summerTemp, s.winterTemp + 2.0f * (doy - s.warmDay));
        return s.winterTemp;
    }

    // ======================================================================== Sterblichkeit

    float YearRules::AgeDeathPerDay(const YearSettings& s, float age, bool forager)
    {
        float r = forager ? s.dieForager : s.dieIndoor;
        if (age > s.oldAge) r *= math::pow(2.0f, (age - s.oldAge) / math::max(1.0f, s.oldDouble));
        return math::min(r, 1.0f);
    }

    /// Gerade Verbindung zwischen Stützpunkten (x aufsteigend).
    static float Table(const float (*t)[2], int n, float x)
    {
        if (x <= t[0][0]) return t[0][1];
        for (int i = 1; i < n; i++)
        {
            if (x > t[i][0]) continue;
            float u = (x - t[i - 1][0]) / (t[i][0] - t[i - 1][0]), a = t[i - 1][1], b = t[i][1];
            // Risiken wachsen mit der Temperatur in Faktoren, nicht in Stufen: zwischen zwei Werten > 0 geometrisch
            return a > 0.0f && b > 0.0f ? a * math::pow(b / a, u) : math::lerp(a, b, u);
        }
        return t[n - 1][1];
    }

    float YearRules::WorkerDeathPerDay(const YearSettings& s, float age, bool forager, float diet)
    {
        // Falsches Futter verkürzt das Leben selbst (Laborversuch ohne Gefahren); das Risiko draußen kommt unverändert dazu
        float inside = AgeDeathPerDay(s, age, false);
        return inside * diet + (forager ? AgeDeathPerDay(s, age, true) - inside : 0.0f);
    }

    float YearRules::DietFactor(const YearSettings& s, float ratio)
    {
        // 1:5 ist das beste Futter, 5:1 verkürzt das Leben auf rund ein Zehntel (Dussutour & Simpson 2012); dazwischen geometrisch (Annahme).
        // dietDeath ist größer als 10, weil im normalen Leben erst das Altern nach 300 Tagen das Ende bringt.
        float u = math::saturate(math::log(math::max(ratio, 0.2f) / 0.2f) / math::log(25.0f));
        return math::pow(math::max(1.0f, s.dietDeath), u);
    }

    void YearRules::DietStrain(const YearSettings& s, float& strain, float diet, float days)
    {
        // Schon ein Tag mit 5:1 kostet mindestens 20 % der Lebenszeit, auch wenn es danach wieder gutes Futter gibt (Dussutour & Simpson 2012)
        if (diet <= 1.0f || strain >= s.dietStrainMax) return;
        float u = math::log(diet) / math::log(math::max(1.01f, s.dietDeath));
        strain += (s.dietStrainMax - strain) * (1.0f - math::exp(-u * s.dietStrain * days / math::max(0.01f, s.dietStrainMax)));
    }

    float YearRules::ClimateDeathPerDay(float t)
    {
        // Winterruhe bei +2 °C kostet mehr als bei 7-8 °C (Haatanen 2015; Höhe ist Annahme).
        // Dauerhitze 35/30 °C (Mittel 32,5): 2,5 % je Tag, 40/35 °C (Mittel 37,5) deutlich mehr (da Silva 2026).
        static const float k[6][2] = { {2.0f, 0.0015f}, {7.0f, 0.0f}, {28.0f, 0.0f}, {30.0f, 0.004f}, {32.5f, 0.025f}, {37.5f, 0.3f} };
        return Table(k, 6, t);
    }

    float YearRules::ClimateDeathAt(float t)
    {
        // Der Wert bei 35 °C ist nicht gemessen, sondern angepasst: Der Versuch mit 35/30 °C im Raum (die Tiere im Boden haben dann
        // 30,8 bis 34,3 °C) soll dieselben 2,5 % je Tag ergeben wie das Mittel 32,5 °C oben. Dazwischen geometrisch, siehe Table.
        static const float k[5][2] = { {2.0f, 0.0015f}, {7.0f, 0.0f}, {28.0f, 0.0f}, {30.0f, 0.004f}, {35.0f, 0.09f} };
        return Table(k, 5, t);
    }

    float YearRules::ShockDeathPerHour(float t, bool acclimated)
    {
        // Hitze: bis 35 °C niemand, bei 40 °C sterben rund 19 % je Stunde; darüber schnell mehr (ab 47 °C alle, Annahme).
        static const float hot[4][2] = { {35.0f, 0.0f}, {37.5f, 0.05f}, {40.0f, 0.21f}, {47.0f, 6.0f} };
        float r = Table(hot, 4, t);
        // Frost: ungewöhnt stirbt bei −2,2 °C die Hälfte, nach der Winterruhe erst um −11 °C (Willot 2026).
        float half = acclimated ? -11.0f : -2.2f;
        if (t < half + 2.0f) r += 0.69f * math::exp(math::min(6.0f, (half - t) * 2.0f));
        return r;
    }

    float YearRules::QueenDeathPerDay(const YearSettings& s, float t, bool founding, float age)
    {
        // Gründungskönigin bei 30 °C: Median 33 Tage (0,021 je Tag); 35/30 °C: 29 % in 14 Tagen (0,0245); 40/35 °C: alle binnen einer Woche.
        static const float alone[4][2] = { {28.0f, 0.0f}, {30.0f, 0.021f}, {32.5f, 0.0245f}, {37.5f, 0.7f} };
        static const float cared[4][2] = { {28.0f, 0.0f}, {30.0f, 0.008f}, {32.5f, 0.0245f}, {37.5f, 0.7f} };
        // Altersrisiko wächst gerade mit dem Alter, so dass die mittlere Lebensdauer queenLife ist (junge Königinnen sterben kaum daran).
        float life = math::max(1.0f, s.queenLife);
        return 0.5f * math::PI_F * age / (life * life) + Table(founding ? alone : cared, 4, t);
    }

    float YearRules::OrphanEggsPerDay(const YearSettings& s, const SeasonClock& c, int workers, float protein)
    {
        if (!c.queenDead || c.orphan < s.orphanDays || c.waveDay < 0.0f || c.waveDay >= s.layDays || c.meanTemp < s.layMinTemp) return 0.0f;
        return 0.01f * s.orphanLay * (float)workers * protein;
    }

    // ======================================================================== Mitgründerinnen

    void Rivals::Found(const YearSettings& s, uint seed)
    {
        for (int k = 0; k < Max; k++)
        {
            Q[k] = Queen();
            if (k + 2 > s.founders) continue;
            Q[k].alive = 1; Q[k].reserve = YearRules::FoundingReserve(s, seed + 7919u * (uint)(k + 1));
            Q[k].fertility = YearRules::Fertility(seed + 7919u * (uint)(k + 1));
        }
    }

    float Rivals::Share(float fertility) const
    {
        float sum = fertility;
        for (const Queen& q : Q) if (q.alive) sum += q.fertility;
        return sum / math::max(0.01f, fertility);
    }

    int Rivals::Eggs(const YearSettings& s, const SeasonClock& c, int brood, float fertility, float days)
    {
        if (!c.founding || Count() == 0) return 0;
        int n = 0;
        float sum = Share(fertility) * fertility;
        for (Queen& q : Q)
        {
            if (!q.alive) continue;
            SeasonClock own = c;
            own.reserve = q.reserve; own.queenDead = 0;
            q.eggDebt += days * YearRules::EggsPerDay(s, own, 0, (int)((float)brood * q.fertility / sum), 1.0f, q.fertility);
            while (q.eggDebt >= 1.0f) { q.eggDebt -= 1.0f; n++; }
        }
        return n;
    }

    void Rivals::Pay(SeasonClock& c, float mg)
    {
        float* r = &c.reserve;
        for (Queen& q : Q) if (q.alive && q.reserve > *r) r = &q.reserve;
        *r -= mg;
    }

    void Rivals::Mortality(const YearSettings& s, SeasonClock& c, float& fertility, float days, Random& rng)
    {
        if (Count() == 0) return;
        float risk = YearRules::Chance(YearRules::QueenDeathPerDay(s, c.meanTemp, c.founding != 0, c.queenAge), days);
        for (Queen& q : Q) if (q.alive && rng.NextFloat() < risk) q.alive = 0;
        for (Queen& q : Q)
            if (c.queenDead && q.alive) { c.queenDead = 0; fertility = q.fertility; c.reserve = q.reserve; c.eggDebt = q.eggDebt; q.alive = 0; }
    }

    bool Rivals::Fight(const YearSettings& s, int k, SeasonClock& c, float& fertility, Random& rng)
    {
        Queen& q = Q[k];
        bool better = fertility >= q.fertility;
        bool win = (rng.NextFloat() < s.rivalWin) == better;
        if (!win) { fertility = q.fertility; c.reserve = q.reserve; }
        q.alive = 0;
        return win;
    }

    // ======================================================================== Bilanz

    void ColonyBalance::Found(const YearSettings& s, uint seed, float flightDay)
    {
        S = s;
        Clock = SeasonClock{};
        Clock.founding = 1;
        Clock.reserve = YearRules::FoundingReserve(s, seed);
        Clock.meanTemp = s.summerTemp;
        Day = flightDay;
        Fertility = s.founderFertility > 0.0f ? s.founderFertility : YearRules::Fertility(seed);
        Others.Found(s, seed);
        Workers.clear(); Brood.clear();
        Gynes = Males = FlownGynes = FlownMales = Born = Died = EggsLaid = EggsEaten = 0;
        LifeSum = 0.0f; StarveDays = 0.0f;
        Rng = Random((seed * 2654435761u) | 1u);
    }

    int ColonyBalance::Count(byte stage) const
    {
        int n = 0;
        for (const Item& b : Brood) if (b.stage == stage) n++;
        return n;
    }

    void ColonyBalance::Advance(float days)
    {
        const float step = 0.25f;
        while (days > 1e-4f) { float d = math::min(step, days); Step(d); days -= d; }
    }

    float ColonyBalance::CalendarNest(float dayOfYear) const
    {
        float t = YearRules::CalendarTemp(S, dayOfYear);
        if (TempShift == 0.0f) return t;
        // Winterquartier: frostfrei, ein kühler Raum macht den Winter nicht noch kälter (wie Habitat::RoomTemperature)
        return math::max(t + TempShift, math::min(S.summerTemp + TempShift, S.winterTemp));
    }

    void ColonyBalance::Step(float dt)
    {
        float doy = YearRules::DayOfYear(Day);
        float temp = UseCalendar ? CalendarNest(doy)
                                 : Temp + (math::frac(Day) < 0.5f ? TempDay : -TempDay);
        int waveBefore = Clock.waveCount;
        bool wasCooled = Clock.cooled != 0;
        bool newWave = YearRules::AdvanceClock(S, Clock, temp, dt);
        float mean = Clock.meanTemp;
        int workers = (int)Workers.size();

        // --- Königin
        if (!Clock.queenDead && Rng.NextFloat() < YearRules::Chance(YearRules::QueenDeathPerDay(S, mean, Clock.founding != 0, Clock.queenAge) + YearRules::ExhaustedPerDay(S, Clock, (int)Brood.size()), dt) && S.colonyCanDie) Clock.queenDead = 1;
        Others.Mortality(S, Clock, Fertility, dt, Rng);
        if (Clock.queenDead) Clock.orphan += dt;
        if (!Clock.founding)
            for (int k = 0; k < Rivals::Max; k++)
                if (Others.Q[k].alive && Rng.NextFloat() < YearRules::Chance(1.0f / math::max(0.1f, S.rivalDays), dt)) Others.Fight(S, k, Clock, Fertility, Rng);

        // --- Neuer Schub: ruhende Larven wachen auf; in großen, alten, satten Kolonien werden einige Geschlechtstiere
        if (newWave)
        {
            bool sexual = wasCooled && Workers.size() >= (size_t)math::min(S.sexualWorkers, (int)(S.sexualFill * (float)MaxWorkers)) &&
                          Clock.queenAge > 365.0f * S.sexualYears && Protein > 0.7f && Sugar > 0.7f;
            for (Item& b : Brood)
            {
                if (b.stage != Brood::Larva) continue;
                b.bio.dormant = 0;
                if (sexual && b.bio.wintered && Rng.NextFloat() < S.sexualShare) b.bio.caste = Rng.NextFloat() < 0.5f ? Caste::Gyne : Caste::Male;
            }
        }

        // --- Eiablage
        float share = Clock.founding ? Others.Share(Fertility) : 1.0f;
        for (int k = Others.Eggs(S, Clock, (int)Brood.size(), Fertility, dt); k > 0; k--)
        {
            Item e; e.stage = Brood::Egg;
            Brood.push_back(e);
            EggsLaid++;
        }
        float rate = YearRules::EggsPerDay(S, Clock, workers, (int)((float)Brood.size() / share), Protein, Fertility)
                   + YearRules::OrphanEggsPerDay(S, Clock, workers, Protein);
        float room = math::saturate(((float)MaxWorkers * 1.15f - (float)(workers + (int)Brood.size())) / (0.15f * (float)MaxWorkers));
        Clock.eggDebt += rate * room * dt;
        while (Clock.eggDebt >= 1.0f)
        {
            Clock.eggDebt -= 1.0f;
            Item e; e.stage = Brood::Egg;
            if (Clock.queenDead) e.bio.caste = Caste::Male; // unbefruchtet
            Brood.push_back(e);
            EggsLaid++;
        }

        // --- Brut
        int larvae = Count(Brood::Larva), eggs = Count(Brood::Egg);
        // Hier zählt jede Arbeiterin als Pflegerin; in der laufenden Welt entscheidet, was sie tun (ColonyYear::WorkersCare)
        if (YearRules::BackToBroodCare(S, Clock, workers > 0, dt))
            for (Item& b : Brood) if (b.stage == Brood::Larva) b.bio.fed = math::max(b.bio.fed, b.bio.progress);
        bool eat = YearRules::EatsEgg(S, Clock, eggs, larvae, dt, Rng);
        float care = Clock.founding ? (Others.Fed(Clock) ? 1.0f : 0.0f) : YearRules::LarvaCare(S, workers, larvae) * Protein;
        bool pupate = YearRules::MayPupate(S, Clock);
        bool winter = YearRules::Hibernating(Clock);
        for (size_t k = 0; k < Brood.size();)
        {
            Item& b = Brood[k];
            bool gone = Rng.NextFloat() < YearRules::Chance(YearRules::BroodDeathPerDay(S, b.stage, mean), dt);
            if (!gone && eat && b.stage == Brood::Egg) { gone = true; eat = false; }
            if (!gone && b.stage == Brood::Larva && b.bio.dormant == 0 && care <= 0.0f && workers == 0) gone = Rng.NextFloat() < 0.1f * dt; // verhungert
            if (gone)
            {
                if (b.stage == Brood::Egg) EggsEaten++;
                Brood[k] = Brood.back(); Brood.pop_back();
                continue;
            }
            float dev = YearRules::DevPerDay(S, b.stage, mean) * dt;
            if (b.stage == Brood::Larva)
            {
                dev *= care;
                if (!Clock.founding) b.bio.fed += dev * care;
                if (!pupate || (dev > 0.0f && Rng.NextFloat() < YearRules::Chance(YearRules::DormancyPerDay(S, Clock, mean), dt))) b.bio.dormant = 1;
                if (winter) b.bio.wintered = 1;
            }
            b.bio.progress += dev;
            if (b.bio.progress >= 1.0f && b.stage == Brood::Larva && b.bio.dormant) b.bio.progress = 1.0f; // reif, wartet
            else if (b.bio.progress >= 1.0f && b.stage == Brood::Pupa && YearRules::HoldPupa(S, b.bio.caste, doy)) b.bio.progress = 1.0f;
            else if (b.bio.progress >= 1.0f)
            {
                b.bio.progress -= 1.0f;
                b.stage++;
                if (b.stage == Brood::Pupa && Clock.founding) Others.Pay(Clock, YearRules::RaiseCost(S, b.bio));
                if (b.stage > Brood::Pupa)
                {
                    if (b.bio.caste == Caste::Gyne) Gynes++;
                    else if (b.bio.caste == Caste::Male) Males++;
                    else
                    {
                        if ((int)Workers.size() >= MaxWorkers) { b.stage = Brood::Pupa; b.bio.progress = 1.0f; k++; continue; }
                        Worker w;
                        w.size = YearRules::HatchSize(S, 0.75f, (int)Workers.size(), b.bio.fed);
                        Workers.push_back(w);
                        Born++;
                    }
                    Brood[k] = Brood.back(); Brood.pop_back();
                    continue;
                }
            }
            k++;
        }
        if (Clock.founding && !Workers.empty()) Clock.founding = 0; // ab der ersten Arbeiterin nur noch Eierlegerin

        // --- Arbeiterinnen
        StarveDays = Sugar <= 0.02f ? StarveDays + dt * (winter ? 0.1f : 1.0f) : 0.0f;
        float climate = YearRules::ClimateDeathPerDay(mean) + 24.0f * YearRules::ShockDeathPerHour(temp, Clock.cooled != 0 || Clock.coldSum > 14.0f);
        for (size_t k = 0; k < Workers.size();)
        {
            Worker& w = Workers[k];
            w.age += dt;
            if (!w.forager && w.age > 60.0f && Rng.NextFloat() < 0.005f * dt) w.forager = true; // wechselt nach und nach in den Außendienst
            YearRules::DietStrain(S, w.strain, DietFactor, dt);
            float r = YearRules::WorkerDeathPerDay(S, w.age, w.forager && !winter, DietFactor + w.strain) + climate;
            // Hunger: Sammlerinnen nach rund 10 Tagen, Innendienst nach rund 100 (Dussutour 2016)
            float limit = w.forager ? 10.0f : 100.0f;
            if (StarveDays > 0.8f * limit) r += (StarveDays - 0.8f * limit) / (0.02f * limit * limit);
            if (Rng.NextFloat() < YearRules::Chance(r, dt))
            {
                Died++; LifeSum += w.age;
                Workers[k] = Workers.back(); Workers.pop_back();
                continue;
            }
            k++;
        }

        // --- Schwarmflug: erster passender Tag im Juli oder August (Hart 2018)
        if (Gynes + Males > 0 && doy >= 181.0f && doy < 243.0f && temp > S.flightTemp && Wind < S.flightWind)
        {
            FlightDay = doy;
            FlownGynes += Gynes; FlownMales += Males; Gynes = Males = 0;
        }
        (void)waveBefore;
        Day += dt;
    }

    // ======================================================================== Laufende Welt

    double ColonyYear::AbsoluteDay(const SimWorld& w) const { return YearDay0 + w.Clock.day; }

    int ColonyYear::Season(const SimWorld& w) const
    {
        const YearSettings& s = w.Ants.Settings->year;
        float d = DayOfYear(w);
        if (s.winter && YearRules::CalendarTemp(s, d) < 15.0f) return 0;
        return d < 152.0f ? 1 : d < 244.0f ? 2 : 3;
    }

    void ColonyYear::Init(SimWorld& w)
    {
        Dispose();
        const YearSettings& s = w.Ants.Settings->year;
        On = s.yearOn;
        Daughters.clear();
        Clock = SeasonClock{};
        Others = Rivals{};
        DietRatio = 0.2f; DietNow = 1.0f; AteSugar = 0.0f; SeenSugar = 0; Foragers = ForagersLost = 0.0f; YearDay0 = 0.0; TempOffset = 0.0f; Hibernating = false;
        EggsLaid = EggsEaten = LarvaeEaten = FlownGynes = FlownMales = Skipped = NestDug = NestPlaced = DeadAge = DeadHunger = DeadThirst = DeadClimate = 0;
        int n = w.Ants.BroodItems.Length();
        Brood = NativeArray<BroodBio>(math::max(1, n));
        ripeWait = NativeArray<float>(math::max(1, n));
        Sexuals = NativeArray<Sexual>(MaxSexuals);
        Torpid = NativeArray<float>(math::max(1, w.Ants.Ants.Length()));
        for (int i = 0; i < Torpid.Length(); i++) Torpid[i] = 0.0f;
        Doomed = NativeArray<byte>(Torpid.Length());
        for (int i = 0; i < Doomed.Length(); i++) Doomed[i] = 0;
        DyingDays = NativeArray<float>(Torpid.Length());
        DyingCause = NativeArray<byte>(Torpid.Length());
        for (int i = 0; i < DyingDays.Length(); i++) { DyingDays[i] = 0.0f; DyingCause[i] = 0; }
        for (int b = 0; b < Brood.Length(); b++) Brood[b] = BroodBio();
        for (int k = 0; k < MaxSexuals; k++) Sexuals[k] = Sexual();
        if (!On) return;
        rng = Random((w.Seed * 1597334677u + 0x59454152u) | 1u);
        Fertility = YearRules::Fertility(w.Seed);
        Clock.meanTemp = s.summerTemp;

        for (int b = 0; b < n; b++) w.Ants.BroodItems[b] = AntSim::Brood();
        int workers = w.Ants.Ants.Length() - 1;
        if (s.startStage == 1 || s.startStage == 2)
        {
            for (int i = 1; i <= workers; i++)
            {
                Ant a = w.Ants.Ants[i]; a.state = AntState::Unborn; w.Ants.Ants[i] = a;
                w.Bio[i] = AntBio();
            }
            ColonyBalance c;
            c.Found(s, w.Seed, s.founderDay);
            c.MaxWorkers = workers;
            if (s.startStage == 1 && s.tubeDays > 0.0f) c.Advance(s.tubeDays); // Gründung im Reagenzglas, gleiche Rechnung wie FoundingTube
            if (s.startStage == 2) c.AdvanceToDay(2.0f * 365.0f + s.warmDay + 9.0f);
            YearDay0 = c.Day;
            FromBalance(w, c, true);
        }
        else
        {
            // Frühling nach dem ersten Winter (Keller & Passera 1990): kleine Arbeiterinnen, überwinterte Larven, noch keine
            // Eier und Puppen. Der Winter liegt gerade hinter der Kolonie, das erste Ei kommt nach wenigen Tagen.
            YearDay0 = 365.0 + s.warmDay + 9.0;
            Clock.queenAge = (float)(YearDay0 - 200.0);
            Clock.waveCount = 1;
            Clock.cooled = 1;
            Clock.reserve = s.aloneReserve;
            Clock.warmSum = 0.5f * s.wakeDays;
            for (int k = 0; k < s.startLarvae; k++)
            {
                BroodBio bio;
                bio.wintered = 1;
                bio.progress = rng.NextFloat(0.2f, 1.0f);
                NewBrood(w, AntSim::Brood::Larva, bio, (uint)k);
            }
        }
        SetClimate(w);
        SetRoles(w);
        Recount(w);
        if (s.startSkipDays > 0.0f) FastForward(w, s.startSkipDays);
    }

    void ColonyYear::SetClimate(SimWorld& w)
    {
        const AntSettings& a = *w.Ants.Settings;
        const YearSettings& s = a.year;
        float t = YearRules::CalendarTemp(s, DayOfYear(w));
        TempOffset = t - s.summerTemp;
        w.Ants.p.tempMean = YearRules::Hibernating(Clock) ? math::min(t, Clock.meanTemp) : t; // auch Winter, den der Halter über die Umgebung gibt
        Hibernating = YearRules::Hibernating(Clock) && !Clock.founding;
        // In der Winterruhe geht niemand sammeln oder graben.
        float work = Hibernating ? 0.0f : 1.0f;
        w.Ants.p.forageRate = a.forageRate * work;
        w.Ants.p.recruitRate = a.recruitRate * work;
        w.Ants.p.fidelityRate = a.fidelityRate * work;
        w.Ants.p.workRate = a.workRate * work;
    }

    void ColonyYear::SetRoles(SimWorld& w)
    {
        // Rollen nach Kolonietagen: Jungtier bis 2, Amme bis 30, Sammlerin ab 40 Tagen. Fehlt eine Altersgruppe, springen andere ein:
        // die jüngsten 25 % pflegen immer, die ältesten 30 % dürfen immer hinaus (Mersch 2013: 40 % Ammen, 30 % Sammlerinnen).
        // Gespeichert im alten Alter in Sekunden, weil Bewegung, Hygiene, Alarm und Anzeige danach gehen.
        NativeArray<Ant> ants = w.Ants.Ants;
        const AntParams& p = w.Ants.p;
        std::vector<std::pair<float, int>> order;
        Foragers = ForagersLost;
        for (int i = 1; i < ants.Length(); i++)
        {
            if (ants[i].state == AntState::Unborn) continue;
            order.push_back({w.Bio[i].ageDays, i});
            Foragers += Forager(w, i) ? 1.0f : 0.0f;
        }
        std::sort(order.begin(), order.end());
        for (size_t r = 0; r < order.size(); r++)
        {
            float d = order[r].first, share = ((float)r + 0.5f) / (float)order.size();
            if (share < 0.25f) d = math::min(d, 29.0f);
            else if (share > 0.7f && d > 5.0f) d = math::max(d, 40.0f);
            float sec = d < 2.0f ? d / 2.0f * p.callowAge
                      : d < 30.0f ? math::lerp(p.callowAge, p.nurseAge, (d - 2.0f) / 28.0f)
                      : d < 40.0f ? math::lerp(p.nurseAge, p.foragerAge, (d - 30.0f) / 10.0f)
                      : p.foragerAge + (d - 40.0f) * 864.0f;
            Ant a = ants[order[r].second];
            a.age = sec;
            ants[order[r].second] = a;
        }
    }

    bool ColonyYear::ForagersMissing(const SimWorld& w) const
    {
        return Foragers < w.Ants.Settings->foraging.noviceQuota * (float)w.Ants.Stats[AntStat::Hatched];
    }

    void ColonyYear::SetTorpor(SimWorld& w, float seconds, bool acclimated)
    {
        const YearSettings& s = w.Ants.Settings->year;
        float cold = acclimated ? s.coldStuporWinter : s.coldStupor;
        for (int i = 0; i < Torpid.Length(); i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn) { Torpid[i] = 0.0f; continue; }
            float t = w.Habitat.TemperatureAt(w, a.cell);
            float left = math::max(0.0f, Torpid[i] - seconds);
            if (t <= cold) left = math::max(left, 5.0f);
            else if (t >= s.heatStupor && left <= 0.0f && rng.NextFloat() < 1.0f - math::exp(-(t - s.heatStupor + 0.5f) * seconds / 60.0f)) left = s.heatRecover;
            else if (t >= s.heatStupor && left > 0.0f) left = s.heatRecover; // erholt sich erst, wenn es kühler wird
            Torpid[i] = left;
        }
    }

    bool ColonyYear::Fade(SimWorld& w, int i, byte cause)
    {
        const HygieneSettings& h = w.Ants.Settings->hygiene;
        if (!On || !h.hygieneOn || !h.dyingLeave || Hibernating || i <= 0 || i >= DyingDays.Length() || Torpid[i] > 0.0f) return false;
        if (DyingDays[i] > 0.0f) return true;
        const Ant& a = w.Ants.Ants[i];
        if (!w.Soil.Grid.InBounds(a.cell) || AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell)) return false;
        if (w.Ants.DistOut[w.Soil.Grid.Index(a.cell)] == AntSystem::Far) return false;
        if (rng.NextFloat() < h.dyingStay) return false;
        DyingDays[i] = h.dyingDays * (cause == 6 ? 0.33f : 1.0f) * rng.NextFloat(0.4f, 1.6f);
        DyingCause[i] = cause;
        return true;
    }

    bool ColonyYear::Kill(SimWorld& w, int i, bool corpse)
    {
        if (i <= 0 || i >= w.Ants.Ants.Length()) return false;
        Ant a = w.Ants.Ants[i];
        // Brut oder Leiche, die sie trug, bleibt liegen; mit Erde stirbt sie erst nach dem Ablegen (Doomed), sonst ginge die Erde verloren
        if (a.state == AntState::BroodCarry && a.broodItem >= 0 && a.broodItem < w.Ants.BroodItems.Length()) { w.Ants.BroodItems[a.broodItem].carrier = 0; a.state = AntState::Rest; }
        if (a.state == AntState::CorpseCarry && a.broodItem >= 0 && a.broodItem < w.Ants.Corpses.Length()) { w.Ants.Corpses[a.broodItem].carrier = 0; a.state = AntState::Rest; }
        if (a.state != AntState::Rest && a.state != AntState::Explore && a.state != AntState::Forage) return false;
        if (i < DyingDays.Length())
        {
            byte c = DyingDays[i] != 0.0f ? DyingCause[i] : (byte)0;
            if (c != 0 && w.Hygiene.Stats.IsCreated())
            {
                w.Hygiene.Stats[HygieneStat::Faded]++;
                if (AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell)) w.Hygiene.Stats[HygieneStat::FadedOutside]++;
            }
            DyingDays[i] = 0.0f; DyingCause[i] = 0;
        }
        if (i < Doomed.Length()) Doomed[i] = 0;
        if (Forager(w, i)) ForagersLost += 1.0f;
        if (corpse)
            for (int k = 0; k < w.Ants.Corpses.Length(); k++)
            {
                if (w.Ants.Corpses[k].state != Corpse::None) continue;
                Corpse c{};
                c.cell = a.cell; c.state = Corpse::Lying; c.size = a.size > 0.0f ? a.size : 1.0f; c.spores = w.Bio[i].spores;
                w.Ants.Corpses[k] = c;
                break;
            }
        a.state = AntState::Unborn;
        a.broodItem = -1;
        w.Ants.Ants[i] = a;
        w.Ants.Stats[AntStat::Died]++;
        w.Ants.Stats[AntStat::Hatched]--;
        return true;
    }

    bool ColonyYear::Hatch(SimWorld& w, int3 cell, float ageDays, float size)
    {
        const AntSettings& s = *w.Ants.Settings;
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            Ant a = w.Ants.Ants[i];
            if (a.state != AntState::Unborn || w.Bio[i].alive != 0) continue; // alive: gerade gestorben, Platz noch nicht geräumt
            a.cell = cell; a.prev = cell; a.state = AntState::Rest;
            a.progress = 0.0f; a.age = 0.0f; a.carryTime = 0.0f; a.broodItem = -1; a.foodKnown = 0; a.foodTrip = 0;
            float r1 = rng.NextFloat(-1.0f, 1.0f);
            float r2 = rng.NextFloat(-1.0f, 1.0f);
            // Die Königin zieht die ersten allein aus ihren Reserven auf: sie bleiben klein (Nanitics, size aus YearRules::HatchSize)
            a.size = size * (1.0f + s.sizeSpread * math::saturate((size - 0.6f) / 0.4f) * (r1 + r2));
            a.capacity = math::clamp((int)math::round((float)s.baseCapacity * a.size * a.size * a.size), 1, 4 * s.baseCapacity);
            // Vorgespulte Tiere: auch das alte Alter in Sekunden passend setzen (Rollen, solange sie danach gehen)
            if (ageDays > 0.0f) a.age = ageDays * 86400.0f / math::max(1.0f, w.Clock.timeLapse > 1.0f ? w.Clock.timeLapse : s.colony.timeLapse);
            w.Ants.Ants[i] = a;
            w.Bio[i] = BioTickJob::Fresh(w.Seed, i, w.Tick, ageDays);
            w.Ants.Stats[AntStat::Born]++;
            w.Ants.Stats[AntStat::Hatched]++;
            return true;
        }
        return false;
    }

    static BroodJob Placer(SimWorld& w)
    {
        BroodJob j;
        j.grid = w.Soil.Grid; j.cells = w.Soil.Cells; j.chambers = w.Ants.Chambers; j.shapes = w.Ants.ChamberShape;
        return j;
    }

    int ColonyYear::NewBrood(SimWorld& w, byte stage, const BroodBio& bio, uint salt)
    {
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
        {
            if (w.Ants.BroodItems[b].stage != AntSim::Brood::None) continue;
            Random r((w.Seed * 747796405u + (uint)b * 2891336453u + (uint)w.Tick * 97u + salt * 668265263u) | 1u);
            AntSim::Brood nb{};
            // nach Stadium sortiert: Eier dicht bei der Königin, Larven im Ring darum, Puppen weiter außen
            float lo = stage == AntSim::Brood::Egg ? 0.0f : stage == AntSim::Brood::Larva ? 2.5f : 3.5f;
            float hi = stage == AntSim::Brood::Egg ? 2.5f : stage == AntSim::Brood::Larva ? 6.5f : 7.5f;
            BroodJob j = Placer(w);
            nb.cell = j.BroodCell(w.Ants.Ants[0].cell, r, lo, hi);
            nb.stage = stage;
            w.Ants.BroodItems[b] = nb;
            Brood[b] = bio;
            ripeWait[b] = 0.0f;
            return b;
        }
        return -1;
    }

    void ColonyYear::ClearBrood(SimWorld& w, int b)
    {
        AntSim::Brood br = w.Ants.BroodItems[b];
        if (br.carrier > 0) // die Amme hat nichts mehr in den Kiefern
        {
            Ant c = w.Ants.Ants[br.carrier];
            if (c.state == AntState::BroodCarry && c.broodItem == b) { c.state = AntState::Rest; c.broodItem = -1; w.Ants.Ants[br.carrier] = c; }
        }
        w.Ants.BroodItems[b] = AntSim::Brood();
        Brood[b] = BroodBio();
        ripeWait[b] = 0.0f;
    }

    void ColonyYear::Recount(SimWorld& w)
    {
        int alive = 0, n[4] = {0, 0, 0, 0};
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state != AntState::Unborn) alive++;
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++) n[w.Ants.BroodItems[b].stage & 3]++;
        w.Ants.Stats[AntStat::Hatched] = alive;
        w.Ants.Stats[AntStat::Eggs] = n[AntSim::Brood::Egg];
        w.Ants.Stats[AntStat::Larvae] = n[AntSim::Brood::Larva];
        w.Ants.Stats[AntStat::Pupae] = n[AntSim::Brood::Pupa];
    }

    void ColonyYear::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!On) return;
        if (!held.empty()) QueenCarry(w);
        if (w.Tick % Every != 0) return;
        double t0 = Jobs::Profile ? Jobs::NowMs() : 0.0;
        Settle(w);
        Step(w, tickSeconds);
        if (Jobs::Profile) Jobs::AddTime("ColonyYear", Jobs::NowMs() - t0);
    }

    bool ColonyYear::Forager(const SimWorld& w, int i)
    {
        // Sammlerin nach Erfahrung, dieselbe Grenze wie beim Hungern (Nutrition): wer nur einmal draußen war, altert weiter wie der Innendienst
        const FoodSettings* fs = w.Motion.Food.Settings;
        return fs != nullptr && fs->bioOn ? w.Bio[i].trips > fs->insideTrips : w.Ants.Ants[i].foodKnown != 0;
    }

    void ColonyYear::Settle(SimWorld& w)
    {
        if (w.Tick >= settleUntil || w.Ants.Stats[AntStat::QueenMoves] == settleMoves) return;
        settleMoves = w.Ants.Stats[AntStat::QueenMoves];
        Random r(rng.NextUInt() | 1u);
        if (w.Ants.Ants[0].state == AntState::Queen)
        {
            Ant q = w.Ants.Ants[0];
            q.cell = q.prev = NestGrowth::FloorIn(w, 0, r);
            q.progress = 0.0f;
            w.Ants.Ants[0] = q;
        }
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
        {
            AntSim::Brood br = w.Ants.BroodItems[b];
            if ((br.stage != AntSim::Brood::Egg && br.stage != AntSim::Brood::Larva) || br.carrier != 0) continue;
            bool egg = br.stage == AntSim::Brood::Egg;
            br.cell = Placer(w).BroodCell(w.Ants.Ants[0].cell, r, egg ? 0.0f : 2.5f, egg ? 2.5f : 6.5f);
            w.Ants.BroodItems[b] = br;
        }
    }

    void ColonyYear::Step(SimWorld& w, float tickSeconds)
    {
        const AntSettings& as = *w.Ants.Settings;
        const YearSettings& s = as.year;
        const float seconds = Every * tickSeconds;
        const float days = w.Clock.dayStep * Every;
        const float hours = days * 24.0f;
        NativeArray<Ant> ants = w.Ants.Ants;
        NativeArray<AntSim::Brood> items = w.Ants.BroodItems;
        int slots = ants.Length() - 1;
        SetClimate(w);

        bool wasCooled = Clock.cooled != 0;
        bool newWave = YearRules::AdvanceClock(s, Clock, w.Habitat.TemperatureAt(w, ants[0].cell), days);
        float mean = Clock.meanTemp;
        bool accl = Clock.cooled != 0 || Clock.coldSum > 14.0f;

        // --- Königin
        if (!Clock.queenDead && s.colonyCanDie && rng.NextFloat() < YearRules::Chance(YearRules::QueenDeathPerDay(s, mean, Clock.founding != 0, Clock.queenAge) + YearRules::ExhaustedPerDay(s, Clock, w.Ants.Stats[AntStat::Eggs] + w.Ants.Stats[AntStat::Larvae] + w.Ants.Stats[AntStat::Pupae]), days))
            Clock.queenDead = 1;
        StepRivals(w, days, seconds);
        if (Clock.queenDead) { Clock.orphan += days; if (ants[0].state == AntState::Queen) RemoveQueen(w, true); }

        // --- Arbeiterinnen: Alter, Klima, Hunger, Durst
        int alive = 0;
        for (int i = 1; i <= slots; i++) if (ants[i].state != AntState::Unborn) alive++;
        UpdateDiet(w, days);
        const float diet = YearRules::DietFactor(s, DietRatio);
        for (int i = 1; i <= slots; i++)
        {
            Ant a = ants[i];
            if (a.state == AntState::Unborn || w.Bio[i].alive == 0) continue;
            if (!s.colonyCanDie && alive <= 5) break;
            YearRules::DietStrain(s, w.Bio[i].strain, DietNow, days);
            const AntBio& bio = w.Bio[i];
            int* cause = nullptr;
            int* const causes[6] = { &DeadAge, &DeadClimate, &DeadHunger, &DeadThirst, nullptr, &w.Hygiene.Stats[HygieneStat::SporeDeaths] };
            const byte doom = i < Doomed.Length() ? Doomed[i] : (byte)0;
            if (doom != 0) { if (Kill(w, i)) { if (causes[doom - 1] != nullptr) (*causes[doom - 1])++; alive--; } continue; }
            // Sterbende fressen und trinken nicht mehr: geht ihr vorher etwas aus, zählt trotzdem die eigentliche Ursache
            if (i < DyingDays.Length() && DyingDays[i] > 0.0f)
            {
                DyingDays[i] = math::max(1e-6f, DyingDays[i] - days);
                if (DyingDays[i] > 1e-6f && bio.fat > 0.0f && bio.water > 0.0f) continue;
                const byte c = DyingCause[i];
                if (Kill(w, i)) { if (causes[c - 1] != nullptr) (*causes[c - 1])++; alive--; }
                continue;
            }
            if (bio.fat <= 0.0f) cause = &DeadHunger;
            else if (bio.water <= 0.0f) cause = &DeadThirst;
            else
            {
                bool forager = a.state == AntState::Forage || Forager(w, i);
                float ageRisk = YearRules::WorkerDeathPerDay(s, bio.ageDays, forager && !Hibernating, diet + bio.strain);
                float here = w.Habitat.TemperatureAt(w, a.cell);
                float shock = YearRules::ClimateDeathAt(here) * days + YearRules::ShockDeathPerHour(here, accl) * hours;
                float u = rng.NextFloat();
                float pAge = YearRules::Chance(ageRisk, days);
                if (u < pAge) cause = &DeadAge;
                else if (u < pAge + 1.0f - math::exp(-shock)) cause = &DeadClimate;
            }
            if ((cause == &DeadThirst || cause == &DeadHunger) && getenv("ANTSIM_DEATHLOG"))
            {
                const AntFood& fd = w.Motion.Food.Food[i];
                bool out = AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell);
                int nS = 0; float mS = 0; const GridInfo& gg = w.Soil.Grid;
                for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int3 c = a.cell + int3(dx, dy, dz); if (!gg.InBounds(c)) continue; byte t = w.Soil.Cells[gg.Index(c)]; if (t == CellType::Soil || t == CellType::Loose) { nS++; mS += w.Soil.Moisture[gg.Index(c)]; } }
                fprintf(stderr, "  nb soil=%d moist=%.3f init=%d hm=%d\n", nS, nS ? mS / nS : 0.f, w.Soil.InitialHeight[gg.Column(a.cell)], w.Soil.HeightMap[gg.Column(a.cell)]);
                fprintf(stderr, "%s t=%.1fd i=%d state=%d role=%d out=%d cell=%d,%d,%d hum=%.2f crop=%.3f fat=%.2f trips=%.1f age=%.1f excite=%.2f goal=%d size=%.2f\n",
                    cause == &DeadThirst ? "DURST" : "HUNGER", w.Clock.day, i, (int)a.state, (int)fd.role, out?1:0, a.cell.x, a.cell.y, a.cell.z, w.Habitat.HumidityAt(w, a.cell, out), fd.crop, bio.fat, bio.trips, bio.ageDays, bio.excite, (int)bio.goal, a.size);
            }
            if (cause == nullptr) continue;
            if (cause == &DeadAge && Fade(w, i, 1)) continue;
            if (Kill(w, i)) { (*cause)++; alive--; }
            else if (i < Doomed.Length())
                for (int k = 0; k < 4; k++) if (causes[k] == cause) Doomed[i] = (byte)(k + 1);
        }
        ForagersLost *= math::exp(-days / 60.0f); // Annahme
        SetRoles(w);
        SetTorpor(w, seconds, accl);

        // --- Pflegt noch jemand? In der Winterruhe pflegt niemand, das zählt nicht als Verlust
        // Zwischen zwei Aufgaben liegen Minuten Verhalten, egal wie schnell die Tage laufen: sind Arbeiterinnen da, zählt eine
        // Lücke erst nach carePause (Annahme; nur im schnellen Zeitraffer länger als aloneAfter)
        bool caring = alive > 0 && (YearRules::Hibernating(Clock) || WorkersCare(w));
        careGap = caring ? 0.0f : careGap + seconds;
        const float carePause = 300.0f;
        bool gap = !caring && alive > 0 && !Clock.founding && careGap < carePause;
        if (!gap && YearRules::BackToBroodCare(s, Clock, caring, days))
        {
            if (alive == 0) for (Rivals::Queen& q : Others.Q) q.alive = 0;
            for (int b = 0; b < items.Length(); b++)
                if (items[b].stage == AntSim::Brood::Larva) Brood[b].fed = math::max(Brood[b].fed, Brood[b].progress); // so weit haben die Arbeiterinnen sie gebracht
        }
        QueenTend(w, seconds);

        // --- Neuer Schub: ruhende Larven wachen auf, in großen alten Kolonien werden einige zu Geschlechtstieren
        float queenFed = w.Motion.Food.Food.Length() > 0 && w.Motion.Food.Settings != nullptr && w.Motion.Food.Settings->enabled ? math::saturate(w.Motion.Food.ProteinLevel(0, true) / 0.3f) : 1.0f; // Eier brauchen Eiweiß
        if (newWave)
        {
            bool sexual = wasCooled && alive >= math::min(s.sexualWorkers, (int)(s.sexualFill * (float)slots)) && Clock.queenAge > 365.0f * s.sexualYears && queenFed > 0.7f;
            for (int b = 0; b < items.Length(); b++)
            {
                if (items[b].stage != AntSim::Brood::Larva) continue;
                BroodBio bio = Brood[b];
                bio.dormant = 0;
                if (sexual && bio.wintered && rng.NextFloat() < s.sexualShare) bio.caste = rng.NextFloat() < 0.5f ? Caste::Gyne : Caste::Male;
                Brood[b] = bio;
            }
        }

        // --- Eiablage
        int broodNow = 0, larvae = 0;
        for (int b = 0; b < items.Length(); b++)
        {
            if (items[b].stage != AntSim::Brood::None) broodNow++;
            if (items[b].stage == AntSim::Brood::Larva) larvae++;
        }
        for (int k = Others.Eggs(s, Clock, broodNow, Fertility, days); k > 0; k--)
            if (NewBrood(w, AntSim::Brood::Egg, BroodBio(), 100u + (uint)k) >= 0) EggsLaid++;
        float share = Clock.founding ? Others.Share(Fertility) : 1.0f;
        float rate = YearRules::EggsPerDay(s, Clock, alive, (int)((float)broodNow / share), Clock.founding ? 1.0f : queenFed, Fertility)
                   + YearRules::OrphanEggsPerDay(s, Clock, alive, 1.0f);
        // Spiel-Grenze antCount: wird es eng, legt sie weniger (sonst stauen sich Puppen ohne Platz)
        float room = math::saturate(((float)slots * 1.15f - (float)(alive + broodNow)) / (0.15f * (float)slots));
        Clock.eggDebt += rate * room * days;
        // Unterwegs zu verstreuter Brut legt sie nicht, sonst lägen die Eier wieder draußen im Gang
        bool away = w.Ants.Orders.Length() > 0 && w.Ants.Orders[0].kind == OrderKind::QueenCare && w.Ants.Orders[0].stage < 2;
        for (int k = 0; k < 8 && Clock.eggDebt >= 1.0f && !away; k++)
        {
            Clock.eggDebt -= 1.0f;
            BroodBio egg;
            if (Clock.queenDead) egg.caste = Caste::Male; // unbefruchtete Eier der Arbeiterinnen
            if (NewBrood(w, AntSim::Brood::Egg, egg, (uint)k) < 0) { Clock.eggDebt = 0.0f; break; }
            EggsLaid++;
        }

        // --- Brut: Wärmesumme am eigenen Ort, Larven wachsen nur gefüttert
        NativeArray<float> larvaFood = w.Motion.Food.LarvaFood;
        bool foodOn = w.Motion.Food.Settings != nullptr && w.Motion.Food.Settings->enabled && larvaFood.Length() >= items.Length();
        if (!w.Motion.Food.LarvaRest.IsCreated()) w.Motion.Food.LarvaRest = NativeArray<byte>(math::max(1, items.Length()));
        NativeArray<byte> rest = w.Motion.Food.LarvaRest;
        bool pupate = YearRules::MayPupate(s, Clock);
        float care = Clock.founding ? (Others.Fed(Clock) ? 1.0f : 0.0f) : YearRules::LarvaCare(s, alive, larvae);
        if (foodOn && !Clock.founding && care < 1.0f)
        {
            // Die Pflege reicht für larvaePerWorker Larven je Arbeiterin. Sie kommt denen zugute, die Futter haben: Hungrige
            // wachsen ohnehin nicht, und sonst zählte der Mangel doppelt (kleine Nester zogen monatelang kaum eine Larve fertig)
            float growing = 0.0f;
            for (int b = 0; b < items.Length(); b++)
                if (items[b].stage == AntSim::Brood::Larva && Brood[b].dormant == 0) growing += math::saturate(larvaFood[b] / 0.4f);
            care = math::saturate(s.larvaePerWorker * (float)alive / math::max(1.0f, growing));
        }
        // Hungert die Brut im Ganzen? Einzelne leere Larven füttern sie bald wieder, sie werden nicht gefressen
        float fedSum = 0.0f; int fedCount = 0;
        if (foodOn)
            for (int b = 0; b < items.Length(); b++)
                if (items[b].stage == AntSim::Brood::Larva && Brood[b].dormant == 0) { fedSum += math::saturate(larvaFood[b]); fedCount++; }
        const bool hungry = fedCount > 0 && !Hibernating && fedSum < s.starvedMean * (float)fedCount;
        Clock.lackDays = hungry ? Clock.lackDays + days : 0.0f;
        const bool lack = Clock.lackDays >= s.starvedDays;
        bool eat = YearRules::EatsEgg(s, Clock, w.Ants.Stats[AntStat::Eggs], larvae, days, rng);
        for (int b = 0; b < items.Length(); b++)
        {
            AntSim::Brood br = items[b];
            if (br.stage == AntSim::Brood::None) continue;
            BroodBio bio = Brood[b];
            float die = YearRules::BroodDeathPerDay(s, br.stage, mean);
            if (br.stage == AntSim::Brood::Egg && queenFed < 0.2f && !Clock.founding) die += 0.2f; // Notfall: bei Hunger werden zuerst Eier gefressen
            // Reicht das Eiweiß nicht, fressen sie ausgehungerte Larven und füttern damit die nächsten: die Brut schrumpft auf das, was sie ernähren können
            const bool starved = lack && !Clock.founding && !Hibernating && br.stage == AntSim::Brood::Larva && bio.dormant == 0 && larvaFood[b] < 0.1f;
            if (starved && rng.NextFloat() < YearRules::Chance(s.starvedEaten * (1.0f - larvaFood[b] / 0.1f), days))
            {
                float meals = math::max(0.3f, 3.0f * bio.progress); // so viele Larven macht sie satt (Annahme)
                while (meals > 0.05f)
                {
                    int to = -1; float near = 1e9f;
                    for (int k = 0; k < items.Length(); k++)
                    {
                        if (k == b || items[k].stage != AntSim::Brood::Larva || larvaFood[k] >= 0.6f) continue;
                        float d = math::length(float3(items[k].cell - br.cell));
                        if (d < near) { near = d; to = k; }
                    }
                    if (to < 0) break;
                    float give = math::min(meals, 1.0f - larvaFood[to]);
                    larvaFood[to] += give; meals -= give;
                }
                LarvaeEaten++;
                ClearBrood(w, b);
                continue;
            }
            bool mealEgg = eat && br.stage == AntSim::Brood::Egg;
            if (mealEgg) eat = false;
            if (rng.NextFloat() < YearRules::Chance(die, days) || mealEgg)
            {
                if (br.stage == AntSim::Brood::Egg) EggsEaten++;
                ClearBrood(w, b);
                continue;
            }
            float dev = YearRules::DevPerDay(s, br.stage, w.Habitat.TemperatureAt(w, br.cell)) * days;
            if (br.stage == AntSim::Brood::Larva)
            {
                float meal = care * (foodOn && !Clock.founding ? math::saturate(larvaFood[b] / 0.4f) : 1.0f);
                dev *= meal;
                if (!Clock.founding) bio.fed += dev * meal;
                float cool = YearRules::DormancyPerDay(s, Clock, w.Habitat.TemperatureAt(w, br.cell));
                if (!pupate || (cool > 0.0f && rng.NextFloat() < YearRules::Chance(cool, days))) bio.dormant = 1;
                if (Hibernating) bio.wintered = 1;
            }
            bio.progress += dev;
            if (bio.progress >= 1.0f)
            {
                if (br.stage == AntSim::Brood::Larva && bio.dormant) bio.progress = 1.0f; // reif, wartet auf den nächsten Schub
                else if (br.stage == AntSim::Brood::Pupa)
                {
                    bio.progress = 1.0f;
                    // Schlupfhilfe: eine Arbeiterin in Reichweite öffnet den Kokon (in der Gründung die Königin selbst)
                    ripeWait[b] += seconds;
                    bool hold = YearRules::HoldPupa(s, bio.caste, DayOfYear(w));
                    bool help = Clock.founding != 0 || ripeWait[b] > 120.0f; // notfalls schafft sie es allein (Annahme)
                    for (int i = 1; i <= slots && !help; i++)
                        help = ants[i].state == AntState::Rest && math::cmax(math::abs(ants[i].cell - br.cell)) <= 4;
                    if (help && !hold)
                    {
                        int3 at = br.cell;
                        bool done = false;
                        if (bio.caste == Caste::Worker) done = Hatch(w, at, 0.0f, YearRules::HatchSize(s, as.naniticSize, alive, bio.fed));
                        else
                            for (int k = 0; k < MaxSexuals && !done; k++)
                                if (Sexuals[k].state == Sexual::None)
                                {
                                    Sexual x; x.cell = at; x.prev = at; x.state = Sexual::Nest; x.caste = bio.caste;
                                    Sexuals[k] = x; done = true;
                                }
                        if (done) { ClearBrood(w, b); continue; }
                    }
                }
                else
                {
                    bio.progress -= 1.0f;
                    br.stage++;
                    if (br.stage == AntSim::Brood::Pupa && Clock.founding) Others.Pay(Clock, YearRules::RaiseCost(s, bio));
                    if (br.stage == AntSim::Brood::Larva && br.carrier == 0)
                    {
                        Random lr((w.Seed * 2246822519u + (uint)b * 3266489917u + (uint)w.Tick * 668265263u) | 1u);
                        br.cell = Placer(w).BroodCell(ants[0].cell, lr, 2.5f, 6.5f);
                    }
                }
            }
            // Alter in Sekunden bleibt gefüllt: Darstellung und ältere Regeln lesen den Fortschritt daraus
            br.age = bio.progress * (br.stage == AntSim::Brood::Egg ? as.eggSeconds : br.stage == AntSim::Brood::Larva ? as.larvaSeconds : as.pupaSeconds);
            Brood[b] = bio;
            items[b] = br;
            if (b < rest.Length()) rest[b] = (byte)(br.stage == AntSim::Brood::Larva && bio.dormant ? 1 : 0); // ruhende Larven brauchen kaum Futter
        }
        StepSexuals(w, days, seconds);
        Recount(w);

        // --- Winter vorspulen: sobald alle ruhen, bis kurz nach dem Erwachen
        if (Hibernating && s.skipWinter && s.winter)
        {
            float doy = DayOfYear(w);
            float to = s.warmDay + (s.summerTemp - s.winterTemp) * 0.5f;
            float d = doy > to ? 365.0f - doy + to : to - doy;
            // Nur den Winter des Kalenders. Hält der Halter den Raum im Sommer kalt, ruht die Kolonie einfach, sonst spränge sie je Tick ein Jahr.
            if (d > 2.0f && (doy >= s.coolDay || doy < to)) FastForward(w, d);
        }
    }

    bool ColonyYear::WorkersCare(SimWorld& w) const
    {
        if (!w.Ants.Settings->tasks.tasksOn) return true;
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state != AntState::Rest && a.state != AntState::BroodCarry) continue;
            if (Torpid[i] > 0.0f) continue;
            if (a.age < w.Ants.p.callowAge) return true; // Jungtiere wählen keine Aufgaben, sie sitzen bei der Brut und pflegen sie
            const AntTask& tk = w.Ants.TaskState[i];
            if (tk.asleep != 0) continue;
            byte t = TaskRules::Doing(a, tk, w.Ants.Orders.IsCreated() ? &w.Ants.Orders[i] : nullptr, nullptr, w.Foraging.Sources);
            if (t == Task::QueenCare || t == Task::BroodCare || t == Task::FeedLarvae || t == Task::BroodMove || t == Task::HatchHelp) return true;
        }
        return false;
    }

    bool ColonyYear::FindStrewn(SimWorld& w)
    {
        const GridInfo& g = w.Soil.Grid;
        OrderWalker walk = w.Ants.Walker((float)SimWorld::TickSeconds);
        std::vector<int> from;
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
        {
            const AntSim::Brood& br = w.Ants.BroodItems[b];
            if (br.stage == AntSim::Brood::None || br.carrier != 0 || !g.InBounds(br.cell) || walk.AtSurface(br.cell)) continue;
            ushort home = w.Ants.DistBrood[g.Index(br.cell)];
            if (home > 4 && home != OrderPath::Far) from.push_back(g.Index(br.cell)); // bis 4 Schritte neben der Kammer gilt als daheim
        }
        if (from.empty()) return false;
        if (!DistStrewn.IsCreated())
        {
            DistStrewn = NativeArray<ushort>(g.CellCount());
            for (int k = 0; k < DistStrewn.Length(); k++) DistStrewn[k] = OrderPath::Far;
            strewnQueue.clear();
        }
        OrderPath::Build(walk, from, DistStrewn, strewnQueue);
        return DistStrewn[g.Index(w.Ants.Ants[0].cell)] != OrderPath::Far;
    }

    void ColonyYear::QueenCarry(SimWorld& w)
    {
        // Was sie trägt, bewegt sich mit ihr (die Königin hat Nummer 0, carrier 0 heißt: niemand)
        for (size_t k = 0; k < held.size();)
        {
            AntSim::Brood& br = w.Ants.BroodItems[held[k]];
            if (br.stage == AntSim::Brood::None || br.carrier != 0) { held[k] = held.back(); held.pop_back(); continue; }
            br.cell = w.Ants.Ants[0].cell;
            k++;
        }
    }

    void ColonyYear::QueenTend(SimWorld& w, float seconds)
    {
        if (!w.Ants.Orders.IsCreated() || w.Ants.Orders.Length() == 0) return;
        AntOrder& o = w.Ants.Orders[0];
        const Ant& q = w.Ants.Ants[0];
        bool mine = o.kind == OrderKind::QueenCare;
        const GridInfo& g = w.Soil.Grid;
        if (!Clock.founding || Clock.queenDead || q.state != AntState::Queen || Torpid[0] > 0.0f || Clock.meanTemp < w.Ants.Settings->year.layMinTemp - 5.0f || (o.kind != OrderKind::None && !mine))
        {
            if (mine) o = AntOrder();
            held.clear(); // bleibt liegen, wo sie gerade ist
            return;
        }
        NativeArray<AntSim::Brood> items = w.Ants.BroodItems;
        ushort home = w.Ants.DistBrood[g.Index(q.cell)];
        if (mine && o.time > 600.0f) { o = AntOrder(); mine = false; held.clear(); tendPause = 30.0f; } // kommt nicht an
        if (mine && o.stage == 1) // trägt heim
        {
            if (held.empty()) o = AntOrder();
            else if (home == 0)
            {
                // legt sie zu der übrigen Brut
                Random r(rng.NextUInt() | 1u);
                for (int b : held)
                {
                    bool egg = items[b].stage == AntSim::Brood::Egg;
                    items[b].cell = Placer(w).BroodCell(q.cell, r, egg ? 0.0f : 1.0f, egg ? 1.5f : 3.0f);
                }
                held.clear();
                o = AntOrder(); tendPause = 2.0f;
            }
            return;
        }
        if (mine)
        {
            bool there = o.item >= 0 && o.item < items.Length() && items[o.item].stage != AntSim::Brood::None && items[o.item].carrier == 0;
            if (o.stage == 0) // unterwegs zu verstreuter Brut
            {
                if (DistStrewn[g.Index(q.cell)] > 1) return;
                for (int b = 0; b < items.Length() && held.size() < 10; b++) // bis zu 10 Eier kleben zusammen, sonst ein Stück
                {
                    if (items[b].stage == AntSim::Brood::None || items[b].carrier != 0 || math::cmax(math::abs(items[b].cell - q.cell)) > 2) continue;
                    if (!held.empty() && (items[b].stage != AntSim::Brood::Egg || items[held[0]].stage != AntSim::Brood::Egg)) continue;
                    held.push_back(b);
                }
                if (held.empty()) { o = AntOrder(); tendPause = 5.0f; return; }
                o = AntOrder();
                o.kind = OrderKind::QueenCare; o.stage = 1; o.item = held[0]; o.wait = 2.0f;
                o.walk = OrderWalk::Field; o.field = OrderField::BroodRoom; o.target = q.cell;
                return;
            }
            if (!there) { o = AntOrder(); return; }
            if (o.stage == 2 && math::cmax(math::abs(items[o.item].cell - q.cell)) <= 2) { o.stage = 3; o.walk = OrderWalk::Stay; o.time = 0.0f; }
            else if (o.stage == 2 && o.time > 20.0f) { o = AntOrder(); tendPause = 5.0f; }
            else if (o.stage == 3 && o.time > 8.0f)
            {
                if (o.item < w.Hygiene.BroodSpores.Length()) w.Hygiene.BroodSpores[o.item] *= w.Ants.Settings->hygiene.groomClean;
                o = AntOrder(); tendPause = rng.NextFloat(5.0f, 25.0f); // Dauer und Pausen sind Annahme
            }
            return;
        }
        tendPause -= seconds; strewnWait -= seconds;
        if (tendPause > 0.0f) return;
        AntOrder next;
        next.kind = OrderKind::QueenCare;
        if (strewnWait <= 0.0f)
        {
            if (FindStrewn(w)) { next.stage = 0; next.walk = OrderWalk::Field; next.field = OrderField::Strewn; next.target = q.cell; }
            else strewnWait = 30.0f;
        }
        if (next.walk == OrderWalk::None)
        {
            if (home != 0) { tendPause = 5.0f; return; } // läuft erst in die Kammer
            int seen = 0;
            for (int b = 0; b < items.Length(); b++)
            {
                if (items[b].stage == AntSim::Brood::None || items[b].carrier != 0 || math::cmax(math::abs(items[b].cell - q.cell)) > 8) continue;
                if (rng.NextInt(0, ++seen) == 0) next.item = b;
            }
            if (next.item < 0) { tendPause = 10.0f; return; }
            next.stage = 2; next.walk = OrderWalk::Point; next.target = items[next.item].cell;
        }
        o = next;
        if (w.Ants.TaskState.Length() > 0) { AntTask tk = w.Ants.TaskState[0]; tk.asleep = 0; tk.since = 0.0f; w.Ants.TaskState[0] = tk; }
    }

    void ColonyYear::RemoveQueen(SimWorld& w, bool corpse)
    {
        Ant q = w.Ants.Ants[0];
        if (corpse)
            for (int k = 0; k < w.Ants.Corpses.Length(); k++)
            {
                if (w.Ants.Corpses[k].state != Corpse::None) continue;
                Corpse c{};
                c.cell = q.cell; c.state = Corpse::Lying; c.size = q.size;
                w.Ants.Corpses[k] = c;
                break;
            }
        q.state = AntState::Unborn;
        w.Ants.Ants[0] = q;
        if (w.Motion.Food.Protein.Length() > 0) w.Motion.Food.Protein[0] = 1e3f; // niemand holt mehr Beute für sie
    }

    void ColonyYear::PlaceRivals(SimWorld& w)
    {
        for (int k = 0; k < MaxSexuals; k++) if (Sexuals[k].state >= Sexual::Founder) Sexuals[k] = Sexual();
        for (int i = 0; i < Rivals::Max; i++)
        {
            if (!Others.Q[i].alive) continue;
            for (int k = 0; k < MaxSexuals; k++)
            {
                if (Sexuals[k].state != Sexual::None) continue;
                Sexual x;
                x.caste = Caste::Gyne; x.state = Sexual::Founder; x.ageDays = Clock.queenAge;
                Random r(rng.NextUInt() | 1u);
                x.cell = x.prev = Placer(w).BroodCell(w.Ants.Ants[0].cell, r, 3.0f, 7.0f);
                x.rival = (byte)i;
                Sexuals[k] = x;
                break;
            }
        }
    }

    void ColonyYear::StepRivals(SimWorld& w, float days, float seconds)
    {
        const YearSettings& s = w.Ants.Settings->year;
        if (Others.Count() == 0) return;
        int before = Others.Count();
        bool dead = Clock.queenDead != 0;
        Others.Mortality(s, Clock, Fertility, days, rng);
        if (Others.Count() != before || (dead && !Clock.queenDead)) PlaceRivals(w);
        if (Clock.founding) return;
        bool busy = false;
        for (int k = 0; k < MaxSexuals; k++) if (Sexuals[k].state == Sexual::Fight) busy = true;
        // Sobald Arbeiterinnen da sind: eine nach der anderen kämpft mit der Königin (Bisse, einige Minuten)
        for (int k = 0; k < MaxSexuals; k++)
        {
            Sexual x = Sexuals[k];
            if (x.state < Sexual::Founder) continue;
            x.prev = x.cell;
            if (x.state == Sexual::Founder)
            {
                if (busy || rng.NextFloat() >= YearRules::Chance(1.0f / math::max(0.1f, s.rivalDays), days)) { Sexuals[k] = x; continue; }
                x.state = Sexual::Fight; x.timer = 300.0f + 300.0f * rng.NextFloat();
            }
            busy = true;
            Random r(rng.NextUInt() | 1u);
            x.cell = Placer(w).BroodCell(w.Ants.Ants[0].cell, r, 0.8f, 2.0f);
            x.timer -= seconds;
            if (x.timer > 0.0f) { Sexuals[k] = x; continue; }
            // Entschieden: die Verliererin liegt tot da, die Siegerin ist (weiter) Königin
            bool win = Others.Fight(s, x.rival, Clock, Fertility, rng);
            Ant q = w.Ants.Ants[0];
            if (!win) { int3 c = q.cell; q.cell = q.prev = x.cell; w.Ants.Ants[0] = q; x.cell = c; }
            for (int n = 0; n < w.Ants.Corpses.Length(); n++)
            {
                if (w.Ants.Corpses[n].state != Corpse::None) continue;
                Corpse c{};
                c.cell = x.cell; c.state = Corpse::Lying; c.size = q.size;
                w.Ants.Corpses[n] = c;
                break;
            }
            Sexuals[k] = Sexual();
            busy = false;
        }
    }

    void ColonyYear::UpdateDiet(SimWorld& w, float days)
    {
        // Verhältnis Eiweiß zu Zucker, von dem die Arbeiterinnen gerade leben: solange Zucker in den Vorräten ist, 1:5.
        // Fehlt er und ist Eiweiß im Nest, leben sie davon (bis 5:1). Gleitend über 3 Tage (Annahme).
        float want = 0.2f;
        const NativeArray<AntFood>& food = w.Motion.Food.Food;
        if (w.Motion.Food.Settings != nullptr && w.Motion.Food.Settings->enabled && food.Length() == w.Ants.Ants.Length())
        {
            float sugar = 0.0f, protein = 0.0f; int n = 0;
            const FoodSettings& fs = *w.Motion.Food.Settings;
            for (int i = 1; i < food.Length(); i++)
            {
                if (w.Ants.Ants[i].state == AntState::Unborn) continue;
                // Zucker = was im Kropf ist (bioOn); food.reserve enthält auch das Fett und bliebe bei leerem Kropf hoch
                sugar += w.Motion.Food.Settings->bioOn ? w.Motion.Food.SugarLevel(i, w.Ants.Ants[i].size) : food[i].reserve;
                protein += w.Motion.Food.ProteinLevel(i, false); n++;
            }
            // Sie leben nur davon, wenn sie reichlich davon tragen (im Versuch "nur Eiweiß" 0,2 bis 0,3). Kleine Mengen sind für die
            // Larven; ein junges Nest mit leeren Kröpfen hungert dann, statt an falschem Futter zu sterben (Schwellen sind Annahmen).
            if (n > 0)
                want = 0.2f + 4.8f * (1.0f - math::saturate(sugar / (float)n / 0.2f)) * math::saturate((protein / (float)n - 0.1f) / 0.1f);

            // Ein junges Nest trägt oft Beute und hat trotzdem leere Kröpfe, weil jeder Tropfen Zucker sofort verbraucht wird. Davon leben
            // sie aber: Deckt der geholte Zucker eines Tages ein Viertel des Ruhebedarfs, ist es kein falsches Futter mehr (Annahme)
            const NativeArray<int>& st = w.Motion.Food.Stats;
            if (fs.bioOn && n > 0 && st.Length() > FoodStat::SugarIn)
            {
                int now = st[FoodStat::SugarIn];
                AteSugar = AteSugar * math::exp(-days) + 1e-4f * (float)math::max(0, now - SeenSugar);
                SeenSugar = now;
                float energy = AteSugar * w.Clock.book * fs.sugarEnergy / 0.342f; // J; 1 µl einmolar = 0,342 mg
                want = 0.2f + (want - 0.2f) * (1.0f - math::saturate(energy / (0.25f * fs.restPower * (float)n)));
            }
        }
        // In der Winterruhe frisst niemand: Sie leben vom eigenen Fett, das Eiweiß im Kropf ist kein Futter. Sonst zählte der Kropf, der
        // bis zur Mitte des Winters leer wird, als reine Eiweißkost, und drei Viertel des Volks starben daran.
        if (Hibernating) want = 0.2f;
        DietNow = YearRules::DietFactor(w.Ants.Settings->year, want);
        DietRatio += (want - DietRatio) * (1.0f - math::exp(-days / 3.0f));
    }

    void ColonyYear::AddDaughter(SimWorld& w, float flightDay)
    {
        Daughter d;
        d.seed = rng.NextUInt() % 1000000u + 1u;
        d.fertility = math::sqrt(Fertility * YearRules::Fertility(d.seed)); // beide in 0,67..1,44, also auch das Mittel
        d.flightDay = flightDay;
        if ((int)Daughters.size() >= MaxDaughters) Daughters.erase(Daughters.begin());
        Daughters.push_back(d);
        (void)w;
    }

    bool ColonyYear::DaughterSettings(const AntSettings& mother, int k, AntSettings& out) const
    {
        if (k < 0 || k >= (int)Daughters.size()) return false;
        out = mother;
        out.year.yearOn = true;
        out.year.startStage = 1;
        out.year.startSkipDays = 0.0f;
        out.year.tubeDays = 0.0f;
        out.year.founders = 1;
        out.year.founderFertility = Daughters[(size_t)k].fertility;
        out.year.founderDay = Daughters[(size_t)k].flightDay;
        return true;
    }

    void ColonyYear::StepSexuals(SimWorld& w, float days, float seconds)
    {
        const YearSettings& s = w.Ants.Settings->year;
        float doy = DayOfYear(w), phase = w.Clock.DayPhase();
        bool season = doy >= 181.0f && doy < 243.0f;
        // Schwarmflug: Juli/August, warm genug, wenig Wind, nachmittags (Hart 2018)
        bool fly = season && YearRules::CalendarTemp(s, doy) > s.flightTemp && Wind < s.flightWind && phase > 0.2f && phase < 0.45f;
        for (int k = 0; k < MaxSexuals; k++)
        {
            Sexual x = Sexuals[k];
            if (x.state == Sexual::None || x.state >= Sexual::Founder) continue;
            x.ageDays += days;
            x.prev = x.cell;
            if (x.state == Sexual::Nest && fly && (x.caste == Caste::Male || YearRules::SexualMass(s, x.caste, x.ageDays) >= 15.0f) && rng.NextFloat() < 0.02f * seconds) x.state = Sexual::Leaving;
            if (x.state == Sexual::Leaving)
            {
                for (int step = 0; step < 6; step++) // rund 6 mm je Sekunde den kürzesten Weg hinaus
                {
                    if (AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, x.cell)) { x.state = Sexual::Gather; x.timer = rng.NextFloat(30.0f, 300.0f); break; }
                    int3 best = x.cell; ushort bd = AntSystem::Far;
                    for (int d = 0; d < 27; d++)
                    {
                        int3 q = x.cell + AntUtil::DirFromIndex(d);
                        if (d == 13 || !w.Soil.Grid.InBounds(q) || w.Soil.Cells[w.Soil.Grid.Index(q)] != CellType::Air) continue;
                        ushort v = w.Ants.DistOut[w.Soil.Grid.Index(q)];
                        if (v < bd) { bd = v; best = q; }
                    }
                    if (bd == AntSystem::Far) break;
                    x.cell = best;
                }
            }
            else if (x.state == Sexual::Gather)
            {
                x.timer -= seconds;
                if (x.timer <= 0.0f && fly) { if (x.caste == Caste::Gyne) { FlownGynes++; AddDaughter(w, doy); } else FlownMales++; x = Sexual(); }
            }
            if (x.state != Sexual::None && doy >= s.coolDay) x = Sexual(); // wer bis zum Herbst nicht flog, überlebt nicht (Annahme)
            Sexuals[k] = x;
        }
    }

    // ======================================================================== Vorspulen

    void ColonyYear::SupplyBalance(SimWorld& w, ColonyBalance& c)
    {
        // Was der Halter eingestellt hat, gilt auch beim Vorspulen: Raumtemperatur und angebotenes Futter
        const Habitat& h = w.Habitat;
        if (!h.On) return;
        c.TempShift = h.NestMean(w.Ants.Ants[0].cell) - c.S.summerTemp;
        const FoodSettings* fs = w.Motion.Food.Settings;
        if (fs == nullptr || !fs->enabled || !fs->bioOn) return;
        auto has = [&](int kind) { const HabitatItem& it = h.Item(kind); return it.kind == kind && it.amount > 0.0f; };
        bool sugar = has(HabitatItem::SugarWater) || h.AphidCount() > 0;
        bool protein = has(HabitatItem::Protein);
        c.Protein = protein ? 1.0f : 0.0f;
        if (sugar) return;
        // Nur Eiweiß: davon leben sie, aber das falsche Verhältnis kostet Leben (wie UpdateDiet). Gar nichts: Fettreserven
        c.Sugar = protein ? 0.3f : 0.0f;
        c.DietFactor = protein ? YearRules::DietFactor(c.S, 5.0f) : 1.0f;
    }

    ColonyBalance ColonyYear::ToBalance(SimWorld& w)
    {
        ColonyBalance c;
        c.S = w.Ants.Settings->year;
        c.Clock = Clock;
        c.Day = (float)AbsoluteDay(w);
        c.Fertility = Fertility;
        c.Others = Others;
        c.MaxWorkers = w.Ants.Ants.Length() - 1;
        c.Rng = Random(rng.NextUInt() | 1u);
        SupplyBalance(w, c);
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            if (w.Ants.Ants[i].state == AntState::Unborn) continue;
            ColonyBalance::Worker x;
            x.id = i; x.age = w.Bio[i].ageDays; x.size = w.Ants.Ants[i].size; x.forager = Forager(w, i); x.strain = w.Bio[i].strain;
            c.Workers.push_back(x);
        }
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
        {
            if (w.Ants.BroodItems[b].stage == AntSim::Brood::None) continue;
            ColonyBalance::Item x;
            x.stage = w.Ants.BroodItems[b].stage; x.bio = Brood[b]; x.id = b + 1;
            c.Brood.push_back(x);
        }
        for (int k = 0; k < MaxSexuals; k++)
        {
            if (Sexuals[k].state == Sexual::None || Sexuals[k].state >= Sexual::Founder) continue;
            if (Sexuals[k].caste == Caste::Gyne) c.Gynes++; else c.Males++;
        }
        return c;
    }

    void ColonyYear::FromBalance(SimWorld& w, const ColonyBalance& c, bool start)
    {
        Clock = c.Clock;
        Fertility = c.Fertility;
        Others = c.Others;
        if (Clock.queenDead && w.Ants.Ants[0].state == AntState::Queen) RemoveQueen(w, false);
        if (w.Ants.Settings->year.nestGrows) { NestGrowth g; g.Grow(w, (int)c.Workers.size(), rng); NestDug += g.Dug; NestPlaced += g.Placed; }
        for (int k = math::max(0, c.FlownGynes - MaxDaughters); k < c.FlownGynes; k++) AddDaughter(w, c.FlightDay);
        EggsLaid += c.EggsLaid; EggsEaten += c.EggsEaten; FlownGynes += c.FlownGynes; FlownMales += c.FlownMales;
        int born = (start ? 0 : w.Ants.Stats[AntStat::Born]) + c.Born, died = (start ? 0 : w.Ants.Stats[AntStat::Died]) + c.Died;
        DeadAge += c.Died;
        // Tote: ohne Leichen, die hat die Kolonie in der Zwischenzeit hinausgetragen
        std::vector<byte> keep((size_t)w.Ants.Ants.Length(), 0);
        for (const ColonyBalance::Worker& x : c.Workers)
            if (x.id > 0 && !start)
            {
                keep[(size_t)x.id] = 1;
                AntBio b = w.Bio[x.id]; b.ageDays = x.age; b.strain = x.strain; w.Bio[x.id] = b;
            }
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            if (w.Ants.Ants[i].state == AntState::Unborn || keep[(size_t)i]) continue;
            if (Kill(w, i, false)) w.Bio[i] = AntBio(); // Platz sofort frei
            else if (i < Doomed.Length()) Doomed[i] = 5;
        }
        // Brut: Überlebende bleiben liegen, wo sie sind
        std::vector<byte> has((size_t)w.Ants.BroodItems.Length(), 0);
        for (const ColonyBalance::Item& x : c.Brood) if (x.id > 0 && !start) has[(size_t)x.id - 1] = 1;
        for (int b = 0; b < w.Ants.BroodItems.Length(); b++)
            if (w.Ants.BroodItems[b].stage != AntSim::Brood::None && !has[(size_t)b]) ClearBrood(w, b);
        const AntSettings& as = *w.Ants.Settings;
        const YearSettings& s0 = as.year;
        uint salt = 1;
        for (const ColonyBalance::Item& x : c.Brood)
        {
            int b = x.id > 0 && !start ? x.id - 1 : NewBrood(w, x.stage, x.bio, salt++);
            if (b < 0) continue;
            AntSim::Brood br = w.Ants.BroodItems[b];
            br.stage = x.stage;
            br.age = x.bio.progress * (br.stage == AntSim::Brood::Egg ? as.eggSeconds : br.stage == AntSim::Brood::Larva ? as.larvaSeconds : as.pupaSeconds);
            w.Ants.BroodItems[b] = br;
            Brood[b] = x.bio;
        }
        // Neue Arbeiterinnen: Ammen in der Brutkammer, ältere über die Kammern verteilt
        std::vector<int> rooms;
        for (int k = 1; k < w.Ants.Chambers.Length(); k++) if (w.Ants.Chambers[k].w > 0.0f) rooms.push_back(k);
        for (const ColonyBalance::Worker& x : c.Workers)
        {
            if (x.id > 0 && !start) continue;
            Random r(rng.NextUInt() | 1u);
            bool elsewhere = !rooms.empty() && x.age > 20.0f && r.NextFloat() < 0.85f;
            int3 at = elsewhere ? NestGrowth::FloorIn(w, rooms[(size_t)r.NextInt(0, (int)rooms.size())], r)
                                : Placer(w).BroodCell(w.Ants.Ants[0].cell, r, 0.0f, 7.5f);
            Hatch(w, at, x.age, x.size);
        }
        // Geschlechtstiere
        int g = c.Gynes, m = c.Males;
        for (int k = 0; k < MaxSexuals; k++)
        {
            Sexual x = Sexuals[k];
            if (x.state != Sexual::None && !start)
            {
                int& left = x.caste == Caste::Gyne ? g : m;
                if (left > 0) { left--; continue; }
            }
            Sexuals[k] = Sexual();
        }
        for (int k = 0; k < MaxSexuals && g + m > 0; k++)
        {
            if (Sexuals[k].state != Sexual::None) continue;
            Sexual x;
            x.caste = g > 0 ? Caste::Gyne : Caste::Male;
            if (g > 0) g--; else m--;
            Random r(rng.NextUInt() | 1u);
            x.cell = x.prev = Placer(w).BroodCell(w.Ants.Ants[0].cell, r, 0.0f, 7.5f);
            x.state = Sexual::Nest;
            x.ageDays = s0.gyneDays; // beim Vorspulen geschlüpft: gilt als ausgereift
            Sexuals[k] = x;
        }
        PlaceRivals(w);
        w.Ants.Stats[AntStat::Born] = born;
        w.Ants.Stats[AntStat::Died] = died;
        Recount(w);
    }

    void ColonyYear::StartWinter(SimWorld& w)
    {
        const YearSettings& s = w.Ants.Settings->year;
        float doy = DayOfYear(w);
        if (!On || !s.winter || doy >= s.coolDay || doy < s.warmDay) return; // läuft schon
        YearDay0 += (double)(s.coolDay - doy);
    }

    void ColonyYear::EndWinter(SimWorld& w)
    {
        const YearSettings& s = w.Ants.Settings->year;
        float doy = DayOfYear(w);
        if (!On || !s.winter || (doy < s.coolDay && doy >= s.warmDay)) return; // es ist kein Winter
        YearDay0 += (double)(doy >= s.coolDay ? 365.0f - doy + s.warmDay : s.warmDay - doy);
    }

    void ColonyYear::FastForward(SimWorld& w, float days)
    {
        if (!On || days <= 0.0f) return;
        Recount(w);
        ColonyBalance c = ToBalance(w);
        c.Advance(days);
        w.Clock.day += (double)days;
        FromBalance(w, c, false);
        settleMoves = w.Ants.Stats[AntStat::QueenMoves]; settleUntil = w.Tick + 400;
        SetClimate(w);
        w.Habitat.Skip((double)days); // Boden und Läuse neu einschwingen
        Skipped++;
    }

    void ColonyYear::Dispose()
    {
        if (Brood.IsCreated()) Brood.Dispose();
        if (Sexuals.IsCreated()) Sexuals.Dispose();
        if (Torpid.IsCreated()) Torpid.Dispose();
        if (Doomed.IsCreated()) { Doomed.Dispose(); DyingDays.Dispose(); DyingCause.Dispose(); }
        if (ripeWait.IsCreated()) ripeWait.Dispose();
        if (DistStrewn.IsCreated()) DistStrewn.Dispose();
        held.clear(); strewnQueue.clear();
        tendPause = strewnWait = careGap = 0.0f;
        On = false;
    }
}
