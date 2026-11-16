#include "MilVehicleList.h"
#include "Engine/World.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilForceSelect.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilLogisticsSubsystem.h"

FString FMilVehicleListEntry::Describe() const
{
	if (bDestroyed)
	{
		return FString::Printf(TEXT("%s  WRACK"), *Name);
	}
	FString Roles;
	if (bDriver) { Roles += TEXT("F"); }
	if (bGunner) { Roles += Roles.IsEmpty() ? TEXT("S") : TEXT(", S"); }
	FString Text = FString::Printf(TEXT("%s  Besatzung %d/%d%s  Kraftstoff %.0f %%"), *Name, Crew, Seats,
		Roles.IsEmpty() ? TEXT(" (ohne Fahrer)") : *FString::Printf(TEXT(" (%s)"), *Roles), FuelFraction * 100.f);
	if (Ammo > 0)
	{
		Text += FString::Printf(TEXT("  Munition %d"), Ammo);
	}
	if (HealthFraction < 0.999f)
	{
		Text += FString::Printf(TEXT("  Schaden %.0f %%"), (1.f - HealthFraction) * 100.f);
	}
	if (CargoCapacityKg > 0.f)
	{
		Text += FString::Printf(TEXT("  Ladung %.0f/%.0f kg"), CargoKg, CargoCapacityKg);
	}
	if (bImmobile)
	{
		Text += TEXT("  bewegungsunfaehig");
	}
	Text += bMoving ? TEXT("  faehrt") : TEXT("");
	return Text;
}

int32 FMilVehicleTreeNode::CountVehicles() const
{
	int32 Count = Entry != INDEX_NONE ? 1 : 0;
	for (const FMilVehicleTreeNode& Child : Children)
	{
		Count += Child.CountVehicles();
	}
	return Count;
}

namespace MilSim::VehicleList
{
	int32 ServiceIndexOf(const FMilOrganizationModel& Model, FMilOrgId Org)
	{
		TArray<FMilOrgId> Queue = { Org };
		for (int32 k = 0; k < Queue.Num() && k < 4096; ++k)
		{
			const FMilOrgNode* Node = Model.FindOrg(Queue[k]);
			if (!Node)
			{
				continue;
			}
			const FGameplayTag Service = MilSim::ForceSelect::ServiceOfBranch(Node->Branch);
			if (Service.IsValid())
			{
				const int32 Index = MilSim::ForceSelect::AllServices().IndexOfByKey(Service);
				return Index >= 0 && Index <= 2 ? Index : 0;
			}
			Queue.Append(Node->Children);
		}
		return 0;
	}

	void BuildHierarchy(const FMilOrganizationModel& Model, TConstArrayView<FMilVehicleListEntry> Entries, int32 Service,
		TArray<FMilVehicleTreeNode>& OutRoots)
	{
		OutRoots.Reset();
		TMap<FMilOrgId, TArray<int32>> ByOrg;
		TArray<FGameplayTag> Factions;
		for (int32 e = 0; e < Entries.Num(); ++e)
		{
			ByOrg.FindOrAdd(Entries[e].Org).Add(e);
			Factions.AddUnique(Entries[e].Faction);
		}
		TSet<int32> Placed;
		TFunction<bool(FMilOrgId, FMilVehicleTreeNode&, int32)> BuildOrg = [&](FMilOrgId Org, FMilVehicleTreeNode& Out, int32 Depth)
		{
			const FMilOrgNode* Node = Model.FindOrg(Org);
			if (!Node || Depth > 32)
			{
				return false;
			}
			Out.Org = Org;
			Out.Text = Node->Name;
			for (const FMilOrgId Child : Node->Children)
			{
				FMilVehicleTreeNode ChildNode;
				if (BuildOrg(Child, ChildNode, Depth + 1))
				{
					Out.Children.Add(MoveTemp(ChildNode));
				}
			}
			if (const TArray<int32>* Own = ByOrg.Find(Org))
			{
				for (const int32 e : *Own)
				{
					FMilVehicleTreeNode& Leaf = Out.Children.AddDefaulted_GetRef();
					Leaf.Entry = e;
					Leaf.Text = Entries[e].Name;
					Placed.Add(e);
				}
			}
			return !Out.Children.IsEmpty();
		};
		for (const FGameplayTag& Faction : Factions)
		{
			FMilVehicleTreeNode FactionNode;
			FString Name = Faction.ToString();
			int32 Dot;
			FactionNode.Text = Name.FindLastChar(TEXT('.'), Dot) ? Name.RightChop(Dot + 1) : Name;
			for (const FMilOrgId Root : Model.GetRootOrgs())
			{
				const FMilOrgNode* Node = Model.FindOrg(Root);
				FMilVehicleTreeNode RootNode;
				if (Node && Node->Faction == Faction && ServiceIndexOf(Model, Root) == Service && BuildOrg(Root, RootNode, 0))
				{
					FactionNode.Children.Add(MoveTemp(RootNode));
				}
			}
			// Fahrzeuge ohne (bekannten) Verband: im Reiter Heer
			FMilVehicleTreeNode Loose;
			Loose.Text = TEXT("ohne Verband");
			for (int32 e = 0; Service == 0 && e < Entries.Num(); ++e)
			{
				if (Entries[e].Faction == Faction && !Placed.Contains(e) && !Model.FindOrg(Entries[e].Org))
				{
					FMilVehicleTreeNode& Leaf = Loose.Children.AddDefaulted_GetRef();
					Leaf.Entry = e;
					Leaf.Text = Entries[e].Name;
				}
			}
			if (!Loose.Children.IsEmpty())
			{
				FactionNode.Children.Add(MoveTemp(Loose));
			}
			if (!FactionNode.Children.IsEmpty())
			{
				OutRoots.Add(MoveTemp(FactionNode));
			}
		}
	}

	void Build(const UWorld* World, EMilVehicleListFilter Filter, const FGameplayTag& PlayerFaction, TArray<FMilVehicleListEntry>& OutEntries)
	{
		OutEntries.Reset();
		const UMilVehicleSubsystem* Vehicles = World ? World->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
		const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!Vehicles || !Orgs)
		{
			return;
		}
		const FMilVehicleStore& Store = Vehicles->GetStore();
		const FMilOrganizationModel& Model = Orgs->GetModel();
		for (int32 v = 0; v < Store.Num(); ++v)
		{
			const FMilVehicleIdentity& Identity = Store.GetIdentities()[v];
			if (Filter != EMilVehicleListFilter::All && Identity.Faction != PlayerFaction)
			{
				continue;
			}
			const UMilVehicleDefinition* Definition = Store.GetDefinitions()[v];
			const FMilVehicleRuntime& Runtime = Store.GetRuntimes()[v];
			const FMilVehicleState& State = Store.GetStates()[v];
			FMilVehicleListEntry Entry;
			Entry.Id = Identity.Id;
			Entry.Faction = Identity.Faction;
			// Oberster Verband der fuehrenden Gruppe
			Entry.Org = Identity.Org;
			FMilOrgId Org = Identity.Org;
			for (int32 Guard = 0; Guard < 32 && Org.IsValid(); ++Guard)
			{
				const FMilOrgNode* Node = Model.FindOrg(Org);
				if (!Node)
				{
					break;
				}
				Entry.TopOrg = Org;
				Entry.TopOrgName = Node->Name;
				Org = Node->Parent;
			}
			Entry.Name = FString::Printf(TEXT("%s %s"), Definition ? *Definition->DisplayName.ToString() : TEXT("Fahrzeug"), *Identity.Id.ToString());
			Entry.Seats = Runtime.Seats.Num();
			for (int32 s = 0; s < Runtime.Seats.Num(); ++s)
			{
				if (!Runtime.Seats[s].IsValid())
				{
					continue;
				}
				++Entry.Crew;
				const FGameplayTag Role = Definition && Definition->Seats.IsValidIndex(s) ? Definition->Seats[s].Role : FGameplayTag();
				Entry.bDriver |= Role == MilSimTags::SeatRole_Driver;
				Entry.bGunner |= Role == MilSimTags::SeatRole_Gunner;
			}
			const float Capacity = Definition ? Definition->Fuel.Capacity : 0.f;
			Entry.FuelFraction = Capacity > 0.f ? FMath::Clamp(State.Fuel / Capacity, 0.f, 1.f) : 0.f;
			for (const FMilWeaponStationState& Station : Runtime.Stations)
			{
				for (const int32 Rounds : Station.Rounds)
				{
					Entry.Ammo += Rounds;
				}
			}
			float Health = 0.f, MaxHealth = 0.f;
			for (int32 z = 0; Definition && z < Definition->Zones.Num() && z < Runtime.ZoneHealth.Num(); ++z)
			{
				Health += FMath::Max(0.f, Runtime.ZoneHealth[z]);
				MaxHealth += Definition->Zones[z].MaxHealth;
				Entry.bImmobile |= Definition->Zones[z].Zone == MilSimTags::VehicleZone_Mobility && Runtime.ZoneHealth[z] <= 0.f;
			}
			Entry.HealthFraction = MaxHealth > 0.f ? Health / MaxHealth : 1.f;
			Entry.bDestroyed = State.bDestroyed;
			Entry.bMoving = FMath::Abs(Store.GetMotions()[v].Speed) > 50.f;
			if (const UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>(); Logistics && Definition)
			{
				Entry.CargoCapacityKg = Definition->Cargo.CapacityKg;
				Entry.CargoKg = Logistics->GetCatalog().WeightOf(Runtime.Cargo);
			}
			if ((Filter == EMilVehicleListFilter::Ready && !Entry.IsReady()) || (Filter == EMilVehicleListFilter::Damaged && !Entry.IsDamaged()))
			{
				continue;
			}
			OutEntries.Add(MoveTemp(Entry));
		}
		OutEntries.Sort([](const FMilVehicleListEntry& A, const FMilVehicleListEntry& B)
		{
			if (A.Faction != B.Faction) { return A.Faction.ToString() < B.Faction.ToString(); }
			if (A.TopOrgName != B.TopOrgName) { return A.TopOrgName < B.TopOrgName; }
			return A.Id.Value < B.Id.Value;
		});
	}
}
