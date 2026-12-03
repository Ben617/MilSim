#include "MilBenchmarkSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilStackSampler.h"
#include "MilPerception.h"
#include "MilOrgAISubsystem.h"
#include "MilReportSubsystem.h"
#include "MilSmokeSubsystem.h"
#include "MilStructureActor.h"
#include "MilStructure.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "MilCombatSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilTacticalProfile.h"
#include "MilDefence.h"
#include "MilWithdraw.h"
#include "MilMarch.h"
#include "MilSimulationSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilDepotActor.h"
#include "MilVehicleDefinition.h"
#include "MilDroneSubsystem.h"
#include "MilAirSupportSubsystem.h"
#include "MilAirMunition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilStrategy.h"
#include "MilStrategySubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "Components/BoxComponent.h"
#include "MilLogisticsSubsystem.h"

// Grundlast (2026-11-24): Stichproben waehrend der Messschritte (0 aus, sonst Abstand in ms); Bericht
// Saved/Benchmarks/Samples_<Fall>_<Soldaten>_<Zeit>.md. Siehe FMilStackSampler.
static TAutoConsoleVariable<float> CVarMilPerfSample(TEXT("MilSim.Perf.Sample"), 0.f,
	TEXT("Lastfaelle: Stichproben-Profiler im Spiel-Thread waehrend der Messschritte (0 = aus, sonst Abstand in ms)"));

namespace
{
	// Setzt eine Konsolenvariable fuer die Dauer des Laufs und stellt den vorherigen Wert wieder her
	struct FScopedCVarInt
	{
		FScopedCVarInt(const TCHAR* Name, int32 Value)
			: Var(IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (Var)
			{
				Previous = Var->GetInt();
				Var->Set(Value, ECVF_SetByCode);
			}
		}
		~FScopedCVarInt()
		{
			if (Var)
			{
				Var->Set(Previous, ECVF_SetByCode);
			}
		}
		IConsoleVariable* Var;
		int32 Previous = 0;
	};

	bool ScenarioUsesCombat(EMilBenchmarkScenario Scenario)
	{
		return Scenario == EMilBenchmarkScenario::Idle || Scenario == EMilBenchmarkScenario::Fight || Scenario == EMilBenchmarkScenario::Far
			|| Scenario == EMilBenchmarkScenario::Assault || Scenario == EMilBenchmarkScenario::Mech || Scenario == EMilBenchmarkScenario::Tactics
			|| Scenario == EMilBenchmarkScenario::Combined || Scenario == EMilBenchmarkScenario::Supply || Scenario == EMilBenchmarkScenario::Fortified
			|| Scenario == EMilBenchmarkScenario::Armor || (Scenario == EMilBenchmarkScenario::Urban || Scenario == EMilBenchmarkScenario::Urban2 || Scenario == EMilBenchmarkScenario::Urban3) || Scenario == EMilBenchmarkScenario::Brigade || Scenario == EMilBenchmarkScenario::Mech2
			|| Scenario == EMilBenchmarkScenario::Air || Scenario == EMilBenchmarkScenario::Naval
			|| Scenario == EMilBenchmarkScenario::UnitTactics || Scenario == EMilBenchmarkScenario::Strategy
			|| Scenario == EMilBenchmarkScenario::Recon || Scenario == EMilBenchmarkScenario::Conceal
			|| Scenario == EMilBenchmarkScenario::Night;
	}
}

bool UMilBenchmarkSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

int32 UMilBenchmarkSubsystem::SpawnForces(int32 Soldiers, float InFrontDistance, const UMilOrgTemplate* TemplateOverride, float SpacingScale)
{
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	const UMilOrgTemplate* Template = TemplateOverride ? TemplateOverride : Settings->BenchmarkOrgTemplate.LoadSynchronous();
	if (!Template || Settings->BenchmarkFactions.Num() != 2)
	{
		UE_LOG(LogMilSim, Error, TEXT("Benchmark: BenchmarkOrgTemplate bzw. zwei BenchmarkFactions in den Projekteinstellungen fehlen."));
		return 0;
	}
	UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>();
	const FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	SideFactions = Settings->BenchmarkFactions;

	const int32 UnitsBefore = Store.Num();
	const int32 PerSide = FMath::DivideAndRoundUp(FMath::Max(Soldiers, 2), 2);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Direction = Side == 0 ? -1.f : 1.f; // Seite 0 im Westen (Blick +X), Seite 1 im Osten (Blick -X)
		const float Yaw = Side == 0 ? 0.f : 180.f;
		int32 SideSoldiers = 0;
		int32 OrgsPerSide = 0;
		int32 Index = 0;
		while (SideSoldiers < PerSide)
		{
			// Spalten quer zur Front, Reihen nach hinten; erste Reihe an der Front
			const int32 Columns = SpacingScale > 1.f ? MaxColumns / 2 : MaxColumns;
			const int32 Column = Index % Columns;
			const int32 Row = Index / Columns;
			++Index;
			// Spaltenzahl der Reihe fuer die Zentrierung erst nach der Verbandsgroesse bekannt -> volle Breite
			const FVector Location(Direction * (InFrontDistance + Row * RowSpacing * SpacingScale), (Column - (Columns - 1) * 0.5f) * ColumnSpacing * SpacingScale, 0.f);
			const FTransform Origin(FRotator(0.f, Yaw, 0.f), Location);
			const int32 Before = Store.Num();
			const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, SideFactions[Side], Origin, 250.f);
			if (!Org.IsValid() || Store.Num() == Before)
			{
				UE_LOG(LogMilSim, Error, TEXT("Benchmark: Verband konnte nicht erzeugt werden."));
				break;
			}
			Formations->SnapOrgToFormation(Org, Origin);
			SpawnedOrgs[Side].Add(Org);
			SideSoldiers += Store.Num() - Before;
			++OrgsPerSide;
		}
		UE_LOG(LogMilSim, Log, TEXT("Benchmark: %s %d Soldaten in %d Verbaenden"), *SideFactions[Side].ToString(), SideSoldiers, OrgsPerSide);
	}
	return Store.Num() - UnitsBefore;
}

void UMilBenchmarkSubsystem::SpawnLogistics()
{
	// Lastfall Supply (P6-M7): Munition aller Soldaten auf 35 %, je Seite ein Depot hinter dem letzten Glied und ein
	// Logistiktrupp je vier Zuege neben dem Depot
	UWorld* World = GetWorld();
	const UMilOrgTemplate* Template = GetDefault<UMilSimSettings>()->BenchmarkLogisticsTemplate.LoadSynchronous();
	if (!Template)
	{
		UE_LOG(LogMilSim, Error, TEXT("Benchmark Supply: BenchmarkLogisticsTemplate fehlt in den Projekteinstellungen."));
		return;
	}
	UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
	FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
	const FMilOrganizationModel& Model = Orgs->GetModel();
	const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle"), false);
	const FGameplayTag Grenade = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Grenade"), false);
	const FGameplayTag Fuel = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Fuel"), false);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Direction = Side == 0 ? -1.f : 1.f;
		float Rear = FrontDistance;
		for (const FMilOrgId Org : SpawnedOrgs[Side])
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			for (const FMilUnitId Unit : Units)
			{
				Rear = FMath::Max(Rear, static_cast<float>(FMath::Abs(Store.FindTransform(Unit)->Location.X)));
				FMilUnitWeaponState* Weapon = Store.FindWeaponStateMutable(Unit);
				const int32 Keep = FMath::Max(1, Weapon->Magazines.Num() * 35 / 100);
				for (int32 m = 0; m < Weapon->Magazines.Num(); ++m)
				{
					Weapon->Magazines[m] = m < Keep ? Weapon->Magazines[m] : 0;
				}
			}
		}
		const FVector DepotLocation(Direction * (Rear + 6000.f), 0.f, 0.f);
		AMilDepotActor* Depot = World->SpawnActorDeferred<AMilDepotActor>(AMilDepotActor::StaticClass(), FTransform(DepotLocation));
		Depot->DepotName = FString::Printf(TEXT("Depot %d"), Side);
		Depot->Faction = SideFactions[Side];
		Depot->Radius = 4000.f;
		Depot->StartStock = { { Rifle, 500000.f }, { Grenade, 5000.f }, { Fuel, 50000.f } };
		Depot->FinishSpawning(FTransform(DepotLocation));
		const int32 Teams = FMath::Max(1, FMath::DivideAndRoundUp(SpawnedOrgs[Side].Num(), 4));
		for (int32 t = 0; t < Teams; ++t)
		{
			const FVector Location = DepotLocation + FVector(Direction * 3000.f, (t - (Teams - 1) * 0.5f) * 2500.f, 0.f);
			const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, SideFactions[Side], FTransform(FRotator(0.f, Side == 0 ? 0.f : 180.f, 0.f), Location), 250.f);
			if (Team.IsValid())
			{
				LogisticsTeams[Side].Add(Team);
			}
		}
		UE_LOG(LogMilSim, Log, TEXT("Benchmark Supply: %s Depot bei x = %.0f m, %d Logistiktrupps"), *SideFactions[Side].ToString(), DepotLocation.X / 100.f,
			LogisticsTeams[Side].Num());
	}
}

void UMilBenchmarkSubsystem::SpawnFortifications()
{
	// Lastfall Fortified (ENG-M7): je Unterverband der Seite 1 ein Grabenabschnitt am Schwerpunkt, Front nach Westen
	UWorld* World = GetWorld();
	UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
	const UMilStructureDefinition* Trench = Engineering ? Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Trench"), false)) : nullptr;
	if (!Trench)
	{
		UE_LOG(LogMilSim, Error, TEXT("Benchmark Fortified: Graben-Definition fehlt (StructureDefinitions)."));
		return;
	}
	const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
	const FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	int32 Count = 0;
	for (const FMilOrgId Org : SpawnedOrgs[1])
	{
		const FMilOrgNode* Node = Model.FindOrg(Org);
		TArray<FMilOrgId> Parts = Node && !Node->Children.IsEmpty() ? Node->Children : TArray<FMilOrgId>({ Org });
		for (const FMilOrgId Part : Parts)
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Part, Units);
			FVector Center;
			if (Store.ComputeCentroid(Units, Center))
			{
				// Graben quer zur Front (Laengsachse Y): Yaw 180 = Front nach Westen
				Engineering->RegisterStructure(*Trench, Center, 180.f, SideFactions[1]);
				++Count;
			}
		}
	}
	Engineering->UpdateOccupancy();
	UE_LOG(LogMilSim, Log, TEXT("Benchmark Fortified: %d Grabenabschnitte"), Count);
}

void UMilBenchmarkSubsystem::SpawnUrban(FMilBenchmarkResult& Result, bool bUrban2, bool bUrban3)
{
	UrbanTargets.Reset();
	UWorld* World = GetWorld();
	UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	TArray<const UMilStructureDefinition*> Types;
	for (const TSoftObjectPtr<UMilStructureDefinition>& Soft : bUrban2 ? Settings->BenchmarkUrban2Buildings : Settings->BenchmarkUrbanBuildings)
	{
		if (const UMilStructureDefinition* Definition = Soft.LoadSynchronous())
		{
			Types.Add(Definition);
		}
	}
	if (!Engineering || Types.IsEmpty())
	{
		UE_LOG(LogMilSim, Error, TEXT("Benchmark Urban: BenchmarkUrbanBuildings fehlen."));
		return;
	}
	const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
	const FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	// je Zug der Seite 1: die Gebaeude 15 m hinter dem Schwerpunkt nebeneinander, Front nach Westen; der Zug besetzt das erste
	for (const FMilOrgId Org : SpawnedOrgs[1])
	{
		TArray<FMilUnitId> Units;
		Model.CollectUnitsRecursive(Org, Units);
		FVector Center;
		if (!Store.ComputeCentroid(Units, Center))
		{
			continue;
		}
		int32 First = INDEX_NONE;
		for (int32 t = 0; t < Types.Num(); ++t)
		{
			const UMilStructureDefinition& Type = *Types[t];
			const FVector At = Center + FVector(1500.f, (t - (Types.Num() - 1) * 0.5f) * 2400.f, 0.f);
			const FTransform Transform(FRotator(0.f, 180.f, 0.f), At + FVector(0.f, 0.f, Type.GetTotalHeight() * 0.5f));
			AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
			if (!Actor)
			{
				continue;
			}
			Actor->Definition = &Type;
			Actor->FinishSpawning(Transform);
			++Result.BuildingsAtStart;
			if (bUrban3)
			{
				// S-M8: Der Bauteilsatz wird im Gefecht veraendert - eine Oeffnung ist verbarrikadiert, in der
				// Rueckwand klafft ein Mauerbruch. Beides setzt die Bauteile des Gebaeudes neu.
				const TArray<FMilBuildingOpening> Openings = Actor->GetOpenings();
				const int32 Window = Openings.IndexOfByPredicate(
					[](const FMilBuildingOpening& O) { return O.Kind == EMilSlotKind::Window && O.Floor == 0; });
				if (Window != INDEX_NONE)
				{
					Actor->SetOpeningState(Window, EMilOpeningState::Barricaded);
				}
				Actor->AddBreach(At + FVector(Type.HalfExtent.X, 0.f, 100.f));
			}
			First = First == INDEX_NONE ? Actor->GetStructureIndex() : First;
		}
		if (First != INDEX_NONE)
		{
			Result.OccupiedAtStart += Engineering->StartOccupy(Units, Engineering->GetStructures()[First].Location, SideFactions[1]);
			UrbanTargets.Add(Engineering->GetStructures()[First].Location);
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Benchmark Urban: %d Gebaeude, %d Soldaten besetzen"), Result.BuildingsAtStart, Result.OccupiedAtStart);
}

void UMilBenchmarkSubsystem::SetupStrategyPlans()
{
	UWorld* World = GetWorld();
	UMilStrategySubsystem* Strategy = World ? World->GetSubsystem<UMilStrategySubsystem>() : nullptr;
	const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	const UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	if (!Strategy || !Orgs || !Units || SideFactions.Num() != 2)
	{
		return;
	}
	// Schwerpunkt und Ausdehnung je Seite aus den Standorten der Verbaende
	FVector2D Centre[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
	FVector2D Extent[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
	TArray<float> Strength[2];
	TArray<FVector2D> Spots[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const FMilOrgId Org : SpawnedOrgs[Side])
		{
			TArray<FMilUnitId> Members;
			Orgs->GetModel().CollectUnitsRecursive(Org, Members);
			FVector Spot;
			if (!Units->GetStore().ComputeCentroid(Members, Spot))
			{
				continue;
			}
			int32 Able = 0;
			for (const FMilUnitId Unit : Members)
			{
				Able += Units->GetStore().CanAct(Unit) ? 1 : 0;
			}
			Spots[Side].Add(FVector2D(Spot));
			Strength[Side].Add(static_cast<float>(Able));
		}
		if (Spots[Side].IsEmpty())
		{
			return;
		}
		FBox2D Box(ForceInit);
		for (const FVector2D& Spot : Spots[Side])
		{
			Box += Spot;
		}
		Centre[Side] = Box.GetCenter();
		// Mindestens 100 m x 300 m, damit Streifen und Raeume nicht entarten
		Extent[Side] = FVector2D(FMath::Max(Box.GetExtent().X, 10000.0), FMath::Max(Box.GetExtent().Y, 30000.0));
	}

	for (int32 Side = 0; Side < 2; ++Side)
	{
		FMilStrategyValues Values;
		Values.Role = Side == 0 ? EMilStrategyRole::Attack : EMilStrategyRole::Defend;
		Values.Lanes = Side == 0 ? 3 : 2;
		Values.MainEffortFraction = Side == 0 ? 0.6f : 0.5f;
		Values.MainEffortSide = EMilMainEffortSide::Center;
		Values.ReserveFraction = 0.2f;
		Values.ScreenFraction = Side == 0 ? 0.f : 0.15f;
		Values.Echelons = Side == 0 ? 1 : 2;
		Values.PhaseLines = Side == 0 ? 2 : 0;
		// Kurze Fristen, damit Beurteilung, Phasenfortschritt und Wechsel in den gemessenen 30 s vorkommen
		Values.MinimumSeconds = 5.f;
		Values.StalledSeconds = 10.f;
		Values.StalledLossFraction = 0.f;
		Values.AbandonStrengthRatio = 0.f;	// kein Abbruch: der Lastfall soll im Angriff bleiben
		FMilStrategyArea Area;
		Area.Center = Centre[Side];
		Area.HalfExtent = Extent[Side];
		Area.FacingYaw = Side == 0 ? 0.f : 180.f;
		FMilStrategyPlan Plan = MilSim::Strategy::MakePlan(Values, Area, Centre[1 - Side]);
		TArray<FMilOrgId> Assigned;
		for (int32 k = 0; k < Spots[Side].Num(); ++k)
		{
			Assigned.Add(SpawnedOrgs[Side][k]);
		}
		MilSim::Strategy::AssignOrgs(Plan, Assigned, Strength[Side]);
		Strategy->SetPlanForTest(Side, Plan, 0.f, SideFactions[Side]);
		UE_LOG(LogMilSim, Log, TEXT("Benchmark Strategy: Seite %d %s, %d Streifen, %d Verbaende verteilt"),
			Side, Side == 0 ? TEXT("Angriff") : TEXT("Verteidigung"), Plan.Lanes.Num(), Plan.Assignments.Num());
	}
	Strategy->AssessInterval = 5.f;
}

void UMilBenchmarkSubsystem::SpawnSmokeScreens()
{
	UMilSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UMilSmokeSubsystem>();
	const FMilOrganizationModel& Model = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
	const FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	if (!Smoke)
	{
		return;
	}
	// Nebelwand 60 m vor der Front jedes zweiten Verbandes (Seite 0 nach Osten, Seite 1 nach Westen)
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 o = 0; o < SpawnedOrgs[Side].Num(); o += 2)
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(SpawnedOrgs[Side][o], Units);
			FVector Center;
			if (Store.ComputeCentroid(Units, Center))
			{
				Smoke->AddCloud(Center + FVector(Side == 0 ? 6000.f : -6000.f, 0.f, 0.f), GetDefault<UMilSimSettings>()->Smoke.ShellRadius);
			}
		}
	}
}

void UMilBenchmarkSubsystem::CollectUnits(int32 Side, TArray<FMilUnitId>& OutUnits) const
{
	const FMilOrganizationModel& Model = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
	for (const FMilOrgId Org : SpawnedOrgs[Side])
	{
		Model.CollectUnitsRecursive(Org, OutUnits);
	}
}

void UMilBenchmarkSubsystem::IssueScenarioOrders(EMilBenchmarkScenario Scenario)
{
	if (Scenario == EMilBenchmarkScenario::Idle || SideFactions.Num() != 2)
	{
		return;
	}
	UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>();
	const FMilOrganizationModel& Model = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
	const FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();

	// Zaehler ueber alle Verbaende beider Seiten (UT-M12): verteilt die Spielweisen reihum und reproduzierbar
	int32 OrgCounter = 0;
	auto Submit = [&](int32 Side, const TArray<FMilUnitId>& Units)
	{
		if (Units.IsEmpty() || ((Scenario == EMilBenchmarkScenario::Fortified || (Scenario == EMilBenchmarkScenario::Urban || Scenario == EMilBenchmarkScenario::Urban2 || Scenario == EMilBenchmarkScenario::Urban3) || Scenario == EMilBenchmarkScenario::Brigade || Scenario == EMilBenchmarkScenario::Strategy
			|| Scenario == EMilBenchmarkScenario::Conceal) && Side == 1))
		{
			return;
		}
		FVector Centroid = FVector::ZeroVector;
		for (const FMilUnitId Unit : Units)
		{
			Centroid += Store.FindTransform(Unit)->Location;
		}
		Centroid /= Units.Num();
		FMilCommandRequest Request;
		Request.IssuerFaction = SideFactions[Side];
		// Angriff: Auftrag an genau einen Verband -> Befehlskette nach dessen Doktrin; 200 m nach vorn (Fronten treffen sich)
		// Lastfall Strategy (ST-M9): wie Brigade - Seite 0 greift nach Doktrin an, Seite 1 fuehrt die KI nach
		// ihrem Abwehrplan (kein Befehl, siehe oben)
		const bool bAssault = Scenario == EMilBenchmarkScenario::Assault || Scenario == EMilBenchmarkScenario::Combined || Scenario == EMilBenchmarkScenario::Brigade
			|| Scenario == EMilBenchmarkScenario::Strategy
			|| Scenario == EMilBenchmarkScenario::Air
			|| (Scenario == EMilBenchmarkScenario::Naval && Side == 0)	// B-M8: die Landung greift an
			|| Scenario == EMilBenchmarkScenario::Mech2
			|| Scenario == EMilBenchmarkScenario::Conceal	// TA-M7: Seite 0 greift die getarnten Verteidiger an
			|| ((Scenario == EMilBenchmarkScenario::Fortified || (Scenario == EMilBenchmarkScenario::Urban || Scenario == EMilBenchmarkScenario::Urban2 || Scenario == EMilBenchmarkScenario::Urban3)) && Side == 0);
		const float Advance = bAssault ? 2.f * AdvanceDistance : AdvanceDistance;
		Request.CommandType = bAssault ? MilSimTags::Command_Assault : MilSimTags::Command_MoveFast;
		Request.Units = Units;
		Request.TargetLocation = Centroid + FVector(Side == 0 ? Advance : -Advance, 0.f, 0.f);
		if (Scenario == EMilBenchmarkScenario::Tactics)
		{
			// Taktikkapitel (T-M9): Seite 0 greift ueberschlagend 200 m nach vorn an, Seite 1 verteidigt am Ort
			Request.CommandType = MilSimTags::Command_Tactic;
			// N-M8: Angriff mit Einbruch (Handgranaten, Nahkampf)
			Request.ParameterTag = FGameplayTag::RequestGameplayTag(Side == 0 ? TEXT("MilSim.Tactic.Attack") : TEXT("MilSim.Tactic.Defend"));
			Request.TargetLocation = Side == 0 ? Centroid + FVector(2.f * AdvanceDistance, 0.f, 0.f) : Centroid;
		}
		if (Scenario == EMilBenchmarkScenario::UnitTactics)
		{
			// UT-M12: Jeder Verband bekommt eine andere Spielweise - die Varianten sollen alle zugleich
			// laufen, nicht eine nach der anderen. OrgCounter laeuft ueber alle Verbaende beider Seiten und
			// macht die Verteilung reproduzierbar.
			const int32 k = OrgCounter++;
			if (Side == 0)
			{
				Request.CommandType = MilSimTags::Command_Assault;
				Request.TargetLocation = Centroid + FVector(2.f * AdvanceDistance, 0.f, 0.f);
				Request.Options.AttackVariant = static_cast<EMilAttackVariant>(k % 6);
				Request.Options.MarchType = static_cast<EMilMarchType>(k % 6);
				if (k % 4 == 3)
				{
					// Jeder vierte klaert auf, statt anzugreifen: Spruenge mit Beobachtungshalt, also viele
					// kleine Teilauftraege - die teuerste Form eines Auftrags in diesem Kapitel.
					Request.CommandType = MilSimTags::Command_Recon;
				}
			}
			else
			{
				Request.CommandType = MilSimTags::Command_Defend;
				Request.TargetLocation = Centroid;
				Request.Options.DefenceVariant = static_cast<EMilDefenceVariant>(k % 5);
				Request.Options.WithdrawVariant = static_cast<EMilWithdrawVariant>(k % 5);
				Request.Options.Hold.ReleaseLossFraction = 0.6f;
				if (k % 4 == 3)
				{
					// Jeder vierte haelt sich als Reserve bereit und greift von selbst ein
					Request.CommandType = MilSimTags::Command_Reserve;
					Request.TargetLocation = Centroid + FVector(-AdvanceDistance, 0.f, 0.f);
					Request.Options.ReserveTrigger.NeighbourStrengthBelow = 0.5f;
					Request.Options.ReserveTrigger.EnemyWithinCm = 30000.f;
				}
			}
		}
		if ((Scenario == EMilBenchmarkScenario::Urban2 || Scenario == EMilBenchmarkScenario::Urban3) && Side == 0 && !UrbanTargets.IsEmpty())
		{
			// H2-M8: das gegenueberliegende besetzte Gebaeude Raum fuer Raum raeumen
			const FVector Ahead = Centroid + FVector(Advance, 0.f, 0.f);
			FVector Best = UrbanTargets[0];
			for (const FVector& T : UrbanTargets) { Best = FVector::DistSquared2D(T, Ahead) < FVector::DistSquared2D(Best, Ahead) ? T : Best; }
			Request.CommandType = MilSimTags::Command_ClearBuilding;
			Request.TargetLocation = Best;
		}
		const FMilCommandResult Result = Commands->SubmitRequest(Request);
		if (!Result.IsAccepted())
		{
			UE_LOG(LogMilSim, Warning, TEXT("Benchmark: Befehl abgelehnt (%d Einheiten)."), Units.Num());
		}
		if (Scenario == EMilBenchmarkScenario::UnitTactics && Side == 1)
		{
			// UT-M8: Die Verteidiger graben sich ein - je Soldat ein Loch, in zwei Bauphasen. Das laeuft
			// neben dem Verteidigungsauftrag weiter und belastet das Pioniersystem.
			FMilCommandRequest Fortify;
			Fortify.IssuerFaction = SideFactions[Side];
			Fortify.CommandType = MilSimTags::Command_Fortify;
			Fortify.Units = Units;
			Fortify.TargetLocation = Centroid + FVector(AdvanceDistance, 0.f, 0.f);	// Front zum Gegner
			Commands->SubmitRequest(Fortify);
		}
		if (Scenario == EMilBenchmarkScenario::Combined)
		{
			// E-M10: Moerserfeuer auf die gegnerische Front (gespiegelt), Moerser des eigenen Verbandes in Rufweite
			FMilCommandRequest Fire;
			Fire.IssuerFaction = SideFactions[Side];
			Fire.CommandType = MilSimTags::Command_FireMission;
			Fire.Units = Units;
			Fire.TargetLocation = FVector(-Centroid.X, Centroid.Y, Centroid.Z);
			Commands->SubmitRequest(Fire);
		}
	};

	// Lastfall Supply (P6-M7): jeder Logistiktrupp versorgt zu Beginn einen Zug seiner Seite (jeden vierten)
	if (Scenario == EMilBenchmarkScenario::Supply)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (int32 t = 0; t < LogisticsTeams[Side].Num(); ++t)
			{
				const int32 TargetIndex = FMath::Min(t * 4, SpawnedOrgs[Side].Num() - 1);
				TArray<FMilUnitId> TeamUnits, TargetUnits;
				Model.CollectUnitsRecursive(LogisticsTeams[Side][t], TeamUnits);
				Model.CollectUnitsRecursive(SpawnedOrgs[Side][TargetIndex], TargetUnits);
				if (TeamUnits.IsEmpty() || TargetUnits.IsEmpty())
				{
					continue;
				}
				FMilCommandRequest Resupply;
				Resupply.IssuerFaction = SideFactions[Side];
				Resupply.CommandType = MilSimTags::Command_Resupply;
				Resupply.Units = TeamUnits;
				Resupply.TargetUnit = TargetUnits[0];
				Commands->SubmitRequest(Resupply);
			}
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Scenario == EMilBenchmarkScenario::Order)
		{
			TArray<FMilUnitId> Units;
			CollectUnits(Side, Units);
			Submit(Side, Units);
			continue;
		}
		for (const FMilOrgId Org : SpawnedOrgs[Side])
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			Submit(Side, Units);
		}
	}
}

FMilBenchmarkResult UMilBenchmarkSubsystem::Run(const FMilBenchmarkConfig& Config)
{
	FMilBenchmarkResult Result;
	Result.Config = Config;
	UWorld* World = GetWorld();
	UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
	UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
	const FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	if (!Simulation || !Combat)
	{
		return Result;
	}

	if (!HasSpawnedForces())
	{
		const double SpawnStart = FPlatformTime::Seconds();
		Simulation->ResetStepPhase(); // definierter Szenariostart (reproduzierbar)
		const UMilOrgTemplate* MechTemplate = (Config.Scenario == EMilBenchmarkScenario::Mech || Config.Scenario == EMilBenchmarkScenario::Conceal) ? GetDefault<UMilSimSettings>()->BenchmarkMechTemplate.LoadSynchronous()
			: Config.Scenario == EMilBenchmarkScenario::Armor ? GetDefault<UMilSimSettings>()->BenchmarkArmorTemplate.LoadSynchronous()
			: Config.Scenario == EMilBenchmarkScenario::Mech2 ? GetDefault<UMilSimSettings>()->BenchmarkMech2Template.LoadSynchronous() : nullptr;
		const UMilOrgTemplate* CombinedTemplate = Config.Scenario == EMilBenchmarkScenario::Combined ? GetDefault<UMilSimSettings>()->BenchmarkCombinedTemplate.LoadSynchronous()
			: Config.Scenario == EMilBenchmarkScenario::Brigade ? GetDefault<UMilSimSettings>()->BenchmarkBrigadeTemplate.LoadSynchronous() : nullptr;
		Result.SpawnedSoldiers = SpawnForces(Config.Soldiers, Config.Scenario == EMilBenchmarkScenario::Far ? FarFrontDistance
			: Config.Scenario == EMilBenchmarkScenario::Night ? NightFrontDistance : FrontDistance,
			CombinedTemplate ? CombinedTemplate : MechTemplate, Config.Scenario == EMilBenchmarkScenario::Brigade ? BrigadeSpacingScale : 1.f);
		if (MechTemplate)
		{
			// Mech (P5-M9): aufsitzen, soweit Plaetze frei sind
			if (UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>())
			{
				for (int32 Side = 0; Side < 2; ++Side)
				{
					for (const FMilOrgId Org : SpawnedOrgs[Side])
					{
						Result.MountedSoldiersAtStart += Crew->MountImmediately(Org);
					}
				}
			}
		}
		if (Config.Scenario == EMilBenchmarkScenario::Supply)
		{
			SpawnLogistics();
		}
		if (Config.Scenario == EMilBenchmarkScenario::Fortified)
		{
			SpawnFortifications();
		}
		if (Config.Scenario == EMilBenchmarkScenario::Urban || Config.Scenario == EMilBenchmarkScenario::Urban2
			|| Config.Scenario == EMilBenchmarkScenario::Urban3)
		{
			SpawnUrban(Result, Config.Scenario == EMilBenchmarkScenario::Urban2 || Config.Scenario == EMilBenchmarkScenario::Urban3,
				Config.Scenario == EMilBenchmarkScenario::Urban3);
		}
		if (Config.Scenario == EMilBenchmarkScenario::Air)
		{
			SpawnAirWar(Result);
		}
		if (Config.Scenario == EMilBenchmarkScenario::Recon)
		{
			SpawnRecon(Result);
		}
		if (Config.Scenario == EMilBenchmarkScenario::Conceal)
		{
			// TA-M7: Die Fahrzeuge der Verteidiger stehen schon unter Tarnnetz (Tarnarbeit abgeschlossen).
			// Die Soldaten bleiben aufgesessen; ohne Befehl bleibt Seite 1 am Ort, das Netz bleibt also.
			if (UMilVehicleSubsystem* VehicleSys = World->GetSubsystem<UMilVehicleSubsystem>())
			{
				FMilVehicleStore& VStore = VehicleSys->GetStoreMutable();
				for (int32 v = 0; v < VStore.Num(); ++v)
				{
					if (VStore.GetIdentities()[v].Faction == SideFactions[1])
					{
						VStore.GetStatesMutable()[v].CamoSeconds = MilSim::Perception::NetCamoSeconds;
						VStore.GetStatesMutable()[v].bCamouflaging = false;
						++Result.ConcealedVehiclesAtStart;
					}
				}
			}
			UE_LOG(LogMilSim, Log, TEXT("Benchmark Conceal: %d Fahrzeuge der Seite 1 unter Tarnnetz"), Result.ConcealedVehiclesAtStart);
		}
		if (Config.Scenario == EMilBenchmarkScenario::Naval)
		{
			SpawnNaval(Result);
		}
		if (Config.Scenario == EMilBenchmarkScenario::Armor)
		{
			SpawnSmokeScreens();
			if (const UMilSmokeSubsystem* Smoke = World->GetSubsystem<UMilSmokeSubsystem>())
			{
				Result.SmokeCloudsAtStart = Smoke->GetClouds().Num();
			}
		}
		if (Config.Scenario == EMilBenchmarkScenario::Strategy)
		{
			SetupStrategyPlans();
		}
		if (Config.Scenario == EMilBenchmarkScenario::UnitTactics)
		{
			// UT-M1: Die Profilvorlagen reihum auf die Verbaende - damit laufen alle Spielweisen zugleich.
			UMilOrganizationSubsystem* OrgSys = World->GetSubsystem<UMilOrganizationSubsystem>();
			TArray<const UMilTacticalProfile*> Profiles;
			for (const TSoftObjectPtr<UMilTacticalProfile>& Soft : GetDefault<UMilSimSettings>()->TacticalProfiles)
			{
				if (const UMilTacticalProfile* Profile = Soft.LoadSynchronous())
				{
					Profiles.Add(Profile);
				}
			}
			if (OrgSys && !Profiles.IsEmpty())
			{
				int32 n = 0;
				for (int32 Side = 0; Side < 2; ++Side)
				{
					for (const FMilOrgId Org : SpawnedOrgs[Side])
					{
						OrgSys->SetProfile(Org, Profiles[n++ % Profiles.Num()]);
					}
				}
			}
		}
		if (Config.Scenario == EMilBenchmarkScenario::Tactics)
		{
			// N-M8: gemischte Erfahrung (Stufe je Verband reihum, reproduzierbar)
			UMilUnitSubsystem* UnitSys = World->GetSubsystem<UMilUnitSubsystem>();
			const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
			for (int32 Side = 0; Side < 2; ++Side)
			{
				for (int32 o = 0; o < SpawnedOrgs[Side].Num(); ++o)
				{
					TArray<FMilUnitId> OrgUnits;
					Model.CollectUnitsRecursive(SpawnedOrgs[Side][o], OrgUnits);
					for (const FMilUnitId Unit : OrgUnits)
					{
						UnitSys->SetExperienceLevel(Unit, o % 5);
					}
				}
			}
		}
		Result.SpawnMilliseconds = (FPlatformTime::Seconds() - SpawnStart) * 1000.0;
	}
	else
	{
		TArray<FMilUnitId> Existing;
		CollectUnits(0, Existing);
		CollectUnits(1, Existing);
		Result.SpawnedSoldiers = Existing.Num();
	}
	Result.SpawnedOrgs = SpawnedOrgs[0].Num() + SpawnedOrgs[1].Num();
	if (Result.SpawnedSoldiers == 0)
	{
		return Result;
	}

	const bool bCombat = ScenarioUsesCombat(Config.Scenario);
	FScopedCVarInt CombatEnabled(TEXT("MilSim.Combat.Enabled"), bCombat ? 1 : 0);
	FScopedCVarInt AIEnabled(TEXT("MilSim.AI.Enabled"), bCombat ? 1 : 0);
	// Idle misst die Grundlast im Stand: kein Eingraben/Besetzen (Pionier-KI aus)
	FScopedCVarInt AIEngineering(TEXT("MilSim.AI.Engineering"), Config.Scenario == EMilBenchmarkScenario::Idle ? 0 : 1);

	// Fuehrungs-KI und Meldungen ab Szenariostart zaehlen (erste Entscheidung faellt im Vorlauf)
	const UMilOrgAISubsystem* OrgAI = World->GetSubsystem<UMilOrgAISubsystem>();
	const UMilReportSubsystem* ReportSys = World->GetSubsystem<UMilReportSubsystem>();
	const int32 DecisionsBefore = OrgAI ? OrgAI->NumCommandDecisions() : 0;
	const int32 ReportsBefore = ReportSys ? ReportSys->GetAll().Num() : 0;
	Simulation->RunStepsImmediately(FMath::Max(0, Config.WarmupSteps));

	TMap<FMilUnitId, FVector> StartLocations;
	for (const FMilUnitIdentity& Identity : Store.GetIdentities())
	{
		StartLocations.Add(Identity.Id, Store.FindTransform(Identity.Id)->Location);
	}
	const UMilVehicleSubsystem* VehicleSys = World->GetSubsystem<UMilVehicleSubsystem>();
	TMap<FMilVehicleId, FVector> VehicleStarts;
	if (VehicleSys)
	{
		const FMilVehicleStore& VStore = VehicleSys->GetStore();
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			VehicleStarts.Add(VStore.GetIdentities()[v].Id, VStore.GetTransforms()[v].Location);
		}
		Result.SpawnedVehicles = VStore.Num();
	}
	const UMilCombatSubsystem::FFactionStats StartA = Combat->GetFactionStats(SideFactions[0]);
	const UMilCombatSubsystem::FFactionStats StartB = Combat->GetFactionStats(SideFactions[1]);

	FMilSimProfiler& Profiler = Simulation->GetProfiler();
	Profiler.SetCapacity(FMath::Max(1, Config.MeasureSteps));
	const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
	const int32 OrdersBefore = Orders ? Orders->GetCreatedOrderCount() : 0;
	// NA-M7: Nacht (2 Uhr) fuer die Dauer der Messung, danach die Optionen des Szenarios zurueck
	UMilScenarioSubsystem* NightScenario = World->GetSubsystem<UMilScenarioSubsystem>();
	TOptional<FMilScenarioSetup> DaySetup;
	if (Config.Scenario == EMilBenchmarkScenario::Night && NightScenario)
	{
		DaySetup = NightScenario->GetSetup();
		FMilScenarioSetup Night = *DaySetup;
		Night.Options.HourOfDay = 2.f;
		Night.Options.Precipitation = 0.f;
		Night.Options.Fog = 0.f;
		NightScenario->SetSetupForTest(Night);
	}
	const int32 FlaresBefore = World->GetSubsystem<UMilPerceptionSubsystem>() ? World->GetSubsystem<UMilPerceptionSubsystem>()->GetNightFlaresFired() : 0;
	IssueScenarioOrders(Config.Scenario);

	TUniquePtr<FMilStackSampler> Sampler;
	if (CVarMilPerfSample.GetValueOnGameThread() > 0.f)
	{
		Sampler = MakeUnique<FMilStackSampler>(FPlatformTLS::GetCurrentThreadId(), CVarMilPerfSample.GetValueOnGameThread());
		Sampler->Begin();
	}
	const double RunStart = FPlatformTime::Seconds();
	Simulation->RunStepsImmediately(FMath::Max(1, Config.MeasureSteps));
	Result.WallSeconds = FPlatformTime::Seconds() - RunStart;
	if (Sampler)
	{
		Sampler->Finish();
		const FString Title = FString::Printf(TEXT("%s %d"), ScenarioName(Config.Scenario), Config.Soldiers);
		const FString SamplePath = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Benchmarks")
			/ FString::Printf(TEXT("Samples_%s_%d_%s.md"), ScenarioName(Config.Scenario), Config.Soldiers,
				*FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))));
		FFileHelper::SaveStringToFile(Sampler->BuildReport(Title, Profiler.GetSeries(EMilSimSegment::Step).Mean()), *SamplePath,
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		UE_LOG(LogMilSim, Display, TEXT("Benchmark: %d Stichproben -> %s"), Sampler->NumSamples(), *SamplePath);
	}

	double DistanceSum = 0.0;
	for (const TPair<FMilUnitId, FVector>& Pair : StartLocations)
	{
		if (const FMilUnitTransform* Transform = Store.FindTransform(Pair.Key))
		{
			DistanceSum += FVector::Dist2D(Pair.Value, Transform->Location);
		}
	}
	Result.MeanDistanceMovedMeters = StartLocations.IsEmpty() ? 0.0 : DistanceSum / StartLocations.Num() / 100.0;
	const UMilCombatSubsystem::FFactionStats EndA = Combat->GetFactionStats(SideFactions[0]);
	const UMilCombatSubsystem::FFactionStats EndB = Combat->GetFactionStats(SideFactions[1]);
	Result.ShotsFired = (EndA.ShotsFired - StartA.ShotsFired) + (EndB.ShotsFired - StartB.ShotsFired);
	Result.EnemyHits = (EndA.EnemyHits - StartA.EnemyHits) + (EndB.EnemyHits - StartB.EnemyHits);
	Result.VehicleHits = (EndA.VehicleHits - StartA.VehicleHits) + (EndB.VehicleHits - StartB.VehicleHits);
	Result.VehiclesDestroyed = (EndA.VehiclesDestroyed - StartA.VehiclesDestroyed) + (EndB.VehiclesDestroyed - StartB.VehiclesDestroyed);
	if (VehicleSys && !VehicleStarts.IsEmpty())
	{
		double Sum = 0.0;
		for (const TPair<FMilVehicleId, FVector>& Pair : VehicleStarts)
		{
			if (const FMilVehicleTransform* T = VehicleSys->GetStore().FindTransform(Pair.Key))
			{
				Sum += FVector::Dist2D(Pair.Value, T->Location);
			}
		}
		Result.MeanVehicleDistanceMeters = Sum / VehicleStarts.Num() / 100.0;
	}
	Result.ActiveSoldiersAtEnd = static_cast<int32>(Profiler.GetCounterSeries(EMilSimCounter::ActiveUnits).Last());
	Result.AggregatedSoldiersAtEnd = static_cast<int32>(Profiler.GetCounterSeries(EMilSimCounter::AggregatedUnits).Last());
	Result.StoreBytes = static_cast<int64>(Store.GetAllocatedSize());
	Result.OrdersCreated = Orders ? Orders->GetCreatedOrderCount() - OrdersBefore : 0;
	Result.CommandAIDecisions = OrgAI ? OrgAI->NumCommandDecisions() - DecisionsBefore : 0;
	Result.Reports = ReportSys ? FMath::Max(0, ReportSys->GetAll().Num() - ReportsBefore) : 0;
	if (Config.Scenario == EMilBenchmarkScenario::Recon)
	{
		const UMilDroneSubsystem* DroneSys = World->GetSubsystem<UMilDroneSubsystem>();
		const UMilCommandSubsystem* CommandSys = World->GetSubsystem<UMilCommandSubsystem>();
		Result.ReconDronesAtStart = DroneSys ? DroneSys->NumLaunches() : 0;
		Result.ReconReports = CommandSys ? CommandSys->GetReconContactReports() : 0;
	}
	if (const UMilCoverSubsystem* Cover = World->GetSubsystem<UMilCoverSubsystem>())
	{
		for (const uint8 InCover : Cover->GetCoverMask())
		{
			Result.SoldiersInCoverAtEnd += InCover ? 1 : 0;
		}
	}
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		Result.SuppressedSoldiersAtEnd += Store.GetMorale()[i].Suppression > 0.3f && Store.CanAct(Store.GetIdentities()[i].Id) ? 1 : 0;
	}
	Result.bValid = true;
	if (const UMilPerceptionSubsystem* FlarePerception = World->GetSubsystem<UMilPerceptionSubsystem>())
	{
		Result.NightFlares = FlarePerception->GetNightFlaresFired() - FlaresBefore;
	}
	if (DaySetup.IsSet() && NightScenario)
	{
		NightScenario->SetSetupForTest(DaySetup.GetValue());
	}
	Result.ReportPath = WriteReport(Result);

	const FMilSampleSeries& Step = Profiler.GetSeries(EMilSimSegment::Step);
	UE_LOG(LogMilSim, Display, TEXT("Benchmark %s %d Soldaten: Schritt Mittel %.2f ms, p95 %.2f, p99 %.2f, max %.2f | Befehle max %.2f ms | %.1f s Echtzeit fuer %d Schritte | Bericht %s"),
		ScenarioName(Config.Scenario), Result.SpawnedSoldiers, Step.Mean(), Step.Percentile(95.0), Step.Percentile(99.0), Step.Max(),
		Profiler.GetSeries(EMilSimSegment::Commands).Max(), Result.WallSeconds, Config.MeasureSteps, *Result.ReportPath);
	LogProfilerSummary();
	return Result;
}

FString UMilBenchmarkSubsystem::WriteReport(const FMilBenchmarkResult& Result) const
{
	const FMilSimProfiler* Profiler = &GetWorld()->GetSubsystem<UMilSimulationSubsystem>()->GetProfiler();

	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("scenario"), ScenarioName(Result.Config.Scenario));
	Root->SetNumberField(TEXT("requestedSoldiers"), Result.Config.Soldiers);
	Root->SetNumberField(TEXT("soldiers"), Result.SpawnedSoldiers);
	Root->SetNumberField(TEXT("orgs"), Result.SpawnedOrgs);
	Root->SetNumberField(TEXT("ordersCreated"), Result.OrdersCreated);
	Root->SetNumberField(TEXT("commandAIDecisions"), Result.CommandAIDecisions);
	Root->SetNumberField(TEXT("reports"), Result.Reports);
	Root->SetNumberField(TEXT("vehicles"), Result.SpawnedVehicles);
	Root->SetNumberField(TEXT("mountedAtStart"), Result.MountedSoldiersAtStart);
	Root->SetNumberField(TEXT("vehicleHits"), Result.VehicleHits);
	Root->SetNumberField(TEXT("vehiclesDestroyed"), Result.VehiclesDestroyed);
	Root->SetNumberField(TEXT("meanVehicleDistanceMeters"), Result.MeanVehicleDistanceMeters);
	Root->SetNumberField(TEXT("soldiersInCoverAtEnd"), Result.SoldiersInCoverAtEnd);
	Root->SetNumberField(TEXT("suppressedSoldiersAtEnd"), Result.SuppressedSoldiersAtEnd);
	Root->SetNumberField(TEXT("warmupSteps"), Result.Config.WarmupSteps);
	Root->SetNumberField(TEXT("measureSteps"), Result.Config.MeasureSteps);
	Root->SetNumberField(TEXT("stepSeconds"), GetWorld()->GetSubsystem<UMilSimulationSubsystem>()->GetClock().GetStepSeconds());
	Root->SetNumberField(TEXT("spawnMs"), Result.SpawnMilliseconds);
	Root->SetNumberField(TEXT("wallSeconds"), Result.WallSeconds);
	Root->SetNumberField(TEXT("storeBytes"), static_cast<double>(Result.StoreBytes));
	Root->SetNumberField(TEXT("activeSoldiersAtEnd"), Result.ActiveSoldiersAtEnd);
	Root->SetNumberField(TEXT("shotsFired"), Result.ShotsFired);
	Root->SetNumberField(TEXT("enemyHits"), Result.EnemyHits);
	Root->SetNumberField(TEXT("meanDistanceMovedMeters"), Result.MeanDistanceMovedMeters);
	Root->SetNumberField(TEXT("aggregatedSoldiersAtEnd"), Result.AggregatedSoldiersAtEnd);
	Root->SetStringField(TEXT("timestamp"), FDateTime::Now().ToIso8601());
	Root->SetStringField(TEXT("cpu"), FPlatformMisc::GetCPUBrand().TrimStartAndEnd());
	Root->SetStringField(TEXT("build"),
#if UE_BUILD_SHIPPING
		TEXT("Shipping")
#elif UE_BUILD_TEST
		TEXT("Test")
#elif UE_BUILD_DEBUG
		TEXT("Debug")
#else
		TEXT("Development")
#endif
		);

	TSharedRef<FJsonObject> Segments = MakeShared<FJsonObject>();
	for (int32 i = 0; i < static_cast<int32>(EMilSimSegment::Frame); ++i)
	{
		const EMilSimSegment Segment = static_cast<EMilSimSegment>(i);
		const FMilSampleSeries& Series = Profiler->GetSeries(Segment);
		TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("meanMs"), Series.Mean());
		Entry->SetNumberField(TEXT("p50Ms"), Series.Percentile(50.0));
		Entry->SetNumberField(TEXT("p95Ms"), Series.Percentile(95.0));
		Entry->SetNumberField(TEXT("p99Ms"), Series.Percentile(99.0));
		Entry->SetNumberField(TEXT("maxMs"), Series.Max());
		Segments->SetObjectField(FMilSimProfiler::GetSegmentName(Segment), Entry);
	}
	Root->SetObjectField(TEXT("segments"), Segments);

	TSharedRef<FJsonObject> Counters = MakeShared<FJsonObject>();
	for (int32 i = 0; i < static_cast<int32>(EMilSimCounter::Count); ++i)
	{
		const EMilSimCounter Counter = static_cast<EMilSimCounter>(i);
		const FMilSampleSeries& Series = Profiler->GetCounterSeries(Counter);
		TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("mean"), Series.Mean());
		Entry->SetNumberField(TEXT("max"), Series.Max());
		Counters->SetObjectField(FMilSimProfiler::GetCounterName(Counter), Entry);
	}
	Root->SetObjectField(TEXT("counters"), Counters);

	FString Json;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
	FJsonSerializer::Serialize(Root, Writer);

	const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Benchmarks"));
	const FString Path = Directory / FString::Printf(TEXT("Bench_%s_%d_%s.json"), ScenarioName(Result.Config.Scenario),
		Result.Config.Soldiers, *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	if (!FFileHelper::SaveStringToFile(Json, *Path))
	{
		UE_LOG(LogMilSim, Error, TEXT("Benchmark: Bericht konnte nicht geschrieben werden: %s"), *Path);
		return FString();
	}

	// Sammeltabelle (eine Zeile je Lauf) fuer den Vergleich ueber Laeufe hinweg
	const FString SummaryPath = Directory / TEXT("summary.csv");
	const FMilSampleSeries& Step = Profiler->GetSeries(EMilSimSegment::Step);
	FString Line;
	if (!FPaths::FileExists(SummaryPath))
	{
		Line += TEXT("timestamp;scenario;soldiers;steps;stepMeanMs;stepP95Ms;stepP99Ms;stepMaxMs;commandsMaxMs;followMeanMs;separationMeanMs;combatMeanMs;navRaycastsMean;losTracesMean;deferredSearchesMean;storeKB;shots;hits;movedM;wallS\n");
	}
	Line += FString::Printf(TEXT("%s;%s;%d;%d;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.3f;%.0f;%.0f;%.0f;%.0f;%d;%d;%.1f;%.1f\n"),
		*FDateTime::Now().ToIso8601(), ScenarioName(Result.Config.Scenario), Result.SpawnedSoldiers, Result.Config.MeasureSteps,
		Step.Mean(), Step.Percentile(95.0), Step.Percentile(99.0), Step.Max(),
		Profiler->GetSeries(EMilSimSegment::Commands).Max(), Profiler->GetSeries(EMilSimSegment::Follow).Mean(),
		Profiler->GetSeries(EMilSimSegment::Separation).Mean(), Profiler->GetSeries(EMilSimSegment::Combat).Mean(),
		Profiler->GetCounterSeries(EMilSimCounter::NavRaycasts).Mean(), Profiler->GetCounterSeries(EMilSimCounter::LineOfSightTraces).Mean(),
		Profiler->GetCounterSeries(EMilSimCounter::TargetSearchesDeferred).Mean(), Result.StoreBytes / 1024.0,
		Result.ShotsFired, Result.EnemyHits, Result.MeanDistanceMovedMeters, Result.WallSeconds);
	FFileHelper::SaveStringToFile(Line, *SummaryPath, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
	return Path;
}

void UMilBenchmarkSubsystem::LogProfilerSummary() const
{
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	if (!Simulation)
	{
		return;
	}
	const FMilSimProfiler& Profiler = Simulation->GetProfiler();
	UE_LOG(LogMilSim, Display, TEXT("%-18s %8s %8s %8s %8s  (ms, %d Proben)"), TEXT("Abschnitt"), TEXT("Mittel"), TEXT("p95"), TEXT("p99"), TEXT("Max"),
		Profiler.GetSeries(EMilSimSegment::Step).Num());
	for (int32 i = 0; i < static_cast<int32>(EMilSimSegment::Count); ++i)
	{
		const EMilSimSegment Segment = static_cast<EMilSimSegment>(i);
		const FMilSampleSeries& Series = Profiler.GetSeries(Segment);
		if (Series.Num() == 0)
		{
			continue;
		}
		UE_LOG(LogMilSim, Display, TEXT("%-18s %8.3f %8.3f %8.3f %8.3f"), FMilSimProfiler::GetSegmentName(Segment),
			Series.Mean(), Series.Percentile(95.0), Series.Percentile(99.0), Series.Max());
	}
	for (int32 i = 0; i < static_cast<int32>(EMilSimCounter::Count); ++i)
	{
		const EMilSimCounter Counter = static_cast<EMilSimCounter>(i);
		const FMilSampleSeries& Series = Profiler.GetCounterSeries(Counter);
		UE_LOG(LogMilSim, Display, TEXT("%-22s Mittel %8.1f  Max %8.0f (je Schritt)"), FMilSimProfiler::GetCounterName(Counter), Series.Mean(), Series.Max());
	}
}

bool UMilBenchmarkSubsystem::ParseScenario(const FString& Text, EMilBenchmarkScenario& OutScenario)
{
	for (const EMilBenchmarkScenario Scenario : { EMilBenchmarkScenario::Idle, EMilBenchmarkScenario::Move, EMilBenchmarkScenario::Fight, EMilBenchmarkScenario::Order, EMilBenchmarkScenario::Far, EMilBenchmarkScenario::Assault, EMilBenchmarkScenario::Mech, EMilBenchmarkScenario::Tactics, EMilBenchmarkScenario::Combined, EMilBenchmarkScenario::Supply, EMilBenchmarkScenario::Fortified, EMilBenchmarkScenario::Armor, EMilBenchmarkScenario::Urban, EMilBenchmarkScenario::Brigade, EMilBenchmarkScenario::Mech2, EMilBenchmarkScenario::Urban2, EMilBenchmarkScenario::Urban3, EMilBenchmarkScenario::Naval, EMilBenchmarkScenario::Air, EMilBenchmarkScenario::UnitTactics, EMilBenchmarkScenario::Strategy, EMilBenchmarkScenario::Recon, EMilBenchmarkScenario::Conceal, EMilBenchmarkScenario::Night })
	{
		if (Text.Equals(ScenarioName(Scenario), ESearchCase::IgnoreCase))
		{
			OutScenario = Scenario;
			return true;
		}
	}
	return false;
}

const TCHAR* UMilBenchmarkSubsystem::ScenarioName(EMilBenchmarkScenario Scenario)
{
	switch (Scenario)
	{
	case EMilBenchmarkScenario::Idle: return TEXT("Idle");
	case EMilBenchmarkScenario::Move: return TEXT("Move");
	case EMilBenchmarkScenario::Fight: return TEXT("Fight");
	case EMilBenchmarkScenario::Order: return TEXT("Order");
	case EMilBenchmarkScenario::Far: return TEXT("Far");
	case EMilBenchmarkScenario::Assault: return TEXT("Assault");
	case EMilBenchmarkScenario::Mech: return TEXT("Mech");
	case EMilBenchmarkScenario::Tactics: return TEXT("Tactics");
	case EMilBenchmarkScenario::Combined: return TEXT("Combined");
	case EMilBenchmarkScenario::Supply: return TEXT("Supply");
	case EMilBenchmarkScenario::Fortified: return TEXT("Fortified");
	case EMilBenchmarkScenario::Armor: return TEXT("Armor");
	case EMilBenchmarkScenario::Urban: return TEXT("Urban");
	case EMilBenchmarkScenario::Brigade: return TEXT("Brigade");
	case EMilBenchmarkScenario::Mech2: return TEXT("Mech2");
	case EMilBenchmarkScenario::Urban2: return TEXT("Urban2");
	case EMilBenchmarkScenario::Urban3: return TEXT("Urban3");
	case EMilBenchmarkScenario::Naval: return TEXT("Naval");
	case EMilBenchmarkScenario::UnitTactics: return TEXT("UnitTactics");
	case EMilBenchmarkScenario::Strategy: return TEXT("Strategy");
	case EMilBenchmarkScenario::Air: return TEXT("Air");
	case EMilBenchmarkScenario::Recon: return TEXT("Recon");
	case EMilBenchmarkScenario::Conceal: return TEXT("Conceal");
	case EMilBenchmarkScenario::Night: return TEXT("Night");
	default: return TEXT("?");
	}
}

// ------------------------------------------------------------------------------------------------ Konsolenbefehle

static FAutoConsoleCommandWithWorldAndArgs GMilBenchRunCommand(
	TEXT("MilSim.Bench.Run"),
	TEXT("Belastungstest: MilSim.Bench.Run <Idle|Move|Fight|Order|Far|Assault|Mech|Tactics|Combined|Supply|Fortified|Armor|Urban|Brigade|Mech2|Urban2|Air|Recon|Conceal|Night> <Soldaten> [Schritte=600]. Blockiert waehrend der Messung; Bericht unter Saved/Benchmarks."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		FMilBenchmarkConfig Config;
		if (!Bench || Args.Num() < 2 || !UMilBenchmarkSubsystem::ParseScenario(Args[0], Config.Scenario))
		{
			UE_LOG(LogMilSim, Warning, TEXT("Aufruf: MilSim.Bench.Run <Idle|Move|Fight|Order|Far|Assault|Mech|Tactics|Combined|Supply|Fortified|Armor|Urban|Brigade|Mech2|Urban2|Air|Recon|Conceal|Night> <Soldaten> [Schritte] (nur im Spiel/PIE)"));
			return;
		}
		Config.Soldiers = FCString::Atoi(*Args[1]);
		if (Args.Num() >= 3)
		{
			Config.MeasureSteps = FMath::Max(1, FCString::Atoi(*Args[2]));
		}
		Bench->Run(Config);
	}));

static FAutoConsoleCommandWithWorldAndArgs GMilBenchSpawnCommand(
	TEXT("MilSim.Bench.Spawn"),
	TEXT("Erzeugt Belastungsverbaende fuer <Soldaten> (fuer Sichtpruefung/Darstellungsmessung im laufenden Spiel)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		if (Bench && Args.Num() >= 1)
		{
			Bench->SpawnForces(FCString::Atoi(*Args[0]));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GMilBenchOrdersCommand(
	TEXT("MilSim.Bench.Orders"),
	TEXT("Erteilt die Befehle eines Lastfalls an die erzeugten Belastungsverbaende: MilSim.Bench.Orders <Move|Fight|Order|Assault>."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		EMilBenchmarkScenario Scenario;
		if (Bench && Args.Num() >= 1 && UMilBenchmarkSubsystem::ParseScenario(Args[0], Scenario))
		{
			Bench->IssueScenarioOrders(Scenario);
		}
	}));

static FAutoConsoleCommandWithWorld GMilBenchReportCommand(
	TEXT("MilSim.Bench.Report"),
	TEXT("Schreibt die Messstatistik der laufenden Simulation ins Log."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr)
		{
			Bench->LogProfilerSummary();
		}
	}));

void UMilBenchmarkSubsystem::SpawnNaval(FMilBenchmarkResult& Result)
{
	// Lastfall Naval (B-M8): Seekrieg neben dem Landgefecht. Die Stress-Karte hat kein Meer, deshalb wird hier
	// ein Kuestenstreifen in die Flaechenkarte gelegt - die Schiffe fahren darauf, der Tiefgang greift, und die
	// Seeminensperren liegen im Fahrwasser. Gemessen werden die Kosten von Schiffen, Wassertiefe, Wassereinbruch,
	// Sonar und Seegang zusaetzlich zum normalen Gefecht.
	UWorld* World = GetWorld();
	UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
	UMilVehicleMovementSubsystem* Movement = World->GetSubsystem<UMilVehicleMovementSubsystem>();
	UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
	UMilSurfaceSubsystem* Surfaces = World->GetSubsystem<UMilSurfaceSubsystem>();
	const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
	const FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	const UMilVehicleDefinition* Corvette = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Corvette.DA_Vehicle_Corvette"));
	const UMilVehicleDefinition* Frigate = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Frigate.DA_Vehicle_Frigate"));
	const UMilVehicleDefinition* Craft = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_LandingCraft.DA_Vehicle_LandingCraft"));
	if (!Vehicles || !Movement || !Corvette || !Frigate || !Craft)
	{
		UE_LOG(LogMilSim, Error, TEXT("Benchmark Naval: Schiffe fehlen."));
		return;
	}
	// Schwerpunkt beider Seiten
	FVector Centers[2] = { FVector::ZeroVector, FVector::ZeroVector };
	int32 Counts[2] = { 0, 0 };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const FMilOrgId Org : SpawnedOrgs[Side])
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			FVector Center;
			if (Store.ComputeCentroid(Units, Center))
			{
				Centers[Side] += Center;
				++Counts[Side];
			}
		}
	}
	if (Counts[0] == 0 || Counts[1] == 0)
	{
		return;
	}
	Centers[0] /= Counts[0];
	Centers[1] /= Counts[1];
	// Kuestenstreifen hinter der Front von Seite 0 (dort kommen die Schiffe her)
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	const FVector SeaCenter = Centers[0] + FVector(-20000.f, 0.f, 0.f);
	if (Surfaces && Water.IsValid())
	{
		AMilSurfaceVolume* Sea = World->SpawnActor<AMilSurfaceVolume>(AMilSurfaceVolume::StaticClass(), FTransform(SeaCenter));
		if (Sea)
		{
			Sea->Surface = Water;
			Sea->Box->SetBoxExtent(FVector(12000.f, 40000.f, 500.f));
		}
	}
	// Je Seite ein Kampfschiff, dazu vier Landungsboote fuer Seite 0
	int32 Ships = 0;
	for (int32 Side = 0; Side < 2 && Side < SideFactions.Num(); ++Side)
	{
		FMilVehicleSpawnParams Params;
		Params.Faction = SideFactions[Side];
		Params.FuelFraction = 1.f;
		Params.Location = SeaCenter + FVector(0.f, Side == 0 ? -15000.f : 15000.f, 0.f);
		Ships += Vehicles->CreateVehicle(Side == 0 ? *Frigate : *Corvette, Params).IsValid() ? 1 : 0;
	}
	TArray<FMilVehicleId> Boats;
	for (int32 k = 0; k < 4; ++k)
	{
		FMilVehicleSpawnParams Params;
		Params.Faction = SideFactions[0];
		Params.FuelFraction = 1.f;
		Params.Location = SeaCenter + FVector(2000.f, (k - 1.5f) * 6000.f, 0.f);
		const FMilVehicleId Boat = Vehicles->CreateVehicle(*Craft, Params);
		if (Boat.IsValid())
		{
			Boats.Add(Boat);
			++Ships;
		}
	}
	// Die Landungsboote laufen die Kueste an (Anlanden, B-M2/B-M3)
	if (!Boats.IsEmpty())
	{
		Movement->OrderBeach(Boats, Centers[0]);
	}
	// Zwei Seeminensperren im Fahrwasser (B-M7)
	int32 Minefields = 0;
	if (Engineering)
	{
		Minefields += Engineering->AddNavalMinefield(SeaCenter + FVector(4000.f, -8000.f, 0.f), FVector2D(3000.f, 6000.f), 0.f,
			SideFactions.IsValidIndex(1) ? SideFactions[1] : FGameplayTag(), 30, 200.f) != INDEX_NONE ? 1 : 0;
		Minefields += Engineering->AddNavalMinefield(SeaCenter + FVector(4000.f, 8000.f, 0.f), FVector2D(3000.f, 6000.f), 0.f,
			SideFactions.IsValidIndex(1) ? SideFactions[1] : FGameplayTag(), 30, 0.f) != INDEX_NONE ? 1 : 0;
	}
	// Mittlerer Seegang (Entscheidung Paragraph 9 Nr. 2): bremst die Boote spuerbar
	if (UMilScenarioSubsystem* Scenario = World->GetSubsystem<UMilScenarioSubsystem>())
	{
		FMilScenarioSetup Setup = Scenario->GetSetup();
		Setup.Options.SeaState = EMilSeaState::Moderate;
		Scenario->SetSetupForTest(Setup);
	}
	UE_LOG(LogMilSim, Log, TEXT("Benchmark Naval: %d Schiffe und Boote, %d Seeminensperren, Seegang mittel"), Ships, Minefields);
}

void UMilBenchmarkSubsystem::SpawnRecon(FMilBenchmarkResult& Result)
{
	// Lastfall Recon (AU-M7): zwei deutsche Aufklaerungskompanien 150 m hinter der Front von Seite 0, aufgesessen.
	// Jeder Spaehzug bekommt "Aufklaeren" 400 m nach vorn: Spruenge, Feuer halten, Feindmeldungen, Ausweichen,
	// Drohnenstart. Die Befehle laufen im ersten Schritt an (wie alle Befehle des Lastfalls).
	UWorld* World = GetWorld();
	UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
	UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
	UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
	const UMilOrgTemplate* Company = LoadObject<UMilOrgTemplate>(nullptr,
		TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_AufklKp.DA_Org_DEU_AufklKp"));
	if (!Orgs || !Crew || !Commands || !Company || SideFactions.IsEmpty())
	{
		UE_LOG(LogMilSim, Error, TEXT("Benchmark Recon: Aufklaerungskompanie fehlt."));
		return;
	}
	const FMilOrganizationModel& Model = Orgs->GetModel();
	const FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	for (int32 k = 0; k < 2; ++k)
	{
		const FVector At(-FrontDistance - 15000.f, (k == 0 ? -1.f : 1.f) * 20000.f, 0.f);
		const FMilOrgId Kp = Orgs->SpawnFromTemplate(*Company, SideFactions[0], FTransform(FRotator::ZeroRotator, At), 400.f);
		if (!Kp.IsValid())
		{
			continue;
		}
		Crew->MountImmediately(Kp);
		TArray<FMilUnitId> KpUnits;
		Model.CollectUnitsRecursive(Kp, KpUnits);
		Result.SpawnedSoldiers += KpUnits.Num();
		const FMilOrgNode* Node = Model.FindOrg(Kp);
		for (const FMilOrgId Child : Node ? Node->Children : TArray<FMilOrgId>())
		{
			const FMilOrgNode* ChildNode = Model.FindOrg(Child);
			if (!ChildNode || !ChildNode->Branch.MatchesTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Branch.Recon"))))
			{
				continue;	// Kompanietrupp und Radar bleiben stehen
			}
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Child, Units);
			FVector Center;
			if (Units.IsEmpty() || !Store.ComputeCentroid(Units, Center))
			{
				continue;
			}
			FMilCommandRequest Request;
			Request.IssuerFaction = SideFactions[0];
			Request.CommandType = MilSimTags::Command_Recon;
			Request.Units = Units;
			Request.TargetLocation = Center + FVector(40000.f, 0.f, 0.f);
			Request.bImmediate = true;
			Commands->SubmitRequest(Request);
			++Result.ReconRunsAtStart;
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Benchmark Recon: zwei Aufklaerungskompanien, %d Spaehzuege klaeren auf"), Result.ReconRunsAtStart);
}

void UMilBenchmarkSubsystem::SpawnAirWar(FMilBenchmarkResult& Result)
{
	// Lastfall Air (C-M9): je Seite Kampfhubschrauber im Deckungsflug und Aufklaerungsdrohnen ueber der gegnerischen Front,
	// dazu zwei Luftnahunterstuetzungen fuer Seite 0. Zeigt die Kosten von Luftzielen, Drohnenmeldungen und Waffen im Flug.
	UWorld* World = GetWorld();
	UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
	UMilVehicleMovementSubsystem* Movement = World->GetSubsystem<UMilVehicleMovementSubsystem>();
	UMilDroneSubsystem* Drones = World->GetSubsystem<UMilDroneSubsystem>();
	UMilAirSupportSubsystem* AirSupport = World->GetSubsystem<UMilAirSupportSubsystem>();
	const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
	const FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	const UMilVehicleDefinition* AttackHeli = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_AttackHeli.DA_Vehicle_AttackHeli"));
	const UMilVehicleDefinition* ReconUAV = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_ReconUAV.DA_Vehicle_ReconUAV"));
	const UMilVehicleDefinition* Cas = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_CAS.DA_Vehicle_CAS"));
	const UMilAirLoadout* Loadout = LoadObject<UMilAirLoadout>(nullptr, TEXT("/Game/MilSim/Data/AirMunitions/DA_AirLoadout_GroundAttack.DA_AirLoadout_GroundAttack"));
	if (!Vehicles || !Movement || !Drones || !AirSupport || !AttackHeli || !ReconUAV || !Cas || !Loadout)
	{
		UE_LOG(LogMilSim, Error, TEXT("Benchmark Air: Luftfahrzeuge fehlen."));
		return;
	}
	for (int32 Side = 0; Side < 2 && Side < SideFactions.Num(); ++Side)
	{
		// Schwerpunkt der eigenen Seite und der Gegenseite
		FVector Own = FVector::ZeroVector, Enemy = FVector::ZeroVector;
		int32 OwnCount = 0, EnemyCount = 0;
		for (int32 s = 0; s < 2; ++s)
		{
			for (const FMilOrgId Org : SpawnedOrgs[s])
			{
				TArray<FMilUnitId> Units;
				Model.CollectUnitsRecursive(Org, Units);
				FVector Center;
				if (Store.ComputeCentroid(Units, Center))
				{
					(s == Side ? Own : Enemy) += Center;
					(s == Side ? OwnCount : EnemyCount) += 1;
				}
			}
		}
		if (OwnCount == 0 || EnemyCount == 0)
		{
			continue;
		}
		Own /= OwnCount;
		Enemy /= EnemyCount;
		// Vier Kampfhubschrauber im Deckungsflug hinter der eigenen Front
		for (int32 k = 0; k < 4; ++k)
		{
			FMilVehicleSpawnParams Params;
			Params.Faction = SideFactions[Side];
			Params.Location = Own + FVector(Side == 0 ? -6000.f : 6000.f, (k - 1.5f) * 4000.f, 0.f);
			Params.FuelFraction = 1.f;
			const FMilVehicleId Heli = Vehicles->CreateVehicle(*AttackHeli, Params);
			const int32 Index = Vehicles->GetStore().IndexOf(Heli);
			if (Index == INDEX_NONE)
			{
				continue;
			}
			FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
			VStore.GetStatesMutable()[Index].bAutonomous = true;	// ohne modellierte Besatzung
			FMilVehicleMotion& Motion = VStore.GetMotionsMutable()[Index];
			Motion.bAirborne = true;
			Motion.Altitude = Movement->GetBandAltitude(EMilAltitudeBand::NapOfEarth);
			Motion.Band = EMilAltitudeBand::NapOfEarth;
			Motion.BaseBand = EMilAltitudeBand::NapOfEarth;
			Motion.Waypoints = { Enemy };
			Motion.NextWaypoint = 0;
			Motion.DesiredSpeed = AttackHeli->Movement.CruiseSpeed;
			++Result.AircraftAtStart;
		}
		// Zwei Aufklaerungsdrohnen kreisen ueber der gegnerischen Front
		TArray<FMilUnitId> AnyUnits;
		for (const FMilOrgId Org : SpawnedOrgs[Side])
		{
			Model.CollectUnitsRecursive(Org, AnyUnits);
			if (!AnyUnits.IsEmpty())
			{
				break;
			}
		}
		for (int32 k = 0; k < 2 && !AnyUnits.IsEmpty(); ++k)
		{
			FMilVehicleSpawnParams Params;
			Params.Faction = SideFactions[Side];
			Params.Location = Own + FVector(0.f, (k - 0.5f) * 8000.f, 0.f);
			Params.FuelFraction = 1.f;
			const FMilVehicleId Drone = Vehicles->CreateVehicle(*ReconUAV, Params);
			if (Drones->Deploy(Drone, AnyUnits[0]))
			{
				Drones->Loiter(Drone, Enemy + FVector(0.f, (k - 0.5f) * 10000.f, 0.f));
				++Result.AircraftAtStart;
			}
		}
		// Seite 0 fordert Luftnahunterstuetzung an
		if (Side == 0)
		{
			FMilAirSupportStock Stock;
			Stock.Faction = SideFactions[0];
			Stock.Aircraft = TSoftObjectPtr<UMilVehicleDefinition>(FSoftObjectPath(Cas));
			Stock.Loadout = TSoftObjectPtr<UMilAirLoadout>(FSoftObjectPath(Loadout));
			Stock.Missions = 2;
			Stock.ApproachSeconds = 20.f;
			Stock.StationSeconds = 120.f;
			AirSupport->SetStock(Stock);
			AirSupport->RequestStrike(SideFactions[0], Enemy);
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Benchmark Air: %d Luftfahrzeuge, Luftunterstuetzung angefordert"), Result.AircraftAtStart);
}
