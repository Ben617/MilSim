<!-- Vorgabe des Benutzers vom 2026-10-24, uebernommen aus LANGFRISTIGE_SPIELVISION.md. Der Text unter
"Langfristige Spielvision und Entwicklungsplanung" ist unveraendert; davor steht nur diese Einordnung. -->

# Langfristige Spielvision (Vorgabe des Benutzers, 2026-10-24)

**Verbindlich fuer die weitere Planung, aber nicht fuer die laufende Arbeit.** Ausdrueckliche Ansage des Benutzers:
Die bereits laufenden Punkte werden **zuerst** erledigt - weitere Korrekturen und Spielertests, danach Kapitel B See;
Kapitel S ist am 2026-10-24 abgeschlossen. Erst danach wird diese Vision angegangen.

**Einordnung des heutigen Standes in den Versionsplan unten** (eigene Bewertung, keine Vorgabe des Benutzers):

| Version laut Vision | Inhalt | Stand des Projekts |
|---|---|---|
| 0.0.0 - 0.1.0 Grundlegendes Schlachtensystem | Auswahl, Organisation, Bewegung, Kampf, Infanterie und erste Fahrzeuge, Munition, Gegner-KI, Tests | **erreicht** (Phasen 1-6) |
| 0.1.0 - 0.2.0 Taktische Ebene | Formationen, Deckung, Gefahren, Feuerstellungen, Zielwahl, Munition, Verwundete, Stellungswechsel, Fahrzeugeinsatz | **weitgehend erreicht** (Formations-, Taktik-, Nahkampf-, Ausruestungs-, Pionier- und Strukturkapitel); offen: Taktik der einzelnen Einheiten ueberarbeiten (STATUS 8j) |
| 0.2.0 - 0.3.0 Operative Ebene | Angriff, Verteidigung, Verzoegerung, Gegenstoss, Rueckzug, Raum halten, Reserven; Planung nach Kraefteverhaeltnis, Gelaende, Frontbreite | **teilweise** (Kapitel D Kommandostrukturen: Auftraege Kompanie bis Brigade, Fuehrungs-KI, Reserven, Steuerungsmittel); offen: Gefechtsbreiten je Auftragsart (CONCEPT_WORLD §10), Verzoegerung/Gegenstoss als vollwertige Operationsarten |
| 0.3.0 - 0.4.0 Verbindung und Stabilisierung | einheitliches Datenmodell, dauerhafte IDs, Speichern/Laden, Gefechtsauflösung, Rueckuebertragung | **vorbereitet, nicht umgesetzt**: stabile IDs und SoA-Speicher sind da, Speichern/Laden steht aus (ROADMAP P7-M3) |
| 0.4.0 - 0.5.0 Endgueltige Spielstruktur | Hauptmenue mit Freiem Spiel, Gefechtskampagnen, Benutzerdefiniertem Gefecht | **teilweise**: das heutige Menue (Kapitel F1) wird laut Vision zum Modus "Benutzerdefiniertes Gefecht" |
| 0.5.0 - 0.6.0 Weltkarte und freies Spiel | Weltkarte, Staaten, Politik, Ressourcen, Einheitenwerte, Fronten | **offen** |
| 0.6.0 - 0.7.0 Kampagnen | historische, alternative und fiktive Kampagnen | **offen** |

**Was das schon heute fuer die Arbeit bedeutet** (die folgenden Punkte stehen in der Vision und gelten ab sofort fuer
jede Aenderung, auch vor dem Beginn der Weltkarte):

- **Dauerhafte IDs ueber alle Ebenen** - kein System darf Einheiten ueber Indizes identifizieren, die beim Wechsel
  der Aufloesung verloren gehen. Das deckt sich mit der Multiplayer-Vorbereitung in `CLAUDE.md`.
- **Ein Zustand, mehrere Aufloesungen** - kein zweiter Datenbestand je Ebene; Aggregation ist eine Sicht auf
  denselben Zustand (wie heute die Verbandsaggregation), kein eigener Speicher.
- **Datengetrieben** - keine staaten-, einheiten- oder fahrzeugspezifischen Sonderwerte im Kerncode.
- **Bataillon ist die kleinste Einheit der Weltkarte** - alles darunter entsteht beim Entfalten auf der
  Gefechtskarte. Gliederungen (Kapitel I) und Aufstellung (F1) muessen das hergeben.
- **See und Luft** bleiben ausserhalb des Gefechtsraums aggregiert; Kapitel B und C liefern das, was im Gefecht
  sichtbar ist. Die Entscheidung in `CONCEPT_SEA.md` §10 Nr. 5 (Besatzung nur zahlenmaessig) passt dazu.
- **Platzhalter bleiben gekennzeichnet**, Grafik darf die Massensimulation nicht verhindern (Kapitel S haelt sich
  daran).

---

# Langfristige Spielvision und Entwicklungsplanung

## 1. Gesamtvision

Das Spiel soll sich vom taktischen militärischen Sandbox-RTS zu einer zusammenhängenden globalen Militärsimulation entwickeln. Ausgangspunkt bleibt das bereits weit entwickelte Schlachtensystem. Langfristig verbindet das Spiel drei Ebenen:

1. **Taktische Ebene:** Führung einzelner Soldaten, Fahrzeuge und kleiner Verbände auf einer Gefechtskarte.
2. **Operative Ebene:** Führung von Bataillonen und größeren Verbänden, Planung von Angriffen, Verteidigungen, Verzögerungsgefechten, Gegenstößen und Reserven.
3. **Strategische Ebene:** Führung eines Staates auf einer persistenten Weltkarte mit Streitkräften, internationaler Politik, Ressourcen, Infrastruktur und Logistik.

Die Ebenen dürfen nicht als voneinander getrennte Spiele funktionieren. Strategische Entscheidungen bestimmen, welche Kräfte und Ressourcen in einem Gefecht verfügbar sind. Umgekehrt verändern Verluste, Munitionsverbrauch, beschädigte Fahrzeuge und Geländegewinne einer Schlacht unmittelbar den Zustand der Weltkarte.

Realismus soll glaubwürdige Entscheidungen ermöglichen, darf aber nicht zu unnötigem Mikromanagement führen. Je weiter ein Vorgang vom unmittelbaren Schwerpunkt des Spielers entfernt ist, desto stärker darf er aggregiert simuliert werden.

---

## 2. Gemeinsames Ebenen- und Simulationsmodell

Jeder relevante Soldat, jedes Fahrzeug und jeder militärische Verband besitzt einen persistenten Zustand. Die Spielebenen verwenden keine voneinander unabhängigen Datenbestände, sondern stellen denselben Zustand mit unterschiedlicher Auflösung dar:

- **Weltkarte:** Bataillone und größere Verbände
- **Operative Simulation:** Frontabschnitte, Aufträge, Versorgung und Einsatzbereitschaft
- **Gefechtskarte:** Kompanien, Züge, Gruppen, Soldaten und einzelne Fahrzeuge
- **Entfernte oder nicht spielrelevante Vorgänge:** aggregierte mathematische Simulation

Der Wechsel zwischen diesen Darstellungsformen darf keine Einheiten duplizieren, Verluste zurücksetzen oder Ressourcen neu erzeugen. Dauerhafte IDs verbinden die Einheiten über alle Simulationsebenen hinweg.

Auf der Weltkarte ist das **Bataillon die kleinste regulär direkt geführte Kampfeinheit**. Untergeordnete Kompanien, Züge, Gruppen, Soldaten und Fahrzeuge bleiben Bestandteil seiner Gliederung, werden dort jedoch nicht als eigene Kartenelemente dargestellt. Beim Übergang auf eine Gefechtskarte wird das Bataillon anhand seines tatsächlichen Zustands in diese Bestandteile entfaltet.

---

## 3. Entwicklungsphasen

### Version 0.0.0 bis 0.1.0 – Grundlegendes Schlachtensystem

Ziel ist ein technisch stabiles und vollständig spielbares Grundsystem für militärische Gefechte.

Kernfunktionen:

- Auswahl und Steuerung von Einheiten
- militärische Organisationsstrukturen
- Bewegung, Wegfindung und Befehlsausführung
- Kampf- und Schadensberechnung
- Infanterie und erste Fahrzeuge
- Munition und grundlegende Versorgung
- gegnerische Einheiten und einfache Gefechts-KI
- Speicherung wichtiger Einheiten- und Gefechtszustände
- Debug-, Test- und Profiling-Werkzeuge

Am Ende dieser Phase muss eine begrenzte Schlacht von Beginn bis Ende spielbar sein. Version 0.1.0 markiert den ersten stabilen technischen Meilenstein.

### Version 0.1.0 bis 0.2.0 – Taktische Ebene

Das technische Schlachtensystem wird zu einem glaubwürdigen taktischen Spiel erweitert. Soldaten, Fahrzeuge, Trupps und kleinere Verbände sollen abhängig von Auftrag, Umgebung und Feindlage selbstständig handeln.

Zu den Fähigkeiten gehören:

- Formationen einnehmen und halten
- Deckung suchen und nutzen
- Gefahrenbereiche erkennen und vermeiden
- Feuerstellungen auswählen
- Ziele priorisieren
- Munition verwalten
- Verwundete berücksichtigen
- Stellungswechsel und Rückzüge durchführen
- Fahrzeuge sinnvoll besetzen und einsetzen
- auf unerwarteten Feindkontakt reagieren

Die KI soll taktische Aufträge wie Vorrücken, Angreifen, Verteidigen, Überwachen, Aufklären, Flankieren, Unterdrücken, Ausweichen, Rückzug und Versorgung verstehen. Sie entscheidet innerhalb vorgegebener Grenzen selbstständig über die konkrete Ausführung.

Version 0.2.0 ist erreicht, wenn Gefechte durch nachvollziehbare Einheitenentscheidungen, Formationen, Deckungsnutzung und taktisches Zusammenwirken glaubwürdig funktionieren.

### Version 0.2.0 bis 0.3.0 – Operative Ebene

Diese Phase führt die Planung und Führung größerer Verbände ein. Die operative KI erhält Auftrag, Einsatzraum und verfügbare Kräfte und entwickelt daraus einen Plan für untergeordnete Verbände.

Mindestens folgende Operationsarten werden unterstützt:

- Angriff
- Verteidigung
- Verzögerungsgefecht
- Gegenangriff oder Gegenstoß
- Rückzug
- Halten eines Raumes
- Bildung und Einsatz von Reserven

Die Planung berücksichtigt Kräfteverhältnis, Gelände, Verkehrswege, Feindlage, Frontbreite, Schwerpunktbildung, Flankenschutz, Reserven, Versorgung, Verluste, Einsatzbereitschaft, Zeitvorgaben sowie Rückzugs- und Auffangstellungen.

Der Spieler verwendet grundsätzlich dieselben Werkzeuge wie die KI. Er kann detaillierte Befehle erteilen oder einer untergeordneten Führung größere Handlungsspielräume überlassen.

### Version 0.3.0 bis 0.4.0 – Verbindung und Stabilisierung

Diese Phase schafft die technische Brücke zwischen Schlachten und der späteren Weltkarte.

Zentrale Aufgaben:

- einheitliches Datenmodell für Soldaten, Fahrzeuge und Verbände
- dauerhafte IDs
- Speicherung von Verlusten, Schäden, Munition, Erfahrung und Moral
- Übergabe von Verbänden zwischen strategischer und taktischer Simulation
- persistente Gefechts- und Kampagnenzustände
- stabiles Speicher- und Ladesystem
- automatische und manuelle Gefechtsauflösung
- Erzeugung taktischer Aufstellungen aus strategischen Verbänden
- Rückübertragung der Schlachtergebnisse

Version 0.4.0 ist erreicht, wenn aus einem übergeordneten Zustand eine Schlacht erzeugt und ihr vollständiges Ergebnis zuverlässig zurückgegeben werden kann.

### Version 0.4.0 bis 0.5.0 – Endgültige Spielstruktur

In dieser Phase entsteht die langfristige Menü- und Modusstruktur.

Das Hauptmenü umfasst mindestens:

- Freies Spiel
- Gefechtskampagnen
- Benutzerdefiniertes Gefecht
- Spiel laden
- Einstellungen
- Mitwirkende
- Spiel beenden

Das derzeitige Hauptmenü des Schlachtensystems wird zum Menü des Modus **Benutzerdefiniertes Gefecht**. Dort werden unter anderem Karte, Fraktionen, Verbände, Startpositionen, Teams, Ressourcen, Tageszeit, Wetter, Siegbedingungen, KI-Verhalten und optionale Regeln festgelegt.

Gefechtskampagnen bestehen aus einer begrenzten Folge verbundener Schlachten, zwischen denen Verluste, Einheitenzustände und Entscheidungen übernommen werden können.

### Version 0.5.0 bis 0.6.0 – Strategische Weltkarte und freies Spiel

Das freie Spiel verbindet eine globale Weltkarte mit den operativen und taktischen Gefechten. Der Spieler führt einen Staat oder eine vergleichbare politische Struktur. Staaten besitzen Streitkräfte, Gebiete, Ressourcen, politische Beziehungen, Infrastruktur und strategische Ziele.

Der erste Datenstand orientiert sich vorläufig an der Welt des Jahres 2022. Er dient als definierter Ausgangspunkt und nicht als Anspruch auf eine in allen Einzelheiten vollständige historische Simulation.

#### Version 0.5.1 – Weltkarte, Regionen und reale Infrastruktur

Die Weltkarte bildet Länder, Regionen, Provinzen, Staatsgrenzen, wichtige Städte, Landflächen, Küsten und Seegebiete ab. Grenzen und kontrollierte Gebiete können sich durch militärische Operationen dynamisch verändern.

Logistik und militärisch relevante Infrastruktur sollen sich in sinnvoll vereinfachter Form an der realen Welt orientieren. Dazu gehören insbesondere:

- Straßen- und Autobahnnetze
- Eisenbahnstrecken, Bahnknoten und unterschiedliche Spurweiten
- Brücken, Tunnel, Gebirgspässe und Engstellen
- Seehäfen, Marinebasen und Umschlagkapazitäten
- Flughäfen, Militärflugplätze und geeignete Ausweichplätze
- Flüsse, Kanäle und schiffbare Wasserwege
- Treibstofflager, Pipelines und wichtige Energienetze
- Depots, Logistikzentren und militärische Stützpunkte
- Industriegebiete und ausgewählte Produktionskapazitäten
- Grenzübergänge und strategische Verkehrsknoten

Lage, Art und grundsätzliche Bedeutung dieser Infrastruktur sollen reale Gegebenheiten abbilden, soweit zuverlässige Daten verfügbar und für das Spiel sinnvoll sind. Exakte zivile Detaildaten sind nicht erforderlich. Maßstab, Kapazitäten und Entfernungen dürfen für Spielbarkeit und Performance abstrahiert werden, müssen aber geografische und logistische Zusammenhänge glaubwürdig erhalten.

Reale Infrastruktur beeinflusst Bewegung, Nachschub, Verstärkung, strategische Mobilität und die Wahl militärischer Ziele. Die Beschädigung, Eroberung oder Blockade eines Hafens, einer Brücke, eines Bahnknotens oder eines Flugplatzes muss spürbare Folgen besitzen. Reparatur, Umleitung und Wiederaufbau sollen möglich sein.

#### Version 0.5.2 – Staaten und militärische Strukturen

Staaten werden als spielbare oder KI-gesteuerte Akteure eingeführt. Sie besitzen Staatsgebiet, politische Führung, diplomatische Beziehungen, Ressourcen, militärische Organisation, strategische Ziele sowie kontrollierte Infrastruktur.

Die Streitkräfte werden datengetrieben beschrieben. Dazu gehören Teilstreitkräfte, Divisionen, Brigaden, Bataillone, Standorte, Personal, Fahrzeuge, Waffensysteme, Reserven, Ausbildungsstand, Einsatzbereitschaft und logistische Kapazitäten. Zunächst können Strukturen angelegt werden, ohne alle Werte vollständig auszufüllen.

#### Version 0.5.3 – Internationales Politiksystem

Das erste Politiksystem umfasst diplomatische Beziehungen, Bündnisse, Neutralität, Spannungen, Konflikte, Kriegserklärungen, Friedensvereinbarungen, Zugangs- und Durchmarschrechte, politische Ziele und die KI-Bewertung anderer Staaten.

Das System bleibt zunächst bewusst begrenzt. Eine vollständige Politik-, Wirtschafts- oder Gesellschaftssimulation ist für diesen Meilenstein nicht erforderlich.

#### Version 0.5.4 – Ressourcen und strategische Logistik

Eingeführt werden Personal, Munition, Treibstoff, Ersatzteile, medizinische Versorgung, Ausrüstung, Transportkapazität sowie ausgewählte industrielle und logistische Kapazitäten.

Ressourcen werden an konkreten Orten gelagert, entlang realer oder glaubwürdig abstrahierter Verkehrswege transportiert und von Verbänden verbraucht. Nachschub hängt unter anderem von Entfernung, Streckenkapazität, Transportmitteln, Umschlagpunkten, Gelände, gegnerischer Einwirkung und Zustand der Infrastruktur ab.

Unterbrochene Bahnlinien, zerstörte Brücken, blockierte Häfen, beschädigte Flugplätze und bedrohte Straßen müssen militärische Operationen beeinflussen. Entfernte Transporte dürfen aggregiert simuliert werden, solange Position, Zeit, Kapazität, Verbrauch, Verluste und Unterbrechungen korrekt berücksichtigt werden.

#### Version 0.5.5 – Militärische Einheitenwerte

Eine begrenzte Auswahl von Staaten und Verbänden erhält belastbare Werte für Personal, Gliederung, Bewaffnung, Fahrzeuge, Beweglichkeit, Feuerkraft, Schutz, Reichweite, Versorgung, Ausbildung, Moral und Einsatzbereitschaft.

Alle Werte werden datengetrieben gespeichert. Staaten- oder einheitenspezifische Sonderwerte dürfen nicht fest im Kerncode hinterlegt werden.

#### Version 0.5.6 – Fronten und Schlachtauslösung

Im Krieg entstehen entlang umkämpfter Gebiete dynamische Frontabschnitte. Ein Frontabschnitt enthält geografische Ausdehnung, kontrollierende Seiten, beteiligte Verbände, Gelände, Infrastruktur, Versorgungslage, Aufklärungsstand, Gefechtsintensität, Ziele und Reserven.

Der Spieler weist Bataillone und größere Verbände Frontabschnitten zu. Mögliche Aufträge sind Front halten, verteidigen, Angriff vorbereiten, angreifen, verzögern, aufklären, Reserve bilden, Gegenangriff vorbereiten und Rückzug decken.

Treffen gegnerische Kräfte aufeinander, kann das Gefecht taktisch gespielt, der KI überlassen oder aggregiert berechnet werden. Alle Auflösungsarten berücksichtigen mindestens Kräfteverhältnis, Gelände, Auftrag, Versorgung, Moral, Einsatzbereitschaft und Unterstützung.

Version 0.6.0 ist erreicht, wenn mindestens ein regionaler Konflikt als zusammenhängende strategische Sandbox spielbar ist. Eine vollständige Abbildung aller Staaten und Streitkräfte ist dafür nicht erforderlich; die Architektur muss ihre spätere Ergänzung jedoch erlauben.

### Version 0.6.0 bis 0.7.0 – Kampagnen

Auf Grundlage der strategischen Sandbox entstehen historische, alternative oder fiktive Kampagnen, beispielsweise zum Krieg zwischen Russland und der Ukraine, zu einem Konflikt mit Beteiligung des Iran oder zu regionalen Grenzkonflikten.

Eine Kampagne definiert beteiligte Staaten, Zeitraum, Ausgangslage, politische Bedingungen, Verbände, Startpositionen, Ressourcen, Versorgung, Ziele, Verstärkungen, Ereignisse und Siegbedingungen.

Reale Konflikte werden sachlich und ohne propagandistische Darstellung behandelt. Das Spiel unterscheidet klar zwischen belegten Ausgangsdaten, spielerischen Vereinfachungen und fiktiven Entwicklungen.

---

## 4. Frontsystem und Angriffsplanung

Der Spieler führt auf der Weltkarte Bataillone und größere Verbände. Für einen Angriff wählt er die beteiligten Kräfte aus, erteilt einen Angriffsauftrag und legt mindestens Ausgangsraum, Angriffsrichtung oder Angriffsachse, Ziel, Zeitpunkt, Schwerpunkt, Reserve, erlaubtes Verhalten und Abbruchbedingungen fest.

Optional können Artillerie, Pioniere, Aufklärung, Luftunterstützung, Luftverteidigung, elektronische Kampfführung, maritime Feuerunterstützung, amphibische Kräfte und zusätzliche Logistik zugewiesen werden.

Die verteidigende Seite erhält abhängig von Aufklärung, Bereitschaft und Vorwarnzeit Gelegenheit, Kräfte aufzustellen oder vorbereitete Stellungen zu beziehen.

---

## 5. Übergang in die Gefechtskarte

Wird ein Gefecht taktisch ausgetragen, wechselt das Spiel in ein eigenes Unreal-Engine-Level. Vorher wird ein serialisierbares **Gefechts- oder Battle-Package** erzeugt.

Es enthält mindestens:

- beteiligte Bataillone und Unterstützungskräfte
- vollständige Gliederung der untergeordneten Einheiten
- tatsächliche Personalstärken
- Fahrzeuge und Waffensysteme
- Munition, Treibstoff und Versorgung
- Schäden und frühere Verluste
- Moral, Erfahrung und Einsatzbereitschaft
- Auftrag, Angriffsrichtung und Ziele
- Verteidigungsstellungen
- Gelände, Infrastruktur, Wetter und Tageszeit
- verfügbare Feindinformationen
- Verstärkungen, Unterstützungsmissionen und Rückzugswege

Die Gefechtskarte wird anhand des betroffenen Weltkartengebiets ausgewählt oder erzeugt. Gelände, Ortschaften, Straßen, Gewässer und wichtige Infrastruktur sollen dem entsprechenden Gebiet glaubwürdig entsprechen.

Auf der Gefechtskarte wird ein Bataillon in Kompanien, Züge, Gruppen, Soldaten, Fahrzeuge und organische Unterstützung entfaltet. Dabei entstehen keine neuen Ressourcen: Der taktische Zustand muss dem tatsächlichen Weltkartenzustand entsprechen.

Nach Abschluss oder Abbruch werden Gefallene, Verwundete, Vermisste, Gefangene, Fahrzeugverluste, Schäden, Munitionsverbrauch, Moral, Erfahrung, erbeutete Ausrüstung, beschädigte Infrastruktur, Geländegewinne und Rückzugsbewegungen an die Weltkarte zurückgegeben.

Ein geschwächtes Bataillon bleibt als derselbe persistente Verband bestehen. Es kann zurückgezogen, aufgefüllt, neu ausgerüstet, zusammengelegt oder aufgelöst werden.

---

## 6. See- und Luftkrieg

See- und Luftoperationen werden grundsätzlich aggregiert und mathematisch simuliert, wenn sie keinen unmittelbaren Einfluss auf ein spielbares Bodengefecht haben. Der Schwerpunkt des Spiels bleibt der Landkrieg und das verbundene Gefecht.

Die aggregierte Berechnung berücksichtigt Kräfte, Aufklärung, Reichweiten, Bewaffnung, Ausbildung, Einsatzbereitschaft, Munition, Treibstoff, Wetter, Überraschung, Führung, elektronische Kampfführung, Luftverteidigung, Rückzugsmöglichkeiten und Unterstützung. Sie darf nicht nur aus einem einfachen Vergleich zweier Gesamtwerte bestehen.

Rein maritime Vorgänge wie Flottengefechte, Konvoischutz, Blockaden, U-Boot-Operationen und Angriffe auf entfernte Seeziele werden auf der Weltkarte aufgelöst. Rein luftgestützte Vorgänge wie Luftüberlegenheit, Abfangen, strategische Luftangriffe, Luftaufklärung und Angriffe auf entfernte Flugplätze werden ebenfalls aggregiert simuliert.

See- und Luftkräfte werden Teil der spielbaren Gefechtskarte, wenn sie das Bodengefecht direkt beeinflussen. Dazu gehören:

- Luftnahunterstützung
- taktische Luftangriffe
- Hubschrauberoperationen
- Luftlandungen
- Lufttransport in das Gefechtsgebiet
- Gefechtsfeldaufklärung
- maritime Feuerunterstützung
- amphibische Landungen
- Küstenverteidigung
- Evakuierungen über Luft oder See
- Schiffe innerhalb des unmittelbaren Gefechtsraums

Operationen können hybrid aufgelöst werden. Bei einer amphibischen Operation werden etwa Anmarsch, Aufklärung und entfernte Seegefechte aggregiert simuliert, während Landung, Küstenkampf und Bildung des Brückenkopfs taktisch gespielt werden.

---

## 7. Grafische Inhalte

Grafische Modelle werden parallel zur technischen Entwicklung integriert und bilden keine einzelne abgeschlossene Versionsphase. Dazu gehören Soldaten, Uniformen, Ausrüstung, Waffen, Fahrzeuge, Schiffe, Luftfahrzeuge, Gebäude, Infrastruktur, Geländeobjekte, Effekte, Benutzeroberfläche und strategische Kartendarstellung.

Bis zur Stabilisierung der jeweiligen Systeme werden klar gekennzeichnete Platzhalter verwendet. Modelle benötigen definierte Anforderungen für Maßstab, Kollision, LOD, Materialien, Animationen, Befestigungspunkte, Schadenszustände, Fraktionsvarianten, Performance und Lizenz. Grafische Qualität darf die angestrebte Massensimulation nicht verhindern.

---

## 8. Übergreifende Entwicklungsgrundsätze

### Datengetriebene Entwicklung

Staaten, Verbände, Einheiten, Fahrzeuge, Waffen, Ressourcen, Infrastruktur und Kampagnen werden möglichst vollständig über Daten definiert. Neue Inhalte sollen ohne Änderung des Kerncodes ergänzt werden können.

### Begrenzter Vertikalschnitt vor globaler Vollständigkeit

Die Systeme werden zunächst mit wenigen Staaten, Regionen, Verbänden und Einheitentypen vollständig funktionsfähig gemacht. Erst danach wird der Umfang erweitert. Die sofortige Detailerfassung aller Staaten und Streitkräfte würde die Entwicklung verzögern und die Prüfung der Kernsysteme erschweren.

### Reale Grundlage mit spielbarer Abstraktion

Geografie, militärische Gliederungen, Infrastruktur und Logistik orientieren sich an überprüfbaren realen Gegebenheiten. Wo vollständige Genauigkeit nicht möglich oder spielerisch nicht sinnvoll ist, werden Daten transparent abstrahiert. Die Abstraktion darf die wesentlichen geografischen, operativen und logistischen Zusammenhänge nicht verfälschen.

### Messbare Meilensteine

Jede Version benötigt klar definierte Funktionen, reproduzierbare Tests, Performance-Ziele, Speicher- und Ladetests, dokumentierte Datenformate und eindeutige Abnahmekriterien. Eine Phase gilt erst als abgeschlossen, wenn ihre Kernsysteme gemeinsam in einem spielbaren Ablauf funktionieren.

### Skalierbare Simulation

Nahe und unmittelbar relevante Kräfte werden detailliert dargestellt. Entfernte Vorgänge erhalten reduzierte Aktualisierungsraten oder werden aggregiert simuliert. Der Wechsel muss deterministisch erfolgen und wichtige Zustände vollständig bewahren.
