# WK4-M2 Sichttest – vertikale Politik-/Militär-Oberfläche

Stand: 2026-11-03. Der Automationstest `MilSim.WorldMap.WK4.WorkspaceLayout` prüft Reihenfolge, Breiten,
Overlayvertrag und gemeinsame Akteursauflösung. Dieser Sichttest prüft die tatsächliche Slate-Anordnung.

## Vorbereitung

1. `D:\MilSimClaude-Weltkarte\MilSim.uproject` im Unreal Editor öffnen.
2. `L_MainMenu` laden, PIE starten und `Weltkarte` wählen.

## Checkliste

- [ ] Links steht ein 360 px breiter, senkrechter Arbeitsbereich.
- [ ] Im linken Bereich steht `POLITIK` über `MILITÄR`; beide zeigen denselben ausgewählten Akteur.
- [ ] Ein Klick auf eine Formation aktualisiert politischen Akteur und militärische Formation gemeinsam.
- [ ] Ein Klick auf eine Region oder Infrastruktur aktualisiert den zugehörigen Staatsakteur im Politikbereich.
- [ ] Die Weltkarte liegt mittig und bleibt frei von schwebenden Detailfenstern.
- [ ] Rechts steht eine 220 px breite, senkrechte Leiste `OVERLAYS`.
- [ ] Die rechte Leiste enthält Grenzen, Gradnetz, Ansprüche, Kontrolle, Beziehungen, Bündnisse, Zugang,
  Spannung, Infrastruktur, Straße, Bahn, Wasser, Streitkräfte und Fronten.
- [ ] Die frühere horizontale Overlay-Knopfreihe ist aus der Kopfzeile entfernt.
- [ ] Bestehende Overlays lassen sich rechts ein-/ausschalten; `Streitkräfte` schaltet Symbole und Auswahl ab.
- [ ] Beziehungen, Bündnisse, Zugang und Spannung halten bereits Darstellungszustand, zeigen aber planmäßig erst
  ab WK4-M3/WK4-M4 fachliche Karteninhalte.
- [ ] Speichern, Laden und Prüfen verwenden Sessionformat 8 sowie Karten-, Streitkräfte- und Politikpaket.

## Erwartetes Ergebnis

Politische und militärische Bedienung sind links zusammengeführt, während die rechte Seite ausschließlich
Darstellungsebenen steuert. Keine Overlayaktion verändert den Simulationszustand.
