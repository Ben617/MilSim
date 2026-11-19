#include "MilStrategicSimulation.h"

namespace
{
	void RefreshLegacyPersonnel(FMilStrategicFormation& Formation)
	{
		FMilStrategicPersonnelState Aggregate;
		Aggregate.bKnown = !Formation.Condition.PersonnelCategories.IsEmpty();
		for (const FMilStrategicPersonnelCategoryState& State : Formation.Condition.PersonnelCategories)
		{
			if (!State.bKnown)
			{
				Aggregate.bKnown = false;
				continue;
			}
			Aggregate.Authorized += State.Authorized;
			Aggregate.Assigned += State.Assigned;
			Aggregate.Deployable += State.Deployable;
			Aggregate.Unavailable += State.Wounded + State.Unavailable + State.InTraining;
		}
		if (!Aggregate.bKnown)
		{
			Aggregate.Authorized = 0;
			Aggregate.Assigned = 0;
			Aggregate.Deployable = 0;
			Aggregate.Unavailable = 0;
		}
		Formation.Condition.Personnel = Aggregate;
	}

	FName EffectiveParentId(const FMilStrategicFormation& Formation,
		const FMilStrategicForcePackage& Forces)
	{
		if (!Formation.OperationalParentFormationId.IsNone()) return Formation.OperationalParentFormationId;
		const FMilStrategicFormationDefinition* Definition = Forces.FindFormation(Formation.FormationDefinitionId);
		return Definition ? Definition->ParentFormationId : NAME_None;
	}
}

bool FMilStrategicPersonnelCategoryState::Validate(FString* OutError) const
{
	auto Fail = [OutError](const TCHAR* Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (CategoryId.IsNone() || Revision < 1 || ChangedAt.GetTicks() <= 0 || ChangeReason.IsEmpty())
		return Fail(TEXT("Personalzustand benoetigt Kategorie, Revision, Zeitpunkt und Grund"));
	if (!bKnown)
	{
		if (Authorized != 0 || Assigned != 0 || Deployable != 0 || Wounded != 0
			|| Unavailable != 0 || InTraining != 0 || ReplacementPending != 0)
			return Fail(TEXT("Unbekannter Personalzustand darf keine Zahlenwerte tragen"));
		return true;
	}
	if (Authorized < 0 || Assigned < 0 || Assigned > Authorized || Deployable < 0 || Wounded < 0
		|| Unavailable < 0 || InTraining < 0 || ReplacementPending < 0
		|| Deployable + Wounded + Unavailable + InTraining != Assigned)
		return Fail(TEXT("Bekannter Personalzustand besitzt inkonsistente Zaehler"));
	return true;
}

void FMilWorldMapSession::InitializePersonnelFromPackage(const FMilStrategicUnitValuesPackage& UnitValues)
{
	UnitValuesPackageId = UnitValues.PackageId;
	UnitValuesPackageRevision = UnitValues.PackageRevision;
	for (const FMilStrategicFormationPersonnelSeed& Seed : UnitValues.FormationPersonnelSeeds)
	{
		FMilStrategicFormation* Formation = FindFormation(Seed.FormationId);
		if (!Formation) continue;
		for (const FMilStrategicPersonnelCategorySeed& CategorySeed : Seed.Categories)
		{
			if (FindPersonnelCategoryState(Seed.FormationId, CategorySeed.CategoryId)) continue;
			FMilStrategicPersonnelCategoryState& State = Formation->Condition.PersonnelCategories.AddDefaulted_GetRef();
			State.CategoryId = CategorySeed.CategoryId;
			State.bKnown = CategorySeed.bKnown;
			State.Authorized = CategorySeed.Authorized;
			State.Assigned = CategorySeed.Assigned;
			State.Deployable = CategorySeed.Deployable;
			State.Wounded = CategorySeed.Wounded;
			State.Unavailable = CategorySeed.Unavailable;
			State.InTraining = CategorySeed.InTraining;
			State.ReplacementPending = CategorySeed.ReplacementPending;
			State.DataQuality = CategorySeed.Metadata.DataQuality;
			State.Revision = 1;
			State.ChangedAt = CurrentTime;
			State.ChangeReason = TEXT("Aus Einheitenwertepaket initialisiert");
		}
		Formation->Condition.PersonnelCategories.Sort(
			[](const FMilStrategicPersonnelCategoryState& A, const FMilStrategicPersonnelCategoryState& B)
			{
				return A.CategoryId.LexicalLess(B.CategoryId);
			});
		RefreshLegacyPersonnel(*Formation);
	}
}

FMilStrategicPersonnelCategoryState* FMilWorldMapSession::FindPersonnelCategoryState(
	FName FormationId, FName CategoryId)
{
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	return Formation ? Formation->Condition.PersonnelCategories.FindByPredicate(
		[CategoryId](const FMilStrategicPersonnelCategoryState& State)
		{
			return State.CategoryId == CategoryId;
		}) : nullptr;
}

const FMilStrategicPersonnelCategoryState* FMilWorldMapSession::FindPersonnelCategoryState(
	FName FormationId, FName CategoryId) const
{
	const FMilStrategicFormation* Formation = FindFormation(FormationId);
	return Formation ? Formation->Condition.PersonnelCategories.FindByPredicate(
		[CategoryId](const FMilStrategicPersonnelCategoryState& State)
		{
			return State.CategoryId == CategoryId;
		}) : nullptr;
}

bool FMilWorldMapSession::UpdatePersonnelCategory(const FMilStrategicForcePackage& Forces,
	const FMilStrategicUnitValuesPackage& UnitValues, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, FName FormationId,
	const FMilStrategicPersonnelCategoryState& DesiredState, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (Reason.TrimStartAndEnd().IsEmpty()) return Fail(TEXT("Personalaenderung benoetigt eine Begruendung"));
	if (RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		return Fail(TEXT("Nur Human- oder KI-Akteure duerfen Personal aendern"));
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	const FMilStrategicActorState* ActorState = FindActorState(RequestingActorId);
	if (!Formation || Formation->ActorId != RequestingActorId || !ActorState
		|| ActorState->ControlMode != RequestingMode)
		return Fail(TEXT("Personalaenderung ist fuer diesen Verband nicht autorisiert"));
	if (!UnitValues.FindPersonnelCategory(DesiredState.CategoryId))
		return Fail(TEXT("Personalaenderung verweist auf unbekannte Kategorie"));

	FMilStrategicPersonnelCategoryState* Existing = FindPersonnelCategoryState(FormationId, DesiredState.CategoryId);
	FMilStrategicPersonnelCategoryState Previous;
	if (Existing) Previous = *Existing;
	else
	{
		Previous.CategoryId = DesiredState.CategoryId;
		Previous.Revision = 0;
	}
	if (Previous.Revision != ExpectedRevision) return Fail(TEXT("Personalrevision ist veraltet"));

	FMilStrategicPersonnelCategoryState Next = DesiredState;
	Next.Revision = ExpectedRevision + 1;
	Next.ChangedAt = CurrentTime;
	Next.ChangeReason = Reason;
	FString ValidationError;
	if (!Next.Validate(&ValidationError))
	{
		if (OutError) *OutError = ValidationError;
		return false;
	}

	FMilStrategicPersonnelChange Change;
	Change.Id = FName(*FString::Printf(TEXT("personnel-change:%s:%s:%d"),
		*FormationId.ToString(), *Next.CategoryId.ToString(), Next.Revision));
	if (PersonnelChanges.ContainsByPredicate([&Change](const FMilStrategicPersonnelChange& Candidate)
	{
		return Candidate.Id == Change.Id;
	})) return Fail(TEXT("Personalaenderung wurde bereits angewendet"));
	Change.FormationId = FormationId;
	Change.CategoryId = Next.CategoryId;
	Change.Revision = Next.Revision;
	Change.PreviousState = Previous;
	Change.NewState = Next;
	Change.RequestingActorId = RequestingActorId;
	Change.ChangedAt = CurrentTime;
	Change.Reason = Reason;

	PersonnelChanges.Add(MoveTemp(Change));
	if (Existing) *Existing = Next;
	else Formation->Condition.PersonnelCategories.Add(Next);
	Formation->Condition.PersonnelCategories.Sort(
		[](const FMilStrategicPersonnelCategoryState& A, const FMilStrategicPersonnelCategoryState& B)
		{
			return A.CategoryId.LexicalLess(B.CategoryId);
		});
	RefreshLegacyPersonnel(*Formation);
	return true;
}

FMilStrategicPersonnelAggregate FMilWorldMapSession::BuildPersonnelAggregate(
	const FMilStrategicForcePackage& Forces, const FMilStrategicUnitValuesPackage& UnitValues,
	FName RootFormationId,
	EMilStrategicPersonnelAggregationMode Mode) const
{
	FMilStrategicPersonnelAggregate Result;
	const FMilStrategicFormation* Root = FindFormation(RootFormationId);
	if (!Root) return Result;

	TMap<FName, FName> DefinitionParents;
	DefinitionParents.Reserve(Forces.Formations.Num());
	for (const FMilStrategicFormationDefinition& Definition : Forces.Formations)
		DefinitionParents.Add(Definition.Id, Definition.ParentFormationId);

	TMap<FName, TArray<FName>> ChildrenByParent;
	ChildrenByParent.Reserve(Formations.Num());
	for (const FMilStrategicFormation& Formation : Formations)
	{
		FName ParentId = Formation.OperationalParentFormationId;
		if (ParentId.IsNone())
		{
			if (const FName* DefinitionParent = DefinitionParents.Find(Formation.FormationDefinitionId))
				ParentId = *DefinitionParent;
		}
		if (!ParentId.IsNone()) ChildrenByParent.FindOrAdd(ParentId).Add(Formation.Id);
	}
	for (TPair<FName, TArray<FName>>& Pair : ChildrenByParent)
		Pair.Value.Sort(FNameLexicalLess());

	TSet<FName> IncludedIds;
	IncludedIds.Add(RootFormationId);
	if (Mode == EMilStrategicPersonnelAggregationMode::LeafDescendants)
	{
		TArray<FName> Pending;
		Pending.Add(RootFormationId);
		while (!Pending.IsEmpty())
		{
			const FName ParentId = Pending.Pop(EAllowShrinking::No);
			if (const TArray<FName>* Children = ChildrenByParent.Find(ParentId))
			{
				for (const FName ChildId : *Children)
				{
					if (!IncludedIds.Contains(ChildId))
					{
						IncludedIds.Add(ChildId);
						Pending.Add(ChildId);
					}
				}
			}
		}
	}

	TArray<const FMilStrategicFormation*> Selected;
	for (const FMilStrategicFormation& Formation : Formations)
	{
		if (!IncludedIds.Contains(Formation.Id)) continue;
		if (Mode == EMilStrategicPersonnelAggregationMode::LeafDescendants)
		{
			const TArray<FName>* Children = ChildrenByParent.Find(Formation.Id);
			const bool bHasIncludedChild = Children && Children->ContainsByPredicate(
				[&IncludedIds](const FName ChildId) { return IncludedIds.Contains(ChildId); });
			if (bHasIncludedChild) continue;
		}
		Selected.Add(&Formation);
	}
	Selected.Sort([](const FMilStrategicFormation& A, const FMilStrategicFormation& B)
	{
		return A.Id.LexicalLess(B.Id);
	});

	Result.bComplete = !Selected.IsEmpty();
	Result.IncludedFormationCount = Selected.Num();
	for (const FMilStrategicFormation* Formation : Selected)
	{
		for (const FMilStrategicPersonnelCategoryDefinition& Definition : UnitValues.PersonnelCategoryDefinitions)
		{
			const FMilStrategicPersonnelCategoryState* Expected =
				Formation->Condition.PersonnelCategories.FindByPredicate(
					[&Definition](const FMilStrategicPersonnelCategoryState& State)
					{
						return State.CategoryId == Definition.Id;
					});
			if (!Expected || !Expected->bKnown) Result.bComplete = false;
		}
		for (const FMilStrategicPersonnelCategoryState& State : Formation->Condition.PersonnelCategories)
		{
			FMilStrategicPersonnelCategoryState* Aggregate = Result.Categories.FindByPredicate(
				[&State](const FMilStrategicPersonnelCategoryState& Candidate)
				{
					return Candidate.CategoryId == State.CategoryId;
				});
			if (!Aggregate)
			{
				Aggregate = &Result.Categories.AddDefaulted_GetRef();
				Aggregate->CategoryId = State.CategoryId;
				Aggregate->bKnown = true;
				Aggregate->Revision = 1;
				Aggregate->ChangedAt = CurrentTime;
				Aggregate->ChangeReason = TEXT("Hierarchieaggregation ohne Doppelzaehlung");
			}
			if (!State.bKnown)
			{
				Aggregate->bKnown = false;
				Result.bComplete = false;
				continue;
			}
			Aggregate->Authorized += State.Authorized;
			Aggregate->Assigned += State.Assigned;
			Aggregate->Deployable += State.Deployable;
			Aggregate->Wounded += State.Wounded;
			Aggregate->Unavailable += State.Unavailable;
			Aggregate->InTraining += State.InTraining;
			Aggregate->ReplacementPending += State.ReplacementPending;
		}
	}
	Result.Categories.Sort([](const FMilStrategicPersonnelCategoryState& A,
		const FMilStrategicPersonnelCategoryState& B)
	{
		return A.CategoryId.LexicalLess(B.CategoryId);
	});
	return Result;
}
