#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilLeadership.h"
#include "MilOrganizationModel.h"
#include "MilSelection.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilLeadTest
{
	static FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name), true); }

	// Zug (Fuehrer P) -> Gruppe 1 (Fuehrer S1, Trupp 1: L1, R1, R2), Gruppe 2 (Fuehrer S2, Trupp 2: L2, R3)
	struct FTree
	{
		FMilOrganizationModel Model;
		FMilOrgId Plt, Sq1, Sq2, Ft1, Ft2;
		FMilUnitId P, S1, S2, L1, R1, R2, L2, R3;
		TMap<FMilUnitId, FGameplayTag> Roles;
		TSet<FMilUnitId> Down;

		FTree()
		{
			Model.AddOrg(TEXT("Zug"), Tag(TEXT("MilSim.Echelon.Platoon")), FMilOrgId(), Plt);
			Model.AddOrg(TEXT("Gruppe 1"), Tag(TEXT("MilSim.Echelon.Squad")), Plt, Sq1);
			Model.AddOrg(TEXT("Gruppe 2"), Tag(TEXT("MilSim.Echelon.Squad")), Plt, Sq2);
			Model.AddOrg(TEXT("Trupp 1"), Tag(TEXT("MilSim.Echelon.Fireteam")), Sq1, Ft1);
			Model.AddOrg(TEXT("Trupp 2"), Tag(TEXT("MilSim.Echelon.Fireteam")), Sq2, Ft2);
			int32 Next = 1;
			auto Unit = [&](FMilOrgId Org, bool bLeader)
			{
				const FMilUnitId Id(Next++);
				Model.AssignUnit(Id, Org);
				Roles.Add(Id, Tag(bLeader ? TEXT("MilSim.Role.Leader") : TEXT("MilSim.Role.Rifleman")));
				if (bLeader) { Model.SetCommander(Org, Id); }
				return Id;
			};
			P = Unit(Plt, true);
			S1 = Unit(Sq1, true);
			S2 = Unit(Sq2, true);
			R1 = Unit(Ft1, false);   // Schuetze vor dem Truppfuehrer in der Einheitenreihenfolge
			L1 = Unit(Ft1, true);
			R2 = Unit(Ft1, false);
			L2 = Unit(Ft2, true);
			R3 = Unit(Ft2, false);
		}

		FMilUnitId Successor(FMilOrgId Org) const
		{
			const TArray<FGameplayTag> Priority = { Tag(TEXT("MilSim.Role.Leader")) };
			return MilSim::Leadership::SelectSuccessor(Model, Org,
				[this](FMilUnitId U) { return !Down.Contains(U); },
				[this](FMilUnitId U) { return Roles.FindRef(U); }, Priority);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLeadershipTest, "MilSim.Core.Leadership.Succession",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilLeadershipTest::RunTest(const FString& Parameters)
{
	MilLeadTest::FTree T;
	TestEqual(TEXT("Handlungsfaehiger Befehlshaber bleibt"), T.Successor(T.Plt), T.P);

	// Truppfuehrer faellt: Schuetze in Einheitenreihenfolge (keine weitere Fuehrerrolle im Trupp)
	T.Down.Add(T.L1);
	TestEqual(TEXT("Trupp 1: erster handlungsfaehiger Schuetze"), T.Successor(T.Ft1), T.R1);

	// Rollenprioritaet schlaegt Reihenfolge
	T.Down.Reset();
	T.Model.SetCommander(T.Ft1, FMilUnitId());
	TestEqual(TEXT("Trupp 1 ohne Befehlshaber: Fuehrerrolle vor frueherem Schuetzen"), T.Successor(T.Ft1), T.L1);

	// Zugfuehrer faellt: Zug hat keine weiteren direkten Einheiten -> Fuehrer der ersten Gruppe
	T.Model.SetCommander(T.Ft1, T.L1);
	T.Down.Add(T.P);
	TestEqual(TEXT("Zug: Gruppenfuehrer 1 folgt nach"), T.Successor(T.Plt), T.S1);

	// Auch Gruppenfuehrer 1 faellt: dessen Nachfolger (Truppfuehrer 1) fuehrt den Zug
	T.Down.Add(T.S1);
	TestEqual(TEXT("Gruppe 1: Truppfuehrer folgt nach"), T.Successor(T.Sq1), T.L1);
	TestEqual(TEXT("Zug: Nachfolger der Gruppe 1"), T.Successor(T.Plt), T.L1);

	// Selbststaendige Gruppe 1 wird nachrangig behandelt
	T.Model.SetIndependent(T.Sq1, true);
	TestEqual(TEXT("Zug: eingegliederte Gruppe 2 vor selbststaendiger Gruppe 1"), T.Successor(T.Plt), T.S2);

	// Niemand handlungsfaehig
	MilLeadTest::FTree Empty;
	for (const TPair<FMilUnitId, FGameplayTag>& Pair : Empty.Roles) { Empty.Down.Add(Pair.Key); }
	TestFalse(TEXT("Ohne handlungsfaehige Einheit kein Nachfolger"), Empty.Successor(Empty.Plt).IsValid());

	// Verbaende eines Befehlshabers, tiefste zuerst
	MilLeadTest::FTree U;
	U.Model.SetCommander(U.Plt, U.S1);
	TArray<FMilOrgId> Commanded;
	MilSim::Leadership::FindOrgsCommandedBy(U.Model, U.S1, Commanded);
	TestEqual(TEXT("Gruppenfuehrer fuehrt Gruppe und Zug"), Commanded.Num(), 2);
	if (Commanded.Num() == 2)
	{
		TestEqual(TEXT("Tiefste zuerst (Gruppe)"), Commanded[0], U.Sq1);
		TestEqual(TEXT("Dann Zug"), Commanded[1], U.Plt);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSelectionLevelTest, "MilSim.Core.Selection.LevelsAndComparable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSelectionLevelTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Selection;
	MilLeadTest::FTree T;
	TArray<FMilUnitId> Out;
	auto UnitsOf = [&T](FMilOrgId Org) { TArray<FMilUnitId> U; T.Model.CollectUnitsRecursive(Org, U); return U; };

	// Einzelne Einheit -> ihr Verband (Trupp) -> Gruppe -> Zug -> bleibt Zug
	ExpandToParentLevel(T.Model, { T.R2 }, Out);
	TestEqual(TEXT("Einheit -> Trupp"), Out, UnitsOf(T.Ft1));
	ExpandToParentLevel(T.Model, UnitsOf(T.Ft1), Out);
	TestEqual(TEXT("Trupp -> Gruppe"), Out, UnitsOf(T.Sq1));
	ExpandToParentLevel(T.Model, UnitsOf(T.Sq1), Out);
	TestEqual(TEXT("Gruppe -> Zug"), Out, UnitsOf(T.Plt));
	ExpandToParentLevel(T.Model, UnitsOf(T.Plt), Out);
	TestEqual(TEXT("Zug bleibt Zug (oberste Ebene)"), Out, UnitsOf(T.Plt));
	// Zwei Trupps verschiedener Gruppen -> beide Gruppen
	TArray<FMilUnitId> TwoTeams = UnitsOf(T.Ft1);
	TwoTeams.Append(UnitsOf(T.Ft2));
	ExpandToParentLevel(T.Model, TwoTeams, Out);
	TArray<FMilUnitId> BothSquads = UnitsOf(T.Sq1);
	BothSquads.Append(UnitsOf(T.Sq2));
	TestEqual(TEXT("Zwei Trupps -> zwei Gruppen"), Out, BothSquads);

	// Nach unten: Zug (Fokus = Zugfuehrer, direktes Mitglied) -> erste Gruppe -> Trupp -> Fokus allein
	NarrowToChildLevel(T.Model, UnitsOf(T.Plt), Out);
	TestEqual(TEXT("Zug -> erste Gruppe"), Out, UnitsOf(T.Sq1));
	NarrowToChildLevel(T.Model, UnitsOf(T.Sq1), Out);
	TestEqual(TEXT("Gruppe -> Trupp"), Out, UnitsOf(T.Ft1));
	NarrowToChildLevel(T.Model, UnitsOf(T.Ft1), Out);
	TestEqual(TEXT("Trupp ohne Unterverband -> Fokuseinheit"), Out, TArray<FMilUnitId>({ T.R1 }));
	// Fokus in Gruppe 2 -> Gruppe 2
	TArray<FMilUnitId> PlatoonFocus2 = UnitsOf(T.Plt);
	PlatoonFocus2.Remove(T.L2);
	PlatoonFocus2.Insert(T.L2, 0);
	NarrowToChildLevel(T.Model, PlatoonFocus2, Out);
	TestEqual(TEXT("Zug mit Fokus in Gruppe 2 -> Gruppe 2"), Out, UnitsOf(T.Sq2));
	NarrowToChildLevel(T.Model, { T.R3 }, Out);
	TestEqual(TEXT("Einzelne Einheit bleibt"), Out, TArray<FMilUnitId>({ T.R3 }));

	// Vergleichbare Einheiten: nur sichtbare und passende
	TArray<FMilScreenCandidate> Candidates;
	for (const FMilUnitId U : { T.R1, T.R2, T.L1, T.R3 })
	{
		FMilScreenCandidate& C = Candidates.AddDefaulted_GetRef();
		C.Id = U;
		C.bOnScreen = U != T.R3;
	}
	CollectComparable(Candidates, [&T](FMilUnitId U) { return T.Roles.FindRef(U) == MilLeadTest::Tag(TEXT("MilSim.Role.Rifleman")); }, Out);
	TestEqual(TEXT("Sichtbare Schuetzen"), Out, TArray<FMilUnitId>({ T.R1, T.R2 }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
