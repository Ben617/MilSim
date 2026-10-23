# CONCEPT_STRUCTURES3.md – Kapitel S: Strukturen nutzbar und ansehnlich

Stand: 2026-10-23. **Konzept, Entscheidungen §9 offen.** Auftrag des Benutzers (2026-10-23): „Füge ein Kapitel am Ende ein, in dem Strukturen nutzbar gemacht werden sollen (Häuser begehbar, Stellungen usw. nutzbar und grafisch aufbereiteter)." Reihenfolge: **nach Kapitel W** (letztes Kapitel der jetzigen Planung).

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
| Unterstand / Bunker | Plätze innen, Schutz gegen Steilfeuer, Schießscharte mit engem Schussfeld | Betonkörper mit Scharte und Erdabdeckung |
| Stellung für Fahrzeuge | Fahrzeug steht tiefer, nur Turm frei (Trefferzone Rumpf geschützt) | Wanne mit Rampe |
| Sandsackmauer / Barrikade | Deckung ohne Platz, Sicht darüber | Sandsackmodule |

Gemeinsame Regeln:

- **Richtung zählt:** Jedes Stellungsbauwerk hat eine Frontrichtung; Deckung gilt im Sektor nach vorn (heute richtungslos), von hinten offen.
- **Ein- und Aussteigen** mit Dauer (wie Auf-/Absitzen), währenddessen ungeschützt.
- **Verbindung:** Gräben lassen sich aneinanderreihen; Soldaten bewegen sich darin gedeckt (Sichtsperre durch den Erdwall, nicht nur ein Schutzwert).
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
| S-M7 Gräben begehbar | Grabenkorridor als Weg, gedeckte Bewegung, Sichtsperre durch den Erdwall, Grabenmodule | Test: Soldat läuft im Graben ungesehen; außerhalb gesehen |
| S-M8 Schäden, Umgebung, Abschluss | sichtbare Schadensstufen und Trümmer, Zäune/Mauern/Bewuchs, Lastfall **Urban3**, Doku | Tag `structures3` |

## 9. Offene Entscheidungen

1. **Grafiktiefe:** eigener Platzhalter-Bauteilsatz (Vorschlag: einfache Meshes aus dem Editor-Skript, klar Platzhalter) – oder sollen fertige Modelle (Marketplace/Quixel/Eigenbau in Blender) eingebunden werden? Letzteres kann ich nicht erzeugen, nur einbinden.
2. **Umfang der Innenräume:** alle Gebäudetypen begehbar und mit Öffnungen – oder zunächst nur Wohnhaus, Plattenbau, Scheune, Schule (die vier aus dem Ortskampf)?
3. **Keller:** aufnehmen (Schutz gegen Steilfeuer) oder weglassen?
4. **Dachkampf:** Plätze auf dem Dach (Beobachter, tragbare Flugabwehr) – ja?
5. **Türen:** als Zustand (offen/zu, Zeitkosten) – reicht das, oder soll man sie aufbrechen/sprengen können (eigene Handlung)?
6. **Gräben:** als eigenes Bauwerk mit Korridor (Vorschlag) oder als Kette von Schützenlöchern?
7. **Reihenfolge:** erst Grafik (S-M1) und dann Spielwirkung (S-M2 ff.) wie vorgeschlagen – oder umgekehrt (Wirkung zuerst, Aussehen am Ende)?
8. **Umfang gegenüber Phase 8:** Dieses Kapitel bleibt bei Platzhaltern mit klarer Struktur; die „realen Modelle" aus `docs/CONCEPT_FORCES.md` (Phase 8) kommen später darüber. Einverstanden?
