# Kapitel BR – Brücken (grafisch und logisch)

Stand: 2026-11-13. Auftrag des Benutzers: „die Logik der Brücken einbauen, grafisch und logisch“ (Kapitel 3 der Reihe
Landschaft → Stadtgenerierung → Brücken).

## 1 Ausgangslage

**Schon vorhanden**

- Brücke als Bauwerk mit Traglast (`BridgeLoadTons`, H-M5).
- Querung entlang der lokalen X-Achse:
  - Wegplanung über die günstigste tragfähige Brücke (`PlanViaBridge`, `PlanViaCrossing`).
  - Zu schwere Fahrzeuge halten vor der Brücke bzw. planen um.
- Furt (`bFord`).
- Brückenlegepanzer (A-M9).
- Zerstörung über Schaden (`DestroyStructure`). Eine zerstörte Brücke zählt nicht mehr als Querung.

**Befunde**

- **Eine einzige Brückenlänge:** Jede Straßenbrücke ist 24 m lang, die Flüsse der erzeugten Welten sind 8–40 m breit,
  und Ortsstraßen kreuzen sie schräg. Die Brücke reicht oft nicht von Ufer zu Ufer. Fahrzeuge stoßen hinter ihr auf
  Wasser und verwerfen ihren Weg (LongRoute 2026-11-13: Fahrzeug steht 397 m vor dem Ziel).
- **Falsche Höhe:**
  - Die Brücke steht auf der Geländehöhe ihrer Mitte, also auf der Flusssohle, und die Fahrbahn liegt im Wasser.
  - Das Straßenband folgt über dem Wasser dem Gelände hinab ins Bett. Seit Kapitel LA wird das Bett unter Brücken
    nicht mehr zugeschüttet.
- **Darstellung:** ein Modell in fester Größe, ohne Pfeiler. Eine zerstörte Brücke ist nicht als solche zu erkennen.
- **Bedienung:**
  - Kein eigener Befehl „Brücke sprengen“; das geht nur über allgemeinen Schaden.
  - Kein Wiederaufbau.
  - Die Traglast ist im Spiel nicht zu sehen.

## 2 Meilensteine

| Nr. | Inhalt |
|---|---|
| BR-M1 | **Brückenarten nach Spannweite:** Feldweg 16 m/16 t, Straße 24 m/30 t (bisher), lang 48 m/60 t, Strom 90 m/70 t. Der Generator misst die Wasserstrecke entlang der Straße und setzt die kürzeste passende Brücke mittig darauf. |
| BR-M2 | **Höhe:** Die Brücke liegt auf Uferhöhe (höheres Ende), das Straßenband läuft über die Fahrbahn statt ins Bett. |
| BR-M3 | **Grafik:** Modelle je Art (Balkenbrücke mit Pfeilern bis zur Sohle, Stahlfachwerk für lange Spannweiten, Holz für Feldwege) und ein Zustand „eingestürzt“ (Mittelteil fehlt, Trümmer im Wasser). |
| BR-M4 | **Logik:** Befehl „Brücke sprengen“ (Pioniere mit Sprengmitteln, Ladezeit, Einsturz; wer auf der Brücke steht, stürzt ab). Befehl „Brücke instand setzen“ (Pioniere, Baustoff, Zeit). Traglast und Zustand im Hinweis am Mauszeiger. Fahrzeuge planen bei einer gesprengten Brücke neu. |

## 3 Grundsätze

- Die Brücke bleibt **ein Bauwerk** (keine neue Simulationsart). Neue Arten sind Daten.
- Die Querung bleibt entlang der lokalen X-Achse, die Traglast wie bisher.
- Tests je Meilenstein. LongRoute muss wieder bestehen.

## 4 Stand (2026-11-13)

**BR-M1 Spannweite umgesetzt**
- `create_bridges_content.py` legt `DA_Terrain_BridgeShort/Long/River` an; dazu die Tags.
- Der Generator (`BridgeDefinitions`, Einstellung `GeneratorBridges`) geht jede Straße in 2-m-Schritten ab. Er misst
  jede Wasserstrecke entlang der Straße und setzt die kürzeste Brücke, die sie samt je 4 m Auflager überspannt,
  mittig darauf.
- Reicht keine, werden Brückenfelder aneinandergereiht (vorher ein Feld mittig, das kein Ufer erreichte).
- Eine Furt verhindert die Brücke nur, wenn sie die Querungsstelle wirklich abdeckt (vorher genügte eine Furt im
  Umkreis von 20–30 m).

**BR-M2 Höhe umgesetzt**
- `UMilWorldSubsystem` setzt Brücken auf das höhere Ende ihrer Querachse (Uferhöhe).
- Straßenbänder laufen im Grundriss einer Brücke über die Fahrbahn.
- Die Wassersperren sparen nur den gedrehten Grundriss plus 6 m aus (vorher ein achsparalleles Quadrat um den
  Umkreis: bei 90 m Brückenlänge 100 × 100 m offenes Wasser).

**Nebenbefunde aus LongRoute** (dichte Orte aus Kapitel OG)
- Die Grobplanung verteuert bebaute Zellen ohne Straße (höchstens ×2,5).
- Wegpunkte in Zellen mit Straße liegen auf der Straße; diese Punkte werden nicht ausgedünnt.
- Abkürzungen dürfen nicht durch Gebäude.
- Fahrzeuge verwerfen einen schon verfeinerten Weg beim Anstoßen nicht mehr sofort (Umwegprüfung wie beim Grobweg).
- Der Test wählt nur Strecken, die die Grobplanung verbinden kann, und keine Endpunkte im Sumpf.
- Ergebnis: Infanterie 0,8 m, Fahrzeuge 0 m in Gebäuden, beide am Ziel.

**BR-M3 Modelle umgesetzt**
- `Scripts/Blender/build_structures.py --bridges` baut alle Brückenarten und ihren eingestürzten Zustand und rendert
  eine Tafel (`Saved/Blender/Bruecken_*.png`). Konvention wie bisher: z = 0 ist die Fahrbahn, Querung entlang X,
  Pfeiler bei ±1/3 der Länge (drei Felder), 9 m tief (das Gelände verdeckt, was im Boden steckt).
  - Feldwegbrücke: Bohlenbelag auf Rundholzträgern, Pfahljoche mit Kreuzstreben, Radabweiser, Holzgeländer,
    Widerlager aus Bruchstein.
  - Straßenbrücke und lange Straßenbrücke: Betonplatte auf Längsträgern, Kappen mit Gehweg, Stahlgeländer, Wandpfeiler
    mit runden Köpfen, Widerlager mit Flügelwänden; die lange mit Leuchten.
  - Strombrücke: drei Stahlfachwerkfelder (Streben, Pfosten, Querriegel, Windverband) auf Strompfeilern mit Vorköpfen.
  - Eingestürzt (`collapsed`): Das Mittelfeld wird herausgeschnitten (`Prop.cut_middle`, Farben wandern als
    Flächenwert mit), die Bruchenden hängen schräg ins Wasser, Bewehrung ragt heraus, Trümmer auf der Sohle.
- `structures.csv` hat je Art eine Zeile `<Definition>_Destroyed`; `import_structure_models.py` trägt sie unter
  diesem Schlüssel in `DA_StructureModels` ein. `AMilStructureActor::FindModel(Suffix)` findet sie;
  `SetDestroyedVisual` zeigt das Modell statt des dunklen Quaders, Schadensstufen ändern es danach nicht mehr.

**BR-M4 Logik umgesetzt** (`UMilEngineeringSubsystem`)
- **Sprengen** (`StartDemolishBridge`, Befehl `MilSim.Command.DemolishBridge`): Soldaten mit Sprengausbildung
  (Demolition oder Breaching) zu Fuß gehen an das nähere Brückenende. Je angefangene 24 m Länge eine Ladung
  (`DemolitionCharges`, höchstens 6), je Ladung 20 Soldatensekunden; Sprengmittel aus der eigenen Sprengladung,
  sonst 10 kg aus Laderaum oder Depot. Danach Rückzug 40 m hinter das Brückenende und 10 s Zünder.
- **Einsturz** (`CollapseBridge`): Soldaten und Landfahrzeuge auf dem Grundriss ohne die Auflager (je 4 m) stürzen
  ab bzw. sind zerstört, dann `DestroyStructure`. Dort sperrt `AMilStructureActor::SetGapBlocked` bei jeder
  zerstörten Brücke die Lücke im Navmesh (Null-Bereich).
- **Instandsetzen** (`StartRepairBridge`, Befehl `MilSim.Command.RepairBridge`): Pioniere (Fortify/Obstacle/Breaching,
  wie beim Löschen) arbeiten am Brückenende: 40 Soldatensekunden je Meter (Pioniere mit Fortify zählen 2,5-fach) und
  1 Baumaterial je Meter, anteilig aus Laderaum/Depot. Der Fortschritt erscheint als Baustelle. Neue Arbeiter lösen
  die alten ab, der Fortschritt bleibt. Fertig: `RestoreStructure` (Lebenspunkte voll, Darstellung, Navmesh).
- **Neuplanung** (`UMilVehicleMovementSubsystem::ReplanAroundBridge`): Nach `OnStructureDestroyed` prüft die Bewegung
  bis zu 10 s lang einmal je Sekunde, welche Landfahrzeuge mit ihrem restlichen Weg über die Brücke fahren würden,
  und plant sie neu (andere tragfähige Querung oder um das Wasser herum).
- **Hinweis am Mauszeiger** (`DescribeBridgeAt`): Art, Länge, Traglast und Zustand, auch ohne Auswahl.
- **Befehlsleiste:** Sprengen erscheint, wenn eine intakte Brücke existiert und Sprengausbildung in der Auswahl ist;
  Instandsetzen, wenn eine gesprengte existiert und Pioniere ausgewählt sind.
- **Spielstand:** Gesprengte Brücken werden beim Laden eingestürzt gezeigt und gesperrt.
- **Test** `MilSim.Game.Integration.BridgeDemolition`: zwei Brücken über einen Wasserstreifen. Die Pioniergruppe
  sprengt A (Zünder läuft vorher), ein Trupp und ein Fahrzeug darauf stürzen ab, die Pioniere bleiben unverletzt,
  Sprengmittel ist verbraucht. Ein Fahrzeug mit Weg über A plant über B um. Danach setzt die Gruppe A mit 24
  Baumaterial aus ihrem Lkw instand; die Brücke trägt wieder.

**Einschränkungen**
- Laufende Sprengungen und Instandsetzungen werden nicht gespeichert.
- Die Gegner-KI sprengt keine Brücken (nur Sperren).
- Eine Brücke, die über Schaden zerstört wird (`DestroyStructure` ohne Sprengung), stürzt ohne Opfer auf der Fahrbahn
  ein; Darstellung, Navmesh-Sperre und Neuplanung sind dieselben wie bei der Sprengung.
- Sichttest der Modelle im Spiel offen (nur Blender-Vorschau geprüft).
