#include "MilDebrisSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MilSimLog.h"

bool UMilDebrisSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilDebrisSubsystem::Deinitialize()
{
	Collapses.Reset();
	Super::Deinitialize();
}

void UMilDebrisSubsystem::Clear()
{
	for (const FCollapse& Collapse : Collapses)
	{
		if (AActor* Holder = Collapse.Holder.Get())
		{
			Holder->Destroy();
		}
	}
	Collapses.Reset();
}

void UMilDebrisSubsystem::CaptureState(FMilSavedDebris& Out) const
{
	Out = FMilSavedDebris();
	TMap<TTuple<UStaticMesh*, UMaterialInterface*>, int32> LookIndex;
	for (const FCollapse& Collapse : Collapses)
	{
		const AActor* Holder = Collapse.Holder.Get();
		if (!Holder)
		{
			continue;
		}
		FMilSavedDebrisCollapse& Saved = Out.Collapses.AddDefaulted_GetRef();
		TInlineComponentArray<UStaticMeshComponent*> Bodies(Holder);
		for (const UStaticMeshComponent* Body : Bodies)
		{
			UStaticMesh* Mesh = Body->GetStaticMesh();
			if (!Mesh)
			{
				continue;
			}
			UMaterialInterface* Material = Body->GetMaterial(0);
			int32* Found = LookIndex.Find({ Mesh, Material });
			if (!Found)
			{
				FMilSavedDebrisLook Look;
				Look.Mesh = Mesh;
				if (const UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Material))
				{
					Look.Material = Dynamic->Parent;
					FLinearColor Color;
					if (Dynamic->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), Color))
					{
						Look.bTinted = true;
						Look.Color = Color;
					}
				}
				else
				{
					Look.Material = Material;
				}
				Found = &LookIndex.Add({ Mesh, Material }, Out.Looks.Add(Look));
			}
			// fallende Stuecke werden in ihrer jetzigen Lage gespeichert (beim Laden eingefroren)
			Saved.Pieces.Add({ *Found, Body->GetComponentTransform() });
		}
		if (Saved.Pieces.IsEmpty())
		{
			Out.Collapses.Pop();
		}
	}
}

void UMilDebrisSubsystem::BeginRestore()
{
	Clear();
	bRestoring = true;
}

void UMilDebrisSubsystem::RestoreState(const FMilSavedDebris& In)
{
	Clear();
	bRestoring = false;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	struct FLoaded { UStaticMesh* Mesh = nullptr; UMaterialInterface* Material = nullptr; };
	TArray<FLoaded> Looks;
	for (const FMilSavedDebrisLook& Look : In.Looks)
	{
		FLoaded Loaded;
		Loaded.Mesh = Cast<UStaticMesh>(Look.Mesh.TryLoad());
		UMaterialInterface* Base = Cast<UMaterialInterface>(Look.Material.TryLoad());
		if (Base && Look.bTinted)
		{
			UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Base, this);
			Dynamic->SetVectorParameterValue(TEXT("Color"), Look.Color);
			Loaded.Material = Dynamic;
		}
		else
		{
			Loaded.Material = Base;
		}
		Looks.Add(Loaded);
	}
	for (const FMilSavedDebrisCollapse& Saved : In.Collapses)
	{
		if (Saved.Pieces.IsEmpty())
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		const FVector At = Saved.Pieces[0].World.GetLocation();
		AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(At), Params);
		if (!Holder)
		{
			continue;
		}
		USceneComponent* Root = NewObject<USceneComponent>(Holder, TEXT("Root"));
		Holder->SetRootComponent(Root);
		Root->RegisterComponent();
		Root->SetWorldTransform(FTransform(At));
		FCollapse& Record = Collapses.AddDefaulted_GetRef();
		Record.Holder = Holder;
		for (const FMilSavedDebrisPiece& Piece : Saved.Pieces)
		{
			if (!Looks.IsValidIndex(Piece.Look) || !Looks[Piece.Look].Mesh)
			{
				continue;
			}
			UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(Holder);
			Body->SetStaticMesh(Looks[Piece.Look].Mesh);
			Body->SetMaterial(0, Looks[Piece.Look].Material);
			Body->SetMobility(EComponentMobility::Movable);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetCanEverAffectNavigation(false);
			Body->SetGenerateOverlapEvents(false);
			Body->CastShadow = Piece.World.GetScale3D().GetMax() > 0.5f;
			Body->SetupAttachment(Root);
			Body->SetWorldTransform(Piece.World);
			Body->RegisterComponent();
			++Record.Pieces;
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Truemmer geladen: %d Einstuerze, %d Stuecke"), Collapses.Num(), NumPieces());
}

float UMilDebrisSubsystem::NextFloat()
{
	// eigener kleiner Zufall (nur Bild): unabhaengig von den Zufallsstroemen der Simulation
	Seed = Seed * 1664525u + 1013904223u;
	return static_cast<float>((Seed >> 8) & 0xFFFF) / 65535.f;
}

void UMilDebrisSubsystem::SplitPart(const FTransform& Part, TArray<FTransform>& OutChunks)
{
	const FVector Size = Part.GetScale3D() * 100.f;	// Einheitswuerfel 1 m
	int32 N[3];
	for (int32 a = 0; a < 3; ++a)
	{
		N[a] = FMath::Clamp(FMath::CeilToInt(FMath::Abs(Size[a]) / MaxChunkCm), 1, MaxChunksPerPart);
	}
	// hoechstens MaxChunksPerPart Stuecke: die kuerzeste geteilte Seite zuerst zuruecknehmen
	while (N[0] * N[1] * N[2] > MaxChunksPerPart)
	{
		int32 Smallest = INDEX_NONE;
		for (int32 a = 0; a < 3; ++a)
		{
			if (N[a] > 1 && (Smallest == INDEX_NONE || N[a] < N[Smallest]))
			{
				Smallest = a;
			}
		}
		--N[Smallest];
	}
	const FVector ChunkScale(Part.GetScale3D().X / N[0], Part.GetScale3D().Y / N[1], Part.GetScale3D().Z / N[2]);
	for (int32 x = 0; x < N[0]; ++x)
	{
		for (int32 y = 0; y < N[1]; ++y)
		{
			for (int32 z = 0; z < N[2]; ++z)
			{
				const FVector Local((x + 0.5f) / N[0] - 0.5f, (y + 0.5f) / N[1] - 0.5f, (z + 0.5f) / N[2] - 0.5f);
				const FVector Offset = Part.GetRotation().RotateVector(Local * Size);
				OutChunks.Add(FTransform(Part.GetRotation(), Part.GetLocation() + Offset, ChunkScale));
			}
		}
	}
}

int32 UMilDebrisSubsystem::Collapse(TConstArrayView<FPiece> Parts, const FVector& Center, const FVector& From, float GroundZ,
	const FVector2D& HalfExtent, float Yaw, int32* OutPhysics)
{
	UWorld* World = GetWorld();
	if (!World || Parts.IsEmpty() || bRestoring)
	{
		return 0;	// ZG-M9: beim Laden liegen die gespeicherten Stuecke, nichts faellt neu
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FRotator(0.f, Yaw, 0.f), FVector(Center.X, Center.Y, GroundZ)), Params);
	if (!Holder)
	{
		return 0;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Holder, TEXT("Root"));
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();
	Root->SetWorldTransform(FTransform(FRotator(0.f, Yaw, 0.f), FVector(Center.X, Center.Y, GroundZ)));
	// Bodenplatte nur fuer die Stuecke (PhysicsBody gegen PhysicsBody), fuer alle Abfragen unsichtbar
	UBoxComponent* Ground = NewObject<UBoxComponent>(Holder, TEXT("DebrisGround"));
	Ground->SetupAttachment(Root);
	Ground->SetBoxExtent(FVector(HalfExtent.X + 1200.f, HalfExtent.Y + 1200.f, 50.f));
	Ground->SetRelativeLocation(FVector(0.f, 0.f, -50.f));
	Ground->SetCollisionObjectType(ECC_PhysicsBody);
	Ground->SetCollisionResponseToAllChannels(ECR_Ignore);
	Ground->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Ground->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	Ground->SetCanEverAffectNavigation(false);
	Ground->SetHiddenInGame(true);
	Ground->RegisterComponent();

	// Stuecke: alle Bauteile zerlegen, gleichmaessig ausduennen, wenn es zu viele sind
	TArray<TPair<int32, FTransform>> Chunks;	// Bauteilindex, Lage
	for (int32 p = 0; p < Parts.Num(); ++p)
	{
		TArray<FTransform> Split;
		SplitPart(Parts[p].World, Split);
		for (const FTransform& Chunk : Split)
		{
			Chunks.Add({ p, Chunk });
		}
	}
	if (Chunks.Num() > MaxChunksPerCollapse)
	{
		TArray<TPair<int32, FTransform>> Thinned;
		const float Step = static_cast<float>(Chunks.Num()) / MaxChunksPerCollapse;
		for (int32 k = 0; k < MaxChunksPerCollapse; ++k)
		{
			Thinned.Add(Chunks[FMath::Min(FMath::FloorToInt(k * Step), Chunks.Num() - 1)]);
		}
		Chunks = MoveTemp(Thinned);
	}
	FCollapse& Record = Collapses.AddDefaulted_GetRef();
	Record.Holder = Holder;
	int32 Active = NumActiveBodies();
	int32 Physics = 0;
	const FVector Away2D = FVector(Center.X - From.X, Center.Y - From.Y, 0.f).GetSafeNormal();
	for (int32 c = 0; c < Chunks.Num(); ++c)
	{
		const FPiece& Part = Parts[Chunks[c].Key];
		FTransform Chunk = Chunks[c].Value;
		UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(Holder);
		Body->SetStaticMesh(Part.Mesh);
		Body->SetMaterial(0, Part.Material);
		Body->SetMobility(EComponentMobility::Movable);
		Body->SetCollisionObjectType(ECC_PhysicsBody);
		Body->SetCollisionResponseToAllChannels(ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
		Body->SetCanEverAffectNavigation(false);
		Body->SetGenerateOverlapEvents(false);
		Body->CastShadow = Chunk.GetScale3D().GetMax() > 0.5f;	// kleine Brocken ohne Schatten
		Body->SetupAttachment(Root);
		const bool bPhysics = Active < MaxActiveBodies;
		if (!bPhysics)
		{
			// ueber dem Budget: gleich am Boden liegen lassen (sinkt ohne Physik)
			FVector At = Chunk.GetLocation();
			At.Z = GroundZ + Chunk.GetScale3D().Z * 50.f * NextFloat();
			Chunk.SetLocation(At);
			Chunk.SetRotation(FQuat(FRotator(NextFloat() * 30.f - 15.f, NextFloat() * 360.f, NextFloat() * 30.f - 15.f)) * Chunk.GetRotation());
		}
		Body->SetWorldTransform(Chunk);
		Body->RegisterComponent();
		if (bPhysics)
		{
			Body->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
			Body->SetSimulatePhysics(true);
			Body->SetEnableGravity(true);
			const FVector S = Chunk.GetScale3D();
			Body->SetMassOverrideInKg(NAME_None, FMath::Clamp(S.X * S.Y * S.Z * 1800.f, 20.f, 3000.f), true);
			// Anstoss: vom Einschlag weg und auseinander, dazu Drehung
			const FVector Outward = FVector(Chunk.GetLocation().X - Center.X, Chunk.GetLocation().Y - Center.Y, 0.f).GetSafeNormal();
			const FVector Push = (Away2D * 250.f + Outward * 150.f) * (0.5f + NextFloat()) + FVector(0.f, 0.f, 100.f * NextFloat());
			Body->SetPhysicsLinearVelocity(Push);
			Body->SetPhysicsAngularVelocityInDegrees(FVector(NextFloat() - 0.5f, NextFloat() - 0.5f, NextFloat() - 0.5f) * 240.f);
			Record.Bodies.Add(Body);
			++Active;
			++Physics;
		}
		else
		{
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	Record.Pieces = Chunks.Num();
	if (OutPhysics)
	{
		*OutPhysics = Physics;
	}
	UE_LOG(LogMilSim, Verbose, TEXT("Einsturz: %d Stuecke (%d mit Physik) aus %d Bauteilen"), Chunks.Num(), Physics, Parts.Num());
	Trim();
	return Chunks.Num();
}

void UMilDebrisSubsystem::Freeze(FCollapse& Collapse)
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Body : Collapse.Bodies)
	{
		if (UStaticMeshComponent* Component = Body.Get())
		{
			Component->SetSimulatePhysics(false);
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	Collapse.Bodies.Reset();
	if (AActor* Holder = Collapse.Holder.Get())
	{
		if (UBoxComponent* Ground = Holder->FindComponentByClass<UBoxComponent>())
		{
			Ground->DestroyComponent();
		}
	}
}

void UMilDebrisSubsystem::Trim()
{
	int32 Total = NumPieces();
	while (Total > MaxPieces && Collapses.Num() > 1)
	{
		Total -= Collapses[0].Pieces;
		if (AActor* Holder = Collapses[0].Holder.Get())
		{
			Holder->Destroy();
		}
		Collapses.RemoveAt(0);
	}
}

void UMilDebrisSubsystem::Tick(float DeltaTime)
{
	for (FCollapse& Collapse : Collapses)
	{
		if (Collapse.Bodies.IsEmpty())
		{
			continue;
		}
		Collapse.Age += DeltaTime;
		bool bAllAsleep = Collapse.Age > 1.5f;
		for (const TWeakObjectPtr<UStaticMeshComponent>& Body : Collapse.Bodies)
		{
			if (UStaticMeshComponent* Component = Body.Get(); Component && Component->IsAnyRigidBodyAwake())
			{
				bAllAsleep = false;
				break;
			}
		}
		if (bAllAsleep || Collapse.Age >= FreezeSeconds)
		{
			Freeze(Collapse);
		}
	}
}

int32 UMilDebrisSubsystem::NumPieces() const
{
	int32 Total = 0;
	for (const FCollapse& Collapse : Collapses)
	{
		Total += Collapse.Pieces;
	}
	return Total;
}

int32 UMilDebrisSubsystem::NumActiveBodies() const
{
	int32 Total = 0;
	for (const FCollapse& Collapse : Collapses)
	{
		Total += Collapse.Bodies.Num();
	}
	return Total;
}
