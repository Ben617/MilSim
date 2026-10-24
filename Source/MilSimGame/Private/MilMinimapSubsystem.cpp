#include "MilMinimapSubsystem.h"
#include "MilWorldPreview.h"
#include "MilWorldSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "MilUnitSubsystem.h"

bool UMilMinimapSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

const FBox2D& UMilMinimapSubsystem::GetWorldBounds()
{
	if (!bComputed)
	{
		Compute();
	}
	return WorldBounds;
}

const TArray<FBox2D>& UMilMinimapSubsystem::GetObstacles()
{
	if (!bComputed)
	{
		Compute();
	}
	return Obstacles;
}

float UMilMinimapSubsystem::GetGroundZ(const FVector2D& Point) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilMinimapGround), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(Point.X, Point.Y, 100000.0), FVector(Point.X, Point.Y, -100000.0), ECC_WorldStatic, Params))
	{
		return static_cast<float>(Hit.ImpactPoint.Z);
	}
	return 0.f;
}

void UMilMinimapSubsystem::Compute()
{
	WorldBounds = FBox2D(ForceInit);
	for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
	{
		const FBox Box = It->GetComponentsBoundingBox(true);
		WorldBounds += FBox2D(FVector2D(Box.Min), FVector2D(Box.Max));
	}
	if (!WorldBounds.bIsValid)
	{
		// Ohne Navmesh-Volumen: Einheiten plus 100 m Rand (erst gueltig, wenn Einheiten existieren)
		const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
		if (!Units || Units->GetStore().Num() == 0)
		{
			return; // spaeter erneut versuchen
		}
		for (const FMilUnitTransform& T : Units->GetStore().GetTransforms())
		{
			WorldBounds += FVector2D(T.Location);
		}
		WorldBounds = WorldBounds.ExpandBy(10000.0);
	}
	// Hindernisse: statische Meshes, die nicht den halben Ausschnitt bedecken (Boden) und hoeher als 30 cm sind
	Obstacles.Reset();
	const double WorldArea = WorldBounds.GetArea();
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const FBox Box = It->GetComponentsBoundingBox(false);
		const FBox2D Box2D(FVector2D(Box.Min), FVector2D(Box.Max));
		if (Box.GetSize().Z < 30.0 || Box2D.GetArea() > 0.25 * WorldArea || !WorldBounds.Intersect(Box2D))
		{
			continue;
		}
		Obstacles.Add(Box2D);
	}
	bComputed = true;
}

const TArray<FColor>& UMilMinimapSubsystem::GetSurfaceTint(int32& OutCount)
{
	OutCount = TintCells;
	if (bTintBuilt)
	{
		return SurfaceTint;
	}
	bTintBuilt = true;
	SurfaceTint.Reset();
	const UMilWorldSubsystem* World = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	if (!World || !World->HasSurfaceMap())
	{
		return SurfaceTint;	// alte Platzhalterkarten ohne Flaechenkarte: keine Einfaerbung
	}
	const FBox2D& Bounds = GetWorldBounds();
	if (!Bounds.bIsValid)
	{
		bTintBuilt = false;	// spaeter noch einmal versuchen
		return SurfaceTint;
	}
	SurfaceTint.SetNumUninitialized(TintCells * TintCells);
	for (int32 Y = 0; Y < TintCells; ++Y)
	{
		for (int32 X = 0; X < TintCells; ++X)
		{
			const FVector2D At = Bounds.Min + (Bounds.Max - Bounds.Min) * FVector2D((X + 0.5) / TintCells, (Y + 0.5) / TintCells);
			SurfaceTint[Y * TintCells + X] = MilSim::WorldPreview::SurfaceColor(World->GetSurfaceAt(FVector(At.X, At.Y, 0.f)));
		}
	}
	return SurfaceTint;
}
