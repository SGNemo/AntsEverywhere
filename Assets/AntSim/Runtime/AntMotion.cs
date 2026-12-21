using System;
using Unity.Burst;
using Unity.Collections;
using Unity.Jobs;
using Unity.Mathematics;

namespace AntSim
{
    /// <summary>
    /// Bewegungsschicht über dem Verhalten (AntSystem). Zwei Teile:
    ///
    /// 1. Gang (im Simulations-Tick, deterministisch): Echte Ameisen laufen nicht gleichmäßig, sondern in kurzen
    ///    Laufphasen mit Stopps dazwischen, in denen sie mit den Fühlern tasten und den Kopf schwenken. Ab und zu putzen
    ///    sie sich, und wenn sie einer Nestgenossin begegnen, betrillern sie sich kurz mit den Fühlern.
    ///    Ergebnis je Ameise ist ein Tempo-Faktor (Gait), mit dem AntDecideJob ihren Schritt-Fortschritt multipliziert.
    ///    Mit keepThroughput laufen sie zwischen den Pausen etwas schneller, sodass sie im Mittel gleich viel schaffen.
    ///
    /// 2. Körper (nur fürs Zeichnen, nicht deterministisch nötig, ändert nichts an der Simulation): Kopf, Brust und
    ///    Hinterleib sind drei Punkte mit festen Abständen (Kettenprinzip wie bei Seil-/Wurm-Physik). Der Kopf folgt dem
    ///    logischen Weg der Ameise mit Schlängeln und Zufall, Brust und Hinterleib ziehen hinterher. Ein Abstandsfeld aus
    ///    den Bodenzellen hält den Körper an der Oberfläche (auch an Wänden und Decken). Ameisen schieben sich gegenseitig
    ///    weg. Beine setzen echte Fußpunkte (Dreifuß-Gang) und Fühler schwingen und tasten.
    /// </summary>
    public static class GaitMode
    {
        public const byte Walk = 0;   // läuft
        public const byte Stop = 1;   // kurzer Stopp: Fühler tasten, Kopf schwenkt
        public const byte Groom = 2;  // putzt Fühler und Beine
        public const byte Meet = 3;   // Begegnung: Fühler-Kontakt mit einer Nestgenossin
        public const byte Still = 4;  // steht still (Königin, ruhend in der Kammer)
        public const byte Share = 5;  // Mund-zu-Mund-Füttern (gibt oder bekommt), steht Kopf an Kopf
        public const byte Drink = 6;  // trinkt an der Futterstelle
        public const byte Tend = 7;   // Amme füttert eine Larve
        public const byte Allogroom = 8; // putzt eine Nestgenossin oder wird geputzt
    }

    /// <summary>Gang-Zustand einer Ameise (im Simulations-Tick).</summary>
    public struct AntGait
    {
        public byte mode;
        public float timer;     // Restdauer des Zustands in s
        public float jitter;    // langsam schwankendes Tempo (Ornstein-Uhlenbeck)
        public float ramp;      // 0..1 Anlaufen nach einem Stopp
        public float speed;     // Ergebnis: Tempo-Faktor für AntDecideJob (0 = steht)
        public float hesitate;  // > 0: zögert gerade (s)
        public byte onTrail;    // 1 = läuft auf einer Duftspur (Fühler eng und tief)
        public float mean;      // gleitender Mittelwert des Tempos ohne Ausgleich (für keepThroughput)
        public int groomSide;   // welcher Fühler geputzt wird (-1 / +1)
        public Unity.Mathematics.Random rng;
    }

    /// <summary>Werte für die Jobs (aus MotionSettings).</summary>
    public struct MotionParams
    {
        public byte enabled, keepThroughput;
        public float walkBout, stopTime, groomShare, groomTime, meetRate, meetTime, carryFocus, restSlow;
        public float speedJitter, rampTime, surfaceSpeed, nestSpeed, maxBoost, restPause;
        public float meander, meanderWave, wander, follow, strideBodyLengths, antennaHz, antennaSearchHz, bodyPush, maxStepHz;

        public static MotionParams From(MotionSettings s) => new MotionParams
        {
            enabled = (byte)(s.enabled ? 1 : 0), keepThroughput = (byte)(s.keepThroughput ? 1 : 0),
            walkBout = math.max(0.05f, s.walkBout), stopTime = math.max(0f, s.stopTime),
            groomShare = math.saturate(s.groomShare), groomTime = math.max(0f, s.groomTime),
            meetRate = math.max(0f, s.meetRate), meetTime = math.max(0f, s.meetTime),
            carryFocus = math.max(0.1f, s.carryFocus), restSlow = math.max(1f, s.restSlow),
            speedJitter = math.max(0f, s.speedJitter), rampTime = math.max(0.01f, s.rampTime),
            surfaceSpeed = math.max(0.1f, s.surfaceSpeed), nestSpeed = math.max(0.1f, s.nestSpeed),
            maxBoost = math.max(1f, s.maxBoost), restPause = math.max(0f, s.restPause),
            meander = s.meander, meanderWave = math.max(0.05f, s.meanderWave), wander = s.wander,
            follow = math.max(0.5f, s.follow), strideBodyLengths = math.max(0.1f, s.strideBodyLengths),
            antennaHz = s.antennaHz, antennaSearchHz = s.antennaSearchHz, bodyPush = s.bodyPush,
            maxStepHz = math.max(2f, s.maxStepHz),
        };

        /// <summary>
        /// Schrittlänge (cm) je Tempo: wächst mit v^0,45 (L. niger, Zollikofer 1994), ca. 0,8 Körperlängen bei 30 mm/s.
        /// strideBodyLengths ist die Länge bei 30 mm/s.
        /// </summary>
        public static float Stride(in MotionParams m, float speed, float scale)
        {
            // Schrittfrequenz f = 19 Hz · (v / 30 mm/s)^0,55 (L. niger 19 Hz), Schrittlänge = v / f.
            // Über maxStepHz wird die Frequenz gedeckelt (sonst flimmern die Beine bei 30–60 Bildern/s), der Schritt wird länger.
            float bl = AntShape.Length * scale;
            float v = math.max(speed, 0.05f);
            float f = math.clamp(19f * math.pow(v / 3f, 0.55f), 2f, m.maxStepHz);
            return math.clamp(v / f, 0.12f * bl, 1.1f * bl);
        }
    }

    /// <summary>
    /// Gang je Ameise und Tick. Läuft vor AntDecideJob. Liest nur Ants/Crowd/Höhen, schreibt nur Gait/Speed.
    /// Eigener Zufall je Ameise, damit der Zufall des Verhaltens unberührt bleibt.
    ///
    /// Zahlen (Lauf-Recherche, siehe Recherche-Doc): Laufphasen und Pausen sind schief verteilt (log-normal), viele
    /// kurze Stopps unter 1 s, selten lange (Temnothorax: Laufphase geometr. Mittel 8–10 s, Pause 1,3 s). Suchende
    /// Ameisen draußen halten etwa alle 1,7 s für ~0,4 s zum Abtasten an (Melophorus). Putzen ~5 % der Zeit.
    /// Draußen laufen Lasius niger 25–45 mm/s, in Gängen eher 7–8 mm/s (Solenopsis).
    /// </summary>
    [BurstCompile]
    public struct GaitTickJob : IJobParallelFor
    {

        public MotionParams m;
        public float dt;
        public GridInfo grid;
        public CrowdGrid crowdGrid;
        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<int> crowd;
        [ReadOnly] public NativeArray<int> heightMap;
        [ReadOnly] public NativeArray<int> initialHeight;
        [ReadOnly] public NativeArray<float> trailPher;
        [ReadOnly] public NativeArray<AntFood> food; // leer = keine Ernährung
        public float starveSlow;                      // Ausgehungerte laufen bis zu so viel langsamer
        public NativeArray<AntGait> gait;
        public NativeArray<float> speed;

        public void Execute(int i)
        {
            Ant a = ants[i];
            AntGait g = gait[i];
            if (m.enabled == 0)
            {
                g.mode = GaitMode.Walk;
                g.speed = 1f;
                gait[i] = g;
                speed[i] = 1f;
                return;
            }
            // Füttern, Trinken, Putzen einer Nestgenossin: steht still, solange es dauert (Nutrition.cs)
            byte role = food.Length > i ? food[i].role : FoodRole.None;
            if (role != FoodRole.None)
            {
                g.mode = role == FoodRole.Drink ? GaitMode.Drink : role == FoodRole.FeedLarva ? GaitMode.Tend
                       : role == FoodRole.Groomer || role == FoodRole.Groomed ? GaitMode.Allogroom : GaitMode.Share;
                g.timer = 0f; // danach neu entscheiden (Laufphase)
                g.ramp = 0f;
                g.speed = 0f;
                gait[i] = g;
                speed[i] = 0f;
                return;
            }
            if (g.mode >= GaitMode.Share) { g.mode = GaitMode.Stop; g.timer = 0.3f; } // nach dem Kontakt kurz orientieren
            if (a.state == AntState.Unborn || a.state == AntState.Queen)
            {
                // Königin: steht (AntDecideJob bewegt sie nicht), putzt sich aber ab und zu
                g.mode = a.state == AntState.Queen && g.timer > 0f && g.groomSide != 0 ? GaitMode.Groom : GaitMode.Still;
                g.timer -= dt;
                if (a.state == AntState.Queen && g.timer <= 0f)
                {
                    bool groom = g.rng.NextFloat() < 0.3f;
                    g.groomSide = groom ? (g.rng.NextBool() ? 1 : -1) : 0;
                    g.timer = LogNormal(ref g.rng, groom ? m.groomTime : 6f, 0.8f);
                }
                g.speed = 0f;
                gait[i] = g;
                speed[i] = 0f;
                return;
            }

            bool carry = a.state == AntState.Carry || a.state == AntState.BroodCarry;
            bool rest = a.state == AntState.Rest;
            bool outside = AntUtil.AtSurface(grid, heightMap, initialHeight, a.cell);
            bool onTrail = trailPher[grid.Index(a.cell)] > 0.05f;
            // Suchen draußen ohne Spur: oft kurz anhalten und tasten (Melophorus: alle ~1,7 s für ~0,4 s)
            g.onTrail = (byte)(onTrail ? 1 : 0);
            bool searching = !carry && !rest && !onTrail && (outside || a.state == AntState.Forage);

            float bout = m.walkBout, pause = m.stopTime, pauseSigma = 0.8f;
            if (carry) bout *= m.carryFocus;
            if (rest) { bout /= m.restSlow; pause = m.restPause; pauseSigma = 1.5f; } // Ruhende: lange Pausen mit langem Schwanz
            if (searching) { bout = math.min(bout, 1.7f); pause = math.min(pause, 0.4f); }

            g.timer -= dt;
            if (g.timer <= 0f)
            {
                if (g.mode == GaitMode.Walk)
                {
                    if (!carry && g.rng.NextFloat() < m.groomShare * (rest ? 2f : 1f))
                    {
                        g.mode = GaitMode.Groom;
                        g.timer = LogNormal(ref g.rng, m.groomTime, 0.6f);
                        g.groomSide = g.rng.NextBool() ? 1 : -1;
                    }
                    else
                    {
                        g.mode = GaitMode.Stop;
                        g.timer = LogNormal(ref g.rng, pause, pauseSigma);
                    }
                }
                else
                {
                    g.mode = GaitMode.Walk;
                    g.timer = LogNormal(ref g.rng, bout, 0.9f);
                    g.ramp = 0f;
                }
            }

            // Begegnung: je mehr Nestgenossinnen nah sind, desto eher ein kurzer Fühler-Kontakt (nicht beim Tragen).
            if (g.mode == GaitMode.Walk && !carry && m.meetRate > 0f)
            {
                int n = crowd[crowdGrid.Index(a.cell)] - 1;
                if (n > 0 && g.rng.NextFloat() < m.meetRate * n * dt)
                {
                    g.mode = GaitMode.Meet;
                    g.timer = LogNormal(ref g.rng, m.meetTime, 0.7f);
                }
            }

            // Tempo: langsam schwankend (OU-Prozess, Zeitkonstante 1 s) und mit kurzem Anlaufen
            float theta = 1f;
            g.jitter += -theta * g.jitter * dt + m.speedJitter * math.sqrt(2f * theta * dt) * Normal(ref g.rng);
            g.jitter = math.clamp(g.jitter, -0.6f, 0.8f);

            // Kurzes Zögern beim Laufen: alle 1–3 s für 0,1–0,3 s langsamer (tastendes Laufen statt Fließband)
            g.hesitate -= dt;
            float hes = 1f;
            if (g.hesitate > 0f) hes = 0.35f;
            else if (g.rng.NextFloat() < dt / 2f) g.hesitate = g.rng.NextFloat(0.1f, 0.3f);

            float v = 0f;
            if (g.mode == GaitMode.Walk)
            {
                g.ramp = math.min(1f, g.ramp + dt / m.rampTime);
                v = (1f + g.jitter) * (0.3f + 0.7f * g.ramp) * hes;
            }
            // Durchsatz halten: gleitender Mittelwert des Tempos (ca. 2 min). Wer gerade viel steht, läuft danach
            // etwas schneller (höchstens maxBoost), sodass im Mittel ähnlich viele Schritte entstehen wie ohne Pausen.
            float k = math.min(1f, dt / 120f);
            g.mean = g.mean <= 0f ? 1f : math.lerp(g.mean, v, k);
            float boost = m.keepThroughput != 0 && !rest ? math.min(m.maxBoost, 1f / math.max(g.mean, 0.2f)) : 1f;
            // Ort: draußen viel schneller als im engen Gang; Lasten bremsen, Brut wird vorsichtig getragen
            float place = outside && !rest ? m.surfaceSpeed * (carry ? 0.7f : 1f) : m.nestSpeed;
            if (a.state == AntState.BroodCarry) place *= 0.7f;
            // Hunger: unter 20 % Vorrat werden Ameisen träger
            float starve = food.Length > i ? 1f - starveSlow * math.saturate((0.2f - food[i].reserve) / 0.2f) : 1f;
            v *= boost * place * starve;

            g.speed = v;
            gait[i] = g;
            speed[i] = v;
        }

        /// <summary>Log-normal verteilte Dauer mit gegebenem Median (schief: viele kurze, wenige lange).</summary>
        static float LogNormal(ref Unity.Mathematics.Random rng, float median, float sigma)
        {
            if (median <= 0f) return 0f;
            return median * math.exp(sigma * Normal(ref rng));
        }

        static float Normal(ref Unity.Mathematics.Random rng)
        {
            float u1 = math.max(1e-6f, rng.NextFloat());
            float u2 = rng.NextFloat();
            return math.sqrt(-2f * math.log(u1)) * math.cos(6.2831853f * u2);
        }
    }

    // =====================================================================
    // Körper (nur Darstellung)
    // =====================================================================

    /// <summary>Körper einer Ameise in Weltkoordinaten (cm). Kopf, Brust, Hinterleib = Mittelpunkte der Körperteile.</summary>
    public struct AntBody
    {
        public float3 head, thorax, gaster;
        public float3 up;           // Körper-Oben (zeigt vom Untergrund weg, an der Decke nach unten)
        public float travel;        // gelaufener Weg in cm (für Schlängeln und Beine)
        public float lateral;       // zufälliges seitliches Abweichen (cm)
        public float gaitPhase;     // Dreifuß-Gang: 0..1
        public float antennaPhase;  // Fühler-Schwingen
        public float3 contact;      // Kopf der nächsten Nestgenossin (für Fühler-Kontakt)
        public float contactDist;   // Abstand dazu (cm), groß = niemand
        public float clearance;     // Platz um die Brust (cm) – für enge Gänge
        public float scale;         // Körpergröße (1 = Arbeiterin)
        public float speed;         // geglättetes Tempo der Brust (cm/s)
        public float3 heading;      // Laufrichtung der Brust
        public float3 axisPrev;     // Körperachse im letzten Frame (Drehen auf der Stelle treibt die Beine)
        public float3 logPrev;      // logische Lage im letzten Frame
        public float vLog;          // Tempo der logischen Lage (cm/s)
        public float neck;          // Halswinkel (rad)
        public float stopT;         // so lange steht sie schon (s)
        public float meetT;         // > 0: Fühler-Kontakt mit der Ameise bei contact
        public float contactFacing; // Skalarprodukt der Laufrichtungen mit der nächsten Nestgenossin (−1 = entgegen)
        public float4 antennaNoise; // Zufall der Fühler: Gier links/rechts, Nick links/rechts
        public byte act;            // laufende Kontakt-Handlung (FoodRole): Füttern, Trinken, Larve, Putzen
        public byte hungry;         // 1 = hungrig: bettelt (Kopf höher, Fühler trommeln schneller)
        public float fill;          // Kropf-Füllung 0..1 (voller Kropf = dicker Hinterleib)
        public uint frame;
        public int init;            // 0 = noch nicht aufgestellt
    }

    /// <summary>Körpermaße einer Arbeiterin (cm), werden mit AntBody.scale multipliziert.</summary>
    public static class AntShape
    {
        public const float Length = 0.43f;      // Gesamtlänge
        public const float HeadToThorax = 0.115f;
        public const float ThoraxToGaster = 0.17f;
        public const float Ride = 0.05f;        // Abstand der Körpermitte zum Untergrund
        public const float Radius = 0.035f;     // für Kollision mit dem Boden
        public const float Spacing = 0.09f;     // so dicht kommen sich zwei Körperachsen höchstens
        public const float LegReach = 0.16f;    // seitliche Reichweite eines Fußes
    }

    /// <summary>Abstandsfeld aus den Bodenzellen: Abstand zum nächsten festen Material (Erde, lose Körner, Glas).</summary>
    public struct SoilField
    {
        public GridInfo grid;
        [ReadOnly] public NativeArray<byte> cells;

        bool Solid(int3 q)
        {
            if (!grid.InBounds(q)) return grid.IsGlass(q);
            return cells[grid.Index(q)] != CellType.Air;
        }

        /// <summary>
        /// Abstand von p zur nächsten festen Zelle (Kasten-Abstand) im Umkreis von 2 Zellen und die Richtung weg von ihr.
        /// Kein fester Untergrund in Reichweite: dist = 2,5 Zellen, normal = (0,1,0).
        /// </summary>
        public float Distance(float3 p, out float3 normal)
        {
            float c = grid.cell;
            float3 local = (p - grid.origin) / c;
            int3 b = (int3)math.floor(local);
            float best = 2.5f;
            float3 bestN = new float3(0, 1, 0);
            float3 accum = float3.zero;
            for (int dz = -2; dz <= 2; dz++)
            for (int dy = -2; dy <= 2; dy++)
            for (int dx = -2; dx <= 2; dx++)
            {
                int3 q = b + new int3(dx, dy, dz);
                if (!Solid(q)) continue;
                float3 lo = q;
                float3 closest = math.clamp(local, lo, lo + 1f);
                float3 d = local - closest;
                float len = math.length(d);
                if (len < 2.5f)
                {
                    // Richtung: gewichtetes Mittel aller nahen Flächen (glatter als nur die nächste)
                    float w = 1f / (0.15f + len * len);
                    accum += (len > 1e-4f ? d / len : float3.zero) * w;
                }
                if (len < best)
                {
                    best = len;
                    bestN = len > 1e-4f ? d / len : bestN;
                }
            }
            if (best < 1e-4f)
            {
                // Punkt steckt in fester Zelle: nach außen zur freien Seite
                normal = math.normalizesafe(accum, new float3(0, 1, 0));
                return -0.1f * c;
            }
            normal = math.normalizesafe(accum, bestN);
            return best * c;
        }
    }

    /// <summary>
    /// Räumliches Raster für Nachbarsuche der Körper (Zählsortierung, ohne Hash-Kollisionsprobleme deterministisch).
    /// Zelle 2 mm. Schritt 1: Zählen, 2: Präfixsumme, 3: Einsortieren (alles in BodyHashJob).
    /// </summary>
    public struct BodyHash
    {
        public const float CellSize = 0.2f;
        public int mask; // Tabellengröße - 1 (2er-Potenz)

        public static int Key(float3 p, int mask)
        {
            int3 c = (int3)math.floor(p / CellSize);
            return Key(c, mask);
        }

        public static int Key(int3 c, int mask)
        {
            uint h = (uint)c.x * 73856093u ^ (uint)c.y * 19349663u ^ (uint)c.z * 83492791u;
            return (int)(h & (uint)mask);
        }
    }

    [BurstCompile]
    public struct BodyHashJob : IJob
    {
        public int mask;
        [ReadOnly] public NativeArray<AntBody> bodies;
        [ReadOnly] public NativeArray<Ant> ants;
        public NativeArray<int> start;   // mask+2 Einträge
        public NativeArray<int> items;   // n Einträge

        public void Execute()
        {
            for (int k = 0; k < start.Length; k++) start[k] = 0;
            for (int i = 0; i < bodies.Length; i++)
            {
                if (ants[i].state == AntState.Unborn || bodies[i].init == 0) continue;
                start[BodyHash.Key(bodies[i].thorax, mask) + 1]++;
            }
            for (int k = 1; k < start.Length; k++) start[k] += start[k - 1];
            // items füllen: start[k] als Schreibzeiger, danach zurückschieben
            for (int i = 0; i < bodies.Length; i++)
            {
                if (ants[i].state == AntState.Unborn || bodies[i].init == 0) continue;
                int key = BodyHash.Key(bodies[i].thorax, mask);
                items[start[key]++] = i;
            }
            for (int k = start.Length - 1; k > 0; k--) start[k] = start[k - 1];
            start[0] = 0;
        }
    }

    /// <summary>
    /// Körper je Ameise und Frame bewegen (nur Darstellung):
    /// - Die Brust verfolgt die logische Lage mit begrenzter Drehrate (Verfolgung statt Nachziehen): so entstehen
    ///   weiche Bögen statt Zickzack auf dem 1-mm-Raster. Dazu seitliches Schlängeln und zufälliges Abweichen (OU).
    /// - Der Kopf sitzt vorne an der Brust mit eigenem Halswinkel (±35°): im Stopp schwenkt nur der Kopf.
    /// - Der Hinterleib hängt am Stielchen hinterher, höchstens 25° abgeknickt.
    /// - Abstandsfeld: Körper aus dem Boden schieben und an die Oberfläche ziehen (Haften an Wand und Decke).
    /// - Nachbarinnen (Kopf, Brust, Hinterleib) schieben sich gegenseitig weg.
    /// Liest die Körper des letzten Frames (prev) und schreibt die neuen (bodies).
    /// </summary>
    [BurstCompile]
    public struct BodyStepJob : IJobParallelFor
    {
        const float NeckLimit = 0.6f;     // rad, ±35°
        const float PetioleLimit = 0.45f; // rad, ±25°

        public MotionParams m;
        public float dt;          // simulierte Sekunden seit dem letzten Frame
        public float time;        // simulierte Zeit (für Schwingungen)
        public int mask;
        public SoilField field;
        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<AntGait> gait;
        [ReadOnly] public NativeArray<AntBody> prev;
        [ReadOnly] public NativeArray<int> hashStart;
        [ReadOnly] public NativeArray<int> hashItems;
        [ReadOnly] public NativeArray<AntFood> food;     // Ernährung (leer = aus)
        [ReadOnly] public NativeArray<Brood> brood;
        [ReadOnly] public NativeArray<float4> sources;   // Futterstellen (Zelle, Rest)
        public float cropCapacity;
        public float begThreshold;
        public NativeArray<AntBody> bodies;

        public void Execute(int i)
        {
            Ant a = ants[i];
            AntBody b = prev[i];
            if (a.state == AntState.Unborn)
            {
                b.init = 0;
                bodies[i] = b;
                return;
            }
            AntGait g = gait[i];
            var grid = field.grid;
            float s = a.size > 0f ? a.size : 1f;
            b.scale = s;
            b.frame++;
            float ride = AntShape.Ride * s;
            float dHT = AntShape.HeadToThorax * s, dTG = AntShape.ThoraxToGaster * s;

            // Logische Lage: zwischen prev und cell (die Brust soll dort sein)
            float t = math.saturate(a.progress);
            float3 logical = math.lerp(grid.Center(a.prev), grid.Center(a.cell), t);
            float3 moveDir = (float3)(a.cell - a.prev);
            if (math.lengthsq(moveDir) < 1e-4f) moveDir = a.heading;
            moveDir = math.normalizesafe(moveDir, new float3(0, 0, 1));

            // Neu aufstellen: beim ersten Mal und wenn der Körper weit weg ist (Zeitraffer, Sprung)
            if (b.init == 0 || math.distance(b.thorax, logical) > 0.6f * s + 0.3f)
            {
                field.Distance(logical, out float3 n0);
                b.up = n0;
                float3 fwd0 = math.normalizesafe(moveDir - n0 * math.dot(moveDir, n0), math.cross(n0, new float3(1, 0, 0)));
                b.thorax = logical;
                b.heading = fwd0;
                b.head = b.thorax + fwd0 * dHT;
                b.gaster = b.thorax - fwd0 * dTG;
                b.logPrev = logical;
                b.antennaPhase = Hash01(i) * 6.28f;
                b.travel = Hash01(i * 7 + 3) * 10f;
                b.contactDist = 1f;
                b.init = 1;
            }

            float3 up = b.up;
            bool walking = g.mode == GaitMode.Walk && g.speed > 0.01f;
            bool carry = a.state == AntState.Carry || a.state == AntState.BroodCarry;

            // Tempo der logischen Lage (geglättet): so schnell soll der Körper laufen
            float vLog = math.distance(logical, b.logPrev) / math.max(dt, 1e-4f);
            b.logPrev = logical;
            b.vLog = math.lerp(b.vLog, vLog, 1f - math.exp(-6f * dt));

            float3 heading = math.normalizesafe(b.heading - up * math.dot(b.heading, up), math.normalizesafe(b.head - b.thorax, moveDir));
            float3 side = math.normalizesafe(math.cross(up, heading), new float3(1, 0, 0));
            float3 oldThorax = b.thorax;

            // ---- Seitliches Abweichen (OU, echter Zufall je Frame) und Schlängeln ----------------------
            float room = math.saturate((b.clearance - 0.06f) / 0.15f);
            if (walking)
            {
                float k = 1.2f; // Zeitkonstante ~0,8 s
                b.lateral += -k * b.lateral * dt + m.wander * room * math.sqrt(2f * k * dt) * Gauss(i, b.frame);
            }
            float amp = m.meander * (0.25f + 0.75f * room) * (carry ? 0.5f : 1f);
            float wave = math.sin(b.travel / m.meanderWave * 6.2832f + Hash01(i) * 6.28f);
            float3 aim = logical + side * (amp * wave + b.lateral);

            // ---- Brust verfolgt das Ziel mit begrenzter Drehrate ---------------------------------------
            // ---- Kontakt-Handlung: Ziel ist der Kopf der Partnerin, die Larve oder der Honigtropfen --------
            b.act = FoodRole.None;
            float3 target = float3.zero;
            if (food.Length > i)
            {
                AntFood fd = food[i];
                b.fill = math.saturate(fd.crop / (math.max(0.01f, cropCapacity) * s * s * s));
                b.act = fd.role;
                b.hungry = (byte)(fd.reserve < begThreshold && a.state != AntState.Queen ? 1 : 0);
                int pj = fd.partner;
                switch (fd.role)
                {
                    case FoodRole.Donor:
                    case FoodRole.Receiver:
                        if (pj >= 0 && pj < prev.Length && prev[pj].init != 0) target = prev[pj].head; else b.act = FoodRole.None;
                        break;
                    case FoodRole.Groomer:
                        // putzt die Nachbarin langsam von vorne nach hinten ab
                        if (pj >= 0 && pj < prev.Length && prev[pj].init != 0)
                            target = math.lerp(prev[pj].head, prev[pj].gaster, 0.5f + 0.5f * math.sin(time * 0.5f + Hash01(i) * 6f));
                        else b.act = FoodRole.None;
                        break;
                    case FoodRole.FeedLarva:
                        if (pj >= 0 && pj < brood.Length) target = grid.Center(brood[pj].cell) - new float3(0, 0.3f * grid.cell, 0); else b.act = FoodRole.None;
                        break;
                    case FoodRole.Drink:
                        if (sources.Length > 0)
                        {
                            // jede am eigenen Platz am Rand des Tropfens (nicht alle in der Mitte)
                            float rr = math.pow(3f * math.max(0f, sources[0].w) / (2f * math.PI), 1f / 3f) * 0.1f * 0.9f;
                            float ang = Hash01(i * 17 + 3) * 6.2832f;
                            target = grid.Center((int3)sources[0].xyz) - new float3(0, 0.4f * grid.cell, 0) + new float3(math.cos(ang), 0f, math.sin(ang)) * rr;
                        }
                        else b.act = FoodRole.None;
                        break;
                }
            }
            bool social = b.act != FoodRole.None && b.act != FoodRole.Groomed;
            if (social)
            {
                // zum Ziel drehen und langsam heranrücken, bis der Kopf es berührt (höchstens 3,5 mm vom Platz weg)
                float3 to = target - b.thorax;
                to -= up * math.dot(to, up);
                float d = math.length(to);
                if (d > 1e-4f)
                {
                    float3 dir = to / d;
                    heading = RotateToward(heading, dir, 2.5f * dt);
                    float reach = dHT + (b.act == FoodRole.Groomer ? 0.05f : b.act == FoodRole.Donor || b.act == FoodRole.Receiver ? 0.08f : 0.06f) * s;
                    float3 np = b.thorax + dir * math.clamp(d - reach, -0.3f * dt, 0.3f * dt);
                    if (math.distance(np, logical) < 0.35f * s) b.thorax = np;
                }
                b.contact = target;
            }

            float3 toAim = aim - b.thorax;
            toAim -= up * math.dot(toAim, up) * 0.7f; // vorwiegend in der Lauffläche
            float dist = math.length(toAim);
            if (!social && (walking || dist > 0.12f * s))
            {
                float3 want = dist > 1e-5f ? toAim / dist : heading;
                // Drehrate: normal ~5 rad/s, schneller wenn der Körper weit hinter dem Ziel ist
                float omega = 3f + 25f * math.saturate((dist - 0.08f * s) / (0.25f * s));
                heading = RotateToward(heading, want, omega * dt);
                // Tempo: wie die logische Lage, plus Aufholen, wenn der Abstand wächst
                float lag = 0.04f * s;
                float v = b.vLog * math.clamp(1f + (dist - lag) / (2f * lag), 0f, 3f) + math.max(0f, dist - 3f * lag) * 4f;
                v = math.min(v, dist / math.max(dt, 1e-4f));
                // nicht seitwärts schieben: Bewegung entlang der Körperachse, Rest nur langsam
                float along = math.max(0f, math.dot(want, heading));
                b.thorax += heading * v * dt * along + want * v * dt * (1f - along) * 0.3f;
            }
            b.heading = heading;

            // ---- Hals: Kopf schwenkt im Stopp und bei Begegnungen, nicht der ganze Körper -------------------
            float neckTarget = 0f;
            b.stopT = walking ? 0f : b.stopT + dt;
            bool resting = a.state == AntState.Rest || a.state == AntState.Queen;
            if (g.mode == GaitMode.Stop && (!resting || b.stopT < 1f)) neckTarget = 0.5f * math.sin(time * 1.7f + Hash01(i * 13) * 6.28f);
            else if (!walking && resting)
            {
                // Ruhende sitzen fast reglos, selten ein kurzes Zucken des Kopfes
                float tw = math.frac(time / (5f + 10f * Hash01(i * 3)) + Hash01(i));
                neckTarget = tw < 0.04f ? 0.25f * (Hash01(i + (int)time) - 0.5f) : 0.03f * Smooth(i, time * 0.3f);
            }
            else if (social)
            {
                float3 toC = target - b.thorax;
                neckTarget = math.atan2(math.dot(toC, side), math.dot(toC, heading));
            }
            else if ((g.mode == GaitMode.Meet || b.meetT > 0f) && b.contactDist < 0.5f)
            {
                float3 toC = b.contact - b.thorax;
                neckTarget = math.atan2(math.dot(toC, side), math.dot(toC, heading));
            }
            else if (walking) neckTarget = 0.12f * Smooth(i, time * 1.3f);
            neckTarget = math.clamp(neckTarget, -NeckLimit, NeckLimit);
            b.neck = math.lerp(b.neck, neckTarget, 1f - math.exp(-5f * dt));
            float pitch = g.mode == GaitMode.Groom ? -0.35f : carry ? 0.2f : 0.05f;
            if (b.act == FoodRole.Drink || b.act == FoodRole.FeedLarva) pitch = -0.4f;      // Kopf zum Tropfen / zur Larve gesenkt
            else if (b.act == FoodRole.Receiver) pitch = 0.12f;                            // Bettlerin hebt den Kopf leicht
            else if (b.act == FoodRole.Groomer) pitch = -0.15f;
            else if (b.act == FoodRole.Groomed) pitch = -0.2f;                             // wird geputzt: Kopf gesenkt, hält still
            else if (b.hungry != 0 && !walking) pitch += 0.12f;                           // Hungrige heben den Kopf (Betteln) // Kopf beim Putzen gesenkt, mit Last angehoben
            float3 headDir = math.normalizesafe(heading * math.cos(b.neck) + side * math.sin(b.neck), heading);
            headDir = math.normalizesafe(headDir * math.cos(pitch) + up * math.sin(pitch), headDir);
            b.head = b.thorax + headDir * dHT;

            // ---- Hinterleib: am Stielchen, höchstens 25° abgeknickt ------------------------------------------
            float3 dirG = math.normalizesafe(b.thorax - b.gaster, heading);
            float cosA = math.dot(dirG, heading);
            if (cosA < math.cos(PetioleLimit))
            {
                float3 perp = math.normalizesafe(dirG - heading * cosA, side);
                dirG = heading * math.cos(PetioleLimit) + perp * math.sin(PetioleLimit);
            }
            b.gaster = b.thorax - dirG * dTG;

            // ---- Boden: rausschieben und an die Oberfläche ziehen (Haften) -----------------------------------
            b.thorax = Surface(b.thorax, ride, out float3 nT, out float distT);
            b.head = Surface(b.head, ride * 1.3f, out float3 nH, out _);    // vorne leicht angehoben (Formica ~20°)
            b.gaster = Surface(b.gaster, ride * 1.05f, out float3 nG, out _);
            b.clearance = distT;

            // ---- Nachbarinnen wegschieben (Kopf, Brust, Hinterleib gegen alle drei der anderen) ---------------
            b.contactDist = 1f;
            if (m.bodyPush > 0f)
            {
                float3 pushH = float3.zero, pushT = float3.zero, pushG = float3.zero;
                int3 c0 = (int3)math.floor(b.thorax / BodyHash.CellSize);
                for (int nb = 0; nb < 27; nb++)
                {
                    int3 off = new int3(nb % 3 - 1, (nb / 3) % 3 - 1, nb / 9 - 1);
                    int key = BodyHash.Key(c0 + off, mask);
                    for (int k = hashStart[key]; k < hashStart[key + 1]; k++)
                    {
                        int j = hashItems[k];
                        if (j == i) continue;
                        // Partnerin beim Füttern oder Putzen (in beide Richtungen): Köpfe dürfen sich berühren
                        bool partner = food.Length > j && b.act != FoodRole.None && b.act != FoodRole.FeedLarva && b.act != FoodRole.Drink
                                       && (food[i].partner == j || food[j].partner == i);
                        AntBody o = prev[j];
                        // nur in ihrer echten Rasterzelle zählen (sonst bei Hash-Kollision doppelt)
                        if (math.any((int3)math.floor(o.thorax / BodyHash.CellSize) != c0 + off)) continue;
                        if (math.distancesq(o.thorax, b.thorax) > 0.36f) continue; // weiter als 6 mm: egal
                        float so = o.scale > 0f ? o.scale : 1f;
                        if (!partner) Push(b.head, 0.04f * s, o, so, ref pushH);
                        Push(b.thorax, 0.035f * s, o, so, ref pushT);
                        Push(b.gaster, 0.055f * s, o, so, ref pushG);
                        float dh = math.distance(b.head, o.head);
                        if (dh < b.contactDist) { b.contactDist = dh; b.contact = o.head; b.contactFacing = math.dot(b.heading, o.heading); }
                    }
                }
                float f = m.bodyPush * 0.5f;
                b.head += NoInto(pushH, nH) * f;
                b.thorax += NoInto(pushT, nT) * f;
                b.gaster += NoInto(pushG, nG) * f;
            }

            // ---- Fühler-Kontakt: kommen sich zwei Köpfe entgegen, betrillern sich beide kurz (beide sehen sich) ----
            b.meetT -= dt;
            if (b.meetT < -2f && b.contactDist < 0.15f * s && b.contactFacing < -0.3f && Hash01(i * 977 + (int)(time * 2f)) < 0.5f)
                b.meetT = 0.5f + Hash01(i * 31 + (int)time) * 1f;
            if (social) { b.contact = target; b.contactDist = math.distance(b.head, target); b.meetT = 0f; }

            // ---- Oben: Boden unter dem Körper, aber träge und mit leichtem Zug zur Schwerkraft ---------------
            float3 upT = math.normalizesafe(nT * 2f + nG + nH * 0.5f + b.up * 2f + new float3(0, 0.7f, 0), up);
            b.up = math.normalizesafe(math.lerp(b.up, upT, 1f - math.exp(-8f * dt)), upT);

            // ---- Weg und Gang-Phase (aus der Bewegung der Brust) ---------------------------------------------
            float3 dT = b.thorax - oldThorax;
            float moved = math.dot(dT, heading);
            float3 axisNow = math.normalizesafe(b.thorax - b.gaster, heading); // ohne Hals: Kopfschwenken treibt die Beine nicht
            float yaw = math.acos(math.clamp(math.dot(axisNow, b.axisPrev), -1f, 1f));
            if (math.isnan(yaw) || yaw < 0.3f * dt) yaw = 0f; // Zittern unter 0,3 rad/s treibt keine Schritte
            b.axisPrev = axisNow;
            b.speed = math.lerp(b.speed, math.abs(moved) / math.max(dt, 1e-4f), 1f - math.exp(-8f * dt));
            float stride = MotionParams.Stride(m, b.speed, s);
            float stepDist = math.abs(moved) + yaw * AntShape.LegReach * s;
            b.travel += math.abs(moved);
            b.gaitPhase = math.frac(b.gaitPhase + stepDist / stride);

            // Fühler-Zufall: je Fühler Gier- und Nick-Abweichung als OU-Prozess (Zeitkonstante ~0,15 s)
            float ka = 7f;
            float sa = math.sqrt(2f * ka * dt);
            b.antennaNoise += -ka * b.antennaNoise * dt + sa * new float4(Gauss(i * 4, b.frame), Gauss(i * 4 + 1, b.frame), Gauss(i * 4 + 2, b.frame), Gauss(i * 4 + 3, b.frame));
            float hz = walking ? m.antennaHz : g.mode == GaitMode.Groom ? 1.5f : m.antennaSearchHz;
            b.antennaPhase = math.frac(b.antennaPhase + hz * dt);

            bodies[i] = b;
        }

        static void Push(float3 p, float r, in AntBody o, float so, ref float3 push)
        {
            Add(p, r, o.head, 0.04f * so, ref push);
            Add(p, r, o.thorax, 0.035f * so, ref push);
            Add(p, r, o.gaster, 0.055f * so, ref push);
        }

        static void Add(float3 p, float r, float3 q, float rq, ref float3 push)
        {
            float3 d = p - q;
            float len = math.length(d);
            float minD = r + rq;
            if (len < minD && len > 1e-5f) push += d / len * (minD - len);
        }

        static float3 NoInto(float3 push, float3 n)
        {
            float into = math.dot(push, n);
            return into < 0f ? push - n * into : push;
        }

        static float3 RotateToward(float3 from, float3 to, float maxAngle)
        {
            float c = math.clamp(math.dot(from, to), -1f, 1f);
            float ang = math.acos(c);
            if (ang <= maxAngle || ang < 1e-4f) return to;
            float3 perp = math.normalizesafe(to - from * c, math.cross(from, new float3(0, 1, 0)));
            return math.normalizesafe(from * math.cos(maxAngle) + perp * math.sin(maxAngle), to);
        }

        float3 Surface(float3 p, float ride, out float3 n, out float dist)
        {
            dist = field.Distance(p, out n);
            float cell = field.grid.cell;
            if (dist < ride)
                p += n * (ride - dist);                 // aus dem Boden
            else if (dist < 2.4f * cell)
                p -= n * math.min(dist - ride, 0.5f * cell); // an die Oberfläche (Ameisen haften)
            return p;
        }

        static float Hash01(int i)
        {
            uint h = (uint)i * 2654435761u;
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            return (h & 0xFFFFFF) / 16777216f;
        }

        /// <summary>Zufallszahl ungefähr normalverteilt (Mittel 0, Streuung 1) je Ameise und Frame.</summary>
        static float Gauss(int i, uint frame)
        {
            uint h = math.hash(new uint2((uint)i, frame));
            float u1 = (h & 0xFFFF) / 65536f, u2 = (h >> 16) / 65536f;
            return (u1 + u2 - 1f) * 2.449f; // Summe zweier Gleichverteilungen, Streuung 1
        }

        /// <summary>Glattes Rauschen -1..1 über die Zeit (für sehr langsame Bewegungen).</summary>
        static float Smooth(int i, float t)
        {
            float p = Hash01(i * 31 + 5) * 100f;
            return 0.6f * math.sin(t * 2.31f + p) + 0.4f * math.sin(t * 5.17f + p * 1.7f);
        }
    }

    /// <summary>
    /// Verwaltet Gang (Sim-Tick) und Körper (Frame) aller Ameisen. Braucht nichts aus UnityEngine.
    /// </summary>
    public sealed class AntMotion : IDisposable
    {
        public MotionSettings Settings { get; private set; }
        public NativeArray<AntGait> Gait;
        /// <summary>Tempo-Faktor je Ameise für AntDecideJob (0 = steht, 1 = normal).</summary>
        public NativeArray<float> Speed;
        public NativeArray<AntBody> Bodies;
        NativeArray<AntBody> bodiesPrev;
        NativeArray<int> hashStart, hashItems;
        int hashMask;
        MotionParams mp;
        float bodyTime;
        uint seed;
        /// <summary>Ernährung, Futter-Teilen und gegenseitiges Putzen (deterministisch im Tick).</summary>
        public Nutrition Food { get; } = new Nutrition();

        public void Init(MotionSettings s, int antCount, uint seed)
        {
            Dispose();
            Settings = s ?? new MotionSettings();
            mp = MotionParams.From(Settings);
            this.seed = seed;
            Gait = new NativeArray<AntGait>(antCount, Allocator.Persistent);
            Speed = new NativeArray<float>(antCount, Allocator.Persistent);
            for (int i = 0; i < antCount; i++)
            {
                var rng = new Unity.Mathematics.Random(((uint)(i * 104729 + 7) ^ (seed * 0x9E3779B9u)) | 1u);
                Gait[i] = new AntGait { mode = GaitMode.Walk, timer = rng.NextFloat(0f, Settings.walkBout), ramp = 1f, speed = 1f, mean = 1f, rng = rng };
                Speed[i] = 1f;
            }
        }

        /// <summary>Gang eines Ticks einplanen (vor den Ameisen-Jobs).</summary>
        public JobHandle ScheduleTick(float dt, AntSystem colony, SoilSystem soil, JobHandle h)
        {
            if (!Food.Food.IsCreated)
                Food.Init(Settings.food, colony.Ants.Length, colony.BroodItems.Length, colony.CrowdGrid, seed);
            h = Food.ScheduleTick(dt, Gait, colony, soil, h);
            return new GaitTickJob
            {
                m = mp, dt = dt, grid = soil.Grid, crowdGrid = colony.CrowdGrid, ants = colony.Ants, crowd = colony.Crowd,
                heightMap = soil.HeightMap, initialHeight = soil.InitialHeight, trailPher = colony.TrailPher, food = Food.Food,
                starveSlow = Food.Settings != null && Food.Settings.enabled ? math.saturate(Food.Settings.starveSlow) : 0f, gait = Gait, speed = Speed,
            }.Schedule(Gait.Length, 64, h);
        }

        /// <summary>
        /// Körper um dt simulierte Sekunden weiterbewegen (fürs Zeichnen, einmal je Frame). Erst nach den Sim-Jobs aufrufen.
        /// </summary>
        public JobHandle ScheduleBodies(float dt, AntSystem colony, SoilSystem soil, JobHandle h = default)
        {
            int n = Gait.Length;
            if (!Food.Food.IsCreated)
                Food.Init(Settings.food, colony.Ants.Length, colony.BroodItems.Length, colony.CrowdGrid, seed);
            if (!Bodies.IsCreated)
            {
                Bodies = new NativeArray<AntBody>(n, Allocator.Persistent);
                bodiesPrev = new NativeArray<AntBody>(n, Allocator.Persistent);
                int size = 1;
                while (size < n * 2) size <<= 1;
                hashMask = size - 1;
                hashStart = new NativeArray<int>(size + 2, Allocator.Persistent);
                hashItems = new NativeArray<int>(n, Allocator.Persistent);
            }
            dt = math.clamp(dt, 0f, 0.1f);
            bodyTime += dt;
            LastDt = dt;
            // Körper des letzten Frames sichern (Jacobi-Schritt: alle lesen den alten Stand)
            (bodiesPrev, Bodies) = (Bodies, bodiesPrev);
            h = new BodyHashJob { mask = hashMask, bodies = bodiesPrev, ants = colony.Ants, start = hashStart, items = hashItems }.Schedule(h);
            h = new BodyStepJob
            {
                m = mp, dt = dt, time = bodyTime, mask = hashMask,
                field = new SoilField { grid = soil.Grid, cells = soil.Cells },
                ants = colony.Ants, gait = Gait, prev = bodiesPrev, hashStart = hashStart, hashItems = hashItems,
                food = Food.Food, brood = colony.BroodItems, sources = Food.Sources, cropCapacity = Food.Settings != null ? Food.Settings.cropCapacity : 0.6f,
                begThreshold = Food.Settings != null && Food.Settings.enabled ? Food.Settings.begThreshold : -1f,
                bodies = Bodies,
            }.Schedule(n, 32, h);
            return h;
        }

        public float BodyTime => bodyTime;
        /// <summary>Schrittweite des letzten Körper-Frames (s).</summary>
        public float LastDt { get; private set; }

        public void Dispose()
        {
            if (Gait.IsCreated) Gait.Dispose();
            if (Speed.IsCreated) Speed.Dispose();
            if (Bodies.IsCreated) Bodies.Dispose();
            if (bodiesPrev.IsCreated) bodiesPrev.Dispose();
            if (hashStart.IsCreated) hashStart.Dispose();
            if (hashItems.IsCreated) hashItems.Dispose();
            Food.Dispose();
            bodyTime = 0f;
        }
    }
}
