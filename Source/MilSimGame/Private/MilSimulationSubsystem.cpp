#include "MilSimulationSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilOrgAISubsystem.h"
#include "MilTacticSubsystem.h"
#include "MilExperienceSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilSmokeSubsystem.h"
#include "MilReportSubsystem.h"
#include "MilVehicleSystemsSubsystem.h"
#include "MilMedicalSubsystem.h"
#include "MilSimProfiling.h"
#include "MilSimLODSubsystem.h"
#include "MilAggregationSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilMoraleSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilAirSupportSubsystem.h"
#include "MilAirDefenseSubsystem.h"
#include "MilWorldSubsystem.h"
#include "MilDroneSubsystem.h"
#include "MilSeaSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilVehicleRepresentation.h"
#include "MilMovementSubsystem.h"
#include "MilRepresentationSubsystem.h"
#include "MilSaveGame.h"
#include "MilSimLog.h"
#include "HAL/IConsoleManager.h"
#include "MilSimProfiling.h"
#include "NavigationSystem.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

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
	TacticSubsystem = Collection.InitializeDependency<UMilTacticSubsystem>();
	ExperienceSubsystem = Collection.InitializeDependency<UMilExperienceSubsystem>();
	LogisticsSubsystem = Collection.InitializeDependency<UMilLogisticsSubsystem>();
	EngineeringSubsystem = Collection.InitializeDependency<UMilEngineeringSubsystem>();
	SmokeSubsystem = Collection.InitializeDependency<UMilSmokeSubsystem>();
	ReportSubsystem = Collection.InitializeDependency<UMilReportSubsystem>();
	VehicleSystemsSubsystem = Collection.InitializeDependency<UMilVehicleSystemsSubsystem>();
	MedicalSubsystem = Collection.InitializeDependency<UMilMedicalSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
	AggregationSubsystem = Collection.InitializeDependency<UMilAggregationSubsystem>();
	OrderSubsystem = Collection.InitializeDependency<UMilOrderSubsystem>();
	MoraleSubsystem = Collection.InitializeDependency<UMilMoraleSubsystem>();
	CoverSubsystem = Collection.InitializeDependency<UMilCoverSubsystem>();
	PerceptionSubsystem = Collection.InitializeDependency<UMilPerceptionSubsystem>();
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	VehicleMovementSubsystem = Collection.InitializeDependency<UMilVehicleMovementSubsystem>();
	VehicleRepresentationSubsystem = Collection.InitializeDependency<UMilVehicleRepresentationSubsystem>();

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
	Profiler.RecordFrameSample(EMilSimSegment::Frame, DeltaTime * 1000.0);

	// Hoeheres Tempo -> mehr Schritte je Frame erlaubt (sonst wuerde x6 bei niedriger Bildrate gekappt)
	const int32 MaxSteps = MaxStepsPerFrame * FMath::Max(1, FMath::CeilToInt(Clock.GetTimeScale()));
	const int32 Steps = Clock.Advance(DeltaTime, MaxSteps);
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		StepSimulation(Clock.GetStepSeconds());
	}

	{
		MILSIM_PROFILE_SCOPE(&Profiler, Representation);
		// Kapitel AN: Bewegungen laufen in Spielzeit (Pause haelt sie an, Zeitraffer beschleunigt sie)
		RepresentationSubsystem->UpdateRepresentations(Clock.GetAlpha(), DeltaTime * Clock.GetTimeScale());
		VehicleRepresentationSubsystem->UpdateRepresentations(Clock.GetAlpha());
	}
	MovementSubsystem->DrawDebug();
	CombatSubsystem->DrawDebug();
	CoverSubsystem->DrawDebug();
	PerceptionSubsystem->DrawDebug();
	if (UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>())
	{
		Surfaces->DrawDebug();
	}
}

void UMilSimulationSubsystem::SetTimeScale(float TimeScale)
{
	if (!FMath::IsNearlyEqual(TimeScale, Clock.GetTimeScale()))
	{
		Clock.SetTimeScale(TimeScale);
		UE_LOG(LogMilSim, Log, TEXT("Spieltempo x%.2g%s"), Clock.GetTimeScale(), Clock.GetTimeScale() <= 0.f ? TEXT(" (Pause)") : TEXT(""));
	}
}

static FAutoConsoleCommandWithWorldAndArgs GMilTimeScaleCommand(
	TEXT("MilSim.TimeScale"),
	TEXT("Spieltempo der Simulation: MilSim.TimeScale <0|0.5|1|2|6 ...> (0 = Pause, Grenze 16)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (Simulation && Args.Num() >= 1)
		{
			Simulation->SetTimeScale(FCString::Atof(*Args[0]));
		}
		else if (Simulation)
		{
			UE_LOG(LogMilSim, Display, TEXT("Spieltempo x%.2g"), Simulation->GetTimeScale());
		}
	}));

void UMilSimulationSubsystem::RunStepsImmediately(int32 Steps)
{
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		StepSimulation(Clock.GetStepSeconds());
	}
}

void UMilSimulationSubsystem::ResetStepPhase()
{
	SimulatedSteps = 0;
	OrgAISubsystem->ResetDecisionTimer();
}

void UMilSimulationSubsystem::StepSimulation(float StepSeconds)
{
	Profiler.BeginStep();
	{
		MILSIM_PROFILE_SCOPE(&Profiler, Step);
		FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
		Store.CapturePreviousTransforms();
		VehicleSubsystem->GetStoreMutable().CapturePreviousTransforms();

		{
			MILSIM_PROFILE_SCOPE(&Profiler, Commands);
			CommandSubsystem->ProcessPendingCommands();
			OrderSubsystem->SimulateStep(StepSeconds);
			VehicleMovementSubsystem->SimulateStep(StepSeconds); // Fahrzeuge fahren (P5-M4)
			if (UMilAirSupportSubsystem* AirSupport = GetWorld()->GetSubsystem<UMilAirSupportSubsystem>())
			{
				AirSupport->SimulateStep(StepSeconds); // Luftunterstuetzung (C-M4)
			}
			if (UMilWorldSubsystem* WorldSubsystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>())
			{
				WorldSubsystem->SimulateStep(StepSeconds); // grosse Karte (W-M3): Gelaende und Navmesh folgen den Einheiten
			}
			if (UMilAirDefenseSubsystem* AirDefense = GetWorld()->GetSubsystem<UMilAirDefenseSubsystem>())
			{
				AirDefense->SimulateStep(StepSeconds); // Drohnenabwehr: Stoergeraete (A-M12), vor den Drohnen
			}
			if (UMilDroneSubsystem* Drones = GetWorld()->GetSubsystem<UMilDroneSubsystem>())
			{
				Drones->SimulateStep(StepSeconds); // Drohnen (C-M5)
			}
			VehicleSystemsSubsystem->SimulateStep(StepSeconds); // Anhaenger, Aufbau, Stellungswechsel (A-M6)
			if (UMilSeaSubsystem* Sea = GetWorld()->GetSubsystem<UMilSeaSubsystem>())
			{
				Sea->SimulateStep(StepSeconds); // Schiffsschaden, Sinken, Schiffbruechige (B-M4)
			}
			CrewSubsystem->SimulateStep(StepSeconds); // Ein-/Aussteigen, Insassen mitfuehren (P5-M3)
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, FormationAssign);
			FormationSubsystem->RebuildIfDirty();
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, SimLOD);
			SimLODSubsystem->UpdateStep(SimulatedSteps);
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, Aggregation);
			AggregationSubsystem->UpdateStep();
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, Movement);
			MovementSubsystem->SimulateStep(StepSeconds);
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, Aggregation);
			AggregationSubsystem->FollowAnchors();
		}
		{
			// Ausgenommen: starr Mitgefuehrte (aggregiert) und Einheiten in Deckung (P4-M7)
			const TConstArrayView<uint8> Frozen = AggregationSubsystem->GetFrozenMask();
			const TConstArrayView<uint8> InCover = CoverSubsystem->GetCoverMask();
			const TConstArrayView<uint8> InVehicle = CrewSubsystem->GetMountedMask(); // eingestiegen (P5-M3)
			const TConstArrayView<uint8> InCloseCombat = CombatSubsystem->GetCloseCombatMask(); // Nahkampf-Ansturm (N-M5)
			const TConstArrayView<uint8> InBuilding = EngineeringSubsystem->GetBuildingMask(); // Gebaeude besetzt (H-M2)
			ExcludedMask.Init(0, Store.Num());
			for (int32 i = 0; i < Store.Num(); ++i)
			{
				ExcludedMask[i] = (Frozen.IsValidIndex(i) && Frozen[i]) || (InCover.IsValidIndex(i) && InCover[i])
					|| (InVehicle.IsValidIndex(i) && InVehicle[i]) || (InCloseCombat.IsValidIndex(i) && InCloseCombat[i])
					|| (InBuilding.IsValidIndex(i) && InBuilding[i]) ? 1 : 0;
			}
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, Follow);
			FormationSubsystem->SimulateFollowStep(StepSeconds, ExcludedMask);
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, Separation);
			MovementSubsystem->ResolveSeparation(SpatialGrid, FormationSubsystem->GetDeferredValidationMask(), ExcludedMask, FormationSubsystem->GetFollowRemaining());
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, Combat);
			{
				MILSIM_PROFILE_SCOPE(&Profiler, Engineering);
				EngineeringSubsystem->SimulateStep(StepSeconds); // Soldaten in Stellung (ENG-M1)
				SmokeSubsystem->SimulateStep(StepSeconds); // Nebelwolken (Z-M2)
			}
			CombatSubsystem->SimulateStep(StepSeconds, SpatialGrid, GridGroups.Num() == Store.Num() ? TConstArrayView<uint8>(GridGroups) : TConstArrayView<uint8>());
			{
				// Kontakte, Aufklaerung, Hoeren (P5-M1)
				MILSIM_PROFILE_SCOPE(&Profiler, Perception);
				PerceptionSubsystem->SimulateStep(StepSeconds, SpatialGrid, GridGroups.Num() == Store.Num() ? TConstArrayView<uint8>(GridGroups) : TConstArrayView<uint8>());
			}
			{
				MILSIM_PROFILE_SCOPE(&Profiler, Morale);
				MoraleSubsystem->SimulateStep(StepSeconds); // Moral/Unterdrueckung nach dem Kampf (P4-M6)
				ExperienceSubsystem->SimulateStep(StepSeconds); // Erfahrungsgewinn (N-M3)
			}
			{
				MILSIM_PROFILE_SCOPE(&Profiler, Logistics);
				LogisticsSubsystem->SimulateStep(StepSeconds); // Depots: Auffuellen, Einnehmen (P6-M2)
			}
			{
				MILSIM_PROFILE_SCOPE(&Profiler, Cover);
				CoverSubsystem->SimulateStep(StepSeconds);  // Gefahrenkarte, Deckung suchen/verlassen (P4-M7)
			}
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, AI);
			OrgAISubsystem->SimulateStep(StepSeconds);
			TacticSubsystem->SimulateStep(StepSeconds); // Taktiken: Phasen pruefen, Teilauftraege erteilen (T-M1)
			ReportSubsystem->SimulateStep(StepSeconds); // Meldungen 1 Hz (D-M6)
			MedicalSubsystem->SimulateStep(StepSeconds); // Verwundete, Erste Hilfe, Sanitaetsfahrzeuge (A-M10)
		}
		{
			MILSIM_PROFILE_SCOPE(&Profiler, Grid);
			const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
			const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
			GridPositionsScratch.Reset(Transforms.Num());
			GridGroups.Reset(Transforms.Num());
			for (int32 i = 0; i < Transforms.Num(); ++i)
			{
				GridPositionsScratch.Add(Transforms[i].Location);
				uint8* Group = FactionGroups.Find(Identities[i].Faction);
				if (!Group)
				{
					Group = &FactionGroups.Add(Identities[i].Faction, static_cast<uint8>(FMath::Min(FactionGroups.Num(), 255)));
				}
				GridGroups.Add(*Group);
			}
			SpatialGrid.Rebuild(GridPositionsScratch, GridGroups);
		}

		int32 ActiveUnits = 0;
		for (const FMilUnitHealth& Health : Store.GetHealth())
		{
			ActiveUnits += MilSim::Health::CanAct(Health) ? 1 : 0;
		}
		Profiler.SetCount(EMilSimCounter::ActiveUnits, ActiveUnits);
		Profiler.SetCount(EMilSimCounter::Projectiles, CombatSubsystem->NumProjectilesInFlight());
		Profiler.SetCount(EMilSimCounter::SimLODHigh, SimLODSubsystem->NumAt(EMilSimLOD::High));
		Profiler.SetCount(EMilSimCounter::SimLODMedium, SimLODSubsystem->NumAt(EMilSimLOD::Medium));
		Profiler.SetCount(EMilSimCounter::SimLODLow, SimLODSubsystem->NumAt(EMilSimLOD::Low));
		Profiler.SetCount(EMilSimCounter::AggregatedUnits, AggregationSubsystem->NumFrozenUnits());
	}
	Profiler.EndStep();
	++SimulatedSteps;

	// Speichern jederzeit, Stand am Taktende (SL-M2): Der Schritt ist vollstaendig durchgelaufen, erst jetzt ist
	// der Zustand in sich stimmig. Ein vorgemerkter Spielstand wird deshalb genau hier geschrieben.
	if (UMilSaveSubsystem* Saves = GetWorld() ? GetWorld()->GetSubsystem<UMilSaveSubsystem>() : nullptr)
	{
		if (Saves->HasPendingSave())
		{
			Saves->ProcessPendingSave();
		}
	}
}

TStatId UMilSimulationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMilSimulationSubsystem, STATGROUP_Tickables);
}
