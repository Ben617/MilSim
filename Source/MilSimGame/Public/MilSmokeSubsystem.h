#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilSmoke.h"
#include "MilSmokeSubsystem.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

// Darstellung einer Nebelwolke (Z-M2, PLATZHALTER): einige halbtransparente graue Kugeln
UCLASS()
class MILSIMGAME_API AMilSmokeActor : public AActor
{
	GENERATED_BODY()

public:
	AMilSmokeActor();
	void UpdateCloud(const MilSim::Smoke::FCloud& Cloud);

private:
	UPROPERTY(VisibleAnywhere, Category = "Smoke")
	TArray<TObjectPtr<UStaticMeshComponent>> Puffs;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
};

// Rauch als Sichtsperre (Z-M2): Nebelwolken wachsen, treiben mit dem Szenario-Wind und loesen sich auf.
// Sichtlinien (Zielsuche, Wahrnehmung) fragen BlocksSight vor dem Welt-Strahl ab (billige 2D-Kreispruefung).
UCLASS()
class MILSIMGAME_API UMilSmokeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	void SimulateStep(float StepSeconds);

	// Neue Wolke am Boden; liefert ihre Id
	int32 AddCloud(const FVector& Location, float MaxRadius);

	bool BlocksSight(const FVector& From, const FVector& To) const;

	TConstArrayView<MilSim::Smoke::FCloud> GetClouds() const { return Clouds; }
	FVector GetWindVelocity() const;

private:
	TArray<MilSim::Smoke::FCloud> Clouds;
	UPROPERTY(Transient)
	TArray<TObjectPtr<AMilSmokeActor>> Actors;
	int32 NextId = 1;
	int32 StepCounter = 0;
	static constexpr int32 VisualUpdateSteps = 4;
};
