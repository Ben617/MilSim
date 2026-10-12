#include "MilEffectSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilCombatSubsystem.h"

AMilExplosionRingActor::AMilExplosionRingActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Ring = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Ring"));
	SetRootComponent(Ring);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Ring->SetStaticMesh(CubeMesh.Object);
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetCanEverAffectNavigation(false);
	Ring->SetCastShadow(false);
}

void AMilExplosionRingActor::Start(float InRadius)
{
	Radius = FMath::Max(100.f, InRadius);
	Elapsed = 0.f;
	Material = Ring->CreateDynamicMaterialInstance(0);
	for (int32 k = 0; k < Segments; ++k)
	{
		Ring->AddInstance(FTransform::Identity);
	}
	UpdateRing(0.f);
}

void AMilExplosionRingActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	const float Alpha = Elapsed / Duration;
	if (Alpha >= 1.f)
	{
		Destroy();
		return;
	}
	UpdateRing(Alpha);
}

void AMilExplosionRingActor::UpdateRing(float Alpha)
{
	// Ring dehnt sich vom kleinen Kern bis zum Wirkungsradius aus, Wuerfel werden kleiner, Farbe von gelb zu dunkelrot
	const float Current = Radius * FMath::Lerp(0.15f, 1.f, FMath::Sqrt(Alpha));
	const float Size = FMath::Lerp(0.6f, 0.1f, Alpha);
	for (int32 k = 0; k < Segments; ++k)
	{
		const float Angle = 2.f * UE_PI * k / Segments;
		const FVector Offset(FMath::Cos(Angle) * Current, FMath::Sin(Angle) * Current, 30.f);
		Ring->UpdateInstanceTransform(k, FTransform(FRotator(0.f, FMath::RadiansToDegrees(Angle), 0.f), Offset, FVector(Size)), false, k == Segments - 1, true);
	}
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.85f, 0.2f), FLinearColor(0.35f, 0.05f, 0.f), Alpha));
	}
}

bool UMilEffectSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilEffectSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UMilCombatSubsystem* Combat = Collection.InitializeDependency<UMilCombatSubsystem>();
	ExplosionHandle = Combat->OnExplosion.AddUObject(this, &UMilEffectSubsystem::HandleExplosion);
}

void UMilEffectSubsystem::Deinitialize()
{
	if (UMilCombatSubsystem* Combat = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr)
	{
		Combat->OnExplosion.Remove(ExplosionHandle);
	}
	Super::Deinitialize();
}

void UMilEffectSubsystem::HandleExplosion(const FVector& Location, float Radius)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AMilExplosionRingActor* Effect = GetWorld()->SpawnActor<AMilExplosionRingActor>(AMilExplosionRingActor::StaticClass(), FTransform(Location), Params))
	{
		Effect->Start(Radius);
		++EffectsSpawned;
	}
}
