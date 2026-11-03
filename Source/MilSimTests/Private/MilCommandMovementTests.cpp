#include "Misc/AutomationTest.h"
#include <limits>
#include "MilCommandTypes.h"
#include "MilFormation.h"
#include "MilGameplayTags.h"
#include "MilMovement.h"
#include "MilUnitStore.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilCmdTest
{
	static FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name), true); }

	static FMilUnitId AddUnit(FMilUnitStore& Store, const FVector& Location, const TCHAR* Faction)
	{
		FMilUnitSpawnParams Params;
		Params.Location = Location;
		Params.Faction = Tag(Faction);
		return Store.Add(FPrimaryAssetId(), FMilUnitStats(), Params);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommandValidateTest, "MilSim.Core.Commands.Validate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCommandValidateTest::RunTest(const FString& Parameters)
{
	using namespace MilCmdTest;
	FMilUnitStore Store;
	const FMilUnitId Blue1 = AddUnit(Store, FVector::ZeroVector, TEXT("MilSim.Faction.Blue"));
	const FMilUnitId Blue2 = AddUnit(Store, FVector::ZeroVector, TEXT("MilSim.Faction.Blue"));
	const FMilUnitId Red = AddUnit(Store, FVector::ZeroVector, TEXT("MilSim.Faction.Red"));

	FMilCommandRequest Request;
	Request.IssuerFaction = Tag(TEXT("MilSim.Faction.Blue"));
	Request.CommandType = MilSimTags::Command_Move;
	Request.Units = { Blue1, Red, Blue2, Blue1, FMilUnitId(999) };
	Request.TargetLocation = FVector(1000, 0, 0);

	TArray<FMilUnitId> Units;
	TestEqual(TEXT("Gueltig"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::None);
	TestEqual(TEXT("Nur eigene, existierende, eindeutige"), Units.Num(), 2);
	TestEqual(TEXT("Reihenfolge erhalten"), Units[0], Blue1);

	Request.Units = { Red };
	TestEqual(TEXT("Nur fremde Einheiten"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::NoUnits);

	Request.Units = { Blue1 };
	Request.CommandType = Tag(TEXT("MilSim.Echelon.Squad"));
	TestEqual(TEXT("Unbekannter Typ"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::UnknownType);

	Request.CommandType = MilSimTags::Command_Move;
	Request.TargetLocation = FVector(std::numeric_limits<double>::quiet_NaN(), 0, 0);
	TestEqual(TEXT("Ungueltiges Ziel"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::InvalidTarget);

	Request.CommandType = MilSimTags::Command_Stop;
	TestEqual(TEXT("Stopp braucht kein Ziel"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationTest, "MilSim.Core.Commands.Formation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;

	TestEqual(TEXT("28 Einheiten -> 8 Spalten"), ComputeBlockLayout(28).Columns, 8);
	TestEqual(TEXT("28 Einheiten -> 4 Reihen"), ComputeBlockLayout(28).Rows, 4);
	TestEqual(TEXT("1 Einheit -> 1x1"), ComputeBlockLayout(1).Columns, 1);

	// Plaetze: Anzahl, zentriert, Abstand
	TArray<FVector> Slots;
	ComputeBlockSlots(9, FVector(1000, 500, 0), 0.f, 200.f, Slots);
	TestEqual(TEXT("Anzahl Plaetze"), Slots.Num(), 9);
	FVector Sum = FVector::ZeroVector;
	for (const FVector& Slot : Slots) { Sum += Slot; }
	const FVector Mean = Sum / 9;
	TestTrue(TEXT("Seitlich zentriert"), FMath::IsNearlyEqual(Mean.Y, 500.0, 0.5));
	TestTrue(TEXT("Nach vorn hoechstens halber Abstand verschoben"), FMath::Abs(Mean.X - 1000.0) <= 100.0);
	float MinDist = TNumericLimits<float>::Max();
	for (int32 a = 0; a < Slots.Num(); ++a)
		for (int32 b = a + 1; b < Slots.Num(); ++b)
			MinDist = FMath::Min(MinDist, static_cast<float>(FVector::Dist(Slots[a], Slots[b])));
	TestTrue(TEXT("Mindestabstand eingehalten"), MinDist >= 199.f);
	TestTrue(TEXT("Erste Reihe liegt vorne (+X bei Yaw 0)"), Slots[0].X > Slots.Last().X);

	// Zuordnung: links bleibt links, vorne bleibt vorne
	const TArray<FMilUnitId> Units = { FMilUnitId(1), FMilUnitId(2), FMilUnitId(3), FMilUnitId(4) };
	const TArray<FVector> Locations = { FVector(0, 100, 0), FVector(0, -100, 0), FVector(-300, 100, 0), FVector(-300, -100, 0) };
	TArray<int32> SlotIndex;
	AssignUnitsToSlots(Units, Locations, 0.f, 2, SlotIndex);
	TestEqual(TEXT("vorne links -> Platz 0"), SlotIndex[1], 0);
	TestEqual(TEXT("vorne rechts -> Platz 1"), SlotIndex[0], 1);
	TestEqual(TEXT("hinten links -> Platz 2"), SlotIndex[3], 2);
	TestEqual(TEXT("hinten rechts -> Platz 3"), SlotIndex[2], 3);

	TArray<int32> Again;
	AssignUnitsToSlots(Units, Locations, 0.f, 2, Again);
	TestEqual(TEXT("Deterministisch"), Again, SlotIndex);

	// Gruppenplan
	FMilUnitStore Store;
	TArray<FMilUnitId> StoreUnits;
	for (int32 i = 0; i < 6; ++i)
	{
		FMilUnitSpawnParams Params;
		Params.Location = FVector(0, i * 100.f, 0);
		StoreUnits.Add(Store.Add(FPrimaryAssetId(), FMilUnitStats(), Params));
	}
	const FGroupMovePlan Plan = PlanGroupMove(Store, StoreUnits, FVector(0, 250, 0) + FVector(5000, 0, 0), 200.f);
	TestEqual(TEXT("Ein Ziel je Einheit"), Plan.Goals.Num(), 6);
	TestTrue(TEXT("Blickrichtung zum Ziel (+X)"), FMath::IsNearlyEqual(Plan.FacingYaw, 0.f, 1.f));
	TSet<FIntPoint> Unique;
	for (const FMoveGoal& Goal : Plan.Goals) { Unique.Add(FIntPoint(FMath::RoundToInt(Goal.Goal.X), FMath::RoundToInt(Goal.Goal.Y))); }
	TestEqual(TEXT("Alle Ziele verschieden"), Unique.Num(), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMovementStepTest, "MilSim.Core.Movement.Step",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMovementStepTest::RunTest(const FString& Parameters)
{
	TArray<FMilUnitTransform> Transforms; Transforms.SetNum(2);
	TArray<FMilUnitMovement> Movements; Movements.SetNum(2);
	TArray<FMilUnitOrderState> Orders; Orders.SetNum(2);
	TArray<FMilUnitPath> Paths; Paths.SetNum(2);

	// Einheit 0: zwei Wegpunkte, 100 cm/s; Einheit 1: ohne Pfad
	Paths[0].Waypoints = { FVector(100, 0, 0), FVector(100, 100, 0) };
	Movements[0].DesiredSpeed = 100.f;
	Orders[0].State = MilSimTags::UnitState_Moving;
	Transforms[1].Location = FVector(5, 5, 0);

	TArray<int32> Finished;
	const MilSim::Movement::FStepParams Params;
	MilSim::Movement::Step(Transforms, Movements, Orders, Paths, 0.5f, Params, Finished);
	TestTrue(TEXT("Halber Weg zum ersten Punkt"), Transforms[0].Location.Equals(FVector(50, 0, 0), 0.01f));
	TestTrue(TEXT("Geschwindigkeit gesetzt"), Movements[0].Velocity.Equals(FVector(100, 0, 0), 0.01f));
	TestTrue(TEXT("Einheit ohne Pfad unberuehrt"), Transforms[1].Location.Equals(FVector(5, 5, 0)));
	TestEqual(TEXT("Noch niemand fertig"), Finished.Num(), 0);

	// Ueber die Ecke: Restweg wird auf den naechsten Abschnitt uebertragen
	MilSim::Movement::Step(Transforms, Movements, Orders, Paths, 1.0f, Params, Finished);
	TestTrue(TEXT("Um die Ecke ohne Verlust"), Transforms[0].Location.Equals(FVector(100, 50, 0), 0.01f));

	// Ankunft ohne Ueberschiessen
	MilSim::Movement::Step(Transforms, Movements, Orders, Paths, 10.0f, Params, Finished);
	TestTrue(TEXT("Exakt am Ziel"), Transforms[0].Location.Equals(FVector(100, 100, 0), 0.01f));
	TestEqual(TEXT("Als fertig gemeldet"), Finished.Num(), 1);
	TestEqual(TEXT("Index der fertigen Einheit"), Finished[0], 0);
	TestEqual(TEXT("Zustand Idle"), Orders[0].State, MilSimTags::UnitState_Idle.GetTag());
	TestTrue(TEXT("Stillstand"), Movements[0].Velocity.IsZero() && Movements[0].DesiredSpeed == 0.f);
	TestFalse(TEXT("Pfad geleert"), Paths[0].HasRemainingWaypoints());

	// Kein weiterer Abschluss in Folgeschritten
	Finished.Reset();
	MilSim::Movement::Step(Transforms, Movements, Orders, Paths, 1.0f, Params, Finished);
	TestEqual(TEXT("Keine doppelte Meldung"), Finished.Num(), 0);

	// Befohlene Blickrichtung am Ziel (Spieltest-Befund S4-4, 2026-11-03: "die Ausrichtung der Einheiten
	// stimmt nicht"). Die Einheit kam aus Richtung Norden an und schaut dorthin; befohlen war aber Osten.
	Transforms[0].Yaw = 90.f;
	Orders[0].TargetYaw = 0.f;
	Orders[0].bHasTargetYaw = true;
	MilSim::Movement::Step(Transforms, Movements, Orders, Paths, 0.1f, Params, Finished);
	TestTrue(TEXT("dreht sich zur befohlenen Richtung, aber nicht sprunghaft"),
		Transforms[0].Yaw < 90.f && Transforms[0].Yaw > 0.f && Orders[0].bHasTargetYaw);
	MilSim::Movement::Step(Transforms, Movements, Orders, Paths, 10.0f, Params, Finished);
	TestTrue(FString::Printf(TEXT("steht in der befohlenen Richtung (%.1f Grad)"), Transforms[0].Yaw),
		FMath::IsNearlyEqual(Transforms[0].Yaw, 0.f, 0.01f));
	TestFalse(TEXT("danach dreht sie nicht weiter"), Orders[0].bHasTargetYaw);
	Transforms[0].Yaw = 45.f;	// von Hand gedreht (z. B. Gefecht) - ohne Auftrag bleibt es dabei
	MilSim::Movement::Step(Transforms, Movements, Orders, Paths, 1.0f, Params, Finished);
	TestTrue(TEXT("ohne befohlene Richtung bleibt die Blickrichtung"), FMath::IsNearlyEqual(Transforms[0].Yaw, 45.f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
