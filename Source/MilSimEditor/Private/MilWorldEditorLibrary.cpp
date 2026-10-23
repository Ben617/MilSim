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

	// Farbe einer Flaeche im Vorschaubild
	FColor SurfaceColor(const FGameplayTag& Surface)
	{
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		static const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"), false);
		static const FGameplayTag Mud = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"), false);
		static const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"), false);
		static const FGameplayTag Road = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road"), false);
		if (Surface == Water) { return FColor(52, 96, 148); }
		if (Surface == Forest) { return FColor(46, 86, 46); }
		if (Surface == Mud) { return FColor(104, 92, 64); }
		if (Surface == Snow) { return FColor(226, 230, 236); }
		if (Surface == Road) { return FColor(136, 130, 120); }
		return FColor(118, 128, 86);	// offenes Gelaende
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
	const FVector2D SizeCm = Description->HeightField.SizeCm();
	const int32 SizeX = FMath::Clamp(Width, 64, 2048);
	const int32 SizeY = FMath::Clamp(FMath::RoundToInt(SizeX * SizeCm.Y / FMath::Max(1.0, SizeCm.X)), 64, 4096);

	// Hoehenbereich fuer die Schummerung
	float MinHeight = TNumericLimits<float>::Max(), MaxHeight = TNumericLimits<float>::Lowest();
	for (int32 Y = 0; Y < Description->HeightField.CountY; Y += 4)
	{
		for (int32 X = 0; X < Description->HeightField.CountX; X += 4)
		{
			const float Height = Description->HeightField.SampleAt(X, Y);
			MinHeight = FMath::Min(MinHeight, Height);
			MaxHeight = FMath::Max(MaxHeight, Height);
		}
	}
	const float Range = FMath::Max(1.f, MaxHeight - MinHeight);
	const FVector LightDirection = FVector(-0.6f, -0.5f, 0.62f).GetSafeNormal();	// Sonne von Nordwest

	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(SizeX * SizeY);
	for (int32 Py = 0; Py < SizeY; ++Py)
	{
		for (int32 Px = 0; Px < SizeX; ++Px)
		{
			const float LocalX = (Px + 0.5f) / SizeX * static_cast<float>(SizeCm.X);
			const float LocalY = (1.f - (Py + 0.5f) / SizeY) * static_cast<float>(SizeCm.Y);	// Bild: Norden oben
			const FVector World(Description->OriginCm().X + LocalX, Description->OriginCm().Y + LocalY, 0.f);
			FColor Color = SurfaceColor(Description->SurfaceAt(World));
			// Schummerung: Licht auf die Flaechennormale, dazu etwas Hoehenabstufung
			const FVector Normal = Description->HeightField.NormalAtLocal(LocalX, LocalY);
			const float Light = FMath::Clamp(0.55f + 0.75f * static_cast<float>(FVector::DotProduct(Normal, LightDirection)), 0.25f, 1.4f);
			const float HeightFactor = 0.85f + 0.3f * (Description->HeightField.HeightAtLocal(LocalX, LocalY) - MinHeight) / Range;
			Color.R = static_cast<uint8>(FMath::Clamp(Color.R * Light * HeightFactor, 0.f, 255.f));
			Color.G = static_cast<uint8>(FMath::Clamp(Color.G * Light * HeightFactor, 0.f, 255.f));
			Color.B = static_cast<uint8>(FMath::Clamp(Color.B * Light * HeightFactor, 0.f, 255.f));
			Color.A = 255;
			Pixels[Py * SizeX + Px] = Color;
		}
	}
	// Strassen heller einzeichnen
	auto PlotWorld = [&](const FVector2D& WorldPoint, const FColor& Color, int32 Thickness)
	{
		const FVector2D Local = WorldPoint - Description->OriginCm();
		const int32 Px = FMath::RoundToInt(Local.X / FMath::Max(1.0, SizeCm.X) * SizeX);
		const int32 Py = FMath::RoundToInt((1.f - Local.Y / FMath::Max(1.0, SizeCm.Y)) * SizeY);
		for (int32 Dy = -Thickness; Dy <= Thickness; ++Dy)
		{
			for (int32 Dx = -Thickness; Dx <= Thickness; ++Dx)
			{
				const int32 X = Px + Dx, Y = Py + Dy;
				if (X >= 0 && Y >= 0 && X < SizeX && Y < SizeY)
				{
					Pixels[Y * SizeX + X] = Color;
				}
			}
		}
	};
	for (const FMilWorldRoad& Road : Description->Roads)
	{
		for (int32 k = 0; k + 1 < Road.Points.Num(); ++k)
		{
			const float Length = FVector2D::Distance(Road.Points[k], Road.Points[k + 1]);
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / FMath::Max(100.0, SizeCm.X / SizeX)));
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				PlotWorld(FMath::Lerp(Road.Points[k], Road.Points[k + 1], static_cast<float>(Step) / Steps), FColor(206, 196, 176), 0);
			}
		}
	}
	// Bauwerke als Punkte, Raeume als Rahmen
	for (const FMilWorldStructure& Structure : Description->Structures)
	{
		PlotWorld(Structure.Location, FColor(60, 50, 44), 1);
	}
	for (const FMilWorldZone& Zone : Description->Zones)
	{
		const FColor Color = Zone.Side == 0 ? FColor(70, 110, 220) : Zone.Side == 1 ? FColor(210, 70, 60) : FColor(240, 210, 90);
		const int32 Steps = 64;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const float Alpha = static_cast<float>(Step) / Steps;
			const float X0 = Zone.Center.X - Zone.Extent.X, X1 = Zone.Center.X + Zone.Extent.X;
			const float Y0 = Zone.Center.Y - Zone.Extent.Y, Y1 = Zone.Center.Y + Zone.Extent.Y;
			PlotWorld(FVector2D(FMath::Lerp(X0, X1, Alpha), Y0), Color, 0);
			PlotWorld(FVector2D(FMath::Lerp(X0, X1, Alpha), Y1), Color, 0);
			PlotWorld(FVector2D(X0, FMath::Lerp(Y0, Y1, Alpha)), Color, 0);
			PlotWorld(FVector2D(X1, FMath::Lerp(Y0, Y1, Alpha)), Color, 0);
		}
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
