#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilRoadActor.h"
#include "MilSurfaceSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Befund 2026-11-11: AMilRoadActor::Contains kopierte und pruefte bei jedem Aufruf alle Punkte des Linienzugs. Die
// erzeugte Welt legt Strassen als lange Linienzuege an - auf der grossen Karte kostete das 135 ms je Schritt.
// Jetzt mit einem Raster der Teilstuecke. Der Test vergleicht es mit der vollstaendigen Pruefung: Es darf kein Ort
// anders beantwortet werden, auch nicht an Raender, Zellgrenzen und Knicken.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoadContainsTest, "MilSim.Game.Integration.RoadContains",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRoadContainsTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		if (!World || !World->GetSubsystem<UMilSurfaceSubsystem>())
		{
			return false;
		}
		// Ein langer, gewundener Linienzug (3000 Punkte, Abstand 10 m, ~30 km), gedreht und verschoben
		const FTransform Where(FRotator(0.f, 23.f, 0.f), FVector(1234.f, -5678.f, 0.f));
		AMilRoadActor* Road = World->SpawnActorDeferred<AMilRoadActor>(AMilRoadActor::StaticClass(), Where);
		Road->Width = 700.f;
		Road->Points.Reset();
		FRandomStream Random(17);
		FVector2D P(0.f, 0.f);
		float Heading = 0.f;
		for (int32 k = 0; k < 3000; ++k)
		{
			Road->Points.Add(FVector(P.X, P.Y, 0.f));
			Heading += Random.FRandRange(-25.f, 25.f);
			P += FVector2D(FMath::Cos(FMath::DegreesToRadians(Heading)), FMath::Sin(FMath::DegreesToRadians(Heading))) * 1000.f;
		}
		Road->FinishSpawning(Where);

		// Vollstaendige Pruefung wie frueher
		TArray<FVector> WorldPoints;
		Road->GetWorldPoints(WorldPoints);
		const float Half = Road->GetWidth() * 0.5f;
		auto BruteForce = [&](const FVector& Location)
		{
			for (int32 k = 0; k + 1 < WorldPoints.Num(); ++k)
			{
				const FVector Closest = FMath::ClosestPointOnSegment(Location * FVector(1.f, 1.f, 0.f),
					WorldPoints[k] * FVector(1.f, 1.f, 0.f), WorldPoints[k + 1] * FVector(1.f, 1.f, 0.f));
				if (FVector::DistSquared2D(Closest, Location) <= FMath::Square(Half))
				{
					return true;
				}
			}
			return false;
		};
		// Orte: nahe an der Strasse (innen, am Rand, knapp ausserhalb) und zufaellig im Umfeld
		int32 Checked = 0, Inside = 0, Mismatches = 0;
		auto Check = [&](const FVector& Location)
		{
			const bool bExpected = BruteForce(Location);
			const bool bActual = Road->Contains(Location);
			Mismatches += bExpected != bActual ? 1 : 0;
			Inside += bActual ? 1 : 0;
			++Checked;
		};
		for (int32 k = 0; k + 1 < WorldPoints.Num(); k += 7)
		{
			const FVector A = WorldPoints[k], B = WorldPoints[k + 1];
			const FVector Along = FMath::Lerp(A, B, Random.FRand());
			const FVector Side = FVector(-(B - A).Y, (B - A).X, 0.f).GetSafeNormal();
			for (const float Offset : { 0.f, Half - 1.f, Half + 1.f, -Half + 1.f, -Half - 1.f, 2.f * Half })
			{
				Check(Along + Side * Offset);
			}
		}
		FBox Bounds(WorldPoints);
		for (int32 k = 0; k < 4000; ++k)
		{
			Check(FVector(Random.FRandRange(Bounds.Min.X, Bounds.Max.X), Random.FRandRange(Bounds.Min.Y, Bounds.Max.Y), 0.f));
		}
		AddInfo(FString::Printf(TEXT("%d Orte geprueft, %d auf der Strasse"), Checked, Inside));
		TestEqual(TEXT("Raster und vollstaendige Pruefung stimmen ueberein"), Mismatches, 0);
		TestTrue(TEXT("es wurden Orte auf und neben der Strasse geprueft"), Inside > 500 && Inside < Checked);

		// Zeit: 1000 Abfragen duerfen nicht mehr in der Groessenordnung der alten Pruefung liegen
		const double T0 = FPlatformTime::Seconds();
		int32 Hits = 0;
		for (int32 k = 0; k < 1000; ++k)
		{
			Hits += Road->Contains(FVector(Random.FRandRange(Bounds.Min.X, Bounds.Max.X), Random.FRandRange(Bounds.Min.Y, Bounds.Max.Y), 0.f)) ? 1 : 0;
		}
		const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
		AddInfo(FString::Printf(TEXT("1000 Abfragen in %.2f ms (%d Treffer)"), Ms, Hits));
		TestTrue(FString::Printf(TEXT("1000 Abfragen unter 10 ms (%.2f ms)"), Ms), Ms < 10.0);
		Road->Destroy();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
