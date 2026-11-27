#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilRoadActor.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UProceduralMeshComponent;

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
	};
	MILSIMGAME_API void CrossSection(EMilRoadClass RoadClass, float Width, TArray<FBand>& OutBands);
	// Liniensegment an Laengsposition (cm): gestrichelte Linie sichtbar?
	MILSIMGAME_API bool DashOn(float AlongCm);
	inline constexpr float RowStepCm = 600.f;
	// Hoehe ueber dem Gelaende je Klasse: die hoehere Klasse liegt an Kreuzungen oben
	MILSIMGAME_API float LiftCm(EMilRoadClass RoadClass);
}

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

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Rebuild();
	// Raster der Teilstuecke (Weltkoordinaten); wird bei Bedarf aufgebaut und bei Rebuild verworfen.
	// Annahme: Eine Strasse bewegt sich nach dem Aufbau nicht (Actor wird vom Weltbauer gesetzt und bleibt).
	void BuildSegmentGrid() const;
	mutable TArray<FVector2D> WorldPoints2D;
	mutable TMap<FIntPoint, TArray<int32>> SegmentCells;
	mutable FTransform GridTransform;
	mutable bool bSegmentGridValid = false;
	UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> NavBoxes;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Surfaces;
	// ZG-M7: Fahrbahn als durchgehendes Band (Querschnitt nach Klasse, folgt dem Gelaende)
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Ribbon;
	void BuildRibbon();
public:
	int32 GetRibbonTriangles() const { return RibbonTriangles; }
private:
	int32 RibbonTriangles = 0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim") TObjectPtr<USceneComponent> Root;
};
