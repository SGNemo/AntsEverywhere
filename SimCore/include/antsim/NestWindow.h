// Öffnung vor dem Nest ("Nestlicht"): Von der Kameraseite aus wird genau so viel Erde weggelassen, dass man in jede
// Kammer hineinsieht. Das Nest selbst und die Simulation bleiben unverändert, es betrifft nur das Bild.
//
// Je Spalte der Scheibe (U quer, Y hoch) steht in Open, wie viele Zellen ab der Scheibe leer gezeichnet werden: eine
// Grube, nach oben offen,
// deren Wand mitten durch die Kammern geht. Der Boden jeder Kammer bleibt als Absatz stehen, damit keine Ameise in der Luft
// hängt. Tiere in abgestochenen Gängen davor zeichnet das Bild nicht (CutInfo::IsCut).
#pragma once
#include "antsim/Api.h"
#include "antsim/SimTypes.h"
#include "antsim/Native.h"
#include <vector>

namespace AntSim
{
    class Habitat;

    /// Bodenspalten (x + sizeX * z), die beim Öffnen stehen bleiben: Bach mit Ufer, Läusepflanze und Schalen mit Flüssigkeit
    ANTSIM_API std::vector<char> NestKeep(const Habitat& habitat, const GridInfo& grid);

    /// Kamerafahrt ans geöffnete Nest: worauf sie blickt, wie steil und wie viel von den Kammern dabei wirklich zu sehen ist.
    struct NestView
    {
        float3 lo, hi;       // Kasten um die gezeigten Kammern (cm, Simulation)
        float down = 36.0f;  // Blick nach unten (Grad)
        float turn = 0.0f;   // Kamera seitlich herumgerückt (Grad, + = zur nächsten Seite 0>1>2>3), wenn Bach oder Pflanze davor stehen
        float seen = 0.0f;   // 0..1: Anteil der Proben auf den Kammerböden mit freier Sicht zur Kamera
        bool any = false;
    };

    struct ANTSIM_API NestWindow
    {
        /// Eine aufgeschnittene Kammer: Spalten u0..u1, Zeilen y0..y1, depth = Tiefe der Wand hinter ihrer vorderen Hälfte (Zellen)
        struct Room { int u0, u1, y0, y1; float depth; };
        std::vector<int3> Young; // Königin und Brut, die auf stehen gebliebenem Boden zu sehen sind (Zellen)
        std::vector<Room> Rooms; // die wichtigste zuerst

        /// Tiefe ab der Scheibe, die weggelassen wird, in 1/CutInfo::OpenUnit Zelle: Open[u + y * U]. Leer = keine Öffnung.
        std::vector<short> Open;
        int U = 0, Y = 0, Side = 0;
        int For = 0;          // Seite, von der der Spieler schaut. Liegt dort der Bach davor, ist Side eine andere.
        NestView View;        // dazu die Kamera
        int Lowest = 0;       // tiefste Nestzelle (y), fürs Ausrichten der Kamera
        int NestColumns = 0;  // Spalten mit Nest; 0 = nichts zu öffnen

        /// Rechnet die Öffnung neu. side wie CutInfo (0 vorne, 1 links, 2 hinten, 3 rechts). steep = wie steil die
        /// Grube am Rand ausläuft (kleiner = breiter offen), heart = Zelle der Königin: ihre Kammer hat Vorrang.
        /// keep = 1 je Bodenspalte (x + sizeX * z), die nicht abgestochen werden darf (Bach, Pflanze),
        /// brood = Zellen der Brut: Kammern damit gehen anderen vor, amount 0..1 blendet die Öffnung auf. relief = wie weit die Bruchfläche je Spalte
        /// vorsteht (Zellen, U * Y Werte, leer = nur Rauschen), damit sie zu einem Foto der Erde passt.
        void Build(const GridInfo& grid, const NativeArray<byte>& cells, const NativeArray<int>& initialHeight,
                   const NativeArray<ushort>& distOut, int side, float steep = 1.3f, float amount = 1.0f, const std::vector<float>* relief = nullptr,
                   const int3* heart = nullptr, const std::vector<char>* keep = nullptr,
                   const std::vector<int3>* brood = nullptr);

        /// Kamera auf der Seite from für diese (ganz offene) Grube
        NestView Look(const GridInfo& grid, const NativeArray<byte>& cells, const NativeArray<int>& initialHeight, int from) const;

        /// Welche Seite gehört geöffnet, wenn der Spieler von from schaut? Meist dieselbe. Versperren dort Bach oder Schalen die Sicht
        /// (ihre Erde bleibt stehen), die Seite, in deren Grube man von from aus am besten hineinsieht.
        static int BestSide(const GridInfo& grid, const NativeArray<byte>& cells, const NativeArray<int>& initialHeight,
                            const NativeArray<ushort>& distOut, int from, const int3* heart, const std::vector<char>* keep,
                            const std::vector<int3>* brood, NestView& view);

        /// Trägt die Öffnung in einen Schnitt ein. Das Fenster muss leben, solange der Schnitt benutzt wird.
        void Apply(CutInfo& cut) const
        {
            cut.open = NestColumns > 0 ? Open.data() : nullptr;
            cut.openU = U;
            if (cut.open) cut.side = Side;
        }

        /// Setzt dirty[Chunk] = 1 für jeden Bereich, dessen Bild sich gegenüber o ändert (mit Rand für die Glättung).
        void MarkChanged(const NestWindow& o, const GridInfo& grid, NativeArray<byte> dirty) const;
    };

    /// 0..1: Liegt dieser Punkt der Erdoberfläche (Normale n zeigt in die Luft) an einem Gang oder einer Kammer? 0 = frisch
    /// gebrochene Erde der Öffnung oder die Oberfläche draußen. Nestwände sind feucht und dunkler als der Bruch.
    ANTSIM_API float RoomWall(const GridInfo& grid, const NativeArray<byte>& cells, const NativeArray<int>& initialHeight, float3 p, float3 n);
}
