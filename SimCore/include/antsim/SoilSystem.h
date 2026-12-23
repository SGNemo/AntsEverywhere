// Portiert aus Assets/AntSim/Runtime/SoilSystem.cs (bitgleich, siehe SimCore/PORTING.md).
#pragma once
#include "antsim/Api.h"
#include <cstdint>
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/SoilSettings.h"
#include "antsim/SoilJobs.h"
#include "antsim/SoilWater.h"

namespace AntSim
{
    /// Schnittstelle Ameisen → Boden: Das ist der EINZIGE Weg, wie Ameisen den Boden verändern.
    /// Ameisen nehmen ein Korn heraus (TakeGrain) oder legen eins ab (PlaceGrain). Alles, was danach mit
    /// dem Sand passiert (abbröckeln, rutschen, Feuchte, neu zeichnen), regelt die Sandphysik selbst.
    /// Lesen dürfen Ameisen Cells, Moisture, HeightMap und InitialHeight direkt (nur lesend).
    struct ANTSIM_API SoilEdit
    {
        GridInfo grid;
        int activeTicks = 0;
        NativeArray<byte> cells;
        NativeArray<float> moisture;
        NativeArray<byte> chunkDirty;
        NativeArray<byte> chunkActive;
        NativeArray<uint> chunkLayers;
        NativeArray<byte> chunkWet;
        NativeArray<byte> columnDirty;
        /// Füllstand je Zelle in Ladungen (Vierteln, CellFill::Full = voll, Luft = 0).
        NativeArray<byte> fill;

        static constexpr int LoadsPerCell = CellFill::Full;

        bool IsAir(int3 q) const { return grid.InBounds(q) && cells[grid.Index(q)] == CellType::Air; }

        /// Nimmt eine Ladung (¼ Zelle) aus Erde oder losem Sand in Zelle index. False, wenn dort nichts liegt
        /// oder ein fester Gegenstand ist. Wird die Zelle dabei leer, wird sie Luft (wie TakeGrain).
        /// loadMoisture = Feuchte der Ladung.
        bool TakeLoad(int index, float& loadMoisture);

        /// Legt eine Ladung (¼ Zelle) mit Feuchte m ab: in eine leere Zelle (wird lose mit ¼) oder eine nicht
        /// volle lose Zelle. Ist die Zelle direkt darunter lose und nicht voll, wird zuerst die aufgefüllt.
        /// False, wenn kein Platz ist.
        bool PlaceLoad(int index, float m);

        /// Drückt eine feuchte Ladung fest an: Die Zelle wird fester Boden mit Füllstand (loser Sand darin wird mit fest).
        /// Zum Bauen von Hüllen, Pfeilern und Dächern. False, wenn die Zelle voll oder ein fester Gegenstand ist.
        bool PressLoad(int index, float m);

        /// Löst das Korn in Zelle index (Erde oder loser Sand). Gibt false zurück, wenn dort nichts liegt.
        /// grainMoisture ist die Feuchte des Korns (die Ameise trägt sie mit). (C#: out float)
        bool TakeGrain(int index, float& grainMoisture);

        /// Legt ein loses Korn mit der Feuchte m in die leere Zelle index. False, wenn sie belegt ist.
        bool PlaceGrain(int index, float m);

        /// Nach dem Graben: Bleibt daneben ein einzelner Erdkrümel stehen (fast rundherum Luft),
        /// bricht er ab und wird zu losem Sand. (In C# private.)
        void LoosenCrumbs(int3 dug);
    };

    /// Bereich Sandphysik: der Erdblock (Körner-Raster mit Feuchte) und alles, was der Sand von selbst tut.
    /// Liest nichts von den Ameisen.
    ///
    /// Besitz: Settings ist ein Zeiger auf die Einstellungen des Aufrufers (wie die C#-Referenz); der Aufrufer
    /// muss sie am Leben halten, solange das SoilSystem benutzt wird. Speicher wird mit Dispose() freigegeben
    /// (kein Destruktor, NativeArray-Kopien teilen sich den Speicher wie in C#).
    /// Die in C# privaten Felder (moistureTmp, chunkWet, ..., p, seed) sind hier öffentlich (für Trace/Tests).
    class ANTSIM_API SoilSystem
    {
    public:
        /// So viele Ticks schaut die Physik nach einer Änderung in einem Chunk genauer hin.
        static constexpr int ActiveTicks = 40;

        SoilSettings* Settings = nullptr;
        GridInfo Grid;

        /// CellType je Zelle (Index über Grid.Index).
        NativeArray<byte> Cells;
        /// Feuchte 0..1 je Zelle (Luft = 0).
        NativeArray<float> Moisture;
        /// Höchste feste Zelle je Spalte (x + sizeX·z), wird alle 10 Ticks erneuert.
        NativeArray<int> HeightMap;
        /// Füllstand je Zelle in Ladungen (Vierteln): 0 = leer, CellFill::Full = voll. Feste Zellen sind voll.
        NativeArray<byte> Fill;
        /// Ursprüngliche Geländehöhe je Spalte (ändert sich nie).
        NativeArray<int> InitialHeight;
        /// Genaue Höhe des Startgeländes je Säule in Zellen (ungerundet, nur zum Zeichnen): solange eine Säule oben
        /// unberührt ist, legt SurfaceNetsJob die Oberfläche hierhin statt auf die 1-mm-Stufen. 0 = keine Angabe.
        NativeArray<float> StartSurface;
        /// 1 = Chunk muss neu gezeichnet werden (setzt die Darstellung wieder auf 0).
        NativeArray<byte> ChunkDirty;
        /// > 0 = in diesem Chunk ist gerade etwas in Bewegung.
        NativeArray<byte> ChunkActive;
        /// Je Chunk ein Bit pro Schicht (y): 1 = dort kann gerade etwas rutschen oder einbrechen.
        NativeArray<uint> ChunkLayers;
        /// Zähler, Index siehe SoilStat.
        NativeArray<int> Stats;

        /// Schutzbau draußen (x, Halbmesser², z), darunter gilt als draußen. Setzt Habitat jede Sekunde neu.
        float3 Shelter; // [nicht speichern]

        /// Höchste ursprüngliche Erdoberfläche (Zelle).
        int SoilTop = 0;

        // ---- in C# private ----
        NativeArray<float> moistureTmp; // [nicht speichern] vorgerechnete Feuchte, SaveGame::Load lässt sie neu rechnen
        NativeArray<byte> chunkWet;      // je Brick (8³ Zellen, SoilUtil.WetBrick): 1 = Feuchte beim nächsten Mal neu rechnen
        NativeArray<byte> chunkResult;   // Ergebnis des letzten Feuchte-Schritts je Brick
        NativeArray<byte> columnDirty;   // 1 = Höhenkarte dieser Spalte neu bestimmen
        NativeArray<uint> chunkAirLayers; // je Chunk: Schichten, in denen beim letzten Ansehen nichts zu tun war
        NativeArray<double> statSum; // [nicht speichern]
        int statPart = -1;           // [nicht speichern] zuletzt gemessener Teil, -1 = noch keiner
        SoilParams p;
        uint seed = 0;

        /// Schreibzugriff für die Ameisen (siehe SoilEdit). C#: Eigenschaft Edit.
        SoilEdit Edit() const
        {
            SoilEdit e;
            e.grid = Grid; e.activeTicks = ActiveTicks;
            e.cells = Cells; e.moisture = Moisture; e.chunkDirty = ChunkDirty; e.chunkActive = ChunkActive; e.chunkLayers = ChunkLayers;
            e.chunkWet = chunkWet; e.columnDirty = columnDirty; e.fill = Fill;
            return e;
        }

        /// s muss leben, solange das System benutzt wird (es wird nur der Zeiger gemerkt).
        void Init(SoilSettings* s, uint seed);

        /// Höhenkarte sofort neu berechnen (z. B. nach dem Aufbau).
        void UpdateHeightMapNow() { ScheduleHeightMap(true); }

        /// Höhenkarte erneuern – nur die Spalten, in denen sich seit dem letzten Mal etwas geändert hat (all = alle).
        /// (C#: JobHandle ScheduleHeightMap(JobHandle dependsOn, bool all = false))
        void ScheduleHeightMap(bool all = false);

        /// Ein Simulationsschritt der Sandphysik (läuft nach den Ameisen): Körner fallen und rutschen,
        /// Erde bricht ein, alle 100 Ticks gleicht sich die Feuchte aus. (C#: long tick, gibt JobHandle zurück)
        void ScheduleTick(int64_t tick, float tickSeconds);

        /// Leert eine Zelle beim Aufbau (z. B. Gründungskammer der Königin).
        void Carve(int3 c);
        /// Feuchtet eine Erdzelle an (Ameisen tragen Wasser in die Brutkammer).
        void Moisten(int3 c, float add);

        bool IsAir(int3 c) const { return Grid.InBounds(c) && Cells[Grid.Index(c)] == CellType::Air; }

        /// Alles neu zeichnen und die Physik überall genau hinsehen lassen.
        void MarkAllDirty();
        /// Raster wurde größer (zweites Terrarium): Felder umziehen.
        void Regrid(const GridInfo& from, const GridInfo& to);
        /// Fester Gegenstand (CellType::Solid) in Zelle c setzen oder wieder entfernen (dann Luft).
        /// Für die feste Umgebung (Schalen, Stängel). Sand in der Zelle wird dabei ersetzt.
        void SetSolid(int3 c, bool solid);
        /// SetSolid für alle Zellen von lo bis hi (einschließlich).
        void SetSolidBox(int3 lo, int3 hi, bool solid);

        // ---- Wasser (SoilWater.h) ----
        /// Je Zelle: 0 = keine Wasserquelle, sonst Feuchte-Sollwert × 255 (die Physik hält die Feuchte mindestens dort).
        NativeArray<byte> WaterSource;
        /// Je 4-mm-Block (SoilWater::ZoneIndex): 1 = Nasszone (gesättigt oder höchstens noDigDistance davor) – hier wird nicht gegraben.
        NativeArray<byte> WetZone;
        /// Je 4-mm-Block: 1 = enthält gesättigte Zelle.
        NativeArray<byte> SatBlock;
        /// Wasserquelle in allen Zellen von lo bis hi (einschließlich) mit Feuchte-Sollwert level (0..1) setzen;
        /// level <= 0 entfernt sie. Wirkt auf Erde und losen Sand, die dort liegen oder später hineinfallen.
        /// Der Pegel ist fest: nasser wird dort nichts (Überschuss fließt ab), trockener auch nicht.
        void SetWaterSource(int3 lo, int3 hi, float level);
        /// Feuchte Seite wie in einem Formicarium: Wasserquelle in einer width Zellen dicken Schicht an der Scheibe
        /// side (0 vorne -Z, 1 links -X, 2 hinten +Z, 3 rechts +X), über die ganze Höhe.
        void SetupWetSide(int side, int width, float level);
        /// Startet die Bodenfeuchte im eingeschwungenen Zustand: Wasser aus den Quellen gegen Versickern und
        /// Verdunstung an der Oberfläche (soil.evaporation). Ohne diesen Start bräuchte der Block Wochen Spielzeit,
        /// bis sich das Gefälle von der feuchten Seite einstellt. Rechnet über die Breite (x) und Höhe (y), gleich für alle z.
        void SettleMoisture();
        /// Nasszone an Zelle q (dort wird nicht gegraben)?
        bool InWetZone(int3 q) const { return SoilWater::InWetZone(Grid, WetZone, q); }
        /// Anzahl 4-mm-Blöcke in Nasszonen (Kennzahl).
        int WetZoneBlocks() const { return wetZoneCount.IsCreated() ? wetZoneCount[0] : 0; }
        /// Bodenfeuchte → Gewichtsprozent Wasser (Annahme saturationWater).
        float WaterPercent(float m) const { return Settings ? SoilWater::WaterPercent(m, Settings->saturationWater) : m * 25.0f; }
        /// Relative Luftfeuchte 0..1 in einem Hohlraum bei q (Annahme, siehe SoilWater::Humidity).
        float Humidity(int3 q) const { return SoilWater::Humidity(Grid, Cells, Moisture, q); }

        NativeArray<byte> sourceBrick;   // je Brick: 1 = enthält Wasserquellen
        NativeArray<byte> satChanged;    // je Brick: Sättigung hat sich geändert
        NativeArray<int> wetZoneCount;
        bool hasSources = false;

        /// Wie viele Bricks (8³ Zellen) der nächste Feuchte-Schritt rechnen muss (Rest ruht) – für Messungen.
        int MoistureBricksToCompute() const
        {
            int n = 0; for (int i = 0; i < chunkWet.Length(); i++) n += chunkWet[i] != 0 ? 1 : 0; return n;
        }

        /// Durchschnittliche Feuchte aller Bodenzellen. Der erste Aufruf misst alles, danach jeder Aufruf ein Achtel: alle Zellen
        /// auf einmal hielten das Bild bei 20 cm Erde viermal je Sekunde 4 ms an (PC-Runde 12). Läuft höchstens 8 Aufrufe nach.
        float AverageMoisture();

        /// Gießt Wasser auf die Erde um eine Spalte (x, z) herum.
        void WaterAt(int cx, int cz, int radius = 14, float amount = 0.6f);

        /// Trocknet den ganzen Boden stark aus – gut, um Einstürze zu beobachten.
        void DryOut();

        void Dispose();
        /// Einstellungen neu einlesen, ohne Neustart (Werte, die nur Größen festlegen, wirken erst bei Init).
        void RefreshParams();

        void Generate(); // in C# private
    };
}
