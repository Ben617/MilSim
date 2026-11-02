#include "MilMarch.h"

namespace MilSim::March
{
	float SpeedFactor(EMilMarchType March)
	{
		switch (March)
		{
		case EMilMarchType::Normal:		return 1.f;
		case EMilMarchType::Road:		return 1.f;
		case EMilMarchType::Cross:		return 0.85f;
		case EMilMarchType::Covered:	return 0.6f;
		case EMilMarchType::Forced:		return 1.15f;	// schneller als die Marschgeschwindigkeit, auf Kosten der Kraft
		case EMilMarchType::Combat:		return 0.7f;	// feuerbereit heisst langsam
		}
		return 1.f;
	}

	float RoadCostFactor(EMilMarchType March)
	{
		// Der Strassenmarsch soll Umwege ueber die Strasse in Kauf nehmen; der verdeckte Marsch meidet sie,
		// weil eine Strasse beobachtet wird.
		switch (March)
		{
		case EMilMarchType::Road:		return 0.5f;
		case EMilMarchType::Forced:		return 0.7f;
		case EMilMarchType::Covered:	return 1.6f;
		default:						return 1.f;
		}
	}

	float SpacingFactor(EMilMarchType March)
	{
		switch (March)
		{
		case EMilMarchType::Normal:		return 1.f;		// nichts gewaehlt, nichts geaendert
		case EMilMarchType::Road:		return 0.7f;	// dichte Marschordnung
		case EMilMarchType::Combat:		return 1.8f;	// weite Abstaende: ein Feuerschlag trifft weniger
		case EMilMarchType::Covered:	return 1.3f;
		default:						return 1.f;
		}
	}

	bool HasVanguard(EMilMarchType March)
	{
		return March == EMilMarchType::Combat || March == EMilMarchType::Cross;
	}

	float VanguardDistanceCm(EMilMarchType March)
	{
		switch (March)
		{
		case EMilMarchType::Combat:	return CombatVanguardCm;
		case EMilMarchType::Cross:	return CrossVanguardCm;
		default:					return 0.f;
		}
	}

	bool UsesCover(EMilMarchType March)
	{
		return March == EMilMarchType::Covered || March == EMilMarchType::Combat;
	}

	const TCHAR* MarchName(EMilMarchType March)
	{
		switch (March)
		{
		case EMilMarchType::Normal:		return TEXT("ohne Vorgabe");
		case EMilMarchType::Road:		return TEXT("Strassenmarsch");
		case EMilMarchType::Cross:		return TEXT("Gelaendemarsch");
		case EMilMarchType::Covered:	return TEXT("verdeckter Marsch");
		case EMilMarchType::Forced:		return TEXT("Eilmarsch");
		case EMilMarchType::Combat:		return TEXT("Gefechtsmarsch");
		}
		return TEXT("Strassenmarsch");
	}
}
