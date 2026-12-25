// Kennzahlen der Kolonie (siehe ColonyMetrics.h). Liest nur, ändert nichts: Ergebnis hängt nicht von der Aufrufzeit ab.
#include "antsim/ColonyMetrics.h"
#include "antsim/SimWorld.h"
#include <algorithm>
#include <cstdio>

namespace AntSim
{
    namespace
    {
        double Pct(std::vector<float>& v, double q)
        {
            if (v.empty()) return 0.0;
            size_t k = (size_t)std::min<double>((double)v.size() - 1, q * (double)(v.size() - 1) + 0.5);
            std::nth_element(v.begin(), v.begin() + (long)k, v.end());
            return v[k];
        }
        double Sum(const NativeArray<float>& a, float thr, int& cells)
        {
            double s = 0;
            cells = 0;
            if (!a.IsCreated()) return 0;
            for (int i = 0; i < a.Length(); i++)
            {
                float x = a[i];
                if (x > 0.0f) s += x;
                if (x > thr) cells++;
            }
            return s;
        }
        const char* ItemName(int kind)
        {
            switch (kind)
            {
                case HabitatItem::SugarWater: return "zuckerwasser";
                case HabitatItem::SugarWater2: return "zuckerwasser2";
                case HabitatItem::Protein: return "eiweiss";
                case HabitatItem::Water: return "wasser";
                case HabitatItem::Plant: return "pflanze";
                case HabitatItem::Lamp: return "lampe";
                case HabitatItem::WetSide: return "feucht";
                case HabitatItem::Midden: return "abfall";
                default: return "ding";
            }
        }
    }

    void ColonyMetricsHygiene(const SimWorld& w, MetricList& out);

    void ColonyMetrics(const SimWorld& w, MetricList& out)
    {
        auto add = [&](const char* k, double v) { out.push_back({k, v}); };
        if (!w.Initialized) return;
        const AntSystem& A = w.Ants;
        add("kolonie.tag", w.Clock.day);
        add("kolonie.zeitraffer", w.Clock.timeLapse);
        add("kolonie.tageszeit", w.Clock.DayPhase());
        add("kolonie.sekunden", w.SimulatedSeconds());

        // Tiere: Alter (Kolonietage), Fett, Wasser, Erregung, Sporen, Ausflüge, Gedächtnis
        std::vector<float> ages;
        double fatIn = 0, fatOut = 0, water = 0, excite = 0, spores = 0, trips = 0, visits = 0;
        int nIn = 0, nOut = 0, n = 0, goal = 0, home = 0, atHome = 0, inside = 0, dry = 0;
        int nb = std::min(w.Bio.IsCreated() ? w.Bio.Length() : 0, A.Ants.Length());
        for (int i = 1; i < nb; i++)
        {
            const AntBio& b = w.Bio[i];
            const Ant& a = A.Ants[i];
            if (!b.alive || a.state == AntState::Unborn) continue;
            n++;
            ages.push_back(b.ageDays);
            bool forager = a.state == AntState::Forage || b.trips > 0.0f;
            if (forager) { fatOut += b.fat; nOut++; } else { fatIn += b.fat; nIn++; }
            water += b.water; excite += b.excite; spores += b.spores; trips += b.trips; visits += b.visits;
            if (b.goal) goal++;
            if (b.home.x != 0 || b.home.y != 0 || b.home.z != 0)
            {
                home++;
                if (a.state != AntState::Forage && math::length(float3(a.cell - b.home)) <= A.Settings->tasks.homeRadius) atHome++;
                if (a.state != AntState::Forage) inside++;
            }
            if (b.water < 0.25f) dry++;
        }
        add("tier.erfasst", n);
        add("alter.median_tage", Pct(ages, 0.5));
        add("alter.p10_tage", Pct(ages, 0.1));
        add("alter.p90_tage", Pct(ages, 0.9));
        add("vorrat.fett_innen_J", nIn ? fatIn / nIn : 0.0);
        add("vorrat.fett_sammlerin_J", nOut ? fatOut / nOut : 0.0);
        add("vorrat.wasser_mittel", n ? water / n : 0.0);
        add("vorrat.durstig_anteil", n ? (double)dry / n : 0.0);
        add("tier.erregung_mittel", n ? excite / n : 0.0);
        add("tier.sporen_mittel", n ? spores / n : 0.0);
        add("tier.ausfluege_mittel", n ? trips / n : 0.0);
        add("tier.besuche_mittel", n ? visits / n : 0.0);
        add("tier.mit_ziel_anteil", n ? (double)goal / n : 0.0);
        add("tier.mit_heimatzone_anteil", n ? (double)home / n : 0.0);
        add("tier.in_heimatzone_anteil", inside ? (double)atHome / inside : 0.0); // im Nest und höchstens homeRadius von der eigenen Mitte weg

        // Kropf und Vorräte der Bewegungsschicht (Nutrition)
        const Nutrition& F = w.Motion.Food;
        if (F.Food.IsCreated() && F.Food.Length() > 0)
        {
            double crop = 0, sat = 0;
            int m = 0, hungry = 0;
            for (int i = 1; i < std::min(F.Food.Length(), A.Ants.Length()); i++)
            {
                if (A.Ants[i].state == AntState::Unborn) continue;
                crop += F.Food[i].crop; sat += F.Food[i].reserve; m++;
                if (F.Food[i].reserve < 0.3f) hungry++;
            }
            add("vorrat.kropf_mittel_ul", m ? crop / m : 0.0);
            add("vorrat.satt_mittel", m ? sat / m : 0.0);
            add("vorrat.hungrig_anteil", m ? (double)hungry / m : 0.0);
            if (F.Food.Length() > 0) add("vorrat.koenigin_satt", F.Food[0].reserve);
        }
        if (F.LarvaFood.IsCreated() && A.BroodItems.IsCreated())
        {
            double lf = 0;
            int nl = 0;
            for (int i = 0; i < std::min(F.LarvaFood.Length(), A.BroodItems.Length()); i++)
                if (A.BroodItems[i].stage == Brood::Larva) { lf += F.LarvaFood[i]; nl++; }
            add("vorrat.larven_futter_mittel", nl ? lf / nl : 0.0);
        }
        if (F.Sources.IsCreated())
        {
            double s = 0;
            for (int i = 0; i < F.Sources.Length(); i++) s += F.Sources[i].w;
            add("vorrat.futterstellen_ul", s);
        }

        // Feste Umgebung (Paket H): je Gegenstand Art, Lage (Zellen), Größe und Vorrat
        if (w.Habitat.Items.IsCreated())
        {
            int k = 0;
            for (int i = 0; i < w.Habitat.Items.Length(); i++)
            {
                const HabitatItem& it = w.Habitat.Items[i];
                if (it.kind == HabitatItem::None) continue;
                char b[96];
                std::snprintf(b, sizeof b, "umgebung.%d.%s.", k, ItemName(it.kind));
                std::string p = b;
                out.push_back({p + "art", it.kind});
                out.push_back({p + "x", it.pos.x}); out.push_back({p + "y", it.pos.y}); out.push_back({p + "z", it.pos.z});
                out.push_back({p + "halb_x", it.half.x}); out.push_back({p + "halb_z", it.half.z});
                out.push_back({p + "menge", it.amount});
                k++;
            }
            add("umgebung.anzahl", k);
        }

        // Duftfelder
        int cells = 0;
        double s = Sum(A.FoodTrail, 0.01f, cells);
        add("duft.futterspur_summe", s); add("duft.futterspur_spalten", cells);
        s = Sum(A.TrailPher, 0.01f, cells);
        add("duft.spur_summe", s); add("duft.spur_zellen", cells);
        s = Sum(A.BuildPher, 0.01f, cells);
        add("duft.bauduft_summe", s); add("duft.bauduft_zellen", cells);
        s = Sum(A.DigPher, 0.01f, cells);
        add("duft.grabduft_summe", s); add("duft.grabduft_zellen", cells);
        if (A.Recruit.IsCreated() && A.Recruit.Length() >= 2)
        {
            add("rekrutierung.anregung", A.Recruit[0]);
            add("rekrutierung.hunger", A.Recruit[1]);
        }

        // Brut: getragen, Lage (Tiefe unter der Original-Oberfläche)
        if (A.BroodItems.IsCreated())
        {
            int carried = 0, nbr = 0;
            double depth = 0;
            for (int i = 0; i < A.BroodItems.Length(); i++)
            {
                const Brood& b = A.BroodItems[i];
                if (b.stage == Brood::None) continue;
                nbr++;
                if (b.carrier > 0) carried++;
                int3 c = math::clamp(b.cell, int3(0), w.Soil.Grid.size - 1);
                depth += (w.Soil.InitialHeight[w.Soil.Grid.Column(c)] - b.cell.y) * (double)w.Soil.Grid.cell * 10.0;
            }
            add("brut.stuecke", nbr);
            add("brut.getragen", carried);
            add("brut.tiefe_mittel_mm", nbr ? depth / nbr : 0.0);
        }
        ColonyMetricsHygiene(w, out);
    }

    /// Hygiene und Alarm (Paket K): Zähler aus HygieneStat / AlarmStat.
    void ColonyMetricsHygiene(const SimWorld& w, MetricList& out)
    {
        static const char* hy[] = {"hygiene.toiletten", "hygiene.toilettenbesuche", "hygiene.abfall_innen", "hygiene.abfall_haufen",
                                   "hygiene.abfall_gemacht", "hygiene.abfall_hinaus", "hygiene.schimmel", "hygiene.sporen_promille",
                                   "hygiene.sporen_max_promille", "hygiene.kontakte", "hygiene.selbst_putzen", "hygiene.fremd_putzen",
                                   "hygiene.sporen_tote", "hygiene.brut_tot", "hygiene.draussen_gehalten"};
        static const char* al[] = {"alarm.erregt", "alarm.duft_gebend", "alarm.eindringlinge", "alarm.betastet", "alarm.erkannt",
                                   "alarm.angriffe", "alarm.zurueckgewichen", "alarm.eindringlinge_tot", "alarm.arbeiterinnen_tot",
                                   "alarm.waechterinnen", "alarm.brut_gerettet", "alarm.flucht", "alarm.sichere_kammer"};
        const NativeArray<int>& h = w.Hygiene.Stats;
        if (h.IsCreated())
            for (int i = 0; i < std::min(h.Length(), (int)(sizeof hy / sizeof *hy)); i++) out.push_back({hy[i], h[i]});
        const NativeArray<int>& a = w.Alarm.Stats;
        if (a.IsCreated())
            for (int i = 0; i < std::min(a.Length(), (int)(sizeof al / sizeof *al)); i++) out.push_back({al[i], a[i]});
    }

    std::string ColonyMetricsText(const SimWorld& w)
    {
        MetricList l;
        ColonyMetrics(w, l);
        std::string s;
        char b[64];
        for (auto& kv : l)
        {
            std::snprintf(b, sizeof b, "%.9g", kv.second);
            s += kv.first + "=" + b + "\n";
        }
        return s;
    }

    std::string ForagerListText(const SimWorld& w, int top)
    {
        std::vector<int> ids;
        double all = 0.0;
        int out = 0, never = 0;
        const auto outside = [&](int i) { return AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, w.Ants.Ants[i].cell); };
        for (int i = 0; i < std::min(w.Ants.Ants.Length(), w.Bio.Length()); i++)
        {
            const byte st = w.Ants.Ants[i].state;
            if (st == AntState::Unborn || st == AntState::Queen || w.Bio[i].alive == 0) continue;
            ids.push_back(i);
            all += w.Bio[i].trips;
            never += w.Bio[i].trips < 0.5f;
            out += outside(i);
        }
        std::stable_sort(ids.begin(), ids.end(), [&](int a, int b) { return w.Bio[a].trips > w.Bio[b].trips; });
        double best = 0.0;
        const size_t fifth = (ids.size() + 4) / 5;
        for (size_t k = 0; k < fifth; k++) best += w.Bio[ids[k]].trips;
        char b[200];
        std::snprintf(b, sizeof b, "%d Arbeiterinnen, %d draußen, %.0f Sammelgänge, davon %.0f %% von den fleißigsten 20 %%, %d waren nie sammeln\n",
            (int)ids.size(), out, all, all > 0.0 ? 100.0 * best / all : 0.0, never);
        std::string s = b;
        for (size_t k = 0; k < ids.size() && (int)k < top; k++)
        {
            const Ant& a = w.Ants.Ants[ids[k]];
            const char* doing = a.state == AntState::Forage ? (a.foodTrip != 0 ? "bringt heim" : "sucht Futter") : a.state == AntState::Rest ? "im Nestdienst oder ruht"
                : a.state == AntState::Explore ? "gräbt" : a.state == AntState::Carry ? "trägt Erde" : a.state == AntState::BroodCarry ? "trägt Brut" : "trägt eine Tote";
            std::snprintf(b, sizeof b, "Nr. %d: %.0f Gänge, %.0f Tage alt, %s, %s\n", ids[k], w.Bio[ids[k]].trips, w.Bio[ids[k]].ageDays, outside(ids[k]) ? "draußen" : "im Nest", doing);
            s += b;
        }
        return s;
    }
}
