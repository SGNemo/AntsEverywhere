// Regeln für Königin, Brut, Jahresuhr und Sterblichkeit + Kolonie-Bilanz zum Vorspulen (siehe ColonyYear.h).
#include "antsim/ColonyYear.h"
#include "antsim/SimWorld.h"
#include <algorithm>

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
            if (c.reserve <= 0.0f || (float)brood >= s.foundingBrood * fertility) return 0.0f;
            return s.foundingLay * fertility;
        }
        float warm = 0.5f + 0.5f * math::saturate((c.meanTemp - s.layMinTemp) / 3.0f); // 20 °C halb, ab 23 °C voll (Annahme)
        float mean = math::min(s.layMax, s.layBase + s.layPer100 * 0.01f * (float)workers) * fertility;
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

    float YearRules::ClimateDeathPerDay(float t)
    {
        // Winterruhe bei +2 °C kostet mehr als bei 7-8 °C (Haatanen 2015; Höhe ist Annahme).
        // Dauerhitze 35/30 °C (Mittel 32,5): 2,5 % je Tag, 40/35 °C (Mittel 37,5) deutlich mehr (da Silva 2026).
        static const float k[6][2] = { {2.0f, 0.0015f}, {7.0f, 0.0f}, {28.0f, 0.0f}, {30.0f, 0.004f}, {32.5f, 0.025f}, {37.5f, 0.3f} };
        return Table(k, 6, t);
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

    // ======================================================================== Bilanz

    void ColonyBalance::Found(const YearSettings& s, uint seed, float flightDay)
    {
        S = s;
        Clock = SeasonClock{};
        Clock.founding = 1;
        Clock.reserve = s.queenReserve;
        Clock.meanTemp = s.summerTemp;
        Day = flightDay;
        Fertility = YearRules::Fertility(seed);
        Workers.clear(); Brood.clear();
        Gynes = Males = FlownGynes = FlownMales = Born = Died = EggsLaid = EggsEaten = 0;
        LifeSum = 0.0f; StarveDays = 0.0f; nextId = 1;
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

    void ColonyBalance::Step(float dt)
    {
        float doy = YearRules::DayOfYear(Day);
        float temp = UseCalendar ? YearRules::CalendarTemp(S, doy)
                                 : Temp + (math::frac(Day) < 0.5f ? TempDay : -TempDay);
        int waveBefore = Clock.waveCount;
        bool wasCooled = Clock.cooled != 0;
        bool newWave = YearRules::AdvanceClock(S, Clock, temp, dt);
        float mean = Clock.meanTemp;
        int workers = (int)Workers.size();

        // --- Königin
        if (!Clock.queenDead && Rng.NextFloat() < YearRules::Chance(YearRules::QueenDeathPerDay(S, mean, Clock.founding != 0, Clock.queenAge), dt)) Clock.queenDead = 1;

        // --- Neuer Schub: ruhende Larven wachen auf; in großen, alten, satten Kolonien werden einige Geschlechtstiere
        if (newWave)
        {
            bool sexual = wasCooled && Workers.size() >= (size_t)math::min(S.sexualWorkers, (int)(0.95f * (float)MaxWorkers)) &&
                          Clock.queenAge > 365.0f * S.sexualYears && Protein > 0.7f && Sugar > 0.7f;
            for (Item& b : Brood)
            {
                if (b.stage != Brood::Larva) continue;
                b.bio.dormant = 0;
                if (sexual && b.bio.wintered && Rng.NextFloat() < S.sexualShare) b.bio.caste = Rng.NextFloat() < 0.5f ? Caste::Gyne : Caste::Male;
            }
        }

        // --- Eiablage
        float rate = YearRules::EggsPerDay(S, Clock, workers, (int)Brood.size(), Protein, Fertility);
        float room = math::saturate(((float)MaxWorkers * 1.15f - (float)(workers + (int)Brood.size())) / (0.15f * (float)MaxWorkers));
        Clock.eggDebt += rate * room * dt;
        while (Clock.eggDebt >= 1.0f)
        {
            Clock.eggDebt -= 1.0f;
            Item e; e.stage = Brood::Egg;
            Brood.push_back(e);
            EggsLaid++;
        }

        // --- Brut
        int larvae = Count(Brood::Larva);
        float care = Clock.founding ? (Clock.reserve > 0.0f ? 1.0f : 0.0f) : YearRules::LarvaCare(S, workers, larvae) * Protein;
        bool pupate = YearRules::MayPupate(S, Clock);
        bool winter = YearRules::Hibernating(Clock);
        for (size_t k = 0; k < Brood.size();)
        {
            Item& b = Brood[k];
            bool gone = Rng.NextFloat() < YearRules::Chance(YearRules::BroodDeathPerDay(S, b.stage, mean), dt);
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
                if (!pupate) b.bio.dormant = 1;
                if (winter) b.bio.wintered = 1;
            }
            b.bio.progress += dev;
            if (b.bio.progress >= 1.0f && b.stage == Brood::Larva && b.bio.dormant) b.bio.progress = 1.0f; // reif, wartet
            else if (b.bio.progress >= 1.0f)
            {
                b.bio.progress -= 1.0f;
                b.stage++;
                if (b.stage == Brood::Pupa && Clock.founding) Clock.reserve -= S.naniticCost;
                if (b.stage > Brood::Pupa)
                {
                    if (b.bio.caste == Caste::Gyne) Gynes++;
                    else if (b.bio.caste == Caste::Male) Males++;
                    else
                    {
                        if ((int)Workers.size() >= MaxWorkers) { b.stage = Brood::Pupa; b.bio.progress = 1.0f; k++; continue; }
                        Worker w; w.id = nextId++;
                        w.size = Born < 20 ? 0.75f : 1.0f;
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
            float r = YearRules::AgeDeathPerDay(S, w.age, w.forager && !winter) * DietFactor + climate;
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
            FlownGynes += Gynes; FlownMales += Males; Gynes = Males = 0;
        }
        (void)waveBefore;
        Day += dt;
    }

    // ======================================================================== Laufende Welt

    void ColonyYear::Init(SimWorld& w) { }

    void ColonyYear::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!w.Ants.Settings->year.yearOn) return;
    }

    void ColonyYear::Dispose() { }
}
