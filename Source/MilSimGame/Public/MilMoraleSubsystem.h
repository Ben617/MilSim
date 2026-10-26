#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilMoraleSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilOrganizationSubsystem;
class UMilCommandSubsystem;

// Moral, Unterdrueckung, Einsatzbereitschaft (P4-M6). Im festen Takt nach dem Kampf: Unterdrueckung abbauen, Moral
// erholen, Schwellen umsetzen (hinwerfen/aufstehen, abbrechen). Moralverlust bei Ausfaellen im Umkreis des eigenen
// Verbandes und bei Fuehrerausfall. Beinahetreffer meldet das Kampfsystem (Core: MilSim::Morale::ApplyNearMiss).
// Wirkungen auf Streuung (Kampf) und Tempo (Bewegung/Formation) lesen die Systeme direkt aus dem Fragment.
UCLASS()
class MILSIMGAME_API UMilMoraleSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void SimulateStep(float StepSeconds);
	// Aufgeben ohne Ausweg (N-M6): gebrochen, mindestens SurrenderEnemies Gegner naeher als SurrenderEnemyRadius, kein Kamerad
	// naeher als SurrenderFriendRadius -> ergibt sich (Pruefung je Sekunde)
	// Ab dieser Unterdrueckung geht ein stehender Soldat in die Knie (UT-M4); hinwerfen kommt spaeter
	// (FMilMoraleParams::ProneSuppression)
	static constexpr float KneelSuppression = 0.12f;
	static constexpr float SurrenderEnemyRadius = 1500.f;
	static constexpr float SurrenderFriendRadius = 3000.f;
	static constexpr int32 SurrenderEnemies = 2;
	int32 NumSurrendered() const { return Surrendered; }

	// Einsatzbereitschaft eines Verbandes 0..1 (Staerke, Munition, mittlere Moral)
	float ComputeReadiness(FMilOrgId Org) const;

	// Zaehler fuer Anzeige/Tests (seit Spielstart)
	int32 NumWentProne = 0;
	int32 NumBroke = 0;

private:
	void HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After);
	void HandleCommanderLost(FMilOrgId Org, FMilUnitId Lost, FMilUnitId Successor);
	FMilOrgId RootOf(FMilOrgId Org) const;

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilCoverSubsystem> CoverSubsystem;	// UT-M4: wer zur Deckung laeuft, kniet nicht
	UPROPERTY(Transient) TObjectPtr<UMilCommandSubsystem> CommandSubsystem;
	void CheckSurrender();
	float SurrenderAccumulator = 0.f;
	int32 Surrendered = 0;
};
