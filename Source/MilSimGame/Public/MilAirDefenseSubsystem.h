#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilAirDefenseSubsystem.generated.h"

// Drohnenabwehr (Kapitel A, A-M12): Der zweite Weg neben der Waffe ist das Stoergeraet. Ein Trupp mit der Faehigkeit
// MilSim.Ability.DroneJammer schaltet es ein und trennt im Umkreis die Funkverbindung gegnerischer Drohnen zu ihren
// Bedienern (Kapitel C, C-M5: ohne Verbindung kehrt die Drohne um). Das Geraet wirkt unterschiedslos im Umkreis und
// verraet sich durch seine Abstrahlung (wie ein Radar), deshalb laeuft es nicht dauernd, sondern auf Befehl.

struct FMilJammer
{
	FMilUnitId Operator;			// Bediener am Boden
	FGameplayTag Faction;
	float Range = 0.f;				// Wirkradius
	float SecondsLeft = 0.f;		// Restlaufzeit; <= 0 mit bTimed == false heisst "bis zum Ausschalten"
	bool bTimed = false;
};

UCLASS()
class MILSIMGAME_API UMilAirDefenseSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	void SimulateStep(float StepSeconds);

	// Stoergeraet einschalten; Seconds > 0 begrenzt die Laufzeit, 0 laeuft bis DeactivateJammer
	bool ActivateJammer(FMilUnitId Operator, float Seconds = 0.f, float Range = DefaultJammerRange, FString* OutReason = nullptr);
	void DeactivateJammer(FMilUnitId Operator);

	// Steht der Ort unter Stoerung durch einen Gegner dieser Fraktion?
	bool IsJammed(const FGameplayTag& Faction, const FVector& Location) const;

	int32 NumJammers() const { return Jammers.Num(); }
	int32 NumLinksBroken() const { return LinksBroken; }
	void NotifyLinkBroken() { ++LinksBroken; }
	TConstArrayView<FMilJammer> GetJammers() const { return Jammers; }

	static constexpr float DefaultJammerRange = 150000.f;	// 1,5 km Truppstoerer

private:
	TArray<FMilJammer> Jammers;
	int32 LinksBroken = 0;
};
