#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilUnitDefinition.h"
#include "MilVehicleDefinition.h"
#include "MilWeaponDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDamage.h"
#include "MilCombatSubsystem.h"
#include "MilSmokeSubsystem.h"
#include "MilScenarioSettingsActor.h"
#include "MilFormationSubsystem.h"
#include "MilOrgAISubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Zurueckgestellte Punkte (Z-M3 ff.) im PIE
namespace MilDeferredTest
{
	struct FContext
	{
		UWorld* World = nullptr;
		UMilSimulationSubsystem* Simulation = nullptr;
		UMilCommandSubsystem* Commands = nullptr;
		UMilUnitSubsystem* Units = nullptr;
		UMilOrganizationSubsystem* Orgs = nullptr;
		UMilVehicleSubsystem* Vehicles = nullptr;
		UMilCrewSubsystem* Crew = nullptr;
		UMilEngineeringSubsystem* Engineering = nullptr;
		UMilFormationSubsystem* Formations = nullptr;
		FGameplayTag Blue, Red;

		bool Init()
		{
			World = AutomationCommon::GetAnyGameWorld();
			Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
			if (!Units || Units->GetStore().Num() == 0)
			{
				return false;
			}
			Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
			Commands = World->GetSubsystem<UMilCommandSubsystem>();
			Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
			Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
			Crew = World->GetSubsystem<UMilCrewSubsystem>();
			Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
			Formations = World->GetSubsystem<UMilFormationSubsystem>();
			Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
			return true;
		}

		FMilOrgId Spawn(const TCHAR* TemplateName, const FGameplayTag& Faction, const FVector& Location, float Yaw = 0.f)
		{
			// Name einer generischen Gliederung oder voller Pfad (reale Gliederungen unter Data/Real, Block E)
			const FString Name(TemplateName);
			const FString Path = Name.StartsWith(TEXT("/")) ? FString::Printf(TEXT("%s.%s"), *Name, *FPaths::GetBaseFilename(Name))
				: FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), TemplateName, TemplateName);
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, *Path);
			if (!Template)
			{
				return FMilOrgId();
			}
			const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, Faction, FTransform(FRotator(0.f, Yaw, 0.f), Location), 250.f);
			Simulation->RunStepsImmediately(2);
			return Org;
		}

		TArray<FMilUnitId> UnitsOf(FMilOrgId Org) const
		{
			TArray<FMilUnitId> Result;
			Orgs->GetModel().CollectUnitsRecursive(Org, Result);
			return Result;
		}

		FMilCommandResult Submit(const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target = FVector::ZeroVector,
			const TArray<FMilVehicleId>& InVehicles = {}, const FGameplayTag& Param = FGameplayTag())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.Vehicles = InVehicles;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			const FMilCommandResult Result = Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
			return Result;
		}

		// Alle vorhandenen Einheiten weit weg versetzen (Testkarte: blauer Zug und rote Gruppe am Ursprung)
		void ClearMap()
		{
			FMilUnitStore& Store = Units->GetStoreMutable();
			TArray<FMilUnitId> All;
			for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { All.Add(Identity.Id); }
			Formations->SetDetached(All, true);
			for (int32 i = 0; i < All.Num(); ++i)
			{
				FMilUnitTransform* T = Store.FindTransformMutable(All[i]);
				T->Location = FVector(-300000.f - i * 300.f, 300000.f, T->Location.Z);
				Store.FindPathMutable(All[i])->Reset();
			}
			Store.CapturePreviousTransforms();
		}

		int32 RunUntil(TFunction<bool()> Condition, int32 MaxSteps)
		{
			int32 Steps = 0;
			while (!Condition() && Steps < MaxSteps) { Simulation->RunStepsImmediately(1); ++Steps; }
			return Steps;
		}
	};

	bool OpenMap(FAutomationTestBase& Test, bool bCombat)
	{
		MilTest::SetCombatEnabled(bCombat);
		MilTest::SetAIEnabled(false);
		return Test.TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test")));
	}

	void Finish()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	}
}

// Z-M3: Kettenfahrzeug - Panzerfahrer am Steuer, Wenden auf der Stelle, Stacheldraht niederwalzen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrackedVehicleIntegrationTest, "MilSim.Game.Integration.TrackedVehicle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrackedVehicleIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilDeferredTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilOrgId CrewOrg = C.Spawn(TEXT("DA_Org_TankCrew"), C.Blue, FVector(-3000.f, -12000.f, 0.f));
		if (!TestTrue(TEXT("Panzerbesatzung erzeugt"), CrewOrg.IsValid()))
		{
			return true;
		}
		const TArray<FMilUnitId> CrewUnits = C.UnitsOf(CrewOrg);
		const TArray<FMilVehicleId> Tanks = C.Orgs->GetModel().FindOrg(CrewOrg)->Vehicles;
		if (!TestEqual(TEXT("Ein Panzer"), Tanks.Num(), 1) || !TestEqual(TEXT("Vier Mann Besatzung"), CrewUnits.Num(), 4))
		{
			return true;
		}
		const FMilVehicleId Tank = Tanks[0];
		const FMilVehicleStore& VStore = C.Vehicles->GetStore();
		const UMilVehicleDefinition* Definition = VStore.FindDefinition(Tank);
		TestTrue(TEXT("Kettenfahrzeug"), Definition->Movement.bTracked);
		C.Submit(C.Blue, MilSimTags::Command_Mount, CrewUnits);
		C.RunUntil([&]() { int32 N = 0; for (const FMilUnitId U : CrewUnits) { N += C.Crew->IsMounted(U) ? 1 : 0; } return N == 4; }, 900);
		const int32 DriverSeat = Definition->FindSeat(MilSimTags::SeatRole_Driver);
		const FMilUnitId Driver = VStore.FindRuntime(Tank)->Seats[DriverSeat];
		static const FGameplayTag TankDriver = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.TankDriver"));
		if (!TestTrue(TEXT("Fahrersitz besetzt"), Driver.IsValid()))
		{
			return true;
		}
		TestTrue(TEXT("Fahrer ist Panzerfahrer"), C.Units->HasAnyAbility(Driver, FGameplayTagContainer(TankDriver)));
		TestTrue(TEXT("Fahrbereit"), C.Crew->CanDrive(Tank));

		// Wenden auf der Stelle: Ziel hinter dem Panzer
		const FVector Start = VStore.FindTransform(Tank)->Location;
		const float StartYaw = VStore.FindTransform(Tank)->Yaw;
		const FVector Behind = Start - FRotator(0.f, StartYaw, 0.f).Vector() * 4000.f;
		TestTrue(TEXT("Fahrbefehl angenommen"), C.Submit(C.Blue, MilSimTags::Command_Move, CrewUnits, Behind, Tanks).IsAccepted());
		float MaxOffset = 0.f;
		const int32 TurnSteps = C.RunUntil([&]()
		{
			MaxOffset = FMath::Max(MaxOffset, static_cast<float>(FVector::Dist2D(VStore.FindTransform(Tank)->Location, Start)));
			return FMath::Abs(FMath::FindDeltaAngleDegrees(VStore.FindTransform(Tank)->Yaw, StartYaw)) > 135.f;
		}, 400);
		AddInfo(FString::Printf(TEXT("Gewendet in %.1f s, groesste Verschiebung %.1f m"), TurnSteps / 20.f, MaxOffset / 100.f));
		TestTrue(TEXT("Panzer wendet"), TurnSteps < 400);
		TestTrue(FString::Printf(TEXT("Wendet nahezu auf der Stelle (%.1f m)"), MaxOffset / 100.f), MaxOffset < 400.f);
		const int32 DriveSteps = C.RunUntil([&]() { return FVector::Dist2D(VStore.FindTransform(Tank)->Location, Behind) < 600.f; }, 1200);
		TestTrue(FString::Printf(TEXT("Ziel erreicht (%.1f s)"), DriveSteps / 20.f), DriveSteps < 1200);

		// Stacheldraht quer zur Fahrtrichtung: Panzer faehrt hindurch und walzt ihn nieder
		const UMilStructureDefinition* WireDef = C.Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Wire")));
		if (!TestNotNull(TEXT("Draht-Definition"), WireDef))
		{
			return true;
		}
		const FVector From = VStore.FindTransform(Tank)->Location;
		const FVector Across = From + FVector(3000.f, 0.f, 0.f);
		const int32 Wire = C.Engineering->RegisterStructure(*WireDef, From + FVector(1500.f, 0.f, 0.f), 90.f, C.Red, 1.f, nullptr);
		FMilVehicleMotion& Motion = C.Vehicles->GetStoreMutable().GetMotionsMutable()[VStore.IndexOf(Tank)];
		Motion.Waypoints = { Across };
		Motion.NextWaypoint = 0;
		Motion.DesiredSpeed = Definition->Movement.CruiseSpeed;
		C.RunUntil([&]() { return C.Engineering->GetStructures()[Wire].bDestroyed || FVector::Dist2D(VStore.FindTransform(Tank)->Location, Across) < 400.f; }, 1200);
		C.Simulation->RunStepsImmediately(20);
		TestTrue(TEXT("Draht niedergewalzt"), C.Engineering->GetStructures()[Wire].bDestroyed);
		return true;
	}));
	Finish();
	return true;
}

// Z-M4: Panzer - Panzerung (Gewehr wirkungslos, Panzerfaust nur von der Seite), Kanone zerstoert einen Jeep, Nebelwurfanlage
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTankIntegrationTest, "MilSim.Game.Integration.Tank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTankIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilDeferredTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilOrgId CrewOrg = C.Spawn(TEXT("DA_Org_TankCrew"), C.Blue, FVector(-6000.f, -9000.f, 0.f));
		const TArray<FMilUnitId> CrewUnits = C.UnitsOf(CrewOrg);
		const TArray<FMilVehicleId> Tanks = C.Orgs->GetModel().FindOrg(CrewOrg)->Vehicles;
		if (!TestEqual(TEXT("Ein Panzer"), Tanks.Num(), 1))
		{
			return true;
		}
		const FMilVehicleId Tank = Tanks[0];
		const FMilVehicleStore& VStore = C.Vehicles->GetStore();
		const UMilVehicleDefinition* Def = VStore.FindDefinition(Tank);
		if (!TestEqual(TEXT("Kanone und Koax-MG"), Def->WeaponStations.Num(), 2))
		{
			return true;
		}
		TestTrue(TEXT("Koax vom Richtschuetzen bedient"), Def->WeaponStations[1].GunnerFromStation == 0 && Def->WeaponStations[0].bPreferVehicles);

		// Panzerung je Seite (Kopie des Zustands)
		{
			FMilVehicleRuntime Runtime = *VStore.FindRuntime(Tank);
			FMilVehicleState State = VStore.GetStates()[VStore.IndexOf(Tank)];
			FRandomStream Random(7);
			const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Rifle"));
			const FGameplayTag AntiTank = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.AntiTank"));
			const FVector FromFront(-1.f, 0.f, 0.f), FromSide(0.f, 1.f, 0.f);
			TestFalse(TEXT("Gewehr wirkungslos"), MilSim::VehicleDamage::ApplyHit(*Def, Runtime, State, 35.f, 5.f, Random, Rifle, Def->Armor.ForShotDirection(FromSide)).bPenetrated);
			TestFalse(TEXT("Panzerfaust frontal wirkungslos"), MilSim::VehicleDamage::ApplyHit(*Def, Runtime, State, 200.f, 300.f, Random, AntiTank, Def->Armor.ForShotDirection(FromFront)).bPenetrated);
			TestTrue(TEXT("Panzerfaust von der Seite wirkt"), MilSim::VehicleDamage::ApplyHit(*Def, Runtime, State, 200.f, 300.f, Random, AntiTank, Def->Armor.ForShotDirection(FromSide)).bPenetrated);
		}

		C.Submit(C.Blue, MilSimTags::Command_Mount, CrewUnits);
		C.RunUntil([&]() { int32 N = 0; for (const FMilUnitId U : CrewUnits) { N += C.Crew->IsMounted(U) ? 1 : 0; } return N == 4; }, 900);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, CrewUnits, FVector::ZeroVector, {}, MilSimTags::ROE_FireAtWill);

		// Gegner: motorisierte Gruppe 160 m entfernt (Jeeps unbesetzt), haelt das Feuer
		const FMilOrgId RedOrg = C.Spawn(TEXT("DA_Org_SquadMot"), C.Red, FVector(10000.f, -9000.f, 0.f), 180.f);
		const TArray<FMilVehicleId> Jeeps = C.Orgs->GetModel().FindOrg(RedOrg)->Vehicles;
		C.Submit(C.Red, MilSimTags::Command_SetROE, C.UnitsOf(RedOrg), FVector::ZeroVector, {}, MilSimTags::ROE_HoldFire);
		if (!TestTrue(TEXT("Jeeps vorhanden"), !Jeeps.IsEmpty()))
		{
			return true;
		}
		const int32 ApBefore = VStore.FindRuntime(Tank)->Stations[0].Rounds[1];
		MilTest::SetCombatEnabled(true);
		const int32 Steps = C.RunUntil([&]()
		{
			for (const FMilVehicleId J : Jeeps) { if (VStore.GetStates()[VStore.IndexOf(J)].bDestroyed) { return true; } }
			return false;
		}, 1200);
		TestTrue(FString::Printf(TEXT("Kanone zerstoert einen Jeep (%.1f s)"), Steps / 20.f), Steps < 1200);
		TestTrue(TEXT("Panzergranate verschossen"), VStore.FindRuntime(Tank)->Stations[0].Rounds[1] < ApBefore);

		// Nebelwurfanlage: Explosion neben dem Panzer -> Nebelwand
		UMilSmokeSubsystem* Smoke = C.World->GetSubsystem<UMilSmokeSubsystem>();
		const int32 CloudsBefore = Smoke->GetClouds().Num();
		C.World->GetSubsystem<UMilCombatSubsystem>()->DetonateAt(VStore.FindTransform(Tank)->Location + FVector(400.f, 0.f, 0.f), 150.f, 100.f, 800.f, C.Red);
		TestEqual(TEXT("Nebelwurfanlage ausgeloest"), VStore.FindRuntime(Tank)->SmokeSalvosUsed, 1);
		TestEqual(TEXT("Nebelwand steht"), Smoke->GetClouds().Num(), CloudsBefore + 1);
		return true;
	}));
	Finish();
	return true;
}

// Z-M5: Pioniere verlegen ein Panzerminenfeld aus dem Lkw, gegnerischer Jeep loest aus; Schuetzenminen nur mit Szenario-Erlaubnis
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLayMinesIntegrationTest, "MilSim.Game.Integration.LayMines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilLayMinesIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilDeferredTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FGameplayTag MinesAT = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Mines.AntiTank"));
		const FGameplayTag MinesAP = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Mines.AntiPersonnel"));
		const FMilOrgId Team = C.Spawn(TEXT("DA_Org_TeamPioneer"), C.Blue, FVector(-3000.f, -7500.f, 0.f));
		const TArray<FMilUnitId> Pioneers = C.UnitsOf(Team);
		const UMilVehicleDefinition* TruckDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_SupplyTruck.DA_Vehicle_SupplyTruck"));
		if (!TestNotNull(TEXT("Transport-Lkw"), TruckDef) || !TestTrue(TEXT("Pioniere"), !Pioneers.IsEmpty()))
		{
			return true;
		}
		FMilVehicleSpawnParams TruckParams;
		TruckParams.Faction = C.Blue;
		TruckParams.Location = FVector(-5000.f, -6500.f, 0.f);
		const FMilVehicleId Truck = C.Vehicles->CreateVehicle(*TruckDef, TruckParams);
		C.Simulation->RunStepsImmediately(1);
		FMilInventory& Cargo = C.Vehicles->GetStoreMutable().FindRuntimeMutable(Truck)->Cargo;
		TestTrue(TEXT("Lkw fuehrt Panzerminen"), Cargo.Get(MinesAT) >= 12.f);
		const float AtBefore = Cargo.Get(MinesAT);

		// Schuetzenminen ohne Szenario-Erlaubnis abgelehnt
		FString Reason;
		TestEqual(TEXT("Schuetzenminen standardmaessig aus"), C.Engineering->StartLayMines(Pioneers, FVector(5500.f, -6500.f, 0.f), 0.f, C.Blue, true, &Reason), INDEX_NONE);

		// Panzerminenfeld verlegen (Befehl mit Ausrichtung)
		FMilCommandRequest Request;
		Request.IssuerFaction = C.Blue;
		Request.CommandType = MilSimTags::Command_LayMines;
		Request.Units = Pioneers;
		Request.TargetLocation = FVector(-6000.f, -4000.f, 0.f);
		Request.ParameterTag = MinesAT;
		Request.bHasTargetYaw = true;
		Request.TargetYaw = 0.f;
		TestTrue(TEXT("Minen verlegen angenommen"), C.Commands->SubmitRequest(Request).IsAccepted());
		C.Simulation->RunStepsImmediately(1);
		const int32 Field = C.Engineering->GetMinefields().Num() - 1;
		if (!TestTrue(TEXT("Feld angelegt"), Field >= 0 && C.Engineering->IsLayingMines(Field)))
		{
			return true;
		}
		const int32 LaySteps = C.RunUntil([&]() { return !C.Engineering->IsLayingMines(Field); }, 3000);
		const FMilMinefieldState& Mines = C.Engineering->GetMinefields()[Field];
		AddInfo(FString::Printf(TEXT("Feld verlegt in %.1f s: %d Minen"), LaySteps / 20.f, Mines.Mines));
		TestEqual(TEXT("Zwoelf Panzerminen verlegt"), Mines.Mines, 12);
		TestEqual(TEXT("Aus dem Lkw entnommen"), Cargo.Get(MinesAT), AtBefore - 12.f, 0.01f);
		TestTrue(TEXT("Leger kennt das Feld"), C.Engineering->IsMinefieldKnownBy(Field, C.Blue) && !C.Engineering->IsMinefieldKnownBy(Field, C.Red));

		// Gegnerische motorisierte Gruppe faehrt hindurch
		const FMilOrgId RedOrg = C.Spawn(TEXT("DA_Org_SquadMot"), C.Red, FVector(-6000.f, 5000.f, 0.f), 270.f);
		const TArray<FMilUnitId> RedUnits = C.UnitsOf(RedOrg);
		const TArray<FMilVehicleId> Jeeps = C.Orgs->GetModel().FindOrg(RedOrg)->Vehicles;
		C.Submit(C.Red, MilSimTags::Command_Mount, RedUnits);
		C.RunUntil([&]() { int32 N = 0; for (const FMilUnitId U : RedUnits) { N += C.Crew->IsMounted(U) ? 1 : 0; } return N == RedUnits.Num(); }, 900);
		C.Submit(C.Red, MilSimTags::Command_Move, RedUnits, FVector(-6000.f, -9000.f, 0.f), Jeeps);
		const int32 DriveSteps = C.RunUntil([&]() { return C.Engineering->GetMinefields()[Field].Mines < 12; }, 1200);
		TestTrue(FString::Printf(TEXT("Gegnerischer Jeep loest eine Mine aus (%.1f s)"), DriveSteps / 20.f), C.Engineering->GetMinefields()[Field].Mines < 12);
		TestTrue(TEXT("Rot kennt das Feld danach"), C.Engineering->IsMinefieldKnownBy(Field, C.Red));

		// Schuetzenminen mit Erlaubnis: Feld verlegen, gegnerische Soldaten loesen aus
		AMilScenarioSettingsActor* Scenario = C.World->SpawnActor<AMilScenarioSettingsActor>();
		Scenario->bAntiPersonnelMines = true;
		FMilVehicleSpawnParams Truck2Params = TruckParams;
		Truck2Params.Location = FVector(4000.f, -8500.f, 0.f); // zweiter Lkw nahe dem Schuetzenminenfeld
		C.Vehicles->CreateVehicle(*TruckDef, Truck2Params);
		const int32 ApField = C.Engineering->StartLayMines(Pioneers, FVector(5500.f, -6500.f, 0.f), 0.f, C.Blue, true, &Reason);
		if (!TestTrue(FString::Printf(TEXT("Schuetzenminen erlaubt (%s)"), *Reason), ApField != INDEX_NONE))
		{
			return true;
		}
		C.RunUntil([&]() { return !C.Engineering->IsLayingMines(ApField); }, 3000);
		const int32 ApMines = C.Engineering->GetMinefields()[ApField].Mines;
		TestTrue(FString::Printf(TEXT("Schuetzenminen verlegt (%d)"), ApMines), ApMines > 0);
		const FMilOrgId RedTeam = C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(5500.f, -3500.f, 0.f), 270.f);
		C.Submit(C.Red, MilSimTags::Command_Move, C.UnitsOf(RedTeam), FVector(5500.f, -9300.f, 0.f));
		const int32 WalkSteps = C.RunUntil([&]() { return C.Engineering->GetMinefields()[ApField].Mines < ApMines; }, 1200);
		TestTrue(FString::Printf(TEXT("Soldat loest Schuetzenmine aus (%.1f s)"), WalkSteps / 20.f), C.Engineering->GetMinefields()[ApField].Mines < ApMines);
		return true;
	}));
	Finish();
	return true;
}

// Z-M6: Spieler-Sprengfalle mit Fernzuendung (ohne Sicht/Funker abgelehnt), Gegner loest sie nicht selbst aus
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPlayerIEDIntegrationTest, "MilSim.Game.Integration.PlayerIED",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPlayerIEDIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilDeferredTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilOrgId Team = C.Spawn(TEXT("DA_Org_TeamPioneer"), C.Blue, FVector(-3000.f, -6000.f, 0.f));
		const TArray<FMilUnitId> Pioneers = C.UnitsOf(Team);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, Pioneers, FVector::ZeroVector, {}, MilSimTags::ROE_HoldFire);
		const FVector Site(2000.f, -6000.f, 0.f);
		TestTrue(TEXT("Sprengfalle legen angenommen"), C.Submit(C.Blue, MilSimTags::Command_PlaceIED, Pioneers, Site, {}, MilSimTags::IEDTrigger_Remote).IsAccepted());
		const int32 Device = C.Engineering->GetIEDs().Num() - 1;
		if (!TestTrue(TEXT("Sprengfalle angelegt"), Device >= 0 && C.Engineering->IsPlacingIED(Device)))
		{
			return true;
		}
		TestFalse(TEXT("Beim Legen nicht scharf"), C.Engineering->GetIEDs()[Device].bActive);
		const int32 PlaceSteps = C.RunUntil([&]() { return !C.Engineering->IsPlacingIED(Device); }, 2400);
		TestTrue(FString::Printf(TEXT("Gelegt und scharf (%.1f s)"), PlaceSteps / 20.f), C.Engineering->GetIEDs()[Device].bActive);
		TestTrue(TEXT("Fuer den Gegner verdeckt"), !C.Engineering->IsIEDKnownBy(Device, C.Red));
		// Pioniere zurueck, ohne Sicht durch Nebel: Zuenden abgelehnt
		C.Submit(C.Blue, MilSimTags::Command_Move, Pioneers, FVector(-3000.f, -6000.f, 0.f));
		C.Simulation->RunStepsImmediately(400);
		UMilSmokeSubsystem* Smoke = C.World->GetSubsystem<UMilSmokeSubsystem>();
		AMilScenarioSettingsActor* Scenario = C.World->SpawnActor<AMilScenarioSettingsActor>();
		Scenario->WindSpeed = 0.f;
		Smoke->AddCloud(FVector(-500.f, -6000.f, 0.f), 1500.f);
		C.Simulation->RunStepsImmediately(80);
		FString Reason;
		TestEqual(TEXT("Ohne Sicht und Funker abgelehnt"), C.Engineering->DetonateRemote(Pioneers, Site, C.Blue, &Reason), INDEX_NONE);
		AddInfo(Reason);
		C.RunUntil([&]() { return Smoke->GetClouds().IsEmpty(); }, 1200);
		// Gegner kommt vorbei: loest nicht selbst aus; Zuenden mit Sicht trifft ihn
		const FMilOrgId RedTeam = C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(2000.f, -2000.f, 0.f), 270.f);
		const TArray<FMilUnitId> Red = C.UnitsOf(RedTeam);
		// Alle halten das Feuer (die Testkarte hat einen blauen Zug am Ursprung)
		TArray<FMilUnitId> AllBlue, AllRed;
		for (const FMilUnitIdentity& Identity : C.Units->GetStore().GetIdentities()) { (Identity.Faction == C.Blue ? AllBlue : AllRed).Add(Identity.Id); }
		C.Submit(C.Blue, MilSimTags::Command_SetROE, AllBlue, FVector::ZeroVector, {}, MilSimTags::ROE_HoldFire);
		C.Submit(C.Red, MilSimTags::Command_SetROE, AllRed, FVector::ZeroVector, {}, MilSimTags::ROE_HoldFire);
		MilTest::SetCombatEnabled(true);
		C.Submit(C.Red, MilSimTags::Command_Move, Red, FVector(2000.f, -9000.f, 0.f));
		const int32 Approach = C.RunUntil([&]()
		{
			for (const FMilUnitId U : Red) { if (FVector::Dist2D(C.Units->GetStore().FindTransform(U)->Location, Site) < 400.f) { return true; } }
			return false;
		}, 1200);
		TestTrue(FString::Printf(TEXT("Gegner an der Sprengfalle (%.1f s)"), Approach / 20.f), Approach < 1200);
		TestTrue(TEXT("Gegner loest Fernzuendung nicht aus"), C.Engineering->GetIEDs()[Device].bActive);
		float RedHealth = 0.f;
		for (const FMilUnitId U : Red) { RedHealth += C.Units->GetStore().FindHealth(U)->Health; }
		TestTrue(TEXT("Zuenden angenommen"), C.Submit(C.Blue, MilSimTags::Command_Detonate, Pioneers, Site).IsAccepted());
		TestFalse(TEXT("Sprengfalle gezuendet"), C.Engineering->GetIEDs()[Device].bActive);
		float RedAfter = 0.f;
		for (const FMilUnitId U : Red) { RedAfter += C.Units->GetStore().FindHealth(U)->Health; }
		TestTrue(FString::Printf(TEXT("Gegner getroffen (%.0f -> %.0f)"), RedHealth, RedAfter), RedAfter < RedHealth);

		return true;
	}));
	Finish();
	return true;
}

// Z-M6: Pionier-KI - haltender Pioniertrupp mit Minen in der Naehe legt ein Panzerminenfeld vor seiner Stellung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAIMinesIntegrationTest, "MilSim.Game.Integration.AIMines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAIMinesIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilDeferredTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		C.ClearMap();
		C.Simulation->RunStepsImmediately(2);
		// Pionier-KI (rot): haltender Pioniertrupp mit Lkw legt ein Minenfeld vor der Stellung
		const UMilVehicleDefinition* TruckDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_SupplyTruck.DA_Vehicle_SupplyTruck"));
		FMilVehicleSpawnParams TruckParams;
		TruckParams.Faction = C.Red;
		TruckParams.Location = FVector(-6400.f, 4000.f, 0.f); // beim Trupp: Feld 25 m vor der Stellung in Reichweite
		C.Vehicles->CreateVehicle(*TruckDef, TruckParams);
		const FMilOrgId RedPioneers = C.Spawn(TEXT("DA_Org_TeamPioneer"), C.Red, FVector(-6000.f, 4000.f, 0.f), 270.f);
		const int32 FieldsBefore = C.Engineering->GetMinefields().Num();
		MilTest::SetAIEnabled(true);
		const int32 AISteps = C.RunUntil([&]()
		{
			for (int32 f = FieldsBefore; f < C.Engineering->GetMinefields().Num(); ++f) { if (C.Engineering->GetMinefields()[f].Faction == C.Red) { return true; } }
			return false;
		}, 1200);
		TestTrue(FString::Printf(TEXT("KI legt ein Minenfeld (%.1f s)"), AISteps / 20.f), AISteps < 1200);
		MilTest::SetAIEnabled(false);
		return true;
	}));
	Finish();
	return true;
}

// Z-M7: Uebungskarte Zurueckgestellte Punkte - Verbaende, Panzer, Szenario-Einstellungen (Wind, Schuetzenminen), Lauf ohne Fehler
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDeferredMapTest, "MilSim.Game.Integration.DeferredMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDeferredMapTest::RunTest(const FString& Parameters)
{
	using namespace MilDeferredTest;
	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(true);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Deferred_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilVehicleStore& VStore = C.Vehicles->GetStore();
		int32 BlueTanks = 0, RedTanks = 0;
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			if (VStore.GetDefinitions()[v]->Movement.bTracked)
			{
				(VStore.GetIdentities()[v].Faction == C.Blue ? BlueTanks : RedTanks)++;
			}
		}
		TestEqual(TEXT("Blauer Panzerzug"), BlueTanks, 4);
		TestEqual(TEXT("Roter Panzer"), RedTanks, 1);
		const AMilScenarioSettingsActor* Scenario = AMilScenarioSettingsActor::Find(C.World);
		if (TestNotNull(TEXT("Szenario-Einstellungen"), Scenario))
		{
			TestEqual(TEXT("Wind 2 m/s"), Scenario->WindSpeed, 2.f, 0.01f);
			TestTrue(TEXT("Schuetzenminen erlaubt"), UMilEngineeringSubsystem::AntiPersonnelMinesAllowed(C.World));
		}
		TestTrue(TEXT("Stacheldraht vorhanden"), C.Engineering->GetStructures().Num() >= 4);
		C.Simulation->RunStepsImmediately(400);
		TestTrue(TEXT("Nach 20 s noch Einheiten"), C.Units->GetStore().Num() > 0);
		return true;
	}));
	Finish();
	return true;
}

// Block E Realdaten, E-M4: Gefecht zweier realer Panzerzuege (Leopard 2A7 gegen T-72B3M, Gliederungen aus
// Data/Real/organizations.csv). Geprueft wird, dass reale Modelle wie generische Typen in der Simulation laufen
// (aufsitzen, Feuer, Wirkung) und dass die Werte durchschlagen: die staerkere Frontpanzerung des Leopard haelt die
// 125-mm-Munition ab (650 gegen 780 mm), die DM63 durchschlaegt den T-72 (700 gegen 600 mm).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRealPlatoonsIntegrationTest, "MilSim.Game.Integration.RealPlatoons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRealPlatoonsIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilDeferredTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		C.ClearMap();
		const FMilOrgId BlueOrg = C.Spawn(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_TankPlatoon"), C.Blue, FVector(-10000.f, -9000.f, 0.f));
		const FMilOrgId RedOrg = C.Spawn(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_RUS_TankPlatoon"), C.Red, FVector(10000.f, -9000.f, 0.f), 180.f);
		const TArray<FMilUnitId> BlueUnits = C.UnitsOf(BlueOrg);
		const TArray<FMilUnitId> RedUnits = C.UnitsOf(RedOrg);
		TArray<FMilVehicleId> BlueTanks, RedTanks;
		C.Orgs->GetModel().CollectVehiclesRecursive(BlueOrg, BlueTanks);
		C.Orgs->GetModel().CollectVehiclesRecursive(RedOrg, RedTanks);
		if (!TestTrue(TEXT("beide Zuege mit Panzern"), !BlueTanks.IsEmpty() && !RedTanks.IsEmpty()))
		{
			return true;
		}
		const FMilVehicleStore& VStore = C.Vehicles->GetStore();
		const FGameplayTag Germany = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Germany"));
		const FGameplayTag Russia = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Russia"));
		for (const FMilVehicleId V : BlueTanks)
		{
			TestEqual(TEXT("blau faehrt Leopard 2A7"), VStore.FindDefinition(V)->Real.Nation, Germany);
		}
		for (const FMilVehicleId V : RedTanks)
		{
			TestEqual(TEXT("rot faehrt T-72B3M"), VStore.FindDefinition(V)->Real.Nation, Russia);
		}

		TArray<FMilUnitId> All = BlueUnits;
		All.Append(RedUnits);
		C.Submit(C.Blue, MilSimTags::Command_Mount, BlueUnits);
		C.Submit(C.Red, MilSimTags::Command_Mount, RedUnits);
		C.RunUntil([&]() { for (const FMilUnitId U : All) { if (!C.Crew->IsMounted(U)) { return false; } } return true; }, 1200);
		int32 Mounted = 0;
		for (const FMilUnitId U : All) { Mounted += C.Crew->IsMounted(U) ? 1 : 0; }
		TestEqual(TEXT("alle Besatzungen aufgesessen"), Mounted, All.Num());
		C.Submit(C.Blue, MilSimTags::Command_SetROE, BlueUnits, FVector::ZeroVector, {}, MilSimTags::ROE_FireAtWill);
		C.Submit(C.Red, MilSimTags::Command_SetROE, RedUnits, FVector::ZeroVector, {}, MilSimTags::ROE_FireAtWill);

		auto Destroyed = [&](const TArray<FMilVehicleId>& Tanks)
		{
			int32 N = 0;
			for (const FMilVehicleId V : Tanks) { N += VStore.GetStates()[VStore.IndexOf(V)].bDestroyed ? 1 : 0; }
			return N;
		};
		MilTest::SetCombatEnabled(true);
		const int32 Steps = C.RunUntil([&]() { return Destroyed(BlueTanks) == BlueTanks.Num() || Destroyed(RedTanks) == RedTanks.Num(); }, 20 * 180);
		const int32 BlueLost = Destroyed(BlueTanks);
		const int32 RedLost = Destroyed(RedTanks);
		AddInfo(FString::Printf(TEXT("Gefecht %.1f s: Leopard verloren %d von %d, T-72 verloren %d von %d"),
			Steps / 20.f, BlueLost, BlueTanks.Num(), RedLost, RedTanks.Num()));
		TestTrue(TEXT("Gefecht mit Wirkung (mindestens ein Panzer zerstoert)"), BlueLost + RedLost > 0);
		TestTrue(TEXT("der Leopard-Zug verliert weniger Panzer als der T-72-Zug"), BlueLost < RedLost);
		return true;
	}));
	Finish();
	return true;
}

// Block E Realdaten, E-M6: Aufstellung je Nation - die Gliederung aus dem Katalog bringt nur Fahrzeuge und Soldaten
// ihrer Nation mit (Fahrer generisch), und jede Waffe der Soldaten gehoert zur selben Nation.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRealDeploymentIntegrationTest, "MilSim.Game.Integration.RealDeployment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRealDeploymentIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilDeferredTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		C.ClearMap();
		struct FCase { const TCHAR* Template; const TCHAR* Nation; };
		const FCase Cases[] = {
			{ TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_PlatoonIFV"), TEXT("MilSim.Nation.Germany") },
			{ TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_USA_PlatoonIFV"), TEXT("MilSim.Nation.USA") },
			{ TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_RUS_PlatoonIFV"), TEXT("MilSim.Nation.Russia") },
		};
		float Y = -20000.f;
		for (const FCase& Case : Cases)
		{
			const FGameplayTag Nation = FGameplayTag::RequestGameplayTag(Case.Nation);
			const FMilOrgId Org = C.Spawn(Case.Template, C.Blue, FVector(0.f, Y, 0.f));
			Y += 15000.f;
			TArray<FMilVehicleId> Vehicles;
			C.Orgs->GetModel().CollectVehiclesRecursive(Org, Vehicles);
			const TArray<FMilUnitId> Units = C.UnitsOf(Org);
			if (!TestTrue(FString::Printf(TEXT("%s aufgestellt"), Case.Nation), Vehicles.Num() == 4 && Units.Num() > 20))
			{
				continue;
			}
			int32 Foreign = 0;
			for (const FMilVehicleId V : Vehicles)
			{
				Foreign += C.Vehicles->GetStore().FindDefinition(V)->Real.Nation == Nation ? 0 : 1;
			}
			TestEqual(FString::Printf(TEXT("%s: nur eigene Fahrzeuge"), Case.Nation), Foreign, 0);
			int32 National = 0, Generic = 0;
			for (const FMilUnitId U : Units)
			{
				const UMilUnitDefinition* Def = C.Units->FindDefinition(U);
				if (!Def->Real.IsReal())
				{
					++Generic;		// Fahrer bleiben generisch
					continue;
				}
				++National;
				TestEqual(FString::Printf(TEXT("%s: Soldat der Nation"), Case.Nation), Def->Real.Nation, Nation);
				TestTrue(FString::Printf(TEXT("%s: %s mit Waffe der Nation"), Case.Nation, *Def->GetName()),
					Def->PrimaryWeapon && Def->PrimaryWeapon->Real.Nation == Nation);
			}
			// ND-M2: Deutschland ersetzt auch die Fahrer (Ersetzung durch alle Ebenen); die anderen Staaten noch nicht
			const bool bAllLevels = Nation == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Germany"));
			TestEqual(FString::Printf(TEXT("%s: generisch nur die Fahrer"), Case.Nation), Generic, bAllLevels ? 0 : Vehicles.Num());
			TestTrue(FString::Printf(TEXT("%s: Soldaten der Nation"), Case.Nation), National > 0);
		}
		return true;
	}));
	Finish();
	return true;
}

#endif
