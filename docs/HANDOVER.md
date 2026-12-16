# HANDOVER.md – Übergabe an eine neue KI-Sitzung (Stand 2026-12-17)

Dieses Dokument richtet sich an die nächste KI, etwa Claude Code oder ein anderes Werkzeug. Es macht sie arbeitsfähig,
auch auf einem **anderen Rechner** und ohne Zugriff auf frühere Chats oder deren Gedächtnis. Was hier steht, war
bisher teils nur im Gedächtnis der früheren Sitzungen abgelegt.

Lesereihenfolge: dieses Dokument → [`CLAUDE.md`](../CLAUDE.md) (verbindliche Projektregeln) →
[`docs/STATUS.md`](STATUS.md) (oberste Absätze = neuester Stand) → [`docs/ROADMAP.md`](ROADMAP.md) → das Konzept
des Kapitels, an dem gearbeitet wird (`docs/CONCEPT_*.md`).

---

## 1. Der Benutzer und die Zusammenarbeit

- **Sprache:** Deutsch, auch in Commits, Doku und Kommentaren.
- **Freigabe:** Der Benutzer gibt Pläne und Meilensteine knapp mit **„ok“** frei. Entscheidungen mit echten
  Alternativen (Tastenbelegung, Lösungsansatz, Umfang) werden **vorher gefragt**, nicht selbst getroffen.
- **Sichttests und Hörtests macht der Benutzer** im Editor. Automatische Tests decken Optik und Bedienung nicht ab.
  Nach jedem sichtbaren Meilenstein konkrete Prüfschritte nennen und ehrlich sagen, was nicht selbst geprüft wurde.
- **Den Editor nie selbst schließen.** Meldet der Build „Live Coding active“, den Benutzer bitten, ihn zu schließen.
- **Nichts löschen und keine destruktiven Git-Aktionen ohne Bestätigung.** Gepusht wird nur auf ausdrücklichen Wunsch.
- **Commits** nach grünen Tests, mit Präfix des Meilensteins, zum Beispiel `NP-M3: …`. Dazu die Co-Authored-By-Zeile des
  verwendeten Modells.
- **Tests:** Während eines Kapitels nur die betroffenen Tests laufen lassen; die volle Reihe erst am Kapitelende.
- **Platzhalter** klar als PLATZHALTER kennzeichnen. Keine APIs erfinden; Engine-Quelltext prüfen.
- Auf viele Hintergrundprozesse verzichten. Der Benutzer arbeitet am selben Rechner, und Builds nahmen ihm früher die
  Maus weg (siehe §4, Build-Threads).

## 2. Rechner einrichten (auch auf einem neuen Rechner)

### 2.1 Werkzeuge

| Werkzeug | Bisheriger Pfad | Hinweis |
|---|---|---|
| Unreal Engine 5.7.4 (Launcher) | `D:\UE_5.7` | Version genau einhalten; das Projekt ist auf 5.7 festgelegt |
| Visual Studio 2022 (MSVC 14.44, Windows SDK 10.0.26100) | beliebig | Workload „Spieleentwicklung mit C++“ |
| Git mit **Git LFS** | – | ohne LFS fehlen alle `.uasset`, `.umap`, `.fbx`, `.png` und `.wav` |
| Git Bash | – | die Hilfsskripte `Scripts/*.sh` sind Bash |
| Python 3 | im `PATH` als `python` | für die Datengeneratoren `Scripts/make_*_data.py` |
| Blender 4.2 LTS | `D:\Blender\blender.exe` | nur zum Neuerzeugen von Modellen |

### 2.2 Holen

```powershell
git lfs install
git clone git@github.com:Ben617/MilSim.git D:\MilSimClaude
cd D:\MilSimClaude
git switch korrekturen-ortschaft-wasser
```

- Der Klon lädt rund 6 GB LFS-Daten. Das kostenlose GitHub-Konto hat **10 GB LFS-Download pro Monat**, also nicht
  mehrfach neu klonen.
- Die Weltkarte liegt auf dem Branch `weltkarte`. Bisher war sie als eigener Arbeitsordner (git worktree) neben dem
  Hauptordner eingerichtet:

  ```powershell
  git worktree add D:\MilSimClaude-Weltkarte weltkarte
  ```

### 2.3 Feste Pfade – wichtigste Falle auf einem neuen Rechner

C++-Quelltext und `Config/` enthalten keine Rechnerpfade. Die **Skripte** schon: rund 100 Dateien unter
`Scripts/Python/`, `Scripts/Blender/` und `Scripts/*.sh` haben feste Pfade eingetragen, nämlich
`D:/MilSimClaude`, `D:/UE_5.7` und `D:/Blender/blender.exe`. Auch die Befehle in `CLAUDE.md` und `docs/STATUS.md`
nennen diese Pfade.

- **Einfachster Weg:** Auf dem neuen Rechner dieselben Pfade verwenden, also das Projekt nach `D:\MilSimClaude`, die
  Engine nach `D:\UE_5.7` und Blender nach `D:\Blender`. Dann läuft alles unverändert.
- **Sonst:** Die Pfade zentral ersetzen und den Benutzer vorher fragen; das ist eine eigene, kleine Aufgabe. Finden
  lassen sie sich so:

  ```bash
  git grep -n -I -E "D:[/\\\\](MilSimClaude|UE_5\.7|Blender)" -- Scripts
  ```

  Danach `CLAUDE.md` (Abschnitt Umgebung) anpassen.

### 2.4 Rechnereinstellungen außerhalb des Repos

- **Build-Threads auf 10 begrenzt** (Wunsch des Benutzers). Die Datei
  `%APPDATA%\Unreal Engine\UnrealBuildTool\BuildConfiguration.xml` liegt nicht im Repository und muss auf einem neuen
  Rechner neu angelegt werden. Nicht zurücksetzen:

  ```xml
  <?xml version="1.0" encoding="utf-8" ?>
  <Configuration xmlns="https://www.unrealengine.com/BuildConfiguration">
  	<BuildConfiguration><MaxParallelActions>10</MaxParallelActions></BuildConfiguration>
  	<UnrealBuildAccelerator><MaxWorkers>10</MaxWorkers></UnrealBuildAccelerator>
  	<ParallelExecutor><MaxProcessorCount>10</MaxProcessorCount></ParallelExecutor>
  </Configuration>
  ```

- **Git-Identität:**

  ```powershell
  git config user.name "Ben617"
  git config user.email "benjamin.feyer@mailbox.org"
  ```

  Die globale Git-Adresse auf dem alten Rechner war noch eine andere; die Historie wurde am 2026-12-16 vereinheitlicht.
- **Zen-DDC:** Unreal-Läufe wurden mit `-ddc=InstalledNoZenLocalFallback` gestartet, weil der Zen-Dienst zeitweise
  nicht erreichbar war.
- **Laufwerk C: frei halten.** Ein volles Laufwerk C: lässt Tests mit „Error flushing file … FilterBar.json“
  scheitern.

### 2.5 Erster Lauf auf dem neuen Rechner

1. Projektdateien erzeugen und bauen; die Befehle stehen in `CLAUDE.md` und `README.md`. Der Editor muss dabei
   geschlossen sein.
2. Volle Testreihe ausführen: `sh Scripts/run_tests.sh "MilSim."` (etwa 30 Minuten). Zuletzt waren **560/560** grün.
3. Lastfälle messen: `sh Scripts/run_perf.sh "MilSimPerf.Stress.Fight_5000" 1` und `"MilSimPerf.World.Mech_5000"`.
   Die Werte sind rechnerabhängig; auf einem neuen Rechner eine neue Basis messen und in `docs/PERFORMANCE.md`
   vermerken.
4. Gelingt etwas davon nicht, zuerst die Pfade aus §2.3 prüfen.

## 3. Stand und Branches (2026-12-17)

| Branch | Auf GitHub | Stand |
|---|---|---|
| `korrekturen-ortschaft-wasser` | ja | Hauptentwicklung. Zuletzt NP-M1/NP-M2 (Ukraine und Polen), Nachtrag NV-M5, Defile-Korrektur der Tests, README |
| `weltkarte` | ja | strategische Weltkarte, zuletzt WK9-M4. Nächster Schritt dort: WK9-M5 Entscheidungen und Verzweigungen (`docs/CONCEPT_WORLDMAP9.md` auf dem Branch) |
| `zusammenfuehrung`, `master` | nein | nur lokal auf dem alten Rechner. `zusammenfuehrung` ist vollständig in `weltkarte` enthalten, `master` ist ein alter Stand |

- Die beiden Hauptbranches sind **nicht zusammengeführt**. Zusammenführen nur auf Anweisung des Benutzers. Die
  Gefechtsschnittstelle zwischen beiden ist verbindlich geregelt: `docs/CONCEPT_BATTLE_INTERFACE.md`.
- Am 2026-12-16 wurde die Historie vor dem ersten Push umgeschrieben: E-Mail vereinheitlicht und alte Zwischenstände
  großer Binärdateien entfernt, um das LFS-Kontingent einzuhalten. In alten Commits fehlen deshalb Modelle und
  Texturen. Die Spitzen sind vollständig.
- **Nicht im Repository**, nur auf dem alten Rechner:
  - 12 lokal geänderte Audio-Platzhalter (`Content/MilSim/Audio/Placeholder/*.uasset`), die bewusst nicht committet sind;
  - die Datei `Data/Art/Vehicles/Source/DA_Vehicle_RUS_Kupol_Station0.fbx`, die nicht ohne Rückfrage gelöscht werden soll;
  - die Sicherungs-Refs `refs/backup-vor-email/*` und `refs/backup-vor-lfs/*`.

### 3.1 Offene Punkte (Auswahl, Details in `docs/STATUS.md`)

- **NP-M3:** Die Werte von Ukraine und Polen per Websuche belegen und die angeglichenen Modellmaße prüfen
  (`docs/CONCEPT_NATIONAL_UKR_POL.md` §3/§4). Das war der zuletzt angebotene nächste Schritt.
- **Sichttests des Benutzers:** Viele sind offen, darunter die 85 neuen Modelle, Kapitel ST, UP, BR, AN, GR, die
  Effekte und der Hörtest Ton. Siehe die jeweiligen Absätze in STATUS.
- **NV-M5-Rest:** Die Werte von SLC-2 und den Werkstattwagen sind nicht belegt.
- **Zurückgestellte Spieltestpunkte:** `docs/STATUS.md` §8j.
- Weitere Kapitel gemäß `docs/ROADMAP.md` und `docs/VISION_LONGTERM.md`, aber nur nach Absprache mit dem Benutzer.

## 4. Arbeitsweise und Fallen (aus der bisherigen Arbeit)

- **Ablauf je Meilenstein:** Plan → Freigabe („ok“) → Umsetzung → Build → betroffene Tests → Doku (STATUS, Konzept,
  gegebenenfalls `CLAUDE.md`, `ARCHITECTURE.md`) → Commit. Das Schema steht in `CLAUDE.md`.
- **Mehrere KI-Instanzen:** eine Instanz je Branch; eine zweite arbeitet in einem eigenen worktree. Vor jedem
  Meilenstein `git log` und `git status` prüfen. Während der Arbeit steht ganz oben in `docs/STATUS.md`
  „In Arbeit: <Kapitel>, seit <Datum>“; die Zeile wird mit dem Commit entfernt. Lastfälle nur messen, wenn keine
  andere Instanz baut oder testet.
- **Testfilter:** `MilSim.` **mit Punkt**. Ohne Punkt laufen auch die Lasttests `MilSimPerf.*` mit.
- **Lastfallnamen** enden auf `_5000`, obwohl 5 040 Soldaten simuliert werden. Ein falscher Name misst nichts, und
  `run_perf.sh` zeigt dann alte Zeilen aus `Saved/Benchmarks/summary.csv`. Nach jedem Lauf prüfen, ob neue Zeilen
  entstanden sind und ob der Test selbst bestanden hat (`grep "Result={" Saved/Logs/MilSim.log`).
- **Messrauschen:** Die Lastfälle streuen um ±10 %, Fight auch einmal +20 %. Nur Läufe derselben Sitzung vergleichen.
  Andere Programme auf dem Rechner verfälschen die Werte.
- **Budgets:** Mech Mittel ≤ 10,5 ms und p99 ≤ 16 ms. Die übrigen stehen in `docs/PERFORMANCE.md`.
- **Inhalte entstehen aus Skripten.** `.uasset` nicht von Hand ändern, sondern die erzeugenden Skripte
  (`Scripts/Python/*.py` als Commandlet `-run=pythonscript`) und die CSV-Daten.
  - Reihenfolge für neue Nationen: Generator `Scripts/make_*_data.py` → `import_real_data.py` →
    `import_vehicle_models.py`. Die Modelleinfuhr braucht die Fahrzeugdefinitionen.
  - **`make_nation_data.py` nicht ohne Abgleich ausführen.** Er überschreibt nachgetragene Werte; wenn doch, danach
    `make_nv_data.py`.
- **Blender:** Modelle kommen in Unreal an der Y-Achse gespiegelt an. Y-Lagen in Daten wie Eingänge oder Plätze
  deshalb in Unreal-Koordinaten angeben.
- **Git Bash:** Pfade wie `/Game/...` werden umgeschrieben; `MSYS_NO_PATHCONV=1` voranstellen. Lange
  Python-Heredocs scheitern gern, Patches besser als Datei schreiben.
- Weitere Fallen: Tabelle in `docs/STATUS.md` §6.

## 5. Startprompt für die neue Sitzung

```
Lies docs/HANDOVER.md, dann CLAUDE.md, docs/STATUS.md (oberste Absätze) und docs/ROADMAP.md.
Arbeitsbranch: korrekturen-ortschaft-wasser (Weltkarte: Branch weltkarte, eigener worktree).
Prüfe zuerst die Einrichtung des Rechners nach HANDOVER §2 (Pfade, LFS, Build, Tests).
Antworte auf Deutsch und arbeite nach dem Meilenstein-Schema; frage vor Entscheidungen.
Nächster vorgeschlagener Schritt: NP-M3 (Werte Ukraine/Polen per Websuche belegen) – erst nach Freigabe.
```
