#include "MilCommandTypes.h"
#include "MilGameplayTags.h"
#include "MilUnitStore.h"

const TCHAR* LexToString(EMilCommandRejectReason Reason)
{
	switch (Reason)
	{
	case EMilCommandRejectReason::None:          return TEXT("None");
	case EMilCommandRejectReason::NoUnits:       return TEXT("NoUnits");
	case EMilCommandRejectReason::UnknownType:   return TEXT("UnknownType");
	case EMilCommandRejectReason::InvalidTarget: return TEXT("InvalidTarget");
	}
	return TEXT("Unknown");
}

namespace MilSim::Commands
{
	bool IsSupportedType(const FGameplayTag& CommandType)
	{
		return CommandType == MilSimTags::Command_Move || CommandType == MilSimTags::Command_MoveFast || CommandType == MilSimTags::Command_Stop;
	}

	bool RequiresTarget(const FGameplayTag& CommandType)
	{
		return CommandType == MilSimTags::Command_Move || CommandType == MilSimTags::Command_MoveFast;
	}

	EMilCommandRejectReason Validate(const FMilCommandRequest& Request, const FMilUnitStore& Store, TArray<FMilUnitId>& OutUnits)
	{
		OutUnits.Reset();
		if (!IsSupportedType(Request.CommandType))
		{
			return EMilCommandRejectReason::UnknownType;
		}
		if (RequiresTarget(Request.CommandType) && (Request.TargetLocation.ContainsNaN() || Request.TargetLocation.GetAbsMax() > UE_LARGE_WORLD_MAX))
		{
			return EMilCommandRejectReason::InvalidTarget;
		}
		for (const FMilUnitId Unit : Request.Units)
		{
			const FMilUnitIdentity* Identity = Store.FindIdentity(Unit);
			if (Identity && Identity->Faction == Request.IssuerFaction)
			{
				OutUnits.AddUnique(Unit);
			}
		}
		return OutUnits.IsEmpty() ? EMilCommandRejectReason::NoUnits : EMilCommandRejectReason::None;
	}
}
