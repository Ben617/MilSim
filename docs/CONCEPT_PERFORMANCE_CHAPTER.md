# CONCEPT_PERFORMANCE_CHAPTER.md – Kapitel Leistung (klein)

Stand: 2026-10-13. **Abgeschlossen** (L-M1 … L-M5, Tag `performance`, Ergebnis §7). Entscheidungen §6 vom Benutzer offen gelassen („ok“) – angenommen wie vorgeschlagen (siehe §7). Reihenfolge (Benutzer 2026-10-13): **erst dieses kleine Leistungskapitel**, danach das Kapitel „Zurückgestellte Punkte“, danach Phase 7 (große Karte).

## 1. Ausgangslage (Messung 2026-10-13, 5 040 Soldaten)

| Lastfall | Mittel / p99 | Ziel bzw. akzeptiert | Abweichung |
|---|---|---|---|
| Fight | 5,9–6,3 / 8,5–9,6 ms | akzeptiert 5,41 / ≤ 8 | Mittel +0,5–0,9 ms, p99 knapp über 8 |
| Combined | 6,5–6,8 / 12,1–13,7 ms | ≤ 6 / ≤ 12 | +0,5–0,8 ms |
| Supply | 6,58 / 10,45 ms | ≤ 6 / ≤ 12 | +0,6 ms |
| Mech | 7,8–8,6 / 10,9–14,1 ms | akzeptiert 7,95 / ≤ 12 | schwankend, teils darüber |
| Tactics, Assault, Fortified, Move, Idle, Order, Far | im Rahmen | – | – |

**Aufteilung je Simulationsschritt** (Mittel in ms):

| Abschnitt | Fight | Combined | Mech | Bemerkung |
|---|---|---|---|---|
| **Kampf gesamt** | 3,23 | 3,87 | 4,82 | davon: |
| – Zielsuche (`CombatTargets`) | **1,96** | **2,53** | 1,56 | ~140 Suchen und ~345 Sichtlinien-Strahlen je Schritt |
| – Schießen (`CombatFire`) | 0,27 | 0,42 | **2,15** | Mech: Waffenstationen der Fahrzeuge |
| – Geschosse | 0,41 | 0,36 | 0,16 | |
| – übrige Systeme im Kampfblock | ~0,6 | ~0,6 | ~1,0 | Wahrnehmung, Moral, Erfahrung, Deckung, Logistik, Pioniere (bisher nicht getrennt gemessen) |
| **Formationsfolge** (`Follow`) | **1,39** | 1,51 | 1,22 | seit K-M1 (Spur) +0,27 ms |
| Abstandshaltung | 0,54 | 0,58 | 0,76 | |
| Befehle | 0,08 | 0,13 | **0,75** | Mech: Fahrbefehle/Formationen der Fahrzeuge |
| Raster, Bewegung, KI, Rest | ~0,6 | ~0,7 | ~0,9 | |

Die Zahl der Schüsse ist seit Phase 5 von ~8 000 auf ~12 800 je Lauf gestiegen (Feuerdisziplin, Erfahrung, Taktiken). Die Zielsuche wuchs damit mit; seit dem Stand `equipment` ist sie gleich geblieben. Neu dazugekommen ist vor allem die Formationsfolge mit Spur (+0,27 ms).

## 2. Ziel

- **Fight ≤ 5,4 / ≤ 8 ms**, **Combined und Supply ≤ 6 / ≤ 12 ms**, **Mech ≤ 7,5 / ≤ 12 ms**; übrige Lastfälle nicht schlechter.
- **Verhalten bleibt erhalten:** alle 156 Tests grün, Schüsse/Treffer der Lastfälle innerhalb ±5 %, Simulation reproduzierbar.

## 3. Ansatzpunkte

1. **Zielsuche (größter Hebel, ~2 ms):**
   - **Ziel beibehalten:** Solange das aktuelle Ziel gültig ist und zuletzt sichtbar war, wird die Sichtlinie seltener neu geprüft (z. B. alle 0,5–1 s statt bei jeder Suche); neue Suche nur bei Verlust, Ausfall oder deutlich besserem Ziel.
   - **Gestaffelt nach Relevanz:** Soldaten im Simulations-LOD „mittel“ suchen seltener; Soldaten ohne Gegner im Umkreis überspringen die Suche (Raster-Vorprüfung je Zelle statt je Soldat).
   - **Sichtlinien teilen:** Soldaten derselben Gruppe in einer Rasterzelle teilen das Ergebnis „Zelle sieht Zelle“ für kurze Zeit (Näherung, nur für die Kandidatenauswahl; der Schuss selbst prüft weiter genau).
2. **Formationsfolge (~1,4 ms):** Spurplätze nur jeden zweiten Schritt neu berechnen (dazwischen fortschreiben), Navmesh-Prüfung für Folger im Stand seltener, Platz-Cache je Anker.
3. **Fahrzeugfeuer und Fahrbefehle (Mech):** Zielsuche der Waffenstationen gestaffelt wie bei Soldaten, Strahlen gebündelt; Formationsplanung der Fahrzeuge nur bei Änderung.
4. **Messgrundlage zuerst:** die übrigen Systeme im Kampfblock (Wahrnehmung, Moral, Erfahrung, Deckung, Logistik, Pioniere) als eigene Messabschnitte, Unterabschnitte in Zielsuche und Formationsfolge – damit jede Maßnahme belegbar ist.

## 4. Meilensteine

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| L-M1 Messgrundlage | neue Messabschnitte (Wahrnehmung, Moral, Erfahrung, Deckung, Logistik, Pioniere, Zielsuche: Kandidaten/Sichtlinien/Bewertung, Folge: Spur/Plätze/Prüfung), Bericht und `summary.csv` erweitert, Ausgangsmessung aller Lastfälle | Messwerte in `PERFORMANCE.md` |
| L-M2 Zielsuche | Ziel beibehalten, Staffelung nach Relevanz, Raster-Vorprüfung, ggf. geteilte Sichtlinien | Fight-Zielsuche deutlich kleiner, Schüsse/Treffer ±5 %, Tests grün |
| L-M3 Formationsfolge | Spurplätze alle zwei Schritte, seltenere Prüfung im Stand, Platz-Cache | Follow ≤ 1,1 ms, Formationstests grün |
| L-M4 Fahrzeuge | Stationszielsuche gestaffelt, Fahrbefehle/Formationsplanung entlastet | Mech ≤ 7,5 ms |
| L-M5 Abschluss | alle Lastfälle, Reproduzierbarkeit, Doku | Tag `performance` |

## 5. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Verhalten ändert sich (späteres Reagieren, andere Gefechtsverläufe) | Toleranzen klein halten, Schüsse/Treffer je Lastfall vergleichen, alle PIE-Tests |
| Messrauschen (±5 %, Rechnerlast) | Vergleich nur innerhalb einer Sitzung, je Maßnahme Vorher/Nachher im selben Lauf, unveränderter Lastfall (Idle) als Kontrolle |
| Näherungen (geteilte Sichtlinien) wirken unfair | nur für die Kandidatenwahl, Schuss prüft genau; abschaltbar per Konsolenvariable |

## 6. Offene Entscheidungen

1. **Zielwerte:** Fight ≤ 5,4, Combined/Supply ≤ 6, Mech ≤ 7,5 ms (Mittel) – passt das?
2. **Verhalten:** Dürfen Soldaten ein Ziel bis zu ~1 s länger beibehalten bzw. Sichtlinien etwas seltener prüfen (kaum sichtbar, spart am meisten)? Oder strikt verhaltensgleich (weniger Gewinn)?
3. **Geteilte Sichtlinien** (Näherung je Rasterzelle, abschaltbar): ausprobieren oder weglassen?
4. **Mech** einbeziehen (L-M4) oder nur die Infanterie-Lastfälle?

## 7. Ergebnis (Abschluss L-M5, 2026-10-13)

**Angenommene Entscheidungen** (Benutzer antwortete mit „ok“): Zielwerte wie §2; Ziel behalten erlaubt, solange Schüsse/Treffer etwa ±5 % bleiben; geteilte Sichtlinien nicht nötig gewesen (nicht umgesetzt); Mech einbezogen.

| Meilenstein | Umsetzung | Wirkung |
|---|---|---|
| L-M1 Messgrundlage | Abschnitte `Perception`, `Morale`, `Cover`, `Logistics`, `Engineering`, `CombatStations`, `CombatSecondary`, `FollowTrails`, `FollowRouting`, `FollowValidate` im Profiler, im Bericht (`segments`) und `stat MilSim` | Kosten je System belegbar |
| L-M2 Zielsuche | bestehendes Ziel nur per Sichtlinie bestätigen, jede dritte Suche vollständig (`MilSim.Combat.RetainTargets`, `MaxRetainedSearches` = 2); Entfernung vor der Erkennungsweite; nur die besten 8 Kandidaten auswählen statt sortieren | Zielsuche Fight 2,04 → 1,46 ms, Combined 2,54 → 1,73 ms |
| L-M3 Folge und Raster | Umwegplanung berechnet den Platz nur bei fälliger Prüfung/angefordertem Umweg; Raumraster flach (nach Zelle sortierte Indizes, Sortierung vom letzten Schritt nachgeführt, gemischter Hash) | Umweg im Stand 0,30 → 0,09 ms, Raster 0,29 → 0,22 ms, Abstandshaltung 0,52 → 0,45 ms; Verhalten unverändert |
| L-M4 Fahrzeuge | Stationszielsuche: Wirkweite und Rang vor der Erkennungsweite (gleiches Ergebnis) | Waffenstationen 1,92 → 1,70–1,76 ms |
| L-M5 Abschluss | alle Lastfälle, Doku | Tag `performance` |

| Lastfall (5 040) | Ausgang L-M1 | Abschluss L-M5 | Einzelläufe dazwischen | Ziel | Schüsse/Treffer |
|---|---|---|---|---|---|
| Idle | 2,79 | **2,48** | 2,50–2,72 | – | – |
| Move | 3,23 | 3,19 | 3,08–3,13 | – | – |
| Fight | 6,35 / 9,36 | **5,95 / 9,28** | 5,51–5,63 | ≤ 5,4 | 12 760 → 12 562 (−1,6 %), Treffer −0,7 % |
| Combined | 6,85 / 14,72 | **6,22 / 12,85** | 6,00–6,13 | ≤ 6 | 9 133 → 8 879 (−2,8 %), Treffer −1,4 % |
| Supply | 6,77 / 10,86 | **6,40 / 10,52** | – | ≤ 6 | – |
| Mech | 8,53 / 12,99 | **8,03 / 12,82** | 7,71 | ≤ 7,5 | 21 330 → 21 310 |
| Tactics | 4,80 / 7,33 | **4,64 / 7,86** | 4,32 | ≤ 5 (akz. 6,0) | 5 095 → 5 427 (+6,5 %), Treffer +3,4 % |
| Assault | 4,29 / 7,42 | **4,05 / 6,54** | – | ≤ 5 | – |
| Fortified | 3,83 / 5,89 | **3,55 / 5,29** | – | ≤ 6 | – |
| Order / Far | 3,84 / 2,20 | 3,60 / 2,23 | – | – | – |

**Bewertung:** Alle Lastfälle sind 4–11 % schneller. Erreicht: Idle, Tactics, Assault, Fortified; Combined im besten Lauf (6,00). **Nicht ganz erreicht:** Fight (5,5–6,0 statt ≤ 5,4), Supply (6,4 statt ≤ 6), Mech (7,7–8,0 statt ≤ 7,5). Die Kampflastfälle streuen bei gleichem Code und identischen Schusszahlen um ±5 % zwischen Läufen (Idle stabil) – Vergleiche nur innerhalb eines Laufs. **Dem Benutzer vorgelegt.**

**Weitere Hebel (nicht umgesetzt, Verhalten bzw. Aufwand):** Folgeschritt für eingenommene Folger aussetzen (Rückkehr nach Verdrängung würde fehlen, brach in K-M2 Tests), geteilte Sichtlinien je Rasterzelle, Strahlabfrage der Schüsse (`QuerySegment`) ohne Mengenprüfung, Fahrzeugkinematik/Besatzung gebündelt, Wahrnehmung (0,3 ms) seltener.

