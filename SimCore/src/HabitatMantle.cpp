// Erdmantel um die Läuse am Stängelfuß: L. niger baut aus Krümeln eine Hülle um betreute Läuse (beschrieben für
// Aphis fabae, Völkl 1995). Größe und Bauzeit sind unbelegt, alle Zahlen hier sind Annahmen.
// Gebaut wird von den Wachen am Stängel: Krümel in der Nähe lösen, hintragen, feucht andrücken.
#include "antsim/Habitat.h"
#include "antsim/SimWorld.h"

namespace AntSim
{
    namespace
    {
        // Stufen im Auftrag OrderKind::Tend (0 = nur Wache)
        constexpr byte Fetch = 1, Dig = 2, Bring = 3, Press = 4;
        constexpr float Near = 2.6f;  // so nah (Zellen) muss sie am Krümel oder an der Baustelle sein
        constexpr int OpenHigh = 4;   // Höhe der Öffnung (Zellen)
        constexpr float OpenHalf = 0.6f; // halbe Breite der Öffnung (rad)
        constexpr float PressMoisture = 0.3f; // so feucht drückt sie den Krümel mindestens an (sonst klebt er nicht)
    }

    /// Gehört Zelle q zur Hülle? Dünne Wand mit etwas unruhigem Rand, oben zum Stängel hin geschlossen, zum Nest hin offen.
    bool Habitat::InMantle(int3 q) const
    {
        const HabitatItem& plant = Item(HabitatItem::Plant);
        const int high = Settings->mantleHeight, y = q.y - (int)plant.pos.y;
        if (y < -2 || y >= high) return false;
        const float dx = (float)(q.x - (int)plant.pos.x), dz = (float)(q.z - (int)plant.pos.z), r = math::sqrt(dx * dx + dz * dz);
        if (r > Settings->mantleRadius + 3.0f || r < 1.1f) return false;
        const float ang = math::atan2(dz, dx), h = (float)math::max(0, y);
        // Unruhige Form statt Vase: Umriss und Dicke schwanken mit Winkel und Höhe, unten ist die Wand breiter
        float outer = Settings->mantleRadius + 0.8f * math::sin(2.0f * ang + 0.7f) + 0.5f * math::sin(3.0f * ang + 0.6f * h + 1.9f) + 0.35f * math::sin(5.0f * ang - 0.9f * h);
        float thick = 1.2f + 0.5f * math::sin(4.0f * ang + 0.5f * h + 1.3f);
        const float foot = math::max(0.0f, 1.0f - h / 4.0f);
        outer += 1.2f * foot; thick += 1.2f * foot;
        const float bend = (float)(high - 4) + 1.2f * math::sin(3.0f * ang + 2.1f);
        if (h > bend) { outer = math::max(2.2f, outer - 0.9f * (h - bend)); thick = math::max(thick, 1.4f); }
        if (r > outer || r <= math::max(h > bend ? 1.0f : 2.6f, outer - math::max(1.1f, thick))) return false;
        if (y >= OpenHigh) return true;
        const float to = math::atan2((float)Nest.z - plant.pos.z, (float)Nest.x - plant.pos.x);
        float off = math::abs(ang - to);
        if (off > math::PI_F) off = 2.0f * math::PI_F - off;
        return off > OpenHalf;
    }

    /// Anteil der Hülle, der steht (0..1); low = nur die unteren 5 mm.
    float Habitat::MantleShare(const SoilSystem& soil, bool low) const
    {
        if (!On) return 0.0f;
        const HabitatItem& plant = Item(HabitatItem::Plant);
        const int R = (int)Settings->mantleRadius + 3, y0 = (int)plant.pos.y, y1 = low ? math::min(5, Settings->mantleHeight) : Settings->mantleHeight;
        int all = 0, set = 0;
        for (int y = 0; y < y1; y++)
        for (int z = -R; z <= R; z++)
        for (int x = -R; x <= R; x++)
        {
            int3 q((int)plant.pos.x + x, y0 + y, (int)plant.pos.z + z);
            if (!soil.Grid.InBounds(q) || !InMantle(q)) continue;
            all++; set += !soil.IsAir(q);
        }
        return all > 0 ? (float)set / (float)all : 0.0f;
    }

    /// Nächste Baustelle: tiefste offene Zelle der Hülle, die unten oder seitlich schon Halt hat. -1 = nichts zu tun.
    int Habitat::MantleSite(const SoilSystem& soil)
    {
        const HabitatItem& plant = Item(HabitatItem::Plant);
        const int R = (int)Settings->mantleRadius + 3;
        int best = -1; float least = 1e9f;
        for (int y = -2; y < Settings->mantleHeight; y++)
        {
            for (int z = -R; z <= R; z++)
            for (int x = -R; x <= R; x++)
            {
                int3 q((int)plant.pos.x + x, (int)plant.pos.y + y, (int)plant.pos.z + z);
                if (!soil.Grid.InBounds(q) || !InMantle(q)) continue;
                const int i = soil.Grid.Index(q);
                const byte t = soil.Cells[i];
                if (t == CellType::Solid || (t != CellType::Air && soil.Fill[i] >= CellFill::Full)) continue;
                if (t == CellType::Air)
                {
                    int side = 0;
                    for (int f = 0; f < 4; f++)
                    {
                        int3 n = q + (f == 0 ? int3(1, 0, 0) : f == 1 ? int3(-1, 0, 0) : f == 2 ? int3(0, 0, 1) : int3(0, 0, -1));
                        side += soil.Grid.InBounds(n) && !soil.IsAir(n);
                    }
                    if (soil.IsAir(q - int3(0, 1, 0)) && side == 0) continue;
                }
                float v = (float)y + 2.5f * rng.NextFloat() - (t != CellType::Air ? 2.0f : 0.0f); // angefangene Zellen zuerst
                if (v < least) { least = v; best = i; }
            }
            if (best >= 0 && least < (float)y - 1.0f) break; // höher wird es nicht besser
        }
        return best;
    }

    /// Woher der Krümel kommt: herabgefallenes in der Hülle zuerst, sonst die oberste Schicht rundherum.
    int Habitat::MantleSource(const SoilSystem& soil)
    {
        const HabitatItem& plant = Item(HabitatItem::Plant);
        for (int k = 0; k < 40; k++)
        {
            const bool inside = k < 8;
            const float a = rng.NextFloat(0.0f, 2.0f * math::PI_F), R = Settings->mantleRadius;
            const float r = inside ? rng.NextFloat(1.5f, R - 1.5f) : rng.NextFloat(R + 3.5f, R + 11.0f);
            const int x = (int)math::floor(plant.pos.x + r * math::cos(a)), z = (int)math::floor(plant.pos.z + r * math::sin(a));
            int3 q(x, (int)plant.pos.y + (inside ? 3 : 6), z);
            if (!soil.Grid.InBounds(q)) continue;
            while (q.y > 0 && soil.IsAir(q)) q.y--;
            const int i = soil.Grid.Index(q);
            const byte t = soil.Cells[i];
            if (t == CellType::Air || t == CellType::Solid || InMantle(q)) continue;
            if (inside ? t != CellType::Loose : q.y < soil.InitialHeight[soil.Grid.Column(q)] - 2) continue; // nur flach abtragen
            if (Blocked(Liquid, soil.Grid.Column(q), q.y + 1)) continue;
            return i;
        }
        return -1;
    }

    /// Eine Ladung feucht andrücken: die Zelle wird fester Boden mit Füllstand (eine lose Zelle am Platz wird mit verfestigt).
    bool Habitat::PressLoad(SoilSystem& soil, int cell, float moist)
    {
        SoilEdit e = soil.Edit();
        const byte t = e.cells[cell];
        const int f = t == CellType::Air ? 0 : (int)e.fill[cell];
        if (t == CellType::Solid || f >= CellFill::Full) return false;
        e.moisture[cell] = (e.moisture[cell] * (float)f + math::max(moist, PressMoisture)) / (float)(f + 1);
        e.cells[cell] = CellType::Soil;
        e.fill[cell] = (byte)(f + 1);
        SoilUtil::MarkChanged(e.grid, e.grid.Coord(cell), e.chunkDirty, e.chunkActive, e.chunkLayers, e.chunkWet, e.columnDirty, e.activeTicks);
        return true;
    }

    /// Ein Schritt der Wache i am Erdmantel (einmal je Sekunde). true = sie baut gerade, false = sie soll nur wachen.
    bool Habitat::BuildMantle(SimWorld& w, int i)
    {
        AntOrder& o = w.Ants.Orders[i];
        Ant& a = w.Ants.Ants[i];
        SoilSystem& soil = w.Soil;
        NativeArray<byte>& loads = w.Ants.CarryLoads;
        if (!Settings->mantleOn || !soil.Fill.IsCreated() || i >= loads.Length()) return false;
        auto aim = [&](byte stage, int cell) { o.stage = stage; o.item = cell; o.target = soil.Grid.Coord(cell); o.walk = OrderWalk::Point; o.wait = 0.0f; };
        auto close = [&] { return math::length(float3(a.cell - o.target)) <= Near; };
        switch (o.stage)
        {
            case Fetch:
                if (rng.NextFloat() < 0.02f) { o.stage = 0; return false; } // findet nicht hin
                if (close()) { o.stage = Dig; o.walk = OrderWalk::Stay; o.wait = rng.NextFloat(4.0f, 9.0f); }
                return true;
            case Dig:
            {
                if (o.wait > 0.0f) return true;
                // Im Zeitraffer steht ein Gang für mehrere (wie beim Graben)
                int want = (int)math::clamp((float)w.Clock.book + rng.NextFloat(), 1.0f, 40.0f), got = 0;
                float m = 0.0f, sum = 0.0f;
                SoilEdit e = soil.Edit();
                while (got < want && e.TakeLoad(o.item, m)) { got++; sum += m; }
                const int site = got > 0 ? MantleSite(soil) : -1;
                if (got == 0) { o.stage = 0; return false; }
                loads[i] = (byte)got; a.carriedMoisture = sum / (float)got;
                a.state = AntState::Carry; a.surfaceSteps = 0; a.carryTime = 0.0f;
                if (site < 0) { o = AntOrder(); return true; } // nichts mehr zu bauen: legt den Krümel irgendwo ab
                aim(Bring, site);
                return true;
            }
            case Bring:
                a.carryTime = 0.0f;
                if (rng.NextFloat() < 0.01f) { o = AntOrder(); return true; }
                if (close()) { o.stage = Press; o.walk = OrderWalk::Stay; o.wait = rng.NextFloat(2.0f, 5.0f); }
                return true;
            case Press:
            {
                if (o.wait > 0.0f) return true;
                bool taken = false; // steht gerade jemand in der Zelle?
                const NativeArray<Ant>& ants = w.Ants.Ants;
                for (int k = 0; k < ants.Length() && !taken; k++)
                    taken = ants[k].state != AntState::Unborn && math::all(ants[k].cell == o.target);
                int left = loads[i];
                while (!taken && left > 0 && PressLoad(soil, o.item, a.carriedMoisture)) left--;
                loads[i] = (byte)left;
                if (left > 0)
                {
                    const int site = MantleSite(soil);
                    if (site < 0) o = AntOrder(); else aim(Bring, site);
                    return true;
                }
                a.state = AntState::Forage;
                o.stage = 0; o.item = -1; o.walk = OrderWalk::Wander;
                return false;
            }
            default:
            {
                if (a.state != AntState::Forage || rng.NextFloat() >= Settings->mantleRate || AphidCount() == 0) return false;
                if (MantleSite(soil) < 0) return false;
                const int from = MantleSource(soil);
                if (from < 0) return false;
                aim(Fetch, from);
                return true;
            }
        }
    }
}
