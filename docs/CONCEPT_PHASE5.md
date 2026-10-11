# CONCEPT_PHASE5.md – Konzept Phase 5: Fahrzeuge

Stand: 2026-10-11. **Entwurf, wartet auf Freigabe** (offene Entscheidungen §8). Grundlage: Ideen des Benutzers (2026-10-11), `docs/VISION.md` Abschnitt 4 und 10, Ergebnisse Phase 4 (`docs/CONCEPT_PHASE4.md`, `docs/PERFORMANCE.md`).

## 1. Ziel

Ein gemeinsames, datengetriebenes **Fahrzeugsystem**, in dem Fahrzeuge **von Soldaten besetzt und bedient** werden und **innerhalb ihrer Gruppe** geführt werden. Dazu eine begrenzte **Sicht- und Wirkweite** für Soldaten und Fahrzeuge und **Fahrzeugformationen**.

Vorgaben des Benutzers:

- **Sitzplätze** für Fahrer und Mitfahrer. Soldaten fahren und bedienen das Fahrzeug, z. B. bedient ein Soldat das Geschütz. Soldaten können **ein- und aussteigen** und das Fahrzeug **bedienen** (Rolle je Sitz).
- **Personengebunden:** Fahrzeuge gehören zu einer Gruppe und handeln nicht selbstständig. Sie lassen sich **über die Befehlskette** und **direkt** steuern (Auswahl und Befehle wie bei Soldaten).
- **Eigenschaften:**
  - Kraftstoff
  - Munition in mehreren Sorten
  - Lebenspunkte je Bereich
  - Panzerung
  - bediente Waffensysteme
  - Platzhalter für Vorräte und Ausrüstung (nur vormerken, Logistik folgt in Phase 6)
  - Höchstgeschwindigkeit
  - Lautstärke
  - Anpassung an den Untergrund
- **Sicht- und Wirkweite** für Soldaten und Fahrzeuge, nicht unendlich.
- **Formationen mit Fahrzeugen:** Kolonne, 360°-Sicherung (nur im Stehen), Gefechtsgliederung.
- VISION 10: je ein **Land-, Wasser- und Luftfahrzeug**, Fahrzeugkampf und Schäden.

**Abnahme:**
- gemeinsames Fahrzeugsystem
- Ein- und Aussteigen
- Sitzplätze und Besatzungsrollen
- je ein Land-, Wasser- und Luftfahrzeug spielbar
- Fahrzeugkampf mit Schadensbereichen
- Sicht- und Wirkweite
- Fahrzeugformationen
- jeweils Core-Tests und PIE-Ende-zu-Ende-Nachweis
- Budgets gehalten (§6)

## 2. Ausgangslage (was schon trägt)

| Vorhanden | Nutzen für Phase 5 |
|---|---|
| `FMilUnitStore` (SoA, stabile IDs, Fragmente), Simulations-LOD, Darstellungs-LOD | Fahrzeuge als weitere Einheitenart im selben Store: Auswahl, Befehle, Aufträge, Darstellung und LOD wirken sofort |
| Organisationsmodell mit Templates, Aufträge, Befehlsketten, Doktrinen | Fahrzeug als Mitglied der Gruppe; Aufsitzen/Absitzen als Auftragstypen und Doktrin-Schritte |
| Anker/Versatz-Formationen, Spreizung, robuste Plätze | neue Formen (Kolonne, Igel, Gefechtsgliederung) mit Elementen unterschiedlicher Größe |
| Analytische Treffer gegen Körper, Waffenzyklus, Geschosse ab Grenzentfernung | Erweiterung um Fahrzeugkörper (Quader mit Ausrichtung), Waffenstationen, Munitionssorten, Durchschlag |
| Moral, Deckung, Gefahrenkarte, Feuerdisziplin | Fahrzeuge erzeugen Bedrohung und bieten Deckung; Insassen sind geschützt |
| Zielsuche heute: Reichweite = Waffenreichweite × Sichtbarkeit (Haltung) | wird durch eine eigene **Wahrnehmung** (Sicht/Hören) ersetzt; Waffenreichweite bleibt getrennt |

## 3. Architektur

### 3.1 Fahrzeuge im Einheitenspeicher

- **Einheitenart:** Tag `MilSim.UnitKind.Soldier/Vehicle` im Store.
- **Fahrzeugfragmente** in einer dichten Nebentabelle (Fahrzeugindex je Einheit), damit Soldaten keinen Speicher dafür belegen:
  - `FMilVehicleState`: Kraftstoff, Motor an/aus, Geschwindigkeit, Gierrate
  - `FMilVehicleSeats`: Sitz → Soldat
  - `FMilVehicleZones`: Lebenspunkte je Bereich
  - `FMilWeaponStations`: Ausrichtung, Munitionsbestand je Sorte, Zyklus
  - `FMilVehicleCargo`: Platzhalter
- **Definition `UMilVehicleDefinition`** (Data Asset):
  - Kategorie Land/Wasser/Luft
  - Abmessungen
  - Bewegungsmodell (Höchstgeschwindigkeit vorwärts/rückwärts, Beschleunigung, Wenderadius, Steigfähigkeit)
  - Untergrundfaktoren
  - Kraftstoff (Tank, Verbrauch je km und im Leerlauf)
  - Lautstärke (Hörradius fahrend/stehend/feuernd)
  - Sitze (Rolle, Schutz, Aussteigepunkt, „exponiert“ ja/nein)
  - Schadensbereiche
  - Panzerung je Seite
  - Waffenstationen
  - Laderaum-Platzhalter
  - Sensoren (Sicht mit/ohne Optik)
- **Munitionssorten:** `UMilAmmoDefinition` mit Schaden, Durchschlag, Splitterradius, Geschossgeschwindigkeit und Leuchtspur. Waffen führen eine Liste erlaubter Sorten, Stationen einen Bestand je Sorte.
- **Insassen:**
  - Ein eingestiegener Soldat bleibt im Store. Er trägt `FMilMountState` (Fahrzeug, Sitz), seine Position folgt dem Fahrzeug.
  - Er ist ausgenommen von eigener Bewegung, Formation, Abstandshaltung und Deckung. Als Ziel zählt er nur auf exponierten Sitzen.
  - Wird das Fahrzeug getroffen, kann er verwundet werden (Besatzungsraum).

### 3.2 Besatzung und Bedienung

- **Rollen** (Tags): Fahrer/Pilot, Kommandant, Richtschütze/Waffenbediener, Mitfahrer.
- **Bedingungen:**
  - Das Fahrzeug fährt nur mit handlungsfähigem Fahrer.
  - Eine Waffenstation feuert nur mit Bediener auf dem zugehörigen Sitz.
  - Der Kommandant verbessert Sicht und Zielwahl.
  - Fällt ein Besatzungsmitglied aus, rückt ein Mitfahrer automatisch nach (Regel wie bei der Führernachfolge).
- **Befehle und Aufträge:**
  - Einsteigen (Rechtsklick auf eigenes Fahrzeug, oder Taste)
  - Aussteigen
  - Sitz wechseln
  - Aufsitzen/Absitzen als Gruppenauftrag: Sitzverteilung automatisch, Fahrer zuerst
  - Ein- und Aussteigen dauert je Sitz eine Zeit aus der Definition und ist nur in der Nähe des Fahrzeugs möglich.
- **Zugehörigkeit („personengebunden“):**
  - Das Fahrzeug steht als Gerät in der Einheitenliste seiner Gruppe. Es zählt nicht als Soldat für Stärke und Moral, aber für den Kampfwert.
  - Ohne Besatzung steht es still.
  - Ein Gruppenbefehl bewegt die Gruppe aufgesessen (Fahrzeug fährt) oder abgesessen (Fahrzeug folgt als Element, z. B. Feuerunterstützung).
  - Direktsteuerung: Fahrzeug auswählen und Befehle geben, gesteuert durch seine Besatzung.

### 3.3 Bewegung und Untergrund

- **Bodenfahrzeuge:**
  - kinematisch: Beschleunigung, Wenderadius, kein seitliches Gleiten, rückwärts langsam
  - Pfad über einen **eigenen Navmesh-Agenten** (breiter, Steigung begrenzt); mehrere Agenten in den Navigationseinstellungen
  - Folgerplätze von Fahrzeugen über Kurvenverfolgung, nicht über Seitwärtsschritte
- **Untergrund:**
  - Oberflächentyp aus dem Physical Material, abgetastet in einem groben Raster (z. B. 10 m) und beim Start zwischengespeichert, wie der Freiraum-Cache
  - Faktor je Fahrzeugkategorie und für Soldaten: Straße, Gelände, Wald, Sumpf/Schlamm, Wasser (Höchstgeschwindigkeit, Kraftstoffverbrauch, Lautstärke)
  - Platzhalterkarten erhalten Materialien für Straße, Wiese, Wald und Schlamm.
- **Kraftstoff:** Verbrauch nach Strecke, Untergrund und Leerlauf; leer bedeutet bewegungsunfähig, Waffen bleiben bedienbar. Nachtanken folgt erst in Phase 6.
- **Wasser:** Boot auf eigener Wasser-Navigation (Agent nur auf Wasserflächen); Ein- und Aussteigen am Ufer an Anlegepunkten.
- **Luft:** Hubschrauber ohne Navmesh, Flug in Reiseflughöhe auf gerader Linie mit Hindernishöhe; Landen nur auf freien, ebenen Flächen (Prüfung); Absetzen/Aufnehmen der Gruppe.

### 3.4 Wahrnehmung: Sicht- und Wirkweite

- **Sicht:**
  - Sichtweite je Einheit (Soldat ca. 400 m, mit Optik bzw. Fahrzeugkommandant mehr; Werte aus der Definition)
  - Faktoren: Ziel-Signatur (Größe, Haltung, Bewegung, feuert gerade), eigene Lage (geschlossenes Fahrzeug schlechter), später Tageszeit/Wetter (Phase 7)
  - Sichtlinie über die vorhandenen Traces mit Budget
- **Hören:** Lautstärke von Fahrzeugen (fahrend/feuernd) und Schüssen ergibt einen Hörradius. Ohne Sichtlinie entsteht ein **ungenauer Kontakt** (Richtung und Ungefähr-Ort), der Gefahrenkarte und KI speist, aber kein direktes Feuer erlaubt.
- **Kontakte:**
  - Je Fraktion eine Kontaktliste: gesehen (genau) bzw. gehört (ungenau), mit Alterung.
  - Zielwahl nur auf **gesehene** Kontakte innerhalb der **Wirkweite** der Waffe (Effektiv- und Maximalreichweite wie bisher).
  - Die Gruppe teilt Kontakte sofort, die Fraktion mit Verzögerung; das ist die Grundlage für Funk und Kommunikationsreichweite in Phase 7.
- **Debug:** Sicht- und Hörkreise der Auswahl, Kontaktliste im Panel.

### 3.5 Fahrzeugkampf und Schäden

- **Waffenstationen:** Turm oder Lafette mit Drehgeschwindigkeit und Richtbereich, z. B. Maschinenkanone mit zwei Sorten (panzerbrechend und Splitter) plus Maschinengewehr. Die Zielwahl berücksichtigt Sorte und Zielart (weiche Ziele/Fahrzeuge).
- **Treffer und Panzerung:**
  - Fahrzeugkörper als ausgerichteter Quader.
  - Die Trefferseite (vorn, seitlich, hinten, oben) bestimmt die Panzerung.
  - Durchschlag gegen Panzerung entscheidet über Wirkung (abstrahiert, reproduzierbarer Zufall).
  - Nicht durchschlagende Treffer verursachen nur Unterdrückung bei Insassen bzw. Kratzer.
- **Schadensbereiche:** Antrieb (Bewegung, langsamer/aus), Bewaffnung (Station aus), Rumpf (Gesamtzustand, zerstört), Besatzungsraum (Insassen verwundet), Kraftstoff (Brand/Verlust). Ausfälle wirken sofort auf die Fähigkeiten.
- **Infanterie gegen Fahrzeuge:**
  - Gewehre wirken nur gegen ungepanzerte Bereiche bzw. exponierte Schützen.
  - Für den Nachweis wird eine Panzerabwehrwaffe als zweite Soldatenwaffe vorgeschlagen (Platzhalter, §8).
- **Artillerie / indirektes Feuer:** siehe §8 (Umfang). Vorschlag: ein Steilfeuer-Geschütz (z. B. Mörser) als Waffenstation mit Feuerauftrag auf einen Ort, ballistischer Flugbahn, Splitterwirkung und Streuung. Sicht hat der Beobachter, nicht der Schütze.

### 3.6 Fahrzeugformationen

| Formation | Inhalt |
|---|---|
| **Kolonne** | Fahrzeuge hintereinander auf dem Pfad (Abstand nach Geschwindigkeit), Absitzende folgen bzw. bleiben aufgesessen; für Marsch auf Straßen |
| **360°-Sicherung** (Igel) | nur im Stand: Fahrzeuge im Kreis mit Front nach außen, abgesessene Soldaten in den Lücken, jeder Sektor abgedeckt; beim Anfahren automatisch Kolonne |
| **Gefechtsgliederung** | Fahrzeuge in Linie bzw. Keil mit Abstand, Waffen zum Feind; abgesessene Infanterie davor oder seitlich (Doktrin) |

- Formationselemente erhalten Größe und Ausrichtung des Fahrzeugs.
- Formationswechsel nutzt die vorhandene Platzzuordnung aus P4-M3.
- Kolonne und Igel werden als Formations-Assets angelegt, die Gefechtsgliederung als Doktrin plus Formation.

### 3.7 KI

- Gruppen-KI besetzt ihre Fahrzeuge für weite Strecken und sitzt bei Kontakt ab (Doktrin).
- Das Fahrzeug unterstützt mit Feuer aus der Gefechtsgliederung.
- Bei Ausfall von Antrieb oder Bewaffnung verlässt die Gruppe das Fahrzeug.
- Patrouille aufgesessen möglich.
- Entscheidungen weiter im Core-Automaten (`MilOrgAI`) über Aufträge.

### 3.8 Simulationsschritt (Ziel)

Befehle → Formationszuordnung → LOD/Aggregation → **Fahrzeugbewegung** + Pfadbewegung → Folgen → **Insassen mitführen** → Abstandshaltung → **Wahrnehmung** (gestaffelt) → Kampf (inkl. Stationen/Panzerung) → Moral → Deckung → KI → Raster.

## 4. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| P5-M0 Reserve | Befehlsspitze und Fight-Budget entlasten (Befehlsketten über Schritte verteilen, Pfadsuche gebündelt) | Lasttests: Fight p99 < 7 ms, Spitze < 20 ms |
| P5-M1 Wahrnehmung | Sichtweite, Signatur, Hören, Kontaktliste je Fraktion, Zielwahl nur auf gesehene Kontakte in Wirkweite, Debug-Kreise | Core-Tests; PIE: Gegner hinter Hügel nicht gesehen, aber gehört; jenseits der Sichtweite kein Feuer |
| P5-M2 Fahrzeugdaten | `UMilVehicleDefinition`, `UMilAmmoDefinition`, Store-Nebentabelle, Template mit Fahrzeug in der Gruppe, Platzhalterdarstellung, Auswahl, Panel | Core-Tests (Store, Definitionen); PIE: Gruppe mit Fahrzeug erscheint, wählbar |
| P5-M3 Besatzung | Ein-/Aussteigen, Sitzwechsel, Rollen, Fähigkeiten nur mit Besatzung, Nachrücken, Aufsitzen/Absitzen als Gruppenauftrag (direkt und über Kette) | Core-Tests (Sitzverteilung); PIE: Gruppe sitzt auf, fährt, sitzt ab |
| P5-M4 Bodenbewegung | kinematisches Modell, Fahrzeug-Navmesh-Agent, Untergrundraster, Kraftstoff, Lautstärke | Core-Tests (Kinematik, Verbrauch); PIE: Fahrt über Straße/Schlamm unterschiedlich schnell, Tank leer → Stillstand |
| P5-M5 Formationen | Kolonne, 360°-Sicherung, Gefechtsgliederung (gemischt Fahrzeuge/Soldaten) | Core-Tests (Layouts); PIE: Zug fährt in Kolonne, hält im Igel, entfaltet zur Gefechtsgliederung |
| P5-M6 Fahrzeugkampf | Waffenstationen mit Bediener, Munitionssorten, Panzerung/Durchschlag, Schadensbereiche, Insassen; Panzerabwehrwaffe (Platzhalter) | Core-Tests (Seite, Durchschlag, Bereiche); PIE: Fahrzeuggefecht, Antrieb ausgefallen → bewegungsunfähig |
| P5-M7 Steilfeuer (falls freigegeben) | Geschütz als Station, Feuerauftrag auf Ort, Flugbahn, Splitter, Beobachter | PIE: Feuerauftrag trifft Zielraum |
| P5-M8 Wasser | Boot, Wasser-Navigation, Anlegen, Ein-/Aussteigen am Ufer | PIE: Gruppe setzt über |
| P5-M9 Luft | Hubschrauber, Flughöhe, Landeprüfung, Absetzen/Aufnehmen, Türschütze | PIE: Gruppe wird abgesetzt |
| P5-M10 KI | Besetzen, Absitzen bei Kontakt, Feuerunterstützung, Ausfallreaktion | PIE: KI-Zug greift aufgesessen an und sitzt ab |
| P5-M11 Abschluss | Lastfall „Mech“ in `MilSimPerf`, Budgets, Doku | Tag `phase-5` |

**Begründung der Reihenfolge:**
- Die Wahrnehmung kommt zuerst, weil Fahrzeugkampf und KI sie brauchen und sie sofort auch für Infanterie wirkt.
- Daten und Besatzung kommen vor der Bewegung, weil nur ein Fahrer fahren darf.
- Land kommt vor Wasser und Luft, weil Wasser und Luft das Land-Grundgerüst wiederverwenden.

## 5. Teststrategie

- Je Meilenstein reine Logik in Core mit Unit-Tests, Anbindung, mindestens ein PIE-Test.
- Reproduzierbarkeitstest erweitert um Fahrzeuge, Insassen und Wahrnehmung (bitgleich).
- Neue Testkarte bzw. Erweiterung der Sandbox: Straße, Schlamm, Wald, Hügel (Sichtschutz), Gewässer mit Ufer, Landeplatz.
- Lastfall **Mech**: Kompanien mit Fahrzeugen (je Gruppe eins), aufgesessen anfahren, absitzen, Gefecht.

## 6. Performance

- Wahrnehmung gestaffelt nach Simulations-LOD (High jeden Schritt bzw. 5 Hz, sonst seltener), Hören ohne Traces (nur Radius), Kontakte je Fraktion statt je Paar.
- Fahrzeuge sind wenige gegenüber Soldaten; Insassen kosten fast nichts (keine Bewegung, keine Zielsuche).
- **Budgetvorschlag Phase 5:**
  - Lastfall Mech mit 5 000 Soldaten + 500 Fahrzeugen: ≤ 6 ms Mittel / ≤ 12 ms p99
  - Fight und Assault behalten ihre Budgets
  - Befehlsspitze ≤ 30 ms

## 7. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Fahrzeug-Navigation (Wenderadius, enge Stellen, Brücken) | eigener Navmesh-Agent, Kurvenverfolgung, Rückfahren bei Blockade, Testkarte mit Engstellen |
| Wahrnehmung verteuert den Kampf | Budget je Schritt wie bei Sichtlinien, Staffelung, Hören ohne Traces |
| Insassen-Sonderfälle in allen Systemen (Formation, Deckung, Ziel, Moral) | eine zentrale Maske „eingestiegen“ wie „aggregiert/in Deckung“ |
| Wasser/Luft benötigen eigene Lösungen | einfach halten (Wasser-Agent, Luft ohne Navmesh), je ein Vertreter |
| Umfang der Phase (12 Meilensteine) | Steilfeuer, Wasser und Luft notfalls als P5b nach Absprache |

## 8. Offene Entscheidungen (vor Freigabe)

1. **Speicherort Fahrzeuge:** im selben Einheitenspeicher mit Einheitenart und Nebentabelle (Empfehlung) oder eigener Fahrzeugspeicher.
2. **„Direkt steuerbar“:** Auswahl und Befehle wie bei Soldaten (Empfehlung), keine direkte WASD-Fahrsteuerung.
3. **Wer darf einsteigen:** jeder eigene Soldat (Empfehlung); das Fahrzeug bleibt seiner Gruppe zugeordnet. Alternative: nur Soldaten der eigenen Gruppe.
4. **Schadensmodell:** Bereiche + Panzerung je Seite + abstrahierter Durchschlag (Empfehlung) oder detaillierter (Trefferzonen am Modell, Winkel).
5. **Artillerie/Steilfeuer in Phase 5:** ja, ein Vertreter mit Feuerauftrag (Empfehlung, P5-M7), oder später (Phase 7).
6. **Panzerabwehrwaffe für Infanterie** als Platzhalter (Empfehlung), sonst sind Fahrzeuge für Infanterie unverwundbar.
7. **Vertreter:**
   - Land: Schützenpanzer (Fahrer, Kommandant, Richtschütze, 6 Mitfahrer; Maschinenkanone + MG)
   - Wasser: Patrouillenboot (Bootsführer, MG-Schütze, 6 Mitfahrer)
   - Luft: Transporthubschrauber (Pilot, Türschütze, 8 Mitfahrer)
   - Alles Platzhalter. Alternative: ungepanzerter Lkw als erstes Landfahrzeug.
8. **Untergrund:** Physical Material im groben Raster (Empfehlung) oder Navmesh-Bereichsklassen.
9. **Sichtweiten-Grundwerte:** Soldat 400 m, Fahrzeug mit Optik 1 000 m, Hören Fahrzeug 300–800 m, Schuss 500 m (Vorschlag, je Definition anpassbar).
10. **Budget Phase 5:** Mech ≤ 6 / ≤ 12 ms (Empfehlung).
11. **Formationen allgemein:** die angekündigte Überarbeitung der Infanterieformationen in P5-M5 mit erledigen oder getrennt danach.
