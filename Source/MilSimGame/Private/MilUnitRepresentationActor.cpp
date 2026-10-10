#include "MilUnitRepresentationActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilUnitDefinition.h"
#include "MilGameplayTags.h"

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
	BaseColor = Color;
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}

#if WITH_EDITOR
	SetActorLabel(FString::Printf(TEXT("Unit_%s"), *UnitId.ToString()));
#endif
}

void AMilUnitRepresentationActor::SetCondition(const FGameplayTag& Condition)
{
	const bool bDown = Condition == MilSimTags::Condition_Incapacitated || Condition == MilSimTags::Condition_Dead;
	// Liegend: Zylinder um 90 Grad kippen, Mitte knapp ueber dem Boden
	Body->SetRelativeRotation(bDown ? FRotator(90.f, 0.f, 0.f) : FRotator::ZeroRotator);
	Body->SetRelativeLocation(FVector(0.f, 0.f, bDown ? Body->GetRelativeScale3D().X * 50.f : BodyHeight * 0.5f));
	if (BodyMaterial)
	{
		const FLinearColor Color = Condition == MilSimTags::Condition_Dead ? FLinearColor(0.15f, 0.15f, 0.15f)
			: Condition == MilSimTags::Condition_Incapacitated ? BaseColor * 0.35f
			: BaseColor;
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
