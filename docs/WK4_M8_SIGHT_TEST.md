# WK4-M8 Sichttest – Regionaler Politik-Slice

Stand: 2026-11-05. Der automatische Abschluss ist grün; diese Checkliste prüft die sichtbare Bedienung im
Editor. Alle politischen Lagen sind fiktive Übungsdaten und keine Aussage über reale Beziehungen.

## Vorbereitung

1. Projekt `D:\MilSimClaude-Weltkarte\MilSim.uproject` mit UE 5.7 öffnen.
2. Hauptmenü starten und **Weltkarte** wählen.
3. Prüfen, dass unten `WK4-M8: regionaler Politik-Slice` sowie zwölf Akteure, 66 Beziehungen und 50 Verbände
   gemeldet werden.

## Oberfläche und Auswahl

- Politik und Militär stehen links senkrecht übereinander; die Karte bleibt in der Mitte.
- Sämtliche Overlays stehen rechts senkrecht und verdecken die Arbeitsbereiche nicht.
- Eine Regions- oder Formationsauswahl aktualisiert Politik und Militär auf denselben Akteur.
- Verwaltungsgrenzen bleiben unverändert; politische Zustände erscheinen nur als Konturen beziehungsweise
  Overlays und erzeugen keine Hexfelder oder künstlichen Regionspolygone.

## Politischer Slice

- Für Blau und Rot ist ein angenommener Nichtangriffsvertrag sichtbar; die KI-Entscheidung nennt Faktoren und
  Ausführungsstatus.
- Zwischen Blau und Deutschland ist militärischer Zugang sichtbar; das Zugangsoverlay markiert die daraus
  berechtigte Infrastruktur.
- Zwischen Blau und Polen ist der formale Zustand **Krieg** sichtbar und gleichzeitig ein offenes
  Waffenstillstandsangebot vorhanden.
- Ziele, Angebote, Verträge, Ereignisse und Beziehungsmatrix zeigen denselben Zustand ohne widersprüchliche
  Revisionen.
- Das Ein- und Ausschalten von Overlays verändert weder Beziehungen noch Verträge oder Ereignisse.

## Persistenz

1. Weltkartenstand speichern.
2. Eine andere Auswahl treffen und mehrere Overlays umschalten.
3. Stand laden.
4. Prüfen, dass politische Lage, 50 Formationen, Angebote, Verträge, KI-Entscheidung und Ereignisse erhalten
   sind; reine Overlay-Schalter dürfen davon unabhängig bleiben.

## Abnahme

- [ ] Layout und gemeinsame Auswahl stimmen.
- [ ] Fiktive Lage ist eindeutig gekennzeichnet.
- [ ] Beziehungen, Zugang, Krieg und offener Waffenstillstand sind sichtbar und konsistent.
- [ ] Verwaltungsgrenzen werden nicht durch Politik ersetzt.
- [ ] Speichern/Laden erhält den vollständigen Slice.
- [ ] Keine auffälligen Hänger, Fehlerdialoge oder Abstürze.

Automatisch bereits geprüft: Build, 8/8 WK4-Tests, 40/40 Weltkartentests und 405/405 vollständige Tests. Keine
Binärassets wurden geändert.
