#!/usr/bin/env bash
# Probe-Prüfung des Unreal-Spielmoduls ohne Unreal: clang -fsyntax-only mit groben Ersatz-Headern (ue_stub*.h, inc/)
# gegen das echte SimCore. Findet falsche SimCore-Feldnamen, Typen, Signaturen und Namensverdeckung (C4456-C4459).
# Unreal-APIs selbst prüft es NICHT (fast alles ist ein Allestyp UEAny). Aufruf: Tools/UeSyntaxCheck/check.sh [datei.cpp ...]
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
M="$repo/Unreal/AntsEverywhere/Source/AntsEverywhere"
cd "$M"
files=("$@"); [ ${#files[@]} -eq 0 ] && mapfile -t files < <(find Private -name "*.cpp" | grep -v /Core/ | sort)
for f in "${files[@]}"; do
  echo "=== $f"
  clang++ -std=c++20 -fsyntax-only -ferror-limit=0 -Wno-everything -Wshadow-all -Werror=shadow-all \
    -I"$here" -I"$here/inc" -I"$M/Public" -I"$M/Private" -I"$M/Private/Ants" -I"$M/Public/Ants" -I"$M/Private/Ants/Core" \
    -I"$repo/SimCore/include" "$f" 2>&1 | grep -E "error:"
done
echo "=== Ants/Core (ohne Unreal)"
for f in Private/Ants/Core/*.cpp; do clang++ -std=c++20 -fsyntax-only -Wshadow-all -I"$repo/SimCore/include" "$f" 2>&1 | grep -E "error|warning"; done
echo "=== SimCore im Unreal-Modus (ANTSIMCORE_API gesetzt)"
for f in "$repo"/SimCore/src/*.cpp; do clang++ -std=c++20 -fsyntax-only -Wno-everything -DANTSIMCORE_API= -I"$here/inc" -I"$here" -I"$repo/SimCore/include" "$f" 2>&1 | grep error; done
