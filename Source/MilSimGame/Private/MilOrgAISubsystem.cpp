#include "MilOrgAISubsystem.h"
#include "MilTacticalProfile.h"
#include "MilControlMeasureSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "MilCommandSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilVehicleDamage.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

static TAutoConsoleVariable<int32> CVarMilAIEnabled(
	TEXT("MilSim.AI.Enabled"), 1,
	TEXT("0 = Verbands-KI der nicht vom Spieler gefuehrten Fraktionen abgeschaltet."));

bool UMilOrgAISubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilOrgAISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	CommandSubsystem = Collection.InitializeDependency<UMilCommandSubsystem>();
	CoverSubsystem = Collection.InitializeDependency<UMilCoverSubsystem>();
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	VehicleMovementSubsystem = Collection.InitializeDependency<UMilVehicleMovementSubsystem>();
	PerceptionSubsystem = Collection.InitializeDependency<UMilPerceptionSubsystem>();

	if (const UMilOrgAIDefinition* Definition = GetDefault<UMilSimSettings>()->DefaultOrgAI.LoadSynchronous())
	{
		Params = Definition->Params;
	}
	else
	{
		UE_LOG(LogMilSimOrg, Warning, TEXT("Keine KI-Definition (DefaultOrgAI) - Standardwerte."));
	}
}

void UMilOrgAISubsystem::Deinitialize()
{
	Memories.Reset();
	CommandMemories.Reset();
	Super::Deinitialize();
}

bool UMilOrgAISubsystem::GetOrgState(FMilOrgId Org, EMilOrgAIState& OutState) const
{
	if (const FMilOrgAIMemory* Memory = Memories.Find(Org))
	{
		OutState = Memory->State;
		return true;
	}
	return false;
}

void UMilOrgAISubsystem::SimulateStep(float StepSeconds)
{
	if (CVarMilAIEnabled.GetValueOnGameThread() == 0)
	{
		return;
	}
	// Gestaffelt (P5-M9): jeder Verband entscheidet einmal je DecisionInterval, Verbaende auf die Schritte verteilt
	const int32 IntervalSteps = FMath::Max(1, FMath::RoundToInt(Params.DecisionInterval / FMath::Max(StepSeconds, UE_KINDA_SMALL_NUMBER)));
	const float Elapsed = IntervalSteps * StepSeconds;
	++DecisionStep;
	const FGameplayTag PlayerFaction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
	const TArray<FMilOrgId>& Roots = OrganizationSubsystem->GetModel().GetRootOrgs();
	for (int32 r = 0; r < Roots.Num(); ++r)
	{
		if ((DecisionStep + r) % IntervalSteps != 0)
		{
			continue;
		}
		const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Roots[r]);
		// Logistik-/Instandsetzungstrupps fuehrt die Logistik-KI (P6-M6), nicht der Gefechtsautomat
		if (Node && Node->Faction.IsValid() && Node->Faction != PlayerFaction
			&& Node->DoctrineRole != FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.Logistics"), false)
			&& Node->DoctrineRole != FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.Maintenance"), false))
		{
			if (Params.bCommandAI && IsCommandEchelon(Node->Echelon))
			{
				continue; // Grossverbaende fuehrt die Fuehrungs-KI (eigener Takt)
			}
			DecideFor(Roots[r], Memories.FindOrAdd(Roots[r]), Elapsed);
		}
	}
	// Fuehrungs-KI (D-M7): Grossverbaende ab Bataillon, gestaffelt im CommandInterval (neue Verbaende sofort)
	if (Params.bCommandAI)
	{
		const int32 CommandSteps = FMath::Max(1, FMath::RoundToInt(Params.CommandInterval / FMath::Max(StepSeconds, UE_KINDA_SMALL_NUMBER)));
		for (int32 r = 0; r < Roots.Num(); ++r)
		{
			if ((DecisionStep + r * 7) % CommandSteps != 0 && CommandMemories.Contains(Roots[r]))
			{
				continue;
			}
			const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Roots[r]);
			if (Node && Node->Faction.IsValid() && Node->Faction != PlayerFaction && IsCommandEchelon(Node->Echelon))
			{
				DecideCommandFor(Roots[r]);
			}
		}
	}
}

bool UMilOrgAISubsystem::IsCommandEchelon(const FGameplayTag& Echelon) const
{
	const FString Name = Echelon.ToString();
	return Name.EndsWith(TEXT(".Battalion")) || Name.EndsWith(TEXT(".Brigade")) || Name.EndsWith(TEXT(".Division"));
}

bool UMilOrgAISubsystem::GetCommandState(FMilOrgId Org, FMilCommandAIDecision& OutDecision) const
{
	if (const FCommandMemory* Memory = CommandMemories.Find(Org))
	{
		OutDecision = Memory->Decision;
		return true;
	}
	return false;
}

void UMilOrgAISubsystem::DecideCommandFor(FMilOrgId Org)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org);
	TArray<FMilUnitId> Units;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Units);
	FCommandMemory& Memory = CommandMemories.FindOrAdd(Org);
	if (Memory.InitialUnits == 0)
	{
		Memory.InitialUnits = Units.Num();
	}
	Units.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
	FMilCommandAIPerception Perception;
	Perception.InitialUnits = Memory.InitialUnits;
	Perception.ActiveUnits = Units.Num();
	if (Units.IsEmpty() || !Store.ComputeCentroid(Units, Perception.OwnCentroid))
	{
		return;
	}
	// Feindlage aus der Kontaktliste der Fraktion (frische Kontakte im Lageraum)
	if (const FMilContactList* Contacts = PerceptionSubsystem->FindContacts(Node->Faction))
	{
		TArray<const FMilContact*> Sorted;
		Contacts->GetSorted(Sorted);
		TArray<FVector> Locations;
		const double Now = PerceptionSubsystem->GetTime();
		for (const FMilContact* Contact : Sorted)
		{
			if (Now - Contact->LastUpdateTime <= 60.0 && Store.CanAct(Contact->Unit)
				&& FVector::DistSquared2D(Contact->Location, Perception.OwnCentroid) <= FMath::Square(Params.CommandRadius))
			{
				Locations.Add(Contact->Location);
			}
		}
		MilSim::OrgAI::GroupEnemies(Locations, Params.ClusterSize, Perception.Enemies);
	}
	// Szenarioziel: naechstes Fuehrungsmittel "Ziel" der Fraktion
	if (const UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>())
	{
		float Best = TNumericLimits<float>::Max();
		for (const FMilControlMeasure& Measure : Measures->GetAll())
		{
			if (Measure.Type == EMilControlMeasureType::Objective && Measure.Faction == Node->Faction)
			{
				const FVector2D C = MilSim::ControlMeasures::Center(Measure);
				const float D = FVector2D::DistSquared(C, FVector2D(Perception.OwnCentroid));
				if (D < Best)
				{
					Best = D;
					Perception.bHasObjective = true;
					Perception.Objective = FVector(C, Perception.OwnCentroid.Z);
				}
			}
		}
	}
	const FMilCommandAIDecision Decision = MilSim::OrgAI::DecideCommand(Perception, Params);
	if (Decision.Mode == EMilCommandAIMode::None
		|| (Decision.Mode == Memory.Decision.Mode && FVector::DistSquared2D(Decision.Target, Memory.Decision.Target) < FMath::Square(Params.RetargetDistance)))
	{
		return;
	}
	// Verteidigung am selben Ort nicht neu befehlen, solange der Verband dort steht
	UE_LOG(LogMilSimOrg, Log, TEXT("Fuehrungs-KI '%s': %s -> %s auf %s (aktiv %d/%d, Feindgruppen %d)"), *Node->Name, LexToString(Memory.Decision.Mode),
		LexToString(Decision.Mode), *Decision.Target.ToCompactString(), Perception.ActiveUnits, Perception.InitialUnits, Perception.Enemies.Num());
	Memory.Decision = Decision;
	++CommandDecisions;
	FMilCommandRequest Request;
	Request.IssuerFaction = Node->Faction;
	Request.CommandType = Decision.Mode == EMilCommandAIMode::Attack ? MilSimTags::Command_Assault
		: Decision.Mode == EMilCommandAIMode::Delay ? MilSimTags::Command_Delay : MilSimTags::Command_Defend;
	Request.TargetLocation = Decision.Target;
	Request.Units = Units;
	CommandSubsystem->SubmitRequest(Request);
}

void UMilOrgAISubsystem::DecideFor(FMilOrgId Org, FMilOrgAIMemory& Memory, float DeltaSeconds)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org);
	TArray<FMilUnitId> Units;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Units);
	if (Memory.InitialUnits == 0)
	{
		Memory.InitialUnits = Units.Num();
	}

	// Wahrnehmung aus dem Simulationszustand
	FMilOrgAIPerception Perception;
	Perception.InitialUnits = Memory.InitialUnits;
	TArray<FMilUnitId> Active;
	TSet<FMilUnitId> KnownEnemies;
	int32 EnemyCount = 0;
	for (const FMilUnitId Unit : Units)
	{
		if (!Store.CanAct(Unit))
		{
			continue;
		}
		Active.Add(Unit);
		Perception.OwnCentroid += Store.FindTransform(Unit)->Location;
		Perception.bMoving |= Store.FindOrderState(Unit)->CurrentCommand.IsValid();
		const FMilUnitId Target = Store.FindCombat(Unit)->Target;
		if (const FMilUnitTransform* TargetTransform = Store.FindTransform(Target))
		{
			Perception.bContact = true;
			Perception.EnemyCentroid += TargetTransform->Location;
			++EnemyCount;
			KnownEnemies.Add(Target);
		}
	}
	Perception.ActiveUnits = Active.Num();
	if (Active.IsEmpty())
	{
		return;
	}
	// Pioniere beim Sprengen (ENG-M7): keine neue Entscheidung, die den Anmarsch abbricht
	if (Active.ContainsByPredicate([&](FMilUnitId U) { const FMilUnitSecondary* S = Store.FindSecondary(U); return S && S->Phase != EMilSecondaryPhase::None
		&& S->Weapon && S->Weapon->Secondary.Effect == EMilSecondaryEffect::Demolition; }))
	{
		return;
	}
	if (const UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>())
	{
		Perception.AmmoFraction = Logistics->GetOrgSupplyStatus(Org).AmmoFraction; // P6-M6
	}
	Perception.OwnCentroid /= Active.Num();
	Perception.EnemyCentroid = EnemyCount > 0 ? Perception.EnemyCentroid / EnemyCount : Perception.OwnCentroid;
	// Fahrzeuge (P5-M8): Besatzung, fahrbereit, ausgefallen; Ziele der Waffenstationen zaehlen als Kontakt
	TArray<FMilVehicleId> OrgVehicles;
	OrganizationSubsystem->GetModel().CollectVehiclesRecursive(Org, OrgVehicles);
	TArray<FMilVehicleId> DisabledVehicles;
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	for (const FMilVehicleId Vehicle : OrgVehicles)
	{
		const int32 V = VStore.IndexOf(Vehicle);
		if (V == INDEX_NONE || VStore.GetStates()[V].bDestroyed)
		{
			continue;
		}
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[V];
		const FMilVehicleRuntime& Runtime = VStore.GetRuntimes()[V];
		const int32 Mobility = Definition->FindZone(MilSimTags::VehicleZone_Mobility);
		const bool bMobile = Mobility == INDEX_NONE || Runtime.ZoneHealth[Mobility] > 0.f;
		const bool bArmed = MilSim::VehicleDamage::AreWeaponsOperational(*Definition, Runtime, VStore.GetStates()[V]) || Definition->WeaponStations.IsEmpty();
		Perception.bHasDrivableVehicles |= bMobile && VStore.GetStates()[V].Fuel > 0.f;
		Perception.bMoving |= VehicleMovementSubsystem->IsMoving(Vehicle); // Insassen fahren mit
		if (VStore.CountOccupants(Vehicle) > 0 && (!bMobile || !bArmed))
		{
			Perception.bVehicleDisabled = true;
			DisabledVehicles.Add(Vehicle);
		}
		for (const FMilWeaponStationState& Station : Runtime.Stations)
		{
			if (const FMilUnitTransform* TargetTransform = Store.FindTransform(Station.TargetUnit))
			{
				Perception.bContact = true;
				KnownEnemies.Add(Station.TargetUnit);
				Perception.EnemyCentroid = EnemyCount > 0 ? Perception.EnemyCentroid : TargetTransform->Location;
			}
		}
	}
	for (const FMilUnitId Unit : Active)
	{
		Perception.MountedUnits += CrewSubsystem->IsMounted(Unit) ? 1 : 0;
		Perception.BoardingUnits += CrewSubsystem->IsBoarding(Unit) && !CrewSubsystem->IsMounted(Unit) ? 1 : 0;
	}
	Perception.KnownEnemies = KnownEnemies.Num();
	// Erfahrung (N-M7): mittlere Kampfkraft 1 / Streuungsfaktor
	if (!Active.IsEmpty())
	{
		float Sum = 0.f;
		for (const FMilUnitId Unit : Active)
		{
			Sum += 1.f / FMath::Max(0.1f, Store.FindExperience(Unit)->Factors.Dispersion);
		}
		Perception.ExperienceFactor = Sum / Active.Num();
	}
	// Frische Kontakte der Fraktion im Unterstuetzungsradius (T-M8)
	if (Params.bUseTactics)
	{
		if (const FMilContactList* Contacts = PerceptionSubsystem->FindContacts(Node->Faction))
		{
			Perception.NearbyContacts = Contacts->CountNear(Perception.OwnCentroid, Params.SupportRadius, PerceptionSubsystem->GetTime(), 10.0,
				[&Store](FMilUnitId Unit) { return Unit.IsValid() && Store.CanAct(Unit); });
		}
	}
	// Steilfeuer (E-M10): Gegner um das Ziel nach den Kontakten der Fraktion (alle Soldaten zielen oft auf ein Verbandsziel)
	if (Params.bRequestFireSupport && Perception.bContact)
	{
		if (const FMilContactList* Contacts = PerceptionSubsystem->FindContacts(Node->Faction))
		{
			Perception.EnemiesAtTarget = Contacts->CountNear(Perception.EnemyCentroid, 5000.f, PerceptionSubsystem->GetTime(), 10.0,
				[&Store](FMilUnitId Unit) { return Unit.IsValid() && Store.CanAct(Unit); });
		}
	}
	// Bekannte Bedrohung der eigenen Fraktion (Gefahrenkarte, P4-M7) im Unterstuetzungsradius
	if (const FMilThreatMap* Threats = CoverSubsystem->FindThreatMap(Node->Faction))
	{
		Perception.bThreatNearby = Threats->ThreatCenter(Perception.OwnCentroid, Params.SupportRadius, Perception.ThreatCenter);
		Perception.ThreatCenter.Z = Perception.OwnCentroid.Z;
	}

	const EMilOrgAIState Before = Memory.State;
	// Taktisches Profil (UT-M2): Es verschiebt die Entscheidungen dieses Verbandes - wie viel Ueberlegenheit er
	// vor einem Angriff verlangt, ab wann er ausweicht, wie sparsam er mit Munition ist, ob er von sich aus
	// angreift und wie selbststaendig er entscheidet. Eine Kopie je Verband, der Grundsatz bleibt unberuehrt.
	FMilOrgAIParams OrgParams = Params;
	if (const UMilTacticalProfile* Profile = OrganizationSubsystem->GetEffectiveProfile(Org))
	{
		MilSim::Tactical::ApplyToOrgAI(*Profile, OrgParams);
	}
	const FMilOrgAIActions Actions = MilSim::OrgAI::Decide(Memory, Perception, OrgParams, DeltaSeconds);
	if (Memory.State != Before)
	{
		UE_LOG(LogMilSimOrg, Log, TEXT("KI %s '%s': %s -> %s (aktiv %d/%d, Gegner %d)"), *Org.ToString(), *Node->Name,
			LexToString(Before), LexToString(Memory.State), Perception.ActiveUnits, Perception.InitialUnits, Perception.KnownEnemies);
	}

	// Befehle ueber den normalen Befehlsweg (Absender = Fraktion des Verbandes)
	auto Submit = [&](const FGameplayTag& Type, const FGameplayTag& Parameter, const FVector& Target)
	{
		FMilCommandRequest Request;
		Request.IssuerFaction = Node->Faction;
		Request.CommandType = Type;
		Request.ParameterTag = Parameter;
		Request.TargetLocation = Target;
		Request.Units = Active;
		Request.bTemporaryROE = true; // KI setzt die Einsatzregel nur voruebergehend (K-M3)
		CommandSubsystem->SubmitRequest(Request);
	};
	if (Actions.bSetROE)
	{
		Submit(MilSimTags::Command_SetROE, Actions.ROE, FVector::ZeroVector);
	}
	if (Actions.bSetPosture)
	{
		Submit(MilSimTags::Command_SetPosture, Actions.Posture, FVector::ZeroVector);
	}
	if (Actions.bMove)
	{
		Submit(Actions.bMoveFast ? MilSimTags::Command_MoveFast : MilSimTags::Command_Move, FGameplayTag(), Actions.MoveTarget);
	}
	if (Actions.bDismountDisabled)
	{
		TArray<FMilUnitId> Occupants;
		for (const FMilVehicleId Vehicle : DisabledVehicles)
		{
			for (const FMilUnitId Occupant : VStore.FindRuntime(Vehicle)->Seats)
			{
				if (Occupant.IsValid()) { Occupants.Add(Occupant); }
			}
		}
		FMilCommandRequest Request;
		Request.IssuerFaction = Node->Faction;
		Request.CommandType = MilSimTags::Command_Dismount;
		Request.Units = Occupants;
		CommandSubsystem->SubmitRequest(Request);
	}
	if (Actions.bDismountKeepCrew)
	{
		// Alle ausser Fahrern und Schuetzen (Feuerunterstuetzung aus dem Fahrzeug)
		TArray<FMilUnitId> Leaving;
		for (const FMilUnitId Unit : Active)
		{
			int32 Seat = INDEX_NONE;
			const FMilVehicleId Vehicle = CrewSubsystem->GetVehicleOf(Unit, &Seat);
			const UMilVehicleDefinition* Definition = VStore.FindDefinition(Vehicle);
			if (!Definition || !Definition->Seats.IsValidIndex(Seat))
			{
				continue;
			}
			const FGameplayTag& Role = Definition->Seats[Seat].Role;
			if (Role != MilSimTags::SeatRole_Driver && Role != MilSimTags::SeatRole_Gunner)
			{
				Leaving.Add(Unit);
			}
		}
		if (!Leaving.IsEmpty())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Node->Faction;
			Request.CommandType = MilSimTags::Command_Dismount;
			Request.Units = Leaving;
			CommandSubsystem->SubmitRequest(Request);
		}
	}
	if (Actions.bMount)
	{
		Submit(MilSimTags::Command_Mount, FGameplayTag(), FVector::ZeroVector);
	}
	if (Actions.bOrder)
	{
		// Auftrag (Angriff, Halten, Bewegen); Verbaende mit Doktrin werden dabei als Befehlskette zerlegt
		Submit(Actions.OrderType, Actions.OrderParameter, Actions.OrderTarget);
	}
	// Steilfeuer (E-M10): Feueranforderung auf erkannte Gegner auf Distanz (Moerser/Geschuetz der Fraktion uebernimmt, falls erreichbar)
	FVector FireTarget;
	if (MilSim::OrgAI::ShouldRequestFireSupport(Memory, Perception, Params, DeltaSeconds, FireTarget))
	{
		Submit(MilSimTags::Command_FireMission, FGameplayTag(), FireTarget);
	}
}
