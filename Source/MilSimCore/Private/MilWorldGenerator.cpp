#include "MilWorldGenerator.h"
#include "MilWorldDescription.h"
#include "MilGridPath.h"
#include "MilRoadNetworkCheck.h"
#include "MilSettlement.h"
#include "MilStructure.h"
#include "MilSimLog.h"
#include "MilLoadProgress.h"

namespace MilSim::WorldGen
{
	namespace
	{
		// Hash einer Gitterstelle -> [0, 1); reproduzierbar, ohne Zustand
		float Hash(int32 Seed, int32 X, int32 Y)
		{
			uint32 H = static_cast<uint32>(Seed) * 374761393u;
			H += static_cast<uint32>(X) * 668265263u;
			H += static_cast<uint32>(Y) * 2147483647u;
			H = (H ^ (H >> 13)) * 1274126177u;
			H = H ^ (H >> 16);
			return static_cast<float>(H & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
		}

		float Smooth(float T)
		{
			return T * T * (3.f - 2.f * T);
		}
	}

	float Noise2D(int32 Seed, float X, float Y)
	{
		const int32 X0 = FMath::FloorToInt(X), Y0 = FMath::FloorToInt(Y);
		const float Fx = Smooth(X - X0), Fy = Smooth(Y - Y0);
		const float V00 = Hash(Seed, X0, Y0), V10 = Hash(Seed, X0 + 1, Y0);
		const float V01 = Hash(Seed, X0, Y0 + 1), V11 = Hash(Seed, X0 + 1, Y0 + 1);
		return FMath::Lerp(FMath::Lerp(V00, V10, Fx), FMath::Lerp(V01, V11, Fx), Fy) * 2.f - 1.f;
	}

	float Fractal2D(int32 Seed, float X, float Y, int32 Octaves)
	{
		float Sum = 0.f, Amplitude = 1.f, Total = 0.f, Frequency = 1.f;
		for (int32 Octave = 0; Octave < FMath::Max(1, Octaves); ++Octave)
		{
			Sum += Amplitude * Noise2D(Seed + Octave * 7919, X * Frequency, Y * Frequency);
			Total += Amplitude;
			Amplitude *= 0.5f;
			Frequency *= 2.f;
		}
		return Sum / FMath::Max(KINDA_SMALL_NUMBER, Total);
	}

	int32 FillSinks(const TArray<float>& Heights, int32 CountX, int32 CountY, TArray<float>& OutFilled)
	{
		// Priority Flood (Barnes u. a.): vom Rand her mit einer Vorrangliste nach innen fluten. Jede Zelle bekommt
		// mindestens die Hoehe, mit der das Wasser sie von aussen erreicht, plus ein winziges Gefaelle. Das Verfahren
		// ist exakt und braucht einen Durchgang - die fruehere iterative Fassung konvergierte auf grossen Karten nicht.
		const float Epsilon = 0.1f;		// 1 mm je Zelle, damit Wasser weiterlaeuft
		const int32 Num = CountX * CountY;
		OutFilled.SetNumUninitialized(Num);
		TArray<uint8> Visited;
		Visited.Init(0, Num);
		struct FEntry { float Height; int32 Index; };
		auto Less = [](const FEntry& A, const FEntry& B) { return A.Height != B.Height ? A.Height < B.Height : A.Index < B.Index; };
		TArray<FEntry> Queue;
		Queue.Reserve(2 * (CountX + CountY));
		auto Push = [&](int32 Index)
		{
			Visited[Index] = 1;
			OutFilled[Index] = Heights[Index];
			Queue.HeapPush({ Heights[Index], Index }, Less);
		};
		for (int32 X = 0; X < CountX; ++X)
		{
			Push(X);
			Push((CountY - 1) * CountX + X);
		}
		for (int32 Y = 1; Y + 1 < CountY; ++Y)
		{
			Push(Y * CountX);
			Push(Y * CountX + CountX - 1);
		}
		static const int32 Dx[] = { 1, -1, 0, 0, 1, 1, -1, -1 };
		static const int32 Dy[] = { 0, 0, 1, -1, 1, -1, 1, -1 };
		while (!Queue.IsEmpty())
		{
			FEntry Current;
			Queue.HeapPop(Current, Less);
			const int32 X = Current.Index % CountX, Y = Current.Index / CountX;
			for (int32 n = 0; n < 8; ++n)
			{
				const int32 Nx = X + Dx[n], Ny = Y + Dy[n];
				if (Nx < 0 || Ny < 0 || Nx >= CountX || Ny >= CountY)
				{
					continue;
				}
				const int32 Neighbour = Ny * CountX + Nx;
				if (Visited[Neighbour])
				{
					continue;
				}
				Visited[Neighbour] = 1;
				OutFilled[Neighbour] = FMath::Max(Heights[Neighbour], OutFilled[Current.Index] + Epsilon);
				Queue.HeapPush({ OutFilled[Neighbour], Neighbour }, Less);
			}
		}
		int32 Raised = 0;
		for (int32 Index = 0; Index < Num; ++Index)
		{
			Raised += OutFilled[Index] > Heights[Index] + KINDA_SMALL_NUMBER ? 1 : 0;
		}
		return Raised;
	}

	void FlowAccumulation(const TArray<float>& Filled, int32 CountX, int32 CountY, TArray<int32>& OutDownstream, TArray<int32>& OutFlow)
	{
		static const int32 Dx[] = { 1, -1, 0, 0, 1, 1, -1, -1 };
		static const int32 Dy[] = { 0, 0, 1, -1, 1, -1, 1, -1 };
		static const float Length[] = { 1.f, 1.f, 1.f, 1.f, UE_SQRT_2, UE_SQRT_2, UE_SQRT_2, UE_SQRT_2 };
		const int32 Num = CountX * CountY;
		OutDownstream.SetNumUninitialized(Num);
		OutFlow.Init(1, Num);
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const int32 X = Index % CountX, Y = Index / CountX;
			if (X == 0 || Y == 0 || X == CountX - 1 || Y == CountY - 1)
			{
				OutDownstream[Index] = INDEX_NONE;	// Rand: Wasser verlaesst die Karte
				continue;
			}
			int32 Best = INDEX_NONE;
			float BestSlope = 0.f;
			for (int32 n = 0; n < 8; ++n)
			{
				const int32 Neighbour = (Y + Dy[n]) * CountX + (X + Dx[n]);
				const float Slope = (Filled[Index] - Filled[Neighbour]) / Length[n];
				if (Slope > BestSlope)
				{
					BestSlope = Slope;
					Best = Neighbour;
				}
			}
			OutDownstream[Index] = Best;
		}
		// Zellen von hoch nach tief abarbeiten: dann ist jede Zelle fertig, bevor ihr Abfluss sie braucht
		TArray<int32> Order;
		Order.SetNumUninitialized(Num);
		for (int32 Index = 0; Index < Num; ++Index)
		{
			Order[Index] = Index;
		}
		Order.Sort([&Filled](int32 A, int32 B) { return Filled[A] != Filled[B] ? Filled[A] > Filled[B] : A < B; });
		for (const int32 Index : Order)
		{
			const int32 Down = OutDownstream[Index];
			if (Down != INDEX_NONE)
			{
				OutFlow[Down] += OutFlow[Index];
			}
		}
	}
}

namespace
{
	// Tropfenerosion (vereinfachtes Standardverfahren): ein Tropfen laeuft bergab, nimmt Material auf und legt es
	// wieder ab, wenn es flacher wird. Reproduzierbar ueber den Startwert.
	void ErodeDroplets(TArray<float>& Heights, int32 CountX, int32 CountY, float CellSize, int32 Seed, int32 Droplets)
	{
		if (Droplets <= 0)
		{
			return;
		}
		FRandomStream Random(Seed);
		const float Inertia = 0.05f, Capacity = 4.f, Erode = 0.3f, Deposit = 0.3f, Evaporate = 0.02f, Gravity = 4.f;
		const int32 MaxSteps = 64;
		auto HeightAndGradient = [&](float Px, float Py, float& OutHeight, float& OutGx, float& OutGy)
		{
			const int32 X = FMath::Clamp(FMath::FloorToInt(Px), 0, CountX - 2);
			const int32 Y = FMath::Clamp(FMath::FloorToInt(Py), 0, CountY - 2);
			const float Fx = Px - X, Fy = Py - Y;
			const float H00 = Heights[Y * CountX + X], H10 = Heights[Y * CountX + X + 1];
			const float H01 = Heights[(Y + 1) * CountX + X], H11 = Heights[(Y + 1) * CountX + X + 1];
			OutGx = (H10 - H00) * (1.f - Fy) + (H11 - H01) * Fy;
			OutGy = (H01 - H00) * (1.f - Fx) + (H11 - H10) * Fx;
			OutHeight = FMath::Lerp(FMath::Lerp(H00, H10, Fx), FMath::Lerp(H01, H11, Fx), Fy);
		};
		auto Change = [&](float Px, float Py, float Amount)
		{
			const int32 X = FMath::Clamp(FMath::FloorToInt(Px), 0, CountX - 2);
			const int32 Y = FMath::Clamp(FMath::FloorToInt(Py), 0, CountY - 2);
			const float Fx = Px - X, Fy = Py - Y;
			Heights[Y * CountX + X] += Amount * (1.f - Fx) * (1.f - Fy);
			Heights[Y * CountX + X + 1] += Amount * Fx * (1.f - Fy);
			Heights[(Y + 1) * CountX + X] += Amount * (1.f - Fx) * Fy;
			Heights[(Y + 1) * CountX + X + 1] += Amount * Fx * Fy;
		};
		for (int32 Drop = 0; Drop < Droplets; ++Drop)
		{
			float Px = Random.FRandRange(1.f, CountX - 2.f);
			float Py = Random.FRandRange(1.f, CountY - 2.f);
			float Dx = 0.f, Dy = 0.f, Speed = 1.f, Water = 1.f, Sediment = 0.f;
			for (int32 Step = 0; Step < MaxSteps; ++Step)
			{
				float Height = 0.f, Gx = 0.f, Gy = 0.f;
				HeightAndGradient(Px, Py, Height, Gx, Gy);
				Dx = Dx * Inertia - Gx * (1.f - Inertia);
				Dy = Dy * Inertia - Gy * (1.f - Inertia);
				const float Len = FMath::Sqrt(Dx * Dx + Dy * Dy);
				if (Len <= KINDA_SMALL_NUMBER)
				{
					break;
				}
				Dx /= Len;
				Dy /= Len;
				const float Nx = Px + Dx, Ny = Py + Dy;
				if (Nx < 1.f || Ny < 1.f || Nx >= CountX - 2.f || Ny >= CountY - 2.f)
				{
					break;
				}
				float NewHeight = 0.f, Ngx = 0.f, Ngy = 0.f;
				HeightAndGradient(Nx, Ny, NewHeight, Ngx, Ngy);
				const float Delta = NewHeight - Height;	// < 0 = bergab
				const float MaxLoad = FMath::Max(-Delta, 0.01f) * Speed * Water * Capacity;
				if (Sediment > MaxLoad || Delta > 0.f)
				{
					// zu viel Fracht bzw. bergauf: ablegen (fuellt Mulden)
					const float Drop2 = Delta > 0.f ? FMath::Min(Delta, Sediment) : (Sediment - MaxLoad) * Deposit;
					Change(Px, Py, Drop2);
					Sediment -= Drop2;
				}
				else
				{
					const float Taken = FMath::Min((MaxLoad - Sediment) * Erode, -Delta);
					Change(Px, Py, -Taken);
					Sediment += Taken;
				}
				Speed = FMath::Sqrt(FMath::Max(0.f, Speed * Speed + (-Delta) * Gravity));
				Water *= (1.f - Evaporate);
				Px = Nx;
				Py = Ny;
				if (Water < 0.01f)
				{
					break;
				}
			}
		}
	}
}

FMilWorldGenReport UMilWorldGenerator::GenerateReliefAndWater(UMilWorldDescription* World, const FMilWorldGenParams& Params)
{
	FMilWorldGenReport Report;
	if (!World)
	{
		return Report;
	}
	const double Start = FPlatformTime::Seconds();
	static const FGameplayTag Terrain = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false);
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);

	// 1. Raster
	World->InitGrid(Params.SizeMetersX, Params.SizeMetersY, Params.CellSizeMeters, Params.SurfaceCellSizeMeters, Terrain);
	FMilWorldHeightField& Field = World->HeightField;
	const int32 CountX = Field.CountX, CountY = Field.CountY;
	if (CountX < 8 || CountY < 8)
	{
		return Report;
	}

	// 2. Grundform aus mehrlagigem Rauschen; Gelaendeart bestimmt Hoehe und Wellenlaenge
	float Amplitude = Params.AmplitudeMeters;
	float Wavelength = Params.WavelengthMeters;
	int32 Octaves = 5;
	switch (Params.TerrainKind)
	{
	case EMilTerrainKind::Flat:
		Amplitude = Amplitude > 0.f ? Amplitude : 25.f;
		Wavelength = Wavelength > 0.f ? Wavelength : 2500.f;
		Octaves = 4;
		break;
	case EMilTerrainKind::Highland:
		Amplitude = Amplitude > 0.f ? Amplitude : 220.f;
		Wavelength = Wavelength > 0.f ? Wavelength : 2000.f;
		Octaves = 6;
		break;
	default:
		Amplitude = Amplitude > 0.f ? Amplitude : 80.f;
		Wavelength = Wavelength > 0.f ? Wavelength : 1800.f;
		break;
	}
	const float AmplitudeCm = Amplitude * 100.f;
	const float WavelengthCm = FMath::Max(10000.f, Wavelength * 100.f);
	TArray<float> Heights;
	Heights.SetNumUninitialized(CountX * CountY);
	for (int32 Y = 0; Y < CountY; ++Y)
	{
		for (int32 X = 0; X < CountX; ++X)
		{
			const float Wx = X * Field.CellSize / WavelengthCm;
			const float Wy = Y * Field.CellSize / WavelengthCm;
			float Value = MilSim::WorldGen::Fractal2D(Params.Seed, Wx, Wy, Octaves);
			if (Params.TerrainKind == EMilTerrainKind::Flat)
			{
				Value = FMath::Sign(Value) * FMath::Pow(FMath::Abs(Value), 1.6f);	// Flachland: Spitzen abflachen
			}
			Heights[Y * CountX + X] = AmplitudeCm * (0.5f + 0.5f * Value);
		}
	}

	// 2b. Kueste (B-M1): Das Land faellt nach Westen zum Meer ab. Der Meeresspiegel liegt auf 0, der Meeresboden
	//     darunter - damit steht die Wassertiefe im Relief und braucht keine zweite Datenschicht
	//     (Entscheidung CONCEPT_SEA.md Paragraph 10 Nr. 1). Die Kuestenlinie bekommt eine weiche Welle, damit sie
	//     nicht schnurgerade verlaeuft.
	if (Params.SeaFraction > 0.f)
	{
		const float MapWidth = (CountX - 1) * Field.CellSize;
		const float ShoreAt = MapWidth * Params.SeaFraction;
		const float DepthCm = Params.SeaDepthMeters * 100.f;
		const float BeachCm = FMath::Max(Params.BeachWidthMeters * 100.f, Field.CellSize);
		const float Wobble = FMath::Min(ShoreAt * 0.25f, 20000.f);	// Welle der Kuestenlinie
		for (int32 Y = 0; Y < CountY; ++Y)
		{
			// Lage der Kuestenlinie in dieser Zeile
			const float Noise = MilSim::WorldGen::Fractal2D(Params.Seed + 7717, 0.f, Y * Field.CellSize / 180000.f, 3);
			const float Shore = ShoreAt + Noise * Wobble;
			for (int32 X = 0; X < CountX; ++X)
			{
				const float At = X * Field.CellSize;
				float& Height = Heights[Y * CountX + X];
				if (At < Shore)
				{
					// Meeresboden: vom Ufer zum Rand immer tiefer. Der Anstieg ist ueberlinear, damit vor dem
					// Strand ein breiter flacher Saum liegt - dort landen Boote an, und nur groessere Schiffe
					// brauchen das tiefere Fahrwasser weiter draussen (Tiefgang, B-M1).
					const float Toward = FMath::Clamp((Shore - At) / FMath::Max(Shore, 1.f), 0.f, 1.f);
					Height = -DepthCm * FMath::Pow(Toward, 1.8f);
				}
				else
				{
					// Land: steigt vom Strand an; der Strandstreifen bleibt flach
					const float Inland = At - Shore;
					const float Rise = FMath::Clamp((Inland - BeachCm) / FMath::Max(MapWidth * 0.25f, 1.f), 0.f, 1.f);
					Height = FMath::Lerp(20.f, Height, Rise);
				}
			}
		}
		Report.SeaLevelCm = 0.f;
	}

	// 3. Erosion: Taeler und Rinnen entstehen
	const float AreaSqKm = (Params.SizeMetersX / 1000.f) * (Params.SizeMetersY / 1000.f);
	// Deckel: auf sehr grossen Karten wuerde die Tropfenzahl sonst ins Unermessliche wachsen (20 x 40 km mit
	// 20 000 Tropfen je Quadratkilometer waeren 16 Millionen Laeufe). Die Erosion wird dort entsprechend grober.
	const int32 Droplets = FMath::Clamp(FMath::RoundToInt(Params.DropletsPerSqKm * AreaSqKm), 0, MaxDroplets);
	ErodeDroplets(Heights, CountX, CountY, Field.CellSize, Params.Seed + 101, Droplets);

	// 4. Senken fuellen und Abfluss bestimmen
	TArray<float> Filled;
	Report.FilledSinks = MilSim::WorldGen::FillSinks(Heights, CountX, CountY, Filled);
	TArray<int32> Downstream, Flow;
	MilSim::WorldGen::FlowAccumulation(Filled, CountX, CountY, Downstream, Flow);

	// 5. Senken sortieren: kleine Becken werden Seen, grosse werden entwaessert (sonst versinkt die halbe Karte,
	//    denn eine weite Mulde fuellt sich bis zur Schwelle). Beim Entwaessern wird der Abflussweg eingeschnitten.
	const int32 FlowThreshold = FMath::Max(16, FMath::RoundToInt(Params.RiverThreshold * CountX * CountY));
	const float LakeDepthCm = Params.LakeMinDepthMeters * 100.f;
	const int32 MaxLakeCells = FMath::Max(16, FMath::RoundToInt(MaxLakeAreaSqKm * 1000000.f / FMath::Square(Field.CellSize / 100.f)));
	TArray<uint8> IsLake;
	IsLake.Init(0, CountX * CountY);
	{
		TArray<uint8> Seen;
		Seen.Init(0, CountX * CountY);
		TArray<int32> Component, Stack;
		static const int32 Dx[] = { 1, -1, 0, 0 };
		static const int32 Dy[] = { 0, 0, 1, -1 };
		for (int32 First = 0; First < Heights.Num(); ++First)
		{
			if (Seen[First] || Filled[First] <= Heights[First] + KINDA_SMALL_NUMBER)
			{
				continue;
			}
			// zusammenhaengendes Becken einsammeln
			Component.Reset();
			Stack.Reset();
			Stack.Add(First);
			Seen[First] = 1;
			while (!Stack.IsEmpty())
			{
				const int32 Index = Stack.Pop();
				Component.Add(Index);
				const int32 X = Index % CountX, Y = Index / CountX;
				for (int32 n = 0; n < 4; ++n)
				{
					const int32 Nx = X + Dx[n], Ny = Y + Dy[n];
					if (Nx < 0 || Ny < 0 || Nx >= CountX || Ny >= CountY)
					{
						continue;
					}
					const int32 Neighbour = Ny * CountX + Nx;
					if (!Seen[Neighbour] && Filled[Neighbour] > Heights[Neighbour] + KINDA_SMALL_NUMBER)
					{
						Seen[Neighbour] = 1;
						Stack.Add(Neighbour);
					}
				}
			}
			int32 Deepest = Component[0];
			for (const int32 Index : Component)
			{
				Deepest = Heights[Index] < Heights[Deepest] ? Index : Deepest;
			}
			if (Component.Num() <= MaxLakeCells)
			{
				// kleines Becken: wird ein See, sofern tief genug
				for (const int32 Index : Component)
				{
					IsLake[Index] = Filled[Index] > Heights[Index] + LakeDepthCm ? 1 : 0;
				}
				continue;
			}
			// grosses Becken: Abflussweg vom tiefsten Punkt ueber die Schwelle einschneiden, dann laeuft es leer
			int32 Current = Deepest;
			float Level = Heights[Deepest] - 100.f;		// 1 m unter der Sohle
			int32 Steps = 0;
			while (Current != INDEX_NONE && Steps < CountX + CountY)
			{
				if (Heights[Current] <= Level)
				{
					break;	// ab hier liegt das Gelaende ohnehin tiefer
				}
				Heights[Current] = Level;
				Level -= 1.f;	// 1 cm Gefaelle je Zelle
				Current = Downstream[Current];
				++Steps;
			}
		}
	}
	int32 MaxFlow = 0;
	for (const int32 Value : Flow)
	{
		MaxFlow = FMath::Max(MaxFlow, Value);
	}
	TArray<uint8> WaterCells;
	WaterCells.Init(0, CountX * CountY);
	for (int32 Index = 0; Index < Heights.Num(); ++Index)
	{
		const bool bLake = IsLake[Index] != 0;
		const bool bRiver = Flow[Index] >= FlowThreshold;
		if (!bLake && !bRiver)
		{
			continue;
		}
		WaterCells[Index] = 1;
		if (bLake)
		{
			++Report.LakeCells;
			Heights[Index] = FMath::Min(Heights[Index], Filled[Index] - LakeDepthCm * 0.5f);	// Seeboden
		}
		else
		{
			++Report.RiverCells;
			// Breite und Tiefe wachsen mit dem Einzugsgebiet
			const float Share = FMath::Clamp(static_cast<float>(Flow[Index] - FlowThreshold) / FMath::Max(1, MaxFlow - FlowThreshold), 0.f, 1.f);
			const float Depth = Params.RiverDepthMeters * 100.f * (0.6f + 0.4f * Share);
			Heights[Index] = FMath::Min(Heights[Index], Filled[Index]) - Depth;
		}
	}

	// 6. Hoehen in die Beschreibung schreiben (Bereich aus den Daten)
	float MinHeight = TNumericLimits<float>::Max(), MaxHeight = TNumericLimits<float>::Lowest();
	for (const float Height : Heights)
	{
		MinHeight = FMath::Min(MinHeight, Height);
		MaxHeight = FMath::Max(MaxHeight, Height);
	}
	Field.MinHeight = MinHeight;
	Field.HeightRange = FMath::Max(100.f, (MaxHeight - MinHeight) * 1.2f);
	for (int32 Y = 0; Y < CountY; ++Y)
	{
		for (int32 X = 0; X < CountX; ++X)
		{
			Field.SetSample(X, Y, Heights[Y * CountX + X]);
		}
	}
	Report.MinHeightMeters = MinHeight / 100.f;
	Report.MaxHeightMeters = MaxHeight / 100.f;

	// 7. Wasser in die Flaechenkarte malen (Breite aus dem Einzugsgebiet)
	if (Water.IsValid())
	{
		for (int32 Index = 0; Index < WaterCells.Num(); ++Index)
		{
			if (!WaterCells[Index])
			{
				continue;
			}
			const int32 X = Index % CountX, Y = Index / CountX;
			const FVector2D World2D = World->OriginCm() + FVector2D(X * Field.CellSize, Y * Field.CellSize);
			const float Share = FMath::Clamp(static_cast<float>(Flow[Index]) / FMath::Max(1, MaxFlow), 0.f, 1.f);
			const float Width = FMath::Lerp(Params.RiverMinWidthMeters, Params.RiverMaxWidthMeters, FMath::Sqrt(Share)) * 100.f;
			World->PaintSurfaceCircle(Water, World2D, Width * 0.5f);
		}
	}

	// 7b. Kueste (B-M1): Meer und Strand in die Flaechenkarte malen; der Meeresspiegel kommt in die Beschreibung.
	//     Gemalt wird nach dem fertigen Relief, damit Erosion und Fluesse die Kuestenlinie nicht verschieben.
	if (Params.SeaFraction > 0.f && Water.IsValid())
	{
		static const FGameplayTag Beach = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Beach"), false);
		World->SeaLevel = Report.SeaLevelCm;
		const FMilWorldSurfaceMap& Map = World->SurfaceMap;
		const float BeachCm = FMath::Max(Params.BeachWidthMeters * 100.f, Map.CellSize);
		for (int32 Y = 0; Y < Map.CountY; ++Y)
		{
			for (int32 X = 0; X < Map.CountX; ++X)
			{
				const FVector2D At = World->OriginCm() + FVector2D((X + 0.5f) * Map.CellSize, (Y + 0.5f) * Map.CellSize);
				const float Height = World->HeightAt(FVector(At.X, At.Y, 0.f));
				if (Height < World->SeaLevel)
				{
					World->PaintSurfaceRect(Water, At, FVector2D(Map.CellSize, Map.CellSize) * 0.5f);
					++Report.SeaCells;
				}
				else if (Beach.IsValid() && Height < World->SeaLevel + 120.f)
				{
					// Strand: die ersten Meter ueber dem Wasser (Entscheidung Paragraph 10 Nr. 2: gelber Strand)
					World->PaintSurfaceRect(Beach, At, FVector2D(Map.CellSize, Map.CellSize) * 0.5f);
					++Report.BeachCells;
				}
			}
		}
		(void)BeachCm;
	}

	// 8. Furten: entlang der Fluesse in festem Abstand eine flache Stelle anbieten
	if (!Params.FordDefinition.IsNull() && Params.FordSpacingMeters > 0.f)
	{
		UMilStructureDefinition* Ford = Params.FordDefinition.LoadSynchronous();
		TArray<int32> RiverCells;
		for (int32 Index = 0; Index < WaterCells.Num(); ++Index)
		{
			if (WaterCells[Index] && Flow[Index] >= FlowThreshold)
			{
				RiverCells.Add(Index);
			}
		}
		// nach Einzugsgebiet sortieren: die Hauptrinne zuerst, dort sind Uebergaenge am wichtigsten
		RiverCells.Sort([&Flow](int32 A, int32 B) { return Flow[A] != Flow[B] ? Flow[A] > Flow[B] : A < B; });
		const float SpacingCm = Params.FordSpacingMeters * 100.f;
		TArray<FVector2D> Placed;
		for (const int32 Index : RiverCells)
		{
			const int32 X = Index % CountX, Y = Index / CountX;
			const FVector2D At = World->OriginCm() + FVector2D(X * Field.CellSize, Y * Field.CellSize);
			bool bTooClose = false;
			for (const FVector2D& Other : Placed)
			{
				bTooClose = bTooClose || FVector2D::Distance(Other, At) < SpacingCm;
			}
			if (bTooClose)
			{
				continue;
			}
			Placed.Add(At);
			if (Ford)
			{
				World->AddStructure(Ford, At, 0.f);
				++Report.Fords;
			}
		}
	}
	Report.Seconds = static_cast<float>(FPlatformTime::Seconds() - Start);
	return Report;
}

// ---------------------------------------------------------------- W-M6: Siedlungen und Strassen

namespace
{
	// Standortguete einer Stelle: eben, trocken, nicht am Kartenrand, Wasser in der Naehe ist ein Vorteil.
	// Rueckgabe < 0 = unbrauchbar.
	float SiteScore(const UMilWorldDescription& World, const FMilWorldGenParams& Params, const FVector2D& At,
		const FGameplayTag& Water, float WaterSearchStep)
	{
		const FVector Point(At.X, At.Y, 0.f);
		if (!World.Contains(Point) || (Water.IsValid() && World.SurfaceAt(Point) == Water))
		{
			return -1.f;
		}
		const FVector2D Size = World.HeightField.SizeCm();
		const FVector2D Local = At - World.OriginCm();
		const float Margin = FMath::Min(Size.X, Size.Y) * 0.06f;
		if (Local.X < Margin || Local.Y < Margin || Local.X > Size.X - Margin || Local.Y > Size.Y - Margin)
		{
			return -1.f;	// zu nah am Kartenrand
		}
		// Neigung im Umkreis: ein Ort braucht eine ebene Flaeche, nicht nur einen ebenen Punkt
		float MaxSlope = 0.f;
		for (int32 n = 0; n < 5; ++n)
		{
			static const FVector2D Offsets[] = { FVector2D(0.f, 0.f), FVector2D(-1.f, -1.f), FVector2D(1.f, -1.f),
				FVector2D(-1.f, 1.f), FVector2D(1.f, 1.f) };
			const FVector Probe(At.X + Offsets[n].X * 6000.f, At.Y + Offsets[n].Y * 6000.f, 0.f);
			MaxSlope = FMath::Max(MaxSlope, World.SlopeDegreesAt(Probe));
		}
		if (MaxSlope > Params.MaxBuildSlopeDegrees)
		{
			return -1.f;
		}
		float Score = 1.f - MaxSlope / FMath::Max(1.f, Params.MaxBuildSlopeDegrees);
		// Wasser in der Naehe (Ring suchen, grob)
		if (Water.IsValid() && Params.WaterBonusMeters > 0.f)
		{
			const float Radius = Params.WaterBonusMeters * 100.f;
			bool bNearWater = false;
			for (float R = WaterSearchStep; R <= Radius && !bNearWater; R += WaterSearchStep)
			{
				for (int32 k = 0; k < 8 && !bNearWater; ++k)
				{
					const FVector Probe(At.X + FMath::Cos(k * PI / 4.f) * R, At.Y + FMath::Sin(k * PI / 4.f) * R, 0.f);
					bNearWater = World.Contains(Probe) && World.SurfaceAt(Probe) == Water;
				}
			}
			Score += bNearWater ? 0.6f : 0.f;
		}
		return Score;
	}

	// KG-M1 (Messung 20 x 40 km mit 2 Orten je km2: Generierung 874 s, davon ueber zwei Drittel in Schleifen ueber
	// alle bisher gesetzten Bauwerke je Bauplatz bzw. Strassenpunkt): Raster der Bauwerke der Beschreibung, das bei
	// jeder Abfrage die seither angehaengten nachtraegt. Bauwerke werden waehrend der Generierung nur angehaengt,
	// nie entfernt oder verschoben. Eingetragen ueber den Umkreis des Grundrisses; AnyNear liefert ja/nein und haengt
	// deshalb nicht von der Reihenfolge ab - gleiches Ergebnis wie die Schleife ueber alle.
	struct FStructureCells
	{
		static constexpr float CellCm = 5000.f;
		const TArray<FMilWorldStructure>& List;
		int32 Indexed = 0;
		TMap<FIntPoint, TArray<int32>> Cells;
		explicit FStructureCells(const TArray<FMilWorldStructure>& InList) : List(InList) {}

		void Sync()
		{
			for (; Indexed < List.Num(); ++Indexed)
			{
				const FMilWorldStructure& Entry = List[Indexed];
				const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
				const double Reach = Definition ? Definition->HalfExtent.Size() : 0.0;
				for (int32 X = FMath::FloorToInt((Entry.Location.X - Reach) / CellCm); X <= FMath::FloorToInt((Entry.Location.X + Reach) / CellCm); ++X)
				{
					for (int32 Y = FMath::FloorToInt((Entry.Location.Y - Reach) / CellCm); Y <= FMath::FloorToInt((Entry.Location.Y + Reach) / CellCm); ++Y)
					{
						Cells.FindOrAdd(FIntPoint(X, Y)).Add(Indexed);
					}
				}
			}
		}

		// Gibt es ein Bauwerk, dessen Umkreis den Kreis Radius um At beruehrt und fuer das Test(Eintrag) gilt?
		template <typename FTest>
		bool AnyNear(const FVector2D& At, double Radius, FTest&& Test)
		{
			Sync();
			for (int32 X = FMath::FloorToInt((At.X - Radius) / CellCm); X <= FMath::FloorToInt((At.X + Radius) / CellCm); ++X)
			{
				for (int32 Y = FMath::FloorToInt((At.Y - Radius) / CellCm); Y <= FMath::FloorToInt((At.Y + Radius) / CellCm); ++Y)
				{
					if (const TArray<int32>* InCell = Cells.Find(FIntPoint(X, Y)))
					{
						for (const int32 i : *InCell)
						{
							if (Test(List[i]))
							{
								return true;
							}
						}
					}
				}
			}
			return false;
		}
	};
}

FMilWorldGenReport UMilWorldGenerator::GenerateSettlementsAndRoads(UMilWorldDescription* World, const FMilWorldGenParams& Params)
{
	FMilWorldGenReport Report;
	if (!World || !World->HeightField.IsValid())
	{
		return Report;
	}
	const double Start = FPlatformTime::Seconds();
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	static const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"), false);
	FStructureCells StructureCells(World->Structures);
	const FVector2D Size = World->HeightField.SizeCm();
	const float AreaSqKm = static_cast<float>(Size.X * Size.Y) / 1e10f;

	// 1. Standorte suchen: Raster aus Kandidaten bewerten, nach Guete waehlen, Mindestabstand halten
	TArray<TSoftObjectPtr<UMilSettlementBlock>> Blocks = Params.SettlementBlocks;
	Blocks.RemoveAll([](const TSoftObjectPtr<UMilSettlementBlock>& Block) { return Block.IsNull(); });
	const int32 Wanted = FMath::RoundToInt(Params.SettlementsPerSqKm * AreaSqKm);
	if (Wanted <= 0 || Blocks.IsEmpty())
	{
		return Report;
	}
	FRandomStream Random(Params.Seed + 2027);
	const float Spacing = Params.MinSettlementSpacingMeters * 100.f;
	const float Step = FMath::Max(10000.f, Spacing * 0.35f);
	struct FCandidate { float Score; FVector2D At; };
	TArray<FCandidate> Candidates;
	for (float Y = Step; Y < Size.Y; Y += Step)
	{
		for (float X = Step; X < Size.X; X += Step)
		{
			// leichte Streuung, damit die Orte nicht im Raster stehen
			const FVector2D At = World->OriginCm() + FVector2D(X + Random.FRandRange(-Step * 0.4f, Step * 0.4f),
				Y + Random.FRandRange(-Step * 0.4f, Step * 0.4f));
			const float Score = SiteScore(*World, Params, At, Water, Step * 0.5f);
			if (Score >= 0.f)
			{
				Candidates.Add({ Score + static_cast<float>(Random.FRandRange(0.f, 0.15f)), At });
			}
		}
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		return A.Score != B.Score ? A.Score > B.Score : (A.At.X != B.At.X ? A.At.X < B.At.X : A.At.Y < B.At.Y);
	});
	TArray<FVector2D> Sites;
	TArray<int32> SiteSizes;	// 1 = Weiler, 2 = Dorf, 3 = Kleinstadt (Zahl der Bausteine)
	for (const FCandidate& Candidate : Candidates)
	{
		if (Sites.Num() >= Wanted)
		{
			break;
		}
		bool bTooClose = false;
		for (const FVector2D& Other : Sites)
		{
			bTooClose = bTooClose || FVector2D::Distance(Other, Candidate.At) < Spacing;
		}
		if (!bTooClose)
		{
			Sites.Add(Candidate.At);
			// der beste Standort wird die Kleinstadt, dann Doerfer, der Rest Weiler
			SiteSizes.Add(Sites.Num() == 1 ? 3 : (Sites.Num() <= 1 + Wanted / 3 ? 2 : 1));
		}
	}
	if (Sites.Num() < 2)
	{
		Report.Seconds = static_cast<float>(FPlatformTime::Seconds() - Start);
		return Report;
	}

	// Ortsausgaenge: Endpunkte der Verbindungsstrassen (Ortsgenerator); ohne Ortsplan die Ortsmitte
	TArray<TArray<FVector2D>> Exits;
	Exits.SetNum(Sites.Num());
	for (int32 k = 0; k < Sites.Num(); ++k)
	{
		Exits[k] = { Sites[k] };
	}

	// 2a. Ortsgenerator (Kapitel OG): Orte wachsen aus einem Strassenplan - Hauptstrasse in Richtung des naechsten
	//     Orts, Nebenstrassen, Platz -, Gebaeude mit dem Eingang zur Strasse
	TArray<MilSim::Town::FKind> TownKinds;
	for (const FMilTownBuilding& Building : Params.TownBuildings)
	{
		const UMilStructureDefinition* Definition = Building.Definition.LoadSynchronous();
		if (!Definition || Building.Weight <= 0.f)
		{
			continue;
		}
		MilSim::Town::FKind& Kind = TownKinds.AddDefaulted_GetRef();
		Kind.Definition = Definition;
		Kind.Half = Definition->HalfExtent;
		Kind.FrontYaw = MilSim::Town::FrontYawOf(*Definition);
		Kind.Zones = Building.Zones;
		Kind.Weight = Building.Weight;
		Kind.Role = Building.Role;
	}
	if (!TownKinds.IsEmpty())
	{
		for (int32 k = 0; k < Sites.Num(); ++k)
		{
			// Hauptrichtung: zum naechsten anderen Ort (dort laeuft die Durchgangsstrasse hin)
			float Nearest = TNumericLimits<float>::Max();
			FVector2D Toward(1.f, 0.f);
			for (int32 j = 0; j < Sites.Num(); ++j)
			{
				const float D = j == k ? Nearest : static_cast<float>(FVector2D::Distance(Sites[j], Sites[k]));
				if (D < Nearest)
				{
					Nearest = D;
					Toward = (Sites[j] - Sites[k]).GetSafeNormal();
				}
			}
			MilSim::Town::FParams TownParams;
			TownParams.Center = Sites[k];
			TownParams.MainYaw = FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X));
			TownParams.Size = SiteSizes[k];
			TownParams.Seed = static_cast<uint32>(Params.Seed * 31 + k * 7919 + 17);
			auto CanBuild = [World, &Params, &StructureCells](const FVector2D& At, const FVector2D& Half, float Yaw)
			{
				const FRotator Rotation(0.f, Yaw, 0.f);
				for (const FVector& Corner : { FVector::ZeroVector, FVector(Half.X, Half.Y, 0.f), FVector(Half.X, -Half.Y, 0.f),
					FVector(-Half.X, Half.Y, 0.f), FVector(-Half.X, -Half.Y, 0.f) })
				{
					const FVector P = FVector(At.X, At.Y, 0.f) + Rotation.RotateVector(Corner);
					if (!World->Contains(P) || (Water.IsValid() && World->SurfaceAt(P) == Water)
						|| World->SlopeDegreesAt(P) > Params.MaxBuildSlopeDegrees * 1.5f)
					{
						return false;
					}
				}
				// Bauwerke anderer Orte und Gelaendeobjekte (Furten, Bruecken)
				return !StructureCells.AnyNear(At, Half.Size() + 300.f, [&](const FMilWorldStructure& Entry)
				{
					const UMilStructureDefinition* Other = Entry.Definition.Get();
					return Other && FVector2D::DistSquared(Entry.Location, At) < FMath::Square(Half.Size() + Other->HalfExtent.Size() + 300.f)
						&& MilSim::Town::BoxesOverlap(At, Half, Yaw, Entry.Location, Other->HalfExtent, Entry.Yaw, 300.f);
				});
			};
			MilSim::Town::FPlan Plan;
			MilSim::Town::Plan(TownParams, TownKinds, CanBuild, Plan);
			if (Plan.Lots.IsEmpty())
			{
				continue;
			}
			// Erst die Bauplaetze einebnen und bebauen, danach die Strassen planieren - umgekehrt hob das Einebnen
			// das Gelaende ueber den Strassenrand und die Ortsstrasse verschwand stueckweise darunter
			// Gaerten und Hofflaechen: im Ort weder Wald noch Acker - Wiese um jedes Grundstueck
			static const FGameplayTag Meadow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false);
			for (const MilSim::Town::FLot& Lot : Plan.Lots)
			{
				const MilSim::Town::FKind& Kind = TownKinds[Lot.Kind];
				if (Meadow.IsValid())
				{
					World->PaintSurfaceCircle(Meadow, Lot.Location, Kind.Half.Size() + 1000.f);
				}
				World->FlattenArea(Lot.Location, FMath::Max(Kind.Half.X, Kind.Half.Y) * 1.1f);
				World->AddStructure(const_cast<UMilStructureDefinition*>(Kind.Definition), Lot.Location, Lot.Yaw);
				++Report.Buildings;
			}
			// Strassen am Kartenrand abschneiden: der laengste zusammenhaengende Teil innerhalb der Karte bleibt
			// (ein Ort am Rand ragte sonst mit seinen Strassen hinaus - die Weltpruefung lehnt das ab)
			auto InsideRun = [World](const TArray<FVector2D>& Points)
			{
				TArray<FVector2D> Best, Current;
				for (const FVector2D& P : Points)
				{
					if (World->Contains(FVector(P.X, P.Y, 0.f)))
					{
						Current.Add(P);
					}
					else
					{
						Best = Current.Num() > Best.Num() ? Current : Best;
						Current.Reset();
					}
				}
				return Current.Num() > Best.Num() ? Current : Best;
			};
			TArray<FVector2D> TownExits;
			for (const MilSim::Town::FStreet& Street : Plan.Streets)
			{
				const TArray<FVector2D> Inside = InsideRun(Street.Points);
				if (Inside.Num() < 2)
				{
					continue;
				}
				World->AddRoad(Inside, 2, Street.Width, true);
				++Report.Roads;
				if (Street.bMain)
				{
					TownExits = { Inside[0], Inside.Last() };
				}
			}
			Exits[k] = TownExits.IsEmpty() ? TArray<FVector2D>{ Sites[k] } : TownExits;
			++Report.Settlements;
		}
	}

	// 2b. Ohne Gebaeudeliste: Orte aus Bausteinen setzen (ein Baustein in der Mitte, weitere ringsum)
	for (int32 k = 0; k < Sites.Num() && TownKinds.IsEmpty(); ++k)
	{
		const int32 Count = SiteSizes[k];
		int32 Placed = 0;
		for (int32 b = 0; b < Count; ++b)
		{
			UMilSettlementBlock* Block = Blocks[Random.RandRange(0, Blocks.Num() - 1)].LoadSynchronous();
			if (!Block)
			{
				continue;
			}
			const float Reach = FMath::Max(Block->HalfExtent.X, Block->HalfExtent.Y);
			const float Distance = b == 0 ? 0.f : Reach * 1.6f;
			// Bauplatz pruefen: nichts ins Wasser und nichts an den Steilhang; mehrere Richtungen versuchen
			const float StartAngle = Random.FRandRange(0.f, 360.f);
			bool bPlaced = false;
			for (int32 Try = 0; Try < 8 && !bPlaced; ++Try)
			{
				const float Angle = StartAngle + Try * 45.f;
				const FVector2D At = Sites[k] + FVector2D(FMath::Cos(FMath::DegreesToRadians(Angle)) * Distance,
					FMath::Sin(FMath::DegreesToRadians(Angle)) * Distance);
				bool bFree = true;
				for (int32 n = 0; n < 5 && bFree; ++n)
				{
					static const FVector2D Offsets[] = { FVector2D(0.f, 0.f), FVector2D(-1.f, -1.f), FVector2D(1.f, -1.f),
						FVector2D(-1.f, 1.f), FVector2D(1.f, 1.f) };
					const FVector Probe(At.X + Offsets[n].X * Reach, At.Y + Offsets[n].Y * Reach, 0.f);
					bFree = World->Contains(Probe) && !(Water.IsValid() && World->SurfaceAt(Probe) == Water)
						&& World->SlopeDegreesAt(Probe) <= Params.MaxBuildSlopeDegrees * 1.5f;
				}
				if (bFree)
				{
					Report.Buildings += World->PlaceSettlement(Block, At, Random.FRandRange(0.f, 360.f), true, true);
					++Placed;
					bPlaced = true;
				}
			}
		}
		if (Placed > 0)
		{
			++Report.Settlements;
		}
	}

	// 3. Strassennetz: Kostenfeld (Steigung teuer, Wald mittel, Wasser nur gegen Bruecke), Spannbaum plus Zusatzkanten
	const float CellSize = FMath::Max(2000.f, Params.RoadCellSizeMeters * 100.f);
	auto CenterOf = [World, CellSize](const FIntPoint& Cell)
	{
		return FVector((Cell.X + 0.5f) * CellSize, (Cell.Y + 0.5f) * CellSize, 0.f);
	};
	auto CellOf = [CellSize](const FVector2D& At)
	{
		return FIntPoint(FMath::FloorToInt(At.X / CellSize), FMath::FloorToInt(At.Y / CellSize));
	};
	auto Cost = [World, &CenterOf, &Params](const FIntPoint& Cell) -> float
	{
		const FVector Point = CenterOf(Cell);
		if (!World->Contains(Point))
		{
			return 0.f;
		}
		const FGameplayTag Surface = World->SurfaceAt(Point);
		const float Slope = World->SlopeDegreesAt(Point);
		if (Slope > 25.f)
		{
			return 0.f;		// zu steil fuer eine Strasse
		}
		if (Water.IsValid() && Surface == Water)
		{
			return 12.f;	// Querung: teuer, aber moeglich (dort entsteht eine Bruecke)
		}
		float Value = 1.f + Slope * 0.25f;
		if (Forest.IsValid() && Surface == Forest)
		{
			Value *= 1.8f;
		}
		return Value;
	};
	// Kanten nach Luftlinie sortieren, Spannbaum mit Union-Find, danach die kuerzesten Zusatzkanten
	struct FEdge { float Length; int32 A; int32 B; };
	TArray<FEdge> Edges;
	for (int32 a = 0; a < Sites.Num(); ++a)
	{
		for (int32 b = a + 1; b < Sites.Num(); ++b)
		{
			Edges.Add({ static_cast<float>(FVector2D::Distance(Sites[a], Sites[b])), a, b });
		}
	}
	Edges.Sort([](const FEdge& A, const FEdge& B)
	{
		return A.Length != B.Length ? A.Length < B.Length : (A.A != B.A ? A.A < B.A : A.B < B.B);
	});
	TArray<int32> Parent;
	Parent.SetNumUninitialized(Sites.Num());
	for (int32 k = 0; k < Sites.Num(); ++k)
	{
		Parent[k] = k;
	}
	TFunction<int32(int32)> Find = [&Parent, &Find](int32 Node) { return Parent[Node] == Node ? Node : Parent[Node] = Find(Parent[Node]); };
	TArray<FEdge> Chosen, Extra;
	for (const FEdge& Edge : Edges)
	{
		const int32 RootA = Find(Edge.A), RootB = Find(Edge.B);
		if (RootA != RootB)
		{
			Parent[RootA] = RootB;
			Chosen.Add(Edge);
		}
		else
		{
			Extra.Add(Edge);
		}
	}
	const int32 ExtraCount = FMath::RoundToInt(Chosen.Num() * Params.ExtraRoadFraction);
	for (int32 k = 0; k < ExtraCount && k < Extra.Num(); ++k)
	{
		Chosen.Add(Extra[k]);
	}

	// 4. Jede Verbindung ueber das Kostenfeld fuehren, als Strasse eintragen, Bruecken an Wasserquerungen setzen
	UMilStructureDefinition* Bridge = Params.BridgeDefinition.LoadSynchronous();
	TArray<FVector2D> BridgesPlaced;
	// Endpunkte: der Ortsausgang, der dem anderen Ort am naechsten liegt (Ortsgenerator), sonst die Ortsmitte
	auto ExitToward = [&Exits](int32 From, const FVector2D& Target)
	{
		const TArray<FVector2D>& Candidates = Exits[From];
		int32 Best = 0;
		for (int32 i = 1; i < Candidates.Num(); ++i)
		{
			Best = FVector2D::DistSquared(Candidates[i], Target) < FVector2D::DistSquared(Candidates[Best], Target) ? i : Best;
		}
		return Candidates[Best];
	};
	// N-4 (FK-5, 2026-12-01): Eine Verbindung, fuer die die Wegsuche nichts fand (Ortsausgang in einer zu steilen
	// Zelle), fiel frueher still weg - der Ort hatte dann keinen Anschluss (Netzpruefung MilSim.Core.RoadNetwork,
	// Startwert 42). Jetzt: Start und Ziel auf die naechste befahrbare Zelle, sonst von Ortsmitte zu Ortsmitte, und am
	// Ende getrennte Teilnetze ueber die naechstkuerzeren Kanten verbinden.
	auto Passable = [&Cost](const FIntPoint& Cell) { return Cost(Cell) > 0.f; };
	auto RouteCells = [&](const FVector2D& From, const FVector2D& To, TArray<FIntPoint>& OutCells)
	{
		FIntPoint Start = CellOf(From), Goal = CellOf(To);
		if (!Passable(Start) && !MilSim::GridPath::FindNearestPassable(CellOf(From), 4, Passable, Start))
		{
			return false;
		}
		if (!Passable(Goal) && !MilSim::GridPath::FindNearestPassable(CellOf(To), 4, Passable, Goal))
		{
			return false;
		}
		return MilSim::GridPath::FindPathWeighted(Start, Goal, Cost, CoarsePathMaxNodesRoads, OutCells) && OutCells.Num() >= 2;
	};
	auto BuildRoad = [&](const FEdge& Edge, bool bMain)
	{
		FVector2D From = ExitToward(Edge.A, Sites[Edge.B]);
		FVector2D To = ExitToward(Edge.B, Sites[Edge.A]);
		TArray<FIntPoint> Cells;
		if (!RouteCells(From, To, Cells))
		{
			From = Sites[Edge.A];
			To = Sites[Edge.B];
			if (!RouteCells(From, To, Cells))
			{
				return false;
			}
		}
		TArray<FVector2D> Points;
		Points.Add(From);
		for (int32 k = 1; k + 1 < Cells.Num(); ++k)
		{
			// nur Richtungswechsel behalten: kurze Zickzacklinien werden sonst zu Strassenknicken
			const FIntPoint In = Cells[k] - Cells[k - 1];
			const FIntPoint Out = Cells[k + 1] - Cells[k];
			if (In != Out)
			{
				const FVector Center = CenterOf(Cells[k]);
				Points.Add(FVector2D(Center.X, Center.Y));
			}
		}
		Points.Add(To);
		// Laendliche Hauptverbindung: Landstrasse, Zusatzkanten als Feldweg
		World->AddRoad(Points, bMain ? 1 : 3, bMain ? 700.f : 400.f, true);
		++Report.Roads;
		for (int32 k = 0; k + 1 < Points.Num(); ++k)
		{
			Report.RoadKilometers += static_cast<float>(FVector2D::Distance(Points[k], Points[k + 1])) / 100000.f;
		}
		return true;
	};
	TArray<int32> Linked;
	Linked.SetNumUninitialized(Sites.Num());
	for (int32 k = 0; k < Sites.Num(); ++k)
	{
		Linked[k] = k;
	}
	TFunction<int32(int32)> FindLinked = [&Linked, &FindLinked](int32 Node) { return Linked[Node] == Node ? Node : Linked[Node] = FindLinked(Linked[Node]); };
	int32 Failed = 0;
	for (int32 c = 0; c < Chosen.Num(); ++c)
	{
		const FEdge& Edge = Chosen[c];
		if (BuildRoad(Edge, c < Chosen.Num() - ExtraCount))
		{
			Linked[FindLinked(Edge.A)] = FindLinked(Edge.B);
		}
		else
		{
			++Failed;
		}
	}
	int32 Repaired = 0;
	for (const FEdge& Edge : Edges)
	{
		if (FindLinked(Edge.A) != FindLinked(Edge.B) && BuildRoad(Edge, true))
		{
			Linked[FindLinked(Edge.A)] = FindLinked(Edge.B);
			++Repaired;
		}
	}
	if (Failed > 0 || Repaired > 0)
	{
		UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %d Verbindungen ohne Weg, %d Ersatzverbindungen fuer getrennte Teilnetze"), Failed, Repaired);
	}

	// 5. Bruecken: jede Wasserquerung einer Strasse bekommt einen Uebergang - auch die Ortsstrassen der Bausteine,
	//    deshalb ueber alle Strassen der Beschreibung und nicht nur ueber die eben geplanten.
	if (Bridge && Water.IsValid())
	{
		// vorhandene Uebergaenge (z. B. Furten aus W-M5) zaehlen mit. Eine Furt nur dort, wo sie die Querung wirklich
		// abdeckt (2026-11-13): vorher genuegte eine Furt im Umkreis von 20-30 m, und eine Ortsstrasse kreuzte den Bach
		// daneben ohne Bruecke - Fahrzeuge standen dort am Ufer (LongRoute).
		TArray<FMilWorldStructure> Fords;
		for (const FMilWorldStructure& Entry : World->Structures)
		{
			const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
			if (Definition && Definition->BridgeLoadTons > 0.f)
			{
				BridgesPlaced.Add(Entry.Location);
			}
			else if (Definition && Definition->bFord)
			{
				Fords.Add(Entry);
			}
		}
		const float DedupRadius = FMath::Max(2000.f, CellSize * 0.3f);
		// Kapitel BR: Brueckenarten nach Spannweite (kuerzeste zuerst)
		TArray<UMilStructureDefinition*> Kinds;
		for (const TSoftObjectPtr<UMilStructureDefinition>& Soft : Params.BridgeDefinitions)
		{
			if (UMilStructureDefinition* Kind = Soft.LoadSynchronous(); Kind && Kind->BridgeLoadTons > 0.f)
			{
				Kinds.Add(Kind);
			}
		}
		if (Kinds.IsEmpty())
		{
			Kinds.Add(Bridge);
		}
		Kinds.Sort([](const UMilStructureDefinition& A, const UMilStructureDefinition& B) { return A.HalfExtent.X < B.HalfExtent.X; });
		const TArray<FMilWorldRoad> AllRoads = World->Roads;	// Kopie: AddStructure aendert die Beschreibung
		for (const FMilWorldRoad& Road : AllRoads)
		{
			// Die Strasse in 2-m-Schritten abgehen; jede zusammenhaengende Wasserstrecke ist eine Querung. Gemessen wird
			// ihre Laenge entlang der Strasse (schraege Querung = laengere Bruecke), gesetzt wird mittig darauf.
			TArray<FVector2D> Line;
			for (int32 k = 0; k + 1 < Road.Points.Num(); ++k)
			{
				const float Length = FVector2D::Distance(Road.Points[k], Road.Points[k + 1]);
				const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 200.f));
				for (int32 n = (k == 0 ? 0 : 1); n <= Steps; ++n)
				{
					Line.Add(FMath::Lerp(Road.Points[k], Road.Points[k + 1], static_cast<float>(n) / Steps));
				}
			}
			int32 Enter = INDEX_NONE;
			for (int32 i = 0; i <= Line.Num(); ++i)
			{
				const bool bWet = i < Line.Num() && World->SurfaceAt(FVector(Line[i].X, Line[i].Y, 0.f)) == Water;
				if (bWet && Enter == INDEX_NONE)
				{
					Enter = i;
				}
				if (bWet || Enter == INDEX_NONE)
				{
					continue;
				}
				// Wasserstrecke [Enter, i-1]: Ufer davor und dahinter
				const FVector2D From = Line[FMath::Max(Enter - 1, 0)];
				const FVector2D To = Line[FMath::Min(i, Line.Num() - 1)];
				Enter = INDEX_NONE;
				const FVector2D At = (From + To) * 0.5f;
				const float Span = FVector2D::Distance(From, To);
				bool bHave = false;
				for (const FVector2D& Other : BridgesPlaced)
				{
					bHave = bHave || FVector2D::Distance(Other, At) < DedupRadius;
				}
				for (const FMilWorldStructure& Ford : Fords)
				{
					const UMilStructureDefinition* FordDefinition = Ford.Definition.Get();
					bHave = bHave || (FordDefinition && MilSim::Structure::Contains(FVector(Ford.Location, 0.f), Ford.Yaw,
						FordDefinition->HalfExtent, FVector(At, 0.f), 300.f));
				}
				if (bHave)
				{
					continue;
				}
				// je Seite 4 m Auflager auf dem Ufer
				UMilStructureDefinition* Picked = Kinds.Last();
				for (UMilStructureDefinition* Kind : Kinds)
				{
					if (2.f * Kind->HalfExtent.X >= Span + 800.f)
					{
						Picked = Kind;
						break;
					}
				}
				const FVector2D Direction = (To - From).GetSafeNormal();
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
				// Laenger als die laengste Bruecke: Felder aneinanderreihen, bis die Strecke samt Auflagern ueberspannt
				// ist (vorher mittig nur ein Feld - es erreichte kein Ufer, das Ziel dahinter war unerreichbar)
				const float Length = 2.f * Picked->HalfExtent.X;
				const int32 Fields = FMath::Max(1, FMath::CeilToInt((Span + 800.f) / Length));
				const float Covered = Fields * Length;
				const FVector2D First = At - Direction * (Covered * 0.5f - Length * 0.5f);
				for (int32 f = 0; f < Fields; ++f)
				{
					const FVector2D FieldAt = First + Direction * (Length * f);
					World->AddStructure(Picked, FieldAt, Yaw);
					BridgesPlaced.Add(FieldAt);
					++Report.Bridges;
				}
				if (Fields > 1)
				{
					UE_LOG(LogMilSim, Log, TEXT("Weltbauer: Wasserstrecke %.0f m bei %s - %d Brueckenfelder zu %.0f m"),
						Span / 100.f, *At.ToString(), Fields, Length / 100.f);
				}
			}
		}
	}
	// 5. Strassen, die durch Gebaeude laufen (Spieltest-Befund S3-7). Die Ortschaften stehen zuerst, die
	// Verbindungsstrassen werden danach gelegt - und das Kostenfeld der Wegsuche rechnet in Zellen von
	// 100 m, kann einem einzelnen Haus also gar nicht ausweichen. Gemessen auf einer erzeugten Welt:
	// 3 von 28 Gebaeuden hatten eine Strassenmittellinie im Grundriss, nach Strassenklasse 6 Treffer von
	// Landstrassen und 3 von Ortsstrassen.
	//
	// Zwei verschiedene Fehler, zwei Antworten:
	//  - **Landstrasse durch das Dorf:** Sie endet jetzt am ersten Haus. Genau das tut eine Landstrasse
	//    auch in Wirklichkeit - im Ort uebernehmen die Ortsstrassen, die der Baustein mitbringt. Erste
	//    Fassung liess stattdessen die **Haeuser** ausweichen: Das kostete 9 von 28 Gebaeuden, ein Drittel
	//    der Ortschaft, und nur 2 davon fanden ueberhaupt einen freien Platz.
	//  - **Ortsstrasse durch ihr eigenes Haus:** Das ist ein Datenfehler im Ortschaftsbaustein, kein
	//    Ergebnis der Wegsuche. Er wird gezaehlt und gemeldet, aber hier nicht verbogen - geaendert gehoert
	//    der Baustein (wie beim Reihenhaus-Versatz, der so gefunden wurde).
	{
		// Rand in jede Richtung (Vorgabe 200 cm, N-4: beim Abschneiden und Anschliessen die halbe Strassenbreite,
		// sonst ragt die Fahrbahn in den Grundriss); der Ort liegt hoechstens Rand x Wurzel 2 vom Umkreis
		auto InsideAnyBuilding = [&StructureCells](const FVector2D& At, float Margin = 200.f)
		{
			return StructureCells.AnyNear(At, Margin * UE_SQRT_2, [&At, Margin](const FMilWorldStructure& Entry)
			{
				const UMilStructureDefinition* Definition = Entry.Definition.Get();
				// nur Gebaeude (besetzbar oder mit Geschossen, N-4); durch Hecken und Zaeune darf die Strasse
				return Definition && (!Definition->GetSlots().IsEmpty() || Definition->Floors > 0) && MilSim::Structure::Contains(FVector(Entry.Location.X, Entry.Location.Y, 0.f),
					Entry.Yaw, Definition->HalfExtent, FVector(At.X, At.Y, 0.f), Margin);
			});
		};
		int32 Trimmed = 0;
		int32 BlockRoadHits = 0;
		int32 Detoured = 0;
		int32 DetourFailed = 0;
		TSet<int32> RemovedHouses;
		for (FMilWorldRoad& Road : World->Roads)
		{
			if (Road.RoadClass == 2)
			{
				// Ortsstrasse des Bausteins: nur zaehlen
				for (int32 k = 0; k + 1 < Road.Points.Num(); ++k)
				{
					if (InsideAnyBuilding(FMath::Lerp(Road.Points[k], Road.Points[k + 1], 0.5f)))
					{
						++BlockRoadHits;
						break;
					}
				}
				continue;
			}
			// Von beiden Enden nach innen laufen und am ersten Haus abschneiden - aber nur im Ort am Ende
			// (TrimReachCm). N-4 (FK-5, 2026-12-01): Vorher lief die Suche ueber die ganze Strasse; ein einzelnes
			// Haus mitten auf der Verbindung (Gehoeft) kappte sie bis dorthin, und das Netz zerfiel in Teilnetze
			// (Netzpruefung MilSim.Core.RoadNetwork, Startwert 42).
			constexpr float TrimReachCm = 30000.f;
			// N-4 Rest (2026-12-01): Abstand nach der Fahrbahnbreite, und abgeschnitten wird am letzten freien
			// Pruefpunkt vor dem Haus - vorher fiel der ganze getroffene Abschnitt weg, bei einem langen Abschnitt
			// endete die Strasse 260 m vor dem Ort als Sackgasse (Netzpruefung, Startwert 1)
			const float HouseMargin = FMath::Max(200.f, MilSim::RoadNetwork::HalfWidthOf(Road));
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const int32 Count = Road.Points.Num();
				float Walked = 0.f;
				for (int32 n = 0; n + 1 < Count && Walked < TrimReachCm; ++n)
				{
					const int32 k = Side == 0 ? n : Count - 2 - n;
					const FVector2D A = Road.Points[k];
					const FVector2D B = Road.Points[k + 1];
					const float Length = static_cast<float>(FVector2D::Distance(A, B));
					Walked += Length;
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 300.f));	// alle 3 m
					// vom Ende her nach innen pruefen: Seite 0 von A nach B, Seite 1 von B nach A
					auto AlphaOf = [Side, Steps](int32 j) { const float T = static_cast<float>(j) / Steps; return Side == 0 ? T : 1.f - T; };
					int32 HitAt = INDEX_NONE;
					for (int32 j = 0; j <= Steps && HitAt == INDEX_NONE; ++j)
					{
						if (InsideAnyBuilding(FMath::Lerp(A, B, AlphaOf(j)), HouseMargin))
						{
							HitAt = j;
						}
					}
					if (HitAt == INDEX_NONE)
					{
						continue;
					}
					// Seite 0 behaelt B und alles danach, Seite 1 A und alles davor. Das Ende liegt im Ort, der Lauf
					// geht also von innen nach aussen: Behalten wird der freie Punkt auf der Aussenseite des
					// aeussersten Hauses in diesem Abschnitt - von der fernen Seite her gesucht.
					int32 FarHit = INDEX_NONE;
					for (int32 j = Steps; j >= 0 && FarHit == INDEX_NONE; --j)
					{
						if (InsideAnyBuilding(FMath::Lerp(A, B, AlphaOf(j)), HouseMargin))
						{
							FarHit = j;
						}
					}
					const bool bKeep = FarHit < Steps;
					const FVector2D Keep = FMath::Lerp(A, B, AlphaOf(FMath::Min(FarHit + 1, Steps)));
					if (Side == 0)
					{
						Road.Points.RemoveAt(0, k + 1, EAllowShrinking::No);
						if (bKeep)
						{
							Road.Points.Insert(Keep, 0);
						}
					}
					else
					{
						Road.Points.SetNum(k + 1, EAllowShrinking::No);
						if (bKeep)
						{
							Road.Points.Add(Keep);
						}
					}
					++Trimmed;
					break;
				}
			}
			// N-4 (FK-5): Einzelnes Haus mitten auf der Verbindung (ausserhalb der Orte an den Enden) - die
			// Strasse fuehrt seitlich darum herum, auf der Seite, die frei ist
			for (int32 k = 0, Guard = 0; k + 1 < Road.Points.Num() && Guard < 16; ++k)
			{
				const FVector2D A = Road.Points[k], B = Road.Points[k + 1];
				const float Length = static_cast<float>(FVector2D::Distance(A, B));
				const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 300.f));
				const FMilWorldStructure* Hit = nullptr;
				for (int32 j = 1; j < Steps && !Hit; ++j)
				{
					const FVector2D At = FMath::Lerp(A, B, static_cast<float>(j) / Steps);
					// Rand = halbe Strassenbreite: auch der Fahrbahnrand soll nicht im Haus liegen
					const float Margin = FMath::Max(200.f, Road.Width * 0.5f);
					StructureCells.AnyNear(At, Margin * UE_SQRT_2, [&At, &Hit, Margin, &RemovedHouses, World](const FMilWorldStructure& Entry)
					{
						const UMilStructureDefinition* Definition = Entry.Definition.Get();
						if (Definition && !RemovedHouses.Contains(static_cast<int32>(&Entry - World->Structures.GetData())) && (!Definition->GetSlots().IsEmpty() || Definition->Floors > 0) && MilSim::Structure::Contains(FVector(Entry.Location.X, Entry.Location.Y, 0.f),
							Entry.Yaw, Definition->HalfExtent, FVector(At.X, At.Y, 0.f), Margin))
						{
							Hit = &Entry;
							return true;
						}
						return false;
					});
				}
				if (!Hit)
				{
					continue;
				}
				const FVector2D Dir = (B - A).GetSafeNormal();
				const FVector2D Normal(-Dir.Y, Dir.X);
				const double Radius = Hit->Definition.Get()->HalfExtent.Size() + 300.0 + 400.0;	// Haus, Abstand, halbe Strasse
				const double Along = FMath::Clamp(FVector2D::DotProduct(Hit->Location - A, Dir), 0.0, static_cast<double>(Length));
				const FVector2D Foot = A + Dir * Along;
				const double Away = FVector2D::DotProduct(Foot - Hit->Location, Normal) >= 0.0 ? 1.0 : -1.0;
				bool bPlaced = false;
				// weiter ausholen, wenn ein Nachbarhaus im Weg steht (Gehoeft aus mehreren Gebaeuden)
				for (int32 Try = 0; Try < 6 && !bPlaced; ++Try)
				{
					const double Side = (Try % 2 == 0) ? Away : -Away;
					const double Reach = Radius * (1 + Try / 2);
					// flache Knicke (etwa 27 Grad): seitlich Reach, laengs doppelt so weit
					const FVector2D P1 = Foot - Dir * (2.0 * Reach) + Normal * (Side * Reach);
					const FVector2D P2 = Foot + Dir * (2.0 * Reach) + Normal * (Side * Reach);
					const FVector2D Probes[] = { A, FMath::Lerp(A, P1, 0.5f), P1, FMath::Lerp(P1, P2, 0.25f), FMath::Lerp(P1, P2, 0.5f),
						FMath::Lerp(P1, P2, 0.75f), P2, FMath::Lerp(P2, B, 0.5f) };
					bool bFree = true;
					for (const FVector2D& Probe : Probes)
					{
						bFree = bFree && !InsideAnyBuilding(Probe) && !(Water.IsValid() && World->SurfaceAt(FVector(Probe.X, Probe.Y, 0.f)) == Water)
							&& World->Contains(FVector(Probe.X, Probe.Y, 0.f));
					}
					if (bFree)
					{
						Road.Points.Insert(P2, k + 1);
						Road.Points.Insert(P1, k + 1);
						bPlaced = true;
						++Detoured;
					}
				}
				++Guard;
				DetourFailed += bPlaced ? 0 : 1;
				if (!bPlaced)
				{
					// kein freier Umweg (dicht bebaut oder Wasser): dieses eine Haus weicht der Strasse. Es wird
					// am Ende der Generierung entfernt (das Raster der Bauwerke erlaubt waehrenddessen nur Anhaengen).
					UE_LOG(LogMilSim, Log, TEXT("Weltbauer: Haus bei %s auf der Strasse, kein freier Umweg - es weicht"), *Hit->Location.ToString());
					RemovedHouses.Add(static_cast<int32>(Hit - World->Structures.GetData()));
					--k;	// denselben Abschnitt noch einmal pruefen (weitere Haeuser darauf)
				}
				k += bPlaced ? 2 : 0;
			}
		}
		World->Roads.RemoveAll([](const FMilWorldRoad& Road) { return Road.Points.Num() < 2; });
		if (Trimmed > 0 || BlockRoadHits > 0 || Detoured > 0 || DetourFailed > 0)
		{
			UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %d Strassenenden am ersten Haus abgeschnitten; %d Ortsstrassen laufen durch ein Gebaeude des eigenen Bausteins; %d Haeuser umfahren, %d ohne freien Umweg"),
				Trimmed, BlockRoadHits, Detoured, DetourFailed);
		}

		// 6. Freie Enden anschliessen (Spieltest-Befund S3-7, zweiter Teil: 11 von 26 Enden hingen frei).
		// Die Verbindungsstrassen laufen von Ortsmitte zu Ortsmitte; die Ortsstrassen eines Bausteins liegen
		// aber bis zu 30 m daneben (Industriegebiet, Bahnhof, Gehoeft), und das Abschneiden am ersten Haus
		// setzt weitere Enden ins Freie. Ein Ende, das weder am Kartenrand liegt noch in 20 m eine andere
		// Strasse hat, bekommt ein kurzes Anschlussstueck auf die naechste Strasse - mit einem gemeinsamen
		// Knoten, damit aus der Beruehrung wirklich eine Kreuzung wird.
		const FVector2D Origin = World->OriginCm();
		const FVector2D Extent = World->HeightField.SizeCm();
		auto AtBorder = [&Origin, &Extent](const FVector2D& Point)
		{
			const float Margin = 5000.f;	// 50 m, wie in MilSim.Core.GeneratedRoads
			return Point.X - Origin.X < Margin || Point.Y - Origin.Y < Margin
				|| Origin.X + Extent.X - Point.X < Margin || Origin.Y + Extent.Y - Point.Y < Margin;
		};
		const float NearRadius = 2000.f;	// 20 m: so nah gilt ein Ende als angeschlossen
		const float JoinRadius = 15000.f;	// 150 m: weiter wird nicht verbunden - das waere eine neue Strasse
		int32 Joined = 0, OutOfRange = 0, Blocked = 0;
		for (int32 r = 0; r < World->Roads.Num(); ++r)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FVector2D End = Side == 0 ? World->Roads[r].Points[0] : World->Roads[r].Points.Last();
				if (AtBorder(End))
				{
					continue;	// am Kartenrand ist ein Ende richtig
				}
				// Anschlussstellen sammeln: nicht nur der naechste Punkt je Abschnitt, sondern alle 20 m
				// einer. Der naechste liegt bei einem am Haus abgeschnittenen Ende oft genau hinter diesem
				// Haus; ein Stueck weiter die Ortsstrasse entlang ist der Weg frei.
				struct FJoin { float Distance; int32 Road; int32 Segment; FVector2D Point; };
				TArray<FJoin> JoinPoints;
				bool bConnected = false;
				for (int32 o = 0; o < World->Roads.Num() && !bConnected; ++o)
				{
					if (o == r)
					{
						continue;
					}
					const TArray<FVector2D>& Other = World->Roads[o].Points;
					for (int32 k = 0; k + 1 < Other.Num() && !bConnected; ++k)
					{
						if (FVector2D::Distance(End, Other[k]) < NearRadius
							|| FVector2D::Distance(End, Other[k + 1]) < NearRadius)
						{
							bConnected = true;	// haengt schon an einem Knoten der anderen Strasse
							break;
						}
						const float Length = static_cast<float>(FVector2D::Distance(Other[k], Other[k + 1]));
						const int32 Along = FMath::Max(1, FMath::CeilToInt(Length / 2000.f));	// alle 20 m
						for (int32 n = 0; n <= Along; ++n)
						{
							const FVector2D At = FMath::Lerp(Other[k], Other[k + 1], static_cast<float>(n) / Along);
							const float Distance = static_cast<float>(FVector2D::Distance(End, At));
							if (Distance < JoinRadius)
							{
								JoinPoints.Add({ Distance, o, k, At });
							}
						}
					}
				}
				if (bConnected)
				{
					continue;
				}
				if (JoinPoints.IsEmpty())
				{
					++OutOfRange;	// nichts in Reichweite: eine Stichstrasse ins Gelaende
					continue;
				}
				JoinPoints.Sort([](const FJoin& A, const FJoin& B) { return A.Distance < B.Distance; });
				// Das Anschlussstueck darf weder durch ein Haus noch durch Wasser laufen (die Bruecken
				// stehen schon, eine neue Querung bekaeme keine). Von nah nach fern probieren.
				const FJoin* Target = nullptr;
				for (const FJoin& Candidate : JoinPoints)
				{
					bool bBlocked = false;
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(Candidate.Distance / 300.f));	// alle 3 m
					for (int32 j = 0; j <= Steps && !bBlocked; ++j)
					{
						const FVector2D At = FMath::Lerp(End, Candidate.Point, static_cast<float>(j) / Steps);
						// N-4 Rest: Abstand nach der Fahrbahnbreite (Startwert 9001: das Anschlussstueck einer 9 m
						// breiten Ortsstrasse streifte ein Gehoeft)
						bBlocked = InsideAnyBuilding(At, FMath::Max(200.f, MilSim::RoadNetwork::HalfWidthOf(World->Roads[r])))
							|| (Water.IsValid() && World->SurfaceAt(FVector(At.X, At.Y, 0.f)) == Water);
					}
					if (!bBlocked)
					{
						Target = &Candidate;
						break;
					}
				}
				if (!Target)
				{
					++Blocked;
					continue;
				}
				World->Roads[Target->Road].Points.Insert(Target->Point, Target->Segment + 1);	// gemeinsamer Knoten
				if (Side == 0)
				{
					World->Roads[r].Points.Insert(Target->Point, 0);
				}
				else
				{
					World->Roads[r].Points.Add(Target->Point);
				}
				++Joined;
			}
		}
		if (Joined > 0 || OutOfRange > 0 || Blocked > 0)
		{
			UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %d freie Strassenenden angeschlossen, %d ohne Strasse in 150 m, %d durch Haus oder Wasser versperrt"),
				Joined, OutOfRange, Blocked);
		}

		// 7. N-4 (FK-5, 2026-12-01): Getrennte Teilnetze verbinden. Ein am Haus abgeschnittenes oder versperrtes
		// Ende liess ganze Orte ohne Anschluss (Netzpruefung MilSim.Core.RoadNetwork, Startwert 42). Zusammenhang
		// ueber Naehe (NearRadius); das kuerzeste Teilnetz bekommt eine Verbindung ueber das Kostenfeld zum
		// naechsten Punkt eines anderen - ohne Wasser, denn die Bruecken stehen schon.
		auto DryCost = [&Cost, World, &CenterOf](const FIntPoint& Cell) -> float
		{
			return Water.IsValid() && World->SurfaceAt(CenterOf(Cell)) == Water ? 0.f : Cost(Cell);
		};
		for (int32 Round = 0; Round < 16; ++Round)
		{
			const int32 NumRoads = World->Roads.Num();
			TArray<int32> Net;
			Net.SetNumUninitialized(NumRoads);
			for (int32 r = 0; r < NumRoads; ++r) { Net[r] = r; }
			TFunction<int32(int32)> FindNet = [&Net, &FindNet](int32 r) { return Net[r] == r ? r : Net[r] = FindNet(Net[r]); };
			TMap<FIntPoint, TArray<TPair<int32, int32>>> SegCells;	// Zelle -> (Strasse, Abschnitt)
			constexpr float SegCellCm = 5000.f;
			for (int32 r = 0; r < NumRoads; ++r)
			{
				const TArray<FVector2D>& P = World->Roads[r].Points;
				for (int32 k = 0; k + 1 < P.Num(); ++k)
				{
					const FVector2D Lo(FMath::Min(P[k].X, P[k + 1].X) - NearRadius, FMath::Min(P[k].Y, P[k + 1].Y) - NearRadius);
					const FVector2D Hi(FMath::Max(P[k].X, P[k + 1].X) + NearRadius, FMath::Max(P[k].Y, P[k + 1].Y) + NearRadius);
					for (int32 X = FMath::FloorToInt(Lo.X / SegCellCm); X <= FMath::FloorToInt(Hi.X / SegCellCm); ++X)
					{
						for (int32 Y = FMath::FloorToInt(Lo.Y / SegCellCm); Y <= FMath::FloorToInt(Hi.Y / SegCellCm); ++Y)
						{
							SegCells.FindOrAdd(FIntPoint(X, Y)).Add({ r, k });
						}
					}
				}
			}
			for (int32 r = 0; r < NumRoads; ++r)
			{
				for (const FVector2D& At : World->Roads[r].Points)
				{
					const TArray<TPair<int32, int32>>* In = SegCells.Find(FIntPoint(FMath::FloorToInt(At.X / SegCellCm), FMath::FloorToInt(At.Y / SegCellCm)));
					if (!In)
					{
						continue;
					}
					for (const TPair<int32, int32>& S : *In)
					{
						if (S.Key == r || FindNet(S.Key) == FindNet(r))
						{
							continue;
						}
						const TArray<FVector2D>& O = World->Roads[S.Key].Points;
						const FVector2D AB = O[S.Value + 1] - O[S.Value];
						const double T = AB.SizeSquared() > 1.0 ? FMath::Clamp(FVector2D::DotProduct(At - O[S.Value], AB) / AB.SizeSquared(), 0.0, 1.0) : 0.0;
						if (FVector2D::Distance(At, O[S.Value] + AB * T) < NearRadius)
						{
							Net[FindNet(S.Key)] = FindNet(r);
						}
					}
				}
			}
			TMap<int32, double> NetLength;
			for (int32 r = 0; r < NumRoads; ++r)
			{
				const TArray<FVector2D>& P = World->Roads[r].Points;
				double& L = NetLength.FindOrAdd(FindNet(r));
				for (int32 k = 0; k + 1 < P.Num(); ++k) { L += FVector2D::Distance(P[k], P[k + 1]); }
			}
			if (NetLength.Num() < 2)
			{
				break;
			}
			int32 Smallest = INDEX_NONE;
			for (const TPair<int32, double>& N : NetLength)
			{
				if (Smallest == INDEX_NONE || N.Value < NetLength[Smallest] || (N.Value == NetLength[Smallest] && N.Key < Smallest))
				{
					Smallest = N.Key;
				}
			}
			// Paare nach Abstand; N-4 Rest (2026-12-01): das naechste, dessen Verbindung an den Haeusern vorbei
			// fuehrt (Startwert 42: die kuerzeste lief mitten durch eine Halle). Ohne freies Paar das naechste.
			struct FPair { double D; FVector2D From; FVector2D To; };
			TArray<FPair> Pairs;
			for (int32 a = 0; a < NumRoads; ++a)
			{
				if (FindNet(a) != Smallest) { continue; }
				for (const FVector2D& PA : World->Roads[a].Points)
				{
					for (int32 b = 0; b < NumRoads; ++b)
					{
						if (FindNet(b) == Smallest) { continue; }
						for (const FVector2D& PB : World->Roads[b].Points)
						{
							Pairs.Add({ FVector2D::DistSquared(PA, PB), PA, PB });
						}
					}
				}
			}
			Pairs.Sort([](const FPair& A, const FPair& B) { return A.D < B.D; });
			const float JoinMargin = 350.f;	// halbe Landstrasse (Klasse 1, 700 cm)
			auto PathOf = [&](const FPair& Pair, TArray<FVector2D>& OutPoints)
			{
				TArray<FIntPoint> Cells;
				if (!MilSim::GridPath::FindPathWeighted(CellOf(Pair.From), CellOf(Pair.To), DryCost, CoarsePathMaxNodesRoads, Cells) || Cells.Num() < 2)
				{
					return false;
				}
				OutPoints = { Pair.From };
				for (int32 k = 1; k + 1 < Cells.Num(); ++k)
				{
					if (Cells[k] - Cells[k - 1] != Cells[k + 1] - Cells[k])
					{
						const FVector Center = CenterOf(Cells[k]);
						OutPoints.Add(FVector2D(Center.X, Center.Y));
					}
				}
				OutPoints.Add(Pair.To);
				return true;
			};
			auto PathFree = [&](const TArray<FVector2D>& Path)
			{
				for (int32 k = 0; k + 1 < Path.Num(); ++k)
				{
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(Path[k], Path[k + 1]) / 300.f));
					for (int32 j = 0; j <= Steps; ++j)
					{
						if (InsideAnyBuilding(FMath::Lerp(Path[k], Path[k + 1], static_cast<float>(j) / Steps), JoinMargin))
						{
							return false;
						}
					}
				}
				return true;
			};
			TArray<FVector2D> Points;
			double Best = TNumericLimits<double>::Max();
			FVector2D From = Pairs.IsEmpty() ? FVector2D::ZeroVector : Pairs[0].From;
			constexpr int32 MaxPairTries = 24;
			for (int32 i = 0; i < Pairs.Num() && i < MaxPairTries && Best == TNumericLimits<double>::Max(); ++i)
			{
				TArray<FVector2D> Path;
				if (PathOf(Pairs[i], Path) && PathFree(Path))
				{
					Points = MoveTemp(Path);
					Best = Pairs[i].D;
				}
			}
			if (Best == TNumericLimits<double>::Max() && !Pairs.IsEmpty() && PathOf(Pairs[0], Points))
			{
				Best = Pairs[0].D;
				UE_LOG(LogMilSim, Log, TEXT("Weltbauer: Teilnetz bei %s nur durch Bebauung anschliessbar"), *From.ToString());
			}
			if (Best == TNumericLimits<double>::Max())
			{
				UE_LOG(LogMilSim, Log, TEXT("Weltbauer: Teilnetz bei %s laesst sich nicht anschliessen"), *From.ToString());
				break;
			}
			World->AddRoad(Points, 1, 700.f, true);
			++Report.Roads;
			UE_LOG(LogMilSim, Log, TEXT("Weltbauer: Teilnetz angeschlossen (%.0f m Luftlinie, %d Punkte)"), FMath::Sqrt(Best) / 100.0, Points.Num());
		}
		// 8. N-4 Rest (2026-12-01): Haken glaetten. Wo die Wegsuche erst am Anschluss vorbei und dann zurueck
		// fuehrt (Startwert 42: 116 Grad auf 30 m), faellt der Punkt in der Spitze weg - wenn die Abkuerzung
		// frei ist und der Punkt kein Knoten einer anderen Strasse ist. Schwellen wie in der Netzpruefung.
		{
			const float CosHook = FMath::Cos(FMath::DegreesToRadians(MilSim::RoadNetwork::ZigzagDegrees));
			int32 Smoothed = 0;
			for (int32 r = 0; r < World->Roads.Num(); ++r)
			{
				FMilWorldRoad& Road = World->Roads[r];
				if (Road.RoadClass == 2)
				{
					continue;	// Ortsstrassen gehoeren dem Baustein
				}
				const float Margin = FMath::Max(200.f, MilSim::RoadNetwork::HalfWidthOf(Road));
				for (int32 k = 1; k + 1 < Road.Points.Num(); )
				{
					const FVector2D In = Road.Points[k] - Road.Points[k - 1], Out = Road.Points[k + 1] - Road.Points[k];
					bool bDrop = In.Size() < MilSim::RoadNetwork::ZigzagSegmentCm && Out.Size() < MilSim::RoadNetwork::ZigzagSegmentCm
						&& FVector2D::DotProduct(In.GetSafeNormal(), Out.GetSafeNormal()) < CosHook;
					for (int32 o = 0; o < World->Roads.Num() && bDrop; ++o)
					{
						for (const FVector2D& Q : World->Roads[o].Points)
						{
							bDrop = bDrop && (o == r || FVector2D::Distance(Q, Road.Points[k]) > 100.f);
						}
					}
					const FVector2D A = Road.Points[k - 1], B = Road.Points[k + 1];
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(A, B) / 300.f));
					for (int32 j = 1; j < Steps && bDrop; ++j)
					{
						const FVector2D At = FMath::Lerp(A, B, static_cast<float>(j) / Steps);
						bDrop = !InsideAnyBuilding(At, Margin) && !(Water.IsValid() && World->SurfaceAt(FVector(At.X, At.Y, 0.f)) == Water);
					}
					if (bDrop)
					{
						Road.Points.RemoveAt(k);
						++Smoothed;
						k = FMath::Max(1, k - 1);
					}
					else
					{
						++k;
					}
				}
			}
			if (Smoothed > 0)
			{
				UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %d Haken in Strassen geglaettet"), Smoothed);
			}
		}
		// Haeuser ohne freien Umweg entfernen (hoechster Index zuerst, damit die anderen gueltig bleiben)
		if (!RemovedHouses.IsEmpty())
		{
			TArray<int32> Order = RemovedHouses.Array();
			Order.Sort([](int32 A, int32 B) { return A > B; });
			for (const int32 Index : Order)
			{
				World->Structures.RemoveAt(Index);
			}
		}
	}
	Report.Seconds = static_cast<float>(FPlatformTime::Seconds() - Start);
	return Report;
}

// ---------------------------------------------------------------- W-M7: Landnutzung und Spielinformation

namespace
{
	// Kartenname aus Silben (reproduzierbar ueber den Startwert)
	FString MakeMapName(int32 Seed)
	{
		static const TCHAR* First[] = { TEXT("Birk"), TEXT("Stein"), TEXT("Alten"), TEXT("Hoch"), TEXT("Nieder"),
			TEXT("Lind"), TEXT("Eichen"), TEXT("Wald"), TEXT("Moor"), TEXT("Sonnen"), TEXT("Berg"), TEXT("Furt") };
		static const TCHAR* Second[] = { TEXT("bach"), TEXT("feld"), TEXT("dorf"), TEXT("heim"), TEXT("stedt"),
			TEXT("au"), TEXT("tal"), TEXT("hausen"), TEXT("bruecken"), TEXT("furt") };
		FRandomStream Random(Seed);
		return FString::Printf(TEXT("%s%s"), First[Random.RandRange(0, UE_ARRAY_COUNT(First) - 1)],
			Second[Random.RandRange(0, UE_ARRAY_COUNT(Second) - 1)]);
	}
}

FMilWorldGenReport UMilWorldGenerator::GenerateLandUseAndZones(UMilWorldDescription* World, const FMilWorldGenParams& Params)
{
	FMilWorldGenReport Report;
	if (!World || !World->HeightField.IsValid() || !World->SurfaceMap.IsValid())
	{
		return Report;
	}
	const double Start = FPlatformTime::Seconds();
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	static const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"), false);
	static const FGameplayTag Mud = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"), false);
	static const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"), false);
	FMilWorldSurfaceMap& Map = World->SurfaceMap;
	const FVector2D Origin = World->OriginCm();
	const FVector2D Size = World->HeightField.SizeCm();
	auto CellCentre = [&Origin, &Map](int32 X, int32 Y)
	{
		return FVector(Origin.X + (X + 0.5f) * Map.CellSize, Origin.Y + (Y + 0.5f) * Map.CellSize, 0.f);
	};
	auto LegendIndex = [&Map](const FGameplayTag& Surface)
	{
		const int32 Found = Map.Legend.IndexOfByKey(Surface);
		return Found != INDEX_NONE ? Found : Map.Legend.Add(Surface);
	};
	// Bauplaetze merken: dort wird nichts bepflanzt
	TArray<FVector2D> Built;
	for (const FMilWorldStructure& Entry : World->Structures)
	{
		Built.Add(Entry.Location);
	}
	// KG-M1: Raster der Bauplaetze und der Strassenteilstuecke (vorher je Abfrage alle; Strassen und Bauplaetze
	// aendern sich in dieser Funktion nicht). Ergebnis ja/nein - unabhaengig von der Reihenfolge, also unveraendert.
	constexpr double LandCellCm = 5000.0;
	auto LandCell = [](double V) { return FMath::FloorToInt(V / LandCellCm); };
	TMap<FIntPoint, TArray<int32>> BuiltCells;
	for (int32 i = 0; i < Built.Num(); ++i)
	{
		BuiltCells.FindOrAdd(FIntPoint(LandCell(Built[i].X), LandCell(Built[i].Y))).Add(i);
	}
	// Teilstueck (Strasse, Index) in allen Zellen seines um den Strassenrand erweiterten Quaders: Ein Ort mit Abstand
	// < Radius + Rand hat einen Punkt, der hoechstens Radius vom Ort und hoechstens Rand vom Teilstueck entfernt liegt.
	TMap<FIntPoint, TArray<FIntPoint>> RoadCells;
	for (int32 r = 0; r < World->Roads.Num(); ++r)
	{
		const FMilWorldRoad& Road = World->Roads[r];
		const double Margin = FMath::Max(300.f, Road.Width * 0.5f);
		for (int32 k = 0; k + 1 < Road.Points.Num(); ++k)
		{
			const FVector2D& A = Road.Points[k];
			const FVector2D& B = Road.Points[k + 1];
			for (int32 X = LandCell(FMath::Min(A.X, B.X) - Margin); X <= LandCell(FMath::Max(A.X, B.X) + Margin); ++X)
			{
				for (int32 Y = LandCell(FMath::Min(A.Y, B.Y) - Margin); Y <= LandCell(FMath::Max(A.Y, B.Y) + Margin); ++Y)
				{
					RoadCells.FindOrAdd(FIntPoint(X, Y)).Add(FIntPoint(r, k));
				}
			}
		}
	}
	auto IsBuilt = [&Built, &BuiltCells, &LandCell](const FVector& At, float Radius)
	{
		for (int32 X = LandCell(At.X - Radius); X <= LandCell(At.X + Radius); ++X)
		{
			for (int32 Y = LandCell(At.Y - Radius); Y <= LandCell(At.Y + Radius); ++Y)
			{
				if (const TArray<int32>* InCell = BuiltCells.Find(FIntPoint(X, Y)))
				{
					for (const int32 i : *InCell)
					{
						if (FVector2D::Distance(Built[i], FVector2D(At.X, At.Y)) < Radius)
						{
							return true;
						}
					}
				}
			}
		}
		return false;
	};
	auto IsOnRoad = [World, &RoadCells, &LandCell](const FVector& At, float Radius)
	{
		for (int32 X = LandCell(At.X - Radius); X <= LandCell(At.X + Radius); ++X)
		{
			for (int32 Y = LandCell(At.Y - Radius); Y <= LandCell(At.Y + Radius); ++Y)
			{
				if (const TArray<FIntPoint>* InCell = RoadCells.Find(FIntPoint(X, Y)))
				{
					for (const FIntPoint& RK : *InCell)
					{
						const FMilWorldRoad& Road = World->Roads[RK.X];
						const FVector2D Closest = FMath::ClosestPointOnSegment2D(FVector2D(At.X, At.Y), Road.Points[RK.Y], Road.Points[RK.Y + 1]);
						if (FVector2D::Distance(Closest, FVector2D(At.X, At.Y)) < Radius + FMath::Max(300.f, Road.Width * 0.5f))
						{
							return true;
						}
					}
				}
			}
		}
		return false;
	};

	// 1. Wald: Rauschen ueber der Karte, Schwelle so waehlen, dass der gewuenschte Anteil zusammenkommt;
	//    kein Wald im Wasser, auf Bauplaetzen oder auf der Strasse.
	if (Forest.IsValid() && Params.ForestFraction > 0.f)
	{
		const float Patch = FMath::Max(5000.f, Params.ForestPatchMeters * 100.f);
		TArray<float> Values;
		Values.SetNumUninitialized(Map.CountX * Map.CountY);
		TArray<int32> Histogram;
		Histogram.Init(0, 256);
		for (int32 Y = 0; Y < Map.CountY; ++Y)
		{
			for (int32 X = 0; X < Map.CountX; ++X)
			{
				const FVector At = CellCentre(X, Y);
				// Wald waechst lieber am Hang und abseits der Orte
				const float Noise = MilSim::WorldGen::Fractal2D(Params.Seed + 4242, (At.X - Origin.X) / Patch, (At.Y - Origin.Y) / Patch, 4);
				const float Slope = World->SlopeDegreesAt(At);
				const float Value = Noise + FMath::Clamp(Slope / 25.f, 0.f, 1.f) * 0.5f;
				Values[Y * Map.CountX + X] = Value;
				Histogram[FMath::Clamp(FMath::FloorToInt((Value + 1.5f) / 3.f * 255.f), 0, 255)] += 1;
			}
		}
		// Schwelle aus dem Histogramm (oberer Anteil wird Wald)
		const int32 Wanted = FMath::RoundToInt(Params.ForestFraction * Values.Num());
		int32 Sum = 0, Bucket = 255;
		for (; Bucket > 0 && Sum < Wanted; --Bucket)
		{
			Sum += Histogram[Bucket];
		}
		const float Threshold = (Bucket / 255.f) * 3.f - 1.5f;
		const int32 ForestIndex = LegendIndex(Forest);
		for (int32 Y = 0; Y < Map.CountY; ++Y)
		{
			for (int32 X = 0; X < Map.CountX; ++X)
			{
				const FVector At = CellCentre(X, Y);
				if (Values[Y * Map.CountX + X] < Threshold || World->SurfaceAt(At) == Water
					|| IsBuilt(At, FMath::Max(Map.CellSize * 2.f, 4000.f)) || IsOnRoad(At, Map.CellSize * 0.5f))
				{
					continue;
				}
				Map.SetCell(X, Y, ForestIndex);
				++Report.ForestCells;
			}
		}
	}

	// 2. Felder rund um die Orte: Parzellen auf ebenem, freiem Grund; Hecken an den Grenzen
	if (Params.FieldRadiusMeters > 0.f && !World->Structures.IsEmpty())
	{
		UMilStructureDefinition* Hedge = Params.HedgeDefinition.LoadSynchronous();
		const float Parcel = FMath::Max(2000.f, Params.FieldParcelMeters * 100.f);
		const float Radius = Params.FieldRadiusMeters * 100.f;
		// Ortsschwerpunkte grob zusammenfassen
		TArray<FVector2D> Centres;
		for (const FVector2D& At : Built)
		{
			bool bHave = false;
			for (const FVector2D& Centre : Centres)
			{
				bHave = bHave || FVector2D::Distance(Centre, At) < Radius * 0.6f;
			}
			if (!bHave)
			{
				Centres.Add(At);
			}
		}
		const int32 ForestIndex = Forest.IsValid() ? LegendIndex(Forest) : 0;
		static const FGameplayTag FieldSurface = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Field"), false);
		const int32 FieldIndex = FieldSurface.IsValid() ? LegendIndex(FieldSurface) : 0;
		TSet<FIntPoint> Done;
		for (const FVector2D& Centre : Centres)
		{
			const int32 Range = FMath::CeilToInt(Radius / Parcel);
			for (int32 Py = -Range; Py <= Range; ++Py)
			{
				for (int32 Px = -Range; Px <= Range; ++Px)
				{
					const FIntPoint Key(FMath::RoundToInt((Centre.X + Px * Parcel) / Parcel), FMath::RoundToInt((Centre.Y + Py * Parcel) / Parcel));
					if (Done.Contains(Key))
					{
						continue;
					}
					const FVector2D Min(Key.X * Parcel, Key.Y * Parcel);
					const FVector2D Mid = Min + FVector2D(Parcel * 0.5f, Parcel * 0.5f);
					if (FVector2D::Distance(Mid, Centre) > Radius)
					{
						continue;
					}
					// Parzelle nur auf freiem, ebenem Grund ohne Wasser und ohne Gebaeude
					bool bFree = true;
					for (int32 n = 0; n < 5 && bFree; ++n)
					{
						static const FVector2D Offsets[] = { FVector2D(0.5f, 0.5f), FVector2D(0.1f, 0.1f), FVector2D(0.9f, 0.1f),
							FVector2D(0.1f, 0.9f), FVector2D(0.9f, 0.9f) };
						const FVector At(Min.X + Offsets[n].X * Parcel, Min.Y + Offsets[n].Y * Parcel, 0.f);
						bFree = World->Contains(At) && World->SurfaceAt(At) != Water && World->SlopeDegreesAt(At) < 12.f
							&& !IsBuilt(At, Parcel * 0.4f) && !IsOnRoad(At, Parcel * 0.15f);
					}
					if (!bFree)
					{
						continue;
					}
					Done.Add(Key);
					++Report.FieldParcels;
					// Acker: die Parzelle wird Ackerflaeche (eigener Untergrund, braun-grau gestreift dargestellt).
					// Wald weicht dem Feld; Wasser, Strassen und alles andere bleiben, wie sie sind.
					{
						const int32 X0 = FMath::FloorToInt((Min.X - Origin.X) / Map.CellSize);
						const int32 Y0 = FMath::FloorToInt((Min.Y - Origin.Y) / Map.CellSize);
						const int32 Count = FMath::CeilToInt(Parcel / Map.CellSize);
						for (int32 Y = Y0; Y <= Y0 + Count; ++Y)
						{
							for (int32 X = X0; X <= X0 + Count; ++X)
							{
								if (X >= 0 && Y >= 0 && X < Map.CountX && Y < Map.CountY
									&& (Map.Cells[Y * Map.CountX + X] == ForestIndex || Map.Cells[Y * Map.CountX + X] == 0))
								{
									Map.SetCell(X, Y, FieldIndex);
								}
							}
						}
					}
					// Hecke an zwei Seiten der Parzelle (nicht ringsum: sonst steht die Karte voll).
					// Je Seite eine durchgehende Reihe aus Heckenstuecken - ein einzelnes Stueck in der Kantenmitte
					// sah wie ein Kloetzchen mitten im Feld aus, statt wie eine Feldgrenze.
					if (Hedge)
					{
						// Die Hecke ist schmal in X und lang in Y (wie Mauer und Zaun): entlang einer Kante in X muss
						// sie um 90 Grad gedreht stehen, entlang einer Kante in Y gar nicht. Frueher war das vertauscht,
						// deshalb stand je Parzelle ein einzelnes Stueck quer im Feld.
						const double Length = FMath::Max(200.0, Hedge->HalfExtent.Y * 2.0);
						for (int32 Side = 0; Side < 2; ++Side)
						{
							for (double Along = Length * 0.5; Along < Parcel; Along += Length)
							{
								const FVector2D At = Side == 0 ? FVector2D(Min.X + Along, Min.Y) : FVector2D(Min.X, Min.Y + Along);
								const FVector Point(At.X, At.Y, 0.f);
								// keine Hecke ins Wasser, auf die Strasse oder in ein Gehoeft. N-4 (FK-5): auch die Enden
								// des Stuecks - vorher nur die Mitte, ein Ende ragte dann auf die Strasse
								const FVector HalfAxis = Side == 0 ? FVector(Length * 0.5, 0.0, 0.0) : FVector(0.0, Length * 0.5, 0.0);
								if (World->Contains(Point) && World->SurfaceAt(Point) != Water && !IsOnRoad(Point, 200.f)
									&& !IsOnRoad(Point + HalfAxis, 200.f) && !IsOnRoad(Point - HalfAxis, 200.f)
									&& !IsBuilt(Point, 1500.f))
								{
									World->AddStructure(Hedge, At, Side == 0 ? 90.f : 0.f);
									++Report.Hedges;
								}
							}
						}
					}
				}
			}
		}
	}

	// 3. Sumpf entlang der Gewaesser (flacher Uferstreifen)
	if (Mud.IsValid() && Params.MarshWidthMeters > 0.f)
	{
		const float Width = Params.MarshWidthMeters * 100.f;
		const int32 MudIndex = LegendIndex(Mud);
		const int32 Range = FMath::Max(1, FMath::CeilToInt(Width / Map.CellSize));
		TArray<uint8> Marsh;
		Marsh.Init(0, Map.CountX * Map.CountY);
		for (int32 Y = 0; Y < Map.CountY; ++Y)
		{
			for (int32 X = 0; X < Map.CountX; ++X)
			{
				if (World->SurfaceAt(CellCentre(X, Y)) != Water)
				{
					continue;
				}
				for (int32 Dy = -Range; Dy <= Range; ++Dy)
				{
					for (int32 Dx = -Range; Dx <= Range; ++Dx)
					{
						const int32 Nx = X + Dx, Ny = Y + Dy;
						if (Nx < 0 || Ny < 0 || Nx >= Map.CountX || Ny >= Map.CountY)
						{
							continue;
						}
						const FVector At = CellCentre(Nx, Ny);
						// nur flache Ufer versumpfen, nicht die Steilufer
						if (World->SurfaceAt(At) != Water && World->SlopeDegreesAt(At) < 6.f && !IsBuilt(At, Map.CellSize)
							&& !IsOnRoad(At, Map.CellSize * 0.5f))
						{
							Marsh[Ny * Map.CountX + Nx] = 1;
						}
					}
				}
			}
		}
		for (int32 Index = 0; Index < Marsh.Num(); ++Index)
		{
			if (Marsh[Index])
			{
				Map.SetCell(Index % Map.CountX, Index / Map.CountX, MudIndex);
				++Report.MarshCells;
			}
		}
	}

	// 4. Schnee oberhalb einer Hoehe
	if (Snow.IsValid() && Params.SnowAboveMeters > 0.f)
	{
		float Lowest = TNumericLimits<float>::Max();
		for (int32 Y = 0; Y < World->HeightField.CountY; Y += 4)
		{
			for (int32 X = 0; X < World->HeightField.CountX; X += 4)
			{
				Lowest = FMath::Min(Lowest, World->HeightField.SampleAt(X, Y));
			}
		}
		const float Limit = Lowest + Params.SnowAboveMeters * 100.f;
		const int32 SnowIndex = LegendIndex(Snow);
		for (int32 Y = 0; Y < Map.CountY; ++Y)
		{
			for (int32 X = 0; X < Map.CountX; ++X)
			{
				const FVector At = CellCentre(X, Y);
				if (World->HeightAt(At) >= Limit && World->SurfaceAt(At) != Water)
				{
					Map.SetCell(X, Y, SnowIndex);
					++Report.SnowCells;
				}
			}
		}
	}

	// 5. Aufstellungsraeume: an den Schmalseiten der laengeren Achse, auf freiem Grund
	const bool bNorthSouth = Size.Y >= Size.X;
	const float Depth = FMath::Min(Params.DeploymentDepthMeters * 100.f, static_cast<float>(FMath::Min(Size.X, Size.Y)) * 0.2f);
	const float Along = (bNorthSouth ? Size.X : Size.Y) * 0.42f;
	auto FindZoneCentre = [&](int32 Side) -> FVector2D
	{
		const float Offset = (bNorthSouth ? Size.Y : Size.X) * 0.5f - Depth;
		const FVector2D Base = World->Center + (bNorthSouth ? FVector2D(0.f, Side == 0 ? -Offset : Offset)
			: FVector2D(Side == 0 ? -Offset : Offset, 0.f));
		// quer verschieben, bis der Mittelpunkt frei liegt (kein Wasser, kein Ort, nicht zu steil)
		for (int32 Try = 0; Try < 9; ++Try)
		{
			const float Shift = ((Try + 1) / 2) * (Try % 2 == 0 ? 1.f : -1.f) * Along * 0.2f;
			const FVector2D At = Base + (bNorthSouth ? FVector2D(Shift, 0.f) : FVector2D(0.f, Shift));
			const FVector Point(At.X, At.Y, 0.f);
			if (World->Contains(Point) && World->SurfaceAt(Point) != Water && World->SlopeDegreesAt(Point) < 15.f
				&& !IsBuilt(Point, 15000.f))
			{
				return At;
			}
		}
		return Base;
	};
	const FVector2D Extent = bNorthSouth ? FVector2D(Along, Depth * 0.5f) : FVector2D(Depth * 0.5f, Along);
	World->SetZone(0, FindZoneCentre(0), Extent, FText::FromString(bNorthSouth ? TEXT("Aufstellungsraum Sued") : TEXT("Aufstellungsraum West")));
	World->SetZone(1, FindZoneCentre(1), Extent, FText::FromString(bNorthSouth ? TEXT("Aufstellungsraum Nord") : TEXT("Aufstellungsraum Ost")));

	// 5b. Die Aufstellungsraeume muessen verbunden sein. Auf duenn besiedelten Karten gibt es kaum Strassen und damit
	//     kaum Bruecken - dann legt der Generator entlang der Verbindungslinie Furten in die Gewaesser.
	const FMilWorldZone* ZoneA = World->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 0; });
	const FMilWorldZone* ZoneB = World->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 1; });
	if (ZoneA && ZoneB && !World->IsReachable(ZoneA->Center, ZoneB->Center))
	{
		UMilStructureDefinition* Crossing = Params.FordDefinition.LoadSynchronous();
		if (Crossing && Water.IsValid())
		{
			const FVector2D From = ZoneA->Center, To = ZoneB->Center;
			const float Length = FVector2D::Distance(From, To);
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 1000.f));	// alle 10 m pruefen
			TArray<FVector2D> Placed;
			for (int32 k = 0; k <= Steps; ++k)
			{
				const FVector2D At = FMath::Lerp(From, To, static_cast<float>(k) / Steps);
				if (World->SurfaceAt(FVector(At.X, At.Y, 0.f)) != Water)
				{
					continue;
				}
				bool bHave = false;
				for (const FVector2D& Other : Placed)
				{
					bHave = bHave || FVector2D::Distance(Other, At) < 2000.f;
				}
				if (!bHave)
				{
					World->AddStructure(Crossing, At, 0.f);
					Placed.Add(At);
					++Report.Fords;
				}
			}
		}
	}

	// 6. Ziele: groesste Ortschaft, wichtigste Bruecke, hoechste Erhebung - moeglichst in der Kartenmitte
	TArray<FMilWorldZone> Objectives;
	const FVector2D Middle = World->Center;
	// Ortschaften: Haeufungen von Bauwerken
	TArray<TPair<FVector2D, int32>> Clusters;
	for (const FMilWorldStructure& Entry : World->Structures)
	{
		bool bFound = false;
		for (TPair<FVector2D, int32>& Cluster : Clusters)
		{
			if (FVector2D::Distance(Cluster.Key, Entry.Location) < 25000.f)
			{
				Cluster.Value += 1;
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			Clusters.Add({ Entry.Location, 1 });
		}
	}
	Clusters.Sort([](const TPair<FVector2D, int32>& A, const TPair<FVector2D, int32>& B) { return A.Value > B.Value; });
	if (!Clusters.IsEmpty() && Clusters[0].Value >= 4)
	{
		FMilWorldZone Zone;
		Zone.Side = -1;
		Zone.Center = Clusters[0].Key;
		Zone.Extent = FVector2D(15000.f, 15000.f);
		Zone.DisplayName = FText::FromString(TEXT("Ziel: Ortschaft"));
		Objectives.Add(Zone);
	}
	// Bruecke, die der Kartenmitte am naechsten liegt
	const FMilWorldStructure* BestBridge = nullptr;
	for (const FMilWorldStructure& Entry : World->Structures)
	{
		const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (!Definition || (Definition->BridgeLoadTons <= 0.f && !Definition->bFord))
		{
			continue;
		}
		if (!BestBridge || FVector2D::Distance(Entry.Location, Middle) < FVector2D::Distance(BestBridge->Location, Middle))
		{
			BestBridge = &Entry;
		}
	}
	if (BestBridge)
	{
		FMilWorldZone Zone;
		Zone.Side = -1;
		Zone.Center = BestBridge->Location;
		Zone.Extent = FVector2D(8000.f, 8000.f);
		Zone.DisplayName = FText::FromString(TEXT("Ziel: Uebergang"));
		Objectives.Add(Zone);
	}
	// hoechste Erhebung im mittleren Drittel
	{
		FVector2D BestAt = Middle;
		float BestHeight = TNumericLimits<float>::Lowest();
		const int32 Steps = 40;
		for (int32 Y = 0; Y <= Steps; ++Y)
		{
			for (int32 X = 0; X <= Steps; ++X)
			{
				const FVector2D At = Origin + FVector2D(Size.X * (0.33f + 0.34f * X / Steps), Size.Y * (0.33f + 0.34f * Y / Steps));
				const FVector Point(At.X, At.Y, 0.f);
				const float Height = World->HeightAt(Point);
				if (Height > BestHeight && World->SurfaceAt(Point) != Water)
				{
					BestHeight = Height;
					BestAt = At;
				}
			}
		}
		FMilWorldZone Zone;
		Zone.Side = -1;
		Zone.Center = BestAt;
		Zone.Extent = FVector2D(10000.f, 10000.f);
		Zone.DisplayName = FText::FromString(TEXT("Ziel: Hoehe"));
		Objectives.Add(Zone);
	}
	// Nur erreichbare Ziele aufnehmen - ein Ziel hinter einem unpassierbaren Gewaesser waere wertlos (und die
	// Pruefung aus W-M4 wuerde die Karte zu Recht beanstanden).
	const FMilWorldZone* BlueZone = World->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 0; });
	for (int32 k = 0; k < Objectives.Num() && Report.Objectives < Params.ObjectiveCount; ++k)
	{
		if (BlueZone && !World->IsReachable(BlueZone->Center, Objectives[k].Center))
		{
			continue;
		}
		World->Zones.Add(Objectives[k]);
		++Report.Objectives;
	}

	// 7. Kartenname
	if (World->DisplayName.IsEmpty())
	{
		World->DisplayName = FText::FromString(FString::Printf(TEXT("%s (%d x %d m, Startwert %d)"), *MakeMapName(Params.Seed),
			FMath::RoundToInt(World->SizeMeters().X), FMath::RoundToInt(World->SizeMeters().Y), Params.Seed));
	}
	Report.Seconds = static_cast<float>(FPlatformTime::Seconds() - Start);
	return Report;
}

FMilWorldGenReport UMilWorldGenerator::GenerateWorld(UMilWorldDescription* World, const FMilWorldGenParams& Params)
{
	// KG-M2: Fortschritt (Anteile der Abschnitte nach der Messung bei 20 x 40 km)
	namespace LP = MilSim::LoadProgress;
	LP::Report(LP::GeneratorStart, FText::FromString(TEXT("Relief und Gewaesser werden erzeugt")));
	FMilWorldGenReport Report = GenerateReliefAndWater(World, Params);
	LP::Report(FMath::Lerp(LP::GeneratorStart, LP::GeneratorEnd, 0.3f), FText::FromString(TEXT("Orte und Strassennetz werden geplant")));
	const FMilWorldGenReport Towns = GenerateSettlementsAndRoads(World, Params);
	LP::Report(FMath::Lerp(LP::GeneratorStart, LP::GeneratorEnd, 0.7f), FText::FromString(TEXT("Wald, Felder und Aufstellungsraeume")));
	const FMilWorldGenReport Land = GenerateLandUseAndZones(World, Params);
	// KG-M3 (Messung KG-M1: auf 20 x 40 km lag der Bewuchs aller 800 Kacheln im Speicher, rund 11 GB): Grosse erzeugte
	// Welten streamen das Gelaende wie die grosse Hand-Karte (W-M3) - voll mit Kollision und Bewuchs nur um die
	// Interessenpunkte. Bis 8 x 8 km (bisherige Hoechstgroesse) bleibt alles wie bisher.
	{
		const FVector2D SizeCm = World->HeightField.SizeCm();
		World->bStreamTerrain = SizeCm.X * SizeCm.Y / 1e10 > MilSim::WorldGen::StreamTerrainAboveSqKm;
	}
	Report.Settlements = Towns.Settlements;
	Report.Buildings = Towns.Buildings;
	Report.Roads = Towns.Roads;
	Report.RoadKilometers = Towns.RoadKilometers;
	Report.Bridges = Towns.Bridges;
	Report.ForestCells = Land.ForestCells;
	Report.FieldParcels = Land.FieldParcels;
	Report.Hedges = Land.Hedges;
	Report.MarshCells = Land.MarshCells;
	Report.SnowCells = Land.SnowCells;
	Report.Objectives = Land.Objectives;
	Report.Seconds += Towns.Seconds + Land.Seconds;
	return Report;
}
