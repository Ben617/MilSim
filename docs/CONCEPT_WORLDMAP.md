# CONCEPT_WORLDMAP.md – Strategische Weltkarte

Stand: 2026-10-30, Branch `weltkarte`.

## 1. Abgrenzung

Die Weltkarte ist ein eigener strategischer Spielbereich und greift in WK-M1 bis WK-M3 nicht auf Kampf-,
Schadens- oder Gefechtssubsysteme zu. Das Runtime-Modul `MilSimWorldMap` darf deshalb nicht von `MilSimGame`
abhängen. `MilSimGame` bindet die Weltkarte lediglich in das vorhandene Startmenü ein.

Es gibt keine spielmechanischen Hexfelder oder Provinzkacheln. Regionen sind reale oder fiktive administrative
Gebiete wie Staaten, Bundesländer und Provinzen. Ihre Grenzen bleiben von der tatsächlichen militärischen
Kontrolle getrennt. Dynamische Kontrollgrenzen und Frontlinien dürfen administrative Regionen später beliebig
durchschneiden.

## 2. Daten- und Darstellungsgrundsätze

- Der dauerhafte Zustand speichert geografische Koordinaten in Längen- und Breitengraden.
- Die Kartenprojektion gehört nur zur Darstellung und darf später ersetzt werden.
- Jedes geografische Objekt besitzt eine dauerhafte, datengetriebene Kennung.
- Verwaltungszugehörigkeit, politische Ansprüche und tatsächliche Kontrolle sind getrennte Datenebenen.
- Der erste Testdatensatz ist fiktiv und ausdrücklich keine politische Aussage.
- Quelldaten sollen später textbasiert importiert werden; Binärassets sind kein notwendiges Quellformat.

## 3. Meilensteine

### WK-M1 – Weltkartenmodus

- Runtime-Modul `MilSimWorldMap` ohne Gefechtsabhängigkeit.
- Einstieg über den vorhandenen Punkt „Weltkarte“ im Startmenü.
- Rückkehr in das Startmenü.
- Eigene Oberfläche und eigene Tests.

### WK-M2 – Koordinaten und Geodaten

- `FMilGeoCoordinate` für Längen- und Breitengrad.
- `FMilWorldMapRegion` für administrative Flächen, nicht für Spielkacheln.
- `FMilWorldMapDocument` mit Prüfung stabiler IDs und gültiger Grenzen.
- Equirektanguläre Projektion für den ersten vertikalen Schnitt.
- Punkt-in-Region-Abfrage für Auswahl und spätere Datenzuordnung.

### WK-M3 – Darstellung und Bedienung

- Vektorgrenzen in Slate.
- Verschieben mit mittlerer oder rechter Maustaste.
- Zoomen mit Mausrad oder Schaltflächen.
- Auswahl einer Region mit Linksklick und Detailanzeige.
- Ein- und ausblendbare Verwaltungsgrenzen und Gradnetz.
- Zurücksetzen auf den Ausgangsausschnitt.

### WK-M4 – Staaten und Verwaltungshierarchie

Umgesetzt: getrennte Staatsobjekte, beliebig tiefe und geprüfte Verwaltungshierarchie, Namen und
Kartenbeschriftung sowie Import eines größeren textbasierten JSON-Testdatensatzes. Die Laufzeit lädt
`Content/MilSim/WorldMap/WK_TestRegion.json`; ein kleiner C++-Datensatz bleibt nur als ehrlicher Rückfall bei
fehlender oder ungültiger Datei. Das Verzeichnis wird für gepackte Fassungen als Non-UFS-Inhalt mitgeführt.

### WK-M5 – Infrastruktur und strategische Routen

Umgesetzt: Städte, Straßenknoten, Bahn, Brücken, Häfen, Flugplätze und Depots; sichtbare Knoten und Verbindungen
sowie ein strategischer, zunächst ungerichteter Verkehrsgraph. Verbindungen tragen Modus, Länge, Kapazität und
Sperrzustand. Die Routenfindung verwendet die Länge und lässt gesperrte oder unpassende Verkehrsarten aus. Eine
Schaltfläche hebt die geprüfte Straßenroute vom Hafen West zum Flugplatz Ost hervor.

### WK-M6 – Kontrolle und dynamische Frontlinien

Umgesetzt: dynamische Frontlinien sind eigene persistente Linienobjekte zwischen zwei Staaten. Sie enthalten
freie geografische Stützpunkte, Breite des umkämpften Streifens und Revision. Kontrolllinien dürfen Staaten und
Verwaltungsregionen durchschneiden; eine Punktabfrage liefert Seite A, Seite B oder umkämpft. Das Verschieben
eines Frontpunktes ändert keine administrative Grenze und benötigt keine sichtbare oder spielmechanische
Hexkarte. Anerkannte Grenze und tatsächliche Kontrolle bleiben getrennte Ebenen.

### WK-M7 – Verbände, Weltzeit und strategische Bewegung

Umgesetzt: persistente strategische Verbände mit stabilen IDs, Staat, Standort, Geschwindigkeit und Marschzustand;
deterministische Bewegung entlang des Verkehrsgraphen; fortschaltbare, pausierbare Weltzeit und Ereignisprotokoll.
Ein Frontkontakt hält einen Verband an und erzeugt nur ein strategisches Ereignis. Eine Gefechtsberechnung oder
ein Battle-Package wird ausdrücklich nicht gestartet.

### WK-M8 – Speichern, Laden und Entwicklungswerkzeuge

Umgesetzt: versioniertes JSON für den veränderlichen Sessionzustand, geprüftes Laden über einen temporären
Kandidaten sowie Bedienknöpfe für Speichern, Laden und Validieren. Der statische Kartendatensatz wird nicht in
jeden Spielstand dupliziert. Zeitwerte werden als `FDateTime` verlustfrei textuell serialisiert.

### WK-M9 – Regionaler Vertical Slice

Umgesetzt: ein zusammenhängender Bedienstand aus Karte, Verwaltung, Infrastruktur, Fronten, 50 Verbänden,
mehreren Marschaufträgen, Weltzeit, Ereignissen und Persistenz. Ein End-to-End-Test deckt Laden der Karte,
Bewegung, Frontkontakt und Session-Roundtrip ab. Ein Lasttest simuliert 500 Verbände in 100 Zeitschritten mit
einem Budget von durchschnittlich 2 ms je strategischem Tick. Gefechtsberechnung bleibt ein eigenes Kapitel.

## 4. Ergebnis WK-M1 bis WK-M3

Umgesetzt am 2026-10-30:

- neues Runtime-Modul `MilSimWorldMap`;
- Weltkarten-Gerüst im Startmenü durch eine bedienbare Karte ersetzt;
- sechs fiktive, unregelmäßige Verwaltungsregionen in drei Staaten als C++-Testdaten;
- Geokoordinaten, Dokumentvalidierung, Projektion und Punkt-in-Region-Auswahl;
- Zoomen, Verschieben, Zentrieren, Layer-Schalter und Auswahlpanel;
- drei Automationstests unter `MilSim.WorldMap.Core.*`;
- vorhandener Integrationstest `MilSim.Game.Integration.MenuFlow` öffnet weiterhin die Menükarte erfolgreich.

Gesamtlauf `MilSim.`: 283 Tests ausgeführt, 282 im ersten Lauf erfolgreich. Der bestehende Test
`MilSim.Game.Integration.SaveLoadSlots` scheiterte, weil bereits ein Autostand vorhanden war: Der Test zählt
vorhandene Stände, überschreibt den festen Autostand und löscht ihn beim Aufräumen. In einem anschließend
isolierten Unreal-Benutzerverzeichnis war derselbe Test erfolgreich. Das Verhalten gehört zum vorhandenen
Savegame-Test und wurde auf diesem Branch nicht geändert.

Für WK-M1 bis WK-M3 war die Testregion direkt im Modul definiert; der ursprüngliche Stand bleibt als Rückfall
erhalten. Der textbasierte Import und die echte Verwaltungshierarchie folgen im Ergebnisabschnitt zu WK-M4.
Es wurden in WK-M1 bis WK-M3 keine `.uasset`- oder `.umap`-Dateien verändert.

## 5. Ergebnis WK-M4 und WK-M5

Umgesetzt am 2026-10-30:

- JSON-Import mit Validierung von Staaten, Regionen, Hierarchie, Koordinaten, Infrastruktur und Verbindungen;
- drei fiktive Staaten, acht Regionen auf zwei Verwaltungsebenen;
- Kartenbeschriftung abhängig von Verwaltungsebene und Zoom;
- neun Infrastrukturpunkte und elf Straßen-/Bahnverbindungen;
- Infrastruktur-Layer mit Auswahl und Detailanzeige;
- gesperrte Verbindung als eigener Zustand;
- deterministische Routenfindung je Verkehrsmittel und sichtbare Beispielroute;
- zwei neue Tests für Textimport/Hierarchie und Verkehrsroute, insgesamt fünf Weltkarten-Kerntests;
- keine Änderung an `.uasset` oder `.umap`.

Abnahme: UE-5.7.4-Build erfolgreich; fünf Weltkarten-Kerntests und der Menü-Integrationstest erfolgreich;
vollständige reguläre Suite im isolierten Benutzerverzeichnis **285/285 grün**.

Bewusste Grenzen: noch keine echten Geodaten, Linien nur zwischen Knoten statt detaillierter Straßenverläufe,
keine gerichteten Verbindungen, keine Fahrzeiten oder Fahrzeugbeschränkungen und keine dynamische Kontrolle.
Letztere beginnt mit WK-M6 und bleibt unabhängig von Verwaltungsregionen.

## 6. Ergebnis WK-M6

- `FMilFrontLine` mit dauerhafter ID, beteiligten Staaten, freiem Verlauf, umkämpfter Breite und Revision;
- Validierung gegen unbekannte Staaten und ungültige Geometrie;
- Kontrollabfrage ohne Regionsbesitz oder Hexfelder;
- Frontdarstellung als kräftige Linie mit umkämpftem Band;
- Layer-Schalter und Werkzeug zum sichtbaren Verschieben eines Frontpunktes;
- Frontverlauf im JSON-Datensatz;
- Automationstest `MilSim.WorldMap.Core.DynamicFront`; sechs Weltkarten-Kerntests grün.

## 7. Ergebnis WK-M7

- `FMilWorldMapSession` trennt den veränderlichen Kampagnenzustand vom statischen Kartendokument;
- zwölf fiktive Bataillone mit stabilen IDs und staatlicher Zuordnung im ersten Bedienstand;
- Straßenmarsch mit kontinuierlicher Position zwischen Infrastrukturknoten;
- Weltzeit, Pause und Ereignisprotokoll;
- sichtbare und auswählbare Verbandssymbole samt Statusanzeige;
- Beispielaufträge, Zeitschritt `+6 h` und Halt bei Frontkontakt ohne Combat-Abhängigkeit;
- Automationstests für deterministische Bewegung und strategischen Frontkontakt;
- UE-5.7.4-Build und acht Weltkarten-Kerntests erfolgreich;
- keine Änderung an `.uasset` oder `.umap`.

## 8. Ergebnis WK-M8

- versioniertes Session-JSON mit Weltzeit, dynamischen Fronten, Verbänden, Aufträgen und Ereignissen;
- Validierung gegen den statischen Kartendatensatz vor Übernahme eines geladenen Zustands;
- Schnellspielstand unter `Saved/WorldMap/WorldMap_QuickSave.json`;
- Kartenwerkzeuge `Speichern`, `Laden` und `Pruefen`;
- In-Memory- und Datei-Roundtrip einschließlich exakter Weltzeit und laufendem Marschauftrag getestet;
- unbekannte Formatversionen werden abgelehnt;
- UE-5.7.4-Build und neun Weltkarten-Kerntests erfolgreich;
- keine Änderung an `.uasset` oder `.umap`.

## 9. Ergebnis WK-M9

- regionaler Bedienstand mit 50 strategischen Bataillonen und acht anfänglichen Marschaufträgen;
- gemeinsame Darstellung von Verwaltung, Verkehrsnetz, Front, Verbänden und jüngstem Ereignis;
- durchgängiger Ablauf von Weltzeit und Bewegung über Frontkontakt bis Speichern/Laden;
- End-to-End-Automationstest für 50 Verbände;
- Lasttest mit 500 Verbänden und 100 strategischen 0,1-Stunden-Schritten: durchschnittlich `0,019 ms/Tick`
  bei einem Budget von `< 2 ms/Tick`;
- elf Weltkarten-Kerntests sowie die vollständige reguläre Suite im isolierten Benutzerverzeichnis `291/291` erfolgreich;
- keine Änderung an `.uasset` oder `.umap`.

Bewusste Grenzen nach WK-M9: fiktiver regionaler Datensatz, abstrakte Bataillonssymbole, keine Geländekosten,
Versorgung oder diplomatische Ansprüche, keine Auftragsplanung per Karten-Rechtsklick und keine Gefechtsauflösung.
Die Architektur hält diese Erweiterungen von Verwaltungsregionen und Combat weiterhin getrennt.

Fortsetzung: `docs/CONCEPT_WORLDMAP2.md` beschreibt WK2-M1 bis WK2-M7 für Version 0.5.1 – reale Regionen,
getrennte Grenz-/Anspruchs-/Kontrolllayer, strategische Infrastruktur, Importpipeline und skalierbare Darstellung.
