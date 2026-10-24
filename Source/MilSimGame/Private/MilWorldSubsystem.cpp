#include "MilWorldSubsystem.h"
#include "MilWorldGenerator.h"
#include "Engine/World.h"
#include "MilRoadActor.h"
#include "MilSimLog.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilGridPath.h"
#include "MilTerrainActor.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilNavigationSystem.h"
#include "NavigationSystem.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"

AMilWorldActor::AMilWorldActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AMilWorldActor::BeginPlay()
{
	Super::BeginPlay();
	if (!Description)
	{
		// Leere Grundkarte (W-M8): die Welt wird beim Aufbau der Aufstellung erzeugt (Startwert und Parameter)
		UE_LOG(LogMilSim, Log, TEXT("Weltbauer: keine Beschreibung in der Karte - die Welt kommt aus der Aufstellung"));
		return;
	}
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
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		for (AActor* Invoker : Invokers)
		{
			if (Invoker)
			{
				Navigation->UnregisterInvoker(*Invoker);
				Invoker->Destroy();
			}
		}
	}
	Invokers.Reset();
	InterestPoints.Reset();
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
	TerrainActor->BuildFrom(InDescription->HeightField, Origin, InDescription->bStreamTerrain);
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
	// Grosse Karte (W-M3): Navmesh nur um die Rufer, Gelaende nur um die Interessenpunkte
	if (InDescription->bStreamTerrain)
	{
		if (UMilNavigationSystem* Navigation = Cast<UMilNavigationSystem>(FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)))
		{
			Navigation->SetGenerateOnlyAroundInvokers(true);
		}
		else
		{
			UE_LOG(LogMilSim, Warning, TEXT("Weltbauer: Navigationssystem ist nicht UMilNavigationSystem - das Navmesh waechst ueber die ganze Karte"));
		}
		UpdateInterestPoints();
		UpdateInvokers();
		StreamingChanges += TerrainActor->UpdateStreaming(InterestPoints, InDescription->NearRadius, InDescription->FarRadius);
	}
	UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %s gebaut (%.0f x %.0f m, %d Eckpunkte, %d Strassen, %d Bauwerke)"),
		*InDescription->GetName(), InDescription->SizeMeters().X, InDescription->SizeMeters().Y,
		TerrainActor->NumVertices, Roads.Num(), Structures.Num());
	return true;
}

void UMilWorldSubsystem::SimulateStep(float StepSeconds)
{
	if (!IsStreaming() || !Terrain.IsValid())
	{
		return;
	}
	StreamingCooldown -= StepSeconds;
	if (StreamingCooldown > 0.f)
	{
		return;
	}
	StreamingCooldown = StreamingInterval;
	UpdateInterestPoints();
	UpdateInvokers();
	StreamingChanges += Terrain->UpdateStreaming(InterestPoints, Description->NearRadius, Description->FarRadius);
}

void UMilWorldSubsystem::UpdateInterestPoints()
{
	// Haufen bilden: Einheiten und Fahrzeuge in grobe Zellen werfen, die staerksten Zellen gewinnen; dazu die Kamera
	InterestPoints.Reset();
	const float Cell = FMath::Max(10000.f, Description->NearRadius);
	TMap<FIntPoint, TPair<int32, FVector>> Buckets;
	auto Add = [&Buckets, Cell](const FVector& Location)
	{
		TPair<int32, FVector>& Bucket = Buckets.FindOrAdd(FIntPoint(FMath::FloorToInt(Location.X / Cell), FMath::FloorToInt(Location.Y / Cell)));
		Bucket.Key += 1;
		Bucket.Value += Location;
	};
	if (const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>())
	{
		for (const FMilUnitTransform& Transform : Units->GetStore().GetTransforms())
		{
			Add(Transform.Location);
		}
	}
	if (const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		for (const FMilVehicleTransform& Transform : Vehicles->GetStore().GetTransforms())
		{
			Add(Transform.Location);
		}
	}
	Buckets.ValueSort([](const TPair<int32, FVector>& A, const TPair<int32, FVector>& B) { return A.Key > B.Key; });
	for (const TPair<FIntPoint, TPair<int32, FVector>>& Bucket : Buckets)
	{
		if (InterestPoints.Num() >= MaxInterestPoints)
		{
			break;
		}
		InterestPoints.Add(Bucket.Value.Value / FMath::Max(1, Bucket.Value.Key));
	}
	// Blickpunkt des Spielers (Kamera): damit das Gelaende auch dort steht, wo niemand ist
	if (const APlayerController* Controller = GetWorld()->GetFirstPlayerController())
	{
		FVector Location;
		FRotator Rotation;
		Controller->GetPlayerViewPoint(Location, Rotation);
		InterestPoints.Add(FVector(Location.X, Location.Y, GetHeightAt(Location)));
	}
}

void UMilWorldSubsystem::UpdateInvokers()
{
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation)
	{
		return;
	}
	const float Radius = Description->NavInvokerRadius;
	// Je Interessenpunkt ein Rufer; ueberzaehlige werden abgemeldet
	while (Invokers.Num() > InterestPoints.Num())
	{
		AActor* Invoker = Invokers.Pop();
		if (Invoker)
		{
			Navigation->UnregisterInvoker(*Invoker);
			Invoker->Destroy();
		}
	}
	for (int32 k = 0; k < InterestPoints.Num(); ++k)
	{
		if (!Invokers.IsValidIndex(k) || !Invokers[k])
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* Invoker = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(InterestPoints[k]), Params);
			if (!Invoker)
			{
				continue;
			}
			Invoker->SetRootComponent(NewObject<USceneComponent>(Invoker, TEXT("Root")));
			Invoker->GetRootComponent()->RegisterComponent();
			Invoker->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			Invoker->SetActorLabel(FString::Printf(TEXT("NavInvoker_%d"), k));
			Navigation->RegisterInvoker(*Invoker, Radius, Radius * 1.5f, FNavAgentSelector(), ENavigationInvokerPriority::Default);
			Invokers.SetNum(FMath::Max(Invokers.Num(), k + 1));
			Invokers[k] = Invoker;
		}
		Invokers[k]->SetActorLocation(InterestPoints[k]);
	}
}

float UMilWorldSubsystem::CoarseCost(const FVector& Location, float MaxSlopeDegrees) const
{
	// Kosten und Wege rechnet die Weltbeschreibung (W-M4: dieselbe Quelle wie das Pruefwerkzeug im Editor)
	return HasRelief() ? Description->CoarseCost(Location, MaxSlopeDegrees, CoarseCellSize) : 0.f;
}

bool UMilWorldSubsystem::FindCoarsePath(const FVector& From, const FVector& To, float MaxSlopeDegrees, TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	return HasRelief() && Description->FindCoarsePath(From, To, MaxSlopeDegrees, CoarseCellSize, OutPoints);
}

bool UMilWorldSubsystem::GenerateAndBuild(const FMilWorldGenParams& Params, FMilWorldGenReport* OutReport, FString* OutReason)
{
	GeneratedDescription = NewObject<UMilWorldDescription>(this);
	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateWorld(GeneratedDescription, Params);
	if (OutReport)
	{
		*OutReport = Report;
	}
	UE_LOG(LogMilSim, Log, TEXT("Weltgenerierung (Startwert %d): %.0f x %.0f m, %d Orte, %d Gebaeude, %.1f km Strasse, %d Bruecken, "
		"%d Waldzellen, %d Ziele in %.0f ms"), Params.Seed, Params.SizeMetersX, Params.SizeMetersY, Report.Settlements,
		Report.Buildings, Report.RoadKilometers, Report.Bridges, Report.ForestCells, Report.Objectives, Report.Seconds * 1000.f);
	return Build(GeneratedDescription, OutReason);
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
