#!/usr/bin/env bash
# Einmalig: .NET-SDK prüfen und Unity.Mathematics-Quellen holen (gleiche Mathe-Bibliothek wie im Unity-Projekt).
# Die Quellen werden nicht ins Repo eingecheckt (Unity Companion License), sondern nach .deps/ geladen.
set -euo pipefail
cd "$(dirname "$0")"
REV=f53664de3dad88869a91ef8ebdbecf356e1312d5
if ! command -v dotnet >/dev/null; then
  echo "dotnet fehlt – installiere dotnet-sdk-8.0 …"
  if command -v apt-get >/dev/null; then
    (apt-get install -y dotnet-sdk-8.0 || (apt-get update && apt-get install -y dotnet-sdk-8.0)) >/dev/null
  else
    echo "Bitte .NET 8 SDK installieren: https://dotnet.microsoft.com/download"; exit 1
  fi
fi
if [ ! -d .deps/Unity.Mathematics/.git ]; then
  mkdir -p .deps
  git clone --quiet https://github.com/Unity-Technologies/Unity.Mathematics.git .deps/Unity.Mathematics
fi
git -C .deps/Unity.Mathematics checkout --quiet "$REV"
