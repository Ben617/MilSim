#include "MilCover.h"

namespace MilSim::Cover
{
	bool Protects(const FMilCoverPoint& Point, const FVector& Threat, float MinDot)
	{
		const FVector ToThreat = ((Threat - Point.Location) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
		return !ToThreat.IsNearlyZero() && FVector::DotProduct(ToThreat, Point.ProtectDirection) >= MinDot;
	}

	float ExposureAgainst(const FMilCoverPoint& Point, const FVector& Shooter, float MinDot)
	{
		if (!Protects(Point, Shooter, MinDot))
		{
			return 1.f; // von der Flanke oder von hinten: der Koerper steht frei
		}
		if (Point.FireArc > 0.f)
		{
			const FVector ToShooter = ((Shooter - Point.Location) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
			const float Cos = FMath::Cos(FMath::DegreesToRadians(Point.FireArc));
			if (FVector::DotProduct(ToShooter, Point.ProtectDirection) < Cos)
			{
				return 0.f; // geschuetzt, aber ausserhalb der Oeffnung: die Wand deckt ganz
			}
		}
		return FMath::Clamp(Point.Exposure, 0.f, 1.f);
	}

	int32 ChooseCover(TConstArrayView<FMilCoverPoint> Points, TConstArrayView<int32> Candidates, TConstArrayView<uint8> Reserved,
		const FVector& UnitLocation, const FVector& Threat, float MaxDistance, const FMilCoverChoice& Choice)
	{
		int32 Best = INDEX_NONE;
		float BestScore = TNumericLimits<float>::Max();
		for (const int32 Index : Candidates)
		{
			if (!Points.IsValidIndex(Index) || (Reserved.IsValidIndex(Index) && Reserved[Index]))
			{
				continue;
			}
			const FMilCoverPoint& Point = Points[Index];
			const float Distance = static_cast<float>(FVector::Dist2D(Point.Location, UnitLocation));
			if (Distance > MaxDistance || !Protects(Point, Threat))
			{
				continue;
			}
			// Wegkosten statt Luftlinie (KA-M5): Vorher galt ein Punkt im 2. Obergeschoss des Nachbarhauses als
			// so erreichbar wie einer 10 m weiter auf der Strasse.
			float Score = Distance;
			const int32 FloorChange = FMath::Abs(Point.Floor - Choice.Floor);
			const bool bSameStructure = Point.StructureIndex != INDEX_NONE && Point.StructureIndex == Choice.StructureIndex;
			Score += FloorChange * FloorChangeCost;
			if (bSameStructure)
			{
				Score *= SameStructureFactor;
			}
			else if (Point.StructureIndex != INDEX_NONE && FloorChange > 0)
			{
				Score += FloorChangeCost; // fremdes Bauwerk erst betreten, dann die Treppe
			}
			// Hohe Deckung bevorzugt, reine Liegedeckung zuletzt
			Score *= Point.Height == EMilCoverHeight::High ? 0.8f : Point.Height == EMilCoverHeight::Low ? 1.f : 1.2f;
			// Guete der Deckung: wer dort fast frei steht, ist teurer als ein gedeckter Platz
			Score *= 0.8f + 0.4f * FMath::Clamp(Point.Exposure, 0.f, 1.f);
			// Wo niemand wirken kann (Innenraum, Keller), ist die beste Deckung die schlechteste Stellung:
			// ohne dieses Gegengewicht liefe der ganze Verband in den Keller, weil er dort nichts abbekommt.
			// Nur wenn Steilfeuer liegt, ist genau das richtig.
			if (Point.Exposure <= 0.05f && !Choice.bIndirectFire)
			{
				Score *= 2.5f;
			}
			if (Choice.bAttacking && Point.Floor > Choice.Floor && Point.FireArc > 0.f)
			{
				Score *= 0.7f; // im Angriff ist die erhoehte Stellung mit Schussfeld wert, die Treppe zu steigen
			}
			if (Choice.bIndirectFire)
			{
				// Steilfeuer: nach unten und nach innen. Die Strafe ist ein Zuschlag in Wegkosten, kein Faktor -
				// sonst bleibt der Soldat im Obergeschoss, nur weil die naechste Deckung dort einen Meter weit
				// weg ist (Faktoren wirken auf kurze Wege kaum).
				Score += FMath::Max(0, Point.Floor) * IndirectFloorPenalty;
				Score += Point.Exposure > 0.05f ? IndirectOpenPenalty : 0.f;
				Score *= Point.Exposure <= 0.05f ? 0.5f : 1.f;	// Keller und Innenraum
			}
			if (Score < BestScore || (Score == BestScore && Index < Best))
			{
				Best = Index;
				BestScore = Score;
			}
		}
		return Best;
	}

	float PositionValue(const FMilCoverPoint& Point, const FVector& Threat)
	{
		// Drei Anteile: Deckung gegen die Bedrohung, Wirkung in ihre Richtung, Erhoehung.
		// Platzhaltergewichte (KA-M5); in KA-M6 kommen sie in ein Data Asset.
		constexpr float CoverWeight = 0.45f;
		constexpr float FireWeight = 0.35f;
		constexpr float ElevationWeight = 0.20f;
		constexpr float FullElevationFloor = 3.f;	// ab dem 3. Geschoss zaehlt die Erhoehung voll
		const float Exposed = ExposureAgainst(Point, Threat);
		const float Cover = 1.f - Exposed;
		// Wer ganz gedeckt ist, wirkt auch nicht: Schussfeld zaehlt nur, wo etwas frei bleibt
		const float Fire = Exposed > 0.f && Exposed < 1.f ? 1.f : 0.f;
		const float Elevation = FMath::Clamp(Point.Floor / FullElevationFloor, 0.f, 1.f);
		return FMath::Clamp(CoverWeight * Cover + FireWeight * Fire + ElevationWeight * Elevation, 0.f, 1.f);
	}
}

float FMilThreatMap::BandFactor(int32 SourceMinusOwn)
{
	if (SourceMinusOwn == 0)
	{
		return 1.f;
	}
	if (SourceMinusOwn > 0)	// Gegner hoeher: wirkt nach unten weit
	{
		return SourceMinusOwn <= 2 ? 0.8f : SourceMinusOwn <= 4 ? 0.6f : SourceMinusOwn <= ReachAbove ? 0.4f : 0.f;
	}
	return SourceMinusOwn == -1 ? 0.5f : SourceMinusOwn >= -ReachBelow ? 0.25f : 0.f;
}

FIntVector FMilThreatMap::CellOf(const FVector& Location) const
{
	return FIntVector(FMath::FloorToInt32(Location.X / CellSize), FMath::FloorToInt32(Location.Y / CellSize), BandOf(Location.Z));
}

FVector FMilThreatMap::CellCenter(const FIntVector& Cell) const
{
	return FVector((Cell.X + 0.5f) * CellSize, (Cell.Y + 0.5f) * CellSize, (Cell.Z + 0.5f) * BandHeight);
}

void FMilThreatMap::Add(const FVector& Location, float Amount)
{
	Cells.FindOrAdd(CellOf(Location)) += Amount;
}

void FMilThreatMap::Decay(float DecayPerSecond, float DeltaSeconds)
{
	const float Amount = DecayPerSecond * DeltaSeconds;
	for (auto It = Cells.CreateIterator(); It; ++It)
	{
		It.Value() -= Amount;
		if (It.Value() <= 0.f)
		{
			It.RemoveCurrent();
		}
	}
}

float FMilThreatMap::Sample(const FVector& Location) const
{
	// Eigenes Band voll, hoehere Baender weit, tiefere wenig: Feuer vom Dach wirkt auf die Strasse (KA-M4)
	const FIntVector Cell = CellOf(Location);
	float Sum = 0.f;
	for (int32 d = -ReachBelow; d <= ReachAbove; ++d)
	{
		if (const float* Value = Cells.Find(FIntVector(Cell.X, Cell.Y, Cell.Z + d)))
		{
			Sum += *Value * BandFactor(d);
		}
	}
	return Sum;
}

bool FMilThreatMap::ThreatCenter(const FVector& From, float Radius, FVector& OutCenter) const
{
	// Deterministisch: Zellen sortiert durchlaufen (TMap-Reihenfolge haengt von der Einfuegereihenfolge ab)
	TArray<FIntVector> Keys;
	Cells.GetKeys(Keys);
	Keys.Sort([](const FIntVector& A, const FIntVector& B)
		{ return A.X != B.X ? A.X < B.X : A.Y != B.Y ? A.Y < B.Y : A.Z < B.Z; });
	const int32 OwnBand = BandOf(static_cast<float>(From.Z));
	FVector Sum = FVector::ZeroVector;
	double Weight = 0.0;
	for (const FIntVector& Key : Keys)
	{
		const FVector Center = CellCenter(Key);
		const float Band = BandFactor(Key.Z - OwnBand);
		if (Band > 0.f && FVector::DistSquared2D(Center, From) <= FMath::Square(static_cast<double>(Radius)))
		{
			const float Value = Cells.FindChecked(Key) * Band;
			Sum += Center * Value;
			Weight += Value;
		}
	}
	if (Weight <= 0.0)
	{
		return false;
	}
	OutCenter = Sum / Weight;
	return true;
}
