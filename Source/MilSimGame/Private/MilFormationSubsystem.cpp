#include "MilFormationSubsystem.h"
#include "MilTacticalProfile.h"
#include "MilOrderSubsystem.h"
#include "Engine/World.h"
#include "MilEchelonDefinition.h"
#include "MilFormationDefinition.h"
#include "MilOrgTemplate.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "MilPosture.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimProfiling.h"
#include "MilSimLODSubsystem.h"
#include "MilNavClearanceSubsystem.h"
#include "MilNavigationUtils.h"
#include "MilMorale.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"
#include "MilPerception.h"
#include "MilScenarioSubsystem.h"
#include "MilMovementSubsystem.h"
#include "MilEngineeringSubsystem.h"

bool UMilFormationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilFormationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
	ClearanceSubsystem = Collection.InitializeDependency<UMilNavClearanceSubsystem>();
	OrganizationSubsystem->OnHierarchyChanged.AddUObject(this, &UMilFormationSubsystem::MarkDirty);
	OrganizationSubsystem->OnOrgLayoutChanged.AddUObject(this, &UMilFormationSubsystem::MarkRootDirtyNow);
	UnitSubsystem->OnUnitRemoved.AddWeakLambda(this, [this](FMilUnitId) { MarkDirty(); });
	// Nur Ausfaelle aendern die Zuordnung (verwundet bleibt handlungsfaehig); gebuendelt hoechstens jeden 4. Schritt (P3-M6)
	UnitSubsystem->OnUnitConditionChanged.AddWeakLambda(this, [this](FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After)
	{
		const bool bCouldAct = Before == MilSimTags::Condition_Healthy || Before == MilSimTags::Condition_Wounded; // gefangen zaehlt als Ausfall (N-M6)
		const bool bCanAct = After == MilSimTags::Condition_Healthy || After == MilSimTags::Condition_Wounded;
		if (bCouldAct != bCanAct)
		{
			MarkRootDirtyForUnit(Unit);
		}
	});

	for (const TSoftObjectPtr<UMilFormationDefinition>& Soft : GetDefault<UMilSimSettings>()->FormationDefinitions)
	{
		const UMilFormationDefinition* Definition = Soft.LoadSynchronous();
		if (!Definition || !Definition->FormationTag.IsValid())
		{
			UE_LOG(LogMilSimMovement, Warning, TEXT("Formationsdefinition %s fehlt oder hat keinen Tag."), *Soft.ToString());
			continue;
		}
		Definitions.Add(Definition->FormationTag, Definition);
		HotkeyFormations.Add(Definition);
	}
	UE_LOG(LogMilSimMovement, Log, TEXT("%d Formationen geladen."), Definitions.Num());
}

void UMilFormationSubsystem::Deinitialize()
{
	if (OrganizationSubsystem)
	{
		OrganizationSubsystem->OnHierarchyChanged.RemoveAll(this);
		OrganizationSubsystem->OnOrgLayoutChanged.RemoveAll(this);
	}
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
	}
	OnUnitFormationSettled.Clear();
	Super::Deinitialize();
}

FGameplayTag UMilFormationSubsystem::GetEffectiveFormationTag(FMilOrgId Org) const
{
	if (const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org))
	{
		const UMilEchelonDefinition* Echelon = OrganizationSubsystem->FindEchelonDefinition(Node->Echelon);
		// Gewaehlte Formation nur, wenn die Ebene sie erlaubt (alte Daten/Szenarien -> Ebenenstandard, F-M1)
		if (Node->Formation.IsValid() && (!Echelon || Echelon->AllowsFormation(Node->Formation, false)))
		{
			return Node->Formation;
		}
		if (Echelon && Echelon->DefaultFormation.IsValid())
		{
			return Echelon->DefaultFormation;
		}
	}
	return GetDefault<UMilSimSettings>()->DefaultFormation;
}

FGameplayTag UMilFormationSubsystem::GetEffectiveVehicleFormationTag(FMilOrgId Org) const
{
	if (const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org))
	{
		const UMilEchelonDefinition* Echelon = OrganizationSubsystem->FindEchelonDefinition(Node->Echelon);
		if (Node->VehicleFormation.IsValid() && (!Echelon || Echelon->AllowsFormation(Node->VehicleFormation, true)))
		{
			return Node->VehicleFormation;
		}
		if (Echelon && Echelon->DefaultVehicleFormation.IsValid())
		{
			return Echelon->DefaultVehicleFormation;
		}
	}
	return FGameplayTag();
}

FGameplayTag UMilFormationSubsystem::GetActiveFormationTag(FMilOrgId Org) const
{
	const FGameplayTag Tag = GetEffectiveFormationTag(Org);
	const UMilFormationDefinition* Definition = FindDefinition(Tag);
	if (Definition && Definition->bStationaryOnly && IsFormationRootMoving(Org))
	{
		return GetMovingFormationTag(Org, *Definition);
	}
	return Tag;
}

FGameplayTag UMilFormationSubsystem::GetMovingFormationTag(FMilOrgId Org, const UMilFormationDefinition& Definition) const
{
	if (Definition.MovingFormation.IsValid())
	{
		return Definition.MovingFormation;
	}
	const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org);
	const UMilEchelonDefinition* Echelon = Node ? OrganizationSubsystem->FindEchelonDefinition(Node->Echelon) : nullptr;
	const FGameplayTag Default = Echelon ? (Definition.bVehicleFormation ? Echelon->DefaultVehicleFormation : Echelon->DefaultFormation) : FGameplayTag();
	const UMilFormationDefinition* DefaultDefinition = FindDefinition(Default);
	return DefaultDefinition && !DefaultDefinition->bStationaryOnly ? Default : GetDefault<UMilSimSettings>()->DefaultFormation;
}

TArray<FGameplayTag> UMilFormationSubsystem::GetAllowedFormations(FMilOrgId Org, bool bVehicle) const
{
	TArray<FGameplayTag> Result;
	const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org);
	const UMilEchelonDefinition* Echelon = Node ? OrganizationSubsystem->FindEchelonDefinition(Node->Echelon) : nullptr;
	const TArray<FGameplayTag>* Configured = Echelon ? (bVehicle ? &Echelon->AllowedVehicleFormations : &Echelon->AllowedFormations) : nullptr;
	if (Configured && !Configured->IsEmpty())
	{
		for (const FGameplayTag& Tag : *Configured)
		{
			const UMilFormationDefinition* Definition = FindDefinition(Tag);
			if (Definition && Definition->bVehicleFormation == bVehicle)
			{
				Result.Add(Tag);
			}
		}
		return Result;
	}
	for (const TObjectPtr<const UMilFormationDefinition>& Definition : HotkeyFormations)
	{
		if (Definition && Definition->bVehicleFormation == bVehicle)
		{
			Result.Add(Definition->FormationTag);
		}
	}
	return Result;
}

bool UMilFormationSubsystem::IsFormationAllowed(FMilOrgId Org, const FGameplayTag& Formation) const
{
	const UMilFormationDefinition* Definition = FindDefinition(Formation);
	return Definition && GetAllowedFormations(Org, Definition->bVehicleFormation).Contains(Formation);
}

bool UMilFormationSubsystem::IsVehicleFormation(const FGameplayTag& Formation) const
{
	const UMilFormationDefinition* Definition = FindDefinition(Formation);
	return Definition && Definition->bVehicleFormation;
}

FMilOrgId UMilFormationSubsystem::FindFormationRoot(FMilOrgId Org) const
{
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	for (int32 Guard = 0; Guard < 64; ++Guard)
	{
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node || Node->bIndependent || !Node->Parent.IsValid())
		{
			break;
		}
		Org = Node->Parent;
	}
	return Org;
}

bool UMilFormationSubsystem::IsFormationRootMoving(FMilOrgId Org) const
{
	return MovingRoots.Contains(FindFormationRoot(Org));
}

void UMilFormationSubsystem::UpdateStationaryForms()
{
	if (StationaryRoots.IsEmpty() && MovingRoots.IsEmpty())
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const auto IsAvailable = [&Store](FMilUnitId Unit)
	{
		const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
		return Slot && !Slot->bDetached && Store.CanAct(Unit);
	};
	TArray<FMilOrgId> Roots = StationaryRoots.Array();
	for (const FMilOrgId Root : MovingRoots)
	{
		Roots.AddUnique(Root);
	}
	Roots.Sort([](const FMilOrgId& A, const FMilOrgId& B) { return A.Value < B.Value; }); // reproduzierbar
	for (const FMilOrgId Root : Roots)
	{
		const FMilUnitId Anchor = MilSim::Formation::FindAnchorUnit(Model, Root, IsAvailable);
		const FMilUnitPath* Path = Anchor.IsValid() ? Store.FindPath(Anchor) : nullptr;
		const bool bMoving = Path && Path->HasRemainingWaypoints() && !Path->bFormationRoute;
		if (bMoving != MovingRoots.Contains(Root))
		{
			if (bMoving)
			{
				MovingRoots.Add(Root);
			}
			else
			{
				MovingRoots.Remove(Root);
			}
			UE_LOG(LogMilSimMovement, Verbose, TEXT("Formation %s: %s"), *Root.ToString(), bMoving ? TEXT("Ersatzform in Bewegung") : TEXT("gewaehlte Form im Stand"));
			MarkRootDirtyNow(Root);
		}
	}
}

bool UMilFormationSubsystem::GetVehicleFormationOrder(FMilOrgId Org, FMilVehicleFormationOrder& OutOrder) const
{
	const UMilFormationDefinition* Definition = FindDefinition(GetEffectiveVehicleFormationTag(Org));
	if (!Definition)
	{
		return false;
	}
	OutOrder.Params = Definition->Params;
	OutOrder.Params.Seed = GetTypeHash(Org);
	OutOrder.bStationaryOnly = Definition->bStationaryOnly;
	const UMilFormationDefinition* Moving = Definition->bStationaryOnly ? FindDefinition(GetMovingFormationTag(Org, *Definition)) : Definition;
	OutOrder.MovingParams = Moving && Moving->bVehicleFormation ? Moving->Params : Definition->Params;
	if (OutOrder.bStationaryOnly && !(Moving && Moving->bVehicleFormation))
	{
		OutOrder.MovingParams.Shape = EMilFormationShape::Column; // ohne passende Ersatzform: Kolonne
	}
	return true;
}

// K8-2: zweite Linie in der Gefechtsgliederung (Gegenprobe fuer Messungen: 0 = alle Unterverbaende in einer Linie)
static TAutoConsoleVariable<int32> CVarFormationCombatSecondLine(TEXT("MilSim.Formation.CombatSecondLine"), 1,
	TEXT("Gefechtsgliederung: nur Kampftruppen in der Linie, alle anderen dahinter (K8-2). 0 = eine Linie wie bisher."));

FMilFormationParams UMilFormationSubsystem::GetParamsForOrg(FMilOrgId Org) const
{
	const UMilFormationDefinition* Definition = FindDefinition(GetEffectiveFormationTag(Org));
	if (Definition && Definition->bStationaryOnly)
	{
		// Nur im Stand (F-M1): Wurzel merken; in Bewegung gilt die Ersatzform
		const FMilOrgId Root = FindFormationRoot(Org);
		StationaryRoots.Add(Root);
		if (MovingRoots.Contains(Root))
		{
			if (const UMilFormationDefinition* Moving = FindDefinition(GetMovingFormationTag(Org, *Definition)))
			{
				Definition = Moving;
			}
		}
	}
	FMilFormationParams Params = Definition ? Definition->Params : FMilFormationParams();
	Params.Seed = GetTypeHash(Org);
	// NA-Rest: bei Dunkelheit enger (Sichtverbindung halten); am Tag Faktor 1 - nichts aendert sich
	if (const UMilScenarioSubsystem* Scenario = GetWorld() ? GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr)
	{
		const float NightSpacing = MilSim::Perception::NightFormationSpacingFactor(Scenario->GetSetup().Options.HourOfDay);
		if (NightSpacing < 1.f)
		{
			Params.Spacing *= NightSpacing;
			Params.DepthSpacing *= NightSpacing;
		}
	}
	// Einstellungen des Spielers (UT-M7): Sie dehnen und verschieben die Form, ohne sie zu ersetzen.
	const FMilFormationAdjust Adjust = OrganizationSubsystem->GetModel().GetOrgFormationAdjust(Org);
	if (!Adjust.IsDefault())
	{
		// Abstand (Spieltest 2026-11-16): seitlich und nach hinten; die Tiefe kommt eigens dazu
		Params.Spacing *= Adjust.SpacingScale;
		Params.DepthSpacing *= Adjust.DepthScale * Adjust.SpacingScale;
		Params.FocusOffset = Adjust.Focus == EMilFormationFocus::Left ? -0.5f
			: Adjust.Focus == EMilFormationFocus::Right ? 0.5f : 0.f;
	}
	if (Definition && !SpreadRoots.IsEmpty())
	{
		// Oberster Verband im Gefecht -> groessere Abstaende
		const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
		FMilOrgId Root = Org;
		while (const FMilOrgNode* Node = Model.FindOrg(Root))
		{
			if (!Node->Parent.IsValid())
			{
				break;
			}
			Root = Node->Parent;
		}
		if (SpreadRoots.Contains(Root))
		{
			Params.Spacing *= Definition->ContactSpacingFactor;
			Params.DepthSpacing *= Definition->ContactSpacingFactor;
		}
	}
	// Gefechtsbreite je Ebene und Auftragsart (Benutzer 2026-10-24, docs/CONCEPT_WORLD.md Paragraph 10):
	// Stellt ein Verband seine Unterverbaende nebeneinander auf, richtet sich die Breite der Reihe nach seiner
	// Ebene und danach, ob er angreift oder verteidigt. Bei aufgeloesten Formationen (Soldaten einer Gruppe)
	// bleibt es beim Abstand der Formation.
	if (Definition && !Params.bFlattenSubunits && Params.Shape == EMilFormationShape::Line)
	{
		if (const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org))
		{
			Params.TargetWidth = MilSim::Formation::FrontageCm(Node->Echelon, GetFrontageTask(Org))
				* OrganizationSubsystem->GetModel().GetOrgFormationAdjust(Org).WidthScale	// UT-M7
				* OrganizationSubsystem->GetModel().GetOrgFormationAdjust(Org).SpacingScale;	// Abstand auch zwischen den Teilen
			// Variante des Angriffs (UT-M3): "breit" zieht die Front auseinander, "Schwerpunkt" zieht sie
			// zusammen und verschiebt die Kraefte zu einer Seite.
			if (const UMilOrderSubsystem* Orders = GetWorld() ? GetWorld()->GetSubsystem<UMilOrderSubsystem>() : nullptr)
			{
				if (const FMilOrder* Order = Orders->FindLastOrderOfOrg(Org); Order && !Order->IsFinished())
				{
					Params.TargetWidth *= MilSim::Tactical::VariantFrontageFactor(Order->Options.AttackVariant);
				}
			}
			// K8-2 (Sichttest 2026-12-02): In der Gefechtsgliederung stehen nur die Kampftruppen in der Linie,
			// alle anderen Unterverbaende (Unterstuetzung, Versorgung, Fuehrung) in einer zweiten Linie dahinter.
			// Kampftruppen sind die Gattungen in CombatBranches; ohne eigene Gattung zaehlt die des Vorgesetzten.
			if (CVarFormationCombatSecondLine.GetValueOnGameThread() != 0)
			{
				const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
				FMilSubunitLineRule CombatRule;
				CombatRule.bRearNonCombat = true;
				const FMilUnitStore& Store = UnitSubsystem->GetStore();
				MilSim::Formation::ComputeRearSubunits(OrganizationSubsystem->GetModel(), Org, CombatRule, Settings->CombatBranches,
					[&Store](FMilUnitId Unit) { return Store.CanAct(Unit); }, Params.RearSubunits, true);
				if (!Params.RearSubunits.IsEmpty())
				{
					Params.bOrderedSubunits = true;
					Params.bLeaderSubunitRear = true;
				}
			}
		}
	}
	return Params;
}

MilSim::Formation::EMilFrontageTask UMilFormationSubsystem::GetFrontageTask(FMilOrgId Org) const
{
	// Auftragsart des Verbandes bzw. des naechsten Vorgesetzten mit Auftrag
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const UMilOrderSubsystem* Orders = GetWorld() ? GetWorld()->GetSubsystem<UMilOrderSubsystem>() : nullptr;
	for (FMilOrgId At = Org; At.IsValid(); )
	{
		const FMilOrgNode* Node = Model.FindOrg(At);
		if (!Node)
		{
			break;
		}
		if (Orders && Node->CurrentCommand.IsValid())
		{
			if (const FMilOrder* Order = Orders->FindOrder(Node->CurrentCommand))
			{
				return MilSim::Formation::FrontageTaskFor(Order->Type);
			}
		}
		At = Node->Parent;
	}
	return MilSim::Formation::EMilFrontageTask::Attack;
}

void UMilFormationSubsystem::UpdateContactSpread()
{
	// Nur einmal je Sekunde (jede Aenderung kostet eine vollstaendige Neuberechnung der Plaetze)
	const int64 Step = SimLODSubsystem->GetStepIndex();
	if (Step % SpreadCheckInterval != 0)
	{
		return;
	}
	TSet<FMilOrgId> NewSpread;
	for (const FMilOrgId Root : OrganizationSubsystem->GetModel().GetRootOrgs())
	{
		if (SimLODSubsystem->IsRootInContact(Root))
		{
			LastContactStep.Add(Root, Step);
		}
		const int64* Last = LastContactStep.Find(Root);
		if (Last && Step - *Last < SpreadHoldSteps && Step >= *Last)
		{
			NewSpread.Add(Root);
		}
	}
	if (NewSpread.Num() != SpreadRoots.Num() || !NewSpread.Includes(SpreadRoots))
	{
		// Abstaende geaendert -> Plaetze der betroffenen Verbaende neu berechnen (gebuendelt wie nach Ausfaellen)
		for (const FMilOrgId Root : NewSpread.Difference(SpreadRoots).Union(SpreadRoots.Difference(NewSpread)))
		{
			CasualtyDirtyRoots.Add(Root);
		}
		bCasualtyDirty = true;
		SpreadRoots = MoveTemp(NewSpread);
	}
}

void UMilFormationSubsystem::UpdateStalls(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		const MilSim::Movement::FFollowEntry& Entry = FollowEntries[k];
		FMilUnitOrderState& Order = Store.GetOrderStatesMutable()[Entry.UnitIndex];
		// Oberster Anker der Kette (Pfadlaeufer) bewegt sich tatsaechlich - Zwischenanker koennen selbst festhaengen und
		// im Gedraenge hin und her rutschen, ohne voranzukommen
		const bool bAnchorMoving = Store.GetMovements()[ChainRootIndex[k]].Velocity.SizeSquared2D() > FMath::Square(20.f);
		// Plaetze, die nachweislich nicht wie geplant erreichbar sind (aufs Navmesh verschoben bzw. zurueckgezogen), gelten
		// nach StallSeconds als eingenommen; sonst (Gedraenge, das sich meist von selbst loest) erst nach StallSecondsCrowded
		const bool bSlotCorrected = !SlotCorrections[k].IsNearlyZero(1.f);
		if (bAnchorMoving || Order.State != MilSimTags::UnitState_Moving || (CurrentFrozen.IsValidIndex(Entry.UnitIndex) && CurrentFrozen[Entry.UnitIndex]))
		{
			StallTimers[k] = 0.f;
			StallBestDistance[k] = TNumericLimits<float>::Max();
			continue;
		}
		const float Distance = static_cast<float>(FVector::Dist2D(Store.GetTransforms()[Entry.UnitIndex].Location, ComputeSlotLocation(k) + SlotCorrections[k]));
		if (Distance < StallBestDistance[k] - 10.f)
		{
			StallBestDistance[k] = Distance;
			StallTimers[k] = 0.f;
			continue;
		}
		StallTimers[k] += StepSeconds;
		if (StallTimers[k] >= (bSlotCorrected ? StallSeconds : StallSecondsCrowded))
		{
			// Platz nicht erreichbar (Hindernis, Navmesh-Rand, Gedraenge): bestmoegliche Position gilt als eingenommen
			Order.State = MilSimTags::UnitState_Idle;
			Store.GetMovementsMutable()[Entry.UnitIndex].Velocity = FVector::ZeroVector;
			Store.GetPathsMutable()[Entry.UnitIndex].Reset();
			StallTimers[k] = 0.f;
			SettledScratch.Add(Entry.UnitIndex);
			UE_LOG(LogMilSimMovement, Verbose, TEXT("Folger %s: Platz nicht erreichbar, gilt als eingenommen (%.0f cm entfernt)"),
				*Store.GetIdentities()[Entry.UnitIndex].Id.ToString(), Distance);
		}
	}
}

const UMilFormationDefinition* UMilFormationSubsystem::FindDefinition(const FGameplayTag& FormationTag) const
{
	const TObjectPtr<const UMilFormationDefinition>* Found = Definitions.Find(FormationTag);
	return Found ? Found->Get() : nullptr;
}

const UMilFormationDefinition* UMilFormationSubsystem::GetHotkeyFormation(int32 Index) const
{
	return HotkeyFormations.IsValidIndex(Index) ? HotkeyFormations[Index].Get() : nullptr;
}

void UMilFormationSubsystem::SetDetached(TConstArrayView<FMilUnitId> Units, bool bDetached)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (const FMilUnitId Unit : Units)
	{
		if (FMilUnitFormationSlot* Slot = Store.FindFormationSlotMutable(Unit))
		{
			if (Slot->bDetached != bDetached)
			{
				Slot->bDetached = bDetached;
				MarkRootDirtyNow(OrganizationSubsystem->GetModel().GetOrgOfUnit(Unit));
			}
		}
	}
}

FMilOrgId UMilFormationSubsystem::FindTopRoot(FMilOrgId Org) const
{
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	for (int32 Guard = 0; Guard < 64 && Org.IsValid(); ++Guard)
	{
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node)
		{
			return FMilOrgId();
		}
		if (!Node->Parent.IsValid())
		{
			break;
		}
		Org = Node->Parent;
	}
	return Org;
}

void UMilFormationSubsystem::MarkRootDirtyNow(FMilOrgId Org)
{
	const FMilOrgId Root = FindTopRoot(Org);
	if (Root.IsValid())
	{
		ImmediateDirtyRoots.Add(Root);
	}
	else
	{
		bDirty = true;
	}
}

void UMilFormationSubsystem::MarkRootDirtyForUnit(FMilUnitId Unit)
{
	bCasualtyDirty = true;
	const FMilOrgId Org = FindTopRoot(OrganizationSubsystem->GetModel().GetOrgOfUnit(Unit));
	if (Org.IsValid())
	{
		CasualtyDirtyRoots.Add(Org);
	}
	else
	{
		bAllRootsDirty = true;
	}
}

void UMilFormationSubsystem::RebuildIfDirty()
{
	// Ausfaelle werden gebuendelt (hoechstens alle CasualtyRebuildInterval Schritte) und nur fuer die betroffenen obersten
	// Verbaende neu berechnet (P5-M0); Befehle/Hierarchie sofort und vollstaendig
	if (bDirty)
	{
		bDirty = false;
		bCasualtyDirty = false;
		bAllRootsDirty = false;
		CasualtyDirtyRoots.Reset();
		ImmediateDirtyRoots.Reset();
		CasualtyDeferSteps = 0;
		RebuildAssignments({});
		return;
	}
	const bool bCasualtyDue = bCasualtyDirty && ++CasualtyDeferSteps >= CasualtyRebuildInterval;
	if (ImmediateDirtyRoots.IsEmpty() && !bCasualtyDue)
	{
		return;
	}
	if (bCasualtyDue || bCasualtyDirty)
	{
		// Faellige bzw. schon gemeldete Ausfaelle gleich mit erledigen
		CasualtyDirtyRoots.Append(ImmediateDirtyRoots);
	}
	else
	{
		CasualtyDirtyRoots = ImmediateDirtyRoots;
	}
	ImmediateDirtyRoots.Reset();
	bCasualtyDirty = false;
	CasualtyDeferSteps = 0;
	TArray<FMilOrgId> Roots;
	if (!bAllRootsDirty)
	{
		// Reihenfolge wie im Modell (reproduzierbar)
		for (const FMilOrgId Root : OrganizationSubsystem->GetModel().GetRootOrgs())
		{
			if (CasualtyDirtyRoots.Contains(Root))
			{
				Roots.Add(Root);
			}
		}
	}
	const bool bAll = bAllRootsDirty || Roots.IsEmpty();
	bAllRootsDirty = false;
	CasualtyDirtyRoots.Reset();
	RebuildAssignments(bAll ? TConstArrayView<FMilOrgId>() : TConstArrayView<FMilOrgId>(Roots));
}

void UMilFormationSubsystem::RebuildAssignments(TConstArrayView<FMilOrgId> TopRoots)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const bool bPartial = !TopRoots.IsEmpty();
	const auto Params = [this](FMilOrgId Org) { return GetParamsForOrg(Org); };
	const auto IsAvailable = [&Store](FMilUnitId Unit)
	{
		const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
		return Slot && !Slot->bDetached && Store.CanAct(Unit);
	};
	const auto Pose = [&Store](FMilUnitId Unit, FVector2D& OutLocation, float& OutYaw)
	{
		const FMilUnitTransform* Transform = Store.FindTransform(Unit);
		if (!Transform)
		{
			return false;
		}
		OutLocation = FVector2D(Transform->Location);
		OutYaw = Transform->Yaw;
		return true;
	};
	TArray<MilSim::Formation::FFollowAssignment> Assignments;
	if (!bPartial)
	{
		StationaryRoots.Reset(); // werden beim Berechnen der Parameter neu gesammelt
	}
	if (bPartial)
	{
		MilSim::Formation::BuildFollowAssignmentsForRoots(Model, Params, IsAvailable, Pose, TopRoots, Assignments);
	}
	else
	{
		MilSim::Formation::BuildFollowAssignments(Model, Params, IsAvailable, Pose, Assignments);
	}

	// Betroffene Einheiten: alle (voll) bzw. die der neu berechneten Teilbaeume
	TArray<uint8> Affected;
	Affected.Init(bPartial ? 0 : 1, Store.Num());
	if (bPartial)
	{
		TArray<FMilUnitId> Units;
		for (const FMilOrgId Root : TopRoots)
		{
			Model.CollectUnitsRecursive(Root, Units);
		}
		for (const FMilUnitId Unit : Units)
		{
			const int32 Index = Store.IndexOf(Unit);
			if (Affected.IsValidIndex(Index))
			{
				Affected[Index] = 1;
			}
		}
	}

	// Plaetze der betroffenen Einheiten zuruecksetzen (Abkopplung bleibt erhalten), laufende Formations-Umwege verwerfen
	TArrayView<FMilUnitFormationSlot> Slots = Store.GetFormationSlotsMutable();
	TArrayView<FMilUnitPath> Paths = Store.GetPathsMutable();
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (!Affected[i])
		{
			continue;
		}
		Slots[i].Anchor = FMilUnitId();
		Slots[i].Offset = FVector2D::ZeroVector;
		if (Paths[i].bFormationRoute)
		{
			Paths[i].Reset();
		}
	}

	// Unveraenderte Eintraege samt Zustand behalten (Reihenfolge bleibt), danach die neuen anhaengen
	int32 Kept = 0;
	if (bPartial)
	{
		for (int32 k = 0; k < FollowEntries.Num(); ++k)
		{
			if (Affected.IsValidIndex(FollowEntries[k].UnitIndex) && Affected[FollowEntries[k].UnitIndex])
			{
				continue;
			}
			FollowEntries[Kept] = FollowEntries[k];
			SlotCorrections[Kept] = SlotCorrections[k];
			NeedsRoute[Kept] = NeedsRoute[k];
			StallTimers[Kept] = StallTimers[k];
			ChainRootIndex[Kept] = ChainRootIndex[k];
			StallBestDistance[Kept] = StallBestDistance[k];
			LastValidated[Kept] = LastValidated[k];
			RouteCheckTimers[Kept] = RouteCheckTimers[k];
			++Kept;
		}
	}
	FollowEntries.SetNum(Kept);
	for (const MilSim::Formation::FFollowAssignment& Assignment : Assignments)
	{
		FMilUnitFormationSlot* Slot = Store.FindFormationSlotMutable(Assignment.Unit);
		Slot->Anchor = Assignment.Anchor;
		Slot->Offset = Assignment.Offset;
		if (Assignment.Anchor.IsValid())
		{
			// Formationstreue aus dem taktischen Profil (UT-M7): wie genau der Soldat seinen Platz haelt.
			// Die Zuordnung aendert sich selten, deshalb hier und nicht in jedem Schritt.
			float Tolerance = 0.f;
			if (const UMilTacticalProfile* Profile = OrganizationSubsystem->GetProfileOfUnit(Assignment.Unit))
			{
				Tolerance = MilSim::Tactical::FormationTolerance(Profile->FormationDiscipline);
			}
			FollowEntries.Add({ Store.IndexOf(Assignment.Unit), Store.IndexOf(Assignment.Anchor),
				Assignment.Offset, Assignment.FacingOffset, Tolerance });
		}
	}
	const int32 Num = FollowEntries.Num();
	SlotCorrections.SetNum(Num);
	NeedsRoute.SetNum(Num);
	StallTimers.SetNum(Num);
	ChainRootIndex.SetNum(Num);
	StallBestDistance.SetNum(Num);
	LastValidated.SetNum(Num);
	RouteCheckTimers.SetNum(Num);
	{
		// Oberster Anker je Kette fuer die neuen Eintraege (Ketten liegen vollstaendig in einem Teilbaum)
		TMap<int32, int32> AnchorOfUnit;
		for (int32 k = Kept; k < Num; ++k)
		{
			AnchorOfUnit.Add(FollowEntries[k].UnitIndex, FollowEntries[k].AnchorIndex);
		}
		for (int32 k = Kept; k < Num; ++k)
		{
			int32 Root = FollowEntries[k].AnchorIndex;
			for (int32 Guard = 0; Guard < 64; ++Guard)
			{
				const int32* Next = AnchorOfUnit.Find(Root);
				if (!Next)
				{
					break;
				}
				Root = *Next;
			}
			ChainRootIndex[k] = Root;
		}
	}
	for (int32 k = Kept; k < Num; ++k)
	{
		SlotCorrections[k] = FVector::ZeroVector;
		NeedsRoute[k] = 0;
		StallTimers[k] = 0.f;
		StallBestDistance[k] = TNumericLimits<float>::Max();
		LastValidated[k] = Store.GetTransforms()[FollowEntries[k].UnitIndex].Location;
		RouteCheckTimers[k] = (k % 10) * (RouteCheckInterval / 10.f); // Pruefungen staffeln
	}
	++AssignmentRevision;
	UE_LOG(LogMilSimMovement, Verbose, TEXT("Formationen neu berechnet: %d Folger (%s)"), FollowEntries.Num(),
		bPartial ? *FString::Printf(TEXT("%d Verbaende"), TopRoots.Num()) : TEXT("alle"));
}

void UMilFormationSubsystem::SimulateFollowStep(float StepSeconds, TConstArrayView<uint8> InFrozen)
{
	CurrentFrozen = InFrozen;
	UpdateContactSpread();
	if (SimLODSubsystem->GetStepIndex() % StationaryCheckInterval == 0)
	{
		UpdateStationaryForms();
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	{
		MILSIM_PROFILE_SCOPE(MilSim::Profiling::Get(GetWorld()), FollowTrails);
		UpdateTrails(); // Kurvenlaufen (K-M1): vor den Platzpruefungen und dem Folgeschritt
		UpdateDefiles(StepSeconds); // FK-3: Engstellen auf der Spur des Fuehrers
	}
	{
		MILSIM_PROFILE_SCOPE(MilSim::Profiling::Get(GetWorld()), FollowRouting);
		UpdateFollowerRouting(StepSeconds);
	}

	// Gestaffelte Pruefung: Folger mit Medium/Low werden nicht jeden Schritt geprueft; die Abstandshaltung ueberlaesst
	// ihnen die Pruefung (Maske je Einheitenindex)
	DeferredValidationMask.Init(0, Store.Num());
	for (const MilSim::Movement::FFollowEntry& Entry : FollowEntries)
	{
		DeferredValidationMask[Entry.UnitIndex] = SimLODSubsystem->GetLevel(Entry.UnitIndex) != EMilSimLOD::High ? 1 : 0;
	}

	PositionsBeforeFollow.SetNumUninitialized(FollowEntries.Num());
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		PositionsBeforeFollow[k] = Store.GetTransforms()[FollowEntries[k].UnitIndex].Location;
	}

	SettledScratch.Reset();
	// Grundlast 2: aus dem Bewegungsschritt uebernehmen (Haltung aendert sich dazwischen nicht), sonst selbst rechnen
	UMilMovementSubsystem* Movement = GetWorld() ? GetWorld()->GetSubsystem<UMilMovementSubsystem>() : nullptr;
	if (!Movement || !Movement->ConsumePostureMoraleFactors(SpeedFactorScratch) || SpeedFactorScratch.Num() != Store.Num())
	{
		MilSim::Posture::ComputeSpeedFactors(Store.GetPostures(), Store.GetStats(), SpeedFactorScratch);
		for (int32 i = 0; i < SpeedFactorScratch.Num(); ++i)
		{
			SpeedFactorScratch[i] *= MilSim::Morale::SpeedMultiplier(Store.GetMorale()[i], Store.GetStats()[i].Morale); // Unterdrueckung (P4-M6)
		}
	}
	// Starr mitgefuehrte Einheiten (aggregierte Verbaende) folgen nicht einzeln
	const TConstArrayView<uint8> Frozen = CurrentFrozen;
	bool bAnyFrozen = false;
	for (const MilSim::Movement::FFollowEntry& Entry : FollowEntries)
	{
		bAnyFrozen |= Frozen.IsValidIndex(Entry.UnitIndex) && Frozen[Entry.UnitIndex];
	}
	if (bAnyFrozen)
	{
		ActiveEntriesScratch.Reset();
		ActiveCorrectionsScratch.Reset();
		for (int32 k = 0; k < FollowEntries.Num(); ++k)
		{
			if (!(Frozen.IsValidIndex(FollowEntries[k].UnitIndex) && Frozen[FollowEntries[k].UnitIndex]))
			{
				ActiveEntriesScratch.Add(FollowEntries[k]);
				ActiveCorrectionsScratch.Add(SlotCorrections[k]);
			}
		}
	}
	struct FTrailSlots final : MilSim::Movement::ISlotProvider
	{
		const UMilFormationSubsystem* Owner = nullptr;
		virtual FVector SlotOf(const MilSim::Movement::FFollowEntry& Entry, const FMilUnitTransform& Anchor, bool bAnchorMoving) const override
		{
			const FVector Slot = Owner->SlotFor(Entry, Anchor, bAnchorMoving);
			if (Owner->CachedSlotOfIndex.IsValidIndex(Entry.UnitIndex))
			{
				Owner->CachedSlotOfIndex[Entry.UnitIndex] = Slot;
				Owner->CachedSlotValid[Entry.UnitIndex] = 1;
			}
			return Slot;
		}
	} TrailSlots;
	TrailSlots.Owner = this;
	// Leistung: eigene Platzberechnung nur, wenn ein Verband marschiert oder eine Engstelle quert (sonst starre Formel
	// im Folgeschritt wie bisher)
	const bool bAnyMarching = !TrailPointers.IsEmpty() || !Defiles.IsEmpty();
	if (bAnyMarching)
	{
		CachedSlotOfIndex.SetNumUninitialized(Store.Num());
		CachedSlotValid.Init(0, Store.Num());
	}
	else
	{
		CachedSlotValid.Reset();
	}
	FollowRemaining.Init(-1.f, Store.Num());
	MilSim::Movement::FollowStep(Store.GetTransformsMutable(), Store.GetMovementsMutable(), Store.GetOrderStatesMutable(),
		Store.GetPaths(), Store.GetStats(), bAnyFrozen ? ActiveEntriesScratch : FollowEntries, StepSeconds, MilSim::Movement::FFollowParams(), SettledScratch,
		SpeedFactorScratch, bAnyFrozen ? ActiveCorrectionsScratch : SlotCorrections, bAnyMarching ? &TrailSlots : nullptr, FollowRemaining);
	{
		MILSIM_PROFILE_SCOPE(MilSim::Profiling::Get(GetWorld()), FollowValidate);
		ValidateFollowerSteps();
	}
	UpdateStalls(StepSeconds);

	if (!SettledScratch.IsEmpty())
	{
		TArray<FMilUnitId, TInlineAllocator<32>> Settled;
		for (const int32 Index : SettledScratch)
		{
			Settled.Add(Store.GetIdentities()[Index].Id);
		}
		for (const FMilUnitId Unit : Settled)
		{
			OnUnitFormationSettled.Broadcast(Unit);
		}
	}
}

FVector2D UMilFormationSubsystem::EstimateDeploymentFootprint(const UMilOrgTemplate& Template, float SpacingScale) const
{
	using namespace MilSim::Formation;
	// Formation wie beim Aufstellen (siehe MilSim::Scenario::ApplyDeploymentFormations): unterste Gliederungsebene
	// hintereinander, darueber nebeneinander, ohne Unterverband die Standardform der Ebene
	const UMilEchelonDefinition* Echelon = OrganizationSubsystem ? OrganizationSubsystem->FindEchelonDefinition(Template.Echelon) : nullptr;
	bool bLowestGrouping = !Template.Children.IsEmpty();
	for (const FMilOrgTemplateChild& Child : Template.Children)
	{
		bLowestGrouping &= !Child.Template || Child.Template->Children.IsEmpty();
	}
	const FGameplayTag Tag = !Template.Children.IsEmpty()
		? FGameplayTag::RequestGameplayTag(bLowestGrouping ? TEXT("MilSim.Formation.ColumnOfUnits") : TEXT("MilSim.Formation.LineOfUnits"), false)
		: (Echelon ? Echelon->DefaultFormation : GetDefault<UMilSimSettings>()->DefaultFormation);
	const UMilFormationDefinition* Definition = FindDefinition(Tag);
	FMilFormationParams Params = Definition ? Definition->Params : FMilFormationParams();
	Params.Spacing *= SpacingScale;
	Params.DepthSpacing *= SpacingScale;

	TArray<FExtent> Extents;
	for (const FMilOrgTemplateUnitSlot& Slot : Template.Units)
	{
		Extents.AddDefaulted(FMath::Max(1, Slot.Count)); // eigene Soldaten sind Punkte
	}
	const int32 FirstSubunit = Extents.Num();
	TArray<FGameplayTag> Branches;
	for (const FMilOrgTemplateChild& Child : Template.Children)
	{
		if (!Child.Template)
		{
			continue;
		}
		const FVector2D Sub = EstimateDeploymentFootprint(*Child.Template, SpacingScale);
		FExtent ChildExtent;
		ChildExtent.MinX = -0.5f * Sub.X;
		ChildExtent.MaxX = 0.5f * Sub.X;
		ChildExtent.MinY = -0.5f * Sub.Y;
		ChildExtent.MaxY = 0.5f * Sub.Y;
		for (int32 n = 0; n < FMath::Max(1, Child.Count); ++n)
		{
			Extents.Add(ChildExtent);
			Branches.Add(Child.Template->Branch);
		}
	}
	if (Extents.IsEmpty())
	{
		return FVector2D::ZeroVector;
	}
	// Dieselbe Aufstellung wie SnapOrgToFormation, damit der geschaetzte Platz zur wirklichen Aufstellung passt:
	// geordnete Reihe und - je nach Ebene - zwei Linien. Ohne eigene Soldaten ist der erste Unterverband das
	// Fuehrungselement (dort steht der Fuehrer): er zaehlt nicht mit und steht hinten.
	TArray<bool> Rear;
	Params.bOrderedSubunits = SpacingScale < 1.f && !Branches.IsEmpty();
	const FMilSubunitLineRule* Rule = GetDefault<UMilSimSettings>()->DeploymentLineRules.FindByPredicate(
		[&Template](const FMilSubunitLineRule& R) { return R.Echelon == Template.Echelon; });
	if (Params.bOrderedSubunits && Rule)
	{
		const bool bLeaderIsSubunit = FirstSubunit == 0;
		TArray<bool> SubRear;
		SelectRearSubunits(*Rule, TConstArrayView<FGameplayTag>(Branches).RightChop(bLeaderIsSubunit ? 1 : 0),
			GetDefault<UMilSimSettings>()->CombatBranches, SubRear);
		Rear.SetNumZeroed(Extents.Num());
		if (bLeaderIsSubunit)
		{
			Rear[0] = true;
		}
		for (int32 k = 0; k < SubRear.Num(); ++k)
		{
			Rear[FirstSubunit + (bLeaderIsSubunit ? 1 : 0) + k] = SubRear[k];
		}
	}
	TArray<FVector2D> Offsets;
	LayoutElements(Params, Extents, Offsets, nullptr, Params.bOrderedSubunits ? FirstSubunit : INDEX_NONE, Rear);
	FExtent Total;
	for (int32 k = 0; k < Extents.Num(); ++k)
	{
		Total.Include(Extents[k], Offsets[k]);
	}
	// Fahrzeuge stehen im Umkreis um den Verband (SpawnFromTemplate), dafuer ein Rand
	const float Margin = Template.Vehicles.IsEmpty() ? 0.f : 500.f;
	return FVector2D(Total.MaxX - Total.MinX + 2.f * Margin, Total.MaxY - Total.MinY + 2.f * Margin);
}

void UMilFormationSubsystem::SnapOrgToFormation(FMilOrgId Org, const FTransform& Origin, float SpacingScale)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const MilSim::Formation::FOrgFormation Formation = MilSim::Formation::ComputeOrgFormation(OrganizationSubsystem->GetModel(), Org,
		[this, SpacingScale, &Store](FMilOrgId InOrg)
		{
			FMilFormationParams Params = GetParamsForOrg(InOrg);
			Params.Spacing *= SpacingScale;
			Params.DepthSpacing *= SpacingScale;
			// Bereitstellung statt Gefechtsbreite: Im Aufstellungsraum steht der Verband gesammelt, nicht auf
			// seiner Angriffs- oder Verteidigungsbreite - ein Zug braucht im Angriff 250 m, ein Aufstellungsraum
			// ist oft nur 140 m breit. Die Gefechtsbreite greift, sobald der Verband seinen Auftrag ausfuehrt.
			Params.TargetWidth = 0.f;
			// Beim Aufstellen stehen die Unterverbaende in ihrer Reihenfolge nebeneinander (Spieltest 2026-10-25)
			// ... und je nach Ebene in zwei Linien (Vorgabe 2026-11-09): Regel aus den Einstellungen; sie ersetzt
			// die zweite Linie der Gefechtsgliederung (K8-2). Ohne Aufstellung bleibt diese (Params.bOrderedSubunits).
			if (SpacingScale < 1.f)
			{
				Params.bOrderedSubunits = true;
				Params.RearSubunits.Reset();
				Params.bLeaderSubunitRear = false;
			}
			if (SpacingScale < 1.f)
			{
				const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
				const FMilOrgNode* Node = Model.FindOrg(InOrg);
				const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
				const FMilSubunitLineRule* Rule = Node ? Settings->DeploymentLineRules.FindByPredicate(
					[Node](const FMilSubunitLineRule& R) { return R.Echelon == Node->Echelon; }) : nullptr;
				if (Rule)
				{
					MilSim::Formation::ComputeRearSubunits(Model, InOrg, *Rule, Settings->CombatBranches,
						[&Store](FMilUnitId Unit) { return Store.CanAct(Unit); }, Params.RearSubunits);
					Params.bLeaderSubunitRear = true;
				}
			}
			return Params;
		},
		[&Store](FMilUnitId Unit) { return Store.CanAct(Unit); });
	if (!Formation.Anchor.IsValid())
	{
		return;
	}

	const float Yaw = Origin.Rotator().Yaw;
	const FVector AnchorLocation = Origin.GetLocation() - MilSim::Formation::RotateOffset(Formation.Center, Yaw);
	for (int32 k = 0; k < Formation.UnitOffsets.Num(); ++k)
	{
		const TPair<FMilUnitId, FVector2D>& Pair = Formation.UnitOffsets[k];
		if (FMilUnitTransform* Transform = Store.FindTransformMutable(Pair.Key))
		{
			Transform->Location = AnchorLocation + MilSim::Formation::RotateOffset(Pair.Value, Yaw);
			Transform->Yaw = Yaw + (Formation.UnitFacings.IsValidIndex(k) ? Formation.UnitFacings[k] : 0.f);
			Store.FindOrderStateMutable(Pair.Key)->TargetLocation = Transform->Location;
		}
	}
	Store.CapturePreviousTransforms(); // kein Interpolieren vom alten Platz
	bDirty = true;
}

FVector UMilFormationSubsystem::ComputeSlotLocation(int32 EntryIndex) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const MilSim::Movement::FFollowEntry& Entry = FollowEntries[EntryIndex];
	const FMilUnitTransform& Anchor = Store.GetTransforms()[Entry.AnchorIndex];
	// Auf dem Marsch: Platz aus dem letzten Folgeschritt (Spur-Abfragen nur einmal je Schritt)
	const bool bMarching = MarchingOfIndex.IsValidIndex(Entry.AnchorIndex) && MarchingOfIndex[Entry.AnchorIndex];
	if (bMarching && CachedSlotValid.IsValidIndex(Entry.UnitIndex) && CachedSlotValid[Entry.UnitIndex])
	{
		FVector Cached = CachedSlotOfIndex[Entry.UnitIndex];
		Cached.Z = Anchor.Location.Z;
		return Cached;
	}
	FVector Slot = SlotFor(Entry, Anchor, IsAnchorMoving(Entry.AnchorIndex));
	Slot.Z = Anchor.Location.Z;
	return Slot;
}

bool UMilFormationSubsystem::IsAnchorMoving(int32 AnchorIndex) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	return Store.GetPaths().IsValidIndex(AnchorIndex)
		&& (Store.GetPaths()[AnchorIndex].HasRemainingWaypoints() || Store.GetOrderStates()[AnchorIndex].State == MilSimTags::UnitState_Moving);
}

FVector UMilFormationSubsystem::SlotFor(const MilSim::Movement::FFollowEntry& Entry, const FMilUnitTransform& Anchor, bool bAnchorMoving) const
{
	// FK-3: Engstelle - Platz in der Reihe auf der Spur des Fuehrers, auch wenn er schon steht
	if (DefileQueueOfIndex.IsValidIndex(Entry.UnitIndex) && DefileQueueOfIndex[Entry.UnitIndex] != INDEX_NONE)
	{
		const int32 D = DefileOfIndex[Entry.UnitIndex];
		const int32 RootIndex = DefileRootIndex.IsValidIndex(D) ? DefileRootIndex[D] : INDEX_NONE;
		if (TrailOfUnit.IsValidIndex(RootIndex) && TrailOfUnit[RootIndex].Owner == Defiles[D].Root && !TrailOfUnit[RootIndex].Trail.IsEmpty())
		{
			const FVector2D Offset = MilSim::Formation::DefileOffset(Defiles[D].Plan, DefileQueueOfIndex[Entry.UnitIndex]);
			const FVector OnTrail = MilSim::Formation::TrailSlot(TrailOfUnit[RootIndex].Trail, UnitSubsystem->GetStore().GetTransforms()[RootIndex].Location, Offset);
			return MilSim::Formation::FunnelToDefile(Defiles[D].Defile, OnTrail, static_cast<float>(Offset.Y));
		}
	}
	// In Bewegung: Platz auf der Spur des Ankers (Nachfolgerprinzip, K-M1); im Stand: starre Aufstellung zur Ankerblickrichtung
	// Nur auf dem Marsch (oberster Anker laeuft einen Pfad); Umgliedern und Einschwenken nach der Ankunft: starre Aufstellung
	const int32 Trail = TrailOfIndex.IsValidIndex(Entry.AnchorIndex) ? TrailOfIndex[Entry.AnchorIndex] : INDEX_NONE;
	const bool bMarching = MarchingOfIndex.IsValidIndex(Entry.AnchorIndex) && MarchingOfIndex[Entry.AnchorIndex];
	if (bAnchorMoving && bMarching && TrailPointers.IsValidIndex(Trail) && !TrailPointers[Trail]->IsEmpty())
	{
		const MilSim::Formation::FTrail& AnchorTrail = *TrailPointers[Trail];
		if (AnchorTrail.bStraight)
		{
			return Anchor.Location + MilSim::Formation::RotateOffset(Entry.Offset, AnchorTrail.HeadingYaw); // gerade Spur: einfache Formel
		}
		return MilSim::Formation::TrailSlot(AnchorTrail, Anchor.Location, Entry.Offset);
	}
	// Ausserhalb des Marsches: starre Aufstellung zur Blickrichtung des Ankers. Hat der Anker eine befohlene
	// Blickrichtung (S4-4), gilt schon sie - er dreht sich erst noch dorthin, und die Folger sollen nicht
	// zweimal laufen: einmal in die Aufstellung seiner Ankunftsrichtung und dann noch einmal mit ihm herum.
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const float Yaw = Store.GetOrderStates().IsValidIndex(Entry.AnchorIndex) && Store.GetOrderStates()[Entry.AnchorIndex].bHasTargetYaw
		? Store.GetOrderStates()[Entry.AnchorIndex].TargetYaw : Anchor.Yaw;
	return Anchor.Location + MilSim::Formation::RotateOffset(Entry.Offset, Yaw);
}

void UMilFormationSubsystem::UpdateTrails()
{
	// Spur je Anker, nur auf dem Marsch (oberster Anker laeuft einen Pfad): beim Losgehen entlang der Marschrichtung vorbelegt,
	// dann fortgeschrieben. Leistung: Feld je Einheitenindex statt Hash, Geradheit gestaffelt jeden vierten Schritt.
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 Num = Store.Num();
	TrailOfIndex.Init(INDEX_NONE, Num);
	MarchingOfIndex.Init(0, Num);
	TrailPointers.Reset();
	if (TrailOfUnit.Num() != Num)
	{
		TrailOfUnit.SetNum(Num);
	}
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		const MilSim::Movement::FFollowEntry& Entry = FollowEntries[k];
		const int32 A = Entry.AnchorIndex;
		if (!Store.GetIdentities().IsValidIndex(A) || TrailOfIndex[A] != INDEX_NONE)
		{
			continue;
		}
		TrailOfIndex[A] = -2; // besucht
		FTrailState& State = TrailOfUnit[A];
		const FMilUnitId Anchor = Store.GetIdentities()[A].Id;
		if (State.Owner != Anchor)
		{
			State = FTrailState();
			State.Owner = Anchor;
		}
		const int32 Root = ChainRootIndex.IsValidIndex(k) ? ChainRootIndex[k] : A;
		const bool bMarching = Store.GetPaths().IsValidIndex(Root) && Store.GetPaths()[Root].HasRemainingWaypoints();
		if (!bMarching)
		{
			State.bWasMoving = false;
			continue;
		}
		MarchingOfIndex[A] = 1;
		const FMilUnitTransform& Transform = Store.GetTransforms()[A];
		const bool bMoving = IsAnchorMoving(A);
		if (bMoving && (!State.bWasMoving || State.Trail.IsEmpty()))
		{
			// Beim Losgehen richtet sich die Formation auf die Marschrichtung aus (erste Pfadrichtung des obersten Ankers);
			// danach folgt sie in Kurven der Spur
			float SeedYaw = Transform.Yaw;
			const FMilUnitPath& RootPath = Store.GetPaths()[Root];
			if (RootPath.Waypoints.IsValidIndex(RootPath.NextWaypoint))
			{
				const FVector ToWaypoint = RootPath.Waypoints[RootPath.NextWaypoint] - Store.GetTransforms()[Root].Location;
				if (ToWaypoint.SizeSquared2D() > FMath::Square(100.f))
				{
					SeedYaw = ToWaypoint.Rotation().Yaw;
				}
			}
			State.Trail.Reset(Transform.Location, SeedYaw);
			State.Trail.UpdateStraightness(Transform.Location);
		}
		if (bMoving)
		{
			State.Trail.Record(Transform.Location);
		}
		if ((SimLODSubsystem->GetStepIndex() + A) % 4 == 0) // Takt der Simulation (reproduzierbar ab Szenariostart)
		{
			State.Trail.UpdateStraightness(Transform.Location);
		}
		State.bWasMoving = bMoving;
		TrailOfIndex[A] = TrailPointers.Add(&State.Trail);
	}
}

bool UMilFormationSubsystem::FindDefileAhead(int32 RootIndex, int32& OutStructure, MilSim::Formation::FDefile& OutDefile) const
{
	using namespace MilSim::Formation;
	const UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	if (!Engineering || Engineering->GetStructures().IsEmpty())
	{
		return false;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilUnitPath& Path = Store.GetPaths()[RootIndex];
	FVector From = Store.GetTransforms()[RootIndex].Location;
	if (Engineering->FindCrossingAt(From))
	{
		return false; // schon auf der Querung: zu spaet zum Einreihen
	}
	float Walked = 0.f;
	for (int32 w = Path.NextWaypoint; Path.Waypoints.IsValidIndex(w) && Walked < Defile::LookAhead; ++w)
	{
		const FVector To = Path.Waypoints[w];
		const float Length = static_cast<float>(FVector::Dist2D(From, To));
		if (Length > 1.f)
		{
			const FVector Direction = (To - From).GetSafeNormal2D();
			for (float s = FMath::Min(Defile::SampleStep, Length); Walked + s <= Defile::LookAhead; s += Defile::SampleStep)
			{
				const FVector P = From + (To - From) * (FMath::Min(s, Length) / Length);
				const FMilStructureState* Crossing = Engineering->FindCrossingAt(P);
				if (Crossing && Crossing->Definition && !Crossing->bDestroyed)
				{
					OutStructure = static_cast<int32>(Crossing - Engineering->GetStructures().GetData());
					OutDefile = FDefile::FromCrossing(Crossing->Location, Crossing->Yaw,
						FVector2D(Crossing->Definition->HalfExtent.X, Crossing->Definition->HalfExtent.Y), Direction);
					return true;
				}
				if (s >= Length)
				{
					break;
				}
			}
		}
		Walked += Length;
		From = To;
	}
	return false;
}

static TAutoConsoleVariable<int32> CVarFormationDefile(TEXT("MilSim.Formation.Defile"), 1,
	TEXT("FK-3: Verbaende queren Bruecken und Furten in Reihe (1) oder wie frueher alle zugleich (0, Gegenprobe)"));

void UMilFormationSubsystem::UpdateDefiles(float StepSeconds)
{
	using namespace MilSim::Formation;
	if (CVarFormationDefile.GetValueOnGameThread() == 0)
	{
		Defiles.Reset();
		DefileOfIndex.Reset();
		DefileQueueOfIndex.Reset();
		DefileRootIndex.Reset();
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 Num = Store.Num();
	const int64 Step = SimLODSubsystem->GetStepIndex();
	const float StepLength = FMath::Max(StepSeconds, 0.001f);

	// 1) Laufende Engstellen beenden: alle hinueber, Fuehrer kehrt um oder fehlt, Hoechstdauer
	for (int32 d = Defiles.Num() - 1; d >= 0; --d)
	{
		const FDefileState& D = Defiles[d];
		const int32 RootIndex = Store.IndexOf(D.Root);
		const TCHAR* Reason = nullptr;
		if (RootIndex == INDEX_NONE || !Store.CanAct(D.Root))
		{
			Reason = TEXT("Fuehrer fehlt");
		}
		else if (Step - D.StartStep > D.TimeoutSteps)
		{
			Reason = TEXT("Hoechstdauer");
		}
		else if (D.Defile.DistanceBeforeEntry(Store.GetTransforms()[RootIndex].Location) > 2.f * Defile::LookAhead)
		{
			Reason = TEXT("Fuehrer kehrt um");
		}
		else
		{
			bool bAllPassed = true;
			for (const FMilUnitId Unit : D.Queue)
			{
				const int32 Index = Store.IndexOf(Unit);
				if (Index != INDEX_NONE && Store.CanAct(Unit) && !D.Defile.HasPassed(Store.GetTransforms()[Index].Location))
				{
					bAllPassed = false;
					break;
				}
			}
			Reason = bAllPassed ? TEXT("alle hinueber") : nullptr;
		}
		if (Reason)
		{
			UE_LOG(LogMilSimMovement, Verbose, TEXT("Engstelle %d: Verband von %s entfaltet sich wieder (%s, %.1f s)"), D.Structure,
				*D.Root.ToString(), Reason, (Step - D.StartStep) * StepLength);
			RecentDefiles.Add(D.Root, TPair<int32, int64>(D.Structure, Step));
			Defiles.RemoveAt(d);
		}
	}

	// 2) Neue Engstellen auf dem Weg der Fuehrer (gestaffelt; nur Fuehrer mit mindestens zwei Folgern)
	if (Step % DefileCheckInterval == 0 && !FollowEntries.IsEmpty())
	{
		const int64 RestartSteps = FMath::CeilToInt64(Defile::RestartSeconds / StepLength);
		for (auto It = RecentDefiles.CreateIterator(); It; ++It)
		{
			if (Step - It->Value.Value > RestartSteps)
			{
				It.RemoveCurrent();
			}
		}
		TArray<int32> FollowerCount;
		FollowerCount.Init(0, Num);
		for (int32 k = 0; k < FollowEntries.Num(); ++k)
		{
			if (FollowerCount.IsValidIndex(ChainRootIndex[k]))
			{
				++FollowerCount[ChainRootIndex[k]];
			}
		}
		TArray<int32, TInlineAllocator<8>> NewRoots;
		for (int32 r = 0; r < Num; ++r)
		{
			if (FollowerCount[r] < 2)
			{
				continue;
			}
			const FMilUnitPath& Path = Store.GetPaths()[r];
			if (!Path.HasRemainingWaypoints() || Path.bFormationRoute)
			{
				continue;
			}
			const FMilUnitId Root = Store.GetIdentities()[r].Id;
			if (Defiles.ContainsByPredicate([Root](const FDefileState& D) { return D.Root == Root; }))
			{
				continue;
			}
			FDefileState State;
			if (!FindDefileAhead(r, State.Structure, State.Defile))
			{
				continue;
			}
			if (const TPair<int32, int64>* Recent = RecentDefiles.Find(Root); Recent && Recent->Key == State.Structure)
			{
				continue; // eben erst gequert (Hoechstdauer oder Ende auf der Bruecke) - nicht gleich wieder einreihen
			}
			State.Root = Root;
			State.StartStep = Step;
			Defiles.Add(MoveTemp(State));
			NewRoots.Add(r);
		}
		if (!NewRoots.IsEmpty())
		{
			// Folger je neuem Fuehrer sammeln (eine Runde ueber alle Eintraege), Reihenfolge der Querung planen
			const int32 FirstNew = Defiles.Num() - NewRoots.Num();
			TArray<TArray<int32>> Members;
			Members.SetNum(NewRoots.Num());
			for (int32 k = 0; k < FollowEntries.Num(); ++k)
			{
				const int32 n = NewRoots.Find(ChainRootIndex[k]);
				if (n != INDEX_NONE)
				{
					Members[n].Add(FollowEntries[k].UnitIndex);
				}
			}
			for (int32 n = 0; n < NewRoots.Num(); ++n)
			{
				FDefileState& D = Defiles[FirstNew + n];
				Members[n].Sort(); // reproduzierbar unabhaengig von der Reihenfolge der Eintraege
				TArray<FVector> Positions;
				Positions.Reserve(Members[n].Num());
				for (const int32 Index : Members[n])
				{
					Positions.Add(Store.GetTransforms()[Index].Location);
				}
				D.Plan = PlanDefileCrossing(Positions, D.Defile);
				D.Queue.Reserve(D.Plan.Order.Num());
				for (const int32 Member : D.Plan.Order)
				{
					D.Queue.Add(Store.GetIdentities()[Members[n][Member]].Id);
				}
				D.TimeoutSteps = FMath::CeilToInt64(DefileTimeoutSeconds(D.Plan, D.Defile) / StepLength);
				UE_LOG(LogMilSimMovement, Verbose, TEXT("Engstelle %d (%.0f m breit): Verband von %s geht in %d Reihe(n), %d Folger"),
					D.Structure, D.Defile.Width / 100.f, *D.Root.ToString(), D.Plan.Files, D.Queue.Num());
			}
		}
	}

	// 3) Zuordnung je Einheitenindex fuer diesen Schritt
	DefileRootIndex.Reset();
	if (Defiles.IsEmpty())
	{
		DefileOfIndex.Reset();
		DefileQueueOfIndex.Reset();
		return;
	}
	DefileOfIndex.Init(INDEX_NONE, Num);
	DefileQueueOfIndex.Init(INDEX_NONE, Num);
	for (int32 d = 0; d < Defiles.Num(); ++d)
	{
		const int32 RootIndex = Store.IndexOf(Defiles[d].Root);
		DefileRootIndex.Add(RootIndex);
		if (RootIndex != INDEX_NONE)
		{
			DefileOfIndex[RootIndex] = d;
		}
		for (int32 q = 0; q < Defiles[d].Queue.Num(); ++q)
		{
			const int32 Index = Store.IndexOf(Defiles[d].Queue[q]);
			if (Index != INDEX_NONE)
			{
				DefileOfIndex[Index] = d;
				DefileQueueOfIndex[Index] = q;
			}
		}
	}
}

bool UMilFormationSubsystem::IsUnitInDefile(FMilUnitId Unit) const
{
	const int32 Index = UnitSubsystem->GetStore().IndexOf(Unit);
	return DefileOfIndex.IsValidIndex(Index) && DefileOfIndex[Index] != INDEX_NONE;
}

namespace
{
	bool IsOnIntactCrossing(const UMilEngineeringSubsystem& Engineering, const FVector& Location)
	{
		const FMilStructureState* Crossing = Engineering.FindCrossingAt(Location);
		return Crossing && Crossing->Definition && !Crossing->bDestroyed;
	}
}

void UMilFormationSubsystem::UpdateFollowerRouting(float StepSeconds)
{
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation)
	{
		return; // ohne Navigation: reine Formationsfolge
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	int32 RouteBudget = MaxRouteRequestsPerStep;
	int32 NumProjections = 0, NumRaycasts = 0;
	const UMilEngineeringSubsystem* Engineering = Defiles.IsEmpty() ? nullptr : GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();

	const TConstArrayView<uint8> Frozen = CurrentFrozen;
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		const int32 Unit = FollowEntries[k].UnitIndex;
		if (Frozen.IsValidIndex(Unit) && Frozen[Unit])
		{
			continue;
		}
		// Gestaffelte Pruefung: Platz auf das Navmesh verschieben, Umweg noch noetig? Platz nur berechnen, wenn er gebraucht wird (L-M3)
		RouteCheckTimers[k] -= StepSeconds;
		const bool bCheckDue = RouteCheckTimers[k] <= 0.f;
		if (!bCheckDue && !(NeedsRoute[k] && RouteBudget > 0))
		{
			continue;
		}
		FMilUnitPath& Path = Store.GetPathsMutable()[Unit];
		const FVector Location = Store.GetTransforms()[Unit].Location;
		const FVector RawSlot = ComputeSlotLocation(k);
		if (bCheckDue)
		{
			RouteCheckTimers[k] += RouteCheckInterval;
			FNavLocation Projected;
			const bool bDefileSlotOnCrossing = Engineering && DefileQueueOfIndex.IsValidIndex(Unit) && DefileQueueOfIndex[Unit] != INDEX_NONE
				&& IsOnIntactCrossing(*Engineering, RawSlot);
			if (bDefileSlotOnCrossing)
			{
				// FK-3: Platz in der Reihe auf einer Querung liegt schon in der nutzbaren Breite (FunnelToDefile). Das
				// Navmesh auf dem schmalen Deck ist lueckenhaft; die Projektion fand dort oft nichts, und der Rueckfall
				// zog den Platz bis kurz vor den Anker - Folger liefen 9 bis 12 m vor ihren Platz und kehrten auf der
				// Bruecke gegen die Nachfolgenden um (CrossingFormation.Defile, 0,47 m). Darum hier keine Verschiebung.
				SlotCorrections[k] = FVector::ZeroVector;
			}
			else if (ClearanceSubsystem->IsPointClear(RawSlot))
			{
				SlotCorrections[k] = FVector::ZeroVector; // Platz liegt frei auf dem Navmesh (P3-M6: keine Projektion noetig)
			}
			else if (++NumProjections, Navigation->ProjectPointToNavigation(RawSlot, Projected, NavProjectionExtent))
			{
				SlotCorrections[k] = FVector(Projected.Location.X - RawSlot.X, Projected.Location.Y - RawSlot.Y, 0.f);
			}
			else
			{
				// Platz ausserhalb des Navmesh (z. B. jenseits des Kartenrands): vom Anker aus bis kurz vor den Rand
				// zurueckziehen (P4-M3), sonst beim Anker bleiben
				const FVector AnchorLocation = Store.GetTransforms()[FollowEntries[k].AnchorIndex].Location;
				FVector Hit;
				FVector Target = AnchorLocation;
				if (UNavigationSystemV1::NavigationRaycast(GetWorld(), AnchorLocation, FVector(RawSlot.X, RawSlot.Y, AnchorLocation.Z), Hit))
				{
					const FVector Back = (AnchorLocation - Hit).GetSafeNormal2D();
					Target = FVector::Dist2D(Hit, AnchorLocation) > 100.f ? Hit + Back * 100.f : AnchorLocation;
				}
				SlotCorrections[k] = FVector(Target.X - RawSlot.X, Target.Y - RawSlot.Y, 0.f);
			}

			const FVector Slot = RawSlot + SlotCorrections[k];
			if (Path.bFormationRoute && Path.HasRemainingWaypoints())
			{
				FVector Hit;
				const bool bBlocked = !ClearanceSubsystem->IsSegmentClear(Location, Slot)
					&& (++NumRaycasts, UNavigationSystemV1::NavigationRaycast(GetWorld(), Location, Slot, Hit));
				if (!bBlocked)
				{
					Path.Reset(); // direkter Weg wieder frei -> Formationsfolge
				}
				else if (FVector::Dist2D(Path.Waypoints.Last(), Slot) > 400.f)
				{
					NeedsRoute[k] = 1; // Platz hat sich deutlich verschoben -> neuer Umweg
				}
			}
		}

		// Umweg anfordern (Budget je Schritt)
		if (NeedsRoute[k] && RouteBudget > 0)
		{
			--RouteBudget;
			NeedsRoute[k] = 0;
			const FVector Slot = RawSlot + SlotCorrections[k];
			// Kurzer Umweg: Suche begrenzt (unerreichbare Plaetze durchsuchen sonst das ganze Navmesh)
			const double CostLimit = FMath::Max(6000.0, 4.0 * FVector::Dist(Location, Slot));
			if (MilSim::Navigation::FindPath(GetWorld(), Location, Slot, RoutePointsScratch, CostLimit))
			{
				Path.Reset();
				Path.Waypoints = RoutePointsScratch;
				Path.bFormationRoute = true;
				FMilUnitMovement& Movement = Store.GetMovementsMutable()[Unit];
				Movement.DesiredSpeed = Store.GetStats()[Unit].FastMoveSpeed;
				Store.GetOrderStatesMutable()[Unit].State = MilSimTags::UnitState_Moving;
			}
		}
	}

	FMilSimProfiler* Profiler = MilSim::Profiling::Get(GetWorld());
	MILSIM_PROFILE_COUNT(Profiler, NavProjections, NumProjections);
	MILSIM_PROFILE_COUNT(Profiler, NavRaycasts, NumRaycasts);
	MILSIM_PROFILE_COUNT(Profiler, PathQueries, MaxRouteRequestsPerStep - RouteBudget);
}

void UMilFormationSubsystem::ResetValidatedPositions(TConstArrayView<int32> UnitIndices)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		if (UnitIndices.Contains(FollowEntries[k].UnitIndex) && LastValidated.IsValidIndex(k))
		{
			LastValidated[k] = Store.GetTransforms()[FollowEntries[k].UnitIndex].Location;
		}
	}
}

void UMilFormationSubsystem::ValidateFollowerSteps()
{
	if (!FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	if (Engineering && Engineering->GetStructures().IsEmpty())
	{
		Engineering = nullptr;
	}
	int32 NumRaycasts = 0;
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		const int32 Unit = FollowEntries[k].UnitIndex;
		// Simulations-LOD: High prueft jeden Schritt (ab Position vor dem Folgeschritt), Medium/Low nur wenn faellig -
		// dann die gesamte Strecke seit der letzten bestaetigten Position (inkl. Verschiebungen der Abstandshaltung)
		const bool bEveryStep = SimLODSubsystem->GetLevel(Unit) == EMilSimLOD::High;
		if (CurrentFrozen.IsValidIndex(Unit) && CurrentFrozen[Unit])
		{
			continue;
		}
		if (!bEveryStep && !SimLODSubsystem->IsDue(Unit))
		{
			continue;
		}
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[Unit];
		const FVector Before = bEveryStep ? PositionsBeforeFollow[k] : LastValidated[k];
		if (FVector::DistSquared2D(Before, Transform.Location) >= 1.f && !ClearanceSubsystem->IsSegmentClear(Before, Transform.Location))
		{
			// FK-3: Auf einer Querung (Bruecke, Furt) nicht per Navmesh-Strahl pruefen - der trifft am Rand des schmalen
			// Decks oder die Ebene darunter und hielt Soldaten dort dauerhaft fest. Laengs ist das Deck frei, quer wird auf
			// die nutzbare Breite begrenzt - auch auf dem Uebergang zur Rampe (RampMargin hinter den Enden; dort traf der Strahl
			// die Kante zwischen Deck und Gelaende). Weiter draussen gilt wieder der Strahl.
			if (Engineering)
			{
				const FMilStructureState* Crossing = Engineering->FindCrossingAt(Before);
				if (Crossing && Crossing->Definition && !Crossing->bDestroyed)
				{
					const FVector Axis = FRotator(0.f, Crossing->Yaw, 0.f).Vector().GetSafeNormal2D();
					const FVector Side(-Axis.Y, Axis.X, 0.f);
					const FVector Local = Transform.Location - Crossing->Location;
					if (FMath::Abs(FVector::DotProduct(Local, Axis)) <= Crossing->Definition->HalfExtent.X + MilSim::Formation::Defile::RampMargin)
					{
						const float MaxLateral = FMath::Max(Crossing->Definition->HalfExtent.Y - MilSim::Formation::Defile::EdgeMargin, 0.f);
						const float Lateral = static_cast<float>(FVector::DotProduct(Local, Side));
						Transform.Location += Side * (FMath::Clamp(Lateral, -MaxLateral, MaxLateral) - Lateral);
						LastValidated[k] = Transform.Location;
						continue;
					}
				}
			}
			// Schritt ins Hindernis (Navmesh-Strahl blockiert): zuruecksetzen, Umweg anfordern
			FVector Hit;
			++NumRaycasts;
			if (UNavigationSystemV1::NavigationRaycast(GetWorld(), Before, Transform.Location, Hit))
			{
				Transform.Location = Before;
				Store.GetMovementsMutable()[Unit].Velocity = FVector::ZeroVector;
				NeedsRoute[k] = 1;
			}
		}
		LastValidated[k] = Transform.Location;
	}
	MILSIM_PROFILE_COUNT(MilSim::Profiling::Get(GetWorld()), NavRaycasts, NumRaycasts);
}

FString UMilFormationSubsystem::DescribeFollower(FMilUnitId Unit) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 UnitIndex = Store.IndexOf(Unit);
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		if (FollowEntries[k].UnitIndex == UnitIndex)
		{
			return FString::Printf(TEXT("Eintrag %d: Ankerindex %d (Einheit %s), Versatz %s, Korrektur %s, Umweg angefordert %d, Pruefung in %.2f s"),
				k, FollowEntries[k].AnchorIndex, Store.GetIdentities().IsValidIndex(FollowEntries[k].AnchorIndex) ? *Store.GetIdentities()[FollowEntries[k].AnchorIndex].Id.ToString() : TEXT("-"),
				*FollowEntries[k].Offset.ToString(), SlotCorrections.IsValidIndex(k) ? *SlotCorrections[k].ToCompactString() : TEXT("-"),
				NeedsRoute.IsValidIndex(k) ? NeedsRoute[k] : -1, RouteCheckTimers.IsValidIndex(k) ? RouteCheckTimers[k] : -1.f);
		}
	}
	return TEXT("kein Folge-Eintrag");
}
