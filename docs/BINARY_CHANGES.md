# BINARY_CHANGES.md – Merge-Hinweise für Binärassets

Diese Datei protokolliert Änderungen an nicht sinnvoll zusammenführbaren Unreal-Binärdateien, insbesondere
`.uasset` und `.umap`. Jeder Eintrag nennt Zeitpunkt, Branch, Dateien, verwendetes Skript oder Editor-Verfahren,
Grund und Hinweise für spätere Merges mit Claude oder anderen Branches.

## Regeln

1. Binärassets nur über ein dokumentiertes, möglichst idempotentes Skript oder einen eindeutig beschriebenen
   Editor-Schritt ändern.
2. Vor dem Speichern alle betroffenen Binärdateien auflisten.
3. Nach dem Speichern Zeitpunkt, Werkzeug, Grund und reproduzierbare Eingaben hier eintragen.
4. Bei einem späteren Merge nicht beide Binärstände automatisch zusammenführen. Das Zielasset aus dem gewählten
   Branch übernehmen und das dokumentierte Skript beziehungsweise den Editor-Schritt des anderen Branches erneut
   anwenden.

## 2026-10-30 – WK-M1 bis WK-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Weltkartenmodus, Geodaten, Projektion und Darstellung ließen sich vollständig in C++ und Slate
  implementieren. Die bestehende Menükarte `Content/MilSim/Maps/L_MainMenu.umap` musste nicht gespeichert werden.
- **Erzeugte, aber ignorierte Dateien:** Visual-Studio-Projektdateien sowie Build-/Testausgaben in `Binaries/`,
  `Intermediate/` und `Saved/`; sie werden nicht gemergt.
- **Merge-Hinweis:** Änderungen betreffen nur Textdateien. Es ist kein Unreal-Asset aus diesem Branch zu wählen.
