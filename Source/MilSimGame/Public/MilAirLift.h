#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilSupply.h"
#include "MilAirLift.generated.h"

// Lufttransport (Kapitel C, C-M7): Aussenlast am Haken, Fallschirmabsprung und Versorgungsabwurf.
// Die Last haengt unter dem Hubschrauber (langsamer), Springer verteilen sich mit Streuung am Boden,
// abgeworfenes Gut landet als Depot.

// Last am Haken eines Hubschraubers
struct FMilSlingLoad
{
	FMilVehicleId Carrier;		// tragender Hubschrauber
	FMilVehicleId Load;			// angehaengtes Fahrzeug
	float SpeedFactor = 0.6f;	// so viel langsamer fliegt der Traeger
};

UCLASS()
class MILSIMGAME_API UMilAirLiftSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	void SimulateStep(float StepSeconds);

	// Aussenlast anhaengen bzw. absetzen; false mit Grund, wenn es nicht geht
	bool Hook(FMilVehicleId Carrier, FMilVehicleId Load, FString* OutReason = nullptr);
	bool Release(FMilVehicleId Carrier, FString* OutReason = nullptr);
	const FMilSlingLoad* FindLoad(FMilVehicleId Carrier) const;
	bool IsHooked(FMilVehicleId Load) const;
	int32 NumSlingLoads() const { return SlingLoads.Num(); }
	// Geschwindigkeitsfaktor des Traegers (1 = ohne Last)
	float GetSpeedFactor(FMilVehicleId Carrier) const;

	// Fallschirmabsprung: die Insassen springen ueber dem Ort ab und sammeln sich mit Streuung am Boden
	int32 DropParatroopers(FMilVehicleId Aircraft, const FVector& DropZone, FString* OutReason = nullptr);
	// Versorgungsabwurf: Gut landet als Depot am Ort
	int32 DropSupplies(FMilVehicleId Aircraft, const FVector& DropZone, const FGameplayTag& Faction, TConstArrayView<FMilInventoryItem> Supplies,
		FString* OutReason = nullptr);

	// Streuung der Springer am Boden (Radius)
	static constexpr float ParachuteScatter = 4000.f;
	// Mindesthoehe fuer einen Absprung
	static constexpr float MinDropAltitude = 5000.f;
	// Mindesthoehe fuer das Absetzen einer Aussenlast (darueber wird die Last fallen gelassen)
	static constexpr float MaxReleaseAltitude = 1500.f;

private:
	TArray<FMilSlingLoad> SlingLoads;
};
