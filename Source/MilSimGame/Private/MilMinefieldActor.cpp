#include "MilMinefieldActor.h"
#include "Engine/World.h"
#include "MilEngineeringSubsystem.h"

AMilMinefieldActor::AMilMinefieldActor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetHidden(true);
}

void AMilMinefieldActor::BeginPlay()
{
	Super::BeginPlay();
	if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
	{
		FMilMinefieldState Field;
		Field.Location = GetActorLocation();
		Field.Yaw = GetActorRotation().Yaw;
		Field.HalfExtent = HalfExtent;
		Field.Faction = Faction;
		Field.DensityPerMeter = DensityPerMeter;
		Field.Mines = Mines;
		Field.Actor = this;
		MinefieldIndex = Engineering->RegisterMinefield(Field);
	}
}
