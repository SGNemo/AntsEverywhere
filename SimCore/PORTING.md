# SimCore – Regeln für den C++-Kern

> **Ab 21.12.2026: SimCore (C++) ist die Quelle der Simulation.** Der C#-Kern (jetzt `Tools/ColonyLab/CsCore`, Unity-Projekt gelöscht) ist
> eingefroren (Stand bitgleich zu SimCore, Prüfsumme `475171CA1009D2E3` bei `run --hours 1 --seed 1`).
> Neue Regeln für Sand, Verhalten, Laufen usw. nur noch hier in C++ einbauen.
> - Testen: `Tools/ColonyLab/colonylab.sh run ...` rechnet jetzt standardmäßig mit SimCore (`--engine cpp`),
>   Bilder/Kennzahlen/Befunde wie gewohnt. `--engine cs` = alter C#-Kern (nur zum Vergleich).
> - Neue Einstellungsfelder: nach dem Ändern von `*Settings.h` `python3 SimCore/tools/gen_settings.py` laufen lassen
>   (sonst kennt `--set` sie nicht), neue `.cpp`-Dateien: `python3 SimCore/tools/sync_unreal.py` (Unreal-Modul).
> - Neue NativeArray-Felder, die ColonyLab für Bilder braucht: in `Tools/ColonyLab/Src/CppEngine.cs` werden alle
>   öffentlichen NativeArray-Felder per Name kopiert; im C#-Kern muss das Feld mit gleichem Namen existieren.
> - `export` und `motion` rechnen ebenfalls mit SimCore (Körper und Beine über `antsim_bodies`/`antsim_rig`).


SimCore ist die Simulation (Boden, Ameisen, Laufen, Futter) in C++ **ohne Unreal- und ohne Unity-Abhängigkeit**.
Sie wird in der Cloud mit CMake gebaut und getestet und im Unreal-Projekt als Modul `AntSimCore` eingebunden.
Bis zum Gleichstand war der C#-Kern (früher `Assets/AntSim/Runtime`, jetzt `Tools/ColonyLab/CsCore`) die Vorlage: der C++-Kern muss mit gleichem Seed
und gleichen Einstellungen **Bit für Bit** dasselbe rechnen (Prüfung: `SimCore/compare.sh`).

## Übersetzungsregeln C# → C++

**Namen und Aufbau 1:1 übernehmen.** Namespace `AntSim`. Jede Klasse, jedes Struct, jedes Feld, jede Methode und
jede Konstante behält genau ihren C#-Namen (auch Groß/Kleinschreibung), damit andere Dateien sie ohne Rückfrage
benutzen können. Kommentare (deutsch) mit übernehmen, gekürzt ist ok.

| C# | C++ |
|---|---|
| `float3`, `int3`, `uint2`, `float4`, `math.*`, `noise.cnoise`, `Random` | gleichnamig aus `antsim/umath.h` (`math::sin`, `math::hash`, ...) |
| `math.PI` | `math::PI_F` (der Name `PI` ist in Unreal ein Makro) |
| `float.MaxValue`, `int.MaxValue`, `int.MinValue` | `math::FLOAT_MAX`, `math::INT_MAX_`, `math::INT_MIN_` |
| `v.xyz`, `v.xz`, `v.yzx` (lesen) | `v.xyz()`, `v.xz()`, `v.yzx()` |
| `v.xyz = w` (float4) | `v.set_xyz(w)` |
| `float3.zero`, `int3.zero` | `float3::zero()` bzw. `float3()` |
| `new float3(1)` (alle gleich) | `float3(1.0f)` |
| `(int3)f`, `(float3)i` | `int3(f)`, `float3(i)` (int3 → float3 geht auch implizit) |
| `a == b` bei Vektoren (liefert bool3) | genauso, also immer in `math::any(...)`/`math::all(...)` |
| `NativeArray<T>` | `NativeArray<T>` aus `antsim/Native.h` (Kopien teilen sich den Speicher, wie in C#). `.Length` → `.Length()`, `.IsCreated` → `.IsCreated()`, `new NativeArray<T>(n, Allocator.Persistent)` → `NativeArray<T>(n)` (genullt), `Dispose()` gleich |
| `T[]`, `List<T>` | `std::vector<T>` |
| `struct X : IJob { void Execute() }` | `struct X { ...Felder...; void Execute(); }`, Aufruf `Schedule(job, "X")` |
| `struct X : IJobParallelFor { void Execute(int i) }` | `struct X { ...; void Execute(int i); }`, Aufruf `ScheduleParallel(job, n, batch, "X")` |
| `JobHandle`, `.Complete()`, `[BurstCompile]`, `[ReadOnly]` | weglassen (alles läuft synchron; Rückgabewerte `JobHandle` → `void`) |
| `class Foo` (Referenztyp, z. B. Einstellungen) | `struct Foo` mit öffentlichen Feldern + Standardwerten; wer ihn nur benutzt, hält `Foo*` (kann `nullptr` sein wie `null`) |
| `sealed class XSystem : IDisposable` | `class XSystem` mit `Dispose()`; Besitzer hält sie als Wert-Member |
| Eigenschaft `{ get; private set; }` | öffentliches Feld gleichen Namens |
| berechnete Eigenschaft `X => ...` | Methode `X()` |
| `static class Util { static ... }` | `namespace`-freie `struct Util { static ... }` oder `namespace Util` – inline im Header |
| `const`/`static readonly` | `static constexpr` bzw. `static const` |
| `out`/`ref`/`in` Parameter | Referenz `T&` (bei `in`: `const T&`) |
| `enum NestStart : byte` | `enum class NestStart : unsigned char` |
| `[Serializable]`, `[Header]`, `[Range]`, `[Tooltip]` | weglassen (Werte bleiben gleich) |

**Rechenregeln (für bitgleiche Ergebnisse):**
- Reihenfolge der Rechenschritte und Literale exakt übernehmen. `0.5f` bleibt float, `0.5` bleibt double
  (C# rechnet `float * 0.5` in double, C++ auch).
- Keine Zusammenfassungen, kein "Vereinfachen", keine anderen Funktionen (z. B. nicht `std::min` statt `math::min`,
  nicht `sqrtf` statt `math::sqrt`): `math::min/max` behandeln NaN wie Unity.
- `System.Math.X(double)` → `std::X(double)`; `Math.Round(double)` → `std::nearbyint` (Banker's Rounding);
  `Math.Clamp/Max/Min` → `math::clamp/max/min` mit gleichen Typen.
- Ganzzahl-Division/Modulo wie in C# (gleich in C++). Überläufe: wir bauen mit `-fwrapv`.
- Reihenfolge der Zufallszahlen exakt beibehalten. Vorsicht bei Ausdrücken mit mehreren `rng.NextFloat()`:
  C# wertet Argumente/Operanden **von links nach rechts** aus, C++ nicht garantiert! Jeden Aufruf vorher in eine
  eigene Variable ziehen, wenn mehr als ein Zufallsaufruf (oder ein Aufruf mit Seiteneffekt) in einem Ausdruck steht.
  Ausnahme: geschweifte Klammern `float3{rng.NextFloat(), rng.NextFloat(), rng.NextFloat()}` werten in C++ links nach rechts aus.
- Structs: alle Felder mit `{}`/Standardwert initialisieren (C# nullt `new T()`/`default`).
- Keine Exceptions, kein RTTI, keine globalen Variablen mit Zustand (Unreal baut ohne Exceptions).
- Exportierte Klassen (`struct ANTSIM_API X`, siehe `Api.h`): jede `static constexpr`-Konstante in eine eigene Zeile
  (`static constexpr int A = 0, B = 1;` ergibt unter MSVC/dllimport Fehler C2487). Neue Klassen mit Code in .cpp
  bekommen `ANTSIM_API`, neue freie Funktionen ebenso.
- Bezeichner, die in Unreal Makros sind, vermeiden: `PI`, `check`, `verify`, `ensure`, `TEXT`, `UNLIKELY`, `min`, `max` als Makro (wir nutzen `math::min`).

## Dateien

- `include/antsim/<Name>.h` + `src/<Name>.cpp` je C#-Datei (Jobs-Implementierung in .cpp, kleine Helfer inline im Header).
- `include/antsim/umath.h` Mathe, `include/antsim/Native.h` NativeArray + Jobs.
- `cli/` Werkzeug `antsim` (Trace für den Vergleich, später mehr).

## Bauen und prüfen

```
cmake -S SimCore -B SimCore/build -DCMAKE_BUILD_TYPE=Release && cmake --build SimCore/build -j
SimCore/compare.sh --small --seed 1 --ticks 2000 --every 100   # C# gegen C++, erste Abweichung je Array
```
