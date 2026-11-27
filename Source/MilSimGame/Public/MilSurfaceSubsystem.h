#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilSurfaceSubsystem.generated.h"

class UBoxComponent;

class AMilRoadActor;

// Untergrund-Volumen (P5-M4): Quader in der Karte, der einen Untergrund (MilSim.Surface.*) festlegt, z. B. Strasse,
// Wald, Schlamm. Hoehere Prioritaet gewinnt bei Ueberlappung. Ohne Volumen gilt das Physical Material des Bodens
// (Zuordnung in den Projekteinstellungen) bzw. der Standarduntergrund.
UCLASS()
class MILSIMGAME_API AMilSurfaceVolume : public AActor
{
	GENERATED_BODY()

public:
	AMilSurfaceVolume();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (Categories = "MilSim.Surface"))
	FGameplayTag Surface;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	int32 Priority = 0;

	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TObjectPtr<UBoxComponent> Box;

	// Wasser sichtbar (F-M6): Wasserflaeche in dieser Hoehe ueber dem Volumenmittelpunkt, sandfarbener Uferstreifen ringsum
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (Units = "Centimeters"))
	float WaterSurfaceHeight = 8.f;

	// Wasserflaeche zeichnen? Die vom Weltbauer erzeugten Sperrquader setzen das auf false: dort faerbt bereits
	// das Gelaende die Wasserflaechen ein, und hunderte Ebenen wuerden miteinander flimmern.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	bool bShowWaterPlane = true;

	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TObjectPtr<class UStaticMeshComponent> WaterPlane;

	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TArray<TObjectPtr<class UStaticMeshComponent>> ShorePlanes;

	// GR-M2: Darstellung einmalig aus dem Darstellungssatz gesetzt (im Konstruktor nicht moeglich)
	bool bVisualApplied = false;

	bool ContainsPoint(const FVector& Point) const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	// Wasser sperrt das Navmesh; liefert true, wenn sich etwas geaendert hat
	bool ApplyNavigationBlocking();
	// Wasserflaeche und Uferstreifen an Groesse/Untergrund anpassen (F-M6)
	void UpdateWaterVisuals();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};

// Untergrund an einem Ort (P5-M4): Volumen > Physical Material (Spurabfrage, Raster 10 m zwischengespeichert) > Standard.
UCLASS()
class MILSIMGAME_API UMilSurfaceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

	FGameplayTag GetSurfaceAt(const FVector& Location);
	// Gibt es ein Volumen mit diesem Untergrund (A-M2: Schnee fuer Infanterie nur pruefen, wenn vorhanden)?
	bool HasVolumeWith(const FGameplayTag& Surface);
	// Strassen (H2-M1): Linienzuege mit Untergrund Strasse
	void RegisterRoad(AMilRoadActor* Road);
	void UnregisterRoad(AMilRoadActor* Road);
	int32 NumRoads() const { return Roads.Num(); }
	// ZG-M8: Kreuzungen aller angemeldeten Strassen ausformen (nur Bild); laeuft einen Schritt nach einer Anmeldung
	void ShapeRoadJunctions();
	void RegisterVolume(AMilSurfaceVolume* Volume);
	void UnregisterVolume(AMilSurfaceVolume* Volume);
	void DrawDebug() const;

	static constexpr float CellSize = 1000.f;

private:
	FGameplayTag TraceSurface(const FVector& Location) const;

	UPROPERTY(Transient) TArray<TWeakObjectPtr<AMilSurfaceVolume>> Volumes;
	UPROPERTY(Transient) TArray<TWeakObjectPtr<AMilRoadActor>> Roads;
	TMap<FIntPoint, FGameplayTag> CellCache;
	bool bCollectedVolumes = false;
	bool bJunctionsPending = false;
};
