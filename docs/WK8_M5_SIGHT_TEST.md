# WK8-M5 Sichttest – Strategische KI und Prioritäten

## Kurzbeschreibung

WK8-M5 lässt KI-Akteure Ziele, eigene Versorgung und Bereitschaft, Frontbedarf sowie Reserven bewerten. Die
jüngste Entscheidung wird erklärbar angezeigt und nutzt für Änderungen dieselben autorisierten Grenzen wie ein
Spielerbefehl.

## Vorbereitung

1. Projekt im Unreal Editor öffnen und `L_MainMenu` starten.
2. Weltkarte öffnen und das regionale Freies-Spiel-Szenario mit **Rot** als Spieler starten.
3. Links **Operationen** geöffnet lassen; Blau ist dadurch der KI-Akteur.

## Prüfung

1. Einmal `+6 h` drücken.
2. Im Operationsfenster zu Blau wechseln.
3. Prüfen, dass ein Block `Strategische KI` mit Entscheidung, Priorität, Ausführungsstatus und fünf Faktoren
   erscheint: `victory_goal_urgency`, `own_supply_risk`, `own_readiness_risk`, `front_need` und
   `reserve_availability`.
4. Bei `Front verstaerken` prüfen, dass darunter eine aktive Frontzuweisung und ein ausgegebener Halteauftrag für
   dieselbe Formation erscheinen.
5. Speichern, laden und erneut Blau wählen. Entscheidung, Faktorwerte, Zuweisung und Auftrag müssen erhalten
   bleiben.
6. Dieselbe Ausgangssession mit demselben Seed erneut starten und einmal `+6 h` ausführen. Auswahl und Werte
   müssen identisch sein.

## Erwartung

- Es erscheint nur eine Entscheidung je KI-Akteur und Schritt.
- Die Erklärung enthält keine unbekannten gegnerischen Detailwerte.
- Kritisch niedrige eigene Versorgung oder Bereitschaft führt nachvollziehbar zu `wegen Versorgung vertagen`;
  ohne Reserve wird `Reserve erhalten` angezeigt.
- Der menschlich gesteuerte Akteur erhält keine automatische strategische Entscheidung.
- Politik/Militär/Operationen/Logistik bleiben links, reine Overlays rechts.
