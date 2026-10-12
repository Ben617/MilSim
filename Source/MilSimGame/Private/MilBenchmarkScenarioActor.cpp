#include "MilBenchmarkScenarioActor.h"
#include "Components/BillboardComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"

AMilBenchmarkScenarioActor::AMilBenchmarkScenarioActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Billboard = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Billboard")))
	{
		Billboard->SetupAttachment(GetRootComponent());
	}
#endif
}

void AMilBenchmarkScenarioActor::BeginPlay()
{
	Super::BeginPlay();
	if (!bSpawnOnBeginPlay || !HasAuthority() || GIsAutomationTesting)
	{
		return;
	}
	UMilBenchmarkSubsystem* Bench = GetWorld()->GetSubsystem<UMilBenchmarkSubsystem>();
	UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	if (!Bench || !Simulation || Bench->HasSpawnedForces())
	{
		return;
	}
	Simulation->ResetStepPhase();
	const UMilOrgTemplate* MechTemplate = Scenario == EMilBenchmarkScenario::Mech ? GetDefault<UMilSimSettings>()->BenchmarkMechTemplate.LoadSynchronous() : nullptr;
	const int32 Spawned = Bench->SpawnForces(Soldiers, Scenario == EMilBenchmarkScenario::Far
		? UMilBenchmarkSubsystem::FarFrontDistance : UMilBenchmarkSubsystem::FrontDistance, MechTemplate);
	Bench->IssueScenarioOrders(Scenario);
	UE_LOG(LogMilSim, Log, TEXT("%s: Lastszenario %s mit %d Soldaten erzeugt."), *GetName(), UMilBenchmarkSubsystem::ScenarioName(Scenario), Spawned);
}
