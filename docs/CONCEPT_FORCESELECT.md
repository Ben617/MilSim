# CONCEPT_FORCESELECT.md – Kapitel EA: Einheitenauswahl (Kräftezusammenstellung)

Stand: Entwurf 2026-11-15, Auftrag des Benutzers. **Noch nicht freigegeben** – Entscheidungen in §8.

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
- **Rechts drei Fenster** Land, Luft, Weltraum mit den gewählten Kräften, mit Anzahl, auf- bzw. abgesessen und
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
- **Marine:** Schiffe und Boote gibt es (Kapitel B). Ob sie ein eigenes Fenster bekommen, ist Entscheidung 1.
- **Weltraum:** Fenster und Knopf vorhanden, leer, als „noch keine Einheiten“ gekennzeichnet.

## 6. Meilensteine

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| **EA-M1** | Datenmodell: `Service` an Gliederungen, Tags `MilSim.Service.*`, Größe Regiment, `branches.csv` mit Einfuhr und Prüfung (Größen je Gattung je Staat) | Core-Test: Tabelle gelesen, unzulässige Größe abgewiesen (z. B. Fernmelde-Division), jede Katalog-Gliederung hat Teilstreitkraft |
| **EA-M2** | Auswahl-Logik ohne Oberfläche: Staat → TSK → Gattung → Größe → Einträge, mit Ausgrauen „keine Gliederung“ | Core-Test mit Testkatalog: nur zulässige Kombinationen, Reihenfolge, benutzerdefiniert |
| **EA-M3** | Widget `SMilForceSelect`: Landmenü, Knopfflächen, Einheitenliste, drei Fenster rechts, Suchzeile; Blau und Rot nacheinander; eingebunden in `SMilMainMenu` | Integrationstest Menüablauf (Blau wählen → Rot wählen → Optionen → Gefecht startet mit genau diesen Kräften); Sichttest |
| **EA-M4** | Gliederungen je Staat für Kompanie, Bataillon und Brigade der Hauptgattungen (Panzer, Panzergrenadiere/Mot-Schützen, Infanterie, Aufklärung, Artillerie, Pioniere) durch Ersetzung, Quellen eingetragen | Prüfbericht der Einfuhr; Test: jede angebotene Gliederung lässt sich aufstellen |
| **EA-M5** | Division: generische Gliederung der Divisionsebene (Kampf- und Unterstützungstruppen) und je Staat mindestens eine Division der Hauptgattung | Lastfall: eine Division gegen eine Brigade startet und läuft im Budget |
| **EA-M6** | Abschluss: Doku, volle Testreihe, Tag `forceselect` | – |

## 7. Bekannte Grenzen

- Die Zahl der Gliederungen je Staat bestimmt, wie voll die Flächen sind. Am Anfang ist vieles ausgegraut, das ist
  gewollt sichtbar.
- Der Weltkarten-Branch hat ein eigenes Modell der Streitkräfte (WK3/WK6). Nach der Zusammenführung sollten beide
  dieselbe Gattungs- und Größentabelle nutzen. EA-M1 legt sie deshalb textbasiert und unabhängig vom Menü an.

## 8. Offene Entscheidungen

1. **Rechte Fenster:** drei (Land, Luft, Weltraum) wie gewünscht, Schiffe dann unter Land? Oder vier mit **Marine**?
   Empfehlung: vier, weil Schiffe im Spiel vorkommen.
2. **Gattungsnamen** in der Sprache des Staates (Panzertruppe, Armor, Tankovye voyska) oder immer deutsch?
   Empfehlung: deutsch mit dem Originalnamen klein darunter.
3. **Division** schon in diesem Kapitel (EA-M5) oder bis dahin nur ausgegraut? Empfehlung: in diesem Kapitel, aber
   als letzter Schritt.
4. **Regiment** (Russland) als eigene Größe (Empfehlung) oder auf Brigade abgebildet?
5. **Benutzerdefiniert:** auch dort die Knopfflächen mit allen allgemeinen Gattungen (Empfehlung) oder nur Liste und
   Suche?
