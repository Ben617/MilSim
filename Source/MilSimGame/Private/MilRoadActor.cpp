#include "MilRoadActor.h"
#include "AI/NavigationSystemBase.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MilNavAreas.h"
#include "MilSimSettings.h"
#include "MilSurfaceSubsystem.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"

AMilRoadActor::AMilRoadActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Points = { FVector::ZeroVector, FVector(5000.f, 0.f, 0.f) };
}

float AMilRoadActor::GetWidth() const
{
	if (Width > 0.f)
	{
		return Width;
	}
	switch (RoadClass)
	{
	case EMilRoadClass::Highway: return 1200.f;
	case EMilRoadClass::Town: return 600.f;
	case EMilRoadClass::Track: return 400.f;
	default: return 700.f;
	}
}

void AMilRoadActor::GetWorldPoints(TArray<FVector>& Out) const
{
	Out.Reset();
	for (const FVector& P : Points)
	{
		Out.Add(GetActorTransform().TransformPosition(P));
	}
}

void AMilRoadActor::BuildSegmentGrid() const
{
	WorldPoints2D.Reset(Points.Num());
	SegmentCells.Reset();
	GridTransform = GetActorTransform();
	for (const FVector& P : Points)
	{
		const FVector World = GridTransform.TransformPosition(P);
		WorldPoints2D.Add(FVector2D(World.X, World.Y));
	}
	// Jedes Teilstueck in alle Zellen eintragen, die sein um die halbe Breite vergroessertes Rechteck beruehrt.
	// Damit findet eine Abfrage in ihrer Zelle jedes Teilstueck, das sie treffen kann.
	const float Half = GetWidth() * 0.5f;
	for (int32 k = 0; k + 1 < WorldPoints2D.Num(); ++k)
	{
		const FVector2D A = WorldPoints2D[k], B = WorldPoints2D[k + 1];
		const int32 X0 = FMath::FloorToInt((FMath::Min(A.X, B.X) - Half) / SegmentCellSize);
		const int32 X1 = FMath::FloorToInt((FMath::Max(A.X, B.X) + Half) / SegmentCellSize);
		const int32 Y0 = FMath::FloorToInt((FMath::Min(A.Y, B.Y) - Half) / SegmentCellSize);
		const int32 Y1 = FMath::FloorToInt((FMath::Max(A.Y, B.Y) + Half) / SegmentCellSize);
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			for (int32 X = X0; X <= X1; ++X)
			{
				SegmentCells.FindOrAdd(FIntPoint(X, Y)).Add(k);
			}
		}
	}
	bSegmentGridValid = true;
}

bool AMilRoadActor::Contains(const FVector& Location) const
{
	if (!bSegmentGridValid || !GridTransform.Equals(GetActorTransform(), 1.f))
	{
		BuildSegmentGrid();
	}
	const FVector2D Here(Location.X, Location.Y);
	const TArray<int32>* Segments = SegmentCells.Find(FIntPoint(FMath::FloorToInt(Here.X / SegmentCellSize), FMath::FloorToInt(Here.Y / SegmentCellSize)));
	if (!Segments)
	{
		return false;
	}
	const float HalfSq = FMath::Square(GetWidth() * 0.5f);
	for (const int32 k : *Segments)
	{
		const FVector2D Closest = FMath::ClosestPointOnSegment2D(Here, WorldPoints2D[k], WorldPoints2D[k + 1]);
		if (FVector2D::DistSquared(Closest, Here) <= HalfSq)
		{
			return true;
		}
	}
	return false;
}

void AMilRoadActor::Rebuild()
{
	bSegmentGridValid = false;
	for (UBoxComponent* Box : NavBoxes) { if (Box) { Box->DestroyComponent(); } }
	for (UStaticMeshComponent* Mesh : Surfaces) { if (Mesh) { Mesh->DestroyComponent(); } }
	NavBoxes.Reset();
	Surfaces.Reset();
	// GR-M2: Strassenbelag ueber den Austauschpunkt
	UMilVisualSubsystem* Visual = GetWorld() ? GetWorld()->GetSubsystem<UMilVisualSubsystem>() : nullptr;
	UStaticMesh* Plane = Visual ? Visual->ResolveMesh(MilSimTags::Visual_Road) : nullptr;
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	const float W = GetWidth();
	for (int32 k = 0; k + 1 < Points.Num(); ++k)
	{
		const FVector A = Points[k], B = Points[k + 1];
		const FVector Mid = (A + B) * 0.5f;
		const float Length = static_cast<float>(FVector::Dist2D(A, B)) + W * 0.5f; // Ueberlappung an den Knicken
		const FRotator Rotation(0.f, (B - A).GetSafeNormal2D().Rotation().Yaw, 0.f);
		UBoxComponent* Box = NewObject<UBoxComponent>(this, *FString::Printf(TEXT("RoadNav%d"), k), RF_Transient);
		Box->SetupAttachment(Root);
		Box->SetRelativeLocation(Mid + FVector(0.f, 0.f, 50.f));
		Box->SetRelativeRotation(Rotation);
		Box->SetBoxExtent(FVector(Length * 0.5f, W * 0.5f, 150.f));
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->bDynamicObstacle = true;
		Box->SetAreaClassOverride(UMilNavArea_Road::StaticClass());
		Box->SetCanEverAffectNavigation(true);
		Box->RegisterComponent();
		NavBoxes.Add(Box);
		if (Plane)
		{
			UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("RoadSurface%d"), k), RF_Transient);
			Mesh->SetupAttachment(Root);
			Mesh->SetStaticMesh(Plane);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCanEverAffectNavigation(false);
			Mesh->SetCastShadow(false);
			Mesh->SetRelativeLocation(Mid + FVector(0.f, 0.f, 2.f));
			Mesh->SetRelativeRotation(Rotation);
			Mesh->SetRelativeScale3D(FVector(Length / 100.f, W / 100.f, 1.f));
			if (UMaterialInterface* Base = Settings->WaterMaterial.LoadSynchronous())
			{
				Mesh->SetMaterial(0, Base);
			}
			Mesh->RegisterComponent();
			if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
			{
				Material->SetVectorParameterValue(TEXT("Color"), RoadClass == EMilRoadClass::Track ? FLinearColor(0.45f, 0.38f, 0.28f) : FLinearColor(0.22f, 0.22f, 0.24f));
				Material->SetScalarParameterValue(TEXT("Opacity"), 1.f);
			}
			Surfaces.Add(Mesh);
		}
	}
}

void AMilRoadActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void AMilRoadActor::BeginPlay()
{
	Super::BeginPlay();
	if (NavBoxes.Num() + 1 != Points.Num())
	{
		Rebuild();
	}
	for (UBoxComponent* Box : NavBoxes)
	{
		FNavigationSystem::UpdateComponentData(*Box);
	}
	if (UMilSurfaceSubsystem* SurfaceSubsystem = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>())
	{
		SurfaceSubsystem->RegisterRoad(this);
	}
}

void AMilRoadActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMilSurfaceSubsystem* SurfaceSubsystem = GetWorld() ? GetWorld()->GetSubsystem<UMilSurfaceSubsystem>() : nullptr)
	{
		SurfaceSubsystem->UnregisterRoad(this);
	}
	Super::EndPlay(EndPlayReason);
}
