#include "MilForceCatalog.h"
#include "GameplayTagContainer.h"
#include "MilOrgTemplate.h"

void UMilForceCatalog::GetEntriesFor(const FGameplayTag& Faction, TArray<const UMilOrgTemplate*>& Out) const
{
	Out.Reset();
	for (const UMilOrgTemplate* Entry : Entries)
	{
		if (Entry && (!Entry->CatalogFaction.IsValid() || !Faction.IsValid() || Entry->CatalogFaction == Faction))
		{
			Out.Add(Entry);
		}
	}
}
