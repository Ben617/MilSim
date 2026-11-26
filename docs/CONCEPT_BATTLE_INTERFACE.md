# Kapitel GS – Gefechtsschnittstelle zwischen Weltkarte und Gefecht (GS-M1 bis GS-M6 abgeschlossen)

Wunsch des Benutzers (2026-11-17): „eine gute und dauerhafte Schnittstelle, um aus dem darüberliegenden Spiel
(Weltkarte) ein Gefecht anzufangen, mit übergebenen Parametern“. Status: **abgeschlossene verbindliche
Schnittstelle** für beide Arbeitsstränge (Benutzer 2026-11-19: „zuerst die Schnittstelle, bevor wieder jeder
abdriftet“). GS-M1 bis GS-M6 sind umgesetzt; Stand in §13.

## 1. Ziel

Ein Gefecht wird auf genau einem Weg gestartet und liefert auf genau einem Weg sein Ergebnis zurück – gleich ob
es aus dem Menü, dem Karteneditor, der Weltkarte oder einem Test kommt. Die Weltkarte übergibt ein Gefechtspaket
mit allen Parametern. Das Gefecht baut daraus Karte, Kräfte, Aufträge und Bedingungen. Am Ende entsteht ein
Gefechtsbericht, den die Weltkarte genau einmal in ihren Zustand übernimmt.

„Dauerhaft“ heißt:
- versioniert,
- abwärtskompatibel lesbar,
- ohne gegenseitige Code-Abhängigkeit der Module,
- mit stabilen IDs über beide Ebenen (Grundsatz aus `docs/VISION_LONGTERM.md`: ein Zustand in mehreren
  Auflösungen, kein zweiter Datenbestand).

## 2. Ausgangslage

| Seite | Stand | Fundstelle |
|---|---|---|
| Weltkarte (Branch `weltkarte`) | WK7-M4: Gefechtskandidaten. Datensätze `FMilStrategicBattlePackageRecord` (IDs, Hash, Quellrevisionen, Modus, Kartenreferenz, Mittelpunkt/Radius, Verbände mit Personal/Systemen/Versorgung/Fähigkeiten, Aufträge, bekanntes Feindbild, Reservierungen, Startwert, `ToJsonString`) und `FMilStrategicBattleReportRecord` (nur Rahmen). Als Nächstes: WK7-M5 „Battle-Package und taktischer Übergang“, WK7-M7 „Bericht und atomarer Rücklauf“ | `Source/MilSimWorldMap/Public/MilStrategicOperations.h`, `docs/CONCEPT_WORLDMAP7.md` §9–§12 |
| Weltkarten-Verband → Gliederung | `TacticalTemplateId` je Strukturdefinition | `MilStrategicForces.h` |
| Gefecht (dieser Branch) | Einstieg heute über `FMilScenarioSetup` (Menü, Karteneditor) und `UMilScenarioSubsystem::BuildScenario`; Welt aus Beschreibung oder Generator; Aufstellungsphase; Speichern/Laden | `MilScenarioSetup.h`, `MilScenarioSubsystem.h`, `docs/CONCEPT_SAVELOAD.md` |

**Wichtige Randbedingung:** `MilSimWorldMap` ist bewusst ohne `UWorld` und ohne taktische Assets testbar und
hängt nicht von `MilSimGame` ab. Umgekehrt darf das Gefecht nicht von der Weltkarte abhängen, damit beide
Branches getrennt weiterleben und Gefechte auch ohne Weltkarte laufen.

## 3. Grundsätze

1. **Vertrag statt Typkopplung.** Zwischen den Modulen liegt ein **versioniertes JSON-Dokument**
   (`MilBattleRequest`, `MilBattleResult`). Jede Seite hat eigene Typen und einen eigenen Leser bzw. Schreiber.
   Keine Seite bindet die Header der anderen ein.
2. **Ein Einstieg.** `UMilBattleGateway` (Gefechtsseite) nimmt nur `FMilBattleRequest` an. Menü und Karteneditor
   erzeugen ebenfalls einen Request. `FMilScenarioSetup` bleibt das innere Arbeitsformat und wird aus dem Request
   abgeleitet, nicht umgekehrt.
3. **Stabile Herkunfts-IDs.** Jeder Verband, jedes Fahrzeug und jede Personalkategorie im Gefecht trägt die ID
   seines Weltkarten-Ursprungs. Der Bericht spricht nur in diesen IDs.
4. **Nie mehr als vorhanden.** Das Gefecht erzeugt höchstens die übergebene Stärke. Fehlt eine Zuordnung, ist das
   ein sichtbarer Datenfehler – es gibt keinen stillen Ersatz.
5. **Idempotent und prüfbar.** Request und Result tragen Paket-ID, Inhalts-Hash, Quellrevisionen und eine
   Vorgangs-ID. Ein Ergebnis gehört zu genau einem Paket.
6. **Reproduzierbar.** Startwert, Kartenparameter und alle Entscheidungen der Aufstellung kommen aus dem Request.
7. **Unbekannt bleibt unbekannt.** Das bekannte Feindbild je Seite wird übernommen (Aufklärungsstand zu
   Gefechtsbeginn). Das Gefecht deckt nichts auf, was die Weltkarte nicht wusste.
8. **Gleiches Ergebnisformat für alle Auflösungen.** Taktisch gespielt, KI gegen KI oder aggregiert
   (Weltkarten-Resolver): Der Bericht hat dasselbe Format (WK7 §11).

## 4. Datenvertrag Eingang: `MilBattleRequest` (Schemaversion 1)

| Block | Inhalt | Herkunft im Paket |
|---|---|---|
| Kopf | `schema` (1), `requestId`, `packageId`, `packageHash`, `engagementId`, `operationId` (Vorgang), Quellrevisionen, `seed`, `createdAt` | Id, ContentHash, Source*Revision, RandomSeed |
| Auflösung | `mode` = `Player` / `AI` (taktisch) – aggregiert läuft nicht über das Gefecht; `controlledSide` | ResolutionMode |
| Karte | genau eine Quelle: `mapAsset` (fertige Karte), `generated` (Generatorparameter: Größe, Startwert, Relief, Orte, Wald) oder `extract` (später: Ausschnitt realer Geodaten). Dazu **Georeferenz**: Mittelpunkt (Länge/Breite), Nordrichtung, Maßstab | BattleMapId, MapAssetPath, Center, RadiusKm |
| Umwelt | Datum/Uhrzeit, Wetter (Niederschlag, Nebel, Wind), Jahreszeit/Schnee | Zeitfenster; Wetter folgt in WK |
| Seiten | je Seite: `actorId`, Fraktion, Nation, Steuerung (Mensch/KI), Strategie bzw. Auftragsart, Aufstellungsraum (geo oder Kartenkoordinaten), Rückzugsrichtung | SideA/B, Aufträge |
| Verbände | je Verband: `formationId` (Herkunft), `parentFormationId`, `tacticalTemplateId`, Position (geo), **Ist-Stärke** je Personalkategorie (einsatzfähig/verwundet), **Systeme** je `systemId` (vorhanden/einsatzbereit/beschädigt), Munition und Kraftstoff je Ressource, Moral, Erfahrung, Bereitschaft | Formations[] |
| Aufträge | Ziel(e), Achse, Phasenlinien, Zeitpunkt, Abbruchbedingungen (Verlustgrenze, Zeit) → Strategie und Steuerungsmittel des Gefechts | SourceOrders |
| Feindbild | je Seite die bekannten gegnerischen `formationId` (für Lagekarte und KI-Planung) | Side*KnownEnemyFormationIds |
| Grenzen | Reservierungen: höchster zulässiger Verbrauch je Ressource; Zeitlimit des Gefechts | ResourceReservations, WindowEnd |
| Sieg | Bedingung (Ziel halten/nehmen, Verluste, Zeit) | aus dem Auftrag |

**Abbildungstabellen (Daten, nicht Code):**
- `Data/Battle/system_map.csv`: Weltkarten-`systemId` → Fahrzeugdefinition (über `FMilRealIdentity`).
- `Data/Battle/personnel_map.csv`: Personalkategorie → Einheitendefinitionen und Rollen.
- `TacticalTemplateId` → Gliederung (`UMilOrgTemplate`, Katalogname).

Fehlt eine Zuordnung, wird der Request abgelehnt, mit Liste der fehlenden IDs.

## 5. Datenvertrag Ausgang: `MilBattleResult` (Schemaversion 1)

| Block | Inhalt |
|---|---|
| Kopf | `schema`, `resultId`, `requestId`, `packageId`, `packageHash`, `operationId`, Abschlussgrund (Sieg/Niederlage/Rückzug/Zeit/Abbruch durch Spieler), Spielzeit, Startwert |
| je Verband (`formationId`) | gefallen, verwundet, vermisst, gefangen je Personalkategorie; Systeme zerstört/beschädigt/aufgegeben/erbeutet je `systemId`; Verbrauch Munition und Kraftstoff je Ressource; Moral und Erfahrung am Ende; Endposition (geo); zuletzt gültiger Auftrag |
| Raum | Kontrolle am Ende: gehaltene bzw. genommene Ziele; Geländegewinn als Linie bzw. Fläche in Geo-Koordinaten (über die Georeferenz) |
| Infrastruktur | zerstörte bzw. beschädigte Brücken, Straßen und Gebäude mit Weltkarten-`infrastructureNodeId`, soweit zugeordnet |
| Prüfsummen | Summen je Seite (vorher/nachher), damit der Import die Erhaltung prüfen kann (WK7 §12) |

Die Weltkarte übernimmt den Bericht atomar (WK7-M7). Das Gefecht schreibt nur den Bericht. Den Weltkartenzustand
ändert es nie selbst.

## 6. Ablauf

1. Weltkarte: Gefecht entschieden („taktisch spielen“) → Paket gebaut → `MilBattleRequest` (JSON) erzeugt und
   im Spielstand der Weltkarte als aktives Gefecht vermerkt (WK7 §14).
2. Übergabe: `UMilGameInstance::BeginBattle(RequestJson)` – die Spielinstanz hält den Request über den
   Levelwechsel. Danach wird die Gefechtskarte geladen (heute `L_World_Runtime`).
3. Gefecht: `UMilBattleGateway::BuildFromRequest` prüft Schema, Hash und Zuordnungen und leitet
   `FMilScenarioSetup` ab:
   - Karte bauen bzw. erzeugen, Georeferenz merken;
   - Kräfte mit **Ist-Stärke** aufstellen (§7);
   - Aufträge in Strategie und Steuerungsmittel übersetzen;
   - Herkunfts-IDs an Verbände und Fahrzeuge hängen.
4. Spiel: wie heute; die Aufstellungsphase ist je Request schaltbar.
5. Ende: Siegbedingung, Zeitlimit, Rückzug oder Abbruch → `UMilBattleGateway::BuildResult` → `MilBattleResult`
   (JSON) in der Spielinstanz und als Datei (`Saved/Battles/<requestId>.result.json`, Absicherung bei Absturz).
6. Rückkehr: Weltkarte laden; ihr Import liest das Result und wendet es einmal an.

Speichern im Gefecht: Der Spielstand enthält den Request (bzw. Hash und Pfad) und die Herkunfts-IDs. Nach dem
Laden entsteht dasselbe Result.

## 7. Stärke und Herkunft im Gefecht

- **Gliederung aus `tacticalTemplateId`, Stärke aus dem Paket.** Die Gliederung liefert die Sollstruktur. Die
  Ist-Stärke kürzt sie:
  - Personal je Kategorie: von den Gruppen her auffüllen, leere Gruppen entfallen.
  - Systeme je `systemId`: einsatzbereit = fahrbereit; beschädigt = Schadensbereiche vorbelegt; nicht
    einsatzbereit = nicht aufgestellt.
  - Die Regeln liegen als reine Funktionen in `MilSimCore`, mit Tests.
- **Munition und Kraftstoff** aus den Versorgungswerten; Obergrenze ist die Reservierung.
- **Moral, Erfahrung, Bereitschaft** auf die vorhandenen Werte des Gefechts abgebildet (Tabelle).
- **Herkunfts-IDs:**
  - `FMilOrgNode` bekommt ein additives Feld `OriginId` (Weltkarten-`formationId`; leer bei Menü-Gefechten).
  - Fahrzeuge erhalten `OriginSystemId`.
  - Die Felder werden mitgespeichert (SaveGame).

## 8. Georeferenz

Die Gefechtskarte ist ein lokales Rechteck. Der Request bringt Mittelpunkt, Nordrichtung und Maßstab mit:

- Hinweg: Aufstellungsräume, Ziele und Verbandspositionen werden von Geo- in Kartenkoordinaten umgerechnet.
- Rückweg: Endpositionen und Geländegewinn werden von Karten- in Geo-Koordinaten umgerechnet.

Reine Funktionen in `MilSimCore`, getestet mit Hin- und Rückweg auf unter 1 m.

## 9. Fehlerfälle

| Fall | Verhalten |
|---|---|
| Unbekannte Schemaversion (neuer als bekannt) | ablehnen mit Meldung; ältere Versionen über Migration lesen |
| Hash passt nicht zum Inhalt | ablehnen |
| fehlende Gliederung bzw. Zuordnung | ablehnen, Liste der fehlenden IDs |
| Karte nicht ladbar bzw. erzeugbar | ablehnen |
| Absturz bzw. Abbruch mitten im Gefecht | letzter Spielstand oder Result „abgebrochen“ ohne Verluste; die Weltkarte entscheidet |
| Result zu fremdem Paket | Import der Weltkarte lehnt ab (WK7 §12) |

## 10. Aufteilung auf die Branches

- **Dieser Branch (Gefecht):**
  - `MilSimCore`: `MilBattleContract.h/.cpp` mit Request/Result-Typen, JSON-Leser und -Schreiber, Migration,
    Stärke- und Georegeln.
  - `MilSimGame`: `UMilBattleGateway`, `OriginId`, Ergebnis erfassen.
  - Menü und Editor auf den Request umstellen.
- **Branch `weltkarte`:** Adapter Paket → Request-JSON und Result-JSON → Bericht (WK7-M5/M7), in
  `MilSimWorldMap`, nur gegen das JSON-Schema.
- **Gemeinsame Dateien:** nur additiv (`DefaultGame.ini`, `*.Build.cs`). Das Schema wird in diesem Dokument
  festgeschrieben und von beiden Seiten mit denselben Beispiel-JSONs getestet: `Data/Battle/Examples/`, je ein
  Request und ein Result.

## 11. Meilensteine

| Nr. | Inhalt | Prüfung |
|---|---|---|
| **GS-M1** Vertrag | `MilBattleContract`: Typen, JSON lesen und schreiben, Schemaversion, Hash, Beispieldateien | Rundlauf JSON ↔ Typ, Ablehnung bei falschem Hash bzw. unbekannter Version |
| **GS-M2** Request → Gefecht | `UMilBattleGateway::BuildFromRequest`: Karte (Asset bzw. Generator), Seiten, Kräfte aus `tacticalTemplateId`, Aufträge → Strategie, Herkunfts-IDs; Menü und Editor erzeugen Requests | Integrationstest: Beispiel-Request baut ein Gefecht mit den richtigen Verbänden und IDs |
| **GS-M3** Ist-Stärke | Kürzen nach Personal und Systemen, Schäden vorbelegen, Munition und Kraftstoff, Moral und Erfahrung | Kerntests der Regeln: nie mehr als übergeben; Integrationstest mit halber Stärke |
| **GS-M4** Ergebnis | `BuildResult`: Verluste, Verbrauch, Endpositionen, Ziele, Abschlussgrund; Datei und Spielinstanz | Test: Gefecht mit bekannten Verlusten → Result stimmt; Erhaltungssummen |
| **GS-M5** Georeferenz und Rückkehr | Geo ↔ Karte, Geländegewinn, Levelwechsel hin und zurück über die Spielinstanz, Speichern/Laden mitten im Gefecht | Rundlauf unter 1 m; Laden ergibt dasselbe Result |
| **GS-M6** Zusammenführung | nach dem Merge mit `weltkarte`: Adapter dort, End-to-End-Test Weltkarte → Gefecht → Weltkarte | ein Gefecht des regionalen Slice wird gespielt und genau einmal übernommen |

GS-M1 bis GS-M5 sind unabhängig von der Weltkartenoberfläche testbar. GS-M6 verbindet beide Ebenen über
Delegates im Spielmodul, ohne die Modulrichtung `MilSimWorldMap` → `MilSimGame` umzukehren.

## 12. Offene Fragen an den Benutzer

1. **Karte:**
   - Erst nur erzeugte Karten mit den Parametern aus dem Paket (Gelände-Typ aus der Region)?
   - Oder schon fertige Karten je Region?
   - Ein Ausschnitt realer Geodaten wäre deutlich später.
2. **Zeitlimit:** Endet ein Gefecht nach einer festen Spielzeit (aus dem Zeitfenster der Weltkarte) oder nur nach
   Siegbedingung bzw. Rückzug?
3. **Abbruch durch den Spieler:** Wird er als Rückzug gewertet (Verluste bis dahin gelten), oder wird das Gefecht
   aggregiert zu Ende gerechnet?
4. **Granularität der Verluste:** Je Personalkategorie und System genügt der Weltkarte (WK6)? Einzelne
   Soldaten-IDs werden nicht zurückgegeben.
5. **Reihenfolge:** Erst GS-M1/M2 vor dem Zusammenführen am Donnerstag, oder alles danach?

## 13. Umsetzung (2026-11-19, Branch `zusammenfuehrung`)

**Entscheidungen zu §12** – Vorgaben, bis der Benutzer anders entscheidet:
1. **Karte:** Hat das Paket ein Kartenpaket, gilt die passende Karte aus `UMilSimSettings::MenuMaps`. Sonst wird
   sie erzeugt: Größe = Durchmesser des Gefechtsraums, 1,5 bis 8 km; Startwert aus dem Paket.
2. **Zeitlimit:** nur, wenn die Anfrage eines setzt (`timeLimitMinutes > 0`); sonst Siegbedingung bzw. Rückzug.
3. **Abbruch durch den Spieler:** zählt als Rückzug der Spielerseite (`EMilBattleEndReason::Aborted`). Die Verluste
   bis dahin gelten.
4. **Verluste** je Personalkategorie und System, keine einzelnen Soldaten-IDs.
5. **Reihenfolge:** GS-M1/M2 sofort, vor dem Weiterarbeiten beider Stränge.

**Gebaut:**
- **Modul `MilSimContract`:**
  - Inhalt: `MilBattleContract.h/.cpp` mit `FMilBattleRequest` und `FMilBattleResult`, JSON lesen und schreiben,
    Schemaversion (neuere wird abgelehnt), SHA-1-Prüfsumme (`Seal`), `Validate` mit allen Befunden,
    `TopLevelFormations`, Georeferenz `GeoToLocal`/`LocalToGeo` (+X Norden, +Y Osten, cm).
  - Hängt nur von Core, Json und JsonUtilities ab. Gefecht und Weltkarte nutzen es, keines kennt das andere.
- **Gefecht (`MilSimGame`):**
  - `MilSim::BattleGateway::MakeSetup`: Anfrage → `FMilScenarioSetup`. Der Mensch führt Szenarioseite 0 mit der
    Spielerfraktion. Staaten `state:xx` werden über `Data/Battle/state_nations.csv` aufgelöst; ein unbekannter Staat
    bekommt allgemeine Kräfte. Gliederungen kommen aus `tacticalTemplateId`, erst Realdaten, dann allgemein; fehlt
    eine, wird die Anfrage abgelehnt.
  - `UMilGameInstance::StartBattle`: Die Anfrage bleibt bis zum Ende gemerkt.
  - `FMilOrgNode::OriginId` und `FMilScenarioForce::OriginId`: Herkunfts-IDs, mitgespeichert.
- **Weltkarte (`MilSimWorldMap`):** `MilSim::WorldMap::MakeBattleRequest(Package, Engagement, Forces, Operations,
  HumanActorId, …)` in `MilStrategicBattleRequest.h/.cpp`.
- **Rückweg (Nachtrag 2026-11-19):**
  - Ergebnis nach der Semantik des WK7-Berichts:
    - je Verband `moraleDelta` (−1..1), `experienceDelta` (0..1) und `displacementKm` (eigene Bewegung quer zur
      Front, positiv = vorgerückt);
    - im Kopf `territorialShiftKm` (positiv = Anfrage-Seite 0 hat Raum gewonnen), `infrastructure`
      (Objekt, Schadensanteil 0..1, Erklärung) und `summary`.
  - Die Anfrage trägt `infrastructureObjectIds` aus `InfrastructureNodeIds` des Pakets.
  - `Validate(Result, &Request)` prüft jetzt auch:
    - Verluste nicht über dem Bestand;
    - Verbrauch nicht über Vorrat und Freigabe;
    - Infrastruktur nur aus der Anfrage;
    - Wertebereiche.
  - `MilSim::WorldMap::MakeBattleReport(Result, Request, Package, Operations, …)` macht daraus den
    `FMilStrategicBattleReportRecord`, den `ImportBattleReport` annimmt:
    - ein Ausgang je Paketverband, mit allen Kategorien, Systemen und Reservierungen;
    - aufgegebene Systeme zählen als zerstört;
    - Raumgewinn und Verschiebung sind auf den Radius begrenzt.
  - Abbildung der Abschlussgründe:

    | Ergebnis | Bericht |
    |---|---|
    | Sieg des Initiators | `ObjectiveSecured` |
    | Sieg der anderen Seite | `AttackerRepulsed` |
    | Rückzug oder Abbruch | `Withdrawal` |
    | Zeitlimit oder offen | `Stalemate` |

  - **PLATZHALTER Phasen:** Das Gefecht erfasst keine Phasen. Der Bericht füllt die Phasen des Profils mit den
    Fähigkeiten des Pakets und setzt ihren Anteil aus dem Raumgewinn. Alle Wirkungen stehen in der Feuerphase.
  - Test `MilSim.WorldMap.BattleReturn` mit echter WK2–WK7-Sitzung: Paket → Anfrage → Ergebnis (JSON) → Bericht →
    Import → Anwendung; das Gefecht ist danach abgeschlossen und die Sitzung gültig.
- **Gemeinsame Referenz:** `Data/Battle/Examples/request_v1.json` und `result_v1.json`. Neu erzeugen mit
  `MilSimPerf.Contract.WriteExamples`, aber nur bei einer bewussten Vertragsänderung.
- **Tests:**
  - `MilSim.Core.BattleContract`
  - `MilSim.Game.BattleGateway.Setup`
  - `MilSim.Game.Integration.BattleGateway`
  - `MilSim.WorldMap.BattleRequest`: Paket → Anfrage → JSON → Gefecht nimmt an.
- **Nebenbei:** `FrontLengthKm` in `MilStrategicContacts.cpp` heißt jetzt `ContactFrontLengthKm`. Im Unity-Build
  stieß sie sonst mit der gleichnamigen Funktion in `MilStrategicFronts.cpp` zusammen.

**Regeln für beide Stränge:**
- Vertragstypen nur in `MilSimContract` ändern, neue Felder nur additiv.
- Eine Bedeutungsänderung erhöht `SchemaVersion` und bringt eine Migration in `FromJson`.
- Die Beispieldateien sind die gemeinsame Referenz.
- Die Weltkarte ruft `MakeBattleRequest` und übergibt das JSON (bzw. die Struktur) an `UMilGameInstance::StartBattle`.
  Den Weltkartenzustand verändert nur `ApplyBattleReport` (WK7-M7).

**GS-M4 – Ergebnis erfassen (2026-11-22):**
- `MilSim::BattleGateway::BuildResult` führt den Laufzeitzustand anhand der `OriginId` auf die stabilen
  `FormationId`s zurück. Erfasst werden Gefallene, Verwundete, Vermisste/Gefechtsunfähige und Gefangene,
  zerstörte bzw. beschädigte Systeme, Munitions- und Kraftstoffverbrauch, Moral, Endposition und Verschiebung.
- Jeder Wert wird auf Bestand, Vorrat und Verbrauchsfreigabe der Anfrage begrenzt. Das Ergebnis erhält die
  Anfrage-/Paket-/Operationskennung, wird gegen die ursprüngliche Anfrage validiert und erst danach versiegelt.
- `UMilGameInstance::CompleteBattle` ist idempotent und schreibt das JSON nach
  `Saved/Battles/BattleResult_<RequestId>.json`. Eine reguläre Entscheidung schließt automatisch ab; die
  Rückkehr zum Menü erzeugt bei einem noch laufenden Weltkartengefecht `Aborted` mit dem bisherigen Zustand.
- Seit GS-M3 tragen taktische Entitäten ihre Personal-/Systemkategorie der Anfrage; Verluste werden deshalb
  exakt je Kategorie statt über eine Reihenfolgenheuristik erfasst.
- Ziele werden bis zur taktischen Zielmodellierung aus der Anfrage übernommen; bei eindeutigem Sieg gilt der
  Sieger als Halter. Infrastrukturwirkungen bleiben leer, bis ein späterer Meilenstein taktische Schäden an
  konkreten Weltkartenobjekten modelliert.
- `MilSim.Game.Integration.BattleGateway` setzt bekannte Verluste und Verbrauchszustände, baut das Result und
  prüft Erhaltung, Seitenrückführung, Hash und JSON-Rundlauf.

**GS-M3 – Ist-Stärke und Anfangszustand (2026-11-22):**
- `MilSim::BattleGateway::ApplyInitialState` läuft nach dem Template-Aufbau und vor Anfangsstärke, Siegprüfung
  und KI. Überzählige Soldaten und Fahrzeuge werden mitsamt Organisations-/Besatzungsreferenzen entfernt; ein
  Request kann deshalb niemals mehr Kräfte erhalten, als er übergibt. Reicht das Template nicht aus, wird nur
  der vorhandene Bestand aufgestellt und der Mangel protokolliert.
- Jede verbleibende taktische Entität trägt in `UMilScenarioSubsystem` ihre Personal- beziehungsweise
  Systemkategorie aus der Anfrage. GS-M4 bildet Verluste dadurch exakt je Kategorie ab und muss nicht mehr die
  Reihenfolge der Kategorien schätzen.
- Moral wird direkt gesetzt, Erfahrung auf die verfügbaren taktischen Erfahrungsstufen abgebildet und
  Bereitschaft als komplementäre Anfangsermüdung übernommen. Bereits beschädigte Systeme erhalten einen
  nichtzerstörenden Vorschaden und werden im späteren Result nicht noch einmal als neuer Schaden gezählt.
- Modellierte Munitions- und Kraftstoffbestände werden auf `min(Request, physische Kapazität)` gesetzt. GS-M4
  merkt den tatsächlich gerundeten physischen Anfangswert und meldet nur die Differenz dazu als Verbrauch.
- Die Laufzeitabbildung wird beim Szenarioaufbau automatisch angewendet, wenn die Spielinstanz einen
  `FMilBattleRequest` hält. GS-M5 persistiert diese Laufzeitabbildung im Spielstand.
- Der Integrationstest nutzt bewusst nur acht Soldaten, drei Systeme, einen Vorschaden, reduzierte Moral und
  Bereitschaft sowie 100 Kraftstoffeinheiten und prüft anschließend den vollständigen GS-M4-Rückweg.

**GS-M5 – Georeferenz und Rückkehr (2026-11-25):**
- `MakeSetup` projiziert die geographischen Anfangspositionen in lokale Zentimeter. Daraus entstehen zwei
  gegnergerichtete Aufstellungsräume; Weltkartenziele werden als taktische Ziel-Kontrollpunkte übernommen.
- `BuildResult` bildet Endpositionen mit derselben Projektion zurück. Der vorhandene Vertragstest deckt den
  Geo-Rundlauf unter einem Meter ab.
- `ReturnToMenu` behält Anfrage, Seitenabbildung und Ergebnis als Rückkehrpaket; die Shell öffnet danach direkt
  die Weltkarte. Erst GS-M6 konsumiert und verbucht dieses Paket.
- Saveformat 2 persistiert Anfrage, Seitenabbildung, GS-M3-Kategorien/Baselines und die Munitionsbestände aller
  Waffenstationen. Der Integrationstest speichert ein laufendes Gefecht, verändert es weiter, lädt den Snapshot
  und erhält anschließend exakt denselben versiegelten Result-Hash wie vor dem Laden.

**GS-M6 – vollständiger End-to-End-Rücklauf (2026-11-26):**
- Die Operationsoberfläche startet ein aktives `TacticalPlayer`-Paket nun direkt. Unmittelbar vor dem
  Levelwechsel wird die unveränderte strategische Session unter `Saved/WorldMap/GS_ActiveBattleSession.json`
  gesichert und das Paket über `MakeBattleRequest` an `UMilGameInstance::StartBattle` übergeben.
- Nach Gefechtsabschluss öffnet die Shell die Weltkarte mit Anfrage und Ergebnis. `ApplyBattleResult` erzeugt
  Bericht, Import und Anwendung ausschließlich auf einer Arbeitskopie. Erst wenn alle Hash-, ID-, Revisions-,
  Bestands- und Reservierungsprüfungen bestehen, ersetzt sie die Session.
- Die stabile Vorgangs-ID aus der Request-ID macht einen Retry idempotent. Erst nach erfolgreicher Anwendung
  und erneutem Speichern quittiert die Weltkarte das Rückkehrpaket in der Spielinstanz.
- Der Test `MilSim.WorldMap.BattleReturn` prüft den vollständigen Vertragsweg, genau eine Anwendung beim Retry
  und bytegleichen Sessionzustand nach Ablehnung eines fremden Ergebnisses. Der manuelle Bedienweg steht in
  `docs/GS_M6_SIGHT_TEST.md`.
- Editor-Build, 2/2 Schnittstellentests und 511/511 reguläre `MilSim.`-Tests sind grün. Ein unter paralleler
  Editorlast einmalig überschrittenes WK5-Zeitbudget bestand isoliert und im vollständigen Wiederholungslauf.

**Kapitelstatus:** GS-M1 bis GS-M6 abgeschlossen. Spätere Erweiterungen können taktische Phasen und konkrete
Infrastrukturschäden detaillierter erfassen; sie ändern nicht den abgeschlossenen Übergabevertrag.
