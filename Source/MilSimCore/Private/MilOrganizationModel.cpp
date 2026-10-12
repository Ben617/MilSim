#include "MilOrganizationModel.h"
#include "MilSimLog.h"

const TCHAR* LexToString(EMilOrgResult Result)
{
	switch (Result)
	{
	case EMilOrgResult::Ok:                return TEXT("Ok");
	case EMilOrgResult::InvalidId:         return TEXT("InvalidId");
	case EMilOrgResult::NotFound:          return TEXT("NotFound");
	case EMilOrgResult::WouldCreateCycle:  return TEXT("WouldCreateCycle");
	case EMilOrgResult::EchelonNotAllowed: return TEXT("EchelonNotAllowed");
	case EMilOrgResult::UnitNotInSubtree:  return TEXT("UnitNotInSubtree");
	}
	return TEXT("Unknown");
}

bool FMilEchelonRules::IsChildAllowed(const FGameplayTag& ParentEchelon, const FGameplayTag& ChildEchelon) const
{
	if (IsEmpty())
	{
		return true;
	}
	const FGameplayTagContainer* Allowed = AllowedChildren.Find(ParentEchelon);
	return Allowed && Allowed->HasTagExact(ChildEchelon);
}

EMilOrgResult FMilOrganizationModel::AddOrg(const FString& Name, const FGameplayTag& Echelon, FMilOrgId Parent, FMilOrgId& OutId)
{
	OutId = FMilOrgId();

	FMilOrgNode* ParentNode = nullptr;
	if (Parent.IsValid())
	{
		ParentNode = FindOrgMutable(Parent);
		if (!ParentNode)
		{
			return EMilOrgResult::NotFound;
		}
		if (!Rules.IsChildAllowed(ParentNode->Echelon, Echelon))
		{
			return EMilOrgResult::EchelonNotAllowed;
		}
	}

	FMilOrgNode Node;
	Node.Id = OrgIdAllocator.Allocate<FMilOrgId>();
	Node.Name = Name;
	Node.Echelon = Echelon;
	Node.Parent = Parent;

	if (ParentNode)
	{
		Node.Faction = ParentNode->Faction;
		ParentNode->Children.Add(Node.Id); // ParentNode vor dem Einfuegen in Nodes verwenden (Map kann umallozieren)
	}
	else
	{
		Roots.Add(Node.Id);
	}

	OutId = Node.Id;
	Nodes.Add(Node.Id, MoveTemp(Node));

	UE_LOG(LogMilSimOrg, Verbose, TEXT("AddOrg %s '%s' (%s) unter %s"), *OutId.ToString(), *Name, *Echelon.ToString(), *Parent.ToString());
	return EMilOrgResult::Ok;
}

EMilOrgResult FMilOrganizationModel::RemoveOrg(FMilOrgId Id, TArray<FMilUnitId>* OutReleasedUnits)
{
	FMilOrgNode* Node = FindOrgMutable(Id);
	if (!Node)
	{
		return Id.IsValid() ? EMilOrgResult::NotFound : EMilOrgResult::InvalidId;
	}

	const FMilOrgId FormerParent = Node->Parent;
	DetachFromParent(*Node);

	TArray<FMilOrgId> Subtree;
	CollectSubtree(Id, Subtree);
	for (const FMilOrgId SubId : Subtree)
	{
		const FMilOrgNode& Sub = Nodes.FindChecked(SubId);
		for (const FMilUnitId Unit : Sub.Units)
		{
			UnitToOrg.Remove(Unit);
			if (OutReleasedUnits)
			{
				OutReleasedUnits->Add(Unit);
			}
		}
		for (const FMilVehicleId Vehicle : Sub.Vehicles)
		{
			VehicleToOrg.Remove(Vehicle);
		}
	}
	for (const FMilOrgId SubId : Subtree)
	{
		Nodes.Remove(SubId);
	}
	ClearInvalidCommanders(FormerParent);
	return EMilOrgResult::Ok;
}

EMilOrgResult FMilOrganizationModel::SetParent(FMilOrgId Id, FMilOrgId NewParent)
{
	FMilOrgNode* Node = FindOrgMutable(Id);
	if (!Node)
	{
		return Id.IsValid() ? EMilOrgResult::NotFound : EMilOrgResult::InvalidId;
	}
	if (Node->Parent == NewParent)
	{
		return EMilOrgResult::Ok;
	}

	if (NewParent.IsValid())
	{
		const FMilOrgNode* ParentNode = FindOrg(NewParent);
		if (!ParentNode)
		{
			return EMilOrgResult::NotFound;
		}
		if (IsInSubtree(Id, NewParent))
		{
			return EMilOrgResult::WouldCreateCycle;
		}
		if (!Rules.IsChildAllowed(ParentNode->Echelon, Node->Echelon))
		{
			return EMilOrgResult::EchelonNotAllowed;
		}
	}

	const FMilOrgId FormerParent = Node->Parent;
	DetachFromParent(*Node);
	Node->Parent = NewParent;
	if (NewParent.IsValid())
	{
		FindOrgMutable(NewParent)->Children.Add(Id);
	}
	else
	{
		Roots.Add(Id);
	}

	// Ehemalige Vorfahren verlieren ggf. ihren Befehlshaber, wenn dieser im umgehaengten Teilbaum lag
	ClearInvalidCommanders(FormerParent);
	return EMilOrgResult::Ok;
}

EMilOrgResult FMilOrganizationModel::AssignUnit(FMilUnitId Unit, FMilOrgId Org)
{
	if (!Unit.IsValid() || !Org.IsValid())
	{
		return EMilOrgResult::InvalidId;
	}
	FMilOrgNode* Node = FindOrgMutable(Org);
	if (!Node)
	{
		return EMilOrgResult::NotFound;
	}

	const FMilOrgId Previous = GetOrgOfUnit(Unit);
	if (Previous == Org)
	{
		return EMilOrgResult::Ok;
	}
	if (Previous.IsValid())
	{
		FindOrgMutable(Previous)->Units.Remove(Unit);
	}

	Node->Units.Add(Unit);
	UnitToOrg.Add(Unit, Org);

	if (Previous.IsValid())
	{
		ClearInvalidCommanders(Previous);
	}
	return EMilOrgResult::Ok;
}

void FMilOrganizationModel::UnassignUnit(FMilUnitId Unit)
{
	FMilOrgId Org;
	if (!UnitToOrg.RemoveAndCopyValue(Unit, Org))
	{
		return;
	}
	if (FMilOrgNode* Node = FindOrgMutable(Org))
	{
		Node->Units.Remove(Unit);
	}

	ClearInvalidCommanders(Org);
}

EMilOrgResult FMilOrganizationModel::SetCommander(FMilOrgId Org, FMilUnitId Unit)
{
	FMilOrgNode* Node = FindOrgMutable(Org);
	if (!Node)
	{
		return Org.IsValid() ? EMilOrgResult::NotFound : EMilOrgResult::InvalidId;
	}
	if (Unit.IsValid() && !IsInSubtree(Org, GetOrgOfUnit(Unit)))
	{
		return EMilOrgResult::UnitNotInSubtree;
	}
	Node->Commander = Unit;
	return EMilOrgResult::Ok;
}

EMilOrgResult FMilOrganizationModel::SetFaction(FMilOrgId Org, const FGameplayTag& Faction, bool bRecursive)
{
	if (!FindOrg(Org))
	{
		return Org.IsValid() ? EMilOrgResult::NotFound : EMilOrgResult::InvalidId;
	}
	TArray<FMilOrgId> Targets;
	if (bRecursive)
	{
		CollectSubtree(Org, Targets);
	}
	else
	{
		Targets.Add(Org);
	}
	for (const FMilOrgId Id : Targets)
	{
		FindOrgMutable(Id)->Faction = Faction;
	}
	return EMilOrgResult::Ok;
}

EMilOrgResult FMilOrganizationModel::AssignVehicle(FMilVehicleId Vehicle, FMilOrgId Org)
{
	if (!Vehicle.IsValid() || !Org.IsValid())
	{
		return EMilOrgResult::InvalidId;
	}
	FMilOrgNode* Node = FindOrgMutable(Org);
	if (!Node)
	{
		return EMilOrgResult::NotFound;
	}
	const FMilOrgId Previous = GetOrgOfVehicle(Vehicle);
	if (Previous == Org)
	{
		return EMilOrgResult::Ok;
	}
	if (Previous.IsValid())
	{
		FindOrgMutable(Previous)->Vehicles.Remove(Vehicle);
	}
	Node->Vehicles.Add(Vehicle);
	VehicleToOrg.Add(Vehicle, Org);
	return EMilOrgResult::Ok;
}

void FMilOrganizationModel::RemoveVehicle(FMilVehicleId Vehicle)
{
	FMilOrgId Org;
	if (VehicleToOrg.RemoveAndCopyValue(Vehicle, Org))
	{
		if (FMilOrgNode* Node = FindOrgMutable(Org))
		{
			Node->Vehicles.Remove(Vehicle);
		}
	}
}

FMilOrgId FMilOrganizationModel::GetOrgOfVehicle(FMilVehicleId Vehicle) const
{
	const FMilOrgId* Org = VehicleToOrg.Find(Vehicle);
	return Org ? *Org : FMilOrgId();
}

void FMilOrganizationModel::CollectVehiclesRecursive(FMilOrgId Org, TArray<FMilVehicleId>& OutVehicles) const
{
	TArray<FMilOrgId> Subtree;
	CollectSubtree(Org, Subtree);
	for (const FMilOrgId Id : Subtree)
	{
		OutVehicles.Append(Nodes.FindChecked(Id).Vehicles);
	}
}

FMilOrgId FMilOrganizationModel::GetOrgOfUnit(FMilUnitId Unit) const
{
	const FMilOrgId* Org = UnitToOrg.Find(Unit);
	return Org ? *Org : FMilOrgId();
}

bool FMilOrganizationModel::IsInSubtree(FMilOrgId Ancestor, FMilOrgId Descendant) const
{
	if (!Ancestor.IsValid())
	{
		return false;
	}
	// Tiefe ist durch den Baum begrenzt; Schutz gegen korrupte Daten ueber NumOrgs
	int32 Guard = Nodes.Num() + 1;
	for (FMilOrgId Current = Descendant; Current.IsValid() && Guard-- > 0;)
	{
		if (Current == Ancestor)
		{
			return true;
		}
		const FMilOrgNode* Node = FindOrg(Current);
		Current = Node ? Node->Parent : FMilOrgId();
	}
	return false;
}

void FMilOrganizationModel::CollectUnitsRecursive(FMilOrgId Org, TArray<FMilUnitId>& OutUnits) const
{
	TArray<FMilOrgId> Subtree;
	CollectSubtree(Org, Subtree);
	for (const FMilOrgId Id : Subtree)
	{
		OutUnits.Append(Nodes.FindChecked(Id).Units);
	}
}

void FMilOrganizationModel::CollectSubtree(FMilOrgId Org, TArray<FMilOrgId>& OutOrgs) const
{
	const FMilOrgNode* Node = FindOrg(Org);
	if (!Node)
	{
		return;
	}
	OutOrgs.Add(Org);
	for (const FMilOrgId Child : Node->Children)
	{
		CollectSubtree(Child, OutOrgs);
	}
}

int32 FMilOrganizationModel::GetDepth(FMilOrgId Org) const
{
	int32 Depth = -1;
	int32 Guard = Nodes.Num() + 1;
	for (FMilOrgId Current = Org; Current.IsValid() && Guard-- > 0;)
	{
		const FMilOrgNode* Node = FindOrg(Current);
		if (!Node)
		{
			break;
		}
		++Depth;
		Current = Node->Parent;
	}
	return Depth;
}

void FMilOrganizationModel::Reset()
{
	Nodes.Reset();
	UnitToOrg.Reset();
	VehicleToOrg.Reset();
	Roots.Reset();
	// OrgIdAllocator bewusst nicht zuruecksetzen: IDs werden nie wiederverwendet.
}

void FMilOrganizationModel::DetachFromParent(FMilOrgNode& Node)
{
	if (Node.Parent.IsValid())
	{
		if (FMilOrgNode* ParentNode = FindOrgMutable(Node.Parent))
		{
			ParentNode->Children.Remove(Node.Id);
		}
	}
	else
	{
		Roots.Remove(Node.Id);
	}
	Node.Parent = FMilOrgId();
}

void FMilOrganizationModel::ClearInvalidCommanders(FMilOrgId StartOrg)
{
	int32 Guard = Nodes.Num() + 1;
	for (FMilOrgId Current = StartOrg; Current.IsValid() && Guard-- > 0;)
	{
		FMilOrgNode* Node = FindOrgMutable(Current);
		if (!Node)
		{
			break;
		}
		if (Node->Commander.IsValid() && !IsInSubtree(Node->Id, GetOrgOfUnit(Node->Commander)))
		{
			UE_LOG(LogMilSimOrg, Verbose, TEXT("Befehlshaber %s von %s entfernt (nicht mehr im Teilbaum)"), *Node->Commander.ToString(), *Node->Id.ToString());
			Node->Commander = FMilUnitId();
		}
		Current = Node->Parent;
	}
}

EMilOrgResult FMilOrganizationModel::SetCurrentCommand(FMilOrgId Org, FMilCommandId Command)
{
	FMilOrgNode* Node = FindOrgMutable(Org);
	if (!Node)
	{
		return Org.IsValid() ? EMilOrgResult::NotFound : EMilOrgResult::InvalidId;
	}
	Node->CurrentCommand = Command;
	return EMilOrgResult::Ok;
}

void FMilOrganizationModel::ClearCommand(FMilCommandId Command)
{
	if (!Command.IsValid())
	{
		return;
	}
	for (TPair<FMilOrgId, FMilOrgNode>& Pair : Nodes)
	{
		if (Pair.Value.CurrentCommand == Command)
		{
			Pair.Value.CurrentCommand = FMilCommandId();
		}
	}
}

void FMilOrganizationModel::FindOrgsFullyCovered(TConstArrayView<FMilUnitId> Units, TArray<FMilOrgId>& OutOrgs) const
{
	const TSet<FMilUnitId> UnitSet(Units);
	// Nur Wurzeln durchlaufen, die mindestens eine der Einheiten enthalten (P3-M6: sonst je Abfrage die ganze
	// Hierarchie); Reihenfolge der Wurzeln bleibt erhalten -> gleiches Ergebnis
	TSet<FMilOrgId> RelevantRoots;
	for (const FMilUnitId Unit : Units)
	{
		FMilOrgId Org = GetOrgOfUnit(Unit);
		while (const FMilOrgNode* Node = FindOrg(Org))
		{
			if (!Node->Parent.IsValid())
			{
				RelevantRoots.Add(Org);
				break;
			}
			Org = Node->Parent;
		}
	}
	for (const FMilOrgId Root : Roots)
	{
		if (!RelevantRoots.Contains(Root))
		{
			continue;
		}
		int32 Count = 0;
		CollectCovered(Root, UnitSet, OutOrgs, Count);
	}
}

bool FMilOrganizationModel::CollectCovered(FMilOrgId Org, const TSet<FMilUnitId>& Units, TArray<FMilOrgId>& OutOrgs, int32& OutUnitCount) const
{
	const FMilOrgNode* Node = FindOrg(Org);
	if (!Node)
	{
		return false;
	}
	// Platz fuer diese Organisation reservieren, damit die Reihenfolge eine Vorordnung bleibt
	const int32 SlotIndex = OutOrgs.Add(Org);

	bool bCovered = true;
	int32 Count = 0;
	for (const FMilUnitId Unit : Node->Units)
	{
		++Count;
		bCovered &= Units.Contains(Unit);
	}
	for (const FMilOrgId Child : Node->Children)
	{
		int32 ChildCount = 0;
		const bool bChildCovered = CollectCovered(Child, Units, OutOrgs, ChildCount);
		Count += ChildCount;
		bCovered &= bChildCovered || ChildCount == 0;
	}

	OutUnitCount = Count;
	const bool bResult = bCovered && Count > 0;
	if (!bResult)
	{
		OutOrgs.RemoveAt(SlotIndex);
	}
	return bResult;
}

void FMilOrganizationModel::FindTopOrgsFullyCovered(TConstArrayView<FMilUnitId> Units, TArray<FMilOrgId>& OutOrgs) const
{
	TArray<FMilOrgId> Covered;
	FindOrgsFullyCovered(Units, Covered);
	const TSet<FMilOrgId> CoveredSet(Covered);
	for (const FMilOrgId Org : Covered)
	{
		if (!CoveredSet.Contains(FindOrg(Org)->Parent))
		{
			OutOrgs.Add(Org);
		}
	}
}

EMilOrgResult FMilOrganizationModel::SetFormation(FMilOrgId Org, const FGameplayTag& Formation, bool bVehicle)
{
	FMilOrgNode* Node = FindOrgMutable(Org);
	if (!Node)
	{
		return Org.IsValid() ? EMilOrgResult::NotFound : EMilOrgResult::InvalidId;
	}
	(bVehicle ? Node->VehicleFormation : Node->Formation) = Formation;
	return EMilOrgResult::Ok;
}

FMilOrgId FMilOrganizationModel::FindLowestCommonAncestor(TConstArrayView<FMilUnitId> Units) const
{
	TArray<FMilOrgId> Chain; // Vorfahrenkette der ersten Einheit, tiefste zuerst
	bool bFirst = true;
	for (const FMilUnitId Unit : Units)
	{
		const FMilOrgId Org = GetOrgOfUnit(Unit);
		if (!Org.IsValid())
		{
			return FMilOrgId();
		}
		if (bFirst)
		{
			int32 Guard = Nodes.Num() + 1;
			for (FMilOrgId Current = Org; Current.IsValid() && Guard-- > 0; Current = FindOrg(Current)->Parent)
			{
				Chain.Add(Current);
			}
			bFirst = false;
			continue;
		}
		// Kette auf die Vorfahren kuerzen, die auch Org enthalten
		while (!Chain.IsEmpty() && !IsInSubtree(Chain[0], Org))
		{
			Chain.RemoveAt(0);
		}
	}
	return Chain.IsEmpty() ? FMilOrgId() : Chain[0];
}

EMilOrgResult FMilOrganizationModel::SetIndependent(FMilOrgId Org, bool bIndependent)
{
	FMilOrgNode* Node = FindOrgMutable(Org);
	if (!Node)
	{
		return Org.IsValid() ? EMilOrgResult::NotFound : EMilOrgResult::InvalidId;
	}
	Node->bIndependent = bIndependent;
	return EMilOrgResult::Ok;
}
