# CONCEPT_MAPEDITOR.md – Kapitel KE: Karteneditor und vorbereitete Befestigungen

Stand: 2026-11-15, Auftrag des Benutzers. **Umgesetzt 2026-11-15 (KE-M1 bis KE-M7, Tag `mapeditor`, §8).** Entscheidung des Benutzers vom 2026-11-15: Befestigen in der Aufstellungsphase
**mit Budget aus der Einheitenauswahl** (§7).

> Die Karte soll rechts erscheinen und nicht verzerrt sein. Zusätzlich soll man einstellen können, dass irgendwo
> bereits Befestigungen sind, bzw. sie selbst vor Gefechtsbeginn einfügen können.

---

## 1. Ausgangslage (geprüft)

- **Karteneditor (W-M9):** `SMilMainMenu::BuildEditor()` (`SMilMainMenu.cpp`).
  - Werkzeugknöpfe in einer Zeile oben: Straße, Ortschaft, Wald, Einebnen, Furt, Raum Blau/Rot, Ziel, Depot Blau/Rot,
    Depot weg.
  - Darunter das Vorschaubild in einer **festen Box 640 × 480 px**. Das Bild selbst wird mit 640 px Breite und der
    Höhe nach dem Seitenverhältnis der Welt gerechnet (`MilSim::WorldPreview::Render`). Die Box streckt es aber immer
    auf 4 : 3.
  - Eine Welt mit 3 × 3 km wird also gestaucht, eine mit 20 × 40 km stark verzerrt.
  - Die Umrechnung Maus → Welt (`EditorWorldAt`) rechnet über die ganze Box. Deshalb stimmt sie nur, solange das Bild
    die Box ganz füllt.
- **Befestigungen** gibt es im Spiel schon vollständig: Gräben als Linie, Kampfstände, Bunker, Unterstände, Tunnel,
  Sperren und Minenfelder (Kapitel Pioniere, S, FW, GK).
  - Fertig setzen ohne Bauzeit: `UMilEngineeringSubsystem::PlaceFinishedLine` bzw. das Platzieren fertiger Bauwerke,
    bisher nur aus Tests und Bildläufen benutzt.
- **Weltbeschreibung:** `FMilWorldDescription::Structures` speichert Bauwerke mit Definition, Ort und Drehung, aber
  **ohne Seite** und ohne Linienbauwerke wie Gräben.
- **Aufstellungsphase (F1-M6):** `SMilPlacementBar`. Die Simulation steht, der Spieler versetzt seine Verbände im
  eigenen Raum, dann „Gefecht beginnen“.
- **Branches:** `SMilMainMenu.cpp` ändert der Branch `weltkarte` nicht, `SMilShell.cpp` schon. Der Editor bleibt
  deshalb in `SMilMainMenu` bzw. in neuen Dateien (Zusammenführung am Donnerstag).

## 2. Ziel

1. Der Editor zeigt die Karte **rechts, unverzerrt und so groß wie möglich**. Werkzeuge und Eigenschaften stehen links.
2. Befestigungen gibt es auf drei Wegen:
   - **(a) im Editor platziert** als Teil der Karte, mit Seite (Blau, Rot, neutral);
   - **(b) als Szenario-Einstellung** „vorbereitete Stellungen“ je Seite, automatisch im Aufstellungsraum erzeugt;
   - **(c) in der Aufstellungsphase** vom Spieler selbst eingefügt, mit einem Budget und fertig zu Gefechtsbeginn.

## 3. Oberfläche des Editors

```
┌──────────────────────────────┬──────────────────────────────────────────────────────────┐
│ Karteneditor                 │                                                          │
│ [Welt erzeugen] [Prüfen]     │                                                          │
│                              │                                                          │
│ Gelände                      │                Kartenbild (Seitenverhältnis der Welt,    │
│  ○ Straße  ○ Ortschaft       │                 eingepasst, Rest neutral gefüllt)        │
│  ○ Wald    ○ Einebnen  ○ Furt│                                                          │
│ Spiel                        │                                                          │
│  ○ Raum Blau ○ Raum Rot ○ Ziel                                                          │
│  ○ Depot Blau/Rot  ○ Depot weg                                                          │
│ Befestigungen  (neu)         │                                                          │
│  Seite: [Blau|Rot|neutral]   │                                                          │
│  ○ Graben flach/tief ○ Kampfstand ○ Bunker ○ Unterstand ○ Sperre ○ Minenfeld ○ entfernen │
│                              │   Maßstab 1 km ├──┤        Mausort: 1 240 / 860 m        │
│ Eigenschaften des Werkzeugs  │                                                          │
│ Hinweis / Prüfergebnis       │                                                          │
│ [Zurück]       [Weiter: Kräfte]                                                         │
└──────────────────────────────┴──────────────────────────────────────────────────────────┘
```

- **Unverzerrt:**
  - Das Bild sitzt in einer `SScaleBox` mit `Stretch::ScaleToFit`, die die rechte Seite füllt; der Rand wird neutral
    gefüllt.
  - Die Bildauflösung richtet sich nach der verfügbaren Fläche, die lange Seite hat bis zu 1 536 px. Das Bild wird nur
    bei Größenänderung oder Kartenänderung neu gerechnet.
  - Die Umrechnung Maus → Welt berücksichtigt den tatsächlich gezeichneten Bildausschnitt. Klicks auf den Rand werden
    ignoriert.
- **Hilfen:** Maßstabsbalken, Mausort in Metern, Gitter alle 500 m (abschaltbar).
- **Zoomen und Verschieben:** Mausrad und mittlere Maustaste, damit sich auf 20 × 40 km überhaupt Einzelheiten setzen
  lassen. Zoomen rechnet nur den Ausschnitt neu.
- **Befestigungen im Bild:** als Symbole in der Seitenfarbe, Gräben als Linie.

## 4. Befestigungen – Daten und Ablauf

- **Weltbeschreibung erweitern** (alte Karten laden weiter). **Umgesetzt anders als zuerst geplant:** statt
  `FMilWorldStructure` zu erweitern gibt es eine eigene Liste `FMilWorldFortification` (Definition, Punkte, Drehung,
  Seite, `bFlip`; ein Punkt = Einzelbauwerk, ab zwei Punkten Linie wie `PlaceFinishedLine`). Gebäude und Brücken des
  Generators bleiben unberührt. Eine Formatversion ist nicht nötig, weil die Beschreibung mit Feldnamen gespeichert
  wird.
  - Minenfelder als Fläche mit Seite. Bekannt sind sie nur der eigenen Seite, wie bisher.
- **Beim Laden der Welt:** `UMilWorldSubsystem` baut die Befestigungen fertig auf, mit Grabmaske und Navmesh wie im
  Spiel. Eigentümer ist die Fraktion der Seite.
- **(b) Szenario-Einstellung** (`FMilScenarioOptions`, Gefechtsaufstellung „Optionen“):
  - „Vorbereitete Stellungen Blau/Rot“ mit den Stufen keine, leicht, mittel, stark.
  - Erzeugt im eigenen Aufstellungsraum mit dem Ortsgenerator-Muster und einem festen Startwert: eine Grabenlinie
    quer zur Feindrichtung, je nach Stufe 2–6 Kampfstände, dahinter 0–2 Unterstände, bei „stark“ eine Sperre vor der
    Linie.
  - Schreibt in dieselben Strukturen wie (a), damit Speichern und Laden unverändert funktionieren.
- **(c) Aufstellungsphase:**
  - Die Leiste `SMilPlacementBar` bekommt den Reiter „Befestigen“ mit denselben Befestigungsarten wie im Editor.
  - Die Vorschau zeigt Kosten und Gültigkeit, nur im eigenen Aufstellungsraum.
  - **Budget** in Bau-Punkten je Seite, **in der Einheitenauswahl aus den Punkten der Seite gekauft** (Entscheidung
    2026-11-15, `CONCEPT_FORCESELECT.md` EA-M3a). Kosten je Bauwerk = Bauzeit-Sekunden der Definition (Vorschlag).
    Die KI-Seite erhält dasselbe Budget und baut nach Muster (b).
  - Mit „Gefecht beginnen“ stehen alle eingefügten Befestigungen fertig.
- **Besetzen:** Eigene Verbände, die in der Aufstellungsphase auf einer Stellung stehen, besetzen sie beim Start, wie
  „Graben besetzen“. Das spart Klicks und ist der eigentliche Zweck vorbereiteter Stellungen.

## 5. Meilensteine

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| **KE-M1** | Layout zweispaltig, Bild unverzerrt (Seitenverhältnis), Maus → Welt über den gezeichneten Ausschnitt, Maßstab und Mausort | Test: Umrechnung Pixel ↔ Welt für 3 × 3 km und 20 × 40 km in beide Richtungen, Klick auf den Rand ohne Wirkung; Sichttest |
| **KE-M2** | Zoomen und Verschieben im Bild | Test Ausschnitt ↔ Welt; Sichttest |
| **KE-M3** | Datenformat: Seite und `bPrebuilt` an Bauwerken, Befestigungslinien, Minenfelder; Laden und Speichern mit Migration | Core-Test: Rundreise und alte Karte |
| **KE-M4** | Editor-Werkzeuge „Befestigungen“ mit Seite; Aufbau beim Laden der Welt, fertig und besetzbar | Integrationstest: Karte mit Graben, Kampfstand, Bunker, Minenfeld → Gefecht startet, Bauwerke fertig, Seite stimmt |
| **KE-M5** | Szenario-Option „vorbereitete Stellungen“ je Seite (Stufen), reproduzierbar erzeugt | Test: gleiche Stufe und gleicher Startwert ergeben dieselbe Anlage, nur im eigenen Raum |
| **KE-M6** | Aufstellungsphase: Reiter „Befestigen“ mit Budget, Vorschau und Gültigkeit; KI-Seite baut ebenso; besetzen beim Start | Integrationstest; Sichttest |
| **KE-M7** | Abschluss: Doku, volle Testreihe, Tag `mapeditor` | – |

## 6. Bekannte Grenzen

- Die Befestigungen nutzen die vorhandenen Modelle. Neue Arten (Drahtsperre, Panzergraben) sind nicht Teil dieses
  Kapitels.
- Der Editor bleibt ein Vorschaubild ohne 3D-Ansicht. Feinarbeit an der Stellung macht man in der Aufstellungsphase im
  3D-Bild.

## 7. Entscheidungen

1. ~~Budget in der Aufstellungsphase~~ – **mit Budget, kommt aus der Einheitenauswahl** (Benutzer 2026-11-15).
2. Stufen der Szenario-Option (keine/leicht/mittel/stark) – offen, Empfehlung wie §4.
3. Zoomen im Editor gleich in KE-M2 – offen, Empfehlung: ja.
4. KI-Seite baut in der Aufstellungsphase mit demselben Budget – offen, Empfehlung: ja.

## 8. Umsetzung (2026-11-15)

| Meilenstein | Umgesetzt | Nachweis |
|---|---|---|
| KE-M1 | Zweispaltig; Karte im Seitenverhältnis der Welt (lange Seite 1024 px) in `SScaleBox`; Mausort und Maßstab in der Statuszeile; `WorldToImage`, `SizeXForLongSide` | `MilSim.Core.MapEditor.Aspect` |
| KE-M2 | Ausschnitt `MilSim::WorldPreview::FView` mit `MakeView`, `ZoomViewAt` und `RenderView`; Mausrad zoomt um den Zeiger (1–32×), mittlere Maustaste verschiebt (grobes Bild beim Ziehen, fein beim Loslassen), „Ganze Karte“; Umschalt+Mausrad dreht | `MilSim.Core.MapEditor.View` |
| KE-M3 | `FMilWorldFortification`, `FMilWorldMinefield`, `AddFortification`, `AddMinefield`, `RemoveFortificationAt`; Vorschau in Seitenfarbe (Linien, Quadrate, Minenfeld mit Kreuz) | `MilSim.Core.MapEditor.FortData` (Rundreise, Entfernen, alte Karte `DA_World_Valley`) |
| KE-M4 | Editor-Gruppe „Befestigungen“: Arten aus `StructureDefinitions` (ohne Tunnel; „~“ = Linie), Seite Blau/Rot/neutral, „Front umdrehen“, Panzer-/Schützenminen als Rechteck, „Befestigung weg“. Einzelbauwerke zeigen mit der Front zum gegnerischen Raum. Aufbau `UMilWorldSubsystem::PlaceFortifications` (Fraktion der Seite, neutral ohne) | `MilSim.Game.Integration.MapEditorFort` |
| KE-M5 | `EMilPreparedPositions` je Seite (`FMilScenarioSide::PreparedPositions`), Generator `MilSim::Prepared::Generate` (Graben 40/70/100 m, 2/4/6 Kampfstände 5 m davor, 0/1/2 Unterstände 25 m dahinter, Draht 30 m davor bei „stark“), Baukasten `Prepared*` in den Einstellungen, Optionen-Bildschirm | `MilSim.Core.MapEditor.Prepared`, `MilSim.Game.Integration.PreparedPositions` |
| KE-M6 | `FMilScenarioSide::FortificationPoints`; Kosten `FortCost` = Bauarbeit in Soldatenminuten (Linie: Summe der Abschnitte); `PlaceFortification` nur im eigenen Raum und im Budget; Reihe „Befestigen“ in `SMilPlacementBar` (rechte Maustaste setzt, Linie mit zwei Klicks); `AutoFortify`: KI-Seite beim Start, größte bezahlbare Stufe; `OccupyFortifications`: wer an einer Stellung steht, besetzt sie, verteidigende KI geht in die nächste freie; ohne Aufstellungsphase bauen beide Seiten selbst | `MilSim.Game.Integration.PlacementFortify` |
| KE-M7 | Doku, volle Testreihe, Tag `mapeditor` | – |

**Grenzen:**
- In der Aufstellungsphase gibt es keine 3D-Vorschau der Befestigung. Die Rückmeldung kommt als Text (Kosten, Grund
  der Ablehnung).
- Rückgängig gibt es nur über „Befestigung weg“ im Editor; in der Aufstellung bleibt Gesetztes stehen.
- Die Bau-Punkte stehen vorläufig als Zahl in der Kräfteauswahl. Sie werden in EA-M3a in die neue Einheitenauswahl
  übernommen.
- Minenfelder der Karte kennen nur ihre eigene Seite. `Clear()` des Weltbauers entfernt die gesetzten Befestigungen
  nicht; das ist unkritisch, weil Laden bzw. ein Neustart die Pionierdaten ersetzt.

**Entscheidungen §7:** 2. Stufen wie empfohlen; 3. Zoomen in KE-M2 umgesetzt; 4. KI-Seite baut mit demselben Budget
(umgesetzt).
