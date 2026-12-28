// Energiebilanz je Tier nach dem Studien-Dokument (Abschnitt "Ernährung je Tier"), Teil von NutritionJob.
// - Verbrauch in Joule je Kolonietag (Clock.dayStep): Ruhe 0,26 J/Tag bei 25 °C (3 µW), Laufen ×walkFactor,
//   ×2,07 je +10 °C. Bezahlt wird erst aus dem Kropf (1 µl 1-molare Zuckerlösung = 5,6 J), dann aus dem Fett.
//   Innendienst mit leerem Kropf spart auf ein Drittel. Fett 0 oder Wasser 0 = Tod (das entscheidet ColonyYear).
// - Mengen je Handlung (Schluck, Fütterung, Beutestück) zählen book-fach (Clock.book), Verbrauch nicht.
// - Wasser: sinkt in trockener Luft in 0,5 Tagen, in feuchter Nestluft in 20 Tagen von 1 auf 0; Trinken an der
//   Wasserschale und verdauter Kropfinhalt füllen nach.
// - Eiweiß (mg): Sammlerinnen schneiden Stücke von Beute ab oder fressen Blattläuse, geben es im Nest weiter;
//   Larven und Königin brauchen es. Zucker kommt aus der Zuckerschale und von den Läusen (Honigtau, 0,24 mol/l).
#include "antsim/Nutrition.h"
#include "antsim/AntMotion.h"
#include "antsim/AntSystem.h"
#include "antsim/AntJobs.h"
#include "antsim/AntBio.h"
#include "antsim/SimWorld.h"
#include "antsim/Habitat.h"

namespace AntSim
{
    namespace
    {
        constexpr int DrinkAphid = Habitat::DrinkAphid;
        constexpr int DrinkPrey = Habitat::DrinkPrey;
    }

    float Nutrition::ProteinLevel(int i, bool queen) const
    {
        if (!Protein.IsCreated() || i < 0 || i >= Protein.Length()) return 1.0f;
        return math::saturate(Protein[i] / (queen ? fp.queenProteinFull : fp.preyLoad));
    }

    float Nutrition::SugarLevel(int i, float size) const
    {
        if (!Food.IsCreated() || i < 0 || i >= Food.Length()) return 1.0f;
        float molar = CropMolar.IsCreated() && i < CropMolar.Length() ? CropMolar[i] : 1.0f;
        float s = size > 0.0f ? size : 1.0f;
        return math::saturate(Food[i].crop * math::saturate(molar / 0.5f) / (0.5f * RefVolume() * s * s * s));
    }

    bool NutritionJob::QueenWantsProtein(int q) const
    {
        return BioOn() && HasProtein() && protein[q] < 0.7f * p.queenProteinFull;
    }

    bool NutritionJob::LatePupa(int b) const
    {
        return p.bioOn != 0 && brood[b].stage == Brood::Pupa && brood[b].age >= p.pupaFluidFrom * p.pupaSeconds;
    }

    /// Ruhende Amme neben einer späten Puppe nimmt deren Flüssigkeit auf (Snir et al. 2022: Puppen geben in den letzten
    /// Tagen eine nährstoffreiche Flüssigkeit ab, die Ammen trinken und an junge Larven weitergeben).
    bool NutritionJob::TryPupaFluid(int i, const Ant& a, float interval)
    {
        AntFood f = food[i];
        if (f.rng.NextFloat() >= p.pupaFluidRate * interval) { food[i] = f; return false; }
        int best = -1;
        int3 q0;
        ForNeighbours(a.cell, q0);
        stamp++;
        for (int nb = 0; nb < 27 && best < 0; nb++)
        {
            int3 q = q0 + int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
            if (math::any(q < 0) || math::any(q >= crowdGrid.size)) continue;
            int key = Key(q);
            if (visit[key] == stamp) continue;
            visit[key] = stamp;
            for (int k = larvaStart[key]; k < larvaStart[key + 1]; k++)
            {
                int b = larvaItems[k];
                if (brood[b].stage != Brood::Pupa || tender[b] >= 0 || !Reach(a.cell, brood[b].cell)) continue;
                best = b;
                break;
            }
        }
        if (best < 0) { food[i] = f; return false; }
        tender[best] = i;
        f.role = FoodRole::PupaFluid;
        f.partner = best;
        f.timer = 6.0f + 6.0f * f.rng.NextFloat();
        food[i] = f;
        return true;
    }

    bool NutritionJob::HasProtein() const
    {
        if (habitat == nullptr) return false;
        return habitat->Item(HabitatItem::Protein).kind == HabitatItem::Protein || habitat->Item(HabitatItem::Plant).kind == HabitatItem::Plant;
    }

    float NutritionJob::Metabolize(int i, const Ant& a, AntFood& f)
    {
        AntBio b = bio[i];
        bool queen = a.state == AntState::Queen;
        bool forager = a.state == AntState::Forage;
        float s = a.size > 0.0f ? a.size : 1.0f;
        float body = s * s * s;
        float ref = p.refVolume * body;
        // Obergrenze des Fetts: Innendienst 8 J, erfahrene Sammlerinnen 2,5 J (Fett nimmt mit den Sammelgängen ab;
        // nach 10 Gängen ganz, Bio.trips zählt die Futtersuche). Wie Verbrauch und Kropf mit der Körpermasse (Größe³):
        // eine kleine Gründungsarbeiterin (0,75) hat nur 42 % davon
        float fatMax = (queen ? 4.0f * p.fatInside : math::lerp(p.fatInside, p.fatForager, math::saturate(b.trips / 10.0f))) * body;
        if (f.alive == 0 && queen) b.fat = math::max(b.fat, fatMax); // Königin: große Gründungsreserve
        if (f.alive == 0 && !queen && b.ageDays > p.fatOldAge)
        {
            // Die Ältesten der Startkolonie sind schon Sammlerinnen und haben ihr Fett abgebaut (Studien-Dokument: 2,5 J)
            b.trips = math::max(b.trips, 10.0f * math::saturate((b.ageDays - p.fatOldAge) / 30.0f));
            fatMax = math::lerp(p.fatInside, p.fatForager, math::saturate(b.trips / 10.0f)) * body;
        }
        if (f.alive == 0 && !queen) b.fat = math::min(b.fat, fatMax); // neu angelegt (AntBio: 8 J): auf die eigene Obergrenze
        f.alive = 1;

        bool outside = AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell);
        // Klima am Ort: nur jede halbe Sekunde (reihum) oder beim Wechsel zwischen drinnen und draußen neu bestimmen
        if (f.climDays <= 0.0f || (f.climOut != 0) != outside || (tick + i) % 10 == 0)
        {
            float t = world != nullptr ? world->Habitat.TemperatureAt(*world, a.cell) : 25.0f;
            f.climHeat = math::pow(p.metabQ10, (math::clamp(t, 0.0f, 40.0f) - 25.0f) / 10.0f);
            // Wasser: trockene Raumluft 0,5 Tage, feuchte Nestluft 20 Tage, dazwischen geometrisch
            float hum = world != nullptr ? world->Habitat.HumidityAt(*world, a.cell, outside) : (outside ? 0.5f : 0.95f);
            float wet = math::saturate((hum - p.airDry) / (p.airHumid - p.airDry));
            // Kälte bremst die Verdunstung (Winterruhe): bei 5 °C nur ein Viertel
            f.climDays = p.dryDays * math::pow(p.nestDays / p.dryDays, wet) * math::pow(p.waterQ10, (25.0f - math::clamp(t, 0.0f, 40.0f)) / 10.0f);
            f.climSoil = !outside && hum > p.soilWetHum ? p.soilDrink * math::saturate((hum - p.soilWetHum) / math::max(1e-3f, 1.0f - p.soilWetHum)) : 0.0f;
            f.climOut = (byte)(outside ? 1 : 0);
        }
        bool moving = gait[i].speed > 0.05f;
        float power = p.restPower * body * (moving ? 1.0f + (p.walkFactor - 1.0f) * p.walkDuty : 1.0f) * f.climHeat;
        // Innendienst und Königin mit leerem Kropf werden still und sparen (Studien-Dokument: Verbrauch auf ein Drittel)
        // (Rolle nach Erfahrung: wer schon mehr als insideTrips Gänge hinter sich hat, bleibt Sammlerin, auch im Nest)
        // Leer heißt: kaum Zucker im Kropf. Wasser vom Napf (waterLoad) zählt nicht, sonst verbrannte Innendienst mit einem
        // Tropfen Wasser im Kropf sein Fett ungedrosselt (Test 10: verhungert nach 25–30 statt > 100 Tagen)
        float sugarCrop = f.crop * math::saturate(cropMolar[i] / 0.5f);
        if (!forager && b.trips <= p.insideTrips && sugarCrop < 0.05f * ref) power = p.restPower * body * p.emptyThrottle * f.climHeat;
        // Wintertraube: alle sitzen reglos und sparen genauso (Annahme), sonst reichen die Vorräte nicht bis zum Frühling
        if (!outside && world != nullptr && world->Year.Hibernating) power = p.restPower * body * p.emptyThrottle * f.climHeat;
        float need = power * dayStep;

        // Sammlerin mit mehr Fett als ihre Rolle hält: zuerst dieses Fett verbrauchen (Fett nimmt beim Wechsel
        // nach draußen allmählich auf ~2,5 J ab; Studien-Dokument), dann wie alle aus dem Kropf
        if (b.fat > fatMax)
        {
            float use = math::min(need, b.fat - fatMax);
            b.fat -= use;
            need -= use;
            if (f.crop > 0.1f * ref) b.fat = math::max(fatMax, b.fat - math::max(0.0f, p.fatShed * dayStep - use)); // satt: mindestens fatShed je Tag
        }
        // Erst aus dem Kropf (Zucker, mit book gebucht), Rest aus dem Fett
        float jPerUl = p.sugarEnergy * math::max(0.0f, cropMolar[i]) * book;
        if (f.crop > 0.0f && jPerUl > 0.0f)
        {
            float ul = math::min(f.crop, need / jPerUl);
            f.crop -= ul;
            need -= ul * jPerUl;
            b.water += ul * book * p.waterPerUl; // die Flüssigkeit aus dem Kropf löscht auch Durst
        }
        // Hungernde (Fett unter der Hälfte) verbrennen auch eigenes Eiweiß (Beute im Kropf); so tötet reine Eiweißkost
        // über die Kost (ColonyYear::DietFactor), nicht zusätzlich über Hunger
        if (!queen && need > 0.0f && b.fat < 0.5f * fatMax && protein[i] > 0.0f && p.proteinEnergy > 0.0f)
        {
            float mg = math::min(protein[i], need / (p.proteinEnergy * book));
            protein[i] -= mg;
            need -= mg * p.proteinEnergy * book;
        }
        b.fat = math::max(0.0f, b.fat - need);
        // Mit gut gefülltem Kropf Fett aufbauen (bis zur Obergrenze der Rolle)
        if (f.crop > 0.1f * ref && b.fat < fatMax && jPerUl > 0.0f)
        {
            float gain = math::min(p.fatGain * body * dayStep, fatMax - b.fat);
            float ul = math::min(f.crop - 0.1f * ref, gain / jPerUl);
            f.crop -= ul;
            b.fat += ul * jPerUl;
        }
        float days = f.climDays;
        // Draußen ist ein Gang eine Handlung in Verhaltenszeit: wie die Schlucke zählt er nur bis bookFrom gerafft,
        // sonst vertrocknet eine Sammlerin bei Zeitraffer 1000 auf einem 1-min-Gang
        b.water = math::saturate(b.water - (outside ? dayStep / book : dayStep) / days);
        // Feuchte Kammerwand: Tiere im Nest nehmen dort etwas Wasser auf (so überlebt die Kolonie die Winterruhe ohne Schale)
        if (f.climSoil > 0.0f && b.water < p.soilDrinkTo) b.water = math::min(p.soilDrinkTo, b.water + f.climSoil * dayStep);
        // Durst: aus dem eigenen Kropf trinken (der Zucker darin geht ins Fett, Überschuss wird veratmet)
        if (b.water < 0.9f && f.crop > 0.1f * ref)
        {
            float ul = math::min(math::min(f.crop - 0.1f * ref, (0.9f - b.water) / (book * p.waterPerUl)), p.cropDrink * body * dayStep);
            f.crop -= ul;
            b.water += ul * book * p.waterPerUl;
            b.fat = math::min(fatMax, b.fat + ul * jPerUl);
        }
        // Während der Gründung zahlt sie Eier und Brut vor allem aus der Körperreserve (SeasonClock.reserve), von hier nur einen Teil:
        // sonst stand sie bei den ersten Arbeiterinnen leer da, legte im Herbst kaum und es überwinterten zu wenige Larven
        float share = world != nullptr && world->Year.On && world->Year.Clock.founding != 0 ? p.queenFoundingUse : 1.0f;
        // Beutestück, das niemand abnimmt: im Nest zerkauen und aussaugen, der Rest ist Abfall. Als Vorrat im Kropf bleibt, was unter ein sichtbares Stück fällt
        if (!queen && p.preyChew > 0.0f && protein[i] > PreyPiece && a.state != AntState::Forage) protein[i] = math::max(0.99f * PreyPiece, protein[i] - (protein[i] - 0.5f * PreyPiece) * (1.0f - math::exp(-dt / p.preyChew)));
        if (queen && !(world != nullptr && world->Year.Hibernating)) protein[i] = math::max(0.0f, protein[i] - share * p.queenProteinUse * dayStep / book); // in der Winterruhe legt sie nicht

        // Sättigung für Betteln, Rekrutierung und Tempo: vor allem der Kropf, dazu das Fett
        // (Wasser im Kropf sättigt nicht: der Kropf zählt nach seinem Zuckergehalt)
        f.reserve = math::saturate(0.6f * math::saturate(f.crop * math::saturate(cropMolar[i] / 0.5f) / (0.5f * ref)) + 0.4f * math::saturate(b.fat / fatMax));
        bio[i] = b;
        return power;
    }

    void NutritionJob::LarvaHunger()
    {
        for (int b = 0; b < brood.Length(); b++)
        {
            if (brood[b].stage != Brood::Larva) { larvaFood[b] = 0.7f; continue; }
            // Gestoppte Larven (Larvenruhe) brauchen kaum Futter: Flag kommt aus dem Jahreslauf (larvaRest, leer = keine)
            bool rest = (larvaRest.Length() > b && larvaRest[b] != 0) || (world != nullptr && world->Year.Hibernating);
            float days = p.larvaDays * (rest ? 10.0f : 1.0f);
            larvaFood[b] = math::max(0.0f, larvaFood[b] - dayStep / days);
        }
    }

    /// An Zuckerschale, Wasserschale, Blattläusen oder Beute? Dann trinken, melken oder ein Stück abschneiden.
    bool NutritionJob::TryHabitat(int i, const Ant& a, AntFood f)
    {
        float cap = Capacity(a);
        if (habitat == nullptr) return TryDrink(i, a, f, cap); // ohne feste Umgebung: alte Futterstelle
        if (!AntUtil::AtSurface(grid, heightMap, initialHeight, a.cell)) return false;
        const AntBio& b = bio[i];
        float s = a.size > 0.0f ? a.size : 1.0f;
        float body = s * s * s;
        float desired = math::min(p.cropMax * body, math::max(0.1f, b.desiredVolume) * body);
        float jitter = 0.8f + 0.4f * f.rng.NextFloat();
        int kind = 0, partner = -1;
        float timer = 0.0f;
        // Durst zuerst: Wasserschale; auch wer Wasser für die Brutkammer holt, trinkt hier
        bool fetch = world != nullptr && a.state == AntState::Forage && i < world->Foraging.Minds.Length() && world->Foraging.Minds[i].want == ForageSource::Water &&
                     world->Foraging.Minds[i].drank == 0;
        if ((b.water < 0.6f || fetch) && habitat->InReach(HabitatItem::Water, a.cell) && habitat->Item(HabitatItem::Water).amount > 0.01f)
        {
            // Sammlerinnen nehmen dazu Wasser im Kropf mit und verteilen es im Nest (so kommt Wasser auch ohne Zucker hinein)
            float ul = (1.0f - b.water) / (p.waterPerUl * book) + (a.state == AntState::Forage ? math::max(0.0f, p.waterLoad * desired - f.crop) : 0.0f);
            kind = HabitatItem::Water; partner = HabitatItem::Water;
            habitat->Stats[HabitatStat::WaterVisits]++;
            timer = math::max(5.0f, ul / p.drinkRate) * jitter;
        }
        // Sammlerin trifft auf ein Futterinsekt: packen und festhalten, bis es tot ist, dann abschneiden oder ganz mitnehmen
        if (kind == 0 && a.state == AntState::Forage && a.foodTrip == 0 && protein[i] < 0.5f * p.preyLoad)
        {
            // Braucht die Kolonie kein Eiweiß, laufen sie an Insekten meist vorbei
            const bool wants = habitat->PreyWanted > 0.1f || f.rng.NextFloat() < 0.03f;
            int k = habitat->FindPrey(a.cell);
            if (k >= 0 && !wants && !(habitat->PreyItems[k].kind != PreyKind::FruitFly && world != nullptr && i < world->Foraging.Minds.Length() && world->Foraging.Minds[i].want == ForageSource::Protein)) k = -1;
            if (k >= 0 && !habitat->Grab(k, f.rng))
            {
                f.cooldown = 0.5f + f.rng.NextFloat(); // danebengegriffen
                food[i] = f;
                return true;
            }
            if (k >= 0) { kind = HabitatItem::Protein; partner = DrinkPrey + k; timer = (habitat->PreyItems[k].kind == PreyKind::FruitFly ? p.preyTime : p.bigPreyTime) * jitter; }
        }
        // Sammlerin, die Zucker holen will, füllt an der Quelle bis zum Wunschvolumen auf, auch wenn sie halb voll ankommt (sie geht
        // schon unter goAgain los oder wurde am Eingang noch gefüttert). Sonst stand sie dort, bis die Suchzeit um war
        bool seeks = world != nullptr && a.state == AntState::Forage && a.foodTrip == 0 && i < world->Foraging.Minds.Length() &&
                     world->Foraging.Minds[i].want == ForageSource::Sugar && world->Foraging.Minds[i].drank == 0;
        float room = seeks ? ForageView::FullCrop : 0.5f;
        if (kind == 0 && f.crop < room * desired)
        {
            int dish = habitat->SugarAt(a.cell);
            if (seeks && dish != 0 && world->Foraging.Minds[i].spurned == dish) dish = 0; // eben erst als zu fade abgelehnt
            if (dish != 0)
            {
                kind = dish; partner = dish;
                habitat->Stats[dish == HabitatItem::SugarWater ? HabitatStat::SugarVisits : HabitatStat::Sugar2Visits]++;
                timer = (desired - f.crop) / p.drinkRate * jitter; // großer Tropfen: 70–94 s für 0,75 µl
                if (seeks)
                {
                    // Gewohnt ist sie, was sie zuletzt trank; wer noch nirgends war, kennt die Süße aus dem Kropf (von Nestgenossinnen)
                    ForagerMind& m = world->Foraging.Minds[i];
                    if (m.expects <= 0.0f && f.crop > 0.02f) m.expects = cropMolar[i];
                    if (f.rng.NextFloat() < ForageView::SpurnChance(world->Ants.Settings->foraging, m.expects, habitat->Item(dish).molar, m.lean))
                    {
                        m.spurned = (byte)dish;
                        timer = 1.0f + 2.0f * f.rng.NextFloat(); // Abbruch binnen 3 s (Wendt 2019)
                    }
                }
            }
            else
            {
                int k = habitat->FindAphid(a.cell);
                if (k >= 0)
                {
                    bool otherSugar = habitat->Item(HabitatItem::SugarWater).amount > 0.01f;
                    if (protein[i] < 0.5f * p.preyLoad && habitat->WantsToEat(f.rng, otherSugar, book))
                    {
                        { float got = habitat->EatAphid(k); protein[i] += got; stats[FoodStat::ProteinIn] += (int)(1000.0f * got + 0.5f); } // Laus fressen: Eiweiß
                        f.cooldown = 2.0f;
                        food[i] = f;
                        stats[FoodStat::Drinks]++;
                        return true;
                    }
                    kind = HabitatItem::Plant; partner = DrinkAphid + k; timer = p.tapTime * jitter;
                }
            }
        }
        if (kind == 0) { food[i] = f; return false; }
        f.role = FoodRole::Drink;
        f.partner = partner;
        f.timer = timer;
        f.rate = p.drinkRate;
        food[i] = f;
        stats[FoodStat::Drinks]++;
        return true;
    }

    /// Trinken, Melken, Abschneiden weiterführen. true = fertig.
    bool NutritionJob::ContinueHabitat(int i, const Ant& a, AntFood& f)
    {
        stats[FoodStat::DrinkTicks]++;
        AntBio b = bio[i];
        float s = a.size > 0.0f ? a.size : 1.0f;
        float body = s * s * s;
        float desired = math::min(p.cropMax * body, math::max(0.1f, b.desiredVolume) * body);
        bool end = f.timer <= 0.0f || habitat == nullptr;
        if (habitat == nullptr) return true;
        if (f.partner == HabitatItem::SugarWater || f.partner == HabitatItem::SugarWater2)
        {
            float want = math::min(p.drinkRate * dt, math::max(0.0f, desired - f.crop));
            float got = habitat->Drink(f.partner, want);
            float m = habitat->Item(f.partner).molar;
            if (got > 0.0f) cropMolar[i] = (f.crop * cropMolar[i] + got * m) / (f.crop + got);
            stats[FoodStat::SugarIn] += (int)(3420.0f * got * m + 0.5f); // 342 g je mol
            f.crop += got;
            if (got < 0.5f * want || f.crop >= desired - 1e-4f) end = true;
        }
        else if (f.partner == HabitatItem::Water)
        {
            float got = habitat->Drink(HabitatItem::Water, p.drinkRate * dt);
            float own = math::min(got, math::max(0.0f, 1.0f - b.water) / (book * p.waterPerUl));
            b.water = math::saturate(b.water + own * book * p.waterPerUl);
            float load = a.state == AntState::Forage ? p.waterLoad * desired : 0.0f;
            float extra = math::min(got - own, math::max(0.0f, load - f.crop));
            if (extra > 0.0f) { cropMolar[i] = f.crop * cropMolar[i] / (f.crop + extra); f.crop += extra; }
            bio[i] = b;
            if (got <= 0.0f || (b.water >= 1.0f && f.crop >= load - 1e-4f)) end = true;
        }
        else if (f.partner >= DrinkPrey)
        {
            int held = habitat->Hold(f.partner - DrinkPrey);
            const Prey& prey = habitat->PreyItems[f.partner - DrinkPrey];
            // Allein an großer Beute: sie lässt bald los und holt Hilfe
            if (held == 1 && prey.kind != PreyKind::FruitFly && prey.holders <= 1 && f.rng.NextFloat() < dt / 25.0f) held = 0;
            if (held == 0) end = true;                                                     // losgerissen
            else if (held == 1) { end = false; f.timer = math::max(f.timer, 0.3f * p.preyTime); } // wehrt sich noch
            else if (end) { float got = habitat->TakePrey(f.partner - DrinkPrey, p.preyLoad); protein[i] += got; stats[FoodStat::ProteinIn] += (int)(1000.0f * got + 0.5f); }
        }
        else if (f.partner >= DrinkAphid)
        {
            if (end)
            {
                float space = math::max(0.0f, desired - f.crop);
                float got = habitat->TapAphid(f.partner - DrinkAphid, math::min(0.15f, space));
                float m = habitat->Item(HabitatItem::Plant).molar;
                if (got > 0.0f) cropMolar[i] = (f.crop * cropMolar[i] + got * m) / (f.crop + got);
                stats[FoodStat::SugarIn] += (int)(3420.0f * got * m + 0.5f); // 342 g je mol
                f.crop += got;
                // Noch nicht satt: gleich weiter zum nächsten Tropfen in Reichweite, ohne abzusetzen
                int next = f.crop < desired - 0.02f ? habitat->FindAphid(a.cell) : -1;
                // Kein Tropfen da: meist betastet sie die Laus noch eine Weile, bis einer kommt
                if (next < 0 && f.crop < desired - 0.02f && f.rng.NextFloat() < 0.75f) next = f.partner - DrinkAphid;
                if (next >= 0)
                {
                    f.partner = DrinkAphid + next;
                    f.timer = p.tapTime * (0.8f + 0.4f * f.rng.NextFloat());
                    end = false;
                }
            }
        }
        else end = true;
        return end;
    }

    /// Mit dem Kropfinhalt wandert ein passender Teil des Eiweißes zur Empfängerin (Beute wird im Nest weitergereicht).
    void NutritionJob::ShareExtras(int donor, int receiver, float give, float least)
    {
        if (ants[donor].state == AntState::Queen) return;
        float crop = food[donor].crop;
        float frac = crop > 1e-4f ? math::saturate(give / crop) : 0.5f;
        if (ants[donor].state == AntState::Forage) frac = math::max(frac, 0.5f); // Sammlerin gibt die Beute ab
        frac = math::max(frac, least); // um Beute gebettelt: mindestens dieser Anteil
        float moved = protein[donor] * frac;
        if (ants[receiver].state == AntState::Queen) moved = math::clamp(p.queenProteinFull - protein[receiver], 0.0f, protein[donor]); // sie nimmt, was ihr fehlt
        protein[donor] -= moved;
        protein[receiver] += moved;
        if (ants[receiver].state == AntState::Queen) stats[FoodStat::ProteinQueen] += (int)(1000.0f * moved + 0.5f);
    }
}
