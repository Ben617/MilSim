#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilNavClearanceSubsystem.generated.h"

class ANavigationData;
class ARecastNavMesh;

// Freiraum-Cache fuer Navmesh-Pruefungen (P3-M6). Je Zelle (8 m) wird einmalig der Abstand vom Zellmittelpunkt zur
// naechsten Navmesh-Wand bestimmt (ARecastNavMesh::FindDistanceToWall, bis 30 m). Liegt eine Bewegung bzw. ein Punkt
// vollstaendig in diesem freien Kreis, kann sie kein Hindernis schneiden - der Navmesh-Strahl bzw. die Projektion
// entfaellt bei identischem Ergebnis. Das Ergebnis je Zelle haengt nur vom Navmesh ab (reproduzierbar, unabhaengig
// von der Abfragereihenfolge). Neuaufbau des Navmesh leert den Cache.
UCLASS()
class MILSIMGAME_API UMilNavClearanceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// true = Strecke A-B (2D) liegt sicher im freien Bereich (kein Navmesh-Strahl noetig)
	bool IsSegmentClear(const FVector& A, const FVector& B);
	// true = Punkt liegt sicher auf dem Navmesh mit mindestens Margin Abstand zur Wand (keine Projektion noetig)
	bool IsPointClear(const FVector& Point, float Margin = 0.f);

	void Reset() { ClearRadius.Reset(); }
	int32 NumCachedCells() const { return ClearRadius.Num(); }
	// Abfragen ohne Navmesh-Zugriff (Treffer) / mit Strahl als Rueckfall (Fehlschlag) seit Reset - fuer Messungen
	int64 NumHits = 0;
	int64 NumMisses = 0;

	// Relief (W-M2): ab diesem Hoehenunterschied auf der Strecke entscheidet wieder der Navmesh-Strahl
	static constexpr float MaxHeightDelta = 150.f;
	static constexpr float CellSize = 800.f;
	static constexpr float MaxQueryDistance = 3000.f;

private:
	bool IsFlatEnough(const FVector& A, const FVector& B) const;
	float GetClearRadius(const FIntPoint& Cell);
	FVector CellCenter(const FIntPoint& Cell) const;
	FIntPoint CellOf(const FVector& Location) const;
	bool IsInside(const FIntPoint& Cell, const FVector& A, const FVector& B, float Margin);

	UFUNCTION()
	void HandleNavigationGenerationFinished(ANavigationData* NavData);

	TMap<FIntPoint, float> ClearRadius;
	UPROPERTY(Transient) TObjectPtr<class UMilWorldSubsystem> WorldSubsystem;
	TWeakObjectPtr<ARecastNavMesh> NavMesh;
};
