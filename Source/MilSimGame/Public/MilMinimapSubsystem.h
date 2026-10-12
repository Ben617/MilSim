#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilMinimapSubsystem.generated.h"

// Minimap (Darstellung): Kartenausschnitt und Hindernisse, einmal je Welt ermittelt (statische Geometrie).
// Ausschnitt: Vereinigung der NavMeshBoundsVolumes, sonst Ausdehnung der Einheiten plus Rand.
// Hindernisse: statische Mesh-Actoren (ohne Boden), als achsenparallele Rechtecke (PLATZHALTER-Darstellung).
UCLASS()
class MILSIMGAME_API UMilMinimapSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Gueltig, sobald Navmesh-Volumen oder Einheiten vorhanden sind
	const FBox2D& GetWorldBounds();
	const TArray<FBox2D>& GetObstacles();
	// Hoehe des Bodens unter einem Punkt (Strahl gegen WorldStatic), sonst 0
	float GetGroundZ(const FVector2D& Point) const;

private:
	void Compute();
	FBox2D WorldBounds = FBox2D(ForceInit);
	TArray<FBox2D> Obstacles;
	bool bComputed = false;
};
