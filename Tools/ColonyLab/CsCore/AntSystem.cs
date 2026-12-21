using System;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Bereich Ameisenverhalten: Königin, Brut, alle Arbeiterinnen, ihre Duftstoffe, Kammern und das Wachsen der Kolonie.
    /// Liest den Boden (SoilSystem) und verändert ihn nur über SoilEdit (Korn nehmen / Korn ablegen).
    /// Braucht nichts aus UnityEngine (läuft auch ohne Unity, z. B. im Test-Werkzeug).
    ///
    /// Wie ein echtes Lasius-niger-Nest entsteht (vereinfacht):
    /// - Die Königin sitzt mit der Brut in der Brutkammer (Gründungskammer). Aus Puppen schlüpfen neue Arbeiterinnen.
    /// - Junge Arbeiterinnen sind Ammen und bleiben bei der Brut. Die anderen ruhen in Kammern.
    /// - Ob eine Arbeiterin gräbt, hängt vom Platzbedarf der Kolonie ab und von ihrer persönlichen Reizschwelle.
    /// - Wird eine Kammer zu eng, wird sie größer gegraben. Ist sie fertig, bekommt sie neue Ausgänge.
    ///   Gänge, die weit genug von anderen Kammern weg sind, bekommen eine neue Kammer. So wächst das Nest in Stufen.
    /// </summary>
    public sealed class AntSystem : IDisposable
    {
        public const int MaxChambers = 64;
        public const ushort Far = ushort.MaxValue;

        public AntSettings Settings { get; private set; }

        /// <summary>Alle Ameisen. [0] ist die Königin, danach die Arbeiterinnen (noch nicht geschlüpfte = Unborn).</summary>
        public NativeArray<Ant> Ants;
        /// <summary>Brut: Eier, Larven, Puppen (Stadium None = leer / schon geschlüpft).</summary>
        public NativeArray<Brood> BroodItems;
        /// <summary>Duftstoffe je Zelle (gleiches Raster wie der Boden).</summary>
        public NativeArray<float> DigPher, TrailPher, BuildPher;
        /// <summary>Kammern: xyz = Mitte (Zelle), w = 0 unbenutzt, sonst 1 + geplante Ausgänge. [0] = Brutkammer der Königin.</summary>
        public NativeArray<float4> Chambers;
        /// <summary>Kammer-Form: Halbachsen x, y, z (mm) und w = Ausbaustufe 0..1.</summary>
        public NativeArray<float4> ChamberShape;
        /// <summary>Kammer-Zustand: x = Platz, wenn fertig ausgebaut (mm³), y = schon gegraben, z = gebraucht, w = gemachte Ausgänge.</summary>
        public NativeArray<float4> ChamberInfo;
        /// <summary>Weg-Wissen der Ameisen (Schritte bis): nach draußen, zur nächsten Kammer mit Platz, zur Brutkammer.</summary>
        public NativeArray<ushort> DistOut, DistRest, DistBrood;
        /// <summary>Weg zur Puppenkammer (Ammen tragen Puppen dorthin).</summary>
        public NativeArray<ushort> DistPupa;
        /// <summary>Vorgezeichnete Ausgänge aus Kammern (Richtung + Restlänge je Erdzelle, 0 = keiner).</summary>
        public NativeArray<byte> ExitMark;
        /// <summary>Arbeitende Ameisen je 4-mm-Zelle (Gedränge).</summary>
        public NativeArray<int> Crowd;
        /// <summary>Zähler, Index siehe AntStat.</summary>
        public NativeArray<int> Stats;
        /// <summary>Ameisen je Aufgabe (16 Aufgaben + schlafend), nur vom C++-Kern gefüllt.</summary>
        public NativeArray<int> TaskCount;
        /// <summary>Tempo-Faktor je Ameise aus der Bewegungsschicht (AntMotion): 0 = steht gerade (Stopp, Putzen, Begegnung).</summary>
        public NativeArray<float> GaitSpeed;
        /// <summary>Futterspur auf der Oberfläche, je Spalte (x + Breite · z).</summary>
        public NativeArray<float> FoodTrail;
        /// <summary>[0] = Anregung durch heimgekehrte Sammlerinnen, [1] = Hunger der Kolonie 0..1.</summary>
        public NativeArray<float> Recruit;
        /// <summary>Ernährung aus der Bewegungsschicht (Nutrition); SimWorld setzt sie vor jedem Tick. Leer = ohne Hunger.</summary>
        public NativeArray<AntFood> Food;
        public NativeArray<float4> FoodSources;
        public bool FoodOn;
        public float CropCapacity = 0.6f;
        NativeArray<int> tipRequest;
        NativeArray<AntFood> noFood;
        NativeArray<float4> noSources;

        public CrowdGrid CrowdGrid { get; private set; }
        public int3 NestEntrance { get; private set; }
        /// <summary>0..1: Wie viel Nest fehlt noch? Bei 0 hören die Ameisen auf, Gänge zu graben (Grab-Stopp).</summary>
        public float DigDemand { get; private set; } = 1f;
        /// <summary>0..1: Wie viel Tiefe fehlt dem Nest noch? (erst tief, dann breit)</summary>
        public float Deepen { get; private set; } = 1f;
        int soilTop;

        NativeArray<AntIntent> intents;
        NativeArray<int> queueOut, queueRest, queueBrood, queuePupa, queueLen;
        AntParams p;
        GridInfo grid;
        uint seed;

        /// <summary>Schon geschlüpfte Arbeiterinnen (ohne Königin).</summary>
        public int ActiveAnts => Stats.IsCreated ? Stats[AntStat.Hatched] : 0;

        /// <summary>Ziel-Nestvolumen in Zellen für die jetzige Koloniegröße.</summary>
        public float NestTarget => math.max(1f, Settings.nestVolumePerAnt * ActiveAnts * math.pow(grid.cell * 10f, -3f));

        /// <summary>0..1: Wie weit ist das Nest für die jetzige Koloniegröße fertig gegraben?</summary>
        public float NestProgress => Stats.IsCreated ? math.saturate(Stats[AntStat.NestVolume] / NestTarget) : 0f;

        public void Init(AntSettings s, SoilSystem soil, uint seed)
        {
            Dispose();
            Settings = s;
            this.seed = seed;
            p = AntParams.From(s);
            grid = soil.Grid;
            soilTop = math.max(1, soil.SoilTop);
            Deepen = 1f;
            var g = grid;
            DigPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            TrailPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            BuildPher = new NativeArray<float>(g.CellCount, Allocator.Persistent);
            DistOut = NewDist(g.CellCount);
            DistRest = NewDist(g.CellCount);
            DistBrood = NewDist(g.CellCount);
            DistPupa = NewDist(g.CellCount);
            ExitMark = new NativeArray<byte>(g.CellCount, Allocator.Persistent);
            int qn = math.max(1024, g.size.x * g.size.z * math.min(g.size.y, 160));
            queueOut = new NativeArray<int>(qn, Allocator.Persistent);
            queueRest = new NativeArray<int>(qn, Allocator.Persistent);
            queueBrood = new NativeArray<int>(qn, Allocator.Persistent);
            queuePupa = new NativeArray<int>(qn, Allocator.Persistent);
            queueLen = new NativeArray<int>(4, Allocator.Persistent);
            CrowdGrid = CrowdGrid.Create(g);
            Crowd = new NativeArray<int>(CrowdGrid.Count, Allocator.Persistent);
            Chambers = new NativeArray<float4>(MaxChambers, Allocator.Persistent);
            ChamberShape = new NativeArray<float4>(MaxChambers, Allocator.Persistent);
            ChamberInfo = new NativeArray<float4>(MaxChambers, Allocator.Persistent);
            Stats = new NativeArray<int>(AntStat.Count, Allocator.Persistent);
            FoodTrail = new NativeArray<float>(g.ColumnCount, Allocator.Persistent);
            Recruit = new NativeArray<float>(2, Allocator.Persistent);
            tipRequest = new NativeArray<int>(1, Allocator.Persistent);
            tipRequest[0] = -1;
            noFood = new NativeArray<AntFood>(1, Allocator.Persistent);
            noSources = new NativeArray<float4>(0, Allocator.Persistent);
            DigDemand = 1f;

            DigFoundingChamber(soil);
            SpawnAnts(soil, math.max(1, s.antCount));
        }

        static NativeArray<ushort> NewDist(int n)
        {
            var a = new NativeArray<ushort>(n, Allocator.Persistent);
            for (int i = 0; i < n; i++) a[i] = Far;
            return a;
        }

        /// <summary>
        /// Gründungskammer: Wie bei einer echten Lasius-Kolonie hat die Königin einen kurzen Schacht mit einer
        /// kleinen Kammer gegraben, einige Zentimeter tief. Wo genau, hängt von der Nest-Nummer ab: irgendwo im Erdblock
        /// (meist im vorderen oder hinteren Drittel), bei etwa jedem dritten Nest direkt an einer Scheibe – meist vorne,
        /// manchmal hinten, links oder rechts. Dann sieht man die Königin von Anfang an.
        /// Mit Nestlage "Vorne" (Standard) beginnt es immer an oder bis 2 cm hinter der vorderen Scheibe.
        /// Die Kammer ist noch klein (Ausbaustufe 0,5) und wächst, sobald die Kolonie mehr Platz braucht.
        /// </summary>
        void DigFoundingChamber(SoilSystem soil)
        {
            var g = grid;
            var placeRng = new Unity.Mathematics.Random((seed * 1664525u + 1013904223u) | 1u);
            int cx = (int)(g.size.x * placeRng.NextFloat(0.15f, 0.85f));
            int cz;
            int wall = -1; // -1 = im Block, 0 vorne, 1 hinten, 2 links, 3 rechts
            if (placeRng.NextFloat() < Settings.foundAtGlass)
            {
                float w = placeRng.NextFloat();
                wall = w < 0.5f ? 0 : w < 0.7f ? 1 : w < 0.85f ? 2 : 3;
            }
            float inner = placeRng.NextFloat(6f, math.max(7f, math.min(45f, g.size.z * 0.4f)));
            bool fromBack = placeRng.NextFloat() < 0.3f;
            if (Settings.nestStart == NestStart.Vorne)
            {
                // Nestlage "vorne": direkt an der Frontscheibe oder höchstens 2 cm dahinter, so sieht man das Nest von vorne
                wall = wall >= 0 ? 0 : -1;
                inner = placeRng.NextFloat(5f, math.max(6f, math.min(20f, g.size.z * 0.3f)));
                fromBack = false;
            }
            cz = wall == 0 ? 1 : wall == 1 ? g.size.z - 2 :
                 wall >= 2 ? (int)placeRng.NextFloat(g.size.z * 0.2f, g.size.z * 0.8f) :
                 fromBack ? g.size.z - 1 - (int)inner : (int)inner;
            if (wall == 2) cx = 1;
            if (wall == 3) cx = g.size.x - 2;
            bool atGlass = wall >= 0;
            int top = g.size.y - 1;
            while (top > 0 && soil.IsAir(new int3(cx, top, cz))) top--;
            int depth = math.min((int)placeRng.NextFloat(25f, 40f), top - 6);
            // 3 geplante Ausgänge (Lasius: 2–4 Gänge ab der Gründungskammer)
            var center = new float4(cx, top - depth, cz, 1f + 3f + (atGlass ? 0.5f : 0f));
            float rLong = p.chamberRadiusMax + 2f;
            var shape = wall == 0 || wall == 1 ? new float4(rLong, p.chamberHeight + 0.5f, 7f, 0.5f)
                      : wall >= 2 ? new float4(7f, p.chamberHeight + 0.5f, rLong, 0.5f)
                      : new float4(p.chamberRadiusMax, p.chamberHeight + 0.5f, p.chamberRadiusMax * 0.8f, 0.5f);
            Chambers[0] = center;
            ChamberShape[0] = shape;
            Stats[AntStat.Chambers] = 1;

            ChamberUtil.Bounds(g, center, shape, out int3 lo, out int3 hi);
            for (int z = lo.z; z <= hi.z; z++)
            for (int y = lo.y; y <= hi.y; y++)
            for (int x = lo.x; x <= hi.x; x++)
                if (ChamberUtil.Inside(new int3(x, y, z), center, shape)) soil.Carve(new int3(x, y, z));
            // Schacht (3 × 3 mm) von der Kammer bis nach oben (an einer Scheibe direkt am Glas)
            int x0 = math.max(0, cx - 1), x1 = math.min(g.size.x - 1, x0 + 2);
            int z0 = math.max(0, cz - 1), z1 = math.min(g.size.z - 1, z0 + 2);
            x0 = x1 - 2; z0 = z1 - 2;
            for (int y = (int)center.y; y <= top; y++)
            for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++)
                soil.Carve(new int3(x, y, z));
            for (int z = math.max(0, z0 - 2); z <= math.min(g.size.z - 1, z1 + 2); z++)
            for (int x = math.max(0, x0 - 2); x <= math.min(g.size.x - 1, x1 + 2); x++)
                DigPher[g.Index(x, (int)center.y, z)] = 2f;
            NestEntrance = new int3(cx, top + 1, cz);
        }

        /// <summary>Freie Zelle auf dem Boden der Brutkammer (dort liegen Königin und Brut).</summary>
        int3 FloorCell(SoilSystem soil, ref Unity.Mathematics.Random rng)
        {
            float4 ch = Chambers[0];
            float4 sh = ChamberShape[0];
            for (int tries = 0; tries < 60; tries++)
            {
                var c = new int3((int)ch.x + rng.NextInt(-(int)(sh.x * sh.w), (int)(sh.x * sh.w) + 1), (int)ch.y, (int)ch.z + rng.NextInt(0, 4));
                if (!soil.IsAir(c)) continue;
                while (c.y > 0 && soil.IsAir(c + new int3(0, -1, 0))) c.y--;
                return c;
            }
            return new int3((int)ch.x, (int)ch.y, (int)ch.z + 1);
        }

        void SpawnAnts(SoilSystem soil, int count)
        {
            var g = grid;
            var s = Settings;
            Ants = new NativeArray<Ant>(count + 1, Allocator.Persistent);
            intents = new NativeArray<AntIntent>(count + 1, Allocator.Persistent);
            BroodItems = new NativeArray<Brood>(count, Allocator.Persistent);
            var rng = new Unity.Mathematics.Random(seed | 1u);
            bool grows = s.colonyGrows;
            int startActive = grows ? math.clamp(s.startWorkers, 1, count) : count;
            Stats[AntStat.Hatched] = startActive;
            Stats[AntStat.Born] = startActive;

            Stats[AntStat.PupaChamber] = 0; // Puppen liegen anfangs bei der Königin

            // Die Königin
            var qc = FloorCell(soil, ref rng);
            Ants[0] = new Ant
            {
                cell = qc, prev = qc, stepLength = 1f, heading = new float3(1, 0, 0), state = AntState.Queen,
                rng = new Unity.Mathematics.Random((seed * 2654435761u) | 1u), eagerness = 0f, pace = 0.5f, size = 1.8f,
                threshold = 100f, capacity = 0, broodItem = -1,
            };

            for (int i = 1; i <= count; i++)
            {
                int x = rng.NextInt(2, g.size.x - 2);
                int z = rng.NextInt(2, g.size.z - 2);
                int y = 0;
                while (y < g.size.y - 1 && !soil.IsAir(new int3(x, y, z))) y++;
                var c = grows ? FloorCell(soil, ref rng) : new int3(x, y, z);
                float ang = rng.NextFloat(0f, math.PI * 2f);
                bool active = i <= startActive;
                // Körpergröße: Die ersten Arbeiterinnen (Nanitics) zieht die Königin allein und ohne Futter von außen auf,
                // sie sind deutlich kleiner. Danach streut die Größe (Lasius niger: ca. 3,5–5 mm).
                float size = i <= s.naniticWorkers
                    ? s.naniticSize * (1f + 0.05f * rng.NextFloat(-1f, 1f))
                    : 1f + s.sizeSpread * (rng.NextFloat(-1f, 1f) + rng.NextFloat(-1f, 1f));
                // Tragkraft wächst mit dem Körpergewicht (∝ Größe³): große Arbeiterinnen tragen mehr Erde.
                int capacity = math.clamp((int)math.round(s.baseCapacity * size * size * size), 1, 4 * s.baseCapacity);
                Ants[i] = new Ant
                {
                    cell = c,
                    prev = c,
                    progress = rng.NextFloat(),
                    stepLength = 1f,
                    heading = new float3(math.cos(ang), 0f, math.sin(ang)),
                    state = active ? (grows ? AntState.Rest : AntState.Explore) : AntState.Unborn,
                    rng = new Unity.Mathematics.Random(((uint)(i * 7919 + 17) ^ (seed * 2654435761u)) | 1u),
                    eagerness = 1f + s.traitSpread * rng.NextFloat(-1f, 1f),
                    // längere Beine, etwas schneller
                    pace = (1f + 0.5f * s.traitSpread * rng.NextFloat(-1f, 1f)) * (0.6f + 0.4f * size),
                    threshold = rng.NextFloat(s.thresholdMin, s.thresholdMax),
                    // Die ersten Arbeiterinnen (Nanitics) machen von Anfang an alles, auch graben.
                    age = active ? s.nurseAge * rng.NextFloat(1f, 2f) : 0f,
                    size = size,
                    capacity = capacity,
                    broodItem = -1,
                };
            }
        }

        /// <summary>
        /// Ein Simulationsschritt der Ameisen (läuft vor der Sandphysik): Brut entwickeln, Wege und Kammern
        /// aktualisieren, Gedränge zählen, entscheiden (parallel), Graben/Ablegen ausführen, Duftstoffe verfliegen lassen.
        /// </summary>
        public JobHandle ScheduleTick(long tick, float tickSeconds, SoilSystem soil, JobHandle h)
        {
            var g = grid;
            var s = Settings;
            bool foodOn = FoodOn && Food.IsCreated && Food.Length == Ants.Length;

            if (tick % 200 == 0) // Nestgröße messen (für den Grab-Stopp)
                h = new NestVolumeJob { grid = g, cells = soil.Cells, initialHeight = soil.InitialHeight, stats = Stats }.Schedule(h);

            if (tick % 20 == 0)
                h = new BroodJob
                {
                    grid = g, p = p, tick = tick, dt = 20 * tickSeconds, seed = seed, grows = s.colonyGrows,
                    startWorkers = s.startWorkers,
                    ticksPerEgg = (long)math.max(1f, s.hatchSeconds / tickSeconds),
                    cells = soil.Cells, chambers = Chambers, shapes = ChamberShape,
                    ants = Ants, brood = BroodItems, stats = Stats,
                }.Schedule(h);

            if (tick % 100 == 1) // Wege und Kammern alle 5 simulierten Sekunden neu bewerten
                h = new NestFieldJob
                {
                    grid = g, p = p, tick = tick, seed = seed, digDemand = DigDemand,
                    cells = soil.Cells, heightMap = soil.HeightMap, initialHeight = soil.InitialHeight,
                    ants = Ants, brood = BroodItems, chambers = Chambers, shapes = ChamberShape, info = ChamberInfo,
                    distOut = DistOut, distRest = DistRest, distBrood = DistBrood, distPupa = DistPupa, exitMark = ExitMark, digPher = DigPher,
                    queueOut = queueOut, queueRest = queueRest, queueBrood = queueBrood, queuePupa = queuePupa, queueLen = queueLen, stats = Stats,
                    tipRequest = tipRequest,
                }.Schedule(h);

            h = new CrowdCountJob { crowdGrid = CrowdGrid, ants = Ants, crowd = Crowd }.Schedule(h);

            h = new AntDecideJob
            {
                grid = g, p = p, dt = tickSeconds, nestEntrance = NestEntrance,
                digDemand = DigDemand, deepen = Deepen, brood = BroodItems, crowdGrid = CrowdGrid, crowd = Crowd, chambers = Chambers, shapes = ChamberShape,
                cells = soil.Cells, moisture = soil.Moisture, digPher = DigPher, trailPher = TrailPher, buildPher = BuildPher,
                distOut = DistOut, distRest = DistRest, distBrood = DistBrood, distPupa = DistPupa, exitMark = ExitMark,
                heightMap = soil.HeightMap, initialHeight = soil.InitialHeight, ants = Ants, intents = intents,
                gait = GaitSpeed,
                food = foodOn ? Food : noFood, foodSources = foodOn ? FoodSources : noSources, foodTrail = FoodTrail, recruit = Recruit,
                foodOn = (byte)(foodOn ? 1 : 0), cropCapacity = CropCapacity,
            }.Schedule(Ants.Length, 64, h);

            h = new AntApplyJob
            {
                grid = g, p = p, soil = soil.Edit,
                ants = Ants, intents = intents,
                digPher = DigPher, trailPher = TrailPher, buildPher = BuildPher, exitMark = ExitMark,
                stats = Stats, heightMap = soil.HeightMap, initialHeight = soil.InitialHeight,
                chambers = Chambers, shapes = ChamberShape, brood = BroodItems,
                dt = tickSeconds, tick = tick, foodOn = (byte)(foodOn ? 1 : 0), food = foodOn ? Food : noFood, foodTrail = FoodTrail, recruit = Recruit,
                tipRequest = tipRequest,
            }.Schedule(h);

            if (tick % 100 == 0) // Duftstoffe verfliegen (alle 5 simulierten Sekunden)
            {
                float sec = 100 * tickSeconds;
                h = new PheromoneDecayJob
                {
                    digFactor = math.pow(0.5f, sec / math.max(1f, s.digHalfLife)),
                    trailFactor = math.pow(0.5f, sec / math.max(1f, s.trailHalfLife)),
                    buildFactor = math.exp(-sec / math.max(1f, s.buildLifetime)),
                    digPher = DigPher, trailPher = TrailPher, buildPher = BuildPher,
                }.Schedule(g.CellCount, 4096, h);
            }
            return h;
        }

        /// <summary>
        /// Nach den Ticks (Jobs fertig): Grab-Stopp nachführen (Toffin et al. 2009). Die Kolonie gräbt Gänge, bis das
        /// Nest etwa nestVolumePerAnt mm³ pro Ameise groß ist. Kurz davor wird das Graben langsamer (S-Kurve).
        /// </summary>
        public void AfterTicks()
        {
            int volume = Stats[AntStat.NestVolume];
            if (volume <= 0) return; // noch nicht gemessen
            DigDemand = math.saturate((1f - volume / NestTarget) * 4f);
            Deepen = math.saturate(1f - Stats[AntStat.MaxDepth] / (Settings.targetDepth * soilTop));
        }

        public void Dispose()
        {
            if (Ants.IsCreated) Ants.Dispose();
            if (BroodItems.IsCreated) BroodItems.Dispose();
            if (intents.IsCreated) intents.Dispose();
            if (DigPher.IsCreated) DigPher.Dispose();
            if (TrailPher.IsCreated) TrailPher.Dispose();
            if (BuildPher.IsCreated) BuildPher.Dispose();
            if (DistOut.IsCreated) DistOut.Dispose();
            if (DistRest.IsCreated) DistRest.Dispose();
            if (DistBrood.IsCreated) DistBrood.Dispose();
            if (DistPupa.IsCreated) DistPupa.Dispose();
            if (ExitMark.IsCreated) ExitMark.Dispose();
            if (queueOut.IsCreated) queueOut.Dispose();
            if (queueRest.IsCreated) queueRest.Dispose();
            if (queueBrood.IsCreated) queueBrood.Dispose();
            if (queuePupa.IsCreated) queuePupa.Dispose();
            if (queueLen.IsCreated) queueLen.Dispose();
            if (Chambers.IsCreated) Chambers.Dispose();
            if (ChamberShape.IsCreated) ChamberShape.Dispose();
            if (ChamberInfo.IsCreated) ChamberInfo.Dispose();
            if (Crowd.IsCreated) Crowd.Dispose();
            if (Stats.IsCreated) Stats.Dispose();
            if (FoodTrail.IsCreated) FoodTrail.Dispose();
            if (Recruit.IsCreated) Recruit.Dispose();
            if (tipRequest.IsCreated) tipRequest.Dispose();
            if (noFood.IsCreated) noFood.Dispose();
            if (noSources.IsCreated) noSources.Dispose();
        }
    }
}
