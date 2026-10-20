#include "MilScenarioSpawner.h"
#include "Misc/AutomationTest.h"
#include "Components/BillboardComponent.h"
#include "Components/ArrowComponent.h"
#include "Engine/World.h"
#include "MilCrewSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimLog.h"
#include "MilScenarioSubsystem.h"

AMilScenarioSpawner::AMilScenarioSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Billboard = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Billboard")))
	{
		Billboard->SetupAttachment(GetRootComponent());
	}
	if (UArrowComponent* Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Facing")))
	{
		Arrow->SetupAttachment(GetRootComponent());
		Arrow->ArrowSize = 3.f;
	}
#endif
}

void AMilScenarioSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority() || (GIsAutomationTesting && !bSpawnInAutomationTests))
	{
		return;
	}
	// Gefechtsaufstellung aus dem Menue (F1-M1): die Aufstellung bestimmt die Kraefte
	bool bSuppress = false;
	if (const UMilGameInstance* GameInstance = Cast<UMilGameInstance>(GetGameInstance()); GameInstance && GameInstance->ShouldBuildIn(GetWorld(), &bSuppress) && bSuppress)
	{
		return;
	}
	if (!Template)
	{
		UE_LOG(LogMilSimOrg, Warning, TEXT("%s: kein Template gesetzt."), *GetName());
		return;
	}
	if (UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>())
	{
		SpawnedOrg = Orgs->SpawnFromTemplate(*Template, Faction, GetActorTransform(), UnitSpacing);
		if (UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>())
		{
			Formations->SnapOrgToFormation(SpawnedOrg, GetActorTransform());
		}
		if (bMountOnSpawn)
		{
			if (UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>())
			{
				Crew->MountImmediately(SpawnedOrg);
			}
		}
	}
}
