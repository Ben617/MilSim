# CONCEPT_UNITTACTICS.md – Kapitel UT: Einheitentaktik

Stand: 2026-10-26. **Konzept, noch nicht begonnen.**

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
| **UT-M8 Varianten von Verteidigung und Verzögerung** | Wechselstellungen, Sicherungsbereiche, Haltebedingungen, Verfolgung erlauben/verbieten; Linien der Verzögerung vom Spieler zu ziehen | Test: Einheit wechselt bei Auslöser die Stellung; Verzögerung folgt den gezogenen Linien |
| **UT-M9 Varianten des Ausweichens** | verdeckt, schnell, gedeckt, unter Druck, Durchsickern; **Ausweichen in der Schützenreihe** (Trichter, Außen zuerst, Rudel, Sammeln) | Test: beim Durchsickern nehmen die Teile verschiedene Wege; die Reihe löst sich nach außen auf |
| **UT-M10 Marscharten** | Straßen-, Gelände-, verdeckter, Eil- und Gefechtsmarsch; Abstände in gefährdeten Räumen, Freiflächen zügig, Vorausgruppe, Verhalten bei Feindkontakt wählbar | Test: der Straßenmarsch nutzt Straßen und ist schneller; die Vorausgruppe läuft voraus |
| **UT-M11 Neue Befehle** | Aufklärung, Sichern mit Varianten, Sammeln und Neuordnen, Reserve mit automatischen Auslösern | Test je Befehl |
| **UT-M12 Rückmeldung und Abschluss** | Meldungen an den Spieler (Kontakt, starker Widerstand, Auftrag nicht ausführbar, Stellungswechsel), Lastfall, Doku, Tag `unittactics` | Lastfall im Budget, Doku, Sichttest |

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

**Noch offen:**

3. **Profil als Data Asset oder freie Werte?** Vorschlag: **beides** – benannte Vorlagen als Data Asset
   („Vorsichtig", „Standard", „Draufgänger") und die Möglichkeit, einzelne Parameter davon abweichend zu setzen.
4. **Umfang zuerst:** Soll ich UT-M1 bis UT-M3 (Profil und Angriffsvarianten) als ersten Block bauen und
   vorlegen, bevor es an die technische Taktik geht? Das wäre früh im Spieltest zu sehen.
5. **Erschöpfung:** Soll sie ein eigenes System werden (mit Rast, Verpflegung, Schlaf) oder nur ein Wert, der
   bei Anstrengung steigt und in Ruhe sinkt? Vorschlag: **zunächst nur der Wert**, alles Weitere später.
6. **Sichtkegel:** Soll ein Soldat außerhalb seines Kegels gar nichts sehen oder nur verzögert? Vorschlag:
   **verzögert und auf kurze Entfernung** – sonst entstehen unrealistische tote Winkel.
