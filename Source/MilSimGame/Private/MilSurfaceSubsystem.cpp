#include "MilSurfaceSubsystem.h"
#include "MilWorldSubsystem.h"
#include "MilRoadActor.h"
#include "TimerManager.h"
#include "Components/BoxComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "NavAreas/NavArea_Null.h"
#include "AI/NavigationSystemBase.h"
#include "MilSimSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"

AMilSurfaceVolume::AMilSurfaceVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(1000.f, 1000.f, 300.f));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetCanEverAffectNavigation(false);
	SetRootComponent(Box);

	// Wasser sichtbar (F-M6): Flaeche von 100 x 100 cm, skaliert; ohne Kollision, ohne Einfluss auf
	// das Navmesh. GR-M2: das Mesh kommt aus dem Darstellungssatz MilSim.Visual.Surface und wird in
	// UpdateWaterVisuals gesetzt - im Konstruktor gibt es keine Welt und damit kein Subsystem.
	auto MakePlane = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Plane = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Plane->SetupAttachment(Box);
		Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plane->SetCanEverAffectNavigation(false);
		Plane->SetCastShadow(false);
		Plane->SetVisibility(false);
		Plane->SetUsingAbsoluteScale(false);
		return Plane;
	};
	WaterPlane = MakePlane(TEXT("WaterPlane"));
	for (int32 k = 0; k < 4; ++k)
	{
		ShorePlanes.Add(MakePlane(*FString::Printf(TEXT("ShorePlane%d"), k)));
	}
}

void AMilSurfaceVolume::UpdateWaterVisuals()
{
	// GR-M2: Darstellung einmalig aus dem Satz. UpdateWaterVisuals laeuft sowohl aus OnConstruction
	// als auch aus BeginPlay, ist also in jedem Fall vor dem ersten Bild dran.
	if (!bVisualApplied)
	{
		bVisualApplied = true;
		if (UWorld* W = GetWorld())
		{
			if (UMilVisualSubsystem* Visual = W->GetSubsystem<UMilVisualSubsystem>())
			{
				Visual->ApplyTo(WaterPlane, MilSimTags::Visual_Surface);
				for (UStaticMeshComponent* Shore : ShorePlanes)
				{
					Visual->ApplyTo(Shore, MilSimTags::Visual_Surface);
				}
			}
		}
	}

	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	static const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"), false);
	const bool bWater = Water.IsValid() && Surface == Water && bShowWaterPlane;
	const bool bSnow = Snow.IsValid() && Surface == Snow;
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	const FVector Extent = Box->GetUnscaledBoxExtent();
	const float Z = WaterSurfaceHeight;
	if (WaterPlane)
	{
		// Schnee (A-M2): dieselbe Ebene, weiss und knapp ueber dem Boden
		WaterPlane->SetVisibility(bWater || bSnow);
		WaterPlane->SetRelativeLocation(FVector(0.f, 0.f, bSnow ? 3.f : Z));
		WaterPlane->SetRelativeScale3D(FVector(Extent.X / 50.f, Extent.Y / 50.f, 1.f));
		if (bSnow)
		{
			if (UMaterialInterface* Base = Settings->WaterMaterial.LoadSynchronous())
			{
				WaterPlane->SetMaterial(0, Base);
			}
			if (UMaterialInstanceDynamic* Material = WaterPlane->CreateDynamicMaterialInstance(0))
			{
				Material->SetVectorParameterValue(TEXT("Color"), Settings->SnowColor);
				Material->SetScalarParameterValue(TEXT("Opacity"), 1.f);
			}
		}
		if (bWater)
		{
			UMaterialInterface* Base = Settings->WaterMaterial.LoadSynchronous();
			if (Base)
			{
				WaterPlane->SetMaterial(0, Base);
			}
			if (UMaterialInstanceDynamic* Material = WaterPlane->CreateDynamicMaterialInstance(0))
			{
				Material->SetVectorParameterValue(TEXT("Color"), Settings->WaterColor);
				Material->SetScalarParameterValue(TEXT("Opacity"), Settings->WaterColor.A);
			}
		}
	}
	// Uferstreifen: vorne/hinten ueber die volle Breite, links/rechts dazwischen
	const float W = Settings->ShoreWidth;
	const FVector Centers[4] = { FVector(Extent.X + W * 0.5f, 0.f, Z - 3.f), FVector(-Extent.X - W * 0.5f, 0.f, Z - 3.f),
		FVector(0.f, Extent.Y + W * 0.5f, Z - 3.f), FVector(0.f, -Extent.Y - W * 0.5f, Z - 3.f) };
	const FVector Scales[4] = { FVector(W / 100.f, (Extent.Y * 2.f + W * 2.f) / 100.f, 1.f), FVector(W / 100.f, (Extent.Y * 2.f + W * 2.f) / 100.f, 1.f),
		FVector(Extent.X / 50.f, W / 100.f, 1.f), FVector(Extent.X / 50.f, W / 100.f, 1.f) };
	for (int32 k = 0; k < ShorePlanes.Num(); ++k)
	{
		UStaticMeshComponent* Shore = ShorePlanes[k];
		if (!Shore)
		{
			continue;
		}
		Shore->SetVisibility(bWater && W > 0.f);
		Shore->SetRelativeLocation(Centers[k]);
		Shore->SetRelativeScale3D(Scales[k]);
		if (bWater)
		{
			if (UMaterialInstanceDynamic* Material = Shore->CreateDynamicMaterialInstance(0))
			{
				Material->SetVectorParameterValue(TEXT("Color"), Settings->ShoreColor);
			}
		}
	}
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
	UpdateWaterVisuals();
}

void AMilSurfaceVolume::BeginPlay()
{
	Super::BeginPlay();
	UpdateWaterVisuals();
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
	RoadGrid.Reset();
	VolumeGrid.Reset();
	LargeVolumes.Reset();
	bLookupGridsDirty = true;
	Super::Deinitialize();
}

void UMilSurfaceSubsystem::RegisterVolume(AMilSurfaceVolume* Volume)
{
	Volumes.AddUnique(Volume);
	bLookupGridsDirty = true;
}

void UMilSurfaceSubsystem::UnregisterVolume(AMilSurfaceVolume* Volume)
{
	Volumes.Remove(Volume);
	bLookupGridsDirty = true;
}

void UMilSurfaceSubsystem::RegisterRoad(AMilRoadActor* Road)
{
	Roads.AddUnique(Road);
	bLookupGridsDirty = true;
	// ZG-M8: alle Strassen einer Karte melden sich in einem Schritt an - ausgeformt wird einmal danach
	if (!bJunctionsPending && GetWorld())
	{
		bJunctionsPending = true;
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UMilSurfaceSubsystem::ShapeRoadJunctions));
	}
}

static TAutoConsoleVariable<int32> CVarMilRoadJunctions(TEXT("MilSim.Roads.Junctions"), 1,
	TEXT("ZG-M8: Kreuzungen der Strassenbaender ausformen (1) bzw. ueberlagern (0); nur Bild"));

void UMilSurfaceSubsystem::ShapeRoadJunctions()
{
	bJunctionsPending = false;
	if (CVarMilRoadJunctions.GetValueOnGameThread() == 0)
	{
		return;
	}
	TArray<AMilRoadActor*> Valid;
	for (const TWeakObjectPtr<AMilRoadActor>& Weak : Roads)
	{
		if (AMilRoadActor* Road = Weak.Get())
		{
			Valid.Add(Road);
		}
	}
	if (Valid.Num() > 1)
	{
		const double Start = FPlatformTime::Seconds();
		AMilRoadActor::ShapeJunctions(Valid);
		UE_LOG(LogTemp, Verbose, TEXT("Kreuzungen von %d Strassen in %.1f ms ausgeformt"), Valid.Num(), (FPlatformTime::Seconds() - Start) * 1000.0);
	}
}

void UMilSurfaceSubsystem::UnregisterRoad(AMilRoadActor* Road)
{
	Roads.Remove(Road);
	bLookupGridsDirty = true;
}

void UMilSurfaceSubsystem::RebuildLookupGrids()
{
	bLookupGridsDirty = false;
	RoadGrid.Reset();
	VolumeGrid.Reset();
	LargeVolumes.Reset();
	TArray<FIntPoint> Keys;
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		if (const AMilRoadActor* Road = Roads[r].Get())
		{
			Road->GetSegmentCellKeys(Keys);
			for (const FIntPoint& Key : Keys)
			{
				RoadGrid.FindOrAdd(Key).Add(r);
			}
		}
	}
	for (int32 v = 0; v < Volumes.Num(); ++v)
	{
		const AMilSurfaceVolume* Volume = Volumes[v].Get();
		if (!Volume || !Volume->Box)
		{
			continue;
		}
		// Quader wie in ContainsPoint (Ausdehnung ohne Skalierung, Hoehe +5 m), in Welt; 1 cm Rand gegen Rundung
		const FVector Extent = Volume->Box->GetUnscaledBoxExtent() + FVector(0.f, 0.f, 500.f);
		const FBox World = FBox(-Extent, Extent).TransformBy(Volume->GetActorTransform()).ExpandBy(1.0);
		const int32 MinX = FMath::FloorToInt(World.Min.X / VolumeCellCm);
		const int32 MaxX = FMath::FloorToInt(World.Max.X / VolumeCellCm);
		const int32 MinY = FMath::FloorToInt(World.Min.Y / VolumeCellCm);
		const int32 MaxY = FMath::FloorToInt(World.Max.Y / VolumeCellCm);
		if (int64(MaxX - MinX + 1) * int64(MaxY - MinY + 1) > MaxVolumeCells)
		{
			LargeVolumes.Add(v);
			continue;
		}
		for (int32 X = MinX; X <= MaxX; ++X)
		{
			for (int32 Y = MinY; Y <= MaxY; ++Y)
			{
				VolumeGrid.FindOrAdd(FIntPoint(X, Y)).Add(v);
			}
		}
	}
}

bool UMilSurfaceSubsystem::HasVolumeWith(const FGameplayTag& Surface)
{
	GetSurfaceAt(FVector::ZeroVector); // Volumen einsammeln
	for (const TWeakObjectPtr<AMilSurfaceVolume>& Weak : Volumes)
	{
		if (Weak.IsValid() && Weak->Surface == Surface)
		{
			return true;
		}
	}
	return false;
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
		bLookupGridsDirty = true;
	}
	if (bLookupGridsDirty)
	{
		RebuildLookupGrids();
	}
	// Strassen (H2-M1) vor den Volumen (ausser Wasser mit hoeherer Prioritaet: Bruecken regeln das Pioniersystem)
	static const FGameplayTag RoadTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road"), false);
	// KG-M1: nur die Strassen der Rasterzelle (ausserhalb ihrer Zellen enthaelt eine Strasse den Ort nie)
	if (const TArray<int32>* InCell = RoadGrid.Find(FIntPoint(FMath::FloorToInt(Location.X / AMilRoadActor::SegmentCellSize),
		FMath::FloorToInt(Location.Y / AMilRoadActor::SegmentCellSize))))
	{
		for (const int32 r : *InCell)
		{
			if (Roads.IsValidIndex(r) && Roads[r].IsValid() && Roads[r]->Contains(Location))
			{
				return RoadTag;
			}
		}
	}
	// KG-M1: Kandidaten aus dem Raster, in der Reihenfolge von Volumes (bei gleicher Prioritaet gewinnt wie bisher das erste)
	TArray<int32, TInlineAllocator<32>> Candidates;
	Candidates.Append(LargeVolumes);
	if (const TArray<int32>* InCell = VolumeGrid.Find(FIntPoint(FMath::FloorToInt(Location.X / VolumeCellCm), FMath::FloorToInt(Location.Y / VolumeCellCm))))
	{
		Candidates.Append(*InCell);
	}
	if (!LargeVolumes.IsEmpty())
	{
		Candidates.Sort();
	}
	const AMilSurfaceVolume* Best = nullptr;
	for (const int32 v : Candidates)
	{
		const AMilSurfaceVolume* Volume = Volumes.IsValidIndex(v) ? Volumes[v].Get() : nullptr;
		if (Volume && Volume->Surface.IsValid() && (!Best || Volume->Priority > Best->Priority) && Volume->ContainsPoint(Location))
		{
			Best = Volume;
		}
	}
	if (Best)
	{
		return Best->Surface;
	}
	// Flaechenkarte der Weltbeschreibung (W-M1): ersetzt die Untergrund-Volumen auf gebauten Karten
	if (const UMilWorldSubsystem* WorldSubsystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>())
	{
		if (const FGameplayTag FromMap = WorldSubsystem->GetSurfaceAt(Location); FromMap.IsValid())
		{
			return FromMap;
		}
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
