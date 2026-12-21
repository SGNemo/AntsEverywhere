// C-Schnittstelle des Kerns als gemeinsame Bibliothek (libantsimc), damit ColonyLab (C#) den C++-Kern
// rechnen lassen und seine Auswertung/Bilder unverändert nutzen kann (colonylab ... --engine cpp).
#include "antsim/SimWorld.h"
#include "antsim/AntRig.h"
#include "antsim/SettingsTable.h"
#include "antsim/ColonyMetrics.h"
#include <cstring>
#include <string>

using namespace AntSim;

#if defined(_WIN32)
#define ANTSIM_API extern "C" __declspec(dllexport)
#else
#define ANTSIM_API extern "C" __attribute__((visibility("default")))
#endif

namespace
{
    struct Handle
    {
        SoilSettings soil;
        AntSettings ants;
        MotionSettings motion;
        SimWorld world;
        AntRigSystem rig;
        ~Handle() { rig.Dispose(); world.Dispose(); }
    };

    template <typename T>
    int Out(const NativeArray<T>& a, void** ptr, int* length, int* elemSize)
    {
        *ptr = a.data;
        *length = a.length;
        *elemSize = (int)sizeof(T);
        return 1;
    }
}

ANTSIM_API void* antsim_create() { return new Handle(); }
ANTSIM_API void antsim_destroy(void* h) { delete (Handle*)h; }
ANTSIM_API void antsim_parallel(int on) { Jobs::Parallel = on != 0; }

/// Einstellung setzen (vor antsim_init). Rückgabe 0 = unbekannter Name.
ANTSIM_API int antsim_set(void* hp, const char* key, const char* value)
{
    auto* h = (Handle*)hp;
    std::string err;
    return ApplySetting(h->soil, h->ants, h->motion, key, value, err) ? 1 : 0;
}

/// Einstellung als Text lesen (gleiche Schlüssel wie antsim_set). Rückgabe 0 = unbekannter Name.
ANTSIM_API int antsim_get(void* hp, const char* key, char* buf, int len)
{
    auto* h = (Handle*)hp;
    std::string out, err;
    if (!GetSetting(h->soil, h->ants, h->motion, key, out, err)) return 0;
    if (len > 0) { std::strncpy(buf, out.c_str(), (size_t)len - 1); buf[len - 1] = 0; }
    return 1;
}

/// Kennzahlen (ColonyMetrics) als Text "name=wert" je Zeile. Rückgabe: nötige Länge mit Nullbyte (Puffer zu klein = größer).
ANTSIM_API int antsim_metrics(void* hp, char* buf, int len)
{
    std::string s = ColonyMetricsText(((Handle*)hp)->world);
    if (len > 0) { std::strncpy(buf, s.c_str(), (size_t)len - 1); buf[len - 1] = 0; }
    return (int)s.size() + 1;
}

ANTSIM_API void antsim_init(void* hp, unsigned int seed)
{
    auto* h = (Handle*)hp;
    h->world.Init(&h->soil, &h->ants, seed, &h->motion);
}

ANTSIM_API void antsim_step(void* hp, int ticks) { ((Handle*)hp)->world.Step(ticks); }
ANTSIM_API long long antsim_tick(void* hp) { return ((Handle*)hp)->world.Tick; }
/// Körper/Beine einen Bildschritt weiterrechnen (wie Motion.ScheduleBodies im Spiel).
ANTSIM_API void antsim_bodies(void* hp, float dt)
{
    auto* h = (Handle*)hp;
    h->world.Motion.ScheduleBodies(dt, &h->world.Ants, &h->world.Soil);
}
/// Bein-/Gelenk-Rig für alle Ameisen: Detailstufe setzen (1 = voll) und rechnen.
ANTSIM_API void antsim_rig(void* hp, int detail)
{
    auto* h = (Handle*)hp;
    h->rig.Ensure(h->world.Ants.Ants.Length());
    if (detail >= 0) for (int i = 0; i < h->rig.Detail.Length(); i++) h->rig.Detail[i] = (byte)detail;
    h->rig.Schedule(&h->world.Motion, &h->world.Ants, &h->world.Soil);
}
ANTSIM_API int antsim_soil_top(void* hp) { return ((Handle*)hp)->world.Soil.SoilTop; }

/// Zeiger auf ein Zustands-Array, Namen wie in "colonylab trace" (z. B. "Soil.Cells"). 0 = unbekannt.
ANTSIM_API int antsim_array(void* hp, const char* name, void** ptr, int* length, int* elemSize)
{
    SimWorld& w = ((Handle*)hp)->world;
    std::string n = name;
#define A(part, obj, field) if (n == part "." #field) return Out(obj.field, ptr, length, elemSize);
    A("Soil", w.Soil, Cells) A("Soil", w.Soil, Moisture) A("Soil", w.Soil, HeightMap) A("Soil", w.Soil, InitialHeight)
    A("Soil", w.Soil, ChunkDirty) A("Soil", w.Soil, ChunkActive) A("Soil", w.Soil, ChunkLayers) A("Soil", w.Soil, Stats)
    A("Ants", w.Ants, Ants) A("Ants", w.Ants, BroodItems) A("Ants", w.Ants, DigPher) A("Ants", w.Ants, TrailPher)
    A("Ants", w.Ants, BuildPher) A("Ants", w.Ants, Chambers) A("Ants", w.Ants, ChamberShape) A("Ants", w.Ants, ChamberInfo)
    A("Ants", w.Ants, DistOut) A("Ants", w.Ants, DistRest) A("Ants", w.Ants, DistBrood) A("Ants", w.Ants, DistPupa)
    A("Ants", w.Ants, ExitMark) A("Ants", w.Ants, Crowd) A("Ants", w.Ants, Stats) A("Ants", w.Ants, GaitSpeed)
    A("Ants", w.Ants, FoodTrail) A("Ants", w.Ants, Recruit) A("Ants", w.Ants, Food) A("Ants", w.Ants, FoodSources)
    A("Ants", w.Ants, TaskCount)
    A("Motion", w.Motion, Gait) A("Motion", w.Motion, Speed) A("Motion", w.Motion, Bodies)
    AntRigSystem& r = ((Handle*)hp)->rig;
    A("Rig", r, Legs) A("Rig", r, Joints) A("Rig", r, Detail)
    A("Food", w.Motion.Food, Food) A("Food", w.Motion.Food, LarvaFood) A("Food", w.Motion.Food, Sources) A("Food", w.Motion.Food, Stats)
    A("Habitat", w.Habitat, Items) A("Habitat", w.Habitat, Aphids) A("Habitat", w.Habitat, PreyItems) A("Habitat", w.Habitat, Liquid) A("Habitat", w.Habitat, Heat) A("Habitat", w.Habitat, Stats)
#undef A
    return 0;
}
