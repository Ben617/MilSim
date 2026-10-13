# CONCEPT_PERFORMANCE_CHAPTER.md – Kapitel Leistung (klein)

Stand: 2026-10-13. **Konzept, Entscheidungen §6 offen.** Reihenfolge (Benutzer 2026-10-13): **erst dieses kleine Leistungskapitel**, danach das Kapitel „Zurückgestellte Punkte“, danach Phase 7 (große Karte).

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
