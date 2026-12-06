#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilRoadActor.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;

// Strassenklasse (Kapitel H2, H2-M1): Breite und Darstellung; alle Klassen sind fuer Fahrzeuge guenstige Navmesh-Flaechen
UENUM(BlueprintType)
enum class EMilRoadClass : uint8
{
	Highway,	// Fernstrasse
	Main,		// Landstrasse
	Town,		// Ortsstrasse
	Track,		// Feldweg
};

// ZG-M7: Querschnitt einer Strasse - Baender quer zur Fahrtrichtung (Y von der Mitte, cm) mit Farbe (sRGB wie die
// Gelaendefarben); gestrichelte Baender wechseln zwischen Linie und Belag (6 m Linie, 12 m Luecke)
namespace MilSim::Roads
{
	struct FBand
	{
		float Y0 = 0.f;
		float Y1 = 0.f;
		FColor Color = FColor::Black;
		bool bDashed = false;
		FColor GapColor = FColor::Black;	// Farbe in der Luecke einer gestrichelten Linie
		// ZG-M8: Farbe im Mund einer einmuendenden befestigten Strasse (Linien, Bankett und Bordstein werden Belag)
		FColor JunctionColor = FColor::Black;
	};
	MILSIMGAME_API void CrossSection(EMilRoadClass RoadClass, float Width, TArray<FBand>& OutBands);
	// Liniensegment an Laengsposition (cm): gestrichelte Linie sichtbar?
	MILSIMGAME_API bool DashOn(float AlongCm);
	inline constexpr float RowStepCm = 600.f;
	// Liegt der Linienzug mehr als so hoch ueber dem Gelaende, ist es eine Bruecke: dort traegt er das Band, sonst liegt
	// jede Ecke des Bandes auf dem Gelaende (N-4/S4)
	inline constexpr float DeckAboveGroundCm = 150.f;
	// Zwischenreihen, wo sich das Gelaende zwischen zwei Reihen woelbt (N-4/S4): erlaubte Woelbung und kleinster Abstand
	inline constexpr float BulgeToleranceCm = 4.f;
	inline constexpr float MinRowStepCm = 75.f;
	// Breite eines Teilstreifens im Relief (N-4/S4): so folgt das Band dem Gelaende auch quer
	inline constexpr float MaxStripCm = 120.f;
	// Hoehe ueber dem Gelaende je Klasse: die hoehere Klasse liegt an Kreuzungen oben
	MILSIMGAME_API float LiftCm(EMilRoadClass RoadClass);
	// ZG-M8: Rang an Kreuzungen (Fernstrasse 3 ... Feldweg 0); die hoehere Klasse liegt durch, bei gleichem Rang
	// entscheidet der Name des Actors (fest)
	MILSIMGAME_API int32 JunctionRank(EMilRoadClass RoadClass);
	// Reihenabstand des Bandes nahe an anderen Strassen (statt RowStepCm), damit die Kanten der Kreuzung sauber sind
	inline constexpr float JunctionStepCm = 150.f;
	// ZG-M9: Strassenausstattung (nur Bild, PLATZHALTER aus Grundkoerpern): Leitpfosten an Fern- und Landstrassen je
	// PostSpacingCm auf beiden Seiten, PostOffsetCm neben dem Fahrbahnrand; Schild "Vorfahrt gewaehren" an der
	// Einmuendung in eine vorfahrtberechtigte Strasse, SignBackCm vor ihrem Rand
	inline constexpr float PostSpacingCm = 5000.f;
	inline constexpr float PostOffsetCm = 100.f;
	inline constexpr float SignBackCm = 300.f;
	MILSIMGAME_API bool HasPosts(EMilRoadClass RoadClass);
	// Bekommt die Einmuendung von Minor in Major ein Schild? (nicht Feldwege, nicht Ortsstrasse in Ortsstrasse)
	MILSIMGAME_API bool NeedsYieldSign(EMilRoadClass Minor, EMilRoadClass Major);
	// KG-M4: Auf gestreamten Karten entstehen Band, Ausstattung und Navmesh-Quader je Abschnitt von etwa
	// ChunkLengthCm nur im Umkreis StreamRadiusCm um die Interessenpunkte; abgebaut wird erst ausserhalb von
	// StreamRadiusCm * StreamReleaseFactor (kein Flattern an der Grenze). Simulation (Contains, Untergrund, Raster) haengt
	// nur am Linienzug und bleibt auf der ganzen Laenge.
	inline constexpr float ChunkLengthCm = 50000.f;
	inline constexpr float StreamRadiusCm = 300000.f;
	inline constexpr float StreamReleaseFactor = 1.25f;
	// Aufbauzeit je Streaming-Schritt im Spiel (ms); mindestens ein Abschnitt wird immer gebaut
	inline constexpr double StreamBudgetMs = 4.0;
}

// KG-M4: Ein Abschnitt der Strasse (Teilstuecke FirstPoint .. LastPoint) mit seinen Komponenten
USTRUCT()
struct FMilRoadChunk
{
	GENERATED_BODY()

	int32 FirstPoint = 0;
	int32 LastPoint = 0;
	FBox2D Bounds = FBox2D(ForceInit);	// Weltkoordinaten, um die halbe Breite vergroessert
	bool bBuilt = false;
	UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> NavBoxes;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Surfaces;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Ribbon;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> PostBodies;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> PostBands;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> SignPoles;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> SignPlates;
	int32 Triangles = 0;
	int32 Posts = 0;
	int32 Signs = 0;
	int32 JunctionDropped = 0;
	int32 JunctionRecolored = 0;
};

// Strasse als Linienzug (H2-M1): Punkte relativ zum Actor, Breite; erzeugt je Abschnitt eine Navmesh-Flaeche (UMilNavArea_Road, von
// Fahrzeugen bevorzugt ueber UMilNavFilter_Vehicle), eine Platzhalter-Flaeche (Darstellung) und meldet sich beim Untergrund-Subsystem
// (Untergrund Strasse ohne eigenes Volumen).
UCLASS()
class MILSIMGAME_API AMilRoadActor : public AActor
{
	GENERATED_BODY()

public:
	AMilRoadActor();

	// Punkte des Linienzugs relativ zum Actor (mindestens zwei)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (MakeEditWidget = "true"))
	TArray<FVector> Points;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	EMilRoadClass RoadClass = EMilRoadClass::Main;

	// Breite; 0 = Standard der Klasse (Fernstrasse 12 m, Landstrasse 7 m, Ortsstrasse 6 m, Feldweg 4 m)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0", Units = "Centimeters"))
	float Width = 0.f;

	// KG-M4: Abschnitte nur auf Anforderung bauen (UMilWorldSubsystem auf gestreamten Karten); vor dem Aufbau setzen
	bool bStreamChunks = false;
	int32 NumChunks() const { return Chunks.Num(); }
	int32 NumBuiltChunks() const;
	bool IsChunkBuilt(int32 Chunk) const { return Chunks.IsValidIndex(Chunk) && Chunks[Chunk].bBuilt; }
	// kleinster 2D-Abstand des Abschnitts zu einem der Punkte (0 = darin)
	float ChunkDistance(int32 Chunk, TConstArrayView<FVector> Points) const;
	void BuildChunk(int32 Chunk);
	void ReleaseChunk(int32 Chunk);

	float GetWidth() const;
	// Punkte in Weltkoordinaten
	void GetWorldPoints(TArray<FVector>& Out) const;
	// Liegt der Ort auf der Strasse (2D)? Schnell auch fuer lange Linienzuege: geprueft werden nur die Teilstuecke
	// in der Rasterzelle des Ortes (Befund 2026-11-11: Die erzeugte Welt legt eine Strasse als **einen** Linienzug
	// mit tausenden Punkten an; die Abfrage kopierte und pruefte bei jedem Aufruf alle - 0,13 ms je Aufruf, im
	// Lastfall Mech auf der grossen Karte 135 ms je Schritt).
	bool Contains(const FVector& Location) const;

	// Kantenlaenge einer Zelle des Teilstueck-Rasters
	static constexpr float SegmentCellSize = 5000.f;

	// Zellen des Teilstueck-Rasters, die diese Strasse beruehrt (KG-M1: Raster aller Strassen fuer die Vegetation).
	// Ausserhalb dieser Zellen liefert Contains immer false.
	void GetSegmentCellKeys(TArray<FIntPoint>& Out) const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Rebuild();
	void SplitChunks();
	void BuildChunkVisuals(FMilRoadChunk& Chunk);
	void DestroyChunkVisuals(FMilRoadChunk& Chunk);
	// Laenge entlang der Mittellinie bis zu jedem Punkt (Strichphase, Pfostenabstand je Abschnitt)
	TArray<float> AlongAt;
	UPROPERTY(Transient) TArray<FMilRoadChunk> Chunks;
	// Raster der Teilstuecke (Weltkoordinaten); wird bei Bedarf aufgebaut und bei Rebuild verworfen.
	// Annahme: Eine Strasse bewegt sich nach dem Aufbau nicht (Actor wird vom Weltbauer gesetzt und bleibt).
	void BuildSegmentGrid() const;
	mutable TArray<FVector2D> WorldPoints2D;
	mutable TMap<FIntPoint, TArray<int32>> SegmentCells;
	mutable FTransform GridTransform;
	mutable bool bSegmentGridValid = false;
	// ZG-M7: Fahrbahn als durchgehendes Band (Querschnitt nach Klasse, folgt dem Gelaende), je Abschnitt (KG-M4)
	void BuildRibbon(FMilRoadChunk& Chunk);
public:
	int32 GetRibbonTriangles() const;
	// ZG-M8: Kreuzungen ausformen - baut die Baender aller Strassen neu, die sich mit einer anderen beruehren
	// (UMilSurfaceSubsystem ruft das einen Schritt nach der Anmeldung). Nur Bild.
	static void ShapeJunctions(const TArray<AMilRoadActor*>& Roads);
	// Liegt diese Strasse an einer Kreuzung mit Other oben (Rang, bei Gleichstand der Name)?
	bool WinsJunctionOver(const AMilRoadActor& Other) const;
	// Messwerte des letzten Bandes: weggelassene Vierecke (unter einer anderen Strasse) und umgefaerbte (Muendung)
	int32 GetJunctionDropped() const;
	int32 GetJunctionRecolored() const;
	// ZG-M9: Zahl der Leitpfosten und Schilder dieser Strasse (gebaute Abschnitte)
	int32 GetPostCount() const;
	int32 GetSignCount() const;
private:
	void BuildFurniture(FMilRoadChunk& Chunk);
	bool CoveredByOtherRoad(const FVector& World) const;	// nur waehrend ShapeJunctions
	// waehrend ShapeJunctions gesetzt: Zelle des Teilstueck-Rasters -> Strassen darin. Gestreamte Strassen behalten
	// die Zellen (SharedJunctionCells), damit spaeter gebaute Abschnitte ebenso ausgeformt werden (KG-M4).
	const TMap<FIntPoint, TArray<AMilRoadActor*>>* JunctionCells = nullptr;
	TSharedPtr<const TMap<FIntPoint, TArray<AMilRoadActor*>>> SharedJunctionCells;
	UPROPERTY(VisibleAnywhere, Category = "MilSim") TObjectPtr<USceneComponent> Root;
};
