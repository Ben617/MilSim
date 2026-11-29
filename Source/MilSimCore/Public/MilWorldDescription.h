#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilSupply.h"
#include "MilWorldDescription.generated.h"

// Weltbeschreibung (Kapitel W, W-M1): Eine Karte als reine Daten - Hoehenfeld, Flaechenkarte (Untergrund je Zelle),
// Strassen, Bauwerke und Spielinformation (Aufstellungsraeume, Ziele). Hand gebaute und spaeter generierte Karten
// (W-M5 ff.) benutzen dieselbe Beschreibung; der Weltbauer (UMilWorldSubsystem, MilSimGame) macht daraus eine
// spielbare Karte. Dieses Modul bleibt ohne Welt testbar.
//
// Koordinaten: Die Welt liegt achsparallel um Center (Weltkoordinaten, cm). "Lokal" heisst: Ursprung in der
// Suedwest-Ecke (kleinstes X/Y), in cm.

class UMilStructureDefinition;
class UMilSettlementBlock;

// Hoehenfeld: Stuetzstellen im festen Raster, Hoehen als 16 Bit zwischen MinHeight und MinHeight + HeightRange
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldHeightField
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "0"))
	int32 CountX = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "0"))
	int32 CountY = 0;

	// Abstand der Stuetzstellen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "1", Units = "Centimeters"))
	float CellSize = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (Units = "Centimeters"))
	float MinHeight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "1", Units = "Centimeters"))
	float HeightRange = 10000.f;

	// CountX * CountY Werte, Zeile fuer Zeile in Y
	UPROPERTY()
	TArray<uint16> Samples;

	bool IsValid() const { return CountX >= 2 && CountY >= 2 && Samples.Num() == CountX * CountY; }
	// Ausdehnung in cm (Abstand zwischen erster und letzter Stuetzstelle)
	FVector2D SizeCm() const { return FVector2D((CountX - 1) * CellSize, (CountY - 1) * CellSize); }
	// Hoehe einer Stuetzstelle in cm (geklemmt)
	float SampleAt(int32 X, int32 Y) const;
	void SetSample(int32 X, int32 Y, float Height);
	// Hoehe an einem lokalen Ort (bilinear, ausserhalb geklemmt)
	float HeightAtLocal(float LocalX, float LocalY) const;
	// Neigung des Gelaendes an einem lokalen Ort in Grad (0 = eben)
	float SlopeDegreesAtLocal(float LocalX, float LocalY) const;
	// Flaechennormale an einem lokalen Ort
	FVector NormalAtLocal(float LocalX, float LocalY) const;
};

// Flaechenkarte: Untergrund je Zelle (Index in Legend); ersetzt die Untergrund-Volumen der alten Karten
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldSurfaceMap
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "0"))
	int32 CountX = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "0"))
	int32 CountY = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "1", Units = "Centimeters"))
	float CellSize = 800.f;

	// Untergruende (MilSim.Surface.*); Index 0 gilt als Grundwert
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (Categories = "MilSim.Surface"))
	TArray<FGameplayTag> Legend;

	UPROPERTY()
	TArray<uint8> Cells;

	bool IsValid() const { return CountX > 0 && CountY > 0 && !Legend.IsEmpty() && Cells.Num() == CountX * CountY; }
	FVector2D SizeCm() const { return FVector2D(CountX * CellSize, CountY * CellSize); }
	FGameplayTag SurfaceAtLocal(float LocalX, float LocalY) const;
	void SetCell(int32 X, int32 Y, int32 LegendIndex);
};

// Strasse als Linienzug (wird zu AMilRoadActor, H2-M1)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldRoad
{
	GENERATED_BODY()

	// Punkte in Weltkoordinaten (X/Y); die Hoehe kommt aus dem Hoehenfeld
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FVector2D> Points;

	// 0 = Fernstrasse, 1 = Landstrasse, 2 = Ortsstrasse, 3 = Feldweg (wie EMilRoadClass)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "0", ClampMax = "3"))
	int32 RoadClass = 1;

	// 0 = Standardbreite der Klasse
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "0", Units = "Centimeters"))
	float Width = 0.f;
};

// Bauwerk (wird zu AMilStructureActor)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldStructure
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TSoftObjectPtr<UMilStructureDefinition> Definition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FVector2D Location = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	float Yaw = 0.f;
};

// Spielinformation: Aufstellungsraum einer Seite bzw. Ziel
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldZone
{
	GENERATED_BODY()

	// 0/1 = Aufstellungsraum der Seite, -1 = Ziel
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	int32 Side = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FVector2D Center = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FVector2D Extent = FVector2D(10000.f, 10000.f);

	// Drehung des Raums in Grad (Karteneditor); 0 = achsparallel, die Front zeigt dann zur Kartenmitte
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	float Yaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FText DisplayName;

	bool IsDeployment() const { return Side >= 0; }
};

// Depot (W-M10, Wunsch des Benutzers 2026-11-09): Nachschublager einer Seite mit Startbestand.
// Der Weltbauer macht daraus einen AMilDepotActor. Ohne das hatte ein im Karteneditor gebautes Gefecht
// keine Quelle fuer Baumaterial, Munition oder Kraftstoff ausser den Fahrzeugen der Kraeftewahl.
//
// Die Seite ist wie beim Aufstellungsraum eine Zahl (0/1), keine Fraktion: welche Fraktion eine Seite
// spielt, legt erst die Aufstellung fest.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldDepot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	int32 Side = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FVector2D Location = FVector2D::ZeroVector;

	// Ladebereich; aus ihm (plus Reichweite der Pioniere) wird auch Baumaterial entnommen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "100", Units = "Centimeters"))
	float Radius = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FMilInventoryItem> Stock;
};

// Kapitel KE (KE-M3): Befestigung als Teil der Karte, fertig gebaut beim Laden der Welt. Ein Punkt = einzelnes
// Bauwerk (Kampfstand, Bunker, Unterstand, Sperre) mit Drehung Yaw; zwei und mehr Punkte = Linie (Graben, Draht,
// Sandsackwand), gebaut wie UMilEngineeringSubsystem::PlaceFinishedLine. Die Front zeigt von der eigenen Seite weg,
// bFlip dreht sie um. Seite wie beim Depot: 0 Blau, 1 Rot, -1 neutral (keiner Fraktion zugeordnet).
// Eigene Liste statt eines erweiterten FMilWorldStructure: Gebaeude und Bruecken des Generators bleiben unberuehrt,
// und eine alte Karte (ohne diese Liste) laedt unveraendert - die Weltbeschreibung wird mit Feldnamen gespeichert.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldFortification
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TSoftObjectPtr<UMilStructureDefinition> Definition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FVector2D> Points;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	float Yaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	int32 Side = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	bool bFlip = false;

	// Spieltest 2026-11-16: Einzelbauwerk am Graben ueber den Graben bauen (Alt im Editor) statt hinein/davor/dahinter
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	bool bOver = false;

	bool IsLine() const { return Points.Num() >= 2; }
};

// Kapitel KE (KE-M3): Minenfeld als Teil der Karte (Rechteck, gedreht). Bekannt ist es wie im Spiel nur der Seite,
// die es gelegt hat.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldMinefield
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FVector2D Center = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (Units = "Centimeters"))
	FVector2D HalfExtent = FVector2D(2500.f, 1000.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	float Yaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	int32 Side = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (ClampMin = "1"))
	int32 Mines = 20;

	// Schuetzenminen statt Panzerminen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	bool bAntiPersonnel = false;
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilWorldDescription : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FText DisplayName;

	// Mittelpunkt der Karte in Weltkoordinaten
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FVector2D Center = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FMilWorldHeightField HeightField;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	FMilWorldSurfaceMap SurfaceMap;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FMilWorldRoad> Roads;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FMilWorldStructure> Structures;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FMilWorldZone> Zones;

	// Depots (W-M10)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FMilWorldDepot> Depots;

	// Vorbereitete Befestigungen und Minenfelder (KE-M3)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FMilWorldFortification> Fortifications;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TArray<FMilWorldMinefield> Minefields;

	// Grosse Karte (W-M3): Gelaende wird nur um die Einheiten herum als Netz mit Kollision aufgebaut, das Navmesh
	// entsteht nur um Navigations-Rufer (Invoker). Fuer kleine Karten aus (alles auf einmal).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Streaming")
	bool bStreamTerrain = false;

	// Umkreis um einen Interessenpunkt, in dem das Gelaende voll aufgeloest mit Kollision steht
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Streaming", meta = (ClampMin = "10000", Units = "Centimeters"))
	float NearRadius = 120000.f;

	// Umkreis, in dem das Gelaende grob (jede vierte Stuetzstelle, ohne Kollision) sichtbar bleibt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Streaming", meta = (ClampMin = "10000", Units = "Centimeters"))
	float FarRadius = 600000.f;

	// Radius, in dem Navmesh-Kacheln um einen Rufer erzeugt bzw. wieder verworfen werden
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World|Streaming", meta = (ClampMin = "5000", Units = "Centimeters"))
	float NavInvokerRadius = 60000.f;

	// Vorschaubild fuer das Menue (W-M4); wird vom Weltbau-Werkzeug erzeugt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World")
	TSoftObjectPtr<class UTexture2D> Preview;

	// Groesse in Metern (Anzeige; folgt dem Hoehenfeld)
	FVector2D SizeMeters() const { return HeightField.SizeCm() / 100.f; }
	// Suedwest-Ecke in Weltkoordinaten
	FVector2D OriginCm() const { return Center - HeightField.SizeCm() * 0.5; }
	bool Contains(const FVector& World) const;

	float HeightAt(const FVector& World) const;

	// Meer (Kapitel B, B-M1): Hoehe des Meeresspiegels in cm. Alles darunter liegt unter Wasser; die Tiefe steht
	// damit im Relief und braucht keine zweite Datenschicht (Entscheidung CONCEPT_SEA.md Paragraph 10 Nr. 1).
	// Ohne Meer bleibt der Wert sehr tief, dann liefert WaterDepthAt nur an Fluessen und Seen eine Tiefe.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World", meta = (Units = "Centimeters"))
	float SeaLevel = -1000000.f;

	bool HasSea() const { return SeaLevel > -100000.f; }

	// Wassertiefe an einem Ort in cm (0 = kein Wasser). Am Meer ist es der Abstand zum Meeresspiegel; an Fluessen
	// und Seen der Abstand zum Wasserspiegel, der aus der Hoehe des Ufers geschaetzt wird (das Bett ist in das
	// Hoehenfeld geschnitten). Danach richtet sich, welches Boot wo fahren kann (Tiefgang).
	UFUNCTION(BlueprintCallable, Category = "World")
	float WaterDepthAt(const FVector& World) const;
	// Freie Sichtlinie ueber das Gelaende (W-M3): rechnet gegen das Hoehenfeld statt gegen die Kollision und gilt
	// daher auch dort, wo noch kein Gelaendenetz aufgebaut ist. Bauwerke und Rauch pruefen die Aufrufer weiter selbst.
	bool IsTerrainClear(const FVector& From, const FVector& To) const;
	float SlopeDegreesAt(const FVector& World) const;
	FGameplayTag SurfaceAt(const FVector& World) const;

	// Fahrtkosten einer Zelle fuer die grobe Wegsuche (W-M3/W-M4): 0 = unpassierbar. CellSize ist die Kantenlaenge
	// des Kostenrasters (Strassen zaehlen zellenweise).
	float CoarseCost(const FVector& World, float MaxSlopeDegrees, float CellSize) const;
	float CoarseCostUncached(const FVector& World, float MaxSlopeDegrees, float CellSize) const;
	// Bruecke oder Furt in dieser Zelle (W-M4). Gibt es eine, ist die Zelle trotz Wasser passierbar - aber nur
	// **an dieser Stelle**. Der Weg muss sie deshalb als Wegpunkt mitnehmen (Spieltest-Befund S4-2).
	const FMilWorldStructure* FindCrossingInCell(const FVector& World, float CellSize) const;
	// Hoechstzahl untersuchter Zellen der groben Wegsuche
	static constexpr int32 CoarsePathMaxNodes = 20000;
	// Grober Weg ueber das Kostenraster (ohne Navmesh, ohne Welt); liefert die Wegpunkte ohne den Startpunkt.
	bool FindCoarsePath(const FVector& From, const FVector& To, float MaxSlopeDegrees, float CellSize, TArray<FVector>& OutPoints) const;
	// Spieltest 2026-11-16 (Gefechtsbeginn hing 3,5 s je Befehl): Gebaeude ab 2 m Hoehe (ohne Bruecken) in einem Raster
	// von 30 m - die Pruefung der Abkuerzungen ging sonst fuer jeden Pruefpunkt alle Bauwerke der Karte durch
	// (13.000 mit Hecken). Neu aufgebaut, sobald sich die Zahl der Bauwerke aendert.
	static constexpr float TallStructureCellCm = 3000.f;
	void EnsureTallStructureGrid() const;
	mutable TMap<FIntPoint, TArray<int32>> TallStructureGrid;
	mutable int32 TallStructureGridCount = -1;
	// Grobweg: Kosten je Zelle zwischengespeichert (Spieltest 2026-11-16 - jede Zelle ging bei jeder Suche alle
	// Bauwerke zweimal und alle Strassenabschnitte durch). Gueltig, solange Zahl der Bauwerke und Strassen gleich
	// bleibt; Werkzeuge, die Gelaende, Untergrund oder Wasser aendern, leeren ihn.
	mutable TMap<FIntVector4, float> CoarseCostCache;
	mutable int32 CoarseCacheStructures = -1;
	mutable int32 CoarseCacheRoads = -1;
	mutable TArray<int32> CrossingIndices;	// Bruecken und Furten (wenige)
	// KG-M1 (Messung 20 x 40 km: CoarseCostUncached 94 % des Schritts, je Zelle alle Strassenpunkte und alle Bauwerke):
	// Raster der Strassenteilstuecke (Strasse, Teilstueck) und der Bauwerke (Index) mit Zelle CoarseGridCm; mit dem
	// Zwischenspeicher neu aufgebaut. Das Ergebnis haengt nicht von der Reihenfolge ab (ja/nein bzw. Anzahl).
	static constexpr float CoarseGridCm = 25000.f;
	mutable TMap<FIntPoint, TArray<FIntPoint>> CoarseRoadGrid;
	mutable TMap<FIntPoint, TArray<int32>> CoarseStructureGrid;
	void EnsureCoarseCache() const;
	void InvalidateCoarseCache() const { CoarseCostCache.Reset(); CoarseCacheStructures = -1; CoarseCacheRoads = -1; }
	// Gibt es ueberhaupt einen Weg? (Pruefwerkzeug W-M4)
	UFUNCTION(BlueprintCallable, Category = "World|Pruefung")
	bool IsReachable(FVector2D From, FVector2D To, float MaxSlopeDegrees = 30.f) const;

	// Pruefung (W-M1, erweitert in W-M4): Hoehenfeld und Flaechenkarte vorhanden und passend, Strassen und Bauwerke
	// innerhalb der Karte und nicht im Wasser, je Seite hoechstens ein Aufstellungsraum, Raeume innerhalb der Karte
	// und voneinander erreichbar. Liefert true, wenn nichts zu beanstanden ist.
	bool Validate(TArray<FString>& OutProblems) const;

	// Pruefung fuer Werkzeuge und Skripte (Python): Liste der Beanstandungen, leer = in Ordnung
	UFUNCTION(BlueprintCallable, Category = "World|Pruefung")
	TArray<FString> CheckWorld() const;

	// --- Werkzeuge fuer den Weltbau von Hand (W-M1/W-M4); der richtige Generator kommt mit W-M5 ---

	// Leeres Hoehenfeld und Flaechenkarte anlegen
	UFUNCTION(BlueprintCallable, Category = "World")
	void InitGrid(float SizeMetersX, float SizeMetersY, float CellSizeMeters, float SurfaceCellSizeMeters, FGameplayTag BaseSurface);

	// PLATZHALTER-Relief aus wenigen Sinuswellen (reproduzierbar ueber Seed): Huegelland zum Pruefen, bis der
	// Generator aus W-M5 (Rauschen, Erosion, Fluesse) vorliegt.
	UFUNCTION(BlueprintCallable, Category = "World")
	void FillPlaceholderRelief(int32 Seed, float AmplitudeMeters, float WavelengthMeters);

	// Einzelnen Huegel aufschuetten (Mittelpunkt in Weltkoordinaten, Radius und Hoehe in cm): fuer Hand-Karten und Tests
	UFUNCTION(BlueprintCallable, Category = "World")
	void AddHill(FVector2D WorldCenter, float Radius, float Height);

	// Rechteck in der Flaechenkarte faerben (Weltkoordinaten)
	UFUNCTION(BlueprintCallable, Category = "World")
	void PaintSurfaceRect(FGameplayTag Surface, FVector2D WorldCenter, FVector2D Extent);

	// --- Weltbau-Werkzeuge (W-M4): alles arbeitet auf der Beschreibung, der Weltbauer macht daraus die Karte ---

	// Kreisflaeche faerben
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	void PaintSurfaceCircle(FGameplayTag Surface, FVector2D WorldCenter, float Radius);

	// Flaeche entlang eines Linienzugs faerben (Breite = Gesamtbreite), z. B. Hecken, Uferstreifen
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	void PaintSurfaceLine(FGameplayTag Surface, const TArray<FVector2D>& Points, float Width);

	// Strasse zeichnen; bGradeTerrain planiert die Trasse (Hoehen entlang der Linie glaetten, Querprofil eben)
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	void AddRoad(const TArray<FVector2D>& Points, int32 RoadClass, float Width, bool bGradeTerrain = true);

	// Fluss zeichnen: schneidet ein Bett ins Hoehenfeld (Tiefe in cm) und faerbt die Flaeche als Wasser;
	// liefert die Zahl der veraenderten Stuetzstellen
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	int32 AddRiver(const TArray<FVector2D>& Points, float Width, float Depth);

	// Einzelnes Bauwerk setzen
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	void AddStructure(UMilStructureDefinition* Definition, FVector2D WorldLocation, float Yaw);

	// Steht dort schon ein Bauwerk? Liefert dessen Index in Structures oder INDEX_NONE. Tolerance laesst
	// Beruehrung zu (Reihenhaeuser, Bahndaemme, Hecken an Feldecken stossen absichtlich aneinander).
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	int32 FindOverlappingStructure(UMilStructureDefinition* Definition, FVector2D WorldLocation, float Yaw, float Tolerance = 20.f) const;

	// Ortschaftsbaustein setzen (Bauwerke und Ortsstrassen des Bausteins); bFlatten ebnet den Bauplatz ein,
	// bSkipWater laesst Gebaeude weg, die im Wasser landen wuerden (Generator)
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	int32 PlaceSettlement(UMilSettlementBlock* Block, FVector2D WorldCenter, float Yaw, bool bFlatten = true, bool bSkipWater = false);

	// Flaeche einebnen; Height < 0 nimmt die mittlere Hoehe der Flaeche
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	void FlattenArea(FVector2D WorldCenter, float Radius, float Height = -1.f);

	// Flaeche glaetten (Mittelwert der Nachbarn, mehrere Durchgaenge)
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	void SmoothArea(FVector2D WorldCenter, float Radius, int32 Iterations = 1);

	// Aufstellungsraum bzw. Ziel setzen (Seite >= 0 ersetzt den vorhandenen Raum dieser Seite, -1 fuegt ein Ziel an)
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	void SetZone(int32 Side, FVector2D WorldCenter, FVector2D Extent, FText ZoneName, float Yaw = 0.f);

	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	void ClearZones();

	// Depot setzen (W-M10). Liefert den Index in Depots. Ein Klick nahe einem vorhandenen Depot derselben
	// Seite (innerhalb seines Radius) VERSETZT es, statt ein zweites daneben zu stellen - der Karteneditor
	// kennt kein Rueckgaengig, also muss ein Fehlklick korrigierbar sein.
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	int32 AddDepot(int32 Side, FVector2D WorldLocation, const TArray<FMilInventoryItem>& Stock, float Radius = 3000.f);

	// Depot im Umkreis entfernen; liefert true, wenn eines dort stand
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	bool RemoveDepotAt(FVector2D WorldLocation, float Tolerance = 3000.f);

	// Befestigung bzw. Minenfeld anfuegen (KE-M3); liefert den Index, INDEX_NONE ohne Definition bzw. Punkte
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	int32 AddFortification(UMilStructureDefinition* Definition, const TArray<FVector2D>& Points, float Yaw, int32 Side, bool bFlip = false,
		bool bOver = false);

	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	int32 AddMinefield(int32 Side, FVector2D WorldCenter, FVector2D HalfExtent, float Yaw, int32 Mines = 20, bool bAntiPersonnel = false);

	// Naechste Befestigung (Abstand zu Punkt bzw. Linie) oder das Minenfeld unter dem Ort entfernen; true, wenn etwas
	// entfernt wurde
	UFUNCTION(BlueprintCallable, Category = "World|Werkzeuge")
	bool RemoveFortificationAt(FVector2D WorldLocation, float Tolerance = 2000.f);

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

private:
	// Raster der Bauwerke fuer FindOverlappingStructure, nur zur Laufzeit (nicht gespeichert, wird bei Bedarf
	// aufgebaut). Ohne das verglich jedes neue Bauwerk sich mit allen vorhandenen - bei 14000 Bauwerken auf
	// einer 36-km2-Karte sind das Millionen Paare samt LoadSynchronous je Paar.
	mutable TMap<FIntPoint, TArray<int32>> StructureGrid;
	mutable int32 StructureGridCount = 0;

	static constexpr float StructureGridCellCm = 4000.f;

	void AddToStructureGrid(int32 Index) const;
	void SyncStructureGrid() const;
};

namespace MilSim::World
{
	// Steigung bremst (W-M2): bis FlatSlopeDegrees voller Fahrt, danach linear bis MaxSlopeDegrees auf
	// SteepSpeedFactor, darueber unbefahrbar (0). Kettenfahrzeuge verlieren weniger als Radfahrzeuge.
	MILSIMCORE_API float SlopeSpeedFactor(float SlopeDegrees, float MaxSlopeDegrees, bool bTracked);
	// Fahrtkosten einer Zelle fuer die Fernwegplanung (W-M3); 0 = unpassierbar
	MILSIMCORE_API float TravelCost(float SlopeDegrees, bool bRoad, bool bWater, bool bForest, bool bMud, float MaxSlopeDegrees);
	constexpr float RoadCost = 0.5f;
	constexpr float FlatSlopeDegrees = 5.f;
	constexpr float SteepSpeedFactorWheeled = 0.3f;
	constexpr float SteepSpeedFactorTracked = 0.55f;
}
