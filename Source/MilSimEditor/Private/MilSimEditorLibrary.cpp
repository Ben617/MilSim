#include "MilSimEditorLibrary.h"
#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#include "Editor.h"
#include "Engine/World.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"

AActor* UMilSimEditorLibrary::CreateNavMeshBoundsVolume(FVector Center, FVector Size)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANavMeshBoundsVolume* Volume = World->SpawnActor<ANavMeshBoundsVolume>(Center, FRotator::ZeroRotator, Params);
	if (!Volume)
	{
		return nullptr;
	}

	// Gleicher Weg wie beim Platzieren im Editor (UActorFactoryBoxVolume): Brush aus Quader-Builder
	UCubeBuilder* Builder = NewObject<UCubeBuilder>();
	Builder->X = Size.X;
	Builder->Y = Size.Y;
	Builder->Z = Size.Z;
	UActorFactory::CreateBrushForVolumeActor(Volume, Builder);

	Volume->SetActorLabel(TEXT("NavMeshBounds"));
	Volume->PostEditChange();
	return Volume;
}

bool UMilSimEditorLibrary::BuildNavigation()
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (!Navigation)
	{
		return false;
	}
	Navigation->Build(); // synchron
	return true;
}
