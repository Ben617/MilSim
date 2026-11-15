#include "MilLineSimplify.h"

namespace MilSim::Line
{
	namespace
	{
		double DistanceToSegment(const FVector2D& P, const FVector2D& A, const FVector2D& B)
		{
			const FVector2D AB = B - A;
			const double Length2 = AB.SizeSquared();
			const double T = Length2 > 1e-6 ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / Length2, 0.0, 1.0) : 0.0;
			return FVector2D::Distance(P, A + AB * T);
		}

		void Rdp(const TArray<FVector2D>& In, int32 First, int32 Last, double Tolerance, TArray<bool>& Keep)
		{
			if (Last <= First + 1)
			{
				return;
			}
			double Worst = -1.0;
			int32 Index = INDEX_NONE;
			for (int32 i = First + 1; i < Last; ++i)
			{
				const double D = DistanceToSegment(In[i], In[First], In[Last]);
				if (D > Worst)
				{
					Worst = D;
					Index = i;
				}
			}
			if (Worst > Tolerance && Index != INDEX_NONE)
			{
				Keep[Index] = true;
				Rdp(In, First, Index, Tolerance, Keep);
				Rdp(In, Index, Last, Tolerance, Keep);
			}
		}
	}

	void Simplify(TArray<FVector2D>& Points, double Tolerance, double MinEdge, double MaxTurnDegrees)
	{
		// Doppelte Punkte
		TArray<FVector2D> P;
		for (const FVector2D& Point : Points)
		{
			if (P.IsEmpty() || FVector2D::DistSquared(P.Last(), Point) > 1.0)
			{
				P.Add(Point);
			}
		}
		if (P.Num() <= 2)
		{
			Points = P;
			return;
		}
		// 1. Ramer-Douglas-Peucker
		TArray<bool> Keep;
		Keep.Init(false, P.Num());
		Keep[0] = Keep.Last() = true;
		Rdp(P, 0, P.Num() - 1, FMath::Max(Tolerance, 0.0), Keep);
		TArray<FVector2D> R;
		for (int32 i = 0; i < P.Num(); ++i)
		{
			if (Keep[i])
			{
				R.Add(P[i]);
			}
		}
		// 2./3. Zu kurze Strecken und spitze Knicke, bis nichts mehr wegfaellt
		const double CosMax = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(MaxTurnDegrees, 0.0, 179.0)));
		for (bool bChanged = true; bChanged && R.Num() > 2;)
		{
			bChanged = false;
			for (int32 i = 1; i + 1 < R.Num(); ++i)
			{
				const FVector2D In = R[i] - R[i - 1];
				const FVector2D Out = R[i + 1] - R[i];
				const bool bShort = In.Size() < MinEdge || (i + 2 == R.Num() && Out.Size() < MinEdge);
				// Richtungswechsel: Winkel zwischen den Strecken groesser als MaxTurn (cos kleiner)
				const double Cos = FVector2D::DotProduct(In.GetSafeNormal(), Out.GetSafeNormal());
				if (bShort || Cos < CosMax)
				{
					R.RemoveAt(i);
					bChanged = true;
					break;
				}
			}
		}
		Points = R;
	}

	void Simplify(TArray<FVector>& Points, double Tolerance, double MinEdge, double MaxTurnDegrees)
	{
		TArray<FVector2D> Flat;
		for (const FVector& Point : Points)
		{
			Flat.Add(FVector2D(Point));
		}
		Simplify(Flat, Tolerance, MinEdge, MaxTurnDegrees);
		// Hoehe vom naechsten urspruenglichen Punkt uebernehmen
		TArray<FVector> Out;
		for (const FVector2D& Point : Flat)
		{
			const FVector* Best = nullptr;
			for (const FVector& Original : Points)
			{
				if (!Best || FVector2D::DistSquared(FVector2D(Original), Point) < FVector2D::DistSquared(FVector2D(*Best), Point))
				{
					Best = &Original;
				}
			}
			Out.Add(FVector(Point, Best ? Best->Z : 0.0));
		}
		Points = Out;
	}

	int32 FrontSide(TConstArrayView<FVector2D> Points, const FVector2D& From, bool bFlip)
	{
		double Away = 0.0;
		for (int32 i = 0; i + 1 < Points.Num(); ++i)
		{
			const FVector2D Along = Points[i + 1] - Points[i];
			const FVector2D Left(-Along.Y, Along.X);	// +90 Grad: links der Zeichnung (wie Yaw + 90)
			const FVector2D Mid = (Points[i] + Points[i + 1]) * 0.5;
			Away += FVector2D::DotProduct(Left, Mid - From) >= 0.0 ? Along.Size() : -Along.Size();
		}
		const bool bTurn = (Away < 0.0) != bFlip;
		return bTurn ? -1 : 1;
	}
}
