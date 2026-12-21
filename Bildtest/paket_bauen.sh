#!/usr/bin/env bash
# Baut das Download-Paket für den Bildtest Unreal vs. Unity:
#   1. Kolonie mit ColonyLab simulieren und exportieren (Sand + Ameisen als .glb, Kameras in szene.json)
#   2. Texturen dazulegen: Sand-Fotos aus dem Unity-Prototyp + Holz und Zimmer-Foto von Poly Haven (CC0)
#   3. ZIP mit Daten/, Unreal/, Unity/ und ANLEITUNG.md nach Bildtest/out/
# Aufruf: Bildtest/paket_bauen.sh [--hours 4] [--seed 1] [--ohne-export]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/.." && pwd)"
hours=4; seed=1; export=1
while [[ $# -gt 0 ]]; do
  case "$1" in
    --hours) hours="$2"; shift 2;;
    --seed) seed="$2"; shift 2;;
    --ohne-export) export=0; shift;;
    *) echo "Unbekannte Option $1"; exit 2;;
  esac
done

if [[ $export == 1 ]]; then
  "$repo/Tools/ColonyLab/colonylab.sh" export --hours "$hours" --seed "$seed" --out "$here/Daten"
fi

tex="$here/Daten/Texturen"
mkdir -p "$tex"
cp "$repo"/Assets/AntSim/Resources/Sand/*.jpg "$tex/"
cp "$repo/Assets/AntSim/Resources/Sand/QUELLEN.md" "$tex/QUELLEN_Sand.md"
get() { [[ -s "$tex/$2" ]] || curl -sfL --retry 3 -o "$tex/$2" "$1"; }
get https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/lebombo_2k.hdr lebombo_2k.hdr
for m in diff nor_gl arm; do
  get "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/oak_veneer_01/oak_veneer_01_${m}_1k.jpg" "oak_veneer_01_${m}_1k.jpg"
done
cat > "$tex/QUELLEN_Zimmer_Holz.md" <<'Q'
Zimmer-Foto (HDRI) "lebombo" und Holz "oak_veneer_01" von Poly Haven (https://polyhaven.com), Lizenz CC0.
Q

mkdir -p "$here/out"
zipf="$here/out/AntsEverywhere-Bildtest.zip"
rm -f "$zipf"
cd "$here/.."
zip -qr "$zipf" Bildtest/ANLEITUNG.md Bildtest/Daten \
  Bildtest/Unreal/AntsBildtest/AntsBildtest.uproject Bildtest/Unreal/AntsBildtest/Config Bildtest/Unreal/AntsBildtest/Content/Python \
  Bildtest/Unity/AntsBildtestUnity/Assets Bildtest/Unity/AntsBildtestUnity/Packages/manifest.json Bildtest/Unity/AntsBildtestUnity/ProjectSettings \
  -x '*/__pycache__/*' 'Bildtest/Unity/AntsBildtestUnity/Assets/Bildtest/Generiert*' 'Bildtest/Unity/AntsBildtestUnity/Assets/Bildtest/Texturen*' \
     'Bildtest/Unity/AntsBildtestUnity/Assets/Bildtest/Terrarium.unity*'
ls -la "$zipf"
