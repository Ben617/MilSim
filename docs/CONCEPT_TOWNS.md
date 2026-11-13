# Kapitel OG – Ortsgenerator („Stadtbau“)

Stand: 2026-11-13. Auftrag des Benutzers: „am Stadtbau-Simulator arbeiten, für eine bessere Generierung“ (Kapitel 2 der
Reihe Landschaft → Stadtgenerierung → Brücken).

## 1 Ausgangslage

- `UMilWorldGenerator::GenerateSettlementsAndRoads` wählt Standorte (Gelände, Wasser, Abstand). Danach setzt es je Ort
  **1–3 Fertigbausteine** (`UMilSettlementBlock`), zufällig gewählt und zufällig gedreht, um die Ortsmitte.
- Die Verbindungsstraßen werden **danach** zwischen den Ortsmitten geplant (100-m-Raster). Sie laufen durch die Orte
  hindurch und nehmen auf die Bausteine keine Rücksicht. Spieltest-Befund S3-7: Häuser auf der Straße, nachträglich
  entfernt.
- Folge: Ein Ort hat keinen Grundriss. Die Häuser stehen nicht an Straßen, und Weiler, Dorf und Kleinstadt
  unterscheiden sich nur in der Zahl der Bausteine.

## 2 Ziel

Orte wachsen **aus einem Straßenplan**:

- Durchgangsstraße
- Nebenstraßen
- Platz in der Mitte

Die Häuser stehen an diesen Straßen, mit dem Eingang zur Straße. Die Dichte nimmt von der Mitte nach außen ab. Die
Verbindungsstraßen enden an den Ortsausgängen statt in der Ortsmitte.

## 3 Grundsätze

- **Reine Rechnung im Kern** (`MilSim::Town`, `MilTownPlan.h`): Straßen und Grundstücke aus Mittelpunkt, Größe,
  Hauptrichtung, Zufallszahl und einer Bauplatzprüfung. Testbar ohne Welt.
- **Gebäude aus den vorhandenen Definitionen** (`DA_Building_*`). Die Eingänge der Definition (`Entrances`) bestimmen,
  welche Seite zur Straße zeigt.
- **Daten statt Code:** Liste der Ortsgebäude mit Zone (Mitte/Rand/Außen), Gewicht und Rolle (Kirche, Schule,
  Tankstelle, Gewerbe, Hof). Sie steht in den Projekteinstellungen und in den Generatorparametern.
- **Kompatibel:** Ohne Gebäudeliste bleibt das alte Verfahren mit Bausteinen.
- **Reproduzierbar:** Gleicher Seed ergibt gleichen Ort.

## 4 Ortsplan

| Größe | Hauptstraße | Nebenstraßen | Platz | Gebäude |
|---|---|---|---|---|
| Weiler | ~200 m | 0–1 | nein | 4–10, Höfe |
| Dorf | ~450 m | 2–4, je 80–160 m | ja (Kirche) | 15–40 |
| Kleinstadt | ~800 m | 5–8, je 120–260 m, dazu eine Parallelstraße | ja (Kirche, Schule) | 50–140 |

- Hauptstraße mit leichtem Schwung entlang der Richtung zum nächsten Ort.
- Nebenstraßen zweigen etwa rechtwinklig ab (±15°), abwechselnd links und rechts.
- **Zonen** nach Abstand zur Mitte:
  - Kern: Reihenhäuser und Wohnblöcke, schmale Lücken.
  - Mitte: Häuser mit Garten.
  - Außen: Höfe mit Scheune, Gewerbe an der Hauptstraße am Ortsausgang, Tankstelle an der Ausfahrt.
- **Grundstücke:**
  - Entlang jeder Straße beidseitig. Das Haus steht mit seiner Tiefe hinter dem Gehweg, gedreht zur Straße.
  - Abstand je Zone.
  - Prüfung: kein Wasser, keine Steilhänge, keine Überlappung mit Häusern oder Straßenkörpern.

## 5 Meilensteine

| Nr. | Inhalt |
|---|---|
| OG-M1 | Kernrechnung `MilSim::Town::Plan` (Straßen, Zonen, Grundstücke, Rollen) + reine Tests |
| OG-M2 | Generator: Ortsplan statt Bausteinen (wenn Gebäudeliste da). Straßen als Ortsstraßen, Ausgänge als Endpunkte der Verbindungsstraßen, Bauplätze eingeebnet |
| OG-M3 | Daten (`GeneratorTownBuildings`), erzeugte Welt neu, Bilder, Messung (Bauwerke, Zeit), Doku |

## 6 Stand (2026-11-13)

OG-M1 bis OG-M3 umgesetzt.

**Umsetzung**
- Ortsplan: `MilSim::Town::Plan` (`MilTownPlan.h`).
- Generator, Schritt 2a:
  - Hauptrichtung zum nächsten Ort.
  - Erst Bauplätze einebnen und bebauen, dann die Ortsstraßen (Klasse 2) planieren.
  - Gärten als Wiese um jedes Grundstück. Wald hält 40 m Abstand zu Gebäuden.
  - Verbindungsstraßen beginnen am Ortsausgang, der zum anderen Ort zeigt.
- Daten: `GeneratorTownBuildings` (DefaultGame.ini, 13 Gebäudearten); `create_world_generated.py` setzt dieselbe Liste.

**Ergebnis auf der erzeugten Welt (4 × 4 km)**
- 6 Orte mit 250 Gebäuden. Kleinstadt 109–113, Dörfer je 40.
- 30 Straßen, 6,3 km. Das Planen kostet 138 ms.

**Tests**
- `MilSim.Core.TownPlan`: Größen, keine Überlappung, kein Haus auf der Straße, Eingänge zur Straße, Rollen, Zonen,
  Bauplatzprüfung, reproduzierbar.
- Bilder: `MilSimPerf.Landscape.Towns`.

**Offen**
- Sichttest.
- Ortsrand ohne Zäune und Hecken an den Grundstücken.
- Kein Gebäude mit eigener Hofeinfahrt.
- Zerrissene Darstellung der Verbindungsstraßen am Hang (Straßendarstellung, nicht der Ortsplan).
