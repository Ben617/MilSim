#include "MilNavigationUtils.h"
#include "Engine/World.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "NavFilters/NavigationQueryFilter.h"

namespace MilSim::Navigation
{
	bool FindPath(UWorld* World, const FVector& Start, const FVector& Goal, TArray<FVector>& OutPoints, double CostLimit,
		TSubclassOf<UNavigationQueryFilter> FilterClass, bool* bOutPartial)
	{
		OutPoints.Reset();
		if (bOutPartial)
		{
			*bOutPartial = false;
		}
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
		if (bOutPartial)
		{
			*bOutPartial = Result.Path->IsPartial();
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
		TSubclassOf<UNavigationQueryFilter> FilterClass, bool* bOutPartial)
	{
		OutPoints.Reset();
		if (bOutPartial)
		{
			*bOutPartial = false;
		}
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
		if (bOutPartial)
		{
			*bOutPartial = Result.Path->IsPartial();
		}
		return true;
	}

	MilSim::Route::ELeg CheckLeg(UWorld* World, const FVector& From, const FVector& To, float AgentRadius, float AgentHeight,
		TArray<FVector>& OutPoints, TSubclassOf<UNavigationQueryFilter> FilterClass)
	{
		using MilSim::Route::ELeg;
		OutPoints.Reset();
		UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		const ANavigationData* NavData = !Navigation ? nullptr
			: AgentRadius > 0.f ? FindNavData(World, AgentRadius, AgentHeight) : Navigation->GetDefaultNavDataInstance();
		if (!NavData)
		{
			return ELeg::Unknown;
		}
		// Der Start muss auf dem Navmesh liegen (eng gesucht). Das Ende darf daneben liegen: Ein Rasterpunkt des
		// Grobwegs kann mitten in einem Haus oder im Bach liegen - dann gilt der naechste begehbare Punkt.
		FNavLocation A, B;
		if (!Navigation->ProjectPointToNavigation(From, A, FVector(200.f, 200.f, 500.f), NavData))
		{
			return ELeg::Unknown;
		}
		if (!Navigation->ProjectPointToNavigation(To, B, FVector(200.f, 200.f, 500.f), NavData)
			&& !Navigation->ProjectPointToNavigation(To, B, FVector(1500.f, 1500.f, 1000.f), NavData))
		{
			return ELeg::Unknown;
		}
		const FSharedConstNavQueryFilter Filter = FilterClass
			? UNavigationQueryFilter::GetQueryFilter(*NavData, World, FilterClass) : NavData->GetDefaultQueryFilter();
		const bool bMovedEnd = FVector::Dist2D(B.Location, To) > 150.f;
		FVector Hit;
		if (!NavData->Raycast(A.Location, B.Location, Hit, Filter))
		{
			if (bMovedEnd)
			{
				OutPoints.Add(B.Location);
				return ELeg::Detour;
			}
			return ELeg::Clear;
		}
		FPathFindingQuery Query(nullptr, *NavData, A.Location, B.Location, Filter);
		Query.SetAllowPartialPaths(false);
		const FPathFindingResult Result = Navigation->FindPathSync(Query, EPathFindingMode::Regular);
		if (!Result.IsSuccessful() || !Result.Path.IsValid() || Result.Path->IsPartial() || Result.Path->GetPathPoints().Num() < 2)
		{
			return ELeg::Unknown;
		}
		const TArray<FNavPathPoint>& Points = Result.Path->GetPathPoints();
		double Length = 0.0;
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			Length += FVector::Dist2D(Points[i - 1].Location, Points[i].Location);
			OutPoints.Add(Points[i].Location);
		}
		if (Length > 4.0 * FVector::Dist2D(A.Location, B.Location) + 50000.0)
		{
			OutPoints.Reset();
			return ELeg::Unknown;
		}
		return ELeg::Detour;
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
