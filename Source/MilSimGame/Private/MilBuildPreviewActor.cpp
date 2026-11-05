#include "MilBuildPreviewActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilStructure.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"
#include "Engine/World.h"

AMilBuildPreviewActor::AMilBuildPreviewActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// GR-M2: Quader und halbtransparentes Material kommen aus dem Darstellungssatz
	// MilSim.Visual.BuildPreview, gesetzt beim ersten Anzeigen (im Konstruktor gibt es keine Welt).
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	SetActorHiddenInGame(true);
}

void AMilBuildPreviewActor::ShowAt(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, bool bValid)
{
	ShowArea(Definition.HalfExtent, FMath::Clamp(Definition.Height, 20.f, 120.f), Location, Yaw, bValid);
}

void AMilBuildPreviewActor::ShowArea(const FVector2D& HalfExtent, float Height, const FVector& Location, float Yaw, bool bValid)
{
	// GR-M2: Darstellung einmalig aus dem Satz holen
	if (!bVisualApplied)
	{
		bVisualApplied = true;
		if (UWorld* W = GetWorld())
		{
			if (UMilVisualSubsystem* Visual = W->GetSubsystem<UMilVisualSubsystem>())
			{
				Visual->ApplyTo(Mesh, MilSimTags::Visual_BuildPreview);
			}
		}
	}
	if (!Material)
	{
		Material = Mesh->CreateDynamicMaterialInstance(0);
	}
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), bValid ? FLinearColor(0.1f, 0.9f, 0.2f) : FLinearColor(0.95f, 0.1f, 0.1f));
		Material->SetScalarParameterValue(TEXT("Opacity"), 0.45f);
	}
	Mesh->SetRelativeScale3D(FVector(HalfExtent.X * 2.f / 100.f, HalfExtent.Y * 2.f / 100.f, Height / 100.f));
	SetActorLocationAndRotation(Location + FVector(0.f, 0.f, Height * 0.5f), FRotator(0.f, Yaw, 0.f));
	SetActorHiddenInGame(false);
}

void AMilBuildPreviewActor::HidePreview()
{
	SetActorHiddenInGame(true);
}
