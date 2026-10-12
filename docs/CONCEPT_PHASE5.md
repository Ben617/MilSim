# CONCEPT_PHASE5.md – Konzept Phase 5: Fahrzeuge

Stand: 2026-10-12. **Abgeschlossen** (Tag `phase-5`; Entscheidungen §8, Annahmen 6 und 8 bestätigt). Umgesetzt: P5-M0 … P5-M9. Offen: Mech-Budget im Mittel verfehlt (§6). Grundlage: Ideen des Benutzers (2026-10-11), `docs/VISION.md` Abschnitt 4 und 10, Ergebnisse Phase 4 (`docs/CONCEPT_PHASE4.md`, `docs/PERFORMANCE.md`).

## 1. Ziel

Ein gemeinsames, datengetriebenes **Fahrzeugsystem**, in dem Fahrzeuge **von Soldaten ihrer Gruppe besetzt und bedient** und **innerhalb dieser Gruppe** geführt werden. Dazu eine begrenzte **Sicht- und Wirkweite** für Soldaten und Fahrzeuge.

Vorgaben des Benutzers:

- **Sitzplätze** für Fahrer und Mitfahrer. Soldaten fahren und bedienen das Fahrzeug (Rolle je Sitz), können **ein- und aussteigen** und es **bedienen**.
- **Personengebunden:** Fahrzeuge gehören zu einer Gruppe und handeln nicht selbstständig. Besetzen dürfen sie **nur Soldaten der eigenen Gruppe**. Sie lassen sich **über die Befehlskette** und **direkt** steuern (Auswahl und Befehle wie bei Soldaten, keine Fahrsteuerung).
- **Eigenschaften:**
  - Kraftstoff
  - Munition in mehreren Sorten
  - Lebenspunkte je Bereich
  - Panzerung
  - bediente Waffensysteme
  - Platzhalter für Vorräte und Ausrüstung
  - Höchstgeschwindigkeit
  - Lautstärke
  - Anpassung an den Untergrund
- **Sicht- und Wirkweite** für Soldaten und Fahrzeuge, nicht unendlich.
- **Erstes Fahrzeug: Jeep/Humvee** (Platzhalter).

**Abnahme:**
- gemeinsames Fahrzeugsystem
- Ein- und Aussteigen
- Sitzplätze und Besatzungsrollen
- Jeep/Humvee sowie je ein Wasser- und Luftfahrzeug spielbar
- Fahrzeugkampf mit Schadensbereichen (vereinfacht)
- Sicht- und Wirkweite
- jeweils Core-Tests und PIE-Ende-zu-Ende-Nachweis
- Budgets gehalten (§6)

**Nicht in Phase 5** (Benutzerentscheidung):
- Artillerie/Steilfeuer
- detailliertes Schadensmodell
- Panzerabwehrwaffe
- **Fahrzeugformationen** (Kolonne, 360°-Sicherung, Gefechtsgliederung): kommen zusammen mit der Überarbeitung der Infanterieformationen in ein eigenes, späteres **Formationskapitel** (`ROADMAP.md`).

## 2. Ausgangslage (was schon trägt)

| Vorhanden | Nutzen für Phase 5 |
|---|---|
| `FMilUnitStore` (SoA, stabile IDs, Fragmente), Simulations-/Darstellungs-LOD | Vorbild für den **eigenen Fahrzeugspeicher** (gleiches Muster, eigene ID) |
| Organisationsmodell, Aufträge, Befehlsketten, Doktrinen | Gruppe führt ihre Fahrzeuge; Aufsitzen/Absitzen als Auftragstypen |
| Anker/Versatz-Formationen | Fahrzeug folgt vorerst als einfaches Element der Gruppe (eigene Formen später) |
| Analytische Treffer, Waffenzyklus, Geschosse | Erweiterung um Fahrzeugkörper, Waffenstationen, Munitionssorten |
| Moral, Deckung, Gefahrenkarte, Feuerdisziplin | Insassen geschützt bzw. ausgenommen; Fahrzeuge erzeugen Bedrohung |
| Zielsuche heute: Reichweite = Waffenreichweite × Sichtbarkeit | wird durch eine eigene **Wahrnehmung** ersetzt; Waffenreichweite bleibt die Wirkweite |

## 3. Architektur

### 3.1 Eigener Fahrzeugspeicher (Entscheidung 1)

- **`FMilVehicleStore`** (Core, SoA wie `FMilUnitStore`) mit eigener stabiler ID **`FMilVehicleId`**, im **`UMilVehicleSubsystem`** (Game).
- **Fragmente:**
  - Transform/Bewegung
  - `FMilVehicleState`: Kraftstoff, Motor, Geschwindigkeit, Gierrate
  - `FMilVehicleSeats`: Sitz → Soldat
  - `FMilVehicleZones`: Lebenspunkte je Bereich
  - `FMilWeaponStations`: Ausrichtung, Bestand je Munitionssorte, Zyklus
  - `FMilVehicleCargo`: Platzhalter
  - Gruppe (`FMilOrgId`)
- **Anbindung an die bestehenden Systeme:**
  - **Organisation:** `FMilOrgNode` erhält eine Liste `Vehicles` und sie werden in Templates mit angelegt. Fahrzeuge zählen nicht als Soldaten (Stärke, Moral, Nachfolge).
  - **Befehle:** `FMilCommandRequest` erhält `Vehicles`; Prüfung (gehört zur Fraktion, besetzt) und Ausführung im Schritt wie bisher.
  - **Auswahl:** Die Auswahlkomponente führt Soldaten und Fahrzeuge getrennt; Klick und Rahmen treffen beide. Doppelklick wählt gleiche Fahrzeugtypen, Kontrollgruppen speichern beide.
  - **Kampf:** Fahrzeuge sind Ziele über ein eigenes kleines Raster bzw. eine Liste (wenige Objekte) und werden in der Zielsuche zusammen mit Soldaten bewertet.
  - **Darstellung:** eigene Platzhalter-Actors (Quader mit Waffe) über das Darstellungs-LOD.
  - **Reproduzierbarkeit:** feste Reihenfolge nach ID, Zufall je Fahrzeug wie bei Soldaten.
- **Definitionen:**
  - `UMilVehicleDefinition`:
    - Kategorie Land/Wasser/Luft
    - Abmessungen
    - Bewegungsmodell (Höchstgeschwindigkeit vorwärts/rückwärts, Beschleunigung, Wenderadius, Steigfähigkeit)
    - Untergrundfaktoren
    - Kraftstoff (Tank, Verbrauch je km und im Leerlauf)
    - Lautstärke (Hörradius fahrend/stehend/feuernd)
    - Sitze (Rolle, Schutz, Aussteigepunkt, exponiert)
    - Schadensbereiche
    - Panzerung
    - Waffenstationen
    - Laderaum-Platzhalter
    - Sensoren (Sichtweite mit/ohne Optik)
  - `UMilAmmoDefinition`: Schaden, Durchschlag, Geschossgeschwindigkeit, Leuchtspur. Waffen erlauben eine Liste von Sorten, Stationen führen Bestände je Sorte.

### 3.2 Besatzung und Bedienung

- **Rollen** (Tags): Fahrer/Pilot, Kommandant, Waffenbediener, Mitfahrer.
- **Bedingungen:**
  - Das Fahrzeug fährt nur mit handlungsfähigem Fahrer.
  - Eine Station feuert nur mit Bediener auf ihrem Sitz.
  - Der Kommandant verbessert die Sicht.
  - Fällt ein Besatzungsmitglied aus, rückt ein Mitfahrer nach.
- **Nur Soldaten der eigenen Gruppe** (Entscheidung 3). Fremde Soldaten werden bei der Prüfung abgelehnt, mit Grund in der HUD-Vorschau.
- **Insassen:**
  - Der Soldat bleibt im Einheitenspeicher und trägt `FMilMountState` (Fahrzeug, Sitz).
  - Seine Position folgt dem Fahrzeug. Er ist über die zentrale Maske „eingestiegen“ ausgenommen von Bewegung, Formation, Abstandshaltung und Deckung.
  - Als Ziel zählt er nur auf exponierten Sitzen (z. B. MG-Schütze im Dachring).
  - Bei Treffern im Besatzungsraum wird er verwundet; ein zerstörtes Fahrzeug verlässt er (bzw. fällt aus).
- **Befehle und Aufträge:**
  - Einsteigen (Rechtsklick auf das eigene Gruppenfahrzeug)
  - Aussteigen (Taste)
  - Sitz wechseln
  - **Aufsitzen/Absitzen** als Gruppenauftrag mit automatischer Sitzverteilung, Fahrer zuerst; direkt und über die Befehlskette
  - Ein- und Aussteigen dauert je Sitz eine Zeit aus der Definition und ist nur in der Nähe möglich.
- **Gruppe mit Fahrzeug:**
  - Aufgesessen bewegt ein Gruppenbefehl das Fahrzeug, die Insassen fahren mit.
  - Abgesessen folgt das Fahrzeug als einfaches Element (Abstand hinter der Gruppe), sofern ein Fahrer an Bord ist.
  - Direktsteuerung: Fahrzeug auswählen, Befehl geben; die Besatzung führt ihn aus.

### 3.3 Bewegung und Untergrund

- **Bodenfahrzeuge:**
  - kinematisch: Beschleunigung, Wenderadius, kein seitliches Gleiten, rückwärts langsam
  - Pfad über einen **eigenen Navmesh-Agenten** (breiter, Steigung begrenzt; Unterstützung mehrerer Agenten in UE 5.7 vor Umsetzung prüfen)
  - Kurvenverfolgung, Rückfahren bei Blockade
- **Untergrund** (Annahme: Empfehlung):
  - Oberflächentyp aus dem Physical Material, abgetastet in einem groben Raster (z. B. 10 m) und beim Start zwischengespeichert
  - Faktoren je Fahrzeugkategorie und für Soldaten: Straße, Gelände, Wald, Schlamm, Wasser (Geschwindigkeit, Verbrauch, Lautstärke)
  - Die Testkarte erhält entsprechende Flächen.
- **Kraftstoff:** Verbrauch nach Strecke, Untergrund und Leerlauf; leer bedeutet bewegungsunfähig, Waffen bleiben bedienbar. Nachtanken folgt in Phase 6.
- **Wasser:** Boot auf eigener Wasser-Navigation; Ein- und Aussteigen an Anlegepunkten am Ufer.
- **Luft:** Hubschrauber ohne Navmesh, Reiseflughöhe über Hindernissen; Landen nur auf freien, ebenen Flächen; Absetzen und Aufnehmen der Gruppe.

### 3.4 Wahrnehmung: Sicht- und Wirkweite

- **Sicht:**
  - Grundwerte: Soldat 400 m, Fahrzeug mit Optik 1 000 m, je Definition anpassbar
  - Faktoren: Ziel-Signatur (Größe, Haltung, Bewegung, feuert gerade) und eigene Lage
  - Sichtlinie über die vorhandenen Traces mit Budget
- **Hören:**
  - Fahrzeuge 300–800 m (stehend/fahrend), Schüsse 500 m, je Definition anpassbar
  - Ohne Sichtlinie entsteht ein **ungenauer Kontakt** (Ungefähr-Ort): speist Gefahrenkarte und KI, erlaubt aber kein direktes Feuer.
- **Kontakte:**
  - Je Fraktion eine Kontaktliste: gesehen bzw. gehört, mit Alterung.
  - Die Gruppe teilt Kontakte sofort, die Fraktion mit Verzögerung; das ist die Grundlage für Funk in Phase 7.
  - Feuer nur auf **gesehene** Kontakte innerhalb der **Wirkweite** der Waffe (Effektiv- und Maximalreichweite).
- **Debug:** Sicht- und Hörkreise der Auswahl, Kontakte im Panel.

### 3.5 Fahrzeugkampf (vereinfacht, erweiterbar – Entscheidung 4)

- **Waffenstationen** mit Drehgeschwindigkeit und Richtbereich. Jeep/Humvee: ein MG im Dachring, exponierter Bediener.
- **Treffer:** Fahrzeugkörper als ausgerichteter Quader.
- **Vorerst vereinfacht:**
  - ein Panzerungswert für das ganze Fahrzeug (Jeep: 0 bzw. gering)
  - Durchschlag ≥ Panzerung bedeutet volle Wirkung, sonst keine
  - der Bereich wird zufällig nach Gewichten der Definition gewählt
- **Erweiterbar angelegt:** Datenstruktur bereits mit Panzerung je Seite und Trefferlage, aber noch nicht ausgewertet. Ein späteres detailliertes Modell braucht dann keinen Umbau der Daten.
- **Schadensbereiche:**
  - Antrieb: langsamer, bei 0 bewegungsunfähig
  - Bewaffnung: Station aus
  - Rumpf: bei 0 zerstört, Insassen müssen aussteigen bzw. werden verwundet
  - Besatzungsraum: Insassen werden verwundet
  - Kraftstoff: Verlust
- **Infanterie gegen Jeep:** Gewehre wirken, da ungepanzert. Eine Panzerabwehrwaffe folgt erst mit gepanzerten Fahrzeugen.

### 3.6 KI

- Gruppen-KI sitzt für weite Strecken auf und bei Kontakt ab (Doktrin).
- Das Fahrzeug-MG unterstützt mit Feuer.
- Bei Ausfall von Antrieb oder Bewaffnung verlässt die Gruppe das Fahrzeug.
- Entscheidungen weiter im Core-Automaten über Aufträge.

### 3.7 Simulationsschritt (Ziel)

Befehle → Formationszuordnung → LOD/Aggregation → Pfadbewegung + **Fahrzeugbewegung** → Folgen → **Insassen mitführen** → Abstandshaltung → **Wahrnehmung** (gestaffelt) → Kampf (inkl. Stationen und Fahrzeugtreffer) → Moral → Deckung → KI → Raster.

## 4. Meilensteine

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| P5-M0 Reserve | Befehlsspitze und Fight-Budget entlasten (Befehlsketten über Schritte verteilen, Pfadsuche gebündelt) | Lasttests: Fight p99 < 7 ms, Spitze < 20 ms |
| P5-M1 Wahrnehmung | Sicht, Signatur, Hören, Kontaktliste je Fraktion, Feuer nur auf gesehene Kontakte in Wirkweite, Debug | Core-Tests; PIE: Gegner hinter Sichtschutz nicht gesehen, aber gehört; jenseits der Sichtweite kein Feuer |
| P5-M2 Fahrzeugspeicher und Daten | `FMilVehicleStore`/`FMilVehicleId`, `UMilVehicleSubsystem`, Definitionen (Fahrzeug, Munition), **Jeep/Humvee**-Asset, Gruppen-Template mit Fahrzeug, Platzhalterdarstellung, Auswahl, Panel | Core-Tests (Speicher, IDs, Definitionen); PIE: Gruppe mit Jeep erscheint, Jeep wählbar |
| P5-M3 Besatzung | Ein-/Aussteigen, Sitzwechsel, Rollen, nur eigene Gruppe, Nachrücken, Aufsitzen/Absitzen (direkt und über Kette) | Core-Tests (Sitzverteilung, Prüfung); PIE: Gruppe sitzt auf, fährt, sitzt ab; fremder Soldat abgelehnt |
| P5-M4 Bodenbewegung | kinematisches Modell, Fahrzeug-Navmesh-Agent, Untergrundraster, Kraftstoff, Lautstärke, Fahrzeug als Element der Gruppe | Core-Tests (Kinematik, Verbrauch); PIE: Straße schneller als Schlamm, Tank leer → Stillstand |
| P5-M5 Fahrzeugkampf | Waffenstation mit Bediener, Munitionssorten, vereinfachte Panzerung, Schadensbereiche, Insassenwirkung | Core-Tests; PIE: Jeep-MG feuert nur mit Bediener, Antrieb zerstört → bewegungsunfähig, Insassen verwundet |
| P5-M6 Wasser | Boot, Wasser-Navigation, Anlegen, Ein-/Aussteigen am Ufer | PIE: Gruppe setzt über |
| P5-M7 Luft | Hubschrauber, Flughöhe, Landeprüfung, Absetzen/Aufnehmen | PIE: Gruppe wird abgesetzt |
| P5-M8 KI | Aufsitzen/Absitzen nach Lage, Feuerunterstützung, Ausfallreaktion | PIE: KI-Gruppe fährt an, sitzt bei Kontakt ab |
| P5-M9 Abschluss | Lastfall „Mech“ in `MilSimPerf`, Budgets, Doku | Tag `phase-5` |

**Begründung der Reihenfolge:**
- Reserve zuerst, weil die Budgets knapp sind.
- Wahrnehmung vor Fahrzeugen, weil sie sofort auch für Infanterie wirkt und Kampf und KI sie brauchen.
- Daten und Besatzung vor der Bewegung, weil nur ein Fahrer fahren darf.
- Land vor Wasser und Luft.

## 5. Teststrategie

- Je Meilenstein Core-Unit-Tests, Anbindung, mindestens ein PIE-Test.
- Reproduzierbarkeitstest erweitert um Fahrzeuge, Insassen und Wahrnehmung (bitgleich).
- Testkarte/Sandbox-Erweiterung: Straße, Schlamm, Wald, Sichtschutz, Gewässer mit Ufer, Landeplatz.
- Lastfall **Mech**: Kompanien mit je einem Jeep pro Gruppe; aufgesessen anfahren, absitzen, Gefecht.

## 6. Performance

- Wahrnehmung gestaffelt nach Simulations-LOD, Hören ohne Traces, Kontakte je Fraktion.
- Insassen kosten fast nichts; Fahrzeuge sind wenige im Verhältnis zu den Soldaten.
- **Budget Phase 5 (freigegeben):**
  - Lastfall Mech mit 5 000 Soldaten + 500 Fahrzeugen: ≤ 6 ms Mittel / ≤ 12 ms p99
  - Fight und Assault behalten ihre Budgets
  - Befehlsspitze ≤ 30 ms
- **Ergebnis P5-M9 (5 040 Soldaten, 540 Jeeps):** Mech 7,95 ms Mittel (✗, Ziel ≤ 6) / 11,37 ms p99 (✓); Fight 4,01 / 5,46 ms (Grenze, Streuung); Assault 2,99 / 3,96 ms (✓); Befehlsspitze ≤ 11,4 ms (✓). Rest im Mech-Mittel vor allem Schussmenge der 540 MGs → Entscheidung des Benutzers offen (akzeptieren, MG-Feuerrate senken oder Budget anpassen), Details `docs/PERFORMANCE.md`.

## 7. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Eigener Fahrzeugspeicher → viele Anbindungsstellen (Auswahl, Befehle, Kampf, Darstellung, Organisation) | Anbindung gebündelt in P5-M2; gemeinsame Schnittstellen (z. B. „Ziel-Referenz“ Soldat/Fahrzeug) statt Sonderfällen überall |
| Fahrzeug-Navigation (Wenderadius, Engstellen) | eigener Agent, Kurvenverfolgung, Rückfahren, Testkarte mit Engstellen |
| Wahrnehmung verteuert den Kampf | Budget je Schritt, Staffelung, Hören ohne Traces |
| Insassen-Sonderfälle | eine zentrale Maske „eingestiegen“ wie „aggregiert/in Deckung“ |
| Fahrzeug folgt der Gruppe ohne eigene Formationen unschön | bewusst einfach bis zum Formationskapitel |

## 8. Entscheidungen

1. **Speicher:** eigener Fahrzeugspeicher (`FMilVehicleStore`, `FMilVehicleId`). *(Benutzer)*
2. **Direkt steuerbar:** Auswahl und Befehle wie bei Soldaten. *(Benutzer)*
3. **Einsteigen:** nur Soldaten der eigenen Gruppe. *(Benutzer)*
4. **Schadensmodell:** vorerst vereinfacht, Daten für später erweiterbar. *(Benutzer)*
5. **Artillerie/Steilfeuer:** später. *(Benutzer)*
6. **Panzerabwehrwaffe:** verschoben, bis gepanzerte Fahrzeuge kommen; der Jeep ist für Gewehre verwundbar. *(Annahme, bitte bestätigen)*
7. **Erstes Fahrzeug:** Jeep/Humvee (Fahrer, Beifahrer/Kommandant, MG-Schütze im Dachring, 2 Mitfahrer; MG). Danach Boot und Hubschrauber für die Abnahme. *(Benutzer)*
8. **Untergrund:** Physical Material im groben Raster. *(Annahme = Empfehlung, bitte bestätigen)*
9. **Grundwerte:** Sicht 400 m / 1 000 m, Hören Fahrzeuge 300–800 m, Schüsse 500 m, je Definition anpassbar. *(Benutzer)*
10. **Budget:** Mech ≤ 6 / ≤ 12 ms. *(Benutzer)*
11. **Formationen:** später gesammelt in einem eigenen Formationskapitel (Infanterie überarbeiten + Kolonne, 360°-Sicherung, Gefechtsgliederung). *(Benutzer)*
