#pragma once

#include "CoreMinimal.h"
#include "MilIds.h"

struct FMilUnitStore;

namespace MilSim::Formation
{
	// Einfache Blockformation (Phase 1). Formationsarten folgen in Phase 4.
	struct FBlockLayout
	{
		int32 Columns = 1;
		int32 Rows = 1;
	};

	// Breitere Front als Tiefe (ca. 2:1)
	MILSIMCORE_API FBlockLayout ComputeBlockLayout(int32 Count);

	// Formationsplaetze in Zeilen (vorne zuerst), innerhalb einer Zeile von links nach rechts.
	// Der Block ist um Center zentriert; die letzte, ggf. unvollstaendige Zeile wird mittig ausgerichtet.
	MILSIMCORE_API void ComputeBlockSlots(int32 Count, const FVector& Center, float FacingYawDegrees, float Spacing, TArray<FVector>& OutSlots);

	// Ordnet Einheiten den Plaetzen so zu, dass Kreuzungen moeglichst vermieden werden:
	// Einheiten werden im Formationsrahmen nach vorne/hinten in Zeilen und darin nach links/rechts sortiert.
	// Deterministisch (Gleichstand -> ID). OutSlotIndexPerUnit[i] gehoert zu Units[i].
	MILSIMCORE_API void AssignUnitsToSlots(TConstArrayView<FMilUnitId> Units, TConstArrayView<FVector> UnitLocations,
		float FacingYawDegrees, int32 Columns, TArray<int32>& OutSlotIndexPerUnit);

	struct FMoveGoal
	{
		FMilUnitId Unit;
		FVector Goal = FVector::ZeroVector;
	};

	struct FGroupMovePlan
	{
		float FacingYaw = 0.f;
		TArray<FMoveGoal> Goals;
	};

	// Plant eine Gruppenbewegung: Blickrichtung = vom Gruppenmittelpunkt zum Ziel, Blockformation am Ziel.
	MILSIMCORE_API FGroupMovePlan PlanGroupMove(const FMilUnitStore& Store, TConstArrayView<FMilUnitId> Units, const FVector& Target, float Spacing);
}
