#!/usr/bin/env bash
# Baut das Download-Paket für den Nutzer: AntsEverywhere-Unreal.zip mit Unreal/AntsEverywhere (ohne Build-Reste)
# und SimCore/ (der C++-Kern, den das Modul AntSimCore per Pfad einbindet). Ausgabe: Unreal/out/ (oder $1).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
out="${1:-$repo/Unreal/out}"
mkdir -p "$out"
zipf="$out/AntsEverywhere-Unreal.zip"
rm -f "$zipf"
cd "$repo"
zip -qr "$zipf" Unreal/AntsEverywhere SimCore/include SimCore/src \
  -x 'Unreal/AntsEverywhere/Binaries/*' 'Unreal/AntsEverywhere/Intermediate/*' 'Unreal/AntsEverywhere/Saved/*' \
     'Unreal/AntsEverywhere/DerivedDataCache/*' 'Unreal/AntsEverywhere/.vs/*' '*/__pycache__/*' 'Unreal/AntsEverywhere/paket_bauen.sh'
ls -la "$zipf"
