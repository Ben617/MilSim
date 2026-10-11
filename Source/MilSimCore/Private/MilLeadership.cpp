#include "MilLeadership.h"
#include "MilOrganizationModel.h"

namespace MilSim::Leadership
{
	namespace
	{
		int32 RoleRank(const FGameplayTag& Role, TConstArrayView<FGameplayTag> RolePriority)
		{
			const int32 Index = RolePriority.IndexOfByKey(Role);
			return Index == INDEX_NONE ? RolePriority.Num() : Index;
		}

		FMilUnitId SelectRecursive(const FMilOrganizationModel& Model, FMilOrgId Org, FUnitPredicate CanAct, FRoleOf RoleOf,
			TConstArrayView<FGameplayTag> RolePriority)
		{
			const FMilOrgNode* Node = Model.FindOrg(Org);
			if (!Node)
			{
				return FMilUnitId();
			}
			// Bisheriger Befehlshaber bleibt, solange er handlungsfaehig ist
			if (Node->Commander.IsValid() && CanAct(Node->Commander))
			{
				return Node->Commander;
			}
			// 1. direkte Einheiten nach Rolle
			FMilUnitId Best;
			int32 BestRank = MAX_int32;
			for (const FMilUnitId Unit : Node->Units)
			{
				if (!CanAct(Unit))
				{
					continue;
				}
				const int32 Rank = RoleRank(RoleOf(Unit), RolePriority);
				if (Rank < BestRank)
				{
					Best = Unit;
					BestRank = Rank;
				}
			}
			if (Best.IsValid())
			{
				return Best;
			}
			// 2. Fuehrer der Unterverbaende (eingegliederte zuerst)
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				for (const FMilOrgId Child : Node->Children)
				{
					const FMilOrgNode* ChildNode = Model.FindOrg(Child);
					if (!ChildNode || ChildNode->bIndependent != (Pass == 1))
					{
						continue;
					}
					const FMilUnitId ChildLeader = SelectRecursive(Model, Child, CanAct, RoleOf, RolePriority);
					if (ChildLeader.IsValid())
					{
						return ChildLeader;
					}
				}
			}
			return FMilUnitId();
		}
	}

	FMilUnitId SelectSuccessor(const FMilOrganizationModel& Model, FMilOrgId Org, FUnitPredicate CanAct, FRoleOf RoleOf,
		TConstArrayView<FGameplayTag> RolePriority)
	{
		return SelectRecursive(Model, Org, CanAct, RoleOf, RolePriority);
	}

	void FindOrgsCommandedBy(const FMilOrganizationModel& Model, FMilUnitId Unit, TArray<FMilOrgId>& OutOrgs)
	{
		OutOrgs.Reset();
		TArray<FMilOrgId> Subtree;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			Subtree.Reset();
			Model.CollectSubtree(Root, Subtree);
			for (const FMilOrgId Org : Subtree)
			{
				const FMilOrgNode* Node = Model.FindOrg(Org);
				if (Node && Node->Commander == Unit)
				{
					OutOrgs.Add(Org);
				}
			}
		}
		// Tiefste zuerst, sonst Vorordnung (stabil)
		OutOrgs.StableSort([&Model](FMilOrgId A, FMilOrgId B) { return Model.GetDepth(A) > Model.GetDepth(B); });
	}
}
