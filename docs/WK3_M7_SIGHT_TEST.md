# WK3-M7 Sichttest – regionaler Staaten-/Streitkräfte-Slice

Stand: 2026-11-03. Dieser Sichttest prüft nur Darstellung und Bedienfluss; die Daten- und Leistungsabnahme liegt
im Automationstest `MilSim.WorldMap.WK3.RegionalForcesSlice`.

## Vorbereitung

1. Unreal Editor für `D:\MilSimClaude-Weltkarte\MilSim.uproject` öffnen.
2. `L_MainMenu` laden und PIE starten.
3. Im Startmenü `Weltkarte` wählen.

## Checkliste

- [ ] Kopfzeile meldet `WK3-M7`, zwölf Akteure und 50 bedienbare Formationen.
- [ ] Die Karte öffnet ohne Assertion oder sichtbare beschädigte Grenzlinie.
- [ ] Formationen erscheinen als neutrale taktische Rahmen; Division zeigt `XX`, Brigade `X`, Bataillon `II`.
- [ ] Klick auf eine Formation zeigt Akteur, Steuerungsart, organisatorischen/operativen Elternverband,
  Bereitschaft, Datenstatus, Standort und stabile ID.
- [ ] `Akteur` wechselt zwischen den beiden spielbaren, ausdrücklich fiktiven Übungsseiten.
- [ ] Suche nach `old-111-battalion` fokussiert `formation:exercise:blue:111-battalion` auf der Karte.
- [ ] `Elternverband` wechselt vom Bataillon zur Brigade; `Erstes Kind` navigiert wieder in den Baum.
- [ ] `KI planen` erteilt bei der roten AI-Seite höchstens acht Verlegungen und meldet ausdrücklich, dass weder
  Diplomatie noch Gefecht ausgelöst wird.
- [ ] Eine Reserveformation weist `Reserve` aus und wird vom technischen Controller nicht in Marsch gesetzt.
- [ ] `Speichern`, `Laden` und `Prüfen` erhalten Auswahlidentität, Aufträge und operative Unterstellung ohne die
  statischen Akteurs-, Struktur- oder Formationsdefinitionen in den Spielstand zu kopieren.

## Erwartetes Ergebnis

Alle Punkte sind ohne Editor-Nacharbeit ausführbar. Die Staats- und Verwaltungsgrenzen bleiben unverändert;
Übungsakteure, Übungsformationen und ihre Zustände sind sichtbar als fiktive Daten gekennzeichnet.
