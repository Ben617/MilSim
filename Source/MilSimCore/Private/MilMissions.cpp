#include "MilMissions.h"

namespace MilSim::Missions
{
	EMilCommitReason ShouldCommitReserve(const FMilReserveTrigger& Trigger, float NeighbourStrength,
		float EnemyDistanceCm, float WaitedSeconds)
	{
		// Reihenfolge zaehlt: Ein schwacher Nachbar ist der eigentliche Grund fuer eine Reserve, die Zeit
		// nur der Rueckfall. Unbekannte Werte (negativ) loesen nichts aus.
		if (Trigger.NeighbourStrengthBelow > 0.f && NeighbourStrength >= 0.f
			&& NeighbourStrength < Trigger.NeighbourStrengthBelow)
		{
			return EMilCommitReason::NeighbourWeak;
		}
		if (Trigger.EnemyWithinCm > 0.f && EnemyDistanceCm >= 0.f && EnemyDistanceCm <= Trigger.EnemyWithinCm)
		{
			return EMilCommitReason::EnemyClose;
		}
		if (Trigger.AfterSeconds > 0.f && WaitedSeconds >= Trigger.AfterSeconds)
		{
			return EMilCommitReason::TimeElapsed;
		}
		return EMilCommitReason::None;
	}

	const TCHAR* CommitReasonName(EMilCommitReason Reason)
	{
		switch (Reason)
		{
		case EMilCommitReason::NeighbourWeak:	return TEXT("Nachbar geschwaecht");
		case EMilCommitReason::EnemyClose:		return TEXT("Gegner nahe");
		case EMilCommitReason::TimeElapsed:		return TEXT("Wartezeit abgelaufen");
		default:								return TEXT("-");
		}
	}

	float SecureRadiusFor(int32 Count, float WishedRadiusCm)
	{
		if (Count <= 1)
		{
			return 0.f;
		}
		// Auf einem Ring mit Radius r betraegt der Abstand zweier von Count Posten 2 r sin(pi / Count).
		// Daraus der kleinste Radius, der MinPostSpacingCm einhaelt.
		const float Smallest = MinPostSpacingCm / (2.f * FMath::Sin(PI / Count));
		return FMath::Max(WishedRadiusCm, Smallest);
	}

	void SecurePosts(const FVector2D& Centre, float RadiusCm, int32 Count, float FacingDegrees,
		TArray<FVector2D>& OutPosts)
	{
		OutPosts.Reset();
		if (Count <= 0)
		{
			return;
		}
		if (Count == 1)
		{
			OutPosts.Add(Centre);	// ein Mann sichert, wo er steht
			return;
		}
		const float Radius = SecureRadiusFor(Count, RadiusCm);
		const float Start = FMath::DegreesToRadians(FacingDegrees);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Angle = Start + 2.f * PI * Index / Count;
			OutPosts.Add(Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
		}
	}

	void ReconLegs(const FVector2D& From, const FVector2D& To, float LegLengthCm, TArray<FVector2D>& OutLegs)
	{
		OutLegs.Reset();
		const FVector2D Delta = To - From;
		const float Distance = static_cast<float>(Delta.Size());
		const float Leg = FMath::Max(LegLengthCm, 1000.f);
		if (Distance <= Leg)
		{
			OutLegs.Add(To);	// ein Sprung genuegt
			return;
		}
		const FVector2D Direction = Delta / Distance;
		// Gleich lange Spruenge; der letzte endet genau am Ziel, statt darueber hinauszuschiessen.
		const int32 Steps = FMath::CeilToInt(Distance / Leg);
		for (int32 Index = 1; Index <= Steps; ++Index)
		{
			OutLegs.Add(From + Direction * (Distance * Index / Steps));
		}
	}
}
