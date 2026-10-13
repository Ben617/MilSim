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
	Accumulator += StepSeconds;
	if (Accumulator < UpdateSeconds)
	{
		return;
	}
	Accumulator -= UpdateSeconds;
	for (int32 d = 0; d < Depots.Num(); ++d)
	{
		UpdateCapture(d);
		FMilDepotState& Depot = Depots[d];
		ResupplyArea(Depot.Stock, Depot.Faction, Depot.Location, Depot.Radius, INDEX_NONE);
	}
	UpdateLoading();
	// Ausgabe im Feld: stehende Nachschubfahrzeuge mit Ladung (nicht waehrend Laden/Entladen)
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		FMilVehicleRuntime& Runtime = VStore.GetRuntimesMutable()[v];
		if (!Definition || Definition->Cargo.CapacityKg <= 0.f || Runtime.Cargo.IsEmpty() || VStore.GetStates()[v].bDestroyed
			|| FMath::Abs(VStore.GetMotions()[v].Speed) > 50.f || IsLoading(VStore.GetIdentities()[v].Id))
		{
			continue;
		}
		ResupplyArea(Runtime.Cargo, VStore.GetIdentities()[v].Faction, VStore.GetTransforms()[v].Location, FieldIssueRadius, v);
	}
}

bool UMilLogisticsSubsystem::CanLoadAt(FMilVehicleId Vehicle) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const UMilVehicleDefinition* Definition = VStore.FindDefinition(Vehicle);
	const FMilVehicleIdentity* Identity = VStore.FindIdentity(Vehicle);
	return Definition && Identity && Definition->Cargo.CapacityKg > 0.f && !VStore.FindState(Vehicle)->bDestroyed
		&& FindDepotAt(VStore.FindTransform(Vehicle)->Location, Identity->Faction) != INDEX_NONE;
}

bool UMilLogisticsSubsystem::StartLoading(FMilVehicleId Vehicle, bool bUnload)
{
	if (!CanLoadAt(Vehicle))
	{
		return false;
	}
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const int32 Depot = FindDepotAt(VStore.FindTransform(Vehicle)->Location, VStore.FindIdentity(Vehicle)->Faction);
	LoadTasks.RemoveAll([&](const FLoadTask& Task) { return Task.Vehicle == Vehicle; });
	LoadTasks.Add({ Vehicle, Depot, bUnload });
	UE_LOG(LogMilSim, Log, TEXT("%s: %s im Depot %s"), *Vehicle.ToString(), bUnload ? TEXT("Entladen") : TEXT("Laden"), *Depots[Depot].Name);
	return true;
}

bool UMilLogisticsSubsystem::IsLoading(FMilVehicleId Vehicle) const
{
	return LoadTasks.ContainsByPredicate([&](const FLoadTask& Task) { return Task.Vehicle == Vehicle; });
}

void UMilLogisticsSubsystem::UpdateLoading()
{
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	const FMilSupplyCatalog& Supplies = GetCatalog();
	for (int32 t = LoadTasks.Num() - 1; t >= 0; --t)
	{
		const FLoadTask Task = LoadTasks[t];
		const int32 v = VStore.IndexOf(Task.Vehicle);
		FMilDepotState* Depot = Depots.IsValidIndex(Task.Depot) ? &Depots[Task.Depot] : nullptr;
		// Abbruch: Fahrzeug weg/zerstoert, Depot verloren oder Fahrzeug aus dem Ladebereich gefahren
		if (v == INDEX_NONE || !Depot || VStore.GetStates()[v].bDestroyed || Depot->Faction != VStore.GetIdentities()[v].Faction
			|| FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Depot->Location) > FMath::Square(Depot->Radius))
		{
			LoadTasks.RemoveAt(t);
			continue;
		}
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		FMilInventory& Cargo = VStore.GetRuntimesMutable()[v].Cargo;
		float BudgetKg = LoadKgPerSecond * UpdateSeconds;
		bool bMoved = false;
		auto Transfer = [&](FMilInventory& From, FMilInventory& To, const FGameplayTag& Supply, float Wanted, float CapacityKg, float CapacityM3)
		{
			const UMilSupplyDefinition* SupplyDef = Supplies.Find(Supply);
			if (!SupplyDef || Wanted <= 0.f || BudgetKg <= 0.f)
			{
				return;
			}
			float Amount = FMath::Min(Wanted, From.Get(Supply));
			Amount = FMath::Min(Amount, Supplies.MaxAddable(To, Supply, CapacityKg, CapacityM3));
			if (SupplyDef->WeightKg > 0.f)
			{
				Amount = FMath::Min(Amount, BudgetKg / SupplyDef->WeightKg);
			}
			Amount = SupplyDef->WeightKg >= 1.f ? FMath::FloorToFloat(Amount) : Amount; // schwere Gueter stueckweise
			if (Amount <= 0.f)
			{
				return;
			}
			To.Add(Supply, From.Remove(Supply, Amount));
			BudgetKg -= Amount * SupplyDef->WeightKg;
			bMoved = true;
		};
		if (Task.bUnload)
		{
			const TArray<FMilInventoryItem> Items = Cargo.Items;
			for (const FMilInventoryItem& Item : Items)
			{
				Transfer(Cargo, Depot->Stock, Item.Supply, Item.Amount, Depot->CapacityKg, 0.f);
			}
		}
		else
		{
			// Sollbeladung = Startladung der Definition
			for (const FMilInventoryItem& Item : Definition->Cargo.InitialCargo)
			{
				if (Definition->Cargo.AllowsSupply(Item.Supply))
				{
					Transfer(Depot->Stock, Cargo, Item.Supply, Item.Amount - Cargo.Get(Item.Supply), Definition->Cargo.CapacityKg, Definition->Cargo.CapacityM3);
				}
			}
		}
		if (!bMoved)
		{
			UE_LOG(LogMilSim, Log, TEXT("%s: %s beendet (Ladung %.0f kg)"), *Task.Vehicle.ToString(), Task.bUnload ? TEXT("Entladen") : TEXT("Laden"),
				Supplies.WeightOf(Cargo));
			LoadTasks.RemoveAt(t);
		}
	}
}

void UMilLogisticsSubsystem::ResupplyArea(FMilInventory& Stock, const FGameplayTag& Faction, const FVector& Location, float Radius, int32 ExcludeVehicle)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilSupplyCatalog& Supplies = GetCatalog();
	const FGameplayTag RifleSupply = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle"), false);
	const FGameplayTag GrenadeSupply = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Grenade"), false);
	const FGameplayTag FuelSupply = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Fuel"), false);
	const double RadiusSquared = FMath::Square(Radius);
	// Soldaten zu Fuss im Ladebereich: je Durchgang ein Anteil
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (Store.GetIdentities()[i].Faction != Faction || !MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i)
			|| FVector::DistSquared2D(Store.GetTransforms()[i].Location, Location) > RadiusSquared)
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
			const int32 Taken = FMath::FloorToInt(Stock.Remove(Supply.IsValid() ? Supply : RifleSupply, static_cast<float>(Wanted)));
			const int32 Used = MilSim::Supply::RefillMagazines(Weapon, Capacity, Definition->MagazineCount, Taken);
			Stock.Add(Supply.IsValid() ? Supply : RifleSupply, static_cast<float>(Taken - Used));
		}
		if (Need.Grenades > 0 && Stock.Remove(GrenadeSupply, 1.f) >= 1.f)
		{
			++Combat.Grenades;
		}
		if (Need.SecondaryAmmo > 0 && Secondary.Weapon)
		{
			const FGameplayTag Supply = Supplies.ForWeaponClass(Secondary.Weapon->Stats.WeaponClass);
			if (Supply.IsValid() && Stock.Remove(Supply, 1.f) >= 1.f)
			{
				++Secondary.Ammo;
			}
		}
	}
	// Fahrzeuge der Fraktion im Ladebereich: Kraftstoff und Stationsmunition
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		if (v == ExcludeVehicle || VStore.GetIdentities()[v].Faction != Faction || VStore.GetStates()[v].bDestroyed
			|| FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Location) > RadiusSquared)
		{
			continue;
		}
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		FMilVehicleState& State = VStore.GetStatesMutable()[v];
		const float FuelMissing = Definition->Fuel.Capacity - State.Fuel;
		if (FuelMissing > 0.f)
		{
			State.Fuel += Stock.Remove(FuelSupply, FMath::Min(FuelMissing, FuelLitersPerSecond * UpdateSeconds));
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
					const int32 Taken = FMath::FloorToInt(Stock.Remove(Supply, static_cast<float>(FMath::Min(Missing, StationRoundsPerUpdate))));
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
