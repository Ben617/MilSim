#include "MilWorldSubsystem.h"
#include "Engine/World.h"
#include "MilRoadActor.h"
#include "MilSimLog.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilTerrainActor.h"

AMilWorldActor::AMilWorldActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AMilWorldActor::BeginPlay()
{
	Super::BeginPlay();
	UMilWorldSubsystem* WorldSubsystem = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	FString Reason;
	if (!WorldSubsystem || !WorldSubsystem->Build(Description, &Reason))
	{
		UE_LOG(LogMilSim, Error, TEXT("Weltbauer: %s"), *Reason);
	}
}

bool UMilWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilWorldSubsystem::Clear()
{
	if (AMilTerrainActor* Actor = Terrain.Get())
	{
		Actor->Destroy();
	}
	for (const TWeakObjectPtr<AMilRoadActor>& Road : Roads)
	{
		if (Road.IsValid())
		{
			Road->Destroy();
		}
	}
	for (const TWeakObjectPtr<AMilStructureActor>& Structure : Structures)
	{
		if (Structure.IsValid())
		{
			Structure->Destroy();
		}
	}
	Terrain.Reset();
	Roads.Reset();
	Structures.Reset();
	Description.Reset();
}

bool UMilWorldSubsystem::Build(const UMilWorldDescription* InDescription, FString* OutReason)
{
	auto Fail = [OutReason](const FString& Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	UWorld* World = GetWorld();
	if (!InDescription || !World)
	{
		return Fail(TEXT("keine Weltbeschreibung"));
	}
	TArray<FString> Problems;
	if (!InDescription->Validate(Problems))
	{
		return Fail(FString::Printf(TEXT("Weltbeschreibung fehlerhaft: %s"), *FString::Join(Problems, TEXT("; "))));
	}
	Clear();
	Description = InDescription;

	// Gelaende
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector2D Origin = InDescription->OriginCm();
	AMilTerrainActor* TerrainActor = World->SpawnActor<AMilTerrainActor>(AMilTerrainActor::StaticClass(),
		FTransform(FVector(Origin.X, Origin.Y, 0.f)), Params);
	if (!TerrainActor)
	{
		return Fail(TEXT("Gelaende konnte nicht erzeugt werden"));
	}
	TerrainActor->BuildFrom(InDescription->HeightField, Origin);
	Terrain = TerrainActor;

	// Strassen: Punkte folgen dem Gelaende
	for (const FMilWorldRoad& Road : InDescription->Roads)
	{
		if (Road.Points.Num() < 2)
		{
			continue;
		}
		const FVector First(Road.Points[0].X, Road.Points[0].Y, GetHeightAt(FVector(Road.Points[0].X, Road.Points[0].Y, 0.f)));
		AMilRoadActor* Actor = World->SpawnActor<AMilRoadActor>(AMilRoadActor::StaticClass(), FTransform(First), Params);
		if (!Actor)
		{
			continue;
		}
		Actor->RoadClass = static_cast<EMilRoadClass>(FMath::Clamp(Road.RoadClass, 0, 3));
		Actor->Width = Road.Width;
		Actor->Points.Reset();
		for (const FVector2D& Point : Road.Points)
		{
			const FVector At(Point.X, Point.Y, GetHeightAt(FVector(Point.X, Point.Y, 0.f)));
			Actor->Points.Add(At - First);
		}
		Actor->RerunConstructionScripts();
		Roads.Add(Actor);
	}

	// Bauwerke: auf dem Gelaende
	for (const FMilWorldStructure& Entry : InDescription->Structures)
	{
		const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (!Definition)
		{
			UE_LOG(LogMilSim, Warning, TEXT("Weltbauer: Bauwerksdefinition fehlt (%s)"), *Entry.Definition.ToString());
			continue;
		}
		float Height = FMath::Max(Definition->Height, 10.f);
		if (Definition->Floors > 0)
		{
			Height = Definition->Floors * Definition->FloorHeight;
		}
		const FVector Ground(Entry.Location.X, Entry.Location.Y, GetHeightAt(FVector(Entry.Location.X, Entry.Location.Y, 0.f)));
		AMilStructureActor* Actor = World->SpawnActor<AMilStructureActor>(AMilStructureActor::StaticClass(),
			FTransform(FRotator(0.f, Entry.Yaw, 0.f), Ground + FVector(0.f, 0.f, Height * 0.5f)), Params);
		if (!Actor)
		{
			continue;
		}
		Actor->Definition = Definition;
		Actor->RerunConstructionScripts();
		Structures.Add(Actor);
	}
	UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %s gebaut (%.0f x %.0f m, %d Eckpunkte, %d Strassen, %d Bauwerke)"),
		*InDescription->GetName(), InDescription->SizeMeters().X, InDescription->SizeMeters().Y,
		TerrainActor->NumVertices, Roads.Num(), Structures.Num());
	return true;
}

float UMilWorldSubsystem::GetHeightAt(const FVector& Location, float Fallback) const
{
	return HasRelief() ? Description->HeightAt(Location) : Fallback;
}

float UMilWorldSubsystem::GetSlopeDegreesAt(const FVector& Location) const
{
	return HasRelief() ? Description->SlopeDegreesAt(Location) : 0.f;
}

FGameplayTag UMilWorldSubsystem::GetSurfaceAt(const FVector& Location) const
{
	return HasSurfaceMap() && Description->Contains(Location) ? Description->SurfaceAt(Location) : FGameplayTag();
}

TConstArrayView<FMilWorldZone> UMilWorldSubsystem::GetZones() const
{
	return Description.IsValid() ? TConstArrayView<FMilWorldZone>(Description->Zones) : TConstArrayView<FMilWorldZone>();
}

const FMilWorldZone* UMilWorldSubsystem::FindDeploymentZone(int32 Side) const
{
	return GetZones().FindByPredicate([Side](const FMilWorldZone& Zone) { return Zone.Side == Side; });
}
