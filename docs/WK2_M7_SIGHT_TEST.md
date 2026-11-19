# WK2-M7 – Sichttest des regionalen Daten-Vertical-Slice

Stand: 2026-11-02. Der Test verwendet das reale Mitteleuropa-Pilotpaket. Anspruch, Kontrolle und Front gehören
zu einer ausdrücklich fiktiven technischen Übungslage und sind keine politische Aussage.

## Vorbereitung

1. `MilSimEditor` im Development-Build starten und `L_MainMenu` öffnen.
2. Im Startmenü **Weltkarte** wählen.
3. Prüfen, dass die Statuszeile `WK2-M7`, 50 Verbände und 16 Marschaufträge nennt.

## Kartenbild und Detailstufen

1. In der Gesamtansicht müssen zehn Länder, Seegebiete und die wichtigsten Korridore erkennbar sein.
2. Mit `+`, `-`, Mausrad und Verschieben zwischen Welt-, Regional- und Nahstufe wechseln.
3. Prüfen, dass Regionen, Infrastruktur und Verkehrswege mit zunehmender Nähe dazukommen und Beschriftungen
   nicht sichtbar übereinanderliegen.
4. `Grenzen`, `Gradnetz`, `Infrastruktur`, `Strasse`, `Bahn` und `Wasser` jeweils aus- und wieder einschalten.

## Auswahl, Suche und Werkzeuge

1. Eine Region, ein Seegebiet, einen Infrastrukturknoten und einen Verband anklicken; das Detailpanel muss jeweils
   Name, stabile ID und die typabhängigen Angaben zeigen.
2. Nach `Berlin`, einer angezeigten stabilen ID und `source:natural-earth-airports` suchen. Die Karte muss den
   Treffer auswählen und zentrieren.
3. `Importbericht` öffnen: neun Quellen, zwei Warnungen, null Fehler, 249 Knoten und 482 Verbindungen erwarten.
4. `Route pruefen` ausführen und die hervorgehobene Verbindung sowie Länge, Zeit und Engpass prüfen.

## Dynamische, fiktive Übungslage

1. `Ansprueche`, `Kontrolle` und `Fronten` einschalten. Die drei Ebenen müssen gleichzeitig sichtbar sein und
   Verwaltungsgrenzen frei überlagern.
2. `Front verschieben` einmal betätigen. Die Statuszeile muss Revision 2 nennen; Verwaltungsgrenzen dürfen sich
   nicht bewegen.
3. Einen eingeschränkt gefärbten Verkehrskorridor prüfen. Der statische Verkehrsgraph darf dabei nicht verschwinden.
4. Einen der 50 Verbände auswählen; ID, Staat, Status und aktueller Knoten müssen im Detailpanel erscheinen.
5. `+6 h` ausführen und prüfen, dass Verbände weiterziehen, ankommen oder an der Übungsfront angehalten werden.

## Persistenz

1. `Speichern` betätigen, anschließend Zeit und Front verändern.
2. `Laden` betätigen. Zeit, Verbände, Aufträge, Infrastrukturzustand, Frontrevision und Ereignis müssen auf den
   gespeicherten Zustand zurückkehren.
3. `Pruefen` betätigen. Karte und Session müssen als gültig gemeldet werden.

## Abnahmekriterium

Der Sichttest ist bestanden, wenn kein Absturz, kein deutliches Flackern, keine fachliche Kachelstruktur und keine
Änderung administrativer Grenzen durch Anspruch, Kontrolle oder Front auftreten. Abweichungen mit Screenshot,
Zoomstufe, aktiven Layern und dem letzten Bedienvorgang dokumentieren.
