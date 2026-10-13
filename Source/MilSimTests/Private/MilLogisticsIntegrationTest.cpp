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

#endif
