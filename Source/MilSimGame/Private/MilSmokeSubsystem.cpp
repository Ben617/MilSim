#include "MilSmokeSubsystem.h"
#include "MilFxSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "MilScenarioSettingsActor.h"
#include "MilSimSettings.h"
#include "MilSimLog.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"

namespace
{
	// Lage der Kugeln relativ zur Wolke (x/y in Radien, z in Hoehen), Groesse in Radien
	const FVector4f PuffLayout[] = {
		FVector4f(0.f, 0.f, 0.45f, 0.75f), FVector4f(0.45f, 0.2f, 0.35f, 0.55f), FVector4f(-0.4f, 0.3f, 0.35f, 0.55f),
		FVector4f(0.1f, -0.45f, 0.3f, 0.55f), FVector4f(-0.2f, -0.1f, 0.75f, 0.5f) };
}

AMilSmokeActor::AMilSmokeActor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// GR-M2: Kugel und halbtransparentes Material kommen aus dem Darstellungssatz
	// MilSim.Visual.Smoke und werden beim ersten UpdateCloud gesetzt - im Konstruktor gibt es
	// keine Welt und damit kein UMilVisualSubsystem.
	for (int32 k = 0; k < UE_ARRAY_COUNT(PuffLayout); ++k)
	{
		UStaticMeshComponent* Puff = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Puff%d"), k));
		Puff->SetupAttachment(RootComponent);
		Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Puff->SetCanEverAffectNavigation(false);
		Puff->SetCastShadow(false);
		Puffs.Add(Puff);
	}
}

void AMilSmokeActor::UpdateCloud(const MilSim::Smoke::FCloud& Cloud)
{
	if (Materials.IsEmpty())
	{
		// GR-M2: erst die Darstellung aus dem Satz, dann das dynamische Material davon ableiten -
		// sonst haengt die Deckkraft an einem Material, das gleich ersetzt wird.
		UMilVisualSubsystem* Visual = GetWorld() ? GetWorld()->GetSubsystem<UMilVisualSubsystem>() : nullptr;
		for (UStaticMeshComponent* Puff : Puffs)
		{
			if (Visual)
			{
				Visual->ApplyTo(Puff, MilSimTags::Visual_Smoke);
			}
			Materials.Add(Puff->CreateDynamicMaterialInstance(0));
		}
	}
	SetActorLocation(Cloud.Center);
	// Kapitel FX: Mit Effektkatalog zeigt das Effektsystem die Wolke als Rauch; die Kugeln bleiben der Rueckfall
	if (UMilFxSubsystem* Fx = GetWorld() ? GetWorld()->GetSubsystem<UMilFxSubsystem>() : nullptr; Fx && Fx->IsActive())
	{
		for (UStaticMeshComponent* Puff : Puffs)
		{
			Puff->SetVisibility(false);
		}
		return;
	}
	for (int32 k = 0; k < Puffs.Num(); ++k)
	{
		const FVector4f& L = PuffLayout[k];
		// Basisform: Kugel mit 100 cm Durchmesser
		Puffs[k]->SetRelativeLocation(FVector(L.X * Cloud.Radius, L.Y * Cloud.Radius, L.Z * Cloud.Height));
		Puffs[k]->SetRelativeScale3D(FVector(L.W * Cloud.Radius * 2.f / 100.f));
		if (Materials[k])
		{
			Materials[k]->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.75f, 0.72f));
			Materials[k]->SetScalarParameterValue(TEXT("Opacity"), 0.85f * Cloud.Density);
		}
	}
}

bool UMilSmokeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

FVector UMilSmokeSubsystem::GetWindVelocity() const
{
	const AMilScenarioSettingsActor* Settings = AMilScenarioSettingsActor::Find(GetWorld());
	return Settings ? Settings->GetWindVelocity() : FVector(100.f, 0.f, 0.f); // Standard: 1 m/s nach +X
}

int32 UMilSmokeSubsystem::AddCloud(const FVector& Location, float MaxRadius)
{
	MilSim::Smoke::FCloud& Cloud = Clouds.AddDefaulted_GetRef();
	Cloud.Center = Location;
	Cloud.MaxRadius = MaxRadius;
	Cloud.Id = NextId++;
	MilSim::Smoke::Advance(Cloud, 0.f, FVector::ZeroVector, GetDefault<UMilSimSettings>()->Smoke);
	AMilSmokeActor* Actor = nullptr;
	if (GetWorld()->WorldType == EWorldType::Game || GetWorld()->WorldType == EWorldType::PIE)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Actor = GetWorld()->SpawnActor<AMilSmokeActor>(AMilSmokeActor::StaticClass(), FTransform(Location), Params);
		if (Actor)
		{
			Actor->UpdateCloud(Cloud);
		}
	}
	Actors.Add(Actor);
	UE_LOG(LogMilSim, Log, TEXT("Nebelwolke %d bei %s (%.0f m)"), Cloud.Id, *Location.ToCompactString(), MaxRadius / 100.f);
	return Cloud.Id;
}

void UMilSmokeSubsystem::SimulateStep(float StepSeconds)
{
	if (Clouds.IsEmpty())
	{
		return;
	}
	const FMilSmokeParams& Params = GetDefault<UMilSimSettings>()->Smoke;
	const FVector Wind = GetWindVelocity();
	++StepCounter;
	for (int32 c = Clouds.Num() - 1; c >= 0; --c)
	{
		if (!MilSim::Smoke::Advance(Clouds[c], StepSeconds, Wind, Params))
		{
			if (Actors[c])
			{
				Actors[c]->Destroy();
			}
			Clouds.RemoveAt(c);
			Actors.RemoveAt(c);
			continue;
		}
		// Darstellung mit 5 Hz, gestaffelt nach Wolke (Simulation weiter mit 20 Hz)
		if (Actors[c] && (StepCounter + Clouds[c].Id) % VisualUpdateSteps == 0)
		{
			Actors[c]->UpdateCloud(Clouds[c]);
		}
	}
}

bool UMilSmokeSubsystem::BlocksSight(const FVector& From, const FVector& To) const
{
	if (Clouds.IsEmpty())
	{
		return false;
	}
	const FMilSmokeParams& Params = GetDefault<UMilSimSettings>()->Smoke;
	for (const MilSim::Smoke::FCloud& Cloud : Clouds)
	{
		if (MilSim::Smoke::BlocksSegment(Cloud, From, To, Params))
		{
			return true;
		}
	}
	return false;
}
