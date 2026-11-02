# CONCEPT_UNITTACTICS.md – Kapitel UT: Einheitentaktik

Stand: 2026-11-02. **Kapitel UT abgeschlossen** (Tag `unittactics`, UT-M1 bis UT-M12, siehe §5a).

Grundlage: die Vorgabe des Benutzers vom 2026-10-26 (unten als §2 „Soll" wörtlich übernommen in der Gliederung).
Dieses Dokument ordnet sie ein: Was gibt es schon, was fehlt, in welcher Reihenfolge wird es gebaut.

Vorgänger: `docs/CONCEPT_TACTICS.md` (Kapitel T, Taktiken als Phasenfolge), `docs/CONCEPT_COMMAND.md` (Kapitel D,
Befehlsketten und Doktrinen), `docs/CONCEPT_FORMATIONS.md` (Formationen).

---

## 1. Was die Vorgabe im Kern sagt

> „Die Taktik beschreibt, **wie** eine Einheit einen Auftrag ausführt."

Das ist die Trennlinie, an der das Kapitel hängt, und sie passt genau auf den Bestand:

- **Was** getan wird, steht schon: Befehle (`MilSim.Command.*`), Aufträge mit Status und Abbruchbedingungen,
  Befehlsketten mit Doktrinen, die einen Verbandsauftrag auf Unterverbände zerlegen.
- **Wie** es getan wird, ist bisher **fest verdrahtet**. Eine Gruppe führt „Angriff" immer gleich aus. Es gibt
  Taktiken als Phasenfolge (Kapitel T), aber keine Stellschrauben am Verhalten und keine Varianten je Befehl.

Das Kapitel schließt diese Lücke an drei Stellen:

1. **Technische Taktik** – die Bausteine darunter (Gangart, Haltung, Deckung, Wahrnehmung, Feuerführung,
   Formationsgeometrie). Vieles ist da, einiges fehlt, einiges ist nicht einstellbar.
2. **Varianten der Befehle** – derselbe Angriff vorsichtig, breit, mit Schwerpunkt, bis zu einer Linie.
3. **Taktisches Profil** – wenige Parameter je Einheit, die alle Befehle einfärben (Aggressivität,
   Deckungspriorität, Verlusttoleranz …).

---

## 2. Abgleich: was schon steht, was fehlt

### 2.1 Technische Taktik

| Vorgabe | Stand | Anmerkung |
|---|---|---|
| Gangart langsam / normal / schnell | **teilweise** | zwei Stufen (`Command.Move` / `Command.MoveFast`), „langsam" fehlt |
| Körperhaltung stehend / gebückt / liegend | **ja** | `MilSim.Posture.{Standing,Kneeling,Prone}`, wirkt auf Sichtbarkeit und Schutz |
| Automatische Haltungsanpassung an Deckung und Bedrohung | **teilweise** | Haltung kommt aus dem Auftrag (`ArrivalPosture`), nicht aus der Lage |
| Automatische Deckungssuche bis zum Hinlegen | **ja** | `UMilCoverSubsystem` (Gefahrenkarte, Deckungspunkte, 1 Hz) |
| Geschwindigkeit, Sichtbarkeit, Erschöpfung je Gelände | **teilweise** | Geschwindigkeit und Sichtbarkeit ja, **Erschöpfung fehlt ganz** |
| Tarnung aus Gelände, Vegetation, Bewegung, Haltung | **ja** | `ConcealmentFactor`, `MovingSignatureFactor`, `FiringSignatureFactor`, Sichtbarkeit je Haltung |
| Offene oder aufgeklärte Flächen meiden | **nein** | die Wegsuche kennt Kosten, aber keine Gefahr |
| Sicht- und Hörweite | **ja** | `FMilPerceptionParams`, Hören mit Unschärferadius |
| Sichtkegel und Blickrichtung | **nein** | Wahrnehmung ist heute rundum |
| Tageszeit, Wetter, Vegetation, Höhenunterschiede | **teilweise** | Gelände und Vegetation ja, **Tageszeit und Wetter fehlen** |
| Verzögerte Erkennung und Identifizierung | **teilweise** | Kontakte altern (`LastSeenTime`), aber es gibt keine Stufe „gesehen, nicht identifiziert" |
| Weitergabe erkannter Ziele in der Einheit | **ja** | Kontaktliste je Fraktion |
| Letzte bekannte Position unsicherer Feinde | **teilweise** | im Modell vorhanden (`Accuracy`), in der Anzeige nicht |
| Maximale und effektive Schussweite | **ja** | Waffendefinition |
| Feuerdisziplin | **teilweise** | `ROE.{FireAtWill,HoldFire}` – die mittlere Stufe „nur sichere Ziele" fehlt |
| Feuereröffnungslinie | **teilweise** | als Entfernung in der Taktik (`Defend`), nicht als gezogene Linie |
| Zielprioritäten | **teilweise** | Zielwahl nach Entfernung und Bedrohung, nicht einstellbar |
| Feuer einstellen beim Ausweichen / bei Munitionsmangel | **ja** | im Kampfsystem |
| Unterdrückungsfeuer gegen vermutete Stellungen | **ja** | `Command.Suppress`, `Command.Neutralize` |
| Sichtlinie, Deckung, Eigengefährdung beim Feuern | **ja** | Sichtlinie und Deckung ja, **Eigengefährdung (Beschuss durch eigene Reihen) nur grob** |
| Vorschau der Soldatenpositionen vor der Ausführung | **nein** | es gibt die Platzierungsphase beim Aufstellen, keine Vorschau je Befehl |
| Formation: Ausrichtung, Breite, Tiefe, Abstände | **teilweise** | Breite ja (Gefechtsbreiten), Ausrichtung ja, **Tiefe und Abstände nicht einstellbar** |
| Schwerpunkt links / mittig / rechts | **nein** | |
| Verhalten bei Hindernissen | **teilweise** | Formationsfolge ist navmesh-bewusst, nicht einstellbar |
| Formation halten oder auflösen | **nein** | |
| Sammelpunkt bei Trennung | **nein** | |

### 2.2 Taktische Befehle

| Vorgabe | Stand |
|---|---|
| **Angriff** mit Varianten (direkt, vorsichtig, breit, Schwerpunkt, bis Linie, angreifen und halten) | Grundbefehl `Command.Assault` und Taktik `Tactic.Attack` / `Tactic.BoundingAttack` vorhanden; **keine Varianten** |
| Abschnittsweise von Deckung zu Deckung, Feuer und Bewegung | **ja** (`Tactic.BoundingAttack`, Phasen `Bound`) |
| Bei starkem Widerstand anhalten und neuen Befehl anfordern | **teilweise** (Abbruchbedingungen des Auftrags, keine Rückmeldung) |
| **Verteidigung** mit Haupt- und Wechselstellungen, Feuereröffnungslinie, Sicherungsbereichen | Grundbefehl und Taktik `Tactic.Defend` vorhanden; **Wechselstellungen und Sicherungsbereiche fehlen** |
| Stellungsbau nach Zeit und Material | **ja** (Kapitel Pioniere) |
| **Verzögerung** über Linienfolge | **ja** (`Tactic.Delay` mit Stellungsfolge); Linien nicht vom Spieler zu ziehen |
| **Ausweichen** mit Varianten (verdeckt, schnell, gedeckt, unter Druck, Durchsickern) | `Command.Withdraw`, `Tactic.Withdraw`, `Tactic.BoundingWithdraw`; **keine Varianten, kein Durchsickern** |
| Ausweichen in der Schützenreihe (Trichter, Außen zuerst, Rudel) | **nein** |
| **Marsch** mit Marscharten | `Command.Move` / `MoveFast`; **keine Marscharten** |
| Vorausgruppe prüft den Weg | **nein** |
| Verhalten bei Feindkontakt im Marsch | **teilweise** (Reaktion auf Beschuss, nicht wählbar) |
| **Aufklärung** | `Tactic.Observe` (beobachten, melden); **kein Aufklärungsmarsch, kein automatisches Ausweichen nach Entdeckung** |
| **Sichern** mit Varianten | `Command.Secure` vorhanden, **ohne Varianten** |
| **Sammeln und Neuordnen** | **nein** (Munition neu verteilen gibt es in der Logistik) |
| **Reserve** mit Auslösern | Rolle `Reserve` in den Doktrinen; **keine automatischen Auslöser** |
| **Halten** | **ja** (`Command.Hold`) |

### 2.3 Verhaltensparameter (taktisches Profil)

**Fehlt vollständig.** Es gibt heute nichts, was „dieselbe Einheit, andere Spielweise" ausdrückt. Das ist der
Teil der Vorgabe mit dem größten Verhältnis von Wirkung zu Aufwand: Elf Parameter färben alle vorhandenen
Befehle ein, ohne dass ein einziger neuer Befehl nötig wäre.

---

## 3. Was mir an der Vorgabe auffällt

Drei Anmerkungen, bevor daraus Meilensteine werden:

1. **Die Vorgabe ist sehr groß.** Vollständig umgesetzt ist das kein Kapitel, sondern eher drei. Deshalb unten
   eine Reihenfolge, die früh spürbar wird, statt alles parallel anzufangen.

2. **Einiges überschneidet sich mit Kapitel T.** „Angriff", „Verteidigung", „Verzögerung", „Ausweichen" und
   „Beobachten" gibt es bereits als Taktiken mit Phasen. Die Varianten aus der Vorgabe sind **keine neuen
   Taktiken**, sondern Parameter an den vorhandenen. Das ist wichtig für die Architektur: lieber `Tactic.Attack`
   mit einem Satz Parameter als sechs Taktik-Assets, die einander ähneln.

3. **Profil und Varianten können sich widersprechen.** Wenn der Spieler „vorsichtiger Angriff" befiehlt, die
   Einheit aber ein aggressives Profil hat – was gilt? Mein Vorschlag: **der Befehl schlägt das Profil**, und das
   Profil füllt nur, was der Befehl offenlässt. Das steht als offene Entscheidung in §6.

Außerdem zwei Punkte, die in der Vorgabe fehlen und dazugehören:

- **Rückmeldung an den Spieler.** Mehrere Punkte („fordert neuen Befehl an", „meldet Feindkontakt") brauchen
  einen Weg zurück. Den gibt es im Ansatz (`UMilReportSubsystem`); er muss mitwachsen, sonst passiert die
  ganze Taktik unsichtbar.
- **Erschöpfung** ist in der Vorgabe genannt (Gelände), aber als eigenes System nicht beschrieben. Sie greift in
  Marsch, Gangart und Gefechtswert ein und ist deshalb ein eigener Punkt.

---

## 4. Aufbau

Drei Schichten, von unten nach oben:

```
Taktisches Profil (FMilTacticalProfile)        je Einheit/Verband, 11 Parameter
        │ färbt ein
Befehlsvarianten (Parameter am Befehl)         Angriff: vorsichtig/breit/Schwerpunkt/bis Linie
        │ steuert
Technische Taktik (die Bausteine)              Gangart, Haltung, Deckung, Wahrnehmung, Feuerführung, Formation
```

**Grundsätze**

- **Datengetrieben.** Profile und Varianten sind Werte, keine Sonderfälle im Kerncode. Ein neues Profil ist ein
  Data Asset, kein `if`.
- **Keine neuen Befehlstypen, wo ein Parameter reicht.** Die Befehlsanforderung (`FMilCommandRequest`) bekommt
  die Variante als Feld; `MilSim::Orders::GetTraits` liest sie.
- **Reproduzierbar.** Jede Entscheidung hängt an Simulationszeit und IDs, nicht an Frame-Zeit oder Zufall ohne
  Startwert – wie bisher.
- **Gebündelt statt je Einheit.** Keine Tick-Funktion pro Soldat; Entscheidungen laufen im festen Takt über
  Arrays, wie Deckung (1 Hz) und Taktik (0,25 s).
- **Erst sichtbar, dann fein.** Jeder Meilenstein muss im Spieltest zu sehen sein, sonst steht er zu weit hinten.

---

## 5. Meilensteine

Reihenfolge nach Wirkung je Aufwand. UT-M1 bis UT-M3 zusammen ergeben schon „dieselbe Einheit, andere
Spielweise" – das ist der Kern der Vorgabe.

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| **UT-M1 Taktisches Profil** | `FMilTacticalProfile` mit den elf Parametern der Vorgabe, je Einheit und je Verband (Verband vererbt an Unterverbände), einstellbar in der Oberfläche; zunächst wirken Aggressivität, Deckungspriorität, Feuerdisziplin und Verlusttoleranz | Test: dieselbe Lage zweimal, vorsichtiges Profil kommt später und mit weniger Verlusten an als das aggressive |
| **UT-M2 Profil greift überall** | die übrigen Parameter: Eigenständigkeit, Formationstreue, Kontaktverhalten, Zusammenhalt, Munitionserhalt, Reaktion auf Flankenbedrohung, Verhalten ohne Verbindung | Test je Parameter: messbarer Unterschied bei sonst gleicher Lage |
| **UT-M3 Varianten des Angriffs** | direkt, vorsichtig, breit, mit Schwerpunkt, bis Linie, angreifen und halten – als Parameter an `Command.Assault`, nicht als neue Taktiken | Test: Breite und Dauer unterscheiden sich wie erwartet; „bis Linie" hält an der Linie |
| **UT-M4 Technische Taktik I: Bewegung** | dritte Gangart „langsam", Erschöpfung (Gelände, Last, Gangart, Haltung) mit Wirkung auf Tempo und Treffsicherheit, automatische Haltung nach Lage statt nach Auftrag | Test: Erschöpfung steigt im Gelände schneller als auf der Straße; Soldat unter Beschuss legt sich hin |
| **UT-M5 Technische Taktik II: Wahrnehmung** | Sichtkegel und Blickrichtung, Erkennungsstufen (etwas gesehen → identifiziert), letzte bekannte Position in der Anzeige, Tageszeit und Wetter als Faktoren | Test: Gegner im Rücken wird später erkannt als vorn; Nacht halbiert die Erkennungsreichweite |
| **UT-M6 Technische Taktik III: Feuerführung** | mittlere Feuerdisziplin („nur sichere Ziele"), gezogene Feuereröffnungslinie, einstellbare Zielprioritäten, Eigengefährdung beim Schuss durch eigene Reihen | Test: bei „nur sichere Ziele" kein Schuss durch eigene Linie; Feuer beginnt erst an der Linie |
| **UT-M7 Formation einstellbar + Vorschau** | Ausrichtung, Breite, Tiefe, Abstände, Schwerpunkt, Halten/Auflösen, Sammelpunkt; **Vorschau der Positionen vor der Ausführung** | Sichttest: die Vorschau zeigt, wo die Soldaten stehen werden; nach dem Befehl stehen sie dort |
| **UT-M8 Varianten von Verteidigung und Verzögerung** | Wechselstellungen, Sicherungsbereiche, Haltebedingungen, Verfolgung erlauben/verbieten; Linien der Verzögerung vom Spieler zu ziehen; **Gruppenstellung bauen** (Vorgabe des Benutzers 2026-11-02): die Gruppe gräbt sich als Ganzes ein, statt Bauwerk für Bauwerk einzeln zu setzen | Test: Einheit wechselt bei Auslöser die Stellung; Verzögerung folgt den gezogenen Linien; eine Gruppe baut mit einem Befehl eine Stellung für alle ihre Soldaten |
| **UT-M9 Varianten des Ausweichens** | verdeckt, schnell, gedeckt, unter Druck, Durchsickern; **Ausweichen in der Schützenreihe** (Trichter, Außen zuerst, Rudel, Sammeln) | Test: beim Durchsickern nehmen die Teile verschiedene Wege; die Reihe löst sich nach außen auf |
| **UT-M10 Marscharten** | Straßen-, Gelände-, verdeckter, Eil- und Gefechtsmarsch; Abstände in gefährdeten Räumen, Freiflächen zügig, Vorausgruppe, Verhalten bei Feindkontakt wählbar | Test: der Straßenmarsch nutzt Straßen und ist schneller; die Vorausgruppe läuft voraus |
| **UT-M11 Neue Befehle** | Aufklärung, Sichern mit Varianten, Sammeln und Neuordnen, Reserve mit automatischen Auslösern | Test je Befehl |
| **UT-M12 Rückmeldung und Abschluss** | Meldungen an den Spieler (Kontakt, starker Widerstand, Auftrag nicht ausführbar, Stellungswechsel), Lastfall, Doku, Tag `unittactics` | Lastfall im Budget, Doku, Sichttest |

## 5a. Umgesetzt (2026-10-26)

### UT-M1 Taktisches Profil
- `Source/MilSimCore/Public|Private/MilTacticalProfile.h/.cpp`: `UMilTacticalProfile` als Data Asset mit allen
  elf Parametern, dazu reine Funktionen für ihre Wirkung (`SpeedFactor`, `CoverSuppressionThreshold`,
  `AbortLossFraction`, `ROEFor`) – die Werte stehen an **einer** Stelle und sind ohne Welt prüfbar.
- Vier Vorlagen (`Scripts/Python/create_tactical_profiles.py`): Standard, Vorsichtig, Draufgänger,
  Zurückhaltend. In `Config/DefaultGame.ini` eingetragen, `DA_Profile_Standard` ist das Standardprofil.
- Das Profil hängt am Verband (`FMilOrgNode::Profile`, weicher Verweis – im Spielstand steht sein Pfad) und
  wird nach unten vererbt: `UMilOrganizationSubsystem::GetEffectiveProfile` geht nach oben, bis ein Verband
  eines gesetzt hat, sonst gilt das Standardprofil.
- **Wirkung der vier Parameter:** Aggressivität → Marschtempo des Verbandes (im Befehlssystem, wo das Tempo
  entsteht); Deckungspriorität → Schwelle der Unterdrückung im Deckungssystem, sehr hohe Priorität sucht
  Deckung schon vor dem ersten Feindkontakt; Feuerdisziplin → Einsatzregel, wenn weder Soldat noch Verband
  eine eigene hat; Verlusttoleranz → Abbruchbedingung des Auftrags.
- Bedienung: Zeile „Profil" im Einheitenpanel, Klick schaltet auf die nächste Vorlage.

**Beim Bauen aufgefallen:** Die Verlustgrenze aus dem Profil hat zunächst die Befehlsketten gekippt – die
Teilaufträge brachen bei 50 % Verlusten ab, bevor die Kette neu planen konnte (Kapitel D, D-M3). Deshalb:
`FMilOrderOptions::bAbortHandledByParent` markiert Teilaufträge, und der Kettenauftrag selbst bekommt keine
Verlustgrenze aus dem Profil – ein Verband mit Verlusten soll **neu planen**, nicht stehenbleiben. Was der
Spieler ausdrücklich als Abbruchbedingung mitgibt, bleibt davon unberührt.

### UT-M2 Profil greift weiter
Die Verbands-KI entscheidet über eine reine Funktion mit einem Parametersatz – das ist der Hebel:
`MilSim::Tactical::ApplyToOrgAI` verschiebt ihn je Verband nach dem Profil.

| Parameter | Wirkung |
|---|---|
| Aggressivität | wie viel Überlegenheit der Verband vor einem Angriff verlangt, wie lange er im Gefecht bleibt |
| Verlusttoleranz | ab welchem Anteil Verluste er ausweicht |
| Munitionserhalt | ab welcher Restmunition er sich löst |
| Kontaktverhalten | ob er von sich aus angreift; „meiden" weicht früh aus |
| Eigenständigkeit | Entscheidungstakt; streng befehlsgebunden fordert keine Feuerunterstützung an |

**Beim Bauen aufgefallen:** Das Standardprofil hatte zunächst „binden" als Kontaktverhalten – damit hat die
Verbands-KI aufgehört anzugreifen, und zwei KI-Tests fielen um. Das Standardprofil muss das **bisherige
Verhalten unverändert** abbilden; ein Verband ohne eigene Wahl darf sich nicht unbemerkt umstellen. Es trägt
jetzt „angreifen", und ein Test hält fest, dass `ApplyToOrgAI` mit dem Standardprofil keinen einzigen
Parameter verschiebt.

**Zweite Lehre daraus:** Ein Profil darf nur **einschränken**, nicht erlauben. `ApplyToOrgAI` setzt
`bCanAttack` deshalb mit `&=`: Verbietet das Szenario den Angriff, hilft auch ein angriffslustiges Profil
nicht darüber hinweg. Vorher hatte das Profil die Einstellung des Szenarios überschrieben.

**Nicht umgesetzt und bewusst verschoben:**
- **Formationstreue** → UT-M7. Die Formationsfolge arbeitet mit einem gemeinsamen Parametersatz für alle
  Einheiten; eine Toleranz je Verband ist eine Signaturänderung im Kern, die man einmal macht – dann, wenn
  die Formation ohnehin einstellbar wird.
- **Zusammenhalt**, **Reaktion auf Flankenbedrohung**, **Verhalten ohne Verbindung** → brauchen Mechanik, die
  es noch nicht gibt (Warten auf Nachzügler, Flankenerkennung, Reaktion auf Funkausfall – heute verlängert ein
  Ausfall nur den Befehlsverzug). Sie kommen mit UT-M9 bzw. UT-M12.

### UT-M3 Varianten des Angriffs
`EMilAttackVariant` in den Auftragsoptionen (nicht in der Anforderung – der Auftrag muss sie weitertragen,
weil die Formation sie noch liest, während der Verband marschiert):

| Variante | Wirkung |
|---|---|
| direkt | wie bisher |
| vorsichtig | langsamer; **schlägt das Profil** – auch ein draufgängerischer Verband geht dann bedächtig vor |
| breit | Gefechtsbreite × 1,6 |
| Schwerpunkt | Gefechtsbreite × 0,55 (Kräfte konzentriert); der seitliche Schwerpunkt links/rechts kommt mit UT-M7 |
| bis Linie | am Ziel folgt „Halten" |
| und halten | am Ziel folgt „Verteidigen" |

Bedienung: Zeile „Angriffsart" im Einheitenpanel, Klick schaltet weiter; die Wahl gilt für die folgenden
Befehle, bis sie wieder umgestellt wird.

### UT-M4 Bewegung
- **Dritte Gangart**: `MilSim.Command.MoveSlow` („Gedeckt bewegen") – halbe Marschgeschwindigkeit, der Soldat
  bleibt dabei gebückt. Die Ausführung läuft über dieselbe Mechanik wie die anderen Marschbefehle (`bMoves`).
- **Erschöpfung** (`Source/MilSimCore/Public|Private/MilFatigue.h/.cpp`): ein Wert je Soldat, der mit Tempo,
  Haltung und Steigung wächst und in Ruhe sinkt; er bremst (bis 35 %) und vergrößert die Streuung (bis 80 %).
  Fortgeschrieben wird er im Bewegungsschritt, wo Geschwindigkeit und Haltung ohnehin durchlaufen werden –
  kein zweiter Durchgang über alle Einheiten. Entscheidung des Benutzers: **nur der Wert**, keine Rast,
  Verpflegung oder Schlaf.
- **Haltung nach Lage**: Die Schwelle, ab der sich ein Soldat hinwirft, hängt jetzt an der Deckungspriorität
  seines Verbandes (UT-M1). Dazu: Wer einen Gegner vor sich hat und steht, geht in die Knie – auch bevor der
  erste Schuss fällt.

Im Test: Ein Zug im Laufschritt kommt nach 20 s auf 0,58 Erschöpfung, ein stehender erholt sich von 0,20 auf
0,13. Die Werte sind Platzhalter und im Spieltest zu prüfen.

**Beim Bauen aufgefallen – der Sprung in die Deckung geht immer:** Die Erschöpfungsbremse hat zunächst auch
den Weg in die Deckung verlangsamt; erschöpfte Soldaten erreichten ihren Deckungspunkt nicht mehr rechtzeitig.
Das ist der eine Lauf, für den ein Soldat auch am Ende seiner Kräfte alles gibt – auf dem Weg in die Deckung
bremst die Erschöpfung deshalb nicht (erkannt an der Maske des Deckungssystems, ohne Zugriff je Einheit).

**Beim Bauen aufgefallen – Auslöser fürs Knien:** Zuerst sollte schon der *Sichtkontakt* zu einem Gegner zum
Knien führen. Das hat das Niederhalten entwertet: Wer kniet, ist klein, und die Beinahetreffer gehen über ihn
hinweg – ein Feuerschlag erreichte nur noch ein Drittel der Unterdrückung. Auslöser ist jetzt die **eigene
Unterdrückung** (ab 0,12): Der erste Feuerstoß trifft noch den Stehenden, danach geht er tiefer. Wer selbst
einen Feuerauftrag ausführt (niederhalten, unterdrücken), bleibt ohnehin in seiner Stellung.

### UT-M5 Wahrnehmung
- **Blickfeld**: `FMilPerceptionParams::FieldOfViewDegrees` (60° zu jeder Seite) und `OutsideViewFactor`.
  Außerhalb des Blickfelds fällt die Erkennungsreichweite weich bis auf 35 % ab – **kein harter Schnitt**
  (Entscheidung des Benutzers), sonst gäbe es tote Winkel, in denen man unbemerkt heranläuft.
- **Tageszeit und Wetter** als Szenario-Optionen (`HourOfDay`, `Precipitation`, `Fog`). Nachts sieht man etwa
  ein Drittel so weit, dichter Nebel kostet drei Viertel. Der Faktor gilt für alle Beobachter und wird
  deshalb einmal je Durchlauf bestimmt, nicht je Beobachter-Ziel-Paar.

**Beim Bauen aufgefallen – das Blickfeld gilt nur für Marschierende.** Zunächst wirkte der Sichtkegel für
jeden Beobachter. Damit wurden stehende Posten halb blind, weil ihr Körper-Yaw zufällig irgendwohin zeigt und
gar nicht ihre Blickrichtung ist: Ein Wachposten beobachtet seinen Sektor und dreht dabei den Kopf. Deshalb
gilt der Kegel nur, solange der Beobachter sich bewegt – wer marschiert, schaut nach vorn und übersieht die
Flanke eher.

**Nicht umgesetzt:** Erkennungsstufen („etwas gesehen" → „identifiziert") und die letzte bekannte Position in
der Anzeige. Beides liegt im Modell bereits vor (`FMilContact::Accuracy`, `LastSeenTime`), fehlt aber in der
Darstellung – das gehört zu einer Überarbeitung der Lagekarte und nicht in die Wahrnehmung.

### UT-M6 Feuerführung
- **Dritte Einsatzregel** `MilSim.ROE.Aimed` („nur sichere Ziele"): Es wird erst in **wirksamer** Schussweite
  gefeuert, nicht bis zur Höchstschussweite. Auf große Entfernung verrät man nur seine Stellung.
- **Feuereröffnungsentfernung** (`FMilOrderOptions::FireAtRangeCm`): Erst feuern, wenn der Gegner näher ist –
  so lässt sich ein Hinterhalt legen. Ein ausdrücklich befohlenes Ziel geht in jedem Fall vor.
- **Zielpriorität** im Profil (`EMilTargetPriority`): „der nächste" wie bisher oder „der gefährlichste" – wer
  selbst im Gefecht steht oder eine Zusatzwaffe trägt, wird dann vorgezogen. Umgesetzt über die vorhandene
  Gewichtung der Zielkandidaten, ohne die Zielwahl selbst zu ändern.

**Schon vorhanden und deshalb nicht neu gebaut:** die Eigengefährdung. Dass niemand durch die eigenen Reihen
schießt, prüft das Kampfsystem seit P4-M7 (`IsLineOfFireBlocked`) – für alle Einsatzregeln.

### UT-M7 Formation einstellbar und Vorschau
- **`FMilFormationAdjust` je Verband** (im Verbandsknoten, also im Spielstand): Breite, Tiefe, Abstand als
  Faktoren, Schwerpunkt (mittig/links/rechts), Halten oder Auflösen, Sammelpunkt. Anders als das taktische
  Profil wird sie **nicht vererbt** – sie gilt genau für diesen Verband.
- **Schwerpunkt** als Geometrie: `FMilFormationParams::FocusOffset` verschiebt die fertige Reihe seitlich,
  ohne ihre Form zu ändern. Damit ist auch die Angriffsvariante „Schwerpunkt" (UT-M3) vollständig.
- **Formationstreue aus dem Profil** (aus UT-M2 hierher verschoben): `FFollowEntry::SettleTolerance` je
  Eintrag statt eines gemeinsamen Werts für alle – locker 120 cm, normal 30 cm, strikt 15 cm. Gesetzt wird sie
  beim Aufbau der Zuordnung, die sich selten ändert, nicht in jedem Schritt.
- **Vorschau der Positionen** (`AMilPlayerController::GetFormationPreview`, gezeichnet in `AMilHUD`): Kleine
  Kreuze zeigen vor dem Klick, wo die Soldaten am Ziel stehen werden, dazu ein größeres Kreuz am Zielpunkt.
  Sie rechnet mit denselben Formationsdaten wie die Ausführung (`ComputeOrgFormation`), nur um das Ziel gelegt.
- Bedienung im Einheitenpanel: eine Zeile mit `<>`, `><`, `+`, `-`, `S` (Schwerpunkt) und `0` (zurücksetzen),
  darunter die Beschreibung des eingestellten Zustands.

**Noch offen aus UT-M7:** „Halten oder Auflösen" und der Sammelpunkt stehen als Felder bereit und werden
gespeichert, wirken aber noch nicht – beide brauchen Verhalten, das erst mit UT-M9 (Ausweichen, Sammeln)
entsteht. Die **Aufstellung im laufenden Gefecht** und die **Gefechtsstreifen der Befehlsketten** sind
ebenfalls noch offen; sie hängen an der Befehlskette (Kapitel D) und passen besser zu UT-M8, wo Verteidigung
und Verzögerung ohnehin über Linien und Abschnitte gehen.

### UT-M8 Verteidigung, Verzögerung und Stellungsbau (2026-11-02)

Neue reine Einheit `MilSimCore/MilDefence` – ohne Welt prüfbar, wie Profil und Erschöpfung:

- **Fünf Varianten der Verteidigung** (`EMilDefenceVariant`), wieder keine neuen Befehle, sondern Spielarten
  desselben: *Stellung halten* (wie bisher), *Wechselstellungen*, *Sichern*, *Stützpunkt*, *Hinterhang*. Sie
  stehen in den Auftragsoptionen neben der Angriffsvariante und gelten für Verteidigen, Halten, Verzögern,
  Sichern und das Ausbauen der Stellung.
- Was eine Variante ändert, steht an einer Stelle: Feuereröffnungsentfernung (Hinterhang 35 %, Sichern 60 %),
  ob die Stellung gewechselt wird, wie weit ausgebaut wird, ob der Punkt oder der Raum gehalten wird.
- **Haltebedingungen** (`FMilHoldConditions`): bis zu einem Verlustanteil, für eine Zeit, bis zu einer
  Überlegenheit des Gegners – und ob nachgestoßen werden darf. Geprüft wird im `UMilOrderSubsystem` neben den
  Abbruchbedingungen; die erfüllte Haltebedingung beendet den Auftrag aber **erfolgreich**
  (`MilSim.OrderResult.PositionReleased`), nicht als Abbruch: Der Verband hat gehalten, solange es verlangt war.
- Zwei Regeln hängen an der Variante, nicht an der Bedingung: Der **Stützpunkt weicht keiner Übermacht**
  (wohl aber seinen Verlusten – sonst wäre er nie aufgebbar), und **Sichern weicht doppelter Übermacht auch
  ohne Vorgabe**, weil es den Raum hält, nicht den Punkt.
- **Wechselstellungen**: `UMilCommandSubsystem::UpdateDefencePositions` prüft im Takt der Neuplanung die
  mittlere Unterdrückung der Einheiten eines Verteidigungsauftrags. Über 0,5 weicht der Verband 120 m vom
  nächsten gemeldeten Gegner weg und verteidigt dort weiter, höchstens alle 30 s. Gemittelt wird, damit
  einzelne Beinahetreffer keine Stellung räumen.
- **Linien der Verzögerung**: Die Neuplanung einer Verzögerungskette weicht jetzt hinter die nächste
  **Phasenlinie des Spielers** (`MilSim::Defence::NextDelayLine`) statt um einen festen Abstand. Ohne gezogene
  Linien bleibt es beim alten Verhalten.

**Gruppenstellung bauen** (Vorgabe des Benutzers 2026-11-02): Bisher setzte der Spieler jedes Schützenloch
einzeln. Jetzt gräbt sich die Gruppe als Ganzes ein – Befehl *Stellung ausbauen* in der Befehlsleiste, ein
Klick auf die Stelle, Front zeigt dorthin:

- `MilSim::Defence::PlanGroupPosition` plant die Stellung rein rechnerisch: je Soldat ein Loch in der Linie
  (10 m Abstand, damit eine Granate nicht zwei trifft), das **MG an die Flanke** mit schrägem Schussfeld, der
  **Führer 15 m dahinter**. Die Aufgabe eines Soldaten wird nicht gespeichert, sondern aus dem abgeleitet, was
  ohnehin da ist: Wer seinen Verband führt, ist Führer; die Waffenklasse macht den MG- oder PzAbw-Schützen.
- **Drei Ausbaustufen**: Deckungsloch (schnell), Schützenloch, ausgebaut (mit Gräben zwischen den Löchern und
  Unterstand für den Führer). Welche Stufe gebaut wird, sagt die Verteidigungsvariante – wer die Stellung
  wechselt, gräbt nicht tief; der Stützpunkt baut voll aus.
- **Zwei Bauphasen** (`FPositionTask`): erst die Löcher, dann die Gräben. Ohne diese Reihenfolge liefen die
  Soldaten zum Grabenabschnitt, bevor ihr eigenes Loch fertig war – gebaut wird nur, wer am Bauwerk *steht*.
- Jedes geplante Bauwerk geht durch `CanPlaceStructure`: Was nicht passt (Wasser, Fels, vorhandenes Bauwerk),
  fällt weg, der Rest wird gebaut. Die Stellung bekommt Lücken, statt gar nicht zu entstehen.

**Noch offen aus UT-M8:** Sicherungsbereiche als eigene Flächen und das Nachstoßen selbst (die Erlaubnis steht,
das Verhalten kommt mit UT-M11 „Sichern mit Varianten"). Aufstellung im laufenden Gefecht und Gefechtsstreifen
bleiben offen und wandern zu UT-M9/UT-M10.

### UT-M9 Varianten des Ausweichens (2026-11-02)

Neue reine Einheit `MilSimCore/MilWithdraw`:

- **Fünf Varianten** (`EMilWithdrawVariant`): *verdeckt* (langsam, Deckung nutzend), *schnell*, *gedeckt*
  (Feuer und Bewegung: ein Teil hält, der andere geht), *unter Druck* (sofort weg, Zusammenhalt zweitrangig),
  *durchsickern* (die Teile nehmen verschiedene Wege).
- Der Unterschied zwischen geordnetem Lösen und Weglaufen steht an einer Stelle: Nur das **gedeckte**
  Ausweichen lässt die Hälfte halten und feuern; **unter Druck hält niemand**.
- **Vier Arten, die Reihe zu lösen** (`EMilWithdrawPattern`): *Trichter* (Mitte zuerst, die Flanken laufen
  zusammen), *außen zuerst* (die Flanken lösen sich, die Mitte hält am längsten), *Rudel* (alle zugleich),
  *sammeln* (jeder auf eigenem Weg zum Sammelpunkt). Welche gilt, leitet `PatternFor` aus der Variante ab.
- **Damit wirkt der Sammelpunkt aus UT-M7 endlich**: Durchsickern ohne Sammelpunkt löst sich nach außen auf,
  mit Sammelpunkt läuft alles dorthin zusammen – sonst finden die Teile nicht wieder zueinander.
- `PlanWithdraw` rechnet aus der Querlage der Soldaten in der Reihe je Soldat drei Dinge aus: **Wartezeit**
  (4 s Abstand beim geordneten Lösen, 12 s für die Deckenden), **Querversatz** des Weges und ob er
  **Feuerschutz** gibt. Rein, ohne Welt.
- Im Spiel (`UMilCommandSubsystem::ExecuteWithdraw`): Löst die Variante die Reihe, bekommt **jeder Teil einen
  eigenen Auftrag** mit eigenem Ziel und eigener Fälligkeit – über die vorhandene Befehlswarteschlange, nicht
  über einen neuen Zeitgeber. Die deckenden Teile bleiben einfach stehen, bis ihr Auftrag fällig wird. Bleibt
  der Verband zusammen (Rudel), läuft der Rückzug wie bisher als ein Marschauftrag.
- Das Marschtempo ergibt sich aus der Variante: schnell → *Laufen*, verdeckt und gedeckt → *gedeckt bewegen*.

**Noch offen aus UT-M9:** Das Wiederzusammenführen nach dem Durchsickern (die Teile kommen am Sammelpunkt an,
bleiben aber gelöst) gehört zu UT-M11 „Sammeln und Neuordnen".

### UT-M10 Marscharten (2026-11-02)

Neue reine Einheit `MilSimCore/MilMarch` mit fünf Marscharten: *Straßenmarsch*, *Geländemarsch*, *verdeckter
Marsch*, *Eilmarsch*, *Gefechtsmarsch*. Jede sagt an einer Stelle, was sie ändert:

- **Tempo**: Eilmarsch 1,15 (über der Marschgeschwindigkeit), Gefechtsmarsch 0,7, verdeckt 0,6.
- **Weg**: zwei neue Navmesh-Filter. Der Straßenmarsch macht Gelände doppelt so teuer wie die Straße und
  nimmt Umwege über sie in Kauf; der verdeckte Marsch macht die Straße um 60 % teurer, weil eine Straße
  beobachtet wird. Ein Test hält Filterkosten und Faktor der reinen Funktion aneinander – sonst sagt die
  Funktion das eine und der Weg tut das andere.
- **Abstände**: Der Gefechtsmarsch zieht die Marschordnung auf 1,8-fache Abstände, der Straßenmarsch auf 0,7.
  Eingetragen wird es in dieselbe Einstellung, die der Spieler von Hand setzen kann (UT-M7).
- **Vorausgruppe** (Gefechts- und Geländemarsch): Der erste Unterverband marschiert voraus.
- **Verhalten bei Feindkontakt**: Gefechtsmarsch nimmt den Kampf an, verdeckter und Eilmarsch weichen aus, die
  übrigen melden. Die Funktion wohnt bei `MilSim::Tactical`, weil `EMilContactBehavior` dort zu Hause ist –
  `MilMarch.h` muss frei von Abhängigkeiten bleiben, sonst entsteht ein Include-Zyklus über die
  Auftragsoptionen (genau den hat der Compiler beim ersten Versuch gemeldet).

**Zwei Dinge, die die Umsetzung gelehrt hat:**

1. **Einen eigenen Erschöpfungsfaktor braucht die Marschart nicht.** Die Erschöpfung rechnet mit dem Anteil
   der Höchstgeschwindigkeit (`MilSim::Fatigue::Delta`) – der Eilmarsch zehrt deshalb von sich aus mehr. Der
   geplante Faktor wäre tote API gewesen; er ist wieder heraus, der Zusammenhang steht als Kommentar im Header.
2. **Der Abstand der Vorausgruppe darf nicht über Wartezeit entstehen.** Erster Entwurf: Die Hauptgruppe
   bricht so viel später auf, wie sie für 200 m braucht – rechnerisch richtig, im Spiel stand sie fast zwei
   Minuten. Jetzt **setzt sich die Spitze ab**: Sie marschiert ohne die Bremse der Marschart, die Hauptgruppe
   folgt nach höchstens 20 s im befohlenen Tempo.

**Noch offen aus UT-M10:** „Freiflächen zügig, in gefährdeten Räumen vorsichtig" als Reaktion auf das Gelände
unterwegs – das braucht eine Bewertung des Geländes am Weg und gehört zu UT-M12.

### UT-M11 Neue Befehle (2026-11-02)

Neue reine Einheit `MilSimCore/MilMissions` und drei Befehle in der Befehlsleiste:

- **Aufklären** (`MilSim.Command.Recon`): Der Spähtrupp geht in Sprüngen von 100 m vor und beobachtet 20 s
  zwischen den Sprüngen, im verdeckten Marsch. Die Sprünge sind Teilaufträge mit eigener Fälligkeit – dieselbe
  Mechanik wie beim gestaffelten Ausweichen, kein zweiter Zeitgeber.
- **Sammeln** (`MilSim.Command.Rally`): gliedert die Soldaten wieder in ihre Formation ein und führt sie zum
  Sammelpunkt. **Damit ist der offene Rest aus UT-M9 erledigt** – was beim Durchsickern auseinanderging,
  kommt wieder zusammen.
- **Reserve** (`MilSim.Command.Reserve`): Der Verband wartet und greift von selbst ein, wenn der nächste
  eigene Verband unter eine Stärke fällt, ein gemeldeter Gegner näher als der Auslöseabstand kommt oder die
  Wartezeit abläuft. Der Zielpunkt des Befehls ist der **Einsatzraum**, nicht der Warteraum. Befiehlt der
  Spieler eine Reserve, bekommt sie die üblichen zwei Auslöser (Nachbar unter 50 %, Gegner auf 300 m) – eine
  Reserve ohne Auslöser würde ewig warten.

Zwei Fälle, die in den reinen Funktionen leicht durchrutschen und darum eigene Tests haben: Eine **unbekannte**
Nachbarstärke und ein **nicht gemeldeter** Gegner dürfen nichts auslösen, sonst greift die Reserve ein, bevor
etwas geschehen ist. Und ein einzelner Posten eines Sicherungsauftrags steht dort, wo er ist – ein Ring aus
einem Mann wäre ein Posten mit Umweg.

**Drei Fehler, die erst der Test in der Welt gezeigt hat:**

1. **Die Reserve griff nie ein.** `UpdateReserves` stand (wie die Wechselstellungen aus UT-M8) in dem Zweig,
   der nur läuft, wenn Befehlsketten vorhanden sind. Beide hängen aber an laufenden Aufträgen, nicht an Ketten.
2. **Der Spähtrupp kroch.** „Gedeckt bewegen" und verdeckter Marsch zusammen ergaben 0,2 m/s – in zwei Minuten
   24 m. Jetzt geht er normal und bekommt die Deckung aus der Marschart.
3. **Sechs bestehende Tests fielen**, weil „Straßenmarsch" der Standardwert der Marschart war und damit
   Abstände und Wegwahl *jedes* Marschbefehls änderte. Es gibt jetzt `EMilMarchType::Normal` als Standard, der
   nichts ändert; eine Marschart wirkt nur, wo sie befohlen wurde. Ein eigener Test hält das fest.

**Noch offen aus UT-M11:** Sichern mit Varianten nutzt bisher die Verteidigungsvarianten aus UT-M8; die
Posten auf dem Ring (`SecurePosts`) sind gerechnet, aber noch nicht an den Befehl angebunden – das gehört zu
UT-M12, wo der Sicherungsbereich auch angezeigt wird.

### UT-M12 Rückmeldung und Abschluss (2026-11-02)

Neue reine Einheit `MilSimCore/MilReports`: Sie entscheidet, **ob** eine Meldung kommt, **wie dringend** sie
ist und **wie lange** sie steht. Der Grund für eine eigene Einheit: Ein Sandbox-RTS führt viele Verbände, und
jeder hat dauernd etwas zu melden. Ohne Einstufung und Wiederholsperre ersäuft die wichtige Meldung
(„Befehl nicht ausführbar") in der laufenden („Feindkontakt").

| Art | Dringlichkeit | Wiederholsperre |
|---|---|---|
| Befehl nicht ausführbar, Auftrag gescheitert, starker Widerstand, Gegner in der Flanke | dringend (rot, 30 s) | keine bzw. 30 s |
| starkes Feuer, Verluste, Stellungswechsel, Reserve, ohne Verbindung | wichtig (gelb, 20 s) | 15 bis 60 s |
| Feindkontakt, Nachzügler, alles übrige | laufend (grau, 12 s) | 30 s bzw. keine |

Die Anzeige sortiert nach Dringlichkeit und färbt danach; die Standzeit kommt aus der Dringlichkeit, nicht
mehr aus einer festen Zahl im HUD.

**Was neu gemeldet wird** (und vorher nur im Protokoll stand):

- **Befehl nicht ausführbar** an drei Stellen: bei der Abgabe abgelehnt, bei der Ausführung verworfen (der
  Befehl war beim Abgeben gültig und ist nach dem Befehlsverzug nicht mehr gültig) und im Gelände nicht
  möglich (Stellung ausbauen, Gebäude besetzen, Gebäude räumen). Die Meldung nennt **den Befehl und den
  Grund** – „nicht ausführbar" allein sagt dem Spieler nicht, welcher seiner Befehle gemeint ist. Dazu zwei
  neue Textfunktionen, `RejectReasonText` und `MilSim::Orders::ResultText`: eine Stelle für die Gründe in der
  Sprache des Spielers, getrennt von `LexToString` fürs Protokoll.
- **Auftrag gescheitert / abgebrochen, mit Grund** (Verlustgrenze, Zeit, Munition, Moral). Vorher wurde nur
  „Auftrag erfüllt" gemeldet – beim Scheitern sah der Spieler nur, dass sein Verband stehenblieb. Abgelöst
  (er hat selbst einen neuen Befehl gegeben) bleibt stumm: Das ist kein Scheitern. Teilaufträge einer
  Befehlskette ebenso – dass ein Teil neu geplant wird, ist die Arbeit der Kette.
- **Starker Widerstand**: nur im Angriff. In der Verteidigung ist ein starker Gegner die Lage, nicht die
  Meldung. Ausgelöst von gemeldeter Überlegenheit (1,5fach) **oder** eigenen Ausfällen ab 25 % – ein Verband,
  der blutet, ohne dass der Gegner überlegen ist, kommt genauso nicht durch. Bei unbekannter Feindstärke
  zählen nur die eigenen Verluste: Eine Vermutung über den Gegner wäre eine Meldung über etwas, das niemand
  gesehen hat.

**Die drei Profilparameter aus UT-M2, die auf Mechanik warteten**, sind jetzt wirksam:

- **Reaktion auf Flankenbedrohung** (`EMilFlankReaction`): Die Prüfung läuft alle 2 s über die laufenden
  Aufträge, vergleicht die **Blickrichtung des Verbandes** (Mittel der Blickrichtungen seiner Soldaten –
  Winkel mittelt man als Richtungen, sonst liegt der Mittelwert von 350 und 10 Grad bei 180) mit der Richtung
  zum nächsten gemeldeten Gegner und meldet ab 60 Grad seitlich. 60, nicht 90: Die Front deckt einen Bereich,
  nicht eine Linie. Danach entscheidet das Profil – *melden* (Standard, der Verband tut nichts von sich aus),
  *Formation drehen* (die Soldaten nehmen die Bedrohung ins Blickfeld und erkennen sie damit früher, UT-M5)
  oder *ausweichen* (120 m weg vom Gegner, mit der Ausweichart des laufenden Auftrags).
- **Verhalten ohne Verbindung** (`EMilNoContactBehavior`): Bei ausgefallenem Gefechtsstand (D-M5) hält der
  Verband, sammelt sich beim nächsten Vorgesetzten oder macht weiter. Gemeldet wird es in jedem Fall – auch
  bei „weitermachen", denn der Spieler soll wissen, dass seine nächsten Befehle diesen Verband später
  erreichen.
- **Zusammenhalt** (`EMilCohesion`): Fällt auf dem Marsch jemand mehr als 60 m zurück, wird die **Spitze**
  langsamer (45 %), bis er wieder dran ist. Gebremst wird der **Anker** des Marsches – er trägt den Weg, die
  übrigen folgen ihm über die Formation; einzelne Folger zu bremsen hieße, gegen die Formationsführung zu
  arbeiten. „Einzelne warten" wartet auf jeden Nachzügler, „Gruppe wartet" erst, wenn ein Drittel
  zurückbleibt.

**Was der Test über den Zusammenhalt gelehrt hat** (zwei Fehlversuche, beide lehrreich):

1. **Einen Nachzügler kann man nicht durch Versetzen erzeugen.** Die Formationsfolge prüft jeden Schritt
   ihrer Folger und nimmt einen ungültigen zurück – ein Sprung um 84 m war nach 2 s rückgängig gemacht.
2. **Ohne Zuschauer liegt jeder Verband im niedrigsten Simulations-LOD**: Seine Soldaten werden starr als
   **ein Punkt** mitgeführt (im Protokoll standen Nachzügler und Spitze auf derselben Stelle, bis auf die
   zweite Dezimale). Dort kann kein Rückstand entstehen – zu Recht, denn dort sieht ihn auch niemand. Der
   Zusammenhalt wirkt also nur in der Nähe des Spielers, und der Test schaltet die Aggregation ab.

Gemessen mit abgeschalteter Aggregation: Ein liegender Soldat (kriechend) fällt im Lauf von zwei Minuten auf
98 m zurück, die Spitze geht auf etwa ein Drittel ihres Tempos herunter, und die Meldung lautet
„Gruppe: wartet auf 1 Nachzügler". **Offen:** Ein Soldat, der gar nicht vorankommt, lässt den Verband
dauerhaft langsam marschieren – er wartet, aber er hält nicht an und holt ihn auch nicht.

**Sichern auf dem Ring** – der offene Rest aus UT-M11 ist damit erledigt: `SecurePosts` hängt am Befehl. Jeder
Posten bekommt seinen eigenen Teilauftrag (dieselbe Form wie die Aufklärungssprünge), der Ring liegt um den
Zielpunkt, der erste Posten auf der Seite, von der der Verband kommt. Im Test: 9 Posten auf einem Ring von
22 m, alle Ziele 22 m von der Mitte.

**Ein Fehler, den dieser Meilenstein selbst gefunden hat:** Die Eingliederung in die Formation nach einem
Einzelauftrag hing am **Typ** des Auftrags (`!= Command_Withdraw`, eine Notlösung aus UT-M9). Beim
Sicherungsring tragen Eltern- und Teilauftrag denselben Typ – der Eltern-Auftrag endet sofort, sobald die
Teile seine Einheiten übernehmen, und gliederte damit alle Posten augenblicklich wieder ein. Jetzt steht dort
die eigentliche Regel: **Eingegliedert wird am Ende eines Auftrags, der selbst keine Teilaufträge hat.**

**Lastfall `MilSimPerf.Stress.UnitTactics`**: jeder Verband mit einer anderen Profilvorlage, Seite 0 greift mit
wechselnden Angriffsvarianten und Marscharten an (jeder vierte klärt stattdessen auf), Seite 1 verteidigt mit
wechselnden Verteidigungsvarianten, baut ihre Stellungen aus und hält jeden vierten Verband als Reserve. Damit
laufen alle Prüfungen des Kapitels zugleich, die alle 2 s über die laufenden Aufträge gehen
(Wechselstellungen, Reserven, Flankenbedrohung, Verbindung, Zusammenhalt).

**Der Lastfall hat zwei Engpässe aufgedeckt, beide im Stellungsbau** – nicht in den neuen Prüfungen:
Alle Baubefehle fielen in **einen** Schritt (die Warteschlange zählt Soldaten, nicht Kosten), und die
Überlappungsprüfung des Pioniersystems lief über **alle** Bauwerke – dieselbe quadratische Stelle, die eine
Woche zuvor in der Ortschaft behoben wurde, hier ein zweites Mal. Mit einem Gewicht für den Baubefehl und
einem Bauwerksraster: Spitze **1 684 → 48 ms**, Mittel **11,47 → 7,79 ms**. Zahlen und was offen bleibt
(p99 34 ms, Navmesh-Test je Bauplatz): `docs/PERFORMANCE.md`.

**Noch offen (nicht in diesem Kapitel):** Der Sicherungsbereich wird noch nicht als Fläche **angezeigt** (die
Posten stehen, man sieht den Ring nur an ihnen), und „Freiflächen zügig, in gefährdeten Räumen vorsichtig"
aus UT-M10 braucht eine Bewertung des Geländes am Weg. Beides sind eigene Themen, keine Reste: Das erste
gehört zur Darstellung der Führungsmittel, das zweite zum Gelände.

**Daneben, nicht in der Reihe:** Die offenen Punkte aus `docs/STATUS.md` §8j, die der Benutzer in dieses Thema
gezogen hat – die **Aufstellung im laufenden Gefecht** (geordnete Reihe der Unterverbände; beim Aufstellen schon
umgesetzt) und die **Gefechtsstreifen der Befehlsketten**. Beide gehören zu UT-M7 (Formation) und UT-M3
(Varianten), und sie sollten dort mit erledigt werden.

---

## 6. Entscheidungen und offene Punkte

**Entschieden (Benutzer, 2026-10-26):**

1. **Der Befehl schlägt das Profil.** Das Profil füllt nur, was der Befehl offenlässt: „Vorsichtiger Angriff"
   ist auch für eine aggressive Einheit vorsichtig – sie geht innerhalb dessen zügiger vor, sucht seltener
   Deckung und hält länger durch, bricht den Befehl aber nicht.
2. **Das Profil hängt am Verband**, wird nach unten vererbt und kann für einen Unterverband überschrieben
   werden. Kein Profil je einzelnem Soldaten.

**Ebenfalls entschieden (Benutzer, 2026-10-26):**

3. **Das Profil gibt es nur als Vorlage**, nicht als freie Werte. Je Verband wird eine benannte Vorlage gewählt
   (`UMilTacticalProfile` als Data Asset: „Vorsichtig", „Standard", „Draufgänger" …). Keine elf Regler je
   Verband – das hielte vom Spielen ab. Wer eine andere Mischung braucht, legt eine neue Vorlage an; sie ist
   eine Datei, kein Code.
4. **Umfang zuerst: UT-M1 bis UT-M3** (Profil und Angriffsvarianten) als erster Block, danach vorlegen.
5. **Erschöpfung ist zunächst nur ein Wert**: Sie steigt bei Anstrengung (Gelände, Tempo, Last, Haltung) und
   sinkt in Ruhe; sie wirkt auf Tempo und Treffsicherheit. Rast, Verpflegung und Schlaf bleiben außen vor.
6. **Der Sichtkegel wirkt verzögert, nicht hart**: Außerhalb des Blickfelds wird später erkannt, auf kurze
   Entfernung aber trotzdem – sonst entstünden tote Winkel, in denen man unbemerkt heranlaufen kann.

Damit sind alle Entscheidungen dieses Kapitels getroffen.
