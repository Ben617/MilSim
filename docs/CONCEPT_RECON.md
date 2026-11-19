# Kapitel AU – Aufklärer (freigegeben 2026-11-16: nur DEU, bis Bataillon; AU-M1 bis AU-M7 umgesetzt, Kapitel abgeschlossen)

Wunsch des Benutzers (Spieltest 2026-11-16): „mach einen Plan für Aufklärer“. Die Heeresaufklärung fehlt je Staat
in der Einheitenauswahl (Bericht `Saved/Reports/ForceCatalog.md`: keine Gliederung mit Gattung `Recon` bei
Deutschland, USA und Russland). Es gibt nur die allgemeinen Vorlagen.

## 1. Was es schon gibt

| Baustein | Stand | Fundstelle |
|---|---|---|
| Allgemeine Gliederungen | Spähtrupp (`DA_Org_TeamRecon`: Führer, Fahrer, Schütze, Spähpanzer), Spähzug (3 Trupps), Aufklärungskompanie (2 Züge, Radar), Aufklärungsbataillon | `Saved/Reports/ForceCatalog.md` |
| Spähpanzer (allgemein) | Sichtweite ×1,5, Mastoptik +3 m, leise Fahrt, Meldung an die Führung | `docs/CONCEPT_LAND.md` §2.9, `DA_Vehicle_Recon` |
| Befehl Aufklären | Sprünge von 100 m, je 20 s beobachten | `docs/CONCEPT_UNITTACTICS.md` (UT-M11) |
| Beobachten | liegend, Feuer halten, melden | `docs/CONCEPT_TACTICS.md` (T-M7) |
| Drohnen | Kleindrohne (Trupp), Aufklärungsdrohne | `docs/CONCEPT_AIR.md` |
| Gattungstabelle | Recon je Staat mit Größen (DEU bis Bataillon, USA bis Regiment, RUS bis Brigade) | `Data/Real/branches.csv` (ungeprüft) |

**Lücken:**
- Keine nationalen Aufklärungsgliederungen.
- Kein nationaler Spähwagen (Modelle fehlen).
- Wärmebild ohne Wirkung (Spalte `thermal` wird noch nicht ausgewertet).
- Kein Ausweichen nach Entdeckung.
- Die KI setzt keine Aufklärer vor einen Angriff.

## 2. Meilensteine

| Nr. | Inhalt | Prüfung |
|---|---|---|
| **AU-M1** Gliederungen je Staat | Spähtrupp, Spähzug, Aufklärungskompanie, Aufklärungsbataillon für DEU/USA/RUS durch Ersetzung (`organizations.csv`). Fahrzeuge vorerst: USA M1151, RUS Tigr-M (vorhanden); DEU allgemeiner Spähpanzer **als PLATZHALTER** bis AU-M2. Stab und Versorgung bleiben allgemein, wie bei den anderen Gattungen (siehe „Ersetzung durch alle Ebenen“, offen) | `ForceSelectPurity`, `ForceSelectNations` (Aufstellen) |
| **AU-M2** Spähfahrzeuge als Modelle | Neue Fahrzeuge in `Data/Real/vehicles.csv` mit Quelle je Wert, Modelle per Blender-Skript wie FM-5: DEU Fennek; USA ein Aufklärungsfahrzeug der Kavallerie; RUS ein Spähpanzer (Auswahl je Staat siehe §3, Frage 1) | Modellprüfung (alle Definitionen mit Modell), Einfuhrbericht |
| **AU-M3** Sensoren | Wärmebild wirksam: Sichtweite bei Nacht bzw. Nebel je Gerät statt global (Spalte `thermal`). Mastoptik und Bodenradar je Fahrzeug aus den Daten. Erkennen vs. Identifizieren (Kontakt zuerst unscharf) | Kerntest Sicht bei Nacht mit und ohne Wärmebild; Lastfall ohne Mehrkosten über Budget |
| **AU-M4** Taktik der Aufklärer | Aufklärungsmarsch mit Sprüngen und Absitzen zum Beobachtungsposten. Unentdeckt bleiben (Feuer halten, leise Fahrt). **Ausweichen nach Entdeckung** (zurück auf die letzte gedeckte Stelle). Meldungen mit Lage an die übergeordnete Führung | Integrationstest je Verhalten |
| **AU-M5** Drohnen der Aufklärung | Kleindrohnen in Spähzügen bzw. Aufklärungskompanien je Staat (allgemeine Drohne, Zuordnung je Staat als Daten); Starten/Landen aus dem Trupp | Integrationstest: Drohne meldet Kontakt hinter Deckung |
| **AU-M6** KI | Führungs-KI schickt vor einem Angriff die Aufklärer voraus. Ohne Aufklärer greift sie wie bisher an. Lagebild aus Meldungen statt Allwissen (soweit schon vorhanden) | Test: Angriff wartet auf die erste Meldung bzw. Zeitgrenze |
| **AU-M7** Abschluss | Lastfall „Recon“ (zwei Aufklärungskompanien gegen Verteidiger), Dokumente, volle Testreihe | Budget wie Combined |

## 3. Offene Fragen an den Benutzer

1. **Fahrzeuge je Staat:**
   - DEU: Fennek.
   - USA: M3A3 Bradley (Kavallerie der Panzerbrigade) oder M1127 Stryker RV?
   - RUS: BRDM-2, BRM-3K oder Tigr-M?
   Je Staat zuerst eins.
2. **Größen:** Für DEU bis Bataillon, für USA und RUS bis Kompanie – reicht das?
3. **Umfang:** Feldnachrichtenkräfte (Befragung, Gefangene) und elektronische Aufklärung bleiben draußen – einverstanden?
4. **Reihenfolge:** AU-M1 sofort (nur Daten), der Rest nach Freigabe?

Alle Gliederungsdaten werden wie bisher als **ungeprüft** gekennzeichnet; reale Werte nur mit Quelle (`Data/Real/SOURCES.md`).

## 4. Entscheidungen des Benutzers (2026-11-16)

- Zuerst **nur Deutschland**, Gliederungen **bis zum Bataillon**.
- Feldnachrichtenkräfte und elektronische Aufklärung **bleiben draußen**.
- Umsetzen: **AU-M1 bis AU-M4**; AU-M5 bis AU-M7 später.
- 2026-11-19: **AU-M5 bis AU-M7** freigegeben; ein Meilenstein wird nur begonnen, wenn die Tokens reichen.

## 5. Umsetzung

### AU-M1 Gliederungen (DEU)
Spähtrupp, Spähzug, Aufklärungskompanie, Aufklärungsbataillon durch Ersetzung in `Data/Real/organizations.csv`
(`DA_Org_DEU_TeamRecon`, `_AufklZg`, `_AufklKp`, `_AufklBtl`). Führer und Schützen national, Stab und Versorgung
allgemein (Ersetzung wirkt eine Ebene tief – offen). Stärke und Gliederung **ungeprüft**.

### AU-M2 Spähwagen Fennek
- Realdaten `DA_Vehicle_DEU_Fennek` (Vorlage `DA_Vehicle_Recon`) mit Quellen (Bundeswehr, KNDS, Wikipedia):
  - zulässiges Gesamtgewicht 11,8 t, 240 PS, 115 km/h, rund 1000 km Straße;
  - Länge 5,58 m, Breite 2,55 m, Dach 1,79 m;
  - Sensorkopf ausgefahren rund 3,3 m über Grund;
  - Panzerung geschätzt (Spielwert);
  - Waffe von der Vorlage (real GMW 40 mm oder MG3).
- Modell per Blender: `build_vehicles3.py`, mit eingefahrenem Sensorkopf, neue Option `sensor_mast` in
  `build_generic.light`. Die Form ist gattungstypisch und frei gestaltet, keine Herstellerzeichnung.
- Der Spähtrupp fährt Fennek.

### AU-M3 Sensoren
- **Wärmebild wirkt:** Spalte `thermal` → `UMilVehicleDefinition::bThermalSight`.
  `MilSim::Perception::ConditionFactor` gilt je Beobachter. Mit Wärmebild sieht er nachts mindestens 0,85 der
  Tagessicht (ohne: 0,35). Nebel kostet ihn ein Drittel, Niederschlag die Hälfte des Verlusts. PLATZHALTER-Werte,
  ein Gerät für alle. Das wirkt für alle 22 Fahrzeuge mit `thermal = 1`.
- **Sensorhöhe aus den Daten:** neue Spalte `sensor_height_m` (Kopf über Grund) → `MastHeight`. Der Mast wirkt
  **nur im Stand**, in Fahrt ist er eingefahren.
- **Abweichung vom Plan:**
  - Bodenradar hat der Fennek nicht – entfällt.
  - „Erkennen vs. Identifizieren“ gehört zum Tarnungskonzept (Erkennbarkeit) und ist dorthin verschoben.

### AU-M4 Taktik (Befehl „Aufklären“ erweitert)
- **Aufgesessen:** Sprünge von 400 m im Fahrzeugtempo (verdeckter Marsch), Beobachtungshalt 20 s im Stand mit
  Mast. Zu Fuß wie bisher 100 m.
- **Unentdeckt bleiben:** Feuer halten ab Befehl.
- **Melden:** neu gesichtete Gegner im Sichtbereich des Trupps, zusammengefasst als Meldung „meldet Feind:
  n Soldaten, m Fahrzeuge“ mit Ort. Zähler `GetReconContactReports`.
- **Ausweichen nach Entdeckung:** Der Trupp gilt als entdeckt, wenn ein Gegner ihn bzw. sein Fahrzeug sieht, ihn
  als Ziel hat oder er unter Feuer liegt. Dann gilt:
  - Die restlichen Sprünge werden gestrichen.
  - Der Trupp darf das Feuer erwidern.
  - Er weicht im Eilmarsch zum letzten Beobachtungshalt aus bzw. 200 m zurück.
  - Es kommt die Meldung „entdeckt – weicht aus“.
- Ein anderer Befehl beendet die Aufklärung. Die Einsatzregel des Verbands gilt dann wieder.
- **Nicht umgesetzt:** abgesetzter Beobachtungsposten zu Fuß, weil der Fennek mit dem Mast im Fahrzeug beobachtet.
- Tests:
  - `MilSim.Game.Integration.ReconTactics`: aufgesessen, Feuer halten, Meldung, Ausweichen, danach Feuer frei,
    Abstand wächst.
  - `MilSim.Core.Recon.ThermalCondition`
  - `MilSim.Game.Recon.FennekData`
  - `ReconJumps` angepasst: Die Gegner der Testkarte fallen dort aus, sonst würde der Trupp entdeckt.

### AU-M5 Drohnen der Aufklärung
- **Daten:**
  - Neuer Drohnentrupp `DA_Org_TeamReconUAV`: Truppführer und Bediener mit einer Kleindrohne
    (`DA_Vehicle_SmallUAV`: Sicht 600 m, Funk 300 m).
  - Er ist Teil des allgemeinen Spähzugs `DA_Org_AufklZgBtl`. Damit haben ihn auch der deutsche Spähzug und alle
    Gliederungen darüber.
  - Angelegt mit `Scripts/Python/add_recon_uav.py`, danach `import_real_data.py`.
  - Zuordnung je Staat: vorerst dieselbe allgemeine Drohne für alle Staaten (PLATZHALTER). Eine nationale Drohne
    käme später als Ersetzung in `organizations.csv` dazu.
- **Starten und Landen aus dem Trupp:**
  - Erhält ein Verband mit Aufklärungsdrohne den Befehl „Aufklären“, startet sie am Boden beim Bediener
    (`UMilDroneSubsystem::Deploy(…, bFromGround)`).
  - Sie kreist vor dem Trupp Richtung Ziel, innerhalb der Funkreichweite (300 m abzüglich Kreisbahn und Reserve),
    und folgt ihm beim Vorgehen.
  - Was sie sieht, meldet die Aufklärung mit: Kontakte im Blickfeld der Drohne zählen für „meldet Feind“.
  - Ein anderer Befehl oder das Ausweichen nach Entdeckung beendet die Aufklärung. Dann fliegt die Drohne zum
    Bediener und landet (`Recall`, Auftrag `Landing`) und kann beim nächsten Befehl wieder starten.
  - Nur unbewaffnete, nicht verbrauchbare Drohnen; Kampfdrohnen und FPV bleiben außen vor.
- **Test** `MilSim.Game.Integration.ReconDrone`:
  - Gegner hinter einer Mauer, 350 m entfernt; die Drohne steigt und meldet ihn.
  - Nach dem Rückmarschbefehl landet sie neben dem Trupp.

### AU-M6 KI: Aufklärung vor dem Angriff
- Hat eine angreifende KI-Seite eigene Aufklärungsverbände (Gattung `Recon`, z. B. Spähtrupp, Spähzug), gilt beim
  Gefechtsbeginn (`UMilScenarioSubsystem::IssueAIOrders`):
  - Die Aufklärer bekommen „Aufklären“ in Richtung Feindraum; mit Drohnentrupp startet auch die Drohne (AU-M5).
  - Die übrigen Verbände halten („Verteidigen“ an Ort und Stelle).
  - Sie greifen an, sobald die erste Feindmeldung der Aufklärung der eigenen Seite eingeht
    (`GetReconContactReports(Fraktion)`), spätestens nach `ReconWaitSeconds` (180 s, PLATZHALTER).
- Ohne Aufklärer, oder wenn die Seite nur aus Aufklärern besteht, greift sie wie bisher sofort an.
- Berücksichtigt werden nur Aufklärer, die als eigener Verband aufgestellt sind. Ein Spähzug innerhalb eines
  Bataillons folgt dem Befehl seines Bataillons.
- Lagebild aus Meldungen statt Allwissen: Die KI nutzt bereits die Kontaktliste ihrer Seite; hier keine Änderung.
- Test `MilSim.Game.Integration.ReconBeforeAttack`: Der Zug wartet (bewegt sich höchstens 15 m), bis die
  Aufklärung meldet, und greift danach an.

### AU-M7 Abschluss
- Lastfall **Recon** (`MilSimPerf.Stress.Recon_*`, Konsole `MilSim.Bench.Run Recon 5000`):
  - wie Fight, dazu zwei deutsche Aufklärungskompanien mit Fennek und Drohnentrupps;
  - jeder Spähzug klärt 400 m nach vorn auf.
  - Geprüft wird: mindestens vier Spähzüge, vier Drohnen gestartet, Feindmeldungen, Gefecht.
- Messung (5 108 Soldaten): **8,12 / 13,81 ms**. Fight im selben Lauf: 7,66 / 12,62 ms. Die Aufklärung kostet
  also rund +0,5 ms im Mittel.
- Das Budget wie Combined (≤ 6 / ≤ 12) ist **nicht erreicht**. Die Grundlast (Fight) liegt seit 2026-11-15 selbst
  bei rund 7,7 ms. Siehe `docs/PERFORMANCE.md` „Kapitel AU abgeschlossen“.
- Volle Testreihe grün.
