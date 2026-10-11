#include "MilNavigationUtils.h"
#include "Engine/World.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace MilSim::Navigation
{
	bool FindPath(UWorld* World, const FVector& Start, const FVector& Goal, TArray<FVector>& OutPoints, double CostLimit)
	{
		OutPoints.Reset();
		UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		const ANavigationData* NavData = Navigation ? Navigation->GetDefaultNavDataInstance() : nullptr;
		if (!NavData)
		{
			return false;
		}
		const FPathFindingQuery Query(nullptr, *NavData, Start, Goal, NavData->GetDefaultQueryFilter(), nullptr, CostLimit);
		const FPathFindingResult Result = Navigation->FindPathSync(Query, EPathFindingMode::Regular);
		if (!Result.IsSuccessful() || !Result.Path.IsValid())
		{
			return false;
		}
		const TArray<FNavPathPoint>& Points = Result.Path->GetPathPoints();
		if (Points.Num() < 2)
		{
			return false;
		}
		OutPoints.Reserve(Points.Num() - 1);
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			OutPoints.Add(Points[i].Location);
		}
		return true;
	}
}
