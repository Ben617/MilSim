# Kapitel OF – Oberfläche (Konzept, Entwurf 2026-12-01)

**Entwurf – wartet auf die Befunde aus dem Sichttest** (`docs/SIGHT_TEST_2026-12.md`, N-2/N-3) **und auf die
Freigabe des Benutzers.** Am 2026-11-27 hat der Benutzer die Oberfläche im Gefecht „auf später gestellt“. Am
2026-12-01 hat er mit „mache gesamt N“ den Plan `docs/CONCEPT_NEXT_STEPS.md` freigegeben, darin N-5 als Konzept
nach dem Sichttest. Dieser Entwurf sammelt deshalb nur den Bestand, die Grundsätze und die Fragen. Umgesetzt wird
nichts, bevor der Benutzer seine Kritikpunkte genannt und den Entwurf freigegeben hat.

## 1. Bestand (Slate, C++)

| Teil | Datei | Zeilen | Aufgabe |
|---|---|---|---|
| Rahmen | `SMilShell` | 281 | ordnet die Panels im Gefecht an |
| Einheitenpanel | `SMilUnitPanel` | 514 | Auswahl, Zustand, Auftrag, Marschart, Meldungen (UP, UT-M10) |
| Gliederungsbaum | `SMilOrgTreePanel` | 1 157 | Verbände, Gruppen, Auswahl über den Baum |
| Befehlsleisten | `SMilCommandBar`, `MilCommandBarLayout` | 522 | allgemein (rechts unter dem Baum) und einheitenspezifisch (unten) |
| Feuerunterstützung | `SMilFireSupportPanel` | 516 | Taste J: Artillerie, Luft, Feuer einstellen |
| Aufstellung | `SMilPlacementBar` | 121 | Aufstellungsphase, Befestigen mit Bau-Punkten |
| Kräfteauswahl | `SMilForceSelect` | 389 | Blau/Rot, Staat → Teilstreitkraft → Gattung → Größe |
| Startmenü, Gefecht, Karteneditor | `SMilMainMenu` | 1 896 | Gefecht einrichten, Karte erzeugen, Editor |
| Einstellungen | `SMilSettingsMenu` | 396 | Bild, Ton (Rest Platzhalter) |
| Pausenmenü | `SMilPauseMenu` | 174 | Speichern, Laden, Beenden |
| Ladebildschirm | `MilLoadingScreen` | 116 | Fortschritt (KG) |
| Gefechtsanzeige | `MilHUD` | 870 | Auswahlrahmen, Marker, Minikarte, Hinweise am Mauszeiger (Canvas) |
| Lagekarte | `MilHUDSituationMap` | 351 | Taste M: Vollbild, Planungsgrafik |

Zusammen etwa 7 200 Zeilen. Gewachsen ist die Oberfläche je Kapitel; eine gemeinsame Gestaltung (Farben, Schrift,
Abstände, Fenstersystem) gibt es nicht.

## 2. Grundsätze (Vorschlag)

1. **Erst Kritik, dann Umbau:** Die Liste der Befunde aus dem Sichttest bestimmt die Reihenfolge, nicht ein
   Gesamtentwurf am Reißbrett.
2. **Gemeinsamer Stil:** ein Satz Farben, Schriftgrößen und Abstände an einer Stelle (Slate-Stil oder Konstanten),
   den alle Panels nutzen.
3. **Logik bleibt außerhalb der Widgets** (CLAUDE.md): Panels lesen Zustände und senden Befehlsanforderungen.
4. **Messbar:** Kosten der Oberfläche im Lastfall `MilSimPerf.Panel` und im Grafik-Lastfall (HUD ms).
5. **CommonUI/UMG** (Phase 7, P7-M4) bleibt eine spätere Entscheidung. Slate genügt, solange keine gestalteten
   Inhalte (Bilder, Animationen) gebraucht werden.

## 3. Mögliche Meilensteine (nach den Befunden festzulegen)

| Meilenstein | Inhalt |
|---|---|
| OF-M1 Stil | gemeinsame Farben, Schriften, Abstände; alle Panels umgestellt, ohne Funktionsänderung |
| OF-M2 Befunde Gefecht | Kritikpunkte aus Sitzung A, B und F des Sichttests |
| OF-M3 Befunde Menüs | Kritikpunkte aus Sitzung C und D (Menü, Kräfteauswahl, Editor, Einstellungen) |
| OF-M4 Einstellungen | Platzhalter in den Einstellungen füllen (Steuerung, Spiel) |
| OF-M5 Abschluss | Lastfälle Panel/Grafik, Sichttest |

## 4. Fragen an den Benutzer

1. Was stört an der Oberfläche im Gefecht am meisten? Am besten als Liste aus dem Sichttest.
2. Soll es einen einheitlichen Stil geben (OF-M1), oder nur gezielte Korrekturen?
3. Gibt es ein Vorbild (ein anderes Spiel, eine Lagekarte, ein Führungssystem), an dem sich die Gestaltung
   orientieren soll?
4. Reihenfolge: Gefecht vor Menüs (Vorschlag) oder umgekehrt?
