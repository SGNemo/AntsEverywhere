#include "antsim/Foraging.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    // ======================================================================== ForageView (je Ameise, parallel)

    float ForageView::ForkChance(const ForagingSettings& s, float left, float right)
    {
        float l = (s.forkK + left) * (s.forkK + left), r = (s.forkK + right) * (s.forkK + right);
        return math::clamp(l / math::max(1e-6f, l + r), 1.0f - s.naiveCap, s.naiveCap);
    }

    float ForageView::MemoryChance(const ForagingSettings& s, int visits)
    {
        if (visits <= 0) return 0.0f;
        return math::lerp(s.memory1, s.memory3, math::saturate((visits - 1) * 0.5f));
    }

    /// Mailleux 2006: im Mittel 0,64 µl nach 1 Tag Hunger und 0,90 µl nach 8 Tagen; am 0,3-µl-Tropfen legen 37 % bzw. 12 %
    /// eine Spur. Beides zusammen ergibt eine schiefe Verteilung (Median 0,42 bzw. 0,70; Streuung 1,0 bzw. 0,72).
    float ForageView::DesiredVolume(float desire, float hunger)
    {
        float h = math::saturate(hunger);
        float v = math::lerp(0.42f, 0.70f, h) * math::exp(desire * math::lerp(1.0f, 0.72f, h));
        return math::clamp(v, 0.1f, 1.8f);
    }

    /// Halb leerer Kropf = noch satt; leerer Kropf = 0,5; dazu leerer eigener Vorrat = 1.
    float ForageView::HungerOf(const AntFood& f, float cropCapacity)
    {
        return math::saturate(0.5f * (1.0f - f.reserve) + 0.5f * (1.0f - math::saturate(f.crop / math::max(1e-3f, 0.5f * cropCapacity))));
    }

    float ForageView::Hunger(int i) const
    {
        return i < food.Length() ? HungerOf(food[i], cropCapacity) : 0.0f;
    }

    float ForageView::SmellAt(float3 p) const
    {
        int x = (int)math::floor(p.x + 0.5f), z = (int)math::floor(p.z + 0.5f);
        if (x < 0 || z < 0 || x >= grid.size.x || z >= grid.size.z) return 0.0f;
        return smell[x + grid.size.x * z];
    }

    float ForageView::ScoutStimulus(int i, const Ant& a) const
    {
        if (a.foodKnown != 0) return 0.0f;
        return math::max(0.05f, math::saturate(minds[i].hungerSeen)) * weather; // auch im satten Nest geht ab und zu eine
    }

    float ForageView::CollectStimulus(int i, const Ant& a) const
    {
        const ForagerMind& m = minds[i];
        // Spur und Heimkehrerinnen wirken nur im hungrigen Nest (Mailleux 2010); wer eine Stelle kennt, geht auch ohne.
        float trail = exitTrail / (exitTrail + s.forkK);
        float signal = math::max(m.excite, trail);
        float own = a.foodKnown != 0 ? 0.25f + 0.75f * m.hungerSeen : 0.0f;
        return math::saturate(math::max(own, signal * m.hungerSeen)) * weather;
    }

    bool ForageView::Start(Ant& a, int i, bool nurse)
    {
        if (nurse) return false;
        float need = DesiredVolume(minds[i].desire, minds[i].hungerSeen);
        float sz = a.size > 0.0f ? a.size : 1.0f;
        if (food[i].crop > 0.4f * math::min(need, cropCapacity * sz * sz * sz)) return false; // hat noch Futter zum Verteilen
        // Schwelle für Außenarbeit: Grundwert 0,5, Altersfaktor fällt von 2 auf 0,5 (80 Tage), Magere gehen eher
        float th = 0.5f * math::lerp(2.0f, 0.5f, math::saturate(bio[i].ageDays / 80.0f)) * (0.8f + 0.4f * math::saturate(bio[i].fat / 8.0f));
        float collect = CollectStimulus(i, a), scout = ScoutStimulus(i, a);
        float st = math::max(collect, scout);
        if (st <= 0.0f) return false;
        float rate = a.foodKnown != 0 ? s.knownRate : s.startRate * (1.0f + 4.0f * minds[i].excite * minds[i].hungerSeen);
        if (a.rng.NextFloat() >= rate * dt * st * st / (st * st + th * th)) return false;
        Begin(a, i);
        return true;
    }

    void ForageView::Begin(Ant& a, int i)
    {
        ForagerMind m = minds[i];
        AntBio b = bio[i];
        a.state = AntState::Forage;
        a.carryTime = 0.0f;
        a.foodTrip = 0;
        m.guide = ForageGuide::None; m.first = ForageGuide::None;
        m.lay = 0; m.drank = 0; m.commit = 0; m.forkCool = 0; m.lost = 0; m.pull = 0.0f; m.source = -1;
        m.encounters = 0.0f;
        m.want = ForageSource::Sugar;
        b.desiredVolume = DesiredVolume(m.desire, m.hungerSeen);
        b.trips += 1.0f;
        minds[i] = m; bio[i] = b;
    }

    int ForageView::WaitDistance(int i, const Ant& a) const
    {
        const ForagerMind& m = minds[i];
        if (m.hungerSeen < s.waitHunger || bio[i].ageDays < 20.0f) return 0;
        return 8 + (int)(math::asuint(a.threshold) % 25u); // jede wartet an ihrer Stelle, 1 bis 3 cm vor dem Ausgang
    }

    int ForageView::SourceNear(float3 p, float reach, byte want) const
    {
        int best = -1;
        float bd = reach;
        for (int k = 0; k < sources.Length(); k++)
        {
            const ForageSource& q = sources[k];
            if (q.radius <= 0.0f || q.amount <= 0.01f || q.kind != want) continue;
            float d = math::length((q.pos - p).xz()) - q.radius;
            if (d < bd) { bd = d; best = k; }
        }
        return best;
    }

    /// Ja oder nein: legt sie auf diesem Weg eine Spur? Alle Einflüsse ändern den Anteil der Legenden, nicht die Stärke.
    bool ForageView::DecideLaying(Ant& a, const ForagerMind& m, const ForageSource& src, float3 at) const
    {
        if (m.satisfied == 0 || src.kind == ForageSource::Water) return false;
        float q = s.layChance;
        if (src.kind == ForageSource::Protein) q *= s.layProtein;
        else q *= math::lerp(s.layPoor, 1.0f, math::saturate(math::log(math::max(1e-4f, src.molar) / 0.1f) / math::log(10.0f)));
        float t = SmellAt(at);
        q *= 1.0f - s.layOnTrail * t / (t + s.forkK);
        q *= math::max(1.0f / 5.6f, math::exp(-s.crowdHalf * m.encounters));
        q *= math::max(0.3f, math::pow(s.layRepeat, math::max(0.0f, m.bout - 1.0f)));
        if (m.recruited != 0) q *= s.layRecruited;
        q *= 1.0f / (1.0f + 0.05f * math::max(0, src.drinkers - 1)); // volle Futterstelle (Wendt 2020; Zahl ist Annahme)
        int col = grid.Column(int3((int)at.x, 0, (int)at.z));
        q *= 0.85f + 0.15f * home[col];                              // auf markiertem Boden mehr (Zahl ist Annahme)
        q *= math::lerp(s.layDark, 1.0f, light);
        return a.rng.NextFloat() < math::saturate(q);
    }

    void ForageView::Update(Ant& a, int i)
    {
        if (!AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) return;
        ForagerMind m = minds[i];
        AntBio b = bio[i];
        if (food[i].role == FoodRole::Drink)
        {
            if (m.drank != 1)
            {
                m.drank = 1;
                m.source = SourceNear(float3(a.cell), 6.0f, m.want);
                m.ev |= ForagerMind::EvVisit;
                minds[i] = m;
            }
            return;
        }
        if (m.drank == 1 && a.foodTrip == 0)
        {
            m.drank = 2;
            float sz = a.size > 0.0f ? a.size : 1.0f;
            float want = math::min(b.desiredVolume, cropCapacity * sz * sz * sz);
            m.satisfied = food[i].crop >= 0.75f * want ? 1 : 0;
            if (m.source >= 0 && m.source < sources.Length())
            {
                const ForageSource& src = sources[m.source];
                int3 at = int3(src.pos);
                bool same = a.foodKnown != 0 && math::cmax(math::abs(at - a.foodMem)) <= 4;
                if (!same) { b.visits = 0; m.bout = 0.0f; m.recruited = m.guide == ForageGuide::Trail ? 1 : 0; }
                a.foodMem = at;
                m.bout += 1.0f;
                // Lernen braucht Licht (Jones 2019)
                if (a.rng.NextFloat() < math::lerp(s.learnDark, 1.0f, light)) { a.foodKnown = 1; if (b.visits < 1000) b.visits++; }
                else if (!same) a.foodKnown = 0;
                b.goal = (byte)(1 + src.item);
                m.lay = DecideLaying(a, m, src, float3(a.cell)) ? 1 : 0;
                m.ev |= m.lay != 0 ? ForagerMind::EvLayHome : ForagerMind::EvNoLay;
            }
            // Wunschvolumen erreicht: heim. Sonst ohne Spur heim oder weitersuchen.
            if (m.satisfied != 0 || a.rng.NextFloat() < 0.5f) a.foodTrip = 1;
            else { m.guide = ForageGuide::Search; m.commit = 0; }
            minds[i] = m; bio[i] = b;
            return;
        }
        if (a.foodKnown != 0 && a.foodTrip == 0 && m.guide == ForageGuide::Memory)
        {
            float3 mem = float3(a.foodMem);
            if (math::length((mem - float3(a.cell)).xz()) <= 4.0f && SourceNear(mem, 4.0f, m.want) < 0)
            {
                // Nichts mehr da: sie verlernt den Ort nach und nach und sucht in der Nähe weiter
                b.visits = b.visits > 2 ? (ushort)(b.visits / 2) : (ushort)0;
                if (b.visits == 0) { a.foodKnown = 0; b.goal = 0; }
                m.guide = ForageGuide::Search; m.commit = 0; m.lay = 0; m.satisfied = 0;
                minds[i] = m; bio[i] = b;
            }
        }
    }

    float ForageView::Speed(int i, const Ant& a) const
    {
        if (a.state != AntState::Forage || a.foodKnown == 0) return 1.0f;
        if (!(minds[i].guide == ForageGuide::Memory || a.foodTrip == 1)) return 1.0f;
        return SmellAt(float3(a.cell)) >= 2.0f ? s.memorySpeed : 1.0f;
    }

    void ForageView::Search(Ant& a, ForagerMind& m, int3 c)
    {
        // Kundschaften: gewundener Weg, alle 1 bis 2 cm eine neue Richtung, an der Scheibe umkehren
        float3 h = float3(a.heading.x, 0.0f, a.heading.z);
        if (math::lengthsq(m.dir) > 0.01f) h = m.dir;
        if (math::lengthsq(h) < 0.01f) h = float3(1.0f, 0.0f, 0.0f);
        float turn = a.rng.NextFloat(-1.0f, 1.0f) + a.rng.NextFloat(-1.0f, 1.0f); // Dreieck-Verteilung
        float3 dir = h;
        for (int t = 0; t < 6; t++)
        {
            float ang = turn * (0.7f + 0.5f * t), sn, cs;
            math::sincos(ang, sn, cs);
            dir = math::normalizesafe(float3(cs * h.x + sn * h.z, 0.0f, -sn * h.x + cs * h.z));
            float3 q = float3(c) + dir * 12.0f;
            if (q.x >= 0.0f && q.z >= 0.0f && q.x < (float)grid.size.x && q.z < (float)grid.size.z) break;
            turn = a.rng.NextFloat(-1.5f, 1.5f);
        }
        m.dir = dir;
        m.pull = 1.2f;
        m.commit = 10 + a.rng.NextInt(0, 12);
    }

    /// Riecht im Umkreis von etwa 1 cm voraus, folgt dem Duft und wählt an Gabelungen nach der Wahlformel.
    bool ForageView::FollowTrail(Ant& a, ForagerMind& m, int3 c, bool atExit)
    {
        constexpr int N = 16;
        float v[N];
        float3 d[N];
        float3 p = float3(c);
        float3 away = p - float3(entrance);
        away.y = 0.0f;
        float fromNest = math::length(away);
        away = math::normalizesafe(away);
        float3 h = math::lengthsq(m.dir) > 0.01f ? m.dir : math::normalizesafe(float3(a.heading.x, 0.0f, a.heading.z));
        for (int k = 0; k < N; k++)
        {
            float sn, cs;
            math::sincos(2.0f * math::PI_F * (float)k / (float)N, sn, cs);
            d[k] = float3(cs, 0.0f, sn);
            v[k] = 0.0f;
            if (!atExit)
            {
                // Die Spur hat keine Richtung; dass sie vom Nest weg soll, weiß sie aus der Wegintegration
                if (fromNest > 8.0f && math::dot(d[k], away) < -0.25f) continue;
                if (math::dot(d[k], h) < -0.2f) continue;
                if (m.forkCool > 0 && math::dot(d[k], h) < 0.5f) continue;
            }
            v[k] = 0.5f * (SmellAt(p + d[k] * 6.0f) + SmellAt(p + d[k] * 12.0f));
        }
        // Spitzen: die beiden stärksten Äste, mindestens 50° auseinander und mit einer Lücke dazwischen
        int b1 = -1, b2 = -1;
        for (int k = 0; k < N; k++) if (v[k] > 0.15f && (b1 < 0 || v[k] > v[b1])) b1 = k;
        if (b1 < 0) return false;
        for (int k = 0; k < N; k++)
        {
            int gap = math::abs(k - b1); gap = math::min(gap, N - gap);
            if (gap < 3 || v[k] <= 0.15f) continue;
            if (v[k] < v[(k + 1) % N] || v[k] < v[(k + N - 1) % N]) continue;
            float low = v[k];
            int step = ((k - b1 + N) % N) == gap ? 1 : N - 1;
            for (int q = b1; q != k; q = (q + step) % N) low = math::min(low, v[q]);
            if (low > 0.6f * v[k]) continue; // dieselbe breite Spur
            if (b2 < 0 || v[k] > v[b2]) b2 = k;
        }
        int pick = b1;
        m.commit = 3;
        if (b2 >= 0 && m.forkCool <= 0)
        {
            if (a.rng.NextFloat() >= ForkChance(s, v[b1], v[b2])) pick = b2;
            m.commit = 8;
            m.forkCool = 40;
            m.ev |= ForagerMind::EvFork;
        }
        // Drehung folgt (links − rechts) / (links + rechts) (Perna 2012)
        float l = v[(pick + 1) % N], r = v[(pick + N - 1) % N];
        float3 side = float3(-d[pick].z, 0.0f, d[pick].x);
        m.dir = math::normalizesafe(d[pick] + side * (0.4f * (l - r) / math::max(1e-3f, l + r + v[pick])));
        m.pull = s.trailPull;
        // Auf schwacher Spur kehren mehr um
        if (!atExit && a.rng.NextFloat() < s.uTurn * s.forkK / (s.forkK + v[pick]))
        {
            a.carryTime = 1e6f; // heim ohne Fund
            m.ev |= ForagerMind::EvUTurn;
        }
        return true;
    }

    void ForageView::ChooseGuide(Ant& a, int i, int3 c)
    {
        ForagerMind m = minds[i];
        int visits = bio[i].visits;
        m.dir = float3::zero();
        m.guide = ForageGuide::Search;
        if (a.foodKnown != 0 && a.rng.NextFloat() < MemoryChance(s, visits))
        {
            m.guide = ForageGuide::Memory;
            // Auch auf dem Hinweg legt sie, wenn der letzte Gang gut war (Beckers 1992)
            int k = SourceNear(float3(a.foodMem), 4.0f, m.want);
            if (m.satisfied != 0 && k >= 0 && DecideLaying(a, m, sources[k], float3(c))) { m.lay = 1; m.ev |= ForagerMind::EvLayOut; }
        }
        else
        {
            if (exitTrail > 0.15f && a.rng.NextFloat() < ForkChance(s, exitTrail, 0.0f) && FollowTrail(a, m, c, true)) m.guide = ForageGuide::Trail;
            if (m.guide == ForageGuide::Search) { m.dir = float3::zero(); m.commit = 0; }
        }
        m.first = m.guide;
        m.ev |= ForagerMind::EvStart;
        minds[i] = m;
    }

    void ForageView::Steer(Ant& a, int i, int3 c, bool returning, bool& nearFood, float3& foodPos)
    {
        nearFood = false;
        if (returning) { minds[i].pull = 0.0f; return; }
        if (minds[i].guide == ForageGuide::None) ChooseGuide(a, i, c);
        ForagerMind m = minds[i];
        // Futter riechen
        int src = m.drank == 2 ? -1 : SourceNear(float3(c), s.smellFood, m.want);
        if (src >= 0)
        {
            foodPos = sources[src].pos;
            float dist = math::max(0.0f, math::length((foodPos - float3(c)).xz()) - sources[src].radius);
            m.dir = math::normalizesafe(float3(foodPos.x - c.x, 0.0f, foodPos.z - c.z));
            m.pull = 1.0f + 3.0f * (1.0f - dist / s.smellFood);
            m.commit = 0;
            nearFood = dist <= 0.0f;
            minds[i] = m;
            return;
        }
        if (m.forkCool > 0) m.forkCool--;
        if (m.guide == ForageGuide::Memory)
        {
            m.dir = math::normalizesafe(float3((float)(a.foodMem.x - c.x), 0.0f, (float)(a.foodMem.z - c.z)));
            m.pull = 2.5f;
        }
        else if (--m.commit <= 0)
        {
            if (m.guide == ForageGuide::Trail)
            {
                if (FollowTrail(a, m, c, false)) m.lost = 0;
                else if (++m.lost >= 4) { m.guide = ForageGuide::Search; m.lost = 0; }
                else m.commit = 3;
            }
            if (m.guide == ForageGuide::Search)
            {
                // Wer beim Suchen auf eine Spur stößt, folgt ihr meist
                float t = SmellAt(float3(c));
                if (t > 0.5f && m.drank == 0 && a.rng.NextFloat() < 0.5f * t / (t + s.forkK) && FollowTrail(a, m, c, false)) m.guide = ForageGuide::Trail;
                else Search(a, m, c);
            }
        }
        minds[i] = m;
    }

    // ======================================================================== Foraging (Felder, nacheinander)

    void Foraging::Init(SimWorld& w)
    {
        Dispose();
        const GridInfo& g = w.Soil.Grid;
        int n = w.Ants.Ants.Length(), cols = g.ColumnCount();
        Minds = NativeArray<ForagerMind>(n);
        for (int i = 0; i < n; i++) Minds[i] = ForagerMind();
        Smell = NativeArray<float>(cols);
        Home = NativeArray<float>(cols);
        smellFast = NativeArray<float>(cols);
        smellSlow = NativeArray<float>(cols);
        rawFast = NativeArray<float>(cols);
        rawSlow = NativeArray<float>(cols);
        Sources = NativeArray<ForageSource>(Habitat::MaxItems);
        Stats = NativeArray<int>(ForageStat::Count);
        cellHunger = NativeArray<float>(w.Ants.CrowdGrid.Count());
        cellCount = NativeArray<int>(w.Ants.CrowdGrid.Count());
        blocksX = g.size.x / 4 + 1;
        blockCount = NativeArray<int>(blocksX * (g.size.z / 4 + 1));
        ExitTrail = 0.0f;
        UpdateSources(w);
    }

    void Foraging::Dispose()
    {
        if (Minds.IsCreated()) Minds.Dispose();
        if (Smell.IsCreated()) Smell.Dispose();
        if (Home.IsCreated()) Home.Dispose();
        if (smellFast.IsCreated()) smellFast.Dispose();
        if (smellSlow.IsCreated()) smellSlow.Dispose();
        if (rawFast.IsCreated()) rawFast.Dispose();
        if (rawSlow.IsCreated()) rawSlow.Dispose();
        if (Sources.IsCreated()) Sources.Dispose();
        if (Stats.IsCreated()) Stats.Dispose();
        if (cellHunger.IsCreated()) cellHunger.Dispose();
        if (cellCount.IsCreated()) cellCount.Dispose();
        if (blockCount.IsCreated()) blockCount.Dispose();
    }

    void Foraging::UpdateSources(SimWorld& w)
    {
        for (int k = 0; k < Sources.Length(); k++) Sources[k].radius = 0.0f;
        int n = 0;
        for (int k = 0; k < w.Habitat.Items.Length() && n < Sources.Length(); k++)
        {
            const HabitatItem& it = w.Habitat.Items[k];
            byte kind;
            if (it.kind == HabitatItem::SugarWater || it.kind == HabitatItem::Plant) kind = ForageSource::Sugar;
            else if (it.kind == HabitatItem::Protein) kind = ForageSource::Protein;
            else if (it.kind == HabitatItem::Water) kind = ForageSource::Water;
            else continue;
            ForageSource& s = Sources[n++];
            s.pos = it.pos; s.radius = math::max(1.0f, math::max(it.half.x, it.half.z) + 1.0f);
            s.amount = it.endless ? 1e6f : it.amount;
            s.molar = it.kind == HabitatItem::Plant ? 0.6f : 1.0f;
            s.kind = kind; s.item = k;
        }
        if (n > 0) return;
        for (int k = 0; k < w.Ants.FoodSources.Length() && n < Sources.Length(); k++)
        {
            ForageSource& s = Sources[n++];
            s.pos = w.Ants.FoodSources[k].xyz(); s.radius = 2.5f; s.amount = w.Ants.FoodSources[k].w;
            s.molar = 1.0f; s.kind = ForageSource::Sugar; s.item = k;
        }
    }

    void Foraging::Deposit(const GridInfo& g, int x, int z, float amount, float longShare)
    {
        if (x < 0 || z < 0 || x >= g.size.x || z >= g.size.z) return;
        int c = x + g.size.x * z;
        rawFast[c] += amount * (1.0f - longShare);
        rawSlow[c] += amount * longShare;
        // Die Fühler riechen über etwa 5 mm Breite: eine Passage durch dieses Fenster zählt 1
        float f = 0.2f * amount * (1.0f - longShare), l = 0.2f * amount * longShare;
        for (int dz = -2; dz <= 2; dz++)
        for (int dx = -2; dx <= 2; dx++)
        {
            int qx = x + dx, qz = z + dz;
            if (qx < 0 || qz < 0 || qx >= g.size.x || qz >= g.size.z) continue;
            int q = qx + g.size.x * qz;
            smellFast[q] += f;
            smellSlow[q] += l;
            Smell[q] += f + l;
        }
    }

    void Foraging::Decay(SimWorld& w, float seconds)
    {
        const ForagingSettings& s = w.Ants.Settings->foraging;
        int3 e = w.Ants.NestEntrance;
        float heat = 1.0f + s.trailHeat * math::max(0.0f, w.Habitat.TemperatureAt(w, e) - 25.0f);
        float f = math::exp(-seconds * heat / math::max(1.0f, s.trailLife));
        float l = math::exp(-seconds * heat / math::max(1.0f, s.trailLongLife));
        for (int c = 0; c < Smell.Length(); c++)
        {
            if (Smell[c] == 0.0f) continue;
            smellFast[c] *= f; smellSlow[c] *= l; rawFast[c] *= f; rawSlow[c] *= l;
            float v = smellFast[c] + smellSlow[c];
            if (v < 0.001f) { smellFast[c] = 0.0f; smellSlow[c] = 0.0f; rawFast[c] = 0.0f; rawSlow[c] = 0.0f; v = 0.0f; }
            Smell[c] = v;
            w.Ants.FoodTrail[c] = rawFast[c] + rawSlow[c]; // für die Duft-Ansicht
        }
    }

    /// Einmal je Sekunde: Wem begegnet sie im Nest, wie hungrig sind die? (Mittel über den 4-mm-Würfel, rund 1 min Gedächtnis)
    void Foraging::Social(SimWorld& w, float seconds)
    {
        const ForagingSettings& s = w.Ants.Settings->foraging;
        const CrowdGrid& cg = w.Ants.CrowdGrid;
        const NativeArray<Ant>& ants = w.Ants.Ants;
        const NativeArray<AntFood>& food = w.Ants.Food;
        int n = math::min(ants.Length(), food.Length());
        for (int i = 1; i < n; i++)
        {
            if (ants[i].state == AntState::Unborn) continue;
            int k = cg.Index(ants[i].cell);
            cellHunger[k] += ForageView::HungerOf(food[i], w.Ants.CropCapacity);
            cellCount[k]++;
        }
        float ex = math::exp(-seconds / math::max(1.0f, s.exciteTime));
        for (int i = 1; i < n; i++)
        {
            ForagerMind& m = Minds[i];
            if (ants[i].state == AntState::Unborn) { m = ForagerMind(); continue; }
            int k = cg.Index(ants[i].cell);
            if (cellCount[k] > 0)
            {
                float seen = cellHunger[k] / cellCount[k];
                float rate = 1.0f - math::exp(-seconds * math::min(4, cellCount[k]) / 120.0f);
                m.hungerSeen += (seen - m.hungerSeen) * rate;
            }
            m.excite *= ex;
        }
        for (int i = 1; i < n; i++)
        {
            if (ants[i].state == AntState::Unborn) continue;
            int k = cg.Index(ants[i].cell);
            cellHunger[k] = 0.0f; cellCount[k] = 0;
        }
        for (int k = 0; k < Sources.Length(); k++) Sources[k].drinkers = 0;
        for (int i = 1; i < n; i++)
            if (food[i].role == FoodRole::Drink && Minds[i].source >= 0 && Minds[i].source < Sources.Length()) Sources[Minds[i].source].drinkers++;
        // Spur am Ausgang: der stärkste Ast im Umkreis von 1 cm
        ExitTrail = 0.0f;
        const GridInfo& g = w.Soil.Grid;
        for (int k = 0; k < 16; k++)
        {
            float sn, cs;
            math::sincos(2.0f * math::PI_F * (float)k / 16.0f, sn, cs);
            int x = w.Ants.NestEntrance.x + (int)math::round(10.0f * cs), z = w.Ants.NestEntrance.z + (int)math::round(10.0f * sn);
            if (x >= 0 && z >= 0 && x < g.size.x && z < g.size.z) ExitTrail = math::max(ExitTrail, Smell[x + g.size.x * z]);
        }
    }

    bool Foraging::NearSource(int3 c) const
    {
        for (int k = 0; k < Sources.Length(); k++)
            if (Sources[k].radius > 0.0f && math::length((Sources[k].pos - float3(c)).xz()) < Sources[k].radius + 5.0f) return true;
        return false;
    }

    /// Jeden Tick: Wer hat sich draußen bewegt? Marken legen, Begegnungen zählen, Heimkehr erkennen.
    void Foraging::Track(SimWorld& w)
    {
        const ForagingSettings& s = w.Ants.Settings->foraging;
        const GridInfo& g = w.Soil.Grid;
        const NativeArray<Ant>& ants = w.Ants.Ants;
        int outside = 0;
        for (int i = 1; i < ants.Length(); i++)
        {
            const Ant& a = ants[i];
            if (a.state == AntState::Unborn) continue;
            ForagerMind& m = Minds[i];
            if (m.desire == 0.0f)
            {
                // persönliches Wunschvolumen: normalverteilt (Box-Muller), fest für dieses Tier
                Random r(math::hash(uint3(w.Seed ^ 0x51ED270Bu, (uint)i, (uint)w.Tick)) | 1u);
                float u1 = math::max(1e-6f, r.NextFloat()), u2 = r.NextFloat();
                m.desire = math::sqrt(-2.0f * math::log(u1)) * math::cos(2.0f * math::PI_F * u2);
                if (m.desire == 0.0f) m.desire = 1e-3f;
                m.last = a.cell;
            }
            if (m.ev != 0)
            {
                if (m.ev & ForagerMind::EvStart)
                {
                    Stats[ForageStat::Trips]++;
                    Stats[m.first == ForageGuide::Memory ? ForageStat::StartMemory : m.first == ForageGuide::Trail ? ForageStat::StartTrail : ForageStat::StartSearch]++;
                }
                if (m.ev & ForagerMind::EvVisit)
                {
                    Stats[ForageStat::Visits]++;
                    Stats[m.guide == ForageGuide::Memory ? ForageStat::ByMemory : m.guide == ForageGuide::Trail ? ForageStat::ByTrail : ForageStat::BySearch]++;
                }
                if (m.ev & ForagerMind::EvLayHome) Stats[ForageStat::LayHome]++;
                if (m.ev & ForagerMind::EvNoLay) Stats[ForageStat::NoLayHome]++;
                if (m.ev & ForagerMind::EvLayOut) Stats[ForageStat::LayOut]++;
                if (m.ev & ForagerMind::EvUTurn) Stats[ForageStat::UTurns]++;
                if (m.ev & ForagerMind::EvFork) Stats[ForageStat::Forks]++;
                m.ev = 0;
            }
            bool forage = a.state == AntState::Forage;
            if (forage) { m.out = 1; outside++; }
            else if (m.out != 0)
            {
                // Heimgekehrt: regt Wartende in der Nähe an, mit oder ohne vorherige Fühlerkontakte (Mailleux 2010)
                m.out = 0;
                if (m.drank == 0) Stats[ForageStat::Failed]++;
                else if (m.satisfied != 0)
                    for (int j = 1; j < ants.Length(); j++)
                    {
                        if (j == i || ants[j].state != AntState::Rest) continue;
                        if (math::cmax(math::abs(ants[j].cell - a.cell)) <= (int)s.exciteRange) Minds[j].excite = math::min(1.0f, Minds[j].excite + 0.3f);
                    }
                m.lay = 0;
            }
            if (!math::any(a.cell != m.last)) continue;
            int3 d = a.cell - m.last;
            int steps = math::max(math::abs(d.x), math::abs(d.z));
            if (steps > 0 && steps < 12 && AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell))
            {
                float mark = 1.0f / math::max(1.0f, s.homeSaturation);
                float amount = 0.0f;
                if (forage && m.lay != 0 && (a.foodTrip == 1 || m.guide == ForageGuide::Memory))
                {
                    // mehr Duft für ferne Quellen und nahe am Futter (Insectes Sociaux 2024; Zahlen sind Annahmen)
                    float far = math::length(float2((a.foodMem - w.Ants.NestEntrance).xz())) * g.cell * 10.0f;
                    float near = math::length(float2((a.foodMem - a.cell).xz()));
                    amount = (1.0f + 0.3f * math::saturate((far - 200.0f) / 800.0f)) * (near < 30.0f ? 1.3f : 1.0f);
                }
                for (int k = 1; k <= steps; k++)
                {
                    int x = m.last.x + (int)math::round((float)(d.x * k) / (float)steps), z = m.last.z + (int)math::round((float)(d.z * k) / (float)steps);
                    int c = x + g.size.x * z;
                    Home[c] = math::min(1.0f, Home[c] + mark);
                    if (amount > 0.0f) { Deposit(g, x, z, amount, s.trailLongShare); w.Ants.FoodTrail[c] = rawFast[c] + rawSlow[c]; }
                }
                m.encounters *= math::exp(-(float)steps * g.cell * 10.0f / 200.0f);
                int block = a.cell.x / 4 + blocksX * (a.cell.z / 4);
                if (block != m.block)
                {
                    if (m.block >= 0) blockCount[m.block]--;
                    // am Tropfen selbst zählt das Gedränge getrennt (ForageSource::drinkers)
                    if (forage && !NearSource(a.cell)) m.encounters += (float)blockCount[block];
                    blockCount[block]++;
                    m.block = block;
                }
            }
            else if (m.block >= 0 && !AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell)) { blockCount[m.block]--; m.block = -1; }
            m.last = a.cell;
        }
        Stats[ForageStat::Outside] = outside;
    }

    void Foraging::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!w.Ants.Settings->foraging.foragingOn || !w.Ants.FoodOn) return;
        if (w.Tick % 20 == 1) { UpdateSources(w); Social(w, 20 * tickSeconds); }
        if (w.Tick % 100 == 0) Decay(w, 100 * tickSeconds);
        Track(w);
    }

    ForageView Foraging::View(SimWorld& w, float tickSeconds) const
    {
        ForageView v;
        v.s = w.Ants.Settings->foraging;
        v.on = (byte)(v.s.foragingOn && w.Ants.FoodOn && Minds.IsCreated() && w.Ants.Food.Length() == Minds.Length() ? 1 : 0);
        if (v.on == 0) return v;
        v.grid = w.Soil.Grid; v.entrance = w.Ants.NestEntrance; v.dt = tickSeconds;
        v.light = w.Clock.DayPhase() < 0.5f ? 1.0f : 0.0f;
        float t = w.Habitat.TemperatureAt(w, w.Ants.NestEntrance);
        // 23 °C am besten, 20 und 26 °C etwas schlechter (Blanchard 2021), Kälte und Hitze stoppen
        v.weather = t < 23.0f ? math::saturate((t - v.s.coldStop) / math::max(0.1f, 23.0f - v.s.coldStop)) : math::saturate((v.s.hotStop - t) / math::max(0.1f, v.s.hotStop - 23.0f));
        v.weather = math::sqrt(v.weather);
        v.exitTrail = ExitTrail; v.cropCapacity = w.Ants.CropCapacity;
        v.heightMap = w.Soil.HeightMap; v.initialHeight = w.Soil.InitialHeight;
        v.smell = Smell; v.home = Home; v.sources = Sources; v.food = w.Ants.Food; v.minds = Minds; v.bio = w.Bio;
        return v;
    }
}
