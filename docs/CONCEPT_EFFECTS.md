# Kapitel FX – Effekte (Schüsse, Einschläge, Treffer, Feuer, Rauch)

Stand: 2026-11-13. Auftrag des Benutzers: „mache auch ein eigenes Kapitel für Effekte, wie Schüsse, Einschläge,
Treffer, Feuer, Rauch usw.“ Ersetzt den Meilenstein GR-M9 (Effekte) aus `docs/CONCEPT_CONTENT.md`.

## 1 Ausgangslage

| Was | Heute | Art |
|---|---|---|
| Schuss | nichts; Linie nur mit `MilSim.Debug.ShowShots` | Debug |
| Einschlag, Treffer | nichts; Markierung nur mit `MilSim.Debug.ShowImpacts` | Debug |
| Explosion | Ring aus Würfeln, der sich ausdehnt (`AMilExplosionRingActor`) | Platzhalter |
| Brand im Gebäude | oranger Quader auf dem Dach (`AMilStructureActor::SetFireVisual`) | Platzhalter |
| Nebel | sechs halbdurchsichtige Kugeln je Wolke (`AMilSmokeActor`) | Platzhalter |
| zerstörtes Fahrzeug | Darstellung schwarz, kein Feuer, kein Rauch | – |
| Leuchtkugel, Signal | Kugel mit Licht bzw. grüner Ring | Platzhalter |

Die Simulation kennt alle Ereignisse bereits: Schüsse (Sofortstrahl und Geschoss), Einschläge (Welt, Soldat, Fahrzeug),
Explosionen (`OnExplosion`), Abschüsse von Steilfeuer (`OnShellLaunched`), Brand je Gebäude und Raum, Nebelwolken mit
Wind, zerstörte Fahrzeuge.

## 2 Entscheidung: eigenes Partikelsystem aus Instanzen statt Niagara

- **Niagara-Systeme lassen sich nicht per Skript bauen.** Die Python-Schnittstelle der Engine kann Emitter weder
  anlegen noch ihre Module setzen; jedes System wäre Handarbeit im Editor. Alles andere im Projekt entsteht aus
  Skripten und Daten (Modelle, Materialien, Kataloge).
- **Die Effekte eines Gefechts sind einfach, aber zahlreich:** Hunderte Mündungsfeuer und Einschläge je Sekunde,
  dazu Leuchtspur, Rauch und Feuer. Das sind kurzlebige Flächen mit Farbe, Größe und Bewegung, keine komplexen
  Simulationen.
- **Lösung:** ein kleines Partikelsystem im Kern (`MilSim::Fx`, reine Funktionen, testbar) und eine Darstellung aus
  drei Instanzensätzen (additiv: Blitz, Feuer, Leuchtspur, Funken; durchscheinend: Rauch, Staub, Spritzwasser;
  undurchsichtig: Trümmer). Die Flächen werden auf der CPU zur Kamera gedreht. Ein Zeichenaufruf je Satz, wie bei
  der Vegetation.
- **Effekte sind Daten** (`UMilFxCatalog`, angelegt von `Scripts/Python/create_fx_content.py`): Emitter mit
  Anzahl, Lebensdauer, Geschwindigkeit, Kegel, Größe und Farbe über die Lebenszeit, Schwerkraft, Luftwiderstand,
  Wind, Streckung. Dazu die Zuordnung Waffenklasse → Mündungsfeuer/Leuchtspur und Untergrund → Einschlag.
- **Nur Darstellung.** Kein Effekt wirkt auf die Simulation zurück; die Simulation läuft ohne Effektsystem gleich
  (Tests ohne Bild, späterer Server).
- **Budget:** höchstens `MaxParticles` je Satz. Neue Effekte werden über die Entfernung zur Kamera ausgedünnt
  (je Effekt `MaxDistance`); die Grafikstufe (`EffectsQuality`) setzt Budget und Dichte.
- Niagara bleibt möglich: Der Katalog ist der Austauschpunkt. Ein späteres Niagara-System für einen Schlüssel
  würde den Emitter des Katalogs ersetzen, ohne die Ereignisse zu ändern.

## 3 Meilensteine

| Nr. | Inhalt | Prüfung |
|---|---|---|
| FX-M1 | **Kern und Darstellung:** `MilSim::Fx` (Emitter, Teilchenpool mit Budget, Schritt), `UMilFxCatalog`, `UMilFxSubsystem` (Bildtakt, Kamera-Ausdünnung), `AMilFxActor` mit drei Instanzensätzen; Fläche und Trümmerstück aus Blender, drei Materialien | `MilSim.Core.Fx` |
| FX-M2 | **Schüsse:** Mündungsfeuer je Waffenklasse (Gewehr, MG, Kanone, Panzerabwehr, Geschütz), Leuchtspur (MG und Kanone, Anteil als Daten), Abschussrauch bei Steilfeuer und Raketen; Ereignisse `OnShots` aus dem Kampfsystem | `MilSim.Game.Integration.FxEvents` |
| FX-M3 | **Einschläge und Treffer:** Einschlag nach Untergrund (Erde, Straße, Wasser, Schnee, Gebäude), Treffer auf Fahrzeug (Funken, bei Durchschlag Blitz), Treffer auf Soldat | ebenda |
| FX-M4 | **Explosionen:** Feuerball, Blitzlicht, Druckstaub, Rauchsäule, Trümmer; im Wasser Wassersäule; ersetzt den Ring | ebenda, Bilder |
| FX-M5 | **Feuer und Rauch:** brennende Gebäude (statt Quader), ausgebrannte Fahrzeuge (Feuer, dann Rauch), Nebelwolken als Rauch (statt Kugeln) | ebenda, Bilder |
| FX-M6 | **Licht, Budget, Grafikstufen, Lastfall:** gepoolte Lichter für Blitz, Explosion und Feuer; `EffectsQuality` Niedrig/Mittel/Hoch; Lastfall `MilSimPerf.Fx` (Gefecht mit Bild) | Lastfall, Messwerte in `PERFORMANCE.md` |

## 4 Ereignisse

- `UMilCombatSubsystem::OnFxEvents` (je Simulationsschritt einmal, nur wenn jemand zuhört): Liste von
  `FMilFxEvent` mit Art (Mündung, Leuchtspur, Einschlag), Ort, Richtung, Waffenklasse, Treffer (Welt, Soldat,
  Fahrzeug) und Geschwindigkeit des Geschosses.
- `OnExplosion`, `OnShellLaunched`: wie bisher.
- Brand, Nebel, zerstörte Fahrzeuge: Das Effektsystem fragt den Zustand der Simulation ab (Brandliste,
  Nebelwolken, Fahrzeugzustand), ohne neue Ereignisse.

## 5 Grenzen

- Flächen statt Volumen: Rauch und Feuer sind gedrehte, weiche Flächen mit Rauschtextur. Kein volumetrischer Rauch.
- Keine Kollision der Teilchen (Trümmer fallen bis zur Abwurfhöhe minus Lebensdauer; Funken springen nicht ab).
- Licht nur für die stärksten Quellen (Budget), sonst wirkt der Blitz nur über sein Leuchten.
- Klang ist Kapitel TO (`docs/CONCEPT_CONTENT.md`), nicht Teil dieses Kapitels.

## 6 Stand (2026-11-13)

**FX-M1 bis FX-M5 umgesetzt; FX-M6 teilweise** (Lichter und Budget nach Grafikstufe vorhanden, Lastfall und Messung
offen).

- **Kern** `MilFx.h/.cpp` (`MilSimCore`): `FMilFxEmitter`, `FMilFxEffect`, `FMilFxWeapon`, `FMilFxSurface`,
  `UMilFxCatalog`; `MilSim::Fx::FPool` (Budget je Satz, Verzögerung, Einblenden, Schwerkraft, Widerstand, Wind,
  Streifen) und `Evaluate`. Ist ein Satz voll, entstehen die Teilchen der anderen Sätze trotzdem.
- **Darstellung** `UMilFxSubsystem` (Bildtakt, `UTickableWorldSubsystem`) und `AMilFxActor` (drei Instanzensätze, je
  Instanz R, G, B, A, Seed, Form; acht gepoolte Punktlichter für die stärksten Blitze). Konsole
  `MilSim.Fx.Play <Schlüssel> [Größe]`, `MilSim.Fx.Enabled 0/1`.
- **Inhalte** `Scripts/Blender/build_fx.py` (Fläche, Trümmerstück) und `Scripts/Python/create_fx_content.py`
  (`M_MilFxAdditive`, `M_MilFxSmoke`, `M_MilFxDebris`, `DA_FxCatalog` mit 25 Effekten, 21 Waffenklassen, 8 Untergründen).
  - **Befund:** Die feste Belichtung liegt bei Tag um EV 14. Ein Leuchtwert von 20 war darin unsichtbar.
    `M_MilFxAdditive` teilt darum durch die Belichtung (Knoten EyeAdaptation): Ein Blitz ist bei Tag und Nacht gleich
    hell auf dem Bildschirm.
- **Ereignisse:** `UMilCombatSubsystem::OnFxShots` (je Schritt, nur mit Zuhörer): Mündung, Leuchtspur, Einschlag mit
  Treffer Welt/Soldat/Fahrzeug. Einschlag nach Untergrund, über 80 cm über Grund = Wand. Explosionen: Boden, Wasser,
  Luft (über 5 m), Größe = Wirkungsradius / 10 m; der Ring ist nur noch Rückfall ohne Katalog.
- **Laufende Quellen** (alle 0,2 s): Gebäudebrand (statt des Quaders), Fahrzeugwracks (Verpuffung, 150 s Brand, bis
  600 s Rauch; Wracks vom Spielbeginn brennen nicht), Nebelwolken als Rauchballen nach Dichte (statt der Kugeln).
- **Tests:** `MilSim.Core.Fx`, `MilSim.Game.Integration.FxEvents` (Gefecht 143 Effekte; Explosion ohne Ring; Wrack,
  Nebel, Brand; Budget). Bilder: `MilSimPerf.Fx.Shots` über `Scripts/run_gfx.sh` → `Saved/Studio/Fx_*.png`.

**Messung** (`docs/PERFORMANCE.md`): Gefecht 5000, nah: 14,37 ms ohne, 14,81 ms mit Effekten (zuerst 17,73 ms,
bis der volle Neuaufbau der Instanzensätze je Bild entfiel).

**Offen:** FX-M6 Messreihe (statt Einzellauf) und eigener Lastfall, Sichttest des Benutzers, Feinabstimmung der
Werte (Größen, Farben), Staub hinter fahrenden Fahrzeugen, Brandflecken am Boden.
