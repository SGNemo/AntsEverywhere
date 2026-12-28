// Begegnung auf der Straße: Zwei Ameisen, die einander entgegenkommen, tippen sich mit den Fühlern an und halten dabei beide
// kurz an. Zahlen von Lasius niger auf Brücken (Dussutour, Deneubourg, Fourcassié 2005, J Exp Biol 208:2903): Zeitverlust je
// Kontakt 0,43 s (3 mm breit) und 0,48 s (10 mm); Chance auf Kontakt je Begegnung 0,68 (3 mm) und 0,36 (10 mm); beladene und
// leere Tiere verhalten sich gleich. Dass beide halten, folgt aus dem mittleren Zeitverlust je Tier, wörtlich steht es dort nicht.
#pragma once
#include "antsim/AntSettings.h"
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include <vector>

namespace AntSim
{
    struct AntGait;
    struct AntFood;

    class ANTSIM_API Encounters
    {
    public:
        static constexpr int Reach = 4;     // so nah (Zellen) berühren sich zwei Fühlerpaare
        static constexpr int Slots = 4;     // so viele letzte Partnerinnen merkt sich ein Tier (je Begegnung wird einmal gewürfelt)
        static constexpr float Forget = 4;  // s, danach zählt dieselbe Partnerin als neue Begegnung
        static constexpr int WideCells = 6; // so weit zu jeder Seite wird die Breite gemessen

        /// Restdauer des Halts je Ameise (s), 0 = kein Kontakt. Geschrieben je Tick vor dem Gang.
        std::vector<float> Hold;
        /// Mit wem (Ameise, -1 = niemand), gilt solange Hold läuft. Nur für die Darstellung.
        std::vector<int> Mate; // [nicht speichern]
        /// Zähler für Messungen: Begegnungen und davon mit Kontakt, schmal (bis 3 mm) und breit (ab 10 mm).
        long long Met[2] = {}, Touched[2] = {};

        /// Wer nach Gang und Zustand läuft, in Reihenfolge der Nummern. Vor Tick, darf neben dem Stoffwechsel laufen.
        void Collect(const NativeArray<Ant>& ants, const NativeArray<AntGait>& gait);
        /// time = Summe der Takte in s. Ein Faden, Reihenfolge nach Nummer: gleicher Seed, gleiches Ergebnis.
        void Tick(float dt, float hold, const GridInfo& grid, const CrowdGrid& cg, const NativeArray<Ant>& ants,
                  const NativeArray<AntFood>& food, const NativeArray<byte>& cells, const NativeArray<int>& heightMap, const NativeArray<int>& initialHeight, uint seed);
        /// Chance auf Kontakt je Breite (mm): 0,68 bis 3 mm, 0,36 ab 10 mm, dazwischen gerade.
        static float Chance(float widthMm);
        /// Freie Zellen quer zur Laufrichtung (senkrechter Schacht: die schmalere Seite).
        static int Width(const GridInfo& g, const NativeArray<byte>& cells, int3 c, float3 dir);

    private:
        friend struct SaveAccess; // Spielstand (SaveGame.cpp)
        struct Last { int who[Slots]; double at[Slots]; };
        std::vector<Last> last;
        std::vector<int> head, next, used; // [nicht speichern]
        std::vector<int> walkers;          // [nicht speichern] wer gerade läuft
        std::vector<int> moving;           // [nicht speichern] aus Collect
        std::vector<uint64_t> busy;        // [nicht speichern] ein Bit je Feld mit Laufenden: passt in den schnellen Speicher, head nicht
        double now = 0; // double: als float bliebe die Uhr nach 1 Mio. s stehen, dann gälte jede Partnerin für immer als bekannt
        uint tick = 0;
    };

    /// Neigung: Lasius niger läuft bei 60° rund dreimal langsamer als in der Ebene, hinauf wie hinab (Khuong 2013, PLoS ONE
    /// 8:e76531). Werte dazwischen stehen nur im Bild: hier gleichmäßig fallend (Annahme), steiler als 60° wie 60° (Annahme).
    struct ANTSIM_API Slope
    {
        /// Tempo-Faktor (steep = Faktor ab 60°). Im Nest und in engen Gängen: 1 am Boden, wall sonst.
        static float Factor(const GridInfo& g, const NativeArray<byte>& cells, const NativeArray<int>& heightMap, int3 c, bool outside, float steep, float wall);
    };
}
