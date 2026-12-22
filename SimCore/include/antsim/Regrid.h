// Felder auf ein größeres Raster übertragen, wenn ein zweites Terrarium angesteckt wird (Connect.cpp).
// Koordinaten bleiben gleich, nur die Nummern im Array ändern sich (die Zeilen werden länger).
#pragma once
#include <vector>
#include "antsim/Native.h"
#include "antsim/SimTypes.h"

namespace AntSim
{
    struct Regrid
    {
        int3 from, to; // alte und neue Größe (Zellen, Blöcke ...)

        /// Beide Raster in Blöcken der Kantenlänge cell.
        static Regrid Blocks(const GridInfo& a, const GridInfo& b, int cell)
        {
            Regrid r; r.from = (a.size + cell - 1) / cell; r.to = (b.size + cell - 1) / cell; return r;
        }
        /// Je Spalte (x + Breite · z).
        static Regrid Columns(const GridInfo& a, const GridInfo& b)
        {
            Regrid r; r.from = int3(a.size.x, 1, a.size.z); r.to = int3(b.size.x, 1, b.size.z); return r;
        }
        int Count() const { return to.x * to.y * to.z; }
        int Index(int i) const
        {
            int x = i % from.x, t = i / from.x;
            return x + to.x * (t % from.y + to.y * (t / from.y));
        }
        template <typename T> void Move(NativeArray<T>& a, T empty = T()) const
        {
            if (!a.IsCreated()) return;
            NativeArray<T> b(Count());
            for (int i = 0; i < b.Length(); i++) b[i] = empty;
            for (int z = 0; z < from.z; z++)
            for (int y = 0; y < from.y; y++)
            for (int x = 0; x < from.x; x++) b[x + to.x * (y + to.y * z)] = a[x + from.x * (y + from.y * z)];
            a.Dispose();
            a = b;
        }
        /// Liste von Nummern (Warteschlange einer Wegsuche).
        void Numbers(std::vector<int>& q) const { for (int& i : q) if (i >= 0) i = Index(i); }
    };
}
