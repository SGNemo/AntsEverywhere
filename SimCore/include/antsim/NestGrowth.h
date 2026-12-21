// Nest beim Vorspulen mitwachsen lassen: gräbt Gänge und Kammern bis zum Zielvolumen der Kolonie und legt den Aushub
// draußen ab. Ohne Ameisen und ohne Zeit, aber mit denselben Regeln (Kammerformen, Abstände, Tiefe, Grab-Stopp).
#pragma once
#include "antsim/SoilSystem.h"

namespace AntSim
{
    class SimWorld;

    struct ANTSIM_API NestGrowth
    {
        int Dug = 0;       // ausgeräumte Zellen
        int Placed = 0;    // draußen abgelegte Zellen (= Dug, solange draußen Platz ist)
        int Rooms = 0;     // neue Kammern

        /// Nest für workers Arbeiterinnen passend machen. Verkleinert nie.
        void Grow(SimWorld& w, int workers, Random& rng);
        /// Freie Bodenzelle in Kammer k (für Tiere, die nach dem Vorspulen gesetzt werden).
        static int3 FloorIn(const SimWorld& w, int k, Random& rng);

    private:
        float spoilPhase = 0.0f; // Vorzugsrichtung der Aushubhaufen
        bool Take(SimWorld& w, int3 q);
        bool Spoil(SimWorld& w, float moisture, Random& rng);
        int DigRoom(SimWorld& w, int k);
        bool DigTunnel(SimWorld& w, int3 from, int3 to, Random& rng);
        static bool CanDig(const SimWorld& w, int3 q);
        static int Volume(const SimWorld& w);
    };
}
