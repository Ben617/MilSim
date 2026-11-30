#include "MilInstancedStructures.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSimSettings.h"
#include "MilStructure.h"
#include "MilVehicleModel.h"
#include "MilVisualSubsystem.h"

namespace
{
	const UMilVehicleModelCatalog* StructureModelCatalog()
	{
		static TWeakObjectPtr<const UMilVehicleModelCatalog> Cached;
		if (!Cached.IsValid() && !GetDefault<UMilSimSettings>()->StructureModels.IsNull())
		{
			Cached = GetDefault<UMilSimSettings>()->StructureModels.LoadSynchronous();
		}
		return Cached.Get();
	}

	UStaticMesh* ModelOf(const UMilStructureDefinition& Definition)
	{
		const UMilVehicleModelCatalog* Catalog = StructureModelCatalog();
		const FMilVehicleModel* Entry = Catalog ? Catalog->Find(Definition.GetFName()) : nullptr;
		return Entry ? Entry->Hull.LoadSynchronous() : nullptr;
	}

	// Verstecken: weit unter die Karte (eine Skalierung von 0 laesst Kollisionskoerper entarten)
	const FVector HiddenOffset(0.f, 0.f, -1000000.f);
}

AMilInstancedStructures::AMilInstancedStructures()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool AMilInstancedStructures::CanInstance(const UMilStructureDefinition& Definition)
{
	return Definition.bWorldInstance && Definition.Floors <= 0 && Definition.GetSlots().IsEmpty() && Definition.DigDepth <= 0.f
		&& !Definition.bTunnel && !Definition.bSolid && Definition.ObstacleNav == EMilObstacleNav::None && Definition.BridgeLoadTons <= 0.f
		&& ModelOf(Definition) != nullptr;
}

AMilInstancedStructures::FSet* AMilInstancedStructures::FindOrCreateSet(const UMilStructureDefinition& Definition)
{
	if (const int32* Found = SetIndex.Find(&Definition))
	{
		return &Sets[*Found];
	}
	UStaticMesh* Model = ModelOf(Definition);
	if (!Model)
	{
		return nullptr;
	}
	FSet Set;
	Set.Visual = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Visual_%s"), *Definition.GetName()));
	Set.Visual->SetStaticMesh(Model);
	Set.Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Set.Visual->SetCanEverAffectNavigation(false);
	// KG-M3: Gelaendeobjekte (Hecken) nur bis 3 km zeichnen; auf 20 x 40 km sind es bis 480 000 (nur Bild)
	Set.Visual->SetCullDistances(200000, 300000);
	Set.Visual->SetupAttachment(RootComponent);
	Set.Visual->RegisterComponent();
	Components.Add(Set.Visual);
	// Koerper fuer Sicht und Schuss: derselbe Quader wie beim Actor (Darstellungssatz Structure), unsichtbar
	if (Definition.bBlocksSight)
	{
		Set.Body = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Body_%s"), *Definition.GetName()));
		if (UMilVisualSubsystem* Visuals = GetWorld() ? GetWorld()->GetSubsystem<UMilVisualSubsystem>() : nullptr)
		{
			Visuals->ApplyTo(Set.Body, MilSimTags::Visual_Structure);
		}
		Set.Body->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Set.Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Set.Body->SetCanEverAffectNavigation(false);
		Set.Body->SetVisibility(false);
		Set.Body->SetupAttachment(RootComponent);
		Set.Body->RegisterComponent();
		Components.Add(Set.Body);
	}
	SetIndex.Add(&Definition, Sets.Add(Set));
	return &Sets.Last();
}

bool AMilInstancedStructures::Add(const UMilStructureDefinition& Definition, const FVector& Ground, float Yaw)
{
	UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	if (!Engineering || !CanInstance(Definition))
	{
		return false;
	}
	FSet* Set = FindOrCreateSet(Definition);
	if (!Set)
	{
		return false;
	}
	FEntry Entry;
	Entry.Set = SetIndex[&Definition];
	// Modell: Ursprung am Boden, Massstab 1 (wie AMilStructureActor)
	Entry.VisualTransform = FTransform(FRotator(0.f, Yaw, 0.f), Ground);
	Entry.VisualInstance = Set->Visual->AddInstance(Entry.VisualTransform, true);
	if (Set->Body)
	{
		// Quader 1 m: Grundriss x Hoehe, Mitte auf halber Hoehe
		const float Height = FMath::Max(Definition.GetTotalHeight(), 10.f);
		Entry.BodyTransform = FTransform(FRotator(0.f, Yaw, 0.f), Ground + FVector(0.f, 0.f, Height * 0.5f),
			FVector(Definition.HalfExtent.X * 2.f / 100.f, Definition.HalfExtent.Y * 2.f / 100.f, Height / 100.f));
		Entry.BodyInstance = Set->Body->AddInstance(Entry.BodyTransform, true);
	}
	const int32 Index = Engineering->RegisterStructure(Definition, Ground, Yaw, FGameplayTag(), 1.f, nullptr);
	Entries.Add(Index, Entry);
	return true;
}

void AMilInstancedStructures::SetShown(int32 StructureIndex, bool bShown)
{
	FEntry* Entry = Entries.Find(StructureIndex);
	if (!Entry || Entry->bShown == bShown || !Sets.IsValidIndex(Entry->Set))
	{
		return;
	}
	Entry->bShown = bShown;
	const FSet& Set = Sets[Entry->Set];
	FTransform Visual = Entry->VisualTransform;
	FTransform Body = Entry->BodyTransform;
	if (!bShown)
	{
		Visual.AddToTranslation(HiddenOffset);
		Body.AddToTranslation(HiddenOffset);
	}
	Set.Visual->UpdateInstanceTransform(Entry->VisualInstance, Visual, true, true, true);
	if (Set.Body && Entry->BodyInstance != INDEX_NONE)
	{
		Set.Body->UpdateInstanceTransform(Entry->BodyInstance, Body, true, true, true);
	}
}

bool AMilInstancedStructures::IsShown(int32 StructureIndex) const
{
	const FEntry* Entry = Entries.Find(StructureIndex);
	return Entry && Entry->bShown;
}

void AMilInstancedStructures::BeginPlay()
{
	Super::BeginPlay();
	if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
	{
		DestroyedHandle = Engineering->OnStructureDestroyed.AddUObject(this, &AMilInstancedStructures::SetShown, false);
		RestoredHandle = Engineering->OnStructureRestored.AddUObject(this, &AMilInstancedStructures::SetShown, true);
	}
}

void AMilInstancedStructures::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr)
	{
		Engineering->OnStructureDestroyed.Remove(DestroyedHandle);
		Engineering->OnStructureRestored.Remove(RestoredHandle);
	}
	Super::EndPlay(EndPlayReason);
}
