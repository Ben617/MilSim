# CONCEPT_TACTICS.md – Taktikkapitel

Stand: 2026-10-12. **Abgeschlossen** (T-M1 … T-M9, Tag `tactics`; Entscheidungen §8 wie vorgeschlagen freigegeben). Abweichungen: kein zweiter Klick (Stellungen werden berechnet); Alt + Rechtsklick auf den Boden ist jetzt Niederhalten (Verteidigen über das Panel); Stopp löscht auch ein befohlenes Ziel; Überschlagen nur Infanterie; KI wählt Verzögern/Beobachten nicht selbst; Gegnerstärke der KI mit Taktiken aus eigenen Zielen und frischen Kontakten. Grundlage: vorgemerkte Taktiken des Benutzers (2026-10-12): Ausweichen, überschlagend ausweichen, Verzögern, Verteidigen, Angriff, überschlagend angreifen, Niederhalten, Unterdrücken, Beobachten. Vorhandene Grundlagen aus Phase 4 (`docs/CONCEPT_PHASE4.md`) und dem Formationskapitel (`docs/CONCEPT_FORMATIONS.md`).

Nicht in diesem Kapitel, ebenfalls vorgemerkt: **Nahkampfangriff** und **Erfahrungsstufen** (eigenes Kapitel, §8 Nr. 1).

## 1. Ziel

Die Verbände sollen die genannten **Gefechtsarten und Feuerarten** als Aufträge beherrschen. Gemeint sind ganze Abläufe mit Phasen, Bedingungen und Rollen, nicht nur „hingehen und schießen“. Spieler und KI nutzen dieselben Aufträge.

| Taktik | Kurzbeschreibung (Vorschlag, §8 Nr. 2) |
|---|---|
| **Ausweichen** | Sich dem Gegner entziehen und eine befohlene Stellung bzw. einen Raum dahinter beziehen. Gekämpft wird nur, um sich zu lösen (Rückwärtsbewegung schnell, Feuer nur zur Abwehr) |
| **Überschlagend ausweichen** | Wie Ausweichen, aber in zwei Teilen im Wechsel: Ein Teil setzt sich ab, der andere überwacht und hält nieder. Dann wird getauscht, bis zum Ziel |
| **Verzögern** | Dem Gegner Zeit abringen. Der Verband kämpft aus einer Stellung, bis eine Bedingung eintritt (Gegner näher als X m, Verluste, Zeit), weicht dann auf die nächste Stellung aus und wiederholt das über eine Stellungsfolge |
| **Verteidigen** | Einen Raum halten: Stellungen in Deckung beziehen, Sektoren je Teil, Feuer ab einer Feuereröffnungsentfernung. Optional ein Gegenstoß der Reserve |
| **Angriff** | Auf ein Ziel vorgehen und es nehmen: Annäherung in Formation, bei Kontakt Feuer und Bewegung, Einbruch, das Ziel sichern. Ausbau des vorhandenen Assault |
| **Überschlagend angreifen** | Vorgehen in zwei Teilen im Wechsel: Ein Teil überwacht bzw. hält nieder, der andere springt vor. Sprunglänge und Wechsel nach Lage |
| **Niederhalten** | Anhaltendes Feuer auf einen erkannten oder vermuteten Gegner bzw. einen Ort, damit er in Deckung bleibt und nicht wirken kann, während Eigene sich bewegen. Dauerhaft, so lange befohlen; hoher Munitionsverbrauch |
| **Unterdrücken** | Kurzes, zusammengefasstes Feuer auf einen erkannten Gegner, um seine Wirkung sofort zu brechen (Feuerschlag). Danach zurück zur normalen Feuerdisziplin |
| **Beobachten** | Einen Sektor überwachen: liegend, getarnt, Feuer halten. Kontakte melden, nur bei Entdeckung bzw. Beschuss das Feuer erwidern. Ausbau des vorhandenen Observe |

## 2. Ausgangslage (was schon trägt)

- **Auftragsmodell (P4-M1):** Aufträge mit Status, Ergebnis, Abbruchbedingungen und Haltungsregel. Es gibt Move, Assault, Defend, Hold, Observe und Withdraw (Rückzug).
- **Befehlsketten (P4-M5):** Doktrinen (Data Assets) zerlegen einen Auftrag in Teilaufträge mit Rollen (Vorgehen, Unterstützen, Abschnitte), heute für Angriff und Verteidigung je Zug und Kompanie.
- **Feuerdisziplin und Deckung (P4-M7):**
  - Einsatzregeln, Feuer auf Ziel;
  - Verbandsfokus;
  - Deckungspunkte und Gefahrenkarte;
  - nicht durch eigene Leute schießen.
- **Moral und Unterdrückung (P4-M6):** Beinahetreffer unterdrücken, Unterdrückte werfen sich hin und haben mehr Streuung.
- **Wahrnehmung (P5-M1):** Kontakte je Fraktion (gesehen bzw. gehört, ungefährer Ort). Das ist die Grundlage für Feuer auf vermutete Gegner.
- **Formationen (Formationskapitel):** Kataloge je Ebene, 360°, Blickrichtung je Platz (Sektoren), Ersatzform in Bewegung.
- **KI (P4-M8/P5-M8):** Zustandsautomat je Verband (Halten, Gefecht, Ausweichen, Angriff, Unterstützen, Patrouille) mit Fahrzeugnutzung.

## 3. Architektur (Vorschlag)

### 3.1 Phasen und Bedingungen (gemeinsamer Baustein)

Ein **taktischer Auftrag** ist eine Folge von **Phasen** (Data Asset `UMilTacticDefinition`). Jede Phase legt Folgendes fest:
- Auftragstyp je **Rolle** (z. B. „Überwachen“ und „Bewegen“), Formation, Haltung und Einsatzregel;
- **Wechselbedingungen** (Tags plus Werte):
  - Phase erreicht (alle Teile am Ziel);
  - Gegner näher als X m;
  - Verluste ≥ Y %;
  - Zeit abgelaufen;
  - Unterdrückung ≥ Z;
  - Munition < W %;
- Folgephase bzw. Abbruch.

Die Auswertung bleibt eine reine Funktion im Core (`MilSim::Tactics::EvaluatePhase`) und ist damit testbar und reproduzierbar. `UMilOrderSubsystem` führt die Phasen aus und erteilt die Teilaufträge über den vorhandenen Befehlsweg.

### 3.2 Überschlagen (Bounding)

- Der Verband wird in **zwei Teile** geteilt (Rolle A/B):
  - Gruppe → Trupps;
  - Zug → Gruppen;
  - Kompanie → Züge;
  - ohne Untereinheiten: zwei Hälften.
- Ein Teil **überwacht**: hält, Feuer frei bzw. Niederhalten auf bekannte Kontakte, Blick zum Gegner.
- Der andere **springt** um eine Sprunglänge (Daten, z. B. 30–50 m) in Richtung Ziel bzw. weg vom Gegner, bevorzugt in Deckung. Danach Wechsel.
- Ein gemeinsamer Baustein für überschlagend angreifen und überschlagend ausweichen. Es ändert sich nur die Richtung.

### 3.3 Feuer auf Ort und Feuerarten

- **Feuer auf Ort (neu):** Ziel ist ein Punkt mit Radius statt einer Einheit, z. B. ein gehörter Kontakt oder eine vermutete Stellung.
  - Die Schüsse gehen zufällig verteilt (reproduzierbar) in den Bereich.
  - Unterdrückung entsteht über die vorhandenen Beinahetreffer.
  - Sicht auf einen Gegner ist nicht nötig, nur Sichtlinie zum Ort.
- **Niederhalten:** dauerhaftes Feuer auf Einheit bzw. Ort, Feuerrate begrenzt (Daten), ohne Zielwechsel. Endet bei Befehl, Munitionsgrenze oder wenn die Phase wechselt.
- **Unterdrücken:** Feuerschlag mit erhöhter Feuerrate für N Sekunden auf ein erkanntes Ziel, dann Rückkehr zur vorherigen Einsatzregel.
- Beide nutzen den vorhandenen Waffenablauf: Munition, Nachladen und Feuerdisziplin (keine eigenen Leute in der Schusslinie).

### 3.4 Stellungen und Sektoren

- **Verteidigen und Verzögern:**
  - Stellungen entstehen aus den Deckungspunkten (P4-M7) im befohlenen Raum.
  - Sektoren werden je Teil aus der Richtung zum Feind verteilt (links, Mitte, rechts).
  - Die Blickrichtung je Platz aus dem Formationskapitel zeigt in den Sektor.
- **Feuereröffnungsentfernung (Daten):** Bis dahin gilt „Feuer halten“, außer bei Beschuss.
- **Verzögern:** Folge von Stellungen (Spieler: zweiter Zielpunkt bzw. Linie nach hinten; KI: automatisch alle X m entlang der Ausweichrichtung).

### 3.5 Bedienung

- **Panel-Abschnitt „Taktik“:** Schaltflächen für die erlaubten Taktiken der Auswahl, wie im Formationsabschnitt. Danach ein Zielpunkt bzw. eine Richtung (Klick auf den Boden, bei Bedarf ein zweiter Klick für die Ausweichstellung).
- **Kontextbefehle:**
  - Rechtsklick auf Gegner = Feuer auf Ziel (wie bisher);
  - **Alt + Rechtsklick** = Niederhalten;
  - **Alt + Rechtsklick auf den Boden** = Feuer auf Ort.
  - Belegung nach §8 Nr. 4.
- **HUD/Panel** zeigen Phase und Rolle, z. B. „Überschlagend angreifen: Trupp A überwacht, Trupp B springt“.

### 3.6 KI

Die Zustände des Verbandsautomaten werden auf die neuen Aufträge abgebildet (Umfang nach §8 Nr. 6):
- hohe Verluste → überschlagend ausweichen statt Rückzug;
- überlegen → (überschlagend) angreifen;
- Feindkontakt bei Unterlegenheit → Verzögern bzw. Verteidigen;
- Unterstützen → Niederhalten auf den Gegner des Verbündeten.

### 3.7 Simulationsschritt

Keine neue Schleife je Einheit:
- Die Phasenprüfung läuft je Auftrag (wenige) und gestaffelt (1 Hz).
- Feuer auf Ort nutzt den vorhandenen Schussweg.
- Überschlagen erzeugt nur alle paar Sekunden neue Teilaufträge.

## 4. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| T-M1 Phasen | `UMilTacticDefinition`, Phasen, Rollen, Wechselbedingungen, Ausführung im Auftragssystem, Anzeige der Phase | Core-Tests (Bedingungen, Phasenfolge, Reproduzierbarkeit); PIE: zweiphasiger Testauftrag wechselt bei „Gegner näher als X m“ |
| T-M2 Feuerarten | Feuer auf Ort, Niederhalten, Unterdrücken; Bedienung (Alt + Rechtsklick, Panel) | Core-Tests (Verteilung im Bereich, Feuerrate, Ende); PIE: Gruppe hält einen gehörten Gegner nieder → er ist unterdrückt und liegt; Unterdrücken endet nach N s |
| T-M3 Überschlagen | Aufteilung in zwei Teile, Sprünge, Überwachen mit Niederhalten; überschlagend angreifen | PIE: Zug greift überschlagend an, immer ein Teil steht und überwacht, Ziel erreicht |
| T-M4 Angriff | Angriff ausgebaut: Annäherung, Feuer und Bewegung bei Kontakt, Einbruch, Ziel sichern (360° bzw. Verteidigen) | PIE: Zug nimmt ein von einer Gruppe besetztes Ziel |
| T-M5 Ausweichen | Ausweichen und überschlagend ausweichen (Absetzen, Ausweichstellung beziehen) | PIE: Gruppe weicht unter Beschuss überschlagend aus, erreicht die Ausweichstellung mit geringeren Verlusten als beim einfachen Rückzug |
| T-M6 Verteidigen und Verzögern | Stellungen aus Deckungspunkten, Sektoren, Feuereröffnungsentfernung; Verzögern über eine Stellungsfolge | PIE: Zug verteidigt, Sektoren abgedeckt; Gruppe verzögert über 3 Stellungen und weicht jeweils bei Unterschreiten der Entfernung aus |
| T-M7 Beobachten | Sektor, Tarnung (liegend, Feuer halten), Meldung, Erwidern nur bei Entdeckung | PIE: Beobachter meldet einen Gegner, ohne zu schießen; wird er beschossen, erwidert er |
| T-M8 KI | Verbandsautomat nutzt die Taktiken nach Lage | PIE: KI-Zug weicht bei Verlusten überschlagend aus, greift bei Überlegenheit überschlagend an |
| T-M9 Abschluss | Lastfall „Tactics“ (beide Seiten mit taktischen Aufträgen), Budgets, Doku, Sichttest | Tag `tactics` |

## 5. Teststrategie

- Je Baustein Core-Tests: Phasenwechsel, Aufteilung, Sprungziele, Streuung beim Feuer auf Ort.
- Je Taktik mindestens ein PIE-Ende-zu-Ende-Test.
- Reproduzierbarkeitstest um taktische Aufträge erweitern (bitgleich).
- Bestehende Tests bleiben grün. Assault, Defend und Withdraw werden ausgebaut, ihre Grundfunktion bleibt erhalten.

## 6. Performance

- **Phasenprüfung:** je Auftrag 1 Hz gestaffelt.
- **Überschlagen:** neue Teilaufträge nur alle paar Sekunden; die Pfadsuche ist über die verteilte Befehlsausführung (P5-M0) gedeckelt.
- **Feuer auf Ort:** kostet wie normales Feuer, ohne Zielsuche (eher billiger).
- **Budget-Vorschlag (§8 Nr. 7):**
  - Lastfall **Tactics** mit 5 000 Soldaten: ≤ 5 ms Mittel / ≤ 10 ms p99 (wie Assault);
  - Fight (akzeptiert 4,52 ms), Assault und Mech dürfen nicht schlechter werden.

## 7. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Abläufe werden unübersichtlich (viele Phasen, Rollen) | Taktiken als Daten mit wenigen, klaren Bausteinen; Anzeige von Phase und Rolle |
| Überschlagen in engem Gelände (Teile behindern sich) | Sprungziele seitlich versetzt, Navmesh-Prüfung, Deckungspunkte bevorzugt |
| Feuer auf Ort trifft Eigene | vorhandene Prüfung „eigene Leute in der Schusslinie“, Bereich nicht näher als X m an Eigenen |
| KI wechselt zu oft die Taktik | Mindestdauer je Taktik, Hysterese wie beim Automaten |
| Kosten im Gefecht steigen | gestaffelte Prüfung, Lastfall Tactics von Anfang an |

## 8. Offene Entscheidungen (vor Freigabe)

1. **Kapitelwahl:**
   - Vorschlag: jetzt das **Taktikkapitel**.
   - **Nahkampf und Erfahrungsstufen** folgen als eigenes, späteres Kapitel.
   - **Phase 6 (Logistik)** danach.
   - Oder lieber zuerst Logistik?
2. **Begriffe:** Stimmen die Beschreibungen in §1, vor allem der Unterschied zwischen **Niederhalten** (anhaltend, auch auf Orte) und **Unterdrücken** (kurzer Feuerschlag auf erkanntes Ziel)?
3. **Überschlagen:**
   - Aufteilung Gruppe → Trupps, Zug → Gruppen, Kompanie → Züge.
   - Sprunglänge Infanterie 30–50 m (Daten).
   - Fahrzeuge überschlagen ebenfalls (Sprünge 100–200 m)?
4. **Bedienung:**
   - Panel-Abschnitt „Taktik“ plus Zielklick.
   - Alt + Rechtsklick = Niederhalten bzw. Feuer auf Ort.
   - Für die Ausweich- bzw. Verzögerungsstellungen ein zweiter Klick.
   - Passt das?
5. **Verzögern:**
   - Standard-Auslöser: Gegner näher als 200 m oder 25 % Verluste.
   - Stellungsabstand 150 m.
   - Werte je Taktik anpassbar.
6. **KI-Umfang:** Soll die KI alle Taktiken nach Lage nutzen, oder zunächst nur überschlagend angreifen, überschlagend ausweichen, Verteidigen und Niederhalten?
7. **Budget:** Lastfall Tactics ≤ 5 / ≤ 10 ms?
