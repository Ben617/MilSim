# Konzept: Fotorealistische Modelle bauen (Kapitel FM)

Stand: 2026-11-12 – **freigegeben 2026-11-12** (Entscheidungen in §9). Baut auf `docs/CONCEPT_CONTENT.md` §5 auf (Austauschpunkt
GR-M1, Platzhalter 2.0, Grafik-Lastfall GR-M4, Einstellungen GR-M11, Lizenzregister GR-M12) und auf den
Entscheidungen vom 2026-11-05: **Stilziel Fotorealismus über lange Zeit**, Herkunft **frei, sonst selbst
erstellt**, **Veröffentlichung geplant**, Mindestziel mittlere Grafikkarte.

---

## 1. Die eigentliche Frage

Fotorealistische **Natur, Werkstoffe und Gebäudeteile** sind gelöst: Es gibt sie frei (CC0) und gescannt, und der
Austauschpunkt nimmt sie auf. Offen sind **Fahrzeuge und Soldaten**, denn die gibt es frei nicht. Dieses Konzept
beantwortet: **Wie entstehen sie mit vertretbarem Aufwand, in einheitlichem Stil, rechtlich sauber und so, dass
5 000 Soldaten und 500 Fahrzeuge im Bild bleiben?**

Die Antwort beruht auf vier Einsichten.

1. **Fotorealismus entsteht in einem RTS vor allem aus Licht, Werkstoff und Proportion, nicht aus Dreiecken.** Die
   Spielkamera steht meist 50–300 m vom Geschehen. Aus dieser Entfernung entscheiden über „echt“ oder „Spielzeug“:
   - richtige Maße und Proportionen,
   - der Werkstoff: Lack mit Abrieb, Staub, Schlamm, Rost, Ruß,
   - die Einbindung in die Szene: Lumen, Schatten, Atmosphäre, Belichtung, Farbbild,
   - Bewegung: Federung, Ketten, Rückstoß, Staubfahne.

   Feine Geometrie zählt erst unter 50 m. Daraus folgt die Arbeitsregel **„fotoreal aus Spielabstand zuerst, aus
   der Nähe später“**.
2. **Ein Werkstoffsystem trägt jedes Modell, auch die Platzhalter.** Ein Vorlagenmaterial mit Tarnmuster,
   Kantenabrieb, Schmutz nach Höhe und Untergrund sowie Brand- und Schadensstufen wird einmal gebaut. Danach macht
   es jedes Fahrzeug glaubwürdiger, selbst den heutigen Platzhalter aus Rumpf, Turm und Rohr. Das ist Code- und
   Materialarbeit, also der Teil, den ich übernehmen kann.
3. **Fahrzeuge bestehen zu einem großen Teil aus wiederkehrenden Teilen.** Laufrollen, Kettenglieder, Räder,
   Luken, Winkelspiegel, Nebelwerfer, MG-Lafetten und Staukästen kommen immer wieder vor. Ein **Teilebaukasten**
   senkt den Aufwand je Fahrzeug von „alles neu“ auf „Wanne und Turm neu, Rest zusammenstecken“.
4. **Für Menschen liefert die Engine Fotorealismus mit.** MetaHuman liegt in 5.7 bei
   (`Engine/Plugins/MetaHuman/MetaHumanCharacter`), ebenso das Backen von Bewegung in Texturen
   (`Engine/Plugins/Animation/AnimToTexture`). Anpassbare Figuren bietet Mutable (`Engine/Plugins/Mutable`),
   Kleidung als Asset ist noch experimentell (`Engine/Plugins/Experimental/ChaosOutfitAsset`). Bei Soldaten liegt
   die Arbeit also in Uniform, Ausrüstung, Bewegungen und Menge, nicht im Menschen selbst.

---

## 2. Betrachtungsstufen: wofür ein Modell gut sein muss

| Stufe | Abstand | Was es leisten muss | Technik |
|---|---|---|---|
| **Lage** | > 300 m | Silhouette, Farbe, Rolle erkennbar | Nanite bzw. Rückfallmodell, Werkstoff vereinfacht |
| **Gefecht** (Hauptstufe) | 50–300 m | Proportion, Lack, Abrieb, Schmutz, Bewegung, Mündungsfeuer | Nanite, volles Vorlagenmaterial, Ketten- und Radbewegung |
| **Nähe** | < 50 m (Zoom, Filmkamera) | Schrauben, Kanten, Gurte, Gesichter | Detailgeometrie, Abziehbilder, MetaHuman nah |

**Abnahme eines Modells** heißt: Es besteht in der Stufe **Gefecht** neben einer Fotovorlage (siehe FM-0). Die
Stufe Nähe ist ausdrücklich Kür und kann je Modell später folgen.

---

## 3. Fahrzeuge

### 3.1 Drei Wege zum Modell, und welcher wofür

| Weg | Ergebnis | Aufwand je Fahrzeug (Schätzung) | Wer | Einsatz |
|---|---|---|---|---|
| **A. Hartflächenmodell in Blender** nach Maßen und Fotos | sauber, leicht, gut zu teilen (Turm, Rohr, Luken) | 40–120 h ohne Baukasten, **15–40 h mit Baukasten** | Benutzer (oder ein Mitwirkender) | Standardweg für alle Fahrzeuge |
| **B. Fotogrammetrie** eines Museumsfahrzeugs (viele Fotos → Netz und Textur) | echte Oberfläche, echte Abnutzung | Aufnahme 1 Tag, Aufbereitung 20–40 h | Benutzer fotografiert, Aufbereitung gemeinsam | Texturvorlage und Abnutzungsbild; selten das ganze Modell, weil Museumsstücke ältere Stände sind und das Netz aufwendig neu aufgebaut werden muss |
| **C. Parametrischer Grundkörper** per Blender-Skript aus der Maßtabelle | richtige Proportionen sofort, Detail fehlt | Minuten je Fahrzeug, Skript einmalig | ich | Vorstufe für A (Maßstab, Ursprung, Sockets stimmen von Anfang an) und bessere Platzhalter |

**Empfehlung:** C als Grundlage, A als Hauptweg, B für Werkstoff und Abnutzung. Bilderzeugung „Text/Bild zu 3D“
nur für kleine Ausrüstungsteile und nur mit geklärter Lizenz. Für Wannen und Türme reicht sie heute nicht, und die
Rechte an solchen Ergebnissen sind ungeklärt.

**Berichtigung 2026-11-12:** Blender ist auf diesem Rechner **nicht** lauffähig installiert. Unter
`C:\Program Files\Blender Foundation\Blender 4.2` liegen nur Reste (`python`, `scripts`), ein `blender.exe` gibt es
weder dort noch auf den Laufwerken oder in der Registry. Die frühere Aussage „Blender 4.2 ist installiert“ beruhte
nur auf dem Ordnernamen. Darum entstehen die Grundkörper (Weg C) in Unreal selbst (`MilSim::BaseBody`,
`UMilModelEditorLibrary`, FM-2). Für die Handarbeit (Weg A) braucht der Benutzer ein installiertes Blender; der
Einleseweg (FBX mit Knoten `SOCKET_<Name>`) und die Prüfung stehen bereit. Die Formarbeit, also Kanten, Schrägen
und das Aussehen der einzelnen Typen, bleibt Handarbeit.

**Nachtrag 2026-11-12:** Der Benutzer hat Blender 4.2.23 LTS installiert (`D:\blender.exe`). Das Pilotmodell Boxer
entsteht seitdem per Blender-Skript (`Scripts/Blender/build_boxer.py`) - ein Weg zwischen B und C: Formarbeit als
Programm aus Baukastenteilen, mit Fasen, Abwicklung, Backen und FBX-Ausgabe samt Sockets. Ob die Qualität für die
übrigen Fahrzeuge reicht, entscheidet der Benutzer am Entscheidungspunkt von FM-3.

### 3.2 Der Teilebaukasten (einmal bauen, überall verwenden)

| Gruppe | Teile |
|---|---|
| Fahrwerk | Laufrolle (3 Größen), Stützrolle, Treibrad, Leitrad, Kettenglied (2 Bauarten) als Kachel, Rad 8×8/6×6/4×4, Achsaufhängung |
| Aufbau | Luke rund und eckig (offen/zu), Winkelspiegel, Optikkopf, Nebelwurfbecher (Gruppe), Abschleppöse, Scheinwerfer, Rücklicht, Antenne |
| Bewaffnung | MG-Lafette, Waffenstation (fernbedient), Rohrmündung je Kaliber, Rauchabsauger |
| Stauraum | Staukasten, Kanister, Tarnnetz gerollt, Seil, Spaten, Rucksäcke |

Jedes Teil hat einen genormten Ursprung, Sockets und dieselbe Texeldichte. Das Vorlagenmaterial (§3.3) gibt allen
Teilen denselben Lack.

### 3.3 Das Werkstoffsystem (Kern der Fotorealistik aus Spielabstand)

Ein Vorlagenmaterial `M_MilVehicle` (mit Material-Ebenen bzw. Substrate, je nach Messergebnis). Die Ebenen von unten
nach oben:

1. **Grundlack** mit Tarnmuster als kachelnde Maske, je Nation eine Farbtabelle aus `UMilNationDefinition` (die
   Nationsfarben gibt es seit E-M2). Muster werden **selbst erzeugt** und sind keinem Originalmuster nachgebildet
   (siehe §6).
2. **Abrieb an Kanten** aus einer gebackenen Krümmungskarte (Curvature), Metall darunter.
3. **Staub und Schlamm** nach Höhe am Fahrzeug und aus der Simulation: Das Fahrzeug weiß, auf welchem Untergrund
   es fährt (`FMilSurfaceFactors`, Oberflächenkarte). Ein Wert „Verschmutzung“ steigt im Schlamm und auf Feldwegen
   und sinkt auf Straßen. Das ist reine Darstellung und ändert die Simulation nicht (Regel aus §5.9).
4. **Schaden und Brand** aus dem vorhandenen Zustand (Zonen, Brand, ausgebrannt): Ruß, verbrannter Lack,
   Schadstellen als Abziehbilder.
5. **Nässe** aus dem Wetter (UT-M4): dunkler und glänzender.

Diese Ebenen gelten **zuerst für die heutigen Platzhalter**. Damit wird der Weg geprüft, bevor das erste echte
Modell existiert (FM-1).

### 3.4 Technische Vorgaben je Fahrzeug (ersetzt die Platzhalterzahlen in CONCEPT_CONTENT §5.3)

| Punkt | Vorgabe |
|---|---|
| Teile | Wanne, Turm, Rohr (je Station), Luken getrennt; Ketten als eigenes Netz mit bewegtem Material; Räder einzeln |
| Nanite | an für Wanne, Turm, Rohr, Räder; **Rückfallmodell** ≤ 25 000 Dreiecke für die Stufe „niedrig“ |
| Texeldichte | 1 024 px/m (Gefecht); Teilebaukasten gemeinsam in einem Atlas; Virtual Texturing für Streaming |
| Werkstoffe | höchstens zwei Slots (Lack, Glas/Optik); keine eingebackene Beleuchtung |
| Sockets | `Turret`, `Gun_<Station>`, `Muzzle_<Station>`, `Hatch_<n>`, `Exhaust`, `Seat_<n>`, `Smoke_<n>`; Zahl und Reihenfolge der Stationen wie in der Definition (wird beim Einlesen geprüft) |
| Ursprung | Bodenmitte, X nach vorn, 1 Einheit = 1 cm, Maße aus der CSV (`length_m`, `width_m`, `height_m`) |
| Kollision | einfache Formen (die Simulation nutzt ohnehin ihre eigenen Körper) |
| Zustände | intakt, beschädigt (Abziehbilder, Teile fehlen), ausgebrannt (eigener Werkstoffzustand, gleiches Netz) |

---

## 4. Soldaten

### 4.1 Aufbau einer Figur

| Schicht | Herkunft | Bemerkung |
|---|---|---|
| Körper und Gesicht | **MetaHuman** (in der Engine) | 8–12 Grundfiguren je Nation für Abwechslung; Lizenz gilt für Unreal-Projekte und ist vor der Veröffentlichung zu prüfen und einzutragen |
| Uniform | selbst: ein Schnitt, je Nation ein Tarnmuster | als Kleidung am MetaHuman-Skelett; Variation über **Mutable** (Ärmel auf/zu, Knieschoner, Handschuhe) |
| Ausrüstung | selbst, Hartfläche: Helm, Schutzweste, Tragesystem, Rucksack | starr an Sockets; je Nation ein Satz, passend zu E-M5 |
| Waffe | selbst, Hartfläche: G36, M4A1, AK-74M, MG, Panzerabwehr | aus dem Teilebaukasten-Gedanken: Lauf, Optik, Magazin als Teile |
| Bewegungen | frei (Lizenz je Paket prüfen) plus eigene Aufnahmen | Liste aus §5.3: Stehen, Knien, Liegen, Gehen, Laufen, Schießen, Nachladen, Treffer, Tod; Militärisches (Anschlag liegend, Kriechen) fehlt in freien Paketen meist |

### 4.2 Die Menge: drei Darstellungsstufen (aufbauend auf P3-M3)

| Stufe | Figuren | Darstellung |
|---|---|---|
| **Nah** | einige Dutzend (Regler aus GR-M11) | MetaHuman mit voller Animation; Gesicht nur in der Filmkamera |
| **Mittel** | Hunderte | vereinfachter Körper (MetaHuman in niedriger Stufe) als Skeletal Mesh mit geteilter Animation |
| **Fern** | Tausende | **AnimToTexture**: Bewegung in Texturen gebacken, Zeichnen über dieselben `InstancedStaticMeshComponent` wie heute; Kosten = Instanzzahl |

Die Übergänge stehen an den Abständen, die heute schon die Darstellungsstufen schalten. Was es kostet, misst
`MilSimPerf.Graphics` je Stufe, bevor mehr als eine Figur gebaut wird (FM-6a).

---

## 5. Bild und Szene: was ohne ein einziges Modell schon wirkt

Ein großer Teil des fotorealistischen Eindrucks kommt aus der Szene. Daran kann sofort gearbeitet werden, und es
hebt auch Platzhalter:

- Belichtung und Farbbild: feste physikalische Belichtung statt Automatik, Filmkurve, leichte Farbkorrektur je
  Tageszeit und Wetter (UT-M4 liefert beides).
- Himmel und Atmosphäre: Sky Atmosphere, Volumetric Clouds, Höhennebel mit Entfernungsdunst. Dunst ist im RTS der
  wichtigste Tiefenhinweis.
- Gelände: Landschaftsmaterial mit CC0-Werkstoffen (Erde, Gras, Schotter, Asphalt, Schnee), Übergänge aus der
  Landnutzung, Spurrillen als Abziehbilder.
- Effekte: Staubfahne hinter Fahrzeugen nach Untergrund, Mündungsfeuer, Einschlagsstaub, Rauch (Niagara mit
  Stückzahlbudget).

---

## 6. Rechtliches (Vorgaben, keine Rechtsberatung)

- **Vorlagen:** Fotos und Zeichnungen dienen nur als Vorlage und werden **nicht** in Texturen übernommen.
  - Bilder von US-Bundesbehörden (z. B. DVIDS) sind in der Regel gemeinfrei und als Vorlage besonders gut
    geeignet.
  - Bilder der Bundeswehr und der Hersteller sind geschützt und werden nur zum Ansehen genutzt.
- **Formen realer Fahrzeuge:** In Spielen üblich, aber nicht risikofrei (Marken und Ausstattungsschutz; es gab
  Rechtsstreite um nachgebildete Fahrzeuge). Wie bisher bleiben Hoheitszeichen, Wappen, Herstellerlogos und
  Markennamen auf den Modellen weg. **Vor einer Veröffentlichung braucht es eine rechtliche Prüfung.**
- **Tarnmuster:** Einige Muster sind geschützt bzw. lizenzpflichtig (z. B. markenrechtlich geschützte
  Handelsmuster). Darum werden **eigene, prozedural erzeugte Muster** verwendet, die einer Gattung ähneln
  (Fleckenmuster, Digitalmuster, Dreifarbanstrich), ohne ein Original nachzubilden.
- **Freie Inhalte:**
  - CC0-Quellen für Werkstoffe und Himmel (z. B. Poly Haven, ambientCG) sind unproblematisch.
  - Bei Bibliotheken aus dem Fab-Angebot gilt die Lizenz je Inhalt; sie wird geprüft und eingetragen, nicht
    angenommen.
  - MetaHuman und Bewegungspakete werden vor dem Einbau mit ihrer Lizenz in `CREDITS.md` eingetragen (GR-M12).
- **Fotogrammetrie im Museum:** Erlaubnis des Hauses einholen. Das Netz ist dann eigenes Werk, das fotografierte
  Objekt aber nicht frei von Rechten Dritter.

---

## 7. Arbeitsteilung

| Ich (Claude) | Benutzer |
|---|---|
| Werkstoffsystem `M_MilVehicle` und Schmutz/Schaden aus der Simulation | Formarbeit in Blender (Wanne, Turm, Waffen, Ausrüstung) |
| Blender-Skripte: Grundkörper aus Maßen, Baukasten einsetzen, Sockets, Backen, Export | Fotos und Vorlagen, ggf. Museumsaufnahmen |
| Einlese-Prüfung (Maße, Ursprung, Sockets je Definition, Texeldichte, Nanite, Rückfallmodell, Lizenz eingetragen) | Lizenzentscheidungen, Auswahl freier Pakete |
| Szene und Licht (Belichtung, Atmosphäre, Gelände, Effekte), Messung je Stufe | Sichturteil: „sieht echt aus“ ist dein Urteil |
| Zuordnung über `DA_Visual_*`, Zustände, Bewegung von Ketten, Rädern, Turm und Rohr | Bewegungsaufnahmen, falls gewünscht |

---

## 8. Meilensteine (Kapitel FM, Vorschlag)

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| **FM-0** ✓ | **Abnahmekarte und Bildaufbau:** Karte „Fotostudio“ mit fester Kamera in Spielabstand, Tageslicht/Dämmerung/Regen, Fotovorlage daneben; Belichtung, Atmosphäre, Dunst, Farbbild | Bildvergleich, Lastfall Graphics unverändert in Budget |
| **FM-1** ✓ | **Werkstoffsystem** `M_MilVehicle` auf den Platzhaltern: Tarnung je Nation, Abrieb, Schmutz aus dem Untergrund, Nässe, Schaden/Brand | Test „Verschmutzung steigt im Schlamm, Simulation unverändert“; Sichttest |
| **FM-2** ✓ | **Werkzeugkette:** Grundkörper aus Maßen (in Unreal statt Blender, siehe §3.1), Sockets, Einlese-Prüfung mit Bericht, Socket-Abgleich mit der Definition, FBX-Rundlauf | Grundkörper aller 15 E-M4-Fahrzeuge erzeugt und geprüft |

**Umsetzung FM-0 bis FM-2 (2026-11-12):** Einzelheiten in `docs/STATUS.md` (Abschnitt „Kapitel FM“). Abweichungen
vom Plan:
- **Kein Backen:** Ohne Blender gibt es keine Krümmungs- und Verdeckungskarten. Der Kantenabrieb der Platzhalter
  wird aus der Lage im Grundkörper geschätzt; echte Modelle bringen die Karte beim Einlesen mit (FM-3).
- **Modellmaße getrennt:** Die Maße stehen in `Data/Art/Vehicles/models.csv` statt in `vehicles.csv`, weil
  diese Spalten in der Simulation die Trefferflächen bestimmen. Sie sind ungeprüft und vor einer Veröffentlichung
  zu belegen.
- **Wolkenbedeckung** wird gerechnet, aber noch nicht an die Wolken gegeben.
| **FM-3** (umgesetzt bis auf den Entscheidungspunkt) | **Pilotfahrzeug** vollständig (Vorschlag: **GTK Boxer** – Räder statt Ketten, klare Flächen; danach Kampfpanzer) | Aufwand in Stunden festhalten, Messung 500× im Bild, **Entscheidungspunkt** für den Rest |
| **FM-4** ✓ | **Teilebaukasten** Fahrwerk, Aufbau, Bewaffnung, Stauraum | jedes Teil einzeln geprüft (Ursprung, Sockets, Texeldichte) |
| **FM-5** ✓ | **Fahrzeugreihe** nach Familien: Kampfpanzer, Schützenpanzer, Radfahrzeuge, Haubitzen, Hubschrauber | je Familie Sichttest und Messung |
| **FM-6a** | **Soldat Messmuster:** ein MetaHuman mit Uniform und Waffe in drei Stufen, AnimToTexture für fern | Lastfall 5 000 Soldaten je Grafikstufe; **Entscheidungspunkt** Zahl „nah“ |
| **FM-6b** | Soldaten je Nation: Grundfiguren, Uniform, Ausrüstung, Waffen, Variation | Sichttest, Messung |
| **FM-7** | Effekte und Zustände (Niagara: Mündungsfeuer, Einschlag, Staubfahne, Brand; Fahrzeug ausgebrannt) | Stückzahlbudget, Lastfall |

**Reihenfolge und Begründung:**
- FM-0 und FM-1 heben sofort das ganze Bild, ohne dass ein Modell existiert.
- FM-2 macht jedes spätere Modell billiger.
- FM-3 sagt ehrlich, wie lange ein Fahrzeug dauert, bevor fünfzehn geplant werden.
- Soldaten kommen zuletzt: Sie sind am zahlreichsten und am teuersten (wie in CONCEPT_CONTENT §5.7 entschieden).

---

## 9. Entscheidungen (Benutzer, 2026-11-12)

1. **Freigabe des Kapitels** und der Reihenfolge FM-0 → FM-7: **freigegeben.**
2. **Wer modelliert?** **Noch offen.** Bis dahin gilt: zuerst FM-0, FM-1 und FM-2 (ohne fremde Modellarbeit);
   die Modellfrage wird spätestens vor FM-3 entschieden.
3. **Pilotfahrzeug:** **GTK Boxer.**
4. **Fotogrammetrie** (aus vielen Fotos ein 3D-Modell mit echter Oberfläche errechnen): **noch offen**, nach
   Erläuterung erneut gefragt. Für FM-0 bis FM-2 nicht nötig.
5. **Tarnmuster:** **eigene, nur gattungsähnliche Muster** – einverstanden.
