#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilIds.h"
#include "GameplayTagContainer.h"
#include "MilUnitRepresentationActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
struct FMilUnitStats;

// Reine Darstellung einer Einheit. PLATZHALTER: Zylinder in Fraktionsfarbe - seit GR-M2 aus dem
// Darstellungssatz MilSim.Visual.Soldier ueber UMilVisualSubsystem, nicht mehr fest geladen.
// Kein Tick, keine Spiellogik; Transform wird gebuendelt vom UMilRepresentationSubsystem gesetzt.
UCLASS()
class MILSIMGAME_API AMilUnitRepresentationActor : public AActor
{
	GENERATED_BODY()

public:
	AMilUnitRepresentationActor();

	void InitializeRepresentation(FMilUnitId InUnitId, const FMilUnitStats& Stats, const FLinearColor& Color);

	// PLATZHALTER: kampfunfaehig = liegend und abgedunkelt, gefallen = liegend und grau
	void SetCondition(const FGameplayTag& Condition);

	// PLATZHALTER: Koerperhoehe nach Haltung; liegend (bLying) = gekippter Zylinder in Fraktionsfarbe
	void SetPosture(const FGameplayTag& Posture, float Height, bool bLying);
	const FGameplayTag& GetShownPosture() const { return ShownPosture; }

	FMilUnitId GetUnitId() const { return UnitId; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TObjectPtr<UStaticMeshComponent> Body;

	// Hoehe des Platzhalterkoerpers in cm
	UPROPERTY(EditDefaultsOnly, Category = "MilSim")
	float BodyHeight = 180.f;

	UPROPERTY(VisibleInstanceOnly, Category = "MilSim")
	FMilUnitId UnitId;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	FLinearColor BaseColor = FLinearColor::White;
	FGameplayTag ShownPosture;
	FGameplayTag ShownCondition;
	float StandingRadius = 40.f;
	void UpdateBodyShape(float Height, bool bLying);
};
