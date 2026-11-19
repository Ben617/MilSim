# WK6-M8 – Manueller Sichttest

Stand: 2026-11-13. Dieser Test bestätigt die Darstellung des abgeschlossenen regionalen Einheitenwerte-Slices.
Die zugrunde liegenden Daten sind ausdrücklich fiktiv und keine politische oder militärische Aussage.

## Vorbereitung

1. `L_MainMenu` im Unreal Editor öffnen und Play starten.
2. Im Hauptmenü die Weltkarte öffnen.
3. Prüfen, dass das Arbeitsfenster links und die senkrechte Overlayleiste rechts erscheinen.

## Ablauf

1. Im linken Militärfenster nacheinander `formation:exercise:blue:111-battalion` und
   `formation:exercise:blue:112-battalion` auswählen.
2. Bereitschaft, Personal, Ausrüstung und die erklärenden Quellenfaktoren auf sichtbare Werte prüfen.
3. Beide Formationen vergleichen; beide stabilen IDs und eine Differenz müssen erscheinen.
4. Rechts nacheinander `Readiness`, `Personnel`, `Equipment`, `Mobility` und `CapabilityGap` aktivieren.
5. Prüfen, dass sich nur die Kartenfärbung ändert und die Auswahl erhalten bleibt.
6. Auf weitere blaue und rote Formationen wechseln. Jede der 50 Formationen muss einen Einheitenwert besitzen;
   absichtlich teilweise bekannte Pilotdaten müssen als unvollständig und nicht als null erscheinen.
7. Speichern, den Spielstand laden und Auswahl, Zustände sowie Historien erneut prüfen.

## Abnahme

- Keine Überlagerung zwischen linkem Arbeitsfenster, Karte und rechter Overlayleiste.
- Keine leeren Detailansichten für die 50 Formationen.
- Vergleich und Overlaywechsel verändern keine Simulationswerte.
- Speichern/Laden meldet keinen Paket- oder Revisionsfehler.
- Keine `.uasset`- oder `.umap`-Datei speichern; falls der Editor dennoch ein Binärasset ändert, den genauen
  Zeitpunkt, die Datei und den Grund vor einem Commit in `docs/BINARY_CHANGES.md` ergänzen.
