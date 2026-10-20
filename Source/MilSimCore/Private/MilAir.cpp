#include "MilAir.h"

namespace MilSim::Air
{
	float BandAltitude(EMilAltitudeBand Band, const FMilAirBands& Bands)
	{
		switch (Band)
		{
		case EMilAltitudeBand::NapOfEarth: return Bands.NapOfEarth;
		case EMilAltitudeBand::Low: return Bands.Low;
		case EMilAltitudeBand::High: return Bands.High;
		default: return 0.f;
		}
	}

	EMilAltitudeBand BandOfAltitude(float Altitude, const FMilAirBands& Bands)
	{
		if (Altitude >= Bands.High * 0.75f)
		{
			return EMilAltitudeBand::High;
		}
		if (Altitude >= Bands.Low * 0.75f)
		{
			return EMilAltitudeBand::Low;
		}
		return Altitude >= Bands.NapOfEarth * 0.5f ? EMilAltitudeBand::NapOfEarth : EMilAltitudeBand::Ground;
	}

	bool CanReach(EMilAirReach Reach, EMilAltitudeBand Band)
	{
		if (Band == EMilAltitudeBand::Ground)
		{
			return true; // gelandet: ein Ziel wie jedes andere Fahrzeug
		}
		switch (Reach)
		{
		case EMilAirReach::High: return true;
		case EMilAirReach::Low: return Band != EMilAltitudeBand::High;
		case EMilAirReach::NapOfEarth: return Band == EMilAltitudeBand::NapOfEarth;
		default: return false;
		}
	}

	float DetectionFactor(EMilAltitudeBand Band)
	{
		switch (Band)
		{
		case EMilAltitudeBand::NapOfEarth: return 0.5f;	// Gelaendefolge, kurz sichtbar
		case EMilAltitudeBand::Low: return 1.2f;
		case EMilAltitudeBand::High: return 2.f;		// weithin sichtbar
		default: return 1.f;
		}
	}

	bool DefeatsMissile(int32& Remaining, float Chance, FRandomStream& Random)
	{
		if (Remaining <= 0 || Chance <= 0.f)
		{
			return false;
		}
		--Remaining;
		return Random.FRand() < Chance;
	}

	bool CanForceLand(bool bRotaryWing, float HealthFraction)
	{
		return bRotaryWing && HealthFraction > 0.f && HealthFraction < ForceLandHealthFraction;
	}
}
