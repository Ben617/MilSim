#include "MilTerrainActor.h"
#include "MilWorldDescription.h"
#include "ProceduralMeshComponent.h"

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

void AMilTerrainActor::BuildFrom(const FMilWorldHeightField& HeightField, const FVector2D& Origin)
{
	Mesh->ClearAllMeshSections();
	NumVertices = 0;
	NumSections = 0;
	if (!HeightField.IsValid())
	{
		return;
	}
	// Der Actor steht bereits in der Suedwest-Ecke (der Weltbauer erzeugt ihn dort, Mobilitaet Static);
	// die Stuetzstellen sind seine lokalen Koordinaten.
	ensureMsgf(FVector2D(GetActorLocation().X, GetActorLocation().Y).Equals(Origin, 1.f),
		TEXT("Gelaende-Actor steht nicht in der Suedwest-Ecke der Karte"));
	const int32 TilesX = FMath::DivideAndRoundUp(HeightField.CountX - 1, SectionCells);
	const int32 TilesY = FMath::DivideAndRoundUp(HeightField.CountY - 1, SectionCells);
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	TArray<FProcMeshTangent> Tangents;
	for (int32 TileY = 0; TileY < TilesY; ++TileY)
	{
		for (int32 TileX = 0; TileX < TilesX; ++TileX)
		{
			const int32 X0 = TileX * SectionCells, Y0 = TileY * SectionCells;
			const int32 X1 = FMath::Min(X0 + SectionCells, HeightField.CountX - 1);
			const int32 Y1 = FMath::Min(Y0 + SectionCells, HeightField.CountY - 1);
			const int32 Width = X1 - X0 + 1, Height = Y1 - Y0 + 1;
			Vertices.Reset();
			Triangles.Reset();
			Normals.Reset();
			UVs.Reset();
			Colors.Reset();
			Tangents.Reset();
			Vertices.Reserve(Width * Height);
			Normals.Reserve(Width * Height);
			UVs.Reserve(Width * Height);
			for (int32 Y = Y0; Y <= Y1; ++Y)
			{
				for (int32 X = X0; X <= X1; ++X)
				{
					const float Lx = X * HeightField.CellSize, Ly = Y * HeightField.CellSize;
					Vertices.Add(FVector(Lx, Ly, HeightField.SampleAt(X, Y)));
					Normals.Add(HeightField.NormalAtLocal(Lx, Ly));
					UVs.Add(FVector2D(Lx / 10000.f, Ly / 10000.f));
				}
			}
			Triangles.Reserve((Width - 1) * (Height - 1) * 6);
			for (int32 Y = 0; Y < Height - 1; ++Y)
			{
				for (int32 X = 0; X < Width - 1; ++X)
				{
					const int32 I = Y * Width + X;
					Triangles.Append({ I, I + Width, I + 1, I + 1, I + Width, I + Width + 1 });
				}
			}
			Mesh->CreateMeshSection(NumSections, Vertices, Triangles, Normals, UVs, Colors, Tangents, true);
			NumVertices += Vertices.Num();
			++NumSections;
		}
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->UpdateBounds();
	Mesh->MarkRenderStateDirty();
}
