#include "MilOrganizationSubsystem.h"
#include "MilSimSettings.h"
#include "MilTacticalProfile.h"
#include "MilWorldSubsystem.h"
#include "Algo/AllOf.h"
#include "MilVehicleSubsystem.h"
#include "MilGridPath.h"
#include "MilSurfaceSubsystem.h"
#include "MilVehicleDefinition.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "MilEchelonDefinition.h"
#include "MilLeadership.h"
#include "MilOrgInstantiation.h"
#include "MilOrgTemplate.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

bool UMilOrganizationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilOrganizationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UMilUnitSubsystem>()->OnUnitConditionChanged.AddUObject(this, &UMilOrganizationSubsystem::HandleUnitConditionChanged);
	// Entfernte Fahrzeuge aus dem Modell austragen (P5-M2)
	Collection.InitializeDependency<UMilVehicleSubsystem>()->OnVehicleRemoved.AddWeakLambda(this, [this](FMilVehicleId Vehicle) { Model.RemoveVehicle(Vehicle); });

	TArray<const UMilEchelonDefinition*> Echelons;
	for (const TSoftObjectPtr<UMilEchelonDefinition>& SoftEchelon : GetDefault<UMilSimSettings>()->EchelonDefinitions)
	{
		if (const UMilEchelonDefinition* Echelon = SoftEchelon.LoadSynchronous())
		{
			Echelons.Add(Echelon);
			EchelonDefinitions.Add(Echelon->EchelonTag, Echelon);
		}
		else
		{
			UE_LOG(LogMilSimOrg, Warning, TEXT("Ebenendefinition %s konnte nicht geladen werden."), *SoftEchelon.ToString());
		}
	}
	Model.SetEchelonRules(UMilEchelonDefinition::BuildRules(Echelons));
	UE_LOG(LogMilSimOrg, Log, TEXT("%d Ebenendefinitionen geladen."), Echelons.Num());
}

void UMilOrganizationSubsystem::HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After)
{
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (Units && !Units->GetStore().CanAct(Unit))
	{
		ApplySuccession(Unit);
	}
}

void UMilOrganizationSubsystem::ApplySuccession(FMilUnitId Unit)
{
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!Units)
	{
		return;
	}
	const FMilUnitStore& Store = Units->GetStore();
	TArray<FMilOrgId> Commanded;
	MilSim::Leadership::FindOrgsCommandedBy(Model, Unit, Commanded);
	const TArray<FGameplayTag>& Priority = GetDefault<UMilSimSettings>()->CommanderRolePriority;
	for (const FMilOrgId Org : Commanded)
	{
		const FMilUnitId Successor = MilSim::Leadership::SelectSuccessor(Model, Org,
			[&Store](FMilUnitId U) { return Store.CanAct(U); },
			[&Store](FMilUnitId U) { const FMilUnitIdentity* Identity = Store.FindIdentity(U); return Identity ? Identity->Role : FGameplayTag(); },
			Priority);
		Model.SetCommander(Org, Successor);
		OnCommanderLost.Broadcast(Org, Unit, Successor);
		UE_LOG(LogMilSimOrg, Log, TEXT("%s: Befehlshaber %s ausgefallen, Nachfolger %s"), *GetOrgPath(Org), *Unit.ToString(),
			Successor.IsValid() ? *Successor.ToString() : TEXT("keiner"));
	}
}

void UMilOrganizationSubsystem::Deinitialize()
{
	if (UMilUnitSubsystem* Units = GetWorld() ? GetWorld()->GetSubsystem<UMilUnitSubsystem>() : nullptr)
	{
		Units->OnUnitConditionChanged.RemoveAll(this);
	}
	OnHierarchyChanged.Clear();
	OnCommanderLost.Clear();
	EchelonDefinitions.Reset();
	Model.Reset();
	Super::Deinitialize();
}

FMilOrgId UMilOrganizationSubsystem::SpawnFromTemplate(const UMilOrgTemplate& Template, const FGameplayTag& Faction, const FTransform& Origin, float UnitSpacing)
{
	UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	check(Units);

	// Rasteraufstellung, zentriert um Origin, Blickrichtung = Origin-Forward
	const int32 Total = MilSim::CountTemplateUnits(Template);
	const int32 Columns = FMath::Max(1, FMath::CeilToInt(FMath::Sqrt(static_cast<float>(Total))));
	const int32 Rows = FMath::Max(1, FMath::DivideAndRoundUp(Total, Columns));
	const float Yaw = Origin.Rotator().Yaw;
	int32 SpawnIndex = 0;

	MilSim::FOrgInstantiationParams Params;
	Params.Faction = Faction;
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	int32 VehicleIndex = 0;

	const FMilOrgId Root = MilSim::InstantiateOrgTemplate(Template, Model, Params,
		[&](const UMilUnitDefinition& Definition, const FGameplayTag& Role, FMilOrgId Org)
		{
			const int32 Row = SpawnIndex / Columns;
			const int32 Column = SpawnIndex % Columns;
			++SpawnIndex;
			const FVector Local((Rows - 1) * 0.5f * UnitSpacing - Row * UnitSpacing, Column * UnitSpacing - (Columns - 1) * 0.5f * UnitSpacing, 0.f);

			FMilUnitSpawnParams UnitParams;
			UnitParams.Faction = Faction;
			UnitParams.Role = Role;
			UnitParams.Org = Org;
			UnitParams.Location = Origin.TransformPosition(Local);
			// Gelaende (W-M2): auf einer Karte mit Relief steht jeder Soldat auf der Hoehe seines Platzes
			if (const UMilWorldSubsystem* WorldHeights = GetWorld()->GetSubsystem<UMilWorldSubsystem>(); WorldHeights && WorldHeights->HasRelief())
			{
				UnitParams.Location.Z = WorldHeights->GetHeightAt(UnitParams.Location);
			}
			UnitParams.Yaw = Yaw;
			return Units->CreateUnit(Definition, UnitParams);
		},
		[&](const UMilVehicleDefinition& Definition, FMilOrgId Org)
		{
			// Fahrzeuge (P5-M2) hinter der Aufstellung nebeneinander, gleiche Blickrichtung
			FMilVehicleSpawnParams VehicleParams;
			VehicleParams.Faction = Faction;
			VehicleParams.Org = Org;
			const float Back = (Rows - 1) * 0.5f * UnitSpacing + 300.f + Definition.Dimensions.X * 0.5f;
			const float Side = (VehicleIndex % 2 == 0 ? 1.f : -1.f) * ((VehicleIndex + 1) / 2) * (Definition.Dimensions.Y + 400.f);
			VehicleParams.Location = Origin.TransformPosition(FVector(-Back - (VehicleIndex / 6) * (Definition.Dimensions.X + 500.f), Side, 0.f));
			// Gelaende (W-M2): Fahrzeuge stehen auf der Hoehe ihres Platzes
			if (const UMilWorldSubsystem* WorldHeights = GetWorld()->GetSubsystem<UMilWorldSubsystem>(); WorldHeights && WorldHeights->HasRelief())
			{
				VehicleParams.Location.Z = WorldHeights->GetHeightAt(VehicleParams.Location);
			}
			VehicleParams.Yaw = Yaw;
			++VehicleIndex;
			if (Definition.Category == EMilVehicleCategory::Water)
			{
				// Boote (P5-M6) ins naechste Wasser (Untergrund MilSim.Surface.Water, bis 150 m)
				if (UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>())
				{
					static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"));
					const float Cell = 500.f;
					const FVector From = VehicleParams.Location;
					FIntPoint Found;
					if (MilSim::GridPath::FindNearestPassable(FIntPoint(FMath::FloorToInt(From.X / Cell), FMath::FloorToInt(From.Y / Cell)), 30,
						[&](const FIntPoint& C) { return Surfaces->GetSurfaceAt(FVector((C.X + 0.5f) * Cell, (C.Y + 0.5f) * Cell, From.Z)) == Water; }, Found))
					{
						VehicleParams.Location = FVector((Found.X + 0.5f) * Cell, (Found.Y + 0.5f) * Cell, From.Z);
					}
				}
			}
			return Vehicles ? Vehicles->CreateVehicle(Definition, VehicleParams) : FMilVehicleId();
		});

	UE_LOG(LogMilSimOrg, Log, TEXT("Template %s erzeugt: Wurzel %s, %d Einheiten, Fraktion %s"),
		*Template.GetName(), *Root.ToString(), SpawnIndex, *Faction.ToString());
	OnHierarchyChanged.Broadcast();
	return Root;
}

void UMilOrganizationSubsystem::DumpToLog() const
{
	UE_LOG(LogMilSimOrg, Log, TEXT("=== Organisationen: %d, zugeordnete Einheiten: %d ==="), Model.NumOrgs(), Model.NumAssignedUnits());
	for (const FMilOrgId Root : Model.GetRootOrgs())
	{
		DumpOrgRecursive(Root, 0);
	}
}

void UMilOrganizationSubsystem::DumpOrgRecursive(FMilOrgId Org, int32 Depth) const
{
	const FMilOrgNode* Node = Model.FindOrg(Org);
	if (!Node)
	{
		return;
	}
	UE_LOG(LogMilSimOrg, Log, TEXT("%s%s '%s' [%s] %s  Einheiten: %d  Fuehrer: %s"),
		*FString::ChrN(Depth * 2, TEXT(' ')), *Node->Id.ToString(), *Node->Name, *Node->Echelon.ToString(),
		*Node->Faction.ToString(), Node->Units.Num(), *Node->Commander.ToString());
	for (const FMilOrgId Child : Node->Children)
	{
		DumpOrgRecursive(Child, Depth + 1);
	}
}

static FAutoConsoleCommandWithWorld GMilDumpOrgsCommand(
	TEXT("MilSim.Debug.DumpOrgs"),
	TEXT("Schreibt die Organisationshierarchie ins Log."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr)
		{
			Orgs->DumpToLog();
		}
	}));

void UMilOrganizationSubsystem::AssignCommandToCoveredOrgs(FMilCommandId Command, TConstArrayView<FMilUnitId> Units)
{
	TArray<FMilOrgId> Covered;
	Model.FindOrgsFullyCovered(Units, Covered);
	for (const FMilOrgId Org : Covered)
	{
		Model.SetCurrentCommand(Org, Command);
	}
}

void UMilOrganizationSubsystem::ClearCommand(FMilCommandId Command)
{
	Model.ClearCommand(Command);
}

const UMilEchelonDefinition* UMilOrganizationSubsystem::FindEchelonDefinition(const FGameplayTag& Echelon) const
{
	const TObjectPtr<const UMilEchelonDefinition>* Found = EchelonDefinitions.Find(Echelon);
	return Found ? Found->Get() : nullptr;
}

FString UMilOrganizationSubsystem::GetOrgPath(FMilOrgId Org) const
{
	TArray<FString> Parts;
	int32 Guard = Model.NumOrgs() + 1;
	for (const FMilOrgNode* Node = Model.FindOrg(Org); Node && Guard-- > 0; Node = Model.FindOrg(Node->Parent))
	{
		Parts.Insert(Node->Name, 0);
	}
	return FString::Join(Parts, TEXT(" > "));
}

void UMilOrganizationSubsystem::SetOrgFormation(FMilOrgId Org, const FGameplayTag& Formation, bool bVehicle)
{
	if (Model.SetFormation(Org, Formation, bVehicle) == EMilOrgResult::Ok)
	{
		UE_LOG(LogMilSimOrg, Log, TEXT("%s von %s: %s"), bVehicle ? TEXT("Fahrzeugformation") : TEXT("Formation"), *Org.ToString(), *Formation.ToString());
		OnOrgLayoutChanged.Broadcast(Org);
	}
}

FMilOrgId UMilOrganizationSubsystem::FormTeam(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Echelon)
{
	if (Units.IsEmpty() || !Echelon.IsValid())
	{
		return FMilOrgId();
	}
	FMilOrgId Parent = Model.FindLowestCommonAncestor(Units);
	while (Parent.IsValid() && !Model.GetEchelonRules().IsChildAllowed(Model.FindOrg(Parent)->Echelon, Echelon))
	{
		Parent = Model.FindOrg(Parent)->Parent;
	}
	if (!Parent.IsValid() && !Model.GetEchelonRules().IsEmpty())
	{
		UE_LOG(LogMilSimOrg, Log, TEXT("Trupp bilden: kein Vorgesetzter erlaubt die Ebene %s."), *Echelon.ToString());
		return FMilOrgId();
	}

	const UMilEchelonDefinition* EchelonDefinition = FindEchelonDefinition(Echelon);
	const FString BaseName = EchelonDefinition && !EchelonDefinition->DisplayName.IsEmpty() ? EchelonDefinition->DisplayName.ToString() : FString(TEXT("Trupp"));
	FMilOrgId NewOrg;
	if (Model.AddOrg(FString::Printf(TEXT("%s (neu %d)"), *BaseName, ++FormedTeamCounter), Echelon, Parent, NewOrg) != EMilOrgResult::Ok)
	{
		return FMilOrgId();
	}
	for (const FMilUnitId Unit : Units)
	{
		Model.AssignUnit(Unit, NewOrg);
	}
	Model.SetCommander(NewOrg, Units[0]);
	UE_LOG(LogMilSimOrg, Log, TEXT("Neuer Verband %s aus %d Einheiten unter %s"), *NewOrg.ToString(), Units.Num(), *Parent.ToString());
	OnHierarchyChanged.Broadcast();
	return NewOrg;
}

void UMilOrganizationSubsystem::TakeCommandOf(FMilOrgId Org)
{
	const FMilOrgNode* Node = Model.FindOrg(Org);
	if (!Node)
	{
		return;
	}
	bool bChanged = false;
	const bool bShouldBeIndependent = Node->Parent.IsValid();
	if (Node->bIndependent != bShouldBeIndependent)
	{
		Model.SetIndependent(Org, bShouldBeIndependent);
		bChanged = true;
	}
	TArray<FMilOrgId> Subtree;
	Model.CollectSubtree(Org, Subtree);
	for (const FMilOrgId Sub : Subtree)
	{
		if (Sub != Org && Model.FindOrg(Sub)->bIndependent)
		{
			Model.SetIndependent(Sub, false);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		UE_LOG(LogMilSimOrg, Verbose, TEXT("%s fuehrt selbststaendig: %d"), *Org.ToString(), bShouldBeIndependent);
		OnOrgLayoutChanged.Broadcast(Org);
	}
}

EMilOrgResult UMilOrganizationSubsystem::AttachOrg(FMilOrgId Org, FMilOrgId NewParent)
{
	const FMilOrgNode* Node = Model.FindOrg(Org);
	if (!Node)
	{
		return EMilOrgResult::NotFound;
	}
	const FMilOrgId OldParent = Node->Parent;
	const EMilOrgResult Result = Model.SetParent(Org, NewParent);
	if (Result != EMilOrgResult::Ok)
	{
		UE_LOG(LogMilSimOrg, Log, TEXT("Unterstellen von %s abgelehnt: %s"), *GetOrgPath(Org), LexToString(Result));
		return Result;
	}
	if (!OriginalParents.Contains(Org))
	{
		OriginalParents.Add(Org, OldParent);
	}
	else if (OriginalParents[Org] == NewParent)
	{
		OriginalParents.Remove(Org); // wieder an der Herkunft
	}
	UE_LOG(LogMilSimOrg, Log, TEXT("%s unterstellt"), *GetOrgPath(Org));
	OnHierarchyChanged.Broadcast();
	OnOrgLayoutChanged.Broadcast(Org);
	return Result;
}

FMilOrgId UMilOrganizationSubsystem::FindAttachParent(FMilOrgId Org, FMilUnitId TargetUnit) const
{
	const FMilOrgNode* Node = Model.FindOrg(Org);
	if (!Node)
	{
		return FMilOrgId();
	}
	for (FMilOrgId Candidate = Model.GetOrgOfUnit(TargetUnit); Candidate.IsValid(); )
	{
		const FMilOrgNode* Parent = Model.FindOrg(Candidate);
		if (!Parent)
		{
			break;
		}
		if (Candidate != Org && !Model.IsInSubtree(Org, Candidate) && Model.GetEchelonRules().IsChildAllowed(Parent->Echelon, Node->Echelon))
		{
			return Candidate;
		}
		Candidate = Parent->Parent;
	}
	return FMilOrgId();
}

FMilOrgId UMilOrganizationSubsystem::FormTaskForce(TConstArrayView<FMilOrgId> Orgs, const FString& Name)
{
	if (Orgs.Num() < 2)
	{
		return FMilOrgId();
	}
	// Ebene: die niedrigste, die alle Mitglieder als Unterverbaende aufnehmen darf
	static const TCHAR* Levels[] = { TEXT("MilSim.Echelon.Platoon"), TEXT("MilSim.Echelon.Company"), TEXT("MilSim.Echelon.Battalion"), TEXT("MilSim.Echelon.Brigade"),
		TEXT("MilSim.Echelon.Division") };
	FGameplayTag Echelon;
	for (const TCHAR* Level : Levels)
	{
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Level, false);
		if (Tag.IsValid() && Algo::AllOf(Orgs, [&](FMilOrgId O) { const FMilOrgNode* N = Model.FindOrg(O); return N && Model.GetEchelonRules().IsChildAllowed(Tag, N->Echelon); }))
		{
			Echelon = Tag;
			break;
		}
	}
	const FMilOrgNode* First = Model.FindOrg(Orgs[0]);
	if (!Echelon.IsValid() || !First)
	{
		return FMilOrgId();
	}
	// Elternverband: gemeinsamer Elternverband der Mitglieder (sonst keiner = oberster Verband), wenn er die neue Ebene aufnehmen darf
	FMilOrgId Parent = First->Parent;
	for (const FMilOrgId O : Orgs)
	{
		Parent = Model.FindOrg(O) && Model.FindOrg(O)->Parent == Parent ? Parent : FMilOrgId();
	}
	if (Parent.IsValid() && !Model.GetEchelonRules().IsChildAllowed(Model.FindOrg(Parent)->Echelon, Echelon))
	{
		Parent = FMilOrgId();
	}
	FMilOrgId TaskForce;
	const FString TFName = Name.IsEmpty() ? FString::Printf(TEXT("Kampfgruppe %d"), ++TaskForceCounter) : Name;
	if (Model.AddOrg(TFName, Echelon, Parent, TaskForce) != EMilOrgResult::Ok)
	{
		return FMilOrgId();
	}
	Model.SetFaction(TaskForce, First->Faction, false);
	TaskForces.Add(TaskForce);
	for (const FMilOrgId O : Orgs)
	{
		AttachOrg(O, TaskForce);
	}
	if (First->Commander.IsValid())
	{
		Model.SetCommander(TaskForce, First->Commander);
	}
	UE_LOG(LogMilSimOrg, Log, TEXT("%s gebildet (%d Verbaende)"), *GetOrgPath(TaskForce), Orgs.Num());
	OnHierarchyChanged.Broadcast();
	return TaskForce;
}

bool UMilOrganizationSubsystem::RestoreOrg(FMilOrgId Org)
{
	if (TaskForces.Contains(Org))
	{
		const FMilOrgNode* Node = Model.FindOrg(Org);
		const TArray<FMilOrgId> Members = Node ? Node->Children : TArray<FMilOrgId>();
		for (const FMilOrgId Member : Members)
		{
			RestoreOrg(Member);
		}
		TaskForces.Remove(Org);
		Model.RemoveOrg(Org);
		UE_LOG(LogMilSimOrg, Log, TEXT("Kampfgruppe %s aufgeloest"), *Org.ToString());
		OnHierarchyChanged.Broadcast();
		return true;
	}
	const FMilOrgId* Original = OriginalParents.Find(Org);
	if (!Original)
	{
		return false;
	}
	const FMilOrgId Target = *Original;
	if (Model.SetParent(Org, Target) != EMilOrgResult::Ok)
	{
		return false;
	}
	OriginalParents.Remove(Org);
	UE_LOG(LogMilSimOrg, Log, TEXT("%s zurueckgefuehrt"), *GetOrgPath(Org));
	OnHierarchyChanged.Broadcast();
	OnOrgLayoutChanged.Broadcast(Org);
	return true;
}

const UMilTacticalProfile* UMilOrganizationSubsystem::GetEffectiveProfile(FMilOrgId Org) const
{
	// Nach oben, bis ein Verband ein Profil gesetzt hat. Die Kette ist kurz (hoechstens Division -> Trupp),
	// trotzdem eine Schranke gegen eine fehlerhaft verkettete Gliederung.
	for (int32 Guard = 0; Guard < 16 && Org.IsValid(); ++Guard)
	{
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node)
		{
			break;
		}
		if (!Node->Profile.IsNull())
		{
			if (const UMilTacticalProfile* Profile = ResolveProfile(Node->Profile))
			{
				return Profile;
			}
		}
		Org = Node->Parent;
	}
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	return Settings && !Settings->DefaultTacticalProfile.IsNull() ? ResolveProfile(Settings->DefaultTacticalProfile) : nullptr;
}

const UMilTacticalProfile* UMilOrganizationSubsystem::ResolveProfile(const TSoftObjectPtr<UMilTacticalProfile>& Profile) const
{
	const FSoftObjectPath& Path = Profile.ToSoftObjectPath();
	for (FProfileCacheEntry& Entry : ProfileCache)
	{
		if (Entry.Path == Path)
		{
			if (const UMilTacticalProfile* Cached = Entry.Profile.Get())
			{
				return Cached;
			}
			const UMilTacticalProfile* Reloaded = Profile.LoadSynchronous();	// inzwischen entladen
			Entry.Profile = Reloaded;
			return Reloaded;
		}
	}
	const UMilTacticalProfile* Loaded = Profile.LoadSynchronous();
	if (Loaded)
	{
		ProfileCache.Add({ Path, Loaded });
	}
	return Loaded;
}

void UMilOrganizationSubsystem::SetProfile(FMilOrgId Org, const UMilTacticalProfile* Profile)
{
	Model.SetOrgProfile(Org, Profile ? FSoftObjectPath(Profile) : FSoftObjectPath());
}

const UMilTacticalProfile* UMilOrganizationSubsystem::GetProfileOfUnit(FMilUnitId Unit) const
{
	const FMilOrgId Org = Model.GetOrgOfUnit(Unit);
	return Org.IsValid() ? GetEffectiveProfile(Org) : GetEffectiveProfile(FMilOrgId());
}
