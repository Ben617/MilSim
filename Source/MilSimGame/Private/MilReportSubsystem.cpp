#include "MilReportSubsystem.h"
#include "Algo/StableSort.h"
#include "Engine/World.h"
#include "MilControlMeasureSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilSupply.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"

bool UMilReportSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilReportSubsystem::AddReport(const FGameplayTag& Faction, const FString& Text, const FVector& Location,
	const EMilReportKind Kind)
{
	FMilReport& Report = Reports.AddDefaulted_GetRef();
	Report.Text = Text;
	Report.Location = Location;
	Report.Time = SimTime;
	Report.Faction = Faction;
	Report.Kind = Kind;
	Report.Urgency = MilSim::Reports::UrgencyOf(Kind);
	UE_LOG(LogMilSim, Log, TEXT("Meldung (%s, %s): %s"), *Faction.ToString(), MilSim::Reports::KindName(Kind), *Text);
	if (Reports.Num() > 200)
	{
		Reports.RemoveAt(0, Reports.Num() - 200);
	}
}

bool UMilReportSubsystem::ReportOrg(FMilOrgId Org, const FString& Text, const EMilReportKind Kind)
{
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const FMilOrgNode* Node = Orgs ? Orgs->GetModel().FindOrg(Org) : nullptr;
	if (!Node || !Units || Node->Faction != GetDefault<UMilSimSettings>()->DefaultPlayerFaction)
	{
		return false;
	}
	// Wiederholsperre je Verband und Art (UT-M12): Anhaltendes wird einmal gemeldet, nicht in jedem Takt.
	FOrgTrack& Track = Tracks.FindOrAdd(Org);
	const double* Last = Track.LastOfKind.Find(Kind);
	if (!MilSim::Reports::ShouldReport(Kind, SimTime, Last ? *Last : -1.0))
	{
		return false;
	}
	Track.LastOfKind.Add(Kind, SimTime);
	TArray<FMilUnitId> Members;
	Orgs->GetModel().CollectUnitsRecursive(Org, Members);
	FVector Center = FVector::ZeroVector;
	Units->GetStore().ComputeCentroid(Members, Center);
	AddReport(Node->Faction, FString::Printf(TEXT("%s: %s"), *Orgs->GetOrgPath(Org), *Text), Center, Kind);
	return true;
}

double UMilReportSubsystem::LastReportTime(FMilOrgId Org, const EMilReportKind Kind) const
{
	const FOrgTrack* Track = Tracks.Find(Org);
	const double* Last = Track ? Track->LastOfKind.Find(Kind) : nullptr;
	return Last ? *Last : -1.0;
}

void UMilReportSubsystem::GetRecent(const FGameplayTag& Faction, float MaxAgeSeconds, TArray<FMilReport>& Out) const
{
	Out.Reset();
	for (int32 k = Reports.Num() - 1; k >= 0; --k)
	{
		const FMilReport& Report = Reports[k];
		const double Age = SimTime - Report.Time;
		if (Report.Faction == Faction && Age <= MaxAgeSeconds
			&& Age <= MilSim::Reports::DisplaySeconds(Report.Urgency))
		{
			Out.Add(Report);
		}
	}
	// Dringendste zuerst (UT-M12). Stabil, damit die Reihenfolge innerhalb einer Stufe die eingetragene
	// bleibt - neueste zuerst, wie sie oben gesammelt wurden.
	Algo::StableSortBy(Out, [](const FMilReport& Report) { return static_cast<uint8>(EMilReportUrgency::Urgent) - static_cast<uint8>(Report.Urgency); });
}

void UMilReportSubsystem::SimulateStep(float StepSeconds)
{
	SimTime += StepSeconds;
	Accumulator += StepSeconds;
	if (Accumulator >= 1.f)
	{
		Accumulator -= 1.f;
		Evaluate();
	}
}

FMilSituation UMilReportSubsystem::GetSituation(FMilOrgId Org) const
{
	FMilSituation Situation;
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!Orgs || !Units)
	{
		return Situation;
	}
	TArray<FMilUnitId> Members;
	Orgs->GetModel().CollectUnitsRecursive(Org, Members);
	const FMilUnitStore& Store = Units->GetStore();
	float AmmoSum = 0.f, MoraleSum = 0.f, SuppressionSum = 0.f;
	for (const FMilUnitId U : Members)
	{
		++Situation.Total;
		if (!Store.CanAct(U))
		{
			continue;
		}
		++Situation.Active;
		const UMilUnitDefinition* Definition = Units->FindDefinition(U);
		const FMilWeaponStats* Stats = Store.FindWeaponStats(U);
		if (Definition && Stats && Store.FindWeaponState(U)->bHasWeapon)
		{
			AmmoSum += MilSim::Supply::RoundsFraction(*Store.FindWeaponState(U), Stats->MagazineCapacity, Definition->MagazineCount);
		}
		const FMilUnitMorale* Morale = Store.FindMorale(U);
		MoraleSum += Morale ? Morale->Morale : 1.f;
		SuppressionSum += Morale ? Morale->Suppression : 0.f;
		const FMilUnitCombat* Combat = Store.FindCombat(U);
		Situation.bContact |= Combat && (Combat->Target.IsValid() || Combat->TargetVehicle.IsValid());
	}
	if (Situation.Active > 0)
	{
		Situation.Ammo = AmmoSum / Situation.Active;
		Situation.Morale = MoraleSum / Situation.Active;
		Situation.Suppression = SuppressionSum / Situation.Active;
	}
	Situation.Strength = Situation.Total > 0 ? static_cast<float>(Situation.Active) / Situation.Total : 0.f;
	return Situation;
}

EMilBranch UMilReportSubsystem::GetBranch(FMilOrgId Org) const
{
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!Orgs || !Vehicles || !Units)
	{
		return EMilBranch::Infantry;
	}
	const FMilOrganizationModel& Model = Orgs->GetModel();
	// Gliederung (I-M1): Gattung aus dem Template, Ableitung nur als Rueckfall
	if (const FMilOrgNode* BranchNode = Model.FindOrg(Org); BranchNode && BranchNode->Branch.IsValid())
	{
		static const TPair<const TCHAR*, EMilBranch> Map[] = { { TEXT("Armor"), EMilBranch::Armor }, { TEXT("Mechanized"), EMilBranch::Mechanized },
			{ TEXT("Infantry"), EMilBranch::Infantry }, { TEXT("Recon"), EMilBranch::Recon }, { TEXT("Artillery"), EMilBranch::Artillery },
			{ TEXT("Engineer"), EMilBranch::Engineer }, { TEXT("AirDefense"), EMilBranch::AirDefense }, { TEXT("Logistics"), EMilBranch::Logistics },
			{ TEXT("Maintenance"), EMilBranch::Logistics }, { TEXT("Medical"), EMilBranch::Medical }, { TEXT("Signals"), EMilBranch::Signals },
			{ TEXT("Command"), EMilBranch::Command } };
		const FString Name = BranchNode->Branch.ToString();
		for (const TPair<const TCHAR*, EMilBranch>& Entry : Map)
		{
			if (Name.EndsWith(FString(TEXT(".")) + Entry.Key))
			{
				return Entry.Value;
			}
		}
	}
	TArray<FMilVehicleId> OrgVehicles;
	Model.CollectVehiclesRecursive(Org, OrgVehicles);
	int32 Tracked = 0, Wheeled = 0, Cargo = 0;
	for (const FMilVehicleId V : OrgVehicles)
	{
		const UMilVehicleDefinition* Definition = Vehicles->GetStore().FindDefinition(V);
		if (!Definition || Definition->Category != EMilVehicleCategory::Land)
		{
			continue;
		}
		Tracked += Definition->Movement.bTracked ? 1 : 0;
		Wheeled += Definition->Movement.bTracked ? 0 : 1;
		Cargo += Definition->Cargo.CapacityKg >= 1000.f && Definition->WeaponStations.IsEmpty() ? 1 : 0;
	}
	if (Tracked > 0 && Tracked >= Wheeled)
	{
		return EMilBranch::Armor;
	}
	// Rollen der Unterverbaende bzw. Faehigkeiten
	const FMilOrgNode* Node = Model.FindOrg(Org);
	const FString Role = Node ? Node->DoctrineRole.ToString() : FString();
	if (Role.Contains(TEXT("Logistic")) || (Cargo > 0 && Cargo * 2 >= OrgVehicles.Num()))
	{
		return EMilBranch::Logistics;
	}
	TArray<FMilUnitId> Members;
	Model.CollectUnitsRecursive(Org, Members);
	FGameplayTagContainer Indirect, Pioneer;
	Indirect.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Mortar"), false));
	Indirect.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Artillery"), false));
	Pioneer.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Fortify"), false));
	int32 Gunners = 0, Pioneers = 0;
	for (const FMilUnitId U : Members)
	{
		Gunners += Units->HasAnyAbility(U, Indirect) ? 1 : 0;
		Pioneers += Units->HasAnyAbility(U, Pioneer) ? 1 : 0;
	}
	if (Members.Num() > 0 && Gunners * 2 >= Members.Num())
	{
		return EMilBranch::Artillery;
	}
	if (Members.Num() > 0 && Pioneers * 2 >= Members.Num())
	{
		return EMilBranch::Engineer;
	}
	return Wheeled > 0 || Tracked > 0 ? EMilBranch::Mechanized : EMilBranch::Infantry;
}

FString UMilReportSubsystem::EchelonMark(const FGameplayTag& Echelon)
{
	const FString Name = Echelon.ToString();
	if (Name.EndsWith(TEXT(".Fireteam"))) { return TEXT("o"); }
	if (Name.EndsWith(TEXT(".Squad"))) { return TEXT("oo"); }
	if (Name.EndsWith(TEXT(".Platoon"))) { return TEXT("ooo"); }
	if (Name.EndsWith(TEXT(".Company"))) { return TEXT("I"); }
	if (Name.EndsWith(TEXT(".Battalion"))) { return TEXT("II"); }
	if (Name.EndsWith(TEXT(".Brigade"))) { return TEXT("X"); }
	if (Name.EndsWith(TEXT(".Division"))) { return TEXT("XX"); }
	return FString();
}

void UMilReportSubsystem::CollectSymbols(const FGameplayTag& ViewerFaction, const FGameplayTag& Echelon, TArray<FMilSymbol>& Out) const
{
	Out.Reset();
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	if (!Orgs || !Units)
	{
		return;
	}
	const FMilOrganizationModel& Model = Orgs->GetModel();
	const FMilUnitStore& Store = Units->GetStore();
	TArray<FMilOrgId> Stack(Model.GetRootOrgs());
	while (!Stack.IsEmpty())
	{
		const FMilOrgId Org = Stack.Pop(EAllowShrinking::No);
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node)
		{
			continue;
		}
		if (Node->Echelon != Echelon)
		{
			Stack.Append(Node->Children);
			continue;
		}
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Org, Members);
		const bool bOwn = Node->Faction == ViewerFaction;
		FVector Sum = FVector::ZeroVector;
		int32 Count = 0, Active = 0, Known = 0;
		for (const FMilUnitId U : Members)
		{
			if (!Store.CanAct(U))
			{
				continue;
			}
			++Active;
			if (bOwn || (Perception && Perception->IsSeenBy(ViewerFaction, U)))
			{
				Sum += Store.FindTransform(U)->Location;
				++Count;
				Known = FMath::Max(Known, bOwn ? 2 : Perception->GetSeenLevel(ViewerFaction, U));
			}
		}
		if (Count == 0)
		{
			continue;
		}
		FMilSymbol& Symbol = Out.AddDefaulted_GetRef();
		Symbol.Org = Org;
		Symbol.Location = Sum / Count;
		Symbol.Branch = GetBranch(Org);
		Symbol.Echelon = Node->Echelon;
		Symbol.Faction = Node->Faction;
		Symbol.Name = bOwn ? Node->Name : FString();
		Symbol.Strength = Members.Num() > 0 ? static_cast<float>(Active) / Members.Num() : 0.f;
		Symbol.KnownLevel = Known;
	}
}

void UMilReportSubsystem::Evaluate()
{
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>();
	const UMilOrderSubsystem* Orders = GetWorld()->GetSubsystem<UMilOrderSubsystem>();
	if (!Orgs || !Units)
	{
		return;
	}
	const FGameplayTag Player = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
	const FGameplayTag Platoon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Platoon"), false);
	const FMilOrganizationModel& Model = Orgs->GetModel();
	const FMilUnitStore& Store = Units->GetStore();
	TArray<FMilOrgId> Stack(Model.GetRootOrgs());
	while (!Stack.IsEmpty())
	{
		const FMilOrgId Org = Stack.Pop(EAllowShrinking::No);
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node || Node->Faction != Player)
		{
			continue;
		}
		Stack.Append(Node->Children);
		// gemeldet wird ab Zugebene (bzw. fuer oberste Verbaende)
		if (Node->Parent.IsValid() && Node->Echelon != Platoon && !Node->Echelon.ToString().EndsWith(TEXT(".Company"))
			&& !Node->Echelon.ToString().EndsWith(TEXT(".Battalion")))
		{
			continue;
		}
		const FMilSituation Situation = GetSituation(Org);
		if (Situation.Total == 0)
		{
			continue;
		}
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Org, Members);
		FVector Center = FVector::ZeroVector;
		if (!Store.ComputeCentroid(Members, Center))
		{
			continue;
		}
		const FString Name = Orgs->GetOrgPath(Org);
		// Kein dauerhafter Verweis in die Karte: ReportOrg legt dort selbst Eintraege an, und ein Verweis in
		// eine TMap gilt nur, solange keine Kennung hinzukommt.
		Tracks.FindOrAdd(Org);
		// Verluste
		const int32 Level = Situation.Strength <= 0.25f ? 2 : Situation.Strength <= 0.5f ? 1 : 0;
		if (Level > Tracks[Org].LossLevel)
		{
			AddReport(Player, FString::Printf(TEXT("%s: Verluste %d %%"), *Name, FMath::RoundToInt((1.f - Situation.Strength) * 100.f)), Center,
				EMilReportKind::Losses);
		}
		Tracks[Org].LossLevel = FMath::Max(Tracks[Org].LossLevel, Level);
		// starkes Feuer; die Wiederholsperre der Art haelt es bei einer Meldung je Minute
		if (Situation.Suppression > 0.6f)
		{
			ReportOrg(Org, TEXT("unter starkem Feuer"), EMilReportKind::HeavyFire);
		}
		// Starker Widerstand (UT-M12): Nur im Angriff - in der Verteidigung ist ein starker Gegner die Lage,
		// nicht die Meldung. Sie sagt dem Spieler, dass sein Angriff so nicht durchkommt: Er muss
		// verstaerken, umfassen oder abbrechen, und das entscheidet nicht der Verband.
		if (Situation.bContact && Orders)
		{
			for (const TPair<FMilCommandId, FMilOrder>& Pair : Orders->GetActiveOrders())
			{
				const FMilOrder& Order = Pair.Value;
				if (!Order.Orgs.Contains(Org)
					|| !(Order.Type == MilSimTags::Command_Assault || Order.Type == MilSimTags::Command_Attack))
				{
					continue;
				}
				const float Ratio = Orders->EnemyRatioFor(Order, Situation.Active);
				if (MilSim::Reports::IsStrongResistance(Ratio, 1.f - Situation.Strength))
				{
					ReportOrg(Org, Ratio >= MilSim::Reports::StrongResistanceRatio
						? FString::Printf(TEXT("starker Widerstand (Gegner %.1ffach)"), Ratio)
						: TEXT("starker Widerstand"), EMilReportKind::StrongResistance);
				}
				break;
			}
		}
		// Feindkontakt (erster)
		if (Situation.bContact && !Tracks[Org].bContact)
		{
			ReportOrg(Org, TEXT("Feindkontakt"), EMilReportKind::Contact);
		}
		Tracks.FindOrAdd(Org).bContact = Situation.bContact;
		// Phasenlinien: Seitenwechsel des Schwerpunkts, nur im Laengenbereich der Linie
		if (Measures)
		{
			for (const FMilControlMeasure& Measure : Measures->GetAll())
			{
				if (Measure.Type != EMilControlMeasureType::PhaseLine || Measure.Faction != Player
					|| MilSim::ControlMeasures::Distance(Measure, FVector2D(Center)) > 5000.f)
				{
					continue;
				}
				const float Side = MilSim::ControlMeasures::SignedSide(Measure, FVector2D(Center));
				if (const float* Last = Tracks[Org].LineSide.Find(Measure.Id); Last && *Last * Side < 0.f)
				{
					AddReport(Player, FString::Printf(TEXT("%s erreicht %s"), *Name, *Measure.Name), Center);
				}
				Tracks[Org].LineSide.Add(Measure.Id, Side);
			}
		}
	}
}
