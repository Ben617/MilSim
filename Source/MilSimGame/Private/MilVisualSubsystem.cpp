#include "MilVisualSubsystem.h"

#include "MilVisualSet.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	// Die EINZIGE Stelle im Spielcode, die nach GR-M2 noch Engine-Grundkoerper kennt.
	// GR-M3 (Platzhalter 2.0) ersetzt diese Pfade durch eigene Platzhaltergeometrie, ohne
	// dass eine Darstellung davon erfaehrt.
	const TCHAR* PlaceholderPath(EMilPlaceholderShape Shape)
	{
		switch (Shape)
		{
		case EMilPlaceholderShape::Cube:		return TEXT("/Engine/BasicShapes/Cube.Cube");
		case EMilPlaceholderShape::Cylinder:	return TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
		case EMilPlaceholderShape::Sphere:		return TEXT("/Engine/BasicShapes/Sphere.Sphere");
		case EMilPlaceholderShape::Plane:		return TEXT("/Engine/BasicShapes/Plane.Plane");
		default:								return nullptr;
		}
	}

	const TCHAR* LevelName(EMilRepresentationLevel Level)
	{
		switch (Level)
		{
		case EMilRepresentationLevel::Actor:		return TEXT("Actor");
		case EMilRepresentationLevel::Instanced:	return TEXT("Instanz");
		default:									return TEXT("Hidden");
		}
	}
}

bool UMilVisualSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE
		|| WorldType == EWorldType::Editor || WorldType == EWorldType::EditorPreview;
}

void UMilVisualSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	if (Settings && !Settings->VisualCatalog.IsNull())
	{
		LoadedCatalog = Settings->VisualCatalog.LoadSynchronous();
		if (!LoadedCatalog)
		{
			UE_LOG(LogMilSimVisual, Warning,
				TEXT("Darstellungskatalog '%s' aus den MilSim-Einstellungen laedt nicht. Es wird ueberall der Platzhalter gezeichnet."),
				*Settings->VisualCatalog.ToString());
		}
	}

	RebuildIndex();
}

void UMilVisualSubsystem::Deinitialize()
{
	Index.Reset();
	PlaceholderMeshes.Reset();
	PlaceholderMaterial = nullptr;
	LoadedCatalog = nullptr;
	ReportedMissing.Reset();
	Stats = FStats();

	Super::Deinitialize();
}

void UMilVisualSubsystem::SetCatalogForTesting(UMilVisualCatalog* Catalog)
{
	LoadedCatalog = Catalog;
	ReportedMissing.Reset();
	RebuildIndex();
}

void UMilVisualSubsystem::RebuildIndex()
{
	Index.Reset();
	if (!LoadedCatalog)
	{
		Stats.Sets = 0;
		return;
	}

	for (const TObjectPtr<UMilVisualSet>& Entry : LoadedCatalog->Sets)
	{
		UMilVisualSet* Set = Entry.Get();
		if (!Set)
		{
			UE_LOG(LogMilSimVisual, Warning, TEXT("Leerer Eintrag im Darstellungskatalog '%s' - wird uebersprungen."),
				*LoadedCatalog->GetName());
			continue;
		}
		if (!Set->Key.IsValid())
		{
			UE_LOG(LogMilSimVisual, Warning, TEXT("Darstellungssatz '%s' hat keinen Schluessel - wird uebersprungen."),
				*Set->GetName());
			continue;
		}
		if (const TObjectPtr<UMilVisualSet>* Existing = Index.Find(Set->Key))
		{
			UE_LOG(LogMilSimVisual, Warning,
				TEXT("Schluessel '%s' ist doppelt belegt ('%s' und '%s'); der erste gilt."),
				*Set->Key.ToString(), *(*Existing)->GetName(), *Set->GetName());
			continue;
		}
		Index.Add(Set->Key, Set);
	}

	Stats.Sets = Index.Num();
}

const UMilVisualSet* UMilVisualSubsystem::FindSet(const FGameplayTag& Key) const
{
	const TObjectPtr<UMilVisualSet>* Found = Index.Find(Key);
	return Found ? Found->Get() : nullptr;
}

UStaticMesh* UMilVisualSubsystem::GetPlaceholderMesh(EMilPlaceholderShape Shape)
{
	if (Shape == EMilPlaceholderShape::None)
	{
		return nullptr;
	}

	if (const TObjectPtr<UStaticMesh>* Cached = PlaceholderMeshes.Find(Shape))
	{
		if (*Cached)
		{
			return *Cached;
		}
	}

	const TCHAR* Path = PlaceholderPath(Shape);
	if (!Path)
	{
		return nullptr;
	}

	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
	if (!Mesh)
	{
		// Das kann nur passieren, wenn die Engine-Grundkoerper fehlen. Dann ist nichts zu retten,
		// aber es wird gemeldet statt verschwiegen.
		UE_LOG(LogMilSimVisual, Error, TEXT("Platzhalterkoerper '%s' laedt nicht."), Path);
		return nullptr;
	}

	PlaceholderMeshes.Add(Shape, Mesh);
	return Mesh;
}

UMaterialInterface* UMilVisualSubsystem::GetPlaceholderMaterial()
{
	if (PlaceholderMaterial)
	{
		return PlaceholderMaterial;
	}

	PlaceholderMaterial = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!PlaceholderMaterial)
	{
		UE_LOG(LogMilSimVisual, Error, TEXT("Platzhaltermaterial laedt nicht."));
	}
	return PlaceholderMaterial;
}

UStaticMesh* UMilVisualSubsystem::ResolveMesh(const FGameplayTag& Key, EMilRepresentationLevel Level)
{
	return Resolve(Key, Level).Mesh;
}

FMilVisualResult UMilVisualSubsystem::ApplyTo(UStaticMeshComponent* Component, const FGameplayTag& Key,
	EMilRepresentationLevel Level)
{
	const FMilVisualResult Result = Resolve(Key, Level);
	if (!Component)
	{
		return Result;
	}

	if (Result.Mesh)
	{
		Component->SetStaticMesh(Result.Mesh);
	}
	// Material NUR, wenn der Satz eines nennt. Wo heute keines gesetzt wird, bleibt das
	// Material des Meshes stehen - sonst wuerde GR-M2 das Bild aendern.
	if (Result.Material)
	{
		Component->SetMaterial(0, Result.Material);
	}
	return Result;
}

void UMilVisualSubsystem::ReportMissingOnce(const FGameplayTag& Key, EMilRepresentationLevel Level, const TCHAR* Reason)
{
	const FString Id = FString::Printf(TEXT("%s|%s"), *Key.ToString(), LevelName(Level));
	if (ReportedMissing.Contains(Id))
	{
		return;
	}
	ReportedMissing.Add(Id);

	UE_LOG(LogMilSimVisual, Warning, TEXT("Darstellung fehlt: Schluessel '%s', Stufe %s - %s. Es wird der Platzhalter gezeichnet."),
		*Key.ToString(), LevelName(Level), Reason);
}

FMilVisualResult UMilVisualSubsystem::Resolve(const FGameplayTag& Key, EMilRepresentationLevel Level)
{
	++Stats.Resolved;

	FMilVisualResult Out;

	if (Level == EMilRepresentationLevel::Hidden)
	{
		// Sehr fern: nichts zeichnen. Kein Platzhalter, keine Meldung, kein Laden.
		Out.bHidden = true;
		Out.bPlaceholder = false;
		return Out;
	}

	const UMilVisualSet* Set = FindSet(Key);
	if (!Set)
	{
		// Unbekannter Schluessel: grauer Quader, damit etwas zu sehen ist, und einmal melden.
		++Stats.UnknownKeys;
		++Stats.Placeholders;
		++Stats.Missing;
		Out.bMissing = true;
		Out.Shape = EMilPlaceholderShape::Cube;
		Out.Mesh = GetPlaceholderMesh(Out.Shape);
		Out.Material = GetPlaceholderMaterial();
		ReportMissingOnce(Key, Level, TEXT("kein Darstellungssatz im Katalog"));
		return Out;
	}

	Out.Set = Set;
	Out.PlaceholderSize = Set->PlaceholderSize;
	Out.PlaceholderColor = Set->PlaceholderColor;
	Out.Budget = Set->Budget;

	// Welche Plaetze sind wirklich besetzt UND ladbar? Erst hier wird geladen - ein Satz mit
	// leeren Eintraegen kostet nichts.
	bool PresentStorage[MilSim::Visual::NumSlots] = { false, false };
	UStaticMesh* Loaded[MilSim::Visual::NumSlots] = { nullptr, nullptr };
	for (int32 Slot = 0; Slot < MilSim::Visual::NumSlots; ++Slot)
	{
		if (!Set->Meshes.IsValidIndex(Slot) || Set->Meshes[Slot].IsNull())
		{
			continue;
		}
		Loaded[Slot] = Set->Meshes[Slot].LoadSynchronous();
		PresentStorage[Slot] = Loaded[Slot] != nullptr;
		if (!PresentStorage[Slot])
		{
			// Eingetragen, aber nicht ladbar: das ist immer ein Mangel, unabhaengig von
			// bContentExpected, weil hier jemand einen Inhalt gemeint hat.
			ReportMissingOnce(Key, Level, TEXT("eingetragener Inhalt laedt nicht"));
		}
	}

	const MilSim::Visual::FChoice Choice = MilSim::Visual::Choose(
		TConstArrayView<bool>(PresentStorage, MilSim::Visual::NumSlots), Level, Set->bContentExpected);

	if (Choice.MeshIndex != INDEX_NONE)
	{
		Out.Mesh = Loaded[Choice.MeshIndex];
		Out.bPlaceholder = false;
		if (Set->FactionMaterials.Num() > 0)
		{
			Out.Material = Set->FactionMaterials[0].LoadSynchronous();
		}
	}
	else
	{
		// Platzhalter nach der Form des Satzes. Material nur, wenn der Satz eines nennt -
		// sonst bleibt das Material des Meshes unberuehrt, damit GR-M2 das Bild nicht aendert.
		++Stats.Placeholders;
		Out.Shape = Set->PlaceholderShape;
		Out.Mesh = GetPlaceholderMesh(Out.Shape);
		if (!Set->PlaceholderMaterial.IsNull())
		{
			Out.Material = Set->PlaceholderMaterial.LoadSynchronous();
			if (!Out.Material)
			{
				ReportMissingOnce(Key, Level, TEXT("eingetragenes Platzhaltermaterial laedt nicht"));
			}
		}
	}

	if (Choice.bMissing)
	{
		++Stats.Missing;
		Out.bMissing = true;
		ReportMissingOnce(Key, Level, Choice.bPlaceholder
			? TEXT("Satz fuehrt Inhalte, aber keiner ist vorhanden")
			: TEXT("Stufe fehlt, es wird auf die andere Stufe ausgewichen"));
	}

	return Out;
}
