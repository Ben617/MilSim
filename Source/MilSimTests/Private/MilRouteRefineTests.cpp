#include "Misc/AutomationTest.h"
#include "MilRouteRefine.h"

#if WITH_DEV_AUTOMATION_TESTS

// Fernweg unterwegs verfeinern (2026-11-10): die Buchfuehrung auf der Wegpunktliste, ohne Engine-Navigation.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRouteRefineTest, "MilSim.Core.Route.Refine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRouteRefineTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Route;
	const FVector Origin = FVector::ZeroVector;
	auto AlwaysClear = [](const FVector&, const FVector&, TArray<FVector>&) { return ELeg::Clear; };
	auto AlwaysUnknown = [](const FVector&, const FVector&, TArray<FVector>&) { return ELeg::Unknown; };

	// 1) Kein Grobweg: nichts geschieht, keine Abfrage
	{
		TArray<FVector> Way = { FVector(10000.f, 0.f, 0.f) };
		int32 Refined = INDEX_NONE;
		int32 Queries = 0;
		Refine(Origin, Way, 0, Refined, FRefineParams(), [&](const FVector&, const FVector&, TArray<FVector>&) { ++Queries; return ELeg::Clear; });
		TestEqual(TEXT("ohne Grobweg keine Abfrage"), Queries, 0);
		TestEqual(TEXT("ohne Grobweg bleibt der Weg"), Way.Num(), 1);
	}

	// 2) Freie kurze Abschnitte: der Zeiger rueckt vor, die Liste bleibt, am Ende ist der Weg kein Grobweg mehr
	{
		TArray<FVector> Way = { FVector(5000.f, 0.f, 0.f), FVector(10000.f, 0.f, 0.f) };
		int32 Refined = 0;
		const int32 Changed = Refine(Origin, Way, 0, Refined, FRefineParams(), AlwaysClear);
		TestEqual(TEXT("frei: nichts geaendert"), Changed, 0);
		TestEqual(TEXT("frei: Liste unveraendert"), Way.Num(), 2);
		TestEqual(TEXT("frei: alles geprueft"), Refined, static_cast<int32>(INDEX_NONE));
	}

	// 3) Langer Abschnitt: wird geteilt (das Navmesh reicht nicht beliebig weit), und nur bis zur Vorausschau
	{
		TArray<FVector> Way = { FVector(100000.f, 0.f, 0.f) };	// 1 km
		int32 Refined = 0;
		FRefineParams Params;
		Refine(Origin, Way, 0, Refined, Params, AlwaysClear);
		TestTrue(TEXT("lang: Teilpunkte eingesetzt"), Way.Num() > 1);
		TestEqual(TEXT("lang: das Ziel bleibt das Ende"), Way.Last(), FVector(100000.f, 0.f, 0.f));
		TestEqual(TEXT("lang: erster Teilpunkt nach MaxLeg"), static_cast<float>(Way[0].X), Params.MaxLeg);
		TestTrue(TEXT("lang: nicht weiter als die Vorausschau geprueft"),
			Refined != INDEX_NONE && Way[Refined - 1].X <= Params.Lookahead + Params.MaxLeg);
		// Die Einheit rueckt vor: Es wird weiter geprueft
		const int32 Before = Way.Num();
		Refine(Way[0], Way, 1, Refined, Params, AlwaysClear);
		TestTrue(TEXT("lang: beim Vorruecken kommen Teilpunkte dazu"), Way.Num() > Before);
	}

	// 4) Versperrter Zwischenabschnitt: der Umweg ersetzt den Zwischenpunkt (der im Hindernis liegen kann)
	{
		TArray<FVector> Way = { FVector(5000.f, 0.f, 0.f), FVector(10000.f, 0.f, 0.f) };
		int32 Refined = 0;
		FRefineParams Params;
		Params.MaxQueries = 1;
		Refine(Origin, Way, 0, Refined, Params, [](const FVector&, const FVector&, TArray<FVector>& Out)
		{
			Out = { FVector(2500.f, 2000.f, 0.f), FVector(5000.f, 300.f, 0.f) };
			return ELeg::Detour;
		});
		TestEqual(TEXT("Umweg: zwei Punkte statt des Zwischenpunkts"), Way.Num(), 3);
		TestEqual(TEXT("Umweg: erster Punkt"), Way[0], FVector(2500.f, 2000.f, 0.f));
		TestEqual(TEXT("Umweg: Ende des Umwegs ersetzt den Zwischenpunkt"), Way[1], FVector(5000.f, 300.f, 0.f));
		TestEqual(TEXT("Umweg: das Ziel bleibt"), Way[2], FVector(10000.f, 0.f, 0.f));
		TestEqual(TEXT("Umweg: Zeiger hinter dem Umweg"), Refined, 2);
	}

	// 5) Versperrter letzter Abschnitt: das Ziel des Auftrags bleibt genau stehen
	{
		TArray<FVector> Way = { FVector(5000.f, 0.f, 0.f) };
		int32 Refined = 0;
		Refine(Origin, Way, 0, Refined, FRefineParams(), [](const FVector&, const FVector&, TArray<FVector>& Out)
		{
			Out = { FVector(2500.f, 2000.f, 0.f), FVector(4990.f, 10.f, 0.f) };
			return ELeg::Detour;
		});
		TestEqual(TEXT("letzter Abschnitt: Umweg davor, Ziel bleibt"), Way.Num(), 2);
		TestEqual(TEXT("letzter Abschnitt: Ziel unveraendert"), Way.Last(), FVector(5000.f, 0.f, 0.f));
		TestEqual(TEXT("letzter Abschnitt: alles geprueft"), Refined, static_cast<int32>(INDEX_NONE));
	}

	// 6) Noch kein Navmesh: nichts aendert sich, der Abschnitt bleibt ungeprueft und wird spaeter erneut versucht
	{
		TArray<FVector> Way = { FVector(5000.f, 0.f, 0.f), FVector(10000.f, 0.f, 0.f) };
		int32 Refined = 0;
		TestEqual(TEXT("unbekannt: nichts geaendert"), Refine(Origin, Way, 0, Refined, FRefineParams(), AlwaysUnknown), 0);
		TestEqual(TEXT("unbekannt: Zeiger bleibt"), Refined, 0);
		TestEqual(TEXT("unbekannt: Liste bleibt"), Way.Num(), 2);
		// spaeter steht das Navmesh
		Refine(Origin, Way, 0, Refined, FRefineParams(), AlwaysClear);
		TestEqual(TEXT("unbekannt: spaeter geprueft"), Refined, static_cast<int32>(INDEX_NONE));
	}

	// 7) Die Einheit ist am Zeiger vorbei (Wegpunkte schon abgelaufen): geprueft wird ab der Einheit
	{
		TArray<FVector> Way = { FVector(5000.f, 0.f, 0.f), FVector(10000.f, 0.f, 0.f), FVector(15000.f, 0.f, 0.f) };
		int32 Refined = 0;
		FVector AskedFrom = FVector::ZeroVector;
		FRefineParams Params;
		Params.MaxQueries = 1;
		const FVector Here(9000.f, 0.f, 0.f);
		Refine(Here, Way, 1, Refined, Params, [&](const FVector& From, const FVector&, TArray<FVector>&) { AskedFrom = From; return ELeg::Clear; });
		TestEqual(TEXT("vorbei: Abfrage ab der Einheit"), AskedFrom, Here);
		TestEqual(TEXT("vorbei: Zeiger hinter dem naechsten Wegpunkt"), Refined, 2);
	}
	return true;
}

#endif
