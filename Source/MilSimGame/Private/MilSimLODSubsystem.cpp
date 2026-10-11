#include "MilSimLODSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

bool UMilSimLODSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilSimLODSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
}

bool UMilSimLODSubsystem::IsDue(int32 UnitIndex) const
{
	return !Keys.IsValidIndex(UnitIndex) || MilSim::SimLOD::IsDue(GetLevel(UnitIndex), Keys[UnitIndex], StepIndex, Params);
}

void UMilSimLODSubsystem::RebuildMembership()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	RootScratch = Model.GetRootOrgs();
	RootUnitIndices.SetNum(RootScratch.Num());
	for (int32 r = 0; r < RootScratch.Num(); ++r)
	{
		UnitScratch.Reset();
		Model.CollectUnitsRecursive(RootScratch[r], UnitScratch);
		TArray<int32>& Indices = RootUnitIndices[r];
		Indices.Reset();
		for (const FMilUnitId Unit : UnitScratch)
		{
			const int32 Index = Store.IndexOf(Unit);
			if (Index != INDEX_NONE)
			{
				Indices.Add(Index);
			}
		}
	}
	CachedUnitCount = Store.Num();
	MembershipBuiltStep = StepIndex;
}

void UMilSimLODSubsystem::UpdateStep(int64 InStepIndex)
{
	StepIndex = InStepIndex;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const int32 Num = Store.Num();
	if (StepIndex % UpdateInterval != 0 && Num == Levels.Num() && Num == CachedUnitCount && StepIndex > MembershipBuiltStep)
	{
		return; // Stufen des letzten vollstaendigen Schritts gelten weiter
	}

	// Standard: High (z. B. Einheiten ohne Verband), Abstand 0 (= Gegner nah, nichts wird eingespart)
	Levels.Init(EMilSimLOD::High, Num);
	EnemyDistances.Init(0.f, Num);
	Keys.SetNumUninitialized(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		Keys[i] = GetTypeHash(Store.GetIdentities()[i].Id);
	}

	// Mitgliedschaft periodisch bzw. bei geaenderter Einheitenzahl neu sammeln (Indizes verschieben sich nur beim
	// Entfernen; Umhaengen zwischen obersten Verbaenden wird spaetestens nach MembershipRefreshInterval erfasst)
	if (Num != CachedUnitCount || Model.GetRootOrgs().Num() != RootScratch.Num() || StepIndex - MembershipBuiltStep >= MembershipRefreshInterval
		|| StepIndex < MembershipBuiltStep)
	{
		RebuildMembership();
	}

	// Relevanz je oberstem Verband: Mittelpunkt/Radius der handlungsfaehigen Soldaten, Fraktion, Kontakt
	InputScratch.SetNum(RootScratch.Num());
	for (int32 r = 0; r < RootScratch.Num(); ++r)
	{
		const TArray<int32>& Indices = RootUnitIndices[r];
		FMilOrgRelevanceInput& Input = InputScratch[r];
		Input = FMilOrgRelevanceInput();
		FVector2D Sum = FVector2D::ZeroVector;
		int32 Active = 0;
		for (const int32 Index : Indices)
		{
			if (!MilSim::Health::CanAct(Store.GetHealth()[Index]))
			{
				continue;
			}
			Sum += FVector2D(Store.GetTransforms()[Index].Location);
			Input.Faction = Store.GetIdentities()[Index].Faction;
			Input.bContact |= Store.GetCombat()[Index].Target.IsValid();
			++Active;
		}
		Input.bValid = Active > 0;
		if (Active > 0)
		{
			Input.Center = Sum / Active;
			for (const int32 Index : Indices)
			{
				if (MilSim::Health::CanAct(Store.GetHealth()[Index]))
				{
					Input.Radius = FMath::Max(Input.Radius, static_cast<float>(FVector2D::Distance(Input.Center, FVector2D(Store.GetTransforms()[Index].Location))));
				}
			}
		}
	}

	DistanceScratch.SetNumUninitialized(RootScratch.Num());
	MilSim::SimLOD::ComputeEnemyDistances(InputScratch, DistanceScratch);

	TMap<FMilOrgId, EMilSimLOD> NewOrgLevels;
	NewOrgLevels.Reserve(RootScratch.Num());
	ContactRoots.Reset();
	for (int32 r = 0; r < RootScratch.Num(); ++r)
	{
		if (InputScratch[r].bContact)
		{
			ContactRoots.Add(RootScratch[r]);
		}
		const EMilSimLOD* Previous = OrgLevels.Find(RootScratch[r]);
		const EMilSimLOD Level = MilSim::SimLOD::ComputeLevel(DistanceScratch[r], InputScratch[r].bContact,
			Previous ? *Previous : EMilSimLOD::High, Params);
		NewOrgLevels.Add(RootScratch[r], Level);
		for (const int32 Index : RootUnitIndices[r])
		{
			Levels[Index] = Level;
			EnemyDistances[Index] = DistanceScratch[r];
		}
	}
	OrgLevels = MoveTemp(NewOrgLevels);

	Counts[0] = Counts[1] = Counts[2] = 0;
	for (const EMilSimLOD Level : Levels)
	{
		++Counts[static_cast<int32>(Level)];
	}
}
