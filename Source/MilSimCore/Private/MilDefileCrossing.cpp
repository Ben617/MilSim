#include "MilDefileCrossing.h"

namespace MilSim::Formation
{
	FDefile FDefile::FromCrossing(const FVector& Center, float YawDegrees, const FVector2D& HalfExtent, const FVector& TravelDirection)
	{
		FDefile Result;
		FVector Axis = FRotator(0.f, YawDegrees, 0.f).Vector().GetSafeNormal2D();
		if (FVector::DotProduct(Axis, TravelDirection) < 0.0)
		{
			Axis = -Axis;
		}
		Result.Direction = Axis;
		Result.Entry = Center - Axis * HalfExtent.X;
		Result.Exit = Center + Axis * HalfExtent.X;
		Result.Width = 2.f * HalfExtent.Y;
		return Result;
	}

	FDefilePlan PlanDefileCrossing(TConstArrayView<FVector> Positions, const FDefile& Defile, float Spacing, float FileSpacing)
	{
		FDefilePlan Plan;
		Plan.Spacing = FMath::Max(Spacing, 50.f);
		Plan.Files = FMath::Clamp(FMath::FloorToInt(Defile.Width / FMath::Max(FileSpacing, 50.f)), 1, Defile::MaxFiles);
		// Die Reihen passen in die Breite (eine Reihe: auf der Mittellinie)
		Plan.FileSpacing = Plan.Files > 1 ? FMath::Min(FileSpacing, Defile.Width / Plan.Files) : 0.f;
		Plan.Order.Reserve(Positions.Num());
		for (int32 i = 0; i < Positions.Num(); ++i)
		{
			Plan.Order.Add(i);
		}
		const FVector Side(-Defile.Direction.Y, Defile.Direction.X, 0.f);
		Plan.Order.Sort([&Positions, &Defile, &Side](int32 A, int32 B)
		{
			const float DA = Defile.DistanceBeforeEntry(Positions[A]);
			const float DB = Defile.DistanceBeforeEntry(Positions[B]);
			if (!FMath::IsNearlyEqual(DA, DB, 1.f))
			{
				return DA < DB;
			}
			const double LA = FMath::Abs(FVector::DotProduct(Positions[A] - Defile.Entry, Side));
			const double LB = FMath::Abs(FVector::DotProduct(Positions[B] - Defile.Entry, Side));
			if (!FMath::IsNearlyEqual(LA, LB, 1.0))
			{
				return LA < LB;
			}
			return A < B;
		});
		Plan.QueueOf.SetNumUninitialized(Positions.Num());
		for (int32 q = 0; q < Plan.Order.Num(); ++q)
		{
			Plan.QueueOf[Plan.Order[q]] = q;
		}
		return Plan;
	}

	FVector2D DefileOffset(const FDefilePlan& Plan, int32 Queue)
	{
		const int32 Files = FMath::Max(Plan.Files, 1);
		const int32 Row = Queue / Files + 1;
		const int32 File = Queue % Files;
		return FVector2D(-Row * Plan.Spacing, (File - 0.5f * (Files - 1)) * Plan.FileSpacing);
	}

	FVector FunnelToDefile(const FDefile& Defile, const FVector& TrailSlot, float Lateral)
	{
		const float Before = Defile.DistanceBeforeEntry(TrailSlot);
		if (Before >= Defile::FunnelDistance || Defile.HasPassed(TrailSlot, 0.f))
		{
			return TrailSlot;
		}
		const FVector Side(-Defile.Direction.Y, Defile.Direction.X, 0.f);
		const float MaxLateral = FMath::Max(0.5f * Defile.Width - Defile::EdgeMargin, 0.f);
		const float Target = FMath::Clamp(Lateral, -MaxLateral, MaxLateral);
		const float Current = static_cast<float>(FVector::DotProduct(TrailSlot - Defile.Entry, Side));
		const float Blend = FMath::Clamp(Before / Defile::FunnelDistance, 0.f, 1.f);	// 0 an der Einfahrt, 1 am Beginn des Trichters
		const FVector OnAxis = Defile.Entry - Defile.Direction * Before;
		FVector Result = OnAxis + Side * FMath::Lerp(Target, Current, Blend);
		Result.Z = TrailSlot.Z;
		return Result;
	}

	float DefileTimeoutSeconds(const FDefilePlan& Plan, const FDefile& Defile)
	{
		const float Distance = (Plan.Rows() + 1) * Plan.Spacing + Defile.Length() + 2.f * Defile::LookAhead;
		return Distance / Defile::WalkSpeed + Defile::ExtraSeconds;
	}
}
