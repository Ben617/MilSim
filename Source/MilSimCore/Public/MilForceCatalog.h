#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MilForceCatalog.generated.h"

class UMilOrgTemplate;
class UMilNationDefinition;
struct FGameplayTag;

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

	// Reale Gliederungen (Block E Realdaten, E-M6): von Scripts/Python/import_real_data.py gefuellt (Spalte catalog
	// in Data/Real/organizations.csv). Getrennt von Entries, damit beide Skripte sich nicht ueberschreiben.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	TArray<TObjectPtr<const UMilOrgTemplate>> RealEntries;

	// Eintraege fuer eine Fraktion mit gewaehlter Nation: zuerst die realen Gliederungen dieser Nation, danach alle
	// generischen (wie oben) - eine Nation mit wenigen Modellen bleibt so voll spielbar. Ohne Nation wie oben.
	void GetEntriesFor(const FGameplayTag& Faction, const FGameplayTag& Nation, TArray<const UMilOrgTemplate*>& Out) const;

	// Alle Nationen (Asset-Typ MilNationDefinition), nach Anzeigename sortiert
	static void FindNations(TArray<const UMilNationDefinition*>& Out);
};
