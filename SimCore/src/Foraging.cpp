#include "antsim/Foraging.h"
#include "antsim/SimWorld.h"
#include <algorithm>
#include <vector>

namespace AntSim
{
    // ======================================================================== ForageView (je Ameise, parallel)

    float ForageView::ForkChance(const ForagingSettings& s, float left, float right)
    {
        float l = (s.forkK + left) * (s.forkK + left), r = (s.forkK + right) * (s.forkK + right);
        return math::clamp(l / math::max(1e-6f, l + r), 1.0f - s.naiveCap, s.naiveCap);
    }

    /// Folgt sie überhaupt einer Spur? Überproportional zur Stärke (Exponent 2 wie an der Gabelung). Darum reicht die Spur
    /// weniger Tiere nicht für eine Massenrekrutierung (Mailleux 2003: erst ab etwa 75 Arbeiterinnen).
    float ForageView::TrailResponse(const ForagingSettings& s, float t) { return t * t / math::max(1e-6f, t * t + s.trailHalf * s.trailHalf); }

    /// Chance, schon am Ausgang der Spur zu folgen. Wen eine Heimkehrerin im hungrigen Nest angeregt hat, sucht gezielt nach ihr
    /// (Mailleux 2010), ebenso, wer sie eben selbst gelegt hat; im satten Nest bleibt es beim Grundwert.
    float ForageView::ExitFollow(const ForagerMind& m) const
    {
        float urge = math::max(m.excite * math::saturate(m.hungerSeen / math::max(0.01f, s.waitHunger)), m.layNext != 0 ? 1.0f : 0.0f);
        float half = math::lerp(s.trailHalf, s.exciteHalf, urge), t2 = exitTrail * exitTrail;
        // Auf eine sehr starke Spur gehen auch nicht angeregte Tiere öfter ein (zusammen rund 77 % in die richtige Richtung, Evison 2008)
        float base = math::lerp(s.trailFollow, s.strongFollow, t2 / math::max(1e-6f, t2 + s.trailStrong * s.trailStrong));
        return math::saturate(math::lerp(base, s.exciteFollow, urge) * math::lerp(s.followDark, 1.0f, light)) * t2 / math::max(1e-6f, t2 + half * half);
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

    float ForageView::SpurnChance(const ForagingSettings& s, float expects, float molar, float leanDays)
    {
        if (expects <= 0.0f || molar <= 0.0f) return 0.0f;
        float contrast = math::saturate(math::log(expects / molar) / math::log(6.0f));
        return s.spurn * contrast * (1.0f - math::saturate((leanDays - 4.0f) / 6.0f)); // wer lange hungert, nimmt alles (Annahme)
    }

    float ForageView::Hunger(int i) const
    {
        return i < food.Length() ? NutritionJob::Hunger(food[i]) : 0.0f;
    }

    float ForageView::SmellAt(float3 p) const
    {
        int x = (int)math::floor(p.x + 0.5f), z = (int)math::floor(p.z + 0.5f);
        if (!grid.ColumnFree(x, z)) return 0.0f;
        return smell[x + grid.size.x * z];
    }

    float ForageView::Taste(const ForageSource& q) const
    {
        if (q.kind != ForageSource::Sugar) return 1.0f;
        return math::saturate(math::log(math::max(1e-4f, q.molar) / 0.1f) / math::log(10.0f));
    }

    /// Belastung je Stunde bei dieser Temperatur: 1 h bei 40 °C = 1, bei 35 °C rund 80-mal weniger (da Silva 2026).
    float ForageView::HeatRate(float t) { return t < 30.0f ? 0.0f : math::exp(0.88f * (math::min(t, 45.0f) - 40.0f)); }
    /// So viel der Sammelbereitschaft bleibt: 10 min bei 40 °C ändern nichts, 1 h kostet 70 % der Besuche.
    float ForageView::HeatWill(float load) { return 1.0f - 0.7f * math::saturate((load - 0.2f) / 0.8f); }

    float ForageView::Desired(const Ant& a, float volume) const
    {
        float sz = a.size > 0.0f ? a.size : 1.0f;
        return math::min(volume, cropMax) * sz * sz * sz;
    }

    bool ForageView::CarriesProtein(int i) const { return i < protein.Length() && protein[i] >= 0.5f * preyLoad; }

    float ForageView::ProteinStimulus(int i) const { return s.seekProtein && !CarriesProtein(i) ? minds[i].proteinSeen : 0.0f; }

    float ForageView::ScoutStimulus(int i, const Ant& a, float protein) const
    {
        if (a.foodKnown != 0) return 0.0f;
        return math::max(math::max(0.05f + s.unrestScout * unrest, protein), math::saturate(minds[i].hungerSeen)) * weather; // auch im satten Nest geht ab und zu eine
    }

    float ForageView::CollectStimulus(int i, const Ant& a, float protein) const
    {
        const ForagerMind& m = minds[i];
        // Spur und Heimkehrerinnen wirken nur im hungrigen Nest (Mailleux 2010); wer eine Stelle kennt, geht auch ohne.
        float trail = TrailResponse(s, exitTrail);
        float signal = math::max(m.excite, trail);
        float own = a.foodKnown != 0 ? s.knownSated + (1.0f - s.knownSated) * math::max(m.hungerSeen, protein) : 0.0f;
        return math::saturate(math::max(own, signal * m.hungerSeen)) * weather;
    }

    bool ForageView::Start(Ant& a, int i, bool nurse)
    {
        float need = DesiredVolume(minds[i].desire, minds[i].hungerSeen);
        bool thirsty = s.seekWater && bio[i].water < s.thirst;
        if (nurse && !(thirsty && bio[i].water < 0.6f * s.thirst)) return false; // Ammen gehen nur bei starkem eigenem Durst hinaus
        bool full = food[i].crop > s.goAgain * Desired(a, need); // hat noch Futter zum Verteilen
        bool fetch = !thirsty && broodDry > 0.05f;
        if (full && !thirsty && !fetch && ProteinStimulus(i) < 0.1f) return false;
        // Schwelle für Außenarbeit: Grundwert 0,5, Altersfaktor fällt von 2 auf 0,5 (80 Tage), Magere gehen eher
        float th = 0.5f * math::lerp(2.0f, 0.5f, math::saturate(bio[i].ageDays / 80.0f)) * (0.8f + 0.4f * math::saturate(bio[i].fat / (8.0f * (a.size > 0.0f ? a.size * a.size * a.size : 1.0f))));
        // Zwei Antriebe: Zucker (Hunger, bekannte Stelle, Spur) und Beute für hungrige Larven. Welcher sie losschickt, bestimmt, was sie holt.
        float prey = ProteinStimulus(i);
        float st = full && !thirsty && !fetch ? 0.0f : math::max(CollectStimulus(i, a, 0.0f), ScoutStimulus(i, a, 0.0f));
        float stPrey = prey > 0.0f ? math::max(CollectStimulus(i, a, prey), ScoutStimulus(i, a, prey)) : 0.0f;
        if (minds[i].called != 0)
        {
            const int k = minds[i].called - 1;
            if (!thirsty && !CarriesProtein(i) && k < sources.Length() && (sources[k].big != 0 || sources[k].treat != 0) && sources[k].radius > 0.0f)
            {
                if (a.rng.NextFloat() >= 0.3f * dt) return false; // gleich, aber nicht alle im selben Augenblick
                Begin(a, i, sources[k].kind == ForageSource::Protein);
                return true;
            }
            ForagerMind m = minds[i]; m.called = 0; minds[i] = m;
        }
        if (thirsty) st = math::max(st, (1.0f - bio[i].water) * weather);
        if (fetch) st = math::max(st, broodDry * weather);
        if (st <= 0.0f && stPrey <= 0.0f) return false;
        float rate = a.foodKnown != 0 || thirsty ? s.knownRate : s.startRate * (1.0f + 4.0f * minds[i].excite * minds[i].hungerSeen);
        // Die Rolle kommt aus der Erfahrung: Wer noch kaum draußen war, gehört zum Innendienst und rückt nur langsam nach (Tempo ist
        // Annahme; es zählt je Kolonietag, damit bei stark geraffter Zeit nicht der Nachwuchs an
        // Sammlerinnen fehlt; dort noch etwas öfter, weil ein einziger Gang schon Tage dauert). Eigener Durst treibt jede hinaus, ebenso im hungrigen Nest eine Heimkehrerin mit Futter.
        // Mit leerem Kropf wird der Innendienst still und spart (Studien-Dokument), statt erschöpft loszuziehen.
        bool open = openAge > 0.0f && a.age >= openAge; // die ältesten 30 %, siehe ColonyYear::SetRoles
        if (!thirsty && !fetch && !open && a.foodKnown == 0 && bio[i].trips <= s.noviceTrips)
            rate *= math::lerp(math::saturate(s.noviceRate * novicePace * math::lerp(s.noviceStill, 1.0f, math::saturate(food[i].crop / 0.08f))), 1.0f, math::saturate(minds[i].excite * minds[i].hungerSeen / math::max(0.01f, s.waitHunger)));
        rate *= HeatWill(minds[i].heat);
        if (!thirsty) rate *= math::lerp(s.nightStart, 1.0f, light);
        // Der Hunger der Larven wächst mit den Kolonietagen: bei stark geraffter Zeit (über Z = 100) bricht sie entsprechend öfter zur Jagd auf
        float go = rate * dt * st * st / (st * st + th * th), hunt = rate * huntPace * math::pow(s.vainHunt, minds[i].vain) * dt * stPrey * stPrey / (stPrey * stPrey + th * th);
        float roll = a.rng.NextFloat();
        if (roll >= math::max(go, hunt)) return false;
        // Nur der Bedarf der Larven zieht sie hinaus: dann sucht sie Beute. Wer Eiweiß liegen lässt (Portha 2004), bleibt im Nest, statt Zucker zu holen
        bool forPrey = roll >= go;
        if (forPrey && a.rng.NextFloat() < s.proteinRefuse * (1.0f - minds[i].proteinSeen)) return false;
        Begin(a, i, forPrey);
        return true;
    }

    void ForageView::SwapPlace(Ant& a, ForagerMind& m, AntBio& b)
    {
        int3 cell = a.foodMem; ushort visits = b.visits; byte goal = a.foodKnown != 0 ? b.goal : (byte)0;
        a.foodMem = m.altMem; b.visits = m.altVisits; b.goal = m.altGoal; a.foodKnown = (byte)(m.altGoal != 0 ? 1 : 0);
        m.altMem = cell; m.altVisits = visits; m.altGoal = goal;
    }

    void ForageView::Begin(Ant& a, int i, bool forPrey)
    {
        ForagerMind m = minds[i];
        AntBio b = bio[i];
        a.state = AntState::Forage;
        a.carryTime = 0.0f;
        a.foodTrip = 0;
        m.guide = ForageGuide::None; m.first = ForageGuide::None;
        m.lay = 0; m.drank = 0; m.commit = 0; m.forkCool = 20; m.pushed = 0; m.lost = 0; m.onTrail = 0; m.spurned = 0; m.aim = 0; m.around = 0; m.beyond = 0; m.linger = 0.0f; m.pull = 0.0f; m.source = -1;
        m.encounters = 0.0f;
        m.visited = 0;
        m.want = ForageSource::Sugar;
        // Durst geht vor; Eiweiß nur, wenn Larven es brauchen (Portha 2004)
        if (s.seekWater && (b.water < s.thirst || (broodDry > 0.05f && a.rng.NextFloat() < broodDry / (broodDry + m.hungerSeen)))) m.want = ForageSource::Water;
        else if (forPrey) m.want = ForageSource::Protein;
        else
        {
            float pro = ProteinStimulus(i) * s.proteinShare, sug = (1.0f - s.proteinShare) * m.hungerSeen;
            if (food[i].crop > s.goAgain * Desired(a, DesiredVolume(m.desire, m.hungerSeen))) sug = 0.0f; // Kropf noch voll
            int k = a.foodKnown != 0 ? SourceAt(b.goal) : -1;
            if (k >= 0) (sources[k].kind == ForageSource::Protein ? pro : sug) *= s.kindLoyal; // bleibt meist bei ihrer Futterart
            if (pro > 0.0f && a.rng.NextFloat() < pro / (pro + sug + 0.02f)) m.want = ForageSource::Protein;
        }
        if (m.called != 0) m.want = sources[m.called - 1].kind;
        // Je Futterart merkt sie sich eine Stelle (Zucker und Beute liegen an verschiedenen Orten; Annahme)
        if (m.want != ForageSource::Water && m.altGoal != 0)
        {
            int k = a.foodKnown != 0 ? SourceAt(b.goal) : -1, o = SourceAt(m.altGoal);
            if (o >= 0 && sources[o].kind == m.want && (k < 0 || sources[k].kind != m.want)) SwapPlace(a, m, b);
        }
        // Melkerinnen bleiben ihren Läusen treu (im hungrigen Nest holt jede, was am meisten bringt; Annahme) und stört nicht, dass Honigtau fader ist als Zuckerwasser
        if (m.milker != 0 && m.want == ForageSource::Sugar && m.hungerSeen < s.waitHunger)
        {
            int k = -1;
            for (int q = 0; q < sources.Length() && k < 0; q++) if (sources[q].plant != 0 && sources[q].radius > 0.0f && sources[q].amount > 0.01f) k = q;
            if (k >= 0 && a.rng.NextFloat() < aphidLoyal)
            {
                a.foodKnown = 1; a.foodMem = int3(sources[k].pos); b.goal = (byte)(1 + sources[k].item);
                b.visits = (ushort)math::max(5, (int)b.visits);
                m.expects = sources[k].molar;
            }
        }
        // Viele Kundschafterinnen lassen Eiweiß liegen und laufen weiter (Portha 2004); je dringender der Bedarf, desto seltener
        int place = a.foodKnown != 0 ? SourceAt(b.goal) : -1;
        m.hunt = (byte)(m.want == ForageSource::Protein ? 1 : 0);
        m.noProtein = (byte)(!forPrey && s.seekProtein && !(place >= 0 && sources[place].kind == ForageSource::Protein) && a.rng.NextFloat() < s.proteinRefuse * (1.0f - m.proteinSeen) ? 1 : 0);
        if (m.called != 0) m.noProtein = 0;
        if (m.noProtein != 0 && m.want == ForageSource::Protein) { m.want = ForageSource::Sugar; m.hunt = 0; }
        b.desiredVolume = DesiredVolume(m.desire, m.called != 0 && sources[m.called - 1].treat != 0 ? 1.0f : m.hungerSeen); // für Honig ist immer noch Platz
        if (m.want != ForageSource::Water) b.trips += 1.0f; // Sammelgänge machen zur Sammlerin, Trinken nicht
        minds[i] = m; bio[i] = b;
    }

    int ForageView::WaitDistance(int i, const Ant& a) const
    {
        const ForagerMind& m = minds[i];
        if (m.hungerSeen < s.waitHunger || bio[i].ageDays < 20.0f) return 0;
        return 8 + (int)(math::asuint(a.threshold) % 25u); // jede wartet an ihrer Stelle, 1 bis 3 cm vor dem Ausgang
    }

    int ForageView::SourceNear(float3 p, float reach, byte want, int skip, int skipPrey) const
    {
        int best = -1;
        float bd = 1e9f;
        for (int k = 0; k < sources.Length(); k++)
        {
            const ForageSource& q = sources[k];
            if (q.radius <= 0.0f || q.amount <= 0.01f || q.kind != want || (skip != 0 && q.item + 1 == skip) || (skipPrey != 0 && k + 1 == skipPrey)) continue;
            if (reach < 1e5f && grid.Zone(p.x) != grid.Zone(q.pos.x)) continue; // durch Glas riecht man nichts
            float d = math::length((q.pos - p).xz()) - q.radius;
            if (d >= reach) continue;
            d += s.avoidBusy * q.drinkers; // freie Stellen lieber als besetzte (Wendt 2020)
            if (d < bd) { bd = d; best = k; }
        }
        return best;
    }

    int ForageView::SourceAt(int goal) const
    {
        for (int k = 0; k < sources.Length(); k++) if (sources[k].radius > 0.0f && sources[k].item + 1 == goal) return k;
        return -1;
    }

    float3 ForageView::Target(const ForageSource& src, int i, int3 c) const
    {
        float bd = 1e9f;
        float3 best = src.pos;
        if (src.plant != 0)
        {
            for (int k = 0; k < aphids.Length(); k++)
            {
                if (aphids[k].alive == 0 || aphids[k].drop < 0.02f) continue;
                // jede hat ihre eigene Vorliebe, damit nicht alle zur selben Laus laufen
                float d = math::length(float3(aphids[k].cell - c)) + 8.0f * (float)(math::hash(uint2((uint)i, (uint)k)) & 255u) / 255.0f;
                if (d < bd) { bd = d; best = float3(aphids[k].cell); }
            }
        }
        return best;
    }

    /// Ja oder nein: legt sie auf diesem Weg eine Spur? Alle Einflüsse ändern den Anteil der Legenden, nicht die Stärke.
    bool ForageView::DecideLaying(Ant& a, const ForagerMind& m, const ForageSource& src, float3 at) const
    {
        if (m.satisfied == 0 || src.kind == ForageSource::Water) return false;
        if (src.kind == ForageSource::Protein && src.amount < 0.5f * preyLoad) return false; // Fliege ganz mitgenommen: dort ist nichts mehr
        // Große Beute kann niemand allein heimtragen: fast jede Finderin legt eine Spur und ruft, bis genug daran sitzen
        if (src.big != 0 && s.bigPrey && s.callGroup > 0.0f) return a.rng.NextFloat() < s.layBigPrey * math::saturate(2.0f - 2.0f * (float)src.drinkers / math::max(1.0f, s.callCrowd));
        if (src.treat != 0 && s.treatGroup > 0.0f) return a.rng.NextFloat() < math::saturate(2.0f - 2.0f * (float)src.drinkers / math::max(60.0f, s.treatShare * (float)minds.Length()));
        float q = s.layChance;
        if (src.kind == ForageSource::Protein) q *= math::lerp(s.layProtein, math::max(s.layProtein, s.layProteinNeed), src.big != 0 && s.bigPrey ? 1.0f : m.proteinSeen); // große Beute: ruft immer Hilfe
        else q *= math::lerp(s.layPoor, 1.0f, Taste(src));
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
            // partner sagt, was sie gerade aufnimmt; ein Schluck nebenbei (Wasser auf dem Weg zum Zucker) zählt nicht als Ziel
            int pt = food[i].partner;
            byte got = pt >= 2000 ? ForageSource::Protein : pt == HabitatItem::Water ? ForageSource::Water : ForageSource::Sugar;
            if (got == ForageSource::Protein && m.want == ForageSource::Sugar && m.drank == 0) m.want = got; // Beute lief ihr über den Weg
            if (got != m.want) return;
            if (m.drank != 1)
            {
                if (got == ForageSource::Water) m.knowsWater = 1;
                m.drank = 1;
                m.source = SourceNear(float3(a.cell), 6.0f, m.want);
                if (m.visited == 0) m.ev |= ForagerMind::EvVisit;
                m.visited = 1;
                minds[i] = m;
            }
            return;
        }
        // An der Läusepflanze: ist lange kein Tropfen für sie da, macht sie den Platz frei
        if (m.drank == 0 && a.foodTrip == 0 && m.want == ForageSource::Sugar && m.milker == 0)
        {
            int k = -1;
            for (int q = 0; q < sources.Length() && k < 0; q++) if (sources[q].plant != 0 && sources[q].radius > 0.0f && math::length((sources[q].pos - float3(a.cell)).xz()) < sources[q].radius + 5.0f) k = q;
            if (k >= 0 && m.spurned != sources[k].item + 1)
            {
                minds[i].linger = m.linger += dt;
                if (m.linger > s.aphidWait * (0.6f + 0.8f * a.threshold))
                {
                    m.linger = 0.0f; m.spurned = (byte)(sources[k].item + 1); m.guide = ForageGuide::Search; m.commit = 0; m.dir = float3::zero();
                    if (food[i].crop >= 0.4f * Desired(a, b.desiredVolume)) a.foodTrip = 1;
                    minds[i] = m;
                    return;
                }
            }
        }
        if (m.drank == 0 && a.foodTrip == 0 && m.want == ForageSource::Sugar && food[i].crop >= FullCrop * Desired(a, b.desiredVolume))
        {
            a.foodTrip = 1; // unterwegs satt geworden (gefüttert): ohne Spur heim
            return;
        }
        if (m.drank == 1 && a.foodTrip == 0 && m.want == ForageSource::Protein && !CarriesProtein(i))
        {
            if (s.bigPrey && m.source >= 0 && m.source < sources.Length() && sources[m.source].big != 0 && a.rng.NextFloat() < s.callPrey)
            {
                // Allein hält sie eine Grille nicht: heim, mit Spur, und Hilfe holen. Die Spur führt die anderen hin
                m.drank = 2; m.satisfied = 1;
                m.lay = DecideLaying(a, m, sources[m.source], float3(a.cell)) ? 1 : 0;
                m.layNext = m.lay;
                m.ev |= m.lay != 0 ? ForagerMind::EvLayHome : ForagerMind::EvNoLay;
                a.foodTrip = 1;
                minds[i] = m;
                return;
            }
            m.drank = 0; m.visited = 0; m.guide = ForageGuide::Search; m.commit = 0; // entwischt: weiter jagen
            minds[i] = m;
            return;
        }
        if (m.drank == 1 && a.foodTrip == 0 && m.spurned != 0 && m.source >= 0 && sources[m.source].item + 1 == m.spurned)
        {
            // Zu fade: kurz gekostet, stehen gelassen, sie sucht weiter. Ihre Erwartung sinkt dabei etwas
            m.expects = Expect(m.expects, sources[m.source].molar, false);
            m.drank = 0; m.lay = 0; m.layNext = 0; m.guide = ForageGuide::Search; m.commit = 0;
            minds[i] = m;
            return;
        }
        if (m.drank == 1 && a.foodTrip == 0)
        {
            m.drank = 2;
            float want = Desired(a, b.desiredVolume);
            m.satisfied = m.want != ForageSource::Sugar || food[i].crop >= 0.75f * want ? 1 : 0;
            if (m.satisfied == 0 && m.source >= 0 && sources[m.source].plant != 0 && sources[m.source].amount > 0.1f)
            {
                m.drank = 0; // ein Tropfen reicht nicht: zur nächsten Laus
                minds[i] = m;
                return;
            }
            if (m.want != ForageSource::Water && m.source >= 0 && m.source < sources.Length())
            {
                const ForageSource& src = sources[m.source];
                int3 at = int3(src.pos);
                if (src.kind == ForageSource::Sugar) m.expects = Expect(m.expects, src.molar, true);
                bool same = a.foodKnown != 0 && math::cmax(math::abs(at - a.foodMem)) <= 4;
                // Deutlich fader als ihre gemerkte Stelle: sie legt keine Spur und behält den alten Ort im Kopf
                int old = a.foodKnown != 0 && !same ? SourceAt(b.goal) : -1;
                if (old >= 0 && sources[old].kind == src.kind && Taste(src) < Taste(sources[old]) - 0.3f)
                {
                    m.lay = 0; m.layNext = 0; m.ev |= ForagerMind::EvNoLay;
                    a.foodTrip = 1;
                    minds[i] = m; bio[i] = b;
                    return;
                }
                if (!same) { m.bout = 0.0f; m.recruited = m.guide == ForageGuide::Trail ? 1 : 0; }
                m.bout += 1.0f;
                // Lernen braucht Licht (Jones 2019). Wer sich die neue Stelle nicht merkt, behält die alte, außer die neue ist deutlich süßer
                if (a.rng.NextFloat() < math::lerp(s.learnDark, 1.0f, light))
                {
                    if (!same)
                    {
                        int k = a.foodKnown != 0 ? SourceAt(b.goal) : -1;
                        if (k >= 0 && sources[k].kind != src.kind) SwapPlace(a, m, b); // die Stelle der anderen Futterart bleibt im Kopf
                        b.visits = 0;
                    }
                    if (b.visits < 1000) b.visits++;
                    a.foodKnown = 1; a.foodMem = at; b.goal = (byte)(1 + src.item);
                }
                else if (old >= 0 && sources[old].kind == src.kind && Taste(src) > Taste(sources[old]) + 0.3f) { a.foodKnown = 0; b.visits = 0; b.goal = 0; }
                m.lay = DecideLaying(a, m, src, float3(a.cell)) ? 1 : 0;
                // Für den nächsten Hinweg entscheidet sie noch einmal: gelegt wird dort etwa gleich oft (29 % der Wege gegen 34 % heim, Beckers 1992)
                m.layNext = m.lay != 0 || DecideLaying(a, m, src, float3(a.cell)) ? 1 : 0;
                m.ev |= m.lay != 0 ? ForagerMind::EvLayHome : ForagerMind::EvNoLay;
            }
            // Wunschvolumen erreicht: heim. Sonst ohne Spur heim oder weitersuchen.
            if (m.satisfied != 0 || a.rng.NextFloat() < 0.5f) a.foodTrip = 1;
            else { m.guide = ForageGuide::Search; m.commit = 0; }
            minds[i] = m; bio[i] = b;
            return;
        }
        if (a.foodKnown != 0 && a.foodTrip == 0 && m.guide == ForageGuide::Memory && m.want != ForageSource::Water)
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
        if (a.state != AntState::Forage || !AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) return 1.0f;
        // Auf vertrautem, von der Kolonie markiertem Boden schneller als auf fremdem (29,9 gegen 24,0 mm/s, Devigne und Detrain 2002)
        float own = s.openSpeed * math::lerp(1.0f, s.homeSpeed, home[grid.Column(a.cell)]);
        if (a.foodKnown == 0 || !(minds[i].guide == ForageGuide::Memory || a.foodTrip == 1)) return own;
        return SmellAt(float3(a.cell)) >= 2.0f ? math::max(own, s.memorySpeed) : own;
    }

    /// Schlauch zum zweiten Terrarium: Neue Öffnungen am Rand werden erkundet. Wer nahe an der Öffnung vorbeikommt, geht
    /// mit Chance tubeCurious hinein (Annahme), im Schlauch läuft sie geradeaus weiter.
    bool ForageView::SearchTube(Ant& a, ForagerMind& m, int3 c) const
    {
        int zone = grid.Zone((float)c.x);
        float3 to;
        if (zone == 1)
        {
            float ahead = math::abs(m.dir.x) > 0.3f ? m.dir.x : a.heading.x;
            to = float3(ahead >= 0.0f ? (float)grid.gapHi + 6.0f : (float)grid.gapLo - 7.0f, 0.0f, (float)grid.tubeZ);
        }
        else
        {
            to = float3(zone == 0 ? (float)grid.gapLo + 4.0f : (float)grid.gapHi - 5.0f, 0.0f, (float)grid.tubeZ);
            float d = math::length(to.xz() - float3(c).xz());
            if (d > s.tubeSense || (zone == 2 && d < 14.0f)) return false; // eben erst herausgekommen
            // Neuland zieht an; drüben erkundet sie erst einmal weiter, statt gleich wieder zurückzulaufen
            if (a.rng.NextFloat() >= s.tubeCurious * (zone == 2 ? 0.05f : 1.0f)) return false;
        }
        m.dir = math::normalizesafe(float3(to.x - c.x, 0.0f, to.z - c.z));
        m.pull = 2.5f;
        m.commit = zone == 1 ? 6 : 12;
        return true;
    }

    void ForageView::Search(Ant& a, ForagerMind& m, int3 c)
    {
        if (grid.Connected() && SearchTube(a, m, c)) return;
        // Kundschaften: gewundener Weg, alle 1 bis 2 cm eine neue Richtung, an der Scheibe umkehren
        float3 h = float3(a.heading.x, 0.0f, a.heading.z);
        if (math::lengthsq(m.dir) > 0.01f) h = m.dir;
        if (math::lengthsq(h) < 0.01f) h = float3(1.0f, 0.0f, 0.0f);
        // Vom Nest weg kürzere Stücke mit stärkeren Knicken, zurück gestreckter (mittlerer Kosinus 0,44 gegen 0,69; bioRxiv 2025.06.25.661660)
        bool back = math::dot(h, float3(doors.Home(grid, c, a.threshold)) - float3(c)) > 0.0f;
        float turn = (a.rng.NextFloat(-1.0f, 1.0f) + a.rng.NextFloat(-1.0f, 1.0f)) * (back ? s.turnBack : s.turnAway); // Dreieck-Verteilung
        float3 dir = h;
        for (int t = 0; t < 6; t++)
        {
            float ang = turn * (0.7f + 0.5f * t), sn, cs;
            math::sincos(ang, sn, cs);
            dir = math::normalizesafe(float3(cs * h.x + sn * h.z, 0.0f, -sn * h.x + cs * h.z));
            float3 q = float3(c) + dir * 12.0f;
            if (q.x >= 0.0f && q.z >= 0.0f && q.x < (float)grid.size.x && q.z < (float)grid.size.z && grid.ColumnFree((int)q.x, (int)q.z)) break;
            turn = a.rng.NextFloat(-1.5f, 1.5f);
        }
        m.dir = dir;
        m.pull = s.searchPull * (back ? 0.85f : 1.0f); // weg: der Knick soll auch wirklich gelaufen werden
        m.commit = (back ? 13 : 9) + a.rng.NextInt(0, 12);
    }

    /// Riecht im Umkreis von etwa 1 cm voraus, folgt dem Duft und wählt an Gabelungen nach der Wahlformel.
    bool ForageView::FollowTrail(Ant& a, ForagerMind& m, int3 c, bool atExit, float3 goal)
    {
        constexpr int N = 16;
        float v[N];
        float3 d[N];
        float3 p = float3(c);
        float3 away = p - float3(doors.Near(grid, c));
        away.y = 0.0f;
        float fromNest = math::length(away);
        away = math::normalizesafe(away);
        float3 h = math::lengthsq(m.dir) > 0.01f ? m.dir : math::normalizesafe(float3(a.heading.x, 0.0f, a.heading.z));
        bool knows = math::lengthsq(goal) > 0.01f; // kennt ihr Ziel (Futterstelle oder Nest): die Spur zeigt nur, wo es langgeht
        for (int k = 0; k < N; k++)
        {
            float sn, cs;
            math::sincos(2.0f * math::PI_F * (float)k / (float)N, sn, cs);
            d[k] = float3(cs, 0.0f, sn);
            v[k] = 0.0f;
            if (knows)
            {
                if (math::dot(d[k], goal) < 0.0f) continue;
                if (m.forkCool > 30 && m.pushed == 0 && math::dot(d[k], h) < 0.5f) continue; // erst in den gewählten Ast hinein, danach der stärksten Spur nach
            }
            else if (!atExit)
            {
                // Die Spur hat keine Richtung; dass sie vom Nest weg soll, weiß sie aus der Wegintegration
                if (fromNest > 8.0f && math::dot(d[k], away) < -0.25f) continue;
                if (math::dot(d[k], h) < -0.2f) continue;
                if (m.forkCool > 30 && m.pushed == 0 && math::dot(d[k], h) < 0.5f) continue; // erst in den gewählten Ast hinein, danach der stärksten Spur nach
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
        if (b2 >= 0 && m.pushed != 0)
        {
            // Zusammenstoß an der Gabel: die Entgegenkommende drängt sie in den anderen Ast (Dussutour 2004)
            bool strong = math::dot(d[b1], h) >= math::dot(d[b2], h);
            pick = strong ? b2 : b1;
            m.pushed = 0;
            m.commit = 8;
            m.forkCool = 40;
        }
        else if (b2 >= 0 && m.forkCool <= 0)
        {
            ForagingSettings f = s;
            if (knows) f.naiveCap = 1.0f; // die Kappung gilt nur für Unerfahrene
            if (a.rng.NextFloat() >= ForkChance(f, v[b1], v[b2])) pick = b2;
            m.commit = 8;
            m.forkCool = 40; // so lange kein neues Losen, sonst häufen sich die Fehlgriffe
            m.ev |= ForagerMind::EvFork;
        }
        // Drehung folgt (links − rechts) / (links + rechts) (Perna 2012)
        float l = v[(pick + 1) % N], r = v[(pick + N - 1) % N];
        float3 side = float3(-d[pick].z, 0.0f, d[pick].x);
        m.dir = math::normalizesafe(d[pick] + side * (0.4f * (l - r) / math::max(1e-3f, l + r + v[pick])));
        m.pull = s.trailPull;
        if (knows) { m.dir = math::normalizesafe(m.dir + 0.4f * goal); return true; }
        // Auf schwacher Spur kehren mehr um
        if (!atExit && a.rng.NextFloat() < s.uTurn * s.forkK / (s.forkK + v[pick]))
        {
            a.carryTime = 1e6f; // heim ohne Fund
            m.ev |= ForagerMind::EvUTurn;
        }
        return true;
    }

    /// Die Spur führt zu ihrer gemerkten Stelle, und die ist fade: Wer heute nicht aus dem Gedächtnis dorthin ging, sucht etwas
    /// Besseres und lässt sich auch von der Spur nicht hinführen (Annahme; Gedächtnis geht vor Duft, Grüter 2011).
    bool ForageView::LeadsToPoor(const Ant& a, int i, int3 c, float3 dir) const
    {
        int k = a.foodKnown != 0 ? SourceAt(bio[i].goal) : -1;
        if (k < 0 || sources[k].kind != ForageSource::Sugar || Taste(sources[k]) >= 0.5f) return false;
        float3 to = float3(grid.Toward(c, float3(a.foodMem))) - float3(c); to.y = 0.0f;
        return math::dot(math::normalizesafe(to), dir) > 0.5f;
    }

    void ForageView::ChooseGuide(Ant& a, int i, int3 c)
    {
        ForagerMind m = minds[i];
        int visits = bio[i].visits;
        m.dir = float3::zero();
        m.guide = ForageGuide::Search;
        if (m.want == ForageSource::Water)
        {
            // Wer schon an der Wasserstelle war, findet sie wieder
            if (m.knowsWater != 0 && a.rng.NextFloat() < s.memory3) m.guide = ForageGuide::Memory;
            m.first = m.guide;
            m.ev |= ForagerMind::EvStart;
            minds[i] = m;
            return;
        }
        int known = a.foodKnown != 0 ? SourceAt(bio[i].goal) : -1;
        if (m.called != 0) m.guide = ForageGuide::Trail; // der frischen Spur der Finderin nach
        else if (a.foodKnown != 0 && (known < 0 || sources[known].kind == m.want) && a.rng.NextFloat() < MemoryChance(s, visits) * (known < 0 ? 1.0f : math::lerp(s.returnPoor, 1.0f, Taste(sources[known]))))
        {
            m.guide = ForageGuide::Memory;
        }
        else
        {
            if (m.want == ForageSource::Sugar && exitTrail > 0.15f && a.rng.NextFloat() < ExitFollow(m) && FollowTrail(a, m, c, true) && !LeadsToPoor(a, i, c, m.dir)) m.guide = ForageGuide::Trail;
            if (m.guide == ForageGuide::Search) { m.dir = float3::zero(); m.commit = 0; }
        }
        // Wer auf dem Heimweg gelegt hat, legt auch auf dem nächsten Hinweg, etwa gleich oft (Beckers 1992)
        if (m.layNext != 0 && m.guide != ForageGuide::Search) { m.lay = 1; m.ev |= ForagerMind::EvLayOut; }
        m.layNext = 0;
        m.first = m.guide;
        m.ev |= ForagerMind::EvStart;
        minds[i] = m;
    }

    /// Liegt ein Stein zwischen ihr und der Beute, läuft sie nicht dauernd dagegen: Kommt sie eine Weile nicht näher, geht sie
    /// außen herum, erst auf der einen, dann weiter auf der anderen Seite. Nach vier Versuchen lässt sie das Tier in Ruhe.
    void ForageView::Detour(ForagerMind& m, int i, int src, float away, float radius, bool big) const
    {
        if (m.aim != src + 1) { m.aim = (byte)(src + 1); m.closest = away; m.stuck = 0; m.detours = 0; m.around = 0; }
        if (away <= radius + 2.5f) { m.around = 0; m.stuck = 0; return; }
        if (m.around > 0)
        {
            const bool left = ((math::hash(uint2((uint)i, (uint)src ^ 0x5D7u)) + m.detours) & 1u) != 0;
            const float3 d = m.dir;
            const float3 side = left ? float3(-d.z, 0.0f, d.x) : float3(d.z, 0.0f, -d.x);
            m.dir = math::normalizesafe(side + d * 0.2f);
            if (--m.around == 0) { m.closest = away; m.stuck = 0; }
            return;
        }
        if (away < m.closest - 0.5f) { m.closest = away; m.stuck = 0; return; }
        if (++m.stuck < s.detourAfter) return;
        m.stuck = 0;
        if (m.detours >= 4) { m.detours = 0; if (!big) m.beyond = (byte)(src + 1); return; }
        m.detours++;
        m.around = s.detourSteps * m.detours;
    }

    void ForageView::Steer(Ant& a, int i, int3 c, bool returning, bool& nearFood, float3& foodPos)
    {
        nearFood = false;
        if (returning)
        {
            // vom Stängel erst hinunter, dann heim
            bool high = c.y > initialHeight[grid.Column(c)] + 3 && c.y > heightMap[grid.Column(c)];
            ForagerMind& r = minds[i];
            if (high) { r.dir = float3(0.0f, -1.0f, 0.0f); r.pull = 3.0f; r.commit = 0; return; }
            if (r.forkCool > 0) r.forkCool--;
            if (r.pushed > 0) r.pushed--;
            if (--r.commit > 0) return;
            // Heim nach Wegintegration, auf einer Spur bleibt sie dabei
            float3 door = grid.Toward(c, float3(doors.Home(grid, c, a.threshold)));
            if (habitat != nullptr) door = habitat->AroundStream(c, door);
            float3 home3 = door - float3(c); home3.y = 0.0f;
            if (math::length(home3) < 8.0f || SmellAt(float3(c)) < 0.5f || !FollowTrail(a, r, c, false, math::normalizesafe(home3))) { r.dir = float3::zero(); r.pull = 0.0f; r.commit = 3; }
            return;
        }
        if (minds[i].guide == ForageGuide::None) ChooseGuide(a, i, c);
        ForagerMind m = minds[i];
        // Unterwegs durstig geworden: erst Wasser suchen
        if (s.seekWater && m.want != ForageSource::Water && m.drank == 0 && bio[i].water < s.thirst)
        {
            m.want = ForageSource::Water; m.commit = 0; m.lay = 0;
            m.guide = m.knowsWater != 0 ? ForageGuide::Memory : ForageGuide::Search;
        }
        // Futter riechen; Wasser verrät sich weiter durch die feuchte Luft (Zahl ist Annahme)
        int src = m.drank == 2 ? -1 : SourceNear(float3(c), m.want == ForageSource::Water ? s.smellWater : m.want == ForageSource::Protein ? s.sensePrey : s.smellFood, m.want, m.spurned, m.beyond);
        if (m.called != 0)
        {
            // Gerufene lassen Fliegen am Wegrand liegen
            const ForageSource& q = sources[m.called - 1];
            src = q.radius > 0.0f && math::length((q.pos - float3(c)).xz()) <= s.sensePrey ? m.called - 1 : -1;
        }
        if (src < 0 && m.drank == 0 && m.guide != ForageGuide::Memory && m.want == ForageSource::Sugar && m.noProtein == 0 && ProteinStimulus(i) > 0.1f)
        {
            // Beute gefunden, und die Larven brauchen sie: mitnehmen
            src = SourceNear(float3(c), s.sensePrey, ForageSource::Protein, 0, m.beyond);
            if (src >= 0) m.want = ForageSource::Protein;
        }
        if (src < 0 && m.drank == 0 && m.guide != ForageGuide::Memory && m.want == ForageSource::Protein && !CarriesProtein(i) && food[i].crop < s.goAgain * Desired(a, bio[i].desiredVolume))
        {
            // Auf Jagd stößt sie auf Zucker und hat noch Platz im Kropf: trinken (sie nimmt, was sie findet)
            src = SourceNear(float3(c), s.smellFood, ForageSource::Sugar, m.spurned);
            if (src >= 0) m.want = ForageSource::Sugar;
        }
        // Wer zu einer bekannten Zuckerstelle unterwegs ist, lässt sich nur manchmal ablenken
        const bool turnsOff = m.guide != ForageGuide::Memory || math::hash(uint2((uint)i ^ 0x6712u, (uint)(bio[i].trips))) % 100u < 40u;
        if (src < 0 && s.bigPrey && m.drank == 0 && turnsOff && m.want == ForageSource::Sugar && !CarriesProtein(i))
        {
            // Große Beute (Grille, Mehlwurm) lassen auch satte Nester nicht liegen
            const int k = SourceNear(float3(c), s.sensePrey, ForageSource::Protein, 0, m.beyond);
            if (k >= 0 && sources[k].big != 0) { src = k; m.want = ForageSource::Protein; m.guide = ForageGuide::Search; }
        }
        if (src >= 0)
        {
            const ForageSource& q = sources[src];
            foodPos = Target(q, i, c);
            if (q.plant != 0 || q.kind == ForageSource::Protein)
            {
                float3 to = foodPos - float3(c);
                float away = math::length((q.pos - float3(c)).xz());
                if (away > q.radius + 1.0f) to.y = 0.0f; // erst zum Stängel, dann hinauf
                m.dir = math::normalizesafe(to);
                m.pull = 4.0f;
                m.commit = 0;
                nearFood = false;
                if (q.kind == ForageSource::Protein && q.plant == 0 && s.detourSteps > 0) Detour(m, i, src, away, q.radius, q.big != 0);
                minds[i] = m;
                return;
            }
            float dist = math::max(0.0f, math::length((foodPos - float3(c)).xz()) - sources[src].radius);
            m.dir = math::normalizesafe(float3(foodPos.x - c.x, 0.0f, foodPos.z - c.z));
            m.pull = 1.0f + 3.0f * math::saturate(1.0f - dist / s.smellFood);
            m.commit = 0;
            nearFood = dist <= 0.0f;
            minds[i] = m;
            return;
        }
        if (m.forkCool > 0) m.forkCool--;
        if (m.pushed > 0) m.pushed--;
        if (m.called != 0 && (m.guide != ForageGuide::Trail || m.drank != 0 || sources[m.called - 1].radius <= 0.0f)) { m.called = 0; m.guide = ForageGuide::Search; m.commit = 0; } // Beute weg oder angekommen
        if (m.called != 0 || m.guide == ForageGuide::Memory)
        {
            float3 to = m.called != 0 ? sources[m.called - 1].pos : float3(a.foodMem);
            if (m.want == ForageSource::Water)
            {
                int k = SourceNear(float3(c), 1e6f, ForageSource::Water);
                if (k >= 0) to = sources[k].pos;
                else { m.knowsWater = 0; m.guide = ForageGuide::Search; m.commit = 0; }
            }
            to = grid.Toward(c, to);
            if (habitat != nullptr) to = habitat->AroundStream(c, to);
            float3 goal = math::normalizesafe(float3(to.x - c.x, 0.0f, to.z - c.z));
            // Gedächtnis plus Spur: Liegt auf dem Weg eine Spur, bleibt sie darauf und wählt auch an Gabelungen nach dem Duft
            if (--m.commit <= 0)
            {
                bool on = (m.want == ForageSource::Sugar || m.called != 0) && math::length(float3(to.x - c.x, 0.0f, to.z - c.z)) > 12.0f && SmellAt(float3(c)) >= 0.5f && FollowTrail(a, m, c, false, goal);
                if (!on) { m.dir = goal; m.pull = 2.5f; m.commit = 3; }
            }
        }
        else
        {
            // Beim Suchen auf eine Spur getreten: Die Fühler melden sie sofort, sie entscheidet hier und nicht erst am nächsten Knick
            if (m.guide == ForageGuide::Search && m.want != ForageSource::Water && m.drank == 0)
            {
                float t = SmellAt(float3(c));
                if (t < 0.5f) m.onTrail = 0;
                else if (m.onTrail == 0 && t > s.noticeTrail) { m.onTrail = 1; m.commit = 0; }
            }
            m.commit--;
        }
        if (m.called == 0 && m.guide != ForageGuide::Memory && m.commit <= 0)
        {
            if (m.guide == ForageGuide::Trail)
            {
                if (FollowTrail(a, m, c, false)) m.lost = 0;
                else if (++m.lost >= 4) { m.guide = ForageGuide::Search; m.lost = 0; }
                else m.commit = 3;
            }
            if (m.guide == ForageGuide::Search)
            {
                // Wer beim Suchen auf eine Spur stößt, folgt ihr meist. Die Spur verrät nicht, ob sie zu Zucker oder Beute führt
                float t = SmellAt(float3(c));
                if (t > 0.5f && m.drank == 0 && m.want != ForageSource::Water && a.rng.NextFloat() < s.searchFollow * TrailResponse(s, t) && FollowTrail(a, m, c, false) && !LeadsToPoor(a, i, c, m.dir)) m.guide = ForageGuide::Trail;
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
        Sources = NativeArray<ForageSource>(Habitat::MaxItems + Habitat::MaxPrey); // hinten: je Futterinsekt ein Platz
        Stats = NativeArray<int>(ForageStat::Count);
        cellHunger = NativeArray<float>(w.Ants.CrowdGrid.Count());
        cellCount = NativeArray<int>(w.Ants.CrowdGrid.Count());
        cellProtein = NativeArray<CellProtein>(w.Ants.CrowdGrid.Count());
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
        if (cellProtein.IsCreated()) cellProtein.Dispose();
        if (blockCount.IsCreated()) blockCount.Dispose();
    }

    void Foraging::UpdateSources(SimWorld& w)
    {
        for (int k = 0; k < Sources.Length(); k++) Sources[k].radius = 0.0f;
        int n = 0;
        for (int k = 0; w.Habitat.On && k < w.Habitat.Items.Length() && n < Sources.Length(); k++)
        {
            const HabitatItem& it = w.Habitat.Items[k];
            byte kind;
            const ForagingSettings& fs = w.Ants.Settings->foraging;
            if (it.kind == HabitatItem::SugarWater || it.kind == HabitatItem::SugarWater2) kind = ForageSource::Sugar;
            else if (it.kind == HabitatItem::Plant && fs.seekAphids) kind = ForageSource::Sugar;
            else if (it.kind == HabitatItem::Water && fs.seekWater) kind = ForageSource::Water;
            else continue;
            ForageSource& s = Sources[n++];
            s.pos = it.pos; s.radius = math::max(1.0f, it.reach);
            s.amount = it.amount;
            s.molar = it.molar;
            s.treat = (byte)(it.kind == HabitatItem::SugarWater && w.Habitat.Treat() ? 1 : 0);
            s.kind = kind; s.item = k; s.plant = (byte)(it.kind == HabitatItem::Plant ? 1 : 0);
            if (s.plant != 0)
            {
                // Es zählen nur Tropfen, die schon groß genug sind, und die Wartenden bekommen die ersten
                float ready = 0.0f;
                for (int q = 0; q < w.Habitat.Aphids.Length(); q++) if (w.Habitat.Aphids[q].alive != 0 && w.Habitat.Aphids[q].drop >= 0.04f) ready += w.Habitat.Aphids[q].drop;
                for (int q = 1; q < w.Ants.Ants.Length() && ready > 0.0f; q++)
                    if (w.Ants.Ants[q].state == AntState::Forage && Minds[q].linger > 0.0f && Minds[q].drank == 0 && !(q < w.Ants.Orders.Length() && w.Ants.Orders[q].kind != OrderKind::None) && math::length((float3(w.Ants.Ants[q].cell) - s.pos).xz()) < s.radius + 5.0f) ready -= 0.1f;
                s.amount = math::max(0.0f, ready);
            }
        }
        UpdatePrey(w);
        if (n > 0 || w.Habitat.On) return;
        for (int k = 0; k < w.Ants.FoodSources.Length() && n < Sources.Length(); k++)
        {
            ForageSource& s = Sources[n++];
            s.pos = w.Ants.FoodSources[k].xyz(); s.radius = 2.5f; s.amount = w.Ants.FoodSources[k].w;
            s.molar = 1.0f; s.kind = ForageSource::Sugar; s.item = k;
        }
    }

    /// Jedes Futterinsekt ist eine eigene, wandernde Quelle (Platz MaxItems + Nummer), jeden Tick neu.
    void Foraging::UpdatePrey(SimWorld& w)
    {
        if (!w.Habitat.On || Sources.Length() < Habitat::MaxItems + w.Habitat.PreyItems.Length()) return;
        const bool seek = w.Ants.Settings->foraging.seekProtein;
        for (int k = 0; k < w.Habitat.PreyItems.Length(); k++)
        {
            const Prey& p = w.Habitat.PreyItems[k];
            ForageSource& s = Sources[Habitat::MaxItems + k];
            // In der Luft unerreichbar; eine Fliege, die schon gepackt ist, braucht keine zweite Jägerin
            if (!seek || p.mg <= 0.0f || p.state == PreyState::Air || (p.kind == PreyKind::FruitFly && p.holders > 0))
            {
                if (p.mg <= 0.0f) s.amount = 0.0f;
                s.radius = 0.0f;
                continue;
            }
            s.pos = float3(p.cell); s.radius = 1.0f; s.amount = p.mg; s.molar = 0.0f;
            s.kind = ForageSource::Protein; s.item = HabitatItem::Protein - 1; s.plant = 0;
            s.big = p.kind != PreyKind::FruitFly ? 1 : 0;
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
            if (!g.ColumnFree(qx, qz)) continue;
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
        if (w.Habitat.On) heat *= math::max(0.2f, 1.0f + s.trailDry * (0.5f - w.Ants.Settings->habitat.airHumidity)); // trockene Luft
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
            cellHunger[k] += NutritionJob::Hunger(food[i]);
            cellCount[k]++;
        }
        float ex = math::exp(-seconds / math::max(1.0f, s.exciteTime));
        float hours = 24.0f * (float)w.Clock.dayStep * seconds / SimWorld::TickSeconds, cool = math::exp(-hours / 168.0f), forget = math::exp(-hours / 24.0f);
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
            m.vain *= forget; // vergebliche Jagden wiegen nach einem Tag kaum noch (Dauer ist Annahme)
            // Hitze wirkt nach (auf der Kolonieuhr), klingt über rund eine Woche ab (Dauer ist Annahme)
            m.heat = m.heat * cool + hours * ForageView::HeatRate(w.Habitat.TemperatureAt(w, ants[i].cell));
        }
        for (int i = 1; i < n; i++)
        {
            if (ants[i].state == AntState::Unborn) continue;
            int k = cg.Index(ants[i].cell);
            cellHunger[k] = 0.0f; cellCount[k] = 0;
        }
        // Trockene Brutkammer (Doc: Wasser holen). Luftfeuchte dort, wo die Königin sitzt.
        BroodDry = s.fetchWater && w.Habitat.On && n > 1 && ants[0].state == AntState::Queen
                       ? math::saturate((s.broodHumid - w.Habitat.HumidityAt(w, ants[0].cell, false)) / math::max(0.05f, s.broodHumid - 0.4f)) : 0.0f;
        LocalProtein(w, seconds);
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

    void Foraging::WetBroodRoom(SimWorld& w, float ul)
    {
        const GridInfo& g = w.Soil.Grid;
        float4 ch = w.Ants.Chambers[0], sh = w.Ants.ChamberShape[0];
        if (ch.w <= 0.0f) return;
        int3 lo, hi;
        ChamberUtil::Bounds(g, ch, sh, lo, hi);
        lo = math::max(lo - 1, int3(0, 0, 0)); hi = math::min(hi + 1, g.size - 1);
        std::vector<std::pair<float, int>> walls;
        for (int z = lo.z; z <= hi.z; z++) for (int y = lo.y; y <= hi.y; y++) for (int x = lo.x; x <= hi.x; x++)
        {
            int k = g.Index(x, y, z);
            if (w.Soil.Cells[k] != CellType::Soil || w.Soil.Moisture[k] >= WallWet) continue;
            static const int3 dirs[6] = { int3(1, 0, 0), int3(-1, 0, 0), int3(0, 1, 0), int3(0, -1, 0), int3(0, 0, 1), int3(0, 0, -1) };
            for (const int3& d : dirs)
            {
                int3 q = int3(x, y, z) + d;
                if (g.InBounds(q) && w.Soil.Cells[g.Index(q)] == CellType::Air) { walls.push_back({w.Soil.Moisture[k], k}); break; }
            }
        }
        std::sort(walls.begin(), walls.end());
        // Wasser je Zelle bei Feuchte 1: gesättigter Sand hält rund 0,4 mm³ je mm³ Boden
        float cellUl = 0.4f * math::pow(g.cell * 10.0f, 3.0f);
        for (auto& c : walls)
        {
            float add = math::min(WallWet - c.first, ul / cellUl);
            if (add <= 0.0f) break;
            w.Soil.Moisten(g.Coord(c.second), add);
            ul -= add * cellUl;
        }
        Stats[ForageStat::WaterLoads]++;
    }

    /// Eiweißbedarf, wie ihn jede an ihrem Ort erfährt: bei den Larven aus deren Hunger (und dem der Königin), sonst über die
    /// Futterkette von denen, die ihr begegnen. Tragen die Nestgenossinnen dort noch Eiweiß im Kropf, sinkt der Reiz (Annahme).
    /// Niemand kennt den Vorrat des ganzen Nests; ProteinNeed ist nur noch das Mittel für die Anzeige.
    void Foraging::LocalProtein(SimWorld& w, float seconds)
    {
        const ForagingSettings& s = w.Ants.Settings->foraging;
        const CrowdGrid& cg = w.Ants.CrowdGrid;
        const NativeArray<Ant>& ants = w.Ants.Ants;
        const NativeArray<float>& pr = w.Motion.Food.Protein;
        const NativeArray<float>& lf = w.Motion.Food.LarvaFood;
        int n = math::min(ants.Length(), pr.Length());
        float days = (float)w.Clock.dayStep * seconds / SimWorld::TickSeconds;
        for (int b = 0; b < w.Ants.BroodItems.Length() && b < lf.Length(); b++)
        {
            if (w.Ants.BroodItems[b].stage != Brood::Larva) continue;
            CellProtein& q = cellProtein[cg.Index(w.Ants.BroodItems[b].cell)];
            q.larvaNeed += math::saturate(1.0f - lf[b]); q.larvae++;
        }
        for (int i = 0; i < n; i++)
        {
            if (ants[i].state == AntState::Unborn) continue;
            CellProtein& q = cellProtein[cg.Index(ants[i].cell)];
            if (ants[i].state == AntState::Queen) { q.queenNeed = math::saturate(1.5f * (1.0f - w.Motion.Food.ProteinLevel(i, true)) - 0.5f); continue; }
            q.told += Minds[i].proteinSeen; q.carried += pr[i]; q.ants++;
            // Gibt es nur Beute, verbrennen Hungernde ihr Eiweiß (Nutrition): dann holen sie sie auch für die Erwachsenen. Erst wer
            // leanDays Tage lang keinen Zucker bekam, ruft danach; vorher sucht ein hungriges Nest Zucker (Annahme)
            float sz = ants[i].size > 0.0f ? ants[i].size : 1.0f;
            if (i < w.Bio.Length() && w.Bio[i].fat < s.leanFat * sz * sz * sz && w.Ants.Food[i].crop < 0.05f) Minds[i].lean += days;
            else Minds[i].lean = 0.0f;
            if (Minds[i].lean > s.leanDays) q.lean++;
        }
        float old = math::exp(-seconds / math::max(1.0f, s.proteinMemory));
        float sum = 0.0f; int count = 0;
        for (int i = 1; i < n; i++)
        {
            if (ants[i].state == AntState::Unborn) continue;
            const CellProtein& q = cellProtein[cg.Index(ants[i].cell)];
            ForagerMind& m = Minds[i];
            float seen = -1.0f;
            if (q.larvae > 0 || q.queenNeed > 0.0f)
                seen = math::max(q.larvae > 0 ? math::saturate(2.0f * q.larvaNeed / q.larvae) : 0.0f, q.queenNeed)
                     * (1.0f - math::saturate(q.carried / q.ants / math::max(1e-3f, s.proteinStock)));
            else if (q.ants > 1) seen = (q.told - m.proteinSeen) / (q.ants - 1);
            if (q.lean > 0) seen = math::max(seen, math::saturate(2.0f * (float)q.lean / (float)q.ants));
            if (seen >= 0.0f) m.proteinSeen += (seen - m.proteinSeen) * (1.0f - math::exp(-seconds * math::min(4, q.ants) / 120.0f));
            m.proteinSeen *= old; // Gehörtes veraltet, sonst kreist es ohne Larven ewig weiter
            sum += m.proteinSeen; count++;
        }
        ProteinNeed = count > 0 ? sum / count : 0.0f;
        for (int b = 0; b < w.Ants.BroodItems.Length() && b < lf.Length(); b++)
            if (w.Ants.BroodItems[b].stage == Brood::Larva) cellProtein[cg.Index(w.Ants.BroodItems[b].cell)] = CellProtein();
        for (int i = 0; i < n; i++) if (ants[i].state != AntState::Unborn) cellProtein[cg.Index(ants[i].cell)] = CellProtein();
    }

    bool Foraging::NearSource(int3 c) const
    {
        for (int k = 0; k < Sources.Length(); k++)
            if (Sources[k].radius > 0.0f && math::length((Sources[k].pos - float3(c)).xz()) < Sources[k].radius + 5.0f) return true;
        return false;
    }

    /// Jeden Tick: Wer hat sich draußen bewegt? Marken legen, Begegnungen zählen, Heimkehr erkennen.
    void Foraging::Collect(const SimWorld& w)
    {
        const NativeArray<Ant>& ants = w.Ants.Ants;
        trackList.clear();
        collected = w.Ants.Settings->foraging.foragingOn && Minds.IsCreated() && Minds.Length() == ants.Length();
        if (!collected || w.Tick % 20 == 1) return;
        for (int i = 1; i < ants.Length(); i++)
        {
            const Ant& a = ants[i];
            if (a.state == AntState::Unborn) continue;
            const ForagerMind& m = Minds[i];
            // Bei allen anderen ändert Track nichts
            if (a.state == AntState::Forage || m.desire == 0.0f || m.ev != 0 || m.out != 0 || m.block >= 0 || math::any(a.cell != m.last)) trackList.push_back(i);
        }
    }

    void Foraging::Track(SimWorld& w)
    {
        const ForagingSettings& s = w.Ants.Settings->foraging;
        const GridInfo& g = w.Soil.Grid;
        const NativeArray<Ant>& ants = w.Ants.Ants;
        int outside = 0, guests = -1;
        // Social fasst alle Tiere an, dann gilt die Liste nicht
        const bool listed = collected && w.Tick % 20 != 1;
        const int count = listed ? (int)trackList.size() : ants.Length() - 1;
        for (int at = 0; at < count; at++)
        {
            const int i = listed ? trackList[(size_t)at] : at + 1;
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
                    if (m.want == ForageSource::Water) Stats[ForageStat::VisitWater]++;
                    else if (m.want == ForageSource::Protein) Stats[ForageStat::VisitProtein]++;
                    else if (m.source >= 0 && Sources[m.source].plant != 0) Stats[ForageStat::VisitPlant]++;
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
            else if (m.out != 0 && !(a.state == AntState::Carry && i < w.Ants.Orders.Length() && w.Ants.Orders[i].kind == OrderKind::Tend)) // wer am Erdmantel baut, ist noch draußen
            {
                // Heimgekehrt: regt Wartende in der Nähe an, mit oder ohne vorherige Fühlerkontakte (Mailleux 2010)
                m.out = 0;
                // Wer vergeblich jagte, geht seltener wieder jagen, ein Fund macht das wett (Ravary 2007)
                if (m.drank != 0 && m.want == ForageSource::Protein) m.vain = 0.0f;
                else if (m.hunt != 0) m.vain += 1.0f;
                m.hunt = 0; m.called = 0;
                const bool feast = m.drank != 0 && m.lay != 0 && m.want == ForageSource::Sugar && m.source >= 0 && m.source < Sources.Length() && Sources[m.source].treat != 0;
                if (feast || (m.drank != 0 && m.lay != 0 && m.want == ForageSource::Protein && s.bigPrey && m.source >= 0 && m.source < Sources.Length() && Sources[m.source].big != 0 && Sources[m.source].amount > 1.0f))
                {
                    if (feast && guests < 0) // so viele sind schon auf dem Weg zum Tropfen, trinken oder kommen zurück
                    {
                        guests = 0;
                        for (int q = 1; q < ants.Length(); q++) if (Minds[q].called != 0 || (ants[q].state == AntState::Forage && Minds[q].want == ForageSource::Sugar && Minds[q].guide != ForageGuide::Search)) guests++;
                    }
                    // Große Beute oder frischer Honig: sie rüttelt die Nächsten auf, und die laufen ihrer Spur nach
                    int left = (int)math::round((feast ? s.treatGroup : s.callGroup) * math::saturate(1.0f - (float)(feast ? guests : Sources[m.source].drinkers) / math::max(1.0f, feast ? math::max(60.0f, s.treatShare * (float)w.Ants.ActiveAnts()) : s.callCrowd)));
                    if (feast) guests += left;
                    for (int j = 1; j < ants.Length() && left > 0; j++)
                    {
                        const int q = 1 + (j + i) % (ants.Length() - 1); // nicht immer dieselben
                        if (q == i || ants[q].state != AntState::Rest || Minds[q].called != 0 || (q < w.Ants.TaskState.Length() && w.Ants.TaskState[q].task != Task::Rest)) continue; // nur Müßige
                        if (feast && w.Ants.Food[q].crop > s.goAgain * math::min(ForageView::DesiredVolume(Minds[q].desire, 1.0f), w.Motion.Food.Settings != nullptr ? w.Motion.Food.Settings->cropMax : 1e9f) * ants[q].size * ants[q].size * ants[q].size) continue; // satt: da passt kein Honig mehr hinein
                        if (math::cmax(math::abs(ants[q].cell - a.cell)) > (int)s.callRange) continue;
                        Minds[q].called = (byte)(m.source + 1); left--;
                    }
                }
                if (m.drank != 0 && m.want == ForageSource::Water && BroodDry > 0.0f) WetBroodRoom(w, s.broodWater * math::max(1.0f, w.Clock.timeLapse));
                if (m.drank == 0) Stats[ForageStat::Failed]++;
                else if (m.satisfied != 0 && m.want != ForageSource::Water) // wer nur getrunken hat, wirbt nicht
                    for (int j = 1; j < ants.Length(); j++)
                    {
                        if (j == i || ants[j].state != AntState::Rest) continue;
                        if (math::cmax(math::abs(ants[j].cell - a.cell)) <= (int)s.exciteRange) Minds[j].excite = math::min(1.0f, Minds[j].excite + 0.3f);
                    }
                m.lay = 0;
            }
            // Begegnungen auf der Straße zählen nur unter Sammlerinnen (Czaczkes 2013), nicht mit Tieren, die vor dem Nest warten
            if (!forage && m.block >= 0) { blockCount[m.block]--; m.block = -1; }
            if (!math::any(a.cell != m.last)) continue;
            int3 d = a.cell - m.last;
            int steps = math::max(math::abs(d.x), math::abs(d.z));
            if (steps > 0 && steps < 12 && AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell))
            {
                float mark = 1.0f / math::max(1.0f, s.homeSaturation);
                float amount = 0.0f;
                if (forage && m.lay != 0 && (a.foodTrip == 1 || m.guide != ForageGuide::Search))
                {
                    // mehr Duft für ferne Quellen und nahe am Futter (Insectes Sociaux 2024; Zahlen sind Annahmen)
                    float3 at = m.source >= 0 && m.source < Sources.Length() ? Sources[m.source].pos : float3(a.foodMem);
                    float far = math::length(float2((at - float3(w.Ants.NestEntrance)).xz())) * g.cell * 10.0f;
                    float near = math::length(float2((at - float3(a.cell)).xz()));
                    amount = math::max(0.5f, math::pow(s.layWeaker, math::max(0.0f, m.bout - 1.0f))) * (1.0f + 0.3f * math::saturate((far - 200.0f) / 800.0f)) * (near < 30.0f ? 1.3f : 1.0f);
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
                if (forage && block != m.block)
                {
                    if (m.block >= 0) blockCount[m.block]--;
                    // am Tropfen selbst zählt das Gedränge getrennt (ForageSource::drinkers)
                    if (!NearSource(a.cell)) m.encounters += (float)blockCount[block];
                    blockCount[block]++;
                    m.block = block;
                }
            }
            else if (m.block >= 0 && !AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, a.cell)) { blockCount[m.block]--; m.block = -1; }
            m.last = a.cell;
        }
        Stats[ForageStat::Outside] = outside;
        collected = false;
    }

    void Foraging::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!w.Ants.Settings->foraging.foragingOn || !w.Ants.FoodOn) return;
        double t0 = Jobs::Profile ? Jobs::NowMs() : 0.0;
        if (w.Tick % 20 == 1) { UpdateSources(w); Social(w, 20 * tickSeconds); }
        else UpdatePrey(w);
        w.Habitat.PreyWanted = ProteinNeed;
        if (w.Tick % 100 == 0) Decay(w, 100 * tickSeconds);
        Track(w);
        if (Jobs::Profile) Jobs::AddTime("Foraging", Jobs::NowMs() - t0);
    }

    ForageView Foraging::View(SimWorld& w, float tickSeconds) const
    {
        ForageView v;
        v.s = w.Ants.Settings->foraging;
        v.on = (byte)(v.s.foragingOn && w.Ants.FoodOn && Minds.IsCreated() && w.Ants.Food.Length() == Minds.Length() ? 1 : 0);
        if (v.on == 0) return v;
        if (w.Habitat.HasStream()) v.habitat = &w.Habitat;
        v.grid = w.Soil.Grid; v.doors = w.Ants.Doors(); v.dt = tickSeconds;
        v.light = w.Habitat.On ? w.Habitat.LampOn() : w.Clock.DayPhase() < 0.5f ? 1.0f : 0.0f;
        v.unrest = w.Unrest();
        float t = w.Habitat.TemperatureAt(w, w.Ants.NestEntrance);
        // 23 °C am besten, 20 und 26 °C etwas schlechter (Blanchard 2021), Kälte und Hitze stoppen
        v.weather = t < 23.0f ? math::saturate((t - v.s.coldStop) / math::max(0.1f, 23.0f - v.s.coldStop)) : math::saturate((v.s.hotStop - t) / math::max(0.1f, v.s.hotStop - 23.0f));
        v.weather = math::sqrt(v.weather);
        v.aphids = w.Habitat.Aphids; v.prey = w.Habitat.PreyItems;
        v.exitTrail = ExitTrail;
        v.huntPace = math::max(1.0f, (float)(w.Clock.dayStep / SimWorld::TickSeconds * 864.0)); v.novicePace = math::pow(math::max(1.0f, w.Clock.dayStep / SimWorld::TickSeconds * 864.0f), 1.5f); v.broodDry = BroodDry;
        v.openAge = w.Year.On && w.Year.ForagersMissing(w) ? w.Ants.p.foragerAge : 0.0f;
        if (w.Motion.Food.Settings != nullptr) { v.cropMax = w.Motion.Food.Settings->cropMax; v.preyLoad = w.Motion.Food.Settings->preyLoad; }
        v.protein = w.Motion.Food.Protein;
        v.heightMap = w.Soil.HeightMap; v.initialHeight = w.Soil.InitialHeight;
        v.smell = Smell; v.home = Home; v.sources = Sources; v.aphidLoyal = w.Habitat.On ? w.Ants.Settings->habitat.aphidLoyal : 0.0f; v.food = w.Ants.Food; v.minds = Minds; v.bio = w.Bio;
        return v;
    }
}
