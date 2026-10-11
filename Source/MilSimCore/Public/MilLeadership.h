#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"

struct FMilOrganizationModel;

// Fuehrung (P4-M2): Befehlshaber-Nachfolge im Organisationsmodell. Rein, deterministisch, testbar.
namespace MilSim::Leadership
{
	using FUnitPredicate = TFunctionRef<bool(FMilUnitId)>;
	using FRoleOf = TFunctionRef<FGameplayTag(FMilUnitId)>;

	// Nachfolger fuer den Befehlshaber eines Verbandes:
	// 1. handlungsfaehige direkte Einheit mit der besten Rolle laut RolePriority (fruehere Eintraege zuerst; Rollen
	//    ausserhalb der Liste danach), bei Gleichstand in Einheitenreihenfolge des Verbandes;
	// 2. sonst der (ggf. selbst nachgefolgte) Befehlshaber des ersten nicht selbststaendigen Unterverbandes mit
	//    handlungsfaehigem Fuehrer, danach selbststaendige Unterverbaende;
	// Ungueltige ID, wenn niemand im Teilbaum handlungsfaehig ist.
	MILSIMCORE_API FMilUnitId SelectSuccessor(const FMilOrganizationModel& Model, FMilOrgId Org, FUnitPredicate CanAct,
		FRoleOf RoleOf, TConstArrayView<FGameplayTag> RolePriority);

	// Verbaende, deren Befehlshaber Unit ist, tiefste zuerst (Reihenfolge fuer die Nachfolge: Unterverbaende vor
	// Vorgesetzten, damit ein Vorgesetzter den bereits nachgefolgten Unterfuehrer uebernehmen kann)
	MILSIMCORE_API void FindOrgsCommandedBy(const FMilOrganizationModel& Model, FMilUnitId Unit, TArray<FMilOrgId>& OutOrgs);
}
