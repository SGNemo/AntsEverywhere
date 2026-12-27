# UeSyntaxCheck

Probe-Prüfung des Spielmoduls AntsEverywhere ohne Unreal (Cloud). `./check.sh` lässt clang -fsyntax-only über alle .cpp laufen,
mit groben Ersatz-Headern für Unreal und dem echten SimCore.

Fängt: falsche SimCore-Namen, Typen und Signaturen, Namensverdeckung (MSVC C4456–C4459, in Unreal ein Fehler), SimCore-Dateien,
die im Unreal-Modus nicht kompilieren.

Prüft auch, ob jede SimCore/src/*.cpp als SC_*.cpp im Modul steht (sonst Linkerfehler, so passiert bei PR 139).

Meldet mit dll_konstanten.py mehrere statische Mitglieder in einer Deklaration (`static constexpr int A = 1, B = 2;`) in Klassen mit
`..._API`: Windows bricht dort mit C2487 ab (so passiert bei PR 479), Linux nicht.

Meldet mit std_includes.py Header im Spielmodul, die etwa std::vector benutzen, aber `#include <vector>` vergessen: Windows bricht dort
mit C2039 ab (so passiert bei PR 507), Linux nicht.

Fängt NICHT: Fehler in Unreal-APIs (fast alles Unreal ist der Allestyp `UEAny`), UHT (UPROPERTY/UCLASS), MSVC-Eigenheiten
(UE_LOG unter if/else ohne Klammern, C3878), Linker, Laufzeit.

Bekanntes Rauschen (Stand 21.12.): Slate-Ausdrücke in AntPlayerController.cpp (unäres `+`, Lambda-Rückgabetypen),
mehrdeutige Umwandlungen `float += UEAny` / `FName(UEAny)`, `WasInputKeyJustPressed`, AntTerrarium.cpp:599 (Init-Capture `List`,
baut unter MSVC). Neue Meldungen außerhalb davon ansehen. Fehlt ein Unreal-Methodenname: in `ue_stub_base.h` bei UEAny ergänzen.
