#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "Components/BoxComponent.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilPerceptionSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovement.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Bodenbewegung im PIE (P5-M4), Testkarte, Kampf/KI aus:
// (1) aufgesessene Gruppe faehrt auf Befehl (Strasse): Marschgeschwindigkeit, Ankunft, Insassen fahren mit, Kraftstoff
//     sinkt, Motorgeraeusch, vom Gegner gehoert; (2) im Schlamm langsamer; (3) Fahrbefehl direkt an ein Fahrzeug;
// (4) abgesessene Gruppe mit Fahrer im Jeep: Jeep folgt mit Abstand; (5) ohne Fahrer bzw. ohne Kraftstoff kein Fahren.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleMovementIntegrationTest, "MilSim.Game.Integration.VehicleMovementP5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleMovementIntegrationTest::RunTest(const FString& Parameters)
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
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const UMilVehicleMovementSubsystem* VehicleMovement = World->GetSubsystem<UMilVehicleMovementSubsystem>();
		const UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
		const UMilPerceptionSubsystem* Perception = World->GetSubsystem<UMilPerceptionSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		const FMilUnitStore& Store = UnitSys->GetStore();
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Template"), Template))
		{
			return true;
		}
		// Untergrund: Strasse ueberall (Prioritaet 0), Schlamm-Feld im Norden (Prioritaet 1)
		auto SpawnVolume = [World](const TCHAR* Surface, const FVector& Center, const FVector& Extent, int32 Priority)
		{
			AMilSurfaceVolume* Volume = World->SpawnActor<AMilSurfaceVolume>(AMilSurfaceVolume::StaticClass(), FTransform(Center));
			Volume->Surface = FGameplayTag::RequestGameplayTag(Surface);
			Volume->Priority = Priority;
			Volume->Box->SetBoxExtent(Extent);
			return Volume;
		};
		SpawnVolume(TEXT("MilSim.Surface.Road"), FVector::ZeroVector, FVector(20000.f, 20000.f, 2000.f), 0);
		SpawnVolume(TEXT("MilSim.Surface.Mud"), FVector(0.f, 7500.f, 0.f), FVector(9000.f, 1500.f, 2000.f), 1);

		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-5000.f, 0.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const TArray<FMilVehicleId> Jeeps = Orgs->GetModel().FindOrg(Squad)->Vehicles;
		if (!TestEqual(TEXT("Zwei Jeeps"), Jeeps.Num(), 2))
		{
			return true;
		}
		auto Submit = [&](const FGameplayTag& Type, const TArray<FMilUnitId>& Units, const FVector& Target = FVector::ZeroVector,
			const TArray<FMilVehicleId>& DirectVehicles = {}, FMilVehicleId TargetVehicle = FMilVehicleId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.Vehicles = DirectVehicles;
			Request.TargetLocation = Target;
			Request.TargetVehicle = TargetVehicle;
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
		auto Loc = [&](FMilVehicleId V) { return VStore.FindTransform(V)->Location; };

		Submit(MilSimTags::Command_Mount, SquadUnits);
		RunUntil([&]() { return CountMounted() == 9; }, 900);
		TestEqual(TEXT("Aufgesessen"), CountMounted(), 9);
		const float FuelBefore = VStore.FindState(Jeeps[0])->Fuel;
		const FMilUnitId Driver = VStore.FindRuntime(Jeeps[0])->Seats[VStore.FindDefinition(Jeeps[0])->FindSeat(MilSimTags::SeatRole_Driver)];

		// (1) Fahrt auf der Strasse (Marsch), Ziel 90 m oestlich
		const FVector Target(4000.f, 0.f, 0.f);
		Submit(MilSimTags::Command_Move, SquadUnits, Target);
		float MaxSpeed = 0.f, MaxNoise = 0.f;
		const int32 Steps = RunUntil([&]()
		{
			MaxSpeed = FMath::Max(MaxSpeed, VStore.FindMotion(Jeeps[0])->Speed);
			MaxNoise = FMath::Max(MaxNoise, VehicleMovement->GetNoiseRange(VStore.IndexOf(Jeeps[0])));
			return !VehicleMovement->IsMoving(Jeeps[0]) && !VehicleMovement->IsMoving(Jeeps[1]);
		}, 2000);
		const UMilVehicleDefinition* Def = VStore.FindDefinition(Jeeps[0]);
		TestTrue(FString::Printf(TEXT("Marschgeschwindigkeit erreicht (%.0f von %.0f)"), MaxSpeed, Def->Movement.CruiseSpeed),
			MaxSpeed > Def->Movement.CruiseSpeed * 0.8f && MaxSpeed <= Def->Movement.CruiseSpeed + 1.f);
		// Fahrzeugformation Kolonne (Standard, F-M4): erstes Fahrzeug am Ziel, zweites ~25 m dahinter
		const float NearDistance = FMath::Min(FVector::Dist2D(Loc(Jeeps[0]), Target), FVector::Dist2D(Loc(Jeeps[1]), Target));
		const float FarDistance = FMath::Max(FVector::Dist2D(Loc(Jeeps[0]), Target), FVector::Dist2D(Loc(Jeeps[1]), Target));
		TestTrue(FString::Printf(TEXT("Angekommen nach %d Schritten (%.0f / %.0f cm vom Ziel, Kolonne)"), Steps, NearDistance, FarDistance),
			NearDistance < 1500.f && FMath::IsNearlyEqual(FarDistance - NearDistance, 2500.f, 900.f));
		TestTrue(TEXT("Nebeneinander, nicht uebereinander"), FVector::Dist2D(Loc(Jeeps[0]), Loc(Jeeps[1])) > 300.f);
		TestEqual(TEXT("Alle noch im Jeep"), CountMounted(), 9);
		TestTrue(TEXT("Fahrer faehrt mit"), FVector::Dist2D(Store.FindTransform(Driver)->Location, Loc(Jeeps[0])) < 300.f);
		TestTrue(FString::Printf(TEXT("Kraftstoff verbraucht (%.3f -> %.3f l)"), FuelBefore, VStore.FindState(Jeeps[0])->Fuel), VStore.FindState(Jeeps[0])->Fuel < FuelBefore);
		TestTrue(FString::Printf(TEXT("Motorgeraeusch in Fahrt (%.0f cm)"), MaxNoise), MaxNoise >= Def->Noise.Moving * 0.99f);
		TestEqual(TEXT("Untergrund Strasse"), VehicleMovement->GetSurface(VStore.IndexOf(Jeeps[0])), FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road")));
		// Rote Gruppe (Testkarte, ~70 m entfernt) hoert den Motor
		const FMilContactList* RedContacts = Perception->FindContacts(Red);
		TestTrue(TEXT("Gegner hat Fahrzeug gehoert/gesehen"), RedContacts && RedContacts->FindVehicle(Jeeps[0]) != nullptr);

		// (2) Schlamm: Fahrt quer durch das Schlammfeld
		Submit(MilSimTags::Command_Move, SquadUnits, FVector(4000.f, 7500.f, 0.f));
		float MaxMudSpeed = 0.f;
		int32 MudSteps = 0;
		RunUntil([&]()
		{
			if (VehicleMovement->GetSurface(VStore.IndexOf(Jeeps[0])) == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud")))
			{
				if (++MudSteps > 40) { MaxMudSpeed = FMath::Max(MaxMudSpeed, VStore.FindMotion(Jeeps[0])->Speed); }
			}
			return !VehicleMovement->IsMoving(Jeeps[0]) && !VehicleMovement->IsMoving(Jeeps[1]);
		}, 4000);
		const float MudFactor = MilSim::VehicleMovement::FindSurfaceFactors(*Def, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"))).SpeedFactor;
		TestTrue(FString::Printf(TEXT("Im Schlamm gefahren (%d Schritte)"), MudSteps), MudSteps > 40);
		TestTrue(FString::Printf(TEXT("Im Schlamm langsam (%.0f <= %.0f)"), MaxMudSpeed, Def->Movement.CruiseSpeed * MudFactor),
			MaxMudSpeed <= Def->Movement.CruiseSpeed * MudFactor + 1.f && MaxMudSpeed > 0.f);

		// (3) Direkt an ein Fahrzeug: nur Jeep 1 faehrt
		const FVector Jeep2Before = Loc(Jeeps[1]);
		Submit(MilSimTags::Command_Move, {}, FVector(4000.f, -3000.f, 0.f), { Jeeps[0] });
		RunUntil([&]() { return !VehicleMovement->IsMoving(Jeeps[0]); }, 3000);
		TestTrue(FString::Printf(TEXT("Jeep 1 am Ziel (%.0f cm)"), FVector::Dist2D(Loc(Jeeps[0]), FVector(4000.f, -3000.f, 0.f))), FVector::Dist2D(Loc(Jeeps[0]), FVector(4000.f, -3000.f, 0.f)) < 800.f);
		TestTrue(TEXT("Jeep 2 unbewegt"), FVector::Dist2D(Loc(Jeeps[1]), Jeep2Before) < 50.f);

		// (4) Abgesessene Gruppe, Fahrer bleibt im Jeep 1: Jeep folgt mit Abstand
		TArray<FMilUnitId> Others = SquadUnits;
		Others.Remove(Driver);
		Submit(MilSimTags::Command_Dismount, Others);
		RunUntil([&]() { return CountMounted() <= 1; }, 400);
		TestTrue(TEXT("Nur der Fahrer sitzt"), CountMounted() == 1 && Crew->IsMounted(Driver));
		TestTrue(TEXT("Jeep 1 fahrbereit, Jeep 2 nicht"), VehicleMovement->CanDrive(Jeeps[0]) && !VehicleMovement->CanDrive(Jeeps[1]));
		const FVector GroupTarget(-2000.f, -3000.f, 0.f);
		Submit(MilSimTags::Command_Move, SquadUnits, GroupTarget);
		RunUntil([&]() { return !VehicleMovement->IsMoving(Jeeps[0]); }, 3000);
		const float FollowDistance = FVector::Dist2D(Loc(Jeeps[0]), GroupTarget);
		TestTrue(FString::Printf(TEXT("Jeep folgt mit Abstand (%.0f cm vom Ziel)"), FollowDistance), FollowDistance > 1000.f && FollowDistance < 3500.f);
		TestTrue(TEXT("Jeep 2 ohne Fahrer steht"), FVector::Dist2D(Loc(Jeeps[1]), Jeep2Before) < 50.f);

		// (5) Ohne Kraftstoff kein Fahren
		VStore.FindStateMutable(Jeeps[0])->Fuel = 0.f;
		const FVector Before = Loc(Jeeps[0]);
		Submit(MilSimTags::Command_Move, {}, FVector(-4000.f, 4000.f, 0.f), { Jeeps[0] });
		Simulation->RunStepsImmediately(100);
		TestTrue(TEXT("Tank leer: steht"), FVector::Dist2D(Loc(Jeeps[0]), Before) < 50.f);
		TestFalse(TEXT("Tank leer: Motor aus"), VStore.FindState(Jeeps[0])->bEngineOn);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
