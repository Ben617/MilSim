# MULTIPLAYER.md – Multiplayer-Vorbereitung

Stand: Ende Phase 3. **Es ist kein Multiplayer implementiert.** Dieses Dokument hält fest, welche Entscheidungen
späteren serverautoritativen Multiplayer ermöglichen und welche Systeme dafür erweitert werden müssen.

## Bereits vorbereitet

| Prinzip | Umsetzung in Phase 1 |
|---|---|
| Stabile IDs statt Actor-Zeiger | `FMilUnitId`, `FMilOrgId`, `FMilCommandId` (uint32, fortlaufend, nie wiederverwendet). UI, Auswahl, Kontrollgruppen und Befehle arbeiten nur mit IDs. |
| Trennung Anforderung / Ausführung | Eingabe erzeugt `FMilCommandRequest` (nur IDs, Tags, Werte). Einziger Ausführungsweg: `UMilCommandSubsystem::SubmitRequest`. |
| Server prüft alles | `MilSim::Commands::Validate` filtert nach Fraktion des Anfragenden und Existenz; Clients können nichts „vorbei“ befehlen. |
| Autoritative Erzeugung | `AMilScenarioSpawner` erzeugt Verbände nur mit `HasAuthority()`. |
| Simulation ≠ Darstellung | Zustand in `FMilUnitStore` (Subsystem), Actors sind transient und folgen dem Zustand (`UMilRepresentationSubsystem`). |
| Lokaler Zustand bleibt lokal | Auswahl (`FMilSelectionSet`) und Kontrollgruppen sind Client-Zustand und werden nie repliziert. |
| Keine Spiellogik in Widgets | Debug-Panel und HUD lesen nur; Auswahl läuft über `UMilSelectionComponent`, Befehle über das Befehlssubsystem. |
| Replizierbare Datenmodelle | Alle Zustands-Structs sind `USTRUCT`s mit `UPROPERTY`s (Werte, Tags, IDs, `FPrimaryAssetId` statt Objektzeiger). |
| Deterministische Logik | Formationszuordnung, Hierarchie-Reihenfolge, Bewegungsschritt sind deterministisch (Gleichstand → ID, stabile Reihenfolgen). |
| Simulations-LOD nach Gefechtsrelevanz (P3-M4) | Stufen nur aus dem Simulationszustand (nicht aus Kameras) → Server und Clients bräuchten keine Kamera; Reproduzierbarkeit inkl. `ResetStepPhase` (Szenariostart) per Test belegt. Netzwerk-LOD (Relevanz je Client) ist davon getrennt zu planen. |
| Aggregierte Verbände (P3-M5) | Aggregationsentscheidung nur aus dem Simulationszustand; ferne Verbände könnten später als ein Datensatz repliziert werden (Position, Stärke, Kampfwert) statt je Soldat – Grundlage für Netzwerk-LOD. |
| Auftragsmodell (P4-M1) | `FMilOrderOptions` ist Teil der Anforderung (replizierbare USTRUCTs); Status/Ergebnis entstehen nur in der Simulation (Server) und wären für die UI der Clients zu replizieren (`FMilOrder`-Zusammenfassung je Verband). |
| KI ohne Sonderrechte (P2-M6, P4-M8) | Verbands-KI erteilt Befehle und **Aufträge** (Angriff, Halten, Marsch) über `SubmitRequest` mit der Fraktion des Verbandes – auf dem Server identisch zu Spielerbefehlen; Befehlsketten zerlegt die Simulation selbst. KI-Parameter je Welt (`GetParamsMutable`) wären Teil der Sitzungskonfiguration. |
| Wasser/Luft (P5-M6/M7) | Wasserwege und Landeplatzsuche nur auf dem Server (Karteninhalt deterministisch); Clients erhalten Transform, Höhe und „in der Luft“. |
| Fahrzeug-KI (P5-M8) | KI läuft nur auf dem Server und nutzt den normalen Befehlsweg (Aufsitzen/Absitzen als Befehle). |
| Nahkampf und Erfahrung | Erfahrung, Handgranaten, Nahkampf und Aufgeben nur in der Simulation (Server), Zufall reproduzierbar je Einheit; Clients erhalten Stufe, Bestand, Zustand „gefangen“ und Ereignisse (Wurf, Explosion, Nahkampfausgang) für die Darstellung. |
| Taktikkapitel | Taktiken laufen nur auf dem Server (`UMilTacticSubsystem`, Eingang über den Befehl `Tactic`); Teilaufträge über den normalen Befehlsweg; Feuer auf einen Ort reproduzierbar je Einheit. Clients brauchen Taktik, Phase und Rolle je Verband für die Anzeige. Das Scharfschalten im Panel ist reine Eingabe (lokal). |
| Formationskapitel | Kataloge/Formationen sind Daten, die Prüfung liegt im Befehlsweg (Server); Plätze, Blickrichtungen, Ersatzform und Fahrzeugaufstellung nur in der Simulation (Versatz für „verteilt“ reproduzierbar aus der Verbands-ID); Clients brauchen nur Formations-Tags je Verband für die Anzeige. |
| Fahrzeugkampf (P5-M5) | Treffer, Bereichsschaden und Zerstörung nur in der Simulation (Server), reproduzierbarer Zufall je Fahrzeug/Station; Clients erhalten Bereichszustand, Stationsausrichtung und Schussereignisse gebündelt. |
| Bodenbewegung (P5-M4) | Kinematik deterministisch aus festen Schritten; Untergrund aus Volumen bzw. Physical Material (Karteninhalt, auf allen Seiten gleich); Clients brauchen nur Transform/Geschwindigkeit zur Interpolation. Fahrzeug-Navmesh nur auf dem Server. |
| Besatzung (P5-M3) | Ein-/Aussteigen und Sitzwechsel sind Befehle (`Mount`/`Dismount`/`SwitchSeat`), die Prüfung „eigene Gruppe“ läuft in der Simulation (Server); die Vorschau nutzt dieselbe Prüfung. Sitzbelegung ist Teil des Fahrzeugzustands. |
| Fahrzeuge (P5-M2) | Eigener Speicher mit eigenen IDs (`FMilVehicleId`), Simulation nur über IDs; Replikation wie beim Einheitenspeicher gebündelt (Transform, Zustand, Sitzbelegung), Definitionen als Assets nur referenziert. |
| Wahrnehmung (P5-M1) | Kontaktlisten je Fraktion sind die Grundlage für Relevanz und Nebel des Krieges: ein Client dürfte nur die Kontakte seiner Fraktion (gesehen genau, gehört ungefähr) erhalten, nicht alle Einheiten. |
| Spieltempo (Phase-4-Abschluss) | Zeitskalierung ändert nur, wie viele feste Schritte je Echtzeitsekunde laufen – Simulation bleibt reproduzierbar. Im Mehrspieler Sitzungseinstellung des Servers (Pause/Tempo nur per Abstimmung bzw. Host); `AMilPlayerController::SetSimulationSpeed` würde zum Server-RPC. |
| Moral, Deckung, Gefahr (P4-M6/M7) | Moral/Unterdrückung als Fragment im Store, Deckungspunkte deterministisch aus der Karte, Gefahrenkarte je Fraktion nur aus Simulationsdaten (sortiert, reproduzierbar). Clients bräuchten nur Zusammenfassungen (Haltung, „unterdrückt“, „in Deckung“); die Gefahrenkarte der Gegenfraktion darf **nicht** repliziert werden (Informationsvorteil). |
| Reproduzierbarer Zufall (P2-M5) | Streuung aus einem Zufallsgenerator je Einheit mit festem Startwert, Zustand im Fragment gespeichert. |
| Fester Simulationstakt (P2-M1) | Simulation läuft in festen Schritten (`UMilSimulationSubsystem`); Befehle werden eingereiht und am Schrittbeginn wirksam – Grundlage für Server-Takt, Replays und Lockstep-Optionen. |

## Später zu erweitern

| System | Nötige Erweiterung |
|---|---|
| `AMilPlayerController` | `OnCommand`/`OnStop` rufen statt des Subsystems einen `Server_SubmitCommand(FMilCommandRequest)`-RPC auf. Fraktion des Anfragenden **serverseitig** aus dem PlayerState bestimmen, nicht aus dem Request übernehmen. |
| `UMilCommandSubsystem` | Läuft nur auf dem Server; Rückmeldung (angenommen/abgelehnt) per Client-RPC. Rate-Limits gegen Befehlsfluten. |
| `UMilSimSettings::DefaultPlayerFaction` | Ersetzen durch Fraktion/Team im PlayerState (Sandbox-Konfiguration, Phase 7). |
| `FMilUnitStore` | Replikation nicht pro Actor, sondern gebündelt: Relevanz je Client (Sichtbereich, eigene Fraktion), Netzwerk-LOD (Positionsquantisierung, seltener für ferne Einheiten), Delta-Kompression (z. B. FastArray/Iris). Abhängig vom Mass-Umstieg (Phase 3, Mass Replication). |
| `FMilOrganizationModel` | Replikation als eigene, selten geänderte Struktur (Delta bei Umhängen/Entfernen). `IdToIndex`-Maps nach Empfang neu aufbauen. |
| `UMilRepresentationSubsystem` | Clientseitige Interpolation zwischen Server-Updates statt direkter Übernahme. |
| `UMilMovementSubsystem` | Server simuliert; Clients nur Darstellung/Interpolation (optional Vorhersage für eigene Einheiten). |
| ID-Vergabe | `FMilIdAllocator` nur auf dem Server; Clients erzeugen keine IDs. |
| Navigation | Pfadsuche, Folger-Umwege und Navmesh-Prüfungen nur auf dem Server; Clients brauchen kein Navmesh. |
| `UMilCombatSubsystem` | Treffer und Schaden nur serverseitig; Clients erhalten Schuss-Ereignisse (Leuchtspuren/Effekte) gebündelt und gedrosselt. Ausrüstungskapitel: berechnete Geschosse (`FMilGrenade`), gelegte Ladungen, Leuchtkugeln und Signalmarken sind Serverzustand; Clients brauchen nur Abschuss/Einschlag-Ereignisse (`OnShellLaunched`, `OnExplosion`, `OnFlare`, `OnSignal`) und ggf. Bahnpunkte zur Darstellung. Die Rückmeldung der Feueranforderung (`FFireMissionReport`) muss per Client-RPC an den Anfordernden. |
| `FMilUnitSecondary` | Zusatzwaffe als Fragment (Definition per Asset-ID übertragen, nicht als Zeiger); Bestand und Phase replizieren, Auftrag/Einschießen nur serverseitig. |
| Minimap | Rein lokal; zeigt Gegner nur aus den Kontakten der eigenen Fraktion – auf Clients müssen diese Kontakte (nicht die wahren Positionen) übertragen werden. |
| Speichern/Laden | `SaveGame`-Flags sind gesetzt; Allokatoren nach Laden mit `ReserveUpTo` nachführen. |

## Logistik (Phase 6)

- Bestände (Depots, Laderaum, Soldaten) ändern sich nur im Simulationsschritt über Befehle (`Load`, `Unload`, `Resupply`, `Repair`) und Ereignisse – serverautoritativ geeignet. Replizieren später: Depotbestände und Fraktion (selten), Laderaum je Fahrzeug, Phase laufender Versorgungsaufträge (Anzeige).
- `FMilInventory` ist ein USTRUCT mit `SaveGame` – speicher- und replizierbar.

## Pioniere (Kapitel Pioniere)

- Bauwerke, Minenfelder und Sprengfallen liegen im `UMilEngineeringSubsystem` (Server); Änderungen über Befehle (`Build`, `ClearLane`, `Defuse`, Sprengladung) und Explosionen. Replizieren später: Bauwerke (Typ, Ort, Fraktion, Fortschritt, Zustand), **Wissen je Fraktion** (Minenfelder/IEDs nur an die wissende Seite senden – sonst Informationsleck), Navmesh-Änderungen auf allen Rechnern aus dem Bauwerkszustand ableiten.

## Kapitel Zurückgestellte Punkte

- Bauvorschau ist rein lokal (Actor nur beim Spieler); entscheidend ist der Befehl mit Ort und Ausrichtung (`bHasTargetYaw`), den der Server erneut prüft (`CanPlaceStructure`).
- Nebelwolken sind Serverzustand (Ort, Radius, Alter); Clients brauchen nur Entstehung und Wind, die Ausbreitung ist deterministisch (`MilSim::Smoke::Advance`). Szenario-Einstellungen (Wind, Schützenminen) einmal beim Start übertragen.
- Minenfelder und Sprengfallen der Spieler wie die des Szenarios nur an die wissende Seite senden; Verlegen/Legen/Zünden laufen über Befehle.

## Kapitel H Strukturen

- Besetzung, Räumen, Schadensstufen, Durchbrüche und Brücken sind Serverzustand im Pioniersystem; Clients brauchen je Gebäude Stufe, stehende Geschosse, Durchbrüche und je Besetzer den Platz (Darstellung an Fenster/Dach). Navmesh-Änderungen (Trümmer) folgen auf allen Rechnern aus dem Gebäudezustand.
- Innenplätze sind verdeckt: Positionen dieser Soldaten nicht an die Gegenseite senden.

## Kapitel A Landstreitkräfte

- Deichsel, Aufbauzustand, Brückenaufträge und Stellungswechsel sind Serverzustand (`UMilVehicleSystemsSubsystem`); Clients brauchen je Fahrzeug Zustand (gekoppelt, im Aufbau, betriebsbereit) und die gelegten Brücken (Bauwerke).
- Lenkflugkörper sind wenige Serverobjekte; Clients brauchen Start, Flugbahn (Ort je Netzschritt) und Einschlag.
- Radar-, Ortungs- und Peilkontakte nur an die eigene Fraktion; Stören/Relais wirken serverseitig über den Befehlsverzug.
- Verwundete: Zustand (verwundet, stabilisiert, aufgenommen) je Soldat an die eigene Fraktion; der Gegner sieht nur „ausgefallen“.

## Kapitel D Kommandostrukturen

- Steuerungsmittel sind Serverzustand je Fraktion und gehen nur an diese Fraktion (Gegner sehen sie nicht); Zeichnen und Löschen werden später zu Befehlsanforderungen (heute direkter Aufruf im PlayerController).
- Befehlsverzug läuft im Server (`ExecuteAtStep` in der Warteschlange); Clients brauchen nur „unterwegs (n s)“ als Rückmeldung.
- Unterstellen und Kampfgruppen ändern den Organisationsbaum: Baumänderungen an alle Clients der Fraktion.
- Meldungen je Fraktion nur an deren Spieler; taktische Zeichen fremder Verbände nur aus den eigenen Kontakten bilden (wie heute `CollectSymbols` mit `IsSeenBy`).

## Bewusst nicht vorbereitet (Phase 1)

- Kein PlayerState mit Fraktion/Team, keine Sitzungs-/Lobby-Logik.
- Keine Client-Rückmeldung über abgelehnte Befehle außer lokalem HUD-Text.

## Kapitel F1 Menü (2026-10-20)

- Die Aufstellung (`FMilScenarioSetup`) ist reine Daten und wird serverseitig im `UMilScenarioSubsystem` aufgebaut; für Multiplayer muss sie vom Host an die Clients bzw. aus einer Lobby kommen (heute: `UMilGameInstance` lokal).
- Seitenwahl (Spieler je Fraktion), Lobby und Bereitschaft fehlen; Pausemenü pausiert lokal (`SetPause`) – im Mehrspieler nur durch den Host.

## WK7-M1 Operationsvertrag (2026-11-13)

- Operationspaket, Auftragstypen und Auflösungsverträge sind statische, versionsgebundene Daten und werden
  später vom Server vorgegeben; Clients dürfen keine eigenen Paketrevisionen anwenden.
- Frontabschnitte, Zuweisungen, Operationsaufträge und Gefechte sind serverautoritativ. Die in Format 16
  eingeführten stabilen IDs und Revisionen bilden die Grenze für spätere Befehlsanforderungen.
- Battle-Package-Datensätze tragen Hash und Ausgangsrevision; Gefechtsberichte referenzieren diesen Hash und
  werden nur einmal serverseitig angewendet. Transport, Signatur und Relevanzfilter folgen in späteren
  WK7-Meilensteinen; WK7-M1 implementiert noch keinen Netzwerkverkehr.

## WK7-M2 Dynamische Frontabschnitte (2026-11-16)

- Freie Frontlinie, Abschnittsintervalle und append-only Revisionen sind autoritativer Sessionzustand. Clients
  senden später nur Änderungsanforderungen und erhalten relevante Linienpunkte, Abschnitts-IDs und Revisionen.
- Die Neuberechnung ist deterministisch sortiert und übernimmt alle Fronten atomar. Temporäre Abtastpunkte zur
  räumlichen Zuordnung sind weder SaveGame- noch Replikationszustand.
- Verwaltungsregionen und nahe Infrastruktur werden nur per stabiler ID referenziert. Es gibt keine zu
  replizierende Hex- oder Kartenkachelstruktur.

## WK7-M3 Zuweisungen und Operationsaufträge (2026-11-16)

- `SetFrontAssignment`, `CancelFrontAssignment`, `SetOperationOrder` und `TransitionOperationOrder` sind die
  späteren serverseitigen RPC-Ziele. Ein Client sendet nur IDs, gewünschte Werte, Soll-Revision und Begründung.
- Der Server prüft Akteurssteuerung, Besitz des Verbands, Frontseite, verfügbare Anteile, Auftragsdefinition und
  Statusübergang. Der Client darf weder gebundene Anteile noch Revisionen selbst festschreiben.
- Append-only Revisionen ermöglichen Ablehnung veralteter Befehle und eine nachvollziehbare Zustandsfolge.
  Repliziert werden später der aktuelle relevante Zustand und bestätigte Revisionen; die vollständige Historie
  kann serverseitig bleiben oder nur für berechtigte Operationsstäbe übertragen werden.
- Operationsansicht und Overlays sind reine Ableitungen. Verdeckte gegnerische Zuweisungen und Aufträge dürfen
  später nur gemäß eigener Aufklärung und Relevanzfilter an Clients gelangen.

## WK7-M4 Kontakt und Gefechtskandidaten (2026-11-17)

- Kandidaten werden serverseitig aus dem vollständigen autoritativen Zustand abgeleitet. Clients senden nur
  eine gewünschte Auflösungsart, Akteur, Soll-Revision und Begründung.
- Der Server prüft Kriegsbeziehung, Frontkorridor, Zuweisung, Auftrag und Zustandsübergang. Eine veraltete oder
  fremde Entscheidung verändert weder Kandidat noch Historie.
- Relevanz und Aufklärung begrenzen später die replizierte Evidenz: Ein Client darf aus Gegner-IDs,
  Quellaufträgen oder Abständen keine unbekannten Feindinformationen gewinnen. Die vollständige
  Revisionshistorie kann serverseitig bleiben.

## WK7-M5 Battle-Package und taktischer Übergang (2026-11-17)

- Nur der Server materialisiert das Battle-Package und reserviert Formationsbestände. Ein Client kann weder
  Quellrevisionen, Zufallsstartwert, Ressourcenobergrenzen noch den Inhaltshash festlegen.
- Das vollständige Manifest bleibt autoritativ. An beteiligte Clients wird später nur das eigene Lagebild mit
  dem je Seite getrennten bekannten Feindbild repliziert; vollständige gegnerische Snapshots sind
  serverintern beziehungsweise ausschließlich für den zuständigen Resolver bestimmt.
- Der SHA-256 und die Paket-ID binden Level-/Resolver-Übergabe und späteren Gefechtsbericht an exakt denselben
  Schnappschuss. Netzwerktransport und Signatur kommen später, ohne den Datenvertrag zu ändern.
- Ein Server kann ein taktisches Level laden oder einen KI-/Aggregat-Worker starten. Alle drei Wege erhalten
  denselben roundtrip-geprüften Manifesttyp und dürfen nur innerhalb der reservierten Obergrenzen wirken.

## WK7-M6 KI- und aggregierte Auflösung (2026-11-19)

- Der Server oder ein autorisierter Resolver-Worker führt die sechs Phasen aus. Clients dürfen weder Seed,
  Phasengewichte, Zufallsfaktoren noch Ergebniswirkungen bestimmen.
- Aggregierter Resolver und taktische KI benutzen denselben unveränderlichen Manifest- und Berichtvertrag.
  Ein taktischer Spieler liefert später denselben Berichttyp zurück, wird aber nicht serverseitig automatisch
  durch den Aggregatresolver ersetzt.
- Paket-Hash und eigener Bericht-Hash erlauben dem Server, Wiederholung, Manipulation und einen Bericht für das
  falsche Gefecht abzuweisen. Die vollständigen Dimensionswerte bleiben gemäß Aufklärung und Relevanzfilter
  serverintern; Clients erhalten nur ihr zulässiges Lage- und Ergebnisbild.
- Deterministischer Seed, stabile Sortierung und paketabgeleitete Zeit ermöglichen reproduzierbare Workerläufe.
  Der atomare serverseitige Import der validierten Wirkung folgt in WK7-M7.

## WK7-M7 Gefechtsbericht und atomarer Rücklauf (2026-11-19)

- Nur der autoritative Server ruft `ApplyBattleReport` auf. Ein Client oder Resolver-Worker liefert höchstens
  Bericht, Berichtshash und externe Vorgangs-ID; er darf weder Ausgangsrevisionen noch reservierte Mengen oder
  den resultierenden Weltkartenzustand setzen.
- Paket- und Berichtshash sowie Front-, Abschnitts-, Gefechts-, Formations-, Detail- und Inventarrevisionen
  bilden gemeinsam die Compare-and-swap-Grenze. Bei Konflikt wird die komplette Anforderung abgewiesen und
  kein Teilzustand repliziert.
- Die append-only Anwendungshistorie ist die spätere Deduplicationsquelle für Retries nach Timeout. Derselbe
  Vorgang liefert den bestätigten Abschluss erneut; eine andere ID darf denselben Bericht nicht doppelt buchen.
- Nach dem Commit werden nur autorisierte Ergebnisansichten, geänderte Formation-/Versorgungszustände und
  relevante freie Frontpunkte repliziert. Vollständige Verluste und gegnerische Detailwerte unterliegen weiter
  Aufklärung und Relevanzfilterung.

## WK7-M8 Operationsoberfläche und regionaler End-to-End-Slice (2026-11-19)

- Die drei UI-Schaltflächen sind ausschließlich Anforderungen an die autoritative Befehlsgrenze. Der Client
  darf Modus, Akteur und Soll-Revision vorschlagen, aber weder Paket, Seed, Reservierung noch Ergebnis erzeugen.
- Taktische Spielerpakete können später an einen autorisierten Match-/Level-Worker übertragen werden. Dessen
  Bericht wird serverseitig mit Paket-Hash, Modus, Seed und vollständigem Vertragsvalidator importiert, bevor
  der atomare Rücklauf den replizierten Zustand verändert.
- Auftrags- und Gefechtsoverlay erhalten nur relevanten bestätigten Zustand. Das Aufklärungsoverlay verwendet
  ausdrücklich das seitenspezifische bekannte Feindbild; unbekannte Formationen und vollständige gegnerische
  Snapshots dürfen nicht an den Client gelangen.
- Save/Load und Retry nutzen stabile Paket-, Bericht- und Vorgangs-IDs. Offene Pakete bleiben wiederaufnehmbar,
  angewendete Berichte werden durch die append-only Anwendungshistorie dedupliziert.

## WK8-M1 Freies-Spiel-Vertrag (2026-11-26)

- Der autoritative Server wählt und signiert später Szenario, Session-ID, Spielerakteur, Schwierigkeit und Seed.
  Clients dürfen diese Werte beim Beitritt anfordern, aber nicht nach Sitzungsbeginn verändern.
- Paket-ID und Revision binden alle Szenarioregeln. Der persistierte Seed und stabile IDs bilden die Grundlage
  für reproduzierbare Serverentscheidungen und Worker-Retries.
- Legacy-Sessions werden nicht automatisch zu laufenden Freien Spielen; dadurch entstehen bei Migration weder
  Eigentümerschaft noch Spielerrechte aus fehlenden Daten.

## GS-M6 Atomarer End-to-End-Rücklauf (2026-11-26)

- Der spätere autoritative Server übernimmt die Rolle des heutigen Spielinstanz-/Weltkarten-Delegates. Ein
  Client darf ein taktisches Resultat übermitteln, aber weder strategische Session noch Anwendung quittieren.
- `ApplyBattleResult` prüft Resultat und eingefrorenes Paket, importiert und bucht auf einer Arbeitskopie und
  veröffentlicht nur den vollständigen Commit. Application-ID und Berichtshash bilden die Deduplicationsgrenze
  für Timeout, Wiederverbindung und Worker-Retry.
- Das Rückkehrpaket wird erst nach erfolgreicher Persistenz konsumiert. In einem Netzspiel entspricht dies der
  dauerhaften Serverbestätigung, nach der Clients ausschließlich den relevanten neuen Zustand repliziert erhalten.

## GS-M5 Georeferenz, Rückkehr und Gefechtspersistenz (2026-11-25)

- Projektion, Aufstellungsräume und Ziele werden serverseitig aus dem validierten Request erzeugt. Clients
  dürfen keine abweichende taktische Herkunft oder strategische Endposition einspeisen.
- Das Rückkehrpaket bleibt in der autoritativen Spielinstanz, bis die Weltkarte es genau einmal konsumiert.
  Levelwechsel und UI-Navigation sind damit keine strategische Buchung.
- Ein Mid-Battle-Save enthält Request, Seitenabbildung und alle ergebnisrelevanten Anfangsbaselines. Laden darf
  weder Bestand regenerieren noch Verbrauch doppelt zählen; der Result-Hash bleibt identisch.

## GS-M4 Taktisches Ergebnis (2026-11-22)

- `BuildResult` ist deterministisch aus dem autoritativen Gefechtszustand und der ursprünglichen Anfrage zu
  bilden. In einem späteren Netzspiel darf ausschließlich der Server beziehungsweise Match-Worker diese
  Funktion aufrufen; Clients liefern keine Verlust- oder Verbrauchszahlen.
- Request-/Paketkennung, Paket-Hash und Result-Hash binden den Rückweg. `CompleteBattle` ist idempotent, sodass
  Siegprüfung, UI und Retry denselben Abschluss nicht doppelt erzeugen oder anwenden.

## GS-M3 Taktischer Anfangszustand (2026-11-22)

- Nur der autoritative Server beziehungsweise Match-Worker darf `ApplyInitialState` ausführen. Die Kategorien
  und Anfangsbaselines stammen aus dem validierten Request und sind keine vom Client veränderbaren Werte.
- Reduzierter Bestand wird vor Simulationsbeginn hergestellt. Damit können Replikation und Relevanzfilter keine
  Template-Entitäten offenlegen, die der strategische Verband nicht besitzt.

## WK8-M2 Neues Spiel und Akteurswahl (2026-11-27)

- Im späteren Netzspiel ist die Auswahl eine Client-Anforderung. Nur der Server lädt und validiert die gebundenen
  Pakete, erzeugt die Session-ID und veröffentlicht den vollständigen Anfangszustand.
- Der Client darf Szenario, spielbaren Akteur, Schwierigkeit und Seed vorschlagen, aber keine Steuerungsrollen
  oder Teilzustände einspeisen. Ein fehlgeschlagener Start veröffentlicht keine teilweise initialisierte Session.
- Lobby- und Sitzplatzbelegung müssen später zusätzlich autorisieren, welcher Benutzer welchen `Human`-Akteur
  belegt; der WK8-M2-Vertrag hält bereits die dafür stabile Akteurs-ID.

## WK8-M3 Strategische Ziele und Abschluss (2026-11-27)

- Nur der autoritative Server wertet Zielbedingungen aus und setzt `Completed`. Clients erhalten Fortschritt,
  Erklärung und Abschluss als bestätigten Sessionzustand, dürfen aber weder Gewinner noch Messwerte vorschlagen.
- Auswertung verwendet ausschließlich autoritative Kontrolle, Infrastrukturzustände, bekannte
  Einheitenbereitschaft und Serverzeit. Ein bereits abgeschlossener Vertrag ist idempotent und schützt gegen
  doppelte Abschlussereignisse bei Retry oder Wiederverbindung.
- Format-17-Clients dürfen nach Migration keinen lokalen Zielfortschritt ergänzen; der Server erzeugt die erste
  Format-18-Auswertung aus Paketrevision und vollständigem Zustand.

## WK8-M4 Gemeinsamer strategischer Zeitschritt (2026-11-27)

- Nur der autoritative Server darf `AdvanceFreePlayStrategicStep` ausführen. Ein Client fordert höchstens eine
  zulässige Zeitfortsetzung an; Seed, Revision, Phasenfolge und Änderungszahlen entstehen serverseitig.
- Der vollständige Schritt ist eine Transaktion. Replikation beginnt erst nach Gesamtvalidierung, sodass Clients
  nie einen Zustand zwischen Politik-, Logistik-, Front- und Siegphase beobachten.
- Schritt-ID und Revision bilden die spätere Retry-/Quittierungsgrenze. Format-18-Sessions starten nach Migration
  ohne erfundene Historie bei Revision null; der nächste autoritative Schritt ist Revision eins.

## WK8-M5 Strategische KI und Prioritäten (2026-11-27)

- Nur der autoritative Server führt den strategischen KI-Planer aus. Clients dürfen weder Faktoren noch Ziel,
  Formation, Frontzuweisung oder Operationsauftrag vorgeben.
- Die Entscheidung verwendet ausschließlich autoritative eigene Zustände und bekannte Zielwerte. Unbekannte
  gegnerische Detaildaten werden nicht repliziert oder für die Priorisierung vorausgesetzt.
- Entscheidung, Frontzuweisung und Auftrag entstehen innerhalb desselben strategischen Schritts über die
  bestehenden Revisions- und Autorisierungsgrenzen. Replikation beginnt erst nach vollständiger Validierung.
- Die Format-20-Historie ist ein Auditbeleg für Erklärung und Retry-Abgleich. Ein Format-19-Client erhält keine
  erfundene ältere KI-Historie; neue Entscheidungen entstehen erst durch einen autoritativen Folgeschritt.

## WK8-M6 Szenarioereignisse (2026-11-27)

- Nur der autoritative Server vergleicht Szenariozeit und Ereignistermine. Clients können weder Ereignisse
  auslösen noch Mobilisierung, Verstärkung oder Produktionsauftrag direkt bestätigen.
- Ereignis-ID und Anwendungshistorie verhindern Doppelbuchungen bei Retry und Wiederverbindung. Die vollständige
  Ereignisgruppe wird erst nach erfolgreicher Validierung repliziert.
- Format-20-Sessions beginnen nach Migration ohne erfundene Anwendungshistorie; fällige Ereignisse werden beim
  nächsten autoritativen Schritt aus dem gebundenen Paket nachvollziehbar angewendet.

## WK8-M7 Freies-Spiel-Oberfläche (2026-11-27)

- Die Oberfläche rendert ausschließlich replizierten Paket- und Sessionzustand. Zeit, Zielauswertung,
  Ereignisanwendungen und Abschlussbericht werden nicht clientseitig fortgeschrieben.
- Pause, Fortsetzen, Speichern und Laden sind Anforderungen an die autoritative Grenze. Reine Overlay-Schalter
  bleiben lokaler View-Zustand und verändern keine Simulation.

## WK8-M8 Regionaler End-to-End-Slice (2026-11-27)

- Der Server kann einen vollständigen 30-Tage-Lauf über dieselben revisionsgebundenen Schritte fortsetzen; ein
  Save/Load bei Revision 10 verändert weder Ereignis- noch Abschlusssemantik.
- Periodenbuchungen sind serverseitige, deterministische Auditverdichtung innerhalb eines bestätigten Schritts.
  Clients erhalten den validierten Endbestand und die kompakte anschließende Historie, nicht stündliche
  Zwischenzustände.
- Gefechtswege für Aggregat, Taktik-KI und Spieler bleiben über Paket-Hash, Bericht und atomaren Rücklauf an den
  strategischen Zustand gebunden.

## WK9-M1 Kampagnenvertrag (2026-11-29)

- Im späteren Netzspiel lädt und validiert ausschließlich der Server das Kampagnenpaket. Ein Client kann
  Kampagne, Akteur und Schwierigkeit anfordern, aber Paketrevision, Seed und Lebenszyklus nicht festlegen.
- `Configured` ist noch kein veröffentlichter Kampagnenstart. Erst M2 darf nach vollständiger Initialisierung den
  autoritativen Zustand auf `Running` setzen.
- Format-21-Spielstände erhalten bei Migration keine Kampagne; Lobby- oder Clientdaten dürfen fehlende Auswahl
  und Fortschritt nicht ergänzen.

## WK9-M2 Autoritativer Kampagnenstart (2026-11-29)

- Im späteren Netzspiel führt ausschließlich der Server die Starttransaktion aus. Clients senden nur Kampagne,
  Akteur und Schwierigkeit als Anfrage; Paketrevision, Seedfreigabe und Startbeleg sind autoritativ.
- Der laufende Zustand wird erst nach vollständiger Paket- und Sessionvalidierung veröffentlicht. Dadurch kann
  kein Client einen teilweise initialisierten Prolog- oder Kapitelzustand beobachten.
- Prologtexte sind Paketdaten. Der replizierbare Vertrag enthält nur stabile Referenzen und verhindert, dass
  lokalisierte Clienttexte Teil des autoritativen Simulationszustands werden.

## WK9-M3 Autoritative Kapitelübergänge (2026-12-01)

- Nur der Server wertet Kapitelbedingungen gegen den bestätigten strategischen Zustand aus und hängt einen
  Übergang an die Historie an.
- Clients können ein erlaubtes Folgeziel anfragen, aber weder Zeitpunkt, Revision noch Begründungsbeleg setzen.
- Die fortlaufende Revision und eindeutige Zielkapitel verhindern doppelte oder verspätet wiederholte
  Übergangsbefehle.

## WK9-M4 Replizierbarer Erhaltungsbeleg (2026-12-01)

- Der Server berechnet und persistiert den Weltzustandsfingerabdruck innerhalb derselben autoritativen
  Übergangstransaktion.
- Clients können den Beleg nachrechnen, aber weder einen abweichenden Hash noch einen angeblich verifizierten
  Altübergang einspeisen.
- Da Kampagnenmetadaten aus der Hashsicht entfernt werden, beweist der Beleg genau die unveränderte strategische
  Welt und bleibt unabhängig von der neuen Kapitel-ID.
