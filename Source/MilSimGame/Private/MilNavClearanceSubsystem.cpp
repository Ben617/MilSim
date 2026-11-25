#include "MilNavClearanceSubsystem.h"
#include "MilWorldSubsystem.h"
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
	WorldSubsystem = InWorld.GetSubsystem<UMilWorldSubsystem>();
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
	if (Fast.Num() != FastSize)
	{
		Fast.SetNum(FastSize);
	}
	FFastEntry& Slot = Fast[FastSlot(Cell)];
	if (Slot.bValid && Slot.Cell == Cell)
	{
		return Slot.Radius;
	}
	if (const float* Cached = ClearRadius.Find(Cell))
	{
		Slot = { Cell, *Cached, true };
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
	Slot = { Cell, Radius, true };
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

bool UMilNavClearanceSubsystem::IsFlatEnough(const FVector& A, const FVector& B) const
{
	// Relief (W-M2): der Cache kennt nur die Navmesh-Waende in der Ebene. Auf geneigtem Gelaende kann eine Strecke
	// trotz freiem Kreis ueber eine zu steile Kante fuehren - dort entscheidet wieder der Navmesh-Strahl.
	if (!WorldSubsystem || !WorldSubsystem->HasRelief())
	{
		return true;
	}
	const float HeightA = WorldSubsystem->GetHeightAt(A);
	const float HeightB = WorldSubsystem->GetHeightAt(B);
	const FVector Mid = (A + B) * 0.5f;
	const float HeightMid = WorldSubsystem->GetHeightAt(Mid);
	return FMath::Abs(HeightA - HeightB) <= MaxHeightDelta
		&& FMath::Abs(HeightMid - (HeightA + HeightB) * 0.5f) <= MaxHeightDelta;
}

bool UMilNavClearanceSubsystem::IsSegmentClear(const FVector& A, const FVector& B)
{
	if (!IsFlatEnough(A, B))
	{
		++NumMisses;
		return false;
	}
	const FIntPoint CellA = CellOf(A);
	const FIntPoint CellB = CellOf(B);
	const bool bClear = IsInside(CellA, A, B, 0.f) || (CellB != CellA && IsInside(CellB, A, B, 0.f));
	++(bClear ? NumHits : NumMisses);
	return bClear;
}

bool UMilNavClearanceSubsystem::IsPointClear(const FVector& Point, float Margin)
{
	if (!IsFlatEnough(Point - FVector(Margin + CellSize * 0.5f, 0.f, 0.f), Point + FVector(Margin + CellSize * 0.5f, 0.f, 0.f)))
	{
		++NumMisses;
		return false;
	}
	const bool bClear = IsInside(CellOf(Point), Point, Point, Margin);
	++(bClear ? NumHits : NumMisses);
	return bClear;
}
