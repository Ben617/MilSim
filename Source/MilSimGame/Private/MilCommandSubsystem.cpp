#include "MilCommandSubsystem.h"
#include "MilTraining.h"
#include "MilWorldSubsystem.h"
#include "MilTacticalProfile.h"
#include "MilVehicleDefinition.h"
#include "MilDroneSubsystem.h"
#include "MilWeaponDefinition.h"
#include "MilVehicleSystemsSubsystem.h"
#include "MilReportSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilAirSupportSubsystem.h"
#include "MilSoundSubsystem.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilControlMeasureSubsystem.h"
#include "MilCommandDelay.h"
#include "MilScenarioSettingsActor.h"
#include "MilSimProfiling.h"
#include "MilNavAreas.h"
#include "MilNavigationUtils.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "MilFormation.h"
#include "MilFormationLayout.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMovementSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilTactics.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilPosture.h"
#include "MilContextCommand.h"
#include "MilReports.h"

bool UMilCommandSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilCommandSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	VehicleMovementSubsystem = Collection.InitializeDependency<UMilVehicleMovementSubsystem>();
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	LogisticsSubsystem = Collection.InitializeDependency<UMilLogisticsSubsystem>();
	MovementSubsystem = Collection.InitializeDependency<UMilMovementSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	FormationSubsystem = Collection.InitializeDependency<UMilFormationSubsystem>();
	CombatSubsystem = Collection.InitializeDependency<UMilCombatSubsystem>();
	OrderSubsystem = Collection.InitializeDependency<UMilOrderSubsystem>();
	OrderSubsystem->OnOrderFinished.AddUObject(this, &UMilCommandSubsystem::HandleOrderFinished);
	for (const TSoftObjectPtr<UMilDoctrineDefinition>& Soft : GetDefault<UMilSimSettings>()->DoctrineDefinitions)
	{
		if (const UMilDoctrineDefinition* Doctrine = Soft.LoadSynchronous())
		{
			Doctrines.Add(Doctrine);
		}
	}
	MovementSubsystem->OnUnitMovementFinished.AddUObject(this, &UMilCommandSubsystem::HandleUnitMovementFinished);
	FormationSubsystem->OnUnitFormationSettled.AddUObject(this, &UMilCommandSubsystem::HandleUnitMovementFinished);
	UnitSubsystem->OnUnitRemoved.AddUObject(this, &UMilCommandSubsystem::HandleUnitRemoved);
	UnitSubsystem->OnUnitConditionChanged.AddUObject(this, &UMilCommandSubsystem::HandleUnitConditionChanged);
}

void UMilCommandSubsystem::Deinitialize()
{
	if (MovementSubsystem)
	{
		MovementSubsystem->OnUnitMovementFinished.RemoveAll(this);
	}
	if (FormationSubsystem)
	{
		FormationSubsystem->OnUnitFormationSettled.RemoveAll(this);
	}
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
	}
	if (OrderSubsystem)
	{
		OrderSubsystem->OnOrderFinished.RemoveAll(this);
	}
	PendingCommands.Reset();
	Super::Deinitialize();
}

FMilCommandResult UMilCommandSubsystem::SubmitRequest(const FMilCommandRequest& Request)
{
	FMilCommandResult Result;
	TArray<FMilUnitId> Units;
	Result.RejectReason = MilSim::Commands::Validate(Request, UnitSubsystem->GetStore(), Units);
	if (!Result.IsAccepted())
	{
		UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s abgelehnt: %s (%d angefragte Einheiten)"),
			*Request.CommandType.ToString(), LexToString(Result.RejectReason), Request.Units.Num());
		ReportImpossible(Request, RejectReasonText(Result.RejectReason));
		return Result;
	}

	if (Request.CommandType == MilSimTags::Command_SetFormation)
	{
		// Formationskatalog der Ebene (F-M1): mindestens ein Verband muss die Formation einnehmen duerfen
		TArray<FMilOrgId> Orgs;
		CollectFormationOrgs(Units, Request.Vehicles, Orgs);
		if (!Orgs.ContainsByPredicate([&](FMilOrgId Org) { return FormationSubsystem->IsFormationAllowed(Org, Request.ParameterTag); }))
		{
			Result.RejectReason = EMilCommandRejectReason::FormationNotAllowed;
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s abgelehnt: %s fuer %d Verbaende nicht erlaubt"),
				*Request.CommandType.ToString(), *Request.ParameterTag.ToString(), Orgs.Num());
			ReportImpossible(Request, RejectReasonText(Result.RejectReason));
			return Result;
		}
	}

	Result.NumUnits = Units.Num();
	Result.CommandId = CommandIdAllocator.Allocate<FMilCommandId>();

	FPendingCommand& Pending = PendingCommands.AddDefaulted_GetRef();
	Pending.Id = Result.CommandId;
	Pending.Request = Request;
	// Befehlsverzug (D-M4): ueber den Befehlsweg bis zum befohlenen Verband, plus ausgefallene Gefechtsstaende
	const float Delay = ComputeDelaySeconds(Request, Units);
	Pending.ExecuteAtStep = CommandStep + FMath::CeilToInt(Delay * 20.f);
	if (Delay > 0.f)
	{
		UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s %s: unterwegs (%.0f s)"), *Result.CommandId.ToString(), *Request.CommandType.ToString(), Delay);
	}
	Pending.Request.Units = MoveTemp(Units);
	return Result;
}

void UMilCommandSubsystem::ExecuteVehicleOrders(const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units)
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	auto IsOwn = [&](FMilVehicleId V) { const FMilVehicleIdentity* Identity = VStore.FindIdentity(V); return Identity && Identity->Faction == Request.IssuerFaction; };
	// Fahren: direkt befohlene Fahrzeuge und die der eingestiegenen Soldaten
	TArray<FMilVehicleId> Drive;
	for (const FMilVehicleId Vehicle : Request.Vehicles)
	{
		if (IsOwn(Vehicle))
		{
			Drive.AddUnique(Vehicle);
		}
	}
	// Fahrzeuge der eingestiegenen Soldaten: fahren zum Ziel; ist die Mehrheit der befohlenen Soldaten zu Fuss,
	// folgen sie der Gruppe mit Abstand (Fahrzeug als Element der Gruppe)
	TArray<FMilVehicleId> CrewVehicles;
	int32 MountedCount = 0;
	for (const FMilUnitId Unit : Units)
	{
		const FMilVehicleId Vehicle = CrewSubsystem->GetVehicleOf(Unit);
		if (Vehicle.IsValid())
		{
			++MountedCount;
			if (!Drive.Contains(Vehicle))
			{
				CrewVehicles.AddUnique(Vehicle);
			}
		}
	}
	const bool bGroupOnFoot = Units.Num() - MountedCount > MountedCount;
	// Folgen: fahrbereite Fahrzeuge vollstaendig befohlener Verbaende (abgesessene Gruppe, Fahrer an Bord)
	TArray<FMilVehicleId> Follow;
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Units, TopOrgs);
	for (const FMilOrgId Org : TopOrgs)
	{
		TArray<FMilVehicleId> OrgVehicles;
		Model.CollectVehiclesRecursive(Org, OrgVehicles);
		for (const FMilVehicleId Vehicle : OrgVehicles)
		{
			if (!Drive.Contains(Vehicle) && !CrewVehicles.Contains(Vehicle) && IsOwn(Vehicle) && VehicleMovementSubsystem->CanDrive(Vehicle))
			{
				Follow.AddUnique(Vehicle);
			}
		}
	}
	if (bGroupOnFoot)
	{
		Follow.Append(CrewVehicles);
	}
	else
	{
		Drive.Append(CrewVehicles);
	}
	if (Drive.IsEmpty() && Follow.IsEmpty())
	{
		return;
	}
	if (Request.CommandType == MilSimTags::Command_Stop || !MilSim::Orders::GetTraits(Request.CommandType).bMoves)
	{
		UE_LOG(LogMilSimCommand, Verbose, TEXT("Fahrzeuge halten: Befehl %s (%d fahren, %d folgen)"), *Request.CommandType.ToString(), Drive.Num(), Follow.Num());
		VehicleMovementSubsystem->Stop(Drive);
		VehicleMovementSubsystem->Stop(Follow);
		return;
	}
	FVector Target = Request.TargetLocation;
	if (Request.TargetUnit.IsValid())
	{
		if (const FMilUnitTransform* TargetTransform = UnitSubsystem->GetStore().FindTransform(Request.TargetUnit))
		{
			Target = TargetTransform->Location;
		}
	}
	if (Request.CommandType == MilSimTags::Command_Withdraw && Target.IsZero())
	{
		Target = ComputeWithdrawTarget(Units, Request.IssuerFaction);
	}
	const bool bFast = MilSim::Orders::GetTraits(Request.CommandType).bFast;
	// Fahrzeugformation des gemeinsamen Verbandes (F-M4)
	TArray<FMilVehicleId> AllVehicles = Drive;
	AllVehicles.Append(Follow);
	TArray<FMilOrgId> FormationOrgs;
	CollectFormationOrgs({}, AllVehicles, FormationOrgs);
	FMilVehicleFormationOrder Formation;
	// Vorgegebene Front (Korrektur 2026-11-13) gilt auch fuer die Fahrzeuge
	const FVector FacingVector = FRotator(0.f, Request.TargetYaw, 0.f).Vector();
	const FVector* Facing = Request.bHasTargetYaw ? &FacingVector : nullptr;
	if (FormationOrgs.Num() == 1 && FormationSubsystem->GetVehicleFormationOrder(FormationOrgs[0], Formation))
	{
		VehicleMovementSubsystem->ExecuteFormationMove(Drive, Target, bFast, Formation, 0.f, Facing);
		VehicleMovementSubsystem->ExecuteFormationMove(Follow, Target, bFast, Formation, UMilVehicleMovementSubsystem::FollowBackOffset, Facing);
		return;
	}
	VehicleMovementSubsystem->ExecuteMove(Drive, Target, bFast, 0.f, Facing);
	VehicleMovementSubsystem->ExecuteMove(Follow, Target, bFast, UMilVehicleMovementSubsystem::FollowBackOffset, Facing);
}

void UMilCommandSubsystem::ProcessPendingCommands()
{
	++CommandStep;
	if (CommandStep % 20 == 0)
	{
		UpdateCommandPosts(); // Gefechtsstaende (D-M4)
	}
	if (++ChainStepCounter >= 40)
	{
		ChainStepCounter = 0;
		if (!Chains.IsEmpty())
		{
			UpdateChains(); // Neuplanung (D-M3)
		}
		// Diese beiden haengen an laufenden Auftraegen, nicht an Befehlsketten. Im ersten Entwurf standen sie
		// in der Bedingung oben - ohne Kette liefen sie nie, und die Reserve griff nie ein.
		UpdateDefencePositions(); // Wechselstellungen (UT-M8)
		UpdateReserves(); // Reserven mit Ausloesern (UT-M11)
		UpdateFlankThreats(); // Flankenbedrohung (UT-M12)
		UpdateLinkLoss(); // Verhalten ohne Verbindung (UT-M12)
		UpdateCohesion(); // Zusammenhalt auf dem Marsch (UT-M12)
		UpdateRecon(); // Aufklaerer: Meldungen, Ausweichen nach Entdeckung (AU-M4)
	}
	if (PendingCommands.IsEmpty())
	{
		return;
	}
	// Austauschen: Ausfuehrung darf (indirekt) neue Befehle einreihen; diese laufen im naechsten Schritt
	TArray<FPendingCommand> ToExecute = MoveTemp(PendingCommands);
	PendingCommands.Reset();
	// Befehlsverzug (D-M4): noch nicht faellige Befehle bleiben in der Warteschlange (Reihenfolge erhalten)
	TArray<FPendingCommand> NotDue;
	for (int32 k = ToExecute.Num() - 1; k >= 0; --k)
	{
		if (ToExecute[k].ExecuteAtStep > CommandStep)
		{
			NotDue.Insert(ToExecute[k], 0);
			ToExecute.RemoveAt(k);
		}
	}
	ON_SCOPE_EXIT
	{
		NotDue.Append(MoveTemp(PendingCommands));
		PendingCommands = MoveTemp(NotDue);
	};

	int32 UnitsThisStep = 0;
	int32 Executed = 0;
	ON_SCOPE_EXIT
	{
		// Nicht mehr ausgefuehrte Befehle vor die waehrend der Ausfuehrung neu eingereihten stellen
		if (Executed < ToExecute.Num())
		{
			TArray<FPendingCommand> Deferred(ToExecute.GetData() + Executed, ToExecute.Num() - Executed);
			Deferred.Append(MoveTemp(PendingCommands));
			PendingCommands = MoveTemp(Deferred);
		}
	};
	for (; Executed < ToExecute.Num(); )
	{
		const FPendingCommand& Pending = ToExecute[Executed];
		// Gewicht des Befehls (UT-M12): Nicht jeder Befehl kostet je Soldat dasselbe. Der Stellungsbau
		// braucht je Platz einen Navmesh-Test - gemessen 17 ms fuer eine Gruppe mit 28 Loechern, also etwa
		// 0,6 ms je Platz, waehrend ein Marschbefehl bei 0,01 ms je Soldat liegt. Im Lastfall UnitTactics
		// fielen damit 90 Baubefehle in einen Schritt: 1,7 s Aussetzer. Mit diesem Gewicht faellt je
		// Schritt ein Baubefehl, die uebrigen warten einen Takt - im Spiel nicht zu merken.
		const int32 Weight = Pending.Request.CommandType == MilSimTags::Command_Fortify ? FortifyCommandWeight : 1;
		if (Executed > 0 && UnitsThisStep + Pending.Request.Units.Num() * Weight > MaxCommandUnitsPerStep)
		{
			UE_LOG(LogMilSimCommand, Verbose, TEXT("%d Befehle in den naechsten Schritt verschoben"), ToExecute.Num() - Executed);
			break;
		}
		UnitsThisStep += Pending.Request.Units.Num() * Weight;
		++Executed;
		TArray<FMilUnitId> Units;
		const EMilCommandRejectReason Reason = MilSim::Commands::Validate(Pending.Request, UnitSubsystem->GetStore(), Units);
		if (Reason != EMilCommandRejectReason::None)
		{
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s bei Ausfuehrung verworfen: %s"), *Pending.Id.ToString(), LexToString(Reason));
			// Der Befehl war bei der Abgabe gueltig und ist es bei der Ausfuehrung nicht mehr (Befehlsverzug,
			// D-M4): Das muss der Spieler erfahren - er hat den Befehl gegeben und sieht sonst nur, dass
			// nichts geschieht.
			ReportImpossible(Pending.Request, RejectReasonText(Reason));
			continue;
		}
		// FU-M1: Panel Feuerunterstuetzung - der Spieler selbst fordert an (keine Einheiten, keine Rufweite)
		if (MilSim::Commands::IsPanelType(Pending.Request.CommandType))
		{
			ExecutePanelCommand(Pending);
			continue;
		}
		// FW-M6: Bewegen und Besetzen - wer nah am Mundloch eines Tunnels steht, dessen anderes Ende am Ziel liegt, geht
		// hindurch (verdeckt); die uebrigen wie bisher
		if (Pending.Request.CommandType == MilSimTags::Command_Move || Pending.Request.CommandType == MilSimTags::Command_MoveFast
			|| Pending.Request.CommandType == MilSimTags::Command_MoveSlow || Pending.Request.CommandType == MilSimTags::Command_Occupy)
		{
			if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>(); Engineering && !Engineering->GetTunnels().IsEmpty())
			{
				TArray<FMilUnitId> Sent;
				Engineering->StartTunnelTransit(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction,
					Pending.Request.CommandType == MilSimTags::Command_Occupy, &Sent);
				if (!Sent.IsEmpty())
				{
					Units.RemoveAll([&Sent](FMilUnitId Unit) { return Sent.Contains(Unit); });
					UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %d Soldaten durch den Tunnel"), *Pending.Id.ToString(), Sent.Num());
					if (Units.IsEmpty())
					{
						continue;
					}
				}
			}
		}
		// Gebaeude (H-M2): Bewegungsauftraege holen Besetzer am Eingang heraus; Feuer, Haltung, Halten u. a. nicht
		{
			const FGameplayTag& Type = Pending.Request.CommandType;
			const bool bStays = Type == MilSimTags::Command_Occupy || Type == MilSimTags::Command_ClearBuilding || Type == MilSimTags::Command_SetROE
				|| Type == MilSimTags::Command_AttachOrg || Type == MilSimTags::Command_FormTaskForce || Type == MilSimTags::Command_RestoreOrg || Type == MilSimTags::Command_SetPosture
				|| Type == MilSimTags::Command_SetFormation || Type == MilSimTags::Command_SetAltitude || Type == MilSimTags::Command_Suppress || Type == MilSimTags::Command_Neutralize
				|| Type == MilSimTags::Command_Grenade || Type == MilSimTags::Command_Smoke || Type == MilSimTags::Command_Secondary
				|| Type == MilSimTags::Command_FireMission || Type == MilSimTags::Command_Hold || Type == MilSimTags::Command_Observe
				|| Type == MilSimTags::Command_Reload || Type == MilSimTags::Command_Stop || Type == MilSimTags::Command_Detonate
				|| Type == MilSimTags::Command_Unhitch || Type == MilSimTags::Command_ToggleRelocate
				|| Type == MilSimTags::Command_Camouflage || Type == MilSimTags::Command_Lights
				|| Type == MilSimTags::Command_TrenchCover || Type == MilSimTags::Command_TrenchReady
				|| Type == MilSimTags::Command_TrenchReverse || Type == MilSimTags::Command_TrenchBlock;
			if (!bStays)
			{
				if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
				{
					Engineering->LeaveBuildings(Units, Pending.Id);
				}
			}
		}
		// Unterstellen, Kampfgruppe, Rueckfuehren (D-M5): oberste vollstaendig gewaehlte Verbaende
		if (Pending.Request.CommandType == MilSimTags::Command_AttachOrg || Pending.Request.CommandType == MilSimTags::Command_FormTaskForce
			|| Pending.Request.CommandType == MilSimTags::Command_RestoreOrg)
		{
			TArray<FMilOrgId> TopOrgs;
			OrganizationSubsystem->GetModel().FindTopOrgsFullyCovered(Units, TopOrgs);
			int32 Done = 0;
			if (Pending.Request.CommandType == MilSimTags::Command_FormTaskForce)
			{
				Done = OrganizationSubsystem->FormTaskForce(TopOrgs).IsValid() ? TopOrgs.Num() : 0;
			}
			for (const FMilOrgId Org : Pending.Request.CommandType == MilSimTags::Command_FormTaskForce ? TArray<FMilOrgId>() : TopOrgs)
			{
				if (Pending.Request.CommandType == MilSimTags::Command_RestoreOrg)
				{
					// Mitglied einer Kampfgruppe gewaehlt: die Kampfgruppe aufloesen
					const FMilOrgId Parent = OrganizationSubsystem->GetModel().FindOrg(Org)->Parent;
					Done += OrganizationSubsystem->RestoreOrg(OrganizationSubsystem->IsTaskForce(Org) || !OrganizationSubsystem->IsTaskForce(Parent) ? Org : Parent) ? 1 : 0;
					continue;
				}
				const FMilOrgId NewParent = OrganizationSubsystem->FindAttachParent(Org, Pending.Request.TargetUnit);
				Done += NewParent.IsValid() && OrganizationSubsystem->AttachOrg(Org, NewParent) == EMilOrgResult::Ok ? 1 : 0;
			}
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %s fuer %d von %d Verbaenden"), *Pending.Id.ToString(), *Pending.Request.CommandType.ToString(), Done, TopOrgs.Num());
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_ClearBuilding)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			FString ClearReason;
			const bool bStarted = Engineering && Engineering->StartClearing(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction, &ClearReason);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Gebaeude raeumen %s %s"), *Pending.Id.ToString(), bStarted ? TEXT("begonnen") : TEXT("nicht moeglich"), *ClearReason);
			if (!bStarted)
			{
				ReportImpossible(Pending.Request, ClearReason.IsEmpty() ? TEXT("kein Gebaeude an dieser Stelle") : *ClearReason);
			}
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Recon)
		{
			ExecuteRecon(Pending.Id, Pending.Request, Units);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Secure
			&& ExecuteSecure(Pending.Id, Pending.Request, Units))
		{
			continue;	// Sicherungsring (UT-M12): jeder Posten hat seinen eigenen Teilauftrag
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Rally)
		{
			// Sammeln (UT-M11): Was beim Ausweichen auseinanderging, kommt wieder zusammen - erst die
			// Eingliederung in die Formation, dann der Marsch zum Sammelpunkt.
			FormationSubsystem->SetDetached(Units, false);
			for (const FMilUnitId Unit : Units)
			{
				WithdrawRejoin.Remove(Unit);
			}
			FMilCommandRequest Gather = Pending.Request;
			Gather.CommandType = MilSimTags::Command_Move;
			Gather.bImmediate = true;
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Sammeln bei %s, %d Soldaten gliedern sich wieder ein"),
				*Pending.Id.ToString(), *Pending.Request.TargetLocation.ToCompactString(), Units.Num());
			QueueDelayed(Gather, 0.f);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Fortify)
		{
			// Gruppenstellung (UT-M8): Front zeigt vom Verband zum Zielpunkt - dorthin, wohin der Spieler
			// klickt, blickt die Stellung. Die Ausbaustufe kommt aus der Variante des Auftrags.
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			FVector Centre;
			const FMilUnitStore& Store = UnitSubsystem->GetStore();
			const bool bHaveCentre = Store.ComputeCentroid(Units, Centre);
			const FVector Facing = Pending.Request.TargetLocation - (bHaveCentre ? Centre : Pending.Request.TargetLocation);
			const float Yaw = Facing.IsNearlyZero() ? 0.f : FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X));
			FString FortifyReason;
			const int32 Count = Engineering ? Engineering->StartGroupPosition(Units, Pending.Request.TargetLocation, Yaw,
				Pending.Request.IssuerFaction, MilSim::Defence::VariantFortifyLevel(Pending.Request.Options.DefenceVariant),
				0.f, &FortifyReason) : 0;
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Stellung ausbauen, %d Bauwerke begonnen %s"),
				*Pending.Id.ToString(), Count, *FortifyReason);
			if (Count == 0)
			{
				// Kein einziges Loch begonnen: Das Gelaende gibt die Stellung nicht her (kein begehbarer
				// Boden, Fels, Wasser). Der Grund kommt aus dem Pioniersystem, das es gemessen hat.
				ReportImpossible(Pending.Request, FortifyReason.IsEmpty() ? TEXT("Gelaende gibt keine Stellung her") : *FortifyReason);
			}
			continue;
		}
		// GK-M2/GK-M3: Befehle an Soldaten auf Grabenplaetzen (Sofortbefehle ohne eigenen Auftrag)
		if (Pending.Request.CommandType == MilSimTags::Command_TrenchCover || Pending.Request.CommandType == MilSimTags::Command_TrenchReady
			|| Pending.Request.CommandType == MilSimTags::Command_TrenchReverse || Pending.Request.CommandType == MilSimTags::Command_TrenchBlock)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			FString TrenchReason;
			int32 Count = 0;
			if (Engineering)
			{
				Count = Pending.Request.CommandType == MilSimTags::Command_TrenchReverse ? Engineering->ReverseTrenchFront(Units)
					: Pending.Request.CommandType == MilSimTags::Command_TrenchBlock ? Engineering->StartTrenchBlock(Units, &TrenchReason)
					: Engineering->SetTrenchCover(Units, Pending.Request.CommandType == MilSimTags::Command_TrenchCover);
			}
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %s fuer %d Soldaten im Graben %s"), *Pending.Id.ToString(),
				*Pending.Request.CommandType.ToString(), Count, *TrenchReason);
			if (Count == 0)
			{
				ReportImpossible(Pending.Request, TrenchReason.IsEmpty() ? TEXT("niemand der Auswahl hat einen Grabenplatz") : *TrenchReason);
			}
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Occupy)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			FString OccupyReason;
			const int32 Count = Engineering ? Engineering->StartOccupy(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction, &OccupyReason) : 0;
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Gebaeude besetzen %d %s"), *Pending.Id.ToString(), Count, *OccupyReason);
			if (Count == 0)
			{
				ReportImpossible(Pending.Request, OccupyReason.IsEmpty() ? TEXT("kein Platz im Gebaeude") : *OccupyReason);
			}
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_SetAltitude)
		{
			ExecuteSetAltitude(Units, Pending.Request.Vehicles, Pending.Request.ParameterTag);
		}
		else if (Pending.Request.CommandType == MilSimTags::Command_SetFormation)
		{
			ExecuteSetFormation(Units, Pending.Request.Vehicles, Pending.Request.ParameterTag);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Tactic)
		{
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Taktik %s fuer %d Einheiten"), *Pending.Id.ToString(), *Pending.Request.ParameterTag.ToString(), Units.Num());
			OnTacticCommand.Broadcast(Pending.Id, Pending.Request, Units);
			continue;
		}
		// Besatzung (P5-M3): Ein-/Aussteigen, Sitzwechsel
		if (Pending.Request.CommandType == MilSimTags::Command_Mount)
		{
			for (const FMilUnitId Unit : Units)
			{
				DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
			}
			CrewSubsystem->ExecuteMount(Units, Pending.Request.TargetVehicle);
			continue;
		}
		// Fahrzeugsysteme (A-M6): Anhaengen, Abkoppeln, Stellungswechsel
		if (Pending.Request.CommandType == MilSimTags::Command_Tow || Pending.Request.CommandType == MilSimTags::Command_Unhitch
			|| Pending.Request.CommandType == MilSimTags::Command_ToggleRelocate || Pending.Request.CommandType == MilSimTags::Command_LayBridge
			|| Pending.Request.CommandType == MilSimTags::Command_RecoverBridge)
		{
			UMilVehicleSystemsSubsystem* Systems = GetWorld()->GetSubsystem<UMilVehicleSystemsSubsystem>();
			const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
			const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
			TArray<FMilVehicleId> Own(Pending.Request.Vehicles);
			TSet<FMilOrgId> Orgs;
			for (const FMilUnitId Unit : Units)
			{
				Own.AddUnique(CrewSubsystem->GetVehicleOf(Unit));
				for (FMilOrgId Org = Model.GetOrgOfUnit(Unit); Org.IsValid(); Org = Model.FindOrg(Org)->Parent)
				{
					if (!Model.FindOrg(Org)->Vehicles.IsEmpty())
					{
						Orgs.Add(Org);
						for (const FMilVehicleId V : Model.FindOrg(Org)->Vehicles) { Own.AddUnique(V); }
						break;
					}
				}
			}
			Own.RemoveAll([&VStore](FMilVehicleId V) { return !VStore.Contains(V); });
			static const FGameplayTag TowCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Tow"), false);
			if (Systems && Pending.Request.CommandType == MilSimTags::Command_Tow)
			{
				const FMilVehicleId* Tractor = Own.FindByPredicate([&](FMilVehicleId V) { return VStore.FindDefinition(V)->HasCapability(TowCap) && !Systems->GetTrailerOf(V).IsValid(); });
				FString TowReason = TEXT("kein Zugfahrzeug");
				const bool bStarted = Tractor && Systems->StartTow(*Tractor, Pending.Request.TargetVehicle, &TowReason);
				UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Anhaengen %s"), *Pending.Id.ToString(), bStarted ? TEXT("begonnen") : *TowReason);
			}
			else if (Systems && (Pending.Request.CommandType == MilSimTags::Command_LayBridge || Pending.Request.CommandType == MilSimTags::Command_RecoverBridge))
			{
				static const FGameplayTag BridgeCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Bridge"), false);
				const FMilVehicleId* Layer = Own.FindByPredicate([&](FMilVehicleId V) { return VStore.FindDefinition(V)->HasCapability(BridgeCap); });
				FString BridgeReason = TEXT("kein Brueckenlegepanzer");
				const bool bStarted = Layer && (Pending.Request.CommandType == MilSimTags::Command_LayBridge
					? Systems->StartLayBridge(*Layer, Pending.Request.TargetLocation, &BridgeReason) : Systems->StartRecoverBridge(*Layer, &BridgeReason));
				UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %s %s"), *Pending.Id.ToString(), *Pending.Request.CommandType.ToString(), bStarted ? TEXT("begonnen") : *BridgeReason);
			}
			else if (Systems && Pending.Request.CommandType == MilSimTags::Command_Unhitch)
			{
				int32 Count = 0;
				for (const FMilVehicleId V : Own) { Count += Systems->Unhitch(V) ? 1 : 0; }
				UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %d Anhaenger abgekoppelt"), *Pending.Id.ToString(), Count);
			}
			else if (Systems)
			{
				for (const FMilOrgId Org : Orgs) { Systems->SetRelocate(Org, !Systems->IsRelocateEnabled(Org)); }
			}
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Dismount)
		{
			CrewSubsystem->ExecuteDismount(Units);
			continue;
		}
		// Anlanden (B-M2): Die Boote der gewaehlten Soldaten fahren ans Ufer und setzen dort ab
		if (Pending.Request.CommandType == MilSimTags::Command_Beach)
		{
			UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
			TArray<FMilVehicleId> Boats = Pending.Request.Vehicles;
			if (Boats.IsEmpty())
			{
				// ohne ausdrueckliche Fahrzeugwahl: die Boote, in denen die gewaehlten Soldaten sitzen
				for (const FMilUnitId Unit : Units)
				{
					const FMilVehicleId Boat = CrewSubsystem->GetVehicleOf(Unit);
					if (Boat.IsValid())
					{
						Boats.AddUnique(Boat);
					}
				}
			}
			const int32 Started = Movement ? Movement->OrderBeach(Boats, Pending.Request.TargetLocation) : 0;
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Anlanden - %d Boote"), *Pending.Id.ToString(), Started);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_SwitchSeat)
		{
			for (const FMilUnitId Unit : Units)
			{
				CrewSubsystem->ExecuteSwitchSeat(Unit, Pending.Request.ParameterTag);
			}
			continue;
		}
		// Entschaerfen (ENG-M6)
		if (Pending.Request.CommandType == MilSimTags::Command_Defuse)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			const bool bStarted = Engineering && Engineering->StartDefuse(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Entschaerfen %s"), *Pending.Id.ToString(), bStarted ? TEXT("begonnen") : TEXT("nicht moeglich"));
			continue;
		}
		// Tarnen (TA-M2): die Fahrzeuge der Auswahl bzw. der Soldaten beginnen im Stand mit der Tarnarbeit
		if (Pending.Request.CommandType == MilSimTags::Command_Camouflage)
		{
			FMilVehicleStore& CamoStore = VehicleSubsystem->GetStoreMutable();
			TArray<FMilVehicleId> CamoVehicles(Pending.Request.Vehicles);
			for (const FMilUnitId Unit : Units)
			{
				CamoVehicles.AddUnique(CrewSubsystem->GetVehicleOf(Unit));
			}
			int32 Started = 0;
			for (const FMilVehicleId V : CamoVehicles)
			{
				const int32 Index = CamoStore.IndexOf(V);
				const UMilVehicleDefinition* Def = Index != INDEX_NONE ? CamoStore.GetDefinitions()[Index] : nullptr;
				if (Def && Def->Category == EMilVehicleCategory::Land && !CamoStore.GetStates()[Index].bDestroyed)
				{
					CamoStore.GetStatesMutable()[Index].bCamouflaging = true;
					++Started;
				}
			}
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Tarnen - %d Fahrzeuge"), *Pending.Id.ToString(), Started);
			continue;
		}
		// Licht an/aus (NA-M4): die Landfahrzeuge der Auswahl bzw. der Soldaten; an, wenn eines davon dunkel faehrt
		if (Pending.Request.CommandType == MilSimTags::Command_Lights)
		{
			FMilVehicleStore& LightStore = VehicleSubsystem->GetStoreMutable();
			TArray<FMilVehicleId> LightVehicles(Pending.Request.Vehicles);
			for (const FMilUnitId Unit : Units)
			{
				LightVehicles.AddUnique(CrewSubsystem->GetVehicleOf(Unit));
			}
			TArray<int32> Indices;
			bool bAnyDark = false;
			for (const FMilVehicleId V : LightVehicles)
			{
				const int32 Index = LightStore.IndexOf(V);
				const UMilVehicleDefinition* Def = Index != INDEX_NONE ? LightStore.GetDefinitions()[Index] : nullptr;
				if (Def && Def->Category == EMilVehicleCategory::Land && !LightStore.GetStates()[Index].bDestroyed)
				{
					Indices.Add(Index);
					bAnyDark |= !LightStore.GetStates()[Index].bLightsOn;
				}
			}
			for (const int32 Index : Indices)
			{
				LightStore.GetStatesMutable()[Index].bLightsOn = bAnyDark;
			}
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Licht %s - %d Fahrzeuge"), *Pending.Id.ToString(), bAnyDark ? TEXT("an") : TEXT("aus"), Indices.Num());
			continue;
		}
		// Loeschen (KA-M10): Pioniere gehen in das brennende Gebaeude
		if (Pending.Request.CommandType == MilSimTags::Command_Extinguish)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			FString ExtinguishReason;
			const bool bStarted = Engineering && Engineering->StartExtinguish(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction, &ExtinguishReason);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Loeschen %s %s"), *Pending.Id.ToString(), bStarted ? TEXT("begonnen") : TEXT("nicht moeglich"), *ExtinguishReason);
			continue;
		}
		// Kapitel BR: Bruecke sprengen bzw. instand setzen
		if (Pending.Request.CommandType == MilSimTags::Command_DemolishBridge || Pending.Request.CommandType == MilSimTags::Command_RepairBridge)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			const bool bDemolish = Pending.Request.CommandType == MilSimTags::Command_DemolishBridge;
			FString BridgeReason;
			const int32 Bridge = !Engineering ? INDEX_NONE : bDemolish
				? Engineering->StartDemolishBridge(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction, &BridgeReason)
				: Engineering->StartRepairBridge(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction, &BridgeReason);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %s %s %s"), *Pending.Id.ToString(), bDemolish ? TEXT("Bruecke sprengen") : TEXT("Bruecke instand setzen"),
				Bridge != INDEX_NONE ? TEXT("begonnen") : TEXT("nicht moeglich"), *BridgeReason);
			continue;
		}
		// Minen verlegen (Z-M5): Ausrichtung aus der Vorschau, sonst vom Schwerpunkt zum Ziel
		if (Pending.Request.CommandType == MilSimTags::Command_LayMines)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			FVector Centroid = Pending.Request.TargetLocation;
			UnitSubsystem->GetStore().ComputeCentroid(Units, Centroid);
			const FVector Facing = (Pending.Request.TargetLocation - Centroid) * FVector(1.f, 1.f, 0.f);
			const float Yaw = Pending.Request.bHasTargetYaw ? Pending.Request.TargetYaw : Facing.SizeSquared() > 1.f ? static_cast<float>(Facing.Rotation().Yaw) : 0.f;
			const bool bAntiPersonnel = Pending.Request.ParameterTag.MatchesTagExact(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Mines.AntiPersonnel"), false));
			FString LayReason;
			const int32 Field = Engineering ? Engineering->StartLayMines(Units, Pending.Request.TargetLocation, Yaw, Pending.Request.IssuerFaction, bAntiPersonnel, &LayReason) : INDEX_NONE;
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Minen verlegen %s %s"), *Pending.Id.ToString(), Field != INDEX_NONE ? TEXT("begonnen") : TEXT("nicht moeglich"), *LayReason);
			continue;
		}
		// Sprengfalle legen / zuenden (Z-M6)
		if (Pending.Request.CommandType == MilSimTags::Command_PlaceIED || Pending.Request.CommandType == MilSimTags::Command_Detonate)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			FString IEDReason;
			int32 Device = INDEX_NONE;
			if (Engineering && Pending.Request.CommandType == MilSimTags::Command_PlaceIED)
			{
				const EMilIEDTrigger Trigger = Pending.Request.ParameterTag == MilSimTags::IEDTrigger_Remote ? EMilIEDTrigger::Remote
					: Pending.Request.ParameterTag == MilSimTags::IEDTrigger_Proximity ? EMilIEDTrigger::Proximity : EMilIEDTrigger::Vehicle;
				Device = Engineering->StartPlaceIED(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction, Trigger, &IEDReason);
			}
			else if (Engineering)
			{
				Device = Engineering->DetonateRemote(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction, &IEDReason);
			}
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %s %s %s"), *Pending.Id.ToString(), *Pending.Request.CommandType.ToString(),
				Device != INDEX_NONE ? TEXT("ausgefuehrt") : TEXT("nicht moeglich"), *IEDReason);
			continue;
		}
		// Gasse raeumen (ENG-M5)
		if (Pending.Request.CommandType == MilSimTags::Command_ClearLane)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			const bool bStarted = Engineering && Engineering->StartClearLane(Units, Pending.Request.TargetLocation, Pending.Request.IssuerFaction);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Gasse raeumen %s"), *Pending.Id.ToString(), bStarted ? TEXT("begonnen") : TEXT("nicht moeglich"));
			continue;
		}
		// Bauen (ENG-M2): Baustelle am Zielort, Ausrichtung vom Schwerpunkt der Soldaten zum Ziel (Front zeigt vom Bauenden weg)
		if (Pending.Request.CommandType == MilSimTags::Command_Build)
		{
			UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			const UMilStructureDefinition* Definition = Engineering ? Engineering->FindDefinition(Pending.Request.ParameterTag) : nullptr;
			// Gezeichnete Linie (Korrektur 2026-11-13): Abschnitt fuer Abschnitt entlang der Linie
			if (Definition && Pending.Request.PathPoints.Num() >= 2)
			{
				FString LineReason;
				const bool bFlip = Pending.Request.bHasTargetYaw && FMath::Abs(FRotator::NormalizeAxis(Pending.Request.TargetYaw)) > 90.f;
				const int32 Built = Engineering->StartBuildLine(Units, *Definition, Pending.Request.PathPoints, bFlip, Pending.Request.IssuerFaction, &LineReason);
				UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Bauen entlang Linie %s - %d Abschnitte %s"), *Pending.Id.ToString(),
					*Pending.Request.ParameterTag.ToString(), Built, *LineReason);
				continue;
			}
			// FW-M4: am Graben - Ort, Ausrichtung und Verbindungsgraben aus dem Einrasten
			if (Definition && Definition->bTrenchAttach && Pending.Request.Options.TrenchAttach != EMilTrenchAttach::None)
			{
				FString AttachReason;
				const int32 Sites = Engineering->StartBuildAttached(Units, *Definition, Pending.Request.TargetLocation,
					Pending.Request.Options.TrenchAttach == EMilTrenchAttach::Over, Pending.Request.IssuerFaction, &AttachReason);
				UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Bauen am Graben %s - %d Baustellen %s"), *Pending.Id.ToString(),
					*Pending.Request.ParameterTag.ToString(), Sites, *AttachReason);
				continue;
			}
			FVector Centroid = Pending.Request.TargetLocation;
			UnitSubsystem->GetStore().ComputeCentroid(Units, Centroid);
			const FVector Facing = (Pending.Request.TargetLocation - Centroid) * FVector(1.f, 1.f, 0.f);
			const float Yaw = Pending.Request.bHasTargetYaw ? Pending.Request.TargetYaw : Facing.SizeSquared() > 1.f ? static_cast<float>(Facing.Rotation().Yaw) : 0.f;
			FString PlaceReason;
			const bool bPlaceable = Definition && Engineering->CanPlaceStructure(*Definition, Pending.Request.TargetLocation, Yaw, &PlaceReason);
			if (Definition && !bPlaceable)
			{
				UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Bauplatz ungueltig (%s)"), *Pending.Id.ToString(), *PlaceReason);
			}
			const int32 Structure = bPlaceable ? Engineering->StartBuild(Units, *Definition, Pending.Request.TargetLocation, Yaw, Pending.Request.IssuerFaction) : INDEX_NONE;
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Bauen %s %s"), *Pending.Id.ToString(), *Pending.Request.ParameterTag.ToString(),
				Structure != INDEX_NONE ? TEXT("begonnen") : TEXT("nicht moeglich"));
			continue;
		}
		// Instandsetzen (P6-M5): Soldaten der Auswahl am Zielfahrzeug
		if (Pending.Request.CommandType == MilSimTags::Command_Repair)
		{
			const bool bStarted = LogisticsSubsystem->StartRepair(Units, Pending.Request.TargetVehicle, Pending.Request.IssuerFaction);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Instandsetzen %s"), *Pending.Id.ToString(), bStarted ? TEXT("gestartet") : TEXT("nicht moeglich"));
			continue;
		}
		// Versorgen (P6-M4): Ablauf im Logistiksystem (Aufsitzen, Depot, Verband, Rueckkehr ueber normale Fahrbefehle)
		if (Pending.Request.CommandType == MilSimTags::Command_Resupply)
		{
			const bool bStarted = LogisticsSubsystem->StartResupply(Units, Pending.Request.Vehicles, Pending.Request.TargetUnit, Pending.Request.IssuerFaction);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: Versorgen %s"), *Pending.Id.ToString(), bStarted ? TEXT("gestartet") : TEXT("nicht moeglich (kein Trupp mit Nachschubfahrzeug)"));
			continue;
		}
		// Laden/Entladen im Depot (P6-M3): Sofortbefehl an die befohlenen Fahrzeuge
		if (Pending.Request.CommandType == MilSimTags::Command_Load || Pending.Request.CommandType == MilSimTags::Command_Unload)
		{
			int32 Started = 0;
			for (const FMilVehicleId Vehicle : Pending.Request.Vehicles)
			{
				const FMilVehicleIdentity* Identity = VehicleSubsystem->GetStore().FindIdentity(Vehicle);
				Started += Identity && Identity->Faction == Pending.Request.IssuerFaction
					&& LogisticsSubsystem->StartLoading(Vehicle, Pending.Request.CommandType == MilSimTags::Command_Unload) ? 1 : 0;
			}
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %s fuer %d von %d Fahrzeugen"), *Pending.Id.ToString(), *Pending.Request.CommandType.ToString(),
				Started, Pending.Request.Vehicles.Num());
			continue;
		}
		// Feueranforderung (E-M8): Sofortbefehl ohne eigenen Auftrag - die Anfordernden behalten ihren laufenden Auftrag (E-M10)
		if (Pending.Request.CommandType == MilSimTags::Command_FireMission)
		{
			// Gewaehlte Waffe (K-M6): TargetUnit = Moerserschuetze bzw. TargetVehicle = Geschuetzfahrzeug, sonst automatisch
			// K7-3: nur Fahrzeuge gewaehlt - deren Besatzung fordert an
			if (Units.IsEmpty())
			{
				const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
				for (const FMilVehicleId Vehicle : Pending.Request.Vehicles)
				{
					const int32 v = VStore.IndexOf(Vehicle);
					if (v != INDEX_NONE && VStore.GetIdentities()[v].Faction == Pending.Request.IssuerFaction)
					{
						for (const FMilUnitId Seat : VStore.GetRuntimes()[v].Seats)
						{
							if (Seat.IsValid())
							{
								Units.Add(Seat);
							}
						}
					}
				}
			}
			const FString Shooter = CombatSubsystem->RequestFireMission(Pending.Request.IssuerFaction, Units, Pending.Request.TargetLocation, 0,
				Pending.Request.TargetUnit, Pending.Request.TargetVehicle, Pending.Request.ParameterTag == MilSimTags::Ammo_Smoke);
			UE_LOG(LogMilSimCommand, Log, TEXT("Feueranforderung auf %s: %s"), *Pending.Request.TargetLocation.ToCompactString(),
				Shooter.IsEmpty() ? TEXT("keine Steilfeuerwaffe erreichbar") : *Shooter);
			continue;
		}
		// Bewegungsbefehle: Fahrzeuge fahren (P5-M4), Eingestiegene fahren mit statt zu laufen; laufende Einstiege enden
		// Gliederungen (I-M1): aufgesessene Verbaende mit Doktrin (Kompanie und hoeher) zuerst nach Doktrin zerlegen; die Teilauftraege
		// fahren dann die Fahrzeuge (ExecuteOrder), statt dass der ganze Verband als ein Fahrzeugpulk faehrt
		FMilOrgId MountedChainOrg;
		const bool bMountedChain = MilSim::Orders::GetTraits(Pending.Request.CommandType).bIsOrder
			&& Units.ContainsByPredicate([this](FMilUnitId U) { return CrewSubsystem->IsMounted(U); })
			&& FindDoctrine(Pending.Request, Units, MountedChainOrg) != nullptr
			&& MilSim::CommandDelay::EchelonSeconds(OrganizationSubsystem->GetModel().FindOrg(MountedChainOrg)->Echelon) >= 10.f;
		if (!bMountedChain && (MilSim::Orders::GetTraits(Pending.Request.CommandType).bIsOrder || Pending.Request.CommandType == MilSimTags::Command_Stop))
		{
			ExecuteVehicleOrders(Pending.Request, Units);
			Units.RemoveAll([this](FMilUnitId U) { return CrewSubsystem->IsMounted(U); });
			CrewSubsystem->CancelTasks(Units);
			if (Units.IsEmpty())
			{
				continue;
			}
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Stop)
		{
			ExecuteStop(Units);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s Stopp fuer %d Einheiten"), *Pending.Id.ToString(), Units.Num());
			continue;
		}

		if (Pending.Request.CommandType == MilSimTags::Command_FormTeam)
		{
			ExecuteFormTeam(Units);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Reload)
		{
			ExecuteReload(Units);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_SetPosture)
		{
			ExecuteSetPosture(Units, Pending.Request.ParameterTag);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Attack)
		{
			ExecuteAttack(Units, Pending.Request.TargetUnit, Pending.Request.TargetVehicle);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_SetROE)
		{
			if (Pending.Request.bTemporaryROE)
			{
				ExecuteSetROE(Units, Pending.Request.ParameterTag);
			}
			else
			{
				ExecuteROECommand(Units, Pending.Request.ParameterTag);
			}
			continue;
		}
		const double OrderStart = FPlatformTime::Seconds();
		ExecuteOrder(Pending.Id, Pending.Request, Units);
		const double OrderMs = (FPlatformTime::Seconds() - OrderStart) * 1000.0;
		if (OrderMs > 100.0)
		{
			// Spieltest 2026-11-16 (Gefechtsbeginn haengt): lange Befehle sichtbar machen
			FVector OrderCentre = Pending.Request.TargetLocation;
			UnitSubsystem->GetStore().ComputeCentroid(Units, OrderCentre);
			UE_LOG(LogMilSimCommand, Warning, TEXT("Auftrag %s %s dauerte %.0f ms (%d Einheiten, %.0f m Weg)"), *Pending.Id.ToString(),
				*Pending.Request.CommandType.ToString(), OrderMs, Units.Num(), FVector::Dist2D(OrderCentre, Pending.Request.TargetLocation) / 100.0);
		}
		UE_LOG(LogMilSimCommand, Log, TEXT("Auftrag %s %s: %d Einheiten, Ziel %s"),
			*Pending.Id.ToString(), *Pending.Request.CommandType.ToString(), Units.Num(), *Pending.Request.TargetLocation.ToCompactString());
	}
}

void UMilCommandSubsystem::ExecuteMove(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const bool bFast = MilSim::Orders::GetTraits(Request.CommandType).bFast;
	const bool bSlow = MilSim::Orders::GetTraits(Request.CommandType).bSlow;	// dritte Gangart (UT-M4)
	const auto ParamsLookup = [this](FMilOrgId Org) { return FormationSubsystem->GetParamsForOrg(Org); };
	const auto Exists = [&Store](FMilUnitId Unit) { return Store.Contains(Unit); };

	// Haltungs-Policy (P4-M1): zum Bewegen aufstehen, sofern nicht "Haltung beibehalten" befohlen ist.
	// Langsame Gangart (UT-M4) heisst gedeckt - dann bleibt der Soldat gebueckt.
	if (Request.Options.PosturePolicy == EMilPosturePolicy::Auto)
	{
		const FGameplayTag MovePosture = bSlow ? MilSimTags::Posture_Kneeling.GetTag() : MilSimTags::Posture_Standing.GetTag();
		for (const FMilUnitId Unit : Units)
		{
			MilSim::Posture::Request(*Store.FindPostureMutable(Unit), MovePosture, *Store.FindStats(Unit));
		}
	}

	// Gemeinsame Geschwindigkeit = langsamste Einheit, damit die Gruppe zusammen ankommt
	float GroupSpeed = TNumericLimits<float>::Max();
	FVector Centroid = FVector::ZeroVector;
	for (const FMilUnitId Unit : Units)
	{
		const FMilUnitStats* Stats = Store.FindStats(Unit);
		// Haltung nach Abschluss eines laufenden Wechsels zaehlt (sonst waere die Gruppe waehrend des Wechsels "0")
		const float PostureFactor = MilSim::Posture::FindModifiers(*Stats, Store.FindPosture(Unit)->Target).SpeedFactor;
		// Drei Gangarten (UT-M4): langsam ist die halbe Marschgeschwindigkeit - gedeckt und leise.
		const float Base = bFast ? Stats->FastMoveSpeed : bSlow ? Stats->MoveSpeed * 0.5f : Stats->MoveSpeed;
		GroupSpeed = FMath::Min(GroupSpeed, Base * PostureFactor);
		Centroid += Store.FindTransform(Unit)->Location;
	}
	Centroid /= Units.Num();

	// Elemente: vollstaendig befehligte Verbaende (bewegen sich in Formation) und einzelne Einheiten
	struct FMoveElement
	{
		FMilUnitId Anchor;
		FVector2D Center = FVector2D::ZeroVector;
		MilSim::Formation::FExtent Extent;
	};
	TArray<FMoveElement> Elements;
	TArray<FMilUnitId> FormationUnits;
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Units, TopOrgs);
	for (const FMilOrgId Org : TopOrgs)
	{
		// Befohlener Verband loest sich aus der Formation seines Vorgesetzten, eigene Unterverbaende gliedern sich ein
		OrganizationSubsystem->TakeCommandOf(Org);
	}
	for (const FMilOrgId Org : TopOrgs)
	{
		const MilSim::Formation::FOrgFormation Formation = MilSim::Formation::ComputeOrgFormation(Model, Org, ParamsLookup, Exists);
		if (!Formation.Anchor.IsValid())
		{
			continue;
		}
		Elements.Add({ Formation.Anchor, Formation.Center, Formation.Extent });
		for (const TPair<FMilUnitId, FVector2D>& Pair : Formation.UnitOffsets)
		{
			FormationUnits.Add(Pair.Key);
		}
	}
	TArray<FMilUnitId> FreeUnits;
	for (const FMilUnitId Unit : Units)
	{
		if (!FormationUnits.Contains(Unit))
		{
			FreeUnits.Add(Unit);
			Elements.Add({ Unit });
		}
	}
	FormationSubsystem->SetDetached(FormationUnits, false);
	FormationSubsystem->SetDetached(FreeUnits, true);

	// Blickrichtung zum Ziel; Elemente nebeneinander, Einheitenschwerpunkt auf dem Ziel
	// Vorgegebene Front (Korrektur 2026-11-13: Ziehen mit der rechten Maustaste bzw. Strg + Mausrad) hat Vorrang
	const FVector ToTarget = (Request.TargetLocation - Centroid) * FVector(1.f, 1.f, 0.f);
	const float Facing = Request.bHasTargetYaw ? Request.TargetYaw
		: ToTarget.SizeSquared() > 1.f ? ToTarget.Rotation().Yaw : Store.FindTransform(Units[0])->Yaw;
	TArray<MilSim::Formation::FExtent> Extents;
	for (const FMoveElement& Element : Elements)
	{
		Extents.Add(Element.Extent);
	}
	FMilFormationParams GroupParams;
	GroupParams.Shape = EMilFormationShape::Line;
	GroupParams.Spacing = GetDefault<UMilSimSettings>()->FormationSpacing;
	TArray<FVector2D> ElementOffsets;
	MilSim::Formation::LayoutElements(GroupParams, Extents, ElementOffsets);
	FVector2D GroupCenter = FVector2D::ZeroVector;
	for (int32 i = 0; i < Elements.Num(); ++i)
	{
		GroupCenter += ElementOffsets[i] + Elements[i].Center;
	}
	GroupCenter /= FMath::Max(1, Elements.Num());

	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
	}
	OrderSubsystem->CreateOrder(CommandId, Request, Units, TopOrgs);

	// Alle Einheiten gehoeren zum Befehl; Folger erhalten keinen eigenen Pfad. Ein Bewegungsbefehl hebt Angriffsbefehle auf.
	for (const FMilUnitId Unit : Units)
	{
		Store.FindCombatMutable(Unit)->OrderedTarget = FMilUnitId();
		Store.FindCombatMutable(Unit)->FireAtRangeCm = FireAtRangeFor(Request, Unit);	// UT-M6, Variante UT-M8
		Store.FindPathMutable(Unit)->Reset();
		FMilUnitOrderState* Order = Store.FindOrderStateMutable(Unit);
		Order->CurrentCommand = CommandId;
		Order->CommandType = Request.CommandType;
		Order->State = MilSimTags::UnitState_Moving;
		Order->bHasTargetYaw = false;	// die Anker bekommen sie gleich; Folger richten sich nach ihrem Anker
	}

	// Tempo: Die Variante des Angriffs (UT-M3) schlaegt das taktische Profil (UT-M1). Wo sie nichts sagt, gilt
	// das Profil. Hier und nicht im Bewegungssystem, weil das Marschtempo des Verbandes genau hier entsteht -
	// einmal je Befehl statt je Einheit in jedem Takt.
	if (!Units.IsEmpty() && OrganizationSubsystem)
	{
		bool bVariantDecides = false;
		const float VariantFactor = MilSim::Tactical::VariantSpeedFactor(Request.Options.AttackVariant, bVariantDecides);
		if (bVariantDecides)
		{
			GroupSpeed *= VariantFactor;
		}
		else if (const UMilTacticalProfile* Profile = OrganizationSubsystem->GetProfileOfUnit(Units[0]))
		{
			GroupSpeed *= MilSim::Tactical::SpeedFactor(Profile->Aggression);
		}
		// Abstaende der Marschordnung (UT-M10): Der Gefechtsmarsch geht weit auseinander, der Strassenmarsch
		// dicht. Eingetragen wird es in dieselbe Einstellung, die der Spieler von Hand setzen kann (UT-M7) -
		// sie gilt also weiter, bis er oder eine neue Marschart sie aendert.
		if (Request.CommandType == MilSimTags::Command_Move || Request.CommandType == MilSimTags::Command_MoveFast
			|| Request.CommandType == MilSimTags::Command_MoveSlow)
		{
			const float Spacing = MilSim::March::SpacingFactor(Request.Options.MarchType);
			for (const FMilOrgId Org : TopOrgs)
			{
				FMilFormationAdjust Adjust = OrganizationSubsystem->GetModel().GetOrgFormationAdjust(Org);
				if (!FMath::IsNearlyEqual(Adjust.SpacingScale, Spacing))
				{
					Adjust.SpacingScale = Spacing;
					OrganizationSubsystem->GetModelMutable().SetOrgFormationAdjust(Org, Adjust);
					FormationSubsystem->MarkDirty();
				}
			}
		}
		// Marschart (UT-M10): Sie gilt nur fuer reine Marschauftraege - im Angriff entscheidet die
		// Angriffsvariante. Der Eilmarsch darf ueber die Marschgeschwindigkeit hinausgehen; die Erschoepfung
		// rechnet mit dem tatsaechlichen Tempo und zehrt darum von selbst mehr.
		if (Request.CommandType == MilSimTags::Command_Move || Request.CommandType == MilSimTags::Command_MoveFast
			|| Request.CommandType == MilSimTags::Command_MoveSlow)
		{
			GroupSpeed *= MilSim::March::SpeedFactor(Request.Options.MarchType);
		}
	}

	// Anker (Verbandsfuehrer bzw. Einzeleinheiten) bekommen Pfade
	for (int32 i = 0; i < Elements.Num(); ++i)
	{
		const FMilUnitId Anchor = Elements[i].Anchor;
		const FVector Goal = Request.TargetLocation + MilSim::Formation::RotateOffset(ElementOffsets[i] - GroupCenter, Facing);
		FMilUnitPath* Path = Store.FindPathMutable(Anchor);
		bool bCoarse = false;
		BuildPath(Store.FindTransform(Anchor)->Location, Goal, Path->Waypoints, MarchFilter(Request.Options.MarchType), &bCoarse);
		Path->RefinedUpTo = bCoarse ? 0 : INDEX_NONE;
		Store.FindOrderStateMutable(Anchor)->TargetLocation = Goal;
		// Blickrichtung am Ziel (S4-4): dieselbe, die auch die Vorschau zeigt. Die Folger stehen zum Anker, also
		// dreht sich mit ihm die ganze Aufstellung in die befohlene Richtung.
		Store.FindOrderStateMutable(Anchor)->TargetYaw = Facing;
		Store.FindOrderStateMutable(Anchor)->bHasTargetYaw = true;
		Store.FindMovementMutable(Anchor)->DesiredSpeed = GroupSpeed;
	}

	OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, Units);

#if ENABLE_DRAW_DEBUG
	DrawDebugCircle(GetWorld(), Request.TargetLocation + FVector(0, 0, 10), 150.f, 24, bFast ? FColor::Orange : FColor::Green,
		false, 1.5f, 0, 6.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
#endif
}

void UMilCommandSubsystem::ExecuteOrder(FMilCommandId CommandId, FMilCommandRequest Request, TConstArrayView<FMilUnitId> Units)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilOrderTypeTraits Traits = MilSim::Orders::GetTraits(Request.CommandType);
	// Feuerarten (T-M2) gelten nur fuer ihren Auftrag
	for (const FMilUnitId Unit : Units)
	{
		if (FMilUnitCombat* Combat = Store.FindCombatMutable(Unit))
		{
			Combat->FireMode = EMilFireMode::Normal;
			Combat->FireRadius = 0.f;
		}
	}

	// Ziele ergaenzen: Angriff auf eine Einheit -> deren Ort; Rueckzug ohne Ort -> vom Gegner weg
	if (Request.TargetUnit.IsValid() && Request.TargetLocation.IsZero())
	{
		if (const FMilUnitTransform* Target = Store.FindTransform(Request.TargetUnit))
		{
			Request.TargetLocation = Target->Location;
		}
	}
	if (Request.CommandType == MilSimTags::Command_Withdraw && Request.TargetLocation.IsZero())
	{
		Request.TargetLocation = ComputeWithdrawTarget(Units, Request.IssuerFaction);
	}

	// Befehlskette: Auftrag an genau einen Verband mit passender Doktrin -> Teilauftraege fuer die Unterverbaende
	FMilOrgId ChainOrg;
	if (const UMilDoctrineDefinition* Doctrine = FindDoctrine(Request, Units, ChainOrg))
	{
		ExecuteChain(CommandId, Request, Units, ChainOrg, *Doctrine);
		return;
	}

	// Teilauftrag einer Befehlskette an aufgesessene Soldaten (I-M1): ihre Fahrzeuge fahren
	if (Traits.bIsOrder && Units.ContainsByPredicate([this](FMilUnitId U) { return CrewSubsystem->IsMounted(U); }))
	{
		ExecuteVehicleOrders(Request, Units);
	}
	if (Request.CommandType == MilSimTags::Command_Withdraw && ExecuteWithdraw(CommandId, Request, Units))
	{
		return;	// gestaffeltes Ausweichen (UT-M9): die Teile haben eigene Auftraege bekommen
	}
	if (Traits.bMoves && MilSim::March::HasVanguard(Request.Options.MarchType)
		&& ExecuteMarchWithVanguard(CommandId, Request, Units))
	{
		return;	// Marsch mit Vorausgruppe (UT-M10)
	}
	if (Traits.bMoves)
	{
		ExecuteMove(CommandId, Request, Units);
	}
	else
	{
		// Auftrag ohne Marsch (Halten, Beobachten): anhalten, Auftrag gilt sofort als erreicht
		for (const FMilUnitId Unit : Units)
		{
			DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
		}
		TArray<FMilOrgId> TopOrgs;
		OrganizationSubsystem->GetModel().FindTopOrgsFullyCovered(Units, TopOrgs);
		OrderSubsystem->CreateOrder(CommandId, Request, Units, TopOrgs);
		for (const FMilUnitId Unit : Units)
		{
			if (Traits.bStopsMovement)
			{
				Store.FindPathMutable(Unit)->Reset();
				Store.FindMovementMutable(Unit)->DesiredSpeed = 0.f;
				Store.FindMovementMutable(Unit)->Velocity = FVector::ZeroVector;
			}
			FMilUnitOrderState* Order = Store.FindOrderStateMutable(Unit);
			Order->CurrentCommand = CommandId;
			Order->CommandType = Request.CommandType;
			Order->State = MilSimTags::UnitState_Idle;
			Order->TargetLocation = Store.FindTransform(Unit)->Location;
			Store.FindCombatMutable(Unit)->FireAtRangeCm = FireAtRangeFor(Request, Unit);	// UT-M6, Variante UT-M8
			OrderSubsystem->MarkArrived(CommandId, Unit);
			if (Traits.ArrivalPosture.IsValid())
			{
				MilSim::Posture::Request(*Store.FindPostureMutable(Unit), Traits.ArrivalPosture, *Store.FindStats(Unit));
			}
		}
		OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, Units);
	}

	// Einsatzregel und befohlenes Ziel fuer die Dauer des Auftrags
	if (Traits.ROE.IsValid())
	{
		ExecuteSetROE(Units, Traits.ROE);
	}
	// Handgranate (N-M4): die bis zu zwei naechsten Soldaten mit Handgranaten in Wurfweite werfen
	if (Request.CommandType == MilSimTags::Command_Grenade)
	{
		TArray<TPair<float, int32>> Throwers;
		for (const FMilUnitId Unit : Units)
		{
			const int32 Index = Store.IndexOf(Unit);
			if (Index != INDEX_NONE && Store.GetCombat()[Index].Grenades > 0)
			{
				Throwers.Add({ static_cast<float>(FVector::Dist2D(Store.GetTransforms()[Index].Location, Request.TargetLocation)), Index });
			}
		}
		Throwers.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
		int32 Thrown = 0;
		for (const TPair<float, int32>& Thrower : Throwers)
		{
			Thrown += Thrown < 2 && CombatSubsystem->ThrowGrenade(Thrower.Value, Request.TargetLocation) ? 1 : 0;
		}
		UE_LOG(LogMilSimCommand, Log, TEXT("Handgranate auf %s: %d Wuerfe"), *Request.TargetLocation.ToCompactString(), Thrown);
	}
	// Nebelhandgranate (Z-M2): der dem Ziel naechste Soldat mit Nebelhandgranate wirft
	if (Request.CommandType == MilSimTags::Command_Smoke)
	{
		TArray<TPair<float, int32>> Throwers;
		for (const FMilUnitId Unit : Units)
		{
			const int32 Index = Store.IndexOf(Unit);
			if (Index != INDEX_NONE && Store.GetCombat()[Index].SmokeGrenades > 0)
			{
				Throwers.Add({ static_cast<float>(FVector::Dist2D(Store.GetTransforms()[Index].Location, Request.TargetLocation)), Index });
			}
		}
		Throwers.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
		bool bThrown = false;
		for (int32 t = 0; t < Throwers.Num() && !bThrown; ++t)
		{
			bThrown = CombatSubsystem->ThrowSmoke(Throwers[t].Value, Request.TargetLocation);
		}
		UE_LOG(LogMilSimCommand, Log, TEXT("Nebelgranate auf %s: %s"), *Request.TargetLocation.ToCompactString(), bThrown ? TEXT("geworfen") : TEXT("niemand kann werfen"));
	}
	// Zusatzwaffe (E-M6): der naechste Soldat mit passender Zusatzwaffe und Bestand (Parameter = Waffenkategorie, leer = passend zum Ziel)
	if (Request.CommandType == MilSimTags::Command_Secondary)
	{
		const bool bVehicleTarget = Request.TargetVehicle.IsValid();
		TArray<TPair<float, int32>> Candidates;
		for (const FMilUnitId Unit : Units)
		{
			const int32 Index = Store.IndexOf(Unit);
			const FMilUnitSecondary* Secondary = Index != INDEX_NONE ? &Store.GetSecondary()[Index] : nullptr;
			if (Secondary && Secondary->Weapon && Secondary->Ammo > 0 && UMilCombatSubsystem::SecondaryFits(*Secondary->Weapon, bVehicleTarget, Request.ParameterTag))
			{
				Candidates.Add({ static_cast<float>(FVector::Dist2D(Store.GetTransforms()[Index].Location, Request.TargetLocation)), Index });
			}
		}
		Candidates.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
		FMilUnitId Used;
		for (const TPair<float, int32>& Candidate : Candidates)
		{
			if (CombatSubsystem->OrderSecondary(Candidate.Value, Request.TargetLocation, Request.TargetVehicle))
			{
				Used = Store.GetIdentities()[Candidate.Value].Id;
				break;
			}
		}
		if (Used.IsValid() && Store.FindSecondary(Used)->Phase == EMilSecondaryPhase::Approach)
		{
			FormationSubsystem->SetDetached({ Used }, true); // Pionier geht zum Ziel
		}
		UE_LOG(LogMilSimCommand, Log, TEXT("Zusatzwaffe (%s) auf %s%s: %s"), Request.ParameterTag.IsValid() ? *Request.ParameterTag.ToString() : TEXT("passend"),
			*Request.TargetLocation.ToCompactString(), bVehicleTarget ? TEXT(" (Fahrzeug)") : TEXT(""), Used.IsValid() ? *Used.ToString() : TEXT("kein Soldat"));
	}
	// Nahkampf (N-M5): Soldaten in Sturmentfernung stuermen auf den Gegner ein (aus der Formation geloest)
	if (Request.CommandType == MilSimTags::Command_CloseCombat)
	{
		TArray<FMilUnitId> Charging;
		const float ChargeDistance = GetDefault<UMilSimSettings>()->CloseCombat.ChargeDistance;
		for (const FMilUnitId Unit : Units)
		{
			if (CombatSubsystem->StartCloseCombat(Store.IndexOf(Unit), Request.TargetUnit, ChargeDistance))
			{
				Charging.Add(Unit);
			}
		}
		FormationSubsystem->SetDetached(Charging, true);
		UE_LOG(LogMilSimCommand, Log, TEXT("Nahkampf gegen %s: %d Soldaten stuermen"), *Request.TargetUnit.ToString(), Charging.Num());
	}
	// Niederhalten / Unterdruecken (T-M2)
	if (Request.CommandType == MilSimTags::Command_Suppress || Request.CommandType == MilSimTags::Command_Neutralize)
	{
		const bool bSuppress = Request.CommandType == MilSimTags::Command_Suppress;
		const FMilUnitTransform* TargetTransform = Store.FindTransform(Request.TargetUnit);
		for (const FMilUnitId Unit : Units)
		{
			FMilUnitCombat* Combat = Store.FindCombatMutable(Unit);
			Combat->FireMode = bSuppress ? EMilFireMode::Suppress : EMilFireMode::Neutralize;
			Combat->FireLocation = TargetTransform ? TargetTransform->Location : Request.TargetLocation;
			Combat->FireRadius = bSuppress ? UMilCombatSubsystem::SuppressAreaRadius : 0.f;
			// Erste Schuesse gestaffelt (nicht alle im selben Schritt)
			Combat->FireModeSeconds = bSuppress ? (Unit.Value % 10) * 0.1f : UMilCombatSubsystem::NeutralizeSeconds;
		}
	}
	if (Traits.bFocusTargetUnit && Request.TargetUnit.IsValid() && Store.CanAct(Request.TargetUnit))
	{
		for (const FMilUnitId Unit : Units)
		{
			FMilUnitCombat* Combat = Store.FindCombatMutable(Unit);
			Combat->OrderedTarget = Request.TargetUnit;
			// Neu bewerten, gestaffelt ueber 0,5 s (Taktiken erteilen solche Auftraege an viele Teile zugleich)
			Combat->SearchCooldown = FMath::Min(Combat->SearchCooldown, (Unit.Value % 10) * 0.05f);
		}
	}
}

FVector UMilCommandSubsystem::ComputeWithdrawTarget(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Faction) const
{
	// Vom Schwerpunkt der Gegner innerhalb von 600 m weg, 100 m weit; ohne Gegner: 100 m entgegen der Blickrichtung
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	FVector Center;
	if (!Store.ComputeCentroid(Units, Center))
	{
		return FVector::ZeroVector;
	}
	constexpr float SearchRadius = 60000.f;
	constexpr float Distance = 10000.f;
	FVector EnemySum = FVector::ZeroVector;
	int32 Enemies = 0;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (Store.GetIdentities()[i].Faction != Faction && MilSim::Health::CanAct(Store.GetHealth()[i])
			&& FVector::DistSquared2D(Store.GetTransforms()[i].Location, Center) <= FMath::Square(SearchRadius))
		{
			EnemySum += Store.GetTransforms()[i].Location;
			++Enemies;
		}
	}
	FVector Away = Enemies > 0 ? (Center - EnemySum / Enemies) : -FRotator(0.f, Store.FindTransform(Units[0])->Yaw, 0.f).Vector();
	Away.Z = 0.f;
	return Center + Away.GetSafeNormal() * Distance;
}

void UMilCommandSubsystem::CollectFormationOrgs(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles, TArray<FMilOrgId>& OutOrgs) const
{
	OutOrgs.Reset();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	if (!Units.IsEmpty())
	{
		Model.FindTopOrgsFullyCovered(Units, OutOrgs);
		return;
	}
	// Nur Fahrzeuge gewaehlt: gemeinsamer Verband der fuehrenden Gruppen
	FMilOrgId Common;
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const FMilVehicleIdentity* Identity = VehicleSubsystem->GetStore().FindIdentity(Vehicle);
		if (!Identity || !Identity->Org.IsValid())
		{
			continue;
		}
		if (!Common.IsValid())
		{
			Common = Identity->Org;
			continue;
		}
		// Vorfahren von Common, bis Identity->Org darunter liegt
		for (int32 Guard = 0; Guard < 64 && Common.IsValid(); ++Guard)
		{
			bool bBelow = false;
			for (FMilOrgId Org = Identity->Org; Org.IsValid(); )
			{
				if (Org == Common)
				{
					bBelow = true;
					break;
				}
				const FMilOrgNode* Node = Model.FindOrg(Org);
				Org = Node ? Node->Parent : FMilOrgId();
			}
			if (bBelow)
			{
				break;
			}
			const FMilOrgNode* CommonNode = Model.FindOrg(Common);
			Common = CommonNode ? CommonNode->Parent : FMilOrgId();
		}
	}
	if (Common.IsValid())
	{
		OutOrgs.Add(Common);
	}
}

void UMilCommandSubsystem::ExecuteSetFormation(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles, const FGameplayTag& Formation)
{
	if (!FormationSubsystem->FindDefinition(Formation))
	{
		UE_LOG(LogMilSimCommand, Warning, TEXT("Unbekannte Formation %s"), *Formation.ToString());
		return;
	}
	const bool bVehicle = FormationSubsystem->IsVehicleFormation(Formation);
	TArray<FMilOrgId> TopOrgs;
	CollectFormationOrgs(Units, Vehicles, TopOrgs);
	int32 Applied = 0;
	for (const FMilOrgId Org : TopOrgs)
	{
		if (!FormationSubsystem->IsFormationAllowed(Org, Formation))
		{
			continue; // Ebene erlaubt die Formation nicht (F-M1)
		}
		++Applied;
		OrganizationSubsystem->SetOrgFormation(Org, Formation, bVehicle);
		if (bVehicle)
		{
			// Stehende, fahrbereite Fahrzeuge stellen sich sofort in der neuen Form auf (Front = mittlere Blickrichtung)
			TArray<FMilVehicleId> OrgVehicles, Standing;
			OrganizationSubsystem->GetModel().CollectVehiclesRecursive(Org, OrgVehicles);
			FVector Center = FVector::ZeroVector, Facing = FVector::ZeroVector;
			for (const FMilVehicleId Vehicle : OrgVehicles)
			{
				const FMilVehicleTransform* Transform = VehicleSubsystem->GetStore().FindTransform(Vehicle);
				if (Transform && VehicleMovementSubsystem->CanDrive(Vehicle) && !VehicleMovementSubsystem->IsMoving(Vehicle))
				{
					Standing.Add(Vehicle);
					Center += Transform->Location;
					Facing += FRotator(0.f, Transform->Yaw, 0.f).Vector();
				}
			}
			FMilVehicleFormationOrder Order;
			if (!Standing.IsEmpty() && FormationSubsystem->GetVehicleFormationOrder(Org, Order))
			{
				Order.bStationaryOnly = false; // steht bereits: Plaetze direkt einnehmen
				VehicleMovementSubsystem->ExecuteFormationMove(Standing, Center / Standing.Num(), false, Order, 0.f, &Facing);
			}
		}
		else
		{
			TArray<FMilUnitId> OrgUnits;
			OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, OrgUnits);
			FormationSubsystem->SetDetached(OrgUnits, false);
		}
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("%s %s fuer %d von %d Verbaenden"), bVehicle ? TEXT("Fahrzeugformation") : TEXT("Formation"),
		*Formation.ToString(), Applied, TopOrgs.Num());
}

void UMilCommandSubsystem::ExecuteFormTeam(TConstArrayView<FMilUnitId> Units)
{
	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
	}
	const FMilOrgId NewOrg = OrganizationSubsystem->FormTeam(Units, GetDefault<UMilSimSettings>()->TeamEchelon);
	if (NewOrg.IsValid())
	{
		FormationSubsystem->SetDetached(Units, false);
	}
}

void UMilCommandSubsystem::ExecuteStop(TConstArrayView<FMilUnitId> Units)
{
	StopUnits(Units, EMilOrderExit::Stopped);
}

void UMilCommandSubsystem::StopUnits(TConstArrayView<FMilUnitId> Units, EMilOrderExit Exit)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (const FMilUnitId Unit : Units)
	{
		if (!Store.Contains(Unit))
		{
			continue;
		}
		DetachUnitFromCurrentCommand(Unit, Exit);
		Store.FindPathMutable(Unit)->Reset();
		FMilUnitMovement* Movement = Store.FindMovementMutable(Unit);
		Movement->DesiredSpeed = 0.f;
		Movement->Velocity = FVector::ZeroVector;
		FMilUnitOrderState* Order = Store.FindOrderStateMutable(Unit);
		Order->CurrentCommand = FMilCommandId();
		Order->CommandType = FGameplayTag();
		Order->State = MilSimTags::UnitState_Idle;
		Order->TargetLocation = Store.FindTransform(Unit)->Location;
		FMilUnitCombat* Combat = Store.FindCombatMutable(Unit);
		Combat->FireMode = EMilFireMode::Normal; // Niederhalten/Unterdruecken enden (T-M2)
		Combat->FireRadius = 0.f;
		Combat->OrderedTarget = FMilUnitId();
	}
}

void UMilCommandSubsystem::DetachUnitFromCurrentCommand(FMilUnitId Unit, EMilOrderExit Exit)
{
	const FMilUnitOrderState* Order = UnitSubsystem->GetStore().FindOrderState(Unit);
	if (Order && Order->CurrentCommand.IsValid())
	{
		OrderSubsystem->RemoveUnit(Order->CurrentCommand, Unit, Exit);
	}
}

void UMilCommandSubsystem::HandleOrderFinished(const FMilOrder& Order)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	// Varianten "bis Linie" und "angreifen und halten" (UT-M3): Am Ziel folgt ein weiterer Auftrag - halten
	// bzw. verteidigen. Nur bei erfuelltem Auftrag; wer abgebrochen hat, soll nicht auch noch Stellung beziehen.
	if (Order.Status == EMilOrderStatus::Succeeded && !Order.bIsChain)
	{
		const FGameplayTag FollowUp = MilSim::Tactical::VariantFollowUpCommand(Order.Options.AttackVariant);
		TArray<FMilUnitId> Arrived = Order.ArrivedUnits.IsEmpty() ? Order.Units : Order.ArrivedUnits;
		Arrived.RemoveAll([&Store](FMilUnitId Unit) { return !Store.CanAct(Unit); });
		if (FollowUp.IsValid() && !Arrived.IsEmpty())
		{
			FMilCommandRequest Next;
			Next.CommandType = FollowUp;
			Next.IssuerFaction = Order.IssuerFaction;
			Next.Units = Arrived;
			Next.TargetLocation = Order.TargetLocation;
			Next.bImmediate = true;	// kein Befehlsverzug: Der Verband handelt aus dem eigenen Auftrag heraus
			SubmitRequest(Next);
		}
	}
	// Ausweichen (UT-M9), Sicherungsring (UT-M12): Der Teil ist angekommen (oder hat einen neuen Befehl) -
	// er gehoert wieder in die Formation, sonst bleibt der Verband dauerhaft aufgeloest.
	// Der Auftrag des Verbandes selbst endet sofort, sobald die Teilauftraege seine Einheiten uebernehmen -
	// er darf das Eingliedern also nicht ausloesen. Nur das Ende eines Teilauftrags zaehlt, und das erkennt
	// man daran, dass er selbst keine Teilauftraege hat. (Erst stand hier der Typ des Auftrags - dann
	// gliederte der Sicherungsring, dessen Teile denselben Typ tragen, alle sofort wieder ein.)
	if (!WithdrawRejoin.IsEmpty() && Order.Children.IsEmpty())
	{
		TArray<FMilUnitId> Rejoin;
		for (const FMilUnitId Unit : Order.Units)
		{
			if (WithdrawRejoin.Remove(Unit) > 0 && Store.CanAct(Unit))
			{
				Rejoin.Add(Unit);
			}
		}
		if (!Rejoin.IsEmpty())
		{
			FormationSubsystem->SetDetached(Rejoin, false);
		}
	}
	// Abbruch (Bedingung, Kette abgebrochen): verbliebene Einheiten anhalten
	if (Order.Status == EMilOrderStatus::Aborted && !Order.RemainingUnits.IsEmpty())
	{
		StopUnits(Order.RemainingUnits, EMilOrderExit::Stopped);
	}
	else
	{
		// Erfuellt mit verbliebenen Einheiten (dauerhafte Kinder einer Kette): Auftrag an den Einheiten loesen
		for (const FMilUnitId Unit : Order.RemainingUnits)
		{
			FMilUnitOrderState* State = Store.FindOrderStateMutable(Unit);
			if (State && State->CurrentCommand == Order.Id)
			{
				State->CurrentCommand = FMilCommandId();
				State->CommandType = FGameplayTag();
			}
		}
	}
	// Meldung (D-M6): Auftrag erfuellt. Gescheitert und abgebrochen ab UT-M12 ebenfalls - vorher sah der
	// Spieler nur, dass sein Verband stehenblieb, und erfuhr den Grund nie. Teilauftraege einer Kette bleiben
	// stumm (bAbortHandledByParent): Dass ein Teil neu geplant wird, ist die Arbeit der Kette, keine Meldung.
	if (!Order.Orgs.IsEmpty() && !Order.Options.bAbortHandledByParent)
	{
		if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
		{
			if (Order.Status == EMilOrderStatus::Succeeded)
			{
				Reports->ReportOrg(Order.Orgs[0], TEXT("Auftrag erfuellt"));
			}
			else if (Order.Status == EMilOrderStatus::Failed || Order.Status == EMilOrderStatus::Aborted)
			{
				const TCHAR* Reason = MilSim::Orders::ResultText(Order.Result);
				const bool bFailed = Order.Status == EMilOrderStatus::Failed;
				if (FCString::Strlen(Reason) > 0)
				{
					Reports->ReportOrg(Order.Orgs[0], FString::Printf(TEXT("%s: %s"),
						bFailed ? TEXT("Auftrag gescheitert") : TEXT("Auftrag abgebrochen"), Reason), EMilReportKind::OrderFailed);
				}
				else if (bFailed)
				{
					// Ohne nennbaren Grund wird nur das Scheitern gemeldet. Abgeloest (der Spieler hat selbst
					// einen neuen Befehl gegeben) ist keine Meldung wert.
					Reports->ReportOrg(Order.Orgs[0], TEXT("Auftrag gescheitert"), EMilReportKind::OrderFailed);
				}
			}
		}
	}
	// Neuplanung: ein erforderlicher Teilauftrag ist gescheitert (alle Einheiten ausgefallen)
	if (Order.Parent.IsValid() && Order.Status == EMilOrderStatus::Failed && Order.bRequiredForParent)
	{
		Replan(Order);
	}
	// Neuplanung (D-M3): erforderlicher Teilauftrag endet mit mehr als halben Verlusten -> Reserve uebernimmt, bevor der Verbandsauftrag endet
	if (Order.Parent.IsValid() && Order.bRequiredForParent)
	{
		CommitReserve(Order.Parent, Order.TargetLocation);
	}
}

const UMilDoctrineDefinition* UMilCommandSubsystem::FindDoctrine(const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units, FMilOrgId& OutOrg) const
{
	if (Doctrines.IsEmpty())
	{
		return nullptr;
	}
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Units, TopOrgs);
	if (TopOrgs.Num() != 1)
	{
		return nullptr;
	}
	// Alle befohlenen Einheiten gehoeren zu diesem Verband, und er hat mindestens zwei Unterverbaende mit Einheiten
	TArray<FMilUnitId> OrgUnits;
	Model.CollectUnitsRecursive(TopOrgs[0], OrgUnits);
	for (const FMilUnitId Unit : Units)
	{
		if (!OrgUnits.Contains(Unit))
		{
			return nullptr;
		}
	}
	const FMilOrgNode* Node = Model.FindOrg(TopOrgs[0]);
	int32 ActiveChildren = 0;
	for (const FMilOrgId Child : Node->Children)
	{
		TArray<FMilUnitId> ChildUnits;
		Model.CollectUnitsRecursive(Child, ChildUnits);
		ActiveChildren += ChildUnits.ContainsByPredicate([this](FMilUnitId U) { return UnitSubsystem->GetStore().CanAct(U); }) ? 1 : 0;
	}
	if (ActiveChildren < 2)
	{
		return nullptr;
	}
	for (const UMilDoctrineDefinition* Doctrine : Doctrines)
	{
		if (Doctrine->OrderType == Request.CommandType && Doctrine->Echelons.HasTagExact(Node->Echelon))
		{
			OutOrg = TopOrgs[0];
			return Doctrine;
		}
	}
	return nullptr;
}

void UMilCommandSubsystem::ExecuteChain(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units, FMilOrgId Org, const UMilDoctrineDefinition& Doctrine)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
	}
	OrderSubsystem->CreateChainOrder(CommandId, Request, Units, Org);
	OrganizationSubsystem->TakeCommandOf(Org);
	// Verband traegt den Kettenauftrag; Unterverbaende erhalten danach ihre Teilauftraege (ueberschreiben)
	OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, MakeArrayView(Units.GetData(), Units.Num()));

	// Unterverbaende mit handlungsfaehigen Einheiten (Reihenfolge des Verbandes)
	TArray<FMilTacticalChild> Children;
	TMap<FMilOrgId, TArray<FMilUnitId>> ChildUnits;
	for (const FMilOrgId Child : Model.FindOrg(Org)->Children)
	{
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Child, Members);
		Members.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
		FVector Center;
		if (!Members.IsEmpty() && Store.ComputeCentroid(Members, Center))
		{
			Children.Add({ Child, Center, Model.FindOrg(Child)->DoctrineRole });
			ChildUnits.Add(Child, MoveTemp(Members));
		}
	}
	FVector ParentCenter;
	Store.ComputeCentroid(Units, ParentCenter);
	// Steuerungsmittel (D-M2): Streifen aus dem Auftrag bzw. Streifen der Fraktion, in dem das Ziel liegt; Ziel der Fraktion -> dessen Mitte
	FVector Target = Request.TargetLocation;
	FMilTacticalLane Lane;
	if (Request.LaneWidth > 0.f)
	{
		Lane = { true, Request.LaneStart, Request.LaneEnd, Request.LaneWidth };
	}
	else if (const UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>())
	{
		for (const FMilControlMeasure& Measure : Measures->GetAll())
		{
			if (Measure.Faction != Request.IssuerFaction || !MilSim::ControlMeasures::Contains(Measure, FVector2D(Request.TargetLocation)))
			{
				continue;
			}
			if (Measure.Type == EMilControlMeasureType::Boundary && !Lane.bValid)
			{
				Lane = { true, Measure.Points[0], Measure.Points[1], Measure.Size };
				UE_LOG(LogMilSimCommand, Log, TEXT("Befehlskette %s: Streifen %s"), *CommandId.ToString(), *Measure.Name);
			}
			else if (Measure.Type == EMilControlMeasureType::Objective)
			{
				Target = FVector(MilSim::ControlMeasures::Center(Measure), Request.TargetLocation.Z);
			}
		}
	}
	TArray<FMilTacticalTask> Tasks;
	MilSim::Tactics::Decompose(Children, ParentCenter, Target, Doctrine.Tasks, Doctrine.LateralSpacing, Doctrine.ReserveDistance, Lane, Tasks);

	OrderSubsystem->SetParentChecksSuspended(CommandId, true);
	// Kette fuer die Neuplanung merken (D-M3)
	FChainInfo& Chain = Chains.AddDefaulted_GetRef();
	Chain.Parent = CommandId;
	Chain.Org = Org;
	Chain.Template = Request;
	Chain.Forward = ((Target - ParentCenter) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
	Chain.ReserveDistance = Doctrine.ReserveDistance;
	for (const FMilTacticalTask& Task : Tasks)
	{
		Chain.Children.Add({ Task.Org, Task.Role, Task.TargetLocation, ChildUnits.FindRef(Task.Org).Num(), false });
	}
	for (const FMilTacticalTask& Task : Tasks)
	{
		FMilCommandRequest ChildRequest = Request;
		ChildRequest.CommandType = Task.OrderType;
		ChildRequest.Units = ChildUnits.FindRef(Task.Org);
		ChildRequest.TargetLocation = Task.TargetLocation;
		ChildRequest.LaneWidth = Task.Lane.bValid ? Task.Lane.Width : 0.f; // Teilstreifen fuer die naechste Ebene (D-M2)
		ChildRequest.LaneStart = Task.Lane.Start;
		ChildRequest.LaneEnd = Task.Lane.End;
		ChildRequest.Options.Abort = FMilOrderAbortConditions(); // Abbruchbedingungen gelten fuer den Verbandsauftrag
		ChildRequest.Options.bAbortHandledByParent = true;       // auch die Verlustgrenze des Profils (UT-M1)
		const FMilCommandId ChildId = CommandIdAllocator.Allocate<FMilCommandId>();
		ExecuteOrder(ChildId, ChildRequest, ChildRequest.Units);
		OrderSubsystem->LinkChild(CommandId, ChildId, Task.bRequired);
	}
	// Nicht eingeteilte Unterverbaende (I-M1: Fuehrung, StVersKp, Flugabwehr, Steilfeuer): folgen hinter der Reserve
	for (const FMilTacticalChild& Child : Children)
	{
		if (Tasks.ContainsByPredicate([&](const FMilTacticalTask& Task) { return Task.Org == Child.Org; }))
		{
			continue;
		}
		FMilCommandRequest FollowRequest = Request;
		FollowRequest.CommandType = MilSimTags::Command_Move;
		FollowRequest.Units = ChildUnits.FindRef(Child.Org);
		const FVector Behind = Target - Chain.Forward * (Doctrine.ReserveDistance * 1.5f);
		FollowRequest.TargetLocation = FVector::DistSquared2D(ParentCenter, Target) > FVector::DistSquared2D(Behind, Target) ? Behind : Child.Center;
		FollowRequest.LaneWidth = 0.f;
		FollowRequest.Options.Abort = FMilOrderAbortConditions();
		FollowRequest.Options.bAbortHandledByParent = true;	// Teilauftrag: der Verbandsauftrag entscheidet (UT-M1)
		const FMilCommandId FollowId = CommandIdAllocator.Allocate<FMilCommandId>();
		ExecuteOrder(FollowId, FollowRequest, FollowRequest.Units);
		OrderSubsystem->LinkChild(CommandId, FollowId, false);
	}
	// Direkte Einheiten des Verbandes (Fuehrung): halten bei der Unterstuetzung
	TArray<FMilUnitId> Direct;
	for (const FMilUnitId Unit : Model.FindOrg(Org)->Units)
	{
		if (Units.Contains(Unit))
		{
			Direct.Add(Unit);
		}
	}
	if (!Direct.IsEmpty())
	{
		FMilCommandRequest HoldRequest = Request;
		HoldRequest.CommandType = MilSimTags::Command_Hold;
		HoldRequest.Units = Direct;
		HoldRequest.Options.Abort = FMilOrderAbortConditions();
		HoldRequest.Options.bAbortHandledByParent = true;	// Teilauftrag: der Verbandsauftrag entscheidet (UT-M1)
		const FMilCommandId HoldId = CommandIdAllocator.Allocate<FMilCommandId>();
		ExecuteOrder(HoldId, HoldRequest, Direct);
		OrderSubsystem->LinkChild(CommandId, HoldId, false);
	}
	OrderSubsystem->SetParentChecksSuspended(CommandId, false);
	UE_LOG(LogMilSimCommand, Log, TEXT("Befehlskette %s: %s fuer %s in %d Teilauftraege zerlegt"), *CommandId.ToString(),
		*Request.CommandType.ToString(), *OrganizationSubsystem->GetOrgPath(Org), Tasks.Num());
}

void UMilCommandSubsystem::Replan(const FMilOrder& FailedChild)
{
	const FMilOrder* Parent = OrderSubsystem->FindOrder(FailedChild.Parent);
	if (!Parent || Parent->Type != MilSimTags::Command_Assault)
	{
		return;
	}
	// Angriff: Unterstuetzende Unterverbaende gehen selbst auf das Ziel vor (nicht erforderliche, noch aktive Kinder)
	const FMilCommandId ParentId = Parent->Id;
	const FMilCommandRequest Template = [&Parent]()
	{
		FMilCommandRequest R;
		R.IssuerFaction = Parent->IssuerFaction;
		R.TargetLocation = Parent->TargetLocation;
		R.TargetUnit = Parent->TargetUnit;
		R.Options = Parent->Options;
		R.Options.Abort = FMilOrderAbortConditions();
		R.Options.bAbortHandledByParent = true;	// Teilauftrag: der Verbandsauftrag entscheidet (UT-M1)
		return R;
	}();
	TArray<TPair<FMilCommandId, TArray<FMilUnitId>>> Supports;
	for (const FMilCommandId Child : Parent->Children)
	{
		const FMilOrder* ChildOrder = OrderSubsystem->FindOrder(Child);
		if (ChildOrder && !ChildOrder->bRequiredForParent && ChildOrder->Type == MilSimTags::Command_Defend && !ChildOrder->RemainingUnits.IsEmpty())
		{
			Supports.Add({ Child, ChildOrder->RemainingUnits });
		}
	}
	if (Supports.IsEmpty())
	{
		return;
	}
	OrderSubsystem->SetParentChecksSuspended(ParentId, true);
	for (const TPair<FMilCommandId, TArray<FMilUnitId>>& Support : Supports)
	{
		FMilCommandRequest Request = Template;
		Request.CommandType = MilSimTags::Command_Assault;
		Request.Units = Support.Value;
		const FMilCommandId NewId = CommandIdAllocator.Allocate<FMilCommandId>();
		ExecuteOrder(NewId, Request, Support.Value);
		OrderSubsystem->LinkChild(ParentId, NewId, true);
		UE_LOG(LogMilSimCommand, Log, TEXT("Neuplanung %s: Unterstuetzung %s geht vor (%s)"), *ParentId.ToString(), *Support.Key.ToString(), *NewId.ToString());
	}
	OrderSubsystem->SetParentChecksSuspended(ParentId, false);
	OrderSubsystem->CheckParent(ParentId);
}

int32 UMilCommandSubsystem::NumActiveCommands() const
{
	return OrderSubsystem->NumActiveOrders() + PendingCommands.Num();
}

void UMilCommandSubsystem::ExecuteRecon(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	FVector Centre;
	if (Units.IsEmpty() || !Store.ComputeCentroid(Units, Centre))
	{
		return;
	}
	// Ein Spaehtrupp geht nicht in einem Zug zum Ziel, sondern in Spruengen und beobachtet dazwischen.
	// AU-M4: Aufgesessen (Spaehwagen) weitere Spruenge im Fahrzeugtempo - beobachtet wird im Stand mit dem Mast.
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	float VehicleSpeed = 0.f;
	for (const FMilUnitId Unit : Units)
	{
		if (CrewSubsystem && Vehicles && CrewSubsystem->IsMounted(Unit))
		{
			const FMilVehicleId Vehicle = Vehicles->FindVehicleOfUnit(Unit);
			if (const UMilVehicleDefinition* Definition = Vehicle.IsValid() ? Vehicles->GetStore().FindDefinition(Vehicle) : nullptr)
			{
				VehicleSpeed = VehicleSpeed > 0.f ? FMath::Min(VehicleSpeed, Definition->Movement.CruiseSpeed) : Definition->Movement.CruiseSpeed;
			}
		}
	}
	const bool bMounted = VehicleSpeed > 0.f;
	TArray<FVector2D> Legs;
	MilSim::Missions::ReconLegs(FVector2D(Centre.X, Centre.Y), FVector2D(Request.TargetLocation.X, Request.TargetLocation.Y),
		bMounted ? MilSim::Missions::ReconLegMountedCm : MilSim::Missions::ReconLegCm, Legs);

	float Speed = 0.f;
	for (const FMilUnitId Unit : Units)
	{
		Speed = FMath::Max(Speed, Store.FindStats(Unit)->MoveSpeed);
	}
	Speed = bMounted ? VehicleSpeed : Speed;
	Speed = FMath::Max(Speed * MilSim::March::SpeedFactor(EMilMarchType::Covered), 1.f);
	// Ein neuer Aufklaerungsauftrag ersetzt einen laufenden derselben Soldaten
	ReconRuns.RemoveAll([&Units](const FReconRun& Run) { return Run.Units.ContainsByPredicate([&Units](FMilUnitId U) { return Units.Contains(U); }); });
	FReconRun& Run = ReconRuns.AddDefaulted_GetRef();
	Run.Id = CommandId;
	Run.Units = TArray<FMilUnitId>(Units.GetData(), Units.Num());
	Run.Faction = Request.IssuerFaction;
	Run.Start = FVector2D(Centre.X, Centre.Y);
	Run.Legs = Legs;
	Run.Target = FVector2D(Request.TargetLocation.X, Request.TargetLocation.Y);

	TArray<FMilOrgId> TopOrgs;
	OrganizationSubsystem->GetModel().FindTopOrgsFullyCovered(Units, TopOrgs);
	LaunchReconDrones(Run, TopOrgs);
	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
	}
	OrderSubsystem->CreateOrder(CommandId, Request, Units, TopOrgs);
	OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, MakeArrayView(Units.GetData(), Units.Num()));

	FVector2D From(Centre.X, Centre.Y);
	float At = 0.f;
	for (const FVector2D& Leg : Legs)
	{
		FMilCommandRequest Jump;
		Jump.IssuerFaction = Request.IssuerFaction;
		// Gehen, nicht kriechen: Die Deckung kommt aus der Marschart (verdeckter Marsch, 0,6). Mit
		// "gedeckt bewegen" zusammen kam der Spaehtrupp auf 0,2 m/s - in zwei Minuten 24 m.
		Jump.CommandType = MilSimTags::Command_Move;
		Jump.Units = TArray<FMilUnitId>(Units.GetData(), Units.Num());
		Jump.TargetLocation = FVector(Leg.X, Leg.Y, Request.TargetLocation.Z);
		Jump.bImmediate = true;
		Jump.Options = Request.Options;
		Jump.Options.MarchType = EMilMarchType::Covered;
		Jump.Options.bAbortHandledByParent = true;
		const FMilCommandId JumpId = QueueDelayed(Jump, At);
		if (JumpId.IsValid())
		{
			OrderSubsystem->LinkChild(CommandId, JumpId, false);
			ReconRuns.Last().Jumps.Add(JumpId);
		}
		// Der naechste Sprung beginnt erst, wenn dieser geschafft und beobachtet ist
		At += static_cast<float>(FVector2D::Distance(From, Leg)) / Speed + MilSim::Missions::ReconObserveSeconds;
		From = Leg;
	}
	// Unentdeckt bleiben (AU-M4): Feuer halten, bis der Trupp entdeckt ist
	ExecuteSetROE(Units, MilSimTags::ROE_HoldFire);
	GuideReconDrones(ReconRuns.Last());
	UE_LOG(LogMilSimCommand, Log, TEXT("Aufklaerung %s: %d Spruenge bis %s (%s), Beobachtungshalt %.0f s, Feuer halten"),
		*CommandId.ToString(), Legs.Num(), *Request.TargetLocation.ToCompactString(), bMounted ? TEXT("aufgesessen") : TEXT("zu Fuss"),
		MilSim::Missions::ReconObserveSeconds);
}

void UMilCommandSubsystem::UpdateRecon()
{
	if (ReconRuns.IsEmpty())
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const double Now = Perception ? Perception->GetTime() : 0.0;
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	// Gegnerische Fraktionen (fuer "entdeckt": sieht uns ein Gegner?)
	TArray<FGameplayTag> Factions;
	for (const FMilUnitIdentity& Identity : Store.GetIdentities())
	{
		Factions.AddUnique(Identity.Faction);
	}
	auto CancelJumps = [this](const FReconRun& Run)
	{
		PendingCommands.RemoveAll([&Run](const FPendingCommand& Pending) { return Run.Jumps.Contains(Pending.Id); });
	};
	for (int32 r = ReconRuns.Num() - 1; r >= 0; --r)
	{
		FReconRun& Run = ReconRuns[r];
		TArray<FMilUnitId> Active;
		bool bSuperseded = false;
		for (const FMilUnitId Unit : Run.Units)
		{
			if (!Store.CanAct(Unit))
			{
				continue;
			}
			Active.Add(Unit);
			const FMilUnitOrderState* Order = Store.FindOrderState(Unit);
			bSuperseded |= Order && Order->CurrentCommand.IsValid() && Order->CurrentCommand != Run.Id && !Run.Jumps.Contains(Order->CurrentCommand);
		}
		FVector Centre;
		if (Active.IsEmpty() || bSuperseded || !Store.ComputeCentroid(Active, Centre))
		{
			// Anderer Befehl (oder niemand mehr da): restliche Spruenge streichen, Einsatzregel wieder die des Verbandes
			CancelJumps(Run);
			RecallReconDrones(Run);
			for (const FMilUnitId Unit : Active)
			{
				ExecuteSetROE(MakeArrayView(&Unit, 1), Model.ResolveROE(Model.GetOrgOfUnit(Unit), MilSimTags::ROE_FireAtWill.GetTag()));
			}
			ReconRuns.RemoveAt(r);
			continue;
		}
		TArray<FMilOrgId> TopOrgs;
		Model.FindTopOrgsFullyCovered(Active, TopOrgs);
		const FMilOrgNode* TopNode = TopOrgs.IsEmpty() ? nullptr : Model.FindOrg(TopOrgs[0]);
		const FString Name = TopNode ? TopNode->Name : FString(TEXT("Spaehtrupp"));
		// Sichtweite des Trupps (Soldaten bzw. Fahrzeugoptik) - so weit werden Kontakte dem Trupp zugerechnet
		float Range = 0.f;
		for (const FMilUnitId Unit : Active)
		{
			Range = FMath::Max(Range, Store.FindStats(Unit)->Perception.SightRange);
			const FMilVehicleId Vehicle = Vehicles && CrewSubsystem->IsMounted(Unit) ? Vehicles->FindVehicleOfUnit(Unit) : FMilVehicleId();
			if (const UMilVehicleDefinition* Definition = Vehicle.IsValid() ? Vehicles->GetStore().FindDefinition(Vehicle) : nullptr)
			{
				Range = FMath::Max(Range, Definition->Perception.SightRange);
			}
		}
		// Drohnen folgen dem Trupp; ihr Blickfeld zaehlt fuer die Meldungen mit (AU-M5)
		GuideReconDrones(Run);
		TArray<TPair<FVector, float>> Eyes = { { Centre, Range } };
		for (const FMilVehicleId Drone : Run.Drones)
		{
			const int32 D = Vehicles ? Vehicles->GetStore().IndexOf(Drone) : INDEX_NONE;
			if (D != INDEX_NONE && Vehicles->GetStore().GetMotions()[D].bAirborne)
			{
				Eyes.Add({ Vehicles->GetStore().GetTransforms()[D].Location, Vehicles->GetStore().GetDefinitions()[D]->Perception.SightRange });
			}
		}
		auto InView = [&Eyes](const FVector& Where)
		{
			return Eyes.ContainsByPredicate([&Where](const TPair<FVector, float>& Eye) { return FVector::Dist2D(Where, Eye.Key) <= Eye.Value; });
		};
		// 1) Melden: neu gesichtete Gegner im Umkreis des Trupps bzw. seiner Drohnen, zusammengefasst
		if (const FMilContactList* Contacts = Perception ? Perception->FindContacts(Run.Faction) : nullptr)
		{
			int32 NewUnits = 0, NewVehicles = 0, IdentifiedVehicles = 0;
			FVector Sum = FVector::ZeroVector;
			TArray<const FMilContact*> Sorted;
			Contacts->GetSorted(Sorted);
			for (const FMilContact* Contact : Sorted)
			{
				if (Contact->Unit.IsValid() && !Run.ReportedUnits.Contains(Contact->Unit) && Contact->IsSeen(Now, MilSim::Missions::ReconReportFreshSeconds)
					&& InView(Contact->Location))
				{
					Run.ReportedUnits.Add(Contact->Unit);
					Sum += Contact->Location;
					++NewUnits;
				}
			}
			Contacts->GetSortedVehicles(Sorted);
			for (const FMilContact* Contact : Sorted)
			{
				if (Contact->Vehicle.IsValid() && !Run.ReportedVehicles.Contains(Contact->Vehicle) && Contact->IsSeen(Now, MilSim::Missions::ReconReportFreshSeconds)
					&& InView(Contact->Location))
				{
					Run.ReportedVehicles.Add(Contact->Vehicle);
					Sum += Contact->Location;
					++NewVehicles;
					IdentifiedVehicles += Contact->Level >= 2 ? 1 : 0;	// TA-M6
				}
			}
			if (NewUnits + NewVehicles > 0)
			{
				const FVector Where = Sum / static_cast<double>(NewUnits + NewVehicles);
				// TA-M6: Fahrzeuge nur so genau, wie sie erkannt sind
				const FString VehicleText = NewVehicles == 0 ? FString(TEXT("0 Fahrzeuge"))
					: IdentifiedVehicles == NewVehicles ? FString::Printf(TEXT("%d Fahrzeuge"), NewVehicles)
					: FString::Printf(TEXT("%d Fahrzeuge (%d identifiziert)"), NewVehicles, IdentifiedVehicles);
				const FString Text = FString::Printf(TEXT("%s meldet Feind: %d Soldaten, %s (%.0f m entfernt)"), *Name,
					NewUnits, *VehicleText, FVector::Dist2D(Where, Centre) / 100.0);
				if (Reports)
				{
					Reports->AddReport(Run.Faction, Text, Where, EMilReportKind::Contact);
				}
				++ReconContactReports;
				++ReconReportsByFaction.FindOrAdd(Run.Faction);
				UE_LOG(LogMilSimCommand, Log, TEXT("Aufklaerung %s: %s"), *Run.Id.ToString(), *Text);
			}
		}
		// 2) Entdeckt? Unter Feuer, als Ziel eines Gegners oder von einem Gegner gesehen (Soldat bzw. sein Fahrzeug)
		bool bDetected = false;
		for (const FMilUnitId Unit : Active)
		{
			bDetected |= Store.FindMorale(Unit)->Suppression > 0.2f;
		}
		const TConstArrayView<FMilUnitCombat> Combat = Store.GetCombat();
		const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
		for (int32 j = 0; j < Combat.Num() && !bDetected; ++j)
		{
			bDetected = Identities[j].Faction != Run.Faction && Combat[j].Target.IsValid() && Active.Contains(Combat[j].Target);
		}
		for (const FGameplayTag& Enemy : Factions)
		{
			const FMilContactList* EnemyContacts = Enemy != Run.Faction && Perception ? Perception->FindContacts(Enemy) : nullptr;
			for (int32 k = 0; EnemyContacts && k < Active.Num() && !bDetected; ++k)
			{
				const FMilVehicleId Vehicle = Vehicles && CrewSubsystem->IsMounted(Active[k]) ? Vehicles->FindVehicleOfUnit(Active[k]) : FMilVehicleId();
				const FMilContact* SeenVehicle = Vehicle.IsValid() ? EnemyContacts->FindVehicle(Vehicle) : nullptr;
				bDetected = EnemyContacts->IsSeen(Active[k], Now, 3.0) || (SeenVehicle && SeenVehicle->IsSeen(Now, 3.0));
			}
		}
		if (!bDetected)
		{
			continue;
		}
		// 3) Ausweichen: zurueck zum letzten Beobachtungshalt (bzw. zum Ausgangspunkt), zuegig, Feuer erwidern
		const FVector2D Here(Centre.X, Centre.Y);
		TArray<FVector2D> Halts = { Run.Start };
		Halts.Append(Run.Legs);
		int32 Nearest = 0;
		for (int32 k = 1; k < Halts.Num(); ++k)
		{
			Nearest = FVector2D::Distance(Halts[k], Here) < FVector2D::Distance(Halts[Nearest], Here) ? k : Nearest;
		}
		FVector2D Back = Halts[FMath::Max(0, Nearest - 1)];
		if (FVector2D::Distance(Back, Here) < 5000.0)
		{
			// Schon am Ausgangspunkt: 200 m weiter zurueck, weg vom Ziel
			const FVector2D Away = (Here - (Run.Legs.IsEmpty() ? Here : Run.Legs.Last())).GetSafeNormal();
			Back = Here + (Away.IsNearlyZero() ? FVector2D(-1.0, 0.0) : Away) * 20000.0;
		}
		CancelJumps(Run);
		RecallReconDrones(Run);
		ExecuteSetROE(Active, MilSimTags::ROE_FireAtWill);
		FMilCommandRequest Evade;
		Evade.IssuerFaction = Run.Faction;
		Evade.CommandType = MilSimTags::Command_Move;
		Evade.Units = Active;
		Evade.TargetLocation = FVector(Back.X, Back.Y, Centre.Z);
		Evade.bImmediate = true;
		Evade.Options.MarchType = EMilMarchType::Forced;
		QueueDelayed(Evade, 0.f);
		++ReconEvasions;
		const FString Text = FString::Printf(TEXT("%s entdeckt - weicht %.0f m aus"), *Name, FVector2D::Distance(Back, Here) / 100.0);
		if (Reports)
		{
			Reports->AddReport(Run.Faction, Text, Centre, EMilReportKind::PositionChange);
		}
		UE_LOG(LogMilSimCommand, Log, TEXT("Aufklaerung %s: %s"), *Run.Id.ToString(), *Text);
		ReconRuns.RemoveAt(r);
	}
}

void UMilCommandSubsystem::LaunchReconDrones(FReconRun& Run, TConstArrayView<FMilOrgId> TopOrgs)
{
	UMilDroneSubsystem* DroneSubsystem = GetWorld()->GetSubsystem<UMilDroneSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	if (!DroneSubsystem || !Vehicles)
	{
		return;
	}
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilVehicleId> Candidates;
	for (const FMilOrgId Org : TopOrgs)
	{
		Model.CollectVehiclesRecursive(Org, Candidates);
	}
	for (const FMilVehicleId Vehicle : Candidates)
	{
		const UMilVehicleDefinition* Definition = Vehicles->GetStore().FindDefinition(Vehicle);
		const int32 Index = Vehicles->GetStore().IndexOf(Vehicle);
		// Nur Aufklaerungsdrohnen: ohne Waffen, nicht verbrauchbar (Kampfdrohnen und FPV bleiben beim Befehl "Angreifen")
		if (!Definition || !Definition->Drone.bIsDrone || Definition->Drone.bExpendable || Definition->Drone.Rounds > 0
			|| Index == INDEX_NONE || Vehicles->GetStore().GetStates()[Index].bDestroyed)
		{
			continue;
		}
		// Bediener: ein Soldat des eigenen Trupps der Drohne, sonst einer der Aufklaerer
		TArray<FMilUnitId> TeamUnits;
		Model.CollectUnitsRecursive(Model.GetOrgOfVehicle(Vehicle), TeamUnits);
		TeamUnits.Append(Run.Units);
		const FMilUnitId* Operator = TeamUnits.FindByPredicate([&Store](FMilUnitId U) { return Store.CanAct(U); });
		if (!Operator)
		{
			continue;
		}
		if (!DroneSubsystem->Find(Vehicle) && !DroneSubsystem->Deploy(Vehicle, *Operator, nullptr, /*bFromGround*/ true))
		{
			continue;
		}
		Run.Drones.Add(Vehicle);
		UE_LOG(LogMilSimCommand, Log, TEXT("Aufklaerung %s: Drohne %s startet beim Trupp"), *Run.Id.ToString(), *Vehicle.ToString());
	}
}

void UMilCommandSubsystem::GuideReconDrones(const FReconRun& Run)
{
	UMilDroneSubsystem* DroneSubsystem = GetWorld()->GetSubsystem<UMilDroneSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (const FMilVehicleId Drone : Run.Drones)
	{
		const FMilDroneState* State = DroneSubsystem ? DroneSubsystem->Find(Drone) : nullptr;
		const FMilUnitTransform* Operator = State ? Store.FindTransform(State->Operator) : nullptr;
		const UMilVehicleDefinition* Definition = Vehicles ? Vehicles->GetStore().FindDefinition(Drone) : nullptr;
		if (!Operator || !Definition || State->Task == EMilDroneTask::Returning || State->Task == EMilDroneTask::Landing)
		{
			continue;
		}
		// Vor dem Trupp Richtung Ziel kreisen, innerhalb der Funkreichweite (Kreisbahn und etwas Reserve abgezogen)
		const FVector2D From(Operator->Location.X, Operator->Location.Y);
		const FVector2D ToTarget = Run.Target - From;
		const float Reach = Definition->Drone.ControlRange > 0.f
			? FMath::Max(0.f, Definition->Drone.ControlRange - UMilDroneSubsystem::LoiterRadius - 2000.f) : static_cast<float>(ToTarget.Size());
		const FVector2D Point = From + ToTarget.GetSafeNormal() * FMath::Min(static_cast<float>(ToTarget.Size()), Reach);
		const FVector Center(Point.X, Point.Y, Operator->Location.Z);
		if (State->Task != EMilDroneTask::Loiter || FVector::Dist2D(State->Center, Center) > 2000.f)
		{
			DroneSubsystem->Loiter(Drone, Center);
		}
	}
}

void UMilCommandSubsystem::RecallReconDrones(const FReconRun& Run)
{
	if (UMilDroneSubsystem* DroneSubsystem = GetWorld()->GetSubsystem<UMilDroneSubsystem>())
	{
		for (const FMilVehicleId Drone : Run.Drones)
		{
			DroneSubsystem->Recall(Drone);
		}
	}
}

bool UMilCommandSubsystem::ExecuteSecure(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units)
{
	// Sichern heisst nicht, dass alle an einem Punkt liegen: Die Posten stehen auf einem Ring um den Raum,
	// jeder mit eigenem Platz. Mit nur einem Soldaten gibt es keinen Ring - dann bleibt es beim Auftrag wie
	// bisher (hingehen, hinlegen, Feuer frei), und derselbe Weg traegt auch die Teilauftraege dieses Rings.
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	FVector Centre;
	if (Units.Num() < 2 || !Store.ComputeCentroid(Units, Centre))
	{
		return false;
	}
	// Der erste Posten liegt auf der Seite, von der der Verband kommt - dort hat der Spieler die Lage im
	// Blick. Ohne Richtung (der Verband steht schon im Raum) nach Osten, wie jede Vorgabe im Spiel.
	const FVector Approach = Centre - Request.TargetLocation;
	const float Facing = Approach.IsNearlyZero() ? 0.f
		: static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Approach.Y, Approach.X)));
	TArray<FVector2D> Posts;
	const float Radius = MilSim::Missions::SecureRadiusFor(Units.Num(), 0.f);
	MilSim::Missions::SecurePosts(FVector2D(Request.TargetLocation), Radius, Units.Num(), Facing, Posts);
	if (Posts.Num() != Units.Num())
	{
		return false;
	}

	TArray<FMilOrgId> TopOrgs;
	OrganizationSubsystem->GetModel().FindTopOrgsFullyCovered(Units, TopOrgs);
	// Wer auf seinem Posten liegt, darf nicht von der Formationsfuehrung auf seinen Sollplatz zurueckgezogen
	// werden (Lehre aus UT-M9). Eingegliedert wird jeder, wenn sein eigener Posten-Auftrag endet.
	FormationSubsystem->SetDetached(Units, true);
	for (const FMilUnitId Unit : Units)
	{
		WithdrawRejoin.Add(Unit);
		DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
	}
	OrderSubsystem->CreateOrder(CommandId, Request, Units, TopOrgs);
	OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, MakeArrayView(Units.GetData(), Units.Num()));

	for (int32 k = 0; k < Units.Num(); ++k)
	{
		FMilCommandRequest Post;
		Post.IssuerFaction = Request.IssuerFaction;
		Post.CommandType = MilSimTags::Command_Secure;	// derselbe Auftrag, nur fuer einen Mann: hingehen, hinlegen, Feuer frei
		Post.Units = { Units[k] };
		Post.TargetLocation = FVector(Posts[k].X, Posts[k].Y, Request.TargetLocation.Z);
		Post.bImmediate = true;
		Post.Options = Request.Options;
		Post.Options.bAbortHandledByParent = true;
		const FMilCommandId PostId = QueueDelayed(Post, 0.f);
		if (PostId.IsValid())
		{
			OrderSubsystem->LinkChild(CommandId, PostId, false);
		}
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Sichern %s: %d Posten auf einem Ring von %.0f m um %s"),
		*CommandId.ToString(), Posts.Num(), Radius / 100.f, *Request.TargetLocation.ToCompactString());
	return true;
}

void UMilCommandSubsystem::UpdateReserves()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	TArray<TPair<FMilCommandId, EMilCommitReason>, TInlineAllocator<2>> ToCommit;
	for (const TPair<FMilCommandId, FMilOrder>& Pair : OrderSubsystem->GetActiveOrders())
	{
		const FMilOrder& Order = Pair.Value;
		if (Order.Type != MilSimTags::Command_Reserve || Order.Options.ReserveTrigger.IsDefault())
		{
			continue;
		}
		FVector Centre;
		if (!Store.ComputeCentroid(Order.Units, Centre))
		{
			continue;
		}
		// Staerke des zu stuetzenden Verbandes: der naechste eigene Verband, der nicht die Reserve selbst ist
		float NeighbourStrength = -1.f;
		float Nearest = TNumericLimits<float>::Max();
		for (const TPair<FMilCommandId, FMilOrder>& Other : OrderSubsystem->GetActiveOrders())
		{
			if (Other.Key == Pair.Key || Other.Value.IssuerFaction != Order.IssuerFaction || Other.Value.Units.IsEmpty())
			{
				continue;
			}
			FVector OtherCentre;
			if (!Store.ComputeCentroid(Other.Value.Units, OtherCentre))
			{
				continue;
			}
			const float Distance = static_cast<float>(FVector::Dist2D(Centre, OtherCentre));
			if (Distance >= Nearest)
			{
				continue;
			}
			int32 Active = 0;
			for (const FMilUnitId Unit : Other.Value.Units)
			{
				Active += Store.CanAct(Unit) ? 1 : 0;
			}
			Nearest = Distance;
			NeighbourStrength = static_cast<float>(Active) / Other.Value.Units.Num();
		}
		// Abstand des naechsten gemeldeten Gegners
		float EnemyDistance = -1.f;
		if (const FMilContactList* Contacts = Perception ? Perception->FindContacts(Order.IssuerFaction) : nullptr)
		{
			if (const FMilContact* Enemy = Contacts->FindNearest(Centre, ReserveEnemyRange, Perception->GetTime(), 20.0,
				[&Store](FMilUnitId Unit) { return Store.CanAct(Unit); }))
			{
				EnemyDistance = static_cast<float>(FVector::Dist2D(Centre, Enemy->Location));
			}
		}
		const EMilCommitReason Reason = MilSim::Missions::ShouldCommitReserve(Order.Options.ReserveTrigger,
			NeighbourStrength, EnemyDistance, Order.ElapsedSeconds);
		if (Reason != EMilCommitReason::None)
		{
			ToCommit.Add({ Pair.Key, Reason });
		}
	}

	for (const TPair<FMilCommandId, EMilCommitReason>& Entry : ToCommit)
	{
		const FMilOrder* Order = OrderSubsystem->FindOrder(Entry.Key);
		if (!Order)
		{
			continue;
		}
		// Eingreifen heisst: in den Einsatzraum vorgehen und dort angreifen. Wo der liegt, hat der Spieler mit
		// dem Reservebefehl gesagt - der Zielort des Auftrags ist der Einsatzraum, nicht der Warteraum.
		FMilCommandRequest Commit;
		Commit.IssuerFaction = Order->IssuerFaction;
		Commit.CommandType = MilSimTags::Command_Assault;
		Commit.Units = Order->Units;
		Commit.TargetLocation = Order->TargetLocation;
		Commit.bImmediate = true;
		Commit.Options = Order->Options;
		Commit.Options.ReserveTrigger = FMilReserveTrigger();	// einmal eingesetzt, nicht erneut ausloesen
		Commit.Units.RemoveAll([&](FMilUnitId U) { return !UnitSubsystem->GetStore().CanAct(U); });
		if (Commit.Units.IsEmpty())
		{
			continue;
		}
		UE_LOG(LogMilSimCommand, Log, TEXT("Reserve %s greift ein: %s"), *Entry.Key.ToString(),
			MilSim::Missions::CommitReasonName(Entry.Value));
		if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
		{
			for (const FMilOrgId Org : Order->Orgs)
			{
				Reports->ReportOrg(Org, FString::Printf(TEXT("Reserve greift ein (%s)"),
					MilSim::Missions::CommitReasonName(Entry.Value)));
			}
		}
		SubmitRequest(Commit);
	}
}

bool UMilCommandSubsystem::ExecuteMarchWithVanguard(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units)
{
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Units, TopOrgs);
	if (TopOrgs.Num() != 1)
	{
		return false;	// nur fuer genau einen befehligten Verband
	}
	const FMilOrgNode* Node = Model.FindOrg(TopOrgs[0]);
	if (!Node || Node->Children.Num() < 2)
	{
		return false;	// ohne Unterverbaende gibt es keine Vorausgruppe
	}

	// Vorausgruppe: der erste Unterverband mit handlungsfaehigen Soldaten. Die uebrigen folgen so viel
	// spaeter, wie sie fuer den Abstand brauchen - das ist der Abstand, ohne einen zweiten Zeitgeber.
	TArray<FMilUnitId> Vanguard, Main;
	bool bHaveVanguard = false;
	for (const FMilOrgId Child : Node->Children)
	{
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Child, Members);
		Members.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
		if (Members.IsEmpty())
		{
			continue;
		}
		if (!bHaveVanguard)
		{
			Vanguard = MoveTemp(Members);
			bHaveVanguard = true;
		}
		else
		{
			Main.Append(Members);
		}
	}
	// Soldaten des Verbandsstabes marschieren mit der Hauptgruppe
	for (const FMilUnitId Unit : Units)
	{
		if (!Vanguard.Contains(Unit) && !Main.Contains(Unit))
		{
			Main.Add(Unit);
		}
	}
	if (Vanguard.IsEmpty() || Main.IsEmpty())
	{
		return false;
	}

	// Der Abstand entsteht, indem sich die Spitze absetzt: Sie bricht sofort auf und marschiert ohne die
	// Bremse der Marschart, die Hauptgruppe folgt kurz danach im befohlenen Tempo. Den Abstand allein ueber
	// die Wartezeit zu erzeugen (200 m geteilt durch das Marschtempo) hiesse, die Hauptgruppe fast zwei
	// Minuten stehen zu lassen - rechnerisch richtig, im Spiel unbrauchbar.
	const float Distance = MilSim::March::VanguardDistanceCm(Request.Options.MarchType);
	const float FollowSeconds = FMath::Min(Distance / 1000.f, MaxVanguardWaitSeconds);

	FMilCommandRequest Front = Request;
	Front.Units = Vanguard;
	Front.bImmediate = true;
	Front.Options.bAbortHandledByParent = true;
	Front.Options.MarchType = EMilMarchType::Cross;	// Spitze ohne Marschbremse: sie soll sich absetzen
	FMilCommandRequest Rear = Front;
	Rear.Units = Main;
	Rear.Options.MarchType = Request.Options.MarchType;

	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
	}
	OrderSubsystem->CreateOrder(CommandId, Request, Units, TopOrgs);
	OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, MakeArrayView(Units.GetData(), Units.Num()));
	const FMilCommandId FrontId = QueueDelayed(Front, 0.f);
	const FMilCommandId RearId = QueueDelayed(Rear, FollowSeconds);
	if (FrontId.IsValid()) { OrderSubsystem->LinkChild(CommandId, FrontId, false); }
	if (RearId.IsValid()) { OrderSubsystem->LinkChild(CommandId, RearId, false); }
	UE_LOG(LogMilSimCommand, Log, TEXT("%s mit Vorausgruppe: %d voraus, %d folgen nach %.0f s (Sollabstand %.0f m)"),
		MilSim::March::MarchName(Request.Options.MarchType), Vanguard.Num(), Main.Num(), FollowSeconds, Distance / 100.f);
	return true;
}

TSubclassOf<UNavigationQueryFilter> UMilCommandSubsystem::MarchFilter(EMilMarchType March)
{
	switch (March)
	{
	case EMilMarchType::Road:		return UMilNavFilter_MarchRoad::StaticClass();
	case EMilMarchType::Forced:		return UMilNavFilter_MarchRoad::StaticClass();	// Eilmarsch nimmt die Strasse, wo sie liegt
	case EMilMarchType::Covered:	return UMilNavFilter_MarchCovered::StaticClass();
	default:						return nullptr;	// Gelaende- und Gefechtsmarsch: der kuerzeste Weg
	}
}

void UMilCommandSubsystem::BuildPath(const FVector& Start, const FVector& Goal, TArray<FVector>& OutWaypoints,
	TSubclassOf<UNavigationQueryFilter> FilterClass, bool* bOutCoarse)
{
	if (bOutCoarse)
	{
		*bOutCoarse = false;
	}
	// Fernwegplanung (Spieltest-Befund S4-2, 2026-11-03: "Das Umgehen von Gewaessern funktioniert nur, wenn
	// sie schon nah am Wasser sind"): Das Navmesh entsteht nur um die Rufer, also um die eigenen Einheiten
	// und die Kamera. Ein Ziel 2 km weiter liegt auf keinem Netz; die Wegsuche scheiterte und der Rueckfall
	// nahm die gerade Linie - mitten durch den See (gemessen: 368 m im Wasser bei 2,4 km Luftlinie).
	// Die Fahrzeuge haben dafuer seit W-M3 das Kostenraster der Weltbeschreibung (Wasser gesperrt); die
	// Infanterie hatte es nicht. Die Feinplanung macht weiterhin das Navmesh, sobald die Kacheln da sind.
	auto CoarsePath = [this](const FVector& From, const FVector& To, TArray<FVector>& Out)
	{
		const UMilWorldSubsystem* Worlds = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
		return Worlds && (Worlds->IsStreaming() || Worlds->UsesNavInvokers())
			&& Worlds->FindCoarsePath(From, To, CoarsePathMaxSlopeDegrees, Out);
	};
	if (FVector::Dist2D(Start, Goal) > CoarsePathDistance)
	{
		TArray<FVector> Coarse;
		if (CoarsePath(Start, Goal, Coarse))
		{
			OutWaypoints.Append(Coarse);
			if (bOutCoarse)
			{
				*bOutCoarse = true;
			}
			return;
		}
	}
	MILSIM_PROFILE_COUNT(MilSim::Profiling::Get(GetWorld()), PathQueries, 1);
	TArray<FVector> Points;
	bool bPartial = false;
	if (MilSim::Navigation::FindPath(GetWorld(), Start, Goal, Points, TNumericLimits<double>::Max(), FilterClass, &bPartial))
	{
		// Teilweg in einer Welt mit Navmesh nur um die Rufer (Befund 2026-11-10): Das Navmesh entsteht noch oder
		// reicht nicht bis zum Ziel. Frueher endete der Weg dann an seinem Rand - ein Pioniertrupp blieb 5 bis
		// 13 m vor dem Bauplatz stehen. Jetzt fuehrt er bis zum Ziel, und der Rest wird unterwegs verfeinert.
		// Nur fuer Ziele auf der Karte und nicht ueber Wasser (das regelt der Zweig darunter).
		const UMilWorldSubsystem* PartialWorld = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
		if (bPartial && !Points.IsEmpty() && FVector::Dist2D(Points.Last(), Goal) > 100.f
			&& PartialWorld && PartialWorld->UsesNavInvokers() && PartialWorld->GetDescription()
			&& PartialWorld->GetDescription()->Contains(Goal) && WaterDistance(Points.Last(), Goal) <= 0.0)
		{
			OutWaypoints.Append(Points);
			OutWaypoints.Add(Goal);
			if (bOutCoarse)
			{
				*bOutCoarse = true;
			}
			return;
		}
		// Gewaesser (H2-M2): Weg endet am Ufer -> ueber Bruecke/Furt oder schwimmend (langsam), je nachdem was schneller ist
		if (!Points.IsEmpty() && FVector::Dist2D(Points.Last(), Goal) > 500.f)
		{
			const double Swim = WaterDistance(Points.Last(), Goal);
			if (Swim > 0.0)
			{
				double PathLength = 0.0;
				FVector Last = Start;
				for (const FVector& P : Points) { PathLength += FVector::Dist2D(Last, P); Last = P; }
				// Schwimmen kostet mehr als nur die verlorene Zeit: Es ist anstrengend, macht wehrlos und die
				// Ausruestung leidet. Deshalb ein eigener Aufschlag statt des blossen Tempoverhaeltnisses -
				// sonst war Schwimmen fast immer billiger als der Umweg ueber eine Bruecke, und die Soldaten
				// gingen schnurstracks ins Wasser (Spieltest 2026-10-27).
				const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
				const double SwimCost = PathLength + FVector::Dist2D(Last, Goal) + Swim * Settings->InfantrySwimCostFactor;
				TArray<FVector> Crossing;
				double CrossingCost = 0.0;
				const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
				if (Engineering && Engineering->PlanViaCrossing(Start, Goal, InfantryAgentRadius, InfantryAgentHeight, 0.f, nullptr, Crossing, &CrossingCost)
					&& CrossingCost < SwimCost)
				{
					OutWaypoints.Append(Crossing);
					return;
				}
				if (Settings->InfantryMaxSwimDistance > 0.f && Swim > Settings->InfantryMaxSwimDistance)
				{
					// Zu weit zum Schwimmen und keine Querung: Der Weg endet am Ufer. Lieber steht der Trupp
					// sichtbar am Wasser, als dass er unbemerkt hindurchtaucht.
					OutWaypoints.Append(Points);
					return;
				}
				Points.Add(Goal); // schwimmend ans Ziel
			}
		}
		OutWaypoints.Append(Points); // ohne Startpunkt
		return;
	}
	// Ziel nicht auf dem Navmesh (z. B. jenseits des Kartenrands, P4-M3): auf das Navmesh projizieren bzw. vom Start aus
	// bis kurz vor den Rand zurueckziehen - nie per direkter Linie vom Navmesh herunterlaufen
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation Projected;
		FVector Reachable = Goal;
		FVector Hit;
		if (Navigation->ProjectPointToNavigation(Goal, Projected, FVector(1000.f, 1000.f, 500.f)))
		{
			Reachable = Projected.Location;
		}
		else if (UNavigationSystemV1::NavigationRaycast(GetWorld(), Start, Goal, Hit))
		{
			Reachable = Hit + (Start - Hit).GetSafeNormal2D() * FMath::Min(100.f, static_cast<float>(FVector::Dist2D(Start, Hit)));
		}
		MILSIM_PROFILE_COUNT(MilSim::Profiling::Get(GetWorld()), PathQueries, 1);
		if (MilSim::Navigation::FindPath(GetWorld(), Start, Reachable, Points))
		{
			OutWaypoints.Append(Points);
			return;
		}
	}
	// Kein Navmesh und kein Weg darueber: lieber grob ueber das Kostenraster als schnurstracks durch den See
	{
		TArray<FVector> Coarse;
		if (CoarsePath(Start, Goal, Coarse))
		{
			OutWaypoints.Append(Coarse);
			if (bOutCoarse)
			{
				*bOutCoarse = true;
			}
			return;
		}
	}
	if (!bWarnedNoNavigation)
	{
		UE_LOG(LogMilSimMovement, Warning, TEXT("Kein Navigationspfad gefunden (Navmesh fehlt oder wird noch erzeugt) - direkte Linie als Rueckfall."));
		bWarnedNoNavigation = true;
	}
	OutWaypoints.Add(Goal);
	if (bOutCoarse)
	{
		*bOutCoarse = true;	// die Gerade wird unterwegs geprueft, sobald das Navmesh steht
	}
}

double UMilCommandSubsystem::WaterDistance(const FVector& A, const FVector& B) const
{
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
	if (!Water.IsValid() || !Surfaces || !Surfaces->HasVolumeWith(Water))
	{
		return 0.0;
	}
	const double Length = FVector::Dist2D(A, B);
	const int32 Samples = FMath::Clamp(FMath::CeilToInt(Length / 200.0), 1, 500);
	int32 Wet = 0;
	for (int32 k = 1; k <= Samples; ++k)
	{
		Wet += Surfaces->GetSurfaceAt(FMath::Lerp(A, B, static_cast<float>(k) / Samples)) == Water ? 1 : 0;
	}
	return Length * Wet / Samples;
}

void UMilCommandSubsystem::HandleUnitMovementFinished(FMilUnitId Unit)
{
	// Dauerhafte Auftraege (Verteidigen): Ankunft zaehlt, Einheit bleibt im Auftrag und bezieht die Haltung
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	if (const FMilUnitOrderState* Current = Store.FindOrderState(Unit); Current && Current->CurrentCommand.IsValid())
	{
		const FMilOrderTypeTraits Traits = MilSim::Orders::GetTraits(Current->CommandType);
		if (Traits.bPersistent)
		{
			OrderSubsystem->MarkArrived(Current->CurrentCommand, Unit);
			if (Traits.ArrivalPosture.IsValid() && Store.CanAct(Unit))
			{
				MilSim::Posture::Request(*Store.FindPostureMutable(Unit), Traits.ArrivalPosture, *Store.FindStats(Unit));
			}
			return;
		}
	}
	DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Arrived);
	if (FMilUnitOrderState* Order = UnitSubsystem->GetStoreMutable().FindOrderStateMutable(Unit))
	{
		Order->CurrentCommand = FMilCommandId();
		Order->CommandType = FGameplayTag();
	}
}

void UMilCommandSubsystem::HandleUnitRemoved(FMilUnitId Unit)
{
	DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Lost);
}

FGameplayTag UMilCommandSubsystem::GetActiveCommandType(FMilCommandId Command) const
{
	const FMilOrder* Found = OrderSubsystem->FindOrder(Command);
	return Found ? Found->Type : FGameplayTag();
}

void UMilCommandSubsystem::ExecuteReload(TConstArrayView<FMilUnitId> Units)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	int32 Started = 0;
	for (const FMilUnitId Unit : Units)
	{
		if (MilSim::Weapons::StartReload(*Store.FindWeaponStateMutable(Unit), *Store.FindWeaponStats(Unit)))
		{
			Store.FindWeaponStateMutable(Unit)->ReloadRemaining *= Store.FindExperience(Unit)->Factors.Reaction // Erfahrung (N-M2)
				* Store.FindTraining(Unit)->Craft.Reload;	// Handwerk (Kapitel AU)
			++Started;
		}
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Nachladen: %d von %d Einheiten"), Started, Units.Num());
}

void UMilCommandSubsystem::HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After)
{
	if (UnitSubsystem->GetStore().CanAct(Unit))
	{
		return;
	}
	DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Lost);
	if (FMilUnitOrderState* Order = UnitSubsystem->GetStoreMutable().FindOrderStateMutable(Unit))
	{
		Order->CurrentCommand = FMilCommandId();
		Order->CommandType = FGameplayTag();
	}
}

void UMilCommandSubsystem::ExecuteSetPosture(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Posture)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	int32 Changed = 0;
	for (const FMilUnitId Unit : Units)
	{
		Changed += MilSim::Posture::Request(*Store.FindPostureMutable(Unit), Posture, *Store.FindStats(Unit)) ? 1 : 0;
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Haltung %s: %d von %d Einheiten wechseln"), *Posture.ToString(), Changed, Units.Num());
}

void UMilCommandSubsystem::ExecuteAttack(TConstArrayView<FMilUnitId> Units, FMilUnitId Target, FMilVehicleId TargetVehicle)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (const FMilUnitId Unit : Units)
	{
		FMilUnitCombat* Combat = Store.FindCombatMutable(Unit);
		// Ein Angriffsbefehl hat genau ein Ziel: Soldat oder Fahrzeug
		Combat->OrderedTarget = Target;
		Combat->OrderedTargetVehicle = TargetVehicle;
		Combat->SearchCooldown = 0.f; // sofort neu bewerten (Sichtlinie)
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Angriff auf %s durch %d Einheiten"),
		TargetVehicle.IsValid() ? *TargetVehicle.ToString() : *Target.ToString(), Units.Num());
}

void UMilCommandSubsystem::ExecuteROECommand(TConstArrayView<FMilUnitId> Units, const FGameplayTag& ROE)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FMilOrganizationModel& Model = OrganizationSubsystem->GetModelMutable();
	const bool bInherit = ROE == MilSimTags::ROE_Inherit;
	TArray<FMilOrgId> Covered;
	Model.FindTopOrgsFullyCovered(Units, Covered);
	TSet<FMilUnitId> InCovered;
	TArray<FMilUnitId> Affected;
	for (const FMilOrgId Org : Covered)
	{
		Model.SetOrgROE(Org, bInherit ? FGameplayTag() : ROE);
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Org, Members);
		InCovered.Append(Members);
		Affected.Append(Members);
	}
	// Einzeln gewaehlte Soldaten (nicht in einem vollstaendig gewaehlten Verband): eigene Einstellung
	for (const FMilUnitId Unit : Units)
	{
		if (InCovered.Contains(Unit))
		{
			// Teil eines gewaehlten Verbandes: eigene Einstellungen darunter (Unterverband oder Soldat) bleiben, bis sie mit
			// "Uebernehmen" geloescht werden
			continue;
		}
		if (FMilUnitCombat* Combat = Store.FindCombatMutable(Unit))
		{
			Combat->bROEOverride = !bInherit;
			if (!bInherit)
			{
				Combat->ROE = ROE;
			}
			Affected.Add(Unit);
		}
	}
	RefreshROE(Affected);
	UE_LOG(LogMilSimCommand, Log, TEXT("Einsatzregel %s: %d Verbaende, %d Soldaten betroffen"), *ROE.ToString(), Covered.Num(), Affected.Num());
}

void UMilCommandSubsystem::RefreshROE(TConstArrayView<FMilUnitId> Units)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FGameplayTag Fallback = GetDefault<UMilSimSettings>()->DefaultROE.IsValid() ? GetDefault<UMilSimSettings>()->DefaultROE : MilSimTags::ROE_FireAtWill.GetTag();
	TArray<FMilUnitId, TInlineAllocator<64>> Hold, Free, Aimed;
	for (const FMilUnitId Unit : Units)
	{
		const FMilUnitCombat* Combat = Store.FindCombat(Unit);
		if (!Combat)
		{
			continue;
		}
		// Feuerdisziplin aus dem taktischen Profil (UT-M1): Sie tritt an die Stelle des Grundwerts aus den
		// Projekteinstellungen - eine eigene Regel des Soldaten oder seines Verbandes geht aber weiterhin vor.
		FGameplayTag UnitFallback = Fallback;
		if (const UMilTacticalProfile* Profile = OrganizationSubsystem->GetProfileOfUnit(Unit))
		{
			if (const FGameplayTag FromProfile = MilSim::Tactical::ROEFor(Profile->FireDiscipline); FromProfile.IsValid())
			{
				UnitFallback = FromProfile;
			}
		}
		const FGameplayTag Effective = Combat->bROEOverride ? Combat->ROE : Model.ResolveROE(Model.GetOrgOfUnit(Unit), UnitFallback);
		if (Effective == MilSimTags::ROE_Aimed)
		{
			Aimed.Add(Unit);	// dritte Stufe (UT-M6)
		}
		else
		{
			(Effective == MilSimTags::ROE_HoldFire ? Hold : Free).Add(Unit);
		}
	}
	if (!Hold.IsEmpty())
	{
		ExecuteSetROE(Hold, MilSimTags::ROE_HoldFire);
	}
	if (!Free.IsEmpty())
	{
		ExecuteSetROE(Free, MilSimTags::ROE_FireAtWill);
	}
	if (!Aimed.IsEmpty())
	{
		ExecuteSetROE(Aimed, MilSimTags::ROE_Aimed);
	}
}

void UMilCommandSubsystem::GetAvailableCommands(const FGameplayTag& Faction, TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles,
	FGameplayTagContainer& OutCommands) const
{
	OutCommands.Reset();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	bool bAnySoldier = false, bOnFoot = false, bMounted = false, bGrenade = false, bSmoke = false, bSecondary = false;
	TArray<FMilUnitId> Acting;
	for (const FMilUnitId Unit : Units)
	{
		const int32 Index = Store.IndexOf(Unit);
		if (Index == INDEX_NONE || Store.GetIdentities()[Index].Faction != Faction || !Store.CanAct(Unit))
		{
			continue;
		}
		Acting.Add(Unit);
		bAnySoldier = true;
		const bool bInVehicle = CrewSubsystem->IsInVehicle(Index);
		bMounted |= bInVehicle;
		bOnFoot |= !bInVehicle;
		bGrenade |= !bInVehicle && Store.GetCombat()[Index].Grenades > 0;
		bSmoke |= !bInVehicle && Store.GetCombat()[Index].SmokeGrenades > 0;
		const FMilUnitSecondary& Secondary = Store.GetSecondary()[Index];
		bSecondary |= !bInVehicle && Secondary.Weapon && Secondary.Ammo > 0 && !Secondary.Weapon->Secondary.bIndirect;
	}
	bool bOwnVehicle = false, bOccupied = false;
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const int32 Index = VStore.IndexOf(Vehicle);
		if (Index == INDEX_NONE || VStore.GetIdentities()[Index].Faction != Faction || VStore.GetStates()[Index].bDestroyed)
		{
			continue;
		}
		bOwnVehicle = true;
		for (const FMilUnitId Occupant : VStore.GetRuntimes()[Index].Seats)
		{
			if (Occupant.IsValid() && Store.CanAct(Occupant))
			{
				bOccupied = true;
				Acting.AddUnique(Occupant);
			}
		}
	}
	if (!bAnySoldier && !bOwnVehicle)
	{
		return;
	}
	// Bewegung und Auftraege: Soldaten oder Fahrzeuge
	for (const FGameplayTag Tag : { MilSimTags::Command_Move.GetTag(), MilSimTags::Command_MoveFast.GetTag(),
		MilSimTags::Command_MoveSlow.GetTag(), MilSimTags::Command_Stop.GetTag(),
		MilSimTags::Command_Assault.GetTag(), MilSimTags::Command_Defend.GetTag(), MilSimTags::Command_Hold.GetTag(), MilSimTags::Command_Observe.GetTag(),
		MilSimTags::Command_Withdraw.GetTag() })
	{
		OutCommands.AddTag(Tag);
	}
	if (bAnySoldier || bOccupied)
	{
		for (const FGameplayTag Tag : { MilSimTags::Command_Attack.GetTag(), MilSimTags::Command_SetROE.GetTag(), MilSimTags::Command_Suppress.GetTag(),
			MilSimTags::Command_Neutralize.GetTag() })
		{
			OutCommands.AddTag(Tag);
		}
	}
	if (bAnySoldier)
	{
		OutCommands.AddTag(MilSimTags::Command_Reload);
		OutCommands.AddTag(MilSimTags::Command_FormTeam);
	}
	if (bOnFoot)
	{
		OutCommands.AddTag(MilSimTags::Command_Occupy); // H-M2
		// GK-M2/GK-M3: Befehle im Graben, sobald jemand der Auswahl einen Grabenplatz hat
		if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
		{
			if (Acting.ContainsByPredicate([Engineering](FMilUnitId U) { return Engineering->HasTrenchPost(U); }))
			{
				OutCommands.AddTag(MilSimTags::Command_TrenchCover);
				OutCommands.AddTag(MilSimTags::Command_TrenchReady);
				OutCommands.AddTag(MilSimTags::Command_TrenchReverse);
				OutCommands.AddTag(MilSimTags::Command_TrenchBlock);
			}
		}
		OutCommands.AddTag(MilSimTags::Command_Fortify); // UT-M8: Gruppenstellung
		OutCommands.AddTag(MilSimTags::Command_AttachOrg); // D-M5
		OutCommands.AddTag(MilSimTags::Command_FormTaskForce);
		OutCommands.AddTag(MilSimTags::Command_RestoreOrg);
		OutCommands.AddTag(MilSimTags::Command_Assembly); // D-M3
		OutCommands.AddTag(MilSimTags::Command_Secure);
		OutCommands.AddTag(MilSimTags::Command_Recon);	// UT-M11
		OutCommands.AddTag(MilSimTags::Command_Rally);
		OutCommands.AddTag(MilSimTags::Command_Reserve);
		OutCommands.AddTag(MilSimTags::Command_Delay);
		OutCommands.AddTag(MilSimTags::Command_ClearBuilding); // H-M3
		OutCommands.AddTag(MilSimTags::Command_SetPosture);
		OutCommands.AddTag(MilSimTags::Command_CloseCombat);
		OutCommands.AddTag(MilSimTags::Command_Mount);
	}
	if (bGrenade)
	{
		OutCommands.AddTag(MilSimTags::Command_Grenade);
	}
	if (bSmoke)
	{
		OutCommands.AddTag(MilSimTags::Command_Smoke);
	}
	if (bSecondary)
	{
		OutCommands.AddTag(MilSimTags::Command_Secondary);
	}
	if (bMounted || bOccupied)
	{
		OutCommands.AddTag(MilSimTags::Command_Dismount);
		OutCommands.AddTag(MilSimTags::Command_SwitchSeat);
	}
	// Fahrzeugsysteme (A-M6): Zugfahrzeug bzw. Fahrzeugartillerie in der Auswahl
	{
		static const FGameplayTag TowCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Tow"), false);
		const FMilVehicleStore& SystemStore = VehicleSubsystem->GetStore();
		TArray<FMilVehicleId> Selected(Vehicles);
		for (const FMilUnitId Unit : Units) { Selected.AddUnique(CrewSubsystem->GetVehicleOf(Unit)); }
		for (const FMilVehicleId V : Selected)
		{
			const UMilVehicleDefinition* Def = SystemStore.FindDefinition(V);
			if (!Def)
			{
				continue;
			}
			if (Def->Category == EMilVehicleCategory::Land)
			{
				OutCommands.AddTag(MilSimTags::Command_Camouflage);	// TA-M2
				OutCommands.AddTag(MilSimTags::Command_Lights);	// NA-M4
			}
			if (Def->HasCapability(TowCap))
			{
				OutCommands.AddTag(MilSimTags::Command_Tow);
				OutCommands.AddTag(MilSimTags::Command_Unhitch);
			}
			static const FGameplayTag BridgeCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Bridge"), false);
			if (Def->HasCapability(BridgeCap))
			{
				OutCommands.AddTag(MilSimTags::Command_LayBridge);
				OutCommands.AddTag(MilSimTags::Command_RecoverBridge);
			}
			if (Def->FindSeat(MilSimTags::SeatRole_Driver) != INDEX_NONE
				&& Def->WeaponStations.ContainsByPredicate([](const FMilWeaponStationDef& S) { return S.Weapon && S.Weapon->Secondary.bIndirect; }))
			{
				OutCommands.AddTag(MilSimTags::Command_ToggleRelocate);
			}
		}
	}
	TArray<FMilOrgId> FormationOrgs;
	CollectFormationOrgs(Units, Vehicles, FormationOrgs);
	if (!FormationOrgs.IsEmpty())
	{
		OutCommands.AddTag(MilSimTags::Command_SetFormation);
	}
	// Hoehenstufe (C-M1): sobald ein Luftfahrzeug dabei ist (ausgewaehlt oder vom Verband gefuehrt)
	{
		const FMilVehicleStore& AirStore = VehicleSubsystem->GetStore();
		TArray<FMilVehicleId> AirCandidates(Vehicles);
		for (const FMilUnitId Unit : Units)
		{
			if (const FMilVehicleId Mounted = CrewSubsystem->GetVehicleOf(Unit); Mounted.IsValid())
			{
				AirCandidates.AddUnique(Mounted);
			}
		}
		for (const FMilVehicleId Vehicle : AirCandidates)
		{
			const int32 Index = AirStore.IndexOf(Vehicle);
			if (Index != INDEX_NONE && AirStore.GetDefinitions()[Index]->Category == EMilVehicleCategory::Air)
			{
				OutCommands.AddTag(MilSimTags::Command_SetAltitude);
				break;
			}
		}
	}
	if (bAnySoldier)
	{
		OutCommands.AddTag(MilSimTags::Command_Repair); // Ziel: eigenes beschaedigtes Fahrzeug (Rechtsklick)
	}
	if (bOnFoot)
	{
		OutCommands.AddTag(MilSimTags::Command_Build); // Bauwerke je nach Faehigkeit: GetBuildChoices im PlayerController
		FGameplayTagContainer Clearing;
		Clearing.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.MineClearing"), false));
		if (Acting.ContainsByPredicate([&](FMilUnitId U) { return UnitSubsystem->HasAnyAbility(U, Clearing); }))
		{
			OutCommands.AddTag(MilSimTags::Command_ClearLane);
		}
		FGameplayTagContainer Laying;
		Laying.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.MineLaying"), false));
		if (Acting.ContainsByPredicate([&](FMilUnitId U) { return UnitSubsystem->HasAnyAbility(U, Laying); }))
		{
			OutCommands.AddTag(MilSimTags::Command_LayMines);
		}
		FGameplayTagContainer Demolition;
		Demolition.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Demolition"), false));
		if (Acting.ContainsByPredicate([&](FMilUnitId U) { return UnitSubsystem->HasAnyAbility(U, Demolition); }))
		{
			OutCommands.AddTag(MilSimTags::Command_PlaceIED);
		}
		if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>(); Engineering && Engineering->HasRemoteIEDs(Faction))
		{
			OutCommands.AddTag(MilSimTags::Command_Detonate);
		}
		FGameplayTagContainer EOD;
		EOD.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.EOD"), false));
		if (Acting.ContainsByPredicate([&](FMilUnitId U) { return UnitSubsystem->HasAnyAbility(U, EOD); }))
		{
			OutCommands.AddTag(MilSimTags::Command_Defuse);
		}
		// Loeschen (KA-M10): Pioniere dabei und irgendwo brennt ein Gebaeude
		if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			Engineering && Engineering->NumBurning() > 0
			&& Acting.ContainsByPredicate([&](FMilUnitId U) { return UnitSubsystem->HasAnyAbility(U, UMilEngineeringSubsystem::FireFightingAbilities()); }))
		{
			OutCommands.AddTag(MilSimTags::Command_Extinguish);
		}
		// Kapitel BR: Sprengen (Sprengausbildung, eine intakte Bruecke gibt es), Instandsetzen (Pioniere, eine gesprengte)
		if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
		{
			FGameplayTagContainer Blasting = Demolition;
			Blasting.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Breaching"), false));
			if (Engineering->HasBridges(false) && Acting.ContainsByPredicate([&](FMilUnitId U) { return UnitSubsystem->HasAnyAbility(U, Blasting); }))
			{
				OutCommands.AddTag(MilSimTags::Command_DemolishBridge);
			}
			if (Engineering->HasBridges(true)
				&& Acting.ContainsByPredicate([&](FMilUnitId U) { return UnitSubsystem->HasAnyAbility(U, UMilEngineeringSubsystem::FireFightingAbilities()); }))
			{
				OutCommands.AddTag(MilSimTags::Command_RepairBridge);
			}
		}
	}
	if (LogisticsSubsystem->HasSupplyVehicles(Units, Vehicles))
	{
		OutCommands.AddTag(MilSimTags::Command_Resupply);
	}
	// Laden/Entladen (P6-M3): Fahrzeug mit Laderaum im Ladebereich eines eigenen Depots
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const FMilVehicleIdentity* Identity = VStore.FindIdentity(Vehicle);
		if (Identity && Identity->Faction == Faction && LogisticsSubsystem->CanLoadAt(Vehicle))
		{
			OutCommands.AddTag(MilSimTags::Command_Load);
			OutCommands.AddTag(MilSimTags::Command_Unload);
			break;
		}
	}
	TArray<UMilCombatSubsystem::FFireSupportOption> FireSupport;
	CombatSubsystem->CollectFireSupport(Faction, Acting, nullptr, FireSupport);
	if (!FireSupport.IsEmpty())
	{
		OutCommands.AddTag(MilSimTags::Command_FireMission);
	}
}

FString UMilCommandSubsystem::DescribeROE(FMilUnitId Unit) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilUnitCombat* Combat = Store.FindCombat(Unit);
	if (!Combat)
	{
		return FString();
	}
	const TCHAR* Name = Combat->ROE == MilSimTags::ROE_HoldFire ? TEXT("Feuer halten")
		: Combat->ROE == MilSimTags::ROE_Aimed ? TEXT("nur sichere Ziele") : TEXT("Feuer frei");
	if (Combat->bROEOverride)
	{
		return FString::Printf(TEXT("%s (eigene)"), Name);
	}
	const FMilOrgNode* Node = Model.FindOrg(Model.GetOrgOfUnit(Unit));
	return FString::Printf(TEXT("%s (%s)"), Name, Node && Node->ROE.IsValid() ? TEXT("Verband") : TEXT("uebernommen"));
}

void UMilCommandSubsystem::ExecuteSetROE(TConstArrayView<FMilUnitId> Units, const FGameplayTag& ROE)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const bool bHold = ROE == MilSimTags::ROE_HoldFire;
	for (const FMilUnitId Unit : Units)
	{
		FMilUnitCombat* Combat = Store.FindCombatMutable(Unit);
		Combat->ROE = ROE;
		if (bHold)
		{
			// Feuer einstellen hebt auch Angriffsbefehle auf
			Combat->OrderedTarget = FMilUnitId();
			Combat->Target = FMilUnitId();
		}
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Einsatzregel %s fuer %d Einheiten"), *ROE.ToString(), Units.Num());
}

int32 UMilCommandSubsystem::CountActive(FMilOrgId Org) const
{
	TArray<FMilUnitId> Members;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Members);
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	int32 Count = 0;
	for (const FMilUnitId U : Members)
	{
		Count += Store.CanAct(U) ? 1 : 0;
	}
	return Count;
}

FMilCommandId UMilCommandSubsystem::QueueDelayed(const FMilCommandRequest& Request, float DelaySeconds)
{
	TArray<FMilUnitId> Units;
	if (MilSim::Commands::Validate(Request, UnitSubsystem->GetStore(), Units) != EMilCommandRejectReason::None)
	{
		return FMilCommandId();
	}
	FPendingCommand& Pending = PendingCommands.AddDefaulted_GetRef();
	Pending.Id = CommandIdAllocator.Allocate<FMilCommandId>();
	Pending.Request = Request;
	Pending.Request.Units = MoveTemp(Units);
	Pending.ExecuteAtStep = CommandStep + FMath::CeilToInt(FMath::Max(0.f, DelaySeconds) * 20.f);
	return Pending.Id;
}

bool UMilCommandSubsystem::ExecuteWithdraw(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units)
{
	const EMilWithdrawVariant Variant = Request.Options.WithdrawVariant;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	FVector Centre;
	if (Units.Num() < 2 || !Store.ComputeCentroid(Units, Centre))
	{
		return false;
	}
	// Sammelpunkt des Verbandes (aus UT-M7): Er entscheidet mit, ob Durchsickern sich sammelt oder auseinandergeht
	TArray<FMilOrgId> TopOrgs;
	OrganizationSubsystem->GetModel().FindTopOrgsFullyCovered(Units, TopOrgs);
	FMilFormationAdjust Adjust;
	for (const FMilOrgId Org : TopOrgs)
	{
		const FMilFormationAdjust Candidate = OrganizationSubsystem->GetModel().GetOrgFormationAdjust(Org);
		if (Candidate.bHasRallyPoint)
		{
			Adjust = Candidate;
			break;
		}
	}
	const EMilWithdrawPattern Pattern = MilSim::Withdraw::PatternFor(Variant, Adjust.bHasRallyPoint);
	if (Pattern == EMilWithdrawPattern::Pack)
	{
		return false;	// alle zugleich und zusammen: der gewohnte Marschauftrag genuegt
	}

	// Ausweichrichtung und Querlage jedes Soldaten in der Reihe
	const FVector Target = Adjust.bHasRallyPoint && Pattern == EMilWithdrawPattern::Rally
		? FVector(Adjust.RallyPoint.X, Adjust.RallyPoint.Y, Request.TargetLocation.Z)
		: Request.TargetLocation;
	const FVector Forward = (Target - Centre).GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		return false;
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal2D();
	TArray<float> Lateral;
	Lateral.Reserve(Units.Num());
	for (const FMilUnitId Unit : Units)
	{
		const FMilUnitTransform* At = Store.FindTransform(Unit);
		Lateral.Add(At ? static_cast<float>(FVector::DotProduct(At->Location - Centre, Right)) : 0.f);
	}

	// Spreizung: beim Durchsickern doppelt so breit wie die Reihe selbst, sonst keine
	float Widest = 0.f;
	for (const float Value : Lateral)
	{
		Widest = FMath::Max(Widest, FMath::Abs(Value));
	}
	const float Spread = Variant == EMilWithdrawVariant::Infiltrate ? FMath::Max(4000.f, Widest * 4.f) : 0.f;

	TArray<FMilWithdrawStep> Steps;
	MilSim::Withdraw::PlanWithdraw(Lateral, Variant, Pattern, Spread, Steps);
	if (Steps.Num() != Units.Num())
	{
		return false;
	}

	// Jeder Teil bekommt seinen eigenen Auftrag: eigener Zielpunkt, eigene Wartezeit. Die deckenden Teile
	// bleiben so lange stehen, wo sie sind - ihr Auftrag wird erst spaeter faellig.
	// Wer einzeln geht, muss aus der Formation geloest sein - sonst zieht die Formationsfuehrung ihn auf
	// seinen Sollplatz zurueck, und der Einzelauftrag verpufft. Das galt auch fuer das gedeckte Ausweichen,
	// wo der Verband zusammenbleibt: Zusammenbleiben heisst gleiches Ziel, nicht gleicher Schritt.
	// Eingegliedert wird jeder wieder, wenn sein eigener Teilauftrag endet (HandleOrderFinished).
	FormationSubsystem->SetDetached(Units, true);
	for (const FMilUnitId Unit : Units)
	{
		WithdrawRejoin.Add(Unit);
	}
	// Der Rueckzug bleibt ein Auftrag des Verbandes, auch wenn die Teile einzeln gehen: Sonst hätte der
	// Spieler nur noch lauter Einzelbewegungen in der Anzeige und kein Ende des Auftrags.
	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, EMilOrderExit::Superseded);
	}
	OrderSubsystem->CreateOrder(CommandId, Request, Units, TopOrgs);
	OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, MakeArrayView(Units.GetData(), Units.Num()));
	// Gangart: Wer rennt, laeuft; wer sich verstecken will, bewegt sich gedeckt. Das **gedeckte** Ausweichen
	// gehoert nicht dazu - sein Schutz kommt vom haltenden Teil, nicht vom Kriechen (sonst kommt die Einheit
	// unter Feuer kaum vom Platz).
	const FGameplayTag MoveType = Variant == EMilWithdrawVariant::Covered || Variant == EMilWithdrawVariant::Infiltrate
		? FGameplayTag(MilSimTags::Command_MoveSlow)
		: MilSim::Withdraw::SpeedFactor(Variant) >= 1.f ? FGameplayTag(MilSimTags::Command_MoveFast) : FGameplayTag(MilSimTags::Command_Move);
	int32 Covering = 0;
	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		FMilCommandRequest Part;
		Part.IssuerFaction = Request.IssuerFaction;
		Part.CommandType = MoveType;
		Part.Units = { Units[Index] };
		Part.TargetLocation = Target + Right * Steps[Index].LateralOffsetCm;
		Part.bImmediate = true;	// kein Befehlsweg: der Verband loest sich aus dem eigenen Auftrag
		Part.Options = Request.Options;
		Part.Options.bAbortHandledByParent = true;
		const FMilCommandId PartId = QueueDelayed(Part, Steps[Index].DelaySeconds);
		if (PartId.IsValid())
		{
			OrderSubsystem->LinkChild(CommandId, PartId, false);
		}
		Covering += Steps[Index].bCovers ? 1 : 0;
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Ausweichen %s (%s, %s): %d Teile, davon %d mit Feuerschutz, Spreizung %.0f m"),
		*CommandId.ToString(), MilSim::Withdraw::VariantName(Variant), MilSim::Withdraw::PatternName(Pattern),
		Steps.Num(), Covering, Spread / 100.f);
	if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
	{
		for (const FMilOrgId Org : TopOrgs)
		{
			Reports->ReportOrg(Org, FString::Printf(TEXT("weicht aus (%s)"), MilSim::Withdraw::VariantName(Variant)));
		}
	}
	return true;
}

void UMilCommandSubsystem::UpdateDefencePositions()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	const double Now = Perception ? Perception->GetTime() : 0.0;
	TArray<TPair<FMilCommandId, FVector>, TInlineAllocator<2>> ToSwitch;
	for (const TPair<FMilCommandId, FMilOrder>& Pair : OrderSubsystem->GetActiveOrders())
	{
		const FMilOrder& Order = Pair.Value;
		if (!MilSim::Commands::IsDefensiveType(Order.Type)
			|| !MilSim::Defence::VariantSwitchesPositions(Order.Options.DefenceVariant))
		{
			continue;
		}
		const double* Last = LastPositionSwitch.Find(Pair.Key);
		if (Last && Now - *Last < SwitchCooldownSeconds)
		{
			continue;
		}
		// Mittlere Unterdrueckung der Soldaten, die noch handeln koennen: Einzelne Beinahetreffer sollen die
		// Stellung nicht raeumen, anhaltendes Feuer auf den Verband schon.
		float Sum = 0.f;
		int32 Active = 0;
		for (const FMilUnitId Unit : Order.Units)
		{
			if (Store.CanAct(Unit))
			{
				Sum += Store.FindMorale(Unit)->Suppression;
				++Active;
			}
		}
		if (Active <= 0 || Sum / Active < SwitchSuppression)
		{
			continue;
		}
		FVector Centre;
		if (!Store.ComputeCentroid(Order.Units, Centre))
		{
			continue;
		}
		// Weg vom naechsten gemeldeten Gegner; ohne Meldung hinter die eigene Front
		FVector Away = -FVector::ForwardVector;
		if (const FMilContactList* Contacts = Perception ? Perception->FindContacts(Order.IssuerFaction) : nullptr)
		{
			if (const FMilContact* Nearest = Contacts->FindNearest(Centre, SwitchBackCm * 4.f, Now, 20.0,
				[&Store](FMilUnitId Unit) { return Store.CanAct(Unit); }))
			{
				const FVector Direction = Centre - Nearest->Location;
				Away = Direction.IsNearlyZero() ? Away : Direction.GetSafeNormal2D();
			}
		}
		ToSwitch.Add({ Pair.Key, Centre + Away * SwitchBackCm });
	}

	for (const TPair<FMilCommandId, FVector>& Entry : ToSwitch)
	{
		const FMilOrder* Order = OrderSubsystem->FindOrder(Entry.Key);
		if (!Order)
		{
			continue;
		}
		FMilCommandRequest Request;
		Request.IssuerFaction = Order->IssuerFaction;
		Request.CommandType = Order->Type;
		Request.Units = Order->Units;
		Request.TargetLocation = Entry.Value;
		Request.Options = Order->Options;
		Request.bImmediate = true;	// der Wechsel ist die Entscheidung des Verbandes, kein neuer Befehl von oben
		Request.Units.RemoveAll([&](FMilUnitId U) { return !UnitSubsystem->GetStore().CanAct(U); });
		if (Request.Units.IsEmpty())
		{
			continue;
		}
		LastPositionSwitch.Add(Entry.Key, Perception ? Perception->GetTime() : 0.0);
		SubmitRequest(Request);
		if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
		{
			for (const FMilOrgId Org : Order->Orgs)
			{
				Reports->ReportOrg(Org, TEXT("wechselt die Stellung"));
			}
		}
		UE_LOG(LogMilSimCommand, Log, TEXT("Wechselstellung: Auftrag %s weicht nach %s aus"),
			*Entry.Key.ToString(), *Entry.Value.ToCompactString());
	}
	// Abgelaufene Einträge aufräumen, damit die Karte nicht mitwächst
	for (auto It = LastPositionSwitch.CreateIterator(); It; ++It)
	{
		if (!OrderSubsystem->FindOrder(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}

void UMilCommandSubsystem::ExecutePanelCommand(const FPendingCommand& Pending)
{
	const FMilCommandRequest& Request = Pending.Request;
	LastPanelReport.Faction = Request.IssuerFaction;
	LastPanelReport.Time = GetWorld()->GetTimeSeconds();
	if (Request.CommandType == MilSimTags::Command_FireSupport)
	{
		const FString Shooter = CombatSubsystem->RequestFireMission(Request.IssuerFaction, {}, Request.TargetLocation, Request.FireRounds,
			Request.TargetUnit, Request.TargetVehicle, Request.ParameterTag == MilSimTags::Ammo_Smoke, true);
		LastPanelReport.bAccepted = !Shooter.IsEmpty();
		LastPanelReport.Text = CombatSubsystem->GetLastFireMissionReport().Text;
	}
	else if (Request.CommandType == MilSimTags::Command_CeaseFire)
	{
		LastPanelReport.bAccepted = CombatSubsystem->CeaseFire(Request.IssuerFaction, Request.TargetUnit, Request.TargetVehicle);
		LastPanelReport.Text = LastPanelReport.bAccepted ? TEXT("Feuer eingestellt") : TEXT("Feuer einstellen: kein laufender Auftrag");
	}
	else if (Request.CommandType == MilSimTags::Command_AirStrike)
	{
		UMilAirSupportSubsystem* AirSupport = GetWorld()->GetSubsystem<UMilAirSupportSubsystem>();
		FString Reason = TEXT("keine Luftunterstuetzung");
		if (AirSupport && Request.SupportMissionId != INDEX_NONE)
		{
			// Erdkampfflugzeug ueber dem Gefechtsfeld: neues Ziel ("Anforderung, danach direkt", C-M4)
			const FMilAirMission* Mission = AirSupport->FindMission(Request.SupportMissionId);
			LastPanelReport.bAccepted = Mission && Mission->Faction == Request.IssuerFaction
				&& AirSupport->AssignTarget(Request.SupportMissionId, Request.TargetLocation, Request.TargetVehicle);
			Reason = TEXT("Einsatz nicht mehr ueber dem Gefechtsfeld oder ohne Waffen");
		}
		else if (AirSupport)
		{
			LastPanelReport.bAccepted = AirSupport->RequestStrike(Request.IssuerFaction, Request.TargetLocation, Request.TargetVehicle, &Reason) != INDEX_NONE;
		}
		const FMilAirSupportStock* Stock = AirSupport ? AirSupport->FindStock(Request.IssuerFaction) : nullptr;
		LastPanelReport.Text = !LastPanelReport.bAccepted ? FString::Printf(TEXT("Luftunterstuetzung: %s"), *Reason)
			: Request.SupportMissionId != INDEX_NONE ? FString(TEXT("Luftunterstuetzung: neues Ziel zugewiesen"))
			: FString::Printf(TEXT("Luftunterstuetzung angefordert, Anflug %.0f s"), Stock ? Stock->ApproachSeconds : 0.f);
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s: %s - %s"), *Pending.Id.ToString(), *Request.CommandType.ToString(), *LastPanelReport.Text);
	if (!LastPanelReport.bAccepted)
	{
		ReportImpossible(Request, *LastPanelReport.Text);
	}
}

void UMilCommandSubsystem::ReportImpossible(const FMilCommandRequest& Request, const TCHAR* Reason) const
{
	// TO-M3: Warnton fuer den Spieler, wenn sein Befehl nicht ausfuehrbar ist
	if (Request.IssuerFaction == GetDefault<UMilSimSettings>()->DefaultPlayerFaction)
	{
		if (UMilSoundSubsystem* Sound = GetWorld() ? GetWorld()->GetSubsystem<UMilSoundSubsystem>() : nullptr)
		{
			Sound->PlayUI(EMilUISound::Warning);
		}
	}
	UMilReportSubsystem* Reports = GetWorld() ? GetWorld()->GetSubsystem<UMilReportSubsystem>() : nullptr;
	if (!Reports || Request.IssuerFaction != GetDefault<UMilSimSettings>()->DefaultPlayerFaction)
	{
		return;
	}
	// Ort: das Ziel des Befehls, damit der Klick auf die Meldung dorthin springt. Der Name des Befehls steht
	// voran - "nicht ausfuehrbar" allein sagt dem Spieler nicht, welcher seiner Befehle gemeint ist.
	Reports->AddReport(Request.IssuerFaction,
		FString::Printf(TEXT("%s nicht ausfuehrbar: %s"), MilSim::Context::DisplayName(Request.CommandType), Reason),
		Request.TargetLocation, EMilReportKind::OrderImpossible);
}

void UMilCommandSubsystem::UpdateFlankThreats()
{
	const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>();
	if (!Perception || !Reports)
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const double Now = Perception->GetTime();
	// Was getan wird, erst nach der Schleife: Ein Befehl veraendert die laufenden Auftraege.
	struct FFlank { FMilOrgId Org; FVector Centre; FVector Enemy; TArray<FMilUnitId> Units; FGameplayTag Faction; FMilOrderOptions Options; };
	TArray<FFlank, TInlineAllocator<2>> Threats;
	TSet<FMilOrgId> StillThreatened;
	for (const TPair<FMilCommandId, FMilOrder>& Pair : OrderSubsystem->GetActiveOrders())
	{
		const FMilOrder& Order = Pair.Value;
		if (Order.Orgs.IsEmpty() || !Order.Orgs[0].IsValid() || Order.Units.IsEmpty())
		{
			continue;
		}
		const FMilOrgId Org = Order.Orgs[0];
		FVector Centre;
		if (!Store.ComputeCentroid(Order.Units, Centre))
		{
			continue;
		}
		// Blickrichtung des Verbandes: Mittel der Blickrichtungen seiner handlungsfaehigen Soldaten. Winkel
		// mitteln heisst Richtungen addieren - der Mittelwert von 350 und 10 Grad ist 0, nicht 180.
		FVector2D Sum = FVector2D::ZeroVector;
		for (const FMilUnitId Unit : Order.Units)
		{
			const int32 Index = Store.IndexOf(Unit);
			if (Index == INDEX_NONE || !Store.CanAct(Unit))
			{
				continue;
			}
			const float Yaw = FMath::DegreesToRadians(Store.GetTransforms()[Index].Yaw);
			Sum += FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw));
		}
		if (Sum.IsNearlyZero())
		{
			continue;
		}
		const float Facing = FMath::RadiansToDegrees(FMath::Atan2(Sum.Y, Sum.X));
		const FMilContactList* Contacts = Perception->FindContacts(Order.IssuerFaction);
		const FMilContact* Enemy = Contacts ? Contacts->FindNearest(Centre, FlankThreatRange, Now, FlankFreshSeconds,
			[&Store](FMilUnitId Unit) { return Store.CanAct(Unit); }) : nullptr;
		if (!Enemy || !MilSim::Reports::IsFlankThreat(Facing, FVector2D(Centre), FVector2D(Enemy->Location)))
		{
			continue;
		}
		StillThreatened.Add(Org);
		// Die Meldung kommt immer (mit Wiederholsperre), unabhaengig von der Reaktion: Auch ein Verband, der
		// sich selbst dreht, soll es dem Spieler sagen.
		const float Bearing = MilSim::Reports::ThreatBearing(Facing, FVector2D(Centre), FVector2D(Enemy->Location));
		Reports->ReportOrg(Org, Bearing >= 120.f ? TEXT("Gegner im Ruecken") : TEXT("Gegner in der Flanke"),
			EMilReportKind::FlankThreat);
		if (FlankReacted.Contains(Org))
		{
			continue;	// einmal je Bedrohung handeln, nicht in jedem Takt
		}
		FlankReacted.Add(Org);
		Threats.Add({ Org, Centre, Enemy->Location, Order.Units, Order.IssuerFaction, Order.Options });
	}
	// Vorbei: Der Verband darf auf die naechste Bedrohung wieder reagieren
	for (auto It = FlankReacted.CreateIterator(); It; ++It)
	{
		if (!StillThreatened.Contains(*It))
		{
			It.RemoveCurrent();
		}
	}

	for (const FFlank& Threat : Threats)
	{
		const UMilTacticalProfile* Profile = OrganizationSubsystem->GetEffectiveProfile(Threat.Org);
		const EMilFlankReaction Reaction = Profile ? Profile->FlankReaction : EMilFlankReaction::Report;
		if (Reaction == EMilFlankReaction::Report)
		{
			continue;	// die Meldung ist die Reaktion - der Spieler entscheidet
		}
		if (Reaction == EMilFlankReaction::Turn)
		{
			// Formation drehen heisst hier: Die Soldaten nehmen die Bedrohung ins Blickfeld (UT-M5) - damit
			// erkennen sie sie frueher und treffen besser. Ein marschierender Verband dreht sich im Gehen
			// wieder in seine Marschrichtung; das ist richtig so, der Marsch geht weiter.
			FMilUnitStore& Mutable = UnitSubsystem->GetStoreMutable();
			int32 Turned = 0;
			for (const FMilUnitId Unit : Threat.Units)
			{
				const int32 Index = Mutable.IndexOf(Unit);
				if (Index == INDEX_NONE || !Mutable.CanAct(Unit))
				{
					continue;
				}
				const FVector To = Threat.Enemy - Mutable.GetTransforms()[Index].Location;
				if (To.IsNearlyZero())
				{
					continue;
				}
				Mutable.GetTransformsMutable()[Index].Yaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)));
				++Turned;
			}
			Reports->ReportOrg(Threat.Org, TEXT("dreht sich zur Flanke"), EMilReportKind::PositionChange);
			UE_LOG(LogMilSimCommand, Log, TEXT("Flanke: Verband %s dreht %d Soldaten zur Bedrohung"),
				*OrganizationSubsystem->GetOrgPath(Threat.Org), Turned);
			continue;
		}
		// Ausweichen: weg von der Bedrohung, mit der Art des Ausweichens aus dem laufenden Auftrag
		const FVector Away = (Threat.Centre - Threat.Enemy).GetSafeNormal2D();
		FMilCommandRequest Request;
		Request.IssuerFaction = Threat.Faction;
		Request.CommandType = MilSimTags::Command_Withdraw;
		Request.Units = Threat.Units;
		Request.TargetLocation = Threat.Centre + (Away.IsNearlyZero() ? -FVector::ForwardVector : Away) * SwitchBackCm;
		Request.Options = Threat.Options;
		Request.bImmediate = true;	// Entscheidung des Verbandes, kein Befehl von oben
		Request.Units.RemoveAll([&](FMilUnitId U) { return !UnitSubsystem->GetStore().CanAct(U); });
		if (Request.Units.IsEmpty())
		{
			continue;
		}
		Reports->ReportOrg(Threat.Org, TEXT("weicht der Flanke aus"), EMilReportKind::PositionChange);
		UE_LOG(LogMilSimCommand, Log, TEXT("Flanke: Verband %s weicht nach %s aus"),
			*OrganizationSubsystem->GetOrgPath(Threat.Org), *Request.TargetLocation.ToCompactString());
		SubmitRequest(Request);
	}
}

void UMilCommandSubsystem::UpdateLinkLoss()
{
	UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>();
	if (!Reports)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	// Verbaende, deren Gefechtsstand ausgefallen ist (D-M5). Was der Verband dann tut, sagt sein Profil:
	// weitermachen (wie bisher), halten oder sich sammeln.
	TArray<FMilOrgId> Lost;
	for (const TPair<FMilOrgId, int32>& Pair : OutageUntil)
	{
		if (IsOrgInOutage(Pair.Key))
		{
			Lost.Add(Pair.Key);
		}
	}
	for (auto It = LinkLossHandled.CreateIterator(); It; ++It)
	{
		if (!Lost.Contains(*It))
		{
			It.RemoveCurrent();	// Verbindung wieder da: beim naechsten Ausfall erneut handeln
		}
	}
	for (const FMilOrgId Org : Lost)
	{
		if (LinkLossHandled.Contains(Org))
		{
			continue;
		}
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node)
		{
			continue;
		}
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Org, Members);
		Members.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U); });
		FVector Centre;
		if (Members.IsEmpty() || !Store.ComputeCentroid(Members, Centre))
		{
			continue;
		}
		LinkLossHandled.Add(Org);
		const UMilTacticalProfile* Profile = OrganizationSubsystem->GetEffectiveProfile(Org);
		const EMilNoContactBehavior Behavior = Profile ? Profile->NoContactBehavior : EMilNoContactBehavior::Continue;
		if (Behavior == EMilNoContactBehavior::Continue)
		{
			// Der Standard muss das bisherige Verhalten sein: weitermachen. Gemeldet wird es trotzdem - der
			// Spieler soll wissen, dass seine naechsten Befehle diesen Verband spaeter erreichen.
			Reports->ReportOrg(Org, TEXT("ohne Verbindung zum Gefechtsstand"), EMilReportKind::LinkLost);
			continue;
		}
		FMilCommandRequest Request;
		Request.IssuerFaction = Node->Faction;
		Request.Units = Members;
		Request.bImmediate = true;
		if (Behavior == EMilNoContactBehavior::Hold)
		{
			Request.CommandType = MilSimTags::Command_Hold;
			Request.TargetLocation = Centre;
			Reports->ReportOrg(Org, TEXT("ohne Verbindung, haelt die Stellung"), EMilReportKind::LinkLost);
		}
		else
		{
			// Sammeln beim naechsten Vorgesetzten, wenn es einen gibt - sonst bei sich selbst. Wer die
			// Verbindung verliert, sucht Anschluss nach oben, nicht irgendwohin.
			FVector Rally = Centre;
			if (Node->Parent.IsValid())
			{
				TArray<FMilUnitId> ParentMembers;
				Model.CollectUnitsRecursive(Node->Parent, ParentMembers);
				ParentMembers.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U) || Members.Contains(U); });
				FVector ParentCentre;
				if (!ParentMembers.IsEmpty() && Store.ComputeCentroid(ParentMembers, ParentCentre))
				{
					Rally = ParentCentre;
				}
			}
			Request.CommandType = MilSimTags::Command_Rally;
			Request.TargetLocation = Rally;
			Reports->ReportOrg(Org, TEXT("ohne Verbindung, sammelt"), EMilReportKind::LinkLost);
		}
		UE_LOG(LogMilSimCommand, Log, TEXT("Ohne Verbindung: Verband %s %s"), *OrganizationSubsystem->GetOrgPath(Org),
			Behavior == EMilNoContactBehavior::Hold ? TEXT("haelt") : TEXT("sammelt"));
		SubmitRequest(Request);
	}
}

void UMilCommandSubsystem::UpdateCohesion()
{
	UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>();
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	// Zusammenhalt (taktisches Profil): Faellt ein Soldat auf dem Marsch zurueck, wird die Spitze langsamer,
	// bis er wieder dran ist. Gebremst wird der Anker des Marsches - er traegt den Weg, die uebrigen folgen
	// ihm ueber die Formation. Einzelne Folger zu bremsen hiesse, gegen die Formationsfuehrung zu arbeiten.
	TSet<FMilUnitId> ShouldBeSlow;
	for (const TPair<FMilCommandId, FMilOrder>& Pair : OrderSubsystem->GetActiveOrders())
	{
		const FMilOrder& Order = Pair.Value;
		if (Order.Units.Num() < 3 || Order.Orgs.IsEmpty()
			|| !(Order.Type == MilSimTags::Command_Move || Order.Type == MilSimTags::Command_MoveFast
				|| Order.Type == MilSimTags::Command_MoveSlow))
		{
			continue;
		}
		const UMilTacticalProfile* Profile = OrganizationSubsystem->GetEffectiveProfile(Order.Orgs[0]);
		const EMilCohesion Cohesion = Profile ? Profile->Cohesion : EMilCohesion::Continue;
		if (Cohesion == EMilCohesion::Continue)
		{
			continue;
		}
		// Rueckstand am Abstand zum Ziel: Wer weiter weg ist, ist hinten. Das gilt ohne Richtung und ohne
		// Weglaenge - fuer einen gemeinsamen Marsch mit gemeinsamem Ziel reicht es.
		float Lead = TNumericLimits<float>::Max();
		float Rear = 0.f;
		int32 Lagging = 0;
		int32 Able = 0;
		for (const FMilUnitId Unit : Order.Units)
		{
			const FMilUnitTransform* Transform = Store.FindTransform(Unit);
			if (!Transform || !Store.CanAct(Unit))
			{
				continue;
			}
			++Able;
			const float Distance = static_cast<float>(FVector::Dist2D(Transform->Location, Order.TargetLocation));
			Lead = FMath::Min(Lead, Distance);
			Rear = FMath::Max(Rear, Distance);
		}
		if (Able < 3 || Rear - Lead < CohesionGapCm)
		{
			continue;
		}
		for (const FMilUnitId Unit : Order.Units)
		{
			const FMilUnitTransform* Transform = Store.FindTransform(Unit);
			if (Transform && Store.CanAct(Unit)
				&& static_cast<float>(FVector::Dist2D(Transform->Location, Order.TargetLocation)) - Lead >= CohesionGapCm)
			{
				++Lagging;
			}
		}
		if (!MilSim::Reports::WaitsForStragglers(Cohesion, Lagging, Able))
		{
			continue;
		}
		int32 Slowed = 0;
		for (const FMilUnitId Unit : Order.Units)
		{
			const FMilUnitTransform* Transform = Store.FindTransform(Unit);
			FMilUnitMovement* Movement = Store.FindMovementMutable(Unit);
			if (!Transform || !Movement || Movement->DesiredSpeed <= 0.f || !Store.CanAct(Unit))
			{
				continue;	// nur Anker haben ein eigenes Tempo; Folger werden von der Formation gefuehrt
			}
			if (static_cast<float>(FVector::Dist2D(Transform->Location, Order.TargetLocation)) - Lead >= CohesionGapCm)
			{
				continue;	// der Nachzuegler selbst geht weiter, so schnell er kann
			}
			ShouldBeSlow.Add(Unit);
			if (!CohesionSlowed.Contains(Unit))
			{
				CohesionSlowed.Add(Unit, Movement->DesiredSpeed);
				Movement->DesiredSpeed *= CohesionSlowFactor;
				++Slowed;
			}
		}
		if (Slowed > 0 && Reports)
		{
			Reports->ReportOrg(Order.Orgs[0], FString::Printf(TEXT("wartet auf %d Nachzuegler"), Lagging),
				EMilReportKind::Straggler);
		}
	}
	// Wieder geschlossen (oder Auftrag vorbei): befohlenes Tempo zurueck. Nur, wenn das Tempo seither
	// niemand anders gesetzt hat - sonst wuerde ein neuer Befehl ueberschrieben.
	for (auto It = CohesionSlowed.CreateIterator(); It; ++It)
	{
		if (ShouldBeSlow.Contains(It.Key()))
		{
			continue;
		}
		if (FMilUnitMovement* Movement = Store.FindMovementMutable(It.Key()))
		{
			if (FMath::IsNearlyEqual(Movement->DesiredSpeed, It.Value() * CohesionSlowFactor, 1.f))
			{
				Movement->DesiredSpeed = It.Value();
			}
		}
		It.RemoveCurrent();
	}
}

float UMilCommandSubsystem::FireAtRangeFor(const FMilCommandRequest& Request, FMilUnitId Unit) const
{
	// Die Feuereroeffnungsentfernung des Spielers (UT-M6) hat Vorrang. Sagt er nichts, legt die Variante der
	// Verteidigung sie fest: Wer hinter der Gelaendekante oder im Sicherungsauftrag liegt, feuert spaet, um
	// nicht auf grosse Entfernung zu verraten, wo er steht.
	if (Request.Options.FireAtRangeCm > 0.f)
	{
		return Request.Options.FireAtRangeCm;
	}
	if (!MilSim::Commands::IsDefensiveType(Request.CommandType))
	{
		return 0.f;
	}
	const float Factor = MilSim::Defence::VariantEngageRangeFactor(Request.Options.DefenceVariant);
	if (Factor >= 1.f)
	{
		return 0.f;	// volle Waffenreichweite wie bisher
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 Index = Store.IndexOf(Unit);
	return Index == INDEX_NONE ? 0.f : Store.GetWeaponStats()[Index].EffectiveRange * Factor;
}

void UMilCommandSubsystem::UpdateChains()
{
	for (int32 c = Chains.Num() - 1; c >= 0; --c)
	{
		FChainInfo& Chain = Chains[c];
		const FMilOrder* Parent = OrderSubsystem->FindOrder(Chain.Parent);
		if (!Parent || (Parent->Status != EMilOrderStatus::Active && Parent->Status != EMilOrderStatus::Pending))
		{
			Chains.RemoveAt(c);
			continue;
		}
		const bool bDelay = Chain.Template.CommandType == MilSimTags::Command_Delay;
		if (IsOrgInOutage(Chain.Org))
		{
			continue; // Gefechtsstand ausgefallen (D-M4): die Teile fuehren den letzten Auftrag weiter
		}
		for (FChainChild& Child : Chain.Children)
		{
			if (Child.bDone || Child.Initial <= 0 || (Child.Role != EMilTaskRole::Maneuver && Child.Role != EMilTaskRole::Sector))
			{
				continue;
			}
			const float Strength = static_cast<float>(CountActive(Child.Org)) / Child.Initial;
			auto Issue = [&](FMilOrgId Org, const FGameplayTag& Type, const FVector& Where)
			{
				TArray<FMilUnitId> Members;
				OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Members);
				const FMilUnitStore& Store = UnitSubsystem->GetStore();
				Members.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
				if (Members.IsEmpty())
				{
					return;
				}
				FMilCommandRequest Request = Chain.Template;
				Request.CommandType = Type;
				Request.Units = Members;
				Request.TargetLocation = Where;
				Request.LaneWidth = 0.f;
				Request.Options.Abort = FMilOrderAbortConditions();
				Request.Options.bAbortHandledByParent = true;	// Teilauftrag: der Verbandsauftrag entscheidet (UT-M1)
				const FMilCommandId Id = CommandIdAllocator.Allocate<FMilCommandId>();
				ExecuteOrder(Id, Request, Members);
				OrderSubsystem->LinkChild(Chain.Parent, Id, false);
				++Replans;
			};
			if (bDelay && Strength < 0.75f)
			{
				// Verzoegern: hinter die naechste Linie ausweichen und dort wieder verteidigen. Hat der Spieler
				// Phasenlinien gezogen (UT-M8), sind das seine Linien; sonst bleibt der feste Abstand.
				Child.bDone = true;
				FVector Back = Child.Target - Chain.Forward * (Chain.ReserveDistance * 2.f);
				if (const UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>())
				{
					TArray<FVector2D> Lines;
					for (const FMilControlMeasure& Measure : Measures->GetAll())
					{
						if (Measure.Type == EMilControlMeasureType::PhaseLine && Measure.Faction == Chain.Template.IssuerFaction)
						{
							Lines.Add(MilSim::ControlMeasures::Center(Measure));
						}
					}
					FVector2D Next;
					if (MilSim::Defence::NextDelayLine(Lines, FVector2D(Child.Target.X, Child.Target.Y),
						FVector2D(Chain.Forward.X, Chain.Forward.Y), Next))
					{
						Back = FVector(Next.X, Next.Y, Child.Target.Z);
					}
				}
				Issue(Child.Org, MilSimTags::Command_Delay, Back);
				if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
				{
					Reports->ReportOrg(Child.Org, TEXT("weicht aus"));
				}
				UE_LOG(LogMilSimCommand, Log, TEXT("Neuplanung %s: %s weicht aus (%.0f %%)"), *Chain.Parent.ToString(),
					*OrganizationSubsystem->GetOrgPath(Child.Org), Strength * 100.f);
				continue;
			}
			if (!bDelay && Strength < 0.5f)
			{
				// Reserve uebernimmt den Auftrag des geschwaechten Teils
				FChainChild* Reserve = Chain.Children.FindByPredicate([](const FChainChild& C) { return C.Role == EMilTaskRole::Reserve && !C.bDone; });
				if (!Reserve)
				{
					continue;
				}
				Child.bDone = true;
				Reserve->bDone = true;
				Reserve->Role = Child.Role;
				const FGameplayTag Type = Child.Role == EMilTaskRole::Sector ? MilSimTags::Command_Defend : MilSimTags::Command_Assault;
				Issue(Reserve->Org, Type, Child.Target);
				if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
				{
					Reports->ReportOrg(Reserve->Org, FString::Printf(TEXT("Reserve eingesetzt fuer %s"), *OrganizationSubsystem->GetOrgPath(Child.Org)));
				}
				UE_LOG(LogMilSimCommand, Log, TEXT("Neuplanung %s: Reserve %s uebernimmt fuer %s (%.0f %%)"), *Chain.Parent.ToString(),
					*OrganizationSubsystem->GetOrgPath(Reserve->Org), *OrganizationSubsystem->GetOrgPath(Child.Org), Strength * 100.f);
			}
		}
	}
}

void UMilCommandSubsystem::CommitReserve(FMilCommandId ParentId, const FVector& ChildTarget)
{
	FChainInfo* Chain = Chains.FindByPredicate([ParentId](const FChainInfo& C) { return C.Parent == ParentId; });
	if (!Chain || Chain->Template.CommandType == MilSimTags::Command_Delay || IsOrgInOutage(Chain->Org))
	{
		return;
	}
	FChainChild* Child = Chain->Children.FindByPredicate([&](const FChainChild& C)
		{ return !C.bDone && (C.Role == EMilTaskRole::Maneuver || C.Role == EMilTaskRole::Sector) && FVector::DistSquared2D(C.Target, ChildTarget) < FMath::Square(100.f); });
	FChainChild* Reserve = Chain->Children.FindByPredicate([](const FChainChild& C) { return C.Role == EMilTaskRole::Reserve && !C.bDone; });
	if (!Child || !Reserve || Child->Initial <= 0 || static_cast<float>(CountActive(Child->Org)) / Child->Initial >= 0.5f)
	{
		return;
	}
	TArray<FMilUnitId> Members;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Reserve->Org, Members);
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	Members.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
	if (Members.IsEmpty())
	{
		return;
	}
	Child->bDone = true;
	Reserve->bDone = true;
	Reserve->Role = Child->Role;
	FMilCommandRequest Request = Chain->Template;
	Request.CommandType = Child->Role == EMilTaskRole::Sector ? MilSimTags::Command_Defend : MilSimTags::Command_Assault;
	Request.Units = Members;
	Request.TargetLocation = Child->Target;
	Request.LaneWidth = 0.f;
	Request.Options.Abort = FMilOrderAbortConditions();
	Request.Options.bAbortHandledByParent = true;	// Teilauftrag: der Verbandsauftrag entscheidet (UT-M1)
	OrderSubsystem->SetParentChecksSuspended(ParentId, true);
	const FMilCommandId Id = CommandIdAllocator.Allocate<FMilCommandId>();
	ExecuteOrder(Id, Request, Members);
	OrderSubsystem->LinkChild(ParentId, Id, true);
	OrderSubsystem->SetParentChecksSuspended(ParentId, false);
	OrderSubsystem->CheckParent(ParentId);
	++Replans;
	UE_LOG(LogMilSimCommand, Log, TEXT("Neuplanung %s: Reserve %s uebernimmt fuer %s"), *ParentId.ToString(),
		*OrganizationSubsystem->GetOrgPath(Reserve->Org), *OrganizationSubsystem->GetOrgPath(Child->Org));
	if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
	{
		Reports->ReportOrg(Reserve->Org, FString::Printf(TEXT("Reserve eingesetzt fuer %s"), *OrganizationSubsystem->GetOrgPath(Child->Org)));
	}
}

bool UMilCommandSubsystem::IsOrgInOutage(FMilOrgId Org) const
{
	const int32* Until = OutageUntil.Find(Org);
	return Until && *Until > CommandStep;
}

float UMilCommandSubsystem::ComputeDelaySeconds(const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units) const
{
	const AMilScenarioSettingsActor* Scenario = AMilScenarioSettingsActor::Find(GetWorld());
	if (!Scenario || !Scenario->bCommandDelay || Request.bImmediate || Request.IssuerFaction != GetDefault<UMilSimSettings>()->DefaultPlayerFaction)
	{
		return 0.f;
	}
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Units, TopOrgs);
	if (TopOrgs.IsEmpty())
	{
		for (const FMilUnitId Unit : Units)
		{
			TopOrgs.AddUnique(Model.GetOrgOfUnit(Unit));
		}
	}
	float Delay = 0.f;
	for (const FMilOrgId Top : TopOrgs)
	{
		// Befehlsweg von der Wurzel bis zum befohlenen Verband; ausgefallene Gefechtsstaende verlaengern
		TArray<FGameplayTag> Echelons;
		float Outage = 0.f;
		for (FMilOrgId Org = Top; Org.IsValid(); )
		{
			const FMilOrgNode* Node = Model.FindOrg(Org);
			if (!Node)
			{
				break;
			}
			Echelons.Insert(Node->Echelon, 0);
			if (const int32* Until = OutageUntil.Find(Org); Until && *Until > CommandStep)
			{
				Outage = FMath::Max(Outage, (*Until - CommandStep) / 20.f);
			}
			Org = Node->Parent;
		}
		Delay = FMath::Max(Delay, MilSim::CommandDelay::PathSeconds(Echelons) + Outage);
	}
	// Fernmelde und ELOKA (A-M8): Stoeren verlaengert, Relais (Mast, Satellit) verkuerzt
	FVector Center;
	if (const UMilVehicleSystemsSubsystem* Systems = GetWorld()->GetSubsystem<UMilVehicleSystemsSubsystem>(); Systems && UnitSubsystem->GetStore().ComputeCentroid(Units, Center))
	{
		Delay *= Systems->GetCommandDelayFactor(Request.IssuerFaction, Center);
	}
	return Delay;
}

float UMilCommandSubsystem::GetPendingDelaySeconds(FMilOrgId Org) const
{
	TArray<FMilUnitId> Members;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Members);
	float Seconds = 0.f;
	for (const FPendingCommand& Pending : PendingCommands)
	{
		if (Pending.ExecuteAtStep > CommandStep && Pending.Request.Units.ContainsByPredicate([&](FMilUnitId U) { return Members.Contains(U); }))
		{
			Seconds = FMath::Max(Seconds, (Pending.ExecuteAtStep - CommandStep) / 20.f);
		}
	}
	return Seconds;
}

void UMilCommandSubsystem::UpdateCommandPosts()
{
	// Fuehrerwechsel erkennen: der bisherige Fuehrer ist ausgefallen -> Gefechtsstand faellt fuer OutageSeconds aus
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilOrgId> Stack(Model.GetRootOrgs());
	while (!Stack.IsEmpty())
	{
		const FMilOrgId Org = Stack.Pop(EAllowShrinking::No);
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node)
		{
			continue;
		}
		Stack.Append(Node->Children);
		const float Outage = MilSim::CommandDelay::OutageSeconds(Node->Echelon);
		if (Outage <= 0.f)
		{
			continue;
		}
		FMilUnitId& Last = LastCommanders.FindOrAdd(Org, Node->Commander);
		if (Last.IsValid() && Last != Node->Commander && !Store.CanAct(Last))
		{
			OutageUntil.Add(Org, CommandStep + FMath::CeilToInt(Outage * 20.f));
			UE_LOG(LogMilSimCommand, Log, TEXT("Gefechtsstand %s ausgefallen (%.0f s, Stellvertreter %s)"), *OrganizationSubsystem->GetOrgPath(Org), Outage,
				*Node->Commander.ToString());
			if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
			{
				Reports->ReportOrg(Org, FString::Printf(TEXT("Gefechtsstand ausgefallen, Stellvertreter fuehrt (%.0f s)"), Outage));
			}
		}
		Last = Node->Commander;
	}
	// Gefechtsstand im Fahrzeug (A-M8, Kommando-Lkw): zerstoert -> Ausfall des naechsthoeheren Gefechtsstands
	static const FGameplayTag PostCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.CommandPost"), false);
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Def = VStore.GetDefinitions()[v];
		const FMilVehicleId Id = VStore.GetIdentities()[v].Id;
		if (!Def || !Def->HasCapability(PostCap) || !VStore.GetStates()[v].bDestroyed || LostCommandPosts.Contains(Id))
		{
			continue;
		}
		LostCommandPosts.Add(Id);
		for (FMilOrgId Org = VStore.GetIdentities()[v].Org; Org.IsValid(); Org = Model.FindOrg(Org) ? Model.FindOrg(Org)->Parent : FMilOrgId())
		{
			const FMilOrgNode* Node = Model.FindOrg(Org);
			const float Outage = Node ? MilSim::CommandDelay::OutageSeconds(Node->Echelon) : 0.f;
			if (Outage > 0.f)
			{
				OutageUntil.Add(Org, CommandStep + FMath::CeilToInt(Outage * 20.f));
				UE_LOG(LogMilSimCommand, Log, TEXT("Gefechtsstand %s ausgefallen: Kommandofahrzeug %s zerstoert (%.0f s)"), *OrganizationSubsystem->GetOrgPath(Org), *Id.ToString(), Outage);
				if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
				{
					Reports->ReportOrg(Org, FString::Printf(TEXT("Kommandofahrzeug zerstoert, Gefechtsstand ausgefallen (%.0f s)"), Outage));
				}
				break;
			}
		}
	}
}

void UMilCommandSubsystem::ExecuteSetAltitude(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles, const FGameplayTag& Altitude)
{
	// Hoehenstufe (C-M1): ausgewaehlte Luftfahrzeuge und die Fahrzeuge der ausgewaehlten Besatzungen
	static const FGameplayTag Nap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Altitude.NapOfEarth"), false);
	static const FGameplayTag High = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Altitude.High"), false);
	const EMilAltitudeBand Band = Altitude == Nap ? EMilAltitudeBand::NapOfEarth : Altitude == High ? EMilAltitudeBand::High : EMilAltitudeBand::Low;
	TArray<FMilVehicleId> Targets(Vehicles);
	for (const FMilUnitId Unit : Units)
	{
		if (const FMilVehicleId Mounted = CrewSubsystem->GetVehicleOf(Unit); Mounted.IsValid())
		{
			Targets.AddUnique(Mounted);
		}
	}
	const int32 Changed = VehicleMovementSubsystem->SetAltitudeBand(Targets, Band);
	UE_LOG(LogMilSimCommand, Log, TEXT("Hoehenstufe %s: %d Luftfahrzeuge"), *Altitude.ToString(), Changed);
}
