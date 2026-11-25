#include "Misc/AutomationTest.h"
#include "MilPerception.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel NA (docs/CONCEPT_NIGHT.md)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNightDeviceTest, "MilSim.Core.Night.Devices",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilNightDeviceTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	// NA-M1: je Stufe nachts weiter, am Tag gleich
	const float None = DeviceConditionFactor(EMilNightDevice::None, 2.f, 0.f, 0.f);
	const float Intensifier = DeviceConditionFactor(EMilNightDevice::Intensifier, 2.f, 0.f, 0.f);
	const float Thermal = DeviceConditionFactor(EMilNightDevice::Thermal, 2.f, 0.f, 0.f);
	AddInfo(FString::Printf(TEXT("Nacht: ohne %.2f, Restlicht %.2f, Waermebild %.2f"), None, Intensifier, Thermal));
	TestTrue(TEXT("nachts: ohne Geraet < Restlichtverstaerker < Waermebild"), None < Intensifier && Intensifier < Thermal);
	TestEqual(TEXT("ohne Geraet wie bisher"), None, ConditionFactor(2.f, 0.f, 0.f, false));
	TestEqual(TEXT("Waermebild wie bisher (AU-M3)"), Thermal, ConditionFactor(2.f, 0.f, 0.f, true));
	TestEqual(TEXT("mittags: Restlicht wie ohne"), DeviceConditionFactor(EMilNightDevice::Intensifier, 12.f, 0.f, 0.f),
		DeviceConditionFactor(EMilNightDevice::None, 12.f, 0.f, 0.f));
	// Nebel: Restlichtverstaerker hilft nicht, Waermebild schon
	TestTrue(TEXT("Nebel am Tag: Waermebild besser als Restlicht"),
		DeviceConditionFactor(EMilNightDevice::Thermal, 12.f, 0.f, 1.f) > DeviceConditionFactor(EMilNightDevice::Intensifier, 12.f, 0.f, 1.f));
	// Stufen am Kontakt: nachts mit Restlichtverstaerker spaeter erkennen
	TestEqual(TEXT("Tag: kein Abschlag"), NightOpticsFactor(EMilNightDevice::Intensifier, 12.f), 1.f);
	TestEqual(TEXT("Nacht, Restlicht: Abschlag"), NightOpticsFactor(EMilNightDevice::Intensifier, 2.f), IntensifierIdentifyFactor);
	TestEqual(TEXT("Nacht, Waermebild: kein Abschlag"), NightOpticsFactor(EMilNightDevice::Thermal, 2.f), 1.f);
	TestTrue(TEXT("bessere Stufe"), BetterDevice(EMilNightDevice::Intensifier, EMilNightDevice::Thermal) == EMilNightDevice::Thermal);
	TestTrue(TEXT("Vorgabe Restlichtverstaerker"), FMilPerceptionParams().NightDevice == EMilNightDevice::Intensifier);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNightHeatTest, "MilSim.Core.Night.Heat",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilNightHeatTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	// NA-M2: warm nach Fahrt, kuehlt im Stand
	float Heat = 0.f;
	for (int32 s = 0; s < 120 * 20; ++s)
	{
		Heat = StepHeat(Heat, true, true, 0.05f);
	}
	TestTrue(TEXT("nach 2 min Fahrt fast heiss"), Heat > 0.85f);
	const float Hot = Heat;
	for (int32 s = 0; s < 600 * 20; ++s)
	{
		Heat = StepHeat(Heat, false, false, 0.05f);
	}
	AddInfo(FString::Printf(TEXT("heiss %.2f, nach 10 min Stand ohne Motor %.2f"), Hot, Heat));
	TestTrue(TEXT("nach 10 min Stand weitgehend kalt"), Heat < 0.15f);
	TestEqual(TEXT("Schrittweite egal"), StepHeat(0.f, true, true, 1.f), StepHeat(StepHeat(0.f, true, true, 0.5f), true, true, 0.5f), 1e-4f);
	// Wirkung im Waermebild: das warme Fahrzeug weiter als das kalte
	TestTrue(TEXT("warm weiter als kalt"), ThermalSignatureFactor(1.f) > 2.f * ThermalSignatureFactor(0.f));
	// Tarnnetz: gewoehnlich kaum, Mehrspektral halbiert, in Fahrt nichts
	TestTrue(TEXT("gewoehnliches Netz hilft im Waermebild kaum"), ThermalCamoFactor(EMilCamoLevel::Net, false, false) > CamoFactor(EMilCamoLevel::Net, false));
	TestEqual(TEXT("Mehrspektral-Netz"), ThermalCamoFactor(EMilCamoLevel::Net, false, true), MultispectralNetFactor);
	TestEqual(TEXT("in Fahrt kein Netz"), ThermalCamoFactor(EMilCamoLevel::Net, true, true), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNightMovementTest, "MilSim.Core.Night.Movement",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilNightMovementTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	// NA-M4: am Tag keine Bremse, nachts ohne Geraet staerker als mit
	TestEqual(TEXT("Tag"), NightSpeedFactor(EMilNightDevice::None, 12.f), 1.f);
	TestEqual(TEXT("Nacht ohne Geraet"), NightSpeedFactor(EMilNightDevice::None, 2.f), NoDeviceNightSpeedFactor);
	TestEqual(TEXT("Nacht mit Restlichtverstaerker"), NightSpeedFactor(EMilNightDevice::Intensifier, 2.f), DeviceNightSpeedFactor);
	TestTrue(TEXT("Daemmerung dazwischen"), NightSpeedFactor(EMilNightDevice::None, 18.f) > NoDeviceNightSpeedFactor
		&& NightSpeedFactor(EMilNightDevice::None, 18.f) < 1.f);
	TestEqual(TEXT("Dunkelheit Tag 0"), Darkness(12.f), 0.f);
	TestEqual(TEXT("Dunkelheit Nacht 1"), Darkness(2.f), 1.f);
	// NA-M3: Muendungsfeuer hebt die Dunkelheit auf, nicht den Nebel
	TestEqual(TEXT("feuernd nachts wie am Tag"), RevealedCondition(DeviceConditionFactor(EMilNightDevice::None, 2.f, 0.f, 0.f), WeatherFactor(0.f, 0.f)), 1.f);
	// NA-M5: bessere Nachtsicht senkt die noetige Ueberlegenheit, am Tag nicht
	TestTrue(TEXT("NightAttack: Waermebild-Verband greift nachts frueher an"), NightAttackRatioFactor(0.85f, 0.6f, 2.f) < 1.f);
	TestEqual(TEXT("NightAttack: am Tag unveraendert"), NightAttackRatioFactor(0.85f, 0.6f, 12.f), 1.f);
	TestTrue(TEXT("NightAttack: schlechtere Nachtsicht vorsichtiger"), NightAttackRatioFactor(0.35f, 0.6f, 2.f) > 1.f);
	TestTrue(TEXT("Nebel bleibt"), RevealedCondition(DeviceConditionFactor(EMilNightDevice::None, 2.f, 0.f, 1.f), WeatherFactor(0.f, 1.f)) < 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNightRestTest, "MilSim.Core.Night.Generations",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// NA-Rest: Waermebildgenerationen und engere Formation bei Dunkelheit
bool FMilNightRestTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	TestEqual(TEXT("Generation 2 ist der Bezug"), ThermalGenerationFactor(2), 1.f);
	TestTrue(TEXT("alt < Bezug < neu"), ThermalGenerationFactor(1) < 1.f && ThermalGenerationFactor(3) > 1.f);
	TestEqual(TEXT("Tag: keine Wirkung der Generation"), NightGenerationFactor(EMilNightDevice::Thermal, 1, 12.f), 1.f);
	TestEqual(TEXT("Nacht: Generation 1"), NightGenerationFactor(EMilNightDevice::Thermal, 1, 2.f), ThermalGen1Factor);
	TestEqual(TEXT("Restlichtverstaerker: keine Generation"), NightGenerationFactor(EMilNightDevice::Intensifier, 3, 2.f), 1.f);
	TestEqual(TEXT("Vorgabe Generation 2"), static_cast<int32>(FMilPerceptionParams().ThermalGeneration), 2);
	TestEqual(TEXT("Formation am Tag unveraendert"), NightFormationSpacingFactor(12.f), 1.f);
	TestEqual(TEXT("Formation nachts enger"), NightFormationSpacingFactor(2.f), NightSpacingFactor);
	return true;
}

#endif
