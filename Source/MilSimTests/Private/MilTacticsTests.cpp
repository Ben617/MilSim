#include "Misc/AutomationTest.h"
#include "MilGameplayTags.h"
#include "MilTactics.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticsTest, "MilSim.Core.Tactics.Decompose",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilTacticsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Tactics;
	// Drei Gruppen nebeneinander (Y), Ziel 100 m voraus (+X); Gruppe 1 steht etwas weiter hinten
	const FMilTacticalChild Children[] = {
		{ FMilOrgId(1), FVector(-500.f, -3000.f, 0.f) },
		{ FMilOrgId(2), FVector(0.f, 0.f, 0.f) },
		{ FMilOrgId(3), FVector(0.f, 3000.f, 0.f) },
	};
	const FVector Parent(0.f, 0.f, 0.f);
	const FVector Target(10000.f, 0.f, 0.f);

	// Angriff: 1 Unterstuetzung, Rest vorgehen
	FMilDoctrineTask Support;
	Support.Role = EMilTaskRole::SupportByFire;
	Support.Count = 1;
	Support.OrderType = MilSimTags::Command_Defend;
	Support.bRequired = false;
	FMilDoctrineTask Maneuver;
	Maneuver.Role = EMilTaskRole::Maneuver;
	Maneuver.Count = -1;
	Maneuver.OrderType = MilSimTags::Command_Assault;
	TArray<FMilTacticalTask> Tasks;
	Decompose(Children, Parent, Target, { Support, Maneuver }, 2000.f, Tasks);
	if (!TestEqual(TEXT("Drei Teilauftraege"), Tasks.Num(), 3))
	{
		return false;
	}
	TestEqual(TEXT("Unterstuetzung: entfernteste Gruppe (1)"), Tasks[0].Org, FMilOrgId(1));
	TestTrue(TEXT("Unterstuetzung bleibt an ihrer Position, Verteidigen, nicht erforderlich"),
		Tasks[0].TargetLocation.Equals(Children[0].Center) && Tasks[0].OrderType == MilSimTags::Command_Defend && !Tasks[0].bRequired);
	// Vorgehen: Gruppe 2 (Mitte) links, Gruppe 3 (rechts) rechts; Ziele 20 m auseinander quer zur Richtung
	TestEqual(TEXT("Vorgehen links: Gruppe 2"), Tasks[1].Org, FMilOrgId(2));
	TestEqual(TEXT("Vorgehen rechts: Gruppe 3"), Tasks[2].Org, FMilOrgId(3));
	TestTrue(TEXT("Linkes Ziel 10 m links vom Ziel"), Tasks[1].TargetLocation.Equals(FVector(10000.f, -1000.f, 0.f), 1.f));
	TestTrue(TEXT("Rechtes Ziel 10 m rechts vom Ziel"), Tasks[2].TargetLocation.Equals(FVector(10000.f, 1000.f, 0.f), 1.f));
	TestTrue(TEXT("Vorgehen erforderlich, Typ Angreifen"), Tasks[1].bRequired && Tasks[2].OrderType == MilSimTags::Command_Assault);

	// Verteidigung: alle Abschnitte nebeneinander quer zur Front
	FMilDoctrineTask Sector;
	Sector.Role = EMilTaskRole::Sector;
	Sector.Count = -1;
	Sector.OrderType = MilSimTags::Command_Defend;
	Decompose(Children, Parent, Target, { Sector }, 3000.f, Tasks);
	TestEqual(TEXT("Drei Abschnitte"), Tasks.Num(), 3);
	TestTrue(TEXT("Abschnitte links/mitte/rechts nach Lage"), Tasks[0].Org == FMilOrgId(1) && Tasks[1].Org == FMilOrgId(2) && Tasks[2].Org == FMilOrgId(3));
	TestTrue(TEXT("Mittlerer Abschnitt auf dem Ziel"), Tasks[1].TargetLocation.Equals(Target, 1.f));
	TestTrue(TEXT("Aeussere Abschnitte 30 m seitlich"), Tasks[0].TargetLocation.Equals(FVector(10000.f, -3000.f, 0.f), 1.f) && Tasks[2].TargetLocation.Equals(FVector(10000.f, 3000.f, 0.f), 1.f));

	// Mehr Aufgaben als Unterverbaende
	Decompose(MakeArrayView(Children, 1), Parent, Target, { Support, Maneuver }, 2000.f, Tasks);
	TestEqual(TEXT("Ein Unterverband: nur Unterstuetzung"), Tasks.Num(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
