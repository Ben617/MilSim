#include "Misc/AutomationTest.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSaveGame.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel SL (Speichern und Laden), SL-M1: Rundlauf des Kernzustands.
// Gespeichert wird der Zustand der Simulation; nach dem Laden muessen Einheiten, Fahrzeuge und Gliederung
// wieder genau so dastehen - mit denselben IDs, und neue Einheiten duerfen keine davon noch einmal bekommen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSaveLoadCoreTest, "MilSim.Game.Integration.SaveLoadCore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSaveLoadCoreTest::RunTest(const FString& Parameters)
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
		UMilVehicleSubsystem* Vehicles = World ? World->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilSaveSubsystem* Saves = World ? World->GetSubsystem<UMilSaveSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Units || !Vehicles || !Orgs || !Saves || !Simulation || Units->GetStore().Num() == 0)
		{
			return false;
		}
		// Eine motorisierte Gruppe dazu, damit Fahrzeuge und Besatzung im Spielstand stehen
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue,
			FTransform(FRotator::ZeroRotator, FVector(-4000.f, -2000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(5);

		const FMilUnitStore& Store = Units->GetStore();
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		const int32 UnitsBefore = Store.Num();
		const int32 VehiclesBefore = VStore.Num();
		const int32 OrgsBefore = Orgs->GetModel().NumOrgs();
		if (!TestTrue(TEXT("Einheiten und Fahrzeuge vorhanden"), UnitsBefore > 0 && VehiclesBefore > 0 && Squad.IsValid()))
		{
			return true;
		}
		// Merkmale, die der Spielstand zurueckbringen muss
		const FMilUnitId SampleUnit = Store.GetIdentities()[0].Id;
		const FVector SampleLocation = Store.GetTransforms()[0].Location;
		const FMilVehicleId SampleVehicle = VStore.GetIdentities()[0].Id;
		const FVector VehicleLocation = VStore.GetTransforms()[0].Location;
		const float FuelBefore = VStore.GetStates()[0].Fuel;
		// Eine Einheit verwunden, damit der Zustand nicht trivial ist
		Units->ApplyDamage(SampleUnit, 25.f);
		const float HealthBefore = Store.FindHealth(SampleUnit)->Health;

		const FString Slot = TEXT("MilSimTest_SL1");
		if (!TestTrue(TEXT("Spielstand geschrieben"), Saves->SaveToSlot(Slot, TEXT("Testspielstand"))))
		{
			return true;
		}
		TestTrue(TEXT("Spielstand liegt vor"), UMilSaveSubsystem::SlotExists(Slot));

		// Lage veraendern: Einheiten weiter verwunden, Fahrzeug versetzen, eine Einheit toeten
		Units->ApplyDamage(SampleUnit, 40.f);
		Vehicles->GetStoreMutable().GetTransformsMutable()[0].Location += FVector(5000.f, 0.f, 0.f);
		Vehicles->GetStoreMutable().GetStatesMutable()[0].Fuel = 0.f;
		Simulation->RunStepsImmediately(5);
		TestTrue(TEXT("Lage hat sich geaendert"), Store.FindHealth(SampleUnit)->Health < HealthBefore);

		// Laden
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Spielstand geladen (%s)"), *Reason), Saves->LoadFromSlot(Slot, &Reason)))
		{
			UMilSaveSubsystem::DeleteSlot(Slot);
			return true;
		}
		// Vergleich
		const FMilUnitStore& After = Units->GetStore();
		const FMilVehicleStore& VAfter = Vehicles->GetStore();
		AddInfo(FString::Printf(TEXT("Vor dem Speichern: %d Einheiten, %d Fahrzeuge, %d Verbaende; nach dem Laden: %d / %d / %d"),
			UnitsBefore, VehiclesBefore, OrgsBefore, After.Num(), VAfter.Num(), Orgs->GetModel().NumOrgs()));
		TestEqual(TEXT("gleiche Zahl Einheiten"), After.Num(), UnitsBefore);
		TestEqual(TEXT("gleiche Zahl Fahrzeuge"), VAfter.Num(), VehiclesBefore);
		TestEqual(TEXT("gleiche Zahl Verbaende"), Orgs->GetModel().NumOrgs(), OrgsBefore);

		// Dieselben Kennungen, dieselbe Lage, derselbe Zustand
		TestTrue(TEXT("Einheit mit gleicher Kennung da"), After.Contains(SampleUnit));
		if (const FMilUnitHealth* Health = After.FindHealth(SampleUnit))
		{
			AddInfo(FString::Printf(TEXT("Gesundheit vor dem Speichern %.0f, nach dem Laden %.0f"), HealthBefore, Health->Health));
			TestEqual(TEXT("Gesundheit wiederhergestellt"), Health->Health, HealthBefore);
		}
		if (const FMilUnitTransform* Transform = After.FindTransform(SampleUnit))
		{
			TestTrue(TEXT("Einheit steht wieder am selben Ort"), Transform->Location.Equals(SampleLocation, 1.f));
		}
		const int32 VehicleIndex = VAfter.IndexOf(SampleVehicle);
		if (TestTrue(TEXT("Fahrzeug mit gleicher Kennung da"), VehicleIndex != INDEX_NONE))
		{
			TestTrue(TEXT("Fahrzeug steht wieder am selben Ort"),
				VAfter.GetTransforms()[VehicleIndex].Location.Equals(VehicleLocation, 1.f));
			TestEqual(TEXT("Treibstoff wiederhergestellt"), VAfter.GetStates()[VehicleIndex].Fuel, FuelBefore);
			TestNotNull(TEXT("Fahrzeugdefinition wieder da"), VAfter.GetDefinitions()[VehicleIndex]);
			TestTrue(TEXT("Besatzung wieder eingetragen"), VAfter.GetRuntimes()[VehicleIndex].Seats.Num() > 0);
		}
		// Die Gliederung kennt ihre Einheiten noch
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		AddInfo(FString::Printf(TEXT("Gruppe nach dem Laden: %d Einheiten"), SquadUnits.Num()));
		TestTrue(TEXT("Gliederung mit Einheiten"), SquadUnits.Num() > 0);
		for (const FMilUnitId Unit : SquadUnits)
		{
			TestTrue(TEXT("Einheit der Gruppe ist im Speicher"), After.Contains(Unit));
		}

		// Neue Kennungen kollidieren nicht mit geladenen
		const FMilOrgId NewSquad = Orgs->SpawnFromTemplate(*Template, Blue,
			FTransform(FRotator::ZeroRotator, FVector(-4000.f, 3000.f, 0.f)), 250.f);
		TestTrue(TEXT("neue Gruppe erzeugt"), NewSquad.IsValid() && NewSquad != Squad);
		int32 Duplicates = 0;
		TSet<FMilUnitId> Seen;
		for (const FMilUnitIdentity& Identity : After.GetIdentities())
		{
			bool bAlready = false;
			Seen.Add(Identity.Id, &bAlready);
			Duplicates += bAlready ? 1 : 0;
		}
		TestEqual(TEXT("keine doppelten Einheitenkennungen"), Duplicates, 0);

		UMilSaveSubsystem::DeleteSlot(Slot);
		TestFalse(TEXT("Spielstand geloescht"), UMilSaveSubsystem::SlotExists(Slot));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
