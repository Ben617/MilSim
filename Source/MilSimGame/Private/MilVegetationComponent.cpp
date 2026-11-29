#include "MilVegetationComponent.h"
#include "MilGraphicsSubsystem.h"
#include "MilRoadActor.h"
#include "MilSimSettings.h"
#include "MilVisual.h"
#include "MilVisualSet.h"
#include "MilVisualSubsystem.h"
#include "MilWorldDescription.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

UMilVegetationComponent::UMilVegetationComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Static);
}

void UMilVegetationComponent::Setup(const UMilWorldDescription& InDescription)
{
	for (TPair<int32, FMilVegetationTile>& Pair : Tiles)
	{
		for (UInstancedStaticMeshComponent* Component : Pair.Value.Components)
		{
			if (Component)
			{
				Component->DestroyComponent();
			}
		}
	}
	Tiles.Reset();
	Roads.Reset();
	RoadCells.Reset();
	TruncatedTiles = 0;
	Description = &InDescription;
	// Startwert aus der Karte selbst: dieselbe Karte ergibt immer denselben Wald
	Seed = HashCombine(GetTypeHash(InDescription.Center), HashCombine(GetTypeHash(InDescription.HeightField.CountX),
		HashCombine(GetTypeHash(InDescription.HeightField.CountY), GetTypeHash(InDescription.HeightField.CellSize))));
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	Rules = Settings->VegetationRules;
	MaxPerTile = Settings->MaxVegetationPerTile;
	bDrawPrepared = false;
	// Stufe: Einstellung des Spielers, sonst die Standardstufe der Projekteinstellungen
	const UMilGraphicsSubsystem* Graphics = GetWorld() && GetWorld()->GetGameInstance()
		? GetWorld()->GetGameInstance()->GetSubsystem<UMilGraphicsSubsystem>() : nullptr;
	if (Graphics)
	{
		FoliageQuality = Graphics->GetCurrent().FoliageQuality;
		ViewDistanceQuality = Graphics->GetCurrent().ViewDistanceQuality;
	}
	else if (Settings->GraphicsPresets.IsValidIndex(Settings->DefaultGraphicsPreset))
	{
		FoliageQuality = Settings->GraphicsPresets[Settings->DefaultGraphicsPreset].FoliageQuality;
		ViewDistanceQuality = Settings->GraphicsPresets[Settings->DefaultGraphicsPreset].ViewDistanceQuality;
	}
}

void UMilVegetationComponent::SetRules(TConstArrayView<FMilVegetationRule> InRules)
{
	Rules = InRules;
	bDrawPrepared = false;
	RebuildBuiltTiles();
}

void UMilVegetationComponent::PrepareDraw()
{
	Draw.Reset();
	KeepAlive.Reset();
	bDrawPrepared = true;
	UMilVisualSubsystem* Visual = GetWorld() ? GetWorld()->GetSubsystem<UMilVisualSubsystem>() : nullptr;
	if (!Visual)
	{
		return;
	}
	UMaterialInterface* PlaceholderMaterial = Visual->GetPlaceholderMaterial();
	auto MakeMaterial = [&](const FLinearColor& Color) -> UMaterialInstanceDynamic*
	{
		if (!PlaceholderMaterial)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(PlaceholderMaterial, this);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		KeepAlive.Add(Material);
		return Material;
	};
	Draw.SetNum(Rules.Num());
	for (int32 r = 0; r < Rules.Num(); ++r)
	{
		FRuleDraw& RuleDraw = Draw[r];
		const UMilVisualSet* Set = Visual->FindSet(Rules[r].Visual);
		// 1) Echtes Modell im Satz: eine Gruppe, das Modell in seiner eigenen Groesse
		const FMilVisualResult Result = Visual->Resolve(Rules[r].Visual, EMilRepresentationLevel::Instanced);
		if (Result.Mesh && !Result.bPlaceholder)
		{
			RuleDraw.GroupMeshes.Add(Result.Mesh);
			RuleDraw.GroupMaterials.Add(nullptr);	// Material des Modells
			RuleDraw.Parts.Add({ Result.Mesh, FTransform::Identity, 0 });
			continue;
		}
		// 2) Platzhalter 2.0: Teileliste des Satzes (Stamm und Krone), je Zeichengruppe ein Mesh und eine Farbe
		if (Set && !Set->PlaceholderParts.IsEmpty())
		{
			TArray<MilSim::Visual::FDrawGroup> Groups;
			MilSim::Visual::BuildDrawGroups(Set->PlaceholderParts, Groups);
			for (const MilSim::Visual::FDrawGroup& Group : Groups)
			{
				UStaticMesh* Mesh = Visual->GetPlaceholderMesh(Group.Shape);
				if (!Mesh || Group.Parts.IsEmpty())
				{
					continue;
				}
				const FMilPlaceholderPart& First = Set->PlaceholderParts[Group.Parts[0]];
				const FLinearColor Color = (First.bUseOwnColor ? First.OwnColor : Set->PlaceholderColor) * First.Brightness;
				const int32 GroupIndex = RuleDraw.GroupMeshes.Add(Mesh);
				RuleDraw.GroupMaterials.Add(MakeMaterial(Color));
				for (const int32 PartIndex : Group.Parts)
				{
					RuleDraw.Parts.Add({ Mesh, MilSim::Visual::PartTransform(Set->PlaceholderParts[PartIndex], Set->PlaceholderPartsSize), GroupIndex });
				}
			}
			if (!RuleDraw.Parts.IsEmpty())
			{
				continue;
			}
		}
		// 3) Einfacher Platzhalter: ein Grundkoerper in der Groesse des Satzes, auf dem Boden stehend
		if (UStaticMesh* Mesh = Visual->GetPlaceholderMesh(Result.Shape != EMilPlaceholderShape::None ? Result.Shape : EMilPlaceholderShape::Cylinder))
		{
			RuleDraw.GroupMeshes.Add(Mesh);
			RuleDraw.GroupMaterials.Add(MakeMaterial(Result.PlaceholderColor));
			const FVector Size = Result.PlaceholderSize;
			RuleDraw.Parts.Add({ Mesh, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, Size.Z * 0.5f),
				Size / MilSim::Visual::BaseShapeSize), 0 });
		}
	}
}

void UMilVegetationComponent::BuildTile(int32 TileIndex, const FVector2D& Min, const FVector2D& Max)
{
	ClearTile(TileIndex);
	if (!Description || Rules.IsEmpty())
	{
		return;
	}
	if (!bDrawPrepared)
	{
		PrepareDraw();
	}
	TArray<MilSim::Vegetation::FInstance> Plants;
	const UMilWorldDescription* Source = Description;
	// Auf Strassen waechst nichts: dort meldet die Abfrage keinen Untergrund, also passt keine Regel
	const bool bTruncated = MilSim::Vegetation::Scatter(Min, Max, Seed, Rules, MilSim::Vegetation::DensityFactor(FoliageQuality),
		[this, Source](const FVector2D& At) { return IsOnRoad(At) ? FGameplayTag() : Source->SurfaceAt(FVector(At, 0.f)); }, Plants, MaxPerTile);
	if (bTruncated)
	{
		++TruncatedTiles;
		UE_LOG(LogTemp, Warning, TEXT("Vegetation: Kachel %d ueber dem Budget von %d Pflanzen - abgeschnitten"), TileIndex, MaxPerTile);
	}
	FMilVegetationTile& Tile = Tiles.Add(TileIndex);
	Tile.Min = Min;
	Tile.Max = Max;
	Tile.Plants = Plants.Num();
	if (Plants.IsEmpty())
	{
		return;
	}
	// Transformationen je (Regel, Zeichengruppe) sammeln
	const FVector2D Origin = Description->OriginCm();
	const double BaseZ = GetOwner() ? GetOwner()->GetActorLocation().Z : 0.0;
	TArray<TArray<TArray<FTransform>>> PerGroup;	// [Regel][Gruppe]
	PerGroup.SetNum(Draw.Num());
	for (int32 r = 0; r < Draw.Num(); ++r)
	{
		PerGroup[r].SetNum(Draw[r].GroupMeshes.Num());
	}
	for (const MilSim::Vegetation::FInstance& Plant : Plants)
	{
		if (!Draw.IsValidIndex(Plant.Rule))
		{
			continue;
		}
		const float Height = Description->HeightField.HeightAtLocal(Plant.Location.X - Origin.X, Plant.Location.Y - Origin.Y);
		Tile.Locations.Add(FVector(Plant.Location.X, Plant.Location.Y, BaseZ + Height));
		const FTransform PlantTransform(FRotator(0.f, Plant.Yaw, 0.f), FVector(Plant.Location.X, Plant.Location.Y, BaseZ + Height), FVector(Plant.Scale));
		for (const FDrawPart& Part : Draw[Plant.Rule].Parts)
		{
			PerGroup[Plant.Rule][Part.Group].Add(Part.Local * PlantTransform);
		}
	}
	const int32 Cull = FMath::RoundToInt32(MilSim::Vegetation::CullDistance(ViewDistanceQuality));
	AActor* Owner = GetOwner();
	for (int32 r = 0; r < Draw.Num(); ++r)
	{
		for (int32 g = 0; g < Draw[r].GroupMeshes.Num(); ++g)
		{
			if (PerGroup[r][g].IsEmpty())
			{
				continue;
			}
			UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(
				Owner, *FString::Printf(TEXT("Vegetation_%d_%d_%d"), TileIndex, r, g));
			Component->SetMobility(EComponentMobility::Static);
			Component->SetStaticMesh(Draw[r].GroupMeshes[g]);
			// Nur Darstellung: keine Kollision, keine Navigation, keine Sichtlinie
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Component->SetCanEverAffectNavigation(false);
			// Schatten der Pflanzen erst ab der hoechsten Vegetationsstufe (viele tausend Werfer)
			Component->SetCastShadow(FoliageQuality >= 3);
			// Eigene Sichtweite der Regel (Gras nur nah, Kapitel LA)
			const int32 RuleCull = Rules[r].CullDistance > 0.f ? FMath::Min(Cull, FMath::RoundToInt32(Rules[r].CullDistance)) : Cull;
			Component->SetCullDistances(RuleCull / 2, RuleCull);
			// Instanzen in Weltkoordinaten, **vor** dem Anmelden: Die Komponente steht absolut im Ursprung, damit
			// lokal = Welt gilt. Erst danach anmelden - einmal aufbauen statt nachtraeglich umbauen (die
			// hierarchische Variante brach beim Nachtragen waehrend ihres asynchronen Baumaufbaus ab).
			Component->SetupAttachment(this);
			Component->SetUsingAbsoluteLocation(true);
			Component->SetUsingAbsoluteRotation(true);
			Component->SetUsingAbsoluteScale(true);
			Component->SetRelativeTransform(FTransform::Identity);
			if (Draw[r].GroupMaterials[g])
			{
				Component->SetMaterial(0, Draw[r].GroupMaterials[g]);
			}
			Component->AddInstances(PerGroup[r][g], false, false, false);
			Component->RegisterComponent();
			Tile.Components.Add(Component);
		}
	}
}

void UMilVegetationComponent::ClearTile(int32 TileIndex)
{
	if (FMilVegetationTile* Tile = Tiles.Find(TileIndex))
	{
		for (UInstancedStaticMeshComponent* Component : Tile->Components)
		{
			if (Component)
			{
				Component->DestroyComponent();
			}
		}
		Tiles.Remove(TileIndex);
	}
}

void UMilVegetationComponent::SetQuality(int32 InFoliageQuality, int32 InViewDistanceQuality)
{
	InFoliageQuality = FMath::Clamp(InFoliageQuality, 0, 3);
	InViewDistanceQuality = FMath::Clamp(InViewDistanceQuality, 0, 3);
	if (InFoliageQuality == FoliageQuality && InViewDistanceQuality == ViewDistanceQuality)
	{
		return;
	}
	FoliageQuality = InFoliageQuality;
	ViewDistanceQuality = InViewDistanceQuality;
	RebuildBuiltTiles();
}

void UMilVegetationComponent::SetRoads(TConstArrayView<TWeakObjectPtr<AMilRoadActor>> InRoads)
{
	Roads = InRoads;
	RoadCells.Reset();
	TArray<FIntPoint> Keys;
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		if (Roads[r].IsValid())
		{
			Keys.Reset();
			Roads[r]->GetSegmentCellKeys(Keys);
			for (const FIntPoint& Key : Keys)
			{
				RoadCells.FindOrAdd(Key).Add(r);	// aufsteigend: gleiche Pruefreihenfolge wie vorher
			}
		}
	}
	RebuildBuiltTiles();
}

bool UMilVegetationComponent::IsOnRoad(const FVector2D& At) const
{
	const TArray<int32>* InCell = RoadCells.Find(FIntPoint(FMath::FloorToInt(At.X / AMilRoadActor::SegmentCellSize),
		FMath::FloorToInt(At.Y / AMilRoadActor::SegmentCellSize)));
	if (!InCell)
	{
		return false;
	}
	for (const int32 r : *InCell)
	{
		const TWeakObjectPtr<AMilRoadActor>& Road = Roads[r];
		if (Road.IsValid() && Road->Contains(FVector(At, 0.f)))
		{
			return true;
		}
	}
	return false;
}

void UMilVegetationComponent::RebuildBuiltTiles()
{
	struct FBuilt { int32 Index; FVector2D Min; FVector2D Max; };
	TArray<FBuilt> Built;
	for (const TPair<int32, FMilVegetationTile>& Pair : Tiles)
	{
		Built.Add({ Pair.Key, Pair.Value.Min, Pair.Value.Max });
	}
	for (const FBuilt& Entry : Built)
	{
		BuildTile(Entry.Index, Entry.Min, Entry.Max);
	}
}

int32 UMilVegetationComponent::NumPlants() const
{
	int32 Count = 0;
	for (const TPair<int32, FMilVegetationTile>& Pair : Tiles)
	{
		Count += Pair.Value.Plants;
	}
	return Count;
}

int32 UMilVegetationComponent::NumComponents() const
{
	int32 Count = 0;
	for (const TPair<int32, FMilVegetationTile>& Pair : Tiles)
	{
		Count += Pair.Value.Components.Num();
	}
	return Count;
}

void UMilVegetationComponent::GetPlantLocations(TArray<FVector>& OutLocations) const
{
	OutLocations.Reset();
	for (const TPair<int32, FMilVegetationTile>& Pair : Tiles)
	{
		OutLocations.Append(Pair.Value.Locations);
	}
}
