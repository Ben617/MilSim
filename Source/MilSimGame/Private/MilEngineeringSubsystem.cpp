#include "MilEngineeringSubsystem.h"
#include "Engine/World.h"
#include "MilCover.h"
#include "MilCoverSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilSimLog.h"
#include "MilSimulationSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

bool UMilEngineeringSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilEngineeringSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	CoverSubsystem = Collection.InitializeDependency<UMilCoverSubsystem>();
}

int32 UMilEngineeringSubsystem::RegisterStructure(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, const FGameplayTag& Faction,
	float BuildProgress, AActor* Actor)
{
	FMilStructureState State;
	State.Definition = &Definition;
	State.Location = Location;
	State.Yaw = Yaw;
	State.Faction = Faction;
	State.Health = Definition.MaxHealth;
	State.BuildProgress = FMath::Clamp(BuildProgress, 0.f, 1.f);
	State.Actor = Actor;
	KeepDefinitions.AddUnique(&Definition);
	const int32 Index = Structures.Add(State);
	// Plaetze als Deckungspunkte (hoch: Soldat in Stellung ist auch stehend geschuetzt), Schutzrichtung = Blickrichtung des Platzes
	TArray<FMilCoverPoint> Points;
	for (const FMilStructureSlot& Slot : Definition.Slots)
	{
		FMilCoverPoint& Point = Points.AddDefaulted_GetRef();
		Point.Location = MilSim::Structure::SlotLocation(Location, Yaw, Slot);
		Point.ProtectDirection = FRotator(0.f, Yaw + Slot.Yaw, 0.f).Vector();
		Point.Height = EMilCoverHeight::High;
	}
	if (CoverSubsystem && !Points.IsEmpty())
	{
		CoverSubsystem->AddPoints(Points);
	}
	UE_LOG(LogMilSim, Log, TEXT("Bauwerk %s bei %s (%s, %d Plaetze)"), *Definition.DisplayName.ToString(), *Location.ToCompactString(),
		Faction.IsValid() ? *Faction.ToString() : TEXT("neutral"), Definition.Slots.Num());
	return Index;
}

void UMilEngineeringSubsystem::SimulateStep(float StepSeconds)
{
	if (Structures.IsEmpty())
	{
		return;
	}
	Accumulator += StepSeconds;
	if (Accumulator < UpdateSeconds)
	{
		return;
	}
	Accumulator -= UpdateSeconds;
	UpdateOccupancy();
}

void UMilEngineeringSubsystem::UpdateOccupancy()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	StructureOfUnit.Init(INDEX_NONE, Store.Num());
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	const bool bGrid = Simulation && Simulation->GetSpatialGrid().Num() == Store.Num();
	TArray<int32> Candidates;
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		const FMilStructureState& Structure = Structures[s];
		if (Structure.bDestroyed || !Structure.Definition)
		{
			continue;
		}
		const FVector2D& Half = Structure.Definition->HalfExtent;
		Candidates.Reset();
		if (bGrid)
		{
			Simulation->GetSpatialGrid().QueryRadius(Structure.Location, static_cast<float>(Half.Size()) + 100.f, Candidates);
		}
		else
		{
			for (int32 i = 0; i < Store.Num(); ++i) { Candidates.Add(i); }
		}
		for (const int32 i : Candidates)
		{
			if (!Store.GetIdentities().IsValidIndex(i) || StructureOfUnit[i] != INDEX_NONE || CrewSubsystem->IsInVehicle(i)
				|| (Structure.Faction.IsValid() && Store.GetIdentities()[i].Faction != Structure.Faction)
				|| !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Half, Store.GetTransforms()[i].Location, 50.f))
			{
				continue;
			}
			StructureOfUnit[i] = s;
		}
	}
}

float UMilEngineeringSubsystem::DamageFactor(int32 UnitIndex, EMilStructureThreat Threat, const FVector* Impact) const
{
	const int32 s = GetStructureOfUnit(UnitIndex);
	if (!Structures.IsValidIndex(s) || Structures[s].bDestroyed || !Structures[s].Definition)
	{
		return 1.f;
	}
	const FMilStructureState& Structure = Structures[s];
	if (Threat == EMilStructureThreat::Indirect && Impact)
	{
		const FMilUnitStore& Store = UnitSubsystem->GetStore();
		if (Store.GetTransforms().IsValidIndex(UnitIndex)
			&& FVector::DistSquared2D(*Impact, Store.GetTransforms()[UnitIndex].Location) <= FMath::Square(Structure.Definition->DirectHitRadius))
		{
			return 1.f; // Volltreffer
		}
	}
	return MilSim::Structure::DamageFactor(*Structure.Definition, Threat, Structure.BuildProgress);
}
