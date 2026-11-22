#include "Misc/AutomationTest.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilWorldDescription.h"
#include "MilEngineeringSubsystem.h"
#include "MilWeaponDefinition.h"
#include "MilSeaSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilVehicleStore.h"
#include "MilVehicleSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilWorldGenerator.h"
#include "UObject/Package.h"
#include "UObject/GCObjectScopeGuard.h"
#include "MilCrewSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilWorldSubsystem.h"

// Kapitel B (Seestreitkraefte), B-M1: Kuestenkarte und Wassertiefe.
// Rein rechnend: Der Generator legt Meer, Strand und Meeresspiegel an; die Weltbeschreibung beantwortet die
// Wassertiefe aus dem Relief (Entscheidung CONCEPT_SEA.md Paragraph 10 Nr. 1 - keine zweite Datenschicht).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaCoastTest, "MilSim.Core.Sea.Coast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaCoastTest::RunTest(const FString& Parameters)
{
	UMilWorldDescription* World = NewObject<UMilWorldDescription>(GetTransientPackage());
	FGCObjectScopeGuard Keep(World);

	FMilWorldGenParams Params;
	Params.Seed = 20261025;
	Params.SizeMetersX = 4000.f;
	Params.SizeMetersY = 3000.f;
	Params.CellSizeMeters = 8.f;
	Params.SurfaceCellSizeMeters = 16.f;
	Params.TerrainKind = EMilTerrainKind::Hills;
	Params.SettlementsPerSqKm = 0.f;		// nur Gelaende pruefen
	Params.ForestFraction = 0.f;
	Params.SeaFraction = 0.3f;				// das westliche Drittel ist Meer
	Params.SeaDepthMeters = 30.f;
	Params.BeachWidthMeters = 40.f;

	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateWorld(World, Params);
	AddInfo(FString::Printf(TEXT("Kueste: %d Meereszellen, %d Strandzellen, Meeresspiegel %.0f cm, Hoehe %.0f..%.0f m, %.0f ms"),
		Report.SeaCells, Report.BeachCells, Report.SeaLevelCm, Report.MinHeightMeters, Report.MaxHeightMeters, Report.Seconds * 1000.f));

	TestTrue(TEXT("Meer erzeugt"), Report.SeaCells > 0);
	TestTrue(TEXT("Strand erzeugt"), Report.BeachCells > 0);
	TestTrue(TEXT("Karte hat einen Meeresspiegel"), World->HasSea());
	TestTrue(TEXT("Meeresboden liegt unter dem Spiegel"), Report.MinHeightMeters < 0.f);

	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"));
	static const FGameplayTag Beach = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Beach"));
	const FVector2D Origin = World->OriginCm();
	const FVector2D Size = World->HeightField.SizeCm();

	// Weit draussen im Westen: Wasser und tief; weit im Osten: Land und keine Tiefe
	const FVector FarSea(Origin.X + Size.X * 0.05, Origin.Y + Size.Y * 0.5, 0.f);
	const FVector Inland(Origin.X + Size.X * 0.9, Origin.Y + Size.Y * 0.5, 0.f);
	AddInfo(FString::Printf(TEXT("Tiefe weit draussen %.0f cm, an Land %.0f cm"), World->WaterDepthAt(FarSea), World->WaterDepthAt(Inland)));
	TestTrue(TEXT("weit draussen ist Wasser"), World->SurfaceAt(FarSea) == Water);
	TestTrue(TEXT("weit draussen ist es tief"), World->WaterDepthAt(FarSea) > 1000.f);
	TestTrue(TEXT("im Osten ist Land"), World->SurfaceAt(Inland) != Water);
	TestEqual(TEXT("an Land keine Wassertiefe"), World->WaterDepthAt(Inland), 0.f);

	// Die Tiefe nimmt vom Ufer nach draussen zu; ein Strandstreifen liegt dazwischen
	float LastDepth = -1.f;
	bool bIncreasing = true, bBeachFound = false;
	for (int32 Step = 1; Step <= 10; ++Step)
	{
		const FVector At(Origin.X + Size.X * (0.3f - 0.028f * Step), Origin.Y + Size.Y * 0.5, 0.f);
		const float Depth = World->WaterDepthAt(At);
		bIncreasing = bIncreasing && Depth >= LastDepth - 50.f;	// grobe Monotonie (Kuestenlinie ist gewellt)
		LastDepth = Depth;
	}
	// Die Kuestenlinie ist gewellt: ueber mehrere Zeilen und einen breiten Streifen suchen
	for (int32 Row = 1; Row < 10 && !bBeachFound; ++Row)
	{
		for (int32 Step = 0; Step <= 60 && !bBeachFound; ++Step)
		{
			const FVector At(Origin.X + Size.X * (0.15f + 0.005f * Step), Origin.Y + Size.Y * (0.1f * Row), 0.f);
			bBeachFound = World->SurfaceAt(At) == Beach;
		}
	}
	TestTrue(TEXT("Tiefe nimmt nach draussen zu"), bIncreasing);
	TestTrue(TEXT("Strandstreifen an der Kuestenlinie"), bBeachFound);

	// Tiefgang: ein flaches Boot kommt naeher ans Ufer als ein tiefgehendes Schiff
	int32 ShallowCells = 0, DeepCells = 0;
	for (int32 Step = 0; Step < 40; ++Step)
	{
		const FVector At(Origin.X + Size.X * (0.3f - 0.007f * Step), Origin.Y + Size.Y * 0.4, 0.f);
		const float Depth = World->WaterDepthAt(At);
		ShallowCells += Depth >= 40.f ? 1 : 0;		// Schlauchboot
		DeepCells += Depth >= 300.f ? 1 : 0;		// Korvette
	}
	AddInfo(FString::Printf(TEXT("Fahrwasser: %d Zellen ab 0,4 m, %d Zellen ab 3 m"), ShallowCells, DeepCells));
	TestTrue(TEXT("flaches Boot kommt weiter ans Ufer als ein tiefgehendes Schiff"), ShallowCells > DeepCells);

	// Binnenkarte ohne Meer: kein Meeresspiegel, aber Fluesse haben trotzdem eine Tiefe
	UMilWorldDescription* Inland2 = NewObject<UMilWorldDescription>(GetTransientPackage());
	FGCObjectScopeGuard KeepInland(Inland2);
	FMilWorldGenParams InlandParams = Params;
	InlandParams.SeaFraction = 0.f;
	const FMilWorldGenReport InlandReport = UMilWorldGenerator::GenerateWorld(Inland2, InlandParams);
	TestFalse(TEXT("Binnenkarte ohne Meeresspiegel"), Inland2->HasSea());
	TestEqual(TEXT("Binnenkarte ohne Meereszellen"), InlandReport.SeaCells, 0);
	if (InlandReport.RiverCells > 0)
	{
		// Eine Flusszelle suchen und ihre Tiefe pruefen
		float RiverDepth = 0.f;
		for (int32 Y = 1; Y < Inland2->SurfaceMap.CountY && RiverDepth <= 0.f; Y += 3)
		{
			for (int32 X = 1; X < Inland2->SurfaceMap.CountX && RiverDepth <= 0.f; X += 3)
			{
				const FVector At(Inland2->OriginCm().X + (X + 0.5f) * Inland2->SurfaceMap.CellSize,
					Inland2->OriginCm().Y + (Y + 0.5f) * Inland2->SurfaceMap.CellSize, 0.f);
				if (Inland2->SurfaceAt(At) == Water)
				{
					RiverDepth = Inland2->WaterDepthAt(At);
				}
			}
		}
		AddInfo(FString::Printf(TEXT("Flusstiefe auf der Binnenkarte: %.0f cm"), RiverDepth));
		TestTrue(TEXT("Fluss hat eine Tiefe"), RiverDepth > 0.f);
	}
	return true;
}

// B-M1: Seegang - drei Stufen, kleine Boote staerker betroffen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaStateTest, "MilSim.Core.Sea.SeaState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaStateTest::RunTest(const FString& Parameters)
{
	UMilScenarioSubsystem* Scenario = NewObject<UMilScenarioSubsystem>(GetTransientPackage());
	FGCObjectScopeGuard Keep(Scenario);
	// Ohne Welt laesst sich nur der reine Faktor pruefen; dafuer wird die Aufstellung nicht gebraucht.
	auto Factors = [Scenario](EMilSeaState State)
	{
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT(""));
		Setup.Options.SeaState = State;
		Scenario->SetSetupForTest(Setup);
		return TPair<float, float>(Scenario->SeaStateSpeedFactor(2.f), Scenario->SeaStateSpeedFactor(600.f));
	};
	const TPair<float, float> Calm = Factors(EMilSeaState::Calm);
	const TPair<float, float> Moderate = Factors(EMilSeaState::Moderate);
	const TPair<float, float> Rough = Factors(EMilSeaState::Rough);
	AddInfo(FString::Printf(TEXT("Seegang: ruhig %.2f/%.2f, mittel %.2f/%.2f, rau %.2f/%.2f (Schlauchboot/Korvette)"),
		Calm.Key, Calm.Value, Moderate.Key, Moderate.Value, Rough.Key, Rough.Value));
	TestEqual(TEXT("ruhig bremst nicht"), Calm.Key, 1.f);
	TestEqual(TEXT("ruhig bremst auch grosse Schiffe nicht"), Calm.Value, 1.f);
	TestTrue(TEXT("mittel bremst"), Moderate.Value < 1.f);
	TestTrue(TEXT("rau bremst staerker als mittel"), Rough.Value < Moderate.Value);
	TestTrue(TEXT("kleines Boot ist staerker betroffen als ein grosses Schiff"), Rough.Key < Rough.Value);
	return true;
}


// B-M2: Kleinfahrzeuge - Schlauchboot und Sturmboot, Tiefgang und Plaetze
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaSmallCraftTest, "MilSim.Core.Sea.SmallCraft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaSmallCraftTest::RunTest(const FString& Parameters)
{
	auto Load = [](const TCHAR* Name)
	{
		return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
	};
	const UMilVehicleDefinition* Inflatable = Load(TEXT("DA_Vehicle_Inflatable"));
	const UMilVehicleDefinition* Assault = Load(TEXT("DA_Vehicle_AssaultBoat"));
	const UMilVehicleDefinition* Patrol = Load(TEXT("DA_Vehicle_PatrolBoat"));
	if (!TestTrue(TEXT("Kleinfahrzeuge geladen"), Inflatable && Assault && Patrol))
	{
		return false;
	}
	for (const UMilVehicleDefinition* Boat : { Inflatable, Assault })
	{
		TestTrue(TEXT("ist ein Wasserfahrzeug"), Boat->Category == EMilVehicleCategory::Water);
		TestTrue(TEXT("hat einen Tiefgang"), Boat->Movement.DraftCm > 0.f);
		TestTrue(TEXT("hat Plaetze"), Boat->Seats.Num() >= 7);
	}
	AddInfo(FString::Printf(TEXT("Tiefgang: Schlauchboot %.0f cm (%d Plaetze), Sturmboot %.0f cm (%d Plaetze)"),
		Inflatable->Movement.DraftCm, Inflatable->Seats.Num(), Assault->Movement.DraftCm, Assault->Seats.Num()));
	TestTrue(TEXT("Schlauchboot geht flacher als das Sturmboot"), Inflatable->Movement.DraftCm < Assault->Movement.DraftCm);
	TestTrue(TEXT("Sturmboot ist schneller als das Schlauchboot"), Assault->Movement.MaxSpeed > Inflatable->Movement.MaxSpeed);
	TestTrue(TEXT("Sturmboot nimmt mehr Soldaten mit"), Assault->Seats.Num() > Inflatable->Seats.Num());
	// Der Wendekreis waechst mit der Groesse
	TestTrue(TEXT("groesseres Boot wendet weiter"), Assault->Movement.TurnRadius > Inflatable->Movement.TurnRadius);
	return true;
}


// B-M3: Amphibische Landung - Landungsboot mit Fahrzeugdeck, Schwimmpanzer
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaAmphibiousTest, "MilSim.Core.Sea.Amphibious",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaAmphibiousTest::RunTest(const FString& Parameters)
{
	auto Load = [](const TCHAR* Name)
	{
		return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
	};
	const UMilVehicleDefinition* Craft = Load(TEXT("DA_Vehicle_LandingCraft"));
	const UMilVehicleDefinition* Amphibious = Load(TEXT("DA_Vehicle_AmphibiousAPC"));
	const UMilVehicleDefinition* Tank = Load(TEXT("DA_Vehicle_Tank"));
	if (!TestTrue(TEXT("Landungsboot und Schwimmpanzer geladen"), Craft && Amphibious))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Landungsboot: %d Fahrzeugplatz, bis %.0f t, Tiefgang %.0f cm, %d Sitze"),
		Craft->Cargo.VehicleBays, Craft->Cargo.MaxVehicleWeightTons, Craft->Movement.DraftCm, Craft->Seats.Num()));
	TestTrue(TEXT("Landungsboot hat ein Fahrzeugdeck"), Craft->Cargo.VehicleBays > 0);
	TestTrue(TEXT("Landungsboot hat eine Gewichtsgrenze"), Craft->Cargo.MaxVehicleWeightTons > 0.f);
	TestTrue(TEXT("Landungsboot geht tiefer als ein Sturmboot"), Craft->Movement.DraftCm > 60.f);
	TestTrue(TEXT("Landungsboot nimmt eine Gruppe mit"), Craft->Seats.Num() >= 10);

	TestTrue(TEXT("Schwimmpanzer ist amphibisch"), Amphibious->Movement.bAmphibious);
	TestTrue(TEXT("Schwimmpanzer ist ein Landfahrzeug"), Amphibious->Category == EMilVehicleCategory::Land);
	TestTrue(TEXT("im Wasser langsamer"), Amphibious->Movement.AmphibiousSpeedFactor < 1.f);
	TestTrue(TEXT("Schwimmpanzer passt auf das Landungsboot"),
		Amphibious->WeightTons <= Craft->Cargo.MaxVehicleWeightTons);
	if (Tank)
	{
		AddInfo(FString::Printf(TEXT("Kampfpanzer %.0f t gegen Grenze %.0f t"), Tank->WeightTons, Craft->Cargo.MaxVehicleWeightTons));
		TestTrue(TEXT("Kampfpanzer ist zu schwer fuer das Landungsboot"), Tank->WeightTons > Craft->Cargo.MaxVehicleWeightTons);
		TestFalse(TEXT("Kampfpanzer schwimmt nicht"), Tank->Movement.bAmphibious);
	}
	return true;
}


// B-M4: Schiffsschaden - Wassereinbruch, Leckabwehr, Sinken, Schiffbruechige
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaDamageTest, "MilSim.Core.Sea.ShipDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaDamageTest::RunTest(const FString& Parameters)
{
	const UMilVehicleDefinition* Corvette = LoadObject<UMilVehicleDefinition>(nullptr,
		TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Corvette.DA_Vehicle_Corvette"));
	if (!TestNotNull(TEXT("Korvette geladen"), Corvette))
	{
		return false;
	}
	static const FGameplayTag Hull = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleZone.Hull"));
	const int32 HullZone = Corvette->FindZone(Hull);
	AddInfo(FString::Printf(TEXT("Korvette: %d Zonen, Rumpf %d mit %.0f LP, Tiefgang %.0f cm, Wendekreis %.0f m"),
		Corvette->Zones.Num(), HullZone, HullZone != INDEX_NONE ? Corvette->Zones[HullZone].MaxHealth : 0.f,
		Corvette->Movement.DraftCm, Corvette->Movement.TurnRadius / 100.f));
	TestTrue(TEXT("Korvette hat eine Rumpfzone"), HullZone != INDEX_NONE);
	TestTrue(TEXT("Rumpf haelt mehr aus als der Antrieb"),
		Corvette->Zones[HullZone].MaxHealth > Corvette->Zones[Corvette->FindZone(
			FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleZone.Mobility")))].MaxHealth);
	TestTrue(TEXT("Korvette braucht Fahrwasser"), Corvette->Movement.DraftCm >= 200.f);
	TestTrue(TEXT("Korvette wendet weit"), Corvette->Movement.TurnRadius > 10000.f);

	// Rechenprobe der Grenzwerte: ohne Leckabwehr sinkt ein Schiff mit offenem Rumpf, mit voller Besatzung nicht
	const float LeakFull = UMilSeaSubsystem::FloodPerSecond;			// Rumpf ganz zerschossen
	const float Control = UMilSeaSubsystem::ControlPerSecond;			// volle Besatzung
	AddInfo(FString::Printf(TEXT("Wassereinbruch %.4f/s gegen Leckabwehr %.4f/s"), LeakFull, Control));
	TestTrue(TEXT("volles Leck ist staerker als die Leckabwehr"), LeakFull > Control);
	TestTrue(TEXT("ein halbes Leck haelt die Besatzung"), LeakFull * 0.5f < Control);
	TestTrue(TEXT("Sinken dauert eine Weile"), UMilSeaSubsystem::SinkSeconds >= 30.f);
	TestTrue(TEXT("Schiffbruechige halten sich einige Minuten"), UMilSeaSubsystem::SwimSeconds >= 120.f);
	return true;
}


// B-M4 (im Spiel): Eine Korvette mit zerschossenem Rumpf nimmt Wasser, sinkt und hinterlaesst Schiffbruechige;
// ein unbeschaedigtes Schiff bleibt oben.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaSinkingTest, "MilSim.Game.Integration.SeaSinking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaSinkingTest::RunTest(const FString& Parameters)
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
		UMilVehicleSubsystem* Vehicles = World ? World->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
		UMilSeaSubsystem* Sea = World ? World->GetSubsystem<UMilSeaSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Vehicles || !Sea || !Simulation)
		{
			return false;
		}
		const UMilVehicleDefinition* Corvette = LoadObject<UMilVehicleDefinition>(nullptr,
			TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Corvette.DA_Vehicle_Corvette"));
		if (!TestNotNull(TEXT("Korvette geladen"), Corvette))
		{
			return true;
		}
		FMilVehicleSpawnParams Params;
		Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		Params.Location = FVector(-8000.f, 0.f, 0.f);
		const FMilVehicleId Damaged = Vehicles->CreateVehicle(*Corvette, Params);
		Params.Location = FVector(-8000.f, 3000.f, 0.f);
		const FMilVehicleId Intact = Vehicles->CreateVehicle(*Corvette, Params);
		if (!TestTrue(TEXT("zwei Korvetten erzeugt"), Damaged.IsValid() && Intact.IsValid()))
		{
			return true;
		}
		// Rumpf der ersten Korvette zerschiessen
		FMilVehicleStore& Store = Vehicles->GetStoreMutable();
		static const FGameplayTag Hull = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleZone.Hull"));
		const int32 HullZone = Corvette->FindZone(Hull);
		Store.FindRuntimeMutable(Damaged)->ZoneHealth[HullZone] = 0.f;

		Simulation->RunStepsImmediately(20);	// eine Sekunde: Schiffe sind angemeldet
		const FMilShipState* State = Sea->FindShip(Damaged);
		if (!TestNotNull(TEXT("Schiff gefuehrt"), State))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Besatzung der Korvette: %d"), State->CrewTotal));
		TestTrue(TEXT("Besatzung zahlenmaessig gefuehrt"), State->CrewTotal > 0);

		// Sechs Minuten laufen lassen: Das Leck ist groesser als die Leckabwehr (0,012 gegen 0,008 je Sekunde),
		// der Wassereinbruch braucht rund 250 s bis zur Schwelle und das Sinken noch einmal eine Minute.
		Simulation->RunStepsImmediately(20 * 360);
		State = Sea->FindShip(Damaged);
		const FMilShipState* IntactState = Sea->FindShip(Intact);
		AddInfo(FString::Printf(TEXT("Nach 6 min: Wassereinbruch %.2f, sinkt %d, zerstoert %d, Schiffbruechige %d; unbeschaedigt: Wasser %.2f"),
			State->Flooding, State->bSinking ? 1 : 0, Store.FindState(Damaged)->bDestroyed ? 1 : 0, State->CrewInWater,
			IntactState ? IntactState->Flooding : -1.f));
		TestTrue(TEXT("zerschossener Rumpf nimmt Wasser"), State->Flooding > 0.5f);
		TestTrue(TEXT("Schiff sinkt"), State->bSinking);
		TestTrue(TEXT("Schiff ist untergegangen"), Store.FindState(Damaged)->bDestroyed);
		TestTrue(TEXT("Schiffbruechige im Wasser"), State->CrewInWater > 0);
		if (IntactState)
		{
			TestEqual(TEXT("unbeschaedigtes Schiff nimmt kein Wasser"), IntactState->Flooding, 0.f);
			TestFalse(TEXT("unbeschaedigtes Schiff sinkt nicht"), IntactState->bSinking);
		}
		// Aufnehmen: ein Boot nimmt Schiffbruechige an Bord
		const int32 Rescued = Sea->RescueFrom(Damaged, 10);
		AddInfo(FString::Printf(TEXT("Gerettet: %d"), Rescued));
		TestTrue(TEXT("Schiffbruechige lassen sich aufnehmen"), Rescued > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}


// B-M5/B-M6: Schiffsabwehr, Radar und Sonar, Landungsschiff und Fregatte
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaShipsTest, "MilSim.Core.Sea.Ships",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaShipsTest::RunTest(const FString& Parameters)
{
	auto Load = [](const TCHAR* Name)
	{
		return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
	};
	const UMilVehicleDefinition* Corvette = Load(TEXT("DA_Vehicle_Corvette"));
	const UMilVehicleDefinition* Frigate = Load(TEXT("DA_Vehicle_Frigate"));
	const UMilVehicleDefinition* LandingShip = Load(TEXT("DA_Vehicle_LandingShip"));
	const UMilVehicleDefinition* LandingCraft = Load(TEXT("DA_Vehicle_LandingCraft"));
	if (!TestTrue(TEXT("Schiffe geladen"), Corvette && Frigate && LandingShip && LandingCraft))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Fregatte: Besatzung %d, Nahbereichsabwehr %.0f %%, %d Taeuschkoerper, Radar %.0f km, Sonar %.1f km, Deck %d"),
		Frigate->Ship.CrewComplement, Frigate->Ship.CloseInChance * 100.f, Frigate->Ship.Decoys,
		Frigate->Ship.SurfaceRadarRange / 100000.f, Frigate->Ship.SonarRange / 100000.f, Frigate->Ship.bHelicopterDeck ? 1 : 0));

	// B-M5: Abwehr und Sensoren
	TestTrue(TEXT("Fregatte wehrt besser ab als die Korvette"), Frigate->Ship.CloseInChance > Corvette->Ship.CloseInChance);
	TestTrue(TEXT("Fregatte hat mehr Taeuschkoerper"), Frigate->Ship.Decoys > Corvette->Ship.Decoys);
	TestTrue(TEXT("Fregatte sieht weiter"), Frigate->Ship.SurfaceRadarRange > Corvette->Ship.SurfaceRadarRange);
	TestTrue(TEXT("Fregatte hat Sonar"), Frigate->Ship.SonarRange > 0.f);
	TestEqual(TEXT("Korvette ohne Sonar"), Corvette->Ship.SonarRange, 0.f);

	// B-M6: Landungsschiff nimmt Landungsboote auf, hat ein Hubschrauberdeck
	AddInfo(FString::Printf(TEXT("Landungsschiff: %d Plaetze im Dock bis %.0f t, Landungsboot wiegt %.0f t"),
		LandingShip->Cargo.VehicleBays, LandingShip->Cargo.MaxVehicleWeightTons, LandingCraft->WeightTons));
	TestTrue(TEXT("Landungsschiff hat ein Dock"), LandingShip->Cargo.VehicleBays >= 2);
	TestTrue(TEXT("Landungsboot passt hinein"), LandingCraft->WeightTons <= LandingShip->Cargo.MaxVehicleWeightTons);
	TestTrue(TEXT("Landungsschiff hat ein Hubschrauberdeck"), LandingShip->Ship.bHelicopterDeck);
	TestTrue(TEXT("Besatzung zahlenmaessig gefuehrt"), LandingShip->Ship.CrewComplement > LandingShip->Seats.Num());

	// Tiefgang steigt mit der Groesse: Schlauchboot < Sturmboot < Landungsboot < Korvette < Fregatte
	const UMilVehicleDefinition* Inflatable = Load(TEXT("DA_Vehicle_Inflatable"));
	const UMilVehicleDefinition* Assault = Load(TEXT("DA_Vehicle_AssaultBoat"));
	if (Inflatable && Assault)
	{
		TestTrue(TEXT("Tiefgang waechst mit der Groesse"),
			Inflatable->Movement.DraftCm < Assault->Movement.DraftCm
			&& Assault->Movement.DraftCm < LandingCraft->Movement.DraftCm
			&& LandingCraft->Movement.DraftCm < Corvette->Movement.DraftCm
			&& Corvette->Movement.DraftCm < Frigate->Movement.DraftCm);
	}
	return true;
}

// B-M7: Seeminen - Grundminen treffen nur Schiffe mit Tiefgang, Ankertauminen jedes Boot; Sonar klaert auf
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaMinesTest, "MilSim.Game.Integration.SeaMines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaMinesTest::RunTest(const FString& Parameters)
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
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilSeaSubsystem* Sea = World ? World->GetSubsystem<UMilSeaSubsystem>() : nullptr;
		if (!Engineering || !Sea)
		{
			return false;
		}
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector At(-9000.f, 2000.f, 0.f);
		const int32 Ground = Engineering->AddNavalMinefield(At, FVector2D(2000.f, 2000.f), 0.f, Red, 20, 200.f);
		const int32 Moored = Engineering->AddNavalMinefield(At + FVector(6000.f, 0.f, 0.f), FVector2D(2000.f, 2000.f), 0.f, Red, 20, 0.f);
		TestTrue(TEXT("zwei Seeminensperren angelegt"), Ground != INDEX_NONE && Moored != INDEX_NONE);
		TestTrue(TEXT("der Leger kennt sie"), Engineering->IsMinefieldKnownBy(Ground, Red));
		TestFalse(TEXT("die Gegenseite kennt sie nicht"), Engineering->IsMinefieldKnownBy(Ground, Blue));

		// Sonar klaert auf: eine Fregatte in Reichweite macht die Sperre bekannt
		const int32 Revealed = Engineering->RevealNavalMinefields(At, 600000.f, Blue);
		AddInfo(FString::Printf(TEXT("Sonar erkennt %d Sperren"), Revealed));
		TestTrue(TEXT("Sonar erkennt die Sperren"), Revealed >= 1);
		TestTrue(TEXT("danach bekannt"), Engineering->IsMinefieldKnownBy(Ground, Blue));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}


// Seewaffen (nachgezogen 2026-10-26): Schiffsgeschuetz, Seezielflugkoerper, Torpedo
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaWeaponsTest, "MilSim.Core.Sea.Weapons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaWeaponsTest::RunTest(const FString& Parameters)
{
	auto LoadWeapon = [](const TCHAR* Name)
	{
		return LoadObject<UMilWeaponDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Weapons/%s.%s"), Name, Name));
	};
	const UMilWeaponDefinition* Gun = LoadWeapon(TEXT("DA_Weapon_NavalGun76"));
	const UMilWeaponDefinition* Missile = LoadWeapon(TEXT("DA_Weapon_AntiShipMissile"));
	const UMilWeaponDefinition* Torpedo = LoadWeapon(TEXT("DA_Weapon_Torpedo"));
	if (!TestTrue(TEXT("Seewaffen geladen"), Gun && Missile && Torpedo))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Schiffsgeschuetz %.0f km, Seezielflugkoerper %.0f km, Torpedo %.0f km"),
		Gun->Stats.MaxRange / 100000.f, Missile->Stats.MaxRange / 100000.f, Torpedo->Stats.MaxRange / 100000.f));
	// Reichweiten: Flugkoerper weiter als Geschuetz, Torpedo kurz
	TestTrue(TEXT("Flugkoerper reicht weiter als das Geschuetz"), Missile->Stats.MaxRange > Gun->Stats.MaxRange);
	TestTrue(TEXT("Torpedo reicht am wenigsten weit"), Torpedo->Stats.MaxRange < Gun->Stats.MaxRange);
	// Lenkung: Flugkoerper und Torpedo sind gelenkt und feuern-und-vergessen, der Torpedo ist langsam
	TestTrue(TEXT("Flugkoerper ist gelenkt"), Missile->Stats.bGuided && Missile->Stats.bFireAndForget);
	TestTrue(TEXT("Torpedo ist gelenkt"), Torpedo->Stats.bGuided);
	TestTrue(TEXT("Torpedo ist langsamer als der Flugkoerper"), Torpedo->Stats.GuidedSpeed < Missile->Stats.GuidedSpeed);
	TestTrue(TEXT("Torpedo macht den schwersten Rumpfschaden"), Torpedo->Stats.Damage > Missile->Stats.Damage);
	// Das Schiffsgeschuetz kann Steilfeuer an Land (Feueranforderung)
	TestTrue(TEXT("Schiffsgeschuetz kann Steilfeuer"), Gun->Secondary.bIndirect && Gun->Secondary.BlastRadius > 0.f);
	// Bedrohungsart: Geschuetz wie Artillerie, Flugkoerper und Torpedo wie Panzerabwehr
	TestTrue(TEXT("Schiffsgeschuetz wirkt als Steilfeuer"),
		MilSim::Structure::ThreatFor(Gun->Stats.WeaponClass, true) == EMilStructureThreat::Indirect);
	TestTrue(TEXT("Seezielflugkoerper wirkt panzerbrechend"),
		MilSim::Structure::ThreatFor(Missile->Stats.WeaponClass, true) == EMilStructureThreat::AntiTank);

	// Die Schiffe tragen die Waffen
	auto LoadShip = [](const TCHAR* Name)
	{
		return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
	};
	const UMilVehicleDefinition* Corvette = LoadShip(TEXT("DA_Vehicle_Corvette"));
	const UMilVehicleDefinition* Frigate = LoadShip(TEXT("DA_Vehicle_Frigate"));
	if (Corvette && Frigate)
	{
		AddInfo(FString::Printf(TEXT("Korvette: %d Stationen, Fregatte: %d"), Corvette->WeaponStations.Num(), Frigate->WeaponStations.Num()));
		TestTrue(TEXT("Korvette hat Geschuetz und Flugkoerper"), Corvette->WeaponStations.Num() >= 2);
		TestTrue(TEXT("Fregatte hat zusaetzlich Torpedos"), Frigate->WeaponStations.Num() >= 3);
	}
	return true;
}


// Zweite Stufe B-M9 bis B-M13 (rein rechnend): Grosskampfschiffe mit Generation, Minenkrieg, Traeger,
// Hilfsschiffe, U-Boot
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaStageTwoTest, "MilSim.Core.Sea.StageTwo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaStageTwoTest::RunTest(const FString& Parameters)
{
	auto Load = [](const TCHAR* Name)
	{
		return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
	};
	const UMilVehicleDefinition* Destroyer = Load(TEXT("DA_Vehicle_Destroyer"));
	const UMilVehicleDefinition* Cruiser = Load(TEXT("DA_Vehicle_Cruiser"));
	const UMilVehicleDefinition* Veteran = Load(TEXT("DA_Vehicle_VeteranBattleship"));
	const UMilVehicleDefinition* Minelayer = Load(TEXT("DA_Vehicle_Minelayer"));
	const UMilVehicleDefinition* Hunter = Load(TEXT("DA_Vehicle_MineHunter"));
	const UMilVehicleDefinition* HeliCarrier = Load(TEXT("DA_Vehicle_HelicopterCarrier"));
	const UMilVehicleDefinition* DroneCarrier = Load(TEXT("DA_Vehicle_DroneCarrier"));
	const UMilVehicleDefinition* Supply = Load(TEXT("DA_Vehicle_SupplyShip"));
	const UMilVehicleDefinition* Hospital = Load(TEXT("DA_Vehicle_HospitalShip"));
	const UMilVehicleDefinition* Submarine = Load(TEXT("DA_Vehicle_Submarine"));
	const UMilVehicleDefinition* Frigate = Load(TEXT("DA_Vehicle_Frigate"));
	if (!TestTrue(TEXT("Schiffe der zweiten Stufe geladen"),
		Destroyer && Cruiser && Veteran && Minelayer && Hunter && HeliCarrier && DroneCarrier && Supply && Hospital && Submarine))
	{
		return false;
	}

	// B-M9: Grosskampfschiffe und Generation
	AddInfo(FString::Printf(TEXT("Zerstoerer: Radar %.0f km, %d Stationen; Kreuzer: Radar %.0f km; Veteran: Radar %.0f km x Faktor %.2f, Besatzung %d"),
		Destroyer->Ship.SurfaceRadarRange / 100000.f, Destroyer->WeaponStations.Num(),
		Cruiser->Ship.SurfaceRadarRange / 100000.f, Veteran->Ship.SurfaceRadarRange / 100000.f,
		Veteran->Ship.GenerationFactor(), Veteran->Ship.CrewComplement));
	TestTrue(TEXT("Kreuzer sieht weiter als der Zerstoerer"), Cruiser->Ship.SurfaceRadarRange > Destroyer->Ship.SurfaceRadarRange);
	TestTrue(TEXT("Kreuzer hat mehr Startzellen"),
		Cruiser->WeaponStations.Num() > 0 && Cruiser->WeaponStations[1].Ammo[0].Rounds > Destroyer->WeaponStations[1].Ammo[0].Rounds);
	TestTrue(TEXT("Veteran ist eine alte Klasse"), Veteran->Ship.Generation == EMilShipGeneration::Veteran);
	TestTrue(TEXT("Veteran hat kuerzere Sensorreichweite"), Veteran->Ship.GenerationFactor() < 1.f);
	TestTrue(TEXT("Veteran hat eine sehr grosse Besatzung"), Veteran->Ship.CrewComplement > Cruiser->Ship.CrewComplement);
	TestTrue(TEXT("Veteran traegt drei schwere Tuerme"), Veteran->WeaponStations.Num() == 3);
	TestEqual(TEXT("moderne Klassen ohne Abschlag"), Destroyer->Ship.GenerationFactor(), 1.f);

	// B-M10: Minenkrieg
	AddInfo(FString::Printf(TEXT("Minenleger: %d Minen; Minenjagdboot: Sonar %.1f km, Raeumgeraet %d"),
		Minelayer->Ship.NavalMines, Hunter->Ship.SonarRange / 100000.f, Hunter->Ship.bMineHunter ? 1 : 0));
	TestTrue(TEXT("Minenleger hat einen Minenvorrat"), Minelayer->Ship.NavalMines >= 50);
	TestTrue(TEXT("Minenjagdboot raeumt"), Hunter->Ship.bMineHunter && Hunter->Ship.SonarRange > 0.f);
	TestEqual(TEXT("der Minenleger raeumt nicht"), Minelayer->Ship.bMineHunter, false);

	// B-M11: Traeger
	AddInfo(FString::Printf(TEXT("Hubschraubertraeger: %d Flugdeckplaetze, Drohnentraeger: %d"),
		HeliCarrier->Ship.AircraftBays, DroneCarrier->Ship.AircraftBays));
	TestTrue(TEXT("Traeger haben ein Flugdeck"), HeliCarrier->Ship.AircraftBays >= 4 && DroneCarrier->Ship.AircraftBays >= 4);
	TestTrue(TEXT("Drohnentraeger nimmt mehr auf"), DroneCarrier->Ship.AircraftBays > HeliCarrier->Ship.AircraftBays);
	TestTrue(TEXT("Zerstoerer hat nur ein kleines Deck"), Destroyer->Ship.AircraftBays < HeliCarrier->Ship.AircraftBays);

	// B-M12: Hilfsschiffe
	static const FGameplayTag Repair = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Repair"), false);
	static const FGameplayTag Medical = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.MedicalTransport"), false);
	AddInfo(FString::Printf(TEXT("Versorger: %.0f t Ladung; Hospitalschiff Verwundetentransport %d"),
		Supply->Cargo.CapacityKg / 1000.f, Hospital->HasCapability(Medical) ? 1 : 0));
	TestTrue(TEXT("Versorger ist ein schwimmendes Depot"), Supply->Cargo.CapacityKg > 1000000.f);
	TestTrue(TEXT("Hospitalschiff nimmt Verwundete auf"), Hospital->HasCapability(Medical));
	if (const UMilVehicleDefinition* RepairShip = Load(TEXT("DA_Vehicle_RepairShip")))
	{
		TestTrue(TEXT("Werkstattschiff setzt instand"), RepairShip->HasCapability(Repair));
	}

	// B-M13: U-Boot
	AddInfo(FString::Printf(TEXT("U-Boot: taucht %d, Sonar %.1f km, Tiefgang %.0f cm, Torpedos %d"),
		Submarine->Ship.bSubmarine ? 1 : 0, Submarine->Ship.SonarRange / 100000.f, Submarine->Movement.DraftCm,
		Submarine->WeaponStations.Num() > 0 ? Submarine->WeaponStations[0].Ammo[0].Rounds : 0));
	TestTrue(TEXT("U-Boot kann tauchen"), Submarine->Ship.bSubmarine);
	TestTrue(TEXT("U-Boot hat das beste Sonar"), Frigate && Submarine->Ship.SonarRange > Frigate->Ship.SonarRange);
	TestTrue(TEXT("U-Boot traegt Torpedos"), Submarine->WeaponStations.Num() >= 1);
	TestEqual(TEXT("U-Boot hat keine Nahbereichsabwehr"), Submarine->Ship.CloseInChance, 0.f);
	return true;
}


// Zweite Stufe im Spiel: Minenleger legt eine Sperre, das Minenjagdboot raeumt sie; ein Traeger laesst einen
// Hubschrauber starten; ein getauchtes U-Boot findet nur das Sonar.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeaStageTwoLiveTest, "MilSim.Game.Integration.SeaStageTwo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeaStageTwoLiveTest::RunTest(const FString& Parameters)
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
		UMilVehicleSubsystem* Vehicles = World ? World->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
		UMilSeaSubsystem* Sea = World ? World->GetSubsystem<UMilSeaSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Vehicles || !Sea || !Engineering || !Simulation)
		{
			return false;
		}
		auto Load = [](const TCHAR* Name)
		{
			return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
		};
		const UMilVehicleDefinition* MinelayerDef = Load(TEXT("DA_Vehicle_Minelayer"));
		const UMilVehicleDefinition* HunterDef = Load(TEXT("DA_Vehicle_MineHunter"));
		const UMilVehicleDefinition* CarrierDef = Load(TEXT("DA_Vehicle_HelicopterCarrier"));
		const UMilVehicleDefinition* HeliDef = Load(TEXT("DA_Vehicle_TransportHeli"));
		const UMilVehicleDefinition* SubDef = Load(TEXT("DA_Vehicle_Submarine"));
		const UMilVehicleDefinition* FrigateDef = Load(TEXT("DA_Vehicle_Frigate"));
		if (!TestTrue(TEXT("Schiffe geladen"), MinelayerDef && HunterDef && CarrierDef && HeliDef && SubDef && FrigateDef))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		auto Spawn = [&](const UMilVehicleDefinition& Definition, const FGameplayTag& Faction, const FVector& At)
		{
			FMilVehicleSpawnParams Params;
			Params.Faction = Faction;
			Params.Location = At;
			Params.FuelFraction = 1.f;
			return Vehicles->CreateVehicle(Definition, Params);
		};
		const FVector Field(-9000.f, 4000.f, 0.f);
		const FMilVehicleId Layer = Spawn(*MinelayerDef, Red, Field + FVector(0.f, -3000.f, 0.f));
		const FMilVehicleId Hunter = Spawn(*HunterDef, Blue, Field);
		const FMilVehicleId Carrier = Spawn(*CarrierDef, Blue, FVector(-9000.f, -4000.f, 0.f));
		const FMilVehicleId Heli = Spawn(*HeliDef, Blue, FVector(-9000.f, -4000.f, 0.f));
		const FMilVehicleId Sub = Spawn(*SubDef, Red, FVector(-12000.f, 0.f, 0.f));
		const FMilVehicleId Frigate = Spawn(*FrigateDef, Blue, FVector(-11000.f, 0.f, 0.f));
		Simulation->RunStepsImmediately(20);	// Schiffe anmelden

		// B-M10: Minen legen
		const int32 Aboard = Sea->GetMinesAboard(Layer);
		const int32 Laid = Sea->LayNavalMines(Layer, Field, FVector2D(2000.f, 2000.f), 0.f);
		AddInfo(FString::Printf(TEXT("Minenleger: %d an Bord, %d gelegt, %d bleiben"), Aboard, Laid, Sea->GetMinesAboard(Layer)));
		TestTrue(TEXT("Minenleger hat Minen an Bord"), Aboard > 0);
		TestTrue(TEXT("Minen gelegt"), Laid > 0);
		TestEqual(TEXT("Vorrat verbraucht"), Sea->GetMinesAboard(Layer), Aboard - Laid);

		// B-M10: raeumen - das Minenjagdboot steht in der Sperre
		int32 Cleared = 0;
		for (int32 Step = 0; Step < 200; ++Step)
		{
			Cleared += Sea->HuntNavalMines(Hunter, 0.05f);
		}
		AddInfo(FString::Printf(TEXT("Minenjagdboot raeumt %d Minen in 10 s"), Cleared));
		TestTrue(TEXT("Minenjagdboot raeumt"), Cleared > 0);
		TestEqual(TEXT("ein Minenleger raeumt nichts"), Sea->HuntNavalMines(Layer, 1.f), 0);

		// B-M11: Hubschrauber an Bord nehmen und starten lassen
		FString Reason;
		const bool bEmbarked = Sea->EmbarkAircraft(Carrier, Heli, &Reason);
		TestTrue(FString::Printf(TEXT("Hubschrauber an Bord (%s)"), *Reason), bEmbarked);
		TestEqual(TEXT("einer auf dem Deck"), Sea->AircraftAboard(Carrier), 1);
		const int32 Launched = Sea->LaunchAircraft(Carrier, FVector(0.f, 0.f, 0.f));
		AddInfo(FString::Printf(TEXT("Vom Deck gestartet: %d"), Launched));
		TestEqual(TEXT("Hubschrauber gestartet"), Launched, 1);
		TestEqual(TEXT("Deck wieder frei"), Sea->AircraftAboard(Carrier), 0);
		TestTrue(TEXT("Hubschrauber ist in der Luft"), Vehicles->GetStore().FindMotion(Heli)->bAirborne);

		// B-M13: tauchen und mit Sonar suchen
		TestTrue(TEXT("U-Boot taucht"), Sea->SetSubmerged(Sub, true));
		TestTrue(TEXT("U-Boot ist getaucht"), Sea->IsSubmerged(Sub));
		TArray<FMilVehicleId> Found;
		const int32 Contacts = Sea->DetectSubmarines(Frigate, Found);
		AddInfo(FString::Printf(TEXT("Fregatte ortet %d getauchte Boote"), Contacts));
		TestEqual(TEXT("Sonar findet das U-Boot"), Contacts, 1);
		// Der Minenleger hat kein Sonar und findet nichts
		TArray<FMilVehicleId> None;
		TestEqual(TEXT("ohne Sonar kein Kontakt"), Sea->DetectSubmarines(Layer, None), 0);
		// Aufgetaucht ist es kein Sonarkontakt mehr
		Sea->SetSubmerged(Sub, false);
		TestEqual(TEXT("aufgetaucht kein Sonarkontakt"), Sea->DetectSubmarines(Frigate, Found), 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// ND-M6: Flottille im Menue-Aufbau - Schiffe kommen auf Wasser mit genug Tiefe, jedes an einen eigenen Liegeplatz,
// die Besatzung ist an Bord (vorher standen sie an Land im Aufstellungsraum)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFlotillaDeploymentTest, "MilSim.Game.Integration.FlotillaDeployment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFlotillaDeploymentTest::RunTest(const FString& Parameters)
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
		UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!Worlds)
		{
			return false;
		}
		UMilWorldDescription* World = NewObject<UMilWorldDescription>(W);
		FMilWorldGenParams Params;
		Params.Seed = 20261122;
		Params.SizeMetersX = 4000.f;
		Params.SizeMetersY = 3000.f;
		Params.CellSizeMeters = 8.f;
		Params.SurfaceCellSizeMeters = 16.f;
		Params.TerrainKind = EMilTerrainKind::Flat;
		Params.SettlementsPerSqKm = 0.f;
		Params.ForestFraction = 0.f;
		Params.SeaFraction = 0.3f;				// das westliche Drittel ist Meer
		Params.SeaDepthMeters = 30.f;
		Params.BeachWidthMeters = 40.f;
		UMilWorldGenerator::GenerateWorld(World, Params);
		// Aufstellungsraeume an Land: Blau kurz hinter der Kueste, Rot im Osten (die Pruefung der Welt verlangt verbundene Raeume)
		const FVector2D Origin = World->OriginCm();
		const FVector2D Size = World->HeightField.SizeCm();
		const FVector2D BlueAt = Origin + FVector2D(Size.X * 0.45, Size.Y * 0.5);
		const FVector2D RedAt = Origin + FVector2D(Size.X * 0.85, Size.Y * 0.5);
		World->SetZone(0, BlueAt, FVector2D(10000.0, 30000.0), FText::FromString(TEXT("Blau")));
		World->SetZone(1, RedAt, FVector2D(10000.0, 30000.0), FText::FromString(TEXT("Rot")));
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Kuestenwelt gebaut (%s)"), *Reason), Worlds->Build(World, &Reason)))
		{
			return true;
		}
		UMilMapInfo* Map = NewObject<UMilMapInfo>(GetTransientPackage(), NAME_None, RF_Transient);
		Map->MapPackage = TEXT("/Game/MilSim/Maps/L_World_Runtime");
		FMilDeploymentZone& Blue = Map->Zones.AddDefaulted_GetRef();
		Blue.Side = 0; Blue.Center = BlueAt; Blue.HalfExtent = FVector2D(10000.f, 30000.f); Blue.FacingYaw = 0.f;
		FMilDeploymentZone& Red = Map->Zones.AddDefaulted_GetRef();
		Red.Side = 1; Red.Center = RedAt; Red.HalfExtent = FVector2D(10000.f, 30000.f); Red.FacingYaw = 180.f;
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT(""));
		FMilScenarioForce Flotilla;
		Flotilla.Template = TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_EinsFltl1.DA_Org_DEU_EinsFltl1");
		Flotilla.bMounted = false;	// Schiffsbesatzungen steigen trotzdem ein
		FMilScenarioForce Squad;
		Squad.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad");
		Setup.Sides[0].Forces = { Flotilla };
		Setup.Sides[1].Forces = { Squad };
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		const FMilOrganizationModel& Model = W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilVehicleStore& VStore = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const UMilCrewSubsystem* Crew = W->GetSubsystem<UMilCrewSubsystem>();
		TArray<FMilVehicleId> Ships;
		TArray<FMilUnitId> Sailors;
		for (const FMilOrgId Org : Scenario->GetSideOrgs(0))
		{
			Model.CollectVehiclesRecursive(Org, Ships);
			Model.CollectUnitsRecursive(Org, Sailors);
		}
		TestEqual(TEXT("fuenf Korvetten"), Ships.Num(), 5);
		TArray<FVector> Berths;
		for (const FMilVehicleId Ship : Ships)
		{
			const UMilVehicleDefinition* Def = VStore.FindDefinition(Ship);
			const FVector At = VStore.GetTransforms()[VStore.IndexOf(Ship)].Location;
			const float Depth = World->WaterDepthAt(At);
			TestTrue(TEXT("deutsche Korvette K130 (Ersetzung der Flottille wirkt)"), Def && Def->GetName() == TEXT("DA_Vehicle_DEU_K130"));
			TestTrue(FString::Printf(TEXT("%s auf Wasser (%.1f m tief, Tiefgang %.1f m)"), Def ? *Def->GetName() : TEXT("?"), Depth / 100.f,
				Def ? Def->Movement.DraftCm / 100.f : 0.f), Def && Depth >= Def->Movement.DraftCm);
			TestTrue(TEXT("auf dem Wasserspiegel"), FMath::IsNearlyEqual(At.Z, World->HeightAt(At) + Depth, 10.f));
			for (const FVector& Other : Berths)
			{
				TestTrue(FString::Printf(TEXT("eigener Liegeplatz (Abstand %.0f m)"), FVector::Dist2D(At, Other) / 100.f),
					FVector::Dist2D(At, Other) >= (Def ? Def->Dimensions.X : 0.f));
			}
			Berths.Add(At);
		}
		int32 Aboard = 0;
		for (const FMilUnitId U : Sailors) { Aboard += Crew->IsMounted(U) ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Besatzung an Bord (%d/%d)"), Aboard, Sailors.Num()), Sailors.Num() > 0 && Aboard == Sailors.Num());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}
