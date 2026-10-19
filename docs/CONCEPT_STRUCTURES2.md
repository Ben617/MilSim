# CONCEPT_STRUCTURES2.md – Kapitel H2: Strukturen weiterentwickeln (Gebäude, Ortschaften, Gelände)

Stand: 2026-10-19. **Freigegeben** (Benutzer 2026-10-19: „Implementiere danach Strukturen weiter“) mit den Vorschlägen in §9: Raumgraph für begehbare Gebäude, Brand, Gewässer als Hindernis, Straßenvorzug über Navmesh-Kosten, Straßen/Gewässer vor Gebäuden. Auftrag des Benutzers (2026-10-19): „Strukturen, wie Gebäude“ – als dritter Schritt nach Menü-Konzept und Einheitenvorlagen. Baut auf Kapitel H (`docs/CONCEPT_STRUCTURES.md`, Tag `structures`) auf und schließt dessen bekannte Einschränkungen (§14 dort). Die Bausteine werden vom Weltbau und der Weltgenerierung (`docs/CONCEPT_WORLD.md`) genutzt.

## 1. Ausgangslage (Ende Kapitel H)

- Zehn Gebäudetypen als Quader mit Geschossen, Plätzen (Fenster, Tür, Dach, innen), Wänden als Kollision und Navmesh-Loch; Besetzen setzt Soldaten am Eingang direkt auf ihre Plätze (Stufe 1), Räumen geschossweise abstrakt.
- Vier Schadensstufen, Trümmer, Tankstelle explodiert; kein Brand.
- Mauern, Zäune, Hecken, Wald, zwei Brückentypen; sechs Ortschaftsbausteine.
- Pfadplanung ohne Straßenvorzug; schwere Fahrzeuge halten vor zu schwachen Brücken, statt umzuplanen; Wasser ist für Infanterie nur Untergrund (durchlaufbar).

## 2. Ziel

Gebäude und Ortschaften so ausbauen, dass Ortskampf glaubwürdig aussieht und dass Karten (auch generierte) aus einem größeren Baukasten entstehen: **begehbare Gebäude**, **Brand**, **mehr Gebäude- und Geländetypen**, **Straßennetz mit Vorzug**, **Gewässer mit Furten und Brücken als echte Hindernisse**, **modulare Gebäude** aus Parametern.

## 3. Begehbare Gebäude (Innenräume Stufe 2)

- **Grundriss je Gebäude:** Räume als Rechtecke je Geschoss, Türen zwischen Räumen, Treppenhaus mit Verbindungen zwischen Geschossen (Daten im `UMilStructureDefinition`, aus Vorlagen erzeugt).
- **Bewegung im Gebäude:** eigener Raumgraph (Räume = Knoten, Türen/Treppen = Kanten) statt mehrstöckigem Navmesh; Soldaten laufen über den Graphen zu ihrem Platz (sichtbar an Fenstern vorbei, Treppen als Höhenrampe); Außen-Navmesh bis zur Eingangstür wie bisher.
- **Räumen Raum für Raum:** Angreifer stellen sich an der Tür auf, Handgranate in den Raum, Eindringen, Nahkampf je Raum; Verteidiger halten Räume (Treppe als Engstelle, Verteidigervorteil).
- **Sicht und Schuss durch Öffnungen:** Fenster und Türen als Lücken in der Wandkollision (heute geschlossene Quader mit Marken); Innenleben verdeckt von außen, außer durch Öffnungen.
- **Darstellung:** Wände aus Modulen (Wandstück, Fensterstück, Türstück), Geschossdecken; beim Hineinzoomen Dach/obere Geschosse ausblenden (Schnittansicht) – sonst sieht man drinnen nichts.

## 4. Brand

- Auslöser: Sprenggeschosse, Tankstelle, Brandmittel (später); Wahrscheinlichkeit je Material (Holz/Scheune hoch, Beton niedrig).
- Ausbreitung im Gebäude (Raum → Raum) und auf Nachbargebäude im Wind (Wind aus dem Szenario, Kapitel Z); Rauch als Sichtsperre (vorhandene Nebelwolken).
- Wirkung: Besatzung erleidet Schaden bzw. verlässt das Gebäude, Gebäude brennt nach Zeit aus (Trümmer).
- Darstellung: Platzhalter-Flammenquader und Rauchwolke.

## 5. Neue Typen

- **Gebäude:** Schule/Rathaus (großer Grundriss), Bahnhof mit Gleisen, Plattenbau (5–8 Geschosse), Kirche mit begehbarem Turm (Beobachtungsposten), Bunker/Schutzraum, Hangar, Silo/Wasserturm (Beobachtung), Gewächshaus (keine Deckung), Ruinen (vorbeschädigt).
- **Gelände und Infrastruktur:** Bahndamm (Deckung, Fahrzeugsperre mit Übergängen), Graben/Bach (Fahrzeuge langsam), Böschung, Hochspannungsmast, Strommast, Feldweg, Allee, Steinhaufen, Holzstapel, Fahrzeugwracks (Deckung), Kontrollpunkt (Schranke, Sandsäcke).
- **Gewässer:** Fluss als echtes Hindernis (Infanterie nur über Furten, Brücken oder schwimmend langsam; Fahrzeuge nur schwimmfähige), Furten als Bauwerk, Fähre (später).

## 6. Straßen und Wege

- **Straßennetz** als Linienzüge (Spline bzw. Punktliste) mit Klasse (Autobahn, Landstraße, Ortsstraße, Feldweg) statt einzelner Untergrund-Quader.
- **Pfadplanung mit Vorzug:** Navmesh-Flächenkosten (Straße günstig, Gelände teurer, Wald/Schlamm teuer) je Agent; Fahrzeugkolonnen bleiben auf der Straße.
- **Brücken mit Traglast in der Planung:** zu schwere Fahrzeuge planen um (Navmesh-Fläche „Brücke ≤ x t“ je Gewichtsklasse bzw. Filter), statt davor zu halten.
- **Enge Gassen:** Breite je Straßenabschnitt; zu breite Fahrzeuge gesperrt.

## 7. Modulare Gebäude und Ortschaften

- **Gebäudegenerator:** Gebäude aus Parametern (Grundfläche, Geschosse, Dachform, Material, Fensterraster, Eingänge) – erzeugt Grundriss, Plätze, Wände und Darstellung; die zehn bisherigen Typen werden zu Vorgaben dieses Generators.
- **Ortschaftsbausteine 2.0:** Bausteine entlang eines Straßenstücks (Reihe, Kreuzung, Platz, Hof, Industriegebiet, Plattenbausiedlung), anschließbar an das Straßennetz; Grundlage für die Weltgenerierung.

## 8. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| H2-M1 Straßennetz und Pfadkosten | Straßen als Linienzüge, Navmesh-Flächenkosten, Brücken-Traglast in der Pfadplanung, enge Gassen | Test: Kolonne bleibt auf der Straße, schwerer Panzer plant um |
| H2-M2 Gewässer als Hindernis | Fluss sperrt Infanterie außer Furt/Brücke, Schwimmen langsam, Furten | Test: Gruppe nimmt die Furt |
| H2-M3 Gebäudegenerator | Parameter → Grundriss, Plätze, Wände mit Öffnungen, Module; bisherige Typen als Vorgaben | Test: Generator erzeugt gültige Grundrisse |
| H2-M4 Begehbare Gebäude | Raumgraph, Laufen zu Plätzen, Schnittansicht | PIE: Gruppe läuft hinein, Treppe hinauf |
| H2-M5 Räumen Raum für Raum | Türaufstellung, Handgranate je Raum, Nahkampf je Raum, Treppe als Engstelle | PIE: Räumen dauert je Raum |
| H2-M6 Brand | Entzündung, Ausbreitung im Wind, Rauch, Ausbrennen | Test: Scheune brennt ab, Nachbar fängt Feuer |
| H2-M7 Neue Typen | Gebäude und Gelände aus §5 | Test: Katalog vollständig |
| H2-M8 Abschluss | Ortschaftsbausteine 2.0, Lastfall Urban2 (begehbare Gebäude), Übungskarte, Doku | Tag `structures2` |

## 9. Offene Entscheidungen

1. **Begehbare Gebäude** über eigenen Raumgraphen (Vorschlag) statt mehrstöckigem Navmesh – ja?
2. **Brand** aufnehmen – ja?
3. **Gewässer als echtes Hindernis** für Infanterie (Vorschlag: ja, mit Furten und langsamem Schwimmen)?
4. **Straßenvorzug über Navmesh-Flächenkosten** (Vorschlag) – ja?
5. **Reihenfolge:** Straßen/Gewässer zuerst (für die Weltgenerierung wichtig), dann Gebäude (Vorschlag) – oder Gebäude zuerst?
