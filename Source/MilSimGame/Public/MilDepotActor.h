#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MilSupply.h"
#include "MilDepotActor.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

// Versorgungsdepot im Szenario (P6-M2, PLATZHALTER-Darstellung: Kistenstapel als Wuerfel, Beschriftung). Meldet sich beim
// Logistiksystem an; Bestand, Fraktion und Ladebereich leben dort (Simulationsdaten), der Actor zeigt sie nur an.
UCLASS()
class MILSIMGAME_API AMilDepotActor : public AActor
{
	GENERATED_BODY()

public:
	AMilDepotActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Depot")
	FString DepotName = TEXT("Depot");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Depot", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	// Ladebereich (Radius)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Depot", meta = (ClampMin = "100", Units = "Centimeters"))
	float Radius = 3000.f;

	// 0 = unbegrenzt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Depot", meta = (ClampMin = "0", Units = "Kilograms"))
	float CapacityKg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Depot")
	TArray<FMilInventoryItem> StartStock;

	int32 GetDepotIndex() const { return DepotIndex; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Depot")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Depot")
	TObjectPtr<UTextRenderComponent> Label;

	void OnCaptured(int32 Depot, const FGameplayTag& OldFaction, const FGameplayTag& NewFaction);
	void UpdateLabel();

	int32 DepotIndex = INDEX_NONE;
};
