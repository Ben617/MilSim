#include "MilSelection.h"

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
