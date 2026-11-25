#include "MilPerception.h"

namespace
{
	// TA-M5: Stufe nachfuehren - ununterbrochen beobachtet (Luecke hoechstens 12 s) zaehlt, die Stufe steigt nur
	void UpdateLevel(FMilContact& Contact, double Now, float RangeRatio)
	{
		const bool bNew = Contact.LastSeenTime < 0.0 && Contact.LastHeardTime < 0.0;
		const bool bWatching = Contact.LastSeenTime >= 0.0 && Now - Contact.LastSeenTime <= 12.0;	// Wahrnehmung meldet gesehene Ziele erst nach halber Erinnerungszeit neu
		Contact.WatchedSeconds = bWatching ? Contact.WatchedSeconds + static_cast<float>(Now - Contact.LastSeenTime) : 0.f;
		const uint8 Level = static_cast<uint8>(MilSim::Perception::ContactLevelFor(RangeRatio, Contact.WatchedSeconds));
		Contact.Level = bNew || Contact.LastSeenTime < 0.0 ? Level : FMath::Max(Contact.Level, Level);
	}
}

void FMilContactList::ReportSeen(FMilUnitId Unit, const FVector& Location, double Now, float RangeRatio)
{
	FMilContact& Contact = Contacts.FindOrAdd(Unit);
	UpdateLevel(Contact, Now, RangeRatio);
	Contact.Unit = Unit;
	Contact.Location = Location;
	Contact.Accuracy = 0.f;
	Contact.LastSeenTime = Now;
	Contact.LastUpdateTime = Now;
}

void FMilContactList::ReportHeard(FMilUnitId Unit, const FVector& ApproxLocation, float Accuracy, double Now, double SeenMemorySeconds)
{
	FMilContact& Contact = Contacts.FindOrAdd(Unit);
	if (Contact.LastSeenTime < 0.0 && Contact.LastHeardTime < 0.0) { Contact.Level = 0; }	// TA-M5: neu gehoert = nur entdeckt
	Contact.Unit = Unit;
	Contact.LastHeardTime = Now;
	Contact.LastUpdateTime = Now;
	if (!Contact.IsSeen(Now, SeenMemorySeconds))
	{
		Contact.Location = ApproxLocation;
		Contact.Accuracy = Accuracy;
	}
}

void FMilContactList::Prune(double Now, double ForgetSeconds)
{
	for (auto It = Contacts.CreateIterator(); It; ++It)
	{
		if (Now - It.Value().LastUpdateTime > ForgetSeconds)
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = VehicleContacts.CreateIterator(); It; ++It)
	{
		if (Now - It.Value().LastUpdateTime > ForgetSeconds)
		{
			It.RemoveCurrent();
		}
	}
}

void FMilContactList::ReportVehicleSeen(FMilVehicleId Vehicle, const FVector& Location, double Now, float RangeRatio)
{
	FMilContact& Contact = VehicleContacts.FindOrAdd(Vehicle);
	UpdateLevel(Contact, Now, RangeRatio);
	Contact.Vehicle = Vehicle;
	Contact.Location = Location;
	Contact.Accuracy = 0.f;
	Contact.LastSeenTime = Now;
	Contact.LastUpdateTime = Now;
}

void FMilContactList::ReportVehicleHeard(FMilVehicleId Vehicle, const FVector& ApproxLocation, float Accuracy, double Now, double SeenMemorySeconds)
{
	FMilContact& Contact = VehicleContacts.FindOrAdd(Vehicle);
	if (Contact.LastSeenTime < 0.0 && Contact.LastHeardTime < 0.0) { Contact.Level = 0; }	// TA-M5: neu gehoert = nur entdeckt
	Contact.Vehicle = Vehicle;
	Contact.LastHeardTime = Now;
	Contact.LastUpdateTime = Now;
	if (!Contact.IsSeen(Now, SeenMemorySeconds))
	{
		Contact.Location = ApproxLocation;
		Contact.Accuracy = Accuracy;
	}
}

void FMilContactList::GetSortedVehicles(TArray<const FMilContact*>& Out) const
{
	Out.Reset(VehicleContacts.Num());
	for (const TPair<FMilVehicleId, FMilContact>& Pair : VehicleContacts)
	{
		Out.Add(&Pair.Value);
	}
	Out.Sort([](const FMilContact& A, const FMilContact& B) { return A.Vehicle < B.Vehicle; });
}

bool FMilContactList::IsSeen(FMilUnitId Unit, double Now, double SeenMemorySeconds) const
{
	const FMilContact* Contact = Contacts.Find(Unit);
	return Contact && Contact->IsSeen(Now, SeenMemorySeconds);
}

int32 FMilContactList::NumSeen(double Now, double SeenMemorySeconds) const
{
	int32 Count = 0;
	for (const TPair<FMilUnitId, FMilContact>& Pair : Contacts)
	{
		Count += Pair.Value.IsSeen(Now, SeenMemorySeconds) ? 1 : 0;
	}
	return Count;
}

const FMilContact* FMilContactList::FindNearest(const FVector& From, float MaxDistance, double Now, double FreshSeconds, TFunctionRef<bool(FMilUnitId)> Filter) const
{
	const FMilContact* Best = nullptr;
	double BestDistSq = static_cast<double>(MaxDistance) * MaxDistance;
	for (const TPair<FMilUnitId, FMilContact>& Pair : Contacts)
	{
		const FMilContact& Contact = Pair.Value;
		if (Now - Contact.LastUpdateTime > FreshSeconds)
		{
			continue;
		}
		const double DistSq = FVector::DistSquared2D(From, Contact.Location);
		if ((DistSq < BestDistSq || (Best && DistSq == BestDistSq && Contact.Unit < Best->Unit)) && Filter(Contact.Unit))
		{
			BestDistSq = DistSq;
			Best = &Contact;
		}
	}
	return Best;
}

int32 FMilContactList::CountNear(const FVector& From, float Radius, double Now, double FreshSeconds, TFunctionRef<bool(FMilUnitId)> Filter) const
{
	int32 Count = 0;
	const double RadiusSq = static_cast<double>(Radius) * Radius;
	for (const TPair<FMilUnitId, FMilContact>& Pair : Contacts)
	{
		const FMilContact& Contact = Pair.Value;
		Count += Now - Contact.LastUpdateTime <= FreshSeconds && FVector::DistSquared2D(From, Contact.Location) <= RadiusSq && Filter(Contact.Unit) ? 1 : 0;
	}
	return Count;
}

void FMilContactList::GetSorted(TArray<const FMilContact*>& Out) const
{
	Out.Reset(Contacts.Num());
	for (const TPair<FMilUnitId, FMilContact>& Pair : Contacts)
	{
		Out.Add(&Pair.Value);
	}
	Out.Sort([](const FMilContact& A, const FMilContact& B) { return A.Unit < B.Unit; });
}

namespace MilSim::Perception
{
	float VehicleSilhouetteFactor(const FVector& DimensionsCm)
	{
		const float Area = FMath::Max(0.f, DimensionsCm.Y) * FMath::Max(0.f, DimensionsCm.Z);
		return FMath::Clamp(FMath::Sqrt(Area / ReferenceSilhouetteCm2), MinSilhouetteFactor, MaxSilhouetteFactor);
	}

	float ForestBetweenCm(TFunctionRef<bool(const FVector&)> IsForest, const FVector& From, const FVector& To)
	{
		const float Length = static_cast<float>(FVector::Dist2D(From, To));
		const int32 Samples = FMath::FloorToInt(FMath::Max(0.f, Length - ForestSampleCm) / ForestSampleCm);
		float Forest = 0.f;
		for (int32 k = 1; k <= Samples; ++k)
		{
			if (IsForest(FMath::Lerp(From, To, (k * ForestSampleCm) / Length)))
			{
				Forest += ForestSampleCm;
			}
		}
		return Forest;
	}

	EMilContactLevel ContactLevelFor(float RangeRatio, float WatchedSeconds)
	{
		const float Ratio = WatchedSeconds >= WatchBonusSeconds ? RangeRatio / WatchBonusFactor : RangeRatio;
		return Ratio <= IdentifyShare ? EMilContactLevel::Identified : Ratio <= RecognizeShare ? EMilContactLevel::Recognized : EMilContactLevel::Detected;
	}

	EMilCamoLevel CamoLevel(float CamoSeconds)
	{
		return CamoSeconds >= NetCamoSeconds ? EMilCamoLevel::Net : CamoSeconds >= MakeshiftCamoSeconds ? EMilCamoLevel::Makeshift : EMilCamoLevel::None;
	}

	float CamoFactor(EMilCamoLevel Level, bool bMoving)
	{
		switch (Level)
		{
		case EMilCamoLevel::Net: return bMoving ? MakeshiftMovingFactor : NetCamoFactor;
		case EMilCamoLevel::Makeshift: return bMoving ? MakeshiftMovingFactor : MakeshiftCamoFactor;
		default: return 1.f;
		}
	}

	float StepHeat(float Heat, bool bEngineOn, bool bMoving, float StepSeconds)
	{
		const float Target = bMoving ? 1.f : (bEngineOn ? StandingHeat : 0.f);
		const float Seconds = Target > Heat ? HeatRiseSeconds : HeatCoolSeconds;
		// Annaeherung erster Ordnung (unabhaengig von der Schrittweite)
		return FMath::Clamp(Target + (Heat - Target) * FMath::Exp(-FMath::Max(0.f, StepSeconds) / Seconds), 0.f, 1.f);
	}

	float ThermalSignatureFactor(float Heat)
	{
		return FMath::Lerp(ColdThermalFactor, HotThermalFactor, FMath::Clamp(Heat, 0.f, 1.f));
	}

	float ThermalCamoFactor(EMilCamoLevel Level, bool bMoving, bool bMultispectral)
	{
		if (bMoving || Level == EMilCamoLevel::None)
		{
			return 1.f;
		}
		return Level == EMilCamoLevel::Net && bMultispectral ? MultispectralNetFactor : ThermalBranchesFactor;
	}

	float DustFactor(float SpeedCmPerSecond, bool bPavedOrWet, float Precipitation)
	{
		return FMath::Abs(SpeedCmPerSecond) >= DustMinSpeedCm && !bPavedOrWet && Precipitation <= DustMaxPrecipitation
			? DustSignatureFactor : 1.f;
	}

	float DetectionRange(float ObserverSightRange, float TargetVisibility, bool bTargetMoving, bool bTargetFiring, const FMilPerceptionParams& TargetParams)
	{
		float Range = ObserverSightRange * FMath::Max(0.f, TargetVisibility) * TargetParams.ConcealmentFactor;
		if (bTargetMoving)
		{
			Range *= TargetParams.MovingSignatureFactor;
		}
		if (bTargetFiring)
		{
			Range *= TargetParams.FiringSignatureFactor;
		}
		return Range;
	}

	FVector HeardLocation(const FVector& Source, float Accuracy, uint32 Seed)
	{
		// Einfacher Integer-Hash -> Winkel und Abstand (reproduzierbar, plattformunabhaengig)
		uint32 H = Seed * 2654435761u;
		H ^= H >> 16;
		H *= 2246822519u;
		H ^= H >> 13;
		const float Angle = (H & 0xFFFF) / 65535.f * 2.f * PI;
		const float Fraction = ((H >> 16) & 0xFFFF) / 65535.f;
		const float Distance = Accuracy * Fraction;
		return Source + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.f);
	}

	float ViewConeFactor(float ObserverYawDegrees, const FVector& ToTarget, const FMilPerceptionParams& ObserverParams)
	{
		const FVector2D Direction(ToTarget.X, ToTarget.Y);
		if (Direction.IsNearlyZero())
		{
			return 1.f;
		}
		const float TargetYaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
		const float Angle = FMath::Abs(FMath::FindDeltaAngleDegrees(ObserverYawDegrees, TargetYaw));
		const float Half = FMath::Clamp(ObserverParams.FieldOfViewDegrees, 10.f, 180.f);
		if (Angle <= Half)
		{
			return 1.f;
		}
		// Ausserhalb des Blickfelds faellt die Reichweite bis zum Ruecken auf OutsideViewFactor ab - weich,
		// nicht als Schnitt: Was dicht neben einem steht, bemerkt man auch ohne hinzusehen.
		const float Beyond = FMath::Clamp((Angle - Half) / FMath::Max(180.f - Half, 1.f), 0.f, 1.f);
		return FMath::Lerp(1.f, FMath::Clamp(ObserverParams.OutsideViewFactor, 0.05f, 1.f), Beyond);
	}

	float DaylightFactor(float HourOfDay)
	{
		// PLATZHALTER-Kurve: volle Sicht zwischen 8 und 17 Uhr, Daemmerung bis 6 bzw. ab 19, Nacht dazwischen.
		const float Hour = FMath::Fmod(FMath::Max(HourOfDay, 0.f), 24.f);
		if (Hour >= 8.f && Hour <= 17.f)
		{
			return 1.f;
		}
		if (Hour >= 6.f && Hour < 8.f)
		{
			return FMath::Lerp(0.55f, 1.f, (Hour - 6.f) / 2.f);
		}
		if (Hour > 17.f && Hour <= 19.f)
		{
			return FMath::Lerp(1.f, 0.55f, (Hour - 17.f) / 2.f);
		}
		return 0.35f;	// Nacht ohne Hilfsmittel; Nachtsichtgeraete waeren ein eigenes Thema
	}

	float ConditionFactor(float HourOfDay, float Precipitation, float Fog, bool bThermal)
	{
		if (!bThermal)
		{
			return DaylightFactor(HourOfDay) * WeatherFactor(Precipitation, Fog);
		}
		const float Light = FMath::Max(DaylightFactor(HourOfDay), ThermalNightFactor);
		const float Rain = 1.f - FMath::Clamp(Precipitation, 0.f, 1.f) * 0.35f * 0.5f;
		const float Mist = 1.f - FMath::Clamp(Fog, 0.f, 1.f) * 0.75f / 3.f;
		return Light * Rain * Mist;
	}

	float DeviceConditionFactor(EMilNightDevice Device, float HourOfDay, float Precipitation, float Fog)
	{
		switch (Device)
		{
		case EMilNightDevice::Thermal:
			return ConditionFactor(HourOfDay, Precipitation, Fog, true);
		case EMilNightDevice::Intensifier:
			return FMath::Max(DaylightFactor(HourOfDay), IntensifierNightFactor) * WeatherFactor(Precipitation, Fog);
		default:
			return ConditionFactor(HourOfDay, Precipitation, Fog, false);
		}
	}

	float Darkness(float HourOfDay)
	{
		const float Night = DaylightFactor(0.f);
		return FMath::Clamp((1.f - DaylightFactor(HourOfDay)) / FMath::Max(1.f - Night, UE_KINDA_SMALL_NUMBER), 0.f, 1.f);
	}

	float ThermalGenerationFactor(uint8 Generation)
	{
		return Generation <= 1 ? ThermalGen1Factor : Generation >= 3 ? ThermalGen3Factor : 1.f;
	}

	float NightGenerationFactor(EMilNightDevice Device, uint8 Generation, float HourOfDay)
	{
		if (Device != EMilNightDevice::Thermal)
		{
			return 1.f;
		}
		const float Dark = Darkness(HourOfDay);
		return Dark > 0.f ? FMath::Lerp(1.f, ThermalGenerationFactor(Generation), Dark) : 1.f;
	}

	float NightFormationSpacingFactor(float HourOfDay)
	{
		const float Dark = Darkness(HourOfDay);
		return Dark > 0.f ? FMath::Lerp(1.f, NightSpacingFactor, Dark) : 1.f;
	}

	float NightSpeedFactor(EMilNightDevice Device, float HourOfDay)
	{
		return FMath::Lerp(1.f, Device == EMilNightDevice::None ? NoDeviceNightSpeedFactor : DeviceNightSpeedFactor, Darkness(HourOfDay));
	}

	float NightAttackRatioFactor(float OwnMeanCondition, float StandardCondition, float HourOfDay)
	{
		if (Darkness(HourOfDay) < NightHoldFireDarkness || StandardCondition <= 0.f)
		{
			return 1.f;
		}
		const float Advantage = FMath::Clamp(OwnMeanCondition / StandardCondition, 0.67f, 1.5f);
		return 1.f / Advantage;
	}

	float NightOpticsFactor(EMilNightDevice Device, float HourOfDay)
	{
		const float Light = DaylightFactor(HourOfDay);
		if (Device != EMilNightDevice::Intensifier || Light >= IntensifierNightFactor)
		{
			return 1.f;
		}
		// Daemmerung gleitend: voller Abschlag erst bei voller Nacht
		const float Dark = FMath::Clamp((IntensifierNightFactor - Light) / (IntensifierNightFactor - DaylightFactor(0.f)), 0.f, 1.f);
		return FMath::Lerp(1.f, IntensifierIdentifyFactor, Dark);
	}

	float WeatherFactor(float Precipitation, float Fog)
	{
		// Regen/Schnee kosten bis zu einem Drittel, Nebel bis zu drei Vierteln der Sicht.
		const float Rain = 1.f - FMath::Clamp(Precipitation, 0.f, 1.f) * 0.35f;
		const float Mist = 1.f - FMath::Clamp(Fog, 0.f, 1.f) * 0.75f;
		return Rain * Mist;
	}
}
