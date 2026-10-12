# CONCEPT_CLOSECOMBAT.md – Kapitel Nahkampf und Erfahrung

Stand: 2026-10-12. **Abgeschlossen** (N-M1 … N-M8, Tag `closecombat`; Entscheidungen §8 wie vorgeschlagen freigegeben, Aufgeben jetzt umgesetzt). Abweichungen: Befehl „Nahkampf“ mit Ansturm bis 30 m (automatisch ≤ 5 m); Einbruch beginnt bei Gegner näher als 25 m (vorher am Ziel – dort waren keine Würfe mehr möglich); kein HUD-Symbol für die Stufe (Anzeige im Panel); Lastfall Tactics nutzt seit N-M8 die Taktik Angriff mit gemischter Erfahrung. Grundlage: Vormerkung des Benutzers (2026-10-12): „Die Soldaten brauchen einen Nahkampfangriff usw. und Erfahrungsstufen.“ Aufbauend auf dem Taktikkapitel (`docs/CONCEPT_TACTICS.md`), dem Kampfsystem (Phase 2/3) und Moral/Unterdrückung (P4-M6).

## 1. Ziel

**Soldaten unterscheiden sich durch ihre Erfahrung.** Sie können auf kurze Entfernung **in den Nahkampf** gehen. Das „usw.“ verstehe ich als die Mittel des Einbruchs auf kurze Distanz:
- **Handgranaten** gegen Gegner in Deckung;
- der eigentliche **Nahkampfangriff**;
- vorgeschlagen: **Aufgeben bzw. Gefangennahme** gebrochener Soldaten (§8 Nr. 6).

| Baustein | Kurzbeschreibung (Vorschlag) |
|---|---|
| **Erfahrungsstufen** | Fünf Stufen: Rekrut, Regulär, Erfahren, Veteran, Elite. Die Stufe wirkt über Faktoren auf: <br>• Treffsicherheit (Streuung); <br>• Reaktion (Zielsuche, Haltungswechsel, Nachladen); <br>• Standfestigkeit (Unterdrückung, Moral); <br>• Wahrnehmung (Erkennungsweite); <br>• Nahkampf. |
| **Erfahrungsgewinn** | Erfahrungspunkte für überstandene Gefechte, Zeit unter Beschuss und Wirkung (Treffer). Ab Schwellen steigt die Stufe. Startstufe je Einheitendefinition bzw. Organisations-Template. |
| **Handgranate** | Wurf auf bis zu ~30 m, Flugzeit, Wirkung im Umkreis (tödlich bzw. Splitter). Deckung schützt nur aus der richtigen Richtung. Bestand je Soldat. Eingesetzt beim Einbruch gegen Gegner in Deckung bzw. auf Befehl. |
| **Nahkampfangriff** | Auf kurze Distanz (≤ 5 m) stürmen Soldaten auf einen Gegner ein. Die Auflösung ist abstrakt, ohne Physik. Es entscheiden Erfahrung, Moral, Unterdrückung, Überraschung (Flanke bzw. Rücken) und Haltung. Ergebnis: Gegner ausgeschaltet bzw. verwundet, eigener Ausfall, oder beide verwundet. |
| **Aufgeben** (Vorschlag) | Gebrochene Soldaten (Moral), die im Nahkampf gestellt oder umzingelt werden, geben auf. Sie gelten als außer Gefecht (gefangen) und werden nicht mehr beschossen. |

## 2. Ausgangslage

- **Kampf:**
  - Treffer analytisch;
  - Streuung nach Waffe × Haltung × Bewegung × Verwundung × Unterdrückung;
  - Zielsuche gestaffelt;
  - Feuerarten (Niederhalten, Unterdrücken).
- **Moral und Unterdrückung (P4-M6):** Beinahetreffer, Hinwerfen, Brechen (bricht ab, weicht aus).
- **Taktiken:** Der Angriff hat eine Phase **Einbruch** (schnell auf das Ziel). Dort setzen Handgranate und Nahkampf an. Die KI nutzt Taktiken.
- **Daten:** Einheitendefinitionen (`UMilUnitDefinition`, Werte je Typ), Waffen als Data Assets, Gameplay Tags.
- **Erfahrung, Handgranaten und Nahkampf** gibt es noch nicht.

## 3. Architektur (Vorschlag)

### 3.1 Erfahrung

- **Fragment `FMilUnitExperience`:**
  - Punkte und Stufe (Tag `MilSim.Experience.*`);
  - Stufen und Schwellen als Data Asset (`UMilExperienceDefinition`), je Stufe die Faktoren.
- **Wirkung als reine Funktionen im Core:**

| Faktor | Wirkt auf |
|---|---|
| `DispersionFactor` | Streuung (Treffsicherheit) |
| `ReactionFactor` | Zielsuch-Intervall, Haltungswechsel- und Nachladezeit |
| `SuppressionResistance` | Zuwachs der Unterdrückung durch Beinahetreffer |
| `MoraleResistance` | Moralverlust |
| `DetectionFactor` | eigene Erkennungsweite |
| `CloseCombatSkill` | Nahkampf |

- Die Faktoren wirken an den vorhandenen Stellen (Kampf, Moral, Haltung, Wahrnehmung). Es gibt keine neue Schleife je Einheit.
- **Gewinn:** Ereignisse verteilen Punkte:
  - Schuss mit Wirkung;
  - Sekunden unter Beschuss;
  - überstandenes Gefecht: der Verband war im Kontakt und hat es überlebt.
- **Aufstieg** bei Schwellenwerten. Aggregierte Verbände sammeln nur verbandsweise.
- **Anzeige:**
  - Panel und Details: Stufe je Soldat bzw. Mittel je Verband.
  - HUD: kleines Stufensymbol, Platzhalter-Winkel.

### 3.2 Handgranaten

- **Waffe als Data Asset** (`UMilWeaponDefinition` erweitert bzw. eigene Definition):
  - Wurfweite, Flugzeit;
  - Radius tödlich bzw. Splitter, Schaden;
  - Bestand je Soldat.
- **Wurf** als Projektil-Datensatz im Kampfsystem. Die Flugbahn ist vereinfacht, mit Wurfstreuung nach Erfahrung.
- **Explosion nach der Flugzeit:**
  - Schaden mit Abstand abnehmend.
  - Deckung: Ein Hindernis zwischen Explosion und Soldat (Strahl) halbiert den Schaden. Ein liegender Soldat erhält weniger Splitter.
  - Starke Unterdrückung im Umkreis.
- **Einsatz:**
  - automatisch in der Taktikphase Einbruch, wenn ein Gegner in Deckung innerhalb der Wurfweite ist;
  - auf Befehl über den Panel-Abschnitt „Taktik“ (Handgranate, Zielklick);
  - nie, wenn Eigene im Wirkradius stehen (Feuerdisziplin).

### 3.3 Nahkampf

- **Auslöser:**
  - im Einbruch bzw. auf Befehl;
  - Gegner ≤ 5 m;
  - eigener Soldat nicht niedergehalten.
- Der Angreifer stürmt auf den Gegner zu. Ab ≤ 1,5 m wird **aufgelöst**. Das ist eine reine Funktion mit reproduzierbarem Zufall je Einheit:
  - **Stärke** = Erfahrung (`CloseCombatSkill`) × Moral × (1 − Unterdrückung) × Haltungsfaktor (stehend > kniend > liegend);
  - **Überraschung:** Angriff in Flanke oder Rücken des Blickfelds (Blickrichtung aus dem Formationskapitel) gibt einen Bonus;
  - mehrere Angreifer auf einen Gegner addieren sich (mit abnehmendem Gewinn).
- **Ergebnis:** Gegner ausgeschaltet / verwundet / eigener Ausfall / beide verwundet. Gebrochene Gegner geben auf (§8 Nr. 6).
- **Darstellung:** Platzhalter, also eine kurze Ansturm-Bewegung und eine Markierung. Animationen gibt es nicht.

### 3.4 Aufgeben (Vorschlag)

- **Auslöser:** Ein gebrochener Soldat (Moral) wird im Nahkampf gestellt, oder er ist ohne Ausweg (Gegner näher als 15 m, mehrere, keine Eigenen in der Nähe).
- **Wirkung:**
  - neuer Zustand `MilSim.Condition.Captured`, nicht mehr handlungsfähig;
  - wird nicht beschossen und nicht als Ziel gewählt;
  - zählt für Verluste und Abbruchbedingungen wie ein Ausfall.
- **Später:** Abtransport bzw. Bewachung kommt mit der Logistik (Phase 6).

### 3.5 Taktik und KI

- **Taktik Angriff, Phase Einbruch:**
  1. zuerst Handgranaten auf Gegner in Deckung;
  2. dann Nahkampf gegen Gegner ≤ 5 m;
  3. sonst wie bisher Feuer.
- **Neue Befehle** (Panel/Kontext): „Handgranate“ (Zielklick) und „Nahkampf“ (Gegner anklicken).
- **KI:** Sie nutzt den Einbruch über die vorhandene Taktik. Erfahrene Verbände greifen eher an (Stärkevergleich gewichtet mit der mittleren Erfahrung).

## 4. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| N-M1 Erfahrung: Daten | Fragment, Stufen-Definition (5 Stufen, Faktoren), Startstufe je Einheit bzw. Template, Anzeige im Panel | Core-Tests (Stufe aus Punkten, Faktoren); PIE: Startstufen sichtbar |
| N-M2 Erfahrung: Wirkung | Streuung, Reaktion (Zielsuche, Haltung, Nachladen), Unterdrückungs- und Moralresistenz, Erkennung | Core-Tests je Faktor; PIE: Elite trifft unter gleichen Bedingungen deutlich besser als Rekruten und bleibt länger handlungsfähig |
| N-M3 Erfahrung: Gewinn | Punkte für Wirkung, Zeit unter Beschuss, überstandene Gefechte; Aufstieg; Ereignis/Log | Core-Tests (Punkte, Aufstieg); PIE: Gruppe steigt nach einem Gefecht auf |
| N-M4 Handgranaten | Definition, Bestand, Wurf (Flugzeit, Streuung), Explosion (Abnahme, Deckung, Haltung, Unterdrückung), Befehl „Handgranate“, Feuerdisziplin | Core-Tests (Schaden über Abstand, Deckung); PIE: Wurf auf eine Gruppe hinter Deckung wirkt, keine Würfe bei Eigenen im Radius |
| N-M5 Nahkampf | Auslöser, Ansturm, Auflösung (Erfahrung, Moral, Unterdrückung, Haltung, Flanke), Ergebnis, Befehl „Nahkampf“ | Core-Tests (Auflösung, Reproduzierbarkeit, Flankenbonus); PIE: Veteranen gewinnen den Nahkampf gegen unterdrückte Rekruten überwiegend |
| N-M6 Aufgeben | Zustand gefangen, Auslöser, Ausschluss aus Zielwahl, Verluste | PIE: gebrochener Soldat ergibt sich im Nahkampf |
| N-M7 Einbruch | Taktik Angriff: Handgranaten, dann Nahkampf; KI-Gewichtung nach Erfahrung | PIE: Zug nimmt eine Stellung mit Handgranaten und Nahkampf |
| N-M8 Abschluss | Lastfall Assault/Tactics mit Erfahrung und Einbruch, Budgets, Doku, Sichttest | Tag `closecombat` |

## 5. Teststrategie

- Je Baustein Core-Tests: Faktoren, Punkte, Explosion, Nahkampfauflösung mit festem Zufallsstartwert.
- Je Meilenstein ein PIE-Test.
- Reproduzierbarkeitstest um Erfahrung, Handgranaten und Nahkampf erweitern (bitgleich).
- Bestehende Tests bleiben grün. Standardstufe „Regulär“ mit Faktoren 1,0, damit sich das bisherige Verhalten nicht ändert.

## 6. Performance

- **Erfahrung:** Faktoren werden an vorhandenen Stellen mitgelesen; Punkte gibt es nur bei Ereignissen. Fast keine Kosten.
- **Handgranaten:** wenige Würfe; Explosion über die Rasterabfrage im Radius plus je betroffenem Soldat ein Deckungsstrahl.
- **Nahkampf:** nur zwischen Soldaten ≤ 5 m im Einbruch, also wenige.
- **Budget-Vorschlag (§8 Nr. 7):** keine Verschlechterung der akzeptierten Werte:
  - Fight 5,41 / ≤ 8 ms;
  - Tactics 6,00 / ≤ 10 ms;
  - Assault ≤ 5 / ≤ 10 ms;
  - Mech 7,95 / ≤ 12 ms.

## 7. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Erfahrung verschiebt das Gleichgewicht stark | Faktoren als Daten, „Regulär“ = 1,0, moderate Spreizung (§8 Nr. 2) |
| Nahkampf wirkt unglaubwürdig ohne Animation | klare Platzhalter-Rückmeldung (Ansturm, Markierung, Log), Auflösung nachvollziehbar (Panel-Info) |
| Handgranaten treffen Eigene | Feuerdisziplin: kein Wurf mit Eigenen im Radius, Wurfstreuung begrenzt |
| Mehr Ereignisse kosten Leistung | Ereignisse gebündelt, Explosionen selten, Nahkampf nur im Einbruch |

## 8. Offene Entscheidungen (vor Freigabe)

1. **Stufen:** fünf Stufen (Rekrut, Regulär, Erfahren, Veteran, Elite)? Startstufe Regulär, je Einheitentyp bzw. Template anpassbar.
2. **Spreizung** von Rekrut bis Elite (Vorschlag):
   - Streuung ×1,4 … ×0,6;
   - Reaktionszeiten ×1,5 … ×0,7;
   - Unterdrückungszuwachs ×1,3 … ×0,6;
   - Moralverlust ×1,3 … ×0,6;
   - Erkennungsweite ×0,9 … ×1,1;
   - Nahkampf ×0,7 … ×1,5.
3. **Erfahrungsgewinn im Spiel:** ja, langsam; etwa ein Aufstieg nach 2–3 überstandenen Gefechten von Regulär auf Erfahren. Oder sollen die Stufen nur fest in den Daten stehen?
4. **Nahkampf:** abstrakte Auflösung ohne Animation; Auslösung ≤ 5 m im Einbruch bzw. auf Befehl. Einverstanden?
5. **Handgranaten:**
   - 2 je Schütze, Wurfweite 30 m;
   - tödlich 3 m, Splitter bis 10 m.
   - Automatisch im Einbruch, sonst auf Befehl.
6. **Aufgeben/Gefangene:** jetzt (N-M6) oder später mit der Logistik?
7. **Budget:** keine Verschlechterung der akzeptierten Werte (§6)?
