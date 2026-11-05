#include "MilStrategy.h"

const FPrimaryAssetType UMilStrategyDefinition::PrimaryAssetType(TEXT("MilStrategyDefinition"));

FPrimaryAssetId UMilStrategyDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

FVector2D FMilStrategyArea::Forward() const
{
	const float Rad = FMath::DegreesToRadians(FacingYaw);
	return FVector2D(FMath::Cos(Rad), FMath::Sin(Rad));
}

FVector2D FMilStrategyArea::Right() const
{
	const FVector2D F = Forward();
	return FVector2D(-F.Y, F.X);	// UE: Y zeigt nach rechts, X nach vorn
}

EMilStrategyTask FMilStrategyPlan::TaskOf(FMilOrgId Org) const
{
	const FMilStrategyAssignment* Found = Assignments.FindByPredicate(
		[Org](const FMilStrategyAssignment& A) { return A.Org == Org; });
	return Found ? Found->Task : EMilStrategyTask::None;
}

int32 FMilStrategyPlan::LaneOf(FMilOrgId Org) const
{
	const FMilStrategyAssignment* Found = Assignments.FindByPredicate(
		[Org](const FMilStrategyAssignment& A) { return A.Org == Org; });
	return Found ? Found->Lane : INDEX_NONE;
}

namespace MilSim::Strategy
{
	FMilStrategyValues ValuesOf(const UMilStrategyDefinition* Definition)
	{
		FMilStrategyValues V;
		if (!Definition)
		{
			return V;
		}
		V.Role = Definition->Role;
		V.MainEffortFraction = Definition->MainEffortFraction;
		V.MainEffortSide = Definition->MainEffortSide;
		V.Lanes = Definition->Lanes;
		V.ReserveFraction = Definition->ReserveFraction;
		V.Echelons = Definition->Echelons;
		V.ScreenFraction = Definition->ScreenFraction;
		V.Pace = Definition->Pace;
		V.bPreparationFire = Definition->bPreparationFire;
		V.PhaseLines = Definition->PhaseLines;
		V.EnvelopmentFraction = Definition->EnvelopmentFraction;
		V.StalledSeconds = Definition->StalledSeconds;
		V.StalledLossFraction = Definition->StalledLossFraction;
		V.AbandonStrengthRatio = Definition->AbandonStrengthRatio;
		V.MinimumSeconds = Definition->MinimumSeconds;
		V.bCanAbandon = Definition->bCanAbandon;
		V.bCanCounterAttack = Definition->bCanCounterAttack;
		return V;
	}

	float PaceFactor(EMilStrategyPace Pace)
	{
		switch (Pace)
		{
		case EMilStrategyPace::Careful: return 0.75f;
		case EMilStrategyPace::Fast:    return 1.25f;
		default:                        return 1.f;
		}
	}

	// Welcher Streifen ist der Schwerpunkt? `WeakestGap` kennt die Feindlage hier nicht und faellt auf die
	// Mitte zurueck; die Verlagerung nach Widerstand macht erst ST-M5 mit der Lagebeurteilung.
	static int32 MainEffortIndex(EMilMainEffortSide Side, int32 Lanes)
	{
		switch (Side)
		{
		case EMilMainEffortSide::Left:  return 0;
		case EMilMainEffortSide::Right: return Lanes - 1;
		default:                        return Lanes / 2;
		}
	}

	FMilStrategyPlan MakePlan(const FMilStrategyValues& Values, const FMilStrategyArea& Own, const FVector2D& EnemyCenter)
	{
		FMilStrategyPlan Plan;
		Plan.Role = Values.Role;
		Plan.Values = Values;

		const int32 LaneCount = FMath::Clamp(Values.Lanes, 1, 6);
		const int32 Echelons = FMath::Clamp(Values.Echelons, 1, 3);
		const FVector2D Forward = Own.Forward();
		const FVector2D Right = Own.Right();
		// Breite des Raumes quer zur Front, Tiefe in Frontrichtung
		const float HalfWidth = FMath::Abs(Own.HalfExtent.X * Right.X) + FMath::Abs(Own.HalfExtent.Y * Right.Y);
		const float HalfDepth = FMath::Abs(Own.HalfExtent.X * Forward.X) + FMath::Abs(Own.HalfExtent.Y * Forward.Y);
		const float LaneWidth = 2.f * HalfWidth / LaneCount;

		// Ziel: beim Angriff der Raum des Gegners, bei der Verteidigung die eigene vordere Linie
		const FVector2D Front = Own.Center + Forward * HalfDepth;
		Plan.Objective = Values.Role == EMilStrategyRole::Attack ? EnemyCenter : Front;
		Plan.ObjectiveRadius = FMath::Max(5000.f, 0.3f * HalfWidth);

		// Kraefteanteile: Reserve und Sicherung zuerst, der Rest auf die Streifen. Der Hauptstoss bekommt
		// `MainEffortFraction` des Restes, die uebrigen teilen sich den Rest gleichmaessig.
		const float Reserve = FMath::Clamp(Values.ReserveFraction, 0.f, 0.6f);
		const float Screen = FMath::Clamp(Values.ScreenFraction, 0.f, 0.5f);
		const float ForLanes = FMath::Max(0.f, 1.f - Reserve - Screen);
		const int32 Main = MainEffortIndex(Values.MainEffortSide, LaneCount);
		const float MainShare = LaneCount > 1 ? FMath::Clamp(Values.MainEffortFraction, 0.2f, 1.f) : 1.f;

		Plan.Lanes.Reserve(LaneCount * Echelons + (Screen > 0.f ? 1 : 0));
		for (int32 e = 0; e < Echelons; ++e)
		{
			// Staffeln liegen hintereinander: die hintere beginnt eine Raumtiefe weiter hinten
			const float Back = e * FMath::Max(10000.f, 0.5f * HalfDepth);
			for (int32 i = 0; i < LaneCount; ++i)
			{
				FMilStrategyLane Lane;
				// Mitte des Teilstreifens, von links (-HalfWidth) nach rechts
				const float Offset = -HalfWidth + (i + 0.5f) * LaneWidth;
				Lane.Start = Own.Center + Right * Offset - Forward * Back;
				Lane.Width = LaneWidth;
				Lane.Echelon = e;
				Lane.Task = i == Main ? EMilStrategyTask::MainEffort : EMilStrategyTask::Fixing;
				if (Values.Role == EMilStrategyRole::Attack)
				{
					// Angriff: Achse auf das Ziel. Der Hauptstoss weicht bei Umfassung erst seitlich aus.
					Lane.End = Plan.Objective + Right * (Offset * 0.3f);
					if (Lane.Task == EMilStrategyTask::MainEffort && Values.EnvelopmentFraction > 0.01f)
					{
						const float SideSign = Main >= LaneCount - Main - 1 ? 1.f : -1.f;
						const float Reach = Values.EnvelopmentFraction * 2.f * HalfWidth;
						Lane.Waypoint = Own.Center + Right * (Offset + SideSign * Reach) + Forward * (0.5f * HalfDepth);
						Lane.bHasWaypoint = true;
					}
				}
				else
				{
					// Verteidigung: der Streifen reicht von der eigenen Stellung nach vorn, das Ende ist die
					// zu haltende Linie (Blickrichtung zum Gegner).
					Lane.End = Front + Right * Offset - Forward * Back;
				}
				// Anteile nur in der vorderen Staffel verteilen; hintere Staffeln zaehlen als Reserve der Tiefe
				if (e == 0)
				{
					const float Rest = LaneCount > 1 ? (ForLanes * (1.f - MainShare)) / (LaneCount - 1) : 0.f;
					Lane.ForceFraction = (i == Main ? ForLanes * MainShare : Rest) / Echelons;
				}
				else
				{
					Lane.ForceFraction = 0.f;
				}
				Plan.Lanes.Add(Lane);
				if (e == 0 && i == Main)
				{
					Plan.MainEffortLane = Plan.Lanes.Num() - 1;
				}
			}
		}
		// Bei mehreren Staffeln wird der Anteil der vorderen auf die hinteren verteilt (gleiche Breite)
		if (Echelons > 1)
		{
			for (int32 e = 1; e < Echelons; ++e)
			{
				for (int32 i = 0; i < LaneCount; ++i)
				{
					Plan.Lanes[e * LaneCount + i].ForceFraction = Plan.Lanes[i].ForceFraction;
				}
			}
		}

		// Sicherung: ein eigener Streifen vor der Front, ueber die ganze Breite
		if (Screen > 0.f)
		{
			FMilStrategyLane Guard;
			Guard.Task = EMilStrategyTask::Screen;
			Guard.Width = 2.f * HalfWidth;
			Guard.ForceFraction = Screen;
			const float Ahead = Values.Role == EMilStrategyRole::Attack ? 0.3f : 1.0f;
			Guard.Start = Own.Center + Forward * HalfDepth;
			Guard.End = Own.Center + Forward * HalfDepth + (Plan.Objective - Own.Center).GetSafeNormal() * (Ahead * HalfDepth);
			Plan.Lanes.Add(Guard);
		}

		// Phasenlinien quer zur Richtung, zwischen Front und Ziel verteilt (nur beim Angriff sinnvoll)
		const int32 PhaseCount = Values.Role == EMilStrategyRole::Attack ? FMath::Clamp(Values.PhaseLines, 0, 4) : 0;
		const FVector2D ToObjective = Plan.Objective - Front;
		for (int32 p = 0; p < PhaseCount; ++p)
		{
			const float Along = static_cast<float>(p + 1) / static_cast<float>(PhaseCount + 1);
			const FVector2D On = Front + ToObjective * Along;
			Plan.PhaseLinePoints.Add(On - Right * HalfWidth);
			Plan.PhaseLinePoints.Add(On + Right * HalfWidth);
		}

		// Reserveraum: hinter der Mitte des eigenen Raumes
		Plan.ReserveArea = Own.Center - Forward * (0.7f * HalfDepth);
		Plan.ReserveRadius = FMath::Max(5000.f, 0.25f * HalfWidth);
		return Plan;
	}

	void AssignOrgs(FMilStrategyPlan& Plan, TConstArrayView<FMilOrgId> Orgs, TConstArrayView<float> Strengths)
	{
		Plan.Assignments.Reset();
		if (Orgs.IsEmpty() || Plan.Lanes.IsEmpty())
		{
			return;
		}
		// Staerkste zuerst; bei gleicher Staerke entscheidet die Id (deterministisch)
		TArray<int32> Order;
		Order.Reserve(Orgs.Num());
		for (int32 i = 0; i < Orgs.Num(); ++i)
		{
			Order.Add(i);
		}
		Order.Sort([&](int32 A, int32 B)
		{
			const float SA = Strengths.IsValidIndex(A) ? Strengths[A] : 0.f;
			const float SB = Strengths.IsValidIndex(B) ? Strengths[B] : 0.f;
			return FMath::IsNearlyEqual(SA, SB) ? Orgs[A] < Orgs[B] : SA > SB;
		});

		// Soll je Streifen aus dem Kraefteanteil, mindestens ein Verband je Streifen mit Anteil > 0
		const int32 Count = Orgs.Num();
		TArray<int32> Quota;
		Quota.SetNumZeroed(Plan.Lanes.Num());
		int32 Planned = 0;
		for (int32 l = 0; l < Plan.Lanes.Num(); ++l)
		{
			if (Plan.Lanes[l].ForceFraction <= 0.f)
			{
				continue;
			}
			Quota[l] = FMath::Max(1, FMath::RoundToInt(Plan.Lanes[l].ForceFraction * Count));
			Planned += Quota[l];
		}
		// Mehr verplant als vorhanden: von hinten kuerzen, der Hauptstoss behaelt seine Verbaende
		for (int32 l = Plan.Lanes.Num() - 1; l >= 0 && Planned > Count; --l)
		{
			if (l == Plan.MainEffortLane || Quota[l] <= 0)
			{
				continue;
			}
			const int32 Take = FMath::Min(Quota[l] - 1, Planned - Count);
			Quota[l] -= Take;
			Planned -= Take;
		}

		// Reihenfolge der Streifen: Hauptstoss, dann Fesseln, dann Sicherung
		TArray<int32> LaneOrder;
		for (const EMilStrategyTask Task : { EMilStrategyTask::MainEffort, EMilStrategyTask::Fixing, EMilStrategyTask::Screen })
		{
			for (int32 l = 0; l < Plan.Lanes.Num(); ++l)
			{
				if (Plan.Lanes[l].Task == Task && Quota[l] > 0)
				{
					LaneOrder.Add(l);
				}
			}
		}

		int32 Next = 0;
		for (const int32 Lane : LaneOrder)
		{
			for (int32 n = 0; n < Quota[Lane] && Next < Count; ++n, ++Next)
			{
				FMilStrategyAssignment A;
				A.Org = Orgs[Order[Next]];
				A.Lane = Lane;
				A.Task = Plan.Lanes[Lane].Task;
				Plan.Assignments.Add(A);
			}
		}
		// Rest ist Reserve
		for (; Next < Count; ++Next)
		{
			FMilStrategyAssignment A;
			A.Org = Orgs[Order[Next]];
			A.Lane = INDEX_NONE;
			A.Task = EMilStrategyTask::Reserve;
			Plan.Assignments.Add(A);
		}
	}
}
