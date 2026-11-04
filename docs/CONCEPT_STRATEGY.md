# CONCEPT_STRATEGY.md – Kapitel ST: Strategie und Lagekarte

Stand: 2026-11-04. **Konzept, keine Freigabe.** Entscheidungen in §9 (offen).

Vorgabe des Benutzers vom 2026-11-04 (wörtlich):

> „ziel ist es, dass der Angrifer die Angriffstarteigei o.ä. wählt, dann der verteidiger. die KI handelt nach
> ihrer Startegie, ändert sie aber angepasst. Zusätzlich sollte mit der Tste M eine kartenansicht im Vollbild
> kommen, in der man die taktischen symbole der eiheiten sieht und diese mit pfeilen anzeichen kann (Stellung,
> Angriff, verstärter angriff, sammel/bereitstaellungsräume), dass man damit siene aktionwn plananen kann"

Daraus zwei Teile, die zusammengehören: eine **Strategie je Seite**, die vor dem Gefecht gewählt wird und die
Handlungen der KI bestimmt, und eine **Lagekarte**, auf der der Spieler dasselbe für sich plant.

---

## 1. Ziel

Heute beginnt ein Gefecht ohne Absicht: Jede Seite bekommt im Menü höchstens „angreifen" oder „verteidigen"
(`EMilScenarioAIOrder`), und ab dem Start entscheidet jeder Verband für sich (`DecideCommand`, D-M7) nach
Kontakt und Kopfzahl. Es gibt keinen Plan, der die Verbände verbindet, keine Schwerpunktbildung, keine
Reserve – und für den Spieler kein Mittel, seine eigene Absicht zu notieren, bevor er sie ausführt.

Nach diesem Kapitel gilt: **Vor** dem Gefecht wählt der Angreifer seine Angriffsstrategie, danach der
Verteidiger seine Abwehrstrategie. Die Strategie erzeugt Führungsmittel (Streifen, Ziele, Linien,
Bereitstellungsräume) und Aufträge; die KI handelt danach, beurteilt die Lage fortlaufend und **wechselt die
Strategie**, wenn sie nicht mehr aufgeht. Der Spieler sieht und plant dasselbe auf einer Vollbildkarte, die
mit **M** aufgeht.

---

## 2. Bestand

Ungewöhnlich viel liegt bereits vor; das Kapitel verbindet vorhandene Teile, statt neue zu bauen.

| Baustein | Wo | Stand |
|---|---|---|
| Führungsmittel als Daten | `FMilControlMeasure` mit `PhaseLine`, `Boundary` (Streifen mit Breite), `Objective`, `Assembly`, `Rally`; dazu `Contains`, `SignedSide`, `LanePoint`, `Outline` | fertig (D-M1), gespeichert (`SaveGame`) |
| Setzen durch den Spieler | `AMilPlayerController` schaltet eine Art scharf, Klicks in die 3D-Welt setzen Punkte (`DrawPoints`, `DrawSize`) | fertig, **nur in der 3D-Ansicht** |
| Taktische Zeichen | `AMilHUD::DrawTacticalSymbols` mit `UMilReportSubsystem::CollectSymbols`, Ebene nach Kamerahöhe (Zug/Kompanie/Bataillon), Gattung, Stärke in Prozent | fertig (D-M6), **nur in der 3D-Ansicht** |
| Minimap | `UMilMinimapSubsystem` (Oberflächentextur, Hindernisse), `MilSim::Minimap::MakeLayout`, Kamerarahmen | fertig, Ecke des Bildschirms, kein Zoom, nicht ausblendbar |
| Führungs-KI | `MilSim::OrgAI::DecideCommand` → `EMilCommandAIMode{None, Defend, Attack, Delay}` je Verband, Ziel aus Feindlage bzw. Szenarioziel | fertig (D-M7), **ohne Plan darüber** |
| Befehlsketten und Doktrin | `UMilDoctrineDefinition`, `ExecuteChain` zerlegt einen Verbandsauftrag in Teilaufträge (Feuerunterstützung, Bewegung), Doktrinrollen im Organisationsmodell | fertig (P4-M4, E-M9) |
| Rolle je Seite | `FMilScenarioSide::AIOrder` (`None`/`Defend`/`Attack`), Siegbedingung `EMilVictoryCondition` | fertig (F1-M5), sehr grob |
| Aufstellungsräume und Platzierungsphase | `FMilDeploymentZone`, `BeginPlacementPhase` (Spieltempo 0, Verbände versetzbar) | fertig (F1-M6) |
| Taste **M** | `MilInputSet.cpp` | **frei** (belegt sind u. a. W/A/S/D, Q/E, R/F, H, T, N, Y/X/C, B, G, O, U, I, K, P, Tab) |

**Was fehlt:** ein Begriff „Strategie" über den Verbänden; Führungsmittel für Angriff, verstärkten Angriff
und Stellung (es gibt Linie, Streifen, Ziel, Verfügungsraum, Sammelpunkt – keinen Pfeil); eine Vollbildkarte;
und die Rückkopplung Lage → Strategiewechsel.

---

## 3. Strategien als Daten

Eine Strategie ist ein Data Asset (`UMilStrategyDefinition`), kein Code – wie das taktische Profil aus UT-M1.
Sie beschreibt eine Absicht, nicht eine Befehlsfolge:

```
UMilStrategyDefinition
  FText DisplayName, Description      Name und ein Satz, der sie im Menü erklärt
  EMilStrategyRole Role               Attack | Defend
  Schwerpunkt                         Anteil der Kräfte im Hauptstoß (z. B. 0,6) und Lage (links/rechts/Mitte/stärkste Lücke)
  Breite                              Zahl der Angriffsstreifen bzw. Stützpunkte
  Reserve                             Anteil der Kräfte, der zurückgehalten wird
  Tiefe                               bei Verteidigung: Staffelung in die Tiefe
  Tempo                               Vorgehen zügig oder vorsichtig (wirkt auf die Marschart, UT-M10)
  Feuer                               Vorbereitungsfeuer ja/nein, Steilfeuer-Schwerpunkt
  Profil                              taktisches Profil, das die Verbände bekommen (UT-M1)
  Wechselregeln                       Bedingungen, bei denen sie aufgegeben wird (§6)
```

**Vorschlag für den Erstbestand** (je fünf, Platzhalterwerte, später zu stimmen):

| Angriff | Kurz |
|---|---|
| **Frontalstoß mit Schwerpunkt** | breite Front, 60 % der Kräfte in einem Streifen, Vorbereitungsfeuer |
| **Umfassung** | Fesseln vor der Front, Hauptstoß über eine Flanke, weiter Weg |
| **Zangenangriff** | zwei Stöße über beide Flanken, kleine Mitte |
| **Infiltration** | schmale Streifen, vorsichtiges Tempo, kein Vorbereitungsfeuer, Ziel in der Tiefe |
| **Angriff aus der Bewegung** | ohne Bereitstellung durch, aufgesessen so weit wie möglich, hohes Tempo |

| Verteidigung | Kurz |
|---|---|
| **Starre Verteidigung vorn** | Stellungen an der vorderen Linie, kleine Reserve |
| **Verteidigung in der Tiefe** | zwei Linien, Hauptkräfte hinten, vorn Sicherung |
| **Beweglich/verzögernd** | Raum gegen Zeit, Wechselstellungen (UT-M8), große Reserve |
| **Stützpunkte (Igel)** | Ortschaften und Wälder als Stützpunkte, Zwischenräume durch Feuer |
| **Gegenstoßreserve** | vorn dünn, starke Reserve für den Gegenstoß in die Flanke des Einbruchs |

Alle Angaben wirken über vorhandene Mechanik: Streifen und Ziele sind Führungsmittel, Kräfteanteile werden auf
die Verbände der Seite verteilt, Aufträge gehen über die Befehlsketten, das Profil über UT-M1.

## 4. Ablauf der Wahl

Die Wahl gehört in das Menü „Gefechtsaufstellung" (Kapitel F1), als eigener Schritt **nach** den Kräften und
**vor** der Platzierungsphase:

1. Die Rollen stehen aus der Aufstellung fest: Wer angreift, ergibt sich aus `AIOrder` bzw. der Siegbedingung
   (Vorschlag: eine Seite ist Angreifer, die andere Verteidiger; „beide angreifen" bleibt als Sandbox
   möglich, dann wählen beide eine Angriffsstrategie).
2. **Der Angreifer wählt zuerst**, dann der Verteidiger – so, wie der Benutzer es vorgegeben hat. Der
   Verteidiger erfährt die Wahl des Angreifers **nicht** (sonst wäre die Reihenfolge ein Vorteil statt einer
   Reihenfolge); er wählt gegen das, was er von der Aufstellung sieht.
3. Spielt der Mensch den Angreifer, wählt er aus der Liste, der KI-Verteidiger würfelt nicht, sondern wählt
   nach seiner Lage (Gelände, Kräfteverhältnis, Siegbedingung) – mit einem Gewicht aus einer Tabelle, damit
   es nicht immer dasselbe ist.
4. Die gewählte Strategie **erzeugt** die Führungsmittel der Seite: Streifen je Stoß, Ziel, Phasenlinien,
   Bereitstellungsräume, Stellungslinien. Beim Menschen sind sie ein **Vorschlag**, den er auf der Lagekarte
   (§7) verschieben, löschen oder ergänzen kann; bei der KI sind sie ihr Plan.
5. Danach läuft die Platzierungsphase wie heute – nur stehen die Verbände jetzt in ihren Streifen und Räumen.

## 5. Wie die KI danach handelt

Die Strategie liegt **eine Ebene über** der heutigen Führungs-KI und ändert deren Aufbau nicht:

- Je Seite ein Plan (`FMilStrategyPlan`): Strategie, Streifen, Ziele, Phasen, Rollenverteilung
  (Hauptstoß / Fesseln / Reserve / Sicherung) auf die obersten Verbände.
- `DecideCommand` bekommt den Auftrag seines Verbandes aus dem Plan als Vorgabe mit: Streifen als Raum, Ziel
  als Richtung, Rolle als Grundhaltung. Innerhalb dieser Vorgabe entscheidet der Verband weiter selbst, wie
  heute (Kontakt, Kräfteverhältnis, Munition) – und mit Kapitel KA nach Kampfwert.
- **Der Plan schlägt den Kontakt nicht aus dem Feld:** Wer angegriffen wird, verteidigt sich, auch wenn er
  Reserve ist. Dieselbe Regel wie bei Befehl und Profil (UT-M1: „Der Befehl schlägt das Profil").
- Die Phasen kommen über die vorhandenen Phasenlinien: Erreichen wird gemeldet (D-M1), der Plan rückt zur
  nächsten Phase, Reserven werden freigegeben.

## 6. Wie die KI die Strategie anpasst

Das ist der Teil, der im Spiel den Unterschied macht („ändert sie aber angepasst"). Eine **Lagebeurteilung**
je Seite im groben Takt (Vorschlag: alle 10 s), aus Werten, die es schon gibt:

| Beurteilung | Woraus |
|---|---|
| Kräfteverhältnis | Kampfwert beider Seiten (KA-M6), je Streifen und gesamt |
| Fortschritt | erreichte Phasenlinien, Abstand zum Ziel, Zeit seit der letzten Phase |
| Verluste | Anteil gegen Anfangsstärke, je Streifen |
| Widerstand | wo der Gegner steht und wie stark er wirkt (Gefahrenkarte, KA-M4) |
| Zeit | Rest bis zur Zeitgrenze der Siegbedingung |

**Wechselregeln** stehen in der Strategie selbst (Daten, keine Sonderfälle im Code), zum Beispiel:

- Hauptstoß festgelaufen (keine Phase in *n* Sekunden, Verluste über *x*) → **Schwerpunkt verlagern** in den
  Streifen mit dem geringsten Widerstand; Reserve dorthin.
- Angriff gescheitert (Kampfwert unter dem des Verteidigers) → **zur Verteidigung übergehen** und Stellungen
  beziehen (der Übergang ist ein Auftragswechsel, keine Flucht).
- Verteidiger: Einbruch erkannt (Gegner hinter der Stellungslinie) → **Gegenstoß** mit der Reserve in die
  Flanke; oder bei fehlender Reserve → **beweglich** auf die zweite Linie zurück.
- Verteidiger: Angreifer hat seinen Schwerpunkt erkennbar auf eine Flanke gelegt → Kräfte aus der ruhigen
  Flanke abziehen.
- Zeit läuft ab und der Angreifer hat das Ziel nicht → letzter Stoß mit allem (oder, bei vorsichtigem Profil,
  Abbruch).

**Hysterese ist Pflicht:** Jeder Wechsel braucht eine Mindestlaufzeit der bisherigen Strategie und einen
Abstand in der Bewertung, sonst wechselt die KI im Sekundentakt hin und her. Gegenstoß und Rückzug dürfen sich
nicht gegenseitig auslösen. Das ist derselbe Fehler, der bei der Deckungssuche (10 s Ruhe) und bei den
Wechselstellungen (UT-M8) schon einmal abgefangen werden musste.

Jeder Wechsel wird **gemeldet** (Meldesystem D-M5), damit der Spieler es sieht: „Gegner verlagert den
Schwerpunkt nach Norden" – soweit er es erkannt hat (die Meldung gehört zur eigenen Seite; die Lage des
Gegners bleibt an der Aufklärung).

## 7. Lagekarte (Taste M)

**Was sie ist:** eine Vollbildansicht der Karte, aus der vorhandenen Minimap-Oberflächentextur und den
taktischen Zeichen – kein neues Rendern der Welt. Darin plant der Spieler.

- **Öffnen/Schließen** mit **M** (frei), Esc schließt ebenfalls. Vorschlag: Das Spiel läuft weiter, die Karte
  ist keine Pause – wer anhalten will, nimmt wie bisher P. (Entscheidung §9.)
- **Inhalt:** Gelände (Oberflächentextur, Wasser, Wald, Ortschaften, Straßen), eigene Verbände als taktische
  Zeichen, erkannte Gegner als Zeichen mit Alter des Kontakts, eigene Führungsmittel, Aufstellungsräume,
  Ziele der Siegbedingung, Kamerarahmen. Ebene wählbar (Trupp/Zug/Kompanie/Bataillon) statt an die
  Kamerahöhe gebunden.
- **Bedienen:** Zoom und Verschieben; Klick auf ein Zeichen wählt den Verband (dieselbe Auswahl wie in der
  3D-Ansicht); Doppelklick springt mit der Kamera dorthin.
- **Zeichnen** – die Planungsgrafik, die der Benutzer nennt. Drei Arten fehlen und kommen dazu:

| Zeichen | Art | Bedeutung |
|---|---|---|
| **Angriff** | Pfeil (zwei oder mehr Punkte) | Angriffsachse: von hier dorthin |
| **Verstärkter Angriff** | breiter Pfeil | Hauptstoß, Schwerpunkt |
| **Stellung** | Linie mit Zinnen zur Feindseite | zu haltende Stellung |
| Bereitstellungs-/Sammelraum | Kreis | vorhanden (`Assembly`, `Rally`) |
| Streifen, Phasenlinie, Ziel | vorhanden | vorhanden (D-M1) |

Technisch sind Pfeil und Stellung zwei neue `EMilControlMeasureType` mit Punktliste und Breite – Speichern,
Darstellung im HUD und Zugriff der KI gelten damit automatisch mit.

- **Von der Planung zur Handlung.** Vorschlag: zweistufig, damit die Karte nicht zur Befehlsleiste wird.
  1. Gezeichnet wird zunächst nur **Grafik** (Gedächtnisstütze, auch für Dinge, die das Spiel nicht kennt).
  2. Ein Pfeil, der bei einem **ausgewählten** Verband beginnt, lässt sich mit einem Knopf („ausführen")
     in einen Auftrag verwandeln: Angriff entlang der Achse (verstärkt = Angriff mit Schwerpunkt, also die
     Doktrin mit Feuerunterstützung), Stellung = Verteidigen auf der Linie, Raum = Verlegen in den Raum.
     Das geht über das bestehende Befehlssystem; nichts wird direkt in der Welt verändert.
- **Planung vor dem Start:** In der Platzierungsphase ist die Karte das Hauptwerkzeug – dort stehen die
  Vorschläge der eigenen Strategie, und dort plant der Spieler seinen Ablauf, bevor der erste Schuss fällt.

## 8. Meilensteine

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| **ST-M1** Strategie als Daten | `UMilStrategyDefinition`, zehn Vorlagen (fünf Angriff, fünf Verteidigung), Plan als reine Daten | Core-Test: Vorlage → Plan (Streifen, Rollen, Reserveanteil) |
| **ST-M2** Plan erzeugt Führungsmittel | Streifen, Ziele, Phasenlinien, Räume aus der Strategie und dem Aufstellungsraum | Core-Test (Geometrie), Test: Streifen liegen im eigenen Raum und überlappen nicht |
| **ST-M3** Wahl im Menü | eigener Schritt im Menü, Angreifer zuerst, dann Verteidiger; KI-Wahl gewichtet nach Lage | Test der Reihenfolge und der KI-Wahl, Sichttest Menü |
| **ST-M4** KI handelt nach dem Plan | Rollen auf die Verbände, Vorgabe an `DecideCommand`, Phasenfortschritt | Integrationstest: Umfassung führt zu Flankenbewegung, Frontalstoß nicht |
| **ST-M5** Anpassung | Lagebeurteilung, Wechselregeln, Hysterese, Meldung | Test: festgelaufener Hauptstoß → Schwerpunktverlagerung; kein Wechsel im Sekundentakt |
| **ST-M6** Lagekarte | Vollbildkarte mit M, Zeichen, Ebenenwahl, Zoom, Auswahl, Sprung | Sichttest, Test der Abbildung Karte ↔ Welt |
| **ST-M7** Planungsgrafik | Pfeil, verstärkter Pfeil, Stellung als Führungsmittel; Zeichnen, Verschieben, Löschen | Core-Test (Geometrie, Speichern), Sichttest |
| **ST-M8** Von der Planung zum Auftrag | „ausführen" wandelt Pfeil/Stellung/Raum in Befehle | Integrationstest: gezeichneter Pfeil → Verband greift entlang der Achse an |
| **ST-M9** Abschluss | Lastfall mit Plan und Anpassung, Doku, Tag `strategy` | Lastfälle Brigade/Combined im Budget |

**Kosten:** Die Lagebeurteilung läuft je Seite, nicht je Verband, und alle 10 s – das fällt neben der
Führungs-KI nicht auf. Die Karte zeichnet nur, wenn sie offen ist; die taktischen Zeichen gibt es schon,
teuer wäre nur ein Neuzeichnen der Oberflächentextur (einmalig).

## 9. Entscheidungen, die ich brauche

1. **Pausiert die Karte das Spiel?** Vorschlag: nein (P bleibt die Pause) – oder in der Platzierungsphase
   ohnehin, weil dort das Tempo 0 ist.
2. **Zehn Strategien zum Anfang oder weniger?** Vorschlag: je drei zuerst (Frontalstoß mit Schwerpunkt,
   Umfassung, Infiltration / starr vorn, Tiefe, beweglich), die übrigen danach – sie sind Daten, also
   jederzeit erweiterbar.
3. **Sieht der Spieler die Strategie des Gegners?** Vorschlag: nein, nur was er aufklärt; nach dem Gefecht
   im Ergebnis nennen.
4. **Darf die KI die Strategie wechseln, während der Spieler sie in der Hand hat?** Für die Spielerseite
   schlage ich vor: nur Vorschlag und Meldung („Hauptstoß steht fest"), kein selbsttätiger Wechsel.
5. **Wird aus der Planungsgrafik ein Auftrag (ST-M8)?** Vorschlag: ja, aber nur über „ausführen", nie
   automatisch beim Zeichnen.
6. **Reihenfolge:** Kapitel KA zuerst (Kampf) und ST danach, oder ST vorziehen? ST-M5 hängt am Kampfwert
   aus KA-M6; ohne ihn beurteilt die Lagebeurteilung weiter nach Kopfzahl. Vorschlag: KA-A und KA-B, dann ST,
   dann KA-C.
