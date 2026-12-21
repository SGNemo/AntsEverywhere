using System;
using Unity.Mathematics;
using UnityEngine;

namespace AntSim
{
    /// <summary>Was in einer Bodenzelle (Voxel) liegt.</summary>
    public static class CellType
    {
        public const byte Air = 0;   // leer (Luft, Gang, Kammer)
        public const byte Soil = 1;  // gewachsener, verdichteter Boden
        public const byte Loose = 2; // lose Körner (abgelegt oder nachgerutscht)
    }

    public static class AntState
    {
        public const byte Explore = 0; // sucht eine Grabstelle
        public const byte Carry = 1;   // trägt ein Korn nach oben
        public const byte Unborn = 2;  // noch nicht geschlüpft (Kolonie wächst erst noch)
    }

    /// <summary>
    /// Alle einstellbaren Werte des Prototyps. Einheit für Längen: Zentimeter, Zeit: Sekunden.
    /// Kann im Unity-Inspector am Objekt "AntSimulation" verändert werden.
    /// </summary>
    [Serializable]
    public class SimSettings
    {
        [Header("Terrarium (Innenmaß in Zellen, 1 Zelle = cellSize cm)")]
        public float cellSize = 0.1f;          // 1 mm
        public int sizeX = 200;     // 20 cm breit
        public int sizeY = 180;     // 18 cm hoch
        public int sizeZ = 120;     // 12 cm tief
        public int soilHeight = 120; // 12 cm Erde
        [Range(0f, 1f)] public float startMoisture = 0.45f;

        [Header("Ameisen")]
        public int antCount = 400;               // Koloniegröße (Ziel, wenn die Kolonie wächst)
        public int randomSeed = 0;               // 0 = jedes Mal ein anderes Nest; eine feste Zahl = genau dasselbe Nest wieder
        [Range(0f, 0.5f)] public float traitSpread = 0.15f; // jede Ameise ist etwas anders (Grabeifer, Tempo), ±15 %
        public bool colonyGrows = true;          // Bau in Stufen: Kolonie startet klein, neue Arbeiterinnen schlüpfen nach und nach
        public int startWorkers = 20;            // so viele Arbeiterinnen gibt es am Anfang
        public float hatchSeconds = 12f;         // alle so viele simulierte Sekunden schlüpft eine neue Arbeiterin
        public float antSpeed = 0.8f;            // cm/s, Lasius niger läuft ca. 0,5–2 cm/s
        public float digDuration = 3f;           // so viele Schritt-Längen dauert das Lösen eines Korns
        public float digChance = 0.00005f;       // Grundwahrscheinlichkeit pro Schritt, ein Korn zu lösen
        public float digPheromoneBoost = 5f;     // wie stark Grab-Duft das Graben anregt
        public float tipSharpness = 25f;         // wie stark enge Gang-Enden bevorzugt werden (macht Gänge statt Höhlen)
        [Header("Kammern (Lagerräume, Brutkammern)")]
        public float chamberRadius = 8f;         // halbe Breite in Zellen (mm) → ca. 1,6 cm breit
        public float chamberHeight = 3f;         // halbe Höhe in Zellen (mm) → ca. 6 mm hoch
        public float chamberSpacing = 22f;       // Mindestabstand zwischen Kammern (mm)
        public float chamberMinDepth = 15f;      // erst ab 1,5 cm Tiefe
        public float chamberChance = 0.006f;     // Chance je gegrabenem Korn, hier eine neue Kammer zu planen
        public float chamberTip = 8f;            // wie eifrig in einer geplanten Kammer in die Breite gegraben wird
        [Header("Grab-Feinheiten")]
        public float glassOpenness = 0.35f;       // 0 = Scheibe wirkt beim Graben wie Erde, 1 = wie offener Raum
        public float forwardDig = 3f;            // wie stark vor dem Kopf statt seitlich gegraben wird
        public float digDownBias = 1.0f;          // Ameisen graben lieber nach unten
        public float wallBoost = 1.5f;           // ... und gern an der Scheibe entlang (wie im echten Ameisenfarm-Glas)
        public float dropChance = 0.06f;         // Ablegen an der Oberfläche pro Schritt
        public float moundBoost = 2f;            // lieber dort ablegen, wo schon Körner liegen
        public float entranceAvoid = 3f;         // nicht direkt auf dem Eingang ablegen
        public float maxCarryTime = 300f;        // danach wird das Korn irgendwo abgelegt
        public int minSurfaceSteps = 20;         // Körner mindestens so viele Schritte vom Eingang weg tragen
        public float persistence = 1.4f;         // Neigung geradeaus zu laufen
        public float upBias = 1.3f;              // Trägerinnen laufen nach oben
        public float homeBias = 0.7f;            // draußen zurück zum Nesteingang
        public float downBias = 0.2f;            // auf der Spur laufen Leere nach unten
        public float trailFollow = 5f;
        public float digFollow = 8f;
        public int minClearance = 12;            // so viel Platz (freie Nachbarzellen von 26) braucht eine Ameise
        public float glassWalk = 0.25f;          // Laufen an der Scheibe ist möglich, aber unbeliebter
        public float nestVolumePerAnt = 50f;     // Grab-Stopp: so viele mm³ Nest pro Ameise (Toffin 2009: ca. 0,3 cm² × 2 mm)
        public float crowdAvoid = 0.4f;          // Ameisen gehen Gedränge aus dem Weg
        public float crowding = 0.6f;            // Gedränge bremst das Graben je Ameise (lässt Gänge verzweigen)

        [Header("Duftstoffe (Pheromone)")]
        public float trailDeposit = 0.35f;
        public float digDeposit = 1.0f;
        public float trailHalfLife = 600f;       // Sekunden
        public float digHalfLife = 900f;
        public float buildDeposit = 1f;          // Bauduft je abgelegtem Korn
        public float buildLifetime = 1000f;      // mittlere Lebensdauer des Bauduftes in s (Khuong 2016: 800–1200 s)
        public float buildBoost = 3f;            // frischer Bauduft macht Ablegen wahrscheinlicher
        public float buildFollow = 3f;           // Trägerinnen laufen draußen zum Bauduft

        [Header("Boden-Physik")]
        public float collapseRate = 0.004f;      // Grundrate pro Tick für schlecht gestützte Zellen
        public float supportNeeded = 2.5f;
        public float looseStickMoisture = 0.25f; // ab hier kleben lose Körner zusammen (feuchte Krümel)
        public float crumbleMoisture = 0.15f;    // darunter bröckelt gewachsene Erde an Kanten ab
        public float slideMoisture = 0.2f;       // darunter rutschen lose Körner seitlich ab (Schüttwinkel)
        public float diffusion = 0.02f;          // Feuchte-Ausgleich pro Sekunde
        public float gravityFlow = 0.015f;       // Wasser sickert nach unten ...
        public float fieldCapacity = 0.5f;       // ... aber nur, was über diese Feuchte hinausgeht (Erde hält Wasser fest)
        public float evaporation = 0f;           // Verdunstung an der Oberfläche pro Sekunde (vorerst aus, Nass/Trocken kommt später)
    }

    /// <summary>Blittable Kopie der Einstellungen für Burst-Jobs.</summary>
    public struct SimParams
    {
        public float antSpeed, digDuration, digChance, digPheromoneBoost, digDownBias, wallBoost;
        public float dropChance, moundBoost, entranceAvoid, maxCarryTime;
        public int minSurfaceSteps;
        public float persistence, upBias, homeBias, downBias, trailFollow, digFollow, glassWalk, crumbleMoisture;
        public float crowding, crowdAvoid, tipSharpness, forwardDig, glassOpenness;
        public float buildDeposit, buildBoost, buildFollow;
        public float chamberRadius, chamberHeight, chamberSpacing, chamberMinDepth, chamberChance, chamberTip;
        public int minClearance;
        public float trailDeposit, digDeposit;
        public float collapseRate, supportNeeded, looseStickMoisture, slideMoisture;
        public float diffusion, gravityFlow, fieldCapacity, evaporation;

        public static SimParams From(SimSettings s)
        {
            return new SimParams
            {
                antSpeed = s.antSpeed, digDuration = s.digDuration, digChance = s.digChance,
                digPheromoneBoost = s.digPheromoneBoost, digDownBias = s.digDownBias, wallBoost = s.wallBoost,
                dropChance = s.dropChance, moundBoost = s.moundBoost, entranceAvoid = s.entranceAvoid,
                maxCarryTime = s.maxCarryTime, minSurfaceSteps = s.minSurfaceSteps, persistence = s.persistence, upBias = s.upBias, homeBias = s.homeBias,
                downBias = s.downBias, trailFollow = s.trailFollow, digFollow = s.digFollow,
                glassWalk = s.glassWalk, minClearance = s.minClearance, crumbleMoisture = s.crumbleMoisture, trailDeposit = s.trailDeposit, digDeposit = s.digDeposit,
                collapseRate = s.collapseRate, supportNeeded = s.supportNeeded,
                looseStickMoisture = s.looseStickMoisture, slideMoisture = s.slideMoisture,
                diffusion = s.diffusion, gravityFlow = s.gravityFlow, fieldCapacity = s.fieldCapacity, evaporation = s.evaporation,
                crowding = s.crowding, crowdAvoid = s.crowdAvoid,
                buildDeposit = s.buildDeposit, buildBoost = s.buildBoost, buildFollow = s.buildFollow, tipSharpness = s.tipSharpness, forwardDig = s.forwardDig, glassOpenness = s.glassOpenness,
                chamberRadius = s.chamberRadius, chamberHeight = s.chamberHeight, chamberSpacing = s.chamberSpacing,
                chamberMinDepth = s.chamberMinDepth, chamberChance = s.chamberChance, chamberTip = s.chamberTip,
            };
        }
    }

    /// <summary>Größe und Lage des Voxel-Gitters. Gitter-Koordinate (x,y,z), y zeigt nach oben.</summary>
    public struct GridInfo
    {
        public const int ChunkSize = 32;

        public int3 size;
        public float cell;
        public float3 origin;   // Weltposition der Ecke (0,0,0)
        public int3 chunks;     // Anzahl Chunks pro Achse

        public static GridInfo Create(int sx, int sy, int sz, float cell)
        {
            var g = new GridInfo
            {
                size = new int3(sx, sy, sz),
                cell = cell,
                origin = new float3(-sx * cell * 0.5f, 0f, -sz * cell * 0.5f),
            };
            g.chunks = (g.size + ChunkSize - 1) / ChunkSize;
            return g;
        }

        public int CellCount => size.x * size.y * size.z;
        public int ColumnCount => size.x * size.z;
        public int ChunkCount => chunks.x * chunks.y * chunks.z;

        public int Index(int3 p) => p.x + size.x * (p.y + size.y * p.z);
        public int Index(int x, int y, int z) => x + size.x * (y + size.y * z);
        public int Column(int3 p) => p.x + size.x * p.z;

        public int3 Coord(int index)
        {
            int x = index % size.x;
            int t = index / size.x;
            int y = t % size.y;
            int z = t / size.y;
            return new int3(x, y, z);
        }

        public bool InBounds(int3 p) =>
            p.x >= 0 && p.y >= 0 && p.z >= 0 && p.x < size.x && p.y < size.y && p.z < size.z;

        public float3 Center(int3 p) => origin + ((float3)p + 0.5f) * cell;

        public int3 WorldToCell(float3 w) => (int3)math.floor((w - origin) / cell);

        public int ChunkIndex(int3 c) => c.x + chunks.x * (c.y + chunks.y * c.z);
        public int ChunkOf(int3 p) => ChunkIndex(p / ChunkSize);

        /// <summary>Außerhalb des Gitters: Seiten und Boden sind Glas (fest), oben ist offen.</summary>
        public bool IsGlass(int3 p) => !InBounds(p) && p.y < size.y;
    }

    /// <summary>Schnittansicht: blendet von der Kameraseite her eine Schicht des Erdblocks aus.</summary>
    [Serializable]
    public struct CutInfo
    {
        public int side;   // 0 = Kamera vorne (-Z), 1 = links (-X), 2 = hinten (+Z), 3 = rechts (+X), 4 = oben
        public int depth;  // so viele Zellen werden ausgeblendet (0 = aus)
        public int topY;   // für den Schnitt von oben: Höhe der Erdoberfläche (Zelle)

        public bool IsCut(int3 p, int3 size)
        {
            if (depth <= 0) return false;
            switch (side)
            {
                case 0: return p.z < depth;
                case 1: return p.x < depth;
                case 2: return p.z > size.z - 1 - depth;
                case 3: return p.x > size.x - 1 - depth;
                default: return p.y >= topY - depth; // waagerechter Schnitt: alles oberhalb wird ausgeblendet
            }
        }
    }

    /// <summary>Grobes Zählgitter (4 mm) für Gedränge: wie viele Ameisen stehen in der Nähe?</summary>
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
        public Unity.Mathematics.Random rng;
    }

    public struct AntIntent
    {
        public const int None = 0, Dig = 1, Drop = 2;
        public int action;
        public int target;  // Zellindex
        public byte moved;  // 1 = ist diesen Tick in eine neue Zelle angekommen
    }

    public static class Stat
    {
        public const int Dug = 0, Dropped = 1, Collapses = 2, Falls = 3, NestVolume = 4, Chambers = 5, Hatched = 6, Count = 7;
    }
}
