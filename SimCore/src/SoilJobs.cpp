// Portiert aus Assets/AntSim/Runtime/SoilJobs.cs (bitgleich, siehe SimCore/PORTING.md).
#include "antsim/SoilJobs.h"
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#define ANTSIM_SSE 1
#else
#define ANTSIM_SSE 0
#endif

namespace AntSim
{
    // ------------------------------------------------------------------ HeightMapJob
    void HeightMapJob::Execute(int col)
    {
        if (!all && columnDirty[col] == 0) return;
        columnDirty[col] = 0;
        int x = col % grid.size.x;
        int z = col / grid.size.x;
        int h = -1;
        // Schlauch zwischen zwei Terrarien: innen gilt als draußen, obwohl Glas darüber ist
        if (grid.TubeColumn(x, z)) { heightMap[col] = grid.tubeY - grid.tubeR - 1; return; }
        // Unter dem Erdmantel am Stängel ist man draußen, nicht im Nest: dort zählt der Boden statt des Dachs
        const float sx = (float)x - shelter.x, sz = (float)z - shelter.z;
        if (shelter.y > 0.0f && sx * sx + sz * sz <= shelter.y)
        {
            for (h = math::max(-1, initialHeight[col] - 4); h + 1 < grid.size.y && cells[grid.Index(x, h + 1, z)] != CellType::Air; h++) {}
            heightMap[col] = h;
            return;
        }
        for (int y = grid.size.y - 1; y >= 0; y--)
        {
            if (cells[grid.Index(x, y, z)] != CellType::Air)
            {
                h = y;
                break;
            }
        }
        // Unter einem angedrückten Dach über dem alten Boden ist man draußen, nicht im Nest (sonst ruhen und graben sie dort).
        // Lose Hügel zählen weiter ganz.
        const int ground = initialHeight[col];
        while (h > ground && cells[grid.Index(x, h, z)] == CellType::Soil)
        {
            int y = h;
            while (y >= ground && cells[grid.Index(x, y, z)] != CellType::Air) y--;
            if (y < ground) break; // steht auf dem Boden: kein Dach
            while (y >= 0 && cells[grid.Index(x, y, z)] == CellType::Air) y--;
            if (y < ground - 4) break; // darunter liegt ein Schacht
            h = y;
        }
        heightMap[col] = h;
    }

    // ------------------------------------------------------------------ GrainPhysicsJob
    void GrainPhysicsJob::Execute()
    {
        const int S = GridInfo::ChunkSize;
        for (int cy = 0; cy < grid.chunks.y; cy++)
        for (int cz = 0; cz < grid.chunks.z; cz++)
        for (int cx = 0; cx < grid.chunks.x; cx++)
        {
            int chunk = grid.ChunkIndex(int3(cx, cy, cz));
            if (!fullSweep && chunkActive[chunk] == 0) continue;

            int y0 = cy * S, y1 = math::min(y0 + S, grid.size.y);
            int z0 = cz * S, z1 = math::min(z0 + S, grid.size.z);
            int x0 = cx * S, x1 = math::min(x0 + S, grid.size.x);

            for (int y = math::max(y0, 1); y < y1; y++)
            {
                // Nur Schichten, in denen sich etwas geändert hat oder noch etwas wackelt.
                // Alle 200 Ticks (fullSweep) wird alles angesehen, z. B. nach Feuchte-Änderungen.
                uint bit = 1u << (y - y0);
                if (!fullSweep && (chunkLayers[chunk] & bit) == 0) continue;
                bool reverse = rng.NextBool();
                // Ruhige Schicht, in der sich seitdem nichts geändert hat: da passiert nichts.
                if ((chunkLayers[chunk] & bit) == 0 && (chunkAirLayers[chunk] & bit) != 0) continue;
                bool busy = false, anyStep = false;
                int below = grid.size.x; // Index-Abstand zur Zelle darunter
                const int layer = grid.Index(0, 0, 1) - grid.Index(0, 0, 0); // ... und zur Zelle davor oder dahinter
                for (int z = z0; z < z1; z++)
                {
                    int row = grid.Index(x0, y, z);
                    for (int k = x0; k < x1; k++)
                    {
                        int x = reverse ? (x1 - 1 - (k - x0)) : k;
                        int i = row + (x - x0);
                        byte t = cells[i];
                        // Schnellwege (ergeben genau dasselbe wie Step, nur ohne Umweg):
                        // Luft tut nichts; gewachsene, nicht zu trockene Erde, die aufliegt, bleibt liegen.
                        if (t == CellType::Air || t == CellType::Solid) continue; // Gegenstände und das Glas zwischen den Terrarien
                        if (t == CellType::Soil && cells[i - below] != CellType::Air && moisture[i] >= p.crumbleMoisture) continue;
                        // Ringsum zu und darunter nicht leer: Diese Zelle kann weder fallen noch rutschen noch abbröckeln (lose auch nicht zusammensacken)
                        if (x > 0 && x < grid.size.x - 1 && z > 0 && z < grid.size.z - 1 && cells[i - below] != CellType::Air &&
                            cells[i - 1] != CellType::Air && cells[i + 1] != CellType::Air && cells[i - layer] != CellType::Air && cells[i + layer] != CellType::Air &&
                            !(t == CellType::Loose && cells[i - below] == CellType::Loose && fill.IsCreated() && fill[i] < CellFill::Full && fill[i - below] < CellFill::Full)) continue;
                        anyStep = true;
                        bool stepped = Step(int3(x, y, z)); // C#: busy |= Step(...) (Step wird immer aufgerufen)
                        busy |= stepped;
                    }
                }
                if (busy) chunkLayers[chunk] = chunkLayers[chunk] | bit;
                else chunkLayers[chunk] = chunkLayers[chunk] & ~bit;
                if (anyStep) chunkAirLayers[chunk] = chunkAirLayers[chunk] & ~bit;
                else chunkAirLayers[chunk] = chunkAirLayers[chunk] | bit;
            }
        }

        for (int c = 0; c < chunkActive.Length(); c++)
            if (chunkActive[c] > 0) chunkActive[c] = (byte)(chunkActive[c] - 1);
    }

    bool GrainPhysicsJob::Solid(int3 q) const
    {
        if (!grid.InBounds(q)) return grid.IsGlass(q);
        return cells[grid.Index(q)] != CellType::Air;
    }

    bool GrainPhysicsJob::Air(int3 q) const { return grid.InBounds(q) && cells[grid.Index(q)] == CellType::Air; }

    int GrainPhysicsJob::LateralSupport(int3 q) const
    {
        int s = 0;
        if (Solid(q + int3(1, 0, 0))) s++;
        if (Solid(q + int3(-1, 0, 0))) s++;
        if (Solid(q + int3(0, 0, 1))) s++;
        if (Solid(q + int3(0, 0, -1))) s++;
        return s;
    }

    bool GrainPhysicsJob::Step(int3 q)
    {
        int i = grid.Index(q);
        byte t = cells[i];
        if (t == CellType::Air) return false;
        if (t == CellType::Solid) return false; // feste Gegenstände fallen nicht

        int3 below = q + int3(0, -1, 0);
        float m = moisture[i];

        if (Air(below))
        {
            int lateral = LateralSupport(q);
            if (t == CellType::Loose)
            {
                // Feuchte Krümel kleben an der Wand fest, wenn sie seitlich genug Halt haben.
                // Trockene Körner fallen immer.
                bool sticks = m > p.looseStickMoisture && lateral >= 2;
                if (!sticks || rng.NextFloat() < 0.001f)
                {
                    Move(q, below, CellType::Loose);
                    return true;
                }
                return false; // klebt fest
            }

            int support = lateral + (Solid(q + int3(0, 1, 0)) ? 1 : 0);
            // Stabilität = Zusammenhalt (Feuchte) × Stütze durch Nachbarn × Gewölbe (schmale Öffnung trägt besser)
            float st = SoilUtil::Cohesion(m) * (support + 0.5f) / p.supportNeeded;
            if (support > 0 && st * SoilUtil::Arch(p, SoilUtil::MaxSpan) < 1.0f) // sonst hält sie auch über der breitesten Öffnung
                st *= SoilUtil::Arch(p, SoilUtil::SpanBelow(grid, cells, q, SoilUtil::MaxSpan));
            else
                st *= SoilUtil::Arch(p, SoilUtil::MaxSpan);
            float weak = math::saturate(1.0f - st);
            float failChance = p.collapseRate * weak * weak * 4.0f;
            if (support == 0) failChance = 0.3f; // hängt frei in der Luft
            if (failChance <= 0.0f) return false; // hält sicher

            // Was nur ganz langsam nachgibt, wird bei jeder großen Runde (alle SweepTicks) einmal für die ganze Zeit ausgelost.
            // Sonst müsste jede Decke in jedem Tick angesehen werden, und große Nester rechneten mehrmals so langsam.
            const bool slow = support > 0;
            if (slow && !fullSweep) return false;
            if (slow) failChance = 1.0f - math::pow(1.0f - math::min(failChance, 0.9f), (float)SweepTicks);

            if (rng.NextFloat() < failChance)
            {
                stats[SoilStat::Collapses] = stats[SoilStat::Collapses] + 1;
                Move(q, below, CellType::Loose);
                return true;
            }
            return !slow; // hängt frei: weiter beobachten
        }

        // Teilgefüllte lose Zellen sacken in eine darunterliegende, nicht volle lose Zelle zusammen.
        if (t == CellType::Loose && fill.IsCreated() && fill[i] < CellFill::Full && grid.InBounds(below))
        {
            int bi = grid.Index(below);
            if (cells[bi] == CellType::Loose && fill[bi] < CellFill::Full)
            {
                int fa = fill[i], fb = fill[bi];
                int moved = math::min(fa, (int)CellFill::Full - fb);
                moisture[bi] = (moisture[bi] * fb + m * moved) / (float)(fb + moved);
                fill[bi] = (byte)(fb + moved);
                fill[i] = (byte)(fa - moved);
                if (fill[i] == 0)
                {
                    cells[i] = CellType::Air;
                    moisture[i] = 0.0f;
                }
                SoilUtil::MarkChanged(grid, q, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
                SoilUtil::MarkChanged(grid, below, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
                return true;
            }
        }

        // Liegt auf: lose Körner rutschen ab, wenn der Hang steiler ist als ihr Schüttwinkel.
        if (t == CellType::Loose) return Slide(q, m);

        // Sehr trockene Erde bröckelt an steilen Kanten ab und rieselt nach – wie echter Sand.
        if (t != CellType::Soil || m >= p.crumbleMoisture || !fullSweep) return false; // wie oben: einmal je große Runde
        int start = rng.NextInt(4);
        for (int k = 0; k < 4; k++)
        {
            int3 d = Dir((start + k) & 3);
            int3 side = q + d;
            int3 sideBelow = side + int3(0, -1, 0);
            if (Air(side) && Air(sideBelow))
            {
                float r = rng.NextFloat();
                if (r >= 1.0f - math::pow(1.0f - p.collapseRate * 2.0f * (1.0f - m / p.crumbleMoisture), (float)SweepTicks)) return false;
                Move(q, sideBelow, CellType::Loose);
                return true;
            }
        }
        return false;
    }

    int GrainPhysicsJob::Drop(int3 c, int max) const
    {
        int n = 0;
        while (n < max && Air(c))
        {
            n++;
            c.y--;
        }
        return n;
    }

    bool GrainPhysicsJob::Slide(int3 q, float m)
    {
        bool flat = m < p.slideMoisture || m >= p.mudMoisture;
        int start = rng.NextInt(4);
        for (int k = 0; k < 4; k++)
        {
            int3 d = Dir((start + k) & 3);
            int3 side = q + d;
            int a1 = Drop(side, 2);
            if (a1 == 0) continue;
            int3 target;
            if (a1 >= 2) target = side + int3(0, -1, 0); // mehr als 45°: rutscht diagonal ab
            // flacher Hang: Fällt das Gelände auf 3 Zellen um 3 oder mehr ab, ist es steiler als ~34°.
            else if (flat && Drop(q + 2 * d, 3) >= 1 && Drop(q + 3 * d, 3) >= 3) target = side;
            else continue;
            // Nicht jedes Korn rutscht sofort: so wirkt der Hang natürlicher statt treppenförmig.
            if (rng.NextFloat() < p.slideRate) Move(q, target, CellType::Loose);
            return true;
        }
        return false;
    }

    void GrainPhysicsJob::Move(int3 from, int3 to, byte newType)
    {
        int a = grid.Index(from);
        int b = grid.Index(to);
        cells[b] = newType;
        moisture[b] = moisture[a];
        cells[a] = CellType::Air;
        moisture[a] = 0.0f;
        if (fill.IsCreated())
        {
            fill[b] = fill[a];
            fill[a] = 0;
        }
        stats[SoilStat::Falls] = stats[SoilStat::Falls] + 1;
        SoilUtil::MarkChanged(grid, from, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
        SoilUtil::MarkChanged(grid, to, chunkDirty, chunkActive, chunkLayers, chunkWet, columnDirty, activeTicks);
    }

    // ------------------------------------------------------------------ MoistureJob
#if ANTSIM_SSE
    static inline bool AllSoil8(const byte* c)
    {
        uint64_t v; std::memcpy(&v, c, 8);
        return v == 0x0101010101010101ull * CellType::Soil;
    }

    /// Feuchte-Schritt für 8 Erdzellen nebeneinander. Rückgabe: 1 = bewegt, 2 = Bröckelgrenze überschritten, 4 = Bild ändert sich.
    static inline int SoilRow8(const float* mi, float* out, int sx, int dzs, const SoilParams& p, float seconds)
    {
        const __m128 zero = _mm_setzero_ps(), one = _mm_set1_ps(1.0f), diff = _mm_set1_ps(p.diffusion), grav = _mm_set1_ps(p.gravityFlow);
        const __m128 field = _mm_set1_ps(p.fieldCapacity), sec = _mm_set1_ps(seconds), quiet = _mm_set1_ps(MoistureJob::Quiet);
        const __m128 crumble = _mm_set1_ps(p.crumbleMoisture), absMask = _mm_castsi128_ps(_mm_set1_epi32(0x7fffffff));
        int res = 0;
        for (int k = 0; k < 8; k += 4)
        {
            const float* c = mi + k;
            const __m128 m = _mm_loadu_ps(c), up = _mm_loadu_ps(c + sx), down = _mm_loadu_ps(c - sx);
            auto flow = [&](__m128 n) { return _mm_mul_ps(diff, _mm_sub_ps(n, m)); };
            __m128 f = _mm_add_ps(zero, flow(_mm_loadu_ps(c + 1)));
            f = _mm_add_ps(f, flow(_mm_loadu_ps(c - 1)));
            f = _mm_add_ps(f, flow(_mm_loadu_ps(c + dzs)));
            f = _mm_add_ps(f, flow(_mm_loadu_ps(c - dzs)));
            f = _mm_add_ps(f, flow(down));
            f = _mm_add_ps(f, flow(up));
            f = _mm_add_ps(f, _mm_mul_ps(_mm_mul_ps(grav, _mm_max_ps(zero, _mm_sub_ps(up, field))), _mm_sub_ps(one, m)));
            f = _mm_sub_ps(f, _mm_mul_ps(_mm_mul_ps(grav, _mm_max_ps(zero, _mm_sub_ps(m, field))), _mm_sub_ps(one, down)));
            const __m128 nm = _mm_max_ps(zero, _mm_min_ps(one, _mm_add_ps(m, _mm_mul_ps(f, sec))));
            _mm_storeu_ps(out + k, nm);
            const __m128 moved = _mm_cmpgt_ps(_mm_and_ps(absMask, _mm_sub_ps(nm, m)), quiet);
            auto crosses = [&](__m128 limit) { return _mm_xor_ps(_mm_cmplt_ps(m, limit), _mm_cmplt_ps(nm, limit)); };
            if (_mm_movemask_ps(moved)) res |= 1;
            if (_mm_movemask_ps(_mm_and_ps(moved, crosses(crumble)))) res |= 2;
            // Grenzen wie in SoilUtil::MoistureBucket
            if (_mm_movemask_ps(_mm_or_ps(_mm_or_ps(crosses(_mm_set1_ps(0.2f)), crosses(_mm_set1_ps(0.45f))), crosses(_mm_set1_ps(0.7f))))) res |= 4;
        }
        return res;
    }
#endif

    void MoistureJob::Prepare(int chunk)
    {
        if (chunkWet[chunk] != 1) return;
        chunkResult[chunk] = Compute(chunk);
        chunkWet[chunk] = Ahead;
    }

    void MoistureJob::Execute(int chunk)
    {
        if (chunkWet[chunk] == 0) { chunkResult[chunk] = 0; return; }
        byte res = chunkWet[chunk] == Ahead ? chunkResult[chunk] : Compute(chunk);
        if (res & Repaint) chunkDirty[grid.ChunkOf(SoilUtil::WetCoord(grid, chunk) * SoilUtil::WetBrick)] = 1;
        chunkResult[chunk] = (byte)(res & ~Repaint);
    }

    byte MoistureJob::Compute(int chunk) const
    {
        int3 lo = SoilUtil::WetCoord(grid, chunk) * SoilUtil::WetBrick;
        int3 hi = math::min(lo + SoilUtil::WetBrick, grid.size);
        bool changed = false, crossed = false, repaint = false;
        // Schneller Weg (bitgleich zu Cell): Nachbarn über feste Abstände im Array statt int3/InBounds je Zugriff,
        // gleiche Reihenfolge der Summanden. Am Rand des Terrariums und für Luft/Fest bleibt es bei Cell().
        const int sx = grid.size.x, sy = grid.size.y, sz = grid.size.z;
        const int dzs = sx * sy;
        const byte* cl = &cells[0];
        const float* mi = &moistureIn[0];
        const float diff = p.diffusion;
        for (int z = lo.z; z < hi.z; z++)
        for (int y = lo.y; y < hi.y; y++)
        {
            const int col0 = sx * z;
#if ANTSIM_SSE
            // Ganze Zeile gewachsene Erde, ringsum auch: 2×4 Zellen auf einmal (gleiche Rechenschritte, bitgleich)
            if (hi.x - lo.x == 8 && lo.x > 0 && hi.x < sx && y > 0 && y < sy - 1 && z > 0 && z < sz - 1)
            {
                const int r = lo.x + sx * (y + sy * z);
                if (AllSoil8(cl + r) && AllSoil8(cl + r - 1) && AllSoil8(cl + r + 1) && AllSoil8(cl + r - sx) &&
                    AllSoil8(cl + r + sx) && AllSoil8(cl + r - dzs) && AllSoil8(cl + r + dzs))
                {
                    int res = SoilRow8(mi + r, &moistureOut[r], sx, dzs, p, seconds);
                    if (res & 1) changed = true;
                    if (res & 2) crossed = true;
                    if (res & 4) repaint = true;
                    continue;
                }
            }
#endif
            for (int x = lo.x; x < hi.x; x++)
            {
            int i = x + sx * (y + sy * z);
            float before = mi[i];
            float nm;
            const byte t = cl[i];
            if (t == CellType::Air || t == CellType::Solid) nm = 0.0f;
            else if (x == 0 || x == sx - 1 || z == 0 || z == sz - 1 || y == 0 || y == sy - 1) nm = Cell(i, int3(x, y, z), repaint);
            else
            {
                const float m = before;
                float flux = 0.0f;
                byte tn;
                tn = cl[i + 1];   if (tn != CellType::Air && tn != CellType::Solid) flux += Contact(t, tn) * diff * (mi[i + 1] - m);
                tn = cl[i - 1];   if (tn != CellType::Air && tn != CellType::Solid) flux += Contact(t, tn) * diff * (mi[i - 1] - m);
                tn = cl[i + dzs]; if (tn != CellType::Air && tn != CellType::Solid) flux += Contact(t, tn) * diff * (mi[i + dzs] - m);
                tn = cl[i - dzs]; if (tn != CellType::Air && tn != CellType::Solid) flux += Contact(t, tn) * diff * (mi[i - dzs] - m);
                const int di = i - sx, ui = i + sx;
                tn = cl[di];      if (tn != CellType::Air && tn != CellType::Solid) flux += Contact(t, tn) * diff * (mi[di] - m);
                const byte tu = cl[ui];
                if (tu == CellType::Solid) { }
                else if (tu != CellType::Air)
                {
                    float mu = mi[ui];
                    flux += Contact(t, tu) * p.diffusion * (mu - m);
                    flux += p.gravityFlow * math::max(0.0f, mu - p.fieldCapacity) * (1.0f - m);
                }
                else if (y >= initialHeight[x + col0] - 2)
                {
                    flux -= p.evaporation * m;
                    if (t == CellType::Loose) flux -= p.looseDrying * m;
                }
                if (tn != CellType::Air && tn != CellType::Solid)
                    flux -= p.gravityFlow * math::max(0.0f, m - p.fieldCapacity) * (1.0f - mi[di]);
                nm = math::saturate(m + flux * seconds);
                if (SoilUtil::MoistureBucket(t, nm) != SoilUtil::MoistureBucket(t, m))
                    repaint = true;
            }
            moistureOut[i] = nm;
            // Winzige Reste (eingeschwungenes Gefälle) zählen nicht als Änderung: der Brick ruht dann, statt alle
            // 5 s neu gerechnet zu werden.
            if (math::abs(nm - before) > MoistureJob::Quiet)
            {
                changed = true;
                // Erde wird so trocken, dass sie abbröckeln kann (oder wieder fester): Physik muss hinsehen.
                if (t == CellType::Soil && (before < p.crumbleMoisture) != (nm < p.crumbleMoisture)) crossed = true;
            }
            }
        }
        return (byte)((crossed ? 3 : changed ? 2 : 1) | (repaint ? Repaint : 0));
    }

    float MoistureJob::Cell(int i, int3 q, bool& repaint) const
    {
        byte t = cells[i];
        if (t == CellType::Air || t == CellType::Solid) return 0.0f;

        float m = moistureIn[i];
        float flux = 0.0f;

        flux += Exchange(t, q + int3(1, 0, 0), m);
        flux += Exchange(t, q + int3(-1, 0, 0), m);
        flux += Exchange(t, q + int3(0, 0, 1), m);
        flux += Exchange(t, q + int3(0, 0, -1), m);
        flux += Exchange(t, q + int3(0, -1, 0), m);

        int3 up = q + int3(0, 1, 0);
        if (grid.InBounds(up))
        {
            int ui = grid.Index(up);
            if (cells[ui] == CellType::Solid)
            {
                // zugedeckt: kein Austausch, keine Verdunstung
            }
            else if (cells[ui] != CellType::Air)
            {
                float mu = moistureIn[ui];
                flux += Contact(t, cells[ui]) * p.diffusion * (mu - m);
                flux += p.gravityFlow * math::max(0.0f, mu - p.fieldCapacity) * (1.0f - m); // von oben nachsickern
            }
            else
            {
                // Nur die äußere Oberfläche gibt Wasser an die Raumluft ab; in Gängen und Kammern steht die Luft
                // fast gesättigt, dort verdunstet (beinahe) nichts.
                if (q.y >= initialHeight[grid.Column(q)] - 2)
                {
                    flux -= p.evaporation * m;
                    // Ausgeworfene Krümel draußen trocknen an der Luft (Hügel werden krümelig und flacher).
                    if (t == CellType::Loose) flux -= p.looseDrying * m;
                }
            }
        }

        int3 down = q + int3(0, -1, 0);
        if (grid.InBounds(down))
        {
            int di = grid.Index(down);
            if (cells[di] != CellType::Air && cells[di] != CellType::Solid)
                flux -= p.gravityFlow * math::max(0.0f, m - p.fieldCapacity) * (1.0f - moistureIn[di]); // nach unten abgeben
        }

        float nm = math::saturate(m + flux * seconds);

        if (SoilUtil::MoistureBucket(t, nm) != SoilUtil::MoistureBucket(t, m))
            repaint = true;
        return nm;
    }

    float MoistureJob::Exchange(byte t, int3 n, float m) const
    {
        if (!grid.InBounds(n)) return 0.0f;
        int ni = grid.Index(n);
        byte tn = cells[ni];
        if (tn == CellType::Air || tn == CellType::Solid) return 0.0f;
        return Contact(t, tn) * p.diffusion * (moistureIn[ni] - m);
    }

    // ------------------------------------------------------------------ CopyChunksJob
    void CopyChunksJob::Execute(int chunk)
    {
        if (chunkResult[chunk] < 2) return; // ohne Änderung ist die neue Feuchte gleich der alten
        int3 lo = SoilUtil::WetCoord(grid, chunk) * SoilUtil::WetBrick;
        int3 hi = math::min(lo + SoilUtil::WetBrick, grid.size);
        for (int z = lo.z; z < hi.z; z++)
        for (int y = lo.y; y < hi.y; y++)
        {
            int start = grid.Index(lo.x, y, z), end = start + (hi.x - lo.x);
            for (int i = start; i < end; i++) dst[i] = src[i];
        }
    }

    // ------------------------------------------------------------------ MoistureWetJob
    void MoistureWetJob::Execute()
    {
        for (int i = 0; i < chunkWet.Length(); i++) chunkWet[i] = 0;
        int3 n = SoilUtil::WetBricks(grid);
        for (int i = 0; i < chunkResult.Length(); i++)
        {
            if (chunkResult[i] < 2) continue;
            int3 c = SoilUtil::WetCoord(grid, i);
            if (chunkResult[i] == 3)
            {
                int3 lo = c * SoilUtil::WetBrick;
                int h = math::min(SoilUtil::WetBrick, grid.size.y - lo.y);
                uint bits = ((1u << h) - 1u) << (lo.y % GridInfo::ChunkSize);
                int ch = grid.ChunkOf(lo);
                chunkAirLayers[ch] = chunkAirLayers[ch] & ~bits;
            }
            Wet(c, n);
            Wet(c + int3(1, 0, 0), n); Wet(c + int3(-1, 0, 0), n);
            Wet(c + int3(0, 1, 0), n); Wet(c + int3(0, -1, 0), n);
            Wet(c + int3(0, 0, 1), n); Wet(c + int3(0, 0, -1), n);
        }
    }

    void MoistureWetJob::Wet(int3 c, int3 n)
    {
        if (math::any(c < 0) || math::any(c >= n)) return;
        chunkWet[SoilUtil::WetIndex(grid, c)] = 1;
    }

    // ------------------------------------------------------------------ MoistureStatsJob
    void MoistureStatsJob::Execute()
    {
        double sum = 0;
        double n = 0;
        const int from = (int)((int64_t)cells.Length() * part / Parts), until = (int)((int64_t)cells.Length() * (part + 1) / Parts);
        for (int i = from; i < until; i++)
        {
            if (cells[i] == CellType::Air || cells[i] == CellType::Solid) continue;
            sum += moisture[i];
            n += 1;
        }
        result[part * 2] = sum;
        result[part * 2 + 1] = n;
    }
}
