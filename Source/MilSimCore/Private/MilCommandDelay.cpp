#include "MilCommandDelay.h"

namespace MilSim::CommandDelay
{
	float EchelonSeconds(const FGameplayTag& Echelon)
	{
		const FString Name = Echelon.ToString();
		if (Name.EndsWith(TEXT(".Platoon"))) { return 5.f; }
		if (Name.EndsWith(TEXT(".Company"))) { return 10.f; }
		if (Name.EndsWith(TEXT(".Battalion"))) { return 30.f; }
		if (Name.EndsWith(TEXT(".Brigade"))) { return 60.f; }
		if (Name.EndsWith(TEXT(".Division")) || Name.EndsWith(TEXT(".Army"))) { return 120.f; }
		return 0.f;
	}

	float OutageSeconds(const FGameplayTag& Echelon)
	{
		const FString Name = Echelon.ToString();
		if (Name.EndsWith(TEXT(".Company"))) { return 60.f; }
		if (Name.EndsWith(TEXT(".Battalion"))) { return 180.f; }
		if (Name.EndsWith(TEXT(".Brigade")) || Name.EndsWith(TEXT(".Division")) || Name.EndsWith(TEXT(".Army"))) { return 300.f; }
		return 0.f;
	}

	float PathSeconds(TConstArrayView<FGameplayTag> EchelonsFromTop)
	{
		float Seconds = 0.f;
		for (const FGameplayTag& Echelon : EchelonsFromTop)
		{
			Seconds += EchelonSeconds(Echelon);
		}
		return Seconds;
	}
}
