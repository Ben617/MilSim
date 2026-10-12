#include "MilExperienceSubsystem.h"
#include "Engine/World.h"
#include "MilExperience.h"
#include "MilWeaponCycle.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLODSubsystem.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"

bool UMilExperienceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilExperienceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
}

void UMilExperienceSubsystem::SimulateStep(float StepSeconds)
{
	const UMilExperienceDefinition* Definition = UnitSubsystem->GetExperienceDefinition();
	if (!Definition)
	{
		return;
	}
	Accumulator += StepSeconds;
	if (Accumulator < UpdateSeconds)
	{
		return;
	}
	const float Elapsed = Accumulator;
	Accumulator = 0.f;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilExperienceGain& Gain = Definition->Gain;

	// Unter Beschuss: Punkte je Sekunde
	if (Gain.PerSecondUnderFire > 0.f)
	{
		TArray<FMilUnitId> UnderFire;
		for (int32 i = 0; i < Store.Num(); ++i)
		{
			if (Store.GetMorale()[i].Suppression >= Gain.UnderFireSuppression && MilSim::Health::CanAct(Store.GetHealth()[i]))
			{
				UnderFire.Add(Store.GetIdentities()[i].Id);
			}
		}
		for (const FMilUnitId Unit : UnderFire)
		{
			UnitSubsystem->AddExperience(Unit, Gain.PerSecondUnderFire * Elapsed);
		}
	}

	// Ueberstandene Gefechte je oberstem Verband
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	for (const FMilOrgId Root : Model.GetRootOrgs())
	{
		FEngagement& Engagement = Engagements.FindOrAdd(Root);
		if (SimLODSubsystem->IsRootInContact(Root))
		{
			Engagement.ContactSeconds += Elapsed;
			Engagement.QuietSeconds = 0.f;
			continue;
		}
		if (Engagement.ContactSeconds <= 0.f)
		{
			continue;
		}
		Engagement.QuietSeconds += Elapsed;
		if (Engagement.QuietSeconds < EngagementEndSeconds)
		{
			continue;
		}
		if (Engagement.ContactSeconds >= MinEngagementSeconds && Gain.PerEngagement > 0.f)
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Root, Units);
			int32 Survivors = 0;
			for (const FMilUnitId Unit : Units)
			{
				if (Store.CanAct(Unit))
				{
					++Survivors;
					UnitSubsystem->AddExperience(Unit, Gain.PerEngagement);
				}
			}
			++EngagementsCompleted;
			UE_LOG(LogMilSim, Log, TEXT("Gefecht ueberstanden: %s (%.0f s Kontakt, %d Soldaten erhalten Erfahrung)"),
				*OrganizationSubsystem->GetOrgPath(Root), Engagement.ContactSeconds, Survivors);
		}
		Engagement = FEngagement();
	}
}
