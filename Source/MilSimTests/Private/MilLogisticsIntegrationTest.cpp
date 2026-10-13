#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilDepotActor.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilLogisticsSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilCrewSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilLogisticsTest
{
	AMilDepotActor* SpawnDepot(UWorld* World, const FGameplayTag& Faction, const FVector& Location, TArray<FMilInventoryItem> Stock)
	{
		AMilDepotActor* Depot = World->SpawnActorDeferred<AMilDepotActor>(AMilDepotActor::StaticClass(), FTransform(Location));
		Depot->DepotName = TEXT("Testdepot");
		Depot->Faction = Faction;
		Depot->Radius = 3000.f;
		Depot->StartStock = MoveTemp(Stock);
		Depot->FinishSpawning(FTransform(Location));
		return Depot;
	}
}

// P6-M2: Gruppe ohne Munition fuellt im Depot auf; Jeep tankt; Depot wechselt bei Einnahme die Fraktion
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDepotIntegrationTest, "MilSim.Game.Integration.Depot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDepotIntegrationTest::RunTest(const FString& Parameters)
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
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle"));
		const FGameplayTag Grenade = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Grenade"));
		const FGameplayTag Fuel = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Fuel"));
		TestTrue(TEXT("Gueterkatalog geladen"), Logistics->GetCatalog().Num() >= 8);

		const FVector DepotLocation(-20000.f, 0.f, 0.f);
		AMilDepotActor* DepotActor = MilLogisticsTest::SpawnDepot(World, Blue, DepotLocation, { { Rifle, 5000.f }, { Grenade, 40.f }, { Fuel, 500.f } });
		const int32 DepotIndex = DepotActor->GetDepotIndex();
		if (!TestTrue(TEXT("Depot angemeldet"), Logistics->GetDepots().IsValidIndex(DepotIndex)))
		{
			return true;
		}

		// Blaue Gruppe ohne Munition (leere Magazine, keine Handgranaten) in den Ladebereich
		TArray<FMilUnitId> Squad;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			if (Identity.Faction == Blue && Squad.Num() < 6)
			{
				Squad.Add(Identity.Id);
			}
		}
		Formations->SetDetached(Squad, true);
		for (int32 k = 0; k < Squad.Num(); ++k)
		{
			FMilUnitTransform* T = Store.FindTransformMutable(Squad[k]);
			T->Location = DepotLocation + FVector(500.f + k * 200.f, 300.f, 0.f);
			Store.FindPathMutable(Squad[k])->Reset();
			FMilUnitWeaponState* Weapon = Store.FindWeaponStateMutable(Squad[k]);
			for (int32& Rounds : Weapon->Magazines) { Rounds = 0; }
			Store.FindCombatMutable(Squad[k])->Grenades = 0;
		}
		Store.CapturePreviousTransforms();
		Simulation->RunStepsImmediately(400); // 20 s
		int32 Full = 0;
		for (const FMilUnitId U : Squad)
		{
			const UMilUnitDefinition* Definition = Units->FindDefinition(U);
			const FMilUnitWeaponState* Weapon = Store.FindWeaponState(U);
			int32 Rounds = 0;
			for (const int32 R : Weapon->Magazines) { Rounds += R; }
			const bool bFull = Definition && Rounds == Definition->MagazineCount * Store.FindWeaponStats(U)->MagazineCapacity
				&& Store.FindCombat(U)->Grenades == Definition->GrenadeCount;
			Full += bFull ? 1 : 0;
		}
		TestEqual(TEXT("Alle Soldaten im Ladebereich aufgefuellt"), Full, Squad.Num());
		const FMilDepotState& Depot = Logistics->GetDepots()[DepotIndex];
		TestTrue(FString::Printf(TEXT("Depotbestand Munition gesunken (%.0f)"), Depot.Stock.Get(Rifle)), Depot.Stock.Get(Rifle) < 5000.f);
		TestTrue(TEXT("Depotbestand Handgranaten gesunken"), Depot.Stock.Get(Grenade) < 40.f);

		// Jeep mit leerem Tank im Ladebereich tankt
		const UMilVehicleDefinition* Jeep = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Jeep.DA_Vehicle_Jeep"));
		if (TestNotNull(TEXT("Jeep-Definition"), Jeep))
		{
			FMilVehicleSpawnParams Params;
			Params.Faction = Blue;
			Params.Location = DepotLocation + FVector(-800.f, 0.f, 0.f);
			Params.FuelFraction = 0.f;
			const FMilVehicleId Car = Vehicles->CreateVehicle(*Jeep, Params);
			Simulation->RunStepsImmediately(200); // 10 s bei 20 l/s
			const float Liters = Vehicles->GetStore().FindState(Car)->Fuel;
			TestTrue(FString::Printf(TEXT("Jeep getankt (%.0f l)"), Liters), Liters >= FMath::Min(Jeep->Fuel.Capacity, 150.f) - 1.f);
		}

		// Einnehmen: blaue Soldaten verlassen den Ladebereich, ein roter betritt ihn
		for (const FMilUnitId U : Squad)
		{
			Store.FindTransformMutable(U)->Location = DepotLocation + FVector(0.f, 20000.f, 0.f);
		}
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			if (Identity.Faction == Blue && FVector::Dist2D(Store.FindTransform(Identity.Id)->Location, DepotLocation) < 3500.f)
			{
				Store.FindTransformMutable(Identity.Id)->Location = DepotLocation + FVector(0.f, -20000.f, 0.f);
			}
		}
		FMilUnitId Raider;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { if (Identity.Faction == Red) { Raider = Identity.Id; break; } }
		Formations->SetDetached({ Raider }, true);
		Store.FindTransformMutable(Raider)->Location = DepotLocation + FVector(300.f, 0.f, 0.f);
		Store.FindPathMutable(Raider)->Reset();
		Store.CapturePreviousTransforms();
		int32 Captures = 0;
		const FDelegateHandle Handle = Logistics->OnDepotCaptured.AddLambda([&](int32, const FGameplayTag&, const FGameplayTag&) { ++Captures; });
		Simulation->RunStepsImmediately(30);
		Logistics->OnDepotCaptured.Remove(Handle);
		TestTrue(TEXT("Depot jetzt rot"), Logistics->GetDepots()[DepotIndex].Faction == Red);
		TestEqual(TEXT("Ein Einnahme-Ereignis"), Captures, 1);
		TestTrue(TEXT("Bestand bleibt beim Depot"), Logistics->GetDepots()[DepotIndex].Stock.Get(Rifle) > 0.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// P6-M3: Transport-Lkw laedt im Depot und versorgt eine Gruppe im Feld; Tank-Lkw betankt Jeeps
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSupplyVehicleIntegrationTest, "MilSim.Game.Integration.SupplyVehicles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSupplyVehicleIntegrationTest::RunTest(const FString& Parameters)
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
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle"));
		const FGameplayTag Grenade = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Grenade"));
		const FGameplayTag Fuel = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Fuel"));
		const UMilVehicleDefinition* TruckDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_SupplyTruck.DA_Vehicle_SupplyTruck"));
		const UMilVehicleDefinition* TankerDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_FuelTruck.DA_Vehicle_FuelTruck"));
		const UMilVehicleDefinition* JeepDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Jeep.DA_Vehicle_Jeep"));
		if (!TestNotNull(TEXT("Transport-Lkw"), TruckDef) || !TestNotNull(TEXT("Tank-Lkw"), TankerDef) || !TestNotNull(TEXT("Jeep"), JeepDef))
		{
			return true;
		}
		TestTrue(TEXT("Lkw: 5 t Laderaum"), FMath::IsNearlyEqual(TruckDef->Cargo.CapacityKg, 5000.f));
		TestTrue(TEXT("Tank-Lkw nur Kraftstoff"), TankerDef->Cargo.AllowsSupply(Fuel) && !TankerDef->Cargo.AllowsSupply(Rifle));

		// Depot und leerer Lkw im Ladebereich: Befehl Laden
		const FVector DepotLocation(-20000.f, 0.f, 0.f);
		AMilDepotActor* DepotActor = MilLogisticsTest::SpawnDepot(World, Blue, DepotLocation, { { Rifle, 3000.f }, { Grenade, 50.f } });
		const int32 DepotIndex = DepotActor->GetDepotIndex();
		auto Spawn = [&](const UMilVehicleDefinition* Def, const FVector& Location, float FuelFraction)
		{
			FMilVehicleSpawnParams Params;
			Params.Faction = Blue;
			Params.Location = Location;
			Params.FuelFraction = FuelFraction;
			return Vehicles->CreateVehicle(*Def, Params);
		};
		const FMilVehicleId Truck = Spawn(TruckDef, DepotLocation + FVector(1000.f, 0.f, 0.f), 1.f);
		TestTrue(TEXT("Lkw startet mit Sollbeladung"), VStore.FindRuntime(Truck)->Cargo.Get(Rifle) > 0.f);
		VStore.FindRuntimeMutable(Truck)->Cargo = FMilInventory();
		FGameplayTagContainer Available;
		Commands->GetAvailableCommands(Blue, {}, { Truck }, Available);
		TestTrue(TEXT("Laden im Ladebereich verfuegbar"), Available.HasTagExact(MilSimTags::Command_Load));
		FMilCommandRequest Load;
		Load.IssuerFaction = Blue;
		Load.CommandType = MilSimTags::Command_Load;
		Load.Vehicles = { Truck };
		TestTrue(TEXT("Laden angenommen"), Commands->SubmitRequest(Load).IsAccepted());
		Simulation->RunStepsImmediately(1);
		TestTrue(TEXT("Laedt"), Logistics->IsLoading(Truck));
		Simulation->RunStepsImmediately(600); // 30 s
		const FMilInventory& Cargo = VStore.FindRuntime(Truck)->Cargo;
		TestFalse(TEXT("Laden beendet"), Logistics->IsLoading(Truck));
		TestEqual(TEXT("Depotbestand Munition komplett geladen (Soll 30 000 > Bestand)"), Cargo.Get(Rifle), 3000.f, 1.f);
		TestEqual(TEXT("Handgranaten geladen"), Cargo.Get(Grenade), 50.f, 0.5f);
		TestEqual(TEXT("Depot leer"), Logistics->GetDepots()[DepotIndex].Stock.Get(Rifle), 0.f, 1.f);

		// Lkw faehrt (versetzt) zu einer Gruppe ohne Munition weit weg vom Depot und haelt: Ausgabe im Feld
		const FVector Field(5000.f, 8000.f, 0.f);
		VStore.FindTransformMutable(Truck)->Location = Field;
		TArray<FMilUnitId> Squad;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { if (Identity.Faction == Blue && Squad.Num() < 4) { Squad.Add(Identity.Id); } }
		Formations->SetDetached(Squad, true);
		for (int32 k = 0; k < Squad.Num(); ++k)
		{
			Store.FindTransformMutable(Squad[k])->Location = Field + FVector(300.f * k, 600.f, 0.f);
			Store.FindPathMutable(Squad[k])->Reset();
			for (int32& Rounds : Store.FindWeaponStateMutable(Squad[k])->Magazines) { Rounds = 0; }
		}
		Store.CapturePreviousTransforms();
		const float CargoBefore = Cargo.Get(Rifle);
		Simulation->RunStepsImmediately(300);
		int32 Refilled = 0;
		for (const FMilUnitId U : Squad)
		{
			int32 Rounds = 0;
			for (const int32 R : Store.FindWeaponState(U)->Magazines) { Rounds += R; }
			Refilled += Rounds == Units->FindDefinition(U)->MagazineCount * Store.FindWeaponStats(U)->MagazineCapacity ? 1 : 0;
		}
		TestEqual(TEXT("Gruppe im Feld aufgefuellt"), Refilled, Squad.Num());
		TestTrue(FString::Printf(TEXT("Ladung verbraucht (%.0f -> %.0f)"), CargoBefore, Cargo.Get(Rifle)), Cargo.Get(Rifle) < CargoBefore);

		// Tank-Lkw neben zwei Jeeps mit leerem Tank
		const FVector Park(-5000.f, -9000.f, 0.f);
		const FMilVehicleId Tanker = Spawn(TankerDef, Park, 1.f);
		const FMilVehicleId JeepA = Spawn(JeepDef, Park + FVector(600.f, 0.f, 0.f), 0.f);
		const FMilVehicleId JeepB = Spawn(JeepDef, Park + FVector(-600.f, 300.f, 0.f), 0.f);
		const float TankerFuel = VStore.FindRuntime(Tanker)->Cargo.Get(Fuel);
		TestEqual(TEXT("Tank-Lkw mit 6000 l"), TankerFuel, 6000.f, 1.f);
		Simulation->RunStepsImmediately(300); // 15 s, 20 l/s je Jeep
		TestEqual(TEXT("Jeep A voll"), VStore.FindState(JeepA)->Fuel, JeepDef->Fuel.Capacity, 1.f);
		TestEqual(TEXT("Jeep B voll"), VStore.FindState(JeepB)->Fuel, JeepDef->Fuel.Capacity, 1.f);
		TestEqual(TEXT("Tank-Lkw abgegeben"), VStore.FindRuntime(Tanker)->Cargo.Get(Fuel), TankerFuel - 2.f * JeepDef->Fuel.Capacity, 2.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// P6-M4: Logistiktrupp versorgt auf Befehl einen Zug (Aufsitzen -> Depot -> laden -> Zug -> ausgeben -> zurueck);
// Soldaten geben Munition im Verband weiter
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilResupplyIntegrationTest, "MilSim.Game.Integration.Resupply",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilResupplyIntegrationTest::RunTest(const FString& Parameters)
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
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle"));
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs()) { if (Orgs->GetModel().FindOrg(Root)->Faction == Blue) { Platoon = Root; } }
		TArray<FMilUnitId> PlatoonUnits;
		Orgs->GetModel().CollectUnitsRecursive(Platoon, PlatoonUnits);

		// Weitergeben im Verband: Soldat ohne Munition neben einem Kameraden derselben Gruppe
		{
			const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Orgs->GetModel().GetOrgOfUnit(PlatoonUnits.Last()));
			if (TestTrue(TEXT("Gruppe mit mindestens zwei Soldaten"), Node && Node->Units.Num() >= 2))
			{
				const FMilUnitId Empty = Node->Units[0], Donor = Node->Units[1];
				World->GetSubsystem<UMilFormationSubsystem>()->SetDetached({ Empty, Donor }, true);
				Store.FindTransformMutable(Donor)->Location = Store.FindTransform(Empty)->Location + FVector(200.f, 0.f, 0.f);
				Store.FindPathMutable(Empty)->Reset();
				Store.FindPathMutable(Donor)->Reset();
				for (int32& R : Store.FindWeaponStateMutable(Empty)->Magazines) { R = 0; }
				Store.CapturePreviousTransforms();
				int32 DonorBefore = 0;
				for (const int32 R : Store.FindWeaponState(Donor)->Magazines) { DonorBefore += R; }
				Simulation->RunStepsImmediately(60); // 3 s
				int32 Received = 0, DonorAfter = 0;
				for (const int32 R : Store.FindWeaponState(Empty)->Magazines) { Received += R; }
				for (const int32 R : Store.FindWeaponState(Donor)->Magazines) { DonorAfter += R; }
				TestTrue(FString::Printf(TEXT("Munition weitergegeben (%d Patronen)"), Received), Received > 0);
				TestEqual(TEXT("Spender gibt genau das ab"), DonorBefore - DonorAfter, Received);
				World->GetSubsystem<UMilFormationSubsystem>()->SetDetached({ Empty, Donor }, false);
			}
		}

		// Zug fast ohne Munition (10 %)
		for (const FMilUnitId U : PlatoonUnits)
		{
			FMilUnitWeaponState* Weapon = Store.FindWeaponStateMutable(U);
			for (int32 m = 0; m < Weapon->Magazines.Num(); ++m) { Weapon->Magazines[m] = m == 0 ? 20 : 0; }
		}
		const FMilOrgSupplyStatus Before = Logistics->GetOrgSupplyStatus(Platoon);
		TestTrue(FString::Printf(TEXT("Zug meldet Munitionsbedarf (%.0f %%)"), Before.AmmoFraction * 100.f), Before.bNeedsAmmo);

		// Depot 60 m westlich, Logistiktrupp daneben mit leerem Lkw
		const FVector DepotLocation(-6000.f, -5000.f, 0.f);
		const AMilDepotActor* DepotActor = MilLogisticsTest::SpawnDepot(World, Blue, DepotLocation, { { Rifle, 20000.f } });
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamLogistics.DA_Org_TeamLogistics"));
		if (!TestNotNull(TEXT("Template Logistiktrupp"), Template))
		{
			return true;
		}
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, DepotLocation + FVector(-2500.f, 0.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> TeamUnits;
		Orgs->GetModel().CollectUnitsRecursive(Team, TeamUnits);
		TArray<FMilVehicleId> TeamVehicles;
		Orgs->GetModel().CollectVehiclesRecursive(Team, TeamVehicles);
		TestEqual(TEXT("Logistiktrupp mit 3 Soldaten"), TeamUnits.Num(), 3);
		TestEqual(TEXT("Logistiktrupp mit 2 Fahrzeugen"), TeamVehicles.Num(), 2);
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		FMilVehicleId Truck;
		for (const FMilVehicleId V : TeamVehicles)
		{
			if (VStore.FindDefinition(V)->Cargo.AllowsSupply(Rifle)) { Truck = V; VStore.FindRuntimeMutable(V)->Cargo = FMilInventory(); }
		}
		if (!TestTrue(TEXT("Transport-Lkw im Trupp"), Truck.IsValid()))
		{
			return true;
		}
		FGameplayTagContainer Available;
		Commands->GetAvailableCommands(Blue, TeamUnits, {}, Available);
		TestTrue(TEXT("Versorgen verfuegbar"), Available.HasTagExact(MilSimTags::Command_Resupply));

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Resupply;
		Request.Units = TeamUnits;
		Request.TargetUnit = PlatoonUnits[0];
		TestTrue(TEXT("Versorgen angenommen"), Commands->SubmitRequest(Request).IsAccepted());
		Simulation->RunStepsImmediately(1);
		TestTrue(TEXT("Auftrag laeuft"), Logistics->GetResupplyPhase(Team) != EMilResupplyPhase::None);
		TSet<EMilResupplyPhase> Seen;
		int32 Steps = 0;
		for (; Steps < 8000 && Logistics->GetResupplyPhase(Team) != EMilResupplyPhase::None; ++Steps)
		{
			Seen.Add(Logistics->GetResupplyPhase(Team));
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Auftrag nach %.0f s beendet"), Steps / 20.f));
		FVector PlatoonCenter;
		Store.ComputeCentroid(PlatoonUnits, PlatoonCenter);
		for (const FMilVehicleId V : TeamVehicles)
		{
			AddInfo(FString::Printf(TEXT("%s bei %.0f m vom Zug, Tempo %.0f, Fahrer %d"), *V.ToString(),
				FVector::Dist2D(VStore.FindTransform(V)->Location, PlatoonCenter) / 100.f, VStore.FindMotion(V)->Speed,
				World->GetSubsystem<UMilCrewSubsystem>()->CanDrive(V) ? 1 : 0));
		}
		TestTrue(TEXT("Zum Depot gefahren und geladen"), Seen.Contains(EMilResupplyPhase::ToDepot) && Seen.Contains(EMilResupplyPhase::Loading));
		TestTrue(TEXT("Beim Zug ausgegeben"), Seen.Contains(EMilResupplyPhase::Issuing));
		TestTrue(TEXT("Zurueckgekehrt"), Seen.Contains(EMilResupplyPhase::Return));
		TestEqual(TEXT("Auftrag beendet"), Logistics->GetResupplyPhase(Team), EMilResupplyPhase::None);
		const FMilOrgSupplyStatus After = Logistics->GetOrgSupplyStatus(Platoon);
		TestTrue(FString::Printf(TEXT("Zug versorgt (%.0f %% -> %.0f %%)"), Before.AmmoFraction * 100.f, After.AmmoFraction * 100.f), After.AmmoFraction >= 0.95f);
		TestTrue(TEXT("Depotbestand gesunken"), Logistics->GetDepots()[DepotActor->GetDepotIndex()].Stock.Get(Rifle) < 20000.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// P6-M5: Jeep mit zerstoertem Antrieb - Behelf durch Soldaten bis 25 % (faehrt wieder), Instandsetzungstrupp mit
// Werkstattwagen bis 100 %; Wrack nicht reparierbar
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRepairIntegrationTest, "MilSim.Game.Integration.Repair",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRepairIntegrationTest::RunTest(const FString& Parameters)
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
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilVehicleDefinition* JeepDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Jeep.DA_Vehicle_Jeep"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamMaintenance.DA_Org_TeamMaintenance"));
		if (!TestNotNull(TEXT("Jeep"), JeepDef) || !TestNotNull(TEXT("Template Instandsetzungstrupp"), Template))
		{
			return true;
		}
		const int32 Mobility = JeepDef->FindZone(MilSimTags::VehicleZone_Mobility);
		const float MaxMobility = JeepDef->Zones[Mobility].MaxHealth;
		const FVector Site(-4000.f, 6000.f, 0.f);
		FMilVehicleSpawnParams Params;
		Params.Faction = Blue;
		Params.Location = Site;
		const FMilVehicleId Jeep = Vehicles->CreateVehicle(*JeepDef, Params);
		VStore.FindRuntimeMutable(Jeep)->ZoneHealth[Mobility] = 0.f;
		TestTrue(TEXT("Beschaedigt: reparierbar"), Logistics->IsRepairable(Jeep));

		// Behelf: zwei Schuetzen am Fahrzeug
		TArray<FMilUnitId> Crew;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { if (Identity.Faction == Blue && Crew.Num() < 2) { Crew.Add(Identity.Id); } }
		World->GetSubsystem<UMilFormationSubsystem>()->SetDetached(Crew, true);
		for (int32 k = 0; k < Crew.Num(); ++k)
		{
			Store.FindTransformMutable(Crew[k])->Location = Site + FVector(0.f, 400.f + 150.f * k, 0.f);
			Store.FindPathMutable(Crew[k])->Reset();
		}
		Store.CapturePreviousTransforms();
		FMilCommandRequest Repair;
		Repair.IssuerFaction = Blue;
		Repair.CommandType = MilSimTags::Command_Repair;
		Repair.Units = Crew;
		Repair.TargetVehicle = Jeep;
		TestTrue(TEXT("Instandsetzen angenommen"), Commands->SubmitRequest(Repair).IsAccepted());
		Simulation->RunStepsImmediately(1);
		TestTrue(TEXT("Instandsetzung laeuft"), Logistics->IsRepairing(Jeep));
		Simulation->RunStepsImmediately(1200); // 60 s: 2 Soldaten x 1 HP/s -> 37,5 HP Behelf in ~19 s
		const float AfterBehelf = VStore.FindRuntime(Jeep)->ZoneHealth[Mobility];
		TestEqual(TEXT("Behelf: Antrieb bis 25 %"), AfterBehelf, 0.25f * MaxMobility, 0.5f);
		TestFalse(TEXT("Behelf abgeschlossen"), Logistics->IsRepairing(Jeep));
		TestTrue(TEXT("Jeep wieder fahrbereit (Antrieb > 0)"), AfterBehelf > 0.f);

		// Instandsetzungstrupp mit Werkstattwagen daneben: bis 100 %
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, Site + FVector(600.f, -300.f, 0.f)), 200.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> TeamUnits;
		Orgs->GetModel().CollectUnitsRecursive(Team, TeamUnits);
		TArray<FMilVehicleId> TeamVehicles;
		Orgs->GetModel().CollectVehiclesRecursive(Team, TeamVehicles);
		TestEqual(TEXT("Werkstattwagen im Trupp"), TeamVehicles.Num(), 1);
		const float PartsBefore = TeamVehicles.Num() > 0 ? VStore.FindRuntime(TeamVehicles[0])->Cargo.Get(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.SpareParts"))) : 0.f;
		Repair.Units = TeamUnits;
		TestTrue(TEXT("Instandsetzen durch Trupp angenommen"), Commands->SubmitRequest(Repair).IsAccepted());
		int32 Steps = 0;
		Simulation->RunStepsImmediately(1);
		for (; Steps < 2400 && Logistics->IsRepairing(Jeep); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Instandsetzung nach %.0f s"), Steps / 20.f));
		TestEqual(TEXT("Antrieb voll"), VStore.FindRuntime(Jeep)->ZoneHealth[Mobility], MaxMobility, 0.5f);
		TestFalse(TEXT("Nicht mehr reparierbar (unbeschaedigt)"), Logistics->IsRepairable(Jeep));
		if (TeamVehicles.Num() > 0)
		{
			const float PartsAfter = VStore.FindRuntime(TeamVehicles[0])->Cargo.Get(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.SpareParts")));
			TestTrue(FString::Printf(TEXT("Ersatzteile verbraucht (%.0f -> %.0f)"), PartsBefore, PartsAfter), PartsAfter < PartsBefore);
		}

		// Wrack: nicht reparierbar
		VStore.FindStateMutable(Jeep)->bDestroyed = true;
		VStore.FindRuntimeMutable(Jeep)->ZoneHealth[Mobility] = 0.f;
		TestFalse(TEXT("Wrack nicht reparierbar"), Logistics->IsRepairable(Jeep));
		TestFalse(TEXT("Instandsetzen am Wrack nicht moeglich"), Logistics->StartRepair(TeamUnits, Jeep, Blue));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// P6-M6: Logistik-KI - roter Verband mit Munitionsbedarf wird ohne Spielerbefehl vom roten Logistiktrupp versorgt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAILogisticsIntegrationTest, "MilSim.Game.Integration.AILogistics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAILogisticsIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		FMilOrgId RedOrg;
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs()) { if (Orgs->GetModel().FindOrg(Root)->Faction == Red) { RedOrg = Root; } }
		TArray<FMilUnitId> RedUnits;
		Orgs->GetModel().CollectUnitsRecursive(RedOrg, RedUnits);
		for (const FMilUnitId U : RedUnits)
		{
			FMilUnitWeaponState* Weapon = Store.FindWeaponStateMutable(U);
			for (int32 m = 0; m < Weapon->Magazines.Num(); ++m) { Weapon->Magazines[m] = m == 0 ? 10 : 0; }
		}
		TestTrue(TEXT("Roter Verband meldet Bedarf"), Logistics->GetOrgSupplyStatus(RedOrg).bNeedsAmmo);
		// Roter Logistiktrupp mit voll beladenen Fahrzeugen in der Naehe (Navmesh der Testkarte)
		FVector RedCenter;
		Store.ComputeCentroid(RedUnits, RedCenter);
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamLogistics.DA_Org_TeamLogistics"));
		if (!TestNotNull(TEXT("Template Logistiktrupp"), Template))
		{
			return true;
		}
		const FVector TeamLocation(RedCenter.X - 3000.f, RedCenter.Y + 3000.f, 0.f);
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Red, FTransform(FRotator::ZeroRotator, TeamLocation), 250.f);
		Simulation->RunStepsImmediately(2);
		bool bStarted = false;
		int32 Steps = 0;
		for (; Steps < 6000; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			bStarted |= Logistics->GetResupplyPhase(Team) != EMilResupplyPhase::None;
			if (bStarted && Logistics->GetResupplyPhase(Team) == EMilResupplyPhase::None)
			{
				break;
			}
		}
		AddInfo(FString::Printf(TEXT("Versorgung nach %.0f s beendet"), Steps / 20.f));
		TestTrue(TEXT("KI hat Versorgen befohlen"), bStarted);
		const float After = Logistics->GetOrgSupplyStatus(RedOrg).AmmoFraction;
		TestTrue(FString::Printf(TEXT("Roter Verband versorgt (%.0f %%)"), After * 100.f), After >= 0.9f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// P6-M7: Uebungskarte Logistik - Depots, Trupps, Fahrzeuge vorhanden; blauer Logistiktrupp versorgt den Zug auf Befehl
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLogisticsMapTest, "MilSim.Game.Integration.LogisticsMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilLogisticsMapTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Logistics_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		TestEqual(TEXT("Zwei Depots"), Logistics->GetDepots().Num(), 2);
		FMilOrgId Logistic, Maintenance, Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			const FMilOrgNode* Node = Model.FindOrg(Root);
			if (Node->Faction != Blue) { continue; }
			if (Node->DoctrineRole == FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.Logistics"))) { Logistic = Root; }
			else if (Node->DoctrineRole == FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.Maintenance"))) { Maintenance = Root; }
			else if (Node->Name.Contains(TEXT("Zug"))) { Platoon = Root; }
		}
		if (!TestTrue(TEXT("Blau: Logistiktrupp, Instandsetzungstrupp, Zug"), Logistic.IsValid() && Maintenance.IsValid() && Platoon.IsValid()))
		{
			return true;
		}
		TArray<FMilUnitId> PlatoonUnits, TeamUnits;
		Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
		Model.CollectUnitsRecursive(Logistic, TeamUnits);
		for (const FMilUnitId U : PlatoonUnits)
		{
			FMilUnitWeaponState* Weapon = Store.FindWeaponStateMutable(U);
			for (int32 m = 1; m < Weapon->Magazines.Num(); ++m) { Weapon->Magazines[m] = 0; }
		}
		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Resupply;
		Request.Units = TeamUnits;
		Request.TargetUnit = PlatoonUnits[0];
		TestTrue(TEXT("Versorgen angenommen"), Commands->SubmitRequest(Request).IsAccepted());
		int32 Steps = 0;
		Simulation->RunStepsImmediately(2);
		for (; Steps < 6000 && Logistics->GetResupplyPhase(Logistic) != EMilResupplyPhase::None; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Versorgung nach %.0f s"), Steps / 20.f));
		TestTrue(FString::Printf(TEXT("Zug versorgt (%.0f %%)"), Logistics->GetOrgSupplyStatus(Platoon).AmmoFraction * 100.f),
			Logistics->GetOrgSupplyStatus(Platoon).AmmoFraction >= 0.9f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
