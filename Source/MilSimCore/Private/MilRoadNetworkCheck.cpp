#include "MilRoadNetworkCheck.h"
#include "GameplayTagContainer.h"
#include "MilStructure.h"
#include "MilWorldDescription.h"

namespace MilSim::RoadNetwork
{
	namespace
	{
		float HalfWidthOf(const FMilWorldRoad& Road)
		{
			if (Road.Width > 0.f)
			{
				return Road.Width * 0.5f;
			}
			switch (Road.RoadClass)
			{
			case 0: return 600.f;
			case 1: return 350.f;
			case 2: return 300.f;
			default: return 200.f;
			}
		}

		struct FSeg { int32 Road; int32 P; FVector2D A; FVector2D B; };

		FIntPoint CellOf(const FVector2D& At, float Cell) { return FIntPoint(FMath::FloorToInt(At.X / Cell), FMath::FloorToInt(At.Y / Cell)); }

		float DistToSegment(const FVector2D& P, const FVector2D& A, const FVector2D& B, float* OutT = nullptr)
		{
			const FVector2D AB = B - A;
			const double Len2 = AB.SizeSquared();
			const double T = Len2 > 1e-6 ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / Len2, 0.0, 1.0) : 0.0;
			if (OutT) { *OutT = static_cast<float>(T); }
			return static_cast<float>(FVector2D::Distance(P, A + AB * T));
		}
	}

	FReport Analyze(const UMilWorldDescription& World)
	{
		FReport R;
		R.Roads = World.Roads.Num();
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		const FVector2D Origin = World.OriginCm();
		const FVector2D Size = World.HeightField.SizeCm();
		constexpr float SegCell = 5000.f;

		// Segmente mit Raster
		TArray<FSeg> Segs;
		TMap<FIntPoint, TArray<int32>> SegGrid;
		for (int32 r = 0; r < World.Roads.Num(); ++r)
		{
			const TArray<FVector2D>& P = World.Roads[r].Points;
			for (int32 k = 0; k + 1 < P.Num(); ++k)
			{
				const int32 Index = Segs.Add({ r, k, P[k], P[k + 1] });
				R.LengthKm += static_cast<float>(FVector2D::Distance(P[k], P[k + 1])) / 100000.f;
				const FIntPoint C0 = CellOf(FVector2D(FMath::Min(P[k].X, P[k + 1].X), FMath::Min(P[k].Y, P[k + 1].Y)) - FVector2D(JoinCm * 4.f), SegCell);
				const FIntPoint C1 = CellOf(FVector2D(FMath::Max(P[k].X, P[k + 1].X), FMath::Max(P[k].Y, P[k + 1].Y)) + FVector2D(JoinCm * 4.f), SegCell);
				for (int32 x = C0.X; x <= C1.X; ++x)
				{
					for (int32 y = C0.Y; y <= C1.Y; ++y)
					{
						SegGrid.FindOrAdd(FIntPoint(x, y)).Add(Index);
					}
				}
			}
		}
		// Bauwerke: Querungen und Gebaeude
		struct FBuilding { FVector2D At; float Yaw; FVector2D Half; bool bHouse; };
		struct FCrossing { FVector2D At; float Yaw; FVector2D Half; };
		TArray<FCrossing> Crossings;
		TArray<FBuilding> Buildings;
		TMap<FIntPoint, TArray<int32>> BuildingGrid;
		constexpr float BuildingCell = 5000.f;
		for (const FMilWorldStructure& S : World.Structures)
		{
			const UMilStructureDefinition* Definition = S.Definition.LoadSynchronous();
			if (!Definition)
			{
				continue;
			}
			if (Definition->BridgeLoadTons > 0.f || Definition->bFord)
			{
				Crossings.Add({ S.Location, S.Yaw, Definition->HalfExtent });
			}
			else if (Definition->GetTotalHeight() >= 200.f)
			{
				// Gebaeude = mit Geschossen; sonst Hecke, Mauer o. Ae. (Hindernis)
				const int32 Index = Buildings.Add({ S.Location, S.Yaw, Definition->HalfExtent, Definition->Floors > 0 });
				BuildingGrid.FindOrAdd(CellOf(S.Location, BuildingCell)).Add(Index);
			}
		}
		auto BuildingNear = [&](const FVector2D& At, float Reach)
		{
			const int32 Cells = FMath::CeilToInt(Reach / BuildingCell);
			const FIntPoint C = CellOf(At, BuildingCell);
			for (int32 x = -Cells; x <= Cells; ++x)
			{
				for (int32 y = -Cells; y <= Cells; ++y)
				{
					if (const TArray<int32>* In = BuildingGrid.Find(C + FIntPoint(x, y)))
					{
						for (const int32 b : *In)
						{
							if (Buildings[b].bHouse && FVector2D::Distance(Buildings[b].At, At) < Reach)
							{
								return true;
							}
						}
					}
				}
			}
			return false;
		};
		auto CrossingNear = [&](const FVector2D& At)
		{
			// Grundriss der Querung (lange Bruecken aus mehreren Feldern zu je 90 m) plus Rand
			for (const FCrossing& C : Crossings)
			{
				if (MilSim::Structure::Contains(FVector(C.At, 0.f), C.Yaw, C.Half, FVector(At, 0.f), CrossingReachCm))
				{
					return true;
				}
			}
			return false;
		};
		auto IsWater = [&](const FVector2D& At) { return Water.IsValid() && World.SurfaceAt(FVector(At.X, At.Y, 0.f)) == Water; };
		// naechste andere Strasse (bzw. eigene, aber nicht die Nachbarsegmente)
		auto NearestOther = [&](const FVector2D& At, int32 Road, int32 PointIndex, float MaxDist, int32* OutSeg = nullptr)
		{
			float Best = MaxDist;
			if (const TArray<int32>* In = SegGrid.Find(CellOf(At, SegCell)))
			{
				for (const int32 s : *In)
				{
					const FSeg& S = Segs[s];
					if (S.Road == Road && FMath::Abs(S.P - PointIndex) <= 3)
					{
						continue;
					}
					const float D = DistToSegment(At, S.A, S.B);
					if (D < Best)
					{
						Best = D;
						if (OutSeg) { *OutSeg = s; }
					}
				}
			}
			return Best;
		};

		// --- Sackgassen ---
		for (int32 r = 0; r < World.Roads.Num(); ++r)
		{
			const TArray<FVector2D>& P = World.Roads[r].Points;
			if (P.Num() < 2)
			{
				continue;
			}
			for (int32 End = 0; End < 2; ++End)
			{
				const int32 i = End == 0 ? 0 : P.Num() - 1;
				const FVector2D At = P[i];
				const FVector2D Out = (At - P[End == 0 ? 1 : P.Num() - 2]).GetSafeNormal();
				const bool bJoined = NearestOther(At, r, i, JoinCm) < JoinCm;
				const bool bEdge = At.X - Origin.X < EdgeCm || At.Y - Origin.Y < EdgeCm || Origin.X + Size.X - At.X < EdgeCm || Origin.Y + Size.Y - At.Y < EdgeCm;
				if (bJoined || bEdge || BuildingNear(At, TownReachCm))
				{
					continue;
				}
				++R.DeadEnds;
				bool bWater = false;
				for (float d = 0.f; d <= 3000.f && !bWater; d += 500.f)
				{
					bWater = IsWater(At + Out * d);
				}
				R.DeadEndsAtWater += bWater ? 1 : 0;
				R.Findings.Add({ bWater ? TEXT("Sackgasse am Wasser") : TEXT("Sackgasse"), At, 0.f });
			}
		}

		// --- Wasser ohne Bruecke, Gebaeude auf der Strasse ---
		TSet<int32> HitBuildings;
		for (int32 r = 0; r < World.Roads.Num(); ++r)
		{
			const FMilWorldRoad& Road = World.Roads[r];
			const float Half = HalfWidthOf(Road);
			bool bInWater = false;
			float RunCm = 0.f;
			FVector2D RunStart = FVector2D::ZeroVector;
			for (int32 k = 0; k + 1 < Road.Points.Num(); ++k)
			{
				const FVector2D A = Road.Points[k], B = Road.Points[k + 1];
				const float Len = static_cast<float>(FVector2D::Distance(A, B));
				const int32 Steps = FMath::Max(1, FMath::CeilToInt(Len / 200.f));
				for (int32 s = 0; s < Steps; ++s)
				{
					const FVector2D At = FMath::Lerp(A, B, (s + 0.5f) / Steps);
					const bool bWet = (s % 2 == 0) && IsWater(At) && !CrossingNear(At);
					if (s % 2 == 0)
					{
						if (bWet)
						{
							if (!bInWater) { RunStart = At; RunCm = 0.f; }
							RunCm += Len / Steps * 2.f;
						}
						else if (bInWater)
						{
							++R.UnbridgedCrossings;
							R.UnbridgedWaterMeters += RunCm / 100.f;
							R.Findings.Add({ TEXT("Wasser ohne Bruecke"), RunStart, RunCm / 100.f });
						}
						bInWater = bWet;
					}
					// Gebaeude: Strasse reicht mehr als 1 m in den Grundriss hinein
					const FIntPoint C = CellOf(At, BuildingCell);
					for (int32 x = -1; x <= 1; ++x)
					{
						for (int32 y = -1; y <= 1; ++y)
						{
							if (const TArray<int32>* In = BuildingGrid.Find(C + FIntPoint(x, y)))
							{
								for (const int32 b : *In)
								{
									const FBuilding& Bd = Buildings[b];
									if (!HitBuildings.Contains(b) && MilSim::Structure::Contains(FVector(Bd.At, 0.f), Bd.Yaw, Bd.Half,
										FVector(At, 0.f), FMath::Max(Half - 100.f, 0.f)))
									{
										HitBuildings.Add(b);
										R.Findings.Add({ FString::Printf(TEXT("%s (Strassenklasse %d)"), Bd.bHouse ? TEXT("Gebaeude auf der Strasse") : TEXT("Hecke/Mauer auf der Strasse"),
											Road.RoadClass), Bd.At, MilSim::Structure::Contains(FVector(Bd.At, 0.f), Bd.Yaw, Bd.Half, FVector(At, 0.f), 0.f) ? 1.f : 0.f });
									}
								}
							}
						}
					}
				}
			}
			if (bInWater)
			{
				++R.UnbridgedCrossings;
				R.UnbridgedWaterMeters += RunCm / 100.f;
				R.Findings.Add({ TEXT("Wasser ohne Bruecke"), RunStart, RunCm / 100.f });
			}
		}
		for (const int32 b : HitBuildings)
		{
			(Buildings[b].bHouse ? R.BuildingsOnRoad : R.ObstaclesOnRoad)++;
		}

		// --- Doppelfuehrung und Zacken (ohne Ortsstrassen) ---
		const float CosParallel = FMath::Cos(FMath::DegreesToRadians(ParallelDegrees));
		const float CosZigzag = FMath::Cos(FMath::DegreesToRadians(ZigzagDegrees));
		for (int32 r = 0; r < World.Roads.Num(); ++r)
		{
			const FMilWorldRoad& Road = World.Roads[r];
			if (Road.RoadClass == 2 || Road.Points.Num() < 2)
			{
				continue;
			}
			const TArray<FVector2D>& P = Road.Points;
			for (int32 k = 1; k + 1 < P.Num(); ++k)
			{
				const FVector2D In = P[k] - P[k - 1], Out = P[k + 1] - P[k];
				if (In.Size() < ZigzagSegmentCm && Out.Size() < ZigzagSegmentCm
					&& FVector2D::DotProduct(In.GetSafeNormal(), Out.GetSafeNormal()) < CosZigzag)
				{
					++R.Zigzags;
					R.Findings.Add({ TEXT("Zacke"), P[k], static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(In.GetSafeNormal(), Out.GetSafeNormal()), -1.0, 1.0)))) });
				}
			}
			float Along = 0.f;
			float Total = 0.f;
			for (int32 k = 0; k + 1 < P.Num(); ++k) { Total += static_cast<float>(FVector2D::Distance(P[k], P[k + 1])); }
			float RunCm = 0.f;
			FVector2D RunAt = FVector2D::ZeroVector;
			for (int32 k = 0; k + 1 < P.Num(); ++k)
			{
				const FVector2D A = P[k], B = P[k + 1];
				const float Len = static_cast<float>(FVector2D::Distance(A, B));
				const FVector2D Dir = (B - A).GetSafeNormal();
				for (float d = 1000.f; d < Len; d += 2000.f)
				{
					const float Pos = Along + d;
					if (Pos < 10000.f || Total - Pos < 10000.f)
					{
						continue;	// Enden: Einmuendungen laufen kurz parallel
					}
					const FVector2D At = A + Dir * d;
					bool bParallel = false;
					if (const TArray<int32>* InCell = SegGrid.Find(CellOf(At, SegCell)))
					{
						for (const int32 s : *InCell)
						{
							const FSeg& S = Segs[s];
							if (S.Road == r || World.Roads[S.Road].RoadClass == 2)
							{
								continue;
							}
							if (DistToSegment(At, S.A, S.B) < ParallelCm && FMath::Abs(FVector2D::DotProduct(Dir, (S.B - S.A).GetSafeNormal())) > CosParallel)
							{
								bParallel = true;
								break;
							}
						}
					}
					if (bParallel)
					{
						if (RunCm <= 0.f) { RunAt = At; }
						RunCm += 2000.f;
					}
					else if (RunCm > 0.f)
					{
						R.ParallelMeters += RunCm / 100.f;
						if (RunCm >= 20000.f) { R.Findings.Add({ TEXT("Doppelfuehrung"), RunAt, RunCm / 100.f }); }
						RunCm = 0.f;
					}
				}
				Along += Len;
			}
			if (RunCm > 0.f)
			{
				R.ParallelMeters += RunCm / 100.f;
				if (RunCm >= 20000.f) { R.Findings.Add({ TEXT("Doppelfuehrung"), RunAt, RunCm / 100.f }); }
			}
		}
		// Doppelfuehrung zaehlt beide Strassen - halbieren
		R.ParallelMeters *= 0.5f;

		// --- Umweg zwischen Orten ---
		// Orte: Zellen mit mindestens TownMinBuildings Gebaeuden (Mitte der Gebaeude)
		TMap<FIntPoint, TPair<FVector2D, int32>> TownCells;
		for (const FBuilding& B : Buildings)
		{
			if (!B.bHouse) { continue; }
			TPair<FVector2D, int32>& T = TownCells.FindOrAdd(CellOf(B.At, TownCellCm), TPair<FVector2D, int32>(FVector2D::ZeroVector, 0));
			T.Key += B.At;
			++T.Value;
		}
		TArray<FVector2D> Towns;
		for (const TPair<FIntPoint, TPair<FVector2D, int32>>& T : TownCells)
		{
			if (T.Value.Value >= TownMinBuildings)
			{
				Towns.Add(T.Value.Key / T.Value.Value);
			}
		}
		Towns.Sort([](const FVector2D& A, const FVector2D& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
		R.Towns = Towns.Num();
		// Graph: Knoten = Strassenpunkte; Kanten entlang der Strassen und an Einmuendungen
		TArray<FVector2D> Nodes;
		TArray<int32> FirstNode;
		for (const FMilWorldRoad& Road : World.Roads)
		{
			FirstNode.Add(Nodes.Num());
			Nodes.Append(Road.Points);
		}
		TArray<TArray<TPair<int32, float>>> Edges;
		Edges.SetNum(Nodes.Num());
		auto Link = [&](int32 A, int32 B, float Cost) { Edges[A].Add({ B, Cost }); Edges[B].Add({ A, Cost }); };
		for (int32 r = 0; r < World.Roads.Num(); ++r)
		{
			const TArray<FVector2D>& P = World.Roads[r].Points;
			for (int32 k = 0; k + 1 < P.Num(); ++k)
			{
				Link(FirstNode[r] + k, FirstNode[r] + k + 1, static_cast<float>(FVector2D::Distance(P[k], P[k + 1])));
			}
			// jeder Punkt: an die naechste andere Strasse anschliessen, wenn sie nah ist (Kreuzung, Einmuendung)
			for (int32 k = 0; k < P.Num(); ++k)
			{
				int32 Seg = INDEX_NONE;
				const float D = NearestOther(P[k], r, k, JoinCm, &Seg);
				if (Seg != INDEX_NONE && D < JoinCm)
				{
					const FSeg& S = Segs[Seg];
					const int32 NA = FirstNode[S.Road] + S.P, NB = NA + 1;
					Link(FirstNode[r] + k, NA, static_cast<float>(FVector2D::Distance(P[k], S.A)));
					Link(FirstNode[r] + k, NB, static_cast<float>(FVector2D::Distance(P[k], S.B)));
				}
			}
		}
		// Teilnetze (zusammenhaengende Komponenten des Graphen) mit mindestens 200 m Strasse
		{
			TArray<int32> Comp;
			Comp.Init(INDEX_NONE, Nodes.Num());
			int32 NumComp = 0;
			for (int32 n = 0; n < Nodes.Num(); ++n)
			{
				if (Comp[n] != INDEX_NONE)
				{
					continue;
				}
				TArray<int32> Stack = { n };
				Comp[n] = NumComp;
				double Length = 0.0;
				FBox2D Box(ForceInit);
				TSet<int32> Classes;
				while (!Stack.IsEmpty())
				{
					const int32 Cur = Stack.Pop(EAllowShrinking::No);
					Box += Nodes[Cur];
					for (const TPair<int32, float>& E : Edges[Cur])
					{
						Length += E.Value * 0.5;
						if (Comp[E.Key] == INDEX_NONE)
						{
							Comp[E.Key] = NumComp;
							Stack.Add(E.Key);
						}
					}
				}
				for (int32 r = 0; r < World.Roads.Num(); ++r)
				{
					if (FirstNode[r] < Nodes.Num() && Comp[FirstNode[r]] == NumComp)
					{
						Classes.Add(World.Roads[r].RoadClass);
					}
				}
				if (Length >= 20000.0)
				{
					++R.Networks;
					FString ClassText;
					for (const int32 C : Classes) { ClassText += FString::FromInt(C); }
					R.Findings.Add({ FString::Printf(TEXT("Teilnetz (Klassen %s, %.0f..%.0f / %.0f..%.0f m)"), *ClassText, Box.Min.X / 100.f, Box.Max.X / 100.f,
						Box.Min.Y / 100.f, Box.Max.Y / 100.f), Box.GetCenter(), static_cast<float>(Length / 100.0) });
				}
				++NumComp;
			}
		}
		// Orte an den naechsten Knoten haengen (hoechstens 300 m)
		TArray<int32> TownNode;
		TArray<float> TownAttach;
		for (const FVector2D& T : Towns)
		{
			int32 Best = INDEX_NONE;
			float BestD = 30000.f;
			for (int32 n = 0; n < Nodes.Num(); ++n)
			{
				const float D = static_cast<float>(FVector2D::Distance(Nodes[n], T));
				if (D < BestD) { BestD = D; Best = n; }
			}
			TownNode.Add(Best);
			TownAttach.Add(BestD);
		}
		double DetourSum = 0.0;
		for (int32 a = 0; a < Towns.Num(); ++a)
		{
			// Dijkstra von Ort a
			TArray<float> Dist;
			Dist.Init(TNumericLimits<float>::Max(), Nodes.Num());
			if (TownNode[a] != INDEX_NONE)
			{
				TArray<TPair<float, int32>> Heap;
				Dist[TownNode[a]] = 0.f;
				Heap.HeapPush({ 0.f, TownNode[a] }, [](const TPair<float, int32>& X, const TPair<float, int32>& Y) { return X.Key < Y.Key; });
				while (!Heap.IsEmpty())
				{
					TPair<float, int32> Top;
					Heap.HeapPop(Top, [](const TPair<float, int32>& X, const TPair<float, int32>& Y) { return X.Key < Y.Key; }, EAllowShrinking::No);
					if (Top.Key > Dist[Top.Value]) { continue; }
					for (const TPair<int32, float>& E : Edges[Top.Value])
					{
						const float N = Top.Key + E.Value;
						if (N < Dist[E.Key])
						{
							Dist[E.Key] = N;
							Heap.HeapPush({ N, E.Key }, [](const TPair<float, int32>& X, const TPair<float, int32>& Y) { return X.Key < Y.Key; });
						}
					}
				}
			}
			for (int32 b = a + 1; b < Towns.Num(); ++b)
			{
				const float Straight = static_cast<float>(FVector2D::Distance(Towns[a], Towns[b]));
				if (Straight < 100000.f || Straight > TownPairMaxCm)
				{
					continue;	// gleicher Ort (mehrere Zellen) bzw. zu weit
				}
				++R.TownPairs;
				if (TownNode[a] == INDEX_NONE || TownNode[b] == INDEX_NONE || Dist[TownNode[b]] == TNumericLimits<float>::Max())
				{
					++R.UnconnectedPairs;
					R.Findings.Add({ TEXT("Orte ohne Verbindung"), (Towns[a] + Towns[b]) * 0.5, Straight / 100.f });
					continue;
				}
				const float Factor = (TownAttach[a] + Dist[TownNode[b]] + TownAttach[b]) / Straight;
				DetourSum += Factor;
				R.MaxDetour = FMath::Max(R.MaxDetour, Factor);
				if (Factor > LongDetourFactor)
				{
					++R.LongDetours;
					R.Findings.Add({ TEXT("Umweg"), (Towns[a] + Towns[b]) * 0.5, Factor });
				}
			}
		}
		const int32 Connected = R.TownPairs - R.UnconnectedPairs;
		R.MeanDetour = Connected > 0 ? static_cast<float>(DetourSum / Connected) : 0.f;
		return R;
	}

	FString Summary(const FReport& R)
	{
		return FString::Printf(TEXT("%d Strassen, %.1f km; Sackgassen %d (am Wasser %d); Wasser ohne Bruecke %d Stellen, %.0f m; Gebaeude auf der Strasse %d, Hecken/Mauern %d; Doppelfuehrung %.0f m; Zacken %d; Teilnetze %d; Orte %d, Paare %d, Umweg Mittel %.2f / hoechstens %.2f, ueber %.1f: %d, ohne Verbindung %d"),
			R.Roads, R.LengthKm, R.DeadEnds, R.DeadEndsAtWater, R.UnbridgedCrossings, R.UnbridgedWaterMeters, R.BuildingsOnRoad, R.ObstaclesOnRoad,
			R.ParallelMeters, R.Zigzags, R.Networks, R.Towns, R.TownPairs, R.MeanDetour, R.MaxDetour, LongDetourFactor, R.LongDetours, R.UnconnectedPairs);
	}
}
