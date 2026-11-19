# CONCEPT_WORLDMAP2.md – WK2: Regionen und strategische Infrastruktur

Stand: 2026-11-02, Branch `weltkarte`. WK2-M1 bis WK2-M7 umgesetzt.

## 1. Ziel der Phase

WK2 entwickelt den technischen Weltkarten-Vertical-Slice zu einer belastbaren strategischen Datenbasis für
Version 0.5.1 weiter. Ein begrenztes reales Pilotgebiet soll mit administrativen Regionen, Küsten und Seegebieten,
wichtiger Verkehrs- und Militärinfrastruktur sowie voneinander getrennten Grenz-, Anspruchs- und Kontrollebenen
spielbar werden.

Am Ende der Phase muss der Spieler in einem realmaßstäblichen regionalen Ausschnitt:

- Länder und Verwaltungseinheiten wie Bundesländer oder Provinzen auswählen können;
- wichtige Städte, Straßenkorridore, Bahnlinien, Brücken, Häfen und Flugplätze erkennen können;
- strategische Verbände über ein multimodales Verkehrsnetz bewegen können;
- gesperrte, beschädigte oder eroberte Infrastruktur mit unmittelbarer Wirkung auf Routen sehen können;
- dynamische Kontroll- und Frontlinien sehen, die Verwaltungsregionen frei durchschneiden;
- den gesamten Zustand speichern und reproduzierbar wieder laden können.

WK2 ist noch kein Politik-, Wirtschafts-, Nachschub- oder Kampagnensystem. Gefechtsauslösung und die Verbindung
zur taktischen Gefechtskarte bleiben ebenfalls außerhalb dieser Phase.

## 2. Verbindliche Grundsätze

### 2.1 Keine spielmechanischen Hexfelder oder Gebietskacheln

Die Welt wird nicht in Hexagone, Quadrate oder künstliche Provinzen aufgeteilt. Spielrelevante Regionen sind
benannte administrative oder geografische Einheiten. Technische Kacheln dürfen ausschließlich für Import,
Streaming, räumliche Indizes und Darstellungs-LOD verwendet werden. Sie sind unsichtbar, besitzen keine politische
oder militärische Bedeutung und dürfen nicht als Besitz- oder Bewegungsfelder in die Simulation gelangen.

### 2.2 Vier getrennte räumliche Ebenen

| Ebene | Bedeutung | Änderung zur Laufzeit |
|---|---|---|
| Verwaltung | Länder, Bundesländer, Provinzen, Kreise; stabile benannte Geometrie | grundsätzlich statisch im Szenario |
| Anerkannte Grenze | vom Szenario verwendete staatliche Grenzlinie | nur durch Szenario-/Vertragsereignis |
| Anspruch | ein oder mehrere staatliche Ansprüche auf dasselbe Gebiet | durch Politiksystem, später |
| Kontrolle | tatsächlich kontrollierte Seite und Frontverlauf | dynamisch durch militärische Lage |

Eine Verwaltungsregion wird durch eine Front nicht zerschnitten oder neu erzeugt. Kontrollabfragen werden anhand
freier geografischer Linien beziehungsweise daraus abgeleiteter Kontrollflächen beantwortet. Dadurch kann eine
Front mitten durch ein Bundesland, einen Kreis oder eine Stadtregion verlaufen.

### 2.3 Ein Zustand, mehrere Ansichten

Stabile IDs verbinden Karte, Session, spätere Staaten-/Verbandsdaten und Gefechtsübergabe. Anzeigenamen,
Quell-IDs oder Arraypositionen sind keine Identität. WK2 erzeugt keinen zweiten Bestand taktischer Einheiten.
Das Bataillon bleibt die kleinste regulär direkt geführte Weltkarteneinheit.

### 2.4 Reproduzierbare Offline-Daten

Das Spiel lädt zur Laufzeit keine Geodaten aus dem Internet. Quelldaten werden mit einem versionierten Importwerkzeug
in ein normalisiertes, geprüftes Weltkartenpaket überführt. Jeder Import dokumentiert Quelle, Datenstand, Lizenz,
Filter, Vereinfachung und Werkzeugversion. So bleiben Builds, Tests und Spielstände reproduzierbar.

### 2.5 Militärisch sinnvolle Abstraktion

Es wird nicht jede zivile Straße oder jedes Gebäude importiert. Erhalten bleiben die Verbindungen und Engstellen,
die strategische Bewegung, Umleitung und Versorgung glaubwürdig beeinflussen. Abstraktion darf Geometrie und
Kapazität vereinfachen, aber keine wichtigen topologischen Zusammenhänge zerstören.

## 3. Pilotgebiet und Datenumfang

Empfohlener erster Datensatz: **Deutschland und seine direkten Nachbarstaaten**, Verwaltungsebene 0 und 1;
eine feinere Ebene nur in einem ausgewählten Grenzkorridor. Das passt zum gewünschten Modell aus Bundesländern
und vergleichbaren Regionen, enthält Küsten, Häfen, mehrere Bahn- und Straßenkorridore und vermeidet den Fehler,
sofort die gesamte Welt vollständig importieren zu wollen.

Der Datensatz ist ein technischer Pilot und keine politische Bewertung. Umstrittene Gebiete werden nicht durch
eine einzige als „wahr“ codierte Regionsgeometrie aufgelöst. Anerkannte Grenze, Quelle und Szenariostand werden
explizit dokumentiert; alternative Ansprüche dürfen parallel existieren.

Zielumfang für die Abschlussabnahme:

- 10 Länder einschließlich Deutschland, sofern die gewählte Ausschnittgrenze alle direkten Nachbarn umfasst;
- Verwaltungsebene 1 für das gesamte Pilotgebiet;
- Verwaltungsebene 2 nur für einen festgelegten Testkorridor;
- wichtige Küsten, Inseln, Flüsse, Kanäle und Seegebiete;
- 100–300 strategische Infrastrukturknoten;
- 300–1.000 abstrahierte Verkehrsverbindungen;
- mindestens ein kontrollierter Grenz-/Frontabschnitt, der mehrere Verwaltungsregionen durchschneidet;
- mindestens 500 gleichzeitig simulierbare strategische Verbände als technischer Lastfall.

Die endgültige Ausschnittgrenze und der fein aufgelöste Testkorridor sind vor WK2-M2 festzulegen.

## 4. Datenmodell

### 4.1 Statische Geodaten

`FMilWorldMapPackage` ersetzt nicht sofort `FMilWorldMapDocument`, sondern erweitert dessen Format schrittweise:

- Paket-ID, Formatversion, Datenstand und räumliche Ausdehnung;
- Quellenmanifest mit Lizenz- und Transformationsnachweis;
- Staaten und Verwaltungseinheiten mit stabilen internen IDs;
- Multi-Polygone einschließlich Inseln und Innenringen;
- Küsten, Flüsse, Kanäle und Seegebiete;
- Orte und strategische Infrastrukturknoten;
- gerichtete, multimodale Verkehrsverbindungen;
- vorberechnete Begrenzungsrahmen, Detailstufen und räumliche Indizes.

Geometrie wird dauerhaft in geografischen Koordinaten gespeichert. Die Projektion bleibt eine Eigenschaft der
Darstellung. Sehr große Linien werden beim Import in technische Segmente zerlegt; die fachliche Objekt-ID bleibt
dabei erhalten.

### 4.2 Identität und Herkunft

Jedes Objekt erhält:

- eine stabile interne ID mit Namensraum, beispielsweise `region:de:by`;
- Objekttyp und Formatversion;
- optionale Quell-IDs als Alias, nicht als Primärschlüssel;
- Datenstand und Herkunftseintrag;
- Qualitäts- beziehungsweise Vereinfachungsstufe;
- lokalisierbare Anzeigenamen und optionale alternative Namen.

Ein Import darf bestehende IDs nicht still neu vergeben. Umbenennungen, Zusammenlegungen und Teilungen benötigen
eine explizite Migrations- oder Aliasregel.

### 4.3 Grenzen, Ansprüche und Kontrolle

Vorgesehene Objekte:

- `FMilAdministrativeRegion`: benannte Verwaltungseinheit und Multi-Polygon;
- `FMilRecognizedBoundary`: im Szenario verwendete Grenzlinie mit Datenstand und Quelle;
- `FMilTerritorialClaim`: beanspruchender Staat, Referenzgebiet beziehungsweise eigene Geometrie, Gültigkeitszeit;
- `FMilControlArea`: kontrollierende Seite, Gültigkeitszeit und optional abgeleitete Fläche;
- `FMilFrontLine`: freie dynamische Linie mit beteiligten Seiten und umkämpfter Breite, aus WK-M6;
- `FMilBoundaryRevision`: nachvollziehbare Änderung statt Überschreiben ohne Historie.

Für den ersten Stand bleibt die Frontlinie die maßgebliche dynamische Repräsentation. Kontrollflächen dürfen aus
ihr für Abfragen oder Darstellung abgeleitet und gecacht werden; die Front wird nicht aus Regionseigentum errechnet.

### 4.4 Infrastruktur

Infrastruktur wird in Standort, Funktion und Verkehrsgraph getrennt:

- Orte, Häfen, Flugplätze, Depots, Bahnhöfe, Grenzübergänge, Brücken, Tunnel, Pässe und Umschlagpunkte als Knoten;
- Straße, Autobahn, Schiene, Wasserweg, Fährverbindung und später Pipeline als gerichtete Kanten;
- Länge, Verkehrsmittel, Kapazitätsklasse, Geschwindigkeitsklasse, Spurweite beziehungsweise Einschränkungen;
- Referenz auf Brücken, Tunnel oder andere Engstellen;
- statische Bedeutung getrennt vom dynamischen Zustand.

Dynamischer Sessionzustand je Anlage oder Verbindung:

- intakt, eingeschränkt, gesperrt, zerstört oder in Reparatur;
- kontrollierende Seite;
- verbleibende Kapazität und geschätzte Wiederherstellungszeit;
- Zeitpunkt und Ursache der letzten Änderung.

WK2 simuliert noch keine einzelnen Nachschubgüter. Kapazität wirkt zunächst auf Routenwahl und Reisezeit und
bereitet Version 0.5.4 vor.

## 5. Import- und Aufbereitungspipeline

Die Pipeline läuft außerhalb des Spiels als wiederholbares Werkzeug beziehungsweise Commandlet:

1. **Quellen erfassen:** Dateien, Datenstand, Lizenz, Prüfsumme und Ausschnitt in ein Manifest eintragen.
2. **Lesen:** GeoJSON als erstes verbindliches Austauschformat; weitere Adapter erst bei konkretem Bedarf.
3. **Normalisieren:** Koordinatensystem, Ringrichtung, Namen, Typen und Quell-IDs vereinheitlichen.
4. **Geometrie reparieren:** ungültige Ringe, Selbstüberschneidungen, Duplikate und offene Grenzen melden oder beheben.
5. **Filtern:** fachlich irrelevante Details entfernen; keine pauschale Vereinfachung über wichtige Engstellen.
6. **Topologie bilden:** Infrastruktur an Kreuzungen, Bahnhöfen, Häfen, Grenzübergängen und Engstellen verbinden.
7. **Detailstufen erzeugen:** mehrere Linien-/Polygonauflösungen für Welt-, Regional- und Nahansicht.
8. **Indizes bauen:** Begrenzungsrahmen und räumliche Suchstruktur erzeugen; technische Zellen bleiben unsichtbar.
9. **Validieren:** IDs, Hierarchie, Geometrie, Graphverbindung, Quellen und Lizenzfelder prüfen.
10. **Exportieren:** normalisiertes textbasiertes Paket plus maschinenlesbarer Importbericht.

Rohquellen werden nicht automatisch in Git aufgenommen. Vor jeder späteren Datenübernahme ist die jeweilige Lizenz
zu prüfen. Das Repository enthält nur Daten, deren Weitergabe zulässig und dokumentiert ist.

## 6. Darstellung und Bedienung

### 6.1 Detailstufen

- **Weltansicht:** Staaten, Küsten, Hauptstädte, Seegebiete und Hauptkorridore.
- **Regionalansicht:** Verwaltungsebene 1, wichtige Städte, Autobahn-/Bahnkorridore, Häfen und Flugplätze.
- **Nahansicht:** freigegebene Ebene 2, Engstellen und lokale strategische Verbindungen.

Linien und Polygone verwenden je Zoomstufe vorberechnete Geometrie. Beschriftungen erhalten Priorität, Mindestzoom
und Kollisionsvermeidung. Objekte außerhalb des sichtbaren Ausschnitts werden nicht gezeichnet oder hit-getestet.

### 6.2 Layer

Einzeln schaltbar:

- Verwaltung und anerkannte Grenzen;
- Ansprüche und umstrittene Grenzen;
- tatsächliche Kontrolle und Fronten;
- Straßen, Bahn, Wasserwege und spätere Pipelines;
- Häfen, Flugplätze, Depots und Engstellen;
- strategische Verbände und Bewegungsaufträge;
- Datenqualität und Quellenhinweise als Entwickler-Layer.

Umstrittene Linien dürfen mehrere parallel sichtbare Darstellungen besitzen. Die UI muss deutlich benennen, ob sie
Verwaltung, Anerkennung, Anspruch oder Kontrolle zeigt.

### 6.3 Auswahl und Befehle

Linksklick wählt das oberste sichtbare Objekt nach klarer Priorität. Das Detailpanel zeigt ID, Typ, Staat/Region,
Quelle, Datenstand und dynamischen Zustand. WK2 ergänzt eine Routeninspektion zwischen zwei Knoten; echte
Spielerbefehle per Rechtsklick bleiben für eine spätere Auftragsphase vorbereitet, damit das Widget nicht direkt
Simulationszustand verändert.

## 7. Leistung und Speicher

Budgets für den Pilotdatensatz auf dem vorhandenen Entwicklungsrechner:

| Vorgang | Ziel |
|---|---:|
| Öffnen des normalisierten Pilotpakets | unter 2 s im Development-Build |
| Pan/Zoom nach geladenem Paket | keine synchronen Arbeiten über 8 ms |
| sichtbare Kartenzeichnung | unter 4 ms CPU im typischen Regionalausschnitt |
| räumliche Auswahlabfrage | unter 1 ms |
| strategische Route im Pilotgraphen | unter 5 ms |
| strategischer Tick mit 500 Verbänden | weiterhin unter 2 ms im Mittel |
| Session-Speichern/Laden | unter 1 s ohne statische Kartendaten zu duplizieren |

Große Geometriearrays dürfen nicht pro Frame kopiert werden. Darstellungscaches werden nach Paketrevision,
Zoomstufe und sichtbarem Ausschnitt invalidiert. Kein Actor und kein Tick pro Kartenobjekt.

## 8. Entwicklungs- und Prüfwerkzeuge

- Importbericht mit Warnungen, Fehlern, Objektzahlen und Quellenübersicht;
- Kartenpaket-Validator als Automationstest und Commandlet;
- Layer für ungültige Geometrie, isolierte Netzknoten und fehlende Herkunft;
- Suche nach stabiler ID und Quell-ID;
- Vergleich zweier Paketrevisionen: hinzugefügt, entfernt, Geometrie geändert, ID migriert;
- Routenprüfer mit Kostenaufschlüsselung und Ursache für Sperren;
- reproduzierbarer Screenshot-/Kennzahlen-Test je Detailstufe;
- Session-Migrationstest gegen ältere WK-M8/WK-M9-Spielstände.

## 9. Meilensteine

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| **WK2-M1 Datenvertrag und Herkunft – umgesetzt** | versioniertes Paket, Multi-Polygon-Geometrie, stabile IDs, Quellenmanifest, Paket-/Session-Migration | synthetische Pakete importieren, Fehler vollständig melden, alte WK-Session laden |
| **WK2-M2 Pilotregionen und Küsten – umgesetzt** | normalisierte Länder, Verwaltungsebenen, Küsten/Seegebiete, Hierarchie, geografische Auswahl | Pilotgebiet lädt reproduzierbar; Regionen/Inseln/Innenringe korrekt; keine Spielkacheln |
| **WK2-M3 Grenzen, Ansprüche und Kontrolle – umgesetzt** | getrennte Layer, Revisionsmodell, umstrittene Linien, Fronten durch Regionen | dieselbe Region kann mehrere Ansprüche und wechselnde Kontrolle zeigen, ohne Geometrie zu teilen |
| **WK2-M4 Strategische Infrastruktur – umgesetzt** | Orte, Häfen, Flugplätze, Depots, Brücken/Tunnel/Pässe; Import und Detailpanel | Knoten besitzen Herkunft, Typ, stabile ID und Regionsbezug; Entwicklerprüfung grün |
| **WK2-M5 Multimodales Verkehrsnetz – umgesetzt** | gerichtete Straße/Bahn/Wasser-Kanten, Kapazität, Spurweite, Engstellen, dynamischer Zustand | Route reagiert deterministisch auf Sperre, Schaden, Moduswechsel und Umleitung |
| **WK2-M6 Skalierbare Karte und Werkzeuge – umgesetzt** | räumlicher Index, Darstellungs-LOD, Labelpriorität, Layer, Suche, Paketvergleich und Importbericht | Bedienbudgets im Pilotgebiet; keine fachliche Abhängigkeit von technischen Kacheln |
| **WK2-M7 Regionaler Daten-Vertical-Slice – umgesetzt** | alle Ebenen gemeinsam, 50 Bedienverbände, 500er Lastfall, Persistenz und Dokumentation | Build; WK2-End-to-End-Test; vollständige `MilSim.`-Suite; dokumentierte Sichttest-Checkliste |

Jeder Meilenstein erhält einen eigenen lokalen Commit. Binäre Unreal-Assets werden nur verwendet, wenn eine
textbasierte oder skriptgenerierte Lösung sachlich ungeeignet ist; jede Binäränderung wird weiterhin in
`docs/BINARY_CHANGES.md` protokolliert.

## 10. Nicht Bestandteil von WK2

- vollständige globale Abdeckung und jede zivile Nebenstraße;
- Politik, Bündnisse, Kriegserklärungen und Friedensverträge (Version 0.5.3);
- Warenströme, Verbrauch und strategische Nachschubplanung (Version 0.5.4);
- belastbare reale Truppenstärken und Ausrüstung aller Staaten (Version 0.5.2/0.5.5);
- automatische oder taktisch spielbare Gefechtsauflösung (Version 0.5.6);
- historische Kampagnen (Version 0.6.x);
- Online-Abfragen externer Kartendienste zur Laufzeit;
- ein eingebauter vollwertiger GIS-Editor.

## 11. Risiken und Gegenmaßnahmen

| Risiko | Gegenmaßnahme |
|---|---|
| Quellen oder Lizenzen sind unklar | kein Import in versionierte Spieldaten ohne Manifest und Lizenzprüfung |
| Geometrie ist zu detailliert | Import-LOD und fachlich kontrollierte Vereinfachung statt Laufzeitreduktion |
| Quell-IDs ändern sich | interne IDs, Alias- und Migrationsregeln |
| Grenzen werden politisch missverständlich | Datenstand, Quelle und Ebenentyp sichtbar; Ansprüche parallel statt Überschreiben |
| Straßenimport erzeugt riesigen Graphen | strategische Korridore und Engstellen extrahieren; lokale Details später |
| technische Kacheln werden zur Spielmechanik | API und Tests trennen Index-/Renderingsegmente strikt von Regionen und Kontrolle |
| statische Daten blähen Spielstände auf | Paket-ID und Revision speichern, nur dynamischen Zustand serialisieren |
| reale Daten führen zu falscher Präzision | Qualitätsstufe und bewusste Abstraktion dokumentieren |

## 12. Entscheidungen vor der Umsetzung

Für den Start von WK2-M1 sind noch folgende Benutzerentscheidungen sinnvoll:

1. **Pilotgebiet:** Deutschland mit allen direkten Nachbarstaaten wie empfohlen, oder ein kleinerer Grenzkorridor?
2. **Zeitstand:** weiterhin 2022 als Datenstand der Vision oder ein neutraler/aktuellerer Referenzstand?
3. **Detailebene:** Verwaltungsebene 2 nur in einem Testkorridor oder überall, soweit Daten vorhanden sind?
4. **Reale Namen:** reale Staaten/Orte von Beginn an oder zunächst anonymisierter Import zur technischen Abnahme?
5. **Umstrittene Gebiete:** mehrere benannte Quellen/Ansichten umschaltbar oder ein Szenariostand plus Anspruchslayer?

Ohne abweichende Entscheidung gilt für die technische Planung: Deutschland und direkte Nachbarstaaten,
Referenzstand 2022, Ebene 2 nur im Testkorridor, reale Ortsnamen und ein dokumentierter Szenariostand mit getrennten
Anspruchs- und Kontrolllayern.

## 13. Umsetzungsstand

### WK2-M1 – Datenvertrag und Herkunft

Umgesetzt am 2026-10-30:

- Weltkarten-Paketformat 2 mit Paket-ID, Revision und Referenzdatum;
- Quellenmanifest mit Titel, Lizenz, URL, Datenstand und Prüfsumme;
- Multi-Polygone mit Inseln und Innenringen, ohne spielmechanische Kacheln;
- stabile ID-Aliase für umbenannte Objekte;
- automatische Migration des WK-M1-bis-M9-Einzelringformats;
- Sessionformat 2 mit Bindung an Paket-ID und Revision sowie Migration alter Sessionversion 1;
- Slate-Darstellung und Punktabfrage für Multi-Polygone und Innenringe;
- Build erfolgreich, 13/13 Weltkarten-Kerntests grün;
- keine `.uasset`- oder `.umap`-Datei verändert.

### WK2-M2 – Pilotregionen und Küsten

Umgesetzt am 2026-10-30:

- reproduzierbarer Python-Importer für festgelegte Natural-Earth-GeoJSON-Dateien;
- Public-Domain-Quelle auf Commit `ca96624a` vom 2022-06-02 und SHA-256-Prüfsummen festgelegt;
- Deutschland und neun direkte Nachbarstaaten als getrennte Staats- und Länderobjekte;
- 208 importierte Verwaltungseinheiten der Ebene 1 sowie zehn Länderflächen der Ebene 0;
- neun benannte Seegebiete einschließlich Nordsee und Ostsee;
- 353 Multi-Polygon-Teile mit Inseln und Innenringen, auf `0,015°` kartografisch vereinfacht;
- geografische Auswahl für Regionen und Seegebiete sowie Quellenanzeige im Detailpanel;
- Kartenoberfläche lädt standardmäßig das Mitteleuropa-Pilotpaket, alte Testregion bleibt Rückfall/Testfixture;
- Build erfolgreich, 14/14 Weltkartentests grün;
- keine `.uasset`- oder `.umap`-Datei verändert.

### WK2-M3 – Grenzen, Ansprüche und Kontrolle

Umgesetzt am 2026-10-30:

- 434 Landgrenzsegmente aus der festgelegten Natural-Earth-Quelle als eigener Referenzlayer;
- Grenzstatus `Recognized`, `Disputed`, `Ceasefire` und `Scenario` im Datenvertrag;
- territoriale Ansprüche als überlagerbare Multi-Polygone mit Anspruchsteller, Bezugsregion und Revision;
- tatsächliche Kontrollflächen als eigener dynamischer Sessionzustand;
- freie Frontlinien bleiben zusätzlich und dürfen alle Verwaltungsregionen durchschneiden;
- Grenz-/Kontrollrevisionen mit Zeitpunkt und Begründung werden gespeichert;
- zwei parallele, ausdrücklich fiktive Ansprüche und geteilte Kontrolle im technischen Testdatensatz;
- Layer-Schalter für Ansprüche und Kontrolle; anerkannte Grenzen getrennt von Verwaltungsgrenzen gezeichnet;
- Automationstest verschiebt einen Kontrollpunkt, prüft Revision/Roundtrip und unveränderte Verwaltungsgeometrie;
- Build erfolgreich, 15/15 Weltkartentests sowie die vollständige Suite mit 295/295 Tests grün;
- keine `.uasset`- oder `.umap`-Datei verändert.

### WK2-M4 – Strategische Infrastruktur

Umgesetzt am 2026-10-30:

- Datenvertrag für Orte, Straßen-/Bahnknoten, Häfen, Flugplätze, Depots, Brücken, Tunnel, Pässe,
  Grenzübergänge, Bahnhöfe und Umschlagpunkte;
- jeder Knoten trägt stabile ID, Typ, Verwaltungsregion, Quell-ID, Datenstand, Bedeutung und Qualitätsstufe;
- Natural-Earth-Import um gepinnte Orts-, Flughafen- und Hafenlayer mit SHA-256-Nachweis erweitert;
- 249 reale Knoten im Pilotgebiet: 142 Orte, 38 Flugplätze und 69 Häfen;
- regionale Zuordnung wird beim Import aus der Geometrie ermittelt und anschließend vom Paketvalidator geprüft;
- Detailpanel zeigt Typ, Region, Bedeutung, benannte Quelle, Quell-ID und Datenstand;
- alte WK-Testdaten erhalten die neuen Herkunftsfelder ausschließlich über den dokumentierten Migrationspfad;
- Build erfolgreich, 16/16 Weltkartentests grün;
- keine `.uasset`- oder `.umap`-Datei verändert.

### WK2-M5 – Multimodales Verkehrsnetz

Umgesetzt am 2026-10-30:

- gerichtete oder bidirektionale Straßen-, Bahn- und Wasserwegkanten mit stabilen IDs und Herkunft;
- Länge, Geschwindigkeit, absolute Kapazität, Kapazitätsklasse, Spurweite und optionale Engstellenreferenz;
- 482 abstrahierte Pilotkanten: 199 Straße, 194 Bahn und 89 Wasserwege;
- Straßen- und Bahnlinien werden aus den gepinnten Natural-Earth-Layern an strategische Orte angebunden;
- Wasserwege sind ausdrücklich abstrahierte, reproduzierbar aus benachbarten Häfen abgeleitete Verbindungen,
  keine behaupteten realen Schifffahrtslinien;
- dynamischer Sessionzustand für Anlagen und Kanten: intakt, eingeschränkt, gesperrt, zerstört oder in Reparatur,
  einschließlich Kontrolle, Restkapazität, Wiederherstellungszeit, Zeitpunkt und Ursache;
- deterministische Routenwahl nach Reisezeit mit Kapazitäts-, Spurweiten- und Modusfilter;
- Test belegt Umleitung bei Schaden/Sperre, gerichtete Befahrbarkeit, Wasser-Bahn-Moduswechsel,
  Spurweitensperre und Session-Roundtrip;
- Kartenansicht färbt eingeschränkte und gesperrte Verbindungen und der Routenprüfer nutzt Sessionzustände;
- Sessionformat 3 migriert alte WK-Sessions und dupliziert weiterhin keine statischen Kartendaten;
- Build erfolgreich, 18/18 Weltkartentests und die vollständige Suite mit 298/298 Tests grün;
- keine `.uasset`- oder `.umap`-Datei verändert.

### WK2-M6 – Skalierbare Karte und Werkzeuge

Umgesetzt am 2026-11-02:

- nicht serialisierter räumlicher Laufzeitindex für Regionen, Seegebiete, Infrastruktur, Verkehrsverbindungen,
  Grenzen, Ansprüche, Kontrolle und Fronten;
- technische Indexzellen bleiben unsichtbar und ohne fachliche Bedeutung; zwei unterschiedliche Zellgrößen
  liefern im Test dieselben Objekt- und Regionsabfragen;
- reproduzierbare Darstellungs-LOD für Welt-, Regional- und Nahstufe: `10/218/218` Regionen,
  `33/60/249` Infrastrukturknoten und `183/443/482` Verkehrsverbindungen;
- priorisierte Beschriftungen für Seegebiete, Regionen und Infrastruktur mit Bildschirm-Kollisionsprüfung;
- getrennte Schalter für Straßen-, Bahn- und Wasserwege sowie sichtbarkeitsabhängige Indexabfragen;
- geografische Auswahl verwendet den Index; Suche findet Namen, stabile IDs und Quell-IDs und zentriert die Karte;
- deterministischer Paketvergleich für hinzugefügte, entfernte, geometrisch beziehungsweise in Metadaten
  geänderte und über ID-Aliase migrierte Objekte;
- maschinenlesbarer Importbericht mit neun Quellenprüfsummen, Objektzahlen, zwei Abstraktionswarnungen und
  expliziter Fehlerliste; die Oberfläche kann Bericht und Paket gegeneinander prüfen;
- reproduzierbare Kennzahlen je Detailstufe einschließlich Fingerprint; im Pilotpaket gemessen:
  Laden `60,35 ms`, Indexabfrage `0,0156 ms`, Sichtbarkeits-/LOD-Planung `2,7132 ms`, Route `0,6711 ms`;
- Build erfolgreich, 22/22 Weltkartentests und die vollständige Suite mit 302/302 Tests grün;
- keine `.uasset`- oder `.umap`-Datei verändert.

### WK2-M7 – Regionaler Daten-Vertical-Slice

Umgesetzt am 2026-11-02:

- der bedienbare Standardzustand verwendet das reale Mitteleuropa-Pilotpaket mit 50 strategischen Verbänden;
- Verbände beginnen deterministisch an tatsächlich verbundenen Infrastrukturknoten statt an Testdatensatz-IDs;
- 16 aktive Startaufträge verwenden die im jeweiligen Korridor vorhandenen Straßen-, Bahn- oder Wasserwege;
- administrative Regionen, Seegebiete, anerkannte Grenzen, Infrastruktur, Verkehrsnetz und dynamischer
  Sessionzustand werden gemeinsam dargestellt und geprüft;
- ein ausdrücklich fiktiver und als solcher markierter Übungs-Overlay demonstriert Anspruch, Kontrolle und eine
  freie Frontlinie, ohne das reale Paket oder seine Verwaltungsgeometrie zu verändern;
- ein Verkehrskorridor beginnt eingeschränkt; die Änderung liegt nur im dynamischen Infrastrukturzustand;
- das Frontwerkzeug schreibt revisioniert in die Session und nicht mehr in das statische Paket;
- End-to-End-Test mit 50 Verbänden, 16 Aufträgen, Frontrevision und vollständigem JSON-Roundtrip;
- Session-Roundtrip `26,04 ms`, ohne statische Regionen, Knoten, Verkehrswege oder anerkannte Grenzen zu duplizieren;
- Lasttest auf dem realen 482-Kanten-Netz: 500 Verbände mit 500 Aufträgen, durchschnittlich `0,524 ms` je Tick
  bei `< 2 ms` Budget;
- Sichttest-Checkliste in `docs/WK2_M7_SIGHT_TEST.md` dokumentiert;
- Build erfolgreich, 24/24 Weltkartentests und die vollständige Suite mit 304/304 Tests grün;
- keine `.uasset`- oder `.umap`-Datei verändert.
