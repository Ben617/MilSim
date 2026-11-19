#include "MilStrategicSimulation.h"

#include "Algo/Unique.h"
#include "Misc/Crc.h"

namespace
{
	double ContactDistanceKm(const FMilGeoCoordinate& A, const FMilGeoCoordinate& B)
	{
		const double MeanLatitude = (A.Latitude + B.Latitude) * 0.5;
		const double CosLatitude = FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(MeanLatitude)));
		const double DeltaX = (B.Longitude - A.Longitude) * CosLatitude;
		const double DeltaY = B.Latitude - A.Latitude;
		return FMath::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY) * 111.32;
	}

	double ContactFrontLengthKm(const FMilFrontLine& Front)
	{
		double Length = 0.0;
		for (int32 Index = 1; Index < Front.Points.Num(); ++Index)
			Length += ContactDistanceKm(Front.Points[Index - 1], Front.Points[Index]);
		return Length;
	}

	FMilGeoCoordinate PointAtFrontDistance(const FMilFrontLine& Front, double DistanceKm)
	{
		if (Front.Points.IsEmpty()) return FMilGeoCoordinate();
		double Traversed = 0.0;
		for (int32 Index = 1; Index < Front.Points.Num(); ++Index)
		{
			const FMilGeoCoordinate& A = Front.Points[Index - 1];
			const FMilGeoCoordinate& B = Front.Points[Index];
			const double SegmentLength = ContactDistanceKm(A, B);
			if (DistanceKm <= Traversed + SegmentLength || Index == Front.Points.Num() - 1)
			{
				const double Alpha = SegmentLength > UE_DOUBLE_SMALL_NUMBER
					? FMath::Clamp((DistanceKm - Traversed) / SegmentLength, 0.0, 1.0) : 0.0;
				return FMilGeoCoordinate(FMath::Lerp(A.Latitude, B.Latitude, Alpha),
					FMath::Lerp(A.Longitude, B.Longitude, Alpha));
			}
			Traversed += SegmentLength;
		}
		return Front.Points.Last();
	}

	double DistanceToSectionKm(const FMilFrontLine& Front,
		const FMilStrategicFrontSection& Section, const FMilGeoCoordinate& Position)
	{
		constexpr int32 Samples = 24;
		double Best = TNumericLimits<double>::Max();
		for (int32 Index = 0; Index <= Samples; ++Index)
		{
			const double Alpha = static_cast<double>(Index) / Samples;
			const FMilGeoCoordinate Sample = PointAtFrontDistance(Front,
				FMath::Lerp(Section.StartDistanceKm, Section.EndDistanceKm, Alpha));
			Best = FMath::Min(Best, ContactDistanceKm(Position, Sample));
		}
		return Best;
	}

	bool IsFormationOperational(const FMilStrategicFormation& Formation, const FDateTime& CurrentTime)
	{
		return Formation.Condition.Availability == EMilStrategicAvailability::Active
			&& (Formation.Condition.EarliestAvailability.GetTicks() <= 0
				|| Formation.Condition.EarliestAvailability <= CurrentTime);
	}

	bool IsAssignmentReady(const FMilStrategicFrontAssignment& Assignment, const FDateTime& CurrentTime)
	{
		return Assignment.bActive && Assignment.ReadyAt <= CurrentTime
			&& Assignment.ExpectedReleaseAt > CurrentTime;
	}

	bool IsAttackOrderEffective(const FMilWorldMapSession& Session,
		const FMilStrategicOperationsPackage& Operations, const FMilStrategicOperationOrder& Order)
	{
		const FMilStrategicOperationOrderDefinition* Definition = Operations.FindOrderDefinition(Order.DefinitionId);
		if (!Definition || Definition->Type != EMilStrategicOperationOrderType::Attack
			|| Order.Status != EMilStrategicOperationOrderStatus::Active
			|| Order.EarliestStart > Session.CurrentTime || Order.ExpectedEnd <= Session.CurrentTime)
			return false;
		if (Order.AbortConditions.LatestEnd.GetTicks() > 0
			&& Order.AbortConditions.LatestEnd < Session.CurrentTime) return false;
		for (FName FormationId : Order.FormationIds)
		{
			const FMilStrategicFormation* Formation = Session.FindFormation(FormationId);
			const FMilStrategicFormationSupplyState* Supply = Session.FindFormationSupply(FormationId);
			if (!Formation || (Formation->Condition.bReadinessKnown
				&& Formation->Condition.Readiness < Order.AbortConditions.MinimumReadiness)
				|| (Supply && Supply->LogisticalReadiness < Order.AbortConditions.MinimumSupply)) return false;
		}
		return true;
	}

	struct FContactEdge
	{
		FName A;
		FName B;
		double DistanceKm = 0.0;
		TArray<FName> OrderIds;
		FName InitiatorActorId;
		FName ObjectiveId;
		bool bOrderDriven = false;
	};

	FName MakeEngagementId(FName SectionId, const TArray<FName>& FormationIds)
	{
		FString Key = SectionId.ToString();
		for (FName FormationId : FormationIds) Key += TEXT("|") + FormationId.ToString();
		FString SectionToken = SectionId.ToString();
		SectionToken.ReplaceInline(TEXT(":"), TEXT("-"));
		return FName(*FString::Printf(TEXT("engagement:%s:%08x"), *SectionToken, FCrc::StrCrc32(*Key)));
	}

	bool SameEngagementInputs(const FMilStrategicEngagement& A, const FMilStrategicEngagement& B)
	{
		return A.SectionId == B.SectionId && A.SideAActorId == B.SideAActorId
			&& A.SideBActorId == B.SideBActorId && A.FormationIds == B.FormationIds
			&& A.InitiatorActorId == B.InitiatorActorId && A.ObjectiveId == B.ObjectiveId
			&& FMath::IsNearlyEqual(A.Center.Latitude, B.Center.Latitude)
			&& FMath::IsNearlyEqual(A.Center.Longitude, B.Center.Longitude)
			&& FMath::IsNearlyEqual(A.RadiusKm, B.RadiusKm, 0.001)
			&& A.Trigger == B.Trigger && A.SourceOrderIds == B.SourceOrderIds
			&& A.SourceSectionRevision == B.SourceSectionRevision
			&& A.SourceRelationRevision == B.SourceRelationRevision
			&& FMath::IsNearlyEqual(A.ClosestDistanceKm, B.ClosestDistanceKm, 0.001)
			&& A.TriggerExplanation == B.TriggerExplanation;
	}
}

FMilStrategicEngagement* FMilWorldMapSession::FindEngagement(FName Id)
{
	return Engagements.FindByPredicate(
		[Id](const FMilStrategicEngagement& Engagement) { return Engagement.Id == Id; });
}

const FMilStrategicEngagement* FMilWorldMapSession::FindEngagement(FName Id) const
{
	return Engagements.FindByPredicate(
		[Id](const FMilStrategicEngagement& Engagement) { return Engagement.Id == Id; });
}

int32 FMilWorldMapSession::RebuildEngagementCandidates(const FMilStrategicForcePackage& Forces,
	const FMilStrategicOperationsPackage& Operations, const FString& Reason, FString* OutError)
{
	if (Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Kontaktpruefung benoetigt eine Begruendung");
		return INDEX_NONE;
	}
	if (OperationsPackageId != Operations.PackageId
		|| (OperationsPackageRevision != Operations.PackageRevision
			&& !Operations.CompatiblePackageRevisions.Contains(OperationsPackageRevision)))
	{
		if (OutError) *OutError = TEXT("Session ist nicht an das Operationspaket gebunden");
		return INDEX_NONE;
	}

	TMap<FName, FMilStrategicEngagement> Candidates;
	for (const FMilStrategicFrontSection& Section : FrontSections)
	{
		if (!Forces.FindActor(Section.SideAActorId) || !Forces.FindActor(Section.SideBActorId)) continue;
		const FMilFrontLine* Front = FrontLines.FindByPredicate([&Section](const FMilFrontLine& Candidate)
		{
			return Candidate.Id == Section.FrontId;
		});
		if (!Front || ContactFrontLengthKm(*Front) <= UE_DOUBLE_SMALL_NUMBER) continue;
		const FMilDiplomaticRelationState* Relation =
			FindDiplomaticRelation(Section.SideAActorId, Section.SideBActorId);
		if (!Relation || Relation->FormalState != EMilDiplomaticFormalState::War) continue;

		TArray<const FMilStrategicFormation*> SideAFormations;
		TArray<const FMilStrategicFormation*> SideBFormations;
		for (const FMilStrategicFrontAssignment& Assignment : FrontAssignments)
		{
			if (Assignment.SectionId != Section.Id || !IsAssignmentReady(Assignment, CurrentTime)) continue;
			const FMilStrategicFormation* Formation = FindFormation(Assignment.FormationId);
			if (!Formation || !IsFormationOperational(*Formation, CurrentTime)) continue;
			const double CorridorKm = Front->ContestedWidthKm * 0.5 + Operations.ContactDistanceKm;
			bool bReachesCorridorByOrder = false;
			for (const FMilStrategicOperationOrder& Order : OperationOrders)
			{
				if (Order.SectionId == Section.Id && Order.FormationIds.Contains(Formation->Id)
					&& !Order.Axis.IsEmpty() && IsAttackOrderEffective(*this, Operations, Order)
					&& DistanceToSectionKm(*Front, Section, Order.Axis.Last()) <= CorridorKm)
				{
					bReachesCorridorByOrder = true;
					break;
				}
			}
			if (DistanceToSectionKm(*Front, Section, Formation->Position) > CorridorKm
				&& !bReachesCorridorByOrder) continue;
			if (Formation->ActorId == Section.SideAActorId) SideAFormations.Add(Formation);
			else if (Formation->ActorId == Section.SideBActorId) SideBFormations.Add(Formation);
		}
		SideAFormations.Sort([](const auto& A, const auto& B) { return A.Id.LexicalLess(B.Id); });
		SideBFormations.Sort([](const auto& A, const auto& B) { return A.Id.LexicalLess(B.Id); });

		TArray<FContactEdge> Edges;
		TMap<FName, TArray<FName>> Adjacency;
		for (const FMilStrategicFormation* A : SideAFormations)
		{
			for (const FMilStrategicFormation* B : SideBFormations)
			{
				FContactEdge Edge;
				Edge.A = A->Id;
				Edge.B = B->Id;
				Edge.DistanceKm = ContactDistanceKm(A->Position, B->Position);
				bool bContact = Edge.DistanceKm <= Operations.ContactDistanceKm;
				for (const FMilStrategicOperationOrder& Order : OperationOrders)
				{
					if (Order.SectionId != Section.Id || Order.Axis.IsEmpty()
						|| !IsAttackOrderEffective(*this, Operations, Order)) continue;
					const FMilStrategicFormation* Target = nullptr;
					if (Order.FormationIds.Contains(A->Id) && Order.RequestingActorId == A->ActorId) Target = B;
					else if (Order.FormationIds.Contains(B->Id) && Order.RequestingActorId == B->ActorId) Target = A;
					if (!Target || ContactDistanceKm(Order.Axis.Last(), Target->Position) > Operations.ContactDistanceKm)
						continue;
					bContact = true;
					Edge.bOrderDriven = true;
					Edge.OrderIds.Add(Order.Id);
					if (Edge.InitiatorActorId.IsNone())
					{
						Edge.InitiatorActorId = Order.RequestingActorId;
						Edge.ObjectiveId = Order.ObjectiveId;
					}
				}
				if (!bContact) continue;
				Edge.OrderIds.Sort(FNameLexicalLess());
				Edges.Add(Edge);
				Adjacency.FindOrAdd(A->Id).Add(B->Id);
				Adjacency.FindOrAdd(B->Id).Add(A->Id);
			}
		}

		TSet<FName> Visited;
		TArray<FName> Roots;
		Adjacency.GetKeys(Roots);
		Roots.Sort(FNameLexicalLess());
		for (FName Root : Roots)
		{
			if (Visited.Contains(Root)) continue;
			TArray<FName> Queue = {Root};
			TArray<FName> Component;
			for (int32 QueueIndex = 0; QueueIndex < Queue.Num(); ++QueueIndex)
			{
				const FName Current = Queue[QueueIndex];
				if (Visited.Contains(Current)) continue;
				Visited.Add(Current);
				Component.Add(Current);
				if (const TArray<FName>* Neighbours = Adjacency.Find(Current))
					for (FName Neighbour : *Neighbours) if (!Visited.Contains(Neighbour)) Queue.Add(Neighbour);
			}
			Component.Sort(FNameLexicalLess());
			FMilStrategicEngagement Candidate;
			Candidate.Id = MakeEngagementId(Section.Id, Component);
			Candidate.SectionId = Section.Id;
			Candidate.SideAActorId = Section.SideAActorId;
			Candidate.SideBActorId = Section.SideBActorId;
			Candidate.FormationIds = Component;
			Candidate.SourceSectionRevision = Section.Revision;
			Candidate.SourceRelationRevision = Relation->Revision;
			Candidate.WindowStart = CurrentTime;
			Candidate.WindowEnd = CurrentTime + FTimespan::FromHours(1.0);
			Candidate.ClosestDistanceKm = TNumericLimits<double>::Max();
			double Latitude = 0.0;
			double Longitude = 0.0;
			for (FName FormationId : Component)
			{
				const FMilStrategicFormation* Formation = FindFormation(FormationId);
				Latitude += Formation->Position.Latitude;
				Longitude += Formation->Position.Longitude;
			}
			Candidate.Center = FMilGeoCoordinate(Latitude / Component.Num(), Longitude / Component.Num());
			bool bOrderDriven = false;
			for (const FContactEdge& Edge : Edges)
			{
				if (!Component.Contains(Edge.A) || !Component.Contains(Edge.B)) continue;
				Candidate.ClosestDistanceKm = FMath::Min(Candidate.ClosestDistanceKm, Edge.DistanceKm);
				Candidate.SourceOrderIds.Append(Edge.OrderIds);
				bOrderDriven |= Edge.bOrderDriven;
				if (Candidate.InitiatorActorId.IsNone() && !Edge.InitiatorActorId.IsNone())
				{
					Candidate.InitiatorActorId = Edge.InitiatorActorId;
					Candidate.ObjectiveId = Edge.ObjectiveId;
				}
			}
			Candidate.SourceOrderIds.Sort(FNameLexicalLess());
			Candidate.SourceOrderIds.SetNum(Algo::Unique(Candidate.SourceOrderIds));
			if (Candidate.InitiatorActorId.IsNone()) Candidate.InitiatorActorId = Section.SideAActorId;
			for (FName FormationId : Component)
				Candidate.RadiusKm = FMath::Max(Candidate.RadiusKm,
					ContactDistanceKm(Candidate.Center, FindFormation(FormationId)->Position));
			Candidate.Trigger = bOrderDriven ? EMilStrategicEngagementTrigger::OrderReachedDefendedArea
				: EMilStrategicEngagementTrigger::SpatialContact;
			Candidate.TriggerExplanation = bOrderDriven
				? TEXT("Aktiver Angriffsauftrag erreicht den Kontaktkorridor einer gegnerischen Zuweisung")
				: FString::Printf(TEXT("Gegnerische einsatzfaehige Zuweisungen haben %.2f km Mindestabstand"),
					Candidate.ClosestDistanceKm);
			const FMilStrategicActorState* SideAState = FindActorState(Section.SideAActorId);
			const FMilStrategicActorState* SideBState = FindActorState(Section.SideBActorId);
			Candidate.Status = (SideAState && SideAState->ControlMode == EMilStrategicControlMode::Human)
				|| (SideBState && SideBState->ControlMode == EMilStrategicControlMode::Human)
				? EMilStrategicEngagementStatus::AwaitingDecision
				: EMilStrategicEngagementStatus::Candidate;
			Candidates.Add(Candidate.Id, MoveTemp(Candidate));
		}
	}

	int32 Changes = 0;
	TArray<FName> CandidateIds;
	Candidates.GetKeys(CandidateIds);
	CandidateIds.Sort(FNameLexicalLess());
	for (FName CandidateId : CandidateIds)
	{
		FMilStrategicEngagement Candidate = Candidates.FindChecked(CandidateId);
		FMilStrategicEngagement* Existing = FindEngagement(CandidateId);
		if (Existing && (Existing->Status == EMilStrategicEngagementStatus::Resolving
			|| Existing->Status == EMilStrategicEngagementStatus::Completed)) continue;
		if (Existing && SameEngagementInputs(*Existing, Candidate)
			&& Existing->Status == Candidate.Status) continue;
		Candidate.Revision = Existing ? Existing->Revision + 1 : 1;
		if (Existing && Existing->Status != EMilStrategicEngagementStatus::Cancelled)
			Candidate.Status = Existing->Status;
		Candidate.ChangedAt = CurrentTime;
		Candidate.ChangeReason = Reason.TrimStartAndEnd();
		FMilStrategicEngagementRevision& Revision = EngagementRevisions.AddDefaulted_GetRef();
		Revision.EngagementId = Candidate.Id;
		Revision.Revision = Candidate.Revision;
		Revision.Type = Existing ? EMilStrategicOperationsChangeType::Updated
			: EMilStrategicOperationsChangeType::Created;
		Revision.State = Candidate;
		Revision.ChangedAt = CurrentTime;
		Revision.Reason = Candidate.ChangeReason;
		if (Existing) *Existing = MoveTemp(Candidate);
		else Engagements.Add(MoveTemp(Candidate));
		++Changes;
	}

	for (FMilStrategicEngagement& Existing : Engagements)
	{
		if (Candidates.Contains(Existing.Id)
			|| (Existing.Status != EMilStrategicEngagementStatus::Candidate
				&& Existing.Status != EMilStrategicEngagementStatus::AwaitingDecision)) continue;
		Existing.Status = EMilStrategicEngagementStatus::Cancelled;
		++Existing.Revision;
		Existing.ChangedAt = CurrentTime;
		Existing.ChangeReason = Reason.TrimStartAndEnd();
		FMilStrategicEngagementRevision& Revision = EngagementRevisions.AddDefaulted_GetRef();
		Revision.EngagementId = Existing.Id;
		Revision.Revision = Existing.Revision;
		Revision.Type = EMilStrategicOperationsChangeType::Cancelled;
		Revision.State = Existing;
		Revision.ChangedAt = CurrentTime;
		Revision.Reason = Existing.ChangeReason;
		++Changes;
	}
	OperationsPackageRevision = Operations.PackageRevision;
	return Changes;
}

bool FMilWorldMapSession::DecideEngagementResolution(const FMilStrategicForcePackage& Forces,
	FName RequestingActorId, EMilStrategicControlMode RequestingMode, FName EngagementId,
	EMilStrategicBattleResolutionMode ResolutionMode, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	FMilStrategicEngagement* Engagement = FindEngagement(EngagementId);
	const FMilStrategicActorState* ActorState = FindActorState(RequestingActorId);
	if (!Engagement || Engagement->Revision != ExpectedRevision)
		return Fail(TEXT("Gefechtskandidat besitzt nicht die erwartete Revision"));
	if (!Forces.FindActor(RequestingActorId) || !ActorState || ActorState->ControlMode != RequestingMode
		|| (RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| (Engagement->SideAActorId != RequestingActorId && Engagement->SideBActorId != RequestingActorId))
		return Fail(TEXT("Gefechtsentscheidung ist fuer diesen Akteur nicht autorisiert"));
	if (Engagement->Status != EMilStrategicEngagementStatus::Candidate
		&& Engagement->Status != EMilStrategicEngagementStatus::AwaitingDecision)
		return Fail(TEXT("Gefechtskandidat wartet nicht auf eine Aufloesungsentscheidung"));
	if (Reason.TrimStartAndEnd().IsEmpty()) return Fail(TEXT("Gefechtsentscheidung benoetigt eine Begruendung"));
	Engagement->ResolutionMode = ResolutionMode;
	Engagement->Status = EMilStrategicEngagementStatus::Resolving;
	++Engagement->Revision;
	Engagement->ChangedAt = CurrentTime;
	Engagement->ChangeReason = Reason.TrimStartAndEnd();
	FMilStrategicEngagementRevision& Revision = EngagementRevisions.AddDefaulted_GetRef();
	Revision.EngagementId = Engagement->Id;
	Revision.Revision = Engagement->Revision;
	Revision.Type = EMilStrategicOperationsChangeType::StatusChanged;
	Revision.State = *Engagement;
	Revision.RequestingActorId = RequestingActorId;
	Revision.ChangedAt = CurrentTime;
	Revision.Reason = Engagement->ChangeReason;
	return true;
}
