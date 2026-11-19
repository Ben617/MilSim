# ARCHITECTURE.md – Architekturübersicht

## Strategische Weltkarte (Branch `weltkarte`, WK-M1 bis WK-M9)

`MilSimWorldMap` ist ein eigenes Runtime-Modul für Geodaten, Projektion und Slate-Darstellung. Es hängt nur von
Core, CoreUObject, InputCore, Json, Slate und SlateCore ab und kennt weder `MilSimGame` noch Kampfsubsysteme.
`MilSimGame` hängt in dieser Richtung von `MilSimWorldMap` ab und bettet `SMilWorldMap` über `SMilWorldMenu` in
das bestehende Startmenü ein.

`FMilGeoCoordinate` speichert geografische Gradwerte. `FMilWorldMapRegion` beschreibt administrative Flächen,
nicht Spielkacheln. `FMilWorldMapDocument` prüft IDs und Koordinaten und führt Punkt-in-Region-Abfragen aus.
`MilSim::WorldMap::FViewTransform` hält Projektion, Kartenmittelpunkt und Zoom unabhängig vom gespeicherten
Geozustand. `SMilWorldMapView` zeichnet Grenzen ereignisgesteuert in Slate und verarbeitet Auswahl, Pan und Zoom.

Seit WK-M4 kommt die fiktive Testregion aus `Content/MilSim/WorldMap/WK_TestRegion.json`; der C++-Datensatz ist
nur Rückfall. `FMilWorldMapState`, `StateId`, `ParentRegionId` und `AdministrativeLevel` bilden eine geprüfte,
beliebig tiefe Verwaltungshierarchie. `FMilInfrastructureNode` und `FMilTransportLink` bilden seit WK-M5 den
strategischen Verkehrsgraphen. `FindRoute` sucht deterministisch je Verkehrsmittel über die Verbindungslängen,
ignoriert gesperrte Links und liefert stabile Knoten-IDs für Darstellung und spätere Bewegung.

WK-M6: `FMilFrontLine` ist eine freie geografische Polylinie mit zwei beteiligten Staaten, umkämpfter Breite und
Revision. `EvaluateControl` bestimmt aus dem nächsten Liniensegment Seite A, Seite B oder umkämpft. Fronten sind
keine Verwaltungsflächen und verändern `FMilWorldMapRegion` nicht.

WK-M7: `FMilWorldMapSession` hält ausschließlich den veränderlichen strategischen Zustand: Weltzeit, Fronten,
Verbände, Marschaufträge und Ereignisse. `FMilStrategicFormation` bewegt sich deterministisch entlang der Knoten-IDs
des Verkehrsgraphs. Frontkontakt erzeugt den Zustand `Blocked` und ein Ereignis; das Modul kennt weiterhin kein
Combat-System. `SMilWorldMapView` erhält eine Momentaufnahme der Session und zeichnet die Verbände ohne Actors.

WK-M8: `FJsonObjectConverter` serialisiert die Session in ein versioniertes JSON. Statische Kartenobjekte bleiben
im Karten-JSON und werden beim Laden zur Referenzprüfung verwendet. Erst ein vollständig deserialisierter und
validierter Kandidat ersetzt die laufende Session; unbekannte Formatversionen werden abgelehnt. `FDateTime`
verhindert Genauigkeitsverlust bei Zeitwerten. Schnellspielstände liegen bewusst unter `Saved/WorldMap`.

WK-M9: Der regionale Vertical Slice startet mit 50 Verbänden und mehreren parallelen Marschaufträgen. Er nutzt
keinen zusätzlichen Sonderpfad: Darstellung, Zeitschritt, Frontkontakt und Persistenz laufen über dieselben
Session-APIs wie die Einzeltests. Der Skalierungstest hält 500 Verbände im reinen Runtime-Datenmodell und misst
100 strategische Ticks gegen ein Budget von durchschnittlich 2 ms; Abschlussmessung WK-M9: `0,019 ms/Tick`.

WK2-M1: `FMilWorldMapDocument` ist Paketformat 2 und trägt Paket-ID, Revision, Referenzdatum und ein prüfbares
Quellenmanifest. `FMilGeoPolygon` bildet mehrere Außenringe und Innenringe ab; `Boundary` bleibt ausschließlich
als Migrationsfeld für alte WK-Pakete erhalten. Interne IDs können über explizite Aliase migriert werden.
`FMilWorldMapSession` Format 2 ist an Paket-ID und Revision gebunden, damit dynamischer Zustand nicht gegen eine
unpassende statische Karte geladen wird. Alte Paket-/Sessionversion 1 wird deterministisch hochgestuft.

WK2-M2: `Scripts/Python/import_worldmap_natural_earth.py` filtert fest gepinnte Natural-Earth-GeoJSON-Dateien
und erzeugt `Content/MilSim/WorldMap/WK2_CentralEurope.json` plus maschinenlesbaren Importbericht. Rohdaten
bleiben unter `Saved/` unversioniert. `FMilWorldMapSeaArea` verwendet dieselbe Multi-Polygon-Geometrie wie
Regionen. Die Slate-Karte lädt das Pilotpaket standardmäßig und zeichnet/selektiert Länder, Verwaltungsebene 1,
Inseln, Innenringe und Seegebiete; technische Vereinfachungssegmente sind keine Simulationsgebiete.

WK2-M3: `FMilRecognizedBoundary`, `FMilTerritorialClaim`, `FMilControlArea` und `FMilFrontLine` sind getrennte
Layer. Nur anerkannte Grenzlinien gehören zum statischen Paket; Anspruch und Kontrolle werden in die Session
kopiert und mit `FMilBoundaryRevision` historisiert. `MoveControlPoint` verändert ausschließlich die Sessionfläche,
niemals `FMilWorldMapRegion`. Das reale Pilotpaket enthält Natural-Earth-Referenzgrenzen, aber keine erfundenen
realen Ansprüche oder Fronten. Solche Überlagerungen liegen nur im klar fiktiven Testdatensatz.

WK2-M4: `FMilInfrastructureNode` trennt den geografischen Standort und seine Funktion vom späteren Verkehrsgraph.
Neben stabiler ID, Typ und Verwaltungsregion trägt jeder Knoten Quellen-ID, Quellobjekt-ID, Datenstand, Bedeutung
und Qualitätsstufe. Der Import ordnet Punktobjekte geometrisch der feinsten enthaltenen Verwaltungsregion zu;
der Validator lehnt fehlende oder nicht auflösbare Herkunft und Regionsbezüge ab. Natural-Earth-Orte, -Flughäfen
und -Häfen ergeben 249 reale Pilotknoten; Depots und Engstellentypen bleiben im Vertrag und im fiktiven Testpaket
prüfbar, ohne sie aus der Kartengrundlage zu erfinden.

WK2-M5: `FMilTransportLink` beschreibt eine gerichtete oder bidirektionale statische Kante mit Modus, Länge,
Geschwindigkeit, Kapazität/-klasse, Spurweite, Engstellen- und Quellenreferenz. `FMilInfrastructureStatus` liegt
dagegen ausschließlich in `FMilWorldMapSession`: Zustand, kontrollierende Seite, Restkapazität,
Wiederherstellungszeit, Änderungszeit und Ursache. Paketdaten werden bei Sperren oder Schäden nicht überschrieben.
`FMilRouteRequest`/`FMilRouteResult` kapseln multimodale, kapazitäts- und spurweitenabhängige Routen. Dijkstra
gewichtet Reisezeit und Zustandsaufschlag und löst Gleichstände über stabile IDs auf. Sessionformat 3 persistiert
nur dynamische Zustände. Der Pilotimport reduziert Natural-Earth-Straßen/-Bahnlinien auf strategische Korridore;
Wasserwege sind klar als technische Verbindungen benachbarter importierter Häfen dokumentiert.

WK2-M6: `FMilWorldMapSpatialIndex` ist ein ausschließlich zur Laufzeit aufgebautes Hilfsmittel. Er indiziert
statische und dynamische Kartenobjekte in technischen Zellen, wird weder gespeichert noch als Eigentums-,
Bewegungs- oder Regionsmodell verwendet. Abfragen liefern stabile, sortierte Objekt-IDs unabhängig von der
gewählten Zellgröße. `MilWorldMapTools` bündelt die drei zoomabhängigen Darstellungsstufen, Labelprioritäten,
reproduzierbare Sichtbarkeitskennzahlen, Suche nach stabiler ID/Quell-ID/Name, Paketvergleich und Prüfung des
JSON-Importberichts. `SMilWorldMapView` nutzt den Index nur für Culling und Auswahl; die Fachdaten bleiben
unverändert im Paket beziehungsweise in der Session.

WK2-M7: `FMilWorldMapSession::InitializeRegionalSlice` baut den bedienbaren regionalen Zustand ausschließlich
aus stabilen IDs und vorhandenen Kanten des geladenen Pilotpakets auf. Verbände werden deterministisch auf
verbundene Knoten verteilt; `IssuePilotOrders` wählt reproduzierbare, tatsächlich befahrbare Korridore. Der
fiktive Übungsanspruch, die Übungskontrolle und die freie Übungsfront liegen nur in der Session und sind als
fiktional markiert. `MoveFrontPoint` revisioniert Sessiongeometrie; das statische Paket bleibt unverändert.
Persistiert werden Paketbindung und dynamischer Zustand, nicht Regionen, anerkannte Grenzen oder Verkehrsgraph.

WK3-M1: `FMilStrategicForcePackage` ist der zweite statische, textbasierte Vertrag neben dem Kartenpaket. Er
enthält Quellen, Qualitätsstatus, Akteure, wiederverwendbare `FMilForceStructureDefinition`-Sollstrukturen,
`FMilStrategicFormationDefinition`-Hierarchien und ID-Aliase. Seine Validierung löst Karten-, Quellen-, Struktur-,
Akteurs-, Standort- und Eltern-/Kindreferenzen auf und meldet alle gefundenen Inkonsistenzen in einem Lauf.
`FMilWorldMapSession` Format 4 speichert nur die Paketbindung und den dynamischen Zustand; jede
`FMilStrategicFormation` referenziert eine Strukturdefinition. Beim Laden alter WK2-Sessions wird zunächst
transaktional migriert und danach gegen Karte und optional das konkrete Streitkräftepaket validiert. Das Modul
bleibt unabhängig von `MilSimGame`; taktische Vorlagen sind lediglich stabile Namen im Datensatz.

WK3-M2: `FMilStrategicActorDefinition` beschreibt staatliche, koalitionäre oder fiktive Übungsakteure mit
Hauptstadtknoten, Führungsrollen, Zielprofilreferenzen und erlaubten Steuerungsarten. Der veränderliche
`FMilStrategicActorState` liegt dagegen in Sessionformat 5. `SetActorControlMode` prüft die Berechtigung gegen die
statische Definition; `GetControlledInfrastructureIds` leitet Kontrolle aus den dynamischen
`FMilInfrastructureStatus`-Datensätzen ab. Dadurch bleibt tatsächliche Kontrolle technisch und fachlich von
anerkanntem Staatsgebiet und administrativer Geometrie getrennt.

WK3-M3: `Scripts/Python/export_worldmap_force_structures.py` liest die vorhandene textbasierte
`organizations.json` ohne Unreal-Editor und ersetzt ausschließlich den Strukturabschnitt des WK3-Pakets. Das
Quellenmanifest bindet den Eingabe-SHA-256; `--check` baut dasselbe JSON im Speicher erneut auf und vergleicht es
bytegenau. `FMilForceStructureDefinition` bildet Ebenen von Trupp bis Division, Gattung, Doktrinrolle,
Kind-Slots und die taktische Template-ID ab. Die Weltkarte lädt keine taktischen Assets. Der Paketvalidator prüft
eindeutige Referenzen, absteigende Ebenen und einen azyklischen Strukturgraphen.

WK3-M4: `FMilStrategicFormationDefinition` beschreibt die dauerhafte Identität mit Akteur, Struktur, Ebene,
Heimatknoten, Status, aktuellem Revisionsstand und quellengebundener Historie. Eltern und geordnete Kinder liegen
im selben Paket und werden reziprok, akteursgleich, ebenengerecht und azyklisch validiert.
`BuildFormationHierarchy` liefert die stabile Baumreihenfolge; `InitializeFormationsFromPackage` materialisiert
dieselben IDs als dynamische Sessionformationen. Sessionformat 6 speichert zusätzlich `FormationDefinitionId` und
`ActorId`, ohne den statischen Baum zu duplizieren. Alte Sessions bleiben über den Legacy-Migrationspfad ohne
erfundene Zuordnung ladbar.

WK3-M5: `FMilStrategicFormationCondition` ist der dynamische, revisionierte Grobzustand einer Formation. Personal
und Ausrüstung unterscheiden unbekannte Werte explizit von Null; bekannte Mengen folgen Soll ≥ vorhanden ≥
einsatzfähig und werden zusammen mit Bereitschaftsfaktoren, Reserve-/Mobilisierungsstatus, Qualitätsklasse und
Änderungsgrund validiert. `OperationalParentFormationId` überschreibt bei Bedarf nur die operative Sicht auf den
Elternverband. `FMilStrategicSubordinationChange` historisiert diese Änderung, während die statische
Organisationshierarchie unverändert bleibt. Sessionformat 7 migriert ältere Zustände ohne erfundene Werte.

WK3-M6: Die Oberfläche hält Auswahl ausschließlich als `FormationId`; Suche, Hierarchie und Kartenfokus lösen
dieselbe statische Definition beziehungsweise dynamische Sessionformation auf. `IssueControlledMove` ist die
Berechtigungsgrenze vor `IssueMove`: Steuerungsmodus, Akteurszustand und Verfügbarkeit werden geprüft, ohne UI-
Objektzeiger in die Simulation zu tragen. `IssueTechnicalActorOrders` ist ein deterministischer, seedbarer
Controller für routierbare Zielverlegungen. Er kennt weder Diplomatie noch Gefechtsauslösung und bleibt damit ein
technischer Akteurscontroller statt einer Politik- oder Kriegs-KI.

WK3-M7: `worldmap_exercise_hierarchy.json` bleibt die kleine, prüfbare Basis und deklariert zusätzlich den
regionalen Ausbau. Das Exportwerkzeug materialisiert daraus 50 fiktive Formationsdefinitionen und aktualisiert
Eltern-/Kindreferenzen deterministisch. `BuildFormationHierarchy` baut pro Aufruf einen ID-Index und traversiert
anschließend die geordneten Kind-IDs in O(n), wodurch auch 2.000 Formationen innerhalb des UI-Budgets bleiben.
Die Session persistiert weiterhin nur veränderlichen Zustand und Paketbindung; statische Akteure, Sollstrukturen
und Formationsdefinitionen bleiben im versionierten Streitkräftepaket.

WK4-M1: `FMilStrategicPoliticsPackage` ist der dritte statische Weltkartenvertrag neben Karten- und
Streitkräftepaket. Er referenziert Akteure ausschließlich über deren WK3-ID und enthält Beziehungsausgangslagen,
Vertragsvorlagen und politische Zielprofile. Sessionformat 8 hält dagegen die veränderlichen Beziehungen,
Verträge, Ziele und Ereignisse. Der strenge Ladepfad bindet alle drei Pakete; die Format-7-Migration erzeugt
ausdrücklich unbekannte, fiktive Ausgangsbeziehungen statt vermeintlich realer politischer Tatsachen.

WK4-M2: Die Slate-Weltkarte besitzt einen expliziten Drei-Spalten-Vertrag: `Politics` und `Military` im linken
Arbeitsdock, die Karte flexibel in der Mitte und ausschließlich Darstellungs-Overlays rechts. Overlay-Schalter
ändern nur booleschen View-Zustand im `SMilWorldMapView`; sie erhalten keinen veränderlichen Sessionzugriff.
`ResolveActorForSelection` vereinheitlicht Formations-, Regions- und Infrastrukturwahl für beide linken Bereiche.

WK4-M3: `FMilWorldMapSession::UpdateDiplomaticRelation` ist die einzige Mutationsgrenze für bilaterale
Beziehungen. Sie prüft Akteursbeteiligung, tatsächlichen `Human`-/`AI`-Modus, Wertebereiche, Ursache und den für
M3 begrenzten Zustandsautomaten. Der aktuelle Matrixeintrag und die append-only
`FMilDiplomaticRelationChange`-Historie werden atomar revisioniert. Die strenge Validierung rekonstruiert den
Eintrag aus Paket-Seed und Historie. `SMilWorldMapView` erhält nur Kopien von Akteursabbildung und
Beziehungsmatrix; Beziehung und Spannung sind reine abgeleitete Konturoverlays auf vorhandenen Regionen.

WK4-M4: `FMilDiplomaticAgreementState` hält nur dynamische Vertragsinstanzen und referenziert weiterhin die
statische Paketvorlage. `FMilStrategicAccessClause` beschreibt gewährenden/berechtigten Akteur und räumlich-
technischen Umfang. `CanActorAccessInfrastructure` löst den Controller aus dem Session-Infrastrukturzustand auf
und prüft anschließend aktive Klauseln; anerkannte Staats- oder Regionszugehörigkeit gewährt allein keinen
Zugriff. Vertragsänderungen werden separat in `FMilDiplomaticAgreementChange` revisioniert.

WK4-M5: `FMilDiplomaticProposal` trennt Verhandlung und wirksamen Vertrag. `CreateDiplomaticProposal` erzeugt
nur ein fristgebundenes Angebot; `RespondDiplomaticProposal` materialisiert bei Annahme über dieselbe M4-
Vertragsgrenze eine Instanz. `FMilPoliticalGoalState` hält revisionierte Akteursabsichten. Alle Mutationen und
Zeitabläufe hängen unveränderliche `FMilPoliticalEvent`-Einträge an; die UI liest Ziele, Angebote und Ereignisse,
besitzt aber keinen direkten Array-Schreibzugriff.

WK4-M6: Formale Eskalation ist nicht numerisch abgeleitet. `DeclareWar` prüft Steuerungsrecht, aktuellen
Beziehungszustand und aktive Schutzverträge. Waffenstillstand und Frieden werden nur als Wirkung angenommener
passender Angebote angewandt. `ApplyFormalTransition` revisioniert Matrix und Historie atomar und verknüpft den
Änderungseintrag mit einem `FMilPoliticalEvent`; der Validator prüft diese Kette. Kein politischer Befehl ruft
Weltkartenbewegung, Frontänderung oder ein taktisches Gefechtssystem auf.

WK4-M7: Planung (`PlanPoliticalAIDecision`) ist von Ausführung (`RunPoliticalAI`) getrennt. Die Planung liest
nur Session und statische Pakete, sortiert Kandidaten stabil und speichert benannte `FMilPoliticalAIFactor`-
Beiträge. Die Ausführung ruft dieselben Angebots-, Antworts- und Beziehungsbefehle wie Humanaktionen auf.
`NextPoliticalPlanningAt` staffelt Akteure deterministisch; es gibt weder Actor-Ticks noch einen versteckten
Kriegspfad. Persistierte Entscheidungen bilden die technische Erklärungs- und Reproduzierbarkeitsgrenze.

WK4-M8: `FMilWorldMapSession::InitializeRegionalPoliticalSlice` ist die gemeinsame Kompositionsgrenze für
Anwendung und End-to-End-Test. Der Initialisierer baut keinen zweiten Politikpfad, sondern ruft nacheinander die
geprüften M3- bis M7-Befehle auf. Damit bleiben Autorisierung, Revisionen und Ereignisse auch im Beispielszenario
identisch zur Laufzeitlogik. Der Session-Roundtrip enthält ausschließlich dynamische Instanzen; die statischen
Beziehungs-Seeds, Vertragsvorlagen und Zielprofile bleiben in ihren Paketen. Die Abnahme misst Paketladen,
Matrix, Overlayableitung, Zugriff, KI-Zyklus und einen Lastfall mit 1.000 zusätzlichen Verträgen.

WK5-M1: `FMilStrategicLogisticsPackage` ist der vierte statische Weltkartenvertrag. Er bindet Karte und
Streitkräftepaket und enthält Ressourcen, fiktive Logistikprofile sowie Lager-/Formationsseeds. Strategische
Mengen sind `int64` in der kleinsten definierten Einheit; eine optionale taktische Tag-ID bleibt eine reine
Referenz. Sessionformat 9 speichert nur Paket-ID und Revision. Die Format-8-Migration bindet bei vorhandenem
Paket, materialisiert aber noch keinen dynamischen Bestand. Der strenge Vier-Paket-Ladepfad bleibt
transaktional und hält `MilSimWorldMap` unabhängig von taktischen Assets und `MilSimGame`.

WK5-M2: `FMilStrategicResourceInventoryState` trennt Gesamt- und reservierte Menge. Lager binden Inventar an
Knoten und Eigentümer, Formationsinventare an die stabile Formation. Reservierung, Freigabe, Transfer und
Korrektur sind autorisierte Sessionbefehle. `FMilStrategicResourceTransaction` hält Vorher/Nachher,
Containerrevision, Akteur, Zeit und Grund; Transferpaare teilen eine stabile Gegenkonto-ID. Der Validator spielt
die Historie ab dem Paket-Seed vollständig nach und vergleicht sie mit dem aktuellen Zustand.

WK5-M3: `FMilStrategicSupplyDemandState` und die abgeleiteten Felder am Formationsversorgungszustand bilden
Mangel, Sollauffüllung, logistische Bereitschaft und Stundenreichweite ab. `AdvanceHours` besitzt einen
logistikfähigen, in höchstens einstündige Schritte zerlegten Pfad, der Verbrauch ausschließlich über
`FMilStrategicResourceTransaction` bucht. Der kontrollierte Marsch berechnet den Treibstoff aus Routenlänge,
Fahrzeit und Profil, reserviert ihn atomar vor `IssueMove`, verbraucht aus dieser Reservierung und gibt den Rest
bei Ende oder Blockade frei. Die Simulation bleibt im Sessionmodell; Slate zeigt nur den abgeleiteten Zustand.

WK5-M4: `FMilStrategicCapacityProfile` übersetzt Kartenkapazität je Modus in Masse/Volumen;
`FMilStrategicTransportPoolState` bildet die akteursgebundene zweite Kapazitätsgrenze. Eine
`FMilStrategicCapacityReservation` bindet genau eine Kante und einen Pool in einem einstündigen Fenster.
`PlanLogisticsRoute` verwendet den bestehenden Verkehrsgraphen, filtert ihn aber vorher gegen aktuellen
Infrastrukturzustand und `CanActorAccessInfrastructure`; Legs persistieren Modus, Pool und Zeit. Batchvergabe
sortiert Priorität absteigend, danach Anforderungszeit und stabile ID. Sessionformat 10 materialisiert Pools aus
Paket-Seeds, ohne Aufträge oder Reservierungen rückwirkend zu erfinden.

WK5-M5: `FMilStrategicSupplyOrder` ist der autorisierte Lieferwunsch; `FMilStrategicShipmentState` hält Route,
Fortschritt und ein eigenes Ladungsinventar. Abfahrt und Lieferung sind Gegenbuchungen zwischen Quelle,
Transport und Ziel. Verluste verwenden einen eigenen Transaktionstyp und bleiben damit von Verbrauch und
Korrektur unterscheidbar. `FMilStrategicLogisticsDisruption` verändert Kapazität oder Ladung zeitbezogen;
Umleitung ersetzt Kapazitätsreservierungen atomar, während eine erfolglose Suche Ladung und Fortschritt in
`Suspended` erhält. Sessionformat 11 migriert Format 10 ohne Transportinstanzen zu erfinden.

WK5-M6: `FMilStrategicLogisticsSiteDefinition` und `FMilStrategicProductionRecipe` bleiben statische Bestandteile
des Logistikpakets. `FMilStrategicProductionOrder` persistiert ausschließlich Chargenzahl, Reservierung und
Fortschritt. Eingänge werden pro Zyklus reserviert und als Verbrauch gebucht; Ausgänge verwenden den eigenen
Transaktionstyp `Production`, sodass der Bilanzvalidator keine Gratisressource mit einer Korrektur verwechselt.
`FMilStrategicRestorationTask` bindet Standort, Lager und Infrastrukturstatus. Jede Arbeitsstunde reserviert und
verbraucht die statisch definierten Reparaturmaterialien, bevor `SetInfrastructureCondition` die Kapazität
erhöht. Sessionformat 12 erhält M5-Zustände und erzeugt keine Aufträge rückwirkend.

WK5-M7: `PlanLogisticsAIDecision` ist eine reine, deterministische Planung über Session und vier statische
Pakete. Liefer-, Produktions- und Reparaturkandidaten tragen benannte Wertungsfaktoren und werden nach
Ausführbarkeit, Wert und stabiler Kennung sortiert. `RunLogisticsAI` persistiert jede Entscheidung und ruft für
die Ausführung ausschließlich `CreateSupplyOrder`, `CreateProductionOrder` oder `CreateRestorationTask` auf.
Der sechs-stündige Planzeitpunkt liegt je Akteur im Sessionzustand; Format 13 erfindet bei der Migration keine
Entscheidung. Slate kopiert nur View-Daten: Politik, Militär und Logistik stehen links, sämtliche Kartenoverlays
rechts. Overlay-Schalter und Auswahltexte besitzen keine eigene Simulationsautorität.

WK5-M8: `InitializeRegionalLogisticsSlice` ist die gemeinsame Kompositionsgrenze für Politik und Logistik im
regionalen Abschluss-Slice. Er ruft ausschließlich öffentliche Befehle für Transitvertrag, Versorgung,
Produktion, Reparatur und Störung auf. Format 14 ergänzt fehlende Controller realer Verkehrsverbindungen aus
dem Staat des Startknotens. Ressourcenbuchungen bleiben im Arbeitsspeicher typisierte Strukturen, werden im
Session-JSON aber als kompakte positionale Zeilen exportiert und vor Migration/Validierung verlustfrei wieder
importiert; alte objektbasierte Historien bleiben ladbar. `AdvanceShipments` sortiert stabile Arrayindizes und
baut die Auftragszuordnung einmal je Schritt auf, statt für jeden Transport linear zu suchen.

WK6-M1: `FMilStrategicUnitValuesPackage` bildet als fünftes statisches Paket die versionsgebundene Grenze für
militärische Einheitenwerte. Es referenziert Karte, Streitkräfte und Logistik, während
`FMilStrategicFactMetadata` Quelle, Stichtag, Qualitätsstatus und eine optionale bekannte Bandbreite beschreibt.
`FMilWorldMapSession` Format 15 hält ausschließlich Paket-ID und Revision; Format 14 bleibt ohne Erfindung neuer
Werte migrierbar. Laden mit dem fünften Paket prüft dessen Bindung zusätzlich zu allen WK1–WK5-Invarianten.

WK6-M2: `FMilStrategicPersonnelCategoryState` hält den revisionierten Istzustand einer datengetriebenen
Personalkategorie; `FMilStrategicPersonnelChange` protokolliert vorherigen und neuen Zustand samt Autorität,
Zeitpunkt und Grund. `InitializePersonnelFromPackage` materialisiert ausschließlich ausdrückliche Seeds und lässt
alle anderen Verbände unbekannt. `UpdatePersonnelCategory` prüft Eigentümer, Steuerungsart, erwartete Revision
und Zählerinvarianten. `BuildPersonnelAggregate` unterscheidet Auswahl und Blattnachkommen, berücksichtigt die
effektive Unterstellung und verhindert so die Doppelzählung von Eltern- und Kindverbänden. Format 15 bleibt
bestehen; die Paketrevision M1 wird explizit auf M2 angehoben.

WK6-M3: `FMilStrategicEquipmentSystemDefinition` trennt datengetriebene Variante und Kategorie von
`FMilStrategicEquipmentSystemState` in der Session. Der Istbestand ist disjunkt in einsatzbereit, beschädigt, in
Instandsetzung und auf Teile wartend aufgeteilt; deren Summe muss `Present` entsprechen. Soll und angeforderter
Ersatz bleiben getrennt. `FMilStrategicEquipmentChange` bildet eine autorisierte, optimistisch revisionierte
append-only Kette. `InitializeEquipmentFromPackage` materialisiert nur ausdrückliche Seeds; die frühere
`FMilStrategicEquipmentState`-Kategorieansicht wird daraus abgeleitet und ist kein zweiter Bestand. M1- und
M2-Paketrevision sind explizit mit M3 kompatibel.

WK6-M4: `FMilStrategicCapabilityContribution` liegt ausschließlich in den statischen Personal- und
Systemdefinitionen. `FMilWorldMapSession::DeriveCapabilities` liest den revisionierten Istzustand und erzeugt
einen transienten `FMilStrategicCapabilityResult`: elf fest geordnete, auf 0–100 begrenzte Dimensionen plus
stabil sortierte Erklärfaktoren. Personal zählt als einsetzbare Kräfte je dokumentierter Bezugsgröße,
Ausrüstung ausschließlich als operative Systeme. Unbekannte Eingaben setzen `bComplete=false` und erzeugen
keinen Nullbeitrag. Rohwert und Begrenzungsstatus bleiben sichtbar. Das Ergebnis ist weder `SaveGame`-Zustand
noch Bestandteil der Session-Serialisierung; M1 bis M3 bleiben als kompatible Paketrevisionen ladbar.

WK6-M5: `FMilStrategicReadinessBaseState` hält nur Ausbildung, Erfahrung, Moral und Zusammenhalt mit eigener
Revision; `FMilStrategicReadinessChange` macht Änderungen rekonstruierbar. Personal-, Ausrüstungs-, Logistik-
und Führungsfaktor werden aus dem aktuellen Zustand abgeleitet. `ReadinessFactorDefinitions` legt Gewicht,
Referenz und betroffene Dimensionen datengetrieben fest. `DeriveReadiness` liefert Teilwert, Vollständigkeit,
acht Erklärfaktoren und dimensionsbezogene Modifikatoren transient; keine abgeleitete Bereitschaft wird als
zweite Wahrheit gespeichert.

WK6-M6: `MilStrategicUnitValueOperations.cpp` kapselt Personalersatz, Systemersatz und Reparatur als atomare
Kopie-Commit-Vorgänge. Erst nach erfolgreichem Ressourcenverbrauch und erfolgreicher revisionierter
Zustandsänderung ersetzt die Arbeitskopie die Session. `FMilStrategicUnitValueOperation` speichert eine stabile
externe ID und lehnt Wiederholungen ab. Ersatz- und Reparaturressourcen sowie Reparaturmenge sind Teil der
statischen Definition; der Kern enthält keine Systemsonderwerte.

WK6-M7: `FMilWorldMapWorkspaceLayout` erzeugt Detail-, Vergleichs- und fünf normierte Overlay-View-Models rein
aus Session, Logistik- und Einheitenwertepaket. Das linke Militärdock enthält Einheitenwerte; die rechte
Overlayleiste bleibt die einzige Schaltflächebene für Kartenfärbungen. `SMilWorldMapView` erhält nur eine
Overlay-ID und abgeleitete Werte je Formation. View-Ableitungen sind `const` und verändern die Session nicht.

WK6-M8: Das Einheitenwertepaket enthält für jede der 50 Formationen des regionalen Slices ausdrückliche
Personal-, System- und Bereitschafts-Seeds. `extend_worldmap_unit_values_m8.py` erzeugt fehlende Seeds
deterministisch aus dem WK3-Paket und bewahrt die handgepflegten Piloteinträge. Die Blattaggregation baut pro
Aufruf einen Definitions-Elternindex und Kindlisten auf; dadurch bleibt die Traversierung linear und vermeidet
die frühere quadratische Suche. Statische Paketdaten bleiben außerhalb der Session, die nur den dynamischen
Istzustand und seine Historien persistiert.

WK7-M1: `FMilStrategicOperationsPackage` ist das sechste statische Paket und bindet Karte, Streitkräfte,
Politik, Logistik und Einheitenwerte über ID und kompatible Revision. Es hält ausschließlich Regeln und
Kataloge: neun Auftragstypen, Gefechtskartenreferenzen, drei Auflösungsverträge sowie Front- und
Kontaktschwellen. `FMilWorldMapSession` Format 16 speichert nur seine Paketbindung und dynamische Datensätze für
Frontabschnitte, Zuweisungen, Aufträge, Gefechte, Battle-Packages und Berichte. Die Format-15-Migration erhält
die vorhandenen freien Front- und Kontrollgeometrien, erzeugt aber keinen dieser neuen operativen Zustände.
Damit bleibt das Operationspaket ohne `UWorld` und ohne Laden einer `.umap` streng per JSON testbar.

WK7-M2: `MilStrategicFronts.cpp` bildet `FMilStrategicFrontSection` ausschließlich als Entfernungsintervall
entlang einer freien `FMilFrontLine`. Region, Infrastrukturknoten und Verkehrswege sind räumlich abgeleitete
Referenzen; kein Polygon, Hexfeld oder persistentes Abtastraster wird erzeugt. Bei Neuberechnung ordnet maximale
Intervallüberlappung alte und neue Abschnitte deterministisch zu. Dadurch bleiben IDs bei kleinen
Frontverschiebungen stabil, während `FMilStrategicFrontSectionRevision` Split, Merge, Änderung und Entfernung
append-only festhält. Neue Abschnitte und Revisionen werden erst nach erfolgreicher Verarbeitung aller Fronten
gemeinsam übernommen.

Politische Grenzen, administrative Grenzen und die ab WK-M6 geplante tatsächliche Kontrolle bleiben getrennte
Datenebenen. Binäränderungen werden in `docs/BINARY_CHANGES.md` protokolliert.

Stand: **Phase 3 abgeschlossen** (Tags `phase-1`, `phase-2`, `phase-3`). Wird mit jedem Meilenstein fortgeschrieben.
Übergabe/Projektstand: `docs/STATUS.md`. Grobplanung der Phasen 3–7: `docs/ROADMAP.md`.
Multiplayer-Vorbereitung: siehe `docs/MULTIPLAYER.md`. Editor-Einrichtung: `docs/EDITOR_SETUP.md`.

## Module

| Modul | Typ | Abhängigkeiten | Inhalt |
|---|---|---|---|
| `MilSimCore` | Runtime | Core, CoreUObject, Engine, GameplayTags | Reine Simulationsdaten und -logik: IDs, Definitionen, Hierarchiemodell, Befehlstypen, Validierung. `Engine` nur für `UPrimaryDataAsset` (GameplayTags hängt ohnehin öffentlich davon ab). **Regel:** keine `UWorld`, keine Actors, keine Komponenten – ohne Welt testbar. |
| `MilSimWorldMap` | Runtime | Core, CoreUObject, InputCore, Json, JsonUtilities, Slate, SlateCore | Strategische Geodaten, Verwaltungshierarchie, Infrastruktur- und Verkehrsgraph, Fronten, strategische Verbände/Weltzeit, JSON-Persistenz, Projektion und Kartenoberfläche; keine Gefechtsabhängigkeit. |
| `MilSimGame` | Runtime (primäres Spielmodul) | Engine, InputCore, EnhancedInput, GameplayTags, DeveloperSettings, NavigationSystem, MilSimCore; privat Slate, SlateCore | Welt-Subsysteme, Darstellung (Actors), Kamera, Eingabe, Auswahl, Befehle, Bewegung, Debug-UI. |
| `MilSimEditor` | Editor | UnrealEd, NavigationSystem | Editor-Hilfen für Python-Skripte (`UMilSimEditorLibrary`, z. B. NavMeshBoundsVolume mit Brush anlegen). |
| `MilSimTests` | Editor | MilSimCore, MilSimGame, UnrealEd, NavigationSystem | Automation-Tests unter `MilSim.*`, inkl. PIE-Integrationstest. |

## Log-Kategorien

Definiert in `MilSimCore/Public/MilSimLog.h`: `LogMilSim`, `LogMilSimOrg`, `LogMilSimCommand`, `LogMilSimMovement`, `LogMilSimSelection`.

## Kern-Datenmodell (M1, `MilSimCore`)

| Datei | Inhalt |
|---|---|
| `MilIds.h` | `FMilUnitId`, `FMilOrgId`, `FMilCommandId` (uint32, 0 = ungültig, nie wiederverwendet), `FMilIdAllocator` |
| `MilGameplayTags.h/.cpp` | Native Tags nur für im Code ausgewertete Werte: `MilSim.Command.{Move,MoveFast,Stop}`, `MilSim.UnitState.{Idle,Moving}`, Wurzeln `MilSim.Echelon`, `MilSim.Faction` |
| `Config/DefaultGameplayTags.ini` | Datengetriebene Tags: `MilSim.Echelon.*` (Soldier … Army), `MilSim.Faction.*`, `MilSim.UnitCategory.*`, `MilSim.Role.*`, `MilSim.OrgStatus.*` |
| `MilUnitData.h` | Laufzeitzustand als flache Structs = spätere Mass-Fragmente: `FMilUnitIdentity`, `FMilUnitTransform`, `FMilUnitMovement`, `FMilUnitOrderState` |
| `MilUnitDefinition.h` | `UMilUnitDefinition` (PrimaryDataAsset) mit `FMilUnitStats` (= späteres Const-Shared-Fragment) |
| `MilEchelonDefinition.h` | `UMilEchelonDefinition`: Ebenen-Tag, Name, Rang, erlaubte Unterebenen → `BuildRules()` |
| `MilOrgTemplate.h` | `UMilOrgTemplate`: Ebene, Einheiten-Slots (Definition, Rolle, Anzahl, Befehlshaber), Unterverbände (Template, Anzahl) |
| `MilOrganizationModel.h` | `FMilOrganizationModel`: Baum aus `FMilOrgNode`, Zyklusschutz, Ebenenregeln, Einheit in max. einer Organisation, Befehlshaber immer im eigenen Teilbaum, stabile Reihenfolge |
| `MilOrgInstantiation.h` | `MilSim::InstantiateOrgTemplate()`: rekursiver Aufbau aus Template; Einheitenerzeugung per Callback (entkoppelt vom Einheiten-Subsystem), Tiefenschutz gegen zyklische Templates |

Primary-Asset-Typen: `MilUnitDefinition`, `MilEchelonDefinition`, `MilOrgTemplate` (im Asset Manager registriert, `DefaultGame.ini`, Verzeichnis `/Game/MilSim/Data`).

`MilUnitStore.h` (M2): `FMilUnitStore` – parallele dichte Arrays (Identity, Transform, Movement, OrderState, Path, Stats), ID→Index-Map, Entfernen per Swap (nur IDs stabil). Basis für gebündelte Systeme und späteren Mass-Umstieg.

## Welt-Systeme (M2, `MilSimGame`)

```
AMilScenarioSpawner (Karte, BeginPlay, nur Authority)
        │ SpawnFromTemplate
        ▼
UMilOrganizationSubsystem ── FMilOrganizationModel (Hierarchie)
        │ CreateUnit (Callback aus InstantiateOrgTemplate)
        ▼
UMilUnitSubsystem ── FMilUnitStore (einzige Wahrheit über Einheitenzustand)
        │ OnUnitCreated / OnUnitRemoved
        ▼
UMilRepresentationSubsystem (Tickable) ── AMilUnitRepresentationActor (Platzhalter, kein Tick)
        überträgt Transforms gebündelt 1×/Frame
```

| Klasse | Aufgabe |
|---|---|
| `UMilSimSettings` | DeveloperSettings (DefaultGame.ini): Ebenendefinitionen, Darstellungsklasse, Fraktionsfarben |
| `UMilUnitSubsystem` | WorldSubsystem, besitzt `FMilUnitStore`, Delegates für Erzeugen/Entfernen |
| `UMilOrganizationSubsystem` | WorldSubsystem, besitzt Hierarchie, lädt Ebenenregeln, erzeugt Verbände (Phase 1: Rasteraufstellung), Konsole `MilSim.Debug.DumpOrgs` |
| `UMilRepresentationSubsystem` | Erzeugt/entfernt Darstellungs-Actors (transient), schreibt Transforms nur bei Änderung. Ansatzpunkt für Darstellungs-LOD in Phase 3 |
| `AMilUnitRepresentationActor` | Zylinder (Platzhalter) in Fraktionsfarbe, nur Visibility-Trace-Kollision, kennt nur seine `FMilUnitId` |
| `AMilScenarioSpawner` | Platzierbarer Startpunkt: Template, Fraktion, Abstand |
| `AMilGameMode` | Standard-GameMode: `AMilRtsCameraPawn` + `AMilPlayerController` |

## Steuerung (M3, `MilSimGame`)

| Klasse | Aufgabe |
|---|---|
| `UMilInputSet` | Input Actions + Mapping Context, zur Laufzeit in C++ aufgebaut (Entscheidung: Mapping-Context-API in 5.7 geändert → C++ compilergeprüft statt Python-Assets; später durch Assets für Tastenbelegung ersetzbar) |
| `AMilPlayerController` | Maus sichtbar, GameAndUI, bindet Aktionen; verändert keinen Weltzustand |
| `AMilRtsCameraPawn` | Fokuspunkt am Boden (WorldStatic-Trace), Federarm mit Neigung/Zoom; Eingaben werden gesammelt und einmal pro Frame angewendet |
| `MilRtsCameraMath.h` | Reine Kamera-Mathematik (Zoom, Schwenkrichtung, Rand-Scrollen, Grenzen), getestet |

## Auswahl (M4)

| Klasse | Aufgabe |
|---|---|
| `MilSelection.h` (Core) | `FMilSelectionSet` (eindeutig, stabile Reihenfolge, Modi Replace/Add/Remove), Bildschirm-Hilfsfunktionen (Rechteck, Klick vs. Rahmen, Treffer im Rechteck, nächster Kandidat) |
| `UMilSelectionComponent` | Am PlayerController. Klick: Visibility-Trace auf Darstellung → ID, sonst nächste **projizierte Simulationsposition** in Toleranz. Rahmen: projiziert Simulationspositionen (nicht Actors), nur eigene Fraktion. Entfernt gelöschte Einheiten automatisch. Delegate `OnSelectionChanged` |
| `AMilHUD` | Canvas: Auswahlrahmen, Eckwinkel um ausgewählte Einheiten, Zähler (Platzhalter-Optik) |
| `UMilSimSettings::DefaultPlayerFaction` | Fraktion des lokalen Spielers (Phase 1: Blau) |

Auswahl ist reiner lokaler Zustand und wird nicht repliziert; Befehle übertragen später nur IDs.

## Kontrollgruppen (M5)

| Klasse | Aufgabe |
|---|---|
| `MilControlGroups.h` (Core) | `FMilControlGroups` (10 Gruppen, Einheit darf in mehreren Gruppen sein), `FMilDoubleTapDetector` |
| `FMilUnitStore::ComputeCentroid` | Mittelpunkt von Einheiten (Kamerafokus) |
| `UMilSelectionComponent` | hält die Gruppen (lokal), entfernt gelöschte Einheiten auch aus Gruppen |
| `AMilPlayerController` | Strg+Zahl speichern, Shift+Zahl ergänzen, Zahl abrufen, Doppeldruck/Leertaste fokussiert Kamera |

## Befehle und Bewegung (M6)

```
Rechtsklick (PlayerController)
   │ FMilCommandRequest {Fraktion, Typ-Tag, Einheiten-IDs, Ziel}      ← spaeter Server-RPC
   ▼
UMilCommandSubsystem::SubmitRequest
   │ MilSim::Commands::Validate  (eigene Fraktion, existierend, Typ, Ziel)
   │ MilSim::Formation::PlanGroupMove (Blickrichtung, Blockformation, kreuzungsarme Zuordnung)
   │ Navigationspfad je Einheit (UNavigationSystemV1, Rueckfall: direkte Linie)
   │ schreibt FMilUnitPath / OrderState / DesiredSpeed (= langsamste Einheit der Gruppe)
   ▼
UMilMovementSubsystem::Tick → MilSim::Movement::Step (gebuendelt ueber alle Einheiten)
   │ OnUnitMovementFinished
   ▼
UMilCommandSubsystem: Befehl abgeschlossen, wenn alle Einheiten angekommen sind
```

| Klasse/Datei | Aufgabe |
|---|---|
| `MilCommandTypes.h` (Core) | `FMilCommandRequest`, `FMilCommandResult`, `EMilCommandRejectReason`, `Validate()` |
| `MilFormation.h` (Core) | Blocklayout (Front ≈ 2× Tiefe), Formationsplätze, deterministische Zuordnung, `PlanGroupMove()` |
| `MilMovement.h` (Core) | `Step()`: exaktes Folgen der Wegpunkte ohne Überschießen, Drehung begrenzt, Abschlussmeldung — späterer Mass-Prozessor |
| `FMilUnitPath` (Core) | Wegpunkte je Einheit (neues Array im `FMilUnitStore`) |
| `UMilCommandSubsystem` | Einziger Befehlseingang, verwaltet aktive Befehle, löst Einheiten bei neuem Befehl/Stopp/Entfernen vom alten Befehl |
| `UMilMovementSubsystem` | Tickable, ruft `Step()`, meldet Ankünfte; CVar `MilSim.Debug.ShowPaths` |
| `UMilSimSettings::FormationSpacing` | Abstand der Formationsplätze (Standard 250 cm) |

Unterstützte Befehle Phase 1: `MilSim.Command.Move`, `.MoveFast`, `.Stop`.

Aufträge an Organisationen: Umfasst ein Befehl alle Einheiten einer Organisation (inkl. Untereinheiten), erhält sie den Befehl als `CurrentCommand` (`FMilOrganizationModel::FindOrgsFullyCovered`). Endet der Befehl, wird er bei allen Organisationen entfernt (`ClearCommand`).
Navigation: `RuntimeGeneration=Dynamic` (DefaultEngine.ini), NavMeshBoundsVolume 200×200 m in der Testkarte.

Alle Subsysteme existieren nur in Game/PIE-Welten.

## Debug-UI (M7)

| Klasse | Aufgabe |
|---|---|
| `SMilOrgTreePanel` (Slate, privat) | Baum der Organisationshierarchie (Name, Ebene, Fraktion, Soldatenzahl, Auftrag), Hervorhebung ausgewählter Verbände (grün = vollständig, gelb = teilweise), Detailbereich zur Auswahl (Einheit, Rolle, Verband als Pfad, Auftrag, Zustand, „Befehle ausführbar“) |
| `AMilPlayerController` | erzeugt das Panel als Viewport-Widget (Container klick-durchlässig), Tab blendet es ein/aus |
| `UMilOrganizationSubsystem` | `OnHierarchyChanged` (Baum neu aufbauen), Ebenendefinitionen nachschlagen, Verbandspfad |
| `UMilSelectionComponent::SelectOrganization` | Klick im Baum wählt alle Einheiten des Verbandes |

Das Panel liest ausschließlich Zustand (Subsysteme) und löst Auswahl über die Auswahlkomponente aus — keine Spiellogik im Widget. Texte werden über Slate-Attribute je Frame gelesen (für Phase-1-Größen ausreichend; bei großen Verbänden später ereignisbasiert/gecacht).

## Tests

| Testpfad | Prüft |
|---|---|
| `MilSim.Smoke.ModulesLoaded` | Module geladen |
| `MilSim.Core.Ids.Allocator` | Eindeutigkeit, Reservierung, Hash |
| `MilSim.Core.Organization.CommandCoverage` | Vollständig abgedeckte Organisationen (leere Teilbäume, Vorordnung), Auftrag setzen/löschen |
| `MilSim.Core.Organization.*` | Hierarchie, Zyklusschutz, Ebenenregeln, Einheiten/Befehlshaber, Entfernen von Teilbäumen, Template-Instanziierung inkl. fehlerhafter Templates, Einheitenzählung |
| `MilSim.Core.UnitStore.AddRemove` | Parallele Arrays, Swap-Entfernen, ID-Stabilität |
| `MilSim.Core.Commands.Validate` | Fraktionsfilter, Duplikate, unbekannte IDs/Typen, ungültiges Ziel |
| `MilSim.Core.Commands.Formation` | Layout, Plätze (Abstand, Zentrierung, vorne), Zuordnung links/rechts/vorne/hinten, Determinismus, Gruppenplan |
| `MilSim.Core.Movement.Step` | Teilschritt, Ecke ohne Verlust, Ankunft ohne Überschießen, Idle, keine Doppelmeldung |
| `MilSim.Game.Integration.GroupMove` | **Ende-zu-Ende im PIE:** Karte, Navmesh, Befehl über Subsystem, Zug trägt Auftrag, 28 Einheiten erreichen Formationsplätze (Mitte, Mindestabstand, Idle), Auftrag danach entfernt |
| `MilSim.Core.ControlGroups.*` | Zuweisen/Ergänzen/Entfernen, Doppeldruck-Erkennung |
| `MilSim.Core.UnitStore.Centroid` | Mittelpunkt, unbekannte IDs |
| `MilSim.Core.Selection.*` | Auswahlmodi, Duplikate, Rechteck-/Klicklogik, Sichtbarkeit |
| `MilSim.Core.Formation.Shapes` | Linie/Kolonne/Keil/Block, Elemente mit Ausdehnung, Drehung |
| `MilSim.Core.Formation.Hierarchy` | Anker-Auswahl, Reihenfolge Anker vor Folger, verschachtelte Formation ohne Überlappung, Ersatzanker, Verband ohne direkte Einheiten |
| `MilSim.Core.Formation.FollowStep` | Aufholen, Begrenzung, Einnehmen + Meldung, Bewegung mit fahrendem Anker |
| `MilSim.Core.Organization.CommonAncestorAndFormation` | Gemeinsamer Vorfahr, oberste abgedeckte Verbände, Formation setzen |
| `MilSim.Game.Integration.FormationAndTeam` | **PIE:** Ausgangsformation, Wechsel auf Keil, Truppbildung über zwei Trupps – jeweils alle Einheiten auf Sollplatz |
| `MilSim.Core.Weapons.FireAndReload` | Kadenz, Feuerstoß/Pause, automatisches Nachladen, Teilmagazine bleiben erhalten, Verbrauch bis 0 |
| `MilSim.Core.Weapons.Health` | Zustandsschwellen, Tote nehmen keinen Schaden |
| `MilSim.Core.Weapons.StoreAndCommands` | Initialisierung aus Waffenwerten, Befehle filtern ausgefallene Einheiten, Konsistenz nach Entfernen |
| `MilSim.Game.Integration.LeaderCasualty` | **PIE:** Zugführer fällt → Ersatzanker, niemand folgt dem Gefallenen, alle auf neuem Sollplatz, Gefallener bewegt sich nicht |
| `MilSim.Core.Posture.Transitions` | Wechseldauer, Stillstand im Wechsel, Abbruch zurück, Modifikatoren/Rückfall |
| `MilSim.Core.Posture.Movement` | Geschwindigkeitsgrenze im Pfadschritt, Folger mit Haltungsfaktor |
| `MilSim.Core.Posture.StoreAndCommand` | Anfangshaltung, Haltungsbefehl braucht Parameter |
| `MilSim.Core.Ballistics.CylinderHit` | Strahl/Zylinder (Mitte, vorbei, darüber, liegend, zu kurz, schräg), erster Körper im Weg, Verdeckung |
| `MilSim.Core.Ballistics.Dispersion` | alle Richtungen im Kegel, Reproduzierbarkeit bei gleichem Startwert |
| `MilSim.Core.Ballistics.TargetSelection` | Prioritäten der Zielwahl, Gleichstand, keine Sicht |
| `MilSim.Game.Integration.Firefight` | **PIE:** Feuer frei → Treffer/Munitionsverbrauch/Schaden; Feuer halten beider Seiten → keine Schüsse; Angriffsbefehl mit Geschossflug → Ziel ausgeschaltet |
| `MilSim.Core.OrgAI.Decisions` | Halten/Gefecht/Ausweichen, Schwelle, nur einmal ausweichen, Kontaktverlust, vernichteter Verband |
| `MilSim.Game.Integration.EnemyAI` | **PIE** (Angriff/Unterstützung abgeschaltet): rote Gruppe erkennt Blau → Gefecht und Knien; nach 50 % Verlusten Ausweichen vom Gegner weg (Abstand wächst), danach Halten |
| `MilSim.Core.Formation.IndependentSubOrg` | selbstständiger Unterverband ist eigene Wurzel, Vorgesetzter ordnet ohne ihn, Ersatzanker nicht aus ihm |
| `MilSim.Game.Integration.CoverBlocksSight` | **PIE (Sandbox):** Gebäude verdeckt → 5 s kein Schuss; Gruppe flankiert → Feuergefecht |
| `MilSim.Core.Avoidance.FormationRoute` | Umweg-Ende ist keine Ankunft, Folgeschritt überspringt Umweg, Platzkorrektur |
| `MilSim.Core.Avoidance.Separation` | Trennung je zur Hälfte, feste Hindernisse, Gefallene ignoriert, seitliches Ausweichen, Reproduzierbarkeit |
| `MilSim.Game.Integration.ObstacleAvoidance` | **PIE (Sandbox):** ganzer Zug marschiert um das Gebäude – jeden Frame geprüft: keine Einheit in einem Hindernis; am Ziel keine Überlappung |
| `MilSim.Core.Simulation.FixedStepClock` | Schrittzählung, Framerate-Unabhängigkeit, Alpha, Lastspitzen-Begrenzung |
| `MilSim.Core.Simulation.SpatialGrid` | Radiusabfrage exakt/sortiert, Neuaufbau, Abgleich mit Brute-Force (500 Punkte) |
| `MilSim.Core.Profiling.SampleSeries` | Mittel, Perzentile, Max, Ringpuffer-Überschreiben |
| `MilSim.Core.Profiling.Profiler` | Schritt-Summen, Zähler (Summe/gesetzt), Frame-Proben, Messung nur im Schritt, Scope-Zeitmessung, Reset, Namen |
| `MilSimPerf.Stress.<Idle\|Move\|Fight\|Order>_<500\|1000\|2500\|5000>` | **Lasttest (eigenes Präfix):** Stress-Karte, 600 Schritte; Funktion (Leerlauf ohne Schuss, Bewegung > 10 m, Gefecht mit Treffern), Bericht in `Saved/Benchmarks` |
| `MilSimPerf.Frame.Fight_<1000\|5000>` | **Lasttest:** 10 s Echtzeit, Frame- und Darstellungszeiten |
| `MilSim.Core.MassPrototype.MovementParity` | Mass-Prozessor (seriell und parallel) liefert bitgleiche Bewegung wie der Array-Kern |
| `MilSimPerf.Mass.Movement.<5000\|20000\|100000>` | **Lasttest:** Vergleich Arrays / Mass / Mass parallel |
| `MilSim.Core.RepresentationLOD.Levels` | Stufen nach Abstand, Hysterese an beiden Grenzen, Actor-Obergrenze (nächste, Gleichstand nach Index, Bevorzugung bisheriger), Obergrenze 0, kein Betrachter |
| `MilSim.Game.Integration.RepresentationLOD` | **PIE (Stress-Karte, 1 000):** Stufenverteilung, Obergrenze, ISM-Anzahl = Instanz-Einheiten, Actor an Simulationsposition; fern → alles verborgen, Actors im Pool; Einheit fällt unbeobachtet → bei Annäherung Actor aus dem Pool für die richtige Einheit |
| `MilSim.Core.SimLOD.LevelsAndScheduling` | Gegnerabstand Rand zu Rand (eigene/ungültige ignoriert, Überlappung 0), Stufen mit Hysterese, Kontakt, Intervalle, genau ein Termin je Intervall, gleichmäßige Staffelung |
| `MilSim.Game.Integration.Reproducibility` | **PIE (Stress-Karte):** zwei Gefechtsläufe à 300 Schritte mit Kampf/KI/LOD in neu geladener Welt → gleiche Prüfsummen nach je 50 Schritten und gleiche Schusszahl |
| `MilSim.Core.Aggregate.RecordAndFollow` | Datensatz (ohne Anker/Ausgefallene, Stärke, Munition, Kampfwert), starres Mitführen bei Drehung, Blickrichtung, Ankergeschwindigkeit, Korrektur, Ausgefallene bleiben liegen, Einzeldaten unverändert |
| `MilSim.Game.Integration.Aggregation` | **PIE (Stress-Karte):** zwei Züge 1,3 km auseinander → beide aggregiert (Stärke 28); Blau marschiert 450 m: bleibt > 200 m aggregiert, danach beide disaggregiert; Gesundheit/Munition/Haltung unverändert, alle Soldaten auf dem Navmesh, Befehl abgeschlossen |
| `MilSimPerf.Stress.Far_<N>` | **Lasttest:** alle Züge aggregiert und in Bewegung; ≥ 90 % aggregiert, kein Schuss, Bewegung > 10 m |
| `MilSim.Core.Simulation.SpatialGridGroupsAndSegments` | Gruppen- und Segmentabfrage gegen Brute-Force (je 50 Zufallsabfragen, 2 000 Punkte), ohne Gruppen |
| `MilSim.Game.Integration.NavClearance` | **PIE (Stress-Karte):** 3 000 Zufallsstrecken im Hindernisfeld – „frei“ ist nie blockiert; Punkt im Gebäude nicht frei, offenes Gelände frei |
| `MilSim.Core.Orders.StatusAndAbort` | Abbruch nach Verlusten/Zeit/Munition (Grenzen, Vorrang), Endstatus je Austrittsgründen, Status aus Kindern |
| `MilSim.Game.Integration.Orders` | **PIE (direkte Schritte):** liegender Zug steht zum Marsch auf, Auftrag aktiv → erfüllt (alle angekommen, letzter Auftrag des Zuges); Zeitgrenze 1 s → abgebrochen (Timeout), kein Auftrag/Befehlspfad mehr; Ablösung → Superseded; Policy Keep → bleibt liegen |
| `MilSim.Core.Leadership.Succession` | Nachfolge: Befehlshaber bleibt, Rolle vor Reihenfolge, Gruppenführer übernimmt Zug, Nachfolger des Nachfolgers, eingegliederte vor selbstständigen Unterverbänden, niemand handlungsfähig; Verbände eines Befehlshabers (tiefste zuerst) |
| `MilSim.Core.Selection.LevelsAndComparable` | Ebenenwechsel Einheit → Trupp → Gruppe → Zug (bleibt oben), zwei Trupps → zwei Gruppen; nach unten Zug → erste Gruppe → Trupp → Fokuseinheit, Fokus in Gruppe 2; vergleichbare sichtbare Einheiten |
| `MilSim.Game.Integration.Leadership` | **PIE:** Zugführer fällt → Gruppenführer führt den Zug; fällt dieser → Truppführer führt Gruppe und Zug; Zug erfüllt danach einen Marschauftrag |
| `MilSim.Game.Integration.CompanyMove` | **PIE (Stress-Karte):** Kompanie aus dem Template (85 Soldaten, 4 Ebenen) erfüllt einen Marschauftrag als Formation |
| `MilSim.Core.Formation.ShapesP4` | Staffel rechts/links (Abstände, Randabstand mit Ausdehnung), Doppelkolonne, gierige Platzzuordnung |
| `MilSim.Core.Formation.PoseAssignment` | ohne Lage feste Reihenfolge; mit Lage tauschen gleich große Trupps ihre Plätze (gleiche Platzmenge) |
| `MilSim.Game.Integration.FormationsP4` | **PIE:** Feindkontakt → Abstände ~1,5×, nach Haltezeit wieder normal; Wechsel Linie → Staffel rechts im Marsch, Auftrag erfüllt, alle auf Platz; Marsch an den Navmesh-Rand erfüllt, alle auf dem Navmesh |
| `MilSim.Core.Commands.ContextAndTraits` | Kontextregeln (alle Ziel-/Modifikator-Kombinationen, Vorrang Strg), Auftragseigenschaften |
| `MilSim.Game.Integration.ContextOrders` | **PIE (Gruppe, nicht zerlegt):** Verteidigen (alle angekommen, knien, Auftrag bleibt), Beobachten löst ab (Verteidigen erfüllt; liegen, Feuer halten), Halten beendet Marsch, Angreifen (Ziel befohlen, Feuer frei, Vorgehen), Rückzug (Abstand wächst) |
| `MilSim.Core.Tactics.Decompose` | Angriff (Unterstützung = entfernteste, Vorgehen seitlich gestaffelt in Lagereihenfolge), Verteidigung (Abschnitte), weniger Unterverbände als Aufgaben |
| `MilSim.Game.Integration.CommandChain` | **PIE:** Zug-Angriff → 1 Unterstützung, 2 Vorgehende (25 m gestaffelt), Führung hält; Kette erfüllt, Unterstützung kniet, keine Teilaufträge übrig; Ausfall aller Vorgehenden → Unterstützung greift an, Kette erfüllt |
| `MilSim.Core.Morale.SuppressionAndMorale` | Beinahetreffer nach Abstand, Abbau nach Verzögerung, Hinwerfen/Aufstehen mit Hysterese, Bruch/Erholung/Sammeln, Wirkungen, Einsatzbereitschaft |
| `MilSim.Game.Integration.Morale` | **PIE:** Beschuss ohne Schaden unterdrückt Rot (≥ 0,6, hinwerfen), nach Feuerpause Abbau und Aufstehen; gebrochene Moral beendet Marsch (kein Auftrag/Pfad, liegt); Abbruch nach Mindestmoral; Führerausfall senkt Moral und Einsatzbereitschaft |
| `MilSim.Core.Cover.ChooseAndThreat` | Schutzwinkel, Wahl (nächste, hohe bevorzugt, Reservierung, Reichweite, Gegenrichtung), Gefahrenkarte (Zellwert, Schwerpunkt, Radius, Abklingen) |
| `MilSim.Core.CloseCombat.Basics` | Erfahrungsstufe aus Punkten, Aufstieg, Faktoren; Handgranatenschaden über Abstand, Deckung/liegend, Unterdrückung; Nahkampfstärke, Flanke, Überzahl, reproduzierbare Auflösung, Veteran gewinnt überwiegend |
| `MilSim.Game.Integration.Experience` | **PIE:** Startstufe Regulär; Elite wirkt deutlich stärker als Rekruten; überstandenes Gefecht gibt Erfahrung, Aufstieg ab der Schwelle |
| `MilSim.Game.Integration.Grenades` | **PIE:** zwei Würfe, Bestand sinkt, Wirkung beim Gegner, Eigene unverletzt; kein Wurf mit Eigenen im Splitterradius |
| `MilSim.Game.Integration.CloseCombat` | **PIE:** Veteranen gegen unterdrückte Rekruten gewinnen überwiegend, gebrochene ergeben sich (gefangen, nicht handlungsfähig); gebrochen ohne Ausweg → ergibt sich |
| `MilSim.Game.Integration.CloseAssault` | **PIE:** Angriff des Zuges: im Einbruch Handgranaten bzw. Nahkampf |
| `MilSim.Core.Tactics.Phases` | Wechselbedingungen (Reihenfolge), Aufteilung nach Seitenlage, Sprungziele (überschlagend, Ziellinie), Stellungsfolge, Abschnitte, Feuerarten als Aufträge, Unterdrücken ohne Ziel abgelehnt |
| `MilSim.Core.Tactics.AI` | KI mit Taktiken: überlegen → überschlagend angreifen, unterlegen → verteidigen, Verluste → überschlagend ausweichen, Unterstützung in Reichweite → niederhalten, ohne Schalter unverändert |
| `MilSim.Game.Integration.TacticsFire` | **PIE:** Niederhalten auf einen Ort trotz „Feuer halten“, Gegner unterdrückt; Unterdrücken endet nach seiner Dauer |
| `MilSim.Game.Integration.TacticsBounding` | **PIE:** überschlagend angreifen – zwei Trupps, mehrere Sprünge im Wechsel, meist nur ein Teil in Bewegung, Ziel gesichert |
| `MilSim.Game.Integration.TacticsAttack` | **PIE:** Angriff des Zuges: Feuer und Bewegung, Einbruch, Ziel sichern, Gegner niedergekämpft |
| `MilSim.Game.Integration.TacticsWithdraw` | **PIE:** überschlagend ausweichen (Überwachung hält nieder), Ausweichstellung bezogen; Ausweichen des Zuges |
| `MilSim.Game.Integration.TacticsDefendDelay` | **PIE:** Verteidigen in drei Abschnitten, Feuer erst bei Gegner in 200 m; Verzögern: Stellungswechsel bei Annäherung, letzte Stellung bezogen |
| `MilSim.Game.Integration.TacticsObserve` | **PIE:** Beobachter liegen, melden Kontakte ohne zu schießen, erwidern bei Beschuss das Feuer |
| `MilSim.Game.Integration.TacticsAI` / `TacticsAIDefend` | **PIE:** KI greift überlegen überschlagend an, weicht nach Verlusten überschlagend aus; unterlegen verteidigt sie |
| `MilSim.Core.Formation.ChapterShapes` | Schützenreihe (Führer nach dem ersten Drittel, Zickzack, Sektoren), Schützenrudel (zwei Reihen, Führer Mitte, Flanken), Diamant, 360° (Ring, Blick nach außen), Kolonne 3 × n, verteilt (reproduzierbar, Mindestabstand) |
| `MilSim.Core.Formation.Flatten` | Gruppe aufgelöst (alle folgen dem Gruppenführer), Stellvertreter hinten mit Blick nach hinten, Seitensicherung, ohne Auflösen Trupps als Blöcke, Formationskatalog |
| `MilSim.Game.Integration.FormationsChapter` | **PIE:** Keil für den Zug abgelehnt, Kataloge, Gruppe in Schützenreihe aufgelöst, Zug-Kolonne 3 × n, Gruppe in 360° (Ring, Blick nach außen), in Bewegung Schützenreihe, danach wieder 360° |
| `MilSim.Game.Integration.VehicleFormations` | **PIE:** Zug (mot.) in Kolonne (Spur, ~25 m Abstand), 360° im Stand und nach der Fahrt (Ring, Front nach außen), verteilt (Mindestabstand), Gefechtsgliederung |
| `MilSim.Core.Vehicle.GridPath` | A* auf dem Raster, kein Weg durch Land, Glättung, nächste passierbare Zelle |
| `MilSim.Core.Vehicle.Flight` | Steigen auf Reiseflughöhe, Flug zum Ziel, Landen, Notlandung ohne Pilot, Landeplatzprüfung |
| `MilSim.Core.OrgAI.Vehicles` | weite Bewegung → aufsitzen und warten, kurze zu Fuß, Kontakt → absitzen (Besatzung bleibt), ausgefallenes Fahrzeug verlassen, Zeitüberschreitung |
| `MilSim.Game.Integration.BoatP5` | **PIE:** Boot im Wasser, Gruppe steigt am Ufer ein, fährt nur über Wasser zum anderen Ufer, steigt an Land aus; Ziel tief im Land → Boot bleibt im Wasser; Jeep hält am Wasserrand |
| `MilSim.Game.Integration.HelicopterP5` | **PIE:** Gruppe steigt ein, Hubschrauber erreicht Reiseflughöhe, landet nahe dem Ziel neben dem Hindernis, Gruppe abgesetzt |
| `MilSim.Game.Integration.VehicleAIP5` | **PIE:** KI-Gruppe sitzt für einen weiten Weg auf und fährt, bei Kontakt Mitfahrer abgesessen, Fahrer/Schützen bleiben, ausgefallener Jeep wird verlassen |
| `MilSim.Core.Vehicle.Damage` | Bereichswahl nach Anteil (Verteilung, reproduzierbar), Panzerung/Durchschlag, Besatzungsraum, Kraftstoffanlage, Bewaffnung, Rumpf → zerstört, Wrack |
| `MilSim.Game.Integration.VehicleCombatP5` | **PIE:** MG schweigt ohne Bediener, mit Bediener schwenkt und feuert es und trifft; Rot zielt auf die Jeeps, Treffer mit Wirkung, Jeep zerstört (Nachrücken des Fahrers vorher), Insassen verwundet draußen, Wrack nicht fahrbereit; Antrieb zerstört → nicht fahrbereit |
| `MilSim.Core.Vehicle.Kinematics` | Beschleunigung, Höchstgeschwindigkeit, Ankunft, kein seitliches Gleiten, Gierrate ≤ v/R, Untergrundfaktor, Anhalten ohne Fahrer, Kraftstoff (Strecke, Untergrund, Leerlauf, leer), Lärm, Untergrundfaktoren |
| `MilSim.Game.Integration.VehicleMovementP5` | **PIE:** aufgesessene Gruppe fährt (Marschgeschwindigkeit, Ankunft nebeneinander, Insassen fahren mit, Kraftstoff, Motorgeräusch, Gegner hört), im Schlamm langsam, Fahrbefehl direkt an einen Jeep, abgesessene Gruppe → Jeep mit Fahrer folgt mit Abstand, Jeep ohne Fahrer steht, ohne Kraftstoff kein Fahren |
| `MilSim.Core.Crew.SeatsAndReplacement` | Sitzverteilung über 2 Jeeps (Führer Kommandant, Fahrer zuerst, kein Sitz doppelt, Überzählige draußen, belegte Sitze bleiben), Fähigkeiten, Nachrücken (Mitfahrer → Fahrer/Schütze, Kommandant → Fahrer), Sitzwechsel, eigene Gruppe (Gruppe/Trupp ja, Nachbar/Vorgesetzter nein) |
| `MilSim.Game.Integration.CrewP5` | **PIE:** Gruppe (mot.) sitzt auf (9 auf 2 Jeeps, Fahrer, Führer Kommandant, verdeckt/exponiert, am Fahrzeug); Fremder abgelehnt; Bewegungsbefehl ignoriert; Sitzwechsel; Fahrer fällt aus → Nachrücker, Gefallener neben dem Jeep; alle steigen aus, Maske leer, wieder in Formation |
| `MilSim.Core.Vehicle.StoreAndDefinition` | Definition (Sitze, Bereiche), Speicher (IDs, Kraftstoff, Sitze, Bereiche, Munition, Besatzung, Entfernen ohne Wiederverwendung), Strahl gegen gedrehten Quader |
| `MilSim.Core.Vehicle.OrganizationAndTemplate` | Fahrzeuge im Modell (zuordnen, rekursiv, umhängen, entfernen, mit Organisation gelöst, nicht als Soldaten), Template mit 2 Fahrzeugen, alte Aufrufer ohne Fahrzeuge |
| `MilSim.Game.Integration.VehiclesP5` | **PIE:** „Gruppe (mot.)“ → 2 Jeeps, zugeordnet, voller Tank, hinter der Gruppe, Actors; Auswahl: Verband mit Fahrzeugen, einzeln/ergänzen/entfernen, Soldat ersetzt, Kontrollgruppe, Mittelpunkt; Entfernen bereinigt Gruppe, Auswahl, Darstellung |
| `MilSim.Core.Perception.ContactsAndDetection` | Erkennungsreichweite (Haltung, Bewegung, Feuer, Optik), gehörter Ort (Unschärfe, reproduzierbar), Kontaktliste (gesehen/gehört, Erinnerung, Vergessen, Sortierung) |
| `MilSim.Game.Integration.PerceptionP5` | **PIE:** Gegner auf 350 m gesehen, aber kein Ziel (Wirkweite 300 m); auf 470 m nach Ablauf nicht mehr gesehen; liegend feuernd auf 450 m nicht gesehen, aber gehört (Unschärfe, Ort), Bedrohung in der Gefahrenkarte |
| `MilSim.Core.Formation.PartialRebuild` | Teilaufbau je oberstem Verband: nur dessen Einheiten, identisch zum Gesamtaufbau, Modellreihenfolge |
| `MilSim.Core.Simulation.TimeScale` | Schritte je Echtzeitsekunde bei Pause/x0,5/x1/x2/x6, feste Schrittweite, Grenzen 0/16, Stufenwechsel schneller/langsamer inkl. Enden und Zwischenwerte |
| `MilSim.Core.OrgAI.DecisionsP4` | Patrouille (Punktfolge, nicht unterwegs), Gefecht bei Unterlegenheit, Angriff bei Überlegenheit, Abbruch bei Verstärkung (Halteauftrag), Ausweichen aus dem Angriff, keine Unterstützung nach Ausweichen, Unterstützung auf Bedrohung, abschaltbar |
| `MilSim.Game.Integration.EnemyAIP4` | **PIE (Testkarte):** roter Trupp patrouilliert (mehrere Marschaufträge, entfernt sich vom Ausgangsort); gegen einen verbliebenen blauen Soldaten überlegen → Angriffsauftrag, Abstand schrumpft; Verluste → Ausweichen |
| `MilSim.Game.Integration.CoverP4` | **PIE (Sandbox):** Deckungspunkte niedrig/hoch; Eigener in der Schussbahn → kein Schuss, kein Eigentreffer, Bahn frei → Schuss; Zug an niedrigen Mauern unterdrückt mit Feindkontakt → verschiedene schützende Punkte, am Punkt, kniend; Marschbefehl → Deckung verlassen |
| `MilSim.Game.Camera.Math` | Zoomgrenzen/-symmetrie, Schwenkrichtung je Yaw, Rand-Scrollen, Bewegungsgrenzen |

## Simulationstakt (Phase 2, P2-M1)

`UMilSimulationSubsystem` ist der einzige tickende Simulationsbaustein. Pro festem Schritt (Standard 20 Hz, `UMilSimSettings::SimulationRate`):

1. `FMilUnitStore::CapturePreviousTransforms()` – Stand für die Interpolation sichern
2. `UMilCommandSubsystem::ProcessPendingCommands()` – eingereihte Befehle ausführen (erneut validiert)
3. `UMilMovementSubsystem::SimulateStep()` – gebündelte Bewegung
4. `FMilSpatialGrid::Rebuild()` – Raumraster über Einheitenindizes (Zellgröße `SpatialGridCellSize`)

Danach einmal pro Frame: `UMilRepresentationSubsystem::UpdateRepresentations(Alpha)` interpoliert zwischen vorherigem und aktuellem Schritt (Darstellung läuft max. einen Schritt hinterher). Lastspitzen: höchstens `MaxSimulationStepsPerFrame` Schritte, Rest verfällt.

| Baustein | Aufgabe |
|---|---|
| `FMilFixedStepClock` (Core) | Zeitsammler mit fester Schrittweite, Alpha, Schrittzähler/Simulationszeit |
| `FMilSpatialGrid` (Core) | 2D-Hash-Raster, `QueryRadius` exakt und sortiert (deterministisch) |
| Befehlswarteschlange | `SubmitRequest` prüft sofort (Rückmeldung fürs HUD) und reiht ein; Wirkung immer am Schrittbeginn |

Bewegungs- und Darstellungs-Subsystem ticken nicht mehr selbst (keine undefinierte Tick-Reihenfolge).

## Formationssystem (Phase 2, P2-M2)

**Grundidee:** Eine Formation ordnet die *Elemente* eines Verbandes an – seine direkten Soldaten und seine Untereinheiten. Jede Einheit folgt einem **Anker** (Führer ihres Verbandes bzw. Führer der Untereinheit) auf einem festen **Versatz** im Formationsrahmen (X vorne, Y rechts). Nur Wurzelanker (oberster Führer eines befehligten Verbandes) und abgekoppelte Einzeleinheiten folgen Navigationspfaden; alle anderen halten ihren Platz – im Stehen und in der Bewegung.

```
Zug (Linie)            Fuehrer ●───────── Gruppen nebeneinander
 └ Gruppe (Kolonne)       ● Gruppenfuehrer
    └ Trupp (Keil)        ▲ Truppfuehrer, Soldaten schraeg dahinter
```

| Baustein | Aufgabe |
|---|---|
| `UMilFormationDefinition` (Core, Data Asset) | Tag (`MilSim.Formation.*`), Name, `FMilFormationParams` (Form Line/Column/Wedge/Block, seitlicher Abstand, Tiefenabstand) |
| `MilFormationLayout.h` (Core) | `LayoutElements` (Elemente mit Ausdehnung, Ränder halten Abstand), `FindAnchorUnit` (Befehlshaber → erste Einheit → Anker der Untereinheit), `BuildFollowAssignments` (ganze Hierarchie, Anker vor Folgern), `ComputeOrgFormation` (Sollversätze, Ausdehnung, Mittelpunkt) |
| `FMilUnitFormationSlot` (Core, Fragment) | Anker, Versatz, `bDetached` je Einheit |
| `MilSim::Movement::FollowStep` (Core) | Folger streben ihren Platz an (Aufholen bis 1,25× schnelle Geschwindigkeit), melden „eingenommen“ bei stehendem Anker |
| `FMilOrgNode::Formation` | aktive Formation je Verband (leer = Standard der Ebene → `UMilEchelonDefinition::DefaultFormation` → `UMilSimSettings::DefaultFormation`) |
| `UMilFormationSubsystem` | Zuordnungen bei Änderung neu berechnen (Hierarchie, Formation, Abkopplung, Entfernen), Folgeschritt, Sofortaufstellung (`SnapOrgToFormation`) |
| Befehl `MilSim.Command.SetFormation` | Parameter-Tag = Formation; wirkt auf die obersten vollständig ausgewählten Verbände (Ziffernblock 1… laut `FormationDefinitions`-Reihenfolge; nicht F1–F4, da im Editor-PIE doppelt belegt) |
| Befehl `MilSim.Command.FormTeam` | neuer Verband (`TeamEchelon`) unter dem tiefsten gemeinsamen Vorfahren, der die Ebene erlaubt (Taste T) |

**Selbstständige Unterverbände:** Erhält ein Unterverband einen eigenen Bewegungsbefehl, löst er sich aus der Formation seines Vorgesetzten (`FMilOrgNode::bIndependent`, `UMilOrganizationSubsystem::TakeCommandOf`) und wird eigene Formations-Wurzel; seine eigenen Unterverbände gliedern sich wieder ein. Wird der Vorgesetzte wieder befehligt, gliedert sich der Unterverband ein.

**Bewegungsbefehl:** vollständig ausgewählte Verbände bewegen sich als Formation (Pfad nur für ihren Anker, Einheitenschwerpunkt auf dem Ziel, Blickrichtung zum Ziel); übrige Einheiten werden abgekoppelt und laufen einzeln. Ein Befehl ist abgeschlossen, wenn Anker angekommen *und* alle Folger ihren Platz eingenommen haben.

Simulationsschritt jetzt: Befehle → Formationszuordnung (bei Bedarf) → Pfadbewegung → Formationsfolgen → Raster.

Bewusst später (Phase 4): Formationsabstände nach Gelände/Gefahr, weitere Formationsarten (Reihe, Staffel, Doppelreihe), Formationswechsel in Bewegung mit Übergangsplanung.

## Waffen, Munition, Gesundheit (Phase 2, P2-M3)

| Baustein | Aufgabe |
|---|---|
| `UMilWeaponDefinition` (Core, Data Asset) | `FMilWeaponStats`: Munitionsart, wirksame/maximale Reichweite, Streuung, Kadenz, Feuerstoß (Länge, Pause), Schaden, Magazinkapazität, Nachladezeit, **Grenzentfernung für Geschossflug**, Mündungsgeschwindigkeit |
| `UMilUnitDefinition` | `PrimaryWeapon`, `MagazineCount`; `FMilUnitStats` um MaxHealth und Schwellen (verwundet/kampfunfähig) erweitert |
| `FMilUnitWeaponState` (Core, Fragment) | einzelne Magazine mit tatsächlichem Bestand (auch teilweise/leer), eingesetztes Magazin, Abklingzeit, Nachladezeit, Feuerstoßzähler |
| `FMilUnitHealth` (Core, Fragment) | Lebenspunkte, Zustand `MilSim.Condition.{Healthy, Wounded, Incapacitated, Dead}` |
| `MilWeaponCycle.h` (Core) | `MilSim::Weapons::{MakeInitialState, Tick, TryFire, StartReload, TotalRounds, SpareMagazines}`; `MilSim::Health::{ApplyDamage, ConditionFor, CanAct}` – rein, deterministisch |
| `UMilCombatSubsystem` | im festen Takt: Waffenzustand fortschreiben (P2-M5: Zielsuche, Feuern, Treffer) |
| `UMilUnitSubsystem::ApplyDamage` | einziger Weg, Lebenspunkte zu ändern; bei Ausfall Bewegung/Nachladen stoppen; Ereignis `OnUnitConditionChanged` |
| Befehl `MilSim.Command.Reload` | Nachladen (Taste N); nimmt das Magazin mit den meisten Patronen |

**Ausfall einer Einheit** (`OnUnitConditionChanged`): Befehlssystem löst sie vom Befehl, Formationssystem ordnet neu (Filter: nur handlungsfähige Einheiten → Ersatzanker übernimmt), Darstellung zeigt sie liegend (kampfunfähig: abgedunkelt, gefallen: grau), Befehlsvalidierung filtert sie heraus.

Simulationsschritt: Befehle → Formationszuordnung → Pfadbewegung → Formationsfolgen → **Kampf** → Raster.

## Haltung (Phase 2, P2-M4)

| Baustein | Aufgabe |
|---|---|
| `FMilPostureModifiers` (Core) | je Haltung (`MilSim.Posture.{Standing, Kneeling, Prone}`): Geschwindigkeitsfaktor, Höhe (Trefferfläche/Silhouette), Streuungsfaktor, Sichtbarkeitsfaktor, Wechseldauer – in `FMilUnitStats::Postures` je Einheitentyp |
| `FMilUnitPosture` (Core, Fragment) | aktuelle Haltung, Ziel, verbleibende Wechselzeit |
| `MilPosture.h` (Core) | `Request`, `Tick`, `SpeedFactor` (0 während des Wechsels), `ComputeSpeedFactors` (gebündelt), `FindModifiers` (neutral bei fehlendem Eintrag) |
| Bewegung | `Movement::Step` mit Geschwindigkeitsgrenze je Einheit, `FollowStep` mit Haltungsfaktor; Gruppengeschwindigkeit eines Befehls berücksichtigt die (Ziel-)Haltung aller Einheiten |
| Befehl `MilSim.Command.SetPosture` | Parameter-Tag = Haltung (Tasten Y/X/C) |
| Darstellung | PLATZHALTER: Zylinderhöhe nach Haltung, liegend gekippt in Fraktionsfarbe; Auswahlprojektion auf Körpermitte je Haltung |

Streuungs- und Sichtbarkeitsfaktor werden in P2-M5 (Schießen/Wahrnehmung) wirksam.

## Schießen (Phase 2, P2-M5)

Ablauf je Schritt in `UMilCombatSubsystem::SimulateStep`: Waffenzustand → Geschosse fortbewegen → Zielsuche → Feuern.

| Baustein | Aufgabe |
|---|---|
| `MilBallistics.h` (Core) | `DisperseDirection` (Streukegel, einheiteneigener Zufall), `IntersectVerticalCylinder` (Strahl gegen Körperzylinder), `FindFirstUnitHit` (erster Körper im Weg, deterministisch), `SelectTarget` (befohlen > gemeinsames Ziel des Verbandes > bisheriges > nächstes), `FMilProjectile` |
| `FMilUnitCombat` (Core, Fragment) | Einsatzregel `MilSim.ROE.{FireAtWill, HoldFire}`, aktuelles Ziel, befohlenes Ziel, Suchabklingzeit (gestaffelt), Zufallszustand |
| Zielsuche | alle 0,5 s je Einheit (gestaffelt nach ID), Raster-Vorauswahl, Erkennungsreichweite = wirksame Reichweite × Sichtbarkeit der Zielhaltung, höchstens 8 Kandidaten und 128 Sichtlinien-Tests je Schritt (Budget) |
| Treffer | Mündung → Zielmitte; Streuung = Waffe × Haltung × Bewegung (2×) × Verwundung (1,5×); Umgebung verdeckt (WorldStatic-Strahl), erster Einheitenzylinder im Weg wird getroffen (Eigenbeschuss möglich), Schaden über `UMilUnitSubsystem::ApplyDamage` |
| Geschossflug | ab `ProjectileThresholdDistance` der Waffe: Datensatz mit Mündungsgeschwindigkeit, je Schritt Segment-Treffertest (Welt + Einheiten); ohne Fallkurve (Phase 2) |
| Befehle | `MilSim.Command.Attack` (Rechtsklick auf Gegner; wird auch bei „Feuer halten“ bekämpft; Bewegungsbefehl hebt ihn auf), `MilSim.Command.SetROE` (Taste B für die Auswahl; „Feuer halten“ hebt Angriffsbefehle auf) |
| Standard-Einsatzregel | `UMilSimSettings::DefaultROE` (beide Seiten: Feuer frei); Panel-Schaltfläche schaltet den Standard der eigenen Seite um und wendet ihn auf alle eigenen Einheiten an |
| Debug | Leuchtspuren (CVar `MilSim.Debug.ShowShots`), Statistik je Fraktion (Schüsse, Treffer, Eigentreffer), CVar `MilSim.Combat.Enabled` (Tests) |

Bewusst später: Trefferzonen/Rüstung/Durchschlag (Phase 4/5), Fallkurve und Wind, Unterdrückung/Moral (Phase 4), Raster-Traversierung (DDA) statt Radiusabfrage für lange Schüsse (Phase 3).

## Gegner-KI auf Verbandsebene (Phase 2, P2-M6)

```
          Kontakt                    Verluste >= Schwelle (einmalig)
 Halten ───────────▶ Gefecht ──────────────────────────────▶ Ausweichen
   ▲                   │  kein Kontakt seit DisengageSeconds        │ angekommen
   └───────────────────┴────────────────────────────────────────────┘
```

| Baustein | Aufgabe |
|---|---|
| `MilOrgAI.h` (Core) | `FMilOrgAIParams` / `UMilOrgAIDefinition` (Gefechtshaltung, Verlustschwelle, Ausweichstrecke, Wartezeit, Entscheidungstakt), `MilSim::OrgAI::Decide` (rein, testbar): Wahrnehmung + Gedächtnis → Befehlswünsche |
| `UMilOrgAISubsystem` | führt alle obersten Verbände der nicht vom Spieler geführten Fraktionen; Wahrnehmung aus dem Simulationszustand (aktive Soldaten, Kontakt = ein Soldat hat ein Ziel, Schwerpunkte); erteilt Befehle über `UMilCommandSubsystem` mit der Fraktion des Verbandes als Absender (keine Sonderrechte) |
| Takt | Entscheidung je ~1 s (Parameter), im Simulationsschritt nach dem Kampf; Befehle wirken im nächsten Schritt |
| Debug | Panel zeigt `KI: Halten/Gefecht/Ausweichen`; CVar `MilSim.AI.Enabled` |

Keine Entscheidungsbäume pro Soldat: Soldaten handeln über Einsatzregeln und Zielsuche (P2-M5). StateTree wird in Phase 3/4 zusammen mit Mass bewertet; die Schnittstelle (Wahrnehmung → Entscheidung → Befehle) bleibt.

## Hindernisse und Ausweichen (Phase 2, P2-M7b)

| Baustein | Aufgabe |
|---|---|
| Navmesh-bewusste Folger (`UMilFormationSubsystem`) | jeder Folgeschritt wird per Navmesh-Strahl geprüft – Schritt ins Hindernis wird zurückgenommen und ein **Umweg** (`FMilUnitPath::bFormationRoute`) zum Platz angefordert (höchstens 16 Pfade je Schritt); Plätze in Hindernissen werden alle 0,5 s gestaffelt auf das Navmesh projiziert (Platzkorrektur); ist der direkte Weg wieder frei, endet der Umweg |
| `Movement::Step` | Ende eines Umwegs ist keine „Ankunft“ (kein Befehlsabschluss, Zustand bleibt in Bewegung) |
| `Movement::FollowStep` | überspringt Einheiten auf Umweg, nimmt Platzkorrekturen je Eintrag an |
| `Movement::ResolveSeparation` (Core) | Abstandshaltung über das Raumraster, deterministisch; **laufende Einheiten weichen stehenden seitlich aus** (quer zur Laufrichtung) statt zurückgeschoben zu werden; Gefallene blockieren nicht |
| `UMilMovementSubsystem::ResolveSeparation` | nach Pfad- und Formationsbewegung; Verschiebungen ins Hindernis werden per Navmesh-Strahl verworfen |

Simulationsschritt: Befehle → Formationszuordnung → Pfadbewegung (inkl. Umwege) → Formationsfolgen (navmesh-geprüft) → **Abstandshaltung** → Kampf → KI → Raster.

Kosten: ein Navmesh-Strahl je bewegtem Folger und Schritt, Umweg-Pfade budgetiert – für Phase 2 unkritisch, in Phase 3 mit Simulations-LOD (seltener prüfen für ferne Einheiten) zu messen.

## Sandbox und Anzeigen (Phase 2, P2-M7)

| Baustein | Aufgabe |
|---|---|
| `/Game/MilSim/Maps/L_Phase2_Sandbox` | neue Start-/Standardkarte (PLATZHALTER): 300×300 m, Gebäudeblock (15×40×6 m) zwischen den Seiten (Start außer Sicht), niedrige Mauern (1 m), Kisten, lange Mauer, Navmesh-Volumen; Blau (Zug) West, Rot (Gruppe) Ost |
| Navigation | Navmesh wird per `UMilSimEditorLibrary::BuildNavigation` in beiden Karten gebaut und gespeichert; zusätzlich baut `UMilSimulationSubsystem::OnWorldBeginPlay` es einmal synchron neu (`bRebuildNavigationOnBeginPlay`) |
| `AMilHUD::DrawUnitBars` | Lebensbalken (grün→rot) und Magazinbalken (blau, leer beim Nachladen) über ausgewählten Einheiten; Lebensbalken auch über verletzten nicht ausgewählten Einheiten |

**Gefundener Fehler (behoben):** PIE nach einem Kartenwechsel im Editor kopierte die Editor-Welt während eines asynchronen Navmesh-Neubaus → leerer Navmesh im Spiel. Abhilfe: Neubau beim Spielstart (siehe oben).

## Messgrundlage (Phase 3, P3-M1)

| Baustein | Aufgabe |
|---|---|
| `FMilSimProfiler`, `FMilSampleSeries` (Core, `MilSimProfiler.h`) | Messstatistik ohne Welt: Abschnittszeiten je Schritt (Summe) bzw. je Frame, Zähler je Schritt, Ringpuffer mit Mittel/Perzentil/Max; `FScope` misst bis Blockende |
| `MilSimProfiling.h` (Game) | Stat-Gruppe `STATGROUP_MilSim` (`stat MilSim`), Makros `MILSIM_PROFILE_SCOPE(Profiler, Abschnitt)` (eigene Statistik + Zykluszähler + Insights-Bereich) und `MILSIM_PROFILE_COUNT`; `MilSim::Profiling::Get(World)` |
| `UMilSimulationSubsystem` | hält den Profiler; misst jeden Abschnitt des Schritts, Frame-Zeit und Darstellung; `RunStepsImmediately(N)` für Benchmarks/Tests |
| Zähler in den Subsystemen | Navmesh-Strahlen/-Projektionen (Formation, Abstandshaltung), Pfadabfragen (Befehle, Umwege), Sichtlinien-/Schuss-Traces, Zielsuchen und verschobene Zielsuchen (Kampf) |
| `UMilBenchmarkSubsystem` | Lastszenarien Idle/Move/Fight/Order in der aktuellen Karte (Vorlage und Fraktionen aus `UMilSimSettings` → Benchmark), Befehle über das normale Befehlssystem, blockierender Lauf, JSON-Bericht + `summary.csv`; Konsolenbefehle `MilSim.Bench.*` |
| `FMilUnitStore::GetAllocatedSize` | Speicher der Simulationsdaten |
| Debug-Panel | Zeile mit Schrittzeit (Mittel/p95/Max), Einheiten, Frame/FPS, Darstellung, HUD |
| `/Game/MilSim/Maps/L_Phase3_Stress` | Stress-Karte (seit P3-M5 2,4 km) mit Hindernisfeld (per `create_phase3_content.py`); `AMilBenchmarkScenarioActor` erzeugt beim Spielstart 5 000 Soldaten im Lastfall Fight (in Tests inaktiv) |
| `AMilRtsCameraPawn` | Bewegungsbereich aus den NavMeshBoundsVolumes der Karte (+ Rand, `bFitBoundsToLevel`), Zoom bis 1,5 km |

Messwerte und Befunde: `docs/PERFORMANCE.md`.

## Darstellungs-LOD (Phase 3, P3-M3)

| Baustein | Aufgabe |
|---|---|
| `MilRepresentationLOD.h` (Core) | `EMilRepresentationLevel` (Hidden/Instanced/Actor), `FMilRepresentationLODParams`, `ComputeLevels` (Abstand → Stufe mit Hysterese ±10 %, Actor-Obergrenze: nächste zuerst, bisherige Actors leicht bevorzugt, deterministisch), `DistanceToNearestViewer` |
| `UMilRepresentationSubsystem` | je Frame: Betrachter = lokale Kameras (Test: `SetViewerOverride`), Stufen berechnen, Actors freigeben (in Pool, versteckt) bzw. aus dem Pool holen und vollständig aus der Simulation initialisieren (Farbe, Zustand, Haltung), Instanzen je Gruppe (Fraktion × handlungsfähig/kampfunfähig/gefallen) sammeln und gebündelt übertragen (`AddInstances`/`RemoveInstances` am Ende, `BatchUpdateInstancesTransforms`) |
| `UMilSimSettings` → Representation | `RepresentationActorDistance` (80 m), `MaxRepresentationActors` (256), `RepresentationHiddenDistance` (3 km) |
| Auswahl/Angriffsziel per Klick | `UMilSelectionComponent::TraceUnitAt`: Strahl gegen Körperzylinder aus den Simulationsdaten (`Ballistics::FindFirstUnitHit`), verdeckt durch `WorldStatic` – unabhängig von der Darstellungsstufe; ISM ohne Kollision |

Wechsel ohne Zustandsverlust: Die Darstellung wird bei jedem Stufenwechsel vollständig aus der Simulation abgeleitet; Ereignisse (Zustandswechsel) aktualisieren nur vorhandene Actors. Ohne Kamera (dedizierter Server) entstehen keine Actors.

## Simulations-LOD (Phase 3, P3-M4)

| Baustein | Aufgabe |
|---|---|
| `MilSimLOD.h` (Core) | `EMilSimLOD` (High/Medium/Low), `FMilSimLODParams` (400 m / 1 km, Intervalle 4 / 20 Schritte, Hysterese), `ComputeEnemyDistances` (Rand zu Rand je Verband, nur Gegner), `ComputeLevel` (Kontakt → High), `IsDue` (gestaffelt nach Schlüssel und Schrittzähler) |
| `UMilSimLODSubsystem` | je Schritt nach der Formationszuordnung: Mittelpunkt/Radius/Fraktion/Kontakt je oberstem Verband → Gegnerabstand und Stufe je Einheitenindex; Einheiten ohne Verband High |
| Kampf | Zielsuche entfällt, wenn der Gegnerabstand des Verbandes größer als die Suchreichweite ist (verlustfrei) |
| Formation / Abstandshaltung | Navmesh-Prüfung der Folger: High jeden Schritt; Medium/Low nur wenn fällig, dann ab der letzten bestätigten Position (deckt auch Verschiebungen der Abstandshaltung ab); `GetDeferredValidationMask` – Abstandshaltung prüft diese Folger nicht selbst |
| `UMilSimulationSubsystem` | Schritt „SimLOD“ nach der Formationszuordnung, Schrittzähler `SimulatedSteps`, `ResetStepPhase()` (Szenariostart: Schrittzähler + KI-Entscheidungstakt = 0) |

Relevanz hängt nur vom Simulationszustand ab (keine Kamera) → reproduzierbar und für einen Server geeignet. Bekannte Grenze: Ein Folger mit Low kann bis zu 1 s in ein Hindernis laufen, bevor die Prüfung ihn auf die letzte bestätigte Position zurücksetzt (nur fern vom Gegner).

Simulationsschritt: Befehle → Formationszuordnung → **Simulations-LOD** → Pfadbewegung → Formationsfolgen → Abstandshaltung → Kampf → KI → Raster.

## Aggregierte Verbände (Phase 3, P3-M5)

| Baustein | Aufgabe |
|---|---|
| `MilAggregate.h` (Core) | `FMilAggregateRecord` (Verband, Anker, Rahmen, Stärke, Munition, Gesundheitsanteil, Kampfwert, Mitglieder mit Lage im Ankerrahmen, Navmesh-Korrektur, Index-Cache), `Build` (nur handlungsfähige Mitglieder; Ausgefallene bleiben liegen), `RefreshSummary`, `FollowAnchor` (starr mitführen, Ankergeschwindigkeit übernehmen), `ComputeCombatValue` (PLATZHALTER: Stärke × Gesundheit × Munitionsfaktor) |
| `UMilAggregationSubsystem` | je Schritt nach dem Simulations-LOD: Disaggregieren (Gegner < 1 km, Kontakt/High, Anker ausgefallen, Formationszuordnung geändert, abgeschaltet), alle 20 Schritte Kandidaten aggregieren (oberster Verband, Gegner ≥ 1,1 km, geschlossene Formation mit genau einem Anker, keine Abgekoppelten/Umwege); nach der Pfadbewegung Mitglieder nachführen, nach Bewegung gestaffelt aufs Navmesh projizieren, bei Ankunft des Ankers Mitglieder als eingenommen melden (Befehlsabschluss); `GetFrozenMask` |
| Formation / Abstandshaltung | starr Mitgeführte nehmen nicht am Folgen, an Umwegen, an der Navmesh-Prüfung und an der Abstandshaltung teil (Maske je Einheitenindex); `GetAssignmentRevision`, `ResetValidatedPositions` |
| CVar | `MilSim.Aggregation.Enabled` (Standard 1) |

**Verlustfrei:** Einzeldaten (Gesundheit, Munition, Haltung, Befehle) bleiben im Einheitenspeicher; beim Disaggregieren werden nur die Positionen aufs Navmesh gelegt und die Folger-Prüfung neu begonnen. Auswahl, Befehle und Darstellung funktionieren unverändert (die Soldaten existieren weiter). Bekannte Grenze: Während der Aggregation folgen die Mitglieder dem Anker starr; an Hindernissen gleiten sie (Projektion) statt Umwege zu laufen – nur fern vom Gegner.

Simulationsschritt: Befehle → Formationszuordnung → Simulations-LOD → **Aggregation** → Pfadbewegung → **Mitglieder nachführen** → Formationsfolgen → Abstandshaltung → Kampf → KI → Raster.

## Kampf und Navigation skalieren (Phase 3, P3-M6)

| Baustein | Aufgabe |
|---|---|
| `FMilSpatialGrid` (Core) | zusätzlich grobes Raster je Gruppe (`SetCoarseCellSize`, Standard 100 m; `Rebuild(Positions, Groups)`), `QueryRadiusInGroups` (Fernabfrage ohne eigene Gruppe), `QuerySegment` (Indizes nahe einer Strecke) – beide sortiert und gegen Brute-Force getestet |
| `UMilSimulationSubsystem` | Rastergruppe je Einheit = Fraktion (feste Zuordnung in Reihenfolge des Auftretens), an den Kampf übergeben |
| `UMilCombatSubsystem` | Zielsuche über `QueryRadiusInGroups`, Schuss-/Geschosstreffer über `QuerySegment`; Sichtlinien-Budget 512 je Schritt |
| `UMilNavClearanceSubsystem` | Freiraum-Cache je 8-m-Zelle (`FindDistanceToWall` bis 30 m, lazy, Neuaufbau des Navmesh leert ihn); `IsSegmentClear`, `IsPointClear`; genutzt von Folger-Prüfung, Umweg-Prüfung, Platzkorrektur, Abstandshaltung und Aggregation |
| `MilSim::Navigation::FindPath` | synchrone Pfadsuche ohne UObject, optionale Kostengrenze (Umwege: max(60 m, 4 × Luftlinie)) |
| `FMilOrganizationModel::FindOrgsFullyCovered` | durchläuft nur Wurzeln mit betroffenen Einheiten (gleiches Ergebnis) |
| `UMilFormationSubsystem` | Neuberechnung bei Ausfällen gebündelt (höchstens alle 4 Schritte), Verwundung löst keine Neuberechnung aus |

Grenze des Freiraum-Caches: 2D-Prüfung (flache Karten); bei mehrstöckiger Navigation (Phase 7) um Höhe erweitern.

## Abnahme Phase 3

VISION, Abschnitt 10: Massensimulations-Prototyp ✓ (Mass-Prototyp bitgleich, Entscheidung B), Simulations-LOD ✓, Darstellungs-LOD ✓, aggregierte entfernte Verbände ✓, Belastungstests mit steigender Einheitenzahl ✓ (`MilSimPerf.*`, 500–5 000), Profiling und Optimierung ✓ (Gefecht 5 040: 21,3 → 3,2 ms; Budgets in `PERFORMANCE.md`).

## Kapitel C Luftstreitkräfte (C-M1 … C-M9)

| Baustein | Aufgabe |
|---|---|
| Höhen und Reichweiten | `MilAir.h` (MilSimCore): `EMilAltitudeBand`, `EMilAirReach`, `FMilAirBands`, `MilSim::Air::{BandAltitude, BandOfAltitude, CanReach, DetectionFactor, DefeatsMissile, CanForceLand}` |
| Waffen | `MilAirMunition.h` (MilSimCore): `UMilAirMunitionDefinition`, `UMilAirLoadout`, `MilSim::AirMunition::{Dispersion, ScatterPoint, StickPoints, SubmunitionPoints}`; Flug und Einschlag in `MilCombatAir.cpp` (`ReleaseAirMunition`, `StepAirMunitions`, `ExplodeAirMunition`) |
| Flugmodell | `MilSim::Flight::Step` (Drehflügler, Höhenstufe) und `StepFixedWing` (Starrflügler); Pop-up in `UMilVehicleMovementSubsystem::UpdatePopUp`, Höhenstufe über `SetAltitudeBand` und `MilSim.Command.SetAltitude` |
| Luftunterstützung | `UMilAirSupportSubsystem`: Vorrat (`FMilAirSupportStock`, Einsatzart), Einsatz (`FMilAirMission`: Anflug, über dem Gefechtsfeld, Rückflug), Laser-Markierung, Aufklärungsstreifen, Tanker, Jagdschutz und Lufthoheit |
| Drohnen | `UMilDroneSubsystem`: `Deploy/Loiter/AssignTarget`, Kreisbahn, Aufklärungsmeldung mit Sichtlinienbudget, Verbindung zum Bediener |
| Karteneditor und Vorschau (W-M9) | `MilSim::WorldPreview::Render` (Kern) zeichnet die Draufsicht für Editor-Asset und Menü; `SMilMainMenu` (Bildschirm „Karteneditor“) erzeugt eine Welt, wendet die Werkzeuge aus W-M4 auf Klick an und übergibt sie über `UMilGameInstance::SetEditedWorld` ans Gefecht; `UMilOrganizationSubsystem::SpawnFromTemplate` stellt auf Geländehöhe auf |
| Generierung zur Laufzeit (W-M8) | `FMilScenarioSetup::bGenerateWorld` + `FMilWorldGenSetup` (Menü), `MilSim::Scenario::MakeGenParams` (Inhalte aus `UMilSimSettings`), `UMilWorldSubsystem::GenerateAndBuild`, Aufstellungsräume aus `UMilWorldSubsystem::GetZones()`; Grundkarte `L_World_Runtime` mit `DA_Map_Generated` |
| Weltgenerierung (W-M7) | `UMilWorldGenerator::GenerateLandUseAndZones` (Wald über Rauschen mit Anteilsschwelle, Feldparzellen mit Hecken, Sumpf am Ufer, Schnee nach Höhe, Aufstellungsräume, Ziele, Kartenname) und `GenerateWorld` (alle drei Stufen) |
| Weltgenerierung (W-M6) | `UMilWorldGenerator::GenerateSettlementsAndRoads`: Standortbewertung (Neigung, Wasser, Abstand), Orte aus `UMilSettlementBlock`, Straßennetz als Spannbaum mit Zusatzkanten über `FindPathWeighted`, Brücken an allen Wasserquerungen |
| Weltgenerierung (W-M5) | `UMilWorldGenerator` (MilSimCore): Wert-Rauschen, Tropfenerosion, `FillSinks` (Priority Flood), `FlowAccumulation` (D8), Seen und entwässerte Becken, Flüsse mit Bett und Breite, Furten – reproduzierbar aus `FMilWorldGenParams` |
| Weltbau-Werkzeuge (W-M4) | Formende Werkzeuge an `UMilWorldDescription` (Straßen, Flüsse, Flächen, Ortschaften, Räume, `CheckWorld`); `UMilWorldEditorLibrary` (MilSimEditor) speichert, erzeugt das Vorschaubild und legt die Karte zur Beschreibung an |
| Große Karte (W-M3) | `AMilTerrainActor` streamt Geländekacheln (nah mit Kollision, fern grob) um die Interessenpunkte; `UMilWorldSubsystem` führt Interessenpunkte, Navigations-Rufer und die Fernwegplanung (`FindCoarsePath` über `MilSim::GridPath::FindPathWeighted` und `MilSim::World::TravelCost`); `UMilNavigationSystem` erlaubt "Navmesh nur um Rufer" je Karte; `UMilWorldDescription::IsTerrainClear` liefert die Sichtlinie gegen das Höhenfeld |
| Weltbau (W-M1/W-M2) | `UMilWorldDescription` (MilSimCore: Höhenfeld, Flächenkarte, Straßen, Bauwerke, Räume, `Validate`), `UMilWorldSubsystem::Build` erzeugt `AMilTerrainActor` (prozedurales Netz mit Kollision), Straßen und Bauwerke; `AMilWorldActor` baut die Karte beim Start. Höhe, Neigung und Untergrund beantwortet das Subsystem für Fahrzeugbewegung (`SlopeSpeedFactor`), `UMilSurfaceSubsystem` und `UMilNavClearanceSubsystem` |
| Drohnenabwehr (A-M12) | `UMilAirDefenseSubsystem`: Störgeräte (`ActivateJammer`/`DeactivateJammer`, `IsJammed`) trennen im Wirkradius die Funkverbindung gegnerischer Drohnen; läuft im Takt vor dem Drohnensystem. Zielgröße (`EMilAirTargetSize`, `SizeDetectionFactor`/`SizeDispersionFactor` in `MilAir`) steuert Erfassung und Streuung gegen Luftziele in `UMilCombatSubsystem` (`CanEngageAirTarget`, `AirTargetDispersion`) |
| Lufttransport | `UMilAirLiftSubsystem`: `Hook/Release` (Außenlast, Geschwindigkeitsfaktor), `DropParatroopers`, `DropSupplies` |
| Radar und Funk | `UMilVehicleSystemsSubsystem`: `SetRadarActive/IsRadarActive/FindEmittingRadar` (SEAD), Reichweiten je Fahrzeug (`SensorRangeOverride`, `RelayRangeOverride`) |
| Inhalte | `Scripts/Python/create_air_content.py` (Munition, Beladungen, Hubschrauber, Drohnen, Bomber, Transport- und Unterstützungsflugzeuge, Fliegerleittrupp) |

Tests: Core `MilSim.Core.Air.{Bands, Munition}`; PIE `MilSim.Game.Integration.{AirAltitude, AirStrike, AttackHelicopter, CloseAirSupport, Drones, Bomber, AirLift, AirSupportAircraft, AirSuperiority}`; Lastfall `MilSimPerf.Stress.Air_*`.

## Kapitel F1 Menü „Gefechtsaufstellung“ (F1-M1 … F1-M5)

| Baustein | Aufgabe |
|---|---|
| Daten | `MilScenarioSetup.h`: `FMilScenarioSetup` (Seiten, Kräfte, Optionen, Siegbedingung), `UMilMapInfo` (Aufstellungsräume), `FMilCustomForce` (Baukasten); `MilSim::Scenario::` JSON speichern/laden, `ComputeStrength`, `Footprint`, `LayoutContiguous` (Reihen, am hinteren Rand des Raums verankert), `ResolveTemplate`/`BuildCustomTemplate`/`ValidateCustomForce` |
| Aufbau | `UMilScenarioSubsystem` (Tickable World Subsystem): `BuildScenario`, KI-Aufträge, Optionen, Siegbedingung (`EvaluateVictory` 1 Hz, `GetResultText`) |
| Übergabe | `UMilGameInstance` (`GameInstanceClass`): `StartScenario` (merkt „Letzte“, öffnet die Karte), `RestartScenario`, `ReturnToMenu`, `ShouldBuildIn`; `AMilGameMode::StartPlay` baut auf; `AMilScenarioSpawner` bleibt aus |
| Oberfläche | `L_MainMenu` mit `AMilMenuGameMode`/`AMilMenuPlayerController` → `SMilMainMenu` (Slate, Bildschirmstapel per `SWidgetSwitcher`); im Spiel `SMilPauseMenu` (F10, `AMilPlayerController::TogglePauseMenu/ShowPauseMenu`), Ergebnis bei entschiedener Siegbedingung |
| Aufstellungsphase (F1-M6) | `UMilScenarioSubsystem::BeginPlacementPhase/EndPlacementPhase/MoveForce/FindForceOf` (Spieltempo 0), `SMilPlacementBar`, `AMilPlayerController::HandlePlacementClick`; Reihenfolge und Formation aus `MilSim::Scenario::DeploymentOrder/DeploymentFormation` |
| Inhalte | `Scripts/Python/create_menu_content.py` (Karteninfos `DA_Map_*`, Menükarte), `UMilSimSettings::MenuMaps` |

## Kapitel H2 Strukturen (H2-M1 … H2-M8)

| Baustein | Aufgabe |
|---|---|
| Straßen | `AMilRoadActor` (Linienzug → Navmesh-Fläche `UMilNavArea_Road`, Platzhalter-Fläche, Anmeldung beim `UMilSurfaceSubsystem`); `UMilNavFilter_Vehicle` über `UMilVehicleMovementSubsystem::GetPathFilter` (nur mit Straßen) |
| Querungen | `UMilEngineeringSubsystem::FindCrossingAt/BridgeLoadAt/PlanViaCrossing` (Brücke mit Traglast, Furt `bFord`); Fahrzeuge `PlanLandPath`/`PlanViaBridge`, Infanterie `UMilCommandSubsystem::BuildPath` + `WaterDistance` (Schwimmen) |
| Grundriss | `MilBuildingLayout.h` (MilSimCore): `MilSim::Building::Generate/Validate/FindRoomPath`, `UMilStructureDefinition::GetLayout` (zwischengespeichert), `MilStructureSlot.h` (Platz) |
| Begehbar | `UMilEngineeringSubsystem::BuildIndoorRoute/UpdateIndoorWalkers` (Besetzer laufen über den Raumgraphen), Schnittansicht `AMilStructureActor::SetCutaway` + `AMilRtsCameraPawn::UpdateCutaway` |
| Räumen | `StepRoomClearing` (Raumfolge, Türaufstellung, Handgranate/Nahkampf je Raum, Treppe als Engstelle), `GetClearedRooms/GetClearingRoom` |
| Brand | `Ignite/UpdateFires` (Wachstum, Schaden, Räumen, Ausbreitung im Wind, Rauch über `UMilSmokeSubsystem`), `AMilStructureActor::SetFireVisual` |
| Inhalte | `Scripts/Python/create_structures2_content.py` (Furt, Generator-Vorgaben, Entzündlichkeit, neue Typen, Bausteine 2.0), `create_structures2_map.py` (`L_Structures2_Test`) |

Tests: Core `MilSim.Core.Structures2.{BuildingGenerator, Catalog}`; PIE `MilSim.Game.Integration.{RoadsBridges, Ford, WalkableBuilding, RoomClearing, Fire, Structures2Map}`; Lastfall `MilSimPerf.Stress.Urban2_*`.

## Kapitel I Gliederungen (I-M1 … I-M5)

| Baustein | Aufgabe |
|---|---|
| Template | `UMilOrgTemplate::ShortName/Branch/Description/bCatalog/CatalogFaction`, `FMilOrgTemplateChild::DoctrineRole` (Rolle im Elternverband) |
| Organisation | `FMilOrgNode::Branch/ShortName`, `FMilOrganizationModel::SetTemplateInfo`, gesetzt in `MilOrgInstantiation` |
| Organigramm | `Scripts/Data/organizations.json` → `Scripts/Python/create_organizations_content.py` (Templates, Ebenenregeln, Doktrin-Ausschlüsse, Katalog, `Saved/OrgCatalog.csv`) |
| Katalog | `UMilForceCatalog` (`DA_ForceCatalog`, `GetEntriesFor(Fraktion)`), `UMilSimSettings::ForceCatalog` |
| Befehlskette | aufgesessene Verbände ab Kompanie: `ProcessPendingCommands` zerlegt nach Doktrin statt Fahrzeugpulk; `ExecuteOrder` gibt Teilaufträgen an Aufgesessene Fahrbefehle; nicht eingeteilte Unterverbände folgen hinter der Reserve (`ExecuteChain`) |
| Gattungszeichen | `UMilReportSubsystem::GetBranch` aus `FMilOrgNode::Branch`, HUD-Zeichen für Aufklärung, Flugabwehr, Sanität, Fernmelde, Führung |

Tests: Core `MilSim.Core.Organizations.{Catalog, CombatTroops, SupportTroops, CommandSupply, BrigadeCatalog}`; PIE `MilSim.Game.Integration.{PzBtl, PzGrenKp, BrigadeSpawn}`.

## Kapitel A Landstreitkräfte (A-M1 … A-M11)

| Baustein | Aufgabe |
|---|---|
| Datenmodell | `UMilVehicleDefinition::VehicleRole/Capabilities/SetupSeconds/MastHeight/HasCapability`; Station `bVehiclesOnly/bPreferAir/bAirOnly/bNeedsRadar`; Waffe `bGuided/GuidedSpeed/bFireAndForget/MinRange`; Schnee-Rückfall in `MilSim::VehicleMovement::FindSurfaceFactors` |
| Schnee (Infanterie) | `UMilMovementSubsystem::SurfaceFactors` (1 Hz gestaffelt, nur mit `UMilSurfaceSubsystem::HasVolumeWith(Snow)`), `UMilSimSettings::InfantrySnowSpeedFactor` |
| Absitzen unter Feuerschutz | `UMilCrewSubsystem::ExecuteDismount` (Fahrer/Richtschütze bleiben bei Fähigkeit `Dismount`), `FSupport`/`UpdateSupports`, Entgegenfahren in `ExecuteMount` |
| Lenkflugkörper | `UMilCombatSubsystem::LaunchGuided/StepGuided`, `FGuidedMissile`, `NumGuidanceLost`; Zielwahl nur Fahrzeuge (Soldat und Station) |
| Fahrzeugoptik | `UMilPerceptionSubsystem::UpdateSpotting`: aufgesessene Beobachter mit Sichtweite und Augenhöhe des Fahrzeugs (+ Mast) |
| Fahrzeugsysteme | `UMilVehicleSystemsSubsystem` (nach der Fahrzeugbewegung): Deichsel (`StartTow/Unhitch/GetTowSpeedFactor`), Aufbau (`IsOperational/GetSetupProgress`), Stellungswechsel (`SetRelocate`), Sensoren (`HasRadarCoverage`, Artillerieortung über `UMilCombatSubsystem::GetRecentLaunches`), Fernmelde/ELOKA (`GetCommandDelayFactor`, Peilen), Brücken (`StartLayBridge/StartRecoverBridge`) |
| Pioniersystem | `UpdateCrushing` (Pionierpanzer räumt Sperren), `UpdateMinefields` (Minenräumpanzer legt Gassen entlang der Fahrspur) |
| Befehlssystem | Faktor aus Fernmelde/ELOKA im Befehlsverzug, Kommando-Lkw als Gefechtsstand (`LostCommandPosts`); Befehle `MilSim.Command.{Tow, Unhitch, ToggleRelocate, LayBridge, RecoverBridge}` |
| Sanität | `UMilMedicalSubsystem` (Verwundete, Erste Hilfe, Sanitätsfahrzeuge, Verbandsplatz), Eingriff in `UMilUnitSubsystem::ApplyDamage`; Szenario `bWounding` |
| Lastfall | `EMilBenchmarkScenario::Mech2`, `UMilSimSettings::BenchmarkMech2Template` |

Tests: Core `MilSim.Core.Land.Catalog`; PIE `MilSim.Game.Integration.{LightVehicles, DismountCover, GuidedMissile, Recon, TowArtillery, AirDefense, CommsEW, EngineerVehicles, RecoveryMedical, LandMap}`; Lasttest `MilSimPerf.Stress.Mech2_*`.

## Kapitel D Kommandostrukturen (D-M1 … D-M8)

| Baustein | Aufgabe |
|---|---|
| `MilControlMeasure.h` (Core) | `EMilControlMeasureType`, `FMilControlMeasure`, `MilSim::ControlMeasures::{RequiredPoints, DefaultSize, Center, Outline, Contains, SignedSide, Distance, LanePoint, DefaultName}` |
| `UMilControlMeasureSubsystem` | Steuerungsmittel je Fraktion (`Add/Remove/SetSize/Find/FindNearest/GetAll`), `AMilControlMeasureActor` (Darstellung nur für die Spielerfraktion) |
| Aufträge | `EMilTaskRole::Reserve`, `FMilTacticalLane`, `MilSim::Tactics::Decompose` mit Reserveabstand und Streifen; `FMilCommandRequest::LaneStart/LaneEnd/LaneWidth`; Befehle `MilSim.Command.{Assembly, Secure, Delay}` |
| Kettenüberwachung | `UMilCommandSubsystem::FChainInfo`, `UpdateChains` (alle 40 Schritte: Verzögern, Neuplanung), `CommitReserve` (in `HandleOrderFinished`), `NumReplans` |
| Befehlsverzug | `MilCommandDelay.h` (Core: Sekunden je Ebene, Ausfallzeiten, Pfad), `FPendingCommand::ExecuteAtStep`, `UpdateCommandPosts`, `IsCommandPostOut`, `GetPendingDelaySeconds`; Schalter `AMilScenarioSettingsActor::bCommandDelay` |
| Unterstellen | `UMilOrganizationSubsystem::{AttachOrg, FindAttachParent, FormTaskForce, RestoreOrg, IsTaskForce, IsAttached, GetOriginalParent}`; Befehle `MilSim.Command.{AttachOrg, FormTaskForce, RestoreOrg}` |
| Meldungen | `UMilReportSubsystem` (1 Hz im Simulationsschritt nach den Taktiken): `AddReport`, `ReportOrg` (Hooks im Befehlssystem), `GetRecent`, `GetSituation`, `GetBranch`, `CollectSymbols`, `EchelonMark` |
| Darstellung | `AMilHUD::DrawReports` (oben rechts), `DrawTacticalSymbols` (je Kameraabstand `TacticalSymbolArmLength` ×1/×2,5/×5) |
| Führungs-KI | `MilSim::OrgAI::{DecideCommand, GroupEnemies}`, `FMilOrgAIParams::{bCommandAI, CommandInterval, AttackRatio, DelayStrength, CommandRadius, ClusterSize, RetargetDistance, DelayDistance}`, `UMilOrgAISubsystem::DecideCommandFor`, `GetCommandState`; Verbände ab Bataillon laufen nicht mehr durch den Zustandsautomaten |
| Lastfall | `EMilBenchmarkScenario::Brigade`, `UMilSimSettings::BenchmarkBrigadeTemplate` (Bataillon), Abstand ×3 (`BrigadeSpacingScale`), Ergebnisfelder `CommandAIDecisions`, `Reports` |

Tests: Core `MilSim.Core.{ControlMeasures, Missions.Decompose, CommandDelay, CommandAI}`; PIE `MilSim.Game.Integration.{ControlMeasures, CompanyMission, BattalionMission, DelayAssembly, CommandDelay, AttachTaskForce, Reports, CommandAI, CommandMap}`; Lasttest `MilSimPerf.Stress.Brigade_*`.

## Kapitel H Strukturen (H-M1 … H-M7)

| Baustein | Aufgabe |
|---|---|
| `MilStructure.h` (Core) | `EMilSlotKind`, `FMilStructureSlot::Floor/Kind`, `UMilStructureDefinition::Floors/FloorHeight/bSolid/Entrances/ExplosionRadius/ExplosionDamage/bBlocksSight/VehicleSpeedFactor/BridgeLoadTons/PlaceholderColor`, `GetTotalHeight`, `SlotLocation(..., FloorHeight)` |
| `MilSettlement.h` (Core) | `UMilSettlementBlock` (Einträge, Straßen), `MilSim::Settlement::EntryTransform` |
| `AMilStructureActor` | Wände (WorldStatic-Abfragen) bei `bSolid`/`bBlocksSight`, Navmesh-Loch bei `bSolid`, Fenster-/Türmarken, `SetRubble` (Fahrzeugsperre), `SetStandingFloors` |
| Besetzen | `UMilEngineeringSubsystem::StartOccupy`, `FOccupant` (Platz, drinnen, Anmarschauftrag), `UpdateBuildingOccupants`, `LeaveBuildings` (vor Bewegungsaufträgen im Befehlssystem), `GetBuildingMask` (Ausnahme in Folge/Abstand), verdeckte Innenplätze über `UMilCrewSubsystem::SetBuildingHidden` |
| Räumen | `StartClearing`, `FClearTask`, `UpdateClearing` (Handgranaten, `UMilCombatSubsystem::ResolveCloseCombat`), Durchbruch (`FMilStructureState::Breaches`) in `ApplyExplosion` |
| Schäden | `FMilStructureState::DamageStage/StandingFloors`, `UpdateDamageStage`, `IsSlotUsable`, `RubbleProtection`, Explosion bei Zerstörung |
| Gelände | `ConcealmentFactor` (Zielsuche, Stationen, Wahrnehmung), `VehicleSpeedFactorAt`, `BridgeLoadAt` (Fahrzeugbewegung: Wasser voraus nur ohne tragende Brücke), `UMilVehicleDefinition::WeightTons` |
| Ortschaften | `SpawnSettlementBlock` (Actors + Straßen-Untergrund) |
| Ortskampf-KI | in `UpdateAIEngineering`: `FindFreeBuildingNear`/`FindEnemyBuildingNear`; Konsolenvariable `MilSim.AI.Engineering` |
| Befehle | `MilSim.Command.{Occupy, ClearBuilding}` |
| Lastfall | `EMilBenchmarkScenario::Urban`, `UMilSimSettings::BenchmarkUrbanBuildings`, `SpawnUrban` |

Tests: Core `MilSim.Core.Structures.Catalog`; PIE `MilSim.Game.Integration.{BuildingSolid, Occupy, ClearBuilding, BuildingDamage, Terrain, SettlementBlock, SettlementMap, UrbanAI}`; Lasttest `MilSimPerf.Stress.Urban_*`.

## Kapitel Zurückgestellte Punkte (Z-M1 … Z-M7)

| Baustein | Aufgabe |
|---|---|
| Bauvorschau | `AMilBuildPreviewActor` (Platzhalter, Material `M_WaterPlaceholder` mit Color/Opacity), `AMilPlayerController::UpdateBuildPreview` (Ort am Mauszeiger, Ausrichtung vom Schwerpunkt bzw. Strg+Mausrad, Linienbau mit Shift), `UMilEngineeringSubsystem::CanPlaceStructure`/`CanPlaceArea`; `FMilCommandRequest::bHasTargetYaw`/`TargetYaw` |
| `MilSmoke.h` (Core) | `FMilSmokeParams` (in `UMilSimSettings::Smoke`), `MilSim::Smoke::FCloud`, `Advance` (Wachsen, Wind, Ausdünnen), `BlocksSegment` (2D-Abstand Strecke–Mitte, Höhe) |
| `UMilSmokeSubsystem` | Wolken (`AddCloud`, `SimulateStep` im Pionierabschnitt, `BlocksSight`), Darstellung `AMilSmokeActor` (5 Kugeln, 5 Hz); Wind aus `AMilScenarioSettingsActor` (ohne Actor 1 m/s nach +X) |
| Sichtsperre | `UMilCombatSubsystem::HasLineOfSight(From, To, bSmokeBlocks = true)` (Splitterdeckung ohne Rauch), Wahrnehmung (`UMilPerceptionSubsystem`) vor dem Welt-Strahl, Fernzündung |
| Nebel | `FMilUnitCombat::SmokeGrenades` (aus `UMilUnitDefinition::SmokeGrenadeCount`), `ThrowSmoke`, `FMilGrenade::bSmoke`, `FMilFireMission::bSmoke` (Parameter `MilSim.Ammo.Smoke`), Befehl `MilSim.Command.Smoke` |
| Kettenfahrzeug | `FMilVehicleMovementParams::bTracked/PivotYawRateDegrees/PivotHeadingDegrees` in `MilSim::VehicleMovement::Step`; `UMilEngineeringSubsystem::UpdateCrushing` (Draht = `EMilObstacleNav::Costly`), `DestroyStructure` |
| Panzer | `FMilWeaponStationDef::bPreferVehicles/GunnerFromStation/bNeedsLoader/NoLoaderCycleFactor`, Sitzrolle `MilSim.SeatRole.Loader`, Sprenggranate über `UMilAmmoDefinition::SplashRadius` (`ApplyBlast` am Einschlag), `UMilVehicleDefinition::SmokeLauncherSalvos` + `FMilVehicleRuntime::SmokeSalvosUsed` (in `ApplyVehicleHit`), Waffenkategorie `MilSim.WeaponClass.Cannon` (Bauwerksbedrohung wie Panzerabwehr) |
| Minen verlegen | `UMilEngineeringSubsystem::StartLayMines` (`FLayTask`, `UpdateLaying`), `TakeSupply`/`HasSupplyNear`, Schützenminen `UpdateAntiPersonnelMines` (Raster um das Feld, Leger ausgenommen), `AntiPersonnelMinesAllowed`; Befehl `MilSim.Command.LayMines` (Parameter = Gut) |
| Sprengfallen | `EMilIEDTrigger::Remote`, `StartPlaceIED` (`FPlaceTask`, `UpdatePlacing`), `DetonateRemote`, `HasRemoteIEDs`; Befehle `MilSim.Command.PlaceIED` (Parameter `MilSim.IEDTrigger.*`), `MilSim.Command.Detonate` |
| Pionier-KI | Minenfeld vor der Stellung (`AIMineOrgs`), vor dem Eingraben; läuft auch ohne Bauwerke, höchstens `AIBuildsPerUpdate` neue Aufträge je Prüfung |
| Lastfall | `EMilBenchmarkScenario::Armor`, `UMilSimSettings::BenchmarkArmorTemplate` (`DA_Org_PlatoonArmor`), `SpawnSmokeScreens` |

Tests: Core `MilSim.Core.Smoke`; PIE `MilSim.Game.Integration.{BuildPlacement, Smoke, TrackedVehicle, Tank, LayMines, PlayerIED, AIMines, DeferredMap}`; Lasttest `MilSimPerf.Stress.Armor_*`.

## Kapitel Leistung (L-M1 … L-M5)

| Baustein | Aufgabe |
|---|---|
| Profiler | zusätzliche Abschnitte je System (Wahrnehmung, Moral, Deckung, Logistik, Pioniere, Waffenstationen, Zusatzwaffen, Spur, Umwegplanung, Folge-Prüfung) |
| Zielsuche | `FMilUnitCombat::RetainedSearches`, `UMilCombatSubsystem::MaxRetainedSearches`, Konsolenvariable `MilSim.Combat.RetainTargets`; Teilauswahl der besten Kandidaten |
| `FMilSpatialGrid` | flache Speicherung: `FEntry` (Zellschlüssel, Index) nach (Zelle, Index) sortiert, Einfügesortierung ab dem zweiten Aufbau, `FRange` je Zelle in einer Map mit gemischtem Hash; Abfragen unverändert (aufsteigend sortiert) |
| Formationsfolge | Umwegplanung berechnet Plätze nur bei Bedarf |

## Pioniere, Feldbefestigung und Sperren (ENG-M1 … ENG-M7)

| Baustein | Aufgabe |
|---|---|
| `MilStructure.h` (Core) | `UMilStructureDefinition`, `FMilStructureProtection` (Schutz bzw. Bauwerksschaden je `EMilStructureThreat`), `FMilStructureSlot`, `EMilObstacleNav`; `MilSim::Structure::ThreatFor`/`Contains`/`SlotLocation`/`DamageFactor`/`MineTriggerChance` |
| `UMilEngineeringSubsystem` | Bauwerke (`RegisterStructure`, `UpdateOccupancy`, `DamageFactor`, `ApplyExplosion`, `OnStructureDestroyed`), Bauen (`StartBuild`, `FBuildTask`, Material), Minenfelder (`RegisterMinefield`, Auslösung, Aufklären, `StartClearLane`, `IsInClearedLane`), IEDs (`RegisterIED`, Auslösung, Erkennen, `StartDefuse`), Wegfindung (`AvoidKnownMinefields` in `UMilVehicleMovementSubsystem`), Pionier-KI (`UpdateAIEngineering`, 10 s); Takt 0,5 s vor dem Kampf |
| Actors | `AMilStructureActor` (Darstellung, Navmesh-Box für Sperren), `AMilMinefieldActor`, `AMilIEDActor` (unsichtbare Szenario-Anker) |
| Navmesh | `UMilNavArea_VehicleBlocked` (nur Agent Vehicle), `UMilNavArea_Wire` (teuer); Laufzeit-Navmesh `Dynamic` |
| Kampf | Schutzfaktor in Treffer- und Sprengwirkung, `ApplyExplosion` an Bauwerken, `ApplyMineHit`, `DetonateAt` |
| Befehle | `MilSim.Command.{Build, ClearLane, Defuse}`; Sprengen über die vorhandene Zusatzwaffe (Sprengladung an einen Ort) |

Tests: Core `MilSim.Core.Engineering.Structure`; PIE `MilSim.Game.Integration.{Trench, Build, Bunker, TankTrap, Minefield, IED, EngineeringAI, EngineeringMap}`; Lasttest `MilSimPerf.Stress.Fortified_*`.

## Logistik (Phase 6, P6-M1 … P6-M7)

| Baustein | Aufgabe |
|---|---|
| `MilSupply.h` (Core) | `UMilSupplyDefinition`, `FMilInventory`/`FMilInventoryItem`, `FMilSupplyCatalog` (Gewicht, Volumen, `ForAmmo`, `ForWeaponClass`, `MaxAddable`), `MilSim::Supply::SoldierNeed`/`RefillMagazines`/`RoundsFraction` |
| Laderaum | `FMilVehicleCargoParams` (`CapacityKg`, `CapacityM3`, `AllowedSupplies`, `InitialCargo` = Sollbeladung), `FMilVehicleRuntime::Cargo` |
| `UMilLogisticsSubsystem` | Katalog aus `UMilSimSettings::SupplyDefinitions`; Depots (`RegisterDepot`, `FindDepotAt`, `OnDepotCaptured`); `ResupplyArea` (Kandidaten über das Raumraster der Simulation); Laden/Entladen (`StartLoading`); Versorgen (`StartResupply`, `FResupplyTask`, Phasen `EMilResupplyPhase`); Instandsetzen (`StartRepair`, `UpdateRepairs`); Versorgungslage (`GetOrgSupplyStatus`); Weitergeben (`ShareAmmoInOrgs`, 2 s); Logistik-KI (`UpdateAILogistics`, 5 s, nur KI-Seiten); Takt 0,5 s im Kampfblock des Simulationsschritts |
| `AMilDepotActor` | Szenario-Anker (Name, Fraktion, Ladebereich, Startbestand), Platzhalter-Würfel, Beschriftung bei Einnahme (Ereignis, kein Tick) |
| Befehle | `MilSim.Command.{Load, Unload, Resupply, Repair}` über den normalen Befehlsweg; Verfügbarkeit in `GetAvailableCommands` |
| Org-KI | `FMilOrgAIPerception::AmmoFraction`, `FMilOrgAIParams::WithdrawAmmoFraction`; Logistik-/Instandsetzungstrupps (Doktrin-Rolle) nicht im Gefechtsautomaten |
| Anzeige | Baum (Mun/Kst/beschädigt, laufender Auftrag), Depotabschnitt im Panel, Fahrzeugliste mit Ladung, HUD-Warnung, Minimap (Depots, Linie Versorger → Verband) |

Tests: Core `MilSim.Core.Logistics.Supply`, `MilSim.Core.OrgAI.LowAmmo`; PIE `MilSim.Game.Integration.{Depot, SupplyVehicles, Resupply, Repair, AILogistics, LogisticsMap}`; Lasttest `MilSimPerf.Stress.Supply_*`.

## Kapitel Korrekturen (K-M1 … K-M7)

| Baustein | Aufgabe |
|---|---|
| Kurvenlaufen (K-M1) | `MilFormationTrail.h` (Core): `FTrail` (Spur, `Record`, `PointAt` per Binärsuche, `UpdateStraightness` mit 10°-Grenze), `TrailSlot`; `UMilFormationSubsystem::UpdateTrails` (Spur je Anker, Wurzel = `ChainRootIndex`, nur auf dem Marsch), `SlotFor` als `MilSim::Movement::ISlotProvider` im `FollowStep` |
| Formationswechsel (K-M2) | `AssignNearestSlots` mit Paartausch; `ResolveSeparation(…, Remaining)`: zwei laufende Soldaten – der mit größerem Restweg weicht aus; Restweg aus `FollowStep(OutRemaining)` bzw. bis zum Pfadende |
| Einsatzregel (K-M3) | `FMilOrgNode::ROE`, `FMilOrganizationModel::SetOrgROE`/`ResolveROE`, `FMilUnitCombat::bROEOverride`; `UMilCommandSubsystem::ExecuteROECommand`/`RefreshROE`/`DescribeROE`; `FMilCommandRequest::bTemporaryROE` (Taktik, KI) |
| Befehlsleiste (K-M4) | `SMilCommandBar`, `SMilTopBar` (privat, Slate); `UMilCommandSubsystem::GetAvailableCommands`; `AMilPlayerController::GetSelectionSummary`/`SubmitBarCommand` |
| Fahrzeugbaum (K-M5) | `MilVehicleList.h` (`FMilVehicleListEntry`, `MilSim::VehicleList::Build`, Filter); Reiter im `SMilOrgTreePanel` |
| Feuerauftrag an Waffe (K-M6) | `UMilCombatSubsystem::CollectFireSupport`/`FFireSupportOption`, `RequestFireMission(…, PreferredUnit, PreferredVehicle)`; `AMilPlayerController::GetFireSupportChoices`/`SelectFireSupport` |

Tests: Core `MilSim.Core.Corrections.FormationTrail`; PIE `MilSim.Game.Integration.{FormationCurve, FormationChange, ROEInheritance, CommandAvailability, VehicleList}`.

## Ausrüstung und Spezialisierung (E-M1 … E-M10)

| Baustein | Aufgabe |
|---|---|
| Stärke (E-M1) | `UMilUnitSubsystem::ComputeStrength`/`ComputeFactionStrengths` (Soll, Ist, verwundet, kampfunfähig, gefallen, gefangen); HUD oben Mitte, Panel-Baum mit Ampel, Details |
| Trefferzonen/Schutz (E-M2) | `EMilHitZone`, `FMilHitZoneParams` (Einstellungen `HitZones`), `MilSim::CloseCombat::RollHitZone`/`ProtectedDamage`; `FMilUnitProtection` (Helm, Weste, Gewicht) in `FMilUnitStats`; `UMilCombatSubsystem::ProtectDamage` je Treffer (Zufall des Getroffenen, reproduzierbar); Gewicht mindert die Geschwindigkeit in `CreateUnit` |
| Flugbahnen (E-M3) | `MilSim::Shell` (`MilBallisticShell.h`): `Step` (Schwerkraft, Widerstand), `VelocityForAngle`, `VelocityForSpeed` (flach/steil), `FlightTime`. Alle berechneten Geschosse liegen in `UMilCombatSubsystem::Grenades` (`FMilGrenade`: Bahn, Ziel, Waffe, Schütze, Fahrzeugtreffer); `StepGrenades` mit 4 Unterschritten, Strahl gegen WorldStatic nur bis 30 m über Mündung/Ziel, Fahrzeugstrahl für flache Geschosse (eigenes Fahrzeug ausgenommen), Leuchtkugel zündet im Sinkflug am Zielpunkt |
| Darstellung (E-M4) | `UMilEffectSubsystem` bindet `OnExplosion`, `OnFlare`, `OnSignal`, `OnShellLaunched`: `AMilExplosionRingActor` (Würfelring, Farbe/Dauer), `AMilFlareActor` (Kugel + Punktlicht, sinkt), Debug (`MilSim.Debug.ShowImpacts`): grüner Zylinder um den Einschlag (≥ 5 m), gelber Abschuss; Geschosse im Flug in `UMilCombatSubsystem::DrawDebug` |
| Fahrzeugschaden (E-M5) | `FMilWeaponStats::WeaponClass`, `UMilVehicleDefinition::ProtectionClass`/`WeaponClassDamageFactors`/`bArmorRequiresPenetration`/`CatastrophicDamage`, `FMilVehicleArmor::ForShotDirection`, `MilSim::VehicleDamage::ApplyHit(…, WeaponClass, SideArmor)`; Handgranaten-/Sprengsplitter schädigen Fahrzeuge im Radius |
| Zusatzwaffe (E-M6) | `FMilSecondaryWeaponParams` an `UMilWeaponDefinition::Secondary` (Wirkung `EMilSecondaryEffect`, Sprengwerte, Leuchtkugel/Signal, Legen/Zünder, Bereitmachen/Pause, Selbsteinsatz, Steilfeuer-Werte); Fragment `FMilUnitSecondary` (Definition, Bestand, Phase Aim/Approach/Place/Withdraw, Steilfeuer-Auftrag `FMilFireMission`, Aufbau) im Einheitenspeicher, Zuweisung `UMilUnitSubsystem::SetSecondaryWeapon` (aus `UMilUnitDefinition::SecondaryWeapon`); Logik in `MilCombatSecondary.cpp`: `UpdateSecondary` (nach dem Nahkampf, setzt die Ansturm-Maske für Pioniere), `OrderSecondary`, `FindAutoSecondaryTarget` (gestaffelt 0,5 s), `LaunchShell`, `ExplodeSecondary`, `DetonateCharge`, `ApplyBlast` (gemeinsame Sprengwirkung); Leuchtkugeln melden Gegner im Umkreis alle 0,5 s an die Wahrnehmung; Befehl `MilSim.Command.Secondary` (Parameter = Waffenkategorie) |
| Spezialisierungen (E-M7) | `UMilUnitDefinition::Abilities` (`MilSim.Ability.*`), `UMilUnitSubsystem::FindDefinition`/`HasAnyAbility` (Definitionen je Asset-ID); Sitzregel `FMilVehicleSeatDef::RequiredAbilities` über `MilSim::Crew::AssignSeats/ComputeReplacements(…, CanTake)` und `UMilCrewSubsystem::CanTakeSeat` (auch Sitzwechsel); `FMilWeaponStats::SuppressionFactor` (Beinahetreffer) und `PreferredTargetRoles`/`PreferredTargetFactor` (Zielwahl); `FMilPerceptionParams::ConcealmentFactor` in `DetectionRange` |
| Steilfeuer (E-M8) | `UMilCombatSubsystem::RequestFireMission` (Kandidaten: Soldaten mit `bIndirect`-Zusatzwaffe, Fahrzeug-Waffenstationen mit `bIndirect`-Waffe; Reichweite inkl. Mindestschussweite, Funker oder Rufweite; freie zuerst, dann nächste zum Ziel), `UpdateMortar` (Aufbau, Bedienung `HasMortarCrew`, Takt, Einschießen), Geschütz in `UpdateStations` (nur Feueraufträge), `MissionDispersion` (Einschießen × Signalmarke); `FFireMissionReport` für die HUD-Rückmeldung; Befehl `MilSim.Command.FireMission` als **Sofortbefehl ohne Auftrag** (behält laufende Aufträge) |
| Gruppierungen (E-M9) | `UMilOrgTemplate::DoctrineRole` → `FMilOrgNode::DoctrineRole` (`SetDoctrineRole`), `FMilTacticalChild::Role`, `FMilDoctrineTask::PreferredRoles`/`ExcludedRoles` in `MilSim::Tactics::Decompose` (Unterstützung bevorzugt Rolle, dann entferntester; ausgeschlossene erhalten keinen Teilauftrag) |
| KI (E-M10) | `MilSim::OrgAI::ShouldRequestFireSupport` (Kontakt, Gegner um den Schwerpunkt nach Kontakten der Fraktion `EnemiesAtTarget`, Mindestentfernung, Pause je Verband) → Befehl Feueranforderung; Panzerabwehr, Granatpistole, Scharfschütze wirken über den Selbsteinsatz bzw. die Zielwahl |
| Minimap | `MilSim::Minimap::FLayout`/`MakeLayout` (Core, +X oben), `UMilMinimapSubsystem` (Ausschnitt aus NavMeshBoundsVolumes, sonst Einheiten + 100 m; Hindernisse aus statischen Meshes; Bodenhöhe), `AMilHUD::DrawMinimap` (ein Punkt je Bildpunkt und Durchgang, Gegner nur als Kontakte der Spielerfraktion, Kamerablickfeld), `AMilPlayerController::GetMinimapWorldAt` (Linksklick/Ziehen = Kamera, Rechtsklick/Zielklick = Kartenort über `ResolveCursorContext`) |
| Szenario | `AMilScenarioSpawner::bMountOnSpawn` (sofort aufsitzen, z. B. Geschützbedienung) |

Tests: Core `MilSim.Core.Equipment.{Basics, Specialization, DoctrineRoles, AIFireSupport}`, `MilSim.Core.Minimap.Layout`; PIE `MilSim.Game.Integration.{Strength, BodyArmor, VehicleWeaponClass, AntiTank, Demolition, SignalWeapons, Specialization, SeatRule, Mortar, Artillery, Groupings, AIFireSupport, FireSupportMap}`; Lasttest `MilSimPerf.Stress.Combined_*`.

Grenzen: keine Rauchwolke/Sichtsperre; Panzerfaust ohne Vorhalt; Pionier/Ansturm ohne Wegfindung; ein Mörser je Mörsertrupp (Zusatzwaffe des Mörserschützen); Geschütz ohne Zugmittel, nur flache Bahn; kein Funknetz; geschützte Fahrzeugklassen nur in den Daten; Minimap-Hindernisse achsenparallel.

## Nahkampf und Erfahrung (N-M1 … N-M8)

| Baustein | Aufgabe |
|---|---|
| `MilExperience.h` (Core) | `UMilExperienceDefinition` (Stufen mit Schwelle und Faktoren, Standardstufe, Gewinn), `FMilExperienceFactors` (Streuung, Reaktion, Unterdrückung, Moralverlust, Erkennung, Nahkampf), Fragment `FMilUnitExperience` (Punkte, Stufe, Faktoren) im Einheitenspeicher; `LevelForPoints`, `SetLevel`, `AddPoints` |
| Stufen (Daten `DA_Experience_Default`) | Rekrut (0 Punkte), Regulär (10, alle Faktoren 1,0 = bisheriges Verhalten), Erfahren (30), Veteran (70), Elite (150); Spreizung Rekrut … Elite: Streuung ×1,4 … ×0,6, Reaktion ×1,5 … ×0,7, Unterdrückung/Moralverlust ×1,3 … ×0,6, Erkennung ×0,9 … ×1,1, Nahkampf ×0,7 … ×1,5; Startstufe `UMilUnitDefinition::StartExperienceLevel` (-1 = Standard) |
| Wirkung (N-M2) | Streuung in `ResolveShot`, Zielsuch-Intervall, Haltungswechsel (Posture-Tick), Nachladen (Dauer beim Start), Zuwachs der Unterdrückung (Beinahetreffer, Explosion), Moralverlust (Ausfälle, Führerverlust), Sichtweite (Zielsuche, Aufklärung) – jeweils an der vorhandenen Stelle, keine neue Schleife |
| Gewinn (N-M3) | Kampfsystem: Treffer mit Wirkung (1), Handgranaten-Ausfälle, gewonnene Nahkämpfe (4); `UMilExperienceSubsystem` (1 Hz): Zeit unter Beschuss (0,1/s ab Unterdrückung 0,1), überstandenes Gefecht (oberster Verband ≥ 5 s im Kontakt, danach 15 s ruhig: 8 je Überlebendem); `UMilUnitSubsystem::AddExperience` → Aufstieg, `OnExperienceLevelUp` |
| Handgranaten (N-M4) | `FMilGrenadeParams` (Einstellungen: 30 m, 1,5 s, tödlich 3 m, Splitter 10 m, Schaden 150, Deckung/liegend ×0,5, Unterdrückung 0,8, Wurfpause 4 s); Bestand `FMilUnitCombat::Grenades` aus `UMilUnitDefinition::GrenadeCount` (2); `UMilCombatSubsystem::ThrowGrenade` (Reichweite, Bestand, Pause, **keine Eigenen im Splitterradius**, Wurfstreuung 8 cm/m × Erfahrung, reproduzierbar), Explosion: Rasterabfrage, Schaden nach Abstand, Deckung = Sichtlinie Explosion → Körper blockiert; Befehl `MilSim.Command.Grenade` (die zwei nächsten Soldaten werfen) |
| Nahkampf (N-M5) | `FMilCloseCombatParams` (automatisch ≤ 5 m, Befehl ≤ 30 m, Auflösung ≤ 1,5 m, Haltung kniend 0,8/liegend 0,5, Flanke ×1,5 ab 100°, je weiterem Angreifer +0,5); `FMilUnitCombat::CloseCombatTarget`; Ansturm direkt auf den Gegner (Maske: keine Formationsfolge/Abstandshaltung), Auflösung `MilSim::CloseCombat::Resolve` mit p = A/(A+D): Gegner aus 0,8 p, beide verwundet 0,2 p, abgewehrt bzw. Angreifer aus je 0,5 (1 − p); Befehl `MilSim.Command.CloseCombat` |
| Aufgeben (N-M6) | Zustand `MilSim.Condition.Captured` (`UMilUnitSubsystem::CaptureUnit`): nicht handlungsfähig, kein Ziel, kein Schaden mehr, zählt als Ausfall (Formation, Moral, Kontakte); gebrochener Gegner verliert einen Nahkampf → ergibt sich; ohne Ausweg (`UMilMoraleSubsystem`, 1 Hz): gebrochen, ≥ 2 Gegner näher als 15 m, kein Kamerad näher als 30 m; Darstellung blass |
| Einbruch (N-M7) | `FMilTacticPhase::bCloseAssault` (Angriff: Phase „Einbruch“, beginnt bei Gegner näher als 25 m); markierte Soldaten (`SetCloseAssault`) gehen unter 5 m in den Nahkampf, sonst werfen sie Handgranaten auf Gegner in Deckung bzw. liegend jenseits des Splitterradius; KI: Stärkevergleich × mittlere Kampfkraft nach Erfahrung (1 / Streuung) |
| Bedienung | Panel-Abschnitt „Taktik“: „Handgranate“ (Rechtsklick Ort), „Nahkampf“ (Rechtsklick Gegner); Details: Erfahrung (Stufe, Punkte), Handgranaten, „im Nahkampf“; bei mehreren Soldaten Anzahl je Stufe |

Grenzen: kein HUD-Symbol für die Stufe (Panel); Nahkampf ohne Animation (Platzhalter: Ansturm, Log); Gefangene bleiben stehen (Bewachung/Abtransport mit der Logistik); Handgranaten ohne Flugbahn-Darstellung.

## Taktikkapitel (T-M1 … T-M9)

| Baustein | Aufgabe |
|---|---|
| `MilTactic.h` (Core) | `UMilTacticDefinition` (Phasen, Ebenen, Sprunglänge, Überwachungsweite, Abschnittsabstand, Deckungssuche, Feuereröffnungsentfernung, Stellungsabstand, Auslöser Verzögern, Beobachtungsweite); `FMilTacticPhase` (Verhalten Move/Bound/Defend/Delay/Observe, schnell, Einsatzregel, Wechselbedingungen); reine Funktionen `FindTransition`, `SplitInTwo`, `ComputeBoundStep`, `ComputeDelayPositions`, `ComputeSectorPositions` |
| `UMilTacticSubsystem` (Game) | Eingang Befehl `MilSim.Command.Tactic` (Parameter = Taktik, Ziel = Ort) über `UMilCommandSubsystem::OnTacticCommand` (keine Abhängigkeit Befehle → Taktik); je Taktik eine Operation (Teile, Phase, eigene Teilaufträge); Prüfung alle 5 Schritte (0,25 s) nach der Verbands-KI; erteilt normale Befehle (Bewegen, Verteidigen, Halten, Beobachten, Niederhalten, Einsatzregel); Abbruch, sobald die Mehrheit der Einheiten einen fremden Auftrag ausführt; nur frische Kontakte (≤ 10 s) zählen |
| Verhalten | **Move** (alle zum Ziel); **Bound** (zwei Teile nach Seitenlage: Untereinheiten bzw. Hälften; der bewegte Teil springt am überwachenden vorbei um die Sprunglänge, der überwachende hält den nächsten bekannten Gegner in Überwachungsweite nieder bzw. hält mit Feuer frei; Wechsel bei Ankunft, fertig an der Ziellinie); **Defend** (Abschnitte quer zur Front zum nächsten Kontakt, an Deckungspunkte gerückt, „Feuer halten“ bis Gegner in Feuereröffnungsentfernung oder Unterdrückung > 0,2); **Delay** (Stellungsfolge vom Standort zum Ziel; je Stellung verteidigen; bei Gegner näher als Auslöser oder Verlusten seit Ankunft ≥ Anteil schnell zur nächsten); **Observe** (Beobachten-Auftrag: liegend, Feuer halten; neue Kontakte in Beobachtungsweite melden – Log, `OnContactReported`; bei Unterdrückung oder wenn ein Gegner einen Beobachter als Ziel hat: Feuer frei) |
| Feuerarten | `FMilUnitCombat::FireMode` (Normal/Suppress/Neutralize), `FireLocation`, `FireRadius`, `FireModeSeconds`; **Niederhalten** (`Command_Suppress`, dauerhaft, hält an): Feuer auf das befohlene Ziel bzw. ohne Sicht auf einen zufälligen Punkt im Bereich (8 m, reproduzierbar je Einheit) alle 2,5 s, auch bei „Feuer halten“; Ort folgt dem Ziel, solange die Fraktion es sieht; **Unterdrücken** (`Command_Neutralize`, Auftrag sofort erfüllt): 8 s Feuerschlag auf ein erkanntes Ziel, Abklingzeit × 0,5; Feuerart endet mit jedem neuen Auftrag bzw. Stopp |
| KI (`MilOrgAI`) | `FMilOrgAIParams::bUseTactics`, `AttackTactic`/`WithdrawTactic`/`DefendTactic`, `SuppressSupportRange`; Gegnerstärke = max(eigene Ziele, frische Kontakte im Unterstützungsradius); überlegen → überschlagend angreifen, unterlegen bei Kontakt bzw. im Angriff → Verteidigen, Verluste → überschlagend ausweichen, Unterstützung in Reichweite → Niederhalten; Taktik als `OrderType = Command_Tactic` + `OrderParameter` (auch beim Zurückhalten fürs Aufsitzen) |
| Bedienung | Panel-Abschnitt „Taktik“ (erlaubte Taktiken der Auswahl, Niederhalten, Unterdrücken): scharf schalten, Rechtsklick liefert Ort bzw. Gegner (`AMilPlayerController::ArmCommand`); **Alt + Rechtsklick** = Niederhalten (Gegner) bzw. Feuer auf Ort (Boden); HUD-Zeile „Taktik: …“ (`DescribeOperation`) |
| Lastfall Tactics | `EMilBenchmarkScenario::Tactics`: Seite 0 greift je Verband überschlagend 200 m nach vorn an, Seite 1 verteidigt am Ort |

Grenzen: ein Zielpunkt je Taktik (Ausweich-/Verzögerungsstellungen werden berechnet, kein zweiter Klick); Überschlagen nur für Infanterie (Fahrzeuge fahren mit ihrer Fahrzeugformation); Abschnitte ohne Gelände-/Sichtfeldbewertung; Beobachten ohne Sichtkegel; KI wählt Verzögern und Beobachten nicht selbst.

## Formationskapitel (F-M1 … F-M6)

| Baustein | Aufgabe |
|---|---|
| Katalog je Ebene | `UMilEchelonDefinition::AllowedFormations`/`AllowedVehicleFormations` (Reihenfolge = Tasten/Anzeige), `DefaultVehicleFormation`; `UMilFormationSubsystem::GetAllowedFormations`/`IsFormationAllowed`; `SetFormation` wird bei der Annahme abgelehnt (`FormationNotAllowed`), wenn kein gewählter Verband die Form darf; gewählte, aber nicht (mehr) erlaubte Formen → Ebenenstandard (`GetEffectiveFormationTag`) |
| Definition | `UMilFormationDefinition`: `bVehicleFormation`, `bStationaryOnly`, `MovingFormation` (leer = Ebenenstandard), `Hint`; `FMilFormationParams`: `Facing` (Front/Outward/Sectors/Flanks), `bFlattenSubunits`, `Columns`, `Jitter`, Laufzeit-`Seed` (aus der Verbands-ID) |
| Neue Formen (`EMilFormationShape`) | `File` (Schützenreihe: Zickzack, Führer nach dem ersten Drittel), `Cluster` (Schützenrudel: zwei versetzte Reihen, Führer Mitte), `Diamond`, `Perimeter` (Ring, ab 5 Elementen Führer in der Mitte), `FileBlock` (Zug-Kolonne 3 × n), `Dispersed` (Raster mit reproduzierbarem Versatz); `LayoutElements(..., OutFacings)` liefert die Blickrichtung je Platz |
| Untereinheiten auflösen | `bFlattenSubunits`: alle Einheiten des Teilbaums als Einzel-Elemente (Gruppe ordnet beide Trupps gemeinsam, Zug-Kolonne alle Soldaten); Stellvertreter = Führer der letzten Untereinheit, in der Schützenreihe fest hinten (nicht nach Lage getauscht) |
| Blickrichtung je Platz | `FFollowAssignment`/`FFollowEntry::FacingOffset`; Folger drehen sich im Stand auf Ankerrichtung + Platzrichtung (nur Einzel-Einheiten, Anker behalten die Front); `SnapOrgToFormation` übernimmt sie; wirkt auf die Darstellung, nicht auf Zielwahl/Wahrnehmung |
| Ersatzform in Bewegung | Formen „nur im Stand“ (360°): Formationswurzeln werden bei der Neuberechnung gesammelt; alle 5 Schritte prüft `UpdateStationaryForms`, ob der Anker einen Pfad läuft → Neuberechnung mit der Ersatzform bzw. nach Ankunft wieder mit der gewählten Form; `GetActiveFormationTag` |
| Fahrzeugformationen | `FMilVehicleFormationOrder` (Form, Form in Fahrt, nur im Stand) aus `GetVehicleFormationOrder`; `UMilVehicleMovementSubsystem::ExecuteFormationMove` (nur Landfahrzeuge; Boote/Luftfahrzeuge wie bisher nebeneinander): **Kolonne** = vorderstes Fahrzeug führt, die anderen scheren in seine Spur ein (Punkt weiter als 2 Wenderadien) und halten über `FMilVehicleMotion::FollowVehicle` Abstand (unter halbem Abstand Halt); andere Formen fahren Plätze aus `LayoutElements` an (Mittelpunkt aufs Ziel, nächste Plätze) und richten sich am Platz aus (`FinalYaw`, vereinfacht auf der Stelle); Formen „nur im Stand“ fahren in der Ersatzform, `PendingPlacements` stellt sie nach Ankunft auf; Formationswechsel im Stand stellt sofort um |
| Befehle | Fahrbefehle nutzen die Fahrzeugformation des gemeinsamen Verbandes (`CollectFormationOrgs`); reine Fahrzeugauswahl → gemeinsamer Verband der führenden Gruppen |
| Anzeige | `AMilPlayerController::GetFormationChoices` (Schnittmenge der Kataloge, aktive Form, Ersatzform), `RequestFormation`; Panel-Abschnitt „Formation“ (Schaltflächen, neu aufgebaut nur bei Änderung), HUD-Zeile; Tasten Ziffernblock 1 … n bzw. Strg + Ziffernblock (Fahrzeuge) |
| Wasser sichtbar | `AMilSurfaceVolume` mit Untergrund Wasser zeigt eine Wasserfläche (`UMilSimSettings::WaterMaterial`, Platzhalter `M_WaterPlaceholder`, halbtransparent) und einen sandfarbenen Uferstreifen (`ShoreWidth`), ohne Kollision/Navmesh-Einfluss; Ziel im Wasser ohne Boot wird mit Hinweis abgelehnt (`ClassifyWaterTarget`) |
| Feuerdisziplin | nach „eigene Leute in der Schusslinie“ prüft der Schütze erst nach 10 Schritten (0,5 s) erneut (`FriendlyBlockSteps`) – tiefe Formationen kosteten sonst jeden Schritt eine Segmentabfrage |

Grenzen: Fahrzeuge weichen sich weiter nicht aus (Kolonne hält nur Abstand zum Vorderfahrzeug); Ausrichten am Platz auf der Stelle; Blickrichtung ohne Sichtkegel; keine automatische Formationswahl durch die KI.

## Wasser und Luft (Phase 5, P5-M6/P5-M7)

| Baustein | Aufgabe |
|---|---|
| `MilGridPath.h` (Core) | A* mit 8 Nachbarn auf einem Zellraster, Passierbarkeit über Rückruf, begrenzt (`MaxNodes`), Glättung über freie Rasterlinien, `FindNearestPassable` (Ringsuche) |
| Wasser | Untergrund `MilSim.Surface.Water` (`AMilSurfaceVolume`); Wasser-Volumen sperren das Navmesh (NavArea_Null, schon in `OnConstruction`, sonst verzögerte Deckungspunkte) → Soldaten und Landfahrzeuge planen nicht hinein, Landfahrzeuge halten zusätzlich am Wasserrand (Blick voraus) |
| Boot (`UMilVehicleMovementSubsystem`) | `FindWaterPath` über Wasserzellen (5 m), Ziel an Land → nächster Wasserpunkt (Anlegen am Ufer); fährt nur auf Wasser; beim Erzeugen ins nächste Wasser gesetzt (`UMilOrganizationSubsystem`, bis 150 m) |
| Ein-/Aussteigen Boot | nur bei Stillstand; Aussteigende werden auf die nächste Landzelle gesetzt, ohne erreichbares Ufer wird abgelehnt (Log) |
| `MilFlight.h` (Core) | Flugmodell ohne Physik: senkrecht auf Übergangshöhe (halbe Reiseflughöhe), dann Reiseflughöhe zum Ziel (Drehen auf der Stelle, Beschleunigung/Bremsweg), Schweben, senkrecht landen; ohne Pilot/Kraftstoff bzw. zerstört Notlandung; `IsLandingZoneValid` |
| Daten | `FMilVehicleFlightParams` (Reiseflughöhe 30 m, Steig-/Sinkrate, Gierrate, Landeradius 9 m, max. Bodenabweichung 1 m); `FMilVehicleMotion::Altitude`/`bAirborne` |
| Landeplatz | `FindLandingZone`: Ziel, sonst Ringe 15–75 m in 8 Richtungen; Bodenproben im Landeradius innerhalb der Abweichung, keine Hindernisse/Fahrzeuge |
| Ein-/Aussteigen Hubschrauber | nur gelandet; Abgesetzte stehen am Landeplatz |

Grenzen: Wasser nur als Volumen (kein Wellengang, keine Strömung, Ufer = Zellrand); Hubschrauber fliegt gerade Linien in fester Höhe über Grund (keine Hindernisvermeidung in der Luft, kein Beschuss-Ausweichen).

## Fahrzeuge in der Verbands-KI (Phase 5, P5-M8)

| Baustein | Aufgabe |
|---|---|
| `MilOrgAI` (Core), Fahrzeug-Teil in `Decide` | Bewegung weiter als `MountDistance` (150 m) und Fahrzeug fahrbereit → erst aufsitzen (`bMount`), Bewegung wartet (`bAwaitingMount`) bis niemand mehr einsteigt (`BoardingUnits` = 0) oder `MountTimeout` (40 s); bei Kontakt `bDismountKeepCrew` (Mitfahrer steigen ab, Fahrer und Schützen bleiben); ausgefallenes Fahrzeug → `bDismountDisabled`; abschaltbar über `bUseVehicles` |
| `UMilOrgAISubsystem` | liefert je Verband Besatzung, Fahrbereitschaft, Ausfall; Ziele der Waffenstationen zählen als Kontakt; Entscheidungen gestaffelt über die Verbände (`DecisionStep`, P5-M9) |
| Befehle | `FMilCommandRequest::TargetVehicle`/`Vehicles`; reine Fahrzeugbefehle zulässig; Ablehnung `NotOwnGroup`/`NoSeat`; laufende Ausstiege werden durch einen wiederholten Ausstiegsbefehl nicht neu gestartet |

## Fahrzeugkampf (Phase 5, P5-M5) – vereinfacht, erweiterbar

| Baustein | Aufgabe |
|---|---|
| `MilVehicleDamage.h` (Core) | `ApplyHit`: Durchschlag ≥ schwächste Panzerung → Wirkung (sonst nur Unterdrückung der Insassen); Bereich nach Trefferanteil (reproduzierbarer Zufall je Fahrzeug); Rumpf 0 → zerstört (Motor aus), Kraftstoffanlage 0 → Tank leer, Besatzungsraum → halber Schaden für einen Insassen, Antrieb 0 → bewegungsunfähig (Bewegung liest den Bereich), Bewaffnung 0 → Stationen aus (`AreWeaponsOperational`); Wrack nimmt keinen Schaden mehr, hält aber Geschosse auf |
| Daten | `FMilWeaponStats::Penetration` (Gewehr 5 mm); Munitionssorten (`UMilAmmoDefinition`) liefern Schaden/Durchschlag der Stationswaffe; Panzerung je Seite in den Daten, ausgewertet wird vorerst das Minimum |
| Waffenstation (`UMilCombatSubsystem::UpdateStations`) | feuert nur mit handlungsfähigem Bediener auf dem Stationssitz und intakter Bewaffnung; Einsatzregel des Bedieners; Zielsuche 2 Hz (Soldaten in Wirkweite und Erkennungsreichweite der Fahrzeugsicht, Sichtlinie von der Lafette; sonst gegnerische Fahrzeuge, wenn der beste Durchschlag reicht); Schwenken mit Drehgeschwindigkeit im Richtbereich, Feuer bei ≤ 3° Abweichung; Munitionswahl (gegen Fahrzeuge höchster Durchschlag); Streuung in Fahrt ×2; Bestand je Sorte |
| Treffer | jeder Schuss (Sofortstrahl und Geschoss) prüft Fahrzeugquader vor Einheiten- und Welttreffer; eigene Station trifft das eigene Fahrzeug nicht; Statistik `VehicleHits`, `VehicleHitsNoEffect`, `VehiclesDestroyed`, `StationShots` |
| Infanterie gegen Fahrzeuge | ohne sichtbares Soldatenziel wählt ein Schütze ein gegnerisches Fahrzeug (`FMilUnitCombat::TargetVehicle`) in Wirkweite, erkannt, mit Sichtlinie, nur wenn sein Durchschlag die Panzerung schafft |
| Zerstörung | `UMilCrewSubsystem::EjectAll`: Insassen steigen sofort aus und werden verwundet (50); Wrack grau, nicht fahrbereit |
| Nachrücken (geändert) | nur noch nach Ausfall eines Fahrers/Schützen; freiwillig geräumte Sitze bleiben frei (sonst übernähme ein Mitfahrer sofort das MG) |

## Bodenbewegung (Phase 5, P5-M4)

| Baustein | Aufgabe |
|---|---|
| `MilVehicleMovement.h` (Core) | kinematisches Modell ohne Physik: Fahrt nur in Blickrichtung, Gierrate ≤ v / Wenderadius, Beschleunigung/Verzögerung, in Kurven langsamer (≥ 25 %), Bremsweg vor dem Ziel, Wegpunkte; `ConsumeFuel` (Strecke × Verbrauch × Untergrund + Leerlauf), `NoiseRange` (aus/Stand/Fahrt × Untergrund), `FindSurfaceFactors` |
| Navigation | zweiter Navmesh-Agent **„Vehicle“** (Radius 1,5 m, Höhe 2,5 m; `DefaultEngine.ini`, Infanterie-Agent mit bisherigen Werten bleibt Standard); `MilSim::Navigation::FindPathForAgent`/`ProjectForAgent` |
| `UMilSurfaceSubsystem`, `AMilSurfaceVolume` | Untergrund am Ort: Volumen (Priorität) > Physical Material des Bodens (Zuordnung `UMilSimSettings::SurfaceByPhysicalMaterial`, Raster 10 m zwischengespeichert) > `DefaultSurface` (Gelände); `MilSim.Debug.ShowSurfaces` |
| `UMilVehicleMovementSubsystem` | je Schritt: fahrbereit (handlungsfähiger Fahrer, Kraftstoff, Antrieb > 0, nicht zerstört), Motor an/aus, Untergrund- und Schadensfaktor (Antrieb unter 50 % langsamer), Kinematik, Bodenhöhe (Spur von oben), Kraftstoff, Hörweite; `ExecuteMove` (mehrere Fahrzeuge nebeneinander, Front zum Ziel, Ordnung nach Seitenlage, Pfad auf dem Fahrzeug-Navmesh), `Stop` |
| Befehle | Bewegungsbefehle bewegen auch Fahrzeuge: direkt gewählte (`Request.Vehicles`, auch ohne Soldaten), die der eingestiegenen Soldaten (Mehrheit zu Fuß → folgen mit 20 m Abstand) und fahrbereite Fahrzeuge vollständig befohlener Verbände (folgen); Stopp hält sie an |
| Wahrnehmung | Fahrzeugkontakte in `FMilContactList` (gesehen: Aufklärung prüft gegnerische Fahrzeuge in Sichtweite × Signatur; gehört: Motorgeräusch je fremder Fraktion, ungefährer Ort); Gefahrenkarte nimmt gehörte Fahrzeuge auf |
| Simulationsschritt | Befehle → Aufträge → **Fahrzeugbewegung** → Besatzung (Insassen mitführen) → … |

Grenzen: Untergrundfaktoren nur für Fahrzeuge (Infanterie unverändert); Fahrzeuge weichen einander und Soldaten nicht aus; Fahraufträge werden nicht im Auftragsmodell verfolgt (Ankunft = kein Pfad mehr).

## Besatzung (Phase 5, P5-M3)

| Baustein | Aufgabe |
|---|---|
| `MilCrew.h` (Core) | `AssignSeats` (mehrere Fahrzeuge: Führer auf den Kommandantensitz, übrige nach Priorität Fahrer → Schütze → Kommandant → Mitfahrer, Fahrzeug für Fahrzeug), `ComputeReplacements` (Nachrücken auf Fahrer-/Schützensitz: Mitfahrer, dann Kommandant), `HasRole`/`CanOperateStation` (Fähigkeiten nur mit Besatzung), `IsOwnGroup` (führende Organisation des Fahrzeugs oder ihre Unterverbände), `NextFreeSeat` |
| Befehle | `MilSim.Command.Mount` (Zielfahrzeug oder Fahrzeuge der eigenen Gruppe), `Dismount`, `SwitchSeat` (Rolle oder nächster freier Sitz); `FMilCommandRequest::TargetVehicle`/`Vehicles`; Ablehnungsgründe `NotOwnGroup`, `NoSeat`; Bewegungsbefehle gelten nicht für Eingestiegene (Fahren ab P5-M4), beenden laufende Einstiege |
| `UMilCrewSubsystem` (Game) | Einsteigen: Sitz reserviert, Soldat läuft (schnell) zum Einstiegspunkt, steigt nach `MountSeconds` ein; Aussteigen nach `MountSeconds` am Ausstiegspunkt, zurück in die Formation; Ausgefallene fallen heraus, Nachrücken (reservierte Sitze zählen als besetzt); Insassen folgen dem Fahrzeug (exponiert über dem Dach); Maske je Einheitenindex (1 verdeckt, 2 exponiert); Vorschau-Prüfung `ValidateMount` |
| Ausnahmen für Eingestiegene | Formationsfolgen/Abstandshaltung (Maske „ausgenommen“), Deckung, Zielsuche und Feuer (eigene Waffe), Trefferkörper und Erkennung (nur verdeckte), Darstellung und Anklicken (nur verdeckte) |
| Bedienung | Rechtsklick auf eigenes Fahrzeug = Einsteigen (Vorschau „nicht die eigene Gruppe“ / „kein freier Sitz“), **I** = Aufsitzen auf die Fahrzeuge der eigenen Gruppe, **Shift+I** = Sitz wechseln, **K** = Absitzen (auch Insassen ausgewählter Fahrzeuge); Panel: Sitzbelegung |

## Fahrzeugspeicher und Daten (Phase 5, P5-M2)

| Baustein | Aufgabe |
|---|---|
| `FMilVehicleId` (Core, `MilIds.h`) | eigene stabile ID-Folge (`V<n>`), Benutzerentscheidung „eigener Fahrzeugspeicher“ |
| `MilVehicleDefinition.h` (Core) | `UMilAmmoDefinition` (Art, Schaden, Durchschlag, Splitter, Leuchtspur); `UMilVehicleDefinition`: Kategorie Land/Wasser/Luft, Abmessungen, Bewegung (Höchst-/Marsch-/Rückwärtsgeschwindigkeit, Beschleunigung, Wenderadius, Steigung), Untergrundfaktoren (`MilSim.Surface.*`), Kraftstoff, Lärm (Stand/Fahrt), Wahrnehmung (Sichtweite 1 000 m), Sitze (Rolle `MilSim.SeatRole.*`, Waffenstation, exponiert, Ausstiegspunkt, Dauer), Schadensbereiche (`MilSim.VehicleZone.*`, Lebenspunkte, Trefferanteil), Panzerung je Seite (vorerst nur Minimum ausgewertet), Waffenstationen (Waffe, Richtbereich, Drehgeschwindigkeit, Lafettenhöhe, Munition je Sorte), Laderaum-Platzhalter |
| `FMilVehicleStore` (Core) | SoA wie `FMilUnitStore`: Identität (Fraktion, führende Gruppe), Definition, Transform (+ vorheriger), Bewegung (Pfad, Sollgeschwindigkeit), Zustand (Kraftstoff, Motor, zerstört), Laufzeit (Sitzbelegung, Bereichs-Lebenspunkte, Stationen mit Munition, Ladung); stabile IDs, `RemoveAtSwap` |
| `MilSim::VehicleMath` (Core) | Strahl gegen ausgerichteten Fahrzeugquader, lokaler Versatz → Welt (Auswahl, später Treffer) |
| Organisation | `FMilOrgNode::Vehicles`, `AssignVehicle`/`RemoveVehicle`/`GetOrgOfVehicle`/`CollectVehiclesRecursive`; Fahrzeuge zählen nicht als Soldaten; Templates mit `Vehicles`-Slots, `InstantiateOrgTemplate` mit Fahrzeug-Funktion |
| `UMilVehicleSubsystem` (Game) | Besitzer des Speichers, hält Definitionen, `CreateVehicle`/`RemoveVehicle`, Ereignisse; `UMilOrganizationSubsystem::SpawnFromTemplate` stellt Fahrzeuge hinter die Aufstellung, entfernte Fahrzeuge werden aus dem Modell ausgetragen |
| `UMilVehicleRepresentationSubsystem` | PLATZHALTER-Actors (Quader in Fraktionsfarbe, Lauf je Waffenstation), Interpolation je Frame, Zerstört = grau |
| Auswahl | Fahrzeuge getrennt von Soldaten: Klick (vorderstes Objekt), Rahmen (eigene Fahrzeuge), Doppelklick (gleicher Typ), Verband und Ebenenwechsel (Fahrzeuge vollständig gewählter Verbände), Kontrollgruppen; HUD-Rahmen mit Rumpf- und Kraftstoffbalken; Panel: Fahrzeuge je Verband, Details (Besatzung, Kraftstoff, Bereiche, Munition) |
| Inhalte | `create_phase5_content.py`: Munition 7,62 mm, Fahrzeug-MG, **Jeep/Humvee** (Fahrer, Beifahrer/Kommandant, MG-Schütze exponiert, 2 Mitfahrer; ungepanzert), Template „Gruppe (mot.)“ (Gruppe + 2 Jeeps), Sandbox-Spawner (nicht in automatisierten Tests: `AMilScenarioSpawner::bSpawnInAutomationTests`) |

## Wahrnehmung: Sicht- und Wirkweite (Phase 5, P5-M1)

| Baustein | Aufgabe |
|---|---|
| `MilPerception.h` (Core) | `FMilPerceptionParams` in `FMilUnitStats` (Sichtweite 400 m, Signatur bewegt ×1,2 / feuernd ×1,5); `DetectionRange` = Sichtweite × Sichtbarkeit (Haltung) × Signatur; `HeardLocation`/`HearingAccuracy` (ungefährer Ort, 15 % der Entfernung, min. 10 m, reproduzierbar); `FMilContactList` (gesehen/gehört, Erinnerung, Vergessen, sortierte Auswertung) |
| `FMilWeaponStats::ShotNoiseRange` | Hörweite eines Schusses (500 m) |
| Kampf, Zielsuche | nur innerhalb der **Wirkweite** (Effektivreichweite; befohlene/Verbandsziele bis Maximalreichweite, wenn die Fraktion sie gesehen hat); Kandidat nur, wenn innerhalb der Erkennungsreichweite; sichtbare Kandidaten werden als gesehene Kontakte gemeldet |
| `UMilPerceptionSubsystem` | Kontaktlisten je Fraktion; **Aufklärung** je oberstem Verband 1 Hz gestaffelt: Beobachter reihum, gegnerische Verbände in Sichtweite × 1,8 (Schwerpunkt/Radius aus dem Simulations-LOD), je Verband reihum drei noch nicht frisch gesehene Soldaten, höchstens 4 Sichtlinien; **Hören** 1 Hz ohne Traces: Schütze → nächster fremder Verband im Umkreis `ShotNoiseRange` → ungefährer Kontakt; bestehende Ziele gelten als gesehen; Ausgefallene werden entfernt; gesehen = 5 s aktuell, Vergessen nach 30 s |
| Gefahrenkarte | zusätzlich frisch gehörte Kontakte (ungefährer Ort) |
| Debug | `MilSim.Debug.ShowPerception 1`: Sichtkreise der Auswahl, Kontakte der Spielerfraktion (rot gesehen, orange gehört mit Unschärfe); Panel: Kontakte je Fraktion |

Gehörte Kontakte erlauben kein direktes Feuer. Fahrzeuge (Optik 1 000 m, Motorgeräusch) docken in P5-M2/M4 an dieselbe Kontaktliste an.

## Leistungsreserve (Phase 5, P5-M0)

| Baustein | Aufgabe |
|---|---|
| `MilSim::Formation::BuildFollowAssignmentsForRoots` (Core) | Folge-Zuordnungen nur für die Teilbäume ausgewählter oberster Verbände (Ergebnis gleich dem Gesamtaufbau) |
| `UMilFormationSubsystem` | Teil-Neuberechnung: Ausfälle/Spreizung gebündelt (alle 4 Schritte), Abkoppeln/Selbstständigkeit/Formation sofort, jeweils nur der oberste Verband; unveränderte Einträge behalten Platzkorrektur, Stillstands- und Prüfzustand; voll nur bei Strukturänderung |
| `UMilOrganizationSubsystem::OnOrgLayoutChanged(Org)` | Ereignis für Formation/Selbstständigkeit eines Verbandes (statt globalem `OnHierarchyChanged`) |
| `UMilCommandSubsystem` | höchstens 1 500 befehligte Einheiten je Schritt (mindestens ein Befehl), Rest folgt im nächsten Schritt |

## Abnahme Phase 4

VISION, Abschnitt 10: vollständig konfigurierbare Hierarchie ✓ (Templates bis Bataillon, Ebenenwechsel, Führernachfolge), Formationen ✓ (Staffel, Doppelkolonne, Lage-Zuordnung, Spreizung), kontextabhängige Befehle ✓ (Rechtsklick nach Ziel, Vorschau), Befehlsketten ✓ (Doktrinen, Status zurück, Neuplanung), Moral und Einsatzbereitschaft ✓ (Unterdrückung, Bruch, Führerausfall), Deckungs- und Gefahrenbewertung ✓ (Deckungspunkte, Gefahrenkarte, Feuerdisziplin); KI nutzt dieselben Aufträge wie der Spieler ✓ (Angriff, Verteidigung, Unterstützung, Patrouille). Jeweils Core-Tests und PIE-Ende-zu-Ende-Tests; Budgets gehalten (Assault 5 040: 2,95 ms Mittel / 6,45 ms p99, `PERFORMANCE.md`).

**Spieltempo:** `FMilFixedStepClock::SetTimeScale` (Core, 0–16) skaliert nur die gesammelte Frame-Zeit; die Schrittweite (50 ms) bleibt fest, es laufen mehr/weniger Schritte je Sekunde → Ergebnisse unabhängig vom Tempo. `MilSim::Clock::StepTimeScale` wählt die nächste Stufe aus `UMilSimSettings::TimeScalePresets` (0, 0,5, 1, 2, 6). `UMilSimulationSubsystem::SetTimeScale`, Schrittgrenze je Frame wächst mit dem Tempo (5 × ⌈Tempo⌉). Bedienung: `AMilPlayerController` (Num +/−, P mit Rückkehr zum vorherigen Tempo), Buttons im Debug-Panel, HUD-Anzeige, Konsole `MilSim.TimeScale`.

Benchmark-Lastfall **Assault** (`EMilBenchmarkScenario::Assault`): je Verband ein Angriffsauftrag 200 m nach vorn (Kette nach Doktrin), Bericht mit `ordersCreated`, `soldiersInCoverAtEnd`, `suppressedSoldiersAtEnd`; `UMilOrderSubsystem::GetCreatedOrderCount()`. Debug-Panel baut den Baum gebündelt (höchstens einmal je Frame) neu auf.

## Auftragsmodell (Phase 4, P4-M1)

| Baustein | Aufgabe |
|---|---|
| `MilOrder.h` (Core) | `FMilOrder` (ID = Befehls-ID, Eltern/Kinder für Befehlsketten, Typ, Ziel, Optionen, ursprüngliche/verbliebene Einheiten, Verbände, Status, Ergebnis, Dauer, Zähler je Austrittsgrund), `EMilOrderStatus`, `EMilOrderExit`; reine Funktionen `EvaluateAbort` (Verluste → Zeit → Munition), `ResolveFinalStatus`, `RollUpStatus` |
| `FMilOrderOptions` / `FMilOrderAbortConditions` (Core, in `FMilCommandRequest`) | Priorität, Haltungs-Policy (`Auto` = zum Bewegen aufstehen, `Keep`), Abbruchbedingungen (Verlustanteil, Zeitgrenze, Mindestmunition), erlaubtes Verhalten (`MilSim.Behavior.*`, ab P4-M4) |
| Tags `MilSim.OrderResult.*` | Completed, Superseded, Stopped, AllUnitsLost, Losses, Timeout, Ammo |
| `UMilOrderSubsystem` | aktive Aufträge, Fortschreiben im festen Takt direkt nach den Befehlen (Zeit, Abbruchprüfung nur bei gesetzten Bedingungen), Austritt je Einheit, Endstatus, Verlauf (64), letzter Auftrag je Verband, `OnOrderFinished` |
| `UMilCommandSubsystem` | Bewegungsbefehle erzeugen Aufträge; Ankunft/Ablösung/Stopp/Ausfall melden den Austrittsgrund; bei Abbruch durch Bedingung werden die verbliebenen Einheiten angehalten; Haltungs-Policy `Auto` lässt vor der Bewegung aufstehen (offene Entscheidung aus Phase 2 umgesetzt) |
| Debug-Panel | Zeile „Verbandsauftrag: Typ – Status (Ergebnis), Dauer, Einheiten“ bzw. „Letzter Auftrag …“ für den obersten vollständig ausgewählten Verband |

Simulationsschritt: Befehle → **Aufträge fortschreiben** → Formationszuordnung → … (Rest unverändert). Sofortbefehle (Halt, Formation, Haltung, ROE, Nachladen, Trupp bilden, Feuer auf Ziel) erzeugen keinen Auftrag.

## Hierarchie und Führung (Phase 4, P4-M2)

| Baustein | Aufgabe |
|---|---|
| `MilLeadership.h` (Core) | `SelectSuccessor` (bisheriger Befehlshaber, sonst direkte Einheit nach Rollenpriorität und Reihenfolge, sonst Führer des ersten eingegliederten, dann selbstständigen Unterverbandes – rekursiv), `FindOrgsCommandedBy` (tiefste zuerst) |
| `UMilOrganizationSubsystem::ApplySuccession` | bei Ausfall eines Befehlshabers für alle von ihm geführten Verbände (Unterverbände zuerst) den Nachfolger setzen; Rollenpriorität `UMilSimSettings::CommanderRolePriority` (Standard: `MilSim.Role.Leader`) |
| `MilSelection.h` (Core) | `ExpandToParentLevel`, `NarrowToChildLevel` (Ebenenwechsel), `CollectComparable` (Doppelklick) |
| `UMilSelectionComponent` / `AMilPlayerController` | Bild auf / Bild ab = übergeordneter Verband / Unterverband der ersten ausgewählten Einheit; Doppelklick auf eine Einheit = alle sichtbaren handlungsfähigen Einheiten gleichen Typs und gleicher Fraktion |
| Templates | `DA_Org_Company` (Führer + 3 Züge = 85), `DA_Org_Battalion` (Führer + 3 Kompanien = 256) per `create_phase4_content.py` |
| Debug-Panel | Zeile je Verband zusätzlich „[selbststaendig]“ und „Fuehrer U…“ |

## Formationen ausbauen (Phase 4, P4-M3)

| Baustein | Aufgabe |
|---|---|
| `EMilFormationShape` (Core) | neu: `EchelonLeft`, `EchelonRight` (Staffel, Randabstand seitlich + Tiefe je Element), `DoubleColumn` (Führer vorne, Paare dahinter) |
| `BuildFollowAssignments(…, Poses, …)` / `AssignNearestSlots` (Core) | Platzzuordnung nach aktueller Lage: innerhalb jeder Formation bekommen gleich große Elemente die nächstgelegenen Plätze (gierig, deterministisch) – beim Formationswechsel in der Bewegung und nach Ausfällen läuft niemand quer durch die Formation |
| `UMilFormationDefinition::ContactSpacingFactor` | Abstände im Gefecht (Standard 1,5×): Formationssystem prüft je Sekunde den Feindkontakt der obersten Verbände (`UMilSimLODSubsystem::IsRootInContact`), Spreizung bleibt 10 s nach dem letzten Kontakt; Neuberechnung gebündelt |
| Plätze außerhalb des Navmesh | Platzkorrektur: Projektion, sonst vom Anker per Navmesh-Strahl bis 1 m vor den Rand zurückziehen; Befehlsziele außerhalb des Navmesh werden projiziert bzw. bis vor den Rand gezogen (`BuildPath`) – Einheiten verlassen das Navmesh nicht mehr |
| Unerreichbare Plätze | Stillstandserkennung je Folger: steht der oberste Anker der Kette und kommt der Folger nicht näher (10 cm), gilt der Platz nach 3 s (verschobener Platz) bzw. 10 s (Gedränge) als eingenommen – Aufträge enden zuverlässig |
| Assets/Tasten | `DA_Formation_EchelonLeft/Right`, `DA_Formation_DoubleColumn` (per `create_phase4_content.py`), Ziffernblock 5–7 |

## Kontextbefehle (Phase 4, P4-M4)

| Baustein | Aufgabe |
|---|---|
| `MilContextCommand.h` (Core) | `Resolve(Ziel unter dem Mauszeiger, Shift/Strg/Alt)`: Gegner → Feuer auf Ziel, Strg → Angreifen auf die Einheit; Boden/Freund → Bewegen, Shift → schnell, Strg → Angreifen auf den Ort, Alt → Verteidigen; `DisplayName` |
| `FMilOrderTypeTraits` / `GetTraits` (Core, `MilOrder.h`) | Auftragstypen als Daten: Marsch, schnell, dauerhaft, hält an, Haltung bei Ankunft/sofort, Einsatzregel, Ziel fokussieren – Move, MoveFast, **Assault** (Feuer frei, befohlenes Ziel), **Defend** (dauerhaft, knien, Feuer frei), **Hold** (dauerhaft, hält an), **Observe** (dauerhaft, liegen, Feuer halten), **Withdraw** (schnell, Ziel automatisch vom Gegner weg) |
| `UMilCommandSubsystem::ExecuteOrder` | führt Aufträge nach ihren Eigenschaften aus (Marsch über `ExecuteMove`, sonst anhalten und sofort „angekommen“); Ankunft in dauerhaften Aufträgen zählt (`UMilOrderSubsystem::MarkArrived`), die Einheit bleibt im Auftrag und bezieht die Haltung; Ablösung eines erreichten dauerhaften Auftrags → erfüllt |
| `AMilPlayerController` | Rechtsklick über `Resolve`; Tasten G (Stellung halten), O (Beobachten), U (Rückzug); Vorschau am Mauszeiger (`GetContextPreview`: Befehl und Zahl ausführbarer Einheiten bzw. Grund) über dieselbe Prüfung wie die Annahme |

## Befehlsketten (Phase 4, P4-M5)

| Baustein | Aufgabe |
|---|---|
| `MilTactics.h` (Core) | `UMilDoctrineDefinition` (Auftragstyp, Ebenen, Aufgaben `FMilDoctrineTask` mit Rolle SupportByFire/Maneuver/Sector, Anzahl, Teilauftragstyp, erforderlich; seitlicher Abstand), `Decompose` (Unterstützung = vom Ziel entfernteste Unterverbände an eigener Position; Vorgehen/Abschnitte quer zur Annäherungsrichtung, links nach rechts nach Lage – keine Kreuzungen) |
| Doktrinen (Daten, `create_phase4_content.py`) | Angriff Zug/Kompanie: 1 Unterverband Feuerunterstützung (Verteidigen an eigener Position, nicht erforderlich), Rest Angreifen; Verteidigung Zug/Kompanie: Abschnitte nebeneinander. Liste `UMilSimSettings::DoctrineDefinitions` |
| `UMilCommandSubsystem::ExecuteChain` | Auftrag an genau einen Verband mit ≥ 2 Unterverbänden und passender Doktrin → Kettenauftrag + Teilaufträge je Unterverband (rekursiv: Kompanie → Züge → Gruppen), direkte Einheiten (Führung) halten; Abbruchbedingungen bleiben am Kettenauftrag |
| `UMilOrderSubsystem` (Ketten) | `CreateChainOrder`, `LinkChild`, `CheckParent`: Kette endet, wenn alle erforderlichen Teilaufträge fertig sind (`RollUpStatus`); verbliebene Teilaufträge gelten dann als erfüllt bzw. werden mit der Kette abgebrochen |
| Neuplanung | scheitert ein erforderlicher Teilauftrag (alle Einheiten ausgefallen), gehen die unterstützenden Unterverbände eines Angriffs selbst vor (neuer erforderlicher Teilauftrag, Eltern-Prüfung währenddessen ausgesetzt) |
| Debug-Panel | Kettenauftrag mit Liste der Teilaufträge (Typ, angekommen/Einheiten, „unterstützend“) |

## Moral, Unterdrückung, Einsatzbereitschaft (Phase 4, P4-M6)

| Baustein | Aufgabe |
|---|---|
| `MilMorale.h` (Core) | `FMilMoraleParams` (je Einheitentyp in `FMilUnitStats::Morale`), Fragment `FMilUnitMorale` (Moral, Unterdrückung, hingeworfen, gebrochen; im Einheitenspeicher), `ApplyNearMiss` (linear bis 3 m), `ApplyMoraleLoss`, `Tick` (Abbau nach Verzögerung, Erholung nur ohne Unterdrückung, Schwellen mit Hysterese: hinwerfen ≥ 0,6 / aufstehen < 0,25, gebrochen < 0,25 / gesammelt ≥ 0,45), `DispersionMultiplier`, `SpeedMultiplier`, `Readiness` |
| Kampf | Beinahetreffer: Gegner nahe jeder Schuss-/Geschossbahn (Körpermitte ≤ Radius, aus der vorhandenen Segmentabfrage) werden unterdrückt; Streuung des Schützen × (1 + Unterdrückung × 2) |
| Bewegung/Formation | Tempo × (1 − Unterdrückung × 0,5); hingeworfene Soldaten kriechen (Haltungstempo) |
| `UMilMoraleSubsystem` | im Schritt nach dem Kampf: Tick je Einheit, hinwerfen (vorherige Haltung merken) bzw. wieder aufstehen; gebrochene Moral → Auftrag beenden, anhalten, hinlegen (`UMilCommandSubsystem::HaltUnits`); Ausfall eines Kameraden im Umkreis des obersten Verbandes senkt die Moral; Befehlshaberausfall (`UMilOrganizationSubsystem::OnCommanderLost`) senkt die Moral des geführten Verbandes; `ComputeReadiness` |
| Aufträge | Abbruchbedingung `MinMorale` (mittlere Moral) → Ergebnis `MilSim.OrderResult.Morale` |
| Debug-Panel | Einheit: Moral, Unterdrückung, „niedergehalten“/„GEBROCHEN“; Verband: Einsatzbereitschaft |

## KI ausgebaut (Phase 4, P4-M8)

Der Verbands-Automat (`MilSim::OrgAI::Decide`, Core, rein) kennt jetzt sechs Zustände und erteilt **Aufträge** (Angriff, Halten, Marsch) über denselben Befehlsweg wie der Spieler – Verbände mit Doktrin (Zug, Kompanie) werden dabei automatisch als Befehlskette zerlegt.

| Zustand | Übergang | Aktion |
|---|---|---|
| Halten / Patrouille | Kontakt, überlegen (aktive Soldaten ≥ `AttackStrengthRatio` × erkannte Gegner) → **Angriff**; Kontakt sonst → **Gefecht**; ohne Kontakt, Bedrohung der eigenen Fraktion im `SupportRadius` (Gefahrenkarte) → **Unterstützung**; sonst bei `bPatrol` und nicht unterwegs → nächster Patrouillenpunkt | Angriffsauftrag auf den Gegnerschwerpunkt / Gefechtshaltung / Angriffsauftrag auf den Bedrohungsschwerpunkt / Marschauftrag (vier Punkte N-O-S-W im `PatrolRadius` um den Ausgangsort) |
| Gefecht (Verteidigung aus der Stellung) | überlegen → Angriff; Verluste ≥ Schwelle → Ausweichen; Kontaktverlust → Halten | wie Phase 2 |
| Angriff | unterlegen (aktiv < erkannte Gegner) → Gefecht; Verluste → Ausweichen; ohne Kontakt und am Ziel → Halten | Halteauftrag + Gefechtshaltung |
| Unterstützung | Kontakt → Angriff/Gefecht; am Ziel ohne Bedrohung → Halten | – |
| Ausweichen | am Ziel → Halten | wie Phase 2; danach keine Unterstützung mehr |

Wahrnehmung (`UMilOrgAISubsystem`): zusätzlich Zahl der verschiedenen erkannten Gegner (Ziele eigener Soldaten) und Bedrohungsschwerpunkt der Gefahrenkarte (`UMilCoverSubsystem::FindThreatMap`). Neue Parameter in `FMilOrgAIParams`: `bCanAttack`, `AttackStrengthRatio` (2), `bCanSupport`, `SupportRadius` (300 m), `bPatrol` (aus), `PatrolRadius` (50 m); `GetParamsMutable()` erlaubt Szenarien/Tests, sie je Welt anzupassen.

## Deckung, Gefahr, Feuerdisziplin (Phase 4, P4-M7)

| Baustein | Aufgabe |
|---|---|
| `MilCover.h` (Core) | `FMilCoverPoint` (Ort, Schutzrichtung, Höhe niedrig/hoch), `Protects` (Bedrohung innerhalb ~60° der Schutzrichtung), `ChooseCover` (nächste freie schützende Deckung, hohe bevorzugt, deterministisch), `FMilThreatMap` (Raster 50 m, Hinzufügen, Abklingen, gewichteter Bedrohungsschwerpunkt – sortiert, deterministisch) |
| `MilSim::Ballistics::IsLineOfFireBlocked` (Core) | Feuerdisziplin: Einheit (Filter) in der Schussbahn, Körper um Streuungsrand vergrößert |
| `UMilCoverSubsystem` | Deckungspunkte beim ersten Schritt mit fertigem Navmesh aus statischen Hindernissen (Ränder alle 2 m, 1 m davor, aufs Navmesh projiziert; Höhe ≥ 1,6 m = hoch; Boden/Kleinteile ausgenommen; Sandbox ~ Dutzende, Stress-Karte ~2 000); Gefahrenkarte je Fraktion (1 Hz, Ziele eigener Soldaten, Abklingen 0,5/s); Deckungssuche je Soldat 1 Hz gestaffelt (Simulations-LOD High, nicht marschierend, unterdrückt > 0,3 oder Ziel vorhanden) im Umkreis 15 m gegen den Bedrohungsschwerpunkt, Reservierung, Weg per Pfadsuche, bei Ankunft hinter niedriger Deckung knien; Verlassen bei Marschbefehl, Ausfall oder 10 s Ruhe; verlorener Weg (Formations-Neuberechnung) wird neu gesucht; Takt aus dem Schrittzähler der Simulation (reproduzierbar) |
| Kampf | vor jedem schussbereiten Schuss Prüfung der Schussbahn auf Eigene (`FFactionStats::FriendlyBlocked`) |
| Simulationsschritt | Maske „ausgenommen“ = aggregiert oder in Deckung → kein Formationsfolgen, keine Abstandshaltung |
| CVars | `MilSim.Cover.Enabled`, `MilSim.Debug.ShowCover` (Punkte: grün niedrig, blau hoch, rot belegt) |

Deckungswirkung entsteht physisch: Schüsse werden von `WorldStatic` verdeckt (kniend hinter 1 m hoher Mauer liegt die Zielmitte darunter).

## Weg zu Mass Entity (Phase 3)

Phase 1 ist so geschnitten, dass der Umstieg ein Austausch der Speicher-/Ausführungsschicht ist, kein Umbau der Spiellogik:

| Phase 1 | Mass (UE 5.7) |
|---|---|
| `FMilUnitIdentity`, `FMilUnitTransform`, `FMilUnitMovement`, `FMilUnitOrderState`, `FMilUnitPath`, `FMilUnitFormationSlot`, `FMilUnitHealth`, `FMilUnitWeaponState`, `FMilUnitPosture`, `FMilUnitCombat` | je ein `FMassFragment` (`MassEntityElementTypes.h`, Engine-Modul `MassEntity`) |
| `FMilUnitStats`, `FMilWeaponStats` (Kopie je Einheit) | `FMassConstSharedFragment` je Einheiten-/Waffendefinition |
| `FMilUnitStore` (Arrays + ID→Index) | `FMassEntityManager` / Archetypen; `FMilUnitId` ↔ `FMassEntityHandle`-Zuordnung bleibt als stabile Spiel-ID |
| `MilSim::Movement::Step` über Arrays | `UMassProcessor` mit `ForEachEntityChunk` |
| `UMilRepresentationSubsystem` (Actor je Einheit) | Mass Representation / LOD (Actor nah, ISM fern, nichts sehr fern) |
| `FMilUnitPath::Waypoints` (Array im Fragment) | gemeinsamer Pfadpuffer, Fragment hält Index (Arrays in Fragmenten vermeiden) |
| Delegates `OnUnitCreated/Removed/MovementFinished` | Mass-Observer bzw. Signale |

Unverändert bleiben: IDs, Befehlsanforderungen/Validierung, Formationsplanung, Organisationsmodell, Auswahl- und UI-Schicht (arbeiten bereits nur mit IDs und Simulationspositionen).

**Stand P3-M2:** Prototyp im Testmodul bestätigt die Abbildung (Hüllen-Fragmente mit gleichem Layout, `FMassEntityManager` ohne Welt, Prozessor mit unverändertem `Movement::Step`, Ausführung aus dem eigenen Takt, bitgleich). Entscheidung **B**: kein Umstieg in Phase 3, da kein Laufzeitvorteil gegenüber dem eigenen Store (Messung in `PERFORMANCE.md`).

## Performance (Stand Ende Phase 2)

Noch keine Budgets gemessen – das ist Aufgabe von Phase 3 (Belastungstest, siehe ROADMAP P3-M1). Bekannte Kosten, die dann zuerst profiliert werden:
- Pfadsuche synchron je Einheit bei jedem Befehl (`FindPathToLocationSynchronously`).
- Debug-Panel berechnet Texte je Frame (`CollectUnitsRecursive` je Zeile).
- Auswahlrahmen projiziert alle Einheiten (O(n), für Tausende unkritisch, aber messen).
- Zielsuche: Sichtlinien-Traces (Budget 128 je Schritt), Radiusabfrage entlang langer Schüsse.
- Folger: ein Navmesh-Strahl je bewegtem Folger und Schritt, Umweg-Pfade (Budget 16 je Schritt).
- Formationszuordnung wird bei jeder Hierarchie-/Zustandsänderung vollständig neu berechnet.
- Debug-Panel und HUD-Balken je Frame.

## Bekannte Grenzen (Stand Ende Phase 2)

- Alles Grafische ist Platzhalter (Zylinder, Canvas-HUD, Slate-Debug-Panel); keine Animationen.
- Kein Ebenenwechsel bei der Auswahl, kein Doppelklick „gleiche Einheiten“.
- Kampf ohne Trefferzonen/Rüstung/Durchschlag, Geschosse ohne Fallkurve, keine Feuerdisziplin (Schüsse durch eigene Leute).
- KI: nur Halten/Gefecht/Ausweichen; kein Angriff, keine Patrouille, keine Deckungssuche.
- Befehlshaber-Nachfolge nur über Ersatzanker der Formation.
- Keine gemessenen Performance-Budgets.

Phase-2-Abnahme (VISION, Abschnitt 10): ein Soldatentyp ✓, eine Waffe ✓, Magazine und Nachladen ✓, Lebenspunkte und einfacher Schaden ✓, Stehen/Knien/Liegen ✓, Bewegung und Schießen ✓, Truppbildung ✓ (inkl. zusammenhängendes Handeln in Formation), Gegner-KI ✓, kleine Sandbox-Testkarte ✓.

## Speichern und Laden (Kapitel SL)

`UMilSaveGame` (ein `USaveGame`) ist der Spielstand, `UMilSaveSubsystem` (World Subsystem) schreibt und liest ihn.
Grundsätze und Umfang: `docs/CONCEPT_SAVELOAD.md`.

- **Was gespeichert wird, entscheidet `UPROPERTY(SaveGame)`.** Der Einheitenspeicher und die Gliederung sind
  reflektierte Datentypen und wandern über `SerializeTaggedProperties` mit `ArIsSaveGame = true` als Archiv in den
  Stand. Ein Feld, das diese Markierung nicht trägt, fehlt nach dem Laden – `FMilUnitStore::RebuildAfterLoad()`
  zieht deshalb jedes parallele Feld auf die Länge von `Identities` und warnt im Protokoll.
- **Nicht reflektierte Zustände bekommen eine Entsprechung.** Pioniere, Logistik, See und Aufträge führen ihren
  Zustand in einfachen Strukturen mit Actor-Zeigern; für den Stand gibt es je Art ein `FMilSaved…`-Struct in
  `MilSaveGame.h`, und jedes Subsystem hat `CaptureState`/`RestoreState`. `RestoreState` baut auch die Darstellung
  wieder auf (Bauwerke bekommen ihren Actor).
- **Kennungen bleiben.** Nach dem Laden werden ID→Index-Tabellen neu gebaut und die ID-Allokatoren über
  `ReserveUpTo` nachgezogen (Einheiten, Fahrzeuge, Befehle), damit nichts eine schon vergebene Nummer bekommt.
- **Der Stand wird am Taktende gezogen.** `RequestSave` merkt vor; `UMilSimulationSubsystem` schreibt ihn am Ende
  des nächsten vollständigen Schritts, damit kein halb ausgeführter Schritt im Stand landet.
- **Reproduzierbar statt gespeichert, wo es geht.** Eine Welt, die als Asset vorliegt, steht nur mit ihrem Pfad im
  Stand. Eine erzeugte oder bearbeitete Weltbeschreibung wandert gepackt mit hinein.
- **Gepackt.** Tagged Properties schreiben die Feldnamen einmal je Array-Element, deshalb werden Kern und Welt mit
  zlib abgelegt (Faktor 16 beim Kern).
- **Versioniert.** Ein neuerer Stand wird abgelehnt, ein älterer über `UMilSaveGame::Migrate()` gehoben.

Für den Mehrspieler (siehe `docs/MULTIPLAYER.md`) gilt: Der Spielstand ist der Zustand des Servers; gespeichert
wird nur, was die Simulation führt, nicht die Darstellung.

## WK7-M3 – Operative Befehlsgrenze (2026-11-16)

- `FMilStrategicFrontAssignment` reserviert einen Anteil genau eines Verbands an einem freien
  Frontlinienabschnitt. Die globale Summe aktiver Reservierungen je Verband ist auf 1,0 begrenzt.
- Spieler und KI rufen dieselben autorisierten Funktionen mit Akteur, Steuerungsmodus und Soll-Revision auf.
  Direkte UI-Mutation des Sessionzustands ist nicht vorgesehen.
- `FMilStrategicOperationOrder` referenziert statische Auftragsdefinitionen aus dem Operationspaket. Achsen,
  Ziele, Zeitplan, Schwerpunkt, Einsatzregeln, Rückzug und Abbruchbedingungen bleiben Sessionzustand.
- `FMilStrategicFrontAssignmentRevision` und `FMilStrategicOperationOrderRevision` bilden append-only
  Prüfketten. Der Validator gleicht die letzte vollständige Momentaufnahme mit dem aktuellen Datensatz ab.
- `FMilStrategicFrontSideBinding` ordnet szenariospezifische Akteure einer vorhandenen freien Front zu. Diese
  Zuordnung ist textbasiert und datengetrieben; Verwaltungsgrenzen und Frontgeometrie bleiben unverändert.

## WK7-M4 – Kontakt- und Gefechtskandidaten (2026-11-17)

- `RebuildEngagementCandidates` ist eine deterministische Ableitung aus Politik, Frontabschnitt,
  Zuweisungen, Verbandspositionen und Operationsaufträgen. Nur eine formale Kriegsbeziehung ist zulässig.
- Der Abschnittskorridor wird zur Laufzeit durch Abtastung der freien Frontlinie bestimmt. Er ist kein
  persistentes Polygon-, Hex- oder Kartenkachelmodell.
- Räumlicher Kontakt und das Erreichen eines verteidigten Korridors durch eine gültige Angriffsachse sind
  getrennte, erklärbare Auslöser. Zusammenhängende Kontakte werden als Komponente gebündelt.
- Stabile Kandidaten-IDs entstehen aus Abschnitt und sortierten Verbands-IDs. Evidenz, Quellrevisionen und
  Modusentscheidung liegen in vollständigen append-only Momentaufnahmen; Soll-Revisionen schützen Übergänge.
- Kandidaten dürfen nach Kontaktverlust wieder öffnen. `Resolving` und `Completed` sind dagegen vor erneuter
  Erzeugung geschützt, damit genau ein Battle-Package beziehungsweise Ergebnisfluss folgt.

## WK7-M5 – Battle-Package und taktischer Übergang (2026-11-17)

- `FMilStrategicBattlePackageRecord` ist ein unveränderlicher Schnappschuss, kein zweiter fortschreibbarer
  Bestand. Herkunfts-, Struktur-, Gefechts-, Abschnitts- und Paketrevisionen bleiben im Manifest erhalten.
- Materialisierung arbeitet auf einer Sessionkopie. Erst nach erfolgreicher Karten-/Profilwahl, vollständiger
  Zustandsableitung, Ressourcenreservierung und SHA-256-Bildung wird die Kopie übernommen.
- Formationensnapshots enthalten Personal, Systeme, Versorgung, Bereitschaft und mehrdimensionale Fähigkeiten.
  Das bekannte Feindbild wird je Seite getrennt vom vollständigen autoritativen Manifest gespeichert.
- Ressourcenobergrenzen reservieren einen datengetriebenen Anteil des freien WK5-Bestands. Derselbe Verband
  darf nicht gleichzeitig in zwei aktiven Battle-Packages gebunden sein; Wiederholung ist idempotent.
- `FMilStrategicBattleTransitionRequest` ist der Adapter für taktischen Spieler, taktische KI und aggregierten
  Resolver. Vor Ausgabe wird das Paket als JSON roundtrip-geprüft; nur taktische Modi verlangen einen
  Levelwechsel auf die im Operationspaket referenzierte Karte.

## WK7-M6 – KI- und aggregierte Auflösung (2026-11-19)

- `FMilStrategicBattlePhaseDefinition` hält je Phase Dimensionsgewichte, Expositionen, Ressourcenanteil und
  Zufallsband im Operationspaket. Die sechs Definitionen sind vollständig und eindeutig validiert.
- `ResolveBattlePackage` liest ausschließlich den unveränderlichen M5-Snapshot. Jede Dimension wird innerhalb
  ihrer Phase verglichen; ein globaler oder gespeicherter Gesamtstärkewert existiert nicht.
- `FMilStrategicBattleReportRecord` ist der gemeinsame Vertrag für Aggregat, taktische KI und später den
  taktischen Spieleradapter. Phasenfaktoren und Formationsfolgen sind vollständig erklärt und gehasht.
- Laufende Restbestände pro Personalgruppe, System und Reservierung begrenzen jede einzelne Phase. Die Summe
  kann deshalb niemals den Paketbestand beziehungsweise die reservierte Verbrauchsobergrenze überschreiten.
- Zufall stammt ausschließlich aus `BattlePackage.RandomSeed`; Berichtszeit und ID sind ebenfalls aus dem
  Paket abgeleitet. Wiederholung und paralleler identischer Lauf ergeben denselben SHA-256.

## WK7-M7 – Gefechtsbericht und atomarer Rücklauf (2026-11-19)

- `ApplyBattleReport` ist eine Kopie-Prüfen-Commit-Grenze. Vor der Arbeitskopie müssen Paket-/Berichtshash,
  Operationspaket, freie Front, Frontabschnitt, Gefecht, Formationszustände, Detailrevisionen,
  Inventarrevisionen, Reservierungen und betroffene Infrastruktur exakt zum M5-Snapshot passen.
- Die Arbeitskopie verwendet die bestehenden revisionierten WK5-/WK6-Befehle für Personal, Systeme,
  Bereitschaft und Ressourcen. Verbrauch wird aus der Gefechtsreservierung gebucht; deren ungenutzter Anteil
  wird freigegeben. Erst eine vollständige Sessionvalidierung ersetzt den autoritativen Zustand.
- `FMilStrategicBattleReportApplication` speichert externe Vorgangs-ID, Paket, Berichtshash, Quellrevision,
  resultierende Frontrevision, Wirkungszähler und Zeitpunkt append-only. Dieselbe ID ist idempotent; Bericht
  oder ID können nicht für einen zweiten Import wiederverwendet werden.
- Der Battle-Package-Hash schließt den Laufzeitwert `bActive` ebenso aus wie der Berichtshash `bApplied` und
  `AppliedAt`. Der fachliche Inhalt bleibt unveränderlich, während der Lebenszyklus separat fortgeschrieben wird.
- Raumwirkung verschiebt Formationen und den nächstgelegenen Stützpunkt der freien militärischen
  Kontrollfront entlang der lokalen Frontnormalen. Verwaltungsregionen, politische Grenzen und Ansprüche
  werden weder geschnitten noch umgeschrieben; es entsteht kein Hex- oder Gebietskachelzustand.

## WK7-M8 – Operationsoberfläche und regionaler End-to-End-Slice (2026-11-19)

- `FMilWorldMapWorkspaceLayout` ordnet Politik, Militär, Operationsführung und Logistik links senkrecht an.
  Auftrag, Gefecht und Aufklärung sind reine rechte View-Overlays und erzeugen keinen Simulationszustand.
- `SMilWorldMapView` kopiert Frontabschnitte, Aufträge, Gefechte und aktive Battle-Packages aus der Session.
  Das Aufklärungsoverlay zeichnet nur `SideAKnownEnemyFormationIds` beziehungsweise
  `SideBKnownEnemyFormationIds` der gewählten Seite; der vollständige autoritative Snapshot bleibt verborgen.
- Alle drei Bedienwege rufen `DecideEngagementResolution` und `MaterializeBattlePackage` auf. Aggregat und KI
  nutzen `ResolveBattlePackage`; der Spielerweg serialisiert das Paket und nimmt denselben Berichtvertrag über
  `ImportBattleReport` entgegen. Erst `ApplyBattleReport` verändert den Weltzustand.
- `ImportBattleReport` validiert ID, Paket-/Berichtshash, Modus, Seed und den vollständigen Kandidatenzustand
  auf einer Arbeitskopie. Dadurch ist der externe Adapter ebenso atomar wie der anschließende M7-Rücklauf.
- Der M8-Abnahmetest deckt offene Spielerpakete, alle drei End-to-End-Wege, 25 abgeschlossene Berichte und die
  Persistenz-/Overlaybudgets ab. Fronten bleiben freie Linien durch Verwaltungsregionen, niemals Hex- oder
  Polygonkacheln.

## Leitprinzipien

1. **Simulationszustand liegt in Subsystemen, nicht in Actors.** Einheitenzustand wird als Fragment-ähnliche Structs in dichten Arrays gehalten (ID → Index). Actors sind reine Darstellung und kennen nur ihre `FMilUnitId`. → In Phase 3 werden die Structs zu `FMassFragment`s (UE 5.7: `MassEntityElementTypes.h`, Engine-Modul `MassEntity`).
2. **Gebündelte Updates** statt Tick pro Einheit (späterer Mass-Prozessor).
3. **Auswahl, UI und Befehle arbeiten mit IDs.** Auswahlrahmen projiziert Simulationspositionen, nicht Actors.
4. **Eingabe erzeugt nur Befehlsanforderungen** (`FMilCommandRequest`), ausgeführt über einen einzigen Eingang im Befehlssubsystem (späterer Server-RPC-Punkt).
5. **Datengetrieben:** Einheiten, Hierarchieebenen und Organisations-Templates als Data Assets; Zustände/Kategorien als Gameplay Tags (`MilSim.*`).

## Ordnerstruktur

```
MilSim.uproject
Config/            Default*.ini (inkl. DefaultGameplayTags.ini)
Source/            MilSim.Target.cs, MilSimEditor.Target.cs, MilSimCore/, MilSimGame/, MilSimEditor/, MilSimTests/
Content/MilSim/    Data/{AI,Echelons,Formations,Organizations,Units,Weapons}/, Maps/{L_Phase1_Test,L_Phase2_Sandbox}   (per Skript, Git LFS)
Scripts/Python/    create_phase1_content.py (alle Data Assets, beide Karten, Navmesh-Volumen und -Daten)
docs/              VISION, STATUS (Übergabe), ROADMAP, ARCHITECTURE, EDITOR_SETUP, MULTIPLAYER
```
