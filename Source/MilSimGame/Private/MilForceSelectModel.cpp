#include "MilForceSelectModel.h"
#include "MilForceCatalog.h"
#include "MilOrgTemplate.h"
#include "MilRealData.h"
#include "MilSimSettings.h"
#include "UObject/Package.h"

namespace FS = MilSim::ForceSelect;

void FMilForceSelectModel::Rebuild(const FGameplayTag& Faction)
{
	Items.Reset();
	auto AddTemplate = [this](const UMilOrgTemplate* Template, bool bReal)
	{
		if (!Template)
		{
			return;
		}
		FItem& Item = Items.AddDefaulted_GetRef();
		Item.Template = FSoftObjectPath(Template).ToString();
		Item.ShortName = Template->ShortName;
		Item.Description = Template->Description.ToString();
		Item.Entry.Key = Item.Template;
		Item.Entry.Label = Template->DisplayName.ToString();
		Item.Entry.Nation = bReal ? Template->Real.Nation : FGameplayTag();
		Item.Entry.Branch = Template->Branch;
		Item.Entry.Echelon = Template->Echelon;
		Item.Entry.Service = FS::ServiceOf(*Template);
		Item.Strength = MilSim::Scenario::ComputeStrength(*Template);
		Item.Search = (Template->ShortName + TEXT(" ") + Item.Entry.Label + TEXT(" ") + Template->Branch.ToString()).ToLower();
	};
	if (const UMilForceCatalog* Catalog = GetDefault<UMilSimSettings>()->ForceCatalog.LoadSynchronous())
	{
		for (const UMilOrgTemplate* Template : Catalog->Entries)
		{
			AddTemplate(Template, false);
		}
		for (const UMilOrgTemplate* Template : Catalog->RealEntries)
		{
			AddTemplate(Template, true);
		}
	}
	for (const FString& Name : MilSim::Scenario::ListCustomForces())
	{
		FMilCustomForce Custom;
		if (!MilSim::Scenario::LoadCustomForce(Name, Custom) || (Custom.Faction.IsValid() && Faction.IsValid() && Custom.Faction != Faction))
		{
			continue;
		}
		const UMilOrgTemplate* Built = MilSim::Scenario::BuildCustomTemplate(Custom, GetTransientPackage());
		if (!Built)
		{
			continue;
		}
		FItem& Item = Items.AddDefaulted_GetRef();
		Item.Custom = Custom.Name;
		Item.ShortName = Custom.ShortName;
		Item.Description = TEXT("Eigene Zusammenstellung aus dem Baukasten");
		Item.Entry.Key = Custom.Name;
		Item.Entry.Label = TEXT("[Eigen] ") + Custom.Name;
		Item.Entry.Branch = Custom.Branch;
		Item.Entry.Echelon = Custom.Echelon;
		Item.Entry.Service = FS::ServiceOf(*Built);
		Item.Entry.bCustom = true;
		Item.Strength = MilSim::Scenario::ComputeStrength(*Built);
		Item.Search = (Custom.ShortName + TEXT(" ") + Custom.Name + TEXT(" eigen")).ToLower();
	}
	EntriesCache.Reset();
	for (const FItem& Item : Items)
	{
		EntriesCache.Add(Item.Entry);
	}
	SetNation(Nation);	// Stufen darunter pruefen
}

void FMilForceSelectModel::Nations(TArray<TPair<FGameplayTag, FString>>& Out)
{
	Out.Reset();
	Out.Add({ FGameplayTag(), TEXT("Benutzerdefiniert") });
	TArray<const UMilNationDefinition*> Found;
	UMilForceCatalog::FindNations(Found);
	for (const UMilNationDefinition* Definition : Found)
	{
		Out.Add({ Definition->Nation, Definition->DisplayName.ToString() });
	}
}

TArray<FGameplayTag> FMilForceSelectModel::DisabledEchelons()
{
	return { FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Division"), false) };
}

void FMilForceSelectModel::SetNation(const FGameplayTag& InNation)
{
	Nation = InNation;
	TArray<FGameplayTag> Services;
	GetServices(Services);
	SetService(Services.Contains(Service) ? Service : Services.IsEmpty() ? FGameplayTag() : Services[0]);
}

void FMilForceSelectModel::SetService(const FGameplayTag& InService)
{
	Service = InService;
	TArray<const FS::FBranchRow*> Rows;
	GetBranches(Rows);
	const bool bKeep = Rows.ContainsByPredicate([this](const FS::FBranchRow* Row) { return Row->Branch == Branch; });
	SetBranch(bKeep ? Branch : Rows.IsEmpty() ? FGameplayTag() : Rows[0]->Branch);
}

void FMilForceSelectModel::SetBranch(const FGameplayTag& InBranch)
{
	Branch = InBranch;
	TArray<FS::FEchelonChoice> Choices;
	GetEchelons(Choices);
	const FS::FEchelonChoice* Keep = Choices.FindByPredicate([this](const FS::FEchelonChoice& C) { return C.Echelon == Echelon && C.State == FS::EEchelonState::Available; });
	const FS::FEchelonChoice* First = Choices.FindByPredicate([](const FS::FEchelonChoice& C) { return C.State == FS::EEchelonState::Available; });
	Echelon = Keep ? Keep->Echelon : First ? First->Echelon : FGameplayTag();
}

void FMilForceSelectModel::SetEchelon(const FGameplayTag& InEchelon)
{
	Echelon = InEchelon;
}

void FMilForceSelectModel::GetServices(TArray<FGameplayTag>& Out) const
{
	MilSim::ForceSelect::Services(FS::GetBranchTable(), Nation, Out);
}

void FMilForceSelectModel::GetBranches(TArray<const FS::FBranchRow*>& Out) const
{
	MilSim::ForceSelect::Branches(FS::GetBranchTable(), Nation, Service, Out);
}

void FMilForceSelectModel::GetEchelons(TArray<FS::FEchelonChoice>& Out) const
{
	MilSim::ForceSelect::Echelons(FS::GetBranchTable(), Nation, Branch, EntriesCache, DisabledEchelons(), Out);
}

void FMilForceSelectModel::GetVisible(TArray<int32>& Out) const
{
	if (!Search.IsEmpty())
	{
		Out.Reset();
		for (int32 k = 0; k < Items.Num(); ++k)
		{
			if (FS::MatchesNation(Items[k].Entry, Nation) && Items[k].Search.Contains(Search))
			{
				Out.Add(k);
			}
		}
		return;
	}
	FS::EntriesFor(Nation, Branch, Echelon, EntriesCache, Out);
}

void FMilForceSelectModel::Add(FMilScenarioSide& Side, int32 ItemIndex) const
{
	if (!Items.IsValidIndex(ItemIndex))
	{
		return;
	}
	const FItem& Item = Items[ItemIndex];
	for (FMilScenarioForce& Force : Side.Forces)
	{
		if (Force.Template == Item.Template && Force.CustomForce == Item.Custom)
		{
			Force.Count = FMath::Min(Force.Count + 1, 20);
			return;
		}
	}
	FMilScenarioForce& Force = Side.Forces.AddDefaulted_GetRef();
	Force.Template = Item.Template;
	Force.CustomForce = Item.Custom;
	Side.Nation = Nation;	// Katalog-Reihenfolge (E-M6) folgt dem gewaehlten Staat
}

const FMilForceSelectModel::FItem* FMilForceSelectModel::FindItem(const FMilScenarioForce& Force) const
{
	return Items.FindByPredicate([&Force](const FItem& Item)
	{
		return !Force.CustomForce.IsEmpty() ? Item.Custom == Force.CustomForce : Item.Custom.IsEmpty() && Item.Template == Force.Template;
	});
}

FGameplayTag FMilForceSelectModel::WindowOf(const FMilScenarioForce& Force) const
{
	const FItem* Item = FindItem(Force);
	return Item && Item->Entry.Service.IsValid() ? Item->Entry.Service : FS::AllServices()[0];
}

float FMilForceSelectModel::PointsOf(const FMilScenarioForce& Force) const
{
	const FItem* Item = FindItem(Force);
	return Item ? Item->Strength.Points * FMath::Max(1, Force.Count) : 0.f;
}

float FMilForceSelectModel::FortificationForcePoints(int32 FortificationPoints)
{
	return FMath::Max(0, FortificationPoints) / FMath::Max(0.1f, GetDefault<UMilSimSettings>()->FortificationPointsPerForcePoint);
}

float FMilForceSelectModel::SidePoints(const FMilScenarioSide& Side) const
{
	float Points = 0.f;
	for (const FMilScenarioForce& Force : Side.Forces)
	{
		Points += PointsOf(Force);
	}
	return Points + FortificationForcePoints(Side.FortificationPoints);
}
