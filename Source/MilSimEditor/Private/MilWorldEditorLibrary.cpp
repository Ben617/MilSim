#include "MilWorldEditorLibrary.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EditorAssetLibrary.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Components/SkyLightComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerStart.h"
#include "MilSimEditorLibrary.h"
#include "MilWorldDescription.h"
#include "MilWorldPreview.h"
#include "MilWorldSubsystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "LevelEditorSubsystem.h"
#include "UObject/SavePackage.h"
#include "EngineUtils.h"

namespace
{
	bool SavePackageFor(UObject* Object)
	{
		UPackage* Package = Object ? Object->GetOutermost() : nullptr;
		if (!Package)
		{
			return false;
		}
		Package->MarkPackageDirty();
		const FString FileName = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_NoError;
		return UPackage::SavePackage(Package, nullptr, *FileName, Args);
	}

}

bool UMilWorldEditorLibrary::SaveWorld(UMilWorldDescription* Description)
{
	return Description && SavePackageFor(Description);
}

UTexture2D* UMilWorldEditorLibrary::CreatePreview(UMilWorldDescription* Description, int32 Width)
{
	if (!Description || !Description->HeightField.IsValid())
	{
		return nullptr;
	}
	TArray<FColor> Pixels;
	int32 SizeY = 0;
	MilSim::WorldPreview::Render(*Description, Width, Pixels, SizeY);
	const int32 SizeX = FMath::Clamp(Width, 64, 2048);
	if (Pixels.IsEmpty())
	{
		return nullptr;
	}

	// Textur neben der Beschreibung anlegen
	const FString PackagePath = FPackageName::GetLongPackagePath(Description->GetOutermost()->GetName());
	const FString AssetName = FString::Printf(TEXT("T_Preview_%s"), *Description->GetName().Replace(TEXT("DA_World_"), TEXT("")));
	const FString FullPath = PackagePath / AssetName;
	UPackage* Package = CreatePackage(*FullPath);
	if (!Package)
	{
		return nullptr;
	}
	UTexture2D* Texture = FindObject<UTexture2D>(Package, *AssetName);
	const bool bNew = Texture == nullptr;
	if (bNew)
	{
		Texture = NewObject<UTexture2D>(Package, *AssetName, RF_Public | RF_Standalone);
	}
	Texture->Source.Init(SizeX, SizeY, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
	Texture->SRGB = true;
	Texture->CompressionSettings = TC_Default;
	Texture->MipGenSettings = TMGS_NoMipmaps;
	Texture->UpdateResource();
	if (bNew)
	{
		FAssetRegistryModule::AssetCreated(Texture);
	}
	SavePackageFor(Texture);
	Description->Preview = Texture;
	SavePackageFor(Description);
	UE_LOG(LogTemp, Display, TEXT("[MilSim] Vorschaubild %s (%d x %d) erzeugt"), *FullPath, SizeX, SizeY);
	return Texture;
}

bool UMilWorldEditorLibrary::CreateMapForWorld(UMilWorldDescription* Description, const FString& MapPackagePath, bool bOverwrite)
{
	ULevelEditorSubsystem* LevelEditor = GEditor ? GEditor->GetEditorSubsystem<ULevelEditorSubsystem>() : nullptr;
	UEditorActorSubsystem* Actors = GEditor ? GEditor->GetEditorSubsystem<UEditorActorSubsystem>() : nullptr;
	if (!Description || !LevelEditor || !Actors || !Description->HeightField.IsValid())
	{
		return false;
	}
	if (FPackageName::DoesPackageExist(MapPackagePath))
	{
		if (!bOverwrite)
		{
			UE_LOG(LogTemp, Warning, TEXT("[MilSim] Karte %s gibt es schon (bOverwrite = false)"), *MapPackagePath);
			return false;
		}
		UEditorAssetLibrary::DeleteAsset(MapPackagePath);
	}
	if (!LevelEditor->NewLevel(MapPackagePath))
	{
		return false;
	}
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World)
	{
		return false;
	}
	const FVector2D SizeCm = Description->HeightField.SizeCm();
	const float CenterHeight = Description->HeightAt(FVector(Description->Center.X, Description->Center.Y, 0.f));

	AMilWorldActor* Builder = World->SpawnActor<AMilWorldActor>(AMilWorldActor::StaticClass(), FTransform::Identity);
	if (!Builder)
	{
		return false;
	}
	Builder->Description = Description;
	Builder->SetActorLabel(TEXT("WorldBuilder"));
	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(),
		FTransform(FRotator(-45.f, 20.f, 0.f), FVector(0.f, 0.f, CenterHeight + 50000.f)));
	if (Sun)
	{
		Sun->SetActorLabel(TEXT("Sun"));
	}
	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform(FVector(0.f, 0.f, CenterHeight + 20000.f))))
	{
		Sky->SetActorLabel(TEXT("SkyLight"));
		Sky->GetLightComponent()->bRealTimeCapture = true;
	}
	if (APlayerStart* Start = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(),
		FTransform(FVector(Description->Center.X, Description->Center.Y - SizeCm.Y * 0.45, CenterHeight + 20000.f))))
	{
		Start->SetActorLabel(TEXT("PlayerStart"));
	}
	if (!LevelEditor->SaveCurrentLevel())
	{
		return false;
	}
	if (!UMilSimEditorLibrary::CreateNavMeshBoundsVolume(FVector(Description->Center.X, Description->Center.Y, CenterHeight + 10000.f),
		FVector(SizeCm.X, SizeCm.Y, 60000.f)))
	{
		return false;
	}
	if (!LevelEditor->SaveCurrentLevel() || !LevelEditor->LoadLevel(MapPackagePath))
	{
		return false;
	}
	// Grosse Karten brauchen grosse Navmesh-Kacheln: bei 10 m verlangt eine Karte dieser Groesse Millionen Kacheln,
	// die Engine kappt das und warnt. Gebaut werden ohnehin nur die Kacheln um die Rufer (W-M3).
	const float TileSize = FMath::Max(SizeCm.X, SizeCm.Y) > 500000.0 ? 12800.f : 1000.f;
	int32 NavData = 0;
	for (TActorIterator<ARecastNavMesh> It(GEditor->GetEditorWorldContext().World()); It; ++It)
	{
		// TileSizeUU ist in der Engine geschuetzt - ueber die Reflexion setzen (wie der Editor es tut)
		if (FFloatProperty* Property = FindFProperty<FFloatProperty>(ARecastNavMesh::StaticClass(), TEXT("TileSizeUU")))
		{
			Property->SetPropertyValue_InContainer(*It, TileSize);
		}
		++NavData;
	}
	if (NavData == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MilSim] Keine Navigationsdaten in %s gefunden"), *MapPackagePath);
	}
	const bool bSaved = LevelEditor->SaveCurrentLevel();
	UE_LOG(LogTemp, Display, TEXT("[MilSim] Karte %s angelegt (%.0f x %.0f m, %d Navigationsdaten mit %.0f-m-Kacheln)"),
		*MapPackagePath, Description->SizeMeters().X, Description->SizeMeters().Y, NavData, TileSize / 100.f);
	return bSaved;
}
