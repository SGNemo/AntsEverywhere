// Der Marienkäfer an der Läusepflanze (Teil von Habitat).
//
// Selten fliegt ein Siebenpunkt an, landet am Stängel über den Läusen, läuft hinunter und frisst eine nach der anderen.
// Trifft ihn eine Ameise, betastet sie ihn, beißt und spritzt Säure (Lasius niger griff 25 von 25 an, Novgorodova 2005).
// Er duckt sich unter seinen Panzer, bis es ihm zu viel wird (im Mittel 47 ± 30 s, Völkl 1995 an Platynaspis luteorubra),
// läuft den Stängel hinauf und fliegt weg. Er verletzt keine Ameise, löst keinen Kolonie-Alarm aus und ist keine Fremde.
// Fresszeit je Laus: Altaf 2025 (Biology 14:245). Tempo, Flug und Dauer eines ungestörten Besuchs sind Annahmen.
// Mit endlosen Vorräten bleiben immer aphidMin Läuse übrig: dann findet er nichts mehr und zieht weiter.
#include "antsim/Habitat.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    namespace
    {
        constexpr float StemR = 1.1f;     // gezeichneter Stängelradius (Zellen)
        constexpr float SeatR = 1.9f;     // Läuse sitzen so weit vor der Achse
        constexpr float WalkSpeed = 5.0f; // Zellen/s am Stängel
        constexpr float Touch = 4.6f;     // so nah an der Körperachse reichen Fühler und Kiefer an den Käfer
        constexpr float Shell = 2.8f;     // näher wäre die Ameise unter oder in seinem Panzer
        float Wrap(float a)
        {
            while (a > math::PI_F) a -= 2.0f * math::PI_F;
            while (a < -math::PI_F) a += 2.0f * math::PI_F;
            return a;
        }
        /// Oben offen, seitlich Glas: p so weit zur Pflanze (at) holen, dass er nicht durch die Scheibe fliegt.
        void Inside(const GridInfo& g, float3 at, float3& p)
        {
            for (int k = 0; k < 20 && !g.ColumnFree((int)math::floor(p.x + 0.5f + (p.x > at.x ? 5.0f : -5.0f)), (int)math::floor(p.z + 0.5f + (p.z > at.z ? 5.0f : -5.0f))); k++)
            { p.x = math::lerp(p.x, at.x, 0.12f); p.z = math::lerp(p.z, at.z, 0.12f); }
        }
        float3 Hermite(float3 p0, float3 m0, float3 p1, float3 m1, float t)
        {
            float t2 = t * t, t3 = t2 * t;
            return p0 * (2.0f * t3 - 3.0f * t2 + 1.0f) + m0 * (t3 - 2.0f * t2 + t) + p1 * (3.0f * t2 - 2.0f * t3) + m1 * (t3 - t2);
        }
        float3 HermiteDir(float3 p0, float3 m0, float3 p1, float3 m1, float t)
        {
            float t2 = t * t;
            return p0 * (6.0f * t2 - 6.0f * t) + m0 * (3.0f * t2 - 4.0f * t + 1.0f) + p1 * (6.0f * t - 6.0f * t2) + m1 * (3.0f * t2 - 2.0f * t);
        }
    }

    /// Fußpunkt, Kopfrichtung und Rücken am Stängel aus ang, h und turn.
    void Habitat::SeatBeetle(float3& pos, float3& fwd, float3& up) const
    {
        const HabitatItem& it = Item(HabitatItem::Plant);
        const Beetle& b = Ladybird;
        up = float3(math::cos(b.ang), 0.0f, math::sin(b.ang));
        float3 side(-math::sin(b.ang), 0.0f, math::cos(b.ang)); // zu größerem ang
        fwd = float3(0, 1, 0) * math::cos(b.turn) + side * math::sin(b.turn);
        pos = float3(it.pos.x, it.pos.y + b.h, it.pos.z) + up * StemR;
    }

    /// Einer fliegt an: von oben aus dem Raum, Landung über den Läusen, Kopf nach oben.
    void Habitat::ComeBeetle()
    {
        Random& r = beetleRng;
        const HabitatItem& it = Item(HabitatItem::Plant);
        Beetle b;
        b.state = BeetleState::FlyIn;
        b.ang = r.NextFloat(-math::PI_F, math::PI_F);
        b.h = math::min(2.0f * it.half.y - 6.0f, r.NextFloat(22.0f, 27.0f));
        b.turn = r.NextFloat(-0.4f, 0.4f);
        b.stay = Settings->beetleStay * r.NextFloat(0.6f, 1.4f);
        b.flight = r.NextFloat(1.3f, 1.8f);
        Ladybird = b;
        Beetle& q = Ladybird;
        SeatBeetle(q.to, q.fwd, q.up);
        const float3 out = q.up;
        float a = b.ang + r.NextFloat(-0.6f, 0.6f), far1 = r.NextFloat(20.0f, 35.0f);
        q.from = float3(q.to.x + far1 * math::cos(a), (float)Grid.size.y + 40.0f, q.to.z + far1 * math::sin(a));
        Inside(Grid, q.to, q.from);
        q.v0 = float3(r.NextFloat(-40.0f, 40.0f), -90.0f, r.NextFloat(-40.0f, 40.0f));
        q.v1 = out * -30.0f + float3(0, 8.0f, 0);
        q.pos = q.from; q.wings = 1.0f;
        LadybirdBody.init = 0;
    }

    void Habitat::LeaveBeetle()
    {
        Beetle& b = Ladybird;
        if (!b.OnPlant() || b.state == BeetleState::Flee || b.state == BeetleState::FlyOff) return;
        b.state = BeetleState::Flee; b.time = 0.0f; b.prey = -1; b.eaten = 0.0f; b.pause = 0.0f;
    }

    void Habitat::VisitBeetle(float dt, double days)
    {
        beetleGap = math::max(0.0f, beetleGap - dt);
        const HabitatSettings& s = *Settings;
        if (!s.beetleOn || Ladybird.There() || beetleGap > 0.0f || Item(HabitatItem::Plant).kind == HabitatItem::None) return;
        if (IsNight() || IsWinter() || RoomTemperature() < 15.0f || !BeetleMayEat() || AphidCount() == 0) return;
        double day = math::clamp(s.lightHours, 1.0f, 24.0f) / 24.0; // er kommt nur bei Licht, im Mittel trotzdem beetlePerDay
        if (beetleRng.NextFloat() < (float)(s.beetlePerDay * days / day)) ComeBeetle();
    }

    void Habitat::MoveBeetle(SimWorld& w, float dt)
    {
        Beetle& b = Ladybird;
        if (!b.There()) return;
        Random& r = beetleRng;
        const HabitatSettings& s = *Settings;
        const HabitatItem& it = Item(HabitatItem::Plant);
        MeetBeetle(w, dt); // jeden Tick, sonst laufen sie in ihn hinein
        b.time += dt;
        const float top = 2.0f * it.half.y - 4.0f;
        const float warm = math::clamp((RoomTemperature() - 5.0f) / 20.0f, 0.2f, 1.2f);

        if (b.state == BeetleState::FlyIn || (b.state == BeetleState::FlyOff && b.time >= Beetle::OpenTime))
        {
            const bool in = b.state == BeetleState::FlyIn;
            float t = math::saturate((in ? b.time : b.time - Beetle::OpenTime) / b.flight);
            // anfangs schnell, vor der Landung langsam, beim Abflug umgekehrt
            float u = in ? 1.0f - (1.0f - t) * (1.0f - t) : t * t * 0.7f + t * 0.3f;
            b.pos = Hermite(b.from, b.v0, b.to, b.v1, u);
            float3 way = HermiteDir(b.from, b.v0, b.to, b.v1, u);
            float3 flat = math::normalizesafe(float3(way.x, 0.35f * math::abs(way.y) + 4.0f, way.z), float3(0, 1, 0));
            float3 seatPos, seatFwd, seatUp;
            SeatBeetle(seatPos, seatFwd, seatUp);
            float sway = (in ? 1.0f - u : u) * 1.5f;
            b.pos.x += sway * math::sin(9.0f * b.time); b.pos.z += sway * math::cos(7.0f * b.time);
            float air = math::saturate((in ? 1.0f - u : u) * 6.0f); // kurz vor dem Stängel stellt er sich auf
            b.fwd = math::normalizesafe(math::lerp(seatFwd, flat, air), seatFwd);
            float3 back = float3(0, 1, 0) - b.fwd * b.fwd.y;
            back = math::normalizesafe(back, seatUp);
            float3 up = math::lerp(seatUp, back, air);
            b.up = math::normalizesafe(up - b.fwd * math::dot(up, b.fwd), seatUp);
            b.wings = 1.0f;
            if (t < 1.0f) return;
            if (!in) { b = Beetle(); beetleGap = s.beetleGap; return; }
            b.state = BeetleState::Walk; b.time = 0.0f; b.pause = 1.5f; // sitzt kurz und legt die Flügel ein
            Stats[HabitatStat::BeetleVisits]++;
        }
        if (b.state == BeetleState::FlyOff) b.wings = math::saturate(b.time / Beetle::OpenTime);
        else b.wings = math::max(0.0f, b.wings - dt / 0.8f);

        if (b.state == BeetleState::Walk || b.state == BeetleState::Eat)
        {
            b.stay -= dt;
            if (b.stay <= 0.0f && b.state == BeetleState::Walk) LeaveBeetle();
        }
        b.pause = math::max(0.0f, b.pause - dt);
        b.wobble += (r.NextFloat(-1.0f, 1.0f) * 1.2f - b.wobble) * dt * 1.5f;

        auto Turn = [&](float goal, float rate) { float d = Wrap(goal - b.turn); b.turn = Wrap(b.turn + math::clamp(d, -rate * dt, rate * dt)); return math::abs(d); };
        auto Go = [&](float speed)
        {
            b.ang = Wrap(b.ang + speed * dt * math::sin(b.turn) / SeatR);
            b.h = math::clamp(b.h + speed * dt * math::cos(b.turn), Beetle::Half + 0.5f, top);
        };

        switch (b.state)
        {
            case BeetleState::Walk:
            {
                if (b.pause > 0.0f) break;
                if (b.prey < 0 || Aphids[b.prey].alive == 0)
                {
                    b.prey = -1;
                    float best = 1e9f;
                    if (BeetleMayEat())
                        for (int i = 0; i < Aphids.Length(); i++)
                        {
                            const Aphid& a = Aphids[i];
                            if (a.alive == 0) continue;
                            float dx = SeatR * Wrap(a.ang - b.ang), dy = a.h - b.h;
                            // Käfer finden Beute erst bei Berührung: nicht immer die allernächste
                            float d = math::sqrt(dx * dx + dy * dy) + r.NextFloat(0.0f, 3.0f) + 1.5f * math::abs(Wrap(math::atan2(dx, dy) - b.turn));
                            if (d < best) { best = d; b.prey = i; }
                        }
                }
                if (b.prey < 0)
                {
                    // nichts zu holen: läuft noch eine Weile suchend herum und zieht dann weiter
                    b.search += dt;
                    if (b.search > 25.0f) { LeaveBeetle(); break; }
                    Turn(b.turn + b.wobble, 1.5f); Go(WalkSpeed * warm);
                    if (b.h <= Beetle::Half + 0.6f) Turn(0.0f, 4.0f); else if (b.h >= top) Turn(math::PI_F, 4.0f);
                    break;
                }
                b.search = 0.0f;
                const Aphid& a = Aphids[b.prey];
                float dx = SeatR * Wrap(a.ang - b.ang), dy = a.h - b.h, d = math::sqrt(dx * dx + dy * dy);
                float reach = Beetle::Half + 0.35f * a.Length();
                float off = Turn(math::atan2(dx, dy) + (d > 7.0f ? 0.5f * b.wobble : 0.0f), 2.2f * warm);
                if (d <= reach + 0.2f && d >= reach - 1.2f && off < 0.35f)
                {
                    b.state = BeetleState::Eat; b.time = 0.0f; b.eaten = 0.0f;
                    b.eatTime = s.beetleEatTime * r.NextFloat(0.6f, 1.4f) * math::clamp(math::exp((25.0f - RoomTemperature()) * 0.139f), 0.7f, 5.0f) // ln 4 / 10 °C
                              * (a.ageDays < AphidAdultDays ? 0.6f : 1.0f);
                }
                else if (d < reach - 1.0f) Go(-0.5f * WalkSpeed * warm);           // zu nah: ein Stück zurück
                else if (off < 1.2f) Go(WalkSpeed * warm * math::cos(off));
                if (r.NextFloat() < 0.12f * dt) b.pause = r.NextFloat(0.5f, 3.0f); // tastet mit den Fühlern
                break;
            }
            case BeetleState::Eat:
            {
                if (b.prey < 0 || Aphids[b.prey].alive == 0) { b.state = BeetleState::Walk; b.time = 0.0f; b.prey = -1; b.eaten = 0.0f; break; }
                b.eaten = math::saturate(b.time / math::max(1.0f, b.eatTime));
                if (b.eaten < 1.0f) break;
                if (BeetleMayEat())
                {
                    Aphid& a = Aphids[b.prey];
                    a.alive = 0; a.drop = 0.0f;
                    Stats[HabitatStat::BeetleAte]++;
                }
                b.prey = -1; b.eaten = 0.0f; b.state = BeetleState::Walk; b.time = 0.0f; b.pause = r.NextFloat(1.0f, 4.0f); // putzt sich kurz
                break;
            }
            case BeetleState::Duck:
                if (b.contact >= b.bout) LeaveBeetle();
                else if (b.calm > 6.0f) { b.state = BeetleState::Walk; b.time = 0.0f; b.pause = 1.0f; } // Ruhe: frisst weiter
                break;
            case BeetleState::Flee:
                Turn(0.25f * b.wobble, 4.0f);
                if (math::abs(b.turn) < 1.2f) Go(1.8f * WalkSpeed * warm);
                if (b.time > 1.0f && (b.h >= 26.0f || b.time > 8.0f || b.h >= top - 0.1f))
                {
                    b.state = BeetleState::FlyOff; b.time = 0.0f; b.flight = r.NextFloat(1.3f, 1.8f);
                    SeatBeetle(b.from, b.fwd, b.up);
                    float a = b.ang + r.NextFloat(-0.7f, 0.7f), away = r.NextFloat(20.0f, 40.0f);
                    b.to = float3(b.from.x + away * math::cos(a), (float)Grid.size.y + 40.0f, b.from.z + away * math::sin(a));
                    Inside(Grid, b.from, b.to);
                    b.v0 = b.up * 35.0f + float3(0, 12.0f, 0);
                    b.v1 = float3(r.NextFloat(-40.0f, 40.0f), 90.0f, r.NextFloat(-40.0f, 40.0f));
                }
                break;
            default: break;
        }
        if (b.OnPlant()) SeatBeetle(b.pos, b.fwd, b.up);
    }

    /// Ameisen am Käfer: betasten (stage 0), beißen (1), Säure spritzen (2). Danach machen sie weiter, wo sie waren.
    void Habitat::MeetBeetle(SimWorld& w, float dt)
    {
        Beetle& b = Ladybird;
        Random& r = beetleRng;
        const HabitatSettings& s = *Settings;
        NativeArray<AntOrder> orders = w.Ants.Orders;
        NativeArray<Ant> ants = w.Ants.Ants;
        const NativeArray<AntFood>& food = w.Motion.Food.Food;
        b.attackers = 0;
        if (!orders.IsCreated() || orders.Length() < ants.Length()) return;
        const bool here = b.OnPlant() && b.state != BeetleState::FlyOff;
        const bool angry = b.state == BeetleState::Duck;
        const float3 a0 = b.pos + b.up * 1.0f - b.fwd * 2.4f, a1 = b.pos + b.up * 1.0f + b.fwd * 2.4f;
        const int3 at((int)math::floor(b.pos.x + 0.5f), (int)math::floor(b.pos.y + 0.5f), (int)math::floor(b.pos.z + 0.5f));
        int busy = 0;
        for (int i = 1; i < ants.Length(); i++) busy += orders[i].kind == OrderKind::Beetle;
        for (int i = 1; i < ants.Length(); i++)
        {
            Ant& a = ants[i];
            AntOrder& o = orders[i];
            const bool mine = o.kind == OrderKind::Beetle;
            if (!mine && (!here || a.state != AntState::Forage)) continue;
            float3 c = float3(a.cell);
            float3 line = a1 - a0;
            float k = math::saturate(math::dot(c - a0, line) / math::dot(line, line));
            float3 to = a0 + line * k - c;
            float d = math::length(to);
            if (mine)
            {
                auto Back = [&]()
                {
                    const bool tend = o.item == 1;
                    o = AntOrder(); busy--;
                    if (tend) { o.kind = OrderKind::Tend; o.walk = OrderWalk::Wander; o.target = int3((int)Item(HabitatItem::Plant).pos.x, (int)Item(HabitatItem::Plant).pos.y, (int)Item(HabitatItem::Plant).pos.z); }
                };
                if (!here || a.state != AntState::Forage || d > 25.0f || (o.stage == 0 && o.time > 45.0f)) { Back(); continue; }
                Care = 1.0f;
                o.target = at; o.wait = 0.0f;
                if (d > Touch) { o.walk = OrderWalk::Point; continue; }
                o.walk = d < Shell ? OrderWalk::Away : OrderWalk::Stay; // steht sie in ihm: ein Stück zurück
                a.heading = math::normalizesafe(a.heading + (math::normalizesafe(to, a.heading) - a.heading) * math::min(1.0f, 5.0f * dt), a.heading); // Kopf zum Käfer
                if (o.stage == 0)
                {
                    if (o.field == 0) { o.field = 1; o.time = 0.0f; } // field: hat ihn erreicht, tastet
                    if (o.time < 1.5f) continue;
                    if (r.NextFloat() >= s.beetleAttack) { Back(); continue; }
                    o.stage = 1; o.time = 0.0f;
                }
                // Beißen und Spritzen wechseln sich ab (alle paar Sekunden, Annahme)
                else if (r.NextFloat() < dt / (o.stage == 1 ? 6.0f : 2.5f)) { o.stage = o.stage == 1 ? 2 : 1; o.time = 0.0f; }
                b.attackers++;
                continue;
            }
            if (o.kind != OrderKind::None && o.kind != OrderKind::Tend) continue;
            if (busy >= s.beetleAttackers || b.state == BeetleState::Flee) continue;
            if (food.Length() > i && food[i].role != FoodRole::None) continue; // trinkt gerade
            // Am Käfer anstoßen; eine Wache bemerkt ihn auch weiter weg am selben Stängel (Annahme), und wird er gebissen, kommen andere dazu (Alarmduft, nah)
            float chance = d <= Touch ? 3.0f : o.kind == OrderKind::Tend && d < 25.0f ? 0.3f : angry && d < 14.0f ? 0.15f : 0.0f;
            if (chance <= 0.0f || r.NextFloat() >= chance * dt) continue;
            const int tend = o.kind == OrderKind::Tend ? 1 : 0;
            o = AntOrder();
            o.kind = OrderKind::Beetle; o.walk = OrderWalk::Point; o.target = at; o.item = tend;
            busy++;
        }
        if (b.attackers > 0)
        {
            if (b.contact <= 0.0f)
            {
                Stats[HabitatStat::BeetleAttacked]++;
                float m = math::max(1.0f, s.beetleBout), q = s.beetleBoutDev / m, v = math::log(1.0f + q * q); // schiefe Verteilung mit diesem Mittel
                float n = math::sqrt(-2.0f * math::log(math::max(1e-6f, r.NextFloat()))) * math::cos(2.0f * math::PI_F * r.NextFloat());
                b.bout = math::clamp(math::exp(math::log(m) - 0.5f * v + math::sqrt(v) * n), 5.0f, 5.0f * m);
            }
            int before = (int)b.contact;
            b.contact += dt; b.calm = 0.0f;
            Stats[HabitatStat::BeetleContact] += (int)b.contact - before;
            if (b.state == BeetleState::Walk || b.state == BeetleState::Eat) { b.state = BeetleState::Duck; b.time = 0.0f; b.prey = -1; b.eaten = 0.0f; b.pause = 0.0f; }
        }
        else b.calm += dt;
    }

    // ---- Bild --------------------------------------------------------------------------------------------------------

    void Habitat::PoseBeetle(float dt)
    {
        const Beetle& b = Ladybird;
        BeetleBody& q = LadybirdBody;
        if (!b.There()) { q = BeetleBody(); return; }
        const float c = Grid.cell;
        const bool flying = !b.OnPlant();
        float3 to = Grid.origin + (b.pos + 0.5f) * c;
        // Weich zwischen den Ticks: im Flug eng folgen, am Stängel ruhiger
        float f = 1.0f - math::exp(-dt / (flying ? 0.04f : 0.09f)), ft = 1.0f - math::exp(-dt / (flying ? 0.07f : 0.12f));
        if (q.init == 0) { q = BeetleBody(); f = ft = 1.0f; q.feet = to; q.fwd = b.fwd; q.up = b.up; q.wings = b.wings; q.fly = flying ? 1.0f : 0.0f; q.init = 1; }
        float3 old = q.feet;
        q.feet = math::lerp(q.feet, to, f);
        q.up = math::normalizesafe(math::lerp(q.up, b.up, ft), b.up);
        float3 dir = math::lerp(q.fwd, b.fwd, ft);
        q.fwd = math::normalizesafe(dir - q.up * math::dot(dir, q.up), b.fwd);
        float way = math::length(q.feet - old);
        if (!flying) q.walked += way;
        if (dt > 1e-5f) q.speed = math::lerp(q.speed, way / dt, ft);
        auto Ease = [&](float& v, float goal, float time) { v += (goal - v) * (1.0f - math::exp(-dt / time)); };
        Ease(q.wings, b.wings, 0.05f);
        Ease(q.fly, flying ? 1.0f : 0.0f, 0.06f);
        Ease(q.duck, b.state == BeetleState::Duck ? 1.0f : 0.0f, 0.12f);
        Ease(q.eat, b.state == BeetleState::Eat ? 1.0f : 0.0f, 0.3f);
    }
}
