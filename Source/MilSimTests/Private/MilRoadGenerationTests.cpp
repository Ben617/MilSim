#include "Misc/AutomationTest.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "MilSettlement.h"
#include "MilStructure.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"
#include "MilScenarioSetup.h"
#include "MilRoadNetworkCheck.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest-Befund S3-7 (Benutzer, 2026-11-02): "Die Wege passen nicht, sie werden in den Gebaeuden
// gespawned und sind nicht auf Bodenebene; zudem sind die Strassen und Wege nicht durchgaengig."
// Drei Aussagen, drei Messungen - am Generator, ohne Spiel.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGeneratedRoadsTest, "MilSim.Core.GeneratedRoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilGeneratedRoadsTest::RunTest(const FString& Parameters)
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({ TEXT("/Game/MilSim/Data/Settlements") }, true);
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(TEXT("/Game/MilSim/Data/Settlements"), Assets, true);

	// Dieselben Werte wie im Spiel (Menue -> Szenario): nur so entsteht die Welt, die der Spieler gesehen hat.
	FMilWorldGenParams Params = MilSim::Scenario::MakeGenParams(FMilWorldGenSetup());
	for (const FAssetData& Asset : Assets)
	{
		if (Cast<UMilSettlementBlock>(Asset.GetAsset()) && !Params.SettlementBlocks.ContainsByPredicate(
			[&](const TSoftObjectPtr<UMilSettlementBlock>& Have) { return Have.ToSoftObjectPath() == Asset.GetSoftObjectPath(); }))
		{
			Params.SettlementBlocks.Add(TSoftObjectPtr<UMilSettlementBlock>(Asset.GetSoftObjectPath()));
		}
	}
	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateWorld(World, Params);
	AddInfo(FString::Printf(TEXT("Welt %.0f x %.0f m: %d Strassen, %d Bauwerke, %d Ortschaften"),
		World->HeightField.SizeCm().X / 100.f, World->HeightField.SizeCm().Y / 100.f,
		World->Roads.Num(), World->Structures.Num(), Report.Settlements));
	if (!TestTrue(TEXT("die Welt hat Strassen"), World->Roads.Num() > 0))
	{
		return false;
	}

	// (1) Auf Bodenebene? Die Strasse ist ein Band zwischen ihren Stuetzpunkten; ihre Hoehe kommt aus dem
	// Hoehenfeld - aber nur **an den Punkten**. Dazwischen laeuft sie gerade. Gemessen wird die Abweichung
	// in der Mitte jedes Abschnitts: Dort haengt das Band am weitesten vom Gelaende ab.
	float WorstDrop = 0.f;		// Strasse schwebt
	float WorstBury = 0.f;		// Strasse steckt im Hang
	double SumAbs = 0.0;
	int32 Samples = 0;
	float LongestSegment = 0.f;
	for (const FMilWorldRoad& Road : World->Roads)
	{
		for (int32 p = 0; p + 1 < Road.Points.Num(); ++p)
		{
			const FVector2D A = Road.Points[p];
			const FVector2D B = Road.Points[p + 1];
			LongestSegment = FMath::Max(LongestSegment, static_cast<float>(FVector2D::Distance(A, B)));
			const float HeightA = World->HeightAt(FVector(A.X, A.Y, 0.f));
			const float HeightB = World->HeightAt(FVector(B.X, B.Y, 0.f));
			for (int32 k = 1; k < 8; ++k)
			{
				const float T = k / 8.f;
				const FVector2D At = FMath::Lerp(A, B, T);
				const float Band = FMath::Lerp(HeightA, HeightB, T);		// so laeuft das Strassenband
				const float Ground = World->HeightAt(FVector(At.X, At.Y, 0.f));
				const float Delta = Band - Ground;
				WorstDrop = FMath::Max(WorstDrop, Delta);
				WorstBury = FMath::Max(WorstBury, -Delta);
				SumAbs += FMath::Abs(Delta);
				++Samples;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Hoehe: laengster Abschnitt %.0f m; Abweichung im Mittel %.2f m, hoechstens %.2f m ueber und %.2f m unter dem Boden"),
		LongestSegment / 100.f, Samples > 0 ? SumAbs / Samples / 100.0 : 0.0, WorstDrop / 100.f, WorstBury / 100.f));

	// Dieselbe Messung, aber mit Stuetzpunkten alle 10 m (so baut UMilWorldSubsystem das Band seit S3-7).
	// Sie begruendet den Abstand: Er muss klein genug sein, dass das Band dem Gelaende folgt.
	float SampledWorst = 0.f;
	FVector2D WorstAt = FVector2D::ZeroVector;
	int32 WorstClass = -1;
	for (const FMilWorldRoad& Road : World->Roads)
	{
		for (int32 p = 0; p + 1 < Road.Points.Num(); ++p)
		{
			const FVector2D A = Road.Points[p];
			const FVector2D B = Road.Points[p + 1];
			const float Length = static_cast<float>(FVector2D::Distance(A, B));
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 1000.f));	// RoadSampleCm
			for (int32 k = 0; k < Steps; ++k)
			{
				const FVector2D From = FMath::Lerp(A, B, static_cast<float>(k) / Steps);
				const FVector2D To = FMath::Lerp(A, B, static_cast<float>(k + 1) / Steps);
				const float HeightFrom = World->HeightAt(FVector(From.X, From.Y, 0.f));
				const float HeightTo = World->HeightAt(FVector(To.X, To.Y, 0.f));
				for (int32 j = 1; j < 4; ++j)
				{
					const float T = j / 4.f;
					const FVector2D At = FMath::Lerp(From, To, T);
					// Ueber Wasser traegt die Bruecke die Strasse; das Bett darunter bleibt (seit 2026-11-13 nicht mehr zugeschuettet)
					static const FGameplayTag WaterSurface = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
					if (WaterSurface.IsValid() && World->SurfaceAt(FVector(At.X, At.Y, 0.f)) == WaterSurface)
					{
						continue;
					}
					const float Deviation = FMath::Abs(FMath::Lerp(HeightFrom, HeightTo, T) - World->HeightAt(FVector(At.X, At.Y, 0.f)));
					if (Deviation > SampledWorst)
					{
						SampledWorst = Deviation;
						WorstAt = At;
						WorstClass = Road.RoadClass;
					}
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("mit Stuetzpunkten alle 10 m: hoechstens %.2f m Abweichung (bei %s, Strassenklasse %d, Untergrund %s)"),
		SampledWorst / 100.f, *WorstAt.ToString(), WorstClass, *World->SurfaceAt(FVector(WorstAt, 0.f)).ToString()));
	TestTrue(FString::Printf(TEXT("das Strassenband folgt dem Gelaende (%.2f m)"), SampledWorst / 100.f),
		SampledWorst < 100.f);	// 1 m

	// (2) Durchgaengig? Ein Strassenende, das an keiner anderen Strasse und an keinem anderen Ende haengt,
	// ist eine Sackgasse. Am Kartenrand ist das richtig - mitten im Gelaende nicht.
	const FVector2D Origin = World->OriginCm();
	const FVector2D Size = World->HeightField.SizeCm();
	auto AtBorder = [&](const FVector2D& Point)
	{
		const float Margin = 5000.f;	// 50 m
		return Point.X - Origin.X < Margin || Point.Y - Origin.Y < Margin
			|| Origin.X + Size.X - Point.X < Margin || Origin.Y + Size.Y - Point.Y < Margin;
	};
	auto NearAnyOtherRoad = [&](const FVector2D& Point, int32 SelfIndex)
	{
		for (int32 r = 0; r < World->Roads.Num(); ++r)
		{
			if (r == SelfIndex)
			{
				continue;
			}
			for (const FVector2D& Other : World->Roads[r].Points)
			{
				if (FVector2D::DistSquared(Point, Other) < FMath::Square(2000.f))	// 20 m
				{
					return true;
				}
			}
		}
		return false;
	};
	// Ein Ende **am Haus** ist gewollt: Die Landstrasse wird dort abgeschnitten, im Ort uebernehmen die
	// Ortsstrassen (S3-7, erster Teil). Das wird getrennt gezaehlt, sonst misst der Test die eigene
	// Korrektur als Fehler.
	auto NearBuilding = [&](const FVector2D& Point)
	{
		for (const FMilWorldStructure& Entry : World->Structures)
		{
			const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
			if (!Definition || Definition->GetSlots().IsEmpty())
			{
				continue;
			}
			if (MilSim::Structure::Contains(FVector(Entry.Location.X, Entry.Location.Y, 0.f), Entry.Yaw,
				Definition->HalfExtent, FVector(Point.X, Point.Y, 0.f), 1500.f))	// 15 m um den Grundriss
			{
				return true;
			}
		}
		return false;
	};
	int32 DeadEnds = 0, AtBuilding = 0;
	for (int32 r = 0; r < World->Roads.Num(); ++r)
	{
		for (const FVector2D& End : { World->Roads[r].Points[0], World->Roads[r].Points.Last() })
		{
			if (AtBorder(End) || NearAnyOtherRoad(End, r))
			{
				continue;
			}
			if (NearBuilding(End))
			{
				++AtBuilding;
				continue;
			}
			++DeadEnds;
		}
	}
	AddInfo(FString::Printf(TEXT("Netz: %d von %d Strassenenden haengen frei, %d enden an einem Haus (gewollt); Rest am Kartenrand oder angeschlossen"),
		DeadEnds, World->Roads.Num() * 2, AtBuilding));
	// Vor dem Anschliessen der Enden (S3-7, zweiter Teil) waren es 11 von 26.
	TestTrue(FString::Printf(TEXT("hoechstens ein Viertel der Enden haengt frei (%d von %d)"), DeadEnds, World->Roads.Num() * 2),
		DeadEnds * 4 <= World->Roads.Num() * 2);

	// (3) Durch Gebaeude? Gemessen wird, wie viele Bauwerke mit ihrem Grundriss auf einer Strasse liegen.
	int32 OnRoad = 0;
	int32 Through = 0;
	int32 Checked = 0;
	for (const FMilWorldStructure& Entry : World->Structures)
	{
		const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (!Definition || Definition->GetSlots().IsEmpty())
		{
			continue;	// nur Gebaeude, nicht Hecken und Zaeune
		}
		++Checked;
		const FVector2D Half = Definition->HalfExtent;
		bool bHit = false;		// Strassenband beruehrt den Grundriss (Haus steht an der Strasse - normal)
		bool bThrough = false;	// Mittellinie laeuft durch den Grundriss (Strasse geht durch das Haus)
		for (const FMilWorldRoad& Road : World->Roads)
		{
			const float HalfWidth = 0.5f * (Road.Width > 0.f ? Road.Width : 600.f);
			for (int32 p = 0; p + 1 < Road.Points.Num() && !bHit; ++p)
			{
				// Punkte entlang des Abschnitts gegen den Grundriss pruefen (alle 5 m)
				const float Length = static_cast<float>(FVector2D::Distance(Road.Points[p], Road.Points[p + 1]));
				const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 500.f));
				for (int32 k = 0; k <= Steps; ++k)
				{
					const FVector2D At = FMath::Lerp(Road.Points[p], Road.Points[p + 1], static_cast<float>(k) / Steps);
					const FVector Point(At.X, At.Y, 0.f);
					const FVector Centre(Entry.Location.X, Entry.Location.Y, 0.f);
					bHit |= MilSim::Structure::Contains(Centre, Entry.Yaw, Half, Point, HalfWidth);
					bThrough |= MilSim::Structure::Contains(Centre, Entry.Yaw, Half, Point, 0.f);
				}
			}
			if (bThrough)
			{
				break;
			}
		}
		OnRoad += bHit ? 1 : 0;
		Through += bThrough ? 1 : 0;
	}
	// Der Unterschied ist entscheidend: Ein Haus **an** der Strasse ist richtig, eine Strasse **durch** das
	// Haus nicht. Darum zwei Zahlen statt einer.
	AddInfo(FString::Printf(TEXT("Gebaeude: %d von %d stehen am Strassenband, %d haben die Mittellinie im Grundriss"),
		OnRoad, Checked, Through));

	// Diese Messung beschreibt den Ist-Stand; die Grenzen setzt die Korrektur, nicht dieser Lauf.
	return true;
}

// N-4 / FK-5 (docs/CONCEPT_FIX_CROSSINGS.md §3, S5/S6): Netzpruefung je Startwert - Sackgassen, Wasser ohne Bruecke,
// Gebaeude auf der Strasse, Doppelfuehrung, Zacken, Umweg zwischen Orten. Welten wie im Menue (Vorgaben).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoadNetworkCheckTest, "MilSim.Core.RoadNetwork",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilRoadNetworkCheckTest::RunTest(const FString& Parameters)
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({ TEXT("/Game/MilSim/Data/Settlements") }, true);
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(TEXT("/Game/MilSim/Data/Settlements"), Assets, true);
	const int32 Seeds[] = { 1, 7, 42, 1234, 9001 };
	int32 SumDeadEnds = 0, SumWater = 0, SumBuildings = 0, SumZigzags = 0, SumUnconnected = 0;
	for (const int32 Seed : Seeds)
	{
		FMilWorldGenSetup Setup;
		Setup.Seed = Seed;
		FMilWorldGenParams Params = MilSim::Scenario::MakeGenParams(Setup);
		for (const FAssetData& Asset : Assets)
		{
			if (Cast<UMilSettlementBlock>(Asset.GetAsset()) && !Params.SettlementBlocks.ContainsByPredicate(
				[&](const TSoftObjectPtr<UMilSettlementBlock>& Have) { return Have.ToSoftObjectPath() == Asset.GetSoftObjectPath(); }))
			{
				Params.SettlementBlocks.Add(TSoftObjectPtr<UMilSettlementBlock>(Asset.GetSoftObjectPath()));
			}
		}
		UMilWorldDescription* World = NewObject<UMilWorldDescription>();
		UMilWorldGenerator::GenerateWorld(World, Params);
		const MilSim::RoadNetwork::FReport Report = MilSim::RoadNetwork::Analyze(*World);
		AddInfo(FString::Printf(TEXT("Startwert %d: %s"), Seed, *MilSim::RoadNetwork::Summary(Report)));
		for (const MilSim::RoadNetwork::FFinding& F : Report.Findings)
		{
			AddInfo(FString::Printf(TEXT("   %s bei (%.0f, %.0f) m, Wert %.1f"), *F.Kind, F.Location.X / 100.f, F.Location.Y / 100.f, F.Value));
		}
		TestTrue(TEXT("Welt hat Strassen"), Report.Roads > 0);
		// N-4 Grenzwerte (Messung 2026-12-01 nach den Korrekturen am Generator)
		TestEqual(FString::Printf(TEXT("Startwert %d: ein zusammenhaengendes Netz"), Seed), Report.Networks, 1);
		TestEqual(FString::Printf(TEXT("Startwert %d: kein Ort ohne Verbindung"), Seed), Report.UnconnectedPairs, 0);
		TestEqual(FString::Printf(TEXT("Startwert %d: kein Wasser ohne Bruecke"), Seed), Report.UnbridgedCrossings, 0);
		TestEqual(FString::Printf(TEXT("Startwert %d: keine Hecke auf der Strasse"), Seed), Report.ObstaclesOnRoad, 0);
		TestTrue(FString::Printf(TEXT("Startwert %d: Umweg zwischen Orten hoechstens 2,5-fach (%.2f)"), Seed, Report.MaxDetour), Report.MaxDetour <= MilSim::RoadNetwork::LongDetourFactor);
		SumDeadEnds += Report.DeadEnds;
		SumWater += Report.UnbridgedCrossings;
		SumBuildings += Report.BuildingsOnRoad;
		SumZigzags += Report.Zigzags;
		SumUnconnected += Report.UnconnectedPairs;
	}
	AddInfo(FString::Printf(TEXT("Summe ueber %d Startwerte: Sackgassen %d, Wasser ohne Bruecke %d, Gebaeude auf der Strasse %d, Zacken %d, Orte ohne Verbindung %d"),
		UE_ARRAY_COUNT(Seeds), SumDeadEnds, SumWater, SumBuildings, SumZigzags, SumUnconnected));
	// Restbefunde (bekannt): eine Sackgasse, ein Ortsbaustein, dessen eigene Strasse ein Haus streift, eine Zacke
	TestTrue(FString::Printf(TEXT("Sackgassen ueber alle Startwerte hoechstens 2 (%d)"), SumDeadEnds), SumDeadEnds <= 2);
	TestTrue(FString::Printf(TEXT("Gebaeude auf der Strasse ueber alle Startwerte hoechstens 2 (%d)"), SumBuildings), SumBuildings <= 2);
	TestTrue(FString::Printf(TEXT("Zacken ueber alle Startwerte hoechstens 2 (%d)"), SumZigzags), SumZigzags <= 2);
	return true;
}

#endif
