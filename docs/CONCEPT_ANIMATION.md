# CONCEPT_ANIMATION.md – Kapitel AN Soldaten-Animation

Stand: **umgesetzt 2026-11-14** (Tag `animation`; freigegeben mit allen Empfehlungen aus §6, „mache nach dem konzept
das Kapitel fertig“). Umsetzung und Abweichungen: §7. Sichttest des Benutzers offen.
Gehört zu FM-6 aus `docs/CONCEPT_MODELS.md` (FM-6a „Soldat Messmuster“). Die MetaHuman-Figuren aus FM-6b bleiben
ein späterer Schritt; dieses Kapitel macht die **vorhandenen eigenen Figuren beweglich** und legt den Weg so an,
dass bessere Körper und Bewegungen später nur ausgetauscht werden.

---

## 1. Ausgangslage (geprüft)

- Soldaten sind **drei statische Figuren** aus `Scripts/Blender/build_soldiers.py` (stehend, kniend, liegend; je
  ~1 500 Dreiecke, Eckpunktfarben, Fraktionsfarbe im Alphakanal über `M_MilSoldier`).
- Darstellung: **nah** (bis 80 m, höchstens 256) eigener Actor `AMilUnitRepresentationActor` mit Komponente
  `Figure` aus einem Pool; **mittel/fern** Instanzen in `UMilRepresentationSubsystem`, gruppiert nach Zustand ×
  Haltung. Die Figuren **gleiten** in fester Haltung. Es gibt keinen Haltungswechsel, kein Feuern, kein Nachladen,
  keinen Tod als Bewegung.
- Was die Simulation je Soldat schon liefert und was die Animation braucht:
  - Haltung `FMilUnitPosture` mit `Current`, `Target` und der Wechselzeit `TransitionRemaining`.
  - Ort und Blickrichtung, dazu der vorige Schritt, aus dem sich die Geschwindigkeit ergibt.
  - Ziel und Feuerart (`FMilUnitCombat`), Waffenzustand (`FMilUnitWeaponState`).
  - Gesundheit: verwundet oder gefallen.
  - Schüsse, Treffer und Würfe als Ereignisse des Kampfsystems (`OnFxShots`, dieselben wie Ton und Effekte).
- In der Engine 5.7 vorhanden:
  - `AnimToTexture` (Bewegung in Texturen backen).
  - IK Rig und Retargeting, die für ein späteres Umziehen auf ein anderes Skelett nötig sind.
  - ControlRig und MotionWarping.
  - Es gibt **keine** fertigen militärischen Bewegungen; die Vorlagen der Engine kennen kein Knien, Liegen,
    Kriechen und keinen Anschlag.

## 2. Was ich liefern kann und was nicht – bitte lesen

- **Kann:**
  - Ein eigenes Skelett und eine gewichtete Figur per Blender-Skript.
  - **Bewegungen als Schlüsselbilder, die das Skript berechnet**: Gehen, Laufen, Kriechen, Anschlag, Rückstoß,
    Nachladen, Wurf, Treffer, Fallen.
  - Einlesen per Skript und Ablauf in C++, abgeleitet aus dem Simulationszustand.
  - Die Stufen nah, mittel und fern.
  - Messung und Tests.
- **Kann nicht:** Bewegungen in Motion-Capture-Qualität erfinden. Berechnete Schlüsselbilder wirken aus
  Spielabstand (20–200 m) glaubwürdig, aus der Nähe aber **steifer** als echte Aufnahmen. Der Weg zu echten
  Aufnahmen bleibt offen: Freie Motion-Capture-Sätze oder eigene Aufnahmen werden später auf dasselbe Skelett
  umgezogen (Retargeting). Der Code merkt davon nichts, weil die Bewegungen ein **Austauschpunkt** sind (Katalog wie
  beim Ton).

## 3. Architektur

1. **Animationszustand als reine Funktion im Kern** (`MilAnim.h`, ohne Engine-Darstellung, mit Core-Tests):
   - `MilSim::Anim::Classify` bildet Haltung, Wechsel, Geschwindigkeit, Ziel, Feuerart, Verwundung und Tod ab auf
     einen Zustand `EMilAnimState`. Die Zustände sind:
     - Stehen, Gehen, Laufen
     - Knien, Kniend gehen
     - Liegen, Kriechen
     - Anschlag stehend, kniend und liegend
     - Haltungswechsel
     - Gefallen
   - Dazu **Einmalbewegungen** aus Ereignissen: Schuss (Rückstoß), Nachladen, Wurf, Treffer, Tod mit Fallrichtung.
   - **Schrittphase aus der zurückgelegten Strecke**, nicht aus der Zeit, damit die Füße nicht rutschen, wenn sich
     die Geschwindigkeit ändert. Der Versatz je Soldat ist aus der ID reproduzierbar, damit eine Gruppe nicht im
     Gleichschritt läuft.
   - Nur Darstellung: Kein Spielwert hängt an der Animation.
2. **Nah (bis 80 m, ≤ 256): Skeletal Mesh mit eigener AnimInstance in C++** (`UMilSoldierAnimInstance`, ohne
   Animations-Blueprint, damit nichts per Hand im Editor gebaut werden muss):
   - Die Sequenzen werden direkt abgespielt, mit 0,2 s Überblendung zwischen Zuständen.
   - Eine **Oberkörper-Schicht** (Anschlag, Rückstoß, Nachladen, Wurf) liegt über dem Unterkörper (Gehen, Knien),
     damit im Gehen geschossen werden kann.
   - Drehen auf der Stelle über die Hüfte.
3. **Mittel (80–300 m): Einzelbilder statt Skelett.**
   - Das Blender-Skript backt jede Schleife (Gehen, Laufen, Kriechen) in **8 Einzelbilder als statische Figuren**.
   - Die Instanzen wechseln das Einzelbild nach der Schrittphase.
   - Kosten: einige Dutzend Figuren mehr in den vorhandenen Instanzgruppen, kein Skelett, keine neue Technik.
   - Gegenprobe bei der Messung: `AnimToTexture` (eine Figur, Bild je Instanz im Material). Gewählt wird, was
     billiger ist (Entscheidung D2).
4. **Fern (über 300 m): unverändert** drei Haltungsfiguren. Aus dieser Entfernung ist ein Schritt nicht zu sehen.
5. **Bewegungskatalog als Austauschpunkt:** `UMilAnimCatalog` (Datenasset `DA_AnimCatalog`) enthält:
   - die Sequenz je Zustand und Einmalbewegung,
   - die Einzelbilder je Schleife,
   - die Schrittlänge je Gangart, mit der Strecke in Schrittphase umgerechnet wird.

   Fehlt ein Eintrag, fällt die Darstellung auf die statische Figur zurück und `LogMilSimVisual` meldet es.

## 4. Bewegungsliste (Stufe 1, berechnet im Blender-Skript)

| Gruppe | Bewegungen |
|---|---|
| Fortbewegung | Stehen (Atmen), Gehen, Laufen, Knien, kniend Gehen, Liegen, Kriechen, Drehen auf der Stelle |
| Gefecht | Anschlag stehend, kniend und liegend; Rückstoß (Schicht); Nachladen in drei Haltungen; Handgranate werfen |
| Übergänge | Stehen ↔ Knien, Knien ↔ Liegen, Stehen → Liegen (Hinwerfen) |
| Treffer und Tod | Treffer (Zusammenzucken), Fallen nach vorn, hinten und zur Seite (je Haltung), Liegen tot |

Zurückgestellt (Stufe 2 bzw. später):
- Aufsitzen und Absitzen an Fahrzeugen
- Klettern und Graben
- Verwundete tragen
- Nahkampf
- Handzeichen
- Gesichter

## 5. Meilensteine

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| **AN-M1** | Animationszustand im Kern: `Classify`, Schrittphase aus Strecke, Einmalbewegungen aus Ereignissen | Core-Tests (Zustand je Lage, Phase ohne Rutschen, Versatz reproduzierbar) |
| **AN-M2** | Skelett (~22 Knochen) und gewichtete Figur aus der bestehenden Soldatenfigur, alle Bewegungen aus §4 berechnet (`Scripts/Blender/build_soldier_rig.py`), Einlesen (`import_soldier_anims.py`), Katalog `DA_AnimCatalog` | Einlese-Prüfung (Knochen, Sequenzlängen, Wurzelbewegung), Fotostudio-Bilder je Bewegung |
| **AN-M3** | Nah: Skeletal-Komponente im Repräsentations-Actor, `UMilSoldierAnimInstance` mit Überblendung, Oberkörper-Schicht und Drehen; Fraktionsfarbe wie bisher | Integrationstest (Zustand → gespielte Sequenz), **Sichttest** |
| **AN-M4** | Mittel: gebackene Einzelbilder je Schleife, Bildwechsel in den Instanzgruppen; Gegenprobe AnimToTexture | Grafik-Lastfall `MilSimPerf.Graphics.Fight_5000` je Stufe, **Entscheidungspunkt D2** |
| **AN-M5** | Gefechtsereignisse sichtbar: Rückstoß und Mündungsfeuer am Waffensockel, Nachladen, Wurf, Treffer, Tod mit Fallrichtung, Haltungswechsel als Übergang | Integrationstest Ereignis → Einmalbewegung, Sichttest |
| **AN-M6** | Abschluss: Budget (Bilder/s und Spiel-Thread je Stufe), Doku, Tag `animation` | `docs/PERFORMANCE.md`, volle Testreihe |

Budget (Vorschlag):
- Fight 5 000 mit Animation höchstens 10 % weniger Bilder/s als heute (Figuren nah 63–66 / weit 73–76).
- Spiel-Thread für die Animation nah ≤ 1 ms bei 256 Figuren.

## 6. Entscheidungen (bitte vor dem Start)

1. **D1 Herkunft der Bewegungen.**
   - **Empfehlung:** Stufe 1 berechnet im Blender-Skript (sofort möglich, eigenes Werk, aus Spielabstand gut). Die
     Bewegungen werden später über den Katalog durch Aufnahmen ersetzt.
   - Alternative: gleich freie Motion-Capture-Sätze suchen und umziehen. Dabei muss jede Lizenz vor dem
     Herunterladen geprüft und ins Register eingetragen werden. Militärische Bewegungen fehlen dort meist.
2. **D2 Mittlere Stufe.**
   - **Empfehlung:** Einzelbilder zuerst, AnimToTexture nur als Messvergleich in AN-M4. Die Wahl fällt nach der
     Messung.
3. **D3 Grenzen nah/mittel.**
   - **Empfehlung:** Die heutigen Werte bleiben (80 m, 256 Actors); 80–300 m mittel mit Einzelbildern.
4. **D4 Skelett.**
   - **Empfehlung:** eigenes, schlankes Skelett jetzt. Ein späteres MetaHuman bekommt die Bewegungen per IK Rig
     und Retargeting. Ein MetaHuman-Skelett gleich zu nehmen, hieße hunderte Knochen und Lizenzprüfung vor dem
     ersten Schritt.
5. **D5 Reihenfolge.**
   - **Empfehlung:** AN-M1 → AN-M2 → AN-M3, dann dein **Sichttest**. Erst danach AN-M4 und AN-M5, damit die Machart
     früh beurteilt wird.

---

## 7. Umsetzung (2026-11-14)

| Meilenstein | Umgesetzt | Dateien |
|---|---|---|
| **AN-M1** | `MilSim::Anim::Classify`/`Update`: 12 Zustände (`EMilAnimState`), Einmalbewegungen mit Vorrang (`EMilAnimAction`: Schuss < Nachladen < Wurf < Treffer < Haltungswechsel < Fallen) aus Zustandswechseln – Patrone weniger = Schuss, Nachladen hält, solange die Simulation nachlädt, Gesundheit weniger = Treffer, Wurf über `UMilCombatSubsystem::OnGrenadeThrown`, Haltungswechsel aus `FMilUnitPosture::Target`, kampfunfähig fällt nach hinten und liegt dann („Down“), gefallen hält das Ende des Fallens. Schrittphase aus der Strecke, Versatz aus der ID. Werte in `FMilAnimParams` (Einstellung `Anim`) | `MilAnim.h/.cpp` |
| **AN-M2** | Blender-Skript mit eigenem Skelett (**19 Knochen** statt der geschätzten ~22: Becken, Bauch, Brust, Hals, Kopf, Waffe, je Seite Ober-/Unterschenkel, Fuß, Ober-/Unterarm, Hand; starre Teile je Knochen) und eigener Zwei-Knochen-IK; **34 Bewegungen** als berechnete Schlüsselbilder (11 Zustände, Schuss/Nachladen/Wurf/Treffer je Haltung, 5× Fallen, 6 Haltungswechsel), Vorschaubilder (`--preview`, Workbench). Einlesen per Skript, Katalog `DA_AnimCatalog` (`UMilAnimCatalog`, Namensschema im Kopf von `MilAnimCatalog.h`). Die statischen Haltungsfiguren `SM_Soldier_Stand/Kneel/Prone` kommen jetzt aus derselben Figur | `Scripts/Blender/build_soldier_rig.py`, `Scripts/Python/import_soldier_anims.py`, `MilAnimCatalog.h` |
| **AN-M3** | `UMilSoldierAnimInstance` ohne Animations-Blueprint: eigener Proxy (`Evaluate`) tastet die Sequenzen ab, blendet Zustandswechsel 0,2 s über und legt eine Oberkörper-Schicht (Brust aufwärts, Arme, Waffe) mit 0,1 s Ein-/Ausblenden darüber; Anschlag im Gehen über dieselbe Schicht. Skelett-Komponente im Darstellungs-Actor, Fraktionsfarbe wie bisher | `MilSoldierAnimInstance.h/.cpp`, `MilUnitRepresentationActor.*` |
| **AN-M4** | Mittlere Stufe: 4 Schleifen × 8 gebackene Einzelbilder (Gehen, Laufen, kniend Gehen, Kriechen) als statische Figuren in den vorhandenen Instanzgruppen (Schlüssel Zustand + 4 × Figur, Figur 3..34 = Einzelbild), bis `AnimFrameDistance` (300 m). **D2:** Einzelbilder genügen dem Budget; der AnimToTexture-Vergleich wurde **nicht** gemessen (nicht nötig, zurückgestellt) | `MilRepresentationSubsystem.*` |
| **AN-M5** | Ereignisse sichtbar: Rückstoß (Oberkörper), Nachladen, Wurf, Treffer, Fallen in drei Richtungen bzw. je Haltung, Haltungswechsel als Ganzkörperbewegung. **Mündungsfeuer an der Waffe (nachgezogen 2026-11-15):** Knochen `muzzle` an der Waffe (Skelett jetzt 20 Knochen), das Effektereignis nennt den Schützen (`FFxShot::Shooter`), `UMilFxSubsystem` fragt `UMilRepresentationSubsystem::GetMuzzleLocation` – bei nahen Figuren mit Skelett sitzen Mündungsfeuer und Leuchtspur an der Waffe, sonst wie bisher am Simulationsort | `MilAnim.cpp`, `MilSoldierAnimInstance.cpp` |
| **AN-M6** | Messung (`docs/PERFORMANCE.md`): 107 Skelette nah kosteten ~15 % Bilder/s (Render-Thread, dynamische Figuren). Daher **Skelett nur bis `AnimSkeletonDistance` 40 m und höchstens `MaxAnimSkeletons` 64**; die übrigen nahen Figuren zeigen die gebackenen Einzelbilder (Komponente `Figure`). Danach −8 bis −9 % (Budget −10 %). Dazu Update-Raten-Optimierung der Engine und feste Grenzen | `MilUnitRepresentationActor.cpp`, Einstellungen |

**Gelernt (Stolperfallen):**
- Blender → Unreal mit Skelett: Figur und Bewegungen mit `apply_scale_options="FBX_SCALE_ALL"` ausgeben und beim
  Einlesen `convert_scene_unit=True` setzen, sonst kommen die Knochen der Bewegungen in **Metern** an. Außerdem: Der
  Import **über eine bestehende Figur** wechselte bei jedem Lauf zwischen richtiger Größe und 1/100 (190, 2, 190, 2 cm),
  unabhängig von den Optionen. `import_soldier_anims.py` löscht die Figur deshalb vor dem Einlesen, prüft die Größe und
  wiederholt notfalls. Statische Figuren bleiben bei `FBX_SCALE_NONE`.
- Das Skelett-Asset ist ein eigenes Paket und muss ausdrücklich gespeichert werden, sonst finden die Bewegungen es beim
  nächsten Start nicht.
- Materialplätze eines Skeletal Mesh per Python neu aufbauen (`unreal.SkeletalMaterial(...)`); das Ändern der
  zurückgegebenen Kopien wirkt nicht.
- `bmesh` verwendet nach dem Abschrägen freie Flächenplätze wieder – Zuordnungen (Knochen, Farbe) als Flächenschicht
  markieren, nicht über die Reihenfolge.

**Tests:** `MilSim.Core.Anim.State`, `MilSim.Game.Anim.Catalog`, `MilSim.Game.Integration.Anim`; Bilder
`MilSimPerf.Anim.Shots` über `Scripts/run_gfx.sh` (Saved/Studio/Anim_*.png).

**Offen:** Sichttest des Benutzers; Stufe 2 (Bewegungsaufnahmen, MetaHuman über Retargeting);
Aufsitzen/Absitzen, Nahkampf, Graben, Tragen (zurückgestellt, §4).

---

## 8. Erweiterung: Tätigkeiten (2026-11-15)

Aus der zurückgestellten Liste (§4) umgesetzt, soweit die Simulation den Zustand kennt:

| Bewegung | Auslöser in der Simulation | Art |
|---|---|---|
| **Nahkampf** (`Melee`) | Nahkampf-Maske des Kampfsystems, am Ort | Schleife: Ausfallschritt und Stoß mit der Waffe |
| **Schanzen** (`Dig`) | neu `UMilEngineeringSubsystem::IsWorkingOnSite` (wer beim letzten Bauschritt am Bauwerk gearbeitet hat) | Schleife: einstechen, anheben, zur Seite werfen – ohne Werkzeug (PLATZHALTER) |
| **Erste Hilfe** (`Treat`) | neu `UMilMedicalSubsystem::IsTreating` (Sanitäter bzw. erster Helfer am Verwundeten) | Schleife: kniend über den Verwundeten gebeugt |
| **Aufsitzen** (`Mount`) | `UMilCrewSubsystem::IsBoarding`, am Einstieg | Schleife: greift nach oben, setzt den Fuß auf |
| **Absitzen** (`Dismount`) | Wechsel „im Fahrzeug“ → „draußen“ (Darstellung merkt es je Soldat) | einmalig: Absprung, Landung in der Hocke |

Bei Schanzen, Erster Hilfe und Aufsitzen hängt die Waffe auf dem Rücken. Im Lauf gilt weiter die Gangart (der Ansturm
im Nahkampf läuft). Der Katalog hat damit **39 Bewegungen**; das Skelett 20 Knochen (mit `muzzle`).

**Nicht umgesetzt:** *Verwundete tragen* – die Simulation kennt kein Tragen (Verwundete werden am Ort versorgt und vom
Sanitätsfahrzeug aufgenommen); dafür steht die Erste Hilfe. Sitzen im offenen Fahrzeug, Werkzeug in der Hand und
Einzelbilder dieser Tätigkeiten für die mittlere Stufe fehlen ebenfalls.
