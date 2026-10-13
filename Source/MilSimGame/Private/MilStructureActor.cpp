#include "MilStructureActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"

AMilStructureActor::AMilStructureActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Mesh->SetStaticMesh(Cube.Object);
	}
	// Soldaten stehen im Bauwerk: keine Kollision mit Einheiten/Navigation (Navmesh-Sperren erst bei Sperren, ENG-M4)
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
}

void AMilStructureActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateMesh();
}

void AMilStructureActor::UpdateMesh()
{
	if (!Definition)
	{
		return;
	}
	// PLATZHALTER: Wuerfel 1 m -> Grundriss x Hoehe, auf dem Boden
	const float Visible = FMath::Clamp(BuildProgress, 0.1f, 1.f);
	Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.f / 100.f, Definition->HalfExtent.Y * 2.f / 100.f, FMath::Max(Definition->Height, 10.f) * Visible / 100.f));
}

void AMilStructureActor::SetDestroyedVisual()
{
	if (Definition)
	{
		Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.2f / 100.f, Definition->HalfExtent.Y * 2.2f / 100.f, 0.15f));
	}
	Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(0.1f, 0.1f, 0.1f));
}

void AMilStructureActor::SetVisualProgress(float Progress)
{
	BuildProgress = Progress;
	UpdateMesh();
}

void AMilStructureActor::BeginPlay()
{
	Super::BeginPlay();
	UpdateMesh();
	if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>(); Engineering && Definition)
	{
		const FVector Ground = GetActorLocation() - FVector(0.f, 0.f, FMath::Max(Definition->Height, 10.f) * 0.5f);
		StructureIndex = Engineering->RegisterStructure(*Definition, Ground, GetActorRotation().Yaw, Faction, BuildProgress, this);
	}
}
