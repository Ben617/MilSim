# WK8-M8 Sichttest – Regionaler End-to-End-Sandbox-Slice

## Kurzbeschreibung

Dieser Sichttest prüft den vollständigen regionalen Freies-Spiel-Weg vom Start bis zum Abschluss einschließlich
Ereignissen, Versorgung, Front, Gefecht und Save/Load.

## Ablauf

1. Regionales Szenario mit gewünschter Seite und Schwierigkeit starten.
2. Bis nach dem 02.01.2022 fortsetzen und Mobilisierung, Produktion und aktive Verstärkungen prüfen.
3. Speichern, Weltkarte verlassen, laden und Lagezeit, Ziele, Ereignisse, Frontzuweisungen und Aufträge vergleichen.
4. Einen Gefechtskandidaten nacheinander in getrennten Spielständen aggregiert, durch Taktik-KI und als Spieler
   auflösen. Paket, Bericht und strategischer Rücklauf müssen jeweils denselben Bedienvertrag verwenden.
5. Zeit bis zum Szenarioende fortsetzen oder ein Pflichtziel erfüllen.
6. Abschlussbericht mit Ausgang, Grund, Schritten, Ereignissen und Gefechtsberichten prüfen.

## Erwartung

- Nach Laden läuft der nächste Schritt ohne doppelte Ereignisse oder Buchungen weiter.
- Dynamische Kontrolle und Fronten verändern keine Verwaltungsregionen.
- Pause blockiert Zeitfortschritt; reine Overlays verändern keinen Zustand.
- Ein bereits abgeschlossener Spielstand bleibt bei erneuter Zielprüfung unverändert.

## Automatisierte Referenzwerte

- 30 Schritte und sechs Ereignisse bis zum Zeitabschluss.
- 1.744,18 ms für den 30-Tage-Lauf.
- 4,187 MiB Endstand bei 3,193 MiB Wachstum.
- 67/67 Weltkartentests ohne Warnung.
