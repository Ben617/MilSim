#include "MilEngineeringSubsystem.h"
#include "MilTraining.h"
#include "MilScenarioSubsystem.h"
#include "MilOrgAISubsystem.h"
#include "NavigationSystem.h"
#include "MilTacticalProfile.h"
#include "MilControlMeasureSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilStrategySubsystem.h"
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

const FMilCombatValueWeights& UMilOrgAISubsystem::GetValueWeights() const
{
	if (!CachedValueWeights.IsSet())
	{
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		// Data Asset hat Vorrang, sonst die Einstellungen (beides Daten, keine Zahlen im Code)
		const UMilCombatValueDefinition* Definition = Settings->CombatValueDefinition.LoadSynchronous();
		CachedValueWeights = Definition ? Definition->Weights : Settings->CombatValue;
	}
	return CachedValueWeights.GetValue();
}

float UMilOrgAISubsystem::ComputeOwnValue(TConstArrayView<FMilUnitId> Active, TConstArrayView<FMilVehicleId> Vehicles, float AmmoFraction) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilCombatValueWeights& Weights = GetValueWeights();
	TArray<FMilCombatValueSoldier> Soldiers;
	Soldiers.Reserve(Active.Num());
	int32 InCover = 0;
	int32 Elevated = 0;
	for (const FMilUnitId Unit : Active)
	{
		FMilCombatValueSoldier& Soldier = Soldiers.AddDefaulted_GetRef();
		Soldier.AmmoFraction = AmmoFraction;	// Munitionsstand gilt je Verband (P6-M6)
		if (const FMilWeaponStats* Weapon = Store.FindWeaponStats(Unit))
		{
			Soldier.bHasWeapon = true;
			Soldier.DamagePerMinute = Weapon->Damage * Weapon->RoundsPerMinute;
			Soldier.EffectiveRange = Weapon->EffectiveRange;
			Soldier.Penetration = Weapon->Penetration;
		}
		else
		{
			Soldier.bHasWeapon = false;
		}
		if (const FMilUnitMorale* Morale = Store.FindMorale(Unit))
		{
			Soldier.Suppression = Morale->Suppression;
			Soldier.bBroken = Morale->bBroken;
		}
		if (const FMilUnitExperience* Experience = Store.FindExperience(Unit))
		{
			Soldier.ExperienceFactor = 1.f / FMath::Max(0.1f, Experience->Factors.Dispersion * Store.FindTraining(Unit)->Craft.Dispersion);	// Kapitel AU
		}
		if (const FMilUnitFatigue* Fatigue = Store.FindFatigue(Unit))
		{
			Soldier.Fatigue = Fatigue->Value;
		}
		// Lage (KA-A): Deckung und Erhoehung des Verbandes
		if (CoverSubsystem)
		{
			const int32 Point = CoverSubsystem->GetCoverPointOf(Unit);
			const TArray<FMilCoverPoint>& Points = CoverSubsystem->GetCoverPoints();
			if (Points.IsValidIndex(Point))
			{
				InCover += CoverSubsystem->IsInCover(Unit) ? 1 : 0;
				Elevated += Points[Point].Floor > 0 ? 1 : 0;
			}
		}
	}
	TArray<FMilCombatValueVehicle> VehicleValues;
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const int32 V = VStore.IndexOf(Vehicle);
		if (V == INDEX_NONE || VStore.GetStates()[V].bDestroyed)
		{
			continue;
		}
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[V];
		if (!Definition)
		{
			continue;
		}
		const FMilVehicleRuntime& Runtime = VStore.GetRuntimes()[V];
		FMilCombatValueVehicle& Value = VehicleValues.Add_GetRef(MilSim::Combat::VehicleFromDefinition(*Definition));
		const int32 Mobility = Definition->FindZone(MilSimTags::VehicleZone_Mobility);
		Value.bMobile = Mobility == INDEX_NONE || Runtime.ZoneHealth[Mobility] > 0.f;
		Value.bArmed = !Definition->WeaponStations.IsEmpty()
			&& MilSim::VehicleDamage::AreWeaponsOperational(*Definition, Runtime, VStore.GetStates()[V]);
	}
	const float CoverFraction = Active.IsEmpty() ? 0.f : static_cast<float>(InCover) / Active.Num();
	const float ElevationFraction = Active.IsEmpty() ? 0.f : static_cast<float>(Elevated) / Active.Num();
	return MilSim::Combat::GroupValue(Soldiers, VehicleValues, Weights, CoverFraction, ElevationFraction);
}

float UMilOrgAISubsystem::ComputeOrgValue(FMilOrgId Org) const
{
	if (!UnitSubsystem || !OrganizationSubsystem || !VehicleSubsystem)
	{
		return 0.f;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Units;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Units);
	TArray<FMilUnitId> Active;
	Active.Reserve(Units.Num());
	for (const FMilUnitId Unit : Units)
	{
		if (Store.CanAct(Unit))
		{
			Active.Add(Unit);
		}
	}
	if (Active.IsEmpty())
	{
		return 0.f;
	}
	TArray<FMilVehicleId> Vehicles;
	OrganizationSubsystem->GetModel().CollectVehiclesRecursive(Org, Vehicles);
	float AmmoFraction = 1.f;
	if (const UMilLogisticsSubsystem* Logistics = GetWorld() ? GetWorld()->GetSubsystem<UMilLogisticsSubsystem>() : nullptr)
	{
		AmmoFraction = Logistics->GetOrgSupplyStatus(Org).AmmoFraction;
	}
	return ComputeOwnValue(Active, Vehicles, AmmoFraction);
}

float UMilOrgAISubsystem::EstimateEnemyValue(int32 SoldierContacts, int32 VehicleContacts) const
{
	return MilSim::Combat::EstimateValue(SoldierContacts, VehicleContacts, GetValueWeights());
}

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
		TArray<FVector> VehicleLocations;
		const double Now = PerceptionSubsystem->GetTime();
		for (const FMilContact* Contact : Sorted)
		{
			if (Now - Contact->LastUpdateTime <= 60.0 && Store.CanAct(Contact->Unit)
				&& FVector::DistSquared2D(Contact->Location, Perception.OwnCentroid) <= FMath::Square(Params.CommandRadius))
			{
				Locations.Add(Contact->Location);
			}
		}
		// Fahrzeugkontakte (KA-M6): eigene Gruppen, damit ein Panzerrudel nicht als Schuetzenzug gilt
		TArray<const FMilContact*> SortedVehicles;
		Contacts->GetSortedVehicles(SortedVehicles);
		for (const FMilContact* Contact : SortedVehicles)
		{
			if (Now - Contact->LastUpdateTime <= 60.0
				&& FVector::DistSquared2D(Contact->Location, Perception.OwnCentroid) <= FMath::Square(Params.CommandRadius))
			{
				VehicleLocations.Add(Contact->Location);
			}
		}
		MilSim::OrgAI::GroupEnemies(Locations, Params.ClusterSize, Perception.Enemies);
		TArray<FMilEnemyGroup> VehicleGroups;
		MilSim::OrgAI::GroupEnemies(VehicleLocations, Params.ClusterSize, VehicleGroups);
		// Kampfwert je Gruppe: Soldaten- und Fahrzeuggruppen getrennt geschaetzt, Fahrzeuggruppen angehaengt
		for (FMilEnemyGroup& Group : Perception.Enemies)
		{
			Group.Value = EstimateEnemyValue(Group.Count, 0);
		}
		for (FMilEnemyGroup& Group : VehicleGroups)
		{
			Group.Value = EstimateEnemyValue(0, Group.Count);
			Perception.Enemies.Add(Group);
		}
	}
	// Eigener Kampfwert (KA-M6)
	{
		TArray<FMilVehicleId> CommandVehicles;
		OrganizationSubsystem->GetModel().CollectVehiclesRecursive(Org, CommandVehicles);
		float AmmoFraction = 1.f;
		if (const UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>())
		{
			AmmoFraction = Logistics->GetOrgSupplyStatus(Org).AmmoFraction;
		}
		Perception.OwnValue = ComputeOwnValue(Units, CommandVehicles, AmmoFraction);
		// Vorgabe aus dem Strategieplan (ST-M4): Rolle als Grundhaltung, Streifen als Raum, Ziel als Richtung
		if (const UMilStrategySubsystem* Strategy = GetWorld() ? GetWorld()->GetSubsystem<UMilStrategySubsystem>() : nullptr)
		{
			Perception.Plan = Strategy->OrderFor(Org);
		}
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
	TSet<FMilVehicleId> KnownEnemyVehicles;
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
		// Fahrzeugziele (KA-M6): fuer den Kampfwert zaehlt ein erkannter Panzer mehr als ein Schuetze
		if (const FMilVehicleId TargetVehicle = Store.FindCombat(Unit)->TargetVehicle; TargetVehicle.IsValid())
		{
			KnownEnemyVehicles.Add(TargetVehicle);
		}
	}
	Perception.ActiveUnits = Active.Num();
	// NA-M5: bessere eigene Nachtsicht als die Standardausstattung (Restlichtverstaerker) senkt die Angriffsschwelle
	if (const UMilPerceptionSubsystem* NightPerception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>(); NightPerception && !Active.IsEmpty())
	{
		const UMilScenarioSubsystem* NightScenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>();
		const float Hour = NightScenario ? NightScenario->GetSetup().Options.HourOfDay : 12.f;
		if (MilSim::Perception::Darkness(Hour) >= MilSim::Perception::NightHoldFireDarkness)
		{
			float Condition[3];
			NightPerception->ComputeConditions(Condition);
			float Sum = 0.f;
			for (const FMilUnitId Unit : Active)
			{
				const FMilUnitStats* UnitStats = Store.FindStats(Unit);
				EMilNightDevice Device = UnitStats ? UnitStats->Perception.NightDevice : EMilNightDevice::Intensifier;
				if (const UMilVehicleDefinition* Def = VehicleSubsystem ? VehicleSubsystem->GetStore().FindDefinition(CrewSubsystem ? CrewSubsystem->GetVehicleOf(Unit) : FMilVehicleId()) : nullptr)
				{
					Device = MilSim::Perception::BetterDevice(Device, Def->bThermalSight ? EMilNightDevice::Thermal : Def->Perception.NightDevice);
				}
				Sum += Condition[FMath::Clamp(static_cast<int32>(Device), 0, 2)];
			}
			Perception.NightAttackFactor = MilSim::Perception::NightAttackRatioFactor(Sum / Active.Num(),
				Condition[static_cast<int32>(EMilNightDevice::Intensifier)], Hour);
		}
	}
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
			Sum += 1.f / FMath::Max(0.1f, Store.FindExperience(Unit)->Factors.Dispersion * Store.FindTraining(Unit)->Craft.Dispersion);	// Kapitel AU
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
	// Kampfwert beider Seiten (KA-M6): eigener Verband aus dem Zustand, Gegner geschaetzt aus den Kontakten.
	// Damit ist ein Panzerzug nicht mehr so stark wie ein Moersertrupp gleicher Kopfzahl.
	Perception.OwnValue = ComputeOwnValue(Active, OrgVehicles, Perception.AmmoFraction);
	// Vorgabe aus dem Strategieplan (ST-M4)
	if (const UMilStrategySubsystem* Strategy = GetWorld() ? GetWorld()->GetSubsystem<UMilStrategySubsystem>() : nullptr)
	{
		Perception.Plan = Strategy->OrderFor(Org);
	}
	const int32 EnemySoldiers = FMath::Max(Perception.KnownEnemies, Perception.NearbyContacts);
	Perception.EnemyValue = EstimateEnemyValue(EnemySoldiers, KnownEnemyVehicles.Num());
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

	// Deckung des Gegners (KA-M7): Liegt der erkannte Gegner hinter Deckung, hilft Steilfeuer mehr als eigenes
	// Gewehrfeuer - dann fordert der Verband schon bei der halben Mindestzahl Feuerunterstuetzung an.
	if (Perception.KnownEnemies > 0 && CoverSubsystem)
	{
		int32 Covered = 0;
		for (const FMilUnitId Enemy : KnownEnemies)
		{
			Covered += CoverSubsystem->IsInCover(Enemy) ? 1 : 0;
		}
		Perception.EnemyCoverFraction = static_cast<float>(Covered) / static_cast<float>(Perception.KnownEnemies);
	}
	// Raum im Ruecken (KA-M7): Hinhaltender Kampf setzt eine erreichbare Stellung hinter dem Verband voraus.
	// Ein Navmesh-Punkt je Entscheidung und nur bei Kontakt - im Normalfall also nie.
	if (Perception.bContact)
	{
		FVector Away = (Perception.OwnCentroid - Perception.EnemyCentroid) * FVector(1.f, 1.f, 0.f);
		Away = Away.IsNearlyZero() ? FVector(-1.f, 0.f, 0.f) : Away.GetSafeNormal();
		const FVector Behind = Perception.OwnCentroid + Away * Params.DelayDistance;
		FNavLocation Projected;
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		Perception.bHasRoomBehind = Navigation != nullptr
			&& Navigation->ProjectPointToNavigation(Behind, Projected, FVector(2000.f, 2000.f, 1000.f));
	}
	// Koordination (KA-M7): Greift ein Nachbarverband derselben Fraktion dasselbe Ziel schon an, braucht es
	// keinen zweiten Angriff darauf. Der Kern macht daraus Niederhalten (EMilOrgAIState::Suppress).
	if (Perception.bContact)
	{
		for (const TPair<FMilOrgId, FAttackClaim>& Claim : AttackClaims)
		{
			if (Claim.Key == Org || Claim.Value.Faction != Node->Faction)
			{
				continue;
			}
			if (FVector::Dist2D(Claim.Value.Target, Perception.EnemyCentroid) <= Params.SameTargetDistance)
			{
				Perception.bNeighbourAttacks = true;
				Perception.NeighbourTarget = Claim.Value.Target;
				break;
			}
		}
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
	// Eigener Anspruch auf das Ziel (KA-M7), den die Nachbarn im naechsten Takt sehen
	if (Memory.State == EMilOrgAIState::Attack)
	{
		FAttackClaim& Claim = AttackClaims.FindOrAdd(Org);
		Claim.Faction = Node->Faction;
		Claim.Target = Perception.EnemyCentroid;
	}
	else
	{
		AttackClaims.Remove(Org);
	}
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
	// Abrundung GK (Benutzer 2026-11-14): Graeben nutzen. Wer haelt bzw. im Gefecht steht, besetzt einen eigenen Graben in
	// der Naehe mit freien Plaetzen; wer angreift, stuermt einen vom Gegner besetzten Graben am Ziel (Grabenkampf). Nur zu
	// Fuss, nur wenn in diesem Takt kein anderer Auftrag ergeht; danach eine Pause, damit nichts hin und her springt.
	if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
		Engineering && !Actions.bOrder && !Actions.bMove && Perception.MountedUnits == 0 && Perception.BoardingUnits == 0 && !Active.IsEmpty())
	{
		const double Now = GetWorld()->GetTimeSeconds();
		double& Next = TrenchActionAt.FindOrAdd(Org);
		if (Now >= Next)
		{
			Next = Now + 5.0;
			FVector Point;
			const bool bHolding = Memory.State == EMilOrgAIState::Hold || Memory.State == EMilOrgAIState::Engage
				|| Memory.State == EMilOrgAIState::Delay || Memory.State == EMilOrgAIState::Observe || Memory.State == EMilOrgAIState::Suppress;
			const bool bPosted = Active.ContainsByPredicate([Engineering](FMilUnitId U) { return Engineering->HasTrenchPost(U); });
			if (Memory.State == EMilOrgAIState::Attack && Perception.bContact
				&& FVector::Dist2D(Perception.OwnCentroid, Perception.EnemyCentroid) <= Params.TrenchAssaultRange
				&& Engineering->FindEnemyTrenchNear(Perception.EnemyCentroid, 2500.f, Node->Faction, Point) != INDEX_NONE)
			{
				Submit(MilSimTags::Command_Occupy, FGameplayTag(), Point);	// gegnerischer Graben: Grabenkampf
				Next = Now + 60.0;
				UE_LOG(LogMilSimOrg, Log, TEXT("KI %s '%s': stuermt den Graben bei %s"), *Org.ToString(), *Node->Name, *Point.ToCompactString());
			}
			else if (bHolding && !bPosted && !Perception.bMoving
				&& Engineering->FindOwnTrenchNear(Perception.OwnCentroid, Params.TrenchOccupyRange, Node->Faction, Point) != INDEX_NONE)
			{
				Submit(MilSimTags::Command_Occupy, FGameplayTag(), Point);	// eigener Graben: besetzen
				Next = Now + 30.0;
				UE_LOG(LogMilSimOrg, Log, TEXT("KI %s '%s': besetzt den Graben bei %s"), *Org.ToString(), *Node->Name, *Point.ToCompactString());
			}
		}
	}
	// Steilfeuer (E-M10): Feueranforderung auf erkannte Gegner auf Distanz (Moerser/Geschuetz der Fraktion uebernimmt, falls erreichbar)
	FVector FireTarget;
	if (MilSim::OrgAI::ShouldRequestFireSupport(Memory, Perception, Params, DeltaSeconds, FireTarget))
	{
		Submit(MilSimTags::Command_FireMission, FGameplayTag(), FireTarget);
	}
}
