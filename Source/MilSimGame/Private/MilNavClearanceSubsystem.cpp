#include "MilNavClearanceSubsystem.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"

bool UMilNavClearanceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilNavClearanceSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&InWorld))
	{
		Navigation->OnNavigationGenerationFinishedDelegate.AddDynamic(this, &UMilNavClearanceSubsystem::HandleNavigationGenerationFinished);
	}
	Reset();
}

void UMilNavClearanceSubsystem::Deinitialize()
{
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		Navigation->OnNavigationGenerationFinishedDelegate.RemoveDynamic(this, &UMilNavClearanceSubsystem::HandleNavigationGenerationFinished);
	}
	Reset();
	Super::Deinitialize();
}

void UMilNavClearanceSubsystem::HandleNavigationGenerationFinished(ANavigationData* NavData)
{
	Reset();
}

FIntPoint UMilNavClearanceSubsystem::CellOf(const FVector& Location) const
{
	return FIntPoint(FMath::FloorToInt32(Location.X / CellSize), FMath::FloorToInt32(Location.Y / CellSize));
}

FVector UMilNavClearanceSubsystem::CellCenter(const FIntPoint& Cell) const
{
	return FVector((Cell.X + 0.5f) * CellSize, (Cell.Y + 0.5f) * CellSize, 0.f);
}

float UMilNavClearanceSubsystem::GetClearRadius(const FIntPoint& Cell)
{
	if (const float* Cached = ClearRadius.Find(Cell))
	{
		return *Cached;
	}
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation || Navigation->IsNavigationBuildInProgress())
	{
		return 0.f; // waehrend des Aufbaus nichts zwischenspeichern
	}
	if (!NavMesh.IsValid())
	{
		NavMesh = Cast<ARecastNavMesh>(Navigation->GetDefaultNavDataInstance());
	}
	float Radius = 0.f;
	if (NavMesh.IsValid())
	{
		// Mittelpunkt muss auf dem Navmesh liegen (sonst z. B. in einem Gebaeude -> nicht frei)
		const FVector Center = CellCenter(Cell);
		FNavLocation Projected;
		if (NavMesh->ProjectPoint(Center, Projected, FVector(10.f, 10.f, 500.f)))
		{
			const FVector Start(Center.X, Center.Y, Projected.Location.Z);
			Radius = static_cast<float>(NavMesh->FindDistanceToWall(Start, nullptr, MaxQueryDistance));
		}
	}
	ClearRadius.Add(Cell, Radius);
	return Radius;
}

bool UMilNavClearanceSubsystem::IsInside(const FIntPoint& Cell, const FVector& A, const FVector& B, float Margin)
{
	const float Radius = GetClearRadius(Cell) - Margin - 1.f; // 1 cm Sicherheitsabstand
	if (Radius <= 0.f)
	{
		return false;
	}
	const FVector Center = CellCenter(Cell);
	const double RadiusSq = FMath::Square(static_cast<double>(Radius));
	// Kreis ist konvex: beide Endpunkte drin -> ganze Strecke drin
	return FVector::DistSquared2D(A, Center) <= RadiusSq && FVector::DistSquared2D(B, Center) <= RadiusSq;
}

bool UMilNavClearanceSubsystem::IsSegmentClear(const FVector& A, const FVector& B)
{
	const FIntPoint CellA = CellOf(A);
	const FIntPoint CellB = CellOf(B);
	const bool bClear = IsInside(CellA, A, B, 0.f) || (CellB != CellA && IsInside(CellB, A, B, 0.f));
	++(bClear ? NumHits : NumMisses);
	return bClear;
}

bool UMilNavClearanceSubsystem::IsPointClear(const FVector& Point, float Margin)
{
	const bool bClear = IsInside(CellOf(Point), Point, Point, Margin);
	++(bClear ? NumHits : NumMisses);
	return bClear;
}
