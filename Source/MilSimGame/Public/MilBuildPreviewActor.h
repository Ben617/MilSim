#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilBuildPreviewActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMilStructureDefinition;

// Bauvorschau (Z-M1, PLATZHALTER): flacher Quader im Grundriss des Bauwerks, gruen = gueltig, rot = ungueltig. Nur Darstellung,
// der PlayerController setzt Ort, Ausrichtung und Farbe.
UCLASS()
class MILSIMGAME_API AMilBuildPreviewActor : public AActor
{
	GENERATED_BODY()

public:
	AMilBuildPreviewActor();

	void ShowAt(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, bool bValid);
	void HidePreview();

private:
	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
};
