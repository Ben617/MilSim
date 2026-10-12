#include "MilSurfaceSubsystem.h"
#include "Components/BoxComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "NavAreas/NavArea_Null.h"
#include "AI/NavigationSystemBase.h"
#include "MilSimSettings.h"

AMilSurfaceVolume::AMilSurfaceVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(1000.f, 1000.f, 300.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetCanEverAffectNavigation(false);
	SetRootComponent(Box);
}

bool AMilSurfaceVolume::ApplyNavigationBlocking()
{
	// Wasser (P5-M6): fuer Navmesh gesperrt (Soldaten und Landfahrzeuge planen nicht hinein; Boote nutzen eigene Wege)
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	const bool bBlock = Water.IsValid() && Surface == Water;
	if (Box->CanEverAffectNavigation() == bBlock)
	{
		return false;
	}
	Box->bDynamicObstacle = bBlock;
	if (bBlock)
	{
		Box->SetAreaClassOverride(UNavArea_Null::StaticClass());
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	}
	else
	{
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Box->SetCanEverAffectNavigation(bBlock);
	return true;
}

void AMilSurfaceVolume::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyNavigationBlocking(); // beim Platzieren (mit der Karte gespeichert -> Navmesh-Aufbau beim Start beruecksichtigt es)
}

void AMilSurfaceVolume::BeginPlay()
{
	Super::BeginPlay();
	// Zur Laufzeit erzeugt bzw. geaendert: Navmesh nachziehen
	if (ApplyNavigationBlocking())
	{
		FNavigationSystem::UpdateComponentData(*Box);
	}
	if (UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>())
	{
		Surfaces->RegisterVolume(this);
	}
}

void AMilSurfaceVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMilSurfaceSubsystem* Surfaces = GetWorld() ? GetWorld()->GetSubsystem<UMilSurfaceSubsystem>() : nullptr)
	{
		Surfaces->UnregisterVolume(this);
	}
	Super::EndPlay(EndPlayReason);
}

bool AMilSurfaceVolume::ContainsPoint(const FVector& Point) const
{
	// Lokal pruefen (gedrehte Volumen), Hoehe grosszuegig
	const FVector Local = GetActorTransform().InverseTransformPosition(Point);
	const FVector Extent = Box->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z + 500.f;
}

static TAutoConsoleVariable<int32> CVarMilShowSurfaces(
	TEXT("MilSim.Debug.ShowSurfaces"), 0,
	TEXT("1 = Untergrund-Volumen anzeigen (grau Strasse, gruen Gelaende/Wald, braun Schlamm, blau Wasser)."));

void UMilSurfaceSubsystem::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	if (CVarMilShowSurfaces.GetValueOnGameThread() == 0)
	{
		return;
	}
	for (const TWeakObjectPtr<AMilSurfaceVolume>& Weak : Volumes)
	{
		const AMilSurfaceVolume* Volume = Weak.Get();
		if (!Volume)
		{
			continue;
		}
		const FString Name = Volume->Surface.ToString();
		const FColor Color = Name.EndsWith(TEXT("Road")) ? FColor(150, 150, 150) : Name.EndsWith(TEXT("Mud")) ? FColor(140, 90, 40)
			: Name.EndsWith(TEXT("Water")) ? FColor(40, 90, 220) : FColor(60, 160, 60);
		DrawDebugBox(GetWorld(), Volume->GetActorLocation(), Volume->Box->GetScaledBoxExtent() * FVector(1.f, 1.f, 0.f) + FVector(0.f, 0.f, 20.f),
			Volume->GetActorQuat(), Color, false, -1.f, 0, 12.f);
	}
#endif
}

bool UMilSurfaceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilSurfaceSubsystem::Deinitialize()
{
	Volumes.Reset();
	CellCache.Reset();
	Super::Deinitialize();
}

void UMilSurfaceSubsystem::RegisterVolume(AMilSurfaceVolume* Volume)
{
	Volumes.AddUnique(Volume);
}

void UMilSurfaceSubsystem::UnregisterVolume(AMilSurfaceVolume* Volume)
{
	Volumes.Remove(Volume);
}

FGameplayTag UMilSurfaceSubsystem::GetSurfaceAt(const FVector& Location)
{
	// Volumen der Karte einmalig einsammeln (auch zur Laufzeit erzeugte registrieren sich ueber RegisterVolume)
	if (!bCollectedVolumes && GetWorld())
	{
		bCollectedVolumes = true;
		for (TActorIterator<AMilSurfaceVolume> It(GetWorld()); It; ++It)
		{
			Volumes.AddUnique(*It);
		}
	}
	const AMilSurfaceVolume* Best = nullptr;
	for (const TWeakObjectPtr<AMilSurfaceVolume>& Weak : Volumes)
	{
		const AMilSurfaceVolume* Volume = Weak.Get();
		if (Volume && Volume->Surface.IsValid() && (!Best || Volume->Priority > Best->Priority) && Volume->ContainsPoint(Location))
		{
			Best = Volume;
		}
	}
	if (Best)
	{
		return Best->Surface;
	}
	const FIntPoint Cell(FMath::FloorToInt(Location.X / CellSize), FMath::FloorToInt(Location.Y / CellSize));
	if (const FGameplayTag* Cached = CellCache.Find(Cell))
	{
		return *Cached;
	}
	const FGameplayTag Traced = TraceSurface(FVector((Cell.X + 0.5f) * CellSize, (Cell.Y + 0.5f) * CellSize, Location.Z));
	CellCache.Add(Cell, Traced);
	return Traced;
}

FGameplayTag UMilSurfaceSubsystem::TraceSurface(const FVector& Location) const
{
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	if (!Settings->SurfaceByPhysicalMaterial.IsEmpty() && GetWorld())
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MilSurface), false);
		Params.bReturnPhysicalMaterial = true;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 2000.f), Location - FVector(0.f, 0.f, 5000.f), ECC_WorldStatic, Params))
		{
			const UPhysicalMaterial* Material = Hit.PhysMaterial.Get();
			for (const TPair<TSoftObjectPtr<UPhysicalMaterial>, FGameplayTag>& Pair : Settings->SurfaceByPhysicalMaterial)
			{
				if (Material && Pair.Key.ToSoftObjectPath() == FSoftObjectPath(Material))
				{
					return Pair.Value;
				}
			}
		}
	}
	return Settings->DefaultSurface;
}
