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
    }

    /// <summary>Gang-Zustand einer Ameise (im Simulations-Tick).</summary>
    public struct AntGait
    {
        public byte mode;
        public float timer;     // Restdauer des Zustands in s
        public float jitter;    // langsam schwankendes Tempo (Ornstein-Uhlenbeck)
        public float ramp;      // 0..1 Anlaufen nach einem Stopp
        public float speed;     // Ergebnis: Tempo-Faktor für AntDecideJob (0 = steht)
        public float mean;      // gleitender Mittelwert des Tempos ohne Ausgleich (für keepThroughput)
        public int groomSide;   // welcher Fühler geputzt wird (-1 / +1)
        public Unity.Mathematics.Random rng;
    }

    /// <summary>Werte für die Jobs (aus MotionSettings).</summary>
    public struct MotionParams
    {
        public byte enabled, keepThroughput;
        public float walkBout, stopTime, groomShare, groomTime, meetRate, meetTime, carryFocus, restSlow;
        public float speedJitter, rampTime, surfaceSpeed;
        public float meander, meanderWave, wander, follow, strideBodyLengths, antennaHz, antennaSearchHz, bodyPush;

        public static MotionParams From(MotionSettings s) => new MotionParams
        {
            enabled = (byte)(s.enabled ? 1 : 0), keepThroughput = (byte)(s.keepThroughput ? 1 : 0),
            walkBout = math.max(0.05f, s.walkBout), stopTime = math.max(0f, s.stopTime),
            groomShare = math.saturate(s.groomShare), groomTime = math.max(0f, s.groomTime),
            meetRate = math.max(0f, s.meetRate), meetTime = math.max(0f, s.meetTime),
            carryFocus = math.max(0.1f, s.carryFocus), restSlow = math.max(1f, s.restSlow),
            speedJitter = math.max(0f, s.speedJitter), rampTime = math.max(0.01f, s.rampTime),
            surfaceSpeed = math.max(0.1f, s.surfaceSpeed),
            meander = s.meander, meanderWave = math.max(0.05f, s.meanderWave), wander = s.wander,
            follow = math.max(0.5f, s.follow), strideBodyLengths = math.max(0.1f, s.strideBodyLengths),
            antennaHz = s.antennaHz, antennaSearchHz = s.antennaSearchHz, bodyPush = s.bodyPush,
        };

        /// <summary>
        /// Schrittlänge (cm) je Tempo: wächst mit v^0,45 (L. niger, Zollikofer 1994), ca. 0,8 Körperlängen bei 30 mm/s.
        /// strideBodyLengths ist die Länge bei 30 mm/s.
        /// </summary>
        public static float Stride(in MotionParams m, float speed, float scale)
        {
            float bl = AntShape.Length * scale;
            float f = math.pow(math.max(speed, 0.05f) / 3f, 0.45f);
            return math.clamp(m.strideBodyLengths * f, 0.25f, 1.1f) * bl;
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
        // Zustände aus dem Verhaltens-Thread (kommen dort neu dazu); hier als Zahl, damit es vorher schon baut.
        const byte StateForage = 5, StateBroodCarry = 6;

        public MotionParams m;
        public float dt;
        public GridInfo grid;
        public CrowdGrid crowdGrid;
        [ReadOnly] public NativeArray<Ant> ants;
        [ReadOnly] public NativeArray<int> crowd;
        [ReadOnly] public NativeArray<int> heightMap;
        [ReadOnly] public NativeArray<int> initialHeight;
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

            bool carry = a.state == AntState.Carry || a.state == StateBroodCarry;
            bool rest = a.state == AntState.Rest;
            bool outside = AntUtil.AtSurface(grid, heightMap, initialHeight, a.cell);
            bool searching = !carry && !rest && (outside || a.state == StateForage);

            // Wie lang laufen, wie lang Pause? Trägerinnen laufen zielstrebig, Ruhende trödeln,
            // Suchende draußen halten oft kurz zum Tasten an.
            float bout = m.walkBout, pause = m.stopTime;
            if (carry) bout *= m.carryFocus;
            if (rest) { bout /= m.restSlow; pause *= m.restSlow; }
            if (searching) { bout = math.min(bout, 1.7f); pause = math.min(pause, 0.4f); }

            g.timer -= dt;
            if (g.timer <= 0f)
            {
                if (g.mode == GaitMode.Walk)
                {
                    if (!carry && g.rng.NextFloat() < m.groomShare)
                    {
                        g.mode = GaitMode.Groom;
                        g.timer = LogNormal(ref g.rng, m.groomTime, 0.6f);
                        g.groomSide = g.rng.NextBool() ? 1 : -1;
                    }
                    else
                    {
                        g.mode = GaitMode.Stop;
                        g.timer = LogNormal(ref g.rng, pause, 0.8f);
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

            float v = 0f;
            if (g.mode == GaitMode.Walk)
            {
                g.ramp = math.min(1f, g.ramp + dt / m.rampTime);
                v = (1f + g.jitter) * (0.3f + 0.7f * g.ramp);
            }
            // Durchsatz halten: gleitender Mittelwert des Tempos (ca. 2 min). Wer gerade viel steht, läuft danach
            // etwas schneller, sodass im Mittel gleich viele Schritte entstehen wie ohne Pausen.
            float k = math.min(1f, dt / 120f);
            g.mean = g.mean <= 0f ? 1f : math.lerp(g.mean, v, k);
            float boost = m.keepThroughput != 0 && !rest ? 1f / math.clamp(g.mean, 0.35f, 1f) : 1f;
            if (outside && !rest) boost *= m.surfaceSpeed; // draußen viel schneller als im engen Gang
            v *= boost;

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
        public float3 lead;         // Punkt, dem der Kopf folgt
        public float travel;        // gelaufener Weg in cm (für Schlängeln und Beine)
        public float lateral;       // zufälliges seitliches Abweichen (cm)
        public float gaitPhase;     // Dreifuß-Gang: 0..1
        public float scan;          // Kopf-/Fühler-Schwenk im Stopp (rad)
        public float antennaPhase;  // Fühler-Schwingen
        public float3 contact;      // Kopf der nächsten Nestgenossin (für Fühler-Kontakt)
        public float contactDist;   // Abstand dazu (cm), groß = niemand
        public float clearance;     // Platz um die Brust (cm) – für enge Gänge
        public float scale;         // Körpergröße (1 = Arbeiterin)
        public float speed;         // geglättetes Tempo der Brust (cm/s)
        public float yawPrev;       // für Treten auf der Stelle beim Drehen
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
    /// Körper je Ameise und Frame bewegen: Kopf folgt dem Weg (mit Schlängeln, Abweichen, Schwenken), Brust und
    /// Hinterleib hängen in festem Abstand dahinter, alles wird aus dem Boden geschoben und an die Oberfläche gezogen,
    /// Nachbarinnen schieben sich weg. Liest die Körper des letzten Frames (prev) und schreibt die neuen (bodies).
    /// </summary>
    [BurstCompile]
    public struct BodyStepJob : IJobParallelFor
    {
        const byte StateBroodCarry = 6;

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
            float ride = AntShape.Ride * s;
            float dHT = AntShape.HeadToThorax * s, dTG = AntShape.ThoraxToGaster * s;

            // Logische Lage (wie bisher gezeichnet): zwischen prev und cell
            float t = math.saturate(a.progress);
            float3 logical = math.lerp(grid.Center(a.prev), grid.Center(a.cell), t);
            float3 moveDir = (float3)(a.cell - a.prev);
            if (math.lengthsq(moveDir) < 1e-4f) moveDir = a.heading;
            moveDir = math.normalizesafe(moveDir, new float3(0, 0, 1));

            if (b.init == 0)
            {
                field.Distance(logical, out float3 n0);
                b.up = n0;
                float3 fwd0 = math.normalizesafe(moveDir - n0 * math.dot(moveDir, n0), math.cross(n0, new float3(1, 0, 0)));
                b.head = logical + fwd0 * dHT * 0.6f;
                b.thorax = b.head - fwd0 * dHT;
                b.gaster = b.thorax - fwd0 * dTG;
                b.lead = b.head;
                b.antennaPhase = Hash01(i) * 6.28f;
                b.travel = Hash01(i * 7 + 3) * 10f;
                b.contactDist = 1f;
                b.init = 1;
            }

            float3 up = b.up;
            float3 bodyFwd = math.normalizesafe(b.head - b.thorax, moveDir);
            float3 side = math.normalizesafe(math.cross(up, bodyFwd), new float3(1, 0, 0));

            // ---- Ziel des Kopfes -------------------------------------------------------------
            // Vorne an der logischen Lage (der Kopf ist ca. eine halbe Körperlänge vor der Körpermitte)
            float3 target = logical + bodyFwd * dHT * 0.6f;
            bool walking = g.mode == GaitMode.Walk && g.speed > 0.01f;
            bool carry = a.state == AntState.Carry || a.state == StateBroodCarry;
            // Schlängeln: seitliche Welle über den Laufweg, im engen Gang schwächer
            float room = math.saturate((b.clearance - 0.06f) / 0.15f);
            float amp = m.meander * (0.25f + 0.75f * room) * (carry ? 0.5f : 1f);
            float wave = math.sin(b.travel / m.meanderWave * 6.2832f + Hash01(i) * 6.28f);
            // zufälliges Abweichen (OU), nur beim Laufen
            if (walking)
            {
                float k = 1.5f;
                b.lateral += -k * b.lateral * dt + m.wander * room * math.sqrt(2f * k * dt) * Noise(i, time);
            }
            target += side * (amp * wave + b.lateral);

            // Stopp / Tasten: Kopf schwenkt langsam hin und her (Suchen mit den Fühlern)
            float scanTarget = 0f;
            if (g.mode == GaitMode.Stop) scanTarget = 0.45f * math.sin(time * 1.7f + Hash01(i * 13) * 6.28f);
            else if (g.mode == GaitMode.Meet && b.contactDist < 0.5f)
            {
                float3 toC = b.contact - b.thorax;
                scanTarget = math.clamp(math.atan2(math.dot(toC, side), math.dot(toC, bodyFwd)), -0.6f, 0.6f);
            }
            b.scan = math.lerp(b.scan, scanTarget, 1f - math.exp(-4f * dt));
            if (!walking)
            {
                // im Stand bleibt der Kopf am Körper und dreht sich nur um die Brust
                float3 dirScan = math.normalizesafe(bodyFwd * math.cos(b.scan) + side * math.sin(b.scan), bodyFwd);
                target = b.thorax + dirScan * dHT;
                if (g.mode == GaitMode.Groom) target -= up * 0.25f * ride; // Kopf beim Putzen gesenkt
            }

            b.lead = target;

            // ---- Kopf bewegen ----------------------------------------------------------------
            float3 oldHead = b.head;
            float follow = walking ? m.follow : m.follow * 0.5f;
            b.head = math.lerp(b.head, target, 1f - math.exp(-follow * dt));

            // ---- Kette: Brust und Hinterleib folgen ------------------------------------------
            b.thorax = b.head + math.normalizesafe(b.thorax - b.head, -bodyFwd) * dHT;
            b.gaster = b.thorax + math.normalizesafe(b.gaster - b.thorax, -bodyFwd) * dTG;

            // ---- Boden: rausschieben und an die Oberfläche ziehen (Haften) --------------------
            float3 nH, nT, nG;
            float distT = 0f;
            b.head = Surface(b.head, ride * 1.35f, out nH, out _); // Kopf höher: Körper vorne leicht angehoben (Formica ~20°)
            b.thorax = Surface(b.thorax, ride, out nT, out distT);
            b.gaster = Surface(b.gaster, ride * 1.05f, out nG, out _);
            b.clearance = distT;

            // ---- Nachbarinnen wegschieben (Ameisen klettern dabei leicht übereinander) -----------
            b.contactDist = 1f;
            if (m.bodyPush > 0f)
            {
                float3 push = float3.zero;
                int3 c0 = (int3)math.floor(b.thorax / BodyHash.CellSize);
                for (int dz = -1; dz <= 1; dz++)
                for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    int key = BodyHash.Key(c0 + new int3(dx, dy, dz), mask);
                    for (int k = hashStart[key]; k < hashStart[key + 1]; k++)
                    {
                        int j = hashItems[k];
                        if (j == i) continue;
                        AntBody o = prev[j];
                        // Abstand Brust zu Brust und zum Kopf der anderen
                        float3 d = b.thorax - o.thorax;
                        float dist = math.length(d);
                        float minD = AntShape.Spacing * 0.5f * (s + o.scale);
                        if (dist < minD && dist > 1e-5f) push += d / dist * (minD - dist);
                        float dh = math.distance(b.head, o.head);
                        if (dh < b.contactDist) { b.contactDist = dh; b.contact = o.head; }
                    }
                }
                // Nicht in den Boden schieben: Anteil in Richtung Boden wegnehmen
                float into = math.dot(push, nT);
                if (into < 0f) push -= nT * into;
                push *= m.bodyPush * 0.5f;
                b.head += push;
                b.thorax += push;
                b.gaster += push * 0.5f;
            }

            // ---- Oben-Richtung: Mittel der Bodenrichtungen unter Brust und Hinterleib, geglättet ----
            float3 upT = math.normalizesafe(nT * 2f + nG + nH * 0.5f, up);
            b.up = math.normalizesafe(math.lerp(b.up, upT, 1f - math.exp(-10f * dt)), upT);

            // ---- Weg und Gang-Phase ----------------------------------------------------------
            float3 fwdNew = math.normalizesafe(b.head - b.thorax, bodyFwd);
            float moved = math.dot(b.head - oldHead, fwdNew);
            float yaw = math.atan2(math.dot(fwdNew, side), math.dot(fwdNew, bodyFwd)); // Drehung seit letztem Frame
            b.speed = math.lerp(b.speed, math.abs(moved) / math.max(dt, 1e-4f), 1f - math.exp(-8f * dt));
            float stride = MotionParams.Stride(m, b.speed, s);
            // Laufen vorwärts und Drehen auf der Stelle treiben die Beine an
            float stepDist = math.abs(moved) + math.abs(yaw) * AntShape.LegReach * s;
            b.travel += math.abs(moved);
            b.gaitPhase = math.frac(b.gaitPhase + stepDist / stride);

            // Fühler: Frequenz je nach Zustand
            float hz = walking ? m.antennaHz : g.mode == GaitMode.Groom ? 1.5f : m.antennaSearchHz;
            b.antennaPhase = math.frac(b.antennaPhase + hz * dt);

            bodies[i] = b;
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

        /// <summary>Glattes Rauschen -1..1 je Ameise über die Zeit (Summe aus Sinus mit krummen Frequenzen).</summary>
        static float Noise(int i, float t)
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

        public void Init(MotionSettings s, int antCount, uint seed)
        {
            Dispose();
            Settings = s ?? new MotionSettings();
            mp = MotionParams.From(Settings);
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
            return new GaitTickJob
            {
                m = mp, dt = dt, grid = soil.Grid, crowdGrid = colony.CrowdGrid, ants = colony.Ants, crowd = colony.Crowd,
                heightMap = soil.HeightMap, initialHeight = soil.InitialHeight, gait = Gait, speed = Speed,
            }.Schedule(Gait.Length, 64, h);
        }

        /// <summary>
        /// Körper um dt simulierte Sekunden weiterbewegen (fürs Zeichnen, einmal je Frame). Erst nach den Sim-Jobs aufrufen.
        /// </summary>
        public JobHandle ScheduleBodies(float dt, AntSystem colony, SoilSystem soil, JobHandle h = default)
        {
            int n = Gait.Length;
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
            bodyTime = 0f;
        }
    }
}
