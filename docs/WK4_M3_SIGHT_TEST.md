# WK4-M3 Sichttest – Beziehungen und Spannungen

Stand: 2026-11-03. Der Test prüft ausschließlich Darstellung und Bedienfluss; Build und Automation decken die
fachlichen Übergangs-, Berechtigungs-, Revisions- und Persistenzregeln ab.

## Vorbereitung

1. Projekt im Unreal Editor öffnen und `L_MainMenu` starten.
2. Im Hauptmenü `Weltkarte` wählen.
3. Prüfen, dass die Statuszeile `WK4-M3` und 66 fiktive Beziehungen nennt.

## Beziehungsmatrix

1. Links unter `POLITIK` muss für die ausgewählte Übungsseite die Beziehungsmatrix mit elf Gegenakteuren stehen.
2. Der Eintrag `DE` zeigt die ausdrücklich fiktive Übungslage `Konflikt / Vorsichtig`, bekannte Werte für
   Vertrauen (`V`), Spannung (`S`) und Bedrohung (`B`) sowie Revision 2; die übrigen Ausgangslagen bleiben
   neutral und ihre Werte unbekannt.
3. `Akteur wechseln`, eine Region und eine Formation auswählen. Politik- und Militärbereich müssen jeweils
   denselben Akteur übernehmen.

## Kartenoverlays

1. Mit ausgewählter Übungsseite Blau rechts `Beziehungen` einschalten. Andere Staatsregionen erhalten Konturen
   aus ihrer Haltung; Deutschland ist wegen der fiktiven Konfliktlage orange hervorgehoben.
2. `Spannung` einschalten. Deutschland erhält entsprechend dem bekannten Wert 0,75 eine kräftige Warnkontur;
   unbekannte Werte erscheinen neutral grau und werden nicht als Nullspannung ausgegeben.
3. Beide Schalter mehrfach aus- und einschalten. Matrix, Revision, Zeit und Verwaltungsgrenzen dürfen sich nicht
   ändern.
4. Kontrollieren, dass keine Hexfelder oder neuen politischen Polygone entstehen. Umstrittene Grenzen, Ansprüche,
   Kontrolle und Fronten bleiben unabhängige Overlays.

## Abnahmekriterium

Der Sichttest ist bestanden, wenn Matrix und beide Kartenoverlays dieselbe ausgewählte Akteursperspektive zeigen,
unbekannte Werte sichtbar unbekannt bleiben und reine Overlaybedienung keinerlei Session- oder Grenzänderung
auslöst.
