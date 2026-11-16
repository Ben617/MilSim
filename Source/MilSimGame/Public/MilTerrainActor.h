#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilTerrainActor.generated.h"

struct FMilWorldHeightField;
class UProceduralMeshComponent;

// Gelaende aus einem Hoehenfeld (Kapitel W, W-M1/W-M3, PLATZHALTER-Darstellung): ein prozedurales Netz in Kacheln
// (je 64 x 64 Zellen) mit Kollision (WorldStatic), damit Sichtlinien, Bodenabfragen und das Navmesh darauf arbeiten.
// Auf grossen Karten (W-M3) steht nicht alles gleichzeitig: nahe Kacheln voll aufgeloest mit Kollision, ferne grob
// und ohne Kollision, der Rest gar nicht (UpdateStreaming). Hoehe, Neigung und Sichtlinie beantwortet weiterhin das
// Hoehenfeld - unabhaengig davon, ob die Kachel gerade aufgebaut ist.
// Das Landscape der Engine mit World Partition bleibt offen (siehe docs/CONCEPT_WORLD.md).
UCLASS()
class MILSIMGAME_API AMilTerrainActor : public AActor
{
	GENERATED_BODY()

public:
	AMilTerrainActor();

	// Gelaende an die Weltbeschreibung binden; Origin ist die Suedwest-Ecke in Weltkoordinaten. Ohne Streaming
	// werden sofort alle Kacheln aufgebaut. Die Flaechenkarte faerbt die Eckpunkte (Wald dunkelgruen, Feld hellgruen,
	// Wasser blau, Schlamm braun, Schnee weiss, Strasse grau).
	void BuildFrom(const class UMilWorldDescription& Description, bool bStreaming);

	// Kacheln um die Interessenpunkte auf- bzw. abbauen (nur mit Streaming); liefert die Zahl der Aenderungen
	int32 UpdateStreaming(TConstArrayView<FVector> InterestPoints, float NearRadius, float FarRadius);

	// Ein Netzbauteil **je Kachel** (2026-11-10), nicht eines fuer das ganze Gelaende: Die Navigation fuehrt
	// jedes Bauteil als ein Stueck Geometrie und reicht es fuer jede Navmesh-Kachel, die es beruehrt, vollstaendig
	// durch. Mit einem einzigen Bauteil waren das 281 000 Dreiecke je Navmesh-Kachel - gemessen 3 Kacheln je
	// Sekunde, 202 s bis um eine neu aufgestellte Gruppe ueberhaupt ein Navmesh lag.
	UPROPERTY(VisibleAnywhere, Transient, Category = "MilSim")
	TArray<TObjectPtr<UProceduralMeshComponent>> TileMeshes;

	// Vegetation aus der Landnutzung (GR-M5) - nur Darstellung, auf den nahen Kacheln
	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TObjectPtr<class UMilVegetationComponent> Vegetation;

	// Zahl der Netzbauteile, die gerade Geometrie tragen (Test und Fehlersuche)
	int32 NumTileMeshes() const;

	int32 NumVertices = 0;			// aufgebaute Eckpunkte
	int32 NumSections = 0;			// aufgebaute Kacheln
	int32 NumTiles = 0;				// Kacheln insgesamt
	int32 NumNearTiles() const;		// Kacheln mit voller Aufloesung und Kollision

	// Grabmaske (Kapitel FW, FW-M1): eingegrabene Bauwerke schneiden das Gelaende ueber ihrer Grube aus. Je Kachel mit
	// Grube eine Maskentextur (DigMaskResolution^2, 1 = ausgeschnitten) in einer eigenen Materialinstanz; das Material
	// M_MilTerrain ist maskiert. Kollision und Hoehenfeld bleiben unveraendert (nur Darstellung).
	void SetDig(int32 Key, const FVector& Center, float YawDegrees, const FVector2D& HalfExtent);
	// K7-4: mehrere gedrehte Rechtecke unter einem Schluessel (Grabennetz: Grube in kurzen Stuecken entlang der Linie) -
	// ein Neuaufbau der Kacheln fuer alle
	struct FDig { FVector2D Center = FVector2D::ZeroVector; float Yaw = 0.f; FVector2D Half = FVector2D::ZeroVector; };
	void SetDigGroup(int32 Key, TConstArrayView<FDig> Rects);
	void RemoveDig(int32 Key);
	// Spieltest 2026-11-16 (Uebergang ins Gefecht dauerte ueber eine Minute): beim Setzen vieler Grabenstuecke jede
	// betroffene Kachel nur einmal neu bauen - zwischen Begin und End werden die Kacheln gesammelt (verschachtelbar)
	void BeginDigBatch() { ++DigBatchDepth; }
	void EndDigBatch();
	int32 NumDigs() const { return Digs.Num(); }
	int32 NumDigTiles() const { return DigTiles.Num(); }
	// Anteil ausgeschnitten (0..1) an einem Weltpunkt nach der Maske (Test)
	float DigMaskAt(const FVector2D& World) const;
	static AMilTerrainActor* Find(const UWorld* World);
	static constexpr int32 DigMaskResolution = 2048;

	// Hoechstzahl Stuetzstellen je Kachel und Achse
	static constexpr int32 SectionCells = 64;
	// Grobe Kacheln nehmen nur jede vierte Stuetzstelle
	static constexpr int32 FarStride = 4;

private:
	enum class ETileState : uint8 { None, Far, Near };

	struct FTile
	{
		int32 X0 = 0, Y0 = 0, X1 = 0, Y1 = 0;	// Stuetzstellen der Kachel
		FVector Center = FVector::ZeroVector;	// Mittelpunkt in Weltkoordinaten
		float Radius = 0.f;						// Umkreis (2D)
		ETileState State = ETileState::None;
	};

	void BuildTile(int32 TileIndex, ETileState State);
	// Der Navigation sagen, dass sich das Netz einer Kachel geaendert hat (sonst bleibt es aus dem Navmesh)
	void NotifyNavigation(int32 TileIndex);
	UProceduralMeshComponent* FindOrAddTileMesh(int32 TileIndex);
	void ClearTile(int32 TileIndex);

	const class UMilWorldDescription* Source = nullptr;
	const FMilWorldHeightField* Field = nullptr;
	FVector2D Origin = FVector2D::ZeroVector;
	TArray<FTile> Tiles;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> TerrainMaterial;
	// Wasserflaeche (LA-M3): zweiter Netzteil je Kachel auf dem Wasserspiegel, ohne Kollision
	UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> WaterMaterial;
	void BuildWater(class UProceduralMeshComponent* Mesh, TConstArrayView<int32> Columns, TConstArrayView<int32> Rows) const;
public:
	// Wasserflaechen der aufgebauten Kacheln: Zahl der Dreiecke (Test und Fehlersuche)
	int32 NumWaterTriangles() const;
private:
	bool bStreamed = false;

	TMap<int32, TArray<FDig>> Digs;
	int32 DigBatchDepth = 0;
	TSet<int32> PendingDigTiles;
	struct FDigTile
	{
		TArray<uint8> Pixels;
		TObjectPtr<class UTexture2D> Texture;
		TObjectPtr<class UMaterialInstanceDynamic> Material;
	};
	TMap<int32, FDigTile> DigTiles;
	// Kacheln, die die Grube beruehrt
	void TilesOfDig(const FDig& Dig, TArray<int32>& OutTiles) const;
	void TilesOfDigs(TConstArrayView<FDig> Group, TArray<int32>& OutTiles) const;
	void RebuildDigTile(int32 TileIndex);
	void ApplyTileMaterial(int32 TileIndex);
	FBox2D TileBoundsWorld(int32 TileIndex) const;
	// Haelt Texturen und Materialinstanzen der Grabmaske gegen die Muellabfuhr
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> DigKeepAlive;
};
