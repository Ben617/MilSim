#include "MilVehicleMath.h"

namespace MilSim::VehicleMath
{
	float IntersectRay(const FVector& Origin, const FVector& Direction, float MaxDistance,
		const FVector& BaseLocation, float Yaw, const FVector& Dimensions)
	{
		// In lokale Koordinaten drehen (um Z), Quader zentriert: X +-L/2, Y +-B/2, Z 0..H
		const FRotator Inverse(0.f, -Yaw, 0.f);
		const FVector LocalOrigin = Inverse.RotateVector(Origin - BaseLocation);
		const FVector LocalDir = Inverse.RotateVector(Direction);
		const FVector Min(-Dimensions.X * 0.5f, -Dimensions.Y * 0.5f, 0.f);
		const FVector Max(Dimensions.X * 0.5f, Dimensions.Y * 0.5f, Dimensions.Z);

		double TEnter = 0.0;
		double TExit = MaxDistance;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			const double O = LocalOrigin[Axis];
			const double D = LocalDir[Axis];
			if (FMath::Abs(D) < UE_SMALL_NUMBER)
			{
				if (O < Min[Axis] || O > Max[Axis])
				{
					return -1.f;
				}
				continue;
			}
			double T1 = (Min[Axis] - O) / D;
			double T2 = (Max[Axis] - O) / D;
			if (T1 > T2)
			{
				Swap(T1, T2);
			}
			TEnter = FMath::Max(TEnter, T1);
			TExit = FMath::Min(TExit, T2);
			if (TEnter > TExit)
			{
				return -1.f;
			}
		}
		return static_cast<float>(TEnter);
	}

	FVector LocalToWorld(const FVector& BaseLocation, float Yaw, const FVector2D& LocalOffset)
	{
		return BaseLocation + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(LocalOffset.X, LocalOffset.Y, 0.f));
	}
}
