// Kleiner Bach an der rechten Seite (streamOn): entspringt über eine Felsstufe hinten rechts (Wasserfall), läuft nach vorn
// in einen Tümpel. Er ersetzt die Wasserschale. Das Bett ist dicht (feste Zellen), begehbar ist nur das Ufer.
// Lauf und Felsen kommen aus BachShapes.inc (Tools/Deko/bach_backen.py), der Wasserspiegel folgt dem Gelände.
//
// Ameisen: Sie meiden offenes Wasser und trinken am Rand. Selten rutscht eine hinein. Lasius niger ist als Schwimmerin nicht
// vermessen; die etwa gleich große Lasius alienus gilt als schwach (Handlon 2015). Darum hier: sie treibt mit der Strömung,
// rudert langsam zum nächsten Ufer, klettert hinaus und putzt sich. Keine ertrinkt (Annahme; Kolonien überstehen Hochwasser
// gut, Hertzog 2016). Alle Tempi und Zeiten sind Annahmen.
#include "antsim/Habitat.h"
#include "antsim/SimWorld.h"
#include <functional>
#include <queue>
#include <utility>

namespace AntSim
{
    namespace
    {
#include "antsim/BachShapes.inc"
        constexpr int LaufCount = (int)(sizeof(BachLauf) / sizeof(BachLauf[0]));
        constexpr int RockX = 175, RockZ = 104; // Spalte, auf die sich die Felsstufe bezieht
        constexpr int SizeX = 200, SizeZ = 120; // für dieses Becken gezeichnet
        constexpr float Bank = 11.5f;           // so breit läuft das Ufer ins Gelände aus (Zellen)
        constexpr float FarEdge = 99.0f;

        /// Glattes, festes Rauschen um 0 (etwa -1..1), damit das Ufer nicht wie mit dem Zirkel gezogen aussieht.
        float Wave(float x, float z, float size, float seed)
        {
            const float k = 2.0f * math::PI_F / size;
            return (math::sin(k * (0.83f * x + 0.55f * z) + seed) + math::sin(k * 1.37f * (-0.42f * x + 0.91f * z) + 2.3f * seed) +
                    math::sin(k * 1.91f * (0.97f * x - 0.24f * z) + 4.1f * seed)) / 2.2f;
        }
    }

    const DecoField* Habitat::StreamRock() { return &DecoInfoBachfels; }

    bool Habitat::StreamFits() const { return Settings->streamOn && !Grid.Round() && Grid.size.x == SizeX && Grid.size.z == SizeZ; }

    /// Nächste Stelle der Bachmitte: Nummer, Abstand und Richtung des Laufs.
    int Habitat::StreamNear(float x, float z, float& dist, float2& along) const
    {
        int best = 0; float bd = 1e9f;
        float2 on(0.0f, 0.0f);
        for (int i = 0; i + 1 < (int)Stream.size(); i++)
        {
            const float2 a(Stream[i].pos.x, Stream[i].pos.z), b(Stream[i + 1].pos.x, Stream[i + 1].pos.z);
            const float2 ab = b - a;
            const float t = math::saturate(math::dot(float2(x, z) - a, ab) / math::max(1e-4f, math::dot(ab, ab)));
            const float2 q = a + ab * t;
            const float d = math::length(float2(x, z) - q);
            if (d < bd) { bd = d; best = t < 0.5f ? i : i + 1; on = q; along = math::normalizesafe(ab, float2(0.0f, -1.0f)); }
        }
        dist = bd;
        return best;
    }

    /// Wo das Wasser fällt, samt ein paar Zellen ringsum: Dort strömt es zu stark, und der Fels ist glitschig.
    void Habitat::FillFall(float3 rock)
    {
        if (Fall.IsCreated()) Fall.Dispose();
        Fall = NativeArray<int>(Grid.ColumnCount());
        const int h = (int)rock.y;
        for (const auto& f : BachFilm)
        {
            const int x = (int)rock.x + f[0], z = (int)rock.z + f[1];
            if (!Grid.ColumnFree(x, z)) continue;
            Fall[x + Grid.size.x * z] = math::max(1, h + f[2]) | math::min(Grid.size.y - 1, h + f[3]) << 16;
        }
    }

    void Habitat::BuildStream(SoilSystem* soil)
    {
        const int sx = Grid.size.x, sz = Grid.size.z;
        auto Ground = [&](int x, int z) { const int c = x + sx * z; const float e = soil->StartSurface.IsCreated() ? soil->StartSurface[c] : 0.0f; return e > 0.0f ? e : (float)soil->InitialHeight[c]; };
        // Wasserspiegel: etwas unter dem mittleren Gelände, immer bergab, mit zwei kleinen Schwellen
        Stream.resize((size_t)LaufCount);
        float way = 0.0f, low = 1e9f;
        for (int i = 0; i < LaufCount; i++)
        {
            StreamPoint& p = Stream[i];
            const float x = BachLauf[i][0], z = BachLauf[i][1];
            if (i > 0) way += math::length(float2(x - BachLauf[i - 1][0], z - BachLauf[i - 1][1]));
            float sum = 0.0f; int n = 0;
            for (int dz = -12; dz <= 12; dz += 2)
                for (int dx = -12; dx <= 12; dx += 2)
                    if (Grid.ColumnFree((int)x + dx, (int)z + dz)) { sum += Ground((int)x + dx, (int)z + dz); n++; }
            low = math::min(low, sum / (float)math::max(1, n) - 1.3f);
            if (i > 0) low = math::min(low, Stream[0].pos.y - 0.025f * way);
            p.pos = float3(x, low, z); p.half = BachLauf[i][2]; p.depth = BachLauf[i][3]; p.way = way;
        }
        for (StreamPoint& p : Stream)
            for (float at : { 26.0f, 50.0f }) p.pos.y -= 0.5f / (1.0f + math::exp(at - p.way));

        const float m = math::saturate(soil->Settings->startMoisture);
        StreamEdge = NativeArray<float>(Grid.ColumnCount());
        for (int z = 0; z < sz; z++)
        for (int x = 0; x < sx; x++)
        {
            const int col = x + sx * z;
            StreamEdge[col] = FarEdge;
            if (!Grid.ColumnFree(x, z)) continue;
            float d; float2 along;
            const StreamPoint& p = Stream[StreamNear((float)x, (float)z, d, along)];
            const float half = p.half * (1.0f + 0.10f * Wave((float)x, (float)z, 30.0f, 3.0f) + 0.05f * Wave((float)x, (float)z, 11.0f, 4.0f));
            const float edge = d - half;
            StreamEdge[col] = edge;
            // hinter der Felsstufe eine Kuppe, an der die Felsen lehnen
            const float mx = ((float)x + 0.5f - 177.0f) / 19.0f, mz = ((float)z + 0.5f - 111.0f) / 11.5f;
            const float mound = 17.5f * math::exp(-math::pow(mx * mx + mz * mz, 1.4f));
            if (edge > Bank && mound < 0.2f) continue;
            const float old = Ground(x, z), water = p.pos.y, land = math::max(old + mound, water + 0.5f);
            const float k = math::saturate(edge / Bank);
            const float want = edge < 0.0f ? water : water + 0.3f + (land - water - 0.3f) * (k * k * (3.0f - 2.0f * k));
            const int from = soil->InitialHeight[col], to = math::clamp((int)math::round(want), 8, Grid.size.y - 12);
            for (int y = from; y < to; y++) { const int i = Grid.Index(x, y, z); soil->Cells[i] = CellType::Soil; soil->Moisture[i] = m; soil->Fill[i] = CellFill::Full; }
            for (int y = to; y < from; y++) { const int i = Grid.Index(x, y, z); soil->Cells[i] = CellType::Air; soil->Moisture[i] = 0.0f; soil->Fill[i] = 0; }
            soil->InitialHeight[col] = to;
            if (soil->StartSurface.IsCreated()) soil->StartSurface[col] = math::clamp(want, (float)to - 0.49f, (float)to + 0.49f);
            if (edge >= 0.0f) continue;
            for (int y = math::max(0, to - 3 - (int)math::ceil(p.depth)); y < to; y++) soil->SetSolid(int3(x, y, z), true);
            Liquid[col] = to;
        }

        // Felsstufe: sitzt mit ihrer Höhe 0 auf dem Wasser des Beckens
        streamRock.assign((size_t)Grid.ColumnCount(), 0);
        const int h = Liquid[RockX + sx * (RockZ - 10)] != 0 ? Liquid[RockX + sx * (RockZ - 10)] : (int)math::round(Stream[0].pos.y);
        streamAt = float3((float)RockX + 0.5f, (float)h, (float)RockZ + 0.5f);
        for (const DecoColumn& c : DecoBachfels)
        {
            const int x = RockX + c.dx, z = RockZ + c.dz;
            if (!Grid.ColumnFree(x, z)) continue;
            const int col = x + sx * z, top = math::min(h + c.hi, Grid.size.y - 8);
            if (top <= soil->InitialHeight[col]) continue;
            for (int y = math::max(1, math::min(h + c.lo, soil->InitialHeight[col] - 1)); y < top; y++) soil->SetSolid(int3(x, y, z), true);
            soil->InitialHeight[col] = top;
            Liquid[col] = 0;
            streamRock[col] = 1;
        }
        FillFall(streamAt);

        // Trinkstelle, die sich die Sammlerinnen merken: das Ufer, das der Mitte am nächsten liegt
        HabitatItem& it = Item(HabitatItem::Water);
        const float2 mid = Grid.PlaceXZ(0.5f, 0.45f);
        float best = 1e9f;
        for (int z = 0; z < sz; z++)
            for (int x = 0; x < sx; x++)
            {
                const int col = x + sx * z;
                if (StreamEdge[col] < 0.2f || StreamEdge[col] > 1.6f || streamRock[col] != 0) continue;
                const float d = math::length(float2((float)x, (float)z) - mid);
                if (d < best) { best = d; it.pos = float3((float)x, (float)soil->InitialHeight[col], (float)z); }
            }
        it.half = float3(1.0f, 0.5f, 1.0f);
        it.inner = 0.0f; // 0 = Bach, sonst Wasserschale
        it.reach = 5.0f;
    }

    /// Landwege um den Bach: von jeder Spalte zur linken und zur rechten Seite. Direkt an der Wasserkante und bergauf zählt ein
    /// Schritt mehr, damit die Tiere nicht alle auf der letzten Zelle vor dem Wasser laufen (Zahlen sind Annahmen).
    void Habitat::StreamWays()
    {
        const int sx = Grid.size.x, sz = Grid.size.z, n = Grid.ColumnCount();
        const NativeArray<int>& ground = soilRef->InitialHeight;
        auto Fill = [&](std::vector<float>& way, int x0, int z0)
        {
            way.assign((size_t)n, 1e9f);
            typedef std::pair<float, int> Entry;
            std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
            way[(size_t)(x0 + sx * z0)] = 0.0f;
            open.push(Entry(0.0f, x0 + sx * z0));
            while (!open.empty())
            {
                const Entry e = open.top(); open.pop();
                const int c = e.second, x = c % sx, z = c / sx;
                if (e.first > way[(size_t)c]) continue;
                for (int dz = -1; dz <= 1; dz++)
                    for (int dx = -1; dx <= 1; dx++)
                    {
                        const int nx = x + dx, nz = z + dz;
                        if ((dx == 0 && dz == 0) || nx < 0 || nz < 0 || nx >= sx || nz >= sz || !Grid.ColumnFree(nx, nz)) continue;
                        const int k = nx + sx * nz;
                        if (Liquid[k] != 0 || StreamEdge[k] < 0.0f || (Fall.IsCreated() && Fall[k] != 0)) continue; // auch nicht durch den Wasserfall
                        const float shore = StreamEdge[k] < 5.0f ? 2.0f * (1.0f - StreamEdge[k] / 5.0f) : 0.0f;
                        const float cost = (dx != 0 && dz != 0 ? 1.414f : 1.0f) * (1.0f + shore) + 0.5f * (float)math::abs(ground[k] - ground[c]);
                        if (e.first + cost < way[(size_t)k]) { way[(size_t)k] = e.first + cost; open.push(Entry(way[(size_t)k], k)); }
                    }
            }
        };
        Fill(wayLeft, SizeX / 2, SizeZ / 2);
        Fill(wayRight, SizeX - 5, SizeZ / 2);
    }

    /// Beim Start werden große Kolonien über die ganze Fläche verstreut. Jenseits des Bachs kämen sie nie zum Nest und drängten sich
    /// zu Dutzenden am Ufer (PC-Runde 25), andere säßen gleich im Wasser. Sie bekommen einen Platz auf der Nestseite, mit etwas Abstand zum Wasser.
    void Habitat::NearBank(SimWorld& w)
    {
        if (!HasStream()) return;
        StreamWays();
        const int sx = Grid.size.x;
        for (int i = 1; i < w.Ants.Ants.Length(); i++)
        {
            Ant& a = w.Ants.Ants[i];
            if (a.state == AntState::Unborn || !Grid.InBounds(a.cell) || (!AcrossStream(Grid.Column(a.cell)) && StreamEdge[Grid.Column(a.cell)] >= 0.0f)) continue;
            if (a.cell.y < soilRef->HeightMap[Grid.Column(a.cell)]) continue; // im Boden: dort führen Gänge heim
            for (int t = 0; t < 200; t++)
            {
                const int x = swimRng.NextInt(2, sx - 2), z = swimRng.NextInt(2, Grid.size.z - 2), col = x + sx * z;
                if (!Grid.ColumnFree(x, z) || Liquid[col] != 0 || StreamEdge[col] < 6.0f || wayLeft[(size_t)col] >= 1e9f) continue;
                const int3 c(x, soilRef->HeightMap[col] + 1, z);
                if (!Grid.InBounds(c) || !soilRef->IsAir(c)) continue;
                a.cell = c; a.prev = c;
                break;
            }
        }
    }

    float3 Habitat::AroundStream(int3 from, float3 to) const
    {
        const int sx = Grid.size.x;
        if (!HasStream() || (int)wayLeft.size() != Grid.ColumnCount() || !Grid.ColumnFree(from.x, from.z)) return to;
        if (StreamEdge[from.x + sx * from.z] > 10.0f) return to; // noch weit weg: geradeaus, bis sie das Wasser bemerkt
        const float dx = to.x - (float)from.x, dz = to.z - (float)from.z;
        const int steps = (int)math::ceil(math::max(math::abs(dx), math::abs(dz)));
        bool wet = false;
        for (int i = 1; i < steps && !wet; i++)
        {
            const float t = (float)i / (float)steps;
            const int x = (int)math::floor((float)from.x + dx * t + 0.5f), z = (int)math::floor((float)from.z + dz * t + 0.5f);
            if (Grid.ColumnFree(x, z)) wet = StreamEdge[x + sx * z] < 0.0f;
        }
        if (!wet) return to;
        const int tx = math::clamp((int)to.x, 0, sx - 1), tz = math::clamp((int)to.z, 0, Grid.size.z - 1), goal = tx + sx * tz;
        const std::vector<float>& way = wayLeft[(size_t)goal] <= wayRight[(size_t)goal] ? wayLeft : wayRight;
        // drei Schritte bergab im Landweg: glatter als nur der nächste Nachbar
        int x = from.x, z = from.z;
        for (int s = 0; s < 3; s++)
        {
            int bx = x, bz = z; float best = way[(size_t)(x + sx * z)];
            for (int j = -1; j <= 1; j++)
                for (int i = -1; i <= 1; i++)
                {
                    const int nx = x + i, nz = z + j;
                    if (nx < 0 || nz < 0 || nx >= sx || nz >= Grid.size.z) continue;
                    const float w = way[(size_t)(nx + sx * nz)];
                    if (w < best) { best = w; bx = nx; bz = nz; }
                }
            x = bx; z = bz;
        }
        if (x == from.x && z == from.z) return to;
        return float3((float)x, (float)from.y, (float)z);
    }

    /// Rutschen, treiben, an Land gehen. Jeden Tick.
    void Habitat::SwimAnts(SimWorld& w, float dt)
    {
        if (!HasStream()) return;
        if ((int)wayLeft.size() != Grid.ColumnCount()) StreamWays(); // nach Aufbau, Laden oder Anstecken
        NativeArray<AntOrder> orders = w.Ants.Orders;
        NativeArray<Ant> ants = w.Ants.Ants;
        if (!orders.IsCreated() || orders.Length() < ants.Length()) return;
        const int sx = Grid.size.x;

        // Wer auf anderem Weg im Wasser landet (vom Halm oder Fels gefallen, dort eingesetzt), treibt genauso. Sonst säße er fest
        // und verdurstete mitten im Bach, denn auf Wasserzellen kann keine Ameise gehen.
        if (w.Tick % 20 == 0)
            for (int i = 1; i < ants.Length(); i++)
            {
                const Ant& a = ants[i];
                if (a.state == AntState::Unborn || orders[i].kind == OrderKind::Swim || !Grid.InBounds(a.cell)) continue;
                const int col = Grid.Column(a.cell);
                if (StreamEdge[col] < 0.0f && Blocked(Liquid, col, a.cell.y)) Swim(w, i);
            }

        if (w.Tick % 20 == 0 && Settings->streamSlip > 0.0f)
            for (int i = 1; i < ants.Length(); i++)
            {
                const Ant& a = ants[i];
                if (a.state != AntState::Forage || orders[i].kind != OrderKind::None || !Grid.InBounds(a.cell)) continue;
                const int col = Grid.Column(a.cell);
                if (StreamEdge[col] > 1.6f || Liquid[col] != 0 || a.cell.y > soilRef->InitialHeight[col] + 3) continue;
                if (swimRng.NextFloat() >= Settings->streamSlip * 20.0f * dt) continue;
                Swim(w, i);
            }

        // Auf der falschen Seite angetrieben: zu Fuß führt kein Weg heim. Wer dort am Ufer steht, geht irgendwann selbst ins Wasser.
        if (w.Tick % 20 == 0 && Settings->streamHome > 0.0f)
            for (int i = 1; i < ants.Length(); i++)
            {
                const Ant& a = ants[i];
                if (a.state == AntState::Unborn || orders[i].kind != OrderKind::None || !Grid.InBounds(a.cell)) continue;
                const int col = Grid.Column(a.cell);
                if (StreamEdge[col] > 2.5f || Liquid[col] != 0 || !AcrossStream(col) || a.cell.y < soilRef->HeightMap[col] || a.cell.y > soilRef->InitialHeight[col] + 3) continue;
                if (swimRng.NextFloat() >= Settings->streamHome * 20.0f * dt) continue;
                Swim(w, i);
            }

        for (size_t k = 0; k < Swimmers.size();)
        {
            Swimmer& s = Swimmers[k];
            const bool gone = s.ant >= ants.Length() || ants[s.ant].state == AntState::Unborn || !Grid.InBounds(ants[s.ant].cell);
            s.time += dt;
            if (gone || (s.ashore && s.time >= s.rest))
            {
                if (!gone && orders[s.ant].kind == OrderKind::Swim) orders[s.ant] = AntOrder();
                Swimmers[k] = Swimmers.back(); Swimmers.pop_back();
                continue;
            }
            Ant& a = ants[s.ant];
            AntOrder& o = orders[s.ant];
            k++;
            if (s.ashore && o.kind != OrderKind::Swim) { s.rest = 0.0f; continue; } // Alarm geht vor
            o.kind = OrderKind::Swim; o.walk = OrderWalk::Stay; o.stage = s.ashore ? 1 : 0; o.item = -1; o.wait = 0.0f;
            a.progress = math::min(1.0f, a.progress + (s.ashore ? 8.0f : 14.0f) * dt / math::max(0.5f, a.stepLength));
            if (s.ashore) continue;

            float dist; float2 along;
            const StreamPoint& p = Stream[StreamNear(s.pos.x, s.pos.y, dist, along)];
            const float r = math::min(1.0f, dist / math::max(1.0f, p.half));
            // Gleich viel Wasser überall: im schmalen, flachen Lauf schnell, im Tümpel fast still. Am Rand bremst das Ufer.
            const float flow = math::min(14.0f, 160.0f / math::max(1.0f, p.half * p.depth)) * (1.0f - 0.6f * r * r) * (p.way > Stream.back().way - 6.0f ? 0.0f : 1.0f)
                * math::saturate((s.pos.y - 8.0f) / 6.0f); // vor der Scheibe staut es sich, sonst hingen sie dort fest
            const float2 center(p.pos.x, p.pos.z);
            float2 out = math::normalizesafe(float2(s.pos.x, s.pos.y) - center, float2(-1.0f, 0.0f));
            out = math::normalizesafe(out - along * math::dot(out, along), float2(-along.y, along.x));
            // Sie rudert zur Nestseite, auch wenn das andere Ufer näher ist (Annahme: sie richtet sich nach dem, was sie vom Heimweg kennt)
            const float half = p.half + 6.0f;
            const int hx = (int)math::floor(center.x + out.x * half + 0.5f), hz = (int)math::floor(center.y + out.y * half + 0.5f);
            if (Grid.ColumnFree(hx, hz) && AcrossStream(hx + sx * hz)) out = -out;
            const float paddle = s.time < 3.0f ? 0.0f : Settings->streamPaddle * (0.7f + 0.3f * math::sin(5.0f * s.time)); // erst zappeln
            const float2 move = (along * flow + out * paddle) * dt;
            a.heading = math::normalizesafe(a.heading + (float3(out.x, 0.0f, out.y) - a.heading) * math::min(1.0f, 1.5f * dt), a.heading);
            auto Go = [&](float2 to)
            {
                const int x = (int)math::floor(to.x + 0.5f), z = (int)math::floor(to.y + 0.5f);
                if (!Grid.ColumnFree(x, z)) return false;
                if (x == a.cell.x && z == a.cell.z) { s.pos = to; return true; }
                const int col = x + sx * z;
                const bool water = Liquid[col] != 0 && StreamEdge[col] < 0.0f;
                int y = water ? Liquid[col] : soilRef->HeightMap[col] + 1;
                if (math::abs(y - a.cell.y) > (water ? 2 : 3) || (!water && Liquid[col] != 0)) return false;
                const int3 c(x, y, z);
                if (!Grid.InBounds(c) || soilRef->Cells[Grid.Index(c)] != CellType::Air) return false;
                a.prev = a.cell; a.cell = c; a.progress = 0.0f; a.stepLength = math::length(float3(a.cell - a.prev));
                s.pos = to;
                if (!water) { s.ashore = 1; s.time = 0.0f; s.rest = swimRng.NextFloat(8.0f, 25.0f); o.stage = 1; Stats[HabitatStat::SwamAshore]++; }
                return true;
            };
            if (Go(s.pos + move)) continue;
            // Fels oder Steilwand: daran entlang, sonst ein Stück zurück zur Mitte
            if (Go(s.pos + along * (math::max(2.0f, flow) * dt))) continue;
            Go(s.pos + math::normalizesafe(center - s.pos, along) * (3.0f * dt));
        }
    }

    /// Ameise i fällt ins Wasser neben ihr. false = kein Wasser in der Nähe.
    bool Habitat::Swim(SimWorld& w, int i)
    {
        if (!HasStream() || i < 1 || i >= w.Ants.Ants.Length()) return false;
        Ant& a = w.Ants.Ants[i];
        int3 best(-1, 0, 0); float bd = 1e9f;
        for (int dz = -3; dz <= 3; dz++)
            for (int dx = -3; dx <= 3; dx++)
            {
                const int x = a.cell.x + dx, z = a.cell.z + dz;
                if (!Grid.ColumnFree(x, z)) continue;
                const int col = x + Grid.size.x * z;
                if (Liquid[col] == 0 || StreamEdge[col] > -1.0f || math::abs(Liquid[col] - a.cell.y) > 4) continue;
                float d0; float2 along;
                if ((float)Liquid[col] > Stream[StreamNear((float)x, (float)z, d0, along)].pos.y + 2.0f) continue; // Wasserfilm auf dem Fels
                if (soilRef->Cells[Grid.Index(x, Liquid[col], z)] != CellType::Air) continue;
                const float d = (float)(dx * dx + dz * dz);
                if (d < bd) { bd = d; best = int3(x, Liquid[col], z); }
            }
        if (best.x < 0) return false;
        for (const Swimmer& s : Swimmers) if (s.ant == i) return false;
        Swimmer s;
        s.ant = i; s.pos = float2((float)best.x, (float)best.z);
        a.prev = a.cell; a.cell = best; a.progress = 0.0f; a.stepLength = math::length(float3(a.cell - a.prev));
        AntOrder& o = w.Ants.Orders[i];
        o = AntOrder(); o.kind = OrderKind::Swim; o.walk = OrderWalk::Stay;
        Swimmers.push_back(s);
        Stats[HabitatStat::Swims]++;
        return true;
    }

    /// Sandkörner, die ins Wasser gefallen sind, sinken ab.
    void Habitat::WipeStream(SoilSystem* soil)
    {
        if (!HasStream()) return;
        for (int col = 0; col < Liquid.Length(); col++)
        {
            if (Liquid[col] == 0 || StreamEdge[col] >= 0.0f) continue;
            const int x = col % Grid.size.x, z = col / Grid.size.x;
            for (int y = Liquid[col]; y < math::min(Grid.size.y, Liquid[col] + 20); y++)
            {
                const int i = Grid.Index(x, y, z);
                if (soil->Cells[i] != CellType::Loose) continue;
                Stats[HabitatStat::SandWiped] += soil->Fill[i];
                Stats[HabitatStat::GrainsWiped]++;
                soil->Carve(int3(x, y, z));
            }
        }
    }
}
