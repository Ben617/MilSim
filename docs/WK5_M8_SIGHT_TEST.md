# WK5-M8 Sichttest – Regionaler Logistik-Slice

Stand: 2026-11-11. Die automatische Abschlussabnahme ist grün; diese Checkliste prüft die sichtbare Bedienung
im Editor. Lager, Mengen, Produktion, Reparatur und Störung sind ausdrücklich fiktive Übungsdaten.

## Vorbereitung

1. `D:\MilSimClaude-Weltkarte\MilSim.uproject` mit UE 5.7 öffnen.
2. Hauptmenü starten und **Weltkarte** wählen.
3. In der Statuszeile `WK5-M8` sowie 50 Formationen, zwei Lager, einen aktiven Transport und zwei
   Standortaufträge prüfen.

## Layout und Auswahl

- Politik, Militär und Logistik stehen links senkrecht in einem scrollbareren Arbeitsbereich.
- Sämtliche Kartenoverlays stehen rechts senkrecht; insbesondere Versorgung, Logistikrouten, Kapazität,
  Logistikstandorte und Störungen lassen sich unabhängig schalten.
- Eine blaue Formation auswählen. Der Logistikbereich zeigt Bestände, offene Bedarfe, Auftrag und letzte
  Buchung, ohne dass das Umschalten eines Overlays den Zustand verändert.

## End-to-End-Ablauf

1. **Logistikrouten**, **Kapazität**, **Logistikstandorte** und **Störungen** einschalten.
2. Den fiktiven blauen Transport vom Zentrallager zum Zielverband, die zeitliche Störung am ersten Routenleg
   und den reparaturbedürftigen Standortkorridor prüfen.
3. Mehrfach `+6 h` ausführen. Produktion und Reparatur müssen fortschreiten beziehungsweise abschließen; der
   Transport muss abfahren und schließlich liefern.
4. **Logistik-KI planen** verwenden. Die Anzeige muss Entscheidung, Wert, Faktoren und gegebenenfalls einen
   Ablehnungsgrund nennen; menschliche Akteure dürfen nicht heimlich als KI ausgeführt werden.

## Persistenz

1. Während eines laufenden Transports speichern.
2. Auswahl und Overlays ändern, anschließend laden.
3. Prüfen, dass Zeiten, Route, Ladung, Reservierungen, Produktion, Reparatur, Störung und Buchungshistorie
   erhalten sind. Overlay-Schalter dürfen unabhängig vom Spielstand bleiben.

## Abnahme

- [ ] Status und linke/rechte Anordnung stimmen.
- [ ] Fiktive Logistiklage ist eindeutig gekennzeichnet.
- [ ] Lieferung, Produktion, Reparatur und Störung sind sichtbar und konsistent.
- [ ] `+6 h` führt denselben persistenten Zustand fort.
- [ ] Speichern/Laden erhält den vollständigen Slice.
- [ ] Keine auffälligen Hänger, Fehlerdialoge oder Abstürze.

Automatisch geprüft: Build, 8/8 WK5-Tests, 48/48 Weltkartentests und 328/328 reguläre Tests. Alle sechs
WK5-Abschlussbudgets sind eingehalten. Keine Binärassets wurden geändert.
