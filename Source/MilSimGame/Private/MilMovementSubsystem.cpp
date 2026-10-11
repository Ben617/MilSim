#include "MilMovementSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "MilMovement.h"
#include "MilPosture.h"
#include "MilWeaponCycle.h"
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

void UMilMovementSubsystem::SimulateStep(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();

	// Haltungswechsel fortschreiben (nur handlungsfaehige Einheiten)
	const TArrayView<FMilUnitPosture> Postures = Store.GetPosturesMutable();
	const TConstArrayView<FMilUnitHealth> Health = Store.GetHealth();
	for (int32 i = 0; i < Postures.Num(); ++i)
	{
		if (MilSim::Health::CanAct(Health[i]))
		{
			MilSim::Posture::Tick(Postures[i], StepSeconds);
		}
	}

	// Hoechstgeschwindigkeit je Einheit aus Haltung (0 waehrend eines Wechsels)
	MilSim::Posture::ComputeSpeedFactors(Store.GetPostures(), Store.GetStats(), SpeedCapScratch);
	const TConstArrayView<FMilUnitStats> Stats = Store.GetStats();
	for (int32 i = 0; i < SpeedCapScratch.Num(); ++i)
	{
		SpeedCapScratch[i] *= Stats[i].FastMoveSpeed;
	}

	FinishedScratch.Reset();
	MilSim::Movement::Step(Store.GetTransformsMutable(), Store.GetMovementsMutable(), Store.GetOrderStatesMutable(),
		Store.GetPathsMutable(), StepSeconds, MilSim::Movement::FStepParams(), FinishedScratch, SpeedCapScratch);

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
}

void UMilMovementSubsystem::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	if (CVarMilShowPaths.GetValueOnGameThread() == 0)
	{
		return;
	}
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
