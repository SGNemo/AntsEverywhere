#!/usr/bin/env bash
# Probe-Prüfung des Unreal-Spielmoduls ohne Unreal: clang -fsyntax-only mit groben Ersatz-Headern (ue_stub*.h, inc/)
# gegen das echte SimCore. Findet falsche SimCore-Feldnamen, Typen, Signaturen und Namensverdeckung (C4456-C4459).
# Unreal-APIs selbst prüft es NICHT (fast alles ist ein Allestyp UEAny). Aufruf: Tools/UeSyntaxCheck/check.sh [datei.cpp ...]
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
M="$repo/Unreal/AntsEverywhere/Source/AntsEverywhere"
cd "$M"
files=("$@"); [ ${#files[@]} -eq 0 ] && mapfile -t files < <(find Private -name "*.cpp" | grep -v -e /Core/ -e /Deko/ | sort)
jobs="$(nproc)"
# Wie unter Windows: ohne die Zusatztypen der Linux-Bibliothek (ushort, uint, M_PI). Was Linux stillschweigend mitbringt,
# bricht dort den Bau ab. Meldungen aus /usr kommen nur von diesem Schalter und zählen nicht.
WIN="-U_GNU_SOURCE -D_POSIX_C_SOURCE=200809L"
export here repo M WIN
ue() { local o; o="$(clang++ $WIN -std=c++20 -fsyntax-only -ferror-limit=0 -Wno-everything -Wshadow-all -Werror=shadow-all \
    -I"$here" -I"$here/inc" -I"$M/Public" -I"$M/Private" -I"$M/Private/Ants" -I"$M/Public/Ants" -I"$M/Private/Ants/Core" \
    -I"$repo/SimCore/include" "$1" 2>&1 | grep -E "error:" | grep -v "^/usr/")"; printf '=== %s\n%s\n' "$1" "$o"; }
core() { clang++ $WIN -std=c++20 -fsyntax-only -Wshadow-all -I"$M/Private" -I"$repo/SimCore/include" "$1" 2>&1 | grep -E "error:|warning:" | grep -v "^/usr/"; true; }
sim() { clang++ $WIN -std=c++20 -fsyntax-only -Wno-everything -DANTSIMCORE_API= -I"$here/inc" -I"$here" -I"$repo/SimCore/include" "$1" 2>&1 | grep error: | grep -v "^/usr/"; true; }
export -f ue core sim
printf '%s\0' "${files[@]}" | xargs -0 -P "$jobs" -I{} bash -c 'ue "$1"' _ {}
echo "=== Verdeckte Namen: Variablen, die es nicht gibt, die aber so heißen wie ein Mitglied des Allestyps (Beispiel: Tri)"
ohne="$(mktemp -d)"; cp -r "$here/." "$ohne"
sed -i -E '/^[[:space:]]+static UEAny [A-Za-z_0-9]+;/d' "$ohne/ue_stub_base.h"
# Diese Namen erbt der Code wirklich von Unreal, "Parts" ist nur die Folge von TInlineComponentArray
echt="[HV]Align_[A-Za-z]+|ChildSlot|RootComponent|Primary(Actor|Component)Tick|TInlineComponentArray|Parts|bShowMouseCursor|bEnableClickEvents|PlayerControllerClass|DefaultPawnClass"
printf '%s\0' "${files[@]}" | here="$ohne" xargs -0 -P "$jobs" -I{} bash -c 'ue "$1"' _ {} | grep "undeclared identifier" | grep -vE "identifier '($echt)'" | sort -u
rm -r "$ohne"
echo "=== Ants/Core und Intro/Core (ohne Unreal)"
printf '%s\0' Private/Ants/Core/*.cpp Private/Deko/*.cpp Private/Intro/Core/*.cpp Private/Ton/Core/*.cpp | xargs -0 -P "$jobs" -I{} bash -c 'core "$1"' _ {}
echo "=== SimCore im Unreal-Modus (ANTSIMCORE_API gesetzt)"
printf '%s\0' "$repo"/SimCore/src/*.cpp | xargs -0 -P "$jobs" -I{} bash -c 'sim "$1"' _ {}
echo "=== SimCore-Header einzeln (jeder muss alles einbinden, was er braucht)"
printf '%s\0' "$repo"/SimCore/include/antsim/*.h | xargs -0 -P "$jobs" -I{} bash -c 'sim "$1"' _ {}
echo "=== SC_-Dateien: jede SimCore/src/*.cpp muss im Modul AntSimCore stehen (sonst Linkerfehler)"
diff <(ls "$repo"/SimCore/src/*.cpp | xargs -n1 basename) <(ls "$repo"/Unreal/AntsEverywhere/Source/AntSimCore/Private/SimCore/ | sed 's/^SC_//') \
  | sed -n 's/^< /error: fehlt im Modul: SC_/p; s/^> /error: ohne SimCore-Quelle: SC_/p'
echo "=== Erste #include-Zeile: gibt es Name.h zu Name.cpp, muss sie zuerst kommen (sonst bricht Unreal ab)"
find Private -name "*.cpp" | sort | while read -r f; do
  b="$(basename "$f" .cpp)"; [ -n "$(find Public Private -name "$b.h" -print -quit)" ] || continue
  i="$(grep -m1 '^#include' "$f" | sed 's/.*["<]\(.*\)[">].*/\1/')"
  [ "$(basename "$i")" = "$b.h" ] || echo "$f: error: $b.h muss die erste #include-Zeile sein, nicht $i"
done
echo "=== SimCore und Unreal: mehrere statische Mitglieder in einer Zeile einer ..._API-Klasse (Windows lehnt das ab, C2487)"
find "$repo/SimCore/include" "$repo/Unreal/AntsEverywhere/Source" -name "*.h" -print0 | sort -z | xargs -0 python3 "$here/dll_konstanten.py"
echo "=== Header im Spielmodul: jeder std::-Typ braucht seinen eigenen #include (sonst C2039 unter Windows)"
find "$repo/Unreal/AntsEverywhere/Source" -name "*.h" -print0 | sort -z | xargs -0 python3 -B "$here/std_includes.py"
