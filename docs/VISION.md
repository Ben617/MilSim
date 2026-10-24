# VISION.md – Spielbeschreibung

Ablage im Projekt: `docs/VISION.md`.
Diese Datei beschreibt, **was** gebaut wird. **Wie** gearbeitet wird, steht in `CLAUDE.md`.

## 1. Grundidee

Modernes militärisches Sandbox-RTS aus der Vogelperspektive. Der Spieler führt militärische Verbände auf einer großen zusammenhängenden Karte mit Landflächen, Küsten und Meer.

Das Spielgefühl soll realistisch und glaubwürdig, aber gut spielbar sein. Realismus darf nicht zu unnötigem Mikromanagement führen.

## 2. Massensimulation

Langfristiges Ziel: mehrere Tausend gleichzeitig simulierte Soldaten und Fahrzeuge.

Zu prüfende UE5-Systeme: Mass Entity, Mass Representation, Mass LOD, StateTree, ZoneGraph, World Partition, Hierarchical Instanced Static Meshes und ähnliche.

Stufenweise Simulations- und Darstellungsqualität:

- **Nah:** vollständige Darstellung, Animation, präzise Bewegung und Kampfberechnung
- **Mittel:** reduzierte Animation, Wahrnehmung und Aktualisierungsrate
- **Fern:** vereinfachte datenorientierte Simulation ohne vollständigen Actor
- **Sehr fern / nicht relevant:** aggregierte Simulation auf Trupp- oder Verbandsebene

Der Wechsel zwischen den Stufen muss deterministisch, visuell möglichst unauffällig und ohne Verlust wichtiger Zustände erfolgen.

Messbare Performance-Budgets festlegen. Früh einen Belastungstest mit vielen einfachen Einheiten bauen. CPU, GPU, Speicher, Navigation, Animation und Simulationszeiten profilieren, bevor komplexe Inhalte ergänzt werden.

## 3. Soldaten

### Daten pro Soldat (mindestens)

- Identität und Zugehörigkeit
- Lebenspunkte und Verletzungszustand
- Ausdauer
- Moral
- Primär- oder Sekundärwaffe
- Einzelne Magazine mit tatsächlichem Munitionsbestand
- Granaten
- Rüstung
- Zusatzausrüstung
- Traglast
- Wahrnehmungs- und Kampfwerte
- Rolle innerhalb des Verbandes
- Aktuelle Befehle und Verhaltensregeln

### Aktionen

Gehen, rennen, sprinten, kriechen, gleiten (wenn Geschwindigkeit und Untergrund es erlauben), liegen, knien, stehen, klettern, Deckung nutzen, zielen und schießen, nachladen und Magazine wechseln, Granaten werfen, Ausrüstung verwenden, Verwundete unterstützen, Munition und Ausrüstung weitergeben, in Fahrzeuge einsteigen, Sitzplätze wechseln, Fahrzeuge bedienen, Fahrzeuge verlassen.

Die Haltung beeinflusst Geschwindigkeit, Sichtbarkeit, Zielgenauigkeit, Deckungswirkung und Ausdauerverbrauch.

### Waffen (datengetrieben)

Reichweite, Genauigkeit, Streuung, Feuerrate, Feuerarten, Rückstoß, Projektil- oder Trefferberechnung, Durchschlagsleistung, Schaden, Nachladezeit, kompatible Munition.

### Rüstung

Schwächt Treffer abhängig von Trefferzone, Schutzklasse, Auftreffwinkel und Munitionstyp. Glaubwürdig, aber performant skalierbar.

## 4. Fahrzeuge

Datengetrieben, Kategorien: Land, Wasser, Luft.

Eigenschaften u. a.:

- Besatzungs- und Passagiersitze
- Rollen: Fahrer, Pilot, Kommandant, Waffensystembediener
- Treibstoff
- Munition
- Zustand und Schadenszonen
- Geschwindigkeit und Bewegungsmodell
- Sensoren
- Kommunikationsreichweite
- Laderaum
- Waffen oder andere Arbeitsstationen

Ein Fahrzeug darf nur Fähigkeiten nutzen, für die passende Besatzung vorhanden ist. Fahrzeuge fahren, schwimmen, fliegen oder rollen je nach Typ.

Nicht sofort mit vollständiger Physiksimulation beginnen. Zuerst ein erweiterbares gemeinsames Fahrzeugsystem, dann je ein funktionsfähiger Vertreter für Land, Wasser und Luft.

## 5. Militärische Organisation

Hierarchie: Soldat → Trupp → Gruppe → Zug → Kompanie → Bataillon → Brigade → Division → Armee.

Größe und Zusammensetzung jeder Ebene über Data Assets konfigurierbar. Keine festen Zahlen im Code.

Jede Organisationseinheit besitzt:

- Eindeutige ID
- Bezeichnung
- Typ und Hierarchieebene
- Übergeordnete Einheit
- Untergeordnete Einheiten
- Befehlshaber
- Aktuellen Auftrag
- Position oder Einsatzraum
- Kampfstatus
- Versorgungsstatus
- Moral und Einsatzbereitschaft

Befehle an eine übergeordnete Einheit werden sinnvoll auf Untereinheiten verteilt. Untereinheiten halten Formation, Abstände und Rollen möglichst selbstständig ein.

Der Spieler kann einzelne Soldaten, Fahrzeuge oder komplette Organisationseinheiten auswählen.

## 6. Steuerung und Kamera

- Kamera mit Maus bewegen, Kartenrandbewegung optional
- Schwenken mit mittlerer Maustaste
- Zoomen mit Mausrad
- Kamera drehen und neigen
- Auswahl per Linksklick
- Mehrfachauswahl per Auswahlrahmen
- Auswahl ergänzen/entfernen mit Modifikatortasten
- Rechtsklick für kontextabhängige Befehle
- Zahlentasten für Kontrollgruppen
- Doppelklick wählt vergleichbare Einheiten
- Wechsel zwischen Organisationsebenen
- Fokus auf ausgewählte Einheit
- Escape bricht Aktion ab

Kontextbefehle (mindestens): bewegen, schnell bewegen, angreifen, Stellung halten, verteidigen, Deckung nutzen, in Formation bewegen, einsteigen, aussteigen, Fahrzeug bedienen, Munition aufnehmen, Einheit versorgen, reparieren, Ziel beobachten, Feuer einstellen, selbstständig feuern, Rückzug.

Die UI zeigt deutlich: welche Einheit ausgewählt ist, welchen Auftrag sie hat, zu welcher Organisation sie gehört und ob Befehle ausführbar sind.

## 7. KI und Befehlsausführung

Hierarchische Befehlsausführung statt reiner Wegpunkte.

Ein Befehl beschreibt mindestens: Auftragstyp, Zielposition oder Zielobjekt, Priorität, Ausführungsregeln, Formationsvorgabe, erlaubtes Verhalten, Abbruchbedingungen, Status und Ergebnis.

Untergeordnete KI soll selbstständig: Wege wählen, Formation halten, Deckung berücksichtigen, Gefahrenzonen meiden, Ziele priorisieren, Munition verwalten, Verwundete berücksichtigen, auf fehlende Versorgung reagieren, Fahrzeuge sinnvoll besetzen, auf Feindkontakt reagieren.

Keine permanent teuren Entscheidungsbäume pro Soldat. Aktualisierungsrate und Detailgrad abhängig von Entfernung und Bedeutung.

## 8. Logistik

Versorgungsketten für Munition, Treibstoff, Ersatzteile, medizinische Versorgung, Verpflegung und sonstige Ausrüstung. Güter sind reale, mengenmäßig begrenzte Ressourcen: gelagert, transportiert, ausgegeben, verbraucht.

Unterstützt werden sollen: zentrale und vorgeschobene Depots, Transportfahrzeuge, Be- und Entladung, Versorgungsrouten, Nachschubaufträge, Prioritäten, Unterbrechung von Versorgungswegen, automatisierte Verteilung im Verband, Reparatur und Bergung, medizinische Evakuierung.

Entfernte Transporte dürfen aggregiert simuliert werden, solange Position, Zeit, Kapazität, Verluste und Unterbrechungen korrekt berücksichtigt werden.

## 9. Sandbox und Karte

Erste zentrale Spielart: freie Sandbox-Schlacht auf großer Karte mit Land, Küste und Meer. World Partition mit geeignetem Streaming-Konzept. Land-, See- und Luftnavigation getrennt betrachten.

Benötigt:

- Zwei oder mehr Fraktionen
- Konfigurierbare Ausgangsverbände
- Platzierung von Einheiten
- Frei definierbare Teams
- Startpositionen
- Tageszeit und Wetter (spätere Erweiterung)
- Optionale Siegbedingungen
- Speichern und Laden
- Neustart der Schlacht
- Debug- und Beobachterfunktionen

Zunächst Platzhaltergeometrie und frei verfügbare Inhalte, klar als Platzhalter markiert.

## 9a. Langfristige Spielvision (Benutzer 2026-10-24)

Dieses Dokument beschreibt das **Gefecht**. Darüber hinaus gibt es seit dem 2026-10-24 eine langfristige Vision mit
Versionsplan bis zur strategischen Weltkarte: `docs/VISION_LONGTERM.md`. Sie ist für die weitere Planung verbindlich,
wird aber erst nach den laufenden Punkten (Korrekturen, Spielertests, Kapitel B See) angegangen. Die unten stehende
Entwicklungsreihenfolge (Phasen 1–7) bleibt für das Schlachtensystem gültig und entspricht dort den Versionen bis
etwa 0.3.0 der neuen Planung.

## 10. Entwicklungsreihenfolge

**Phase 1 – Technisches Fundament:** Projektstruktur und Module, Datenmodelle, Gameplay Tags, Einheiten-IDs und Organisationshierarchie, RTS-Kamera, Auswahl einzelner und mehrerer Einheiten, einfacher Bewegungsbefehl, Debug-Oberfläche, Kompilier- und Funktionstests.

**Phase 2 – Infanterie-Vertikalschnitt:** ein Soldatentyp, eine Waffe, Magazine und Nachladen, Lebenspunkte und einfacher Schaden, Stehen/Knien/Liegen, Bewegung und Schießen, Truppbildung, Gegner-KI, kleine Sandbox-Testkarte.

**Phase 3 – Skalierung:** Massensimulations-Prototyp, Simulations-LOD, Darstellungs-LOD, aggregierte entfernte Verbände, Belastungstests mit steigender Einheitenzahl, Profiling und Optimierung.

**Phase 4 – Organisation und Taktik:** vollständig konfigurierbare Hierarchie, Formationen, kontextabhängige Befehle, Befehlsketten, Moral und Einsatzbereitschaft, Deckungs- und Gefahrenbewertung.

**Phase 5 – Fahrzeuge:** gemeinsames Fahrzeugsystem, Ein- und Aussteigen, Sitzplätze und Besatzungsrollen, je ein Land-, Wasser- und Luftfahrzeug, Fahrzeugkampf und Schäden.

**Phase 6 – Logistik:** Ressourcenmodell, Depots, Transport, Verbrauch, Nachschubaufträge, Treibstoff, Reparatur, medizinische Versorgung, aggregierte Fernsimulation.

**Phase 7 – Große Sandbox:** große World-Partition-Karte, kombinierte Land-, Luft- und Seekräfte, mehrere Fraktionen, Speichern und Laden, Sandbox-Konfiguration, UI und Feedback, Optimierung für große Schlachten.
