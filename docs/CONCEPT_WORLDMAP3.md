# CONCEPT_WORLDMAP3.md – WK3: Staaten und militärische Strukturen

Stand: 2026-11-02, Branch `weltkarte`. Konzept für Version 0.5.2 nach Abschluss von WK2-M1 bis WK2-M7.

## 1. Ziel der Phase

WK3 erweitert die regionale Weltkarte von einer geografischen und infrastrukturellen Datenbasis zu einer
strategischen Staaten- und Streitkräftestruktur. Staaten werden als steuerbare Akteure eingeführt; militärische
Organisationen erhalten dauerhafte Identitäten, Hierarchien, Standorte und einen persistierbaren Grobzustand.

Am Ende der Phase soll der Spieler in einem ausdrücklich technischen, fiktiven Übungsszenario:

- einen Staat oder Übungsakteur als menschlich, KI-gesteuert, beobachtet oder inaktiv konfigurieren können;
- politische Führung, Hauptstadt, strategische Ziele und kontrollierte Infrastruktur einsehen können;
- Teilstreitkräfte, Divisionen, Brigaden und Bataillone in einer Hierarchie durchsuchen können;
- Bataillone als kleinste regulär direkt geführte Weltkartenverbände auswählen und bewegen können;
- Soll- und Istzustand von Personal, Hauptausrüstung, Reserve, Ausbildung und Einsatzbereitschaft sehen können;
- den vollständigen dynamischen Zustand speichern und reproduzierbar wieder laden können;
- dieselbe Verbandsidentität später für das Entfalten in eine Gefechtskarte verwenden können.

WK3 legt noch keine belastbaren realen Streitkräfte aller Pilotstaaten an. Die technische Abschlusslage verwendet
synthetische, eindeutig als fiktiv markierte Übungsstrukturen. Reale Verbandsnamen, Standorte, Stärken oder
Ausrüstung werden erst übernommen, wenn Quelle, Datenstand, Lizenz und Qualitätsstufe dokumentiert sind.

## 2. Ausgangslage

WK2 liefert bereits:

- zehn reale Staaten als geografische Referenzen, 218 Verwaltungsregionen und getrennte Kontrolllayer;
- 249 Infrastrukturknoten und 482 multimodale Verkehrsverbindungen;
- stabile Karten-, Quellen- und Objekt-IDs sowie Alias-/Migrationsregeln;
- `FMilWorldMapSession` mit 50 bedienbaren Bataillonen, Bewegung, Ereignissen und Persistenz;
- einen 500-Verbände-Lastfall unter 2 ms je strategischem Tick.

Das Gefechtssystem liefert unabhängig davon:

- datengetriebene Organisationsvorlagen von Trupp bis Brigade in `Scripts/Data/organizations.json`;
- `UMilOrgTemplate`, Doktrinrollen, Kräftekatalog und generische Blau-/Rot-Gliederungen;
- Einheiten-, Fahrzeug- und Waffendefinitionen sowie Personal-, Fahrzeug- und Versorgungsspeicher;
- Befehlsketten, Gefechtsstände, Unterstellungen und taktische Darstellung.

Noch fehlt die verbindende strategische Datenebene. `FMilStrategicFormation` kennt bisher nur ID, Anzeigename,
Staat, Ebene, Position, Geschwindigkeit und Marschauftrag. Es gibt keine dauerhafte Gliederung, kein statisches
Streitkräftepaket, keine Trennung von Soll und Ist und keine nachweisbare Beziehung zu taktischen Vorlagen.

## 3. Verbindliche Grundsätze

### 3.1 Eine Identität über alle Auflösungen

Ein Weltkartenbataillon und sein später entfalteter Gefechtsverband sind zwei Ansichten desselben Verbandes, keine
zwei Bestände. `FormationId` bleibt beim Wechsel der Auflösung erhalten. Untergliederungen dürfen für ein Gefecht
materialisiert werden, müssen aber auf die strategische Identität und den tatsächlichen Zustand zurückverweisen.

Arraypositionen, Anzeigenamen, taktische Assetpfade und aktuelle Standorte sind keine Identität. Umbenennungen und
Umgliederungen benötigen Alias- oder Revisionsdatensätze.

### 3.2 Statische Definition, dynamischer Zustand

| Ebene | Beispiele | Speicherort |
|---|---|---|
| statische Karte | Regionen, Grenzen, Infrastruktur, Verkehrsgraph | WK2-Kartenpaket |
| statische Akteure und Streitkräfte | Staat, Führungsrollen, Gliederungsdefinition, Formation, Heimatstandort | neues WK3-Streitkräftepaket |
| dynamische Session | Steuerung, Beziehungen des Szenarios, Ziele, aktueller Standort, Verluste, Bereitschaft, Auftrag | Weltkarten-Session |
| taktische Materialisierung | Soldaten, Fahrzeuge, Munition und Untergliederungen für ein konkretes Gefecht | späteres Battle-Package ab 0.5.6 |

Spielstände referenzieren Karten- und Streitkräftepaket jeweils mit ID und Revision. Sie duplizieren keine statischen
Organigramme, Definitionen oder geografischen Daten.

### 3.3 Weltkartenmodul bleibt vom Gefechtssystem unabhängig

`MilSimWorldMap` darf nicht von Actors, `UWorld`, `MilSimGame` oder taktischen Subsystemen abhängen. Ein
Exportwerkzeug erzeugt aus `organizations.json` eine reine, normalisierte JSON-Zusammenfassung der für die
Weltkarte benötigten Sollstruktur. Die Weltkarte speichert lediglich stabile Referenzen wie
`TacticalTemplateId`; sie lädt keine `UMilOrgTemplate`-Assets.

### 3.4 Staatsgebiet, Anspruch und Kontrolle bleiben getrennt

Ein strategischer Akteur besitzt nicht einfach alle Regionen mit derselben Staats-ID. Anerkanntes Staatsgebiet
kommt aus den statischen Regionen und Grenzen; Ansprüche und tatsächliche Kontrolle kommen weiterhin aus den
getrennten WK2-Layern. Kontrollierte Infrastruktur wird aus dem Sessionzustand abgefragt und nicht als zweite Liste
am Staat gepflegt.

### 3.5 Reale, abgeleitete und fiktive Daten sind sichtbar unterscheidbar

Jeder Akteur, jede Formation und jede Strukturangabe trägt Datenstatus und Herkunft:

- `Documented`: aus benannter öffentlicher Quelle;
- `Derived`: aus mehreren Quellen oder einer dokumentierten Regel abgeleitet;
- `Approximate`: unvollständig oder bewusst grob;
- `Fictional`: technische beziehungsweise spielerische Annahme.

Die Oberfläche zeigt diesen Status. WK3 verwendet keine geheimhaltungsbedürftigen, geleakten oder nicht
nachprüfbaren Angaben. Fehlende Daten bleiben unbekannt statt mit scheinpräzisen Werten aufgefüllt zu werden.

### 3.6 Bataillon als kleinste regulär direkt geführte Weltkarteneinheit

Divisionen und Brigaden bilden Führung, Gruppierung und Filterung. Bataillone bewegen sich als kleinste reguläre
Elemente auf der Weltkarte. Kompanien, Züge, Gruppen, Soldaten und einzelne Fahrzeuge gehören zur Sollstruktur und
werden erst beim Gefechtsübergang oder in einem Inspektor aufgelöst. Selbständige Kompanien können als ausdrücklich
gekennzeichnete Ausnahme strategisch auftreten.

## 4. Datenpakete und Identität

### 4.1 Neues Streitkräftepaket

Vorgesehen ist `FMilStrategicForcePackage`, textbasiert als JSON:

- Formatversion, Paket-ID, Revision und Referenzdatum;
- Bindung an Kartenpaket-ID und mindestens eine kompatible Kartenrevision;
- Quellenmanifest mit Lizenz, URL, Datenstand und SHA-256;
- Akteursdefinitionen und Führungspositionen;
- Gliederungsdefinitionen als wiederverwendbare Sollstrukturen;
- tatsächliche Formationsdefinitionen mit Hierarchie und Heimatstandort;
- stabile ID-Aliase sowie Umgliederungs-/Umbenennungsnachweise;
- Qualitäts- und Fiktionalitätsstatus je Objekt.

Beispielhafte Namensräume:

- `actor:state:de`, `actor:exercise:blue`;
- `leadership:de:head-of-government`;
- `structure:generic:mechanized-battalion`;
- `force:exercise:blue:land`;
- `formation:exercise:blue:1-division`;
- `formation:exercise:blue:11-brigade`;
- `formation:exercise:blue:111-battalion`.

### 4.2 Akteursdefinition

`FMilStrategicActorDefinition` enthält:

- stabile ID, Typ `State`, `Coalition`, `ExerciseSide` oder später `NonStateActor`;
- optionale Referenz auf eine WK2-Staats-ID;
- Anzeigename, Kurzname, Farbe und Symbolreferenz;
- Hauptstadt- beziehungsweise Führungsstandort als Infrastrukturknoten;
- Regierungs-/Führungsbezeichnung und Führungspositionen, nicht zwingend reale Personennamen;
- Spielbarkeit und erlaubte Steuerungsarten;
- Referenzen auf Streitkräfte, strategische Zielprofile und spätere Ressourcen-/Politikprofile;
- Quellen, Datenstatus und Referenzdatum.

Eine Führungsposition ist zunächst eine datengetriebene Rolle mit optionalem Inhaber, Amtsbeginn und Quelle.
Wahlen, Nachfolge, Legitimität, innenpolitische Gruppen und Regierungswechsel gehören nicht zu WK3.

### 4.3 Gliederungsdefinition

`FMilForceStructureDefinition` beschreibt den Sollzustand eines Formationstyps:

- stabile Struktur-ID, Teilstreitkraft, Gattung und Ebene;
- Kind-Slots mit Struktur-ID, Anzahl und Doktrinrolle;
- Sollpersonal nach groben Kategorien;
- Hauptausrüstung als Kategorien und Sollzahlen;
- Führungs-, Aufklärungs-, Feuerunterstützungs-, Pionier-, Flugabwehr- und Logistikfähigkeiten;
- Referenz auf die vorhandene taktische Vorlage, sofern auflösbar;
- Herkunft und Datenstatus.

Die Definition ist keine konkrete Formation und besitzt weder Standort noch Verluste. Der Export aus
`organizations.json` muss idempotent sein und Unterschiede zwischen Weltkarten- und taktischer Zusammenfassung
berichten.

### 4.4 Formationsdefinition

`FMilStrategicFormationDefinition` beschreibt einen dauerhaften Verband:

- stabile Formation-ID, Name, Kurzname und optional historische Bezeichnung;
- Akteur, Teilstreitkraft, Gattung, Ebene und Struktur-ID;
- übergeordnete Formation und geordnete Kinder;
- Heimatstandort und optionaler Mobilmachungsstandort als Infrastrukturknoten;
- Status `Active`, `Reserve`, `Training`, `Mobilizing`, `Disbanded`;
- Aufstellungs-/Auflösungsdatum und Alias-/Revisionsgeschichte;
- Herkunft und Datenstatus.

Hierarchien müssen azyklisch sein. Jedes Kind hat höchstens einen organisatorischen Elternverband; zeitweilige
Unterstellung und Kampfgruppen liegen als dynamische Sessionbeziehung getrennt davon.

## 5. Dynamischer strategischer Zustand

### 5.1 Akteurszustand

`FMilStrategicActorState` enthält:

- Steuerung `Human`, `AI`, `Observer` oder `Inactive`;
- aktives strategisches Zielprofil und priorisierte Ziele;
- Szenario-Beziehungsstatus zu anderen Akteuren als einfacher Ausgangsdatensatz;
- Referenz auf spätere Ressourcen- und Politikzustände;
- Zeitpunkt und Grund der letzten Änderung.

WK3 darf Beziehungen anzeigen und validieren, aber keine Bündnisse, Kriegserklärungen, Verträge, Sanktionen,
Durchmarschrechte oder diplomatische KI simulieren. Diese Regeln kommen mit Version 0.5.3.

### 5.2 Formationszustand

`FMilStrategicFormationState` erweitert den heutigen `FMilStrategicFormation`-Zustand:

- Definition-ID, aktueller organisatorischer Elternverband und zeitweilige Unterstellung;
- Position, aktueller Knoten, Marschauftrag und Bewegungsstatus;
- Personal: Soll, zugewiesen, einsatzfähig, verwundet/abwesend als grobe Summen;
- Hauptausrüstung je Kategorie: Soll, vorhanden, einsatzfähig und in Instandsetzung;
- Ausbildung, Erfahrung, Moral und Einsatzbereitschaft als nachvollziehbare, grobe Faktoren;
- Reserve-/Mobilisierungsstatus und frühester Verfügbarkeitstermin;
- logistische Kapazitätsklasse und Versorgungslage als Platzhalter für Version 0.5.4;
- Änderungszeit, Ursache und optionale Ereignisreferenz.

WK3 prüft Konsistenz und Persistenz dieser Werte, simuliert aber weder detaillierten Verbrauch noch Produktion,
Ersatzwesen oder belastbare Waffenwirkung. Unbekannte Werte bleiben optional. Synthetische Werte sind sichtbar als
`Fictional` markiert; realitätsnahe Kalibrierung folgt in Version 0.5.5.

### 5.3 Unterstellung und Umgliederung

Organisatorische Hierarchie und operative Unterstellung sind getrennt:

- die statische Definition sagt, zu welchem Verband eine Formation grundsätzlich gehört;
- die Session kann eine zeitweilige übergeordnete Formation setzen;
- jede Änderung erzeugt einen revisionierten Vorgang mit Zeit, Grund, altem und neuem Elternverband;
- eine Kampfgruppe ist eine dynamische Gruppierung stabiler Formations-IDs, keine Kopie ihrer Einheiten;
- Zyklen, doppelte Eltern und ein Unterstellen unter eigene Nachkommen werden abgelehnt.

## 6. Verbindung zur taktischen Gefechtsauflösung

WK3 implementiert noch keinen Kartenwechsel und kein Gefecht. Es definiert jedoch den verbindlichen Vertrag:

1. `FormationId` bezeichnet den persistenten strategischen Verband.
2. `StructureDefinitionId` beschreibt seinen Sollaufbau.
3. `TacticalTemplateId` nennt die vorhandene Gefechtsvorlage, ohne sie im Weltkartenmodul zu laden.
4. Personal- und Ausrüstungszustand begrenzen später die tatsächlich materialisierten Untereinheiten.
5. Ein Battle-Package trägt die Quell-Formation-ID und eine Ausgangsrevision.
6. Rückgaben werden als geprüfte Differenz gegen genau diese Revision angewendet.

Damit wird vorbereitet, dass ein geschwächtes Bataillon nach einem Gefecht derselbe Verband bleibt. Die konkrete
Materialisierung, Konfliktauflösung und Rückübernahme gehören zu Version 0.5.6.

## 7. Staatliche Steuerung und einfache KI

WK3 benötigt einen Akteurscontroller, aber noch keine Politik- oder Kriegs-KI:

- der menschliche Controller bestimmt Auswahl, Aufträge und Prioritäten;
- ein deterministischer technischer KI-Controller darf Verbände entlang vorhandener Routen zu vorgegebenen
  strategischen Zielen verlegen und Reserven zurückhalten;
- die KI darf keine diplomatischen Zustände ändern und keine Gefechte auslösen;
- `Observer` zeigt den Zustand ohne Befehlsrecht;
- `Inactive` hält Daten geladen, führt aber keine Planung aus;
- identischer Startzustand und Startwert müssen identische Aufträge und Ereignisse erzeugen.

Strategische Ziele sind zunächst Datenobjekte wie `HoldRegion`, `ProtectNode`, `MoveToNode`, `MaintainReserve` oder
`ConcentrateNearRegion`. Eroberung, Siegwertung und Operationsplanung bleiben späteren Phasen vorbehalten.

## 8. Import, Export und Prüfwerkzeuge

Vorgesehene Werkzeuge:

- Export von `organizations.json` in normalisierte Weltkarten-Strukturdefinitionen;
- Validator für IDs, Quellen, Hierarchie, Ebenenregeln, Standortreferenzen und taktische Template-Referenzen;
- Bericht über reale, abgeleitete, ungefähre, fiktive und unbekannte Felder;
- Baumansicht und textueller Dump einer kompletten Streitkraft;
- Vergleich zweier Paketrevisionen: Formation hinzugefügt/entfernt/umbenannt/umgegliedert, Struktur oder Standort
  geändert;
- Alias-/Migrationsprüfung für Paket- und Sessionversionen;
- Bericht über verwaiste Formationen, Zyklen, doppelte Eltern, fehlende Standorte und nicht auflösbare Templates;
- reproduzierbare Kennzahlen für Akteure, Ebenen, Gattungen, Personal- und Ausrüstungssummen;
- optionaler CSV-Export zur Prüfung, niemals als einzige maßgebliche Datenquelle.

Alle Importe laufen offline. Zur Laufzeit gibt es keine Abfrage externer Militär-, Karten- oder Nachrichtendienste.

## 9. Oberfläche

Die Weltkarte erhält neben der bestehenden Kartenauswahl:

- Akteursauswahl mit Steuerungsart, Hauptstadt, Führung, Datenstand und Datenstatus;
- Streitkräftebaum Teilstreitkraft → Division → Brigade → Bataillon;
- Filter nach Akteur, Teilstreitkraft, Gattung, Ebene, Aktiv-/Reservestatus und Einsatzbereitschaft;
- Suche nach stabiler Formation-ID, Name, Alias, Struktur-ID und Standort;
- Formationsdetail mit Soll/Ist, Hauptausrüstung, Ausbildung, Bereitschaft, Auftrag, Elternverband und Herkunft;
- Umschalten zwischen organisatorischer Hierarchie und operativer Unterstellung;
- Karte mit taktischen Zeichen nach Gattung und Ebene, LOD-abhängig zusammengefasst;
- Entwickleransicht für Quellenstatus, unbekannte Werte und Validierungsfehler.

Die Oberfläche erzeugt keine zweite Hierarchie. Baum und Karte lesen denselben Sessionzustand. Auswahl einer
Formation in einer Ansicht markiert sie in der anderen.

## 10. Persistenz und Migration

Die Session wird auf Format 4 oder die dann aktuelle nächste Version erweitert:

- Bindung an Kartenpaket und Streitkräftepaket jeweils mit ID und Revision;
- dynamische Akteurs-, Formations-, Unterstellungs- und Zielzustände;
- keine Duplizierung statischer Strukturdefinitionen oder Formationsmetadaten;
- transaktionales Laden: erst vollständig lesen, migrieren und validieren, dann den laufenden Zustand ersetzen;
- Migration der WK2-Session: jeder bisherige `FMilStrategicFormation`-Datensatz erhält eine explizite synthetische
  Definitionsreferenz; ID, Position, Auftrag, Zeit und Ereignisse bleiben erhalten;
- Paketrevisionen mit unbekannten oder mehrdeutigen ID-Änderungen werden abgelehnt statt still umgebogen.

Ein Spielstand gegen ein anderes Karten- oder Streitkräftepaket darf nur mit einer expliziten, vollständig
geprüften Migrationsabbildung geladen werden.

## 11. Leistung und Speicher

Budgets auf dem vorhandenen Entwicklungsrechner:

| Vorgang | Ziel |
|---|---:|
| Streitkräftepaket laden und validieren | unter 1 s |
| Akteurs-/Formationssuche im regionalen Paket | unter 5 ms |
| Hierarchiebaum für 2.000 Formationen aufbauen | unter 20 ms |
| strategischer Tick mit 500 bewegten Bataillonen | weiterhin unter 2 ms im Mittel |
| technische KI für zehn Akteure und 500 Bataillone | unter 2 ms im Mittel bei gestaffelter Planung |
| Session mit 500 Formationen speichern und laden | unter 1 s |
| zusätzlicher dynamischer WK3-Zustand | unter 20 MB bei 2.000 Formationen |

Keine Formation erhält einen Actor oder eigenen Unreal-Tick. Hierarchie, Suche, Steuerung und Bewegung laufen in
gebündelten Datenstrukturen. Statische Sollstrukturen werden referenziert und nicht je Formation kopiert.

## 12. Tests und Abnahme

Verbindliche automatische Prüfungen:

- Paket-/Quellenvalidator mit vollständiger Fehlerliste;
- stabile IDs, Aliasauflösung und Migration aus WK2-Sessionformat 3;
- azyklische Hierarchie, genau ein organisatorischer Elternverband, gültige Ebenenfolge;
- Export aus `organizations.json` reproduzierbar und idempotent;
- taktische Template-Referenzen vollständig oder ausdrücklich unbekannt;
- Soll-/Istwerte nicht negativ, Istwerte nicht über plausiblen Grenzwerten ohne Warnung;
- Reserve-, Mobilisierungs- und Unterstellungsänderungen mit Revision und Roundtrip;
- Staatsgebiet, Anspruch, Kontrolle und kontrollierte Infrastruktur bleiben getrennt;
- menschliche, KI-, Beobachter- und inaktive Steuerung erzwingen ihre Berechtigungen;
- deterministische KI bei identischem Startwert;
- gemeinsamer Auswahlzustand von Karte und Streitkräftebaum;
- 500er Lastfall und 2.000er Hierarchie-/Speicherlastfall;
- End-to-End-Test: Akteur wählen, Formation finden, verlegen, unterstellen, speichern, laden und unveränderte
  statische Pakete nachweisen;
- Build, vollständige `MilSim.`-Suite und dokumentierte Sichttest-Checkliste.

## 13. Meilensteine

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| **WK3-M1 Datenvertrag und Migration – umgesetzt 2026-11-02** | Streitkräftepaket, Quellen-/Qualitätsstatus, stabile IDs, Bindung an Kartenpaket, Sessionformat 4, WK2-Migration | synthetische Pakete laden; Fehler vollständig melden; WK2-Spielstand verlustfrei migrieren |
| **WK3-M2 Strategische Akteure – umgesetzt 2026-11-02** | Staat/Koalition/Übungsseite, Hauptstadt, Führung, Steuerungsart, Ziel- und Profilreferenzen, abgeleitete Infrastrukturkontrolle | zehn Pilotstaaten als Akteure; Kontrolle bleibt von Staatsgebiet getrennt |
| **WK3-M3 Gliederungsdefinitionen – umgesetzt 2026-11-02** | normalisierte Sollstrukturen, Teilstreitkraft/Gattung/Ebene, Export aus `organizations.json`, taktische Template-Referenzen | reproduzierbarer Export; Hierarchie- und Referenzvalidator grün |
| **WK3-M4 Persistente Streitkräftehierarchie – umgesetzt 2026-11-02** | tatsächliche Divisionen, Brigaden, Bataillone, Standorte, Eltern/Kinder, Aliase und Revisionsmodell | Baum ohne Zyklen; Karte und Hierarchie nutzen dieselben Formation-IDs |
| **WK3-M5 Personal, Ausrüstung und Reserve – umgesetzt 2026-11-02** | grober Soll-/Istzustand, Hauptausrüstung, Ausbildung, Einsatzbereitschaft, Aktiv/Reserve/Mobilisierung, zeitweilige Unterstellung | Zustandsänderungen und Roundtrip; fiktive/ungefähre Werte sichtbar |
| **WK3-M6 Bedienung und technischer Akteurscontroller – umgesetzt 2026-11-02** | Akteurs-/Streitkräfteansicht, Filter/Suche, taktische Zeichen, Berechtigungen, deterministische Zielverlegung durch KI | Human/AI/Observer/Inactive geprüft; keine Diplomatie- oder Gefechtsauslösung |
| **WK3-M7 Regionaler Staaten-/Streitkräfte-Slice – umgesetzt 2026-11-03** | zehn Staatsakteure, zwei ausdrücklich fiktive vollständige Übungsstreitkräfte, 50 Bedienverbände, 500er Tick, 2.000er Hierarchie, Persistenz und Dokumentation | End-to-End-Test; Budgets; vollständige `MilSim.`-Suite; Sichttest-Checkliste |

Jeder Meilenstein erhält einen eigenen lokalen Commit. Binäre Unreal-Assets werden nur verwendet, wenn eine
textbasierte oder skriptgenerierte Lösung sachlich ungeeignet ist; jede Binäränderung wird in
`docs/BINARY_CHANGES.md` mit Zeitpunkt, Werkzeug, Grund und Merge-Hinweis protokolliert.

### 13.1 Umsetzungsstand WK3-M1

`FMilStrategicForcePackage` liegt als eigenständiger, versionierter JSON-Datenvertrag im Modul
`MilSimWorldMap`. Er enthält Quellenmanifest, Qualitätsstatus, stabile Aliasregeln, strategische Akteure,
wiederverwendbare Gliederungsdefinitionen und dauerhafte Formationsdefinitionen. Der Validator sammelt Fehler
für Paket-/Kartenbindung, Quellen, IDs, Referenzen und zyklische oder inkonsistente Hierarchien vollständig ein.

`FMilWorldMapSession` verwendet Format 4 und referenziert Karten- und Streitkräftepaket jeweils mit ID und
Revision. Laufzeitformationen tragen eine explizite `StructureDefinitionId`; Spielstände aus Format 1 bis 3
werden vor der Validierung migriert. Der Format-3-Test belegt, dass ID, Weltzeit, Position, laufender Auftrag,
Segmentfortschritt und Ereignisse unverändert erhalten bleiben. Das synthetische Paket
`WK3_TestForces.json` ist ausdrücklich fiktiv und dient nur der automatischen technischen Abnahme. Build,
26/26 Weltkartentests und die vollständige reguläre `MilSim.`-Suite mit 147/147 Tests sind grün.

### 13.2 Umsetzungsstand WK3-M2

Die zehn Staaten des Mitteleuropa-Pilotpakets sind in `WK3_CentralEuropeForces.json` jeweils genau einem
`State`-Akteur mit stabiler ID, Hauptstadt, quellengebundener Führungsrolle, Zielprofilreferenz und den erlaubten
Steuerungsarten `Human`, `AI`, `Observer` und `Inactive` zugeordnet. Reale Amtsinhaber werden bewusst nicht
gespeichert; die Rollen sind aus dem gepinnten Kartenstand abgeleitete Metadaten.

`FMilStrategicActorState` hält Steuerungsart, aktives Zielprofil, Prioritäten und Änderungshinweis dynamisch in
Sessionformat 5. Kontrollierte Infrastruktur wird über die `ControllerStateId` der vorhandenen
`FMilInfrastructureStatus`-Datensätze ermittelt. Ein Kontrollwechsel verändert deshalb weder Staats-ID noch
Geometrie einer Verwaltungsregion. Nicht erlaubte Steuerungsarten, fehlende Akteurszustände und unpassende
Zielprofile werden beim Ändern beziehungsweise Laden abgelehnt.

### 13.3 Umsetzungsstand WK3-M3

`export_worldmap_force_structures.py` überführt alle 91 Einträge aus `organizations.json` deterministisch in
`FMilForceStructureDefinition`. Der Export erhält Anzeigename, Kurzname, Beschreibung, Gattung, Ebene,
Doktrinrolle, Kind-Slots und die stabile `TacticalTemplateId`. Für ältere, bereits vorhandene Assets, deren
Quellzeilen nur Katalogfelder enthalten, ergänzt eine getrennte textbasierte Override-Datei ausschließlich die
fehlende Ebene. Der SHA-256 der Eingabe steht im Quellenmanifest; `--check` prüft den versionierten Export
bytegenau und ohne Änderung von Unreal-Assets.

Das Strukturmodell kennt Trupp, Gruppe, Zug, Kompanie, Bataillon, Brigade und Division. Der Validator verlangt
eindeutige taktische Referenzen, vorhandene Kinder, positive Anzahlen, absteigende Ebenen und einen azyklischen
Graphen. Diese Unterstrukturen sind Sollgliederungen; direkt bewegte Weltkartenformationen bleiben regulär auf
Bataillonsebene oder höher.

### 13.4 Umsetzungsstand WK3-M4

Die textbasierte Quelle `worldmap_exercise_hierarchy.json` beschreibt zwei ausdrücklich fiktive Übungsseiten mit
je einer Division, zwei Brigaden und vier Bataillonen. Alle 14 Formationen besitzen stabile IDs, vorhandene
Kartenstandorte, Strukturreferenzen, Status, Aktivierungsdatum und Revision. Ein Beispielverband belegt
Umbenennung und Standortänderung über eine Revisionshistorie; eine alte ID wird ausschließlich über eine
explizite Aliasregel aufgelöst. Reale Ortsnamen dienen nur als vorhandene Kartenreferenz und behaupten keine reale
Stationierung.

Der Validator erzwingt gleiche Akteure innerhalb eines Baums, absteigende Formationsebenen, reziproke
Eltern-/Kindreferenzen, höchstens einen Elternverband, gültige Revisionen und einen azyklischen Graphen.
Sessionformat 6 kann die aktiven Formationen direkt aus dem Paket materialisieren; `Id` und
`FormationDefinitionId` bleiben identisch. Dadurch lesen Baum und Kartenansicht denselben Verband statt getrennte
Kopien zu erzeugen. Beide Exportwerkzeuge besitzen einen bytegenauen `--check`-Modus.
Build, 29/29 Weltkartentests und die vollständige reguläre Suite mit 150/150 Tests sind grün.

### 13.5 Umsetzungsstand WK3-M5

`FMilStrategicFormationCondition` hält den dynamischen groben Soll-/Istzustand: bekanntes oder ausdrücklich
unbekanntes Personal, Hauptausrüstung nach Kategorie, Ausbildung, Erfahrung, Moral, Einsatzbereitschaft,
Verfügbarkeitsstatus, frühesten Verfügbarkeitstermin und eine vorbereitende Logistikkapazitätsklasse. Jeder
Zustand trägt Qualitätsstatus, Revision, Änderungszeit und Grund. Unbekannte Werte bleiben unbekannt; der
Validator verhindert negative oder widersprüchliche Zahlen, Istwerte über Soll und Faktoren außerhalb 0 bis 1.

Die Session trennt `OperationalParentFormationId` vom statischen organisatorischen Elternverband. Änderungen
werden mit alter und neuer Unterstellung, Zeit, Grund und fortlaufender Revision protokolliert. Akteurswechsel,
Unterstellung unter gleiche oder niedrigere Ebenen, doppelte Eltern und Zyklen werden abgelehnt. Sessionformat 7
migriert ältere Spielstände mit einem gültigen, aber vollständig unbekannten Zustandsdatensatz, statt Werte zu
erfinden. Soll-/Istzustand, Reserve und Unterstellungsverlauf bestehen den validierten JSON-Roundtrip.
Build und 30/30 Weltkartentests sind grün; die vollständige reguläre Suite war beim unmittelbar vorherigen
WK3-M4-Abschluss mit 150/150 Tests grün.

### 13.6 Umsetzungsstand WK3-M6

Die Slate-Weltkartenansicht lädt die Formationen aus dem statischen Streitkräftepaket und bietet Akteurswechsel,
Formationssuche, Eltern-/Kindnavigation und gemeinsame Fokussierung über dieselbe stabile Formations-ID. Das
Kartensymbol zeigt einen neutralen taktischen Rahmen mit Ebenenmodifikator; das Detailfeld weist Akteur,
Steuerungsart, organisatorische und operative Unterstellung, Bereitschaft, Qualitätsstatus und Standort aus.

`IssueControlledMove` trennt Befehlsanforderung und Ausführung und akzeptiert nur aktive Formationen des gerade
als `Human` oder `AI` geführten Akteurs. Reserve, `Observer`, `Inactive` und fremde Steuerungsarten werden
abgewiesen. Der technische Akteurscontroller ordnet mit stabil sortierten Formationen, Zielen und explizitem Seed
höchstens die angeforderte Zahl tatsächlich routbarer Straßenverlegungen an. Er erzeugt nur als `AIOrder`
gekennzeichnete Ereignisse und besitzt keine Diplomatie- oder Gefechtslogik. Build und 7/7 gezielte WK3-Tests sind
grün; keine Binärassets wurden geändert.

### 13.7 Umsetzungsstand WK3-M7

Der deklarative Hierarchieausbau erzeugt reproduzierbar 50 bedienbare Formationen: je Übungsseite eine Division,
zwei Brigaden und 22 Bataillone. Zehn reale Pilotstaaten bleiben reine strategische Staatsakteure; die beiden
vollständigen Kräfte sind ausdrücklich fiktive Übungsseiten. Der Generator bindet seine Quelle per SHA-256 und
sein `--check`-Modus bestätigt die versionierte JSON-Ausgabe bytegenau.

Der End-to-End-Test wählt einen Akteur, löst eine alte Formations-ID auf, verlegt und unterstellt den Verband,
serialisiert den dynamischen Zustand und lädt ihn streng gegen unverändertes Karten- und Streitkräftepaket. Der
Spielstand enthält keine statischen Akteurs-, Struktur- oder Formationsdefinitionen. Ein ID-Index macht den
Hierarchieaufbau linear. Gemessen wurden 0,078 ms Suche, 0,452 ms für 2.000 Formationen, 0,144 ms je Tick mit 500
Formationen und 220,166 ms für den validierten 500er Session-Roundtrip (0,90 MB JSON). Build, 8/8 WK3-Tests und
die vollständige reguläre `MilSim.`-Suite mit 153/153 Tests sind grün. Die manuelle Abnahme steht in
`docs/WK3_M7_SIGHT_TEST.md`; keine Binärassets wurden geändert.

## 14. Nicht Bestandteil von WK3

- echte diplomatische Regeln, Bündnisse, Kriegserklärungen, Verträge oder Durchmarschrechte (Version 0.5.3);
- Produktion, Warenströme, Verbrauch, strategische Nachschubplanung und Reparaturnetze (Version 0.5.4);
- belastbar recherchierte Detailwerte aller realen Verbände und Waffensysteme (Version 0.5.5);
- Gefechtsauslösung, Battle-Package-Materialisierung und Rückübernahme von Verlusten (Version 0.5.6);
- taktische Simulation einzelner Soldaten oder Fahrzeuge auf der Weltkarte;
- vollständige reale Order of Battle aller zehn Pilotstaaten;
- Innenpolitik, Bevölkerung, Wirtschaft, Wahlen oder Geheimdienste;
- Online-Import oder automatische Aktualisierung realer Streitkräftedaten zur Laufzeit.

## 15. Risiken und Gegenmaßnahmen

| Risiko | Gegenmaßnahme |
|---|---|
| Weltkarte und Gefecht besitzen verschiedene Einheitenwahrheiten | stabile Formation-ID und expliziter Auflösungsvertrag; keine taktischen Kopien in der Session |
| statische Sollstrukturen blähen Spielstände auf | Paketreferenz statt Kopie; dynamischer Istzustand getrennt |
| reale Streitkräftedaten sind politisch oder zeitlich strittig | Quelle, Datum und Datenstatus je Objekt; Abschlussdemo ausdrücklich fiktiv |
| scheinpräzise Personal-/Ausrüstungswerte | optionale Werte und sichtbarer Qualitätsstatus; Kalibrierung erst 0.5.5 |
| Gefechtssystem-Abhängigkeiten gelangen ins Weltkartenmodul | JSON-Export und stabile Template-IDs; keine Asset- oder `UWorld`-Abhängigkeit |
| Umgliederungen zerstören Savegames | Aliase, revisionierte Elternwechsel und transaktionale Migration |
| 2.000 Formationen machen Baum und Karte langsam | flache Indizes, gecachte Kinderlisten, LOD und gebündelte Updates |
| Akteurs-KI greift 0.5.3/0.5.6 vor | nur Zielverlegung und Reservehaltung; keine Diplomatie und kein Kampf |
| kontrollierte Infrastruktur wird doppelt gespeichert | aus WK2-Sessionzustand ableiten; keine Besitzliste am Akteur |

## 16. Entscheidungen vor WK3-M1

Folgende Entscheidungen sollten vor der Umsetzung bestätigt werden:

1. **Technische Abschlusslage:** zwei ausdrücklich fiktive Übungsseiten mit vollständiger Streitkräftehierarchie
   (empfohlen) oder bereits reale Verbandsnamen für ausgewählte Staaten?
2. **Tiefe:** Division → Brigade → Bataillon auf der Weltkarte; Kompanien nur in der Strukturdefinition
   (empfohlen) oder selbständige Kompanien generell als Kartenobjekte?
3. **Pilotumfang:** alle zehn Staaten als Akteure, vollständige Streitkräfte nur für zwei Übungsseiten
   (empfohlen) oder für jeden Staat ein kleiner synthetischer Verband?
4. **Führung:** zunächst Rollen und optionale Namen (empfohlen) oder reale Amtsinhaber mit eigener Historie?
5. **KI:** deterministische Zielverlegung und Reservehaltung bereits in WK3-M6 (empfohlen) oder WK3 zunächst
   vollständig manuell?
6. **Werte:** grobe, klar fiktive Soll-/Istwerte für Personal und Hauptausrüstung (empfohlen) oder bis 0.5.5 nur
   unbekannte Felder und Struktur?

Ohne abweichende Entscheidung gelten die jeweils als empfohlen gekennzeichneten Varianten. Damit bleibt WK3 ein
technisch belastbarer Staaten-/Streitkräfte-Slice, ohne unbelegte reale Truppenlagen oder spätere Politik-,
Logistik- und Gefechtssysteme vorwegzunehmen.
