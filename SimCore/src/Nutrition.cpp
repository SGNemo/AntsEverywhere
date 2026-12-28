// Gegenstück zu Assets/AntSim/Runtime/Nutrition.cs (Namen 1:1, bitgleich). Beschreibung siehe Nutrition.h.
#include "antsim/Nutrition.h"
#include "antsim/AntMotion.h"
#include "antsim/TaskAlloc.h"
#include "antsim/AntSystem.h"
#include "antsim/SoilSystem.h"
#include "antsim/AntJobs.h"
#include "antsim/SimWorld.h"
#include "antsim/Habitat.h"

namespace AntSim
{
    FoodParams FoodParams::From(const FoodSettings* s)
    {
        FoodParams r;
        r.enabled = (byte)(s->enabled ? 1 : 0);
        r.cropCapacity = math::max(0.01f, s->cropCapacity); r.drinkRate = math::max(1e-4f, s->drinkRate); r.shareRate = math::max(1e-4f, s->shareRate);
        r.minShareTime = math::max(0.0f, s->minShareTime); r.hungerTime = math::max(1.0f, s->hungerTime); r.queenHungerTime = math::max(1.0f, s->queenHungerTime);
        r.digestRate = math::max(0.0f, s->digestRate); r.ownNeed = math::max(0.01f, s->ownNeed);
        r.begThreshold = math::saturate(s->begThreshold); r.solicitRate = math::max(0.0f, s->solicitRate);
        r.giveSpread = math::max(0.0f, s->giveSpread); r.giveKeep = math::saturate(s->giveKeep); r.giveEase = math::max(0.01f, s->giveEase); r.begFed = math::saturate(s->begFed); r.giveFed = math::saturate(s->giveFed); r.giveStarved = math::saturate(s->giveStarved);
        r.larvaHungerTime = math::max(1.0f, s->larvaHungerTime); r.larvaMeal = math::max(0.001f, s->larvaMeal); r.larvaNeed = math::max(0.001f, s->larvaNeed);
        r.larvaFeedTime = math::max(0.5f, s->larvaFeedTime); r.larvaFeedRate = math::max(0.0f, s->larvaFeedRate); r.starveSlow = math::saturate(s->starveSlow);
        r.sourceVolume = math::max(0.0f, s->sourceVolume); r.refillTime = math::max(1.0f, s->refillTime); r.sourceRadius = math::max(0.5f, s->sourceRadius);
        r.groomRate = math::max(0.0f, s->allogroomRate); r.groomTime = math::max(0.5f, s->allogroomTime); r.groomSpread = math::max(0.0f, s->allogroomSpread); r.groomMax = math::max(1.0f, s->allogroomMax);
        r.contactCells = math::max(1.0f, s->contactCells);
        r.sourcePos = math::saturate(float2(s->sourceX, s->sourceZ));
        r.bioOn = (byte)(s->bioOn ? 1 : 0);
        r.cropMax = math::max(0.05f, s->cropMax); r.refVolume = math::clamp(s->refVolume, 0.05f, r.cropMax);
        r.sugarEnergy = math::max(0.01f, s->sugarEnergy); r.restPower = math::max(0.0f, s->restPower); r.walkFactor = math::max(1.0f, s->walkFactor); r.walkDuty = math::saturate(s->walkDuty);
        r.metabQ10 = math::max(1.0f, s->metabQ10); r.emptyThrottle = math::saturate(s->emptyThrottle);
        r.fatOldAge = s->fatOldAge; r.insideTrips = math::max(0.0f, s->insideTrips); r.waterLoad = math::saturate(s->waterLoad); r.proteinEnergy = math::max(0.0f, s->proteinEnergy); r.waterQ10 = math::max(1.0f, s->waterQ10); r.soilWetHum = s->soilWetHum; r.soilDrink = math::max(0.0f, s->soilDrink); r.soilDrinkTo = math::saturate(s->soilDrinkTo);
        r.fatInside = math::max(0.01f, s->fatInside); r.fatForager = math::max(0.01f, s->fatForager); r.fatGain = math::max(0.0f, s->fatGain); r.fatShed = math::max(0.0f, s->fatShed);
        r.dryDays = math::max(0.01f, s->dryDays); r.nestDays = math::max(r.dryDays, s->nestDays);
        r.airDry = math::saturate(s->airDry); r.airHumid = math::max(r.airDry + 0.01f, s->airHumid); r.waterPerUl = math::max(0.01f, s->waterPerUl); r.cropDrink = math::max(0.0f, s->cropDrink);
        r.preyLoad = math::max(0.001f, s->preyLoad); r.preyTime = math::max(0.5f, s->preyTime); r.bigPreyTime = math::max(0.5f, s->bigPreyTime); r.preyChew = math::max(0.0f, s->preyChew); r.tapTime = math::max(0.5f, s->tapTime);
        r.larvaDays = math::max(0.01f, s->larvaDays); r.larvaProtein = math::max(1e-4f, s->larvaProtein); r.larvaBite = math::max(1e-5f, s->larvaBite);
        r.larvaSip = math::max(1e-5f, s->larvaSip); r.larvaFeedBio = math::max(0.5f, s->larvaFeedBio); r.lickTime = math::max(1.0f, s->lickTime); r.queenLickRate = math::max(0.0f, s->queenLickRate); r.larvaSugarShare = math::saturate(s->larvaSugarShare);
        r.queenProteinFull = math::max(0.01f, s->queenProteinFull); r.queenProteinUse = math::max(0.0f, s->queenProteinUse); r.queenFoundingUse = math::max(0.0f, s->queenFoundingUse);
        r.pupaFluidFrom = math::saturate(s->pupaFluidFrom); r.pupaFluid = math::max(0.0f, s->pupaFluid);
        r.pupaFluidProtein = math::max(0.0f, s->pupaFluidProtein); r.pupaFluidRate = math::max(0.0f, s->pupaFluidRate);
        return r;
    }

    // ===================================================================================================== NutritionJob

    void NutritionJob::Execute()
    {
        int n = ants.Length();
        UpdateSource();

        // ---- Stoffwechsel: Vorrat sinkt, aus dem Kropf nachfüllen; Larven werden hungrig ----------------
        // Stoffwechsel je Ameise (Wärme, Feuchte, Kropf, Fett) ist unabhängig: auf alle Kerne verteilen. Metabolize
        // schreibt nur food/bio/protein der eigenen Ameise; die Summe unten läuft wie bisher der Reihe nach.
        const bool bioOn = BioOn();
        // Wer gerade etwas tut (füttern, trinken, putzen) oder noch nicht geschlüpft ist, als ein Byte je Tier: die Schleifen
        // danach laufen auf einem Kern und müssten sonst jedes Tier neu aus dem Speicher der anderen Kerne holen.
        // 0 = nichts zu tun, 1 = Handlung läuft (oder ungeprüft), 2 = nicht geschlüpft
        static thread_local std::vector<byte> busyList;
        busyList.assign((size_t)n, 1);
        byte* busy = busyList.data();
        if (bioOn)
        {
            auto metab = [this, busy](int begin, int end) {
                for (int i = begin; i < end; i++)
                {
                    Ant a = ants[i];
                    if (a.state == AntState::Unborn) { busy[i] = 2; continue; }
                    AntFood f = food[i];
                    Metabolize(i, a, f);
                    f.cooldown -= dt;
                    food[i] = f;
                    busy[i] = (byte)(f.role != FoodRole::None ? 1 : 0);
                }
            };
            if (Jobs::Parallel && n >= 256) Jobs::ParallelBeside(n, 64, metab, *beside);
            else { for (const auto& task : *beside) task(); metab(0, n); }
        }
        else for (const auto& task : *beside) task();
        for (int i = 0; i < n; i++)
        {
            if (bioOn && busy[i] != 2) continue;
            Ant a = ants[i];
            AntFood f = food[i];
            if (a.state == AntState::Unborn)
            {
                if ((f.role == FoodRole::FeedLarva || f.role == FoodRole::PupaFluid) && f.partner >= 0 && f.partner < tender.Length() && tender[f.partner] == i) tender[f.partner] = -1;
                if (f.alive != 0 || f.role != FoodRole::None) { f = Fresh(f); }
                food[i] = f;
                continue;
            }
            bool queen = a.state == AntState::Queen;
            f.alive = 1;
            float cap = Capacity(a);
            float activity = queen ? 1.0f : 0.6f + 0.4f * math::saturate(gait[i].speed);
            f.reserve = math::max(0.0f, f.reserve - dt * activity / (queen ? p.queenHungerTime : p.hungerTime));
            if (f.reserve < 1.0f && f.crop > 0.0f)
            {
                float need = (1.0f - f.reserve) * p.ownNeed * cap;
                float take = math::min(math::min(f.crop, p.digestRate * cap * dt), need);
                f.crop -= take;
                f.reserve = math::min(1.0f, f.reserve + take / (p.ownNeed * cap));
            }
            f.cooldown -= dt;
            food[i] = f;
        }
        if (BioOn()) LarvaHunger();
        else for (int b = 0; b < brood.Length(); b++)
        {
            if (brood[b].stage != Brood::Larva) { larvaFood[b] = 0.7f; continue; }
            larvaFood[b] = math::max(0.0f, larvaFood[b] - dt / p.larvaHungerTime);
        }

        // ---- Laufende Handlungen weiterführen ---------------------------------------------------------------
        for (int i = 0; i < n; i++) if (busy[i] == 1) Continue(i);

        // ---- Neue Handlungen (nur alle pairEvery Ticks) ----------------------------------------------------
        if (tick % pairEvery != 0) return;
        float interval = pairEvery * dt;
        stamp = stampRef[0];
        if (stamp > 1 << 30) { for (int k = 0; k < visit.Length(); k++) visit[k] = 0; stamp = 0; }
        BuildCells();
        // Bettel-Suche vorab auf allen Kernen: für jede freie Ameise im Nest, deren nächster Zufallswert das Betteln
        // erlaubt (gleicher Wert wie gleich in TryBeg, eigener Zufallsgenerator je Ameise). Ergebnis hängt nicht
        // von der Kernzahl ab; TryBeg prüft die Geberin später noch einmal.
        if (begHint.Length() == n)
        {
            // Geberinnen-Daten einmal je Runde, in der Reihenfolge der Zellen-Tabelle (cellItems): die Suche liest dann
            // fortlaufenden Speicher statt Ameise, Futter und Gang einzeln. Gleiche Prüfungen wie BegCandidate, am Stand
            // dieses Augenblicks (die Vorsuche lief schon immer auf diesem Stand)
            static thread_local std::vector<Donor> donors;
            donors.resize((size_t)cellItems.Length());
            const int items = cellStart[mask + 1];
            Donor* dn = donors.data();
            auto pack = [this, dn](int begin, int end) {
                for (int k = begin; k < end; k++)
                {
                    int j = cellItems[k];
                    const Ant& o = ants[j];
                    AntFood g = food[j];
                    Donor d;
                    d.cell = o.cell;
                    d.open = (byte)(Free(j, g, o) ? 1 : 0);
                    d.ok = (byte)(d.open != 0 && o.state != AntState::Queen ? 1 : 0);
                    float capJ = Capacity(o);
                    d.cropOk = (byte)(g.crop < Keeps(j) * capJ || !Willing(j, o) ? 0 : 1);
                    d.fill = g.crop / capJ;
                    d.prey = (byte)(BioOn() && protein[j] > (o.state != AntState::Rest ? 1.0f : 2.0f) * p.larvaBite ? 1 : 0);
                    dn[k] = d;
                }
            };
            if (Jobs::Parallel && items >= 256) Jobs::ParallelFor(items, 64, pack);
            else pack(0, items);
            packed = dn;
            auto pre = [this, interval, dn, busy](int begin, int end) {
                for (int i = begin; i < end; i++)
                {
                    begHint[i] = -2;
                    const Ant& a = ants[i];
                    const AntFood& f = food[i];
                    // Wer jetzt nicht frei ist, wird es in dieser Runde auch nicht mehr (EndOf setzt eine Pause): die Schleife
                    // unten läuft auf einem Kern und überspringt sie, ohne ihre Daten zu holen
                    const bool open = Free(i, f, a);
                    busy[i] = (byte)(open ? 0 : 1);
                    if (a.state == AntState::Queen || !open) continue;
                    if (AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) continue; // dort zieht TryHabitat vorher Zufall
                    // nur wer gleich wirklich bettelt (gleiche Bedingung wie unten); sonst sucht TryBeg selbst
                    float cap = Capacity(a);
                    bool thirsty = BioOn() && bio[i].water < 0.5f;
                    bool beg = ((f.reserve < p.begThreshold || thirsty) && f.crop < 0.5f * cap) || f.crop < 0.12f * cap;
                    bool begProtein = BioOn() && a.state == AntState::Rest && protein[i] < p.larvaBite;
                    if (!beg && !begProtein) continue;
                    float iv = interval * (f.reserve < p.begThreshold || begProtein || thirsty ? 1.0f : 0.4f);
                    Random r = f.rng;
                    if (r.NextFloat() >= p.solicitRate * iv) continue;
                    begHint[i] = ScanBegPacked(i, a, f.crop / cap, dn);
                }
            };
            if (Jobs::Parallel && n >= 256) Jobs::ParallelFor(n, 64, pre);
            else pre(0, n);
        }
        for (int i = 0; i < n; i++)
        {
            if (packed != nullptr && busy[i] != 0) continue;
            AntFood f = food[i];
            const Ant& a = ants[i];
            if (!Free(i, f, a)) continue;
            // Königin: ihr Hofstaat füttert sie bevorzugt (sie bettelt nicht nur die direkt Benachbarten an)
            if (a.state == AntState::Queen) { if (f.reserve < 0.9f || QueenWantsProtein(i)) FeedQueen(i, interval); continue; }
            float cap = Capacity(a);
            if (BioOn() ? TryHabitat(i, a, f) : TryDrink(i, a, f, cap)) continue;
            // Betteln: wer hungrig ist oder einen fast leeren Kropf hat (Kropf = Vorrat für die ganze Kolonie)
            // Durstige betteln wie Hungrige: Wasser kommt im Nest über den Kropf der Sammlerinnen (Bio-Modus)
            bool thirsty = BioOn() && bio[i].water < 0.5f;
            bool beg = ((f.reserve < p.begThreshold || thirsty) && f.crop < 0.5f * cap) || f.crop < 0.12f * cap;
            // Ammen ohne Eiweiß fragen Nestgenossinnen mit Beute an (das Eiweiß soll zu den Larven, nicht im Nest herumliegen)
            bool begProtein = BioOn() && a.state == AntState::Rest && protein[i] < p.larvaBite;
            if ((beg || begProtein) && TryBeg(i, interval * (f.reserve < p.begThreshold || begProtein || thirsty ? 1.0f : 0.4f))) continue;
            // Anbieten: wer mit vollem Kropf im Nest ist (heimkehrende Sammlerin), füttert eine leerere Nachbarin
            bool inside = !AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell);
            bool prey = BioOn() && protein[i] > 0.5f * p.larvaBite;
            if ((f.crop > 0.6f * cap || (prey && a.state == AntState::Forage)) && inside && TryOffer(i, interval)) continue;
            if (tasks.Length() > i && tasks[i].task == Task::BroodCare && a.state == AntState::Rest && tasks[i].asleep == 0 && TryLickBrood(i, a)) continue;
            if (tasks.Length() > i && a.state == AntState::Rest && tasks[i].asleep == 0 && TryLickQueen(i, a, interval)) continue;
            bool canFeed = BioOn() ? (a.state == AntState::Rest || (prey && inside)) && (HasProtein() ? protein[i] > 0.0f : f.crop >= p.larvaSip || prey) // Larven wachsen nur mit Eiweiß
                                   : a.state == AntState::Rest && f.crop >= 0.5f * p.larvaMeal;
            if (canFeed && TryFeedLarva(i, a, interval)) continue;
            if (BioOn() && a.state == AntState::Rest && f.crop < cap && TryPupaFluid(i, a, interval)) continue;
            if (food[i].role == FoodRole::None && (a.state == AntState::Rest || gait[i].mode == GaitMode::Stop)) TryGroom(i, a, interval);
        }
        stampRef[0] = stamp;
    }

    float NutritionJob::Capacity(const Ant& a)
    {
        float s = a.size > 0.0f ? a.size : 1.0f;
        return (p.bioOn != 0 && bio.Length() == ants.Length() ? p.refVolume : p.cropCapacity) * s * s * s;
    }

    AntFood NutritionJob::Fresh(AntFood f)
    {
        f.crop = 0.0f; f.reserve = 0.6f; f.partner = -1; f.role = FoodRole::None; f.timer = 0.0f; f.cooldown = 0.0f; f.alive = 0;
        return f;
    }

    bool NutritionJob::Free(int i, const AntFood& f, const Ant& a)
    {
        // Füttern geht vor: wer putzt oder geputzt wird, lässt sich dafür unterbrechen (die andere merkt es am Wechsel der Rolle)
        if ((f.role != FoodRole::None && f.role != FoodRole::Groomer && f.role != FoodRole::Groomed) || f.cooldown > 0.0f) return false;
        if (a.state == AntState::Unborn || a.state == AntState::Carry || a.state == AntState::BroodCarry || a.state == AntState::CorpseCarry) return false;
        byte gm = gait[i].mode;
        return gm != GaitMode::Groom;
    }

    void NutritionJob::UpdateSource()
    {
        if (sources.Length() == 0) return;
        float4 s = sources[0];
        int3 c = int3((int)(p.sourcePos.x * (grid.size.x - 1)), 0, (int)(p.sourcePos.y * (grid.size.z - 1)));
        c.y = math::clamp(heightMap[grid.Column(c)], 0, grid.size.y - 1);
        s.set_xyz(float3(c));
        float t = sourceTimer[0] - dt;
        if (t <= 0.0f) { s.w = p.sourceVolume; t = p.refillTime; } // nachgefüttert (später: der Spieler)
        sourceTimer[0] = t;
        sources[0] = s;
    }

    // ---------------------------------------------------------------------------------------------------
    void NutritionJob::Continue(int i)
    {
        AntFood f = food[i];
        if (f.role == FoodRole::None) return;
        Ant a = ants[i];
        bool end = a.state == AntState::Unborn;
        f.timer -= dt;
        switch (f.role)
        {
            case FoodRole::Donor:
            {
                int j = f.partner;
                AntFood r = food[j];
                if (r.role != FoodRole::Receiver || r.partner != i || ants[j].state == AntState::Unborn) { end = true; break; }
                float space = math::max(0.0f, Capacity(ants[j]) - r.crop);
                float amt = math::min(math::min(f.rate * dt, f.crop), space);
                if (BioOn() && amt > 0.0f) cropMolar[j] = (r.crop * cropMolar[j] + amt * cropMolar[i]) / (r.crop + amt);
                f.crop -= amt; r.crop += amt;
                stats[FoodStat::ShareTicks]++;
                if (f.timer <= 0.0f || f.crop <= 1e-5f || space <= 1e-5f || Far(a.cell, ants[j].cell, p.contactCells + 2.0f))
                {
                    end = true;
                    r = EndOf(r);
                }
                food[j] = r;
                break;
            }
            case FoodRole::Receiver:
            case FoodRole::Groomed:
            {
                // Die Geberin bzw. Putzerin führt; hat sie aufgehört, hier auch aufhören.
                int j = f.partner;
                byte want = f.role == FoodRole::Receiver ? FoodRole::Donor : FoodRole::Groomer;
                if (j < 0 || food[j].role != want || food[j].partner != i) end = true;
                break;
            }
            case FoodRole::Drink:
            {
                if (BioOn() && f.partner >= 0) { end = ContinueHabitat(i, a, f); break; }
                float4 s = sources[0];
                float space = math::max(0.0f, Capacity(a) - f.crop);
                float amt = math::min(math::min(p.drinkRate * dt, space), s.w);
                f.crop += amt; s.w -= amt;
                sources[0] = s;
                stats[FoodStat::DrinkTicks]++;
                if (space - amt <= 1e-5f || s.w <= 1e-5f || f.timer <= 0.0f) end = true;
                break;
            }
            case FoodRole::FeedLarva:
            {
                int b = f.partner;
                if (b < 0 || b >= brood.Length() || brood[b].stage != Brood::Larva || brood[b].carrier != 0) { end = true; break; }
                float amt = math::min(f.rate * dt, f.crop);
                f.crop -= amt;
                if (!BioOn()) larvaFood[b] = math::min(1.0f, larvaFood[b] + amt / p.larvaNeed);
                if (f.timer <= 0.0f || f.crop <= 1e-5f) end = true;
                break;
            }
            case FoodRole::LickBrood:
            {
                const int b = f.partner;
                if (b < 0 || b >= brood.Length() || brood[b].stage == Brood::None || brood[b].carrier != 0 || f.timer <= 0.0f) end = true;
                break;
            }
            case FoodRole::LickQueen:
                if (f.timer <= 0.0f || ants[0].state != AntState::Queen || Far(a.cell, ants[0].cell, p.contactCells + 2.0f)) end = true;
                break;
            case FoodRole::PupaFluid:
            {
                int b = f.partner;
                if (b < 0 || b >= brood.Length() || brood[b].stage != Brood::Pupa || brood[b].carrier != 0) { end = true; break; }
                if (f.timer <= 0.0f)
                {
                    float got = p.pupaFluid * book;
                    if (got > 0.0f) cropMolar[i] = (f.crop * cropMolar[i] + got * 0.1f) / (f.crop + got);
                    f.crop += got;
                    protein[i] += p.pupaFluidProtein;
                    stats[FoodStat::ProteinPupa] += (int)(1000.0f * p.pupaFluidProtein + 0.5f);
                    end = true;
                }
                break;
            }
            case FoodRole::Groomer:
            {
                int j = f.partner;
                AntFood r = food[j];
                if (r.role != FoodRole::Groomed || r.partner != i || ants[j].state == AntState::Unborn) { end = true; break; }
                stats[FoodStat::GroomTicks]++;
                bool leaves = f.timer > 10.0f && (a.state != AntState::Rest || ants[j].state == AntState::Forage); // eine bricht auf
                if (f.timer <= 0.0f || leaves || Far(a.cell, ants[j].cell, p.contactCells + 2.0f)) { end = true; r = EndOf(r); food[j] = r; }
                break;
            }
        }
        if (end)
        {
            if ((f.role == FoodRole::FeedLarva || f.role == FoodRole::PupaFluid) && f.partner >= 0 && f.partner < tender.Length() && tender[f.partner] == i) tender[f.partner] = -1;
            const bool licked = f.role == FoodRole::LickBrood;
            f = EndOf(f);
            if (licked) f.cooldown = 0.3f; // gleich weiter zum nächsten Stück
        }
        food[i] = f;
    }

    AntFood NutritionJob::EndOf(AntFood f)
    {
        f.role = FoodRole::None;
        f.partner = -1;
        f.timer = 0.0f;
        f.cooldown = 3.0f + f.rng.NextFloat() * 7.0f;
        return f;
    }

    bool NutritionJob::Far(int3 a, int3 b, float cells)
    {
        int3 d = math::abs(a - b);
        return math::cmax(d) > cells;
    }

    // ---------------------------------------------------------------------------------------------------
    /// Tabellen-Platz einer 4-mm-Zelle (Hash; Kollisionen sind harmlos, Abstände werden immer geprüft).
    int NutritionJob::Key(int3 q)
    {
        uint h = ((uint)q.x * 73856093u) ^ ((uint)q.y * 19349663u) ^ ((uint)q.z * 83492791u);
        return (int)(h & (uint)mask);
    }

    void NutritionJob::BuildCells()
    {
        int cells = mask + 1;
        for (int k = 0; k <= cells; k++) { cellStart[k] = 0; larvaStart[k] = 0; }
        for (int i = 0; i < ants.Length(); i++)
            if (ants[i].state != AntState::Unborn) cellStart[Key(ants[i].cell / CrowdGrid::Cell) + 1]++;
        for (int b = 0; b < brood.Length(); b++)
            if ((brood[b].stage == Brood::Larva || LatePupa(b)) && brood[b].carrier == 0) larvaStart[Key(brood[b].cell / CrowdGrid::Cell) + 1]++;
        for (int k = 1; k <= cells; k++) { cellStart[k] += cellStart[k - 1]; larvaStart[k] += larvaStart[k - 1]; }
        for (int i = 0; i < ants.Length(); i++)
            if (ants[i].state != AntState::Unborn) cellItems[cellStart[Key(ants[i].cell / CrowdGrid::Cell)]++] = i;
        for (int b = 0; b < brood.Length(); b++)
            if ((brood[b].stage == Brood::Larva || LatePupa(b)) && brood[b].carrier == 0) larvaItems[larvaStart[Key(brood[b].cell / CrowdGrid::Cell)]++] = b;
        for (int k = cells; k > 0; k--) { cellStart[k] = cellStart[k - 1]; larvaStart[k] = larvaStart[k - 1]; }
        cellStart[0] = 0; larvaStart[0] = 0;
    }

    bool NutritionJob::TryDrink(int i, const Ant& a, AntFood f, float cap)
    {
        if (sources.Length() == 0 || f.crop > 0.7f * cap) return false;
        float4 s = sources[0];
        if (s.w <= 0.01f) return false;
        int3 c = int3(s.xyz());
        int3 d = math::abs(a.cell - c);
        if (math::max(d.x, d.z) > p.sourceRadius || d.y > 2) return false;
        if (!AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) return false;
        f.role = FoodRole::Drink;
        f.partner = -1;
        // Trinken bis der Kropf voll ist (Mailleux 2009: ~50 s für ~0,5 µl), etwas Streuung
        f.timer = (cap - f.crop) / p.drinkRate * (0.8f + 0.4f * f.rng.NextFloat());
        food[i] = f;
        stats[FoodStat::Drinks]++;
        return true;
    }

    /// Hungrige i bettelt die nächste Nestgenossin mit deutlich vollerem Kropf an.
    bool NutritionJob::TryBeg(int i, float interval)
    {
        Ant a = ants[i];
        AntFood f = food[i];
        // Satte betteln selten, Hungrige ständig
        const float eager = p.begFed + (1.0f - p.begFed) * math::saturate(2.0f * (1.0f - f.reserve));
        if (f.rng.NextFloat() >= p.solicitRate * interval * eager) { food[i] = f; return false; }
        float capI = Capacity(a);
        float fillI = f.crop / capI;
        // Vorab parallel gesucht (Anfang der Runde)? In einer Runde werden Geberinnen nur weniger (sie sind dann
        // beschäftigt), darum ist die damalige beste noch die beste, solange sie weiter in Frage kommt.
        int hint = begHint.Length() == ants.Length() ? begHint[i] : -2;
        int best;
        if (hint == -1) best = -1;
        else if (hint >= 0 && BegCandidate(i, a, hint, fillI)) best = hint;
        else best = ScanBeg(i, a, fillI);
        if (best < 0)
        {
            // niemand mit Futter in Reichweite: eine Weile nicht mehr suchen
            f.cooldown = 1.0f + 2.0f * f.rng.NextFloat();
            food[i] = f;
            return false;
        }
        AntFood dnr = food[best];
        float give = dnr.crop * GiveShare(f, dnr);
        give = math::max(0.0f, math::min(give, capI - f.crop));
        bool preyBeg = BioOn() && a.state == AntState::Rest && protein[i] < p.larvaBite && protein[best] > p.larvaBite;
        if (preyBeg) give = math::max(give, math::min(dnr.crop, 1e-3f)); // nur Beute: kurzer Kontakt
        if (give <= 1e-4f && !preyBeg) { food[i] = f; return false; }
        // Dauer: Menge / Fluss, mindestens minShareTime, mit Streuung (log-normal-artig)
        float dur = math::max(p.minShareTime, give / p.shareRate) * math::exp(0.4f * (f.rng.NextFloat() * 2.0f - 1.0f));
        Notice(dnr, f);
        dnr.role = FoodRole::Donor; dnr.partner = i; dnr.timer = dur; dnr.rate = give / dur;
        f.role = FoodRole::Receiver; f.partner = best; f.timer = dur;
        food[best] = dnr;
        food[i] = f;
        if (BioOn()) ShareExtras(best, i, preyBeg && ants[best].state != AntState::Rest ? dnr.crop + 1.0f : give, preyBeg ? 0.5f : 0.0f);
        stats[FoodStat::Shares]++;
        if (a.state == AntState::Queen) stats[FoodStat::QueenFeeds]++;
        return true;
    }

    bool NutritionJob::BegCandidate(int i, const Ant& a, int j, float fillI)
    {
        if (j == i) return false;
        Ant o = ants[j];
        if (math::cmax(math::abs(o.cell - a.cell)) > p.contactCells) return false; // wie in Reach: zu weit
        AntFood g = food[j];
        if (!Free(j, g, o) || o.state == AntState::Queen) return false;
        float capJ = Capacity(o);
        bool preyJ = BioOn() && a.state == AntState::Rest && Willing(j, o) && protein[i] < p.larvaBite && protein[j] > (o.state != AntState::Rest ? 1.0f : 2.0f) * p.larvaBite; // ruhende Halterin teilt ab zwei Bissen
        if (!preyJ && (g.crop < Keeps(j) * capJ || g.crop / capJ < fillI + 0.2f || !Willing(j, o))) return false;
        return Reach(a.cell, o.cell); // der Weg durch die Luft zuletzt (teuerste Prüfung)
    }

    /// Wenige geben viel, die meisten selten: eine feste Bereitschaft je Ameise, lognormal verteilt. Der Rang ist derselbe wie beim
    /// Fleiß (TaskRules::Diligence). Der Zufall hängt nur an Tier und Runde.
    bool NutritionJob::Willing(int j, const Ant& o) const
    {
        if (p.giveSpread <= 0.0f) return true;
        const float z = TaskRules::DiligenceScore(seed, j);
        float roll = (float)(math::hash(uint3((uint)j, (uint)tick, seed ^ 0x61F7u)) >> 8) / 16777216.0f;
        return roll < p.giveEase * math::exp(p.giveSpread * z);
    }

    /// So viel (Anteil am üblichen Kropf) behält sie für sich: die Fleißigsten geben fast alles her, die anderen nur, was darüber liegt.
    float NutritionJob::Keeps(int j) const
    {
        return math::lerp(math::max(0.15f, p.giveKeep), 0.15f, math::saturate((TaskRules::DiligenceRank(seed, j) - 0.5f) / 0.3f));
    }

    int NutritionJob::NearKeys(int3 cell, int* out)
    {
        // Ein Platz wird beim ersten Feld mit diesem Schlüssel durchsucht (Hash-Kollision: nur einmal), aber nur, wenn eines
        // seiner Felder in Kontaktweite liegt: sonst kann keine Ameise darin nah genug sein
        int3 q0;
        ForNeighbours(cell, q0);
        int keys[27]; bool near[27]; int m = 0;
        for (int nb = 0; nb < 27; nb++)
        {
            int3 q = q0 + int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
            if (math::any(q < 0) || math::any(q >= crowdGrid.size)) continue;
            const int key = Key(q);
            int3 lo = q * CrowdGrid::Cell, hi = lo + (CrowdGrid::Cell - 1);
            int3 gap = math::max(int3(0), math::max(lo - cell, cell - hi));
            const bool isNear = !(math::cmax(gap) > p.contactCells);
            int at = 0;
            while (at < m && keys[at] != key) at++;
            if (at == m) { keys[m] = key; near[m++] = isNear; }
            else if (isNear) near[at] = true;
        }
        int count = 0;
        for (int k = 0; k < m; k++) if (near[k]) out[count++] = keys[k];
        return count;
    }

    int NutritionJob::ScanBeg(int i, const Ant& a, float fillI)
    {
        int best = -1;
        int bestD = math::INT_MAX_;
        int keys[27];
        const int fields = NearKeys(a.cell, keys);
        for (int nb = 0; nb < fields; nb++)
        {
            const int key = keys[nb];
            for (int k = cellStart[key]; k < cellStart[key + 1]; k++)
            {
                int j = cellItems[k];
                if (j == i) continue;
                int dist = math::cmax(math::abs(ants[j].cell - a.cell));
                if (dist > p.contactCells || dist >= bestD) continue;
                if (!BegCandidate(i, a, j, fillI)) continue;
                best = j; bestD = dist;
                if (dist == 0) return best; // näher geht nicht, und bei Gleichstand gilt die erste
            }
        }
        return best;
    }

    int NutritionJob::ScanBegPacked(int i, const Ant& a, float fillI, const Donor* dn)
    {
        // Wie ScanBeg (gleiche Felder, Reihenfolge und Gleichstand-Regel), aber mit den vorab gepackten Geberinnen-Daten
        int best = -1;
        int bestD = math::INT_MAX_;
        int keys[27];
        const int fields = NearKeys(a.cell, keys);
        const bool wantPrey = BioOn() && a.state == AntState::Rest && protein[i] < p.larvaBite;
        for (int nb = 0; nb < fields; nb++)
        {
            const int key = keys[nb];
            for (int k = cellStart[key]; k < cellStart[key + 1]; k++)
            {
                const Donor& d = dn[k];
                if (!d.ok) continue;
                int dist = math::cmax(math::abs(d.cell - a.cell));
                if (dist > p.contactCells || dist >= bestD) continue;
                int j = cellItems[k];
                if (j == i) continue;
                bool preyJ = wantPrey && d.prey;
                if (!preyJ && (!d.cropOk || d.fill < fillI + 0.2f)) continue;
                if (!Reach(a.cell, d.cell)) continue;
                best = j; bestD = dist;
                if (dist == 0) return best; // näher geht nicht, und bei Gleichstand gilt die erste
            }
        }
        return best;
    }

    /// Anteil des Geberinnen-Kropfs, der weitergegeben wird: unter Satten ein Drittel, unter Hungrigen fast alles.
    /// Sie kennt nur die Empfängerin und die, denen sie zuletzt gab, nicht den Vorrat der Kolonie. Eine selbst hungrige Geberin behält mehr für sich.
    float NutritionJob::GiveShare(const AntFood& receiver, const AntFood& donor)
    {
        float h = 1.0f - receiver.reserve;
        float need = math::max(h * h, donor.seen);
        return math::lerp(p.giveFed, p.giveStarved, need) * math::saturate(0.3f + donor.reserve);
    }

    /// Können sich zwei Ameisen erreichen? Nah genug (contactCells) und Luft dazwischen (nicht durch eine Erdwand).
    bool NutritionJob::Reach(int3 a, int3 b) { return Reach(a, b, p.contactCells); }

    bool NutritionJob::Reach(int3 a, int3 b, float range)
    {
        int3 d = b - a;
        int steps = math::cmax(math::abs(d));
        if (steps > range) return false;
        for (int k = 1; k < steps; k++)
        {
            int3 q = a + int3(math::round(float3(d) * (k / (float)steps)));
            if (!grid.InBounds(q)) return false;
            if (cells[grid.Index(q)] != CellType::Air) return false;
        }
        return true;
    }

    /// Königin q wird gefüttert: die vollste freie Arbeiterin in ihrer Kammer-Nähe (bis 2 × Kontaktweite, Weg durch
    /// Luft) kommt zu ihr und gibt einen großen Teil ihres Kropfs ab (Hofstaat).
    void NutritionJob::FeedQueen(int q, float interval)
    {
        Ant a = ants[q];
        AntFood f = food[q];
        bool wantsProtein = QueenWantsProtein(q);
        float hunger = wantsProtein ? math::max(1.0f - f.reserve, 0.5f) : 1.0f - f.reserve;
        if (f.rng.NextFloat() >= math::saturate((0.5f + 2.0f * hunger) * interval * 4.0f)) { food[q] = f; return; }
        float capQ = Capacity(a);
        float range = 2.0f * p.contactCells;
        int best = -1;
        float bestCrop = 0.0f;
        int3 q0;
        ForNeighbours(a.cell, q0);
        stamp++;
        for (int nb = 0; nb < 27; nb++)
        {
            int3 qc = q0 + int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
            if (math::any(qc < 0) || math::any(qc >= crowdGrid.size)) continue;
            int key = Key(qc);
            if (visit[key] == stamp) continue;
            visit[key] = stamp;
            for (int k = cellStart[key]; k < cellStart[key + 1]; k++)
            {
                int j = cellItems[k];
                if (j == q) continue;
                Ant o = ants[j];
                AntFood g = food[j];
                if (!Free(j, g, o)) continue;
                float capJ = Capacity(o);
                bool prey = wantsProtein && protein[j] > 0.5f * p.larvaBite;
                if (g.crop < 0.15f * capJ && !prey) continue;
                float score = g.crop + (prey ? 10.0f + protein[j] : 0.0f); // Eiweiß für Eier geht vor Zucker
                if (score <= bestCrop) continue;
                if (!Reach(a.cell, o.cell, range)) continue;
                best = j; bestCrop = score;
            }
        }
        if (best < 0) { food[q] = f; return; }
        AntFood d = food[best];
        float give = math::min(capQ - f.crop, d.crop * math::lerp(0.5f, p.giveStarved, hunger) * math::saturate(0.3f + d.reserve));
        if (wantsProtein && bestCrop >= 10.0f) give = math::max(give, 0.0f); // Beute wird auch bei vollem Kropf gereicht
        else if (give <= 1e-4f) { food[q] = f; return; }
        float dur = math::max(p.minShareTime, give / p.shareRate) * math::exp(0.4f * (f.rng.NextFloat() * 2.0f - 1.0f));
        d.role = FoodRole::Donor; d.partner = q; d.timer = dur; d.rate = give / dur;
        f.role = FoodRole::Receiver; f.partner = best; f.timer = dur;
        food[best] = d;
        food[q] = f;
        if (BioOn()) ShareExtras(best, q, give);
        stats[FoodStat::Shares]++;
        stats[FoodStat::QueenFeeds]++;
    }

    /// Volle i bietet der leersten Nachbarin Futter an (Sammlerinnen geben im Nest weiter).
    bool NutritionJob::TryOffer(int i, float interval)
    {
        Ant a = ants[i];
        AntFood f = food[i];
        const float eager = p.begFed + (1.0f - p.begFed) * math::saturate(2.0f * math::max(1.0f - f.reserve, f.seen)); // unter Satten eilt es nicht
        if (f.rng.NextFloat() >= p.solicitRate * interval * eager || ((!Willing(i, a) || f.crop < Keeps(i) * Capacity(a)) && !(BioOn() && Willing(i, a) && protein[i] > 0.5f * p.larvaBite))) { food[i] = f; return false; }
        float fillI = f.crop / Capacity(a);
        int best = -1;
        float bestFill = fillI - 0.3f;
        int keys[27];
        const int fields = NearKeys(a.cell, keys);
        for (int nb = 0; nb < fields; nb++)
        {
            const int key = keys[nb];
            for (int k = cellStart[key]; k < cellStart[key + 1]; k++)
            {
                int j = cellItems[k];
                if (j == i) continue;
                if (packed != nullptr ? packed[k].open == 0 || math::cmax(math::abs(packed[k].cell - a.cell)) > p.contactCells
                                      : math::cmax(math::abs(ants[j].cell - a.cell)) > p.contactCells) continue; // wie in Reach: zu weit (vorgezogen, spart die übrigen Prüfungen)
                Ant o = ants[j];
                AntFood g = food[j];
                if (!Free(j, g, o)) continue;
                if (!Reach(a.cell, o.cell)) continue;
                float fj = g.crop / Capacity(o);
                if (fj < bestFill) { best = j; bestFill = fj; }
            }
        }
        if (best < 0) { food[i] = f; return false; }
        AntFood r = food[best];
        float space = Capacity(ants[best]) - r.crop;
        float give = math::min(space, f.crop * GiveShare(r, f));
        // Beute allein reicht sie nur einer, die selbst keine hat, und behält einen Bissen: sonst wandert sie ewig im Kreis
        bool preyOnly = BioOn() && give <= 1e-4f && protein[i] > (a.state == AntState::Rest ? 2.0f : 0.5f) * p.larvaBite && protein[best] < 0.5f * p.larvaBite;
        if (preyOnly) give = math::min(f.crop, 1e-3f); // nur Beute weitergeben: kurzer Kontakt
        if (give <= 1e-4f && !preyOnly) { food[i] = f; return false; }
        float dur = math::max(p.minShareTime, give / p.shareRate) * math::exp(0.4f * (f.rng.NextFloat() * 2.0f - 1.0f));
        Notice(f, r);
        f.role = FoodRole::Donor; f.partner = best; f.timer = dur; f.rate = give / dur;
        r.role = FoodRole::Receiver; r.partner = i; r.timer = dur;
        food[best] = r;
        food[i] = f;
        if (BioOn()) ShareExtras(i, best, give);
        stats[FoodStat::Shares]++;
        if (ants[best].state == AntState::Queen) stats[FoodStat::QueenFeeds]++;
        return true;
    }

    bool NutritionJob::TryLickBrood(int i, const Ant& a)
    {
        int best = -1;
        float most = 20.0f; // eben erst beleckt: in Ruhe lassen
        for (int b = 0; b < brood.Length(); b++)
        {
            const Brood& o = brood[b];
            if (o.stage == Brood::None || o.carrier != 0 || o.care <= most || math::cmax(math::abs(o.cell - a.cell)) > p.contactCells || !Reach(a.cell, o.cell)) continue;
            best = b; most = o.care;
        }
        if (best < 0) return false;
        AntFood f = food[i];
        f.role = FoodRole::LickBrood; f.partner = best;
        f.timer = math::clamp(GaitTickJob::LogNormal(f.rng, p.lickTime, 0.5f), 2.0f, 40.0f);
        food[i] = f;
        Brood o = brood[best]; o.care = 0.0f; brood[best] = o;
        return true;
    }

    bool NutritionJob::TryLickQueen(int i, const Ant& a, float interval)
    {
        const Ant& q = ants[0];
        if (q.state != AntState::Queen || math::length(float3(q.cell - a.cell)) > p.contactCells + 3.0f || !Reach(a.cell, q.cell, p.contactCells + 3.0f)) return false;
        AntFood f = food[i];
        const bool start = f.rng.NextFloat() < p.queenLickRate * interval * (tasks[i].task == Task::QueenCare ? 1.0f : 0.4f); // wer sonst wach neben ihr sitzt, leckt seltener
        if (start)
        {
            f.role = FoodRole::LickQueen; f.partner = 0;
            f.timer = math::clamp(GaitTickJob::LogNormal(f.rng, 3.0f * p.lickTime, 0.6f), 4.0f, 120.0f);
        }
        food[i] = f;
        return start;
    }

    bool NutritionJob::TryFeedLarva(int i, const Ant& a, float interval)
    {
        AntFood f = food[i];
        if (f.rng.NextFloat() >= p.larvaFeedRate * interval) { food[i] = f; return false; }
        int best = -1;
        float bestFood = 0.6f; // nur Larven füttern, die unter 60 % satt sind
        int keys[27];
        const int fields = NearKeys(a.cell, keys);
        for (int nb = 0; nb < fields; nb++)
        {
            const int key = keys[nb];
            for (int k = larvaStart[key]; k < larvaStart[key + 1]; k++)
            {
                int b = larvaItems[k];
                if (brood[b].stage != Brood::Larva) continue; // späte Puppen stehen auch in der Liste (Puppen-Flüssigkeit)
                if (larvaFood[b] < bestFood && tender[b] < 0 && Reach(a.cell, brood[b].cell)) { best = b; bestFood = larvaFood[b]; }
            }
        }
        if (best < 0) { food[i] = f; return false; }
        float meal = math::min(BioOn() ? p.larvaSip : p.larvaMeal, f.crop);
        tender[best] = i;
        f.role = FoodRole::FeedLarva; f.partner = best;
        f.timer = BioOn() ? p.larvaFeedBio * (0.82f + 0.36f * f.rng.NextFloat()) : p.larvaFeedTime * (0.7f + 0.6f * f.rng.NextFloat());
        f.rate = meal / f.timer;
        if (BioOn())
        {
            // Eiweiß gleich zu Beginn (Beutestück/Futtertropfen), mit book gebucht; ohne Eiweißquelle zählt der Kropfinhalt
            float bite = HasProtein() ? math::min(p.larvaBite, protein[i]) : p.larvaBite * meal / p.larvaSip;
            if (HasProtein()) { protein[i] -= bite; stats[FoodStat::ProteinLarva] += (int)(1000.0f * bite + 0.5f); }
            float sugar = HasProtein() ? p.larvaSugarShare * p.larvaBite * meal / p.larvaSip : 0.0f; // Kropfinhalt allein
            // Gebucht: ein Bissen zählt book-fach. Der Vorrat darf dann bis book reichen (sonst verfiele bei Z 1000 fast alles,
            // weil eine Larve nur alle paar Kolonietage drankommt); das Wachstum liest höchstens 0,4 (ColonyYear)
            larvaFood[best] = math::min(math::max(1.0f, book), larvaFood[best] + math::max(bite, sugar) * book / p.larvaProtein);
        }
        food[i] = f;
        stats[FoodStat::LarvaFeeds]++;
        return true;
    }

    float NutritionJob::GroomSeconds(Random& rng, float median, float spread, float most)
    {
        return math::clamp(GaitTickJob::LogNormal(rng, median, spread), 2.0f, most);
    }

    void NutritionJob::TryGroom(int i, const Ant& a, float interval)
    {
        AntFood f = food[i];
        if (f.rng.NextFloat() >= p.groomRate * interval) { food[i] = f; return; }
        int best = -1, bestD = math::INT_MAX_;
        int keys[27];
        const int fields = NearKeys(a.cell, keys);
        for (int nb = 0; nb < fields; nb++)
        {
            const int key = keys[nb];
            for (int k = cellStart[key]; k < cellStart[key + 1]; k++)
            {
                int j = cellItems[k];
                if (j == i) continue;
                if (packed != nullptr ? packed[k].open == 0 || math::cmax(math::abs(packed[k].cell - a.cell)) > p.contactCells
                                      : math::cmax(math::abs(ants[j].cell - a.cell)) > p.contactCells) continue; // wie in Reach: zu weit (vorgezogen, spart die übrigen Prüfungen)
                Ant o = ants[j];
                if (food[j].role != FoodRole::None || !Free(j, food[j], o)) continue;
                if (o.state != AntState::Rest && o.state != AntState::Queen && gait[j].mode != GaitMode::Stop) continue;
                int dist = math::cmax(math::abs(o.cell - a.cell));
                if (dist >= bestD || !Reach(a.cell, o.cell)) continue;
                best = j; bestD = dist;
            }
        }
        if (best < 0) { food[i] = f; return; }
        float dur = GroomSeconds(f.rng, p.groomTime, p.groomSpread, p.groomMax);
        if (a.state != AntState::Rest || ants[best].state == AntState::Forage) dur = math::min(dur, 10.0f); // wer unterwegs ist, lässt sich nicht aufhalten
        AntFood r = food[best];
        r.role = FoodRole::Groomed; r.partner = i; r.timer = dur;
        f.role = FoodRole::Groomer; f.partner = best; f.timer = dur;
        food[best] = r;
        food[i] = f;
        stats[FoodStat::Grooms]++;
    }

    void NutritionJob::ForNeighbours(int3 cell, int3& q0) { q0 = cell / CrowdGrid::Cell; }

    // ===================================================================================================== Nutrition

    void Nutrition::Init(FoodSettings* s, int antCount, int broodCount, CrowdGrid crowdGrid, uint seed)
    {
        Dispose();
        if (s != nullptr) Settings = s;
        else
        {
            ownSettings = std::make_shared<FoodSettings>();
            Settings = ownSettings.get();
        }
        fp = FoodParams::From(Settings);
        Food = NativeArray<AntFood>(antCount);
        for (int i = 0; i < antCount; i++)
        {
            Random rng = Random(((uint)(i * 7919 + 13) ^ (seed * 0x85EBCA6Bu)) | 1u);
            // Start: Kropf halb voll, Vorrat gut (die Königin hat für die Gründung große Reserven)
            // (Reihenfolge der Zufallszahlen wie im C#-Objekt-Initialisierer: crop, reserve, cooldown)
            AntFood af;
            af.crop = i == 0 ? 0.0f : 0.4f * fp.cropCapacity * rng.NextFloat(0.5f, 1.5f);
            af.reserve = i == 0 ? 1.0f : rng.NextFloat(0.6f, 1.0f);
            af.partner = -1;
            af.cooldown = rng.NextFloat(0.0f, 10.0f);
            af.rng = rng;
            Food[i] = af;
        }
        Protein = NativeArray<float>(antCount);
        CropMolar = NativeArray<float>(antCount);
        for (int i = 0; i < antCount; i++) { Protein[i] = i == 0 ? fp.queenProteinFull : 0.0f; CropMolar[i] = 1.0f; } // Königin startet mit Eiweißvorrat
        LarvaFood = NativeArray<float>(math::max(1, broodCount));
        for (int b = 0; b < LarvaFood.Length(); b++) LarvaFood[b] = 0.7f;
        Sources = NativeArray<float4>(Settings->enabled && Settings->sourceVolume > 0.0f ? 1 : 0);
        sourceTimer = NativeArray<float>(1);
        sourceTimer[0] = 0.0f;
        Stats = NativeArray<int>(FoodStat::Count);
        int size = 64;
        while (size < antCount * 2) size <<= 1;
        mask = size - 1;
        cellStart = NativeArray<int>(size + 2);
        larvaStart = NativeArray<int>(size + 2);
        visit = NativeArray<int>(size);
        begHint = NativeArray<int>(math::max(1, antCount));
        stampRef = NativeArray<int>(1);
        tender = NativeArray<int>(math::max(1, broodCount));
        for (int b = 0; b < tender.Length(); b++) tender[b] = -1;
        cellItems = NativeArray<int>(math::max(1, antCount));
        larvaItems = NativeArray<int>(math::max(1, broodCount));
        tick = 0;
    }

    void Nutrition::ScheduleTick(float dt, NativeArray<AntGait> gait, AntSystem* colony, SoilSystem* soil, const Jobs::Tasks& beside)
    {
        if (fp.enabled == 0) { for (const auto& task : beside) task(); return; }
        tick++;
        NutritionJob job;
        job.beside = &beside; job.seed = colony->NestSeed();
        job.p = fp; job.dt = dt; job.tick = tick; job.pairEvery = 5; job.mask = mask; job.grid = soil->Grid; job.crowdGrid = colony->CrowdGrid;
        job.ants = colony->Ants; job.brood = colony->BroodItems; job.gait = gait;
        if (colony->Settings != nullptr && colony->Settings->tasks.tasksOn) job.tasks = colony->TaskState; job.heightMap = soil->HeightMap; job.initialHeight = soil->InitialHeight;
        job.food = Food; job.larvaFood = LarvaFood; job.sources = Sources; job.sourceTimer = sourceTimer; job.stats = Stats;
        job.visit = visit; job.begHint = begHint; job.stampRef = stampRef; job.tender = tender; job.cells = soil->Cells; job.cellStart = cellStart; job.cellItems = cellItems;
        job.larvaStart = larvaStart; job.larvaItems = larvaItems;
        job.protein = Protein; job.cropMolar = CropMolar;
        if (World != nullptr && Bio.Length() == colony->Ants.Length())
        {
            job.bio = Bio; job.world = World; job.larvaRest = LarvaRest;
            job.p.pupaSeconds = colony->Settings != nullptr ? math::max(1.0f, colony->Settings->pupaSeconds) : 300.0f;
            job.dayStep = World->Clock.dayStep; job.book = World->Clock.book;
            job.habitat = habitat != nullptr && habitat->On ? habitat : nullptr;
        }
        bool dish = habitat != nullptr && habitat->On && Sources.Length() > 0;
        float before = 0.0f;
        if (dish)
        {
            const HabitatItem& it = habitat->Item(HabitatItem::SugarWater);
            job.p.sourcePos = float2((it.pos.x + 0.25f) / math::max(1, soil->Grid.size.x - 1), (it.pos.z + 0.25f) / math::max(1, soil->Grid.size.z - 1));
            job.p.sourceRadius = it.reach;
            before = it.amount;
            Sources[0] = float4(it.pos.x, it.pos.y, it.pos.z, before);
            sourceTimer[0] = 1e6f; // nachgefüllt wird in Habitat
        }
        Schedule(job, "NutritionJob");
        if (dish && Sources[0].w < before) habitat->Drink(HabitatItem::SugarWater, before - Sources[0].w);
    }

    float Nutrition::Capacity(float size)
    {
        float s = size > 0.0f ? size : 1.0f;
        return fp.cropCapacity * s * s * s;
    }

    void Nutrition::Dispose()
    {
        if (Food.IsCreated()) Food.Dispose();
        if (LarvaFood.IsCreated()) LarvaFood.Dispose();
        if (Protein.IsCreated()) Protein.Dispose();
        if (CropMolar.IsCreated()) CropMolar.Dispose();
        if (Sources.IsCreated()) Sources.Dispose();
        if (sourceTimer.IsCreated()) sourceTimer.Dispose();
        if (Stats.IsCreated()) Stats.Dispose();
        if (cellStart.IsCreated()) cellStart.Dispose();
        if (cellItems.IsCreated()) cellItems.Dispose();
        if (larvaStart.IsCreated()) larvaStart.Dispose();
        if (larvaItems.IsCreated()) larvaItems.Dispose();
        if (visit.IsCreated()) visit.Dispose();
        if (begHint.IsCreated()) begHint.Dispose();
        if (stampRef.IsCreated()) stampRef.Dispose();
        if (tender.IsCreated()) tender.Dispose();
        if (LarvaRest.IsCreated()) LarvaRest.Dispose();
    }

    void Nutrition::RefreshParams() { if (Settings) fp = FoodParams::From(Settings); }
}
