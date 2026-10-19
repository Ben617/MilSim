# CONCEPT_MENU.md – Kapitel F1: Gefechtsaufstellung (Menü zum Auswählen von Kräften, Gegnern und Karte)

Stand: 2026-10-19. **Detailkonzept, Entscheidungen §9 offen.** Auftrag des Benutzers (2026-10-19): „Konzipiere ein Menü, von dem man – nachdem die Konzepte für Strukturen entwickelt wurden – diese auswählen kann und diese dann mit ausgewählten Gegnern auf einer ausgewählten Karte erscheinen.“ Reihenfolge laut Benutzer: 1. dieses Konzept, 2. Vorlagen der Einheiten (`docs/CONCEPT_ORGANIZATIONS.md`, Kapitel I), danach Umsetzung des Menüs, 3. Strukturen (`docs/CONCEPT_STRUCTURES2.md`), 4. Weltbau und Weltgenerierung (`docs/CONCEPT_WORLD.md`).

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

## 9. Offene Entscheidungen

1. **Technik:** UMG/CommonUI (Vorschlag) oder Slate?
2. **Karten:** nur eigens vorbereitete „Gefechtskarten“ mit Aufstellungsräumen (Vorschlag: zunächst `L_Land_Test`, `L_Command_Test`, `L_Settlement_Test`, `L_Phase2_Sandbox`), später generierte Karten – ja?
3. **Mehr als zwei Seiten** (z. B. zwei KI-Seiten gegeneinander, Spieler als Beobachter) – jetzt oder später? Vorschlag: zwei Seiten, Beobachtermodus (beide KI) als Option.
4. **Anpassen der Verbände** (Unterverbände entfernen, Fahrzeuge tauschen) schon im ersten Wurf oder nur fertige Gliederungen? Vorschlag: zunächst nur Anzahl und Erfahrung.
5. **Punktwerte und Obergrenze** – gewünscht?
6. **Siegbedingungen** – gewünscht, oder reines Sandbox-Gefecht?
