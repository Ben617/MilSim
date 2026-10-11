#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Besatzung im PIE (P5-M3), Testkarte, Kampf/KI aus:
// (1) "Gruppe (mot.)" sitzt auf (Taste I): 9 Soldaten auf 2 Jeeps, Fahrer zuerst, Fuehrer Kommandant, verdeckt/exponiert;
// (2) fremder Soldat (andere Gruppe) darf nicht einsteigen;
// (3) Bewegungsbefehl an Eingestiegene wird ignoriert (Fahren ab P5-M4);
// (4) Sitzwechsel auf den freien Sitz; (5) Fahrer faellt aus -> Mitfahrer rueckt nach, Gefallener liegt neben dem Jeep;
// (6) alle steigen aus: am Ausstiegspunkt, wieder in der Formation, Maske leer.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCrewIntegrationTest, "MilSim.Game.Integration.CrewP5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCrewIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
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
		const UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		const FMilUnitStore& Store = UnitSys->GetStore();
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Template"), Template))
		{
			return true;
		}
		// Fremder Soldat: einer der vorhandenen blauen Soldaten (anderer Verband)
		FMilUnitId Foreign;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			if (Identity.Faction == Blue) { Foreign = Identity.Id; break; }
		}
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, 3000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const TArray<FMilVehicleId> Jeeps = Orgs->GetModel().FindOrg(Squad)->Vehicles;
		if (!TestEqual(TEXT("Zwei Jeeps"), Jeeps.Num(), 2))
		{
			return true;
		}
		auto Submit = [&](const FGameplayTag& Type, const TArray<FMilUnitId>& Units, FMilVehicleId Vehicle = FMilVehicleId(), const FVector& Target = FVector::ZeroVector)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.TargetVehicle = Vehicle;
			Request.TargetLocation = Target;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		};
		auto RunUntil = [&](TFunction<bool()> Condition, int32 MaxSteps)
		{
			int32 Steps = 0;
			while (!Condition() && Steps < MaxSteps) { Simulation->RunStepsImmediately(1); ++Steps; }
			return Steps;
		};
		auto CountMounted = [&]() { int32 N = 0; for (const FMilUnitId U : SquadUnits) { N += Crew->IsMounted(U) ? 1 : 0; } return N; };

		// (2) Fremder Soldat
		int32 Count = 0;
		TestTrue(TEXT("Fremder: nicht eigene Gruppe"), Crew->ValidateMount({ Foreign }, Jeeps[0], Count) == EMilCommandRejectReason::NotOwnGroup);
		TestTrue(TEXT("Gruppe: Einsteigen moeglich"), Crew->ValidateMount(SquadUnits, Jeeps[0], Count) == EMilCommandRejectReason::None && Count == 5);

		// (1) Aufsitzen (ohne Zielfahrzeug: Fahrzeuge der eigenen Gruppe)
		Submit(MilSimTags::Command_Mount, SquadUnits);
		const int32 Steps = RunUntil([&]() { return CountMounted() == 9; }, 900);
		TestEqual(FString::Printf(TEXT("Alle 9 eingestiegen (nach %d Schritten)"), Steps), CountMounted(), 9);
		Submit(MilSimTags::Command_Mount, { Foreign }, Jeeps[1]);
		RunUntil([]() { return false; }, 100);
		TestFalse(TEXT("Fremder nicht eingestiegen"), Crew->IsMounted(Foreign) || Crew->IsBoarding(Foreign));
		const UMilVehicleDefinition* Def = VStore.FindDefinition(Jeeps[0]);
		const int32 DriverSeat = Def->FindSeat(MilSimTags::SeatRole_Driver);
		const int32 CommanderSeat = Def->FindSeat(MilSimTags::SeatRole_Commander);
		const int32 GunnerSeat = Def->FindSeat(MilSimTags::SeatRole_Gunner);
		TestTrue(TEXT("Beide Fahrer besetzt"), VStore.FindRuntime(Jeeps[0])->Seats[DriverSeat].IsValid() && VStore.FindRuntime(Jeeps[1])->Seats[DriverSeat].IsValid());
		TestTrue(TEXT("Fuehrer ist Kommandant von Jeep 1"), VStore.FindRuntime(Jeeps[0])->Seats[CommanderSeat] == Orgs->GetModel().FindOrg(Squad)->Commander);
		TestTrue(TEXT("Fahrbereit"), Crew->CanDrive(Jeeps[0]) && Crew->CanDrive(Jeeps[1]));
		TestEqual(TEXT("Jeep 1 voll"), VStore.CountOccupants(Jeeps[0]), 5);
		TestEqual(TEXT("Jeep 2 vier"), VStore.CountOccupants(Jeeps[1]), 4);
		const FMilUnitId Gunner = VStore.FindRuntime(Jeeps[0])->Seats[GunnerSeat];
		const FMilUnitId Driver = VStore.FindRuntime(Jeeps[0])->Seats[DriverSeat];
		TestTrue(TEXT("Schuetze exponiert sichtbar"), Crew->IsInVehicle(Store.IndexOf(Gunner)) && !Crew->IsHiddenInVehicle(Store.IndexOf(Gunner)));
		TestTrue(TEXT("Fahrer verdeckt"), Crew->IsHiddenInVehicle(Store.IndexOf(Driver)));
		TestTrue(TEXT("Insasse am Fahrzeug"), FVector::Dist2D(Store.FindTransform(Driver)->Location, VStore.FindTransform(Jeeps[0])->Location) < 300.f);

		// (3) Bewegungsbefehl wird fuer Eingestiegene ignoriert
		Submit(MilSimTags::Command_Move, SquadUnits, FMilVehicleId(), FVector(3000.f, 3000.f, 0.f));
		Simulation->RunStepsImmediately(40);
		TestEqual(TEXT("Nach Bewegungsbefehl alle noch im Jeep"), CountMounted(), 9);
		TestTrue(TEXT("Fahrer nicht weggelaufen"), FVector::Dist2D(Store.FindTransform(Driver)->Location, VStore.FindTransform(Jeeps[0])->Location) < 300.f);

		// (4) Sitzwechsel: Insasse von Jeep 2 auf den freien Sitz
		const FMilUnitId Switcher = VStore.FindRuntime(Jeeps[1])->Seats[CommanderSeat];
		int32 SeatBefore = INDEX_NONE;
		Crew->GetVehicleOf(Switcher, &SeatBefore);
		Submit(MilSimTags::Command_SwitchSeat, { Switcher });
		int32 SeatAfter = INDEX_NONE;
		Crew->GetVehicleOf(Switcher, &SeatAfter);
		TestTrue(FString::Printf(TEXT("Sitz gewechselt (%d -> %d)"), SeatBefore, SeatAfter), SeatAfter != SeatBefore && SeatAfter != INDEX_NONE);
		TestEqual(TEXT("Weiter vier in Jeep 2"), VStore.CountOccupants(Jeeps[1]), 4);

		// (5) Fahrer faellt aus -> Nachruecker
		UnitSys->ApplyDamage(Driver, 1000.f);
		Simulation->RunStepsImmediately(2);
		const FMilUnitId NewDriver = VStore.FindRuntime(Jeeps[0])->Seats[DriverSeat];
		TestTrue(TEXT("Neuer Fahrer"), NewDriver.IsValid() && NewDriver != Driver && Store.CanAct(NewDriver));
		TestFalse(TEXT("Gefallener nicht mehr im Jeep"), Crew->IsMounted(Driver));
		TestTrue(TEXT("Gefallener neben dem Jeep"), FVector::Dist2D(Store.FindTransform(Driver)->Location, VStore.FindTransform(Jeeps[0])->Location) < 500.f);
		TestTrue(TEXT("Weiter fahrbereit"), Crew->CanDrive(Jeeps[0]));

		// (6) Alle steigen aus
		Submit(MilSimTags::Command_Dismount, SquadUnits);
		RunUntil([&]() { return CountMounted() == 0; }, 200);
		TestEqual(TEXT("Alle ausgestiegen"), CountMounted(), 0);
		TestEqual(TEXT("Jeeps leer"), VStore.CountOccupants(Jeeps[0]) + VStore.CountOccupants(Jeeps[1]), 0);
		int32 Hidden = 0, Near = 0;
		for (const FMilUnitId U : SquadUnits)
		{
			Hidden += Crew->IsInVehicle(Store.IndexOf(U)) ? 1 : 0;
			Near += FMath::Min(FVector::Dist2D(Store.FindTransform(U)->Location, VStore.FindTransform(Jeeps[0])->Location),
				FVector::Dist2D(Store.FindTransform(U)->Location, VStore.FindTransform(Jeeps[1])->Location)) < 2500.f ? 1 : 0; // Fruehere laufen schon in die Formation (Gruppenausdehnung)
		}
		TestEqual(TEXT("Maske leer"), Hidden, 0);
		TestEqual(TEXT("Ausgestiegene neben den Jeeps"), Near, SquadUnits.Num());
		TestFalse(TEXT("Wieder in der Formation"), Store.FindFormationSlot(NewDriver)->bDetached);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
