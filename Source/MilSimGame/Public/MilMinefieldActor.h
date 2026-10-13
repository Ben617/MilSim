#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MilMinefieldActor.generated.h"

// Panzerminenfeld im Szenario (ENG-M5): nur Anker, im Spiel unsichtbar (bekannte Felder zeigt die Minimap der wissenden Seite).
UCLASS()
class MILSIMGAME_API AMilMinefieldActor : public AActor
{
	GENERATED_BODY()

public:
	AMilMinefieldActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minefield", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minefield")
	FVector2D HalfExtent = FVector2D(1000.f, 1500.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minefield", meta = (ClampMin = "0", ClampMax = "1"))
	float DensityPerMeter = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minefield", meta = (ClampMin = "1"))
	int32 Mines = 20;

	int32 GetMinefieldIndex() const { return MinefieldIndex; }

protected:
	virtual void BeginPlay() override;

private:
	int32 MinefieldIndex = INDEX_NONE;
};
