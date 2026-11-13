# CONCEPT_WORLDMAP6.md – WK6: Militärische Einheitenwerte

Stand: 2026-11-13. Status: **WK6-M1 bis WK6-M8 umgesetzt; Kapitel abgeschlossen**. Grundlage sind die
abgeschlossenen Weltkartenphasen WK-M1 bis WK5-M8, insbesondere die Streitkräftehierarchie aus WK3 und die
ortsgebundene Logistik aus WK5. WK6 entspricht Version 0.5.5 der Langzeitvision.

## 1. Ziel

WK6 ersetzt pauschale oder nur grob fiktive Formationswerte durch ein belastbares, datengetriebenes Modell für
Personal, Ausrüstung, Beweglichkeit, Feuerkraft, Schutz, Reichweite, Aufklärung, Ausbildung, Moral und
Einsatzbereitschaft. Ein Verband besitzt weiterhin genau eine dauerhafte Identität. Statische Sollwerte und
Systemeigenschaften liegen in versionierten Paketen; veränderlicher Istzustand liegt ausschließlich in der
Session.

Das Ergebnis ist kein einzelner universeller „Kampfwert“. Die Weltkarte liefert stattdessen eine erklärbare
Fähigkeitsansicht, aus der spätere Front- und Gefechtssysteme ihre Eingaben ableiten können. Ein geschwächter,
schlecht versorgter oder teilweise instandgesetzter Verband muss dadurch anders bewertet werden als derselbe
Verband in Sollstärke.

## 2. Verbindliche Grundsätze

1. **Ein Zustand über alle Ebenen:** WK6 erweitert die vorhandenen `FMilStrategicFormation`-Zustände; es entsteht
   kein zweiter, vom Weltkartenzustand unabhängiger Einheitenbestand.
2. **Stabile IDs:** Formationen, Systemtypen, Varianten, Personalgruppen und Fähigkeitsprofile besitzen
   namespacierte dauerhafte IDs. Umbenennungen erfolgen über Aliase.
3. **Statisch und dynamisch getrennt:** Sollgliederung, Systemeigenschaften und Ableitungsregeln gehören in ein
   statisches Paket. Personal, vorhandene und einsatzbereite Systeme, Moral und Schäden gehören in die Session.
4. **Keine Sonderwerte im Kerncode:** Staaten-, Einheiten- oder Waffensystemwerte werden nicht in C++
   festgeschrieben.
5. **Unbekannt ist nicht null:** Fehlende Daten werden ausdrücklich als unbekannt gespeichert und angezeigt.
   Null bedeutet einen bekannten Bestand von null.
6. **Quellen statt Scheinpräzision:** Jeder dokumentierte oder abgeleitete Wert besitzt Quelle, Stichtag,
   Qualitätsstatus und gegebenenfalls eine Bandbreite. Fiktive Werte bleiben sichtbar fiktiv.
7. **Erklärbare Ableitung:** Jeder angezeigte Fähigkeits- oder Bereitschaftswert kann auf Eingabewerte und Faktoren
   zurückgeführt werden.
8. **Befehlsgrenze:** Änderungen am dynamischen Zustand erfolgen über autorisierte Anforderungen, nicht direkt aus
   Slate-Widgets.
9. **Determinismus:** Gleiche Pakete, gleicher Sessionzustand und gleicher Zeitpunkt ergeben bitgleich dieselben
   abgeleiteten Werte und dieselbe Sortierung.
10. **WK7 nicht vorwegnehmen:** WK6 erzeugt weder Frontabschnitte noch Gefechtslevel und löst keine Schlacht auf.

## 3. Umfang

### 3.1 Bestandteil von WK6

- ein fünftes statisches Weltkartenpaket für Einheitenwerte;
- Personalgruppen und Soll-/Ist-Personal je Formation;
- Katalog militärischer Systemtypen und Varianten;
- Sollausstattung sowie vorhandene, einsatzbereite, beschädigte und in Instandsetzung befindliche Systeme;
- mehrdimensionale Fähigkeitsprofile für Bewegung, Wirkung, Schutz, Aufklärung und Unterstützung;
- Ausbildung, Erfahrung, Moral, Zusammenhalt und Bereitschaft;
- Kopplung an WK5-Bestände, Ersatz, Produktion und Reparatur;
- revisionierte Zustandsänderungen mit Gründen und Zeitpunkt;
- Detail-, Vergleichs- und Quellenansicht im linken Arbeitsdock;
- Einheitenwerte-Overlays in der rechten senkrechten Overlayleiste;
- ein fiktiver regionaler End-to-End-Slice mit zwölf Akteuren und 50 bedienbaren Formationen;
- Lastfälle für 500 Formationen und eine Hierarchie mit 2.000 Einträgen.

### 3.2 Nicht Bestandteil von WK6

- dynamische Frontabschnitte, Angriffsachsen und Operationsplanung;
- automatische oder taktische Gefechtsauslösung;
- Erzeugung und Laden eines Gefechtslevels;
- vollständige Battle-Package-Materialisierung und Rückübertragung eines Gefechtsberichts;
- belastbare Detaildaten aller realen Staaten oder Verbände;
- geheime, personenbezogene oder nicht öffentlich belegbare Daten;
- ballistische Neuberechnung einzelner Waffen auf der Weltkarte;
- einzelne Soldaten, Fahrzeuge oder Geschosse als Weltkartenobjekte;
- vollständige Wirtschafts-, Beschaffungs- oder Mobilisierungssimulation;
- See- und Luftgefechte auf Einzelsystemebene.

Diese Punkte gehören überwiegend zu WK7 / Version 0.5.6 oder späteren Kampagnenphasen.

## 4. Anschluss an vorhandene Systeme

### 4.1 Streitkräftevertrag aus WK3

`FMilStrategicForcePackage` bleibt Eigentümer von Akteuren, Hierarchien, Formationdefinitionen und taktischen
Template-Referenzen. Das neue Einheitenwertepaket referenziert `FormationId`, `StructureId` und
`TacticalTemplateId`, dupliziert diese Definitionen aber nicht.

`FMilStrategicFormationCondition` bleibt der dynamische Kern je Formation. WK6 migriert seine bisherigen groben
Felder verlustfrei in präzisere, revisionierbare Teilzustände. Vorhandene unbekannte Werte bleiben unbekannt;
vorhandene fiktive Werte werden nicht stillschweigend als dokumentiert aufgewertet.

### 4.2 Logistikvertrag aus WK5

`FMilStrategicFormationSupplyState` bleibt die einzige Wahrheit für transportierbare Ressourcen. Personal- und
Ausrüstungszustand werden nicht zusätzlich als anonyme Ressourcenmenge gezählt. Eine Lieferung erzeugt erst dann
Personal oder ein konkretes System im Verband, wenn ein autorisierter Auffüllungs- beziehungsweise
Eingliederungsvorgang die passende Ressource verbraucht.

Munition, Treibstoff, Ersatzteile und medizinische Versorgung beeinflussen Fähigkeiten und Bereitschaft, bleiben
aber in ihren WK5-Inventaren. Damit gibt es weder Gratisauffüllung noch Doppelzählung.

### 4.3 Taktische Definitionen

Vorhandene taktische Einheiten-, Waffen- und Fahrzeugdefinitionen werden über stabile externe IDs oder bereits
vorhandene Template-IDs referenziert. WK6 kopiert keine Unreal-Objekte in die Session. Das Weltkartenmodul bleibt
ohne `UWorld` und ohne Laden taktischer `.uasset`-Dateien testbar.

Ein späterer Exporter darf aus den vorhandenen Definitionen einen normalisierten textbasierten Katalog erzeugen.
Eine fehlende Zuordnung ist ein sichtbarer Datenfehler und kein Anlass, im Kerncode Ersatzwerte zu erfinden.

## 5. Statisches Einheitenwertepaket

Vorgesehen ist `FMilStrategicUnitValuesPackage` mit mindestens:

- `FormatVersion`, `PackageId`, `PackageRevision`, `ReferenceDate`;
- Bindung an Karten-, Streitkräfte- und Logistikpaket samt kompatiblen Revisionen;
- `Sources` und `IdAliases`;
- `PersonnelCategoryDefinitions`;
- `EquipmentCategoryDefinitions`;
- `EquipmentSystemDefinitions`;
- `CapabilityModelDefinitions`;
- `FormationValueProfiles`;
- `FormationValueSeeds` für den Abschluss-Slice.

Erwartete Datei: `Content/MilSim/WorldMap/WK6_CentralEuropeUnitValues.json`. Der Pfad ist textbasiert; neue
`.uasset`-Dateien sind für WK6 nicht erforderlich.

Das Paket wird vollständig validiert, bevor es einen Sessionzustand initialisieren oder migrieren darf. Fehler in
Quellen, IDs, Einheiten, Bandbreiten oder Paketbindungen führen zu einer klaren Ablehnung.

## 6. Datenherkunft und Faktmodell

Ein bloßer Qualitätsstatus am gesamten Objekt reicht für WK6 nicht aus. Einzelne Fakten können unterschiedlich
gut belegt sein. Vorgesehen ist deshalb `FMilStrategicFactMetadata`:

- `SourceId`;
- `AsOfDate`;
- `DataQuality` (`Documented`, `Derived`, `Approximate`, `Fictional`);
- optional `Minimum`, `BestEstimate`, `Maximum` für numerische Bandbreiten;
- kurze `DerivationNote` für abgeleitete Werte.

Für spielmechanisch notwendige Einzelwerte wird deterministisch `BestEstimate` verwendet. Die Oberfläche zeigt
Bandbreite und Qualität weiterhin an. Ein Wert ohne belastbare Quelle darf nur `Approximate`, `Fictional` oder
unbekannt sein.

Quellen müssen öffentlich, nachvollziehbar und lizenzrechtlich dokumentiert sein. Widersprüchliche Quellen werden
nicht still zusammengezogen: Das Paket nennt die gewählte Ableitung und behält die Unsicherheit sichtbar.

## 7. Personalmodell

Personal wird nach wenigen strategisch relevanten Kategorien geführt, beispielsweise:

- Führung und Stab;
- Kampftruppe;
- Kampfunterstützung;
- Logistik und Instandsetzung;
- Sanität;
- sonstige Unterstützung.

Je Kategorie enthält die statische Definition Sollstärke und erforderliche Qualifikationen. Der dynamische Zustand
führt mindestens `Assigned`, `Deployable`, `Wounded`, `Unavailable`, `InTraining` und `ReplacementPending`.
Alle Zähler sind ganzzahlig, nicht negativ und dürfen zusammen den zugewiesenen Bestand nicht überschreiten.

Unterstellte Formationen werden nicht automatisch in den Elternverband hineingezählt. Aggregierte Ansichten
summieren nur explizit gewählte Hierarchieebenen, damit ein Bataillon nicht zugleich einzeln und als Teil seiner
Brigade doppelt erscheint.

## 8. Ausrüstungs- und Systemmodell

### 8.1 Kategorie und Systemtyp

Eine Ausrüstungskategorie beschreibt die strategische Rolle, beispielsweise Kampfpanzer, Schützenpanzer,
Artilleriesystem, Pionierfahrzeug, Transportfahrzeug, Luftverteidigung oder Aufklärungssystem. Ein Systemtyp
beschreibt eine konkrete datengetriebene Variante und referenziert genau eine Kategorie.

Der dynamische Bestand je Formation unterscheidet mindestens:

- `Present`;
- `Operational`;
- `Damaged`;
- `InMaintenance`;
- `AwaitingParts`;
- `ReplacementPending`.

Die Summe der Teilzustände darf `Present` nicht überschreiten. `Authorized` ist statisch oder revisionsgebunden
und wird nicht als vorhandenes Material behandelt.

### 8.2 Eigenschaften

Systemeigenschaften verwenden kanonische Einheiten und dimensionslose normierte Beiträge. Dazu gehören je nach
Kategorie:

- strategische Geschwindigkeit und Reichweite;
- Masse, Transportbedarf und Treibstoffklasse;
- direkte und indirekte Wirkungsbeiträge nach Zielklasse;
- Schutz und Überlebensfähigkeit;
- Aufklärungs- und Kommunikationsbeiträge;
- Unterstützungs-, Pionier-, Sanitäts- oder Logistikbeiträge;
- Besatzungs- und Wartungsbedarf.

WK6 simuliert keine Geschossphysik auf der Weltkarte. Die Werte sind strategische Eingaben und werden nicht mit
den detaillierten taktischen Waffenparametern verwechselt.

## 9. Mehrdimensionales Fähigkeitsmodell

Ein Verband erhält einen `FMilStrategicCapabilityVector` statt eines einzigen Kampfwerts. Mindestens vorgesehen:

- `Mobility`;
- `DirectFireSoft` und `DirectFireHard`;
- `IndirectFire`;
- `Protection`;
- `Reconnaissance`;
- `AirDefense`;
- `Engineering`;
- `LogisticsSupport`;
- `MedicalSupport`;
- `CommandAndControl`.

Jede Dimension wird aus dokumentierten Beiträgen der einsatzbereiten Systeme, des einsetzbaren Personals und des
zugeordneten Profils berechnet. Faktoren für Ausbildung, Moral, Versorgung und Führungsfähigkeit werden getrennt
ausgewiesen. Die Oberfläche kann einen zusammenfassenden Index anzeigen, muss aber immer die Dimensionen und
Faktoren erklären können.

Die Ableitung arbeitet in fester Reihenfolge, verwendet begrenzte Wertebereiche und rundet nur an definierten
Grenzen. Arrays werden vor der Berechnung nach stabiler ID sortiert.

## 10. Ausbildung, Erfahrung, Moral und Bereitschaft

WK6 trennt:

- **Ausbildung:** langfristig erworbener Ausbildungsstand;
- **Erfahrung:** aus Übungen oder späteren Gefechten übernommene Erfahrung;
- **Moral:** veränderlicher Zustand des Verbandes;
- **Zusammenhalt:** Fähigkeit, als Formation gemeinsam zu handeln;
- **Bereitschaft:** abgeleitetes Ergebnis aus Personal, Material, Versorgung, Führung und obigen Faktoren.

Alle normierten Werte liegen im Bereich 0 bis 1. Bereitschaft wird nicht frei gespeichert und anschließend
unabhängig verändert, sondern aus revisionierten Grundwerten neu abgeleitet. Für ältere Sessions darf der bisherige
Readiness-Wert als klar markierter Migrationswert erhalten bleiben, bis genügend Grundwerte bekannt sind.

Unbekannte Faktoren erzeugen einen unbekannten oder teilweise bekannten Bereitschaftsstatus. Sie werden niemals
als 0 oder 1 eingesetzt. Neben dem Zahlenwert zeigt die Oberfläche deshalb Vollständigkeit und Datenqualität.

## 11. Zustandsänderungen und Revisionen

Vorgesehen ist ein append-only `FMilStrategicFormationValueChange` mit:

- stabiler Änderungs-ID und Formation-ID;
- Zeitpunkt und Revision;
- Änderungstyp;
- vorherigem und neuem Wert beziehungsweise Delta;
- referenzierter Personalgruppe, System-ID oder Zustandsdimension;
- Ursache und optionaler externer Vorgangs-ID;
- anforderndem und ausführendem Akteur.

Typische Änderungen sind Auffüllung, Versetzung, Ausfall, Rückkehr, Zugang eines Systems, Schaden, Reparatur,
Aussonderung, Ausbildungsfortschritt und Moraleffekt. Die Historie muss den aktuellen Zustand rekonstruierbar
machen und doppelte externe Vorgänge über ihre ID abweisen.

Direkte Korrekturen bleiben möglich, benötigen aber Grund, Autorisierung und eine explizite
`Correction`-Revision.

## 12. Kopplung an Logistik, Produktion und Reparatur

WK6 ergänzt autorisierte Vorgänge, die WK5-Buchungen und Einheitenzustand atomar verbinden:

- Personalersatz verbraucht eine passende Personalressource und erhöht die zugewiesene Kategorie;
- Ausrüstungsersatz verbraucht die passende Ausrüstungsressource und fügt ein System dem Istbestand hinzu;
- Reparatur verbraucht Ersatzteile und Arbeitsleistung, bevor ein System wieder `Operational` wird;
- fehlende Munition oder fehlender Treibstoff senken nur die betroffenen Fähigkeitsdimensionen;
- medizinische Unterversorgung verlangsamt eine spätere Rückkehr Verwundeter, erzeugt aber keine Personen;
- Storno oder Fehlschlag erzeugt vollständige Gegenbuchungen.

Die Änderung ist erfolgreich oder bleibt vollständig ohne Wirkung. Ein Absturz zwischen Ressourcenbuchung und
Formationsänderung darf keinen halb angewendeten Zustand hinterlassen.

WK6 erzeugt noch keine Gefechtsverluste. Es stellt aber dieselbe geprüfte Änderungsgrenze bereit, über die WK7
später einen Gefechtsbericht einspielen kann.

## 13. Strategischer Zeitschritt

Der vorhandene stündliche Weltkartenschritt erhält eine klar abgegrenzte Einheitenwertephase:

1. abgeschlossene WK5-Lieferungen und Reparaturen feststellen;
2. autorisierte Eingliederungen und Zustandswechsel anwenden;
3. zeitbezogene Ausbildung, Rückkehr oder Wartung fortschreiben;
4. Fähigkeiten betroffener Formationen neu ableiten;
5. Bereitschaft und erklärende Faktoren aktualisieren;
6. anschließend technische Akteurs- und Logistikplanung ausführen.

Nur geänderte Formationen werden neu berechnet. Statische Systemdefinitionen werden über ID-Indizes gelesen und
nicht je Schritt kopiert.

## 14. Befehlsgrenzen und Multiplayer-Vorbereitung

Vorgesehene Anforderungen umfassen:

- Auffüllung von Personal oder Systemen anfordern;
- gelieferten Ersatz eingliedern;
- System zur Instandsetzung geben oder zurückführen;
- Ausbildungsstatus ändern;
- autorisierte Zustandskorrektur ausführen.

Jede Anforderung prüft Kontrollmodus, Eigentümer, Formationstatus, Standort, Ressourcen, Paketbindung und erwartete
Revision. Eine veraltete Revision wird abgelehnt statt still überschrieben. Diese Grenze ist später der natürliche
Punkt für serverautoritative RPCs; WK6 implementiert weiterhin keinen Multiplayer.

## 15. Oberfläche und Kartenoverlays

Die vom Benutzer festgelegte Anordnung bleibt verbindlich:

- links senkrecht: Politik, Militär, Logistik und darunter beziehungsweise innerhalb des Militärfensters die neue
  Einheitenwerteansicht;
- Mitte: Weltkarte;
- rechts senkrecht: ausschließlich Overlay-Schalter und Legenden.

Die Einheitenwerteansicht bietet:

- Formationkopf mit Datenstand und Qualitätsstatus;
- Soll/Ist-Personal;
- Soll/Ist/operational je Ausrüstungskategorie und System;
- Fähigkeitsvektor mit erklärenden Beiträgen;
- Bereitschaftsfaktoren und Engpässe;
- Vergleich zweier ausgewählter Formationen;
- Quellen- und Revisionsansicht.

Vorgesehene Overlays sind `Readiness`, `Personnel`, `Equipment`, `Mobility` und `CapabilityGap`. Ein Overlay ist
reiner View-Zustand und verändert weder Session noch Verwaltungs-, Anspruchs- oder Kontrollgrenzen.

## 16. Persistenz und Migration

WK6 erhöht das Sessionformat von 14 auf 15 und bindet das Einheitenwertepaket über ID und Revision. Statische
Definitionen werden nicht in jedem Spielstand dupliziert.

Die Migration muss:

- alle bisherigen Karten-, Politik-, Streitkräfte- und Logistikzustände unverändert erhalten;
- bekannte WK3-Personal- und Ausrüstungswerte in die neuen Sammelkategorien übernehmen;
- unbekannte Werte unbekannt lassen;
- keine Systemvarianten, Quellen oder Bereitschaftsfaktoren erfinden;
- alte fiktive Daten als fiktiv markieren;
- nach erneutem Speichern einen streng validierbaren Format-15-Spielstand erzeugen.

Ein Spielstand mit fehlendem oder inkompatiblem Einheitenwertepaket wird mit verständlichem Fehler abgelehnt. Ein
reiner Format-14-Spielstand darf verlustfrei migriert werden, auch wenn danach noch viele Detailwerte unbekannt
sind.

## 17. Tests und Leistungsbudgets

### 17.1 Korrektheit

Automatisierte Tests prüfen mindestens:

- Paketbindung, IDs, Aliase, Quellen, Stichtage und Datenqualitäten;
- unbekannt gegenüber bekannt null;
- Personal- und Ausrüstungssummen sowie Hierarchieaggregation ohne Doppelzählung;
- deterministische Fähigkeitsableitung und Faktorenerklärung;
- Bereitschaft bei fehlendem Personal, Systemen, Treibstoff, Munition und Ersatzteilen;
- atomare Logistik-/Einheitenwertbuchung und vollständige Gegenbuchung;
- optimistische Revision und Autorisierung;
- Format-14→15-Migration und strengen JSON-Roundtrip;
- unveränderte WK1–WK5-Funktionalität;
- reine UI-Ableitung ohne Zustandsmutation.

### 17.2 Budgets für den Abschluss-Slice

| Vorgang | Zielbudget |
|---|---:|
| fünf Pakete laden und streng validieren | unter 1.000 ms |
| Fähigkeits- und Bereitschaftsableitung für 50 Formationen | unter 10 ms |
| Ableitung für 500 Formationen | unter 50 ms |
| Hierarchieaggregation für 2.000 Formationen | unter 100 ms |
| Detail-/Vergleichs-View für zwei Formationen | unter 4 ms |
| Format-15-Roundtrip des Abschluss-Slice | unter 1.000 ms und unter 15 MB |

Gemessen wird im Development-Build auf der vorhandenen Entwicklungsmaschine. Abweichungen werden nicht durch
höhere Budgets verdeckt, sondern profiliert und in `docs/PERFORMANCE.md` dokumentiert.

## 18. Meilensteine

| Meilenstein | Kurze Beschreibung | Abnahme |
|---|---|---|
| **WK6-M1 Datenvertrag und Migration – umgesetzt 2026-11-12** | Einheitenwertepaket, Faktmetadaten, stabile IDs, Paketbindung und Format 15 | synthetisches Minimalpaket; Format 14 migriert verlustfrei; unbekannt bleibt unbekannt |
| **WK6-M2 Personal und Gliederungswerte – umgesetzt 2026-11-12** | Kategorien, Soll-/Ist-Personal, Verfügbarkeit und korrekte Aggregation | keine negativen Werte oder Doppelzählung; revisionierte Änderungen rekonstruieren den Istzustand |
| **WK6-M3 Ausrüstung und Waffensysteme – umgesetzt 2026-11-12** | Kategorien, Varianten, Sollausstattung und operative Zustände | Systembestand bleibt konsistent; unbekannte Variante erzeugt einen Datenfehler |
| **WK6-M4 Abgeleitete militärische Fähigkeiten – umgesetzt 2026-11-13** | mehrdimensionaler Fähigkeitsvektor aus Personal, Systemen und Profilen | deterministische Ergebnisse mit vollständiger Faktorenerklärung |
| **WK6-M5 Ausbildung, Moral und Einsatzbereitschaft – umgesetzt 2026-11-13** | getrennte Grundfaktoren und abgeleitete, teilweise bekannte Bereitschaft | Engpässe wirken nur auf passende Dimensionen; unbekannt wird nicht als null gewertet |
| **WK6-M6 Logistik- und Verlustkopplung – umgesetzt 2026-11-13** | atomare Auffüllung, Ersatz, Schaden und Reparatur über WK5-Buchungen | keine Gratisressourcen oder Doppelbuchungen; Storno und Wiederholung sind sicher |
| **WK6-M7 Einheitenwerte-Oberfläche und Vergleich – umgesetzt 2026-11-13** | Detail/Quellen/Vergleich links und fünf Einheitenwerte-Overlays rechts | verbindliches Layout, reine View-Ableitung und verständliche Datenqualität |
| **WK6-M8 Regionaler Einheitenwerte-Slice – umgesetzt 2026-11-13** | fiktive End-to-End-Werte für zwölf Akteure und 50 Formationen mit Skalierung | Bedienfluss, Persistenz, 500er/2.000er Lastfälle, vollständige Suite und Sichttest-Anleitung |

Jeder Meilenstein folgt dem Schema aus `CLAUDE.md`: Ziel, Dateien, Architekturentscheidung, Implementierung,
Editor-Schritte, Build/Tests, Ergebnis, Einschränkungen und nächster Schritt. Nach jedem kompilierenden Abschnitt
folgt ein lokaler Commit auf Branch `weltkarte`.

## 19. Erwartete Dateien und Systeme

Voraussichtlich neu:

- `Source/MilSimWorldMap/Public/MilStrategicUnitValues.h`;
- `Source/MilSimWorldMap/Private/MilStrategicUnitValues.cpp`;
- `Content/MilSim/WorldMap/WK6_CentralEuropeUnitValues.json`;
- WK6-Tests in `Source/MilSimTests/Private/MilWorldMapTests.cpp` oder einer eigenen Testdatei;
- `docs/WK6_M8_SIGHT_TEST.md` zum Abschluss.

Voraussichtlich erweitert:

- `MilStrategicSimulation.h/.cpp` für Zustand, Befehle, Migration und Regional-Slice;
- `SMilWorldMap.h/.cpp` für Detail-, Vergleichs- und Overlayansichten;
- `MilSimWorldMap.Build.cs` und gegebenenfalls `MilSimTests.Build.cs`;
- `ARCHITECTURE.md`, `PERFORMANCE.md`, `ROADMAP.md`, `STATUS.md` und bei Binäränderungen
  `BINARY_CHANGES.md`.

Die endgültige Dateiaufteilung wird beim jeweiligen kleinen Meilenstein anhand der tatsächlichen Abhängigkeiten
festgelegt.

## 20. Risiken und Gegenmaßnahmen

| Risiko | Gegenmaßnahme |
|---|---|
| reale Militärdaten sind unvollständig, strittig oder zeitabhängig | Quelle, Stichtag, Bandbreite und Qualität pro Fakt; unbekannt zulassen |
| Scheinpräzision durch einen einzigen Kampfwert | mehrdimensionaler Fähigkeitsvektor und sichtbare Faktoren |
| doppelte Wahrheit zwischen Weltkarte, Logistik und Taktik | stabile Referenzen, atomare Übergänge und keine Kopie statischer Assets in der Session |
| Eltern- und Kindverbände werden doppelt gezählt | explizite Aggregationsebene und Tests über die vollständige Hierarchie |
| große Änderungshistorien blähen Spielstände auf | kompakte serialisierbare Ereignisse, Indizes und gemessene Roundtrip-Budgets |
| fehlende Werte werden versehentlich als null behandelt | bekannte-Flags beziehungsweise optionale Fakten und Negativtests |
| UI erzeugt oder verändert Spielzustand | reine View-Modelle und Befehlsanforderungen über die Sessiongrenze |
| WK6 greift Front- oder Gefechtssystem vor | Battle-Manifest höchstens als spätere Schnittstelle dokumentieren; Umsetzung erst in WK7 |

## 21. Verbindliche Entscheidungen für die Umsetzung

Sofern der Benutzer vor WK6-M1 nichts abweichend festlegt, gelten folgende sichere Standardannahmen:

1. Die Phase heißt **WK6** und umfasst **WK6-M1 bis WK6-M8**.
2. WK6 entspricht Version **0.5.5 – Militärische Einheitenwerte**.
3. Ein eigenes fünftes Paket hält Systemkatalog, Profile und quellengebundene Sollwerte.
4. Der Abschluss-Slice verwendet fiktive Übungswerte; reale dokumentierte Werte dürfen ergänzend, aber niemals
   ohne Quelle, Stichtag und Qualitätskennzeichnung aufgenommen werden.
5. Fähigkeiten bleiben mehrdimensional; ein zusammenfassender Index ist nur eine UI-Hilfe.
6. Personal und Ausrüstung werden nur über atomare, revisionierte Zustandsänderungen verändert.
7. WK5-Inventare bleiben maßgeblich für transportierbare Ressourcen und werden nicht dupliziert.
8. Politik, Militär und Logistik bleiben links senkrecht; sämtliche Overlays bleiben rechts senkrecht.
9. Format 15 migriert Format 14 ohne erfundene Detailwerte.
10. Fronten, Gefechtsauslösung und Battle-Package-Rücklauf folgen erst in WK7 / Version 0.5.6.

Nach Freigabe dieses Konzepts beginnt die Umsetzung mit **WK6-M1 – Datenvertrag und Migration**.

## 22. Umsetzungsstand

### 22.1 WK6-M1 – Datenvertrag und Migration

Umgesetzt am 2026-11-12. `FMilStrategicUnitValuesPackage` ist das fünfte statische Weltkartenpaket und bindet
Karten-, Streitkräfte- und Logistikrevision. `FMilStrategicFactMetadata` trennt unbekannte Fakten von bekannten
Bandbreiten und verlangt für abgeleitete Werte eine Herleitungsnotiz. Das textbasierte Pilotpaket
`WK6_CentralEuropeUnitValues.json` enthält ausschließlich eine klar fiktive Projektquelle.

Sessionformat 15 speichert nur Paket-ID und Revision. Format 14 migriert verlustfrei und erfindet weder Personal-
noch Ausrüstungswerte. Build, 1/1 WK6-Test und 49/49 Weltkartentests sind grün. Keine Binärassets geändert. Als
Nächstes folgt WK6-M2 „Personal und Gliederungswerte“.

### 22.2 WK6-M2 – Personal und Gliederungswerte

Umgesetzt am 2026-11-12. Sechs datengetriebene Personalkategorien unterscheiden Führung, Kampftruppe,
Kampfunterstützung, Logistik/Instandsetzung, Sanität und sonstige Unterstützung. Vier ausdrücklich fiktive Seeds
belegen Soll, zugewiesenes, einsetzbares, verwundetes, nicht verfügbares, in Ausbildung befindliches und
angefordertes Personal; ungesetzte Verbände bleiben unbekannt.

Autorisierte Änderungen verwenden eine erwartete Revision und eine append-only Historie. Validator und
Roundtrip rekonstruieren den aktuellen Zustand aus Seed und Revisionen. Die Aggregation bietet ausdrücklich
„nur Auswahl“ oder „Blattnachkommen“ und zählt dadurch einen Brigadezustand nicht zusätzlich zu den enthaltenen
Bataillonen. Fehlende Kategorien machen das Ergebnis unvollständig statt null. Die M1-Paketrevision wird
kompatibel auf M2 angehoben. Build, 2/2 WK6-, 50/50 Weltkarten- und 330/330 reguläre Tests sind grün. Keine
Binärassets geändert. Als Nächstes folgt WK6-M3 „Ausrüstung und Waffensysteme“.

### 22.3 WK6-M3 – Ausrüstung und Waffensysteme

Umgesetzt am 2026-11-12. Sieben datengetriebene Ausrüstungskategorien und acht ausdrücklich fiktive
Systemvarianten beschreiben stabile Identität, Variante, optionalen taktischen Verweis, Ersatzressource und
Besatzungsbedarf. Vier fiktive Formations-Seeds unterscheiden Sollbestand, vorhanden, einsatzbereit, beschädigt,
in Instandsetzung, auf Teile wartend und als Ersatz angefordert. Die vier Istzustände sind disjunkt und ergeben
zusammen exakt den vorhandenen Bestand; nicht gesetzte Verbände bleiben unbekannt.

`FMilStrategicEquipmentSystemState` und `FMilStrategicEquipmentChange` bilden denselben autorisierten,
optimistisch revisionierten und rekonstruierbaren Pfad wie M2-Personal. Die bisherige Kategorieansicht wird aus
den Systemvarianten abgeleitet und besitzt keinen zweiten Bestand. Die M1-/M2-Paketrevisionen werden kompatibel
auf M3 angehoben. Build, 3/3 WK6-, 51/51 Weltkarten- und 331/331 reguläre Tests sind grün; 236 erwartete
Negativfallwarnungen, null Fehler. Keine Binärassets geändert. Als Nächstes folgt WK6-M4 „Abgeleitete
militärische Fähigkeiten“.

### 22.4 WK6-M4 – Abgeleitete militärische Fähigkeiten

Umgesetzt am 2026-11-13. Elf fest geordnete Dimensionen bilden Mobilität, direkte Wirkung gegen weiche und
harte Ziele, indirektes Feuer, Schutz, Aufklärung, Luftverteidigung, Pionier-, Logistik-, Sanitäts- und
Führungsunterstützung ab. Die fiktiven Personal- und Systemdefinitionen tragen dokumentierte Beiträge; die
Ableitung verwendet ausschließlich einsetzbares Personal und operative Systeme.

`DeriveCapabilities` erzeugt daraus einen auf 0 bis 100 begrenzten Vektor und eine stabile Liste aller
Einzelfaktoren mit Menge, Wert je Einheit, Beitrag und Erklärung. Rohwert und Begrenzung bleiben sichtbar.
Gleicher Zustand ergibt dieselben Dimensionen, Werte und Faktor-IDs. Unbekannte Eingaben liefern ein als
unvollständig markiertes Ergebnis und werden nicht als Null gewertet. Der Vektor ist rein abgeleitet und wird
nicht als zweite Wahrheit in der Session gespeichert. Die M1-/M2-/M3-Paketrevisionen werden kompatibel auf M4
angehoben. Build, 4/4 WK6-, 52/52 Weltkarten- und 332/332 reguläre Tests sind grün; 237 erwartete
Negativfallwarnungen, null Fehler. Keine Binärassets geändert. Als Nächstes folgt WK6-M5 „Ausbildung,
Erfahrung, Moral und Bereitschaft“.

### 22.5 WK6-M5 – Ausbildung, Moral und Einsatzbereitschaft

Umgesetzt am 2026-11-13. Ausbildung, Erfahrung, Moral und Zusammenhalt sind getrennte, revisionierte
Grundwerte. Personal-, Material-, Versorgungs- und Führungsfaktor werden aus dem aktuellen Zustand abgeleitet.
Das Paket definiert Gewichte und betroffene Fähigkeitsdimensionen; daher senkt etwa Erfahrung die Wirkung, aber
nicht automatisch die Mobilität. Teilbekannte Faktoren ergeben einen klar markierten Teilwert statt einer
erfundenen Null. Bereitschaft, Faktoren und angepasste Fähigkeiten bleiben transient. Migration M4→M5,
append-only Historie und strenger Roundtrip sind mit 5/5 WK6-Tests grün. Keine Binärassets geändert. Als
Nächstes folgt WK6-M6 „Logistik- und Verlustkopplung“.

### 22.6 WK6-M6 – Logistik- und Verlustkopplung

Umgesetzt am 2026-11-13. Gelieferter Personal- und Systemersatz sowie Systemreparaturen verbinden WK5-Buchung
und revisionierten WK6-Zustand über eine Kopie-Commit-Grenze. Ein Fehlschlag verändert weder Inventar noch
Formation oder Historie. Reparaturressource und Menge je System liegen im Paket. Stabile externe Vorgangs-IDs
verhindern doppelte Anwendung. Build und 6/6 WK6-Tests sind grün. Keine Binärassets geändert. Als Nächstes folgt
WK6-M7 „Einheitenwerte-Oberfläche und Vergleich“.

### 22.7 WK6-M7 – Einheitenwerte-Oberfläche und Vergleich

Umgesetzt am 2026-11-13. Das linke Militärfenster zeigt für die gewählte Formation Bereitschaft,
Fähigkeitsdimensionen, Faktoranzahl und einen Vergleich mit einem zweiten Verband. Die rechte senkrechte Leiste
ergänzt `Readiness`, `Personnel`, `Equipment`, `Mobility` und `CapabilityGap`. Die View-Model-Helfer leiten alle
Werte aus Session und Paketen ab; Detail, Vergleich und Overlays verändern kein Simulationsfeld. Build, 7/7
WK6-Tests und der bestehende Layouttest sind grün. Keine Binärassets geändert. Als Nächstes folgt WK6-M8
„Regionaler Einheitenwerte-Slice“.

### 22.8 WK6-M8 – Regionaler Einheitenwerte-Slice

Umgesetzt am 2026-11-13. Das reproduzierbare Skript `Scripts/Python/extend_worldmap_unit_values_m8.py`
ergänzt für alle 50 Formationen des fiktiven Zwölf-Akteure-Slices ausdrückliche Personal-, Ausrüstungs- und
Bereitschafts-Seeds. Die Hierarchieaggregation verwendet einen einmal aufgebauten Eltern-/Kind-Index statt
wiederholter Vollscans. Gemessen wurden 100,360 ms für alle fünf Pakete, 2,623 ms für 50 Ableitungen,
14,819 ms für 500 Ableitungen, 2,480 ms für eine Hierarchie mit 2.000 Formationen sowie 75,226 ms und 0,49 MB
für den strengen Session-Roundtrip. Build, 8/8 WK6-, 56/56 Weltkarten- und 336/336 MilSim-Tests sind grün.
`docs/WK6_M8_SIGHT_TEST.md` beschreibt den noch manuell auszuführenden Sichttest. Keine Binärassets geändert.
Damit ist WK6 abgeschlossen; Frontabschnitte und Schlachtauslösung folgen in WK7 / Version 0.5.6.
