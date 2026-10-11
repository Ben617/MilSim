#include "MilSimulationSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilOrgAISubsystem.h"
#include "MilMovementSubsystem.h"
#include "MilRepresentationSubsystem.h"
#include "MilSimLog.h"
#include "NavigationSystem.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

bool UMilSimulationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilSimulationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	MovementSubsystem = Collection.InitializeDependency<UMilMovementSubsystem>();
	CommandSubsystem = Collection.InitializeDependency<UMilCommandSubsystem>();
	RepresentationSubsystem = Collection.InitializeDependency<UMilRepresentationSubsystem>();
	FormationSubsystem = Collection.InitializeDependency<UMilFormationSubsystem>();
	CombatSubsystem = Collection.InitializeDependency<UMilCombatSubsystem>();
	OrgAISubsystem = Collection.InitializeDependency<UMilOrgAISubsystem>();

	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	Clock.SetRate(Settings->SimulationRate);
	MaxStepsPerFrame = FMath::Max(1, Settings->MaxSimulationStepsPerFrame);
	SpatialGrid.SetCellSize(Settings->SpatialGridCellSize);
	UE_LOG(LogMilSim, Log, TEXT("Simulationstakt %.1f Hz (%.3f s), max. %d Schritte/Frame, Rasterzelle %.0f cm"),
		1.f / Clock.GetStepSeconds(), Clock.GetStepSeconds(), MaxStepsPerFrame, SpatialGrid.GetCellSize());
}

void UMilSimulationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!GetDefault<UMilSimSettings>()->bRebuildNavigationOnBeginPlay)
	{
		return;
	}
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&InWorld))
	{
		const double Start = FPlatformTime::Seconds();
		Navigation->Build();
		UE_LOG(LogMilSimMovement, Log, TEXT("Navmesh beim Spielstart neu gebaut (%.0f ms)."), (FPlatformTime::Seconds() - Start) * 1000.0);
	}
}

void UMilSimulationSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const int32 Steps = Clock.Advance(DeltaTime, MaxStepsPerFrame);
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		StepSimulation(Clock.GetStepSeconds());
	}

	RepresentationSubsystem->UpdateRepresentations(Clock.GetAlpha());
	MovementSubsystem->DrawDebug();
	CombatSubsystem->DrawDebug();
}

void UMilSimulationSubsystem::StepSimulation(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	Store.CapturePreviousTransforms();

	CommandSubsystem->ProcessPendingCommands();
	FormationSubsystem->RebuildIfDirty();
	MovementSubsystem->SimulateStep(StepSeconds);
	FormationSubsystem->SimulateFollowStep(StepSeconds);
	MovementSubsystem->ResolveSeparation(SpatialGrid);
	CombatSubsystem->SimulateStep(StepSeconds, SpatialGrid);
	OrgAISubsystem->SimulateStep(StepSeconds);

	const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
	GridPositionsScratch.Reset(Transforms.Num());
	for (const FMilUnitTransform& Transform : Transforms)
	{
		GridPositionsScratch.Add(Transform.Location);
	}
	SpatialGrid.Rebuild(GridPositionsScratch);
}

TStatId UMilSimulationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMilSimulationSubsystem, STATGROUP_Tickables);
}
