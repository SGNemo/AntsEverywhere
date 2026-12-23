// antsim belastung: Dauertest gegen Abstürze. Spielt wie ein ungeduldiger Halter: gießen, füttern, Winter, anstecken,
// speichern, laden, vorspulen, Einstellungen neu einlesen, alles zufällig durcheinander, und bewegt dabei Körper und Beine wie
// im Spiel. Danach muss die Welt in sich stimmen. Am meisten findet er in einem Bau mit -fsanitize=address,undefined.
#include "antsim/AntRig.h"
#include "antsim/SaveGame.h"
#include "antsim/SimWorld.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace AntSim;

namespace
{
    struct Play { SoilSettings soil; AntSettings ants; MotionSettings motion; SimWorld w; AntRigSystem rig; ~Play() { rig.Dispose(); } };

    /// Leer = alles in Ordnung, sonst was nicht stimmt.
    std::string Trouble(SimWorld& w)
    {
        const GridInfo& g = w.Soil.Grid;
        const int n = w.Ants.Ants.Length();
        if (w.Bio.Length() != n || w.Motion.Gait.Length() != n) return "Feldlängen passen nicht";
        if (w.Soil.Cells.Length() != g.CellCount()) return "Boden passt nicht zum Raster";
        for (int i = 0; i < n; i++)
        {
            const Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn) continue;
            if (!g.InBounds(a.cell)) return "Ameise " + std::to_string(i) + " außerhalb";
            if (w.Motion.Bodies.IsCreated() && w.Motion.Bodies[i].scale > 0.0f && !std::isfinite(math::csum(w.Motion.Bodies[i].thorax))) return "Körper " + std::to_string(i) + " ohne gültige Lage";
            if (!std::isfinite(w.Bio[i].ageDays) || !std::isfinite(w.Bio[i].fat) || !std::isfinite(w.Bio[i].water)) return "Zustand von Ameise " + std::to_string(i) + " ungültig";
        }
        for (int i = 0; i < w.Ants.BroodItems.Length(); i++)
            if (w.Ants.BroodItems[i].stage != Brood::None && !g.InBounds(w.Ants.BroodItems[i].cell)) return "Brut " + std::to_string(i) + " außerhalb";
        if (!std::isfinite(w.Soil.AverageMoisture())) return "Feuchte ungültig";
        return "";
    }

    /// Ein paar Bilder wie im Spiel: Ticks, Körper, Beine.
    void Frames(Play& p, int frames, int ticksEach)
    {
        for (int f = 0; f < frames; f++)
        {
            if (ticksEach > 0) p.w.Step(ticksEach);
            p.w.Motion.ScheduleBodies(ticksEach > 1 ? 0.1f : 0.016f, &p.w.Ants, &p.w.Soil);
            p.rig.Ensure(p.w.Ants.Ants.Length());
            for (int i = 0; i < p.rig.Detail.Length(); i++) p.rig.Detail[i] = (byte)(i < 150);
            p.rig.Schedule(&p.w.Motion, &p.w.Ants, &p.w.Soil);
        }
    }
}

int StressCommand(const SoilSettings& soil, const AntSettings& ants, const MotionSettings& motion, uint seed, int rounds)
{
    Random r((seed * 0x9E3779B1u) | 1u);
    int done[8] = {};
    for (int round = 0; round < rounds; round++)
    {
        auto p = std::make_unique<Play>();
        p->soil = soil; p->ants = ants; p->motion = motion;
        p->soil.roundGlass = (round + (int)(seed & 1)) % 2 == 1; // ungerader Seed beginnt rund
        const int start[] = {0, 300, 40};
        if (round % 3 == 0) { p->ants.year.startStage = 1; p->ants.year.startSkipDays = 0.0f; }
        else p->ants.startWorkers = start[round % 3];
        p->w.Init(&p->soil, &p->ants, seed + (uint)round, &p->motion);
        for (int step = 0; step < 40; step++)
        {
            SimWorld& w = p->w;
            const int what = r.NextInt(0, 12);
            const GridInfo& g = w.Soil.Grid;
            std::string did = "laufen";
            if (what < 4)
            {
                const int act = r.NextInt(0, KeeperAction::Count);
                const float v = act == KeeperAction::Heat || act == KeeperAction::Room ? r.NextFloat(-5.0f, 45.0f) : r.NextFloat(-1.0f, 4.0f);
                w.Habitat.Keeper(act, v); did = "Eingriff " + std::to_string(act) + " mit " + std::to_string(v); done[0]++;
            }
            else if (what == 4) { w.Soil.WaterAt(r.NextInt(-5, g.size.x + 5), r.NextInt(-5, g.size.z + 5), r.NextInt(1, 40), 0.7f); did = "gießen"; done[1]++; }
            else if (what == 5) { w.Soil.DryOut(); did = "austrocknen"; done[1]++; }
            else if (what == 6 && step > 10) { done[2] += w.AttachTerrarium(); did = "anstecken"; }
            else if (what == 7)
            {
                SaveSnapshot s;
                s.Capture(w);
                const std::vector<byte> d = s.Pack();
                auto q = std::make_unique<Play>();
                const int e = SaveGame::Load(d.data(), d.size(), q->w, &q->soil, &q->ants, &q->motion);
                if (e != SaveError::None) { std::printf("FEHLER Runde %d Schritt %d: Laden gibt %d\n", round, step, e); return 3; }
                p = std::move(q); did = "laden"; done[3]++;
            }
            else if (what == 9 && w.Year.On) { if (r.NextInt(0, 2) == 0) w.Year.StartWinter(w); else w.Year.EndWinter(w); did = "Winter"; done[4]++; }
            else if (what == 10 && w.Year.On) { w.Year.FastForward(w, r.NextFloat(1.0f, 60.0f)); did = "vorspulen"; done[5]++; }
            else if (what == 11) { p->w.RefreshParams(); did = "Werte neu lesen"; done[6]++; }
            Frames(*p, 6, r.NextInt(0, 3) == 0 ? 1 : 32);
            Frames(*p, 1, 0); // angehalten
            const std::string bad = Trouble(p->w);
            if (!bad.empty()) { std::printf("FEHLER Runde %d Schritt %d nach \"%s\": %s\n", round, step, did.c_str(), bad.c_str()); return 3; }
        }
        std::printf("Runde %d (%s): Tag %.1f, %d Arbeiterinnen%s\n", round + 1, p->soil.roundGlass ? "rund" : "eckig", p->w.Clock.day, p->w.Ants.Stats[AntStat::Hatched], p->w.Soil.Grid.Connected() ? ", zwei Terrarien" : "");
        std::fflush(stdout);
    }
    std::printf("OK     %d Eingriffe, %d-mal gegossen oder getrocknet, %d-mal angesteckt, %d-mal geladen, %d-mal Winter, %d-mal vorgespult\n",
                done[0], done[1], done[2], done[3], done[4], done[5]);
    return 0;
}
