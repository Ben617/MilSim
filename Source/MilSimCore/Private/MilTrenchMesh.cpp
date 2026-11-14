#include "MilTrenchMesh.h"

namespace MilSim::TrenchMesh
{
	namespace
	{
		FVector2D Dir(const FVector& A, const FVector& B)
		{
			return FVector2D(B - A).GetSafeNormal();
		}

		FVector2D Left(const FVector2D& T)
		{
			return FVector2D(-T.Y, T.X);
		}

		// Je Stuetzstelle: Ort, Richtung, Front (mit Gehrung), Gelaende in der Mitte
		struct FSample
		{
			float S = 0.f;
			FVector2D P = FVector2D::ZeroVector;
			FVector2D T = FVector2D::ZeroVector;
			FVector2D F = FVector2D::ZeroVector;
			float Scale = 1.f;
			float Gc = 0.f;
		};

		struct FBuilder
		{
			FMesh& Out;
			TFunctionRef<float(const FVector2D&)> Ground;

			// Viereck mit Normale moeglichst nah an Expected (flach schattiert, eigene Eckpunkte)
			void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Expected, const FLinearColor& Color)
			{
				FVector N = FVector::CrossProduct(B - A, D - A);
				if (N.SizeSquared() < 1e-6)
				{
					N = FVector::CrossProduct(C - B, A - B);
				}
				N = N.GetSafeNormal();
				const bool bFlip = FVector::DotProduct(N, Expected) < 0.f;
				if (bFlip)
				{
					N = -N;
				}
				const int32 Base = Out.Positions.Num();
				for (const FVector& V : { A, B, C, D })
				{
					Out.Positions.Add(V);
					Out.Normals.Add(N);
					Out.Colors.Add(Color);
				}
				// Unreal: Vorderseite im Uhrzeigersinn von aussen gesehen (linkshaendig) - Kreuzprodukt zeigt nach innen
				if (!bFlip)
				{
					Out.Triangles.Append({ Base, Base + 3, Base + 1, Base + 1, Base + 3, Base + 2 });
				}
				else
				{
					Out.Triangles.Append({ Base, Base + 1, Base + 3, Base + 1, Base + 2, Base + 3 });
				}
			}

			void Triangle(const FVector& A, const FVector& B, const FVector& C, const FVector& Expected, const FLinearColor& Color)
			{
				Quad(A, B, C, C, Expected, Color);
			}

			// Quader: Mitte, Achsen (Laengs, Quer, Hoch), halbe Masse
			void Box(const FVector& Center, const FVector& X, const FVector& Y, const FVector& Z, const FVector& Half, const FLinearColor& Color)
			{
				const FVector Ax = X * Half.X, Ay = Y * Half.Y, Az = Z * Half.Z;
				auto V = [&](float sx, float sy, float sz) { return Center + Ax * sx + Ay * sy + Az * sz; };
				Quad(V(-1, -1, 1), V(1, -1, 1), V(1, 1, 1), V(-1, 1, 1), Z, Color);
				Quad(V(-1, -1, -1), V(-1, 1, -1), V(1, 1, -1), V(1, -1, -1), -Z, Color);
				Quad(V(1, -1, -1), V(1, 1, -1), V(1, 1, 1), V(1, -1, 1), X, Color);
				Quad(V(-1, -1, -1), V(-1, -1, 1), V(-1, 1, 1), V(-1, 1, -1), -X, Color);
				Quad(V(-1, 1, -1), V(-1, 1, 1), V(1, 1, 1), V(1, 1, -1), Y, Color);
				Quad(V(-1, -1, -1), V(1, -1, -1), V(1, -1, 1), V(-1, -1, 1), -Y, Color);
			}
		};

		// Punkt des Querschnitts: Lateral (zur Front positiv), Hoehe; bCenter: relativ zum Gelaende in der Mitte
		FVector At(const FSample& S, float Lateral, float Height, bool bCenter, TFunctionRef<float(const FVector2D&)> Ground)
		{
			const FVector2D XY = S.P + S.F * Lateral * S.Scale;
			return FVector(XY.X, XY.Y, (bCenter ? S.Gc : Ground(XY)) + Height);
		}

		struct FProfilePoint
		{
			float Lateral;
			float Height;
			bool bCenter;
		};
	}

	void FLine::Finish()
	{
		Arc.Reset();
		Arc.Add(0.f);
		for (int32 k = 1; k < Points.Num(); ++k)
		{
			Arc.Add(Arc.Last() + static_cast<float>(FVector::Dist2D(Points[k - 1], Points[k])));
		}
	}

	float FLine::Project(const FVector& P) const
	{
		float Best = 0.f;
		double BestDistance = TNumericLimits<double>::Max();
		for (int32 k = 0; k + 1 < Points.Num(); ++k)
		{
			const FVector2D A(Points[k]), B(Points[k + 1]), Q(P);
			const FVector2D AB = B - A;
			const double Length2 = AB.SizeSquared();
			const double U = Length2 > 0.0 ? FMath::Clamp(FVector2D::DotProduct(Q - A, AB) / Length2, 0.0, 1.0) : 0.0;
			const double Distance = FVector2D::DistSquared(A + AB * U, Q);
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = Arc[k] + static_cast<float>(U * FMath::Sqrt(Length2));
			}
		}
		return Best;
	}

	void FLine::Frame(float S, FVector2D& OutPosition, FVector2D& OutTangent, FVector2D& OutFront, float& OutScale) const
	{
		OutScale = 1.f;
		if (Points.Num() < 2)
		{
			OutPosition = Points.IsEmpty() ? FVector2D::ZeroVector : FVector2D(Points[0]);
			OutTangent = FVector2D(1.f, 0.f);
			OutFront = Left(OutTangent) * FrontSign;
			return;
		}
		const float D = FMath::Clamp(S, 0.f, Length());
		int32 k = 0;
		while (k < Points.Num() - 2 && Arc[k + 1] < D)
		{
			++k;
		}
		const float Span = FMath::Max(Arc[k + 1] - Arc[k], 1e-3f);
		OutPosition = FMath::Lerp(FVector2D(Points[k]), FVector2D(Points[k + 1]), FMath::Clamp((D - Arc[k]) / Span, 0.f, 1.f));
		OutTangent = Dir(Points[k], Points[k + 1]);
		OutFront = Left(OutTangent) * FrontSign;
		// An einem inneren Knick: Gehrung (Winkelhalbierende, Querschnitt gestreckt)
		int32 Vertex = INDEX_NONE;
		if (k > 0 && FMath::Abs(D - Arc[k]) < 0.5f)
		{
			Vertex = k;
		}
		else if (k + 1 < Points.Num() - 1 && FMath::Abs(D - Arc[k + 1]) < 0.5f)
		{
			Vertex = k + 1;
		}
		if (Vertex != INDEX_NONE)
		{
			const FVector2D TPrev = Dir(Points[Vertex - 1], Points[Vertex]);
			const FVector2D TNext = Dir(Points[Vertex], Points[Vertex + 1]);
			const FVector2D NPrev = Left(TPrev);
			const FVector2D M = (NPrev + Left(TNext)).GetSafeNormal();
			if (!M.IsNearlyZero())
			{
				OutScale = 1.f / FMath::Max(static_cast<float>(FVector2D::DotProduct(M, NPrev)), 0.5f);
				OutFront = M * FrontSign;
				OutTangent = (TPrev + TNext).GetSafeNormal();
			}
		}
	}

	void BuildSlice(const FLine& Line, float S0, float S1, const FProfile& Profile, TConstArrayView<FOpening> Openings,
		bool bEndAtS0, bool bEndAtS1, TFunctionRef<float(const FVector2D&)> Ground, FMesh& Out)
	{
		if (Line.Points.Num() < 2 || S1 <= S0 + 1.f)
		{
			return;
		}
		// Stuetzstellen: Enden, Knicke, Oeffnungskanten, hoechstens 1 m Abstand
		TArray<float> Ss = { S0, S1 };
		for (int32 k = 1; k + 1 < Line.Arc.Num(); ++k)
		{
			if (Line.Arc[k] > S0 && Line.Arc[k] < S1)
			{
				Ss.Add(Line.Arc[k]);
			}
		}
		for (const FOpening& O : Openings)
		{
			for (const float E : { O.S - O.Half, O.S + O.Half })
			{
				if (E > S0 && E < S1)
				{
					Ss.Add(E);
				}
			}
		}
		Ss.Sort();
		TArray<float> Fine;
		for (int32 i = 0; i < Ss.Num(); ++i)
		{
			if (!Fine.IsEmpty() && Ss[i] - Fine.Last() < 1.f)
			{
				continue;
			}
			if (!Fine.IsEmpty())
			{
				const float Gap = Ss[i] - Fine.Last();
				const int32 Steps = FMath::CeilToInt(Gap / 100.f);
				const float From = Fine.Last();
				for (int32 j = 1; j < Steps; ++j)
				{
					Fine.Add(From + Gap * j / Steps);
				}
			}
			Fine.Add(Ss[i]);
		}
		TArray<FSample> Samples;
		for (const float S : Fine)
		{
			FSample& Sample = Samples.AddDefaulted_GetRef();
			Sample.S = S;
			Line.Frame(S, Sample.P, Sample.T, Sample.F, Sample.Scale);
			Sample.Gc = Ground(Sample.P);
		}
		FBuilder B{ Out, Ground };
		const float W = Profile.PitHalf, D = Profile.Depth;
		auto Blocked = [&](float S, int32 Side)
		{
			for (const FOpening& O : Openings)
			{
				if (O.Side == Side && FMath::Abs(S - O.S) < O.Half)
				{
					return true;
				}
			}
			return false;
		};
		// Streifen des Querschnitts: Punkte, Farbe, erwartete Normale (Lateral, Hoch), Seite fuer Oeffnungen (0 = keine)
		auto Strip = [&](TConstArrayView<FProfilePoint> Points, const FLinearColor& Color, float NLateral, float NUp, int32 Side)
		{
			for (int32 a = 0; a + 1 < Samples.Num(); ++a)
			{
				const FSample& SA = Samples[a];
				const FSample& SB = Samples[a + 1];
				if (Side != 0 && Blocked((SA.S + SB.S) * 0.5f, Side))
				{
					continue;
				}
				const FVector2D FMid = (SA.F + SB.F).GetSafeNormal();
				const FVector Expected(FMid.X * NLateral, FMid.Y * NLateral, NUp);
				for (int32 i = 0; i + 1 < Points.Num(); ++i)
				{
					const FProfilePoint& P0 = Points[i];
					const FProfilePoint& P1 = Points[i + 1];
					B.Quad(At(SA, P0.Lateral, P0.Height, P0.bCenter, Ground), At(SA, P1.Lateral, P1.Height, P1.bCenter, Ground),
						At(SB, P1.Lateral, P1.Height, P1.bCenter, Ground), At(SB, P0.Lateral, P0.Height, P0.bCenter, Ground), Expected, Color);
				}
			}
		};
		const float Fo = Profile.FrontOuter, Hf = Profile.FrontHeight, Ro = Profile.RearOuter, Hr = Profile.RearHeight;
		const FProfilePoint Floor[] = { { -W, -D, true }, { W, -D, true } };
		const FProfilePoint FrontWall[] = { { W, -D, true }, { W, 0.f, false } };
		const FProfilePoint RearWall[] = { { -W, 0.f, false }, { -W, -D, true } };
		const FProfilePoint FrontBerm[] = { { W, 0.f, false }, { W + 25.f, Hf * 0.9f, false }, { W + (Fo - W) * 0.5f, Hf, false }, { Fo, 0.f, false } };
		const FProfilePoint RearBerm[] = { { -W, 0.f, false }, { -W - 20.f, Hr * 0.9f, false }, { -W - (Ro - W) * 0.5f, Hr, false }, { -Ro, 0.f, false } };
		Strip(Floor, EarthCut, 0.f, 1.f, 0);
		Strip(FrontWall, Plank, -1.f, 0.f, 1);
		Strip(RearWall, Plank, 1.f, 0.f, -1);
		Strip(FrontBerm, Earth, 0.f, 1.f, 1);
		Strip(RearBerm, Earth2, 0.f, 1.f, -1);
		if (Profile.bDeep)
		{
			// Schuetzenauftritt an der Front (nicht in einer Oeffnung)
			const FProfilePoint StepTop[] = { { W - 45.f, -D + 60.f, true }, { W, -D + 60.f, true } };
			const FProfilePoint StepRiser[] = { { W - 45.f, -D, true }, { W - 45.f, -D + 60.f, true } };
			Strip(StepTop, Plank, 0.f, 1.f, 1);
			Strip(StepRiser, EarthCut, -1.f, 0.f, 1);
		}
		// Einzelteile: Laufrost (je 1 m), Stuetzpfosten an den Waenden (je 1,5 m), Sandsaecke (tief, je 55 cm)
		auto SampleAt = [&](float S)
		{
			FSample Sample;
			Sample.S = S;
			Line.Frame(S, Sample.P, Sample.T, Sample.F, Sample.Scale);
			Sample.Scale = 1.f;	// Einzelteile ohne Streckung
			Sample.Gc = Ground(Sample.P);
			return Sample;
		};
		const FVector Up(0.f, 0.f, 1.f);
		for (float S = FMath::CeilToFloat(S0 / 100.f) * 100.f + 50.f; S < S1 - 30.f; S += 100.f)
		{
			const FSample X = SampleAt(S);
			B.Box(FVector(X.P, X.Gc - D + 5.f), FVector(X.T, 0.f), FVector(X.F, 0.f), Up, FVector(40.f, W * 0.62f, 2.5f), Wood2);
		}
		for (float S = FMath::CeilToFloat(S0 / 150.f) * 150.f; S < S1; S += 150.f)
		{
			const FSample X = SampleAt(S);
			for (const int32 Side : { 1, -1 })
			{
				if (!Blocked(S, Side) && (Side < 0 || !Profile.bDeep))
				{
					const FVector2D XY = X.P + X.F * Side * (W - 6.f);
					B.Box(FVector(XY, X.Gc + (5.f - D) * 0.5f), FVector(X.T, 0.f), FVector(X.F, 0.f), Up, FVector(6.f, 6.f, (D + 5.f) * 0.5f), Wood);
				}
			}
		}
		if (Profile.bDeep)
		{
			for (float S = FMath::CeilToFloat(S0 / 55.f) * 55.f; S < S1 - 10.f; S += 55.f)
			{
				if (Blocked(S, 1))
				{
					continue;
				}
				const FSample X = SampleAt(S);
				const FVector2D XY = X.P + X.F * (W + 40.f);
				const float Z = Ground(XY) + Hf * 0.75f;
				const int32 Row = FMath::RoundToInt(S / 55.f);
				B.Box(FVector(XY, Z), FVector(X.T, 0.f), FVector(X.F, 0.f), Up, FVector(26.f, 15.f, 7.f), Row % 2 ? Sand : Sand * 0.9f);
				B.Box(FVector(XY + X.T * 27.f, Z + 14.f), FVector(X.T, 0.f), FVector(X.F, 0.f), Up, FVector(26.f, 15.f, 7.f), Row % 2 ? Sand * 0.9f : Sand);
			}
		}
		// Oeffnungen: Rahmenpfosten an beiden Kanten
		for (const FOpening& O : Openings)
		{
			for (const float E : { O.S - O.Half, O.S + O.Half })
			{
				if (E < S0 - 1.f || E > S1 + 1.f)
				{
					continue;
				}
				const FSample X = SampleAt(E);
				const FVector2D XY = X.P + X.F * O.Side * (W - 4.f);
				B.Box(FVector(XY, X.Gc + (10.f - D) * 0.5f), FVector(X.T, 0.f), FVector(X.F, 0.f), Up, FVector(7.f, 7.f, (D + 10.f) * 0.5f), Wood);
			}
		}
		// Stirnwaende: geschlossene Wand quer, Wallkappen, Erdhaufen dahinter; tief mit Steigbrettern
		for (const int32 End : { 0, 1 })
		{
			if ((End == 0 && !bEndAtS0) || (End == 1 && !bEndAtS1))
			{
				continue;
			}
			const FSample& X = End == 0 ? Samples[0] : Samples.Last();
			const float Inward = End == 0 ? 1.f : -1.f;
			const FVector In(X.T * Inward, 0.f);
			B.Quad(At(X, -W, -D, true, Ground), At(X, W, -D, true, Ground), At(X, W, 0.f, false, Ground), At(X, -W, 0.f, false, Ground), In, Plank);
			// Kappen der Waelle (Querschnitt schliessen)
			for (const FProfilePoint* Berm : { &FrontBerm[0], &RearBerm[0] })
			{
				for (int32 i = 1; i + 1 < 4; ++i)
				{
					B.Triangle(At(X, Berm[0].Lateral, 0.f, false, Ground), At(X, Berm[i].Lateral, Berm[i].Height, false, Ground),
						At(X, Berm[i + 1].Lateral, Berm[i + 1].Height, false, Ground), -In, Earth2);
				}
			}
			// Erdhaufen hinter der Stirnwand (deckt den Rand des Ausschnitts)
			const FVector2D Out2 = X.P - X.T * Inward * 70.f;
			const float GOut = Ground(Out2);
			const FVector2D L = X.F * (W + 30.f);
			B.Quad(At(X, -W - 30.f, 8.f, false, Ground), At(X, W + 30.f, 8.f, false, Ground), FVector(Out2 + L, GOut), FVector(Out2 - L, GOut), Up, Earth2);
			if (Profile.bDeep)
			{
				for (int32 k = 0; k < 3; ++k)
				{
					const FVector2D XY = X.P + X.T * Inward * 14.f;
					B.Box(FVector(XY, X.Gc - D + 35.f + k * 45.f), FVector(X.T, 0.f), FVector(X.F, 0.f), Up, FVector(9.f, W * 0.7f, 2.5f), Plank);
				}
			}
		}
	}

	void PitRects(const FLine& Line, float S0, float S1, float PitHalf, TArray<FRect>& Out)
	{
		Out.Reset();
		if (Line.Points.Num() < 2 || S1 <= S0)
		{
			return;
		}
		// Grenzen: Enden des Stuecks und Knicke dazwischen; je Spanne Rechtecke von hoechstens 1 m
		TArray<float> Cuts = { S0 };
		for (int32 k = 1; k + 1 < Line.Arc.Num(); ++k)
		{
			if (Line.Arc[k] > S0 && Line.Arc[k] < S1)
			{
				Cuts.Add(Line.Arc[k]);
			}
		}
		Cuts.Add(S1);
		for (int32 c = 0; c + 1 < Cuts.Num(); ++c)
		{
			const float A = Cuts[c], Bnd = Cuts[c + 1];
			const int32 Steps = FMath::Max(1, FMath::CeilToInt((Bnd - A) / 100.f));
			for (int32 j = 0; j < Steps; ++j)
			{
				const float Mid = A + (Bnd - A) * (j + 0.5f) / Steps;
				FVector2D P, T, F;
				float Scale;
				Line.Frame(Mid, P, T, F, Scale);
				FRect& R = Out.AddDefaulted_GetRef();
				R.Center = P;
				R.Yaw = FMath::RadiansToDegrees(FMath::Atan2(T.Y, T.X));
				R.Half = FVector2D((Bnd - A) * 0.5f / Steps + 15.f, PitHalf);
			}
		}
		// Knicke im Stueck: Quadrat auf der Winkelhalbierenden (deckt die aeussere Ecke der Gehrung)
		for (int32 k = 1; k + 1 < Line.Arc.Num(); ++k)
		{
			if (Line.Arc[k] >= S0 && Line.Arc[k] <= S1)
			{
				FVector2D P, T, F;
				float Scale;
				Line.Frame(Line.Arc[k], P, T, F, Scale);
				FRect& R = Out.AddDefaulted_GetRef();
				R.Center = P;
				R.Yaw = FMath::RadiansToDegrees(FMath::Atan2(T.Y, T.X));
				R.Half = FVector2D(PitHalf * Scale, PitHalf * Scale);
			}
		}
	}
}
