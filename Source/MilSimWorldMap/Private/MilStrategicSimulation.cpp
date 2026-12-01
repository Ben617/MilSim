#include "MilStrategicSimulation.h"

#include "JsonObjectConverter.h"
#include "Misc/Base64.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"

namespace
{
	const FName RuntimeForcePackageId(TEXT("force-package:synthetic-runtime"));
	const FName RuntimeBattalionStructureId(TEXT("structure:synthetic:runtime-battalion"));
	const FName LegacyBattalionStructureId(TEXT("structure:legacy:wk2-battalion"));
	const FName ResourceTransactionsPropertyName(
		GET_MEMBER_NAME_CHECKED(FMilWorldMapSession, ResourceTransactions));

	TSharedPtr<FJsonValue> ExportSessionProperty(FProperty* Property, const void* Value)
	{
		if (!Property || Property->GetFName() != ResourceTransactionsPropertyName) return nullptr;
		const TArray<FMilStrategicResourceTransaction>& Transactions =
			*static_cast<const TArray<FMilStrategicResourceTransaction>*>(Value);
		TArray<TSharedPtr<FJsonValue>> Rows;
		Rows.Reserve(Transactions.Num());
		for (const FMilStrategicResourceTransaction& Transaction : Transactions)
		{
			const FString Row = FString::Printf(
				TEXT("%s|%d|%d|%s|%s|%lld|%lld|%lld|%lld|%d|%s|%s|%lld|%s"),
				*Transaction.Id.ToString(), static_cast<int32>(Transaction.Type),
				static_cast<int32>(Transaction.ContainerType), *Transaction.ContainerId.ToString(),
				*Transaction.ResourceId.ToString(), Transaction.PreviousQuantity, Transaction.NewQuantity,
				Transaction.PreviousReservedQuantity, Transaction.NewReservedQuantity, Transaction.Revision,
				*Transaction.RequestingActorId.ToString(), *Transaction.RelatedTransactionId.ToString(),
				Transaction.ChangedAt.GetTicks(), *FBase64::Encode(Transaction.Reason));
			Rows.Add(MakeShared<FJsonValueString>(Row));
		}
		return MakeShared<FJsonValueArray>(MoveTemp(Rows));
	}

	bool ImportSessionProperty(const TSharedPtr<FJsonValue>& JsonValue, FProperty* Property, void* Value)
	{
		if (!Property || Property->GetFName() != ResourceTransactionsPropertyName || !JsonValue.IsValid()
			|| JsonValue->Type != EJson::Array) return false;
		const TArray<TSharedPtr<FJsonValue>>& Rows = JsonValue->AsArray();
		// Format 13 and older used the generic object representation. Returning false
		// delegates those rows to FJsonObjectConverter and keeps saves backward compatible.
		if (!Rows.IsEmpty() && Rows[0]->Type == EJson::Object) return false;
		TArray<FMilStrategicResourceTransaction> Parsed;
		Parsed.Reserve(Rows.Num());
		for (const TSharedPtr<FJsonValue>& RowValue : Rows)
		{
			if (!RowValue.IsValid()) return false;
			if (RowValue->Type == EJson::String)
			{
				TArray<FString> Cells;
				RowValue->AsString().ParseIntoArray(Cells, TEXT("|"), false);
				if (Cells.Num() != 14) return false;
				FMilStrategicResourceTransaction& Transaction = Parsed.AddDefaulted_GetRef();
				Transaction.Id = FName(*Cells[0]);
				Transaction.Type = static_cast<EMilStrategicResourceTransactionType>(FCString::Atoi(*Cells[1]));
				Transaction.ContainerType = static_cast<EMilStrategicResourceContainerType>(FCString::Atoi(*Cells[2]));
				Transaction.ContainerId = FName(*Cells[3]);
				Transaction.ResourceId = FName(*Cells[4]);
				Transaction.PreviousQuantity = FCString::Atoi64(*Cells[5]);
				Transaction.NewQuantity = FCString::Atoi64(*Cells[6]);
				Transaction.PreviousReservedQuantity = FCString::Atoi64(*Cells[7]);
				Transaction.NewReservedQuantity = FCString::Atoi64(*Cells[8]);
				Transaction.Revision = FCString::Atoi(*Cells[9]);
				Transaction.RequestingActorId = FName(*Cells[10]);
				Transaction.RelatedTransactionId = FName(*Cells[11]);
				Transaction.ChangedAt = FDateTime(FCString::Atoi64(*Cells[12]));
				if (!FBase64::Decode(Cells[13], Transaction.Reason)) return false;
				continue;
			}
			if (RowValue->Type != EJson::Array) return false;
			const TArray<TSharedPtr<FJsonValue>>& Cells = RowValue->AsArray();
			if (Cells.Num() != 14) return false;
			FMilStrategicResourceTransaction& Transaction = Parsed.AddDefaulted_GetRef();
			Transaction.Id = FName(*Cells[0]->AsString());
			Transaction.Type = static_cast<EMilStrategicResourceTransactionType>(
				FMath::RoundToInt(Cells[1]->AsNumber()));
			Transaction.ContainerType = static_cast<EMilStrategicResourceContainerType>(
				FMath::RoundToInt(Cells[2]->AsNumber()));
			Transaction.ContainerId = FName(*Cells[3]->AsString());
			Transaction.ResourceId = FName(*Cells[4]->AsString());
			Transaction.PreviousQuantity = FCString::Atoi64(*Cells[5]->AsString());
			Transaction.NewQuantity = FCString::Atoi64(*Cells[6]->AsString());
			Transaction.PreviousReservedQuantity = FCString::Atoi64(*Cells[7]->AsString());
			Transaction.NewReservedQuantity = FCString::Atoi64(*Cells[8]->AsString());
			Transaction.Revision = FMath::RoundToInt(Cells[9]->AsNumber());
			Transaction.RequestingActorId = FName(*Cells[10]->AsString());
			Transaction.RelatedTransactionId = FName(*Cells[11]->AsString());
			Transaction.ChangedAt = FDateTime(FCString::Atoi64(*Cells[12]->AsString()));
			Transaction.Reason = Cells[13]->AsString();
		}
		*static_cast<TArray<FMilStrategicResourceTransaction>*>(Value) = MoveTemp(Parsed);
		return true;
	}

	bool SessionJsonToStruct(const FString& Json, FMilWorldMapSession& OutSession)
	{
		const FJsonObjectConverter::CustomImportCallback ImportCallback =
			FJsonObjectConverter::CustomImportCallback::CreateStatic(&ImportSessionProperty);
		return FJsonObjectConverter::JsonObjectStringToUStruct(
			Json, &OutSession, 0, 0, false, nullptr, &ImportCallback);
	}

	bool AreDiplomaticMetricsValid(bool bKnown, double Trust, double Tension, double Threat)
	{
		return !bKnown || (Trust >= 0.0 && Trust <= 1.0 && Tension >= 0.0 && Tension <= 1.0
			&& Threat >= 0.0 && Threat <= 1.0);
	}

	bool SamePersonnelStateValues(const FMilStrategicPersonnelCategoryState& A,
		const FMilStrategicPersonnelCategoryState& B)
	{
		return A.CategoryId == B.CategoryId && A.bKnown == B.bKnown
			&& A.Authorized == B.Authorized && A.Assigned == B.Assigned
			&& A.Deployable == B.Deployable && A.Wounded == B.Wounded
			&& A.Unavailable == B.Unavailable && A.InTraining == B.InTraining
			&& A.ReplacementPending == B.ReplacementPending && A.DataQuality == B.DataQuality
			&& A.Revision == B.Revision;
	}

	bool SameEquipmentStateValues(const FMilStrategicEquipmentSystemState& A,
		const FMilStrategicEquipmentSystemState& B)
	{
		return A.SystemId == B.SystemId && A.bKnown == B.bKnown
			&& A.Authorized == B.Authorized && A.Present == B.Present
			&& A.Operational == B.Operational && A.Damaged == B.Damaged
			&& A.InMaintenance == B.InMaintenance && A.AwaitingParts == B.AwaitingParts
			&& A.ReplacementPending == B.ReplacementPending && A.DataQuality == B.DataQuality
			&& A.Revision == B.Revision;
	}

	bool IsM3FormalTransitionAllowed(EMilDiplomaticFormalState From, EMilDiplomaticFormalState To)
	{
		return From == To
			|| (From == EMilDiplomaticFormalState::Peace && To == EMilDiplomaticFormalState::Conflict)
			|| (From == EMilDiplomaticFormalState::Conflict && To == EMilDiplomaticFormalState::Peace);
	}

	bool IsFormalTransitionAllowed(EMilDiplomaticFormalState From, EMilDiplomaticFormalState To)
	{
		return IsM3FormalTransitionAllowed(From, To)
			|| (From == EMilDiplomaticFormalState::Conflict && To == EMilDiplomaticFormalState::War)
			|| (From == EMilDiplomaticFormalState::Ceasefire && To == EMilDiplomaticFormalState::War)
			|| (From == EMilDiplomaticFormalState::War && To == EMilDiplomaticFormalState::Ceasefire)
			|| (From == EMilDiplomaticFormalState::Ceasefire && To == EMilDiplomaticFormalState::Peace);
	}

	const FMilTransportLink* FindLink(const FMilWorldMapDocument& Map, FName A, FName B, EMilTransportMode Mode)
	{
		return Map.TransportLinks.FindByPredicate([A, B, Mode](const FMilTransportLink& Link)
		{
			return Link.Mode == Mode && (Link.FromNodeId == A && Link.ToNodeId == B
				|| (Link.bBidirectional && Link.FromNodeId == B && Link.ToNodeId == A));
		});
	}

	FMilGeoCoordinate LerpGeo(const FMilGeoCoordinate& A, const FMilGeoCoordinate& B, double Alpha)
	{
		return FMilGeoCoordinate(FMath::Lerp(A.Latitude, B.Latitude, Alpha), FMath::Lerp(A.Longitude, B.Longitude, Alpha));
	}

	void AddEvent(FMilWorldMapSession& Session, const FMilStrategicFormation& Formation, FName Type, const TCHAR* Message)
	{
		FMilStrategicEvent& Event = Session.Events.AddDefaulted_GetRef();
		Event.Time = Session.CurrentTime;
		Event.FormationId = Formation.Id;
		Event.EventType = Type;
		Event.Message = Message;
	}

	FMilPoliticalEvent& AddPoliticalEvent(FMilWorldMapSession& Session, FName Type,
		const TArray<FName>& ActorIds, const FString& Message, const FString& Reason,
		FName RelationId = NAME_None, FName AgreementId = NAME_None,
		FName ProposalId = NAME_None, FName GoalId = NAME_None, int32 Revision = 1)
	{
		FMilPoliticalEvent& Event = Session.PoliticalEvents.AddDefaulted_GetRef();
		Event.Id = FName(*FString::Printf(TEXT("political-event:%08d"), Session.PoliticalEvents.Num()));
		Event.Time = Session.CurrentTime;
		Event.EventType = Type;
		Event.ActorIds = ActorIds;
		Event.RelationId = RelationId;
		Event.AgreementId = AgreementId;
		Event.ProposalId = ProposalId;
		Event.GoalId = GoalId;
		Event.Revision = Revision;
		Event.Reason = Reason;
		Event.Message = Message;
		return Event;
	}

	bool ApplyFormalTransition(FMilWorldMapSession& Session, FMilDiplomaticRelationState& Relation,
		FName RequestingActorId, EMilDiplomaticFormalState NewFormalState,
		EMilDiplomaticAttitude NewAttitude, FName EventType,
		const FString& Message, const FString& Reason)
	{
		if (!IsFormalTransitionAllowed(Relation.FormalState, NewFormalState)
			|| Relation.FormalState == NewFormalState || Reason.TrimStartAndEnd().IsEmpty()) return false;
		FMilDiplomaticRelationChange& Change = Session.DiplomaticRelationChanges.AddDefaulted_GetRef();
		Change.RelationId = Relation.RelationId;
		Change.Revision = Relation.Revision + 1;
		Change.RequestingActorId = RequestingActorId;
		Change.PreviousFormalState = Relation.FormalState;
		Change.NewFormalState = NewFormalState;
		Change.PreviousAttitude = Relation.Attitude;
		Change.NewAttitude = NewAttitude;
		Change.bPreviousMetricsKnown = Relation.bMetricsKnown;
		Change.bNewMetricsKnown = Relation.bMetricsKnown;
		Change.PreviousTrust = Relation.Trust;
		Change.NewTrust = Relation.Trust;
		Change.PreviousTension = Relation.Tension;
		Change.NewTension = Relation.Tension;
		Change.PreviousThreat = Relation.Threat;
		Change.NewThreat = Relation.Threat;
		Change.ChangedAt = Session.CurrentTime;
		Change.Reason = Reason.TrimStartAndEnd();
		Relation.FormalState = NewFormalState;
		Relation.Attitude = NewAttitude;
		Relation.Revision = Change.Revision;
		Relation.ChangedAt = Change.ChangedAt;
		Relation.ChangeReason = Change.Reason;
		FMilPoliticalEvent& Event = AddPoliticalEvent(Session, EventType,
			{Relation.ActorAId, Relation.ActorBId}, Message, Change.Reason,
			Relation.RelationId, NAME_None, NAME_None, NAME_None, Relation.Revision);
		Change.PoliticalEventId = Event.Id;
		return true;
	}

	bool PointInPolygons(const FMilGeoCoordinate& Point, const TArray<FMilGeoPolygon>& Polygons)
	{
		for (const FMilGeoPolygon& Polygon : Polygons)
		{
			if (!MilSim::WorldMap::PointInRing(Point, Polygon.Outer.Points)) continue;
			bool bHole = false;
			for (const FMilGeoRing& Hole : Polygon.Holes) bHole |= MilSim::WorldMap::PointInRing(Point, Hole.Points);
			if (!bHole) return true;
		}
		return false;
	}

	FMilGeoPolygon MakeRectangle(const FMilGeoCoordinate& Center, double HalfLatitude, double HalfLongitude)
	{
		FMilGeoPolygon Polygon;
		Polygon.Outer.Points = {
			FMilGeoCoordinate(Center.Latitude - HalfLatitude, Center.Longitude - HalfLongitude),
			FMilGeoCoordinate(Center.Latitude - HalfLatitude, Center.Longitude + HalfLongitude),
			FMilGeoCoordinate(Center.Latitude + HalfLatitude, Center.Longitude + HalfLongitude),
			FMilGeoCoordinate(Center.Latitude + HalfLatitude, Center.Longitude - HalfLongitude),
			FMilGeoCoordinate(Center.Latitude - HalfLatitude, Center.Longitude - HalfLongitude)
		};
		return Polygon;
	}
}

bool FMilStrategicFormationCondition::Validate(FName FormationId, TArray<FString>& OutErrors) const
{
	bool bValid = Revision >= 1 && ChangedAt.GetTicks() > 0;
	if (Personnel.bKnown)
	{
		bValid &= Personnel.Authorized >= 0 && Personnel.Assigned >= 0 && Personnel.Deployable >= 0
			&& Personnel.Unavailable >= 0 && Personnel.Assigned <= Personnel.Authorized
			&& Personnel.Deployable <= Personnel.Assigned && Personnel.Unavailable <= Personnel.Assigned
			&& Personnel.Deployable + Personnel.Unavailable <= Personnel.Assigned;
	}
	TSet<FName> PersonnelCategoryIds;
	for (const FMilStrategicPersonnelCategoryState& State : PersonnelCategories)
	{
		FString PersonnelError;
		if (PersonnelCategoryIds.Contains(State.CategoryId) || !State.Validate(&PersonnelError))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Personalgruppenstatus fuer Verband %s: %s"),
				*FormationId.ToString(), *PersonnelError));
			bValid = false;
		}
		PersonnelCategoryIds.Add(State.CategoryId);
	}
	TSet<FName> EquipmentCategories;
	for (const FMilStrategicEquipmentState& Item : Equipment)
	{
		bool bItemValid = !Item.CategoryId.IsNone() && !EquipmentCategories.Contains(Item.CategoryId);
		if (Item.bKnown)
		{
			bItemValid &= Item.Authorized >= 0 && Item.Present >= 0 && Item.Operational >= 0
				&& Item.InMaintenance >= 0 && Item.Present <= Item.Authorized
				&& Item.Operational <= Item.Present && Item.InMaintenance <= Item.Present
				&& Item.Operational + Item.InMaintenance <= Item.Present;
		}
		bValid &= bItemValid;
		EquipmentCategories.Add(Item.CategoryId);
	}
	TSet<FName> EquipmentSystemIds;
	for (const FMilStrategicEquipmentSystemState& State : EquipmentSystems)
	{
		FString EquipmentError;
		if (EquipmentSystemIds.Contains(State.SystemId) || !State.Validate(&EquipmentError))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Ausruestungssystemstatus fuer Verband %s: %s"),
				*FormationId.ToString(), *EquipmentError));
			bValid = false;
		}
		EquipmentSystemIds.Add(State.SystemId);
	}
	FString ReadinessError;
	if (!ReadinessBase.Validate(&ReadinessError))
	{
		OutErrors.Add(FString::Printf(TEXT("Ungueltige Bereitschaftsgrundwerte fuer Verband %s: %s"),
			*FormationId.ToString(), *ReadinessError));
		bValid = false;
	}
	if (bReadinessKnown)
	{
		bValid &= Training >= 0.0 && Training <= 1.0 && Experience >= 0.0 && Experience <= 1.0
			&& Morale >= 0.0 && Morale <= 1.0 && Readiness >= 0.0 && Readiness <= 1.0;
	}
	if (Availability == EMilStrategicAvailability::Reserve
		|| Availability == EMilStrategicAvailability::Mobilizing)
	{
		bValid &= EarliestAvailability.GetTicks() > 0;
	}
	if (!bValid)
	{
		OutErrors.Add(FString::Printf(TEXT("Ungueltiger Soll-/Istzustand fuer Verband %s"), *FormationId.ToString()));
	}
	return bValid;
}

void FMilWorldMapSession::Initialize(const FMilWorldMapDocument& Map, int32 FormationCount)
{
	FormatVersion = LatestFormatVersion;
	MapPackageId = Map.PackageId;
	MapPackageRevision = Map.PackageRevision;
	ForcePackageId = RuntimeForcePackageId;
	ForcePackageRevision = TEXT("wk3-m1-runtime");
	PoliticsPackageId = NAME_None;
	PoliticsPackageRevision.Reset();
	CurrentTime = FDateTime(2022, 1, 1, 6, 0);
	bPaused = false;
	FreePlay = FMilFreePlaySessionContract();
	Campaign = FMilCampaignSessionContract();
	StrategicStepRevision = 0;
	StrategicStepHistory.Reset();
	FreePlayStrategicAIDecisions.Reset();
	FrontLines = Map.FrontLines;
	TerritorialClaims = Map.TerritorialClaims;
	ControlAreas = Map.ControlAreas;
	BoundaryRevisions = Map.BoundaryRevisions;
	InfrastructureStates.Reset();
	ActorStates.Reset();
	for (const FMilInfrastructureNode& Node : Map.InfrastructureNodes)
	{
		FMilInfrastructureStatus& Status = InfrastructureStates.AddDefaulted_GetRef();
		Status.ObjectId = Node.Id;
		Status.bTransportLink = false;
		const FMilWorldMapRegion* Region = Map.FindRegion(Node.RegionId);
		Status.ControllerStateId = Region ? Region->StateId : NAME_None;
		Status.ChangedAt = CurrentTime;
	}
	for (const FMilTransportLink& Link : Map.TransportLinks)
	{
		FMilInfrastructureStatus& Status = InfrastructureStates.AddDefaulted_GetRef();
		Status.ObjectId = Link.Id;
		Status.bTransportLink = true;
		const FMilInfrastructureNode* FromNode = Map.FindNode(Link.FromNodeId);
		const FMilWorldMapRegion* Region = FromNode ? Map.FindRegion(FromNode->RegionId) : nullptr;
		Status.ControllerStateId = Region ? Region->StateId : NAME_None;
		Status.Condition = Link.bBlocked ? EMilInfrastructureCondition::Blocked : EMilInfrastructureCondition::Intact;
		Status.RemainingCapacityFactor = Link.bBlocked ? 0.0 : 1.0;
		Status.ChangedAt = CurrentTime;
	}
	Formations.Reset();
	SubordinationChanges.Reset();
	Events.Reset();
	DiplomaticRelations.Reset();
	DiplomaticRelationChanges.Reset();
	DiplomaticAgreements.Reset();
	DiplomaticAgreementChanges.Reset();
	PoliticalGoals.Reset();
	DiplomaticProposals.Reset();
	PoliticalEvents.Reset();
	PoliticalAIDecisions.Reset();
	if (Map.InfrastructureNodes.IsEmpty()) return;
	FormationCount = FMath::Max(0, FormationCount);
	for (int32 Index = 0; Index < FormationCount; ++Index)
	{
		const FMilInfrastructureNode& Node = Map.InfrastructureNodes[Index % Map.InfrastructureNodes.Num()];
		const FMilWorldMapRegion* Region = Map.FindRegion(Node.RegionId);
		FMilStrategicFormation& Formation = Formations.AddDefaulted_GetRef();
		Formation.Id = FName(*FString::Printf(TEXT("Bn.%03d"), Index + 1));
		Formation.StructureDefinitionId = RuntimeBattalionStructureId;
		Formation.DisplayName = FString::Printf(TEXT("%d. Bataillon"), Index + 1);
		Formation.StateId = Region ? Region->StateId : NAME_None;
		Formation.Position = Node.Position;
		Formation.CurrentNodeId = Node.Id;
		Formation.SpeedKph = 30.0 + (Index % 4) * 5.0;
		Formation.Condition.Revision = 1;
		Formation.Condition.ChangedAt = CurrentTime;
		Formation.Condition.ChangeReason = TEXT("Synthetischer Ausgangszustand");
	}
}

void FMilWorldMapSession::InitializeActorStates(const FMilStrategicForcePackage& Forces,
	EMilStrategicControlMode DefaultMode)
{
	ActorStates.Reset();
	for (const FMilStrategicActorDefinition& Actor : Forces.Actors)
	{
		FMilStrategicActorState& State = ActorStates.AddDefaulted_GetRef();
		State.ActorId = Actor.Id;
		State.ControlMode = Actor.AllowedControlModes.Contains(DefaultMode)
			? DefaultMode
			: (Actor.AllowedControlModes.IsEmpty() ? EMilStrategicControlMode::Inactive : Actor.AllowedControlModes[0]);
		State.ActiveGoalProfileId = Actor.StrategicGoalProfileIds.IsEmpty()
			? NAME_None
			: Actor.StrategicGoalProfileIds[0];
		State.ChangedAt = CurrentTime;
		State.ChangeReason = TEXT("Akteurszustand initialisiert");
		State.NextPoliticalPlanningAt = CurrentTime;
		State.NextLogisticsPlanningAt = CurrentTime;
	}
}

void FMilWorldMapSession::InitializeFormationsFromPackage(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces)
{
	Initialize(Map, 0);
	ForcePackageId = Forces.PackageId;
	ForcePackageRevision = Forces.PackageRevision;
	InitializeActorStates(Forces);
	for (const FMilStrategicFormationDefinition& Definition : Forces.Formations)
	{
		if (static_cast<int32>(Definition.Echelon) < static_cast<int32>(EMilStrategicEchelon::Battalion)
			|| Definition.Status == EMilStrategicFormationStatus::Disbanded) continue;
		const FMilInfrastructureNode* Node = Map.FindNode(Definition.HomeNodeId);
		const FMilStrategicActorDefinition* Actor = Forces.FindActor(Definition.ActorId);
		if (!Node || !Actor) continue;
		FMilStrategicFormation& Formation = Formations.AddDefaulted_GetRef();
		Formation.Id = Definition.Id;
		Formation.FormationDefinitionId = Definition.Id;
		Formation.ActorId = Definition.ActorId;
		Formation.StructureDefinitionId = Definition.StructureId;
		Formation.DisplayName = Definition.DisplayName;
		Formation.Echelon = Definition.Echelon;
		Formation.Position = Node->Position;
		Formation.CurrentNodeId = Node->Id;
		Formation.SpeedKph = 35.0;
		Formation.Condition.Revision = 1;
		Formation.Condition.ChangedAt = CurrentTime;
		Formation.Condition.ChangeReason = TEXT("Aus Streitkraeftepaket initialisiert; Werte unbekannt");
		switch (Definition.Status)
		{
		case EMilStrategicFormationStatus::Reserve:
			Formation.Condition.Availability = EMilStrategicAvailability::Reserve;
			Formation.Condition.EarliestAvailability = CurrentTime;
			break;
		case EMilStrategicFormationStatus::Mobilizing:
			Formation.Condition.Availability = EMilStrategicAvailability::Mobilizing;
			Formation.Condition.EarliestAvailability = CurrentTime;
			break;
		case EMilStrategicFormationStatus::Disbanded:
			Formation.Condition.Availability = EMilStrategicAvailability::Unavailable;
			break;
		default:
			Formation.Condition.Availability = EMilStrategicAvailability::Active;
			break;
		}
		if (!Actor->StateId.IsNone()) Formation.StateId = Actor->StateId;
		else if (const FMilWorldMapRegion* Region = Map.FindRegion(Node->RegionId)) Formation.StateId = Region->StateId;
	}
}

void FMilWorldMapSession::InitializePoliticsFromPackage(const FMilStrategicPoliticsPackage& Politics)
{
	PoliticsPackageId = Politics.PackageId;
	PoliticsPackageRevision = Politics.PackageRevision;
	DiplomaticRelations.Reset();
	DiplomaticRelationChanges.Reset();
	DiplomaticAgreements.Reset();
	DiplomaticAgreementChanges.Reset();
	PoliticalGoals.Reset();
	DiplomaticProposals.Reset();
	PoliticalEvents.Reset();
	PoliticalAIDecisions.Reset();
	for (const FMilDiplomaticRelationSeed& Seed : Politics.RelationSeeds)
	{
		FMilDiplomaticRelationState& Relation = DiplomaticRelations.AddDefaulted_GetRef();
		Relation.RelationId = Seed.Id;
		Relation.ActorAId = Seed.ActorAId;
		Relation.ActorBId = Seed.ActorBId;
		Relation.FormalState = Seed.FormalState;
		Relation.Attitude = Seed.Attitude;
		Relation.bMetricsKnown = Seed.bMetricsKnown;
		Relation.Trust = Seed.Trust;
		Relation.Tension = Seed.Tension;
		Relation.Threat = Seed.Threat;
		Relation.DataQuality = Seed.DataQuality;
		Relation.Revision = 1;
		Relation.ChangedAt = CurrentTime;
		Relation.ChangeReason = TEXT("Aus Politikpaket initialisiert");
	}
}

void FMilWorldMapSession::InitializeLogisticsFromPackage(const FMilStrategicLogisticsPackage& Logistics)
{
	LogisticsPackageId = Logistics.PackageId;
	LogisticsPackageRevision = Logistics.PackageRevision;
	StrategicStockpiles.Reset(Logistics.StockpileSeeds.Num());
	FormationSupplyStates.Reset(Logistics.FormationSupplySeeds.Num());
	ResourceTransactions.Reset();
	SupplyOrders.Reset();
	Shipments.Reset();
	LogisticsDisruptions.Reset();
	LogisticsEvents.Reset();
	ProductionOrders.Reset();
	RestorationTasks.Reset();
	LogisticsAIDecisions.Reset();
	for (const FMilStrategicStockpileSeed& Seed : Logistics.StockpileSeeds)
	{
		FMilStrategicStockpileState& State = StrategicStockpiles.AddDefaulted_GetRef();
		State.Id = Seed.Id;
		State.NodeId = Seed.NodeId;
		State.OwnerActorId = Seed.OwnerActorId;
		State.CapacityKilograms = Seed.CapacityKilograms;
		State.CapacityCubicMeters = Seed.CapacityCubicMeters;
		State.Inventory.bAmountsKnown = Seed.bAmountsKnown;
		State.Inventory.Amounts = Seed.Amounts;
		State.Inventory.Revision = 1;
		State.Inventory.ChangedAt = CurrentTime;
		State.Inventory.ChangeReason = TEXT("Aus Logistikpaket initialisiert");
	}
	for (const FMilStrategicFormationSupplySeed& Seed : Logistics.FormationSupplySeeds)
	{
		FMilStrategicFormationSupplyState& State = FormationSupplyStates.AddDefaulted_GetRef();
		State.FormationId = Seed.FormationId;
		State.ProfileId = Seed.ProfileId;
		State.Inventory.bAmountsKnown = Seed.bAmountsKnown;
		State.Inventory.Amounts = Seed.Amounts;
		State.Inventory.Revision = 1;
		State.Inventory.ChangedAt = CurrentTime;
		State.Inventory.ChangeReason = TEXT("Aus Logistikpaket initialisiert");
	}
	InitializeTransportPoolsFromPackage(Logistics);
	RefreshSupplyDemands(Logistics);
}

void FMilWorldMapSession::InitializeTransportPoolsFromPackage(const FMilStrategicLogisticsPackage& Logistics)
{
	TransportPools.Reset();
	CapacityReservations.Reset();
	for (const FMilStrategicTransportPoolSeed& Seed : Logistics.TransportPoolSeeds)
	{
		FMilStrategicTransportPoolState& Pool = TransportPools.AddDefaulted_GetRef();
		Pool.Id = Seed.Id;
		Pool.OwnerActorId = Seed.OwnerActorId;
		Pool.HomeNodeId = Seed.HomeNodeId;
		Pool.Mode = Seed.Mode;
		Pool.CapacityKilogramsPerHour = Seed.CapacityKilogramsPerHour;
		Pool.CapacityCubicMetersPerHour = Seed.CapacityCubicMetersPerHour;
		Pool.bAvailable = true;
		Pool.Revision = 1;
		Pool.ChangedAt = CurrentTime;
		Pool.ChangeReason = TEXT("Aus Logistikpaket initialisiert");
	}
}

bool FMilWorldMapSession::InitializeRegionalPoliticalSlice(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	FString* OutError)
{
	InitializeFormationsFromPackage(Map, Forces);
	InitializePoliticsFromPackage(Politics);
	FString Error;
	auto Require = [OutError, &Error](bool bResult)
	{
		if (!bResult && OutError) *OutError = Error;
		return bResult;
	};
	if (!Require(AddFictionalTrainingOverlay(Map, &Error))) return false;
	if (!Require(SetActorControlMode(Forces, TEXT("actor:exercise:blue"),
		EMilStrategicControlMode::Human, TEXT("WK4 regionaler Standardspieler"), &Error))) return false;
	if (!Require(SetActorControlMode(Forces, TEXT("actor:exercise:red"),
		EMilStrategicControlMode::AI, TEXT("WK4 regionaler Politikcontroller"), &Error))) return false;
	if (!Require(UpdateDiplomaticRelation(Forces, TEXT("actor:exercise:blue"),
		EMilStrategicControlMode::Human, TEXT("actor:state:de"),
		EMilDiplomaticFormalState::Conflict, EMilDiplomaticAttitude::Wary,
		true, 0.25, 0.75, 0.65, TEXT("Fiktive WK4-M3 Uebungslage"), &Error))) return false;
	FMilStrategicAccessClause AccessClause;
	AccessClause.GrantingActorId = TEXT("actor:state:de");
	AccessClause.BeneficiaryActorId = TEXT("actor:exercise:blue");
	AccessClause.AllowedDomains.Add(EMilStrategicDomain::Land);
	AccessClause.Purpose = TEXT("Fiktive WK4-M4 Uebungslage");
	if (!Require(ActivateDiplomaticAgreement(Map, Forces, Politics,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("agreement:fictional:blue-de-access"), TEXT("agreement-template:military-access"),
		{TEXT("actor:exercise:blue"), TEXT("actor:state:de")}, {AccessClause}, FDateTime(),
		TEXT("Fiktiver militaerischer Zugang fuer WK4-M4"), &Error))) return false;
	if (!Require(SetPoliticalGoal(Forces, Politics, TEXT("actor:exercise:blue"),
		EMilStrategicControlMode::Human, TEXT("goal:fictional:blue-gain-access"),
		EMilPoliticalGoalType::GainAccess, TEXT("actor:state:de"), 0.8, 0.25,
		CurrentTime + FTimespan::FromDays(30), TEXT("Fiktives WK4-M5 Zugangsziel"), &Error))) return false;
	if (!Require(CreateDiplomaticProposal(Map, Forces, Politics,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("proposal:fictional:blue-red-non-aggression"), {TEXT("actor:exercise:red")},
		TEXT("agreement-template:non-aggression"), {}, CurrentTime + FTimespan::FromHours(72),
		TEXT("Fiktives WK4-M5 Nichtangriffsangebot"), &Error))) return false;
	if (!Require(SetPoliticalGoal(Forces, Politics, TEXT("actor:exercise:red"),
		EMilStrategicControlMode::AI, TEXT("goal:fictional:red-preserve-peace"),
		EMilPoliticalGoalType::PreservePeace, TEXT("actor:exercise:blue"), 1.0, 0.0,
		CurrentTime + FTimespan::FromDays(30), TEXT("Fiktives WK4-M7 Friedensziel"), &Error))) return false;
	Error = TEXT("Fiktive WK4-M7 KI-Entscheidung wurde nicht ausgefuehrt");
	if (!Require(RunPoliticalAI(Map, Forces, Politics, 37, 12) == 1)) return false;
	if (!Require(UpdateDiplomaticRelation(Forces, TEXT("actor:exercise:blue"),
		EMilStrategicControlMode::Human, TEXT("actor:state:pl"),
		EMilDiplomaticFormalState::Conflict, EMilDiplomaticAttitude::Hostile,
		true, 0.1, 0.9, 0.85, TEXT("Fiktive WK4-M6 Konfliktlage"), &Error))) return false;
	if (!Require(DeclareWar(Forces, Politics, TEXT("actor:exercise:blue"),
		EMilStrategicControlMode::Human, TEXT("actor:state:pl"),
		TEXT("Fiktive WK4-M6 Kriegserklaerung"), &Error))) return false;
	if (!Require(CreateDiplomaticProposal(Map, Forces, Politics,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("proposal:fictional:blue-pl-ceasefire"), {TEXT("actor:state:pl")},
		TEXT("agreement-template:ceasefire"), {}, CurrentTime + FTimespan::FromHours(48),
		TEXT("Fiktives WK4-M6 Waffenstillstandsangebot"), &Error))) return false;
	TArray<FString> Errors;
	if (!Validate(Map, Forces, Politics, Errors))
	{
		if (OutError) *OutError = FString::Join(Errors, TEXT("; "));
		return false;
	}
	return true;
}

bool FMilWorldMapSession::InitializeRegionalLogisticsSlice(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, FString* OutError)
{
	FString Error;
	auto Require = [OutError, &Error](bool bResult)
	{
		if (!bResult && OutError) *OutError = Error;
		return bResult;
	};
	if (!InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error))
	{
		if (OutError) *OutError = Error;
		return false;
	}
	InitializeLogisticsFromPackage(Logistics);

	const FName BlueActor = TEXT("actor:exercise:blue");
	const FName BlueDepot = TEXT("stockpile:exercise:blue:central");
	const FName BlueSite = TEXT("logistics-site:exercise:blue:central");
	FMilStrategicAccessClause TransitClause;
	TransitClause.GrantingActorId = TEXT("actor:state:de");
	TransitClause.BeneficiaryActorId = BlueActor;
	TransitClause.AllowedDomains.Add(EMilStrategicDomain::Land);
	TransitClause.AllowedTransportModes = {EMilTransportMode::Road, EMilTransportMode::Rail,
		EMilTransportMode::Water, EMilTransportMode::Air};
	TransitClause.Purpose = TEXT("Fiktiver WK5-M8 Logistiktransit");
	if (!Require(ActivateDiplomaticAgreement(Map, Forces, Politics, BlueActor,
		EMilStrategicControlMode::Human, TEXT("agreement:fictional:blue-de-wk5-m8-transit"),
		TEXT("agreement-template:transit"), {BlueActor, TEXT("actor:state:de")},
		{TransitClause}, FDateTime(), TEXT("Fiktiver Logistiktransit fuer WK5-M8"), &Error))) return false;
	const FMilStrategicStockpileState* Depot = FindStrategicStockpile(BlueDepot);
	const FMilStrategicLogisticsSiteDefinition* Site = Logistics.FindSite(BlueSite);
	const FMilStrategicFormation* Destination = Formations.FindByPredicate(
		[BlueActor, Depot](const FMilStrategicFormation& Formation)
		{
			return Depot && Formation.ActorId == BlueActor && Formation.CurrentNodeId != Depot->NodeId;
		});
	if (!Depot || !Site || !Destination)
	{
		if (OutError) *OutError = TEXT("WK5-M8 benoetigt fiktives blaues Depot, Standort und erreichbares Ziel");
		return false;
	}

	FMilStrategicResourceAmount Supply;
	Supply.ResourceId = TEXT("resource:general-supply");
	Supply.Quantity = 100000;
	if (!Require(CreateSupplyOrder(Map, Forces, Politics, Logistics, BlueActor,
		EMilStrategicControlMode::Human, TEXT("supply-order:fictional:wk5-m8:blue"),
		EMilStrategicResourceContainerType::Stockpile, BlueDepot,
		EMilStrategicResourceContainerType::Formation, Destination->Id, {Supply},
		{EMilTransportMode::Road, EMilTransportMode::Rail, EMilTransportMode::Water,
			EMilTransportMode::Air}, 0.9, CurrentTime + FTimespan::FromHours(168.0),
		0, 2, TEXT("Fiktiver WK5-M8 End-to-End-Versorgungsauftrag"), &Error))) return false;

	if (!Require(CreateProductionOrder(Map, Forces, Logistics, BlueActor,
		EMilStrategicControlMode::Human, TEXT("production-order:fictional:wk5-m8:medical"),
		BlueSite, TEXT("production-recipe:exercise:medical-kits"), 2,
		TEXT("Fiktive WK5-M8 Regionalproduktion"), &Error))) return false;

	const FMilTransportLink* RepairLink = nullptr;
	for (const FMilTransportLink& Link : Map.TransportLinks)
	{
		if (Link.FromNodeId != Site->NodeId && Link.ToNodeId != Site->NodeId) continue;
		if (!RepairLink || Link.Id.ToString() < RepairLink->Id.ToString()) RepairLink = &Link;
	}
	if (!RepairLink)
	{
		if (OutError) *OutError = TEXT("WK5-M8 Logistikstandort besitzt keine reparierbare Verkehrsverbindung");
		return false;
	}
	const FMilInfrastructureStatus* ExistingStatus = FindInfrastructureStatus(RepairLink->Id, true);
	const FName ControllerStateId = ExistingStatus ? ExistingStatus->ControllerStateId : NAME_None;
	if (!Require(SetInfrastructureCondition(Map, RepairLink->Id, true,
		EMilInfrastructureCondition::Restricted, 0.5, 2.0,
		TEXT("Fiktiver WK5-M8 Instandsetzungsbedarf"), ControllerStateId))) return false;
	if (!Require(CreateRestorationTask(Map, Forces, Logistics, BlueActor,
		EMilStrategicControlMode::Human, TEXT("restoration-task:fictional:wk5-m8:blue"),
		BlueSite, RepairLink->Id, true, 1.0, 2,
		TEXT("Fiktive WK5-M8 Infrastrukturwiederherstellung"), &Error))) return false;

	FMilStrategicShipmentState* Shipment = FindShipment(TEXT("shipment:supply-order:fictional:wk5-m8:blue"));
	if (!Shipment || Shipment->RouteLegs.IsEmpty())
	{
		if (OutError) *OutError = TEXT("WK5-M8 Versorgungsauftrag besitzt keine Route");
		return false;
	}
	if (!Require(ApplyLogisticsDisruption(Map, Forces, BlueActor,
		EMilStrategicControlMode::Human, TEXT("disruption:fictional:wk5-m8:exercise"),
		Shipment->RouteLegs[0].LinkId, CurrentTime, CurrentTime + FTimespan::FromHours(6.0),
		0.75, 0.75, 0.0, TEXT("Fiktive WK5-M8 Uebungsstoerung"), &Error))) return false;

	TArray<FString> Errors;
	if (!Validate(Map, Forces, Politics, Logistics, Errors))
	{
		if (OutError) *OutError = FString::Join(Errors, TEXT("; "));
		return false;
	}
	return true;
}

int32 FMilWorldMapSession::InitializeRegionalSlice(const FMilWorldMapDocument& Map, int32 FormationCount,
	int32 MaximumOrders)
{
	Initialize(Map, FormationCount);
	TSet<FName> ConnectedNodeSet;
	for (const FMilTransportLink& Link : Map.TransportLinks)
	{
		if (Link.bBlocked || !Map.FindNode(Link.FromNodeId) || !Map.FindNode(Link.ToNodeId)) continue;
		ConnectedNodeSet.Add(Link.FromNodeId);
		if (Link.bBidirectional) ConnectedNodeSet.Add(Link.ToNodeId);
	}
	TArray<FName> ConnectedNodes = ConnectedNodeSet.Array();
	ConnectedNodes.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	if (!ConnectedNodes.IsEmpty())
	{
		for (int32 Index = 0; Index < Formations.Num(); ++Index)
		{
			FMilStrategicFormation& Formation = Formations[Index];
			const FMilInfrastructureNode* Node = Map.FindNode(ConnectedNodes[Index % ConnectedNodes.Num()]);
			if (!Node) continue;
			Formation.Position = Node->Position;
			Formation.CurrentNodeId = Node->Id;
			const FMilWorldMapRegion* Region = Map.FindRegion(Node->RegionId);
			Formation.StateId = Region ? Region->StateId : NAME_None;
		}
	}
	AddFictionalTrainingOverlay(Map);
	const int32 IssuedOrders = IssuePilotOrders(Map, MaximumOrders);
	if (!Map.TransportLinks.IsEmpty())
	{
		SetInfrastructureCondition(Map, Map.TransportLinks[0].Id, true, EMilInfrastructureCondition::Restricted,
			0.65, 18.0, TEXT("Fiktive WK2-Uebung: eingeschraenkter Verkehrskorridor"));
	}
	return IssuedOrders;
}

int32 FMilWorldMapSession::IssuePilotOrders(const FMilWorldMapDocument& Map, int32 MaximumOrders)
{
	int32 Issued = 0;
	const int32 Limit = FMath::Min(FMath::Max(0, MaximumOrders), Formations.Num());
	for (int32 FormationIndex = 0; FormationIndex < Formations.Num() && Issued < Limit; ++FormationIndex)
	{
		FMilStrategicFormation& Formation = Formations[FormationIndex];
		for (int32 Offset = 0; Offset < Map.TransportLinks.Num(); ++Offset)
		{
			const FMilTransportLink& Link = Map.TransportLinks[(FormationIndex + Offset) % Map.TransportLinks.Num()];
			if (Link.bBlocked) continue;
			FName Destination = NAME_None;
			if (Link.FromNodeId == Formation.CurrentNodeId) Destination = Link.ToNodeId;
			else if (Link.bBidirectional && Link.ToNodeId == Formation.CurrentNodeId) Destination = Link.FromNodeId;
			if (!Destination.IsNone() && IssueMove(Map, Formation.Id, Destination, Link.Mode))
			{
				++Issued;
				break;
			}
		}
	}
	return Issued;
}

bool FMilWorldMapSession::AddFictionalTrainingOverlay(const FMilWorldMapDocument& Map, FString* OutError)
{
	if (!TerritorialClaims.IsEmpty() || !ControlAreas.IsEmpty() || !FrontLines.IsEmpty()) return true;
	const FMilWorldMapRegion* Region = Map.FindRegion(TEXT("region:de:de-by"));
	if (!Region)
	{
		Region = Map.Regions.FindByPredicate([](const FMilWorldMapRegion& Candidate)
		{
			return Candidate.AdministrativeLevel == 1 && !Candidate.Polygons.IsEmpty();
		});
	}
	if (!Region)
	{
		if (OutError) *OutError = TEXT("Kein geeignetes Pilotgebiet fuer die fiktive Uebungslage");
		return false;
	}
	const FMilWorldMapState* SideA = Map.FindState(Region->StateId);
	const FMilWorldMapState* SideB = Map.States.FindByPredicate([SideA](const FMilWorldMapState& Candidate)
	{
		return SideA && Candidate.Id != SideA->Id;
	});
	if (!SideA || !SideB)
	{
		if (OutError) *OutError = TEXT("Fiktive Uebungslage benoetigt zwei Pilotstaaten");
		return false;
	}

	const FMilGeoCoordinate Center = Region->LabelPosition();
	const FMilGeoPolygon TrainingArea = MakeRectangle(Center, 0.55, 0.75);
	FMilTerritorialClaim& Claim = TerritorialClaims.AddDefaulted_GetRef();
	Claim.Id = TEXT("claim:fictional:wk2-regional-slice");
	Claim.DisplayName = TEXT("Fiktiver Uebungsanspruch WK2");
	Claim.ClaimantStateId = SideA->Id;
	Claim.SubjectRegionId = Region->Id;
	Claim.Polygons.Add(TrainingArea);
	Claim.Revision = 1;
	Claim.bFictionalScenario = true;
	Claim.SourceId = Region->SourceId;

	FMilControlArea& Control = ControlAreas.AddDefaulted_GetRef();
	Control.Id = TEXT("control:fictional:wk2-regional-slice");
	Control.DisplayName = TEXT("Fiktive Uebungskontrolle WK2");
	Control.ControllerStateId = SideB->Id;
	Control.Polygons.Add(MakeRectangle(FMilGeoCoordinate(Center.Latitude, Center.Longitude - 0.30), 0.45, 0.35));
	Control.Revision = 1;
	Control.bFictionalScenario = true;

	FMilFrontLine& Front = FrontLines.AddDefaulted_GetRef();
	Front.Id = TEXT("front:fictional:wk2-regional-slice");
	Front.SideAStateId = SideA->Id;
	Front.SideBStateId = SideB->Id;
	Front.Points = {
		FMilGeoCoordinate(Center.Latitude - 0.65, Center.Longitude),
		Center,
		FMilGeoCoordinate(Center.Latitude + 0.65, Center.Longitude)
	};
	Front.ContestedWidthKm = 18.0;
	Front.Revision = 1;

	auto AddInitialRevision = [this](FName ObjectId, EMilBoundaryLayer Layer)
	{
		FMilBoundaryRevision& Revision = BoundaryRevisions.AddDefaulted_GetRef();
		Revision.ObjectId = ObjectId;
		Revision.Layer = Layer;
		Revision.Revision = 1;
		Revision.EffectiveAt = CurrentTime;
		Revision.Reason = TEXT("Fiktive Uebungslage fuer den regionalen WK2-Vertical-Slice");
	};
	AddInitialRevision(Claim.Id, EMilBoundaryLayer::TerritorialClaim);
	AddInitialRevision(Control.Id, EMilBoundaryLayer::ControlArea);
	AddInitialRevision(Front.Id, EMilBoundaryLayer::FrontLine);
	return true;
}

bool FMilWorldMapSession::Validate(const FMilWorldMapDocument& Map, TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	FreePlay.ValidateBasic(OutErrors);
	Campaign.ValidateBasic(OutErrors);
	if (StrategicStepRevision != StrategicStepHistory.Num())
		OutErrors.Add(TEXT("Strategische Schrittrevision stimmt nicht mit der Historie ueberein"));
	FDateTime PreviousStepEnd;
	for (int32 Index = 0; Index < StrategicStepHistory.Num(); ++Index)
	{
		const FMilStrategicStepRecord& Record = StrategicStepHistory[Index];
		FString StepError;
		if (!Record.Validate(&StepError) || Record.Revision != Index + 1
			|| Record.Id != FName(*FString::Printf(TEXT("strategic-step:%08d"), Index + 1))
			|| (PreviousStepEnd.GetTicks() > 0 && Record.StartedAt != PreviousStepEnd)
			|| Record.EndedAt > CurrentTime)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger strategischer Schritt %d: %s"),
				Index + 1, *StepError));
		}
		PreviousStepEnd = Record.EndedAt;
	}
	TSet<FName> StrategicDecisionIds;
	for (const FMilFreePlayStrategicAIDecision& Decision : FreePlayStrategicAIDecisions)
	{
		FString DecisionError;
		// Abschnitt und Verband sind historische Referenzen: Dynamische Fronten duerfen spaeter verschwinden,
		// ohne den Auditbeleg eines bereits abgeschlossenen Planungsschritts ungueltig zu machen.
		const bool bReferencesValid = FindActorState(Decision.ActorId) != nullptr;
		if (!Decision.Validate(&DecisionError) || StrategicDecisionIds.Contains(Decision.Id)
			|| !bReferencesValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige strategische KI-Entscheidung %s: %s"),
				*Decision.Id.ToString(), *DecisionError));
		}
		StrategicDecisionIds.Add(Decision.Id);
	}
	if (MapPackageId != Map.PackageId || MapPackageRevision != Map.PackageRevision)
	{
		OutErrors.Add(TEXT("Session verweist auf ein anderes Weltkartenpaket oder eine andere Revision"));
	}
	if (ForcePackageId.IsNone() || ForcePackageRevision.IsEmpty())
	{
		OutErrors.Add(TEXT("Session besitzt keine Streitkraeftepaket-Bindung"));
	}
	TSet<FName> Ids;
	for (const FMilStrategicFormation& Formation : Formations)
	{
		if (Formation.Id.IsNone() || Formation.StructureDefinitionId.IsNone() || Ids.Contains(Formation.Id) || !Map.FindState(Formation.StateId)
			|| !Formation.Position.IsValid() || !Map.FindNode(Formation.CurrentNodeId) || Formation.SpeedKph <= 0.0)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger strategischer Verband: %s"), *Formation.Id.ToString()));
		}
		Ids.Add(Formation.Id);
		if (Formation.MovementState == EMilStrategicMovementState::Moving && !Formation.Order.IsValid())
		{
			OutErrors.Add(FString::Printf(TEXT("Bewegter Verband %s ohne gueltigen Auftrag"), *Formation.Id.ToString()));
		}
		Formation.Condition.Validate(Formation.Id, OutErrors);
	}
	TSet<FString> SubordinationRevisions;
	for (const FMilStrategicSubordinationChange& Change : SubordinationChanges)
	{
		const FString Key = FString::Printf(TEXT("%s:%d"), *Change.FormationId.ToString(), Change.Revision);
		if (Change.Revision < 1 || Change.FormationId.IsNone() || !Ids.Contains(Change.FormationId)
			|| SubordinationRevisions.Contains(Key) || Change.ChangedAt.GetTicks() <= 0 || Change.Reason.IsEmpty()
			|| (!Change.OldParentFormationId.IsNone() && !Ids.Contains(Change.OldParentFormationId))
			|| (!Change.NewParentFormationId.IsNone() && !Ids.Contains(Change.NewParentFormationId)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Unterstellungsaenderung fuer %s"), *Change.FormationId.ToString()));
		}
		SubordinationRevisions.Add(Key);
	}
	TSet<FName> FrontIds;
	for (const FMilFrontLine& Front : FrontLines)
	{
		bool bCoordinatesValid = Front.Points.Num() >= 2;
		for (const FMilGeoCoordinate& Point : Front.Points) bCoordinatesValid &= Point.IsValid();
		if (Front.Id.IsNone() || FrontIds.Contains(Front.Id) || !Map.FindState(Front.SideAStateId)
			|| !Map.FindState(Front.SideBStateId) || Front.SideAStateId == Front.SideBStateId
			|| !bCoordinatesValid || Front.ContestedWidthKm < 0.0)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Session-Front: %s"), *Front.Id.ToString()));
		}
		FrontIds.Add(Front.Id);
	}
	TSet<FName> ClaimIds;
	for (const FMilTerritorialClaim& Claim : TerritorialClaims)
	{
		if (Claim.Id.IsNone() || ClaimIds.Contains(Claim.Id) || !Map.FindState(Claim.ClaimantStateId) || Claim.Polygons.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Session-Anspruch: %s"), *Claim.Id.ToString()));
		}
		ClaimIds.Add(Claim.Id);
	}
	TSet<FName> ControlIds;
	for (const FMilControlArea& Control : ControlAreas)
	{
		if (Control.Id.IsNone() || ControlIds.Contains(Control.Id) || !Map.FindState(Control.ControllerStateId)
			|| Control.Polygons.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges Session-Kontrollgebiet: %s"), *Control.Id.ToString()));
		}
		ControlIds.Add(Control.Id);
	}
	TSet<FString> InfrastructureKeys;
	for (const FMilInfrastructureStatus& Status : InfrastructureStates)
	{
		const FString Key = FString::Printf(TEXT("%d:%s"), Status.bTransportLink ? 1 : 0, *Status.ObjectId.ToString());
		const bool bExists = Status.bTransportLink
			? Map.TransportLinks.ContainsByPredicate([&Status](const FMilTransportLink& Link) { return Link.Id == Status.ObjectId; })
			: Map.FindNode(Status.ObjectId) != nullptr;
		if (Status.ObjectId.IsNone() || InfrastructureKeys.Contains(Key) || !bExists
			|| Status.RemainingCapacityFactor < 0.0 || Status.RemainingCapacityFactor > 1.0
			|| Status.RestorationHours < 0.0 || Status.ChangedAt.GetTicks() <= 0
			|| (!Status.ControllerStateId.IsNone() && !Map.FindState(Status.ControllerStateId)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Infrastrukturzustand: %s"), *Status.ObjectId.ToString()));
		}
		InfrastructureKeys.Add(Key);
	}
	return CurrentTime.GetTicks() > 0 && FormatVersion == LatestFormatVersion && OutErrors.IsEmpty();
}

bool FMilWorldMapSession::Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
	TArray<FString>& OutErrors) const
{
	Validate(Map, OutErrors);
	if (ForcePackageId != Forces.PackageId || ForcePackageRevision != Forces.PackageRevision)
	{
		OutErrors.Add(TEXT("Session verweist auf ein anderes Streitkraeftepaket oder eine andere Revision"));
	}
	TSet<FName> ActorIds;
	for (const FMilStrategicActorState& State : ActorStates)
	{
		const FMilStrategicActorDefinition* Actor = Forces.FindActor(State.ActorId);
		if (!Actor || ActorIds.Contains(State.ActorId) || !Actor->AllowedControlModes.Contains(State.ControlMode)
			|| State.ChangedAt.GetTicks() <= 0
			|| (!State.ActiveGoalProfileId.IsNone()
				&& !Actor->StrategicGoalProfileIds.Contains(State.ActiveGoalProfileId)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger strategischer Akteurszustand: %s"), *State.ActorId.ToString()));
		}
		ActorIds.Add(State.ActorId);
	}
	for (const FMilStrategicActorDefinition& Actor : Forces.Actors)
	{
		if (!ActorIds.Contains(Actor.Id))
			OutErrors.Add(FString::Printf(TEXT("Session besitzt keinen Zustand fuer Akteur %s"), *Actor.Id.ToString()));
	}
	if (FreePlay.bEnabled)
	{
		const FMilStrategicActorDefinition* PlayerActor = Forces.FindActor(FreePlay.PlayerActorId);
		const FMilStrategicActorState* PlayerState = FindActorState(FreePlay.PlayerActorId);
		if (!PlayerActor || !PlayerActor->bPlayable || !PlayerState
			|| PlayerState->ControlMode != EMilStrategicControlMode::Human)
		{
			OutErrors.Add(TEXT("Freies-Spiel-Spielerakteur ist nicht spielbar oder nicht menschlich gesteuert"));
		}
	}
	for (const FMilStrategicFormation& Formation : Formations)
	{
		if (!Forces.FindStructure(Formation.StructureDefinitionId))
		{
			OutErrors.Add(FString::Printf(TEXT("Verband %s verweist auf unbekannte Gliederungsdefinition %s"),
				*Formation.Id.ToString(), *Formation.StructureDefinitionId.ToString()));
		}
		if (!Formation.FormationDefinitionId.IsNone())
		{
			const FMilStrategicFormationDefinition* Definition = Forces.FindFormation(Formation.FormationDefinitionId);
			if (!Definition || Formation.Id != Definition->Id || Formation.ActorId != Definition->ActorId
				|| Formation.StructureDefinitionId != Definition->StructureId)
			{
				OutErrors.Add(FString::Printf(TEXT("Verband %s passt nicht zu seiner persistenten Formationsdefinition"),
					*Formation.Id.ToString()));
			}
		}
		if (!Formation.OperationalParentFormationId.IsNone())
		{
			const FMilStrategicFormation* Parent = FindFormation(Formation.OperationalParentFormationId);
			const FMilStrategicFormationDefinition* Definition = Forces.FindFormation(Formation.FormationDefinitionId);
			const FMilStrategicFormationDefinition* ParentDefinition = Parent
				? Forces.FindFormation(Parent->FormationDefinitionId)
				: nullptr;
			if (!Parent || !Definition || !ParentDefinition || Definition->ActorId != ParentDefinition->ActorId
				|| static_cast<int32>(ParentDefinition->Echelon) <= static_cast<int32>(Definition->Echelon))
			{
				OutErrors.Add(FString::Printf(TEXT("Verband %s besitzt ungueltige operative Unterstellung"),
					*Formation.Id.ToString()));
			}
		}
	}
	for (const FMilStrategicFormation& Start : Formations)
	{
		TSet<FName> Chain;
		FName CurrentId = Start.Id;
		while (!CurrentId.IsNone())
		{
			if (Chain.Contains(CurrentId))
			{
				OutErrors.Add(FString::Printf(TEXT("Zyklische operative Unterstellung bei %s"), *Start.Id.ToString()));
				break;
			}
			Chain.Add(CurrentId);
			const FMilStrategicFormation* Current = FindFormation(CurrentId);
			if (!Current) break;
			if (!Current->OperationalParentFormationId.IsNone())
			{
				CurrentId = Current->OperationalParentFormationId;
				continue;
			}
			const FMilStrategicFormationDefinition* Definition = Forces.FindFormation(Current->FormationDefinitionId);
			CurrentId = Definition ? Definition->ParentFormationId : NAME_None;
		}
	}
	const bool bDefinitionBacked = Formations.ContainsByPredicate([](const FMilStrategicFormation& Formation)
	{
		return !Formation.FormationDefinitionId.IsNone();
	});
	if (bDefinitionBacked)
	{
		for (const FMilStrategicFormationDefinition& Definition : Forces.Formations)
		{
			if (static_cast<int32>(Definition.Echelon) < static_cast<int32>(EMilStrategicEchelon::Battalion)
				|| Definition.Status == EMilStrategicFormationStatus::Disbanded) continue;
			if (!Formations.ContainsByPredicate([&Definition](const FMilStrategicFormation& Formation)
			{
				return Formation.Id == Definition.Id && Formation.FormationDefinitionId == Definition.Id;
			}))
			{
				OutErrors.Add(FString::Printf(TEXT("Session besitzt keinen Zustand fuer Formation %s"),
					*Definition.Id.ToString()));
			}
		}
	}
	return OutErrors.IsEmpty();
}

bool FMilWorldMapSession::Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
	const FMilStrategicPoliticsPackage& Politics, TArray<FString>& OutErrors) const
{
	Validate(Map, Forces, OutErrors);
	if (PoliticsPackageId != Politics.PackageId || PoliticsPackageRevision != Politics.PackageRevision)
	{
		OutErrors.Add(TEXT("Session verweist auf ein anderes Politikpaket oder eine andere Revision"));
	}
	TSet<FName> RelationIds;
	for (const FMilDiplomaticRelationState& Relation : DiplomaticRelations)
	{
		const FMilDiplomaticRelationSeed* Seed = Politics.FindRelation(Relation.RelationId);
		const bool bMetricsValid = AreDiplomaticMetricsValid(Relation.bMetricsKnown,
			Relation.Trust, Relation.Tension, Relation.Threat);
		if (!Seed || RelationIds.Contains(Relation.RelationId) || Relation.ActorAId == Relation.ActorBId
			|| !Forces.FindActor(Relation.ActorAId) || !Forces.FindActor(Relation.ActorBId)
			|| (Seed && (Seed->ActorAId != Relation.ActorAId || Seed->ActorBId != Relation.ActorBId))
			|| Relation.RelationId != FMilStrategicPoliticsPackage::MakeRelationId(
				Relation.ActorAId, Relation.ActorBId)
			|| Relation.Revision < 1 || Relation.ChangedAt.GetTicks() <= 0 || Relation.ChangeReason.IsEmpty()
			|| !bMetricsValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger politischer Beziehungszustand: %s"),
				*Relation.RelationId.ToString()));
		}
		RelationIds.Add(Relation.RelationId);
	}
	for (const FMilDiplomaticRelationSeed& Seed : Politics.RelationSeeds)
	{
		if (!RelationIds.Contains(Seed.Id))
			OutErrors.Add(FString::Printf(TEXT("Session besitzt keinen Zustand fuer Beziehung %s"), *Seed.Id.ToString()));
	}
	for (const FMilDiplomaticRelationState& Relation : DiplomaticRelations)
	{
		const FMilDiplomaticRelationSeed* Seed = Politics.FindRelation(Relation.RelationId);
		if (!Seed) continue;
		EMilDiplomaticFormalState FormalState = Seed->FormalState;
		EMilDiplomaticAttitude Attitude = Seed->Attitude;
		bool bMetricsKnown = Seed->bMetricsKnown;
		double Trust = Seed->Trust;
		double Tension = Seed->Tension;
		double Threat = Seed->Threat;
		int32 ExpectedRevision = 2;
		for (const FMilDiplomaticRelationChange& Change : DiplomaticRelationChanges)
		{
			if (Change.RelationId != Relation.RelationId) continue;
			const bool bValidChange = Change.Revision == ExpectedRevision
				&& (Change.RequestingActorId == Relation.ActorAId || Change.RequestingActorId == Relation.ActorBId)
				&& Change.PreviousFormalState == FormalState && Change.PreviousAttitude == Attitude
				&& Change.bPreviousMetricsKnown == bMetricsKnown
				&& Change.PreviousTrust == Trust && Change.PreviousTension == Tension
				&& Change.PreviousThreat == Threat
				&& IsFormalTransitionAllowed(Change.PreviousFormalState, Change.NewFormalState)
				&& AreDiplomaticMetricsValid(Change.bNewMetricsKnown,
					Change.NewTrust, Change.NewTension, Change.NewThreat)
				&& Change.ChangedAt.GetTicks() > 0 && !Change.Reason.IsEmpty();
			if (!bValidChange)
			{
				OutErrors.Add(FString::Printf(TEXT("Ungueltige Revisionskette fuer Beziehung %s bei Revision %d"),
					*Relation.RelationId.ToString(), Change.Revision));
			}
			FormalState = Change.NewFormalState;
			Attitude = Change.NewAttitude;
			bMetricsKnown = Change.bNewMetricsKnown;
			Trust = Change.NewTrust;
			Tension = Change.NewTension;
			Threat = Change.NewThreat;
			++ExpectedRevision;
		}
		if (Relation.Revision != ExpectedRevision - 1 || Relation.FormalState != FormalState
			|| Relation.Attitude != Attitude || Relation.bMetricsKnown != bMetricsKnown
			|| Relation.Trust != Trust || Relation.Tension != Tension || Relation.Threat != Threat)
		{
			OutErrors.Add(FString::Printf(TEXT("Beziehungsmatrix und Historie weichen ab: %s"),
				*Relation.RelationId.ToString()));
		}
	}
	for (const FMilDiplomaticRelationChange& Change : DiplomaticRelationChanges)
	{
		if (!RelationIds.Contains(Change.RelationId))
			OutErrors.Add(FString::Printf(TEXT("Beziehungsrevision verweist auf unbekannte Beziehung: %s"),
				*Change.RelationId.ToString()));
	}
	TSet<FName> AgreementIds;
	TSet<FString> ActiveAgreementKeys;
	for (const FMilDiplomaticAgreementState& Agreement : DiplomaticAgreements)
	{
		const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
			[&Agreement](const FMilPoliticalAgreementTemplate& Candidate)
			{
				return Candidate.Id == Agreement.TemplateId;
			});
		TSet<FName> Signatories;
		bool bSignatoriesValid = Agreement.SignatoryActorIds.Num() >= 2;
		TArray<FString> SortedSignatories;
		for (FName ActorId : Agreement.SignatoryActorIds)
		{
			bSignatoriesValid &= Forces.FindActor(ActorId) && !Signatories.Contains(ActorId);
			Signatories.Add(ActorId);
			SortedSignatories.Add(ActorId.ToString());
		}
		SortedSignatories.Sort();
		const FString ActiveKey = Agreement.TemplateId.ToString() + TEXT(":")
			+ FString::Join(SortedSignatories, TEXT("|"));
		bool bClausesValid = true;
		for (const FMilStrategicAccessClause& Clause : Agreement.AccessClauses)
		{
			bClausesValid &= AgreementTemplate && (AgreementTemplate->bAllowsMilitaryAccess
				|| AgreementTemplate->bAllowsTransit)
				&& Clause.GrantingActorId != Clause.BeneficiaryActorId
				&& Signatories.Contains(Clause.GrantingActorId)
				&& Signatories.Contains(Clause.BeneficiaryActorId);
			for (FName StateId : Clause.StateIds) bClausesValid &= Map.FindState(StateId) != nullptr;
			for (FName RegionId : Clause.RegionIds) bClausesValid &= Map.FindRegion(RegionId) != nullptr;
			for (FName NodeId : Clause.InfrastructureNodeIds) bClausesValid &= Map.FindNode(NodeId) != nullptr;
		}
		if (Agreement.Id.IsNone() || AgreementIds.Contains(Agreement.Id) || !AgreementTemplate
			|| !bSignatoriesValid || Agreement.StartsAt.GetTicks() <= 0 || Agreement.Revision < 1
			|| Agreement.ChangedAt.GetTicks() <= 0 || Agreement.ChangeReason.IsEmpty() || !bClausesValid
			|| (Agreement.EndsAt.GetTicks() > 0 && Agreement.EndsAt < Agreement.StartsAt)
			|| (Agreement.bActive && ActiveAgreementKeys.Contains(ActiveKey)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger politischer Vertrag: %s"), *Agreement.Id.ToString()));
		}
		AgreementIds.Add(Agreement.Id);
		if (Agreement.bActive) ActiveAgreementKeys.Add(ActiveKey);
		int32 ExpectedRevision = 1;
		for (const FMilDiplomaticAgreementChange& Change : DiplomaticAgreementChanges)
		{
			if (Change.AgreementId != Agreement.Id) continue;
			if (Change.Revision != ExpectedRevision || !Signatories.Contains(Change.RequestingActorId)
				|| Change.ChangedAt.GetTicks() <= 0 || Change.Reason.IsEmpty()
				|| (ExpectedRevision > 1 && Change.bActive))
			{
				OutErrors.Add(FString::Printf(TEXT("Ungueltige Vertragsrevision fuer %s"), *Agreement.Id.ToString()));
			}
			++ExpectedRevision;
		}
		if (Agreement.Revision != ExpectedRevision - 1)
			OutErrors.Add(FString::Printf(TEXT("Vertragszustand und Historie weichen ab: %s"), *Agreement.Id.ToString()));
	}
	for (const FMilDiplomaticAgreementChange& Change : DiplomaticAgreementChanges)
	{
		if (!AgreementIds.Contains(Change.AgreementId))
			OutErrors.Add(FString::Printf(TEXT("Vertragsrevision verweist auf unbekannten Vertrag: %s"),
				*Change.AgreementId.ToString()));
	}
	TSet<FName> GoalIds;
	for (const FMilPoliticalGoalState& Goal : PoliticalGoals)
	{
		if (Goal.Id.IsNone() || GoalIds.Contains(Goal.Id) || !Forces.FindActor(Goal.ActorId)
			|| (!Goal.TargetActorId.IsNone() && !Forces.FindActor(Goal.TargetActorId))
			|| Goal.TargetActorId == Goal.ActorId
			|| Goal.Priority < 0.0 || Goal.Priority > 1.0 || Goal.Progress < 0.0 || Goal.Progress > 1.0
			|| Goal.Revision < 1 || Goal.ChangedAt.GetTicks() <= 0 || Goal.ChangeReason.IsEmpty()
			|| (Goal.DueAt.GetTicks() > 0 && Goal.DueAt <= Goal.ChangedAt))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges politisches Ziel: %s"), *Goal.Id.ToString()));
		}
		GoalIds.Add(Goal.Id);
	}
	for (const FMilStrategicActorState& ActorState : ActorStates)
	{
		for (FName GoalId : ActorState.PriorityGoalIds)
		{
			const FMilPoliticalGoalState* Goal = PoliticalGoals.FindByPredicate(
				[GoalId](const FMilPoliticalGoalState& Candidate) { return Candidate.Id == GoalId; });
			if (!Goal || Goal->ActorId != ActorState.ActorId)
				OutErrors.Add(FString::Printf(TEXT("Akteur %s priorisiert unbekanntes politisches Ziel %s"),
					*ActorState.ActorId.ToString(), *GoalId.ToString()));
		}
	}
	TSet<FName> ProposalIds;
	for (const FMilDiplomaticProposal& Proposal : DiplomaticProposals)
	{
		const bool bTemplateKnown = Politics.AgreementTemplates.ContainsByPredicate(
			[&Proposal](const FMilPoliticalAgreementTemplate& Candidate)
			{
				return Candidate.Id == Proposal.AgreementTemplateId;
			});
		TSet<FName> Recipients;
		bool bRecipientsValid = !Proposal.RecipientActorIds.IsEmpty();
		for (FName ActorId : Proposal.RecipientActorIds)
		{
			bRecipientsValid &= ActorId != Proposal.SenderActorId && Forces.FindActor(ActorId)
				&& !Recipients.Contains(ActorId);
			Recipients.Add(ActorId);
		}
		const bool bResponseValid = Proposal.Status == EMilDiplomaticProposalStatus::Open
			? Proposal.RespondingActorId.IsNone() && Proposal.RespondedAt.GetTicks() <= 0
			: Proposal.RespondedAt.GetTicks() > 0
				&& (Proposal.Status == EMilDiplomaticProposalStatus::Expired
					|| Recipients.Contains(Proposal.RespondingActorId));
		const bool bAgreementValid = Proposal.Status == EMilDiplomaticProposalStatus::Accepted
			? AgreementIds.Contains(Proposal.MaterializedAgreementId)
			: Proposal.MaterializedAgreementId.IsNone();
		if (Proposal.Id.IsNone() || ProposalIds.Contains(Proposal.Id) || !Forces.FindActor(Proposal.SenderActorId)
			|| !bTemplateKnown || !bRecipientsValid || Proposal.CreatedAt.GetTicks() <= 0
			|| Proposal.ExpiresAt <= Proposal.CreatedAt || Proposal.Revision < 1 || Proposal.Reason.IsEmpty()
			|| !bResponseValid || !bAgreementValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges diplomatisches Angebot: %s"), *Proposal.Id.ToString()));
		}
		ProposalIds.Add(Proposal.Id);
	}
	TSet<FName> EventIds;
	for (const FMilPoliticalEvent& Event : PoliticalEvents)
	{
		bool bActorsValid = !Event.ActorIds.IsEmpty();
		for (FName ActorId : Event.ActorIds) bActorsValid &= Forces.FindActor(ActorId) != nullptr;
		if (Event.Id.IsNone() || EventIds.Contains(Event.Id) || Event.Time.GetTicks() <= 0
			|| Event.EventType.IsNone() || Event.Message.IsEmpty() || Event.Reason.IsEmpty()
			|| Event.Revision < 1 || !bActorsValid
			|| (!Event.RelationId.IsNone() && !RelationIds.Contains(Event.RelationId))
			|| (!Event.AgreementId.IsNone() && !AgreementIds.Contains(Event.AgreementId))
			|| (!Event.ProposalId.IsNone() && !ProposalIds.Contains(Event.ProposalId))
			|| (!Event.GoalId.IsNone() && !GoalIds.Contains(Event.GoalId)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges politisches Ereignis: %s"), *Event.Id.ToString()));
		}
		EventIds.Add(Event.Id);
	}
	for (const FMilDiplomaticRelationChange& Change : DiplomaticRelationChanges)
	{
		if (IsM3FormalTransitionAllowed(Change.PreviousFormalState, Change.NewFormalState)) continue;
		const FMilPoliticalEvent* Event = PoliticalEvents.FindByPredicate([&Change](const FMilPoliticalEvent& Candidate)
		{
			return Candidate.Id == Change.PoliticalEventId;
		});
		if (!Event || Event->RelationId != Change.RelationId || Event->Revision != Change.Revision)
			OutErrors.Add(FString::Printf(TEXT("Formaler Uebergang ohne passendes politisches Ereignis: %s r%d"),
				*Change.RelationId.ToString(), Change.Revision));
	}
	TSet<FName> DecisionIds;
	for (const FMilPoliticalAIDecision& Decision : PoliticalAIDecisions)
	{
		bool bFactorsValid = !Decision.Factors.IsEmpty();
		for (const FMilPoliticalAIFactor& Factor : Decision.Factors)
			bFactorsValid &= !Factor.Id.IsNone() && FMath::IsFinite(Factor.Value) && !Factor.Explanation.IsEmpty();
		if (Decision.Id.IsNone() || DecisionIds.Contains(Decision.Id) || !Forces.FindActor(Decision.ActorId)
			|| Decision.PlannedAt.GetTicks() <= 0 || !FMath::IsFinite(Decision.Score)
			|| !bFactorsValid || Decision.Explanation.IsEmpty()
			|| (!Decision.TargetActorId.IsNone() && !Forces.FindActor(Decision.TargetActorId))
			|| (!Decision.ProposalId.IsNone() && !ProposalIds.Contains(Decision.ProposalId))
			|| (!Decision.GoalId.IsNone() && !GoalIds.Contains(Decision.GoalId))
			|| (Decision.bExecuted && Decision.Type == EMilPoliticalAIDecisionType::NoAction))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige politische KI-Entscheidung: %s"),
				*Decision.Id.ToString()));
		}
		DecisionIds.Add(Decision.Id);
	}
	return OutErrors.IsEmpty();
}

bool FMilWorldMapSession::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, TArray<FString>& OutErrors) const
{
	Validate(Map, Forces, Politics, OutErrors);
	if (LogisticsPackageId != Logistics.PackageId || LogisticsPackageRevision != Logistics.PackageRevision)
	{
		OutErrors.Add(TEXT("Session verweist auf ein anderes Logistikpaket oder eine andere Revision"));
	}
	ValidateLogisticsState(Map, Forces, Logistics, OutErrors);
	return OutErrors.IsEmpty();
}

bool FMilWorldMapSession::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	TArray<FString>& OutErrors) const
{
	Validate(Map, Forces, Politics, Logistics, OutErrors);
	if (UnitValuesPackageId != UnitValues.PackageId
		|| UnitValuesPackageRevision != UnitValues.PackageRevision)
	{
		OutErrors.Add(TEXT("Session verweist auf ein anderes Einheitenwertepaket oder eine andere Revision"));
	}
	TSet<FName> ChangeIds;
	for (const FMilStrategicPersonnelChange& Change : PersonnelChanges)
	{
		const FMilStrategicFormation* Formation = FindFormation(Change.FormationId);
		FString NewStateError;
		const bool bNewStateValid = Change.NewState.Validate(&NewStateError);
		bool bPreviousStateValid = Change.PreviousState.Revision == 0;
		if (!bPreviousStateValid)
		{
			FString PreviousStateError;
			bPreviousStateValid = Change.PreviousState.Validate(&PreviousStateError);
		}
		if (Change.Id.IsNone() || ChangeIds.Contains(Change.Id) || !Formation
			|| !UnitValues.FindPersonnelCategory(Change.CategoryId)
			|| Change.CategoryId != Change.PreviousState.CategoryId
			|| Change.CategoryId != Change.NewState.CategoryId
			|| Change.Revision != Change.NewState.Revision
			|| Change.NewState.Revision != Change.PreviousState.Revision + 1
			|| !bNewStateValid || !bPreviousStateValid
			|| !Formation || (Formation && Formation->ActorId != Change.RequestingActorId)
			|| Change.ChangedAt.GetTicks() <= 0 || Change.Reason.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Personalrevision: %s"), *Change.Id.ToString()));
		}
		ChangeIds.Add(Change.Id);
	}
	for (const FMilStrategicFormation& Formation : Formations)
	{
		for (const FMilStrategicPersonnelCategoryState& State : Formation.Condition.PersonnelCategories)
		{
			if (!UnitValues.FindPersonnelCategory(State.CategoryId))
			{
				OutErrors.Add(FString::Printf(TEXT("Verband %s verwendet unbekannte Personalkategorie %s"),
					*Formation.Id.ToString(), *State.CategoryId.ToString()));
				continue;
			}
			FMilStrategicPersonnelCategoryState Reconstructed;
			Reconstructed.CategoryId = State.CategoryId;
			Reconstructed.Revision = 0;
			if (const FMilStrategicFormationPersonnelSeed* Seed = UnitValues.FindPersonnelSeed(Formation.Id))
			{
				if (const FMilStrategicPersonnelCategorySeed* CategorySeed = Seed->Categories.FindByPredicate(
					[&State](const FMilStrategicPersonnelCategorySeed& Candidate)
					{
						return Candidate.CategoryId == State.CategoryId;
					}))
				{
					Reconstructed.bKnown = CategorySeed->bKnown;
					Reconstructed.Authorized = CategorySeed->Authorized;
					Reconstructed.Assigned = CategorySeed->Assigned;
					Reconstructed.Deployable = CategorySeed->Deployable;
					Reconstructed.Wounded = CategorySeed->Wounded;
					Reconstructed.Unavailable = CategorySeed->Unavailable;
					Reconstructed.InTraining = CategorySeed->InTraining;
					Reconstructed.ReplacementPending = CategorySeed->ReplacementPending;
					Reconstructed.DataQuality = CategorySeed->Metadata.DataQuality;
					Reconstructed.Revision = 1;
				}
			}
			for (const FMilStrategicPersonnelChange& Change : PersonnelChanges)
			{
				if (Change.FormationId != Formation.Id || Change.CategoryId != State.CategoryId) continue;
				if (!SamePersonnelStateValues(Change.PreviousState, Reconstructed)
					|| Change.Revision != Reconstructed.Revision + 1)
				{
					OutErrors.Add(FString::Printf(TEXT("Lueckenhafte Personalrevisionskette fuer %s/%s"),
						*Formation.Id.ToString(), *State.CategoryId.ToString()));
				}
				Reconstructed = Change.NewState;
			}
			if (!SamePersonnelStateValues(State, Reconstructed))
			{
				OutErrors.Add(FString::Printf(TEXT("Personalzustand und Historie weichen ab: %s/%s"),
					*Formation.Id.ToString(), *State.CategoryId.ToString()));
			}
		}
	}
	TSet<FName> EquipmentChangeIds;
	for (const FMilStrategicEquipmentChange& Change : EquipmentChanges)
	{
		const FMilStrategicFormation* Formation = FindFormation(Change.FormationId);
		FString NewStateError;
		const bool bNewStateValid = Change.NewState.Validate(&NewStateError);
		bool bPreviousStateValid = Change.PreviousState.Revision == 0;
		if (!bPreviousStateValid)
		{
			FString PreviousStateError;
			bPreviousStateValid = Change.PreviousState.Validate(&PreviousStateError);
		}
		if (Change.Id.IsNone() || EquipmentChangeIds.Contains(Change.Id) || !Formation
			|| !UnitValues.FindEquipmentSystem(Change.SystemId)
			|| Change.SystemId != Change.PreviousState.SystemId
			|| Change.SystemId != Change.NewState.SystemId
			|| Change.Revision != Change.NewState.Revision
			|| Change.NewState.Revision != Change.PreviousState.Revision + 1
			|| !bNewStateValid || !bPreviousStateValid
			|| (Formation && Formation->ActorId != Change.RequestingActorId)
			|| Change.ChangedAt.GetTicks() <= 0 || Change.Reason.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Ausruestungsrevision: %s"), *Change.Id.ToString()));
		}
		EquipmentChangeIds.Add(Change.Id);
	}
	for (const FMilStrategicFormation& Formation : Formations)
	{
		TMap<FName, FMilStrategicEquipmentState> ExpectedCategories;
		for (const FMilStrategicEquipmentSystemState& State : Formation.Condition.EquipmentSystems)
		{
			const FMilStrategicEquipmentSystemDefinition* System = UnitValues.FindEquipmentSystem(State.SystemId);
			if (!System)
			{
				OutErrors.Add(FString::Printf(TEXT("Verband %s verwendet unbekannte Ausruestungsvariante %s"),
					*Formation.Id.ToString(), *State.SystemId.ToString()));
				continue;
			}
			FMilStrategicEquipmentSystemState Reconstructed;
			Reconstructed.SystemId = State.SystemId;
			Reconstructed.Revision = 0;
			if (const FMilStrategicFormationEquipmentSeed* Seed = UnitValues.FindEquipmentSeed(Formation.Id))
			{
				if (const FMilStrategicEquipmentSystemSeed* SystemSeed = Seed->Systems.FindByPredicate(
					[&State](const FMilStrategicEquipmentSystemSeed& Candidate)
					{
						return Candidate.SystemId == State.SystemId;
					}))
				{
					Reconstructed.bKnown = SystemSeed->bKnown;
					Reconstructed.Authorized = SystemSeed->Authorized;
					Reconstructed.Present = SystemSeed->Present;
					Reconstructed.Operational = SystemSeed->Operational;
					Reconstructed.Damaged = SystemSeed->Damaged;
					Reconstructed.InMaintenance = SystemSeed->InMaintenance;
					Reconstructed.AwaitingParts = SystemSeed->AwaitingParts;
					Reconstructed.ReplacementPending = SystemSeed->ReplacementPending;
					Reconstructed.DataQuality = SystemSeed->Metadata.DataQuality;
					Reconstructed.Revision = 1;
				}
			}
			for (const FMilStrategicEquipmentChange& Change : EquipmentChanges)
			{
				if (Change.FormationId != Formation.Id || Change.SystemId != State.SystemId) continue;
				if (!SameEquipmentStateValues(Change.PreviousState, Reconstructed)
					|| Change.Revision != Reconstructed.Revision + 1)
				{
					OutErrors.Add(FString::Printf(TEXT("Lueckenhafte Ausruestungsrevisionskette fuer %s/%s"),
						*Formation.Id.ToString(), *State.SystemId.ToString()));
				}
				Reconstructed = Change.NewState;
			}
			if (!SameEquipmentStateValues(State, Reconstructed))
			{
				OutErrors.Add(FString::Printf(TEXT("Ausruestungszustand und Historie weichen ab: %s/%s"),
					*Formation.Id.ToString(), *State.SystemId.ToString()));
			}

			const bool bNewCategory = !ExpectedCategories.Contains(System->CategoryId);
			FMilStrategicEquipmentState& Expected = ExpectedCategories.FindOrAdd(System->CategoryId);
			Expected.CategoryId = System->CategoryId;
			if (bNewCategory) Expected.bKnown = true;
			if (!State.bKnown) Expected.bKnown = false;
			else
			{
				Expected.Authorized += State.Authorized;
				Expected.Present += State.Present;
				Expected.Operational += State.Operational;
				Expected.InMaintenance += State.Damaged + State.InMaintenance + State.AwaitingParts;
			}
		}
		for (const TPair<FName, FMilStrategicEquipmentState>& Pair : ExpectedCategories)
		{
			const FMilStrategicEquipmentState* Actual = Formation.Condition.Equipment.FindByPredicate(
				[&Pair](const FMilStrategicEquipmentState& State) { return State.CategoryId == Pair.Key; });
			const FMilStrategicEquipmentState& Expected = Pair.Value;
			if (!Actual || Actual->bKnown != Expected.bKnown
				|| (Expected.bKnown && (Actual->Authorized != Expected.Authorized
					|| Actual->Present != Expected.Present || Actual->Operational != Expected.Operational
					|| Actual->InMaintenance != Expected.InMaintenance)))
			{
				OutErrors.Add(FString::Printf(TEXT("Ausruestungssysteme und Kategorieansicht weichen ab: %s/%s"),
					*Formation.Id.ToString(), *Pair.Key.ToString()));
			}
		}
	}
	TSet<FName> ReadinessChangeIds;
	auto SameReadiness = [](const FMilStrategicReadinessBaseState& A,
		const FMilStrategicReadinessBaseState& B)
	{
		return A.bTrainingKnown == B.bTrainingKnown && A.Training == B.Training
			&& A.bExperienceKnown == B.bExperienceKnown && A.Experience == B.Experience
			&& A.bMoraleKnown == B.bMoraleKnown && A.Morale == B.Morale
			&& A.bCohesionKnown == B.bCohesionKnown && A.Cohesion == B.Cohesion
			&& A.DataQuality == B.DataQuality && A.Revision == B.Revision;
	};
	for (const FMilStrategicReadinessChange& Change : ReadinessChanges)
	{
		const FMilStrategicFormation* Formation = FindFormation(Change.FormationId);
		FString PreviousError;
		FString NewError;
		if (Change.Id.IsNone() || ReadinessChangeIds.Contains(Change.Id) || !Formation
			|| !Change.PreviousState.Validate(&PreviousError) || !Change.NewState.Validate(&NewError)
			|| Change.Revision != Change.NewState.Revision
			|| Change.NewState.Revision != Change.PreviousState.Revision + 1
			|| (Formation && Formation->ActorId != Change.RequestingActorId)
			|| Change.ChangedAt.GetTicks() <= 0 || Change.Reason.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Bereitschaftsrevision: %s"),
				*Change.Id.ToString()));
		}
		ReadinessChangeIds.Add(Change.Id);
	}
	for (const FMilStrategicFormation& Formation : Formations)
	{
		FMilStrategicReadinessBaseState Reconstructed;
		if (const FMilStrategicReadinessBaseSeed* Seed = UnitValues.FindReadinessSeed(Formation.Id))
		{
			Reconstructed.bTrainingKnown = Seed->bTrainingKnown;
			Reconstructed.Training = Seed->Training;
			Reconstructed.bExperienceKnown = Seed->bExperienceKnown;
			Reconstructed.Experience = Seed->Experience;
			Reconstructed.bMoraleKnown = Seed->bMoraleKnown;
			Reconstructed.Morale = Seed->Morale;
			Reconstructed.bCohesionKnown = Seed->bCohesionKnown;
			Reconstructed.Cohesion = Seed->Cohesion;
			Reconstructed.DataQuality = Seed->Metadata.DataQuality;
			Reconstructed.Revision = 1;
		}
		for (const FMilStrategicReadinessChange& Change : ReadinessChanges)
		{
			if (Change.FormationId != Formation.Id) continue;
			if (!SameReadiness(Change.PreviousState, Reconstructed)
				|| Change.Revision != Reconstructed.Revision + 1)
			{
				OutErrors.Add(FString::Printf(TEXT("Lueckenhafte Bereitschaftsrevisionskette fuer %s"),
					*Formation.Id.ToString()));
			}
			Reconstructed = Change.NewState;
		}
		if (!SameReadiness(Formation.Condition.ReadinessBase, Reconstructed))
		{
			OutErrors.Add(FString::Printf(TEXT("Bereitschaftsgrundwerte und Historie weichen ab: %s"),
				*Formation.Id.ToString()));
		}
	}
	TSet<FName> OperationIds;
	for (const FMilStrategicUnitValueOperation& Operation : UnitValueOperations)
	{
		const FMilStrategicFormation* Formation = FindFormation(Operation.FormationId);
		const bool bDefinitionKnown = Operation.Type == EMilStrategicUnitValueOperationType::PersonnelIntegration
			? UnitValues.FindPersonnelCategory(Operation.DefinitionId) != nullptr
			: UnitValues.FindEquipmentSystem(Operation.DefinitionId) != nullptr;
		if (Operation.Id.IsNone() || OperationIds.Contains(Operation.Id) || !Formation
			|| !bDefinitionKnown || !Logistics.FindResource(Operation.ResourceId)
			|| Operation.Quantity <= 0 || (Formation && Formation->ActorId != Operation.RequestingActorId)
			|| Operation.ChangedAt.GetTicks() <= 0 || Operation.Reason.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger atomarer Einheitenwertevorgang: %s"),
				*Operation.Id.ToString()));
		}
		OperationIds.Add(Operation.Id);
	}
	return OutErrors.IsEmpty();
}

bool FMilWorldMapSession::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, TArray<FString>& OutErrors) const
{
	Validate(Map, Forces, Politics, Logistics, UnitValues, OutErrors);
	if (OperationsPackageId != Operations.PackageId
		|| OperationsPackageRevision != Operations.PackageRevision)
	{
		OutErrors.Add(TEXT("Session verweist auf ein anderes Operationspaket oder eine andere Revision"));
	}

	TSet<FName> SectionIds;
	for (const FMilStrategicFrontSection& Section : FrontSections)
	{
		const FMilFrontLine* Front = FrontLines.FindByPredicate([&Section](const auto& Candidate)
		{
			return Candidate.Id == Section.FrontId;
		});
		bool bRegionsValid = true;
		for (FName RegionId : Section.RegionIds) bRegionsValid &= Map.FindRegion(RegionId) != nullptr;
		bool bNodesValid = true;
		for (FName NodeId : Section.InfrastructureNodeIds) bNodesValid &= Map.FindNode(NodeId) != nullptr;
		bool bLinksValid = true;
		for (FName LinkId : Section.TransportLinkIds)
			bLinksValid &= Map.TransportLinks.ContainsByPredicate([LinkId](const auto& Link)
			{
				return Link.Id == LinkId;
			});
		if (Section.Id.IsNone() || !Section.Id.ToString().Contains(TEXT(":"))
			|| SectionIds.Contains(Section.Id) || !Front
			|| !Forces.FindActor(Section.SideAActorId) || !Forces.FindActor(Section.SideBActorId)
			|| Section.SideAActorId == Section.SideBActorId
			|| !FMath::IsFinite(Section.StartDistanceKm) || !FMath::IsFinite(Section.EndDistanceKm)
			|| Section.StartDistanceKm < 0.0 || Section.EndDistanceKm <= Section.StartDistanceKm
			|| Section.Revision < 1 || Section.ChangedAt.GetTicks() <= 0
			|| Section.ChangeReason.TrimStartAndEnd().IsEmpty()
			|| !bRegionsValid || !bNodesValid || !bLinksValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Frontabschnitt: %s"), *Section.Id.ToString()));
		}
		SectionIds.Add(Section.Id);
	}
	TSet<FString> SectionRevisionKeys;
	TMap<FName, int32> LatestSectionRevisions;
	TMap<FName, EMilStrategicFrontSectionChangeType> LatestSectionRevisionTypes;
	TMap<FName, double> LatestSectionStarts;
	TMap<FName, double> LatestSectionEnds;
	for (const FMilStrategicFrontSectionRevision& Revision : FrontSectionRevisions)
	{
		const FString Key = FString::Printf(TEXT("%s:%d"), *Revision.SectionId.ToString(), Revision.Revision);
		const bool bFrontKnown = FrontLines.ContainsByPredicate([&Revision](const auto& Front)
		{
			return Front.Id == Revision.FrontId;
		});
		bool bPreviousIdsValid = true;
		TSet<FName> PreviousIds;
		for (FName PreviousId : Revision.PreviousSectionIds)
		{
			bPreviousIdsValid &= !PreviousId.IsNone() && PreviousId.ToString().Contains(TEXT(":"))
				&& !PreviousIds.Contains(PreviousId);
			PreviousIds.Add(PreviousId);
		}
		if (Revision.SectionId.IsNone() || SectionRevisionKeys.Contains(Key) || !bFrontKnown
			|| Revision.Revision < 1 || !FMath::IsFinite(Revision.StartDistanceKm)
			|| !FMath::IsFinite(Revision.EndDistanceKm) || Revision.StartDistanceKm < 0.0
			|| Revision.EndDistanceKm <= Revision.StartDistanceKm
			|| Revision.ChangedAt.GetTicks() <= 0 || Revision.Reason.TrimStartAndEnd().IsEmpty()
			|| !bPreviousIdsValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Frontabschnittsrevision: %s r%d"),
				*Revision.SectionId.ToString(), Revision.Revision));
		}
		SectionRevisionKeys.Add(Key);
		if (Revision.Revision >= LatestSectionRevisions.FindRef(Revision.SectionId))
		{
			LatestSectionRevisions.Add(Revision.SectionId, Revision.Revision);
			LatestSectionRevisionTypes.Add(Revision.SectionId, Revision.Type);
			LatestSectionStarts.Add(Revision.SectionId, Revision.StartDistanceKm);
			LatestSectionEnds.Add(Revision.SectionId, Revision.EndDistanceKm);
		}
	}
	for (const FMilStrategicFrontSection& Section : FrontSections)
	{
		if (LatestSectionRevisions.FindRef(Section.Id) != Section.Revision
			|| LatestSectionRevisionTypes.FindRef(Section.Id) == EMilStrategicFrontSectionChangeType::Removed
			|| !FMath::IsNearlyEqual(LatestSectionStarts.FindRef(Section.Id), Section.StartDistanceKm, 0.001)
			|| !FMath::IsNearlyEqual(LatestSectionEnds.FindRef(Section.Id), Section.EndDistanceKm, 0.001)
			|| Section.EndDistanceKm - Section.StartDistanceKm
				> Operations.MaximumSectionLengthKm + 0.001)
		{
			OutErrors.Add(FString::Printf(TEXT("Frontabschnitt und Revisionshistorie weichen ab: %s"),
				*Section.Id.ToString()));
		}
	}

	TSet<FName> AssignmentIds;
	TMap<FName, double> CommittedByFormation;
	for (const FMilStrategicFrontAssignment& Assignment : FrontAssignments)
	{
		double& Committed = CommittedByFormation.FindOrAdd(Assignment.FormationId);
		if (Assignment.bActive) Committed += Assignment.CommittedFraction;
		const FMilStrategicFormation* Formation = FindFormation(Assignment.FormationId);
		if (Assignment.Id.IsNone() || AssignmentIds.Contains(Assignment.Id)
			|| !SectionIds.Contains(Assignment.SectionId) || !Formation
			|| !FMath::IsFinite(Assignment.CommittedFraction)
			|| Assignment.CommittedFraction <= 0.0 || Assignment.CommittedFraction > 1.0
			|| (Assignment.bActive && Committed > 1.0 + UE_DOUBLE_SMALL_NUMBER)
			|| Assignment.ReadyAt.GetTicks() <= 0
			|| Assignment.ExpectedReleaseAt <= Assignment.ReadyAt
			|| Assignment.SourceFormationRevision < 1
			|| Assignment.Revision < 1 || Assignment.ChangedAt.GetTicks() <= 0
			|| Assignment.ChangeReason.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Frontzuweisung: %s"), *Assignment.Id.ToString()));
		}
		AssignmentIds.Add(Assignment.Id);
	}
	TSet<FString> AssignmentRevisionKeys;
	TMap<FName, int32> LatestAssignmentRevisions;
	TMap<FName, bool> LatestAssignmentActivity;
	TMap<FName, FMilStrategicFrontAssignment> LatestAssignmentStates;
	for (const FMilStrategicFrontAssignmentRevision& Revision : FrontAssignmentRevisions)
	{
		const FString Key = FString::Printf(TEXT("%s:%d"), *Revision.AssignmentId.ToString(), Revision.Revision);
		const bool bValid = !Revision.AssignmentId.IsNone() && !AssignmentRevisionKeys.Contains(Key)
			&& Revision.State.Id == Revision.AssignmentId && Revision.State.Revision == Revision.Revision
			&& Revision.RequestingActorId == (FindFormation(Revision.State.FormationId)
				? FindFormation(Revision.State.FormationId)->ActorId : NAME_None)
			&& Revision.ChangedAt == Revision.State.ChangedAt
			&& Revision.ChangedAt.GetTicks() > 0 && !Revision.Reason.TrimStartAndEnd().IsEmpty();
		if (!bValid)
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Frontzuweisungsrevision: %s r%d"),
				*Revision.AssignmentId.ToString(), Revision.Revision));
		AssignmentRevisionKeys.Add(Key);
		const int32 PreviousRevision = LatestAssignmentRevisions.FindRef(Revision.AssignmentId);
		if (Revision.Revision != PreviousRevision + 1)
			OutErrors.Add(FString::Printf(TEXT("Lueckenhafte Frontzuweisungshistorie: %s"),
				*Revision.AssignmentId.ToString()));
		LatestAssignmentRevisions.Add(Revision.AssignmentId, Revision.Revision);
		LatestAssignmentActivity.Add(Revision.AssignmentId, Revision.State.bActive);
		LatestAssignmentStates.Add(Revision.AssignmentId, Revision.State);
	}
	for (const FMilStrategicFrontAssignment& Assignment : FrontAssignments)
	{
		const FMilStrategicFrontAssignment* Historical = LatestAssignmentStates.Find(Assignment.Id);
		if (LatestAssignmentRevisions.FindRef(Assignment.Id) != Assignment.Revision
			|| LatestAssignmentActivity.FindRef(Assignment.Id) != Assignment.bActive || !Historical
			|| Historical->SectionId != Assignment.SectionId
			|| Historical->FormationId != Assignment.FormationId || Historical->Role != Assignment.Role
			|| !FMath::IsNearlyEqual(Historical->CommittedFraction, Assignment.CommittedFraction)
			|| Historical->ReadyAt != Assignment.ReadyAt
			|| Historical->ExpectedReleaseAt != Assignment.ExpectedReleaseAt
			|| Historical->SourceFormationRevision != Assignment.SourceFormationRevision
			|| Historical->ChangeReason != Assignment.ChangeReason)
			OutErrors.Add(FString::Printf(TEXT("Frontzuweisung und Historie weichen ab: %s"),
				*Assignment.Id.ToString()));
	}

	TSet<FName> OrderIds;
	for (const FMilStrategicOperationOrder& Order : OperationOrders)
	{
		bool bFormationsValid = !Order.FormationIds.IsEmpty();
		TSet<FName> OrderFormationIds;
		for (FName FormationId : Order.FormationIds)
		{
			bFormationsValid &= FindFormation(FormationId) != nullptr
				&& !OrderFormationIds.Contains(FormationId);
			OrderFormationIds.Add(FormationId);
		}
		const FMilStrategicOperationOrderDefinition* Definition = Operations.FindOrderDefinition(Order.DefinitionId);
		bool bAxisValid = !Definition || !Definition->bRequiresAxis || Order.Axis.Num() >= 2;
		for (const FMilGeoCoordinate& Point : Order.Axis) bAxisValid &= Point.IsValid();
		const bool bObjectiveValid = Order.ObjectiveId.IsNone()
			? !Definition || !Definition->bRequiresObjective
			: Map.FindNode(Order.ObjectiveId) || Map.FindRegion(Order.ObjectiveId);
		if (Order.Id.IsNone() || OrderIds.Contains(Order.Id)
			|| !Definition
			|| !Forces.FindActor(Order.RequestingActorId) || !SectionIds.Contains(Order.SectionId)
			|| !bFormationsValid || !bAxisValid || !bObjectiveValid
			|| (!Order.AssemblyNodeId.IsNone() && !Map.FindNode(Order.AssemblyNodeId))
			|| (!Order.WithdrawalNodeId.IsNone() && !Map.FindNode(Order.WithdrawalNodeId))
			|| Order.EarliestStart.GetTicks() <= 0 || Order.ExpectedEnd <= Order.EarliestStart
			|| !FMath::IsFinite(Order.MainEffort) || Order.MainEffort < 0.0 || Order.MainEffort > 1.0
			|| Order.RulesOfEngagementId.IsNone()
			|| !FMath::IsFinite(Order.AbortConditions.MinimumReadiness)
			|| !FMath::IsFinite(Order.AbortConditions.MinimumSupply)
			|| Order.AbortConditions.MinimumReadiness < 0.0 || Order.AbortConditions.MinimumReadiness > 1.0
			|| Order.AbortConditions.MinimumSupply < 0.0 || Order.AbortConditions.MinimumSupply > 1.0
			|| Order.Revision < 1 || Order.ChangedAt.GetTicks() <= 0
			|| Order.ChangeReason.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Operationsauftrag: %s"), *Order.Id.ToString()));
		}
		OrderIds.Add(Order.Id);
	}
	TSet<FString> OrderRevisionKeys;
	TMap<FName, int32> LatestOrderRevisions;
	TMap<FName, EMilStrategicOperationOrderStatus> LatestOrderStatuses;
	TMap<FName, FMilStrategicOperationOrder> LatestOrderStates;
	for (const FMilStrategicOperationOrderRevision& Revision : OperationOrderRevisions)
	{
		const FString Key = FString::Printf(TEXT("%s:%d"), *Revision.OrderId.ToString(), Revision.Revision);
		const bool bValid = !Revision.OrderId.IsNone() && !OrderRevisionKeys.Contains(Key)
			&& Revision.State.Id == Revision.OrderId && Revision.State.Revision == Revision.Revision
			&& Revision.RequestingActorId == Revision.State.RequestingActorId
			&& Revision.ChangedAt == Revision.State.ChangedAt
			&& Revision.ChangedAt.GetTicks() > 0 && !Revision.Reason.TrimStartAndEnd().IsEmpty();
		if (!bValid)
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Operationsauftragsrevision: %s r%d"),
				*Revision.OrderId.ToString(), Revision.Revision));
		OrderRevisionKeys.Add(Key);
		const int32 PreviousRevision = LatestOrderRevisions.FindRef(Revision.OrderId);
		if (Revision.Revision != PreviousRevision + 1)
			OutErrors.Add(FString::Printf(TEXT("Lueckenhafte Operationsauftragshistorie: %s"),
				*Revision.OrderId.ToString()));
		LatestOrderRevisions.Add(Revision.OrderId, Revision.Revision);
		LatestOrderStatuses.Add(Revision.OrderId, Revision.State.Status);
		LatestOrderStates.Add(Revision.OrderId, Revision.State);
	}
	for (const FMilStrategicOperationOrder& Order : OperationOrders)
	{
		const FMilStrategicOperationOrder* Historical = LatestOrderStates.Find(Order.Id);
		bool bAxisMatches = Historical && Historical->Axis.Num() == Order.Axis.Num();
		for (int32 Index = 0; bAxisMatches && Index < Order.Axis.Num(); ++Index)
			bAxisMatches = FMath::IsNearlyEqual(Historical->Axis[Index].Latitude, Order.Axis[Index].Latitude)
				&& FMath::IsNearlyEqual(Historical->Axis[Index].Longitude, Order.Axis[Index].Longitude);
		if (LatestOrderRevisions.FindRef(Order.Id) != Order.Revision
			|| LatestOrderStatuses.FindRef(Order.Id) != Order.Status || !Historical || !bAxisMatches
			|| Historical->DefinitionId != Order.DefinitionId
			|| Historical->RequestingActorId != Order.RequestingActorId
			|| Historical->SectionId != Order.SectionId || Historical->FormationIds != Order.FormationIds
			|| Historical->ObjectiveId != Order.ObjectiveId
			|| Historical->AssemblyNodeId != Order.AssemblyNodeId
			|| Historical->WithdrawalNodeId != Order.WithdrawalNodeId
			|| Historical->EarliestStart != Order.EarliestStart || Historical->ExpectedEnd != Order.ExpectedEnd
			|| !FMath::IsNearlyEqual(Historical->MainEffort, Order.MainEffort)
			|| Historical->RulesOfEngagementId != Order.RulesOfEngagementId
			|| !FMath::IsNearlyEqual(Historical->AbortConditions.MinimumReadiness,
				Order.AbortConditions.MinimumReadiness)
			|| !FMath::IsNearlyEqual(Historical->AbortConditions.MinimumSupply,
				Order.AbortConditions.MinimumSupply)
			|| Historical->AbortConditions.LatestEnd != Order.AbortConditions.LatestEnd
			|| Historical->AbortConditions.bAbortIfWithdrawalRouteUnavailable
				!= Order.AbortConditions.bAbortIfWithdrawalRouteUnavailable
			|| Historical->ChangeReason != Order.ChangeReason)
			OutErrors.Add(FString::Printf(TEXT("Operationsauftrag und Historie weichen ab: %s"),
				*Order.Id.ToString()));
	}

	TSet<FName> EngagementIds;
	for (const FMilStrategicEngagement& Engagement : Engagements)
	{
		bool bFormationsValid = Engagement.FormationIds.Num() >= 2;
		bool bHasSideA = false;
		bool bHasSideB = false;
		TSet<FName> UniqueFormationIds;
		for (FName FormationId : Engagement.FormationIds)
		{
			const FMilStrategicFormation* Formation = FindFormation(FormationId);
			bFormationsValid &= Formation && !UniqueFormationIds.Contains(FormationId);
			if (Formation) bHasSideA |= Formation->ActorId == Engagement.SideAActorId;
			if (Formation) bHasSideB |= Formation->ActorId == Engagement.SideBActorId;
			UniqueFormationIds.Add(FormationId);
		}
		bool bOrdersValid = true;
		TSet<FName> UniqueOrderIds;
		for (FName OrderId : Engagement.SourceOrderIds)
		{
			bOrdersValid &= FindOperationOrder(OrderId) != nullptr && !UniqueOrderIds.Contains(OrderId);
			UniqueOrderIds.Add(OrderId);
		}
		if (Engagement.Id.IsNone() || EngagementIds.Contains(Engagement.Id)
			|| !SectionIds.Contains(Engagement.SectionId)
			|| !Forces.FindActor(Engagement.SideAActorId) || !Forces.FindActor(Engagement.SideBActorId)
			|| Engagement.SideAActorId == Engagement.SideBActorId || !bFormationsValid || !bHasSideA || !bHasSideB
			|| (Engagement.InitiatorActorId != Engagement.SideAActorId
				&& Engagement.InitiatorActorId != Engagement.SideBActorId)
			|| !Engagement.Center.IsValid() || !FMath::IsFinite(Engagement.RadiusKm)
			|| Engagement.RadiusKm < 0.0 || !FMath::IsFinite(Engagement.ClosestDistanceKm)
			|| Engagement.ClosestDistanceKm < 0.0 || Engagement.WindowStart.GetTicks() <= 0
			|| Engagement.WindowEnd <= Engagement.WindowStart || Engagement.SourceSectionRevision < 1
			|| Engagement.SourceRelationRevision < 1 || !bOrdersValid
			|| Engagement.TriggerExplanation.TrimStartAndEnd().IsEmpty()
			|| Engagement.Revision < 1 || Engagement.ChangedAt.GetTicks() <= 0
			|| Engagement.ChangeReason.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges strategisches Gefecht: %s"),
				*Engagement.Id.ToString()));
		}
		EngagementIds.Add(Engagement.Id);
	}
	TSet<FString> EngagementRevisionKeys;
	TMap<FName, int32> LatestEngagementRevisions;
	TMap<FName, FMilStrategicEngagement> LatestEngagementStates;
	for (const FMilStrategicEngagementRevision& Revision : EngagementRevisions)
	{
		const FString Key = FString::Printf(TEXT("%s:%d"), *Revision.EngagementId.ToString(), Revision.Revision);
		const bool bValid = !Revision.EngagementId.IsNone() && !EngagementRevisionKeys.Contains(Key)
			&& Revision.State.Id == Revision.EngagementId && Revision.State.Revision == Revision.Revision
			&& Revision.ChangedAt == Revision.State.ChangedAt && Revision.ChangedAt.GetTicks() > 0
			&& !Revision.Reason.TrimStartAndEnd().IsEmpty()
			&& (Revision.RequestingActorId.IsNone()
				|| Revision.RequestingActorId == Revision.State.SideAActorId
				|| Revision.RequestingActorId == Revision.State.SideBActorId);
		if (!bValid)
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Gefechtskandidatenrevision: %s r%d"),
				*Revision.EngagementId.ToString(), Revision.Revision));
		EngagementRevisionKeys.Add(Key);
		const int32 PreviousRevision = LatestEngagementRevisions.FindRef(Revision.EngagementId);
		if (Revision.Revision != PreviousRevision + 1)
			OutErrors.Add(FString::Printf(TEXT("Lueckenhafte Gefechtskandidatenhistorie: %s"),
				*Revision.EngagementId.ToString()));
		LatestEngagementRevisions.Add(Revision.EngagementId, Revision.Revision);
		LatestEngagementStates.Add(Revision.EngagementId, Revision.State);
	}
	for (const FMilStrategicEngagement& Engagement : Engagements)
	{
		const FMilStrategicEngagement* Historical = LatestEngagementStates.Find(Engagement.Id);
		if (!Historical || LatestEngagementRevisions.FindRef(Engagement.Id) != Engagement.Revision
			|| Historical->SectionId != Engagement.SectionId || Historical->FormationIds != Engagement.FormationIds
			|| Historical->Status != Engagement.Status || Historical->ResolutionMode != Engagement.ResolutionMode
			|| Historical->SourceSectionRevision != Engagement.SourceSectionRevision
			|| Historical->SourceRelationRevision != Engagement.SourceRelationRevision
			|| Historical->SourceOrderIds != Engagement.SourceOrderIds
			|| Historical->Trigger != Engagement.Trigger || Historical->ChangeReason != Engagement.ChangeReason)
		{
			OutErrors.Add(FString::Printf(TEXT("Gefechtskandidat und Historie weichen ab: %s"),
				*Engagement.Id.ToString()));
		}
	}

	TSet<FName> BattlePackageIds;
	TSet<FName> ActiveBattleFormationIds;
	for (const FMilStrategicBattlePackageRecord& Package : BattlePackages)
	{
		const FMilStrategicEngagement* Engagement = Engagements.FindByPredicate(
			[&Package](const auto& Candidate) { return Candidate.Id == Package.EngagementId; });
		const FMilStrategicFrontSection* Section = FrontSections.FindByPredicate(
			[&Package](const auto& Candidate) { return Candidate.Id == Package.SectionId; });
		const FMilFrontLine* PackageFront = Section ? FrontLines.FindByPredicate(
			[Section](const auto& Candidate) { return Candidate.Id == Section->FrontId; }) : nullptr;
		const FMilStrategicBattleMapDefinition* BattleMap = Operations.FindBattleMap(Package.BattleMapId);
		const FMilStrategicResolutionProfileDefinition* Profile =
			Operations.FindResolutionProfile(Package.ResolutionProfileId);
		TSet<FName> SnapshotFormationIds;
		TMap<FName, const FMilStrategicBattleFormationSnapshot*> Snapshots;
		bool bSnapshotsValid = !Package.Formations.IsEmpty();
		for (const FMilStrategicBattleFormationSnapshot& Snapshot : Package.Formations)
		{
			const FMilStrategicFormation* Formation = FindFormation(Snapshot.FormationId);
			const bool bDuplicateActive = Package.bActive
				&& ActiveBattleFormationIds.Contains(Snapshot.FormationId);
			TSet<FName> PersonnelIds;
			bool bPersonnelValid = !Snapshot.Personnel.IsEmpty();
			for (const FMilStrategicBattlePersonnelSnapshot& Personnel : Snapshot.Personnel)
			{
				bPersonnelValid &= !Personnel.CategoryId.IsNone() && !PersonnelIds.Contains(Personnel.CategoryId)
					&& Personnel.Assigned >= 0 && Personnel.Deployable >= 0 && Personnel.Wounded >= 0
					&& Personnel.Unavailable >= 0 && Personnel.Deployable <= Personnel.Assigned
					&& Personnel.SourceRevision >= 1;
				PersonnelIds.Add(Personnel.CategoryId);
			}
			TSet<FName> SystemIds;
			bool bSystemsValid = !Snapshot.Systems.IsEmpty();
			for (const FMilStrategicBattleSystemSnapshot& System : Snapshot.Systems)
			{
				bSystemsValid &= !System.SystemId.IsNone() && !SystemIds.Contains(System.SystemId)
					&& System.Present >= 0 && System.Operational >= 0 && System.Damaged >= 0
					&& System.InMaintenance >= 0 && System.Operational <= System.Present
					&& System.SourceRevision >= 1;
				SystemIds.Add(System.SystemId);
			}
			TSet<EMilStrategicCapabilityDimension> CapabilityDimensions;
			bool bCapabilitiesValid = !Snapshot.Capabilities.IsEmpty();
			for (const FMilStrategicBattleCapabilitySnapshot& Capability : Snapshot.Capabilities)
			{
				bCapabilitiesValid &= !CapabilityDimensions.Contains(Capability.Dimension)
					&& FMath::IsFinite(Capability.BaseValue) && Capability.BaseValue >= 0.0
					&& FMath::IsFinite(Capability.AdjustedValue) && Capability.AdjustedValue >= 0.0;
				CapabilityDimensions.Add(Capability.Dimension);
			}
			if (Profile)
			{
				for (EMilStrategicCapabilityDimension Required : Profile->RequiredDimensions)
					bCapabilitiesValid &= CapabilityDimensions.Contains(Required);
			}
			bSnapshotsValid &= Formation && !SnapshotFormationIds.Contains(Snapshot.FormationId)
				&& !bDuplicateActive && Snapshot.ActorId == (Formation ? Formation->ActorId : NAME_None)
				&& Snapshot.FormationDefinitionId == (Formation ? Formation->FormationDefinitionId : NAME_None)
				&& Snapshot.Position.IsValid() && Snapshot.SourceFormationRevision >= 1
				&& Snapshot.Supply.FormationId == Snapshot.FormationId
				&& Snapshot.Supply.Inventory.bAmountsKnown
				&& Snapshot.Supply.Inventory.Revision >= 1 && bPersonnelValid && bSystemsValid
				&& bCapabilitiesValid
				&& FMath::IsFinite(Snapshot.DerivedReadiness)
				&& Snapshot.DerivedReadiness >= 0.0 && Snapshot.DerivedReadiness <= 1.0;
			SnapshotFormationIds.Add(Snapshot.FormationId);
			Snapshots.Add(Snapshot.FormationId, &Snapshot);
			if (Package.bActive) ActiveBattleFormationIds.Add(Snapshot.FormationId);
		}
		bool bKnownEnemyValid = Engagement != nullptr;
		TSet<FName> SideAKnown;
		for (FName FormationId : Package.SideAKnownEnemyFormationIds)
		{
			const FMilStrategicFormation* Formation = FindFormation(FormationId);
			bKnownEnemyValid &= Formation && Engagement && Formation->ActorId == Engagement->SideBActorId
				&& SnapshotFormationIds.Contains(FormationId) && !SideAKnown.Contains(FormationId);
			SideAKnown.Add(FormationId);
		}
		TSet<FName> SideBKnown;
		for (FName FormationId : Package.SideBKnownEnemyFormationIds)
		{
			const FMilStrategicFormation* Formation = FindFormation(FormationId);
			bKnownEnemyValid &= Formation && Engagement && Formation->ActorId == Engagement->SideAActorId
				&& SnapshotFormationIds.Contains(FormationId) && !SideBKnown.Contains(FormationId);
			SideBKnown.Add(FormationId);
		}
		TSet<FString> ReservationKeys;
		bool bReservationsValid = !Package.ResourceReservations.IsEmpty();
		for (const FMilStrategicBattleResourceReservation& Reservation : Package.ResourceReservations)
		{
			const FString Key = Reservation.FormationId.ToString() + TEXT("|") + Reservation.ResourceId.ToString();
			const FMilStrategicBattleFormationSnapshot* const* SnapshotPtr = Snapshots.Find(Reservation.FormationId);
			const FMilStrategicFormationSupplyState* CurrentSupply = FindFormationSupply(Reservation.FormationId);
			const FMilStrategicBattleFormationSnapshot* Snapshot = SnapshotPtr ? *SnapshotPtr : nullptr;
			auto FindAmount = [](const TArray<FMilStrategicResourceAmount>& Amounts, FName ResourceId)
			{
				const FMilStrategicResourceAmount* Amount = Amounts.FindByPredicate(
					[ResourceId](const auto& Candidate) { return Candidate.ResourceId == ResourceId; });
				return Amount ? Amount->Quantity : int64(0);
			};
			const int64 SourceTotal = Snapshot
				? FindAmount(Snapshot->Supply.Inventory.Amounts, Reservation.ResourceId) : 0;
			const int64 SourceReserved = Snapshot
				? FindAmount(Snapshot->Supply.Inventory.ReservedAmounts, Reservation.ResourceId) : 0;
			const int64 CurrentReserved = CurrentSupply
				? FindAmount(CurrentSupply->Inventory.ReservedAmounts, Reservation.ResourceId) : 0;
			bReservationsValid &= !Reservation.FormationId.IsNone() && !Reservation.ResourceId.IsNone()
				&& !ReservationKeys.Contains(Key) && Snapshot && CurrentSupply
				&& Reservation.MaximumConsumption > 0
				&& Reservation.MaximumConsumption <= SourceTotal - SourceReserved
				&& Reservation.SourceInventoryRevision == Snapshot->Supply.Inventory.Revision
				&& (!Package.bActive || CurrentReserved >= Reservation.MaximumConsumption);
			ReservationKeys.Add(Key);
		}
		TSet<FName> SourceOrderIds;
		bool bOrdersValid = Package.SourceOrderIds.Num() == Package.SourceOrders.Num();
		for (const FMilStrategicOperationOrder& Order : Package.SourceOrders)
		{
			bOrdersValid &= Package.SourceOrderIds.Contains(Order.Id) && !SourceOrderIds.Contains(Order.Id);
			SourceOrderIds.Add(Order.Id);
		}
		if (Package.Id.IsNone() || BattlePackageIds.Contains(Package.Id)
			|| !Engagement || Package.ContentHash.Len() != 64
			|| Package.ContentHash != Package.ComputeContentHash()
			|| Package.SourceSessionRevision != FormatVersion || Package.SourceEngagementRevision < 1
			|| Package.SourceSectionRevision < 1 || Package.SourceFrontRevision < 1
			|| Package.CreatedAt.GetTicks() <= 0
			|| (Package.bActive && Package.SourceEngagementRevision != Engagement->Revision)
			|| (!Package.bActive && (Engagement->Revision != Package.SourceEngagementRevision + 1
				|| Engagement->Status != EMilStrategicEngagementStatus::Completed))
			|| Package.ResolutionMode != Engagement->ResolutionMode
			|| Package.SideAActorId != Engagement->SideAActorId
			|| Package.SideBActorId != Engagement->SideBActorId
			|| Package.InitiatorActorId != Engagement->InitiatorActorId
			|| !Section || Package.SourceSectionRevision != Section->Revision || !PackageFront
			|| (Package.bActive && PackageFront && Package.SourceFrontRevision != PackageFront->Revision)
			|| (!Package.bActive && PackageFront && PackageFront->Revision < Package.SourceFrontRevision)
			|| Package.SectionId != Engagement->SectionId
			|| !FMath::IsNearlyEqual(Package.Center.Latitude, Engagement->Center.Latitude)
			|| !FMath::IsNearlyEqual(Package.Center.Longitude, Engagement->Center.Longitude)
			|| !FMath::IsNearlyEqual(Package.RadiusKm, Engagement->RadiusKm)
			|| Package.MapPackageRevision != MapPackageRevision
			|| Package.ForcePackageRevision != ForcePackageRevision
			|| Package.PoliticsPackageRevision != PoliticsPackageRevision
			|| Package.LogisticsPackageRevision != LogisticsPackageRevision
			|| Package.UnitValuesPackageRevision != UnitValuesPackageRevision
			|| Package.OperationsPackageRevision != Operations.PackageRevision
			|| !BattleMap || BattleMap->MapAssetPath != Package.MapAssetPath
			|| !Profile || Profile->Mode != Package.ResolutionMode
			|| !bSnapshotsValid || SnapshotFormationIds.Num() != Engagement->FormationIds.Num()
			|| Engagement->FormationIds.ContainsByPredicate(
				[&SnapshotFormationIds](FName Id) { return !SnapshotFormationIds.Contains(Id); })
			|| !bKnownEnemyValid || !bReservationsValid || !bOrdersValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Battle-Package-Datensatz: %s"),
				*Package.Id.ToString()));
		}
		BattlePackageIds.Add(Package.Id);
	}
	TSet<FName> ReportIds;
	TSet<FName> ReportedPackageIds;
	for (const FMilStrategicBattleReportRecord& Report : BattleReports)
	{
		const FMilStrategicBattlePackageRecord* Package = BattlePackages.FindByPredicate(
			[&Report](const auto& Candidate) { return Candidate.Id == Report.BattlePackageId; });
		const FMilStrategicResolutionProfileDefinition* Profile = Package
			? Operations.FindResolutionProfile(Package->ResolutionProfileId) : nullptr;
		bool bPhasesValid = Package && Profile && Report.Phases.Num() == Profile->Phases.Num();
		for (int32 PhaseIndex = 0; PhaseIndex < Report.Phases.Num(); ++PhaseIndex)
		{
			const FMilStrategicBattlePhaseResult& Phase = Report.Phases[PhaseIndex];
			const FMilStrategicBattlePhaseDefinition* Definition = Operations.FindBattlePhase(Phase.Phase);
			bPhasesValid &= Profile && PhaseIndex < Profile->Phases.Num()
				&& Profile->Phases[PhaseIndex] == Phase.Phase && Definition
				&& FMath::IsFinite(Phase.SideAPhaseShare) && Phase.SideAPhaseShare >= 0.0
				&& Phase.SideAPhaseShare <= 1.0 && FMath::IsFinite(Phase.RandomFactor)
				&& Phase.SideAPersonnelEffects >= 0 && Phase.SideBPersonnelEffects >= 0
				&& Phase.SideASystemEffects >= 0 && Phase.SideBSystemEffects >= 0
				&& !Phase.Explanation.TrimStartAndEnd().IsEmpty();
			if (Definition)
			{
				bPhasesValid &= Phase.RandomFactor >= 1.0 - Definition->RandomVariance - UE_DOUBLE_SMALL_NUMBER
					&& Phase.RandomFactor <= 1.0 + Definition->RandomVariance + UE_DOUBLE_SMALL_NUMBER
					&& Phase.Dimensions.Num() == Definition->CapabilityWeights.Num();
				TSet<EMilStrategicCapabilityDimension> Dimensions;
				for (const FMilStrategicBattlePhaseDimensionResult& Dimension : Phase.Dimensions)
				{
					const FMilStrategicBattleCapabilityWeight* Weight =
						Definition->CapabilityWeights.FindByPredicate([&Dimension](const auto& Candidate)
						{ return Candidate.Dimension == Dimension.Dimension; });
					bPhasesValid &= Weight && !Dimensions.Contains(Dimension.Dimension)
						&& Weight && FMath::IsNearlyEqual(Weight->Weight, Dimension.Weight)
						&& FMath::IsFinite(Dimension.SideAValue) && Dimension.SideAValue >= 0.0
						&& FMath::IsFinite(Dimension.SideBValue) && Dimension.SideBValue >= 0.0
						&& FMath::IsFinite(Dimension.SideAShare) && Dimension.SideAShare >= 0.0
						&& Dimension.SideAShare <= 1.0
						&& !Dimension.Explanation.TrimStartAndEnd().IsEmpty();
					Dimensions.Add(Dimension.Dimension);
				}
			}
		}
		TSet<FName> OutcomeFormationIds;
		bool bOutcomesValid = Package && Report.FormationOutcomes.Num() == Package->Formations.Num();
		for (const FMilStrategicBattleFormationOutcome& Outcome : Report.FormationOutcomes)
		{
			const FMilStrategicBattleFormationSnapshot* Snapshot = Package
				? Package->Formations.FindByPredicate([&Outcome](const auto& Candidate)
				{ return Candidate.FormationId == Outcome.FormationId; }) : nullptr;
			bOutcomesValid &= Snapshot && !OutcomeFormationIds.Contains(Outcome.FormationId)
				&& FMath::IsFinite(Outcome.MoraleDelta) && Outcome.MoraleDelta >= -1.0
				&& Outcome.MoraleDelta <= 1.0 && FMath::IsFinite(Outcome.ExperienceDelta)
				&& Outcome.ExperienceDelta >= 0.0 && Outcome.ExperienceDelta <= 1.0
				&& FMath::IsFinite(Outcome.DisplacementKm)
				&& Package && FMath::Abs(Outcome.DisplacementKm) <= Package->RadiusKm + UE_DOUBLE_SMALL_NUMBER;
			OutcomeFormationIds.Add(Outcome.FormationId);
			TSet<FName> PersonnelIds;
			for (const FMilStrategicBattlePersonnelEffect& Effect : Outcome.Personnel)
			{
				const FMilStrategicBattlePersonnelSnapshot* Source = Snapshot
					? Snapshot->Personnel.FindByPredicate([&Effect](const auto& Candidate)
					{ return Candidate.CategoryId == Effect.CategoryId; }) : nullptr;
				const int32 Total = Effect.Killed + Effect.Wounded + Effect.Missing + Effect.Captured;
				bOutcomesValid &= Source && !PersonnelIds.Contains(Effect.CategoryId)
					&& Effect.Killed >= 0 && Effect.Wounded >= 0 && Effect.Missing >= 0
					&& Effect.Captured >= 0 && Source && Total <= Source->Deployable;
				PersonnelIds.Add(Effect.CategoryId);
			}
			bOutcomesValid &= Snapshot && Outcome.Personnel.Num() == Snapshot->Personnel.Num();
			TSet<FName> SystemIds;
			for (const FMilStrategicBattleSystemEffect& Effect : Outcome.Systems)
			{
				const FMilStrategicBattleSystemSnapshot* Source = Snapshot
					? Snapshot->Systems.FindByPredicate([&Effect](const auto& Candidate)
					{ return Candidate.SystemId == Effect.SystemId; }) : nullptr;
				bOutcomesValid &= Source && !SystemIds.Contains(Effect.SystemId)
					&& Effect.Destroyed >= 0 && Effect.Damaged >= 0
					&& Source && Effect.Destroyed + Effect.Damaged <= Source->Operational;
				SystemIds.Add(Effect.SystemId);
			}
			bOutcomesValid &= Snapshot && Outcome.Systems.Num() == Snapshot->Systems.Num();
			TSet<FName> ResourceIds;
			for (const FMilStrategicBattleResourceEffect& Effect : Outcome.Resources)
			{
				const FMilStrategicBattleResourceReservation* Reservation = Package
					? Package->ResourceReservations.FindByPredicate([&Outcome, &Effect](const auto& Candidate)
					{ return Candidate.FormationId == Outcome.FormationId
						&& Candidate.ResourceId == Effect.ResourceId; }) : nullptr;
				bOutcomesValid &= Reservation && !ResourceIds.Contains(Effect.ResourceId)
					&& Effect.Consumed >= 0 && Reservation
					&& Effect.Consumed <= Reservation->MaximumConsumption;
				ResourceIds.Add(Effect.ResourceId);
			}
			const int32 ExpectedResources = Package ? Package->ResourceReservations.FilterByPredicate(
				[&Outcome](const auto& Candidate) { return Candidate.FormationId == Outcome.FormationId; }).Num() : 0;
			bOutcomesValid &= Outcome.Resources.Num() == ExpectedResources;
		}
		bool bInfrastructureValid = Package != nullptr;
		TSet<FName> InfrastructureIds;
		for (const FMilStrategicBattleInfrastructureEffect& Effect : Report.InfrastructureEffects)
		{
			bInfrastructureValid &= !Effect.ObjectId.IsNone() && Package
				&& Package->InfrastructureNodeIds.Contains(Effect.ObjectId)
				&& !InfrastructureIds.Contains(Effect.ObjectId) && FMath::IsFinite(Effect.DamageFraction)
				&& Effect.DamageFraction >= 0.0 && Effect.DamageFraction <= 1.0
				&& !Effect.Explanation.TrimStartAndEnd().IsEmpty();
			InfrastructureIds.Add(Effect.ObjectId);
		}
		if (Report.Id.IsNone() || ReportIds.Contains(Report.Id)
			|| ReportedPackageIds.Contains(Report.BattlePackageId) || !Package
			|| Report.BattlePackageHash.Len() != 64 || Report.BattlePackageHash != Package->ContentHash
			|| Report.ContentHash.Len() != 64 || Report.ContentHash != Report.ComputeContentHash()
			|| Report.ResolutionMode != Package->ResolutionMode || Report.RandomSeed != Package->RandomSeed
			|| Report.CreatedAt.GetTicks() <= 0 || !bPhasesValid || !bOutcomesValid
			|| !bInfrastructureValid || !FMath::IsFinite(Report.TerritorialShiftKm)
			|| FMath::Abs(Report.TerritorialShiftKm) > Package->RadiusKm + UE_DOUBLE_SMALL_NUMBER
			|| Report.Summary.TrimStartAndEnd().IsEmpty()
			|| (Report.bApplied && (Report.AppliedAt.GetTicks() <= 0 || (Package && Package->bActive)))
			|| (!Report.bApplied && Report.AppliedAt.GetTicks() > 0))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Gefechtsbericht-Datensatz: %s"),
				*Report.Id.ToString()));
		}
		ReportIds.Add(Report.Id);
		ReportedPackageIds.Add(Report.BattlePackageId);
	}
	TSet<FName> ApplicationIds;
	TSet<FName> AppliedReportIds;
	for (const FMilStrategicBattleReportApplication& Application : BattleReportApplications)
	{
		const FMilStrategicBattleReportRecord* Report = BattleReports.FindByPredicate(
			[&Application](const auto& Candidate) { return Candidate.Id == Application.BattleReportId; });
		const FMilStrategicBattlePackageRecord* Package = BattlePackages.FindByPredicate(
			[&Application](const auto& Candidate) { return Candidate.Id == Application.BattlePackageId; });
		const FMilStrategicFrontSection* Section = Package ? FrontSections.FindByPredicate(
			[Package](const auto& Candidate) { return Candidate.Id == Package->SectionId; }) : nullptr;
		const FMilFrontLine* Front = Section ? FrontLines.FindByPredicate(
			[Section](const auto& Candidate) { return Candidate.Id == Section->FrontId; }) : nullptr;
		if (Application.Id.IsNone() || ApplicationIds.Contains(Application.Id)
			|| AppliedReportIds.Contains(Application.BattleReportId) || !Report || !Package
			|| Report->BattlePackageId != Package->Id || !Report->bApplied || Package->bActive
			|| Application.BattleReportHash != Report->ContentHash
			|| Application.SourceSectionRevision != Package->SourceSectionRevision
			|| !Front || Application.ResultingFrontRevision < Package->SourceFrontRevision
			|| (Front && Application.ResultingFrontRevision > Front->Revision)
			|| Application.PersonnelEffectCount < 0 || Application.SystemEffectCount < 0
			|| Application.ResourceEffectCount < 0 || Application.InfrastructureEffectCount < 0
			|| Application.AppliedAt != Report->AppliedAt || Application.AppliedAt.GetTicks() <= 0
			|| Application.Reason.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Gefechtsbericht-Ruecklauf: %s"),
				*Application.Id.ToString()));
		}
		ApplicationIds.Add(Application.Id);
		AppliedReportIds.Add(Application.BattleReportId);
	}
	for (const FMilStrategicBattleReportRecord& Report : BattleReports)
	{
		if (Report.bApplied != AppliedReportIds.Contains(Report.Id))
			OutErrors.Add(FString::Printf(TEXT("Gefechtsbericht und Ruecklaufhistorie weichen ab: %s"),
				*Report.Id.ToString()));
	}
	return OutErrors.IsEmpty();
}

bool FMilWorldMapSession::MigrateToLatest(const FMilWorldMapDocument& Map, FString* OutError)
{
	return MigrateToLatest(Map, nullptr, OutError, nullptr, nullptr);
}

bool FMilWorldMapSession::MigrateToLatest(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage* Forces, FString* OutError, const FMilStrategicPoliticsPackage* Politics,
	const FMilStrategicLogisticsPackage* Logistics, const FMilStrategicUnitValuesPackage* UnitValues,
	const FMilStrategicOperationsPackage* Operations)
{
	if (FormatVersion > LatestFormatVersion || FormatVersion < 1)
	{
		if (OutError) *OutError = FString::Printf(TEXT("Nicht unterstuetzte Weltkarten-Sessionversion %d"), FormatVersion);
		return false;
	}
	if (FormatVersion <= 2)
	{
		if (FormatVersion == 1)
		{
			MapPackageId = Map.PackageId;
			MapPackageRevision = Map.PackageRevision;
		}
		if (InfrastructureStates.IsEmpty())
		{
			for (const FMilInfrastructureNode& Node : Map.InfrastructureNodes)
			{
				FMilInfrastructureStatus& Status = InfrastructureStates.AddDefaulted_GetRef();
				Status.ObjectId = Node.Id;
				Status.bTransportLink = false;
				const FMilWorldMapRegion* Region = Map.FindRegion(Node.RegionId);
				Status.ControllerStateId = Region ? Region->StateId : NAME_None;
				Status.ChangedAt = CurrentTime;
			}
			for (const FMilTransportLink& Link : Map.TransportLinks)
			{
				FMilInfrastructureStatus& Status = InfrastructureStates.AddDefaulted_GetRef();
				Status.ObjectId = Link.Id;
				Status.bTransportLink = true;
				const FMilInfrastructureNode* FromNode = Map.FindNode(Link.FromNodeId);
				const FMilWorldMapRegion* Region = FromNode ? Map.FindRegion(FromNode->RegionId) : nullptr;
				Status.ControllerStateId = Region ? Region->StateId : NAME_None;
				Status.Condition = Link.bBlocked ? EMilInfrastructureCondition::Blocked : EMilInfrastructureCondition::Intact;
				Status.RemainingCapacityFactor = Link.bBlocked ? 0.0 : 1.0;
				Status.ChangedAt = CurrentTime;
			}
		}
	}
	if (FormatVersion <= 3)
	{
		ForcePackageId = Forces ? Forces->PackageId : FName(TEXT("force-package:legacy-wk2"));
		ForcePackageRevision = Forces ? Forces->PackageRevision : TEXT("wk2-m7-migrated");
		FName MigratedStructureId = LegacyBattalionStructureId;
		if (Forces)
		{
			if (const FMilForceStructureDefinition* Battalion = Forces->Structures.FindByPredicate(
				[](const FMilForceStructureDefinition& Structure)
				{
					return Structure.Echelon == EMilStrategicEchelon::Battalion;
				}))
			{
				MigratedStructureId = Battalion->Id;
			}
		}
		for (FMilStrategicFormation& Formation : Formations)
		{
			if (Formation.StructureDefinitionId.IsNone()) Formation.StructureDefinitionId = MigratedStructureId;
		}
	}
	if (FormatVersion <= 4 && Forces)
	{
		InitializeActorStates(*Forces);
	}
	if (FormatVersion <= 5)
	{
		for (FMilStrategicFormation& Formation : Formations)
		{
			Formation.FormationDefinitionId = NAME_None;
			Formation.ActorId = NAME_None;
		}
	}
	if (FormatVersion <= 6)
	{
		SubordinationChanges.Reset();
		for (FMilStrategicFormation& Formation : Formations)
		{
			Formation.OperationalParentFormationId = NAME_None;
			Formation.Condition = FMilStrategicFormationCondition();
			Formation.Condition.Revision = 1;
			Formation.Condition.ChangedAt = CurrentTime;
			Formation.Condition.ChangeReason = TEXT("Aus Sessionformat 6 migriert; Soll-/Istwerte unbekannt");
		}
	}
	if (FormatVersion <= 7)
	{
		PoliticsPackageId = NAME_None;
		PoliticsPackageRevision.Reset();
		DiplomaticRelations.Reset();
		DiplomaticRelationChanges.Reset();
		DiplomaticAgreements.Reset();
		DiplomaticAgreementChanges.Reset();
		PoliticalGoals.Reset();
		DiplomaticProposals.Reset();
		PoliticalEvents.Reset();
		PoliticalAIDecisions.Reset();
		if (Politics) InitializePoliticsFromPackage(*Politics);
	}
	if (FormatVersion <= 8)
	{
		LogisticsPackageId = NAME_None;
		LogisticsPackageRevision.Reset();
		if (Logistics) InitializeLogisticsFromPackage(*Logistics);
	}
	if (FormatVersion <= 9 && Logistics)
	{
		LogisticsPackageId = Logistics->PackageId;
		LogisticsPackageRevision = Logistics->PackageRevision;
		InitializeTransportPoolsFromPackage(*Logistics);
		if (!FormationSupplyStates.IsEmpty()) RefreshSupplyDemands(*Logistics);
	}
	if (FormatVersion <= 10)
	{
		SupplyOrders.Reset();
		Shipments.Reset();
		LogisticsDisruptions.Reset();
		LogisticsEvents.Reset();
	}
	if (FormatVersion <= 11)
	{
		ProductionOrders.Reset();
		RestorationTasks.Reset();
		if (Logistics)
		{
			LogisticsPackageId = Logistics->PackageId;
			LogisticsPackageRevision = Logistics->PackageRevision;
		}
	}
	if (FormatVersion <= 12)
	{
		LogisticsAIDecisions.Reset();
		for (FMilStrategicActorState& State : ActorStates)
			State.NextLogisticsPlanningAt = CurrentTime;
	}
	if (FormatVersion <= 13)
	{
		for (FMilInfrastructureStatus& Status : InfrastructureStates)
		{
			if (!Status.bTransportLink || !Status.ControllerStateId.IsNone()) continue;
			const FMilTransportLink* Link = Map.TransportLinks.FindByPredicate(
				[&Status](const FMilTransportLink& Candidate) { return Candidate.Id == Status.ObjectId; });
			const FMilInfrastructureNode* FromNode = Link ? Map.FindNode(Link->FromNodeId) : nullptr;
			const FMilWorldMapRegion* Region = FromNode ? Map.FindRegion(FromNode->RegionId) : nullptr;
			Status.ControllerStateId = Region ? Region->StateId : NAME_None;
		}
	}
	if (FormatVersion <= 14)
	{
		UnitValuesPackageId = NAME_None;
		UnitValuesPackageRevision.Reset();
		if (UnitValues)
		{
			UnitValuesPackageId = UnitValues->PackageId;
			UnitValuesPackageRevision = UnitValues->PackageRevision;
		}
	}
	if (FormatVersion <= 15)
	{
		OperationsPackageId = NAME_None;
		OperationsPackageRevision.Reset();
		FrontSections.Reset();
		FrontSectionRevisions.Reset();
		FrontAssignments.Reset();
		FrontAssignmentRevisions.Reset();
		OperationOrders.Reset();
		OperationOrderRevisions.Reset();
		Engagements.Reset();
		EngagementRevisions.Reset();
		BattlePackages.Reset();
		BattleReports.Reset();
		if (Operations)
		{
			OperationsPackageId = Operations->PackageId;
			OperationsPackageRevision = Operations->PackageRevision;
		}
	}
	if (FormatVersion <= 16)
	{
		// WK8-M1: Alte Sessions bleiben beobachtbare Legacy-Sandboxes. Eine Migration darf weder Spielerakteur,
		// Schwierigkeit noch Siegbedingungen erfinden; nur ein bewusst gestartetes Freies Spiel aktiviert den Vertrag.
		FreePlay = FMilFreePlaySessionContract();
	}
	if (FormatVersion <= 17 && FreePlay.bEnabled)
	{
		// WK8-M3: Format 17 kann ein bewusst gestartetes Freies Spiel enthalten, aber noch keine Zielauswertung.
		// Die Migration bewahrt die Auswahl und erfindet weder Fortschritt noch einen Abschluss.
		FreePlay.EvaluationRevision = 0;
		FreePlay.VictoryConditionStates.Reset();
		FreePlay.WinnerActorIds.Reset();
		FreePlay.PlayerOutcome = EMilFreePlayOutcome::None;
		FreePlay.CompletedAt = FDateTime();
		FreePlay.CompletionReason.Reset();
		FreePlay.Lifecycle = EMilFreePlayLifecycle::Running;
	}
	if (FormatVersion <= 18)
	{
		// WK8-M4: Aeltere Sessions besitzen noch keinen gemeinsamen Phasenlauf.
		StrategicStepRevision = 0;
		StrategicStepHistory.Reset();
	}
	if (FormatVersion <= 19)
	{
		// WK8-M5: Aeltere Sessions besitzen noch keine erklaerbare strategische KI-Historie.
		FreePlayStrategicAIDecisions.Reset();
	}
	if (FormatVersion <= 20)
	{
		// WK8-M6: Alte Sessions besitzen keine belastbare Ereignisanwendungshistorie.
		FreePlay.EventApplications.Reset();
	}
	if (FormatVersion <= 21)
	{
		// WK9-M1: Eine WK8-Session bleibt nach Migration kampagnenlos. Auswahl und Fortschritt werden nie erfunden.
		Campaign = FMilCampaignSessionContract();
	}
	if (FormatVersion <= 23 && Campaign.bEnabled
		&& (Campaign.Lifecycle == EMilCampaignLifecycle::Running
			|| Campaign.Lifecycle == EMilCampaignLifecycle::Completed)
		&& Campaign.ChapterTransitions.IsEmpty() && !Campaign.ActiveChapterId.IsNone())
	{
		// WK9-M3: Format 23 belegt bereits den einmaligen Eintritt in sein aktives Startkapitel.
		// Die Migration materialisiert nur diesen vorhandenen Beleg und erfindet keinen Folgeuebergang.
		FMilCampaignChapterTransition InitialEntry;
		InitialEntry.Revision = 1;
		InitialEntry.ToChapterId = Campaign.ActiveChapterId;
		InitialEntry.OccurredAt = Campaign.StartedAt;
		InitialEntry.Reason = TEXT("WK9-M3 Migration: vorhandener initialer Kapiteleintritt");
		Campaign.ChapterRevision = 1;
		Campaign.ChapterTransitions.Add(MoveTemp(InitialEntry));
	}
	FormatVersion = LatestFormatVersion;
	return true;
}

FMilStrategicFormation* FMilWorldMapSession::FindFormation(FName Id)
{
	return Formations.FindByPredicate([Id](const FMilStrategicFormation& Formation) { return Formation.Id == Id; });
}

const FMilStrategicFormation* FMilWorldMapSession::FindFormation(FName Id) const
{
	return Formations.FindByPredicate([Id](const FMilStrategicFormation& Formation) { return Formation.Id == Id; });
}

FMilStrategicActorState* FMilWorldMapSession::FindActorState(FName Id)
{
	return ActorStates.FindByPredicate([Id](const FMilStrategicActorState& State) { return State.ActorId == Id; });
}

const FMilStrategicActorState* FMilWorldMapSession::FindActorState(FName Id) const
{
	return ActorStates.FindByPredicate([Id](const FMilStrategicActorState& State) { return State.ActorId == Id; });
}

FMilDiplomaticRelationState* FMilWorldMapSession::FindDiplomaticRelation(FName ActorAId, FName ActorBId)
{
	const FName RelationId = FMilStrategicPoliticsPackage::MakeRelationId(ActorAId, ActorBId);
	return DiplomaticRelations.FindByPredicate([RelationId](const FMilDiplomaticRelationState& Relation)
	{
		return Relation.RelationId == RelationId;
	});
}

const FMilDiplomaticRelationState* FMilWorldMapSession::FindDiplomaticRelation(
	FName ActorAId, FName ActorBId) const
{
	const FName RelationId = FMilStrategicPoliticsPackage::MakeRelationId(ActorAId, ActorBId);
	return DiplomaticRelations.FindByPredicate([RelationId](const FMilDiplomaticRelationState& Relation)
	{
		return Relation.RelationId == RelationId;
	});
}

bool FMilWorldMapSession::UpdateDiplomaticRelation(const FMilStrategicForcePackage& Forces,
	FName RequestingActorId, EMilStrategicControlMode RequestingMode, FName OtherActorId,
	EMilDiplomaticFormalState NewFormalState, EMilDiplomaticAttitude NewAttitude,
	bool bNewMetricsKnown, double NewTrust, double NewTension, double NewThreat,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (RequestingActorId.IsNone() || OtherActorId.IsNone() || RequestingActorId == OtherActorId)
		return Fail(TEXT("Beziehungsanforderung benoetigt zwei verschiedene Akteure"));
	if (RequestingMode != EMilStrategicControlMode::Human
		&& RequestingMode != EMilStrategicControlMode::AI)
		return Fail(TEXT("Nur Human- oder KI-Akteure duerfen Beziehungen aendern"));
	if (!Forces.FindActor(RequestingActorId) || !Forces.FindActor(OtherActorId))
		return Fail(TEXT("Beziehungsanforderung verweist auf unbekannten Akteur"));
	const FMilStrategicActorState* RequestingState = FindActorState(RequestingActorId);
	if (!RequestingState || RequestingState->ControlMode != RequestingMode)
		return Fail(TEXT("Steuerungsart stimmt nicht mit dem Akteurszustand ueberein"));
	FMilDiplomaticRelationState* Relation = FindDiplomaticRelation(RequestingActorId, OtherActorId);
	if (!Relation) return Fail(TEXT("Beziehung fehlt im politischen Sitzungszustand"));
	if (!IsM3FormalTransitionAllowed(Relation->FormalState, NewFormalState))
		return Fail(TEXT("Formaler Uebergang ist in WK4-M3 nicht erlaubt"));
	if (!AreDiplomaticMetricsValid(bNewMetricsKnown, NewTrust, NewTension, NewThreat))
		return Fail(TEXT("Bekannte politische Kennzahlen muessen zwischen 0 und 1 liegen"));
	if (Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Beziehungsrevision benoetigt eine Begruendung"));

	FMilDiplomaticRelationChange& Change = DiplomaticRelationChanges.AddDefaulted_GetRef();
	Change.RelationId = Relation->RelationId;
	Change.Revision = Relation->Revision + 1;
	Change.RequestingActorId = RequestingActorId;
	Change.PreviousFormalState = Relation->FormalState;
	Change.NewFormalState = NewFormalState;
	Change.PreviousAttitude = Relation->Attitude;
	Change.NewAttitude = NewAttitude;
	Change.bPreviousMetricsKnown = Relation->bMetricsKnown;
	Change.bNewMetricsKnown = bNewMetricsKnown;
	Change.PreviousTrust = Relation->Trust;
	Change.NewTrust = bNewMetricsKnown ? NewTrust : 0.0;
	Change.PreviousTension = Relation->Tension;
	Change.NewTension = bNewMetricsKnown ? NewTension : 0.0;
	Change.PreviousThreat = Relation->Threat;
	Change.NewThreat = bNewMetricsKnown ? NewThreat : 0.0;
	Change.ChangedAt = CurrentTime;
	Change.Reason = Reason.TrimStartAndEnd();

	Relation->FormalState = Change.NewFormalState;
	Relation->Attitude = Change.NewAttitude;
	Relation->bMetricsKnown = Change.bNewMetricsKnown;
	Relation->Trust = Change.NewTrust;
	Relation->Tension = Change.NewTension;
	Relation->Threat = Change.NewThreat;
	Relation->Revision = Change.Revision;
	Relation->ChangedAt = Change.ChangedAt;
	Relation->ChangeReason = Change.Reason;
	return true;
}

bool FMilWorldMapSession::ActivateDiplomaticAgreement(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	FName RequestingActorId, EMilStrategicControlMode RequestingMode, FName AgreementId,
	FName TemplateId, const TArray<FName>& SignatoryActorIds,
	const TArray<FMilStrategicAccessClause>& AccessClauses, const FDateTime& EndsAt,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	const FMilStrategicActorState* RequestingState = FindActorState(RequestingActorId);
	if ((RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| !RequestingState || RequestingState->ControlMode != RequestingMode)
		return Fail(TEXT("Nur passend gesteuerte Human- oder KI-Akteure duerfen Vertraege aktivieren"));
	if (AgreementId.IsNone() || DiplomaticAgreements.ContainsByPredicate(
		[AgreementId](const FMilDiplomaticAgreementState& Candidate) { return Candidate.Id == AgreementId; }))
		return Fail(TEXT("Vertrags-ID fehlt oder ist bereits vergeben"));
	const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
		[TemplateId](const FMilPoliticalAgreementTemplate& Candidate) { return Candidate.Id == TemplateId; });
	if (!AgreementTemplate) return Fail(TEXT("Unbekannte Vertragsvorlage"));
	TSet<FName> Signatories;
	for (FName ActorId : SignatoryActorIds)
	{
		if (!Forces.FindActor(ActorId) || Signatories.Contains(ActorId))
			return Fail(TEXT("Vertrag besitzt unbekannte oder doppelte Unterzeichner"));
		Signatories.Add(ActorId);
	}
	if (Signatories.Num() < 2 || !Signatories.Contains(RequestingActorId))
		return Fail(TEXT("Vertrag benoetigt mindestens zwei Unterzeichner einschließlich des anfordernden Akteurs"));
	if (EndsAt.GetTicks() > 0 && EndsAt <= CurrentTime)
		return Fail(TEXT("Vertragsende muss nach dem Sitzungszeitpunkt liegen"));
	if (Reason.TrimStartAndEnd().IsEmpty()) return Fail(TEXT("Vertragsaktivierung benoetigt eine Begruendung"));
	for (const FMilDiplomaticAgreementState& Existing : DiplomaticAgreements)
	{
		if (!Existing.bActive || Existing.TemplateId != TemplateId
			|| Existing.SignatoryActorIds.Num() != SignatoryActorIds.Num()) continue;
		bool bSameSignatories = true;
		for (FName ActorId : SignatoryActorIds) bSameSignatories &= Existing.SignatoryActorIds.Contains(ActorId);
		if (bSameSignatories) return Fail(TEXT("Gleichartiger Vertrag zwischen denselben Akteuren ist bereits aktiv"));
	}
	for (const FMilStrategicAccessClause& Clause : AccessClauses)
	{
		if ((!AgreementTemplate->bAllowsMilitaryAccess && !AgreementTemplate->bAllowsTransit)
			|| Clause.GrantingActorId == Clause.BeneficiaryActorId
			|| !Signatories.Contains(Clause.GrantingActorId)
			|| !Signatories.Contains(Clause.BeneficiaryActorId))
			return Fail(TEXT("Zugangsklausel passt nicht zu Vorlage oder Unterzeichnern"));
		for (FName StateId : Clause.StateIds) if (!Map.FindState(StateId)) return Fail(TEXT("Unbekannter Staat in Zugangsklausel"));
		for (FName RegionId : Clause.RegionIds) if (!Map.FindRegion(RegionId)) return Fail(TEXT("Unbekannte Region in Zugangsklausel"));
		for (FName NodeId : Clause.InfrastructureNodeIds) if (!Map.FindNode(NodeId)) return Fail(TEXT("Unbekannter Knoten in Zugangsklausel"));
	}

	FMilDiplomaticAgreementState& Agreement = DiplomaticAgreements.AddDefaulted_GetRef();
	Agreement.Id = AgreementId;
	Agreement.TemplateId = TemplateId;
	Agreement.SignatoryActorIds = SignatoryActorIds;
	Agreement.StartsAt = CurrentTime;
	Agreement.EndsAt = EndsAt;
	Agreement.bActive = true;
	Agreement.Revision = 1;
	Agreement.AccessClauses = AccessClauses;
	Agreement.ChangedAt = CurrentTime;
	Agreement.ChangeReason = Reason.TrimStartAndEnd();
	FMilDiplomaticAgreementChange& Change = DiplomaticAgreementChanges.AddDefaulted_GetRef();
	Change.AgreementId = Agreement.Id;
	Change.Revision = 1;
	Change.RequestingActorId = RequestingActorId;
	Change.bActive = true;
	Change.ChangedAt = CurrentTime;
	Change.Reason = Agreement.ChangeReason;
	return true;
}

bool FMilWorldMapSession::TerminateDiplomaticAgreement(const FMilStrategicForcePackage& Forces,
	FName RequestingActorId, EMilStrategicControlMode RequestingMode, FName AgreementId,
	const FString& Reason, FString* OutError)
{
	FMilDiplomaticAgreementState* Agreement = DiplomaticAgreements.FindByPredicate(
		[AgreementId](const FMilDiplomaticAgreementState& Candidate) { return Candidate.Id == AgreementId; });
	const FMilStrategicActorState* RequestingState = FindActorState(RequestingActorId);
	if (!Agreement || !Agreement->bActive || !Forces.FindActor(RequestingActorId)
		|| !Agreement->SignatoryActorIds.Contains(RequestingActorId))
	{
		if (OutError) *OutError = TEXT("Aktiver Vertrag oder berechtigter Unterzeichner fehlt");
		return false;
	}
	if ((RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| !RequestingState || RequestingState->ControlMode != RequestingMode
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Steuerungsart oder Begruendung fuer Vertragsbeendigung ist ungueltig");
		return false;
	}
	Agreement->bActive = false;
	Agreement->EndsAt = CurrentTime;
	++Agreement->Revision;
	Agreement->ChangedAt = CurrentTime;
	Agreement->ChangeReason = Reason.TrimStartAndEnd();
	FMilDiplomaticAgreementChange& Change = DiplomaticAgreementChanges.AddDefaulted_GetRef();
	Change.AgreementId = Agreement->Id;
	Change.Revision = Agreement->Revision;
	Change.RequestingActorId = RequestingActorId;
	Change.bActive = false;
	Change.ChangedAt = CurrentTime;
	Change.Reason = Agreement->ChangeReason;
	return true;
}

bool FMilWorldMapSession::CanActorAccessInfrastructure(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	FName ActorId, FName ObjectId, bool bTransportLink, EMilTransportMode TransportMode,
	FName* OutAgreementId) const
{
	if (OutAgreementId) *OutAgreementId = NAME_None;
	const FMilStrategicActorDefinition* Beneficiary = Forces.FindActor(ActorId);
	const FMilInfrastructureStatus* Status = FindInfrastructureStatus(ObjectId, bTransportLink);
	if (!Beneficiary || !Status || Status->ControllerStateId.IsNone()) return false;
	if (Beneficiary->StateId == Status->ControllerStateId) return true;
	const FMilStrategicActorDefinition* Controller = Forces.Actors.FindByPredicate([Status](
		const FMilStrategicActorDefinition& Candidate) { return Candidate.StateId == Status->ControllerStateId; });
	if (!Controller) return false;
	FName ObjectRegionId = NAME_None;
	FName ObjectStateId = NAME_None;
	if (bTransportLink)
	{
		const FMilTransportLink* Link = Map.TransportLinks.FindByPredicate([ObjectId](const FMilTransportLink& Candidate)
		{
			return Candidate.Id == ObjectId;
		});
		const FMilInfrastructureNode* Node = Link ? Map.FindNode(Link->FromNodeId) : nullptr;
		const FMilWorldMapRegion* Region = Node ? Map.FindRegion(Node->RegionId) : nullptr;
		if (Region) { ObjectRegionId = Region->Id; ObjectStateId = Region->StateId; }
	}
	else
	{
		const FMilInfrastructureNode* Node = Map.FindNode(ObjectId);
		const FMilWorldMapRegion* Region = Node ? Map.FindRegion(Node->RegionId) : nullptr;
		if (Region) { ObjectRegionId = Region->Id; ObjectStateId = Region->StateId; }
	}
	for (const FMilDiplomaticAgreementState& Agreement : DiplomaticAgreements)
	{
		if (!Agreement.bActive || Agreement.StartsAt > CurrentTime
			|| (Agreement.EndsAt.GetTicks() > 0 && Agreement.EndsAt <= CurrentTime)) continue;
		const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
			[&Agreement](const FMilPoliticalAgreementTemplate& Candidate) { return Candidate.Id == Agreement.TemplateId; });
		if (!AgreementTemplate) continue;
		for (const FMilStrategicAccessClause& Clause : Agreement.AccessClauses)
		{
			if (Clause.GrantingActorId != Controller->Id || Clause.BeneficiaryActorId != ActorId
				|| (!Clause.AllowedDomains.IsEmpty() && !Clause.AllowedDomains.Contains(EMilStrategicDomain::Land))) continue;
			if (bTransportLink && (!AgreementTemplate->bAllowsTransit
				|| (!Clause.AllowedTransportModes.IsEmpty() && !Clause.AllowedTransportModes.Contains(TransportMode)))) continue;
			if (!bTransportLink && !AgreementTemplate->bAllowsMilitaryAccess) continue;
			const bool bGlobalScope = Clause.StateIds.IsEmpty() && Clause.RegionIds.IsEmpty()
				&& Clause.InfrastructureNodeIds.IsEmpty();
			const bool bInScope = bGlobalScope || Clause.StateIds.Contains(ObjectStateId)
				|| Clause.RegionIds.Contains(ObjectRegionId)
				|| (!bTransportLink && Clause.InfrastructureNodeIds.Contains(ObjectId));
			if (!bInScope) continue;
			if (OutAgreementId) *OutAgreementId = Agreement.Id;
			return true;
		}
	}
	return false;
}

bool FMilWorldMapSession::SetPoliticalGoal(const FMilStrategicForcePackage& Forces,
	const FMilStrategicPoliticsPackage& Politics, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, FName GoalId, EMilPoliticalGoalType Type,
	FName TargetActorId, double Priority, double Progress, const FDateTime& DueAt,
	const FString& Reason, FString* OutError)
{
	const FMilStrategicActorState* RequestingState = FindActorState(RequestingActorId);
	const bool bTypeAllowed = Politics.GoalProfiles.ContainsByPredicate([Type](
		const FMilPoliticalGoalProfileDefinition& Profile) { return Profile.AllowedGoals.Contains(Type); });
	if ((RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| !RequestingState || RequestingState->ControlMode != RequestingMode || GoalId.IsNone()
		|| !Forces.FindActor(RequestingActorId) || (!TargetActorId.IsNone() && !Forces.FindActor(TargetActorId))
		|| TargetActorId == RequestingActorId || !bTypeAllowed || Priority < 0.0 || Priority > 1.0
		|| Progress < 0.0 || Progress > 1.0 || (DueAt.GetTicks() > 0 && DueAt <= CurrentTime)
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Politisches Ziel, Steuerungsrecht, Werte oder Frist ist ungueltig");
		return false;
	}
	FMilPoliticalGoalState* Goal = PoliticalGoals.FindByPredicate(
		[GoalId](const FMilPoliticalGoalState& Candidate) { return Candidate.Id == GoalId; });
	if (Goal && Goal->ActorId != RequestingActorId)
	{
		if (OutError) *OutError = TEXT("Politisches Ziel gehoert einem anderen Akteur");
		return false;
	}
	if (!Goal)
	{
		Goal = &PoliticalGoals.AddDefaulted_GetRef();
		Goal->Id = GoalId;
		Goal->ActorId = RequestingActorId;
		Goal->Revision = 1;
	}
	else ++Goal->Revision;
	Goal->Type = Type;
	Goal->TargetActorId = TargetActorId;
	Goal->Priority = Priority;
	Goal->Progress = Progress;
	Goal->DueAt = DueAt;
	Goal->ChangedAt = CurrentTime;
	Goal->ChangeReason = Reason.TrimStartAndEnd();
	if (FMilStrategicActorState* ActorState = FindActorState(RequestingActorId))
	{
		if (!ActorState->PriorityGoalIds.Contains(GoalId)) ActorState->PriorityGoalIds.Add(GoalId);
	}
	AddPoliticalEvent(*this, TEXT("GoalChanged"), {RequestingActorId},
		FString::Printf(TEXT("Politisches Ziel %s revisioniert."), *GoalId.ToString()),
		Goal->ChangeReason, NAME_None, NAME_None, NAME_None, GoalId, Goal->Revision);
	return true;
}

bool FMilWorldMapSession::CreateDiplomaticProposal(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	FName SenderActorId, EMilStrategicControlMode RequestingMode, FName ProposalId,
	const TArray<FName>& RecipientActorIds, FName AgreementTemplateId,
	const TArray<FMilStrategicAccessClause>& AccessClauses, const FDateTime& ExpiresAt,
	const FString& Reason, FString* OutError)
{
	const FMilStrategicActorState* SenderState = FindActorState(SenderActorId);
	const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
		[AgreementTemplateId](const FMilPoliticalAgreementTemplate& Candidate)
		{
			return Candidate.Id == AgreementTemplateId;
		});
	if ((RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| !SenderState || SenderState->ControlMode != RequestingMode || !AgreementTemplate
		|| ProposalId.IsNone() || DiplomaticProposals.ContainsByPredicate(
			[ProposalId](const FMilDiplomaticProposal& Candidate) { return Candidate.Id == ProposalId; })
		|| RecipientActorIds.IsEmpty() || ExpiresAt <= CurrentTime || Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Diplomatisches Angebot, Steuerungsrecht oder Frist ist ungueltig");
		return false;
	}
	TSet<FName> Recipients;
	for (FName RecipientId : RecipientActorIds)
	{
		if (RecipientId == SenderActorId || !Forces.FindActor(RecipientId) || Recipients.Contains(RecipientId))
		{
			if (OutError) *OutError = TEXT("Angebot besitzt unbekannte, gleiche oder doppelte Empfaenger");
			return false;
		}
		Recipients.Add(RecipientId);
	}
	TSet<FName> Participants = Recipients;
	Participants.Add(SenderActorId);
	for (const FMilStrategicAccessClause& Clause : AccessClauses)
	{
		if ((!AgreementTemplate->bAllowsMilitaryAccess && !AgreementTemplate->bAllowsTransit)
			|| Clause.GrantingActorId == Clause.BeneficiaryActorId
			|| !Participants.Contains(Clause.GrantingActorId) || !Participants.Contains(Clause.BeneficiaryActorId))
		{
			if (OutError) *OutError = TEXT("Angebot besitzt ungueltige Zugangsklausel");
			return false;
		}
		for (FName StateId : Clause.StateIds) if (!Map.FindState(StateId)) return false;
		for (FName RegionId : Clause.RegionIds) if (!Map.FindRegion(RegionId)) return false;
		for (FName NodeId : Clause.InfrastructureNodeIds) if (!Map.FindNode(NodeId)) return false;
	}
	FMilDiplomaticProposal& Proposal = DiplomaticProposals.AddDefaulted_GetRef();
	Proposal.Id = ProposalId;
	Proposal.SenderActorId = SenderActorId;
	Proposal.RecipientActorIds = RecipientActorIds;
	Proposal.AgreementTemplateId = AgreementTemplateId;
	Proposal.AccessClauses = AccessClauses;
	Proposal.CreatedAt = CurrentTime;
	Proposal.ExpiresAt = ExpiresAt;
	Proposal.Status = EMilDiplomaticProposalStatus::Open;
	Proposal.Revision = 1;
	Proposal.Reason = Reason.TrimStartAndEnd();
	TArray<FName> Actors = RecipientActorIds;
	Actors.Insert(SenderActorId, 0);
	AddPoliticalEvent(*this, TEXT("ProposalCreated"), Actors,
		FString::Printf(TEXT("Diplomatisches Angebot %s erstellt."), *ProposalId.ToString()),
		Proposal.Reason, NAME_None, NAME_None, ProposalId, NAME_None, Proposal.Revision);
	return true;
}

bool FMilWorldMapSession::RespondDiplomaticProposal(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	FName RespondingActorId, EMilStrategicControlMode RequestingMode, FName ProposalId,
	bool bAccept, const FString& Reason, FString* OutError)
{
	FMilDiplomaticProposal* Proposal = DiplomaticProposals.FindByPredicate(
		[ProposalId](const FMilDiplomaticProposal& Candidate) { return Candidate.Id == ProposalId; });
	const FMilStrategicActorState* RespondingState = FindActorState(RespondingActorId);
	if (!Proposal || Proposal->Status != EMilDiplomaticProposalStatus::Open
		|| Proposal->ExpiresAt <= CurrentTime || !Proposal->RecipientActorIds.Contains(RespondingActorId)
		|| (RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| !RespondingState || RespondingState->ControlMode != RequestingMode
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Angebot ist nicht offen oder Antwort ist nicht autorisiert");
		return false;
	}
	FName AgreementId = NAME_None;
	if (bAccept)
	{
		const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
			[Proposal](const FMilPoliticalAgreementTemplate& Candidate)
			{
				return Candidate.Id == Proposal->AgreementTemplateId;
			});
		FMilDiplomaticRelationState* FormalRelation = Proposal->RecipientActorIds.Num() == 1
			? FindDiplomaticRelation(Proposal->SenderActorId, RespondingActorId) : nullptr;
		if (AgreementTemplate && AgreementTemplate->Type == EMilPoliticalAgreementType::Ceasefire
			&& (!FormalRelation || FormalRelation->FormalState != EMilDiplomaticFormalState::War))
		{
			if (OutError) *OutError = TEXT("Waffenstillstand kann nur einen bestehenden Krieg beenden");
			return false;
		}
		if (AgreementTemplate && AgreementTemplate->Type == EMilPoliticalAgreementType::Peace
			&& (!FormalRelation || (FormalRelation->FormalState != EMilDiplomaticFormalState::Ceasefire
				&& FormalRelation->FormalState != EMilDiplomaticFormalState::Conflict)))
		{
			if (OutError) *OutError = TEXT("Frieden benoetigt Konflikt oder Waffenstillstand als Ausgangslage");
			return false;
		}
		AgreementId = FName(*FString::Printf(TEXT("agreement:accepted:%s"), *Proposal->Id.ToString()));
		TArray<FName> Signatories = Proposal->RecipientActorIds;
		Signatories.Insert(Proposal->SenderActorId, 0);
		if (!ActivateDiplomaticAgreement(Map, Forces, Politics, RespondingActorId, RequestingMode,
			AgreementId, Proposal->AgreementTemplateId, Signatories, Proposal->AccessClauses,
			FDateTime(), Reason, OutError)) return false;
		if (AgreementTemplate && AgreementTemplate->Type == EMilPoliticalAgreementType::Ceasefire)
		{
			if (!ApplyFormalTransition(*this, *FormalRelation, RespondingActorId,
				EMilDiplomaticFormalState::Ceasefire, EMilDiplomaticAttitude::Wary,
				TEXT("CeasefireConcluded"), TEXT("Waffenstillstand wurde vereinbart."), Reason)) return false;
		}
		if (AgreementTemplate && AgreementTemplate->Type == EMilPoliticalAgreementType::Peace)
		{
			if (!ApplyFormalTransition(*this, *FormalRelation, RespondingActorId,
				EMilDiplomaticFormalState::Peace, EMilDiplomaticAttitude::Neutral,
				TEXT("PeaceConcluded"), TEXT("Frieden wurde vereinbart."), Reason)) return false;
			for (FMilDiplomaticAgreementState& Existing : DiplomaticAgreements)
			{
				if (!Existing.bActive || Existing.Id == AgreementId
					|| !Existing.SignatoryActorIds.Contains(Proposal->SenderActorId)
					|| !Existing.SignatoryActorIds.Contains(RespondingActorId)) continue;
				const FMilPoliticalAgreementTemplate* ExistingTemplate = Politics.AgreementTemplates.FindByPredicate(
					[&Existing](const FMilPoliticalAgreementTemplate& Candidate)
					{
						return Candidate.Id == Existing.TemplateId;
					});
				if (!ExistingTemplate || ExistingTemplate->Type != EMilPoliticalAgreementType::Ceasefire) continue;
				const FName ExistingId = Existing.Id;
				if (!TerminateDiplomaticAgreement(Forces, RespondingActorId, RequestingMode, ExistingId,
					TEXT("Durch Friedensvereinbarung ersetzt"), OutError)) return false;
				AddPoliticalEvent(*this, TEXT("AgreementReplaced"),
					{Proposal->SenderActorId, RespondingActorId},
					FString::Printf(TEXT("Waffenstillstand %s wurde durch Frieden ersetzt."), *ExistingId.ToString()),
					Reason, FormalRelation->RelationId, ExistingId, ProposalId, NAME_None, Existing.Revision);
			}
		}
	}
	Proposal->Status = bAccept ? EMilDiplomaticProposalStatus::Accepted
		: EMilDiplomaticProposalStatus::Rejected;
	Proposal->RespondingActorId = RespondingActorId;
	Proposal->RespondedAt = CurrentTime;
	Proposal->MaterializedAgreementId = AgreementId;
	++Proposal->Revision;
	Proposal->Reason = Reason.TrimStartAndEnd();
	TArray<FName> Actors = Proposal->RecipientActorIds;
	Actors.Insert(Proposal->SenderActorId, 0);
	AddPoliticalEvent(*this, bAccept ? TEXT("ProposalAccepted") : TEXT("ProposalRejected"), Actors,
		FString::Printf(TEXT("Diplomatisches Angebot %s wurde %s."), *ProposalId.ToString(),
			bAccept ? TEXT("angenommen") : TEXT("abgelehnt")), Proposal->Reason,
		NAME_None, AgreementId, ProposalId, NAME_None, Proposal->Revision);
	return true;
}

bool FMilWorldMapSession::DeclareWar(const FMilStrategicForcePackage& Forces,
	const FMilStrategicPoliticsPackage& Politics, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, FName OtherActorId,
	const FString& Reason, FString* OutError)
{
	const FMilStrategicActorState* RequestingState = FindActorState(RequestingActorId);
	FMilDiplomaticRelationState* Relation = FindDiplomaticRelation(RequestingActorId, OtherActorId);
	if ((RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| !RequestingState || RequestingState->ControlMode != RequestingMode
		|| !Forces.FindActor(OtherActorId) || !Relation
		|| (Relation->FormalState != EMilDiplomaticFormalState::Conflict
			&& Relation->FormalState != EMilDiplomaticFormalState::Ceasefire)
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Kriegserklaerung ist nicht autorisiert oder Ausgangslage ist ungueltig");
		return false;
	}
	for (const FMilDiplomaticAgreementState& Agreement : DiplomaticAgreements)
	{
		if (!Agreement.bActive || !Agreement.SignatoryActorIds.Contains(RequestingActorId)
			|| !Agreement.SignatoryActorIds.Contains(OtherActorId)) continue;
		const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
			[&Agreement](const FMilPoliticalAgreementTemplate& Candidate)
			{
				return Candidate.Id == Agreement.TemplateId;
			});
		if (AgreementTemplate && (AgreementTemplate->Type == EMilPoliticalAgreementType::Alliance
			|| AgreementTemplate->Type == EMilPoliticalAgreementType::NonAggression
			|| AgreementTemplate->Type == EMilPoliticalAgreementType::Neutrality))
		{
			if (OutError) *OutError = TEXT("Aktiver Schutzvertrag verhindert die Kriegserklaerung");
			return false;
		}
	}
	if (Relation->FormalState == EMilDiplomaticFormalState::Ceasefire)
	{
		for (FMilDiplomaticAgreementState& Agreement : DiplomaticAgreements)
		{
			if (!Agreement.bActive || !Agreement.SignatoryActorIds.Contains(RequestingActorId)
				|| !Agreement.SignatoryActorIds.Contains(OtherActorId)) continue;
			const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
				[&Agreement](const FMilPoliticalAgreementTemplate& Candidate)
				{
					return Candidate.Id == Agreement.TemplateId;
				});
			if (!AgreementTemplate || AgreementTemplate->Type != EMilPoliticalAgreementType::Ceasefire) continue;
			const FName AgreementId = Agreement.Id;
			if (!TerminateDiplomaticAgreement(Forces, RequestingActorId, RequestingMode,
				AgreementId, TEXT("Waffenstillstand durch erneute Kriegserklaerung gebrochen"), OutError)) return false;
			AddPoliticalEvent(*this, TEXT("AgreementBreached"), {RequestingActorId, OtherActorId},
				FString::Printf(TEXT("Waffenstillstand %s wurde gebrochen."), *AgreementId.ToString()),
				Reason, Relation->RelationId, AgreementId, NAME_None, NAME_None, Agreement.Revision);
		}
	}
	return ApplyFormalTransition(*this, *Relation, RequestingActorId,
		EMilDiplomaticFormalState::War, EMilDiplomaticAttitude::Hostile,
		TEXT("WarDeclared"), TEXT("Krieg wurde formal erklaert; keine taktische Gefechtsausloesung."), Reason);
}

bool FMilWorldMapSession::PlanPoliticalAIDecision(const FMilStrategicForcePackage& Forces,
	const FMilStrategicPoliticsPackage& Politics, FName ActorId, int32 Seed,
	FMilPoliticalAIDecision& OutDecision, FString* OutError) const
{
	OutDecision = FMilPoliticalAIDecision();
	const FMilStrategicActorState* ActorState = FindActorState(ActorId);
	if (!Forces.FindActor(ActorId) || !ActorState || ActorState->ControlMode != EMilStrategicControlMode::AI)
	{
		if (OutError) *OutError = TEXT("Politische Planung benoetigt einen als KI gesteuerten Akteur");
		return false;
	}
	OutDecision.ActorId = ActorId;
	OutDecision.PlannedAt = CurrentTime;
	auto AddFactor = [&OutDecision](FName Id, double Value, const FString& Explanation)
	{
		FMilPoliticalAIFactor& Factor = OutDecision.Factors.AddDefaulted_GetRef();
		Factor.Id = Id;
		Factor.Value = Value;
		Factor.Explanation = Explanation;
	};

	TArray<const FMilDiplomaticProposal*> Incoming;
	for (const FMilDiplomaticProposal& Proposal : DiplomaticProposals)
	{
		if (Proposal.Status == EMilDiplomaticProposalStatus::Open && Proposal.ExpiresAt > CurrentTime
			&& Proposal.RecipientActorIds.Contains(ActorId)) Incoming.Add(&Proposal);
	}
	Incoming.Sort([](const FMilDiplomaticProposal& A, const FMilDiplomaticProposal& B)
	{
		return A.Id.ToString() < B.Id.ToString();
	});
	if (!Incoming.IsEmpty())
	{
		const FMilDiplomaticProposal& Proposal = *Incoming[0];
		OutDecision.ProposalId = Proposal.Id;
		OutDecision.TargetActorId = Proposal.SenderActorId;
		OutDecision.AgreementTemplateId = Proposal.AgreementTemplateId;
		double Score = 0.35;
		AddFactor(TEXT("base_offer"), 0.35, TEXT("Grundwert fuer ein gueltiges offenes Angebot"));
		const FMilDiplomaticRelationState* Relation = FindDiplomaticRelation(ActorId, Proposal.SenderActorId);
		if (Relation && Relation->bMetricsKnown)
		{
			const double TrustFactor = Relation->Trust * 0.40;
			const double TensionFactor = -Relation->Tension * 0.35;
			const double ThreatFactor = -Relation->Threat * 0.20;
			Score += TrustFactor + TensionFactor + ThreatFactor;
			AddFactor(TEXT("trust"), TrustFactor, TEXT("Bekanntes Vertrauen erhoeht Annahmeneigung"));
			AddFactor(TEXT("tension"), TensionFactor, TEXT("Bekannte Spannung senkt Annahmeneigung"));
			AddFactor(TEXT("threat"), ThreatFactor, TEXT("Bekannte Bedrohung senkt Annahmeneigung"));
		}
		const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
			[&Proposal](const FMilPoliticalAgreementTemplate& Candidate)
			{
				return Candidate.Id == Proposal.AgreementTemplateId;
			});
		if (Relation && AgreementTemplate && AgreementTemplate->Type == EMilPoliticalAgreementType::Ceasefire
			&& Relation->FormalState == EMilDiplomaticFormalState::War)
		{
			Score += 0.55;
			AddFactor(TEXT("end_war"), 0.55, TEXT("Waffenstillstand beendet einen formalen Krieg"));
		}
		for (const FMilPoliticalGoalState& Goal : PoliticalGoals)
		{
			if (Goal.ActorId != ActorId || (!Goal.TargetActorId.IsNone()
				&& Goal.TargetActorId != Proposal.SenderActorId)) continue;
			if (Goal.Type == EMilPoliticalGoalType::PreservePeace
				|| Goal.Type == EMilPoliticalGoalType::BuildAlliance
				|| Goal.Type == EMilPoliticalGoalType::ReachCeasefire
				|| Goal.Type == EMilPoliticalGoalType::GainAccess)
			{
				const double GoalFactor = Goal.Priority * 0.25;
				Score += GoalFactor;
				OutDecision.GoalId = Goal.Id;
				AddFactor(TEXT("goal_priority"), GoalFactor, TEXT("Passendes priorisiertes politisches Ziel"));
			}
		}
		OutDecision.Score = Score;
		OutDecision.Type = Score >= 0.55 ? EMilPoliticalAIDecisionType::AcceptProposal
			: Score <= 0.20 ? EMilPoliticalAIDecisionType::RejectProposal
			: EMilPoliticalAIDecisionType::NoAction;
		OutDecision.Explanation = FString::Printf(TEXT("Angebot %s bewertet mit %.3f; Schwellen Annahme 0.55, Ablehnung 0.20."),
			*Proposal.Id.ToString(), Score);
	}
	else
	{
		TArray<const FMilPoliticalGoalState*> Goals;
		for (const FMilPoliticalGoalState& Goal : PoliticalGoals) if (Goal.ActorId == ActorId) Goals.Add(&Goal);
		Goals.Sort([](const FMilPoliticalGoalState& A, const FMilPoliticalGoalState& B)
		{
			if (A.Priority != B.Priority) return A.Priority > B.Priority;
			return A.Id.ToString() < B.Id.ToString();
		});
		if (!Goals.IsEmpty())
		{
			const FMilPoliticalGoalState& Goal = *Goals[0];
			OutDecision.GoalId = Goal.Id;
			OutDecision.TargetActorId = Goal.TargetActorId;
			AddFactor(TEXT("goal_priority"), Goal.Priority, TEXT("Hoechstes stabiles Ziel des Akteurs"));
			const FMilDiplomaticRelationState* Relation = FindDiplomaticRelation(ActorId, Goal.TargetActorId);
			switch (Goal.Type)
			{
			case EMilPoliticalGoalType::ReachCeasefire:
				if (Relation && Relation->FormalState == EMilDiplomaticFormalState::War)
				{
					OutDecision.Type = EMilPoliticalAIDecisionType::OfferCeasefire;
					OutDecision.AgreementTemplateId = TEXT("agreement-template:ceasefire");
					OutDecision.Score = 0.9 * Goal.Priority;
				}
				break;
			case EMilPoliticalGoalType::ReduceTension:
				if (Relation && Relation->FormalState == EMilDiplomaticFormalState::Conflict)
				{
					OutDecision.Type = EMilPoliticalAIDecisionType::DeescalateConflict;
					OutDecision.Score = 0.75 * Goal.Priority;
				}
				break;
			case EMilPoliticalGoalType::BuildAlliance:
				OutDecision.Type = EMilPoliticalAIDecisionType::OfferAlliance;
				OutDecision.AgreementTemplateId = TEXT("agreement-template:alliance");
				OutDecision.Score = 0.65 * Goal.Priority;
				break;
			case EMilPoliticalGoalType::PreservePeace:
				OutDecision.Type = EMilPoliticalAIDecisionType::OfferNonAggression;
				OutDecision.AgreementTemplateId = TEXT("agreement-template:non-aggression");
				OutDecision.Score = 0.60 * Goal.Priority;
				break;
			case EMilPoliticalGoalType::GainAccess:
				OutDecision.Type = EMilPoliticalAIDecisionType::RequestAccess;
				OutDecision.AgreementTemplateId = TEXT("agreement-template:military-access");
				OutDecision.Score = 0.70 * Goal.Priority;
				break;
			default: break;
			}
			if (OutDecision.Score < 0.55) OutDecision.Type = EMilPoliticalAIDecisionType::NoAction;
			OutDecision.Explanation = FString::Printf(TEXT("Ziel %s erzeugt Kandidat %d mit %.3f."),
				*Goal.Id.ToString(), static_cast<int32>(OutDecision.Type), OutDecision.Score);
		}
		else
		{
			AddFactor(TEXT("no_goal"), 0.0, TEXT("Kein aktives politisches Ziel und kein offenes Angebot"));
			OutDecision.Explanation = TEXT("Keine begruendete politische Aktion verfuegbar.");
		}
	}
	AddFactor(TEXT("seed"), static_cast<double>(Seed), TEXT("Seed dient nur stabiler Staffelung und Gleichstandsaufloesung"));
	OutDecision.Id = FName(*FString::Printf(TEXT("political-ai-decision:%s:%lld:%d:%d"),
		*ActorId.ToString(), CurrentTime.GetTicks(), Seed, static_cast<int32>(OutDecision.Type)));
	return true;
}

int32 FMilWorldMapSession::RunPoliticalAI(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	int32 Seed, int32 MaximumDecisions)
{
	TArray<FName> DueActors;
	for (const FMilStrategicActorState& State : ActorStates)
	{
		if (State.ControlMode == EMilStrategicControlMode::AI
			&& (State.NextPoliticalPlanningAt.GetTicks() <= 0 || State.NextPoliticalPlanningAt <= CurrentTime))
			DueActors.Add(State.ActorId);
	}
	DueActors.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	int32 Executed = 0;
	int32 Planned = 0;
	for (FName ActorId : DueActors)
	{
		if (Planned >= MaximumDecisions && MaximumDecisions >= 0) break;
		FMilPoliticalAIDecision Decision;
		FString Error;
		if (!PlanPoliticalAIDecision(Forces, Politics, ActorId, Seed, Decision, &Error)) continue;
		bool bExecuted = false;
		switch (Decision.Type)
		{
		case EMilPoliticalAIDecisionType::AcceptProposal:
		case EMilPoliticalAIDecisionType::RejectProposal:
			bExecuted = RespondDiplomaticProposal(Map, Forces, Politics, ActorId,
				EMilStrategicControlMode::AI, Decision.ProposalId,
				Decision.Type == EMilPoliticalAIDecisionType::AcceptProposal,
				TEXT("Deterministische politische KI-Entscheidung"), &Error);
			break;
		case EMilPoliticalAIDecisionType::OfferAlliance:
		case EMilPoliticalAIDecisionType::OfferNonAggression:
		case EMilPoliticalAIDecisionType::OfferCeasefire:
		case EMilPoliticalAIDecisionType::RequestAccess:
		{
			Decision.ProposalId = FName(*FString::Printf(TEXT("proposal:ai:%s:%s:%lld:%d"),
				*ActorId.ToString(), *Decision.TargetActorId.ToString(), CurrentTime.GetTicks(),
				static_cast<int32>(Decision.Type)));
			TArray<FMilStrategicAccessClause> Clauses;
			if (Decision.Type == EMilPoliticalAIDecisionType::RequestAccess)
			{
				FMilStrategicAccessClause& Clause = Clauses.AddDefaulted_GetRef();
				Clause.GrantingActorId = Decision.TargetActorId;
				Clause.BeneficiaryActorId = ActorId;
				Clause.AllowedDomains.Add(EMilStrategicDomain::Land);
				Clause.Purpose = TEXT("Deterministisch begruendete KI-Zugangsanfrage");
			}
			bExecuted = CreateDiplomaticProposal(Map, Forces, Politics, ActorId,
				EMilStrategicControlMode::AI, Decision.ProposalId, {Decision.TargetActorId},
				Decision.AgreementTemplateId, Clauses, CurrentTime + FTimespan::FromHours(48),
				TEXT("Deterministische politische KI-Entscheidung"), &Error);
			break;
		}
		case EMilPoliticalAIDecisionType::DeescalateConflict:
		{
			const FMilDiplomaticRelationState* Relation = FindDiplomaticRelation(ActorId, Decision.TargetActorId);
			bExecuted = Relation && UpdateDiplomaticRelation(Forces, ActorId, EMilStrategicControlMode::AI,
				Decision.TargetActorId, EMilDiplomaticFormalState::Peace, EMilDiplomaticAttitude::Neutral,
				Relation->bMetricsKnown, Relation->Trust,
				Relation->bMetricsKnown ? FMath::Min(Relation->Tension, 0.25) : 0.0,
				Relation->Threat, TEXT("Deterministische politische KI-Deeskalation"), &Error);
			break;
		}
		default: break;
		}
		Decision.bExecuted = bExecuted;
		if (!bExecuted && !Error.IsEmpty()) Decision.Explanation += TEXT(" Ausfuehrung abgelehnt: ") + Error;
		PoliticalAIDecisions.Add(Decision);
		++Planned;
		if (bExecuted)
		{
			++Executed;
			TArray<FName> Actors = {ActorId};
			if (!Decision.TargetActorId.IsNone()) Actors.Add(Decision.TargetActorId);
			AddPoliticalEvent(*this, TEXT("AIDecision"), Actors,
				FString::Printf(TEXT("Politische KI fuehrte Entscheidung %d mit Wert %.3f aus."),
					static_cast<int32>(Decision.Type), Decision.Score), Decision.Explanation,
				NAME_None, NAME_None, Decision.ProposalId, Decision.GoalId, 1);
		}
		if (FMilStrategicActorState* State = FindActorState(ActorId))
		{
			const uint32 Bucket = (FCrc::StrCrc32(*ActorId.ToString()) ^ static_cast<uint32>(Seed)) % 4;
			State->NextPoliticalPlanningAt = CurrentTime + FTimespan::FromHours(6.0 + Bucket);
		}
	}
	return Executed;
}

bool FMilWorldMapSession::SetActorControlMode(const FMilStrategicForcePackage& Forces, FName ActorId,
	EMilStrategicControlMode Mode, const FString& Reason, FString* OutError)
{
	const FMilStrategicActorDefinition* Actor = Forces.FindActor(ActorId);
	FMilStrategicActorState* State = FindActorState(ActorId);
	if (!Actor || !State)
	{
		if (OutError) *OutError = TEXT("Strategischer Akteur oder Sitzungszustand fehlt");
		return false;
	}
	if (!Actor->AllowedControlModes.Contains(Mode) || (Mode == EMilStrategicControlMode::Human && !Actor->bPlayable))
	{
		if (OutError) *OutError = TEXT("Steuerungsart ist fuer diesen Akteur nicht erlaubt");
		return false;
	}
	State->ControlMode = Mode;
	State->ChangedAt = CurrentTime;
	State->ChangeReason = Reason;
	if (Mode == EMilStrategicControlMode::AI && State->NextPoliticalPlanningAt.GetTicks() <= 0)
		State->NextPoliticalPlanningAt = CurrentTime;
	if (Mode == EMilStrategicControlMode::AI && State->NextLogisticsPlanningAt.GetTicks() <= 0)
		State->NextLogisticsPlanningAt = CurrentTime;
	return true;
}

TArray<FName> FMilWorldMapSession::GetControlledInfrastructureIds(const FMilStrategicForcePackage& Forces,
	FName ActorId, bool bTransportLinks) const
{
	TArray<FName> Result;
	const FMilStrategicActorDefinition* Actor = Forces.FindActor(ActorId);
	if (!Actor || Actor->Kind != EMilStrategicActorKind::State || Actor->StateId.IsNone()) return Result;
	for (const FMilInfrastructureStatus& Status : InfrastructureStates)
	{
		if (Status.bTransportLink == bTransportLinks && Status.ControllerStateId == Actor->StateId)
			Result.Add(Status.ObjectId);
	}
	Result.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	return Result;
}

bool FMilWorldMapSession::UpdateFormationCondition(FName FormationId,
	const FMilStrategicFormationCondition& NewCondition, const FString& Reason, FString* OutError)
{
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	if (!Formation)
	{
		if (OutError) *OutError = TEXT("Verband nicht gefunden");
		return false;
	}
	FMilStrategicFormationCondition Candidate = NewCondition;
	Candidate.Revision = Formation->Condition.Revision + 1;
	Candidate.ChangedAt = CurrentTime;
	Candidate.ChangeReason = Reason;
	TArray<FString> Errors;
	if (!Candidate.Validate(FormationId, Errors))
	{
		if (OutError) *OutError = FString::Join(Errors, TEXT("; "));
		return false;
	}
	Formation->Condition = MoveTemp(Candidate);
	return true;
}

bool FMilWorldMapSession::SetOperationalParent(const FMilStrategicForcePackage& Forces, FName FormationId,
	FName ParentFormationId, const FString& Reason, FString* OutError)
{
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	FMilStrategicFormation* Parent = ParentFormationId.IsNone() ? nullptr : FindFormation(ParentFormationId);
	const FMilStrategicFormationDefinition* Definition = Formation
		? Forces.FindFormation(Formation->FormationDefinitionId)
		: nullptr;
	const FMilStrategicFormationDefinition* ParentDefinition = Parent
		? Forces.FindFormation(Parent->FormationDefinitionId)
		: nullptr;
	if (!Formation || !Definition || (!ParentFormationId.IsNone() && (!Parent || !ParentDefinition)))
	{
		if (OutError) *OutError = TEXT("Formation oder Formationsdefinition fuer Unterstellung fehlt");
		return false;
	}
	if (Parent && (Parent->Id == Formation->Id || ParentDefinition->ActorId != Definition->ActorId
		|| static_cast<int32>(ParentDefinition->Echelon) <= static_cast<int32>(Definition->Echelon)))
	{
		if (OutError) *OutError = TEXT("Operativer Elternverband muss demselben Akteur und einer hoeheren Ebene angehoeren");
		return false;
	}
	if (Formation->OperationalParentFormationId == ParentFormationId) return true;

	TSet<FName> Chain;
	FName CurrentId = ParentFormationId;
	while (!CurrentId.IsNone())
	{
		if (CurrentId == FormationId || Chain.Contains(CurrentId))
		{
			if (OutError) *OutError = TEXT("Operative Unterstellung wuerde einen Zyklus erzeugen");
			return false;
		}
		Chain.Add(CurrentId);
		const FMilStrategicFormation* Current = FindFormation(CurrentId);
		if (!Current) break;
		if (!Current->OperationalParentFormationId.IsNone())
		{
			CurrentId = Current->OperationalParentFormationId;
			continue;
		}
		const FMilStrategicFormationDefinition* CurrentDefinition =
			Forces.FindFormation(Current->FormationDefinitionId);
		CurrentId = CurrentDefinition ? CurrentDefinition->ParentFormationId : NAME_None;
	}

	const FName OldParent = Formation->OperationalParentFormationId;
	Formation->OperationalParentFormationId = ParentFormationId;
	int32 NextRevision = 1;
	for (const FMilStrategicSubordinationChange& Existing : SubordinationChanges)
	{
		if (Existing.FormationId == FormationId) NextRevision = FMath::Max(NextRevision, Existing.Revision + 1);
	}
	FMilStrategicSubordinationChange& Change = SubordinationChanges.AddDefaulted_GetRef();
	Change.Revision = NextRevision;
	Change.FormationId = FormationId;
	Change.OldParentFormationId = OldParent;
	Change.NewParentFormationId = ParentFormationId;
	Change.ChangedAt = CurrentTime;
	Change.Reason = Reason;
	return true;
}

bool FMilWorldMapSession::CanControlFormation(const FMilStrategicForcePackage& Forces, FName FormationId,
	EMilStrategicControlMode RequestingMode) const
{
	if (RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		return false;
	const FMilStrategicFormation* Formation = FindFormation(FormationId);
	const FMilStrategicActorState* ActorState = Formation ? FindActorState(Formation->ActorId) : nullptr;
	return Formation && ActorState && ActorState->ControlMode == RequestingMode
		&& Formation->Condition.Availability == EMilStrategicAvailability::Active;
}

bool FMilWorldMapSession::IssueControlledMove(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FName FormationId, FName DestinationNodeId,
	EMilTransportMode Mode, EMilStrategicControlMode RequestingMode, FString* OutError)
{
	if (!CanControlFormation(Forces, FormationId, RequestingMode))
	{
		if (OutError) *OutError = TEXT("Akteurssteuerung oder Verfuegbarkeit erlaubt diesen Auftrag nicht");
		return false;
	}
	return IssueMove(Map, FormationId, DestinationNodeId, Mode, OutError);
}

bool FMilWorldMapSession::IssueControlledMove(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	FName FormationId, FName DestinationNodeId, EMilTransportMode Mode,
	EMilStrategicControlMode RequestingMode, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	if (!CanControlFormation(Forces, FormationId, RequestingMode))
		return Fail(TEXT("Akteurssteuerung oder Verfuegbarkeit erlaubt diesen Auftrag nicht"));
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	FMilStrategicFormationSupplyState* Supply = FindFormationSupply(FormationId);
	const FMilStrategicLogisticsProfileDefinition* Profile = Supply
		? Logistics.FindProfile(Supply->ProfileId) : nullptr;
	if (!Formation || !Supply || !Profile || !Supply->Inventory.bAmountsKnown)
		return Fail(TEXT("Verband besitzt keinen bekannten strategischen Versorgungszustand"));
	if (Formation->Order.ReservedFuelQuantity > 0)
		return Fail(TEXT("Verband besitzt bereits eine Treibstoffreservierung fuer einen Marsch"));
	FMilRouteRequest Request;
	Request.FromNodeId = Formation->CurrentNodeId;
	Request.ToNodeId = DestinationNodeId;
	Request.AllowedModes.Add(Mode);
	Request.bAllowModeChanges = false;
	FMilRouteResult Route;
	if (!Map.FindRoute(Request, InfrastructureStates, Route))
		return Fail(TEXT("Keine passende strategische Route"));
	const FMilStrategicLogisticsProfileEntry* FuelEntry = Profile->Resources.FindByPredicate(
		[&Logistics](const FMilStrategicLogisticsProfileEntry& Entry)
		{
			const FMilStrategicResourceDefinition* Resource = Logistics.FindResource(Entry.ResourceId);
			return Resource && Resource->Category == EMilStrategicResourceCategory::Fuel;
		});
	int64 RequiredFuel = 0;
	if (FuelEntry)
	{
		const double TravelHours = Formation->SpeedKph > UE_DOUBLE_SMALL_NUMBER
			? Route.LengthKm / Formation->SpeedKph : 0.0;
		RequiredFuel = FMath::CeilToInt64(Route.LengthKm * FuelEntry->ConsumptionPerKilometer)
			+ FMath::CeilToInt64(FMath::CeilToDouble(TravelHours)
				* FuelEntry->MovingConsumptionPerHour);
		if (RequiredFuel > 0 && !ReserveResource(Forces, Logistics, Formation->ActorId, RequestingMode,
			EMilStrategicResourceContainerType::Formation, FormationId, FuelEntry->ResourceId,
			RequiredFuel, TEXT("Treibstoff fuer strategischen Marsch reserviert"), OutError))
		{
			return false;
		}
	}
	if (!IssueMove(Map, FormationId, DestinationNodeId, Mode, OutError))
	{
		if (FuelEntry && RequiredFuel > 0)
		{
			ReleaseResourceReservation(Forces, Logistics, Formation->ActorId, RequestingMode,
				EMilStrategicResourceContainerType::Formation, FormationId, FuelEntry->ResourceId,
				RequiredFuel, TEXT("Marschauftrag konnte nicht angelegt werden"));
		}
		return false;
	}
	Formation->Order.ReservedFuelResourceId = FuelEntry ? FuelEntry->ResourceId : NAME_None;
	Formation->Order.ReservedFuelQuantity = RequiredFuel;
	RefreshSupplyDemands(Logistics);
	return true;
}

int32 FMilWorldMapSession::IssueTechnicalActorOrders(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FName ActorId, const TArray<FName>& GoalNodeIds,
	int32 MaximumOrders, int32 Seed)
{
	const FMilStrategicActorState* ActorState = FindActorState(ActorId);
	if (!ActorState || ActorState->ControlMode != EMilStrategicControlMode::AI || MaximumOrders <= 0) return 0;
	TArray<FName> Goals;
	for (FName GoalId : GoalNodeIds)
	{
		if (Map.FindNode(GoalId)) Goals.AddUnique(GoalId);
	}
	Goals.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	if (Goals.IsEmpty()) return 0;
	TArray<FName> Candidates;
	for (const FMilStrategicFormation& Formation : Formations)
	{
		if (Formation.ActorId == ActorId && Formation.Echelon == EMilStrategicEchelon::Battalion
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active)
			Candidates.Add(Formation.Id);
	}
	Candidates.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	int32 Issued = 0;
	for (FName FormationId : Candidates)
	{
		if (Issued >= MaximumOrders) break;
		FMilStrategicFormation* Formation = FindFormation(FormationId);
		if (!Formation) continue;
		const uint32 StableOffset = FCrc::StrCrc32(*FormationId.ToString(), static_cast<uint32>(Seed));
		for (int32 Offset = 0; Offset < Goals.Num(); ++Offset)
		{
			const FName GoalId = Goals[(StableOffset + Offset) % Goals.Num()];
			if (GoalId == Formation->CurrentNodeId) continue;
			if (IssueControlledMove(Map, Forces, FormationId, GoalId, EMilTransportMode::Road,
				EMilStrategicControlMode::AI))
			{
				AddEvent(*this, *Formation, TEXT("AIOrder"), TEXT("Technischer Akteurscontroller hat Zielverlegung angeordnet."));
				++Issued;
				break;
			}
		}
	}
	return Issued;
}

bool FMilWorldMapSession::IssueMove(const FMilWorldMapDocument& Map, FName FormationId, FName DestinationNodeId,
	EMilTransportMode Mode, FString* OutError)
{
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	if (!Formation)
	{
		if (OutError) *OutError = TEXT("Verband nicht gefunden");
		return false;
	}
	FMilRouteRequest Request;
	Request.FromNodeId = Formation->CurrentNodeId;
	Request.ToNodeId = DestinationNodeId;
	Request.AllowedModes.Add(Mode);
	Request.bAllowModeChanges = false;
	FMilRouteResult Route;
	if (!Map.FindRoute(Request, InfrastructureStates, Route))
	{
		if (OutError) *OutError = TEXT("Keine passende strategische Route");
		return false;
	}
	Formation->Order.DestinationNodeId = DestinationNodeId;
	Formation->Order.Mode = Mode;
	Formation->Order.RouteNodeIds = MoveTemp(Route.NodeIds);
	Formation->Order.SegmentIndex = 0;
	Formation->Order.SegmentProgressKm = 0.0;
	Formation->Order.IssuedAt = CurrentTime;
	Formation->MovementState = EMilStrategicMovementState::Moving;
	return true;
}

void FMilWorldMapSession::AdvanceHours(const FMilWorldMapDocument& Map, double Hours)
{
	if (bPaused || Hours <= 0.0) return;
	CurrentTime += FTimespan::FromHours(Hours);
	for (FMilStrategicFormation& Formation : Formations)
	{
		if (Formation.MovementState != EMilStrategicMovementState::Moving || !Formation.Order.IsValid()) continue;
		double RemainingKm = Formation.SpeedKph * Hours;
		while (RemainingKm > UE_DOUBLE_SMALL_NUMBER && Formation.MovementState == EMilStrategicMovementState::Moving)
		{
			const int32 Segment = Formation.Order.SegmentIndex;
			if (!Formation.Order.RouteNodeIds.IsValidIndex(Segment + 1))
			{
				Formation.MovementState = EMilStrategicMovementState::Arrived;
				break;
			}
			const FName FromId = Formation.Order.RouteNodeIds[Segment];
			const FName ToId = Formation.Order.RouteNodeIds[Segment + 1];
			const FMilTransportLink* Link = FindLink(Map, FromId, ToId, Formation.Order.Mode);
			const FMilInfrastructureNode* From = Map.FindNode(FromId);
			const FMilInfrastructureNode* To = Map.FindNode(ToId);
			const FMilInfrastructureStatus* LinkStatus = Link ? FindInfrastructureStatus(Link->Id, true) : nullptr;
			if (!Link || Link->bBlocked || !From || !To || (LinkStatus
				&& (LinkStatus->Condition == EMilInfrastructureCondition::Blocked
					|| LinkStatus->Condition == EMilInfrastructureCondition::Destroyed
					|| LinkStatus->RemainingCapacityFactor <= UE_DOUBLE_SMALL_NUMBER)))
			{
				Formation.MovementState = EMilStrategicMovementState::Blocked;
				AddEvent(*this, Formation, TEXT("RouteBlocked"), TEXT("Strategische Route ist unterbrochen."));
				break;
			}
			const double SegmentRemaining = Link->LengthKm - Formation.Order.SegmentProgressKm;
			const double Travel = FMath::Min(RemainingKm, SegmentRemaining);
			const FMilGeoCoordinate Before = Formation.Position;
			Formation.Order.SegmentProgressKm += Travel;
			RemainingKm -= Travel;
			Formation.Position = LerpGeo(From->Position, To->Position,
				FMath::Clamp(Formation.Order.SegmentProgressKm / Link->LengthKm, 0.0, 1.0));

			bool bContact = false;
			for (const FMilFrontLine& Front : FrontLines)
			{
				const bool bParticipates = Formation.StateId == Front.SideAStateId || Formation.StateId == Front.SideBStateId;
				if (!bParticipates) continue;
				const EMilControlSide Control = Map.EvaluateControl(Front, Formation.Position);
				const bool bOwn = (Formation.StateId == Front.SideAStateId && Control == EMilControlSide::SideA)
					|| (Formation.StateId == Front.SideBStateId && Control == EMilControlSide::SideB);
				if (!bOwn)
				{
					Formation.Position = Before;
					Formation.MovementState = EMilStrategicMovementState::Blocked;
					AddEvent(*this, Formation, TEXT("Contact"), TEXT("Feindkontakt erkannt; keine Kampfberechnung in WK-M7."));
					bContact = true;
					break;
				}
			}
			if (bContact) break;

			if (Formation.Order.SegmentProgressKm + UE_DOUBLE_SMALL_NUMBER >= Link->LengthKm)
			{
				Formation.CurrentNodeId = ToId;
				Formation.Position = To->Position;
				++Formation.Order.SegmentIndex;
				Formation.Order.SegmentProgressKm = 0.0;
				if (!Formation.Order.RouteNodeIds.IsValidIndex(Formation.Order.SegmentIndex + 1))
				{
					Formation.MovementState = EMilStrategicMovementState::Arrived;
					AddEvent(*this, Formation, TEXT("Arrived"), TEXT("Strategisches Marschziel erreicht."));
				}
			}
		}
	}
	for (FMilDiplomaticProposal& Proposal : DiplomaticProposals)
	{
		if (Proposal.Status != EMilDiplomaticProposalStatus::Open || Proposal.ExpiresAt > CurrentTime) continue;
		Proposal.Status = EMilDiplomaticProposalStatus::Expired;
		Proposal.RespondedAt = CurrentTime;
		++Proposal.Revision;
		Proposal.Reason = TEXT("Antwortfrist abgelaufen");
		TArray<FName> Actors = Proposal.RecipientActorIds;
		Actors.Insert(Proposal.SenderActorId, 0);
		AddPoliticalEvent(*this, TEXT("ProposalExpired"), Actors,
			FString::Printf(TEXT("Diplomatisches Angebot %s ist abgelaufen."), *Proposal.Id.ToString()),
			Proposal.Reason, NAME_None, NAME_None, Proposal.Id, NAME_None, Proposal.Revision);
	}
	for (FMilDiplomaticAgreementState& Agreement : DiplomaticAgreements)
	{
		if (!Agreement.bActive || Agreement.EndsAt.GetTicks() <= 0 || Agreement.EndsAt > CurrentTime) continue;
		Agreement.bActive = false;
		++Agreement.Revision;
		Agreement.ChangedAt = CurrentTime;
		Agreement.ChangeReason = TEXT("Vertragslaufzeit abgelaufen");
		FMilDiplomaticAgreementChange& Change = DiplomaticAgreementChanges.AddDefaulted_GetRef();
		Change.AgreementId = Agreement.Id;
		Change.Revision = Agreement.Revision;
		Change.RequestingActorId = Agreement.SignatoryActorIds.IsEmpty() ? NAME_None : Agreement.SignatoryActorIds[0];
		Change.bActive = false;
		Change.ChangedAt = CurrentTime;
		Change.Reason = Agreement.ChangeReason;
		AddPoliticalEvent(*this, TEXT("AgreementExpired"), Agreement.SignatoryActorIds,
			FString::Printf(TEXT("Vertrag %s ist abgelaufen."), *Agreement.Id.ToString()),
			Agreement.ChangeReason, NAME_None, Agreement.Id, NAME_None, NAME_None, Agreement.Revision);
	}
}

void FMilWorldMapSession::AdvanceHours(const FMilWorldMapDocument& Map,
	const FMilStrategicLogisticsPackage& Logistics, double Hours)
{
	if (bPaused || Hours <= 0.0) return;

	auto RouteProgressKm = [&Map](const FMilStrategicFormation& Formation)
	{
		double Progress = 0.0;
		for (int32 Segment = 0; Segment < Formation.Order.SegmentIndex; ++Segment)
		{
			if (!Formation.Order.RouteNodeIds.IsValidIndex(Segment + 1)) break;
			if (const FMilTransportLink* Link = FindLink(Map,
				Formation.Order.RouteNodeIds[Segment], Formation.Order.RouteNodeIds[Segment + 1],
				Formation.Order.Mode))
			{
				Progress += Link->LengthKm;
			}
		}
		return Progress + FMath::Max(0.0, Formation.Order.SegmentProgressKm);
	};

	double RemainingHours = Hours;
	while (RemainingHours > UE_DOUBLE_SMALL_NUMBER)
	{
		const double StepHours = FMath::Min(1.0, RemainingHours);
		struct FMovementSnapshot
		{
			bool bWasMoving = false;
			double RouteProgressKm = 0.0;
		};
		TMap<FName, FMovementSnapshot> Snapshots;
		for (const FMilStrategicFormation& Formation : Formations)
		{
			FMovementSnapshot& Snapshot = Snapshots.Add(Formation.Id);
			Snapshot.bWasMoving = Formation.MovementState == EMilStrategicMovementState::Moving
				&& Formation.Order.IsValid();
			Snapshot.RouteProgressKm = Snapshot.bWasMoving ? RouteProgressKm(Formation) : 0.0;
		}

		AdvanceHours(Map, StepHours);

		for (FMilStrategicFormation& Formation : Formations)
		{
			const FMilStrategicFormationSupplyState* Supply = FindFormationSupply(Formation.Id);
			const FMilStrategicLogisticsProfileDefinition* Profile = Supply
				? Logistics.FindProfile(Supply->ProfileId) : nullptr;
			const FMovementSnapshot* Snapshot = Snapshots.Find(Formation.Id);
			if (!Supply || !Profile || !Supply->Inventory.bAmountsKnown || !Snapshot) continue;
			const double DistanceKm = Snapshot->bWasMoving
				? FMath::Max(0.0, RouteProgressKm(Formation) - Snapshot->RouteProgressKm) : 0.0;
			for (const FMilStrategicLogisticsProfileEntry& Entry : Profile->Resources)
			{
				int64 HourlyRate = Entry.StationaryConsumptionPerHour;
				if (Formation.Condition.Availability == EMilStrategicAvailability::Reserve)
					HourlyRate = Entry.ReserveConsumptionPerHour;
				else if (Snapshot->bWasMoving)
					HourlyRate = Entry.MovingConsumptionPerHour;
				int64 Requested = FMath::CeilToInt64(static_cast<double>(HourlyRate) * StepHours);
				const FMilStrategicResourceDefinition* Resource = Logistics.FindResource(Entry.ResourceId);
				const bool bFuel = Resource && Resource->Category == EMilStrategicResourceCategory::Fuel;
				if (bFuel && Snapshot->bWasMoving && DistanceKm > UE_DOUBLE_SMALL_NUMBER)
					Requested += FMath::CeilToInt64(DistanceKm * Entry.ConsumptionPerKilometer);
				if (Requested <= 0) continue;
				const bool bConsumeReserved = bFuel && Snapshot->bWasMoving
					&& Formation.Order.ReservedFuelResourceId == Entry.ResourceId
					&& Formation.Order.ReservedFuelQuantity > 0;
				ConsumeFormationResource(Logistics, Formation.Id, Entry.ResourceId, Requested,
					bConsumeReserved, Snapshot->bWasMoving
						? TEXT("Verbrauch waehrend strategischem Marsch")
						: TEXT("Strategischer Grundverbrauch"));
			}
			if (Snapshot->bWasMoving && Formation.MovementState != EMilStrategicMovementState::Moving)
			{
				ReleaseUnusedFormationFuel(Logistics, Formation.Id,
					TEXT("Nicht benoetigter Marschtreibstoff freigegeben"));
			}
		}
		RefreshSupplyDemands(Logistics);
		RemainingHours -= StepHours;
	}
}

const FMilControlArea* FMilWorldMapSession::FindControlAt(const FMilGeoCoordinate& Position) const
{
	for (int32 Index = ControlAreas.Num() - 1; Index >= 0; --Index)
	{
		if (PointInPolygons(Position, ControlAreas[Index].Polygons)) return &ControlAreas[Index];
	}
	return nullptr;
}

TArray<const FMilTerritorialClaim*> FMilWorldMapSession::FindClaimsAt(const FMilGeoCoordinate& Position) const
{
	TArray<const FMilTerritorialClaim*> Result;
	for (const FMilTerritorialClaim& Claim : TerritorialClaims)
	{
		if (PointInPolygons(Position, Claim.Polygons)) Result.Add(&Claim);
	}
	return Result;
}

bool FMilWorldMapSession::MoveControlPoint(FName ControlAreaId, int32 PolygonIndex, int32 PointIndex,
	const FMilGeoCoordinate& NewPosition, const FString& Reason)
{
	FMilControlArea* Area = ControlAreas.FindByPredicate([ControlAreaId](const FMilControlArea& Candidate)
	{
		return Candidate.Id == ControlAreaId;
	});
	if (!Area || !Area->Polygons.IsValidIndex(PolygonIndex)
		|| !Area->Polygons[PolygonIndex].Outer.Points.IsValidIndex(PointIndex) || !NewPosition.IsValid()) return false;
	Area->Polygons[PolygonIndex].Outer.Points[PointIndex] = NewPosition;
	++Area->Revision;
	FMilBoundaryRevision& Revision = BoundaryRevisions.AddDefaulted_GetRef();
	Revision.ObjectId = Area->Id;
	Revision.Layer = EMilBoundaryLayer::ControlArea;
	Revision.Revision = Area->Revision;
	Revision.EffectiveAt = CurrentTime;
	Revision.Reason = Reason;
	return true;
}

bool FMilWorldMapSession::MoveFrontPoint(FName FrontId, int32 PointIndex,
	const FMilGeoCoordinate& NewPosition, const FString& Reason)
{
	FMilFrontLine* Front = FrontLines.FindByPredicate([FrontId](const FMilFrontLine& Candidate)
	{
		return Candidate.Id == FrontId;
	});
	if (!Front || !Front->Points.IsValidIndex(PointIndex) || !NewPosition.IsValid()) return false;
	Front->Points[PointIndex] = NewPosition;
	++Front->Revision;
	FMilBoundaryRevision& Revision = BoundaryRevisions.AddDefaulted_GetRef();
	Revision.ObjectId = Front->Id;
	Revision.Layer = EMilBoundaryLayer::FrontLine;
	Revision.Revision = Front->Revision;
	Revision.EffectiveAt = CurrentTime;
	Revision.Reason = Reason;
	return true;
}

FMilInfrastructureStatus* FMilWorldMapSession::FindInfrastructureStatus(FName ObjectId, bool bTransportLink)
{
	return InfrastructureStates.FindByPredicate([ObjectId, bTransportLink](const FMilInfrastructureStatus& Status)
	{
		return Status.ObjectId == ObjectId && Status.bTransportLink == bTransportLink;
	});
}

const FMilInfrastructureStatus* FMilWorldMapSession::FindInfrastructureStatus(FName ObjectId, bool bTransportLink) const
{
	return InfrastructureStates.FindByPredicate([ObjectId, bTransportLink](const FMilInfrastructureStatus& Status)
	{
		return Status.ObjectId == ObjectId && Status.bTransportLink == bTransportLink;
	});
}

bool FMilWorldMapSession::SetInfrastructureCondition(const FMilWorldMapDocument& Map, FName ObjectId,
	bool bTransportLink, EMilInfrastructureCondition Condition, double RemainingCapacityFactor,
	double RestorationHours, const FString& Reason, FName ControllerStateId)
{
	FMilInfrastructureStatus* Status = FindInfrastructureStatus(ObjectId, bTransportLink);
	const bool bExists = bTransportLink
		? Map.TransportLinks.ContainsByPredicate([ObjectId](const FMilTransportLink& Link) { return Link.Id == ObjectId; })
		: Map.FindNode(ObjectId) != nullptr;
	if (!Status || !bExists || RemainingCapacityFactor < 0.0 || RemainingCapacityFactor > 1.0
		|| RestorationHours < 0.0 || (!ControllerStateId.IsNone() && !Map.FindState(ControllerStateId))) return false;
	Status->Condition = Condition;
	Status->RemainingCapacityFactor = RemainingCapacityFactor;
	Status->RestorationHours = RestorationHours;
	Status->Reason = Reason;
	Status->ChangedAt = CurrentTime;
	if (!ControllerStateId.IsNone()) Status->ControllerStateId = ControllerStateId;
	return true;
}

bool FMilWorldMapSession::ToJsonString(FString& OutJson, FString* OutError) const
{
	const FJsonObjectConverter::CustomExportCallback ExportCallback =
		FJsonObjectConverter::CustomExportCallback::CreateStatic(&ExportSessionProperty);
	if (!FJsonObjectConverter::UStructToJsonObjectString(
		*this, OutJson, 0, 0, 0, &ExportCallback, false))
	{
		if (OutError) *OutError = TEXT("Weltkarten-Session konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilWorldMapSession::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	FMilWorldMapSession& OutSession, FString* OutError)
{
	FMilWorldMapSession Candidate;
	if (!SessionJsonToStruct(Json, Candidate))
	{
		if (OutError) *OutError = TEXT("Weltkarten-Spielstand ist kein gueltiges Session-JSON");
		return false;
	}
	if (!Candidate.MigrateToLatest(Map, OutError)) return false;
	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Errors))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Weltkarten-Spielstand ungueltig: %s"), *FString::Join(Errors, TEXT("; ")));
		return false;
	}
	OutSession = MoveTemp(Candidate);
	return true;
}

bool FMilWorldMapSession::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FMilWorldMapSession& OutSession, FString* OutError)
{
	FMilWorldMapSession Candidate;
	if (!SessionJsonToStruct(Json, Candidate))
	{
		if (OutError) *OutError = TEXT("Weltkarten-Spielstand ist kein gueltiges Session-JSON");
		return false;
	}
	if (!Candidate.MigrateToLatest(Map, &Forces, OutError)) return false;
	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Forces, Errors))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Weltkarten-Spielstand ungueltig: %s"), *FString::Join(Errors, TEXT("; ")));
		return false;
	}
	OutSession = MoveTemp(Candidate);
	return true;
}

bool FMilWorldMapSession::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	FMilWorldMapSession& OutSession, FString* OutError)
{
	FMilWorldMapSession Candidate;
	if (!SessionJsonToStruct(Json, Candidate))
	{
		if (OutError) *OutError = TEXT("Weltkarten-Spielstand ist kein gueltiges Session-JSON");
		return false;
	}
	if (!Candidate.MigrateToLatest(Map, &Forces, OutError, &Politics)) return false;
	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Forces, Politics, Errors))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Weltkarten-Spielstand ungueltig: %s"),
			*FString::Join(Errors, TEXT("; ")));
		return false;
	}
	OutSession = MoveTemp(Candidate);
	return true;
}

bool FMilWorldMapSession::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, FMilWorldMapSession& OutSession, FString* OutError)
{
	FMilWorldMapSession Candidate;
	if (!SessionJsonToStruct(Json, Candidate))
	{
		if (OutError) *OutError = TEXT("Weltkarten-Spielstand ist kein gueltiges Session-JSON");
		return false;
	}
	if (!Candidate.MigrateToLatest(Map, &Forces, OutError, &Politics, &Logistics)) return false;
	// WK5-M3-Demanddaten sind reine Ableitungen. Dadurch bleiben bereits erzeugte
	// Format-9-Sessions aus M1/M2 ohne erfundene Bestandsmigration ladbar.
	if (!Candidate.FormationSupplyStates.IsEmpty()) Candidate.RefreshSupplyDemands(Logistics);
	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, Errors))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Weltkarten-Spielstand ungueltig: %s"),
			*FString::Join(Errors, TEXT("; ")));
		return false;
	}
	OutSession = MoveTemp(Candidate);
	return true;
}

bool FMilWorldMapSession::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FMilWorldMapSession& OutSession, FString* OutError)
{
	FMilWorldMapSession Candidate;
	if (!SessionJsonToStruct(Json, Candidate))
	{
		if (OutError) *OutError = TEXT("Weltkarten-Spielstand ist kein gueltiges Session-JSON");
		return false;
	}
	if (!Candidate.MigrateToLatest(Map, &Forces, OutError, &Politics, &Logistics, &UnitValues)) return false;
	if (Candidate.UnitValuesPackageId == UnitValues.PackageId
		&& (Candidate.UnitValuesPackageRevision == UnitValues.PackageRevision
			|| UnitValues.CompatiblePackageRevisions.Contains(Candidate.UnitValuesPackageRevision)))
	{
		Candidate.InitializePersonnelFromPackage(UnitValues);
		Candidate.InitializeEquipmentFromPackage(UnitValues);
		Candidate.InitializeReadinessFromPackage(UnitValues);
	}
	if (!Candidate.FormationSupplyStates.IsEmpty()) Candidate.RefreshSupplyDemands(Logistics);
	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Weltkarten-Spielstand ungueltig: %s"),
			*FString::Join(Errors, TEXT("; ")));
		return false;
	}
	OutSession = MoveTemp(Candidate);
	return true;
}

bool FMilWorldMapSession::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, FMilWorldMapSession& OutSession, FString* OutError)
{
	FMilWorldMapSession Candidate;
	if (!SessionJsonToStruct(Json, Candidate))
	{
		if (OutError) *OutError = TEXT("Weltkarten-Spielstand ist kein gueltiges Session-JSON");
		return false;
	}
	if (!Candidate.MigrateToLatest(Map, &Forces, OutError, &Politics, &Logistics, &UnitValues, &Operations))
		return false;
	if (Candidate.OperationsPackageId == Operations.PackageId
		&& Operations.CompatiblePackageRevisions.Contains(Candidate.OperationsPackageRevision))
	{
		Candidate.OperationsPackageRevision = Operations.PackageRevision;
	}
	if (Candidate.UnitValuesPackageId == UnitValues.PackageId
		&& (Candidate.UnitValuesPackageRevision == UnitValues.PackageRevision
			|| UnitValues.CompatiblePackageRevisions.Contains(Candidate.UnitValuesPackageRevision)))
	{
		Candidate.InitializePersonnelFromPackage(UnitValues);
		Candidate.InitializeEquipmentFromPackage(UnitValues);
		Candidate.InitializeReadinessFromPackage(UnitValues);
	}
	if (!Candidate.FormationSupplyStates.IsEmpty()) Candidate.RefreshSupplyDemands(Logistics);
	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Weltkarten-Spielstand ungueltig: %s"),
			*FString::Join(Errors, TEXT("; ")));
		return false;
	}
	OutSession = MoveTemp(Candidate);
	return true;
}

bool FMilWorldMapSession::SaveJsonFile(const FString& Filename, FString* OutError) const
{
	FString Json;
	if (!ToJsonString(Json, OutError)) return false;
	if (!FFileHelper::SaveStringToFile(Json, *Filename, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Spielstand konnte nicht geschrieben werden: %s"), *Filename);
		return false;
	}
	return true;
}

bool FMilWorldMapSession::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	FMilWorldMapSession& OutSession, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Spielstand konnte nicht gelesen werden: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, Map, OutSession, OutError);
}

bool FMilWorldMapSession::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FMilWorldMapSession& OutSession, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Spielstand konnte nicht gelesen werden: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, Map, Forces, OutSession, OutError);
}

bool FMilWorldMapSession::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	FMilWorldMapSession& OutSession, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Spielstand konnte nicht gelesen werden: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, Map, Forces, Politics, OutSession, OutError);
}

bool FMilWorldMapSession::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, FMilWorldMapSession& OutSession, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Spielstand konnte nicht gelesen werden: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, Map, Forces, Politics, Logistics, OutSession, OutError);
}

bool FMilWorldMapSession::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FMilWorldMapSession& OutSession, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Spielstand konnte nicht gelesen werden: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, Map, Forces, Politics, Logistics, UnitValues, OutSession, OutError);
}

bool FMilWorldMapSession::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, FMilWorldMapSession& OutSession, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Spielstand konnte nicht gelesen werden: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, Map, Forces, Politics, Logistics, UnitValues, Operations, OutSession, OutError);
}

FString LexToString(EMilStrategicMovementState State)
{
	switch (State)
	{
	case EMilStrategicMovementState::Idle: return TEXT("Bereit");
	case EMilStrategicMovementState::Moving: return TEXT("Marsch");
	case EMilStrategicMovementState::Blocked: return TEXT("Angehalten");
	case EMilStrategicMovementState::Arrived: return TEXT("Angekommen");
	default: return TEXT("Unbekannt");
	}
}

FString MilStrategicSymbolModifier(EMilStrategicEchelon Echelon)
{
	switch (Echelon)
	{
	case EMilStrategicEchelon::Fireteam: return TEXT("Ø");
	case EMilStrategicEchelon::Squad: return TEXT("••");
	case EMilStrategicEchelon::Platoon: return TEXT("•••");
	case EMilStrategicEchelon::Company: return TEXT("I");
	case EMilStrategicEchelon::Battalion: return TEXT("II");
	case EMilStrategicEchelon::Brigade: return TEXT("X");
	case EMilStrategicEchelon::Division: return TEXT("XX");
	default: return TEXT("?");
	}
}
