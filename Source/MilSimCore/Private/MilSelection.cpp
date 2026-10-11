#include "MilSelection.h"
#include "MilOrganizationModel.h"

bool FMilSelectionSet::Apply(TConstArrayView<FMilUnitId> InUnits, EMilSelectionMode Mode)
{
	switch (Mode)
	{
	case EMilSelectionMode::Replace:
	{
		TArray<FMilUnitId> NewUnits;
		NewUnits.Reserve(InUnits.Num());
		for (const FMilUnitId Unit : InUnits)
		{
			if (Unit.IsValid())
			{
				NewUnits.AddUnique(Unit);
			}
		}
		if (NewUnits == Units)
		{
			return false;
		}
		Units = MoveTemp(NewUnits);
		return true;
	}
	case EMilSelectionMode::Add:
	{
		bool bChanged = false;
		for (const FMilUnitId Unit : InUnits)
		{
			if (Unit.IsValid() && !Units.Contains(Unit))
			{
				Units.Add(Unit);
				bChanged = true;
			}
		}
		return bChanged;
	}
	case EMilSelectionMode::Remove:
	{
		bool bChanged = false;
		for (const FMilUnitId Unit : InUnits)
		{
			bChanged |= Units.Remove(Unit) > 0;
		}
		return bChanged;
	}
	}
	return false;
}

bool FMilSelectionSet::Remove(FMilUnitId Unit)
{
	return Units.Remove(Unit) > 0;
}

bool FMilSelectionSet::Clear()
{
	const bool bChanged = !Units.IsEmpty();
	Units.Reset();
	return bChanged;
}

namespace MilSim::Selection
{
	FBox2D MakeRect(const FVector2D& A, const FVector2D& B)
	{
		return FBox2D(FVector2D(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y)), FVector2D(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y)));
	}

	bool IsDragSelection(const FVector2D& Start, const FVector2D& End, float ThresholdPixels)
	{
		return FVector2D::DistSquared(Start, End) > FMath::Square(ThresholdPixels);
	}

	void CollectInRect(TConstArrayView<FMilScreenCandidate> Candidates, const FBox2D& Rect, TArray<FMilUnitId>& OutUnits)
	{
		for (const FMilScreenCandidate& Candidate : Candidates)
		{
			if (Candidate.bOnScreen && Rect.IsInsideOrOn(Candidate.ScreenPosition))
			{
				OutUnits.Add(Candidate.Id);
			}
		}
	}

	FMilUnitId FindNearest(TConstArrayView<FMilScreenCandidate> Candidates, const FVector2D& Point, float MaxDistancePixels)
	{
		FMilUnitId Best;
		float BestDistSq = FMath::Square(MaxDistancePixels);
		for (const FMilScreenCandidate& Candidate : Candidates)
		{
			if (!Candidate.bOnScreen)
			{
				continue;
			}
			const float DistSq = FVector2D::DistSquared(Candidate.ScreenPosition, Point);
			if (DistSq <= BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Candidate.Id;
			}
		}
		return Best;
	}
}

void MilSim::Selection::CollectComparable(TConstArrayView<FMilScreenCandidate> Candidates, TFunctionRef<bool(FMilUnitId)> IsComparable, TArray<FMilUnitId>& OutUnits)
{
	OutUnits.Reset();
	for (const FMilScreenCandidate& Candidate : Candidates)
	{
		if (Candidate.bOnScreen && IsComparable(Candidate.Id))
		{
			OutUnits.Add(Candidate.Id);
		}
	}
}

void MilSim::Selection::ExpandToParentLevel(const FMilOrganizationModel& Model, TConstArrayView<FMilUnitId> Selected, TArray<FMilUnitId>& OutUnits)
{
	OutUnits = Selected;
	if (Selected.IsEmpty())
	{
		return;
	}
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Selected, TopOrgs);
	TSet<FMilUnitId> Covered;
	TArray<FMilOrgId> Targets;
	for (const FMilOrgId Org : TopOrgs)
	{
		TArray<FMilUnitId> OrgUnits;
		Model.CollectUnitsRecursive(Org, OrgUnits);
		Covered.Append(OrgUnits);
		const FMilOrgNode* Node = Model.FindOrg(Org);
		Targets.AddUnique(Node && Node->Parent.IsValid() ? Node->Parent : Org);
	}
	for (const FMilUnitId Unit : Selected)
	{
		const FMilOrgId Org = Model.GetOrgOfUnit(Unit);
		if (!Covered.Contains(Unit) && Org.IsValid())
		{
			Targets.AddUnique(Org);
		}
	}
	// Ziele, die im Teilbaum eines anderen Ziels liegen, entfallen
	TArray<FMilOrgId> Filtered;
	for (const FMilOrgId Org : Targets)
	{
		bool bInside = false;
		for (const FMilOrgId Other : Targets)
		{
			bInside |= Other != Org && Model.IsInSubtree(Other, Org);
		}
		if (!bInside)
		{
			Filtered.Add(Org);
		}
	}
	TArray<FMilUnitId> Result;
	for (const FMilOrgId Org : Filtered)
	{
		TArray<FMilUnitId> OrgUnits;
		Model.CollectUnitsRecursive(Org, OrgUnits);
		for (const FMilUnitId Unit : OrgUnits)
		{
			Result.AddUnique(Unit);
		}
	}
	// Einheiten ohne Verband bleiben ausgewaehlt
	for (const FMilUnitId Unit : Selected)
	{
		if (!Model.GetOrgOfUnit(Unit).IsValid())
		{
			Result.AddUnique(Unit);
		}
	}
	if (!Result.IsEmpty())
	{
		OutUnits = MoveTemp(Result);
	}
}

void MilSim::Selection::NarrowToChildLevel(const FMilOrganizationModel& Model, TConstArrayView<FMilUnitId> Selected, TArray<FMilUnitId>& OutUnits)
{
	OutUnits = Selected;
	if (Selected.Num() <= 1)
	{
		return;
	}
	const FMilUnitId Focus = Selected[0];
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Selected, TopOrgs);

	// Oberster vollstaendig ausgewaehlter Verband, der die Fokuseinheit enthaelt
	FMilOrgId Org;
	for (FMilOrgId Walk = Model.GetOrgOfUnit(Focus); Walk.IsValid(); )
	{
		if (TopOrgs.Contains(Walk))
		{
			Org = Walk;
			break;
		}
		const FMilOrgNode* Node = Model.FindOrg(Walk);
		Walk = Node ? Node->Parent : FMilOrgId();
	}
	OutUnits.Reset();
	const FMilOrgNode* Node = Org.IsValid() ? Model.FindOrg(Org) : nullptr;
	if (!Node)
	{
		OutUnits.Add(Focus);
		return;
	}
	FMilOrgId Child;
	for (const FMilOrgId Candidate : Node->Children)
	{
		if (Model.IsInSubtree(Candidate, Model.GetOrgOfUnit(Focus)))
		{
			Child = Candidate;
			break;
		}
	}
	if (!Child.IsValid())
	{
		// Fokus ist direktes Mitglied: erster Unterverband mit Einheiten
		for (const FMilOrgId Candidate : Node->Children)
		{
			TArray<FMilUnitId> ChildUnits;
			Model.CollectUnitsRecursive(Candidate, ChildUnits);
			if (!ChildUnits.IsEmpty())
			{
				Child = Candidate;
				break;
			}
		}
	}
	if (Child.IsValid())
	{
		Model.CollectUnitsRecursive(Child, OutUnits);
	}
	if (OutUnits.IsEmpty())
	{
		OutUnits.Add(Focus);
	}
}
