using System;
using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Ernährung und soziale Kontakte (Teil der Bewegungsschicht, deterministisch im Simulations-Tick):
    ///
    /// - Jede Ameise hat einen Kropf ("sozialer Magen", µl) und einen eigenen Vorrat (0..1, wie satt sie ist).
    ///   Der Vorrat sinkt mit der Zeit, aus dem Kropf füllt sie ihn nach. Larven haben einen eigenen Futterstand.
    /// - Draußen liegt eine Futterstelle (Honigtropfen). Wer vorbeikommt und Platz im Kropf hat, trinkt (L. niger ~50 s,
    ///   ~0,5 µl, Mailleux et al. 2009). Später füttert hier der Spieler.
    /// - Mund-zu-Mund-Füttern (Trophallaxis): Hungrige betteln Nestgenossinnen mit vollerem Kropf an. Die Geberin würgt
    ///   einen Teil hoch (satte Kolonie: weniger als ein Drittel, hungrige: fast alles), die Futter-Kette läuft so von
    ///   den Sammlerinnen bis zu den Ammen. Beide stehen dabei still, Kopf an Kopf (Ereignis > 5 s, Planckaert et al. 2019).
    /// - Ammen füttern Larven und die Königin aus ihrem Kropf.
    /// - Gegenseitiges Putzen: Ruhende putzen ab und zu eine Nachbarin.
    ///
    /// Zeitmaßstab: Fressen, Teilen und Putzen laufen in echter Zeit, der Hunger aber im Zeitraffer der Kolonie
    /// (sonst würde bei Brut in Minuten kaum je gefüttert).
    /// </summary>
    public static class FoodRole
    {
        public const byte None = 0;
        public const byte Donor = 1;     // gibt Futter (Mund-zu-Mund) an partner
        public const byte Receiver = 2;  // bekommt Futter von partner
        public const byte Drink = 3;     // trinkt an der Futterstelle
        public const byte FeedLarva = 4; // Amme füttert Larve (partner = Brut-Index)
        public const byte Groomer = 5;   // putzt die Nestgenossin partner
        public const byte Groomed = 6;   // wird von partner geputzt
    }

    /// <summary>Ernährungs-Zustand einer Ameise.</summary>
    public struct AntFood
    {
        public float crop;      // Kropf-Inhalt in µl
        public float reserve;   // eigener Vorrat 0..1 (1 = satt)
        public int partner;     // Partnerin (Ameise) bzw. Brut-Index, -1 = keine
        public byte role;       // FoodRole
        public float timer;     // Restdauer der Handlung in s
        public float rate;      // µl/s beim Teilen und Trinken
        public float cooldown;  // so lange keine neue Handlung (s)
        public byte alive;      // 0 = war beim letzten Tick noch nicht geschlüpft
        public Unity.Mathematics.Random rng;
    }

    /// <summary>Zähler für Auswertungen (ColonyLab).</summary>
    public static class FoodStat
    {
        public const int Shares = 0, ShareTicks = 1, Drinks = 2, DrinkTicks = 3, LarvaFeeds = 4, QueenFeeds = 5, Grooms = 6, GroomTicks = 7, Count = 8;
    }

    /// <summary>Werte für den Job (aus FoodSettings).</summary>
    public struct FoodParams
    {
        public byte enabled;
        public float cropCapacity, drinkRate, shareRate, minShareTime, hungerTime, queenHungerTime, digestRate, ownNeed;
        public float begThreshold, solicitRate, giveFed, giveStarved, larvaHungerTime, larvaMeal, larvaNeed, larvaFeedTime, larvaFeedRate, starveSlow;
        public float sourceVolume, refillTime, sourceRadius, groomRate, groomTime, contactCells;
        public float2 sourcePos;

        public static FoodParams From(FoodSettings s) => new FoodParams
        {
            enabled = (byte)(s.enabled ? 1 : 0),
            cropCapacity = math.max(0.01f, s.cropCapacity), drinkRate = math.max(1e-4f, s.drinkRate), shareRate = math.max(1e-4f, s.shareRate),
            minShareTime = math.max(0f, s.minShareTime), hungerTime = math.max(1f, s.hungerTime), queenHungerTime = math.max(1f, s.queenHungerTime),
            digestRate = math.max(0f, s.digestRate), ownNeed = math.max(0.01f, s.ownNeed),
            begThreshold = math.saturate(s.begThreshold), solicitRate = math.max(0f, s.solicitRate),
            giveFed = math.saturate(s.giveFed), giveStarved = math.saturate(s.giveStarved),
            larvaHungerTime = math.max(1f, s.larvaHungerTime), larvaMeal = math.max(0.001f, s.larvaMeal), larvaNeed = math.max(0.001f, s.larvaNeed),
            larvaFeedTime = math.max(0.5f, s.larvaFeedTime), larvaFeedRate = math.max(0f, s.larvaFeedRate), starveSlow = math.saturate(s.starveSlow),
            sourceVolume = math.max(0f, s.sourceVolume), refillTime = math.max(1f, s.refillTime), sourceRadius = math.max(0.5f, s.sourceRadius),
            groomRate = math.max(0f, s.allogroomRate), groomTime = math.max(0.5f, s.allogroomTime),
            contactCells = math.max(1f, s.contactCells),
            sourcePos = math.saturate(new float2(s.sourceX, s.sourceZ)),
        };
    }

    /// <summary>
    /// Ein Tick Ernährung für alle Ameisen (ein Thread, feste Reihenfolge = wiederholbar).
    /// Paare werden nur alle pairEvery Ticks gesucht (Nachbarsuche über das Gedränge-Raster, Zählsortierung).
    /// </summary>
    [BurstCompile]
    public struct NutritionJob : IJob
    {
        public FoodParams p;
        public float dt;
        public long tick;
        public int pairEvery;
        public GridInfo grid;
        public CrowdGrid crowdGrid;
        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<Brood> brood;
        [ReadOnly] public NativeArray<AntGait> gait;
        [ReadOnly] public NativeArray<int> heightMap;
        [ReadOnly] public NativeArray<int> initialHeight;
        public NativeArray<AntFood> food;
        public NativeArray<float> larvaFood;
        public NativeArray<float4> sources;   // xyz = Zelle der Futterstelle (Mitte), w = Rest in µl
        public NativeArray<float> sourceTimer;
        public NativeArray<int> stats;
        public int mask;                      // Hash-Tabelle der 4-mm-Zellen: Größe mask + 1 (2er-Potenz ≥ 2 × Ameisen)
        public NativeArray<int> cellStart;    // mask + 2
        public NativeArray<int> cellItems;    // ants.Length
        public NativeArray<int> larvaStart;   // mask + 2
        public NativeArray<int> larvaItems;   // brood.Length
        public NativeArray<int> visit;        // mask + 1: zuletzt durchsucht bei Suche Nr. stamp
        public NativeArray<int> stampRef;     // [0] = laufende Suchnummer (bleibt zwischen Ticks)
        public NativeArray<int> tender;       // je Brutplatz: Amme, die gerade füttert (-1 = keine)
        [ReadOnly] public NativeArray<byte> cells; // Bodenzellen: Kontakt nur durch Luft, nicht durch Erdwände
        int stamp;
        float colonyHunger;

        public void Execute()
        {
            int n = ants.Length;
            UpdateSource();

            // ---- Stoffwechsel: Vorrat sinkt, aus dem Kropf nachfüllen; Larven werden hungrig ----------------
            float sumReserve = 0f; int alive = 0;
            for (int i = 0; i < n; i++)
            {
                Ant a = ants[i];
                AntFood f = food[i];
                if (a.state == AntState.Unborn)
                {
                    if (f.role == FoodRole.FeedLarva && f.partner >= 0 && f.partner < tender.Length && tender[f.partner] == i) tender[f.partner] = -1;
                    if (f.alive != 0 || f.role != FoodRole.None) { f = Fresh(f); }
                    food[i] = f;
                    continue;
                }
                f.alive = 1;
                float cap = Capacity(a);
                bool queen = a.state == AntState.Queen;
                float activity = queen ? 1f : 0.6f + 0.4f * math.saturate(gait[i].speed);
                f.reserve = math.max(0f, f.reserve - dt * activity / (queen ? p.queenHungerTime : p.hungerTime));
                if (f.reserve < 1f && f.crop > 0f)
                {
                    float need = (1f - f.reserve) * p.ownNeed * cap;
                    float take = math.min(math.min(f.crop, p.digestRate * cap * dt), need);
                    f.crop -= take;
                    f.reserve = math.min(1f, f.reserve + take / (p.ownNeed * cap));
                }
                f.cooldown -= dt;
                food[i] = f;
                if (!queen) { sumReserve += f.reserve; alive++; }
            }
            colonyHunger = alive > 0 ? 1f - sumReserve / alive : 0f;
            for (int b = 0; b < brood.Length; b++)
            {
                if (brood[b].stage != Brood.Larva) { larvaFood[b] = 0.7f; continue; }
                larvaFood[b] = math.max(0f, larvaFood[b] - dt / p.larvaHungerTime);
            }

            // ---- Laufende Handlungen weiterführen ---------------------------------------------------------------
            for (int i = 0; i < n; i++) Continue(i);

            // ---- Neue Handlungen (nur alle pairEvery Ticks) ----------------------------------------------------
            if (tick % pairEvery != 0) return;
            float interval = pairEvery * dt;
            stamp = stampRef[0];
            if (stamp > 1 << 30) { for (int k = 0; k < visit.Length; k++) visit[k] = 0; stamp = 0; }
            BuildCells();
            for (int i = 0; i < n; i++)
            {
                AntFood f = food[i];
                Ant a = ants[i];
                if (!Free(i, f, a)) continue;
                // Königin: ihr Hofstaat füttert sie bevorzugt (sie bettelt nicht nur die direkt Benachbarten an)
                if (a.state == AntState.Queen) { if (f.reserve < 0.9f) FeedQueen(i, interval); continue; }
                float cap = Capacity(a);
                if (TryDrink(i, a, f, cap)) continue;
                // Betteln: wer hungrig ist oder einen fast leeren Kropf hat (Kropf = Vorrat für die ganze Kolonie)
                bool beg = (f.reserve < p.begThreshold && f.crop < 0.5f * cap) || f.crop < 0.12f * cap;
                if (beg && TryBeg(i, interval * (f.reserve < p.begThreshold ? 1f : 0.4f))) continue;
                // Anbieten: wer mit vollem Kropf im Nest ist (heimkehrende Sammlerin), füttert eine leerere Nachbarin
                if (f.crop > 0.6f * cap && !AntUtil.AtSurface(grid, heightMap, initialHeight, a.cell) && TryOffer(i, interval)) continue;
                if (a.state == AntState.Rest && f.crop >= 0.5f * p.larvaMeal && TryFeedLarva(i, a, interval)) continue;
                if (a.state == AntState.Rest || gait[i].mode == GaitMode.Stop) TryGroom(i, a, interval);
            }
            stampRef[0] = stamp;
        }

        float Capacity(in Ant a)
        {
            float s = a.size > 0f ? a.size : 1f;
            return p.cropCapacity * s * s * s;
        }

        AntFood Fresh(AntFood f)
        {
            f.crop = 0f; f.reserve = 0.6f; f.partner = -1; f.role = FoodRole.None; f.timer = 0f; f.cooldown = 0f; f.alive = 0;
            return f;
        }

        bool Free(int i, in AntFood f, in Ant a)
        {
            if (f.role != FoodRole.None || f.cooldown > 0f) return false;
            if (a.state == AntState.Unborn || a.state == AntState.Carry || a.state == AntState.BroodCarry) return false;
            byte gm = gait[i].mode;
            return gm != GaitMode.Groom;
        }

        void UpdateSource()
        {
            if (sources.Length == 0) return;
            float4 s = sources[0];
            int3 c = new int3((int)(p.sourcePos.x * (grid.size.x - 1)), 0, (int)(p.sourcePos.y * (grid.size.z - 1)));
            c.y = math.clamp(heightMap[grid.Column(c)], 0, grid.size.y - 1);
            s.xyz = c;
            float t = sourceTimer[0] - dt;
            if (t <= 0f) { s.w = p.sourceVolume; t = p.refillTime; } // nachgefüttert (später: der Spieler)
            sourceTimer[0] = t;
            sources[0] = s;
        }

        // ---------------------------------------------------------------------------------------------------
        void Continue(int i)
        {
            AntFood f = food[i];
            if (f.role == FoodRole.None) return;
            Ant a = ants[i];
            bool end = a.state == AntState.Unborn;
            f.timer -= dt;
            switch (f.role)
            {
                case FoodRole.Donor:
                {
                    int j = f.partner;
                    AntFood r = food[j];
                    if (r.role != FoodRole.Receiver || r.partner != i || ants[j].state == AntState.Unborn) { end = true; break; }
                    float space = math.max(0f, Capacity(ants[j]) - r.crop);
                    float amt = math.min(math.min(f.rate * dt, f.crop), space);
                    f.crop -= amt; r.crop += amt;
                    stats[FoodStat.ShareTicks]++;
                    if (f.timer <= 0f || f.crop <= 1e-5f || space <= 1e-5f || Far(a.cell, ants[j].cell, p.contactCells + 2f))
                    {
                        end = true;
                        r = EndOf(r);
                    }
                    food[j] = r;
                    break;
                }
                case FoodRole.Receiver:
                case FoodRole.Groomed:
                {
                    // Die Geberin bzw. Putzerin führt; hat sie aufgehört, hier auch aufhören.
                    int j = f.partner;
                    byte want = f.role == FoodRole.Receiver ? FoodRole.Donor : FoodRole.Groomer;
                    if (j < 0 || food[j].role != want || food[j].partner != i) end = true;
                    break;
                }
                case FoodRole.Drink:
                {
                    float4 s = sources[0];
                    float space = math.max(0f, Capacity(a) - f.crop);
                    float amt = math.min(math.min(p.drinkRate * dt, space), s.w);
                    f.crop += amt; s.w -= amt;
                    sources[0] = s;
                    stats[FoodStat.DrinkTicks]++;
                    if (space - amt <= 1e-5f || s.w <= 1e-5f || f.timer <= 0f) end = true;
                    break;
                }
                case FoodRole.FeedLarva:
                {
                    int b = f.partner;
                    if (b < 0 || b >= brood.Length || brood[b].stage != Brood.Larva || brood[b].carrier != 0) { end = true; break; }
                    float amt = math.min(f.rate * dt, f.crop);
                    f.crop -= amt;
                    larvaFood[b] = math.min(1f, larvaFood[b] + amt / p.larvaNeed);
                    if (f.timer <= 0f || f.crop <= 1e-5f) end = true;
                    break;
                }
                case FoodRole.Groomer:
                {
                    int j = f.partner;
                    AntFood r = food[j];
                    if (r.role != FoodRole.Groomed || r.partner != i || ants[j].state == AntState.Unborn) { end = true; break; }
                    stats[FoodStat.GroomTicks]++;
                    if (f.timer <= 0f || Far(a.cell, ants[j].cell, p.contactCells + 2f)) { end = true; r = EndOf(r); food[j] = r; }
                    break;
                }
            }
            if (end)
            {
                if (f.role == FoodRole.FeedLarva && f.partner >= 0 && f.partner < tender.Length && tender[f.partner] == i) tender[f.partner] = -1;
                f = EndOf(f);
            }
            food[i] = f;
        }

        AntFood EndOf(AntFood f)
        {
            f.role = FoodRole.None;
            f.partner = -1;
            f.timer = 0f;
            f.cooldown = 3f + f.rng.NextFloat() * 7f;
            return f;
        }

        static bool Far(int3 a, int3 b, float cells)
        {
            int3 d = math.abs(a - b);
            return math.cmax(d) > cells;
        }

        // ---------------------------------------------------------------------------------------------------
        /// <summary>Tabellen-Platz einer 4-mm-Zelle (Hash; Kollisionen sind harmlos, Abstände werden immer geprüft).</summary>
        int Key(int3 q)
        {
            uint h = (uint)q.x * 73856093u ^ (uint)q.y * 19349663u ^ (uint)q.z * 83492791u;
            return (int)(h & (uint)mask);
        }

        void BuildCells()
        {
            int cells = mask + 1;
            for (int k = 0; k <= cells; k++) { cellStart[k] = 0; larvaStart[k] = 0; }
            for (int i = 0; i < ants.Length; i++)
                if (ants[i].state != AntState.Unborn) cellStart[Key(ants[i].cell / CrowdGrid.Cell) + 1]++;
            for (int b = 0; b < brood.Length; b++)
                if (brood[b].stage == Brood.Larva && brood[b].carrier == 0) larvaStart[Key(brood[b].cell / CrowdGrid.Cell) + 1]++;
            for (int k = 1; k <= cells; k++) { cellStart[k] += cellStart[k - 1]; larvaStart[k] += larvaStart[k - 1]; }
            for (int i = 0; i < ants.Length; i++)
                if (ants[i].state != AntState.Unborn) cellItems[cellStart[Key(ants[i].cell / CrowdGrid.Cell)]++] = i;
            for (int b = 0; b < brood.Length; b++)
                if (brood[b].stage == Brood.Larva && brood[b].carrier == 0) larvaItems[larvaStart[Key(brood[b].cell / CrowdGrid.Cell)]++] = b;
            for (int k = cells; k > 0; k--) { cellStart[k] = cellStart[k - 1]; larvaStart[k] = larvaStart[k - 1]; }
            cellStart[0] = 0; larvaStart[0] = 0;
        }

        bool TryDrink(int i, in Ant a, AntFood f, float cap)
        {
            if (sources.Length == 0 || f.crop > 0.7f * cap) return false;
            float4 s = sources[0];
            if (s.w <= 0.01f) return false;
            int3 c = (int3)s.xyz;
            int3 d = math.abs(a.cell - c);
            if (math.max(d.x, d.z) > p.sourceRadius || d.y > 2) return false;
            if (!AntUtil.AtSurface(grid, heightMap, initialHeight, a.cell)) return false;
            f.role = FoodRole.Drink;
            f.partner = -1;
            // Trinken bis der Kropf voll ist (Mailleux 2009: ~50 s für ~0,5 µl), etwas Streuung
            f.timer = (cap - f.crop) / p.drinkRate * (0.8f + 0.4f * f.rng.NextFloat());
            food[i] = f;
            stats[FoodStat.Drinks]++;
            return true;
        }

        /// <summary>Hungrige i bettelt die nächste Nestgenossin mit deutlich vollerem Kropf an.</summary>
        bool TryBeg(int i, float interval)
        {
            Ant a = ants[i];
            AntFood f = food[i];
            if (f.rng.NextFloat() >= p.solicitRate * interval) { food[i] = f; return false; }
            float capI = Capacity(a);
            float fillI = f.crop / capI;
            int best = -1;
            int bestD = int.MaxValue;
            ForNeighbours(a.cell, out int3 q0);
            stamp++;
            for (int nb = 0; nb < 27; nb++)
            {
                int3 q = q0 + new int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
                if (math.any(q < 0) || math.any(q >= crowdGrid.size)) continue;
                int key = Key(q);
                if (visit[key] == stamp) continue; // derselbe Tabellen-Platz schon durchsucht (Hash-Kollision)
                visit[key] = stamp;
                for (int k = cellStart[key]; k < cellStart[key + 1]; k++)
                {
                    int j = cellItems[k];
                    if (j == i) continue;
                    Ant o = ants[j];
                    AntFood g = food[j];
                    if (!Free(j, g, o) || o.state == AntState.Queen) continue;
                    int dist = math.cmax(math.abs(o.cell - a.cell));
                    if (dist >= bestD || !Reach(a.cell, o.cell)) continue;
                    float capJ = Capacity(o);
                    if (g.crop < 0.15f * capJ || g.crop / capJ < fillI + 0.2f) continue;
                    best = j; bestD = dist;
                }
            }
            if (best < 0)
            {
                // niemand mit Futter in Reichweite: eine Weile nicht mehr suchen
                f.cooldown = 1f + 2f * f.rng.NextFloat();
                food[i] = f;
                return false;
            }
            AntFood dnr = food[best];
            float give = dnr.crop * GiveShare(f.reserve, dnr.reserve);
            give = math.min(give, capI - f.crop);
            if (give <= 1e-4f) { food[i] = f; return false; }
            // Dauer: Menge / Fluss, mindestens minShareTime, mit Streuung (log-normal-artig)
            float dur = math.max(p.minShareTime, give / p.shareRate) * math.exp(0.4f * (f.rng.NextFloat() * 2f - 1f));
            dnr.role = FoodRole.Donor; dnr.partner = i; dnr.timer = dur; dnr.rate = give / dur;
            f.role = FoodRole.Receiver; f.partner = best; f.timer = dur;
            food[best] = dnr;
            food[i] = f;
            stats[FoodStat.Shares]++;
            if (a.state == AntState.Queen) stats[FoodStat.QueenFeeds]++;
            return true;
        }

        /// <summary>
        /// Anteil des Geberinnen-Kropfs, der weitergegeben wird: satte Kolonie unter einem Drittel, hungrige fast alles.
        /// Eine selbst hungrige Geberin behält mehr für sich.
        /// </summary>
        float GiveShare(float receiverReserve, float donorReserve)
        {
            float h = 1f - receiverReserve;
            float need = math.max(h * h, colonyHunger);
            return math.lerp(p.giveFed, p.giveStarved, need) * math.saturate(0.3f + donorReserve);
        }

        /// <summary>
        /// Können sich zwei Ameisen erreichen? Nah genug (contactCells) und Luft dazwischen (nicht durch eine Erdwand).
        /// </summary>
        bool Reach(int3 a, int3 b) => Reach(a, b, p.contactCells);

        bool Reach(int3 a, int3 b, float range)
        {
            int3 d = b - a;
            int steps = math.cmax(math.abs(d));
            if (steps > range) return false;
            for (int k = 1; k < steps; k++)
            {
                int3 q = a + (int3)math.round((float3)d * (k / (float)steps));
                if (!grid.InBounds(q)) return false;
                if (cells[grid.Index(q)] != CellType.Air) return false;
            }
            return true;
        }

        /// <summary>
        /// Königin q wird gefüttert: die vollste freie Arbeiterin in ihrer Kammer-Nähe (bis 2 × Kontaktweite, Weg durch
        /// Luft) kommt zu ihr und gibt einen großen Teil ihres Kropfs ab (Hofstaat).
        /// </summary>
        void FeedQueen(int q, float interval)
        {
            Ant a = ants[q];
            AntFood f = food[q];
            float hunger = 1f - f.reserve;
            if (f.rng.NextFloat() >= math.saturate((0.5f + 2f * hunger) * interval * 4f)) { food[q] = f; return; }
            float capQ = Capacity(a);
            float range = 2f * p.contactCells;
            int best = -1;
            float bestCrop = 0f;
            ForNeighbours(a.cell, out int3 q0);
            stamp++;
            for (int nb = 0; nb < 27; nb++)
            {
                int3 qc = q0 + new int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
                if (math.any(qc < 0) || math.any(qc >= crowdGrid.size)) continue;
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
                    if (g.crop < 0.15f * capJ || g.crop <= bestCrop) continue;
                    if (!Reach(a.cell, o.cell, range)) continue;
                    best = j; bestCrop = g.crop;
                }
            }
            if (best < 0) { food[q] = f; return; }
            AntFood d = food[best];
            float give = math.min(capQ - f.crop, d.crop * math.lerp(0.5f, p.giveStarved, hunger) * math.saturate(0.3f + d.reserve));
            if (give <= 1e-4f) { food[q] = f; return; }
            float dur = math.max(p.minShareTime, give / p.shareRate) * math.exp(0.4f * (f.rng.NextFloat() * 2f - 1f));
            d.role = FoodRole.Donor; d.partner = q; d.timer = dur; d.rate = give / dur;
            f.role = FoodRole.Receiver; f.partner = best; f.timer = dur;
            food[best] = d;
            food[q] = f;
            stats[FoodStat.Shares]++;
            stats[FoodStat.QueenFeeds]++;
        }

        /// <summary>Volle i bietet der leersten Nachbarin Futter an (Sammlerinnen geben im Nest weiter).</summary>
        bool TryOffer(int i, float interval)
        {
            Ant a = ants[i];
            AntFood f = food[i];
            if (f.rng.NextFloat() >= p.solicitRate * interval) { food[i] = f; return false; }
            float fillI = f.crop / Capacity(a);
            int best = -1;
            float bestFill = fillI - 0.3f;
            ForNeighbours(a.cell, out int3 q0);
            stamp++;
            for (int nb = 0; nb < 27; nb++)
            {
                int3 q = q0 + new int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
                if (math.any(q < 0) || math.any(q >= crowdGrid.size)) continue;
                int key = Key(q);
                if (visit[key] == stamp) continue; // derselbe Tabellen-Platz schon durchsucht (Hash-Kollision)
                visit[key] = stamp;
                for (int k = cellStart[key]; k < cellStart[key + 1]; k++)
                {
                    int j = cellItems[k];
                    if (j == i) continue;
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
            float give = math.min(space, f.crop * GiveShare(r.reserve, f.reserve));
            if (give <= 1e-4f) { food[i] = f; return false; }
            float dur = math.max(p.minShareTime, give / p.shareRate) * math.exp(0.4f * (f.rng.NextFloat() * 2f - 1f));
            f.role = FoodRole.Donor; f.partner = best; f.timer = dur; f.rate = give / dur;
            r.role = FoodRole.Receiver; r.partner = i; r.timer = dur;
            food[best] = r;
            food[i] = f;
            stats[FoodStat.Shares]++;
            if (ants[best].state == AntState.Queen) stats[FoodStat.QueenFeeds]++;
            return true;
        }

        bool TryFeedLarva(int i, in Ant a, float interval)
        {
            AntFood f = food[i];
            if (f.rng.NextFloat() >= p.larvaFeedRate * interval) { food[i] = f; return false; }
            int best = -1;
            float bestFood = 0.6f; // nur Larven füttern, die unter 60 % satt sind
            ForNeighbours(a.cell, out int3 q0);
            stamp++;
            for (int nb = 0; nb < 27; nb++)
            {
                int3 q = q0 + new int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
                if (math.any(q < 0) || math.any(q >= crowdGrid.size)) continue;
                int key = Key(q);
                if (visit[key] == stamp) continue; // derselbe Tabellen-Platz schon durchsucht (Hash-Kollision)
                visit[key] = stamp;
                for (int k = larvaStart[key]; k < larvaStart[key + 1]; k++)
                {
                    int b = larvaItems[k];
                    if (larvaFood[b] < bestFood && tender[b] < 0 && Reach(a.cell, brood[b].cell)) { best = b; bestFood = larvaFood[b]; }
                }
            }
            if (best < 0) { food[i] = f; return false; }
            float meal = math.min(p.larvaMeal, f.crop);
            tender[best] = i;
            f.role = FoodRole.FeedLarva; f.partner = best;
            f.timer = p.larvaFeedTime * (0.7f + 0.6f * f.rng.NextFloat());
            f.rate = meal / f.timer;
            food[i] = f;
            stats[FoodStat.LarvaFeeds]++;
            return true;
        }

        void TryGroom(int i, in Ant a, float interval)
        {
            AntFood f = food[i];
            if (f.rng.NextFloat() >= p.groomRate * interval) { food[i] = f; return; }
            ForNeighbours(a.cell, out int3 q0);
            stamp++;
            int best = -1, bestD = int.MaxValue;
            for (int nb = 0; nb < 27; nb++)
            {
                int3 q = q0 + new int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
                if (math.any(q < 0) || math.any(q >= crowdGrid.size)) continue;
                int key = Key(q);
                if (visit[key] == stamp) continue; // derselbe Tabellen-Platz schon durchsucht (Hash-Kollision)
                visit[key] = stamp;
                for (int k = cellStart[key]; k < cellStart[key + 1]; k++)
                {
                    int j = cellItems[k];
                    if (j == i) continue;
                    Ant o = ants[j];
                    if (!Free(j, food[j], o)) continue;
                    if (o.state != AntState.Rest && o.state != AntState.Queen && gait[j].mode != GaitMode.Stop) continue;
                    int dist = math.cmax(math.abs(o.cell - a.cell));
                    if (dist >= bestD || !Reach(a.cell, o.cell)) continue;
                    best = j; bestD = dist;
                }
            }
            if (best < 0) { food[i] = f; return; }
            float dur = p.groomTime * math.exp(0.6f * (f.rng.NextFloat() * 2f - 1f));
            AntFood r = food[best];
            r.role = FoodRole.Groomed; r.partner = i; r.timer = dur;
            f.role = FoodRole.Groomer; f.partner = best; f.timer = dur;
            food[best] = r;
            food[i] = f;
            stats[FoodStat.Grooms]++;
        }

        void ForNeighbours(int3 cell, out int3 q0) => q0 = cell / CrowdGrid.Cell;
    }

    /// <summary>Ernährung aller Ameisen (Daten + Einplanen). Gehört zu AntMotion.</summary>
    public sealed class Nutrition : IDisposable
    {
        public FoodSettings Settings { get; private set; }
        public NativeArray<AntFood> Food;
        /// <summary>Futterstand je Brutplatz (nur Larven: 0 = hungrig, 1 = satt).</summary>
        public NativeArray<float> LarvaFood;
        /// <summary>Futterstellen: xyz = Zelle, w = Rest in µl.</summary>
        public NativeArray<float4> Sources;
        public NativeArray<int> Stats;
        NativeArray<float> sourceTimer;
        NativeArray<int> cellStart, cellItems, larvaStart, larvaItems;
        FoodParams fp;
        long tick;
        int mask;
        NativeArray<int> visit, stampRef, tender;

        public void Init(FoodSettings s, int antCount, int broodCount, CrowdGrid crowdGrid, uint seed)
        {
            Dispose();
            Settings = s ?? new FoodSettings();
            fp = FoodParams.From(Settings);
            Food = new NativeArray<AntFood>(antCount, Allocator.Persistent);
            for (int i = 0; i < antCount; i++)
            {
                var rng = new Unity.Mathematics.Random(((uint)(i * 7919 + 13) ^ (seed * 0x85EBCA6Bu)) | 1u);
                // Start: Kropf halb voll, Vorrat gut (die Königin hat für die Gründung große Reserven)
                Food[i] = new AntFood
                {
                    crop = i == 0 ? 0f : 0.4f * fp.cropCapacity * rng.NextFloat(0.5f, 1.5f),
                    reserve = i == 0 ? 1f : rng.NextFloat(0.6f, 1f),
                    partner = -1, cooldown = rng.NextFloat(0f, 10f), rng = rng,
                };
            }
            LarvaFood = new NativeArray<float>(math.max(1, broodCount), Allocator.Persistent);
            for (int b = 0; b < LarvaFood.Length; b++) LarvaFood[b] = 0.7f;
            Sources = new NativeArray<float4>(Settings.enabled && Settings.sourceVolume > 0f ? 1 : 0, Allocator.Persistent);
            sourceTimer = new NativeArray<float>(1, Allocator.Persistent);
            sourceTimer[0] = 0f;
            Stats = new NativeArray<int>(FoodStat.Count, Allocator.Persistent);
            int size = 64;
            while (size < antCount * 2) size <<= 1;
            mask = size - 1;
            cellStart = new NativeArray<int>(size + 2, Allocator.Persistent);
            larvaStart = new NativeArray<int>(size + 2, Allocator.Persistent);
            visit = new NativeArray<int>(size, Allocator.Persistent);
            stampRef = new NativeArray<int>(1, Allocator.Persistent);
            tender = new NativeArray<int>(math.max(1, broodCount), Allocator.Persistent);
            for (int b = 0; b < tender.Length; b++) tender[b] = -1;
            cellItems = new NativeArray<int>(math.max(1, antCount), Allocator.Persistent);
            larvaItems = new NativeArray<int>(math.max(1, broodCount), Allocator.Persistent);
            tick = 0;
        }

        public JobHandle ScheduleTick(float dt, NativeArray<AntGait> gait, AntSystem colony, SoilSystem soil, JobHandle h)
        {
            if (fp.enabled == 0) return h;
            tick++;
            return new NutritionJob
            {
                p = fp, dt = dt, tick = tick, pairEvery = 5, mask = mask, grid = soil.Grid, crowdGrid = colony.CrowdGrid,
                ants = colony.Ants, brood = colony.BroodItems, gait = gait, heightMap = soil.HeightMap, initialHeight = soil.InitialHeight,
                food = Food, larvaFood = LarvaFood, sources = Sources, sourceTimer = sourceTimer, stats = Stats,
                visit = visit, stampRef = stampRef, tender = tender, cells = soil.Cells, cellStart = cellStart, cellItems = cellItems, larvaStart = larvaStart, larvaItems = larvaItems,
            }.Schedule(h);
        }

        /// <summary>Kropf-Größe einer Ameise in µl (wächst mit dem Körpervolumen).</summary>
        public float Capacity(float size)
        {
            float s = size > 0f ? size : 1f;
            return fp.cropCapacity * s * s * s;
        }

        public void Dispose()
        {
            if (Food.IsCreated) Food.Dispose();
            if (LarvaFood.IsCreated) LarvaFood.Dispose();
            if (Sources.IsCreated) Sources.Dispose();
            if (sourceTimer.IsCreated) sourceTimer.Dispose();
            if (Stats.IsCreated) Stats.Dispose();
            if (cellStart.IsCreated) cellStart.Dispose();
            if (cellItems.IsCreated) cellItems.Dispose();
            if (larvaStart.IsCreated) larvaStart.Dispose();
            if (larvaItems.IsCreated) larvaItems.Dispose();
            if (visit.IsCreated) visit.Dispose();
            if (stampRef.IsCreated) stampRef.Dispose();
            if (tender.IsCreated) tender.Dispose();
        }
    }
}
