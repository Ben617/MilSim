#include "MilStrategicSimulation.h"

namespace
{
	double GeoDistanceKm(const FMilGeoCoordinate& A, const FMilGeoCoordinate& B)
	{
		const double MeanLatitude = (A.Latitude + B.Latitude) * 0.5;
		const double CosLatitude = FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(MeanLatitude)));
		const double DeltaX = (B.Longitude - A.Longitude) * CosLatitude;
		const double DeltaY = B.Latitude - A.Latitude;
		return FMath::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY) * 111.32;
	}

	double FrontLengthKm(const FMilFrontLine& Front)
	{
		double Length = 0.0;
		for (int32 Index = 1; Index < Front.Points.Num(); ++Index)
			Length += GeoDistanceKm(Front.Points[Index - 1], Front.Points[Index]);
		return Length;
	}

	FMilGeoCoordinate PointAtDistance(const FMilFrontLine& Front, double DistanceKm)
	{
		if (Front.Points.IsEmpty()) return FMilGeoCoordinate();
		double Traversed = 0.0;
		for (int32 Index = 1; Index < Front.Points.Num(); ++Index)
		{
			const FMilGeoCoordinate& A = Front.Points[Index - 1];
			const FMilGeoCoordinate& B = Front.Points[Index];
			const double SegmentLength = GeoDistanceKm(A, B);
			if (DistanceKm <= Traversed + SegmentLength || Index == Front.Points.Num() - 1)
			{
				const double Alpha = SegmentLength > UE_DOUBLE_SMALL_NUMBER
					? FMath::Clamp((DistanceKm - Traversed) / SegmentLength, 0.0, 1.0)
					: 0.0;
				return FMilGeoCoordinate(
					FMath::Lerp(A.Latitude, B.Latitude, Alpha),
					FMath::Lerp(A.Longitude, B.Longitude, Alpha));
			}
			Traversed += SegmentLength;
		}
		return Front.Points.Last();
	}

	const FMilStrategicActorDefinition* ActorForState(const FMilStrategicForcePackage& Forces, FName StateId)
	{
		return Forces.Actors.FindByPredicate([StateId](const FMilStrategicActorDefinition& Actor)
		{
			return Actor.StateId == StateId;
		});
	}

	double IntervalOverlap(double AStart, double AEnd, double BStart, double BEnd)
	{
		return FMath::Max(0.0, FMath::Min(AEnd, BEnd) - FMath::Max(AStart, BStart));
	}

	FName MakeSectionId(const FMilFrontLine& Front, double StartKm, double EndKm)
	{
		FString FrontToken = Front.Id.ToString();
		FrontToken.ReplaceInline(TEXT(":"), TEXT("-"));
		return FName(*FString::Printf(TEXT("front-section:%s:%lld-%lld"), *FrontToken,
			FMath::RoundToInt64(StartKm * 1000.0), FMath::RoundToInt64(EndKm * 1000.0)));
	}

	bool SameNames(const TArray<FName>& A, const TArray<FName>& B)
	{
		return A == B;
	}

	struct FSectionCandidate
	{
		FMilStrategicFrontSection Section;
		TArray<FName> PreviousIds;
	};
}

int32 FMilWorldMapSession::RebuildFrontSections(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicOperationsPackage& Operations,
	const FString& Reason, FString* OutError)
{
	if (Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Frontabschnittsbildung benoetigt einen Grund");
		return INDEX_NONE;
	}
	if (OperationsPackageId != Operations.PackageId
		|| (OperationsPackageRevision != Operations.PackageRevision
			&& !Operations.CompatiblePackageRevisions.Contains(OperationsPackageRevision)))
	{
		if (OutError) *OutError = TEXT("Session ist nicht an das Operationspaket gebunden");
		return INDEX_NONE;
	}

	TArray<FMilStrategicFrontSection> NextSections;
	TSet<FName> UsedIds;
	for (const FMilStrategicFrontSection& Existing : FrontSections) UsedIds.Add(Existing.Id);
	TSet<FName> RetainedOldIds;
	TArray<FMilStrategicFrontSectionRevision> AddedRevisions;
	int32 ChangedCount = 0;
	for (const FMilFrontLine& Front : FrontLines)
	{
		const FMilStrategicFrontSideBinding* Binding = Operations.FrontSideBindings.FindByPredicate(
			[&Front](const FMilStrategicFrontSideBinding& Candidate) { return Candidate.FrontId == Front.Id; });
		const FMilStrategicActorDefinition* SideA = Binding
			? Forces.FindActor(Binding->SideAActorId) : ActorForState(Forces, Front.SideAStateId);
		const FMilStrategicActorDefinition* SideB = Binding
			? Forces.FindActor(Binding->SideBActorId) : ActorForState(Forces, Front.SideBStateId);
		const double TotalLength = FrontLengthKm(Front);
		if (!SideA || !SideB || Front.Points.Num() < 2 || TotalLength <= UE_DOUBLE_SMALL_NUMBER)
		{
			if (OutError) *OutError = FString::Printf(TEXT("Front %s besitzt keine eindeutigen Seiten oder Laenge"),
				*Front.Id.ToString());
			return INDEX_NONE;
		}

		int32 SectionCount = FMath::Max(1, FMath::CeilToInt(TotalLength / Operations.MaximumSectionLengthKm));
		while (SectionCount > 1 && TotalLength / SectionCount < Operations.MinimumSectionLengthKm)
			--SectionCount;
		const double SectionLength = TotalLength / SectionCount;
		TArray<FSectionCandidate> Candidates;
		for (int32 SectionIndex = 0; SectionIndex < SectionCount; ++SectionIndex)
		{
			FSectionCandidate& Candidate = Candidates.AddDefaulted_GetRef();
			FMilStrategicFrontSection& Section = Candidate.Section;
			Section.FrontId = Front.Id;
			Section.StartDistanceKm = SectionIndex * SectionLength;
			Section.EndDistanceKm = SectionIndex == SectionCount - 1
				? TotalLength : (SectionIndex + 1) * SectionLength;
			Section.SideAActorId = SideA->Id;
			Section.SideBActorId = SideB->Id;

			constexpr int32 SampleCount = 12;
			TSet<FName> RegionIds;
			TArray<FMilGeoCoordinate> Samples;
			for (int32 SampleIndex = 0; SampleIndex <= SampleCount; ++SampleIndex)
			{
				const double Alpha = static_cast<double>(SampleIndex) / SampleCount;
				const FMilGeoCoordinate Sample = PointAtDistance(Front,
					FMath::Lerp(Section.StartDistanceKm, Section.EndDistanceKm, Alpha));
				Samples.Add(Sample);
				for (const FMilWorldMapRegion& Region : Map.Regions)
				{
					if (MilSim::WorldMap::PointInRegion(Sample, Region)) RegionIds.Add(Region.Id);
				}
			}
			Section.RegionIds = RegionIds.Array();
			Section.RegionIds.Sort(FNameLexicalLess());

			const double CorridorKm = FMath::Max(Front.ContestedWidthKm * 0.5, Operations.ContactDistanceKm);
			TSet<FName> NodeIds;
			for (const FMilInfrastructureNode& Node : Map.InfrastructureNodes)
			{
				double BestDistance = TNumericLimits<double>::Max();
				for (const FMilGeoCoordinate& Sample : Samples)
					BestDistance = FMath::Min(BestDistance, GeoDistanceKm(Sample, Node.Position));
				if (BestDistance <= CorridorKm) NodeIds.Add(Node.Id);
			}
			Section.InfrastructureNodeIds = NodeIds.Array();
			Section.InfrastructureNodeIds.Sort(FNameLexicalLess());
			for (const FMilTransportLink& Link : Map.TransportLinks)
			{
				if (NodeIds.Contains(Link.FromNodeId) || NodeIds.Contains(Link.ToNodeId))
					Section.TransportLinkIds.Add(Link.Id);
			}
			Section.TransportLinkIds.Sort(FNameLexicalLess());
		}

		TArray<const FMilStrategicFrontSection*> OldSections;
		for (const FMilStrategicFrontSection& Existing : FrontSections)
			if (Existing.FrontId == Front.Id) OldSections.Add(&Existing);
		TMap<FName, int32> OverlapCounts;
		for (FSectionCandidate& Candidate : Candidates)
		{
			for (const FMilStrategicFrontSection* Existing : OldSections)
			{
				if (IntervalOverlap(Candidate.Section.StartDistanceKm, Candidate.Section.EndDistanceKm,
					Existing->StartDistanceKm, Existing->EndDistanceKm) > UE_DOUBLE_SMALL_NUMBER)
				{
					Candidate.PreviousIds.Add(Existing->Id);
					++OverlapCounts.FindOrAdd(Existing->Id);
				}
			}
			Candidate.PreviousIds.Sort(FNameLexicalLess());
		}

		for (FSectionCandidate& Candidate : Candidates)
		{
			FMilStrategicFrontSection& Section = Candidate.Section;
			const FMilStrategicFrontSection* BestMatch = nullptr;
			double BestOverlap = 0.0;
			for (const FMilStrategicFrontSection* Existing : OldSections)
			{
				if (RetainedOldIds.Contains(Existing->Id)) continue;
				const double Overlap = IntervalOverlap(Section.StartDistanceKm, Section.EndDistanceKm,
					Existing->StartDistanceKm, Existing->EndDistanceKm);
				if (Overlap > BestOverlap)
				{
					BestOverlap = Overlap;
					BestMatch = Existing;
				}
			}
			if (BestMatch && BestOverlap > UE_DOUBLE_SMALL_NUMBER)
			{
				Section.Id = BestMatch->Id;
				RetainedOldIds.Add(BestMatch->Id);
			}
			else
			{
				Section.Id = MakeSectionId(Front, Section.StartDistanceKm, Section.EndDistanceKm);
				int32 Collision = 1;
				const FString BaseId = Section.Id.ToString();
				while (UsedIds.Contains(Section.Id))
					Section.Id = FName(*FString::Printf(TEXT("%s:%d"), *BaseId, Collision++));
			}
			UsedIds.Add(Section.Id);

			const bool bSame = BestMatch
				&& FMath::IsNearlyEqual(BestMatch->StartDistanceKm, Section.StartDistanceKm, 0.001)
				&& FMath::IsNearlyEqual(BestMatch->EndDistanceKm, Section.EndDistanceKm, 0.001)
				&& BestMatch->SideAActorId == Section.SideAActorId
				&& BestMatch->SideBActorId == Section.SideBActorId
				&& SameNames(BestMatch->RegionIds, Section.RegionIds)
				&& SameNames(BestMatch->InfrastructureNodeIds, Section.InfrastructureNodeIds)
				&& SameNames(BestMatch->TransportLinkIds, Section.TransportLinkIds);
			if (bSame)
			{
				Section.Revision = BestMatch->Revision;
				Section.ChangedAt = BestMatch->ChangedAt;
				Section.ChangeReason = BestMatch->ChangeReason;
			}
			else
			{
				Section.Revision = BestMatch ? BestMatch->Revision + 1 : 1;
				Section.ChangedAt = CurrentTime;
				Section.ChangeReason = Reason;
				FMilStrategicFrontSectionRevision& Revision = AddedRevisions.AddDefaulted_GetRef();
				Revision.SectionId = Section.Id;
				Revision.FrontId = Section.FrontId;
				Revision.Revision = Section.Revision;
				Revision.StartDistanceKm = Section.StartDistanceKm;
				Revision.EndDistanceKm = Section.EndDistanceKm;
				Revision.PreviousSectionIds = Candidate.PreviousIds;
				Revision.ChangedAt = CurrentTime;
				Revision.Reason = Reason;
				if (Candidate.PreviousIds.Num() > 1) Revision.Type = EMilStrategicFrontSectionChangeType::Merged;
				else if (!Candidate.PreviousIds.IsEmpty()
					&& OverlapCounts.FindRef(Candidate.PreviousIds[0]) > 1)
					Revision.Type = EMilStrategicFrontSectionChangeType::Split;
				else Revision.Type = BestMatch
					? EMilStrategicFrontSectionChangeType::Updated
					: EMilStrategicFrontSectionChangeType::Created;
				++ChangedCount;
			}
			NextSections.Add(MoveTemp(Section));
		}
	}

	for (const FMilStrategicFrontSection& Existing : FrontSections)
	{
		if (RetainedOldIds.Contains(Existing.Id)) continue;
		FMilStrategicFrontSectionRevision& Revision = AddedRevisions.AddDefaulted_GetRef();
		Revision.SectionId = Existing.Id;
		Revision.FrontId = Existing.FrontId;
		Revision.Revision = Existing.Revision + 1;
		Revision.StartDistanceKm = Existing.StartDistanceKm;
		Revision.EndDistanceKm = Existing.EndDistanceKm;
		Revision.Type = EMilStrategicFrontSectionChangeType::Removed;
		Revision.PreviousSectionIds = {Existing.Id};
		Revision.ChangedAt = CurrentTime;
		Revision.Reason = Reason;
		++ChangedCount;
	}
	NextSections.Sort([](const FMilStrategicFrontSection& A, const FMilStrategicFrontSection& B)
	{
		if (A.FrontId != B.FrontId) return A.FrontId.LexicalLess(B.FrontId);
		return A.StartDistanceKm < B.StartDistanceKm;
	});
	FrontSections = MoveTemp(NextSections);
	FrontSectionRevisions.Append(MoveTemp(AddedRevisions));
	OperationsPackageRevision = Operations.PackageRevision;
	return ChangedCount;
}
