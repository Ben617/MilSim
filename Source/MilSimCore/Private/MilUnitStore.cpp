#include "MilUnitStore.h"
#include "MilGameplayTags.h"
#include "MilWeaponCycle.h"
#include "MilPosture.h"
#include "MilSimLog.h"

FMilUnitId FMilUnitStore::Add(const FPrimaryAssetId& DefinitionId, const FMilUnitStats& InStats, const FMilUnitSpawnParams& Params,
	const FMilWeaponStats* Weapon, int32 MagazineCount)
{
	const FMilUnitId Id = IdAllocator.Allocate<FMilUnitId>();

	FMilUnitIdentity& Identity = Identities.AddDefaulted_GetRef();
	Identity.Id = Id;
	Identity.DefinitionId = DefinitionId;
	Identity.OrgId = Params.Org;
	Identity.Faction = Params.Faction;
	Identity.Role = Params.Role;

	FMilUnitTransform& Transform = Transforms.AddDefaulted_GetRef();
	Transform.Location = Params.Location;
	Transform.Yaw = Params.Yaw;
	PreviousTransforms.Add(Transform);

	Movements.AddDefaulted();
	Paths.AddDefaulted();
	FormationSlots.AddDefaulted();
	Health.Add(MilSim::Health::MakeInitialHealth(InStats));
	Postures.Add(MilSim::Posture::MakeInitial(Params.Posture.IsValid() ? Params.Posture : MilSimTags::Posture_Standing.GetTag()));
	Morale.AddDefaulted();
	Experience.AddDefaulted();
	Training.AddDefaulted();
	Secondary.AddDefaulted();
	Fatigue.AddDefaulted();
	FMilUnitCombat& UnitCombat = Combat.AddDefaulted_GetRef();
	UnitCombat.ROE = Params.ROE.IsValid() ? Params.ROE : MilSimTags::ROE_FireAtWill.GetTag();
	UnitCombat.RandomSeed = static_cast<int32>(Id.Value * 2654435761u);	// fester Startwert je Einheit
	UnitCombat.SearchCooldown = (Id.Value % 10) * 0.05f;					// Zielsuche staffeln
	WeaponStats.Add(Weapon ? *Weapon : FMilWeaponStats());
	WeaponStates.Add(Weapon ? MilSim::Weapons::MakeInitialState(*Weapon, MagazineCount) : FMilUnitWeaponState());

	FMilUnitOrderState& Order = OrderStates.AddDefaulted_GetRef();
	Order.State = MilSimTags::UnitState_Idle;
	Order.TargetLocation = Params.Location;

	Stats.Add(InStats);
	PostureCache.AddDefaulted();
	PostureCacheValid.Add(0);

	IdToIndex.Add(Id, Identities.Num() - 1);
	return Id;
}

bool FMilUnitStore::Remove(FMilUnitId Id)
{
	int32 Index = INDEX_NONE;
	if (!IdToIndex.RemoveAndCopyValue(Id, Index))
	{
		return false;
	}

	const int32 LastIndex = Identities.Num() - 1;
	Identities.RemoveAtSwap(Index, EAllowShrinking::No);
	Transforms.RemoveAtSwap(Index, EAllowShrinking::No);
	PreviousTransforms.RemoveAtSwap(Index, EAllowShrinking::No);
	Movements.RemoveAtSwap(Index, EAllowShrinking::No);
	Paths.RemoveAtSwap(Index, EAllowShrinking::No);
	FormationSlots.RemoveAtSwap(Index, EAllowShrinking::No);
	Health.RemoveAtSwap(Index, EAllowShrinking::No);
	Postures.RemoveAtSwap(Index, EAllowShrinking::No);
	Combat.RemoveAtSwap(Index, EAllowShrinking::No);
	Morale.RemoveAtSwap(Index, EAllowShrinking::No);
	Experience.RemoveAtSwap(Index, EAllowShrinking::No);
	Training.RemoveAtSwap(Index, EAllowShrinking::No);
	Secondary.RemoveAtSwap(Index, EAllowShrinking::No);
	Fatigue.RemoveAtSwap(Index, EAllowShrinking::No);
	WeaponStats.RemoveAtSwap(Index, EAllowShrinking::No);
	WeaponStates.RemoveAtSwap(Index, EAllowShrinking::No);
	OrderStates.RemoveAtSwap(Index, EAllowShrinking::No);
	Stats.RemoveAtSwap(Index, EAllowShrinking::No);
	PostureCache.RemoveAtSwap(Index, EAllowShrinking::No);
	PostureCacheValid.RemoveAtSwap(Index, EAllowShrinking::No);

	if (Index != LastIndex)
	{
		IdToIndex[Identities[Index].Id] = Index;
	}
	return true;
}

void FMilUnitStore::Reset()
{
	Identities.Reset();
	Transforms.Reset();
	PreviousTransforms.Reset();
	Movements.Reset();
	Paths.Reset();
	FormationSlots.Reset();
	Health.Reset();
	Postures.Reset();
	Combat.Reset();
	Morale.Reset();
	Experience.Reset();
	Training.Reset();
	Secondary.Reset();
	Fatigue.Reset();
	WeaponStats.Reset();
	WeaponStates.Reset();
	OrderStates.Reset();
	Stats.Reset();
	PostureCache.Reset();
	PostureCacheValid.Reset();
	IdToIndex.Reset();
	// IdAllocator bleibt: IDs werden nie wiederverwendet.
}

void FMilUnitStore::RebuildAfterLoad()
{
	// Sicherheitsnetz: Alle Felder laufen parallel zu Identities. Fehlt einem Feld die Markierung als speicherbar,
	// kaeme es leer zurueck und der naechste Zugriff liefe ins Leere - deshalb hier gleich lang ziehen und warnen.
	const int32 Count = Identities.Num();
	auto Fit = [Count](auto& Array, const TCHAR* Name)
	{
		if (Array.Num() != Count)
		{
			UE_LOG(LogMilSim, Warning, TEXT("Spielstand: Feld %s hat %d statt %d Eintraege - wird angeglichen"),
				Name, Array.Num(), Count);
			Array.SetNum(Count);
		}
	};
	Fit(Transforms, TEXT("Transforms"));
	Fit(Movements, TEXT("Movements"));
	Fit(OrderStates, TEXT("OrderStates"));
	Fit(Paths, TEXT("Paths"));
	Fit(FormationSlots, TEXT("FormationSlots"));
	Fit(Health, TEXT("Health"));
	Fit(Postures, TEXT("Postures"));
	Fit(Combat, TEXT("Combat"));
	Fit(Morale, TEXT("Morale"));
	Fit(Experience, TEXT("Experience"));
	Fit(Training, TEXT("Training"));
	Fit(Secondary, TEXT("Secondary"));
	Fit(Fatigue, TEXT("Fatigue"));
	Fit(WeaponStates, TEXT("WeaponStates"));
	Fit(WeaponStats, TEXT("WeaponStats"));
	Fit(Stats, TEXT("Stats"));

	IdToIndex.Reset();
	uint32 Highest = 0;
	for (int32 Index = 0; Index < Identities.Num(); ++Index)
	{
		IdToIndex.Add(Identities[Index].Id, Index);
		Highest = FMath::Max(Highest, Identities[Index].Id.Value);
	}
	IdAllocator.ReserveUpTo(Highest);
	PreviousTransforms = Transforms;	// kein Sprung in der Darstellung nach dem Laden
	PostureCache.Reset();
	PostureCache.SetNum(Count);
	PostureCacheValid.Reset();
	PostureCacheValid.SetNumZeroed(Count);
}

const FMilPostureModifiers& FMilUnitStore::GetCurrentPostureModifiers(int32 Index) const
{
	if (PostureCache.Num() != Stats.Num())
	{
		// Sicherheitsnetz, falls ein Weg die Felder ohne Add/Remove veraendert hat
		PostureCache.Reset();
		PostureCache.SetNum(Stats.Num());
		PostureCacheValid.Reset();
		PostureCacheValid.SetNumZeroed(Stats.Num());
	}
	FMilPostureModifiers& Cached = PostureCache[Index];
	const FGameplayTag& Current = Postures[Index].Current;
	if (!PostureCacheValid[Index] || Cached.Posture != Current)
	{
		Cached = MilSim::Posture::FindModifiers(Stats[Index], Current);
		PostureCacheValid[Index] = 1;
	}
	return Cached;
}

int32 FMilUnitStore::IndexOf(FMilUnitId Id) const
{
	const int32* Index = IdToIndex.Find(Id);
	return Index ? *Index : INDEX_NONE;
}

const FMilUnitIdentity* FMilUnitStore::FindIdentity(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Identities[Index] : nullptr;
}

const FMilUnitTransform* FMilUnitStore::FindTransform(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Transforms[Index] : nullptr;
}

const FMilUnitStats* FMilUnitStore::FindStats(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Stats[Index] : nullptr;
}

FMilUnitStats* FMilUnitStore::FindStatsMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	if (PostureCacheValid.IsValidIndex(Index))
	{
		PostureCacheValid[Index] = 0;	// Haltungswerte koennen sich aendern
	}
	return Index != INDEX_NONE ? &Stats[Index] : nullptr;
}

FMilUnitOrderState* FMilUnitStore::FindOrderStateMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &OrderStates[Index] : nullptr;
}

FMilUnitMovement* FMilUnitStore::FindMovementMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Movements[Index] : nullptr;
}

FMilUnitTransform* FMilUnitStore::FindTransformMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Transforms[Index] : nullptr;
}

bool FMilUnitStore::ComputeCentroid(TConstArrayView<FMilUnitId> Units, FVector& OutCentroid) const
{
	FVector Sum = FVector::ZeroVector;
	int32 Count = 0;
	for (const FMilUnitId Unit : Units)
	{
		if (const FMilUnitTransform* Transform = FindTransform(Unit))
		{
			Sum += Transform->Location;
			++Count;
		}
	}
	if (Count == 0)
	{
		return false;
	}
	OutCentroid = Sum / Count;
	return true;
}

FMilUnitPath* FMilUnitStore::FindPathMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Paths[Index] : nullptr;
}

const FMilUnitPath* FMilUnitStore::FindPath(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Paths[Index] : nullptr;
}

const FMilUnitOrderState* FMilUnitStore::FindOrderState(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &OrderStates[Index] : nullptr;
}

SIZE_T FMilUnitStore::GetAllocatedSize() const
{
	SIZE_T Size = Identities.GetAllocatedSize() + Transforms.GetAllocatedSize() + PreviousTransforms.GetAllocatedSize()
		+ Movements.GetAllocatedSize() + OrderStates.GetAllocatedSize() + Paths.GetAllocatedSize()
		+ FormationSlots.GetAllocatedSize() + Health.GetAllocatedSize() + Postures.GetAllocatedSize()
		+ Combat.GetAllocatedSize() + Morale.GetAllocatedSize() + Experience.GetAllocatedSize() + Training.GetAllocatedSize() + Secondary.GetAllocatedSize() + WeaponStates.GetAllocatedSize() + WeaponStats.GetAllocatedSize()
		+ Stats.GetAllocatedSize() + IdToIndex.GetAllocatedSize();
	for (const FMilUnitPath& Path : Paths)
	{
		Size += Path.Waypoints.GetAllocatedSize();
	}
	for (const FMilUnitWeaponState& Weapon : WeaponStates)
	{
		Size += Weapon.Magazines.GetAllocatedSize();
	}
	for (const FMilUnitStats& UnitStats : Stats)
	{
		Size += UnitStats.Postures.GetAllocatedSize();
	}
	return Size;
}

void FMilUnitStore::CapturePreviousTransforms()
{
	PreviousTransforms = Transforms;
}

const FMilUnitFormationSlot* FMilUnitStore::FindFormationSlot(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &FormationSlots[Index] : nullptr;
}

FMilUnitFormationSlot* FMilUnitStore::FindFormationSlotMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &FormationSlots[Index] : nullptr;
}

const FMilUnitHealth* FMilUnitStore::FindHealth(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Health[Index] : nullptr;
}

FMilUnitHealth* FMilUnitStore::FindHealthMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Health[Index] : nullptr;
}

const FMilUnitWeaponState* FMilUnitStore::FindWeaponState(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &WeaponStates[Index] : nullptr;
}

FMilUnitWeaponState* FMilUnitStore::FindWeaponStateMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &WeaponStates[Index] : nullptr;
}

const FMilWeaponStats* FMilUnitStore::FindWeaponStats(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &WeaponStats[Index] : nullptr;
}

bool FMilUnitStore::CanAct(FMilUnitId Id) const
{
	const FMilUnitHealth* H = FindHealth(Id);
	return H && MilSim::Health::CanAct(*H);
}

const FMilUnitPosture* FMilUnitStore::FindPosture(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Postures[Index] : nullptr;
}

FMilUnitPosture* FMilUnitStore::FindPostureMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Postures[Index] : nullptr;
}

FMilWeaponStats* FMilUnitStore::FindWeaponStatsMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &WeaponStats[Index] : nullptr;
}

const FMilUnitExperience* FMilUnitStore::FindExperience(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Experience[Index] : nullptr;
}

FMilUnitExperience* FMilUnitStore::FindExperienceMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Experience[Index] : nullptr;
}

const FMilUnitTraining* FMilUnitStore::FindTraining(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Training[Index] : nullptr;
}

FMilUnitTraining* FMilUnitStore::FindTrainingMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Training[Index] : nullptr;
}

const FMilUnitSecondary* FMilUnitStore::FindSecondary(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Secondary[Index] : nullptr;
}

const FMilUnitFatigue* FMilUnitStore::FindFatigue(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Fatigue.IsValidIndex(Index) ? &Fatigue[Index] : nullptr;
}

FMilUnitFatigue* FMilUnitStore::FindFatigueMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Fatigue.IsValidIndex(Index) ? &Fatigue[Index] : nullptr;
}

FMilUnitSecondary* FMilUnitStore::FindSecondaryMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Secondary[Index] : nullptr;
}

const FMilUnitMorale* FMilUnitStore::FindMorale(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Morale[Index] : nullptr;
}

FMilUnitMorale* FMilUnitStore::FindMoraleMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Morale[Index] : nullptr;
}

const FMilUnitCombat* FMilUnitStore::FindCombat(FMilUnitId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Combat[Index] : nullptr;
}

FMilUnitCombat* FMilUnitStore::FindCombatMutable(FMilUnitId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Combat[Index] : nullptr;
}
