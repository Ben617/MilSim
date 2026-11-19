# CONCEPT_WORLDMAP4.md – WK4: Internationales Politiksystem

Stand: 2026-11-05. Status: **WK4-M1 bis WK4-M8 umgesetzt; WK4 abgeschlossen**. Grundlage sind
`docs/VISION_LONGTERM.md` Version 0.5.3, der abgeschlossene WK3-Stand und die Layoutvorgabe des Benutzers vom
2026-11-03.

## 1. Ziel

WK4 macht die zwölf vorhandenen strategischen Akteure politisch handlungsfähig. Beziehungen, Bündnisse,
Neutralität, Spannungen, Konflikte, Krieg und Frieden sowie militärische Zugangs- und Durchmarschrechte werden
als persistenter, nachvollziehbarer Weltkartenzustand eingeführt.

Das System bleibt bewusst ein internationales Politiksystem und wird keine vollständige Innenpolitik,
Gesellschafts- oder Wirtschaftssimulation. Es bereitet Version 0.5.4 bis 0.5.6 vor, ohne Ressourcenfluss,
belastbare reale Streitkräftewerte oder taktische Gefechtsauslösung vorwegzunehmen.

## 2. Verbindliche Grundsätze

- keine Hexfelder oder künstlichen politischen Kartenpolygone;
- anerkannte Grenzen, Ansprüche, tatsächliche Kontrolle und politische Beziehungen bleiben getrennte Ebenen;
- umstrittene Grenzen und Fronten dürfen weiterhin Regionen durchschneiden;
- stabile Akteurs-, Beziehungs-, Vertrags-, Ziel- und Ereignis-IDs;
- statische Definitionen in textbasierten Paketen, dynamischer Zustand ausschließlich in der Session;
- alle politischen Zustandsänderungen erfolgen über geprüfte Befehlsanforderungen;
- deterministische, erklärbare KI ohne Sprachmodell oder versteckte Zufallsentscheidungen;
- reale Ausgangsdaten und fiktive Szenarioentwicklungen werden sichtbar unterschieden;
- keine diplomatische Aktion löst in WK4 ein taktisches Gefecht aus.

## 3. Umfang

### 3.1 Bestandteil von WK4

- bilaterale Beziehungen zwischen strategischen Akteuren;
- formale Friedens-, Konflikt- und Kriegszustände;
- Neutralität, Nichtangriff, Bündnis und Waffenstillstand;
- militärischer Zugang und Durchmarschrechte nach Gebiet und Verkehrsart;
- Angebote, Forderungen, Annahme, Ablehnung, Kündigung und Ablauf;
- politische Ziele und nachvollziehbare Akteursbewertung;
- revisionierte politische Ereignisgeschichte;
- deterministische politische KI mit gestaffelter Planung;
- Politikansicht, Militäransicht und politische Kartenoverlays;
- persistenter regionaler End-to-End-Slice mit den zwölf WK3-Akteuren.

### 3.2 Nicht Bestandteil von WK4

- Parteien, Wahlen, Bevölkerung, Proteste oder Regierungsbildung;
- Handel, Sanktionen, Produktion, Haushalt oder Ressourcenverbrauch;
- Geheimdienste, verdeckte Aktionen oder Desinformation;
- Vereinte Nationen oder eine allgemeine internationale Rechts- und Institutionssimulation;
- detaillierte Verhandlungsdialoge in natürlicher Sprache;
- taktische Gefechtsauslösung, Verlustberechnung oder Friedensbesetzung;
- automatische Online-Aktualisierung realer politischer Daten.

## 4. Datenmodell

### 4.1 Politisches Paket

`FMilStrategicPoliticsPackage` ist ein eigenes, versioniertes JSON-Paket und referenziert das konkrete
Streitkräftepaket. Es enthält nur statische Definitionen:

- Quellenmanifest und Qualitätsstatus;
- Beziehungs- und Vertragstypen;
- Klauseltypen für Zugang, Durchmarsch und Beistand;
- politische Zielprofile;
- Szenario-Vorlagen und ID-Aliase.

Das Paket dupliziert weder Staatsgeometrie noch Akteurs- oder Formationsdefinitionen. Akteure werden über ihre
WK3-ID referenziert.

### 4.2 Beziehungszustand

`FMilDiplomaticRelationState` besitzt eine kanonische ID aus zwei Akteurs-IDs und speichert:

- formalen Zustand `Peace`, `Conflict`, `War` oder `Ceasefire`;
- Haltung `Cooperative`, `Neutral`, `Wary`, `Hostile`;
- bekannte Faktoren für Vertrauen, Spannung und wahrgenommene Bedrohung im Bereich 0 bis 1;
- Qualitätsstatus und Sichtbarkeit für den Spieler;
- Revision, Änderungszeit, Ursache und auslösendes Ereignis.

Die formale Rechtslage wird nicht aus einem Zahlenwert abgeleitet. Hohe Spannung bedeutet nicht automatisch
Krieg; Krieg benötigt einen gültigen politischen Befehl und ein revisioniertes Ereignis.

### 4.3 Verträge

`FMilDiplomaticAgreementState` unterstützt zwei oder mehr Unterzeichner und folgende erste Typen:

- Bündnis;
- Nichtangriffspakt;
- Neutralitätsvereinbarung oder -garantie;
- Waffenstillstand;
- Friedensvereinbarung;
- militärischer Zugang;
- Durchmarschrecht.

Jeder Vertrag besitzt Beginn, optionales Ende, Kündigungsfrist, Status, Unterzeichner, Klauseln, Revision und
Ereignisgeschichte. Ein Vertrag ist keine bloße UI-Markierung: Bewegungs- und spätere Logistikbefehle fragen eine
zentrale, deterministische Berechtigungsfunktion ab.

### 4.4 Zugang und Durchmarsch

`FMilStrategicAccessClause` beschreibt:

- gewährenden und berechtigten Akteur;
- räumlichen Umfang: gesamtes kontrolliertes Gebiet, konkrete Staaten, Regionen oder Infrastrukturknoten;
- erlaubte Domänen und Verkehrsarten;
- Beginn, Ende und Widerruf;
- optionalen Zweck und maximale Kontingentklasse.

Die Prüfung verwendet tatsächliche Kontrolle aus der Session, nicht automatisch anerkannte Staatsgrenzen. Ein
Kontrollwechsel verändert deshalb den befahrbaren Raum, ohne den Vertrag oder die Verwaltungsgeometrie umzuschreiben.

### 4.5 Politische Ziele

`FMilPoliticalGoalState` referenziert Akteur, Zieltyp, Zielakteur oder Zielgebiet, Priorität, Frist, Fortschritt,
Sichtbarkeit und Qualitätsstatus. Erste Zieltypen sind:

- Frieden erhalten;
- Bündnis aufbauen oder erhalten;
- Neutralität sichern;
- Zugang oder Durchmarsch erhalten;
- Spannung abbauen;
- Gegner politisch isolieren;
- Waffenstillstand oder Frieden erreichen.

Ziele beeinflussen KI-Bewertungen, verändern aber den Weltzustand niemals ohne gültigen Befehl.

### 4.6 Angebote und Ereignisse

`FMilDiplomaticProposal` ist eine offene, beantwortbare Anfrage mit Absender, Empfängern, Vertrag/Klauseln,
Frist und Status. `FMilPoliticalEvent` bildet die unveränderliche Historie: Angebot, Annahme, Ablehnung,
Kündigung, Ablauf, Kriegserklärung, Waffenstillstand und Frieden.

## 5. Zustandsautomat und Regeln

Erlaubte Hauptübergänge:

```text
Peace ──Eskalation──> Conflict ──Kriegserklärung──> War
  ^                       │                            │
  └────Vereinbarung───────┘                            │
  └────────────Friedensvereinbarung <── Ceasefire <───┘
```

- Einseitige Kriegserklärung setzt die Beziehung revisioniert auf `War`.
- Waffenstillstand stoppt nur den politischen Kriegszustand vorübergehend; WK4 simuliert noch keine Kämpfe.
- Frieden benötigt eine angenommene Friedensvereinbarung.
- Bündnis und Nichtangriffspakt schließen Krieg zwischen denselben Akteuren aus, solange sie gültig sind.
- Vertragsbruch ist ein explizites Ereignis und kein stiller Nebeneffekt.
- Selbstbeziehungen und widersprüchliche gleichzeitige Verträge werden abgelehnt.
- Politische Aktionen verändern weder Verwaltungsregionen noch anerkannte Grenzen.

## 6. Befehlsmodell

Die Oberfläche erzeugt `FMilPoliticalCommandRequest`. Die Simulation prüft und verarbeitet den Befehl zentral.
Erste Befehle:

- Haltung ändern;
- Vertrag anbieten, annehmen, ablehnen oder kündigen;
- Zugang oder Durchmarsch anfragen und gewähren;
- Konfliktstatus erklären;
- Krieg erklären;
- Waffenstillstand oder Frieden anbieten;
- politisches Ziel aktivieren oder priorisieren.

Jede Prüfung liefert einen maschinenlesbaren Ablehnungsgrund. Die UI verändert nie direkt Beziehungs- oder
Vertragsarrays. Das ist zugleich die spätere serverautoritative Multiplayer-Grenze.

## 7. Politische KI

Der technische WK3-Controller wird nicht erweitert, sondern um einen getrennten politischen Controller ergänzt.
Er bewertet in festen Intervallen:

- formale Beziehung und gültige Verträge;
- eigene politische Ziele;
- Spannung, Vertrauen und Bedrohung;
- geografische Nachbarschaft, Ansprüche und tatsächliche Kontrolle;
- militärisches Kräfteverhältnis nur als grobe, vorhandene WK3-Kennzahl;
- offene Angebote und Fristen.

Ausgaben sind gewichtete, protokollierte Kandidaten mit erklärenden Faktoren. Gleicher Zustand, Seed und
Planungszeitpunkt ergeben dieselbe Entscheidung. Kriegserklärungen benötigen eigene hohe Schwellen, Abklingzeit
und ein explizites Ziel; die KI darf keinen Krieg aus einem einzelnen Zahlenwert ableiten.

## 8. Oberfläche und verbindliches Fensterlayout

### 8.1 Grundanordnung

Die Weltkarte bleibt in der Mitte. Politik- und Militärfenster liegen **beide links und senkrecht übereinander**.
Alle Overlay-Schalter und Legenden liegen **rechts in einer eigenen senkrechten Leiste**.

```text
┌──────────────────────────── Kopf: Zurück | Suche | Zeit | Speichern ────────────────────────────┐
│ ┌──── linker Arbeitsdock ────┐ ┌────────────── Weltkarte ──────────────┐ ┌─ Overlays rechts ─┐ │
│ │ POLITIK                    │ │                                        │ │ Staatsgrenzen     │ │
│ │ Akteur / Beziehungen       │ │                                        │ │ Verwaltung        │ │
│ │ Verträge / Angebote        │ │                                        │ │ Ansprüche         │ │
│ │ Ziele / Ereignisse         │ │                                        │ │ Kontrolle         │ │
│ ├────────────────────────────┤ │                                        │ │ Beziehungen       │ │
│ │ MILITÄR                    │ │                                        │ │ Bündnisse         │ │
│ │ Hierarchie / Formation     │ │                                        │ │ Zugang            │ │
│ │ Zustand / Auftrag          │ │                                        │ │ Spannungen        │ │
│ │ Reserve / Unterstellung    │ │                                        │ │ Infrastruktur     │ │
│ └────────────────────────────┘ └────────────────────────────────────────┘ │ Streitkräfte      │ │
│                                                                         │ Fronten           │ │
│ Status und politisches Ereignisprotokoll                                └───────────────────┘ │
└───────────────────────────────────────────────────────────────────────────────────────────────┘
```

### 8.2 Linker Arbeitsdock

- Politik steht oben, Militär darunter; beide Bereiche sind vertikal orientiert und unabhängig scrollbar.
- Beide Bereiche können eingeklappt, aber nicht auf die rechte Kartenseite verschoben werden.
- Standardbreite 360 px, begrenzt auf 28 bis 38 Prozent des Fensters.
- Ein auf der Karte gewählter Akteur aktualisiert beide Bereiche.
- Eine gewählte Formation öffnet ihre militärischen Details, ohne die politische Auswahl zu verlieren.
- Politische Aktionen sind im Politikbereich; Formationsbefehle bleiben im Militärbereich.
- Kleine Fenster verwenden eine linke vertikale Umschaltung `Politik`/`Militär`, weil beide Bereiche nicht
  sinnvoll gleichzeitig lesbar wären. Die semantische Position bleibt links.

### 8.3 Rechte Overlayleiste

- Die Leiste enthält ausschließlich Sichtbarkeit, Darstellungsmodus, Legende und Deckkraft.
- Schalter stehen vertikal; keine lange horizontale Knopfreihe über der Karte.
- Politische Overlays: Beziehungen, Bündnisse, Krieg/Konflikt, Zugang/Durchmarsch und Spannung.
- Bestehende Overlays: Grenzen, Verwaltung, Ansprüche, Kontrolle, Infrastruktur, Streitkräfte und Fronten.
- Ein Overlay darf Auswahl hervorheben, aber keinen Simulationszustand verändern.
- Mehrere kompatible Overlays dürfen gleichzeitig sichtbar sein; unvereinbare Fülloverlays werden als
  Radiogruppe behandelt, Linien- und Symboloverlays bleiben kombinierbar.

### 8.4 Auswahl und Detailfluss

1. Staat oder Formation auf der Karte wählen.
2. Linker Dock zeigt politischen Akteur und militärische Zugehörigkeit.
3. Rechter Dock steuert nur, welche Information auf der Karte liegt.
4. Politische Aktion links erzeugt eine Befehlsanforderung.
5. Ergebnis und Begründung erscheinen im unteren Ereignisprotokoll.

## 9. Kartenoverlays

- **Beziehungen:** ausgewählter Akteur färbt andere Staaten nach Haltung; keine globale mehrdeutige Vollmatrix.
- **Bündnisse:** Linien oder dezente gemeinsame Kontur, ohne Verwaltungsflächen umzuschreiben.
- **Konflikt/Krieg:** deutliches Linienmuster zwischen Akteuren und vorhandene dynamische Front separat.
- **Zugang:** erlaubte kontrollierte Gebiete und nutzbare Verkehrswege für den ausgewählten Akteur.
- **Spannung:** abgestufte, farbenblind unterscheidbare Farbe plus Symbol/Legende.

Alle politischen Overlays werden aus Sessionzustand und vorhandener Geometrie abgeleitet. Es entstehen keine
neuen politischen Polygone und keine Hexaufteilung.

## 10. Persistenz und Migration

- Startformat WK4: Sessionformat 8.
- WK3-Spielstände erhalten beim Laden neutrale, ausdrücklich unbekannte Beziehungen ohne erfundene Verträge.
- Politisches Paket wird mit ID und Revision gebunden.
- Offene Angebote, Beziehungen, Verträge, Ziele und Ereignisse werden persistiert.
- Statische Politikdefinitionen werden nicht in den Spielstand kopiert.
- Laden gegen eine andere Paketrevision wird ohne explizite Alias-/Migrationsabbildung abgelehnt.
- UI-Anordnung und eingeklappte Bereiche sind lokale Benutzereinstellungen, kein Simulationszustand.

## 11. Validierung

Der Validator sammelt mindestens folgende Fehler vollständig:

- unbekannte oder gleiche Akteure in einer Beziehung;
- doppelte kanonische Beziehung oder ungültiger Zustandsübergang;
- unbekannte Unterzeichner, Klauseln oder Zielreferenzen;
- widersprüchliche Verträge zwischen denselben Akteuren;
- unzulässige Zeiträume, Kündigungen oder Revisionsfolgen;
- Zugangsrechte auf unbekannte Regionen/Knoten oder ohne gewährenden Akteur;
- offene Angebote ohne Frist oder gültige Antwortmenge;
- politische Ereignisse ohne Ursache oder passende Zustandsrevision;
- Vertrags- oder Kriegszustand, der nicht reziprok konsistent ist.

## 12. Leistung

Budgets auf dem vorhandenen Entwicklungsrechner:

| Vorgang | Ziel |
|---|---:|
| Politikpaket laden und validieren | unter 1 s |
| Beziehungsmatrix für zwölf Akteure aufbauen | unter 1 ms |
| politische Overlaydaten erzeugen | unter 4 ms |
| Zugangsprüfung für einen Routenabschnitt | unter 0,05 ms |
| politische KI für zwölf Akteure | unter 2 ms im Mittel, gestaffelt |
| 1.000 Beziehungen/Verträge speichern und laden | unter 1 s |
| zusätzlicher politischer Sessionzustand | unter 10 MB |

Kein Akteur, Vertrag oder Ziel erhält einen eigenen Unreal-Tick. Planung und Ablauf laufen gebündelt über
Ereignisse und feste politische Intervalle.

## 13. Tests und Abnahme

- Paket-/Quellenvalidator und vollständige Negativfehlerliste;
- WK3-Sessionmigration ohne erfundene politische Fakten;
- kanonische Beziehungspaare und erlaubte Zustandsübergänge;
- Vertrag anbieten, annehmen, ablehnen, kündigen und ablaufen lassen;
- Zugangsprüfung gegen tatsächliche Kontrolle, Region und Verkehrsart;
- Krieg, Waffenstillstand und Frieden mit revisionierter Historie;
- deterministische KI und erklärende Bewertungsfaktoren;
- Berechtigungen für `Human`, `AI`, `Observer`, `Inactive`;
- UI-Auswahl synchron zwischen Karte, Politik- und Militärbereich;
- linker vertikaler Arbeitsdock und rechte vertikale Overlayleiste;
- statische Pakete werden im Session-Roundtrip nicht dupliziert;
- Leistungsbudgets, vollständige `MilSim.`-Suite und Sichttest-Checkliste.

## 14. Meilensteine

| Meilenstein | Kurze Beschreibung | Abnahme |
|---|---|---|
| **WK4-M1 Politischer Datenvertrag und Migration – umgesetzt 2026-11-03** | Politikpaket, stabile IDs, Beziehungen, Verträge, Ziele, Ereignisse und Sessionformat 8 | synthetisches Paket; vollständige Validierung; verlustfreie WK3-Migration |
| **WK4-M2 Vertikale Politik-/Militär-Oberfläche – umgesetzt 2026-11-03** | Politik und Militär links übereinander, Overlays rechts senkrecht, gemeinsame Akteursauswahl | Layout bei großem/kleinem Fenster; keine Zustandsänderung durch Overlaysteuerung |
| **WK4-M3 Beziehungen und Spannungen – umgesetzt 2026-11-03** | formale Friedens-/Konfliktlage, Haltung, Vertrauen, Spannung, Bedrohung und Revision | gültige Übergänge; Beziehungsmatrix und Kartenoverlay stimmen überein |
| **WK4-M4 Verträge und Zugangsrechte – umgesetzt 2026-11-04** | Bündnis, Nichtangriff, Neutralität, Zugang und Durchmarsch mit Klauseln und Laufzeit | Aktivierung bis Kündigung; Infrastrukturabschnitte prüfen tatsächliche Berechtigung |
| **WK4-M5 Ziele, Angebote und Ereignisse – umgesetzt 2026-11-04** | politische Ziele, priorisierte Interessen, offene Verhandlungen und unveränderliche Historie | Fristen und Antworten; nachvollziehbarer Roundtrip |
| **WK4-M6 Krieg, Waffenstillstand und Frieden – umgesetzt 2026-11-04** | explizite politische Zustandswechsel ohne vorgezogene Gefechtssimulation | Vertragskonflikte verhindert; Ereignis- und Revisionskette vollständig |
| **WK4-M7 Deterministische politische KI – umgesetzt 2026-11-04** | gestaffelte, erklärbare Bewertung und begrenzte politische Entscheidungen | identischer Zustand erzeugt identische Entscheidungen; keine versteckte Kampfhandlung |
| **WK4-M8 Regionaler Politik-Slice – umgesetzt 2026-11-05** | zwölf Akteure, fiktive Ausgangsbeziehungen, kompletter Bedienfluss, Persistenz und Leistung | End-to-End-Test, Budgets, vollständige Suite und Sichttest |

Jeder Meilenstein erhält einen eigenen lokalen Commit. Binäränderungen werden wie bisher in
`docs/BINARY_CHANGES.md` protokolliert; die geplante Oberfläche bleibt zunächst vollständig in C++/Slate und
benötigt keine Binärassets.

## 15. Risiken und Gegenmaßnahmen

| Risiko | Gegenmaßnahme |
|---|---|
| Zahlenwerte lösen unkontrolliert Krieg aus | formale Zustandsmaschine; Krieg nur durch geprüften Befehl |
| reale Politik wird als aktuelle Tatsachenbehauptung gelesen | gepinnter Datenstand; Szenariozustände sichtbar `Fictional` |
| Verträge und Kontrolle werden vermischt | Vertrag bleibt stabil; räumliche Wirkung wird aus Sessionkontrolle abgeleitet |
| UI verdeckt die Karte | begrenzter linker Dock, einklappbare Bereiche, rechte schmale Overlayleiste |
| Overlayknöpfe mutieren Spielzustand | Overlaymodell ist ausschließlich Darstellung |
| politische KI ist nicht nachvollziehbar | Bewertungsfaktoren und auslösendes Ziel im Ereignis protokollieren |
| WK4 greift Wirtschaft oder Gefecht vor | keine Ressourcenwirkung und keine Gefechtsmaterialisierung |

## 16. Verbindliche Entscheidungen

1. Politik und Militär stehen links senkrecht übereinander; Overlays stehen rechts senkrecht.
2. Verträge sind eigene revisionierte Objekte und keine abgeleiteten Beziehungswerte.
3. Zugang wird gegen tatsächliche Kontrolle geprüft, ohne Staats- oder Verwaltungsgrenzen zu verändern.
4. Krieg ist ein formaler politischer Zustand, löst in WK4 aber noch kein Gefecht aus.
5. Der regionale Abnahmeslice verwendet fiktive politische Ausgangslagen zwischen den vorhandenen Akteuren.
6. KI-Entscheidungen sind deterministisch, gestaffelt und mit Faktoren erklärbar.

Damit kann WK4-M1 ohne weitere Grundsatzentscheidung beginnen. Detailwerte und visuelle Farben bleiben innerhalb
der genannten Regeln balancierbar.

## 17. Umsetzungsstand

### 17.1 WK4-M1 – Politischer Datenvertrag und Migration

`FMilStrategicPoliticsPackage` ist ein eigenständiger, versionierter JSON-Vertrag mit Bindung an ID und Revision
des WK3-Streitkräftepakets. Er enthält quellengebundene Beziehungsausgangslagen, sieben Vertragsvorlagen, ein
Zielprofil und ID-Aliase. Das reproduzierbare Exportwerkzeug erzeugt für zwölf Akteure 66 kanonische Paare. Alle
Ausgangsbeziehungen sind ausdrücklich fiktiv, neutral und ohne als bekannt behauptete Kennzahlen.

Sessionformat 8 persistiert Paketbindung, Beziehungszustände, Verträge, Ziele und politische Ereignisse. Beim
Laden eines WK3-Spielstands aus Format 7 werden die Paketbeziehungen materialisiert, ohne bekannte Vertrauens-,
Spannungs- oder Bedrohungswerte zu erfinden. Der strenge Validator prüft Paketkompatibilität, Akteursreferenzen,
kanonische Paare, Wertebereiche, Revisionen, Vertragsunterzeichner, Ziele und Ereignisse. Build, 1/1 gezielter
WK4-Test und 8/8 WK3-Regressionstests sind grün. Keine Binärassets wurden geändert.

### 17.2 WK4-M2 – Vertikale Politik-/Militär-Oberfläche

Der Slate-Arbeitsbereich verwendet drei feste Spalten: links 360 px für Politik über Militär, eine flexible
mittlere Kartenfläche und rechts 220 px ausschließlich für 14 senkrechte Overlay-Schalter. Die frühere
horizontale Overlayreihe wurde aus der Kopfzeile entfernt. Politische Overlay-Schalter halten bereits lokalen
Darstellungszustand; ihre fachliche Kartenzeichnung folgt mit WK4-M3/WK4-M4 und verändert nie die Session.

Formations-, Regions- und Infrastrukturwahl lösen über eine gemeinsame Funktion denselben Akteur für beide
linken Bereiche auf. Das Politikpaket wird beim Öffnen geladen und der Save/Load-/Prüfpfad validiert Karte,
Streitkräfte und Politik gemeinsam. Build, 2/2 gezielte WK4-Tests und 34/34 Weltkartentests sind grün. Manuelle
Abnahme: `docs/WK4_M2_SIGHT_TEST.md`. Keine Binärassets wurden geändert.

### 17.3 WK4-M3 – Beziehungen und Spannungen

`UpdateDiplomaticRelation` ist der zentrale geprüfte Eingang für Friedens-/Konfliktlage, Haltung und bekannte
Vertrauens-, Spannungs- und Bedrohungswerte. In diesem Meilenstein sind nur `Peace ↔ Conflict` und unveränderte
formale Zustände erlaubt; Krieg und Waffenstillstand bleiben WK4-M6 vorbehalten. Nur der beteiligte Akteur darf
mit seinem tatsächlichen Sessionmodus `Human` oder `AI` ändern. `Observer`, `Inactive`, falsche Modi, ungültige
Werte und unbegründete Anforderungen werden ohne Zustandsänderung abgelehnt.

Jede angenommene Änderung schreibt eine unveränderliche `FMilDiplomaticRelationChange`-Revision mit Vorher-/
Nachherwerten, Zeit, Akteur und Ursache. Der strenge Validator rekonstruiert jede Beziehung vom Paket-Seed bis
zum aktuellen Matrixzustand und erkennt Lücken oder Abweichungen. Links zeigt der Politikbereich diese Matrix;
die rechten Beziehungs- und Spannungsoverlays leiten farbenblind unterscheidbare Konturen aus exakt demselben
Sessionzustand ab. Es entstehen keine politischen Polygone, Hexfelder oder Änderungen an Verwaltungsgrenzen.

Build, 3/3 gezielte WK4-Tests und 35/35 Weltkartentests sind grün. Manuelle Abnahme:
`docs/WK4_M3_SIGHT_TEST.md`. Keine Binärassets wurden geändert. Als Nächstes folgt WK4-M4 „Verträge und
Zugangsrechte“.

### 17.4 WK4-M4 – Verträge und Zugangsrechte

Aktive Verträge referenzieren eine Paketvorlage, mindestens zwei eindeutige Unterzeichner, Beginn/Ende,
Zugangsklauseln und eine append-only Revisionshistorie. Aktivierung und Kündigung prüfen die tatsächliche
`Human`-/`AI`-Steuerung eines Unterzeichners, Vorlage, Laufzeit, doppelte Verträge, Raumreferenzen und Ursache.
Bündnis, Nichtangriff und Neutralität bleiben eigenständige Verträge; militärischer Zugang und Durchmarsch
verwenden `FMilStrategicAccessClause` mit gewährenden/berechtigten Akteuren, Staaten, Regionen, Knoten, Domänen,
Verkehrsarten, Zweck und maximaler Verbandsebene.

`CanActorAccessInfrastructure` ermittelt zuerst den aktuellen Controller des Knotens oder Verkehrsabschnitts.
Nur ein aktiver Vertrag des tatsächlichen Controllers kann danach Zugriff gewähren. Wechselt die Kontrolle,
erlischt die räumliche Wirkung sofort, ohne den Vertrag oder die Verwaltungsgeometrie zu verändern. Der linke
Politikbereich zeigt Verträge und Revisionen; Bündnis- und Zugangsoverlay leiten Konturen aus denselben
Sessionobjekten ab.

Build, 4/4 WK4-Tests und 36/36 Weltkartentests sind grün. Manuelle Abnahme: `docs/WK4_M4_SIGHT_TEST.md`. Keine Binärassets wurden
geändert. Als Nächstes folgt WK4-M5 „Ziele, Angebote und Ereignisse“.

### 17.5 WK4-M5 – Ziele, Angebote und Ereignisse

Politische Ziele besitzen Akteur, Typ, optionalen Zielakteur, Priorität, Fortschritt, Frist, Revision und Ursache.
Nur der tatsächlich als `Human` oder `AI` gesteuerte Eigentümer darf sie setzen oder revisionieren; die
Akteursprioritäten referenzieren stabile Ziel-IDs. Angebote sind bis zur Antwort eigene persistente Objekte mit
Absender, eindeutigen Empfängern, Vertragsvorlage, Klauseln und Frist. Ablehnung erzeugt keinen Vertrag; erst eine
autorisierte Annahme materialisiert die Vertragsinstanz. Offene Angebote und befristete Verträge laufen beim
strategischen Zeitschritt deterministisch ab.

Jede Erstellung, Änderung, Antwort und jeder Ablauf schreibt ein append-only `FMilPoliticalEvent` mit stabiler
ID, Zeit, beteiligten Akteuren, Objektreferenzen, Revision, Ursache und lesbarer Meldung. Der Validator prüft
Fristen, Antwortzustand, materialisierte Verträge, Zielbesitz und sämtliche Ereignisreferenzen. Der linke
Politikbereich zeigt Ziele, Angebote und Status; das letzte politische Ereignis erscheint im Protokoll.

Build, 5/5 WK4-Tests und 37/37 Weltkartentests sind grün. Manuelle Abnahme:
`docs/WK4_M5_SIGHT_TEST.md`. Keine Binärassets wurden geändert. Als Nächstes folgt WK4-M6 „Krieg,
Waffenstillstand und Frieden“.

### 17.6 WK4-M6 – Krieg, Waffenstillstand und Frieden

Der vollständige formale Automat erlaubt `Peace ↔ Conflict`, `Conflict → War`, `War → Ceasefire` und
`Ceasefire → Peace`; eine erneute Kriegserklärung kann einen Waffenstillstand explizit brechen. Der generische
M3-Beziehungsbefehl bleibt auf Frieden/Konflikt beschränkt. `DeclareWar` ist ein eigener autorisierter Befehl und
wird durch aktive Bündnis-, Nichtangriffs- oder Neutralitätsverträge zwischen denselben Akteuren verhindert.
Ein Vertragsbruch wird nicht stillschweigend abgeleitet, sondern revisioniert beendet und protokolliert.

Waffenstillstand und Frieden entstehen ausschließlich durch Annahme einer passenden Vertragsvorlage. Frieden
kann einen Krieg nicht überspringen, sondern benötigt Konflikt oder Waffenstillstand; ein Friedensvertrag ersetzt
den aktiven Waffenstillstand revisioniert. Jede formale Beziehungsrevision jenseits M3 referenziert genau das
passende politische Ereignis. Der Validator rekonstruiert Beziehung, Verträge, Angebote und Ereigniskette und
lehnt fehlende Verknüpfungen ab.

Der Ablauf verändert ausschließlich Politikzustand: Formationen, Fronten, Kontrollflächen und taktische
Ereignisse bleiben unverändert. Build, 6/6 WK4-Tests und 38/38 Weltkartentests sind grün. Manuelle Abnahme:
`docs/WK4_M6_SIGHT_TEST.md`. Keine Binärassets wurden geändert. Als Nächstes folgt WK4-M7 „Deterministische
politische KI“.

### 17.7 WK4-M7 – Deterministische politische KI

`PlanPoliticalAIDecision` bewertet offene Angebote zuerst über feste, benannte Faktoren für Grundwert, Vertrauen,
Spannung, Bedrohung, Zielpriorität und gegebenenfalls Kriegsbeendigung. Ohne Angebot erzeugt das höchstpriorisierte
Ziel begrenzte Kandidaten für Bündnis, Nichtangriff, Zugang, Waffenstillstand oder Deeskalation. Krieg ist bewusst
kein KI-Entscheidungstyp. Gleicher Sessionzustand, Planungszeitpunkt und Seed erzeugen dieselbe ID, Entscheidung,
Bewertung, Faktoren und Erklärung.

`RunPoliticalAI` verarbeitet ausschließlich als `AI` gesteuerte, fällige Akteure in stabiler ID-Reihenfolge und
setzt danach einen deterministischen Zeitversatz von sechs bis neun Stunden. Ausführung verwendet unverändert die
M3- bis M6-Befehlsgrenzen; angenommenes Angebot oder neu erzeugte Anfrage besitzt deshalb dieselben Prüfungen wie
eine Humanaktion. Jede Planung bleibt als `FMilPoliticalAIDecision` mit Faktoren und Ausführungsstatus erhalten;
ausgeführte Aktionen schreiben zusätzlich ein politisches Ereignis. Formation, Front und taktische Historie
werden nicht berührt.

Build, 7/7 WK4-Tests und 39/39 Weltkartentests sind grün. Manuelle Abnahme:
`docs/WK4_M7_SIGHT_TEST.md`. Keine Binärassets wurden geändert. Als Nächstes folgt WK4-M8 „Regionaler
Politik-Slice“.

### 17.8 WK4-M8 – Regionaler Politik-Slice

`InitializeRegionalPoliticalSlice` ist die einzige Kompositionsstelle für den spielbaren WK4-Abnahmeslice. Sie
lädt die 50 Formationen und alle 66 Beziehungen der zwölf Akteure, ergänzt die fiktive Übungslage und führt die
bereits geprüften M3- bis M7-Befehle für Zugang, Ziele, Angebote, deterministische KI sowie den expliziten
Krieg-/Waffenstillstandsablauf aus. Die Slate-Oberfläche verwendet denselben Initialisierer; Test und Anwendung
können deshalb nicht mehr durch zwei getrennte Szenarioaufbauten auseinanderlaufen.

Der End-to-End-Test prüft den strengen Gesamtzustand, die offene Waffenstillstandsverhandlung und die
ausgeführte KI-Entscheidung. Gemessen wurden 68,841 ms für Laden und Validieren aller drei Pakete, 0,0014 ms für
die Beziehungsmatrix, 0,1285 ms für politische Overlaydaten, 0,00060 ms für die Zugangsprüfung und 0,0228 ms für
einen KI-Planungszyklus aller zwölf Akteure. Ein Session-Roundtrip mit zusätzlich 1.000 Vertragsinstanzen und
2.000 Revisionen benötigt 128,782 ms und 1,10 MB JSON; statische Seeds, Vorlagen und Zielprofile werden dabei
nicht dupliziert.

Build, 8/8 WK4-Tests, 40/40 Weltkartentests und die vollständige Suite mit 405/405 Tests sind grün. Manuelle
Abnahme: `docs/WK4_M8_SIGHT_TEST.md`. Keine Binärassets wurden geändert. Damit ist Version 0.5.3 / WK4
abgeschlossen. Die nächste Weltkartenphase ist Version 0.5.4 „Ressourcen und strategische Logistik“ und wird vor
der Umsetzung als eigenes Konzept ausgearbeitet.
