# WK9 – Kampagnenvertrag und persistenter Kampagnenlauf

## 1. Ziel

WK9 baut auf der abgeschlossenen regionalen WK8-Sandbox auf und führt eine Kampagne als übergeordneten,
versionierten Vertrag ein. Eine Kampagne besteht nicht aus voneinander getrennten Gefechten oder neu erzeugten
Sandbox-Spielständen: Sie führt denselben strategischen Weltzustand über Kapitel, Entscheidungen, Gefechte und
Zwischenstände fort.

Der erste Vertical Slice bleibt fiktiv. Historische oder laufende reale Konflikte folgen erst, wenn Quellenstand,
Datenqualität, neutrale Darstellung und Trennung von belegter Ausgangslage, spielerischer Vereinfachung und
fiktiver Entwicklung technisch sichtbar erzwungen werden können.

## 2. Meilensteine

| Nr. | Kurze Beschreibung | Abnahme |
|---|---|---|
| **WK9-M1 – Kampagnenpaket und Sessionvertrag** | Versioniertes Paket bindet Weltkarte, Streitkräfte, Politik, Logistik, Einheitenwerte, Operationen und WK8-Szenarien; ein persistenter Kampagnenvertrag speichert Kampagne, Spielerakteur, Seed und Fortschritt. | Paketvalidierung, JSON-Rundlauf und Migration einer WK8-Session ohne erfundene Kampagne. |
| **WK9-M2 – Kampagnenstart und Prolog** | Auswahl von Kampagne, Seite und Schwierigkeit erzeugt atomar den ersten strategischen Zustand und einen erklärbaren Prolog. | Identische Auswahl erzeugt bytegleichen Start; ungültige Kombinationen verändern keinen vorhandenen Spielstand. |
| **WK9-M3 – Kapitel, Phasen und Übergänge** | Datengetriebene Kapitel definieren Zeitraum, Ziele, erlaubte Übergänge sowie Eintritts- und Abschlussbedingungen. | Ein Kapitel wird genau einmal betreten und abgeschlossen; Übergänge sind reproduzierbar und revisionsgebunden. |
| **WK9-M4 – Zustandsübernahme zwischen Kapiteln** | Verbände, Verluste, Versorgung, Politik, Infrastruktur, Kontrolle, Fronten und offene Aufträge bleiben über Kapitelgrenzen erhalten. | Übergang erzeugt keine Ressourcen oder Verbände; Save/Load vor und nach der Grenze ergibt denselben Zustand. |
| **WK9-M5 – Entscheidungen und Verzweigungen** | Spielerentscheidungen und autorisierte KI-Entscheidungen wählen datengetriebene Pfade mit sichtbaren Voraussetzungen und Folgen. | Entscheidung ist append-only, idempotent und nutzt keine unbekannten gegnerischen Detaildaten. |
| **WK9-M6 – Kampagnenziele, Wertung und Epilog** | Kapitelziele speisen übergeordnete Kampagnenziele, gewichtete Wertung und einen nachvollziehbaren Epilog. | Kampagnenabschluss tritt genau einmal ein und erklärt Ausgang, erfüllte Ziele, wichtige Entscheidungen und Verluste. |
| **WK9-M7 – Kampagnenoberfläche und Spielstände** | Kampagnenwahl, Kapitelübersicht, Entscheidungsverlauf, Fortsetzen und Abschluss stehen im linken Arbeitsbereich; Save-Slots zeigen Kampagnenmetadaten. | Kein zweiter UI-Zustand; Arbeitsfenster links und reine Kartenoverlays rechts bleiben erhalten. |
| **WK9-M8 – Fiktiver regionaler End-to-End-Slice** | Eine kurze mehrkapitelige Kampagne durchläuft strategische Zeit, Ereignisse, mindestens eine Verzweigung und alle drei Gefechtswege. | Vollständiger Lauf mit Mid-Campaign-Save/Load, deterministischer Wiederholung, Leistungsbudgets und Sichttest. |

## 3. Kernverträge

### 3.1 Statische Definition

`FMilCampaignPackage` enthält ausschließlich Definitionen:

- stabile Paket-ID, Revision und Quellen;
- Bindungen an WK2 bis WK8;
- Kampagnendefinitionen mit Zeitraum, spielbaren Akteuren und Schwierigkeit;
- Kapitel mit Eintrittsbedingungen, Zielen, Ereignissen und erlaubten Folgezielen;
- Entscheidungsdefinitionen mit sichtbaren Voraussetzungen und Folgen;
- übergeordnete Kampagnenziele, Gewichtung und Epilogdefinitionen;
- Kennzeichnung `Documented`, `Derived`, `Approximate` oder `Fictional` für inhaltliche Daten.

Definitionen werden nicht in den Spielstand kopiert. Ein Save bindet Paket-ID und Revision und hält nur den
veränderlichen Zustand.

### 3.2 Laufender Zustand

`FMilCampaignSessionContract` ergänzt die bestehende `FMilWorldMapSession` um:

- Kampagnen-, Spielerakteur- und Schwierigkeits-ID;
- Kampagnen-Seed und Lebenszyklus;
- aktives Kapitel und Kapitelrevision;
- append-only Kapitelübergänge und Entscheidungen;
- Kampagnenzielzustände, Abschluss, Ergebnis und Epilogbeleg.

Die `FMilWorldMapSession` bleibt die einzige Wahrheit für Verbände, Ressourcen, Politik, Infrastruktur, Kontrolle,
Fronten, Aufträge und Gefechte. Der Kampagnenvertrag verweist auf diesen Zustand, dupliziert ihn aber nicht.

## 4. Kapitelübergang

Ein Übergang läuft als Copy-validate-commit-Transaktion:

1. Abschlussbedingungen des aktuellen Kapitels aus dem bestätigten Zustand auswerten.
2. Erlaubte Folgezweige stabil nach ID bestimmen.
3. Spielerentscheidung oder deterministische Regel autorisieren.
4. Fällige kapitelgebundene Ereignisse über vorhandene Befehlsgrenzen anwenden.
5. Ziele und Sichtbarkeit des Folgekapitels aktivieren.
6. Gesamtzustand validieren und erst danach veröffentlichen.

Kapitelübergänge dürfen keine Verwaltungsgeometrie verändern und keine verlorenen Kräfte oder verbrauchten
Ressourcen wiederherstellen. Notwendige Verstärkungen sind explizite, protokollierte Ereignisse.

## 5. Entscheidungen und Informationsgrenzen

- Voraussetzungen werden ausschließlich aus bestätigten eigenen oder freigegebenen bekannten Werten geprüft.
- Eine Entscheidung besitzt stabile ID, Revision, Akteur, Zeitpunkt, sichtbare Optionen und Begründung.
- Verdeckte Folgen dürfen im Paket definiert sein, aber die Oberfläche zeigt nur zu diesem Zeitpunkt bekannte
  Informationen.
- Wiederholung derselben Entscheidungs-ID erzeugt keine zweite Wirkung.
- KI benutzt dieselben Autorisierungsgrenzen wie der Spieler.

## 6. Reale Kampagnen

WK9 liefert die technische Grundlage, aber noch keine Kampagne zu einem laufenden realen Krieg. Für spätere reale
Pakete gelten zusätzlich:

- jede Ausgangsangabe besitzt Quelle und Datenstand;
- umstrittene Kontrolle bleibt ein dynamischer Layer und wird nicht als Verwaltungsgrenze dargestellt;
- belegte Ausgangslage, abgeleitete Näherung und fiktiver Spielverlauf sind sichtbar getrennt;
- keine propagandistische Sprache, keine erfundenen Behauptungen über reale Personen und keine scheinpräzisen
  unbekannten Streitkräftewerte;
- reale Inhalte bleiben austauschbare Datenpakete und erzeugen keine Sonderlogik im Kerncode.

## 7. Oberfläche

Der Kampagnenbereich ergänzt den linken Arbeitsbereich oberhalb von Politik, Militär, Operationen und Logistik:

- Kampagnenauswahl und Fortsetzen;
- aktives Kapitel mit Zeitraum und Fortschritt;
- sichtbare Kapitel- und Kampagnenziele;
- offene Entscheidungen mit Voraussetzungen;
- bisheriger Entscheidungs- und Übergangsverlauf;
- Abschlussbericht und Epilog.

Die rechte Leiste bleibt ausschließlich Kartenoverlays vorbehalten. Overlayzustand wird nicht gespeichert und
verändert keine Simulation.

## 8. Test- und Leistungsbudgets

- Paketladen und Validierung: höchstens 250 ms für den regionalen Piloten;
- Kapitelübergang: höchstens 100 ms ohne Save-Schreibzeit;
- UI-Ableitung: höchstens 4 ms;
- vollständiger Pilotlauf: höchstens 10 Sekunden;
- zusätzlicher Kampagnenzustand: höchstens 4 MiB gegenüber derselben WK8-Ausgangssession;
- deterministischer Lauf: gleicher Zustand, gleiche Paketrevisionen und gleicher Seed ergeben bytegleiches JSON.

Die Regression muss Start, Übergang, Verzweigung, alle Gefechtswege, Mid-Campaign-Save/Load, Abschluss,
Migration, Idempotenz und manipulierte Referenzen abdecken.

## 9. Bewusste Grenzen von WK9

- kein Multiplayer;
- kein prozedural erzeugter Erzähltext;
- keine dynamische Änderung von Verwaltungsregionen;
- keine weltweite historische Datenbank;
- kein reales Kampagnenpaket ohne gesonderte Quellen- und Neutralitätsprüfung;
- keine neuen Binärassets als Voraussetzung des Kernvertrags.

## 10. Empfohlene Startentscheidungen

Sofern der Benutzer nichts anderes festlegt, gelten für die Umsetzung:

1. fiktiver regionaler Pilot mit zwei spielbaren Seiten;
2. drei kurze Kapitel in einer durchgehenden Weltkartensession;
3. eine sichtbare Entscheidung mit zwei echten Folgezweigen;
4. Kampagnenabschluss über Ziele und Kapitelzustand, nicht über Skriptsonderfälle;
5. Sessionformat 22 als erste Kampagnenmigration;
6. textbasierte JSON-Pakete und keine Binärassetänderung in WK9-M1.

Als nächster Umsetzungsschritt folgt **WK9-M1 – Kampagnenpaket und Sessionvertrag**.

## 11. WK9-M1 – umgesetzt am 29.11.2026

- `FMilCampaignPackage` bindet die revisionsgebundenen WK2–WK8-Pakete und enthält Quellen sowie den ersten
  fiktiven regionalen Kampagnenpiloten. Definition und Datenqualität bleiben im textbasierten JSON-Paket.
- `FMilCampaignSessionContract` persistiert Paket, Kampagne, Spielerakteur, Schwierigkeit, Seed und Zeitraum. M1
  erzeugt bewusst nur `Configured`; Weltzustand, Prolog und erstes Kapitel werden erst in M2 atomar gestartet.
- `BuildCampaignSessionContract` akzeptiert ausschließlich im Paket erlaubte Kombinationen und ersetzt bei einer
  Ablehnung keinen vorhandenen Vertrag.
- Sessionformat 22 ergänzt den Kampagnenvertrag. Eine Format-21-WK8-Session migriert mit deaktiviertem
  Kampagnenvertrag; Kampagnenwahl oder Fortschritt werden nicht erfunden.
- `MilSim.WorldMap.WK9.CampaignContract` prüft WK2–WK8-Bindungen, fiktive Kennzeichnung, Paket-JSON,
  Auswahlvertrag, Format-22-Save/Load und 21→22-Migration. Build, 1/1 WK9-Test und 68/68 Weltkarten-Tests sind
  grün.
- Keine Binärassets wurden verändert. Als Nächstes folgt **WK9-M2 – Kampagnenstart und Prolog**.

## 12. WK9-M2 – umgesetzt am 29.11.2026

Kurzbeschreibung: Eine gültige Kampagnenauswahl erzeugt atomar denselben strategischen Ausgangszustand wie das
gebundene WK8-Szenario, aktiviert den Kampagnenvertrag und liefert einen datengetriebenen, erklärbaren Prolog.

- `StartCampaignSession` arbeitet als Copy-validate-commit-Transaktion. Session und Prolog werden erst ersetzt,
  nachdem WK2–WK9-Bindungen, WK8-Spielstart und der vollständige Kandidatenzustand validiert wurden.
- Das Paket definiert initiales Kapitel, Prolog-ID, Titel, Zusammenfassung und Briefingzeilen. Der Spielstand hält
  nur stabile IDs, Startzeit und Kapitelrevision; Texte werden nach Save/Load aus der Paketrevision rekonstruiert.
- Der Prolog erklärt Kampagne, Spielerakteur, Schwierigkeit, Ausgangsszenario und Zeitraum, ohne gegnerische
  Detailwerte oder einen zweiten Weltzustand zu erzeugen.
- Sessionformat 23 erweitert den Startbeleg. Eine konfigurierte Format-22-Kampagne bleibt bei der Migration
  erhalten; Format 21 bleibt kampagnenlos.
- Identische Auswahl und Seed erzeugen bytegleiches Session-JSON. Manipulierte Paketbindungen verändern weder
  vorhandenen Spielstand noch Prologausgabe.
- Editor-Build, 2/2 WK9-Tests und 69/69 Weltkarten-Tests sind grün. Keine Binärassets wurden verändert. Als
  Nächstes folgt **WK9-M3 – Kapitel, Phasen und Übergänge**.

## 13. WK9-M3 – umgesetzt am 01.12.2026

Kurzbeschreibung: Drei datengetriebene Kapitel strukturieren den Kampagnenlauf in Prolog, Vorbereitung und
Operationen. Bedingungen und erlaubte Folgekanten steuern reproduzierbare, atomare Übergänge.

- Kapitel definieren Phase, Zeitraum, Ziele, Eintritts- und Abschlussbedingungen sowie erlaubte Folgekapitel.
- `TransitionCampaignChapter` wertet ausschließlich den bestätigten Sessionzustand aus und arbeitet als
  Copy-validate-commit-Transaktion.
- Die append-only `ChapterTransitions`-Historie bindet Revision, Quell- und Zielkapitel, Zeitpunkt und Begründung.
  Ein Kapitel kann dadurch nur einmal betreten werden.
- Format 24 materialisiert für laufende Format-23-Sessions ausschließlich den bereits belegten initialen Eintritt;
  kein Folgekapitel wird erfunden.
- Zu frühe, unbekannte, nicht erlaubte oder wiederholte Übergänge lassen Session und Ausgabe unverändert.
- Editor-Build, 3/3 WK9-Tests und 70/70 Weltkarten-Tests sind grün. Keine Binärassets wurden verändert. Als
  Nächstes folgt **WK9-M4 – Zustandsübernahme zwischen Kapiteln**.

## 14. WK9-M4 – umgesetzt am 01.12.2026

Kurzbeschreibung: Kapitelübergänge übernehmen denselben strategischen Weltzustand verlustfrei. Ein persistierter
Fingerabdruck belegt, dass ausschließlich Kampagnenmetadaten und Übergangshistorie geändert wurden.

- `BuildCampaignWorldStateFingerprint` serialisiert die vollständige Session kanonisch und entfernt nur den
  Kampagnenvertrag aus der Prüfsicht.
- `TransitionCampaignChapter` vergleicht den SHA-1-Fingerabdruck vor und nach dem Kandidatenwechsel. Jede
  unerwartete Änderung an Verbänden, Verlusten, Versorgung, Politik, Infrastruktur, Kontrolle, Fronten,
  Aufträgen oder sonstigem Sessionzustand verwirft die Transaktion.
- Erfolgreiche Übergänge speichern `bWorldStatePreserved` und den 40-stelligen Fingerabdruck im append-only
  Übergangsbeleg.
- Format 25 übernimmt Format-24-Historien ehrlich als ungeprüft; historische Erhaltungsbelege werden nicht
  nachträglich erfunden.
- Save/Load vor und nach der Grenze liefert denselben Weltzustandsfingerabdruck. Der Test prüft zusätzlich die
  Objekt- und Historienanzahlen der betroffenen Systeme.
- Editor-Build, 4/4 WK9-Tests und 71/71 Weltkarten-Tests sind grün. Keine Binärassets wurden verändert. Als
  Nächstes folgt **WK9-M5 – Entscheidungen und Verzweigungen**.
