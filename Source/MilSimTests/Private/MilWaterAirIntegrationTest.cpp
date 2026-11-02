#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilWaterAirTest
{
	struct FContext
	{
		UWorld* World = nullptr;
		UMilOrganizationSubsystem* Orgs = nullptr;
		UMilVehicleSubsystem* Vehicles = nullptr;
		UMilVehicleMovementSubsystem* VehicleMovement = nullptr;
		UMilCrewSubsystem* Crew = nullptr;
		UMilCommandSubsystem* Commands = nullptr;
		UMilSimulationSubsystem* Simulation = nullptr;
		UMilUnitSubsystem* Units = nullptr;
		FGameplayTag Blue;

		bool Init()
		{
			World = AutomationCommon::GetAnyGameWorld();
			Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
			if (!Units || Units->GetStore().Num() == 0)
			{
				return false;
			}
			Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
			Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
			VehicleMovement = World->GetSubsystem<UMilVehicleMovementSubsystem>();
			Crew = World->GetSubsystem<UMilCrewSubsystem>();
			Commands = World->GetSubsystem<UMilCommandSubsystem>();
			Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
			Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			return true;
		}
		void Submit(const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target = FVector::ZeroVector)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		}
		int32 RunUntil(TFunction<bool()> Condition, int32 MaxSteps)
		{
			int32 Steps = 0;
			while (!Condition() && Steps < MaxSteps) { Simulation->RunStepsImmediately(1); ++Steps; }
			return Steps;
		}
		int32 CountMounted(const TArray<FMilUnitId>& InUnits) const { int32 N = 0; for (const FMilUnitId U : InUnits) { N += Crew->IsMounted(U) ? 1 : 0; } return N; }
	};
}

// Boot im PIE (P5-M6), Testkarte, Wasserflaeche im Sueden (Untergrund-Volumen):
// Boot steht im Wasser, Gruppe steigt am Ufer ein, Fahrt nur auf Wasser zum anderen Ufer, Aussteigen an Land;
// Ziel tief im Land -> Boot bleibt im Wasser; Jeep haelt am Wasserrand.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBoatIntegrationTest, "MilSim.Game.Integration.BoatP5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBoatIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		MilWaterAirTest::FContext C;
		if (!C.Init())
		{
			return false;
		}
		// See: x -6000..6000, y -9000..-4000
		AMilSurfaceVolume* Lake = C.World->SpawnActor<AMilSurfaceVolume>(AMilSurfaceVolume::StaticClass(), FTransform(FVector(0.f, -6500.f, 0.f)));
		Lake->Surface = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"));
		Lake->Box->SetBoxExtent(FVector(6000.f, 2500.f, 1000.f));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadBoat.DA_Org_SquadBoat"));
		if (!TestNotNull(TEXT("Template Gruppe (Boot)"), Template))
		{
			return true;
		}
		const FMilOrgId Squad = C.Orgs->SpawnFromTemplate(*Template, C.Blue, FTransform(FRotator(0.f, -90.f, 0.f), FVector(-4000.f, -2400.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> SquadUnits;
		C.Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const TArray<FMilVehicleId>& Boats = C.Orgs->GetModel().FindOrg(Squad)->Vehicles;
		if (!TestEqual(TEXT("Ein Boot"), Boats.Num(), 1))
		{
			return true;
		}
		const FMilVehicleId Boat = Boats[0];
		FMilVehicleStore& VStore = C.Vehicles->GetStoreMutable();
		auto BoatLoc = [&]() { return VStore.FindTransform(Boat)->Location; };
		TestTrue(TEXT("Boot steht im Wasser"), C.VehicleMovement->IsWater(BoatLoc()));

		// Einsteigen am Ufer
		C.Submit(MilSimTags::Command_Mount, SquadUnits);
		const int32 MountSteps = C.RunUntil([&]() { return C.CountMounted(SquadUnits) == 9; }, 1200);
		TestEqual(FString::Printf(TEXT("Am Ufer eingestiegen (%d Schritte)"), MountSteps), C.CountMounted(SquadUnits), 9);

		// Fahrt zum anderen Ufer (Ziel an Land im Osten, noerdlich des Sees)
		const FVector Start = BoatLoc();
		C.Submit(MilSimTags::Command_Move, SquadUnits, FVector(5000.f, -3000.f, 0.f));
		bool bAlwaysWater = true;
		C.RunUntil([&]() { bAlwaysWater &= C.VehicleMovement->IsWater(BoatLoc()); return !C.VehicleMovement->IsMoving(Boat); }, 3000);
		TestTrue(TEXT("Nur auf Wasser gefahren"), bAlwaysWater);
		TestTrue(FString::Printf(TEXT("Weit gefahren (%.0f cm)"), FVector::Dist2D(Start, BoatLoc())), FVector::Dist2D(Start, BoatLoc()) > 6000.f);
		TestTrue(FString::Printf(TEXT("Am Ufer beim Ziel (%.0f cm)"), FVector::Dist2D(BoatLoc(), FVector(5000.f, -4000.f, 0.f))), FVector::Dist2D(BoatLoc(), FVector(5000.f, -4000.f, 0.f)) < 1500.f);

		// Aussteigen an Land
		C.Submit(MilSimTags::Command_Dismount, SquadUnits);
		C.RunUntil([&]() { return C.CountMounted(SquadUnits) == 0; }, 400);
		TestEqual(TEXT("Alle ausgestiegen"), C.CountMounted(SquadUnits), 0);
		int32 OnLand = 0;
		for (const FMilUnitId U : SquadUnits)
		{
			const FVector L = C.Units->GetStore().FindTransform(U)->Location;
			// An Land bzw. am Ufer (Navmesh-Rand bis 1 m an der Wasserlinie; Land liegt hier im Norden)
			const bool bDry = !C.VehicleMovement->IsWater(L) || !C.VehicleMovement->IsWater(L + FVector(0.f, 100.f, 0.f));
			OnLand += bDry ? 1 : 0;
			if (!bDry)
			{
				AddInfo(FString::Printf(TEXT("Im Wasser: %s bei %s, Pfad %d, abgekoppelt %d, Boot %s"), *U.ToString(), *L.ToString(),
					C.Units->GetStore().FindPath(U)->Waypoints.Num(), C.Units->GetStore().FindFormationSlot(U)->bDetached ? 1 : 0, *BoatLoc().ToString()));
			}
		}
		TestEqual(TEXT("Ausgestiegene an Land"), OnLand, SquadUnits.Num());

		// Ziel tief im Land: Boot bleibt im Wasser (naechster Wasserpunkt)
		FMilCommandRequest Direct;
		Direct.IssuerFaction = C.Blue;
		Direct.CommandType = MilSimTags::Command_Move;
		Direct.Vehicles = { Boat };
		Direct.TargetLocation = FVector(-2000.f, 8000.f, 0.f);
		C.Commands->SubmitRequest(Direct);
		C.RunUntil([&]() { return false; }, 200); // ohne Fahrer: steht ohnehin
		TestTrue(TEXT("Boot weiter im Wasser"), C.VehicleMovement->IsWater(BoatLoc()));

		// Jeep umfaehrt das Wasser (Spieltest 2026-11-02). Bis dahin hielt er am Ufer und kam nicht hinueber -
		// der Test prueft deshalb nicht mehr "bleibt vor dem Wasser", sondern die eigentliche Anforderung:
		// nie im Wasser, aber trotzdem am Ziel.
		const UMilOrgTemplate* MotTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		const FMilOrgId Mot = C.Orgs->SpawnFromTemplate(*MotTemplate, C.Blue, FTransform(FRotator(0.f, -90.f, 0.f), FVector(1000.f, -1000.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> MotUnits;
		C.Orgs->GetModel().CollectUnitsRecursive(Mot, MotUnits);
		C.Submit(MilSimTags::Command_Mount, MotUnits);
		C.RunUntil([&]() { return C.CountMounted(MotUnits) == 9; }, 900);
		const FMilVehicleId Jeep = C.Orgs->GetModel().FindOrg(Mot)->Vehicles[0];
		C.Submit(MilSimTags::Command_Move, MotUnits, FVector(1000.f, -8000.f, 0.f));
		bool bJeepDry = true;
		C.RunUntil([&]() { bJeepDry &= !C.VehicleMovement->IsWater(VStore.FindTransform(Jeep)->Location); return !C.VehicleMovement->IsMoving(Jeep); }, 1500);
		TestTrue(TEXT("Jeep nie im Wasser"), bJeepDry);
		const float JeepY = static_cast<float>(VStore.FindTransform(Jeep)->Location.Y);
		TestTrue(FString::Printf(TEXT("Jeep hat das Gewaesser umfahren und das Ziel erreicht (y = %.0f, Ziel -8000)"), JeepY),
			JeepY < -6000.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// Hubschrauber im PIE (P5-M7), Testkarte: Gruppe steigt am Boden ein, Flug (Steigen, Reiseflug, Landen), Aussteigen erst
// nach der Landung; Hindernis auf dem Ziel -> Landung daneben.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilHelicopterIntegrationTest, "MilSim.Game.Integration.HelicopterP5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilHelicopterIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		MilWaterAirTest::FContext C;
		if (!C.Init())
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadAir.DA_Org_SquadAir"));
		if (!TestNotNull(TEXT("Template Gruppe (Luft)"), Template))
		{
			return true;
		}
		const FMilOrgId Squad = C.Orgs->SpawnFromTemplate(*Template, C.Blue, FTransform(FRotator::ZeroRotator, FVector(-4000.f, 6000.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> SquadUnits;
		C.Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const TArray<FMilVehicleId>& Helis = C.Orgs->GetModel().FindOrg(Squad)->Vehicles;
		if (!TestEqual(TEXT("Ein Hubschrauber"), Helis.Num(), 1))
		{
			return true;
		}
		const FMilVehicleId Heli = Helis[0];
		FMilVehicleStore& VStore = C.Vehicles->GetStoreMutable();
		const UMilVehicleDefinition* Def = VStore.FindDefinition(Heli);
		C.Submit(MilSimTags::Command_Mount, SquadUnits);
		C.RunUntil([&]() { return C.CountMounted(SquadUnits) == 9; }, 1200);
		TestEqual(TEXT("Eingestiegen"), C.CountMounted(SquadUnits), 9);

		// Hindernis auf dem Ziel (Kiste 4 x 4 x 2 m)
		const FVector Target(5000.f, 6000.f, 0.f);
		AStaticMeshActor* Box = C.World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, Target + FVector(0.f, 0.f, 100.f), FVector(4.f, 4.f, 2.f)));
		Box->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Box->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Box->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));

		const FVector Start = VStore.FindTransform(Heli)->Location;
		C.Submit(MilSimTags::Command_Move, SquadUnits, Target);
		// Waehrend des Flugs Aussteigen befehlen -> erst nach der Landung
		bool bLeftWhileAirborne = false, bMovedLow = false;
		float MaxAltitude = 0.f;
		bool bDismountOrdered = false;
		const int32 Steps = C.RunUntil([&]()
		{
			const FMilVehicleMotion& M = *VStore.FindMotion(Heli);
			MaxAltitude = FMath::Max(MaxAltitude, M.Altitude);
			bMovedLow |= M.bAirborne && M.Altitude < Def->Flight.CruiseAltitude * 0.4f && FMath::Abs(M.Speed) > 200.f
				&& FVector::Dist2D(VStore.FindTransform(Heli)->Location, Start) < 1500.f;
			if (!bDismountOrdered && M.Altitude > 2000.f)
			{
				bDismountOrdered = true;
				C.Submit(MilSimTags::Command_Dismount, SquadUnits);
			}
			bLeftWhileAirborne |= M.bAirborne && C.CountMounted(SquadUnits) < 9;
			return bDismountOrdered && !M.bAirborne && M.Waypoints.IsEmpty() && C.CountMounted(SquadUnits) == 0;
		}, 4000);
		const FVector End = VStore.FindTransform(Heli)->Location;
		TestTrue(FString::Printf(TEXT("Reiseflughoehe (%.0f cm)"), MaxAltitude), MaxAltitude >= Def->Flight.CruiseAltitude - 1.f);
		TestFalse(TEXT("Erst steigen, dann fliegen"), bMovedLow);
		TestFalse(TEXT("Kein Aussteigen in der Luft"), bLeftWhileAirborne);
		TestTrue(FString::Printf(TEXT("Gelandet nach %d Schritten"), Steps), !VStore.FindMotion(Heli)->bAirborne);
		TestTrue(FString::Printf(TEXT("Nahe dem Ziel (%.0f cm)"), FVector::Dist2D(End, Target)), FVector::Dist2D(End, Target) < 9000.f);
		TestTrue(FString::Printf(TEXT("Nicht auf dem Hindernis (%.0f cm)"), FVector::Dist2D(End, Target)), FVector::Dist2D(End, Target) >= Def->Flight.LandingRadius);
		TestEqual(TEXT("Alle ausgestiegen"), C.CountMounted(SquadUnits), 0);
		int32 Near = 0;
		for (const FMilUnitId U : SquadUnits) { Near += FVector::Dist2D(C.Units->GetStore().FindTransform(U)->Location, End) < 2500.f ? 1 : 0; }
		TestEqual(TEXT("Abgesetzt am Landeplatz"), Near, SquadUnits.Num());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
