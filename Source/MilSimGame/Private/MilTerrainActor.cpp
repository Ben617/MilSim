#include "MilTerrainActor.h"
#include "MilVegetationComponent.h"
#include "MilWorldDescription.h"
#include "MilWorldPreview.h"
#include "MilTerrainLook.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "AI/NavigationSystemBase.h"

AMilTerrainActor::AMilTerrainActor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	// Vegetation aus der Landnutzung (GR-M5), folgt den nahen Kacheln
	Vegetation = CreateDefaultSubobject<UMilVegetationComponent>(TEXT("Vegetation"));
	Vegetation->SetupAttachment(RootComponent);
}

UProceduralMeshComponent* AMilTerrainActor::FindOrAddTileMesh(int32 TileIndex)
{
	if (TileMeshes.Num() < Tiles.Num())
	{
		TileMeshes.SetNum(Tiles.Num());
	}
	if (!TileMeshes[TileIndex])
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, *FString::Printf(TEXT("Terrain_%d"), TileIndex));
		Mesh->bUseComplexAsSimpleCollision = true;
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Mesh->SetCollisionObjectType(ECC_WorldStatic);
		Mesh->SetCollisionResponseToAllChannels(ECR_Block);
		Mesh->SetMobility(EComponentMobility::Static);
		Mesh->SetCanEverAffectNavigation(true);
		Mesh->bFillCollisionUnderneathForNavmesh = true;
		Mesh->SetupAttachment(RootComponent);
		Mesh->RegisterComponent();
		TileMeshes[TileIndex] = Mesh;
	}
	return TileMeshes[TileIndex];
}

int32 AMilTerrainActor::NumTileMeshes() const
{
	int32 Count = 0;
	for (const UProceduralMeshComponent* Mesh : TileMeshes)
	{
		Count += Mesh && Mesh->GetNumSections() > 0 ? 1 : 0;
	}
	return Count;
}

int32 AMilTerrainActor::NumNearTiles() const
{
	int32 Count = 0;
	for (const FTile& Tile : Tiles)
	{
		Count += Tile.State == ETileState::Near ? 1 : 0;
	}
	return Count;
}

void AMilTerrainActor::BuildFrom(const UMilWorldDescription& Description, bool bStreaming)
{
	const FMilWorldHeightField& HeightField = Description.HeightField;
	const FVector2D InOrigin = Description.OriginCm();
	Source = &Description;
	// Material, das die Eckpunktfarbe zeigt (Platzhalter, aus dem Inhaltsskript). Erst hier laden, nicht im
	// Konstruktor: beim Anlegen des CDO (Modulladezeit) ist das Asset noch nicht ladbar, LoadObject lieferte null
	// und die Kacheln blieben ohne Material (weiss, durch den Dunst blaugrau).
	if (!TerrainMaterial)
	{
		TerrainMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MilSim/Materials/M_MilTerrain.M_MilTerrain"));
		UE_CLOG(!TerrainMaterial, LogTemp, Warning, TEXT("Gelaendematerial M_MilTerrain fehlt - Kacheln bleiben ungefaerbt"));
	}
	if (!WaterMaterial)
	{
		WaterMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MilSim/Materials/M_MilWater.M_MilWater"));
		UE_CLOG(!WaterMaterial, LogTemp, Warning, TEXT("Wassermaterial M_MilWater fehlt - Fluesse ohne Wasserflaeche (create_landscape_content.py)"));
	}
	for (UProceduralMeshComponent* Old : TileMeshes)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	TileMeshes.Reset();
	Tiles.Reset();
	NumVertices = 0;
	NumSections = 0;
	NumTiles = 0;
	Field = &HeightField;
	Origin = InOrigin;
	bStreamed = bStreaming;
	if (Vegetation)
	{
		Vegetation->Setup(Description);
	}
	if (!HeightField.IsValid())
	{
		return;
	}
	// Der Actor steht bereits in der Suedwest-Ecke (der Weltbauer erzeugt ihn dort, Mobilitaet Static);
	// die Stuetzstellen sind seine lokalen Koordinaten.
	ensureMsgf(FVector2D(GetActorLocation().X, GetActorLocation().Y).Equals(InOrigin, 1.f),
		TEXT("Gelaende-Actor steht nicht in der Suedwest-Ecke der Karte"));
	const int32 TilesX = FMath::DivideAndRoundUp(HeightField.CountX - 1, SectionCells);
	const int32 TilesY = FMath::DivideAndRoundUp(HeightField.CountY - 1, SectionCells);
	Tiles.Reserve(TilesX * TilesY);
	for (int32 TileY = 0; TileY < TilesY; ++TileY)
	{
		for (int32 TileX = 0; TileX < TilesX; ++TileX)
		{
			FTile Tile;
			Tile.X0 = TileX * SectionCells;
			Tile.Y0 = TileY * SectionCells;
			Tile.X1 = FMath::Min(Tile.X0 + SectionCells, HeightField.CountX - 1);
			Tile.Y1 = FMath::Min(Tile.Y0 + SectionCells, HeightField.CountY - 1);
			const float Cx = (Tile.X0 + Tile.X1) * 0.5f * HeightField.CellSize;
			const float Cy = (Tile.Y0 + Tile.Y1) * 0.5f * HeightField.CellSize;
			Tile.Center = FVector(Origin.X + Cx, Origin.Y + Cy, HeightField.HeightAtLocal(Cx, Cy));
			Tile.Radius = 0.5f * FVector2D((Tile.X1 - Tile.X0) * HeightField.CellSize, (Tile.Y1 - Tile.Y0) * HeightField.CellSize).Size();
			Tiles.Add(Tile);
		}
	}
	NumTiles = Tiles.Num();
	if (!bStreamed)
	{
		for (int32 t = 0; t < Tiles.Num(); ++t)
		{
			BuildTile(t, ETileState::Near);
		}
	}
}

// Spieltest-Befund S3-4/S3-5: Die Navigation hatte das Gelaende verworfen ("FNavigationOctree::AddNode:
// Empty bounds, ignoring ProceduralMeshComponent"). Der Actor steht schon in der Welt, wenn er noch leer ist -
// zu diesem Zeitpunkt hat er keine Ausdehnung, und ohne Ausdehnung nimmt ihn die Navigation nicht auf.
// Danach kommt das Netz dazu, aber niemand sagt es ihr. Gemessen: In der erzeugten Welt lag auf **keinem**
// von 81 Punkten Navmesh, auch nach zwei Minuten nicht, und keine einzige Kachel wurde gebaut.
void AMilTerrainActor::NotifyNavigation(int32 TileIndex)
{
	if (TileMeshes.IsValidIndex(TileIndex) && TileMeshes[TileIndex])
	{
		FNavigationSystem::UpdateComponentData(*TileMeshes[TileIndex]);
	}
}

void AMilTerrainActor::BuildTile(int32 TileIndex, ETileState State)
{
	FTile& Tile = Tiles[TileIndex];
	if (Tile.State == State || !Field)
	{
		return;
	}
	if (Tile.State != ETileState::None)
	{
		ClearTile(TileIndex);
	}
	const int32 Stride = State == ETileState::Far ? FarStride : 1;
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Columns, Rows;
	for (int32 X = Tile.X0; X < Tile.X1; X += Stride) { Columns.Add(X); }
	Columns.Add(Tile.X1);
	for (int32 Y = Tile.Y0; Y < Tile.Y1; Y += Stride) { Rows.Add(Y); }
	Rows.Add(Tile.Y1);
	Vertices.Reserve(Columns.Num() * Rows.Num());
	for (const int32 Y : Rows)
	{
		for (const int32 X : Columns)
		{
			const float Lx = X * Field->CellSize, Ly = Y * Field->CellSize;
			Vertices.Add(FVector(Lx, Ly, Field->SampleAt(X, Y)));
			Normals.Add(Field->NormalAtLocal(Lx, Ly));
			UVs.Add(FVector2D(Lx / 10000.f, Ly / 10000.f));
		}
	}
	const int32 Width = Columns.Num();
	Triangles.Reserve((Columns.Num() - 1) * (Rows.Num() - 1) * 6);
	for (int32 Y = 0; Y + 1 < Rows.Num(); ++Y)
	{
		for (int32 X = 0; X + 1 < Columns.Num(); ++X)
		{
			const int32 I = Y * Width + X;
			Triangles.Append({ I, I + Width, I + 1, I + 1, I + Width, I + Width + 1 });
		}
	}
	// Kollision nur fuer nahe Kacheln: ferne dienen nur dem Auge (Hoehe und Sicht rechnet das Hoehenfeld)
	// Eckpunktfarbe nach Untergrund (Wunsch aus dem Spieltest): das Material zeigt sie an
	if (Source)
	{
		Colors.Reserve(Vertices.Num());
		// Geländefarbe 2.0 (LA-M1): Wiese mit Farbwechsel, Feldschlaege, Uferband; Alpha = Naesse
		for (const FVector& Vertex : Vertices)
		{
			Colors.Add(MilSim::TerrainLook::ColorAt(*Source, FVector2D(Origin.X + Vertex.X, Origin.Y + Vertex.Y)));
		}
	}
	UProceduralMeshComponent* Mesh = FindOrAddTileMesh(TileIndex);
	Mesh->CreateMeshSection(0, Vertices, Triangles, Normals, UVs, Colors, Tangents, State == ETileState::Near);
	if (TerrainMaterial)
	{
		Mesh->SetMaterial(0, TerrainMaterial);
	}
	BuildWater(Mesh, Columns, Rows);
	Mesh->UpdateBounds();
	Mesh->MarkRenderStateDirty();
	NotifyNavigation(TileIndex);
	Tile.State = State;
	// Vegetation nur auf nahen Kacheln: das grobe Netz ferner Kacheln liegt neben der wahren Hoehe
	if (Vegetation && State == ETileState::Near)
	{
		Vegetation->BuildTile(TileIndex, Origin + FVector2D(Tile.X0, Tile.Y0) * Field->CellSize,
			Origin + FVector2D(Tile.X1, Tile.Y1) * Field->CellSize);
	}
	NumVertices += Vertices.Num();
	++NumSections;
}

void AMilTerrainActor::BuildWater(UProceduralMeshComponent* Mesh, TConstArrayView<int32> Columns, TConstArrayView<int32> Rows) const
{
	// Wasserflaeche (LA-M3): Bisher war ein Fluss nur blau gefaerbter Boden im geschnittenen Bett. Jetzt liegt auf dem
	// Wasserspiegel ein eigener Netzteil: Spiegel = Gelaende + Wassertiefe (WaterDepthAt schaetzt ihn aus dem Ufer),
	// am Meer der Meeresspiegel. Die Eckpunkte des Ufers (Nachbarn von Wasser) nehmen den Spiegel ihrer Wassernachbarn
	// an; dort taucht die Flaeche unter das ansteigende Ufer, so entsteht die Uferlinie von selbst. Ohne Kollision:
	// Sicht, Wege und Untergrund rechnet weiter die Flaechenkarte.
	if (!Source || !Mesh || Columns.Num() < 2 || Rows.Num() < 2)
	{
		return;
	}
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	const int32 W = Columns.Num(), H = Rows.Num();
	TArray<float> Ground, Level;
	TArray<uint8> Kind;	// 0 trocken, 1 Fluss/See, 2 Meer, 3 Ufer (Nachbar von Wasser)
	Ground.SetNumUninitialized(W * H);
	Level.SetNumZeroed(W * H);
	Kind.SetNumZeroed(W * H);
	bool bAny = false;
	for (int32 r = 0; r < H; ++r)
	{
		for (int32 c = 0; c < W; ++c)
		{
			const int32 i = r * W + c;
			const float Lx = Columns[c] * Field->CellSize, Ly = Rows[r] * Field->CellSize;
			const FVector At(Origin.X + Lx, Origin.Y + Ly, 0.f);
			Ground[i] = Field->SampleAt(Columns[c], Rows[r]);
			if (Source->HasSea() && Ground[i] < Source->SeaLevel)
			{
				Kind[i] = 2;
				Level[i] = Source->SeaLevel;
				bAny = true;
			}
			else if (Water.IsValid() && Source->SurfaceAt(At) == Water)
			{
				Kind[i] = 1;
				bAny = true;
			}
		}
	}
	if (!bAny)
	{
		Mesh->ClearMeshSection(1);
		return;
	}
	// Spiegel eines Flusses: das niedrigste Ufer in der Naehe (Umkreis ~12 m), knapp darunter. Ufer = trockene
	// Stuetzstelle neben Wasser. So bleibt die Flaeche ueberall unter den Ufern und taucht am Hang sauber unter.
	// (WaterDepthAt sucht bis 32 m weit und nimmt im Gefaelle das Ufer weit flussabwaerts - dann kaeme Tiefe 0 heraus.
	// Die Simulation behaelt ihre Schaetzung; hier geht es ums Bild.)
	const int32 Reach = FMath::Max(1, FMath::RoundToInt(1200.f / (Field->CellSize * FMath::Max(1, Columns.Num() > 1 ? Columns[1] - Columns[0] : 1))));
	TArray<uint8> Bank;
	Bank.SetNumZeroed(W * H);
	for (int32 r = 0; r < H; ++r)
	{
		for (int32 c = 0; c < W; ++c)
		{
			if (Kind[r * W + c] != 0)
			{
				continue;
			}
			for (int32 dr = -1; dr <= 1 && !Bank[r * W + c]; ++dr)
			{
				for (int32 dc = -1; dc <= 1; ++dc)
				{
					const int32 rr = r + dr, cc = c + dc;
					if (rr >= 0 && rr < H && cc >= 0 && cc < W && Kind[rr * W + cc] == 1)
					{
						Bank[r * W + c] = 1;
						break;
					}
				}
			}
		}
	}
	for (int32 r = 0; r < H; ++r)
	{
		for (int32 c = 0; c < W; ++c)
		{
			const int32 i = r * W + c;
			if (Kind[i] != 1)
			{
				continue;
			}
			float Low = TNumericLimits<float>::Max();
			float Top = Ground[i];
			for (int32 dr = -Reach; dr <= Reach; ++dr)
			{
				for (int32 dc = -Reach; dc <= Reach; ++dc)
				{
					const int32 rr = r + dr, cc = c + dc;
					if (rr < 0 || rr >= H || cc < 0 || cc >= W)
					{
						continue;
					}
					if (Bank[rr * W + cc])
					{
						Low = FMath::Min(Low, Ground[rr * W + cc]);
					}
					else if (Kind[rr * W + cc] == 1)
					{
						Top = FMath::Max(Top, Ground[rr * W + cc]);
					}
				}
			}
			// Ohne Ufer in Reichweite (breites Wasser): hoechste Sohle ringsum
			Level[i] = (Low < TNumericLimits<float>::Max() ? Low : Top) - 20.f;
		}
	}
	// Die Flaechenkarte ist grob (8-m-Zellen) und faerbt auch Zellen am Rand des Betts. Wasser ist darum nur, wo der
	// Boden wirklich unter dem Spiegel liegt; die uebrigen Wasserzellen werden Ufer. So bestimmt das Gelaende die
	// Uferlinie (die Flaeche taucht am Hang unter) statt der Treppe der Zellen.
	for (int32 i = 0; i < W * H; ++i)
	{
		if (Kind[i] == 1 && Ground[i] > Level[i] - 5.f)
		{
			Kind[i] = 4;	// Wasserzelle ueber dem Spiegel: wird unten wie Ufer behandelt
		}
	}
	// Spiegel glaetten (Fluss): Mittel ueber die Wassernachbarn, zwei Durchgaenge
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		TArray<float> Smoothed = Level;
		for (int32 r = 0; r < H; ++r)
		{
			for (int32 c = 0; c < W; ++c)
			{
				const int32 i = r * W + c;
				if (Kind[i] != 1)
				{
					continue;
				}
				float Sum = 0.f;
				int32 N = 0;
				for (int32 dr = -1; dr <= 1; ++dr)
				{
					for (int32 dc = -1; dc <= 1; ++dc)
					{
						const int32 rr = r + dr, cc = c + dc;
						if (rr >= 0 && rr < H && cc >= 0 && cc < W && Kind[rr * W + cc] == 1)
						{
							Sum += Level[rr * W + cc];
							++N;
						}
					}
				}
				Smoothed[i] = Sum / FMath::Max(N, 1);
			}
		}
		Level = MoveTemp(Smoothed);
	}
	// Ufer: Spiegel der Wassernachbarn
	for (int32 r = 0; r < H; ++r)
	{
		for (int32 c = 0; c < W; ++c)
		{
			const int32 i = r * W + c;
			if (Kind[i] != 0 && Kind[i] != 4)
			{
				continue;
			}
			float Sum = 0.f;
			int32 N = 0;
			for (int32 dr = -1; dr <= 1; ++dr)
			{
				for (int32 dc = -1; dc <= 1; ++dc)
				{
					const int32 rr = r + dr, cc = c + dc;
					if (rr >= 0 && rr < H && cc >= 0 && cc < W && (Kind[rr * W + cc] == 1 || Kind[rr * W + cc] == 2))
					{
						Sum += Level[rr * W + cc];
						++N;
					}
				}
			}
			if (N > 0)
			{
				Kind[i] = 3;
				Level[i] = Sum / N;
			}
			else if (Kind[i] == 4)
			{
				Kind[i] = 0;
			}
		}
	}
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	TArray<int32> Map;
	Map.Init(INDEX_NONE, W * H);
	auto Vertex = [&](int32 i)
	{
		if (Map[i] == INDEX_NONE)
		{
			const int32 c = i % W, r = i / W;
			const float Lx = Columns[c] * Field->CellSize, Ly = Rows[r] * Field->CellSize;
			Map[i] = Vertices.Add(FVector(Lx, Ly, Level[i] - 15.f));
			Normals.Add(FVector::UpVector);
			UVs.Add(FVector2D(Lx / 1000.f, Ly / 1000.f));
			Colors.Add(MilSim::TerrainLook::WaterColor(FMath::Max(Level[i] - Ground[i], 0.f), Kind[i] != 2));
		}
		return Map[i];
	};
	for (int32 r = 0; r + 1 < H; ++r)
	{
		for (int32 c = 0; c + 1 < W; ++c)
		{
			const int32 I = r * W + c;
			const int32 Q[4] = { I, I + W, I + 1, I + W + 1 };
			bool bWet = false;
			for (const int32 q : Q)
			{
				bWet |= Kind[q] == 1 || Kind[q] == 2;
			}
			if (!bWet || Kind[Q[0]] == 0 || Kind[Q[1]] == 0 || Kind[Q[2]] == 0 || Kind[Q[3]] == 0)
			{
				continue;
			}
			const int32 A = Vertex(Q[0]), B = Vertex(Q[1]), Cc = Vertex(Q[2]), D = Vertex(Q[3]);
			Triangles.Append({ A, B, Cc, Cc, B, D });
		}
	}
	if (Triangles.IsEmpty())
	{
		Mesh->ClearMeshSection(1);
		return;
	}
	Mesh->CreateMeshSection(1, Vertices, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
	if (WaterMaterial)
	{
		Mesh->SetMaterial(1, WaterMaterial);
	}
}

int32 AMilTerrainActor::NumWaterTriangles() const
{
	int32 Count = 0;
	for (const UProceduralMeshComponent* Mesh : TileMeshes)
	{
		if (const FProcMeshSection* Section = Mesh ? const_cast<UProceduralMeshComponent*>(Mesh)->GetProcMeshSection(1) : nullptr)
		{
			Count += Section->ProcIndexBuffer.Num() / 3;
		}
	}
	return Count;
}

void AMilTerrainActor::ClearTile(int32 TileIndex)
{
	FTile& Tile = Tiles[TileIndex];
	if (Tile.State == ETileState::None)
	{
		return;
	}
	if (UProceduralMeshComponent* Mesh = TileMeshes.IsValidIndex(TileIndex) ? TileMeshes[TileIndex].Get() : nullptr)
	{
		if (const FProcMeshSection* Section = Mesh->GetProcMeshSection(0))
		{
			NumVertices -= Section->ProcVertexBuffer.Num();
		}
		Mesh->ClearAllMeshSections();
		Mesh->UpdateBounds();
		NotifyNavigation(TileIndex);
	}
	if (Vegetation)
	{
		Vegetation->ClearTile(TileIndex);
	}
	Tile.State = ETileState::None;
	--NumSections;
}

int32 AMilTerrainActor::UpdateStreaming(TConstArrayView<FVector> InterestPoints, float NearRadius, float FarRadius)
{
	if (!bStreamed || !Field)
	{
		return 0;
	}
	int32 Changes = 0;
	for (int32 t = 0; t < Tiles.Num(); ++t)
	{
		const FTile& Tile = Tiles[t];
		float Nearest = TNumericLimits<float>::Max();
		for (const FVector& Point : InterestPoints)
		{
			Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist2D(Point, Tile.Center)) - Tile.Radius);
		}
		ETileState Wanted = ETileState::None;
		if (Nearest <= NearRadius)
		{
			Wanted = ETileState::Near;
		}
		else if (Nearest <= FarRadius)
		{
			Wanted = ETileState::Far;
		}
		if (Wanted == Tiles[t].State)
		{
			continue;
		}
		if (Wanted == ETileState::None)
		{
			ClearTile(t);
		}
		else
		{
			BuildTile(t, Wanted);
		}
		++Changes;
	}
	return Changes;
}
