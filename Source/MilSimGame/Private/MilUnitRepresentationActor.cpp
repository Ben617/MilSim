#include "MilUnitRepresentationActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilUnitDefinition.h"

AMilUnitRepresentationActor::AMilUnitRepresentationActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Body->SetStaticMesh(CylinderMesh.Object);
	}

	// Nur Abfragen (Klick-Trace ueber Visibility), keine Physik, kein Einfluss auf Navigation
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Body->SetCanEverAffectNavigation(false);
	Body->SetGenerateOverlapEvents(false);
}

void AMilUnitRepresentationActor::InitializeRepresentation(FMilUnitId InUnitId, const FMilUnitStats& Stats, const FLinearColor& Color)
{
	UnitId = InUnitId;

	// Basiszylinder: 100 cm Durchmesser, 100 cm Hoehe, Pivot in der Mitte -> Unterkante auf Actor-Ursprung
	const float Diameter = Stats.Radius * 2.f;
	Body->SetRelativeScale3D(FVector(Diameter / 100.f, Diameter / 100.f, BodyHeight / 100.f));
	Body->SetRelativeLocation(FVector(0.f, 0.f, BodyHeight * 0.5f));

	if (!BodyMaterial)
	{
		BodyMaterial = Body->CreateDynamicMaterialInstance(0);
	}
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}

#if WITH_EDITOR
	SetActorLabel(FString::Printf(TEXT("Unit_%s"), *UnitId.ToString()));
#endif
}
