#include "MilEffectSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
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

void AMilExplosionRingActor::Start(float InRadius, const FLinearColor& From, const FLinearColor& To, float InDuration)
{
	Radius = FMath::Max(100.f, InRadius);
	Elapsed = 0.f;
	Duration = FMath::Max(0.1f, InDuration);
	ColorFrom = From;
	ColorTo = To;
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
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor::LerpUsingHSV(ColorFrom, ColorTo, Alpha));
	}
}

AMilFlareActor::AMilFlareActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	SetRootComponent(Ball);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Ball->SetStaticMesh(SphereMesh.Object);
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ball->SetCanEverAffectNavigation(false);
	Ball->SetCastShadow(false);
	Ball->SetWorldScale3D(FVector(0.6f));
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Ball);
	Light->SetLightColor(FLinearColor(1.f, 0.95f, 0.8f));
	Light->SetCastShadows(false);
}

void AMilFlareActor::Start(float InRadius, float InSeconds)
{
	Seconds = FMath::Max(0.5f, InSeconds);
	Elapsed = 0.f;
	Light->SetAttenuationRadius(FMath::Max(1000.f, InRadius * 1.5f));
	Light->SetIntensity(200000.f);
	if (UMaterialInstanceDynamic* Material = Ball->CreateDynamicMaterialInstance(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 1.f, 0.85f));
	}
}

void AMilFlareActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;
	if (Elapsed >= Seconds)
	{
		Destroy();
		return;
	}
	// Sinkt langsam (Fallschirm), flackert und wird zum Ende schwaecher
	AddActorWorldOffset(FVector(0.f, 0.f, -150.f * DeltaSeconds));
	const float Fade = FMath::Clamp((Seconds - Elapsed) / 2.f, 0.f, 1.f);
	Light->SetIntensity(200000.f * Fade * (0.85f + 0.15f * FMath::Sin(Elapsed * 23.f)));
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
	FlareHandle = Combat->OnFlare.AddUObject(this, &UMilEffectSubsystem::HandleFlare);
	SignalHandle = Combat->OnSignal.AddUObject(this, &UMilEffectSubsystem::HandleSignal);
}

void UMilEffectSubsystem::Deinitialize()
{
	if (UMilCombatSubsystem* Combat = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr)
	{
		Combat->OnExplosion.Remove(ExplosionHandle);
		Combat->OnFlare.Remove(FlareHandle);
		Combat->OnSignal.Remove(SignalHandle);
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

void UMilEffectSubsystem::HandleFlare(const FVector& Location, float Radius, float Seconds)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AMilFlareActor* Effect = GetWorld()->SpawnActor<AMilFlareActor>(AMilFlareActor::StaticClass(), FTransform(Location), Params))
	{
		Effect->Start(Radius, Seconds);
		++EffectsSpawned;
	}
}

void UMilEffectSubsystem::HandleSignal(const FVector& Location, float Seconds)
{
	// Signal: gruener Ring am markierten Ort (PLATZHALTER fuer farbigen Rauch)
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AMilExplosionRingActor* Effect = GetWorld()->SpawnActor<AMilExplosionRingActor>(AMilExplosionRingActor::StaticClass(), FTransform(Location), Params))
	{
		Effect->Start(800.f, FLinearColor(0.2f, 1.f, 0.3f), FLinearColor(0.f, 0.4f, 0.1f), FMath::Min(Seconds, 4.f));
		++EffectsSpawned;
	}
}
