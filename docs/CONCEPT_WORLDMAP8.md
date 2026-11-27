# WK8 – Freies Spiel und regionaler Sandbox-Abschluss

## 1. Ziel

WK8 verbindet die in WK2 bis WK7 aufgebauten Regionen, Akteure, Politik, Logistik, Einheitenwerte, Operationen,
Fronten und taktischen Gefechte zu einem zusammenhängenden Freien Spiel. Der regionale Slice bleibt fiktiv und
klein genug für vollständige End-to-End-Tests; dieselben Verträge müssen später weitere Szenarien tragen.

Verwaltungsregionen bleiben politische Flächen. Kontrolle, Ansprüche und Frontlinien sind weiterhin getrennte,
dynamische Layer und werden nicht in Hexagone oder andere Gebietskacheln zerlegt.

## 2. Meilensteine

| Nr. | Kurzbeschreibung | Abnahme |
|---|---|---|
| **WK8-M1 – Freies-Spiel-Vertrag und Sessionmigration** | Versioniertes Szenariopaket mit Paketbindungen, Spielerakteuren, Schwierigkeit, Zeitraum und Siegbedingungen; Sessionformat 17 speichert die konkrete Auswahl. | Paketvalidierung, JSON-Rundlauf und 16→17-Migration ohne erfundene Auswahl. |
| **WK8-M2 – Neues Spiel und Akteurswahl** | Menüfluss für Szenario, spielbaren Akteur und Schwierigkeit; reproduzierbarer Start der regionalen Session. | Gewählte Seite ist Human, andere Seiten folgen den Szenarioregeln; Neu laden ergibt denselben Start. |
| **WK8-M3 – Strategische Ziele und Siegbedingungen** | Auswertung territorialer, infrastruktureller, militärischer und zeitlicher Ziele mit erklärbarem Fortschritt. | Sieg/Niederlage tritt exakt einmal ein und besteht Save/Load. |
| **WK8-M4 – Gemeinsamer strategischer Zeitschritt** | Politik, Logistik, Einheitenwerte, Operationslage, Fronten und Gefechtskandidaten laufen in einer festen Phasenfolge. | Gleicher Zustand plus Seed erzeugt denselben Folgezustand. |
| **WK8-M5 – Strategische KI und Prioritäten** | KI bewertet Ziele, Versorgung, Bereitschaft, Frontbedarf und Reserven und nutzt nur autorisierte Befehlsgrenzen. | Entscheidungen sind reproduzierbar und verändern keine unbekannten gegnerischen Daten. |
| **WK8-M6 – Ereignisse, Verstärkungen und Mobilisierung** | Datengetriebene zeitliche Ereignisse, Verstärkungen, Produktionsänderungen und Mobilisierung. | Ereignisse sind append-only, idempotent und nach Save/Load identisch. |
| **WK8-M7 – Freies-Spiel-Oberfläche** | Lage, Ziele, Ereignisse, Zeitsteuerung, Fortsetzen und Abschlussbericht in der bestehenden Fensterordnung. | Politik/Militär/Operationen/Logistik links, reine Overlays rechts; kein zweiter Simulationszustand im UI. |
| **WK8-M8 – Regionaler End-to-End-Sandbox-Slice** | Spielstart bis Abschluss mit strategischer Zeit, Versorgung, Frontbewegung sowie aggregiertem und taktischem Gefecht. | Vollständiger Lauf, Save/Load, Leistungsbudgets und manueller Sichttest. |

## 3. Architekturregeln

- Definitionen liegen in textbasierten, revisionsgebundenen Paketen; laufender Zustand ausschließlich in der
  `FMilWorldMapSession`.
- Eine alte Session wird niemals durch Migration zu einem Freien Spiel erklärt. Auswahl von Szenario, Akteur und
  Schwierigkeit ist eine ausdrückliche Benutzeraktion.
- Zufall verwendet den persistierten Szenario-Seed und stabile ID-Sortierung.
- Siegbedingungen referenzieren stabile Akteur-, Regions- oder Infrastruktur-IDs und verändern keine
  Verwaltungsgeometrie.
- Der spätere Server ist autoritativ; UI und Clients stellen nur Anforderungen.

## 4. WK8-M1 – umgesetzt am 26.11.2026

- `FMilFreePlayScenarioPackage` bindet WK2–WK7 mit ID und Revision. Das erste Paket
  `WK8_CentralEuropeFreePlay.json` enthält ein fiktives regionales Übungsszenario, zwei spielbare Seiten und die
  Schwierigkeiten Leicht, Normal und Schwer.
- Siegbedingungen sind datengetriebene Definitionen. Ihre Fortschrittsauswertung folgt erst in WK8-M3.
- `FMilFreePlaySessionContract` hält stabile Session-/Szenario-ID, Spielerakteur, Schwierigkeit, Seed und
  Zeitraum. `BuildFreePlaySessionContract` akzeptiert nur eine im Szenario erlaubte Kombination.
- Sessionformat 17 persistiert den Vertrag. Format 16 wird mit deaktiviertem `LegacySandbox`-Vertrag migriert;
  Spielerakteur, Schwierigkeit und Siegbedingungen werden nicht erfunden.
- `MilSim.WorldMap.WK8.FreePlayContract` prüft Paketbindungen, Auswahl, Ablehnungen, JSON-Rundlauf und Migration.
- Editor-Build, 1/1 WK8-Test und 67/67 Weltkartentests sind grün. Die reguläre Gesamtsuite bestand 511/512;
  einzig das bestehende WK3-Interaktivitätsbudget streute unter dem langen Lauf auf 2788 ms. Der unveränderte
  Test bestand isoliert in 0,009 s, sodass kein fachlicher oder Migrationsfehler vorliegt.
- Keine Binärassets wurden verändert.

## 5. WK8-M2 – umgesetzt am 27.11.2026

- `FMilFreePlayNewGameSelection` hält die bewusste Auswahl von Szenario, Spielerakteur, Schwierigkeit und Seed.
  `StartFreePlaySession` validiert alle Paketbindungen und erzeugt den vollständigen WK4–WK7-Ausgangszustand auf
  einer Arbeitskopie. Erst eine vollständig gültige Session ersetzt das Ausgabeargument.
- Die Session-ID wird ausschließlich aus den stabilen Auswahlwerten abgeleitet. Dieselbe Auswahl erzeugt einen
  bytegleich serialisierten Anfangszustand; es gibt keine Uhrzeit oder zufällige GUID im Startpfad.
- Nur der gewählte spielbare Akteur wird `Human`; alle anderen im Szenario spielbaren Seiten werden `AI`.
  Nicht spielbare oder szenariofremde Akteure werden abgelehnt.
- Der linke Arbeitsbereich bietet den Startfluss für Szenario, Spielerakteur und Schwierigkeit. Nach dem Start
  zeigen Politik, Militär, Operationen und Logistik dieselbe neue Session; die Overlayleiste bleibt rechts.
- Der Automationstest deckt Rot als Spieler, Blau als KI, Szenariobeginn, Reproduzierbarkeit und atomare
  Ablehnung ab. Editor-Build, 1/1 WK8-Test und 67/67 Weltkartentests sind grün.
- Keine Binärassets wurden verändert.

## 6. WK8-M3 – umgesetzt am 27.11.2026

- `FMilFreePlayVictoryConditionState` persistiert je Paketdefinition Fortschritt, Erfüllung, Pflichtstatus,
  Auswertungszeit und eine menschenlesbare Erklärung. Die Definition bleibt im Paket, der veränderliche Zustand
  ausschließlich in der Session.
- `EvaluateFreePlayVictoryConditions` wertet Gebiet über den dynamischen Kontroll-Layer und die WK7-
  Frontseitenbindung aus. Infrastruktur nutzt ihren dynamischen Controller, militärische Ziele die abgeleitete
  Bereitschaft und Zeitziele den Szenariozeitraum. Verwaltungsregionen werden dabei nicht verändert.
- Erfüllt ein Akteur alle Pflichtziele, wird die Session genau einmal abgeschlossen. Am Zeitende entscheidet der
  mittlere erklärbare Zielfortschritt; Gleichstand wird als Unentschieden persistiert. Spieler-Sieg, Niederlage
  oder Unentschieden, Gewinner, Zeitpunkt und Grund bestehen Save/Load.
- Sessionformat 18 ergänzt Zielzustände und Abschluss. Format 17 bewahrt die bewusste M2-Auswahl, erfindet aber
  bei der Migration weder Fortschritt noch Gewinner.
- Die linke Oberfläche zeigt Pflichtziele, Fortschritt, Erklärung und Abschluss. Der Sechs-Stunden-Schritt
  bewertet Ziele automatisch; `Ziele prüfen` erlaubt eine ausdrückliche Auswertung ohne zweiten UI-Zustand.
- Das regionale Paket enthält acht Ziele und deckt Gebiet, Infrastruktur, Bereitschaft und Zeit für beide
  Übungsseiten ab. Build, 1/1 WK8-Test und 67/67 Weltkartentests sind grün.
- Keine Binärassets wurden verändert.

## 7. WK8-M4 – umgesetzt am 27.11.2026

- `AdvanceFreePlayStrategicStep` ist der gemeinsame atomare Eingang für einen strategischen Zeitschritt. Er
  arbeitet auf einer Sessionkopie und veröffentlicht nur einen vollständig validierten Folgezustand.
- Die feste Reihenfolge lautet: **Zeit/Bewegung → Politik → Logistik → Einheitenwerte → Frontabschnitte →
  Gefechtskandidaten → Siegbedingungen**. Innerhalb der Logistikphase bleiben stündliche, stabil sortierte
  Teilintervalle erhalten, damit Produktion, Reparatur und Transporte ihre bisherigen Buchungsgrenzen wahren.
- Der Phasenseed wird reproduzierbar aus dem persistierten Sessionseed und der nächsten Schrittrevision gebildet.
  Gleicher Zustand, gleiche Paketrevisionen und gleicher Seed erzeugen bytegleiches Session-JSON.
- `FMilStrategicStepRecord` persistiert ID, Revision, Start/Ende, tatsächliche Dauer, Seed und genau sieben
  erklärte Phasenergebnisse. Die Historie ist lückenlos, revisionsgebunden und besteht Save/Load.
- Sessionformat 19 ergänzt Schrittrevision und Historie. Format 18 wird ohne erfundene alte Schritte migriert.
- `+6 h` ruft ausschließlich den gemeinsamen Schritt auf. Pause, Abschluss, ungültige Dauer oder ein Fehler in
  einer späteren Phase verändern die bestehende Session nicht.
- Build, 1/1 WK8-Test und 67/67 Weltkartentests sind grün. Keine Binärassets wurden verändert. Als Nächstes folgt
  **WK8-M5 – Strategische KI und Prioritäten**.

## 8. WK8-M5 – umgesetzt am 27.11.2026

- `RunFreePlayStrategicAI` plant ausschließlich für als `AI` markierte spielbare Akteure in stabiler ID-Reihenfolge.
  Pro Akteur bewertet es Zielfortschritt, eigene Versorgung, eigene Bereitschaft, Frontbedarf und verfügbare
  Reserven. Der Schwierigkeitsfaktor skaliert die Priorität, ohne neue Simulationswerte zu erfinden.
- Die fünf Faktoren, Gesamtpriorität, Auswahl und Begründung werden als
  `FMilFreePlayStrategicAIDecision` persistiert. Unbekannte gegnerische Detailwerte werden weder gelesen noch in
  Erklärungen offengelegt.
- Eine Verstärkung wird atomar über die bestehenden autorisierten Grenzen `SetFrontAssignment` und
  `SetOperationOrder` veröffentlicht. Kritische eigene Versorgung oder Bereitschaft vertagt die Entscheidung;
  fehlende Reserven und fehlende Fronten erhalten nachvollziehbare Ergebnisse statt stiller Sonderlogik.
- Der Planer läuft innerhalb der Front-/Operationsphase des gemeinsamen M4-Schritts. Identischer Zustand und
  Seed erzeugen dieselbe Entscheidung und dasselbe Session-JSON.
- Sessionformat 20 ergänzt die Entscheidungshistorie. Format 19 behält seine Schritthistorie, erfindet bei der
  Migration aber keine früheren KI-Entscheidungen.
- Das linke Operationsfenster zeigt die jüngste Entscheidung mit Priorität, Ergebnis und allen fünf Faktoren.
  Build, 1/1 WK8-Test und 67/67 Weltkartentests sind grün. Keine Binärassets wurden verändert. Als Nächstes folgt
  **WK8-M6 – Ereignisse, Verstärkungen und Mobilisierung**.

## 9. WK8-M6 – umgesetzt am 27.11.2026

- `FMilFreePlayEventDefinition` beschreibt terminierte Mobilisierung, Verstärkung und einmalige
  Produktionsaufträge im textbasierten Szenariopaket. Der regionale Slice enthält sechs Ereignisse für beide
  Übungsseiten.
- `ApplyDueFreePlayEvents` verarbeitet fällige Definitionen stabil nach Zeitpunkt und ID auf einer Sessionkopie.
  Mobilisierung und Aktivierung ändern den persistierten Verbandszustand; Produktion nutzt ausschließlich die
  autorisierte bestehende `CreateProductionOrder`-Grenze.
- `FMilFreePlayEventApplication` bildet eine append-only Historie. Bereits vorhandene Ereignis-IDs werden
  übersprungen; Wiederholung ist bytegleich idempotent und Save/Load erhält die Reihenfolge.
- Sessionformat 21 ergänzt die Anwendungshistorie. Format 20 migriert ohne erfundene alte Ereignisse.
- Build und 1/1 WK8-Vertragstest sind grün. Keine Binärassets wurden verändert. Als Nächstes folgt
  **WK8-M7 – Freies-Spiel-Oberfläche**.

## 10. WK8-M7 – umgesetzt am 27.11.2026

- Der linke Freies-Spiel-Bereich zeigt eine gemeinsame Lage aus Szenariozeit, Zeitfortschritt, Pause und
  Schrittrevision, anschließend die erklärbaren Ziele.
- Nächstes fälliges Ereignis und die letzten sechs Anwendungen werden direkt aus Paketdefinition und
  Sessionhistorie abgeleitet. Speichern, Laden, Pause, `+6 h` und Zielprüfung bleiben die vorhandenen
  autorisierten Bedienwege; das UI besitzt keinen zweiten Simulationszustand.
- Nach Abschluss erscheint ein Bericht mit Ausgang, Grund, Zahl der Schritte, Ereignisse und Gefechtsberichte.
- Politik, Militär, Operationen und Logistik bleiben links senkrecht; die 27 reinen Darstellungs-Overlays bleiben
  rechts. Build und 67/67 Weltkartentests sind grün. Keine Binärassets wurden verändert. Als Nächstes folgt
  **WK8-M8 – Regionaler End-to-End-Sandbox-Slice**.

## 11. WK8-M8 – umgesetzt am 27.11.2026

- Der WK8-Vertragstest durchläuft das regionale Szenario vom reproduzierbaren Start über 30 tägliche gemeinsame
  Schritte bis zum genau einmal eintretenden Abschluss. Ein Save/Load bei Revision 10 setzt denselben Lauf fort;
  alle sechs Ereignisse, KI-Entscheidungen und Phasenhistorien bleiben gültig.
- Stundenweise Ressourcenverbräuche werden innerhalb eines strategischen Schritts je Behälter, Ressource und
  Begründung zu einer anschließenden Periodenbuchung zusammengefasst. Reservierungen, Transfers, Verluste und
  Produktion bleiben einzeln. Dadurch sinkt der Abschlussstand von 150.692 auf 6.479 Buchungen, ohne die
  Bestandsreplay-Validierung zu schwächen.
- Gemessener 30-Tage-Lauf: **1.744,18 ms**, **4,187 MiB** Session-JSON bei **0,994 MiB** Startzustand und
  **3,193 MiB** Wachstum. Budgets sind 10.000 ms, 64 MiB absolut und 4 MiB Wachstum.
- Die vollständige Weltkarten-Regression prüft zusätzlich den WK7-End-to-End-Vertrag für aggregierte Auflösung,
  Taktik-KI und taktischen Spieler samt Berichtsrücklauf. 67/67 Tests sind ohne Warnung grün.
- Keine Binärassets wurden verändert. **WK8 / Freies Spiel und regionaler Sandbox-Abschluss ist abgeschlossen.**
