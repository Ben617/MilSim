#include "Misc/AutomationTest.h"
#include "MilPerception.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel TA (TA-M1): Sichtbarkeit eines Fahrzeugs als Ziel - Silhouette und Staub
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCamouflageSignatureTest, "MilSim.Core.Camouflage.Signature",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCamouflageSignatureTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	const float Tank = VehicleSilhouetteFactor(FVector(770.f, 375.f, 300.f));
	const float Jeep = VehicleSilhouetteFactor(FVector(490.f, 220.f, 190.f));
	const float Truck = VehicleSilhouetteFactor(FVector(1030.f, 255.f, 330.f));
	AddInfo(FString::Printf(TEXT("Silhouette: Kampfpanzer %.2f, Gelaendewagen %.2f, Lkw 8x8 %.2f"), Tank, Jeep, Truck));
	TestTrue(TEXT("Kampfpanzer groesser als die Bezugsgroesse (etwa 1,3)"), Tank > 1.25f && Tank < 1.4f);
	TestTrue(TEXT("Gelaendewagen kleiner (etwa 0,8)"), Jeep > 0.75f && Jeep < 0.9f);
	TestTrue(TEXT("Lkw zwischen beiden"), Truck > Jeep && Truck < Tank);
	TestEqual(TEXT("Kleinstwert"), VehicleSilhouetteFactor(FVector(40.f, 40.f, 20.f)), MinSilhouetteFactor);
	TestEqual(TEXT("Hoechstwert"), VehicleSilhouetteFactor(FVector(1500.f, 800.f, 800.f)), MaxSilhouetteFactor);
	TestEqual(TEXT("Staub bei schneller Fahrt im Gelaende"), DustFactor(800.f, false, 0.f), DustSignatureFactor);
	TestEqual(TEXT("kein Staub auf der Strasse"), DustFactor(800.f, true, 0.f), 1.f);
	TestEqual(TEXT("kein Staub bei langsamer Fahrt"), DustFactor(300.f, false, 0.f), 1.f);
	TestEqual(TEXT("kein Staub bei Regen"), DustFactor(800.f, false, 0.6f), 1.f);
	// Wirkung auf die Erkennungsreichweite: ein Gelaendewagen wird spaeter entdeckt als ein Kampfpanzer
	FMilPerceptionParams Params;
	TestTrue(TEXT("Gelaendewagen spaeter entdeckt"), DetectionRange(50000.f, Jeep, false, false, Params) < DetectionRange(50000.f, Tank, false, false, Params));
	return true;
}

// TA-M2: Tarnstufen aus der Tarnarbeit, Wirkung im Stand und in Fahrt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCamouflageLevelTest, "MilSim.Core.Camouflage.Levels",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCamouflageLevelTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	TestTrue(TEXT("ohne Arbeit keine Tarnung"), CamoLevel(0.f) == EMilCamoLevel::None);
	TestTrue(TEXT("nach 2 min behelfsmaessig"), CamoLevel(MakeshiftCamoSeconds) == EMilCamoLevel::Makeshift);
	TestTrue(TEXT("nach 5 min Tarnnetz"), CamoLevel(NetCamoSeconds) == EMilCamoLevel::Net);
	TestEqual(TEXT("ungetarnt 1,0"), CamoFactor(EMilCamoLevel::None, false), 1.f);
	TestEqual(TEXT("Tarnnetz im Stand"), CamoFactor(EMilCamoLevel::Net, false), NetCamoFactor);
	TestEqual(TEXT("in Fahrt nur noch Zweige"), CamoFactor(EMilCamoLevel::Net, true), MakeshiftMovingFactor);
	TestTrue(TEXT("Netz besser als Zweige"), CamoFactor(EMilCamoLevel::Net, false) < CamoFactor(EMilCamoLevel::Makeshift, false));
	return true;
}

// TA-M3: Wald zwischen Beobachter und Ziel (Bodenkarte entlang der Sichtlinie)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCamouflageForestTest, "MilSim.Core.Camouflage.Forest",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCamouflageForestTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	// Waldstreifen von X = 100 m bis 200 m
	auto Strip = [](const FVector& P) { return P.X >= 10000.f && P.X <= 20000.f; };
	const float Through = ForestBetweenCm(Strip, FVector(0.f), FVector(30000.f, 0.f, 0.f));
	const float Edge = ForestBetweenCm(Strip, FVector(0.f), FVector(10200.f, 0.f, 0.f));
	const float Inside = ForestBetweenCm(Strip, FVector(0.f), FVector(13000.f, 0.f, 0.f));
	AddInfo(FString::Printf(TEXT("Wald dazwischen: durch den Streifen %.0f m, Ziel am Waldrand %.0f m, Ziel 30 m im Wald %.0f m"),
		Through / 100.f, Edge / 100.f, Inside / 100.f));
	TestTrue(TEXT("durch 100 m Wald verdeckt"), Through > ForestBlockCm);
	TestTrue(TEXT("Ziel am Waldrand sichtbar"), Edge < ForestBlockCm);
	TestTrue(TEXT("Ziel 30 m im Wald noch sichtbar (nur schlechter)"), Inside < ForestBlockCm);
	TestTrue(TEXT("Ziel 80 m im Wald verdeckt"), ForestBetweenCm(Strip, FVector(0.f), FVector(18000.f, 0.f, 0.f)) > ForestBlockCm);
	TestTrue(TEXT("Ziel im Wald schlechter zu sehen"), ForestTargetFactor < 0.5f);
	return true;
}

// TA-M5: Entdeckt, erkannt, identifiziert - nach Entfernung, Beobachtungsdauer; die Stufe faellt nicht zurueck
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCamouflageContactLevelTest, "MilSim.Core.Camouflage.ContactLevels",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCamouflageContactLevelTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	TestTrue(TEXT("am Rand der Reichweite nur entdeckt"), ContactLevelFor(0.9f, 0.f) == EMilContactLevel::Detected);
	TestTrue(TEXT("halbe Reichweite: erkannt"), ContactLevelFor(0.45f, 0.f) == EMilContactLevel::Recognized);
	TestTrue(TEXT("Viertel: identifiziert"), ContactLevelFor(0.2f, 0.f) == EMilContactLevel::Identified);
	TestTrue(TEXT("laenger beobachtet: weiter identifiziert"), ContactLevelFor(0.35f, 20.f) == EMilContactLevel::Identified);

	FMilContactList List;
	const FMilVehicleId V(7);
	List.ReportVehicleSeen(V, FVector::ZeroVector, 1.0, 0.9f);
	TestEqual(TEXT("erste Sichtung weit weg: entdeckt"), static_cast<int32>(List.FindVehicle(V)->Level), 0);
	List.ReportVehicleSeen(V, FVector::ZeroVector, 4.0, 0.45f);
	TestEqual(TEXT("naeher: erkannt"), static_cast<int32>(List.FindVehicle(V)->Level), 1);
	List.ReportVehicleSeen(V, FVector::ZeroVector, 7.0, 0.9f);
	TestEqual(TEXT("wieder weiter weg: bleibt erkannt"), static_cast<int32>(List.FindVehicle(V)->Level), 1);
	for (double T = 10.0; T <= 25.0; T += 3.0)
	{
		List.ReportVehicleSeen(V, FVector::ZeroVector, T, 0.35f);
	}
	TestEqual(TEXT("laenger beobachtet: identifiziert"), static_cast<int32>(List.FindVehicle(V)->Level), 2);
	List.ReportSeen(FMilUnitId(3), FVector::ZeroVector, 1.0);
	TestEqual(TEXT("Meldung ohne Verhaeltnis (Beschuss, Leuchtpatrone): identifiziert"), static_cast<int32>(List.Find(FMilUnitId(3))->Level), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCamouflageEnemyModelTest, "MilSim.Core.Camouflage.EnemyModel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCamouflageEnemyModelTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	FMilContactList List;
	const FMilVehicleId V(7);
	TestFalse(TEXT("ohne Kontakt kein Modell"), ShowEnemyModel(List.FindVehicle(V), 1.0));
	List.ReportVehicleSeen(V, FVector::ZeroVector, 1.0, 0.9f);
	TestFalse(TEXT("nur entdeckt: kein Modell"), ShowEnemyModel(List.FindVehicle(V), 1.0));
	List.ReportVehicleSeen(V, FVector::ZeroVector, 2.0, 0.45f);
	TestTrue(TEXT("erkannt: Modell"), ShowEnemyModel(List.FindVehicle(V), 2.0));
	TestTrue(TEXT("kurz aus der Sicht: Modell bleibt"), ShowEnemyModel(List.FindVehicle(V), 2.0 + ModelHoldSeconds - 1.0));
	TestFalse(TEXT("laenger nicht gesehen: Modell weg"), ShowEnemyModel(List.FindVehicle(V), 2.0 + ModelHoldSeconds + 1.0));
	List.ReportHeard(FMilUnitId(4), FVector::ZeroVector, 500.f, 3.0, 5.0);
	TestFalse(TEXT("nur gehoert: kein Modell"), ShowEnemyModel(List.Find(FMilUnitId(4)), 3.0));
	return true;
}

#endif
