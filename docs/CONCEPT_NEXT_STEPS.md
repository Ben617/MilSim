# Weiteres Vorgehen ab Dezember 2026 (Konzept, Entwurf 2026-12-01)

Auftrag des Benutzers (2026-12-01): Konflikte prüfen, den neuen Stand ansehen und ein Konzept erstellen, wie es
weitergeht. **Freigegeben 2026-12-01** („ok“): alle Vorschläge übernommen.
- Reihenfolge N-1 → N-6.
- Traglast: meiden, sonst Halt mit Meldung.
- Arbeitsweise §5 in `CLAUDE.md` und im Gedächtnis.
- Budgets und Zusammenführung bleiben vorerst, wie sie sind; N-6 nur bei Bedarf, `weltkarte` bleibt getrennt.

## 1. Prüfung am 2026-12-01

- **Keine Konflikte:**
  - Der Arbeitsstand auf `korrekturen-ortschaft-wasser` ist sauber (bis auf die nicht eingecheckten
    Ton-Platzhalter); es gibt keine Konfliktmarken und keinen Stash.
  - ZG-M9 ist vollständig erhalten.
  - Die Binärdateien vom 2026-11-30 enthalten den Stand bis FK-4.
- **Zwei Instanzen auf demselben Branch:** Nach ZG-M9 (`10b16c7f`, 2026-11-27) hat eine zweite Claude-Instanz
  fünf Commits gemacht:
  - Grundlast Teil 4,
  - Kapitel KG (KG-M1, Abschluss, Nachtrag),
  - FK-1 bis FK-4.

  Sie hat nacheinander gearbeitet, nicht gleichzeitig. Das Konzept `CONCEPT_MAPSIZE.md` aus dieser Instanz hat sie
  übernommen und ausgeführt.
- **`weltkarte`** (Arbeitsordner `D:\MilSimClaude-Weltkarte`):
  - Er ist bei WK9-M2 (Kampagne, 2026-11-29).
  - Gegenüber diesem Branch hat er 15 eigene Commits, dieser Branch hat 52 eigene.
  - Das Vertragsmodul `MilSimContract` ist auf beiden gleich.
  - GS-M3 bis GS-M6 sind auf beiden Branches getrennt gebaut.

## 2. Stand in Kürze

| Bereich | Stand |
|---|---|
| Kapitel ZG Zerstörung und Gelände | abgeschlossen inkl. ZG-M9; Sichttest offen |
| Kapitel KG Kartengröße | abgeschlossen: erzeugte Karten bis 20 × 40 km, Aufbau 26–82 s mit Fortschritt, Spielstand 11–21 MB; KG-M4 (Straßen streamen) zurückgestellt; Sichttests offen |
| Kapitel FK Brücken und Straßen | FK-1 bis FK-4 (Engstellen in Reihe, Traglast „eins nach dem anderen“); **FK-5 Straßen und FK-6 offen** |
| Grundlast | Teil 4 abgeschlossen; über dem Budget weiter Combined, Armor, Supply, Recon (Mittel) |
| Gefechtsschnittstelle | GS-M3 bis GS-M6 hier umgesetzt; `weltkarte` hat eine eigene Fassung |
| Tests | 553 grün (Stand FK-4) |

## 3. Offene Punkte, geordnet

**A. Fehler (Vorrang)**
1. **Traglast wird nicht beachtet:** Die Leopard (63,9 t) fahren über die 30-t-Brücke der Talkarte, vor und nach
   FK-4 (`docs/CONCEPT_FIX_CROSSINGS.md` §5a). Das ist ein Simulationsfehler, kein Bildfehler.
2. **Rückmeldung „quert Brücke“** im Panel fehlt; die Abfrage `IsUnitInDefile` steht bereit.
3. **Rätsel `VehicleCrossing`:**
   - Ohne die unsichtbaren Straßenplatten scheitert der Test.
   - Entscheidend ist die Ausdehnung der Platten (ZG-M9-Untersuchung).
   - Das Gefecht hängt also an etwas, das es nicht sehen dürfte.
   - Der Test ist inzwischen mit FK-4 umgebaut und muss neu nachgemessen werden.

**B. Begonnene Kapitel**
4. **FK-5 Straßen:**
   - Netzprüfung als Test mit Kennzahlen: Sackgassen, Umwegfaktor, parallele Straßen, Querungen ohne Brücke,
     Straßen durch Gebäude.
   - Korrekturen am Generator.
   - S1 bis S4 nach Bildern.
   - **FK-6**: Messung und Abschluss.

**C. Rückstau Sichttests** (seit 2026-11-14 aufgelaufen):
- ZG: Einsturz, Krater, Spuren, Wiese und Felder, Straßen und Kreuzungen, Leitpfosten und Schilder, Trümmer nach
  dem Laden.
- KG: Ladebildschirm, Menü bei großen Karten, Baumhöhen, Maßstab.
- FK: Brücke in Reihe.
- Dazu Panel J, Brücken BR, Animation AN, Hörtest TO, Kräfteauswahl EA, Karteneditor KE.

Ohne diese Rückmeldung bauen die nächsten Kapitel auf ungeprüftem Bild auf.

**D. Leistung**
5. Grundlast in Combined, Armor, Supply und Recon über dem Budget. Seit Teil 2 kein einzelner Schuldiger mehr,
   die Gewinne liegen in der Streuung.

**E. Vorgemerkt, nicht begonnen**
6. **Oberfläche (Block D)**: Menüs und Gefechtsoberfläche. Steht seit 2026-11-14 als „als Nächstes“ in der
   Roadmap und wurde mehrfach vorgezogen überholt.
7. Veteranen auf der Weltkarten-Seite. Das gehört zu `weltkarte`, dort wird nur gelesen.
8. Entscheidung über die rund 300 Ton-Platzhalter, die nicht eingecheckt sind.
9. KG-M4 Straßen streamen – **umgesetzt 2026-12-06** (`docs/PERFORMANCE.md`, „KG-M4 Straßen streamen“).

**F. Zusammenführung mit `weltkarte`**
10. Laut Vorgabe keine Zusammenführung. Der Abstand wächst aber, und GS-M3 bis GS-M6 gibt es doppelt. Je später
    zusammengeführt wird, desto teurer wird es. Das ist nur eine Frage an den Benutzer, keine Arbeit.

## 4. Vorschlag: Reihenfolge

| Schritt | Inhalt | Umfang | Prüfung |
|---|---|---|---|
| **N-1 Brücken richtig** – umgesetzt 2026-12-01 (`docs/CONCEPT_FIX_CROSSINGS.md` §5b) | Traglast sperrt zu schwere Fahrzeuge (Weg um die Brücke herum oder Halt mit Meldung „Brücke trägt nicht“); Panel-Rückmeldung „quert Brücke“; `VehicleCrossing` mit leichten Fahrzeugen bzw. passender Brücke neu fassen; Platten-Rätsel mit dem neuen Test erneut prüfen (Zeitgrenze) | 1 Meilenstein | Test Traglast; Fight/Mech bitgleich |
| **N-2 Sichttest-Leitfaden** – umgesetzt 2026-12-01 (`docs/SIGHT_TEST_2026-12.md`) | Eine Datei `docs/SIGHT_TEST_2026-12.md`: für jeden offenen Sichttest die Karte bzw. Konsole, wie man hinkommt, worauf man achtet, und Platz für Befunde. Dazu, wo nötig, Konsolenbefehle zum direkten Hinspringen | klein | Benutzer testet in einer Sitzung |
| **N-3 Korrekturen aus dem Sichttest** | Befunde als Liste K8-1 … abarbeiten (wie Spieltest K6/K7) | nach Befund | je Befund Test bzw. Bild |
| **N-4 FK-5 Straßen** – Netzprüfung und Generator-Korrekturen umgesetzt 2026-12-01 (`docs/CONCEPT_FIX_CROSSINGS.md` §5c), Straßenband auf dem Gelände (S4) und FK-6-Messung 2026-12-03 (§5d); offen S1 (Entscheidung), S2/S3 (Sichttest) | Netzprüfung als Test, Generator-Korrekturen, S1–S4 nach Bildern und Sichttest; FK-6 Abschluss | 2–3 Meilensteine | Kennzahlen je Startwert |
| **N-5 Oberfläche (Block D)** – Entwurf `docs/CONCEPT_UI.md` 2026-12-01, wartet auf die Befunde des Sichttests | eigenes Konzept nach den Befunden aus N-2: Menüs, Gefechtsoberfläche, Rückmeldungen | eigenes Kapitel | Sichttest |
| **N-6 Grundlast Teil 5** – abgeschlossen 2026-12-01: gemessen, Budgets auf Wunsch des Benutzers angepasst (`docs/PERFORMANCE.md`, „Budgets angepasst (N-6)“) | nur, wenn die Budgets bleiben sollen: Profil Combined/Armor, sonst Budgets an den gemessenen Stand anpassen (Entscheidung §6) | 1 Meilenstein | Lastfälle |

Begründung: Zuerst kommt der echte Simulationsfehler (N-1). Dann holt der Sichttest den Rückstau ein (N-2/N-3),
damit Straßen (N-4) und Oberfläche (N-5) auf geprüftem Stand aufbauen. Die Oberfläche kommt nach dem Sichttest,
weil dort die meisten Befunde zu erwarten sind.

## 5. Arbeitsweise mit mehreren Instanzen

Vorschlag für Regeln, die in `CLAUDE.md` bzw. im Gedächtnis festgehalten werden:

1. **Ein Branch, eine Instanz zur Zeit.** Eine zweite Instanz arbeitet in einem eigenen Arbeitsordner mit eigenem
   Branch (wie `D:\MilSimClaude-Weltkarte`).
2. **Vor jedem Meilenstein** `git log` und `git status` prüfen. Wenn fremde Commits dazugekommen sind, zuerst
   STATUS lesen.
3. **Belegt-Vermerk:** Am Anfang von `docs/STATUS.md` steht eine Zeile „In Arbeit: <Kapitel>, seit <Datum>“. Sie
   wird beim Commit wieder entfernt.
4. **Lastfälle nur, wenn keine andere Instanz baut oder testet.** Sonst messen sie den Rechner statt des Codes.
   Das ist der Befund vom 2026-11-15.

## 6. Entscheidungen (Benutzer)

1. **Reihenfolge** wie in §4 (N-1 → N-2 → N-3 → N-4 → N-5, N-6 bei Bedarf)? Oder soll etwas vorgezogen werden,
   z. B. die Oberfläche?
2. **Traglast (N-1):** Soll ein zu schweres Fahrzeug die Brücke **meiden** (Umweg über eine Furt oder eine andere
   Brücke; nur wenn es keinen gibt, Halt mit Meldung)? Vorschlag: ja. Oder darf es mit Einsturzgefahr darüber?
3. **Arbeitsweise (§5)** so festhalten?
4. **Budgets (N-6):** Sollen die Budgets für Combined, Armor, Supply und Recon an den gemessenen Stand angepasst
   werden (wie beim Mech-Budget am 2026-11-15), oder weiter Grundlast suchen?
5. **Zusammenführung mit `weltkarte`:** weiter getrennt lassen, oder einen Zeitpunkt festlegen?
