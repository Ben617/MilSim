#include "MilStrategicSimulation.h"

namespace
{
	constexpr double MaximumCapabilityValue = 100.0;
	constexpr int32 CapabilityDimensionCount = 11;

	double RoundCapability(double Value)
	{
		return FMath::RoundToDouble(Value * 1000000.0) / 1000000.0;
	}

	int32 DimensionIndex(EMilStrategicCapabilityDimension Dimension)
	{
		return static_cast<int32>(Dimension);
	}

	FString DimensionName(EMilStrategicCapabilityDimension Dimension)
	{
		if (const UEnum* Enum = StaticEnum<EMilStrategicCapabilityDimension>())
			return Enum->GetNameStringByValue(static_cast<int64>(Dimension));
		return TEXT("Unknown");
	}
}

bool FMilWorldMapSession::DeriveCapabilities(const FMilStrategicUnitValuesPackage& UnitValues,
	FName FormationId, FMilStrategicCapabilityResult& OutResult, FString* OutError) const
{
	OutResult = FMilStrategicCapabilityResult();
	OutResult.FormationId = FormationId;
	const FMilStrategicFormation* Formation = FindFormation(FormationId);
	if (!Formation)
	{
		if (OutError) *OutError = FString::Printf(TEXT("Verband fuer Faehigkeitsableitung fehlt: %s"),
			*FormationId.ToString());
		return false;
	}

	double Totals[CapabilityDimensionCount] = {};
	bool bComplete = !Formation->Condition.PersonnelCategories.IsEmpty()
		&& !Formation->Condition.EquipmentSystems.IsEmpty();

	TArray<const FMilStrategicPersonnelCategoryState*> Personnel;
	for (const FMilStrategicPersonnelCategoryState& State : Formation->Condition.PersonnelCategories)
		Personnel.Add(&State);
	Personnel.Sort([](const FMilStrategicPersonnelCategoryState& A,
		const FMilStrategicPersonnelCategoryState& B) { return A.CategoryId.LexicalLess(B.CategoryId); });
	for (const FMilStrategicPersonnelCategoryState* State : Personnel)
	{
		const FMilStrategicPersonnelCategoryDefinition* Definition =
			UnitValues.FindPersonnelCategory(State->CategoryId);
		if (!State->bKnown || !Definition)
		{
			bComplete = false;
			continue;
		}
		TArray<FMilStrategicCapabilityContribution> Contributions = Definition->CapabilityContributions;
		Contributions.Sort([](const FMilStrategicCapabilityContribution& A,
			const FMilStrategicCapabilityContribution& B)
		{
			return DimensionIndex(A.Dimension) < DimensionIndex(B.Dimension);
		});
		const double Quantity = static_cast<double>(State->Deployable)
			/ static_cast<double>(Definition->PersonnelPerContributionUnit);
		for (const FMilStrategicCapabilityContribution& DefinitionContribution : Contributions)
		{
			const int32 Index = DimensionIndex(DefinitionContribution.Dimension);
			if (Index < 0 || Index >= CapabilityDimensionCount)
			{
				bComplete = false;
				continue;
			}
			FMilStrategicCapabilityFactor Factor;
			Factor.Id = FName(*FString::Printf(TEXT("capability-factor:personnel:%s:%s"),
				*State->CategoryId.ToString(), *DimensionName(DefinitionContribution.Dimension)));
			Factor.SourceKind = EMilStrategicCapabilitySourceKind::Personnel;
			Factor.SourceDefinitionId = State->CategoryId;
			Factor.Dimension = DefinitionContribution.Dimension;
			Factor.Quantity = RoundCapability(Quantity);
			Factor.ValuePerUnit = DefinitionContribution.ValuePerUnit;
			Factor.Contribution = RoundCapability(Quantity * DefinitionContribution.ValuePerUnit);
			Factor.Explanation = DefinitionContribution.Explanation;
			Totals[Index] += Factor.Contribution;
			OutResult.Factors.Add(MoveTemp(Factor));
		}
	}

	TArray<const FMilStrategicEquipmentSystemState*> Equipment;
	for (const FMilStrategicEquipmentSystemState& State : Formation->Condition.EquipmentSystems)
		Equipment.Add(&State);
	Equipment.Sort([](const FMilStrategicEquipmentSystemState& A,
		const FMilStrategicEquipmentSystemState& B) { return A.SystemId.LexicalLess(B.SystemId); });
	for (const FMilStrategicEquipmentSystemState* State : Equipment)
	{
		const FMilStrategicEquipmentSystemDefinition* Definition =
			UnitValues.FindEquipmentSystem(State->SystemId);
		if (!State->bKnown || !Definition)
		{
			bComplete = false;
			continue;
		}
		TArray<FMilStrategicCapabilityContribution> Contributions = Definition->CapabilityContributions;
		Contributions.Sort([](const FMilStrategicCapabilityContribution& A,
			const FMilStrategicCapabilityContribution& B)
		{
			return DimensionIndex(A.Dimension) < DimensionIndex(B.Dimension);
		});
		for (const FMilStrategicCapabilityContribution& DefinitionContribution : Contributions)
		{
			const int32 Index = DimensionIndex(DefinitionContribution.Dimension);
			if (Index < 0 || Index >= CapabilityDimensionCount)
			{
				bComplete = false;
				continue;
			}
			FMilStrategicCapabilityFactor Factor;
			Factor.Id = FName(*FString::Printf(TEXT("capability-factor:equipment:%s:%s"),
				*State->SystemId.ToString(), *DimensionName(DefinitionContribution.Dimension)));
			Factor.SourceKind = EMilStrategicCapabilitySourceKind::Equipment;
			Factor.SourceDefinitionId = State->SystemId;
			Factor.Dimension = DefinitionContribution.Dimension;
			Factor.Quantity = State->Operational;
			Factor.ValuePerUnit = DefinitionContribution.ValuePerUnit;
			Factor.Contribution = RoundCapability(
				static_cast<double>(State->Operational) * DefinitionContribution.ValuePerUnit);
			Factor.Explanation = DefinitionContribution.Explanation;
			Totals[Index] += Factor.Contribution;
			OutResult.Factors.Add(MoveTemp(Factor));
		}
	}

	OutResult.Values.Reserve(CapabilityDimensionCount);
	for (int32 Index = 0; Index < CapabilityDimensionCount; ++Index)
	{
		FMilStrategicCapabilityValue Value;
		Value.Dimension = static_cast<EMilStrategicCapabilityDimension>(Index);
		Value.RawValue = RoundCapability(Totals[Index]);
		Value.Value = FMath::Clamp(Value.RawValue, 0.0, MaximumCapabilityValue);
		Value.bClamped = !FMath::IsNearlyEqual(Value.Value, Value.RawValue);
		OutResult.Values.Add(Value);
	}
	OutResult.bComplete = bComplete;
	return true;
}
