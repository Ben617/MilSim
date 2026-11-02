#include "MilTerrainActor.h"
#include "MilWorldDescription.h"
#include "MilWorldPreview.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "AI/NavigationSystemBase.h"

AMilTerrainActor::AMilTerrainActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Terrain"));
	RootComponent = Mesh;
	Mesh->bUseComplexAsSimpleCollision = true;
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->SetCollisionObjectType(ECC_WorldStatic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Block);
	Mesh->SetMobility(EComponentMobility::Static);
	Mesh->SetCanEverAffectNavigation(true);
	Mesh->bFillCollisionUnderneathForNavmesh = true;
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
	Mesh->ClearAllMeshSections();
	Tiles.Reset();
	NumVertices = 0;
	NumSections = 0;
	NumTiles = 0;
	Field = &HeightField;
	Origin = InOrigin;
	bStreamed = bStreaming;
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
		Mesh->UpdateBounds();
		Mesh->MarkRenderStateDirty();
		NotifyNavigation();
	}
}

// Spieltest-Befund S3-4/S3-5: Die Navigation hatte das Gelaende verworfen ("FNavigationOctree::AddNode:
// Empty bounds, ignoring ProceduralMeshComponent"). Der Actor steht schon in der Welt, wenn er noch leer ist -
// zu diesem Zeitpunkt hat er keine Ausdehnung, und ohne Ausdehnung nimmt ihn die Navigation nicht auf.
// Danach kommt das Netz dazu, aber niemand sagt es ihr. Gemessen: In der erzeugten Welt lag auf **keinem**
// von 81 Punkten Navmesh, auch nach zwei Minuten nicht, und keine einzige Kachel wurde gebaut.
void AMilTerrainActor::NotifyNavigation()
{
	if (Mesh)
	{
		FNavigationSystem::UpdateComponentData(*Mesh);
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
		for (const FVector& Vertex : Vertices)
		{
			const FVector At(Origin.X + Vertex.X, Origin.Y + Vertex.Y, 0.f);
			Colors.Add(MilSim::WorldPreview::SurfaceColorAt(Source->SurfaceAt(At), FVector2D(At.X, At.Y)));
		}
	}
	Mesh->CreateMeshSection(TileIndex, Vertices, Triangles, Normals, UVs, Colors, Tangents, State == ETileState::Near);
	if (TerrainMaterial)
	{
		Mesh->SetMaterial(TileIndex, TerrainMaterial);
	}
	Tile.State = State;
	NumVertices += Vertices.Num();
	++NumSections;
}

void AMilTerrainActor::ClearTile(int32 TileIndex)
{
	FTile& Tile = Tiles[TileIndex];
	if (Tile.State == ETileState::None)
	{
		return;
	}
	if (const FProcMeshSection* Section = Mesh->GetProcMeshSection(TileIndex))
	{
		NumVertices -= Section->ProcVertexBuffer.Num();
	}
	Mesh->ClearMeshSection(TileIndex);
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
	if (Changes > 0)
	{
		Mesh->UpdateBounds();
		Mesh->MarkRenderStateDirty();
		NotifyNavigation();
	}
	return Changes;
}
