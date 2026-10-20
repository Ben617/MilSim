# CONCEPT_MENU.md – Kapitel F1: Gefechtsaufstellung (Menü zum Auswählen von Kräften, Gegnern und Karte)

Stand: 2026-10-20. **Umgesetzt** (F1-M1 … F1-M5, Tag `menu`, Ergebnis §11; Sichttest durch den Benutzer offen). **Zur Umsetzung freigegeben** (Benutzer 2026-10-19: „Danach implementiere das Menü“, im Anschluss an Kapitel H2) mit den Erweiterungen in §10 und den Vorschlägen in §9. Auftrag des Benutzers (2026-10-19): „Konzipiere ein Menü, von dem man – nachdem die Konzepte für Strukturen entwickelt wurden – diese auswählen kann und diese dann mit ausgewählten Gegnern auf einer ausgewählten Karte erscheinen.“ Reihenfolge laut Benutzer: 1. dieses Konzept, 2. Vorlagen der Einheiten (`docs/CONCEPT_ORGANIZATIONS.md`, Kapitel I), danach Umsetzung des Menüs, 3. Strukturen (`docs/CONCEPT_STRUCTURES2.md`), 4. Weltbau und Weltgenerierung (`docs/CONCEPT_WORLD.md`).

Das Menü zieht einen Teil von Kapitel F (Menü, bisher Phase 8) und P7-M2 (Sandbox-Konfiguration) vor: Es ist der Einstieg ins Spiel, solange es noch kein vollständiges Hauptmenü gibt.

## 1. Ausgangslage

- Szenarien entstehen heute nur über Karten mit `AMilScenarioSpawner` (fest im Level) bzw. über Tests und Lastfälle; Startkarte ist `L_Phase2_Sandbox`.
- Verbände sind Organisations-Templates (`UMilOrgTemplate`, rund 60 Stück), ohne Katalog, Gattung oder Kurzbezeichnung; die vollständigen Gliederungen (Bataillon, Brigade) kommen mit Kapitel I.
- Szenario-Einstellungen liegen im `AMilScenarioSettingsActor` (Wind, Schützenminen, Befehlsverzug, Verwundung).
- Kein UMG/CommonUI im Projekt; die Oberfläche ist Slate (Befehlsleiste, Kopfleiste, Organisationsbaum).

## 2. Ziel

Ein Spieler startet das Spiel, wählt **Karte**, **eigene Kräfte** (aus dem Katalog der Gliederungen), **Gegner** (Kräfte und KI-Verhalten), **Aufstellungsräume** und **Szenario-Optionen** und beginnt das Gefecht. Die Auswahl ist eine **Szenariobeschreibung** (Daten), die auch gespeichert, geladen und später vom Szenario-Editor (Phase 7) und von der Weltgenerierung (`CONCEPT_WORLD.md`) erzeugt werden kann.

## 3. Ablauf (Bildschirme)

1. **Startbildschirm:** „Neues Gefecht“, „Gespeicherte Aufstellung laden“, „Schnellstart“ (letzte Aufstellung), „Beenden“.
2. **Karte wählen:** Liste der spielbaren Karten mit Vorschaubild (Minikarte), Größe, Gelände (Ortschaft, Fluss, Schnee …) und vordefinierten Aufstellungsräumen. Später auch „Karte generieren“ (Kapitel W: Größe, Gelände, Startwert).
3. **Seiten:** zwei Seiten (Blau = Spieler, Rot = KI) mit Fraktion, Farbe, Name; Option „Spieler gegen Spieler am selben Rechner“ nicht vorgesehen.
4. **Kräfte zusammenstellen** je Seite:
   - Katalog als Baum nach Gattung und Ebene (Panzer, Panzergrenadiere, Jäger, Aufklärung, Artillerie, Pioniere, Flugabwehr, Logistik/Sanität, Führung; Zug … Brigade), Suche nach Kurzbezeichnung („PzBtl“, „PzGrenKp“).
   - Auswahl mit Anzahl; Vorschau: Gliederungsbaum mit taktischen Zeichen, Soll-Stärke (Soldaten, Fahrzeuge je Typ), Punktwert (§5).
   - **Anpassen** (optional): Unterverband entfernen/hinzufügen, Fahrzeug tauschen (nur innerhalb der Rolle), Erfahrungsstufe, Munitions-/Kraftstoffstand.
5. **Aufstellen:** Draufsicht der Karte (Minikarte vergrößert) mit den Aufstellungsräumen je Seite (Rechtecke bzw. Polygone der Karte); Verbände per Ziehen in einen Raum setzen, Ausrichtung (Blickrichtung), aufgesessen ja/nein. „Automatisch aufstellen“ verteilt die Verbände im Raum (Gefechtsstand hinten, Kampfteile vorn, Artillerie/Logistik ganz hinten).
6. **Gegner und KI:** Auftrag der KI-Seite: Verteidigen (in ihrem Raum, mit Stellungsbau), Angreifen (Ziel = Raum des Spielers bzw. Ziel-Steuerungsmittel), Verzögern, Gegenangriff aus der Reserve; Aggressivität; Führungs-KI an/aus (Kapitel D).
7. **Optionen:** Befehlsverzug, Verwundung, Schützenminen, Wind, Tageszeit (vorbereitet), Siegbedingung (keine / Ziel halten bis Zeit / Gegner zerschlagen), Zeitlimit, Spieltempo.
8. **Start:** Ladebildschirm, Karte öffnen, Szenario aufbauen (§6), Spiel beginnt pausiert mit Hinweis „Leertaste: Start“.
9. **Im Spiel:** Pausemenü (Fortsetzen, Neu starten mit derselben Aufstellung, Aufstellung speichern, Zurück zum Menü, Beenden); Ergebnisbildschirm bei Siegbedingung (Verluste, Zeit, erreichte Ziele).

## 4. Datenmodell

- **`UMilForceCatalog`** (Data Asset): Einträge {Template, Kurzbezeichnung, Gattung, Ebene, Beschreibung, Punktwert, Nation (vorbereitet)}; aus den Gliederungen von Kapitel I erzeugt.
- **`UMilMapInfo`** (Data Asset je Karte): Level, Anzeigename, Vorschaubild (Textur oder zur Laufzeit aus der Minikarte), Größe, Aufstellungsräume (je Seite Liste von Rechtecken mit Name und Ausrichtung), Ziele (Steuerungsmittel „Ziel“ aus Kapitel D), empfohlene Kräfte (Punkte).
- **`FMilScenarioSetup`** (USTRUCT, speicherbar als JSON bzw. `SaveGame`): Karte, Seiten {Fraktion, Spieler/KI, KI-Auftrag, Aggressivität}, Kräfte {Katalogeintrag, Anzahl, Anpassungen, Aufstellungsraum, Ort/Ausrichtung (optional), aufgesessen}, Optionen (wie `AMilScenarioSettingsActor`), Siegbedingung, Startwert.
- **Übergabe Menü → Spiel:** `UMilGameInstance` hält das `FMilScenarioSetup`; `AMilGameMode` baut beim Laden der Karte daraus das Szenario (statt fester `AMilScenarioSpawner`; diese bleiben für Test- und Übungskarten).

## 5. Punktwerte (Kräfteverhältnis)

- Punktwert je Soldat (nach Rolle/Erfahrung) und je Fahrzeug (Schutzklasse, Bewaffnung), automatisch aus den Daten berechnet; Summe je Verband.
- Anzeige des Kräfteverhältnisses beider Seiten; optional Obergrenze je Seite („Gefecht mit 2 000 Punkten“).

## 6. Szenarioaufbau im Spiel (`UMilScenarioBuilder`)

- Für jeden Kräfteeintrag: Template erzeugen (`SpawnFromTemplate`), in den Aufstellungsraum setzen (Formation des Verbandes, Navmesh-Prüfung, keine Überlappung), aufsitzen lassen, Erfahrung/Munition setzen.
- KI-Seite: Auftrag an die obersten Verbände (über den normalen Befehlsweg bzw. Führungs-KI), Ziel aus Karte bzw. Raum des Gegners.
- Szenario-Einstellungen in den `AMilScenarioSettingsActor` übernehmen (bzw. ihn erzeugen).
- Siegbedingungen: kleines `UMilVictorySubsystem` (Ziel gehalten, Verluste, Zeit) mit Meldung am Ende.
- Der Aufbau ist reine Daten → Simulation und damit testbar ohne Oberfläche (Test: Setup → Verbände an der richtigen Stelle, KI-Auftrag erteilt).

## 7. Oberfläche (Technik)

- **Vorschlag: UMG mit CommonUI** (Plugin in der Engine vorhanden, prüfen) für Menüs – Navigation mit Maus und später Gamepad, Stapel von Bildschirmen. Spiellogik bleibt in C++ (Widgets rufen nur `UMilScenarioSetupSubsystem`/Builder auf).
- Alternative: Slate wie die bisherige Oberfläche (keine Assets nötig, aber aufwendiger zu gestalten).
- Widgets als Platzhalter-Optik (Schrift, Rahmen, Farben), Bilder später (Phase 8).
- Eigene Menükarte `L_MainMenu` (leer, Kamera mit Hintergrund) als Startkarte; Spiel-Karten wie bisher.

## 8. Meilensteine (Vorschlag)

Voraussetzung: Kapitel I (Gliederungen und Katalog).

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| F1-M1 Szenariobeschreibung und Aufbau | `FMilScenarioSetup`, `UMilMapInfo` mit Aufstellungsräumen für die vorhandenen Karten, `UMilScenarioBuilder` (Verbände setzen, KI-Auftrag, Optionen), Speichern/Laden als JSON | Test: Setup → Verbände im Raum, KI greift an |
| F1-M2 Menügerüst | Menükarte, Startbildschirm, Kartenwahl, Übergabe an die Spielkarte, Pausemenü | Sichttest: Karte wählen → Gefecht startet |
| F1-M3 Kräfteauswahl | Katalogbaum, Suche, Anzahl, Vorschau (Gliederung, Stärke, Punkte), Gegnerseite | Sichttest |
| F1-M4 Aufstellen | Draufsicht mit Räumen, Ziehen/Ausrichten, automatisches Aufstellen | Test + Sichttest |
| F1-M5 Optionen und Ende | Optionen, Siegbedingungen, Ergebnisbildschirm, Schnellstart | Tag `menu` |

## 9. Entscheidungen (Vorschläge gelten, soweit §10 nichts anderes sagt)

1. **Technik:** ~~UMG/CommonUI~~ → **Slate** (geändert 2026-10-19): wie die vorhandene Oberfläche, keine Widget-Assets nötig, vollständig in C++ und damit prüfbar; Bildschirme als Stapel von Slate-Widgets.
2. **Karten:** nur eigens vorbereitete „Gefechtskarten“ mit Aufstellungsräumen (Vorschlag: zunächst `L_Land_Test`, `L_Command_Test`, `L_Settlement_Test`, `L_Phase2_Sandbox`), später generierte Karten – ja?
3. **Mehr als zwei Seiten** (z. B. zwei KI-Seiten gegeneinander, Spieler als Beobachter) – jetzt oder später? Vorschlag: zwei Seiten, Beobachtermodus (beide KI) als Option.
4. **Anpassen der Verbände:** entschieden durch §10 – fertige Gliederungen aus der Liste **oder selbst gebaute** (Baukasten).
5. **Punktwerte und Obergrenze** – gewünscht?
6. **Siegbedingungen** – gewünscht, oder reines Sandbox-Gefecht?

## 10. Erweiterungen des Benutzers (2026-10-19)

> „Man soll dort praktisch einen Map-Editor haben (zukünftig), aus bestehenden Maps auswählen können. Dann soll man aus einer bestehenden Liste Einheitenstrukturen auswählen (oder selber bauen können). Wenn man im Menü startet, sollen die Einheiten gespawnt werden, eine initiale Phase für das Platzieren soll es geben (später), zunächst einfach zusammenhängend, bzw. später Standardformationen.“

| Punkt | Umsetzung |
|---|---|
| **Karteneditor** (zukünftig) | Eintrag „Karteneditor“ im Startbildschirm, zunächst ausgegraut mit Hinweis; Umsetzung mit Kapitel W (`docs/CONCEPT_WORLD.md`, Weltbau und -generierung). Das Datenmodell (`UMilMapInfo`, Aufstellungsräume) ist so angelegt, dass der Editor es später schreibt. |
| **Bestehende Karten wählen** | Kartenwahl aus allen `UMilMapInfo`-Assets (F1-M2). |
| **Einheitenstrukturen aus Liste** | Kräftekatalog `UMilForceCatalog` (Kapitel I, 37 Einträge) als Liste/Baum je Seite (F1-M3). |
| **Eigene Strukturen bauen** | **Baukasten** (neu, F1-M4): neuer Verband = Name, Kurzname, Gattung, Ebene + Unterverbände aus dem Katalog (z. B. Kampfgruppe aus 2 PzGrenKp, 1 PzKp, StVersKp) mit Rollen; Prüfung gegen die Ebenenregeln; gespeichert als JSON unter `Saved/MilSim/CustomForces/` und zur Laufzeit als transientes `UMilOrgTemplate` erzeugt (keine Assets). Feinere Anpassungen (Fahrzeug tauschen, einzelne Trupps) später. |
| **Spawnen beim Start** | `UMilScenarioBuilder` erzeugt alle Kräfte beim Laden der Karte (F1-M1). |
| **Platzieren** | **Zunächst automatisch zusammenhängend:** die Verbände einer Seite werden nebeneinander im Aufstellungsraum gesetzt (Reihen quer zur Ausrichtung, Abstand nach Verbandsgröße, Navmesh-Prüfung, aufgesessen wenn Fahrzeuge vorhanden); aufgestellt wird am **hinteren Rand** des Raums, damit die Seiten beim Start möglichst weit auseinander stehen (nach vorn füllt sich der Raum erst bei vielen Verbänden). **Später:** Standardformationen je Ebene (Kompanie in Keil/Linie, Bataillon mit Reserve hinten, Gefechtsstand/Versorgung hinten) und eine **Platzierungsphase** vor dem Start (Spiel pausiert, Verbände im eigenen Raum verschieben/ausrichten, „Start“ beendet die Phase). |

**Angepasste Meilensteine** (ersetzen §8):

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| F1-M1 Szenariobeschreibung und Aufbau | `FMilScenarioSetup` (JSON), `UMilMapInfo` mit Aufstellungsräumen für die vorhandenen Karten, `UMilScenarioBuilder`: Kräfte spawnen, **zusammenhängend im Raum aufstellen**, aufsitzen, KI-Auftrag, Optionen | Test: Setup → Verbände zusammenhängend im Raum, KI greift an |
| F1-M2 Menügerüst | Menükarte `L_MainMenu`, Startbildschirm (Neues Gefecht, Laden, Schnellstart, Karteneditor ausgegraut, Beenden), Kartenwahl, Übergabe über `UMilGameInstance`, Pausemenü | Sichttest: Karte wählen → Gefecht startet |
| F1-M3 Kräfteauswahl | Katalogliste/-baum nach Gattung und Ebene, Suche, Anzahl, Vorschau (Gliederung, Stärke, Punkte), beide Seiten, KI-Auftrag | Sichttest |
| F1-M4 Baukasten | eigene Verbände aus Katalogeinträgen zusammensetzen, Ebenenprüfung, Speichern/Laden, Auswahl wie Katalogeinträge | Test (JSON → Template → Spawn) + Sichttest |
| F1-M5 Optionen und Ende | Optionen, Siegbedingungen, Ergebnisbildschirm, Schnellstart, Doku | Tag `menu` |
| F1-M6 Formationen und Platzierungsphase | **umgesetzt** – Standardformation je Ebene (Zug und darunter Keil, Kompanie und darüber Unterverbände nebeneinander, je Verband überschreibbar), Reihenfolge nach Gattung (Kampftruppen vorn, Pioniere, Steilfeuer/Flugabwehr, Führung, Versorgung – jede Gattung in eigener Reihe), Platzierungsphase vor dem Start (Simulation hält an, eigene Verbände mit der rechten Maustaste im eigenen Raum versetzen, Umschalt richtet nur aus) | Test `MilSim.Game.Integration.PlacementPhase` + Sichttest |
| später | Karteneditor (mit Kapitel W) | – |

## 11. Ergebnis (Abschluss F1-M5, 2026-10-20)

| Meilenstein | Umgesetzt |
|---|---|
| F1-M1 Szenariobeschreibung und Aufbau | `FMilScenarioSetup` (Karte, zwei Seiten mit Kräften/KI-Auftrag, Optionen, Siegbedingung) als JSON unter `Saved/MilSim/Setups`; `UMilMapInfo` (Karte, Größe, Aufstellungsräume je Seite mit Front); `UMilScenarioSubsystem::BuildScenario`: Kräfte **zusammenhängend am hinteren Rand** des Raums (Reihen quer zur Front, Platzbedarf nach Stärke, Abstand zum Gegner), Navmesh-Projektion, Formation, aufsitzen, KI-Aufträge (Angriff auf den Raum des Gegners bzw. Verteidigen), Szenario-Optionen in `AMilScenarioSettingsActor`; `UMilGameInstance` (Start, Neustart, Rückkehr, Spawner der Karte aus) |
| F1-M2 Menügerüst | Menükarte `L_MainMenu` (`AMilMenuGameMode`, `AMilMenuPlayerController`), Slate-Menü `SMilMainMenu`: Start (Neues Gefecht, Laden, Schnellstart, Karteneditor ausgegraut, Beenden), Kartenwahl aus `UMilSimSettings::MenuMaps` (6 Karten: Ortschaft 2, Ortschaft, Land, Kommando, Sandbox, Testgelände; Aufstellungsräume an den Kartenrändern – Startabstand 1,9 km auf den 2-km-Karten, rund 900 m auf den Ortschaftskarten, 280 m bzw. 190 m auf den kleinen); Pausemenü im Spiel (**F10**: Fortsetzen, Neu starten, Aufstellung speichern, Zurück zum Menü, Beenden); Startkarte des Spiels `L_MainMenu` |
| F1-M3 Kräfteauswahl | beide Seiten: Kräftekatalog je Fraktion mit Suche, Vorschau (Soldaten, Fahrzeuge je Rolle, Punkte), Hinzufügen (auch Doppelklick), Anzahl, auf-/abgesessen, Entfernen, Punktsumme je Seite, KI-Auftrag je Seite |
| F1-M4 Baukasten | eigene Verbände (Name, Kurzname, Ebene Kompanie/Bataillon/Brigade, Gattung, Seite) aus Katalogeinträgen mit Anzahl; Prüfung gegen die Ebenenregeln; JSON unter `Saved/MilSim/CustomForces`; zur Laufzeit transientes `UMilOrgTemplate`; in der Kräfteliste als „[Eigen]“ |
| F1-M5 Optionen und Ende | Befehlsverzug, Verwundung, Schützenminen, Wind; Siegbedingung keine/Gegner zerschlagen (unter 20 %)/Zeitlimit; Ergebnisbildschirm (Sieg/Niederlage/Unentschieden, Zeit, Stärken); Speichern/Laden; Schnellstart (letzte gestartete Aufstellung „Letzte“) |

Tests: Core `MilSim.Core.Menu.ScenarioSetup` (JSON, Stärke/Punkte, zusammenhängendes Aufstellen, Baukasten-Prüfung); PIE `MilSim.Game.Integration.{ScenarioBuilder, MenuFlow, CustomForceScenario}` (Aufbau im Raum, aufgesessen, KI-Auftrag, Optionen, Sieg; Menükarte → Start → Karte mit Aufstellung ohne Karten-Spawner; eigener Verband, Zeitlimit).

**Sichttest (Benutzer):** `L_MainMenu` öffnen und Play (oder Standalone): Neues Gefecht → Karte „Ortschaft 2“ → Blau z. B. PzGrenKp + PzKp, Rot RedMotSchtzKp (Angreifen) → Optionen → Gefecht starten; im Spiel F10 (Pausemenü), „Zurück zum Menü“; Baukasten: Kampfgruppe speichern und in der Liste als [Eigen] wählen.

**Bekannte Einschränkungen:** Platzhalter-Optik (Slate ohne Bilder, keine Minikarten-Vorschau der Karte); in der Platzierungsphase lassen sich nur ganze Verbände der Aufstellung versetzen (keine einzelnen Unterverbände, kein Ziehen mit der Maus, keine Draufsicht); Karteneditor folgt mit Kapitel W; Aufstellungsräume als feste Rechtecke je Karte (eigene Räume später im Editor); Punkte grob (Soldat 1, Fahrzeug 5 + Gewicht); Anpassen einzelner Fahrzeuge/Trupps im Baukasten noch nicht; Zeitlimit zählt ab Kartenstart; Ergebnis ohne Statistik je Verband; Spieler immer Blau (kein Seitenwechsel, kein Beobachtermodus).
