#include "MilLogisticsSubsystem.h"
#include "MilSaveGame.h"
#include "Engine/World.h"
#include "MilCrewSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "HAL/IConsoleManager.h"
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
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
}

const TCHAR* LexToString(EMilResupplyPhase Phase)
{
	switch (Phase)
	{
	case EMilResupplyPhase::Mount: return TEXT("sitzt auf");
	case EMilResupplyPhase::ToDepot: return TEXT("faehrt zum Depot");
	case EMilResupplyPhase::Loading: return TEXT("laedt");
	case EMilResupplyPhase::ToTarget: return TEXT("faehrt zum Verband");
	case EMilResupplyPhase::Issuing: return TEXT("gibt aus");
	case EMilResupplyPhase::Return: return TEXT("kehrt zurueck");
	default: return TEXT("-");
	}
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
	UpdateResupplyTasks();
	UpdateRepairs();
	AIAccumulator += UpdateSeconds;
	if (AIAccumulator >= AILogisticsSeconds)
	{
		AIAccumulator -= AILogisticsSeconds;
		UpdateAILogistics();
	}
	ShareAccumulator += UpdateSeconds;
	if (ShareAccumulator >= ShareSeconds)
	{
		ShareAccumulator -= ShareSeconds;
		ShareAmmoInOrgs();
	}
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
		const bool bTask = IssuingVehicles.Contains(VStore.GetIdentities()[v].Id);
		ResupplyArea(Runtime.Cargo, VStore.GetIdentities()[v].Faction, VStore.GetTransforms()[v].Location, bTask ? TaskIssueRadius : FieldIssueRadius, v);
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

bool UMilLogisticsSubsystem::HasSupplyVehicles(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	auto IsSupply = [&](FMilVehicleId V) { const UMilVehicleDefinition* D = VStore.FindDefinition(V); return D && D->Cargo.CapacityKg > 0.f && !D->Cargo.InitialCargo.IsEmpty(); };
	for (const FMilVehicleId V : Vehicles)
	{
		if (IsSupply(V))
		{
			return true;
		}
	}
	TArray<FMilOrgId> Covered;
	Model.FindTopOrgsFullyCovered(Units, Covered);
	for (const FMilOrgId Org : Covered)
	{
		TArray<FMilVehicleId> OrgVehicles;
		Model.CollectVehiclesRecursive(Org, OrgVehicles);
		if (OrgVehicles.ContainsByPredicate(IsSupply))
		{
			return true;
		}
	}
	return false;
}

bool UMilLogisticsSubsystem::StartResupply(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles, FMilUnitId TargetUnit,
	const FGameplayTag& Faction)
{
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	// Trupp: vollstaendig gewaehlter Verband bzw. fuehrende Gruppe des gewaehlten Fahrzeugs
	FMilOrgId Team;
	TArray<FMilOrgId> Covered;
	Model.FindTopOrgsFullyCovered(Units, Covered);
	if (!Covered.IsEmpty())
	{
		Team = Covered[0];
	}
	else if (!Vehicles.IsEmpty())
	{
		const FMilVehicleIdentity* Identity = VStore.FindIdentity(Vehicles[0]);
		Team = Identity ? Identity->Org : FMilOrgId();
	}
	// Ziel: oberster Verband der Zieleinheit
	FMilOrgId Target = Model.GetOrgOfUnit(TargetUnit);
	while (Target.IsValid() && Model.FindOrg(Target) && Model.FindOrg(Target)->Parent.IsValid())
	{
		Target = Model.FindOrg(Target)->Parent;
	}
	if (!Team.IsValid() || !Target.IsValid() || Team == Target)
	{
		return false;
	}
	FResupplyTask Task;
	Task.Team = Team;
	Task.Target = Target;
	Task.Faction = Faction;
	Model.CollectUnitsRecursive(Team, Task.Units);
	Model.CollectVehiclesRecursive(Team, Task.Vehicles);
	for (const FMilVehicleId V : Task.Vehicles)
	{
		const UMilVehicleDefinition* D = VStore.FindDefinition(V);
		if (D && D->Cargo.CapacityKg > 0.f && !D->Cargo.InitialCargo.IsEmpty() && !VStore.FindState(V)->bDestroyed)
		{
			Task.SupplyVehicles.Add(V);
		}
	}
	if (Task.SupplyVehicles.IsEmpty())
	{
		return false;
	}
	Task.Home = VStore.FindTransform(Task.SupplyVehicles[0])->Location;
	Task.Phase = EMilResupplyPhase::Mount;
	ResupplyTasks.RemoveAll([&](const FResupplyTask& Other) { return Other.Team == Team; });
	// Aufsitzen auf die Fahrzeuge des Trupps (normaler Befehlsweg)
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Mount;
		Mount.IssuerFaction = Faction;
		Mount.CommandType = MilSimTags::Command_Mount;
		Mount.Units = Task.Units;
		Commands->SubmitRequest(Mount);
	}
	UE_LOG(LogMilSim, Log, TEXT("Versorgen: %s -> %s (%d Nachschubfahrzeuge)"), *Model.FindOrg(Team)->Name, *Model.FindOrg(Target)->Name, Task.SupplyVehicles.Num());
	ResupplyTasks.Add(MoveTemp(Task));
	return true;
}

EMilResupplyPhase UMilLogisticsSubsystem::GetResupplyPhase(FMilOrgId Team) const
{
	const FResupplyTask* Task = ResupplyTasks.FindByPredicate([&](const FResupplyTask& T) { return T.Team == Team; });
	return Task ? Task->Phase : EMilResupplyPhase::None;
}

void UMilLogisticsSubsystem::SubmitMove(const FResupplyTask& Task, const FVector& Destination)
{
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Task.Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = Task.Units;
		Move.Vehicles = Task.Vehicles;
		Move.TargetLocation = Destination;
		Commands->SubmitRequest(Move);
	}
}

FMilOrgSupplyStatus UMilLogisticsSubsystem::GetOrgSupplyStatus(FMilOrgId Org) const
{
	FMilOrgSupplyStatus Status;
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Members;
	Model.CollectUnitsRecursive(Org, Members);
	int64 Rounds = 0, Target = 0;
	for (const FMilUnitId Unit : Members)
	{
		const int32 Index = Store.IndexOf(Unit);
		const UMilUnitDefinition* Definition = Index != INDEX_NONE ? UnitSubsystem->FindDefinition(Unit) : nullptr;
		if (!Definition || !MilSim::Health::CanAct(Store.GetHealth()[Index]) || !Store.GetWeaponStates()[Index].bHasWeapon)
		{
			continue;
		}
		for (const int32 R : Store.GetWeaponStates()[Index].Magazines)
		{
			Rounds += FMath::Max(0, R);
		}
		Target += static_cast<int64>(Definition->MagazineCount) * Store.GetWeaponStats()[Index].MagazineCapacity;
	}
	Status.AmmoFraction = Target > 0 ? static_cast<float>(static_cast<double>(Rounds) / Target) : 1.f;
	TArray<FMilVehicleId> OrgVehicles;
	Model.CollectVehiclesRecursive(Org, OrgVehicles);
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	float Fuel = 0.f, Capacity = 0.f;
	for (const FMilVehicleId V : OrgVehicles)
	{
		const int32 v = VStore.IndexOf(V);
		if (v == INDEX_NONE || VStore.GetStates()[v].bDestroyed)
		{
			continue;
		}
		Fuel += VStore.GetStates()[v].Fuel;
		Capacity += VStore.GetDefinitions()[v]->Fuel.Capacity;
		const FMilVehicleRuntime& Runtime = VStore.GetRuntimes()[v];
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		for (int32 z = 0; z < Definition->Zones.Num() && z < Runtime.ZoneHealth.Num(); ++z)
		{
			if (Runtime.ZoneHealth[z] < Definition->Zones[z].MaxHealth * 0.999f)
			{
				++Status.DamagedVehicles;
				break;
			}
		}
	}
	Status.FuelFraction = Capacity > 0.f ? Fuel / Capacity : 1.f;
	Status.bNeedsAmmo = Status.AmmoFraction < AmmoNeedFraction;
	Status.bNeedsFuel = Status.FuelFraction < FuelNeedFraction;
	return Status;
}

void UMilLogisticsSubsystem::UpdateResupplyTasks()
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilSupplyCatalog& Supplies = GetCatalog();
	// Angekommen: alle Nachschubfahrzeuge stehen, mindestens eines im Radius (Kolonne haelt mit Abstand)
	auto Arrived = [&](const FResupplyTask& Task, const FVector& Destination, float Radius)
	{
		bool bAnyNear = false;
		for (const FMilVehicleId V : Task.SupplyVehicles)
		{
			const int32 v = VStore.IndexOf(V);
			if (v == INDEX_NONE || VStore.GetStates()[v].bDestroyed)
			{
				continue;
			}
			if (FMath::Abs(VStore.GetMotions()[v].Speed) > 50.f)
			{
				return false; // Kolonne noch in Fahrt
			}
			bAnyNear |= FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Destination) <= FMath::Square(Radius);
		}
		return bAnyNear;
	};
	auto TargetCenter = [&](const FResupplyTask& Task, FVector& Out)
	{
		TArray<FMilUnitId> Members;
		OrganizationSubsystem->GetModel().CollectUnitsRecursive(Task.Target, Members);
		return Store.ComputeCentroid(Members, Out);
	};
	for (int32 t = ResupplyTasks.Num() - 1; t >= 0; --t)
	{
		FResupplyTask& Task = ResupplyTasks[t];
		Task.PhaseSeconds += UpdateSeconds;
		Task.SinceMove += UpdateSeconds;
		Task.SupplyVehicles.RemoveAll([&](FMilVehicleId V) { const int32 v = VStore.IndexOf(V); return v == INDEX_NONE || VStore.GetStates()[v].bDestroyed; });
		if (Task.SupplyVehicles.IsEmpty())
		{
			ResupplyTasks.RemoveAt(t);
			continue;
		}
		auto Enter = [&](EMilResupplyPhase Phase)
		{
			UE_LOG(LogMilSim, Log, TEXT("Versorgen %u: %s"), Task.Team.Value, LexToString(Phase));
			Task.Phase = Phase;
			Task.PhaseSeconds = 0.f;
			Task.SinceMove = 1000.f; // sofort Fahrbefehl
		};
		switch (Task.Phase)
		{
		case EMilResupplyPhase::Mount:
		{
			// Warten, bis niemand mehr einsteigt (ein Fahrbefehl wuerde das Einsteigen abbrechen); hoechstens 60 s
			bool bBoarding = false;
			for (const FMilUnitId U : Task.Units)
			{
				bBoarding |= Store.CanAct(U) && CrewSubsystem->IsBoarding(U);
			}
			if ((bBoarding || Task.PhaseSeconds < 1.f) && Task.PhaseSeconds < 60.f)
			{
				break;
			}
			// Ein Nachschubfahrzeug unter der Haelfte seines Solls und ein eigenes Depot vorhanden -> zuerst laden
			bool bNeedsLoad = false;
			for (const FMilVehicleId V : Task.SupplyVehicles)
			{
				const UMilVehicleDefinition* D = VStore.FindDefinition(V);
				FMilInventory Profile;
				for (const FMilInventoryItem& Item : D->Cargo.InitialCargo) { Profile.Add(Item.Supply, Item.Amount); }
				bNeedsLoad |= Supplies.WeightOf(VStore.FindRuntime(V)->Cargo) < 0.5f * Supplies.WeightOf(Profile);
			}
			Task.Depot = INDEX_NONE;
			double Best = TNumericLimits<double>::Max();
			for (int32 d = 0; d < Depots.Num(); ++d)
			{
				const double Distance = FVector::DistSquared2D(Depots[d].Location, Task.Home);
				if (Depots[d].Faction == Task.Faction && Distance < Best)
				{
					Best = Distance;
					Task.Depot = d;
				}
			}
			Enter(bNeedsLoad && Task.Depot != INDEX_NONE ? EMilResupplyPhase::ToDepot : EMilResupplyPhase::ToTarget);
			break;
		}
		case EMilResupplyPhase::ToDepot:
		{
			const FMilDepotState& Depot = Depots[Task.Depot];
			if (Arrived(Task, Depot.Location, Depot.Radius * 0.9f))
			{
				for (const FMilVehicleId V : Task.SupplyVehicles)
				{
					StartLoading(V, false);
				}
				Enter(EMilResupplyPhase::Loading);
			}
			else if (Task.SinceMove > 10.f)
			{
				Task.SinceMove = 0.f;
				SubmitMove(Task, Depot.Location);
			}
			break;
		}
		case EMilResupplyPhase::Loading:
			if (!Task.SupplyVehicles.ContainsByPredicate([&](FMilVehicleId V) { return IsLoading(V); }))
			{
				Enter(EMilResupplyPhase::ToTarget);
			}
			break;
		case EMilResupplyPhase::ToTarget:
		{
			FVector Center;
			if (!TargetCenter(Task, Center))
			{
				Enter(EMilResupplyPhase::Return);
				break;
			}
			// Angekommen: ein Nachschubfahrzeug am Verband, alle stehen (Kolonne haelt mit Abstand)
			bool bAnyNear = false, bAllStopped = true;
			for (const FMilVehicleId V : Task.SupplyVehicles)
			{
				const int32 v = VStore.IndexOf(V);
				bAnyNear |= FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Center) <= FMath::Square(2500.f);
				bAllStopped &= FMath::Abs(VStore.GetMotions()[v].Speed) <= 50.f;
			}
			if (bAnyNear && bAllStopped)
			{
				for (const FMilVehicleId V : Task.SupplyVehicles) { IssuingVehicles.Add(V); }
				Enter(EMilResupplyPhase::Issuing);
			}
			else if (Task.SinceMove > 5.f && (Task.SinceMove > 500.f || FVector::DistSquared2D(Center, Task.Destination) > FMath::Square(1500.f)))
			{
				// Fahrbefehl neu, wenn der Verband sich bewegt hat
				Task.SinceMove = 0.f;
				Task.Destination = Center;
				SubmitMove(Task, Center);
			}
			break;
		}
		case EMilResupplyPhase::Issuing:
		{
			const FMilOrgSupplyStatus Status = GetOrgSupplyStatus(Task.Target);
			const bool bEmpty = !Task.SupplyVehicles.ContainsByPredicate([&](FMilVehicleId V) { return !VStore.FindRuntime(V)->Cargo.IsEmpty(); });
			if ((Status.AmmoFraction >= 0.98f && Status.FuelFraction >= 0.98f) || bEmpty || Task.PhaseSeconds > IssueTimeoutSeconds)
			{
				for (const FMilVehicleId V : Task.SupplyVehicles) { IssuingVehicles.Remove(V); }
				UE_LOG(LogMilSim, Log, TEXT("Versorgen %u: Ausgabe beendet (Munition %.0f %%, Kraftstoff %.0f %%)"), Task.Team.Value,
					Status.AmmoFraction * 100.f, Status.FuelFraction * 100.f);
				Enter(EMilResupplyPhase::Return);
			}
			else if (Task.SinceMove > 15.f)
			{
				// Nachruecken: zum Schwerpunkt der noch nicht versorgten Soldaten, wenn er weiter als 20 m entfernt ist
				Task.SinceMove = 0.f;
				TArray<FMilUnitId> Members, Needy;
				OrganizationSubsystem->GetModel().CollectUnitsRecursive(Task.Target, Members);
				for (const FMilUnitId U : Members)
				{
					const int32 i = Store.IndexOf(U);
					const UMilUnitDefinition* D = i != INDEX_NONE ? UnitSubsystem->FindDefinition(U) : nullptr;
					if (D && Store.CanAct(U) && MilSim::Supply::RoundsFraction(Store.GetWeaponStates()[i], Store.GetWeaponStats()[i].MagazineCapacity, D->MagazineCount) < 0.95f)
					{
						Needy.Add(U);
					}
				}
				FVector Center;
				const FMilVehicleTransform* Lead = VStore.FindTransform(Task.SupplyVehicles[0]);
				if (Lead && Store.ComputeCentroid(Needy, Center) && FVector::DistSquared2D(Center, Lead->Location) > FMath::Square(2000.f))
				{
					SubmitMove(Task, Center);
				}
			}
			break;
		}
		case EMilResupplyPhase::Return:
			if (Arrived(Task, Task.Home, 4000.f))
			{
				UE_LOG(LogMilSim, Log, TEXT("Versorgen %u: zurueck, Auftrag beendet"), Task.Team.Value);
				ResupplyTasks.RemoveAt(t);
			}
			else if (Task.SinceMove > 10.f)
			{
				Task.SinceMove = 0.f;
				SubmitMove(Task, Task.Home);
			}
			break;
		default:
			break;
		}
	}
}

bool UMilLogisticsSubsystem::IsRepairable(FMilVehicleId Vehicle) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const int32 v = VStore.IndexOf(Vehicle);
	if (v == INDEX_NONE || VStore.GetStates()[v].bDestroyed)
	{
		return false;
	}
	const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
	const FMilVehicleRuntime& Runtime = VStore.GetRuntimes()[v];
	for (int32 z = 0; z < Definition->Zones.Num() && z < Runtime.ZoneHealth.Num(); ++z)
	{
		if (Runtime.ZoneHealth[z] < Definition->Zones[z].MaxHealth - 0.01f)
		{
			return true;
		}
	}
	return false;
}

bool UMilLogisticsSubsystem::IsRepairing(FMilVehicleId Vehicle) const
{
	return RepairTasks.ContainsByPredicate([&](const FRepairTask& Task) { return Task.Vehicle == Vehicle; });
}

bool UMilLogisticsSubsystem::StartRepair(TConstArrayView<FMilUnitId> Units, FMilVehicleId Vehicle, const FGameplayTag& Faction)
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const FMilVehicleIdentity* Identity = VStore.FindIdentity(Vehicle);
	if (!Identity || Identity->Faction != Faction || !IsRepairable(Vehicle) || Units.IsEmpty())
	{
		return false;
	}
	FRepairTask* Task = RepairTasks.FindByPredicate([&](const FRepairTask& T) { return T.Vehicle == Vehicle; });
	if (!Task)
	{
		Task = &RepairTasks.AddDefaulted_GetRef();
		Task->Vehicle = Vehicle;
		Task->Faction = Faction;
	}
	for (const FMilUnitId Unit : Units)
	{
		Task->Workers.AddUnique(Unit);
	}
	// Soldaten zu Fuss weiter weg gehen zum Fahrzeug (normaler Befehlsweg)
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FVector Location = VStore.FindTransform(Vehicle)->Location;
	TArray<FMilUnitId> Walk;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && !CrewSubsystem->IsInVehicle(i) && FVector::DistSquared2D(Store.GetTransforms()[i].Location, Location) > FMath::Square(RepairRange))
		{
			Walk.Add(Unit);
		}
	}
	if (!Walk.IsEmpty())
	{
		if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
		{
			FMilCommandRequest Move;
			Move.IssuerFaction = Faction;
			Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
			Move.Units = Walk;
			Move.TargetLocation = Location;
			Commands->SubmitRequest(Move);
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Instandsetzung %s: %d Soldaten"), *Vehicle.ToString(), Task->Workers.Num());
	return true;
}

void UMilLogisticsSubsystem::UpdateRepairs()
{
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FGameplayTag SpareParts = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.SpareParts"), false);
	FGameplayTagContainer RepairAbility;
	RepairAbility.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Repair"), false));
	for (int32 t = RepairTasks.Num() - 1; t >= 0; --t)
	{
		FRepairTask& Task = RepairTasks[t];
		const int32 v = VStore.IndexOf(Task.Vehicle);
		if (v == INDEX_NONE || VStore.GetStates()[v].bDestroyed || !IsRepairable(Task.Vehicle))
		{
			UE_LOG(LogMilSim, Log, TEXT("Instandsetzung %s beendet"), *Task.Vehicle.ToString());
			RepairTasks.RemoveAt(t);
			continue;
		}
		const FVector Location = VStore.GetTransforms()[v].Location;
		const FMilVehicleId Self = Task.Vehicle;
		// Arbeitende: handlungsfaehig, am Fahrzeug bzw. darin
		int32 Behelf = 0, Experts = 0;
		for (const FMilUnitId Unit : Task.Workers)
		{
			const int32 i = Store.IndexOf(Unit);
			if (i == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[i]))
			{
				continue;
			}
			const bool bAtVehicle = CrewSubsystem->IsInVehicle(i) ? CrewSubsystem->GetVehicleOf(Unit) == Self
				: FVector::DistSquared2D(Store.GetTransforms()[i].Location, Location) <= FMath::Square(RepairRange);
			if (!bAtVehicle)
			{
				continue;
			}
			// Instandsetzer arbeiten zu Fuss; Besatzung im Fahrzeug nur behelfsmaessig
			const bool bExpert = !CrewSubsystem->IsInVehicle(i) && UnitSubsystem->HasAnyAbility(Unit, RepairAbility);
			(bExpert ? Experts : Behelf) += 1;
		}
		if (Behelf + Experts == 0)
		{
			Task.IdleSeconds += UpdateSeconds;
			if (Task.IdleSeconds > 120.f)
			{
				RepairTasks.RemoveAt(t); // niemand kommt an
			}
			continue;
		}
		Task.IdleSeconds = 0.f;
		// Werkstatt: Werkstattwagen (Laderaum mit Ersatzteilen) in der Naehe oder eigenes Depot
		FMilInventory* Parts = nullptr;
		bool bWorkshop = FindDepotAt(Location, Task.Faction) != INDEX_NONE;
		if (bWorkshop)
		{
			Parts = &Depots[FindDepotAt(Location, Task.Faction)].Stock;
		}
		for (int32 w = 0; w < VStore.Num() && !(bWorkshop && Parts && Parts->Get(SpareParts) > 0.f); ++w)
		{
			const UMilVehicleDefinition* WD = VStore.GetDefinitions()[w];
			if (w == v || VStore.GetIdentities()[w].Faction != Task.Faction || VStore.GetStates()[w].bDestroyed || !WD->Cargo.AllowsSupply(SpareParts)
				|| WD->Cargo.AllowedSupplies.Num() != 1 || VStore.GetRuntimes()[w].Cargo.Get(SpareParts) <= 0.f
				|| FVector::DistSquared2D(VStore.GetTransforms()[w].Location, Location) > FMath::Square(WorkshopRange))
			{
				continue;
			}
			bWorkshop = true;
			Parts = &VStore.GetRuntimesMutable()[w].Cargo;
		}
		const bool bHaveParts = Parts && Parts->Get(SpareParts) > 0.f;
		const float Factor = bWorkshop ? RepairWorkshopFactor : 1.f;
		// Instandsetzer ohne Ersatzteile arbeiten nur behelfsmaessig
		const float ExpertHP = bHaveParts ? Experts * RepairHPPerSecond * Factor * UpdateSeconds : 0.f;
		const float BehelfHP = (Behelf + (bHaveParts ? 0 : Experts)) * RepairHPPerSecondBehelf * Factor * UpdateSeconds;
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		FMilVehicleRuntime& Runtime = VStore.GetRuntimesMutable()[v];
		// Schlechtester Bereich zuerst (Anteil)
		auto RepairPass = [&](float HP, float Limit)
		{
			while (HP > 0.f)
			{
				int32 Worst = INDEX_NONE;
				float WorstFraction = Limit;
				for (int32 z = 0; z < Definition->Zones.Num() && z < Runtime.ZoneHealth.Num(); ++z)
				{
					const float Fraction = Runtime.ZoneHealth[z] / FMath::Max(1.f, Definition->Zones[z].MaxHealth);
					if (Fraction < WorstFraction - 0.0001f)
					{
						WorstFraction = Fraction;
						Worst = z;
					}
				}
				if (Worst == INDEX_NONE)
				{
					return 0.f;
				}
				const float Room = Limit * Definition->Zones[Worst].MaxHealth - Runtime.ZoneHealth[Worst];
				const float Add = FMath::Min(HP, Room);
				Runtime.ZoneHealth[Worst] += Add;
				HP -= Add;
				if (Add <= 0.f)
				{
					break;
				}
			}
			return HP;
		};
		if (ExpertHP > 0.f)
		{
			// Ersatzteile: 1 je HPPerSparePart, vorab bezahlt
			while (Task.PartsCredit < ExpertHP && Parts->Remove(SpareParts, 1.f) >= 1.f)
			{
				Task.PartsCredit += HPPerSparePart;
			}
			const float Paid = FMath::Min(ExpertHP, Task.PartsCredit);
			const float Left = RepairPass(Paid, 1.f);
			Task.PartsCredit -= Paid - Left;
		}
		if (BehelfHP > 0.f)
		{
			RepairPass(BehelfHP, RepairBehelfFraction);
		}
		// Nur Behelf moeglich und alle Bereiche ueber der Behelfsgrenze -> fertig
		if (Experts == 0 || !bHaveParts)
		{
			bool bBelowBehelf = false;
			for (int32 z = 0; z < Definition->Zones.Num() && z < Runtime.ZoneHealth.Num(); ++z)
			{
				bBelowBehelf |= Runtime.ZoneHealth[z] < RepairBehelfFraction * Definition->Zones[z].MaxHealth - 0.01f;
			}
			if (!bBelowBehelf && Task.PartsCredit <= 0.f)
			{
				UE_LOG(LogMilSim, Log, TEXT("Instandsetzung %s: Behelf abgeschlossen (bis %.0f %%)"), *Task.Vehicle.ToString(), RepairBehelfFraction * 100.f);
				RepairTasks.RemoveAt(t);
			}
		}
	}
}

void UMilLogisticsSubsystem::UpdateAILogistics()
{
	// Nur bei aktiver KI und nicht fuer die Spielerseite (der Spieler befiehlt selbst, Entscheidung §9: Nachschub manuell)
	const IConsoleVariable* AIEnabled = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.AI.Enabled"));
	if (AIEnabled && AIEnabled->GetInt() == 0)
	{
		return;
	}
	const FGameplayTag PlayerFaction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
	const FGameplayTag LogisticsRole = FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.Logistics"), false);
	const FGameplayTag MaintenanceRole = FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.Maintenance"), false);
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	auto TeamUnits = [&](FMilOrgId Team)
	{
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Team, Members);
		Members.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U); });
		return Members;
	};
	auto Busy = [&](FMilOrgId Team)
	{
		return GetResupplyPhase(Team) != EMilResupplyPhase::None
			|| RepairTasks.ContainsByPredicate([&](const FRepairTask& T) { return T.Workers.ContainsByPredicate([&](FMilUnitId W) { return Model.GetOrgOfUnit(W) == Team; }); });
	};
	// Trupps je Rolle (alle Ebenen; Trupps sind oft Unterverbaende)
	TArray<FMilOrgId> LogisticsTeams, MaintenanceTeams, Targets;
	TArray<FMilOrgId> Stack(Model.GetRootOrgs());
	while (!Stack.IsEmpty())
	{
		const FMilOrgId Org = Stack.Pop(EAllowShrinking::No);
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node || Node->Faction == PlayerFaction)
		{
			continue;
		}
		if (Node->DoctrineRole == LogisticsRole)
		{
			LogisticsTeams.Add(Org);
			continue;
		}
		if (Node->DoctrineRole == MaintenanceRole)
		{
			MaintenanceTeams.Add(Org);
			continue;
		}
		if (!Node->Parent.IsValid())
		{
			Targets.Add(Org);
		}
		Stack.Append(Node->Children);
	}
	// Versorgen: Verband mit Bedarf (Munition vor Kraftstoff), freier Logistiktrupp der Fraktion
	for (const FMilOrgId Target : Targets)
	{
		const FMilOrgSupplyStatus Status = GetOrgSupplyStatus(Target);
		if (!Status.bNeedsAmmo && !Status.bNeedsFuel)
		{
			continue;
		}
		if (ResupplyTasks.ContainsByPredicate([&](const FResupplyTask& T) { return T.Target == Target; }))
		{
			continue;
		}
		const FMilOrgNode* TargetNode = Model.FindOrg(Target);
		TArray<FMilUnitId> TargetMembers;
		Model.CollectUnitsRecursive(Target, TargetMembers);
		const FMilUnitId* Anchor = TargetMembers.FindByPredicate([&](FMilUnitId U) { return Store.CanAct(U); });
		const FMilOrgId* Team = LogisticsTeams.FindByPredicate([&](FMilOrgId T) { return Model.FindOrg(T)->Faction == TargetNode->Faction && !Busy(T); });
		if (Anchor && Team && StartResupply(TeamUnits(*Team), {}, *Anchor, TargetNode->Faction))
		{
			UE_LOG(LogMilSim, Log, TEXT("Logistik-KI: %s versorgt %s (Munition %.0f %%, Kraftstoff %.0f %%)"), *Model.FindOrg(*Team)->Name, *TargetNode->Name,
				Status.AmmoFraction * 100.f, Status.FuelFraction * 100.f);
		}
	}
	// Instandsetzen: beschaedigtes, reparierbares Fahrzeug ohne laufende Instandsetzung, freier Instandsetzungstrupp der Fraktion
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const FMilVehicleId Vehicle = VStore.GetIdentities()[v].Id;
		const FGameplayTag& Faction = VStore.GetIdentities()[v].Faction;
		if (Faction == PlayerFaction || IsRepairing(Vehicle) || !IsRepairable(Vehicle))
		{
			continue;
		}
		const FMilOrgId* Team = MaintenanceTeams.FindByPredicate([&](FMilOrgId T) { return Model.FindOrg(T)->Faction == Faction && !Busy(T); });
		if (Team && StartRepair(TeamUnits(*Team), Vehicle, Faction))
		{
			UE_LOG(LogMilSim, Log, TEXT("Logistik-KI: %s setzt %s instand"), *Model.FindOrg(*Team)->Name, *Vehicle.ToString());
		}
	}
}

void UMilLogisticsSubsystem::ShareAmmoInOrgs()
{
	// Weitergeben im Verband: nur Soldaten mit wenig Munition suchen in ihrer eigenen Gruppe einen nahen Spender
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (!MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i))
		{
			continue;
		}
		const FMilUnitId Unit = Store.GetIdentities()[i].Id;
		const UMilUnitDefinition* Definition = UnitSubsystem->FindDefinition(Unit);
		const FMilWeaponStats& Stats = Store.GetWeaponStats()[i];
		FMilUnitWeaponState& Weapon = Store.GetWeaponStatesMutable()[i];
		if (!Definition || !Weapon.bHasWeapon || MilSim::Supply::RoundsFraction(Weapon, Stats.MagazineCapacity, Definition->MagazineCount) >= ShareLowFraction)
		{
			continue;
		}
		const FMilOrgNode* Node = Model.FindOrg(Model.GetOrgOfUnit(Unit));
		if (!Node)
		{
			continue;
		}
		for (const FMilUnitId Donor : Node->Units)
		{
			const int32 d = Store.IndexOf(Donor);
			if (d == INDEX_NONE || d == i || !MilSim::Health::CanAct(Store.GetHealth()[d]) || CrewSubsystem->IsInVehicle(d)
				|| FVector::DistSquared2D(Store.GetTransforms()[d].Location, Store.GetTransforms()[i].Location) > FMath::Square(ShareRange))
			{
				continue;
			}
			const UMilUnitDefinition* DonorDef = UnitSubsystem->FindDefinition(Donor);
			const FMilWeaponStats& DonorStats = Store.GetWeaponStats()[d];
			FMilUnitWeaponState& DonorWeapon = Store.GetWeaponStatesMutable()[d];
			if (!DonorDef || DonorStats.AmmoType != Stats.AmmoType || DonorStats.MagazineCapacity != Stats.MagazineCapacity
				|| MilSim::Supply::RoundsFraction(DonorWeapon, DonorStats.MagazineCapacity, DonorDef->MagazineCount) <= ShareDonorFraction)
			{
				continue;
			}
			// Volles Reservemagazin des Spenders abgeben
			int32 Spare = INDEX_NONE;
			for (int32 m = 0; m < DonorWeapon.Magazines.Num(); ++m)
			{
				if (m != DonorWeapon.LoadedMagazine && (Spare == INDEX_NONE || DonorWeapon.Magazines[m] > DonorWeapon.Magazines[Spare]))
				{
					Spare = m;
				}
			}
			if (Spare == INDEX_NONE || DonorWeapon.Magazines[Spare] <= 0)
			{
				continue;
			}
			const int32 Given = MilSim::Supply::RefillMagazines(Weapon, Stats.MagazineCapacity, Definition->MagazineCount, DonorWeapon.Magazines[Spare]);
			DonorWeapon.Magazines[Spare] -= Given;
			if (Given > 0)
			{
				UE_LOG(LogMilSim, Verbose, TEXT("%s gibt %d Patronen an %s"), *Donor.ToString(), Given, *Unit.ToString());
				break;
			}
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
	// Soldaten zu Fuss im Ladebereich: je Durchgang ein Anteil. Kandidaten ueber das Raumraster der Simulation (Indizes = Einheiten)
	TArray<int32> Candidates;
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	if (Simulation && Simulation->GetSpatialGrid().Num() == Store.Num())
	{
		Simulation->GetSpatialGrid().QueryRadius(Location, Radius, Candidates);
	}
	else
	{
		for (int32 i = 0; i < Store.Num(); ++i) { Candidates.Add(i); }
	}
	for (const int32 i : Candidates)
	{
		if (!Store.GetIdentities().IsValidIndex(i) || Store.GetIdentities()[i].Faction != Faction || !MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i)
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
	TArray<int32> Candidates;
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	if (Simulation && Simulation->GetSpatialGrid().Num() == Store.Num())
	{
		Simulation->GetSpatialGrid().QueryRadius(Depot.Location, Depot.Radius, Candidates);
	}
	else
	{
		for (int32 i = 0; i < Store.Num(); ++i) { Candidates.Add(i); }
	}
	for (const int32 i : Candidates)
	{
		if (!Store.GetIdentities().IsValidIndex(i) || !MilSim::Health::CanAct(Store.GetHealth()[i]) || FVector::DistSquared2D(Store.GetTransforms()[i].Location, Depot.Location) > RadiusSquared)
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

void UMilLogisticsSubsystem::CaptureState(TArray<FMilSavedDepot>& Out) const
{
	Out.Reset(Depots.Num());
	for (const FMilDepotState& Depot : Depots)
	{
		FMilSavedDepot& Saved = Out.AddDefaulted_GetRef();
		Saved.Name = Depot.Name;
		Saved.Faction = Depot.Faction;
		Saved.Location = Depot.Location;
		Saved.Radius = Depot.Radius;
		Saved.CapacityKg = Depot.CapacityKg;
		Saved.Stock = Depot.Stock;
	}
}

void UMilLogisticsSubsystem::RestoreState(const TArray<FMilSavedDepot>& In)
{
	// Die Depots der Karte bleiben als Actors stehen; ihr Zustand kommt aus dem Spielstand. Depots, die es beim
	// Speichern nicht gab, verschwinden - dafuer werden die Eintraege ueberschrieben statt angehaengt.
	Depots.Reset();
	LoadTasks.Reset();
	ResupplyTasks.Reset();
	RepairTasks.Reset();
	IssuingVehicles.Reset();
	for (const FMilSavedDepot& Saved : In)
	{
		FMilDepotState Depot;
		Depot.Name = Saved.Name;
		Depot.Faction = Saved.Faction;
		Depot.Location = Saved.Location;
		Depot.Radius = Saved.Radius;
		Depot.CapacityKg = Saved.CapacityKg;
		Depot.Stock = Saved.Stock;
		Depots.Add(Depot);
	}
	UE_LOG(LogMilSim, Log, TEXT("Spielstand: %d Depots wiederhergestellt"), Depots.Num());
}
