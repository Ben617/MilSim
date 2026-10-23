#include "MilWorldGenerator.h"
#include "MilWorldDescription.h"
#include "MilStructure.h"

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
