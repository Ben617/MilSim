#include "Misc/AutomationTest.h"
#include "MilContextCommand.h"
#include "MilGameplayTags.h"
#include "MilOrder.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilContextCommandTest, "MilSim.Core.Commands.ContextAndTraits",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilContextCommandTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Context;
	auto R = [](EMilContextTarget Target, bool bShift, bool bCtrl, bool bAlt)
	{
		FMilContextInput Input;
		Input.Target = Target;
		Input.bShift = bShift;
		Input.bCtrl = bCtrl;
		Input.bAlt = bAlt;
		return Resolve(Input);
	};

	TestFalse(TEXT("Kein Ziel -> ungueltig"), R(EMilContextTarget::None, false, false, false).bValid);
	TestTrue(TEXT("Boden -> Bewegen"), R(EMilContextTarget::Ground, false, false, false).CommandType == MilSimTags::Command_Move);
	TestTrue(TEXT("Boden + Shift -> schnell"), R(EMilContextTarget::Ground, true, false, false).CommandType == MilSimTags::Command_MoveFast);
	TestTrue(TEXT("Boden + Strg -> Angreifen"), R(EMilContextTarget::Ground, false, true, false).CommandType == MilSimTags::Command_Assault);
	TestTrue(TEXT("Boden + Alt -> Niederhalten (Feuer auf Ort, Taktikkapitel)"), R(EMilContextTarget::Ground, false, false, true).CommandType == MilSimTags::Command_Suppress);
	TestTrue(TEXT("Gegner + Alt -> Niederhalten"), R(EMilContextTarget::Enemy, false, false, true).CommandType == MilSimTags::Command_Suppress);
	TestTrue(TEXT("Strg hat Vorrang vor Shift"), R(EMilContextTarget::Ground, true, true, false).CommandType == MilSimTags::Command_Assault);
	TestTrue(TEXT("Freund wie Boden"), R(EMilContextTarget::Friendly, false, false, false).CommandType == MilSimTags::Command_Move);
	const FMilContextResult Fire = R(EMilContextTarget::Enemy, false, false, false);
	TestTrue(TEXT("Gegner -> Feuer auf Ziel, Zieleinheit"), Fire.CommandType == MilSimTags::Command_Attack && Fire.bUsesTargetUnit);
	const FMilContextResult Assault = R(EMilContextTarget::Enemy, false, true, false);
	TestTrue(TEXT("Gegner + Strg -> Angreifen auf die Einheit"), Assault.CommandType == MilSimTags::Command_Assault && Assault.bUsesTargetUnit);
	TestEqual(TEXT("Anzeigename"), FString(Assault.DisplayName), FString(TEXT("Angreifen")));
	// Gegnerisches Fahrzeug: dieselben Befehle wie gegen einen Soldaten, Ziel ist das Fahrzeug
	const FMilContextResult VehicleFire = R(EMilContextTarget::EnemyVehicle, false, false, false);
	TestTrue(TEXT("gegn. Fahrzeug -> Feuer auf Ziel, Zielfahrzeug"),
		VehicleFire.CommandType == MilSimTags::Command_Attack && VehicleFire.bUsesTargetVehicle && !VehicleFire.bUsesTargetUnit);
	TestTrue(TEXT("gegn. Fahrzeug + Strg -> Angreifen"),
		R(EMilContextTarget::EnemyVehicle, false, true, false).CommandType == MilSimTags::Command_Assault);
	TestTrue(TEXT("gegn. Fahrzeug + Alt -> Niederhalten"),
		R(EMilContextTarget::EnemyVehicle, false, false, true).CommandType == MilSimTags::Command_Suppress);
	TestTrue(TEXT("eigenes Fahrzeug bleibt Einsteigen"),
		R(EMilContextTarget::OwnVehicle, false, false, false).CommandType == MilSimTags::Command_Mount);

	using namespace MilSim::Orders;
	TestFalse(TEXT("Feuer auf Ziel ist Sofortbefehl"), GetTraits(MilSimTags::Command_Attack).bIsOrder);
	TestFalse(TEXT("Halt ist Sofortbefehl"), GetTraits(MilSimTags::Command_Stop).bIsOrder);
	const FMilOrderTypeTraits Defend = GetTraits(MilSimTags::Command_Defend);
	TestTrue(TEXT("Verteidigen: Marsch, dauerhaft, knien, Feuer frei"), Defend.bIsOrder && Defend.bMoves && Defend.bPersistent
		&& Defend.ArrivalPosture == MilSimTags::Posture_Kneeling && Defend.ROE == MilSimTags::ROE_FireAtWill);
	const FMilOrderTypeTraits Observe = GetTraits(MilSimTags::Command_Observe);
	TestTrue(TEXT("Beobachten: kein Marsch, haelt an, liegen, Feuer halten"), Observe.bIsOrder && !Observe.bMoves && Observe.bStopsMovement
		&& Observe.ArrivalPosture == MilSimTags::Posture_Prone && Observe.ROE == MilSimTags::ROE_HoldFire);
	TestTrue(TEXT("Halten: dauerhaft ohne Marsch"), GetTraits(MilSimTags::Command_Hold).bPersistent && !GetTraits(MilSimTags::Command_Hold).bMoves);
	TestTrue(TEXT("Angreifen: Marsch, Ziel fokussieren, nicht dauerhaft"), GetTraits(MilSimTags::Command_Assault).bFocusTargetUnit && !GetTraits(MilSimTags::Command_Assault).bPersistent);
	TestTrue(TEXT("Rueckzug: schnell"), GetTraits(MilSimTags::Command_Withdraw).bFast);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
