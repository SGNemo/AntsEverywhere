// Hygiene und Krankheit, Beschreibung siehe Hygiene.h. Läuft auf einem Thread, meist einmal je Sekunde.
#include "antsim/Hygiene.h"
#include "antsim/SimWorld.h"
#include "antsim/AntJobs.h"

namespace AntSim
{
    void Hygiene::Init(SimWorld& w)
    {
        Pile = float4(0.0f, 0.0f, 0.0f, 0.0f);
        wasteRequests = w.Habitat.WasteRequests;
        int n = w.Ants.Ants.Length(), nb = w.Ants.BroodItems.Length();
        Waste = NativeArray<WasteItem>(MaxWaste);
        Toilets = NativeArray<Toilet>(MaxToilets);
        Spots = NativeArray<float4>(MaxSpots);
        BroodSpores = NativeArray<float>(math::max(1, nb));
        Gut = NativeArray<float>(n);
        DistToilet = AntSystem::NewDist(w.Soil.Grid.CellCount());
        Stats = NativeArray<int>(HygieneStat::Count);
        prevMode = NativeArray<byte>(n);
        prevRole = NativeArray<byte>(n);
        prevPartner = NativeArray<int>(n);
        prevCrop = NativeArray<float>(n);
        prevStage = NativeArray<byte>(math::max(1, nb));
        toiletQueue.clear();
        prevFeeds = 0;
        rng = Random((w.Seed * 1597334677u + 3812015801u) | 1u);
        for (int i = 0; i < n; i++) Gut[i] = rng.NextFloat();
        nearby.Build(w.Ants.CrowdGrid, w.Ants.Ants);
    }

    void Hygiene::Dispose()
    {
        if (!Waste.IsCreated()) return;
        Waste.Dispose(); Toilets.Dispose(); Spots.Dispose(); BroodSpores.Dispose(); Gut.Dispose(); DistToilet.Dispose(); if (reach.IsCreated()) reach.Dispose(); reachQueue.clear(); Stats.Dispose();
        prevMode.Dispose(); prevRole.Dispose(); prevPartner.Dispose(); prevCrop.Dispose(); prevStage.Dispose();
    }

    bool Hygiene::CorpseNoticed(const HygieneSettings& s, const Corpse& c, int index, float days)
    {
        // Anteil erkannter Leichen: frisch corpseFresh, ab 1 Tag corpseOld, nach 6 Tagen alle
        float share = days >= 6.0f ? 1.0f : math::lerp(s.corpseFresh, s.corpseOld, math::saturate(days));
        uint h = math::hash(uint2((uint)index, math::asuint(c.size)));
        return (float)(h % 1000u) / 1000.0f < share;
    }

    bool Hygiene::KillAnt(SimWorld& w, int i)
    {
        Ant& a = w.Ants.Ants[i];
        if (i <= 0 || a.state == AntState::Unborn) return false;
        // Was sie trug, bleibt liegen (mit Erde stirbt sie erst nach dem Ablegen, sonst ginge die Erde verloren)
        if (a.state == AntState::BroodCarry && a.broodItem >= 0 && a.broodItem < w.Ants.BroodItems.Length()) { w.Ants.BroodItems[a.broodItem].carrier = 0; a.state = AntState::Rest; }
        if (a.state == AntState::CorpseCarry && a.broodItem >= 0 && a.broodItem < w.Ants.Corpses.Length()) { w.Ants.Corpses[a.broodItem].carrier = 0; a.state = AntState::Rest; }
        if (!w.Year.Kill(w, i)) return false;
        w.Ants.Orders[i] = AntOrder();
        return true;
    }

    int Hygiene::AddWaste(int3 cell, byte kind, float sizeMm)
    {
        for (int k = 0; k < Waste.Length(); k++)
        {
            if (Waste[k].kind != WasteItem::None) continue;
            WasteItem it{};
            it.cell = cell; it.kind = kind; it.size = sizeMm;
            Waste[k] = it;
            Stats[HygieneStat::WasteMade]++;
            return k;
        }
        return -1;
    }

    void Hygiene::ClearMidden(SimWorld& w)
    {
        for (int k = 0; k < Waste.Length(); k++) if (Waste[k].onMidden != 0) Waste[k] = WasteItem();
        for (int k = 0; k < w.Ants.Corpses.Length(); k++) if (w.Ants.Corpses[k].state == Corpse::Midden) w.Ants.Corpses[k] = Corpse();
    }

    void Hygiene::Contaminate(SimWorld& w, int ant, float load)
    {
        if (ant >= 0 && ant < w.Bio.Length()) w.Bio[ant].spores = math::saturate(w.Bio[ant].spores + load);
    }

    void Hygiene::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        const HygieneSettings& s = w.Ants.Settings->hygiene;
        if (!s.hygieneOn) return;
        double t0 = Jobs::Profile ? Jobs::NowMs() : 0.0;
        // Leichen: Kolonietage in Verhaltenssekunden (für AntDecideJob und BroodJob)
        float secPerDay = ColonyClock::SecondsPerDay / math::max(1.0f, w.Clock.timeLapse);
        w.Ants.p.corpseRipe = secPerDay;
        w.Ants.p.corpsePick = s.corpsePickStep;
        w.Ants.p.corpseDecay = s.corpseDecayDays * secPerDay;

        if (wasteRequests != w.Habitat.WasteRequests) { wasteRequests = w.Habitat.WasteRequests; ClearMidden(w); } // der Halter räumt auf
        if (w.Tick % 5 == 0) Contacts(w);
        OrderWalker walk = w.Ants.Walker(tickSeconds);
        if (w.Tick % 200 == 6) UpdateToilets(w, walk);
        if (w.Tick % 20 == 7)
        {
            nearby.Build(w.Ants.CrowdGrid, w.Ants.Ants);
            Second(w, walk, 20.0f * tickSeconds);
        }
        if (Jobs::Profile) Jobs::AddTime("Hygiene", Jobs::NowMs() - t0);
    }

    /// Kontakte: Begegnungen, Futterteilen und Putzen erkennt sie am Wechsel von Gang-Zustand und Futter-Rolle.
    void Hygiene::Contacts(SimWorld& w)
    {
        const HygieneSettings& s = w.Ants.Settings->hygiene;
        NativeArray<Ant> ants = w.Ants.Ants;
        NativeArray<AntFood> food = w.Motion.Food.Food;
        // Wer gerade eine Begegnung beginnt, sucht die nächste Nachbarin. Die Suche liest nur Lagen und Zustände, die
        // die Schleife unten nicht ändert: vorab auf allen Kernen (gleiches Ergebnis, die Suche war der teuerste Teil)
        int n = ants.Length();
        meetBest.assign((size_t)n, -1);
        // Lagen von jetzt in der Reihenfolge des Nachbarn-Gitters: die Suche liest fortlaufenden Speicher (Ungeborene: -1)
        struct Spot { int3 cell; int ant; };
        static thread_local std::vector<Spot> spots;
        spots.resize(nearby.items.size());
        for (size_t s2 = 0; s2 < spots.size(); s2++)
        {
            int j = nearby.items[s2];
            spots[s2] = Spot{ ants[j].cell, ants[j].state == AntState::Unborn ? -1 : j };
        }
        const Spot* at = spots.data();
        auto search = [&](int begin, int end) {
            for (int i = begin; i < end; i++)
            {
                if (ants[i].state == AntState::Unborn || w.Motion.Gait[i].mode != GaitMode::Meet || prevMode[i] == GaitMode::Meet) continue;
                // Reihenfolge wie AntGrid::Near; ab Abstand 0 kann keine nähere mehr kommen (bei Gleichstand gilt die erste)
                int best = -1, bestD = 4;
                int3 c = ants[i].cell, q0 = c / CrowdGrid::Cell;
                const int3 size = nearby.grid.size;
                for (int nb = 0; nb < 27 && bestD > 0; nb++)
                {
                    int3 q = q0 + int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
                    if (math::any(q < 0) || math::any(q >= size)) continue;
                    int k = q.x + size.x * (q.y + size.y * q.z);
                    for (int m = nearby.start[(size_t)k]; m < nearby.start[(size_t)k + 1]; m++)
                    {
                        const Spot& o = at[m];
                        int d = math::cmax(math::abs(o.cell - c));
                        if (d >= bestD || o.ant < 0 || o.ant == i) continue;
                        bestD = d; best = o.ant;
                        if (d == 0) break;
                    }
                }
                meetBest[(size_t)i] = best;
            }
        };
        if (Jobs::Parallel && n >= 256) Jobs::ParallelFor(n, 64, search);
        else search(0, n);
        for (int i = 0; i < n; i++)
        {
            byte mode = w.Motion.Gait[i].mode;
            byte role = food.IsCreated() ? food[i].role : FoodRole::None;
            int partner = food.IsCreated() ? food[i].partner : -1;
            float crop = food.IsCreated() ? food[i].crop : 0.0f;
            if (ants[i].state == AntState::Unborn) { prevMode[i] = mode; prevRole[i] = role; prevCrop[i] = crop; Gut[i] = 0.0f; continue; }
            AntBio& me = w.Bio[i];
            if (mode == GaitMode::Meet && prevMode[i] != GaitMode::Meet)
            {
                int best = meetBest[(size_t)i];
                // Abschottung (Stroeymeyt 2018): riecht eine von beiden nach Pilz, brechen Außen- und Innendienst die Begegnung meist ab
                if (best >= 0 && (ants[i].foodKnown != 0) != (ants[best].foodKnown != 0) && math::max(me.spores, w.Bio[best].spores) > s.keepOut && rng.NextFloat() < s.avoidMixed)
                {
                    w.Motion.Gait[i].mode = mode = GaitMode::Walk;
                    w.Motion.Gait[i].timer = 1.0f;
                    best = -1;
                }
                if (best >= 0) { Share(me.spores, w.Bio[best].spores, s.sporeShare); Stats[HygieneStat::Contacts]++;
                    bool f1 = ants[i].foodKnown != 0, f2 = ants[best].foodKnown != 0;
                    if (f1 != f2) Stats[HygieneStat::MixedContacts]++;
                    if (f1 && f2) Stats[HygieneStat::ForagerContacts]++;
                }
            }
            if (prevMode[i] == GaitMode::Groom && mode != GaitMode::Groom) { me.spores *= s.groomClean; Stats[HygieneStat::SelfGrooms]++; }
            if (role != prevRole[i])
            {
                bool other = partner >= 0 && partner < ants.Length();
                if (role == FoodRole::Receiver && other) Share(me.spores, w.Bio[partner].spores, s.sporeShare * s.acidGuard);
                // Larve füttern: Kontakt, und die Amme leckt sie dabei sauber
                if (role == FoodRole::FeedLarva && partner >= 0 && partner < BroodSpores.Length())
                {
                    Share(me.spores, BroodSpores[partner], s.sporeShare);
                    BroodSpores[partner] *= s.groomClean;
                }
                if (prevRole[i] == FoodRole::Groomed)
                {
                    float off = me.spores * (1.0f - s.groomClean);
                    me.spores -= off;
                    int g = prevPartner[i];
                    if (g >= 0 && g < ants.Length()) w.Bio[g].spores = math::saturate(w.Bio[g].spores + 0.1f * off); // wenig bleibt an der Putzerin
                    Stats[HygieneStat::SocialGrooms]++;
                }
            }
            // Darm: was aus dem Kropf in den eigenen Magen geht (Abgeben an andere zählt nicht)
            if (role == FoodRole::None && prevRole[i] == FoodRole::None && crop < prevCrop[i])
                Gut[i] = math::min(2.0f, Gut[i] + (prevCrop[i] - crop) / math::max(1e-4f, s.gutMeal * w.Motion.Food.Capacity(ants[i].size)));
            prevMode[i] = mode; prevRole[i] = role; prevPartner[i] = partner; prevCrop[i] = crop;
        }
    }

    void Hygiene::Second(SimWorld& w, const OrderWalker& walk, float sec)
    {
        const HygieneSettings& s = w.Ants.Settings->hygiene;
        NativeArray<Ant> ants = w.Ants.Ants;
        NativeArray<AntOrder> orders = w.Ants.Orders;
        float days = w.Clock.dayStep * 20.0f;

        // Neuer Abfall: Kokons nach dem Schlüpfen, Reste vom Larvenfüttern
        NativeArray<Brood> brood = w.Ants.BroodItems;
        for (int b = 0; b < brood.Length(); b++)
        {
            byte st = brood[b].stage;
            if (prevStage[b] == Brood::Pupa && st != Brood::Pupa) { AddWaste(brood[b].cell, WasteItem::Cocoon, 3.0f); }
            if (st == Brood::None || (st == Brood::Egg && prevStage[b] != Brood::Egg)) BroodSpores[b] = 0.0f;
            prevStage[b] = st;
        }
        if (w.Motion.Food.Stats.IsCreated())
        {
            int feeds = w.Motion.Food.Stats[FoodStat::LarvaFeeds];
            for (; prevFeeds < feeds; prevFeeds++)
            {
                if (rng.NextFloat() >= s.scrapPerFeed) continue;
                for (int i = 1; i < ants.Length(); i++) // bei der Amme, die gerade füttert
                    if (w.Motion.Food.Food[i].role == FoodRole::FeedLarva) { AddWaste(ants[i].cell, WasteItem::Food, 1.0f); break; }
            }
        }

        UpdateWaste(w, walk, sec, days);
        UpdateSpores(w, walk, sec, days);

        // Toilette
        for (int i = 1; i < ants.Length(); i++)
        {
            Ant& a = ants[i];
            if (a.state == AntState::Unborn) continue;
            AntOrder& o = orders[i];
            if (o.kind == OrderKind::Toilet)
            {
                int k = o.item;
                bool there = DistToilet[a.cell.x >= 0 ? walk.grid.Index(a.cell) : 0] <= 1;
                if (there && o.stage == 0) { o.stage = 1; o.wait = s.toiletPause; continue; }
                if (there && o.wait <= 0.0f)
                {
                    int bestT = -1, bestD = 1 << 20;
                    for (int t = 0; t < Toilets.Length(); t++)
                    {
                        if (Toilets[t].uses == 0) continue;
                        int d = math::cmax(math::abs(Toilets[t].cell - a.cell));
                        if (d < bestD) { bestD = d; bestT = t; }
                    }
                    if (bestT >= 0)
                    {
                        Toilets[bestT].uses++;
                        // Der Fleck wächst langsam nach außen
                        int r = math::min(2, (int)math::sqrt((float)Toilets[bestT].uses / 40.0f));
                        int3 q = Toilets[bestT].cell + int3(rng.NextInt(-r, r + 1), 0, rng.NextInt(-r, r + 1));
                        if (!walk.Air(q) || walk.Air(q + int3(0, -1, 0))) q = Toilets[bestT].cell;
                        int free = -1;
                        for (int m = 0; m < Spots.Length(); m++)
                        {
                            if (Spots[m].w <= 0.0f) { if (free < 0) free = m; continue; }
                            if (math::all(int3(Spots[m].xyz()) == q)) { free = m; break; }
                        }
                        if (free >= 0) Spots[free] = float4(float3(q), Spots[free].w + 1.0f);
                    }
                    Stats[HygieneStat::ToiletVisits]++;
                    Gut[i] = 0.0f;
                    o = AntOrder();
                    continue;
                }
                if (o.time > 300.0f || k < 0) { o = AntOrder(); Gut[i] = 0.5f; } // Weg nicht gefunden: später nochmal
                continue;
            }
            if (Gut[i] < 1.0f || o.kind != OrderKind::None || (a.state != AntState::Rest && a.state != AntState::Explore)) continue;
            if (!walk.grid.InBounds(a.cell) || walk.AtSurface(a.cell)) continue;
            if (w.Motion.Food.Food.IsCreated() && w.Motion.Food.Food[i].role != FoodRole::None) continue;
            ushort d = DistToilet[walk.grid.Index(a.cell)];
            if ((d == OrderPath::Far || (float)d > s.toiletSpacing) && FoundToilet(w, walk, i)) d = 0;
            if (d == OrderPath::Far) { Gut[i] = 0.8f; continue; }
            o = AntOrder();
            o.kind = OrderKind::Toilet; o.walk = OrderWalk::Field; o.field = OrderField::Toilet; o.item = 0;
        }
    }

    /// Lage prüfen (Boden weggegraben, zugeschüttet?) und Weg zur nächsten Toilette erneuern.
    void Hygiene::UpdateToilets(SimWorld& w, const OrderWalker& walk)
    {
        std::vector<int> src;
        int n = 0;
        for (int t = 0; t < Toilets.Length(); t++)
        {
            Toilet& q = Toilets[t];
            if (q.uses == 0) continue;
            int guard = 0;
            while (guard++ < 3 && walk.Air(q.cell) && walk.Air(q.cell + int3(0, -1, 0))) q.cell.y--;
            if (!walk.Air(q.cell) || walk.Air(q.cell + int3(0, -1, 0))) { q = Toilet(); continue; } // verschüttet oder ausgeräumt
            // Dort liegt nichts anderes (Czaczkes 2015): zieht Brut daneben ein, geben sie die Stelle auf
            bool brood = false;
            for (int b = 0; b < w.Ants.BroodItems.Length() && !brood; b++)
                brood = w.Ants.BroodItems[b].stage != Brood::None && w.Ants.BroodItems[b].carrier == 0 && math::cmax(math::abs(w.Ants.BroodItems[b].cell - q.cell)) <= 2;
            q.crowded = brood ? q.crowded + 200.0f * w.Clock.dayStep : 0.0f;
            if (q.crowded > w.Ants.Settings->hygiene.toiletLeave) { q = Toilet(); continue; }
            src.push_back(walk.grid.Index(q.cell));
            n++;
        }
        for (int m = 0; m < Spots.Length(); m++)
        {
            if (Spots[m].w <= 0.0f) continue;
            int3 q = int3(Spots[m].xyz());
            if (walk.Air(q + int3(0, -1, 0)) && q.y > 0) { q.y--; Spots[m] = float4(float3(q), Spots[m].w); }
            if (!walk.Air(q)) Spots[m] = float4::zero();
        }
        Stats[HygieneStat::Toilets] = n;
        OrderPath::Build(walk, src, DistToilet, toiletQueue);
    }

    /// Neue Toilette in der Kammer, in der (oder neben der) die Ameise steht: die beste Ecke am Boden.
    bool Hygiene::FoundToilet(SimWorld& w, const OrderWalker& walk, int ant)
    {
        const HygieneSettings& s = w.Ants.Settings->hygiene;
        int have = 0, freeT = -1;
        for (int t = 0; t < Toilets.Length(); t++) { if (Toilets[t].uses > 0) have++; else if (freeT < 0) freeT = t; }
        if (freeT < 0 || have >= s.toiletMax) return false;
        int3 c = w.Ants.Ants[ant].cell;
        int rooms = 0;
        for (int k = 1; k < w.Ants.Chambers.Length(); k++) if (w.Ants.Chambers[k].w > 0.0f && w.Ants.ChamberInfo[k].y > 100.0f) rooms++;
        if (!reach.IsCreated() || reach.Length() != walk.grid.CellCount())
        {
            if (reach.IsCreated()) reach.Dispose();
            reach = AntSystem::NewDist(walk.grid.CellCount());
            reachQueue.clear();
        }
        OrderPath::Build(walk, std::vector<int>{walk.grid.Index(c)}, reach, reachQueue);
        float best = 0.0f;
        int3 bestCell;
        int bestWalls = 0;
        for (int k = 0; k < w.Ants.Chambers.Length(); k++)
        {
            float4 ch = w.Ants.Chambers[k], sh = w.Ants.ChamberShape[k];
            if (ch.w <= 0.0f || (k == 0 && rooms > 0)) continue; // nicht in der Brutkammer, solange es andere gibt
            if (math::length(float3(c) - ch.xyz()) > math::cmax(sh.xyz()) + 6.0f) continue;
            int3 lo, hi;
            ChamberUtil::Bounds(walk.grid, ch, sh, lo, hi);
            for (int z = lo.z; z <= hi.z; z++)
            for (int y = lo.y; y <= hi.y; y++)
            for (int x = lo.x; x <= hi.x; x++)
            {
                int3 q(x, y, z);
                if (!walk.Air(q) || !ChamberUtil::Inside(q, ch, sh) || walk.Air(q + int3(0, -1, 0))) continue;
                if (w.Ants.DistOut[walk.grid.Index(q)] == OrderPath::Far || reach[walk.grid.Index(q)] == OrderPath::Far) continue;
                bool taken = false; // eine neue Toilette ist eine andere Ecke
                for (int t = 0; t < Toilets.Length() && !taken; t++)
                    taken = Toilets[t].uses > 0 && math::cmax(math::abs(Toilets[t].cell - q)) < 8;
                if (taken) continue;
                bool floor;
                if (!walk.Standable(q, floor)) continue;
                int walls = 0;
                for (int d = 0; d < 9; d++)
                {
                    if (d == 4) continue;
                    if (!walk.Air(q + int3(d % 3 - 1, 0, d / 3 - 1))) walls++;
                }
                if (walls < 3) continue; // Ecke: mindestens drei Seiten zu
                float3 off = float3(q) - ch.xyz();
                float score = (float)walls + 2.0f * math::length(off) / math::max(1.0f, math::cmax(sh.xyz()));
                bool other = false; // Brut oder Abfall daneben
                for (int b = 0; b < w.Ants.BroodItems.Length() && !other; b++)
                    other = w.Ants.BroodItems[b].stage != Brood::None && math::cmax(math::abs(w.Ants.BroodItems[b].cell - q)) <= 4;
                for (int b = 0; b < Waste.Length() && !other; b++)
                    other = Waste[b].kind != WasteItem::None && math::cmax(math::abs(Waste[b].cell - q)) <= 2;
                if (other && have > 0) continue;
                if (other) score -= 6.0f; // nur die erste, wenn im jungen Nest sonst kein Platz ist
                if (score > best) { best = score; bestCell = q; bestWalls = walls; }
            }
        }
        if (best <= 0.0f) return false;
        Toilet t{};
        t.cell = bestCell; t.uses = 1; t.walls = bestWalls; t.foundDay = (float)w.Clock.day;
        Toilets[freeT] = t;
        UpdateToilets(w, walk);
        return DistToilet[walk.grid.Index(c)] != OrderPath::Far;
    }

    void Hygiene::UpdateWaste(SimWorld& w, const OrderWalker& walk, float sec, float days)
    {
        const HygieneSettings& s = w.Ants.Settings->hygiene;
        NativeArray<Ant> ants = w.Ants.Ants;
        NativeArray<AntOrder> orders = w.Ants.Orders;
        int inside = 0, midden = 0, moldy = 0;
        float3 sum = float3::zero();
        for (int k = 0; k < Waste.Length(); k++)
        {
            WasteItem& it = Waste[k];
            if (it.kind == WasteItem::None) continue;
            it.ageDays += days;
            if (it.carrier > 0)
            {
                int i = it.carrier;
                AntOrder& o = orders[i];
                if (ants[i].state == AntState::Unborn || o.kind != OrderKind::WasteCarry || o.item != k) it.carrier = 0;
                else
                {
                    int3 c = ants[i].cell;
                    it.cell = c;
                    bool surface = walk.AtSurface(c);
                    float4 m = w.Ants.Midden[0];
                    int3 door = w.Ants.Doors().Near(w.Soil.Grid, c);
                    float2 fromNest = float2((c - door).xz());
                    bool farOut = math::length(fromNest) >= w.Ants.p.middenMinDist;
                    // Der Haufen ist der Mittelwert der abgelegten Leichen. Liegen sie rund um den Eingang verstreut, fällt er zu nah an
                    // den Eingang, wo nichts abgelegt werden darf: dann zählt er nicht (sonst irrt sie dort, bis sie vertrocknet)
                    bool pile = m.w > 0.0f && math::length((m.xyz() - float3(door)).xz()) >= w.Ants.p.middenMinDist;
                    // draußen: zum Abfallhaufen, gibt es noch keinen, weg vom Eingang
                    if (surface && pile) { o.walk = OrderWalk::Point; o.target = int3(m.xyz()); }
                    else if (surface && !farOut) { o.walk = OrderWalk::Away; o.target = door; }
                    else if (surface) o.walk = OrderWalk::Wander;
                    else { o.walk = OrderWalk::Field; o.field = OrderField::Out; }
                    bool onPile = pile && math::length((float3(c) - m.xyz()).xz()) < 6.0f;
                    float drop = !surface || !farOut ? 0.0f : onPile ? 0.5f : pile ? 0.0f : 0.1f;
                    if (o.time > 900.0f) drop = 0.2f; // Weg nicht gefunden
                    if (surface && w.Bio[i].water < w.Ants.Settings->foraging.thirst) drop = 1.0f; // Durst geht vor: ablegen und trinken gehen
                    if (drop > 0.0f && !walk.Air(c + int3(0, -1, 0)) && rng.NextFloat() < drop * sec)
                    {
                        it.carrier = 0;
                        if (surface && farOut) { it.onMidden = 1; it.ageDays = 0.0f; Stats[HygieneStat::WasteOut]++; }
                        o = AntOrder();
                    }
                }
            }
            if (it.carrier == 0)
            {
                // liegt: mit dem Boden sinken; ganz verschüttet ist es aus der Welt
                for (int g = 0; g < 8 && it.cell.y > 0 && walk.Air(it.cell + int3(0, -1, 0)); g++) it.cell.y--;
                if (!walk.Air(it.cell))
                {
                    int g = 0;
                    while (g < 3 && !walk.Air(it.cell)) { it.cell.y++; g++; }
                    if (!walk.Air(it.cell)) { it = WasteItem(); continue; }
                }
            }
            // Schimmel: nur organischer Abfall, nach 3–5 feuchten Tagen (fest je Stück)
            if (it.kind != WasteItem::Cocoon)
            {
                int3 below = it.cell + int3(0, -1, 0);
                float moist = walk.grid.InBounds(below) ? w.Soil.Moisture[walk.grid.Index(below)] : 0.0f;
                if (walk.AtSurface(it.cell)) moist *= 0.5f; // draußen trocknet es ab
                it.wetDays += days * (moist >= s.moldMoisture ? 1.0f : 0.2f);
                float start = math::lerp(s.moldDaysMin, s.moldDaysMax, (float)(math::hash(uint2((uint)k, w.Seed)) % 100u) / 100.0f);
                it.mold = math::saturate((it.wetDays - start) / 2.0f);
            }
            if (it.onMidden != 0)
            {
                if (it.ageDays > s.wasteDecayDays) { it = WasteItem(); continue; }
                midden++; sum += float3(it.cell);
                continue;
            }
            inside++;
            if (it.mold > 0.0f) moldy++;
            if (it.carrier != 0) continue;
            // Trage-Reiz: steigt mit dem Alter des Stücks
            float chance = s.wastePick * (0.2f + 0.8f * math::saturate(it.ageDays)) * sec;
            int3 c = it.cell;
            int pick = -1;
            nearby.Near(c, [&](int i) {
                if (pick >= 0 || i == 0) return;
                const Ant& a = ants[i];
                if ((a.state != AntState::Rest && a.state != AntState::Explore) || orders[i].kind != OrderKind::None) return;
                if (w.Bio[i].ageDays < s.wasteMinAge || !walk.Reach(a.cell, c, 3)) return;
                if (w.Motion.Food.Food.IsCreated() && w.Motion.Food.Food[i].role != FoodRole::None) return;
                if (w.Ants.DistOut[walk.grid.Index(a.cell)] == OrderPath::Far && !walk.AtSurface(a.cell)) return;
                if (rng.NextFloat() < chance) pick = i;
            });
            if (pick > 0)
            {
                it.carrier = pick;
                AntOrder o;
                o.kind = OrderKind::WasteCarry; o.walk = OrderWalk::Field; o.field = OrderField::Out; o.item = k; o.wait = 1.0f;
                orders[pick] = o;
            }
        }
        // Abfallhaufen: gemeinsamer Ort für Leichen und Abfall
        if (midden > 0) Pile = float4(sum / (float)midden, (float)midden);
        else if (w.Habitat.On) Pile = float4(w.Habitat.Item(HabitatItem::Midden).pos, 0.01f); // ruhige Ecke weit weg von Nest und Futter
        else Pile = float4(0.0f, 0.0f, 0.0f, 0.0f);
        Stats[HygieneStat::WasteInside] = inside;
        Stats[HygieneStat::WasteMidden] = midden;
        Stats[HygieneStat::Moldy] = moldy;
    }

    void Hygiene::UpdateSpores(SimWorld& w, const OrderWalker& walk, float sec, float days)
    {
        const HygieneSettings& s = w.Ants.Settings->hygiene;
        NativeArray<Ant> ants = w.Ants.Ants;
        NativeArray<AntOrder> orders = w.Ants.Orders;
        NativeArray<Brood> brood = w.Ants.BroodItems;

        // Sporenquellen: schimmelnder Abfall und alte Leichen, Wirkung auf 2 mm
        auto expose = [&](int3 c, float strength) {
            nearby.Near(c, [&](int i) {
                if (ants[i].state == AntState::Unborn || math::cmax(math::abs(ants[i].cell - c)) > 2) return;
                float& sp = w.Bio[i].spores;
                sp = math::saturate(sp + (1.0f - sp) * s.sporeSource * strength * sec);
            });
        };
        for (int k = 0; k < Waste.Length(); k++)
            if (Waste[k].kind != WasteItem::None && Waste[k].mold > 0.0f) expose(Waste[k].cell, Waste[k].mold);
        if (w.Habitat.On)
            for (int k = 0; k < w.Habitat.PreyItems.Length(); k++)
            {
                const Prey& q = w.Habitat.PreyItems[k]; // vergessene Futterreste schimmeln auch
                if (q.mg > 0.0f && q.state == PreyState::Dead && q.ageDays > s.moldDaysMax) expose(q.cell, math::saturate((q.ageDays - s.moldDaysMax) / 2.0f));
            }
        float perSecond = w.Clock.timeLapse / ColonyClock::SecondsPerDay;
        for (int k = 0; k < w.Ants.Corpses.Length(); k++)
        {
            const Corpse& c = w.Ants.Corpses[k];
            if (c.state != Corpse::Lying) continue;
            float d = c.age * perSecond;
            if (d <= s.moldDaysMax) continue;
            expose(c.cell, 0.5f * math::saturate((d - s.moldDaysMax) / 2.0f));
            Stats[HygieneStat::Moldy]++;
        }

        float sum = 0.0f, top = 0.0f;
        int alive = 0;
        for (int i = 0; i < ants.Length(); i++)
        {
            Ant& a = ants[i];
            if (a.state == AntState::Unborn) continue;
            AntBio& me = w.Bio[i];
            bool outside = walk.grid.InBounds(a.cell) && walk.AtSurface(a.cell);
            if (outside) me.spores = math::saturate(me.spores + s.sporeOutside * sec); // Sammlerinnen fangen sich Keime draußen ein
            if (me.spores < 1e-5f) me.spores = 0.0f;
            if (i == 0) continue;
            sum += me.spores; alive++;
            top = math::max(top, me.spores);
            if (orders[i].kind == OrderKind::BroodClean && orders[i].time > 5.0f) orders[i] = AntOrder();
            if (me.spores <= 0.0f) continue;
            // Zusätzliches Sterberisiko durch Sporen (das Grundrisiko rechnet der Jahreslauf)
            float base = YearRules::AgeDeathPerDay(w.Ants.Settings->year, me.ageDays, a.state == AntState::Forage || a.foodKnown != 0);
            if (rng.NextFloat() < base * s.sporeDeath * me.spores * days && KillAnt(w, i)) { Stats[HygieneStat::SporeDeaths]++; continue; }
            // Putzreiz: je mehr Sporen, desto eher putzt sie sich oder eine Nachbarin putzt sie
            AntGait& g = w.Motion.Gait[i];
            bool busy = w.Motion.Food.Food.IsCreated() && w.Motion.Food.Food[i].role != FoodRole::None;
            float urge = s.groomUrge * me.spores / (me.spores + 0.1f) * sec;
            if (!busy && orders[i].kind < OrderKind::Alarmed && (g.mode == GaitMode::Walk || g.mode == GaitMode::Stop) && rng.NextFloat() < urge)
            {
                if (a.state == AntState::Rest && rng.NextFloat() < 0.5f && w.Motion.Food.Food.IsCreated())
                {
                    int helper = -1;
                    nearby.Near(a.cell, [&](int j) {
                        if (helper >= 0 || j == i || j == 0 || ants[j].state != AntState::Rest || orders[j].kind != OrderKind::None) return;
                        if (w.Motion.Food.Food[j].role != FoodRole::None || !walk.Reach(ants[j].cell, a.cell, 3)) return;
                        helper = j;
                    });
                    if (helper > 0)
                    {
                        float t = rng.NextFloat(5.0f, 12.0f);
                        AntFood& f = w.Motion.Food.Food[helper];
                        AntFood& r = w.Motion.Food.Food[i];
                        f.role = FoodRole::Groomer; f.partner = i; f.timer = t;
                        r.role = FoodRole::Groomed; r.partner = helper; r.timer = t;
                        continue;
                    }
                }
                g.mode = GaitMode::Groom;
                g.timer = rng.NextFloat(3.0f, 7.0f);
                g.groomSide = rng.NextBool() ? 1 : -1;
            }
            // Abschottung: belastete Tiere des Außendienstes bleiben der Brut fern
            if (me.spores > s.keepOut && a.age >= w.Ants.p.nurseAge && a.state == AntState::Rest && orders[i].kind == OrderKind::None &&
                !outside && w.Ants.DistBrood[walk.grid.Index(a.cell)] == 0 && w.Ants.DistRest[walk.grid.Index(a.cell)] != OrderPath::Far)
            {
                AntOrder o;
                o.kind = OrderKind::KeepOut; o.walk = OrderWalk::Field; o.field = OrderField::Rest;
                orders[i] = o;
                Stats[HygieneStat::KeptOut]++;
            }
            if (orders[i].kind == OrderKind::KeepOut && (orders[i].time > 60.0f || w.Ants.DistRest[walk.grid.Index(a.cell)] == 0)) orders[i] = AntOrder();
        }
        // Brut: Keime wachsen auf ihr, Ammen vernichten kranke Stücke mit Säure
        for (int b = 0; b < brood.Length(); b++)
        {
            float& sp = BroodSpores[b];
            if (brood[b].stage == Brood::None || sp <= 0.0f) continue;
            if (sp > 0.2f) sp = math::saturate(sp + 0.3f * days);
            if (brood[b].carrier != 0) continue;
            int3 c = brood[b].cell;
            if (sp < s.broodKill)
            {
                // Putzen und Säure (Tragust 2013), je Vorgang bleibt groomClean übrig; ein wenig landet an der Amme
                if (sp < 0.02f) { sp *= math::exp(-days); continue; }
                int by = -1;
                nearby.Near(c, [&](int i) { if (by < 0 && i > 0 && ants[i].state == AntState::Rest && orders[i].kind == OrderKind::None && w.Bio[i].ageDays < 80.0f && math::cmax(math::abs(ants[i].cell - c)) <= 2) by = i; });
                if (by < 0 || rng.NextFloat() > s.broodClean * sec) continue;
                if (w.Motion.Food.Food.IsCreated() && w.Motion.Food.Food[by].role != FoodRole::None) continue;
                orders[by] = AntOrder();
                orders[by].kind = OrderKind::BroodClean; orders[by].walk = OrderWalk::Stay; orders[by].item = b;
                w.Bio[by].spores = math::saturate(w.Bio[by].spores + 0.1f * sp * (1.0f - s.groomClean));
                sp *= s.groomClean;
                Stats[HygieneStat::BroodCleaned]++;
                continue;
            }
            bool nurse = false;
            nearby.Near(c, [&](int i) { if (i > 0 && ants[i].state == AntState::Rest && math::cmax(math::abs(ants[i].cell - c)) <= 3) nurse = true; });
            if (!nurse || rng.NextFloat() > 0.05f * sec) continue;
            brood[b].stage = Brood::None;
            prevStage[b] = Brood::None;
            sp = 0.0f;
            AddWaste(c, WasteItem::DeadBrood, 2.0f);
            Stats[HygieneStat::BroodKilled]++;
        }
        Stats[HygieneStat::SporePermille] = alive > 0 ? (int)math::round(1000.0f * sum / (float)alive) : 0;
        Stats[HygieneStat::SporeMaxPermille] = (int)math::round(1000.0f * top);
    }
}
