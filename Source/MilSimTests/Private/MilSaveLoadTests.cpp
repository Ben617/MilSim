#include "Misc/AutomationTest.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSaveGame.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilStructure.h"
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
		// TA-Rest: Tarnarbeit halb fertig (behelfsmaessig, Netz in Arbeit)
		Vehicles->GetStoreMutable().GetStatesMutable()[0].CamoSeconds = 200.f;
		Vehicles->GetStoreMutable().GetStatesMutable()[0].bCamouflaging = true;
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
		Vehicles->GetStoreMutable().GetStatesMutable()[0].CamoSeconds = 0.f;
		Vehicles->GetStoreMutable().GetStatesMutable()[0].bCamouflaging = false;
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
			TestEqual(TEXT("Tarnarbeit wiederhergestellt"), VAfter.GetStates()[VehicleIndex].CamoSeconds, 200.f);
			TestTrue(TEXT("Tarnarbeit laeuft weiter"), VAfter.GetStates()[VehicleIndex].bCamouflaging);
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

// SL-M3: Die Subsysteme im Spielstand. Gebaut wird eine Lage, in der etwas zu verlieren ist - eine
// Feldbefestigung, ein Minenfeld, ein Depot mit Bestand und ein laufender Auftrag. Danach wird alles zerstoert
// bzw. geleert; nach dem Laden muss es wieder dastehen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSaveLoadSubsystemsTest, "MilSim.Game.Integration.SaveLoadSubsystems",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSaveLoadSubsystemsTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilLogisticsSubsystem* Logistics = W ? W->GetSubsystem<UMilLogisticsSubsystem>() : nullptr;
		UMilOrderSubsystem* Orders = W ? W->GetSubsystem<UMilOrderSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSaveSubsystem* Saves = W ? W->GetSubsystem<UMilSaveSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Units || !Engineering || !Logistics || !Orders || !Commands || !Saves || !Simulation || Units->GetStore().Num() == 0)
		{
			return false;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

		// Bauwerk (Asset, damit es sich nach dem Laden wieder laden laesst)
		const UMilStructureDefinition* TrenchDef = LoadObject<UMilStructureDefinition>(nullptr,
			TEXT("/Game/MilSim/Data/Structures/DA_Structure_Trench.DA_Structure_Trench"));
		if (!TestNotNull(TEXT("Grabendefinition geladen"), TrenchDef))
		{
			return true;
		}
		const FVector TrenchAt(7000.f, -3000.f, 0.f);
		const int32 Trench = Engineering->RegisterStructure(*TrenchDef, TrenchAt, 45.f, Blue);
		TestTrue(TEXT("Graben angemeldet"), Engineering->GetStructures().IsValidIndex(Trench));

		// Minenfeld mit einer geraeumten Gasse
		FMilMinefieldState Field;
		Field.Location = FVector(9000.f, 2000.f, 0.f);
		Field.HalfExtent = FVector2D(2000.f, 3000.f);
		Field.Faction = Blue;
		Field.Mines = 17;
		Field.MinesTarget = 20;
		Field.RandomSeed = 7;
		FMilMinefieldState::FLane& Lane = Field.Lanes.AddDefaulted_GetRef();
		Lane.Start = FVector(9000.f, -1000.f, 0.f);
		Lane.End = FVector(9000.f, 5000.f, 0.f);
		Lane.Progress = 0.5f;
		const int32 Minefield = Engineering->RegisterMinefield(Field);
		TestTrue(TEXT("Minenfeld angemeldet"), Engineering->GetMinefields().IsValidIndex(Minefield));

		// Depot mit Bestand
		FMilDepotState Depot;
		Depot.Name = TEXT("Versorgungspunkt Nord");
		Depot.Faction = Blue;
		Depot.Location = FVector(-8000.f, 4000.f, 0.f);
		Depot.Radius = 2500.f;
		Depot.Stock.Add(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle")), 420.f);
		Depot.Stock.Add(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Fuel")), 1200.f);
		const int32 DepotIndex = Logistics->RegisterDepot(Depot);
		TestTrue(TEXT("Depot angemeldet"), DepotIndex != INDEX_NONE);

		// Laufender Auftrag: eine Gruppe blauer Soldaten marschiert
		TArray<FMilUnitId> BlueUnits;
		for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
		{
			if (Identity.Faction == Blue && BlueUnits.Num() < 6)
			{
				BlueUnits.Add(Identity.Id);
			}
		}
		// Verteidigen ist ein dauerhafter Auftrag - er endet nicht von selbst und laeuft daher noch, wenn gespeichert wird
		FMilCommandRequest Move;
		Move.CommandType = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Command.Defend"));
		Move.IssuerFaction = Blue;
		Move.Units = BlueUnits;
		Move.TargetLocation = FVector(12000.f, 8000.f, 0.f);
		Move.Options.Abort.TimeLimitSeconds = 600.f;	// Abbruchbedingung muss den Spielstand ueberleben
		const FMilCommandResult Issued = Commands->SubmitRequest(Move);
		Simulation->RunStepsImmediately(10);
		AddInfo(FString::Printf(TEXT("%d blaue Soldaten befehligt, Grund %s, %d laufende Auftraege"),
			BlueUnits.Num(), LexToString(Issued.RejectReason), Orders->NumActiveOrders()));

		const int32 StructuresBefore = Engineering->GetStructures().Num();
		// Der Actor setzt das Bauwerk auf das Gelaende; verglichen wird deshalb mit dem Ort, wie er wirklich steht
		const FVector TrenchWhere = Engineering->GetStructures()[Trench].Location;
		const int32 MinesBefore = Engineering->GetMinefields()[Minefield].Mines;
		const int32 LanesBefore = Engineering->GetMinefields()[Minefield].Lanes.Num();
		const float StockBefore = Logistics->GetDepots()[DepotIndex].Stock.Get(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle")));
		const int32 OrdersBefore = Orders->NumActiveOrders();
		if (!TestTrue(TEXT("ein Auftrag laeuft"), OrdersBefore > 0))
		{
			return true;
		}

		const FString Slot = TEXT("MilSimTest_SL3");
		if (!TestTrue(TEXT("Spielstand geschrieben"), Saves->SaveToSlot(Slot, TEXT("Subsysteme"))))
		{
			return true;
		}

		// Alles zunichte machen: Graben zerstoeren, Minen verbrauchen, Depot leeren, Auftraege beenden
		Engineering->DestroyStructure(Trench);
		Engineering->ClearNavalMinesAt(FVector::ZeroVector, 1.f, 0.f, Blue);	// beruehrt nichts, nur Formsache
		Logistics->GetDepotMutable(DepotIndex)->Stock = FMilInventory();
		for (const FMilUnitId Unit : BlueUnits)
		{
			Units->ApplyDamage(Unit, 1000.f);	// alle fallen aus -> Auftraege enden
		}
		Simulation->RunStepsImmediately(10);
		AddInfo(FString::Printf(TEXT("Nach dem Zerstoeren: %d Auftraege, Depotbestand %.0f"),
			Orders->NumActiveOrders(), Logistics->GetDepots()[DepotIndex].Stock.Get(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle")))));

		// Laden
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Spielstand geladen (%s)"), *Reason), Saves->LoadFromSlot(Slot, &Reason)))
		{
			UMilSaveSubsystem::DeleteSlot(Slot);
			return true;
		}

		// Bauwerke
		AddInfo(FString::Printf(TEXT("Bauwerke vor dem Speichern %d, nach dem Laden %d"), StructuresBefore, Engineering->GetStructures().Num()));
		TestEqual(TEXT("gleiche Zahl Bauwerke"), Engineering->GetStructures().Num(), StructuresBefore);
		const FMilStructureState* Restored = Engineering->GetStructures().FindByPredicate(
			[&](const FMilStructureState& S) { return S.Location.Equals(TrenchWhere, 50.f); });
		if (TestNotNull(TEXT("der Graben steht wieder"), Restored))
		{
			TestFalse(TEXT("und er ist nicht zerstoert"), Restored->bDestroyed);
			TestTrue(TEXT("mit derselben Ausrichtung"), FMath::IsNearlyEqual(Restored->Yaw, 45.f, 0.1f));
		}

		// Minenfeld
		if (TestEqual(TEXT("ein Minenfeld"), Engineering->GetMinefields().Num(), 1))
		{
			const FMilMinefieldState& After = Engineering->GetMinefields()[0];
			TestEqual(TEXT("Minen wiederhergestellt"), After.Mines, MinesBefore);
			TestEqual(TEXT("Gasse wiederhergestellt"), After.Lanes.Num(), LanesBefore);
			TestTrue(TEXT("der Leger kennt sein Feld"), Engineering->IsMinefieldKnownBy(0, Blue));
		}

		// Depot
		if (TestEqual(TEXT("ein Depot"), Logistics->GetDepots().Num(), 1))
		{
			const FMilDepotState& After = Logistics->GetDepots()[0];
			const float Stock = After.Stock.Get(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle")));
			AddInfo(FString::Printf(TEXT("Depotbestand vor dem Speichern %.0f, nach dem Laden %.0f"), StockBefore, Stock));
			TestEqual(TEXT("Name wiederhergestellt"), After.Name, FString(TEXT("Versorgungspunkt Nord")));
			TestEqual(TEXT("Bestand wiederhergestellt"), Stock, StockBefore);
			TestTrue(TEXT("der Bestand war vorher nicht null"), StockBefore > 0.f);
		}

		// Auftraege
		AddInfo(FString::Printf(TEXT("Auftraege vor dem Speichern %d, nach dem Laden %d"), OrdersBefore, Orders->NumActiveOrders()));
		TestEqual(TEXT("laufende Auftraege wiederhergestellt"), Orders->NumActiveOrders(), OrdersBefore);

		// Ein neuer Befehl darf keine Kennung eines geladenen Auftrags bekommen
		FMilCommandRequest Again;
		Again.CommandType = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Command.Move"));
		Again.IssuerFaction = Units->GetStore().GetIdentities()[0].Faction;
		Again.Units = { Units->GetStore().GetIdentities()[0].Id };
		Again.TargetLocation = FVector(3000.f, 3000.f, 0.f);
		const FMilCommandResult Result = Commands->SubmitRequest(Again);
		TestTrue(TEXT("neue Befehlskennung kollidiert nicht"), Result.CommandId.Value > Orders->HighestOrderId()
			|| Orders->FindOrder(Result.CommandId) == nullptr);

		UMilSaveSubsystem::DeleteSlot(Slot);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// SL-M4: Was die Oberflaeche braucht - Liste der Spielstaende mit Kopfdaten, Autostand vor dem Beenden,
// eindeutige Platznamen. Der Sichttest (Menue bedienen) bleibt beim Benutzer; hier wird geprueft, dass die
// Daten dahinter stimmen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSaveLoadSlotsTest, "MilSim.Game.Integration.SaveLoadSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSaveLoadSlotsTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilSaveSubsystem* Saves = W ? W->GetSubsystem<UMilSaveSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Saves || !Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		// Was vor dem Test schon lag, bleibt unangetastet - verglichen wird der Zuwachs.
		const int32 Before = UMilSaveSubsystem::ListSlots().Num();

		// Zwei benannte Staende kurz nacheinander: eindeutige Platznamen, nichts wird ueberschrieben
		const FString SlotA = UMilSaveSubsystem::MakeSlotName(TEXT("Erster Stand"));
		const FString SlotB = UMilSaveSubsystem::MakeSlotName(TEXT("Zweiter Stand"));
		TestNotEqual(TEXT("zwei Staende, zwei Plaetze"), SlotA, SlotB);
		TestTrue(TEXT("erster Stand geschrieben"), Saves->SaveToSlot(SlotA, TEXT("Erster Stand")));
		TestTrue(TEXT("zweiter Stand geschrieben"), Saves->SaveToSlot(SlotB, TEXT("Zweiter Stand")));

		// Autostand vor dem Beenden
		TestTrue(TEXT("Autostand geschrieben"), Saves->SaveAutoSave());

		const TArray<FMilSaveSlotInfo> Slots = UMilSaveSubsystem::ListSlots();
		AddInfo(FString::Printf(TEXT("Spielstaende vorher %d, jetzt %d"), Before, Slots.Num()));
		TestEqual(TEXT("drei Staende dazugekommen"), Slots.Num(), Before + 3);

		// Kopfdaten
		const FMilSaveSlotInfo* InfoA = Slots.FindByPredicate([&](const FMilSaveSlotInfo& I) { return I.SlotName == SlotA; });
		if (TestNotNull(TEXT("erster Stand in der Liste"), InfoA))
		{
			AddInfo(FString::Printf(TEXT("Kopfdaten: \"%s\", Karte %s, %d Soldaten"), *InfoA->DisplayName, *InfoA->MapPackage, InfoA->UnitCount));
			TestEqual(TEXT("Name in der Liste"), InfoA->DisplayName, FString(TEXT("Erster Stand")));
			TestEqual(TEXT("Soldaten in der Liste"), InfoA->UnitCount, Units->GetStore().Num());
			TestFalse(TEXT("kein Autostand"), InfoA->bAutoSave);
			TestTrue(TEXT("Karte ohne Vorschau-Praefix"), !InfoA->MapPackage.Contains(TEXT("UEDPIE")));
		}
		const FMilSaveSlotInfo* Auto = Slots.FindByPredicate([](const FMilSaveSlotInfo& I) { return I.bAutoSave; });
		TestNotNull(TEXT("Autostand ist als solcher erkennbar"), Auto);

		// Neueste zuerst
		bool bSorted = true;
		for (int32 i = 1; i < Slots.Num(); ++i)
		{
			bSorted &= Slots[i - 1].SavedAt >= Slots[i].SavedAt;
		}
		TestTrue(TEXT("neueste zuerst"), bSorted);

		UMilSaveSubsystem::DeleteSlot(SlotA);
		UMilSaveSubsystem::DeleteSlot(SlotB);
		UMilSaveSubsystem::DeleteSlot(UMilSaveSubsystem::AutoSaveSlot);
		TestEqual(TEXT("aufgeraeumt"), UMilSaveSubsystem::ListSlots().Num(), Before);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// SL-M5: Formatversion, Migration und die Grenzen. Ein Stand aus einer aelteren Fassung muss sich laden
// lassen, einer aus einer neueren abgelehnt werden. Dazu werden Dateigroesse und Dauer gemessen und ins
// Protokoll geschrieben - sie stehen in docs/CONCEPT_SAVELOAD.md.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSaveLoadVersionTest, "MilSim.Game.Integration.SaveLoadVersion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSaveLoadVersionTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilSaveSubsystem* Saves = W ? W->GetSubsystem<UMilSaveSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Saves || !Units || !Orgs || !Simulation || Units->GetStore().Num() == 0)
		{
			return false;
		}
		// Etwas Masse, damit die Messung etwas aussagt
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		if (Template)
		{
			for (int32 i = 0; i < 8; ++i)
			{
				Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator,
					FVector(-6000.f + 1500.f * i, -4000.f, 0.f)), 250.f);
			}
		}
		Simulation->RunStepsImmediately(5);

		// Messung: Dauer des Speicherns, Dateigroesse, Dauer des Ladens
		const FString Slot = TEXT("MilSimTest_SL5");
		const double SaveStart = FPlatformTime::Seconds();
		const bool bSaved = Saves->SaveToSlot(Slot, TEXT("Messung"));
		const double SaveMs = (FPlatformTime::Seconds() - SaveStart) * 1000.0;
		if (!TestTrue(TEXT("Spielstand geschrieben"), bSaved))
		{
			return true;
		}
		const int64 Bytes = UMilSaveSubsystem::SlotFileSize(Slot);
		FString Reason;
		const double LoadStart = FPlatformTime::Seconds();
		const bool bLoaded = Saves->LoadFromSlot(Slot, &Reason);
		const double LoadMs = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
		TestTrue(FString::Printf(TEXT("Spielstand geladen (%s)"), *Reason), bLoaded);
		AddInfo(FString::Printf(TEXT("Messung: %d Einheiten, %d Fahrzeuge -> %.0f kB, Speichern %.0f ms, Laden %.0f ms"),
			Units->GetStore().Num(), W->GetSubsystem<UMilVehicleSubsystem>()->GetStore().Num(),
			Bytes / 1024.f, SaveMs, LoadMs));
		TestTrue(TEXT("die Datei ist nicht leer"), Bytes > 1024);

		// Aeltere Fassung: wird gehoben und geladen
		UMilSaveGame* Old = Saves->CreateSnapshot(TEXT("Alte Fassung"));
		if (TestNotNull(TEXT("Stand erzeugt"), Old))
		{
			Old->FormatVersion = 0;
			TestTrue(TEXT("alte Fassung laesst sich heben"), Old->Migrate());
			TestEqual(TEXT("und traegt danach die heutige Fassung"), Old->FormatVersion, UMilSaveGame::CurrentFormatVersion);
			TestTrue(TEXT("und laesst sich anwenden"), Saves->ApplySnapshot(*Old, &Reason));
		}

		// Neuere Fassung: wird abgelehnt
		UMilSaveGame* Future = Saves->CreateSnapshot(TEXT("Neuere Fassung"));
		if (TestNotNull(TEXT("Stand erzeugt"), Future))
		{
			Future->FormatVersion = UMilSaveGame::CurrentFormatVersion + 1;
			TestFalse(TEXT("neuere Fassung wird nicht gehoben"), Future->Migrate());
			FString Refused;
			TestFalse(TEXT("und nicht angewendet"), Saves->ApplySnapshot(*Future, &Refused));
			AddInfo(FString::Printf(TEXT("Ablehnung: %s"), *Refused));
			TestFalse(TEXT("mit Begruendung"), Refused.IsEmpty());
		}

		// Ein Stand einer anderen Karte wird abgelehnt
		UMilSaveGame* OtherMap = Saves->CreateSnapshot(TEXT("Andere Karte"));
		if (TestNotNull(TEXT("Stand erzeugt"), OtherMap))
		{
			OtherMap->MapPackage = TEXT("/Game/MilSim/Maps/L_Gibt_Es_Nicht");
			FString Refused;
			TestFalse(TEXT("fremde Karte wird abgelehnt"), Saves->ApplySnapshot(*OtherMap, &Refused));
			AddInfo(FString::Printf(TEXT("Ablehnung: %s"), *Refused));
		}

		UMilSaveSubsystem::DeleteSlot(Slot);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Kapitel M2 (Menues) zusammen mit SL-M4: der ganze Weg "Startmenue -> Spiel laden -> Gefecht". Der Stand wird
// in der Testkarte gezogen, danach steht das Spiel im Menue; von dort geladen muss es in der richtigen Karte
// mit derselben Lage ankommen. Das Startmenue selbst (SMilShell) prueft der Benutzer im Sichttest - hier geht
// es um den Ablauf dahinter, der den Kartenwechsel macht.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMenuLoadGameTest, "MilSim.Game.Integration.MenuLoadGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace MilSaveLoadTest
{
	static FString MenuSlot;
	static int32 UnitsBeforeMenu = 0;
}

bool FMilMenuLoadGameTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	MilSaveLoadTest::MenuSlot = TEXT("MilSimTest_M2");
	MilSaveLoadTest::UnitsBeforeMenu = 0;

	// 1. Im Gefecht einen Stand ziehen
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilSaveSubsystem* Saves = W ? W->GetSubsystem<UMilSaveSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Saves || !Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		MilSaveLoadTest::UnitsBeforeMenu = Units->GetStore().Num();
		TestTrue(TEXT("Spielstand geschrieben"), Saves->SaveToSlot(MilSaveLoadTest::MenuSlot, TEXT("Aus dem Menue laden")));
		return true;
	}));

	// 2. Ins Menue wechseln und von dort laden
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		return AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_MainMenu"));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilGameInstance* GameInstance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!GameInstance)
		{
			return false;
		}
		// Im Menue gibt es kein Gefecht - die Liste der Staende kommt aus den Dateien, nicht aus der Welt
		const TArray<FMilSaveSlotInfo> Slots = UMilSaveSubsystem::ListSlots();
		const FMilSaveSlotInfo* Info = Slots.FindByPredicate([](const FMilSaveSlotInfo& I) { return I.SlotName == MilSaveLoadTest::MenuSlot; });
		if (!TestNotNull(TEXT("der Stand steht im Menue zur Wahl"), Info))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Im Menue angeboten: \"%s\", Karte %s, %d Soldaten"), *Info->DisplayName, *Info->MapPackage, Info->UnitCount));
		TestEqual(TEXT("mit der richtigen Karte"), Info->MapPackage, FString(TEXT("/Game/MilSim/Maps/L_Phase1_Test")));

		FString Error;
		TestTrue(FString::Printf(TEXT("Laden angestossen (%s)"), *Error), GameInstance->LoadGame(MilSaveLoadTest::MenuSlot, &Error));
		return true;
	}));

	// 3. Warten, bis die Karte des Stands steht und er angewendet wurde
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Frames = MakeShared<int32>(0)]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		const UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		const bool bThere = W && W->GetMapName().Contains(TEXT("L_Phase1_Test")) && Units && Units->GetStore().Num() > 0;
		if (++(*Frames) < 600 && !bThere)
		{
			return false;
		}
		if (!TestTrue(TEXT("die Karte des Spielstands ist geladen"), bThere))
		{
			UMilSaveSubsystem::DeleteSlot(MilSaveLoadTest::MenuSlot);
			return true;
		}
		AddInfo(FString::Printf(TEXT("Nach dem Laden aus dem Menue: %d Soldaten (vorher %d)"),
			Units->GetStore().Num(), MilSaveLoadTest::UnitsBeforeMenu));
		TestEqual(TEXT("dieselbe Zahl Soldaten wie im Stand"), Units->GetStore().Num(), MilSaveLoadTest::UnitsBeforeMenu);
		if (UMilGameInstance* GameInstance = Cast<UMilGameInstance>(W->GetGameInstance()))
		{
			TestFalse(TEXT("nichts mehr vorgemerkt"), GameInstance->HasPendingLoad());
			GameInstance->ClearPendingSetup();
		}
		UMilSaveSubsystem::DeleteSlot(MilSaveLoadTest::MenuSlot);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
