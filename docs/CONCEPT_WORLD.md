# CONCEPT_WORLD.md – Kapitel W: Weltbau und Weltgenerierung

Stand: 2026-10-24. **Kapitel abgeschlossen (Tag `world`): W-M1 bis W-M9 umgesetzt (§11 – §18), Entscheidungen §9.** Auftrag des Benutzers (2026-10-19): „Erarbeite ein Konzept für a. den Weltbau und b. die Weltgenerierung (automatisch).“ Bezug: Phase 7 (große Karte, `docs/ROADMAP.md`), Strukturen (`docs/CONCEPT_STRUCTURES.md`, `CONCEPT_STRUCTURES2.md`), Menü (`docs/CONCEPT_MENU.md`: Kartenwahl und „Karte generieren“).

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
| W-M3 Große Karte – **umgesetzt** | Gelände-Streaming in Kacheln, Navmesh nur um Navigations-Rufer, grobe Fernwegplanung, **20 × 40 km** Hand-Karte `L_World_Brigade` (World Partition offen, siehe §12) | `MilSim.Game.Integration.WorldLargeMap` |
| W-M4 Weltbau-Werkzeuge – **umgesetzt** | Werkzeuge an der Weltbeschreibung (Straßen/Flüsse zeichnen, Ortschaften setzen, Flächen malen, Gelände formen, Räume/Ziele), erweiterte Prüfung, Vorschaubild, Karte aus der Beschreibung | `MilSim.Core.World.Tools`, `MilSim.Game.Integration.WorldHandmade`; Sichttest `L_World_Valley` |
| W-M5 Generator: Relief und Wasser – **umgesetzt** | Rauschen, Tropfenerosion, Senken füllen und entwässern, Abfluss, Flüsse, Seen, Furten (`UMilWorldGenerator`, Core, Startwert) | `MilSim.Core.World.Generator`; Karte `L_World_Generated` |
| W-M6 Generator: Siedlungen und Straßen – **umgesetzt** | Standorte nach Neigung, Wasser und Abstand; Orte aus Bausteinen; Straßennetz als Spannbaum mit Zusatzkanten über ein Kostenfeld; Brücken an jeder Querung | `MilSim.Core.World.Settlements` |
| W-M7 Generator: Landnutzung und Spielinfo – **umgesetzt** | Wald nach Rauschen und Hang, Felder in Parzellen mit Hecken, Sumpf am Ufer, Schnee nach Höhe; Aufstellungsräume, Ziele und Kartenname; Prüfung | `MilSim.Core.World.LandUse` |
| W-M8 Generierung zur Laufzeit – **umgesetzt** | „Karte generieren“ im Menü (Startwert, Größe, Geländeart, Besiedlung, Wald), Aufbau in der leeren Grundkarte `L_World_Runtime` beim Start der Aufstellung, Räume und Ziele aus dem Generator | `MilSim.Game.Integration.WorldRuntime` |
| W-M9 Abschluss – **umgesetzt** | Karteneditor im Menü (Werkzeuge aus W-M4 auf dem Vorschaubild), Lastfall `MilSimPerf.World` auf der 20 × 40 km-Karte, Doku | Tag `world` |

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

### Breiten nach Auftragsart (Vorgabe des Benutzers, 2026-10-24) – TODO, noch nicht umgesetzt

Die Breite hängt vom Auftrag ab: Im Angriff wird zusammengefasst, in der Verteidigung breiter gestaffelt.

| Einheit | Angriff | Verteidigung |
|---|---:|---:|
| Gruppe, ca. 8–12 Soldaten | 50–150 m | 100–300 m |
| Zug, ca. 30–50 | 200–500 m | 300–800 m |
| Kompanie, ca. 100–200 | 0,5–1,5 km | 1–3 km |
| Bataillon, ca. 500–1.000 | 2–5 km | 3–10 km |
| Brigade, ca. 3.000–5.000 | 5–15 km | 10–30 km, teilweise mehr |
| Division | 20–50 km | 30–100 km oder mehr |

**Umgesetzt am 2026-10-25:** `MilSim::Formation::FrontageCm(Ebene, Auftragsart)` liefert die Breite je Ebene
(unteres Drittel der Spanne: Gruppe 80/150 m, Zug 250/400 m, Kompanie 700/1200 m, Bataillon 2,5/4 km,
Brigade 7/12 km, Division 25/40 km). Die Auftragsart kommt aus dem laufenden Befehl des Verbandes bzw. des nächsten
Vorgesetzten (`FrontageTaskFor`: Verteidigen, Halten, Sichern und Verzögern = breit; alles andere = eng). Stellt ein
Verband seine Unterverbände nebeneinander auf, ergibt sich der Abstand aus dieser Breite abzüglich dessen, was die
Unterverbände selbst einnehmen (begrenzt auf ein Viertel bis das Achtfache des Formationsabstands).

**Im Aufstellungsraum gilt die Gefechtsbreite ausdrücklich nicht.** Dort steht der Verband gesammelt: Ein Zug
braucht im Angriff 250 m, ein Aufstellungsraum der kleinen Karten ist 140 m breit – die Bereitstellung bleibt
deshalb bei den dichten Abständen (Verdichtungsfaktor 0,4). Die Gefechtsbreite greift, sobald der Verband seinen
Auftrag ausführt.

**Noch offen:** Zu tun: Abstände der Formationen und Doktrinen je Ebene und
Auftragsart daran ausrichten (Angriff enger, Verteidigung breiter), Gefechtsstreifen der Befehlsketten (Kapitel D)
daraus ableiten, Aufstellungsräume und die Tabelle oben damit abgleichen.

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

## 12. Ergebnis W-M3 Große Karte (2026-10-21)

**Karte 20 × 40 km.** `DA_World_Brigade` und `L_World_Brigade` (`Scripts/Python/create_world_brigade.py`) nach der
Entscheidung aus §9/§10: 20 km Breite (Gefechtsbreite einer Brigade), 40 km Tiefe. Höhenraster 16 m
(1 251 × 2 501 Stützstellen, 6,4 MB in der Beschreibung), Flächenkarte 64 m, Platzhalter-Relief aus Sinuswellen mit
drei Höhen, zwei Waldstücken und einer Niederung, Fernstraße Nord–Süd und zwei Landstraßen, Aufstellungsräume
Nord/Süd (je 18 × 5 km) und zwei Ziele.

**Gelände-Streaming.** `AMilTerrainActor` hält die Karte als Kacheln (64 × 64 Zellen, hier 800 Stück). `UpdateStreaming`
setzt je Kachel den Zustand nach dem Abstand zum nächsten Interessenpunkt: **nah** (voll aufgelöst, mit Kollision),
**fern** (jede vierte Stützstelle, ohne Kollision) oder **gar nicht**. Gemessen auf der leeren Karte: 98 von 800
Kacheln aufgebaut, davon 14 nah, rund 82 000 Eckpunkte. Interessenpunkte sind die Schwerpunkte der Einheiten- und
Fahrzeughaufen (höchstens 12) plus der Blickpunkt des Spielers; das Weltsubsystem prüft sie im Sekundentakt.

**Navmesh nur um die Rufer.** Mit `bStreamTerrain` schaltet der Weltbauer das Navigationssystem auf
"nur um Navigations-Rufer" und meldet je Interessenpunkt einen Rufer an (Radius 800 m, Entfernen bei 1,2 km). Weil das
Flag in der Engine geschützt und sonst nur projektweit konfigurierbar ist, gibt es dafür `UMilNavigationSystem`
(Ableitung von `UNavigationSystemV1`, in `DefaultEngine.ini` eingetragen) – ohne große Karte verhält es sich wie
bisher. Die Navmesh-Kacheln der großen Karte sind 128 m groß (bei 10 m verlangt eine Karte dieser Größe Millionen
Kacheln, die Engine kappt das und warnt).

**Fernwegplanung.** `UMilWorldSubsystem::FindCoarsePath` sucht auf einem Kostenraster von 200 m (Gefechtsbreite eines
Zuges) mit `MilSim::GridPath::FindPathWeighted` (neu: A* mit Kosten je Zelle). Die Kosten kommen aus
`MilSim::World::TravelCost`: Wasser und zu steile Hänge gesperrt, Straßen 0,5, Steigung bis zum Doppelten, Wald × 2,
Schlamm × 1,8. Fahrzeuge planen damit, sobald das Ziel weiter als 1 km entfernt ist und die Karte streamt – dort gibt
es noch kein Navmesh; die Feinplanung zwischen den groben Punkten macht weiter das Navmesh. Gemessen: 16 km Strecke in
**1 ms**, 7 Punkte, 16,3 km lang (Luftlinie 16,0 km).

**Sicht über Gelände ohne Kachel.** `UMilWorldDescription::IsTerrainClear` rechnet die Sichtlinie gegen das Höhenfeld
(höchstens 256 Proben). `UMilCombatSubsystem::HasLineOfSight` fragt das zuerst ab – sonst sähe man über nicht
aufgebaute Kacheln hinweg. Höhe und Neigung beantwortet ohnehin das Höhenfeld, unabhängig vom Streaming.

**Bekannte Einschränkungen:** **World Partition und Landscape sind nicht umgesetzt** – das Gelände bleibt ein
prozedurales Netz, das dieses Kapitel selbst streamt, und die Bauwerke der Karte stehen alle von Anfang an. Das ist
bewusst so: Die Welt entsteht zur Laufzeit aus der Beschreibung (W-M8), ein Landscape-Actor mit World Partition
verlangt dagegen den Editor und gespeicherte Zellen. Sobald die Platzhalter durch echte Darstellung ersetzt werden,
gehört beides zusammen nachgezogen (eigener Punkt für W-M9 bzw. Phase 7). Weiter offen: ferne Kacheln haben keine
Kollision (Sicht und Höhe rechnen gegen das Höhenfeld, Geschosse und Spurabfragen treffen dort nichts); Bauwerke und
Straßen werden nicht gestreamt; die Fernwegplanung kennt keine Brücken (Wasser gilt als gesperrt, der Navmesh-Teil
löst das lokal) und plant mit festen 30° statt mit der Steigung des jeweiligen Fahrzeugs; kein Lastfall auf der
großen Karte (kommt mit W-M9).

## 13. Ergebnis W-M4 Weltbau-Werkzeuge (2026-10-23)

Die Werkzeuge sitzen dort, wo die Daten liegen: **an der Weltbeschreibung** (`UMilWorldDescription`, MilSimCore) und
damit ohne Welt testbar und aus Python erreichbar. Nur was den Editor braucht, liegt in `UMilWorldEditorLibrary`
(MilSimEditor). Dieselben Aufrufe stehen später hinter den Knöpfen des Karteneditors im Menü (W-M9).

| Werkzeug | Wirkung |
|---|---|
| `InitGrid`, `AddHill`, `FlattenArea`, `SmoothArea` | Gelände formen: Raster anlegen, Höhen aufschütten, Flächen einebnen (mit Auslauf nach außen) und glätten |
| `AddRoad` | Straße als Linienzug; **planiert die Trasse**: Längsprofil des Geländes abtasten, über rund 100 m gleitend mitteln, Fahrbahn darauf legen, daneben Böschung. Die Straße folgt dem Gelände, nur ohne Buckel und Mulden |
| `AddRiver` | Flussbett ins Höhenfeld schneiden (V-Profil, Sohle folgt dem Gefälle) und die Fläche als Wasser malen |
| `PaintSurfaceRect/Circle/Line` | Flächen malen (Wald, Schlamm, Schnee, Hecken); gefärbt wird **jede berührte Zelle**, späteres Malen überschreibt früheres |
| `AddStructure`, `PlaceSettlement` | einzelne Bauwerke bzw. Ortschaftsbausteine (Gebäude **und** Ortsstraßen des Bausteins); ebnet den Bauplatz ein |
| `SetZone`, `ClearZones` | Aufstellungsräume (je Seite einer, wird ersetzt) und Ziele |
| `CheckWorld` | Prüfliste für Skripte und Werkzeuge |
| `MilWorldEditorLibrary.SaveWorld` | Beschreibung speichern |
| `MilWorldEditorLibrary.CreatePreview` | **Vorschaubild**: Draufsicht mit Schummerung aus dem Höhenfeld, Farbe nach Untergrund, Straßen hell, Bauwerke als Punkte, Räume blau/rot/gelb umrandet; wird als Textur neben der Beschreibung gespeichert und dort eingetragen |
| `MilWorldEditorLibrary.CreateMapForWorld` | **Karte aus der Beschreibung**: leere Karte mit Weltbauer, Licht, Himmel, PlayerStart, NavMeshBoundsVolume; auf großen Karten 128-m-Navmesh-Kacheln. Ersetzt das bisherige Abtippen in jedem Kartenskript |

**Prüfung erweitert** (`Validate`): zusätzlich zu W-M1 meldet sie jetzt **Gebäude im Wasser** (Brücken und Furten
dürfen dort stehen) und **nicht verbundene Räume** – die beiden Aufstellungsräume und jedes Ziel müssen über Land
erreichbar sein (`IsReachable`, grobes Kostenraster von einem Vierzigstel der Kartenseite, 20 m bis 400 m).

**Kostenraster genauer** (wirkt auch auf die Fernwegplanung aus W-M3): Jede Zelle wird an fünf Punkten abgetastet,
damit ein schmaler Bach nicht zwischen zwei Abtastpunkten hindurchfällt und zuverlässig sperrt; **Brücken und Furten
in der Zelle machen sie wieder passierbar** (vorher war Wasser immer eine Sperre). Kosten und Wege rechnet jetzt
ausschließlich die Beschreibung – `UMilWorldSubsystem` ruft sie nur noch auf, damit Prüfwerkzeug und Spiel dieselbe
Antwort geben.

**Beispiel und Sichttest:** `Scripts/Python/create_world_handmade.py` baut mit genau diesen Werkzeugen
`DA_World_Valley` und `L_World_Valley` – Tal 2,4 × 1,8 km, Bach von Nord nach Süd (624 abgesenkte Stützstellen),
Straßenbrücke und Furt, Dorf aus drei Ortschaftsbausteinen (25 Gebäude), Wald, Schlamm, Hecken, Räume West/Ost und
zwei Ziele; Prüfung ohne Beanstandung, Vorschaubild 512 × 384.

**Bekannte Einschränkungen:** Die Werkzeuge sind Funktionsaufrufe (Skript bzw. später Menü), **kein interaktiver
Editor-Modus** – Splines zieht man noch nicht mit der Maus, es gibt keine Rückgängig-Funktion und keine Vorschau
während des Zeichnens (das gehört zum Karteneditor in W-M9). Das Vorschaubild ist eine einfache Schummerung ohne
Beschriftung und wird nicht automatisch aktualisiert; die Erreichbarkeitsprüfung ist grob (Rasterweite, fünf Proben je
Zelle) und kennt keine Tragfähigkeit der Brücken; Flüsse bekommen keine Uferböschung und keine automatischen Furten;
`PlaceSettlement` prüft nicht, ob der Bauplatz frei ist.

## 14. Ergebnis W-M5 Generator: Relief und Wasser (2026-10-23)

`UMilWorldGenerator::GenerateReliefAndWater` (MilSimCore, ohne Welt und ohne Editor) macht aus Startwert und
Parametern (`FMilWorldGenParams`) das Relief und die Gewässer einer Weltbeschreibung. Derselbe Code läuft im
Commandlet und später zur Laufzeit im Menü (W-M8). Die Schritte:

1. **Grundform** aus mehrlagigem Wert-Rauschen (eigene Hash-Funktion – reproduzierbar, unabhängig von der Engine).
   Die Geländeart setzt Höhe und Wellenlänge: Flachland 25 m / 2,5 km (Spitzen abgeflacht), Hügelland 80 m / 1,8 km,
   Hochland 220 m / 2,0 km (vorbereitet).
2. **Erosion** mit Wassertropfen (Trägheit, Fracht, Abtrag, Ablagerung): Täler und Rinnen entstehen. 20 000 Tropfen je
   Quadratkilometer, gedeckelt auf 2 Millionen je Lauf.
3. **Senken füllen** mit *Priority Flood* – vom Rand her mit einer Vorrangliste nach innen fluten, jede Zelle bekommt
   mindestens die Höhe, mit der das Wasser sie von außen erreicht. Danach hat jede Zelle einen Abfluss zum Rand.
   (Die zuerst gebaute iterative Fassung konvergierte auf großen Karten nicht – ein Drittel der Karte blieb „gefüllt".)
4. **Abfluss und Einzugsgebiet** nach dem steilsten Gefälle (D8): je Zelle der Nachbar bergab und wie viele Zellen in
   sie entwässern.
5. **Becken sortieren:** kleine Mulden (bis 0,05 km²) werden **Seen**, große werden **entwässert** – der Abflussweg vom
   tiefsten Punkt über die Schwelle wird eingeschnitten. Ohne das versinkt ein Viertel der Karte, weil sich eine weite
   Mulde bis zur Schwelle füllt (so gemessen: 61 781 Seezellen vorher, 97 nachher).
6. **Flüsse** ab 2 % Einzugsgebiet: Bett einschneiden (Tiefe wächst mit dem Einzugsgebiet), Wasser in die Flächenkarte
   malen (Breite 8 bis 40 m nach Einzugsgebiet).
7. **Furten** in festem Abstand entlang der Hauptrinne (Bauwerk aus den Parametern), damit die Karte überquerbar ist.

**Messung** (`Scripts/Python/create_world_generated.py`, 4 × 4 km, Hügelland, Raster 8 m, Startwert 20261023):
23 bis 65 m Höhe, **1 070 Flusszellen, 97 Seezellen, 5 Furten, 1,2 s**; Prüfung ohne Beanstandung. Im Test (1 km²,
Raster 8 m): 31 ms. Abnahme `MilSim.Core.World.Generator`: gleicher Startwert = gleiche Stützstellen, anderer Startwert
= andere Karte; jede Zelle entwässert zum Rand; von 738 geprüften Wasserzellen hat **keine** nur höher liegende
Wassernachbarn (Wasser läuft bergab); Flachland hat weniger Höhenunterschied als Hügelland.

**Bekannte Einschränkungen:** Das Rauschen ist Wert-Rauschen, kein Gradienten-/Simplex-Rauschen – große Formen wirken
noch etwas rund; keine Gesteinsschichten, keine Terrassen, keine Steilufer. Die Erosion läuft einmal über die
Grundform, nicht abwechselnd mit der Hydrologie, und ist auf großen Karten durch den Tropfendeckel gröber. Seen sind
Flächen in der Flächenkarte ohne eigene Wasserspiegelhöhe (die Welt kennt nur „Wasser ja/nein“); Furten werden gesetzt,
ohne das Ufer zu prüfen; Brücken kommen erst mit dem Straßennetz (W-M6). Eine 20 × 40 km große Karte ist noch nicht
durchgerechnet – das gehört zu W-M9 (Lastfall auf der generierten Brigade-Karte).

## 15. Ergebnis W-M6 Generator: Siedlungen und Straßen (2026-10-23)

`UMilWorldGenerator::GenerateSettlementsAndRoads` baut auf Relief und Wasser aus W-M5 auf:

1. **Standorte**: Ein Raster von Kandidaten wird bewertet – eben (Neigung im Umkreis unter `MaxBuildSlopeDegrees`),
   trocken, nicht am Kartenrand, Wasser in der Nähe ist ein Vorteil; dazu eine kleine Streuung aus dem Startwert,
   damit die Orte nicht im Raster stehen. Die besten Stellen gewinnen, mit Mindestabstand zueinander.
2. **Orte**: Der beste Standort wird eine Kleinstadt (drei Bausteine), das nächste Drittel Dörfer (zwei), der Rest
   Weiler (einer). Bausteine kommen aus `SettlementBlocks` (die vorhandenen `DA_Settlement_*`); vor jedem Baustein
   wird der Bauplatz geprüft (kein Wasser, nicht zu steil, bis zu acht Richtungen), der Platz wird eingeebnet, und
   einzelne Gebäude, die doch im Wasser lägen, fallen weg (`PlaceSettlement(..., bSkipWater)`).
3. **Straßennetz**: über alle Ortspaare ein **minimaler Spannbaum** (Union-Find auf der Luftlinie), dazu
   `ExtraRoadFraction` kurze Zusatzkanten für Ringe und Abkürzungen. Jede Verbindung wird einzeln über ein
   **Kostenfeld** geführt (Steigung teuer, über 25° gesperrt, Wald × 1,8, Wasser teuer aber möglich – dort entsteht
   eine Brücke); der Linienzug behält nur die Richtungswechsel, Hauptverbindungen werden Landstraße, Zusatzkanten
   Feldweg. `AddRoad` planiert die Trasse (W-M4).
4. **Brücken**: Nach dem Routen läuft ein Durchgang über **alle** Straßen der Beschreibung – auch über die
   Ortsstraßen der Bausteine – und setzt an jeder Wasserquerung einen Übergang, falls nicht schon einer (auch eine
   Furt aus W-M5) in der Nähe liegt.

**Abnahme** `MilSim.Core.World.Settlements` (3 × 3 km, Hügelland): 7 Orte, 72 Gebäude, 8 Straßen mit 8,3 km, 7
Brücken in **3 ms**; kein Gebäude im Wasser oder am Steilhang, **alle Orte über Land verbunden**, **jede
Wasserquerung einer Straße hat einen Übergang**, gleicher Startwert = gleiches Ergebnis. Die generierte Karte
`L_World_Generated` (4 × 4 km) hat damit 6 Orte, 79 Gebäude, 8,2 km Straße und 8 Brücken; Prüfung ohne Beanstandung.

**Dabei korrigiert:** Die Erreichbarkeitsprüfung (`IsReachable`, W-M4) meldete einen Ort als abgeschnitten, obwohl
Straße und Brücke da waren – das grobe Raster tastet jede Zelle fünffach ab, wodurch ein breiter Fluss zu einer
mehrere Zellen dicken Sperre wird. Sie prüft jetzt bei einem Fehlschlag mit einem dreifach feineren Raster nach;
erst wenn auch dort kein Weg ist, gilt ein Raum als getrennt.

**Bekannte Einschränkungen:** Orte sind Bausteinhaufen ohne Ortsplan – kein Kern mit Kirche und Platz, keine Reihen
entlang der Durchgangsstraße, keine Gärten und Mauern (das steht in §5 Schritt 5 und gehört zu W-M7 bzw. Kapitel S);
die Ortsstraßen der Bausteine hängen noch nicht am Landstraßennetz, sie enden am Ortsrand. Größenklassen sind nur
die Zahl der Bausteine, nicht eigene Bebauungsmuster. Das Straßennetz kennt keine Ortsdurchfahrt (Straßen laufen
durch die Ortsmitte statt an den Häusern vorbei) und keine Eisenbahn. Brücken haben die Traglast ihrer Definition,
unabhängig von der Straßenklasse.

## 16. Ergebnis W-M7 Generator: Landnutzung und Spielinformation (2026-10-23)

`UMilWorldGenerator::GenerateLandUseAndZones` setzt auf Relief, Wasser, Orte und Straßen auf; `GenerateWorld` läuft
alle drei Stufen (W-M5 bis W-M7) am Stück und liefert damit eine **fertige Karte ohne Handarbeit**.

1. **Wald**: eigenes Rauschen über der Karte, dazu ein Zuschlag für steileres Gelände (Wald bleibt eher am Hang
   stehen). Die Schwelle kommt aus einem Histogramm, damit der gewünschte **Anteil** (`ForestFraction`) auch
   herauskommt – gemessen 25 % bei 25 % Vorgabe. Kein Wald im Wasser, auf Bauplätzen oder auf der Straße.
2. **Felder**: rund um die Ortsschwerpunkte Parzellen von 180–200 m Kantenlänge auf ebenem, freiem Grund; Wald auf
   der Parzelle weicht dem Acker, an zwei Seiten steht eine **Hecke** (Bauwerk `DA_Terrain_Hedge`), nicht an Straße,
   Wasser oder Gehöft.
3. **Sumpf**: flacher Uferstreifen entlang der Gewässer (`MarshWidthMeters`), nur wo das Ufer flach ist – Steilufer
   bleiben trocken.
4. **Schnee**: oberhalb einer Höhe über dem tiefsten Punkt (`SnowAboveMeters`, Vorgabe aus).
5. **Aufstellungsräume**: an den Schmalseiten der längeren Achse, Tiefe aus `DeploymentDepthMeters`, Breite aus der
   Karte; der Mittelpunkt wird quer verschoben, bis er frei liegt (kein Wasser, keine Ortschaft, nicht zu steil).
6. **Ziele**: größte Ortschaft, der Übergang nächst der Kartenmitte und die höchste Erhebung im mittleren Drittel
   (bis `ObjectiveCount`).
7. **Kartenname** aus Silben, reproduzierbar über den Startwert („Altental", „Birkenfurt" …).

**Abnahme** `MilSim.Core.World.LandUse` (3 × 2 km): 3 Orte, 42 Gebäude, 6,1 km Straße, 3 Brücken, 3 682 Waldzellen
(25 %), 61 Parzellen, 121 Hecken, 1 640 Sumpfzellen, 3 Ziele – **197 ms**; Sumpf liegt am Wasser, Räume liegen
gegenüber und nicht im Wasser, Kartenname vergeben, **die ganze Karte besteht die Prüfung aus W-M4**
(Räume und Ziele erreichbar, nichts im Wasser), gleicher Startwert = gleiches Ergebnis.

Die vollständig generierte Karte `L_World_Generated` (4 × 4 km, `Scripts/Python/create_world_generated.py`):
6 Orte, 79 Gebäude, 8,2 km Straße, 8 Brücken, 17 659 Waldzellen, 203 Parzellen, 401 Hecken, 4 502 Sumpfzellen,
3 Ziele – Relief und Wasser 1,2 s, Orte und Straßen 3 ms, Landnutzung 50 ms, Prüfung ohne Beanstandung.

**Bekannte Einschränkungen:** Felder sind Parzellen ohne Fruchtart und ohne Feldwege dazwischen; Hecken stehen nur an
zwei Seiten (sonst steht die Karte voll) und sind einzelne Bauwerke statt Linienzüge. Wald ist eine Fläche in der
Flächenkarte – **einzelne Bäume gibt es nicht** (Bewuchs über PCG gehört zur Optik, Kapitel S). Sumpf unterscheidet
nicht zwischen Au und Moor. Die Aufstellungsräume liegen immer an den Schmalseiten (keine Ecken-, Angriffs- oder
Begegnungsaufstellung) und werden nicht auf Fläche geprüft, nur der Mittelpunkt. Ziele sind drei feste Arten; es gibt
keine Gewichtung nach Gefechtswert.

## 17. Ergebnis W-M8 Generierung zur Laufzeit (2026-10-24)

Im Menü steht die Karte **„Karte generieren"** in der Kartenliste. Mit ihr erscheint ein Abschnitt mit Startwert
(samt „Würfeln"), Breite und Tiefe (1–8 km), Geländeart (Flachland, Hügelland, Hochland), Orten je Quadratkilometer
und Waldanteil. Beim Start passiert Folgendes:

1. Die Aufstellung trägt `bGenerateWorld` und `FMilWorldGenSetup` (die wenigen Werte, die der Spieler wählt) und wird
   wie jede andere gespeichert – der Schnellstart wiederholt damit **dieselbe** Karte.
2. Geladen wird die leere Grundkarte `L_World_Runtime` (nur Licht, Himmel, PlayerStart, Weltbauer ohne Beschreibung
   und ein Navmesh-Bereich über 10 × 10 km mit 128-m-Kacheln).
3. `UMilScenarioSubsystem::BuildScenario` erzeugt **zuerst die Welt** (`UMilWorldSubsystem::GenerateAndBuild` →
   `GenerateWorld` aus W-M5 bis W-M7) und nimmt dann die **Aufstellungsräume aus dem Generator** statt aus der
   Karteninfo; die Front zeigt zur Kartenmitte. Danach laufen Kräfteaufbau, KI-Aufträge und Platzierungsphase wie
   bisher.
4. Die Inhalte, aus denen der Generator baut (Ortschaftsbausteine, Brücke, Furt, Hecke) stehen in den
   Projekteinstellungen (`DefaultGame.ini`), nicht in der Aufstellung – das Menü wählt nur Zahlen.

**Abnahme** `MilSim.Game.Integration.WorldRuntime`: Die Grundkarte startet ohne Welt; nach dem Aufbau steht eine
erzeugte Welt („Steinfeld", 2 × 2 km, 109 Bauwerke, 5 Straßen, 4 Räume), und ein Vergleichslauf mit denselben
Parametern liefert **dieselben Höhenstützstellen, Bauwerke und Straßen** wie der Aufbau im Spiel. Beide Seiten stehen
in ihren Räumen, alle 56 Soldaten auf Geländehöhe.

**Dabei drei Fehler gefunden und behoben:**

- **Einheiten schwebten bzw. steckten im Berg.** Der Aufbau setzte die Höhe nur über die Navmesh-Projektion – auf
  einer eben erst erzeugten Welt gibt es aber noch kein Navmesh. Jetzt kommt die Höhe aus dem Höhenfeld (Verband und
  jede einzelne Einheit und jedes Fahrzeug), die Projektion bleibt als Feinschliff.
- **Tiefe und Breite der Aufstellungsräume waren vertauscht.** Ein `FMilDeploymentZone` beschreibt sich im eigenen
  System (X = Tiefe in Blickrichtung, Y = Breite), die Weltbeschreibung dagegen in Weltachsen. Bei Nord-Süd-Front
  stand der Verband deshalb quer zum Raum.
- **Unerreichbare Ziele auf dünn besiedelten Karten.** Ohne zweiten Ort gibt es kein Straßennetz und damit keine
  Brücken; ein Fluss trennte die Karte. Jetzt legt der Generator notfalls **Furten entlang der Verbindungslinie der
  Aufstellungsräume**, und ein Ziel wird nur gesetzt, wenn es vom blauen Raum aus erreichbar ist.

**Bekannte Einschränkungen:** Kein Vorschaubild im Menü (die Vorschau wird im Editor erzeugt; zur Laufzeit fehlt sie
noch), keine Anzeige, wie lange die Erzeugung dauert – bei 8 × 8 km sind es einige Sekunden ohne Rückmeldung. Die
erzeugte Welt wird nicht gespeichert: Derselbe Startwert erzeugt sie neu, ein Abspeichern als Karte gibt es nur über
das Editor-Skript. Das Navmesh entsteht erst nach dem Aufbau rund um die Einheiten; in den ersten Sekunden planen
Fahrzeuge daher über das Kostenraster (W-M3).

## 18. Ergebnis W-M9 Abschluss (2026-10-24)

### Lastfall auf der großen Karte

Neuer Testsatz **`MilSimPerf.World`**: dieselben Lastfälle wie auf der flachen Stress-Karte, aber auf
`L_World_Brigade` (20 × 40 km, Relief, Gelände-Streaming, Navmesh um die Rufer, Fernwegplanung). Gemessen:
**Mech mit 5 040 Soldaten: 7,40 ms im Mittel, p99 10,59 ms** – also nicht schlechter als auf der flachen Karte
(7,8–8,5 / 11,8–12,9), bei 206 von 800 aufgebauten Geländekacheln und 5 Navigations-Rufern. Das Streaming trägt:
Relief und 20 × 40 km kosten die Simulation nichts Zusätzliches, weil nur die Umgebung der Einheiten aufgebaut ist.

Dabei behoben: Verbände wurden beim Aufstellen auf Höhe 0 gesetzt und steckten auf einer Karte mit Relief im Berg.
`UMilOrganizationSubsystem::SpawnFromTemplate` setzt jetzt **jeden Soldaten und jedes Fahrzeug auf die Höhe seines
Platzes**, sobald die Welt ein Relief hat – das wirkt für alle Aufsteller (Szenario, Lastfall, Kartenspawner).

### Karteneditor im Menü

Der Knopf „Karteneditor“ im Hauptmenü ist jetzt belegt. Der Editor arbeitet auf einer **erzeugten Welt** und benutzt
genau die Werkzeuge aus W-M4:

- **Welt erzeugen** mit denselben Reglern wie bei der Kartenwahl (Startwert und „Würfeln“, Breite und Tiefe,
  Geländeart, Orte je km², Waldanteil).
- **Vorschaubild** (640 Bildpunkte breit, Norden oben) als Textur zur Laufzeit. Die Zeichnung liegt jetzt im Kern
  (`MilSim::WorldPreview::Render`), Editor-Asset und Menü nutzen dieselbe.
- **Werkzeuge**: Straße (zwei Klicks), Ortschaft, Wald, Einebnen, Furt, Aufstellungsraum Blau, Aufstellungsraum Rot,
  Ziel. Ein Klick ins Bild setzt das Werkzeug an diese Stelle, Rechtsklick bricht eine angefangene Straße ab; die
  Vorschau wird nach jeder Änderung neu gezeichnet.
- **Prüfen** meldet die Beanstandungen aus W-M4 (Räume und Ziele erreichbar, nichts im Wasser, nichts außerhalb).
- **Weiter: Kräfte** übernimmt die bearbeitete Welt ins Gefecht: Sie hängt an der Spielinstanz und wird beim Aufbau
  **gebaut statt neu erzeugt**; eine andere Kartenwahl verwirft sie.

**Abnahme:** `MilSim.Core.World.Preview` (Bildgröße folgt der Karte, oben links ist Nordwesten, Werkzeuge wirken, die
bearbeitete Welt besteht die Prüfung, die Vorschau zeigt die Änderung) und `MilSim.Game.Integration.WorldEdited`
(eine im Menü bearbeitete Welt wird im Gefecht gebaut, die zusätzliche Straße steht in der Welt).

### Nachtrag W-M10: Depot-Werkzeug (2026-11-09)

Der Karteneditor konnte Gelaende, Wege, Orte, Raeume und Ziele setzen, aber **keinen Nachschub**. Ein dort
gebautes Gefecht hatte Munition, Kraftstoff und Baumaterial nur in den Fahrzeugen der Kraeftewahl. Jetzt:

- **Werkzeuge** "Depot Blau", "Depot Rot" (ein Klick setzt; ein Klick in den Ladebereich eines vorhandenen
  Depots derselben Seite versetzt es) und "Depot weg" (entfernt das naechste im Umkreis von 60 m).
- **Beschreibung:** `UMilWorldDescription::Depots` (`FMilWorldDepot`: Seite 0/1 wie beim Aufstellungsraum,
  Ort, Ladebereich 30 m, Name, Bestand). Die Seite wird erst beim Bauen zur Fraktion der Aufstellung.
- **Bestand** aus `UMilSimSettings::EditorDepotStock` - Daten, kein Code.
- **Pruefen** beanstandet Depots im Wasser, ausserhalb der Karte und ohne Seite.
- **Weltbauer** erzeugt `AMilDepotActor` aufgeschoben (Fraktion und Bestand muessen vor `BeginPlay` stehen,
  dort meldet sich das Depot bei der Logistik an) und raeumt sie beim Neubau wieder ab.

Bewusst nicht enthalten: Bestand je Depot im Menue einstellen (heute ein Standardbestand fuer alle),
Depots im Generator (er setzt keine), Fahrzeuge oder Einheiten im Editor setzen.

### Stand des Kapitels

Umgesetzt: Weltbeschreibung und Weltbauer, Relief in der Simulation, große Karte mit Streaming und Fernwegplanung,
Weltbau-Werkzeuge mit Prüfung und Vorschaubild, vollständiger Generator (Relief, Wasser, Siedlungen, Straßen,
Landnutzung, Räume und Ziele), Generierung zur Laufzeit und Karteneditor im Menü. Karten: `L_World_Test` (Übung),
`L_World_Valley` (hand gebaut), `L_World_Brigade` (20 × 40 km), `L_World_Generated` (generiert), `L_World_Runtime`
(Grundkarte).

**Was offen bleibt (bewusst, mit Begründung):**

1. **World Partition und Landscape** – das Gelände ist ein prozedurales Netz mit eigenem Kachel-Streaming (§12).
   Ferne Kacheln haben keine Kollision, Bauwerke und Straßen werden nicht gestreamt. Das gehört mit der echten
   Darstellung nachgezogen (Kapitel S bzw. Phase 7).
2. **Ortsbild** – Orte sind Bausteinhaufen ohne Ortsplan, Ortsstraßen hängen nicht am Landstraßennetz (§15).
3. **Karteneditor** – er arbeitet auf dem Vorschaubild, nicht in der 3D-Ansicht; es gibt kein Rückgängig und kein
   Speichern der bearbeiteten Welt als Asset (zur Laufzeit lassen sich keine Assets schreiben). Der Schnellstart
   erzeugt aus dem Startwert neu – ohne die Bearbeitung.
4. **Generierung großer Karten** – 20 × 40 km sind nicht durchgerechnet; die Erosion ist dort durch den Tropfendeckel
   grob, und die Dauer ist nicht gemessen. Die Hand-Karte `L_World_Brigade` deckt diese Größe ab.

## 19. Nacharbeit aus dem Spieltest (2026-10-24)

**Zwei Fehler behoben:**

- **Man kam aus der Aufstellungsphase nicht heraus** und konnte deshalb weder marschieren noch feuern lassen: Die
  Aufstellungsleiste mit „Gefecht beginnen" wurde nur im `BeginPlay` des Spielers erzeugt, das Szenario wird aber
  erst danach aufgebaut (`AMilGameMode::StartPlay`) – die Leiste erschien also nie, während die Phase alle Befehle
  abfing. Die Leiste wird jetzt im Takt nachgezogen, und die **Eingabetaste** beendet die Phase ebenfalls.
- Absturz beim Klick in der Aufstellungsphase mit reiner Fahrzeugauswahl (siehe Commit `44fe0f9`).

**Verbesserungen auf Wunsch des Benutzers:**

| Wunsch | Umsetzung |
|---|---|
| Doppelklick im Einheitenbaum springt zur Einheit | Der Verbandsbaum reagiert jetzt wie die Fahrzeugliste: Doppelklick wählt und setzt die Kamera auf die Auswahl |
| Boden nach Untergrund einfärben | Das Geländenetz färbt seine Eckpunkte aus der Flächenkarte (Wald dunkelgrün, offenes Gelände hellgrün, Wasser blau, Schlamm braun, Schnee weiß, Straße grau); das Platzhalter-Material `M_MilTerrain` zeigt die Eckpunktfarbe |
| Minimap einfärben (dezent) | Die Minimap legt ein grobes Raster (40 × 40) derselben Farben mit 35 % Deckung über den Hintergrund; alte Karten ohne Flächenkarte bleiben wie bisher |
| Rot und Blau dieselben Kräfte | Der Kräftekatalog gibt beiden Seiten **alle** Gliederungen; die eigene Seite steht vorn, fremde sind mit „[andere Seite]" gekennzeichnet |
| Aufstellungsraum ziehbar und drehbar | Im Karteneditor zieht man Räume und Ziele als Rechteck auf; das Mausrad dreht sie in 15°-Schritten. Die Drehung wird zur Front des Aufstellungsraums im Gefecht |
| Dynamischer zeichnen | Wald und Einebnen malen beim Ziehen, eine Straße entsteht durch Ziehen und wird mit der rechten Maustaste abgeschlossen |

### Nachtrag aus dem zweiten Spieltest (2026-10-24)

- **Geländefarben waren nicht zu sehen** (einheitlich blaugraue Fläche, Minimap dagegen bunt): Das Platzhalter-Material
  `M_MilTerrain` wurde im **Konstruktor** des Gelände-Actors geladen. Der läuft beim Anlegen des CDO zur Modulladezeit,
  dort liefert `LoadObject` noch `nullptr` – die Kacheln bekamen gar kein Material und zeigten das weiße
  Standardmaterial, das der atmosphärische Dunst blaugrau färbt. Das Material wird jetzt in `BuildFrom` zur Laufzeit
  geladen, mit Warnung im Log, falls es fehlt.
- **Standardformation bei der Aufstellung**: Zusammenhängende Verbände bleiben beisammen und stehen nebeneinander.
  Formationen wie der Keil lösen die Unterverbände auf (`bFlattenSubunits`) und verteilten damit die Gruppen eines
  Zuges über die ganze Front. Beim Aufstellen bekommt jetzt **jede Ebene mit Unterverbänden** die Form „Verbände
  nebeneinander" (rekursiv über den Teilbaum, `MilSim::Scenario::ApplyDeploymentFormations`); nur Verbände ohne
  Unterverband behalten die Standardform ihrer Ebene (Trupp im Keil, Gruppe in Schützenreihe). Eine im Szenario
  ausdrücklich gewählte Formation gilt weiterhin für den obersten Verband. Der Formationskatalog der Gruppe enthält
  dafür zusätzlich „Verbände neben-/hintereinander" (Gruppen mit Truppen darunter).
- **Platzbedarf beim Aufstellen** wird nicht mehr aus der Fläche geschätzt, sondern mit denselben Regeln gerechnet,
  nach denen die Formation später aufbaut (`UMilFormationSubsystem::EstimateDeploymentFootprint` ruft
  `MilSim::Formation::LayoutElements` über den Bauplan auf). Sonst standen die Verbände nach der Umstellung über den
  Rand des Aufstellungsraums hinaus.

### Nachtrag: Acker und Minimap (2026-10-24)

- **Felder haben jetzt einen eigenen Untergrund** `MilSim.Surface.Field` (Acker). Der Generator malt die Feldparzellen
  damit aus (Wald und offenes Gelände weichen, Wasser und Straßen bleiben). Dargestellt wird er **braun-grau
  gestreift** wie Ackerfurchen: zwei Töne im Wechsel, 12 m breit, rund 20° schräg, damit die Streifen nicht mit dem
  Kachelraster zusammenfallen. Dafür gibt es `MilSim::WorldPreview::SurfaceColorAt(Tag, Ort)` – dieselbe Farbe nutzen
  Gelände, Vorschaubild und Minimap. Spielerisch verhält sich Acker wie offenes Gelände.
- **Minimap als Bild statt Klötzchen:** Die Einfärbung war ein Raster aus 40 × 40 Rechtecken. Jetzt entsteht einmalig
  eine Textur mit 256 × 256 Bildpunkten aus der Flächenkarte, dazu eine leichte Schummerung nach der Geländeneigung,
  und die HUD zeichnet sie mit einem einzigen Aufruf (statt 1600 Rechtecken).

### Nachtrag: vierter Spieltest (2026-10-24)

- **Klötze in der Landschaft** waren **Hecken** an den Feldgrenzen. Zwei Fehler: Der Generator setzte je Parzellenseite
  nur **ein** Stück in der Kantenmitte, und er drehte es falsch – die Hecke ist (wie Mauer und Zaun) schmal in X und
  10 m lang in **Y**, stand also quer zur Kante. Jetzt entsteht je Seite eine **durchgehende Reihe** richtig gedrehter
  Stücke, die als Feldgrenze lesbar ist.
- **Einheiten liefen ins Wasser.** Auf hand gebauten Karten sperrt ein `AMilSurfaceVolume` mit `MilSim.Surface.Water`
  das Navmesh (`NavArea_Null`); die **erzeugte** Welt hatte nur die Flächenkarte, also führte das Navmesh mitten durch
  Fluss und See. Der Weltbauer baut jetzt aus der Flächenkarte Sperrquader über allen Wasserflächen
  (`UMilWorldSubsystem::BuildWaterVolumes`). Damit nicht je Zelle ein Actor entsteht, werden gleiche Zellen zu
  möglichst großen Rechtecken zusammengefasst (zeilenweise Läufe, danach gleiche Läufe verschmolzen) – auf einer
  2 × 2 km-Karte sind das rund 230 Quader aus 1200 Zellen. Die Wasserfläche der Quader bleibt unsichtbar
  (`bShowWaterPlane = false`), weil das Gelände das Wasser bereits einfärbt. Damit greift wieder der vorhandene
  Querungsplaner: Soldaten und Fahrzeuge planen über **Brücke oder Furt**
  (`UMilEngineeringSubsystem::PlanViaCrossing`) bzw. schwimmen langsam. Prüfung im Test
  `MilSim.Game.Integration.WorldRuntime`: Wasserzellen neben vorhandenem Navmesh sind nicht begehbar.

### Nachtrag: dritter Spieltest (2026-10-24)

- **Geländefarben weiterhin weiß/blaugrau – das Material war leer.** Der erste Verdacht (Laden im Konstruktor) war
  zwar richtig und ist behoben, aber die eigentliche Ursache lag im Inhaltsskript: `connect_material_property` wurde
  für die Eckpunktfarbe mit dem Ausgangsnamen `"RGB"` aufgerufen. Der Aufruf liefert in UE 5.7 `False` und verbindet
  nichts – der Rückgabewert wurde nicht geprüft. `M_MilTerrain` hatte dadurch **keine** Grundfarbe (0 Shader-Anweisungen),
  und Unreal zeichnete das weiße Standardmaterial. Richtig ist der leere Ausgangsname `""`. Das Skript prüft jetzt jeden
  Rückgabewert und lädt das Material nach dem Speichern noch einmal, um die Verbindung zu bestätigen.
- **Aufstellung war zu breit.** Zuerst bekam *jede* Ebene mit Unterverbänden „nebeneinander“ – damit standen auch die
  Truppen einer Gruppe nebeneinander und ein Zug wurde über 100 m breit, der optisch in weit getrennte Haufen zerfiel.
  Jetzt stellt die **unterste Gliederungsebene** (deren Unterverbände selbst keine mehr haben, also die Gruppe mit ihren
  Truppen) **hintereinander** auf, alles darüber nebeneinander. Kein Verband wird aufgelöst, die Breite bleibt im Rahmen.
- **Ortschaften zeichnen jetzt beim Ziehen** (eigener Mindestabstand von 200 m, damit die Orte nicht ineinanderstehen) –
  bisher malten nur Wald, Einebnen und Straße dynamisch.

### Nachtrag: Karteneditor fror nach jedem Klick ein (2026-10-24)

Der Klick auf das Vorschaubild nahm die Maus für das **ganze Menü** gefangen
(`CaptureMouse(SharedThis(this))`), während der Freigabe-Handler am Bild-Widget hängt. Slate schickt Bewegung und
Loslassen an das fangende Widget – also an das Menü statt an das Bild. Damit lief `OnEditorImageReleased` nie, die
Maus blieb gefangen und das Menü nahm keine Eingaben mehr an, bis ein Fensterwechsel den Fang löste. Die Maus wird
jetzt an das Vorschaubild gefangen; zusätzlich gibt `SMilMainMenu::OnMouseButtonUp` einen hängenden Fang als
Sicherheitsnetz frei. Nebenbei: Die Vorschau legte bei jeder Aktualisierung eine neue 640 × 480-Textur an (beim Malen
im Ziehen viele je Sekunde) – sie wird jetzt weiterverwendet, solange die Größe passt.

**Offen aus dieser Liste:** „grau Stadt" und „gelb Strand" fehlen noch als eigene Untergründe – es gibt bisher keine
Flächenart Siedlung (Ortschaften sind Bauwerke) und keinen Strand (der kommt mit Kapitel B See). Beides gehört in
die Flächenkarte und ist in Kapitel S bzw. B aufzunehmen.
