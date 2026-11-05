#include "Misc/AutomationTest.h"
#include "MilOrgAI.h"
#include "MilGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel KA, KA-M7: Verzoegern, Beobachten, Koordination, Feueranforderung gegen Deckung.
// Vorher kannte die Verbands-KI nur Halten, Gefecht, Angriff, Unterstuetzung und Ausweichen: Sie verzoegerte nie,
// ging bei unklarer Lage blind auf den Bedrohungsschwerpunkt vor, griff dasselbe Ziel mehrfach an und forderte
// Steilfeuer unabhaengig davon an, ob der Gegner in Deckung lag.
namespace MilOrgAIDepthTest
{
	FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(Name); }

	// Verband mit Taktiken, wie ihn ein Szenario einstellt (DA_OrgAI_Default)
	FMilOrgAIParams TacticalParams()
	{
		FMilOrgAIParams P;
		P.bUseTactics = true;
		P.bCanAttack = true;
		P.AttackStrengthRatio = 2.f;
		P.AttackTactic = Tag(TEXT("MilSim.Tactic.BoundingAttack"));
		P.DefendTactic = Tag(TEXT("MilSim.Tactic.Defend"));
		P.DelayTactic = Tag(TEXT("MilSim.Tactic.Delay"));
		P.ObserveTactic = Tag(TEXT("MilSim.Tactic.Observe"));
		return P;
	}

	// Verband in Stellung, Gegner 200 m voraus
	FMilOrgAIPerception Contact(float OwnValue, float EnemyValue)
	{
		FMilOrgAIPerception P;
		P.InitialUnits = 10;
		P.ActiveUnits = 10;
		P.bContact = true;
		P.KnownEnemies = 6;
		P.OwnCentroid = FVector::ZeroVector;
		P.EnemyCentroid = FVector(20000.f, 0.f, 0.f);
		P.OwnValue = OwnValue;
		P.EnemyValue = EnemyValue;
		return P;
	}
}

// KA-M7: Verzoegern statt stehend zu verteidigen, wenn der Gegner deutlich ueberlegen ist und Raum im Ruecken bleibt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgAIDelayTest, "MilSim.Core.OrgAI.Delay",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgAIDelayTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgAIDepthTest;
	const FMilOrgAIParams Params = TacticalParams();

	// Kampfwert 10 gegen 20 (doppelt, ueber DelayStrengthRatio 1,5), Raum im Ruecken
	FMilOrgAIMemory Memory;
	FMilOrgAIPerception Perception = Contact(10.f, 20.f);
	Perception.bHasRoomBehind = true;
	const FMilOrgAIActions Actions = MilSim::OrgAI::Decide(Memory, Perception, Params, 1.f);
	TestTrue(TEXT("Deutlich ueberlegener Gegner, Raum im Ruecken: verzoegern"), Memory.State == EMilOrgAIState::Delay);
	TestTrue(TEXT("Auftrag ist die Taktik Verzoegern"),
		Actions.bOrder && Actions.OrderType == MilSimTags::Command_Tactic && Actions.OrderParameter == Params.DelayTactic);
	// Stellungsfolge nach hinten: weg vom Gegner, um DelayDistance
	TestTrue(FString::Printf(TEXT("Ziel liegt hinter dem Verband (%s)"), *Actions.OrderTarget.ToCompactString()),
		Actions.OrderTarget.X < -0.5f * Params.DelayDistance);
	AddInfo(FString::Printf(TEXT("Verzoegern: Standort %s, Gegner %s, Stellung dahinter %s"),
		*Perception.OwnCentroid.ToCompactString(), *Perception.EnemyCentroid.ToCompactString(), *Actions.OrderTarget.ToCompactString()));

	// Kein Raum im Ruecken (Ufer, Sperre, Kartenrand): stehend verteidigen wie vorher
	FMilOrgAIMemory Pinned;
	FMilOrgAIPerception NoRoom = Perception;
	NoRoom.bHasRoomBehind = false;
	const FMilOrgAIActions PinnedActions = MilSim::OrgAI::Decide(Pinned, NoRoom, Params, 1.f);
	TestTrue(TEXT("Ohne Raum im Ruecken: Gefecht aus der Stellung"), Pinned.State == EMilOrgAIState::Engage);
	TestTrue(TEXT("Dann die Taktik Verteidigen"), PinnedActions.OrderParameter == Params.DefendTactic);

	// Gleich starker Gegner: kein Verzoegern, sondern Gefecht
	FMilOrgAIMemory Even;
	MilSim::OrgAI::Decide(Even, Contact(10.f, 11.f), Params, 1.f);
	TestTrue(TEXT("Gegner nur leicht ueberlegen: Gefecht, nicht verzoegern"), Even.State == EMilOrgAIState::Engage);

	// Ueberlegen: angreifen (das Verzoegern verdraengt den Angriff nicht)
	FMilOrgAIMemory Strong;
	MilSim::OrgAI::Decide(Strong, Contact(40.f, 10.f), Params, 1.f);
	TestTrue(TEXT("Eigene Ueberlegenheit: angreifen"), Strong.State == EMilOrgAIState::Attack);

	// Verzoegern endet, sobald sich die Lage dreht
	FMilOrgAIPerception Turned = Contact(40.f, 10.f);
	Turned.bHasRoomBehind = true;
	MilSim::OrgAI::Decide(Memory, Turned, Params, 1.f);
	TestTrue(TEXT("Ueberlegenheit erreicht: aus dem Verzoegern in den Angriff"), Memory.State == EMilOrgAIState::Attack);
	return true;
}

// KA-M7: Beobachten bei unklarer Lage statt blind auf den Bedrohungsschwerpunkt vorzugehen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgAIObserveTest, "MilSim.Core.OrgAI.Observe",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgAIObserveTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgAIDepthTest;
	FMilOrgAIParams Params = TacticalParams();
	Params.bCanSupport = true;

	// Bedrohung bekannt (Gefahrenkarte), aber nichts erkannt
	FMilOrgAIPerception Unclear;
	Unclear.InitialUnits = 10;
	Unclear.ActiveUnits = 10;
	Unclear.bThreatNearby = true;
	Unclear.ThreatCenter = FVector(30000.f, 0.f, 0.f);

	FMilOrgAIMemory Memory;
	const FMilOrgAIActions Actions = MilSim::OrgAI::Decide(Memory, Unclear, Params, 1.f);
	TestTrue(TEXT("Unklare Lage: beobachten"), Memory.State == EMilOrgAIState::Observe);
	TestTrue(TEXT("Dabei in Deckung gehen (liegend)"), Actions.bSetPosture && Actions.Posture == MilSimTags::Posture_Prone);
	TestTrue(TEXT("Beobachtet wird der Bedrohungsschwerpunkt"),
		Actions.OrderParameter == Params.ObserveTactic && Actions.OrderTarget.Equals(Unclear.ThreatCenter, 1.f));

	// Erkannte Kontakte in der Naehe: Lage klar genug, Unterstuetzung wie vor KA-M7
	FMilOrgAIMemory Supporting;
	FMilOrgAIPerception Seen = Unclear;
	Seen.NearbyContacts = 4;
	const FMilOrgAIActions SupportActions = MilSim::OrgAI::Decide(Supporting, Seen, Params, 1.f);
	TestTrue(TEXT("Kontakte erkannt: unterstuetzen statt beobachten"), Supporting.State == EMilOrgAIState::Support);
	TestTrue(TEXT("Unterstuetzung geht auf die Bedrohung"), SupportActions.bOrder && SupportActions.OrderTarget.Equals(Seen.ThreatCenter, 1.f));

	// Ohne die Erlaubnis zu beobachten: Verhalten wie vor KA-M7
	FMilOrgAIParams NoObserve = Params;
	NoObserve.bCanObserve = false;
	FMilOrgAIMemory Old;
	MilSim::OrgAI::Decide(Old, Unclear, NoObserve, 1.f);
	TestTrue(TEXT("Ohne bCanObserve: Unterstuetzung wie vorher"), Old.State == EMilOrgAIState::Support);

	// Aus dem Beobachten in das Gefecht, sobald ein Gegner erkannt ist
	FMilOrgAIPerception Found = Contact(10.f, 10.f);
	Found.bThreatNearby = true;
	Found.ThreatCenter = Unclear.ThreatCenter;
	MilSim::OrgAI::Decide(Memory, Found, Params, 1.f);
	TestTrue(TEXT("Gegner erkannt: aus dem Beobachten in das Gefecht"),
		Memory.State == EMilOrgAIState::Engage || Memory.State == EMilOrgAIState::Attack);
	return true;
}

// KA-M7: Koordination mit dem Nachbarverband - kein zweiter Angriff auf dasselbe Ziel
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgAICoordinationTest, "MilSim.Core.OrgAI.Coordination",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgAICoordinationTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgAIDepthTest;
	const FMilOrgAIParams Params = TacticalParams();

	// Ueberlegen, aber der Nachbar greift dasselbe Ziel schon an
	FMilOrgAIPerception Same = Contact(40.f, 10.f);
	Same.bNeighbourAttacks = true;
	Same.NeighbourTarget = Same.EnemyCentroid + FVector(2000.f, 0.f, 0.f);	// 20 m daneben, unter SameTargetDistance
	FMilOrgAIMemory Memory;
	const FMilOrgAIActions Actions = MilSim::OrgAI::Decide(Memory, Same, Params, 1.f);
	TestTrue(TEXT("Nachbar greift dasselbe Ziel an: niederhalten statt zweitem Angriff"), Memory.State == EMilOrgAIState::Suppress);
	TestTrue(TEXT("Auftrag ist Niederhalten auf den Gegner"),
		Actions.bOrder && Actions.OrderType == MilSimTags::Command_Suppress && Actions.OrderTarget.Equals(Same.EnemyCentroid, 1.f));
	TestTrue(TEXT("Feuer frei beim Niederhalten"), Actions.bSetROE && Actions.ROE == MilSimTags::ROE_FireAtWill);

	// Der Nachbar greift ein anderes Ziel an: eigener Angriff wie vorher
	FMilOrgAIPerception Other = Same;
	Other.NeighbourTarget = Same.EnemyCentroid + FVector(0.f, 40000.f, 0.f);	// 400 m seitlich
	FMilOrgAIMemory Own;
	MilSim::OrgAI::Decide(Own, Other, Params, 1.f);
	TestTrue(TEXT("Anderes Ziel des Nachbarn: eigener Angriff"), Own.State == EMilOrgAIState::Attack);

	// Ohne Koordination: Verhalten wie vor KA-M7
	FMilOrgAIParams NoCoordination = Params;
	NoCoordination.bCoordinateWithNeighbours = false;
	FMilOrgAIMemory Uncoordinated;
	MilSim::OrgAI::Decide(Uncoordinated, Same, NoCoordination, 1.f);
	TestTrue(TEXT("Ohne bCoordinateWithNeighbours: zweiter Angriff wie vorher"), Uncoordinated.State == EMilOrgAIState::Attack);
	return true;
}

// KA-M7: Feueranforderung, wenn der Gegner in Deckung liegt oder nach Kampfwert ueberlegen ist
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgAIFireSupportCoverTest, "MilSim.Core.OrgAI.FireSupportCover",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgAIFireSupportCoverTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgAIDepthTest;
	FMilOrgAIParams Params = TacticalParams();
	Params.bRequestFireSupport = true;
	Params.FireSupportMinEnemies = 4;
	Params.FireSupportMinDistance = 10000.f;

	// Zwei erkannte Gegner, offen und gleich stark: unter der Mindestzahl, keine Anforderung
	FMilOrgAIPerception Few = Contact(10.f, 10.f);
	Few.KnownEnemies = 2;
	Few.EnemiesAtTarget = 2;
	FVector Target = FVector::ZeroVector;
	FMilOrgAIMemory Memory;
	TestFalse(TEXT("Zwei offene Gegner: keine Feueranforderung (Mindestzahl 4)"),
		MilSim::OrgAI::ShouldRequestFireSupport(Memory, Few, Params, 1.f, Target));

	// Dieselben zwei Gegner, aber in Deckung: Steilfeuer hilft, halbe Mindestzahl genuegt
	FMilOrgAIPerception InCover = Few;
	InCover.EnemyCoverFraction = 1.f;
	FMilOrgAIMemory CoverMemory;
	TestTrue(TEXT("Zwei Gegner in Deckung: Feueranforderung ab halber Mindestzahl"),
		MilSim::OrgAI::ShouldRequestFireSupport(CoverMemory, InCover, Params, 1.f, Target));
	TestTrue(TEXT("Angefordert wird auf den Gegnerschwerpunkt"), Target.Equals(InCover.EnemyCentroid, 1.f));

	// Teilweise in Deckung, unter der Schwelle FireSupportCoverFraction: wie offen
	FMilOrgAIPerception Partly = Few;
	Partly.EnemyCoverFraction = 0.25f;
	FMilOrgAIMemory PartlyMemory;
	TestFalse(TEXT("Nur ein Viertel in Deckung: keine Anforderung"),
		MilSim::OrgAI::ShouldRequestFireSupport(PartlyMemory, Partly, Params, 1.f, Target));

	// Offen, aber nach Kampfwert ueberlegen (Panzer): ebenfalls halbe Mindestzahl
	FMilOrgAIPerception Outgunned = Few;
	Outgunned.OwnValue = 10.f;
	Outgunned.EnemyValue = 40.f;
	FMilOrgAIMemory OutgunnedMemory;
	TestTrue(TEXT("Ueberlegener Gegner: Feueranforderung ab halber Mindestzahl"),
		MilSim::OrgAI::ShouldRequestFireSupport(OutgunnedMemory, Outgunned, Params, 1.f, Target));

	// Zu nah: kein Steilfeuer, auch wenn der Gegner in Deckung liegt (Eigengefaehrdung)
	FMilOrgAIPerception Close = InCover;
	Close.EnemyCentroid = FVector(5000.f, 0.f, 0.f);
	FMilOrgAIMemory CloseMemory;
	TestFalse(TEXT("Unter FireSupportMinDistance: keine Anforderung"),
		MilSim::OrgAI::ShouldRequestFireSupport(CloseMemory, Close, Params, 1.f, Target));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
