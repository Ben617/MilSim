#include "MilForceCatalog.h"
#include "GameplayTagContainer.h"
#include "MilOrgTemplate.h"

void UMilForceCatalog::GetEntriesFor(const FGameplayTag& Faction, TArray<const UMilOrgTemplate*>& Out) const
{
	Out.Reset();
	// erst die eigenen und die neutralen Gliederungen, dann die der Gegenseite (alle sind waehlbar)
	for (const UMilOrgTemplate* Entry : Entries)
	{
		if (Entry && (!Entry->CatalogFaction.IsValid() || !Faction.IsValid() || Entry->CatalogFaction == Faction))
		{
			Out.Add(Entry);
		}
	}
	for (const UMilOrgTemplate* Entry : Entries)
	{
		if (Entry && Entry->CatalogFaction.IsValid() && Faction.IsValid() && Entry->CatalogFaction != Faction)
		{
			Out.Add(Entry);
		}
	}
}
