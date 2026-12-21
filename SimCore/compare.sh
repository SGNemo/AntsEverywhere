#!/usr/bin/env bash
# Vergleicht den C++-Kern mit dem C#-Kern (ColonyLab): gleiche Optionen, Prüfsumme je Array alle K Ticks.
# Beispiel: SimCore/compare.sh --small --seed 1 --ticks 2000 --every 100
# Ausgabe: "GLEICH" oder die erste abweichende Stelle (Tick + Array) je Array.
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
cmake -S "$DIR" -B "$DIR/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$DIR/build" -j >/dev/null
python3 "$DIR/tools/sync_unreal.py" >/dev/null
OUT="${TMPDIR:-/tmp}/antsim_compare_$$"
mkdir -p "$OUT"
"$DIR/../Tools/ColonyLab/colonylab.sh" trace "$@" > "$OUT/cs.txt"
"$DIR/build/antsim" trace "$@" > "$OUT/cpp.txt"
if cmp -s "$OUT/cs.txt" "$OUT/cpp.txt"; then
  echo "GLEICH ($(wc -l < "$OUT/cs.txt") Prüfsummen)"; rm -rf "$OUT"; exit 0
fi
python3 - "$OUT/cs.txt" "$OUT/cpp.txt" <<'PY'
import sys
a = [l.split() for l in open(sys.argv[1])]
b = [l.split() for l in open(sys.argv[2])]
first = {}
for x, y in zip(a, b):
    if x != y and x[1] not in first:
        first[x[1]] = x[0]
if len(a) != len(b): print("Zeilenzahl verschieden: C# %d, C++ %d" % (len(a), len(b)))
for name, tick in sorted(first.items(), key=lambda kv: int(kv[1])):
    print("ABWEICHUNG ab Tick %6s: %s" % (tick, name))
PY
echo "Rohdaten: $OUT"
exit 1
