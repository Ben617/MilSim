#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilMedicalSubsystem.generated.h"

// Sanitaet (Kapitel A, A-M10), nur mit Szenario-Schalter AMilScenarioSettingsActor::bWounding: ein Teil der toedlichen Treffer verwundet
// schwer (kampfunfaehig); ohne Versorgung stirbt der Verwundete nach BleedOutSeconds. Sanitaeter laufen zu Verwundeten der eigenen Seite
// im Umkreis und stabilisieren sie (Kameraden daneben langsamer); Sanitaetsfahrzeuge nehmen Verwundete im Umkreis auf und bringen sie
// zum Verbandsplatz (eigenes Depot), wo sie nach RecoverSeconds wieder einsatzfaehig sind. Pruefung 1 Hz.
UCLASS()
class MILSIMGAME_API UMilMedicalSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

	void SimulateStep(float StepSeconds);

	// Verwundung im Szenario eingeschaltet?
	bool IsEnabled() const;
	// Toedlicher Treffer: wird der Soldat stattdessen schwer verwundet? (reproduzierbar je Einheit und Treffer)
	bool ShouldSurvive(FMilUnitId Unit);
	// Vom Einheitensystem: Soldat ist schwer verwundet (kampfunfaehig)
	void AddCasualty(FMilUnitId Unit);

	bool IsCasualty(FMilUnitId Unit) const { return Casualties.Contains(Unit); }
	// Kapitel AN: leistet gerade Erste Hilfe (Sanitaeter bzw. der erste Helfer am Verwundeten) - fuer die Darstellung
	bool IsTreating(FMilUnitId Unit) const { return Treating.Contains(Unit); }
	bool IsStabilized(FMilUnitId Unit) const { const FCasualty* C = Casualties.Find(Unit); return C && C->bStabilized; }
	bool IsEvacuated(FMilUnitId Unit) const { const FCasualty* C = Casualties.Find(Unit); return C && C->Vehicle.IsValid(); }
	int32 NumCasualties() const { return Casualties.Num(); }
	int32 NumRecovered() const { return Recovered; }
	int32 NumBledOut() const { return BledOut; }

private:
	struct FCasualty
	{
		float Bleed = 0.f;			// Sekunden ohne Versorgung
		float Treatment = 0.f;		// Fortschritt der Ersten Hilfe (Sekunden)
		bool bStabilized = false;
		FMilVehicleId Vehicle;		// im Sanitaetsfahrzeug
		int32 Depot = INDEX_NONE;	// am Verbandsplatz
		float Recover = 0.f;
	};
	void Evaluate();
	void FollowVehicles();
	TMap<FMilUnitId, FCasualty> Casualties;
	TMap<FMilUnitId, FMilUnitId> MedicTargets;	// Sanitaeter -> Verwundeter
	TSet<FMilUnitId> Treating;	// Kapitel AN: wer bei der letzten Auswertung Erste Hilfe geleistet hat (Darstellung)
	float Accumulator = 0.f;
	uint32 HitCounter = 0;
	int32 Recovered = 0;
	int32 BledOut = 0;
};
