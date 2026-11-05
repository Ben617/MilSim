#include "MilRoomFire.h"

#include "MilBuildingLayout.h"

namespace MilSim::RoomFire
{
	void Step(const FMilBuildingLayout& Layout, const FMilRoomFireParams& Params, float Flammability,
		const FVector2D& WindDirection, float WindStrength, float StepSeconds, FRandomStream& Random,
		TArray<float>& Fire, TArray<float>& Smoke)
	{
		const int32 Num = Layout.Rooms.Num();
		if (Num <= 0 || StepSeconds <= 0.f)
		{
			return;
		}
		if (Fire.Num() != Num) { Fire.SetNumZeroed(Num); }
		if (Smoke.Num() != Num) { Smoke.SetNumZeroed(Num); }
		// Entscheidungen auf dem Stand vor dem Schritt, damit die Reihenfolge der Raeume nichts aendert
		const TArray<float> Previous = Fire;
		const float Burnable = FMath::Clamp(Flammability, 0.f, 1.f);
		const float Strength = FMath::Clamp(WindStrength, 0.f, 1.f);
		TArray<int32> Neighbors;
		for (int32 r = 0; r < Num; ++r)
		{
			if (Previous[r] <= 0.f)
			{
				continue;
			}
			Fire[r] = FMath::Min(1.f, Fire[r] + Params.GrowthPerSecond * FMath::Max(0.2f, Burnable) * StepSeconds);
			Smoke[r] = FMath::Min(1.f, Smoke[r] + Params.SmokePerSecond * Previous[r] * StepSeconds);
			if (Burnable <= 0.f)
			{
				continue; // Betonbau: es brennt, wo es angefangen hat, greift aber nicht weiter
			}
			Layout.GetNeighbors(r, Neighbors);
			for (const int32 n : Neighbors)
			{
				if (n == INDEX_NONE || !Previous.IsValidIndex(n) || Previous[n] > 0.f)
				{
					continue;
				}
				float Factor = 1.f;
				const int32 FloorDelta = Layout.Rooms[n].Floor - Layout.Rooms[r].Floor;
				if (FloorDelta > 0)
				{
					Factor *= Params.StairUpFactor;
				}
				else if (FloorDelta < 0)
				{
					Factor *= Params.StairDownFactor;
				}
				else if (!WindDirection.IsNearlyZero())
				{
					// Zug durch Tueren und Fenster: in Windrichtung greift das Feuer schneller ueber
					const FVector2D Towards = (Layout.Rooms[n].Center() - Layout.Rooms[r].Center()).GetSafeNormal();
					Factor *= 1.f + Params.WindFactor * Strength
						* FMath::Max(0.f, static_cast<float>(FVector2D::DotProduct(Towards, WindDirection)));
				}
				const float Chance = Params.SpreadChancePerSecond * Previous[r] * Burnable * Factor * StepSeconds;
				if (Random.FRand() < Chance)
				{
					Fire[n] = FMath::Max(Fire[n], 0.05f);
				}
			}
		}
		// Rauch steigt im Treppenhaus auf (nach unten zieht er nicht)
		for (const FMilBuildingStair& Stair : Layout.Stairs)
		{
			if (!Smoke.IsValidIndex(Stair.LowerRoom) || !Smoke.IsValidIndex(Stair.UpperRoom))
			{
				continue; // UpperRoom == INDEX_NONE: Aufgang aufs Dach
			}
			const float Difference = Smoke[Stair.LowerRoom] - Smoke[Stair.UpperRoom];
			if (Difference > 0.f)
			{
				Smoke[Stair.UpperRoom] = FMath::Min(1.f, Smoke[Stair.UpperRoom] + Difference * Params.StairSmokeRise * StepSeconds);
			}
		}
		// Rauch zieht ab, wo es nicht (mehr) brennt
		for (int32 r = 0; r < Num; ++r)
		{
			if (Fire[r] <= 0.f)
			{
				Smoke[r] = FMath::Max(0.f, Smoke[r] - Params.SmokeFadePerSecond * StepSeconds);
			}
		}
	}

	bool IsRoomUsable(const FMilRoomFireParams& Params, TConstArrayView<float> Fire, TConstArrayView<float> Smoke, int32 Room)
	{
		if (Fire.IsValidIndex(Room) && Fire[Room] >= Params.BlockedFire)
		{
			return false;
		}
		return !(Smoke.IsValidIndex(Room) && Smoke[Room] >= Params.BlockedSmoke);
	}

	float Intensity(TConstArrayView<float> Fire)
	{
		if (Fire.IsEmpty())
		{
			return 0.f;
		}
		float Sum = 0.f;
		for (const float Value : Fire)
		{
			Sum += Value;
		}
		return Sum / Fire.Num();
	}

	int32 BurningRooms(TConstArrayView<float> Fire)
	{
		int32 Count = 0;
		for (const float Value : Fire)
		{
			Count += Value > 0.f ? 1 : 0;
		}
		return Count;
	}

	int32 HottestRoom(TConstArrayView<float> Fire)
	{
		int32 Best = INDEX_NONE;
		float Most = 0.f;
		for (int32 r = 0; r < Fire.Num(); ++r)
		{
			if (Fire[r] > Most)
			{
				Most = Fire[r];
				Best = r;
			}
		}
		return Best;
	}
}
