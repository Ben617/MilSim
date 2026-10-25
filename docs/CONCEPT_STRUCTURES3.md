# CONCEPT_STRUCTURES3.md – Kapitel S: Strukturen nutzbar und ansehnlich

Stand: 2026-10-24. **Konzept, alle Entscheidungen getroffen (§10); umsetzungsreif.** Auftrag des Benutzers (2026-10-23): „Füge ein Kapitel am Ende ein, in dem Strukturen nutzbar gemacht werden sollen (Häuser begehbar, Stellungen usw. nutzbar und grafisch aufbereiteter)." Reihenfolge: **nach Kapitel W** (letztes Kapitel der jetzigen Planung).

Grundlage: `docs/CONCEPT_STRUCTURES.md` (H: Gebäudekatalog, Besetzen/Räumen, Schadensstufen), `docs/CONCEPT_STRUCTURES2.md` (H2: Grundrisse, Laufwege im Gebäude, Schnittansicht, Brand, Gebäudegenerator), `docs/CONCEPT_ENGINEERING.md` (Pioniere: Bauwerke mit Schutz, Sperren, Minen), `docs/CONCEPT_WORLD.md` (W: Weltbeschreibung, Gelände, Streaming).

## 1. Ausgangslage

Was heute läuft:

- Gebäude sind Datensätze mit Geschossen, Plätzen, Grundriss (Räume, Türen, Treppenhaus) und Schadensstufen; Verbände besetzen und räumen sie, Laufwege gehen über einen Raumgraphen, es gibt Brand und eine Schnittansicht beim Hineinzoomen.
- Feldbefestigungen (Schützenloch, Graben, Bunker, Stellung) geben **Schutz als Zahl**, wenn eine Einheit „in Stellung" ist; Sperren wirken über Navmesh-Flächen.
- **Darstellung ist durchweg Platzhalter:** ein flacher Quader je Bauwerk in Grundrissgröße, Farbe nach Typ. Die Schnittansicht zeigt niedrige Wände des Erdgeschosses.

Was dadurch fehlt (die Einschränkungen aus H2 und ENG):

- **Öffnungen sind nur Daten.** Fenster und Türen sind Marken, die Wand bleibt ein geschlossener Quader. Sicht und Schuss laufen über die Fensterplätze, nicht durch echte Lücken. Man kann nicht „durch das Fenster schießen", sondern nur „von einem Fensterplatz aus".
- **Innen sieht man nichts.** Die Schnittansicht zeigt das Erdgeschoss als Linien; wo die Besatzung steht, in welchem Raum gekämpft wird, welche Treppe gehalten wird – nichts davon ist zu sehen.
- **Stellungen sind unsichtbar.** Ein Schützenloch ist ein Quader, kein Loch; ein Graben ist kein begehbarer Weg, sondern eine Fläche mit Schutzwert. Richtung spielt keine Rolle: Ein Graben schützt von hinten genauso wie von vorn.
- **Keine Geschossebene im Gefecht.** Oberes Stockwerk, Dach und Keller sind Plätze mit Höhe, aber ohne eigene Wirkung (kein Dachschuss, kein Schutz im Keller gegen Steilfeuer).
- **Kein Bauteilsatz.** Jedes neue Gebäude ist ein Quader mit anderen Maßen; der Gebäudegenerator (H2-M3) erzeugt Grundrisse, aber keine Geometrie.

## 2. Ziel

- **a. Gebäude wirklich nutzbar:** Öffnungen als echte Lücken (Sicht, Schuss, Einstieg), Plätze mit Schussfeld, Geschosse mit eigener Wirkung, Treppe und Tür als Engstelle, Besatzung sichtbar.
- **b. Stellungen nutzbar:** Schützenloch, Graben, Bunker und Unterstand als begehbare Bauwerke mit Richtung, Ein- und Ausstieg, Deckung nach Schussrichtung und sichtbarem Erdwall.
- **c. Grafisch aufbereitet:** ein modularer Bauteilsatz (Wand, Fenster, Tür, Decke, Dach, Treppe, Erdwall, Sandsack) statt Quadern – als **eigene Platzhalter-Geometrie**, sauber instanziert, mit Schadensstufen und Schnittansicht, ohne fremde Modelle zu behaupten.

Nicht in diesem Kapitel: fotorealistische Modelle und Texturen, Animationen (Türen öffnen, Leitern steigen), Zerstörung mit Physik, Innenausstattung.

## 3. a. Gebäude nutzbar

### 3.1 Öffnungen
- `FMilStructureOpening` je Wandabschnitt: Art (Fenster, Tür, Mauerbruch), Geschoss, Lage und Breite in der Wand, Zustand (offen, verbarrikadiert, zerstört).
- **Wirkung auf Sicht und Schuss:** Die Wandkollision bekommt Lücken (Wandmodule mit Aussparung). Sichtlinie und Geschossbahn prüfen Öffnungen statt Fensterplätze; ein Schütze am Fenster hat ein **Schussfeld** (Sektor aus Fensterbreite und Raumtiefe), nach außen frei, zur Seite begrenzt.
- **Verbarrikadieren** (Pionierarbeit, kurze Dauer): Öffnung zu, Schutz hoch, Sicht weg; **Mauerbruch** (Sprengladung, Panzerfaust, Fahrzeug) erzeugt eine neue Öffnung.

### 3.2 Geschosse im Gefecht
- **Oberes Geschoss:** größere Sichtweite (Höhe zählt in der Sichtlinie), besseres Schussfeld, dafür schlechter Schutz gegen Steilfeuer und Einsturzgefahr bei Treffern.
- **Dach:** Platz für Beobachter und Flugabwehr im Nahbereich (A-M12), ohne Deckung.
- **Keller:** Schutz gegen Steilfeuer und Splitter, kein Schussfeld; Sammelplatz für Verwundete.
- **Einsturz:** Zerstörte Geschosse nehmen ihre Plätze mit (H-M4 ist vorbereitet), Besatzung erleidet Schaden.

### 3.3 Eindringen und Engstellen
- **Zugänge:** Tür, Fenster im Erdgeschoss (langsam), Mauerbruch; jeder Zugang hat eine Dauer und macht den Soldaten währenddessen verwundbar.
- **Treppe und Tür** als Engstelle: Nur wenige Soldaten gleichzeitig, Verteidiger mit Wirkungsvorteil (Werte aus dem Nahkampfkapitel), Handgranate vor dem Eindringen bleibt wie in H2-M5.
- **Türen** öffnen/schließen als Zustand (kein Animationsaufwand): geschlossene Tür sperrt Sicht, kostet Zeit beim Durchgang.

### 3.4 Besatzung sichtbar
- Soldaten im Gebäude stehen auf ihren Plätzen (Fenster, Raum, Treppe) und sind in der Schnittansicht zu sehen; von außen nur durch Öffnungen.
- Symbol am Gebäude: wer drin ist, wie stark, in welchem Geschoss (Kurzanzeige für die Führung).

## 4. b. Stellungen nutzbar

| Bauwerk | Nutzung | Darstellung |
|---|---|---|
| Schützenloch | 1–2 Plätze, Deckung nach vorn und zur Seite, Kopf raus zum Schuss | Mulde mit Aushub, zwei Sandsackreihen |
| Schützengraben | **begehbar**: eigener Weg (Navmesh-Korridor im Graben), gedeckte Bewegung entlang der Linie, Plätze an der Brustwehr | Grabenprofil aus Modulen, Erdwall zur Feindseite |
| Höhle / Stollen (Entscheidung §10 Nr. 6) | in den Hang oder vom Graben aus gegraben: Plätze innen, voller Schutz gegen Steilfeuer, kein Schussfeld, nur der Eingang ist verwundbar | Eingangsrahmen im Erdwall, Innenraum nur in der Schnittansicht |
| Unterstand / Bunker | Plätze innen, Schutz gegen Steilfeuer, Schießscharte mit engem Schussfeld | Betonkörper mit Scharte und Erdabdeckung |
| Stellung für Fahrzeuge | Fahrzeug steht tiefer, nur Turm frei (Trefferzone Rumpf geschützt) | Wanne mit Rampe |
| Sandsackmauer / Barrikade | Deckung ohne Platz, Sicht darüber | Sandsackmodule |

Gemeinsame Regeln:

- **Richtung zählt:** Jedes Stellungsbauwerk hat eine Frontrichtung; Deckung gilt im Sektor nach vorn (heute richtungslos), von hinten offen.
- **Ein- und Aussteigen** mit Dauer (wie Auf-/Absitzen), währenddessen ungeschützt.
- **Verbindung:** Gräben lassen sich aneinanderreihen; Soldaten bewegen sich darin gedeckt (Sichtsperre durch den Erdwall, nicht nur ein Schutzwert).
- **Grabenanlage** (Entscheidung §10 Nr. 6): Ein Graben ist nicht nur ein Korridor, sondern der Anschluss für weitere Bauwerke – **Unterstände**, **Höhlen/Stollen** und **Bunker** hängen als eigene Bauwerke am Korridor. Wer im Graben läuft, erreicht sie gedeckt; Steilfeuer auf den Graben treibt die Besatzung in Unterstand oder Höhle. Technisch: ein Bauwerk „Grabenabschnitt“ mit Anschlusspunkten, an denen die anderen Bauwerke hängen (kein Sonderfall je Kombination).
- **Tarnung:** Stellungen werden später erkannt (Erfassbarkeitsfaktor), solange nicht geschossen wird.

## 5. c. Grafische Aufbereitung

- **Bauteilsatz (eigene Platzhalter-Geometrie, klar als Platzhalter gekennzeichnet):** Wandstück, Fensterstück, Türstück, Ecke, Geschossdecke, Flachdach, Satteldach, Treppe, Erdwall, Grabenstück, Sandsack, Betonteil. Erzeugt als einfache Meshes (Quader, Keile) im Editor-Skript – keine fremden Modelle.
- **Aufbau je Gebäude:** Der Gebäudegenerator (H2-M3) setzt aus dem Grundriss die Bauteile als **Instanced Static Mesh** zusammen (ein Bauteiltyp = eine Instanzkomponente je Gebäude bzw. je Ortschaft).
- **Material:** wenige Materialien (Putz, Beton, Ziegel, Holz, Erde, Sandsack) mit Farbvarianten je Gebäude; Fenster als dunkle Fläche.
- **Schnittansicht 2.0:** Beim Hineinzoomen verschwinden Dach und obere Geschosse stufenweise; Wände bleiben halbhoch, Besatzung und Räume sind sichtbar; außerhalb der Nahzone wieder das volle Gebäude.
- **Schadensstufen sichtbar:** Löcher in Wandmodulen, fehlende Geschosse, Trümmerhaufen, Rußspuren nach Brand.
- **Umgebung:** Zäune, Hecken, Mauern und Vorgärten aus denselben Modulen; Bewuchs über PCG (wie in Kapitel W für die Optik vorgesehen).

## 6. Datenmodell (Erweiterungen)

- `UMilStructureDefinition`: `Openings` (Art, Geschoss, Wandseite, Lage, Breite), `FloorKinds` (Keller/Erdgeschoss/Obergeschoss/Dach), `Facing` (Frontrichtung für Stellungen), `CoverSector` (Deckungswinkel), `PartSet` (Bauteilsatz und Materialvariante).
- `FMilStructureSlot` bekommt `Opening` (an welcher Öffnung der Platz liegt) und `FireArc` (Schussfeld).
- Zustände im Pioniersystem: Öffnung offen/verbarrikadiert/zerstört, Tür offen/zu – wie die Schadensstufen als Daten, nicht im Actor.

## 7. Auswirkungen auf vorhandene Systeme

- **Sicht und Schuss** (`UMilCombatSubsystem`): Öffnungen statt Fensterplätze, Schussfeld je Platz, Geschosshöhe in der Sichtlinie.
- **Deckung** (`UMilCoverSubsystem`): Richtungsabhängige Deckung aus `Facing` und `CoverSector`.
- **Bewegung:** Grabenkorridore als eigene Navmesh-Fläche (wie Straßen in H2-M1), Zugänge mit Dauer.
- **Darstellung** (`AMilStructureActor`): Bauteile statt Quader, Instanzierung, Schnittansicht, Schadensstufen.
- **Weltbau (Kapitel W):** Der Weltbauer setzt die Bauteile; der Gebäudegenerator liefert Grundriss **und** Bauteilliste. Ortschaften aus W-M6 bekommen damit ihr Aussehen.

## 8. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| S-M1 Bauteilsatz und Gebäudeaufbau | Platzhalter-Bauteile als Meshes, Gebäude aus Grundriss zusammengesetzt (Instanced Static Mesh), Materialien | Sichttest: Ortschaft steht als Gebäude, nicht als Quader |
| S-M2 Öffnungen | `Openings` in Daten und Geometrie, Lücken in der Kollision, Sicht und Schuss durch Öffnungen, Schussfeld je Platz | Test: Schütze am Fenster trifft nur im Sektor; geschlossene Wand sperrt |
| S-M3 Eindringen und Engstellen | Zugänge (Tür, Fenster, Mauerbruch) mit Dauer, Verbarrikadieren, Treppe/Tür als Engstelle, Türzustand | Test: Gruppe bricht ein, Verteidiger hält die Treppe |
| S-M4 Geschosse im Gefecht | Keller/Obergeschoss/Dach mit eigener Wirkung (Sicht, Schutz gegen Steilfeuer, Einsturz) | Test: Steilfeuer trifft das Obergeschoss, Keller schützt |
| S-M5 Schnittansicht 2.0 und Besatzung | Stufenweises Ausblenden, sichtbare Besatzung und Räume, Gebäudeanzeige für die Führung | Sichttest: Ortskampf ist nachvollziehbar |
| S-M6 Stellungen nutzbar | Frontrichtung, richtungsabhängige Deckung, Ein-/Ausstieg mit Dauer, Fahrzeugstellung | Test: Deckung nur nach vorn; Fahrzeug in Stellung bleibt am Rumpf heil |
| S-M7 Grabenanlagen | Grabenkorridor als Weg, gedeckte Bewegung, Sichtsperre durch den Erdwall, Grabenmodule; am Korridor angeschlossen: Unterstand, **Höhle/Stollen** und Bunker (Entscheidung §10 Nr. 6) | Test: Soldat läuft im Graben ungesehen; Steilfeuer treibt ihn in die Höhle |
| S-M8 Schäden, Umgebung, Abschluss | sichtbare Schadensstufen und Trümmer, Zäune/Mauern/Bewuchs, Lastfall **Urban3**, Doku | Tag `structures3` |

## 9. Gestellte Fragen (beantwortet in §10)

1. **Grafiktiefe:** eigener Platzhalter-Bauteilsatz (Vorschlag: einfache Meshes aus dem Editor-Skript, klar Platzhalter) – oder sollen fertige Modelle (Marketplace/Quixel/Eigenbau in Blender) eingebunden werden? Letzteres kann ich nicht erzeugen, nur einbinden.
2. **Umfang der Innenräume:** alle Gebäudetypen begehbar und mit Öffnungen – oder zunächst nur Wohnhaus, Plattenbau, Scheune, Schule (die vier aus dem Ortskampf)?
3. **Keller:** aufnehmen (Schutz gegen Steilfeuer) oder weglassen?
4. **Dachkampf:** Plätze auf dem Dach (Beobachter, tragbare Flugabwehr) – ja?
5. **Türen:** als Zustand (offen/zu, Zeitkosten) – reicht das, oder soll man sie aufbrechen/sprengen können (eigene Handlung)?
6. **Gräben:** als eigenes Bauwerk mit Korridor (Vorschlag) oder als Kette von Schützenlöchern?
7. **Reihenfolge:** erst Grafik (S-M1) und dann Spielwirkung (S-M2 ff.) wie vorgeschlagen – oder umgekehrt (Wirkung zuerst, Aussehen am Ende)?
8. **Umfang gegenüber Phase 8:** Dieses Kapitel bleibt bei Platzhaltern mit klarer Struktur; die „realen Modelle" aus `docs/CONCEPT_FORCES.md` (Phase 8) kommen später darüber. Einverstanden?


## 10. Getroffene Entscheidungen (2026-10-24)

| Nr. | Frage | Entscheidung | Folge im Konzept |
|---|---|---|---|
| 1 | Grafiktiefe | **Eigener Platzhalter-Bauteilsatz** (Wand, Fenster, Tür, Ecke, Decke, Dach, Treppe, Erdwall, Grabenstück, Sandsack, Betonteil) als einfache Meshes aus dem Editor-Skript. Keine fremden Modelle; klar als Platzhalter gekennzeichnet. | §5, S-M1 |
| 2 | Umfang der Innenräume | **Alle Gebäudetypen, aber in zwei Stufen:** zuerst die vier aus dem Ortskampf (Wohnhaus, Plattenbau, Scheune, Schule) in S-M2, der Rest in S-M8. | §3, S-M2/S-M8 |
| 3 | Keller | **Aufnehmen** – Schutz gegen Steilfeuer und Splitter, kein Schussfeld, Sammelplatz für Verwundete. | §3.2, S-M4 |
| 4 | Dachkampf | **Ja** – Plätze auf dem Dach für Beobachter und tragbare Flugabwehr (A-M12), ohne Deckung. | §3.2, S-M4 |
| 5 | Türen | **Beides, aber schlank:** Zustand offen/zu (Sichtsperre, Zeitkosten) **und** Aufbrechen als Dauerwert am Zugang – kein eigenes Befehlssystem; Sprengen läuft über den Mauerbruch. | §3.3, S-M3 |
| 6 | Gräben | **Eigenes Bauwerk mit begehbarem Korridor**, und zwar als **Grabenanlage**: am Korridor hängen **Unterstände, Höhlen/Stollen und Bunker** als eigene Bauwerke mit Anschlusspunkten. Höhle/Stollen ist neu (voller Schutz gegen Steilfeuer, kein Schussfeld, nur der Eingang verwundbar). | §4 erweitert, S-M7 |
| 7 | Reihenfolge | **Grafik zuerst** (S-M1 Bauteilsatz), danach die Spielwirkung – Öffnungen, Schussfelder und Schnittansicht hängen an der Geometrie. | §8 unverändert |
| 8 | Abgrenzung zu Phase 8 | **Einverstanden:** Platzhalter mit klarer Struktur; die realen Modelle (`docs/CONCEPT_FORCES.md`, Phase 8) kommen später darüber. | §2, §5 |

Damit ist Kapitel S entschieden und umsetzungsreif. Begonnen wird es als **letztes** Kapitel – davor Korrekturen und
Spielertests sowie Kapitel B See.


## 11. Ergebnis S-M1 (2026-10-24): Bauteilsatz und Gebäudeaufbau

**Ziel:** Gebäude stehen nicht mehr als ein Quader da, sondern werden aus Platzhalter-Bauteilen zusammengesetzt.

**Geänderte Dateien**

| Datei | Inhalt |
|---|---|
| `Source/MilSimCore/Public|Private/MilStructureParts.h/.cpp` | **neu** – `MilSim::Parts::BuildBuilding` zerlegt ein Gebäude in Bauteile |
| `Source/MilSimGame/Public|Private/MilStructureActor.h/.cpp` | Bauteile als Instanzen, ein Satz je Werkstoff; Quader bleibt unsichtbarer Körper |
| `Source/MilSimTests/Private/MilStructures3Tests.cpp` | **neu** – `MilSim.Core.Structures3.Parts` |

**Architekturentscheidung.** Die Zerlegung ist eine **reine Rechnung** im Kern (kein Actor, keine Welt): Sie bekommt
die Bauwerksdefinition samt Grundriss (H2-M3) und liefert eine Liste von Quadern mit Mitte, Größe, Drehung, Neigung,
Werkstoff, Art und Geschoss. Damit ist sie headless prüfbar, und die Darstellung bleibt austauschbar. Die Darstellung
setzt die Bauteile als **Instanzen** – ein `InstancedStaticMeshComponent` je Werkstoff (Putz, Beton, Ziegel, Holz,
Erde, Sandsack, Glas), alle aus dem Engine-Würfel skaliert. Keine fremden Modelle (Entscheidung §10 Nr. 1).

**Was ein Gebäude jetzt ausmacht**

- **Außenwände** je Geschoss und Seite, an den Öffnungen unterbrochen: Wandstück – Brüstung – Sturz – Wandstück.
- **Öffnungsfüllung:** dunkle Scheibe (Fenster) bzw. Türblatt (Holz), dünn in der Wandmitte.
- **Geschossdecke** je Geschoss, **Innenwände** aus dem Grundriss (doppelte Wände zwischen Nachbarräumen werden über
  ein Raster zusammengefasst), **Treppe** als geneigte Platte im Treppenhaus.
- **Dach:** Satteldach aus zwei geneigten Platten bei niedrigen, schmalen Gebäuden (Haus, Scheune, Kirche),
  sonst Flachdach (Wohnblock, Halle, Hochhaus).

Zahlen aus dem Test: Wohnhaus (2 Geschosse, 10 × 8 m) 95 Bauteile, Wohnblock (4 Geschosse, 20 × 12 m) 280, Scheune 26,
Kirche 35.

**Bewusst noch nicht:** Die Bauteile haben **keine Kollision** – Sicht und Schuss laufen weiter gegen den (jetzt
unsichtbaren) Quader. Erst **S-M2** gibt den Öffnungen echte Lücken in der Kollision und Schussfelder je Platz; so
bleiben alle vorhandenen Sicht- und Schussregeln in diesem Meilenstein unverändert gültig. Die Schnittansicht blendet
die Bauteile vorerst komplett aus (geschossweises Ausblenden: S-M5). Baustellen (`BuildProgress < 1`) bleiben der
wachsende Quader, Trümmer bleiben der flache Quader.

**Prüfung.** `MilSim.Core.Structures3.Parts`: je Geschoss genau eine Decke, Dach vorhanden, nichts außerhalb des
Grundrisses, nichts über dem Dach oder unter dem Boden, kein Wandstück über einer Fenstermitte (Öffnungen bleiben
frei), Teileinsturz liefert nur die unteren Geschosse.

**Sichttest (Benutzer):** eine Karte mit Ortschaft öffnen (z. B. „Ortschaft 2" oder eine erzeugte Karte) und
hineinzoomen – Häuser haben jetzt Wände mit Fenstern und Türen, Geschossdecken und ein Dach statt eines Klotzes.


## 12. Ergebnis S-M2 bis S-M5 (2026-10-24)

### S-M2 Öffnungen wirken

- **Sicht und Schuss durch Öffnungen:** `UMilCombatSubsystem::TraceThroughOpenings` ersetzt den einfachen Weltstrahl.
  Trifft der Strahl ein Gebäude, wird gefragt, ob der Treffpunkt in einer Öffnung liegt
  (`AMilStructureActor::IsOpeningAt`); wenn ja, läuft er dahinter weiter (bis zu sechs Abschnitte, also Ein- und
  Austritt mehrerer Gebäude). Trifft er die Wand, sperrt sie wie bisher.
- **Architekturentscheidung:** Der Körper des Gebäudes bleibt **ein** Quader. Jedes Wandstück mit eigener Kollision
  wäre bei rund 1300 Gebäuden je Karte und 95–280 Bauteilen je Gebäude nicht bezahlbar (über 100 000 Kollisionskörper).
  Die Öffnungsprüfung rechnet stattdessen mit den Daten des Grundrisses – ein Punkttest je Treffer.
- **Schussfeld:** `FMilStructureSlot::FireArc` (halber Öffnungswinkel; 0 = frei). Standard: Fenster 55°, Tür 45°,
  Dach und Innenraum frei. Das Pioniersystem führt je Einheitenindex das Schussfeld mit
  (`GetFireArcs`, `IsInFireArc`), die Zielsuche im Kampfsystem prüft es vor der Sichtlinie. Ein Schütze am Fenster
  bekämpft also nur, was in seinem Sektor liegt – seitlich sperrt die Wand.

### S-M3 Eindringen, Engstellen, Türen, Mauerbruch

- **Zustand je Öffnung** (`EMilOpeningState`): offen, Tür zu, verbarrikadiert, Mauerbruch. Geschlossene und
  verbarrikadierte Öffnungen sperren Sicht und Schuss wie Wand; der Mauerbruch ist bodentief und 1,8 m breit.
- **Mauerbruch** (H-M3 gab es schon als zusätzlichen Eingang) ist jetzt eine **echte Lücke**: Panzerabwehrwirkung an
  einer Gebäudewand ruft `AMilStructureActor::AddBreach`, die Wand bekommt dort ein Loch – sichtbar, begehbar,
  durchschießbar.
- **Verbarrikadieren:** `UMilEngineeringSubsystem::StartBarricade` (15 s Arbeit, Soldat in der Nähe) setzt die Öffnung
  auf verbarrikadiert; die Darstellung legt Bretter hinein.
- **Eindringen kostet Zeit:** Tür und Mauerbruch 2 s, Fenster 6 s. Währenddessen zählt der Soldat **nicht** als im
  Gebäude – er hat also weder Schutz noch Deckung.
- **Tür als Engstelle:** Im Raumkampf drängen sich höchstens drei Angreifer gleichzeitig durch eine Tür
  (`ClearDoorAttackers`), an der Treppe wie bisher zwei mit stärkerem Verteidiger.

### S-M4 Geschosse im Gefecht

- **Keller** als neue Platzart (`EMilSlotKind::Basement`): Der Gebäudegenerator legt bis zu vier Kellerplätze an
  (nur Gebäude mit Innenplätzen – eine Scheune hat keinen Keller). Sie liegen unter dem Erdgeschoss und haben kein
  Schussfeld.
- **Schutz je Geschoss** (`MilFloorProtectionFactor`), wirkt auf Steilfeuer und Splitter: Keller 0,35 – Erdgeschoss
  1,0 – je Obergeschoss +0,25 (höchstens 1,75) – Dach 2,0 (keine Deckung). Direktes Feuer bleibt unverändert, dort
  zählt die Wand.
- Höhe und Sicht aus dem Obergeschoss ergeben sich schon aus der Platzhöhe (`SlotLocation`), Einsturz und
  Teileinsturz aus H-M4.

### S-M5 Schnittansicht 2.0

Statt „Gebäude ganz ausblenden" wird jetzt **stufenweise abgetragen**: `SetCutawayFloors(n)` zeigt n Geschosse, das
Dach fällt zuerst, die Wände des obersten sichtbaren Geschosses bleiben **halbhoch** – man sieht in die Räume, das
Gebäude bleibt aber als Baukörper erkennbar. Die Kamera wählt die Stufe aus dem Zoom: dicht unter der Schwelle fällt
nur das Dach, ganz nah bleibt das Erdgeschoss.

**Noch nicht:** Die Besatzung wird in der Schnittansicht nicht eigens hervorgehoben (die Soldaten stehen auf ihren
Plätzen und sind sichtbar, es gibt aber keine Gebäudeanzeige für die Führung) – das bleibt für S-M8 offen.


## 13. Ergebnis S-M6 bis S-M8 (2026-10-24)

### S-M6 Stellungen nutzbar

- **Richtung zählt:** `UMilStructureDefinition::CoverSector` (halber Öffnungswinkel um die Frontrichtung des
  Bauwerks). `UMilEngineeringSubsystem::DamageFactor` bekommt dafür den Ort des Schützen: Feuer von außerhalb des
  Sektors trifft **ungedeckt**. Werte: Schützenloch und Graben 110°, Sandsackstellung 100°, MG-Stellung 90°,
  Fahrzeugstellung 100°, Bunker 150°; Höhle, Unterstand und Gebäude bleiben rundum (0).
- **Neue Bauwerke:** Fahrzeugstellung (`DA_Structure_VehiclePit`, Wanne mit Erdwall), Unterstand am Graben
  (`DA_Structure_Dugout`), Höhle/Stollen (`DA_Structure_Cave`).
- **Platzhalter-Geometrie der Stellungen** (`MilSim::Parts::BuildPosition`): Schützenloch und Graben bekommen
  Grabensohle und Erdwall (vorn hoch, hinten flach), Sandsack- und MG-Stellung zwei Sandsackreihen, der Bunker einen
  Betonkörper mit **Schießscharte** und Erdabdeckung, die Fahrzeugstellung eine Wanne mit offener Rampe nach hinten.

### S-M7 Grabenanlagen

- **Graben als eigener Weg:** neue Navmesh-Fläche `UMilNavArea_Trench` über die neue Hindernisart
  `EMilObstacleNav::Trench`. Der Graben ist damit eine eigene, begehbare Fläche im Navmesh.
  **Wichtig – gelernt beim Bauen:** Zuerst bekam die Fläche Kosten **0,6**, damit die Wegsuche den Graben dem
  offenen Gelände vorzieht. Das hat die A\*-Heuristik unzulässig gemacht (sie unterschätzt die Restkosten nicht mehr
  nur, sondern rechnet mit zu teuren Kanten): Im Test `MilSim.Game.Integration.BattalionMission` kam die Reserve
  danach nur noch **2 m** statt 800 m voran – und zwar auf einer Karte **ganz ohne Graben**. Die Fläche hat deshalb
  jetzt Kosten 1. **Folge:** Der Graben ist begehbar und deckt, die Wegsuche **bevorzugt ihn aber nicht**. Ein echter
  Vorzug bräuchte einen eigenen Abfragefilter für Infanterie (wie `UMilNavFilter_Vehicle` für Straßen, samt
  angepasster Heuristik) – offen.
- **Gedeckte Bewegung:** Wer eine flache Stellung mit Deckungssektor betritt (Graben, Schützenloch, Sandsack), geht
  automatisch **in Kniehaltung**. Damit liegt das Auge unter dem Erdwall – der Wall sperrt die Sicht, statt nur ein
  Schutzwert zu sein.
- **Anlage statt Einzelstück:** Am Graben hängen Unterstand, Höhle/Stollen und Bunker als eigene Bauwerke; sie werden
  nebeneinander gebaut und sind über den Grabenkorridor gedeckt erreichbar. Schutzstaffelung gegen Steilfeuer:
  Höhle < Unterstand < Schützenloch.

### S-M8 Schäden, Umgebung, Lastfall

- **Sichtbare Schadensstufen:** `AMilStructureActor::SetDamageVisual` – ab „beschädigt" fällt jedes fünfte, ab
  „schwer beschädigt" jedes dritte Wand-, Sturz- und Scheibenteil heraus, die Farben werden rußig. Die Auswahl hängt
  am Index, das Gebäude sieht nach jedem Neubauen gleich aus. Das Pioniersystem meldet die Stufe beim Übergang.
- **Umgebung aus denselben Modulen:** Hecke, Zaun, Mauer und Barrikade bestehen jetzt aus mehreren, leicht versetzten
  Abschnitten statt eines Quaders.
- **Lastfall Urban3** (`MilSimPerf.Stress.Urban3_5000`): wie Urban2, zusätzlich mit Bauteilsatz, einer
  verbarrikadierten Öffnung und einem gesprengten Mauerbruch je Gebäude. Gemessen **5,01 ms Mittel / 9,15 ms p99**
  bei 5 040 Soldaten – im Budget (≤ 8 / ≤ 12 ms), und wie erwartet etwas über Urban2 (4,56 / 8,60), weil Bauteile
  und Öffnungsprüfung Zeit kosten.
  **Korrektur (2026-10-25):** Die erste Messung (3,82 / 7,78) war wertlos – die Abfrage, die den Lastfall seine
  Gebäude setzen lässt, kannte `Urban3` nicht, der Lauf hatte also **gar keine Gebäude**. Der Fehler fiel beim
  Weiterarbeiten an Kapitel B auf; die Zahlen oben stammen aus dem korrigierten Lauf.

### Bekannte Grenzen am Ende von Kapitel S

- Die Bauteile haben **keine eigene Kollision**; Sicht und Schuss rechnen gegen den Gebäudequader und die
  Öffnungsdaten. Ein Schuss durch ein Fenster in ein Nachbarzimmer trifft also nicht die Innenwand.
- Innenwände sind Platzhalter aus dem Grundriss, ohne Türöffnungen in der Geometrie (die Laufwege aus H2-M4 gehen
  weiterhin durch).
- Die Schnittansicht blendet Geschosse aus, hebt die Besatzung aber nicht hervor; eine Gebäudeanzeige für die
  Führung (wer ist drin, in welchem Geschoss) fehlt.
- Verbarrikadieren ist eine Funktion des Pioniersystems **ohne Befehl in der Oberfläche**; im Spiel wird sie bisher
  nur vom Lastfall und von Tests gerufen.
- Keller sind ein Platz mit Schutzwirkung, kein eigener Raum im Grundriss; Verwundete werden dort nicht gesammelt.
- Die Wegsuche **bevorzugt den Graben nicht** (siehe S-M7): Wegkosten unter 1 destabilisieren die A*-Heuristik, ein eigener Infanteriefilter steht aus.
- Die Geometrie bleibt Platzhalter (skalierte Würfel, wenige Farben) – reale Modelle und Texturen gehören zu Phase 8.
