#!/usr/bin/env bash
# ColonyLab starten: baut bei Bedarf und ruft das Programm mit allen Argumenten auf.
# Beispiel: Tools/ColonyLab/colonylab.sh run --hours 4 --seed 7
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
[ -d "$DIR/.deps/Unity.Mathematics" ] && command -v dotnet >/dev/null || "$DIR/setup.sh"
if ! out=$(dotnet build "$DIR/ColonyLab.csproj" -c Release -nologo -v q 2>&1); then echo "$out" >&2; exit 1; fi
exec dotnet "$DIR/bin/Release/net8.0/ColonyLab.dll" "$@"
