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

## 5a. Spieltest siebte Runde (Benutzer 2026-11-14)

Befunde des Benutzers: Schiffsmodelle durchsichtig; Bunker und Kampfstände fügen sich schlecht in flache und tiefe
Gräben; Grafikfehler an den Gräben; Artillerie dreht und hebt sich nicht sichtbar; Anzeige der Feueraufträge ohne
Daten. Entscheidungen: Gräben als **durchgehendes Netz**; Einbau **passend je Grabentiefe**.

| Nr. | Ursache | Behebung |
|---|---|---|
| K7-1 | `milkit.remove_hidden_faces` löschte eine Fläche, sobald über ihrem *Mittelpunkt* etwas auflag - die Markierungsstreifen auf der Mittellinie löschten das ganze Flugdeck; die Mittellinie der Träger reichte 1,8 Schiffslängen weit (schwebende Striche) | Fläche nur noch gelöscht, wenn Mitte **und alle Ecken** bedeckt sind; Mittellinie auf dem Deck; 38 Schiffs- und Flugzeugmodelle neu |
| K7-2 | Auf `L_World_Runtime` fahren die allgemeinen Panzerhaubitzen und Raketenwerfer - ohne Höhenrichtteil; die Haubitze schoss mit voller Ladung (1-2 Grad Erhöhung, erster Schuss sofort) | **Ladungen** (`MilSim::Shell::ChargeSpeed`, 8 Stufen): kleinste Ladung mit 15 % Reserve - 15-30 Grad auf üblichen Entfernungen, Flugzeit länger, Simulation und Rohr rechnen gleich; **Höhenrichtteile** für `DA_Vehicle_SPG` (Rohr), `DA_Vehicle_MLRS` (Werferkasten) und `DA_Vehicle_MortarCarrier` (Drehscheibe mit Mörser) |
| K7-3 | Abschnitt „Feuerunterstützung“ nur mit Geschütz in der Auswahl; Feueranforderung mit nur Fahrzeugen abgelehnt („keine eigenen Einheiten“) | ohne Geschütz in der Auswahl die **laufenden Feueraufträge der eigenen Seite** (`GetActiveFireMissions`) und die letzte Anforderung; nur Fahrzeuge gewählt: deren Besatzung fordert an |
| K7-4 | Feste 3-m-Modelle mit 35 cm Überstand, Eckstücke fester Form - an Knicken überlappten Bretter, Wälle und Sandsäcke | **Grabennetz** (`MilTrenchMesh.h`, `FMilTrenchLineState`, `RegisterTrenchLine`): Querschnitt (Sohle, Verschalung, Brust- und Rückenwehr, Schützenauftritt, Sandsäcke, Laufrost, Pfosten) entlang der Zeichnung mit **Gehrung** an jedem Knick; jedes Stück der Simulation zeichnet seinen Bereich (prozedurales Netz `SliceMesh`); Grube in kurzen Rechtecken (`SetDigGroup`), deckt auch die Knicke; Abzweige als Öffnung; Stirnwände an den Enden; gespeichert (`TrenchLine`, Zeichnung beim ersten Stück) |
| K7-5 | Kampfstand (0,8 m) und Bunker (1,5 m) mit anderer Sohle als der Graben, ohne Öffnung; das überbaute 3-m-Stück wurde ganz ausgeblendet, seine Grube blieb offen (Loch, blauer Himmel); Unreal spiegelt Blender-Modelle an Y - die Stirnwand des Eingangsgrabens lag innen, die Bunkertür 2,4 m neben dem Eingang; Spalt zwischen Boden und Wand der Kampfstände (weicher Rand der Grabmaske) | **Einbau-Modelle je Grabentiefe** (`<Definition>_InShallow/_InDeep`: Durchgang in beiden Seitenwänden mit Verschalung und Stufen zur Grabensohle; `_DoorShallow/_DoorDeep`: Stufen an der Tür zum Verbindungsgraben; je mit Schnittansicht), `FMilStructureState::AttachVariant`; überbaute Stücke sparen nur den Grundriss aus (`CoveredBy`, `ApplyCover`), Sohle daneben weiter die des Grabens; Endstück im Eingangsgraben gedreht, Bunkereingang `(-230, 120)`; Grabmaske der Bauwerke 8 cm innerhalb der Grube; Tunnel beginnen am Rand der Bauwerke |

Außerdem: Export der Bauwerksmodelle wiederholt bei gesperrter Datei (Virenscanner); `Prop.carve` verdichtet das
Netz (sonst verrutschten die Farben später angefügter Teile).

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

**FW-M2 umgesetzt (2026-11-13): Gräben begehbar.**

- **Sohlenhöhe** `MilSim::Structure::FloorDrop` (Kern, Test `MilSim.Core.Fieldworks.FloorDrop`): in der Grube volle
  Grabtiefe, quer zur Achse bis 15 cm vor der Wand, dann über 35 cm auslaufend (Ein- und Ausstieg über die Wand);
  längs 40 cm über das Ende hinaus – an Fugen und Ecken übernimmt der Nachbar, am offenen Linienende steigt der
  Soldat aus. `UMilEngineeringSubsystem::GetFloorDropAt` (größtes Maß aller fertigen Gruben am Ort, über das
  Bauwerksraster) und `GetFloorDropOfUnit` (billig für alle, die in keinem eingegrabenen Bauwerk stehen). Nur mit
  Grabmaske (Gelände-Actor); auf Karten mit Bodenplatte bleibt alles auf Geländehöhe.
- **Darstellung:** Soldaten (Actor und Instanzen) werden um die Sohlenhöhe tiefer gezeichnet – im flachen Graben
  kniet der Soldat mit der Waffe über der Brustwehr, im tiefen steht er ganz in der Grube. Die Simulation behält
  die Geländehöhe; Deckung und Sicht kommen weiter aus Bauwerk, Deckungssektor und Haltung (S-M6/S-M7).
- **In die Grube rücken:** Wer ruhend (ohne Weg) im Grundriss eines fertigen eingegrabenen Grabens auf dem Wall
  steht, rückt bei der Zuordnung (alle 0,5 s) in die Grube, 25 cm vor die Wand.
- **Wege entlang der Achse:** Beim eingegrabenen Graben ist nur die Grube Grabenfläche des Navmesh
  (`UMilNavArea_Trench`), nicht die Wälle – der gedeckte Marsch läuft auf der Sohle.
- **Abschnittszahl aufgerundet** (Linienplanung mit Eckstück): Ein Abstand über die Modelllänge ließ Lücken in Grube
  und Wand (bis 4,5 m bei gerundeter Zahl); jetzt höchstens 3,3 m.
- **Tests** `MilSim.Game.Integration.TrenchWalk` (Soldat auf der Brustwehr rückt in die Grube, steht 1,8 m tief;
  entlang der ganzen Zickzacklinie durchgehend auf der Sohle); Bilder `MilSimPerf.Fw.Trenches` mit Soldaten.
- **Grenzen:** Fahrzeuge fahren über Gräben auf Geländehöhe; die Sichtlinie rechnet weiter von der Geländehöhe
  (das Knien in der Stellung bildet die Deckung nach); im tiefen Graben steht niemand auf dem Schützenauftritt.

**FW-M3 umgesetzt (2026-11-13): Bunker neu, Kampfstände, Holz und Beton.**

- **Gut Beton** `MilSim.Supply.Concrete`, `DA_Supply_Concrete` (Einheit 50 kg / 0,02 m³, PLATZHALTER), zugelassen
  auf Transport- und Pionier-Lkw (Pionier-Lkw führt 15 Einheiten), Startbestand der Depots (`EditorDepotStock` 300,
  Testkarten über `Scripts/Python/add_concrete.py`). Feld `UMilStructureDefinition::BuildSupply` (leer = Baumaterial):
  aus diesem Gut wird `BuildMaterial` bezahlt; die Baustelle meldet „Beton fehlt“ bzw. „Baumaterial fehlt“.
- **Bunker:** `DA_Structure_Bunker` heißt jetzt „Bunker Holz“ und hat ein neues Modell (Rundholzwände, Balkendecke,
  dick mit Erde abgedeckt, zwei Scharten mit Kanthölzern, Sandsäcke, Eingang hinten mit Splitterschutz, Ofenrohr);
  neu `DA_Structure_BunkerConcrete` „Bunker Beton“ (gefaster Betonkörper, überstehende Decke, abgestufte Scharten mit
  Kragen, Splitterschutzwand am Eingang, Erdanschüttung) – besserer Schutz, doppelte Haltbarkeit, Sprengladungen
  schaden halb so viel, braucht Beton.
- **Kampfstände** je Holz und Beton: Schützen (2 Plätze), MG (Schütze und Helfer) und Panzerabwehr (breite Scharte),
  `DA_Structure_FightPos{Rifle,MG,AT}{Wood,Concrete}`. 0,8 m eingegraben (Grube = Innenraum, Grabmaske wie beim
  Graben), Decke mit Erdabdeckung, Scharte nach vorn, Eingang hinten; Modelle `build_structures.py` (`fight_pos`,
  `bunker_wood`, `bunker_concrete`; Vorschau `--fw`). Beton schützt besser und hält länger, dauert länger.
- **Konsole** `MilSim.Fw.Positions`: beide Bunker und die sechs Kampfstände fertig in einer Reihe vor die Kamera.
- **Zwei Höhenfehler aller gebauten Bauwerke behoben** (beim Bunker sichtbar, beim flachen Graben kaum):
  (1) `CreateSite` setzte den Actor auf den Boden, Szenario und Ortschaften in halbe Höhe – gebaute Bauwerke steckten
  um die halbe Höhe im Gelände; jetzt wie das Szenario (auch `PlaceFinishedStructure`). (2) Das Modell hängt am
  skalierten Platzhalterquader (Skalierung absolut, Ort relativ) – sein Höhenversatz wurde mit der Quaderhöhe
  multipliziert (Bunker 1,3 m zu tief, Graben 12 cm zu hoch); jetzt durch die Skalierung geteilt. Zusammen stand ein
  gebauter Bunker bisher rund 2,4 m im Boden.
- **Einlesen:** `import_structure_models.py` stellt bei vorhandenen Assets die gespeicherte Einleseeinstellung auf
  „Eckpunktfarben ersetzen“ – der neue Holzbunker kam sonst weiß an.
- **Tests** `MilSim.Core.Fieldworks.FightPositions` (Inhalte, Gut, Plätze in der Grube), `MilSim.Game.Integration.
  ConcreteBuild` (Betonkampfstand verbraucht Beton aus dem Pionier-Lkw, der zweite bleibt am Beton hängen); Bilder
  `MilSimPerf.Fw.Trenches` (Stellungen).
- **Grenzen:** Bunker noch nicht eingegraben und innen nicht begehbar (FW-M5); Kampfstände nicht an Gräben angeschlossen
  (FW-M4); die Scharte ist Darstellung – Sicht und Schuss rechnen wie bei den bisherigen Stellungen über Deckungssektor
  und Schutzwerte.

**FW-M4 umgesetzt (2026-11-13): Einbau in Gräben, Stirnwände.**

- **Einrasten** (`UMilEngineeringSubsystem::SnapToTrench`, `FMilTrenchSnap`): Bauwerke mit `bTrenchAttach` (Bunker
  Holz/Beton, die sechs Kampfstände, Unterstand am Graben) rasten in der Bauvorschau an einem fertigen, eingegrabenen
  Grabenabschnitt in der Nähe des Mauszeigers ein (`EMilTrenchAttach`):
  - **hinein** (Mauszeiger auf der Achse): auf die Mitte des Abschnitts; die Grabenstücke unter dem Bauwerk werden
    nach Fertigstellung **überbaut** (Modell aus, Grube und Grabenweg bleiben – der Graben führt seitlich hinein; die
    Sohlenhöhe ist dort die des Bauwerks);
  - **darüber** (mit Alt): auf den Graben gesetzt, der Graben bleibt;
  - **davor** (vor der Brustwehr): neben dem Abschnitt, Front wie der Graben; ein **Verbindungsgraben**
    (`LineConnector`, 1-m-Stücke) führt vom Graben zum Eingang (`EntranceOffset`), der Abschnitt wird zum **Abzweig**
    (Modell `<Definition>_JunctionFront` mit Öffnung in Wand, Brustwehr und Schützenauftritt);
  - **dahinter**: hinter dem Graben mit dem Eingang zum Graben (Unterstand, Rundumverteidigung), Verbindungsgraben,
    Abzweig nach hinten (`_JunctionRear`).
  Die Vorschau zeigt Art und Verbindungsgraben; der Bauplatz zählt Grabenstücke nicht als Überlappung.
- **Bauen** (`StartBuildAttached`): Bauwerk und Verbindungsgraben als eine Folge derselben Soldaten (wie der
  Linienbau); ist das Bauwerk fertig, werden die Grabenstücke umgestellt (`FMilStructureState::TrenchVariant`,
  `AMilStructureActor::SetTrenchVariant`, gespeichert). Befehl über `FMilOrderOptions::TrenchAttach`.
- **Stirnwände:** Gräben nach Zeichnung bekommen an beiden offenen Enden ein Stück mit geschlossener Wand
  (`LineEnd`, `DA_Structure_TrenchEndShallow/Deep`; im tiefen Graben mit Steigbrettern) – man sieht nicht mehr unter
  das Gelände.
- **Modelle** (`build_structures.py`): `trench_end`, `trench_connector`, `trench_dug(depth, opening)`; Kampfstände mit
  Eingang in der Mitte der Rückseite (ohne Splitterschutz davor), Bunker mit Splitterschutz neben der Tür.
- **Konsole** `MilSim.Fw.Attach`: tiefer Graben mit Schützenkampfstand hinein, MG- und Panzerabwehr-Kampfstand davor,
  Bunker dahinter.
- **Tests** `MilSim.Game.Integration.TrenchAttach` (alle vier Arten, Verbindungsgraben auf Grabentiefe, Sohle im
  Bauwerk, belegte Abschnitte rasten nicht erneut ein), `TrenchCorners` (Stirnwände nach außen); Bilder
  `MilSimPerf.Fw.Trenches` (`Fw_11` bis `Fw_14`).
- **Grenzen:** Ein Bauwerk am Graben, das beim Speichern noch im Bau ist, stellt den Graben nach dem Laden nicht mehr
  um; im überbauten Abschnitt liegt die Grabensohle (tiefer Graben 1,8 m) tiefer als die des Kampfstands (0,8 m) –
  eine Stufe an der Wand; „dahinter“ dreht das Bauwerk immer zum Graben; Abzweig nur einer je Abschnitt.

**FW-M5 umgesetzt (2026-11-13): eingegrabene Bauwerke begehbar.**

- **Eingegraben:** Bunker Holz und Beton 1,5 m in der Erde (Decke 0,55 m über Gelände, Scharten knapp darüber,
  Höhe über Gelände 1,3 m statt 2,2 m), Unterstand ganz in der Erde (Sohle 1,8 m wie der tiefe Graben, Decke knapp
  über dem Gelände unter einem flachen Erdhügel); Grube = Innenraum (`DigDepth`, `DigHalfExtent`), Sohlenhöhe wie
  bei Gräben. Kampfstände bleiben 0,8 m eingegraben (teilweise). Modelle `build_structures.py` (`bunker_dug`,
  `dugout_dug`, Einrichtung `room_interior`/`bunk`: Pritschen, Tisch, Ofen, Munitionskisten; Tür hinten zur Sohle,
  Stufe zur Grabensohle; Vorschau `--fw5`). Die FW-M3-Bunker bleiben als `bunker_wood_fw3`/`bunker_concrete_fw3`.
- **Eingangsgraben:** frei gebaute Bunker und Unterstände bekommen vom Eingang nach hinten 2,7 m tiefen Graben
  mit Stirnwand und Steigbrettern (`UMilStructureDefinition::EntranceTrench`, `EntranceTrenchEnd`,
  `EntranceTrenchLength`; `UMilEngineeringSubsystem::PlanEntrance`). Bau als Folge derselben Soldaten wie beim
  Linienbau, Anzeige in der Bauvorschau. Am Graben gebaut (FW-M4) führt weiter der Verbindungsgraben zum Eingang.
- **Besetzen:** Bunker, Kampfstände und Unterstand sind besetzbar wie Gebäude (`IsOccupiable`, `FindOccupiableAt`;
  Rechtsklick mit Soldaten = besetzen). Plätze an den Scharten (`EMilSlotKind::Window` mit Schussfeld: Bunker vier
  zu 35°, Schützenkampfstand zwei zu 40°, MG 35°, Panzerabwehr 45°) - sichtbar, schießen nur im Sektor; Innenplätze
  (`Interior`: Bunker zwei, Unterstand vier, Helfer im MG-/Panzerabwehrkampfstand) - verdeckt, nicht beschießbar. Die
  Soldaten gehen zum Eingang hinter dem Bauwerk und werden auf ihren Platz gesetzt; sie stehen auf der Sohle. Im ganz
  eingegrabenen Bunker kniet niemand automatisch.
- **Schnittansicht:** beim nahen Zoom (Kameraabstand unter etwa 25 m, Gebäude ab 40 m) zeigt das Bauwerk sein Modell
  `<Definition>_Cut` - alles über 0,15 m abgeschnitten, Schnittflächen geschlossen (`Prop.cut_above`), beim Unterstand
  0,04 m. `AMilStructureActor::SetRoofCut`, `FMilStructureState::bCutaway`; verdeckte Insassen werden dann gezeigt
  (`IsShownInCutaway`, nur Darstellung - für den Gegner bleiben sie verdeckt).
- **Unterstand im Baumenü:** `DA_Structure_Dugout` stand nicht in `StructureDefinitions` (nur Szenario) - jetzt baubar.
- **Tests** `MilSim.Game.Integration.DugIn` (Inhalte, Eingangsgraben auf Grabentiefe, sechs Schützen besetzen den
  Bunker - vier an den Scharten sichtbar, zwei innen verdeckt, alle auf der Sohle; Schnittansicht zeigt die Verdeckten;
  Unterstand alle drei verdeckt); Bilder `MilSimPerf.Fw.Trenches` (`Fw_15` bis `Fw_17`).
- **Grenzen:** Die Plätze sind feste Punkte (kein freies Laufen im Innenraum); Sicht und Schuss rechnen weiter von der
  Geländehöhe, die Scharte wirkt über das Schussfeld des Platzes; Bunker „hinein“ in einen tiefen Graben: Sohle 1,5 m
  gegen 1,8 m, die Seitenwände des Bunkers haben keine Öffnung zum Graben; im Bunker gibt es keinen Auftritt - die
  Besatzung steht an der Scharte auf der Sohle (Kopfhöhe knapp über dem Gelände).

**FW-M6 umgesetzt (2026-11-14): Tunnel und Verbindungsgänge.** Damit ist Teil B des Kapitels FW abgeschlossen
(unterirdische Räume bleiben auf Wunsch des Benutzers zurückgestellt).

- **Bauwerk** `DA_Structure_Tunnel` „Tunnel (Abschnitt 3 m)“ (`UMilStructureDefinition::bTunnel`, `TunnelDepth` 2 m,
  `MinBlastDamage` 140; 1500 Soldaten-Sekunden und 6 Baumaterial je Abschnitt, PLATZHALTER-Werte). Gezeichnet wie
  ein Graben (Linienbau); beide Enden müssen in einem eingegrabenen Bauwerk bzw. Graben liegen
  (`FindTunnelEnd`), sonst ist die Planung ungültig („Tunnel braucht an beiden Enden …“). Ein Tunnel wird nur ganz
  gebaut. Er darf unter Bauwerken, Gräben und Hindernissen hindurch (kein Navmesh nötig), nicht unter Wasser.
- **Tunnel** (`FMilTunnelState`, `GetTunnels`, `IsTunnelOpen`): Abschnitte, Weg über die Abschnittsmitten, Enden;
  offen, wenn alle Abschnitte fertig sind und keiner eingestürzt ist. Wer über einem Tunnel steht, steht nicht darin
  (keine Zuordnung, kein Schutz).
- **Durchgang** (`StartTunnelTransit`, aus den Befehlen Bewegen und Besetzen): Soldaten bis 30 m vom Mundloch, deren
  Ziel am anderen Ende liegt (bis 25 m vom Mundloch oder im Bauwerk am Ende), gehen zum Mundloch (Besatzer des
  Bauwerks am Mundloch gleich hinein) und gebückt mit 1,2 m/s durch den Tunnel - **verdeckt und nicht beschießbar** wie
  innen im Gebäude. Am anderen Ende setzen sie den Auftrag fort (besetzen bzw. weiter zum Ziel). Die übrigen Soldaten
  des Befehls gehen wie bisher oben.
- **Einsturz:** Granatwerfer (110) und leichtere Wirkungen schaden dem Tunnel nicht; Artillerie, Sprengladung und
  Bomben (ab 140) nahe über einem Abschnitt lassen ihn einstürzen. Wer dort ist, wird verschüttet (70 % der
  Lebenspunkte), wer auf den Einsturz zugeht, kehrt um, wer ihn hinter sich hat, geht weiter. Der Tunnel ist zu.
- **Darstellung** (`build_structures.py`): an der Oberfläche eine Erdspur mit Luftschacht je Abschnitt; Schnittansicht
  (`_Cut`, nahe Kamera) schneidet das Gelände über dem Gang aus und zeigt den abgestützten Gang mit den Durchgehenden
  auf der Sohle; eingestürzt ein Erdfall (`_Destroyed`).
- **Speichern:** Abschnitte merken ihren Tunnel (`FMilSavedStructure::Tunnel`), beim Laden wird er wieder angemeldet.
  Dabei behoben: Geladene Bauwerke standen um die halbe Höhe zu tief (derselbe Fehler wie beim Bauen in FW-M3).
- **Konsole** `MilSim.Fw.Tunnel`: tiefer Graben und Bunker mit fertigem Tunnel vor der Kamera.
- **Tests** `MilSim.Game.Integration.Tunnel` (Planung ohne Enden ungültig, Speichern und Laden, Besetzen durch den
  Tunnel, verdeckt unterwegs, Granatwerfer hält, schwerer Treffer: eingestürzt, Rückkehrer, kein neuer Durchgang);
  Bilder `MilSimPerf.Fw.Trenches` (`Fw_18` Spur, `Fw_19` Schnitt).
- **Grenzen:** Soldaten im Tunnel werden beim Speichern nicht gemerkt (nach dem Laden stehen sie an ihrer Stelle über
  dem Tunnel); Durchgang nur, wenn der Soldat schon nahe am Mundloch ist - die Wegsuche plant Tunnel nicht ein;
  Fahrzeuge nutzen keine Tunnel; ein eingestürzter Abschnitt wird nicht wieder aufgebaut (neu zeichnen).

**Spieltest siebte Runde umgesetzt (2026-11-14)**, §5a: K7-1 Schiffe, K7-2 Artillerie (Ladungen, Höhenrichtteile),
K7-3 Anzeige der Feueraufträge, K7-4 Grabennetz, K7-5 Einbau je Grabentiefe. Tests `MilSim.Core.Fieldworks.TrenchMesh`,
`MilSim.Core.Ballistics.Charge`, `MilSim.Game.Integration.TrenchNet`; Bilder `MilSimPerf.Fw.Trenches` (neu
`Fw_14 Einbau_Hinein_Oben`), `MilSimPerf.ModelShow`. Grenzen: Einzelne Gräben ohne Linie (12-m-Graben, Szenario)
behalten das feste Modell; beim Einbau „hinein“ gilt eine Stufe zwischen Sohle des Bauwerks und des Grabens (Kampfstand
0,8 m im tiefen Graben: 1 m, mit Stufen); Mörsertrupps (Infanterie) zeigen das Ausrichten nicht.
