#include "MilMinimapSubsystem.h"
#include "MilWorldPreview.h"
#include "MilWorldSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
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

UTexture2D* UMilMinimapSubsystem::GetSurfaceTexture()
{
	if (bTintBuilt)
	{
		return SurfaceTexture;
	}
	const UMilWorldSubsystem* World = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	if (!World || !World->HasSurfaceMap())
	{
		bTintBuilt = true;
		return nullptr;	// alte Platzhalterkarten ohne Flaechenkarte: keine Einfaerbung
	}
	const FBox2D& Bounds = GetWorldBounds();
	if (!Bounds.bIsValid)
	{
		return nullptr;	// spaeter noch einmal versuchen
	}
	bTintBuilt = true;
	// Bildzeile 0 liegt oben auf dem Schirm und damit im Norden der Karte
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(TintPixels * TintPixels);
	const FVector2D Size = Bounds.Max - Bounds.Min;
	for (int32 Y = 0; Y < TintPixels; ++Y)
	{
		for (int32 X = 0; X < TintPixels; ++X)
		{
			const FVector2D At = Bounds.Min + Size * FVector2D((X + 0.5) / TintPixels, (TintPixels - 0.5 - Y) / TintPixels);
			const FVector Point(At.X, At.Y, 0.f);
			FColor Color = MilSim::WorldPreview::SurfaceColorAt(World->GetSurfaceAt(Point), At);
			// Leichte Schummerung nach der Neigung: Hänge treten hervor, die Karte wirkt nicht flaechig
			if (World->HasRelief())
			{
				const float Light = FMath::Clamp(1.f - World->GetSlopeDegreesAt(Point) / 45.f, 0.6f, 1.f);
				Color.R = static_cast<uint8>(Color.R * Light);
				Color.G = static_cast<uint8>(Color.G * Light);
				Color.B = static_cast<uint8>(Color.B * Light);
			}
			Color.A = 255;
			Pixels[Y * TintPixels + X] = Color;
		}
	}
	SurfaceTexture = UTexture2D::CreateTransient(TintPixels, TintPixels, PF_B8G8R8A8);
	if (!SurfaceTexture)
	{
		return nullptr;
	}
	SurfaceTexture->CompressionSettings = TextureCompressionSettings::TC_VectorDisplacementmap;
	SurfaceTexture->SRGB = true;
	void* Data = SurfaceTexture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	SurfaceTexture->GetPlatformData()->Mips[0].BulkData.Unlock();
	SurfaceTexture->UpdateResource();
	return SurfaceTexture;
}
