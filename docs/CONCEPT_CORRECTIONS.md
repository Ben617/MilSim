# CONCEPT_CORRECTIONS.md – Kapitel Korrekturen

Stand: 2026-10-13. **Konzeptentwurf**, wartet auf Entscheidungen (§6). Sammelkapitel für Kleinigkeiten, die korrigiert bzw. ergänzt werden (Benutzer 2026-10-13). Weitere Punkte können jederzeit ergänzt werden (§5).

## 1. Punkte des Benutzers

| Nr. | Wunsch | Kurz |
|---|---|---|
| K1 | **Formationen laufen Kurven** | Formation schwenkt in Kurven geordnet statt um den Führer zu kreisen |
| K2 | **Bedien- und Auswahlelemente in eine Leiste unten** | Befehle, Formation, Taktik, Haltung, Einsatzregel, Zusatzwaffen, Tempo usw. aus dem Organisationsbaum in eine Befehlsleiste am unteren Bildrand |
| K3 | **Eigener Verzeichnisbaum für Fahrzeuge** | Fahrzeuge getrennt von den Verbänden auflisten, mit Zustand, Auswahl per Klick |

## 2. K1 – Formationen laufen Kurven

**Ausgangslage:** Nur der Wurzelanker (Führer) läuft den Navmesh-Pfad. Die Plätze der übrigen hängen an **seiner aktuellen Blickrichtung** (`Anchor.Yaw`, Drehrate des Soldaten). An einem Pfadknick dreht der Führer in Bruchteilen einer Sekunde, die ganze Formation schwenkt um ihn: Außenflügel müssen weite Wege laufen, der Innenflügel weicht rückwärts aus, Elemente kreuzen sich. Pfade sind Polylinien mit scharfen Ecken.

**Vorschlag:**
1. **Pfade glätten:** Ecken des Navmesh-Pfades zu Bögen runden (Radius nach Formationsbreite, z. B. halbe Breite, begrenzt durch Navmesh-Freiraum); der Anker folgt der geglätteten Bahn.
2. **Formationsrichtung getrennt von der Blickrichtung des Führers:** Jeder Verband erhält eine eigene **Formationsrichtung**, die sich höchstens mit `ω = (schnelle Geschwindigkeit − Marschgeschwindigkeit) / halbe Breite` dreht. So kann der Außenflügel mithalten, der Innenflügel verlangsamt; der Anker **bremst in Kurven**, wenn die Richtung nachhängt.
3. **Tiefe Formationen folgen der Spur:** Bei Kolonne, Schützenreihe, Fahrzeugkolonne (schmal, tief) laufen die hinteren Elemente **auf der Spur des Ankers** (Brotkrumen, wie die Fahrzeugkolonne seit F-M6) statt starr versetzt – sie biegen selbst ab, wo der Führer abgebogen ist.
4. **Breite Formationen schwenken:** Linie, Keil, Block schwenken (Punkt 2); bei großer Richtungsänderung (> 90°) Halt, Schwenk auf der Stelle, weiter.
5. **Unterverbände** übernehmen die Formationsrichtung ihres Elternankers (verschachtelte Formationen schwenken zusammen).

**Prüfung:** Core-Test (Glättung, Drehrate, Spur), PIE: Zug in Linie bzw. Kolonne läuft eine L-Kurve, kein Element läuft rückwärts oder kreuzt, Abstände bleiben in Grenzen; Lastfälle unverändert.

## 3. K2 – Befehlsleiste unten

**Ausgangslage:** Das Debug-Panel rechts oben (`SMilOrgTreePanel`, Tab) enthält Organisationsbaum, Einsatzregel-Schalter, Kampf-/Leistungsstatistik, Formationswahl, Taktik/Feuerarten/Zusatzwaffen/Feueranforderung, Tempo und Details.

**Vorschlag:**
- **Befehlsleiste** am unteren Rand (Slate, Platzhalter-Optik), sichtbar bei Auswahl, mittig neben der Minimap:
  - **Auswahl-Kopf:** Name des Verbandes bzw. „n Soldaten, m Fahrzeuge“, Stärke Ist/Soll, Munition, Haltung, Einsatzregel, laufender Auftrag/Taktik;
  - **Befehle:** Bewegen, Schnell, Angreifen, Halten, Beobachten, Rückzug, Halt; Auf-/Absitzen, Sitz wechseln;
  - **Haltung** (Stehen/Knien/Liegen), **Einsatzregel** (Feuer frei/halten);
  - **Formation** (Katalog des Verbandes, Fahrzeugformationen);
  - **Taktik und Feuer:** Taktiken, Niederhalten, Unterdrücken, Handgranate, Nahkampf, Zusatzwaffen mit Bestand, Feueranforderung;
  - Schaltflächen zeigen die **Taste** (z. B. „Halten [G]“) und sind gruppiert/zusammenklappbar.
- **Tempo** (0/0,5/1/2/6) und Spielerseite „Feuer frei/halten“: kleine Leiste oben rechts.
- **Rechts bleibt** nur der Baum (Verbände bzw. Fahrzeuge, K3) mit kurzen Details; Statistik und Leistungswerte in einen einklappbaren Debug-Abschnitt (Tab).
- Gleiche Logik wie bisher (Befehle über den Befehlsweg, scharf schalten + Rechtsklick); nur die Anordnung ändert sich.

**Prüfung:** Sichttest (Benutzer); vorhandene Tests unverändert grün (die Bedienlogik liegt im PlayerController).

## 4. K3 – Verzeichnisbaum für Fahrzeuge

**Vorschlag:**
- Rechts zwei **Reiter: „Verbände“ | „Fahrzeuge“** (statt zwei Bäume übereinander, Platz).
- **Fahrzeugbaum:** gruppiert nach Fraktion → oberstem Verband → Fahrzeug (Name, Typ); je Fahrzeug Zustand: Besatzung (Fahrer/Schütze/Plätze), Kraftstoff %, Munition, Schaden (Ampel, „bewegungsunfähig“, „Wrack“), Auftrag (fährt/steht).
- **Klick** wählt das Fahrzeug (Fahrzeugauswahl wie bisher), **Doppelklick** fokussiert die Kamera; Mehrfachauswahl mit Shift/Strg.
- Filter: nur eigene / nur einsatzbereit / nur beschädigt (vorbereitet für die Instandsetzung in Phase 6).

**Prüfung:** Sichttest; ein PIE-Test, der die Fahrzeugliste des Panels gegen den Fahrzeugspeicher prüft (Anzahl, Zustände).

## 5. Weitere Kleinigkeiten (Sammelliste, offen)

Hier werden weitere Korrekturwünsche gesammelt, z. B. aus den noch ausstehenden Sichttests (Taktik- und Nahkampfkapitel) oder bekannten Grenzen (Fahrzeuge weichen sich nicht aus, Ausrichten am Platz auf der Stelle, Minimap ohne Zoom/ausblenden, Fight-p99 knapp über 8 ms).

## 6. Meilensteine und offene Entscheidungen

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| K-M1 Kurven | Pfadglättung, Formationsrichtung mit begrenzter Drehrate, Spur für tiefe Formationen, Bremsen in Kurven | Core-Test, PIE L-Kurve, Lastfälle unverändert |
| K-M2 Befehlsleiste | Leiste unten (Auswahl-Kopf, Befehle, Haltung, Einsatzregel, Formation, Taktik/Feuer, Zusatzwaffen), Tempo oben rechts, Panel rechts entschlackt | Sichttest |
| K-M3 Fahrzeugbaum | Reiter Verbände/Fahrzeuge, Fahrzeugliste mit Zustand, Auswahl, Fokus, Filter | Sichttest, PIE-Test Liste |
| K-M4 Abschluss | weitere Punkte aus §5 nach Absprache, Doku | Tag `corrections` |

**Offene Entscheidungen:**
1. **Zeitpunkt:** Korrekturen **vor** Phase 6 (Vorschlag – die Befehlsleiste und der Fahrzeugbaum helfen der Logistik-Bedienung) oder dazwischen?
2. **K1:** tiefe Formationen auf der Spur, breite schwenken (Vorschlag) – einverstanden? Bei Richtungswechsel über 90° Halt und Schwenk auf der Stelle?
3. **K2:** Inhalt und Gruppen der Leiste wie vorgeschlagen? Leiste immer sichtbar oder nur bei Auswahl?
4. **K3:** Reiter statt zwei Bäumen? Gliederung nach Verband oder nach Fahrzeugtyp?
5. **Weitere Punkte** für §5?
