# CONCEPT_COMBAT.md – Kapitel KA: Kampf in der Tiefe

Stand: 2026-11-05. **Block KA-A freigegeben** (Benutzer, 2026-11-04: „deine Vorschlaege nehmen, fang mit KA-A an").
Damit gelten die Vorschlaege aus §8 als entschieden; §8 haelt sie als getroffene Entscheidungen fest.
KA-B und KA-C bleiben Konzept ohne Freigabe.

Auftrag des Benutzers vom 2026-11-04: „1 und dann 3, 6, mache konzept" – aus der vorgelegten Liste der offenen
Kampfpunkte. Damit umfasst dieses Kapitel drei Blöcke:

| Block | Punkt der Liste | Inhalt |
|---|---|---|
| **KA-A** | 1 | Deckung und Gefahr in drei Dimensionen – Gebäude, Geschosse, Höhenlagen, Teildeckung |
| **KA-B** | 3 | Gefechts-KI bewertet nach Kampfwert statt nach Kopfzahl |
| **KA-C** | 6 | Waffenwirkung im Detail – Batteriesalve, Vorhalt, Flugabwehr, Fallkurve, Räumen, Brand |

Reihenfolge wie beauftragt: **A, dann B, dann C.** B setzt A voraus (eine KI, die Deckung bewerten soll, braucht
erst einen Deckungsbegriff, der im Gebäude gilt); C ist davon unabhängig und steht deshalb am Ende.

---

## 1. Ziel

Seit Kapitel S laufen die Soldaten wirklich durch Häuser, stehen an Fenstern, haben Schussfelder und einen
Schutzfaktor je Geschoss. Das **Gefecht** nimmt davon bisher kaum etwas auf: Deckung entsteht nur an
Hindernissen im Freien, die Gefahrenkarte ist flach, und auf die Trefferwahrscheinlichkeit wirkt Deckung
überhaupt nicht. Ziel des Kapitels ist, dass der Kampf dieselbe Welt benutzt, die der Spieler sieht – Wand,
Fensterbrüstung, Geschoss, Dach und Hang –, dass die Führungs-KI Stärke daran messen kann, und dass die
Waffenwirkung in den Punkten nachzieht, die bisher ausdrücklich als Platzhalter geführt werden.

---

## 2. KA-A: Bestand (aus dem Code belegt, im Spiel noch nicht gemessen)

| Was | Wo | Befund |
|---|---|---|
| Deckungspunkte entstehen nur an `AStaticMeshActor` | `MilCoverSubsystem.cpp`, `GeneratePoints` (`TActorIterator<AStaticMeshActor>`) | **Gebäude liefern keinen einzigen Deckungspunkt.** `AMilStructureActor` erbt von `AActor` und zeichnet über Instanzen (`PartSets`), nicht über einen `AStaticMeshActor` – der Iterator sieht es nicht |
| Punkte liegen 1 m vor der **Bounding Box** | ebd., `Offset = 100.f`, vier Seiten der `FBox` | Auch wo ein Haus gefunden würde: Deckung nur außen rundherum, rechteckig, ohne Vorsprünge und Mauern |
| Höhe nur zwei Stufen aus der Box | ebd., `Size.Z >= 160.f ? High : Low` | Fensterbrüstung, Sandsack und Grabenkante sind alle „niedrig" |
| Punkte sind 2D | `MilCover.h`, `FMilCoverPoint{Location, ProtectDirection, Height}` | Kein Geschoss, kein Bezug zu einem Bauwerk oder Platz |
| Auswahl nach 2D-Abstand | `MilSim::Cover::ChooseCover` | Ein Punkt im 2. OG des Nachbarhauses gilt als so erreichbar wie einer 10 m weiter auf der Straße |
| Gefahrenkarte flach | `FMilThreatMap`, `TMap<FIntPoint, float>` | Wer im 3. OG steht, trägt dieselbe Bedrohung wie der auf der Straße davor; Feuer von oben gibt es als Begriff nicht |
| Deckung wirkt **nicht** auf Treffer | `MilCombatSubsystem.cpp:768–792`: Streuung aus Haltung, Moral, Erfahrung, Erschöpfung, Bewegung, Verwundung; Treffer dann über `HasLineOfSight` (Auge → 60 % Körperhöhe) und Zylinderschnitt | **Teildeckung gibt es nicht.** Wer hinter einer 1-m-Mauer kniet, ist entweder vollständig verdeckt oder vollständig beschießbar |
| Deckung wirkt heute auf | Moral/Unterdrückung (`MilMoraleSubsystem.cpp:94`), Granatenwahl (`MilCombatSubsystem.cpp:1823`), Nebenwaffen (`MilCombatSecondary.cpp:158`), Panel (`MilPlayerController.cpp:1991`) | also nur als Schalter „in Deckung ja/nein" |
| Vorhanden und ungenutzt für Deckung | `FMilStructureSlot{Offset, Yaw, Floor, Kind, FireArc}`, `MilFloorProtectionFactor`, `UMilEngineeringSubsystem::IsInFireArc` | Plätze, Schussfelder und Geschoss-Schutz liegen fertig vor – der Deckungsteil des Kampfes benutzt sie nicht |

**Das ist der Kern:** Nicht die Bewertung der Deckung ist zu grob, sondern es gibt im Gebäude gar keine. Was
heute im Haus schützt, ist allein die Wand als Sichthindernis im Strahltest.

**Nachtrag 2026-11-05 (genauer Befund).** Es gibt einen zweiten Weg, auf dem Deckungspunkte entstehen, den §2
zuerst nicht nannte: `UMilEngineeringSubsystem::RegisterStructure` legt Punkte aus den Plätzen an und übergibt
sie mit `AddPoints`. Dieser Weg war aber ausdrücklich auf Feldbefestigungen beschränkt –
`Definition.Floors > 0 ? TConstArrayView<FMilStructureSlot>() : Definition.Slots`: Ein Sandsackstand bekam
seine Punkte, **jedes Gebäude mit Geschossen bekam eine leere Liste**, weil `FMilCoverPoint` kein Geschoss
kannte. Das Ergebnis im Spiel ist dasselbe wie oben beschrieben, der Grund liegt nur eine Ebene höher.

## 3. KA-A: Aufbau

**1. Deckungspunkt erweitern** (`MilCover.h`, rein und testbar):

```
FMilCoverPoint
  FVector Location          wie heute
  FVector ProtectDirection  wie heute
  EMilCoverHeight Height    drei Stufen statt zwei: Prone, Low, High
  int32 Floor               neu: Geschoss (0 = Erdgeschoss/Gelände)
  float Exposure            neu: Anteil des Körpers, der frei bleibt (0 = voll gedeckt, 1 = offen)
  float FireArc             neu: Schussfeld des Platzes um ProtectDirection (0 = frei)
  int32 StructureIndex      neu: Bauwerk, zu dem der Punkt gehört (INDEX_NONE = Gelände)
```

**2. Gebäude als Deckungsquelle.** Beim Erzeugen laufen die Bauwerke mit: Jeder `FMilStructureSlot` wird zu
einem Deckungspunkt – Fenster und Tür mit `Exposure` aus der Brüstungshöhe und dem Schussfeld des Platzes,
Innenplätze als volle Deckung ohne Schussfeld, Keller als beste Deckung, Dach als erhöhte Stellung ohne
Deckung. Dazu die **Außenwände als Linien** statt als Bounding Box: Die Wandstücke des Bauteilsatzes liegen
als `MilSim::Parts::FPart` vor, mit Mitte, Größe und Drehung – daraus entstehen Punkte entlang der echten
Wand, auch an Vorsprüngen und Innenhöfen.

**3. Teildeckung im Kampf.** Der Schuss bekommt einen Deckungsfaktor des **Ziels**: Steht das Ziel an einem
Punkt, dessen Schutzrichtung gegen den Schützen wirkt, zählt nur noch der freie Anteil (`Exposure`) als
Trefferfläche – umgesetzt am Zylinder (die geschützte Höhe wird abgeschnitten), nicht als zweiter
Zufallswurf, damit es mit der bestehenden Ballistik zusammenpasst und reproduzierbar bleibt. Wirkung: Ein
Schütze am Fenster ist schwer zu treffen, solange er in seinem Sektor bleibt; von der Flanke her nicht.

**4. Gefahrenkarte in die Höhe.** `FMilThreatMap` von `FIntPoint` auf Zelle + **Höhenband** (`FIntVector`,
Band etwa 3 m, also ein Geschoss). Bedrohung wird dort eingetragen, wo der Gegner steht, und auf benachbarte
Bänder nur so weit verteilt, wie er dorthin wirken kann. Damit entsteht „Feuer von oben" ohne eigenen
Begriff: Ein Gegner auf dem Dach bedroht Straße **und** Geschosse, einer im Keller fast nichts.

**5. Auswahl der Deckung mit Weg statt Luftlinie.** `ChooseCover` bewertet zusätzlich: Geschosswechsel kostet
(Treppe), Punkte im eigenen Bauwerk sind günstiger als im Nachbarhaus, erhöhte Stellungen mit Schussfeld auf
die Bedrohung werden bevorzugt, wenn der Verband angreift, und Keller, wenn Steilfeuer liegt.

**6. Stellungsbewertung für Aufträge** (Übergang zu KA-B): eine reine Funktion, die einem Ort einen Wert gibt
– Deckungsanteil, Schussfeld in eine Richtung, Erhöhung, Fluchtweg. Das ist, was die KI in KA-B braucht und
was die Taktik-Aufträge (Stellung beziehen, Verteidigen) heute nach Abstand entscheiden.

## 4. KA-B: Bestand und Aufbau

**Bestand.** `MilSim::OrgAI::DecideCommand` (D-M7) und `Decide` (P4-M8) rechnen mit **Kopfzahlen**:
`FMilCommandAIPerception{ActiveUnits, InitialUnits, Enemies[].Count}`, Entscheidung über
`AttackStrengthRatio` (Standard 2,0) und `WithdrawLossFraction`. Bewaffnung, Panzerung, Munition, Moral,
Erfahrung, Erschöpfung, Deckung und Gelände gehen nicht ein – ein Panzerzug und ein Mörsertrupp sind gleich
stark, solange sie gleich viele Köpfe haben. Verzögern wählt die Führungs-KI nur bei Schwäche, Beobachten
nie; verbandsübergreifende Koordination gibt es nicht; Luftunterstützung fordert die KI nicht an
(`docs/CONCEPT_AIR.md` §11).

**Aufbau.**

1. **Kampfwert als reine Funktion** (`MilSim::Combat::Value`, Core): je Einheit aus Waffe (Reichweite,
   Durchschlag, Feuerrate), Fahrzeug (Panzerung, Waffenstation), Munitionsanteil, Moral, Erfahrung,
   Erschöpfung; je Verband die Summe, zusätzlich gewichtet mit Deckungsanteil und Erhöhung aus §3.6.
   Datengetrieben: die Gewichte stehen in einem Data Asset, nicht im Code.
2. **Lagebild statt Kopfzahl:** `FMilCommandAIPerception` trägt den Kampfwert beider Seiten, dazu Munitions-
   und Moralstand, Deckungslage und Geländevorteil. `AttackStrengthRatio` bleibt, bezieht sich aber auf
   Kampfwerte.
3. **Verzögern und Beobachten als eigene Wahl:** Verzögern bei Überlegenheit des Gegners und Raum im Rücken,
   Beobachten bei unklarer Lage (wenig erkannt, Aufklärung unterwegs) statt blindem Vorgehen.
4. **Koordination zwischen Verbänden:** Nachbarverbände desselben übergeordneten Verbandes teilen ihre
   Entscheidung (Art und Ziel) über den Verbandsknoten; wer angreift, bekommt vom Nachbarn Niederhalten statt
   eines zweiten Angriffs auf dasselbe Ziel. Ohne eigenen Suchlauf – die Zuordnung steht im
   Organisationsmodell.
5. **Luftunterstützung und Steilfeuer in derselben Entscheidung:** Die Anforderung (E-M10) hängt heute an
   Gegnerzahl und Entfernung; künftig am Kampfwertverhältnis und daran, ob das Ziel in Deckung liegt – gegen
   Deckung hilft Steilfeuer, nicht mehr Gewehrfeuer.

## 5. KA-C: Bestand und Aufbau

Die sechs Punkte sind als Platzhalter dokumentiert (`docs/STATUS.md` §8, §8b, §8h):

| # | Bestand | Aufbau |
|---|---|---|
| C1 **Batteriesalve** | ein Rohr je Mörsertrupp, Feueranforderung wirkt je Waffe | Feuerauftrag an die **Batterie**: alle verfügbaren Rohre des Verbandes, Streuung je Rohr, Salve mit Zeitversatz, Wirkungsschießen nach dem Einschießen |
| C2 **Vorhalt** | Panzerfaust und Lenkflugkörper zielen auf die aktuelle Position | Vorhaltepunkt aus Zielgeschwindigkeit und Flugzeit (für Flugabwehr gibt es die Rechnung schon – auf Boden- und Fahrzeugziele ausweiten) |
| C3 **Flugabwehr** | wirkt nur gegen Hubschrauber | auch gegen Flächenflugzeuge und Drohnen (A-M12 brachte die Zielgröße, nicht die Zielwahl) |
| C4 **Fallkurve** | leichte Geschosse fliegen gerade (`MilBallistics`), nur schwere haben eine Bahn (`MilBallisticShell`) | eine gemeinsame Bahn mit Fall ab einer Mindestentfernung; auf kurze Distanz bleibt es die gerade Linie (Kosten) |
| C5 **Räumen Raum für Raum** | abstrakt: Platz wird vergeben, Raum gilt nach Zeit als geräumt | Räumen als Ablauf je Raum: Tür, Eintritt, Feuerkampf im Raum, Sicherung; Verluste auf beiden Seiten, Handgranate vor dem Eintritt |
| C6 **Brand** | Entzündlichkeit vorhanden, keine Ausbreitung im Gebäude, kein Löschen | Ausbreitung über den Raumgraph (`Layout.Doors`) mit Wind, Rauch im Treppenhaus, Räume werden unbenutzbar; Löschen durch Pioniere |

**Umfang:** C1–C4 sind Rechnung und gut messbar, C5 und C6 greifen in Abläufe und Darstellung ein. Vorschlag:
C1–C4 in einem Meilenstein, C5 und C6 je einer; C6 zuletzt, weil es am wenigsten am Gefecht hängt.

---

## 6. Meilensteine

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| **KA-M1** Messgrundlage Deckung | Test, der zählt: Deckungspunkte je Gebäude, Anteil der Soldaten im Haus mit Deckung, Trefferquote hinter einer Mauer; heutige Werte als Ausgangszahlen | Zahlen vorher/nachher in diesem Dokument |
| **KA-M2** Deckung im Bauwerk | Plätze und Wandlinien als Deckungspunkte, `FMilCoverPoint` erweitert, drei Höhenstufen | Core-Test (Punkte je Grundriss), PIE: Haus besetzt, alle in Deckung |
| **KA-M3** Teildeckung im Treffer | `Exposure` wirkt auf die Trefferfläche, Schussfeld sperrt seitlich | Core-Test (Trefferfläche), Messung Trefferquote frontal/flankierend |
| **KA-M4** Gefahrenkarte mit Höhe | Höhenbänder, Feuer von oben, Keller geschützt | deterministischer Test, Lastfall Urban unverändert |
| **KA-M5** Deckungswahl und Stellungswert | Weg- statt Luftlinienbewertung, Stellungsbewertung als reine Funktion | Core-Test, PIE: Verband besetzt sinnvolle Geschosse |
| **KA-M6** Kampfwert | `MilSim::Combat::Value`, Lagebild, Angriffsschwelle auf Kampfwert | Core-Test (Panzerzug > Mörsertrupp), KI-Test: schwacher Verband greift nicht an |
| **KA-M7** Verzögern, Beobachten, Koordination | KI nutzt beide, Nachbarn teilen die Entscheidung, Anforderung gegen Deckung | Integrationstest zweier Verbände |
| **KA-M8** Waffenwirkung C1–C4 | Batteriesalve, Vorhalt, Flugabwehr, Fallkurve | je ein Core-Test, Lastfälle Fight/Combined/Armor im Budget |
| **KA-M9** Räumen Raum für Raum (C5) | Ablauf je Raum mit Verlusten | Integrationstest Haus, Urban im Budget |
| **KA-M10** Brand im Gebäude (C6) | Ausbreitung über den Raumgraph, Löschen | Core-Test, Sichttest |
| **KA-M11** Abschluss | Lastfälle, Doku, Tag `combat` | alle Lastfälle, `docs/PERFORMANCE.md` |

**Lastfälle:** Fight, Combined, Urban, Urban2, Armor. KA-A und KA-B greifen in die Zielwahl und die
KI-Entscheidung ein, also genau dort, wo Fight-p99 heute über dem Budget liegt (8,6–8,9 ms, Ziel ≤ 8). Die
Messung dieses Werts wird in KA-M1 mit aufgenommen – wenn die Zielsuche ohnehin angefasst wird, ist das der
richtige Zeitpunkt.

## 7. Risiken

- **Zahl der Deckungspunkte.** Ein Haus mit 32 Räumen und 42 Türen bringt leicht 80 Plätze; eine Ortschaft
  mit 28 Gebäuden entsprechend viele Punkte. Das Punktraster (`FMilSpatialGrid`, Zelle 20 m) trägt das, die
  Erzeugung muss aber je Bauwerk laufen und nicht über alle Punkte neu – dieselbe quadratische Falle wie
  zweimal im Pioniersystem.
- **Teildeckung kann das Gefecht einfrieren:** Wenn beide Seiten in Deckung liegen und keiner mehr trifft,
  dauert das Gefecht unbegrenzt. Die Gegenmittel sind vorhanden (Steilfeuer, Niederhalten, Umfassung), müssen
  in KA-B aber wirklich gewählt werden – deshalb hängen KA-M3 und KA-M7 zusammen.
- **Reproduzierbarkeit:** Alles Neue bleibt reine Funktion in `MilSimCore`, Entscheidungen in fester
  Reihenfolge nach Id.

## 8. Entscheidungen (getroffen 2026-11-04)

Der Benutzer hat alle Vorschläge übernommen. Sie stehen hier als Entscheidung, nicht mehr als Frage.

1. **Teildeckung als Trefferfläche**, nicht als Faktor – der geschützte Teil des Zylinders wird abgeschnitten,
   damit zählt die Geometrie und nicht ein zweiter Zufallswurf. *Umgesetzt in KA-M3.*
2. **Höhenband der Gefahrenkarte 3 m** (ein Geschoss), nicht 10 m – sonst hilft es im Häuserkampf nicht.
   *Umgesetzt in KA-M4.*
3. **Räumen (C5) mit Verlusten im Raum: ja**, ohne Animation, Ergebnis als Meldung. Steht für KA-M9 an.
4. **Reihenfolge innerhalb KA-C:** C1–C4 zusammen, dann C5, dann C6.
5. **Fight-p99 mitnehmen: ja**, in KA-M1 messen und in KA-M8 nachmessen, nicht als eigener Punkt.

Dazu kamen zwei Entscheidungen aus dem Strategiekapitel, die hier wirken: die Reihenfolge
**KA-A → KA-B → ST → KA-C** (ST-M5 braucht den Kampfwert aus KA-M6) und die Lagekarte ohne eigene Pause.

---

## 9. Stand der Umsetzung: KA-A (2026-11-05)

Freigegeben am 2026-11-04, Block KA-A (Meilensteine KA-M1 bis KA-M5). Noch nicht committet, kein Sichttest.

### Was jetzt im Code steht

| Meilenstein | Umsetzung | Ort |
|---|---|---|
| **KA-M1** | Messtests mit Zahlen (unten), Trefferquoten frontal/gedeckt, Punkte je Gebäudetyp | `Source/MilSimTests/Private/MilCombatCoverTests.cpp` |
| **KA-M2** | `FMilCoverPoint` um `Floor`, `Exposure`, `FireArc`, `StructureIndex` erweitert, `EMilCoverHeight` um `Prone`; Plätze **aller** Geschosse und die Außenwände als Deckungsquelle | `MilCover.h`, neu `MilCoverBuild.h/.cpp`, `MilEngineeringSubsystem.cpp` |
| **KA-M3** | `Exposure` wirkt als Trefferfläche: `IntersectVerticalCylinder` schneidet den gedeckten Teil unten ab, `FindFirstUnitHit` nimmt die freien Anteile je Einheit; Schussfeld sperrt seitlich; Zielpunkt wandert in den sichtbaren Teil | `MilBallistics.h/.cpp`, `MilCover.cpp`, `MilCombatSubsystem.cpp` |
| **KA-M4** | Gefahrenkarte auf `FIntVector` mit Höhenband 3 m; Wirkung nach oben und unten verschieden gewichtet | `MilCover.h/.cpp` |
| **KA-M5** | `ChooseCover` rechnet Wegkosten (Treppe, eigenes Bauwerk, Güte der Deckung, Angriff, Steilfeuer) statt Luftlinie; `PositionValue` als reine Stellungsbewertung | `MilCover.h/.cpp`, `MilCoverSubsystem.cpp` |

### Zahlen (KA-M1, Nachweis)

**Deckungspunkte je Gebäudetyp** – vorher **0** für jedes Gebäude mit Geschossen, jetzt:

| Gebäude | Geschosse | Punkte | davon Obergeschoss | an der Wand | mit Schussfeld |
|---|---|---|---|---|---|
| Wohnhaus | 2 | 41 | 12 | 18 | 17 |
| Schule | 3 | 114 | 36 | 60 | 38 |
| Plattenbau | 6 | 156 | 79 | 62 | 72 |
| Kirchturm | 6 | 44 | 27 | 12 | 24 |
| Halle | 1 | 104 | 0 | 90 | 6 |
| Sandsackstellung | 0 | 9 | 0 | 6 | 0 |

Zusammen 468 Punkte aus sechs Typen. Der Wert liegt in der Größenordnung, die §7 als Risiko benannt hat:
Eine Ortschaft mit 28 Gebäuden kommt auf einige Tausend Punkte. Deshalb werden die Punkte jetzt **gesammelt**
und das Punktraster höchstens einmal je Schritt neu gebaut – vorher baute `AddPoints` es je Bauwerk neu, was
beim Registrieren einer ganzen Ortschaft quadratisch gewesen wäre (dieselbe Falle wie zweimal im
Pioniersystem).

**Trefferquote auf 100 m** (2000 Schüsse, 1 Grad Streuung, Körper 180 cm):

| Lage | Trefferquote |
|---|---|
| frei stehend (wie bisher immer) | 29,6 % |
| am Fenster, frontal durch die Öffnung (`Exposure` 0,35) | 18,8 % |
| hinter einer Mauer, nur die Krone frei (`Exposure` 0,10) | 9,0 % |
| geschützt, aber außerhalb des Schussfeldes | 0 % (die Wand deckt ganz) |
| von der Flanke oder von hinten | wie frei stehend |

**Bedrohung über Höhenbänder** – ein Schütze im 5. Band (etwa 15 m hoch, Dach eines Plattenbaus) erzeugt:
auf der Straße 0,40, in seiner eigenen Höhe 1,00, zwei Bänder über ihm 0,25, tief darunter 0,00. Feuer von
oben wirkt also weit nach unten, von unten nach oben kaum – aus einem Fenster sieht man steil nach oben nicht.

**Stellungswert** gegen eine Bedrohung im Osten: Fensterplatz im 2. OG 0,78, offenes Dach 0,60, Innenraum 0,58,
Mauer auf der Straße 0,75.

### Was die Tests unterwegs gefunden haben

Die Deckungswahl führte zunächst **den ganzen Verband in den Keller**: Dort ist die Deckung am besten, und
`ChooseCover` bewertete nur Deckung, nicht Wirkung. Jetzt kostet ein Platz, von dem aus niemand wirken kann
(Innenraum, Keller), das Zweieinhalbfache – es sei denn, Steilfeuer liegt; dann ist genau das richtig.
Die Steilfeuer-Strafe musste außerdem **additiv** werden (Zuschlag in Wegkosten je Geschoss): Als Faktor
blieb der Soldat im Obergeschoss, weil die Deckung dort einen Meter neben ihm stand und Faktoren auf kurze
Wege kaum wirken.

Ob Steilfeuer liegt, erfährt die Deckung jetzt über `UMilCombatSubsystem::OnExplosion`: Das Deckungssystem
merkt sich Einschläge 8 s lang in 30 m Umkreis. Der Zuhörer wird erst im Lauf gesetzt, nicht als Abhängigkeit
– das Kampfsystem hängt beim Start umgekehrt von der Deckung ab.

### Platzhalter, bewusst

Die Zahlen für `Exposure` je Platzart (Fenster 0,35, Tür 0,55, Dach 0,90, offene Stellung 0,30, Wand 0,10)
stehen als benannte Konstanten in `MilCoverBuild.h`. Sie sind geschätzt, nicht gemessen; mit KA-M6 wandern sie
mit den Gewichten des Kampfwerts in ein Data Asset.

Kein Gebäude des Katalogs hat heute **Kellerplätze** (`EMilSlotKind::Basement` kommt im Generator nicht vor) –
die Keller-Regeln in `ChooseCover` sind also getestet, aber im Spiel noch ohne Wirkung. Das ist beim
Gebäudegenerator nachzuziehen, nicht in diesem Kapitel.

### Lastfälle (gemessen 2026-11-05)

| Lastfall | Ziel | Gemessen (5 040 Soldaten) |
|---|---|---|
| Fight | 5,4 / 8 ms | 6,74 / 12,04 ms – über dem Ziel |
| Combined | 6 / 12 ms | 6,94 / 13,70 ms – über dem Ziel |
| Armor | 8 / 12 ms | 8,84 / 13,26 ms – über dem Ziel |
| Urban | 8 / 12 ms | 4,89 / 8,21 ms ✓ |
| Urban2 | 8 / 12 ms | 6,13 / 10,25 ms ✓ |

**KA-A kostet davon nichts.** Der Abschnitt `Cover` liegt bei 0,045–0,071 ms (vorher 0,051–0,053) und ein
Lauf mit abgeschalteter Teildeckung (`MilSim.Combat.PartialCover 0`, neu) ergibt dieselben Werte
(6,82 / 11,08 gegen 6,74 / 12,04 – innerhalb der Streuung zweier Läufe). Dieselbe Verschlechterung von etwa
1 ms zeigt sich aber in **allen** Lastfällen, auch in Idle (+0,8 ms) und Move (+0,9 ms), wo kein Gefecht und
keine Deckungssuche läuft. Das ist ein eigener Befund – Einzelheiten und Vergleichstabelle in
`docs/PERFORMANCE.md`, Abschnitt „Block KA-A".

### Offen in KA-A

- **Sichttest:** Haus besetzen und prüfen, dass die Besatzung an Fenstern steht und nicht mehr im Freien um das
  Haus herum Deckung sucht (`MilSim.Debug.ShowCover 1` zeichnet die Punkte: blau hoch, grün niedrig, gelb liegend).
- Die drei Lastfälle über dem Ziel: Ursache liegt außerhalb dieses Kapitels (siehe oben), eigene Untersuchung nötig.

## 10. Stand der Umsetzung: KA-B (2026-11-05)

Block KA-B ist umgesetzt: **KA-M6** (Kampfwert, Lagebild, Angriffsschwelle) und **KA-M7** (Verzögern,
Beobachten, Koordination, Feueranforderung gegen Deckung).

### Was jetzt im Code steht

- **Kampfwert als reine Funktion** – `Source/MilSimCore/Public|Private/MilCombatValue.*`:
  `MilSim::Combat::Value` je Soldat und je Fahrzeug, `GroupValue` je Verband (Summe plus Lagezuschlag aus
  Deckungs- und Erhöhungsanteil), `EstimateValue` für die Gegnerschätzung aus Kontaktzahlen. Alle Gewichte in
  `FMilCombatValueWeights`, entweder als Data Asset (`UMilCombatValueDefinition`) oder in
  `UMilSimSettings::CombatValue`. **Normierung: ein handlungsfähiger Standardschütze = 1,0** – damit behalten
  `AttackStrengthRatio` (2,0) und `AttackRatio` (2,0) ihre bisherige Bedeutung, und zwei gleichartige
  Schützentrupps verhalten sich wie vor KA-M6.
- **Lagebild statt Kopfzahl** – `FMilOrgAIPerception::OwnValue/EnemyValue`, `FMilCommandAIPerception::OwnValue`,
  `FMilEnemyGroup::Value` mit `StrengthOrCount()`. `MilSim::OrgAI::Decide` und `DecideCommand` rechnen mit
  diesen Werten; sind sie null (Tests, Szenarien ohne Werte), gilt unverändert die Kopfzahl.
- **Werte aus dem Simulationszustand** – `UMilOrgAISubsystem::ComputeOwnValue`: Waffe je Soldat aus
  `FindWeaponStats`, Moral, Erfahrung (`1/Dispersion`), Erschöpfung, Munitionsanteil der Logistik, Deckungs-
  und Erhöhungsanteil aus dem Deckungssystem (KA-A); je Fahrzeug die stärkste Waffenstation und die mittlere
  Panzerung. Gegnerseite geschätzt aus Soldaten- und Fahrzeugkontakten.
- **Verzögern** (`EMilOrgAIState::Delay`): Der Gegner ist nach Kampfwert um mindestens `DelayStrengthRatio`
  (1,5) überlegen **und** es bleibt Raum im Rücken – dann Stellungsfolge nach hinten mit der Taktik
  *Verzögern* statt stehender Verteidigung. Den Raum im Rücken prüft das Spielmodul mit einer
  Navmesh-Projektion des Punktes `OwnCentroid + Away * DelayDistance`; ohne erreichbaren Punkt (Ufer, Sperre,
  Kartenrand) bleibt es beim Gefecht aus der Stellung.
- **Beobachten** (`EMilOrgAIState::Observe`): Bedrohung aus der Gefahrenkarte bekannt, aber nichts erkannt
  (`KnownEnemies == 0 && NearbyContacts == 0`) – dann liegend beobachten mit der Taktik *Beobachten* auf den
  Bedrohungsschwerpunkt, statt wie vorher blind dorthin vorzugehen. Sobald Kontakte erkannt sind, gilt das
  bisherige Verhalten (Unterstützung bzw. Gefecht).
- **Koordination** (`EMilOrgAIState::Suppress`): `UMilOrgAISubsystem` merkt sich je Verband den Anspruch auf
  ein Angriffsziel (`FAttackClaim{Faction, Target}`). Greift ein Nachbarverband derselben Fraktion ein Ziel
  näher als `SameTargetDistance` (80 m) an, hält dieser Verband nieder statt ein zweites Mal anzugreifen.
  Keine zusätzliche Suche: ein Durchgang über die Ansprüche je Entscheidung.
- **Feueranforderung gegen Deckung** – `ShouldRequestFireSupport`: Liegt mindestens
  `FireSupportCoverFraction` (0,5) der erkannten Gegner in Deckung, oder ist der Gegner nach Kampfwert
  überlegen, genügt die **halbe** Mindestzahl. Den Deckungsanteil liefert
  `UMilCoverSubsystem::IsInCover` über die erkannten Gegnereinheiten.

### Zahlen (KA-M6/KA-M7, Nachweis)

| Größe | Wert |
|---|---|
| Kampfwert Standardschütze (Normierung) | 1,00 |
| Mörserbedienung / Panzerabwehrschütze | 1,61 / 2,64 |
| Kampfpanzer / Lastwagen | 18,23 / 0,02 |
| Zwölf Köpfe: Panzerzug (4 Panzer) gegen Mörsertrupp | 84,9 gegen 19,3 |
| Verzögern: Standort (0,0), Gegner (200 m), Stellung dahinter | −60 m (= `DelayDistance`) |

Vorher waren Panzerzug und Mörsertrupp bei gleicher Kopfzahl gleich stark (12 gegen 12).

### Tests

- `MilSim.Core.CombatValue.Basics` – Normierung, Panzerzug > Mörsertrupp, Zustand (Munition, Unterdrückung,
  Erschöpfung, gebrochene Moral), Fahrzeugschaden, Lagezuschlag, Gegnerschätzung.
- `MilSim.Core.CombatValue.Decisions` – ohne Werte Verhalten wie vor KA-M6; mit Werten kein Angriff gegen
  Panzer; Schwerpunkt der Führungs-KI nach Kampfwert statt nach Kopfzahl.
- `MilSim.Core.OrgAI.Delay` – Verzögern bei Überlegenheit des Gegners mit Raum im Rücken, Verteidigen ohne
  Raum, Gefecht bei nur leichter Überlegenheit, Angriff bei eigener Überlegenheit, Übergang Verzögern → Angriff.
- `MilSim.Core.OrgAI.Observe` – Beobachten bei unklarer Lage, Unterstützung bei erkannten Kontakten, altes
  Verhalten ohne `bCanObserve`, Übergang Beobachten → Gefecht.
- `MilSim.Core.OrgAI.Coordination` – Niederhalten bei gleichem Ziel des Nachbarn, eigener Angriff bei
  anderem Ziel, altes Verhalten ohne `bCoordinateWithNeighbours`.
- `MilSim.Core.OrgAI.FireSupportCover` – halbe Mindestzahl gegen Deckung und gegen Überlegenheit, voller
  Schwellwert bei einem Viertel Deckung, keine Anforderung unter `FireSupportMinDistance`.

### Platzhalter, bewusst

- Alle Gewichte des Kampfwerts sind Platzhalter (Bezugsgewehr 21 000 Schaden/min, 300 m, 5 mm Durchschlag;
  Fahrzeuggrundwert 4,0; Bezugspanzerung 100 mm). Sie sind auf Plausibilität geprüft, nicht gebalanciert.
- Die Gegnerschätzung nimmt je erkanntem Soldaten 1,0 und je erkanntem Fahrzeug 5,0 an – die KI kann
  Bewaffnung und Panzerung des Gegners nicht einsehen.
- Der Raum im Rücken ist eine Navmesh-Projektion, keine Prüfung des eigenen Gefechtsstreifens.
- Koordiniert wird über die Fraktion und den Zielabstand, nicht über den Verbandsknoten im
  Organisationsmodell: die Verbands-KI entscheidet heute nur für oberste Verbände (`GetRootOrgs`), Geschwister
  unter einem gemeinsamen Elternknoten gibt es dort nicht. Sobald die KI auch untergeordnete Verbände führt,
  ist der Elternknoten die genauere Zuordnung.

### Notwendiger Editor-Schritt

`DA_OrgAI_Default` (`/Game/MilSim/Data/AI/`) kennt zwei neue Felder, die wie `AttackTactic` und
`DefendTactic` von Hand gesetzt werden müssen, sonst bleiben Verzögern und Beobachten aus:

1. `DA_OrgAI_Default` öffnen.
2. `AI|Tactics` → **DelayTactic** auf `MilSim.Tactic.Delay` setzen.
3. `AI|Tactics` → **ObserveTactic** auf `MilSim.Tactic.Observe` setzen.
4. Speichern.

Die zugehörigen Taktik-Assets (`DA_Tactic_Delay`, `DA_Tactic_Observe`) sind vorhanden und in
`Config/DefaultGame.ini` eingetragen.

### Lastfälle (gemessen 2026-11-05, nach KA-B)

| Lastfall | Ziel (Mittel / p99) | nach KA-A | nach KA-B |
|---|---|---|---|
| Fight | 5,4 / 8 ms | 6,74 / 12,04 | **6,65 / 10,45** |
| Combined | 6 / 12 ms | 6,94 / 13,70 | **7,02 / 13,43** |
| Armor | 8 / 12 ms | 8,84 / 13,26 | **9,04 / 12,44** |
| Brigade | 10 / 15 ms | – | **7,42 / 13,45** ✓ |
| Urban | 8 / 12 ms | 4,89 / 8,21 | **5,04 / 8,10** ✓ |
| Urban2 | 8 / 12 ms | 6,13 / 10,25 | **6,08 / 9,68** ✓ |

KA-B kostet nichts Messbares (Unterschiede in der Streuung zweier Läufe): der Kampfwert wird einmal je
Verband und Entscheidung gerechnet, nicht je Schritt; die Navmesh-Prüfung für den Raum im Rücken nur bei
Kontakt. Die drei Überschreitungen bestehen seit KA-A und haben eine andere Ursache
(`docs/PERFORMANCE.md`, Grundlast seit Mitte Oktober +1 ms).

### Offen in KA-B

- **Sichttest:** zwei Nachbarverbände gegen dasselbe Ziel – einer greift an, einer hält nieder; ein
  unterlegener Verband weicht hinhaltend zurück statt zu brechen.
- Luftunterstützung fordert die KI weiterhin nicht an (`docs/CONCEPT_AIR.md` §11) – nicht Teil von KA-B.

---

## 11. Stand der Umsetzung: KA-C (Waffenwirkung)

Freigabe 2026-11-05 („ok, mache KA-C"). Reihenfolge nach §8.4: **C1-C4 zusammen (KA-M8)**, dann C5 (KA-M9),
dann C6 (KA-M10).

### KA-M8: Waffenwirkung C1 bis C4 (2026-11-05)

#### C1 Batteriesalve
`MilBattery.h/.cpp` (Core) mit `FMilBatteryParams` (Projekteinstellungen > Game > MilSim > Fire Support) und
der reinen Funktion `MilSim::Battery::PlanSalvo`. Eine Feueranforderung ging bisher an **ein** Rohr: Drei
Moersertrupps eines Zuges feuerten nur, wenn der Spieler dreimal anforderte, und jedes Rohr schoss sich
einzeln ein. Jetzt uebernimmt die **Batterie** den Auftrag:

- Das naechste freie Rohr schiesst sich ein (Auftrag + `SpotRounds`, Platzhalter 2 Schuss).
- Die uebrigen freien Rohre **desselben Elternverbandes** warten `SpotSeconds` (10 s) und fallen dann mit
  `SalvoSpacingSeconds` (0,6 s) Versatz ein - das Wirkungsschiessen.
- Deckel `MaxTubes` (6), damit nicht ein ganzes Artillerieregiment auf einen Klick feuert.
- Rohre, die schon in einem Auftrag stehen, werden nicht umgeworfen.

**Warum der Elternverband und nicht der eigene Trupp:** Ein Moersertrupp (`DA_Org_TeamMortar`) hat genau ein
Rohr - Fuehrer, Moerserschuetze, Ladeschuetze. Eine Feuerstellung entsteht erst aus den Geschwistertrupps
eines Zuges. Hat ein Rohr keinen Elternverband, bleibt es allein (altes Verhalten).

**Bewusste Vereinfachung:** Die wartenden Rohre starten mit der besten Streuung der Waffe (`MinAdjust`),
nicht mit dem Wert, den das einschiessende Rohr tatsaechlich erreicht hat - der steht beim Verteilen des
Auftrags noch nicht fest. Begruendung im Modell: Der Beobachter gibt die Korrektur an die Feuerstellung weiter.

Neu an `FMilFireMission`: `DelayLeft` (Wartezeit dieses Rohrs) und ein `InitialAdjust` an `Assign`.

#### C2 Vorhalt
`MilSim::Ballistics::LeadPoint` (Core, iterativ: Flugzeit aus der Entfernung, neue Zielposition aus der
Flugzeit, drei Durchgaenge) und `UMilCombatSubsystem::GetVehicleLeadPoint`. Vorher zielte **alles** auf die
aktuelle Position des Fahrzeugs. Jetzt an allen vier Stellen, an denen auf ein Fahrzeug gezielt wird:
Direktfeuer der Soldaten, Panzerfaust (Zusatzwaffe), Lenkflugkoerper (Start **und** Nachfuehrung) und
Waffenstation eines Fahrzeugs - jeweils mit der Geschossgeschwindigkeit dieser Waffe.

Gemessen (`MilSim.Core.WeaponEffect.Lead`): 1 km Entfernung, Ziel 15 m/s quer, Geschoss 900 m/s →
**16,67 m** Vorhalt; dasselbe Ziel mit einem Lenkflugkoerper (200 m/s) → **75,21 m**. Die Hoehenaenderung
eines steigenden Luftfahrzeugs bleibt unberuecksichtigt (waagerechter Vorhalt).

Der Vorhalt ist reine Rechnung und fuehrt **keine** neue Zufallsquelle ein; dass ein Schuss daneben geht,
bleibt Sache der Streuung.

#### C3 Flugabwehr
Neue Felder `bPreferAirTargets` / `bAirTargetsOnly` an `FMilWeaponStats`, ausgewertet in der Zielsuche der
**Soldaten**. Den Vorrang gab es seit A-M7 nur fuer Waffenstationen von Fahrzeugen
(`bPreferAir`/`bAirOnly` am Stationsdatensatz) - ein Schuetze mit tragbarem Flugabwehr-Flugkoerper nahm
die naechste Infanterie ins Visier und liess den Hubschrauber ueber sich hinwegfliegen. „Luftziele zuerst"
heisst: Die Soldatensuche wird uebersprungen, sobald ein erfassbares Luftziel in Wirkweite ist; eine Waffe
nur fuer Luftziele laesst Bodenziele immer liegen (auch Panzer).

Der Befund aus §5 („wirkt nur gegen Hubschrauber") war ueberholt: Die Zielsuche der Waffenstationen filtert
auf `bAirborne` und erfasst damit Drohnen und Flaechenflugzeuge seit A-M12 mit. Was fehlte, war der Vorrang
beim Soldaten.

Editor-Schritt (erledigt): `Scripts/Python/set_air_target_flags.py` setzt `DA_Weapon_Manpads` auf „nur
Luftziele" und `DA_Weapon_Shotgun` (Drohnenabwehr) auf „Luftziele zuerst". Die Werte stehen auch in
`create_counterdrone_content.py`, damit ein Neuaufbau sie mitbringt.

#### C4 Fallkurve
Auch die Kugel faellt. Bisher flog sie schnurgerade, waehrend nur schwere Munition (`MilSim::Shell`) eine
Bahn hatte. Jetzt wird dieselbe Bahn gerechnet: `MilSim::Shell::VelocityForSpeed` liefert beim Abschuss die
flache Loesung auf den Zielpunkt (also mit Erhoehung), und im Simulationsschritt zieht die Schwerkraft an
der Geschwindigkeit (`FMilProjectile::bBallistic`). Unterhalb von `ProjectileThresholdDistance` (200 m)
bleibt es der Sofortstrahl - dort ist der Fall bedeutungslos und die Bahn waere nur Rechenzeit.

Gemessen (`MilSim.Core.WeaponEffect.Drop`): Fall auf **600 m ohne Erhoehung 2,18 m**, auf 150 m 13,6 cm;
mit Erhoehung trifft die Bahn auf 0,17 m (die einzige Ungenauigkeit ist der 20-Hz-Schritt, innerhalb dessen
das Wegstueck eine Gerade bleibt - bei 900 m/s sind das 45 m, der Fall darin betraegt 1,2 mm).

### Zahlen und Nachweise (KA-M8)

| Test | Belegt |
|---|---|
| `MilSim.Core.Battery.Salvo` | Verteilung: ein Rohr unveraendert, drei Rohre = 3 x 4 + 2 Schuss, Wartezeiten 10 / 10,6 s, Deckel, abgeschaltet |
| `MilSim.Game.Integration.Battery` | Drei Moersertrupps an einem Zug: **14 Steilfeuerschuss aus 3 Rohren** auf eine Anforderung (vorher 4 aus einem), alle drei im Auftrag, zwei warten auf die Korrektur |
| `MilSim.Core.WeaponEffect.Lead` | Vorhalt 16,67 m (900 m/s) bzw. 75,21 m (200 m/s), Richtung, Reproduzierbarkeit, Grenzfaelle |
| `MilSim.Core.WeaponEffect.Drop` | Fall 2,18 m auf 600 m, Treffer mit Erhoehung, Erhoehung waechst mit der Entfernung |
| `MilSim.Game.Integration.AirTargetPriority` | Der Flugabwehrschuetze nimmt den Hubschrauber, **zwei** Kameraden bleiben auf der Infanterie |
| `MilSim.Game.Integration.BulletDrop` | **21 von 27 Schuss** treffen auf 600 m - mit falscher Erhoehung ginge jeder Schuss in den Boden |

Ein fremder Test musste angepasst werden, und das ist selbst ein Nachweis: `MilSim.Game.Integration.CounterDrone`
beendete seine Messschleife beim **ersten** Fahrzeugtreffer der blauen Seite - damals zwangslaeufig der
Flugkoerper. Seit dem Vorhalt treffen auch die Handwaffen des Trupps den vorbeifliegenden Hubschrauber:
**5 Fahrzeugtreffer fallen jetzt, bevor** der tragbare Flugkoerper ueberhaupt startet (er hat 4 Schuss/min,
also rund 15 s Zykluszeit). Die Schleife wartet nun auf Start **und** Treffer.

### Platzhalter und Grenzen (KA-M8)

- Alle Zahlen der Batterie (`SpotRounds`, `SpotSeconds`, `SalvoSpacingSeconds`, `MaxTubes`) sind Platzhalter
  in den Projekteinstellungen.
- Der Vorhalt rechnet waagerecht: Ein steigender oder sinkender Hubschrauber wird nicht in der Hoehe
  vorgehalten.
- Die Fallkurve gilt fuer Geschosse jenseits der Projektilschwelle. Unter 200 m bleibt der Sofortstrahl ohne
  Fall - auf diese Entfernung ist das richtig, es ist aber eine Grenze im Modell, keine physikalische.
- Der Luftwiderstand fehlt weiter: Die Kugel behaelt ihre waagerechte Geschwindigkeit. Fuer die Entfernungen
  des Gefechts ist das eine Naeherung zugunsten der Rechenzeit.

### Lastfaelle (gemessen 2026-11-05, nach KA-M8)

| Lastfall | Ziel | nach KA-B | nach KA-M8 | |
|---|---|---|---|---|
| Fight | 5,4 / 8 ms | 6,65 / 10,45 ms | **6,43 / 11,56 ms** | ueber dem Ziel (unveraendert) |
| Combined | 6 / 12 ms | 7,02 / 13,43 ms | **6,52 / 12,89 ms** | ueber dem Ziel (unveraendert) |
| Armor | 8 / 12 ms | 9,04 / 12,44 ms | **8,67 / 13,30 ms** | ueber dem Ziel (unveraendert) |

**KA-M8 kostet im Mittel nichts** (-0,2 bis -0,5 ms gegenueber KA-B, also innerhalb der Streuung). Der p99
schwankt bei Fight ueber die Laeufe zwischen 9,9 und 12,0 ms, auch ohne Aenderungen am Kampf; die drei
Ueberschreitungen bestehen seit KA-A und haben eine andere Ursache (§9, Grundlast seit Mitte Oktober).

Wichtig fuer die Beurteilung: Die **Trefferquoten bleiben gleich** - Fight 18,8 % → 18,3 %, Combined
12,6 % → 13,4 %, Armor 3,1 % → 3,1 %. Die Fallkurve verschlechtert das Direktfeuer also nicht (die
Erhoehung gleicht den Fall aus), und der Vorhalt zeigt sich dort nicht, weil in diesen Lastfaellen kaum
quer fahrende Fahrzeuge beschossen werden.


### KA-M9: C5 Räumen Raum für Raum (2026-11-05)

#### Bestand vor KA-M9 (nachgesehen, nicht vermutet)

Die Bestandsaufnahme in §5 war zu pessimistisch. Das Räumen Raum für Raum gibt es bereits seit **H2-M5**
(verfeinert in **S-M3**) in `UMilEngineeringSubsystem::StepRoomClearing`:

- Reihenfolge der Räume per Breitensuche vom Eingangsraum, der den Angreifern am nächsten liegt
  (`RoomOrder`, `RoomVia`).
- Aufstellung an der Tür bzw. am Treppenaufgang des nächsten Raumes.
- Handgranate vor dem Eintritt (höchstens zwei je Raum, Splitter auf Verteidiger **im Raum**).
- Nahkampfrunden alle `ClearRoundSeconds` (2 s) mit Engstelle: höchstens `ClearDoorAttackers` (3) bzw.
  `ClearStairAttackers` (2) gleichzeitig, Verteidiger stärker (`ClearDefenderFactor` 1,5; Treppe 2,5).
- Leere Räume kosten `ClearEmptyRoomSeconds` (1 s) Durchsuchen.

Es fehlten genau zwei Dinge, und die sind der Inhalt von KA-M9.

#### Feuerkampf beim Eintritt

`MilRoomFight.h/.cpp` (Core) mit `FMilRoomFightParams` (Projekteinstellungen > Game > MilSim > Combat) und
der reinen Funktion `MilSim::RoomFight::Exchange`. Bisher ging es von der Handgranate unmittelbar in den
**Nahkampf** – wer in einen besetzten Raum trat, wurde nicht beschossen. Jetzt gibt es einmal je Raum einen
Feuerwechsel, nach der Handgranate und vor der ersten Nahkampfrunde:

- Der **Verteidiger schießt zuerst** (er ist auf die Tür eingerichtet): je Verteidiger im Raum ein Schuss,
  reihum auf die Eintretenden, Chance `DefenderHitChance` (Platzhalter 0,45).
- Wer getroffen wurde, **erwidert nicht**. Die übrigen Eintretenden schießen mit `AttackerHitChance`
  (Platzhalter 0,25) – sie sehen den Raum erst.
- Im **Treppenhaus** gilt zusätzlich `StairDefenderFactor` (1,4): der Verteidiger oben sieht den Aufgang.
- Beide Seiten rechnen ihre Treffsicherheit aus der **Erfahrung** (`FMilExperienceFactors::Dispersion`,
  N-M2) ein; Schaden ist der Handwaffenschaden des Schützen, ohne Deckungsfaktor – im Raum steht man sich
  ohne Schutz gegenüber. Jeder Beschossene bekommt `Suppression` (0,6).
- Die Rechnung ist rein und deterministisch aus `FRandomStream` (Multiplayer-Grundsatz, reproduzierbar).

#### Sicherung geräumter Räume

Bisher zog der ganze Stoßtrupp als Klumpen weiter und ließ alles hinter sich offen. Jetzt bleibt je
geräumtem Raum **ein Soldat** zurück, solange mehr als `MinAssaultStrength` (Platzhalter 3) handlungsfähig
am Zugang stehen. Die Sicherungsposten stehen in der Raummitte, werden aus dem Stoßtrupp herausgefiltert
(`FClearTask::Securing`) und gehen nicht mit in den nächsten Raum. Fällt der Stoßtrupp durch Verluste unter
die Mindeststärke, **sammelt er die Posten wieder ein** (Log „Stoßtrupp zu schwach … rücken auf"). Ist das
Gebäude geräumt, besetzt der ganze Verband es wie bisher (`StartOccupy`).

#### Zahlen und Nachweise (KA-M9)

| Nachweis | Test | Ergebnis |
|---|---|---|
| Feuerwechsel rechnerisch | `MilSim.Core.RoomFight.Exchange` | Verteidiger zuerst, reihum; Getroffene erwidern nicht; Treppe teurer als Tür (gemessen über 200 Läufe); gleicher Zufallsstrom → gleiches Ergebnis |
| Feuerwechsel und Sicherung in der Welt | `MilSim.Game.Integration.RoomFight` (neu) | Trupp (4) verteidigt ein Wohnhaus, Gruppe (9) räumt **ohne Handgranaten**: 8 Räume in 21,1 s, bis zu **5 Sicherungsposten**, Feuerwechsel 2 Treffer auf den Stoßtrupp / 3 auf die Verteidiger, Blau 3 von 9 ausgefallen, Rot 0 von 4 übrig |
| altes Verhalten unverändert | `MilSim.Game.Integration.RoomClearing` | läuft weiter (7 Räume, Verteidiger fallen aus) |

Neue Abfragen für Test und Anzeige: `GetSecuringCount`, `GetClearingFireHitsTaken`,
`GetClearingFireHitsDealt`.

Der neue Test setzt den Angreifern bewusst **die Handgranaten auf 0**. Gegen einen schwachen Verteidiger
räumt die Handgranate den Raum, bevor es zum Eintritt kommt – dann gibt es richtigerweise keinen
Feuerwechsel. Ohne Handgranaten entscheidet er, und genau das soll der Test zeigen.

#### Platzhalter und Grenzen (KA-M9)

- Alle fünf Werte in `FMilRoomFightParams` sind **Platzhalter** (0,45 / 0,25 / 1,4 / 0,6 / 3).
- Der Feuerwechsel findet **einmal je Raum** statt, nicht laufend. Danach übernimmt der bestehende Nahkampf.
- Es gibt **keine Animation und keine Darstellung** des Schusswechsels; das Ergebnis steht im Log und in den
  Abfragen (Entscheidung §8: „ohne Animation, Ergebnis als Meldung").
- Die Sicherungsposten stehen nur da: Sie schießen nicht auf Nachrückende und bemerken keinen
  Gegenangriff im Rücken. Das wäre der nächste Schritt, wenn es gebraucht wird.
- Der Treppenfaktor unterscheidet nicht zwischen Auf- und Abstieg.

### KA-M10: C6 Brand im Gebäude (2026-11-05)

#### Bestand vor KA-M10

Den Brand gibt es seit **H2-M6**: Ein Bauwerk hat eine Entzündlichkeit (`UMilStructureDefinition::Flammability`),
brennt mit einer Intensität 0..1, wächst, nimmt Schaden bis zum Einsturz, die Besatzung nimmt Schaden und
verlässt es ab `FireEvacuate` (0,3), eine Rauchwolke treibt mit dem Wind, und das Feuer greift mit dem Wind auf
**Nachbargebäude** über (`FireSpreadRange` 20 m). Es fehlte der Brand **im** Gebäude: Ein Haus brannte als
Ganzes, ein einzelner brennender Raum gab es nicht, und löschen konnte niemand.

#### Ausbreitung über den Raumgraph

`MilRoomFire.h/.cpp` (Core) mit `FMilRoomFireParams` (Projekteinstellungen > Game > MilSim > Combat) und der
reinen Funktion `MilSim::RoomFire::Step`. Ein Gebäude mit Grundriss hat jetzt **Feuer und Rauch je Raum**
(`FMilStructureState::RoomFire`, `RoomSmoke`); `Fire` des Gebäudes ist das **Mittel über die Räume** und steuert
weiter Darstellung, Schaden am Gebäude und das Übergreifen auf Nachbargebäude.

- `Ignite(Structure, Intensität, Raum)` zündet **einen Raum** an; ohne Raumangabe den Eingangsraum des
  Erdgeschosses. Bauwerke ohne Grundriss brennen unverändert als Ganzes.
- Je Schritt wächst das Feuer im Raum (`GrowthPerSecond` 0,06/s bei Entzündlichkeit 1) und erzeugt Rauch
  (`SmokePerSecond` 0,5/s bei Vollbrand).
- Es greift über Türen und Treppen (`FMilBuildingLayout::GetNeighbors`) auf Nachbarräume über:
  `SpreadChancePerSecond` 0,25/s bei Vollbrand, mit der Entzündlichkeit skaliert. **Feuer steigt**:
  `StairUpFactor` 2,0 nach oben, `StairDownFactor` 0,3 nach unten. In der Ebene wirkt der **Wind**
  (`WindFactor` 1,5 bei vollem Wind, Windrichtung in den Gebäuderahmen zurückgedreht).
- **Rauch im Treppenhaus:** Über jede Treppe steigt der Unterschied mit `StairSmokeRise` (0,8/s) nach oben –
  nach unten nicht. Ohne Feuer zieht Rauch mit `SmokeFadePerSecond` (0,15/s) ab.
- Entscheidungen laufen auf dem Stand **vor** dem Schritt, deterministisch aus `FRandomStream`.

#### Räume werden unbenutzbar

Ein Raum mit Feuer ab `BlockedFire` (0,3) oder Rauch ab `BlockedSmoke` (0,6) ist unbenutzbar. Das wirkt an drei
Stellen:

- `IsSlotUsable` gibt für Plätze in solchen Räumen `false` – sie werden beim Besetzen nicht vergeben und zählen
  nicht als Deckungspunkt.
- Die Besatzung leidet unter dem Feuer **in ihrem Raum** (nicht unter dem Mittel des Hauses) und räumt das
  Gebäude, wenn ihr Raum unbenutzbar wird. Vorher verließen beim Erreichen von 0,3 **alle** gleichzeitig das
  Haus, auch aus Räumen, in denen es nicht brannte.
- Das Räumen Raum für Raum (KA-M9) **lässt brennende Räume aus**: Der Stoßtrupp zählt sie als erledigt und
  rückt weiter (Log „Raum … brennt … übersprungen").

#### Löschen durch Pioniere

Neuer Befehl **`MilSim.Command.Extinguish` („Löschen")** auf dem Befehlsring, angeboten, sobald Pioniere dabei
sind und irgendwo ein Gebäude brennt. `StartExtinguish` sucht das brennende Gebäude am Ziel (sonst das nächste
brennende in 30 m), schickt die Pioniere zum nächsten Eingang und legt einen `FExtinguishTask` an.
`UpdateExtinguish` lässt alle, die am Gebäude oder darin sind, mit `ExtinguishPerSecond` (0,06/s je Pionier)
den **heißesten Raum** löschen; ist kein Raum mehr in Brand, endet der Auftrag und der Brand des Gebäudes ist
aus. Als Löschfähigkeit genügt eine der drei Pionierfähigkeiten (`Fortify`, `Obstacle`, `Breaching`) – ein
eigener Fähigkeitstag hätte in jedem Pionier-Data-Asset nachgetragen werden müssen (Editor-Schritt), und jede
Pionierausbildung kann einen Brand bekämpfen.

Daraus folgt eine Zahl, die man kennen muss: Ein Pionier nimmt 0,06/s, ein brennender Raum legt 0,06/s zu.
**Drei Pioniere beherrschen also bis zu drei brennende Räume** – ein entwickelter Brand ist für einen Trupp
verloren. Das ist beabsichtigt und im Test gemessen.

#### Zahlen und Nachweise (KA-M10)

| Nachweis | Test | Ergebnis |
|---|---|---|
| Ausbreitung, Wind, Rauch, Reproduzierbarkeit | `MilSim.Core.RoomFire.Spread` (neu) | Feuer wächst im Raum und erzeugt Rauch; Betonbau (Entzündlichkeit 0) bleibt auf einen Raum beschränkt; im Wohnhaus greift es über und steigt in die oberen Geschosse; Rauch steigt über die Treppe in den Raum darüber (ohne Feuer dort); mit dem Wind greift es weiter als dagegen (60 Läufe); gleicher Zufallsstrom → gleicher Brand |
| Brand in der Welt, Räumen der Räume, Löschen | `MilSim.Game.Integration.BuildingFire` (neu) | Gruppe (9) besetzt ein Wohnhaus, ein Raum des Erdgeschosses brennt: nach 60 s **6 von 12 Räumen** in Brand, Feuer in den oberen Geschossen, Räume unbenutzbar, **7 von 9** noch im Haus (die anderen haben ihren Raum geräumt). Zweites Haus, früher Brand: Pioniertrupp (3) 40 m entfernt → **nach 23,3 s aus** (davon ~20 s Anmarsch), Haus steht. Das erste Haus brennt unterdessen in 8 Räumen weiter |
| altes Verhalten unverändert | `MilSim.Game.Integration.Fire` | Scheune brennt, brennt aus, Nachbarscheune fängt im Wind Feuer, Betonbau nicht |

Neue Abfragen: `GetRoomFire`, `GetRoomSmoke`, `NumBurningRooms`, `IsRoomUsable`, `IsExtinguishing`,
`GetExtinguishWorkers`, `FireFightingAbilities`. Der Spielstand führt `RoomFire`/`RoomSmoke` mit (SL-M3).

#### Platzhalter und Grenzen (KA-M10)

- Alle elf Werte in `FMilRoomFireParams` sind **Platzhalter**.
- Die **Darstellung** ist unverändert der Platzhalter aus H2-M6: ein Flammenkörper über dem Dach, dessen Größe
  mit dem Brand des **ganzen** Gebäudes wächst. Welcher Raum brennt, ist im Spiel nicht zu sehen (nur im Log und
  über die Abfragen). Eine Darstellung je Raum – auch in der Schnittansicht – wäre der nächste Schritt.
- Rauch im Gebäude ist **keine Sichtsperre** für das Schießen: Er macht den Raum unbenutzbar, aber die
  Rauchwolke der Sichtsperre (`UMilSmokeSubsystem`) hängt weiter am ganzen Gebäude.
- Das Feuer greift **nicht** aus dem Fenster auf das Nachbargebäude über: Das Übergreifen zwischen Gebäuden
  bleibt die Rechnung aus H2-M6 über den Abstand der Grundrisse.
- Löschen ist eine Zahl je Pionier, kein Gerät: Wasser, Schläuche und Nachschub gibt es nicht.
- Die Pioniere gehen zum **nächsten Eingang** und löschen von dort; sie bewegen sich nicht Raum für Raum zum
  Brandherd und nehmen beim Löschen keinen Schaden.
- Verteidiger, die aus einem brennenden Raum räumen, verlassen das **ganze** Gebäude; sie suchen sich keinen
  freien Platz in einem kalten Raum.

### KA-M11: Abschluss von Block KA-C und Kapitel KA (2026-11-05)

#### Lastfälle

Fünf Lastfälle gemessen (5 032–5 056 Soldaten, 600 Schritte); vollständige Begründung und die Gegenproben in
`docs/PERFORMANCE.md`:

| Lastfall | Ziel | nach KA-B | nach KA-M8 | nach KA-C | |
|---|---|---|---|---|---|
| Fight | 5,4 / 8 ms | 6,65 / 10,45 | 6,43 / 11,56 | **7,21 / 12,52 ms** | über dem Ziel (unverändert) |
| Combined | 6 / 12 ms | 7,02 / 13,43 | 6,52 / 12,89 | **7,10 / 13,72 ms** | über dem Ziel (unverändert) |
| Urban | 8 / 12 ms | 5,04 / 8,10 | – | **5,07 / 8,77 ms** | ✓ |
| Urban2 | 8 / 12 ms | 6,08 / 9,68 | – | **6,26 / 9,87 ms** | ✓ |
| Armor | 8 / 12 ms | 9,04 / 12,44 | 8,67 / 13,30 | **9,47 / 14,06 ms** | über dem Ziel (unverändert) |

**Urban und Urban2 sind die beiden Fälle, in denen KA-M9 und KA-M10 überhaupt laufen** (begehbare Gebäude,
Räumen Raum für Raum, Brand) – sie steigen um 0,03 bzw. 0,18 ms. Das ist der Preis des Blocks: unter 0,2 ms.

Fight, Combined und Armor haben keine Gebäude und keinen Brand, liegen aber 0,6–0,8 ms über der Messung nach
KA-M8. Das ist Messstreuung, nicht neue Last: Fight dreimal hintereinander ergab **7,21 / 12,52 – 7,35 / 11,76
– 6,78 / 10,78 ms** (Streuung 0,57 ms im Mittel, 1,75 ms im p99); die Abschnittszeiten steigen gleichmäßig um
etwa 10 % über **alle** Abschnitte statt an einer Stelle; und Idle ist mit 3,34 / 4,79 gegen 3,23 / 4,67 ms
desselben Tages unverändert. Die drei Überschreitungen bestehen seit KA-A und haben die bekannte Ursache
(Grundlast seit Mitte Oktober um ~1 ms gestiegen, §9) – eigene Untersuchung außerhalb des Kapitels.

#### Was Kapitel KA gebracht hat

| Block | Meilensteine | Inhalt |
|---|---|---|
| KA-A | KA-M1 … KA-M5 | Deckungspunkte in Gebäuden (`MilCoverBuild`), Teildeckung als Trefferfläche, Gefahrenkarte mit Höhenbändern, Deckungswahl nach Wegkosten und Stellungsbewertung |
| KA-B | KA-M6, KA-M7 | Kampfwert statt Kopfzahl (`MilCombatValue`, Standardschütze = 1,0), Verzögern, Beobachten, Koordination der Nachbarverbände, Feueranforderung gegen Deckung |
| KA-C | KA-M8 … KA-M10 | Batteriesalve (`MilBattery`), Vorhalt (`MilSim::Ballistics::LeadPoint`), Flugabwehr gegen alle Luftziele, Fallkurve (`bBallistic`); Feuerkampf im Raum und Sicherung (`MilRoomFight`); Brand im Gebäude über den Raumgraph und Löschen (`MilRoomFire`, Befehl „Löschen") |

Neue Kerndateien des Kapitels: `MilCoverBuild`, `MilCombatValue`, `MilBattery`, `MilRoomFight`, `MilRoomFire` –
alle reine Rechnung in `MilSimCore`, deterministisch, ohne Welt testbar. Neue Tests: 14 (sechs in KA-A/KA-B,
sechs in KA-M8, je einer Kern- und Integrationstest in KA-M9 und KA-M10). Gesamttestlauf **349 Tests, 0 Fehler**.

#### Offen nach Kapitel KA

- **Sichttests des Benutzers** zu KA-A (Haus besetzen, `MilSim.Debug.ShowCover 1`), KA-B (zwei Nachbarverbände
  gegen dasselbe Ziel), KA-M9/KA-M10 (Räumen mit Verlusten, Brand im Haus, Befehl „Löschen").
- **Editor-Schritt aus KA-M7:** `DA_OrgAI_Default` braucht `DelayTactic = MilSim.Tactic.Delay` und
  `ObserveTactic = MilSim.Tactic.Observe`, sonst bleiben die beiden Zustände wirkungslos.
- **Grundlast seit Mitte Oktober (~1 ms)** – eigene Untersuchung, nicht Teil des Kapitels.
- Die Platzhalterwerte aller fünf neuen Parametersätze und die in §9 bis §11 genannten Grenzen (keine
  Darstellung je Raum beim Brand, Vorhalt nur waagerecht, Fallkurve erst ab 200 m, Feuerwechsel einmal je
  Raum, Sicherungsposten schießen nicht).

**Kapitel KA ist damit abgeschlossen** (Tag `combat`).
