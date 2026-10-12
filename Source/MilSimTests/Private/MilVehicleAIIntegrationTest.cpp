#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgAISubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// KI mit Fahrzeugen im PIE (P5-M8), Testkarte: rote "Gruppe (mot.)" patrouilliert weit -> sitzt auf und faehrt; Kontakt
// (blauer Soldat in Sicht der MG-Schuetzen) -> sitzt ab, Fahrer und Schuetzen bleiben; Antrieb zerstoert -> Insassen
// steigen aus.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleAIIntegrationTest, "MilSim.Game.Integration.VehicleAIP5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleAIIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(true);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!UnitSys || UnitSys->GetStore().Num() == 0)
		{
			return false;
		}
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const UMilVehicleMovementSubsystem* VehicleMovement = World->GetSubsystem<UMilVehicleMovementSubsystem>();
		const UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
		UMilOrgAISubsystem* AI = World->GetSubsystem<UMilOrgAISubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		FMilUnitStore& Store = UnitSys->GetStoreMutable();
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Template"), Template))
		{
			return true;
		}
		TArray<FMilUnitId> MapBlue, MapRed;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			(Identity.Faction == Blue ? MapBlue : MapRed).Add(Identity.Id);
		}
		// KI: weite Patrouille, kein Angriff/keine Unterstuetzung (nur Fahrzeugverhalten pruefen)
		FMilOrgAIParams& Params = AI->GetParamsMutable();
		Params.bPatrol = true;
		Params.PatrolRadius = 6000.f;
		Params.MountDistance = 3000.f;
		Params.MountTimeout = 120.f;
		Params.bCanAttack = false;
		Params.bCanSupport = false;
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Red, FTransform(FRotator::ZeroRotator, FVector(-4000.f, 6000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const TArray<FMilVehicleId> Jeeps = Orgs->GetModel().FindOrg(Squad)->Vehicles;
		auto CountMounted = [&]() { int32 N = 0; for (const FMilUnitId U : SquadUnits) { N += Crew->IsMounted(U) ? 1 : 0; } return N; };
		auto RunUntil = [&](TFunction<bool()> Condition, int32 MaxSteps)
		{
			int32 Steps = 0;
			while (!Condition() && Steps < MaxSteps) { Simulation->RunStepsImmediately(1); ++Steps; }
			return Steps;
		};

		// (1) Aufsitzen fuer die weite Patrouille, dann fahren
		const int32 MountSteps = RunUntil([&]() { return CountMounted() == 9; }, 2400);
		TestEqual(FString::Printf(TEXT("KI sitzt auf (%d Schritte)"), MountSteps), CountMounted(), 9);
		for (const FMilUnitId U : SquadUnits)
		{
			if (!Crew->IsMounted(U))
			{
				AddInfo(FString::Printf(TEXT("Nicht eingestiegen: %s einsteigend %d bei %s, Pfad %d, Befehl %s, Jeep2 %s"), *U.ToString(), Crew->IsBoarding(U) ? 1 : 0,
					*Store.FindTransform(U)->Location.ToString(), Store.FindPath(U)->Waypoints.Num(), *Store.FindOrderState(U)->CommandType.ToString(),
					*VStore.FindTransform(Jeeps[1])->Location.ToString()));
			}
		}
		const FVector Start = VStore.FindTransform(Jeeps[0])->Location;
		bool bDrove = false;
		RunUntil([&]() { bDrove |= VehicleMovement->IsMoving(Jeeps[0]); return bDrove && FVector::Dist2D(VStore.FindTransform(Jeeps[0])->Location, Start) > 2000.f; }, 2400);
		TestTrue(FString::Printf(TEXT("Jeeps fahren (%.0f cm)"), FVector::Dist2D(VStore.FindTransform(Jeeps[0])->Location, Start)), bDrove);
		TestEqual(TEXT("Aufgesessen unterwegs"), CountMounted(), 9);

		// (2) Kontakt: blauer Soldat 50 m vor dem Jeep, Blau haelt das Feuer, Rot ohne Schaden
		for (const FMilUnitId U : SquadUnits) { Store.FindWeaponStatsMutable(U)->Damage = 0.f; }
		for (FMilVehicleRuntime& Runtime : VStore.GetRuntimesMutable()) { for (FMilWeaponStationState& Station : Runtime.Stations) { Station.Stats.Damage = 0.f; } }
		FMilCommandRequest Hold;
		Hold.IssuerFaction = Blue;
		Hold.CommandType = MilSimTags::Command_SetROE;
		Hold.ParameterTag = MilSimTags::ROE_HoldFire;
		Hold.Units = MapBlue;
		Commands->SubmitRequest(Hold);
		Simulation->RunStepsImmediately(1);
		const FMilUnitId Bait = MapBlue[0];
		Formations->SetDetached({ Bait }, true);
		const FVector JeepLocation = VStore.FindTransform(Jeeps[0])->Location;
		Store.FindTransformMutable(Bait)->Location = FVector(JeepLocation.X + 5000.f, JeepLocation.Y, Store.FindTransform(Bait)->Location.Z);
		Store.FindPathMutable(Bait)->Reset();
		MilTest::SetCombatEnabled(true);
		RunUntil([&]() { return CountMounted() <= 4; }, 1200);
		int32 CrewInside = 0, PassengersInside = 0;
		for (const FMilVehicleId Jeep : Jeeps)
		{
			const UMilVehicleDefinition* Def = VStore.FindDefinition(Jeep);
			const FMilVehicleRuntime& Runtime = *VStore.FindRuntime(Jeep);
			for (int32 Seat = 0; Seat < Runtime.Seats.Num(); ++Seat)
			{
				if (!Runtime.Seats[Seat].IsValid()) { continue; }
				const FGameplayTag& Role = Def->Seats[Seat].Role;
				(Role == MilSimTags::SeatRole_Driver || Role == MilSimTags::SeatRole_Gunner ? CrewInside : PassengersInside)++;
			}
		}
		TestEqual(TEXT("Kontakt: Mitfahrer abgesessen"), PassengersInside, 0);
		TestEqual(TEXT("Fahrer und Schuetzen bleiben"), CrewInside, 4);

		// (3) Antrieb von Jeep 1 zerstoert -> Insassen steigen aus
		MilTest::SetCombatEnabled(false);
		VStore.FindRuntimeMutable(Jeeps[0])->ZoneHealth[VStore.FindDefinition(Jeeps[0])->FindZone(MilSimTags::VehicleZone_Mobility)] = 0.f;
		RunUntil([&]() { return VStore.CountOccupants(Jeeps[0]) == 0; }, 400);
		TestEqual(TEXT("Ausgefallener Jeep verlassen"), VStore.CountOccupants(Jeeps[0]), 0);
		TestTrue(TEXT("Jeep 2 weiter besetzt"), VStore.CountOccupants(Jeeps[1]) > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
