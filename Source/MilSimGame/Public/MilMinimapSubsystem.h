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
	// Ausschnitt und Untergrundbild verwerfen: Der Weltbauer ruft das, sobald eine Karte steht. Vorher kennt
	// die Minimap die Spielfeldgroesse nicht - Ausschnitt **und** Bild waeren sonst dauerhaft falsch, und das
	// Bild laege verzerrt ueber dem richtigen Ausschnitt (Spieltest 2026-10-27).
	void Invalidate()
	{
		bComputed = false;
		bTintBuilt = false;
		SurfaceTexture = nullptr;
	}
	const TArray<FBox2D>& GetObstacles();
	// Hoehe des Bodens unter einem Punkt (Strahl gegen WorldStatic), sonst 0
	float GetGroundZ(const FVector2D& Point) const;

	// Untergrundbild der Minimap: einmal berechnetes Abbild der Flaechenkarte als Textur (Wald, Acker, Wasser,
	// Strasse, Schnee ...), dazu eine leichte Schummerung aus dem Gelaende. Fruehere Fassung zeichnete ein grobes
	// Raster aus 40 x 40 Rechtecken - das wirkte klotzig. nullptr, wenn die Karte keine Flaechenkarte hat.
	class UTexture2D* GetSurfaceTexture();
	static constexpr int32 TintPixels = 256;

private:
	UPROPERTY(Transient)
	TObjectPtr<class UTexture2D> SurfaceTexture;
	bool bTintBuilt = false;

	void Compute();
	FBox2D WorldBounds = FBox2D(ForceInit);
	TArray<FBox2D> Obstacles;
	bool bComputed = false;
};
