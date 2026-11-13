# Kapitel FW – Feldbefestigung 2.0 und Spieltest sechste Runde

Stand: 2026-11-13. Spieltest-Befunde und Wünsche des Benutzers (9 Punkte, 2026-11-13). Teil A sind Korrekturen ohne
offene Entscheidung, Teil B das Kapitel Feldbefestigung 2.0. Entscheidungen des Benutzers in §5.

## 1. Punkte des Benutzers

| Nr. | Wunsch | Teil |
|---|---|---|
| 1 | Auf den Modellschauen Wasser und Luft kann man sich nicht richtig bewegen; bei Wasser fehlt die Lichtquelle; manche Schiffe haben kein Deck; U-Boot und Hubschrauber sehen komisch aus | A (K6-1, K6-2) |
| 2 | Gräben: beim Zeichnen kürzere Abschnitte (ca. 3 m), Ecken als Übergänge; einheitliche Richtung (heute zeigen Abschnitte in verschiedene Richtungen); flache und tiefe Gräben (tief ca. 1,80 m); Unterstände, Bunker und Kampfstände in einen bestehenden Graben einbauen (darüber, davor, dahinter, hinein) | B (FW-M1, FW-M4) |
| 3 | Feuerunterstützer: im Fenster unter dem Einheitenbaum anzeigen, wie es um die Feueraufträge steht | A (K6-4) |
| 4 | Aussehen des Bunkers ändern, zusätzlich Kampfstände | B (FW-M3) |
| 5 | Baumaterial Holz und Beton | B (FW-M3) |
| 6 | Unter der Erde bauen | B (FW-M5, FW-M6) |
| 7 | Ufer und Wasser so dunkel, dass man sie kaum sieht | A (K6-3) |
| 8 | Bunker, Gräben und Kampfstände begehbar | B (FW-M2, FW-M5) |
| 9 | Artillerie richtet sich beim Schießen aus (Turm bzw. Geschütz drehen, Rohr erhöhen) | A (K6-5) |

## 2. Befunde

- **Modellschauen:** Der Kamerabereich kommt aus den Navmesh-Volumen der Karte; die Schauen haben keines, also gilt
  der Vorgabebereich ±200 m. Die Reihen sind aber 1,3 km (Schiffe) bzw. 1,6 km (Luft) lang. Die Bodenfläche hat
  keine Kollision, die Kamera findet keinen Boden. Auf der Schiffsschau wirft nichts Schatten (Sonne fehlt bzw.
  steht falsch), das Wasser ist mit Grundfarbe 0,008/0,022/0,03 fast schwarz.
- **Graben nach Zeichnung:** Abschnitte sind ein Bauwerk lang (12 m). Die Front jedes Abschnitts zeigt vom
  Schwerpunkt der Bauenden weg – bei einer Zickzacklinie liegt der Schwerpunkt mal vor, mal hinter einem Abschnitt,
  daher die wechselnden Richtungen im Bild des Benutzers.
- **Gelände:** `AMilTerrainActor` baut Kacheln aus einem Höhenfeld mit 4 m Zellen. Zum Ausschneiden eines 1 m
  breiten Grabens ist das zu grob; das Ausschneiden geschieht darum im Material (Maske), nicht im Netz (§4).
- **Artillerie:** Türme drehen bereits über `SetStationYaw`; eine Rohrerhöhung gibt es nicht.

## 3. Teil A – Korrekturen (Spieltest sechste Runde)

| Nr. | Inhalt | Prüfung |
|---|---|---|
| K6-1 | **Modellschauen bedienbar:** Kamerabereich aus der Studio-Reihe (Studio setzt den Bereich), Boden mit Kollision, Sonne/Himmel wie auf der Fahrzeugschau, Wasser heller | Tests `ModelShow.*`, Bilder |
| K6-2 | **Modelle:** Schiffe ohne Deck schließen (Deckplatte über dem ganzen Rumpf), U-Boot neu (Druckkörper, Turm mittig, Tiefenruder, Leitwerk, Schraube), Hubschrauber überarbeiten (Rumpfform, Kufen/Fahrwerk, Rotorkopf, Heckausleger) | Einlese-Prüfung, Blender-Vorschau, Bilder |
| K6-3 | **Wasser und Ufer heller:** Wassermaterial der Welt (Farbe, Streuung, Uferstreifen) aufhellen | Bilder `L_World_Valley` |
| K6-4 | **Lage der Feueraufträge:** im Detailfenster unter dem Baum für Steilfeuerwaffen und Feuerunterstützungsverbände: Auftrag (Ziel, Art, Schuss abgegeben/gesamt), Zustand (Richten, Feuern, Stellungswechsel, Munition fehlt), Warteschlange | PIE-Test des Panels |
| K6-5 | **Artillerie richtet sich aus:** Turm bzw. Geschütz dreht zum Ziel, Rohr erhöht nach der Flugbahn (Station mit Rohrerhöhung, Rohr als eigenes Teil im Modell), zurück in Marschlage nach dem Auftrag | Test der Ausrichtung, Bilder |

## 4. Teil B – Feldbefestigung 2.0

### 4.1 Grundsätze

- **Eingraben ins Gelände** (Entscheidung): Gräben, Kampfstände und Bunker liegen in der Erde. Das Gelände wird an
  ihrer Stelle **im Material ausgeschnitten**: eine Grabmaske (Laufzeit-Textur in Weltkoordinaten, je Bauwerk ein
  gedrehtes Rechteck bzw. Abschnitt) verwirft die Bildpunkte des Geländes darüber. Das Bauwerksmodell bringt Wände,
  Sohle, Brustwehr und den Erdaufwurf mit, der den Schnittrand deckt.
- **Simulation:** Bodenhöhe im Grabenbereich = Sohle. Soldaten in einem Graben stehen und laufen auf der Sohle
  (begehbar), Deckung und Schutz wie bisher über den Schutzfaktor, dazu tief = Kopf unter der Brustwehr.
- **Karten ohne Gelände-Actor** (Testkarten mit Bodenplatte): dieselbe Maske im Bodenmaterial; sonst Rückfall auf
  die heutige aufgesetzte Darstellung.
- **Baumaterial** (Entscheidung): **Holz** = heutiges Baumaterial; **Beton** = neues Versorgungsgut, kommt per Lkw.
  Beton: mehr Schutz und Lebenspunkte, längere Bauzeit.

### 4.2 Meilensteine

| Nr. | Inhalt | Prüfung |
|---|---|---|
| FW-M1 | **Graben 2.0:** Abschnitte ca. 3 m, Eckstücke als Übergang (Knick bis 90°, Winkel aus der Zeichnung), **einheitliche Front** für die ganze Linie (eine Seite der Zeichnung, aus dem Schwerpunkt einmal bestimmt, umschaltbar), **flacher** (ca. 0,9 m) und **tiefer** Graben (1,8 m, Sohle mit Laufrost, Stufe zum Schießen) | Core-Test der Linienplanung, PIE |
| FW-M2 | **Eingraben und begehbar:** Grabmaske für Gelände und Bodenplatten, Bodenhöhe = Sohle, Soldaten laufen im Graben (Wege entlang der Achse), Ein-/Ausstiege | PIE `Trench` erweitert, Bilder |
| FW-M3 | **Bunker neu und Kampfstände, Holz/Beton:** Bunker neu (eingegraben, Decke mit Erdabdeckung, Scharten, Eingang über Graben), Kampfstände (Schützen-, MG-, Panzerabwehr-Kampfstand), je Holz- und Betonvariante; Gut Beton | Einlese-Prüfung, PIE `Bunker` |
| FW-M4 | **Einbau in Gräben:** Bauwerk an einen bestehenden Graben setzen – darüber, davor, dahinter oder hinein; die Vorschau rastet an der Grabenachse ein, der Grabenabschnitt bekommt eine Öffnung bzw. wird ersetzt, Soldaten gelangen vom Graben ins Bauwerk | PIE |
| FW-M5 | **Eingegrabene Bauwerke begehbar:** Unterstand, Bunker und Kampfstand ganz oder teilweise in der Erde; innen begehbar mit Schnittansicht wie Gebäude, Plätze an den Scharten | PIE |
| FW-M6 | **Tunnel und Verbindungsgänge:** Gang zwischen zwei Bauwerken/Gräben zeichnen, Soldaten wechseln gedeckt (nicht sichtbar, nicht beschießbar), Einsturz bei schwerem Treffer | PIE |
| später | **Unterirdische Räume** (Gefechtsstand, Lager, Sanitätsraum) – auf Wunsch des Benutzers zurückgestellt | – |

## 5. Entscheidungen (Benutzer 2026-11-13)

- Tiefe Gräben werden **ins Gelände gegraben**, nicht aufgeschüttet.
- Unter der Erde: **eingegrabene Bauwerke** und **Tunnel/Verbindungsgänge** jetzt; **unterirdische Räume später**.
- **Beton ist ein eigenes Versorgungsgut**, Holz bleibt das heutige Baumaterial.

## 6. Stand

**Teil A umgesetzt (2026-11-13)**, Einzelheiten in `docs/STATUS.md` (Abschnitt „Spieltest sechste Runde“):
K6-1 Kamerabereich und Licht der Modellschauen, K6-2 U-Boot, Hilfsschiffe und Hubschrauber, K6-3 Wasser und Ufer
heller, K6-4 Lage der Feueraufträge im Detailfenster, K6-5 Ausrichten der Steilfeuerwaffen (Seite und Höhe, eigenes
Rohrteil der Panzerhaubitzen). Offen: Sichttest des Benutzers; Mörserträger und Raketenwerfer ohne eigenes Rohrteil
(drehen nur, soweit sie eine Station haben).

**FW-M1 umgesetzt (2026-11-13)**, dazu der sichtbare Teil von FW-M2 (Grabmaske), weil ein tiefer Graben aufgesetzt
nicht darstellbar ist:

- **Linienplanung** (`UMilEngineeringSubsystem::PlanStructureLine`): Abschnittslänge je Bauwerk
  (`UMilStructureDefinition::LineSegmentLength`), mit Eckstück (`LineCorner`) je Strecke der Zeichnung eigene
  Abschnitte und an jedem Knick ein Eckstück auf der Winkelhalbierenden. **Einheitliche Front:** eine Seite der
  Zeichnung für die ganze Linie – die, die nach Länge überwiegend von den Bauenden weg zeigt (vorher je Abschnitt vom
  Schwerpunkt weg, daher die wechselnden Richtungen); Umdrehen wie bisher. Bis 80 Abschnitte je Linie.
- **Bauwerke** `DA_Structure_TrenchShallow` (Sohle 0,9 m) und `DA_Structure_TrenchDeep` (1,8 m, Schützenauftritt,
  Sandsäcke), je 3 m, mit `DA_Structure_TrenchCornerShallow/Deep`; Feld `DigDepth`, Grube `DigHalfExtent`. Modelle
  `build_structures.py` (`trench_dug`, `trench_corner`): Sohle mit Laufrost, verschalte Wände, Erde hinter den Wänden,
  Brust- und Rückenwehr; Wände und Wälle laufen 0,35 m über die Enden (keine Fugen, keine Lücken an Ecken).
- **Grabmaske** (`AMilTerrainActor::SetDig/RemoveDig`): je Geländekachel mit Grube eine Maskentextur 2048² (12,5 cm)
  in eigener Instanz von `M_MilTerrain` (jetzt maskiert, Parameter `DigMask`, `DigTileOrigin`, `DigTileSize`). Das
  Bauwerk meldet die Grube an, sobald sein Modell steht. Karten ohne Gelände-Actor: Modell um die Grabtiefe
  angehoben (aufgesetzt wie bisher).
- **Konsole** `MilSim.Fw.Trench [0|1]`: fertiger Zickzackgraben (flach/tief) 25 m vor dem Kamerafokus.
- **Tests** `MilSim.Game.Integration.TrenchLine` (Front einheitlich), `TrenchCorners` (3-m-Abschnitte, zwei Eckstücke,
  eine Seite), `TrenchDig` (Maske über jeder Grube, nicht unter der Brustwehr); Bilder `MilSimPerf.Fw.Trenches`
  (`Saved/Studio/Fw_*.png`).
- **Grenzen:** Kollision und Höhenfeld unverändert – Soldaten stehen noch auf Geländehöhe, nicht auf der Sohle
  (FW-M2); am offenen Linienende fehlt eine Stirnwand (man sieht kurz unter das Gelände; FW-M4 bringt End- und
  Anschlussstücke); der 12-m-Graben bleibt für Karten und Lastfälle.
