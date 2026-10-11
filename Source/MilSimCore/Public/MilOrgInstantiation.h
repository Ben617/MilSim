#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"

class UMilOrgTemplate;
class UMilVehicleDefinition;
class UMilUnitDefinition;
struct FMilOrganizationModel;

namespace MilSim
{
	// Erzeugt die Simulationseinheit fuer einen Template-Slot und liefert ihre ID.
	// Wird vom Aufrufer bereitgestellt (z. B. Einheiten-Subsystem in M2, ID-Zaehler in Tests).
	using FCreateUnitFunc = TFunctionRef<FMilUnitId(const UMilUnitDefinition& Definition, const FGameplayTag& Role, FMilOrgId Org)>;
	// Erzeugt ein Fahrzeug fuer einen Fahrzeug-Slot (P5-M2)
	using FCreateVehicleFunc = TFunctionRef<FMilVehicleId(const UMilVehicleDefinition& Definition, FMilOrgId Org)>;

	struct FOrgInstantiationParams
	{
		FMilOrgId Parent;
		FGameplayTag Faction;
		// Schutz gegen zyklische Templates
		int32 MaxDepth = 16;
	};

	// Anzahl der Einheiten, die ein Template insgesamt erzeugt (z. B. fuer die Aufstellung vorab)
	MILSIMCORE_API int32 CountTemplateUnits(const UMilOrgTemplate& Template, int32 MaxDepth = 16);

	// Legt die Organisation samt Unterverbaenden rekursiv im Modell an und ordnet Einheiten zu.
	// Liefert die Wurzel-ID oder eine ungueltige ID bei Fehlern (Log in LogMilSimOrg).
	MILSIMCORE_API FMilOrgId InstantiateOrgTemplate(
		const UMilOrgTemplate& Template,
		FMilOrganizationModel& Model,
		const FOrgInstantiationParams& Params,
		FCreateUnitFunc CreateUnit);

	// Wie oben, zusaetzlich mit Fahrzeugen der Templates (werden der jeweiligen Organisation zugeordnet)
	MILSIMCORE_API FMilOrgId InstantiateOrgTemplate(
		const UMilOrgTemplate& Template,
		FMilOrganizationModel& Model,
		const FOrgInstantiationParams& Params,
		FCreateUnitFunc CreateUnit,
		FCreateVehicleFunc CreateVehicle);
}
