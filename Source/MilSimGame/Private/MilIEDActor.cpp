#include "MilIEDActor.h"
#include "Engine/World.h"
#include "MilEngineeringSubsystem.h"

AMilIEDActor::AMilIEDActor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetHidden(true);
}

void AMilIEDActor::BeginPlay()
{
	Super::BeginPlay();
	if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
	{
		FMilIEDState Device;
		Device.Location = GetActorLocation();
		Device.Faction = Faction;
		Device.Trigger = bProximityTrigger ? EMilIEDTrigger::Proximity : EMilIEDTrigger::Vehicle;
		Device.TriggerRadius = TriggerRadius;
		Device.Actor = this;
		IEDIndex = Engineering->RegisterIED(Device);
	}
}
