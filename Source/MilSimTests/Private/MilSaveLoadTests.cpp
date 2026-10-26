#include "Misc/AutomationTest.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSaveGame.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"
#include "MilWorldSubsystem.h"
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

// SL-M2: Welt und Szenario im Spielstand. Die Welt wird zur Laufzeit erzeugt und danach bearbeitet (wie im
// Karteneditor) - aus dem Startwert allein waere sie nicht mehr zurueckzuholen, also muss sie im Spielstand
// stehen. Geprueft wird, dass nach dem Laden dieselbe Karte dasteht und der Szenariostand stimmt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSaveLoadWorldTest, "MilSim.Game.Integration.SaveLoadWorld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSaveLoadWorldTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilSaveSubsystem* Saves = W ? W->GetSubsystem<UMilSaveSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !WorldSystem || !Saves || !Simulation || !Instance)
		{
			return false;
		}
		// Welt erzeugen und bearbeiten, wie es der Karteneditor tut
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(Settings->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 4242;
		Setup.World.SizeMetersX = 1500.f;
		Setup.World.SizeMetersY = 1500.f;
		Setup.Options.bPlacementPhase = false;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad");
		Setup.Sides[0].Forces = { Force };
		Setup.Sides[1].Forces = { Force };

		UMilWorldDescription* Edited = NewObject<UMilWorldDescription>(Instance);
		UMilWorldGenerator::GenerateWorld(Edited, MilSim::Scenario::MakeGenParams(Setup.World));
		Edited->AddRoad({ FVector2D(-70000.f, 30000.f), FVector2D(70000.f, 30000.f) }, 1, 700.f, true);
		Edited->AddHill(FVector2D(20000.f, -20000.f), 15000.f, 4000.f);	// Aenderung, die kein Startwert hergibt
		Instance->SetEditedWorld(Edited);

		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error)))
		{
			Instance->SetEditedWorld(nullptr);
			return true;
		}
		Simulation->RunStepsImmediately(20);

		// Merkmale der Welt und des Szenarios vor dem Speichern
		const int32 RoadsBefore = WorldSystem->GetDescription()->Roads.Num();
		const int32 StructuresBefore = WorldSystem->GetDescription()->Structures.Num();
		const FVector Probes[] = { FVector(20000.f, -20000.f, 0.f), FVector(0.f, 0.f, 0.f), FVector(-40000.f, 25000.f, 0.f),
			FVector(60000.f, 60000.f, 0.f), FVector(-60000.f, -60000.f, 0.f) };
		TArray<float> HeightsBefore;
		for (const FVector& Probe : Probes)
		{
			HeightsBefore.Add(WorldSystem->GetHeightAt(Probe));
		}
		// Verstrichene Zeit setzen: RunStepsImmediately treibt den Tick des Szenarios nicht, sonst stuende hier 0
		// und die Pruefung nach dem Laden waere nichtssagend.
		{
			FMilSavedScenario Pre;
			Scenario->CaptureState(Pre);
			Pre.Elapsed = 137.5f;
			Scenario->RestoreState(Pre);
		}
		const float ElapsedBefore = Scenario->GetElapsedSeconds();
		const int32 StrengthBefore = Scenario->GetInitialStrength(0);
		const int32 ZonesBefore = Scenario->GetZones().Num();
		const int64 StepsBefore = Simulation->GetSimulatedSteps();

		// Speichern am Taktende: vormerken, einen Schritt laufen lassen, danach muss der Stand liegen
		const FString Slot = TEXT("MilSimTest_SL2");
		Saves->RequestSave(Slot, TEXT("Welt und Szenario"));
		TestTrue(TEXT("Speichern ist vorgemerkt"), Saves->HasPendingSave());
		Simulation->RunStepsImmediately(1);
		TestFalse(TEXT("nach dem Schritt ist nichts mehr vorgemerkt"), Saves->HasPendingSave());
		if (!TestTrue(TEXT("Spielstand liegt vor"), UMilSaveSubsystem::SlotExists(Slot)))
		{
			Instance->SetEditedWorld(nullptr);
			return true;
		}

		// Welt verwerfen und eine andere bauen - so, wie es nach einem Neustart waere
		UMilWorldDescription* Other = NewObject<UMilWorldDescription>(Instance);
		FMilWorldGenSetup OtherSetup = Setup.World;
		OtherSetup.Seed = 99;
		UMilWorldGenerator::GenerateWorld(Other, MilSim::Scenario::MakeGenParams(OtherSetup));
		WorldSystem->Build(Other);
		TestNotEqual(TEXT("die Welt ist jetzt eine andere"), WorldSystem->GetHeightAt(Probes[0]), HeightsBefore[0]);
		// Auch den Szenariostand verfaelschen, sonst prueft der Vergleich nach dem Laden nichts
		{
			FMilSavedScenario Wrong;
			Wrong.bBuilt = true;
			Wrong.Elapsed = 999.f;
			Wrong.InitialStrengthBlue = 1;
			Scenario->RestoreState(Wrong);
		}
		TestEqual(TEXT("Raeume sind weg"), Scenario->GetZones().Num(), 0);

		// Laden
		FString Reason;
		const bool bLoaded = Saves->LoadFromSlot(Slot, &Reason);
		if (!TestTrue(FString::Printf(TEXT("Spielstand geladen (%s)"), *Reason), bLoaded))
		{
			UMilSaveSubsystem::DeleteSlot(Slot);
			Instance->SetEditedWorld(nullptr);
			return true;
		}

		// Dieselbe Karte
		const UMilWorldDescription* After = WorldSystem->GetDescription();
		if (TestNotNull(TEXT("Welt nach dem Laden vorhanden"), After))
		{
			AddInfo(FString::Printf(TEXT("Welt vor dem Speichern: %d Strassen, %d Bauwerke; nach dem Laden: %d / %d"),
				RoadsBefore, StructuresBefore, After->Roads.Num(), After->Structures.Num()));
			TestEqual(TEXT("gleiche Zahl Strassen"), After->Roads.Num(), RoadsBefore);
			TestEqual(TEXT("gleiche Zahl Bauwerke"), After->Structures.Num(), StructuresBefore);
			for (int32 i = 0; i < UE_ARRAY_COUNT(Probes); ++i)
			{
				TestTrue(FString::Printf(TEXT("gleiche Hoehe an Probe %d (%.0f statt %.0f)"), i,
					WorldSystem->GetHeightAt(Probes[i]), HeightsBefore[i]),
					FMath::IsNearlyEqual(WorldSystem->GetHeightAt(Probes[i]), HeightsBefore[i], 1.f));
			}
			TestEqual(TEXT("Strassen wieder gebaut"), WorldSystem->NumBuiltRoads(), RoadsBefore);
		}

		// Szenariostand
		AddInfo(FString::Printf(TEXT("Szenario vor dem Speichern: %.1f s, Anfangsstaerke Blau %d, %d Raeume; nach dem Laden: %.1f s / %d / %d"),
			ElapsedBefore, StrengthBefore, ZonesBefore, Scenario->GetElapsedSeconds(), Scenario->GetInitialStrength(0), Scenario->GetZones().Num()));
		TestEqual(TEXT("Anfangsstaerke wiederhergestellt"), Scenario->GetInitialStrength(0), StrengthBefore);
		TestEqual(TEXT("Aufstellungsraeume wiederhergestellt"), Scenario->GetZones().Num(), ZonesBefore);
		TestTrue(TEXT("verstrichene Zeit wiederhergestellt"), FMath::IsNearlyEqual(Scenario->GetElapsedSeconds(), ElapsedBefore, 0.2f));
		TestTrue(TEXT("die Zeit war nicht von vornherein gleich"), ElapsedBefore > 100.f);
		TestTrue(TEXT("Aufstellung wieder da"), Scenario->GetSetup().bGenerateWorld && Scenario->GetSetup().World.Seed == 4242);
		TestTrue(TEXT("Schrittzaehler fortgesetzt"), Simulation->GetSimulatedSteps() >= StepsBefore);

		UMilSaveSubsystem::DeleteSlot(Slot);
		Instance->SetEditedWorld(nullptr);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
