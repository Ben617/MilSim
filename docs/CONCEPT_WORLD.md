# CONCEPT_WORLD.md – Kapitel W: Weltbau und Weltgenerierung

Stand: 2026-10-21. **Entscheidungen getroffen (§9), W-M1 und W-M2 umgesetzt (§11).** Auftrag des Benutzers (2026-10-19): „Erarbeite ein Konzept für a. den Weltbau und b. die Weltgenerierung (automatisch).“ Bezug: Phase 7 (große Karte, `docs/ROADMAP.md`), Strukturen (`docs/CONCEPT_STRUCTURES.md`, `CONCEPT_STRUCTURES2.md`), Menü (`docs/CONCEPT_MENU.md`: Kartenwahl und „Karte generieren“).

## 1. Ausgangslage

- Alle Karten sind flache Platzhalter-Ebenen (bis 2,4 km), per Python-Skript gebaut: Bodenplatte, Untergrund-Volumen (Straße, Wald, Schlamm, Wasser, Schnee), Bauwerke und Ortschaftsbausteine, Spawner, ein Navmesh über die ganze Fläche.
- Systeme sind auf flaches Gelände ausgelegt (Freiraum-Cache 2D, Höhenlinien nur über Navmesh-Projektion); Untergrund über Volumen, nicht über Landschaftsmaterialien.
- Installierte Engine (5.7.4) bringt mit: **Landscape**, **World Partition**, **PCG** (Procedural Content Generation, inkl. Python-Interop), **Water**/**Landmass** (experimentell), **ProceduralMeshComponent**.

## 2. Ziel

- **a. Weltbau:** große, zusammenhängende Karten (Vorschlag 8 × 8 km als erste Stufe, später 20 × 20 km) mit Höhenrelief, Gewässern, Straßennetz, Ortschaften, Wald, Feldern und Hecken – von Hand gestaltbar mit Werkzeugen im Editor, aus denselben Bausteinen wie die generierten Karten.
- **b. Weltgenerierung:** Karten aus wenigen Parametern (Größe, Geländetyp, Besiedlung, Startwert) automatisch erzeugen – reproduzierbar (gleicher Startwert = gleiche Karte), spielbar (Aufstellungsräume, Ziele, Navmesh) und im Menü wählbar.

## 3. Grundsatzentscheidung: Weltbeschreibung als Daten

Weltbau und Weltgenerierung erzeugen beide eine **Weltbeschreibung** (`UMilWorldDescription`, Data Asset bzw. JSON):

- Höhenfeld (Raster, z. B. 2 m Auflösung, als 16-Bit-Bild),
- Flächenkarte (Untergrund je Zelle: Feld, Wiese, Wald, Sumpf, Schnee, Wasser, Siedlung),
- Gewässer (Flüsse als Linienzüge mit Breite und Tiefe, Seen als Flächen, Furten),
- Straßennetz (Linienzüge mit Klasse, Brücken an Kreuzungen mit Gewässern),
- Siedlungen (Bausteine bzw. generierte Gebäude mit Ort und Ausrichtung),
- Einzelobjekte (Hecken, Mauern, Masten, Wracks), Wälder als Flächen,
- Spielinformation: Aufstellungsräume, Ziele, Name, Vorschaubild.

Aus der Weltbeschreibung baut ein **Weltbauer** die spielbare Karte: Landscape (Höhen, Materialschichten), Bauwerke (`AMilStructureActor`), Untergrund (Flächenkarte statt einzelner Volumen), Navmesh, `UMilMapInfo` für das Menü. Vorteil: Hand-Karten und generierte Karten nutzen denselben Weg; Generator und Weltbauer sind getrennt testbar.

## 4. a. Weltbau (von Hand)

- **Werkzeug im Editor:** Python-/Editor-Utility-Werkzeuge auf Basis der Weltbeschreibung:
  - Höhen: Landscape-Werkzeuge der Engine (Formen, Glätten, Erosion) bzw. Import eines Höhenbilds.
  - Straßen und Flüsse: Splines zeichnen (Klasse/Breite wählen), Brücken entstehen an Kreuzungen automatisch.
  - Ortschaften: Bausteine bzw. Gebäudegenerator (`CONCEPT_STRUCTURES2.md` §7) entlang von Straßen setzen.
  - Wald/Felder/Hecken: Flächen malen (Flächenkarte), Bewuchs per PCG streuen.
  - Spielinformation: Aufstellungsräume und Ziele als Rechtecke setzen.
- **Prüfwerkzeug:** Karte validieren (Navmesh vollständig, Aufstellungsräume erreichbar, Brücken tragfähig, keine Gebäude im Wasser), Vorschaubild erzeugen.
- **Später im Spiel:** einfacher Szenario-Editor (Phase 7) auf derselben Weltbeschreibung (Objekte setzen, Räume ändern), nicht Höhen formen.

## 5. b. Weltgenerierung (automatisch)

Pipeline aus Schritten, jeder mit eigenem Startwert-Zweig (reproduzierbar, einzeln testbar):

1. **Relief:** Höhen aus mehrlagigem Rauschen (fraktal), Geländetyp bestimmt Amplitude und Form (Flachland, Hügelland, Mittelgebirge, Küste); einfache hydraulische Erosion für glaubwürdige Täler.
2. **Gewässer:** Quellen in Höhenlagen, Fluss folgt dem steilsten Abstieg zum Rand bzw. See (Senken füllen); Flussbreite wächst mit dem Einzugsgebiet; Seen in Senken; Furten an flachen Stellen.
3. **Siedlungsorte:** Kandidaten an günstigen Stellen (flach, nahe Wasser, nicht in Senken), Abstand zueinander nach Besiedlungsdichte; Größe (Weiler, Dorf, Kleinstadt) nach Zufall und Lage.
4. **Straßennetz:** Verbindungen zwischen Siedlungen (minimaler Spannbaum plus Zusatzkanten), Wegsuche über Kostenfeld (Steigung, Wasser teuer, Wald mittel), Brücken an Flusskreuzungen, Feldwege zu Höfen.
5. **Bebauung:** Ortsplan je Siedlung entlang der Straßen (Kern mit Kirche/Platz, Reihen, Höfe außen, Industrie am Rand), Gebäude aus dem Gebäudegenerator bzw. Bausteinen, Gärten/Mauern/Zäune.
6. **Landnutzung:** Wald nach Höhe, Steigung und Rauschen (geschlossene Waldstücke statt Einzelbäume), Felder in Parzellen mit Hecken an den Grenzen, Wiesen, Sumpf an Gewässern, Schnee nach Höhe/Jahreszeit.
7. **Spielinformation:** zwei gegenüberliegende Aufstellungsräume (erreichbar, offen, nicht in Ortschaften), Ziele (Siedlungen, Brücken, Höhen), Kartenname aus Silben.
8. **Bauen und Prüfen:** Weltbauer erzeugt die Karte; Validierung wie §4; bei Fehlern neuer Teil-Startwert für den betroffenen Schritt.

- **Ort der Generierung (entschieden: beides von Anfang an):** derselbe Generator (MilSimCore, reine Daten aus Startwert und Parametern) läuft **im Editor bzw. als Commandlet** (Karte wird gespeichert) **und zur Laufzeit aus dem Menü** („Karte generieren“: Startwert/Parameter → Weltbeschreibung → Aufbau in einer leeren Grundkarte). Für die Laufzeit-Variante und die Kartengröße wird das Navmesh **dynamisch um die Einheiten** erzeugt (Navigation Invokers, gekachelt je Agent) statt vorgebaut.
- **Werkzeuge:** Rechenschritte in C++ (`MilSimCore`, ohne Welt – testbar), Platzierung im Editor über PCG-Graphen (Bewuchs, Kleinobjekte) bzw. eigene Spawner; Landscape aus dem Höhenbild.

## 6. Auswirkungen auf die Simulation

- **Höhenrelief:** Sichtlinien über Gelände (Landscape-Kollision ist WorldStatic – Traces treffen sie bereits), Freiraum-Cache und Formationsprüfung mit Höhe (heute 2D), Fahrzeugsteigung (MaxSlope vorhanden), Hinterhangstellungen; Artillerie über Höhen (berechnete Flugbahnen vorhanden).
- **Untergrund aus der Flächenkarte:** schnelle Abfrage je Zelle statt Volumensuche (wichtig für Infanterie-Schnee/-Schlamm auf großen Karten).
- **World Partition und Streaming:** Simulation bleibt vollständig (alle Einheiten simuliert, Simulations-LOD wie bisher), nur Darstellung und Bauwerks-Actors werden gestreamt; Bauwerkszustand liegt im Pioniersystem (unabhängig vom Actor).
- **Navmesh:** gekachelt, je Agent (Infanterie, Rad, Kette), **dynamisch um die Einheiten** (Navigation Invokers; 20 × 40 km lassen sich nicht vollständig vorbauen); Wegplanung über weite Strecken zuerst auf einem groben Straßen-/Rastergraphen, Navmesh nur für die Nähe; Sperren/Trümmer ändern Kacheln zur Laufzeit wie bisher.
- **Leistung:** neue Lastfälle auf einer generierten Brigade-Karte 20 × 40 km (Anmarsch über Relief, Gefecht in Ortschaft und Wald, Verbände weit verteilt).

## 7. Meilensteine (Vorschlag)

Voraussetzung: Strukturen H2 (Straßennetz, Gewässer, Gebäudegenerator). Teile von Phase 7 (P7-M1 große Karte) gehen in dieses Kapitel auf.

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| W-M1 Weltbeschreibung und Weltbauer – **umgesetzt** | `UMilWorldDescription`, Weltbauer (Gelände aus Höhenfeld, Flächenkarte, Straßen, Bauwerke, Navmesh zur Laufzeit); Übungskarte `L_World_Test` als Beschreibung | `MilSim.Game.Integration.WorldBuild` |
| W-M2 Relief in der Simulation – **umgesetzt** | Höhe im Freiraum-Cache, Sicht über Gelände, Fahrzeugsteigung, Untergrund aus der Flächenkarte | `MilSim.Game.Integration.WorldRelief` |
| W-M3 Große Karte | World Partition, Streaming der Darstellung, dynamisches Navmesh je Agent (Invokers), grobe Fernwegplanung, **20 × 40 km** Hand-Karte (Brigade) | Lastfall auf großer Karte |
| W-M4 Weltbau-Werkzeuge | Editor-Werkzeuge (Straßen/Flüsse zeichnen, Ortschaften setzen, Flächen malen, Räume/Ziele), Validierung, Vorschaubild | Sichttest: Karte bauen |
| W-M5 Generator: Relief und Wasser | Rauschen, Erosion, Flüsse, Seen, Furten (Core, Startwert) | Test: reproduzierbar, Flüsse fließen bergab |
| W-M6 Generator: Siedlungen und Straßen | Orte, Straßennetz mit Brücken, Bebauung | Test: alle Orte verbunden, Brücken an Kreuzungen |
| W-M7 Generator: Landnutzung und Spielinfo | Wald, Felder, Hecken, Schnee; Aufstellungsräume und Ziele; Validierung | Test: Räume erreichbar |
| W-M8 Generierung zur Laufzeit | „Karte generieren“ im Menü: Startwert und Parameter (Größe, Geländeart, Besiedlung, Wald) → Aufbau in leerer Grundkarte zur Ladezeit, dynamisches Navmesh; dieselbe Pipeline wie im Commandlet | Test: gleicher Startwert = gleiche Karte (Editor und Laufzeit) |
| W-M9 Abschluss | Karteneditor im Menü (Werkzeuge aus W-M4 zur Laufzeit), Lastfall auf generierter Brigade-Karte, Doku | Tag `world` |

## 8. Leistung und Umfang

- **20 × 40 km** (Brigade) bei 4 m Höhenraster = 5 000 × 10 000 Werte (100 MB als 16 Bit) – Landscape mit World Partition (gestreamte Teilstücke); 2 m nur in Ortschaften als Detail bzw. über Bauwerke.
- Gebäude: eine Kleinstadt ≈ 300–500 Gebäude; Bauwerke sind im Pioniersystem einfache Datensätze, die Actors werden gestreamt.
- Generierung: Ziel < 5 Minuten für 20 × 40 km als Commandlet; zur Laufzeit Ladezeit unter 2 Minuten (Navmesh entsteht erst um die Einheiten).

## 9. Entscheidungen (Benutzer 2026-10-20)

| Frage | Entscheidung |
|---|---|
| Kartengröße | **Erst nur bis Brigadeebene: 20 × 40 km** (Tiefe grob das 2- bis 4-Fache der Breite). Division (80–100 km Breite) nicht in diesem Kapitel. Technik so wählen, dass größere Karten später möglich bleiben. |
| Ort der Generierung | **Beides von Anfang an:** Editor/Commandlet (gespeicherte Karte) **und** zur Laufzeit aus dem Menü – ein Generator, dynamisches Navmesh. |
| Geländetypen | **Flach- und Hügelland mit Flüssen und Dörfern**; Gebirge, Küste/Meer (Kapitel B) und große Stadt später. |
| PCG | **PCG der Engine für die Optik** (Bewuchs, Kleinobjekte); Spiellogik (Wald als Struktur, Deckung, Sicht, Untergrund) in eigenem C++ aus derselben Flächenkarte. |
| Reihenfolge | Weltbau vor Weltgenerierung (Vorschlag, Benutzer hat nicht widersprochen): W-M1 … W-M4 Weltbau und große Karte, W-M5 … W-M8 Generator, W-M9 Abschluss. |

## 10. Gefechtsbreiten (Vorgabe des Benutzers, 2026-10-20)

| Ebene | Gefechtsbreite | Tiefe (grob 2- bis 4-fach) |
|---|---|---|
| Gruppe | 50 m | 100–200 m |
| Zug | 200 m | 0,4–0,8 km |
| Kompanie | 600–800 m | 1,5–3 km |
| Bataillon | 4 km | 8–16 km |
| Brigade | 12–20 km | 20–40 km (Kartengröße 20 × 40 km) |
| Division | 80–100 km | (später, nicht in Kapitel W) |

Folgen: Aufstellungsräume des Generators und der Hand-Karte nach diesen Breiten bemessen; Breiten der Gefechtsstreifen in den Befehlsketten (Kapitel D) und die Abstände der Doktrinen mit diesen Werten abgleichen (eigener kleiner Punkt vor bzw. in W-M3); Lastfälle mit weit verteilten Verbänden.

## 11. Ergebnis W-M1 und W-M2 (2026-10-21)

### W-M1 Weltbeschreibung und Weltbauer

**Weltbeschreibung** (`MilSimCore/MilWorldDescription.h`, ohne Welt testbar): `UMilWorldDescription` hält alles, was eine
Karte ausmacht – **Höhenfeld** (`FMilWorldHeightField`: Raster, 16-Bit-Höhen zwischen `MinHeight` und `MinHeight +
HeightRange`, bilineare Abfrage, Normale und Neigung), **Flächenkarte** (`FMilWorldSurfaceMap`: Untergrund je Zelle über
eine Legende aus `MilSim.Surface.*`), **Straßen** (Linienzüge mit Klasse und Breite), **Bauwerke** (Definition, Ort,
Drehung) und **Spielinformation** (`FMilWorldZone`: Aufstellungsräume je Seite, Ziele). `Validate` meldet fehlende oder
unvollständige Raster, Straßen und Bauwerke außerhalb der Karte, doppelte oder fehlende Aufstellungsräume.

Für den Weltbau von Hand (und bis der Generator aus W-M5 vorliegt) gibt es `InitGrid`, `AddHill`, `PaintSurfaceRect`
und `FillPlaceholderRelief` – Letzteres ist ausdrücklich ein **Platzhalter** aus drei Sinuswellen, kein Geländegenerator.

**Weltbauer** (`MilSimGame/MilWorldSubsystem.h`): `UMilWorldSubsystem::Build` prüft die Beschreibung und erzeugt daraus
die spielbare Karte – `AMilTerrainActor` (prozedurales Netz je 64×64 Zellen mit Kollision, WorldStatic), `AMilRoadActor`
je Straße (Punkte folgen dem Gelände) und `AMilStructureActor` je Bauwerk (auf dem Gelände). `AMilWorldActor` in der
Karte stößt den Aufbau beim Start an; das Navmesh entsteht zur Laufzeit (`RuntimeGeneration=Dynamic`). Dieselbe
Schnittstelle nimmt später die Generierung zur Laufzeit auf (W-M8).

**Übungskarte** `L_World_Test` mit `DA_World_Test` (`Scripts/Python/create_world_content.py`): 1,6 × 1,2 km, Höhenraster
8 m, Flächenkarte 16 m, Hügel in der Mitte (250 m Radius, 45 m hoch), Rücken im Nordosten, Wald/Schlamm/Schnee als
Flächen, Landstraße und Feldweg, Gehöft, Aufstellungsräume West/Ost und ein Ziel auf dem Hügel. Die Karte selbst
enthält **keinen** Bodenbelag mehr – alles kommt aus der Beschreibung.

### W-M2 Relief in der Simulation

- **Untergrund aus der Flächenkarte:** `UMilSurfaceSubsystem::GetSurfaceAt` fragt jetzt die Weltbeschreibung ab, bevor
  es auf Spurabfrage und Standard zurückfällt. Reihenfolge: Straßen → Untergrund-Volumen → **Flächenkarte** → Physical
  Material → Standard. Alte Karten ohne Beschreibung verhalten sich unverändert.
- **Höhe:** Landfahrzeuge nehmen ihre Höhe aus dem Höhenfeld statt aus einer Spurabfrage, sobald eine Welt gebaut ist.
- **Steigung:** `MilSim::World::SlopeSpeedFactor` – bis 5° volle Fahrt, danach linear fallend bis zur zulässigen
  Steigung des Fahrzeugs (`MaxSlopeDegrees`, bisher ungenutzt) auf 0,30 (Rad) bzw. 0,55 (Kette), darüber unbefahrbar;
  das Fahrzeug hält dann an wie am Wasserrand. Gemessen auf der Übungskarte: 10 s Fahrt eben 59 m, am 15°-Hang 49 m.
- **Sicht über Gelände:** Das Geländenetz ist WorldStatic, die vorhandenen Sichtlinien treffen es ohne Änderung.
  Abnahme: Stellungen beiderseits des Hügels sehen sich nicht, am selben Hang schon, von 20 m Höhe beide Seiten.
- **Freiraum-Cache:** `UMilNavClearanceSubsystem` entscheidet im Relief nur dann ohne Navmesh-Strahl, wenn das Gelände
  auf der Strecke eben ist (Höhenunterschied ≤ 1,5 m); sonst entscheidet wieder der Strahl. Ohne Relief unverändert.

**Bekannte Einschränkungen:** Gelände als prozedurales Netz, noch kein Landscape und kein World Partition (W-M3) –
damit auch keine Kartengrößen jenseits weniger Kilometer; eine Materialschicht statt Untergrundtexturen (die
Flächenkarte wirkt nur in der Simulation, nicht in der Optik); Straßen legen sich als Kette flacher Kästen auf das
Gelände (bei starker Neigung sichtbar versetzt); keine Gewässer aus der Beschreibung (Wasser bisher nur als Fläche);
Formationen und Freiraum prüfen die Höhe nur über den Navmesh-Rückfall, nicht mit eigener Geländelogik; kein
Vorschaubild und kein `UMilMapInfo` aus der Beschreibung (Menükarte folgt mit W-M8); Infanterie bekommt ihre Höhe
weiter aus dem Navmesh-Pfad.
