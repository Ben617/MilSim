#include "MilWorldDescription.h"
#include "MilGridPath.h"
#include "MilSettlement.h"
#include "MilStructure.h"

const FPrimaryAssetType UMilWorldDescription::PrimaryAssetType(TEXT("MilWorldDescription"));

// ---------------------------------------------------------------- Hoehenfeld

float FMilWorldHeightField::SampleAt(int32 X, int32 Y) const
{
	if (!IsValid())
	{
		return MinHeight;
	}
	const int32 Cx = FMath::Clamp(X, 0, CountX - 1);
	const int32 Cy = FMath::Clamp(Y, 0, CountY - 1);
	return MinHeight + (Samples[Cy * CountX + Cx] / 65535.f) * HeightRange;
}

void FMilWorldHeightField::SetSample(int32 X, int32 Y, float Height)
{
	if (CountX < 1 || CountY < 1 || Samples.Num() != CountX * CountY)
	{
		return;
	}
	const int32 Cx = FMath::Clamp(X, 0, CountX - 1);
	const int32 Cy = FMath::Clamp(Y, 0, CountY - 1);
	const float Normalized = FMath::Clamp((Height - MinHeight) / FMath::Max(1.f, HeightRange), 0.f, 1.f);
	Samples[Cy * CountX + Cx] = static_cast<uint16>(FMath::RoundToInt(Normalized * 65535.f));
}

float FMilWorldHeightField::HeightAtLocal(float LocalX, float LocalY) const
{
	if (!IsValid())
	{
		return MinHeight;
	}
	const float Gx = FMath::Clamp(LocalX / CellSize, 0.f, static_cast<float>(CountX - 1));
	const float Gy = FMath::Clamp(LocalY / CellSize, 0.f, static_cast<float>(CountY - 1));
	const int32 X0 = FMath::FloorToInt(Gx), Y0 = FMath::FloorToInt(Gy);
	const int32 X1 = FMath::Min(X0 + 1, CountX - 1), Y1 = FMath::Min(Y0 + 1, CountY - 1);
	const float Fx = Gx - X0, Fy = Gy - Y0;
	const float H00 = SampleAt(X0, Y0), H10 = SampleAt(X1, Y0), H01 = SampleAt(X0, Y1), H11 = SampleAt(X1, Y1);
	return FMath::Lerp(FMath::Lerp(H00, H10, Fx), FMath::Lerp(H01, H11, Fx), Fy);
}

FVector FMilWorldHeightField::NormalAtLocal(float LocalX, float LocalY) const
{
	const float D = FMath::Max(1.f, CellSize);
	const float Hx = HeightAtLocal(LocalX + D, LocalY) - HeightAtLocal(LocalX - D, LocalY);
	const float Hy = HeightAtLocal(LocalX, LocalY + D) - HeightAtLocal(LocalX, LocalY - D);
	return FVector(-Hx, -Hy, 2.f * D).GetSafeNormal();
}

float FMilWorldHeightField::SlopeDegreesAtLocal(float LocalX, float LocalY) const
{
	const FVector Normal = NormalAtLocal(LocalX, LocalY);
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Normal.Z, 0.f, 1.f)));
}

// ---------------------------------------------------------------- Flaechenkarte

FGameplayTag FMilWorldSurfaceMap::SurfaceAtLocal(float LocalX, float LocalY) const
{
	if (!IsValid())
	{
		return FGameplayTag();
	}
	const int32 X = FMath::Clamp(FMath::FloorToInt(LocalX / CellSize), 0, CountX - 1);
	const int32 Y = FMath::Clamp(FMath::FloorToInt(LocalY / CellSize), 0, CountY - 1);
	const int32 Index = Cells[Y * CountX + X];
	return Legend.IsValidIndex(Index) ? Legend[Index] : Legend[0];
}

void FMilWorldSurfaceMap::SetCell(int32 X, int32 Y, int32 LegendIndex)
{
	if (X < 0 || Y < 0 || X >= CountX || Y >= CountY || Cells.Num() != CountX * CountY || !Legend.IsValidIndex(LegendIndex))
	{
		return;
	}
	Cells[Y * CountX + X] = static_cast<uint8>(LegendIndex);
}

// ---------------------------------------------------------------- Weltbeschreibung

bool UMilWorldDescription::Contains(const FVector& World) const
{
	const FVector2D Size = HeightField.SizeCm();
	const FVector2D Local = FVector2D(World.X, World.Y) - OriginCm();
	return Local.X >= 0.f && Local.Y >= 0.f && Local.X <= Size.X && Local.Y <= Size.Y;
}

float UMilWorldDescription::HeightAt(const FVector& World) const
{
	const FVector2D Local = FVector2D(World.X, World.Y) - OriginCm();
	return HeightField.HeightAtLocal(static_cast<float>(Local.X), static_cast<float>(Local.Y));
}

float UMilWorldDescription::WaterDepthAt(const FVector& World) const
{
	if (!HeightField.IsValid())
	{
		return 0.f;
	}
	const float Ground = HeightAt(World);
	// Meer: alles unter dem Meeresspiegel (Entscheidung CONCEPT_SEA.md Paragraph 10 Nr. 1)
	if (HasSea() && Ground < SeaLevel)
	{
		return SeaLevel - Ground;
	}
	// Fluss oder See: der Wasserspiegel liegt auf Uferhoehe. Das Bett ist in das Hoehenfeld geschnitten, also
	// genuegt die niedrigste Uferhoehe ringsum - sie ist der Spiegel, alles darunter ist Wassertiefe.
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	if (!Water.IsValid() || SurfaceAt(World) != Water)
	{
		return 0.f;
	}
	const float Step = FMath::Max(SurfaceMap.CellSize, HeightField.CellSize);
	float Bank = TNumericLimits<float>::Max();
	bool bFound = false;
	for (int32 Ring = 1; Ring <= 4 && !bFound; ++Ring)
	{
		for (int32 Direction = 0; Direction < 8; ++Direction)
		{
			const float Angle = Direction * 45.f;
			const FVector At = World + FVector(FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle)), 0.f) * (Ring * Step);
			if (!Contains(At) || SurfaceAt(At) == Water)
			{
				continue;
			}
			Bank = FMath::Min(Bank, HeightAt(At));
			bFound = true;
		}
	}
	// Kein Ufer in Reichweite (breiter Fluss, grosser See): mit der Breite waechst die Tiefe, hier eine Mindesttiefe
	constexpr float WideWaterDepth = 150.f;
	return bFound ? FMath::Max(Bank - Ground, 0.f) : WideWaterDepth;
}

bool UMilWorldDescription::IsTerrainClear(const FVector& From, const FVector& To) const
{
	if (!HeightField.IsValid())
	{
		return true;
	}
	// Schrittweite: das Hoehenraster, hoechstens 256 Proben
	const float Distance = static_cast<float>(FVector::Dist2D(From, To));
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Distance / HeightField.CellSize), 1, 256);
	for (int32 k = 1; k < Steps; ++k)
	{
		const float Alpha = static_cast<float>(k) / Steps;
		const FVector Point = FMath::Lerp(From, To, Alpha);
		if (HeightAt(Point) > Point.Z)
		{
			return false;
		}
	}
	return true;
}

float UMilWorldDescription::SlopeDegreesAt(const FVector& World) const
{
	const FVector2D Local = FVector2D(World.X, World.Y) - OriginCm();
	return HeightField.SlopeDegreesAtLocal(static_cast<float>(Local.X), static_cast<float>(Local.Y));
}

FGameplayTag UMilWorldDescription::SurfaceAt(const FVector& World) const
{
	const FVector2D Local = FVector2D(World.X, World.Y) - OriginCm();
	return SurfaceMap.SurfaceAtLocal(static_cast<float>(Local.X), static_cast<float>(Local.Y));
}

bool UMilWorldDescription::Validate(TArray<FString>& OutProblems) const
{
	const int32 Before = OutProblems.Num();
	if (!HeightField.IsValid())
	{
		OutProblems.Add(TEXT("Hoehenfeld fehlt oder ist unvollstaendig"));
		return false;
	}
	const FVector2D Size = HeightField.SizeCm();
	if (SurfaceMap.Legend.IsEmpty() || !SurfaceMap.IsValid())
	{
		OutProblems.Add(TEXT("Flaechenkarte fehlt oder ist unvollstaendig"));
	}
	else if (SurfaceMap.SizeCm().X + SurfaceMap.CellSize < Size.X || SurfaceMap.SizeCm().Y + SurfaceMap.CellSize < Size.Y)
	{
		OutProblems.Add(TEXT("Flaechenkarte deckt die Karte nicht ab"));
	}
	auto Inside = [this](const FVector2D& Point)
	{
		return Contains(FVector(Point.X, Point.Y, 0.f));
	};
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		if (Roads[r].Points.Num() < 2)
		{
			OutProblems.Add(FString::Printf(TEXT("Strasse %d hat weniger als zwei Punkte"), r));
		}
		for (const FVector2D& Point : Roads[r].Points)
		{
			if (!Inside(Point))
			{
				OutProblems.Add(FString::Printf(TEXT("Strasse %d liegt ausserhalb der Karte"), r));
				break;
			}
		}
	}
	static const FGameplayTag WaterTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		if (Structures[s].Definition.IsNull())
		{
			OutProblems.Add(FString::Printf(TEXT("Bauwerk %d ohne Definition"), s));
		}
		if (!Inside(Structures[s].Location))
		{
			OutProblems.Add(FString::Printf(TEXT("Bauwerk %d liegt ausserhalb der Karte"), s));
			continue;
		}
		// Gebaeude im Wasser (W-M4): Bruecken und Furten duerfen das, der Rest nicht
		const UMilStructureDefinition* Definition = Structures[s].Definition.LoadSynchronous();
		const bool bCrossing = Definition && (Definition->BridgeLoadTons > 0.f || Definition->bFord);
		if (WaterTag.IsValid() && !bCrossing && SurfaceAt(FVector(Structures[s].Location.X, Structures[s].Location.Y, 0.f)) == WaterTag)
		{
			OutProblems.Add(FString::Printf(TEXT("Bauwerk %d steht im Wasser"), s));
		}
	}
	// Depots (W-M10): innerhalb der Karte, nicht im Wasser, einer der beiden Seiten zugeordnet
	for (int32 d = 0; d < Depots.Num(); ++d)
	{
		if (Depots[d].Side != 0 && Depots[d].Side != 1)
		{
			OutProblems.Add(FString::Printf(TEXT("Depot %d gehoert keiner Seite"), d));
		}
		if (!Inside(Depots[d].Location))
		{
			OutProblems.Add(FString::Printf(TEXT("Depot %d liegt ausserhalb der Karte"), d));
			continue;
		}
		if (WaterTag.IsValid() && SurfaceAt(FVector(Depots[d].Location.X, Depots[d].Location.Y, 0.f)) == WaterTag)
		{
			OutProblems.Add(FString::Printf(TEXT("Depot %d steht im Wasser"), d));
		}
	}
	TSet<int32> Sides;
	for (const FMilWorldZone& Zone : Zones)
	{
		if (!Inside(Zone.Center))
		{
			OutProblems.Add(TEXT("Raum liegt ausserhalb der Karte"));
		}
		if (Zone.IsDeployment() && Sides.Contains(Zone.Side))
		{
			OutProblems.Add(FString::Printf(TEXT("Seite %d hat mehr als einen Aufstellungsraum"), Zone.Side));
		}
		Sides.Add(Zone.Side);
	}
	if (!Sides.Contains(0) || !Sides.Contains(1))
	{
		OutProblems.Add(TEXT("Aufstellungsraum einer Seite fehlt"));
	}
	// Erreichbarkeit (W-M4): die beiden Aufstellungsraeume muessen ueber Land verbunden sein, die Ziele von Seite 0 aus
	const FMilWorldZone* Blue = Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 0; });
	const FMilWorldZone* Red = Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 1; });
	if (Blue && Red)
	{
		if (!IsReachable(Blue->Center, Red->Center))
		{
			OutProblems.Add(TEXT("die Aufstellungsraeume sind nicht miteinander verbunden"));
		}
		for (const FMilWorldZone& Zone : Zones)
		{
			if (!Zone.IsDeployment() && !IsReachable(Blue->Center, Zone.Center))
			{
				OutProblems.Add(FString::Printf(TEXT("Ziel \"%s\" ist nicht erreichbar"), *Zone.DisplayName.ToString()));
			}
		}
	}
	return OutProblems.Num() == Before;
}

void UMilWorldDescription::EnsureCoarseCache() const
{
	if (CoarseCacheStructures == Structures.Num() && CoarseCacheRoads == Roads.Num())
	{
		return;
	}
	CoarseCostCache.Reset();
	CrossingIndices.Reset();
	CoarseCacheStructures = Structures.Num();
	CoarseCacheRoads = Roads.Num();
	CoarseRoadGrid.Reset();
	CoarseStructureGrid.Reset();
	auto GridCell = [](double V) { return FMath::FloorToInt(V / CoarseGridCm); };
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		const TArray<FVector2D>& P = Roads[r].Points;
		for (int32 k = 0; k + 1 < P.Num(); ++k)
		{
			for (int32 X = GridCell(FMath::Min(P[k].X, P[k + 1].X)); X <= GridCell(FMath::Max(P[k].X, P[k + 1].X)); ++X)
			{
				for (int32 Y = GridCell(FMath::Min(P[k].Y, P[k + 1].Y)); Y <= GridCell(FMath::Max(P[k].Y, P[k + 1].Y)); ++Y)
				{
					CoarseRoadGrid.FindOrAdd(FIntPoint(X, Y)).Add(FIntPoint(r, k));
				}
			}
		}
	}
	for (int32 i = 0; i < Structures.Num(); ++i)
	{
		CoarseStructureGrid.FindOrAdd(FIntPoint(GridCell(Structures[i].Location.X), GridCell(Structures[i].Location.Y))).Add(i);
	}
	for (int32 i = 0; i < Structures.Num(); ++i)
	{
		const UMilStructureDefinition* Definition = Structures[i].Definition.LoadSynchronous();
		if (Definition && (Definition->BridgeLoadTons > 0.f || Definition->bFord))
		{
			CrossingIndices.Add(i);
		}
	}
}

float UMilWorldDescription::CoarseCost(const FVector& World, float MaxSlopeDegrees, float CellSize) const
{
	if (!HeightField.IsValid() || !Contains(World))
	{
		return 0.f;
	}
	EnsureCoarseCache();
	const FIntVector4 Key(FMath::RoundToInt(World.X / 10.0), FMath::RoundToInt(World.Y / 10.0), FMath::RoundToInt(MaxSlopeDegrees * 10.f),
		FMath::RoundToInt(CellSize));
	if (const float* Cached = CoarseCostCache.Find(Key))
	{
		return *Cached;
	}
	const float Result = CoarseCostUncached(World, MaxSlopeDegrees, CellSize);
	CoarseCostCache.Add(Key, Result);
	return Result;
}

float UMilWorldDescription::CoarseCostUncached(const FVector& World, float MaxSlopeDegrees, float CellSize) const
{
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	static const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"), false);
	static const FGameplayTag Mud = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"), false);
	const FGameplayTag Surface = SurfaceAt(World);
	const float Half = FMath::Max(1.f, CellSize) * 0.5f;
	// Uebergang (W-M4): liegt eine Bruecke oder Furt in dieser Zelle, gilt sie als Strasse - sonst waere schon ein
	// 12 m breiter Bach eine undurchdringliche Sperre, obwohl eine Bruecke darueber fuehrt.
	if (FindCrossingInCell(World, CellSize))
	{
		return MilSim::World::RoadCost;
	}
	// Wasser sperrt die Zelle. Abgetastet wird ein Raster von WaterSamples x WaterSamples Punkten, damit auch
	// ein schmaler Bach sperrt und nicht zwischen zwei Abtastpunkten hindurchfaellt (bei 200-m-Zellen alle 37 m).
	if (Water.IsValid())
	{
		constexpr int32 WaterSamples = 5;
		for (int32 iy = 0; iy < WaterSamples; ++iy)
		{
			for (int32 ix = 0; ix < WaterSamples; ++ix)
			{
				// bis zu drei Vierteln an den Rand, nicht bis in die Ecken: Eine Zelle, die das Wasser nur
				// streift, bleibt begehbar. Sonst war am Ufer jede Zelle im Umkreis von 800 m gesperrt und die
				// Grobplanung scheiterte gerade dort, wo sie gebraucht wird (gemessen S4-2).
				const FVector Sample(World.X + (2.f * ix / (WaterSamples - 1) - 1.f) * Half * 0.75f,
					World.Y + (2.f * iy / (WaterSamples - 1) - 1.f) * Half * 0.75f, 0.f);
				if (Contains(Sample) && SurfaceAt(Sample) == Water)
				{
					return 0.f;
				}
			}
		}
	}
	// Strasse: liegt eine Strassenlinie in dieser Zelle?
	// KG-M1: nur die Teilstuecke der Rasterzellen, die das Quadrat +-Half um den Ort beruehren (der naechste Punkt
	// eines Teilstuecks im Abstand <= Half liegt in diesem Quadrat und in einer Zelle des Teilstuecks)
	EnsureCoarseCache();
	bool bRoad = false;
	const int32 MinX = FMath::FloorToInt((World.X - Half) / CoarseGridCm), MaxX = FMath::FloorToInt((World.X + Half) / CoarseGridCm);
	const int32 MinY = FMath::FloorToInt((World.Y - Half) / CoarseGridCm), MaxY = FMath::FloorToInt((World.Y + Half) / CoarseGridCm);
	for (int32 X = MinX; X <= MaxX && !bRoad; ++X)
	{
		for (int32 Y = MinY; Y <= MaxY && !bRoad; ++Y)
		{
			if (const TArray<FIntPoint>* InCell = CoarseRoadGrid.Find(FIntPoint(X, Y)))
			{
				for (const FIntPoint& RK : *InCell)
				{
					const TArray<FVector2D>& P = Roads[RK.X].Points;
					const FVector2D Closest = FMath::ClosestPointOnSegment2D(FVector2D(World.X, World.Y), P[RK.Y], P[RK.Y + 1]);
					if (FVector2D::Distance(Closest, FVector2D(World.X, World.Y)) <= Half)
					{
						bRoad = true;
						break;
					}
				}
			}
		}
	}
	float Cost = MilSim::World::TravelCost(SlopeDegreesAt(World), bRoad, Surface == Water, Surface == Forest, Surface == Mud, MaxSlopeDegrees);
	// Bebaute Zelle ohne Strasse (Kapitel OG, 2026-11-13): Seit die Orte aus einem Strassenplan wachsen, stehen die
	// Haeuser dicht in Reihen. Ohne Aufschlag lief der Grobweg quer durch die Grundstuecke, und die Fahrzeuge
	// blieben zwischen den Haeusern haengen (LongRoute: 818 m in Gebaeuden). Im Ort gilt: auf der Strasse fahren.
	if (Cost > 0.f && !bRoad)
	{
		int32 Buildings = 0;
		TArray<int32, TInlineAllocator<256>> Near;
		for (int32 X = MinX; X <= MaxX; ++X)
		{
			for (int32 Y = MinY; Y <= MaxY; ++Y)
			{
				if (const TArray<int32>* InCell = CoarseStructureGrid.Find(FIntPoint(X, Y)))
				{
					Near.Append(*InCell);
				}
			}
		}
		for (const int32 i : Near)
		{
			const FMilWorldStructure& Entry = Structures[i];
			if (FMath::Abs(Entry.Location.X - World.X) > Half || FMath::Abs(Entry.Location.Y - World.Y) > Half)
			{
				continue;
			}
			const UMilStructureDefinition* Definition = Entry.Definition.Get();
			Buildings += Definition && Definition->Height >= 200.f && Definition->BridgeLoadTons <= 0.f && !Definition->bFord ? 1 : 0;
		}
		Cost *= 1.f + FMath::Min(Buildings, 3) * 0.5f;	// hoechstens x2,5: staerker trieb die Suche ueber ihre Knotengrenze
	}
	return Cost;
}

const FMilWorldStructure* UMilWorldDescription::FindCrossingInCell(const FVector& World, float CellSize) const
{
	// Die Zelle selbst, nicht ihre Nachbarschaft: Frueher zaehlte eine Bruecke noch im Umkreis von zwei
	// Zellbreiten. Damit galt eine Zelle als passierbar, obwohl die Bruecke 400 m entfernt lag - der Weg lief
	// daneben durch den Fluss (Spieltest-Befund S4-2).
	const float Half = FMath::Max(1.f, CellSize) * 0.5f;
	EnsureCoarseCache();	// nur Bruecken und Furten durchgehen, nicht alle Bauwerke (Spieltest 2026-11-16)
	for (const int32 Index : CrossingIndices)
	{
		const FMilWorldStructure& Entry = Structures[Index];
		if (FMath::Abs(Entry.Location.X - World.X) <= Half && FMath::Abs(Entry.Location.Y - World.Y) <= Half)
		{
			return &Entry;
		}
	}
	return nullptr;
}

void UMilWorldDescription::EnsureTallStructureGrid() const
{
	if (TallStructureGridCount == Structures.Num())
	{
		return;
	}
	TallStructureGrid.Reset();
	TallStructureGridCount = Structures.Num();
	for (int32 i = 0; i < Structures.Num(); ++i)
	{
		const UMilStructureDefinition* Definition = Structures[i].Definition.Get();
		if (Definition && Definition->Height >= 200.f && Definition->BridgeLoadTons <= 0.f)
		{
			const FVector2D& L = Structures[i].Location;
			TallStructureGrid.FindOrAdd(FIntPoint(FMath::FloorToInt(L.X / TallStructureCellCm), FMath::FloorToInt(L.Y / TallStructureCellCm))).Add(i);
		}
	}
}

bool UMilWorldDescription::FindCoarsePath(const FVector& From, const FVector& To, float MaxSlopeDegrees, float CellSize,
	TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	EnsureTallStructureGrid();
	if (!HeightField.IsValid())
	{
		return false;
	}
	const float Size = FMath::Max(1000.f, CellSize);
	auto CellOf = [Size](const FVector& Location)
	{
		return FIntPoint(FMath::FloorToInt(Location.X / Size), FMath::FloorToInt(Location.Y / Size));
	};
	auto CellCenter = [this, Size](const FIntPoint& Cell)
	{
		const FVector Flat((Cell.X + 0.5f) * Size, (Cell.Y + 0.5f) * Size, 0.f);
		return FVector(Flat.X, Flat.Y, HeightAt(Flat));
	};
	// Wegpunkt einer Zelle: Liegt eine Strasse darin, der naechste Strassenpunkt zur Zellmitte (Kapitel OG: die
	// Zellmitte liegt im Ort oft in einem Haus), sonst die Zellmitte
	auto CenterOf = [this, Size, &CellCenter](const FIntPoint& Cell)
	{
		const FVector Center = CellCenter(Cell);
		const FVector2D C(Center.X, Center.Y);
		double Best = Size * 0.5;
		FVector2D BestPoint = C;
		for (const FMilWorldRoad& Road : Roads)
		{
			for (int32 k = 0; k + 1 < Road.Points.Num(); ++k)
			{
				const FVector2D Closest = FMath::ClosestPointOnSegment2D(C, Road.Points[k], Road.Points[k + 1]);
				const double D = FVector2D::Distance(Closest, C);
				if (D < Best && FMath::Abs(Closest.X - C.X) <= Size * 0.5 && FMath::Abs(Closest.Y - C.Y) <= Size * 0.5)
				{
					Best = D;
					BestPoint = Closest;
				}
			}
		}
		const FVector Flat(BestPoint.X, BestPoint.Y, 0.f);
		return FVector(Flat.X, Flat.Y, HeightAt(Flat));
	};
	auto Cost = [this, &CellCenter, MaxSlopeDegrees, Size](const FIntPoint& Cell) { return CoarseCost(CellCenter(Cell), MaxSlopeDegrees, Size); };
	// Start und Ziel liegen oft selbst in einer gesperrten Zelle - eine Zelle ist schon gesperrt, wenn sie
	// Wasser **beruehrt**, und genau am Ufer steht die Gruppe ja. Ohne diesen Schritt scheiterte die
	// Grobplanung dort immer und der Rueckfall lief quer durch den See (Spieltest-Befund S4-2).
	auto Passable = [&Cost](const FIntPoint& Cell) { return Cost(Cell) > 0.f; };
	FIntPoint StartCell, GoalCell;
	if (!MilSim::GridPath::FindNearestPassable(CellOf(From), 4, Passable, StartCell)
		|| !MilSim::GridPath::FindNearestPassable(CellOf(To), 8, Passable, GoalCell))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Grobweg: Start oder Ziel ohne passierbare Zelle (%s -> %s)"), *From.ToCompactString(), *To.ToCompactString());
		return false;
	}
	TArray<FIntPoint> Cells;
	if (!MilSim::GridPath::FindPathWeighted(StartCell, GoalCell, Cost, CoarsePathMaxNodes, Cells))
	{
		UE_LOG(LogTemp, Verbose, TEXT("Grobweg: keine Zellenkette gefunden (%s -> %s)"), *From.ToCompactString(), *To.ToCompactString());
		return false;
	}
	// Punkte ausduennen: nur Richtungswechsel behalten (Glaetten ueber die Passierbarkeit wuerde die guenstige
	// Streckenfuehrung ueber Strassen und um Steigungen herum wieder zu einer Geraden zusammenziehen).
	// Zellen mit einer Bruecke oder Furt bleiben immer stehen, und zwar mit dem Ort des Uebergangs statt der
	// Zellmitte: Nur dort kommt man trocken hinueber (Spieltest-Befund S4-2).
	// Ausgeduennt wird nur, wo die Abkuerzung trocken bleibt: Die Zellenkette selbst ist wasserfrei (jede Zelle
	// ist flaechendeckend abgetastet), die Gerade zwischen zwei weit auseinanderliegenden Zellmitten aber nicht
	// zwingend - sie schneidet Flussschleifen ab. Darum wird jede Abkuerzung geprueft und bei Wasser durch die
	// Zwischenzellen ersetzt (Spieltest-Befund S4-2).
	static const FGameplayTag WaterTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	auto DryLine = [this, Size](const FVector& A, const FVector& B)
	{
		if (!WaterTag.IsValid())
		{
			return true;
		}
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(A, B) / (Size * 0.125f)));
		for (int32 k = 0; k <= Steps; ++k)
		{
			const FVector At = FMath::Lerp(A, B, static_cast<float>(k) / Steps);
			if (Contains(At) && SurfaceAt(At) == WaterTag && !FindCrossingInCell(At, Size * 0.5f))
			{
				return false;
			}
			// Kapitel OG (2026-11-13): auch nicht quer durch ein Gebaeude - in den dichten Orten schnitt die
			// Abkuerzung sonst ganze Haeuserreihen (LongRoute: 661 m in Gebaeuden). Nur die Rasterzellen um den
			// Punkt (Gebaeude bis 30 m entfernt, wie vorher die Grenze von 3000 cm je Achse)
			const FIntPoint Cell(FMath::FloorToInt(At.X / TallStructureCellCm), FMath::FloorToInt(At.Y / TallStructureCellCm));
			for (int32 Dx = -1; Dx <= 1; ++Dx)
			{
				for (int32 Dy = -1; Dy <= 1; ++Dy)
				{
					const TArray<int32>* List = TallStructureGrid.Find(Cell + FIntPoint(Dx, Dy));
					for (int32 Index = 0; List && Index < List->Num(); ++Index)
					{
						const FMilWorldStructure& Entry = Structures[(*List)[Index]];
						const UMilStructureDefinition* Definition = Entry.Definition.Get();
						if (Definition && FMath::Abs(Entry.Location.X - At.X) < 3000.f && FMath::Abs(Entry.Location.Y - At.Y) < 3000.f
							&& MilSim::Structure::Contains(FVector(Entry.Location, 0.f), Entry.Yaw, Definition->HalfExtent, FVector(At.X, At.Y, 0.f), 200.f))
						{
							return false;
						}
					}
				}
			}
		}
		return true;
	};
	FVector LastPoint = FVector(From.X, From.Y, HeightAt(From));
	int32 LastKept = 0;
	for (int32 k = 1; k < Cells.Num(); ++k)
	{
		const FIntPoint In = Cells[k] - Cells[k - 1];
		const FIntPoint Out = k + 1 < Cells.Num() ? Cells[k + 1] - Cells[k] : FIntPoint::ZeroValue;
		const FVector Centre = CenterOf(Cells[k]);
		const FMilWorldStructure* Crossing = FindCrossingInCell(Centre, Size);
		// Auf eine Strasse geschobene Punkte bleiben stehen: Sie fuehren den Weg durch den Ort (Kapitel OG)
		const bool bOnRoad = !Centre.Equals(CellCenter(Cells[k]), 1.0);
		if (!Crossing && !bOnRoad && k + 1 != Cells.Num() && In == Out)
		{
			continue;	// gerade weiter; der Punkt wird nur gebraucht, wenn die Abkuerzung nass waere
		}
		// Eine Bruecke wird nicht als **ein** Punkt angesteuert - der liegt mitten im Wasser, und der Weg
		// dorthin lief dann das Ufer entlang durch den Fluss (gemessen: 108 m auf 122 m). Stattdessen die
		// beiden Enden des Uebergangs: hinauf und hinunter, quer zum Wasser (Spieltest-Befund S4-2).
		TArray<FVector, TInlineAllocator<2>> Points;
		if (Crossing)
		{
			const UMilStructureDefinition* Definition = Crossing->Definition.LoadSynchronous();
			const float Reach = (Definition ? Definition->HalfExtent.X : 1000.f) + 500.f;	// 5 m hinter das Ende
			const FVector2D Along = FVector2D(FMath::Cos(FMath::DegreesToRadians(Crossing->Yaw)),
				FMath::Sin(FMath::DegreesToRadians(Crossing->Yaw))) * Reach;
			auto At = [this, Crossing](const FVector2D& Offset)
			{
				const FVector2D Flat = Crossing->Location + Offset;
				return FVector(Flat.X, Flat.Y, HeightAt(FVector(Flat.X, Flat.Y, 0.f)));
			};
			const FVector Near = At(-Along);
			const FVector Away = At(Along);
			const bool bNearFirst = FVector::DistSquared2D(LastPoint, Near) <= FVector::DistSquared2D(LastPoint, Away);
			Points.Add(bNearFirst ? Near : Away);
			Points.Add(bNearFirst ? Away : Near);
		}
		else
		{
			Points.Add(Centre);
		}
		if (!DryLine(LastPoint, Points[0]))
		{
			for (int32 j = LastKept + 1; j < k; ++j)
			{
				OutPoints.Add(CenterOf(Cells[j]));
			}
		}
		OutPoints.Append(Points);
		LastPoint = Points.Last();
		LastKept = k;
	}
	// Das Ziel wird **angehaengt**, nicht gegen den letzten Punkt getauscht: Beim Tauschen knickte der letzte
	// Abschnitt aus der Zellenkette heraus und lief dabei durch Wasser (Spieltest-Befund S4-2, gemessen 64 m
	// auf den letzten 608 m). So bleibt der Knick auf die letzte Zelle beschraenkt.
	if (!OutPoints.IsEmpty())
	{
		const FVector Goal(To.X, To.Y, HeightAt(To));
		if (FVector::Dist2D(OutPoints.Last(), Goal) < Size * 0.25f || DryLine(OutPoints.Last(), Goal))
		{
			OutPoints.Last() = Goal;	// gerade Verbindung bleibt trocken bzw. der Punkt liegt ohnehin am Ziel
		}
		else
		{
			OutPoints.Add(Goal);	// der letzte Zellpunkt bleibt stehen, sonst knickt der Weg ins Wasser
		}
	}
	return !OutPoints.IsEmpty();
}

bool UMilWorldDescription::IsReachable(FVector2D From, FVector2D To, float MaxSlopeDegrees) const
{
	TArray<FVector> Points;
	// Rasterweite nach der Kartengroesse: rund ein Vierzigstel der kleineren Seite, mindestens 20 m, hoechstens 400 m
	const FVector2D Size = HeightField.SizeCm();
	const float CellSize = FMath::Clamp(static_cast<float>(FMath::Min(Size.X, Size.Y)) / 40.f, 2000.f, 40000.f);
	if (FindCoarsePath(FVector(From.X, From.Y, 0.f), FVector(To.X, To.Y, 0.f), MaxSlopeDegrees, CellSize, Points))
	{
		return true;
	}
	// Zweiter Versuch mit feinerem Raster: ein breiter Fluss mit Bruecke kann im groben Raster wie eine Sperre
	// aussehen (jede Zelle wird mehrfach abgetastet). Erst wenn auch fein kein Weg da ist, ist es wirklich getrennt.
	const float FineCellSize = FMath::Max(2000.f, CellSize / 3.f);
	return FineCellSize < CellSize
		&& FindCoarsePath(FVector(From.X, From.Y, 0.f), FVector(To.X, To.Y, 0.f), MaxSlopeDegrees, FineCellSize, Points);
}

TArray<FString> UMilWorldDescription::CheckWorld() const
{
	TArray<FString> Problems;
	Validate(Problems);
	return Problems;
}

void UMilWorldDescription::InitGrid(float SizeMetersX, float SizeMetersY, float CellSizeMeters, float SurfaceCellSizeMeters, FGameplayTag BaseSurface)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	HeightField.CellSize = FMath::Max(100.f, CellSizeMeters * 100.f);
	HeightField.CountX = FMath::Max(2, FMath::RoundToInt(SizeMetersX * 100.f / HeightField.CellSize) + 1);
	HeightField.CountY = FMath::Max(2, FMath::RoundToInt(SizeMetersY * 100.f / HeightField.CellSize) + 1);
	HeightField.Samples.Init(0, HeightField.CountX * HeightField.CountY);
	SurfaceMap.CellSize = FMath::Max(100.f, SurfaceCellSizeMeters * 100.f);
	SurfaceMap.CountX = FMath::Max(1, FMath::CeilToInt(SizeMetersX * 100.f / SurfaceMap.CellSize));
	SurfaceMap.CountY = FMath::Max(1, FMath::CeilToInt(SizeMetersY * 100.f / SurfaceMap.CellSize));
	SurfaceMap.Legend.Reset();
	SurfaceMap.Legend.Add(BaseSurface);
	SurfaceMap.Cells.Init(0, SurfaceMap.CountX * SurfaceMap.CountY);
}

void UMilWorldDescription::FillPlaceholderRelief(int32 Seed, float AmplitudeMeters, float WavelengthMeters)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	if (!HeightField.IsValid())
	{
		return;
	}
	// PLATZHALTER: Summe aus drei Sinuswellen mit Phasen aus dem Startwert - reproduzierbar, ohne Erosion und ohne
	// Fluesse. Der richtige Generator folgt in W-M5.
	FRandomStream Random(Seed);
	const float Amplitude = AmplitudeMeters * 100.f;
	const float Wavelength = FMath::Max(1000.f, WavelengthMeters * 100.f);
	const float PhaseA = Random.FRandRange(0.f, 6.283f), PhaseB = Random.FRandRange(0.f, 6.283f), PhaseC = Random.FRandRange(0.f, 6.283f);
	HeightField.MinHeight = 0.f;
	HeightField.HeightRange = FMath::Max(1.f, Amplitude * 2.f);
	for (int32 Y = 0; Y < HeightField.CountY; ++Y)
	{
		for (int32 X = 0; X < HeightField.CountX; ++X)
		{
			const float Lx = X * HeightField.CellSize, Ly = Y * HeightField.CellSize;
			const float H = 0.5f * Amplitude * FMath::Sin(2.f * PI * Lx / Wavelength + PhaseA)
				+ 0.35f * Amplitude * FMath::Sin(2.f * PI * Ly / (Wavelength * 1.3f) + PhaseB)
				+ 0.15f * Amplitude * FMath::Sin(2.f * PI * (Lx + Ly) / (Wavelength * 0.6f) + PhaseC);
			HeightField.SetSample(X, Y, Amplitude + H);
		}
	}
}

void UMilWorldDescription::AddHill(FVector2D WorldCenter, float Radius, float Height)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	if (!HeightField.IsValid() || Radius <= 0.f)
	{
		return;
	}
	HeightField.HeightRange = FMath::Max(HeightField.HeightRange, Height * 1.5f);
	const FVector2D Local = WorldCenter - OriginCm();
	const int32 Range = FMath::CeilToInt(Radius / HeightField.CellSize);
	const int32 Cx = FMath::RoundToInt(Local.X / HeightField.CellSize);
	const int32 Cy = FMath::RoundToInt(Local.Y / HeightField.CellSize);
	for (int32 Y = Cy - Range; Y <= Cy + Range; ++Y)
	{
		for (int32 X = Cx - Range; X <= Cx + Range; ++X)
		{
			if (X < 0 || Y < 0 || X >= HeightField.CountX || Y >= HeightField.CountY)
			{
				continue;
			}
			const float Distance = FVector2D(X * HeightField.CellSize - Local.X, Y * HeightField.CellSize - Local.Y).Size();
			if (Distance > Radius)
			{
				continue;
			}
			// Glocke: in der Mitte volle Hoehe, am Rand null
			const float Rise = Height * 0.5f * (1.f + FMath::Cos(PI * Distance / Radius));
			HeightField.SetSample(X, Y, HeightField.SampleAt(X, Y) + Rise);
		}
	}
}

void UMilWorldDescription::PaintSurfaceRect(FGameplayTag Surface, FVector2D WorldCenter, FVector2D Extent)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	if (!SurfaceMap.IsValid() || !Surface.IsValid())
	{
		return;
	}
	int32 Index = SurfaceMap.Legend.IndexOfByKey(Surface);
	if (Index == INDEX_NONE)
	{
		Index = SurfaceMap.Legend.Add(Surface);
	}
	const FVector2D Local = WorldCenter - OriginCm();
	const int32 X0 = FMath::FloorToInt((Local.X - Extent.X) / SurfaceMap.CellSize);
	const int32 X1 = FMath::FloorToInt((Local.X + Extent.X) / SurfaceMap.CellSize);
	const int32 Y0 = FMath::FloorToInt((Local.Y - Extent.Y) / SurfaceMap.CellSize);
	const int32 Y1 = FMath::FloorToInt((Local.Y + Extent.Y) / SurfaceMap.CellSize);
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			SurfaceMap.SetCell(X, Y, Index);
		}
	}
}

namespace
{
	// Stuetzstellen in einem Umkreis durchlaufen (Rueckruf bekommt Index und Abstand)
	template <typename FuncType>
	void ForEachSampleInRadius(const FMilWorldHeightField& Field, const FVector2D& Local, float Radius, FuncType&& Func)
	{
		if (!Field.IsValid() || Radius <= 0.f)
		{
			return;
		}
		const int32 Range = FMath::CeilToInt(Radius / Field.CellSize);
		const int32 Cx = FMath::RoundToInt(Local.X / Field.CellSize);
		const int32 Cy = FMath::RoundToInt(Local.Y / Field.CellSize);
		for (int32 Y = FMath::Max(0, Cy - Range); Y <= FMath::Min(Field.CountY - 1, Cy + Range); ++Y)
		{
			for (int32 X = FMath::Max(0, Cx - Range); X <= FMath::Min(Field.CountX - 1, Cx + Range); ++X)
			{
				const float Distance = FVector2D(X * Field.CellSize - Local.X, Y * Field.CellSize - Local.Y).Size();
				if (Distance <= Radius)
				{
					Func(X, Y, Distance);
				}
			}
		}
	}
}

void UMilWorldDescription::PaintSurfaceCircle(FGameplayTag Surface, FVector2D WorldCenter, float Radius)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	if (!SurfaceMap.IsValid() || !Surface.IsValid() || Radius <= 0.f)
	{
		return;
	}
	int32 Index = SurfaceMap.Legend.IndexOfByKey(Surface);
	if (Index == INDEX_NONE)
	{
		Index = SurfaceMap.Legend.Add(Surface);
	}
	const FVector2D Local = WorldCenter - OriginCm();
	const int32 Range = FMath::CeilToInt(Radius / SurfaceMap.CellSize);
	const int32 Cx = FMath::FloorToInt(Local.X / SurfaceMap.CellSize);
	const int32 Cy = FMath::FloorToInt(Local.Y / SurfaceMap.CellSize);
	for (int32 Y = Cy - Range; Y <= Cy + Range; ++Y)
	{
		for (int32 X = Cx - Range; X <= Cx + Range; ++X)
		{
			// naechster Punkt des Zellrechtecks zum Kreismittelpunkt: so wird jede beruehrte Zelle gefaerbt
			const FVector2D Min(X * SurfaceMap.CellSize, Y * SurfaceMap.CellSize);
			const FVector2D Max = Min + FVector2D(SurfaceMap.CellSize, SurfaceMap.CellSize);
			const FVector2D Closest(FMath::Clamp(Local.X, Min.X, Max.X), FMath::Clamp(Local.Y, Min.Y, Max.Y));
			if (FVector2D::Distance(Closest, Local) <= Radius)
			{
				SurfaceMap.SetCell(X, Y, Index);
			}
		}
	}
}

void UMilWorldDescription::PaintSurfaceLine(FGameplayTag Surface, const TArray<FVector2D>& Points, float Width)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	for (int32 k = 0; k + 1 < Points.Num(); ++k)
	{
		const float Length = FVector2D::Distance(Points[k], Points[k + 1]);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / FMath::Max(100.f, Width * 0.4f)));
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			PaintSurfaceCircle(Surface, FMath::Lerp(Points[k], Points[k + 1], static_cast<float>(Step) / Steps), Width * 0.5f);
		}
	}
}

void UMilWorldDescription::AddRoad(const TArray<FVector2D>& Points, int32 RoadClass, float Width, bool bGradeTerrain)
{
	if (Points.Num() < 2)
	{
		return;
	}
	FMilWorldRoad Road;
	Road.Points = Points;
	Road.RoadClass = FMath::Clamp(RoadClass, 0, 3);
	Road.Width = Width;
	Roads.Add(Road);
	if (!bGradeTerrain || !HeightField.IsValid())
	{
		return;
	}
	// Trasse planieren: Laengsprofil des Gelaendes abtasten, gleitend mitteln (die Strasse folgt dem Gelaende, nur
	// ohne Buckel und Mulden) und den Streifen daran angleichen - mit Boeschung nach aussen
	const float Half = FMath::Max(200.f, (Width > 0.f ? Width : 700.f) * 0.5f);
	const float Step = FMath::Max(100.f, HeightField.CellSize * 0.5f);
	TArray<FVector2D> Profile;		// abgetastete Punkte
	TArray<float> Heights;
	// Ueber Wasser (2026-11-13): dort steht die Bruecke - das Bett nicht zuschuetten und seine Sohle nicht in die
	// Fahrbahnhoehe mitteln (vorher war der Bach unter der Bruecke der Talkarte bis auf 28 cm aufgefuellt)
	TArray<bool> OverWater;
	static const FGameplayTag WaterTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	auto IsWaterSurface = [this](const FVector& At) { return WaterTag.IsValid() && SurfaceAt(At) == WaterTag; };
	for (int32 k = 0; k + 1 < Points.Num(); ++k)
	{
		const float Length = FVector2D::Distance(Points[k], Points[k + 1]);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / Step));
		for (int32 n = (k == 0 ? 0 : 1); n <= Steps; ++n)
		{
			const FVector2D Point = FMath::Lerp(Points[k], Points[k + 1], static_cast<float>(n) / Steps);
			Profile.Add(Point);
			Heights.Add(HeightAt(FVector(Point.X, Point.Y, 0.f)));
			OverWater.Add(IsWaterSurface(FVector(Point.X, Point.Y, 0.f)));
		}
	}
	// gleitendes Mittel ueber rund 100 m Strecke
	const int32 Window = FMath::Clamp(FMath::RoundToInt(10000.f / Step), 1, 32);
	TArray<float> Smoothed;
	Smoothed.SetNumUninitialized(Heights.Num());
	for (int32 n = 0; n < Heights.Num(); ++n)
	{
		float Sum = 0.f;
		int32 Count = 0;
		for (int32 m = FMath::Max(0, n - Window); m <= FMath::Min(Heights.Num() - 1, n + Window); ++m)
		{
			if (!OverWater[m])
			{
				Sum += Heights[m];
				++Count;
			}
		}
		Smoothed[n] = Count > 0 ? Sum / Count : Heights[n];
	}
	for (int32 n = 0; n < Profile.Num(); ++n)
	{
		const float Target = Smoothed[n];
		const FVector2D Local = Profile[n] - OriginCm();
		ForEachSampleInRadius(HeightField, Local, Half * 2.f, [this, Target, Half, &IsWaterSurface](int32 X, int32 Y, float Distance)
		{
			if (IsWaterSurface(FVector(OriginCm().X + X * HeightField.CellSize, OriginCm().Y + Y * HeightField.CellSize, 0.f)))
			{
				return;	// Bett unter der Bruecke bleibt
			}
			// in der Fahrbahn voll, daneben auslaufend (Boeschung)
			const float Weight = Distance <= Half ? 1.f : FMath::Clamp(1.f - (Distance - Half) / Half, 0.f, 1.f);
			HeightField.SetSample(X, Y, FMath::Lerp(HeightField.SampleAt(X, Y), Target, Weight));
		});
	}
}

int32 UMilWorldDescription::AddRiver(const TArray<FVector2D>& Points, float Width, float Depth)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	if (Points.Num() < 2 || !HeightField.IsValid() || Width <= 0.f)
	{
		return 0;
	}
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	const float Half = Width * 0.5f;
	int32 Changed = 0;
	// Bett schneiden: V-Profil, in der Mitte Depth tief, am Ufer auslaufend; die Sohle faellt mit dem Gelaende
	for (int32 k = 0; k + 1 < Points.Num(); ++k)
	{
		const FVector2D A = Points[k], B = Points[k + 1];
		const float Length = FVector2D::Distance(A, B);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / FMath::Max(100.f, HeightField.CellSize * 0.5f)));
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const float Alpha = static_cast<float>(Step) / Steps;
			const FVector2D Point = FMath::Lerp(A, B, Alpha);
			const float Bed = HeightAt(FVector(Point.X, Point.Y, 0.f)) - Depth;
			const FVector2D Local = Point - OriginCm();
			ForEachSampleInRadius(HeightField, Local, Half, [this, Bed, Half, Depth, &Changed](int32 X, int32 Y, float Distance)
			{
				const float Wanted = Bed + Depth * FMath::Square(Distance / Half);	// Mitte am tiefsten
				if (HeightField.SampleAt(X, Y) > Wanted)
				{
					HeightField.SetSample(X, Y, Wanted);
					++Changed;
				}
			});
		}
	}
	if (Water.IsValid())
	{
		PaintSurfaceLine(Water, Points, Width);
	}
	return Changed;
}

void UMilWorldDescription::AddStructure(UMilStructureDefinition* Definition, FVector2D WorldLocation, float Yaw)
{
	if (!Definition)
	{
		return;
	}
	FMilWorldStructure Entry;
	Entry.Definition = Definition;
	Entry.Location = WorldLocation;
	Entry.Yaw = Yaw;
	Structures.Add(Entry);
}

void UMilWorldDescription::AddToStructureGrid(int32 Index) const
{
	const UMilStructureDefinition* Definition = Structures[Index].Definition.LoadSynchronous();
	if (!Definition)
	{
		return;
	}
	const FVector2D At = Structures[Index].Location;
	const float Reach = static_cast<float>(Definition->HalfExtent.Size());
	const FIntPoint Min(FMath::FloorToInt((At.X - Reach) / StructureGridCellCm), FMath::FloorToInt((At.Y - Reach) / StructureGridCellCm));
	const FIntPoint Max(FMath::FloorToInt((At.X + Reach) / StructureGridCellCm), FMath::FloorToInt((At.Y + Reach) / StructureGridCellCm));
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			StructureGrid.FindOrAdd(FIntPoint(X, Y)).Add(Index);
		}
	}
}

void UMilWorldDescription::SyncStructureGrid() const
{
	if (StructureGridCount > Structures.Num())
	{
		StructureGrid.Reset();	// Bauwerke wurden entfernt oder die Beschreibung neu geladen
		StructureGridCount = 0;
	}
	for (; StructureGridCount < Structures.Num(); ++StructureGridCount)
	{
		AddToStructureGrid(StructureGridCount);
	}
}

int32 UMilWorldDescription::FindOverlappingStructure(UMilStructureDefinition* Definition, FVector2D WorldLocation, float Yaw, float Tolerance) const
{
	if (!Definition)
	{
		return INDEX_NONE;
	}
	SyncStructureGrid();
	const float Reach = static_cast<float>(Definition->HalfExtent.Size());
	const FIntPoint Min(FMath::FloorToInt((WorldLocation.X - Reach) / StructureGridCellCm), FMath::FloorToInt((WorldLocation.Y - Reach) / StructureGridCellCm));
	const FIntPoint Max(FMath::FloorToInt((WorldLocation.X + Reach) / StructureGridCellCm), FMath::FloorToInt((WorldLocation.Y + Reach) / StructureGridCellCm));
	TSet<int32> Seen;
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			const TArray<int32>* Cell = StructureGrid.Find(FIntPoint(X, Y));
			if (!Cell)
			{
				continue;
			}
			for (const int32 Index : *Cell)
			{
				bool bAlready = false;
				Seen.Add(Index, &bAlready);
				if (bAlready)
				{
					continue;	// grosse Bauwerke liegen in mehreren Zellen
				}
				const UMilStructureDefinition* Other = Structures[Index].Definition.LoadSynchronous();
				if (!Other)
				{
					continue;
				}
				const float Depth = MilSim::Structure::OverlapDepth(WorldLocation, Yaw, Definition->HalfExtent,
					Structures[Index].Location, Structures[Index].Yaw, Other->HalfExtent);
				if (Depth > Tolerance)
				{
					return Index;
				}
			}
		}
	}
	return INDEX_NONE;
}

int32 UMilWorldDescription::PlaceSettlement(UMilSettlementBlock* Block, FVector2D WorldCenter, float Yaw, bool bFlatten, bool bSkipWater)
{
	if (!Block)
	{
		return 0;
	}
	static const FGameplayTag WaterSurface = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	if (bFlatten)
	{
		FlattenArea(WorldCenter, FMath::Max(Block->HalfExtent.X, Block->HalfExtent.Y) * 1.2f);
	}
	const FVector Origin(WorldCenter.X, WorldCenter.Y, 0.f);
	int32 Count = 0;
	for (const FMilSettlementEntry& Entry : Block->Entries)
	{
		const FTransform Transform = MilSim::Settlement::EntryTransform(Origin, Yaw, Entry.Offset, Entry.Yaw);
		const FVector2D At(Transform.GetLocation().X, Transform.GetLocation().Y);
		if (bSkipWater && WaterSurface.IsValid() && SurfaceAt(FVector(At.X, At.Y, 0.f)) == WaterSurface)
		{
			continue;	// kein Gebaeude ins Wasser (Generator W-M6)
		}
		// Kein Gebaeude in ein anderes setzen: Bausteine koennen sich ueberlappen, wenn zwei Orte dicht beieinander
		// liegen. Seit die Gebaeude aus Bauteilen bestehen, faellt das sofort auf (Spieltest 2026-10-25).
		// Geprueft wird der gedrehte Grundriss, nicht ein Kreis um die Diagonale (Spieltest 2026-11-02): Die
		// alte Kreisnaeherung liess um eine Lagerhalle 34 m frei, obwohl sie nur 10 m tief ist - dort fielen
		// Nachbargebaeude aus und die Ortschaft bekam Luecken.
		if (FindOverlappingStructure(const_cast<UMilStructureDefinition*>(Entry.Structure.Get()),
			At, static_cast<float>(Transform.Rotator().Yaw)) != INDEX_NONE)
		{
			continue;
		}
		AddStructure(const_cast<UMilStructureDefinition*>(Entry.Structure.Get()), At, Transform.Rotator().Yaw);
		++Count;
	}
	// Strassenstreifen des Bausteins als Ortsstrassen
	const float Radians = FMath::DegreesToRadians(Yaw);
	const float Cos = FMath::Cos(Radians), Sin = FMath::Sin(Radians);
	for (const FMilSettlementRoad& Road : Block->Roads)
	{
		const FVector2D RoadCenter(WorldCenter.X + Cos * Road.Offset.X - Sin * Road.Offset.Y,
			WorldCenter.Y + Sin * Road.Offset.X + Cos * Road.Offset.Y);
		const float RoadYaw = FMath::DegreesToRadians(Yaw + Road.Yaw);
		const FVector2D Along(FMath::Cos(RoadYaw) * Road.HalfExtent.X, FMath::Sin(RoadYaw) * Road.HalfExtent.X);
		AddRoad({ RoadCenter - Along, RoadCenter + Along }, 2, Road.HalfExtent.Y * 2.f, false);
	}
	return Count;
}

void UMilWorldDescription::FlattenArea(FVector2D WorldCenter, float Radius, float Height)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	if (!HeightField.IsValid() || Radius <= 0.f)
	{
		return;
	}
	const FVector2D Local = WorldCenter - OriginCm();
	float Target = Height;
	if (Target < 0.f)
	{
		double Sum = 0.0;
		int32 Count = 0;
		ForEachSampleInRadius(HeightField, Local, Radius, [this, &Sum, &Count](int32 X, int32 Y, float)
		{
			Sum += HeightField.SampleAt(X, Y);
			++Count;
		});
		if (Count == 0)
		{
			return;
		}
		Target = static_cast<float>(Sum / Count);
	}
	// innen eben, zum Rand hin auslaufend
	ForEachSampleInRadius(HeightField, Local, Radius * 1.5f, [this, Target, Radius](int32 X, int32 Y, float Distance)
	{
		const float Weight = Distance <= Radius ? 1.f : FMath::Clamp(1.f - (Distance - Radius) / (Radius * 0.5f), 0.f, 1.f);
		HeightField.SetSample(X, Y, FMath::Lerp(HeightField.SampleAt(X, Y), Target, Weight));
	});
}

void UMilWorldDescription::SmoothArea(FVector2D WorldCenter, float Radius, int32 Iterations)
{
	InvalidateCoarseCache();	// Grobweg-Kosten neu (Spieltest 2026-11-16)
	if (!HeightField.IsValid() || Radius <= 0.f)
	{
		return;
	}
	const FVector2D Local = WorldCenter - OriginCm();
	for (int32 Pass = 0; Pass < FMath::Max(1, Iterations); ++Pass)
	{
		TArray<TTuple<int32, int32, float>> Updates;
		ForEachSampleInRadius(HeightField, Local, Radius, [this, &Updates](int32 X, int32 Y, float)
		{
			const float Average = 0.2f * (HeightField.SampleAt(X, Y) + HeightField.SampleAt(X - 1, Y) + HeightField.SampleAt(X + 1, Y)
				+ HeightField.SampleAt(X, Y - 1) + HeightField.SampleAt(X, Y + 1));
			Updates.Add(MakeTuple(X, Y, Average));
		});
		for (const TTuple<int32, int32, float>& Update : Updates)
		{
			HeightField.SetSample(Update.Get<0>(), Update.Get<1>(), Update.Get<2>());
		}
	}
}

void UMilWorldDescription::SetZone(int32 Side, FVector2D WorldCenter, FVector2D Extent, FText ZoneName, float Yaw)
{
	FMilWorldZone Zone;
	Zone.Side = Side;
	Zone.Center = WorldCenter;
	Zone.Extent = Extent;
	Zone.Yaw = Yaw;
	Zone.DisplayName = ZoneName;
	if (Side >= 0)
	{
		if (FMilWorldZone* Existing = Zones.FindByPredicate([Side](const FMilWorldZone& Z) { return Z.Side == Side; }))
		{
			*Existing = Zone;
			return;
		}
	}
	Zones.Add(Zone);
}

int32 UMilWorldDescription::AddDepot(int32 Side, FVector2D WorldLocation, const TArray<FMilInventoryItem>& Stock, float Radius)
{
	const float UseRadius = FMath::Max(Radius, 100.f);
	// Versetzen statt verdoppeln (s. Kopfdatei)
	for (int32 d = 0; d < Depots.Num(); ++d)
	{
		if (Depots[d].Side == Side && FVector2D::Distance(Depots[d].Location, WorldLocation) <= Depots[d].Radius)
		{
			Depots[d].Location = WorldLocation;
			Depots[d].Radius = UseRadius;
			Depots[d].Stock = Stock;
			return d;
		}
	}
	FMilWorldDepot& Depot = Depots.AddDefaulted_GetRef();
	Depot.Side = Side;
	Depot.Location = WorldLocation;
	Depot.Radius = UseRadius;
	Depot.Stock = Stock;
	// Namen zaehlen je Seite, damit Meldungen ("Depot Blau 2 eingenommen") eindeutig sind
	int32 Number = 0;
	for (const FMilWorldDepot& Other : Depots)
	{
		Number += Other.Side == Side ? 1 : 0;
	}
	Depot.DisplayName = FText::FromString(FString::Printf(TEXT("Depot %s %d"), Side == 0 ? TEXT("Blau") : TEXT("Rot"), Number));
	return Depots.Num() - 1;
}

bool UMilWorldDescription::RemoveDepotAt(FVector2D WorldLocation, float Tolerance)
{
	int32 Best = INDEX_NONE;
	double BestDistance = Tolerance;
	for (int32 d = 0; d < Depots.Num(); ++d)
	{
		const double Distance = FVector2D::Distance(Depots[d].Location, WorldLocation);
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = d;
		}
	}
	if (Best == INDEX_NONE)
	{
		return false;
	}
	Depots.RemoveAt(Best);
	return true;
}

int32 UMilWorldDescription::AddFortification(UMilStructureDefinition* Definition, const TArray<FVector2D>& Points, float Yaw, int32 Side, bool bFlip,
	bool bOver)
{
	if (!Definition || Points.IsEmpty())
	{
		return INDEX_NONE;
	}
	FMilWorldFortification& Entry = Fortifications.AddDefaulted_GetRef();
	Entry.Definition = Definition;
	Entry.Points = Points;
	Entry.Yaw = Yaw;
	Entry.Side = FMath::Clamp(Side, -1, 1);
	Entry.bFlip = bFlip;
	Entry.bOver = bOver;
	return Fortifications.Num() - 1;
}

int32 UMilWorldDescription::AddMinefield(int32 Side, FVector2D WorldCenter, FVector2D HalfExtent, float Yaw, int32 Mines, bool bAntiPersonnel)
{
	FMilWorldMinefield& Entry = Minefields.AddDefaulted_GetRef();
	Entry.Side = FMath::Clamp(Side, 0, 1);
	Entry.Center = WorldCenter;
	Entry.HalfExtent = FVector2D(FMath::Max(HalfExtent.X, 500.0), FMath::Max(HalfExtent.Y, 500.0));
	Entry.Yaw = Yaw;
	Entry.Mines = FMath::Max(1, Mines);
	Entry.bAntiPersonnel = bAntiPersonnel;
	return Minefields.Num() - 1;
}

bool UMilWorldDescription::RemoveFortificationAt(FVector2D WorldLocation, float Tolerance)
{
	// Minenfeld unter dem Ort zuerst (Flaeche, im eigenen System des Feldes)
	for (int32 m = Minefields.Num() - 1; m >= 0; --m)
	{
		const FMilWorldMinefield& Field = Minefields[m];
		const FVector2D Local = (WorldLocation - Field.Center).GetRotated(-Field.Yaw);
		if (FMath::Abs(Local.X) <= Field.HalfExtent.X && FMath::Abs(Local.Y) <= Field.HalfExtent.Y)
		{
			Minefields.RemoveAt(m);
			return true;
		}
	}
	int32 Best = INDEX_NONE;
	double BestDistance = Tolerance;
	for (int32 f = 0; f < Fortifications.Num(); ++f)
	{
		const TArray<FVector2D>& Points = Fortifications[f].Points;
		double Distance = Points.IsEmpty() ? TNumericLimits<double>::Max() : FVector2D::Distance(Points[0], WorldLocation);
		for (int32 p = 0; p + 1 < Points.Num(); ++p)
		{
			const FVector Closest = FMath::ClosestPointOnSegment(FVector(WorldLocation, 0.0), FVector(Points[p], 0.0), FVector(Points[p + 1], 0.0));
			Distance = FMath::Min(Distance, FVector2D::Distance(FVector2D(Closest), WorldLocation));
		}
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = f;
		}
	}
	if (Best == INDEX_NONE)
	{
		return false;
	}
	Fortifications.RemoveAt(Best);
	return true;
}

void UMilWorldDescription::ClearZones()
{
	Zones.Reset();
}

FPrimaryAssetId UMilWorldDescription::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

namespace MilSim::World
{
	float TravelCost(float SlopeDegrees, bool bRoad, bool bWater, bool bForest, bool bMud, float MaxSlopeDegrees)
	{
		if (bWater)
		{
			return 0.f;		// ohne Bruecke unpassierbar (Bruecken kennt die Feinplanung ueber das Navmesh)
		}
		const float Slope = FMath::Abs(SlopeDegrees);
		if (Slope > MaxSlopeDegrees)
		{
			return 0.f;
		}
		if (bRoad)
		{
			return RoadCost;	// Strassen sind billig, auch am Hang
		}
		float Cost = 1.f + 2.f * Slope / FMath::Max(1.f, MaxSlopeDegrees);
		if (bForest)
		{
			Cost *= 2.f;
		}
		if (bMud)
		{
			Cost *= 1.8f;
		}
		return Cost;
	}

	float SlopeSpeedFactor(float SlopeDegrees, float MaxSlopeDegrees, bool bTracked)
	{
		const float Slope = FMath::Abs(SlopeDegrees);
		const float Max = FMath::Max(FlatSlopeDegrees + 1.f, MaxSlopeDegrees);
		if (Slope <= FlatSlopeDegrees)
		{
			return 1.f;
		}
		if (Slope > Max)
		{
			return 0.f;	// zu steil
		}
		const float Steep = bTracked ? SteepSpeedFactorTracked : SteepSpeedFactorWheeled;
		return FMath::Lerp(1.f, Steep, (Slope - FlatSlopeDegrees) / (Max - FlatSlopeDegrees));
	}
}
