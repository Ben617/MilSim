#include "MilNavigationUtils.h"
#include "Engine/World.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "NavFilters/NavigationQueryFilter.h"

namespace MilSim::Navigation
{
	bool FindPath(UWorld* World, const FVector& Start, const FVector& Goal, TArray<FVector>& OutPoints, double CostLimit,
		TSubclassOf<UNavigationQueryFilter> FilterClass)
	{
		OutPoints.Reset();
		UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		const ANavigationData* NavData = Navigation ? Navigation->GetDefaultNavDataInstance() : nullptr;
		if (!NavData)
		{
			return false;
		}
		const FSharedConstNavQueryFilter Filter = FilterClass
			? UNavigationQueryFilter::GetQueryFilter(*NavData, World, FilterClass)
			: NavData->GetDefaultQueryFilter();
		const FPathFindingQuery Query(nullptr, *NavData, Start, Goal, Filter, nullptr, CostLimit);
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

	namespace
	{
		const ANavigationData* FindNavData(UWorld* World, float AgentRadius, float AgentHeight)
		{
			UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
			if (!Navigation)
			{
				return nullptr;
			}
			const FNavAgentProperties Props(AgentRadius, AgentHeight);
			const ANavigationData* NavData = Navigation->GetNavDataForProps(Props);
			return NavData ? NavData : Navigation->GetDefaultNavDataInstance();
		}
	}

	bool FindPathForAgent(UWorld* World, const FVector& Start, const FVector& Goal, float AgentRadius, float AgentHeight, TArray<FVector>& OutPoints,
		TSubclassOf<UNavigationQueryFilter> FilterClass)
	{
		OutPoints.Reset();
		UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		const ANavigationData* NavData = FindNavData(World, AgentRadius, AgentHeight);
		if (!Navigation || !NavData)
		{
			return false;
		}
		const FSharedConstNavQueryFilter Filter = FilterClass ? UNavigationQueryFilter::GetQueryFilter(*NavData, FilterClass) : NavData->GetDefaultQueryFilter();
		const FPathFindingQuery Query(nullptr, *NavData, Start, Goal, Filter ? Filter : NavData->GetDefaultQueryFilter());
		const FPathFindingResult Result = Navigation->FindPathSync(Query, EPathFindingMode::Regular);
		if (!Result.IsSuccessful() || !Result.Path.IsValid() || Result.Path->GetPathPoints().Num() < 2)
		{
			return false;
		}
		const TArray<FNavPathPoint>& Points = Result.Path->GetPathPoints();
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			OutPoints.Add(Points[i].Location);
		}
		return true;
	}

	bool ProjectForAgent(UWorld* World, const FVector& Point, float AgentRadius, float AgentHeight, FVector& OutPoint, const FVector& Extent)
	{
		UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		const ANavigationData* NavData = FindNavData(World, AgentRadius, AgentHeight);
		FNavLocation Location;
		if (!Navigation || !NavData || !Navigation->ProjectPointToNavigation(Point, Location, Extent, NavData))
		{
			return false;
		}
		OutPoint = Location.Location;
		return true;
	}
}
