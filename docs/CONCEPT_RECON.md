# Kapitel AU – Aufklärer (Entwurf, 2026-11-16, noch nicht freigegeben)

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
