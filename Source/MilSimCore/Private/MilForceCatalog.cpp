#include "MilForceCatalog.h"
#include "GameplayTagContainer.h"
#include "MilOrgTemplate.h"
#include "MilRealData.h"
#include "Engine/AssetManager.h"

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

void UMilForceCatalog::GetEntriesFor(const FGameplayTag& Faction, const FGameplayTag& Nation, TArray<const UMilOrgTemplate*>& Out) const
{
	TArray<const UMilOrgTemplate*> Generic;
	GetEntriesFor(Faction, Generic);
	Out.Reset();
	if (Nation.IsValid())
	{
		for (const UMilOrgTemplate* Entry : RealEntries)
		{
			if (Entry && Entry->Real.Nation == Nation)
			{
				Out.Add(Entry);
			}
		}
	}
	Out.Append(Generic);
}

void UMilForceCatalog::FindNations(TArray<const UMilNationDefinition*>& Out)
{
	Out.Reset();
	if (!UAssetManager::IsInitialized())
	{
		return;
	}
	TArray<FPrimaryAssetId> Ids;
	UAssetManager::Get().GetPrimaryAssetIdList(UMilNationDefinition::PrimaryAssetType, Ids);
	for (const FPrimaryAssetId& Id : Ids)
	{
		const FSoftObjectPath Path = UAssetManager::Get().GetPrimaryAssetPath(Id);
		if (const UMilNationDefinition* Nation = Cast<UMilNationDefinition>(Path.TryLoad()))
		{
			Out.Add(Nation);
		}
	}
	Out.Sort([](const UMilNationDefinition& A, const UMilNationDefinition& B) { return A.DisplayName.ToString() < B.DisplayName.ToString(); });
}
