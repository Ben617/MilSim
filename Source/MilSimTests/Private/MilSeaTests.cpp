#include "Misc/AutomationTest.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"
#include "UObject/Package.h"
#include "UObject/GCObjectScopeGuard.h"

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
