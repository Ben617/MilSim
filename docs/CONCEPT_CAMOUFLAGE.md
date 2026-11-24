# Kapitel TA – Tarnung, Erkennen und Identifizieren (freigegeben 2026-11-24)

Wunsch des Benutzers (2026-11-16: „Gibt es schon ein Tarnungskonzept?“, 2026-11-24: „mach das Tarnkonzept“).
„Erkennen vs. Identifizieren“ wurde in AU-M3 hierher verschoben.

## 1. Bestand

| Baustein | Stand | Fundstelle |
|---|---|---|
| Sichtbarkeit Soldat | Haltung (`VisibilityFactor`), Signatur bei Bewegung ×1,2 und Feuer ×1,5 | `MilPerception.h`, `MilPosture` |
| Stellung/Bauwerk | Tarnfaktor des besetzten Bauwerks (`ConcealmentFactor`), z. B. Beobachtungsposten | `UMilEngineeringSubsystem::ConcealmentFactor` |
| Umwelt | Blickfeld, Tageszeit, Wetter, Wärmebild je Beobachter (AU-M3) | `MilSim::Perception::ConditionFactor` |
| Sichtlinie | Gelände, Gebäude, Rauch | `UMilPerceptionSubsystem`, `UMilSmokeSubsystem::BlocksSight` |
| Fahrzeug als Ziel | **immer Sichtbarkeit 1,0**, nur die Bewegung zählt; keine Tarnung | `UMilPerceptionSubsystem` (Fahrzeugschleife) |
| Wald | Bäume sind reine Darstellung ohne Kollision; **Wald verdeckt nichts** | `UMilVegetationComponent` |
| Kontakt | gesehen oder gehört (mit Unschärfe); **gesehen = sofort vollständig bekannt** (Typ, Seite) | `FMilContact` |

**Lücken:**
- Fahrzeuge lassen sich nicht tarnen.
- Wald und Hecken verdecken nicht.
- Es gibt keine Stufen zwischen „da ist etwas“ und „Kampfpanzer Leopard 2A7 des Gegners“.

## 2. Grundsätze

- **Daten statt Sonderwerte:** Größe, Tarnausstattung und Wärmesignatur stehen in den Definitionen (Fahrzeug, Soldat,
  Bauwerk, Landnutzung). Kein Typ wird im Kerncode genannt.
- **Billig für Tausende:** keine zusätzlichen Sichtlinien je Paar. Neues wirkt als Faktor auf die vorhandene
  Erkennungsreichweite bzw. als Stufe am vorhandenen Kontakt.
- **Spieler und KI sehen dasselbe:** Beide nutzen dieselbe Kontaktliste der Fraktion; die KI bekommt kein Allwissen.

## 3. Sichtbarkeit (Signatur) eines Ziels

Erkennungsreichweite = Sichtweite des Beobachters × Umwelt × **Signatur des Ziels**. Die Signatur setzt sich zusammen aus:

| Faktor | Soldat | Fahrzeug |
|---|---|---|
| Grundgröße | Haltung (wie heute) | aus der Silhouette (Breite × Höhe, Ausgangswert 1,0 für einen Kampfpanzer) |
| Tarnzustand | Tarnanzug, Stellung | ungetarnt / behelfsmäßig (Zweige) / Tarnnetz; nur im Stand |
| Umgebung | Wald, Hecke, Ortschaft, Feld | ebenso |
| Tätigkeit | Bewegung, Feuer (wie heute) | Fahrt, Feuer, **Staub** auf trockenem Boden, Motor an |
| Wärme (nur gegen Beobachter mit Wärmebild) | gering | Motor/Abgas warm nach Fahrt, kühlt im Stand ab; Mehrspektral-Tarnnetz senkt |

**Vorschlag für die Werte (PLATZHALTER):**
- Behelfsmäßig ×0,6, Tarnnetz ×0,4.
- Wald ×0,35, Hecke ×0,6, Ortschaft ×0,7.
- Staub ×1,5.

## 4. Tarnen als Tätigkeit

- **Befehl „Tarnen“** für Fahrzeuge und Gruppen, mit Bauzeit wie bei den Pionieren:
  - behelfsmäßig 2 min;
  - Tarnnetz 5 min, wenn das Fahrzeug eines hat (Ausstattung in den Daten).
- **Die Tarnung geht verloren:** Beim Losfahren fällt sie sofort weg (Netz) bzw. wird schwächer (Zweige ×0,8). Beim
  Feuern gilt die Feuersignatur.
- **Nur auf Befehl** (Entscheidung 2026-11-24): kein automatisches Tarnen im Halt.
- **Stellungen und Bauwerke:** Sie behalten ihren Tarnfaktor. Ein Tarnnetz kommt als Bauwerk hinzu, das ein Fahrzeug
  überdeckt.

## 5. Wald und Hecken verdecken

- Die Landnutzung der Weltbeschreibung (Wald, Hecke, Ortschaft) wird zu einem groben **Dichteraster** (z. B. 10 m).
- **Ziel im Wald:** Faktor nach §3.
- **Sicht durch Wald:** Entlang der vorhandenen Sichtlinie werden die Waldzellen gezählt. Ab etwa 30–50 m Wald
  dazwischen gilt die Sicht als verdeckt. Rasterabfragen kosten wenig und brauchen keine neuen Spuren durch
  Baumkollisionen.
- Hecken wie Wald, aber nur in Augenhöhe liegender oder sitzender Ziele.

## 6. Erkennen und Identifizieren (Stufen am Kontakt)

| Stufe | Was die Seite weiß | Ab Entfernung (Anteil der Erkennungsreichweite, PLATZHALTER) |
|---|---|---|
| **Entdeckt** | dass dort etwas ist: Ort, Soldat oder Fahrzeug | ≤ 1,0 |
| **Erkannt** | Klasse: Infanterie, Rad- oder Kettenfahrzeug, Luftfahrzeug; ungefähre Größe | ≤ 0,5 |
| **Identifiziert** | Typ (z. B. Kampfpanzer, Schützenpanzer), Seite, Stärke der Gruppe | ≤ 0,25 |

- **Optik verlängert die Stufen:** Fahrzeugoptik, Wärmebild, Mast und Drohne (Faktoren in den Daten).
- **Längeres Beobachten** hebt die Stufe: Nach 10–20 s gilt die nächste Stufe bis zur 1,5-fachen Entfernung.
- **Meldungen nennen nur die bekannte Stufe:** „Fahrzeug, Kette“ statt „Leopard 2A7“. So arbeitet auch der
  Aufklärer aus Kapitel AU.
- **Karte und Lagekarte zeigen die Stufe:** unbekanntes Symbol, Klassensymbol, volles taktisches Zeichen.
- **KI:**
  - Sie wählt Waffen nach der bekannten Stufe, zum Beispiel keinen Panzerabwehrlenkflugkörper auf ein nur
    entdecktes Ziel.
  - Aufklärer bekommen den Auftrag, die Stufe zu heben.

## 7. Meilensteine

| Nr. | Inhalt | Prüfung |
|---|---|---|
| **TA-M1** Signatur | Silhouette der Fahrzeuge, Tätigkeit (Staub, Motor), Faktoren als Daten; Fahrzeuge nicht mehr fest 1,0 | Kerntests je Faktor; Lastfall Fight unverändert im Rahmen |
| **TA-M2** Tarnen | Befehl Tarnen (behelfsmäßig/Netz), Bauzeit, Verlust beim Fahren, automatisch im Halt (§4), Tarnnetz-Bauwerk | Integrationstest: getarnter Panzer wird erst auf kürzere Entfernung entdeckt |
| **TA-M3** Wald und Hecken | Dichteraster aus der Landnutzung, Ziel im Wald, Sicht durch Wald | Test: Gegner 80 m im Wald unsichtbar, am Waldrand sichtbar |
| ~~**TA-M4** Wärme~~ | verschoben in Kapitel NA (`docs/CONCEPT_NIGHT.md`, NA-M2), Entscheidung 2026-11-24 | – |
| **TA-M5** Stufen | Entdeckt/Erkannt/Identifiziert am Kontakt, Optikfaktoren, Beobachtungszeit, Meldungen | Kerntests der Stufen; Aufklärer meldet Klasse vor Typ |
| **TA-M6** Anzeige und KI | Symbole je Stufe (Gelände, Minikarte, Lagekarte), Waffenwahl der KI nach Stufe | Integrationstest KI; Sichttest |
| **TA-M7** Abschluss | Lastfall „Conceal“ (Wald, getarnte Verteidiger), Dokumente, volle Testreihe | Budget wie Fight |

## 8. Offene Fragen an den Benutzer

1. **Freund-Feind-Verwechslung:** Soll ein nur erkanntes Fahrzeug von eigenen Kräften beschossen werden können,
   also Eigenbeschuss? Vorschlag: vorerst nein; nicht identifizierte Ziele bekämpft nur, wer Feuer frei hat.
2. **Automatisch tarnen** im Halt (§4) oder nur auf Befehl?
3. **Attrappen und Täuschung** (Scheinstellungen, Fahrzeugattrappen): jetzt mit dazu oder später?
4. **Was sieht der Spieler** von gegnerischen Kräften? Nur, was seine Seite sieht (wie heute), mit Stufen. Oder für
   Einsteiger eine Einstellung „alles zeigen“?
5. **Reihenfolge:** Vorschlag TA-M1 bis TA-M3 zuerst (wirkt sofort im Gefecht), dann TA-M5/M6 (Stufen), TA-M4
   (Wärme) zuletzt.

**Entscheidungen des Benutzers (2026-11-24):**
1. Kein Eigenbeschuss: Nicht identifizierte Ziele bekämpft nur, wer Feuer frei hat; Verwechslung gibt es nicht.
2. Tarnen **nur auf Befehl**.
3. Attrappen und Täuschung **später**.
4. Der Spieler sieht **nur, was seine Seite sieht** (mit Stufen); keine Einstellung „alles zeigen“.
5. Reihenfolge wie vorgeschlagen: TA-M1 bis TA-M3, dann TA-M5/M6, TA-M4 zuletzt.
6. **Nachtrag 2026-11-24:** TA-M4 (Wärme) wird mit Nachtsicht und Nachtkampf ein eigenes Kapitel NA
   (`docs/CONCEPT_NIGHT.md`). Kapitel TA schließt mit TA-M7.

## 9. Umsetzung

### TA-M1 Signatur (2026-11-24)
- **Fahrzeuge sind als Ziel nicht mehr fest 1,0 sichtbar.** Die Sichtbarkeit setzt sich zusammen aus:
  - **Silhouette** (`MilSim::Perception::VehicleSilhouetteFactor`): Wurzel aus Breite × Höhe im Verhältnis zu einem
    mittleren Fahrzeug (2,5 × 2,5 m), begrenzt auf 0,5 bis 1,4. Geländewagen 0,82, Lkw 8x8 1,16, Kampfpanzer 1,34.
  - Der erste Bezug auf den Kampfpanzer war zu streng: Ein offener Geländewagen wäre bei 400 m Sichtweite erst ab
    244 m zu sehen gewesen (Test `Recon` „Jeep auf 300 m erkannt“).
  - **Staub** (`DustFactor`): ×1,5 bei Fahrt ab 18 km/h auf unbefestigtem Boden. Nicht auf Straße, Wasser, Schnee
    und Schlamm und nicht bei Niederschlag über 0,3.
  - Dazu wie bisher Bewegung, Blickfeld, Tageszeit, Wetter und Wärmebild.
- **Berechnung:** einmal je Wahrnehmungsdurchlauf für alle Fahrzeuge (`UMilPerceptionSubsystem::VehicleVisibility`),
  ohne zusätzliche Sichtlinien. Den Boden liefert die Fahrzeugbewegung (`GetSurface`), es gibt keine eigene Abfrage.
- **Werte:** PLATZHALTER.
- **Test:** `MilSim.Core.Camouflage.Signature`; volle Reihe 518 von 518 grün.
- **Lastfälle:**
  - Fight 7,59 ms, unverändert.
  - Mech 10,79–11,28 ms (Budget ≤ 10,5): über dem Budget, aber nicht durch TA-M1 oder den Fahrzeugabstand. Mit
    neuem Schalter `MilSim.Vehicle.Spacing 0` misst Mech ebenso 10,84 bzw. 10,97 ms.
  - Der Anstieg seit dem 14.11. (9,12 ms) gehört zur ungeklärten Grundlast, siehe `docs/PERFORMANCE.md`.

### TA-M2 Tarnen (2026-11-24)
- **Befehl „Tarnen“** (`MilSim.Command.Camouflage`, Fahrzeugleiste) für ausgewählte Landfahrzeuge bzw. die Fahrzeuge
  der ausgewählten Soldaten. **Nur auf Befehl.**
- **Tarnarbeit im Stand** (`FMilVehicleState::CamoSeconds`):
  - nach 2 min behelfsmäßig (Zweige), Sichtbarkeit ×0,6;
  - nach 5 min Tarnnetz, Sichtbarkeit ×0,4.
- **Beim Fahren:** Das Netz fällt sofort weg, die Zweige bleiben (×0,8 in Fahrt). Die Arbeit endet; für das Netz
  braucht es einen neuen Befehl.
- **Anzeige:** In der Detailanzeige des Fahrzeugs steht „Tarnung: behelfsmäßig/Tarnnetz (Arbeit …%)“.
- **Werte:** PLATZHALTER. Alle Landfahrzeuge haben vorerst ein Tarnnetz; eine Ausstattung je Fahrzeug in den Daten
  folgt bei Bedarf.
- **Tests:**
  - `MilSim.Core.Camouflage.Levels`;
  - `MilSim.Game.Integration.Camouflage`: Kampfpanzer auf 450 m ungetarnt gesehen, mit Tarnnetz nicht mehr.
- **Offen:** Der Tarnzustand wird noch nicht im Spielstand gespeichert. Soldaten tarnen sich weiter über Stellungen
  und Haltung.

### TA-M3 Wald verdeckt (2026-11-24)
- **Grundlage:** die Bodenkarte der Weltbeschreibung (`MilSim.Surface.Forest`). Es braucht kein eigenes Raster,
  denn die Karte gibt es schon je Zelle.
- **Ziel im Wald:** Sichtbarkeit ×0,35 (Soldaten und Fahrzeuge).
- **Sicht durch Wald:** Entlang der Sichtlinie wird die Bodenkarte alle 5 m abgetastet
  (`MilSim::Perception::ForestBetweenCm`). Mehr als 40 m Wald dazwischen verdecken die Sicht. Der Wald am Ziel selbst
  zählt nur über den Zielfaktor. Ein Ziel 30 m im Wald ist also noch (schlecht) zu sehen, eines 80 m im Wald nicht.
- **Kosten:** keine zusätzlichen Strahlabfragen, nur Zellabfragen vor der vorhandenen Sichtlinie. Auf Karten ohne
  Weltbeschreibung (Testkarten) ändert sich nichts.
- **Hecken:** bleiben Bauwerke mit eigener Kollision und verdecken weiter über die Sichtlinie (unverändert).
- **Test:** `MilSim.Core.Camouflage.Forest`; volle Reihe 521 von 521 grün.
- **Messung `MilSimPerf.World.Mech_5000`** (große Karte mit Wald): Wahrnehmung 0,77 ms je Schritt, gegenüber
  0,83–0,86 ms auf der Lastkarte ohne Wald, also ohne Mehrkosten. Der ganze Schritt liegt bei 11,2 ms; das ist die
  bekannte Grundlast wie bei Mech.

### TA-M5 Stufen am Kontakt (2026-11-24)
- **`FMilContact::Level`:** 0 entdeckt, 1 erkannt, 2 identifiziert; dazu `WatchedSeconds`.
  - Die Wahrnehmung meldet das Verhältnis Entfernung / Erkennungsreichweite mit.
  - Bis zur halben Reichweite gilt „erkannt“, bis zu einem Viertel „identifiziert“.
  - Nach 15 s Beobachtung reichen die Stufen um das 1,5-Fache weiter.
  - Die Stufe steigt nur und bleibt, bis der Kontakt vergessen ist.
- **Optik:**
  - aufgesessene Beobachter mit Fahrzeugoptik ×1,5;
  - Drohnen ×2;
  - Radar meldet Luftziele nur als „erkannt“.
- **Andere Quellen** bleiben bei „identifiziert“: Beschuss, Leuchtpatrone, Feuer der eigenen Waffe.
  Gehörte Kontakte sind neu nur „entdeckt“.
- **Test:** `MilSim.Core.Camouflage.ContactLevels`.

### TA-M6 Anzeige und KI (2026-11-24)
- **Taktische Zeichen** (Gelände und Lagekarte):
  - Ein nur entdeckter Gegner erscheint als „?“.
  - Ein erkannter Gegner zeigt die Gattung ohne Größe (Ebene).
  - Erst ein identifizierter Gegner zeigt das volle Zeichen.
- **Meldungen der Aufklärung** nennen bei Fahrzeugen, wie viele identifiziert sind: „3 Fahrzeuge (1 identifiziert)“.
- **Zielwahl im Kampf:**
  - Soldaten wählen Fahrzeugziele jetzt mit derselben Sichtbarkeit wie die Wahrnehmung (Silhouette, Staub, Wald,
    Tarnung). Vorher rechneten sie mit fest 1,0, sodass ein getarnter Panzer zwar nicht gemeldet, aber beschossen
    wurde.
  - Wald verdeckt auch die Schussbahn.
- **Gelenkte Waffen** (Panzerabwehrlenkflugkörper) wählen nur Bodenfahrzeuge, die die eigene Seite mindestens
  erkannt hat. Luftziele sind ausgenommen, weil ein Luftfahrzeug am Himmel sofort als solches erkannt ist.
- **Eigenbeschuss** gibt es nicht (Entscheidung 2026-11-24).
- **Tests und Messung:** volle Reihe 522 von 522 grün. Fight 6,4–6,9 ms bei gleichen Schüssen und Treffern, also
  ohne Mehrkosten.
- **Offen:** Das 3D-Modell eines nur entdeckten Gegners ist weiterhin zu sehen; verborgen wird bisher nur das Zeichen.

### TA-M7 Abschluss (2026-11-24) – Kapitel TA abgeschlossen
- **Lastfall `Conceal`** (`EMilBenchmarkScenario::Conceal`, `MilSimPerf.Stress.Conceal_*`, auf der großen Karte mit
  Wald auch `MilSimPerf.World.Conceal_*`):
  - Aufstellung wie Mech (Fahrzeuge auf beiden Seiten, aufgesessen).
  - Alle Fahrzeuge der Seite 1 stehen unter Tarnnetz und bleiben ohne Befehl am Ort; Seite 0 greift an.
  - Er zeigt die Kosten von Signatur, Tarnung, Stufen am Kontakt und (große Karte) Wald.
- **Messung 5040 Soldaten:**

  | Lauf | Mittel | p99 | Schüsse | Treffer |
  |---|---|---|---|---|
  | `Stress.Conceal_5000` | 10,29 ms | 16,41 ms | 25 710 | 1 138 |
  | `World.Conceal_5000` (Wald) | 11,24 ms | 16,71 ms | 32 086 | 646 |
  | zum Vergleich `Stress.Mech_5000` (gleiche Aufstellung, 2026-11-24) | 11,16 ms | 17,31 ms | 26 224 | 1 163 |

  Conceal liegt im Mech-Budget (Mittel ≤ 10,5, p99 ≤ 16 ms knapp darüber wie Mech selbst). Tarnung und Stufen kosten
  also nichts Messbares; die Abweichungen gehören zur bekannten Grundlast (`docs/PERFORMANCE.md`).
- **Volle Testreihe:** 522 von 522 grün (der Lastfall gehört zu `MilSimPerf.*` und läuft getrennt).
- **Verschoben:** TA-M4 Wärme → Kapitel NA (`docs/CONCEPT_NIGHT.md`, NA-M2).
- **Offen nach dem Kapitel:**
  - Tarnzustand im Spielstand;
  - 3D-Modell nur entdeckter Gegner verbergen (heute nur das Zeichen);
  - Tarnnetz-Ausstattung je Fahrzeug in den Daten;
  - Attrappen und Täuschung (Entscheidung: später).

### TA-Rest Spielstand und Gegnermodelle (2026-11-24)
- **Tarnzustand im Spielstand:** `FMilSavedVehicle::CamoSeconds` und `bCamouflaging` (additiv, ohne neue
  Formatversion; ältere Stände laden ungetarnt). Test: `MilSim.Game.Integration.SaveLoadCore`.
- **Gegnermodelle ab „erkannt“** (Entscheidung 2026-11-24):
  - Gegnerische Soldaten und Fahrzeuge erscheinen als 3D-Modell erst ab der Stufe „erkannt“ und bleiben bis
    `MilSim::Perception::ModelHoldSeconds` (10 s) nach dem letzten Sichtkontakt.
  - Ohne Kontakt, nur entdeckt oder nur gehört: kein Modell, nur das Zeichen „?“.
  - Wracks bleiben sichtbar.
  - Gilt nur für die Seite des Spielers (`UMilPerceptionSubsystem::GetViewerFaction`). Ohne Spieler (Tests, Lastfälle
    ohne Spieler) zeigt die Darstellung alles.
  - Nur Darstellung, keine Simulation. Einstellung `bHideUnknownEnemyModels` (Standard an).
  - Test: `MilSim.Core.Camouflage.EnemyModel`. **Sichttest offen.**
- **Volle Testreihe:** 524 von 524 grün.
- **Weiter offen:** Tarnnetz-Ausstattung je Fahrzeug in den Daten; Attrappen und Täuschung (später).

