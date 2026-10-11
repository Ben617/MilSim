#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MilSimEditorLibrary.generated.h"

// Aus Python aufrufbar: unreal.MilSimEditorLibrary.<funktion>(...)
UCLASS()
class MILSIMEDITOR_API UMilSimEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Legt in der aktuellen Editor-Welt ein NavMeshBoundsVolume mit Quader-Brush an.
	// Size = Kantenlaengen in cm. Liefert den Actor oder nullptr.
	UFUNCTION(BlueprintCallable, Category = "MilSim|Editor")
	static AActor* CreateNavMeshBoundsVolume(FVector Center, FVector Size);

	// Baut die Navigationsdaten der aktuellen Editor-Welt synchron (RecastNavMesh-Actor wird mit der Karte
	// gespeichert). Liefert false, wenn die Welt kein Navigationssystem hat.
	UFUNCTION(BlueprintCallable, Category = "MilSim|Editor")
	static bool BuildNavigation();
};
