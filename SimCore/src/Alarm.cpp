// Alarm, Flucht und Fremde, Beschreibung siehe Alarm.h. Läuft auf einem Thread; ohne Auslöser kostet es fast nichts.
#include "antsim/Alarm.h"
#include "antsim/SimWorld.h"
#include "antsim/AntJobs.h"
#include <algorithm>

namespace AntSim
{
    void Alarm::Init(SimWorld& w)
    {
        int n = w.Ants.Ants.Length(), c = w.Ants.CrowdGrid.Count();
        Scent = NativeArray<float>(c);
        Acid = NativeArray<float>(c);
        Intruders = NativeArray<Intruder>(MaxIntruders);
        Harm = NativeArray<float>(n);
        Shake = NativeArray<float>(n);
        shakeWait.assign((size_t)n, 0.0f);
        shaking = 0;
        nearby.Build(w.Ants.CrowdGrid, w.Ants.Ants);
        DistSafe = AntSystem::NewDist(w.Soil.Grid.CellCount());
        Stats = NativeArray<int>(AlarmStat::Count);
        Stats[AlarmStat::SafeChamber] = -1;
        safeQueue.clear();
        adapt.assign((size_t)n, 0.0f);
        flow.assign((size_t)c, 0.0f);
        open.assign((size_t)c, 0.0f);
        for (auto& l : link) l.assign((size_t)c, 0.0f);
        lo = w.Ants.CrowdGrid.size; hi = int3(-1, -1, -1);
        scentOn = false;
        safe = -1;
        disturbLeft = evacLeft = guardNeed = shook = returnTime = 0.0f;
        camp = int3(0, -1, 0);
        returning = false;
        lamp = w.Habitat.On ? w.Habitat.LampOn() : 0.0f;
        lampMode = w.Habitat.On ? w.Habitat.LightMode : 0;
        rng = Random((w.Seed * 2654435769u + 1013904223u) | 1u);
    }

    void Alarm::Dispose()
    {
        if (!Scent.IsCreated()) return;
        Scent.Dispose(); Acid.Dispose(); Intruders.Dispose(); Harm.Dispose(); Shake.Dispose(); DistSafe.Dispose(); Stats.Dispose();
        evacLeft = 0.0f;
    }

    void Alarm::Disturb(SimWorld& w, float strength, float reach)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        strength = math::saturate(strength);
        disturbLeft = math::max(disturbLeft, s.disturbTime * strength);
        for (int i = 1; i < w.Bio.Length(); i++)
        {
            if (w.Ants.Ants[i].state == AntState::Unborn) continue;
            // In der Tiefe kommt weniger an; dort weckt sie erst der Alarmduft der anderen
            int3 c = w.Ants.Ants[i].cell;
            float cm = w.Soil.Grid.InBounds(c) ? math::max(0.0f, (float)(w.Soil.InitialHeight[w.Soil.Grid.Column(c)] - c.y)) * w.Soil.Grid.cell : 0.0f;
            float felt = strength * math::exp(-cm / math::max(0.1f, reach)) * rng.NextFloat(0.5f, 1.0f);
            if (felt > 0.05f) w.Bio[i].excite = math::saturate(math::max(w.Bio[i].excite, felt));
        }
        // wer dauernd gestört wird, kommt später wieder hoch
        if (strength >= 0.5f) evacLeft = s.disturbTime + s.evacTime * (1.0f + (w.Habitat.On ? w.Habitat.Stress : 0.0f));
    }

    int Alarm::AddIntruders(SimWorld& w, int count, int3 cell)
    {
        const GridInfo& g = w.Soil.Grid;
        int done = 0;
        for (int k = 0; k < Intruders.Length() && done < count; k++)
        {
            if (Intruders[k].state != Intruder::None) continue;
            int3 c = cell;
            if (c.x < 0) c = int3(rng.NextBool() ? 3 : g.size.x - 4, 0, rng.NextInt(3, g.size.z - 3));
            c.x = math::clamp(c.x, 1, g.size.x - 2); c.z = math::clamp(c.z, 1, g.size.z - 2);
            if (g.Round()) c = g.PullIn(c);
            if (cell.x < 0 || !w.Soil.IsAir(c)) { c.y = 0; int top = g.size.y - 1; while (top > 0 && w.Soil.IsAir(int3(c.x, top, c.z))) top--; c.y = math::min(top + 1, g.size.y - 1); }
            Intruder in;
            in.state = Intruder::Wander;
            in.body.cell = in.body.prev = c;
            in.body.stepLength = 1.0f;
            in.body.heading = float3(1.0f, 0.0f, 0.0f);
            in.body.state = AntState::Explore;
            in.body.pace = rng.NextFloat(0.9f, 1.1f);
            in.body.size = rng.NextFloat(0.9f, 1.15f);
            in.body.rng = Random(rng.NextUInt() | 1u);
            in.walk.walk = OrderWalk::Wander;
            Intruders[k] = in;
            done++;
        }
        return done;
    }

    void Alarm::RemoveIntruders() { for (int k = 0; k < Intruders.Length(); k++) Intruders[k] = Intruder(); }

    void Alarm::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        if (!s.alarmOn) return;
        double t0 = Jobs::Profile ? Jobs::NowMs() : 0.0;
        OrderWalker walk = w.Ants.Walker(tickSeconds);
        disturbLeft = math::max(0.0f, disturbLeft - tickSeconds);
        evacLeft = math::max(0.0f, evacLeft - tickSeconds);
        // Halter klopft oder öffnet den Deckel: jede neue Erschütterung ist eine Störung
        if (w.Habitat.On && w.Habitat.Vibration > shook + 0.05f) Disturb(w, w.Habitat.Vibration, s.knockDepth);
        shook = w.Habitat.On ? w.Habitat.Vibration : 0.0f;
        // plötzlich Licht im Dunkeln (Halter schaltet es ein; auch Rotlicht nehmen sie wahr, Depickère 2004). Die Dämmerung stört nicht.
        if (w.Habitat.On)
        {
            float now = w.Habitat.LightMode == HabitatLight::Red ? 0.5f : w.Habitat.LampOn();
            if (w.Habitat.LightMode != lampMode && now > lamp + 0.4f) Disturb(w, s.lightShock * (now - lamp), s.lightDepth);
            lamp = now; lampMode = w.Habitat.LightMode;
        }
        guardNeed *= math::exp(-tickSeconds / math::max(1.0f, s.guardTime));
        if (s.intrudersPerDay > 0.0f && rng.NextFloat() < s.intrudersPerDay * w.Clock.dayStep) AddIntruders(w, 1);

        MoveIntruders(w, walk, tickSeconds);
        if (w.Tick % 5 == 1)
        {
            float dt = 5.0f * tickSeconds;
            Excite(w, walk, dt);
            Shakes(w, walk, dt);
            Meetings(w, walk, dt);
        }
        if (w.Tick % 10 == 2 && scentOn) Diffuse(w, 10.0f * tickSeconds);
        if (w.Tick % 20 == 13)
        {
            nearby.Build(w.Ants.CrowdGrid, w.Ants.Ants);
            Orders(w, walk, 20.0f * tickSeconds);
            for (int i = 1; i < Harm.Length(); i++) if (Harm[i] > 0.0f) Harm[i] = math::max(0.0f, Harm[i] - w.Clock.dayStep * 20.0f);
        }
        Pace(w);
        if (Jobs::Profile) Jobs::AddTime("Alarm", Jobs::NowMs() - t0);
    }

    // ------------------------------------------------------------------------------------------------ Duftwolken

    /// Anteil Luft je 4-mm-Zelle und offene Verbindung zu den drei Nachbarn in +x, +y, +z (nur im Duft-Bereich).
    void Alarm::MeasureAir(SimWorld& w)
    {
        const CrowdGrid& cg = w.Ants.CrowdGrid;
        const GridInfo& g = w.Soil.Grid;
        const int C = CrowdGrid::Cell;
        int3 a = math::max(lo - 6, int3(0, 0, 0)), b = math::min(hi + 6, cg.size - 1);
        for (int z = a.z; z <= b.z; z++)
        for (int y = a.y; y <= b.y; y++)
        for (int x = a.x; x <= b.x; x++)
        {
            int air = 0, f[3] = {0, 0, 0};
            for (int dz = 0; dz < C; dz++)
            for (int dy = 0; dy < C; dy++)
            for (int dx = 0; dx < C; dx++)
            {
                int3 q(x * C + dx, y * C + dy, z * C + dz);
                if (!g.InBounds(q) || w.Soil.Cells[g.Index(q)] != CellType::Air) continue;
                air++;
                if (dx == C - 1 && w.Soil.IsAir(q + int3(1, 0, 0))) f[0]++;
                if (dy == C - 1 && w.Soil.IsAir(q + int3(0, 1, 0))) f[1]++;
                if (dz == C - 1 && w.Soil.IsAir(q + int3(0, 0, 1))) f[2]++;
            }
            int k = x + cg.size.x * (y + cg.size.y * z);
            open[k] = (float)air / (float)(C * C * C);
            for (int d = 0; d < 3; d++) link[d][k] = (float)f[d] / (float)(C * C);
        }
    }

    void Alarm::Diffuse(SimWorld& w, float dt)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        const CrowdGrid& cg = w.Ants.CrowdGrid;
        if (w.Tick % 100 == 2) MeasureAir(w);
        float h = w.Soil.Grid.cell * CrowdGrid::Cell;
        float rate = math::min(0.15f, s.scentSpread * dt / (h * h));
        float keep = math::exp(-dt / math::max(1.0f, s.scentLife));
        int3 a = math::max(lo - 1, int3(0, 0, 0)), b = math::min(hi + 1, cg.size - 1);
        const int stride[3] = {1, cg.size.x, cg.size.x * cg.size.y};
        int3 nlo = cg.size, nhi = int3(-1, -1, -1);
        for (int which = 0; which < 2; which++)
        {
            NativeArray<float>& f = which == 0 ? Scent : Acid;
            for (int z = a.z; z <= b.z; z++)
            for (int y = a.y; y <= b.y; y++)
            for (int x = a.x; x <= b.x; x++) flow[x + cg.size.x * (y + cg.size.y * z)] = 0.0f;
            for (int z = a.z; z <= b.z; z++)
            for (int y = a.y; y <= b.y; y++)
            for (int x = a.x; x <= b.x; x++)
            {
                int k = x + cg.size.x * (y + cg.size.y * z);
                if (open[k] <= 0.0f) continue;
                for (int d = 0; d < 3; d++)
                {
                    int at = d == 0 ? x : d == 1 ? y : z, end = d == 0 ? b.x : d == 1 ? b.y : b.z;
                    if (at >= end) continue;
                    int n = k + stride[d];
                    // flow = Menge (Konzentration × Luftanteil); enge Zellen begrenzen den Austausch (stabil)
                    float gate = math::min(link[d][k], math::min(open[k], open[n]));
                    if (gate <= 0.0f) continue;
                    float q = rate * gate * (f[k] - f[n]);
                    flow[k] -= q; flow[n] += q;
                }
                if (y == cg.size.y - 1) flow[k] -= rate * link[1][k] * f[k]; // oben offen
            }
            for (int z = a.z; z <= b.z; z++)
            for (int y = a.y; y <= b.y; y++)
            for (int x = a.x; x <= b.x; x++)
            {
                int k = x + cg.size.x * (y + cg.size.y * z);
                float v = open[k] > 0.0f ? math::max(0.0f, f[k] + flow[k] / open[k]) * keep : 0.0f;
                if (v < 1e-5f) v = 0.0f;
                f[k] = v;
                if (v > 0.0f) { nlo = math::min(nlo, int3(x, y, z)); nhi = math::max(nhi, int3(x, y, z)); }
            }
        }
        lo = nlo; hi = nhi;
        scentOn = hi.x >= 0;
    }

    void Alarm::Emit(NativeArray<float>& field, SimWorld& w, int3 cell, float amount)
    {
        const CrowdGrid& cg = w.Ants.CrowdGrid;
        int3 q = cell / CrowdGrid::Cell;
        int k = cg.Index(cell);
        bool first = !scentOn || q.x < lo.x - 5 || q.y < lo.y - 5 || q.z < lo.z - 5 || q.x > hi.x + 5 || q.y > hi.y + 5 || q.z > hi.z + 5;
        lo = scentOn ? math::min(lo, q) : q;
        hi = scentOn ? math::max(hi, q) : q;
        scentOn = true;
        if (first) MeasureAir(w);
        field[k] += amount / math::max(open[k], 1.0f / 16.0f);
    }

    // ------------------------------------------------------------------------------------------------ Erregung

    void Alarm::Excite(SimWorld& w, const OrderWalker& walk, float dt)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        NativeArray<Ant> ants = w.Ants.Ants;
        bool intruders = false;
        for (int k = 0; k < Intruders.Length(); k++) if (Intruders[k].state != Intruder::None) intruders = true;
        float fade = math::exp(-dt / math::max(0.1f, s.exciteFade));
        int excited = 0, emitting = 0;
        for (int i = 0; i < ants.Length(); i++)
        {
            if (ants[i].state == AntState::Unborn) continue;
            float& e = w.Bio[i].excite;
            if (!scentOn && e <= 0.0f && adapt[i] <= 0.0f) continue;
            int3 c = ants[i].cell;
            float smell = scentOn ? Scent[w.Ants.CrowdGrid.Index(c)] : 0.0f;
            float sense = smell / (smell + s.scentHalf + 3.0f * adapt[i]);
            adapt[i] += (smell - adapt[i]) * math::saturate(dt / math::max(0.1f, s.adaptTime));
            if (adapt[i] < 1e-4f) adapt[i] = 0.0f;
            if (sense > e) e += (sense - e) * math::saturate(dt / math::max(0.1f, s.exciteRise));
            else e *= fade;
            if (e < 0.01f) e = 0.0f;
            if (i == 0 || e < s.exciteAct) continue;
            excited++;
            // Duft gibt sie nur ab, solange der Auslöser da ist
            bool trigger = disturbLeft > 0.0f;
            for (int k = 0; intruders && !trigger && k < Intruders.Length(); k++)
                trigger = Intruders[k].state != Intruder::None && math::cmax(math::abs(Intruders[k].body.cell - c)) <= 4;
            byte kind = w.Ants.Orders[i].kind;
            if (!trigger || kind == OrderKind::Inspect) continue;
            emitting++;
            if (rng.NextFloat() < s.shakeRate * dt) StartShake(w, i);
            Emit(Scent, w, c, s.emit * e * (1.0f - sense) * dt); // wo es schon stark riecht, legt sie kaum nach
        }
        Stats[AlarmStat::Excited] = excited;
        Stats[AlarmStat::Emitting] = emitting;
    }

    void Alarm::StartShake(SimWorld& w, int i, bool passed)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        if (!s.alarmOn || i <= 0 || i >= Shake.Length() || Shake[i] > 0.0f || shakeWait[(size_t)i] > 0.0f || w.Ants.Ants[i].state == AntState::Unborn) return;
        if (w.Year.On && w.Year.Torpid[i] > 0.0f) return;
        Shake[i] = s.shakeTime;
        shakeWait[(size_t)i] = s.shakeTime + s.shakeRest;
        shaking++;
        Stats[AlarmStat::Shakes]++;
        if (passed) Stats[AlarmStat::ShakesPassed]++;
        AntGait& g = w.Motion.Gait[i];
        if (g.mode == GaitMode::Walk) { g.mode = GaitMode::Stop; g.timer = s.shakeTime; g.ramp = 0.0f; } // sie bleibt dabei stehen
    }

    /// Zitternde warnen, wen sie berühren: etwas Erregung, Schlafende wachen auf, manche zittern mit.
    void Alarm::Shakes(SimWorld& w, const OrderWalker& walk, float dt)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        for (float& t : shakeWait) if (t > 0.0f) t = math::max(0.0f, t - dt);
        if (shaking == 0) return;
        NativeArray<Ant> ants = w.Ants.Ants;
        std::vector<int> next;
        shaking = 0;
        for (int i = 1; i < Shake.Length(); i++)
        {
            if (Shake[i] <= 0.0f) continue;
            Shake[i] = ants[i].state == AntState::Unborn ? 0.0f : math::max(0.0f, Shake[i] - dt);
            if (Shake[i] > 0.0f) { shaking++; continue; }
            // am Ende des Zitterns, einmal je Zittern
            nearby.Near(ants[i].cell, [&](int j) {
                if (j == i || j == 0 || ants[j].state == AntState::Unborn || !walk.Reach(ants[i].cell, ants[j].cell, 2)) return;
                w.Bio[j].excite = math::max(w.Bio[j].excite, s.shakeExcite);
                if (w.Ants.TaskState.IsCreated() && w.Ants.TaskState[j].asleep != 0) { w.Ants.TaskState[j].asleep = 0; w.Ants.TaskState[j].since = 0.0f; }
                if (rng.NextFloat() < s.shakePass) next.push_back(j);
            });
        }
        for (int j : next) StartShake(w, j, true);
    }

    /// Mut 0..1: Tiere in der Gruppe und in großen Kolonien greifen eher an, ältere eher als junge.
    /// Die Koloniegröße steht hier für das, was eine Ameise über lange Zeit an Begegnungen erlebt.
    float Alarm::Boldness(SimWorld& w, int i, int friends)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        float size = (float)w.Ants.ActiveAnts();
        float colony = size / (size + math::max(1.0f, s.boldColony));
        float group = 0.4f + 0.6f * (float)friends / ((float)friends + 2.0f);
        float age = math::lerp(0.4f, 1.0f, math::saturate(w.Bio[i].ageDays / 80.0f));
        // Undecan macht angriffslustig, der Königinnenduft dämpft Angriffe; an der Blattlauspflanze verteidigen sie ihre Läuse
        float mood = 1.0f + s.scentBold * w.Bio[i].excite;
        int3 c = w.Ants.Ants[i].cell;
        if (w.Year.Clock.queenDead == 0 && math::length(float3(c - w.Ants.Ants[0].cell)) < 20.0f) mood *= s.queenCalm;
        if (w.Habitat.On && math::length((w.Habitat.Item(HabitatItem::Plant).pos - float3(c)).xz()) < 15.0f) mood *= s.aphidGuard;
        return math::saturate(colony * group * age * mood);
    }

    // ------------------------------------------------------------------------------------------------ Fremde

    void Alarm::MoveIntruders(SimWorld& w, const OrderWalker& walk, float dt)
    {
        int n = 0;
        for (int k = 0; k < Intruders.Length(); k++)
        {
            Intruder& in = Intruders[k];
            if (in.state == Intruder::None) continue;
            n++;
            in.time += dt;
            in.walk.walk = in.state == Intruder::Fight ? OrderWalk::Stay : OrderWalk::Wander;
            if (in.state == Intruder::Flee)
            {
                in.walk.target = w.Ants.NestEntrance;
                if (!walk.AtSurface(in.body.cell)) { in.walk.walk = OrderWalk::Field; in.walk.field = OrderField::Out; }
                else in.walk.walk = OrderWalk::Away;
            }
            // Boden weggerutscht oder verschüttet
            int3& c = in.body.cell;
            while (c.y < walk.grid.size.y - 1 && !w.Soil.IsAir(c)) c.y++;
            walk.Step(in.body, in.walk, in.state == Intruder::Flee ? 1.6f : 0.8f);
        }
        Stats[AlarmStat::Intruders] = n;
    }

    void Alarm::Meetings(SimWorld& w, const OrderWalker& walk, float dt)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        NativeArray<Ant> ants = w.Ants.Ants;
        NativeArray<AntOrder> orders = w.Ants.Orders;
        for (int k = 0; k < Intruders.Length(); k++)
        {
            Intruder& in = Intruders[k];
            if (in.state == Intruder::None) continue;
            int3 c = in.body.cell;
            in.attackers = 0;
            int friends = 0;
            for (int i = 1; i < ants.Length(); i++)
                if (ants[i].state != AntState::Unborn && math::cmax(math::abs(ants[i].cell - c)) <= 10) friends++;
            for (int i = 1; i < ants.Length(); i++)
            {
                Ant& a = ants[i];
                if (a.state == AntState::Unborn) continue;
                int dist = math::cmax(math::abs(a.cell - c));
                AntOrder& o = orders[i];
                bool mine = o.item == k && (o.kind == OrderKind::Inspect || o.kind == OrderKind::Threat || o.kind == OrderKind::Fight);
                if (mine && (dist > 10 || o.time > 60.0f + (o.kind == OrderKind::Fight ? 240.0f : 0.0f) || !walk.Reach(a.cell, c, 10))) { o = AntOrder(); continue; } // entwischt
                if (dist > 2) { if (mine) { o.walk = OrderWalk::Point; o.target = c; } continue; }
                if (mine) o.walk = OrderWalk::Stay;
                if (!mine)
                {
                    // Kontakt mit den Fühlern: betasten. Wer trägt, flieht oder schon kämpft, nicht.
                    if (o.kind == OrderKind::Flee || (o.kind >= OrderKind::Inspect && o.kind != OrderKind::Guard && o.kind != OrderKind::Tend) || a.state == AntState::Carry || a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry) continue;
                    if (o.kind == OrderKind::WasteCarry || !walk.Reach(a.cell, c, 2) || rng.NextFloat() > 0.8f * dt) continue;
                    o = AntOrder();
                    o.kind = OrderKind::Inspect; o.walk = OrderWalk::Stay; o.item = k; o.target = c;
                    Stats[AlarmStat::Inspected]++;
                    if (in.walk.wait <= 0.0f && rng.NextFloat() < 0.6f) in.walk.wait = rng.NextFloat(1.0f, 4.0f); // auch sie hält beim Betasten an
                    continue;
                }
                if (o.kind == OrderKind::Inspect && o.time >= 1.5f)
                {
                    if (rng.NextFloat() >= s.recognize) { o = AntOrder(); continue; } // hält sie für eine Nestgenossin
                    Stats[AlarmStat::Recognized]++;
                    w.Bio[i].excite = math::max(w.Bio[i].excite, 0.7f);
                    o.kind = OrderKind::Threat; o.time = 0.0f;
                    if (math::length(float2((c - w.Ants.NestEntrance).xz())) < 30.0f) guardNeed = 1.0f;
                }
                else if (o.kind == OrderKind::Threat && o.time >= 3.0f)
                {
                    if (rng.NextFloat() < Boldness(w, i, friends - 1)) { o.kind = OrderKind::Fight; o.time = 0.0f; Stats[AlarmStat::Attacks]++; }
                    else
                    {
                        o = AntOrder(); o.kind = OrderKind::Flee; o.walk = OrderWalk::Field; o.field = OrderField::Rest; o.target = w.Ants.Doors().Near(w.Soil.Grid, a.cell);
                        Stats[AlarmStat::Retreats]++;
                        // auch die Fremde weicht vor dem Drohen meist aus
                        if (in.state == Intruder::Wander && rng.NextFloat() < 0.5f) in.state = Intruder::Flee;
                    }
                }
                else if (o.kind == OrderKind::Fight)
                {
                    in.attackers++;
                    in.harm += s.biteIntruder * dt * (a.size > 0.0f ? a.size : 1.0f);
                    Emit(Acid, w, c, s.acidEmit * dt * 0.25f);
                }
            }
            if (in.attackers > 0)
            {
                // eine Angreiferin wird zurückgebissen
                in.state = in.attackers >= 2 || in.state == Intruder::Fight ? Intruder::Fight : Intruder::Flee;
                int pick = rng.NextInt(in.attackers);
                for (int i = 1; i < ants.Length(); i++)
                {
                    if (orders[i].kind != OrderKind::Fight || orders[i].item != k || pick-- != 0) continue;
                    Harm[i] += s.biteBack * dt * in.body.size;
                    if (Harm[i] >= 1.0f && Hygiene::KillAnt(w, i)) { Harm[i] = 0.0f; Stats[AlarmStat::WorkersKilled]++; }
                    break;
                }
            }
            else if (in.state == Intruder::Fight) in.state = Intruder::Flee;
            if (in.harm < 1.0f) continue;
            // Tote Fremde liegt wie jede Leiche da und kommt auf den Abfallhaufen
            for (int q = 0; q < w.Ants.Corpses.Length(); q++)
            {
                if (w.Ants.Corpses[q].state != Corpse::None) continue;
                Corpse co{};
                co.cell = c; co.state = Corpse::Lying; co.size = in.body.size;
                w.Ants.Corpses[q] = co;
                break;
            }
            in = Intruder();
            Stats[AlarmStat::IntrudersKilled]++;
            for (int i = 1; i < ants.Length(); i++)
                if (orders[i].item == k && orders[i].kind >= OrderKind::Inspect && orders[i].kind <= OrderKind::Fight) orders[i] = AntOrder();
        }
    }

    // ------------------------------------------------------------------------------------------------ Aufträge

    void Alarm::Orders(SimWorld& w, const OrderWalker& walk, float sec)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        NativeArray<Ant> ants = w.Ants.Ants;
        NativeArray<AntOrder> orders = w.Ants.Orders;
        const GridInfo& g = walk.grid;
        int guards = 0;
        int wanted = guardNeed > 0.1f ? 1 + (int)math::min(5.0f, (float)w.Ants.ActiveAnts() / 100.0f) : 0;
        // Auch im Frieden stehen ein paar alte Tiere am Eingang größerer Nester, kleinen fehlte sonst jede Sammlerin
        if (s.guardColony > 0 && w.Ants.ActiveAnts() >= s.guardColony) wanted = math::max(wanted, 1 + math::min(1, w.Ants.ActiveAnts() / math::max(1, 4 * s.guardColony)));
        for (int i = 1; i < ants.Length(); i++) if (orders[i].kind == OrderKind::Guard) guards++;

        for (int i = 1; i < ants.Length(); i++)
        {
            Ant& a = ants[i];
            AntOrder& o = orders[i];
            if (a.state == AntState::Unborn) { o = AntOrder(); continue; }
            if (o.kind == OrderKind::Dying) continue; // Sterbende reagieren nicht mehr
            float e = w.Bio[i].excite;
            bool outside = walk.AtSurface(a.cell);
            bool free = a.state == AntState::Rest || a.state == AntState::Explore || a.state == AntState::Forage;
            if (o.kind == OrderKind::Inspect || o.kind == OrderKind::Threat || o.kind == OrderKind::Fight)
            {
                if (o.item < 0 || o.item >= Intruders.Length() || Intruders[o.item].state == Intruder::None) o = AntOrder();
                continue;
            }
            if (o.kind == OrderKind::Beetle) continue; // siehe Habitat::MeetBeetle
            if (o.kind == OrderKind::EvacCarry || o.kind == OrderKind::EvacReturn) continue; // siehe Evacuate
            if (o.kind == OrderKind::Alarmed || o.kind == OrderKind::Flee)
            {
                bool deep = o.kind == OrderKind::Flee && !outside && w.Ants.DistRest[g.Index(a.cell)] == 0;
                if (e < 0.5f * s.exciteAct || (deep && o.time > 20.0f)) { o = AntOrder(); continue; }
                // Säure vertreibt auch Mutige; ohne Duftgefälle läuft sie umher
                if (o.kind == OrderKind::Alarmed)
                {
                    int ck = w.Ants.CrowdGrid.Index(a.cell);
                    bool acid = scentOn && Acid[ck] > 5.0f * s.scentHalf && Acid[ck] > Scent[ck];
                    o.walk = acid ? OrderWalk::ScentDown : scentOn && Scent[ck] > 0.0f ? OrderWalk::ScentUp : OrderWalk::Wander;
                }
                continue;
            }
            if (e >= s.exciteAct && free && o.kind != OrderKind::Guard)
            {
                // Aufgabe abbrechen (getragener Abfall bleibt liegen: Hygiene merkt es am Auftrag)
                int friends = 0;
                nearby.Near(a.cell, [&](int j) { if (j != i) friends++; });
                bool bold = rng.NextFloat() < Boldness(w, i, friends);
                o = AntOrder();
                if (bold) { o.kind = OrderKind::Alarmed; o.walk = OrderWalk::ScentUp; }
                else if (rng.NextFloat() < 0.5f && scentOn) { o.kind = OrderKind::Flee; o.walk = OrderWalk::ScentDown; } // rennt auseinander
                else { o.kind = OrderKind::Flee; o.walk = OrderWalk::Field; o.field = OrderField::Rest; o.target = w.Ants.Doors().Near(w.Soil.Grid, a.cell); }
                continue;
            }
            // Wache am Eingang: alte Tiere in der Nähe, solange es dort nach Fremden riecht
            if (o.kind == OrderKind::Guard)
            {
                if (wanted == 0 || !free || (guardNeed <= 0.1f && rng.NextFloat() < sec / math::max(60.0f, 2.0f * s.guardTime))) { o = AntOrder(); guards--; continue; }
                float dist = math::length(float2((a.cell - w.Ants.NestEntrance).xz()));
                if (!outside) { o.walk = OrderWalk::Field; o.field = OrderField::Out; }
                else if (dist > s.guardFar) { o.walk = OrderWalk::Point; o.target = w.Ants.NestEntrance; }
                // sie steht neben dem Loch, nicht darin: der Rand gehört denen, die hinein- und hinauswollen
                else if (dist < s.guardNear) { o.walk = OrderWalk::Away; o.target = w.Ants.NestEntrance; o.wait = 0.0f; }
                else if (o.wait <= 0.0f) { o.walk = OrderWalk::Wander; if (rng.NextFloat() < 0.3f) o.wait = guardNeed > 0.1f ? rng.NextFloat(3.0f, 12.0f) : rng.NextFloat(20.0f, 90.0f); }
            }
            else if (guards < wanted && free && o.kind == OrderKind::None && a.age >= w.Ants.p.nurseAge && w.Bio[i].ageDays > 40.0f &&
                     (outside ? math::length(float2((a.cell - w.Ants.NestEntrance).xz())) < 25.0f
                              : w.Ants.DistOut[g.Index(a.cell)] < 40) && rng.NextFloat() < 0.2f * sec)
            {
                o = AntOrder();
                o.kind = OrderKind::Guard; o.walk = OrderWalk::Field; o.field = OrderField::Out; o.target = w.Ants.NestEntrance;
                guards++;
            }
        }
        Stats[AlarmStat::Guards] = guards;
        Evacuate(w, walk);
    }

    /// Tiefste begehbare Kammer mit Platz (Mitte ausgegraben).
    int Alarm::SafeChamber(SimWorld& w)
    {
        int best = -1;
        float low = 1e9f;
        for (int k = 0; k < w.Ants.Chambers.Length(); k++)
        {
            float4 ch = w.Ants.Chambers[k];
            if (ch.w <= 0.0f || w.Ants.ChamberInfo[k].y < 120.0f) continue;
            int3 c = int3(ch.xyz());
            if (!w.Soil.IsAir(c) || w.Ants.DistBrood[w.Soil.Grid.Index(c)] == OrderPath::Far) continue;
            // nur wenn sich der Umzug lohnt: 10 mm tiefer als die Brutkammer
            float y = k == 0 ? ch.y - 10.0f : ch.y;
            if (y < low) { low = y; best = k; }
        }
        return best;
    }

    /// Platz draußen für ein Nest, das geräumt wird: ebener Boden 5 cm vom Eingang, abseits von Schalen und Abfall.
    bool Alarm::FindCamp(SimWorld& w, const OrderWalker& walk)
    {
        const GridInfo& g = walk.grid;
        for (int n = 0; n < 40; n++)
        {
            float a = rng.NextFloat(0.0f, 6.2832f), r = rng.NextFloat(30.0f, 60.0f);
            int3 c = w.Ants.NestEntrance + int3((int)(r * math::cos(a)), 0, (int)(r * math::sin(a)));
            if (g.WallDist(c.x, c.z) < 6 || g.Zone((float)c.x) != g.Zone((float)w.Ants.NestEntrance.x)) continue;
            c.y = g.size.y - 1;
            while (c.y > 1 && walk.Air(c + int3(0, -1, 0))) c.y--;
            bool floor;
            if (!walk.Air(c) || !walk.AtSurface(c) || !walk.Standable(c, floor) || !floor || Habitat::Blocked(walk.liquid, g.Column(c), c.y)) continue;
            if (w.Habitat.On && math::length((w.Habitat.Item(HabitatItem::Midden).pos - float3(c)).xz()) < 25.0f) continue;
            camp = c;
            return true;
        }
        return false;
    }

    // Drei Fälle: Brut und Königin in die tiefe Kammer (safe), kleine Kolonie räumt bei Dauerstörung ohne tiefe Kammer
    // das Nest (camp, Lasius alienus) und holt danach alles zurück (returning).
    void Alarm::Evacuate(SimWorld& w, const OrderWalker& walk)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        NativeArray<Ant> ants = w.Ants.Ants;
        NativeArray<AntOrder> orders = w.Ants.Orders;
        NativeArray<Brood> brood = w.Ants.BroodItems;
        const GridInfo& g = walk.grid;
        bool on = evacLeft > 0.0f;
        if (on) returning = false;
        if (on && ((safe < 0 && camp.y < 0) || w.Tick % 100 == 13))
        {
            if (camp.y < 0 && (safe < 0 || w.Ants.Chambers[safe].w <= 0.0f)) safe = SafeChamber(w);
            if (safe <= 0 && camp.y < 0 && w.Habitat.On && w.Habitat.Stress >= s.leaveStress && (float)w.Ants.ActiveAnts() < s.boldColony && FindCamp(w, walk))
            {
                Stats[AlarmStat::NestsLeft]++;
                safe = -1; // Kammer 0 ist die Brutkammer selbst: tiefer geht es nicht
            }
            std::vector<int> src;
            int3 a, b;
            if (safe >= 0) ChamberUtil::Bounds(g, w.Ants.Chambers[safe], w.Ants.ChamberShape[safe], a, b);
            else if (camp.y >= 0) { a = math::max(camp - 5, int3(0, 0, 0)); b = math::min(camp + 5, g.size - 1); }
            if (safe >= 0 || camp.y >= 0)
                for (int z = a.z; z <= b.z; z++)
                for (int y = a.y; y <= b.y; y++)
                for (int x = a.x; x <= b.x; x++)
                {
                    int3 q(x, y, z);
                    if (walk.Air(q) && (safe >= 0 ? ChamberUtil::Inside(q, w.Ants.Chambers[safe], w.Ants.ChamberShape[safe])
                                                  : walk.AtSurface(q) && !walk.Air(q + int3(0, -1, 0)))) src.push_back(g.Index(x, y, z));
                }
            if (safe == 0 && src.size() > 20)
            {
                // Keine tiefere Kammer: wenigstens in den hintersten, dunkelsten Teil der Brutkammer (weit vom Ausgang)
                std::vector<int> far;
                for (int q : src) if (w.Ants.DistOut[q] != OrderPath::Far) far.push_back(w.Ants.DistOut[q]);
                if (!far.empty())
                {
                    size_t m = far.size() * 6 / 10;
                    std::nth_element(far.begin(), far.begin() + m, far.end());
                    int least = far[m];
                    src.erase(std::remove_if(src.begin(), src.end(), [&](int q) { return w.Ants.DistOut[q] == OrderPath::Far || w.Ants.DistOut[q] < least; }), src.end());
                }
            }
            OrderPath::Build(walk, src, DistSafe, safeQueue, camp.y >= 0);
        }
        Stats[AlarmStat::Evacuating] = on || returning ? 1 : 0;
        Stats[AlarmStat::SafeChamber] = on ? safe : -1;
        if (!on && safe < 0 && camp.y < 0) return;
        if (!on && safe >= 0) safe = -1;
        if (!on && camp.y >= 0 && !returning) { returning = true; returnTime = 0.0f; }
        int outside = 0, helpers = 0;
        if (returning)
        {
            returnTime += 20.0f * (float)SimWorld::TickSeconds;
            for (int b = 0; b < brood.Length(); b++)
                if (brood[b].stage != Brood::None && (brood[b].carrier != 0 || walk.AtSurface(brood[b].cell))) outside++;
            for (int i = 1; i < ants.Length(); i++) if (orders[i].kind == OrderKind::EvacReturn) helpers++;
        }
        bool out = camp.y >= 0;
        if (out && on && disturbLeft <= 0.0f)
        {
            // Alles draußen: nur noch kurz warten, das Lager ist trocken und offen
            bool done = true;
            for (int b = 0; b < brood.Length(); b++)
                if (brood[b].stage != Brood::None && (brood[b].carrier != 0 || !walk.AtSurface(brood[b].cell))) done = false;
            if (done) evacLeft = math::min(evacLeft, s.campTime);
        }
        int3 goal = returning ? w.Ants.NestEntrance : camp;
        auto arrived = [&](int3 c) { return returning ? w.Ants.DistBrood[g.Index(c)] == 0 && !walk.AtSurface(c) : DistSafe[g.Index(c)] == 0; };

        // Königin
        AntOrder& qo = orders[0];
        ushort dq = DistSafe[g.Index(ants[0].cell)];
        bool queenGo = returning ? !arrived(ants[0].cell) : on && dq != 0 && dq != OrderPath::Far;
        if (queenGo)
        {
            if (qo.kind != OrderKind::EvacQueen) { qo = AntOrder(); qo.kind = OrderKind::EvacQueen; qo.wait = 5.0f; }
            qo.walk = OrderWalk::Field; qo.field = returning ? OrderField::BroodRoom : OrderField::Safe; qo.target = goal;
        }
        else if (on && qo.kind == OrderKind::EvacQueen) qo.walk = OrderWalk::Stay; // bleibt, bis es ruhig ist
        else qo = AntOrder();
        if (returning && ((outside == 0 && !queenGo) || returnTime > 3600.0f)) { returning = false; camp.y = -1; }

        for (int i = 1; i < ants.Length(); i++)
        {
            Ant& a = ants[i];
            AntOrder& o = orders[i];
            bool evac = o.kind == OrderKind::EvacCarry || o.kind == OrderKind::EvacReturn;
            if (a.state == AntState::Unborn) continue;
            if (o.kind == OrderKind::EvacCarry)
            {
                bool holds = a.state == AntState::BroodCarry && a.broodItem == o.item && o.item >= 0 && o.item < brood.Length() && brood[o.item].stage != Brood::None;
                if (!holds) { o = AntOrder(); continue; }
                bool active = on || returning;
                if (active) { o.field = returning ? OrderField::BroodRoom : OrderField::Safe; o.target = goal; }
                bool there = arrived(a.cell) && !walk.Air(a.cell + int3(0, -1, 0)) && rng.NextFloat() < 0.5f;
                if (!there && active && o.time < (out ? 900.0f : 300.0f)) continue;
                if (!there && walk.Air(a.cell + int3(0, -1, 0))) continue;
                brood[o.item].cell = a.cell;
                brood[o.item].carrier = 0;
                if (there && !returning) Stats[AlarmStat::BroodEvacuated]++;
                if (there && returning) Stats[AlarmStat::BroodReturned]++;
                a.state = AntState::Rest; a.broodItem = -1; a.carryTime = 0.0f;
                o = AntOrder();
                if (active) { o.kind = OrderKind::EvacReturn; o.walk = OrderWalk::Field; o.field = returning ? OrderField::Out : OrderField::BroodRoom; o.target = returning ? camp : w.Ants.NestEntrance; }
                continue;
            }
            if (!on && !returning) { if (evac) o = AntOrder(); continue; }
            bool surface = walk.AtSurface(a.cell);
            // Durst geht vor: wer trocken wird, holt sich Wasser, statt weiter zu warten oder Brut zu suchen
            if (out && w.Bio[i].water < 0.4f && w.Bio[i].excite < s.exciteAct)
            {
                if (o.kind == OrderKind::Flee || o.kind == OrderKind::Alarmed || o.kind == OrderKind::EvacReturn) o = AntOrder();
                continue;
            }
            if (out && !returning && o.kind == OrderKind::Flee)
            {
                // das ganze Nest läuft hinaus und wartet dort
                o.walk = DistSafe[g.Index(a.cell)] == 0 ? OrderWalk::Wander : OrderWalk::Field; o.field = OrderField::Safe; o.target = camp;
            }
            bool ready = a.state == AntState::Rest || (returning && (a.state == AntState::Explore || (a.state == AntState::Forage && surface)));
            if (!ready || (surface && !out)) { if (o.kind == OrderKind::EvacReturn) o = AntOrder(); continue; }
            if (o.kind != OrderKind::None && o.kind != OrderKind::EvacReturn && o.kind != OrderKind::Alarmed && o.kind != OrderKind::Flee) continue;
            if (!returning && DistSafe[g.Index(a.cell)] == OrderPath::Far) continue;
            // nächstes Stück Brut, das noch am falschen Ort liegt und das sie riechen kann
            int best = -1, bestD = 7;
            for (int b = 0; b < brood.Length(); b++)
            {
                if (brood[b].stage == Brood::None || brood[b].carrier != 0) continue;
                int d = math::cmax(math::abs(brood[b].cell - a.cell));
                if (d >= bestD) continue;
                ushort db = DistSafe[g.Index(brood[b].cell)];
                if (returning ? !walk.AtSurface(brood[b].cell) : db == 0 || db == OrderPath::Far) continue;
                if (!walk.Reach(a.cell, brood[b].cell, 6)) continue;
                best = b; bestD = d;
            }
            if (best >= 0)
            {
                if (bestD <= 2)
                {
                    Brood& br = brood[best];
                    br.carrier = i; br.cell = a.cell;
                    a.state = AntState::BroodCarry; a.broodItem = best; a.carryTime = 0.0f;
                    o = AntOrder();
                    o.kind = OrderKind::EvacCarry; o.walk = OrderWalk::Field; o.field = returning ? OrderField::BroodRoom : OrderField::Safe; o.target = goal; o.item = best; o.wait = 0.5f;
                }
                else { o = AntOrder(); o.kind = OrderKind::EvacReturn; o.walk = OrderWalk::Point; o.target = brood[best].cell; }
                continue;
            }
            if (returning && o.kind == OrderKind::None && outside > 0 && helpers < outside + 2 && rng.NextFloat() < 0.2f)
            {
                o.kind = OrderKind::EvacReturn; o.walk = OrderWalk::Field; o.field = OrderField::Out; o.target = camp;
                helpers++;
            }
            // nichts mehr da: aufhören, wenn sie zu lange sucht
            if (o.kind == OrderKind::EvacReturn)
            {
                if (o.walk == OrderWalk::Point) { o.walk = OrderWalk::Field; o.field = returning ? OrderField::Out : OrderField::BroodRoom; o.target = returning ? camp : w.Ants.NestEntrance; }
                if (o.time > (out ? 400.0f : 120.0f)) o = AntOrder();
            }
        }
    }

    /// Tempo: Erregte laufen schneller und stehen kaum; Füttern und Putzen brechen sie ab. Auch wer einen Auftrag hat, trödelt nicht.
    void Alarm::Pace(SimWorld& w)
    {
        const AlarmSettings& s = w.Ants.Settings->alarm;
        NativeArray<AntFood> food = w.Motion.Food.Food;
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            float e = w.Bio[i].excite;
            const AntOrder& o = w.Ants.Orders[i];
            if ((e <= 0.05f && o.walk == OrderWalk::None) || w.Ants.Ants[i].state == AntState::Unborn) continue;
            AntGait& g = w.Motion.Gait[i];
            bool busy = food.IsCreated() && food[i].role != FoodRole::None;
            if (busy && e > s.exciteAct) food[i].timer = 0.0f;
            bool going = o.walk != OrderWalk::None && o.walk != OrderWalk::Stay && o.wait <= 0.0f;
            if (!busy && (going || e > s.exciteAct) && g.mode != GaitMode::Walk)
                g.timer = math::min(g.timer, e > s.exciteAct ? 0.05f : 0.5f); // Pause kurz halten
            if (e > 0.05f && w.Motion.Speed[i] > 0.0f)
            {
                // Zieltempo in Körperlängen (4 mm) je s, umgerechnet in den Tempo-Faktor
                const Ant& a = w.Ants.Ants[i];
                float unit = math::max(1e-3f, w.Ants.p.antSpeed * a.pace); // cm/s bei Faktor 1
                float body = 0.4f * (a.size > 0.0f ? a.size : 1.0f);
                float aim = body * math::lerp(s.alarmPaceMin, s.alarmPaceMax, e) / unit;
                bool outside = AntUtil::AtSurface(w.Soil.Grid, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell);
                float v = w.Motion.Speed[i];
                v = outside ? math::min(math::max(v, body * s.alarmPaceOut / unit), v * (1.0f + e)) : aim;
                w.Motion.Speed[i] = math::lerp(w.Motion.Speed[i], v, math::saturate(e / math::max(0.01f, s.exciteAct)));
            }
            if (o.kind == OrderKind::Dying) w.Motion.Speed[i] *= 0.5f; // schleppt sich (Annahme)
            g.speed = w.Motion.Speed[i];
        }
    }
}
