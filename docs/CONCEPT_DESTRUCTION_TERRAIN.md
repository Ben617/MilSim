# Kapitel ZG – Zerstörung und Gelände (2026-11-27)

## Wünsche des Benutzers (2026-11-27)

> „die karte soll zerstört werden können (einsturz von brücken / häusern), einschläge von großen granaten
> hinterlassen spuren, fzg hinterlassen spuren. ich will realistische wiese und felder für den anfang. danach
> verbessere die ansicht der straße"

> „zudem will ich die Kartengröße später nochmal erhöhen"

Vorgemerkt, nicht Teil dieses Kapitels: **Kartengröße erhöhen** (heute bis 20 × 40 km, `L_World_Brigade`).

## Entscheidungen (Benutzer 2026-11-27)

| Frage | Entscheidung |
|---|---|
| Einsturz | **Physik:** Die Bauteile fallen als Physikkörper (Chaos) |
| Krater | **Große Einschläge als Mulde, kleine nur als Bild** |
| Wiese und Felder | **Selbst in Blender** erzeugt (Gras, Feldfrüchte), Material aus Rauschmustern |
| Dauer der Spuren | **Ganzes Gefecht mit Obergrenze**, die ältesten verschwinden zuerst; im Spielstand |

## Ausgangslage (geprüft)

- **Häuser:**
  - Schadensstufen 0 bis 3 mit stehenden Geschossen, Einsturzschaden für Soldaten darin, Brand, Durchbrüche.
  - Trümmer (`AMilStructureActor::SetRubble`) sperren Fahrzeuge; Infanterie passiert.
  - Bild: Bei Stufe 3 springt das Haus auf einen flachen braunen Quader.
- **Brücken:**
  - Beschuss und Sprengung zerstören sie (`DestroyStructure` → `SetGapBlocked`); wer darauf steht, stürzt ab
    (`CollapseBridge`).
  - Bild: ein „_Destroyed“-Modell, falls vorhanden, sonst ein flacher Quader.
- **Einschläge:** Staub und Rauch (`UMilFxSubsystem`), keine bleibende Spur.
- **Fahrzeuge:** keine Spuren.
- **Gelände:** Prozedurales Netz je Kachel mit Eckpunktfarbe nach Untergrund (`M_MilTerrain`). Vegetation aus der
  Landnutzung als Instanzen nur auf nahen Kacheln (`UMilVegetationComponent`): Bäume, Büsche, Hecken. Weder Gras
  noch Feldfrüchte.
- **Straßen:** flache Bänder mit einer Farbe (`AMilRoadActor`).

## Grundsatz: Bild und Simulation getrennt

**Die Physik betrifft nur das Bild.** Das Gefecht kennt weiter nur die festen Zustände: Schadensstufe, Trümmer,
gesperrte Lücke, Krater als Deckung. Fallende Bauteile treffen niemanden und sperren nichts. Sonst wären Gefechte
nicht mehr reproduzierbar: Physik rechnet auf jedem Rechner leicht anders, und Spielstände ließen sich nicht
verlässlich laden.

## Meilensteine

| Nr. | Inhalt | Prüfung |
|---|---|---|
| **ZG-M1** Einsturz Häuser | Bei Stufe 3 werden die Bauteile des Hauses (Wände, Decken, Dach) einzeln zu Physikkörpern, mit Anstoß vom Einschlag weg. Staubwolke. Nach dem Liegen frieren sie ein und bleiben als Trümmer, darunter ein Trümmerberg im Werkstoff des Hauses statt des Quaders. Teileinsturz: Bei Stufe 2 fällt das oberste Geschoss. Obergrenze gleichzeitig fallender Teile (PLATZHALTER 600); darüber sinken die Teile ohne Physik ab | Test: Zerstören erzeugt Teile, die einfrieren; Obergrenze hält; Gefecht bitgleich. Sichttest |
| **ZG-M2** Einsturz Brücken | Das Brückendeck zerfällt in Felder, die brechen und fallen, mit Spritzwasser. Prüfen, ob schwere Waffen (Artillerie, Bomben) Brücken zerstören können, sonst die Werte anpassen | Test: Brücke unter Artilleriefeuer stürzt ein; Lücke gesperrt. Sichttest |
| **ZG-M3** Krater | Ab einem Kaliber bzw. einer Sprengwirkung (PLATZHALTER: Sprengradius ≥ 8 m, also ab 105 mm): Mulde mit aufgeworfenem Rand und Brandfleck. Sie gibt Deckung und bremst Fahrzeuge (Untergrund „Krater“). Kleinere Einschläge hinterlassen nur einen Fleck. Das Höhenfeld bleibt unverändert, Sichtlinien also auch. Obergrenze 2 000 Mulden und 6 000 Flecken, im Spielstand | Test: Einschlag erzeugt Mulde mit Deckung; Obergrenze; Speichern/Laden. Sichttest |
| **ZG-M4** Fahrzeugspuren | Ketten- und Reifenspuren nach Untergrund: Erde, Wiese und Schnee deutlich, Schotter schwach, Asphalt keine. Ein Spurstück je 2 m Fahrt als Instanz, flach aufs Gelände gelegt. Obergrenze 20 000, im Spielstand | Test: Fahrt erzeugt Spuren nach Untergrund; Obergrenze; Kosten im Lastfall Mech. Sichttest |
| **ZG-M5** Wiese | Geländematerial mit Rauschmustern in zwei Maßstäben, Farbschwankung und Ernteflecken. Grasbüschel (Blender, drei Arten) als Instanzen auf nahen Kacheln mit Wind, ausgedünnt mit der Entfernung, nach Grafikstufe | Grafik-Lastfall; Sichttest |
| **ZG-M6** Felder | Je Parzelle eine Nutzung: gepflügt, Weizen, Mais, Raps, Stoppel, Grünland. Furchen in Feldrichtung im Material, Feldfrüchte (Blender) als Instanzen in Reihen. Nur Bild: Die Simulation liest weiter den Untergrund | Grafik-Lastfall; Sichttest |
| **ZG-M7** Straßen | Asphalt mit Fahrbahnmarkierung und Bankett, Landstraße, Schotterweg mit Spurrillen und Grasnarbe in der Mitte, saubere Kreuzungen und Brückenanschlüsse | Sichttest |
| **ZG-M8** Abschluss | Alle Lastfälle der Simulation und Grafik-Lastfall, Doku | Lastfälle im Budget |

## Risiken

- **Physik bei vielen Einstürzen:** Ein Artillerieschlag auf einen Ort kann viele Häuser zugleich einstürzen
  lassen. Dagegen helfen die Obergrenze und das Einfrieren, gemessen im Grafik-Lastfall.
- **Blender-Gras und Feldfrüchte:** Die Wirkung hängt stark an Dichte und Wind. Der Sichttest entscheidet.
- **Abziehbilder auf dem Gelände:** Deferred Decals auf dem prozeduralen Netz kosten je Bild. Deshalb sind Spuren
  flache Instanzen und keine Decals.

## Umsetzung

- **ZG-M1 (2026-11-27):**
  - `UMilDebrisSubsystem` (neu): Bauteile in Stücke bis 1,6 m (`SplitPart`, höchstens sechs je Teil),
    höchstens 260 Stücke je Einsturz.
  - Die Stücke sind Physikkörper mit Anstoß vom Einschlag weg (`AMilStructureActor::SetCollapseFrom` aus
    `ApplyExplosion`). Sie frieren nach dem Liegen bzw. nach 8 s ein.
  - Budget: 600 fallende Stücke, 8 000 Stücke insgesamt; die ältesten Einstürze verschwinden zuerst.
  - Die Stücke antworten auf keinen Abfragekanal und kollidieren nur mit einer unsichtbaren Bodenplatte je
    Einsturz (PhysicsBody).
  - Teileinsturz (`SetStandingFloors`) lässt die oberen Geschosse fallen, der Volleinsturz (`SetDestroyedVisual`)
    alles. Der Schuttsockel ist 60 cm hoch statt 1,2 m.
  - Tests: `MilSim.Game.Destruction.Split`, `MilSim.Game.Integration.Collapse`. Fight bitgleich.
  - **Nicht gespeichert:** Nach dem Laden liegen Häuser wieder als Schuttsockel ohne Stücke da.
- **ZG-M2 (2026-11-27):**
  - `AMilStructureActor::CollapseBridgeDeck`: Das Deck zerfällt in Felder von etwa 6 m mit Fahrbahn und Geländern.
    Die Auflager (je 4 m) bleiben, die Felder fallen bis zum Flussbett. Dazu Spritzwasser.
  - 155 mm zerstört die 24-m-Brücke nach 17 Treffern (Werte unverändert).
  - Test `MilSim.Game.Integration.BridgeCollapse`.
- **ZG-M3/M4 (2026-11-27), `UMilGroundMarksSubsystem`:**
  - **Modelle:** `Scripts/Blender/build_ground_marks.py` baut Krater (Mulde über dem Gelände: Grund 3 cm, Rand bis
    30 cm, Auswurf), Brandfleck, Ketten- und Reifenspur. Eingelesen werden sie mit
    `Scripts/Python/import_ground_marks.py` nach `/Game/MilSim/Art/Ground`, Material `M_MilFoliage`.
  - **Einschläge:** Grundlage ist `UMilCombatSubsystem::OnExplosion`.
    - Ab 20 m Wirkungsradius (Feldgeschütz, 155 mm, Bomben) entsteht ein Krater mit Radius 6 % des
      Wirkungsradius, 1,2 bis 6 m.
    - Er bringt vier Deckungspunkte am Innenhang (liegend, Exposure 0,35) und bremst Landfahrzeuge: Kette ×0,7,
      Rad ×0,45.
    - Darunter entsteht ein Brandfleck. Luftdetonationen (über 5 m über Grund) und Wasser hinterlassen nichts.
    - Schalter `MilSim.GroundMarks.Craters 0`: nur Flecken.
  - **Spuren:**
    - Je 2 m Fahrt eines Landfahrzeugs ein Stück in Fahrzeugbreite, nicht auf Straße und Wasser.
    - Ein Sprung über 12 m (Aufsetzen, Laden) bleibt ohne Spur.
    - Auf das Gelände geneigt; aus über 600 m Entfernung ausgeblendet.
  - **Obergrenzen:** 2 000 Krater, 6 000 Flecken, je 20 000 Ketten- und Reifenspuren; darüber ersetzt das neueste das
    älteste.
  - **Spielstand:** `UMilSaveGame::GroundMarks`. Die Krater wirken nach dem Laden wieder, auch als Deckung.
  - **Lastfälle:** Ergebnisse bitgleich mit und ohne Krater (Combined 11 309 / 1 449, Armor 18 803 / 609); Fight
    bitgleich.
  - Test `MilSim.Game.Integration.GroundMarks`.
- **ZG-M5/M6 (2026-11-27), Wiese und Felder:**
  - **Pflanzen:** `Scripts/Blender/build_crops.py` baut hohes Gras mit Rispen, Wiesenblumen, Getreide mit Ähren,
    Mais (2,1 m), Raps mit Blütenständen, junge Saat und Stoppel. Eingelesen werden sie mit
    `import_vegetation_models.py`, die Darstellungssätze `DA_Visual_*` legt `create_visual_content.py` an
    (27 Sätze).
  - **Streuregel:** Neues Feld `FMilVegetationRule::FieldCrop` setzt die Fruchtart des Schlags aus
    `MilSim::TerrainLook::FieldParcelAt`: 0 gepflügt, 1 Getreide, 2 grüne Saat, 3 Raps, 4 Stoppel, 5 Mais (jeder
    dritte Schlag der grünen Saat), 6 Grasstreifen am Schlagrand. Die Früchte lassen den Randstreifen frei
    (`MilSim::Vegetation::MatchesFieldCrop`).
  - **Regeln in `DefaultGame.ini`:**
    - Wiese: Gras wie bisher, dazu hohes Gras (900/ha) und Wiesenblumen (300/ha).
    - Felder: je Frucht 1 500 bis 2 000/ha und Gras am Rand.
    - Sichtweite 90 bis 180 m; dahinter zeigt der Boden die Farbe der Frucht.
  - **Nur Bild:** Die Simulation liest weiter den Untergrund.
  - Test `MilSim.Core.Vegetation.FieldCrops`. Die Kosten auf der Grafikkarte prüft der Sichttest; die Dichte
    hängt an der Grafikstufe.
- **ZG-M7 (2026-11-27), Straßen:**
  - Jede Straße ist ein durchgehendes Band (`AMilRoadActor::BuildRibbon`, prozedurales Netz, Material
    `M_MilTerrain`) statt je Abschnitt einer flachen Platte mit dem Wassermaterial.
  - Reihen liegen alle 6 m und an jedem Punkt; an Knicken ist die Richtung gemittelt und die Breite gestreckt (ohne
    Lücke).
  - Jede Ecke folgt dem Linienzug (Brücken) und liegt nie unter dem Gelände (Querneigung).
  - **Querschnitt** (`MilSim::Roads::CrossSection`):
    - Land- und Fernstraße: Bankett aus Schotter (75 cm), Randlinien, Belag, Leitlinie in der Mitte (6 m Strich,
      12 m Lücke).
    - Ortsstraße: Bordsteine.
    - Feldweg: Grasrand, zwei Fahrspuren, Grasnarbe in der Mitte.
    - Leichte Fleckigkeit des Belags je Reihe.
  - **Kreuzungen:** Die höhere Klasse liegt 1 cm höher (Fernstraße 7 cm, Feldweg 4 cm über dem Gelände).
  - Navmesh-Flächen und Untergrund unverändert. Test `MilSim.Game.Integration.RoadRibbon`.
  - **Unerklärter Befund:** Ohne die alten Platten je Abschnitt verliert im Test `VehicleCrossing` die Hälfte der
    Fahrzeuge auf der Talkarte reproduzierbar ihren Weg, obwohl die Platten weder Kollision noch Navigation haben.
    Die Platten bleiben deshalb bestehen, nur unsichtbar. Schalter `MilSim.Roads.Ribbon 0`: Platten statt Band.
  - Offen: keine Straßenschilder und Leitpfosten.
- **ZG-M8 (2026-11-27), Kreuzungen und Abschluss:**
  - **Kreuzungen ausgeformt** (`AMilRoadActor::ShapeJunctions`): Einen Schritt nach der Anmeldung der Straßen
    (`UMilSurfaceSubsystem::ShapeRoadJunctions`) baut jede Straße, die eine andere berührt, ihr Band neu.
    - Rang: Fernstraße vor Landstraße vor Ortsstraße vor Feldweg (`MilSim::Roads::JunctionRank`), bei gleichem Rang
      entscheidet der Name des Actors (fest).
    - Die unterlegene Straße lässt ihre Vierecke innerhalb der stärkeren weg. Reicht ein Viereck nur mit einer Ecke
      hinein, liegt es 2 cm tiefer (kein Flimmern bei gleicher Höhe).
    - Die stärkere Straße unterbricht im Mund einer einmündenden **befestigten** Straße Randlinien, Leitlinie,
      Bankett und Bordstein (Farbe `FBand::JunctionColor` = Belag). Ein einmündender Feldweg unterbricht nichts.
    - Nahe an anderen Straßen liegen die Reihen alle 1,5 m statt 6 m (`JunctionStepCm`), damit die Kanten sauber sind.
    - Gefunden werden Nachbarn über das vorhandene Teilstück-Raster (Zellen mit mehr als einer Straße).
    - Nur Bild; Schalter `MilSim.Roads.Junctions 0` (überlagert wie ZG-M7). Test `MilSim.Game.Integration.RoadJunction`.
  - **Testkorrektur `RoadsBridges`:** Nach mehreren vorherigen Karten im selben Lauf kam die Straßenfläche erst nach
    der Wartezeit im Navmesh an (der Umbau hatte nach 0,5 s noch nicht begonnen; auch mit abgeschalteten
    Kreuzungen). Der Test wartet jetzt bis zu 10 s auf den Straßenweg.
  - **Lastfälle:** alle 28 gemessen, Kapitel ZG ohne messbare Kosten; Krater verändern den Lastfall Recon (gewollt).
    Werte in `docs/PERFORMANCE.md`, „Kapitel ZG abgeschlossen“.
  - **Kapitel ZG abgeschlossen.** Offen: Sichttest, Trümmerstücke im Spielstand, Straßenschilder und Leitpfosten.
- **ZG-M9 (2026-11-27), Nachzügler:**
  - **Trümmer im Spielstand** (`FMilSavedDebris` in `UMilSaveGame::Debris`): Die liegenden Stücke aller Einstürze
    werden mit Lage, Modell und Werkstoff gespeichert (bei eingefärbten Werkstoffen Elternmaterial und Farbton
    `Color`). Noch fallende Stücke werden in ihrer jetzigen Lage gespeichert. Beim Laden räumt
    `UMilDebrisSubsystem::BeginRestore` alle Trümmer ab und unterdrückt neue Einstürze, solange die Bauwerke ihren
    Zustand zurückerhalten; `RestoreState` legt die Stücke eingefroren hin. Ältere Spielstände: keine Stücke.
  - **Fehler behoben:** Ein zerstörtes Haus kam beim Laden ohne Trümmerhaufen und ohne Sperre für Fahrzeuge zurück
    (nur gesprengte Brücken wurden wiederhergestellt). `RestoreState` macht jetzt dasselbe wie das Zerstören.
    Test: `MilSim.Game.Integration.Collapse` speichert und lädt nach dem Einfrieren (313 Stücke in 2 Einstürzen
    gleich, nichts fällt neu, Haus als Trümmerhaufen).
  - **Straßenausstattung** (nur Bild, PLATZHALTER aus Grundkörpern):
    - Leitpfosten an Fern- und Landstraßen alle 50 m auf beiden Seiten, 1 m neben dem Fahrbahnrand (weiß mit
      schwarzem Kopf, 1 m hoch); nicht auf Brücken und nicht an Kreuzungen. Ab 400 m nicht mehr gezeichnet.
    - Schild „Vorfahrt gewähren“ an der Einmündung in eine vorfahrtberechtigte Straße, 3 m vor ihrem Rand rechts
      in Fahrtrichtung. Nicht an Feldwegen und nicht zwischen zwei Ortsstraßen (rechts vor links).
    - Schalter `MilSim.Roads.Furniture 0`. Test `MilSim.Game.Integration.RoadJunction` (4 Leitpfosten je 120 m
      Landstraße, 2 Schilder an der unterlegenen Straße der Kreuzung, keine am Feldweg).
  - **Untersuchung `VehicleCrossing`** (Schalter `MilSim.Roads.Planes`, nur zur Untersuchung): Ohne Platten
    (`=0`) kommen 6 von 14 Fahrzeugen über die Brücke, 7 geben ihren Weg auf.
    - Nur das Laden des Wasser-Materials (`=2`): wie ohne Platten.
    - Platten ohne Material (`=3`): 14 von 14.
    - Bauteile ohne Modell (`=4`, keine Ausdehnung): wie ohne Platten.
    - Der Navmesh-Aufbau ist in beiden Fällen gleich (7,6 s).
    - **Es kommt also auf die Ausdehnung unsichtbarer Bauteile ohne Kollision und Navigation an.** Wer sie liest,
      ist noch offen; Kamera, Minikarte, Deckungspunkte und Luftunterstützung lesen nur Navmesh-Volumen oder
      `AStaticMeshActor`. Die Platten bleiben deshalb bestehen.
    - **Aufgelöst in N-1 (2026-12-01, `docs/CONCEPT_FIX_CROSSINGS.md` §5b):**
      - Der Test war falsch gebaut: Sein Ziel lag kürzer hinter der Brücke, als die Kolonne lang ist.
      - Die „Gestrandeten“ standen ordnungsgemäß auf ihren Kolonnenplätzen.
      - Kleine Änderungen kippten die Planung zwischen zwei Zweigen.
      - Die Platten sind entfernt; mit und ohne sie 14 von 14.
