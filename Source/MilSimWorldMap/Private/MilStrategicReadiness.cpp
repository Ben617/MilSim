#include "MilStrategicSimulation.h"

namespace
{
	double RoundReadiness(double Value)
	{
		return FMath::RoundToDouble(Value * 1000000.0) / 1000000.0;
	}

}

bool FMilStrategicReadinessBaseState::Validate(FString* OutError) const
{
	auto Fail = [OutError](const TCHAR* Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	auto ValidValue = [](bool bKnown, double Value)
	{
		return FMath::IsFinite(Value) && (bKnown ? Value >= 0.0 && Value <= 1.0 : Value == 0.0);
	};
	if (Revision == 0)
	{
		if (bTrainingKnown || bExperienceKnown || bMoraleKnown || bCohesionKnown
			|| Training != 0.0 || Experience != 0.0 || Morale != 0.0 || Cohesion != 0.0)
			return Fail(TEXT("Nicht initialisierte Bereitschaft darf keine Werte tragen"));
		return true;
	}
	if (Revision < 1 || ChangedAt.GetTicks() <= 0 || ChangeReason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Bereitschaftsgrundwerte benoetigen Revision, Zeitpunkt und Grund"));
	if (!ValidValue(bTrainingKnown, Training) || !ValidValue(bExperienceKnown, Experience)
		|| !ValidValue(bMoraleKnown, Morale) || !ValidValue(bCohesionKnown, Cohesion))
		return Fail(TEXT("Bereitschaftsgrundwert liegt ausserhalb 0 bis 1 oder erfindet unbekannte Werte"));
	return true;
}

void FMilWorldMapSession::InitializeReadinessFromPackage(const FMilStrategicUnitValuesPackage& UnitValues)
{
	UnitValuesPackageId = UnitValues.PackageId;
	UnitValuesPackageRevision = UnitValues.PackageRevision;
	for (const FMilStrategicReadinessBaseSeed& Seed : UnitValues.FormationReadinessSeeds)
	{
		FMilStrategicFormation* Formation = FindFormation(Seed.FormationId);
		if (!Formation || Formation->Condition.ReadinessBase.Revision > 0) continue;
		FMilStrategicReadinessBaseState& State = Formation->Condition.ReadinessBase;
		State.bTrainingKnown = Seed.bTrainingKnown;
		State.Training = Seed.Training;
		State.bExperienceKnown = Seed.bExperienceKnown;
		State.Experience = Seed.Experience;
		State.bMoraleKnown = Seed.bMoraleKnown;
		State.Morale = Seed.Morale;
		State.bCohesionKnown = Seed.bCohesionKnown;
		State.Cohesion = Seed.Cohesion;
		State.DataQuality = Seed.Metadata.DataQuality;
		State.Revision = 1;
		State.ChangedAt = CurrentTime;
		State.ChangeReason = TEXT("Aus Einheitenwertepaket initialisiert");
	}
}

bool FMilWorldMapSession::UpdateReadinessBase(const FMilStrategicForcePackage& Forces,
	const FMilStrategicUnitValuesPackage& UnitValues, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, FName FormationId,
	const FMilStrategicReadinessBaseState& DesiredState, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (Reason.TrimStartAndEnd().IsEmpty()) return Fail(TEXT("Bereitschaftsaenderung benoetigt eine Begruendung"));
	if (RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		return Fail(TEXT("Nur Human- oder KI-Akteure duerfen Bereitschaftsgrundwerte aendern"));
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	const FMilStrategicActorState* ActorState = FindActorState(RequestingActorId);
	if (!Formation || Formation->ActorId != RequestingActorId || !ActorState
		|| ActorState->ControlMode != RequestingMode || UnitValues.ReadinessFactorDefinitions.Num() != 8)
		return Fail(TEXT("Bereitschaftsaenderung ist fuer diesen Verband nicht autorisiert"));
	const FMilStrategicReadinessBaseState Previous = Formation->Condition.ReadinessBase;
	if (Previous.Revision != ExpectedRevision) return Fail(TEXT("Bereitschaftsrevision ist veraltet"));
	FMilStrategicReadinessBaseState Next = DesiredState;
	Next.Revision = ExpectedRevision + 1;
	Next.ChangedAt = CurrentTime;
	Next.ChangeReason = Reason.TrimStartAndEnd();
	FString ValidationError;
	if (!Next.Validate(&ValidationError))
	{
		if (OutError) *OutError = ValidationError;
		return false;
	}
	FMilStrategicReadinessChange Change;
	Change.Id = FName(*FString::Printf(TEXT("readiness-change:%s:%d"),
		*FormationId.ToString(), Next.Revision));
	if (ReadinessChanges.ContainsByPredicate([&Change](const FMilStrategicReadinessChange& Candidate)
	{
		return Candidate.Id == Change.Id;
	})) return Fail(TEXT("Bereitschaftsaenderung ist bereits vorhanden"));
	Change.FormationId = FormationId;
	Change.Revision = Next.Revision;
	Change.PreviousState = Previous;
	Change.NewState = Next;
	Change.RequestingActorId = RequestingActorId;
	Change.ChangedAt = CurrentTime;
	Change.Reason = Reason.TrimStartAndEnd();
	Formation->Condition.ReadinessBase = Next;
	ReadinessChanges.Add(MoveTemp(Change));
	return true;
}

bool FMilWorldMapSession::DeriveReadiness(const FMilStrategicLogisticsPackage& Logistics,
	const FMilStrategicUnitValuesPackage& UnitValues, FName FormationId,
	FMilStrategicReadinessResult& OutResult, FString* OutError) const
{
	OutResult = FMilStrategicReadinessResult();
	OutResult.FormationId = FormationId;
	const FMilStrategicFormation* Formation = FindFormation(FormationId);
	if (!Formation)
	{
		if (OutError) *OutError = TEXT("Verband fuer Bereitschaftsableitung fehlt");
		return false;
	}
	FMilStrategicCapabilityResult Capabilities;
	if (!DeriveCapabilities(UnitValues, FormationId, Capabilities, OutError)) return false;

	auto AddFactor = [&OutResult, &UnitValues](EMilStrategicReadinessFactorType Type,
		bool bKnown, double Value)
	{
		const FMilStrategicReadinessFactorDefinition* Definition = UnitValues.FindReadinessFactor(Type);
		FMilStrategicReadinessFactor& Factor = OutResult.Factors.AddDefaulted_GetRef();
		Factor.Factor = Type;
		Factor.bKnown = bKnown && Definition;
		Factor.Value = Factor.bKnown ? RoundReadiness(FMath::Clamp(Value, 0.0, 1.0)) : 0.0;
		Factor.Weight = Definition ? Definition->OverallWeight : 0.0;
		Factor.Explanation = Definition ? Definition->Explanation : TEXT("Faktordefinition fehlt");
	};
	const FMilStrategicReadinessBaseState& Base = Formation->Condition.ReadinessBase;
	AddFactor(EMilStrategicReadinessFactorType::Training, Base.bTrainingKnown, Base.Training);
	AddFactor(EMilStrategicReadinessFactorType::Experience, Base.bExperienceKnown, Base.Experience);
	AddFactor(EMilStrategicReadinessFactorType::Morale, Base.bMoraleKnown, Base.Morale);
	AddFactor(EMilStrategicReadinessFactorType::Cohesion, Base.bCohesionKnown, Base.Cohesion);

	int64 Assigned = 0;
	int64 Deployable = 0;
	bool bPersonnelKnown = !Formation->Condition.PersonnelCategories.IsEmpty();
	for (const FMilStrategicPersonnelCategoryState& State : Formation->Condition.PersonnelCategories)
	{
		bPersonnelKnown &= State.bKnown;
		if (State.bKnown) { Assigned += State.Assigned; Deployable += State.Deployable; }
	}
	AddFactor(EMilStrategicReadinessFactorType::Personnel, bPersonnelKnown && Assigned > 0,
		Assigned > 0 ? static_cast<double>(Deployable) / static_cast<double>(Assigned) : 0.0);

	int64 Present = 0;
	int64 Operational = 0;
	bool bEquipmentKnown = !Formation->Condition.EquipmentSystems.IsEmpty();
	for (const FMilStrategicEquipmentSystemState& State : Formation->Condition.EquipmentSystems)
	{
		bEquipmentKnown &= State.bKnown;
		if (State.bKnown) { Present += State.Present; Operational += State.Operational; }
	}
	AddFactor(EMilStrategicReadinessFactorType::Equipment, bEquipmentKnown && Present > 0,
		Present > 0 ? static_cast<double>(Operational) / static_cast<double>(Present) : 0.0);

	const FMilStrategicFormationSupplyState* Supply = FindFormationSupply(FormationId);
	AddFactor(EMilStrategicReadinessFactorType::Logistics,
		Supply && Supply->SupplyLevel != EMilStrategicSupplyLevel::Unknown,
		Supply ? Supply->LogisticalReadiness : 0.0);

	const FMilStrategicCapabilityValue* Command = Capabilities.Values.FindByPredicate(
		[](const FMilStrategicCapabilityValue& Value)
		{
			return Value.Dimension == EMilStrategicCapabilityDimension::CommandAndControl;
		});
	const FMilStrategicReadinessFactorDefinition* CommandDefinition =
		UnitValues.FindReadinessFactor(EMilStrategicReadinessFactorType::CommandAndControl);
	AddFactor(EMilStrategicReadinessFactorType::CommandAndControl,
		Capabilities.bComplete && Command && CommandDefinition,
		Command && CommandDefinition ? Command->RawValue / CommandDefinition->ReferenceValue : 0.0);

	double WeightedValue = 0.0;
	double KnownWeight = 0.0;
	OutResult.bComplete = OutResult.Factors.Num() == 8;
	for (const FMilStrategicReadinessFactor& Factor : OutResult.Factors)
	{
		OutResult.bComplete &= Factor.bKnown;
		if (!Factor.bKnown) continue;
		WeightedValue += Factor.Value * Factor.Weight;
		KnownWeight += Factor.Weight;
	}
	OutResult.bValueKnown = KnownWeight > 0.0;
	OutResult.Value = OutResult.bValueKnown ? RoundReadiness(WeightedValue / KnownWeight) : 0.0;

	for (const FMilStrategicCapabilityValue& Capability : Capabilities.Values)
	{
		FMilStrategicAdjustedCapabilityValue& Adjusted = OutResult.AdjustedCapabilities.AddDefaulted_GetRef();
		Adjusted.Dimension = Capability.Dimension;
		Adjusted.BaseValue = Capability.Value;
		double DimensionWeighted = 0.0;
		double DimensionKnownWeight = 0.0;
		double DimensionTotalWeight = 0.0;
		for (const FMilStrategicReadinessFactor& Factor : OutResult.Factors)
		{
			const FMilStrategicReadinessFactorDefinition* Definition =
				UnitValues.FindReadinessFactor(Factor.Factor);
			if (!Definition || !Definition->AffectedDimensions.Contains(Capability.Dimension)) continue;
			DimensionTotalWeight += Factor.Weight;
			if (!Factor.bKnown) continue;
			DimensionWeighted += Factor.Value * Factor.Weight;
			DimensionKnownWeight += Factor.Weight;
		}
		Adjusted.bModifierKnown = DimensionKnownWeight > 0.0;
		Adjusted.bComplete = Capabilities.bComplete && DimensionTotalWeight > 0.0
			&& FMath::IsNearlyEqual(DimensionKnownWeight, DimensionTotalWeight);
		Adjusted.Modifier = Adjusted.bModifierKnown
			? RoundReadiness(DimensionWeighted / DimensionKnownWeight) : 0.0;
		Adjusted.AdjustedValue = Adjusted.bModifierKnown
			? RoundReadiness(Adjusted.BaseValue * Adjusted.Modifier) : 0.0;
	}
	return true;
}
