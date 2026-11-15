#include "MilPreparedPositions.h"
#include "MilStructure.h"

namespace MilSim::Prepared
{
	FCounts CountsFor(int32 Level)
	{
		FCounts Counts;
		switch (FMath::Clamp(Level, 0, 3))
		{
		case 1: Counts.TrenchLengthCm = 4000.f; Counts.FightPositions = 2; Counts.Dugouts = 0; break;
		case 2: Counts.TrenchLengthCm = 7000.f; Counts.FightPositions = 4; Counts.Dugouts = 1; break;
		case 3: Counts.TrenchLengthCm = 10000.f; Counts.FightPositions = 6; Counts.Dugouts = 2; Counts.bObstacle = true; break;
		default: break;
		}
		return Counts;
	}

	void Generate(const FVector2D& Center, const FVector2D& HalfExtent, float FacingYaw, int32 Level, int32 Seed, int32 Side,
		const FKit& Kit, TArray<FMilWorldFortification>& Out)
	{
		const FCounts Counts = CountsFor(Level);
		if (Counts.TrenchLengthCm <= 0.f)
		{
			return;
		}
		FRandomStream Random(Seed * 7919 + Side * 104729 + Level);
		const FVector2D Forward = FVector2D(1.0, 0.0).GetRotated(FacingYaw);
		const FVector2D Across = FVector2D(0.0, 1.0).GetRotated(FacingYaw);
		// Laenge: nicht breiter als der Raum (mit Rand); Lage: vorderes Drittel des Raums
		const double Length = FMath::Min<double>(Counts.TrenchLengthCm, FMath::Max(2.0 * HalfExtent.Y - 2000.0, 2000.0));
		const double Ahead = FMath::Clamp(HalfExtent.X * 0.55, 0.0, FMath::Max(HalfExtent.X - 4000.0, 0.0));
		const FVector2D LineCentre = Center + Forward * Ahead + Across * Random.FRandRange(-500.f, 500.f);
		auto Jitter = [&Random](double Range) { return static_cast<double>(Random.FRandRange(-Range, Range)); };
		auto Add = [&Out, Side](UMilStructureDefinition* Definition, TArray<FVector2D> Points, float Yaw)
		{
			if (!Definition)
			{
				return;
			}
			FMilWorldFortification& Entry = Out.AddDefaulted_GetRef();
			Entry.Definition = Definition;
			Entry.Points = MoveTemp(Points);
			Entry.Yaw = Yaw;
			Entry.Side = Side;
		};
		// Graben: drei Punkte, die Mitte etwas vor- oder zurueckgesetzt (kein Lineal im Gelaende)
		Add(Kit.Trench, { LineCentre - Across * (Length * 0.5), LineCentre + Forward * Jitter(300.0), LineCentre + Across * (Length * 0.5) }, 0.f);
		// Kampfstaende vor dem Graben, gleichmaessig (Raender ausgespart)
		for (int32 k = 0; k < Counts.FightPositions; ++k)
		{
			const double T = (k + 0.5) / Counts.FightPositions - 0.5;
			const FVector2D At = LineCentre + Across * (T * Length + Jitter(150.0)) + Forward * (500.0 + Jitter(100.0));
			Add(Kit.FightPosition, { At }, FacingYaw);
		}
		// Unterstaende dahinter
		for (int32 k = 0; k < Counts.Dugouts; ++k)
		{
			const double T = Counts.Dugouts == 1 ? 0.0 : (k == 0 ? -0.25 : 0.25);
			const FVector2D At = LineCentre + Across * (T * Length + Jitter(200.0)) - Forward * (2500.0 + Jitter(200.0));
			Add(Kit.Dugout, { At }, FacingYaw);
		}
		// Sperre vor der Linie
		if (Counts.bObstacle)
		{
			const FVector2D ObstacleCentre = LineCentre + Forward * (3000.0 + Jitter(300.0));
			Add(Kit.Obstacle, { ObstacleCentre - Across * (Length * 0.5), ObstacleCentre + Across * (Length * 0.5) }, 0.f);
		}
	}
}
