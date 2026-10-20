#include "MilStructureActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "NavigationSystem.h"
#include "MilNavAreas.h"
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
	NavBox = CreateDefaultSubobject<UBoxComponent>(TEXT("NavBox"));
	NavBox->SetupAttachment(Mesh);
	NavBox->SetAbsolute(false, false, true); // Groesse unabhaengig von der Mesh-Skalierung
	NavBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NavBox->SetCanEverAffectNavigation(false);
	Openings = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Openings"));
	Openings->SetupAttachment(Mesh);
	Openings->SetAbsolute(false, false, true);
	if (Cube.Succeeded())
	{
		Openings->SetStaticMesh(Cube.Object);
	}
	Openings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Openings->SetCanEverAffectNavigation(false);
	Openings->SetCastShadow(false);
}

bool AMilStructureActor::ApplyNavigation(bool bActive)
{
	const bool bNav = bActive && Definition && (Definition->ObstacleNav != EMilObstacleNav::None || Definition->bSolid);
	if (NavBox->CanEverAffectNavigation() == bNav)
	{
		return false;
	}
	NavBox->bDynamicObstacle = bNav;
	if (bNav)
	{
		NavBox->SetBoxExtent(FVector(Definition->HalfExtent.X, Definition->HalfExtent.Y, FMath::Max(Definition->GetTotalHeight(), 100.f)));
		switch (Definition->bSolid ? EMilObstacleNav::Blocked : Definition->ObstacleNav)
		{
		case EMilObstacleNav::VehicleBlocked: NavBox->SetAreaClassOverride(UMilNavArea_VehicleBlocked::StaticClass()); break;
		case EMilObstacleNav::Costly: NavBox->SetAreaClassOverride(UMilNavArea_Wire::StaticClass()); break;
		default: NavBox->SetAreaClassOverride(UNavArea_Null::StaticClass()); break;
		}
		NavBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		NavBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	}
	else
	{
		NavBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	NavBox->SetCanEverAffectNavigation(bNav);
	return true;
}

void AMilStructureActor::SetObstacleActive(bool bActive)
{
	if (ApplyNavigation(bActive))
	{
		FNavigationSystem::UpdateComponentData(*NavBox);
	}
}

void AMilStructureActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateMesh();
	ApplyNavigation(BuildProgress >= 1.f); // Szenario: fertige Sperre wirkt schon beim Navmesh-Aufbau
}

void AMilStructureActor::UpdateMesh()
{
	if (!Definition)
	{
		return;
	}
	// PLATZHALTER: Wuerfel 1 m -> Grundriss x Hoehe, auf dem Boden
	const float Visible = FMath::Clamp(BuildProgress, 0.1f, 1.f);
	const float TotalHeight = FMath::Max(Definition->GetTotalHeight(), 10.f);
	Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.f / 100.f, Definition->HalfExtent.Y * 2.f / 100.f, TotalHeight * Visible / 100.f));
	// Gebaeude (H-M1): Waende sperren Sicht und Schuesse (WorldStatic-Abfragen), keine Physik
	if (Definition->bSolid || Definition->bBlocksSight)
	{
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCanEverAffectNavigation(false); // Navmesh nur ueber die NavBox (bSolid bzw. ObstacleNav)
	}
	if (Definition->PlaceholderColor.A > 0.f)
	{
		Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Definition->PlaceholderColor.R, Definition->PlaceholderColor.G, Definition->PlaceholderColor.B));
	}
	// Marken an Fenstern/Tueren (relativ zum Mittelpunkt des Wuerfels, Weltmassstab)
	Openings->ClearInstances();
	if (Definition->Floors > 0)
	{
		for (const FMilStructureSlot& Slot : Definition->Slots)
		{
			if (Slot.Kind != EMilSlotKind::Window && Slot.Kind != EMilSlotKind::Door)
			{
				continue;
			}
			const FVector Local(Slot.Offset.X, Slot.Offset.Y, Slot.Floor * Definition->FloorHeight + (Slot.Kind == EMilSlotKind::Door ? 100.f : 150.f) - TotalHeight * 0.5f);
			const FVector Size = Slot.Kind == EMilSlotKind::Door ? FVector(0.3f, 1.0f, 2.0f) : FVector(0.3f, 0.9f, 0.9f);
			Openings->AddInstance(FTransform(FRotator(0.f, Slot.Yaw, 0.f), Local, Size));
		}
		Openings->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(0.05f, 0.05f, 0.08f));
	}
}

void AMilStructureActor::SetDestroyedVisual()
{
	if (Definition)
	{
		Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.2f / 100.f, Definition->HalfExtent.Y * 2.2f / 100.f, 0.15f));
		Openings->ClearInstances();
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
		const FVector Ground = GetActorLocation() - FVector(0.f, 0.f, FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f);
		StructureIndex = Engineering->RegisterStructure(*Definition, Ground, GetActorRotation().Yaw, Faction, BuildProgress, this);
	}
}

void AMilStructureActor::SetRubble()
{
	if (!Definition)
	{
		return;
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.2f / 100.f, Definition->HalfExtent.Y * 2.2f / 100.f, 1.2f));
	Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(0.25f, 0.22f, 0.2f));
	Openings->ClearInstances();
	NavBox->bDynamicObstacle = true;
	NavBox->SetBoxExtent(FVector(Definition->HalfExtent.X * 1.1f, Definition->HalfExtent.Y * 1.1f, 200.f));
	NavBox->SetAreaClassOverride(UMilNavArea_VehicleBlocked::StaticClass());
	NavBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	NavBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	NavBox->SetCanEverAffectNavigation(true);
	FNavigationSystem::UpdateComponentData(*NavBox);
}

void AMilStructureActor::SetStandingFloors(int32 Floors)
{
	if (!Definition || Definition->Floors <= 0)
	{
		return;
	}
	// Wuerfel auf die stehenden Geschosse kuerzen (Mittelpunkt sinkt mit), Marken oben entfernen
	const float Full = Definition->GetTotalHeight();
	const float Standing = FMath::Clamp(Floors, 1, Definition->Floors) * Definition->FloorHeight;
	Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.f / 100.f, Definition->HalfExtent.Y * 2.f / 100.f, Standing / 100.f));
	AddActorWorldOffset(FVector(0.f, 0.f, -(Full - Standing) * 0.5f));
	Openings->ClearInstances();
	for (const FMilStructureSlot& Slot : Definition->Slots)
	{
		if ((Slot.Kind == EMilSlotKind::Window || Slot.Kind == EMilSlotKind::Door) && Slot.Floor < Floors)
		{
			const FVector Local(Slot.Offset.X, Slot.Offset.Y, Slot.Floor * Definition->FloorHeight + (Slot.Kind == EMilSlotKind::Door ? 100.f : 150.f) - Standing * 0.5f);
			const FVector Size = Slot.Kind == EMilSlotKind::Door ? FVector(0.3f, 1.0f, 2.0f) : FVector(0.3f, 0.9f, 0.9f);
			Openings->AddInstance(FTransform(FRotator(0.f, Slot.Yaw, 0.f), Local, Size));
		}
	}
}

void AMilStructureActor::SetCutaway(bool bCut)
{
	if (bCutaway == bCut || !Definition || Definition->Floors <= 0)
	{
		return;
	}
	bCutaway = bCut;
	if (bCut && !FloorPlan)
	{
		// Grundriss des Erdgeschosses (Generator H2-M3): je Raum vier niedrige Wandstuecke (PLATZHALTER)
		FloorPlan = NewObject<UInstancedStaticMeshComponent>(this, TEXT("FloorPlan"), RF_Transient);
		FloorPlan->SetupAttachment(Mesh);
		FloorPlan->SetAbsolute(false, false, true);
		FloorPlan->SetStaticMesh(Mesh->GetStaticMesh());
		FloorPlan->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		FloorPlan->SetCanEverAffectNavigation(false);
		FloorPlan->SetCastShadow(false);
		FloorPlan->RegisterComponent();
		const float Bottom = -Mesh->GetRelativeScale3D().Z * 50.f;
		constexpr float WallHeight = 120.f, Thickness = 20.f;
		for (const FMilBuildingRoom& Room : Definition->GetLayout().Rooms)
		{
			if (Room.Floor != 0)
			{
				continue;
			}
			const FVector2D Size = Room.Max - Room.Min;
			const FVector2D C = Room.Center();
			const float Z = Bottom + WallHeight * 0.5f;
			FloorPlan->AddInstance(FTransform(FRotator::ZeroRotator, FVector(C.X, Room.Min.Y, Z), FVector(Size.X, Thickness, WallHeight) / 100.f));
			FloorPlan->AddInstance(FTransform(FRotator::ZeroRotator, FVector(C.X, Room.Max.Y, Z), FVector(Size.X, Thickness, WallHeight) / 100.f));
			FloorPlan->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Room.Min.X, C.Y, Z), FVector(Thickness, Size.Y, WallHeight) / 100.f));
			FloorPlan->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Room.Max.X, C.Y, Z), FVector(Thickness, Size.Y, WallHeight) / 100.f));
		}
		FloorPlan->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Definition->PlaceholderColor.R, Definition->PlaceholderColor.G, Definition->PlaceholderColor.B) * 0.8f);
	}
	// Wuerfel nur unsichtbar (Kollision fuer Sicht und Schuss bleibt), Marken mit
	Mesh->SetVisibility(!bCut, false);
	Openings->SetVisibility(!bCut);
	if (FloorPlan)
	{
		FloorPlan->SetVisibility(bCut);
	}
}

void AMilStructureActor::SetFireVisual(float Intensity)
{
	if (Intensity <= 0.f)
	{
		if (Flames)
		{
			Flames->SetVisibility(false);
		}
		return;
	}
	if (!Flames)
	{
		Flames = NewObject<UStaticMeshComponent>(this, TEXT("Flames"), RF_Transient);
		Flames->SetupAttachment(Mesh);
		Flames->SetAbsolute(false, false, true);
		Flames->SetStaticMesh(Mesh->GetStaticMesh());
		Flames->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Flames->SetCanEverAffectNavigation(false);
		Flames->SetCastShadow(false);
		Flames->RegisterComponent();
		Flames->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(1.f, 0.35f, 0.05f));
	}
	const FVector2D Half = Definition ? Definition->HalfExtent : FVector2D(100.f);
	const float Height = 100.f + 300.f * Intensity;
	Flames->SetVisibility(true);
	Flames->SetRelativeScale3D(FVector(Half.X * 1.6f * Intensity / 100.f, Half.Y * 1.6f * Intensity / 100.f, Height / 100.f));
	Flames->SetWorldLocation(Mesh->Bounds.Origin + FVector(0.f, 0.f, Mesh->Bounds.BoxExtent.Z + Height * 0.5f)); // Dach (Elternskalierung umgehen)
}
