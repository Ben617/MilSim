#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MilTownPlan.h"
#include "MilWorldGenerator.generated.h"

class UMilWorldDescription;
class UMilStructureDefinition;
class UMilSettlementBlock;

// Weltgenerierung, Stufe 1 (Kapitel W, W-M5): Relief und Wasser aus Startwert und Parametern - reproduzierbar
// (gleicher Startwert = gleiche Karte), ohne Welt und ohne Editor, damit derselbe Code im Commandlet und spaeter zur
// Laufzeit im Menue laeuft (W-M8). Siedlungen und Strassen folgen in W-M6, Landnutzung in W-M7.

// Gelaendeart (Entscheidung des Benutzers: zunaechst Flach- und Huegelland)
UENUM(BlueprintType)
enum class EMilTerrainKind : uint8
{
	Flat,		// Flachland: weite Ebenen, wenige flache Wellen
	Hills,		// Huegelland: deutliche Kuppen und Taeler
	Highland,	// Hochland: hoeher und steiler (vorbereitet, noch nicht im Katalog der Kartenwahl)
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldGenParams
{
	GENERATED_BODY()

	// Startwert: gleicher Wert = gleiche Karte
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator")
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator", meta = (ClampMin = "100"))
	float SizeMetersX = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator", meta = (ClampMin = "100"))
	float SizeMetersY = 2000.f;

	// Abstand der Hoehenstuetzstellen und der Flaechenkarte
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator", meta = (ClampMin = "1"))
	float CellSizeMeters = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator", meta = (ClampMin = "1"))
	float SurfaceCellSizeMeters = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator")
	EMilTerrainKind TerrainKind = EMilTerrainKind::Hills;

	// Kueste (Kapitel B, B-M1): Anteil der Karte, der Meer wird (0 = Binnenland). Das Meer liegt im Westen
	// (kleines X), das Land steigt nach Osten an; dazwischen liegt ein Strandstreifen. Der Meeresspiegel wird
	// in die Weltbeschreibung geschrieben, die Tiefe ergibt sich aus dem Relief.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Kueste", meta = (ClampMin = "0", ClampMax = "0.8"))
	float SeaFraction = 0.f;

	// Groesste Wassertiefe am Kartenrand in Metern
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Kueste", meta = (ClampMin = "1"))
	float SeaDepthMeters = 30.f;

	// Breite des Strandstreifens in Metern
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Kueste", meta = (ClampMin = "0"))
	float BeachWidthMeters = 40.f;

	// Hoehenunterschied der Grundform in Metern (0 = Vorgabe der Gelaendeart)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator", meta = (ClampMin = "0"))
	float AmplitudeMeters = 0.f;

	// Grundwellenlaenge der Grundform in Metern (0 = Vorgabe der Gelaendeart)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator", meta = (ClampMin = "0"))
	float WavelengthMeters = 0.f;

	// Erosion: Zahl der Wassertropfen je Quadratkilometer (0 = keine Erosion)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Erosion", meta = (ClampMin = "0"))
	int32 DropletsPerSqKm = 20000;

	// Wasser: ab welchem Einzugsgebiet (Anteil der Karte, 0..1) eine Rinne zum Fluss wird
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Wasser", meta = (ClampMin = "0.0005", ClampMax = "0.5"))
	float RiverThreshold = 0.02f;

	// Breite des Flusses bei gerade erreichtem Schwellwert bzw. am groessten Einzugsgebiet (Meter)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Wasser", meta = (ClampMin = "1"))
	float RiverMinWidthMeters = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Wasser", meta = (ClampMin = "1"))
	float RiverMaxWidthMeters = 40.f;

	// Tiefe des Flussbetts (Meter)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Wasser", meta = (ClampMin = "0"))
	float RiverDepthMeters = 2.f;

	// Senken ab dieser Fuelltiefe werden Seen (Meter); flachere bleiben trockene Mulden
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Wasser", meta = (ClampMin = "0"))
	float LakeMinDepthMeters = 1.5f;

	// Furten: Abstand entlang eines Flusses (Meter, 0 = keine Furten); Definition muss gesetzt sein
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Wasser", meta = (ClampMin = "0"))
	float FordSpacingMeters = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Wasser")
	TSoftObjectPtr<UMilStructureDefinition> FordDefinition;

	// --- W-M6: Siedlungen und Strassen ---

	// Bausteine, aus denen Orte zusammengesetzt werden (Marktplatz, Strassenzeile, Gehoeft, Plattenbau ...)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Siedlungen")
	TArray<TSoftObjectPtr<UMilSettlementBlock>> SettlementBlocks;

	// Ortsgenerator (Kapitel OG): Gebaeude, aus denen Orte entlang eines Strassenplans wachsen. Ist die Liste leer,
	// setzt der Generator wie bisher Bausteine (SettlementBlocks).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Siedlungen")
	TArray<FMilTownBuilding> TownBuildings;

	// Orte je Quadratkilometer (0 = keine Siedlungen)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Siedlungen", meta = (ClampMin = "0"))
	float SettlementsPerSqKm = 0.15f;

	// Mindestabstand zwischen zwei Orten
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Siedlungen", meta = (ClampMin = "100"))
	float MinSettlementSpacingMeters = 900.f;

	// Hoechste Neigung, auf der noch gebaut wird
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Siedlungen", meta = (ClampMin = "1"))
	float MaxBuildSlopeDegrees = 8.f;

	// Entfernung zum naechsten Wasser, bis zu der ein Ort einen Standortvorteil hat
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Siedlungen", meta = (ClampMin = "0"))
	float WaterBonusMeters = 600.f;

	// Rasterweite der Strassenplanung
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Strassen", meta = (ClampMin = "20"))
	float RoadCellSizeMeters = 100.f;

	// Zusatzverbindungen ueber den Spannbaum hinaus (0 = nur Baum, 0,3 = 30 % mehr Kanten: Ringe und Abkuerzungen)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Strassen", meta = (ClampMin = "0", ClampMax = "1"))
	float ExtraRoadFraction = 0.25f;

	// Bruecke, die an Flusskreuzungen gesetzt wird
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Strassen")
	TSoftObjectPtr<UMilStructureDefinition> BridgeDefinition;

	// Brueckenarten nach Spannweite (Kapitel BR): gewaehlt wird die kuerzeste, die das Wasser entlang der Strasse
	// samt Auflager ueberspannt; reicht keine, die laengste. Leer = nur BridgeDefinition.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Strassen")
	TArray<TSoftObjectPtr<UMilStructureDefinition>> BridgeDefinitions;

	// --- W-M7: Landnutzung und Spielinformation ---

	// Anteil der Karte, der Wald wird (0 = kein Wald)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Landnutzung", meta = (ClampMin = "0", ClampMax = "1"))
	float ForestFraction = 0.25f;

	// Groesse der Waldstuecke (Wellenlaenge des Rauschens)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Landnutzung", meta = (ClampMin = "50"))
	float ForestPatchMeters = 400.f;

	// Felder entstehen rund um die Orte bis zu dieser Entfernung (0 = keine Felder)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Landnutzung", meta = (ClampMin = "0"))
	float FieldRadiusMeters = 700.f;

	// Kantenlaenge einer Parzelle
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Landnutzung", meta = (ClampMin = "20"))
	float FieldParcelMeters = 180.f;

	// Hecke an der Parzellengrenze (Bauwerk; leer = keine Hecken)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Landnutzung")
	TSoftObjectPtr<UMilStructureDefinition> HedgeDefinition;

	// Sumpfstreifen entlang der Gewaesser (0 = keiner)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Landnutzung", meta = (ClampMin = "0"))
	float MarshWidthMeters = 40.f;

	// Schnee oberhalb dieser Hoehe ueber dem tiefsten Punkt der Karte (0 = kein Schnee)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Landnutzung", meta = (ClampMin = "0"))
	float SnowAboveMeters = 0.f;

	// Tiefe der Aufstellungsraeume; die Breite folgt der Karte
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Spiel", meta = (ClampMin = "50"))
	float DeploymentDepthMeters = 300.f;

	// Hoechstzahl Ziele (Orte, Bruecken, Hoehen)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Generator|Spiel", meta = (ClampMin = "0"))
	int32 ObjectiveCount = 3;
};

// Ergebnis eines Laufs (Anzeige und Pruefung)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWorldGenReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 RiverCells = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 LakeCells = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 Fords = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 FilledSinks = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	float MinHeightMeters = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	float MaxHeightMeters = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 Settlements = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 Buildings = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 Roads = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	float RoadKilometers = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 Bridges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 ForestCells = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 FieldParcels = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 Hedges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 MarshCells = 0;

	// Kueste (B-M1): Zellen Meer und Strand, Meeresspiegel in cm
	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 SeaCells = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 BeachCells = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	float SeaLevelCm = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 SnowCells = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	int32 Objectives = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Generator")
	float Seconds = 0.f;
};

UCLASS()
class MILSIMCORE_API UMilWorldGenerator : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Relief und Wasser erzeugen (W-M5): legt Raster an, baut die Grundform aus Rauschen, laesst Tropfen erodieren,
	// fuellt Senken, bestimmt den Abfluss und schneidet Fluesse ein; Seen und Fluesse werden als Wasser gemalt.
	// Alles vorhandene im Hoehenfeld und in der Flaechenkarte wird ersetzt.
	UFUNCTION(BlueprintCallable, Category = "MilSim|Weltgenerierung")
	static FMilWorldGenReport GenerateReliefAndWater(UMilWorldDescription* World, const FMilWorldGenParams& Params);

	// Siedlungen suchen und mit Strassen verbinden (W-M6): Standorte nach Neigung, Wasser und Abstand, Orte aus
	// Bausteinen, Strassennetz als Spannbaum mit Zusatzkanten ueber ein Kostenfeld, Bruecken an Flusskreuzungen.
	// Setzt Relief und Wasser voraus (GenerateReliefAndWater).
	UFUNCTION(BlueprintCallable, Category = "MilSim|Weltgenerierung")
	static FMilWorldGenReport GenerateSettlementsAndRoads(UMilWorldDescription* World, const FMilWorldGenParams& Params);

	// Landnutzung und Spielinformation (W-M7): Wald, Felder mit Hecken, Sumpf am Wasser, Schnee nach Hoehe;
	// zwei gegenueberliegende Aufstellungsraeume und Ziele (Orte, Bruecken, hoechste Erhebung), Kartenname.
	// Setzt Relief, Wasser und (fuer Felder und Ziele) Siedlungen voraus.
	UFUNCTION(BlueprintCallable, Category = "MilSim|Weltgenerierung")
	static FMilWorldGenReport GenerateLandUseAndZones(UMilWorldDescription* World, const FMilWorldGenParams& Params);

	// Alles auf einmal: Relief und Wasser, Siedlungen und Strassen, Landnutzung und Spielinformation (W-M5 bis W-M7)
	UFUNCTION(BlueprintCallable, Category = "MilSim|Weltgenerierung")
	static FMilWorldGenReport GenerateWorld(UMilWorldDescription* World, const FMilWorldGenParams& Params);

	// Hoechstzahl Erosionstropfen je Lauf (Deckel fuer sehr grosse Karten)
	static constexpr int32 MaxDroplets = 2000000;

	// Groesste Flaeche, die als See stehen bleibt; groessere Becken werden entwaessert (Abflussweg eingeschnitten)
	static constexpr float MaxLakeAreaSqKm = 0.05f;

	// Hoechstzahl untersuchter Zellen je Strassenverbindung
	static constexpr int32 CoarsePathMaxNodesRoads = 200000;
};

namespace MilSim::WorldGen
{
	// KG-M3: erzeugte Welten ueber dieser Flaeche (km2) streamen das Gelaende (bStreamTerrain)
	inline constexpr double StreamTerrainAboveSqKm = 64.0;
	// Wert-Rauschen mit glatter Interpolation (eigene Hash-Funktion: reproduzierbar, unabhaengig von der Engine)
	MILSIMCORE_API float Noise2D(int32 Seed, float X, float Y);
	// Mehrlagiges Rauschen (fraktal), Ergebnis in [-1, 1]
	MILSIMCORE_API float Fractal2D(int32 Seed, float X, float Y, int32 Octaves);

	// Senken fuellen (Planchon-Darboux): OutFilled >= Heights, danach hat jede Zelle einen Abfluss zum Rand.
	// Liefert die Zahl der angehobenen Zellen.
	MILSIMCORE_API int32 FillSinks(const TArray<float>& Heights, int32 CountX, int32 CountY, TArray<float>& OutFilled);

	// Abfluss nach dem steilsten Gefaelle (D8): je Zelle der Nachbarindex bergab (-1 = Rand) und das Einzugsgebiet
	// in Zellen (jede Zelle zaehlt sich selbst).
	MILSIMCORE_API void FlowAccumulation(const TArray<float>& Filled, int32 CountX, int32 CountY,
		TArray<int32>& OutDownstream, TArray<int32>& OutFlow);
}
