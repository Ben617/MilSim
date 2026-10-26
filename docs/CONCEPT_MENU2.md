# CONCEPT_MENU2.md – Kapitel M2: Menüstruktur (Startmenü, Gefecht, Weltkarte)

Stand: 2026-10-26. **Umgesetzt** (M2-M1 bis M2-M4); der Sichttest steht beim Benutzer aus. Auftrag des Benutzers vom 2026-10-26: „Erarbeite ein Konzept für ein neues
Main Menu, das Kampf-Menü (jetziges Main Menu) und dann die Weltkarte – und setze die Menüs um."

Vorgänger: `docs/CONCEPT_MENU.md` (Kapitel F1, das heutige Menü „Gefechtsaufstellung").
Grundlage für die Weltkarte: `docs/VISION_LONGTERM.md` §1–§3 (Version 0.5.x) und §5 (Übergang in die
Gefechtskarte).

---

## 1. Warum eine neue Ebene darüber

Das heutige Menü (`SMilMainMenu`) ist ein **Gefechtsmenü**: Karte wählen, Kräfte zusammenstellen, Optionen,
Aufstellung speichern und laden, Karteneditor, Schnellstart. Es ist gewachsen und gut benutzbar, hat aber keinen
Platz für das, was laut Langfristvision daneben tritt:

- die **Weltkarte** (freies Spiel auf einer persistenten Welt, Version 0.5.x),
- später **Kampagnen** (Version 0.6.x),
- **Spielstände**, die seit Kapitel SL nicht mehr nur zu einem Gefecht gehören, sondern künftig auch zu einem
  Kampagnenstand.

Deshalb bekommt das Spiel ein **Startmenü als Dach**, unter dem die Spielarten nebeneinander stehen. Das
Gefechtsmenü bleibt inhaltlich, wie es ist – es rückt nur eine Ebene tiefer.

---

## 2. Aufbau

```
Startmenü  (neu, SMilShell)
├── Gefecht            → das heutige Menü (SMilMainMenu), unverändert in seinem Inhalt
│   ├── Neues Gefecht  → Karte, Kräfte, Optionen, Start
│   ├── Aufstellung laden
│   ├── Schnellstart (letzte Aufstellung)
│   └── Karteneditor
├── Weltkarte          → neu (SMilWorldMenu); Gerüst, der Inhalt kommt mit Version 0.5.x
│   ├── Freies Spiel   (noch nicht verfügbar)
│   ├── Kampagne       (noch nicht verfügbar)
│   └── Was die Weltkarte werden soll + was dafür schon steht
├── Spiel laden        → Spielstände (Kapitel SL); führt direkt ins geladene Gefecht
└── Beenden
```

**Der Spielstand gehört ins Dach, nicht ins Gefechtsmenü.** Ein Stand bringt Karte, Kräfte, Welt und Lage selbst
mit – er braucht keine Aufstellung und keine Kartenwahl. Künftig wird daneben ein Kampagnenstand stehen. Deshalb
wandert die Liste der Spielstände aus dem Ladebildschirm des Gefechtsmenüs (wo sie in SL-M4 zunächst lag) ins
Startmenü; im Gefechtsmenü bleiben die **Aufstellungen**, wo sie hingehören.

---

## 3. Grundsätze

- **Keine Spiellogik in den Widgets.** Wie bisher (F1): Die Menüs arbeiten über `FMilScenarioSetup`,
  `UMilGameInstance` und `UMilSaveSubsystem`. Kein Weltzustand im Widget.
- **Das Gefechtsmenü bleibt, wie es ist.** Es bekommt nur „Zurück" statt „Beenden" und eine Überschrift, die
  sagt, wo man ist. Kein Umbau an Kräftekatalog, Baukasten, Optionen oder Karteneditor.
- **Platzhalter sind als solche gekennzeichnet.** Der Weltkarten-Bildschirm behauptet nichts, was es nicht gibt:
  Die beiden Einstiege sind sichtbar abgeschaltet, und daneben steht, was fehlt und was schon trägt.
- **Ein Weg zurück von überall.** Jeder Bildschirm führt zum Startmenü zurück; das Startmenü ist der einzige
  Ort mit „Beenden".
- **Platzhalter-Optik.** Wie das bisherige Menü: Slate ohne eigene Gestaltung, Lesbarkeit vor Aussehen. Eine
  gestaltete Oberfläche ist ein eigenes Thema (`docs/CONCEPT_FORCES.md`, Phase 8).

---

## 4. Der Weltkarten-Bildschirm

Die Weltkarte selbst ist Version 0.5.x und **nicht Teil dieses Kapitels**. Hier entsteht nur ihr Platz im Menü.
Damit der Bildschirm trotzdem etwas wert ist, zeigt er den ehrlichen Stand:

**Was schon trägt** (und die Weltkarte möglich macht):
- dauerhafte Kennungen über alle Ebenen (`FMilUnitId`, `FMilVehicleId`, `FMilOrgId`)
- ein Zustand in mehreren Auflösungen statt zweier Datenbestände (Aggregation, Simulations-LOD)
- Gliederungen bis zur Brigade, Bataillon als Verband mit eigener Führung
- Speichern und Laden des vollständigen Zustands (Kapitel SL)
- Versorgung, Logistik und Aufträge im Gefecht

**Was fehlt** (Version 0.5.1 bis 0.5.6):
Weltkarte mit Regionen und realer Infrastruktur, Staaten und ihre Streitkräfte, Politik, strategische Logistik,
belastbare Einheitenwerte, Fronten und Schlachtauslösung.

---

## 5. Meilensteine

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| M2-M1 Startmenü | `SMilShell` als Dach mit Gefecht, Weltkarte, Spiel laden, Beenden; Menükarte zeigt es statt des Gefechtsmenüs | Test: Dach baut sich auf, alle vier Einstiege vorhanden |
| M2-M2 Gefechtsmenü eingehängt | `SMilMainMenu` als Unterbildschirm mit „Zurück"; Spielstände wandern ins Dach, Aufstellungen bleiben | Test: Gefecht starten funktioniert weiter wie vorher |
| M2-M3 Weltkarten-Bildschirm | `SMilWorldMenu` als Gerüst mit abgeschalteten Einstiegen und ehrlichem Stand | Sichttest Benutzer |
| M2-M4 Spielstände im Dach | Liste mit Kopfdaten, Laden führt ins Gefecht | Test: Liste zeigt die Stände, Laden setzt den Kartenwechsel in Gang |

Alle vier sind umgesetzt. Der durchgehende Weg – im Gefecht speichern, ins Menü, dort aus der Liste laden,
richtige Karte mit derselben Lage – ist als Test `MilSim.Game.Integration.MenuLoadGame` abgesichert.

## 5a. Dateien

| Datei | Inhalt |
|---|---|
| `Source/MilSimGame/Private/SMilShell.h/.cpp` | das Startmenü: Switcher über Start, Gefecht, Weltkarte, Spielstände |
| `Source/MilSimGame/Private/SMilWorldMenu.h/.cpp` | der Weltkarten-Bildschirm (Gerüst, abgeschaltete Einstiege) |
| `Source/MilSimGame/Private/SMilMainMenu.h/.cpp` | das Gefechtsmenü wie bisher, dazu `OnBack` und ohne „Beenden" |
| `Source/MilSimGame/Private/MilMenuGameMode.cpp` | die Menükarte zeigt `SMilShell` statt `SMilMainMenu` |

Die Slate-Widgets liegen weiter unter `Private`; das Testmodul prüft deshalb nicht ihre Struktur, sondern den
Ablauf dahinter (`UMilGameInstance`, `UMilSaveSubsystem`). Die Optik ist Sache des Benutzers im Sichttest.

---

## 6. Offene Entscheidungen

1. **Name des Spiels im Startmenü:** steht derzeit „MilSim". Bleibt das der Arbeitstitel?
2. **Einstellungen:** Es gibt heute keinen Einstellungsbildschirm (Auflösung, Lautstärke, Tastenbelegung). Soll
   das Startmenü einen bekommen, oder bleibt es bei den Projekteinstellungen?
3. **Weltkarte als eigenes Kapitel:** Wann wird Version 0.5.1 (Weltkarte, Regionen, Infrastruktur) angegangen –
   direkt nach den Menüs oder nach der Einheitentaktik?
