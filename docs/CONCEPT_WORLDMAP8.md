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
- Keine Binärassets wurden verändert. Als Nächstes folgt **WK8-M2 – Neues Spiel und Akteurswahl**.

## 5. Bekannte Grenze nach M1

Das Paket ist noch nicht an einen Menübildschirm angeschlossen. Die Schwierigkeit wird persistiert, ihre Faktoren
werden aber erst durch die späteren KI-/Logistikschritte wirksam. Siegbedingungen sind in M1 Definitionen, noch
keine laufenden Fortschrittszustände.
