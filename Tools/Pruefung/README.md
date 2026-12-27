# Prüfung vor jedem PR

GitHub startet sie bei jedem PR gegen `main` von selbst (`.github/workflows/pruefung.yml`). Verglichen wird immer
main ohne den PR (alt) mit main samt PR (neu).

| Prüfung | Fehler, wenn | Nur Hinweis, wenn |
|---|---|---|
| 17 Tests aus dem Ameisen-Doc (`antsim abnahme --quick`, Seed 1) | ein Test die Mehrheit von 3 Seeds verliert | er nur mit einzelnen Seeds schlechter wird |
| Testdateien | | der PR die Tests selbst ändert |
| Gleicher Seed, gleiches Ergebnis | zwei Läufe sich unterscheiden | |
| Rechenzeit mit 2000 Ameisen (ein Kern, Median aus 5 Paaren) | mehr als 25 % langsamer | mehr als 15 % langsamer |
| Bitgleich zu main | | steht nur im Bericht, wichtig für Tempo-PRs |
| Start im Reagenzglas (`antsim start`) | er fehlschlägt | |
| Spielstand (`antsim spielstand`): geladene Kolonie läuft bitgleich weiter, alte Spielstände laden, `SaveFields.inl` aktuell | eines davon nicht stimmt | |
| SC_-Dateien im Unreal-Modul | eine fehlt oder übrig ist | |
| Aufbau-Nummer (`VERSION` in ae_aufbau.py) | der PR eine schon vergebene Nummer setzt | Materialien geändert sind, die Nummer aber nicht |
| Texte Deutsch/Englisch (`Tools/Sprache/pruefen.py`) | Platzhalter eines Paars nicht zusammenpassen | ein sichtbarer Text nur auf Deutsch da ist |
| Unreal-Probe (`Tools/UeSyntaxCheck`) | SimCore oder Ants/Core neue Meldungen haben oder ein Header einen Standard-Header vergisst | andere Dateien neue Meldungen haben |

Den Bericht zeigt GitHub unter dem PR bei „Checks“ → „Prüfung“ → „Summary“. Ist der Simulationscode unverändert, wird
nichts neu gerechnet, dann dauert die Prüfung nur wenige Minuten.

Nicht geprüft werden der echte Unreal-Bau, das Bild und die FPS. Dafür gibt es `Tools/PcVergleich`.

## Vorher selbst starten

```
git fetch origin main
git worktree add --detach /tmp/alt origin/main
python3 Tools/Pruefung/pruefen.py kern --alt /tmp/alt --neu .
python3 Tools/Pruefung/pruefen.py messen --stand . --out /tmp/neu.md      # rund 12 Minuten mit 4 Kernen
python3 Tools/Pruefung/pruefen.py messen --stand /tmp/alt --out /tmp/alt.md
python3 Tools/Pruefung/pruefen.py urteil --alt /tmp/alt --neu . --alt-tabelle /tmp/alt.md --neu-tabelle /tmp/neu.md
```

Schlägt ein Test fehl, wird der Grund behoben. Grenzen in `SimCore/cli/Abnahme.cpp` ändert nur, wer einen Beleg aus dem
Ameisen-Doc oder einer Studie dafür nennt.
