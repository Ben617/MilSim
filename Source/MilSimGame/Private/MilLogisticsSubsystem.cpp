#include "MilLogisticsSubsystem.h"
#include "Engine/World.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponCycle.h"

bool UMilLogisticsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilLogisticsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
}

const FMilSupplyCatalog& UMilLogisticsSubsystem::GetCatalog() const
{
	if (!bCatalogLoaded)
	{
		bCatalogLoaded = true;
		for (const TSoftObjectPtr<UMilSupplyDefinition>& Soft : GetDefault<UMilSimSettings>()->SupplyDefinitions)
		{
			if (const UMilSupplyDefinition* Definition = Soft.LoadSynchronous())
			{
				LoadedDefinitions.Add(Definition);
				Catalog.Add(Definition);
			}
		}
		UE_LOG(LogMilSim, Log, TEXT("Logistik: %d Gueterarten geladen"), Catalog.Num());
	}
	return Catalog;
}

int32 UMilLogisticsSubsystem::RegisterDepot(const FMilDepotState& Depot)
{
	UE_LOG(LogMilSim, Log, TEXT("Depot %s (%s) bei %s, Ladebereich %.0f m, %d Gueterarten"), *Depot.Name, *Depot.Faction.ToString(),
		*Depot.Location.ToCompactString(), Depot.Radius / 100.f, Depot.Stock.Items.Num());
	return Depots.Add(Depot);
}

int32 UMilLogisticsSubsystem::FindDepotAt(const FVector& Location, const FGameplayTag& Faction) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = TNumericLimits<double>::Max();
	for (int32 d = 0; d < Depots.Num(); ++d)
	{
		const double Distance = FVector::DistSquared2D(Location, Depots[d].Location);
		if (Depots[d].Faction == Faction && Distance <= FMath::Square(Depots[d].Radius) && Distance < BestDistance)
		{
			Best = d;
			BestDistance = Distance;
		}
	}
	return Best;
}

void UMilLogisticsSubsystem::SimulateStep(float StepSeconds)
{
	if (Depots.IsEmpty())
	{
		return;
	}
	Accumulator += StepSeconds;
	if (Accumulator < UpdateSeconds)
	{
		return;
	}
	Accumulator -= UpdateSeconds;
	for (int32 d = 0; d < Depots.Num(); ++d)
	{
		UpdateCapture(d);
		ResupplyAtDepot(Depots[d]);
	}
}

void UMilLogisticsSubsystem::ResupplyAtDepot(FMilDepotState& Depot)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilSupplyCatalog& Supplies = GetCatalog();
	const FGameplayTag RifleSupply = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle"), false);
	const FGameplayTag GrenadeSupply = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Grenade"), false);
	const FGameplayTag FuelSupply = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Fuel"), false);
	const double RadiusSquared = FMath::Square(Depot.Radius);
	// Soldaten zu Fuss im Ladebereich: je Durchgang ein Anteil
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (Store.GetIdentities()[i].Faction != Depot.Faction || !MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i)
			|| FVector::DistSquared2D(Store.GetTransforms()[i].Location, Depot.Location) > RadiusSquared)
		{
			continue;
		}
		const UMilUnitDefinition* Definition = UnitSubsystem->FindDefinition(Store.GetIdentities()[i].Id);
		if (!Definition)
		{
			continue;
		}
		FMilUnitWeaponState& Weapon = Store.GetWeaponStatesMutable()[i];
		const int32 Capacity = Store.GetWeaponStats()[i].MagazineCapacity;
		FMilUnitCombat& Combat = Store.GetCombatMutable()[i];
		FMilUnitSecondary& Secondary = Store.GetSecondaryMutable()[i];
		const MilSim::Supply::FSoldierNeed Need = MilSim::Supply::SoldierNeed(Weapon, Capacity, Definition->MagazineCount,
			Combat.Grenades, Definition->GrenadeCount, Secondary.Ammo, Secondary.Weapon ? Definition->SecondaryAmmo : 0);
		if (Need.IsZero())
		{
			continue;
		}
		if (Need.Rounds > 0)
		{
			const FGameplayTag Supply = Definition->PrimaryWeapon ? Supplies.ForAmmo(Definition->PrimaryWeapon->Stats.AmmoType) : RifleSupply;
			const int32 Wanted = FMath::Min(Need.Rounds, RoundsPerUpdate);
			const int32 Taken = FMath::FloorToInt(Depot.Stock.Remove(Supply.IsValid() ? Supply : RifleSupply, static_cast<float>(Wanted)));
			const int32 Used = MilSim::Supply::RefillMagazines(Weapon, Capacity, Definition->MagazineCount, Taken);
			Depot.Stock.Add(Supply.IsValid() ? Supply : RifleSupply, static_cast<float>(Taken - Used));
		}
		if (Need.Grenades > 0 && Depot.Stock.Remove(GrenadeSupply, 1.f) >= 1.f)
		{
			++Combat.Grenades;
		}
		if (Need.SecondaryAmmo > 0 && Secondary.Weapon)
		{
			const FGameplayTag Supply = Supplies.ForWeaponClass(Secondary.Weapon->Stats.WeaponClass);
			if (Supply.IsValid() && Depot.Stock.Remove(Supply, 1.f) >= 1.f)
			{
				++Secondary.Ammo;
			}
		}
	}
	// Fahrzeuge der Fraktion im Ladebereich: Kraftstoff und Stationsmunition
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		if (VStore.GetIdentities()[v].Faction != Depot.Faction || VStore.GetStates()[v].bDestroyed
			|| FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Depot.Location) > RadiusSquared)
		{
			continue;
		}
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		FMilVehicleState& State = VStore.GetStatesMutable()[v];
		const float FuelMissing = Definition->Fuel.Capacity - State.Fuel;
		if (FuelMissing > 0.f)
		{
			State.Fuel += Depot.Stock.Remove(FuelSupply, FMath::Min(FuelMissing, FuelLitersPerSecond * UpdateSeconds));
		}
		FMilVehicleRuntime& Runtime = VStore.GetRuntimesMutable()[v];
		for (int32 s = 0; s < Definition->WeaponStations.Num() && s < Runtime.Stations.Num(); ++s)
		{
			const FMilWeaponStationDef& StationDef = Definition->WeaponStations[s];
			FMilWeaponStationState& Station = Runtime.Stations[s];
			int32 Total = 0, Added = 0;
			for (int32 k = 0; k < StationDef.Ammo.Num() && k < Station.Rounds.Num(); ++k)
			{
				const FMilAmmoLoad& Load = StationDef.Ammo[k];
				const int32 Missing = Load.Rounds - Station.Rounds[k];
				const FGameplayTag Supply = Load.Ammo ? Supplies.ForAmmo(Load.Ammo->AmmoType) : FGameplayTag();
				if (Missing > 0 && Supply.IsValid())
				{
					const int32 Taken = FMath::FloorToInt(Depot.Stock.Remove(Supply, static_cast<float>(FMath::Min(Missing, StationRoundsPerUpdate))));
					Station.Rounds[k] += Taken;
					Added += Taken;
				}
				Total += Load.Rounds;
			}
			if (Added > 0 && StationDef.Weapon)
			{
				// Magazine bzw. Gurte der Stationswaffe mit auffuellen
				const int32 Capacity = FMath::Max(1, Station.Stats.MagazineCapacity);
				MilSim::Supply::RefillMagazines(Station.Weapon, Capacity, FMath::DivideAndRoundUp(Total, Capacity), Added);
			}
		}
	}
}

void UMilLogisticsSubsystem::UpdateCapture(int32 DepotIndex)
{
	FMilDepotState& Depot = Depots[DepotIndex];
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const double RadiusSquared = FMath::Square(Depot.Radius);
	int32 Defenders = 0;
	TMap<FGameplayTag, int32> Attackers;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (!MilSim::Health::CanAct(Store.GetHealth()[i]) || FVector::DistSquared2D(Store.GetTransforms()[i].Location, Depot.Location) > RadiusSquared)
		{
			continue;
		}
		const FGameplayTag& Faction = Store.GetIdentities()[i].Faction;
		if (Faction == Depot.Faction)
		{
			++Defenders;
		}
		else
		{
			++Attackers.FindOrAdd(Faction);
		}
	}
	if (Defenders > 0 || Attackers.IsEmpty())
	{
		return;
	}
	// Einnehmen: staerkste Fraktion im Ladebereich ohne handlungsfaehige Verteidiger uebernimmt das Depot samt Bestand
	FGameplayTag NewFaction;
	int32 Most = 0;
	for (const TPair<FGameplayTag, int32>& Pair : Attackers)
	{
		if (Pair.Value > Most || (Pair.Value == Most && Pair.Key.ToString() < NewFaction.ToString()))
		{
			NewFaction = Pair.Key;
			Most = Pair.Value;
		}
	}
	const FGameplayTag OldFaction = Depot.Faction;
	Depot.Faction = NewFaction;
	UE_LOG(LogMilSim, Log, TEXT("Depot %s eingenommen: %s -> %s (%d Soldaten im Ladebereich)"), *Depot.Name, *OldFaction.ToString(), *NewFaction.ToString(), Most);
	OnDepotCaptured.Broadcast(DepotIndex, OldFaction, NewFaction);
}
