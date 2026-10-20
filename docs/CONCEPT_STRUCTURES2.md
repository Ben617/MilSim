# CONCEPT_STRUCTURES2.md – Kapitel H2: Strukturen weiterentwickeln (Gebäude, Ortschaften, Gelände)

Stand: 2026-10-20. **Abgeschlossen** (H2-M1 … H2-M8, Tag `structures2`, Ergebnis §10). **Freigegeben** (Benutzer 2026-10-19: „Implementiere danach Strukturen weiter“) mit den Vorschlägen in §9: Raumgraph für begehbare Gebäude, Brand, Gewässer als Hindernis, Straßenvorzug über Navmesh-Kosten, Straßen/Gewässer vor Gebäuden. Auftrag des Benutzers (2026-10-19): „Strukturen, wie Gebäude“ – als dritter Schritt nach Menü-Konzept und Einheitenvorlagen. Baut auf Kapitel H (`docs/CONCEPT_STRUCTURES.md`, Tag `structures`) auf und schließt dessen bekannte Einschränkungen (§14 dort). Die Bausteine werden vom Weltbau und der Weltgenerierung (`docs/CONCEPT_WORLD.md`) genutzt.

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

## 9. Entscheidungen (alle mit den Vorschlägen freigegeben)

1. **Begehbare Gebäude** über eigenen Raumgraphen (Vorschlag) statt mehrstöckigem Navmesh – ja?
2. **Brand** aufnehmen – ja?
3. **Gewässer als echtes Hindernis** für Infanterie (Vorschlag: ja, mit Furten und langsamem Schwimmen)?
4. **Straßenvorzug über Navmesh-Flächenkosten** (Vorschlag) – ja?
5. **Reihenfolge:** Straßen/Gewässer zuerst (für die Weltgenerierung wichtig), dann Gebäude (Vorschlag) – oder Gebäude zuerst?

## 10. Ergebnis (Abschluss H2-M8, 2026-10-20)

| Meilenstein | Umgesetzt |
|---|---|
| H2-M1 Straßennetz und Pfadkosten | `AMilRoadActor` (Linienzug, Klasse Fernstraße/Landstraße/Ortsstraße/Feldweg, Breite; Navmesh-Fläche `UMilNavArea_Road`, Untergrund Straße); `UMilNavFilter_Vehicle` (Gelände kostet 3, Straße 1, Heuristik 2) – **nur auf Karten mit Straßen** (`UMilVehicleMovementSubsystem::GetPathFilter`), sonst genau wie vorher; Teilweg am Ufer bzw. Weg durch Wasser → günstigste tragfähige Brücke (Kolonne nach schwerstem Fahrzeug); Landfahrzeuge halten nur, wenn die Strecke zum nächsten Wegpunkt durch Wasser ohne tragfähige Brücke führt |
| H2-M2 Gewässer als Hindernis | Furt (`bFord`, `DA_Terrain_Ford`, jede Last, Fahrzeuge langsam); gemeinsamer Querungsplaner `UMilEngineeringSubsystem::PlanViaCrossing` (Brücke/Furt) für Fahrzeuge und Infanterie; Infanterieweg endet am Ufer → Brücke/Furt oder **Schwimmen** (Strecke im Wasser mit 1/Faktor gewichtet; `InfantrySwimSpeedFactor` 0,25, `InfantryFordSpeedFactor` 0,6) |
| H2-M3 Gebäudegenerator | `FMilBuildingParams`/`FMilBuildingLayout` (MilSimCore): Raumraster je Geschoss, Türen, Treppenhaus (auch aufs Dach), Fenster-/Türöffnungen, Plätze; `Validate` (Deckung des Grundrisses, Erreichbarkeit, Treppenhaus, Öffnungen), `FindRoomPath`; `UMilStructureDefinition::Generator/GetLayout/ApplyGeneratedSlots`; Vorgaben für die zehn vorhandenen Gebäude |
| H2-M4 Begehbare Gebäude | Besetzer laufen vom Eingang über Türen und Treppen (Rampe) zu ihrem Platz (`UpdateIndoorWalkers` je Schritt, 1,5 m/s); Schnittansicht beim Hineinzoomen (`AMilRtsCameraPawn::CutawayArmLength` 40 m: Würfel aus, Grundriss des Erdgeschosses als niedrige Wände) |
| H2-M5 Räumen Raum für Raum | Raumfolge per Breitensuche vom Eingang, Türaufstellung, je Raum Handgranaten (höchstens zwei) und Nahkampfrunden, leerer Raum 1 s, Treppe nach oben als Engstelle (zwei Angreifer, Verteidigerfaktor 2,5); Gebäude ohne Grundriss wie bisher geschossweise |
| H2-M6 Brand | `Flammability` je Typ (Scheune 0,7 … Hochhaus 0,03); Entzündung durch Sprengtreffer, Wachstum, Schaden an Gebäude und Besatzung, Räumen ab 30 %, Ausbreitung nach Abstand und Wind, Rauchwolken (Sichtsperre), Ausbrennen zu Trümmern; Flammenquader als Platzhalter |
| H2-M7 Neue Typen | 9 Gebäude aus dem Generator (Schule/Rathaus, Bahnhof, Plattenbau 6 Geschosse, Kirchturm, Schutzraum, Hangar, Silo/Wasserturm, Gewächshaus ohne Deckung, Ruine vorbeschädigt über `InitialHealthFraction`), 10 Gelände-/Infrastrukturtypen (Bahndamm, Graben/Bach, Böschung, Hochspannungs-/Strommast, Allee, Stein-/Holzhaufen, Fahrzeugwrack, Kontrollpunkt); Feldweg = Straßenklasse Track |
| H2-M8 Abschluss | Ortschaftsbausteine 2.0 (Straßenstreifen werden Straßen des Straßennetzes; neu: Marktplatz, Plattenbausiedlung, Bahnhof, Ortseingang mit Kontrollpunkt), Lastfall **Urban2** (begehbare Gebäude, Räumen Raum für Raum), Übungskarte `L_Structures2_Test` |

**Messung:** Alle gemessenen Lastfälle mit 5 000 Soldaten bestanden (`Result={Success}` geprüft; Mittel / p99 in ms): Urban2 **4,47 / 8,19** (neu, Ziel ≤ 8 / ≤ 12); Urban 3,53 / 5,63, Assault 3,71 / 6,04, Brigade 5,72 / 9,94, Mech 7,28 / 11,70, Mech2 7,04 / 11,75, Armor 7,14 / 11,28, Supply 5,89 / 10,13.

**Bekannte Einschränkungen:** enge Gassen sperren breite Fahrzeuge nur über den Navmesh-Agentenradius (keine Breite je Straßenabschnitt); Straßenvorzug mit gröberer Heuristik (Wege auf Straßenkarten nicht immer kürzest); Grundrisse als Raster (keine Flure, Treppenhaus immer hinten links), Öffnungen nur als Daten – Sicht und Schuss gehen weiter über die Fensterplätze, die Würfel-Darstellung bleibt; Laufwege im Gebäude ohne Kollision untereinander; Schnittansicht zeigt nur das Erdgeschoss und blendet versteckte Besatzung nicht ein; Brand ohne Löschen, Brandmittel und Raum-zu-Raum-Ausbreitung im Gebäude; Ruinen ohne eigene Darstellung außer der Schadensstufe; Fähre und schwimmfähige Fahrzeuge (Kapitel B) offen.
