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
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDamage.h"
#include "MilCombatSubsystem.h"
#include "MilSmokeSubsystem.h"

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
			Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
			return true;
		}

		FMilOrgId Spawn(const TCHAR* TemplateName, const FGameplayTag& Faction, const FVector& Location, float Yaw = 0.f)
		{
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), TemplateName, TemplateName));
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

#endif
