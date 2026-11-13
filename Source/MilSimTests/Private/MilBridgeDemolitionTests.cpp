#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "Components/BoxComponent.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilSurfaceSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel BR (BR-M4): Bruecke sprengen und instand setzen. Ein Wasserstreifen mit zwei Strassenbruecken (A und B).
// Die Pioniergruppe sprengt A: Ladungen anbringen, zurueckziehen, Einsturz. Ein Trupp auf der Bruecke stuerzt ab,
// ein Fahrzeug mit Weg ueber A plant ueber B um. Danach setzt die Gruppe A mit Baumaterial aus ihrem Lkw instand.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBridgeDemolitionTest, "MilSim.Game.Integration.BridgeDemolition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBridgeDemolitionTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		if (!Units || Units->GetStore().Num() == 0 || !Navigation || Navigation->IsNavigationBuildInProgress())
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Material = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"));
		const FGameplayTag Explosives = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Explosives"));

		// Wasserstreifen Ost-West bei y = -80 m, 12 m breit; Bruecken A (x = -20 m) und B (x = +80 m) quer darueber
		const FVector River(2000.f, -8000.f, 0.f);
		AMilSurfaceVolume* Water = World->SpawnActor<AMilSurfaceVolume>(AMilSurfaceVolume::StaticClass(), FTransform(River));
		Water->Surface = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"));
		Water->Priority = 10;
		Water->Box->SetBoxExtent(FVector(9000.f, 600.f, 500.f));
		World->GetSubsystem<UMilSurfaceSubsystem>()->RegisterVolume(Water);
		const UMilStructureDefinition* BridgeDef = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Terrain_Bridge.DA_Terrain_Bridge"));
		const UMilOrgTemplate* PiGrp = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_PiGrp.DA_Org_PiGrp"));
		const UMilOrgTemplate* Fireteam = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		const UMilOrgTemplate* SquadMot = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Strassenbruecke"), BridgeDef) || !TestNotNull(TEXT("Pioniergruppe"), PiGrp) || !TestNotNull(TEXT("Trupp"), Fireteam)
			|| !TestNotNull(TEXT("Mot. Gruppe"), SquadMot))
		{
			return true;
		}
		auto SpawnBridge = [&](const FVector& At)
		{
			const FTransform Transform(FRotator(0.f, 90.f, 0.f), At + FVector(0.f, 0.f, BridgeDef->GetTotalHeight() * 0.5f));
			AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
			Actor->Definition = BridgeDef;
			Actor->FinishSpawning(Transform);
			return Actor->GetStructureIndex();
		};
		const FVector AAt(-2000.f, -8000.f, 0.f), BAt(8000.f, -8000.f, 0.f);
		const int32 A = SpawnBridge(AAt);
		const int32 B = SpawnBridge(BAt);
		TestTrue(TEXT("Bruecke A traegt"), Engineering->BridgeLoadAt(AAt) >= 30.f);
		TestTrue(TEXT("Hinweis zeigt Art, Traglast und Zustand"), Engineering->DescribeBridgeAt(AAt).Contains(TEXT("30 t"))
			&& Engineering->DescribeBridgeAt(AAt).Contains(TEXT("intakt")));
		TestEqual(TEXT("Eine Ladung fuer 24 m"), UMilEngineeringSubsystem::DemolitionCharges(*BridgeDef), 1);

		// Pioniergruppe 15 m vor dem Nordende, Sprengmittel im Lkw; Trupp mitten auf A
		const int32 VehiclesBefore = Vehicles->GetStore().Num();
		const FMilOrgId Group = Orgs->SpawnFromTemplate(*PiGrp, Blue, FTransform(FRotator(0.f, -90.f, 0.f), FVector(-2000.f, -5300.f, 0.f)), 250.f);
		const FMilOrgId OnBridge = Orgs->SpawnFromTemplate(*Fireteam, Blue, FTransform(AAt), 100.f);
		// Fahrzeug im Norden mit Weg ueber A (steht, bis es umgeplant ist); Navmesh der Karte: +-100 m
		const FMilOrgId Mot = Orgs->SpawnFromTemplate(*SquadMot, Blue, FTransform(FRotator(0.f, -90.f, 0.f), FVector(3000.f, -3000.f, 0.f)), 250.f);
		// zweites Fahrzeug: steht beim Einsturz auf der Bruecke
		const FMilOrgId MotOnBridge = Orgs->SpawnFromTemplate(*SquadMot, Blue, FTransform(FRotator(0.f, -90.f, 0.f), FVector(-6000.f, -3000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		const FMilVehicleId Parked = Orgs->GetModel().FindOrg(MotOnBridge)->Vehicles[0];
		TArray<FMilUnitId> Pioneers, Victims;
		Orgs->GetModel().CollectUnitsRecursive(Group, Pioneers);
		Orgs->GetModel().CollectUnitsRecursive(OnBridge, Victims);
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const int32 TruckIndex = VehiclesBefore;
		VStore.GetRuntimesMutable()[TruckIndex].Cargo.Add(Explosives, 50.f);
		const float ExplosivesBefore = VStore.GetRuntimes()[TruckIndex].Cargo.Get(Explosives);
		const float MaterialBefore = VStore.GetRuntimes()[TruckIndex].Cargo.Get(Material);
		const FMilVehicleId Jeep = Orgs->GetModel().FindOrg(Mot)->Vehicles[0];
		{
			FMilVehicleMotion& Motion = VStore.GetMotionsMutable()[VStore.IndexOf(Jeep)];
			Motion.Waypoints = { FVector(-2000.f, -4000.f, 0.f), AAt, FVector(-2000.f, -9700.f, 0.f) };
			Motion.NextWaypoint = 0;
			Motion.DesiredSpeed = 0.f;
		}
		int32 AmmoBefore = 0;
		for (const FMilUnitId U : Pioneers)
		{
			const FMilUnitSecondary* Secondary = Units->GetStore().FindSecondary(U);
			AmmoBefore += Secondary && Secondary->Weapon && Secondary->Weapon->Secondary.Effect == EMilSecondaryEffect::Demolition ? Secondary->Ammo : 0;
		}

		// ---- Sprengen
		FGameplayTagContainer Available;
		Commands->GetAvailableCommands(Blue, Pioneers, {}, Available);
		TestTrue(TEXT("Befehl \"Bruecke sprengen\" steht den Pionieren zur Verfuegung"), Available.HasTagExact(MilSimTags::Command_DemolishBridge));
		TestFalse(TEXT("Instandsetzen erst, wenn eine Bruecke gesprengt ist"), Available.HasTagExact(MilSimTags::Command_RepairBridge));
		FMilCommandRequest Demolish;
		Demolish.IssuerFaction = Blue;
		Demolish.CommandType = MilSimTags::Command_DemolishBridge;
		Demolish.Units = Pioneers;
		Demolish.TargetLocation = AAt;
		TestTrue(TEXT("Sprengbefehl angenommen"), Commands->SubmitRequest(Demolish).IsAccepted());
		bool bFuseSeen = false;
		int32 Steps = 0;
		for (; Steps < 6000 && !Engineering->GetStructures()[A].bDestroyed; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			bFuseSeen |= Engineering->GetDemolishProgress(A) >= 1.f;
			if (bFuseSeen)
			{
				// Trupp steht der Laenge nach auf der Fahrbahn (ohne Befehl zieht ihn die Formation sonst zurueck)
				for (int32 k = 0; k < Victims.Num(); ++k)
				{
					Units->GetStoreMutable().FindTransformMutable(Victims[k])->Location = AAt + FVector(0.f, (k - (Victims.Num() - 1) * 0.5f) * 200.f, 0.f);
				}
				Vehicles->GetStoreMutable().GetTransformsMutable()[Vehicles->GetStore().IndexOf(Parked)].Location = AAt + FVector(0.f, 500.f, 0.f);
			}
		}
		AddInfo(FString::Printf(TEXT("Sprengung nach %d Schritten"), Steps));
		if (!TestTrue(TEXT("Bruecke A gesprengt"), Engineering->GetStructures()[A].bDestroyed))
		{
			return true;
		}
		TestTrue(TEXT("Zuender lief vor dem Einsturz"), bFuseSeen);
		TestTrue(TEXT("A traegt nicht mehr"), Engineering->BridgeLoadAt(AAt) < 0.f);
		TestFalse(TEXT("B unversehrt"), Engineering->GetStructures()[B].bDestroyed);
		TestTrue(TEXT("Hinweis: gesprengt"), Engineering->DescribeBridgeAt(AAt).Contains(TEXT("gesprengt")));
		int32 Fallen = 0;
		for (const FMilUnitId U : Victims) { Fallen += Units->GetStore().CanAct(U) ? 0 : 1; }
		TestEqual(TEXT("Trupp auf der Bruecke abgestuerzt"), Fallen, Victims.Num());
		TestTrue(TEXT("Fahrzeug auf der Bruecke zerstoert"), Vehicles->GetStore().GetStates()[Vehicles->GetStore().IndexOf(Parked)].bDestroyed);
		int32 PioneersAlive = 0;
		for (const FMilUnitId U : Pioneers) { PioneersAlive += Units->GetStore().CanAct(U) ? 1 : 0; }
		TestEqual(TEXT("Pioniere haben sich zurueckgezogen (alle unverletzt)"), PioneersAlive, Pioneers.Num());
		int32 AmmoAfter = 0;
		for (const FMilUnitId U : Pioneers)
		{
			const FMilUnitSecondary* Secondary = Units->GetStore().FindSecondary(U);
			AmmoAfter += Secondary && Secondary->Weapon && Secondary->Weapon->Secondary.Effect == EMilSecondaryEffect::Demolition ? Secondary->Ammo : 0;
		}
		const float Used = (AmmoBefore - AmmoAfter) + (ExplosivesBefore - VStore.GetRuntimes()[TruckIndex].Cargo.Get(Explosives)) / UMilEngineeringSubsystem::DemolishExplosivesPerCharge;
		// Die eigene Sprengladung fuellt die Logistik sofort aus dem Lkw nach (Gueterart Sprengmittel, kg) - verbraucht
		// ist also entweder eine Ladung oder Sprengmittel aus dem Laderaum
		TestTrue(FString::Printf(TEXT("Sprengmittel verbraucht (%.2f)"), Used), Used > 0.f);

		// ---- Fahrzeug plant ueber B um
		{
			const FMilVehicleMotion& Before = VStore.GetMotions()[VStore.IndexOf(Jeep)];
			AddInfo(FString::Printf(TEXT("Fahrzeugweg vor dem Umplanen: %d Punkte, naechster %d"), Before.Waypoints.Num(), Before.NextWaypoint));
		}
		int32 StillOver = 0;
		for (int32 k = 0; k < 400 && (StillOver = World->GetSubsystem<UMilVehicleMovementSubsystem>()->ReplanAroundBridge(A)) > 0; k += 20)
		{
			Simulation->RunStepsImmediately(20);
		}
		AddInfo(FString::Printf(TEXT("Fahrzeuge noch ueber A: %d"), StillOver));
		const FMilVehicleMotion& JeepMotion = VStore.GetMotions()[VStore.IndexOf(Jeep)];
		const FMilStructureState& BState = Engineering->GetStructures()[B];
		const FMilStructureState& AState = Engineering->GetStructures()[A];
		bool bOverA = false, bOverB = false;
		for (int32 w = JeepMotion.NextWaypoint; w < JeepMotion.Waypoints.Num(); ++w)
		{
			bOverA |= MilSim::Structure::Contains(AState.Location, AState.Yaw, BridgeDef->HalfExtent, JeepMotion.Waypoints[w], 100.f);
			bOverB |= MilSim::Structure::Contains(BState.Location, BState.Yaw, BridgeDef->HalfExtent, JeepMotion.Waypoints[w], 300.f);
		}
		TestFalse(TEXT("Fahrzeugweg fuehrt nicht mehr ueber A"), bOverA);
		TestTrue(TEXT("Fahrzeugweg fuehrt ueber B"), bOverB);

		// ---- Instandsetzen
		Available.Reset();
		Commands->GetAvailableCommands(Blue, Pioneers, {}, Available);
		TestTrue(TEXT("Befehl \"Bruecke instand setzen\" steht zur Verfuegung"), Available.HasTagExact(MilSimTags::Command_RepairBridge));
		FMilCommandRequest Repair = Demolish;
		Repair.CommandType = MilSimTags::Command_RepairBridge;
		TestTrue(TEXT("Instandsetzung angenommen"), Commands->SubmitRequest(Repair).IsAccepted());
		bool bProgressSeen = false;
		for (Steps = 0; Steps < 8000 && Engineering->GetStructures()[A].bDestroyed; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			const float Progress = Engineering->GetBridgeRepairProgress(A);
			bProgressSeen |= Progress > 0.2f && Progress < 0.9f;
		}
		AddInfo(FString::Printf(TEXT("Instandsetzung nach %d Schritten"), Steps));
		TestFalse(TEXT("Bruecke A instand gesetzt"), Engineering->GetStructures()[A].bDestroyed);
		TestTrue(TEXT("Fortschritt war sichtbar"), bProgressSeen);
		TestTrue(TEXT("A traegt wieder"), Engineering->BridgeLoadAt(AAt) >= 30.f);
		const float MaterialUsed = MaterialBefore - VStore.GetRuntimes()[TruckIndex].Cargo.Get(Material);
		TestEqual(TEXT("Baumaterial: 1 je Meter (24)"), MaterialUsed, 24.f, 0.5f);
		if (const AMilStructureActor* Actor = Cast<AMilStructureActor>(Engineering->GetStructures()[A].Actor.Get()))
		{
			TestEqual(TEXT("Darstellung wieder unbeschaedigt"), static_cast<int32>(Actor->GetDamageVisual()), 0);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
