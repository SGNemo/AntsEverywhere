using System;
using Unity.Mathematics;
using UnityEngine;

namespace AntSim
{
    public static class AntState
    {
        public const byte Explore = 0; // sucht eine Grabstelle
        public const byte Carry = 1;   // trägt ein Korn nach oben
        public const byte Unborn = 2;  // noch nicht geschlüpft (Kolonie wächst erst noch)
    }

    /// <summary>
    /// Einstellungen für das Verhalten der Ameisen (graben, tragen, ablegen, Duftstoffe, Kammern, Koloniewachstum).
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
    }

    /// <summary>Blittable Kopie der Ameisen-Einstellungen für Burst-Jobs.</summary>
    public struct AntParams
    {
        public float antSpeed, digDuration, digChance, digPheromoneBoost, digDownBias, wallBoost;
        public float dropChance, moundBoost, entranceAvoid, maxCarryTime;
        public int minSurfaceSteps;
        public float persistence, upBias, homeBias, downBias, trailFollow, digFollow, glassWalk;
        public float crowding, crowdAvoid, tipSharpness, forwardDig, glassOpenness;
        public float buildDeposit, buildBoost, buildFollow;
        public float chamberRadius, chamberHeight, chamberSpacing, chamberMinDepth, chamberChance, chamberTip;
        public int minClearance;
        public float trailDeposit, digDeposit;

        public static AntParams From(AntSettings s)
        {
            return new AntParams
            {
                antSpeed = s.antSpeed, digDuration = s.digDuration, digChance = s.digChance,
                digPheromoneBoost = s.digPheromoneBoost, digDownBias = s.digDownBias, wallBoost = s.wallBoost,
                dropChance = s.dropChance, moundBoost = s.moundBoost, entranceAvoid = s.entranceAvoid,
                maxCarryTime = s.maxCarryTime, minSurfaceSteps = s.minSurfaceSteps, persistence = s.persistence, upBias = s.upBias, homeBias = s.homeBias,
                downBias = s.downBias, trailFollow = s.trailFollow, digFollow = s.digFollow,
                glassWalk = s.glassWalk, minClearance = s.minClearance, trailDeposit = s.trailDeposit, digDeposit = s.digDeposit,
                crowding = s.crowding, crowdAvoid = s.crowdAvoid,
                buildDeposit = s.buildDeposit, buildBoost = s.buildBoost, buildFollow = s.buildFollow, tipSharpness = s.tipSharpness, forwardDig = s.forwardDig, glassOpenness = s.glassOpenness,
                chamberRadius = s.chamberRadius, chamberHeight = s.chamberHeight, chamberSpacing = s.chamberSpacing,
                chamberMinDepth = s.chamberMinDepth, chamberChance = s.chamberChance, chamberTip = s.chamberTip,
            };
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

    /// <summary>Zähler des Ameisenverhaltens (Index in AntSystem.Stats).</summary>
    public static class AntStat
    {
        public const int Dug = 0, Dropped = 1, NestVolume = 2, Chambers = 3, Hatched = 4, Count = 5;
    }
}
