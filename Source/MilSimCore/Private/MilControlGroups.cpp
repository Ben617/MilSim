#include "MilControlGroups.h"

FMilControlGroups::FMilControlGroups()
{
	Groups.SetNum(NumGroups);
}

bool FMilControlGroups::Assign(int32 Index, TConstArrayView<FMilUnitId> InUnits)
{
	if (!IsValidIndex(Index))
	{
		return false;
	}
	TArray<FMilUnitId>& Units = Groups[Index].Units;
	Units.Reset();
	for (const FMilUnitId Unit : InUnits)
	{
		if (Unit.IsValid())
		{
			Units.AddUnique(Unit);
		}
	}
	return true;
}

bool FMilControlGroups::AddTo(int32 Index, TConstArrayView<FMilUnitId> InUnits)
{
	if (!IsValidIndex(Index))
	{
		return false;
	}
	for (const FMilUnitId Unit : InUnits)
	{
		if (Unit.IsValid())
		{
			Groups[Index].Units.AddUnique(Unit);
		}
	}
	return true;
}

void FMilControlGroups::RemoveUnit(FMilUnitId Unit)
{
	for (FMilControlGroup& Group : Groups)
	{
		Group.Units.Remove(Unit);
	}
}

const TArray<FMilUnitId>& FMilControlGroups::Get(int32 Index) const
{
	static const TArray<FMilUnitId> Empty;
	return IsValidIndex(Index) ? Groups[Index].Units : Empty;
}

bool FMilDoubleTapDetector::Register(int32 Key, double NowSeconds, double WindowSeconds)
{
	const bool bDouble = Key == LastKey && (NowSeconds - LastTime) <= WindowSeconds;
	LastKey = bDouble ? INDEX_NONE : Key;
	LastTime = NowSeconds;
	return bDouble;
}
