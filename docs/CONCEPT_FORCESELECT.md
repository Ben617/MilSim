# CONCEPT_FORCESELECT.md – Kapitel EA: Einheitenauswahl (Kräftezusammenstellung)

Stand: 2026-11-15, Auftrag des Benutzers. **Umgesetzt 2026-11-15 (EA-M1 bis EA-M4, EA-M3a, EA-M6; Tag `forceselect`, §9).** Entscheidungen des Benutzers vom 2026-11-15 eingearbeitet (§8): **vier**
Fenster rechts (mit Marine), **Division ausgegraut** (kein EA-M5 in diesem Kapitel), Befestigungs-Budget aus der
Einheitenauswahl.

> Zwei Fenster nacheinander: zuerst Team Blau, danach Team Rot. Rechts drei Fenster untereinander für die gewählten
> Einheiten aus Heer (Land), Luft und Weltraum (vorerst leer). Oben ein Auswahlmenü für das Land: benutzerdefiniert,
> Deutschland, USA, Russland. Danach eine Fläche mit den Teilstreitkräften, die zu den Truppengattungen des Staates
> führen; darin die Einheiten in der richtigen Größe, z. B. DEU → Heer → Panzertruppe → Panzerzug, Panzerkompanie,
> Panzerbataillon, Panzerbrigade, (Panzerdivision). Die Auswahl ist auf mögliche Zusammensetzungen und Größen
> beschränkt – eine FmDiv gibt es nicht.

---

## 1. Ausgangslage (geprüft)

- **Gefechtsaufstellung, Seite „Kräfte“** (`SMilMainMenu::BuildSide`, `RefreshCatalog`, `RefreshForces`):
  - Blau und Rot stehen nebeneinander auf einem Bildschirm.
  - Je Seite gibt es einen Nationsknopf, der reihum durchschaltet (generisch → Nationen), eine Suchzeile und eine
    flache Liste aller Katalogeinträge.
  - Darunter stehen die gewählten Kräfte, mit Anzahl, auf- bzw. abgesessen und Entfernen.
- **Daten:**
  - `UMilForceCatalog`: generische `Entries` (Gliederungen vom Trupp bis zur Brigade) und `RealEntries` (Gliederungen
    je Nation).
  - `UMilOrgTemplate` trägt `Echelon` (Trupp … Armee), `Branch` (12 Gattungen: Armor, Mechanized, Infantry, Recon,
    Artillery, Engineer, AirDefense, Logistics, Medical, Signals, Command, Maintenance) und `Real.Nation`.
  - Die Gliederungen je Nation (`Data/Real/organizations.csv`, 50 Zeilen) reichen bisher meist nur bis zum Zug, bei der
    Artillerie bis zur Batterie. Kompanien, Bataillone und Brigaden je Nation fehlen.
  - **Eine Teilstreitkraft** (Heer, Luftwaffe, Marine, Weltraum) gibt es im Datenmodell noch nicht. Luft- und
    Seeeinheiten liegen als Gliederungen mit Luftfahrzeug bzw. Schiff im selben Katalog.
  - Truppengattungen tragen bisher allgemeine Namen, nicht die des Staates („Panzertruppe“, „Armor“, „Tankovye
    voyska“).
- **Branches:** `SMilMainMenu.cpp` ändert der Branch `weltkarte` nicht. Die Auswahl kommt in ein eigenes Widget
  `SMilForceSelect` (neue Dateien), das `SMilMainMenu` anstelle der heutigen Seite einbindet.

## 2. Ziel

- Eine **geführte Auswahl** nach dem Aufbau echter Streitkräfte: Land → Teilstreitkraft → Truppengattung → Größe →
  Einheit.
- Angeboten wird **nur, was es für diesen Staat in dieser Gattung und Größe gibt**.
- Die gewählten Kräfte stehen rechts, getrennt nach Teilstreitkraft.
- Erst Blau, dann Rot, je mit einem eigenen Bildschirm.

## 3. Ablauf und Oberfläche

```
Schritt 1/2: Blau (Spieler)                                   Land: [Deutschland ▼]   Punkte 1 240 / 3 000
┌──────────────────────────────────────────────────────────┬───────────────────────────────┐
│ Teilstreitkraft:  [ Heer ] [ Luftwaffe ] [ Marine ] [ Weltraum ]        │ Land (Heer)                   │
│                                                          │  2 × PzGrenZg Puma   [−][+][×]│
│ Truppengattung (Heer):                                    │  1 × PzKp Leopard 2A7 [−][+][×]│
│  [Panzertruppe] [Panzergrenadiertruppe] [Infanterie]     ├───────────────────────────────┤
│  [Heeresaufklärung] [Artillerie] [Pioniere]              │ Luft                          │
│  [Heeresflieger] [Heeresflugabwehr] [Fernmelder]         │  1 × Kampfhubschrauber Tiger  │
│  [Heereslogistik] [Sanitätsdienst] [Spezialkräfte]       ├───────────────────────────────┤
│                                                          │ Weltraum                      │
│ Panzertruppe – Größe:                                    │  (vorerst leer)               │
│  ( Zug ) ( Kompanie ) ( Bataillon ) ( Brigade ) [Division]│                               │
│                                                          │                               │
│ Einheiten:                                               │                               │
│  Panzerkompanie Leopard 2A7   14 Kpz, 56 Soldaten  [Hinzufügen]                          │
│  Panzerkompanie (generisch)   …                    [Hinzufügen]                          │
│ Kurzbeschreibung der markierten Einheit                  │                               │
├──────────────────────────────────────────────────────────┴───────────────────────────────┤
│ [Zurück]                                                          [Weiter: Rot]          │
└──────────────────────────────────────────────────────────────────────────────────────────┘
```

- **Land oben** als Auswahlmenü:
  - **Benutzerdefiniert** zeigt die generischen Gliederungen und die eigenen Zusammenstellungen aus dem Baukasten.
  - **Deutschland, USA, Russland** zeigen nur die Einträge dieses Staates.
  - Das Menü füllt sich aus den Nationsdaten, weitere Staaten kommen ohne Code hinzu.
- **Teilstreitkraft → Truppengattung → Größe:**
  - Knopfflächen statt einer Liste. Was es nicht gibt, wird **nicht angezeigt**.
  - Eine Größe, die es in der Gattung gibt, für die aber noch keine Gliederung vorliegt, erscheint ausgegraut mit dem
    Hinweis „keine Gliederung“. So bleibt sichtbar, was die Daten noch brauchen.
- **Einheiten:** die Gliederungen dieser Gattung und Größe mit Kurzangabe (Soldaten, Fahrzeuge, Punkte).
  - Die bisherige Suchzeile bleibt als Abkürzung über alles.
- **Rechts vier Fenster** Land, See, Luft, Weltraum (Entscheidung 2026-11-15) mit den gewählten Kräften, mit Anzahl, auf- bzw. abgesessen und
  Entfernen wie bisher. Welche Teilstreitkraft eine Gliederung hat, steht in den Daten (§4).
- **Erst Blau, dann Rot:** zwei Bildschirme nacheinander. „Weiter: Rot“, dann „Weiter: Optionen“ bzw. „Zurück“. Der
  Punktestand je Seite bleibt sichtbar.

## 4. Datenmodell – Staaten, Teilstreitkräfte, Gattungen, Größen

1. **Teilstreitkraft** als neuer Tag `MilSim.Service.{Army, AirForce, Navy, Space}` an `UMilOrgTemplate` (`Service`).
   - Die Einfuhr setzt ihn aus der Gattung bzw. dem Fahrzeugtyp, ein ausdrücklicher Wert überschreibt das.
   - Die Fenster rechts sortieren danach.
2. **Gattungstabelle je Staat** `Data/Real/branches.csv` mit den Spalten: Staat, Teilstreitkraft, Gattungs-Tag,
   Anzeigename, zulässige Größen, Reihenfolge, Quelle. Beispiele:

   | Staat | TSK | Gattung | Anzeigename | Größen |
   |---|---|---|---|---|
   | DEU | Heer | Armor | Panzertruppe | Zug, Kompanie, Bataillon, Brigade, Division |
   | DEU | Heer | Mechanized | Panzergrenadiertruppe | Gruppe, Zug, Kompanie, Bataillon, Brigade |
   | DEU | Heer | Signals | Fernmeldetruppe | Trupp, Zug, Kompanie, Bataillon, (Regiment) – **keine Division** |
   | USA | Army | Armor | Armor | Platoon, Company, Battalion, Brigade (ABCT), Division |
   | RUS | Heer | Armor | Panzertruppen | Zug, Kompanie, Bataillon, Regiment, Brigade, Division |

   - Neue Gattungs-Tags dort, wo die 12 heutigen nicht reichen: Heeresflieger, Spezialkräfte, ABC-Abwehr,
     Fallschirmjäger bzw. Luftlande (VDV). Die heutigen zwölf bleiben.
   - Die Tabelle legt fest, **welche Größen es gibt**. Die Gliederungen legen fest, **was davon schon gebaut ist**.
3. **Gliederungen je Staat und Größe** ergänzen. Das ist der größte Datenteil.
   - Vorgehen wie bei E-M6 durch Ersetzung: Die generische Panzerkompanie wird zur deutschen, indem ihr Zug durch den
     deutschen Zug ersetzt wird. Ebenso Bataillon und Brigade.
   - Divisionen gibt es generisch noch nicht. Sie kommen als eigener Schritt (EA-M5) und bleiben bis dahin ausgegraut.
   - Nationale Abweichungen in Stärke und Gliederung (z. B. die russische Kompanie mit 10 Panzern) werden nach Quellen
     eingetragen, sonst gilt die generische Gliederung mit Vermerk, wie bisher.
4. **Größenzuordnung:** Neben `Echelon` braucht es die **Regiment**-Stufe (`MilSim.Echelon.Regiment`, Russland). Sie
   ist im Simulationsmodell ein Verband wie die Brigade.
5. **Benutzerdefiniert:** generische Gliederungen und eigene Zusammenstellungen (`LoadCustomForce`). Sie haben keine
   Gattungseinschränkung, aber ebenfalls die Teilstreitkraft für die Fenster rechts.

## 5. Teilstreitkräfte im Spiel

- **Heer** und **Luft** sind vorhanden: Heeresflieger stehen beim Heer, Kampfflugzeuge und Drohnen der Luftwaffe bei
  Luft.
- **Marine:** Schiffe und Boote gibt es (Kapitel B); eigenes Fenster „See“ (Entscheidung 2026-11-15).
- **Weltraum:** Fenster und Knopf vorhanden, leer, als „noch keine Einheiten“ gekennzeichnet.

## 6. Meilensteine

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| **EA-M1** | Datenmodell: `Service` an Gliederungen, Tags `MilSim.Service.*`, Größe Regiment, `branches.csv` mit Einfuhr und Prüfung (Größen je Gattung je Staat) | Core-Test: Tabelle gelesen, unzulässige Größe abgewiesen (z. B. Fernmelde-Division), jede Katalog-Gliederung hat Teilstreitkraft |
| **EA-M2** | Auswahl-Logik ohne Oberfläche: Staat → TSK → Gattung → Größe → Einträge, mit Ausgrauen „keine Gliederung“ | Core-Test mit Testkatalog: nur zulässige Kombinationen, Reihenfolge, benutzerdefiniert |
| **EA-M3a** | **Befestigungs-Budget** (Entscheidung 2026-11-15, „kommt aus der Einheitenphase“): je Seite ein Posten „Bau-Punkte für Befestigungen“, der aus denselben Punkten bezahlt wird wie die Kräfte; in der Aufstellungsphase ausgegeben (`CONCEPT_MAPEDITOR.md` KE-M6) | Test: Punkte der Seite = Kräfte + Bau-Punkte, Rest in der Aufstellungsphase verfügbar |
| **EA-M3** | Widget `SMilForceSelect`: Landmenü, Knopfflächen, Einheitenliste, drei Fenster rechts, Suchzeile; Blau und Rot nacheinander; eingebunden in `SMilMainMenu` | Integrationstest Menüablauf (Blau wählen → Rot wählen → Optionen → Gefecht startet mit genau diesen Kräften); Sichttest |
| **EA-M4** | Gliederungen je Staat für Kompanie, Bataillon und Brigade der Hauptgattungen (Panzer, Panzergrenadiere/Mot-Schützen, Infanterie, Aufklärung, Artillerie, Pioniere) durch Ersetzung, Quellen eingetragen | Prüfbericht der Einfuhr; Test: jede angebotene Gliederung lässt sich aufstellen |
| ~~EA-M5~~ | ~~Division~~ – **zurückgestellt** (Benutzer 2026-11-15: „Div ausgegraut, unsicher, ob ich das so groß haben will“); die Größe erscheint ausgegraut | – |
| **EA-M6** | Abschluss: Doku, volle Testreihe, Tag `forceselect` | – |

## 7. Bekannte Grenzen

- Die Zahl der Gliederungen je Staat bestimmt, wie voll die Flächen sind. Am Anfang ist vieles ausgegraut, das ist
  gewollt sichtbar.
- Der Weltkarten-Branch hat ein eigenes Modell der Streitkräfte (WK3/WK6). Nach der Zusammenführung sollten beide
  dieselbe Gattungs- und Größentabelle nutzen. EA-M1 legt sie deshalb textbasiert und unabhängig vom Menü an.

## 8. Entscheidungen

1. ~~Rechte Fenster~~ – **vier mit See** (Benutzer 2026-11-15).
2. Gattungsnamen in der Sprache des Staates oder deutsch? – offen, Empfehlung: deutsch, Originalname klein darunter.
3. ~~Division~~ – **ausgegraut, nicht in diesem Kapitel** (Benutzer 2026-11-15).
4. Regiment (Russland) als eigene Größe? – offen, Empfehlung: ja.
5. Benutzerdefiniert mit Knopfflächen aller allgemeinen Gattungen? – offen, Empfehlung: ja.
6. ~~Befestigungen~~ – **mit Budget, das aus der Einheitenauswahl kommt** (Benutzer 2026-11-15): Bau-Punkte werden in
   der Einheitenauswahl wie eine Einheit „gekauft“ und in der Aufstellungsphase verbaut.

## 9. Umsetzung (2026-11-15)

| Meilenstein | Umgesetzt | Nachweis |
|---|---|---|
| EA-M1 | Tags `MilSim.Service.{Army, AirForce, Navy, Space}`, Größe `MilSim.Echelon.Regiment`, neue Gattungen `Aviation`, `SpecialForces`, `Airborne`, `CombatAviation`, `Naval`. `UMilOrgTemplate::Service` (leer = aus den Fahrzeugen abgeleitet, `MilSim::ForceSelect::ServiceOf`). Gattungstabelle `Data/Real/branches.csv` (Staat, Teilstreitkraft, Gattung, Name, Originalname, Größen, Reihenfolge, Quelle; `*` = benutzerdefiniert). Gelesen und geprüft von `MilSim::ForceSelect::ParseBranchTable`/`GetBranchTable`. Die Prüfung `CheckEntries` fand fünf falsche Gattungen im Katalog (Kampfhubschrauber als „Panzer“, zwei russische Gruppen als „Infanterie“), berichtigt in `organizations.csv`. | `MilSim.Core.ForceSelect.Table` |
| EA-M2 | Reine Auswahl-Logik `Services`, `Branches`, `Echelons` (Zustand vorhanden / keine Gliederung / ausgegraut) und `EntriesFor` | `MilSim.Core.ForceSelect.Logic` |
| EA-M3 | Widget `SMilForceSelect` mit Modell `FMilForceSelectModel`. Oben das Land als Auswahlmenü und die Punkte, links Knopfflächen Teilstreitkraft → Truppengattung → Größe, dazu Einheitenliste mit Suche und Beschreibung, rechts vier Fenster Land, See, Luft, Weltraum. Blau und Rot sind zwei Bildschirme (`EScreen::Forces`, `EScreen::ForcesRed`); die alte Seite `BuildForces` ist nicht mehr eingehängt. | `MilSim.Game.Integration.ForceSelectFlow` |
| EA-M3a | Bau-Punkte für Befestigungen im Fenster rechts; Punkte der Seite = Kräfte + Bau-Punkte ÷ `FortificationPointsPerForcePoint` | `MilSim.Game.Integration.ForceSelectFlow` |
| EA-M4 | 37 Zeilen in `organizations.csv` durch Ersetzung. DEU und USA: Panzer- und Panzergrenadier- bzw. Mech-Kompanie und -Bataillon, Jäger- bzw. Infanteriezug, -kompanie und -bataillon, Artilleriebataillon, Brigade. RUS: Panzerzug, -kompanie und -bataillon nach roter Gliederung (3/10 Panzer), Mot-Schützenkompanie und -bataillon, Artilleriebataillon, Mot-Schützenbrigade. Die Bataillonsstäbe sind ebenfalls national. | `MilSim.Game.Integration.ForceSelectNations` (59 reale Gliederungen aufgestellt, 7 940 Soldaten, keine allgemeinen Kampf- bzw. Schützenpanzer) |
| EA-M5 | Division – zurückgestellt, ausgegraut | – |
| EA-M6 | Doku, volle Testreihe, Tag `forceselect` | – |

**Entscheidungen §8:**
- 2: Gattungen deutsch, der Originalname steht im Tooltip.
- 4: Regiment als eigene Größe, umgesetzt.
- 5: Benutzerdefiniert zeigt alle allgemeinen Gattungen, umgesetzt.

**Grenzen:**
- Die Gattungstabelle ist eine eigene Zusammenstellung, **ungeprüft** (Spalte `source`). Die nationalen Gliederungen
  sind generisch bis auf ersetzte Züge und Fahrzeuge, nationale Stärken sind noch nicht eingetragen.
- Aufklärung und Pioniere je Staat fehlen noch, weil es keine nationalen Züge gibt. Diese Größen erscheinen als
  „keine Gliederung“.
- Luftwaffe, Marine und Weltraum haben kaum oder keine Gliederungen (Fenster leer).
- `branches.csv` wird zur Laufzeit aus `Data/Real` gelesen. Ein gepacktes Spiel braucht dafür einen Kopierschritt.
  Das ist noch nicht eingerichtet (PLATZHALTER).
