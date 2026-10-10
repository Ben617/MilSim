#include "MilMovementSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "MilMovement.h"
#include "MilUnitSubsystem.h"

static TAutoConsoleVariable<int32> CVarMilShowPaths(
	TEXT("MilSim.Debug.ShowPaths"), 0,
	TEXT("1 = verbleibende Bewegungspfade aller Einheiten zeichnen."));

bool UMilMovementSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilMovementSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
}

void UMilMovementSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!UnitSubsystem)
	{
		return;
	}

	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FinishedScratch.Reset();
	MilSim::Movement::Step(Store.GetTransformsMutable(), Store.GetMovementsMutable(), Store.GetOrderStatesMutable(),
		Store.GetPathsMutable(), DeltaTime, MilSim::Movement::FStepParams(), FinishedScratch);

	if (!FinishedScratch.IsEmpty())
	{
		// IDs zuerst sammeln: Empfaenger duerfen den Store veraendern
		TArray<FMilUnitId, TInlineAllocator<32>> Finished;
		for (const int32 Index : FinishedScratch)
		{
			Finished.Add(Store.GetIdentities()[Index].Id);
		}
		for (const FMilUnitId Unit : Finished)
		{
			OnUnitMovementFinished.Broadcast(Unit);
		}
	}

	if (CVarMilShowPaths.GetValueOnGameThread() != 0)
	{
		DrawDebugPaths();
	}
}

TStatId UMilMovementSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMilMovementSubsystem, STATGROUP_Tickables);
}

void UMilMovementSubsystem::DrawDebugPaths() const
{
#if ENABLE_DRAW_DEBUG
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
	const TConstArrayView<FMilUnitPath> Paths = Store.GetPaths();
	const FVector Lift(0.f, 0.f, 20.f);
	for (int32 i = 0; i < Paths.Num(); ++i)
	{
		FVector From = Transforms[i].Location;
		for (int32 w = Paths[i].NextWaypoint; w < Paths[i].Waypoints.Num(); ++w)
		{
			DrawDebugLine(GetWorld(), From + Lift, Paths[i].Waypoints[w] + Lift, FColor::Cyan, false, -1.f, 0, 2.f);
			From = Paths[i].Waypoints[w];
		}
	}
#endif
}
