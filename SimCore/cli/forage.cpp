// antsim forage: misst die Futtersuche gegen die Zahlen aus dem Studien-Dokument.
//   antsim forage [--hours H] [--seed N] [--ants N] [--every MIN] [--hungry] [--serial] [--set name=wert]...   Verlauf einer Kolonie
//   antsim forage --test   Wahlformel, Gedächtnis, Wunschvolumen, Zerfall, starke Spur gegen keine Spur
#include "antsim/SimWorld.h"
#include "antsim/SettingsTable.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace AntSim;

// antsim abnahme liest die Messwerte mit (Name, Soll-Bereich, Ist), statt sie neu zu messen.
#include "ForageValues.h"
std::vector<ForageValue>* ForageSink = nullptr;

namespace
{
    struct Sets { SoilSettings soil; AntSettings ants; MotionSettings motion; };

    bool Set(Sets& s, const std::string& kv)
    {
        size_t eq = kv.find('=');
        std::string err;
        if (eq == std::string::npos || !ApplySetting(s.soil, s.ants, s.motion, kv.substr(0, eq), kv.substr(eq + 1), err))
        {
            std::fprintf(stderr, "--set %s: %s\n", kv.c_str(), err.c_str());
            return false;
        }
        return true;
    }

    void Row(const char* name, double soll1, double soll2, double ist)
    {
        if (ForageSink) ForageSink->push_back({name, ist, soll1, soll2});
        std::printf("| %s | %g bis %g | %.3g | %s |\n", name, soll1, soll2, ist, ist >= soll1 && ist <= soll2 ? "ok" : "ABWEICHUNG");
    }

    /// Unerfahrene Sammlerinnen am Ausgang: Anteil, der in die richtige Richtung läuft, mit gemalter Spur von so vielen Passagen.
    /// turn ≠ 0: Die Spur zeigt um diesen Winkel am Futter vorbei (Konflikt mit dem Gedächtnis). Dann zählt nur, wer einem von beiden
    /// folgt, und das Ergebnis ist der Anteil, der seinem Gedächtnis folgt. Gelaufen wird nur draußen, das Nest wird nicht gegraben (Ruhezeit 0).
    double Find(Sets s, uint seed, float passages, float seconds, int visits, float turn = 0.0f)
    {
        s.ants.foraging.seekWater = false; s.ants.foraging.seekProtein = false; // hier geht es nur um Zucker (Evison 2008)
        SimWorld w;
        w.Init(&s.soil, &s.ants, seed, &s.motion);
        w.Step(20);
        const GridInfo& g = w.Soil.Grid;
        int3 e = w.Ants.NestEntrance;
        float3 food = w.Motion.Food.Sources[0].xyz();
        int n = 0;
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn) continue;
            int3 p = e + int3(n % 5 - 2, 0, (n / 5) % 3);
            p = math::clamp(p, int3(1), g.size - 2);
            p.y = math::clamp(w.Soil.HeightMap[g.Column(p)], 0, g.size.y - 1);
            a.cell = p; a.prev = p; a.foodKnown = 0; a.age = 4000.0f; w.Bio[i].visits = 0;
            w.Motion.Food.Food[i].crop = 0.0f; // leer, damit jede trinken kann
            ForageView v = w.Foraging.View(w, SimWorld::TickSeconds);
            v.Begin(a, i);
            if (visits > 0) { a.foodKnown = 1; a.foodMem = int3(food); w.Bio[i].visits = (ushort)visits; }
            n++;
        }
        float3 target = food;
        if (turn != 0.0f)
        {
            // auf die Seite, auf der mehr Platz ist
            float3 v0 = food - float3(e), best = food; float room = -1e9f;
            for (int sg = -1; sg <= 1; sg += 2)
            {
                float sn, cs; math::sincos(sg * turn, sn, cs);
                float3 q = float3(e) + float3(cs * v0.x + sn * v0.z, 0.0f, -sn * v0.x + cs * v0.z);
                float free = math::min(math::min(q.x, g.size.x - 1 - q.x), math::min(q.z, g.size.z - 1 - q.z));
                if (free > room) { room = free; best = q; }
            }
            target = math::clamp(best, float3(1.0f), float3(g.size - 2));
        }
        int steps = (int)math::length((target - float3(e)).xz());
        for (int k = 0; k <= steps; k++)
        {
            float3 q = math::lerp(float3(e), target, (float)k / steps);
            w.Foraging.Deposit(g, (int)q.x, (int)q.z, passages, 0.1f);
        }
        w.Foraging.ExitTrail = passages;
        // Richtig = beim ersten Mal 4 cm vom Eingang entfernt höchstens 28° neben der Richtung zum Futter. Das Nest liegt an der
        // Scheibe, nur ein Halbkreis ist frei: blind träfen das 56/180 = 31 %, wie ohne Spur gemessen (Evison 2008).
        std::vector<byte> hit(w.Ants.Ants.Length(), 0);
        float2 to = math::normalizesafe((food - float3(e)).xz()), alt = math::normalizesafe((target - float3(e)).xz());
        for (int t = 0; t < (int)(seconds / SimWorld::TickSeconds); t++)
        {
            w.Step(1);
            for (int i = 1; i < (int)hit.size(); i++)
            {
                if (hit[i] != 0 || w.Ants.Ants[i].state != AntState::Forage) continue;
                float2 d = float3(w.Ants.Ants[i].cell - e).xz();
                if (math::length(d) < 40.0f) continue;
                hit[i] = math::dot(math::normalizesafe(d), to) >= 0.883f ? 2 : 1;
                if (turn != 0.0f && hit[i] == 1 && math::dot(math::normalizesafe(d), alt) < 0.883f) hit[i] = 3; // weder noch
            }
        }
        int h = 0, all = 0;
        for (byte b : hit) { h += b == 2; all += b == 1 || b == 2; }
        return all > 0 ? (double)h / all : 0.0;
    }

    /// 20 Nester je Seed (Seed 1: Nest 1 bis 20, Seed 2: 21 bis 40 ...). Mit immer denselben 10 Nestern lag die starke Spur zufällig
    /// bei 77 %, über 40 Nester waren es 70 % (23.12.).
    int Test(Sets base, uint seed = 1)
    {
        base.ants.habitat.nestX = 0.46f; base.ants.habitat.nestZ = 0.0f; // Aufbau an der Vorderscheibe, siehe Find
        const ForagingSettings& f = base.ants.foraging;
        std::printf("| Messung | Soll | Ist | |\n|---|---|---|---|\n");
        ForagingSettings open = f; open.naiveCap = 1.0f;
        Row("Gabelung 6 Passagen gegen 0 (ohne Kappung)", 0.79, 0.81, ForageView::ForkChance(open, 6, 0));
        Row("Gabelung 20 Passagen gegen 0 (ohne Kappung)", 0.94, 0.96, ForageView::ForkChance(open, 20, 0));
        Row("Gabelung, Unerfahrene, starke Spur", 0.74, 0.83, ForageView::ForkChance(f, 200, 0));
        Row("Gedaechtnis nach 1 Besuch", 0.74, 0.76, ForageView::MemoryChance(f, 1));
        Row("Gedaechtnis nach 3 Besuchen", 0.94, 0.96, ForageView::MemoryChance(f, 3));
        Random r(12345u);
        double sum[2] = {}, small[2] = {};
        int n = 200000;
        for (int k = 0; k < n; k++)
        {
            float u1 = math::max(1e-6f, r.NextFloat()), u2 = r.NextFloat();
            float z = math::sqrt(-2.0f * math::log(u1)) * math::cos(2.0f * math::PI_F * u2);
            for (int h = 0; h < 2; h++) { float v = ForageView::DesiredVolume(z, (float)h); sum[h] += v; small[h] += v <= 0.3f ? f.layChance : 0.0; }
        }
        Row("Wunschvolumen nach 1 Tag Hunger (ul)", 0.55, 0.70, sum[0] / n);
        Row("Wunschvolumen nach 8 Tagen Hunger (ul)", 0.80, 0.95, sum[1] / n);
        Row("legen am 0,3-ul-Tropfen, 1 Tag", 0.30, 0.42, small[0] / n);
        Row("legen am 0,3-ul-Tropfen, 8 Tage", 0.08, 0.16, small[1] / n);
        {
            Sets s = base; SimWorld w; s.ants.antCount = 1;
            w.Init(&s.soil, &s.ants, 1, &s.motion); w.Step(20);
            const GridInfo& g = w.Soil.Grid;
            int x = g.size.x / 2, z = g.size.z / 2;
            w.Foraging.Deposit(g, x, z, 5.0f, f.trailLongShare);
            float v0 = w.Foraging.Smell[x + g.size.x * z];
            w.Step((int)(2820.0f / SimWorld::TickSeconds));
            Row("Spur nach 47 min (Rest)", 0.40, 0.44, w.Foraging.Smell[x + g.size.x * z] / v0);
        }
        Row("Sammelbereitschaft nach 10 min bei 40 °C", 0.95, 1.0, ForageView::HeatWill(ForageView::HeatRate(40) / 6));
        Row("Sammelbereitschaft nach 1 h bei 40 °C", 0.25, 0.35, ForageView::HeatWill(ForageView::HeatRate(40)));
        {
            float load = 0; // zwei Wochen 35 °C am Tag, 30 °C in der Nacht, mit demselben Abklingen wie in Social
            for (int h = 0; h < 14 * 24; h++) load = load * math::exp(-1.0f / 168.0f) + ForageView::HeatRate(h % 24 < 12 ? 35.0f : 30.0f);
            Row("Sammelbereitschaft nach 2 Wochen 35/30 °C", 0.39, 0.49, ForageView::HeatWill(load));
        }
        {
            // Wendt 2019: 8 Gänge im Wechsel 0,25 und 1,5 mol/l. Annahme 1 = trinkt durch, 0 = lehnt ab; die 0,99 beim ersten Gang ist Grundwert
            Random r(4711u); double first = 0, later = 0, rich = 0; const int n = 4000;
            for (int k = 0; k < n; k++)
            {
                float ex = 0.0f;
                for (int v = 0; v < 8; v++)
                {
                    float mol = v % 2 == 0 ? 0.25f : 1.5f;
                    bool ok = r.NextFloat() >= ForageView::SpurnChance(base.ants.foraging, ex, mol, 0.0f);
                    (v == 0 ? first : v % 2 == 0 ? later : rich) += ok;
                    ex = ForageView::Expect(ex, mol, ok);
                }
            }
            Row("0,25 mol/l angenommen, erster Gang", 0.95, 1.0, first / n);
            Row("0,25 mol/l angenommen, wenn 1,5 bekannt ist", 0.34, 0.44, later / (3.0 * n));
            Row("1,5 mol/l angenommen", 0.95, 1.0, rich / (4.0 * n));
        }
        double a = 0, b = 0, m = 0, c = 0; const int runs = 20; const uint first = (math::max(1u, seed) - 1) * runs;
        for (uint sd = first + 1; sd <= first + runs; sd++) { a += Find(base, sd, 500, 40, 0); b += Find(base, sd, 0, 40, 0); m += Find(base, sd, 0, 40, 3); c += Find(base, sd, 60, 40, 3, 1.2f); }
        Row("starke Spur (500 Passagen): richtige Richtung", 0.70, 0.84, a / runs);
        Row("ohne Spur: richtige Richtung", 0.25, 0.37, b / runs);
        Row("Gedaechtnis (3 Besuche), richtige Richtung", 0.85, 1.0, m / runs);
        Row("Konflikt: Gedaechtnis (3 Besuche) gegen Spur 69 Grad daneben", 0.82, 1.0, c / runs);
        return 0;
    }
}

int ForageMain(int argc, char** argv, int start)
{
    Sets s;
    double hours = 1.0, every = 10.0;
    uint seed = 1;
    bool test = false, hungry = false;
    for (int i = start; i < argc; i++)
    {
        std::string a = argv[i];
        const char* v = i + 1 < argc ? argv[i + 1] : "";
        if (a == "--test") test = true;
        else if (a == "--hungry") hungry = true;
        else if (a == "--serial") Jobs::Parallel = false;
        else if (a == "--hours") { hours = std::atof(v); i++; }
        else if (a == "--every") { every = std::atof(v); i++; }
        else if (a == "--seed") { seed = (uint)std::atoi(v); i++; }
        else if (a == "--ants") { if (!Set(s, std::string("antCount=") + v) || !Set(s, std::string("startWorkers=") + v)) return 2; i++; }
        else if (a == "--set") { if (!Set(s, v)) return 2; i++; }
        else { std::fprintf(stderr, "Unbekannte Option %s\n", a.c_str()); return 2; }
    }
    if (test) return Test(s, seed);
    SimWorld w;
    w.Init(&s.soil, &s.ants, seed, &s.motion);
    w.Step(1);
    if (hungry) // mehrere Tage ohne Futter: alle Kröpfe leer
        for (int i = 1; i < w.Motion.Food.Food.Length(); i++) { w.Motion.Food.Food[i].crop = 0.0f; w.Motion.Food.Food[i].reserve = 0.3f; w.Foraging.Minds[i].hungerSeen = 0.8f; w.Bio[i].fat *= 0.5f; }
    std::printf("min  tiere draussen gaenge(ged/spur/suche)  besuche(ged/spur/suche)  spurheim/ohne/hin  ohneFund umkehr gabel  ausgangSpur satt%% hungerSeen  wasser/eiweiss/laeuse eiweissBedarf larven larvenSatt wasserMittel durstige fettMittel\n");
    double step = every * 60.0;
    for (double t = 0; t < hours * 3600.0; t += step)
    {
        w.Step((int)(step / SimWorld::TickSeconds));
        auto& S = w.Foraging.Stats;
        double hs = 0, wa = 0, fat = 0, lf = 0; int n = 0, dry = 0, nl = 0;
        for (int b = 0; b < w.Ants.BroodItems.Length() && b < w.Motion.Food.LarvaFood.Length(); b++) if (w.Ants.BroodItems[b].stage == Brood::Larva) { lf += w.Motion.Food.LarvaFood[b]; nl++; }
        for (int i = 1; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state != AntState::Unborn) { hs += w.Foraging.Minds[i].hungerSeen; wa += w.Bio[i].water; dry += w.Bio[i].water < 0.2f; fat += w.Bio[i].fat; n++; }
        std::printf("%4.0f %5d %5d  %4d (%d/%d/%d)  %4d (%d/%d/%d)  %d/%d/%d  %d %d %d  %.1f %d %.2f  %d/%d/%d %.2f %d %.2f %.2f %d %.1f\n", (t + step) / 60.0, w.Ants.ActiveAnts(), S[ForageStat::Outside],
            S[ForageStat::Trips], S[ForageStat::StartMemory], S[ForageStat::StartTrail], S[ForageStat::StartSearch],
            S[ForageStat::Visits], S[ForageStat::ByMemory], S[ForageStat::ByTrail], S[ForageStat::BySearch],
            S[ForageStat::LayHome], S[ForageStat::NoLayHome], S[ForageStat::LayOut], S[ForageStat::Failed], S[ForageStat::UTurns], S[ForageStat::Forks],
            w.Foraging.ExitTrail, w.Ants.Stats[AntStat::Satiety], n ? hs / n : 0.0,
            S[ForageStat::VisitWater], S[ForageStat::VisitProtein], S[ForageStat::VisitPlant], w.Foraging.ProteinNeed, nl, nl ? lf / nl : 0.0, n ? wa / n : 0.0, dry, n ? fat / n : 0.0);
    }
    return 0;
}

/// Für antsim abnahme: die Messungen von "antsim forage --test" mit diesen Einstellungen (Werte landen in ForageSink).
int ForageTestWith(const std::vector<std::pair<std::string, std::string>>& sets)
{
    Sets s;
    for (auto& kv : sets) if (!Set(s, kv.first + "=" + kv.second)) return 2;
    return Test(s);
}
