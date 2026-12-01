#include "MilNavAreas.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavMesh/RecastQueryFilter.h"
#include "NavAreas/NavArea_Default.h"

UMilNavArea_VehicleBlocked::UMilNavArea_VehicleBlocked(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SupportedAgentsBits = 0x2; // nur Agent 1 (Vehicle)
	DrawColor = FColor(200, 60, 0);
}

UMilNavArea_Wire::UMilNavArea_Wire(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DefaultCost = 25.f;
	FixedAreaEnteringCost = 2000.f;
	DrawColor = FColor(120, 120, 120);
}

UMilNavFilter_MarchRoad::UMilNavFilter_MarchRoad(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AddTravelCostOverride(UNavArea_Default::StaticClass(), OffRoadCost);
	AddTravelCostOverride(UMilNavArea_Road::StaticClass(), 1.f);
	AddTravelCostOverride(UMilNavArea_Bridge::StaticClass(), 1.f);
}

void UMilNavFilter_MarchRoad::InitializeFilter(const ANavigationData& NavData, const UObject* Querier, FNavigationQueryFilter& Filter) const
{
	Super::InitializeFilter(NavData, Querier, Filter);
#if WITH_RECAST
	if (NavData.IsA<ARecastNavMesh>())
	{
		if (FRecastQueryFilter* Recast = static_cast<FRecastQueryFilter*>(Filter.GetImplementation()))
		{
			Recast->setHeuristicScale(0.999f * OffRoadCost);
		}
	}
#endif
}

UMilNavFilter_MarchCovered::UMilNavFilter_MarchCovered(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Umgekehrt: Die Strasse ist teurer als das Gelaende, der Graben bleibt billig (er deckt)
	AddTravelCostOverride(UMilNavArea_Road::StaticClass(), RoadCost);
	AddTravelCostOverride(UMilNavArea_Trench::StaticClass(), 1.f);
	AddTravelCostOverride(UMilNavArea_Bridge::StaticClass(), RoadCost);	// N-1: Deck wie Strasse
}

UMilNavArea_Trench::UMilNavArea_Trench(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DefaultCost = 1.f;
	DrawColor = FColor(110, 90, 50);
}

UMilNavArea_Road::UMilNavArea_Road(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DefaultCost = 1.f;
	DrawColor = FColor(70, 70, 80);
}

UMilNavFilter_Vehicle::UMilNavFilter_Vehicle(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AddTravelCostOverride(UNavArea_Default::StaticClass(), VehicleOffRoadCost);
	AddTravelCostOverride(UMilNavArea_Road::StaticClass(), 1.f);
	AddTravelCostOverride(UMilNavArea_Bridge::StaticClass(), 1.f);
}

UMilNavArea_Bridge::UMilNavArea_Bridge(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Kosten wie die Strasse; die winzigen Eintrittskosten (1 cm) sortieren das Deck nach der Strasse ein (die Engine
	// sortiert nach Kosten, dann nach Eintrittskosten; das zuletzt angelegte gewinnt) - so liegt es ueber der Strasse,
	// die darueber fuehrt, ohne die Wege messbar zu veraendern
	DefaultCost = 1.f;
	FixedAreaEnteringCost = 1.f;
	DrawColor = FColor(90, 90, 140);
}

UMilNavFilter_VehicleNoBridge::UMilNavFilter_VehicleNoBridge(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AddExcludedArea(UMilNavArea_Bridge::StaticClass());
}

UMilNavFilter_NoBridge::UMilNavFilter_NoBridge(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AddExcludedArea(UMilNavArea_Bridge::StaticClass());
}

void UMilNavFilter_Vehicle::InitializeFilter(const ANavigationData& NavData, const UObject* Querier, FNavigationQueryFilter& Filter) const
{
	Super::InitializeFilter(NavData, Querier, Filter);
#if WITH_RECAST
	if (NavData.IsA<ARecastNavMesh>())
	{
		if (FRecastQueryFilter* Recast = static_cast<FRecastQueryFilter*>(Filter.GetImplementation()))
		{
			Recast->setHeuristicScale(0.999f * VehicleHeuristicScale);
		}
	}
#endif
}
