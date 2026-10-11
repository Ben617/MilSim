#include "Misc/AutomationTest.h"
#include "MilRepresentationLOD.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRepresentationLODTest, "MilSim.Core.RepresentationLOD.Levels",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilRepresentationLODTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::RepresentationLOD;
	using L = EMilRepresentationLevel;

	FMilRepresentationLODParams Params;
	Params.ActorDistance = 1000.f;
	Params.HiddenDistance = 10000.f;
	Params.Hysteresis = 0.1f;
	Params.MaxActors = 100;

	// Abstand zum naechsten Betrachter
	const FVector Viewers[] = { FVector(0.f), FVector(1000.f, 0.f, 0.f) };
	TestEqual(TEXT("Naechster Betrachter"), DistanceToNearestViewer(FVector(900.f, 0.f, 0.f), Viewers), 100.f);
	TestEqual(TEXT("Kein Betrachter -> unendlich fern"), DistanceToNearestViewer(FVector(0.f), {}), TNumericLimits<float>::Max());

	// Stufen aus Abstaenden (Ausgang: alles verborgen)
	{
		const float D[] = { 100.f, 5000.f, 20000.f };
		L Levels[] = { L::Hidden, L::Hidden, L::Hidden };
		ComputeLevels(D, Params, Levels);
		TestTrue(TEXT("nah -> Actor"), Levels[0] == L::Actor);
		TestTrue(TEXT("mittel -> Instanz"), Levels[1] == L::Instanced);
		TestTrue(TEXT("fern -> verborgen"), Levels[2] == L::Hidden);
	}

	// Hysterese: 1050 cm haelt einen bestehenden Actor (Grenze 1100), wird aber aus Instanz nicht zum Actor (Grenze 900)
	{
		const float D[] = { 1050.f, 1050.f, 950.f, 950.f };
		L Levels[] = { L::Actor, L::Instanced, L::Actor, L::Instanced };
		ComputeLevels(D, Params, Levels);
		TestTrue(TEXT("Actor bleibt innerhalb der Huelle"), Levels[0] == L::Actor);
		TestTrue(TEXT("Instanz wird in der Huelle nicht zum Actor"), Levels[1] == L::Instanced);
		TestTrue(TEXT("Actor bleibt"), Levels[2] == L::Actor);
		TestTrue(TEXT("Instanz bleibt bis zur inneren Grenze"), Levels[3] == L::Instanced);

		const float Far[] = { 10500.f, 10500.f };
		L FarLevels[] = { L::Instanced, L::Hidden };
		ComputeLevels(Far, Params, FarLevels);
		TestTrue(TEXT("Instanz bleibt bis zur aeusseren Verbergen-Grenze"), FarLevels[0] == L::Instanced);
		TestTrue(TEXT("Verborgen bleibt verborgen in der Huelle"), FarLevels[1] == L::Hidden);
	}

	// Obergrenze: die naechsten bleiben Actor, deterministisch
	{
		Params.MaxActors = 2;
		const float D[] = { 500.f, 100.f, 300.f, 300.f };
		L Levels[] = { L::Hidden, L::Hidden, L::Hidden, L::Hidden };
		ComputeLevels(D, Params, Levels);
		TestTrue(TEXT("naechster ist Actor"), Levels[1] == L::Actor);
		TestTrue(TEXT("Gleichstand: kleinerer Index gewinnt"), Levels[2] == L::Actor && Levels[3] == L::Instanced);
		TestTrue(TEXT("fernster Kandidat wird Instanz"), Levels[0] == L::Instanced);

		// Bisherige Actors leicht bevorzugt (kein Flackern an der Obergrenze)
		const float D2[] = { 310.f, 100.f, 300.f };
		L Levels2[] = { L::Actor, L::Actor, L::Instanced };
		ComputeLevels(D2, Params, Levels2);
		TestTrue(TEXT("bisheriger Actor bleibt trotz knapp naeherem Neuling"), Levels2[0] == L::Actor && Levels2[2] == L::Instanced);

		Params.MaxActors = 0;
		L Levels3[] = { L::Actor, L::Actor, L::Actor };
		ComputeLevels(D2, Params, Levels3);
		TestTrue(TEXT("Obergrenze 0 -> keine Actors"), Levels3[0] == L::Instanced && Levels3[1] == L::Instanced && Levels3[2] == L::Instanced);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
