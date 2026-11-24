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

#endif
