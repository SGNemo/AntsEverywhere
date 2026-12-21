using System;
using Unity.Mathematics;
using UnityEngine;

namespace AntSim
{
    public static class AntState
    {
        public const byte Explore = 0; // Gräberin: sucht eine Grabstelle oder gräbt
        public const byte Carry = 1;   // trägt ein Korn nach draußen
        public const byte Unborn = 2;  // noch nicht geschlüpft (liegt noch als Brut in der Brutkammer)
        public const byte Rest = 3;    // ruht in einer Kammer (Amme: bei der Brut)
        public const byte Queen = 4;   // die Königin (bleibt in der Brutkammer)
        public const byte Forage = 5;  // Sammlerin: sucht draußen Futter, trinkt und bringt es im Kropf heim
        public const byte BroodCarry = 6; // Amme trägt ein Stück Brut in eine andere Kammer
    }

    /// <summary>Wo die Königin ihr Nest beginnt.</summary>
    public enum NestStart
    {
        Vorne = 0,    // nah an der vorderen Scheibe (0–20 mm dahinter): man sieht das Nest von vorne
        Zufaellig = 1 // irgendwo im Erdblock oder an einer beliebigen Scheibe (realistischer, vorne oft wenig zu sehen)
    }

    /// <summary>
    /// Einstellungen für das Verhalten der Ameisen (graben, tragen, ablegen, Duftstoffe, Kammern, Königin, Brut, Rollen).
    /// Einheit für Längen: Zentimeter, Zeit: Sekunden. Kann im Unity-Inspector unter "Ameisen" verändert werden.
    /// (Gehört zum Bereich Ameisenverhalten – Sandphysik steht in SoilSettings.)
    /// </summary>
    [Serializable]
    public class AntSettings
    {
        [Header("Ameisen")]
        public int antCount = 400;               // Koloniegröße (Ziel, wenn die Kolonie wächst)
        [Range(0f, 0.5f)] public float traitSpread = 0.15f; // jede Ameise ist etwas anders (Grabeifer, Tempo), ±15 %
        public bool colonyGrows = true;          // Bau in Stufen: Kolonie startet klein, neue Arbeiterinnen schlüpfen nach und nach
        public int startWorkers = 20;            // so viele Arbeiterinnen gibt es am Anfang
        public NestStart nestStart = NestStart.Vorne; // Nestlage: vorne (gut sichtbar) oder zufällig (realistischer)
        [Range(0f, 1f)] public float foundAtGlass = 0.35f; // so oft liegt die Gründungskammer direkt an einer Scheibe (sonst knapp dahinter bzw. im Erdblock)
        public float hatchSeconds = 3f;          // so oft legt die Königin ein Ei (= so oft schlüpft später eine Arbeiterin)
        public float antSpeed = 0.8f;            // cm/s, Lasius niger läuft ca. 0,5–2 cm/s

        [Header("Königin und Brut (Zeitraffer: echte Dauer ca. 8–10 Wochen)")]
        public float eggSeconds = 300f;          // Ei → Larve
        public float larvaSeconds = 360f;        // Larve → Puppe
        public float pupaSeconds = 300f;         // Puppe → Arbeiterin
        public float broodVolume = 6f;           // so viel Platz (mm³) braucht ein Stück Brut in der Kammer
        public float queenVolume = 60f;          // so viel Platz braucht die Königin (mit Hofstaat)
        public float nurseVolume = 12f;          // Ammen sitzen dicht gedrängt auf der Brut (mm³ je Amme)

        [Header("Rollen (Reizschwelle, Ulrich et al. 2021)")]
        public float nurseAge = 1200f;           // so lange (s) bleibt eine junge Arbeiterin Amme bei der Brut (junge graben selten)
        public float workRate = 0.01f;           // pro s: wie schnell eine Ruhende bei vollem Reiz zu arbeiten beginnt
        public float stopRate = 0.01f;           // pro s: wie oft eine Gräberin wieder aufhört (Recherche: ca. 0,5–1 %/s)
        public float thresholdMin = 0.15f;       // persönliche Reizschwelle zum Graben: von ...
        public float thresholdMax = 0.9f;        // ... bis (jede Ameise anders)
        public float nurseThreshold = 3f;        // Ammen graben nur, wenn ihre eigene Kammer zu eng wird
        public float callowAge = 120f;           // so lange ist eine frisch geschlüpfte Arbeiterin noch hell und weich (Jungtier)
        public float foragerAge = 3600f;         // ab diesem Alter (s) gehen Arbeiterinnen auch nach draußen (Außendienst, die Ältesten)
        public float forageRate = 0.01f;         // pro s: wie oft eine ruhende Außendienst-Ameise hinausgeht (ca. alle 3 min)
        public float forageTime = 180f;          // so lange sucht sie draußen ohne Fund, dann kommt sie zurück
        public float workerLifespan = 21600f;    // so lange (s) lebt eine Arbeiterin im Zeitraffer (echt ca. 1 Jahr), danach rückt Brut nach
        [Range(0f, 0.9f)] public float lifeSpread = 0.8f; // ± so viel (Anteil) Lebensdauer je Ameise

        [Header("Futtersuche (Lasius niger: Massenrekrutierung über eine Duftspur)")]
        public float hungerForage = 4f;          // hungrige Kolonie: so viel mehr Außendienst-Ameisen gehen suchen (× Hunger 0..1)
        public float recruitRate = 0.004f;       // pro s und heimgekehrter Sammlerin: Chance, dass eine Ruhende mit hinausgeht (Rekrutierung)
        public float recruitTime = 90f;          // so lange (s) wirkt eine heimgekehrte Sammlerin im Nest anregend
        public float fidelityRate = 0.01f;       // pro s: Sammlerin, die eine Futterstelle kennt, geht mit leerem Kropf wieder hin (Ortstreue)
        public float memoryFollow = 2.5f;        // wie zielstrebig sie zur gemerkten Futterstelle läuft (Grüter 2011: Gedächtnis schlägt Duftspur)
        public float foodSmell = 18f;            // aus so vielen mm riecht eine Ameise das Futter
        public float foodTrailDeposit = 1f;      // Duftspur je Schritt auf dem Heimweg mit vollem Kropf (mehr, wenn die Kolonie hungert)
        public float foodTrailFollow = 4f;       // wie stark Suchende der Futterspur folgen
        public float foodTrailHalfLife = 240f;   // Halbwertszeit der Futterspur in s (Zeitraffer)

        [Header("Körpergröße (Lasius niger: 3–5 mm, die ersten Arbeiterinnen kleiner)")]
        public int naniticWorkers = 25;          // so viele erste Arbeiterinnen sind Nanitics (klein)
        public float naniticSize = 0.75f;        // deren Größe relativ zu einer normalen Arbeiterin
        public float sizeSpread = 0.12f;         // Streuung der Größe bei normalen Arbeiterinnen (±2× davon, Mitte häufiger)
        public int baseCapacity = 8;             // so viele Achtel-Körner trägt eine normal große Arbeiterin (wächst mit dem Körpergewicht)

        [Header("Brut umlagern (Puppen kommen in eine tiefe Kammer, Brut liegt unten)")]
        public float broodMoveRate = 0.3f;       // pro s und Puppe: wie oft eine Amme in der Nähe sie in die Puppenkammer trägt
        public int queenMoveWorkers = 60;        // ab so vielen Arbeiterinnen zieht die Königin in eine tiefere Kammer um
        public float queenMoveDepth = 20f;       // ... wenn diese mindestens so viele mm tiefer liegt
        public float pupaChamberSwitch = 8f;     // neue Puppenkammer erst, wenn sie so viele mm tiefer liegt (verhindert Hin und Her)

        [Header("Graben")]
        public float digDuration = 3f;           // so viele Schritt-Längen dauert das Lösen eines Korns
        public float digChance = 0.00005f;       // Grundwahrscheinlichkeit pro Schritt, ein Korn zu lösen
        public float digPheromoneBoost = 5f;     // wie stark Grab-Duft das Graben anregt
        public float branchChance = 0.006f;      // Graben ohne Grabduft (neuer Seitengang aus einer alten Gangwand), relativ – selten, sonst Wurzelwerk
        public float tipSharpness = 25f;         // wie stark enge Gang-Enden bevorzugt werden (macht Gänge statt Höhlen)
        public float tunnelWidth = 0.3f;         // Gangweite (Offenheit am Gang-Ende, ab der kaum noch gegraben wird): 0,3 ≈ 2,8 mm
        public float tunnelSizeWidth = 0.25f;    // große Arbeiterinnen graben breitere Gänge (je Größen-Unterschied)
        public float tunnelWidthSpread = 0.04f;  // ± so viel Gangweite je Gangabschnitt (ca. 1 cm), fest je Ort
        public float slope = -0.45f;             // Lieblings-Neigung der Gänge (-1 = senkrecht runter, 0 = waagrecht)
        public float slopeWidth = 0.5f;          // wie streng die Neigung eingehalten wird (kleiner = strenger)
        public float mergeAvoid = 0.1f;          // in einen schon vorhandenen Gang durchbrechen: so viel seltener
        public float glassStick = 1.5f;          // Gänge an der Scheibe bleiben eher an der Scheibe (Wandvorliebe, echt nur schwach: 66 %)
        public float bottomMargin = 12f;         // so viele mm über dem Glasboden wird nicht mehr nach unten gegraben
        [Range(0.2f, 0.95f)] public float targetDepth = 0.75f; // erst tief: bis das Nest so tief ist (Anteil der Erdhöhe), gehen Gänge steiler runter
        public float deepSlope = -0.8f;          // Neigung der Gänge, solange das Nest noch nicht tief genug ist

        [Header("Kammern (Brut, Ruhe, Vorräte)")]
        public float chamberRadiusMin = 5f;      // halbe Länge einer Kammer in mm: von ...
        public float chamberRadiusMax = 10f;     // ... bis (selten auch 40 % größer)
        public float chamberHeight = 3.5f;       // halbe Höhe in mm → ca. 7 mm hoch (flach wie bei echten Lasius-Nestern)
        public float chamberSpacing = 22f;       // Mindestabstand zwischen Kammermitten (mm)
        public float chamberMinDepth = 12f;      // erst ab 1,2 cm Tiefe
        public float chamberChance = 0.025f;     // Chance je gegrabenem Gang-Korn, hier eine neue Kammer zu planen
        [Range(0f, 1f)] public float tipChamberChance = 0.3f; // so oft (je 5 s) wird ein verlassenes Gang-Ende zur Kammer (weniger blinde Gänge)
        public float chamberDig = 0.15f;         // so eifrig wird in einer Kammer, die wachsen soll, gegraben (pro Schritt)
        public float restVolume = 50f;           // so viel Kammer-Platz (mm³) braucht eine ruhende Ameise (Kammern = Großteil des Nests)
        public float exitDig = 0.15f;
        [Range(0f, 1f)] public float exitDemand = 0.35f; // neue Kammer-Ausgänge nur, solange so viel Nest noch fehlt (Grab-Reiz 0..1)            // so eifrig wird ein neuer Ausgang aus einer Kammer gegraben
        public float entranceDepth = 35f;        // Kammern bis so tief (mm) können einen weiteren Eingang nach oben bekommen
        public float entranceChance = 0.35f;     // ... mit dieser Wahrscheinlichkeit
        public int exitLength = 6;               // die ersten so vielen mm eines neuen Ausgangs sind vorgezeichnet

        [Header("Grab-Feinheiten")]
        public float glassOpenness = 0.35f;       // 0 = Scheibe wirkt beim Graben wie Erde, 1 = wie offener Raum
        public float forwardDig = 3f;            // wie stark vor dem Kopf statt seitlich gegraben wird
        public float wallBoost = 0.5f;           // nahe der Scheibe wird etwas lieber gegraben
        public float dropChance = 0.06f;         // Ablegen an der Oberfläche pro Schritt
        public float moundBoost = 2f;            // lieber dort ablegen, wo schon Körner liegen
        public float dumpSide = 0.8f;            // Aushub liegt eher auf einer Seite des Eingangs (0 = rundherum gleich)
        public float entranceAvoid = 3f;         // nicht direkt auf dem Eingang ablegen
        public float entranceClear = 30f;        // im Umkreis von so vielen mm um den Eingang wird nichts abgelegt, bis zum Doppelten seltener
        public float clearDig = 0.1f;            // wie eifrig lose Körner im Nest weggeräumt werden (pro Schritt)
        public float maxCarryTime = 300f;        // danach wird das Korn irgendwo abgelegt
        public float trappedDrop = 20f;          // eingeschlossene Trägerin legt ihr Korn nach so vielen s ab und gräbt sich frei
        public int minSurfaceSteps = 20;         // Körner mindestens so viele Schritte vom Eingang weg tragen
        public float persistence = 1.4f;         // Neigung geradeaus zu laufen
        public float surfacePersistence = 2.5f;  // draußen laufen Ameisen gerader (freie Weglänge ca. 1–1,5 cm)
        public float upBias = 1.3f;              // Trägerinnen laufen nach oben (wenn sie den Weg noch nicht kennen)
        public float homeBias = 0.7f;            // draußen zurück zum Nesteingang
        public float downBias = 0.2f;            // Gräberinnen laufen im Nest leicht nach unten
        public float navigate = 2f;              // wie zielstrebig Ameisen den bekannten Weg (raus / zur Kammer) nehmen
        public float restPause = 8f;             // Ruhende bewegen sich so viel langsamer
        public float trailFollow = 5f;
        public float digFollow = 8f;
        public int minClearance = 12;            // so viel Platz (freie Nachbarzellen von 26) braucht eine Ameise
        public float glassWalk = 0.25f;          // Laufen an der Scheibe ist möglich, aber unbeliebter
        public float nestVolumePerAnt = 60f;     // Grab-Stopp: so viele mm³ Nest pro Ameise (Toffin 2010: ca. 0,33 cm² × 2 mm; CT-Scans bis ca. 100)
        public float crowdAvoid = 0.4f;          // Gräberinnen gehen Gedränge aus dem Weg
        public float crowding = 0.6f;            // Gedränge bremst das Graben je Ameise (lässt Gänge verzweigen)

        [Header("Duftstoffe (Pheromone)")]
        public float trailDeposit = 0.35f;
        public float digDeposit = 1.0f;
        public float trailHalfLife = 600f;       // Sekunden
        public float digHalfLife = 3600f;
        public float buildDeposit = 1f;          // Bauduft je abgelegtem Korn
        public float buildLifetime = 1000f;      // mittlere Lebensdauer des Bauduftes in s (Khuong 2016: 800–1200 s)
        public float buildBoost = 3f;            // frischer Bauduft macht Ablegen wahrscheinlicher
        public float buildFollow = 3f;           // Trägerinnen laufen draußen zum Bauduft
    }

    /// <summary>Blittable Kopie der Ameisen-Einstellungen für Burst-Jobs.</summary>
    public struct AntParams
    {
        public float antSpeed, digDuration, digChance, digPheromoneBoost, branchChance, wallBoost;
        public float dropChance, moundBoost, dumpSide, entranceAvoid, entranceClear, clearDig, maxCarryTime, trappedDrop;
        public int minSurfaceSteps;
        public float tunnelWidth, tunnelSizeWidth, tunnelWidthSpread;
        public float persistence, surfacePersistence, upBias, homeBias, downBias, trailFollow, digFollow, glassWalk;
        public float crowding, crowdAvoid, tipSharpness, forwardDig, glassOpenness;
        public float buildDeposit, buildBoost, buildFollow;
        public float chamberRadiusMin, chamberRadiusMax, chamberHeight, chamberSpacing, chamberMinDepth, chamberChance, chamberDig;
        public float restVolume, exitDig, exitDemand, entranceDepth, entranceChance, tipChamberChance;
        public int exitLength;
        public int minClearance;
        public float trailDeposit, digDeposit;
        public float slope, slopeWidth, deepSlope, queenMoveDepth, mergeAvoid, glassStick, bottomMargin, navigate, restPause;
        public float nurseAge, workRate, stopRate, nurseThreshold, callowAge, foragerAge, forageRate, forageTime;
        public float hungerForage, recruitRate, recruitTime, fidelityRate, memoryFollow, foodSmell, foodTrailDeposit, foodTrailFollow, foodTrailHalfLife;
        public float broodMoveRate, pupaChamberSwitch, workerLifespan, lifeSpread, naniticSize, sizeSpread;
        public int naniticWorkers, baseCapacity, queenMoveWorkers;
        public float eggSeconds, larvaSeconds, pupaSeconds, broodVolume, queenVolume, nurseVolume;

        public static AntParams From(AntSettings s)
        {
            return new AntParams
            {
                antSpeed = s.antSpeed, digDuration = s.digDuration, digChance = s.digChance,
                digPheromoneBoost = s.digPheromoneBoost, branchChance = s.branchChance, wallBoost = s.wallBoost,
                dropChance = s.dropChance, moundBoost = s.moundBoost, dumpSide = s.dumpSide, entranceAvoid = s.entranceAvoid, entranceClear = s.entranceClear, clearDig = s.clearDig,
                maxCarryTime = s.maxCarryTime, trappedDrop = s.trappedDrop, minSurfaceSteps = s.minSurfaceSteps, persistence = s.persistence, surfacePersistence = s.surfacePersistence, upBias = s.upBias, homeBias = s.homeBias,
                downBias = s.downBias, trailFollow = s.trailFollow, digFollow = s.digFollow,
                glassWalk = s.glassWalk, minClearance = s.minClearance, trailDeposit = s.trailDeposit, digDeposit = s.digDeposit,
                crowding = s.crowding, crowdAvoid = s.crowdAvoid,
                buildDeposit = s.buildDeposit, buildBoost = s.buildBoost, buildFollow = s.buildFollow, tipSharpness = s.tipSharpness, tunnelWidth = s.tunnelWidth, tunnelSizeWidth = s.tunnelSizeWidth, tunnelWidthSpread = s.tunnelWidthSpread, forwardDig = s.forwardDig, glassOpenness = s.glassOpenness,
                chamberRadiusMin = s.chamberRadiusMin, chamberRadiusMax = s.chamberRadiusMax, chamberHeight = s.chamberHeight,
                chamberSpacing = s.chamberSpacing, chamberMinDepth = s.chamberMinDepth, chamberChance = s.chamberChance, chamberDig = s.chamberDig,
                restVolume = s.restVolume, tipChamberChance = s.tipChamberChance, exitDig = s.exitDig, exitDemand = s.exitDemand, entranceDepth = s.entranceDepth, entranceChance = s.entranceChance, exitLength = s.exitLength,
                slope = s.slope, slopeWidth = s.slopeWidth, deepSlope = s.deepSlope, queenMoveDepth = s.queenMoveDepth, queenMoveWorkers = s.queenMoveWorkers, mergeAvoid = s.mergeAvoid, glassStick = s.glassStick, bottomMargin = s.bottomMargin,
                navigate = s.navigate, restPause = s.restPause,
                nurseAge = s.nurseAge, workRate = s.workRate, stopRate = s.stopRate, nurseThreshold = s.nurseThreshold,
                callowAge = s.callowAge, foragerAge = s.foragerAge, forageRate = s.forageRate, forageTime = s.forageTime,
                hungerForage = s.hungerForage, recruitRate = s.recruitRate, recruitTime = s.recruitTime, fidelityRate = s.fidelityRate,
                memoryFollow = s.memoryFollow, foodSmell = s.foodSmell, foodTrailDeposit = s.foodTrailDeposit, foodTrailFollow = s.foodTrailFollow,
                foodTrailHalfLife = s.foodTrailHalfLife,
                broodMoveRate = s.broodMoveRate, pupaChamberSwitch = s.pupaChamberSwitch,
                workerLifespan = s.workerLifespan, lifeSpread = s.lifeSpread, naniticSize = s.naniticSize, sizeSpread = s.sizeSpread,
                naniticWorkers = s.naniticWorkers, baseCapacity = s.baseCapacity,
                eggSeconds = s.eggSeconds, larvaSeconds = s.larvaSeconds, pupaSeconds = s.pupaSeconds,
                broodVolume = s.broodVolume, queenVolume = s.queenVolume, nurseVolume = s.nurseVolume,
            };
        }
    }

    /// <summary>Grobes Zählgitter (4 mm) für Gedränge: wie viele arbeitende Ameisen stehen in der Nähe?</summary>
    public struct CrowdGrid
    {
        public const int Cell = 4;
        public int3 size;

        public static CrowdGrid Create(in GridInfo g) => new CrowdGrid { size = (g.size + Cell - 1) / Cell };
        public int Count => size.x * size.y * size.z;
        public int Index(int3 cell)
        {
            int3 q = cell / Cell;
            return q.x + size.x * (q.y + size.y * q.z);
        }
    }

    public struct Ant
    {
        public int3 cell;        // Zelle, in die die Ameise gerade läuft (bzw. in der sie steht)
        public int3 prev;        // Zelle, aus der sie kommt
        public float progress;   // 0..1 auf dem Weg von prev nach cell
        public float stepLength; // Länge des aktuellen Schritts in Zellen (Pausen = länger)
        public float3 heading;   // bevorzugte Laufrichtung
        public byte state;
        public float carryTime;
        public float carriedMoisture; // Feuchte des getragenen Korns
        public int surfaceSteps;      // Schritte seit dem Verlassen des Nests (mit Korn)
        public int grains;       // wie viele Körner diese Ameise schon getragen hat
        public float eagerness;  // persönlicher Grabeifer (um 1)
        public float pace;       // persönliches Lauftempo (um 1)
        public float threshold;  // persönliche Reizschwelle fürs Graben (Ulrich et al. 2021)
        public float age;        // Sekunden seit dem Schlüpfen (junge Arbeiterinnen sind Ammen)
        public float size;       // Körpergröße relativ zur Arbeiterin (Königin ≈ 1,8; 0 = 1)
        public int capacity;     // Tragkraft in Achtel-Zellen: so groß wird ihre Ladung gezeichnet, und so schnell gräbt sie (8 = normale Arbeiterin)
        public int broodItem;    // welches Stück Brut sie gerade trägt (nur bei BroodCarry)
        public int3 foodMem;     // gemerkte Futterstelle (Wegintegration + Landmarken)
        public byte foodKnown;   // 1 = kennt eine Futterstelle
        public byte foodTrip;    // 1 = kehrt mit vollem Kropf heim (legt Duftspur), 2 = gerade im Nest angekommen
        public Unity.Mathematics.Random rng;
    }

    public struct AntIntent
    {
        public const int None = 0, Dig = 1, Drop = 2, DropBrood = 3;
        public int action;
        public int target;  // Zellindex
        public byte moved;  // 1 = ist diesen Tick in eine neue Zelle angekommen
    }

    /// <summary>Ein Stück Brut (Ei, Larve oder Puppe). Liegt in der Brutkammer, aus Puppen schlüpfen Arbeiterinnen.</summary>
    public struct Brood
    {
        public const byte None = 0, Egg = 1, Larva = 2, Pupa = 3;
        public int3 cell;
        public byte stage;
        public float age;     // Sekunden im jetzigen Stadium
        public int worker;    // welche (noch ungeschlüpfte) Ameise daraus wird
        public int carrier;   // Ameise, die es gerade trägt (0 = liegt)
    }

    /// <summary>Zähler des Ameisenverhaltens (Index in AntSystem.Stats).</summary>
    public static class AntStat
    {
        public const int Dug = 0, Dropped = 1, NestVolume = 2, Chambers = 3, Hatched = 4,
            Eggs = 5, Larvae = 6, Pupae = 7, Resting = 8, Digging = 9, Carrying = 10, Nurses = 11, Homeless = 12, Trapped = 13,
            Callows = 14, Foragers = 15, Outside = 16, NestWorkers = 17, PupaChamber = 18, BroodMoved = 19,
            Born = 20, Died = 21, QueenMoves = 22, MaxDepth = 23,
            FoodTrips = 24, Hungry = 25, Satiety = 26, Recruits = 27, KnowFood = 28, TipChambers = 29, Corpses = 30, MiddenCorpses = 31, CorpsesOut = 32, Awake = 33,
            Count = 34;
    }

    /// <summary>
    /// Kammer-Daten. Kammern sind flache, gedrehte Ellipsoide mit Lappen; an der Scheibe liegen sie als halbes Oval direkt am Glas.
    /// Kammer-Mitte w = 1 + geplante Ausgänge, + 0,5 wenn sie an einer Scheibe liegt.
    /// </summary>
    public static class ChamberUtil
    {
        /// <summary>
        /// Liegt q in Kammer (center, shape)? shape = Halbachsen x, y, z und w = wie weit sie schon ausgebaut ist (0..1).
        /// Echte Kammern sind keine perfekten Ovale: Sie liegen schräg im Boden und haben Ausbuchtungen (Lappen),
        /// die beim Ausbau mitwachsen (Tschinkel 2004). Drehung und Lappen ergeben sich fest aus der Lage der Kammer,
        /// so bleibt jede Kammer bei gleicher Nest-Nummer gleich – und jede sieht anders aus.
        /// </summary>
        public static bool Inside(int3 q, float4 center, float4 shape)
        {
            if (center.w <= 0f) return false;
            float s = shape.w;
            float sh = 0.8f + 0.2f * s;           // Höhe wächst weniger mit als die Breite (bauchig schon früh)
            float3 d = (float3)q - center.xyz;
            float3 r = math.max(new float3(shape.x * s, shape.y * sh, shape.z * s), 1.2f);
            uint h = Hash(center);
            // Drehung um die Hochachse. Kammern an einer Scheibe (w endet auf ,5) bleiben fast parallel zum Glas.
            bool atGlass = math.frac(center.w) > 0.25f;
            float ang = atGlass ? ((h & 1023u) / 1023f - 0.5f) * 0.5f : (h & 1023u) / 1023f * math.PI;
            math.sincos(ang, out float sa, out float ca);
            float3 e = new float3(ca * d.x + sa * d.z, d.y, -sa * d.x + ca * d.z) / r;
            if (math.dot(e, e) <= 1f) return true;
            // Lappen: 1–3 kleinere Ausbuchtungen am Rand
            int lobes = 1 + (int)((h >> 10) % 3u);
            for (int l = 0; l < lobes; l++)
            {
                uint hl = math.hash(new uint2(h, (uint)l + 1u));
                float la = (hl & 1023u) / 1023f * 2f * math.PI;
                float dist = 0.65f + 0.3f * ((hl >> 10) & 255u) / 255f;
                float scale = 0.5f + 0.3f * ((hl >> 18) & 255u) / 255f;
                math.sincos(la, out float sl, out float cl);
                float3 off = new float3(cl * r.x * dist, -0.15f * r.y, sl * r.z * dist);
                float3 lr = new float3(r.x * scale, r.y * 0.85f, r.z * scale);
                float3 f = (new float3(ca * d.x + sa * d.z, d.y, -sa * d.x + ca * d.z) - off) / math.max(lr, 1.2f);
                if (math.dot(f, f) <= 1f) return true;
            }
            return false;
        }

        static uint Hash(float4 center) => math.hash((int3)math.round(center.xyz)) | 1u;

        /// <summary>Würfel um die Kammer (für schnelle Schleifen, mit Platz für Drehung und Lappen).</summary>
        public static void Bounds(in GridInfo g, float4 center, float4 shape, out int3 lo, out int3 hi)
        {
            float rh = 1.75f * math.max(shape.x, shape.z) + 1f;
            float3 r = new float3(rh, shape.y + 1f, rh);
            lo = math.max((int3)math.floor(center.xyz - r), 0);
            hi = math.min((int3)math.ceil(center.xyz + r), g.size - 1);
        }
    }
}
