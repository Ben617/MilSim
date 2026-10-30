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

Als Nächstes: getrennte Staatsobjekte, beliebig tiefe Verwaltungshierarchie, Namen und Kartenbeschriftung sowie
Import eines größeren textbasierten Testdatensatzes.

### WK-M5 – Infrastruktur und strategische Routen

Städte, Straßen, Bahn, Brücken, Häfen, Flugplätze und Depots; sichtbare Geometrie und strategischer Verkehrsgraph.

### WK-M6 – Kontrolle und dynamische Frontlinien

Anerkannte Grenze, Anspruch, tatsächliche Kontrolle und umkämpfter Raum als unabhängige Ebenen. Kontrolllinien
dürfen Staaten und Verwaltungsregionen durchschneiden. Eine interne Berechnungshilfe darf keine sichtbare oder
spielmechanische Hexkarte erzeugen.

### WK-M7 bis WK-M9

Strategische Verbände, Zeit und Bewegung; anschließend Speichern/Laden und Entwicklungswerkzeuge; zum Abschluss
ein regionaler vertikaler Schnitt. Gefechtsberechnung und Battle-Package bleiben eigene spätere Kapitel.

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

Die Testregion ist vorläufig direkt im Modul definiert. Der textbasierte Import und die echte
Verwaltungshierarchie gehören zu WK-M4. Es wurden in WK-M1 bis WK-M3 keine `.uasset`- oder `.umap`-Dateien
verändert.
