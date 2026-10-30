#include "MilStrategicSimulation.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

namespace
{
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
}

void FMilWorldMapSession::Initialize(const FMilWorldMapDocument& Map, int32 FormationCount)
{
	FormatVersion = LatestFormatVersion;
	MapPackageId = Map.PackageId;
	MapPackageRevision = Map.PackageRevision;
	CurrentTime = FDateTime(2022, 1, 1, 6, 0);
	bPaused = false;
	FrontLines = Map.FrontLines;
	TerritorialClaims = Map.TerritorialClaims;
	ControlAreas = Map.ControlAreas;
	BoundaryRevisions = Map.BoundaryRevisions;
	InfrastructureStates.Reset();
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
		Status.Condition = Link.bBlocked ? EMilInfrastructureCondition::Blocked : EMilInfrastructureCondition::Intact;
		Status.RemainingCapacityFactor = Link.bBlocked ? 0.0 : 1.0;
		Status.ChangedAt = CurrentTime;
	}
	Formations.Reset();
	Events.Reset();
	if (Map.InfrastructureNodes.IsEmpty()) return;
	FormationCount = FMath::Max(0, FormationCount);
	for (int32 Index = 0; Index < FormationCount; ++Index)
	{
		const FMilInfrastructureNode& Node = Map.InfrastructureNodes[Index % Map.InfrastructureNodes.Num()];
		const FMilWorldMapRegion* Region = Map.FindRegion(Node.RegionId);
		FMilStrategicFormation& Formation = Formations.AddDefaulted_GetRef();
		Formation.Id = FName(*FString::Printf(TEXT("Bn.%03d"), Index + 1));
		Formation.DisplayName = FString::Printf(TEXT("%d. Bataillon"), Index + 1);
		Formation.StateId = Region ? Region->StateId : NAME_None;
		Formation.Position = Node.Position;
		Formation.CurrentNodeId = Node.Id;
		Formation.SpeedKph = 30.0 + (Index % 4) * 5.0;
	}
}

bool FMilWorldMapSession::Validate(const FMilWorldMapDocument& Map, TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (MapPackageId != Map.PackageId || MapPackageRevision != Map.PackageRevision)
	{
		OutErrors.Add(TEXT("Session verweist auf ein anderes Weltkartenpaket oder eine andere Revision"));
	}
	TSet<FName> Ids;
	for (const FMilStrategicFormation& Formation : Formations)
	{
		if (Formation.Id.IsNone() || Ids.Contains(Formation.Id) || !Map.FindState(Formation.StateId)
			|| !Formation.Position.IsValid() || !Map.FindNode(Formation.CurrentNodeId) || Formation.SpeedKph <= 0.0)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger strategischer Verband: %s"), *Formation.Id.ToString()));
		}
		Ids.Add(Formation.Id);
		if (Formation.MovementState == EMilStrategicMovementState::Moving && !Formation.Order.IsValid())
		{
			OutErrors.Add(FString::Printf(TEXT("Bewegter Verband %s ohne gueltigen Auftrag"), *Formation.Id.ToString()));
		}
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

bool FMilWorldMapSession::MigrateToLatest(const FMilWorldMapDocument& Map, FString* OutError)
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
				Status.Condition = Link.bBlocked ? EMilInfrastructureCondition::Blocked : EMilInfrastructureCondition::Intact;
				Status.RemainingCapacityFactor = Link.bBlocked ? 0.0 : 1.0;
				Status.ChangedAt = CurrentTime;
			}
		}
		FormatVersion = LatestFormatVersion;
	}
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
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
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
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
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
