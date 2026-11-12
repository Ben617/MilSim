#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MilModelCheck.h"
#include "MilModelEditorLibrary.generated.h"

class UMaterialInterface;
class UStaticMesh;

// Werkzeugkette Fahrzeugmodelle (FM-2), Editor-Teil: Grundkoerper als Static Mesh anlegen und beliebige Static
// Meshes (Grundkoerper wie Handmodelle aus Blender) fuer die Einlese-Pruefung vermessen. Gerechnet und geprueft
// wird in MilSim::BaseBody / MilSim::ModelCheck (Kern, getestet); hier nur der Weg zum und vom Asset.
// Aufrufer: Scripts/Python/import_vehicle_models.py.
UCLASS()
class MILSIMEDITOR_API UMilModelEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Grundkoerper bauen und als Static Mesh unter PackagePath speichern (ein vorhandenes Asset wird ersetzt):
	// Nanite an, ein Werkstoffplatz "Body" mit Material, Sockets aus dem Grundkoerper. nullptr bei Fehler.
	UFUNCTION(BlueprintCallable, Category = "MilSim|Modelle")
	static UStaticMesh* BuildBaseBodyAsset(const FMilBaseBodySpec& Spec, const FString& PackagePath, UMaterialInterface* Material);

	// Ein Static Mesh vermessen: Grenzen, Sockets, Dreiecke, Werkstoffplaetze, Nanite, Texeldichte (UV-Kanal 0,
	// Bezugstextur 1024). bLicensed gibt der Aufrufer (Lizenzregister bzw. eigene Erzeugung).
	UFUNCTION(BlueprintCallable, Category = "MilSim|Modelle")
	static FMilModelMeasure InspectStaticMesh(UStaticMesh* Mesh, bool bLicensed);

	// Pruefung mit den Vorgaben aus docs/CONCEPT_MODELS.md §3.4 (FMilModelLimits mit Standardwerten)
	UFUNCTION(BlueprintCallable, Category = "MilSim|Modelle")
	static FMilModelCheckResult CheckModel(const FMilModelMeasure& Measure, const FMilBaseBodySpec& Spec);

	// Fuer den Bericht: Pruefung bestanden?
	UFUNCTION(BlueprintPure, Category = "MilSim|Modelle")
	static bool Passed(const FMilModelCheckResult& Result) { return Result.Passed(); }
};
