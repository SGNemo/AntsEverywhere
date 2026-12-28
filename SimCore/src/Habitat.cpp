#include "antsim/Habitat.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    namespace
    {
#include "antsim/DecoShapes.inc"
#include "antsim/RockShapes.inc"
        struct ShapeRef { const DecoColumn* cols; int count; };
#define DECO(a) { a, (int)(sizeof(a) / sizeof(a[0])) }
        const ShapeRef DecoShapes[DecoShape::Count] = {
            DECO(DecoPlatte), DECO(DecoGrau), DECO(DecoBraun), DECO(DecoKieselA), DECO(DecoKieselB), DECO(DecoKieselC), DECO(DecoKieselD),
            DECO(DecoRindeA), DECO(DecoRindeB),
            DECO(DecoZweigA), DECO(DecoZweigB), DECO(DecoZweigC), DECO(DecoZweigD), DECO(DecoZweigE),
            DECO(DecoFelsA), DECO(DecoFelsB), DECO(DecoFelsC), DECO(DecoFelsD), DECO(DecoFelsE), DECO(DecoFelsF),
            DECO(DecoAstA), DECO(DecoAstB),
            DECO(DecoFelsG), DECO(DecoFelsH), DECO(DecoFelsI), DECO(DecoFelsJ), DECO(DecoFelsK), DECO(DecoFelsL), DECO(DecoStamm) };
#undef DECO
        const DecoField* const DecoFields[DecoShape::Count] = {
            &DecoInfoPlatte, &DecoInfoGrau, &DecoInfoBraun, &DecoInfoKieselA, &DecoInfoKieselB, &DecoInfoKieselC, &DecoInfoKieselD,
            &DecoInfoRindeA, &DecoInfoRindeB, &DecoInfoZweigA, &DecoInfoZweigB, &DecoInfoZweigC, &DecoInfoZweigD, &DecoInfoZweigE,
            &DecoInfoFelsA, &DecoInfoFelsB, &DecoInfoFelsC, &DecoInfoFelsD, &DecoInfoFelsE, &DecoInfoFelsF,
            &DecoInfoAstA, &DecoInfoAstB,
            &DecoInfoFelsG, &DecoInfoFelsH, &DecoInfoFelsI, &DecoInfoFelsJ, &DecoInfoFelsK, &DecoInfoFelsL, &DecoInfoStamm };
        /// Lage der Deko als Anteil von Breite und Tiefe (z = 0 Frontscheibe). Frei bleiben: Nestmitte vorne, die Wege zu
        /// Zucker und Eiweiß, die Abfallecke hinten links, Schalen und Pflanze.
        struct DecoPlace { int shape; float fx, fz; };
        const DecoPlace DecoPlaces[] = {
            { DecoShape::StonePlate, 0.235f, 0.655f }, { DecoShape::StoneGrey, 0.625f, 0.560f }, { DecoShape::StoneBrown, 0.930f, 0.360f },
            { DecoShape::BarkA, 0.800f, 0.120f }, { DecoShape::BarkB, 0.500f, 0.810f },
            { DecoShape::PebbleA, 0.560f, 0.690f }, { DecoShape::PebbleB, 0.705f, 0.640f }, { DecoShape::PebbleC, 0.665f, 0.440f },
            { DecoShape::PebbleD, 0.075f, 0.450f }, { DecoShape::PebbleC, 0.120f, 0.120f }, { DecoShape::PebbleA, 0.760f, 0.850f },
            { DecoShape::PebbleB, 0.950f, 0.120f }, { DecoShape::PebbleD, 0.400f, 0.590f }, { DecoShape::PebbleB, 0.300f, 0.480f },
            { DecoShape::TwigA, 0.395f, 0.633f }, { DecoShape::TwigB, 0.830f, 0.267f }, { DecoShape::TwigC, 0.170f, 0.450f },
            { DecoShape::TwigD, 0.620f, 0.200f }, { DecoShape::TwigE, 0.460f, 0.880f },
        };
        /// Biotop: Felsgruppe hinten links, einzelner Fels hinten rechts der Mitte, dazwischen ein paar Zweige. Steht ein Teil
        /// über den Rand oder in einem anderen, rückt es zur Mitte des Glases (rundes Glas).
        const DecoPlace BiotopePlaces[] = {
            { DecoShape::RockG, 0.210f, 0.683f }, { DecoShape::RockH, 0.285f, 0.842f }, { DecoShape::RockI, 0.070f, 0.417f },
            { DecoShape::RockJ, 0.330f, 0.458f }, { DecoShape::Trunk, 0.490f, 0.800f }, { DecoShape::RockL, 0.055f, 0.117f },
            { DecoShape::BranchA, 0.450f, 0.392f }, { DecoShape::RockK, 0.690f, 0.167f },
            { DecoShape::TwigA, 0.360f, 0.180f }, { DecoShape::TwigB, 0.830f, 0.110f }, { DecoShape::TwigC, 0.170f, 0.300f },
            { DecoShape::TwigD, 0.620f, 0.160f }, { DecoShape::TwigE, 0.480f, 0.900f },
        };
    }

    // ---- Aufbau ----------------------------------------------------------------------------------------------------

    void Habitat::Build(const HabitatSettings* s, SoilSystem* soil)
    {
        Dispose();
        Settings = s;
        soilRef = soil;
        Grid = soil->Grid;
        Items = NativeArray<HabitatItem>(MaxItems);
        for (int i = 0; i < MaxItems; i++) Items[i] = HabitatItem();
        Stats = NativeArray<int>(HabitatStat::Count);
        On = s->habitatOn;
        Aphids = NativeArray<Aphid>(On ? math::max(0, s->aphidMax) : 0);
        PreyItems = NativeArray<Prey>(On ? MaxPrey : 0);
        Insects = NativeArray<InsectBody>(On ? MaxPrey : 0);
        InsectTime = 0.0f; insectClock = 0.0; PreyWanted = 1.0f;
        Liquid = NativeArray<int>(On ? Grid.ColumnCount() : 0);
        Stream.clear(); Swimmers.clear(); streamRock.clear(); wayLeft.clear(); wayRight.clear();
        if (!On) return;

        rng = Random(20261221u); // fester Startwert: die Umgebung ist in jedem Terrarium gleich
        DayClock = 6.0f; Vibration = 0; Stress = 0; Care = 1; SeasonDrop = 0; WinterLeft = 0; winterStop = false; LampPower = MatPower = 0;
        Ladybird = Beetle(); LadybirdBody = BeetleBody(); beetleRng = Random(20261223u); beetleGap = 0.0f;
        LightMode = HabitatLight::Auto; WasteRequests = 0; heatDebt = 0; births = losses = 0;
        endless = s->endless; heatTarget = s->heatTemp; roomDay = s->roomTemp;

        Place(soil, HabitatItem::SugarWater, s->sugarX, s->sugarZ);
        Place(soil, HabitatItem::Protein, s->proteinX, s->proteinZ);
        Place(soil, HabitatItem::Water, s->waterX, s->waterZ);
        Place(soil, HabitatItem::Plant, s->plantX, s->plantZ);
        Place(soil, HabitatItem::Lamp, s->lampX, s->lampZ);
        Place(soil, HabitatItem::WetSide, s->wetX, s->wetZ);
        Place(soil, HabitatItem::Midden, s->middenX, s->middenZ);

        if (StreamFits()) BuildStream(soil); // zuerst: danach ebnet die Zuckerschale ihren Platz am Ufer
        else BuildDish(soil, HabitatItem::Water, 7.0f, 3);
        BuildDish(soil, HabitatItem::SugarWater, 3.0f, 2);
        if (s->sugar2On)
        {
            Place(soil, HabitatItem::SugarWater2, s->sugar2X, s->sugar2Z);
            BuildDish(soil, HabitatItem::SugarWater2, 3.0f, 2);
            HabitatItem& b = Item(HabitatItem::SugarWater2); b.capacity = b.amount = s->sugarVolume; b.molar = s->sugar2Molar;
        }
        BuildPlate(soil);
        BuildPlant(soil);
        Deco.clear(); DecoBodies.clear(); DecoVersion++;
        if (s->decoOn) BuildDeco(soil);
        if (HasStream()) // hinter der Deko, damit deren Nummern gleich bleiben
        {
            DecoBody b;
            b.field = StreamRock();
            b.center = streamAt;
            DecoBodies.push_back(b);
        }
        {
            HabitatItem& a = Item(HabitatItem::SugarWater); a.capacity = a.amount = s->sugarVolume; a.molar = s->sugarMolar;
            HabitatItem& b = Item(HabitatItem::Water); b.capacity = b.amount = s->waterVolume;
            HabitatItem& l = Item(HabitatItem::Lamp); l.half = float3(s->lampRadius, 0, s->lampRadius);
            HabitatItem& w = Item(HabitatItem::WetSide); w.half = float3(0.11f * Grid.size.x, 0, 0.42f * Grid.size.z);
            HabitatItem& m = Item(HabitatItem::Midden); m.half = float3(8, 0, 8);
        }

        if (s->wetLevel > 0.0f) // Quelle unten rechts: von dort zieht das Wasser zur warmen, trockeneren Seite
        {
            const HabitatItem& w = Item(HabitatItem::WetSide);
            WetSource(soil, *s, (int)(w.pos.x - w.half.x), (int)(w.pos.x + w.half.x), (int)(w.pos.z - w.half.z), (int)(w.pos.z + w.half.z));
            soil->SettleMoisture(); // Feuchte-Gefälle von Anfang an wie nach Wochen: rechts nass, links trockener
        }
        const bool atGlass = s->nestZ <= 0.02f;
        Nest = int3((int)(s->nestX * (Grid.size.x - 1)), s->nestDepth, atGlass ? 1 : (int)(s->nestZ * (Grid.size.z - 1)));
        if (Grid.Round())
        {
            float2 at = Grid.PlaceXZ(s->nestX, atGlass ? 0.0f : s->nestZ);
            if (atGlass) at = Grid.OnRim(at.x, at.y, 1.5f);
            Nest = int3((int)math::round(at.x), s->nestDepth, (int)math::round(at.y));
        }

        // Wärmegitter nur für den Boden; Start = eingeschwungener Zustand
        int ground = math::max(1, soil->Settings->soilHeight);
        HeatGround = (float)ground;
        HeatSize = int3((Grid.size.x + HeatCell - 1) / HeatCell, (ground + HeatCell - 1) / HeatCell, (Grid.size.z + HeatCell - 1) / HeatCell);
        Heat = NativeArray<float>(HeatSize.x * HeatSize.y * HeatSize.z);
        for (int i = 0; i < Heat.Length(); i++) Heat[i] = roomDay;
        matX.assign((size_t)HeatSize.z, 0); // Matte: je Tiefe die erste Zelle hinter dem Glas (im runden Glas gewölbt)
        for (int z = 0; z < HeatSize.z; z++)
            for (int x = 0; x < HeatSize.x; x++)
                if (Grid.ColumnFree(math::min(x * HeatCell + HeatCell / 2, Grid.size.x - 1), math::min(z * HeatCell + HeatCell / 2, Grid.size.z - 1))) { matX[z] = x; break; }
        HeatRun(4 * 86400.0);
        soil->UpdateHeightMapNow();
    }

    void Habitat::WetSource(SoilSystem* soil, const HabitatSettings& s, int x0, int x1, int z0, int z1)
    {
        soil->SetWaterSource(int3(x0, 5, z0), int3(x1, 25, z1), s.wetLevel);
        // Von oben gemessen: So ist es in tiefer Erde oben rechts genauso feucht wie in flacher
        const int upper = soil->Settings->soilHeight - s.wetDepth;
        if (upper > 45 && s.wetUpper > 0.0f) soil->SetWaterSource(int3(x0, 26, z0), int3(x1, upper, z1), s.wetUpper);
    }

    void Habitat::Place(SoilSystem* soil, int kind, float fx, float fz)
    {
        HabitatItem it;
        it.kind = kind;
        it.endless = endless;
        float2 at = Grid.PlaceXZ(fx, fz);
        int x = (int)math::round(at.x), z = (int)math::round(at.y);
        it.pos = float3((float)x, (float)soil->InitialHeight[x + Grid.size.x * z], (float)z);
        Item(kind) = it;
    }

    /// Ebnet den Boden im Umkreis ein (mittlere Höhe, außen sanfter Übergang) und gibt die Höhe zurück.
    int Habitat::Level(SoilSystem* soil, float3 pos, float radius)
    {
        int sum = 0, n = 0;
        float outer = radius + 6.0f;
        int cx = (int)pos.x, cz = (int)pos.z, ro = (int)outer + 1;
        for (int z = cz - ro; z <= cz + ro; z++)
        for (int x = cx - ro; x <= cx + ro; x++)
        {
            if (!Grid.ColumnFree(x, z)) continue;
            if (math::length(float2((float)(x - cx), (float)(z - cz))) > radius) continue;
            sum += soil->InitialHeight[x + Grid.size.x * z]; n++;
        }
        int h = n > 0 ? (sum + n / 2) / n : (int)pos.y;
        float m = math::saturate(soil->Settings->startMoisture);
        for (int z = cz - ro; z <= cz + ro; z++)
        for (int x = cx - ro; x <= cx + ro; x++)
        {
            if (!Grid.ColumnFree(x, z)) continue;
            float r = math::length(float2((float)(x - cx), (float)(z - cz)));
            if (r > outer) continue;
            int col = x + Grid.size.x * z;
            int old = soil->InitialHeight[col];
            float t = math::saturate((r - radius) / (outer - radius));
            int want = (int)math::round(math::lerp((float)h, (float)old, t));
            for (int y = old; y < want; y++) { int i = Grid.Index(x, y, z); soil->Cells[i] = CellType::Soil; soil->Moisture[i] = m; soil->Fill[i] = CellFill::Full; }
            for (int y = want; y < old; y++) { int i = Grid.Index(x, y, z); soil->Cells[i] = CellType::Air; soil->Moisture[i] = 0.0f; soil->Fill[i] = 0; }
            soil->InitialHeight[col] = want;
            if (soil->StartSurface.IsCreated()) // genaue Höhe fürs Zeichnen, passend zur gerundeten
            {
                float exact = math::lerp((float)h, soil->StartSurface[col] > 0.0f ? soil->StartSurface[col] : (float)old, t);
                soil->StartSurface[col] = math::clamp(exact, (float)want - 0.49f, (float)want + 0.49f);
            }
        }
        return h;
    }

    /// Runde Schale, in den Boden eingelassen: Boden und Wand aus Glas, Rand 1 mm über dem Sand, Flüssigkeit bündig mit dem Sand.
    /// Die Ameisen stehen auf dem Rand und trinken, auf die Flüssigkeit selbst können sie nicht (Liquid).
    void Habitat::BuildDish(SoilSystem* soil, int kind, float inner, int depth)
    {
        HabitatItem& it = Item(kind);
        float rim = inner + 1.3f;
        int h = Level(soil, it.pos, rim + 1.0f);
        int cx = (int)it.pos.x, cz = (int)it.pos.z, ro = (int)rim + 1;
        for (int z = cz - ro; z <= cz + ro; z++)
        for (int x = cx - ro; x <= cx + ro; x++)
        {
            float r = math::length(float2((float)(x - cx), (float)(z - cz)));
            if (r > rim || !Grid.ColumnFree(x, z)) continue;
            bool wet = r <= inner;
            int top = wet ? h : h + 1; // erste freie Zelle
            for (int y = math::max(0, h - 1 - depth); y < top; y++) soil->SetSolid(int3(x, y, z), true);
            soil->InitialHeight[x + Grid.size.x * z] = top;
            if (wet) Liquid[x + Grid.size.x * z] = top;
        }
        it.pos.y = (float)h;
        it.half = float3(rim, 0.5f, rim);
        it.inner = inner;
        it.reach = rim + 1.0f;
    }

    /// Flacher Teller, 1 mm hoch. Darauf liegen die Fruchtfliegen im Kreis.
    void Habitat::BuildPlate(SoilSystem* soil)
    {
        HabitatItem& it = Item(HabitatItem::Protein);
        float radius = 6.0f;
        int h = Level(soil, it.pos, radius + 1.0f);
        int cx = (int)it.pos.x, cz = (int)it.pos.z, ro = (int)radius + 1;
        for (int z = cz - ro; z <= cz + ro; z++)
        for (int x = cx - ro; x <= cx + ro; x++)
        {
            if (!Grid.ColumnFree(x, z)) continue;
            if (math::length(float2((float)(x - cx), (float)(z - cz))) > radius) continue;
            soil->SetSolid(int3(x, h - 1, z), true);
            soil->SetSolid(int3(x, h, z), true);
            soil->InitialHeight[x + Grid.size.x * z] = h + 1;
        }
        it.pos.y = (float)(h + 1);
        it.half = float3(radius, 0.5f, radius);
        it.reach = radius + 0.5f;
        for (int i = 0; i < MaxPrey; i++) PreyItems[i] = Prey();
        Restock(1e9f, 0.0);
    }

    void Habitat::Shapes(std::vector<SolidShape>& out) const
    {
        out.clear();
        if (!On) return;
        for (int kind : { HabitatItem::SugarWater, HabitatItem::SugarWater2, HabitatItem::Water, HabitatItem::Protein, HabitatItem::Plant })
        {
            const HabitatItem& it = Item(kind);
            if (it.kind != kind || (kind == HabitatItem::Water && HasStream())) continue;
            SolidShape s;
            s.center = float2(it.pos.x + 0.5f, it.pos.z + 0.5f);
            s.outer = it.half.x;
            s.bottom = it.pos.y - 2.0f;
            if (kind == HabitatItem::Protein) s.top = it.pos.y;                                     // pos.y liegt auf dem Teller
            else if (kind == HabitatItem::Plant) { s.top = it.pos.y + 2.0f * it.half.y; s.bottom = it.pos.y - 10.0f; }
            else { s.inner = it.inner; s.top = it.pos.y + 2.0f * it.half.y; s.skirt = kind == HabitatItem::Water ? 3.0f : 2.2f; } // Rand der Schale
            out.push_back(s);
        }
    }

    void Habitat::BuildDeco(SoilSystem* soil)
    {
        const bool bio = Settings->biotope;
        const DecoPlace* const first = bio ? BiotopePlaces : DecoPlaces;
        const int count = bio ? (int)(sizeof(BiotopePlaces) / sizeof(DecoPlace)) : (int)(sizeof(DecoPlaces) / sizeof(DecoPlace));
        std::vector<byte> rock(bio ? (size_t)Grid.ColumnCount() : 0, (byte)0); // Spalten unter schon gesetzten Felsen
        // Frei für eine Form: im Glas, nicht im Bach, nicht in Schale oder Pflanze. Felsen lehnen aneinander, Äste auf ihnen, höchstens mit
        // einem Fünftel der Fläche übereinander.
        auto Room = [&](const ShapeRef& sh, bool lean, int cx, int cz)
        {
            int over = 0;
            for (int i = 0; i < sh.count; i++)
            {
                const int x = cx + sh.cols[i].dx, z = cz + sh.cols[i].dz;
                if (!Grid.ColumnFree(x, z)) return false;
                const int c = x + Grid.size.x * z, h = soil->InitialHeight[c];
                if (HasStream() && (StreamEdge[c] < 1.0f || streamRock[c] != 0)) return false;
                if (lean && rock[(size_t)c]) { over++; continue; }
                if (h > 0 && soil->Cells[Grid.Index(x, h - 1, z)] == CellType::Solid) return false;
            }
            return over * 5 <= sh.count;
        };
        for (int k = 0; k < count; k++)
        {
            const DecoPlace& p = first[k];
            const ShapeRef& sh = DecoShapes[p.shape];
            DecoItem d;
            d.shape = p.shape;
            const float2 at = Grid.PlaceXZ(p.fx, p.fz);
            int cx = (int)math::round(at.x), cz = (int)math::round(at.y);
            const bool lean = p.shape >= DecoShape::RockA;
            if (bio)
            {
                const float2 mid = Grid.PlaceXZ(0.5f, 0.5f), to = math::normalizesafe(mid - at, float2(0.0f, -1.0f));
                for (int step = 1; step <= 12 && !Room(sh, lean, cx, cz); step++)
                {
                    cx = (int)math::round(at.x + to.x * (float)step);
                    cz = (int)math::round(at.y + to.y * (float)step);
                }
                if (!Room(sh, lean, cx, cz)) continue;
            }
            // Sitzt auf der mittleren Bodenhöhe unter der Form; passt sie nicht ins Glas, bleibt sie weg.
            float sum = 0.0f; int n = 0; bool fits = true;
            float2 rise(0.0f, 0.0f), wide(0.0f, 0.0f);
            for (int i = 0; i < sh.count; i++)
            {
                int x = cx + sh.cols[i].dx, z = cz + sh.cols[i].dz;
                if (!Grid.ColumnFree(x, z)) { fits = false; break; }
                if (HasStream() && (StreamEdge[x + Grid.size.x * z] < 1.0f || streamRock[x + Grid.size.x * z] != 0)) { fits = false; break; } // liegt im Bach
                if (!lean || !rock[(size_t)(x + Grid.size.x * z)]) { sum += (float)soil->InitialHeight[x + Grid.size.x * z]; n++; }
                d.radius = math::max(d.radius, math::length(float2((float)sh.cols[i].dx, (float)sh.cols[i].dz)));
            }
            if (!fits || n == 0) continue;
            if ((p.shape >= DecoShape::TwigA && p.shape <= DecoShape::TwigE) || DecoShape::IsBranch(p.shape))
            {
                // Zweige sind dünn: der Neigung im Umkreis folgen, sonst schwebt ein Ende
                for (int z = -8; z <= 8; z += 2)
                    for (int x = -8; x <= 8; x += 2)
                    {
                        if (!Grid.ColumnFree(cx + x, cz + z) || !Grid.ColumnFree(cx - x, cz - z)) continue;
                        const float dh = (float)(soil->InitialHeight[cx + x + Grid.size.x * (cz + z)] - soil->InitialHeight[cx - x + Grid.size.x * (cz - z)]) * 0.5f;
                        rise += float2((float)x, (float)z) * dh;
                        wide += float2((float)(x * x), (float)(z * z));
                    }
                if (wide.x > 0.0f && wide.y > 0.0f) d.slope = math::clamp(rise / wide, float2(-0.35f, -0.35f), float2(0.35f, 0.35f));
            }
            int h = (int)math::round(sum / (float)n);
            if (p.shape == DecoShape::Trunk) h -= 5; // alter Stamm: eingesunken. Ganz oben und näher am Bach sperrte er den Weg zum Wasser (Abnahme 10)
            d.cell = int3(cx, h, cz);
            for (int i = 0; i < sh.count; i++)
            {
                int x = cx + sh.cols[i].dx, z = cz + sh.cols[i].dz, col = x + Grid.size.x * z;
                const int base = h + (int)math::round(d.slope.x * (float)sh.cols[i].dx + d.slope.y * (float)sh.cols[i].dz);
                int top = base + sh.cols[i].hi;
                if (DecoShape::IsRock(p.shape)) rock[(size_t)col] = 1;
                if (top <= soil->InitialHeight[col]) continue;            // hier ganz im Boden: Erde deckt die Kante zu
                // auch am Hang ohne Luftspalt: mindestens eine Zelle tief im Boden
                for (int y = math::max(1, math::min(base + sh.cols[i].lo, soil->InitialHeight[col] - 1)); y < math::min(top, Grid.size.y - 8); y++) soil->SetSolid(int3(x, y, z), true);
                soil->InitialHeight[col] = top;
            }
            Deco.push_back(d);
            DecoBody b;
            b.field = DecoFields[p.shape];
            b.center = float3((float)cx + 0.5f, (float)h, (float)cz + 0.5f);
            b.slope = d.slope;
            DecoBodies.push_back(b);
        }
    }

    void Habitat::AfterLoad()
    {
        if (!On) return;
        wayLeft.clear(); wayRight.clear();
        if (Item(HabitatItem::Water).inner > 0.0f) { Stream.clear(); Swimmers.clear(); if (StreamEdge.IsCreated()) StreamEdge.Dispose(); }
        // Welche Form zu welchem Teil gehört, steht nicht im Spielstand; hinter der Deko kommt nur noch die Felsstufe
        for (size_t i = 0; i < DecoBodies.size(); i++) DecoBodies[i].field = i < Deco.size() ? DecoFields[Deco[i].shape] : StreamRock();
        if (Fall.IsCreated()) Fall.Dispose();
        if (HasStream() && DecoBodies.size() > Deco.size()) FillFall(DecoBodies.back().center);
        DecoVersion++;
    }

    /// Stängel (3 mm dick, Kreuzquerschnitt), steckt 12 mm im Boden. Läuse sitzen 4–30 mm über dem Boden dicht an dicht.
    /// Blätter sind nur Darstellung: sie würden den Boden darunter für die Ameisen zum "Nest" machen.
    void Habitat::BuildPlant(SoilSystem* soil)
    {
        HabitatItem& it = Item(HabitatItem::Plant);
        int h = Level(soil, it.pos, 3.0f);
        int cx = (int)it.pos.x, cz = (int)it.pos.z;
        int height = math::min(42, Grid.size.y - h - 8);
        for (int y = math::max(0, h - 12); y < h + height; y++)
        {
            soil->SetSolid(int3(cx, y, cz), true);
            soil->SetSolid(int3(cx - 1, y, cz), true); soil->SetSolid(int3(cx + 1, y, cz), true);
            soil->SetSolid(int3(cx, y, cz - 1), true); soil->SetSolid(int3(cx, y, cz + 1), true);
        }
        it.pos.y = (float)h;
        it.half = float3(1.1f, 0.5f * (float)height, 1.1f); // gezeichnete Dicke 2,2 mm, etwas schlanker als die Zellen
        it.reach = 3.0f;
        it.molar = Settings->honeydewMolar;
        it.capacity = Settings->honeydewDrop * Aphids.Length();
        for (int i = 0; i < math::min(Settings->aphidStart, Aphids.Length()); i++)
        {
            AddAphid();
        }
        for (int i = 0; i < Aphids.Length(); i++)
            if (Aphids[i].alive) { Aphids[i].ageDays = math::max(0.0f, 24.0f * rng.NextFloat() - 2.0f); Aphids[i].drop = rng.NextFloat() * Settings->honeydewDrop; }
        for (int i = 0; i < 400; i++) { SpreadAphids(0.0f); MoveAphids(1.0f); }
        GrowAphids(0.0, 0.0, 1.0);
    }

    void Habitat::Init(SimWorld& w) { world = &w; beetleRng = Random((w.Seed * 2654435761u ^ 20261223u) | 1u); swimRng = Random((w.Seed * 2654435761u ^ 20261224u) | 1u); NearBank(w); }

    void Habitat::Dispose()
    {
        On = false;
        beyondSugar = false;
        if (Items.IsCreated()) Items.Dispose();
        if (Aphids.IsCreated()) Aphids.Dispose();
        if (PreyItems.IsCreated()) PreyItems.Dispose();
        if (Insects.IsCreated()) Insects.Dispose();
        if (Liquid.IsCreated()) Liquid.Dispose();
        if (Fall.IsCreated()) Fall.Dispose();
        if (StreamEdge.IsCreated()) StreamEdge.Dispose();
        if (Heat.IsCreated()) Heat.Dispose();
        if (Stats.IsCreated()) Stats.Dispose();
    }

    // ---- Ablauf ----------------------------------------------------------------------------------------------------

    void Habitat::ScheduleTick(SimWorld& w, float tickSeconds)
    {
        if (!On) return;
        MovePrey(w, tickSeconds);
        MoveAphids(tickSeconds);
        MoveBeetle(w, tickSeconds);
        SwimAnts(w, tickSeconds);
        constexpr int Every = 20; // einmal je Sekunde Verhaltenszeit
        if (w.Tick % Every != 0) return;
        bool profile = Jobs::Profile;
        double t0 = profile ? Jobs::NowMs() : 0.0;
        float dt = tickSeconds * Every;
        double days = (double)w.Clock.dayStep * Every;
        Vibration *= math::exp(-dt / 12.0f); // nach etwa 30 s kaum noch zu spüren
        if (Vibration < 0.01f) Vibration = 0.0f;
        Stress *= math::exp(-(float)days);
        if (YearLeads() && WinterLeft > 0.0f) { WinterLeft = 0.0f; w.Year.StartWinter(w); } // Halter-Knopf "Winter"
        if (winterStop) { winterStop = false; if (YearLeads()) w.Year.EndWinter(w); }             // Halter-Knopf "Winter beenden"
        Season(days);
        AdvanceDayClock(days * 86400.0);
        DayClock = 6.0f + 24.0f * w.Clock.DayPhase(); // eine Tageszeit für alle
        if (DayClock >= 24.0f) DayClock -= 24.0f;
        {
            const HabitatItem& plant = Item(HabitatItem::Plant);
            const float r = Settings->mantleRadius + 3.0f;
            w.Soil.Shelter = Settings->mantleOn ? float3(math::floor(plant.pos.x), r * r, math::floor(plant.pos.z)) : float3(0.0f, 0.0f, 0.0f);
        }
        GuardAphids(w);
        GrowAphids(days, dt, w.Clock.book);
        SpreadAphids(dt);
        VisitBeetle(dt, days);
        Restock(dt, days);
        if (w.Tick % (Every * 10) == 0) { Wipe(&w.Soil); WipeStream(&w.Soil); }
        if (profile) Jobs::AddTime("Habitat", Jobs::NowMs() - t0);
    }

    void Habitat::Skip(double days)
    {
        if (!On || days <= 0.0) return;
        for (double left = days; left > 0.0; left -= 0.25)
        {
            double d = math::min(left, 0.25);
            Season(d);
            GrowAphids(d, 0.0, 1.0);
        }
        Restock(1e9f, days);
        HeatRun(2 * 86400.0); // Tageszeit bleibt gleich, der Boden schwingt sich neu ein
        Vibration = 0; Stress *= math::exp(-(float)days);
    }

    // ---- Klima -----------------------------------------------------------------------------------------------------

    float Habitat::LampOn() const
    {
        if (LightMode == HabitatLight::On) return 1.0f;
        if (LightMode != HabitatLight::Auto) return 0.0f;
        float h = DayClock - 6.0f, len = Settings->lightHours;
        // je eine halbe Stunde Dämmerung
        return math::saturate(math::min(h / 0.5f, (len - h) / 0.5f));
    }

    float Habitat::RoomTemperature() const
    {
        // wärmste Zeit 15 Uhr; nachts nicht unter 20 °C, solange der Halter den Raum nicht selbst kühler stellt
        float low = roomDay - Settings->roomSwing;
        if (roomDay >= 20.0f) low = math::max(low, 20.0f);
        float wave = 0.5f + 0.5f * math::cos(2.0f * math::PI_F * (DayClock - 15.0f) / 24.0f);
        float t = math::lerp(low, roomDay, wave) - SeasonDrop;
        return SeasonDrop > 0.0f ? math::max(t, math::min(roomDay, WinterTemp())) : t; // Winterquartier: frostfrei, nicht kälter als eingestellt
    }

    void Habitat::AdvanceDayClock(double seconds)
    {
        // in kleinen Schritten, damit Lampe und Boden dem Tag folgen
        heatDebt += seconds;
        constexpr double Step = 24.0; // s, stabil für 1-cm-Zellen
        while (heatDebt >= Step)
        {
            DayClock += (float)(Step / 3600.0);
            if (DayClock >= 24.0f) DayClock -= 24.0f;
            HeatStep((float)Step);
            heatDebt -= Step;
        }
    }

    void Habitat::HeatRun(double seconds)
    {
        double keep = heatDebt; float clock = DayClock;
        heatDebt = 0;
        AdvanceDayClock(seconds);
        heatDebt = keep; DayClock = clock;
    }

    float Habitat::NestMean(int3 cell) const
    {
        // auf einer Kopie des Wärmefelds: zwei Tage einschwingen, dann einen Tag mitteln. Ohne Jahreszeit.
        Habitat t;
        t.Settings = Settings; t.Items = Items; t.LightMode = LightMode; t.matX = matX;
        t.roomDay = roomDay; t.heatTarget = heatTarget; t.HeatSize = HeatSize; t.DayClock = DayClock; t.SeasonDrop = 0.0f;
        t.Heat = NativeArray<float>(Heat.Length());
        for (int i = 0; i < Heat.Length(); i++) t.Heat[i] = Heat[i];
        t.AdvanceDayClock(2.0 * 86400.0);
        float sum = 0.0f;
        for (int h = 0; h < 24; h++) { t.AdvanceDayClock(3600.0); sum += t.GroundTemperature(cell); }
        t.Heat.Dispose(); t.Items = NativeArray<HabitatItem>();
        return sum / 24.0f;
    }

    /// Wärmeleitung im Boden (Temperaturleitzahl feuchter Sand 0,5 mm²/s), Austausch mit der Raumluft oben, an den
    /// Scheiben und schwächer unten; die Lampe heizt die Oberfläche im Lichtkegel (Thermostat). Leitwerte: Annahme.
    void Habitat::HeatStep(float seconds)
    {
        const float cond = 0.005f * seconds, top = 0.0005f * seconds, side = 0.00015f * seconds, bottom = 0.00005f * seconds;
        const float lampMax = 0.05f * seconds;  // °C je Schritt bei voller Leistung, reicht bis etwa 40 °C
        float air = RoomTemperature();
        const HabitatItem& lamp = Item(HabitatItem::Lamp);
        int ty = HeatSize.y - 1;
        int lx = math::clamp((int)lamp.pos.x / HeatCell, 0, HeatSize.x - 1), lz = math::clamp((int)lamp.pos.z / HeatCell, 0, HeatSize.z - 1);
        float spot = Heat[HeatIndex(lx, ty, lz)];
        float target = heatTarget - math::max(0.0f, SeasonDrop); // im Herbst und Frühjahr entsprechend schwächer
        bool heating = heatTarget > 0.0f && SeasonDrop < 10.0f && LightMode != HabitatLight::Off;
        LampPower = heating ? math::saturate((target + 0.3f - spot) * 0.8f) * LampOn() : 0.0f;
        if (LightMode == HabitatLight::Red && heating) LampPower = math::saturate((target + 0.3f - spot) * 0.8f); // Rotlicht wärmt
        float r2 = math::max(1.0f, lamp.half.x * lamp.half.x * 0.5f);
        // Heizmatte außen an der linken Scheibe (Lage wie in Unreal gezeichnet): Tag und Nacht, ihr Regler hält die Matte auf
        // Wunschwärme. Sie heizt durch das Glas, wo der Boden kühler ist als sie. Braucht kein Licht.
        const float mat = Settings->heatMat && heatTarget > 0.0f && SeasonDrop < 10.0f ? Settings->matContact * cond : 0.0f;
        // Höhe: alle Wärmezellen, deren Mitte hinter der Matte liegt.
        const int my0 = (int)math::ceil(Settings->matBottom * HeatSize.y - 0.5f), my1 = (int)math::floor(Settings->matTop * HeatSize.y - 0.5f), mz0 = (int)math::round(0.15f * HeatSize.z), mz1 = HeatSize.z - 1 - mz0;
        MatPower = 0.0f;
        // Rot-Schwarz-Verfahren im selben Feld: erst "weiße", dann "schwarze" Zellen (stabil, ohne zweites Feld)
        for (int color = 0; color < 2; color++)
        for (int z = 0; z < HeatSize.z; z++)
        for (int y = 0; y < HeatSize.y; y++)
        for (int x = (color + y + z) & 1; x < HeatSize.x; x += 2)
        {
            int i = HeatIndex(x, y, z);
            float t = Heat[i], sum = 0.0f, k = 0.0f;
            auto toCell = [&](int j, float c) { sum += c * Heat[j]; k += c; };
            auto toAir = [&](float c) { sum += c * air; k += c; };
            if (x > 0) toCell(i - 1, cond); else toAir(side);
            if (x < HeatSize.x - 1) toCell(i + 1, cond); else toAir(side);
            if (z > 0) toCell(i - HeatSize.x * HeatSize.y, cond); else toAir(side);
            if (z < HeatSize.z - 1) toCell(i + HeatSize.x * HeatSize.y, cond); else toAir(side);
            if (y > 0) toCell(i - HeatSize.x, cond); else toAir(bottom);
            if (y < ty) toCell(i + HeatSize.x, cond); else toAir(top);
            float q = 0.0f;
            if (y == ty && LampPower > 0.0f)
            {
                float dx = (x + 0.5f) * HeatCell - lamp.pos.x, dz = (z + 0.5f) * HeatCell - lamp.pos.z;
                q = lampMax * LampPower * math::exp(-(dx * dx + dz * dz) / r2);
            }
            if (mat > 0.0f && x == matX[(size_t)z] && y >= my0 && y <= my1 && z >= mz0 && z <= mz1 && t < target)
            {
                sum += mat * target; k += mat;
                MatPower = math::max(MatPower, math::saturate((target - t) / 4.0f));
            }
            Heat[i] = (t + sum + q) / (1.0f + k); // implizit je Zelle
        }
    }

    float Habitat::GroundTemperature(int3 c) const
    {
        float3 p = (float3(c) + 0.5f) / (float)HeatCell - 0.5f;
        p.x = math::clamp(p.x, 0.0f, (float)(HeatSize.x - 1));
        p.y = math::clamp(p.y, 0.0f, (float)(HeatSize.y - 1));
        p.z = math::clamp(p.z, 0.0f, (float)(HeatSize.z - 1));
        int x0 = (int)p.x, y0 = (int)p.y, z0 = (int)p.z;
        int x1 = math::min(x0 + 1, HeatSize.x - 1), y1 = math::min(y0 + 1, HeatSize.y - 1), z1 = math::min(z0 + 1, HeatSize.z - 1);
        float fx = p.x - x0, fy = p.y - y0, fz = p.z - z0;
        auto row = [&](int y, int z) { return math::lerp(Heat[HeatIndex(x0, y, z)], Heat[HeatIndex(x1, y, z)], fx); };
        return math::lerp(math::lerp(row(y0, z0), row(y1, z0), fy), math::lerp(row(y0, z1), row(y1, z1), fy), fz);
    }

    float Habitat::TemperatureAt(const SimWorld& w, int3 cell) const
    {
        if (On) return GroundTemperature(cell);
        const GridInfo& g = w.Soil.Grid;
        if (!g.InBounds(cell)) return w.Ants.TemperatureAt(0.0f);
        float depth = (float)math::max(0, w.Soil.InitialHeight[g.Column(cell)] - cell.y) * g.cell * 10.0f;
        return w.Ants.TemperatureAt(depth);
    }

    float Habitat::HumidityAt(const SimWorld& w, int3 cell, bool outside) const
    {
        return outside ? w.Ants.Settings->habitat.airHumidity : NestHumidity(w.Soil, cell, w.Ants.Settings->habitat.airHumidity);
    }
    float Habitat::NestHumidity(const SoilSystem& soil, int3 cell, float air)
    {
        // Gangluft hat die Feuchte der Wände. In einem breiten Schacht oder einer Kammer liegt keine Wand in den 26 Nachbarn:
        // dann den Boden in den sechs Richtungen suchen (bis 8 Zellen) statt Raumluft anzunehmen.
        const GridInfo& g = soil.Grid;
        auto wall = [&](int3 c) { if (!g.InBounds(c)) return false; byte t = soil.Cells[g.Index(c)]; return t == CellType::Soil || t == CellType::Loose; };
        // Wand in den 26 Nachbarn? Dieselbe Schleife wie SoilWater::Humidity (gleiche Reihenfolge, gleiche Summe):
        // gibt es dort Boden, ist das gleich die Feuchte, sonst ist keine Wand nah
        {
            float sum = 0.0f;
            int n = 0;
            for (int dz = -1; dz <= 1; dz++)
            for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int3 c = cell + int3(dx, dy, dz);
                if (!g.InBounds(c)) continue;
                int i = g.Index(c);
                byte t = soil.Cells[i];
                if (t != CellType::Soil && t != CellType::Loose) continue;
                sum += soil.Moisture[i];
                n++;
            }
            if (n > 0) return math::max(air, math::saturate(0.4f + 3.0f * (sum / n)));
        }
        static const int3 dirs[6] = { int3(1, 0, 0), int3(-1, 0, 0), int3(0, 1, 0), int3(0, -1, 0), int3(0, 0, 1), int3(0, 0, -1) };
        float best = air;
        for (const int3& d : dirs)
            for (int k = 2; k <= 8; k++)
            {
                int3 c = cell + d * k;
                if (!g.InBounds(c)) break;
                if (wall(c)) { best = math::max(best, soil.Humidity(c - d)); break; }
            }
        return best;
    }

    /// Winter: Der Raum kühlt um 1 °C je Kolonietag ab (da Silva 2026), bleibt WinterLeft Tage kalt und wird mit 2 °C je Tag wieder warm.
    bool Habitat::YearLeads() const { return world != nullptr && world->Ants.Settings != nullptr && world->Ants.Settings->year.yearOn; }

    float Habitat::WinterTemp() const { return world != nullptr && world->Ants.Settings != nullptr ? world->Ants.Settings->year.winterTemp : 7.0f; }

    void Habitat::Season(double days)
    {
        if (YearLeads()) { SeasonDrop = -world->Year.TempOffset; return; } // der Kalender des Jahreslaufs führt
        float full = math::max(0.0f, roomDay - WinterTemp());
        if (WinterLeft > 0.0f)
        {
            SeasonDrop = math::min(full, SeasonDrop + (float)days);
            if (roomDay - SeasonDrop <= 12.0f) WinterLeft = math::max(0.0f, WinterLeft - (float)days); // zählt ab höchstens 12 °C
        }
        else if (SeasonDrop > 0.0f) SeasonDrop = math::max(0.0f, SeasonDrop - 2.0f * (float)days);
    }

    // ---- Futter und Wasser -----------------------------------------------------------------------------------------

    bool Habitat::DrinkPoint(int partner, int3 cell, float3 at, float3 body, float3& point) const
    {
        if (!On) return false;
        if (partner >= DrinkPrey)
        {
            const int k = partner - DrinkPrey;
            if (k >= PreyItems.Length()) return false;
            point = Grid.Center(PreyItems[k].cell);
            return true;
        }
        if (partner >= DrinkAphid)
        {
            const int k = partner - DrinkAphid;
            if (k >= Aphids.Length()) return false;
            point = Grid.Center(Aphids[k].cell);
            return true;
        }
        if (partner == HabitatItem::Water && HasStream())
        {
            // bergab im Abstandsfeld: geradewegs zum nächsten Wasser
            auto edge = [&](int x, int z) { return StreamEdge[math::clamp(x, 0, Grid.size.x - 1) + Grid.size.x * math::clamp(z, 0, Grid.size.z - 1)]; };
            const float2 rise(edge(cell.x + 1, cell.z) - edge(cell.x - 1, cell.z), edge(cell.x, cell.z + 1) - edge(cell.x, cell.z - 1));
            const float len = math::length(rise);
            if (len < 1e-3f) return false;
            const float go = (math::max(0.0f, edge(cell.x, cell.z)) + 0.5f) * Grid.cell / len;
            point = at - float3(rise.x * go, 0.4f * Grid.cell, rise.y * go);
            return true;
        }
        if (partner < 1 || partner > MaxItems || Item(partner).kind != partner) return false;
        const HabitatItem& it = Item(partner);
        const float3 mid = Grid.Center(int3(it.pos));
        const float2 out = math::normalizesafe(float2(body.x - mid.x, body.z - mid.z), float2(1.0f, 0.0f));
        const float r = it.inner * SoilSdf::WetEdge * Grid.cell;
        point = float3(mid.x + out.x * r, mid.y - 0.4f * Grid.cell, mid.z + out.y * r);
        return true;
    }

    bool Habitat::InReach(int kind, int3 c) const
    {
        if (!On || kind < 1 || kind > MaxItems || Item(kind).kind != kind) return false;
        const HabitatItem& it = Item(kind);
        if (kind == HabitatItem::Water && HasStream()) // überall am Ufer, nicht im Wasser
        {
            if (!Grid.ColumnFree(c.x, c.z)) return false;
            const int col = c.x + Grid.size.x * c.z;
            return StreamEdge[col] >= 0.0f && StreamEdge[col] <= 1.8f && Liquid[col] == 0 && math::abs(c.y - soilRef->InitialHeight[col]) <= 3;
        }
        float dx = (float)c.x - it.pos.x, dz = (float)c.z - it.pos.z;
        float up = kind == HabitatItem::Plant ? 2.0f * it.half.y + 2.0f : 4.0f;
        return dx * dx + dz * dz <= it.reach * it.reach && c.y >= it.pos.y - 2.0f && c.y <= it.pos.y + up;
    }

    int Habitat::SugarAt(int3 c) const
    {
        if (!On) return 0;
        for (int kind : { HabitatItem::SugarWater, HabitatItem::SugarWater2 })
            if (InReach(kind, c) && Item(kind).amount > 0.01f) return kind;
        return 0;
    }

    float Habitat::Drink(int kind, float volume)
    {
        if (!On || (kind != HabitatItem::SugarWater && kind != HabitatItem::SugarWater2 && kind != HabitatItem::Water)) return 0.0f;
        HabitatItem& it = Item(kind);
        float got = math::clamp(volume, 0.0f, it.amount);
        it.amount -= got;
        if (got > 0.0f) Stats[HabitatStat::Drinks]++;
        return got;
    }

    int Habitat::FindAphid(int3 c, float maxDist, float minDrop) const
    {
        if (!On || !InReach(HabitatItem::Plant, c)) return -1;
        int best = -1; float bd = maxDist * maxDist;
        for (int i = 0; i < Aphids.Length(); i++)
        {
            const Aphid& a = Aphids[i];
            if (a.alive == 0 || a.drop < minDrop) continue;
            float3 d = float3(a.cell - c);
            float q = math::dot(d, d);
            if (q <= bd && (best < 0 || q < bd)) { bd = q; best = i; }
        }
        return best;
    }

    float Habitat::TapAphid(int i, float volume)
    {
        if (i < 0 || i >= Aphids.Length() || Aphids[i].alive == 0) return 0.0f;
        Aphid& a = Aphids[i];
        float got = math::clamp(volume, 0.0f, a.drop);
        a.drop -= got;
        a.tapped = 0.0f;
        HabitatItem& it = Item(HabitatItem::Plant);
        it.amount = math::max(0.0f, it.amount - got);
        Care = 1.0f;
        Stats[HabitatStat::Taps]++;
        return got;
    }

    bool Habitat::WantsToEat(Random& r, bool otherSugar, float book) const
    {
        // book: im Zeitraffer steht ein Betasten für viele, die Läuse wachsen ja auch in Kolonietagen
        return On && r.NextFloat() < math::min(0.5f, Settings->aphidEat * math::max(1.0f, book) * (otherSugar ? Settings->aphidEatSugar : 1.0f));
    }

    float Habitat::BroodDryness(int3 cell, bool pupa) const
    {
        return On ? Settings->broodDry * math::max(0.0f, (pupa ? Settings->pupaDryFrom : 1.0f) - NestHumidity(*soilRef, cell, Settings->airHumidity)) : 0.0f;
    }

    /// Wache an den Läusen: Wer gerade gemolken hat, bleibt mit etwas Glück eine Weile am Stängel, bei unbewachten Läusen fast immer.
    /// Sie melkt weiter und geht erst heim, wenn die nächste Melkerin da ist (Novgorodova 2015: bewachte Läuse sind über 95 % der
    /// Zeit nicht allein). Solange jemand da ist, gelten die Läuse als gepflegt.
    void Habitat::GuardAphids(SimWorld& w)
    {
        const HabitatItem& plant = Item(HabitatItem::Plant);
        NativeArray<AntOrder> orders = w.Ants.Orders;
        const NativeArray<Ant>& ants = w.Ants.Ants;
        const NativeArray<AntFood>& food = w.Motion.Food.Food;
        if (!orders.IsCreated() || orders.Length() < ants.Length()) return;
        // Unter 15 Tieren kann das Nest keine als Wache entbehren (Annahme)
        int wanted = AphidCount() > 0 && w.Ants.ActiveAnts() >= 15 ? math::min(Settings->aphidGuards, 1 + w.Ants.ActiveAnts() / 20) : 0, have = 0;
        int3 foot = int3((int)plant.pos.x, (int)plant.pos.y, (int)plant.pos.z);
        // Wer gerade am Erdmantel baut, zählt nicht als Wache: höchstens eine baut, die anderen melken und wachen weiter
        int builders = 0;
        for (int i = 1; i < ants.Length(); i++)
        {
            if (orders[i].kind == OrderKind::Tend && orders[i].stage != 0) builders++;
            else if (orders[i].kind == OrderKind::Tend || orders[i].kind == OrderKind::Beetle) have++;
        }
        auto away = [&](int i) { return math::length(float2((float)ants[i].cell.x - plant.pos.x, (float)ants[i].cell.z - plant.pos.z)); };
        // nur ältere Sammlerinnen, die gerade an einer Laus waren
        auto fit = [&](int i)
        {
            return ants[i].state == AntState::Forage && orders[i].kind == OrderKind::None && away(i) <= plant.reach + 2.0f
                && food.Length() > i && food[i].role == FoodRole::None && food[i].crop > 0.05f && w.Bio[i].water >= 0.6f
                && (w.Foraging.Minds.Length() <= i || w.Foraging.Minds[i].hungerSeen < w.Ants.Settings->foraging.waitHunger); // hungert das Nest, trägt sie den Honigtau gleich heim (Annahme)
        };
        int relief = 0; // so viele könnten eine Wache ablösen
        for (int i = 1; i < ants.Length(); i++) relief += fit(i) ? 1 : 0;
        for (int i = 1; i < ants.Length(); i++)
        {
            const Ant& a = ants[i];
            AntOrder& o = orders[i];
            float dist = away(i);
            if (o.kind == OrderKind::Tend)
            {
                const bool hauls = o.stage != 0 && a.state == AntState::Carry; // trägt gerade einen Krümel für den Erdmantel
                if (!hauls && (a.state != AntState::Forage || have > wanted || (o.time > Settings->aphidGuardTime && (relief > 0 || have > 1)) || w.Bio[i].water < 0.4f)) { if (o.stage != 0) builders--; else have--; o = AntOrder(); continue; }
                Care = 1.0f;
                if (o.stage != 0 || (builders == 0 && have > 1)) // eine bleibt immer bei den Läusen
                {
                    const bool built = o.stage != 0;
                    const bool builds = BuildMantle(w, i);
                    const bool now = o.kind == OrderKind::Tend && o.stage != 0;
                    builders += (int)now - (int)built;
                    have += (int)(o.kind == OrderKind::Tend && o.stage == 0) - (int)!built;
                    if (builds) continue;
                }
                if (dist > 7.0f) { o.walk = OrderWalk::Point; o.target = foot; }
                else if (o.wait <= 0.0f)
                {
                    o.walk = OrderWalk::Wander;
                    if (rng.NextFloat() < 0.4f) o.wait = rng.NextFloat(3.0f, 12.0f);
                    Sip(w, i); // trinkt nebenbei einen Tropfen, davon lebt sie hier draußen
                }
                continue;
            }
            if (have >= wanted || !fit(i)) continue;
            if (rng.NextFloat() >= (have == 0 ? 0.5f : 0.05f)) continue;
            o = AntOrder();
            o.kind = OrderKind::Tend; o.walk = OrderWalk::Wander; o.target = foot;
            if (w.Foraging.Minds.Length() > i) w.Foraging.Minds[i].milker = 1;
            have++; Stats[HabitatStat::GuardShifts]++;
        }
        Stats[HabitatStat::Guards] = have;
    }

    void Habitat::Sip(SimWorld& w, int i)
    {
        AntFood& f = w.Motion.Food.Food[i];
        float space = w.Bio[i].desiredVolume - f.crop;
        if (Aphids.Length() == 0 || space <= 0.0f) return;
        int k = rng.NextInt(0, Aphids.Length());
        float got = TapAphid(k, math::min(0.15f, space));
        if (got <= 0.0f) return;
        float m = Item(HabitatItem::Plant).molar;
        float& molar = w.Motion.Food.CropMolar[i];
        molar = (f.crop * molar + got * m) / (f.crop + got);
        f.crop += got;
        w.Motion.Food.Stats[FoodStat::SugarIn] += (int)(3420.0f * got * m + 0.5f);
    }

    float Habitat::EatAphid(int i)
    {
        if (i < 0 || i >= Aphids.Length() || Aphids[i].alive == 0) return 0.0f;
        if (endless && AphidCount() <= Settings->aphidMin) return 0.0f;
        Aphid& a = Aphids[i];
        float mg = Settings->aphidProtein * (a.ageDays < AphidAdultDays ? 0.5f : 1.0f);
        HabitatItem& it = Item(HabitatItem::Plant);
        it.amount = math::max(0.0f, it.amount - a.drop);
        a.alive = 0; a.drop = 0.0f;
        Stats[HabitatStat::AphidsEaten]++;
        return mg;
    }

    int Habitat::FindPrey(int3 c, float maxDist) const
    {
        int best = -1; float bd = maxDist * maxDist;
        for (int i = 0; i < PreyItems.Length(); i++)
        {
            const Prey& p = PreyItems[i];
            if (p.mg <= 0.0f) continue;
            float3 d = float3(p.cell - c);
            float q = math::dot(d, d);
            if (q <= bd && (best < 0 || q < bd)) { bd = q; best = i; }
        }
        return best;
    }

    float Habitat::TakePrey(int i, float mg)
    {
        if (i < 0 || i >= PreyItems.Length()) return 0.0f;
        Prey& p = PreyItems[i];
        float got = math::clamp(mg, 0.0f, p.mg);
        if (got <= 0.0f) return 0.0f;
        p.mg -= got;
        if (p.mg < 1e-3f) { p.mg = 0.0f; p.refill = 60.0f; }
        HabitatItem& it = Item(HabitatItem::Protein);
        it.amount = math::max(0.0f, it.amount - got);
        Stats[HabitatStat::PreyCuts]++;
        return got;
    }

    void Habitat::Restock(float dt, double days)
    {
        HabitatItem& sugar = Item(HabitatItem::SugarWater);
        HabitatItem& water = Item(HabitatItem::Water);
        HabitatItem& plate = Item(HabitatItem::Protein);
        sugar.endless = water.endless = plate.endless = Item(HabitatItem::Plant).endless = endless;
        // Frischer Honigtropfen, von selbst nur, wenn zwischen zweien genug Ruhe bleibt (im starken Zeitraffer keiner)
        treatLeft = math::max(0.0f, treatLeft - dt);
        if (endless && Settings->treatEvery > 0.0f && days > 0.0 && dt < 1e8f && Settings->treatEvery * dt > 1.5f * Settings->treatTime * (float)days)
        {
            treatIn -= (float)days;
            if (treatIn <= 0.0f) { treatIn = Settings->treatEvery; treatLeft = Settings->treatTime; sugar.amount = sugar.capacity; }
        }
        sugar.molar = treatLeft > 0.0f ? Settings->treatMolar : Settings->sugarMolar;
        if (endless)
        {
            // fällt sichtbar, wird aber lange vor "leer" nachgefüllt
            if (sugar.amount < 0.6f * sugar.capacity) { sugar.amount = sugar.capacity; Stats[HabitatStat::Refills]++; }
            if (water.amount < 0.6f * water.capacity) { water.amount = water.capacity; Stats[HabitatStat::Refills]++; }
        }
        HabitatItem& second = Item(HabitatItem::SugarWater2);
        if (second.kind != HabitatItem::None)
        {
            second.endless = endless; second.molar = beyondSugar ? Settings->sugarMolar : Settings->sugar2Molar;
            if (endless && second.amount < 0.6f * second.capacity) { second.amount = second.capacity; Stats[HabitatStat::Refills]++; }
        }
        int have = 0;
        float sum = 0.0f;
        for (int i = 0; i < PreyItems.Length(); i++) if (PreyItems[i].mg > 0.0f && !(PreyItems[i].placed && PreyItems[i].state == PreyState::Dead)) have++;
        for (int i = 0; i < PreyItems.Length(); i++)
        {
            Prey& p = PreyItems[i];
            if (p.mg > 0.0f)
            {
                p.ageDays += (float)days;
                if (p.state == PreyState::Dead)
                {
                    // Altes räumt der Halter weg. Was er selbst hingelegt hat, bleibt liegen (schimmelt nach ~5 Tagen) und ist nach 14 zerfallen (Annahme).
                    if (p.placed) { if (p.ageDays > 14.0f) { p.mg = 0.0f; p.refill = 20.0f; } }
                    else if (endless && p.ageDays > 2.0f) { p.mg = 0.0f; p.refill = 20.0f; have--; }
                }
                else if (p.ageDays > 14.0f && p.state != PreyState::Held) KillPrey(p); // Altersschwäche
            }
            else if (endless && have < Settings->preyCount)
            {
                p.refill -= dt;
                if (p.refill <= 0.0f || have == 0) { NewPrey(p, PreyKind::FruitFly, soilRef->HeightMap.IsCreated() && dt < 1e8f, rng.NextFloat() < 0.35f); have++; Stats[HabitatStat::Refills]++; }
            }
            sum += p.mg;
        }
        plate.amount = sum;
        plate.capacity = 0.28f * Settings->preyCount;
    }

    // ---- Blattläuse ------------------------------------------------------------------------------------------------

    void Habitat::AddAphid()
    {
        // Läuse gebären lebend: die Junge sitzt neben einer Mutter, nur die erste sucht sich selbst einen Platz
        int n = 0, slot = -1, mother = -1;
        for (int i = 0; i < Aphids.Length(); i++)
        {
            if (Aphids[i].alive == 0) { if (slot < 0) slot = i; continue; }
            n++;
            if (rng.NextFloat() < 1.0f / (float)n) mother = i;
        }
        if (slot < 0) return;
        Aphid a;
        a.ang = mother < 0 ? 4.4f : Aphids[mother].ang + rng.NextFloat(-0.7f, 0.7f);
        a.h = mother < 0 ? 12.0f : Aphids[mother].h + rng.NextFloat(-1.0f, 1.0f);
        a.turn = rng.NextFloat(-0.4f, 0.4f);
        a.alive = 1; a.tapped = 1e6f;
        SeatAphid(a);
        Aphids[slot] = a;
    }

    /// Ameisenlarven im Nest bremsen die Lauskolonie (Insects 2012): voll ab einer Larve je Arbeiterin.
    float Habitat::LarvaBrake() const
    {
        if (world == nullptr || !world->Initialized) return 1.0f;
        int larvae = 0;
        const auto& b = world->Ants.BroodItems;
        for (int i = 0; i < b.Length(); i++) larvae += b[i].stage == Brood::Larva;
        return 1.0f - Settings->aphidLarvaBrake * math::saturate((float)larvae / math::max(1, world->Ants.ActiveAnts()));
    }

    void Habitat::GrowAphids(double days, double seconds, double book)
    {
        const HabitatSettings& s = *Settings;
        // beim Vorspulen (seconds = 0) bleibt die Pflege, wie sie ist
        Care *= math::exp(-(float)seconds / math::max(1.0f, s.aphidCareTime));
        float air = RoomTemperature();
        float warm = math::saturate((air - 8.0f) / 12.0f); // unter 8 °C saugen sie kaum (Annahme), ab 20 °C voll
        int n = AphidCount(), cap = Aphids.Length();
        if (n > 0 && days > 0.0)
        {
            double free = math::min(1.0, math::max(0.0, 2.0 - 2.0 * (double)n / math::max(1, cap))); // ab halb vollem Stängel wird der Platz knapp
            births += n * (0.6931 / math::max(0.1f, s.aphidDoubling)) * free * Care * warm * LarvaBrake() * days;
            losses += n * (double)s.aphidLoss * (1.0f - Care) * days;
            for (; births >= 1.0 && n < cap; births -= 1.0, n++) { AddAphid(); Stats[HabitatStat::AphidsBorn]++; }
            births = math::min(births, 1.0);
            for (; losses >= 1.0; losses -= 1.0)
            {
                if (n <= (endless ? s.aphidMin : 0)) { losses = 0.0; break; }
                for (int i = Aphids.Length() - 1; i >= 0; i--) // vom Rand der Gruppe her
                    if (Aphids[i].alive) { Aphids[i].alive = 0; Aphids[i].drop = 0.0f; break; }
                n--; Stats[HabitatStat::AphidsLost]++;
            }
        }
        else if (n == 0 && endless)
            for (int i = 0; i < math::min(s.aphidMin, cap); i++) AddAphid();
        float sum = 0.0f;
        float make = (float)(s.honeydewPerDay * warm * days / math::max(1.0, book)); // µl je erwachsene Laus, in Handlungs-Mengen
        for (int i = 0; i < Aphids.Length(); i++)
        {
            Aphid& a = Aphids[i];
            if (a.alive == 0) continue;
            a.ageDays += (float)days * warm;
            if (a.ageDays > 28.0f) a.ageDays = 0.0f; // alte Laus stirbt, eine Tochter sitzt am selben Platz (Bestand bleibt gleich)
            a.tapped = math::min(1e6f, a.tapped + (float)seconds);
            a.drop = math::min(s.honeydewDrop, a.drop + make * (a.ageDays < AphidAdultDays ? 0.5f : 1.0f));
            sum += a.drop;
        }
        Item(HabitatItem::Plant).amount = sum;
    }

    /// Schalen und Teller bleiben frei: Körner, die Ameisen dorthin legen oder die hineinrutschen, wischt der Halter weg.
    void Habitat::Wipe(SoilSystem* soil)
    {
        for (int kind : { HabitatItem::SugarWater, HabitatItem::Protein, HabitatItem::Water, HabitatItem::SugarWater2 })
        {
            if (Item(kind).kind == HabitatItem::None || (kind == HabitatItem::Water && HasStream())) continue;
            const HabitatItem& it = Item(kind);
            int r = (int)it.half.x + 1;
            for (int z = (int)it.pos.z - r; z <= (int)it.pos.z + r; z++)
            for (int x = (int)it.pos.x - r; x <= (int)it.pos.x + r; x++)
            {
                float d = math::length(float2(x - it.pos.x, z - it.pos.z));
                if (d > it.half.x || !Grid.ColumnFree(x, z)) continue;
                for (int y = (int)it.pos.y; y < math::min(Grid.size.y, (int)it.pos.y + 20); y++)
                {
                    int i = Grid.Index(x, y, z);
                    if (soil->Cells[i] != CellType::Loose) continue;
                    Stats[HabitatStat::SandWiped] += soil->Fill[i];
                    Stats[HabitatStat::GrainsWiped]++;
                    soil->Carve(int3(x, y, z));
                }
            }
        }
    }

    // ---- Eingriffe des Halters ---------------------------------------------------------------------------------------

    bool Habitat::Keeper(int action, float value)
    {
        if (!On) return false;
        switch (action)
        {
            case KeeperAction::Sugar:
            {
                HabitatItem& it = Item(HabitatItem::SugarWater);
                if (value < 0.0f) { it.amount = 0.0f; endless = false; treatLeft = 0.0f; }
                else { it.amount = it.capacity; treatLeft = Settings->treatTime; treatIn = math::max(treatIn, 0.7f * Settings->treatEvery); }
                break;
            }
            case KeeperAction::Insect:
            {
                if (value < 0.0f)
                {
                    for (int i = 0; i < PreyItems.Length(); i++) PreyItems[i].mg = 0.0f;
                    endless = false;
                }
                else
                {
                    int slot = -1; // freier Platz, sonst das kleinste Stück ersetzen
                    for (int i = 0; i < PreyItems.Length(); i++)
                        if (slot < 0 || PreyItems[i].mg < PreyItems[slot].mg) slot = i;
                    if (slot < 0) return false;
                    const bool dead = (int)value == 3; // 3 = tote Grille: liegt gleich auf dem Teller und springt nicht weg
                    NewPrey(PreyItems[slot], dead ? PreyKind::Cricket : math::clamp((int)value, 0, 2), !dead, true); // lebende fallen auf den Teller und laufen los
                    PreyItems[slot].placed = 1;
                    PreyItems[slot].life *= math::clamp(Settings->preyWeak, 0.05f, 1.0f);
                    if (dead) KillPrey(PreyItems[slot]);
                }
                Restock(0.0f, 0.0);
                break;
            }
            case KeeperAction::Water:
            {
                HabitatItem& it = Item(HabitatItem::Water);
                if (value < 0.0f && HasStream()) return false; // der Bach fließt immer
                if (value < 0.0f) { it.amount = 0.0f; endless = false; break; }
                it.amount = it.capacity;
                const HabitatItem& wet = Item(HabitatItem::WetSide);
                for (int k = -1; k <= 1; k++)
                    soilRef->WaterAt((int)wet.pos.x, (int)(wet.pos.z + k * 0.66f * wet.half.z), (int)math::max(4.0f, wet.half.x), 0.25f);
                break;
            }
            case KeeperAction::Heat: heatTarget = value > 0.0f ? math::min(value, 45.0f) : 0.0f; break;
            case KeeperAction::Room: roomDay = math::clamp(value, 0.0f, 45.0f); break;
            case KeeperAction::Disturb:
                Vibration = math::max(Vibration, math::saturate(value));
                Stress = math::saturate(Stress + 0.1f * math::saturate(value));
                break;
            case KeeperAction::Winter: WinterLeft = math::max(0.0f, value); winterStop = value <= 0.0f; break;
            case KeeperAction::CleanWaste: WasteRequests++; break;
            case KeeperAction::Aphids:
                if (value > 0.0f)
                {
                    for (int n = AphidCount(); n < math::min(Settings->aphidStart, Aphids.Length()); n++) AddAphid();
                    Care = 1.0f;
                }
                else
                {
                    for (int i = 0; i < Aphids.Length(); i++) { Aphids[i].alive = 0; Aphids[i].drop = 0.0f; }
                    Item(HabitatItem::Plant).amount = 0.0f;
                    endless = false;
                }
                break;
            case KeeperAction::Light: LightMode = math::clamp((int)value, 0, 3); break; // die Störung durch plötzliches Licht macht Alarm
            case KeeperAction::Endless: endless = value > 0.0f; break;
            case KeeperAction::Beetle:
                if (value <= 0.0f) { LeaveBeetle(); break; }
                if (Ladybird.There() || Item(HabitatItem::Plant).kind == HabitatItem::None) return false;
                ComeBeetle();
                break;
            default: return false;
        }
        Item(HabitatItem::SugarWater).endless = Item(HabitatItem::Water).endless = Item(HabitatItem::Protein).endless = Item(HabitatItem::Plant).endless = endless;
        return true;
    }
}
