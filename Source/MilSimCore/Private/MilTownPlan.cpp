#include "MilTownPlan.h"
#include "MilStructure.h"

namespace MilSim::Town
{
	namespace
	{
		FVector2D Dir(float Yaw)
		{
			const float R = FMath::DegreesToRadians(Yaw);
			return FVector2D(FMath::Cos(R), FMath::Sin(R));
		}

		float YawOf(const FVector2D& V)
		{
			return FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X));
		}

		// Linie mit leichtem Schwung: Start, Richtung, Laenge, Schrittweite, Zufall fuer die Drehung je Schritt
		TArray<FVector2D> Wander(const FVector2D& Start, float Yaw, float Length, float Step, float MaxTurn, FRandomStream& Random)
		{
			TArray<FVector2D> Points = { Start };
			float Current = Yaw;
			float Walked = 0.f;
			while (Walked < Length - 1.f)
			{
				const float D = FMath::Min(Step, Length - Walked);
				Current += Random.FRandRange(-MaxTurn, MaxTurn);
				Current = FMath::Clamp(Current, Yaw - 25.f, Yaw + 25.f);
				Points.Add(Points.Last() + Dir(Current) * D);
				Walked += D;
			}
			return Points;
		}

		// Punkt und Richtung bei Bogenlaenge S
		void AlongLine(TConstArrayView<FVector2D> Line, float S, FVector2D& OutPoint, FVector2D& OutTangent)
		{
			float Walked = 0.f;
			for (int32 i = 1; i < Line.Num(); ++i)
			{
				const float Segment = FVector2D::Distance(Line[i - 1], Line[i]);
				if (Walked + Segment >= S || i == Line.Num() - 1)
				{
					const float T = Segment > 1e-3f ? FMath::Clamp((S - Walked) / Segment, 0.f, 1.f) : 0.f;
					OutPoint = FMath::Lerp(Line[i - 1], Line[i], T);
					OutTangent = (Line[i] - Line[i - 1]).GetSafeNormal();
					return;
				}
				Walked += Segment;
			}
			OutPoint = Line.IsEmpty() ? FVector2D::ZeroVector : Line[0];
			OutTangent = FVector2D(1.f, 0.f);
		}

		float LineLength(TConstArrayView<FVector2D> Line)
		{
			float L = 0.f;
			for (int32 i = 1; i < Line.Num(); ++i)
			{
				L += FVector2D::Distance(Line[i - 1], Line[i]);
			}
			return L;
		}
	}

	float FrontYawOf(const UMilStructureDefinition& Definition)
	{
		FVector2D Sum = FVector2D::ZeroVector;
		for (const FVector2D& Entrance : Definition.Entrances)
		{
			Sum += Entrance;
		}
		if (Sum.IsNearlyZero(1.f))
		{
			return 0.f;
		}
		// Auf die naechste Seite runden (Eingaenge liegen in den Aussenwaenden)
		const float Raw = YawOf(Sum);
		return FMath::RoundToFloat(Raw / 90.f) * 90.f;
	}

	int32 ZoneAt(const FVector2D& At, const FVector2D& Center, float Radius)
	{
		const float D = FVector2D::Distance(At, Center) / FMath::Max(Radius, 1.f);
		return D < 0.32f ? MilTownZone::Core : D < 0.68f ? MilTownZone::Middle : MilTownZone::Outer;
	}

	bool BoxesOverlap(const FVector2D& A, const FVector2D& HalfA, float YawA, const FVector2D& B, const FVector2D& HalfB, float YawB, float Gap)
	{
		const FVector2D Axes[4] = { Dir(YawA), Dir(YawA + 90.f), Dir(YawB), Dir(YawB + 90.f) };
		const FVector2D AX = Dir(YawA) * (HalfA.X + Gap * 0.5f), AY = Dir(YawA + 90.f) * (HalfA.Y + Gap * 0.5f);
		const FVector2D BX = Dir(YawB) * (HalfB.X + Gap * 0.5f), BY = Dir(YawB + 90.f) * (HalfB.Y + Gap * 0.5f);
		const FVector2D D = B - A;
		for (const FVector2D& Axis : Axes)
		{
			const float RA = FMath::Abs(FVector2D::DotProduct(AX, Axis)) + FMath::Abs(FVector2D::DotProduct(AY, Axis));
			const float RB = FMath::Abs(FVector2D::DotProduct(BX, Axis)) + FMath::Abs(FVector2D::DotProduct(BY, Axis));
			if (FMath::Abs(FVector2D::DotProduct(D, Axis)) > RA + RB)
			{
				return false;
			}
		}
		return true;
	}

	float DistanceToPolyline(const FVector2D& P, TConstArrayView<FVector2D> Line)
	{
		float Best = TNumericLimits<float>::Max();
		for (int32 i = 1; i < Line.Num(); ++i)
		{
			const FVector2D A = Line[i - 1], B = Line[i];
			const FVector2D AB = B - A;
			const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / FMath::Max(AB.SizeSquared(), 1e-3), 0.0, 1.0);
			Best = FMath::Min(Best, static_cast<float>(FVector2D::Distance(P, A + AB * T)));
		}
		return Best;
	}

	void Plan(const FParams& Params, TConstArrayView<FKind> Kinds,
		TFunctionRef<bool(const FVector2D& At, const FVector2D& Half, float Yaw)> CanBuild, FPlan& Out)
	{
		Out = FPlan();
		FRandomStream Random(static_cast<int32>(Params.Seed));
		const int32 Size = FMath::Clamp(Params.Size, 1, 3);
		// Masse je Groesse (cm)
		const float MainLength = Size == 1 ? 20000.f : Size == 2 ? 45000.f : 80000.f;
		const float MainWidth = Size == 1 ? 500.f : Size == 2 ? 700.f : 900.f;
		const int32 SideCount = Size == 1 ? Random.RandRange(0, 1) : Size == 2 ? Random.RandRange(2, 4) : Random.RandRange(5, 8);
		const FVector2D SideLength = Size == 2 ? FVector2D(8000.f, 16000.f) : FVector2D(12000.f, 26000.f);
		const int32 MaxLots = Size == 1 ? 10 : Size == 2 ? 40 : 140;

		// 1. Hauptstrasse: von der Mitte aus in beide Richtungen mit leichtem Schwung
		const TArray<FVector2D> Forward = Wander(Params.Center, Params.MainYaw, MainLength * 0.5f, 5000.f, 4.f, Random);
		const TArray<FVector2D> Backward = Wander(Params.Center, Params.MainYaw + 180.f, MainLength * 0.5f, 5000.f, 4.f, Random);
		FStreet Main;
		Main.bMain = true;
		Main.Width = MainWidth;
		for (int32 i = Backward.Num() - 1; i >= 1; --i)
		{
			Main.Points.Add(Backward[i]);
		}
		Main.Points.Append(Forward);
		Out.Exits = { Main.Points[0], Main.Points.Last() };
		Out.Streets.Add(Main);
		Out.Radius = MainLength * 0.5f;

		// 2. Platz in der Mitte (Dorf, Kleinstadt)
		if (Size >= 2)
		{
			Out.Square = Params.Center;
			Out.SquareRadius = Size == 2 ? 2000.f : 3000.f;
		}

		// 3. Nebenstrassen: zweigen etwa rechtwinklig ab, abwechselnd links und rechts, nicht am Platz und nicht an den Enden
		const float MainArc = LineLength(Main.Points);
		float FarthestSide = 0.f;
		for (int32 k = 0; k < SideCount; ++k)
		{
			const float Frac = SideCount == 1 ? 0.35f : FMath::Lerp(0.18f, 0.82f, static_cast<float>(k) / (SideCount - 1));
			float S = MainArc * Frac + Random.FRandRange(-2000.f, 2000.f);
			FVector2D P, T;
			AlongLine(Main.Points, S, P, T);
			if (Out.SquareRadius > 0.f && FVector2D::Distance(P, Out.Square) < Out.SquareRadius + 3000.f)
			{
				S += Out.SquareRadius + 4000.f;
				AlongLine(Main.Points, S, P, T);
			}
			const float Side = (k % 2 == 0) ? 1.f : -1.f;
			const float Yaw = YawOf(T) + 90.f * Side + Random.FRandRange(-15.f, 15.f);
			const float Length = Random.FRandRange(SideLength.X, SideLength.Y);
			FStreet Street;
			Street.Width = Size == 1 ? 400.f : 550.f;
			Street.Points = Wander(P, Yaw, Length, 4000.f, 5.f, Random);
			Out.Streets.Add(Street);
			FarthestSide = FMath::Max(FarthestSide, Length);
		}
		// Kleinstadt: Parallelstrasse hinter einer Seite, verbindet die Nebenstrassen
		if (Size == 3)
		{
			FVector2D P, T;
			AlongLine(Main.Points, MainArc * 0.3f, P, T);
			const FVector2D Normal(-T.Y, T.X);
			const float Offset = 11000.f;
			FStreet Back;
			Back.Width = 550.f;
			Back.Points = Wander(P + Normal * Offset, YawOf(T), MainArc * 0.45f, 5000.f, 3.f, Random);
			Out.Streets.Add(Back);
		}
		Out.Radius = FMath::Max(Out.Radius, FarthestSide + 4000.f);

		// 4. Grundstuecke
		auto ClearOfStreets = [&Out](const FVector2D& At, const FVector2D& Half, float Yaw)
		{
			const FVector2D X = Dir(Yaw) * Half.X, Y = Dir(Yaw + 90.f) * Half.Y;
			const FVector2D Probes[9] = { At, At + X + Y, At + X - Y, At - X + Y, At - X - Y, At + X, At - X, At + Y, At - Y };
			for (const FStreet& Street : Out.Streets)
			{
				for (const FVector2D& Probe : Probes)
				{
					if (DistanceToPolyline(Probe, Street.Points) < Street.Width * 0.5f + 150.f)
					{
						return false;
					}
				}
			}
			if (Out.SquareRadius > 0.f)
			{
				for (const FVector2D& Probe : Probes)
				{
					if (FVector2D::Distance(Probe, Out.Square) < Out.SquareRadius)
					{
						return false;
					}
				}
			}
			return true;
		};
		auto ClearOfLots = [&Out, &Kinds](const FVector2D& At, const FVector2D& Half, float Yaw, float Gap)
		{
			for (const FLot& Lot : Out.Lots)
			{
				if (BoxesOverlap(At, Half, Yaw, Lot.Location, Kinds[Lot.Kind].Half, Lot.Yaw, Gap))
				{
					return false;
				}
			}
			return true;
		};
		// Lage: Eingang zur Strasse (Richtung ToStreet), Haus hinter dem Gehweg
		auto TryPlace = [&](int32 KindIndex, const FVector2D& StreetPoint, const FVector2D& ToStreet, float StreetHalf, float Setback, float Gap)
		{
			const FKind& Kind = Kinds[KindIndex];
			const float Yaw = YawOf(ToStreet) - Kind.FrontYaw;
			// Tiefe entlang der Eingangsachse
			const bool bFrontOnX = FMath::Abs(FMath::Fmod(FMath::Abs(Kind.FrontYaw), 180.f)) < 45.f;
			const float Depth = bFrontOnX ? Kind.Half.X : Kind.Half.Y;
			const FVector2D At = StreetPoint - ToStreet * (StreetHalf + Setback + Depth);
			if (!ClearOfStreets(At, Kind.Half, Yaw) || !ClearOfLots(At, Kind.Half, Yaw, Gap) || !CanBuild(At, Kind.Half, Yaw))
			{
				return false;
			}
			FLot& Lot = Out.Lots.AddDefaulted_GetRef();
			Lot.Kind = KindIndex;
			Lot.Location = At;
			Lot.Yaw = FRotator::NormalizeAxis(Yaw);
			Lot.Zone = ZoneAt(At, Params.Center, Out.Radius);
			return true;
		};
		auto PickKind = [&](int32 Zone, EMilTownRole Role) -> int32
		{
			float Total = 0.f;
			for (const FKind& Kind : Kinds)
			{
				Total += (Kind.Role == Role && (Kind.Zones & Zone)) ? Kind.Weight : 0.f;
			}
			if (Total <= 0.f)
			{
				return INDEX_NONE;
			}
			float Pick = Random.FRandRange(0.f, Total);
			for (int32 i = 0; i < Kinds.Num(); ++i)
			{
				if (Kinds[i].Role == Role && (Kinds[i].Zones & Zone))
				{
					Pick -= Kinds[i].Weight;
					if (Pick <= 0.f)
					{
						return i;
					}
				}
			}
			return INDEX_NONE;
		};
		auto WidthAlong = [&Kinds](int32 KindIndex)
		{
			const FKind& Kind = Kinds[KindIndex];
			const bool bFrontOnX = FMath::Abs(FMath::Fmod(FMath::Abs(Kind.FrontYaw), 180.f)) < 45.f;
			return bFrontOnX ? Kind.Half.Y : Kind.Half.X;
		};

		// 4a. Kirche(n) am Platz: Eingang zum Platz
		if (Out.SquareRadius > 0.f)
		{
			float Angle = Params.MainYaw + 90.f;
			for (int32 i = 0; i < Kinds.Num(); ++i)
			{
				if (Kinds[i].Role != EMilTownRole::Church)
				{
					continue;
				}
				for (int32 Try = 0; Try < 6; ++Try)
				{
					const FVector2D Out2 = Dir(Angle + Try * 60.f);
					if (TryPlace(i, Out.Square + Out2 * Out.SquareRadius, -Out2, 0.f, 200.f, 300.f))
					{
						Angle += Try * 60.f + 120.f;
						break;
					}
				}
			}
		}
		// 4b. Tankstelle an einem Ortsausgang, Gewerbe am anderen (Kleinstadt)
		auto PlaceNearExit = [&](EMilTownRole Role, int32 ExitIndex, int32 Count)
		{
			const float Arc = LineLength(Out.Streets[0].Points);
			int32 Placed = 0;
			for (int32 n = 0; n < 12 && Placed < Count; ++n)
			{
				const int32 Kind = PickKind(MilTownZone::Outer | MilTownZone::Middle, Role);
				if (Kind == INDEX_NONE)
				{
					return;
				}
				const float S = ExitIndex == 0 ? 1500.f + n * 3000.f : Arc - 1500.f - n * 3000.f;
				FVector2D P, T;
				AlongLine(Out.Streets[0].Points, S, P, T);
				const FVector2D Normal(-T.Y, T.X);
				const float Side = (n % 2 == 0) ? 1.f : -1.f;
				Placed += TryPlace(Kind, P, -Normal * Side, Out.Streets[0].Width * 0.5f, 400.f, 800.f) ? 1 : 0;
			}
		};
		if (Size >= 2)
		{
			PlaceNearExit(EMilTownRole::Fuel, 0, 1);
		}
		if (Size == 3)
		{
			PlaceNearExit(EMilTownRole::Industry, 1, Random.RandRange(2, 3));
		}
		// 4c. Schule (Dorf ab 3 Nebenstrassen, Kleinstadt) an einer Nebenstrasse in der Mitte
		const bool bSchool = Size == 3 || (Size == 2 && SideCount >= 3);
		// 4d. Gebaeude entlang aller Strassen, beidseitig
		bool bSchoolPlaced = !bSchool;
		// Anteile je Strasse, damit die Nebenstrassen nicht leer bleiben: Hauptstrasse knapp die Haelfte, der Rest
		// gleich verteilt (was eine Strasse nicht fuellt, bekommen die folgenden)
		const int32 Already = Out.Lots.Num();
		const int32 Budget = FMath::Max(0, MaxLots - Already);
		const int32 Others = Out.Streets.Num() - 1;
		for (int32 StreetIndex = 0; StreetIndex < Out.Streets.Num() && Out.Lots.Num() < MaxLots; ++StreetIndex)
		{
			const FStreet& Street = Out.Streets[StreetIndex];
			const float Arc = LineLength(Street.Points);
			const int32 Remaining = MaxLots - Out.Lots.Num();
			const int32 StreetsLeft = Out.Streets.Num() - StreetIndex;
			const int32 Quota = StreetIndex == 0 && Others > 0 ? FMath::CeilToInt(Budget * 0.45f) : FMath::CeilToInt(static_cast<float>(Remaining) / StreetsLeft);
			const int32 StreetStart = Out.Lots.Num();
			for (const float Side : { 1.f, -1.f })
			{
				float S = StreetIndex == 0 ? 0.f : Street.Width + 600.f;	// Nebenstrassen: nicht in die Hauptstrasse
				while (S < Arc && Out.Lots.Num() < MaxLots && Out.Lots.Num() - StreetStart < Quota)
				{
					FVector2D P, T;
					AlongLine(Street.Points, S, P, T);
					const FVector2D Normal(-T.Y, T.X);
					const int32 Zone = ZoneAt(P, Params.Center, Out.Radius);
					// Rolle: am Rand oft Hoefe, in der Mitte einmal die Schule, sonst Wohnhaeuser
					EMilTownRole Role = EMilTownRole::House;
					if (Zone == MilTownZone::Outer && Random.FRand() < (Size == 1 ? 0.7f : 0.35f))
					{
						Role = EMilTownRole::Farm;
					}
					else if (!bSchoolPlaced && StreetIndex > 0 && Zone == MilTownZone::Middle)
					{
						Role = EMilTownRole::School;
					}
					int32 Kind = PickKind(Zone, Role);
					if (Kind == INDEX_NONE)
					{
						Kind = PickKind(Zone, EMilTownRole::House);
					}
					if (Kind == INDEX_NONE)
					{
						S += 1500.f;
						continue;
					}
					// Lueckenbreite je Zone: Kern geschlossen, Mitte mit Garten, Rand weit
					const float Gap = Zone == MilTownZone::Core ? Random.FRandRange(100.f, 300.f)
						: Zone == MilTownZone::Middle ? Random.FRandRange(500.f, 1100.f) : Random.FRandRange(1200.f, 3500.f);
					const float Setback = Zone == MilTownZone::Core ? 250.f : Zone == MilTownZone::Middle ? 500.f : 900.f;
					const float Width = WidthAlong(Kind);
					FVector2D Pw, Tw;
					AlongLine(Street.Points, S + Width, Pw, Tw);
					const FVector2D Nw(-Tw.Y, Tw.X);
					if (TryPlace(Kind, Pw, -Nw * Side, Street.Width * 0.5f, Setback, FMath::Min(Gap, 300.f)))
					{
						bSchoolPlaced |= Kinds[Kind].Role == EMilTownRole::School;
						S += 2.f * Width + Gap;
					}
					else
					{
						S += 600.f;
					}
				}
			}
		}
	}
}
