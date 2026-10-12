#include "MilPerception.h"

void FMilContactList::ReportSeen(FMilUnitId Unit, const FVector& Location, double Now)
{
	FMilContact& Contact = Contacts.FindOrAdd(Unit);
	Contact.Unit = Unit;
	Contact.Location = Location;
	Contact.Accuracy = 0.f;
	Contact.LastSeenTime = Now;
	Contact.LastUpdateTime = Now;
}

void FMilContactList::ReportHeard(FMilUnitId Unit, const FVector& ApproxLocation, float Accuracy, double Now, double SeenMemorySeconds)
{
	FMilContact& Contact = Contacts.FindOrAdd(Unit);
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

void FMilContactList::ReportVehicleSeen(FMilVehicleId Vehicle, const FVector& Location, double Now)
{
	FMilContact& Contact = VehicleContacts.FindOrAdd(Vehicle);
	Contact.Vehicle = Vehicle;
	Contact.Location = Location;
	Contact.Accuracy = 0.f;
	Contact.LastSeenTime = Now;
	Contact.LastUpdateTime = Now;
}

void FMilContactList::ReportVehicleHeard(FMilVehicleId Vehicle, const FVector& ApproxLocation, float Accuracy, double Now, double SeenMemorySeconds)
{
	FMilContact& Contact = VehicleContacts.FindOrAdd(Vehicle);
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
}
