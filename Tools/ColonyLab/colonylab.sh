#!/usr/bin/env bash
# ColonyLab starten: baut nur, wenn sich Quellen geändert haben, und ruft das Programm mit allen Argumenten auf.
# Beispiel: Tools/ColonyLab/colonylab.sh run --hours 4 --seed 7
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
[ -d "$DIR/.deps/Unity.Mathematics" ] && command -v dotnet >/dev/null || "$DIR/setup.sh"
DLL="$DIR/bin/Release/net8.0/ColonyLab.dll"
if [ ! -f "$DLL" ] || [ -n "$(find "$DIR/Src" "$DIR/Stubs" "$DIR/ColonyLab.csproj" "$DIR/../../Assets/AntSim/Runtime" -newer "$DLL" \( -name '*.cs' -o -name '*.csproj' \) -print -quit)" ]; then
  if ! out=$(dotnet build "$DIR/ColonyLab.csproj" -c Release -nologo -v q 2>&1); then echo "$out" >&2; exit 1; fi
fi
# C++-Kern (SimCore) bauen (Standard; --engine cs = alter C#-Kern) (cmake baut nur Geändertes)
if [[ " $* " != *" --engine cs "* ]]; then
  SC="$DIR/../../SimCore"
  [ -f "$SC/build/CMakeCache.txt" ] || cmake -S "$SC" -B "$SC/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
  if ! out=$(cmake --build "$SC/build" -j --target antsimc 2>&1); then echo "$out" >&2; exit 1; fi
fi
exec dotnet "$DLL" "$@"
