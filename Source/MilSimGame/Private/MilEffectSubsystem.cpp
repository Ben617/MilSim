#include "MilEffectSubsystem.h"
#include "MilFxSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilCombatSubsystem.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"

namespace
{
	bool ShowImpacts()
	{
		static const IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.Debug.ShowImpacts"));
		return CVar && CVar->GetInt() != 0;
	}
}

AMilExplosionRingActor::AMilExplosionRingActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Ring = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Ring"));
	SetRootComponent(Ring);
	// GR-M2: Mesh in Start() statt im Konstruktor
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetCanEverAffectNavigation(false);
	Ring->SetCastShadow(false);
}

void AMilExplosionRingActor::Start(float InRadius, const FLinearColor& From, const FLinearColor& To, float InDuration)
{
	// GR-M2: Darstellung ueber den Austauschpunkt
	if (UWorld* W = GetWorld())
	{
		if (UMilVisualSubsystem* Visual = W->GetSubsystem<UMilVisualSubsystem>())
		{
			Visual->ApplyTo(Ring, MilSimTags::Visual_Effect_Impact);
		}
	}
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
	// GR-M2: Mesh in Start() statt im Konstruktor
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
	// GR-M2: Darstellung ueber den Austauschpunkt
	if (UWorld* W = GetWorld())
	{
		if (UMilVisualSubsystem* Visual = W->GetSubsystem<UMilVisualSubsystem>())
		{
			Visual->ApplyTo(Ball, MilSimTags::Visual_Effect_Explosion);
		}
	}
	Seconds = FMath::Max(0.5f, InSeconds);
	Elapsed = 0.f;
	Light->SetAttenuationRadius(FMath::Max(1000.f, InRadius * 2.5f));	// NA-M6: erhellt sichtbar ueber den Meldeumkreis hinaus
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
	LaunchHandle = Combat->OnShellLaunched.AddUObject(this, &UMilEffectSubsystem::HandleShellLaunched);
}

void UMilEffectSubsystem::Deinitialize()
{
	if (UMilCombatSubsystem* Combat = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr)
	{
		Combat->OnExplosion.Remove(ExplosionHandle);
		Combat->OnFlare.Remove(FlareHandle);
		Combat->OnSignal.Remove(SignalHandle);
		Combat->OnShellLaunched.Remove(LaunchHandle);
	}
	Super::Deinitialize();
}

void UMilEffectSubsystem::DrawImpactMarker(const FVector& Location, float Radius) const
{
#if ENABLE_DRAW_DEBUG
	// Leuchtend gruener Zylinder (unbeleuchtete Debug-Linien): Wirkungsradius, mindestens 5 m hoch, 10 s sichtbar; Mittelpunkt markiert
	const float R = FMath::Max(300.f, Radius);
	const float Height = FMath::Max(500.f, R * 0.5f);
	const FColor Green(40, 255, 60);
	DrawDebugCylinder(GetWorld(), Location, Location + FVector(0.f, 0.f, Height), R, 32, Green, false, 10.f, 0, 8.f);
	DrawDebugCircle(GetWorld(), Location + FVector(0.f, 0.f, Height * 0.5f), R, 32, Green, false, 10.f, 0, 8.f, FVector(0, 1, 0), FVector(1, 0, 0), false);
	DrawDebugLine(GetWorld(), Location, Location + FVector(0.f, 0.f, Height * 2.f), Green, false, 10.f, 0, 12.f);
#endif
}

void UMilEffectSubsystem::HandleShellLaunched(const FVector& Muzzle, const FVector& Aim)
{
#if ENABLE_DRAW_DEBUG
	if (ShowImpacts())
	{
		// Abschuss: kleiner gelber Zylinder an der Muendung, Linie in Richtung Ziel (Anfangsstueck)
		const FColor Yellow(255, 220, 40);
		DrawDebugCylinder(GetWorld(), Muzzle - FVector(0.f, 0.f, 100.f), Muzzle + FVector(0.f, 0.f, 300.f), 150.f, 16, Yellow, false, 3.f, 0, 4.f);
		DrawDebugLine(GetWorld(), Muzzle, Muzzle + (Aim - Muzzle).GetSafeNormal() * FMath::Min(3000.0, FVector::Dist(Muzzle, Aim)), Yellow, false, 3.f, 0, 4.f);
	}
#endif
}

void UMilEffectSubsystem::HandleExplosion(const FVector& Location, float Radius)
{
	if (ShowImpacts())
	{
		DrawImpactMarker(Location, Radius);
	}
	// Kapitel FX: Mit Effektkatalog zeigt das Effektsystem die Explosion (Feuerball, Rauch, Truemmer) - der Ring
	// bleibt nur der Rueckfall ohne Katalog
	if (UMilFxSubsystem* Fx = GetWorld()->GetSubsystem<UMilFxSubsystem>(); Fx && Fx->IsActive())
	{
		++EffectsSpawned;
		return;
	}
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
