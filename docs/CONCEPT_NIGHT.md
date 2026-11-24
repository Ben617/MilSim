# Kapitel NA – Nachtsicht, Wärme und Nachtkampf (Entwurf)

Stand 2026-11-24. **Freigegeben 2026-11-24** (Antworten in §8a). Vom Benutzer am 2026-11-24 aus Kapitel TA herausgelöst:
TA-M4 (Wärme) wandert hierher und bildet zusammen mit Nachtsicht und Nachtkampf ein eigenes Kapitel.

## 1. Ausgangslage (was es schon gibt)

| Bereich | Stand | Ort |
|---|---|---|
| Tageszeit und Wetter | Faktor auf alle Erkennungsreichweiten, nachts etwa halbe Sicht (UT-M5) | `MilSim::Perception::DaylightFactor`, `ConditionFactor` |
| Wärmebild | je Fahrzeug (Spalte `thermal`): nachts mindestens 0,85 der Tagessicht, durch Nebel besser (AU-M3) | `UMilVehicleDefinition::bThermalSight` |
| Leuchtkugel | Gegner im Umkreis gelten einige Sekunden als gesehen (E-M6) | `EMilSecondaryEffect::Flare`, `UMilCombatSubsystem::GetFlares` |
| Signatur, Tarnung, Wald, Stufen | Kapitel TA | `docs/CONCEPT_CAMOUFLAGE.md` |
| Szenenbild Nacht | Platzhalter (Mond fest auf 35°) | `UMilSceneLookSubsystem` |

**Lücken:**
- Soldaten haben kein Nachtsichtgerät; ein Soldat sieht nachts wie jeder andere.
- Es gibt keine Wärmesignatur: Ein kalter, abgestellter Panzer leuchtet im Wärmebild so hell wie ein fahrender.
- Mündungsfeuer und Leuchtspur verraten nachts nicht mehr als am Tag.
- Die Leuchtkugel erhellt nicht: Sie meldet Gegner, hebt aber nicht die Sicht aller Beobachter im Umkreis.
- Die KI und der Spieler haben kein Verhalten für die Nacht (Annäherung im Dunkeln, Lichtdisziplin).

## 2. Ziel

Die Nacht wird ein eigener Gefechtszustand. Wer bessere Nachtsicht hat, ist im Vorteil; wer feuert oder fährt,
verrät sich. Alles bleibt datengetrieben, ohne Sonderwerte je Nation im Kerncode.

## 3. Nachtsicht je Gerät

- **Gerätestufen als Daten**, zum Beispiel keine, Restlichtverstärker, Wärmebild der 1. bzw. 2. Generation. Jede
  Stufe hat ihren Nachtfaktor und ihren Wetterfaktor.
- **Soldaten:** eine Ausstattung je Soldatentyp (neue Spalte `night_device` in `Data/Real/soldiers.csv`), dazu
  Wärmebildvisiere für Panzerabwehr- und Scharfschützentrupps.
- **Fahrzeuge:** Die Spalte `thermal` wird zur Gerätestufe; der Wert „ja“ entspricht der heutigen Stufe.
- **Optik und Stufen** (TA-M5) wirken weiter: Mit Wärmebild wird nachts früher erkannt, mit Restlichtverstärker
  nur entdeckt.

## 4. Wärmesignatur (ehemals TA-M4)

- **Fahrzeuge** werden warm, solange der Motor läuft und sie fahren, und kühlen im Stand über einige Minuten ab.
  Wert je Fahrzeug, zum Beispiel `FMilVehicleState::Heat` (0 kalt bis 1 heiß).
- **Wirkung nur gegen Beobachter mit Wärmebild:** Ein warmes Ziel ist weiter zu sehen, ein kaltes kaum mehr als
  ohne Gerät.
- **Mehrspektral-Tarnnetz** senkt die Wärmesignatur zusätzlich. Ein gewöhnliches Netz hilft im Wärmebild nicht.
  Die Ausstattung steht in den Daten des Fahrzeugs.
- **Soldaten:** gleichbleibend warm, Stellung und Deckung mindern wie bisher.
- **Brände und Wracks** sind heiß; das blendet ein Wärmebild im Nahbereich (später, siehe §8).

## 5. Nachtkampf

- **Mündungsfeuer und Leuchtspur** verraten den Schützen nachts auf große Entfernung (Signatur „feuert“ nachts
  deutlich stärker als am Tag).
- **Leuchtkugel erhellt:** Im Umkreis gilt für alle Beobachter für einige Sekunden das Tageslicht. Das trifft
  beide Seiten.
- **Lichtdisziplin:** Fahrzeuge fahren nachts ohne Licht (Vorgabe). Ein Befehl „mit Licht“ erlaubt schnellere
  Fahrt, macht das Fahrzeug aber weithin sichtbar.
- **Bewegung nachts** ist ohne Gerät langsamer. Die Gangart sinkt, und die Formation wird enger.
- **KI:**
  - Angriff im Schutz der Dunkelheit, wenn die eigene Nachtsicht besser ist;
  - Leuchtkugeln anfordern, wenn Feind gehört, aber nicht gesehen wird;
  - Feuer halten, um sich nicht zu verraten (Feuerführung aus UT).

## 6. Darstellung

- Szenenbild Nacht verbessern (Mond nach Tageszeit, Sternhimmel; Platzhalter heute).
- **Ansicht „Nachtsicht“ bzw. „Wärmebild“** für den Spieler als Bildfilter, nur wenn die gewählte Einheit das
  Gerät hat. Nur Darstellung, keine Wirkung auf die Simulation.
- Leuchtkugel als Lichtquelle, die die Szene erhellt.

## 7. Meilensteine (Vorschlag)

| Nr. | Inhalt | Prüfung |
|---|---|---|
| **NA-M1** Geräte | Gerätestufen als Daten, Spalten `night_device` (Soldaten) und `thermal` als Stufe (Fahrzeuge), Faktor je Beobachter | Kerntest je Stufe; nachts sieht der Soldat mit Gerät weiter als ohne |
| **NA-M2** Wärme | Wärmesignatur der Fahrzeuge (warm nach Fahrt, kühlt im Stand), Mehrspektral-Tarnnetz (ehemals TA-M4) | Test: nachts mit Wärmebild sieht man das warme Fahrzeug weiter als das kalte |
| **NA-M3** Feuer verrät | Mündungsfeuer und Leuchtspur nachts, Leuchtkugel hebt die Sicht im Umkreis | Integrationstest: nachts wird der feuernde Schütze entdeckt, der schweigende nicht |
| **NA-M4** Licht und Bewegung | Lichtdisziplin, Befehl „mit Licht“, langsamere Bewegung ohne Gerät | Integrationstest Marsch bei Nacht |
| **NA-M5** KI bei Nacht | Annäherung im Dunkeln, Leuchtkugeln anfordern, Feuer halten | Integrationstest KI |
| **NA-M6** Darstellung | Szenenbild Nacht, Bildfilter Nachtsicht/Wärmebild, Leuchtkugel als Licht | Sichttest |
| **NA-M7** Abschluss | Lastfall „Night“ (Gefecht wie Fight bei Nacht), Dokumente, volle Testreihe | Budget wie Fight |

## 8. Offene Fragen an den Benutzer

1. **Gerätestufen:** Reichen drei Stufen (keine, Restlichtverstärker, Wärmebild), oder sollen die
   Wärmebildgenerationen unterschieden werden?
2. **Ausstattung der Soldaten:** Vorschlag: Alle Soldaten der drei Nationen haben einen Restlichtverstärker,
   Panzerabwehr und Scharfschützen ein Wärmebildvisier. Werte nach Quellen je Nation?
3. **Blendung** durch Brände, Wracks und Leuchtkugeln im Wärmebild: jetzt oder später?
4. **Bildfilter für den Spieler:** gewünscht, oder bleibt die Szene immer im normalen Bild?
5. **Reihenfolge:** Vorschlag NA-M1 bis NA-M3 zuerst, denn sie wirken sofort im Gefecht.

## 8a. Entscheidungen (2026-11-24)

1. **Drei Stufen:** keine, Restlichtverstärker, Wärmebild. Die Generationen kommen später als Reichweitenfaktor in den
   Daten, ohne neuen Code.
2. **Ausstattung:**
   - Alle Soldaten haben einen Restlichtverstärker.
   - Panzerabwehr- und Scharfschützentrupps haben ein Wärmebildvisier.
   - Fahrzeuge bekommen ihre Stufe aus den Daten.
   - Werte nach Quellen, sonst gekennzeichnete Schätzung.
3. **Blendung:** später.
4. **Bildfilter:** ja, als NA-M6 (nur Darstellung).
5. **Reihenfolge:** NA-M1 bis NA-M7 der Reihe nach.

## 9. Umsetzung

### NA-M1 Geräte (2026-11-24)
- **Gerätestufe** `EMilNightDevice` (keine, Restlichtverstärker, Wärmebild) in `FMilPerceptionParams::NightDevice`:
  - Vorgabe ist der Restlichtverstärker, also für alle Soldaten.
  - Wärmebild haben die Typvorlagen `DA_Unit_AntiTank`, `DA_Unit_ATGM` und `DA_Unit_Sniper`
    (`Scripts/Python/set_night_devices.py`). Die realen Soldaten erben das. Die neue Spalte `night_device` in
    `soldiers.csv` (`none`/`intensifier`/`thermal`) überschreibt die Vorlage.
- **Faktoren** (`DeviceConditionFactor`, PLATZHALTER), nachts bei klarem Wetter:

  | Stufe | Faktor | Wetter |
  |---|---|---|
  | ohne Gerät | 0,35 | voll |
  | Restlichtverstärker | 0,6 | Wetter voll |
  | Wärmebild | 0,85 | Nebel und Regen gemildert |

- **Stufen am Kontakt:** Mit Restlichtverstärker erkennt und identifiziert man nachts später, auf 0,7 der Reichweite
  (`NightOpticsFactor`).
- **Fahrzeuge:** `bThermalSight` (Spalte `thermal`) gilt als Wärmebild, sonst die Stufe der Definition. Aufgesessen
  zählt das bessere Gerät von Soldat und Fahrzeug.
- **Berichtigt:**
  - Die Zielwahl im Kampf rechnete ohne Tageszeit, nachts schoss man wie am Tag. Jetzt gilt dieselbe Sicht wie in
    der Wahrnehmung, auch für die Waffenstationen der Fahrzeuge.
  - Gegen Fahrzeuge galt in der Wahrnehmung immer das bloße Auge. Jetzt zählt das Gerät des Beobachters.
- **Test:** `MilSim.Core.Night.Devices`.

### NA-M2 Wärme (2026-11-24, ehemals TA-M4)
- **Wärmesignatur** `FMilVehicleState::Heat` (0 kalt bis 1 heiß, `StepHeat`; PLATZHALTER-Werte):
  - In Fahrt steigt sie in etwa 1 Minute.
  - Im Stand fällt sie in etwa 4 Minuten, mit laufendem Motor auf 0,25, sonst auf 0.
  - Sie wird im Spielstand gespeichert.
- **Wirkung nur gegen Wärmebild** (`GetVehicleVisibility(v, Device)`):
  - Die Signatur reicht von ×0,5 (kalt) bis ×1,3 (heiß) und ersetzt dort Staub und gewöhnliches Tarnnetz.
  - Netz und Zweige wirken nur ×0,85.
  - Das Mehrspektral-Netz (`UMilVehicleDefinition::bMultispectralCamo`) wirkt ×0,5. PLATZHALTER: Noch kein Fahrzeug
    hat es in den Daten.
  - Luft- und Seefahrzeuge gelten als heiß.
- **Test:** `MilSim.Core.Night.Heat`; volle Reihe 527 von 527 grün.

### NA-M3 Feuer verrät (2026-11-24)
- **Mündungsfeuer und Leuchtkugel heben die Dunkelheit auf, nicht das Wetter** (`RevealedCondition`).
  - Für ein feuerndes oder beleuchtetes Ziel gilt der bessere von Beobachterfaktor und reinem Wetterfaktor.
  - Das gilt in der Wahrnehmung und in der Zielwahl.
  - Die Leuchtkugel wirkt für beide Seiten (`IsIlluminated`, Radius der Leuchtkugel).
- **Test:** `MilSim.Game.Integration.NightFiring`. Nachts um 2 Uhr wird ein feuernder Schütze auf 400 m entdeckt,
  der schweigende Nachbar nicht.

### NA-M4 Licht und Bewegung (2026-11-24)
- **Lichtdisziplin:**
  - Fahrzeuge fahren ohne Licht (`FMilVehicleState::bLightsOn`, Vorgabe aus; wird gespeichert).
  - Befehl **„Licht an/aus“** (`MilSim.Command.Lights`, Fahrzeugleiste) schaltet die Auswahl um. Ist eines der
    Fahrzeuge dunkel, gehen bei allen die Lichter an.
  - Mit Licht fährt das Fahrzeug wie am Tag, ist aber weithin zu sehen: Die Dunkelheit ist aufgehoben, dazu ×1,5.
- **Bewegung bei Dunkelheit** (`NightSpeedFactor`, mit der Dämmerung gleitend; PLATZHALTER):
  - Soldaten ohne Gerät ×0,6, mit Gerät ×0,85.
  - Fahrzeuge ohne Licht nach dem Gerät des Fahrzeugs.
- **Nicht umgesetzt:** engere Formation bei Nacht.
- **Tests:**
  - `MilSim.Core.Night.Movement`;
  - `MilSim.Game.Integration.NightMarch`: In 30 s um 2 Uhr kommt ein Panzer ohne Licht 353 m weit, mit Licht 407 m.

### NA-M5 KI bei Nacht (2026-11-24)
- **Feuerdisziplin** (ab halber Dunkelheit):
  - Wer nicht selbst unter Feuer liegt (Unterdrückung < 0,05), eröffnet das Feuer nur bis 150 m.
  - Ausgenommen sind befohlene Ziele, das Verbandsziel und feuernde Gegner.
  - Gilt für die Zielwahl im Kampf (`NightHoldFireRange`).
- **Leuchtkugeln** (`UMilPerceptionSubsystem::UpdateNightFlares`):
  - Alle 2 s schießt je Seite ein Träger der Leuchtpistole auf einen gehörten, nicht gesehenen und noch nicht
    beleuchteten Kontakt in Reichweite (200 m).
  - Träger sind die Typvorlagen Schütze und Funker mit 4 Leuchtkugeln (`set_night_devices.py`); die realen Schützen
    und Funker erben das. Der Gruppenführer behält die Signalpistole.
- **Angriff im Schutz der Dunkelheit:**
  - Ist die mittlere Nachtsicht eines Verbandes besser als der Restlichtverstärker, sinkt die nötige Überlegenheit
    für den Angriff (`NightAttackRatioFactor`, höchstens um ein Drittel, nie unter 1:1).
  - Bei schlechterer Nachtsicht steigt sie.
- **Tests:** `MilSim.Game.Integration.NightFlare` (Tag 0, Nacht 2 Leuchtkugeln) und `MilSim.Core.Night.Movement`
  (Angriffsfaktor). Volle Reihe 531 von 531 grün.

