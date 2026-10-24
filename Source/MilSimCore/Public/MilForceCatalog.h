#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MilForceCatalog.generated.h"

class UMilOrgTemplate;

// Kraeftekatalog (Kapitel I, I-M5): die im Menue waehlbaren Gliederungen, nach Gattung und Ebene sortiert. Erzeugt von
// Scripts/Python/create_organizations_content.py aus den Templates mit bCatalog (Kurzname, Gattung, Beschreibung stehen am Template).
UCLASS(BlueprintType)
class MILSIMCORE_API UMilForceCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	TArray<TObjectPtr<const UMilOrgTemplate>> Entries;

	// Eintraege fuer eine Fraktion: **alle** Gliederungen stehen beiden Seiten offen (Wunsch des Benutzers,
	// 2026-10-24). Die eigene bzw. neutrale Seite kommt zuerst, danach die der Gegenseite - `CatalogFaction` ist
	// also nur noch Reihenfolge und Hinweis im Menue, kein Filter.
	void GetEntriesFor(const struct FGameplayTag& Faction, TArray<const UMilOrgTemplate*>& Out) const;
};
