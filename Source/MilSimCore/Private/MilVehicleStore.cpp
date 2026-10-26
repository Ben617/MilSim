#include "MilVehicleStore.h"
#include "MilVehicleDefinition.h"
#include "MilWeaponCycle.h"

const FPrimaryAssetType UMilAmmoDefinition::PrimaryAssetType(TEXT("MilAmmoDefinition"));
const FPrimaryAssetType UMilVehicleDefinition::PrimaryAssetType(TEXT("MilVehicleDefinition"));

int32 UMilVehicleDefinition::FindSeat(const FGameplayTag& Role) const
{
	return Seats.IndexOfByPredicate([&Role](const FMilVehicleSeatDef& Seat) { return Seat.Role == Role; });
}

int32 UMilVehicleDefinition::CountSeats(const FGameplayTag& Role) const
{
	int32 Count = 0;
	for (const FMilVehicleSeatDef& Seat : Seats)
	{
		Count += Seat.Role == Role ? 1 : 0;
	}
	return Count;
}

int32 UMilVehicleDefinition::FindZone(const FGameplayTag& Zone) const
{
	return Zones.IndexOfByPredicate([&Zone](const FMilVehicleZoneDef& Def) { return Def.Zone == Zone; });
}

FMilVehicleId FMilVehicleStore::AddLoaded(const UMilVehicleDefinition& Definition, const FMilVehicleIdentity& Identity,
	const FMilVehicleTransform& Transform, const FMilVehicleMotion& Motion, const FMilVehicleState& State,
	const FMilVehicleRuntime& Runtime)
{
	// SL-M1: Das Fahrzeug kommt mit seiner alten Kennung zurueck; der Allokator wird nachgezogen, damit neue
	// Fahrzeuge keine schon vergebene Nummer bekommen.
	Identities.Add(Identity);
	Definitions.Add(&Definition);
	Transforms.Add(Transform);
	PreviousTransforms.Add(Transform);
	Motions.Add(Motion);
	States.Add(State);
	Runtimes.Add(Runtime);
	IdToIndex.Add(Identity.Id, Identities.Num() - 1);
	IdAllocator.ReserveUpTo(Identity.Id.Value);
	return Identity.Id;
}

FMilVehicleId FMilVehicleStore::Add(const UMilVehicleDefinition& Definition, const FMilVehicleSpawnParams& Params)
{
	const FMilVehicleId Id = IdAllocator.Allocate<FMilVehicleId>();
	FMilVehicleIdentity& Identity = Identities.AddDefaulted_GetRef();
	Identity.Id = Id;
	Identity.Faction = Params.Faction;
	Identity.Org = Params.Org;
	Definitions.Add(&Definition);

	FMilVehicleTransform& Transform = Transforms.AddDefaulted_GetRef();
	Transform.Location = Params.Location;
	Transform.Yaw = Params.Yaw;
	PreviousTransforms.Add(Transform);

	FMilVehicleMotion& Motion = Motions.AddDefaulted_GetRef();
	Motion.TargetLocation = Params.Location;
	Motion.Band = Definition.Flight.DefaultBand; // Luftfahrzeuge (C-M1)

	FMilVehicleState& State = States.AddDefaulted_GetRef();
	State.Fuel = Definition.Fuel.Capacity * FMath::Clamp(Params.FuelFraction, 0.f, 1.f);
	State.RandomSeed = static_cast<int32>(Id.Value * 2246822519u);

	FMilVehicleRuntime& Runtime = Runtimes.AddDefaulted_GetRef();
	Runtime.Countermeasures = Definition.Flight.Countermeasures; // Taeuschkoerper (C-M1)
	Runtime.Seats.Init(FMilUnitId(), Definition.Seats.Num());
	// Startladung (P6-M1)
	for (const FMilInventoryItem& Item : Definition.Cargo.InitialCargo)
	{
		if (Definition.Cargo.AllowsSupply(Item.Supply))
		{
			Runtime.Cargo.Add(Item.Supply, Item.Amount);
		}
	}
	for (const FMilVehicleZoneDef& Zone : Definition.Zones)
	{
		Runtime.ZoneHealth.Add(Zone.MaxHealth);
	}
	for (const FMilWeaponStationDef& StationDef : Definition.WeaponStations)
	{
		FMilWeaponStationState& Station = Runtime.Stations.AddDefaulted_GetRef();
		int32 TotalRounds = 0;
		for (const FMilAmmoLoad& Load : StationDef.Ammo)
		{
			Station.Rounds.Add(Load.Rounds);
			TotalRounds += Load.Rounds;
		}
		if (StationDef.Weapon)
		{
			Station.Stats = StationDef.Weapon->Stats;
			// Zyklus ueber Magazine/Gurte der Waffe; Bestand je Munitionssorte zaehlt Rounds
			Station.Weapon = MilSim::Weapons::MakeInitialState(Station.Stats, FMath::DivideAndRoundUp(TotalRounds, FMath::Max(1, Station.Stats.MagazineCapacity)));
		}
		Station.RandomSeed = static_cast<int32>((Id.Value * 31u + Runtime.Stations.Num()) * 2654435761u);
		Station.SearchCooldown = (Id.Value % 10) * 0.05f;
	}

	IdToIndex.Add(Id, Identities.Num() - 1);
	return Id;
}

bool FMilVehicleStore::Remove(FMilVehicleId Id)
{
	int32 Index = INDEX_NONE;
	if (!IdToIndex.RemoveAndCopyValue(Id, Index))
	{
		return false;
	}
	const int32 LastIndex = Identities.Num() - 1;
	Identities.RemoveAtSwap(Index, EAllowShrinking::No);
	Definitions.RemoveAtSwap(Index, EAllowShrinking::No);
	Transforms.RemoveAtSwap(Index, EAllowShrinking::No);
	PreviousTransforms.RemoveAtSwap(Index, EAllowShrinking::No);
	Motions.RemoveAtSwap(Index, EAllowShrinking::No);
	States.RemoveAtSwap(Index, EAllowShrinking::No);
	Runtimes.RemoveAtSwap(Index, EAllowShrinking::No);
	if (Index != LastIndex)
	{
		IdToIndex[Identities[Index].Id] = Index;
	}
	return true;
}

void FMilVehicleStore::Reset()
{
	Identities.Reset();
	Definitions.Reset();
	Transforms.Reset();
	PreviousTransforms.Reset();
	Motions.Reset();
	States.Reset();
	Runtimes.Reset();
	IdToIndex.Reset();
}

int32 FMilVehicleStore::IndexOf(FMilVehicleId Id) const
{
	const int32* Index = IdToIndex.Find(Id);
	return Index ? *Index : INDEX_NONE;
}

const UMilVehicleDefinition* FMilVehicleStore::FindDefinition(FMilVehicleId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? Definitions[Index] : nullptr;
}

const FMilVehicleIdentity* FMilVehicleStore::FindIdentity(FMilVehicleId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Identities[Index] : nullptr;
}

const FMilVehicleTransform* FMilVehicleStore::FindTransform(FMilVehicleId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Transforms[Index] : nullptr;
}

FMilVehicleTransform* FMilVehicleStore::FindTransformMutable(FMilVehicleId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Transforms[Index] : nullptr;
}

const FMilVehicleMotion* FMilVehicleStore::FindMotion(FMilVehicleId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Motions[Index] : nullptr;
}

FMilVehicleMotion* FMilVehicleStore::FindMotionMutable(FMilVehicleId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Motions[Index] : nullptr;
}

const FMilVehicleState* FMilVehicleStore::FindState(FMilVehicleId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &States[Index] : nullptr;
}

FMilVehicleState* FMilVehicleStore::FindStateMutable(FMilVehicleId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &States[Index] : nullptr;
}

const FMilVehicleRuntime* FMilVehicleStore::FindRuntime(FMilVehicleId Id) const
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Runtimes[Index] : nullptr;
}

FMilVehicleRuntime* FMilVehicleStore::FindRuntimeMutable(FMilVehicleId Id)
{
	const int32 Index = IndexOf(Id);
	return Index != INDEX_NONE ? &Runtimes[Index] : nullptr;
}

int32 FMilVehicleStore::FindSeatOf(FMilVehicleId Vehicle, FMilUnitId Unit) const
{
	const FMilVehicleRuntime* Runtime = FindRuntime(Vehicle);
	return Runtime && Unit.IsValid() ? Runtime->Seats.IndexOfByKey(Unit) : INDEX_NONE;
}

int32 FMilVehicleStore::CountOccupants(FMilVehicleId Vehicle) const
{
	int32 Count = 0;
	if (const FMilVehicleRuntime* Runtime = FindRuntime(Vehicle))
	{
		for (const FMilUnitId Seat : Runtime->Seats)
		{
			Count += Seat.IsValid() ? 1 : 0;
		}
	}
	return Count;
}

void FMilVehicleStore::SetOrg(FMilVehicleId Id, FMilOrgId Org)
{
	const int32 Index = IndexOf(Id);
	if (Index != INDEX_NONE)
	{
		Identities[Index].Org = Org;
	}
}
