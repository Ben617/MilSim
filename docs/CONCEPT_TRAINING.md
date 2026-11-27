# Kapitel AU – Ausbildung: Handwerk und Körper (2026-11-25)

Vorgabe des Benutzers (2026-11-25): „mache Erfahrungsstufe und Trainingsstufe (eines auf Handwerksfähigkeiten –
Schießen, Bauen – und das andere auf Körperliche)“. Entscheidungen auf Rückfrage:

| Frage | Entscheidung |
|---|---|
| Aufteilung | **Drei Werte:** Erfahrung (Gefecht) bleibt; neu Handwerk und Körper. Treffsicherheit wandert von der Erfahrung ins Handwerk |
| Herkunft | **Vorgabe + Wachstum:** Ausgangsstufe aus Einheitentyp/Nation; Handwerk wächst durch Tun, Körper bleibt im Gefecht fest |
| Stufen | **Fünf je Wert** wie die Erfahrung; „Regulär“ = alle Faktoren 1,0 |

## 1. Die drei Werte

| Wert | Wirkt auf | Wächst durch |
|---|---|---|
| Erfahrung (seit N-M1) | Reaktion, Unterdrückung, Moralverlust, Wahrnehmung, Nahkampf | Treffer, Zeit unter Feuer, überstandene Gefechte, Nahkampfsiege |
| Handwerk (neu) | Streuung (Gewehr, Handgranate, Zusatzwaffe, Steilfeuer, Bordwaffe), Nachladen, Bautempo, Bereitmachen schwerer Waffen | Schüsse, Treffer, Sekunden Bauarbeit |
| Körper (neu) | Tempo zu Fuß, Zuwachs und Erholung der Erschöpfung, Nahkampfkraft | Fußmarsch, erschöpft schneller (seit Kapitel G, 2026-11-27; vorher fest) |

Die Streuung aller Erfahrungsstufen ist in den Daten jetzt 1,0. Der Faktor bleibt im Code und kann wieder genutzt
werden.

## 2. Stufen (PLATZHALTER-Werte, `Scripts/Python/create_training_content.py`)

**Handwerk** (Schwelle in Punkten; Streuung / Nachladen / Bauen / Bedienen):

| Stufe | Schwelle | Streuung | Nachladen | Bauen | Bedienen |
|---|---|---|---|---|---|
| Unausgebildet | 0 | 1,5 | 1,4 | 0,6 | 1,5 |
| Grundausbildung | 10 | 1,2 | 1,15 | 0,8 | 1,2 |
| Regulär | 30 | 1,0 | 1,0 | 1,0 | 1,0 |
| Gut ausgebildet | 80 | 0,85 | 0,9 | 1,2 | 0,85 |
| Elite | 200 | 0,7 | 0,8 | 1,4 | 0,7 |

Wachstum: 0,02 Punkte je Schuss, 0,3 je Treffer, 0,02 je Sekunde Bauarbeit. Ein regulärer Soldat braucht etwa
170 Treffer für die nächste Stufe; in einem Gefecht steigt kaum jemand auf.

**Körper** (Schwelle in Punkten seit Kapitel G; Tempo / Erschöpfung / Erholung / Nahkampf):

| Stufe | Schwelle | Tempo | Erschöpfung | Erholung | Nahkampf |
|---|---|---|---|---|---|
| Untrainiert | 0 | 0,85 | 1,5 | 0,7 | 0,8 |
| Grundfitness | 15 | 0,93 | 1,2 | 0,85 | 0,9 |
| Regulär | 40 | 1,0 | 1,0 | 1,0 | 1,0 |
| Gut trainiert | 100 | 1,05 | 0,8 | 1,2 | 1,1 |
| Elite | 250 | 1,1 | 0,6 | 1,4 | 1,25 |

Wachstum (Kapitel G): 1 Punkt je Kilometer zu Fuß, mal (1 + 2 × Erschöpfung 0..1) – erschöpft bis 3 Punkte je km.
Ein regulärer Soldat braucht 60 km gemütlich oder etwa 20 km am Limit bis „Gut trainiert“; in einem Gefecht steigt
kaum jemand auf. Auch gefahrene Soldaten sammeln nichts (sie bewegen sich nicht selbst).

**Ausgangsstufen** (Vorlagen und reale Soldaten nach Namen; PLATZHALTER):
- Scharfschützen: Handwerk Elite, Körper gut.
- Pioniere, Piloten und Führer: Handwerk gut.
- Alle übrigen: regulär.

Keine pauschalen Nationsunterschiede. Je Soldat überschreibbar mit den Spalten `craft_training` und
`physical_training` (0 bis 4) in `Data/Real/soldiers.csv`.

## 3. Technik

- Kern `MilTraining.h/.cpp`: `FMilCraftFactors`, `FMilPhysicalFactors`, Stufen, `UMilTrainingDefinition`,
  Speicherbaustein `FMilUnitTraining` (im Spielstand), `MilSim::Training::*`.
- Einheitenspeicher: Fragment `Training`. Definition: `StartCraftLevel`, `StartPhysicalLevel`. Einstellung
  `TrainingDefinition` (`DA_Training_Default`).
- `UMilUnitSubsystem`:
  - setzt die Stufen beim Erzeugen;
  - die Körperstufe wirkt über die Werte der Einheit (Tempo, Erschöpfungsraten); `SetPhysicalLevel` rechnet sie
    über das Verhältnis neu/alt um;
  - `AddCraftPoints` mit Ereignis `OnCraftLevelUp`; Namen für die Anzeige.
- Wirkstellen: Kampf, Zusatzwaffen, Nachladen per Befehl, Baustelle, Kampfwert der Führungs-KI, Raumkampf.
- Einheitenpanel: Zeilen „Handwerk“ und „Körper“.
- Tests: `MilSim.Core.Training.Levels`, `MilSim.Game.Integration.Training`.

## 4. Ausbildung im Menü (2026-11-26)

- **Felder:** `FMilScenarioForce::CraftLevel` und `PhysicalLevel` (−1 = Vorgabe der Einheitendefinition, sonst
  Index der Stufe). Sie werden mit der Aufstellung als JSON gespeichert; alte Aufstellungen behalten die Vorgabe.
- **Menü:** In der Liste der gewählten Kräfte gibt es zwei Schaltflächen je Kraft, sowohl in der Einheitenauswahl
  (`SMilForceSelect`) als auch im Gefechtsmenü (`SMilMainMenu`).
  - Beschriftung „Hw: …“ (Handwerk) und „Kp: …“ (Körper).
  - Ein Klick schaltet weiter: Vorgabe, Stufe 1 bis 5, wieder Vorgabe.
  - Die Stufennamen kommen aus `DA_Training_Default`.
- **Wirkung:** Beim Aufbau des Gefechts setzt `UMilScenarioSubsystem` die Stufen für alle Soldaten der Kraft (alle
  Ebenen darunter) über `UMilUnitSubsystem::SetCraftLevel`/`SetPhysicalLevel`.
- **Tests:** `MilSim.Game.Scenario.TrainingSetup` (Umlauf, Beschriftung, JSON) und
  `MilSim.Game.Integration.TrainingSetup` (gewählte Stufen bei allen Soldaten der Kraft, Gegenseite mit Vorgabe).

## 5. Kapitel G: Körper wächst (2026-11-27)

Vorgabe des Benutzers (2026-11-27, Auswahl zu „Erfahrung von Soldaten“): „Körper wächst“ und „Veteranen“.

- **Daten:** `FMilPhysicalLevel::Threshold`, `FMilPhysicalGain` (`PerFootKm`, `FatigueBonus`) an
  `UMilTrainingDefinition::PhysicalGain`, Punkte `FMilUnitTraining::PhysicalPoints` (im Spielstand; alte Stände
  beginnen bei 0 und steigen erst ab der nächsten Schwelle). Werte in `create_training_content.py` (PLATZHALTER).
- **Kern:** `MilSim::Training::PhysicalLevelForPoints`, `MarchPoints`; `SetPhysicalLevel` setzt die Punkte auf die
  Schwelle der Stufe (wie beim Handwerk).
- **Simulation:** im Erschöpfungsdurchgang von `UMilMovementSubsystem::SimulateStep` (kein eigener Durchlauf). Aufstiege
  werden gesammelt und nach der Schleife über `UMilUnitSubsystem::RaisePhysicalLevelFromPoints` angewandt: Werte über
  das Verhältnis neu/alt, Punkte bleiben, Ereignis `OnPhysicalLevelUp`, Logzeile.
- **Ergebnisse:** Lastfälle bitgleich (Fight 11 984 / 2 313), weil im Lastfall niemand eine Schwelle erreicht.
- **Tests:** `MilSim.Core.Training.PhysicalGrowth`, `MilSim.Game.Integration.PhysicalGrowth` (direkter Aufstieg und
  Aufstieg im Bewegungsschritt).
- **Veteranen** (gewachsene Stufen über die Weltkarte an den Verband zurück): Gefechtsseite gebaut mit der
  Gefechtsschnittstelle auf diesem Branch (`docs/CONCEPT_BATTLE_INTERFACE.md` §14). Die Anfrage setzt Handwerk und
  Körper je Verband (`CraftTraining`/`PhysicalTraining`), das Ergebnis meldet den Zuwachs (`CraftDelta`/
  `PhysicalDelta`). Offen ist die Seite der Weltkarte, also Felder füllen und Zuwachs anwenden.

## 6. Offen

- Werte sind PLATZHALTER.
- Körper sinkt nicht (Verwundung, lange Ruhe).
