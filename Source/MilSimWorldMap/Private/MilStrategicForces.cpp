#include "MilStrategicForces.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

namespace
{
	bool HasStableNamespace(FName Id)
	{
		return !Id.IsNone() && Id.ToString().Contains(TEXT(":"));
	}

	bool HasFormationCycle(FName Id, const TMap<FName, FName>& Parents, TSet<FName>& Visiting, TSet<FName>& Complete)
	{
		if (Complete.Contains(Id)) return false;
		if (Visiting.Contains(Id)) return true;
		Visiting.Add(Id);
		if (const FName* Parent = Parents.Find(Id); Parent && !Parent->IsNone())
		{
			if (HasFormationCycle(*Parent, Parents, Visiting, Complete)) return true;
		}
		Visiting.Remove(Id);
		Complete.Add(Id);
		return false;
	}

	bool HasStructureCycle(FName Id, const TMap<FName, TArray<FName>>& Children,
		TSet<FName>& Visiting, TSet<FName>& Complete)
	{
		if (Complete.Contains(Id)) return false;
		if (Visiting.Contains(Id)) return true;
		Visiting.Add(Id);
		if (const TArray<FName>* ChildIds = Children.Find(Id))
		{
			for (FName ChildId : *ChildIds)
			{
				if (HasStructureCycle(ChildId, Children, Visiting, Complete)) return true;
			}
		}
		Visiting.Remove(Id);
		Complete.Add(Id);
		return false;
	}

	int32 EchelonRank(EMilStrategicEchelon Echelon)
	{
		return static_cast<int32>(Echelon);
	}
}

FName FMilStrategicForcePackage::ResolveAlias(FName Id) const
{
	TSet<FName> Visited;
	FName Current = Id;
	while (!Current.IsNone() && !Visited.Contains(Current))
	{
		Visited.Add(Current);
		const FMilWorldMapIdAlias* Alias = IdAliases.FindByPredicate([Current](const FMilWorldMapIdAlias& Candidate)
		{
			return Candidate.LegacyId == Current;
		});
		if (!Alias) break;
		Current = Alias->CurrentId;
	}
	return Current;
}

const FMilStrategicActorDefinition* FMilStrategicForcePackage::FindActor(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return Actors.FindByPredicate([Resolved](const FMilStrategicActorDefinition& Actor) { return Actor.Id == Resolved; });
}

const FMilForceStructureDefinition* FMilStrategicForcePackage::FindStructure(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return Structures.FindByPredicate([Resolved](const FMilForceStructureDefinition& Structure) { return Structure.Id == Resolved; });
}

const FMilStrategicFormationDefinition* FMilStrategicForcePackage::FindFormation(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return Formations.FindByPredicate([Resolved](const FMilStrategicFormationDefinition& Formation) { return Formation.Id == Resolved; });
}

TArray<const FMilStrategicFormationDefinition*> FMilStrategicForcePackage::GetRootFormations(FName ActorId) const
{
	const FName ResolvedActorId = ResolveAlias(ActorId);
	TArray<const FMilStrategicFormationDefinition*> Result;
	for (const FMilStrategicFormationDefinition& Formation : Formations)
	{
		if (ResolveAlias(Formation.ActorId) == ResolvedActorId && Formation.ParentFormationId.IsNone()) Result.Add(&Formation);
	}
	Result.Sort([](const FMilStrategicFormationDefinition& A, const FMilStrategicFormationDefinition& B)
	{
		return A.Id.ToString() < B.Id.ToString();
	});
	return Result;
}

TArray<const FMilStrategicFormationDefinition*> FMilStrategicForcePackage::GetChildFormations(
	FName ParentFormationId) const
{
	TArray<const FMilStrategicFormationDefinition*> Result;
	const FMilStrategicFormationDefinition* Parent = FindFormation(ParentFormationId);
	if (!Parent) return Result;
	for (FName ChildId : Parent->ChildFormationIds)
	{
		if (const FMilStrategicFormationDefinition* Child = FindFormation(ChildId)) Result.Add(Child);
	}
	return Result;
}

TArray<FName> FMilStrategicForcePackage::BuildFormationHierarchy(FName ActorId) const
{
	TArray<FName> Result;
	TMap<FName, const FMilStrategicFormationDefinition*> ById;
	ById.Reserve(Formations.Num());
	for (const FMilStrategicFormationDefinition& Formation : Formations) ById.Add(Formation.Id, &Formation);
	TFunction<void(const FMilStrategicFormationDefinition&)> Append;
	Append = [&ById, &Result, &Append](const FMilStrategicFormationDefinition& Formation)
		{
			Result.Add(Formation.Id);
			for (FName ChildId : Formation.ChildFormationIds)
			{
				if (const FMilStrategicFormationDefinition* const* Child = ById.Find(ChildId)) Append(**Child);
			}
		};
	for (const FMilStrategicFormationDefinition* Root : GetRootFormations(ActorId))
	{
		if (Root) Append(*Root);
	}
	return Result;
}

TArray<FMilStrategicFormationSearchResult> FMilStrategicForcePackage::SearchFormations(const FString& Query,
	FName ActorId, FName Branch, int32 MaximumResults) const
{
	struct FCandidate
	{
		int32 Score = 0;
		FMilStrategicFormationSearchResult Result;
	};
	TArray<FCandidate> Candidates;
	if (MaximumResults <= 0) return {};
	const FString Needle = Query.TrimStartAndEnd().ToLower();
	const FName ExactResolved = Needle.IsEmpty() ? NAME_None : ResolveAlias(FName(*Query.TrimStartAndEnd()));
	const FName ResolvedActor = ResolveAlias(ActorId);
	for (const FMilStrategicFormationDefinition& Formation : Formations)
	{
		if (!ResolvedActor.IsNone() && ResolveAlias(Formation.ActorId) != ResolvedActor) continue;
		const FMilForceStructureDefinition* Structure = FindStructure(Formation.StructureId);
		if (!Branch.IsNone() && (!Structure || Structure->Branch != Branch)) continue;
		const FString IdText = Formation.Id.ToString().ToLower();
		const FString NameText = Formation.DisplayName.ToLower();
		const FString ShortText = Formation.ShortName.ToLower();
		int32 Score = Needle.IsEmpty() ? 10 : 0;
		if (!ExactResolved.IsNone() && ExactResolved == Formation.Id) Score = 120;
		else if (IdText == Needle) Score = 110;
		else if (NameText == Needle || ShortText == Needle) Score = 100;
		else if (IdText.StartsWith(Needle) || NameText.StartsWith(Needle) || ShortText.StartsWith(Needle)) Score = 70;
		else if (IdText.Contains(Needle) || NameText.Contains(Needle) || ShortText.Contains(Needle)
			|| Formation.StructureId.ToString().ToLower().Contains(Needle)) Score = 40;
		if (Score <= 0) continue;
		FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.Score = Score;
		Candidate.Result.FormationId = Formation.Id;
		Candidate.Result.ActorId = Formation.ActorId;
		Candidate.Result.StructureId = Formation.StructureId;
		Candidate.Result.ParentFormationId = Formation.ParentFormationId;
		Candidate.Result.HomeNodeId = Formation.HomeNodeId;
		Candidate.Result.DisplayName = Formation.DisplayName;
		Candidate.Result.ShortName = Formation.ShortName;
		Candidate.Result.Echelon = Formation.Echelon;
		Candidate.Result.DataQuality = Formation.DataQuality;
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		return A.Score != B.Score ? A.Score > B.Score
			: A.Result.FormationId.ToString() < B.Result.FormationId.ToString();
	});
	TArray<FMilStrategicFormationSearchResult> Result;
	for (int32 Index = 0; Index < FMath::Min(MaximumResults, Candidates.Num()); ++Index)
		Result.Add(Candidates[Index].Result);
	return Result;
}

bool FMilStrategicForcePackage::Validate(const FMilWorldMapDocument& Map, TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion) OutErrors.Add(TEXT("Ungueltige Streitkraefte-Paketversion"));
	if (!HasStableNamespace(PackageId) || PackageRevision.IsEmpty() || ReferenceDate.IsEmpty())
		OutErrors.Add(TEXT("Streitkraeftepaket ohne stabile Identitaet, Revision oder Referenzdatum"));
	if (MapPackageId != Map.PackageId) OutErrors.Add(TEXT("Streitkraeftepaket ist an ein anderes Kartenpaket gebunden"));
	if (!CompatibleMapRevisions.Contains(Map.PackageRevision))
		OutErrors.Add(TEXT("Kartenrevision ist nicht mit dem Streitkraeftepaket kompatibel"));

	TSet<FName> SourceIds;
	for (const FMilWorldMapSource& Source : Sources)
	{
		if (!HasStableNamespace(Source.Id) || SourceIds.Contains(Source.Id) || Source.Title.IsEmpty()
			|| Source.License.IsEmpty() || Source.SourceUrl.IsEmpty() || Source.DataDate.IsEmpty() || Source.Sha256.Len() != 64)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Streitkraeftequelle: %s"), *Source.Id.ToString()));
		}
		SourceIds.Add(Source.Id);
	}

	TSet<FName> ObjectIds;
	TSet<FName> ActorIds;
	for (const FMilStrategicActorDefinition& Actor : Actors)
	{
		if (!HasStableNamespace(Actor.Id) || ObjectIds.Contains(Actor.Id) || Actor.DisplayName.IsEmpty()
			|| !SourceIds.Contains(Actor.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter strategischer Akteur: %s"), *Actor.Id.ToString()));
		}
		if (Actor.Kind == EMilStrategicActorKind::State && !Map.FindState(Actor.StateId))
			OutErrors.Add(FString::Printf(TEXT("Staatsakteur %s verweist auf unbekannten Staat"), *Actor.Id.ToString()));
		if (Actor.Kind != EMilStrategicActorKind::State && !Actor.StateId.IsNone())
			OutErrors.Add(FString::Printf(TEXT("Nichtstaatlicher Akteur %s darf kein Staatsgebiet beanspruchen"), *Actor.Id.ToString()));
		if (!Actor.CapitalNodeId.IsNone() && !Map.FindNode(Actor.CapitalNodeId))
			OutErrors.Add(FString::Printf(TEXT("Akteur %s verweist auf unbekannten Hauptstadtknoten"), *Actor.Id.ToString()));
		TSet<EMilStrategicControlMode> ControlModes;
		for (EMilStrategicControlMode Mode : Actor.AllowedControlModes)
		{
			if (ControlModes.Contains(Mode) || (!Actor.bPlayable && Mode == EMilStrategicControlMode::Human))
				OutErrors.Add(FString::Printf(TEXT("Akteur %s besitzt ungueltige oder doppelte Steuerungsart"), *Actor.Id.ToString()));
			ControlModes.Add(Mode);
		}
		if (Actor.AllowedControlModes.IsEmpty())
			OutErrors.Add(FString::Printf(TEXT("Akteur %s besitzt keine erlaubte Steuerungsart"), *Actor.Id.ToString()));
		TSet<FName> LeadershipIds;
		for (const FMilStrategicLeadershipPosition& Position : Actor.Leadership)
		{
			if (!HasStableNamespace(Position.Id) || LeadershipIds.Contains(Position.Id) || Position.Title.IsEmpty()
				|| !SourceIds.Contains(Position.SourceId))
			{
				OutErrors.Add(FString::Printf(TEXT("Akteur %s besitzt ungueltige Fuehrungsposition %s"),
					*Actor.Id.ToString(), *Position.Id.ToString()));
			}
			LeadershipIds.Add(Position.Id);
		}
		TSet<FName> GoalProfileIds;
		for (FName ProfileId : Actor.StrategicGoalProfileIds)
		{
			if (!HasStableNamespace(ProfileId) || GoalProfileIds.Contains(ProfileId))
				OutErrors.Add(FString::Printf(TEXT("Akteur %s besitzt ungueltige Zielprofilreferenz"), *Actor.Id.ToString()));
			GoalProfileIds.Add(ProfileId);
		}
		ObjectIds.Add(Actor.Id);
		ActorIds.Add(Actor.Id);
	}

	TSet<FName> StructureIds;
	TSet<FName> TacticalTemplateIds;
	for (const FMilForceStructureDefinition& Structure : Structures)
	{
		if (!HasStableNamespace(Structure.Id) || ObjectIds.Contains(Structure.Id) || Structure.DisplayName.IsEmpty()
			|| Structure.Branch.IsNone() || Structure.TacticalTemplateId.IsNone()
			|| TacticalTemplateIds.Contains(Structure.TacticalTemplateId) || !SourceIds.Contains(Structure.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Gliederungsdefinition: %s"), *Structure.Id.ToString()));
		}
		ObjectIds.Add(Structure.Id);
		StructureIds.Add(Structure.Id);
		TacticalTemplateIds.Add(Structure.TacticalTemplateId);
	}
	TMap<FName, TArray<FName>> StructureChildren;
	for (const FMilForceStructureDefinition& Structure : Structures)
	{
		TArray<FName>& ChildIds = StructureChildren.FindOrAdd(Structure.Id);
		for (const FMilForceStructureChild& Child : Structure.Children)
		{
			const FName ChildId = ResolveAlias(Child.StructureId);
			const FMilForceStructureDefinition* ChildStructure = FindStructure(ChildId);
			if (!ChildStructure || Child.Count <= 0 || ChildIds.Contains(ChildId)
				|| EchelonRank(ChildStructure->Echelon) >= EchelonRank(Structure.Echelon))
				OutErrors.Add(FString::Printf(TEXT("Gliederung %s besitzt ungueltiges Kind %s"),
					*Structure.Id.ToString(), *Child.StructureId.ToString()));
			ChildIds.Add(ChildId);
		}
	}
	TSet<FName> StructureVisiting;
	TSet<FName> StructureComplete;
	for (FName StructureId : StructureIds)
	{
		if (HasStructureCycle(StructureId, StructureChildren, StructureVisiting, StructureComplete))
		{
			OutErrors.Add(FString::Printf(TEXT("Zyklische Gliederungsdefinition bei %s"), *StructureId.ToString()));
			break;
		}
	}

	TSet<FName> FormationIds;
	TMap<FName, FName> Parents;
	for (const FMilStrategicFormationDefinition& Formation : Formations)
	{
		const FMilForceStructureDefinition* Structure = FindStructure(Formation.StructureId);
		if (!HasStableNamespace(Formation.Id) || ObjectIds.Contains(Formation.Id) || Formation.DisplayName.IsEmpty()
			|| !ActorIds.Contains(ResolveAlias(Formation.ActorId)) || !StructureIds.Contains(ResolveAlias(Formation.StructureId))
			|| !SourceIds.Contains(Formation.SourceId) || Formation.Revision < 1
			|| (Structure && Structure->Echelon != Formation.Echelon))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Formationsdefinition: %s"), *Formation.Id.ToString()));
		}
		if (!Formation.HomeNodeId.IsNone() && !Map.FindNode(Formation.HomeNodeId))
			OutErrors.Add(FString::Printf(TEXT("Formation %s verweist auf unbekannten Heimatstandort"), *Formation.Id.ToString()));
		ObjectIds.Add(Formation.Id);
		FormationIds.Add(Formation.Id);
		TSet<int32> Revisions;
		for (const FMilStrategicFormationRevision& Revision : Formation.RevisionHistory)
		{
			if (Revision.Revision < 1 || Revision.Revision > Formation.Revision
				|| Revisions.Contains(Revision.Revision) || Revision.EffectiveDate.IsEmpty()
				|| !SourceIds.Contains(Revision.SourceId)
				|| (!Revision.HomeNodeId.IsNone() && !Map.FindNode(Revision.HomeNodeId)))
			{
				OutErrors.Add(FString::Printf(TEXT("Formation %s besitzt ungueltige Revisionshistorie"), *Formation.Id.ToString()));
			}
			Revisions.Add(Revision.Revision);
		}
		Parents.Add(Formation.Id, ResolveAlias(Formation.ParentFormationId));
	}
	for (const FMilStrategicFormationDefinition& Formation : Formations)
	{
		if (!Formation.ParentFormationId.IsNone())
		{
			const FMilStrategicFormationDefinition* Parent = FindFormation(Formation.ParentFormationId);
			if (!Parent || ResolveAlias(Parent->ActorId) != ResolveAlias(Formation.ActorId)
				|| EchelonRank(Parent->Echelon) <= EchelonRank(Formation.Echelon)
				|| !Parent->ChildFormationIds.ContainsByPredicate([this, &Formation](FName ChildId)
				{
					return ResolveAlias(ChildId) == Formation.Id;
				}))
			{
				OutErrors.Add(FString::Printf(TEXT("Formation %s besitzt unbekannten oder inkonsistenten Elternverband"),
					*Formation.Id.ToString()));
			}
		}
		TSet<FName> Children;
		for (FName ChildId : Formation.ChildFormationIds)
		{
			const FName ResolvedChild = ResolveAlias(ChildId);
			const FMilStrategicFormationDefinition* Child = FindFormation(ResolvedChild);
			if (!Child || Children.Contains(ResolvedChild) || ResolveAlias(Child->ParentFormationId) != Formation.Id)
				OutErrors.Add(FString::Printf(TEXT("Formation %s besitzt inkonsistentes Kind %s"),
					*Formation.Id.ToString(), *ChildId.ToString()));
			Children.Add(ResolvedChild);
		}
	}
	TSet<FName> Visiting;
	TSet<FName> Complete;
	for (FName FormationId : FormationIds)
	{
		if (HasFormationCycle(FormationId, Parents, Visiting, Complete))
		{
			OutErrors.Add(FString::Printf(TEXT("Zyklische Formationshierarchie bei %s"), *FormationId.ToString()));
			break;
		}
	}

	TSet<FName> LegacyIds;
	for (const FMilWorldMapIdAlias& Alias : IdAliases)
	{
		const bool bTargetExists = ObjectIds.Contains(Alias.CurrentId);
		if (!HasStableNamespace(Alias.LegacyId) || Alias.CurrentId.IsNone() || Alias.LegacyId == Alias.CurrentId
			|| LegacyIds.Contains(Alias.LegacyId) || !bTargetExists)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Streitkraefte-ID-Aliasregel: %s"), *Alias.LegacyId.ToString()));
		}
		LegacyIds.Add(Alias.LegacyId);
	}
	return OutErrors.IsEmpty();
}

bool FMilStrategicForcePackage::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
	{
		if (OutError) *OutError = TEXT("Streitkraeftepaket konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilStrategicForcePackage::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	FMilStrategicForcePackage& OutPackage, TArray<FString>& OutErrors)
{
	FMilStrategicForcePackage Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
	{
		OutErrors = {TEXT("Streitkraeftedatei ist kein gueltiges Paket-JSON")};
		return false;
	}
	if (!Candidate.Validate(Map, OutErrors)) return false;
	OutPackage = MoveTemp(Candidate);
	return true;
}

bool FMilStrategicForcePackage::SaveJsonFile(const FString& Filename, FString* OutError) const
{
	FString Json;
	if (!ToJsonString(Json, OutError)) return false;
	if (!FFileHelper::SaveStringToFile(Json, *Filename, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Streitkraeftepaket konnte nicht geschrieben werden: %s"), *Filename);
		return false;
	}
	return true;
}

bool FMilStrategicForcePackage::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	FMilStrategicForcePackage& OutPackage, TArray<FString>& OutErrors)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		OutErrors = {FString::Printf(TEXT("Streitkraeftedatei nicht gelesen: %s"), *Filename)};
		return false;
	}
	return FromJsonString(Json, Map, OutPackage, OutErrors);
}

FString LexToString(EMilStrategicDataQuality Quality)
{
	switch (Quality)
	{
	case EMilStrategicDataQuality::Documented: return TEXT("Dokumentiert");
	case EMilStrategicDataQuality::Derived: return TEXT("Abgeleitet");
	case EMilStrategicDataQuality::Approximate: return TEXT("Ungefaehr");
	case EMilStrategicDataQuality::Fictional: return TEXT("Fiktiv");
	default: return TEXT("Unbekannt");
	}
}

FString LexToString(EMilStrategicControlMode Mode)
{
	switch (Mode)
	{
	case EMilStrategicControlMode::Human: return TEXT("Mensch");
	case EMilStrategicControlMode::AI: return TEXT("Technische KI");
	case EMilStrategicControlMode::Observer: return TEXT("Beobachter");
	case EMilStrategicControlMode::Inactive: return TEXT("Inaktiv");
	default: return TEXT("Unbekannt");
	}
}
