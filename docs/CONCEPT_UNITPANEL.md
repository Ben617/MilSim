# CONCEPT_UNITPANEL.md – Kapitel UP: Einheitenpanel

Stand: 2026-10-26. **UP-M1 bis UP-M3 umgesetzt**, UP-M4 wartet auf die Einheitentaktik. Sichttest offen.

Auftrag des Benutzers vom 2026-10-26: „Baue zusätzlich ein Panel auf der linken Seite ein, welches für die
ausgewählte Einheit die Stats anzeigt (siehe Total War: also Verluste, Munition, Erschöpfung, Moral usw.)."

---

## 1. Ziel

Heute steht der Zustand der Auswahl in **einer Zeile** (`AMilPlayerController::GetSelectionSummary`): Name,
„x/y einsatzfähig", Fahrzeuge, Einsatzregel. Alles Weitere – Moral, Unterdrückung, Munition, Erfahrung, Auftrag –
liegt in der Simulation, ist aber nicht zu sehen. Der Spieler kann deshalb nicht erkennen, **warum** eine Einheit
stockt: ob ihr die Munition ausgeht, ob sie niedergehalten wird oder ob die Moral bricht.

Das Panel macht den geführten Verband lesbar: links am Bildschirmrand, immer sichtbar, sobald etwas ausgewählt
ist. Vorbild ist die Einheitenkarte aus Total War – wenige Balken und Zahlen, auf einen Blick erfassbar, kein
Datenblatt.

---

## 2. Was angezeigt wird

Spalte „Stand" sagt, ob der Wert heute schon vorliegt.

### 2.1 Kopf

| Inhalt | Quelle | Stand |
|---|---|---|
| Name des Verbandes bzw. „12 Soldaten" | `FMilOrganizationModel::FindOrg`, `FindTopOrgsFullyCovered` | **ja** |
| Taktisches Zeichen und Ebene (Gruppe/Zug/Kompanie …) | Kapitel D (taktische Zeichen), `MilSim.Echelon.*` | **ja** |
| Gattung und Fraktion | `MilSim.Branch.*`, `MilSim.Faction.*` | **ja** |
| Erfahrungsstufe | `FMilUnitExperience::Level` | **ja** |

### 2.2 Stärke und Verluste

| Inhalt | Quelle | Stand |
|---|---|---|
| Einsatzfähig / Soll als Balken und Zahl | `UMilUnitSubsystem::ComputeStrength` (`Active`, `Target`) | **ja** |
| Verwundet, kampfunfähig, gefallen, gefangen | `FStrength.Wounded/Incapacitated/Dead/Captured` | **ja** |
| Fahrzeuge: einsatzbereit / gesamt | Fahrzeugspeicher, `bDestroyed` | **ja** |

Die Verluste werden **als Zahlen** gezeigt, nicht nur als Balken – „3 verwundet, 1 gefallen" sagt mehr als ein
Balken bei 80 %.

### 2.3 Zustand

| Inhalt | Quelle | Stand |
|---|---|---|
| Moral als Balken (Mittel der Handlungsfähigen) | `FMilUnitMorale::Morale` | **ja** |
| Unterdrückung als Balken | `FMilUnitMorale::Suppression` | **ja** |
| Hinweis „gebrochen" / „hält nieder" | Schwellen aus `FMilMoraleParams` | **ja** |
| **Erschöpfung** als Balken | — | **fehlt**, kommt mit UT-M4 (`docs/CONCEPT_UNITTACTICS.md`) |
| Haltung (stehend/kniend/liegend), Anteil in Deckung | `FMilUnitPosture`, `UMilCoverSubsystem::IsInCover` | **ja** |

### 2.4 Munition und Versorgung

| Inhalt | Quelle | Stand |
|---|---|---|
| Munition als Anteil des Solls, dazu „volle Magazine" | `FMilUnitWeaponState::Magazines`, Sollbestand aus der Definition | **ja** |
| Handgranaten und Zusatzwaffe (Panzerfaust o. Ä.) | `FMilUnitSecondary` | **ja** |
| Versorgungslage des Verbandes | `MilSim.OrgStatus.Supply.{Ok,Low}` | **ja** |
| Treibstoff der Fahrzeuge | `FMilVehicleState::Fuel` | **ja** |

### 2.5 Auftrag

| Inhalt | Quelle | Stand |
|---|---|---|
| Laufender Auftrag (Art, Ziel, Zeit im Auftrag) | `UMilOrderSubsystem::FindLastOrderOfOrg` | **ja** |
| Einsatzregel | `UMilCommandSubsystem::DescribeROE` | **ja** |
| Laufende Taktik („überschlagend angreifen: Teil A springt") | `UMilTacticSubsystem::DescribeOperation` | **ja** |
| **Taktisches Profil** (Aggressivität, Deckungspriorität …) | — | **fehlt**, kommt mit UT-M1 |

**Ergebnis:** Bis auf Erschöpfung und das taktische Profil liegt alles vor. Das Panel ist überwiegend eine
Frage der Darstellung, nicht der Simulation – es kann also vor der Einheitentaktik gebaut werden und bekommt
die beiden fehlenden Werte später dazu.

---

## 3. Aufbau

```
┌─ Einheitenpanel (links, ca. 300 px breit) ──────┐
│  [Zeichen]  1. Zug / 2. Kompanie                │   Kopf
│             Mechanisiert · Blau · Erfahren      │
├─────────────────────────────────────────────────┤
│  Stärke      ████████████░░░░   28 / 36         │   Stärke
│              5 verwundet · 3 gefallen           │
│  Fahrzeuge   3 / 4 einsatzbereit                │
├─────────────────────────────────────────────────┤
│  Moral       █████████████░░░   0,78            │   Zustand
│  Unterdrück. ████░░░░░░░░░░░░   0,22            │
│  Erschöpfung ██████░░░░░░░░░░   0,35            │   (ab UT-M4)
│              liegend · 18 in Deckung            │
├─────────────────────────────────────────────────┤
│  Munition    ███████░░░░░░░░░   44 %            │   Versorgung
│              12 Handgranaten · 2 Panzerfäuste   │
│  Treibstoff  ██████████░░░░░░   61 %            │
│  Versorgung  knapp                              │
├─────────────────────────────────────────────────┤
│  Auftrag     Angreifen → Höhe 212 (2:14)        │   Auftrag
│  Taktik      überschlagend: Teil A springt      │
│  Feuer       Feuer frei                         │
└─────────────────────────────────────────────────┘
```

**Regeln für die Darstellung**

- **Balken plus Zahl.** Ein Balken allein ist nicht ablesbar, eine Zahl allein nicht auf einen Blick erfassbar.
- **Farbe nur als Warnung.** Grundfarbe neutral; gelb ab einer Warnschwelle, rot ab einer kritischen Schwelle
  (Munition unter 25 %, Moral unter der Bruchschwelle, Stärke unter 50 %). Keine Farbe ohne Bedeutung.
- **Leere Abschnitte verschwinden.** Eine Infanteriegruppe ohne Fahrzeuge zeigt keine Treibstoffzeile.
- **Platzhalter-Optik** wie die übrige Oberfläche (Slate, ohne eigene Gestaltung). Eine gestaltete Oberfläche
  ist ein eigenes Thema (Phase 8).

---

## 4. Mehrfachauswahl und Ebenen

Das ist der Punkt, an dem ein solches Panel üblicherweise unbrauchbar wird: Wer 200 Soldaten auswählt, bekommt
Mittelwerte, die nichts mehr sagen. Deshalb:

- **Ein Verband vollständig ausgewählt** → sein Name, seine Werte. Der Normalfall.
- **Mehrere Verbände** → Kopf zeigt „3 Verbände", die Werte sind über alle gemittelt bzw. summiert; darunter
  eine **Zeile je Verband** mit Name, Stärke und dem schlechtesten Wert (Moral, Munition oder Erschöpfung),
  damit sichtbar bleibt, wer von ihnen in Not ist. Klick auf eine Zeile wählt diesen Verband allein.
- **Einzelne Soldaten ohne Verband** → nur Stärke, Munition, Zustand; kein Auftrag, keine Taktik.
- Summen (Stärke, Verluste, Fahrzeuge, Handgranaten) werden **addiert**, Anteile (Moral, Unterdrückung,
  Munition, Erschöpfung) **über die handlungsfähigen Soldaten gemittelt** – nicht über alle, sonst zieht ein
  Gefallener den Schnitt.

---

## 5. Architektur

- **Keine Spiellogik im Widget.** Das Panel (`SMilUnitPanel`) liest ausschließlich. Die Werte sammelt eine
  Funktion im Spielmodul, nicht das Widget: `AMilPlayerController::ComputeSelectionStats()` liefert ein
  `FMilSelectionStats` mit allem, was oben steht. Damit ist der Inhalt **ohne Oberfläche testbar** – genau wie
  bei den Menüs, wo der Test den Ablauf prüft und nicht die Widgets.
- **Takt statt Frame.** Über eine große Auswahl zu laufen, kostet. Die Werte werden deshalb **einmal je Sekunde**
  (20 Simulationsschritte) neu berechnet und zwischengespeichert; dazwischen zeigt das Panel den letzten
  Stand. Ändert sich die Auswahl, wird sofort neu gerechnet. Das entspricht dem Takt der anderen gebündelten
  Systeme (Deckung 1 Hz, Taktik 0,25 s).
- **Ein Durchlauf über die Auswahl**, der alles zugleich sammelt – nicht sechs Durchläufe für sechs Werte.
- **Das Panel liegt links**, das Gliederungspanel bleibt rechts, die Befehlsleiste unten. Es ist wie die
  anderen Panels für Klicks durchlässig, außer auf sich selbst.
- Erweiterbar: Die beiden fehlenden Werte (Erschöpfung, taktisches Profil) kommen als Felder in
  `FMilSelectionStats` dazu, sobald es sie gibt. Das Panel zeigt eine Zeile nur, wenn der Wert vorliegt.

---

## 6. Meilensteine

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| **UP-M1 Werte sammeln** | `FMilSelectionStats` und `ComputeSelectionStats()` mit Stärke, Verlusten, Moral, Unterdrückung, Munition, Handgranaten, Zusatzwaffe, Haltung, Deckung, Fahrzeugen, Treibstoff, Versorgung, Auftrag, Taktik, Einsatzregel, Erfahrung; Zwischenspeicher im 0,25-s-Takt | Test ohne Oberfläche: bekannte Lage erzeugen, Werte prüfen (Verluste stimmen, Mittel nur über Handlungsfähige, leere Auswahl liefert nichts) |
| **UP-M2 Panel** | `SMilUnitPanel` links: Kopf, Stärke, Zustand, Versorgung, Auftrag; Balken mit Zahl, Warnfarben, leere Abschnitte weg | Sichttest Benutzer |
| **UP-M3 Mehrfachauswahl** | Zeile je Verband mit Stärke und schlechtestem Wert, Klick wählt den Verband | Test: Summen und Mittel bei gemischter Auswahl; Sichttest |
| **UP-M4 Abschluss** | Erschöpfung und taktisches Profil nachziehen (sobald UT-M1/UT-M4 stehen), Lastfall mit großer Auswahl, Doku | Lastfall im Budget (Panel kostet unter 0,2 ms je Aktualisierung bei 500 ausgewählten Soldaten) |

### Umgesetzt (2026-10-26)

| Datei | Inhalt |
|---|---|
| `Source/MilSimGame/Public/MilSelectionStats.h` | `FMilSelectionStats` und `FMilSelectionOrgRow` – alles, was das Panel zeigt |
| `Source/MilSimGame/Private/MilPlayerController.cpp` | `ComputeSelectionStats()` (ein Durchlauf über die Auswahl) und `GetSelectionStats()` (Zwischenspeicher, 1 s, sofort neu bei geänderter Auswahl) |
| `Source/MilSimGame/Private/SMilUnitPanel.h/.cpp` | das Panel links: Kopf, Stärke, Zustand, Versorgung, Auftrag, Verbandszeilen |
| `Source/MilSimTests/Private/MilUnitPanelTests.cpp` | `MilSim.Game.Integration.SelectionStats` |

Das Panel zeichnet sich nur neu, wenn sich am Stand etwas geändert hat (Prüfsumme über die angezeigten Werte) –
sonst liefe es in jedem Frame durch den Aufbau, obwohl die Zahlen nur einmal je Sekunde neu sind.

**Beim Testen aufgefallen:** Fallen zwei von neun Soldaten aus, sinkt die mittlere Moral der *Überlebenden* von
1,00 auf 0,44. Das ist kein Fehler der Mittelwertbildung, sondern `FMilMoraleParams::CasualtyMoraleLoss` – der
Ausfall eines Kameraden im Umkreis kostet Moral. Der Test rechnet den Mittelwert deshalb selbst nach, statt mit
einer geschätzten Schranke zu arbeiten.

UP-M1 bis UP-M3 hängen **nicht** an der Einheitentaktik und können sofort gebaut werden. UP-M4 wartet auf sie.

---

## 7. Entscheidungen des Benutzers (2026-10-26)

1. **Immer der Verband.** Es gibt keinen eigenen Modus für einzelne Soldaten. Wer einen Soldaten anklickt,
   sieht die Werte seines Verbandes; eine Auswahl ohne vollständigen Verband wird als Summe der gewählten
   Soldaten gezeigt.
2. **Takt: eine Sekunde** statt 0,25 s. Die Werte ändern sich langsam genug, und das Panel kostet damit noch
   weniger. Bei einer Änderung der Auswahl wird sofort neu gerechnet, damit kein alter Stand stehen bleibt.
3. **Mehrfachauswahl** wie in §4 beschrieben: Zeile je Verband mit Stärke und schlechtestem Wert.
4. **Stärkeverlauf später** – nicht in diesem Kapitel.
5. Panel per Taste ein- und ausblendbar, Standard an (nicht eigens entschieden, bleibt beim Vorschlag).
