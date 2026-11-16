#include "Misc/AutomationTest.h"
#include "MilPerception.h"
#include "MilVehicleDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel AU (AU-M3): Sichtbedingungen mit und ohne Waermebild. Am Tag ohne Wetter gleich; nachts sieht der Beobachter
// mit Waermebild mehr als doppelt so weit, durch dichten Nebel deutlich weiter.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilThermalConditionTest, "MilSim.Core.Recon.ThermalCondition",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilThermalConditionTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	TestEqual(TEXT("Tag, klares Wetter: gleich"), ConditionFactor(12.f, 0.f, 0.f, true), ConditionFactor(12.f, 0.f, 0.f, false));
	TestEqual(TEXT("ohne Waermebild wie bisher (Tageszeit x Wetter)"), ConditionFactor(2.f, 0.5f, 0.5f, false),
		DaylightFactor(2.f) * WeatherFactor(0.5f, 0.5f));
	const float NightPlain = ConditionFactor(2.f, 0.f, 0.f, false);
	const float NightThermal = ConditionFactor(2.f, 0.f, 0.f, true);
	AddInfo(FString::Printf(TEXT("Nacht: ohne %.2f, mit Waermebild %.2f"), NightPlain, NightThermal));
	TestTrue(TEXT("nachts mit Waermebild mehr als doppelt so weit"), NightThermal > NightPlain * 2.f);
	const float FogPlain = ConditionFactor(12.f, 0.f, 1.f, false);
	const float FogThermal = ConditionFactor(12.f, 0.f, 1.f, true);
	AddInfo(FString::Printf(TEXT("dichter Nebel: ohne %.2f, mit Waermebild %.2f"), FogPlain, FogThermal));
	TestTrue(TEXT("im Nebel mit Waermebild deutlich weiter"), FogThermal > FogPlain * 2.5f);
	TestTrue(TEXT("nie besser als am klaren Tag"), FogThermal <= 1.f && NightThermal <= 1.f);
	return true;
}

// AU-M2/AU-M3: Spaehwagen Fennek aus den Realdaten - Waermebild an, Sensorkopf ausgefahren rund 3,3 m ueber Grund
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFennekDataTest, "MilSim.Game.Recon.FennekData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFennekDataTest::RunTest(const FString& Parameters)
{
	const UMilVehicleDefinition* Fennek = LoadObject<UMilVehicleDefinition>(nullptr,
		TEXT("/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_DEU_Fennek.DA_Vehicle_DEU_Fennek"));
	if (!TestNotNull(TEXT("Fennek vorhanden"), Fennek))
	{
		return false;
	}
	const float SensorHeight = Fennek->Dimensions.Z + Fennek->MastHeight;
	AddInfo(FString::Printf(TEXT("Fennek: Hoehe %.0f cm, Mast %.0f cm, Sensorkopf %.0f cm ueber Grund, Waermebild %s, Sichtweite %.0f m"),
		Fennek->Dimensions.Z, Fennek->MastHeight, SensorHeight, Fennek->bThermalSight ? TEXT("ja") : TEXT("nein"),
		Fennek->Perception.SightRange / 100.f));
	TestTrue(TEXT("Waermebild"), Fennek->bThermalSight);
	TestTrue(TEXT("Sensorkopf rund 3,3 m ueber Grund"), FMath::IsNearlyEqual(SensorHeight, 330.f, 15.f));
	TestTrue(TEXT("Rolle Aufklaerung"), Fennek->VehicleRole.ToString().EndsWith(TEXT("Recon")));
	return true;
}

#endif
