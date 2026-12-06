#include "MilRoadActor.h"
#include "AI/NavigationSystemBase.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MilNavAreas.h"
#include "MilSimSettings.h"
#include "MilSurfaceSubsystem.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"
#include "MilWorldSubsystem.h"
#include "ProceduralMeshComponent.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarMilRoadRibbon(TEXT("MilSim.Roads.Ribbon"), 1,
	TEXT("ZG-M7: Strassen als Band mit Querschnitt (1) bzw. als einfache Platten (0)"));
static TAutoConsoleVariable<int32> CVarMilRoadFurniture(TEXT("MilSim.Roads.Furniture"), 1,
	TEXT("ZG-M9: Leitpfosten und Vorfahrtschilder an den Strassen (1) bzw. keine (0); wirkt beim naechsten Aufbau"));

namespace MilSim::Roads
{
	void CrossSection(EMilRoadClass RoadClass, float Width, TArray<FBand>& OutBands)
	{
		OutBands.Reset();
		const float H = Width * 0.5f;
		const FColor Asphalt(74, 74, 76), Line(222, 222, 214), Gravel(128, 120, 102), Curb(158, 156, 150);
		const FColor Rut(112, 94, 70), Grass(94, 114, 56);
		// Junction: Farbe im Mund einer einmuendenden befestigten Strasse (Standard: unveraendert)
		auto Add = [&OutBands](float Y0, float Y1, FColor C, bool bDashed = false, FColor Gap = FColor::Black, FColor Junction = FColor::Transparent)
		{
			OutBands.Add({ Y0, Y1, C, bDashed, Gap, Junction == FColor::Transparent ? C : Junction });
		};
		switch (RoadClass)
		{
		case EMilRoadClass::Track:
			// Feldweg: Grasrand, zwei Fahrspuren, Grasnarbe in der Mitte
			Add(-H, -H * 0.8f, Grass);
			Add(-H * 0.8f, -H * 0.22f, Rut);
			Add(-H * 0.22f, H * 0.22f, Grass);
			Add(H * 0.22f, H * 0.8f, Rut);
			Add(H * 0.8f, H, Grass);
			break;
		case EMilRoadClass::Town:
			// Ortsstrasse: Bordsteine, Belag, keine Markierung
			Add(-H, -H + 25.f, Curb, false, FColor::Black, Asphalt);
			Add(-H + 25.f, H - 25.f, Asphalt);
			Add(H - 25.f, H, Curb, false, FColor::Black, Asphalt);
			break;
		default:
			// Land- und Fernstrasse: Bankett, Randlinie, Belag, gestrichelte Mitte (Leitlinie), Belag, Randlinie, Bankett
			Add(-H - 75.f, -H, Gravel, false, FColor::Black, Asphalt);
			Add(-H, -H + 15.f, Line, false, FColor::Black, Asphalt);
			Add(-H + 15.f, -7.5f, Asphalt);
			Add(-7.5f, 7.5f, Line, true, Asphalt, Asphalt);
			Add(7.5f, H - 15.f, Asphalt);
			Add(H - 15.f, H, Line, false, FColor::Black, Asphalt);
			Add(H, H + 75.f, Gravel, false, FColor::Black, Asphalt);
			break;
		}
	}

	bool DashOn(float AlongCm)
	{
		// Leitlinie: 6 m Strich, 12 m Luecke
		return FMath::Fmod(FMath::Max(AlongCm, 0.f), 1800.f) < 600.f;
	}

	int32 JunctionRank(EMilRoadClass RoadClass)
	{
		switch (RoadClass)
		{
		case EMilRoadClass::Highway: return 3;
		case EMilRoadClass::Main: return 2;
		case EMilRoadClass::Town: return 1;
		default: return 0;
		}
	}

	bool HasPosts(EMilRoadClass RoadClass)
	{
		return RoadClass == EMilRoadClass::Highway || RoadClass == EMilRoadClass::Main;
	}

	bool NeedsYieldSign(EMilRoadClass Minor, EMilRoadClass Major)
	{
		if (Minor == EMilRoadClass::Track || Major == EMilRoadClass::Track)
		{
			return false;
		}
		return !(Minor == EMilRoadClass::Town && Major == EMilRoadClass::Town);	// im Ort rechts vor links
	}

	float LiftCm(EMilRoadClass RoadClass)
	{
		switch (RoadClass)
		{
		case EMilRoadClass::Highway: return 7.f;
		case EMilRoadClass::Main: return 6.f;
		case EMilRoadClass::Town: return 5.f;
		default: return 4.f;
		}
	}
}

AMilRoadActor::AMilRoadActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Points = { FVector::ZeroVector, FVector(5000.f, 0.f, 0.f) };
}

float AMilRoadActor::GetWidth() const
{
	if (Width > 0.f)
	{
		return Width;
	}
	switch (RoadClass)
	{
	case EMilRoadClass::Highway: return 1200.f;
	case EMilRoadClass::Town: return 600.f;
	case EMilRoadClass::Track: return 400.f;
	default: return 700.f;
	}
}

void AMilRoadActor::GetWorldPoints(TArray<FVector>& Out) const
{
	Out.Reset();
	for (const FVector& P : Points)
	{
		Out.Add(GetActorTransform().TransformPosition(P));
	}
}

void AMilRoadActor::BuildSegmentGrid() const
{
	WorldPoints2D.Reset(Points.Num());
	SegmentCells.Reset();
	GridTransform = GetActorTransform();
	for (const FVector& P : Points)
	{
		const FVector World = GridTransform.TransformPosition(P);
		WorldPoints2D.Add(FVector2D(World.X, World.Y));
	}
	// Jedes Teilstueck in alle Zellen eintragen, die sein um die halbe Breite vergroessertes Rechteck beruehrt.
	// Damit findet eine Abfrage in ihrer Zelle jedes Teilstueck, das sie treffen kann.
	const float Half = GetWidth() * 0.5f;
	for (int32 k = 0; k + 1 < WorldPoints2D.Num(); ++k)
	{
		const FVector2D A = WorldPoints2D[k], B = WorldPoints2D[k + 1];
		const int32 X0 = FMath::FloorToInt((FMath::Min(A.X, B.X) - Half) / SegmentCellSize);
		const int32 X1 = FMath::FloorToInt((FMath::Max(A.X, B.X) + Half) / SegmentCellSize);
		const int32 Y0 = FMath::FloorToInt((FMath::Min(A.Y, B.Y) - Half) / SegmentCellSize);
		const int32 Y1 = FMath::FloorToInt((FMath::Max(A.Y, B.Y) + Half) / SegmentCellSize);
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			for (int32 X = X0; X <= X1; ++X)
			{
				SegmentCells.FindOrAdd(FIntPoint(X, Y)).Add(k);
			}
		}
	}
	bSegmentGridValid = true;
}

void AMilRoadActor::GetSegmentCellKeys(TArray<FIntPoint>& Out) const
{
	if (!bSegmentGridValid || !GridTransform.Equals(GetActorTransform(), 1.f))
	{
		BuildSegmentGrid();
	}
	SegmentCells.GetKeys(Out);
}

bool AMilRoadActor::Contains(const FVector& Location) const
{
	if (!bSegmentGridValid || !GridTransform.Equals(GetActorTransform(), 1.f))
	{
		BuildSegmentGrid();
	}
	const FVector2D Here(Location.X, Location.Y);
	const TArray<int32>* Segments = SegmentCells.Find(FIntPoint(FMath::FloorToInt(Here.X / SegmentCellSize), FMath::FloorToInt(Here.Y / SegmentCellSize)));
	if (!Segments)
	{
		return false;
	}
	const float HalfSq = FMath::Square(GetWidth() * 0.5f);
	for (const int32 k : *Segments)
	{
		const FVector2D Closest = FMath::ClosestPointOnSegment2D(Here, WorldPoints2D[k], WorldPoints2D[k + 1]);
		if (FVector2D::DistSquared(Closest, Here) <= HalfSq)
		{
			return true;
		}
	}
	return false;
}

void AMilRoadActor::Rebuild()
{
	bSegmentGridValid = false;
	if (UWorld* World = GetWorld(); World && HasActorBegunPlay())
	{
		if (UMilSurfaceSubsystem* SurfaceSubsystem = World->GetSubsystem<UMilSurfaceSubsystem>())
		{
			SurfaceSubsystem->MarkLookupDirty();
		}
	}
	for (int32 c = 0; c < Chunks.Num(); ++c)
	{
		ReleaseChunk(c);
	}
	SplitChunks();
	// KG-M4: gestreamte Strassen bauen ihre Abschnitte erst auf Anforderung (UMilWorldSubsystem)
	if (!bStreamChunks)
	{
		for (int32 c = 0; c < Chunks.Num(); ++c)
		{
			BuildChunk(c);
		}
	}
}

void AMilRoadActor::SplitChunks()
{
	Chunks.Reset();
	AlongAt.Reset(Points.Num());
	float Along = 0.f;
	for (int32 k = 0; k < Points.Num(); ++k)
	{
		if (k > 0)
		{
			Along += static_cast<float>(FVector::Dist2D(Points[k - 1], Points[k]));
		}
		AlongAt.Add(Along);
	}
	if (Points.Num() < 2)
	{
		return;
	}
	// Ohne Streaming ein Abschnitt fuer die ganze Strasse (wie vor KG-M4)
	const float Length = bStreamChunks ? MilSim::Roads::ChunkLengthCm : TNumericLimits<float>::Max();
	const FTransform& ToWorld = GetActorTransform();
	const float Margin = GetWidth() * 0.5f + MilSim::Roads::PostOffsetCm + 200.f;
	int32 First = 0;
	for (int32 k = 1; k < Points.Num(); ++k)
	{
		if (k + 1 == Points.Num() || AlongAt[k] - AlongAt[First] >= Length)
		{
			FMilRoadChunk& Chunk = Chunks.AddDefaulted_GetRef();
			Chunk.FirstPoint = First;
			Chunk.LastPoint = k;
			for (int32 p = First; p <= k; ++p)
			{
				const FVector W = ToWorld.TransformPosition(Points[p]);
				Chunk.Bounds += FVector2D(W.X, W.Y);
			}
			Chunk.Bounds = Chunk.Bounds.ExpandBy(Margin);
			First = k;
		}
	}
}

int32 AMilRoadActor::NumBuiltChunks() const
{
	int32 Built = 0;
	for (const FMilRoadChunk& Chunk : Chunks)
	{
		Built += Chunk.bBuilt ? 1 : 0;
	}
	return Built;
}

float AMilRoadActor::ChunkDistance(int32 Chunk, TConstArrayView<FVector> Where) const
{
	if (!Chunks.IsValidIndex(Chunk))
	{
		return TNumericLimits<float>::Max();
	}
	const FBox2D& Box = Chunks[Chunk].Bounds;
	float Best = TNumericLimits<float>::Max();
	for (const FVector& P : Where)
	{
		Best = FMath::Min(Best, FMath::Sqrt(static_cast<float>(Box.ComputeSquaredDistanceToPoint(FVector2D(P.X, P.Y)))));
	}
	return Best;
}

#define MIL_ROAD_TOTAL(Field) int32 Sum = 0; for (const FMilRoadChunk& Chunk : Chunks) { Sum += Chunk.Field; } return Sum;
int32 AMilRoadActor::GetRibbonTriangles() const { MIL_ROAD_TOTAL(Triangles) }
int32 AMilRoadActor::GetPostCount() const { MIL_ROAD_TOTAL(Posts) }
int32 AMilRoadActor::GetSignCount() const { MIL_ROAD_TOTAL(Signs) }
int32 AMilRoadActor::GetJunctionDropped() const { MIL_ROAD_TOTAL(JunctionDropped) }
int32 AMilRoadActor::GetJunctionRecolored() const { MIL_ROAD_TOTAL(JunctionRecolored) }
#undef MIL_ROAD_TOTAL

void AMilRoadActor::ReleaseChunk(int32 Index)
{
	if (!Chunks.IsValidIndex(Index))
	{
		return;
	}
	FMilRoadChunk& Chunk = Chunks[Index];
	DestroyChunkVisuals(Chunk);
	for (UBoxComponent* Box : Chunk.NavBoxes) { if (Box) { Box->DestroyComponent(); } }
	Chunk.NavBoxes.Reset();
	Chunk.bBuilt = false;
}

void AMilRoadActor::DestroyChunkVisuals(FMilRoadChunk& Chunk)
{
	for (UStaticMeshComponent* Mesh : Chunk.Surfaces) { if (Mesh) { Mesh->DestroyComponent(); } }
	Chunk.Surfaces.Reset();
	for (UInstancedStaticMeshComponent* Set : { Chunk.PostBodies.Get(), Chunk.PostBands.Get(), Chunk.SignPoles.Get() })
	{
		if (Set) { Set->DestroyComponent(); }
	}
	if (Chunk.Ribbon) { Chunk.Ribbon->DestroyComponent(); }
	if (Chunk.SignPlates) { Chunk.SignPlates->DestroyComponent(); }
	Chunk.PostBodies = Chunk.PostBands = Chunk.SignPoles = nullptr;
	Chunk.Ribbon = Chunk.SignPlates = nullptr;
	Chunk.Triangles = Chunk.Posts = Chunk.Signs = Chunk.JunctionDropped = Chunk.JunctionRecolored = 0;
}

void AMilRoadActor::BuildChunk(int32 Index)
{
	if (!Chunks.IsValidIndex(Index) || Chunks[Index].bBuilt)
	{
		return;
	}
	FMilRoadChunk& Chunk = Chunks[Index];
	Chunk.bBuilt = true;
	const float W = GetWidth();
	for (int32 k = Chunk.FirstPoint; k < Chunk.LastPoint; ++k)
	{
		const FVector A = Points[k], B = Points[k + 1];
		const FVector Mid = (A + B) * 0.5f;
		const float Length = static_cast<float>(FVector::Dist2D(A, B)) + W * 0.5f; // Ueberlappung an den Knicken
		const FRotator Rotation(0.f, (B - A).GetSafeNormal2D().Rotation().Yaw, 0.f);
		UBoxComponent* Box = NewObject<UBoxComponent>(this, MakeUniqueObjectName(this, UBoxComponent::StaticClass(), *FString::Printf(TEXT("RoadNav%d"), k)), RF_Transient);
		Box->SetupAttachment(Root);
		Box->SetRelativeLocation(Mid + FVector(0.f, 0.f, 50.f));
		Box->SetRelativeRotation(Rotation);
		Box->SetBoxExtent(FVector(Length * 0.5f, W * 0.5f, 150.f));
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->bDynamicObstacle = true;
		Box->SetAreaClassOverride(UMilNavArea_Road::StaticClass());
		Box->SetCanEverAffectNavigation(true);
		Box->RegisterComponent();
		Chunk.NavBoxes.Add(Box);
		// Nach BeginPlay gebaute Abschnitte (Streaming) selbst beim Navmesh anmelden; vorher macht das BeginPlay
		if (HasActorBegunPlay())
		{
			FNavigationSystem::UpdateComponentData(*Box);
		}
	}
	BuildChunkVisuals(Chunk);
}

void AMilRoadActor::BuildChunkVisuals(FMilRoadChunk& Chunk)
{
	DestroyChunkVisuals(Chunk);
	// ZG-M7: Fahrbahn als Band mit Querschnitt (statt je Abschnitt einer flachen Platte); ohne Gelaendematerial
	// bleibt der Platzhalter ueber den Austauschpunkt (GR-M2)
	BuildRibbon(Chunk);
	UMilVisualSubsystem* Visual = GetWorld() ? GetWorld()->GetSubsystem<UMilVisualSubsystem>() : nullptr;
	// Platten je Abschnitt nur ohne Band (Schalter MilSim.Roads.Ribbon 0). N-1 (2026-12-01): Die unsichtbaren Platten
	// unter dem Band sind weg - das "Raetsel" im Test VehicleCrossing lag am Test (Ziel kuerzer als die Kolonne).
	const bool bHidePlanes = Chunk.Triangles > 0;
	UStaticMesh* Plane = Visual && !bHidePlanes ? Visual->ResolveMesh(MilSimTags::Visual_Road) : nullptr;
	if (!Plane)
	{
		return;
	}
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	const float W = GetWidth();
	for (int32 k = Chunk.FirstPoint; k < Chunk.LastPoint; ++k)
	{
		const FVector A = Points[k], B = Points[k + 1];
		const FVector Mid = (A + B) * 0.5f;
		const float Length = static_cast<float>(FVector::Dist2D(A, B)) + W * 0.5f;
		const FRotator Rotation(0.f, (B - A).GetSafeNormal2D().Rotation().Yaw, 0.f);
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), *FString::Printf(TEXT("RoadSurface%d"), k)), RF_Transient);
		Mesh->SetupAttachment(Root);
		Mesh->SetStaticMesh(Plane);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		Mesh->SetRelativeLocation(Mid + FVector(0.f, 0.f, 2.f));
		Mesh->SetRelativeRotation(Rotation);
		Mesh->SetRelativeScale3D(FVector(Length / 100.f, W / 100.f, 1.f));
		if (UMaterialInterface* Base = Settings->WaterMaterial.LoadSynchronous())
		{
			Mesh->SetMaterial(0, Base);
		}
		Mesh->RegisterComponent();
		if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), RoadClass == EMilRoadClass::Track ? FLinearColor(0.45f, 0.38f, 0.28f) : FLinearColor(0.22f, 0.22f, 0.24f));
			Material->SetScalarParameterValue(TEXT("Opacity"), 1.f);
		}
		Chunk.Surfaces.Add(Mesh);
	}
}

void AMilRoadActor::BuildRibbon(FMilRoadChunk& Chunk)
{
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MilSim/Materials/M_MilTerrain.M_MilTerrain"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Material || Points.Num() < 2 || !GetWorld() || CVarMilRoadRibbon.GetValueOnGameThread() == 0)
	{
		return;
	}
	TArray<MilSim::Roads::FBand> Bands;
	MilSim::Roads::CrossSection(RoadClass, GetWidth(), Bands);
	// N-4/S4: Im Relief folgt das Band dem Gelaende auch in der Breite - breite Streifen (Fahrbahn) in Teilstreifen
	// von hoechstens MaxStripCm. Gemessen: Ein 3,3 m breiter Streifen spannte sich unter einem Grat von 50 cm durch.
	if (const UMilWorldSubsystem* Relief = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr; Relief && Relief->HasRelief())
	{
		TArray<MilSim::Roads::FBand> Strips;
		for (const MilSim::Roads::FBand& Band : Bands)
		{
			const int32 Parts = FMath::Max(1, FMath::CeilToInt((Band.Y1 - Band.Y0) / MilSim::Roads::MaxStripCm));
			for (int32 k = 0; k < Parts; ++k)
			{
				MilSim::Roads::FBand Strip = Band;
				Strip.Y0 = FMath::Lerp(Band.Y0, Band.Y1, static_cast<float>(k) / Parts);
				Strip.Y1 = FMath::Lerp(Band.Y0, Band.Y1, static_cast<float>(k + 1) / Parts);
				Strips.Add(Strip);
			}
		}
		Bands = MoveTemp(Strips);
	}
	// ZG-M8: Andere Strassen in einer Zelle des Teilstueck-Rasters (nur waehrend ShapeJunctions)
	auto OthersAt = [this](const FVector& World) -> const TArray<AMilRoadActor*>*
	{
		if (!JunctionCells)
		{
			return nullptr;
		}
		const TArray<AMilRoadActor*>* InCell = JunctionCells->Find(FIntPoint(FMath::FloorToInt(World.X / SegmentCellSize), FMath::FloorToInt(World.Y / SegmentCellSize)));
		return InCell && InCell->Num() > 1 ? InCell : nullptr;
	};
	const FTransform& ToWorldEarly = GetActorTransform();
	auto NearOtherRoad = [&](int32 k) -> bool
	{
		if (!JunctionCells)
		{
			return false;
		}
		const FVector A = ToWorldEarly.TransformPosition(Points[k]), B = ToWorldEarly.TransformPosition(Points[k + 1]);
		const float Half = GetWidth() * 0.5f;
		const int32 X0 = FMath::FloorToInt((FMath::Min(A.X, B.X) - Half) / SegmentCellSize), X1 = FMath::FloorToInt((FMath::Max(A.X, B.X) + Half) / SegmentCellSize);
		const int32 Y0 = FMath::FloorToInt((FMath::Min(A.Y, B.Y) - Half) / SegmentCellSize), Y1 = FMath::FloorToInt((FMath::Max(A.Y, B.Y) + Half) / SegmentCellSize);
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			for (int32 X = X0; X <= X1; ++X)
			{
				const TArray<AMilRoadActor*>* InCell = JunctionCells->Find(FIntPoint(X, Y));
				if (InCell && InCell->Num() > 1)
				{
					return true;
				}
			}
		}
		return false;
	};
	// Reihen entlang der Mittellinie: an jedem Punkt (Richtung gemittelt, Breite an Knicken gestreckt) und
	// dazwischen je RowStepCm
	struct FRow { FVector Center; FVector Side; float Along; };
	TArray<FRow> Rows;
	// KG-M4: nur die Teilstuecke des Abschnitts; Laenge ab Strassenanfang (gleiche Strichphase wie ungeteilt)
	float Along = AlongAt.IsValidIndex(Chunk.FirstPoint) ? AlongAt[Chunk.FirstPoint] : 0.f;
	for (int32 k = Chunk.FirstPoint; k < Chunk.LastPoint; ++k)
	{
		const FVector A = Points[k], B = Points[k + 1];
		const FVector Dir = (B - A).GetSafeNormal2D();
		if (Dir.IsNearlyZero())
		{
			continue;
		}
		const float Length = static_cast<float>(FVector::Dist2D(A, B));
		FVector Joint = Dir;
		float Stretch = 1.f;
		if (k > 0)
		{
			const FVector Prev = (A - Points[k - 1]).GetSafeNormal2D();
			if (!Prev.IsNearlyZero())
			{
				Joint = (Prev + Dir).GetSafeNormal2D();
				Stretch = 1.f / FMath::Max(static_cast<float>(FVector::DotProduct(Joint, Dir)), 0.5f);
			}
		}
		const FVector SideOf = FVector(-Joint.Y, Joint.X, 0.f) * Stretch;
		Rows.Add({ A, SideOf, Along });
		const float Step = NearOtherRoad(k) ? MilSim::Roads::JunctionStepCm : MilSim::Roads::RowStepCm;
		const int32 Steps = FMath::FloorToInt(Length / Step);
		for (int32 s = 1; s <= Steps; ++s)
		{
			const float T = s * Step / Length;
			if (T < 0.999f)
			{
				Rows.Add({ FMath::Lerp(A, B, T), FVector(-Dir.Y, Dir.X, 0.f), Along + s * Step });
			}
		}
		Along += Length;
		if (k + 2 == Points.Num())
		{
			Rows.Add({ B, FVector(-Dir.Y, Dir.X, 0.f), Along });
		}
	}
	// Abschnitt vor dem Strassenende: letzte Reihe wie die erste Reihe des naechsten Abschnitts (gleiche Ecken an der Naht)
	if (Chunk.LastPoint + 1 < Points.Num())
	{
		const int32 k = Chunk.LastPoint;
		const FVector Dir = (Points[k + 1] - Points[k]).GetSafeNormal2D();
		const FVector Prev = (Points[k] - Points[k - 1]).GetSafeNormal2D();
		FVector Joint = Dir.IsNearlyZero() ? Prev : Dir;
		float Stretch = 1.f;
		if (!Dir.IsNearlyZero() && !Prev.IsNearlyZero())
		{
			Joint = (Prev + Dir).GetSafeNormal2D();
			Stretch = 1.f / FMath::Max(static_cast<float>(FVector::DotProduct(Joint, Dir)), 0.5f);
		}
		Rows.Add({ Points[k], FVector(-Joint.Y, Joint.X, 0.f) * Stretch, AlongAt[k] });
	}
	if (Rows.Num() < 2)
	{
		return;
	}
	const UMilWorldSubsystem* Heights = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
	const bool bRelief = Heights && Heights->HasRelief();
	const FTransform& ToWorld = GetActorTransform();
	const float Lift = MilSim::Roads::LiftCm(RoadClass);
	// N-4/S4: Zwischen zwei Reihen ist das Band gerade. Wo sich das Gelaende dazwischen woelbt (Kuppe), steckte es im
	// Hang (gemessen bis 51 cm). Dort eine Zwischenreihe, bis das Gelaende in der Mitte
	// an keiner Streifenkante mehr als BulgeToleranceCm ueber der Geraden liegt oder die Reihen MinRowStepCm auseinander liegen.
	if (bRelief)
	{
		const float Base = static_cast<float>(ToWorld.GetLocation().Z);
		// an jeder Kante der (Teil-)Streifen pruefen
		TArray<float, TInlineAllocator<32>> EdgeYs;
		for (const MilSim::Roads::FBand& Band : Bands)
		{
			EdgeYs.AddUnique(Band.Y0);
			EdgeYs.AddUnique(Band.Y1);
		}
		auto GroundAt = [&](const FVector& Local)
		{
			const FVector W = ToWorld.TransformPosition(Local);
			return Heights->GetHeightAt(W, W.Z) - Base;
		};
		TArray<FRow> Refined;
		Refined.Reserve(Rows.Num() * 2);
		TFunction<void(const FRow&, const FRow&, int32)> Split = [&](const FRow& R0, const FRow& R1, int32 Depth)
		{
			if (Depth < 4 && R1.Along - R0.Along > 2.f * MilSim::Roads::MinRowStepCm)
			{
				const FRow Mid{ (R0.Center + R1.Center) * 0.5f, (R0.Side + R1.Side) * 0.5f, (R0.Along + R1.Along) * 0.5f };
				bool bBulge = false;
				for (const float Y : EdgeYs)
				{
					const float Straight = 0.5f * (GroundAt(R0.Center + R0.Side * Y) + GroundAt(R1.Center + R1.Side * Y));
					bBulge |= GroundAt(Mid.Center + Mid.Side * Y) - Straight > MilSim::Roads::BulgeToleranceCm;
				}
				if (bBulge)
				{
					Split(R0, Mid, Depth + 1);
					Refined.Add(Mid);
					Split(Mid, R1, Depth + 1);
				}
			}
		};
		for (int32 r = 0; r + 1 < Rows.Num(); ++r)
		{
			Refined.Add(Rows[r]);
			Split(Rows[r], Rows[r + 1], 0);
		}
		Refined.Add(Rows.Last());
		Rows = MoveTemp(Refined);
	}
	// Hoehe einer Ecke: auf dem Gelaende an der Ecke selbst. Nur wo der Linienzug deutlich ueber dem Gelaende der
	// Mitte liegt (Bruecke, DeckAboveGroundCm), traegt er das Band - dort nie unter dem Gelaende.
	// N-4/S4 (2026-12-03): Vorher galt ueberall die Hoehe der Mittellinie, nur nach oben auf das Gelaende begrenzt.
	// Gemessen auf der Talkarte: Am Querhang schwebte der talseitige Rand, in Mulden das gerade Stueck zwischen zwei
	// Stuetzpunkten - 2816 Messpunkte mehr als 50 cm ueber dem Boden, schlimmster 2,55 m.
	auto Corner = [&](const FRow& Row, float Y) -> FVector
	{
		FVector Local = Row.Center + Row.Side * Y;
		if (bRelief)
		{
			const float Base = static_cast<float>(ToWorld.GetLocation().Z);
			const FVector World = ToWorld.TransformPosition(Local);
			const float Ground = Heights->GetHeightAt(World, World.Z) - Base;
			const FVector Mid = ToWorld.TransformPosition(Row.Center);
			const bool bDeck = Row.Center.Z > Heights->GetHeightAt(Mid, Mid.Z) - Base + MilSim::Roads::DeckAboveGroundCm;
			Local.Z = bDeck ? FMath::Max(Local.Z, Ground) : Ground;
		}
		Local.Z += Lift;
		return Local;
	};
	UProceduralMeshComponent* Ribbon = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), TEXT("RoadRibbon")), RF_Transient);
	Chunk.Ribbon = Ribbon;
	Ribbon->SetupAttachment(Root);
	Ribbon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ribbon->SetCanEverAffectNavigation(false);
	Ribbon->SetCastShadow(false);
	Ribbon->RegisterComponent();
	// Abschnitte zu je hoechstens RowsPerSection Reihen (lange Strassen der erzeugten Welt)
	constexpr int32 RowsPerSection = 400;
	int32 Section = 0;
	for (int32 First = 0; First + 1 < Rows.Num(); First += RowsPerSection)
	{
		const int32 Last = FMath::Min(First + RowsPerSection, Rows.Num() - 1);
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FColor> Colors;
		for (int32 r = First; r < Last; ++r)
		{
			const FRow& R0 = Rows[r];
			const FRow& R1 = Rows[r + 1];
			const bool bDash = MilSim::Roads::DashOn((R0.Along + R1.Along) * 0.5f);
			// leichte Fleckigkeit des Belags (Ausbesserungen, Abnutzung) je Reihe
			const float Shade = 0.94f + 0.12f * static_cast<float>(GetTypeHash(FIntPoint(r, Section) ) % 1000u) / 1000.f;
			for (const MilSim::Roads::FBand& Band : Bands)
			{
				FColor Base = Band.bDashed && !bDash ? Band.GapColor : Band.Color;
				FVector P0 = Corner(R0, Band.Y0), P1 = Corner(R0, Band.Y1), P2 = Corner(R1, Band.Y1), P3 = Corner(R1, Band.Y0);
				// ZG-M8: Kreuzung - unter einer staerkeren Strasse weglassen, im Mund einer einmuendenden befestigten
				// Strasse Linien/Bankett/Bordstein als Belag; Vierecke, die nur mit einer Ecke unter die staerkere
				// Strasse reichen, liegen 2 cm tiefer (kein Flimmern bei gleicher Hoehe)
				const FVector Center = ToWorld.TransformPosition((P0 + P2) * 0.5f);
				if (const TArray<AMilRoadActor*>* Others = OthersAt(Center))
				{
					bool bUnder = false, bMouth = false;
					for (const AMilRoadActor* Other : *Others)
					{
						if (Other == this || !Other->Contains(Center))
						{
							continue;
						}
						if (Other->WinsJunctionOver(*this))
						{
							bUnder = true;
							break;
						}
						bMouth |= Other->RoadClass != EMilRoadClass::Track;
					}
					if (bUnder)
					{
						++Chunk.JunctionDropped;
						continue;
					}
					if (bMouth && Base != Band.JunctionColor)
					{
						Base = Band.JunctionColor;
						++Chunk.JunctionRecolored;
					}
					for (const AMilRoadActor* Other : *Others)
					{
						if (Other != this && Other->WinsJunctionOver(*this) && (Other->Contains(ToWorld.TransformPosition(P0)) || Other->Contains(ToWorld.TransformPosition(P1))
							|| Other->Contains(ToWorld.TransformPosition(P2)) || Other->Contains(ToWorld.TransformPosition(P3))))
						{
							P0.Z -= 2.f; P1.Z -= 2.f; P2.Z -= 2.f; P3.Z -= 2.f;
							break;
						}
					}
				}
				const FColor C(static_cast<uint8>(FMath::Clamp(Base.R * Shade, 0.f, 255.f)), static_cast<uint8>(FMath::Clamp(Base.G * Shade, 0.f, 255.f)),
					static_cast<uint8>(FMath::Clamp(Base.B * Shade, 0.f, 255.f)), 0);
				const FVector N = FVector::CrossProduct(P2 - P0, P1 - P3).GetSafeNormal();
				const FVector Up = N.Z < 0.f ? -N : N;
				const int32 Base0 = Vertices.Num();
				Vertices.Append({ P0, P1, P2, P3 });
				Normals.Append({ Up, Up, Up, Up });
				Colors.Append({ C, C, C, C });
				UVs.Append({ FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1) });
				// gleiche Umlaufrichtung wie das Gelaendenetz (AMilTerrainActor): von oben sichtbar
				Triangles.Append({ Base0, Base0 + 1, Base0 + 3, Base0 + 3, Base0 + 1, Base0 + 2 });
			}
		}
		Ribbon->CreateMeshSection(Section, Vertices, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
		Ribbon->SetMaterial(Section, Material);
		Chunk.Triangles += Triangles.Num() / 3;
		++Section;
	}
	BuildFurniture(Chunk);
}

bool AMilRoadActor::CoveredByOtherRoad(const FVector& World) const
{
	if (!JunctionCells)
	{
		return false;
	}
	const TArray<AMilRoadActor*>* InCell = JunctionCells->Find(FIntPoint(FMath::FloorToInt(World.X / SegmentCellSize), FMath::FloorToInt(World.Y / SegmentCellSize)));
	if (!InCell || InCell->Num() < 2)
	{
		return false;
	}
	for (const AMilRoadActor* Other : *InCell)
	{
		if (Other != this && Other->Contains(World))
		{
			return true;
		}
	}
	return false;
}

void AMilRoadActor::BuildFurniture(FMilRoadChunk& Chunk)
{
	UWorld* World = GetWorld();
	UMilVisualSubsystem* Visual = World ? World->GetSubsystem<UMilVisualSubsystem>() : nullptr;
	UStaticMesh* Cube = Visual ? Visual->GetPlaceholderMesh(EMilPlaceholderShape::Cube) : nullptr;
	UMaterialInterface* Placeholder = Visual ? Visual->GetPlaceholderMaterial() : nullptr;
	if (!Cube || !Placeholder || Points.Num() < 2 || CVarMilRoadFurniture.GetValueOnGameThread() == 0)
	{
		return;
	}
	using namespace MilSim::Roads;
	const FTransform& ToWorld = GetActorTransform();
	const UMilWorldSubsystem* Heights = World->GetSubsystem<UMilWorldSubsystem>();
	const bool bRelief = Heights && Heights->HasRelief();
	const float Half = GetWidth() * 0.5f;
	// Boden an einer Stelle (lokal); false auf Bruecken (Linienzug deutlich ueber dem Gelaende)
	auto Ground = [&](const FVector& Local, float& OutZ) -> bool
	{
		if (!bRelief)
		{
			OutZ = Local.Z;
			return true;
		}
		const FVector W = ToWorld.TransformPosition(Local);
		const float G = Heights->GetHeightAt(W, W.Z) - static_cast<float>(ToWorld.GetLocation().Z);
		if (Local.Z > G + DeckAboveGroundCm)
		{
			return false;
		}
		OutZ = G;	// wie das Band (S4): auf dem Gelaende
		return true;
	};
	auto MakeSet = [&](const TCHAR* Name, const FLinearColor& Color) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* Set = NewObject<UInstancedStaticMeshComponent>(this, MakeUniqueObjectName(this, UInstancedStaticMeshComponent::StaticClass(), Name), RF_Transient);
		Set->SetupAttachment(Root);
		Set->SetStaticMesh(Cube);
		Set->SetMaterial(0, Placeholder);
		Set->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Set->SetCanEverAffectNavigation(false);
		Set->SetCullDistances(0, 40000);	// kleine Teile: ab 400 m nicht mehr zeichnen
		Set->RegisterComponent();
		if (UMaterialInstanceDynamic* Dynamic = Set->CreateDynamicMaterialInstance(0))
		{
			Dynamic->SetVectorParameterValue(TEXT("Color"), Color);
		}
		return Set;
	};

	// Leitpfosten: je PostSpacingCm auf beiden Seiten (weiss mit schwarzem Kopf), nicht auf Bruecken und Kreuzungen
	TArray<FTransform> Bodies, Bands;
	if (HasPosts(RoadClass))
	{
		// KG-M4: Pfostenraster ab Strassenanfang - der erste Pfosten des Abschnitts liegt auf demselben Raster
		float Along = AlongAt.IsValidIndex(Chunk.FirstPoint) ? AlongAt[Chunk.FirstPoint] : 0.f;
		float Next = PostSpacingCm * 0.5f + FMath::Max(0.f, FMath::CeilToFloat((Along - PostSpacingCm * 0.5f) / PostSpacingCm)) * PostSpacingCm;
		for (int32 k = Chunk.FirstPoint; k < Chunk.LastPoint; ++k)
		{
			const FVector A = Points[k], B = Points[k + 1];
			const FVector Dir = (B - A).GetSafeNormal2D();
			const float Length = static_cast<float>(FVector::Dist2D(A, B));
			if (Dir.IsNearlyZero())
			{
				continue;
			}
			const FVector Side(-Dir.Y, Dir.X, 0.f);
			const FQuat Yaw = FRotator(0.f, Dir.Rotation().Yaw, 0.f).Quaternion();
			for (; Next < Along + Length; Next += PostSpacingCm)
			{
				const FVector OnLine = FMath::Lerp(A, B, (Next - Along) / Length);
				for (const float S : { -1.f, 1.f })
				{
					FVector At = OnLine + Side * S * (Half + PostOffsetCm);
					float Z = 0.f;
					if (!Ground(At, Z))
					{
						continue;
					}
					// an Kreuzungen: Pfosten nahe am Rand oder in der anderen Strasse weglassen
					const FVector Edge = OnLine + Side * S * Half;
					if (CoveredByOtherRoad(ToWorld.TransformPosition(At)) || CoveredByOtherRoad(ToWorld.TransformPosition(Edge + Dir * 1000.f))
						|| CoveredByOtherRoad(ToWorld.TransformPosition(Edge - Dir * 1000.f)))
					{
						continue;
					}
					At.Z = Z;
					Bodies.Add(FTransform(Yaw, At + FVector(0.f, 0.f, 37.5f), FVector(0.12f, 0.10f, 0.75f)));
					Bands.Add(FTransform(Yaw, At + FVector(0.f, 0.f, 87.5f), FVector(0.12f, 0.10f, 0.25f)));
				}
			}
			Along += Length;
		}
	}
	if (!Bodies.IsEmpty())
	{
		Chunk.PostBodies = MakeSet(TEXT("RoadPostBodies"), FLinearColor(0.85f, 0.85f, 0.82f));
		Chunk.PostBands = MakeSet(TEXT("RoadPostBands"), FLinearColor(0.03f, 0.03f, 0.03f));
		Chunk.PostBodies->AddInstances(Bodies, false, false);
		Chunk.PostBands->AddInstances(Bands, false, false);
		Chunk.Posts = Bodies.Num();
	}

	// Schilder "Vorfahrt gewaehren": nur waehrend ShapeJunctions bekannt. Entlang der Mittellinie in Schritten von
	// JunctionStepCm: Wechsel von frei nach "unter einer vorfahrtberechtigten Strasse" = Einmuendung
	if (!JunctionCells || RoadClass == EMilRoadClass::Track)
	{
		return;
	}
	auto UnderMajor = [&](const FVector& Local) -> bool
	{
		const FVector W = ToWorld.TransformPosition(Local);
		const TArray<AMilRoadActor*>* InCell = JunctionCells->Find(FIntPoint(FMath::FloorToInt(W.X / SegmentCellSize), FMath::FloorToInt(W.Y / SegmentCellSize)));
		if (!InCell || InCell->Num() < 2)
		{
			return false;
		}
		for (const AMilRoadActor* Other : *InCell)
		{
			if (Other != this && Other->WinsJunctionOver(*this) && NeedsYieldSign(RoadClass, Other->RoadClass) && Other->Contains(W))
			{
				return true;
			}
		}
		return false;
	};
	struct FSign { FVector At; FVector Facing; };
	TArray<FSign> Signs;
	for (int32 k = Chunk.FirstPoint; k < Chunk.LastPoint; ++k)
	{
		const FVector A = Points[k], B = Points[k + 1];
		const FVector Dir = (B - A).GetSafeNormal2D();
		const float Length = static_cast<float>(FVector::Dist2D(A, B));
		if (Dir.IsNearlyZero())
		{
			continue;
		}
		const FVector Side(-Dir.Y, Dir.X, 0.f);	// rechts in Fahrtrichtung A -> B
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / JunctionStepCm));
		bool bPrev = UnderMajor(A);
		for (int32 s = 1; s <= Steps; ++s)
		{
			const float T = FMath::Min(1.f, s * JunctionStepCm / Length);
			const FVector P = FMath::Lerp(A, B, T);
			const bool bNow = UnderMajor(P);
			if (bNow != bPrev)
			{
				const FVector Prev = FMath::Lerp(A, B, FMath::Max(0.f, (s - 1) * JunctionStepCm / Length));
				// Fahrt in Richtung der Einmuendung: Schild rechts, Blick gegen die Fahrtrichtung
				const FVector Travel = bNow ? Dir : -Dir;
				const FVector Free = bNow ? Prev : P;
				const FVector At = Free - Travel * SignBackCm + FVector(Travel.Y * -1.f, Travel.X, 0.f) * (Half + PostOffsetCm * 0.6f);
				if (!CoveredByOtherRoad(ToWorld.TransformPosition(At)))
				{
					Signs.Add({ At, -Travel });
				}
			}
			bPrev = bNow;
		}
	}
	if (Signs.IsEmpty())
	{
		return;
	}
	UInstancedStaticMeshComponent* SignPoles = MakeSet(TEXT("RoadSignPoles"), FLinearColor(0.35f, 0.35f, 0.36f));
	Chunk.SignPoles = SignPoles;
	UMaterialInterface* Terrain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MilSim/Materials/M_MilTerrain.M_MilTerrain"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	TArray<FVector> Vertices, Normals;
	TArray<int32> Triangles;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	// Dreieck mit der Spitze nach unten (Kante Size), um Center in der Ebene (Right, Up), beidseitig
	auto Triangle = [&](const FVector& Center, const FVector& Right, const FVector& Normal, float Size, const FColor& Color)
	{
		const float Height = Size * 0.8660254f;
		const FVector P[3] = { Center - Right * Size * 0.5f + FVector(0.f, 0.f, Height / 3.f), Center + Right * Size * 0.5f + FVector(0.f, 0.f, Height / 3.f),
			Center - FVector(0.f, 0.f, Height * 2.f / 3.f) };
		for (const float Face : { 1.f, -1.f })
		{
			const int32 Base = Vertices.Num();
			Vertices.Append({ P[0], P[1], P[2] });
			Normals.Append({ Normal * Face, Normal * Face, Normal * Face });
			Colors.Append({ Color, Color, Color });
			UVs.Append({ FVector2D(0, 0), FVector2D(1, 0), FVector2D(0.5, 1) });
			if (Face > 0.f) { Triangles.Append({ Base, Base + 2, Base + 1 }); }
			else { Triangles.Append({ Base, Base + 1, Base + 2 }); }
		}
	};
	TArray<FTransform> Poles;
	for (const FSign& Sign : Signs)
	{
		FVector At = Sign.At;
		float Z = 0.f;
		if (!Ground(At, Z))
		{
			continue;
		}
		At.Z = Z;
		Poles.Add(FTransform(FRotator(0.f, Sign.Facing.Rotation().Yaw, 0.f), At + FVector(0.f, 0.f, 105.f), FVector(0.07f, 0.07f, 2.1f)));
		const FVector Right(-Sign.Facing.Y, Sign.Facing.X, 0.f);
		const FVector Plate = At + FVector(0.f, 0.f, 195.f);
		Triangle(Plate + Sign.Facing * 4.5f, Right, Sign.Facing, 90.f, FColor(200, 30, 30, 0));		// roter Rand
		Triangle(Plate + Sign.Facing * 5.5f, Right, Sign.Facing, 62.f, FColor(235, 235, 232, 0));	// weisses Feld
		Triangle(Plate + Sign.Facing * 3.5f, Right, -Sign.Facing, 90.f, FColor(110, 110, 112, 0));	// Rueckseite
	}
	SignPoles->AddInstances(Poles, false, false);
	Chunk.Signs = Poles.Num();
	if (Terrain && !Vertices.IsEmpty())
	{
		UProceduralMeshComponent* SignPlates = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), TEXT("RoadSignPlates")), RF_Transient);
		Chunk.SignPlates = SignPlates;
		SignPlates->SetupAttachment(Root);
		SignPlates->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SignPlates->SetCanEverAffectNavigation(false);
		SignPlates->RegisterComponent();
		SignPlates->CreateMeshSection(0, Vertices, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
		SignPlates->SetMaterial(0, Terrain);
	}
}

bool AMilRoadActor::WinsJunctionOver(const AMilRoadActor& Other) const
{
	const int32 Mine = MilSim::Roads::JunctionRank(RoadClass), Theirs = MilSim::Roads::JunctionRank(Other.RoadClass);
	return Mine != Theirs ? Mine > Theirs : GetName() < Other.GetName();
}

void AMilRoadActor::ShapeJunctions(const TArray<AMilRoadActor*>& Roads)
{
	TSharedPtr<TMap<FIntPoint, TArray<AMilRoadActor*>>> SharedCells = MakeShared<TMap<FIntPoint, TArray<AMilRoadActor*>>>();
	TMap<FIntPoint, TArray<AMilRoadActor*>>& Cells = *SharedCells;
	for (AMilRoadActor* Road : Roads)
	{
		if (!Road || Road->Points.Num() < 2)
		{
			continue;
		}
		if (!Road->bSegmentGridValid || !Road->GridTransform.Equals(Road->GetActorTransform(), 1.f))
		{
			Road->BuildSegmentGrid();
		}
		for (const TPair<FIntPoint, TArray<int32>>& Cell : Road->SegmentCells)
		{
			Cells.FindOrAdd(Cell.Key).AddUnique(Road);
		}
	}
	TArray<AMilRoadActor*> Affected;
	for (const TPair<FIntPoint, TArray<AMilRoadActor*>>& Cell : Cells)
	{
		if (Cell.Value.Num() > 1)
		{
			for (AMilRoadActor* Road : Cell.Value)
			{
				Affected.AddUnique(Road);
			}
		}
	}
	for (AMilRoadActor* Road : Affected)
	{
		Road->JunctionCells = &Cells;
		for (FMilRoadChunk& Chunk : Road->Chunks)
		{
			if (Chunk.bBuilt)
			{
				Road->BuildChunkVisuals(Chunk);
			}
		}
		// KG-M4: gestreamte Strassen behalten die Zellen fuer spaeter gebaute Abschnitte
		Road->SharedJunctionCells = Road->bStreamChunks ? SharedCells : nullptr;
		Road->JunctionCells = Road->bStreamChunks ? &Cells : nullptr;
	}
}

void AMilRoadActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void AMilRoadActor::BeginPlay()
{
	Super::BeginPlay();
	if (Chunks.IsEmpty() || AlongAt.Num() != Points.Num())
	{
		Rebuild();
	}
	for (const FMilRoadChunk& Chunk : Chunks)
	{
		for (UBoxComponent* Box : Chunk.NavBoxes)
		{
			FNavigationSystem::UpdateComponentData(*Box);
		}
	}
	if (UMilSurfaceSubsystem* SurfaceSubsystem = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>())
	{
		SurfaceSubsystem->RegisterRoad(this);
	}
}

void AMilRoadActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMilSurfaceSubsystem* SurfaceSubsystem = GetWorld() ? GetWorld()->GetSubsystem<UMilSurfaceSubsystem>() : nullptr)
	{
		SurfaceSubsystem->UnregisterRoad(this);
	}
	Super::EndPlay(EndPlayReason);
}
